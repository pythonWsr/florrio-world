import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { createHash } from 'node:crypto';
import { fileURLToPath } from 'node:url';
import { ROOT, loadOriginal, parseOptions } from './inventory.mjs';
import { analyzeFunction } from './value-flow.mjs';
import { sha256 } from './wasm-inventory.mjs';

const DEFAULTS = Object.freeze({ maxValues: 10_000, maxDepth: 256, maxAlternatives: 64,
  maxCombinations: 4096, maxFlowValues: 2_000_000, maxFlowLocalPhis: 1_000_000 });
export const SELECTOR_BOUNDARIES = Object.freeze([
  'Finite selector alternatives are structural upper bounds, not feasible paths or observed calls.',
  'Memory, globals, call returns, floating-point computations and cyclic values remain opaque.',
  'Only the initial element table is classified; Wasm/JS table mutation and imported table contents remain unknown.',
  'Parameter constraints, branch correlations, aliases, object identity and interprocedural summaries are not recovered.',
  'Every original indirect call remains in the denominator, including structural and budget-unresolved sites.',
]);
const GENERATORS = ['tools/client/recovery/indirect-selectors.mjs', 'tools/client/recovery/value-flow.mjs',
  'tools/client/recovery/inventory.mjs', 'tools/client/recovery/wasm-inventory.mjs'];
const HELP = `node tools/client/recovery/indirect-selectors.mjs --build HASH --out NEW_DIRECTORY
  [--max-values N] [--max-depth N] [--max-alternatives N] [--max-combinations N]
  [--max-flow-values N] [--max-flow-local-phis N]
Reports every original call_indirect/return_call_indirect; unresolved sources are not passes.`;

function limits(options) {
  const result = { ...DEFAULTS, ...options };
  for (const key of Object.keys(DEFAULTS)) {
    assert(Number.isSafeInteger(result[key]) && result[key] > 0, `Invalid selector budget ${key}`);
  }
  assert(result.maxDepth <= 1024, 'Selector maxDepth exceeds safe recursion bound 1024');
  return result;
}

const domain = (type, bits = [], unknowns = [], traps = []) =>
  ({ type, bits: new Set(bits), unknowns: new Map(unknowns.map(row => [`${row.reason}:${row.value}`, row])),
    traps: new Set(traps) });
const signed = (bits, width) => BigInt.asIntN(width, bits);
const unsigned = (bits, width) => BigInt.asUintN(width, bits);
const widthOf = type => type === 'i32' ? 32 : type === 'i64' ? 64 : null;

function resultType(module, flow, value) {
  const [kind, owner, slot] = flow.values[value];
  if (kind === 0 || kind === 1) {
    const fn = module.functions[flow.function], parameters = fn.signature.parameters;
    if (owner < parameters.length) return parameters[owner];
    let cursor = parameters.length;
    for (const local of fn.locals) {
      if (owner < cursor + local.count) return local.type;
      cursor += local.count;
    }
    throw new Error(`Missing selector local ${owner}`);
  }
  if (kind === 3) return null;
  const [, opcode, inputs, , immediate] = flow.operations[owner];
  if ([0x20, 0x22, 0x1b, 0x1c].includes(opcode)) return null;
  if ([0x10, 0x12].includes(opcode)) return module.functions[immediate].signature.results[slot];
  if ([0x11, 0x13].includes(opcode)) return module.types[immediate.type].results[slot];
  if (opcode === 0x23) return module.globals[immediate].valueType;
  if (opcode === 0x41 || opcode === 0x28 || (opcode >= 0x2c && opcode <= 0x2f)
    || (opcode >= 0x45 && opcode <= 0x5a) || (opcode >= 0x67 && opcode <= 0x78)
    || (opcode >= 0xa7 && opcode <= 0xab) || opcode === 0xbc || opcode === 0xc0 || opcode === 0xc1) return 'i32';
  if (opcode === 0x42 || opcode === 0x29 || (opcode >= 0x30 && opcode <= 0x35)
    || (opcode >= 0x79 && opcode <= 0x8a) || (opcode >= 0xac && opcode <= 0xb1)
    || opcode === 0xbd || (opcode >= 0xc2 && opcode <= 0xc4)) return 'i64';
  if (opcode === 0x43 || opcode === 0x2a || (opcode >= 0x8b && opcode <= 0x98)
    || (opcode >= 0xb2 && opcode <= 0xb6) || opcode === 0xbe) return 'f32';
  if (opcode === 0x44 || opcode === 0x2b || (opcode >= 0x99 && opcode <= 0xa6)
    || (opcode >= 0xb7 && opcode <= 0xbb) || opcode === 0xbf) return 'f64';
  if (opcode === 0x3f || opcode === 0x40) return 'i32';
  if (opcode === 0x25 || opcode === 0xd0 || opcode === 0xd2) return 'funcref';
  if (opcode === 0xfc && immediate.subopcode <= 7) return immediate.subopcode <= 3 ? 'i32' : 'i64';
  return inputs.length ? null : 'unknown';
}

