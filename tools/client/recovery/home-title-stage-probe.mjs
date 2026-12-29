import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { addFunctionExports } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const stages = new Map([
  [-1, 'login_choices'], [0, 'ready'], [1, 'connecting'], [2, 'logging_in'],
  [3, 'nickname'], [4, 'nickname_pending'], [5, 'loading'], [6, 'passkey_required'],
]);

// Original-build coordinates are confined to this offline observer.
const original = {
  identityInitialized: 5650640, oauth2Data: 5650632, oauth2Login: 4655652,
  passkeyMode: 5650720, guestSelected: 4655592,
  ownerActive: 5440332, owner: 5440336,
  profileFresh: 5662554, accountInitialized: 5662552,
  accountConstructed: 5662553, accountPresent: 5662544,
  nicknameHeapLength: 5650764, nicknameShortLength: 5650771,
  nicknameOverrides: [5662361, 5662362], displayedLevel: 5662388,
  profileSuppressesPasskey: 5662363,
  passkeySupportInitialized: 5402656, passkeySupported: 5402655,
  passkeyPromptSkipped: 4663825,
  nicknamePending: 6263088, nicknameSubmittedAt: 6263080,
  clockInitialized: 4648928, clockCached: 6236056, clockSample: 6236048,
};

function doubleBits(value) {
  const bytes = Buffer.alloc(8);
  bytes.writeDoubleLE(value);
  return bytes.readBigUInt64LE().toString(16).padStart(16, '0');
}

const base = {
  identity: { oauth2Data: 0, oauth2Login: 0, passkeyMode: 0, guest: 1 },
  ownerActive: true, viewCollectionPresent: true, viewEntryPresent: true,
  profileFresh: true, accountPresent: true, nicknameEmpty: false,
  nicknameRepresentation: 'short', nicknameOverrideFlags: [false, false],
  displayedLevel: 1, browserSupportsPasskeys: false, passkeyPromptSkipped: false,
  profileSuppressesPasskey: false, nicknamePending: false,
  nowBits: doubleBits(3000), submittedAtBits: doubleBits(1000), firstViewFlags: 4,
};

