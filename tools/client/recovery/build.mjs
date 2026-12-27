import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../../..');
const BUILD = '52618caec8c835bda88ce34c17aa6214ef3f7f84';
const hash = bytes => createHash('sha256').update(bytes).digest('hex');

function run(command, args, options = {}) {
  const result = spawnSync(command, args, { cwd: ROOT, encoding: 'utf8',
    env: { ...process.env, EM_FROZEN_CACHE: process.env.EM_FROZEN_CACHE ?? '1' }, ...options });
  if (result.error) throw result.error;
  assert.equal(result.status, 0, `${command} failed:\n${result.stdout}\n${result.stderr}`);
  return `${result.stdout}${result.stderr}`;
}

async function sourceFiles(directory) {
  const files = [];
  for (const entry of (await fs.readdir(directory, { withFileTypes: true })).sort((a, b) => a.name.localeCompare(b.name))) {
    const absolute = path.join(directory, entry.name);
    assert(!entry.isSymbolicLink(), `Candidate input cannot be a symlink: ${absolute}`);
    if (entry.isDirectory()) files.push(...await sourceFiles(absolute));
    else if (/\.(cpp|hpp|json|txt)$/.test(entry.name)) files.push(absolute);
  }
  return files;
}

function makeWords(text) {
  const words = [];
  let word = '';
  let escaped = false;
  for (const character of text) {
    if (escaped) {
      if (character !== '\n') word += character;
      escaped = false;
    } else if (character === '\\') escaped = true;
    else if (/\s/.test(character)) {
      if (word) words.push(word);
      word = '';
    } else word += character;
  }
  if (word) words.push(word);
  return words;
}

async function dependencyFiles(directory) {
  const result = [];
  for (const entry of await fs.readdir(directory, { withFileTypes: true })) {
    const absolute = path.join(directory, entry.name);
    if (entry.isDirectory()) result.push(...await dependencyFiles(absolute));
    else if (entry.name.endsWith('.o.d')) result.push(absolute);
  }
  return result;
}

function readU32(bytes, offset) {
  let value = 0;
  for (let shift = 0; shift <= 28; shift += 7) {
    assert(offset < bytes.length, 'Truncated Wasm integer');
    const byte = bytes[offset++];
    value += (byte & 127) * 2 ** shift;
    if (!(byte & 128)) return [value, offset];
  }
  throw new Error('Oversized Wasm integer');
}

function u32(value) {
  const bytes = [];
  do {
    let byte = value & 127;
    value = Math.floor(value / 128);
    if (value) byte |= 128;
    bytes.push(byte);
  } while (value);
  return Buffer.from(bytes);
}

