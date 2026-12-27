import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { readFile } from 'node:fs/promises';
import { test } from 'node:test';
import { parse } from 'acorn';
import { commandOperands, decodeCanvasCommands } from '../../tools/client/recovery/canvas-commands.mjs';
import { extractCommandInterpreter, replayCommandScenarios,
  validateCommandScenarios } from '../../tools/client/recovery/canvas-command-replay.mjs';
import { probeWebArrival } from '../../tools/client/recovery/world-probe.mjs';
import { compareWebPixels } from '../../tools/client/recovery/web-render-compare.mjs';

const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const walk = (node, visit) => {
  if (!node || typeof node !== 'object') return;
  visit(node);
  for (const value of Object.values(node)) {
    if (Array.isArray(value)) value.forEach(child => walk(child, visit));
    else if (value && typeof value === 'object') walk(value, visit);
  }
};
const replaceCommands = (frame, bytes) => ({
  ...frame, commandBytes: bytes.length, commandSha256: hash(bytes), commandsHex: bytes.toString('hex'),
});
const surface = (report, id, frame, resource = 0) =>
  report.results.find(scenario => scenario.id === id).frames[frame].surfaces
    .find(value => value.id === resource && value.phase === 'frame');

test('typed command lengths agree with all 77 frozen interpreter cases and reject truncated operands', async () => {
  const bytes = await readFile(new URL('../../reference/52618cae/client.js', import.meta.url));
  const interpreter = extractCommandInterpreter(bytes);
  assert.deepEqual(interpreter.functions.map(value => value.name).sort(), ['$b', 'Hd', 'Th', 'aa'].sort());
  const tree = parse(interpreter.source, { ecmaVersion: 'latest' });
  const switches = [];
  walk(tree, node => {
    if (node.type === 'SwitchStatement' && node.cases.length === 78) switches.push(node);
  });
  assert.equal(switches.length, 1);
  const readers = { c: 'b', d: 'u', e: 'i', f: 'f', h: 's', n: 'z' };
  for (const branch of switches[0].cases.filter(value => value.test)) {
    const reads = [];
    walk(branch, node => {
      if (node.type === 'CallExpression' && readers[node.callee.name]) reads.push(node);
    });
    const opcode = branch.test.value;
    const format = reads.sort((a, b) => a.start - b.start).map(node => readers[node.callee.name]).join('') +
      (opcode === 51 ? 'p' : '');
    assert.equal(commandOperands[opcode], format, `Original opcode ${opcode}`);
    const body = [];
    for (const type of format) {
      if (type === 'b' || type === 's') body.push(Buffer.alloc(1));
      else if (!['p', 'z'].includes(type)) body.push(Buffer.alloc(4));
    }
    const encoded = Buffer.concat([Buffer.from([opcode]), ...body]);
    assert.equal(decodeCanvasCommands(encoded)[0].bytes, encoded.length);
    if (encoded.length > 1) assert.throws(() => decodeCanvasCommands(encoded.subarray(0, -1)));
  }
  assert.equal(commandOperands.length, 77);
  assert.throws(() => decodeCanvasCommands(Buffer.from([77])), /Unknown canvas command/);
  const wrong = Buffer.from(bytes);
  wrong[0] ^= 1;
  assert.throws(() => extractCommandInterpreter(wrong), /frozen original/);
});

test('canvas fixture validation refuses empty, missing, reordered and changed frame bytes', () => {
  const frame = replaceCommands({ frame: 0 }, Buffer.from([14, 0, 0, 0, 0]));
  const valid = [{ id: 'native', frames: [frame] }];
  validateCommandScenarios(valid);
  for (const scenarios of [[], [{ id: 'native', frames: [] }], [...valid, ...valid],
    [{ id: 'native', frames: [{ ...frame, frame: 1 }] }],
    [{ id: 'native', frames: [{ ...frame, commandBytes: 0 }] }],
    [{ id: 'native', frames: [{ ...frame, commandSha256: '0'.repeat(64) }] }],
    [{ id: 'native', frames: [replaceCommands({ frame: 0 }, Buffer.from([6, 0]))] }]]) {
    assert.throws(() => validateCommandScenarios(scenarios));
  }
});