function integerOperation(opcode) {
  if ([0x45, 0x50].includes(opcode)) return { type: 'i32', arity: 1,
    evaluate: value => value === 0n ? 1n : 0n };
  if ((opcode >= 0x46 && opcode <= 0x4f) || (opcode >= 0x51 && opcode <= 0x5a)) {
    const width = opcode <= 0x4f ? 32 : 64, code = opcode - (width === 32 ? 0x46 : 0x51);
    return { type: 'i32', arity: 2, evaluate: (a, b) => {
      const left = code >= 2 && code % 2 === 0 ? signed(a, width) : a;
      const right = code >= 2 && code % 2 === 0 ? signed(b, width) : b;
      return [() => a === b, () => a !== b, () => left < right, () => left < right,
        () => left > right, () => left > right, () => left <= right, () => left <= right,
        () => left >= right, () => left >= right][code]() ? 1n : 0n;
    } };
  }
  if ((opcode >= 0x67 && opcode <= 0x69) || (opcode >= 0x79 && opcode <= 0x7b)) {
    const width = opcode <= 0x69 ? 32 : 64, code = opcode - (width === 32 ? 0x67 : 0x79);
    return { type: `i${width}`, arity: 1, evaluate: value => {
      let count = 0;
      if (code === 0) {
        for (let bit = width - 1; bit >= 0 && ((value >> BigInt(bit)) & 1n) === 0n; --bit) ++count;
      } else if (code === 1) {
        for (let bit = 0; bit < width && ((value >> BigInt(bit)) & 1n) === 0n; ++bit) ++count;
      } else {
        for (let remaining = value; remaining; remaining &= remaining - 1n) ++count;
      }
      return BigInt(count);
    } };
  }
  if ((opcode >= 0x6a && opcode <= 0x78) || (opcode >= 0x7c && opcode <= 0x8a)) {
    const width = opcode <= 0x78 ? 32 : 64, code = opcode - (width === 32 ? 0x6a : 0x7c);
    return { type: `i${width}`, arity: 2, evaluate: (a, b) => {
      const shift = b & BigInt(width - 1);
      if (code >= 3 && code <= 6 && b === 0n) return 'integer-divide-by-zero';
      if (code === 3 && signed(a, width) === -(1n << BigInt(width - 1)) && signed(b, width) === -1n) {
        return 'integer-signed-division-overflow';
      }
      const values = [
        () => a + b, () => a - b, () => a * b,
        () => signed(a, width) / signed(b, width), () => a / b,
        () => signed(a, width) % signed(b, width), () => a % b,
        () => a & b, () => a | b, () => a ^ b, () => a << shift,
        () => signed(a, width) >> shift, () => a >> shift,
        () => (a << shift) | (a >> (BigInt(width) - shift)),
        () => (a >> shift) | (a << (BigInt(width) - shift)),
      ];
      return unsigned(values[code](), width);
    } };
  }
  const conversions = new Map([
    [0xa7, ['i32', 32, false]], [0xac, ['i64', 32, true]], [0xad, ['i64', 32, false]],
    [0xc0, ['i32', 8, true]], [0xc1, ['i32', 16, true]], [0xc2, ['i64', 8, true]],
    [0xc3, ['i64', 16, true]], [0xc4, ['i64', 32, true]],
  ]);
  if (conversions.has(opcode)) {
    const [type, width, sign] = conversions.get(opcode);
    return { type, arity: 1, evaluate: value => unsigned(sign ? signed(value, width) : value, widthOf(type)) };
  }
  return null;
}

