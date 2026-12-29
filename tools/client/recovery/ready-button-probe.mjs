import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { decodeCanvasCommands } from './canvas-commands.mjs';
import { openVectorIconOriginal } from './vector-icon-cache-probe.mjs';

const paletteNames = ['garden', 'desert', 'ocean', 'jungle', 'hel'];

export async function probeReadyButtons() {
  const runtime = await openVectorIconOriginal({
    observe_button: 470,
    observe_biome_palette: 480,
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
  exports.observe_biome_palette();
  const palette = paletteNames.map((name, index) => ({
    name, color: [...bytes.slice(6474380 + index * 24, 6474383 + index * 24)],
  }));
  const disabledColor = [...bytes.slice(444512, 444515)];
  const paletteHostCalls = runtime.hostCalls.splice(0);

  // All addresses and layout writes below belong to original-only observation.
  const cases = [
    { name: 'idle' },
    { name: 'hover', hovered: true },
    { name: 'active', hovered: true, active: true },
    { name: 'primary-down', primaryDown: true },
    { name: 'primary-released', primaryReleased: true },
    { name: 'keyboard-down', keyboardDown: true },
    { name: 'touch-down', touches: 2 },
    { name: 'touch-released', releasedTouches: 1 },
    { name: 'stale-hover', hovered: true, stale: true },
    { name: 'stale-active', hovered: true, active: true, stale: true },
    { name: 'unregistered-hover', hovered: true, registered: false },
    { name: 'unregistered-active', active: true, registered: false },
    { name: 'null-control-active', active: true, nullControl: true },
  ].map(parameters => {
    const context = allocate(272);
    const control = allocate(640);
    const color = allocate(3);
    for (const offset of [0, 12, 104, 116])
      view.setFloat32(context + offset, 1, true);
    view.setFloat64(context + 168, 1, true);
    view.setUint32(context + 228, 77, true);
    bytes[context + 48] = 1;
    const generation = view.getUint32(5438104, true);
    view.setUint32(control + 448, generation + Number(Boolean(parameters.stale)), true);
    bytes[control + 628] = parameters.registered === false ? 0 : 1;
    bytes[control + 442] = Number(Boolean(parameters.hovered));
    bytes[control + 436] = Number(Boolean(parameters.primaryDown));
    bytes[control + 438] = Number(Boolean(parameters.keyboardDown));
    bytes[control + 440] = Number(Boolean(parameters.primaryReleased));
    view.setUint32(control + 456, parameters.touches ?? 0, true);
    view.setUint32(control + 512, parameters.releasedTouches ?? 0, true);
    bytes.set([29, 209, 41], color);
    view.setUint32(4648944, 0, true);
    exports.observe_button(context, parameters.nullControl ? 0 : control,
      color, 6, 6, 0, 0, 180, 50, 0, Number(Boolean(parameters.active)));
    const commands = decodeCanvasCommands(runtime.commands())
      .map(command => [command.opcode, ...command.operands.map(operand => operand.value)]);
    return { ...parameters, commands };
  });
  return {
    schema: 'client.ready-button-probe/1',
    originalSha256: '049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42',
    transformation: runtime.transformation,
    palette,
    disabledColor,
    paletteHostCalls,
    cases,
    drawHostCalls: runtime.hostCalls,
    scope: 'Original palette initialization and direct button drawing/feedback fixtures; registration is supplied by the fixture, not exercised.',
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  assert(args.length === 0 || (args.length === 2 && args[0] === '--out' && args[1]),
    'Usage: node tools/client/recovery/ready-button-probe.mjs [--out report.json]');
  const text = `${JSON.stringify(await probeReadyButtons(), null, 2)}\n`;
  if (args.length) {
    const output = path.resolve(args[1]);
    await fs.mkdir(path.dirname(output), { recursive: true });
    await fs.writeFile(output, text);
    console.log(output);
  } else {
    console.log(text);
  }
}
