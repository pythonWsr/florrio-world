import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { performance } from 'node:perf_hooks';
import { createHash } from 'node:crypto';
import { loadOriginal, ROOT } from './inventory.mjs';
import { sha256 } from './wasm-inventory.mjs';

export const VALUE_KINDS = ['parameter', 'local-zero', 'instruction-result', 'phi'];
export const FLOW_BOUNDARIES = [
  'Memory loads retain address operands, not a resolved reaching store or allocation.',
  'Global/table reads and call results are opaque; host state and call side effects are not modeled.',
  'Control reachability is structural: both conditional edges remain, with no path feasibility claim.',
  'Call operands are indexed, but interprocedural return, alias and lifetime summaries are unresolved.',
];

class FlowLimit extends Error {}

function signature(module, type) {
  const found = module.types[type];
  assert(found, `Missing flow signature ${type}`);
  return { parameters: found.parameters.length, results: found.results.length };
}

function blockSignature(module, type) {
  if (type === -64) return { parameters: 0, results: 0 };
  if (type < 0) return { parameters: 0, results: 1 };
  return signature(module, type);
}

function effect(module, opcode, immediate) {
  if (opcode >= 0x28 && opcode <= 0x35) return [1, 1];
  if (opcode >= 0x36 && opcode <= 0x3e) return [2, 0];
  if ([0x10, 0x12].includes(opcode)) {
    assert(module.functions[immediate], `Missing call function ${immediate}`);
    const type = signature(module, module.functions[immediate].type);
    return [type.parameters, type.results];
  }
  if ([0x11, 0x13].includes(opcode)) {
    const type = signature(module, immediate.type);
    return [type.parameters + 1, type.results];
  }
  if ([0x1b, 0x1c].includes(opcode)) return [3, 1];
  if ([0x20, 0x23, 0x3f, 0x41, 0x42, 0x43, 0x44, 0xd0, 0xd2].includes(opcode)) return [0, 1];
  if ([0x1a, 0x21, 0x24].includes(opcode)) return [1, 0];
  if ([0x22, 0x25, 0x40, 0xd1].includes(opcode)) return [1, 1];
  if (opcode === 0x26) return [2, 0];
  if (opcode === 0xfc) {
    const sub = immediate.subopcode;
    if (sub <= 7) return [1, 1];
    if ([8, 10, 11, 12, 14, 17].includes(sub)) return [3, 0];
    if ([9, 13].includes(sub)) return [0, 0];
    if (sub === 15) return [2, 1];
    if (sub === 16) return [0, 1];
  }
  if (opcode === 0x45 || opcode === 0x50) return [1, 1];
  if (opcode >= 0x46 && opcode <= 0x66) return [2, 1];
  if ((opcode >= 0x67 && opcode <= 0x69)
    || (opcode >= 0x79 && opcode <= 0x7b)
    || (opcode >= 0x8b && opcode <= 0x91)
    || (opcode >= 0x99 && opcode <= 0x9f)
    || (opcode >= 0xa7 && opcode <= 0xc4)) return [1, 1];
  if ((opcode >= 0x6a && opcode <= 0x78)
    || (opcode >= 0x7c && opcode <= 0x8a)
    || (opcode >= 0x92 && opcode <= 0x98)
    || (opcode >= 0xa0 && opcode <= 0xa6)) return [2, 1];
  if ([0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f].includes(opcode)) return [0, 0];
  throw new FlowLimit(`Unsupported value-flow opcode 0x${opcode.toString(16)}`);
}

