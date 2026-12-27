import test from 'node:test';
import assert from 'node:assert/strict';
import { execFileSync, spawnSync } from 'node:child_process';
import { loadOriginal, ROOT } from '../../tools/client/recovery/inventory.mjs';
import { analyzeIndirectSelector, indirectSelectorSites, resolveIntegerValues,
  selectorOptions } from '../../tools/client/recovery/indirect-selectors.mjs';

function fixture() {
  const types = [{ index: 0, parameters: [], results: [] },
    { index: 1, parameters: ['i32'], results: [] }, { index: 2, parameters: [], results: [] }];
  const functions = [0, 1, 2].map((type, index) => ({ index, type, signature: types[type], locals: [] }));
  functions.push({ index: 3, type: 1, signature: types[1], locals: [{ count: 1, type: 'i32' }] });
  const module = { types, functions, globals: [{ valueType: 'i32' }],
    tables: [{ index: 0, minimum: 4, imported: false }],
    tableSlots: [null, 0, 1, 2].map((fn, index) =>
      ({ table: 0, index, function: fn, writes: fn === null ? [] : [{ function: fn }] })) };
  const flow = { function: 3, status: 'function-stack-local-flow-complete-memory-and-calls-opaque',
    values: [], operations: [], phis: [] };
  const value = record => { flow.values.push(record); return flow.values.length - 1; };
  const op = (opcode, inputs = [], immediate = null) => {
    const id = value([2, flow.operations.length, 0]);
    flow.operations.push([flow.operations.length + 1, opcode, inputs, [id], immediate]);
    return id;
  };
  const constant = bits => op(0x41, [], bits);
  const phi = inputs => {
    const id = value([3, flow.phis.length, 0]);
    flow.phis.push([id, 0, 0, 0, inputs.map((input, edge) => [edge, input])]);
    return id;
  };
  const site = selector => {
    const offset = flow.operations.length + 1;
    flow.operations.push([offset, 0x11, [selector], [], { type: 0, table: 0 }]);
    return { id: `fixture/func/3/offset/${offset}`, function: 3, functionOffset: offset,
      fileOffset: 100 + offset, table: 0, type: 0 };
  };
  return { module, flow, value, op, constant, phi, site,
    resolve: (root, options) => resolveIntegerValues(module, flow, root, options) };
}

test('integer selectors retain exact wrapping, signed comparisons, shifts, conversions and traps', () => {
  const f = fixture(), c = f.constant;
  const cases = [
    [0x6a, -1, 2, 1], [0x6b, 0, 1, 0xffffffff], [0x6c, 0x7fffffff, 3, 0x7ffffffd],
    [0x6d, -7, 2, 0xfffffffd], [0x6e, -1, 2, 0x7fffffff],
    [0x6f, -7, 2, 0xffffffff], [0x70, -1, 2, 1],
    [0x71, 0xff, 0x55, 0x55], [0x72, 0xa0, 0x0f, 0xaf], [0x73, 0xff, 0x55, 0xaa],
    [0x74, 1, 33, 2], [0x75, -4, 1, 0xfffffffe], [0x76, -4, 1, 0x7ffffffe],
    [0x77, 0x80000000, 1, 1], [0x78, 1, 1, 0x80000000],
    [0x48, -1, 0, 1], [0x49, -1, 0, 0], [0x4e, -1, 0, 0], [0x4f, -1, 0, 1],
  ];
  for (const [opcode, left, right, expected] of cases) {
    const result = f.resolve(f.op(opcode, [c(left), c(right)]));
    assert.deepEqual(result.values, [expected], `opcode ${opcode.toString(16)}`);
    assert.equal(result.complete, true);
  }
  assert.deepEqual(f.resolve(f.op(0x67, [c(0)])).values, [32]);
  assert.deepEqual(f.resolve(f.op(0x68, [c(8)])).values, [3]);
  assert.deepEqual(f.resolve(f.op(0x69, [c(-1)])).values, [32]);
  assert.deepEqual(f.resolve(f.op(0xc0, [c(0xff)])).values, [0xffffffff]);
  const wide = f.op(0x42, [], '9223372036854775807');
  const wideSum = f.op(0x7c, [wide, f.op(0x42, [], '2')]);
  assert.deepEqual(f.resolve(wideSum).values, ['9223372036854775809']);
  assert.deepEqual(f.resolve(f.op(0xa7, [wideSum])).values, [1]);
  assert.deepEqual(f.resolve(f.op(0xac, [c(-1)])).values, ['18446744073709551615']);
  assert.deepEqual(f.resolve(f.op(0xad, [c(-1)])).values, ['4294967295']);
  const zeroDivision = f.resolve(f.op(0x6e, [c(1), c(0)]));
  assert.equal(zeroDivision.complete, true);
  assert.deepEqual(zeroDivision.values, []);
  assert.deepEqual(zeroDivision.expressionTraps, ['integer-divide-by-zero']);
  const overflow = f.resolve(f.op(0x6d, [c(-2147483648), c(-1)]));
  assert.deepEqual(overflow.expressionTraps, ['integer-signed-division-overflow']);
  assert.deepEqual(f.resolve(f.op(0x6f, [c(-2147483648), c(-1)])).values, [0]);
});

