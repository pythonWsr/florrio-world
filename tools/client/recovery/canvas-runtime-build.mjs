import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { parse } from 'acorn';

import { extractCommandInterpreter } from './canvas-command-replay.mjs';

const stateNames = ['ac', 'rb', 'x', 'ma', 'ta', 'wa', 'xg', 'wb', 'Ia'];
const hash = bytes => createHash('sha256').update(bytes).digest('hex');

export function buildCanvasHost(originalBytes, bridgeBytes) {
  const interpreter = extractCommandInterpreter(originalBytes);
  const original = originalBytes.toString('utf8');
  const states = new Map();
  const visit = node => {
    if (!node || typeof node !== 'object') return;
    if (node.type === 'VariableDeclarator' && stateNames.includes(node.id?.name)) {
      const name = node.id.name;
      assert(!states.has(name), `Ambiguous original canvas state ${name}`);
      const source = original.slice(node.start, node.end);
      states.set(name, { name, start: node.start, end: node.end,
        sha256: hash(source), source });
    }
    for (const value of Object.values(node)) {
      if (Array.isArray(value)) value.forEach(visit);
      else if (value && typeof value === 'object') visit(value);
    }
  };
  visit(parse(original, { ecmaVersion: 'latest' }));
  assert.equal(states.size, stateNames.length, 'Incomplete original canvas state');
  const declarations = stateNames.map(name => states.get(name));
  const identity = {
    schema: 'florr.original-canvas-host/1',
    role: 'original-js-command-consumer',
    jsPath: interpreter.jsPath,
    jsSha256: interpreter.jsSha256,
    functions: interpreter.functions,
    declarations: declarations.map(({ source: ignored, ...value }) => value),
  };
  const source = `import { createCanvasRuntime } from './canvas-runtime.mjs';

export const originalCanvasIdentity = ${JSON.stringify(identity)};

function createOriginalCommandConsumer(callbacks) {
  let P = new Uint8Array(0), X = P;
  let ${declarations.map(value => value.source).join(',')};
  const { flushPending: Ya, contextLost: bc,
    contextRestored: cc, imageLoaded: uc } = callbacks;
${interpreter.source}
  return (heap, pointer, length) => { P = X = heap; Hd(pointer, length); };
}

export function bindCanvasRuntime(runtime, callbacks) {
  return createCanvasRuntime(runtime, createOriginalCommandConsumer, callbacks);
}
`;
  const module = Buffer.from(source);
  return {
    module,
    bridge: bridgeBytes,
    manifest: {
      ...identity,
      module: { path: 'canvas-host.mjs', bytes: module.length, sha256: hash(module) },
      bridge: { path: 'canvas-runtime.mjs', bytes: bridgeBytes.length, sha256: hash(bridgeBytes) },
      callbacks: ['flushPending', 'contextLost', 'contextRestored', 'imageLoaded'],
      memory: 'full-HEAPU8-with-absolute-span',
      limitations: [
        'The host consumes recovered command bytes; it does not construct a homepage.',
        'Original application startup and native resource callback consumers remain separate.',
      ],
    },
  };
}

async function main() {
  const args = process.argv.slice(2);
  assert(args.length === 2 && args[0] === '--out' && args[1],
    'Usage: node tools/client/recovery/canvas-runtime-build.mjs --out <new-directory>');
  const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../../..');
  const built = buildCanvasHost(
    await fs.readFile(path.join(root, 'reference/52618cae/client.js')),
    await fs.readFile(path.join(root, 'client/host/canvas_runtime.mjs')));
  const directory = path.resolve(args[1]);
  await fs.mkdir(path.dirname(directory), { recursive: true });
  await fs.mkdir(directory, { recursive: false });
  await fs.writeFile(path.join(directory, 'canvas-host.mjs'), built.module, { flag: 'wx' });
  await fs.writeFile(path.join(directory, 'identity.json'),
    `${JSON.stringify(built.manifest, null, 2)}\n`, { flag: 'wx' });
  console.log(`Extracted original canvas consumer ${built.manifest.module.sha256}.`);
}

if (process.argv[1] &&
    await fs.realpath(path.resolve(process.argv[1])).catch(() => undefined) === fileURLToPath(import.meta.url)) {
  await main();
}
