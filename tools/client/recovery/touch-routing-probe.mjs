import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';
import { probeTouchRoutingEvidence } from './touch-routing-evidence.mjs';
import { sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const driver = 'tests/client/touch-routing-probe-driver.cpp';
const sources = ['client/input/registry.cpp', 'client/input/rectangle.cpp'];
const phases = { 1792: 0, 1793: 1, 1794: 2 };
const bits = value => {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE();
};
const point = contact => [contact.id, ...contact.current.map(bits),
  ...contact.previous.map(bits), Number(contact.newlyStarted)];

function execute(command, args, input) {
  const result = spawnSync(command, args, { cwd: root, input, encoding: 'utf8',
    env: { ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache') },
    maxBuffer: 16 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

export async function probeTouchRouting({ emscripten = false, sanitize = false } = {}) {
  assert(!(emscripten && sanitize));
  const original = await probeTouchRoutingEvidence();
  const input = [], observations = [], excludedCases = [];
  for (const item of original.cases) {
    input.push('R', ...item.constructors.map(target =>
      `C ${target.kind === 'gesture' ? 1 : target.kind === 'focus-button' ? 2 : 0}`));
    const indexOf = id => {
      const index = item.constructors.findIndex(target => target.id === id);
      assert(index >= 0, id);
      return index;
    };
    for (const frame of item.frames) {
      input.push(`F ${frame.dimensions.join(' ')} ${frame.registrationOrder.length} ` +
        `${frame.removedTargets.length} ${frame.events.length}`);
      const mouse = frame.mouseInput;
      input.push([mouse.x ?? -100000, mouse.y ?? -100000,
        ...['primaryDown', 'primaryPressed', 'primaryReleased', 'secondaryPressed']
          .map(key => Number(Boolean(mouse[key])))].join(' '));
      const focus = frame.focusInput;
      input.push([Number(focus.desktopPointer !== false),
        ...['dismissPressed', 'activationPressed', 'activationHeld']
          .map(key => Number(Boolean(focus[key])))].join(' '));
      for (const id of frame.registrationOrder) {
        const target = frame.targets.find(target => target.id === id);
        input.push(`${indexOf(id)} ${target.rect.join(' ')}`);
      }
      input.push(...frame.removedTargets.map(id => String(indexOf(id))));
      input.push(...frame.events.map(event =>
        `${phases[event.originalType]} ${event.id} ${Math.fround(event.x)} ${Math.fround(event.y)}`));
      observations.push({
        name: item.name, frame: frame.frame, original: frame,
        expected: {
          summary: [frame.contacts.length, ...frame.targets.flatMap(target => [
            Number(target.generation === frame.generation),
            target.active.length, target.released.length, target.gesture.length,
            ...['primaryDown', 'primaryPressed', 'released', 'secondaryPressed', 'hovered',
              'keyboardDown', 'keyboardPressed']
              .map(key => Number(target.mouse[key])),
          ])],
          gestures: frame.targets.map(target => target.gesture.map(id => {
            const contact = frame.contacts.find(contact => contact.id === id);
            assert(contact, id);
            return point(contact);
          })),
          contacts: frame.contacts.map(contact => [
            point(contact),
            contact.clickOwner === null ? 0 : indexOf(contact.clickOwner) + 1,
            contact.gestureOwner === null ? 0 : indexOf(contact.gestureOwner) + 1,
          ]),
          wheelTarget: frame.secondaryMouseTarget === null ? 0 :
            indexOf(frame.secondaryMouseTarget) + 1,
          focusedTarget: frame.focusedTarget === null ? 0 :
            indexOf(frame.focusedTarget) + 1,
        },
      });
    }
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-touch-routing-'));
  try {
    const compiler = emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++';
    const compilerVersion = execute(compiler, ['--version']);
    const sdk = emscripten ? await verifyProbeSdk(compiler, compilerVersion, {
      ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache'),
    }) : null;
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(compiler, [
      '-std=c++20', sanitize ? '-O1' : '-O2', '-Wall', '-Wextra', '-Werror',
      '-fno-fast-math', '-ffp-contract=off', '-Iclient',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', driver, ...sources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ]);
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], input.join('\n') + '\n').trimEnd()
      .split('\n').map(line => JSON.parse(line));
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, observation] of observations.entries()) {
      observation.candidate = output[index];
      observation.matches = isDeepStrictEqual(observation.expected, observation.candidate);
      if (!observation.matches) mismatches.push(observation);
    }
    return {
      schema: 'client.touch-routing-differential/4',
      originalSha256: original.originalSha256,
      transformation: original.transformation,
      runtime: emscripten ? 'emscripten-node' : sanitize ? 'native-asan-ubsan' : 'native',
      compiler: { command: compiler, version: compilerVersion.trim(), sdk },
      probeSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all([
        ...sources, 'client/input/registry.hpp', 'client/input/rectangle.hpp', driver,
      ].map(async file => ({
        path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
      }))),
      observations, mismatches, excludedCases,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        ...original.limits,
        'Rectangular button/gesture counts, contact owner identities and order, gesture ID order and float32 point histories are compared.',
        'Ordinary mouse fields, independent wheel and non-text focus identities, and keyboard activation edge/held fields are compared.',
        'Absolute generation counters are not compared; target state validity uses generation equality.',
        'Contact timestamps, text-focus callbacks, selector-cache production and arbitrary path clips remain unaccepted.',
        'The driver receives the original SDL queue boundary, not browser or SDL event collection.',
        'Original blur executes in its retained-contact case; candidate registry state has no blur mutation.',
        'No homepage pixel, authorization, Ready or gameplay equivalence is established.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeTouchRouting({
    emscripten: process.argv.includes('--emscripten'),
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} frames; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