test('all supported integer transfers agree with the independent WebAssembly engine', () => {
  const binary = (opcode, width, result = width) => [opcode, [width, width], result];
  const unary = (opcode, width, result = width) => [opcode, [width], result];
  const definitions = [unary(0x45, 32), unary(0x50, 64, 32),
    ...Array.from({ length: 10 }, (_, i) => binary(0x46 + i, 32)),
    ...Array.from({ length: 10 }, (_, i) => binary(0x51 + i, 64, 32)),
    ...Array.from({ length: 3 }, (_, i) => unary(0x67 + i, 32)),
    ...Array.from({ length: 3 }, (_, i) => unary(0x79 + i, 64)),
    ...Array.from({ length: 15 }, (_, i) => binary(0x6a + i, 32)),
    ...Array.from({ length: 15 }, (_, i) => binary(0x7c + i, 64)),
    unary(0xa7, 64, 32), unary(0xac, 32, 64), unary(0xad, 32, 64),
    unary(0xc0, 32), unary(0xc1, 32), unary(0xc2, 64), unary(0xc3, 64), unary(0xc4, 64)];
  let state = 0x53892114;
  const random = () => {
    state ^= state << 13; state ^= state >>> 17; state ^= state << 5;
    return BigInt(state >>> 0);
  };
  for (const [opcode, parameters, resultWidth] of definitions) {
    const type = [0x60, parameters.length, ...parameters.map(width => width === 32 ? 0x7f : 0x7e),
      1, resultWidth === 32 ? 0x7f : 0x7e];
    const code = [0, ...parameters.flatMap((_, index) => [0x20, index]), opcode, 0x0b];
    const section = (id, bytes) => [id, bytes.length, ...bytes];
    const bytes = Uint8Array.from([0, 97, 115, 109, 1, 0, 0, 0,
      ...section(1, [1, ...type]), ...section(3, [1, 0]),
      ...section(7, [1, 1, 102, 0, 0]), ...section(10, [1, code.length, ...code])]);
    const oracle = new WebAssembly.Instance(new WebAssembly.Module(bytes)).exports.f;
    const width = parameters[0], mask = (1n << BigInt(width)) - 1n;
    const values = [0n, 1n, mask, 1n << BigInt(width - 1), (1n << BigInt(width - 1)) - 1n,
      ...Array.from({ length: 12 }, () => (random() << 32n | random()) & mask)];
    for (const [index, left] of values.entries()) {
      for (const right of parameters.length === 1 ? [null] : [values[(index + 1) % values.length], 0n, mask]) {
        const f = fixture(), argumentsBits = parameters.length === 1 ? [left] : [left, right];
        const constants = argumentsBits.map(value => width === 32 ? f.constant(Number(value))
          : f.op(0x42, [], value.toString()));
        const actual = f.resolve(f.op(opcode, constants));
        const argumentsNative = argumentsBits.map(value =>
          width === 32 ? Number(BigInt.asIntN(32, value)) : BigInt.asIntN(64, value));
        let expected;
        try {
          expected = BigInt.asUintN(resultWidth, BigInt(oracle(...argumentsNative)));
        } catch (error) {
          assert(error instanceof WebAssembly.RuntimeError);
          assert.deepEqual(actual.values, [], `trapping opcode ${opcode.toString(16)}`);
          assert(actual.expressionTraps.length > 0);
          continue;
        }
        assert.equal(actual.complete, true);
        assert.deepEqual(actual.values, [resultWidth === 32 ? Number(expected) : expected.toString()],
          `opcode ${opcode.toString(16)} inputs ${argumentsBits}`);
      }
    }
  }
});

