import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { parseArgs } from 'node:util';
import { canonical } from './fixture.mjs';

export function options(specification, help) {
  const parsed = parseArgs({
    options: { help: { type: 'boolean', short: 'h' }, ...specification },
    allowPositionals: false, strict: true,
  }).values;
  if (parsed.help) {
    console.log(help);
    return null;
  }
  for (const key of Object.keys(specification)) {
    if (!Object.hasOwn(specification[key], 'default') && key !== 'case' && key !== 'fixture') {
      assert(parsed[key], `Missing --${key}`);
    }
  }
  return parsed;
}

export async function newOutput(directory) {
  const output = path.resolve(directory);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.mkdir(output);
  return output;
}

export async function writeJson(file, value) {
  canonical(value);
  await fs.writeFile(file, `${JSON.stringify(value, null, 2)}\n`, { flag: 'wx' });
}

export function fail(error) {
  console.error(error.stack ?? String(error));
  process.exitCode = 1;
}
