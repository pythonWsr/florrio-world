import assert from 'node:assert/strict';
import test from 'node:test';
import { parseWasm } from '../../tools/client/recovery/wasm-inventory.mjs';
import { analyzeFunction, flowOptions, sourceValues, traceValue } from '../../tools/client/recovery/value-flow.mjs';

const unsigned = value => {
  const bytes = [];
  do {
    bytes.push((value & 127) | (value > 127 ? 128 : 0));
    value >>>= 7;
  } while (value);
  return bytes;
};
const signed = value => {
  const bytes = [];
  do {
    const byte = value & 127;
    value >>= 7;
    const done = (value === 0 && !(byte & 64)) || (value === -1 && (byte & 64));
    bytes.push(byte | (done ? 0 : 128));
    if (done) break;
  } while (true);
  return bytes;
};
const vector = rows => [...unsigned(rows.length), ...rows.flat()];
const section = (id, bytes) => [id, ...unsigned(bytes.length), ...bytes];
const text = value => [...unsigned(value.length), ...Buffer.from(value)];
const type = (parameters, results) => [0x60, ...vector(parameters.map(x => [x])), ...vector(results.map(x => [x]))];
const i32 = value => [0x41, ...signed(value)];
const get = index => [0x20, ...unsigned(index)];
const set = index => [0x21, ...unsigned(index)];
const call = index => [0x10, ...unsigned(index)];
const load = offset => [0x28, 2, ...unsigned(offset)];
const load8 = offset => [0x2d, 0, ...unsigned(offset)];
function fixture({ types = [type([], [])], functions, imports = [], table = false }) {
  const bodies = functions.map(fn => {
    const locals = vector((fn.locals ?? []).map(([count, kind]) => [...unsigned(count), kind]));
    const bytes = [...locals, ...fn.code.flat(), 0x0b];
    return [...unsigned(bytes.length), ...bytes];
  });
  const bytes = Buffer.from([0, 97, 115, 109, 1, 0, 0, 0,
    ...section(1, vector(types)),
    ...(imports.length ? section(2, vector(imports.map((kind, i) => [...text('env'), ...text(`f${i}`), 0, kind]))) : []),
    ...section(3, vector(functions.map(fn => unsigned(fn.type ?? 0)))),
    ...(table ? section(4, vector([[0x70, 0, 2]])) : []),
    ...section(5, vector([[0, 1]])),
    ...section(7, vector([[...text('run'), 0, ...unsigned(imports.length)]])),
    ...section(10, vector(bodies)),
  ]);
  return parseWasm(bytes, { build: 'flow-fixture' });
}
const operation = (flow, predicate) => flow.operations.find(predicate);
const resultOf = (flow, predicate) => operation(flow, predicate)[3][0];
const originals = (flow, value) => traceValue(flow, value).frontiers.map(id => {
  const record = flow.values[id];
  if (record[0] === 0) return `parameter:${record[1]}`;
  if (record[0] === 1) return `local-zero:${record[1]}`;
  const op = flow.operations[record[1]];
  return `opcode:${op[1]}:offset:${op[0]}`;
});

test('local reaching definitions merge both branches and preserve overwritten/zero definitions', () => {
  const module = fixture({ types: [type([0x7f], [0x7f])], functions: [{
    locals: [[1, 0x7f]], code: [get(0), [0x04, 0x40], i32(11), set(1),
      [0x05], i32(22), set(1), [0x0b], get(1)],
  }] });
  const flow = analyzeFunction(module, 0);
  const output = flow.edges.find(edge => edge.kind === 'function-exit').arguments[0];
  const offsets = traceValue(flow, output).frontiers.map(id => flow.operations[flow.values[id][1]][0]);
  const constants = flow.operations.filter(op => op[1] === 0x41).map(op => op[0]);
  assert.deepEqual(offsets.sort((a, b) => a - b), constants.sort((a, b) => a - b));
  assert(flow.phis.some(phi => phi[2] === 1 && phi[4].length === 2));

  const overwrite = fixture({ types: [type([], [0x7f])], functions: [{
    locals: [[1, 0x7f]], code: [i32(1), set(0), i32(2), set(0), get(0)],
  }] });
  const replaced = analyzeFunction(overwrite, 0);
  assert.equal(originals(replaced, replaced.edges.find(edge => edge.kind === 'function-exit').arguments[0]).length, 1);
  const zero = fixture({ types: [type([], [0x7f])], functions: [{ locals: [[1, 0x7f]], code: [get(0)] }] });
  const initial = analyzeFunction(zero, 0);
  assert.deepEqual(originals(initial, initial.edges.find(edge => edge.kind === 'function-exit').arguments[0]), ['local-zero:0']);
});