test('select and phi alternatives classify initial slots, duplicate structural signatures and traps', () => {
  const f = fixture(), parameter = f.value([0, 0, 0]);
  const select = f.op(0x1b, [f.constant(1), f.constant(2), parameter]);
  const selection = f.resolve(select);
  assert.equal(selection.complete, true);
  assert.deepEqual(selection.values, [1, 2]);
  const merged = f.phi([select, f.constant(0), f.constant(-1), f.constant(3)]);
  const row = analyzeIndirectSelector(f.module, f.flow, f.site(merged));
  assert.equal(row.status, 'finite-structural-alternatives');
  assert.equal(row.feasibleTargetsComplete, false);
  assert.equal(row.runtimeTableMutationUnresolved, true);
  assert.deepEqual(row.initialTableOutcomes.map(outcome => outcome.initialOutcome),
    ['null-trap', 'signature-compatible-target', 'signature-mismatch-trap',
      'signature-compatible-target', 'out-of-bounds-trap']);
  assert.equal(row.initialTableOutcomes[3].targetType, 2);
  assert.equal(row.initialTableOutcomes[3].signatureMatches, true);
  const selected = f.op(0x1b, [f.constant(3), parameter, f.constant(1)]);
  assert.deepEqual(f.resolve(selected).values, [3]);
  assert.equal(f.resolve(selected).complete, true);
  f.module.tables[0].imported = true;
  const imported = analyzeIndirectSelector(f.module, f.flow, f.site(f.constant(0)));
  assert.equal(imported.initialTableOutcomes[0].initialOutcome, 'opaque-imported-table');
});

test('imported table minimum is a lower bound, not its actual initial size', () => {
  const section = (id, bytes) => [id, bytes.length, ...bytes];
  const wasm = sections => new WebAssembly.Module(Uint8Array.from([0, 97, 115, 109, 1, 0, 0, 0, ...sections.flat()]));
  const provider = new WebAssembly.Instance(wasm([
    section(1, [1, 0x60, 0, 1, 0x7f]), section(3, [1, 0]),
    section(7, [1, 1, 102, 0, 0]), section(10, [1, 4, 0, 0x41, 7, 0x0b]),
  ])).exports.f;
  const table = new WebAssembly.Table({ element: 'anyfunc', initial: 8, maximum: 8 });
  table.set(5, provider);
  const caller = new WebAssembly.Instance(wasm([
    section(1, [1, 0x60, 0, 1, 0x7f]),
    section(2, [1, 1, 101, 1, 116, 1, 0x70, 1, 4, 8]),
    section(3, [1, 0]), section(7, [1, 1, 102, 0, 0]),
    section(10, [1, 7, 0, 0x41, 5, 0x11, 0, 0, 0x0b]),
  ]), { e: { t: table } }).exports.f;
  assert.equal(caller(), 7);
  const f = fixture();
  f.module.tables[0] = { index: 0, minimum: 4, maximum: 8, imported: true };
  const outcome = index => analyzeIndirectSelector(f.module, f.flow, f.site(f.constant(index))).initialTableOutcomes[0];
  assert.equal(outcome(5).initialOutcome, 'opaque-imported-table');
  assert.equal(outcome(5).initialBoundsUnknown, true);
  assert.equal(outcome(8).initialOutcome, 'out-of-bounds-trap');
  delete f.module.tables[0].maximum;
  assert.equal(outcome(10000).initialOutcome, 'opaque-imported-table');
  f.module.tables[0].maximum = null;
  assert.equal(outcome(10000).initialOutcome, 'opaque-imported-table');
});

test('local zero, copies and eager select traps use the current value-flow contract', () => {
  const f = fixture(), zero = f.value([1, 1, 0]);
  assert.deepEqual(f.resolve(f.op(0x22, [f.op(0x20, [zero], 1)], 1)).values, [0]);
  const division = f.op(0x6e, [f.constant(1), f.constant(0)]);
  const select = f.op(0x1b, [f.constant(1), division, f.constant(1)]);
  const result = f.resolve(select);
  assert.equal(result.complete, true);
  assert.deepEqual(result.values, []);
  assert.deepEqual(result.expressionTraps, ['integer-divide-by-zero']);
  const row = analyzeIndirectSelector(f.module, f.flow, f.site(select));
  assert.equal(row.status, 'constant-expression-traps');
});

