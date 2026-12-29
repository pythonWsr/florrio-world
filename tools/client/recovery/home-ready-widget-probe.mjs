import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { openOriginal } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';

const original = {
  profile: 5650728,
  profilePresent: 5662544,
  profileGuard: 5662552,
  profileInitialized: 5662553,
  biomeMask: 5661164,
  lockDeadline: 5661288,
  lockPresent: 5661296,
  biomeResourcesInitialized: 6474500,
  ownerPresent: 5440332,
  owner: 5440336,
};
const exports = { observe_biome_allowed: 2007, observe_biome_choices_visible: 2009 };
const deadlineCases = [
  { name: 'absent', present: false, deadline: 101 },
  { name: 'before', present: true, deadline: 99 },
  { name: 'equal', present: true, deadline: 100 },
  { name: 'after', present: true, deadline: 101 },
];
const options = [-1, 0, 1, 2, 3, 4, 5, 31, 0x7fffffff];

export async function probeHomeReadyWidget() {
  const opened = await openOriginal(exports);
  const e = opened.instance.exports;
  const bytes = new Uint8Array(e.Nf.buffer);
  const view = new DataView(bytes.buffer);
  const world = e.Qf(1024);
  assert(world > 0 && world + 1024 <= bytes.length);
  bytes.fill(0, world, world + 1024);
  view.setFloat64(world + 536, 100, true);
  view.setUint32(original.owner + 1396, world, true);
  bytes[original.profileGuard] = 1;
  bytes[original.profileInitialized] = 1;
  bytes[original.biomeResourcesInitialized] = 1;
  bytes[original.profilePresent] = 1;
  bytes[original.ownerPresent] = 1;
  bytes[original.owner + 12] = 1;

  const allowed = [];
  const visibility = [];
  for (let mask = 0; mask < 256; ++mask) {
    bytes[original.biomeMask] = mask;
    for (const deadline of deadlineCases) {
      bytes[original.lockPresent] = Number(deadline.present);
      view.setFloat64(original.lockDeadline, deadline.deadline, true);
      const locked = deadline.present && deadline.deadline > 100;
      const row = [];
      for (const option of options) {
        const actual = e.observe_biome_allowed(original.profile, 100, option) !== 0;
        const expected = locked ? option === 4 : option >= 0 && option <= 4 &&
          (option === 0 ? (mask & 31) !== 0 : (mask & (1 << option)) !== 0);
        assert.equal(actual, expected, `mask=${mask} deadline=${deadline.name} option=${option}`);
        row.push(actual);
      }
      allowed.push({ mask, deadline: deadline.name, values: row });
      const actual = e.observe_biome_choices_visible() !== 0;
      const count = options.filter((option, index) => option >= 0 && option <= 4 && row[index]).length;
      assert.equal(actual, count > 1, `visibility mask=${mask} deadline=${deadline.name}`);
      visibility.push({ mask, deadline: deadline.name, visible: actual });
    }
  }

  const ownerGates = [];
  bytes[original.biomeMask] = 31;
  bytes[original.lockPresent] = 0;
  for (const profilePresent of [false, true]) {
    bytes[original.profilePresent] = Number(profilePresent);
    for (const worldPresent of [false, true]) {
      bytes[original.owner + 12] = Number(worldPresent);
      const visible = e.observe_biome_choices_visible() !== 0;
      assert.equal(visible, profilePresent && worldPresent);
      ownerGates.push({ profilePresent, worldPresent, visible });
    }
  }
  assert.equal(opened.hostCalls.length, 0);
  e.Pf(world);

  return {
    schema: 'client.home-ready-widget-observation/1',
    build: BUILD,
    originalSha256: ORIGINAL_SHA,
    jsSha256: JS_SHA,
    transformation: opened.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    functions: exports,
    options,
    deadlineCases,
    allowed,
    visibility,
    ownerGates,
    hostCalls: opened.hostCalls,
    result: 'observed-not-accepted',
    preconditions: [
      'Only original function exports are appended; code and data are unchanged.',
      'Resource/profile initialization guards and optional owner/profile fields are explicit fixture inputs.',
      'The fixture world supplies Unix-seconds value 100 at the original consumer boundary.',
      'All host imports trap; no import was observed.',
    ],
    gaps: [
      'This does not observe natural startup, browser rendering, measurement, pointer interaction or animation.',
      'The original owner-present false branch is not exercised because it has no valid optional owner.',
      'Raw mask bits and deadline storage are analysis-only locators, not a proposed runtime layout.',
    ],
  };
}

async function main() {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out', 'Expected --out <new-file>');
  const destination = path.resolve(process.argv[3]);
  const result = await probeHomeReadyWidget();
  await fs.mkdir(path.dirname(destination), { recursive: true });
  await fs.writeFile(destination, `${JSON.stringify(result, null, 2)}\n`, { flag: 'wx' });
  console.log(`Observed ${result.allowed.length * result.options.length} original biome gates and ` +
    `${result.visibility.length + result.ownerGates.length} chooser visibility cases.`);
}

if (process.argv[1] &&
    await fs.realpath(path.resolve(process.argv[1])).catch(() => undefined) === fileURLToPath(import.meta.url)) {
  main().catch(error => { console.error(error.stack ?? String(error)); process.exitCode = 1; });
}
