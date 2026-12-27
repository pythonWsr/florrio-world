import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { openCandidate } from './candidate-runner.mjs';
import { openOriginal } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';

const rows = [
  { name: 'receive-squad-invites', field: 8, x: 45, y: 247 },
  { name: 'hide-other-petals', field: 11, x: 45, y: 279 },
  { name: 'equip-drops', field: 3, x: 45, y: 310 },
];

const matrices = [[1, 0, 0, 1, 0, 0], [1, 0, 0, 1, 45, 279],
  [2, 0, 0, 0.5, 3, -7], [0, 1, -1, 0, 8, 16], [1, 0.25, -0.5, 1, 12.5, 8.75]];

const geometryExports = { observe_rectangle: 418, observe_path_cache: 471, observe_hit: 949 };

function bytes(candidate, pointer, length) {
  return Buffer.from(new Uint8Array(candidate.Nf.buffer, pointer, length));
}

function float32Bits(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.toString('hex');
}

function probeCoordinates(pointsHex, matrix) {
  assert.match(pointsHex, /^[0-9a-f]{64}$/);
  const data = Buffer.from(pointsHex, 'hex');
  const points = Array.from({ length: 4 }, (_, index) => ({
    x: data.readFloatLE(index * 8), y: data.readFloatLE(index * 8 + 4),
  }));
  assert(points.every(point => Number.isFinite(point.x) && Number.isFinite(point.y)));
  const coordinates = new Map();
  for (const item of [...points, ...points.map((first, index) => {
    const second = points[(index + 1) % points.length];
    return { x: (first.x + second.x) / 2, y: (first.y + second.y) / 2 };
  }), { x: matrix[4], y: matrix[5] }]) {
    for (const dx of [-1, 0, 1]) for (const dy of [-1, 0, 1]) {
      const x = Math.fround(item.x + dx), y = Math.fround(item.y + dy);
      coordinates.set(`${x},${y}`, { x, y });
    }
  }
  return [...coordinates.values()];
}

export async function observeSettingsGeometry() {
  const original = await openOriginal(geometryExports);
  const e = original.instance.exports, heap = new Uint8Array(e.Nf.buffer), view = new DataView(heap.buffer);
  const allocate = size => {
    const at = e.Qf(size);
    assert(at > 0 && at + size < heap.length);
    heap.fill(0, at, at + size);
    return at;
  };
  const output = allocate(432), context = allocate(256), reference = allocate(16), point = allocate(8);
  const observations = [];
  for (const matrix of matrices) {
    heap.fill(0, context, context + 256);
    matrix.forEach((value, index) => view.setFloat32(context + index * 4, value, true));
    e.observe_rectangle(output, context, -12.5, -12.5, 25, 25);
    e.observe_path_cache(reference, output + 4, 0);
    const pointsHex = bytes(e, output + 4, 32).toString('hex');
    const probes = [];
    for (const item of probeCoordinates(pointsHex, matrix)) {
      view.setFloat32(point, item.x, true);
      view.setFloat32(point + 4, item.y, true);
      probes.push({ ...item, hit: e.observe_hit(reference, point) });
    }
    observations.push({ matrix, rectangle: [-12.5, -12.5, 25, 25], pointsHex, probes });
  }
  assert.deepEqual(original.hostCalls, [], 'Rectangle construction/cache/hit must not invoke the host');
  return {
    schema: 'client.settings-geometry-original/1', build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
    functions: { rectangle: 418, pathCache: 471, pathHit: 949 },
    transformation: original.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    mode: 'original-isolated-function', hostCalls: original.hostCalls, observations,
    domain: 'The five declared finite invertible affine images of the original f2224 25-by-25 checkbox rectangle.',
    limitation: 'Externally prepared geometry is not proof of the natural Settings row layout or routing.',
  };
}

