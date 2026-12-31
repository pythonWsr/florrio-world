import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { addFunctionExports, sections } from './original-runner.mjs';
import { Reader } from './wasm-inventory.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const sources = ['client/ui/account_controls.cpp'];
const driver = 'tests/client/account-controls-probe-driver.cpp';
const rows = [
  { name: 'passkey', provider: 3, owner: 9, identity: 27, color: 24,
    interactive: 5, linked: 7, generation: 480, mouse: 472, touches: 544,
    presentation: [0x1fba3f, 0x1fbaba], release: [0x1fc11c, 0x1fc147] },
  { name: 'discord', provider: 1, owner: 12, identity: 19, color: 16,
    interactive: 4, linked: 7, generation: 472, mouse: 464, touches: 536,
    presentation: [0x1fc5a4, 0x1fc61f], release: [0x1fcc80, 0x1fccab] },
  { name: 'apple', provider: 2, owner: 14, identity: 19, color: 16,
    interactive: 5, linked: 9, generation: 472, mouse: 464, touches: 536,
    presentation: [0x1fd0b7, 0x1fd132], release: [0x1fd84c, 0x1fd877] },
];

function leb(value) {
  const output = [];
  do {
    const byte = value & 127;
    value = Math.floor(value / 128);
    output.push(byte | (value ? 128 : 0));
  } while (value);
  return Buffer.from(output);
}

function instrument(wasm) {
  const inventory = sections(wasm);
  const functions = inventory.find(row => row.id === 3);
  const code = inventory.find(row => row.id === 10);
  const typesReader = new Reader(wasm, functions.payload, functions.end);
  const count = typesReader.unsigned(), typesBegin = typesReader.offset;
  const types = Array.from({ length: count }, () => typesReader.unsigned());
  const reader = new Reader(wasm, code.payload, code.end);
  assert.equal(reader.unsigned(), count);
  const bodiesBegin = reader.offset, identities = [];
  let locals;
  for (let index = 0; index < count; ++index) {
    const size = reader.unsigned(), begin = reader.offset;
    reader.take(size);
    identities.push(sha256(wasm.subarray(begin, begin + size)));
    if (index + 362 !== 2230) continue;
    const body = new Reader(wasm, begin, begin + size);
    body.vector(item => [item.unsigned(), item.byte()]);
    locals = wasm.subarray(begin, body.offset);
  }
  reader.done();
  assert(locals);
  const get = index => Buffer.concat([Buffer.from([0x20]), leb(index)]);
  const set = index => Buffer.concat([Buffer.from([0x21]), leb(index)]);
  const loadByte = offset => Buffer.concat([Buffer.from([0x2d, 0]), leb(offset)]);
  const storeByte = offset => Buffer.concat([Buffer.from([0x3a, 0]), leb(offset)]);
  const slice = range => wasm.subarray(...range);
  const definitions = rows.map(row => ({
    name: row.name, ranges: [row.presentation, row.release],
    setup: `parameter1 is synthetic row owner in local${row.owner}; initialized profile, mode and input generation are fixture state; only the common release gate executes`,
    body: [
      get(1), set(row.owner), slice(row.presentation),
      ...[0, 1, 2].flatMap(channel => [
        get(0), get(2), loadByte(channel), storeByte(channel),
      ]),
      get(0), get(row.interactive), storeByte(3),
      get(0), get(row.linked), storeByte(4),
      get(0), Buffer.from([0x41, 0]), storeByte(5),
      slice(row.release),
      get(0), Buffer.from([0x41, 1]), storeByte(5),
      Buffer.from([0x0b, 0x0b]),
    ],
  }));
  definitions.push({
    name: 'pin', ranges: [[0x1ff944, 0x1ff986]],
    setup: 'parameter1 is synthetic PIN control in local15; fixture profile presence loaded into local5; reveal and current input generation are declared state; caller skips this slice for culled cells',
    body: [
      get(1), set(15), get(1), loadByte(1000), set(5),
      slice([0x1ff944, 0x1ff986]), Buffer.from([0x0b]),
    ],
  });
  for (const item of definitions)
    item.bytes = Buffer.concat([locals, ...item.body]);
  const replacements = new Map([
    [3, Buffer.concat([leb(count + definitions.length),
      wasm.subarray(typesBegin, functions.end),
      ...definitions.map(() => leb(types[2230 - 362]))])],
    [10, Buffer.concat([leb(count + definitions.length),
      wasm.subarray(bodiesBegin, code.end),
      ...definitions.flatMap(item => [leb(item.bytes.length), item.bytes])])],
  ]);
  const appended = Buffer.concat([wasm.subarray(0, 8), ...inventory.map(row => {
    const payload = replacements.get(row.id);
    return payload ? Buffer.concat([Buffer.from([row.id]), leb(payload.length), payload])
      : wasm.subarray(row.start, row.end);
  })]);
  const patched = addFunctionExports(appended, Object.fromEntries(
    definitions.map((item, index) => [`observe_${item.name}`, 362 + count + index])));
  const after = sections(patched.bytes);
  const preservedSections = inventory.filter(row => ![3, 7, 10].includes(row.id))
    .map(row => {
      const next = after.find(item => item.id === row.id);
      const digest = sha256(wasm.subarray(row.start, row.end));
      assert.equal(sha256(patched.bytes.subarray(next.start, next.end)), digest);
      return { section: row.id, sha256: digest };
    });
  const updatedCode = after.find(row => row.id === 10);
  const verifier = new Reader(patched.bytes, updatedCode.payload, updatedCode.end);
  assert.equal(verifier.unsigned(), count + definitions.length);
  for (const digest of identities)
    assert.equal(sha256(verifier.take(verifier.unsigned())), digest);
  return { bytes: patched.bytes, transformation: {
    kind: 'append-original-account-control-slices-and-test-exports',
    originalFunctionBodiesUnchanged: true, originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(identities.join('\n'))),
    preservedSections,
    slices: definitions.map(item => ({
      name: item.name, function: 2230, setup: item.setup,
      ranges: item.ranges.map(([begin, end]) => ({
        begin, end, sha256: sha256(slice([begin, end])),
      })), bodySha256: sha256(item.bytes),
    })),
    instrumentedSha256: sha256(patched.bytes),
  } };
}