export function homeTitleStageCases() {
  const cases = [];
  const add = (name, input = {}) => cases.push({ name, ...base, ...input });
  const identityTargets = [
    ['ready', {}],
    ['connecting', { viewCollectionPresent: false }],
    ['logging-in', { profileFresh: false }],
    ['nickname', { nicknameEmpty: true, displayedLevel: 11 }],
    ['nickname-pending', { nicknameEmpty: true, displayedLevel: 11,
      nicknamePending: true, nowBits: doubleBits(2999) }],
    ['passkey-required', { displayedLevel: 50, browserSupportsPasskeys: true }],
    ['loading', { firstViewFlags: 2 }],
  ];
  for (const oauth2Data of [0, 1, 255]) for (const oauth2Login of [0, 1, 2]) {
    for (const passkeyMode of [0, 1, 2, 3, 255]) for (const guest of [0, 1, 2, 255]) {
      for (const [target, state] of identityTargets) {
        add(`identity-${oauth2Data}-${oauth2Login}-${passkeyMode}-${guest}-${target}`, {
          ...state, identity: { oauth2Data, oauth2Login, passkeyMode, guest },
        });
      }
    }
  }
  for (let mask = 0; mask < 32; ++mask) {
    add(`view-and-profile-gates-${mask}`, {
      ownerActive: Boolean(mask & 1), viewCollectionPresent: Boolean(mask & 2),
      viewEntryPresent: Boolean(mask & 4), profileFresh: Boolean(mask & 8),
      accountPresent: Boolean(mask & 16),
      nicknameEmpty: true, displayedLevel: 50, browserSupportsPasskeys: true,
      nicknamePending: true, nowBits: doubleBits(1000),
    });
  }
  for (const representation of ['short', 'heap']) for (const nicknameEmpty of [false, true]) {
    for (let flags = 0; flags < 4; ++flags) for (let policy = 0; policy < 8; ++policy) {
      for (const displayedLevel of [0, 1, 10, 11, 49, 50, 200, 0x7fffffff, 0x80000000, 0xffffffff]) {
        for (const nicknamePending of [false, true]) for (const firstViewFlags of [0, 2, 4, 255]) {
          add(`profile-${representation}-${Number(nicknameEmpty)}-${flags}-${policy}`
            + `-${displayedLevel}-${Number(nicknamePending)}-${firstViewFlags}`, {
            nicknameRepresentation: representation, nicknameEmpty,
            nicknameOverrideFlags: [Boolean(flags & 1), Boolean(flags & 2)],
            displayedLevel, browserSupportsPasskeys: Boolean(policy & 1),
            passkeyPromptSkipped: Boolean(policy & 2),
            profileSuppressesPasskey: Boolean(policy & 4), nicknamePending,
            firstViewFlags, nowBits: doubleBits(2999),
          });
        }
      }
    }
  }
  for (let firstViewFlags = 0; firstViewFlags < 256; ++firstViewFlags) {
    add(`view-flags-${firstViewFlags}`, { firstViewFlags });
  }
  const timePairs = [
    ['before-boundary', '409f3fffffffffff', doubleBits(0)],
    ['exact-boundary', doubleBits(2000), doubleBits(0)],
    ['after-boundary', '409f400000000001', doubleBits(0)],
    ['negative-elapsed', doubleBits(-1), doubleBits(0)],
    ['signed-zero', doubleBits(-0), doubleBits(0)],
    ['now-nan', '7ff8000000001234', doubleBits(0)],
    ['submitted-nan', doubleBits(2000), 'fff8000000004321'],
    ['now-positive-infinity', doubleBits(Infinity), doubleBits(0)],
    ['now-negative-infinity', doubleBits(-Infinity), doubleBits(0)],
    ['submitted-positive-infinity', doubleBits(0), doubleBits(Infinity)],
    ['submitted-negative-infinity', doubleBits(0), doubleBits(-Infinity)],
    ['both-positive-infinity', doubleBits(Infinity), doubleBits(Infinity)],
    ['both-negative-infinity', doubleBits(-Infinity), doubleBits(-Infinity)],
  ];
  for (const submittedAt of [-1e9, 1e9, 2 ** 52, 2 ** 53, -(2 ** 52)]) {
    for (const elapsed of [1999, 2000, 2001]) {
      timePairs.push([`translated-${submittedAt}-${elapsed}`,
        doubleBits(submittedAt + elapsed), doubleBits(submittedAt)]);
    }
  }
  for (const [name, nowBits, submittedAtBits] of timePairs) {
    for (const nicknamePending of [false, true]) {
      add(`time-${name}-${Number(nicknamePending)}`, {
        nicknameEmpty: true, displayedLevel: 50, browserSupportsPasskeys: true,
        nicknamePending, nowBits, submittedAtBits,
      });
    }
  }
  return cases;
}

export function homeTitleStageInputLine(item) {
  const identity = item.identity;
  return [
    Number(Boolean(identity.oauth2Data || identity.oauth2Login
      || identity.passkeyMode === 1 || (identity.guest & 1))),
    Number(item.ownerActive && item.viewCollectionPresent && item.viewEntryPresent),
    Number(item.profileFresh), Number(item.accountPresent), Number(item.nicknameEmpty),
    item.displayedLevel, Number(item.nicknameOverrideFlags.some(Boolean)),
    Number(item.browserSupportsPasskeys), Number(item.passkeyPromptSkipped),
    Number(item.profileSuppressesPasskey), Number(item.nicknamePending),
    item.nowBits, item.submittedAtBits, item.firstViewFlags,
  ].join(' ');
}

