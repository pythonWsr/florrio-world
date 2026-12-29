import assert from 'node:assert/strict';
import { spawn, spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { createInterface } from 'node:readline';
import { pathToFileURL } from 'node:url';
import { after, before, test } from 'node:test';
import { buildCandidate } from '../../tools/client/recovery/build.mjs';

const root = path.resolve(import.meta.dirname, '../..');
const stage = { choices: 0, connecting: 1, loggingIn: 2, nickname: 3,
  loading: 5, passkey: 6, ready: 7 };
const configurations = {};
let temporary;
let fixtureBinary;

before(async () => {
  temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-browser-owner-'));
  fixtureBinary = path.join(temporary, 'wire-fixture');
  const compiled = spawnSync('c++', ['-std=c++20', '-Wall', '-Wextra', '-Werror',
    '-Iclient', '-Iserver', 'tests/client/home-browser-wire-fixture.cpp',
    'client/net/settings_profile.cpp', 'client/net/packet_reader.cpp',
    'client/net/packet_writer.cpp', '-o', fixtureBinary],
  { cwd: root, encoding: 'utf8' });
  assert.equal(compiled.status, 0, compiled.stdout + compiled.stderr);
  for (const config of ['diagnostic', 'release']) {
    const supplied = process.env[`CLIENT_BROWSER_${config.toUpperCase()}_DIRECTORY`];
    const directory = supplied ?? path.join(temporary, config);
    if (!supplied) await buildCandidate({ config, runtime: 'browser', out: directory });
    const create = (await import(pathToFileURL(path.join(directory, 'client.mjs')).href)).default;
    configurations[config] = await create({
      wasmBinary: await fs.readFile(path.join(directory, 'client.wasm')),
    });
  }
});

after(async () => {
  if (temporary) await fs.rm(temporary, { recursive: true, force: true });
});

function wireFixture() {
  const child = spawn(fixtureBinary, [], { stdio: ['pipe', 'pipe', 'inherit'] });
  const lines = createInterface({ input: child.stdout });
  const pending = [];
  lines.on('line', line => pending.shift()?.resolve(JSON.parse(line)));
  child.on('error', error => {
    for (const request of pending.splice(0)) request.reject(error);
  });
  const exited = new Promise(resolve => child.once('exit', resolve));
  return {
    call(command) {
      return new Promise((resolve, reject) => {
        pending.push({ resolve, reject });
        child.stdin.write(`${command}\n`);
      }).then(result => {
        assert.equal(result.error, undefined, command);
        return result;
      });
    },
    async close() {
      child.stdin.end();
      await exited;
      lines.close();
    },
  };
}

function application(runtime, beforeStart = () => {}) {
  const outgoing = [];
  const app = runtime.createHomeApplication(() => {});
  assert(app.setTextHost((text, size) => text.length * size * 0.5, () => undefined));
  assert(app.setNetworkHost(bytes => { outgoing.push(bytes.slice()); return true; }, () => {}));
  app.configureBrowser('en-US', false, false, true);
  beforeStart(app);
  app.resize(1280, 720, runtime.UiDevice.desktop);
  assert(app.start(0, 0));
  return { app, outgoing };
}

function nicknameHost(app) {
  const state = {
    present: false, value: '', focused: false, placements: [], writes: [],
    creations: 0, removals: 0, anchor: 0, focus: 0,
  };
  assert(app.setNicknameInputHost(
    layout => {
      if (!state.present) {
        state.value = layout.initialValue;
        ++state.creations;
      }
      state.present = true;
      state.placements.push(layout);
      state.focused = layout.focused;
    },
    previous => state.present && state.value !== previous
      ? { value: state.value } : undefined,
    () => {
      state.present = state.focused = false;
      ++state.removals;
    },
    value => {
      state.value = value;
      state.writes.push(value);
    },
    () => state.present ? { anchor: state.anchor, focus: state.focus } : undefined,
    (anchor, focus) => { state.anchor = anchor; state.focus = focus; },
    () => { state.focused = true; app.nicknameInputFocus(); },
    () => { state.focused = false; }));
  return state;
}

function selectGuest(app) {
  const state = app.snapshot();
  const top = (state.logicalHeight - state.titleFontSize * 1.4 -
    (20 + state.loginHeight) - 60) / 2;
  const x = state.pixelWidth / 2;
  const y = (top + state.titleFontSize * 1.4 + 20 + 22.5) * state.scale;
  app.pointer(x, y, true, true, false, false);
  assert(app.frame(16));
  app.pointer(x, y, false, false, true, false);
  assert(app.frame(32));
  assert.equal(app.snapshot().guestSelected, true);
}

function selectPasskey(app) {
  const state = app.snapshot();
  const top = (state.logicalHeight - state.titleFontSize * 1.4 -
    (20 + state.loginHeight) - 60) / 2;
  const x = state.pixelWidth / 2;
  const y = (top + state.titleFontSize * 1.4 + 20 + 65 + 22.5) * state.scale;
  app.pointer(x, y, true, true, false, false);
  assert(app.frame(16));
  app.pointer(x, y, false, false, true, false);
  assert(app.frame(32));
  assert.equal(app.snapshot().passkeyMode, 1);
}

function passkeyHost(app) {
  const state = { get: [], create: [], effects: [] };
  assert(app.setPasskeyHost(
    request => state.create.push(request),
    request => state.get.push(request),
    () => state.effects.push(['prevent']),
    details => state.effects.push(['details', details]),
    credential => state.effects.push(['unknown', [...credential]]),
    () => state.effects.push(['clear'])));
  return state;
}

function assertionFixture() {
  return {
    clientData: Buffer.from('fixture-client-data'),
    authenticatorData: Uint8Array.of(0, 128, 255),
    signature: Uint8Array.of(255, 1),
    userHandle: Buffer.from('fixture-handle'),
    credentialId: Uint8Array.of(2, 3, 4),
  };
}

async function deliver(app, wire, command) {
  const { frame } = await wire.call(command);
  return app.socketMessage(Buffer.from(frame, 'hex'));
}

async function drain(outgoing, wire) {
  const decoded = [];
  for (const bytes of outgoing.splice(0)) {
    decoded.push(await wire.call(`receive ${Buffer.from(bytes).toString('hex')}`));
  }
  return decoded;
}

for (const config of ['diagnostic', 'release']) {
  test(`${config} shared clock preserves origin, frame cache and read-free snapshots`, async () => {
    const runtime = configurations[config];
    let app;
    let reads = 0;
    const samples = [1000, 1001, 1016, 1032];
    const measured = [];
    const flushed = [];
    const read = () => {
      assert(reads < samples.length);
      return samples[reads++];
    };
    app = runtime.createHomeApplication(() => {
      const state = app.snapshot();
      flushed.push({ reads, cached: state.clockSampleCached });
    });
    try {
      assert.equal(app.setClockHost(undefined, true), false);
      assert.equal(reads, 0);
      assert.equal(app.setClockHost(read, false), true);
      assert.equal(reads, 2);
      assert.equal(app.snapshot().clockOriginMs, 1000);
      assert.equal(app.snapshot().clockSourceInitialized, true);
      assert.equal(app.snapshot().clockSourcePreferred, false);
      assert.equal(app.setClockHost(read, true), false);
      assert.equal(reads, 2);
      assert(app.setTextHost((text, size) => {
        const state = app.snapshot();
        measured.push({ reads, cached: state.clockSampleCached });
        return text.length * size * 0.5;
      }, () => undefined));
      app.configureBrowser('en-US', false, false, false);
      app.resize(1280, 720, runtime.UiDevice.desktop);
      measured.length = 0;
      assert(app.start(10, 20));
      assert.equal(reads, 3);
      assert.equal(app.snapshot().sampleMs, 20);
      assert.equal(app.snapshot().renderSampleMs, 1016);
      assert.equal(app.snapshot().clockOriginMs, 1000);
      assert(Math.abs(app.snapshot().backgroundY - 1.2799912691116333) < 1e-6);
      assert(measured.some(item => item.cached && item.reads === 3));
      assert.deepEqual(flushed.at(-1), { reads: 3, cached: false });
      measured.length = 0;
      assert(app.frame(36));
      assert.equal(reads, 4);
      assert.equal(app.snapshot().sampleMs, 36);
      assert.equal(app.snapshot().renderSampleMs, 1032);
      assert(measured.length > 0 && measured.every(item => item.cached && item.reads === 4));
      assert.deepEqual(flushed.at(-1), { reads: 4, cached: false });
      assert.equal(app.snapshot().clockSampleCached, false);
      assert.equal(app.snapshot().clockOriginMs, 1000);
      assert.equal(reads, 4);
      assert.equal(app.setClockHost(read, true), false);
    } finally {
      app.dispose();
      assert.equal(app.setClockHost(read, true), false);
      app.delete();
    }
  });

  test(`${config} renderer consumers share one host sample per frame`, async () => {
    const wire = wireFixture();
    let reads = 0;
    const { app, outgoing } = application(configurations[config], value => {
      assert(value.setClockHost(() => ++reads * 16, true));
    });
    try {
      selectGuest(app);
      app.beginNativeSession('', '');
      assert(app.socketOpened());
      await drain(outgoing, wire);
      assert.equal(await deliver(app, wire, 'profile 7 1 0 0 0'), 0);
      await drain(outgoing, wire);
      assert.equal(await deliver(app, wire, 'snapshot 7 1 0 4'), 0);
      await drain(outgoing, wire);
      for (let frame = 0; frame < 80; ++frame) {
        const before = reads;
        assert(app.frame(48 + frame * 16));
        assert.equal(reads, before + 1);
        assert.equal(app.snapshot().clockSampleCached, false);
      }
      assert.equal(app.snapshot().readyRendered, true);
      assert.equal(app.snapshot().readyChecked, false);
      assert.equal(app.snapshot().clockSourcePreferred, true);
      const before = reads;
      app.snapshot();
      app.snapshot();
      assert.equal(reads, before);
    } finally {
      app.dispose();
      app.delete();
      await wire.close();
    }
  });

  for (const response of ['profile', 'unknown']) {
    test(`${config} Passkey ${response} consumes the owned assertion and resets on the next frame`, async () => {
      const wire = wireFixture();
      let host;
      const { app, outgoing } = application(configurations[config],
        value => { host = passkeyHost(value); });
      try {
        app.beginNativeSession('', '');
        assert(app.socketOpened());
        await drain(outgoing, wire);
        assert.equal(await deliver(app, wire, 'command 7 1 6004007f80ff'), 0);
        await drain(outgoing, wire);
        assert.equal(host.get.length, 0, 'An idle preloaded challenge must not open WebAuthn');
        assert.equal(app.snapshot().passkeyChallengeBytes, 4);
        selectPasskey(app);
        assert.equal(host.get.length, 1);
        const request = host.get[0];
        assert.deepEqual([...request.challenge], [0, 127, 128, 255]);
        assert.equal(app.snapshot().passkeyInFlight, true);
        assert.equal(app.snapshot().passkeyPendingGet, 1);
        const result = assertionFixture();
        app.passkeyGetResult(request.requestId, result);
        result.signature.fill(0);
        assert.equal(app.snapshot().passkeyInFlight, false);
        assert.equal(app.snapshot().passkeyChallengeBytes, 0);
        assert.deepEqual([...request.challenge], [0, 127, 128, 255],
          'Browser request bytes must survive owner challenge consumption');
        const submissions = (await drain(outgoing, wire))
          .flatMap(row => row.requests ?? []);
        const payload = Buffer.concat([
          Buffer.from('fixture-client-data\0'), Buffer.from([3, 0, 128, 255]),
          Buffer.from([2, 255, 1]), Buffer.from('fixture-handle\0'),
          Buffer.from([3, 2, 3, 4]),
        ]);
        assert.deepEqual(submissions, [{
          sequence: 1, command: 57,
          payload: Buffer.concat([Buffer.from([payload.length]), payload]).toString('hex'),
        }]);
        app.passkeyGetResult(request.requestId, undefined);
        assert.equal(app.snapshot().passkeyMode, 1);
        assert.equal(app.snapshot().passkeyPendingGet, 0);
        assert.deepEqual((await drain(outgoing, wire)).flatMap(row => row.requests ?? []), []);

        if (response === 'profile') {
          assert.equal(await deliver(app, wire, 'profile 7 2 0 0 0 Fixture_Name'), 0);
          assert.equal(host.effects.length, 1);
          assert.equal(host.effects[0][0], 'details');
          assert.equal(host.effects[0][1].name, 'Fixture_Name');
          assert.equal(host.effects[0][1].displayName, 'Fixture_Name');
          assert.equal(Buffer.from(host.effects[0][1].userId).toString(), 'fixture-handle');
          assert.equal(await deliver(app, wire, 'profile 7 3 0 0 0 Fixture_Name'), 0);
        } else {
          assert.equal(await deliver(app, wire, 'command 7 2 0303090304'), 0);
          assert.equal(host.effects.length, 0, 'Mismatched credential must retain the assertion');
          assert.equal(await deliver(app, wire, 'command 7 3 0303020304'), 0);
          assert.deepEqual(host.effects, [['unknown', [2, 3, 4]]]);
        }
        assert.equal(await deliver(app, wire, 'command 7 4 0303020304'), 0);
        assert.equal(host.effects.length, 1, 'Advisory consumes the retained assertion once');
        await drain(outgoing, wire);
        const generation = app.snapshot().authorizationOwnerGeneration;
        assert.equal(app.takeNativeRestart(), false);
        assert.equal(await deliver(app, wire, 'command 7 5 52'), 0);
        assert.deepEqual(host.effects.slice(-2), [['prevent'], ['clear']]);
        let state = app.snapshot();
        assert.equal(state.passkeyMode, 0);
        assert.equal(state.hasAccountData, false);
        assert.equal(state.guestSelected, false);
        assert.equal(state.titleStage, stage.choices);
        assert.equal(state.authorizationOwnerRefreshPending, true);
        assert.equal(state.authorizationOwnerGeneration, generation);
        assert.equal(app.takeNativeRestart(), false);
        assert(app.frame(48));
        state = app.snapshot();
        assert.equal(state.authorizationOwnerRefreshPending, false);
        assert.equal(state.authorizationOwnerGeneration, generation + 1);
        assert.equal(state.nativeEpoch, 0);
        assert.equal(app.takeNativeRestart(), true);
        assert.equal(app.takeNativeRestart(), false);
      } finally {
        app.dispose();
        app.delete();
        await wire.close();
      }
    });
  }

  test(`${config} stale Passkey completion cannot authenticate a replacement owner`, async () => {
    const wire = wireFixture();
    let host;
    const { app, outgoing } = application(configurations[config],
      value => { host = passkeyHost(value); });
    try {
      app.beginNativeSession('', '');
      assert(app.socketOpened());
      await drain(outgoing, wire);
      assert.equal(await deliver(app, wire, 'command 7 1 6003010203'), 0);
      await drain(outgoing, wire);
      selectPasskey(app);
      assert.equal(host.get.length, 1);
      const generation = app.snapshot().authorizationOwnerGeneration;
      assert.equal(await deliver(app, wire, 'notice 8 1'), 0);
      assert.equal(app.snapshot().authorizationOwnerGeneration, generation + 1);
      assert.equal(app.snapshot().passkeyInFlight, true);
      app.passkeyGetResult(host.get[0].requestId, assertionFixture());
      assert.equal(app.snapshot().passkeyInFlight, false);
      assert.equal(app.snapshot().passkeyMode, 0);
      assert.equal(app.snapshot().titleStage, stage.choices);
      assert.deepEqual((await drain(outgoing, wire)).flatMap(row => row.requests ?? []), []);
      assert.deepEqual(host.effects, []);
    } finally {
      app.dispose();
      app.delete();
      await wire.close();
    }
  });

  test(`${config} nickname editor owns text through transitions, resize and latest-value submission`, async () => {
    const wire = wireFixture();
    let native;
    const runtime = configurations[config];
    const { app, outgoing } = application(runtime, value => { native = nicknameHost(value); });
    let now = 32;
    const frame = () => { now += 16; assert(app.frame(now)); };
    const settle = () => { for (let count = 0; count < 80; ++count) frame(); };
    try {
      selectGuest(app);
      app.beginNativeSession('', '');
      assert(app.socketOpened());
      await drain(outgoing, wire);
      assert.equal(await deliver(app, wire, 'notice 7 1'), 0);
      await drain(outgoing, wire);
      assert.equal(await deliver(app, wire, 'snapshot 7 1 1 4'), 0);
      assert.equal(await deliver(app, wire, 'profile 7 2 2 0 0'), 0);
      assert.equal(await deliver(app, wire, 'settings 7 3 1 1'), 0);
      await drain(outgoing, wire);
      assert.equal(app.snapshot().titleStage, stage.nickname);
      settle();
      assert(native.present && native.focused);
      assert.equal(native.creations, 1);
      assert.equal(app.snapshot().nicknameInputPresent, true);
      native.value = 'AbC_123';
      frame();
      assert.equal(app.snapshot().nicknameInputBytes, 7);
      assert.equal(app.snapshot().nicknameValid, true);

      app.browserViewport(960, 540);
      app.resize(960, 540, runtime.UiDevice.desktop);
      frame();
      assert.equal(native.placements.at(-1).framebufferWidth, 960);
      assert.equal(app.snapshot().pixelWidth, 960);
      assert.equal(native.value, 'AbC_123');
      native.value = 'abcdefghijk\u{1f600}';
      frame();
      assert.equal(native.value, 'abcdefghijk');
      assert.equal(native.writes.at(-1), 'abcdefghijk');
      assert.equal(app.snapshot().nicknameInputBytes, 11);

      assert.equal(await deliver(app, wire, 'profile 7 4 0 0 0'), 0);
      await drain(outgoing, wire);
      assert.equal(app.snapshot().titleStage, stage.ready);
      settle();
      assert.equal(native.present, false);
      assert.equal(app.snapshot().nicknameInputPresent, false);
      assert.equal(native.removals, 1);
      assert.equal(await deliver(app, wire, 'profile 7 5 2 0 0'), 0);
      await drain(outgoing, wire);
      settle();
      assert(native.present && native.focused);
      assert.equal(native.creations, 2);
      assert.equal(native.value, 'abcdefghijk');

      native.value = 'Earlier_Name';
      frame();
      const layout = native.placements.at(-1);
      const scale = layout.width / 345;
      const x = layout.x + 385 * scale;
      const y = layout.y + 15 * scale;
      app.pointer(x, y, true, true, false, false);
      frame();
      native.value = 'Latest_Name';
      app.pointer(x, y, false, false, true, false);
      frame();
      const submissions = (await drain(outgoing, wire))
        .flatMap(row => row.requests ?? []).filter(row => row.command === 2);
      assert.equal(submissions.length, 1);
      assert.equal(submissions[0].payload, Buffer.from('Latest_Name\0').toString('hex'));
      assert.equal(app.snapshot().nicknamePending, true);
    } finally {
      app.dispose();
      assert.equal(native.present, false);
      app.delete();
      await wire.close();
    }
  });

  test(`${config} actual homepage owner follows first-view, resume and epoch lifetime`, async () => {
    const wire = wireFixture();
    const { app, outgoing } = application(configurations[config]);
    try {
      selectGuest(app);
      assert.equal(app.snapshot().titleStage, stage.connecting);
      app.beginNativeSession('', '');
      assert.equal(app.snapshot().pendingRequests, 1);
      assert(app.socketOpened());
      assert.deepEqual((await drain(outgoing, wire)).map(row => row.opcode), [48]);
      assert.equal(await deliver(app, wire, 'notice 7 1'), 0);
      let sent = await drain(outgoing, wire);
      assert.deepEqual(sent.flatMap(row => row.requests ?? []),
        [{ sequence: 1, command: 27, payload: '' }]);

      assert.equal(await deliver(app, wire, 'snapshot 7 10 0 2'), 0);
      await drain(outgoing, wire);
      let state = app.snapshot();
      assert.equal(state.firstViewPresent, true);
      assert.equal(state.firstViewFlags, 2);
      assert.equal(state.snapshotComplete, true);
      assert.equal(state.titleStage, stage.loggingIn);
      assert.equal(await deliver(app, wire, 'profile 7 2 0 0 1'), 0);
      await drain(outgoing, wire);
      state = app.snapshot();
      assert.equal(state.profileReady, true);
      assert.equal(state.settingsInitialized, false);
      assert.equal(state.settingsEquipDrops, true);
      assert.equal(state.settingsScreenShake, true);
      assert.equal(state.titleStage, stage.loading);

      assert.equal(await deliver(app, wire, 'settings 7 3 0 0'), 0);
      await drain(outgoing, wire);
      assert.equal(app.snapshot().settingsInitialized, true);
      assert.equal(app.snapshot().settingsEquipDrops, false);
      assert.equal(app.snapshot().settingsScreenShake, false);
      assert.equal(await deliver(app, wire, 'snapshot 7 11 1 6'), 0);
      await drain(outgoing, wire);
      assert.equal(app.snapshot().titleStage, stage.ready);
      assert.equal(app.snapshot().pendingRequests, 0);
      const confirmed = app.snapshot();

      app.socketClosed();
      state = app.snapshot();
      for (const key of ['profileReady', 'hasAccountData', 'settingsInitialized',
        'settingsEquipDrops', 'settingsScreenShake', 'homeWorldViews',
        'firstViewHandle', 'firstViewFlags', 'titleStage']) {
        assert.equal(state[key], confirmed[key], `physical close ${key}`);
      }
      app.reconnectNativeSession();
      await wire.call('reset');
      assert(app.socketOpened());
      await drain(outgoing, wire);
      assert.equal(await deliver(app, wire, 'empty 7 12 1'), 0);
      sent = await drain(outgoing, wire);
      assert.deepEqual(sent.flatMap(row => row.requests ?? []), []);
      assert.equal(app.snapshot().titleStage, stage.ready);

      assert.equal(await deliver(app, wire, 'notice 8 1'), 0);
      sent = await drain(outgoing, wire);
      assert.deepEqual(sent.flatMap(row => row.requests ?? []),
        [{ sequence: 1, command: 27, payload: '' }]);
      state = app.snapshot();
      assert.equal(state.hasAccountData, true);
      assert.equal(state.profileReady, false);
      assert.equal(state.firstViewPresent, false);
      assert.equal(state.homeWorldEpoch, 8);
      assert.equal(state.settingsInitialized, true);
      assert.equal(state.settingsEquipDrops, false);
      assert.equal(state.titleStage, stage.connecting);

      assert.equal(await deliver(app, wire, 'snapshot 8 1 0 4'), 0);
      await drain(outgoing, wire);
      assert.equal(app.snapshot().titleStage, stage.loggingIn);
      assert.equal(await deliver(app, wire, 'profile 8 2 2 0 0'), 0);
      await drain(outgoing, wire);
      assert.equal(app.snapshot().displayedLevel, 1);
      assert.equal(app.snapshot().titleStage, stage.nickname);
      assert.equal(await deliver(app, wire, 'profile 8 3 0 0 0'), 0);
      await drain(outgoing, wire);
      assert.equal(app.snapshot().titleStage, stage.ready);
      assert.equal(await deliver(app, wire, 'update 8 4 1 0'), 0);
      await drain(outgoing, wire);
      assert.equal(app.snapshot().settingsEquipDrops, true);
      assert.equal(app.snapshot().settingsScreenShake, false);

      assert.equal(await deliver(app, wire, 'settings 8 5 0 1'), 0);
      sent = await drain(outgoing, wire);
      const conflicts = sent.flatMap(row => row.requests ?? []);
      assert.equal(conflicts.length, 1);
      assert.equal(conflicts[0].sequence, 2);
      assert.equal(conflicts[0].command, 90);
      assert.equal(app.snapshot().settingsEquipDrops, true);
      assert.equal(app.snapshot().settingsScreenShake, false);
      assert.equal(await deliver(app, wire, 'unknown 8 2 2 2'), 0);
      await drain(outgoing, wire);
      state = app.snapshot();
      assert.equal(state.snapshotComplete, false);
      assert.equal(state.snapshotField, 199);
      assert.equal(state.firstViewFlags, 2);
      assert.equal(state.titleStage, stage.loading);
      assert.equal(await deliver(app, wire, 'snapshot 8 3 2 4'), 0);
      await drain(outgoing, wire);
      assert.equal(app.snapshot().titleStage, stage.ready);

      app.beginNativeSession('', '');
      state = app.snapshot();
      assert.equal(state.nativeEpoch, 0);
      assert.equal(state.hasAccountData, true);
      assert.equal(state.profileReady, false);
      assert.equal(state.firstViewPresent, false);
      assert.equal(state.settingsInitialized, true);
      assert.equal(state.settingsEquipDrops, true);
      assert.equal(state.pendingRequests, 1);
    } finally {
      app.dispose();
      app.delete();
      await wire.close();
    }
  });

  test(`${config} actual profile replacement preserves original failure and skip effects`, async () => {
    for (const ready of [false, true]) {
      for (const skip of [false, true]) {
        for (const invalid of ['-', '0b00', '0c', '0c68', '0c68656c6c6f']) {
          const wire = wireFixture();
          const { app, outgoing } = application(configurations[config]);
          try {
            app.beginNativeSession('', '');
            assert(app.socketOpened());
            await drain(outgoing, wire);
            assert.equal(await deliver(app, wire, 'profile 7 1 0 0 0'), 0);
            await drain(outgoing, wire);
            let epoch = 7, sequence = skip ? 1 : 2;
            if (!ready) {
              assert.equal(await deliver(app, wire, 'notice 8 1'), 0);
              await drain(outgoing, wire);
              epoch = 8;
            }
            assert.equal(app.snapshot().profileReady, ready);
            assert.equal(app.snapshot().hasAccountData, true);
            assert.equal(await deliver(app, wire, `invalid ${epoch} ${sequence} ${invalid}`), 0);
            await drain(outgoing, wire);
            assert.equal(app.snapshot().profileReady, ready);
            assert.equal(app.snapshot().hasAccountData, skip);
          } finally {
            app.dispose();
            app.delete();
            await wire.close();
          }
        }
      }
    }
  });
}