function controlModel(module, fn, instructions) {
  const n = instructions.length;
  const heights = new Int32Array(n);
  const frames = [{ kind: 'function', start: -1, body: 0, after: n,
    height: 0, parameters: 0, results: fn.signature.results.length, dead: false }];
  const active = [0], controls = new Int32Array(n).fill(-1), labels = new Map();
  const boundaries = new Set([0]);
  let height = 0;
  const pop = count => {
    const frame = frames[active.at(-1)];
    assert(frame, `No control frame at f${fn.index}`);
    if (!frame.dead) assert(height - count >= frame.height,
      `Flow stack underflow in f${fn.index}: ${height} - ${count} < ${frame.height}`);
    height = Math.max(frame.height, height - count);
  };
  const unreachable = () => {
    const frame = frames[active.at(-1)];
    height = frame.height;
    frame.dead = true;
  };
  for (let i = 0; i < n; ++i) {
    const [offset, , opcode, immediate] = instructions[i];
    heights[i] = height;
    if ([0x02, 0x03, 0x04].includes(opcode)) {
      if (opcode === 0x04) pop(1);
      const type = blockSignature(module, immediate);
      pop(type.parameters);
      const frame = { kind: opcode === 3 ? 'loop' : opcode === 4 ? 'if' : 'block',
        start: i, body: i + 1, height, ...type, dead: false };
      controls[i] = frames.length;
      active.push(frames.length);
      frames.push(frame);
      height += type.parameters;
      boundaries.add(i); boundaries.add(i + 1);
    } else if (opcode === 0x05) {
      const id = active.at(-1), frame = frames[id];
      assert.equal(frame.kind, 'if', `Unexpected else in f${fn.index}`);
      pop(frame.results);
      assert.equal(height, frame.height, `Nonempty then stack at f${fn.index}+${offset}`);
      frame.else = i;
      frame.dead = false;
      controls[i] = id;
      height = frame.height + frame.parameters;
      boundaries.add(i); boundaries.add(i + 1);
    } else if (opcode === 0x0b) {
      const id = active.at(-1), frame = frames[id];
      pop(frame.results);
      assert.equal(height, frame.height, `Nonempty end stack at f${fn.index}+${offset}`);
      controls[i] = id;
      frame.end = i; frame.after = i + 1;
      active.pop();
      height = frame.height + frame.results;
      boundaries.add(i); boundaries.add(i + 1);
    } else if ([0x0c, 0x0d, 0x0e, 0x0f].includes(opcode)) {
      const depths = opcode === 0x0f ? [active.length - 1]
        : opcode === 0x0e ? [...immediate.labels, immediate.default] : [immediate];
      const targets = depths.map(depth => {
        assert(depth < active.length, `Invalid flow branch depth at f${fn.index}+${offset}`);
        return active[active.length - 1 - depth];
      });
      labels.set(i, targets);
      if (opcode === 0x0d || opcode === 0x0e) pop(1);
      const target = frames[targets[0]], arity = target.kind === 'loop' ? target.parameters : target.results;
      pop(arity);
      if (opcode === 0x0d) height += arity;
      else unreachable();
      boundaries.add(i); boundaries.add(i + 1);
    } else if (opcode === 0x00 || opcode === 0x12 || opcode === 0x13) {
      if (opcode !== 0) pop(effect(module, opcode, immediate)[0]);
      unreachable();
      boundaries.add(i); boundaries.add(i + 1);
    } else {
      const [inputs, outputs] = effect(module, opcode, immediate);
      pop(inputs); height += outputs;
    }
  }
  assert.equal(active.length, 0, `Unclosed flow control in f${fn.index}`);
  boundaries.delete(n);
  const starts = [...boundaries].sort((a, b) => a - b);
  const blockAt = new Int32Array(n), blocks = starts.map((start, index) => {
    const end = starts[index + 1] ?? n;
    blockAt.fill(index, start, end);
    return { index, first: start, end, offset: instructions[start][0], stackHeight: heights[start],
      reachable: false, incoming: [], outgoing: [] };
  });
  const edges = [];
  for (const block of blocks) {
    const i = block.end - 1, opcode = instructions[i][2], immediate = instructions[i][3];
    const add = (kind, target, frameId = null, label = null) => {
      const frame = frameId === null ? null : frames[frameId];
      const edge = { source: block.index, target: target === n || target === null ? null : blockAt[target],
        kind, label, base: frame?.height ?? null,
        arity: frame ? frame.kind === 'loop' ? frame.parameters : frame.results : null };
      const index = edges.length;
      edges.push(edge); block.outgoing.push(index);
      if (edge.target !== null) blocks[edge.target].incoming.push(index);
    };
    const branch = (kind, id, label = null) => {
      const frame = frames[id];
      add(kind, frame.kind === 'function' ? null
        : frame.kind === 'loop' ? frame.body : frame.after, id, label);
    };
    if (opcode === 0x04) {
      const frame = frames[controls[i]];
      add('if-true', frame.body);
      add('if-false', frame.else === undefined ? frame.after : frame.else + 1);
    } else if (opcode === 0x05) {
      add('else-skip', frames[controls[i]].after);
    } else if (opcode === 0x0c || opcode === 0x0d || opcode === 0x0f) {
      branch(opcode === 0x0f ? 'return' : 'branch', labels.get(i)[0], immediate);
      if (opcode === 0x0d) add('fallthrough', i + 1);
    } else if (opcode === 0x0e) {
      labels.get(i).forEach((id, k) => branch(k === immediate.labels.length ? 'default' : 'case', id, k));
    } else if (opcode === 0x00) add('trap', null);
    else if (opcode === 0x12 || opcode === 0x13) add('tail-return', null, 0);
    else if (i + 1 === n) add('function-exit', null, 0);
    else add('fallthrough', i + 1);
  }
  const queue = [0]; blocks[0].reachable = true;
  for (let k = 0; k < queue.length; ++k) {
    for (const edgeId of blocks[queue[k]].outgoing) {
      const target = edges[edgeId].target;
      if (target !== null && !blocks[target].reachable) {
        blocks[target].reachable = true;
        queue.push(target);
      }
    }
  }
  return { blocks, edges, frames, controls, labels, heights };
}