function execute(command, args, input) {
  const result = spawnSync(command, args, { cwd: root, input, encoding: 'utf8',
    env: { ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache') },
    maxBuffer: 16 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

export async function probeAccountControls({
  emscripten = false, sanitize = false,
} = {}) {
  assert(!(emscripten && sanitize));
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = instrument(wasm);
  const module = await WebAssembly.compile(patched.bytes), imports = {};
  for (const row of WebAssembly.Module.imports(module)) {
    assert.equal(row.kind, 'function');
    imports[row.module] ??= {};
    imports[row.module][row.name] = () => {
      throw new Error(`Undeclared original import ${row.module}.${row.name}`);
    };
  }
  const e = (await WebAssembly.instantiate(module, imports)).exports;
  const bytes = new Uint8Array(e.Nf.buffer), view = new DataView(bytes.buffer);
  const owner = e.Qf(1024), result = e.Qf(16);
  assert(owner && result);
  assert.deepEqual(Array.from(bytes.subarray(444512, 444515)), [119, 119, 119]);
  assert.equal(Buffer.from(bytes.subarray(400375, 400390)).toString(), 'UI/Login/Linked');
  const observations = [], input = [];
  const generationPairs = [[0, 0], [1, 1], [7, 8], [8, 7],
    [0xffffffff, 0xffffffff], [0xffffffff, 0]];
  const provider = (row, identity, present, flags, mode, color,
    generation = 7, current = 7, mouse = false, touches = 0, keyboard = false) => {
    bytes.fill(0, owner, owner + 1024);
    bytes[owner + row.identity] = identity;
    bytes.set(color, owner + row.color);
    bytes[5662544] = Number(present);
    for (let index = 0; index < 4; ++index)
      bytes[5662360 + index] = Number(Boolean(flags & (1 << index)));
    bytes[5650720] = mode;
    view.setUint32(5438104, current, true);
    view.setUint32(owner + row.generation, generation, true);
    bytes[owner + row.mouse] = Number(mouse);
    view.setUint32(owner + row.touches, touches, true);
    e[`observe_${row.name}`](result, owner);
    observations.push({ kind: 'provider', row: row.name, identity, present, flags,
      mode, color, generation, current, mouse, touches, keyboard,
      expected: Array.from(bytes.subarray(result, result + 6)) });
    input.push(`P ${identity} ${Number(present)} ${flags} ${mode} ${color.join(' ')} ${generation} ${current} ${Number(mouse)} ${touches} ${Number(keyboard)}`);
  };
  for (const row of rows)
    for (const identity of [1, 2, 3])
      for (const present of [false, true])
        for (let flags = 0; flags < 16; ++flags)
          for (const mode of [0, 1, 2])
            for (const color of [[0, 0, 0], [255, 255, 255], [23, 167, 241]])
              provider(row, identity, present, flags, mode, color);
  for (const row of rows)
    for (const [present, flags, mode] of [[false, 0, 0], [true, 0, 0],
      [true, 15, 0], [true, 0, 2]])
      for (const [generation, current] of generationPairs)
        for (const mouse of [false, true])
          for (const touches of [0, 1, 2, 0xffffffff])
            for (const keyboard of [false, true])
              provider(row, row.provider, present, flags, mode, [23, 167, 241],
                generation, current, mouse, touches, keyboard);

  const resetPin = () => { bytes[4656689] = 0; input.push('R'); };
  const pin = (reached, present, generation, current, mouse, touches) => {
    const previous = bytes[4656689];
    bytes.fill(0, owner, owner + 1024);
    bytes[owner + 1000] = Number(present);
    view.setUint32(owner + 504, generation, true);
    view.setUint32(5438104, current, true);
    bytes[owner + 496] = Number(mouse);
    view.setUint32(owner + 568, touches, true);
    if (reached) e.observe_pin(result, owner);
    observations.push({ kind: 'pin', reached, present, generation, current,
      mouse, touches, expected: [previous, bytes[4656689]] });
    input.push(`S ${Number(reached)} ${Number(present)} ${generation} ${current} ${Number(mouse)} ${touches}`);
  };
  for (const revealed of [false, true])
    for (const reached of [false, true])
      for (const present of [false, true])
        for (const [generation, current] of generationPairs)
          for (const mouse of [false, true])
            for (const touches of [0, 1, 2, 0xffffffff]) {
              resetPin();
              if (revealed) pin(true, true, 1, 1, true, 0);
              pin(reached, present, generation, current, mouse, touches);
            }
  resetPin();
  for (let frame = 0; frame < 1000; ++frame)
    pin(frame % 5 !== 0, frame % 13 !== 0, frame, frame - (frame % 7 === 0),
      frame % 3 === 0, frame % 11 === 0 ? 2 : 0);

  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-account-controls-'));
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', sanitize ? '-O1' : '-O2', '-Wall', '-Wextra', '-Werror',
      '-Iclient', driver, ...sources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ]);
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], input.join('\n') + '\n').trimEnd()
      .split('\n').map(line => line.split(' ').map(Number));
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = output[index];
      row.matches = isDeepStrictEqual(row.expected, row.candidate);
      if (!row.matches) mismatches.push(row);
    }
    return {
      schema: 'client.account-controls-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: patched.transformation,
      runtime: emscripten ? 'emscripten-node' : sanitize ? 'native-asan-ubsan' : 'native',
      probeSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all([
        ...sources, 'client/ui/account_controls.hpp', driver,
      ].map(async file => ({
        path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'All three provider presentation and common release predicates execute as appended exact original instruction slices, not complete renderer calls.',
        'Profile initialization, provider identity/color, linkage flags, mode and routed input are explicit fixture inputs.',
        'PIN post-registration reveal instructions execute only for declared reached cells; rendering, registration and culling are not executed by this probe.',
        'The common provider release predicate does not accept Passkey additional authorization gates or any provider effect.',
        'Keyboard is an ignored candidate input; no keyboard routing or original key-dispatch behavior is accepted.',
        'No Account page, browser pixel, live credential, navigation, server authorization, Ready or protection routine is accepted.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeAccountControls({
    emscripten: process.argv.includes('--emscripten'),
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} cases; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