export async function compareSettingsGeometry(candidateDirectory, original) {
  assert.equal(original.schema, 'client.settings-geometry-original/1');
  assert.equal(original.build, BUILD);
  assert.equal(original.originalSha256, ORIGINAL_SHA);
  assert.equal(original.jsSha256, JS_SHA);
  const trusted = await openOriginal(geometryExports);
  assert.deepEqual(original.transformation, trusted.transformation, 'Settings geometry transformation changed');
  assert.equal(original.driverSha256, sha256(await fs.readFile(fileURLToPath(import.meta.url))));
  assert.deepEqual(original.functions, { rectangle: 418, pathCache: 471, pathHit: 949 });
  assert.equal(original.mode, 'original-isolated-function');
  assert.deepEqual(original.hostCalls, []);
  assert.equal(original.observations.length, matrices.length, 'Settings geometry case count changed');
  const candidate = await openCandidate(candidateDirectory), e = candidate.exports;
  const polygon = e.Qf(32), matrix = e.Qf(24), view = new DataView(e.Nf.buffer);
  const differences = [];
  let probes = 0;
  for (const [index, row] of original.observations.entries()) {
    assert.deepEqual(row.matrix, matrices[index], 'Settings geometry input changed');
    assert.deepEqual(row.rectangle, [-12.5, -12.5, 25, 25]);
    assert.deepEqual(row.probes.map(({ x, y }) => ({ x, y })), probeCoordinates(row.pointsHex, row.matrix),
      'Settings geometry probes are incomplete or changed');
    assert(row.probes.every(probe => probe.hit === 0 || probe.hit === 1), 'Invalid original hit result');
    row.matrix.forEach((value, offset) => view.setFloat32(matrix + offset * 4, value, true));
    e.input_rectangle(polygon, matrix, ...row.rectangle);
    const pointsHex = bytes(e, polygon, 32).toString('hex');
    if (pointsHex !== row.pointsHex) differences.push({ index, field: 'pointsHex', expected: row.pointsHex, pointsHex });
    for (const probe of row.probes) {
      const actual = e.input_rectangle_hit(polygon, probe.x, probe.y);
      if (actual !== probe.hit) differences.push({ index, field: 'hit', probe, actual });
      ++probes;
    }
  }
  e.Pf(polygon); e.Pf(matrix);
  return { schema: 'client.settings-geometry-comparison/1', configuration: candidate.manifest.configuration,
    candidateSha256: candidate.manifest.wasm.sha256, rectangles: original.observations.length, probes,
    exact: differences.length === 0, differences, semanticAcceptance: false };
}

export async function probeSettingsGeometryNegative(candidateDirectory) {
  const original = await openOriginal(geometryExports);
  const candidate = await openCandidate(candidateDirectory);
  const oe = original.instance.exports, ce = candidate.exports;
  const originalView = new DataView(oe.Nf.buffer), candidateView = new DataView(ce.Nf.buffer);
  const output = oe.Qf(432), context = oe.Qf(256), reference = oe.Qf(16), point = oe.Qf(8);
  const polygon = ce.Qf(32), matrix = ce.Qf(24);
  const points = [[0, 0], [100, 100], [-12.5, -12.5], [12.5, 12.5], [NaN, 0], [Infinity, 0]];
  const cases = [
    { name: 'zero', matrix: [0, 0, 0, 0, 0, 0] },
    { name: 'collinear', matrix: [1, 0, 0, 0, 0, 0] },
    { name: 'negative-orientation', matrix: [1, 0, 0, -1, 0, 0] },
    { name: 'signed-zero-identity', matrix: [1, -0, -0, 1, -0, -0] },
  ];
  for (let index = 0; index < 6; ++index) {
    for (const value of [NaN, Infinity, -Infinity]) {
      const affine = [1, 0, 0, 1, 0, 0];
      affine[index] = value;
      cases.push({ name: `nonfinite-${index}-${String(value)}`, matrix: affine });
    }
  }
  const observations = [];
  for (const row of cases) {
    new Uint8Array(oe.Nf.buffer).fill(0, output, output + 432);
    new Uint8Array(oe.Nf.buffer).fill(0, context, context + 256);
    row.matrix.forEach((value, index) => {
      originalView.setFloat32(context + index * 4, value, true);
      candidateView.setFloat32(matrix + index * 4, value, true);
    });
    oe.observe_rectangle(output, context, -12.5, -12.5, 25, 25);
    oe.observe_path_cache(reference, output + 4, 0);
    ce.input_rectangle(polygon, matrix, -12.5, -12.5, 25, 25);
    for (const [x, y] of points) {
      originalView.setFloat32(point, x, true);
      originalView.setFloat32(point + 4, y, true);
      const originalHit = oe.observe_hit(reference, point);
      const candidateHit = ce.input_rectangle_hit(polygon, x, y);
      observations.push({ name: row.name, xBits: float32Bits(x), yBits: float32Bits(y),
        originalHit, candidateHit });
    }
  }
  oe.Pf(output); oe.Pf(context); oe.Pf(reference); oe.Pf(point);
  ce.Pf(polygon); ce.Pf(matrix);
  return {
    schema: 'client.settings-geometry-negative/1',
    candidate: candidate.manifest.wasm.sha256,
    originalSha256: ORIGINAL_SHA,
    functions: { rectangle: 418, pathCache: 471, pathHit: 949 },
    transformation: original.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    cases: cases.map(({ name, matrix }) => ({ name, matrixBits: matrix.map(float32Bits) })),
    points: points.map(([x, y]) => ({ xBits: float32Bits(x), yBits: float32Bits(y) })),
    observations,
    exact: observations.every(row => row.originalHit === row.candidateHit),
    hostCalls: original.hostCalls,
    semanticAcceptance: false,
    limitation: 'Negative cases intentionally include degenerate and nonfinite inputs outside the accepted affine domain.',
  };
}

