#!/usr/bin/env node

import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { readFile, writeFile } from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { gunzipSync } from 'node:zlib';
import { parseWat } from '../../protocol/wat.mjs';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../../..');
const SOURCES = {
  'client.wasm': '049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42',
  'exports/petals.jsonl': 'c1cff51a19b55e4f8ee98b2f79ad8e86253d8f58c598f6a05bc81a0d3dca5549',
  'exports/mobs.jsonl': 'cceddbf5d1a78f208737fa0018cdddc52f46be98a704565001ab07fca3080df3',
};
const WAT_DIGEST = '0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5';
const RARITIES = 'common unusual rare epic legendary mythic ultra super eternal unique'.split(' ');
const validKey = value => /^[a-z][a-z0-9_]*$/.test(value);
const sha256 = bytes => createHash('sha256').update(bytes).digest('hex');

function parseArgs(argv) {
  const options = { cpp: path.join(ROOT, 'client/core/content_keys.cpp'), check: false };
  for (let index = 0; index < argv.length; ++index) {
    const argument = argv[index];
    if (argument === '--check') {
      options.check = true;
      continue;
    }
    if (!['--snapshot', '--cpp'].includes(argument)) {
      throw new Error(`Unknown option ${argument}; expected --snapshot <directory> [--cpp <file>] [--check]`);
    }
    const value = argv[++index];
    if (!value || value.startsWith('--')) throw new Error(`Missing value for ${argument}`);
    options[argument.slice(2)] = path.resolve(value);
  }
  if (!options.snapshot) throw new Error('--snapshot is required; this tool only reads local archived sources');
  return options;
}

export function dataSegments(wasm) {
  assert.equal(wasm.subarray(0, 8).toString('hex'), '0061736d01000000');
  let cursor = 8;
  function leb(signed = false) {
    let value = 0n;
    let shift = 0n;
    let byte;
    do {
      assert(cursor < wasm.length);
      byte = wasm[cursor++];
      value |= BigInt(byte & 127) << shift;
      shift += 7n;
      assert(shift <= 35n);
    } while (byte & 128);
    if (signed && (byte & 64)) value -= 1n << shift;
    const result = Number(value);
    assert(Number.isSafeInteger(result));
    return result;
  }
  const segments = [];
  while (cursor < wasm.length) {
    const section = wasm[cursor++];
    const size = leb();
    const end = cursor + size;
    assert(end <= wasm.length);
    if (section === 11) {
      const count = leb();
      for (let index = 0; index < count; ++index) {
        const flags = leb();
        assert([0, 1, 2].includes(flags));
        if (flags === 2) assert.equal(leb(), 0);
        let offset = null;
        if (flags === 0 || flags === 2) {
          assert.equal(wasm[cursor++], 0x41);
          offset = leb(true);
          assert(offset >= 0);
          assert.equal(wasm[cursor++], 0x0b);
        }
        const length = leb();
        assert(cursor + length <= end);
        if (offset !== null) segments.push({ offset, data: wasm.subarray(cursor, cursor + length) });
        cursor += length;
      }
      assert.equal(cursor, end);
    }
    cursor = end;
  }
  return segments;
}

function staticString(segments, pointer) {
  const segment = segments.find(entry =>
    pointer >= entry.offset && pointer < entry.offset + entry.data.length);
  if (!segment) return null;
  const start = pointer - segment.offset;
  const end = segment.data.indexOf(0, start);
  if (end < start || end - start > 80) return null;
  const key = segment.data.subarray(start, end).toString('ascii');
  return validKey(key) ? key : null;
}

function exportKeys(bytes, count) {
  const rows = bytes.toString('utf8').trim().split('\n').map(JSON.parse);
  const keys = new Map();
  for (const { id, sid } of rows) {
    assert(Number.isInteger(id) && id > 0 && id < count);
    assert(validKey(sid));
    assert(!keys.has(id));
    keys.set(id, sid);
  }
  return keys;
}

function staticMobKeys(body, segments) {
  const keys = new Map();
  const save = (id, pointer) => {
    const key = staticString(segments, pointer);
    if (id < 0 || id >= 85 || !key) return;
    if (keys.has(id)) assert.equal(keys.get(id), key);
    keys.set(id, key);
  };
  // Direct constructor calls carry destination, SID and numeric type together.
  for (const match of body.matchAll(/i32.const (\d+)\s+i32.const (\d+)\s+i32.const (\d+)\s+local.get 1/g)) {
    save(Number(match[3]), Number(match[2]));
  }
  // Temporary MobDefinition records store their SID immediately before type.
  const stores = new Map([...body.matchAll(/local.get 1\s+i32.const (\d+)\s+i32.store offset=(\d+)/g)]
    .map(match => [Number(match[2]), Number(match[1])]));
  for (const match of body.matchAll(/local.get 1\s+i32.const (\d+)\s+i32.store16 offset=(\d+)/g)) {
    save(Number(match[1]), stores.get(Number(match[2]) - 4));
  }
  return keys;
}