test('structured value results, branch arguments and br_if fallthrough retain correct stack slots', () => {
  const module = fixture({ types: [type([0x7f], [0x7f])], functions: [{
    code: [[0x02, 0x7f], i32(7), get(0), [0x0d, 0], [0x1a], i32(8), [0x0b]],
  }] });
  const flow = analyzeFunction(module, 0);
  const branch = flow.edges.find(edge => edge.kind === 'branch');
  assert.equal(branch.arity, 1);
  assert.equal(branch.arguments.length, 1);
  const result = flow.edges.find(edge => edge.kind === 'function-exit').arguments[0];
  const frontiers = traceValue(flow, result).frontiers;
  assert.equal(frontiers.length, 2);
  assert(frontiers.every(id => flow.operations[flow.values[id][1]][1] === 0x41));

  const ifValue = fixture({ types: [type([0x7f], [0x7f])], functions: [{
    code: [get(0), [0x04, 0x7f], i32(3), [0x05], i32(4), [0x0b]],
  }] });
  const merged = analyzeFunction(ifValue, 0);
  assert.equal(traceValue(merged, merged.edges.find(edge => edge.kind === 'function-exit').arguments[0]).frontiers.length, 2);
});

test('loop-carried locals form cyclic phis and explicit traps exclude unreachable instructions', () => {
  const module = fixture({ types: [type([0x7f], [0x7f])], functions: [{
    code: [[0x03, 0x40], get(0), i32(1), [0x6a], set(0), get(0), [0x0d, 0], [0x0b], get(0)],
  }] });
  const flow = analyzeFunction(module, 0);
  const output = flow.edges.find(edge => edge.kind === 'function-exit').arguments[0];
  const traced = traceValue(flow, output);
  assert.equal(traced.complete, true);
  assert(traced.frontiers.some(id => flow.values[id][0] === 0));
  assert(flow.phis.some(phi => phi[2] === 1 && phi[4].length === 2));
  assert.equal(traceValue(flow, output, { maxValues: 1 }).complete, false);

  const deadModule = fixture({ types: [type([], [0x7f])], functions: [{
    code: [[0x02, 0x7f], i32(5), [0x0c, 0], i32(99), [0x00], [0x0b]],
  }] });
  const dead = analyzeFunction(deadModule, 0);
  assert.equal(dead.operations.filter(op => op[1] === 0x41).length, 1);
  assert(dead.counts.structurallyUnreachableInstructions > 0);
  assert.equal(traceValue(dead, dead.edges.find(edge => edge.kind === 'function-exit').arguments[0]).frontiers.length, 1);
});

test('multi-value block/loop parameters and br_table labels transfer arguments without frame temporaries', () => {
  const module = fixture({ types: [type([0x7f], [0x7f]), type([0x7f], [0x7f])], functions: [{
    code: [i32(3), [0x02, 1], i32(4), [0x6a], get(0), [0x0e, 2, 0, 0, 0], [0x0b]],
  }] });
  const flow = analyzeFunction(module, 0);
  const branch = flow.edges.filter(edge => ['case', 'default'].includes(edge.kind));
  assert.equal(branch.length, 3);
  assert(branch.every(edge => edge.arguments.length === 1 && edge.base === 0));
  assert(branch.every(edge => edge.arguments[0] === branch[0].arguments[0]));
  assert.equal(traceValue(flow, flow.edges.find(edge => edge.kind === 'function-exit').arguments[0]).frontiers.length, 2);
});

test('call arguments and pointer-load address chains are indexed without inventing memory aliases', () => {
  const module = fixture({ types: [type([0x7f], []), type([0x7f, 0x7f], [])],
    imports: [1], functions: [{ code: [get(0), load(68), load8(16), get(0), call(0)] }] });
  const flow = analyzeFunction(module, 1);
  const invoked = operation(flow, op => op[1] === 0x10);
  assert.equal(invoked[2].length, 2);
  const byte = invoked[2][0], byteOp = flow.operations[flow.values[byte][1]];
  assert.equal(byteOp[1], 0x2d);
  const pointer = sourceValues(flow, byte)[0];
  assert.equal(flow.operations[flow.values[pointer][1]][1], 0x28);
  assert.deepEqual(originals(flow, sourceValues(flow, pointer)[0]), ['parameter:0']);
  assert.equal(traceValue(flow, byte).frontiers[0], byte);
  assert.deepEqual(originals(flow, byte).length, 1);
  assert(flow.gaps.some(gap => gap.includes('not a resolved reaching store')));
  const allAddressSources = traceValue(flow, byte, { stopAtLoads: false });
  assert(allAddressSources.frontiers.some(id => flow.values[id][0] === 0));
});

test('indirect call selector stays separate from declared arguments and opaque results', () => {
  const module = fixture({ types: [type([0x7f], [0x7f])], table: true, functions: [{
    code: [get(0), i32(1), [0x11, 0, 0]],
  }] });
  const flow = analyzeFunction(module, 0), invoked = operation(flow, op => op[1] === 0x11);
  assert.equal(invoked[2].length, 2);
  assert.equal(flow.boundaries.indirectCalls.length, 1);
  assert.deepEqual(traceValue(flow, invoked[3][0]).frontiers, [invoked[3][0]]);
});