export async function probeSettingsAlpha(candidateDirectory) {
  const original = await openOriginal({ observe_expm1: 392, observe_nextafter: 388 });
  const candidate = await openCandidate(candidateDirectory);
  const oe = original.instance.exports, ce = candidate.exports;
  const rate = -(1 + Number.parseInt('5ea0304af4705', 16) / 16 ** 13) * 2 ** -6;
  const alphas = [0, -0, 2 ** -149, -(2 ** -149), 2 ** -126, 0.1, 0.5,
    0.8999999165534973, 0.8999999761581421, 0.9000000357627869, 1, -1, 2,
    Infinity, -Infinity, NaN].map(Math.fround);
  const elapsed = [0, -0, 2 ** -149, -(2 ** -149), 1e-12, 1, 16, 100, 1000,
    -1, -16, -1000, 1e30, -1e30, Infinity, -Infinity, NaN].map(Math.fround);
  const observations = [];
  for (const open of [false, true]) for (const alpha of alphas) for (const time of elapsed) {
    const target = open ? 1 : 0;
    const delta = oe.observe_expm1(time * rate);
    const weight = delta > 0 ? 0 : Math.min(-delta, 1);
    let expected = (target - alpha) * weight + alpha;
    if (weight > 0 && expected === alpha) expected = oe.observe_nextafter(alpha, target);
    expected = Math.fround(expected);
    const actual = ce.settings_alpha_step(alpha, time, open);
    observations.push({ open, alphaBits: float32Bits(alpha), elapsedBits: float32Bits(time),
      expectedBits: float32Bits(expected), actualBits: float32Bits(actual),
      exact: Object.is(expected, actual) || Number.isNaN(expected) && Number.isNaN(actual) });
  }
  assert.deepEqual(original.hostCalls, []);
  return { schema: 'client.settings-alpha-expression/1', candidate: candidate.manifest.wasm.sha256,
    originalSha256: ORIGINAL_SHA, functions: { expm1: 392, nextafter: 388 },
    transformation: original.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    cases: observations.length, observations,
    exact: observations.every(row => row.exact), semanticAcceptance: false,
    limitation: 'The f3969 expression is evaluated externally with original f392/f388, not by invoking the complete original frame function. NaN output payloads are not accepted as deterministic.' };
}