test('actual native Web commands yield stable layers and real one-pixel, omitted-draw and timing faults', async () => {
  const original = await probeWebArrival({ rootTranslation: [128, 128] });
  const normal = original.observations.find(value =>
    !value.arriving && value.value === 0 && value.scheduleName === 'fixed-16ms');
  const animated = original.observations.find(value =>
    value.arriving && value.value === 3 && value.scheduleName === 'fixed-16ms');
  const plain = normal.frames.slice(0, 5), arrivals = animated.frames.slice(0, 5);
  const missing = structuredClone(plain);
  const bytes = Buffer.from(missing[0].commandsHex, 'hex');
  const draw = decodeCanvasCommands(bytes).find(value => value.opcode === 36 && value.operands[0].value === 0);
  assert(draw);
  missing[0] = replaceCommands(missing[0], Buffer.concat([
    bytes.subarray(0, draw.offset), bytes.subarray(draw.offset + draw.bytes),
  ]));
  const shifted = structuredClone(plain);
  const moved = Buffer.from(shifted[1].commandsHex, 'hex');
  const matrix = decodeCanvasCommands(moved).find(value => value.opcode === 6 && value.operands[0].value === 0);
  assert(matrix);
  moved.writeFloatLE(matrix.operands[5].value + 1, matrix.operands[5].offset);
  shifted[1] = replaceCommands(shifted[1], moved);
  const timing = structuredClone(arrivals);
  const faded = Buffer.from(timing[1].commandsHex, 'hex');
  const alpha = decodeCanvasCommands(faded).filter(value => value.opcode === 25 && value.operands[0].value === 0).at(-1);
  assert(alpha);
  faded.writeFloatLE(0, alpha.operands[1].offset);
  timing[1] = replaceCommands(timing[1], faded);
  const report = await replayCommandScenarios({ repeat: 3, scenarios: [
    { id: 'native', frames: plain }, { id: 'arrivals', frames: arrivals },
    { id: 'missing-offscreen-draw', frames: missing }, { id: 'one-device-pixel', frames: shifted },
    { id: 'wrong-animation-frame', frames: timing },
  ] });
  assert.equal(report.stable, true);
  assert.equal(report.comparedFrames, 25);
  assert(surface(report, 'native', 0).alphaPixels > 0);
  assert.equal(surface(report, 'missing-offscreen-draw', 0).alphaPixels, 0);
  assert.notEqual(surface(report, 'native', 0).rgbaSha256,
    surface(report, 'missing-offscreen-draw', 0).rgbaSha256);
  assert.notEqual(surface(report, 'native', 1).rgbaSha256, surface(report, 'one-device-pixel', 1).rgbaSha256);
  assert.equal(surface(report, 'native', 0, 1).rgbaSha256,
    surface(report, 'missing-offscreen-draw', 0, 1).rgbaSha256);
  assert.notEqual(surface(report, 'arrivals', 1).rgbaSha256,
    surface(report, 'wrong-animation-frame', 1).rgbaSha256);
  for (const frame of [0, 2, 3, 4]) {
    assert.equal(surface(report, 'native', frame).rgbaSha256, surface(report, 'one-device-pixel', frame).rgbaSha256);
  }
  const candidate = structuredClone(report);
  candidate.repeat = 1;
  assert.equal(compareWebPixels(report, candidate).equal, true);
  const rootIndex = candidate.results[0].frames[1].surfaces.findIndex(value =>
    value.id === 0 && value.phase === 'frame');
  candidate.results[0].frames[1].surfaces[rootIndex].rgbaSha256 =
    surface(report, 'one-device-pixel', 1).rgbaSha256;
  const difference = compareWebPixels(report, candidate);
  assert.equal(difference.mismatches, 1);
  assert.equal(difference.comparedCount, 25);
  assert.equal(difference.firstDifference.scenario, 'native');
  assert.equal(difference.firstDifference.frame, 1);
  assert.equal(difference.firstDifference.field, `surfaces.${rootIndex}.rgbaSha256`);
  const incomplete = structuredClone(report);
  incomplete.results[0].frames.pop();
  assert.throws(() => compareWebPixels(report, incomplete), /Missing or extra pixel frames/);
  assert.throws(() => compareWebPixels({ ...report, repeat: 1 }, report), /three calibrated/);
  const wrongEnvironment = structuredClone(report);
  wrongEnvironment.environment.dpr = 2;
  assert.throws(() => compareWebPixels(report, wrongEnvironment), /Incompatible pixel environment/);
});
