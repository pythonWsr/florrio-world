import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';

export const sha256 = bytes => createHash('sha256').update(bytes).digest('hex');
const VALUE_TYPES = new Map([[0x7f, 'i32'], [0x7e, 'i64'], [0x7d, 'f32'], [0x7c, 'f64'],
  [0x7b, 'v128'], [0x70, 'funcref'], [0x6f, 'externref']]);
const names = new Map([
  [0x00, 'unreachable'], [0x01, 'nop'], [0x02, 'block'], [0x03, 'loop'], [0x04, 'if'],
  [0x05, 'else'], [0x0b, 'end'], [0x0c, 'br'], [0x0d, 'br_if'], [0x0e, 'br_table'],
  [0x0f, 'return'], [0x10, 'call'], [0x11, 'call_indirect'], [0x12, 'return_call'],
  [0x13, 'return_call_indirect'], [0x1a, 'drop'], [0x1b, 'select'], [0x1c, 'select_t'],
  [0x20, 'local.get'], [0x21, 'local.set'], [0x22, 'local.tee'], [0x23, 'global.get'],
  [0x24, 'global.set'], [0x25, 'table.get'], [0x26, 'table.set'],
  [0x3f, 'memory.size'], [0x40, 'memory.grow'], [0x41, 'i32.const'], [0x42, 'i64.const'],
  [0x43, 'f32.const'], [0x44, 'f64.const'], [0xd0, 'ref.null'], [0xd1, 'ref.is_null'],
  [0xd2, 'ref.func'], [0xfc, 'misc'],
]);

export class Reader {
  constructor(bytes, start = 0, end = bytes.length) {
    this.bytes = bytes;
    this.offset = start;
    this.end = end;
  }

  byte() {
    assert(this.offset < this.end, `Unexpected end at byte ${this.offset}`);
    return this.bytes[this.offset++];
  }

  take(length) {
    assert(Number.isSafeInteger(length) && length >= 0 && this.offset + length <= this.end,
      `Out-of-range byte span at ${this.offset}, length ${length}`);
    const result = this.bytes.subarray(this.offset, this.offset + length);
    this.offset += length;
    return result;
  }

  unsigned(bits = 32) {
    let value = 0n;
    const start = this.offset;
    for (let shift = 0; shift < bits + 7; shift += 7) {
      const byte = this.byte();
      value |= BigInt(byte & 127) << BigInt(shift);
      if (!(byte & 128)) {
        assert(this.offset - start <= Math.ceil(bits / 7) && value < (1n << BigInt(bits)),
          `Unsigned LEB${bits} overflow at ${start}`);
        return Number(value);
      }
    }
    throw new Error(`Unterminated unsigned LEB${bits} at ${start}`);
  }

  signed(bits = 32) {
    let value = 0n, shift = 0, byte;
    const start = this.offset;
    do {
      byte = this.byte();
      value |= BigInt(byte & 127) << BigInt(shift);
      shift += 7;
      assert(shift <= bits + 6, `Signed LEB${bits} overflow at ${start}`);
    } while (byte & 128);
    if (byte & 64) value -= 1n << BigInt(shift);
    assert(value >= -(1n << BigInt(bits - 1)) && value < (1n << BigInt(bits - 1)),
      `Signed LEB${bits} overflow at ${start}`);
    return bits > 53 ? value.toString() : Number(value);
  }

  text() {
    return new TextDecoder('utf-8', { fatal: true }).decode(this.take(this.unsigned()));
  }

  vector(read) {
    const count = this.unsigned();
    const result = [];
    for (let index = 0; index < count; ++index) result.push(read(this, index));
    return result;
  }

  done() {
    assert.equal(this.offset, this.end, `Unconsumed bytes in span ending ${this.end}`);
  }
}

function valueType(reader) {
  const byte = reader.byte();
  assert(VALUE_TYPES.has(byte), `Unsupported value type 0x${byte.toString(16)}`);
  return VALUE_TYPES.get(byte);
}

function limits(reader) {
  const flags = reader.unsigned();
  assert(flags <= 3, `Unsupported limits flags ${flags}`);
  const minimum = reader.unsigned();
  const maximum = flags & 1 ? reader.unsigned() : null;
  return { minimum, maximum, shared: Boolean(flags & 2) };
}