test('function returns branch to exit and do not fabricate later fallthrough definitions', () => {
  const module = fixture({ types: [type([], [0x7f])], functions: [{
    code: [i32(42), [0x0f], i32(99)],
  }] });
  const flow = analyzeFunction(module, 0);
  assert.equal(flow.edges.filter(edge => edge.kind === 'return').length, 1);
  assert.equal(flow.operations.filter(op => op[1] === 0x41).length, 1);
  assert.equal(flow.edges.find(edge => edge.kind === 'return').arguments.length, 1);
});

test('nested branch truncation, implicit else, typed loop parameters and bulk effects stay well shaped', () => {
  const nested = fixture({ types: [type([], [0x7f])], functions: [{
    code: [i32(2), [0x02, 0x7f], i32(99), i32(7), [0x0c, 0], [0x0b], [0x6a]],
  }] });
  const flow = analyzeFunction(nested, 0), branch = flow.edges.find(edge => edge.kind === 'branch');
  assert.equal(branch.base, 1);
  assert.equal(branch.arity, 1);
  const result = flow.edges.find(edge => edge.kind === 'function-exit').arguments[0];
  assert.equal(traceValue(flow, result).frontiers.length, 2);
  const falseArm = fixture({ types: [type([0x7f], [0x7f]), type([0x7f], [0x7f])], functions: [{
    code: [i32(7), get(0), [0x04, 1], i32(1), [0x6a], [0x0b]],
  }] });
  const implicit = analyzeFunction(falseArm, 0);
  assert.equal(traceValue(implicit, implicit.edges.find(edge => edge.kind === 'function-exit').arguments[0]).frontiers.length, 2);
  const loop = fixture({ types: [type([0x7f], [0x7f]), type([0x7f], [0x7f])], functions: [{
    code: [i32(1), [0x03, 1], i32(2), [0x6a], get(0), [0x0d, 0], [0x0b]],
  }] });
  const carried = analyzeFunction(loop, 0);
  assert.equal(carried.edges.find(edge => edge.kind === 'branch').arity, 1);
  assert(carried.phis.some(phi => phi[2] === 0 && phi[4].length === 2));
  const bulk = fixture({ functions: [{ code: [i32(0), i32(1), i32(3), [0xfc, 11, 0]] }] });
  const fill = analyzeFunction(bulk, 0);
  assert.equal(fill.boundaries.bulk.length, 1);
  assert.equal(operation(fill, op => op[1] === 0xfc)[2].length, 3);
});

test('tail calls retain arguments and results while unsupported flow opcodes become explicit gaps', () => {
  const module = fixture({ types: [type([0x7f], [0x7f])], imports: [0], functions: [{
    code: [get(0), [0x12, 0]],
  }] });
  const flow = analyzeFunction(module, 1), tail = operation(flow, op => op[1] === 0x12);
  assert.equal(tail[2].length, 1);
  assert.equal(flow.edges.find(edge => edge.kind === 'tail-return').arguments.length, 1);
  assert.deepEqual(traceValue(flow, tail[3][0]).frontiers, [tail[3][0]]);
  const changed = structuredClone(module);
  changed.instructions[0].items[0][2] = 0xff;
  const unresolved = analyzeFunction(changed, 1);
  assert.equal(unresolved.status, 'unresolved');
  assert(unresolved.gaps[0].includes('Unsupported value-flow opcode'));
  assert.equal(unresolved.operations, undefined);
});

test('flow budgets fail closed and CLI rejects malformed, missing and duplicate options', () => {
  const module = fixture({ types: [type([], [0x7f])], functions: [{ code: [i32(3)] }] });
  const flow = analyzeFunction(module, 0, { maxValues: 1 });
  assert.equal(flow.status, 'unresolved');
  assert.equal(flow.counts.reachableInstructions, 0);
  assert.equal(flow.values, undefined);
  assert.throws(() => flowOptions(['--wat']), /Unknown/);
  assert.throws(() => flowOptions(['--build', '52618cae']), /requires/);
  assert.throws(() => flowOptions(['--build', '52618cae', '--out', '/tmp/a', '--functions', '1,1']), /Duplicate/);
  assert.throws(() => flowOptions(['--build', '52618cae', '--out', '/tmp/a', '--max-values', '0']), /Invalid/);
  assert.throws(() => flowOptions(['--build', '52618cae', '--build', '52618cae', '--out', '/tmp/a']), /Repeated/);
  assert.deepEqual(flowOptions(['--build', '52618cae', '--out', '/tmp/a', '--functions', '650,870']).functions, [650, 870]);
});
