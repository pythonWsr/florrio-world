import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { BROWSER_SCENARIOS, discoveryDerivedFixture } from './browser-original.mjs';
import { loadBrowserSample } from './browser-stability.mjs';
import { canonical, sha256 } from './fixture.mjs';
import { newOutput, options, writeJson, fail } from './replay-cli.mjs';

const directory = path.dirname(fileURLToPath(import.meta.url));

function settingsVisibility(native) {
  assert(Number.isInteger(native.mainPanel), 'Missing original main-panel state');
  assert(Number.isInteger(native.settingsAlphaBits) && native.settingsAlphaBits >= 0 &&
    native.settingsAlphaBits <= 0xffffffff, 'Missing original Settings alpha bits');
  const bits = new DataView(new ArrayBuffer(4));
  bits.setUint32(0, native.settingsAlphaBits, true);
  const alpha = bits.getFloat32(0, true);
  assert(Number.isFinite(alpha) && alpha >= 0 && alpha <= 1, 'Invalid original Settings alpha');
  return { page: native.mainPanel, alphaBits: native.settingsAlphaBits, alpha,
    interactive: native.mainPanel === 1 && alpha >= 0.9 };
}

export function decodeBrowserMessages(report, state) {
  const sends = state.events.filter((event) => event.kind === 'websocket-send');
  assert.equal(sends.length, report.socketMessages.length, 'Native send/server receive count mismatch');
  const messages = report.socketMessages.map((message, index) => {
    assert.equal(message.hex, sends[index].value.hex, 'Native send/server receive bytes mismatch');
    return { ...message, frame: sends[index].frame };
  });
  return JSON.parse(execFileSync('python3', [path.join(directory, 'decode-browser-messages.py')], {
    input: JSON.stringify({ build: report.build, messages }), encoding: 'utf8',
    maxBuffer: 4 * 1024 * 1024,
  }));
}