export function resolveIntegerValues(module, flow, root, options = {}) {
  const budget = limits(options), memo = new Map(), active = new Set(), visited = new Set();
  const unknown = (value, reason, type = null) => {
    const record = flow.values[value], op = record?.[0] === 2 ? flow.operations[record[1]] : null;
    return domain(type, [], [{ value, reason, ...(op ? { offset: op[0], opcode: op[1] } : {}) }]);
  };
  const merge = (type, sources) => {
    const result = domain(type);
    for (const source of sources) {
      for (const [key, value] of source.unknowns) result.unknowns.set(key, value);
      for (const trap of source.traps) result.traps.add(trap);
    }
    return result;
  };
  const add = (result, bit, value) => {
    if (result.bits.has(bit)) return true;
    if (result.bits.size >= budget.maxAlternatives) {
      result.unknowns.set(`alternative-budget:${value}`, { value, reason: 'alternative-budget' });
      return false;
    }
    result.bits.add(bit);
    return true;
  };
  const union = (sources, value) => {
    const types = new Set(sources.map(source => source.type).filter(type => type !== null));
    const type = types.size === 1 ? [...types][0] : null, result = merge(type, sources);
    if (types.size > 1 || !widthOf(type)) {
      const reason = types.size === 0 ? 'unresolved-merge-type'
        : types.size > 1 ? 'incompatible-merge-types' : 'noninteger-merge';
      result.unknowns.set(`${reason}:${value}`, { value, reason });
      return result;
    }
    for (const source of sources) for (const bit of source.bits) add(result, bit, value);
    return result;
  };
  const visit = (value, depth) => {
    assert(Number.isSafeInteger(value) && flow.values[value], `Unknown selector flow value ${value}`);
    if (memo.has(value)) return memo.get(value);
    if (active.has(value)) return unknown(value, 'cyclic-value');
    if (depth >= budget.maxDepth) return unknown(value, 'depth-budget');
    if (visited.size >= budget.maxValues) return unknown(value, 'value-budget');
    visited.add(value); active.add(value);
    const [kind, owner] = flow.values[value], type = resultType(module, flow, value);
    let result;
    if (kind === 0) result = unknown(value, 'parameter', type);
    else if (kind === 1) result = widthOf(type) ? domain(type, [0n]) : unknown(value, 'noninteger-local-zero', type);
    else if (kind === 3) {
      const phi = flow.phis[owner];
      assert(phi?.[0] === value && phi[4].length > 0, `Invalid selector phi ${value}`);
      result = union(phi[4].map(([, input]) => visit(input, depth + 1)), value);
    } else {
      assert.equal(kind, 2, `Unsupported selector value kind ${kind}`);
      const [, opcode, inputs, , immediate] = flow.operations[owner];
      if (opcode === 0x41 || opcode === 0x42) {
        result = domain(type, [unsigned(BigInt(immediate), widthOf(type))]);
      } else if (opcode === 0x20 || opcode === 0x22) {
        assert.equal(inputs.length, 1, 'Invalid selector local input');
        result = visit(inputs[0], depth + 1);
      } else if (opcode === 0x1b || opcode === 0x1c) {
        assert.equal(inputs.length, 3, 'Invalid selector select inputs');
        const sources = inputs.map(input => visit(input, depth + 1)), condition = sources[2];
        const definitelyTraps = sources.some(source => source.bits.size === 0 && source.unknowns.size === 0);
        if (definitelyTraps) result = merge(sources[0].type ?? sources[1].type, sources);
        else {
          const zero = condition.unknowns.size > 0 || condition.bits.has(0n);
          const nonzero = condition.unknowns.size > 0 || [...condition.bits].some(bit => bit !== 0n);
          result = union([...(nonzero ? [sources[0]] : []), ...(zero ? [sources[1]] : [])], value);
          for (const source of sources) for (const trap of source.traps) result.traps.add(trap);
        }
      } else {
        const operation = integerOperation(opcode);
        if (!operation) {
          const reason = opcode >= 0x28 && opcode <= 0x35 ? 'opaque-memory-load'
            : opcode === 0x23 ? 'opaque-global-read' : opcode === 0x25 ? 'opaque-table-read'
              : [0x10, 0x11, 0x12, 0x13].includes(opcode) ? 'opaque-call-result'
                : 'unsupported-integer-source';
          result = unknown(value, reason, type);
        } else {
          assert.equal(inputs.length, operation.arity, 'Invalid selector integer inputs');
          const sources = inputs.map(input => visit(input, depth + 1));
          result = merge(operation.type, sources);
          const combinations = sources.reduce((count, source) => count * source.bits.size, 1);
          if (combinations > budget.maxCombinations) {
            result.unknowns.set(`combination-budget:${value}`, { value, reason: 'combination-budget' });
          } else {
            for (const left of sources[0].bits) for (const right of operation.arity === 1 ? [null] : sources[1].bits) {
              const computed = operation.evaluate(left, right);
              if (typeof computed === 'string') result.traps.add(computed);
              else add(result, computed, value);
            }
          }
        }
      }
    }
    active.delete(value); memo.set(value, result);
    return result;
  };
  const result = visit(root, 0), width = widthOf(result.type);
  return { type: result.type, values: [...result.bits].sort((a, b) => a < b ? -1 : a > b ? 1 : 0)
    .map(value => width === 32 ? Number(value) : value.toString()),
  complete: result.unknowns.size === 0 && width !== null, visitedValues: visited.size,
  unknowns: [...result.unknowns.values()].sort((a, b) => a.value - b.value || a.reason.localeCompare(b.reason)),
  expressionTraps: [...result.traps].sort() };
}

