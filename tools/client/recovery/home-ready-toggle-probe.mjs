import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { openOriginal } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';

const original = {
  ownerPresent: 5440332,
  viewsCount: 5440920,
  viewsData: 5440928,
  requestsCount: 5441752,
  requestsCapacity: 5441756,
  requestsData: 5441760,
  nextRequest: 5441764,
  toggleRequested: 6303240,
  toggleUntil: 6303248,
  toggleActive: 6303256,
  clockInitialized: 4648928,
  clockCached: 6236056,
  clockNow: 6236048,
};

function doubleHex(value) {
  const bytes = Buffer.alloc(8);
  bytes.writeDoubleLE(value);
  return bytes.readBigUInt64LE().toString(16);
}

export function homeReadyToggleCases() {
  const cases = [];
  const step = (name, reset, desired, now, owner = true, view = true, flags = 0) =>
    cases.push({ name, reset, desired, now, owner, view, flags });
  for (const owner of [false, true]) {
    for (const view of [false, true]) {
      for (let flags = 0; flags < 256; ++flags) {
        for (const desired of [false, true]) {
          step(`isolated-${+owner}-${+view}-${flags}-${+desired}`, true,
            desired, 100, owner, view, flags);
        }
      }
    }
  }
  for (const flags of [0, 2, 4, 6, 255]) {
    step(`sequence-${flags}-first`, true, true, 100, true, true, flags);
    step(`sequence-${flags}-duplicate`, false, true, 101, true, true, flags);
    step(`sequence-${flags}-opposite`, false, false, 102, true, true, flags);
    step(`sequence-${flags}-left`, false, true, 1101.9999999999998, true, true, flags);
    step(`sequence-${flags}-equal`, false, false, 2102, true, true, flags);
    step(`sequence-${flags}-later`, false, true, 4000, true, true, flags);
    step(`sequence-${flags}-owner-lost`, false, false, 4001, false, true, flags);
    step(`sequence-${flags}-view-lost`, false, false, 4002, true, false, flags);
  }
  for (const now of [0, -0, -1, -Infinity, Infinity, NaN, Number.MAX_VALUE]) {
    const key = doubleHex(now);
    step(`clock-${key}-fresh`, true, true, now);
    step(`clock-${key}-pending`, false, false, now);
  }
  for (const now of [1099.9999999999998, 1100, 1100.0000000000002,
    -Infinity, Infinity, NaN]) {
    const key = doubleHex(now);
    step(`expiry-${key}-first`, true, true, 100);
    step(`expiry-${key}-second`, false, true, now);
  }
  return cases;
}

export function homeReadyToggleInputLine(item) {
  return [item.reset, item.owner, item.view, item.flags, item.desired].map(Number)
    .concat(doubleHex(item.now)).join(' ');
}

export async function probeHomeReadyToggle() {
  const opened = await openOriginal({ observe_ready_request: 1501 });
  const e = opened.instance.exports;
  const bytes = new Uint8Array(e.Nf.buffer);
  const view = new DataView(bytes.buffer);
  const firstView = e.Qf(192);
  const viewList = e.Qf(4);
  bytes.fill(0, firstView, firstView + 192);
  view.setUint32(viewList, firstView, true);
  view.setUint32(original.viewsData, viewList, true);
  bytes[original.clockInitialized] = 1;
  bytes[original.clockCached] = 1;
  const observations = [];

  function clearRequests() {
    const count = view.getUint32(original.requestsCount, true);
    const data = view.getUint32(original.requestsData, true);
    for (let index = 0; index < count; ++index) {
      const object = view.getUint32(data + index * 16 + 8, true);
      e.Pf(view.getUint32(object + 24, true));
      e.Pf(object);
    }
    view.setUint32(original.requestsCount, 0, true);
    view.setUint32(original.nextRequest, 0, true);
  }

  try {
    for (const item of homeReadyToggleCases()) {
      if (item.reset) {
        clearRequests();
        bytes[original.toggleActive] = 0;
        bytes[original.toggleRequested] = 0;
        view.setFloat64(original.toggleUntil, 0, true);
      }
      bytes[original.ownerPresent] = Number(item.owner);
      view.setUint32(original.viewsCount, Number(item.view), true);
      bytes[firstView + 164] = item.flags;
      view.setFloat64(original.clockNow, item.now, true);
      e.observe_ready_request(Number(item.desired));
      const count = view.getUint32(original.requestsCount, true);
      const data = view.getUint32(original.requestsData, true);
      let commandHex = '';
      for (let index = 0; index < count; ++index) {
        const object = view.getUint32(data + index * 16 + 8, true);
        const buffer = view.getUint32(object + 24, true);
        const size = view.getUint32(object + 16, true);
        assert.equal(size, 2);
        commandHex += Buffer.from(bytes.subarray(buffer, buffer + size)).toString('hex');
      }
      const value = [count, bytes[original.toggleActive], bytes[original.toggleRequested],
        view.getBigUint64(original.toggleUntil, true).toString(16), commandHex].join(' ');
      observations.push({ name: item.name, value });
    }
    assert.deepEqual(opened.hostCalls, []);
  } finally {
    clearRequests();
    e.Pf(view.getUint32(original.requestsData, true));
    view.setUint32(original.requestsData, 0, true);
    view.setUint32(original.requestsCapacity, 0, true);
    e.Pf(viewList);
    e.Pf(firstView);
  }
  return {
    schema: 'client.home-ready-toggle-observation/1',
    build: BUILD,
    originalSha256: ORIGINAL_SHA,
    jsSha256: JS_SHA,
    transformation: opened.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    observations,
    hostCalls: opened.hostCalls,
    result: 'observed-not-accepted',
    limitations: [
      'Only exports are appended; original code and data remain unchanged.',
      'Owner, first-view and cached-clock values are explicit isolated fixture inputs.',
      'This does not click Ready, enter gameplay, or establish homepage rendering.',
    ],
  };
}

async function main() {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const result = await probeHomeReadyToggle();
  const destination = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(destination), { recursive: true });
  await fs.writeFile(destination, `${JSON.stringify(result, null, 2)}\n`, { flag: 'wx' });
  console.log(`Observed ${result.observations.length} original Ready requests.`);
}

if (process.argv[1] &&
    await fs.realpath(path.resolve(process.argv[1])).catch(() => undefined) === fileURLToPath(import.meta.url)) {
  main().catch(error => { console.error(error.stack ?? String(error)); process.exitCode = 1; });
}