function bindHostAbi(wasm) {
  const output = [wasm.subarray(0, 8)];
  let renamed = 0;
  let tableBound = 0;
  for (let offset = 8; offset < wasm.length;) {
    const start = offset;
    const section = wasm[offset++];
    const [length, payload] = readU32(wasm, offset);
    const end = payload + length;
    assert(end <= wasm.length, 'Truncated Wasm section');
    offset = end;
    if (section === 4) {
      let cursor = payload;
      const [count, first] = readU32(wasm, cursor);
      cursor = first;
      assert.equal(count, 1, 'Only the host function table is supported');
      const type = wasm[cursor++];
      assert.equal(type, 0x70, 'Expected a funcref table');
      const flags = wasm[cursor++];
      assert.equal(flags, 1, 'Expected a fixed-size LLVM table');
      const [minimum, next] = readU32(wasm, cursor);
      const [maximum, finish] = readU32(wasm, next);
      assert.equal(finish, end);
      assert(minimum <= 18302 && maximum <= 18302, 'Compiled table exceeds host capacity');
      const table = Buffer.concat([u32(1), Buffer.from([type, 1]), u32(18302), u32(18302)]);
      output.push(Buffer.from([4]), u32(table.length), table);
      ++tableBound;
      continue;
    }
    if (section !== 7) { output.push(wasm.subarray(start, end)); continue; }
    const [count, entriesStart] = readU32(wasm, payload);
    const entries = [];
    let cursor = entriesStart;
    for (let index = 0; index < count; ++index) {
      const [nameLength, nameStart] = readU32(wasm, cursor);
      const nameEnd = nameStart + nameLength;
      const name = wasm.subarray(nameStart, nameEnd).toString('utf8');
      const kind = wasm[nameEnd];
      const [target, next] = readU32(wasm, nameEnd + 1);
      cursor = next;
      const exportedName = kind === 1 && name === '__indirect_function_table' ? 'yg' : name;
      if (exportedName !== name) ++renamed;
      const encodedName = Buffer.from(exportedName);
      entries.push(Buffer.concat([u32(encodedName.length), encodedName, Buffer.from([kind]), u32(target)]));
    }
    assert.equal(cursor, end);
    const replacement = Buffer.concat([u32(count), ...entries]);
    output.push(Buffer.from([7]), u32(replacement.length), replacement);
  }
  assert.equal(renamed, 1, 'Expected one LLVM function table export');
  assert.equal(tableBound, 1, 'Expected one LLVM table declaration');
  return Buffer.concat(output);
}

