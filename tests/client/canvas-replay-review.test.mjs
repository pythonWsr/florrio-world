import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { test } from 'node:test';
import { replayCommandScenarios } from '../../tools/client/recovery/canvas-command-replay.mjs';
import { compareWebPixels, validatePixelReplayReport } from '../../tools/client/recovery/web-render-compare.mjs';

const word = (value, method) => {
  const bytes = Buffer.alloc(4);
  bytes[method](value);
  return bytes;
};
const u32 = value => word(value, 'writeUInt32LE');
const i32 = value => word(value, 'writeInt32LE');
const f32 = value => word(value, 'writeFloatLE');
const command = (opcode, ...operands) => Buffer.concat([Buffer.from([opcode]), ...operands]);
const frame = (bytes, index) => ({
  frame: index, commandBytes: bytes.length, commandsHex: bytes.toString('hex'),
  commandSha256: createHash('sha256').update(bytes).digest('hex'),
});
const omitFromBoth = (report, update) => {
  const original = structuredClone(report), candidate = structuredClone(report);
  candidate.repeat = 1;
  update(original);
  update(candidate);
  return [original, candidate];
};

test('native canvas destruction and reuse retain pixel history and reject incomplete replay reports', async () => {
  const create = command(0, u32(1), u32(16), u32(16), Buffer.from([2]));
  const draw = command(19, u32(1), f32(0), f32(0), f32(8), f32(8));
  const destroy = command(1, u32(1));
  const report = await replayCommandScenarios({ repeat: 3, scenarios: [{
    id: 'destroy-reuse',
    frames: [Buffer.concat([create, draw]), destroy, Buffer.concat([create, draw])].map(frame),
  }] });
  const frames = report.results[0].frames;
  const surface = (index, phase) => frames[index].surfaces.find(value => value.id === 1 &&
    value.phase === phase);
  assert.equal(surface(0, 'frame').alphaPixels, 64);
  assert.equal(surface(1, 'before-resize').rgbaSha256, surface(0, 'frame').rgbaSha256);
  assert(!surface(1, 'frame'));
  assert.deepEqual(frames[1].lifecycle.map(value => value.kind), ['resize', 'resize', 'destroy', 'unbind']);
  assert.equal(surface(2, 'frame').generation, 2);
  assert.notEqual(surface(2, 'frame').serial, surface(0, 'frame').serial);
  assert.equal(surface(2, 'frame').rgbaSha256, surface(0, 'frame').rgbaSha256);
  assert(frames.every(value => value.surfaces.some(item => item.serial === 0 && item.phase === 'frame')));
  const candidate = structuredClone(report);
  candidate.repeat = 1;
  assert.equal(compareWebPixels(report, candidate).equal, true);

  for (const key of ['role', 'interpreter', 'driverSha256', 'driverDependencies', 'parser',
    'browserVersion', 'browserExecutableSha256', 'environment', 'fixtureSha256', 'scenarioCount']) {
    const pair = omitFromBoth(report, value => { delete value[key]; });
    assert.throws(() => compareWebPixels(...pair), `Both reports omitted ${key}`);
  }
  const mutations = [
    value => { value.role = 'different-renderer'; },
    value => { value.results[0].id = ''; },
    value => { delete value.results[0].frames[0].commandBytes; },
    value => { delete value.results[0].frames[0].lifecycle; },
    value => { value.results[0].frames[0].surfaces = []; },
    value => {
      value.results[0].frames[0].surfaces = value.results[0].frames[0].surfaces
        .filter(item => item.serial !== 0);
    },
    value => {
      value.results[0].frames[2].surfaces = value.results[0].frames[2].surfaces
        .filter(item => item.id !== 1);
    },
    value => { delete value.results[0].frames[0].surfaces[0].rgbaSha256; },
  ];
  mutations.forEach((mutate, index) => {
    assert.throws(() => compareWebPixels(...omitFromBoth(report, mutate)), `Invalid report mutation ${index}`);
  });
  const differentInput = structuredClone(candidate);
  differentInput.fixtureSha256 = 'f'.repeat(64);
  assert.throws(() => compareWebPixels(report, differentInput), 'Different command input fixtures');
});

test('native temporary layers, repeated resize snapshots and root aliases remain valid', async () => {
  const draw = id => command(19, u32(id), f32(0), f32(0), f32(8), f32(8));
  const scenarios = [
    { id: 'native-layer', bytes: [
      Buffer.concat([command(75, u32(0), i32(0), i32(0), u32(16), u32(16)), draw(0)]),
      command(76, u32(0)),
    ] },
    { id: 'resize', bytes: [
      Buffer.concat([command(0, u32(1), u32(16), u32(16), Buffer.from([2])), draw(1)]),
      command(7, u32(1), u32(32), u32(32)),
    ] },
    { id: 'root-alias', bytes: [
      Buffer.concat([command(53, u32(1), Buffer.from('canvas\0'), Buffer.from([1])), draw(1)]),
      Buffer.alloc(0),
    ] },
  ].map(({ id, bytes }) => ({ id, frames: bytes.map(frame) }));
  const report = await replayCommandScenarios({ scenarios, repeat: 1 });
  validatePixelReplayReport(report);
  const layers = report.results[0].frames;
  assert.equal(layers[0].surfaces.filter(value => value.id === 0 && value.phase === 'frame').length, 2);
  assert.equal(layers[1].surfaces.filter(value => value.phase === 'frame').length, 1);
  const resize = report.results[1].frames[1];
  assert.equal(resize.surfaces.filter(value => value.phase === 'before-resize').length, 2);
  const alias = report.results[2].frames[0];
  assert.equal(alias.surfaces.length, 1);
  assert.equal(alias.surfaces[0].serial, 0);
  assert.deepEqual(alias.lifecycle, [{ frame: 0, kind: 'bind', id: 1, generation: 1, serial: 0 }]);
});