export function analyzeIndirectSelector(module, flow, site, options = {}) {
  const call = flow.status === 'unresolved' ? null
    : options.callsByOffset ? options.callsByOffset.get(site.functionOffset)
      : flow.operations.find(row => row[0] === site.functionOffset && [0x11, 0x13].includes(row[1]));
  const base = { schema: 'world.client-indirect-selector-site/1', id: site.id, function: site.function,
    fileOffset: site.fileOffset, functionOffset: site.functionOffset, table: site.table, type: site.type,
    signature: module.types[site.type], initialTableOnly: true, feasibleTargetsComplete: false,
    runtimeTableMutationUnresolved: true };
  if (!call) {
    return { ...base, status: flow.status === 'unresolved' ? 'flow-unresolved' : 'structurally-unreachable',
      selector: null, initialTableOutcomes: [], unknowns: flow.status === 'unresolved'
        ? flow.gaps : ['Structural flow has no operation at this site; no semantic unreachability proof.'] };
  }
  assert.equal(call[4].table, site.table, 'Selector table mismatch');
  assert.equal(call[4].type, site.type, 'Selector signature mismatch');
  assert(call[2].length > 0, 'Missing indirect selector operand');
  const selector = resolveIntegerValues(module, flow, call[2].at(-1), options);
  assert(selector.type === null || selector.type === 'i32', 'Indirect selector must be i32');
  const slots = options.slotsByKey ?? new Map(module.tableSlots.map(slot => [`${slot.table}/${slot.index}`, slot]));
  const table = module.tables[site.table], signatureKey = type => JSON.stringify([type.parameters, type.results]);
  const initialTableOutcomes = selector.values.map(index => {
    assert(Number.isSafeInteger(index) && index >= 0 && index <= 0xffffffff, 'Invalid resolved selector index');
    if (table.imported && index >= table.minimum
      && (table.maximum === undefined || table.maximum === null || index < table.maximum)) {
      return { slot: index, initialOutcome: 'opaque-imported-table', target: null,
        initialBoundsUnknown: true };
    }
    if (index >= table.minimum) return { slot: index, initialOutcome: 'out-of-bounds-trap',
      runtimeGrowthUnresolved: true, target: null };
    const entry = slots.get(`${site.table}/${index}`);
    assert(entry, `Missing initial table slot ${site.table}/${index}`);
    if (table.imported && entry.writes.length === 0) {
      return { slot: index, initialOutcome: 'opaque-imported-table', target: null };
    }
    if (entry.function === null) return { slot: index, initialOutcome: 'null-trap', target: null };
    const target = module.functions[entry.function], matches = signatureKey(target.signature) === signatureKey(module.types[site.type]);
    return { slot: index, initialOutcome: matches ? 'signature-compatible-target' : 'signature-mismatch-trap',
      target: target.index, targetType: target.type, targetSignature: target.signature, signatureMatches: matches };
  });
  return { ...base, status: selector.complete ? selector.values.length ? 'finite-structural-alternatives'
    : 'constant-expression-traps' : 'selector-unresolved', opcode: call[1],
  selectorValue: call[2].at(-1), selector, initialTableOutcomes };
}