function compactPhis(values, operations, phis, edges) {
  const parent = Int32Array.from({ length: values.length }, (_, index) => index);
  const root = value => {
    let result = value;
    while (parent[result] !== result) result = parent[result];
    while (parent[value] !== value) {
      const next = parent[value]; parent[value] = result; value = next;
    }
    return result;
  };
  // Leaving a nontrivial or unresolved cyclic phi is conservative; no source is dropped.
  for (let pass = 0; pass < 4; ++pass) {
    for (let cursor = 0; cursor < phis.length; ++cursor) {
      const index = pass % 2 ? phis.length - cursor - 1 : cursor;
      const [id, , , , incoming] = phis[index];
      if (root(id) !== id) continue;
      let source = null, different = false;
      for (const [, input] of incoming) {
        const candidate = root(input);
        if (candidate === id) continue;
        if (source === null) source = candidate;
        else if (source !== candidate) { different = true; break; }
      }
      if (!different && source !== null) parent[id] = source;
    }
  }
  const remap = new Int32Array(values.length), compact = [], kept = [];
  for (let id = 0; id < values.length; ++id) {
    if (root(id) !== id) continue;
    remap[id] = compact.length;
    compact.push(values[id]);
  }
  for (let id = 0; id < values.length; ++id) remap[id] = remap[root(id)];
  for (const phi of phis) {
    if (root(phi[0]) !== phi[0]) continue;
    const id = remap[phi[0]];
    compact[id] = [3, kept.length, 0];
    kept.push([id, phi[1], phi[2], phi[3], phi[4].map(([edge, input]) => [edge, remap[input]])]);
  }
  for (const op of operations) {
    op[2] = op[2].map(id => remap[id]);
    op[3] = op[3].map(id => remap[id]);
  }
  for (const edge of edges) if (edge.arguments) edge.arguments = edge.arguments.map(id => remap[id]);
  return { values: compact, phis: kept, eliminatedPhis: phis.length - kept.length };
}