export async function probeHomeTitleStage() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, { observe_title_stage: 665 });
  const module = await WebAssembly.compile(patched.bytes);
  const hostCalls = [], imports = {};
  for (const item of WebAssembly.Module.imports(module)) {
    assert.equal(item.kind, 'function');
    imports[item.module] ??= {};
    imports[item.module][item.name] = (...args) => {
      hostCalls.push({ name: `${item.module}.${item.name}`, args });
      throw new Error(`Undeclared original title-stage import ${item.module}.${item.name}`);
    };
  }
  const exports = (await WebAssembly.instantiate(module, imports)).exports;
  const heap = new Uint8Array(exports.Nf.buffer), view = new DataView(heap.buffer);
  const put32 = (at, value) => view.setUint32(at, value, true);
  const putDoubleBits = (at, bits) => view.setBigUint64(at, BigInt(`0x${bits}`), true);
  const allocate = size => {
    const pointer = exports.Qf(size);
    assert(pointer > 0 && pointer + size <= heap.length);
    heap.fill(0, pointer, pointer + size);
    return pointer;
  };
  const entries = allocate(4), firstView = allocate(168);
  heap[original.identityInitialized] = 1;
  heap[original.accountInitialized] = 1;
  heap[original.accountConstructed] = 1;
  heap[original.passkeySupportInitialized] = 1;
  heap[original.clockInitialized] = 1;
  heap[original.clockCached] = 1;
  put32(584, 0);
  put32(592, 0);
  put32(original.owner + 592, entries);
  const cases = homeTitleStageCases(), observations = [];
  for (const item of cases) {
    heap[original.oauth2Data] = item.identity.oauth2Data;
    heap[original.oauth2Login] = item.identity.oauth2Login;
    heap[original.passkeyMode] = item.identity.passkeyMode;
    heap[original.guestSelected] = item.identity.guest;
    heap[original.ownerActive] = Number(item.ownerActive);
    put32(original.owner + 584, item.viewCollectionPresent ? 1 : 0);
    put32(entries, item.viewEntryPresent ? firstView : 0);
    heap[firstView + 164] = item.firstViewFlags;
    heap[original.profileFresh] = Number(item.profileFresh);
    heap[original.accountPresent] = Number(item.accountPresent);
    put32(original.nicknameHeapLength, item.nicknameEmpty ? 0 : 1);
    heap[original.nicknameShortLength] = item.nicknameRepresentation === 'heap'
      ? 128 : item.nicknameEmpty ? 0 : 1;
    item.nicknameOverrideFlags.forEach((flag, index) => {
      heap[original.nicknameOverrides[index]] = Number(flag);
    });
    put32(original.displayedLevel, item.displayedLevel);
    heap[original.passkeySupported] = Number(item.browserSupportsPasskeys);
    heap[original.passkeyPromptSkipped] = Number(item.passkeyPromptSkipped);
    heap[original.profileSuppressesPasskey] = Number(item.profileSuppressesPasskey);
    heap[original.nicknamePending] = Number(item.nicknamePending);
    putDoubleBits(original.nicknameSubmittedAt, item.submittedAtBits);
    putDoubleBits(original.clockSample, item.nowBits);
    const nativeStage = exports.observe_title_stage();
    assert(stages.has(nativeStage), item.name);
    assert.equal(heap[original.nicknamePending], Number(item.nicknamePending), item.name);
    assert.equal(view.getBigUint64(original.nicknameSubmittedAt, true).toString(16).padStart(16, '0'),
      item.submittedAtBits, item.name);
    observations.push({ name: item.name, nativeStage, stage: stages.get(nativeStage) });
  }
  exports.Pf(firstView);
  exports.Pf(entries);
  assert.deepEqual(hostCalls, []);
  return {
    schema: 'client.home-title-stage-original/1', build: BUILD,
    originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA, transformation: patched.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    casesSha256: sha256(Buffer.from(JSON.stringify(cases))), observations, hostCalls,
    preconditions: [
      'Identity, account owner, browser capability and clock initializers have completed.',
      'The clock returns the exact supplied cached f64 value, including NaN and infinity.',
      'An absent selected owner has no first view; low-memory null-base view fields are zero.',
    ],
    scope: 'Original title-stage snapshot selection only; owner initialization, UI rendering, '
      + 'nickname submission, persistence, browser capability detection and gameplay are not accepted.',
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  process.stdout.write(`${JSON.stringify(await probeHomeTitleStage(), null, 2)}\n`);
}