export function* indirectSelectorSites(module, options = {}) {
  limits(options);
  const sitesByFunction = new Map(), instructions = new Map(module.instructions.map(row => [row.function, row]));
  const slotsByKey = new Map(module.tableSlots.map(slot => [`${slot.table}/${slot.index}`, slot]));
  for (const site of module.indirectCalls) {
    if (!sitesByFunction.has(site.function)) sitesByFunction.set(site.function, []);
    sitesByFunction.get(site.function).push(site);
  }
  for (const [index, sites] of sitesByFunction) {
    const flow = analyzeFunction(module, index, { instructions: instructions.get(index),
      maxValues: options.maxFlowValues ?? DEFAULTS.maxFlowValues,
      maxLocalPhis: options.maxFlowLocalPhis ?? DEFAULTS.maxFlowLocalPhis });
    const callsByOffset = new Map((flow.operations ?? [])
      .filter(row => [0x11, 0x13].includes(row[1])).map(row => [row[0], row]));
    for (const site of sites) yield analyzeIndirectSelector(module, flow, site, { ...options, slotsByKey, callsByOffset });
  }
}

export function selectorOptions(args) {
  const names = { 'max-values': 'maxValues', 'max-depth': 'maxDepth', 'max-alternatives': 'maxAlternatives',
    'max-combinations': 'maxCombinations', 'max-flow-values': 'maxFlowValues', 'max-flow-local-phis': 'maxFlowLocalPhis' };
  const parsed = parseOptions(args, ['build', 'out', ...Object.keys(names)], ['build', 'out']);
  if (parsed.help) return parsed;
  const options = { build: parsed.build, out: path.resolve(parsed.out) };
  for (const [key, field] of Object.entries(names)) if (parsed[key] !== undefined) {
    assert(/^[1-9]\d*$/.test(parsed[key]), `Invalid selector budget ${key}`);
    options[field] = Number(parsed[key]);
  }
  limits(options);
  return options;
}