export function analyzeFunction(module, functionIndex, options = {}) {
  const fn = module.functions[functionIndex];
  assert(fn && !fn.imported, `Flow requires an internal function: ${functionIndex}`);
  const entry = options.instructions ?? module.instructions.find(item => item.function === functionIndex);
  assert(entry, `Missing instructions for f${functionIndex}`);
  const instructions = entry.items;
  const limits = { values: options.maxValues ?? 2_000_000, localPhis: options.maxLocalPhis ?? 1_000_000 };
  const identity = { function: functionIndex, bodyOffset: fn.fileOffset, bodyBytes: fn.bytes,
    bodySha256: fn.sha256, instructions: instructions.length };
  try {
    const model = controlModel(module, fn, instructions);
    const { blocks, edges, controls, frames, labels } = model;
    let values = [], phis = [];
    const operations = [], localPending = [];
    const localMaps = blocks.map(() => ({ entry: new Map(), writes: new Map() }));
    const stackEntries = blocks.map(() => []), edgeStacks = new Map();
    const boundaries = { calls: [], indirectCalls: [], memory: [], globals: [], tables: [], bulk: [] };
    const initialLocals = [], localTypes = [...fn.signature.parameters];
    for (const group of fn.locals) {
      if (localTypes.length + group.count > limits.values) throw new FlowLimit('Local count exceeds value budget');
      for (let i = 0; i < group.count; ++i) localTypes.push(group.type);
    }
    const value = (kind, owner, slot = 0) => {
      if (values.length >= limits.values) throw new FlowLimit('Value budget exceeded');
      values.push([kind, owner, slot]);
      return values.length - 1;
    };
    const phi = (block, space, slot) => {
      const id = value(3, phis.length);
      phis.push([id, block, space, slot, []]);
      if (space === 1) {
        if (localPending.length >= limits.localPhis) throw new FlowLimit('Local phi budget exceeded');
        localPending.push(phis.length - 1);
      }
      return id;
    };
    for (let i = 0; i < localTypes.length; ++i) {
      initialLocals.push(value(i < fn.signature.parameters.length ? 0 : 1, i));
    }
    const entryLocal = (block, index) => {
      assert(index < initialLocals.length, `Invalid flow local ${index} in f${functionIndex}`);
      if (block === 0) return initialLocals[index];
      const map = localMaps[block].entry;
      if (!map.has(index)) map.set(index, phi(block, 1, index));
      return map.get(index);
    };
    for (const block of blocks) {
      if (!block.reachable) continue;
      for (let slot = 0; slot < block.stackHeight; ++slot) {
        stackEntries[block.index].push(phi(block.index, 0, slot));
      }
    }
    for (const block of blocks) {
      if (!block.reachable) continue;
      const stack = [...stackEntries[block.index]], locals = localMaps[block.index].writes;
      block.operationStart = operations.length;
      const take = count => {
        assert(stack.length >= count, `Runtime flow stack underflow f${functionIndex}+${block.offset}`);
        return stack.splice(stack.length - count, count);
      };
      let terminalInputs = [];
      for (let i = block.first; i < block.end; ++i) {
        const [offset, , opcode, immediate] = instructions[i];
        const opId = operations.length;
        let inputs = [], outputs = [];
        if ([0x02, 0x03, 0x04].includes(opcode)) {
          const condition = opcode === 0x04 ? take(1) : [];
          inputs = [...stack.slice(stack.length - frames[controls[i]].parameters), ...condition];
        } else if (opcode === 0x05 || opcode === 0x0b) {
          inputs = stack.slice(stack.length - frames[controls[i]].results);
        } else if ([0x0c, 0x0d, 0x0e, 0x0f].includes(opcode)) {
          const selector = opcode === 0x0d || opcode === 0x0e ? take(1) : [];
          const target = frames[labels.get(i)[0]];
          const arity = target.kind === 'loop' ? target.parameters : target.results;
          terminalInputs = arity ? stack.slice(-arity) : [];
          inputs = [...terminalInputs, ...selector];
        } else if (opcode === 0x20) {
          inputs = [locals.get(immediate) ?? entryLocal(block.index, immediate)];
          outputs = [value(2, opId)];
          stack.push(...outputs);
        } else if (opcode === 0x21 || opcode === 0x22) {
          inputs = take(1);
          if (opcode === 0x22) {
            outputs = [value(2, opId)];
            stack.push(...outputs);
          }
          locals.set(immediate, outputs[0] ?? inputs[0]);
        } else {
          const [count, results] = effect(module, opcode, immediate);
          inputs = take(count);
          for (let slot = 0; slot < results; ++slot) outputs.push(value(2, opId, slot));
          stack.push(...outputs);
          if (opcode === 0x12 || opcode === 0x13) terminalInputs = outputs;
        }
        operations.push([offset, opcode, inputs, outputs, immediate]);
        if ([0x10, 0x11, 0x12, 0x13].includes(opcode)) boundaries.calls.push(opId);
        if (opcode === 0x11 || opcode === 0x13) boundaries.indirectCalls.push(opId);
        if (opcode >= 0x28 && opcode <= 0x40) boundaries.memory.push(opId);
        if (opcode === 0x23 || opcode === 0x24) boundaries.globals.push(opId);
        if (opcode === 0x25 || opcode === 0x26) boundaries.tables.push(opId);
        if (opcode === 0xfc && immediate.subopcode >= 8) boundaries.bulk.push(opId);
      }
      block.operationEnd = operations.length;
      for (const edgeId of block.outgoing) {
        const edge = edges[edgeId];
        let transferred = stack;
        if (edge.base !== null) {
          const args = edge.kind === 'tail-return' ? terminalInputs
            : edge.arity ? stack.slice(-edge.arity) : [];
          edge.arguments = [...args];
          transferred = [...stack.slice(0, edge.base), ...args];
        }
        if (edge.target !== null) {
          assert.equal(transferred.length, blocks[edge.target].stackHeight,
            `Flow edge stack mismatch f${functionIndex}+${block.offset} -> ${blocks[edge.target].offset}`);
          edgeStacks.set(edgeId, [...transferred]);
        } else if (edge.kind === 'function-exit') {
          edge.arguments = fn.signature.results.length ? stack.slice(-fn.signature.results.length) : [];
        }
      }
    }
    for (const record of phis) {
      if (record[2] !== 0) continue;
      const [, block, , slot, incoming] = record;
      for (const edge of blocks[block].incoming) {
        if (blocks[edges[edge].source].reachable) incoming.push([edge, edgeStacks.get(edge)[slot]]);
      }
    }
    // Lazy local phis traverse predecessor chains iteratively, including loop cycles.
    for (let cursor = 0; cursor < localPending.length; ++cursor) {
      const record = phis[localPending[cursor]], [, block, , local, incoming] = record;
      for (const edge of blocks[block].incoming) {
        const predecessor = edges[edge].source;
        if (!blocks[predecessor].reachable) continue;
        const source = localMaps[predecessor].writes.get(local) ?? entryLocal(predecessor, local);
        incoming.push([edge, source]);
      }
      assert(incoming.length > 0, `Missing reachable local predecessor in f${functionIndex}`);
    }
    const compact = compactPhis(values, operations, phis, edges);
    values = compact.values; phis = compact.phis;
    const uses = Array.from({ length: values.length }, () => []);
    for (let i = 0; i < operations.length; ++i) {
      operations[i][2].forEach((input, slot) => uses[input].push([0, i, slot]));
    }
    for (let i = 0; i < phis.length; ++i) {
      phis[i][4].forEach(([, input], slot) => uses[input].push([1, i, slot]));
    }
    const counts = { reachableInstructions: operations.length,
      structurallyUnreachableInstructions: instructions.length - operations.length,
      blocks: blocks.length, reachableBlocks: blocks.filter(block => block.reachable).length,
      edges: edges.length, reachableEdges: edges.filter(edge => blocks[edge.source].reachable).length,
      values: values.length, phis: phis.length, localPhis: phis.filter(phi => phi[2] === 1).length,
      eliminatedPhis: compact.eliminatedPhis,
      operandUses: uses.reduce((sum, list) => sum + list.length, 0),
      ...Object.fromEntries(Object.entries(boundaries).map(([key, list]) => [key, list.length])) };
    return { schema: 'world.client-wasm-value-flow/1', ...identity,
      status: 'function-stack-local-flow-complete-memory-and-calls-opaque', counts,
      formats: { values: ['kind', 'owner', 'resultSlot'], operations: ['functionOffset', 'opcode', 'inputs', 'outputs', 'immediate'],
        phis: ['value', 'block', 'space0Stack1Local', 'slot', 'incomingEdgeValuePairs'],
        uses: ['useKind0Operation1Phi', 'owner', 'operandSlot'] },
      valueKinds: VALUE_KINDS, values, operations, phis, uses, blocks, edges, boundaries,
      gaps: [...FLOW_BOUNDARIES] };
  } catch (error) {
    if (!(error instanceof FlowLimit)) throw error;
    return { schema: 'world.client-wasm-value-flow/1', ...identity, status: 'unresolved',
      counts: { reachableInstructions: 0, structurallyUnreachableInstructions: 0 },
      gaps: [error.message, 'No partial flow is emitted or counted as analyzed.', ...FLOW_BOUNDARIES] };
  }
}