export function verifySettingsChain(report, observation, decoded) {
  assert.equal(report.scenario, 'settings-adjacent-reopen');
  assert.equal(report.frames, 230);
  assert.equal(canonical(report.fixture), canonical(BROWSER_SCENARIOS[report.scenario]));
  assert.equal(report.networkFixture.serverInput, 'profile-initialize-derived');
  const port = new URL(report.networkFixture.socketUrl).port;
  assert.equal(canonical(report.networkFixture),
    canonical(discoveryDerivedFixture(Number(port), 'profile-initialize-derived')));
  assert.equal(report.socketUpgrades.length, 1);
  assert.equal(report.socketUpgrades[0].accepted, true);
  assert.equal(report.socketUpgrades[0].url, '/:443');
  assert.equal(report.socketMessages[0].hex.slice(0, 2), '30');
  assert.equal(canonical(report.serverMessages.map(({ url, ...message }) => message)),
    canonical(report.networkFixture.serverMessages));
  const state = observation.state;
  const delivered = state.events.filter((event) => event.kind === 'websocket-deliver');
  assert.equal(delivered.filter((event) => event.value.type === 'open').length, 1);
  assert.equal(delivered.filter((event) => event.value.type === 'message').length, 2);
  assert(delivered.every((event) => event.value.trusted === true), 'Synthetic browser event cannot count as native input');
  assert(state.input.every((event) => event.trusted), 'Untrusted input cannot count as real browser input');
  for (const action of report.fixture.actions) {
    const type = { move: 'mousemove', down: 'mousedown', up: 'mouseup',
      'key-down': 'keydown', 'key-up': 'keyup' }[action.kind];
    assert(state.input.some((event) => event.frame === action.frame && event.type === type &&
      (action.x === undefined || (event.x === action.x && event.y === action.y)) &&
      (action.key === undefined || event.key === action.key)), `Missing trusted action at frame ${action.frame}`);
  }
  const captures = new Map(report.captures.map((capture) => [capture.tag, capture]));
  assert.equal(canonical(report.captures.map((capture) => capture.tag)),
    canonical(report.fixture.captures.map((frame) => `frame-${frame}`)), 'Settings checkpoint set changed');
  const visibility = [];
  for (const capture of report.captures) {
    assert.equal(capture.native.accountData, 1, 'Profile parser did not naturally initialize account data');
    assert.equal(capture.native.profileReady, 1);
    assert.equal(capture.native.settingsInitialized, 1);
    const visible = settingsVisibility(capture.native);
    const closed = capture.tag === 'frame-190';
    assert.equal(visible.page, closed ? 0 : 1, `Original Settings page mismatch: ${capture.tag}`);
    assert.equal(visible.interactive, !closed, `Original Settings interaction gate mismatch: ${capture.tag}`);
    if (closed) assert(visible.alpha < 0.9, 'Closed Settings alpha did not cross the original disable threshold');
    const { alpha, ...recorded } = visible;
    visibility.push({ tag: capture.tag, ...recorded });
  }
  const expected = [
    { frame: 48, sequence: 3, field: 11, encodedTag: 10, value: 1, capture: 'frame-55', offset: 28 },
    { frame: 68, sequence: 4, field: 11, encodedTag: 10, value: 0, capture: 'frame-75', offset: 28 },
    { frame: 88, sequence: 5, field: 3, encodedTag: 2, value: 0, capture: 'frame-95', offset: 0 },
    { frame: 108, sequence: 6, field: 3, encodedTag: 2, value: 1, capture: 'frame-115', offset: 0 },
    { frame: 128, sequence: 7, field: 8, encodedTag: 9, value: 0, capture: 'frame-135', offset: 22 },
    { frame: 148, sequence: 8, field: 8, encodedTag: 9, value: 1, capture: 'frame-155', offset: 22 },
  ];
  const seen = new Map(), changes = [];
  for (const frame of decoded.frames) {
    for (const row of frame.records) {
      if (seen.has(row.sequence)) assert.equal(row.hex, seen.get(row.sequence), 'Reliable repeat changed earlier sequence');
      else {
        seen.set(row.sequence, row.hex);
        if (row.name === 'settings') changes.push({ frame: frame.frame, ...row });
      }
    }
  }
  assert.equal(changes.length, expected.length, 'Unexpected settings request, including adjacent blank or cancelled drag');
  for (const [index, wanted] of expected.entries()) {
    const change = changes[index];
    assert.equal(change.frame, wanted.frame);
    assert.equal(change.sequence, wanted.sequence);
    assert.equal(change.command, 43);
    assert.equal(canonical(change.fields), canonical([{
      encodedTag: wanted.encodedTag, field: wanted.field, hex: wanted.value.toString(16).padStart(2, '0'),
    }]));
    assert.equal(captures.get(wanted.capture).native.settingsBytes[wanted.offset], wanted.value);
  }
  const initial = captures.get('frame-40').native.settingsBytes;
  assert.equal(initial[28], 0);
  assert.equal(initial[0], 1);
  assert.equal(initial[22], 1);
  for (const tag of ['frame-155', 'frame-175', 'frame-190', 'frame-205', 'frame-225']) {
    assert.equal(canonical(captures.get(tag).native.settingsBytes), canonical(initial),
      `Settings changed during blank, close/reopen or cancelled drag: ${tag}`);
  }
  const settingsLabels = state.labels.filter((label) => /Hide other petals|Equip drops|Receive squad invites/.test(label.text));
  assert(settingsLabels.some((label) => label.frame > 197), 'Original settings labels were not drawn after reopen input');
  return { changes, trustedActions: report.fixture.actions.length,
    originalCommands: state.commands.length, labels: settingsLabels.length,
    baseline: { hideOtherPetals: initial[28], equipDrops: initial[0], receiveSquadInvites: initial[22] },
    noOpIntervals: ['blank frame165..175', 'Escape/reopen input frame185..205', 'drag-out release frame215..225'],
    visibility,
    visibilityReviewTargets: ['frame-190.png: closed-panel checkpoint',
      'frame-205.png: reopening checkpoint', 'frame-225.png: open-panel checkpoint'],
    visibilityBoundary: 'Read-only original page/alpha state verifies the f680 interaction gate; screenshots retain appearance. Hidden/offscreen text commands are not a visibility assertion.' };
}

export async function checkBrowserSettings({ sample, out }) {
  const run = await loadBrowserSample(sample, { allowDeclaredSockets: true });
  const decoded = decodeBrowserMessages(run.report, run.observation.state);
  const result = verifySettingsChain(run.report, run.observation, decoded);
  const output = await newOutput(out);
  const report = {
    schema: 'florr.client-original-settings-chain/1', role: 'original', status: 'observed',
    sample: run.source, reportSha256: run.reportSha256,
    observationSha256: run.report.observationSha256, rgbaSha256: run.report.canvas.rgbaSha256,
    decodedSha256: sha256(canonical(decoded)), result,
    decoderSha256: sha256(await fs.readFile(path.join(directory, 'decode-browser-messages.py'))),
    limitations: ['Original-only, with synthetic external inputs in the stated parser domain.',
      'No candidate input/rendering equivalence, production login or world-projection behavior is claimed.',
      'Raw settings tag bytes and logical field numbers are distinct and both are retained.'],
  };
  await writeJson(path.join(output, 'decoded.json'), decoded);
  await writeJson(path.join(output, 'report.json'), report);
  return { output, report };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try {
    const args = options({ sample: { type: 'string' }, out: { type: 'string' } },
      'Usage: node tools/client/recovery/browser-settings.mjs --sample <original-browser-run> --out <new-dir>\nVerify native input, original settings state, sparse fields and exact outgoing request boundaries.');
    if (args) {
      const { output, report } = await checkBrowserSettings(args);
      console.log(JSON.stringify({ output, status: report.status, changes: report.result.changes.length }));
    }
  } catch (error) { fail(error); }
}