export async function buildCandidate({ config = 'diagnostic', out, compiler = 'em++' }) {
  assert(['diagnostic', 'release'].includes(config), `Unsupported configuration: ${config}`);
  assert(out, 'An output directory is required');
  const directory = path.resolve(out);
  const relative = path.relative(ROOT, directory);
  assert(!relative.startsWith('client/') && !relative.startsWith('tools/') &&
    !relative.startsWith('tests/'), 'Build output cannot replace source files');
  await fs.mkdir(path.dirname(directory), { recursive: true });
  await fs.mkdir(directory, { recursive: false });
  const lock = JSON.parse(await fs.readFile(path.join(ROOT, 'client/toolchain-lock.json'), 'utf8'));
  const version = run(compiler, ['--version']);
  assert(version.split('\n')[0].includes(lock.emccVersion),
    `Toolchain drift: expected emcc ${lock.emccVersion}; observed ${version.split('\n')[0]}`);
  const cmakeVersion = run('cmake', ['--version']).split('\n')[0];
  const compilerPath = run('which', [compiler]).trim();
  const compilerRealPath = await fs.realpath(compilerPath);
  const toolchain = path.resolve(path.dirname(compilerRealPath), '../libexec/cmake/Modules/Platform/Emscripten.cmake');
  let toolchainPath = toolchain;
  try { await fs.access(toolchainPath); }
  catch { toolchainPath = path.join(path.dirname(compilerRealPath), 'cmake/Modules/Platform/Emscripten.cmake'); }
  await fs.access(toolchainPath);
  const toolchainRoot = path.resolve(path.dirname(toolchainPath), '../../..');
  const executables = [];
  for (const [file, expected] of Object.entries(lock.executables)) {
    const absolute = path.join(toolchainRoot, file);
    const actual = hash(await fs.readFile(absolute));
    assert.equal(actual, expected, `Toolchain executable drift: ${file}`);
    executables.push({ path: absolute, sha256: actual });
  }
  const cmakeDirectory = path.join(directory, 'cmake');
  const configure = run('cmake', ['-S', path.join(ROOT, 'client'), '-B', cmakeDirectory,
    `-DCMAKE_TOOLCHAIN_FILE=${toolchainPath}`, `-DCLIENT_CONFIGURATION=${config}`,
    `-DCMAKE_CXX_COMPILER=${compilerRealPath}`, '-DCMAKE_EXPORT_COMPILE_COMMANDS=ON']);
  const compile = run('cmake', ['--build', cmakeDirectory, '--parallel', '2']);
  const dependencies = new Set();
  for (const dependency of await dependencyFiles(cmakeDirectory)) {
    const words = makeWords(await fs.readFile(dependency, 'utf8'));
    assert(words[0]?.endsWith(':'), 'Malformed compiler dependency file');
    for (const file of words.slice(1)) dependencies.add(await fs.realpath(file));
  }
  for (const line of compile.split('\n')) {
    const absolute = line.trim();
    if (!path.isAbsolute(absolute)) continue;
    const archive = absolute.match(/^(.+\.a)\([^)]+\)$/)?.[1];
    if (archive || absolute.endsWith('.a') || absolute.endsWith('.o')) {
      dependencies.add(await fs.realpath(archive ?? absolute));
    }
  }
  assert(dependencies.size > 0, 'Empty compiler dependency graph');
  const dependencyManifest = [];
  for (const file of [...dependencies].sort()) {
    const sourceRelative = path.relative(path.join(ROOT, 'client'), file);
    const toolchainRelative = path.relative(toolchainRoot, file);
    assert((sourceRelative && !sourceRelative.startsWith('..') && !path.isAbsolute(sourceRelative)) ||
      (toolchainRelative && !toolchainRelative.startsWith('..') && !path.isAbsolute(toolchainRelative)),
    `Unauthorized build dependency: ${file}`);
    const bytes = await fs.readFile(file);
    dependencyManifest.push({ path: file, bytes: bytes.length, sha256: hash(bytes) });
  }
  const emitted = await fs.readFile(path.join(cmakeDirectory, 'client.wasm'));
  const wasm = bindHostAbi(emitted);
  const module = await WebAssembly.compile(wasm);
  const exports = WebAssembly.Module.exports(module);
  const imports = WebAssembly.Module.imports(module);
  const subsystemExports = ['experience_update', 'experience_state', 'web_arrival_step',
    'web_geometry_build', 'web_animation_step', 'web_cache_select', 'web_cache_reset', 'web_cache_invalidate',
    'web_render_frame', 'web_render_reset',
    'player_byte_render', 'player_render_reset', 'player_render_commands',
    'player_render_command_bytes', 'player_render_set_clock', 'player_byte_decode_prefix',
    'player_byte_decode_sparse', 'player_byte_reset_fields', 'player_byte_read_u32'];
  subsystemExports.push(
    'input_rectangle', 'input_rectangle_hit',
    'settings_reset', 'settings_readiness', 'settings_sequence', 'settings_page',
    'settings_advance', 'settings_alpha_step', 'settings_flush', 'settings_interactive', 'settings_hit', 'settings_pointer_press',
    'settings_pointer_move', 'settings_pointer_release', 'settings_value', 'settings_dirty',
    'settings_queue_count', 'settings_queue_read', 'settings_queue_pop');
  for (const [name, kind] of [['Nf', 'memory'], ['yg', 'table'], ['Of', 'function'],
    ['Qf', 'function'], ['Pf', 'function'], ...subsystemExports.map(name => [name, 'function'])]) {
    assert(exports.some(entry => entry.name === name && entry.kind === kind), `Missing ABI export ${name}`);
  }
  const diagnosticExports = ['experience_reset', 'numeric_round', 'numeric_power',
    'experience_cost', 'abi_format_year', 'abi_callback', 'abi_identity'];
  for (const name of diagnosticExports) {
    assert.equal(exports.some(entry => entry.name === name), config === 'diagnostic',
      `Diagnostic ABI ${name} has the wrong configuration`);
  }
  assert(imports.every(entry => config === 'diagnostic' && entry.module === 'a' &&
    entry.name === 'Ha' && entry.kind === 'function'), 'Unapproved candidate import');
  const files = await Promise.all((await sourceFiles(path.join(ROOT, 'client'))).map(async absolute => {
    const bytes = await fs.readFile(absolute);
    return { path: path.relative(ROOT, absolute), bytes: bytes.length, sha256: hash(bytes) };
  }));
  const manifest = {
    schema: 'florr.client-candidate/1', build: BUILD, configuration: config,
    maturity: 'subsystem-only', originalWasmRequired: false,
    wasm: { path: 'client.wasm', bytes: wasm.length, sha256: hash(wasm) },
    compiler: { version: version.trim(), path: compilerRealPath, cmake: cmakeVersion, executables,
      toolchain: toolchainPath, lockSha256: hash(await fs.readFile(path.join(ROOT, 'client/toolchain-lock.json'))) },
    buildDriver: { path: 'tools/client/recovery/build.mjs',
      sha256: hash(await fs.readFile(fileURLToPath(import.meta.url))) },
    inputs: files, dependencies: dependencyManifest, imports, exports,
    abi: { memory: 'Nf', table: 'yg', constructors: 'Of', allocate: 'Qf', release: 'Pf',
      pages: 4096, tableSlots: 18302, metadataAdaptations: ['table-export-name', 'table-fixed-capacity'],
      subsystemExports,
      diagnosticExports: config === 'diagnostic' ? diagnosticExports : [],
      experienceState: { total: 0, displayedLevel: 8, remainder: 16, bytes: 24 } },
    limitations: [
      'This is an independently compiled subsystem, not a replacement for the complete client.',
      'The original JS startup, remaining imports/exports and full rendering are not implemented.',
      'The allocator is the pinned Emscripten dlmalloc; original allocator semantic equivalence remains unaccepted.',
      'LLVM table name and fixed capacity are adapted in metadata only; no code or data section is rewritten.'
    ]
  };
  await fs.writeFile(path.join(directory, 'client.wasm'), wasm);
  await fs.writeFile(path.join(directory, 'manifest.json'), `${JSON.stringify(manifest, null, 2)}\n`);
  await fs.writeFile(path.join(directory, 'build.log'), `${configure}\n${compile}`);
  await fs.writeFile(path.join(directory, 'symbols.json'), `${JSON.stringify({
    schema: 'florr.client-symbol-map/1', build: BUILD, wasmSha256: manifest.wasm.sha256,
    mappings: [
      { originalFunction: 2544, source: 'client/core/experience.cpp', symbol: 'florr::client::core::update_experience',
        status: 'implemented', scope: 'isolated-state' },
      { originalFunction: 379, source: 'client/core/numeric.cpp', symbol: 'florr::client::core::round_away',
        status: 'implemented', scope: 'numeric' },
      { originalFunction: 481, source: 'client/core/numeric.cpp', symbol: 'florr::client::core::power',
        status: 'blocked', scope: 'pinned-libm-binding', gap: 'Full-domain bit equivalence is not established.' },
      { originalFunction: 1558, source: 'client/world/web_arrival.cpp',
        symbol: 'florr::client::world::advance_web_arrival', status: 'partial',
        scope: 'web-arrival-progress-only',
        gap: 'Only the Web progress scalar is implemented here, not the complete renderer.' },
      { originalFunction: 1558, source: 'client/world/web_geometry.cpp',
        symbol: 'florr::client::world::make_web_geometry', status: 'partial',
        scope: 'web-pre-stroke-path-geometry',
        gap: 'Native stroke generation, cache management and complete entity rendering remain separate.' },
      { originalFunction: 1558, source: 'client/world/web_animation.cpp',
        symbol: 'florr::client::world::advance_web_animation', status: 'partial',
        scope: 'web-progress-scale-and-alpha',
        gap: 'The wider world transform, original commands and full renderer remain unverified.' },
      { originalFunction: 2391, source: 'client/render/web_cache.cpp',
        symbol: 'florr::client::render::WebCache::select', status: 'partial',
        scope: 'web-fixed-bounds-cache-selection',
        gap: 'Context capability, tint, drawing, allocation and natural cache lifetime are not restored here.' },
      { originalFunction: 1558, source: 'client/render/web_render.cpp',
        symbol: 'florr::client::render::render_web_frame', status: 'partial',
        scope: 'isolated-web-native-commands',
        gap: 'Only the explicit unit-axis context and Web variant are restored, not the full entity renderer or natural entry.' },
      { originalFunction: 870, source: 'client/render/player_byte.cpp',
        symbol: 'florr::client::render::render_player_byte', status: 'partial',
        scope: 'isolated-native-command-generation',
        gap: 'Natural decoder/frame routes and wider root, view and list-binding transforms remain unverified.' },
      { originalFunction: 1568, source: 'client/net/player_byte_decode.cpp',
        symbol: 'florr::client::net::decode_player_byte_prefix', status: 'partial',
        scope: 'base-player-field-prefix-and-sparse-6-7-8',
        gap: 'Optional extensions, other sparse fields and complete entity lifecycle are not restored here.' },
      { originalFunction: 3969, source: 'client/ui/settings.cpp',
        symbol: 'florr::client::ui::advance_alpha', status: 'partial',
        scope: 'settings-page-alpha-and-interaction-gate',
        tests: ['tests/client/settings.test.mjs', 'tests/client/browser-recovery.test.mjs'],
        gap: 'Only the bounded state formula is restored; native Settings rendering and candidate browser entry are not.' },
      { originalFunction: 2421, source: 'client/ui/settings.cpp',
        symbol: 'florr::client::ui::flush', status: 'partial',
        scope: 'settings-fields-3-8-11-dirty-command43',
        tests: ['tests/client/settings.test.mjs'],
        gap: 'Other fields, full profile parsing, reliable transport and storage persistence are not restored.' },
      { originalFunction: 2224, source: 'client/input/settings_input.cpp',
        symbol: 'florr::client::input::release', status: 'partial',
        scope: 'fixed-settings-checkbox-fixture',
        tests: ['tests/client/settings.test.mjs'],
        gap: 'Fixed rectangles use natural click points, not recovered row geometry, native input registry or generation routing.' },
      { originalFunction: 418, source: 'client/input/rectangle.cpp',
        symbol: 'florr::client::input::rectangle', status: 'partial',
        scope: 'five-affine-25-by-25-rectangle-fixtures',
        tests: ['tests/client/settings.test.mjs'],
        gap: 'The isolated rectangle domain does not cover arbitrary original path construction or natural layout.' },
      { originalFunction: 949, source: 'client/input/rectangle.cpp',
        symbol: 'florr::client::input::contains', status: 'partial',
        scope: 'inclusive-convex-rectangle-hit-fixtures',
        tests: ['tests/client/settings.test.mjs'],
        gap: 'General native paths, clipping, degenerate transforms and full hit-test behavior remain unaccepted.' }
    ]
  }, null, 2)}\n`);
  return manifest;
}

async function main() {
  const args = process.argv.slice(2);
  if (args.length === 1 && args[0] === '--help') {
    console.log('Usage: node tools/client/recovery/build.mjs --config diagnostic|release --out <new-directory>');
    return;
  }
  const options = {};
  for (let index = 0; index < args.length; index += 2) {
    assert(['--config', '--out'].includes(args[index]), `Unsupported option: ${args[index]}`);
    assert(args[index + 1] && !args[index + 1].startsWith('--'), `Missing value for ${args[index]}`);
    assert(!Object.hasOwn(options, args[index].slice(2)), `Duplicate option: ${args[index]}`);
    options[args[index].slice(2)] = args[index + 1];
  }
  const result = await buildCandidate(options);
  console.log(`Built ${result.configuration} subsystem ${result.wasm.sha256} (${result.wasm.bytes} bytes).`);
}

if (process.argv[1] &&
    await fs.realpath(path.resolve(process.argv[1])).catch(() => undefined) === fileURLToPath(import.meta.url)) {
  main().catch(error => { console.error(error.stack); process.exitCode = 1; });
}