export function sourceValues(flow, value) {
  const record = flow.values[value];
  assert(record, `Unknown flow value ${value}`);
  if (record[0] === 2) return flow.operations[record[1]][2];
  if (record[0] === 3) return flow.phis[record[1]][4].map(([, input]) => input);
  return [];
}

export function traceValue(flow, value, { stopAtLoads = true, stopAtCalls = true, maxValues = 100_000 } = {}) {
  const seen = new Set(), queue = [value], frontiers = [];
  for (let cursor = 0; cursor < queue.length; ++cursor) {
    const id = queue[cursor];
    if (seen.has(id)) continue;
    if (seen.size >= maxValues) return { complete: false, reason: 'trace-value-budget', values: [...seen], frontiers };
    seen.add(id);
    const record = flow.values[id];
    assert(record, `Unknown flow trace value ${id}`);
    const operation = record[0] === 2 ? flow.operations[record[1]] : null;
    const opaque = operation && ((stopAtLoads && operation[1] >= 0x28 && operation[1] <= 0x35)
      || (stopAtCalls && [0x10, 0x11, 0x12, 0x13].includes(operation[1]))
      || [0x23, 0x25].includes(operation[1]));
    const sources = sourceValues(flow, id);
    if (opaque || sources.length === 0) frontiers.push(id);
    else queue.push(...sources);
  }
  return { complete: true, values: [...seen], frontiers };
}

