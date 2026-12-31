import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { browserHostModules, embeddedBrowserAssetSources } from './bundle-browser-host.mjs';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../../..');
const BUILD = '52618caec8c835bda88ce34c17aa6214ef3f7f84';
const DEFAULT_CACHE = path.join(ROOT, 'build/client/emscripten-cache');
const BROWSER_ASSETS = [
  ['index.html', 'browser/index.html'],
];
const hash = bytes => createHash('sha256').update(bytes).digest('hex');

function run(command, args, options = {}) {
  const result = spawnSync(command, args, { cwd: ROOT, encoding: 'utf8',
    env: {
      ...process.env,
      EM_CACHE: process.env.EM_CACHE ?? DEFAULT_CACHE,
      EM_FROZEN_CACHE: process.env.EM_FROZEN_CACHE ?? '0',
    },
    ...options });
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
    else if (/\.(c|h|cpp|hpp|json|txt|js|mjs)$/.test(entry.name)) files.push(absolute);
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

export async function buildCandidate({
  config = 'diagnostic', runtime = 'standalone', out, compiler = 'em++',
}) {
  assert(['diagnostic', 'release'].includes(config), `Unsupported configuration: ${config}`);
  assert(['standalone', 'browser'].includes(runtime), `Unsupported runtime: ${runtime}`);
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
  const cacheRoot = path.resolve(process.env.EM_CACHE ?? DEFAULT_CACHE);
  if (!cacheRoot.startsWith(`${toolchainRoot}${path.sep}`) &&
      !cacheRoot.startsWith(`${ROOT}${path.sep}build${path.sep}`)) {
    throw new Error(`Emscripten cache must be under the SDK or workspace build tree: ${cacheRoot}`);
  }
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
    `-DCMAKE_CXX_COMPILER=${compilerRealPath}`, '-DCMAKE_EXPORT_COMPILE_COMMANDS=ON',
    ...(runtime === 'browser' ? ['-DCLIENT_RUNTIME=browser'] : [])]);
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
    const cacheRelative = path.relative(cacheRoot, file);
    assert((sourceRelative && !sourceRelative.startsWith('..') && !path.isAbsolute(sourceRelative)) ||
      (toolchainRelative && !toolchainRelative.startsWith('..') && !path.isAbsolute(toolchainRelative)) ||
      (cacheRelative && !cacheRelative.startsWith('..') && !path.isAbsolute(cacheRelative)),
    `Unauthorized build dependency: ${file}`);
    const bytes = await fs.readFile(file);
    dependencyManifest.push({ path: file, bytes: bytes.length, sha256: hash(bytes) });
  }
  const emitted = await fs.readFile(path.join(cmakeDirectory, 'client.wasm'));
  if (runtime === 'browser') {
    const js = await fs.readFile(path.join(cmakeDirectory, 'client.mjs'));
    const assets = await Promise.all(
      BROWSER_ASSETS.map(async ([file]) => {
        const bytes = await fs.readFile(path.join(cmakeDirectory, file));
        return { file, bytes };
      }));
    const module = await WebAssembly.compile(emitted);
    const exports = WebAssembly.Module.exports(module);
    const imports = WebAssembly.Module.imports(module);
    const { default: createRuntime } = await import(pathToFileURL(path.join(cmakeDirectory, 'client.mjs')).href);
    const instance = await createRuntime({ wasmBinary: emitted });
    assert.equal(typeof instance.createHomeApplication, 'function');
    const app = instance.createHomeApplication(bytes => {
      assert(bytes instanceof Uint8Array, 'Expected a typed drawing-command buffer');
    });
    assert.equal(typeof app.snapshot, 'function');
    assert.equal(app.snapshot().initialized, false);
    app.dispose();
    app.delete();
    const heapDescriptor = Object.getOwnPropertyDescriptor(instance, 'HEAPU8');
    assert(!heapDescriptor?.get || /not exported/.test(heapDescriptor.get.toString()),
      'The host must not export a usable heap interface');
    assert(exports.some(entry => entry.kind === 'memory'),
      'Missing Emscripten-owned browser memory');
    assert(!exports.some(entry => entry.kind === 'memory' && entry.name === 'Nf'),
      'Browser output must not use the standalone host ABI');
    const forbidden = /\/(?:host\/(?:original_canvas|abi\.cpp|linear_memory\.hpp|browser_runtime\.cpp|keyboard_runtime\.cpp|socket_runtime\.cpp|home_session_runtime\.cpp)|core\/memory\.[ch]pp)/;
    assert(dependencyManifest.every(dependency => !forbidden.test(dependency.path)),
      'The browser dependency graph contains a retired bridge');
    const inputs = new Set([
      ...dependencyManifest.filter(file => file.path.startsWith(`${ROOT}/client/`))
        .map(file => file.path),
      ...['CMakeLists.txt', 'toolchain-lock.json',
        ...browserHostModules.map(([, source]) => source),
        ...embeddedBrowserAssetSources,
        ...BROWSER_ASSETS.map(([, source]) => source)]
        .map(file => path.join(ROOT, 'client', file)),
    ]);
    inputs.add(fileURLToPath(new URL('./bundle-browser-host.mjs', import.meta.url)));
    const files = await Promise.all([...inputs].sort().map(async absolute => {
      const bytes = await fs.readFile(absolute);
      return { path: path.relative(ROOT, absolute), bytes: bytes.length, sha256: hash(bytes) };
    }));
    const compilation = JSON.parse(await fs.readFile(
      path.join(cmakeDirectory, 'compile_commands.json'), 'utf8'));
    const manifest = {
      schema: 'florr.client-browser-candidate/2', build: BUILD, configuration: config,
      maturity: 'homepage-in-progress', originalWasmRequired: false,
      homepageComplete: false, productionSelected: false,
      wasm: { path: 'client.wasm', bytes: emitted.length, sha256: hash(emitted) },
      js: { path: 'client.mjs', bytes: js.length, sha256: hash(js) },
      assets: assets.map(({ file, bytes }) => ({
        path: file, bytes: bytes.length, sha256: hash(bytes),
      })),
      embeddedAssets: files.filter(file =>
        embeddedBrowserAssetSources.some(source => file.path === `client/${source}`)),
      sources: compilation.map(entry => path.relative(ROOT, entry.file)).sort(),
      compiler: { version: version.trim(), path: compilerRealPath, cmake: cmakeVersion, executables,
        toolchain: toolchainPath, lockSha256: hash(await fs.readFile(path.join(ROOT, 'client/toolchain-lock.json'))) },
      buildDriver: { path: 'tools/client/recovery/build.mjs',
        sha256: hash(await fs.readFile(fileURLToPath(import.meta.url))) },
      inputs: files, dependencies: dependencyManifest, imports, exports,
      runtime: {
        framework: 'Emscripten', module: 'es6', environments: ['web', 'node'],
        constructors: 'generated-runtime', bindings: 'embind',
        publicExports: ['createHomeApplication', 'HomeAuthorization', 'HomeDiscovery',
          'UiDevice', 'KeyLocation'],
        memoryViews: [],
        metadataAdaptations: [],
        browserEntry: 'client.mjs',
        clientArtifacts: ['client.mjs', 'client.wasm'],
        resourceCarrier: 'client.mjs',
        linkedBrowserHosts: browserHostModules.map(([, source]) => `client/${source}`),
        authorizationFlow: 'project-preview-adapter',
        originalAuthorizationComplete: false,
        discoverySelection: 'native-ten-echo-race',
      },
      limitations: [
        'Homepage composition and its complete interactions are not yet accepted.',
        'This target has one generated Emscripten runtime and typed browser bindings.',
        'This optional artifact is not selected by the production client host.',
        'Complete account UI and WebAuthn login/linking are not yet accepted.',
        'HTTP policy/verify and same-origin discovery/socket URLs are preview adapters, not recovered original startup.',
        'Discovery JSON flat-hash iteration order and complete original request ownership remain unaccepted.',
      ],
    };
    await fs.writeFile(path.join(directory, 'client.wasm'), emitted);
    await fs.writeFile(path.join(directory, 'client.mjs'), js);
    for (const asset of assets) {
      await fs.mkdir(path.dirname(path.join(directory, asset.file)), { recursive: true });
      await fs.writeFile(path.join(directory, asset.file), asset.bytes);
    }
    await fs.writeFile(path.join(directory, 'manifest.json'), `${JSON.stringify(manifest, null, 2)}\n`);
    await fs.writeFile(path.join(directory, 'build.log'), `${configure}\n${compile}`);
    return manifest;
  }
  const wasm = bindHostAbi(emitted);
  const module = await WebAssembly.compile(wasm);
  const exports = WebAssembly.Module.exports(module);
  const imports = WebAssembly.Module.imports(module);
  const subsystemExports = ['experience_update', 'experience_state',
    'level_growth', 'level_base_health', 'level_body_damage',
    'level_health_with_talent', 'web_arrival_step',
    'web_geometry_build', 'web_animation_step', 'web_cache_select', 'web_cache_reset', 'web_cache_invalidate',
    'web_render_frame', 'web_render_reset',
    'player_byte_render', 'player_render_reset', 'player_render_commands',
    'player_render_command_bytes', 'player_render_set_clock', 'player_byte_decode_prefix',
    'player_byte_decode_sparse', 'player_byte_reset_fields', 'player_byte_read_u32',
    'player_frame_render'];
  subsystemExports.push(
    'account_authorization_reset', 'account_authorization_begin',
    'account_authorization_cancel', 'account_authorization_host_failed',
    'account_authorization_policy_response',
    'account_authorization_storage_response',
    'account_authorization_verification_response',
    'account_authorization_persistence_response',
    'account_authorization_link_cleanup_response',
    'account_authorization_use_guest', 'account_authorization_generation',
    'account_authorization_phase', 'account_authorization_action',
    'account_authorization_error', 'account_authorization_source',
    'account_authorization_storage', 'account_authorization_allow_guests',
    'account_authorization_bearer_verified',
    'account_authorization_can_start_session',
    'account_authorization_profile_ready',
    'account_authorization_token_length', 'account_authorization_token_copy',
    'client_keyboard_reset', 'client_keyboard_finish_frame',
    'client_keyboard_release_all', 'client_keyboard_held',
    'client_keyboard_pressed', 'client_keyboard_released',
    'client_keyboard_alt_held', 'client_keyboard_dispatch',
    'client_keyboard_attached', 'client_keyboard_attach', 'client_keyboard_detach',
    'tutorial_reset', 'tutorial_restore', 'tutorial_stage', 'tutorial_active',
    'tutorial_skip_completed', 'tutorial_advance_requested',
    'tutorial_request_advance', 'tutorial_advance', 'tutorial_finish',
    'tutorial_saved_key_size', 'tutorial_saved_key_copy',
    'tutorial_storage_key_copy',
    'input_rectangle', 'input_rectangle_hit',
    'settings_reset', 'settings_readiness', 'settings_sequence', 'settings_page',
    'settings_advance', 'settings_alpha_step', 'settings_flush', 'settings_interactive', 'settings_hit', 'settings_pointer_press',
    'settings_pointer_move', 'settings_pointer_release', 'settings_value', 'settings_dirty',
    'settings_queue_count', 'settings_queue_read', 'settings_queue_pop',
    'canvas_reset', 'canvas_command_size', 'canvas_command_data',
    'canvas_save', 'canvas_restore', 'canvas_fill_text',
    'canvas_create_path', 'canvas_release_path',
    'decimal_parse_signed32',
    'string_registry_reset', 'string_registry_reserve', 'string_registry_set',
    'string_registry_erase', 'string_registry_lookup', 'string_registry_lookup_value',
    'string_registry_translate', 'string_registry_size', 'string_registry_initialized',
    'string_registry_initialize_embedded', 'string_registry_initialize_count',
    'string_registry_missing_count', 'string_registry_missing_copy',
    'string_registry_key_copy', 'string_registry_locale_name_copy',
    'native_path_stroke_round', 'native_path_stroke_round_flattened',
    'numeric_format_four', 'numeric_stream_base',
    'numeric_parse_value', 'numeric_parse_end', 'numeric_parse_status',
    'numeric_shift_left', 'numeric_shift_right', 'numeric_scan_first_different');
  subsystemExports.push(
    'byte_memory_copy', 'byte_memory_move', 'byte_memory_fill',
    'byte_memory_compare', 'byte_memory_find', 'byte_memory_string_length',
    'byte_memory_compare_strings', 'byte_memory_compare_strings_n',
    'byte_memory_compare_ascii_folded', 'byte_memory_compare_ascii_folded_n',
    'byte_memory_decode_utf8',
    'array_copy_words_forward', 'array_reverse_bytes', 'array_reverse_words');
  subsystemExports.push(
    'localized_arguments_decode', 'localized_arguments_release', 'localized_arguments_error',
    'localized_arguments_count', 'localized_arguments_kind', 'localized_arguments_i32',
    'localized_arguments_u32', 'localized_arguments_f64', 'localized_arguments_string_copy',
    'localized_arguments_entity_kind', 'localized_arguments_entity_type',
    'localized_arguments_entity_rarity');
  subsystemExports.push(
    'world_state_reset', 'world_entity_install', 'world_entity_remove',
    'world_entity_contains', 'world_entity_count', 'world_entity_sparse',
    'world_entity_last_unknown_field', 'world_entity_last_packet_failed',
    'world_entity_last_packet_cursor', 'world_player_full',
    'world_player_sparse', 'world_player_byte', 'world_player_owner',
    'world_player_set_owner', 'world_player_last_unknown_field',
    'world_player_last_packet_failed', 'world_vitals_sparse',
    'world_vitals_present', 'world_vitals_health', 'world_vitals_shield',
    'world_vitals_flags', 'world_vitals_health_flags', 'world_vitals_mana',
    'world_vitals_last_unknown_field', 'world_vitals_last_packet_failed',
    'world_recharge_sparse', 'world_recharge_present', 'world_recharge_counter',
    'world_recharge_health', 'world_recharge_index',
    'world_recharge_last_unknown_field', 'world_recharge_last_packet_failed',
    'world_transform_sparse', 'world_transform_present', 'world_transform_x',
    'world_transform_y', 'world_transform_angle',
    'world_transform_last_unknown_field', 'world_transform_last_packet_failed',
    'world_set_primary',
    'world_web_attach', 'world_web_sparse', 'world_web_begin_update',
    'world_web_remove', 'world_web_present', 'world_web_value',
    'world_web_count', 'world_web_handle', 'world_web_render',
    'world_set_selection', 'world_set_collection', 'world_set_group',
    'world_set_current_map', 'world_current_map_ready', 'world_primary_handle',
    'world_selection_count', 'world_selection_handle', 'world_collection_count',
    'world_collection_handle', 'world_group_handle', 'world_group_active',
    'world_frame_count', 'world_frame_handle');
  subsystemExports.push(
    'localization_reset', 'localization_load_embedded', 'localization_load',
    'localization_load_skipped', 'localization_load_invalid', 'localization_select',
    'localization_locale_size', 'localization_locale_copy', 'localization_key_count',
    'localization_contains', 'localization_touch_input',
    'localization_alt_pressed', 'localization_random_seed',
    'localization_translate',
    'localization_format', 'localization_result_size', 'localization_result_copy',
    'localization_result_error', 'localization_result_errors');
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
  const wasiImports = ['fd_close', 'fd_write', 'fd_seek',
    'environ_sizes_get', 'environ_get'];
  assert(imports.every(entry => entry.kind === 'function' &&
    ((config === 'diagnostic' && entry.module === 'a' && entry.name === 'Ha') ||
     (entry.module === 'wasi_snapshot_preview1' && wasiImports.includes(entry.name)))),
  `Unapproved candidate import: ${JSON.stringify(imports)}`);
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
      runtimeInitialization: { entry: 'Of', reactor: '_initialize', once: true },
      runtimeImports: { wasi: 'preview1', environment: 'empty', preopenedDirectories: [] },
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
      { originalFunction: 1568, source: 'client/net/world_vitals_decode.cpp',
        symbol: 'florr::client::net::decode_world_vitals_field', status: 'partial',
        scope: 'typed-health-shield-flags-and-mana-sparse-fields',
        gap: 'The full component wire prefix and remaining player fields are not restored here.' },
      { originalFunction: 1568, source: 'client/net/recharge_decode.cpp',
        symbol: 'florr::client::net::decode_recharge_field', status: 'partial',
        scope: 'typed-slot-counter-health-and-index-sparse-fields',
        gap: 'Slot recharge timing, petal references and complete widget consumers remain separate.' },
      { originalFunction: 1568, source: 'client/net/world_transform_decode.cpp',
        symbol: 'florr::client::net::decode_transform_field', status: 'partial',
        scope: 'typed-position-and-angle-sparse-fields-with-interpolation',
        gap: 'Full transform wire prefix, map/parent packet references and natural frame entry remain incomplete.' },
      { originalFunction: 1568, source: 'client/world/world_sparse.cpp',
        symbol: 'florr::client::world::WorldState::apply_sparse', status: 'partial',
        scope: 'shared-entity-sparse-stream-for-recovered-components',
        gap: 'The world envelope, component installation stream and other sparse handlers remain incomplete.' },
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
    console.log('Usage: node tools/client/recovery/build.mjs --config diagnostic|release [--runtime standalone|browser] --out <new-directory>');
    return;
  }
  const options = {};
  for (let index = 0; index < args.length; index += 2) {
    assert(['--config', '--runtime', '--out'].includes(args[index]), `Unsupported option: ${args[index]}`);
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