function completeKeys(keys, count) {
  assert.equal(keys.size, count);
  const result = [];
  for (let id = 0; id < count; ++id) {
    assert(keys.has(id), `Missing key for ID ${id}`);
    result.push(keys.get(id));
  }
  assert.equal(new Set(result).size, count);
  return result;
}

function staticRarityKeys(segments) {
  const commonPointers = [];
  const common = Buffer.from(`${RARITIES[0]}\0`);
  for (const { offset, data } of segments) {
    let at = -1;
    while ((at = data.indexOf(common, at + 1)) >= 0) commonPointers.push(offset + at);
  }
  const matches = [];
  for (const pointer of commonPointers) {
    const reference = Buffer.alloc(4);
    reference.writeUInt32LE(pointer);
    for (const { offset, data } of segments) {
      let at = -1;
      while ((at = data.indexOf(reference, at + 1)) >= 0) {
        if ((offset + at) % 4 || at + RARITIES.length * 4 > data.length) continue;
        const keys = RARITIES.map((_, index) =>
          staticString(segments, data.readUInt32LE(at + index * 4)));
        if (keys.every((key, index) => key === RARITIES[index])) matches.push(keys);
      }
    }
  }
  assert.equal(matches.length, 1, 'Expected one complete, contiguous rarity SID table');
  return matches[0];
}

function generatedCpp(petals, mobs, rarities) {
  const table = (name, keys) => `constexpr std::array<std::string_view, ${keys.length}> k${name}Keys{
${keys.map(key => `    ${JSON.stringify(key)},`).join('\n')}
};`;
  return `// Generated by tools/client/recovery/import-content-keys.mjs.
// Client build: 52618caec8c835bda88ce34c17aa6214ef3f7f84.
// Static source client.wasm SHA256:
// ${SOURCES['client.wasm']}.
// Archived petals.jsonl SHA256:
// ${SOURCES['exports/petals.jsonl']}.
// Archived mobs.jsonl SHA256:
// ${SOURCES['exports/mobs.jsonl']}.
// Mob f484 and petal f429 declarations supplement filtered archived exports.
// Rarities come from the static ten-entry SID table. No source is executed.
#include "core/content_keys.hpp"

#include <array>

namespace florr::client::core {
namespace {

${table('Petal', petals)}

${table('Mob', mobs)}

${table('Rarity', rarities)}

template <std::size_t Size>
std::string_view lookup(const std::array<std::string_view, Size>& keys,
                        std::uint32_t id) noexcept {
  return id < keys.size() ? keys[id] : std::string_view{};
}

}  // namespace

std::string_view petal_key(std::uint32_t id) noexcept {
  return lookup(kPetalKeys, id);
}

std::string_view mob_key(std::uint32_t id) noexcept {
  return lookup(kMobKeys, id);
}

std::string_view rarity_key(std::uint32_t id) noexcept {
  return lookup(kRarityKeys, id);
}

}  // namespace florr::client::core
`;
}

async function main() {
  const options = parseArgs(process.argv.slice(2));
  const files = new Map();
  for (const [name, digest] of Object.entries(SOURCES)) {
    const bytes = await readFile(path.join(options.snapshot, name));
    assert.equal(sha256(bytes), digest, `Unexpected source digest for ${name}`);
    files.set(name, bytes);
  }
  const wat = gunzipSync(await readFile(path.join(options.snapshot, 'evidence/protocol/new.wat.gz'))).toString('utf8');
  assert.equal(sha256(wat), WAT_DIGEST, 'Unexpected WAT digest');
  const { funcs } = parseWat(wat);
  const segments = dataSegments(files.get('client.wasm'));
  const mobs = staticMobKeys(funcs.get(484), segments);
  for (const [id, sid] of exportKeys(files.get('exports/mobs.jsonl'), 85)) {
    if (mobs.has(id)) assert.equal(mobs.get(id), sid);
    mobs.set(id, sid);
  }
  assert.equal(mobs.get(0), 'none');
  const petals = exportKeys(files.get('exports/petals.jsonl'), 119);
  const none = [...funcs.get(429).matchAll(/i32.const \d+\s+i32.const (\d+)\s+i32.store\b/g)]
    .map(match => staticString(segments, Number(match[1]))).filter(key => key === 'none');
  assert.equal(none.length, 1);
  petals.set(0, none[0]);
  const petalKeys = completeKeys(petals, 119);
  const mobKeys = completeKeys(mobs, 85);
  const rarityKeys = staticRarityKeys(segments);
  const cpp = generatedCpp(petalKeys, mobKeys, rarityKeys);
  if (options.check) {
    assert.equal(await readFile(options.cpp, 'utf8'), cpp, 'Generated content keys are stale');
  } else {
    await writeFile(options.cpp, cpp);
  }
  console.log(JSON.stringify({
    cpp: path.relative(ROOT, options.cpp),
    petals: petalKeys.length,
    mobs: mobKeys.length,
    rarities: rarityKeys.length,
    checked: options.check,
    sha256: sha256(cpp),
  }));
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  await main();
}