test('cyclic phi provenance remains unknown while retaining noncyclic alternatives', () => {
  const f = fixture(), initial = f.constant(1), loop = f.phi([initial]);
  const next = f.op(0x6a, [loop, f.constant(1)]);
  f.flow.phis[0][4].push([1, next]);
  const result = f.resolve(loop);
  assert.equal(result.complete, false);
  assert.deepEqual(result.values, [1]);
  assert(result.unknowns.some(row => row.reason === 'cyclic-value'));
});

test('opaque boundaries never acquire constants from memory addresses or call arguments', () => {
  const f = fixture(), address = f.constant(1);
  for (const [opcode, inputs, immediate, reason] of [
    [0x28, [address], { alignment: 2, offset: 0 }, 'opaque-memory-load'],
    [0x23, [], 0, 'opaque-global-read'],
    [0x25, [address], 0, 'opaque-table-read'],
    [0x10, [address], 1, 'opaque-call-result'],
    [0xbc, [f.op(0x43, [], { bits: 0 })], null, 'unsupported-integer-source'],
  ]) {
    const result = f.resolve(f.op(opcode, inputs, immediate));
    assert.equal(result.complete, false);
    assert.deepEqual(result.values, []);
    assert.equal(result.visitedValues, 1);
    assert.equal(result.unknowns[0].reason, reason);
  }
});

test('value, depth, alternative, combination and flow budgets preserve explicit unknowns', () => {
  const f = fixture(), left = f.phi([f.constant(0), f.constant(1)]),
    right = f.phi([f.constant(2), f.constant(3)]), sum = f.op(0x6a, [left, right]);
  assert(f.resolve(sum, { maxValues: 1 }).unknowns.some(row => row.reason === 'value-budget'));
  assert(f.resolve(sum, { maxDepth: 1 }).unknowns.some(row => row.reason === 'depth-budget'));
  assert(f.resolve(sum, { maxAlternatives: 1 }).unknowns.some(row => row.reason === 'alternative-budget'));
  assert(f.resolve(sum, { maxCombinations: 3 }).unknowns.some(row => row.reason === 'combination-budget'));
  assert.throws(() => f.resolve(sum, { maxDepth: 1025 }), /safe recursion/);
  assert.throws(() => f.resolve(sum, { maxValues: 0 }), /budget/);
  const site = f.site(sum);
  const unresolved = analyzeIndirectSelector(f.module, { status: 'unresolved', gaps: ['Flow budget exceeded'] }, site);
  assert.equal(unresolved.status, 'flow-unresolved');
  assert.deepEqual(unresolved.unknowns, ['Flow budget exceeded']);
  const unreachable = analyzeIndirectSelector(f.module, { status: 'complete', operations: [] }, site);
  assert.equal(unreachable.status, 'structurally-unreachable');
  assert.equal(unreachable.feasibleTargetsComplete, false);
});

test('CLI rejects unsupported, duplicate and malformed options and has explicit help', () => {
  assert.throws(() => selectorOptions(['--build', 'x', '--out', 'y', '--unknown', '1']), /Unsupported/);
  assert.throws(() => selectorOptions(['--build', 'x', '--out', 'y', '--max-values', '1.5']), /budget/);
  assert.throws(() => selectorOptions(['--build', 'x', '--out', 'y', '--max-values', '1', '--max-values', '2']), /Duplicate/);
  const help = execFileSync(process.execPath, ['tools/client/recovery/indirect-selectors.mjs', '--help'],
    { cwd: ROOT, encoding: 'utf8' });
  assert.match(help, /call_indirect/);
  const invalid = spawnSync(process.execPath, ['tools/client/recovery/indirect-selectors.mjs', '--build', '52618cae'],
    { cwd: ROOT, encoding: 'utf8' });
  assert.notEqual(invalid.status, 0);
});

test('frozen original enumerates every one of 8269 indirect sites without feasibility promotion', () => {
  const original = loadOriginal('52618cae'), expected = new Set(original.module.indirectCalls.map(row => row.id));
  let count = 0, complete = 0;
  for (const row of indirectSelectorSites(original.module)) {
    assert(expected.delete(row.id), `Duplicate or invented indirect site ${row.id}`);
    assert.equal(row.feasibleTargetsComplete, false);
    assert.equal(row.initialTableOnly, true);
    if (row.selector?.complete) ++complete;
    ++count;
  }
  assert.equal(count, 8269);
  assert.equal(expected.size, 0);
  assert(complete <= count);
  const budgeted = indirectSelectorSites(original.module, { maxFlowValues: 1 }).next().value;
  assert.equal(budgeted.status, 'flow-unresolved');
  assert.equal(budgeted.id, original.module.indirectCalls[0].id);
});
