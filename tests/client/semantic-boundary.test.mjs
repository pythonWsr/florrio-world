import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import test from 'node:test';
import { fileURLToPath } from 'node:url';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..');
const SEMANTIC_DIRECTORIES = ['core', 'input', 'net', 'render', 'ui', 'world'];

async function sources(directory) {
  const files = [];
  for (const entry of await fs.readdir(directory, { withFileTypes: true })) {
    const absolute = path.join(directory, entry.name);
    assert(!entry.isSymbolicLink(), `Semantic source cannot be a symlink: ${absolute}`);
    if (entry.isDirectory()) files.push(...await sources(absolute));
    else if (/\.(?:cpp|hpp)$/.test(entry.name)) files.push(absolute);
  }
  return files;
}

test('semantic layers do not depend on host layouts or linear-memory APIs', async () => {
  let checked = 0;
  for (const directory of SEMANTIC_DIRECTORIES) {
    for (const file of await sources(path.join(ROOT, 'client', directory))) {
      const relative = path.relative(ROOT, file);
      const source = await fs.readFile(file, 'utf8');
      for (const [, include] of source.matchAll(
        /^[ \t]*#[ \t]*include[ \t]*["<]([^">]+)[">]/gm)) {
        assert(!include.split('/').includes('host') &&
          path.posix.basename(include) !== 'linear_memory.hpp',
        `${relative} must not include the host boundary: ${include}`);
      }
      assert.doesNotMatch(source,
        /\b(?:LinearMemory|wasm_memory|__builtin_wasm_memory_size)\b/,
        `${relative} must express state as typed values, not Wasm memory`);
      ++checked;
    }
  }
  assert(checked > 0, 'No semantic sources were checked');
  await fs.access(path.join(ROOT, 'client/host/linear_memory.hpp'));
  await assert.rejects(fs.access(path.join(ROOT, 'client/core/linear_memory.hpp')),
    { code: 'ENOENT' });
});