export function flowOptions(args) {
  const found = new Map();
  for (let i = 0; i < args.length; ++i) {
    const key = args[i];
    assert(['--build', '--functions', '--out', '--max-values', '--max-local-phis'].includes(key),
      `Unknown flow argument: ${key}`);
    assert(!found.has(key), `Repeated flow argument: ${key}`);
    assert(args[i + 1] && !args[i + 1].startsWith('--'), `Missing flow argument: ${key}`);
    found.set(key, args[++i]);
  }
  assert(found.has('--build') && found.has('--out'), 'Flow requires --build and --out');
  const selection = found.get('--functions') ?? 'all';
  assert(selection === 'all' || /^\d+(,\d+)*$/.test(selection), 'Invalid flow function selection');
  const indices = selection === 'all' ? null : selection.split(',').map(Number);
  assert(indices === null || new Set(indices).size === indices.length, 'Duplicate selected flow function');
  const positive = key => {
    if (!found.has(key)) return undefined;
    assert(/^[1-9]\d*$/.test(found.get(key)), `Invalid flow budget: ${key}`);
    const value = Number(found.get(key));
    assert(Number.isSafeInteger(value), `Invalid flow budget: ${key}`);
    return value;
  };
  return { build: found.get('--build'), out: path.resolve(found.get('--out')), functions: indices,
    maxValues: positive('--max-values'), maxLocalPhis: positive('--max-local-phis') };
}