export function writeIndirectSelectorReport(options) {
  const budget = limits(options), start = performance.now(), original = loadOriginal(options.build), module = original.module;
  assert(module.indirectCalls.length > 0, 'Empty indirect-call denominator');
  assert(!fs.existsSync(options.out), `Selector output already exists: ${options.out}`);
  fs.mkdirSync(path.dirname(options.out), { recursive: true });
  fs.mkdirSync(options.out);
  const identity = { schema: 'world.client-indirect-selector-identity/1', build: original.build,
    original: { wasm: module.sha256, js: sha256(original.js), manifest: original.manifestSha256 },
    generator: GENERATORS.map(relative => ({ path: relative, sha256: sha256(fs.readFileSync(path.join(ROOT, relative))) })),
    environment: { node: process.version, v8: process.versions.v8, platform: process.platform, architecture: process.arch },
    budgets: Object.fromEntries(Object.keys(DEFAULTS).map(key => [key, budget[key]])) };
  fs.writeFileSync(path.join(options.out, 'identity.json'), `${JSON.stringify(identity, null, 2)}\n`);
  const summary = { schema: 'world.client-indirect-selector-summary/1', build: original.build,
    originalSha256: module.sha256, denominator: module.indirectCalls.length, sites: 0,
    functionsWithIndirectCalls: new Set(module.indirectCalls.map(site => site.function)).size,
    statuses: {}, selectorComplete: 0, knownSlotAlternatives: 0, completeSelectorSlotAlternatives: 0,
    partialSelectorSlotAlternatives: 0, initialOutcomes: {}, unknownReasons: {},
    semanticAcceptance: false, feasibleTargetsComplete: false, runtimeTableStateComplete: false,
    gaps: [...SELECTOR_BOUNDARIES] };
  const file = fs.openSync(path.join(options.out, 'sites.ndjson'), 'wx'), digest = createHash('sha256');
  try {
    for (const row of indirectSelectorSites(module, budget)) {
      ++summary.sites;
      summary.statuses[row.status] = (summary.statuses[row.status] ?? 0) + 1;
      if (row.selector?.complete) ++summary.selectorComplete;
      summary.knownSlotAlternatives += row.selector?.values.length ?? 0;
      const field = row.selector?.complete ? 'completeSelectorSlotAlternatives' : 'partialSelectorSlotAlternatives';
      summary[field] += row.selector?.values.length ?? 0;
      for (const outcome of row.initialTableOutcomes) {
        summary.initialOutcomes[outcome.initialOutcome] = (summary.initialOutcomes[outcome.initialOutcome] ?? 0) + 1;
      }
      for (const reason of new Set(row.selector?.unknowns.map(value => value.reason) ?? [])) {
        summary.unknownReasons[reason] = (summary.unknownReasons[reason] ?? 0) + 1;
      }
      const bytes = Buffer.from(`${JSON.stringify(row)}\n`);
      for (let at = 0; at < bytes.length;) at += fs.writeSync(file, bytes, at, bytes.length - at);
      digest.update(bytes);
    }
  } finally {
    fs.closeSync(file);
  }
  assert.equal(summary.sites, summary.denominator, 'Missing original indirect call');
  summary.artifact = { path: 'sites.ndjson', bytes: fs.statSync(path.join(options.out, 'sites.ndjson')).size,
    sha256: digest.digest('hex') };
  summary.identitySha256 = sha256(fs.readFileSync(path.join(options.out, 'identity.json')));
  summary.elapsedMilliseconds = Math.round(performance.now() - start);
  summary.peakResidentBytes = process.resourceUsage().maxRSS * 1024;
  fs.writeFileSync(path.join(options.out, 'summary.json'), `${JSON.stringify(summary, null, 2)}\n`);
  return summary;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try {
    const options = selectorOptions(process.argv.slice(2));
    if (options.help) console.log(HELP);
    else console.log(JSON.stringify(writeIndirectSelectorReport(options), null, 2));
  } catch (error) {
    console.error(`Indirect selector analysis failed: ${error.message}`);
    process.exitCode = 1;
  }
}