function instruction(reader) {
  const start = reader.offset, opcode = reader.byte();
  let immediate = null;
  if ([0x02, 0x03, 0x04].includes(opcode)) {
    immediate = reader.signed(33);
  } else if ([0x0c, 0x0d, 0x10, 0x12, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26,
    0x3f, 0x40, 0xd2].includes(opcode)) {
    immediate = reader.unsigned();
  } else if (opcode === 0x0e) {
    immediate = { labels: reader.vector(r => r.unsigned()), default: reader.unsigned() };
  } else if (opcode === 0x11 || opcode === 0x13) {
    immediate = { type: reader.unsigned(), table: reader.unsigned() };
  } else if (opcode === 0x1c) {
    immediate = reader.vector(valueType);
  } else if (opcode >= 0x28 && opcode <= 0x3e) {
    immediate = { alignment: reader.unsigned(), offset: reader.unsigned() };
  } else if (opcode === 0x41) {
    immediate = reader.signed(32);
  } else if (opcode === 0x42) {
    immediate = reader.signed(64);
  } else if (opcode === 0x43 || opcode === 0x44) {
    immediate = { bits: reader.take(opcode === 0x43 ? 4 : 8).toString('hex') };
  } else if (opcode === 0xd0) {
    immediate = reader.signed(33);
  } else if (opcode === 0xfc) {
    const subopcode = reader.unsigned();
    immediate = { subopcode };
    if ([8, 10, 12, 14].includes(subopcode)) {
      immediate.indices = [reader.unsigned(), reader.unsigned()];
    } else if ([9, 11, 13, 15, 16, 17].includes(subopcode)) {
      immediate.indices = [reader.unsigned()];
    } else {
      assert(subopcode <= 7, `Unsupported misc opcode ${subopcode} at ${start}`);
    }
  } else {
    const plain = [0x00, 0x01, 0x05, 0x0b, 0x0f, 0x1a, 0x1b, 0xd1].includes(opcode)
      || (opcode >= 0x45 && opcode <= 0xc4);
    assert(plain, `Unsupported opcode 0x${opcode.toString(16)} at ${start}`);
  }
  return { offset: start, bytes: reader.offset - start, opcode,
    op: names.get(opcode) ?? (opcode >= 0x28 && opcode <= 0x3e ? 'memory.access'
      : `numeric.0x${opcode.toString(16)}`), immediate };
}

function expression(reader) {
  const result = [];
  let depth = 1;
  while (depth) {
    const item = instruction(reader);
    result.push(item);
    if ([0x02, 0x03, 0x04].includes(item.opcode)) ++depth;
    if (item.opcode === 0x0b) --depth;
  }
  return result;
}

function constantOffset(items) {
  return items.length === 2 && items[0].opcode === 0x41 ? items[0].immediate : null;
}

function descriptor(reader, kind) {
  if (kind === 0) return { type: reader.unsigned() };
  if (kind === 1) return { elementType: valueType(reader), ...limits(reader) };
  if (kind === 2) return limits(reader);
  if (kind === 3) return { valueType: valueType(reader), mutable: Boolean(reader.byte()) };
  throw new Error(`Unsupported external kind ${kind}`);
}