export function writeFlowReport(options) {
  const start = performance.now(), original = loadOriginal(options.build), module = original.module;
  const selected = options.functions === null || options.functions === undefined
    ? module.functions.filter(fn => !fn.imported).map(fn => fn.index) : [...options.functions].sort((a, b) => a - b);
  assert(selected.length > 0, 'Empty flow selection');
  assert.equal(new Set(selected).size, selected.length, 'Duplicate selected flow function');
  for (const index of selected) assert(module.functions[index] && !module.functions[index].imported,
    `Selected flow function is not internal: ${index}`);
  assert(!fs.existsSync(options.out), `Flow output already exists: ${options.out}`);
  fs.mkdirSync(path.dirname(options.out), { recursive: true });
  fs.mkdirSync(options.out);
  const generators = ['tools/client/recovery/value-flow.mjs', 'tools/client/recovery/inventory.mjs',
    'tools/client/recovery/wasm-inventory.mjs'].map(relative => ({
    path: relative, sha256: sha256(fs.readFileSync(path.join(ROOT, relative))),
  }));
  const identity = { schema: 'world.client-wasm-value-flow-identity/1', build: original.build,
    original: { wasm: module.sha256, js: sha256(original.js), manifest: original.manifestSha256 },
    generator: generators, environment: { node: process.version, v8: process.versions.v8,
      platform: process.platform, architecture: process.arch }, selectedFunctions: selected,
    budgets: { maxValues: options.maxValues ?? 2_000_000, maxLocalPhis: options.maxLocalPhis ?? 1_000_000 } };
  fs.writeFileSync(path.join(options.out, 'identity.json'), `${JSON.stringify(identity, null, 2)}\n`);
  const byFunction = new Map(module.instructions.map(item => [item.function, item]));
  const summary = { schema: 'world.client-wasm-value-flow-summary/1', build: original.build,
    originalSha256: module.sha256, internalFunctionDenominator: module.counts.internalFunctions,
    importedFunctionDenominator: module.counts.importedFunctions,
    importedBodies: 'absent-from-wasm-opaque-host-boundaries',
    instructionDenominator: module.counts.instructions, selectedFunctions: selected.length,
    analyzedFunctions: 0, unresolvedFunctions: [], unselectedFunctions: module.counts.internalFunctions - selected.length,
    selectedInstructions: 0, counts: {}, semanticAcceptance: false, aliasClosureComplete: false,
    gaps: [...FLOW_BOUNDARIES] };
  const output = fs.openSync(path.join(options.out, 'flow.ndjson'), 'wx'), reportHash = createHash('sha256');
  try {
    for (const index of selected) {
      const flow = analyzeFunction(module, index, { ...options, instructions: byFunction.get(index) });
      summary.selectedInstructions += flow.instructions;
      if (flow.status === 'unresolved') summary.unresolvedFunctions.push({ function: index, gaps: flow.gaps });
      else {
        ++summary.analyzedFunctions;
        for (const [key, value] of Object.entries(flow.counts)) summary.counts[key] = (summary.counts[key] ?? 0) + value;
      }
      const bytes = Buffer.from(`${JSON.stringify(flow)}\n`);
      for (let at = 0; at < bytes.length;) at += fs.writeSync(output, bytes, at, bytes.length - at);
      reportHash.update(bytes);
    }
  } finally {
    fs.closeSync(output);
  }
  summary.elapsedMilliseconds = Math.round(performance.now() - start);
  summary.peakResidentBytes = process.resourceUsage().maxRSS * 1024;
  const report = path.join(options.out, 'flow.ndjson');
  summary.flow = { file: 'flow.ndjson', bytes: fs.statSync(report).size, sha256: reportHash.digest('hex') };
  summary.identitySha256 = sha256(fs.readFileSync(path.join(options.out, 'identity.json')));
  fs.writeFileSync(path.join(options.out, 'summary.json'), `${JSON.stringify(summary, null, 2)}\n`);
  return summary;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try {
    if (process.argv.length === 3 && process.argv[2] === '--help') {
      console.log('node tools/client/recovery/value-flow.mjs --build HASH --out NEW_DIRECTORY [--functions all|ID,ID] [--max-values N] [--max-local-phis N]');
    } else {
      const summary = writeFlowReport(flowOptions(process.argv.slice(2)));
      console.log(JSON.stringify(summary, null, 2));
      if (summary.unresolvedFunctions.length) process.exitCode = 1;
    }
  } catch (error) {
    console.error(error.message);
    process.exitCode = 1;
  }
}
