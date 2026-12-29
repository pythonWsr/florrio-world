import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { decodeCanvasCommands } from './canvas-commands.mjs';
import { normalizedPathBytes } from './import-home-icon-paths.mjs';
import { decodePathCommands, openVectorIconOriginal } from './vector-icon-cache-probe.mjs';

const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const packedPoints = [1065353216n, 4566003336427339777n, -4657368696132468739n];
const triangleText = 'M1 0L-0.5000000596046448 0.8660253882408142'
  + 'L-0.49999991059303284 -0.866025447845459Z';

export async function probeReadyIcons() {
  const runtime = await openVectorIconOriginal({
    observe_append_point: 395,
    observe_append_verb: 380,
    observe_path_changed: 387,
    observe_stroke: 403,
  });
  const exports = runtime.exports;
  const bytes = new Uint8Array(exports.Nf.buffer);
  const view = new DataView(bytes.buffer);
  const allocate = size => {
    const pointer = exports.Qf(size);
    assert(pointer > 0 && pointer + size <= bytes.length);
    bytes.fill(0, pointer, pointer + size);
    return pointer;
  };
  const clear = () => view.setUint32(4648944, 0, true);
  const materialize = (name, pointer) => {
    clear();
    const handlePointer = exports.observe_materialize_path(pointer);
    const handle = view.getUint32(handlePointer, true);
    const commands = decodePathCommands(runtime.commands(), handle);
    clear();
    exports.observe_fill_path(0, handle, bytes[pointer + 388] ? 0 : 1);
    const fill = decodeCanvasCommands(runtime.commands());
    assert.equal(fill.length, 1);
    assert.equal(fill[0].opcode, 10);
    return { name, commands,
      fillRule: fill[0].operands[2].value ? 'nonzero' : 'even_odd',
      normalizedSha256: hash(normalizedPathBytes(commands)) };
  };

  // Original-only fixture: replay the constructor's three packed points and
  // path-building calls. These offsets never enter the candidate runtime.
  const arrow = allocate(512);
  const arrowOutline = allocate(512);
  const temporary = allocate(16);
  const emptyString = allocate(16);
  exports.observe_svg_path(arrow, emptyString);
  for (const [index, packed] of packedPoints.entries()) {
    if (index) exports.observe_path_changed(arrow);
    view.setBigInt64(temporary, packed, true);
    exports.observe_append_point(arrow + 256, temporary);
    bytes[temporary + 15] = index ? 1 : 0;
    exports.observe_append_verb(arrow + 300, temporary + 15);
    if (index)
      view.setUint32(arrow + 396, view.getUint32(arrow + 396, true) | 1, true);
  }
  exports.observe_path_changed(arrow);
  bytes[temporary] = 5;
  exports.observe_append_verb(arrow + 300, temporary);
  bytes[arrow + 416] = 0;
  bytes[arrow + 424] = 0;
  exports.observe_stroke(arrowOutline, arrow, 0.48, 1, 1, 1);
  const paths = [
    materialize('arrow', arrow),
    materialize('arrow_outline', arrowOutline),
  ];
  assert.deepEqual(paths.map(entry => entry.commands.length), [5, 29]);
  assert(paths.every(entry => entry.fillRule === 'nonzero'));

  const parsed = runtime.parsePath(triangleText);
  assert.deepEqual(parsed.commands, paths[0].commands);
  assert.equal(parsed.fillRule, paths[0].fillRule);
  const parsedOutline = allocate(512);
  exports.observe_stroke(parsedOutline, parsed.pointer, 0.48, 1, 1, 1);
  const crossCheck = materialize('parsed_outline', parsedOutline);
  assert.deepEqual(crossCheck.commands, paths[1].commands);
  assert.equal(crossCheck.fillRule, paths[1].fillRule);

  return {
    schema: 'client.ready-icon-probe/1',
    originalSha256: '049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42',
    transformation: runtime.transformation,
    constructor: { function: 2238, packedPoints: packedPoints.map(String),
      verbs: [0, 1, 1, 5], stroke: { function: 403, width: Math.fround(0.48),
        cap: 1, join: 1, scale: 1 } },
    parserCrossCheck: true,
    paths,
    hostCalls: runtime.hostCalls,
    scope: 'Original path-construction, rounded-stroke and materialization fixtures only; no homepage visual acceptance.',
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  assert(args.length === 0 || (args.length === 2 && args[0] === '--out' && args[1]),
    'Usage: node tools/client/recovery/ready-icon-probe.mjs [--out report.json]');
  const text = `${JSON.stringify(await probeReadyIcons(), null, 2)}\n`;
  if (args.length) {
    const output = path.resolve(args[1]);
    await fs.mkdir(path.dirname(output), { recursive: true });
    await fs.writeFile(output, text);
    console.log(output);
  } else {
    console.log(text);
  }
}