function controlGraph(instructions, functionIndex, bodyStart, build) {
  const prefix = `${build}/func/${functionIndex}`;
  const frames = [{ kind: 'function', start: bodyStart, body: instructions[0]?.offset,
    end: instructions.at(-1)?.offset, after: null }];
  const stack = [frames[0]], owner = new Map(), branchFrames = new Map(), ifFrames = new Map();
  const boundaries = new Set([instructions[0]?.offset]);
  for (const item of instructions) {
    owner.set(item.offset, stack.at(-1));
    if ([0x02, 0x03, 0x04].includes(item.opcode)) {
      const frame = { kind: item.op, start: item.offset, body: item.offset + item.bytes };
      frames.push(frame);
      stack.push(frame);
      boundaries.add(item.offset);
      boundaries.add(item.offset + item.bytes);
      if (item.opcode === 0x04) ifFrames.set(item.offset, frame);
    } else if (item.opcode === 0x05) {
      assert.equal(stack.at(-1)?.kind, 'if', `Unexpected else at ${item.offset}`);
      stack.at(-1).else = item.offset;
      stack.at(-1).elseBody = item.offset + item.bytes;
      boundaries.add(item.offset);
      boundaries.add(item.offset + item.bytes);
    } else if (item.opcode === 0x0b) {
      const frame = stack.pop();
      assert(frame, `Unbalanced end in function ${functionIndex}`);
      frame.end = item.offset;
      frame.after = item.offset + item.bytes;
      boundaries.add(item.offset);
      boundaries.add(item.offset + item.bytes);
    } else if ([0x0c, 0x0d, 0x0e].includes(item.opcode)) {
      const labels = item.opcode === 0x0e
        ? [...item.immediate.labels, item.immediate.default] : [item.immediate];
      const targets = labels.map(depth => {
        assert(depth < stack.length, `Invalid branch depth at ${item.offset}`);
        return stack[stack.length - depth - 1];
      });
      branchFrames.set(item.offset, targets);
      boundaries.add(item.offset);
      boundaries.add(item.offset + item.bytes);
    } else if ([0x00, 0x0f, 0x12, 0x13].includes(item.opcode)) {
      boundaries.add(item.offset);
      boundaries.add(item.offset + item.bytes);
    }
  }
  assert.equal(stack.length, 0, `Unclosed control frame in function ${functionIndex}`);
  const instructionByOffset = new Map(instructions.map(item => [item.offset, item]));
  const end = instructions.at(-1).offset + instructions.at(-1).bytes;
  boundaries.delete(end);
  const starts = [...boundaries].filter(value => instructionByOffset.has(value)).sort((a, b) => a - b);
  const basicBlocks = starts.map((start, index) => ({
    id: `${prefix}/block/${start - bodyStart}`, function: functionIndex,
    fileOffset: start, functionOffset: start - bodyStart,
    bytes: (starts[index + 1] ?? end) - start, successors: [],
  }));
  const blockByInstruction = new Map();
  let blockIndex = 0;
  for (const item of instructions) {
    while (blockIndex + 1 < basicBlocks.length && item.offset >= basicBlocks[blockIndex + 1].fileOffset) {
      ++blockIndex;
    }
    blockByInstruction.set(item.offset, basicBlocks[blockIndex]);
  }
  const branches = [];
  const destination = frame => frame.kind === 'loop' ? frame.body
    : frame.kind === 'function' ? null : frame.after;
  let lastIndex = 0;
  for (const block of basicBlocks) {
    const blockEnd = block.fileOffset + block.bytes;
    while (lastIndex + 1 < instructions.length && instructions[lastIndex + 1].offset < blockEnd) ++lastIndex;
    const last = instructions[lastIndex];
    const add = (kind, target, label = null) => {
      const targetBlock = target === null ? null : blockByInstruction.get(target)?.id ?? null;
      block.successors.push({ kind, target: targetBlock, label });
      branches.push({ id: `${prefix}/offset/${last.offset - bodyStart}/edge/${kind}/${label ?? ''}`,
        function: functionIndex, fileOffset: last.offset, functionOffset: last.offset - bodyStart,
        kind, label, target: targetBlock, targetFileOffset: target });
    };
    if (last.opcode === 0x04) {
      const frame = ifFrames.get(last.offset);
      add('if-true', frame.body);
      add('if-false', frame.elseBody ?? frame.after);
    } else if (last.opcode === 0x05) {
      add('else-skip', owner.get(last.offset).after);
    } else if (last.opcode === 0x0c || last.opcode === 0x0d) {
      add('branch', destination(branchFrames.get(last.offset)[0]), last.immediate);
      if (last.opcode === 0x0d) add('fallthrough', blockEnd);
    } else if (last.opcode === 0x0e) {
      branchFrames.get(last.offset).forEach((frame, index) => add(
        index === last.immediate.labels.length ? 'default' : 'case', destination(frame), index));
    } else if ([0x00, 0x0f, 0x12, 0x13].includes(last.opcode)) {
      add(last.opcode === 0 ? 'trap' : 'return', null);
    } else if (blockEnd < end) {
      add('fallthrough', blockEnd);
    } else {
      add('function-exit', null);
    }
  }
  return { basicBlocks, branches, frames: frames.map((frame, index) => ({
    ...frame, id: `${prefix}/control/${index}`, function: functionIndex,
    functionOffset: frame.start - bodyStart,
  })) };
}