export async function probeSettingsInput(candidateDirectory) {
  const candidate = await openCandidate(candidateDirectory);
  const e = candidate.exports;
  e.settings_page(257);
  e.settings_advance(1000);
  assert.equal(e.settings_interactive(), 0);
  assert.equal(e.settings_value(259), 0xff);
  e.settings_reset();
  e.settings_readiness(1, 1, 1);
  e.settings_page(1);
  e.settings_advance(Number.NaN);
  assert.equal(e.settings_interactive(), 1);
  e.settings_reset();
  e.settings_readiness(1, 1, 1);
  e.settings_page(1);
  e.settings_advance(1000);
  assert.equal(e.settings_interactive(), 1);
  const destination = e.Qf(16);
  const observations = [];
  const readCommand = index => {
    const length = e.settings_queue_read(index, destination, 16);
    return { length, hex: bytes(e, destination, length).toString('hex') };
  };
  for (const row of rows) {
    for (const [dx, dy, expected] of [[0, 0, row.field], [-12.5, 0, row.field],
      [12.5, 0, row.field], [12.5001, 0, -1], [0, 12.5001, -1]]) {
      assert.equal(e.settings_hit(row.x + dx, row.y + dy), expected,
        `${row.name} hit boundary ${dx},${dy}`);
    }
    assert.equal(e.settings_pointer_press(row.x, row.y), row.field);
    assert.equal(e.settings_pointer_release(row.x, row.y), row.field);
    e.settings_flush();
    const queueIndex = e.settings_queue_count() - 1;
    observations.push({ ...row, value: e.settings_value(row.field),
      dirty: e.settings_dirty(), queueCount: e.settings_queue_count(),
      command: readCommand(queueIndex) });
  }
  assert.equal(observations[0].command.hex, '032b0409010001');
  assert.equal(observations[1].command.hex, '042b040a010101');
  assert.equal(observations[2].command.hex, '052b0402010001');
  e.settings_pointer_press(45, 279);
  e.settings_pointer_move(200, 400);
  assert.equal(e.settings_pointer_release(200, 400), -1);
  assert.equal(e.settings_queue_count(), 3);
  e.settings_page(0);
  assert.equal(e.settings_interactive(), 0);
  assert.equal(e.settings_hit(45, 279), -1);
  e.settings_page(1);
  e.settings_advance(1000);
  e.settings_readiness(0, 1, 1);
  assert.equal(e.settings_pointer_press(45, 279), 11);
  assert.equal(e.settings_pointer_release(45, 279), 11);
  e.settings_flush();
  assert.equal(e.settings_queue_count(), 3);
  assert.equal(e.settings_dirty(), 1);
  e.settings_readiness(1, 1, 1);
  e.settings_flush();
  assert.equal(e.settings_queue_count(), 4);
  while (e.settings_queue_count()) e.settings_queue_pop();
  assert.equal(e.settings_dirty(), 0);

  e.settings_reset();
  e.settings_sequence(127);
  e.settings_readiness(1, 1, 1);
  e.settings_page(1);
  e.settings_advance(0);
  assert.equal(e.settings_interactive(), 0);
  e.settings_advance(-100);
  assert.equal(e.settings_interactive(), 0);
  e.settings_advance(1000);
  for (const row of rows) {
    e.settings_pointer_press(row.x, row.y);
    assert.equal(e.settings_pointer_release(row.x, row.y), row.field);
  }
  assert.equal(e.settings_queue_count(), 0);
  assert.equal(e.settings_dirty(), 1);
  e.settings_flush();
  assert.equal(e.settings_queue_count(), 1);
  const groupedCommand = readCommand(0);
  assert.equal(groupedCommand.hex, '7f2b0a02010004010002010101');
  assert.equal(e.settings_queue_read(0, destination, 1), 0);
  assert.equal(e.settings_queue_read(1, destination, 16), 0);
  e.settings_pointer_press(45, 247);
  assert.equal(e.settings_pointer_release(45, 247), 8);
  e.settings_flush();
  const nextCommand = readCommand(1);
  assert.equal(nextCommand.hex, '80012b0409010101');
  e.settings_flush();
  assert.equal(e.settings_queue_count(), 2);
  while (e.settings_queue_count()) e.settings_queue_pop();

  e.settings_readiness(1, 1, 0);
  e.settings_pointer_press(45, 279);
  assert.equal(e.settings_pointer_release(45, 279), -1);
  assert.equal(e.settings_dirty(), 0);
  assert.equal(e.settings_queue_count(), 0);

  e.settings_reset();
  e.settings_readiness(1, 1, 1);
  e.settings_page(1);
  e.settings_advance(1000);
  assert.equal(e.settings_pointer_release(45, 279), -1);
  e.settings_pointer_press(200, 400);
  assert.equal(e.settings_pointer_release(45, 279), -1);
  e.settings_pointer_press(45, 279);
  e.settings_page(0);
  assert.equal(e.settings_pointer_release(45, 279), -1);
  e.settings_page(1);
  assert.equal(e.settings_pointer_release(45, 279), -1);
  assert.equal(e.settings_dirty(), 0);
  for (let toggle = 0; toggle < 2; ++toggle) {
    e.settings_pointer_press(45, 279);
    e.settings_pointer_release(45, 279);
  }
  assert.equal(e.settings_value(11), 0);
  assert.equal(e.settings_dirty(), 1);
  e.settings_flush();
  const toggledBackCommand = readCommand(0);
  assert.equal(toggledBackCommand.hex, '032b040a010001');

  e.settings_reset();
  e.settings_readiness(1, 1, 1);
  e.settings_page(1);
  e.settings_advance(1000);
  e.settings_sequence(0xffffffff);
  for (let index = 0; index < 2; ++index) {
    e.settings_pointer_press(45, 279);
    e.settings_pointer_release(45, 279);
    e.settings_flush();
  }
  const sequenceWrap = [readCommand(0), readCommand(1)];
  assert.deepEqual(sequenceWrap.map(row => row.hex),
    ['ffffffff0f2b040a010101', '002b040a010001']);

  e.settings_reset();
  e.settings_readiness(1, 1, 1);
  e.settings_page(1);
  e.settings_advance(1000);
  for (let index = 0; index < 16; ++index) {
    e.settings_pointer_press(45, 279);
    e.settings_pointer_release(45, 279);
    e.settings_flush();
  }
  for (let index = 0; index < 8; ++index) e.settings_queue_pop();
  for (let index = 0; index < 8; ++index) {
    e.settings_pointer_press(45, 279);
    e.settings_pointer_release(45, 279);
    e.settings_flush();
  }
  const ringCommands = Array.from({ length: 16 }, (_, index) => readCommand(index).hex);
  assert.deepEqual(ringCommands, Array.from({ length: 16 }, (_, index) =>
    `${(index + 11).toString(16).padStart(2, '0')}2b040a01${index % 2 ? '00' : '01'}01`));
  e.settings_pointer_press(45, 279);
  e.settings_pointer_release(45, 279);
  assert.throws(() => e.settings_flush(), WebAssembly.RuntimeError);
  assert.equal(e.settings_queue_count(), 16);
  assert.equal(e.settings_dirty(), 1);
  assert.deepEqual(Array.from({ length: 16 }, (_, index) => readCommand(index).hex), ringCommands);
  e.settings_queue_pop();
  e.settings_flush();
  assert.equal(readCommand(15).hex, '1b2b040a010101');
  e.Pf(destination);
  return {
    schema: 'client.settings-input-observation/1',
    candidate: candidate.manifest.wasm.sha256,
    domain: 'bounded-settings-rows',
    rows,
    observations,
    groupedCommand,
    nextCommand,
    toggledBackCommand,
    sequenceWrap,
    negative: {
      dragOutRelease: true,
      closedPanelHit: true,
      readinessGate: true,
      queueDrained: true,
      alphaGate: true,
      initializedGuard: true,
      noDuplicateFlush: true,
      queueReadBounds: true,
      pageWidthGuard: true,
      unknownFieldGuard: true,
      nanAlphaGate: true,
      cancelConsumesPress: true,
      toggleBackRetainsDirty: true,
      queueRingOrder: true,
      queueOverflowPreservesCommandsAndDirty: true,
    },
    limitations: [
      'The three fixed 25-by-25 rows use natural click points, not independently recovered row geometry.',
      'The queue bytes are the observed command-43 sparse boolean shape; this is not a complete settings schema.',
      'No candidate browser startup or full original renderer equivalence is claimed.',
    ],
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Usage: settings-input-probe.mjs --candidate <directory>');
  assert.equal(process.argv[2], '--candidate', 'Usage: settings-input-probe.mjs --candidate <directory>');
  const report = await probeSettingsInput(process.argv[3]);
  process.stdout.write(`${JSON.stringify(report, null, 2)}\n`);
}
