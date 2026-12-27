import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import fs from 'node:fs';
import path from 'node:path';
import readline from 'node:readline';
import { fileURLToPath } from 'node:url';
import { traceValue } from './value-flow.mjs';

const sha256 = bytes => createHash('sha256').update(bytes).digest('hex');
const width = opcode => [0x2c, 0x2d, 0x30, 0x31].includes(opcode) ? 1
  : [0x2e, 0x2f, 0x32, 0x33].includes(opcode) ? 2 : [0x29, 0x2b].includes(opcode) ? 8 : 4;

function frontier(flow, id) {
  const value = flow.values[id];
  if (value[0] !== 2) return { value: id, kind: flow.valueKinds[value[0]], owner: value[1] };
  const operation = flow.operations[value[1]];
  return { value: id, offset: operation[0], absolute: flow.bodyOffset + operation[0],
    opcode: operation[1], immediate: operation[4] };
}

export async function scanPlayerByteSources(directory) {
  const identityBytes = fs.readFileSync(path.join(directory, 'identity.json'));
  const identity = JSON.parse(identityBytes);
  const summary = JSON.parse(fs.readFileSync(path.join(directory, 'summary.json')));
  assert.equal(identity.schema, 'world.client-wasm-value-flow-identity/1');
  assert.equal(summary.schema, 'world.client-wasm-value-flow-summary/1');
  assert.equal(identity.build, '52618caec8c835bda88ce34c17aa6214ef3f7f84');
  assert.equal(identity.original.wasm, '049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42');
  assert.equal(summary.identitySha256, sha256(identityBytes), 'Flow identity changed');
  assert.equal(summary.unresolvedFunctions.length, 0, 'Unresolved flow functions');
  assert.equal(summary.unselectedFunctions, 0, 'Incomplete function selection');
  const report = { schema: 'world.client-player-byte-source-scan/1', build: identity.build,
    originalSha256: identity.original.wasm, flowSha256: summary.flow.sha256,
    functions: 0, instructions: 0, reachableOverlappingLoads: 0, candidates: [], renderArguments: [],
    aliasClosureComplete: false, semanticAcceptance: false,
    boundary: 'Intraprocedural dependency frontiers only; matching offsets do not establish object identity.' };
  const digest = createHash('sha256'), seen = new Set();
  const input = fs.createReadStream(path.join(directory, 'flow.ndjson'));
  input.on('data', bytes => digest.update(bytes));
  for await (const line of readline.createInterface({ input, crlfDelay: Infinity })) {
    const flow = JSON.parse(line);
    assert.equal(flow.schema, 'world.client-wasm-value-flow/1');
    assert.equal(flow.status, 'function-stack-local-flow-complete-memory-and-calls-opaque');
    assert(!seen.has(flow.function), 'Duplicate flow function');
    seen.add(flow.function);
    ++report.functions;
    report.instructions += flow.instructions;
    for (const operation of flow.operations) {
      const [offset, opcode, inputs, , immediate] = operation;
      if (flow.function === 2242 && opcode === 0x10 && immediate === 870) {
        const trace = traceValue(flow, inputs[2]);
        assert(trace.complete, 'Render argument trace budget exhausted');
        report.renderArguments.push({ call: offset, absolute: flow.bodyOffset + offset,
          sources: trace.frontiers.map(id => frontier(flow, id)) });
      }
      if (opcode < 0x28 || opcode > 0x35 ||
          !(immediate.offset <= 16 && immediate.offset + width(opcode) > 16)) continue;
      ++report.reachableOverlappingLoads;
      const trace = traceValue(flow, inputs[0]);
      assert(trace.complete, 'Load base trace budget exhausted');
      const sources = trace.frontiers.map(id => frontier(flow, id));
      const matchingSources = sources.filter(source =>
        (source.opcode === 0x28 && source.immediate.offset === 68) ||
        (source.opcode === 0x10 && source.immediate === 650));
      if (matchingSources.length) report.candidates.push({ function: flow.function,
        load: offset, absolute: flow.bodyOffset + offset, opcode, width: width(opcode),
        frontierCount: sources.length, matchingSources });
    }
  }
  assert.equal(digest.digest('hex'), summary.flow.sha256, 'Flow content changed');
  assert.deepEqual([...seen].sort((a, b) => a - b), identity.selectedFunctions);
  assert.equal(report.functions, summary.internalFunctionDenominator);
  assert.equal(report.instructions, summary.instructionDenominator);
  return report;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv.length === 4 && process.argv[2] === '--flow',
    'Usage: node tools/client/recovery/player-byte-source-scan.mjs --flow FLOW_DIRECTORY');
  console.log(JSON.stringify(await scanPlayerByteSources(path.resolve(process.argv[3])), null, 2));
}