export function parseWasm(bytes, { build = 'unbound', source = 'client.wasm' } = {}) {
  bytes = Buffer.from(bytes);
  assert.deepEqual(bytes.subarray(0, 8), Buffer.from([0, 97, 115, 109, 1, 0, 0, 0]),
    'Expected a WebAssembly v1 module');
  assert(WebAssembly.validate(bytes), 'WebAssembly engine rejected the module');
  const reader = new Reader(bytes, 8), sections = [], seen = new Set();
  const result = { schema: 'world.client-wasm-inventory/1', build, source,
    sha256: sha256(bytes), bytes: bytes.length, sections, types: [], imports: [], functions: [],
    tables: [], memories: [], globals: [], exports: [], elements: [], data: [], tableSlots: [],
    indirectCalls: [], tableWrites: [], controls: [], blocks: [], branches: [], instructions: [],
    selections: [], localAccesses: [], signatureUpperBounds: [],
    memoryAccesses: [], globalAccesses: [], start: null };
  let functionTypes = [], codeCount = 0, importFunctions = 0;
  while (reader.offset < reader.end) {
    const fileOffset = reader.offset, id = reader.byte(), length = reader.unsigned();
    const payloadOffset = reader.offset, end = payloadOffset + length;
    assert(end <= bytes.length, `Truncated section ${id}`);
    assert(id <= 12, `Unsupported section ${id}`);
    if (id !== 0) {
      assert(!seen.has(id), `Duplicate section ${id}`);
      seen.add(id);
    }
    const section = { id, fileOffset, payloadOffset, bytes: length,
      sha256: sha256(bytes.subarray(payloadOffset, end)) };
    sections.push(section);
    const r = new Reader(bytes, payloadOffset, end);
    if (id === 0) {
      section.name = r.text();
      r.take(r.end - r.offset);
    } else if (id === 1) {
      result.types = r.vector((r, index) => {
        assert.equal(r.byte(), 0x60, 'Expected function type');
        return { index, parameters: r.vector(valueType), results: r.vector(valueType) };
      });
      section.count = result.types.length;
    } else if (id === 2) {
      const kindIndices = [0, 0, 0, 0];
      result.imports = r.vector((r, index) => {
        const module = r.text(), name = r.text(), kind = r.byte();
        return { index, module, name, kind, kindIndex: kindIndices[kind]++, ...descriptor(r, kind) };
      });
      importFunctions = kindIndices[0];
      result.functions = result.imports.filter(item => item.kind === 0).map(item => ({
        id: `${build}/func/${item.kindIndex}`, index: item.kindIndex, imported: true,
        module: item.module, name: item.name, type: item.type, callers: [], callees: [],
      }));
      result.tables = result.imports.filter(item => item.kind === 1)
        .map(item => ({ ...item, index: item.kindIndex, imported: true }));
      result.memories = result.imports.filter(item => item.kind === 2)
        .map(item => ({ ...item, index: item.kindIndex, imported: true }));
      result.globals = result.imports.filter(item => item.kind === 3)
        .map(item => ({ ...item, index: item.kindIndex, imported: true }));
      section.count = result.imports.length;
    } else if (id === 3) {
      functionTypes = r.vector(r => r.unsigned());
      section.count = functionTypes.length;
    } else if (id === 4) {
      const tables = r.vector(r => ({ elementType: valueType(r), ...limits(r) }));
      tables.forEach(item => result.tables.push({ ...item, index: result.tables.length, imported: false }));
      section.count = tables.length;
    } else if (id === 5) {
      const memories = r.vector(limits);
      memories.forEach(item => result.memories.push({ ...item, index: result.memories.length, imported: false }));
      section.count = memories.length;
    } else if (id === 6) {
      const globals = r.vector(r => {
        const value = { valueType: valueType(r), mutable: Boolean(r.byte()) };
        const initializers = expression(r);
        return { ...value, initializers };
      });
      globals.forEach(item => result.globals.push({ ...item, index: result.globals.length, imported: false }));
      section.count = globals.length;
    } else if (id === 7) {
      result.exports = r.vector(r => ({ name: r.text(), kind: r.byte(), index: r.unsigned() }));
      section.count = result.exports.length;
    } else if (id === 8) {
      result.start = r.unsigned();
    } else if (id === 9) {
      result.elements = r.vector((r, index) => {
        const flags = r.unsigned();
        assert(flags <= 7, `Unsupported element flags ${flags}`);
        let table = null, initializer = null, elementType = 'funcref';
        if (flags === 0 || flags === 2 || flags === 4 || flags === 6) {
          table = flags === 2 || flags === 6 ? r.unsigned() : 0;
          initializer = expression(r);
        }
        if ([1, 2, 3].includes(flags)) assert.equal(r.byte(), 0, 'Expected function element kind');
        if ([5, 6, 7].includes(flags)) elementType = valueType(r);
        const entries = r.vector(r => flags < 4 ? r.unsigned() : expression(r));
        return { index, flags, table, initializer, memoryOffset: initializer ? constantOffset(initializer) : null,
          elementType, entries };
      });
      section.count = result.elements.length;
    } else if (id === 10) {
      codeCount = r.unsigned();
      section.count = codeCount;
      assert.equal(codeCount, functionTypes.length, 'Function and code counts differ');
      for (let bodyIndex = 0; bodyIndex < codeCount; ++bodyIndex) {
        const bodyBytes = r.unsigned(), bodyStart = r.offset, bodyEnd = bodyStart + bodyBytes;
        assert(bodyEnd <= end, `Function body ${bodyIndex} exceeds code section`);
        const body = new Reader(bytes, bodyStart, bodyEnd);
        const locals = body.vector(r => ({ count: r.unsigned(), type: valueType(r) }));
        const instructionStart = body.offset, items = expression(body);
        body.done();
        const index = importFunctions + bodyIndex;
        const fn = { id: `${build}/func/${index}`, index, imported: false, type: functionTypes[bodyIndex],
          fileOffset: bodyStart, bytes: bodyBytes, sha256: sha256(bytes.subarray(bodyStart, bodyEnd)),
          instructionOffset: instructionStart, instructionBytes: bodyEnd - instructionStart,
          instructionCount: items.length, locals, callers: [], callees: [] };
        result.functions.push(fn);
        const graph = controlGraph(items, index, bodyStart, build);
        result.controls.push(...graph.frames);
        result.blocks.push(...graph.basicBlocks);
        result.branches.push(...graph.branches);
        const calls = new Set();
        for (const item of items) {
          item.functionOffset = item.offset - bodyStart;
          if (item.opcode === 0x10 || item.opcode === 0x12) calls.add(item.immediate);
          if (item.opcode === 0x11 || item.opcode === 0x13) {
            result.indirectCalls.push({ id: `${build}/func/${index}/offset/${item.functionOffset}`,
              function: index, fileOffset: item.offset, functionOffset: item.functionOffset,
              ...item.immediate, candidateStatus: 'unknown',
              gaps: ['Pointer provenance and per-call feasible target constraints are not yet recovered.'] });
          }
          if (item.opcode >= 0x28 && item.opcode <= 0x3e) {
            result.memoryAccesses.push([index, item.functionOffset, item.opcode,
              item.immediate.alignment, item.immediate.offset]);
          }
          if (item.opcode === 0x23 || item.opcode === 0x24) {
            result.globalAccesses.push([index, item.functionOffset, item.opcode, item.immediate]);
          }
          if ([0x20, 0x21, 0x22].includes(item.opcode)) {
            result.localAccesses.push([index, item.functionOffset, item.opcode, item.immediate]);
          }
          if (item.opcode === 0x1b || item.opcode === 0x1c) {
            result.selections.push({ id: `${build}/func/${index}/offset/${item.functionOffset}/select`,
              function: index, fileOffset: item.offset, functionOffset: item.functionOffset,
              outcomes: ['condition-nonzero', 'condition-zero'] });
          }
          if (item.opcode === 0x26 || (item.opcode === 0xfc && [12, 14, 15, 17].includes(item.immediate.subopcode))) {
            result.tableWrites.push({ function: index, fileOffset: item.offset,
              functionOffset: item.functionOffset, op: item.op, immediate: item.immediate });
          }
        }
        fn.callees = [...calls].sort((a, b) => a - b);
        result.instructions.push({ function: index, fileOffset: instructionStart,
          format: ['functionOffset', 'byteLength', 'opcode', 'immediate'],
          items: items.map(item => [item.functionOffset, item.bytes, item.opcode, item.immediate]) });
        r.offset = bodyEnd;
      }
    } else if (id === 11) {
      result.data = r.vector((r, index) => {
        const flags = r.unsigned();
        assert(flags <= 2, `Unsupported data flags ${flags}`);
        const memory = flags === 1 ? null : flags === 2 ? r.unsigned() : 0;
        const initializer = flags === 1 ? null : expression(r);
        const length = r.unsigned(), fileOffset = r.offset;
        const payload = r.take(length);
        return { id: `${build}/data/${index}`, index, flags, memory, initializer,
          memoryOffset: initializer ? constantOffset(initializer) : null,
          fileOffset, bytes: length, sha256: sha256(payload) };
      });
      section.count = result.data.length;
    } else if (id === 12) {
      section.count = r.unsigned();
    }
    r.done();
    reader.offset = end;
  }
  reader.done();
  assert(codeCount > 0 && result.types.length > 0 && result.exports.length > 0, 'Empty module inventory');
  for (const fn of result.functions) {
    assert(result.types[fn.type], `Missing type ${fn.type} for function ${fn.index}`);
    fn.signature = result.types[fn.type];
    for (const target of fn.callees) {
      assert(result.functions[target], `Call target ${target} out of range`);
      result.functions[target].callers.push(fn.index);
    }
    fn.exports = result.exports.filter(item => item.kind === 0 && item.index === fn.index).map(item => item.name);
  }
  for (const table of result.tables) {
    assert(table.minimum < 1_000_000, 'Table exceeds inventory resource limit');
    for (let index = 0; index < table.minimum; ++index) {
      result.tableSlots.push({ id: `${build}/table/${table.index}/slot/${index}`,
        table: table.index, index, function: null, writes: [] });
    }
  }
  const slotsByKey = new Map(result.tableSlots.map(slot => [`${slot.table}/${slot.index}`, slot]));
  for (const segment of result.elements) {
    if (segment.table === null) continue;
    assert(Number.isInteger(segment.memoryOffset), 'Nonconstant element offset must be handled explicitly');
    segment.entries.forEach((entry, index) => {
      const slot = slotsByKey.get(`${segment.table}/${segment.memoryOffset + index}`);
      assert(slot, `Element ${segment.index} out of table bounds`);
      const target = typeof entry === 'number' ? entry
        : entry[0].opcode === 0xd2 ? entry[0].immediate : null;
      assert(target === null || result.functions[target], `Element target ${target} out of range`);
      slot.writes.push({ segment: segment.index, entry: index, function: target });
      slot.function = target;
    });
  }
  for (const call of result.indirectCalls) {
    assert(result.types[call.type] && result.tables[call.table], 'Invalid indirect call signature/table');
  }
  const signatureKey = type => JSON.stringify([type.parameters, type.results]);
  const tableTargets = new Set(result.tableSlots.map(slot => slot.function).filter(value => value !== null));
  result.signatureUpperBounds = result.types.map(type => ({
    type: type.index, signature: type,
    targets: [...tableTargets].filter(index =>
      signatureKey(result.types[result.functions[index].type]) === signatureKey(type)).sort((a, b) => a - b),
    status: 'signature-only-upper-bound-not-feasibility-proof',
  }));
  result.counts = {
    sections: sections.length, types: result.types.length, imports: result.imports.length,
    importedFunctions: importFunctions, internalFunctions: codeCount, functions: result.functions.length,
    exports: result.exports.length, exportedFunctions: result.exports.filter(item => item.kind === 0).length,
    tables: result.tables.length, tableSlots: result.tableSlots.length,
    initializedTableEntries: result.tableSlots.reduce((sum, slot) => sum + slot.writes.length, 0),
    distinctTableFunctions: new Set(result.tableSlots.map(slot => slot.function).filter(value => value !== null)).size,
    indirectCalls: result.indirectCalls.length, tableWrites: result.tableWrites.length,
    memories: result.memories.length, globals: result.globals.length, dataSegments: result.data.length,
    instructions: result.instructions.reduce((sum, fn) => sum + fn.items.length, 0),
    controlFrames: result.controls.length, basicBlocks: result.blocks.length, controlEdges: result.branches.length,
    selections: result.selections.length, memoryAccesses: result.memoryAccesses.length,
    globalAccesses: result.globalAccesses.length, localAccesses: result.localAccesses.length,
  };
  return result;
}
