import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { DatabaseSync } from 'node:sqlite';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';

import { launchBrowser } from '../browser.mjs';
import { startHomeServer } from './home-server.mjs';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../../..');
const nickname = 'Passkey_Home';
const snapshotFields = [
  'initialized', 'frames', 'titleStage', 'guestSelected', 'loginChoicesVisible',
  'passkeyPromptRendered', 'passkeyPromptLayoutProgress', 'passkeyPromptVisualProgress',
  'passkeyPromptSkipped', 'passkeyPromptSkipEnabled', 'passkeyPromptAction',
  'passkeyMode', 'passkeyInFlight', 'passkeyPendingGet', 'passkeyPendingCreate',
  'passkeyChallengeBytes', 'authorizationOwnerGeneration', 'authorizationOwnerRefreshPending',
  'readyRendered', 'readyLayoutProgress', 'readyVisualProgress', 'readyChecked',
  'socketPhase', 'nativeEpoch', 'nativeTick', 'requestAck', 'pendingRequests',
  'hasConnectionToken', 'hasAccountData', 'profileReady', 'initializeReceived',
  'settingsInitialized', 'snapshotReceived', 'snapshotComplete', 'snapshotStatus',
  'homeWorldEpoch', 'homeWorldTick', 'homeWorldViews', 'homeWorldEntities',
  'firstViewPresent', 'firstViewHandle', 'firstViewFlags', 'displayedLevel',
  'unsupportedCommand', 'disposed',
];
const sessionFields = [
  'group', 'identified', 'currentController', 'requestAck', 'acceptedRequests',
  'duplicateRequests', 'gapRequests', 'physicalConnections', 'playing',
  'life', 'tick', 'profileVersion', 'sentProfileVersion', 'receipts', 'unsupportedTypes',
];

function scalar(value) {
  return typeof value === 'boolean' ||
    (typeof value === 'number' && Number.isFinite(value));
}

export function publicHomeSnapshot(value) {
  if (!value) return null;
  const result = Object.fromEntries(snapshotFields
    .filter(key => scalar(value[key])).map(key => [key, value[key]]));
  const authorization = value.network?.authorization ?? {};
  result.network = {
    authorization: Object.fromEntries([
      'generation', 'phase', 'action', 'error', 'sessionStorage',
      'canStartSession', 'bearerVerified', 'profileReady',
    ].filter(key => scalar(authorization[key])).map(key => [key, authorization[key]])),
    ...Object.fromEntries(['persistenceFailed', 'discoveryFailed', 'receiveStatus']
      .filter(key => scalar(value.network?.[key]))
      .map(key => [key, value.network[key]])),
  };
  return result;
}

export function publicHomeSessions(connections) {
  return connections.filter(value => value.kind === 'game').map(value => ({
    id: value.id,
    session: Object.fromEntries(sessionFields.filter(key => scalar(value.session?.[key]))
      .map(key => [key, value.session[key]])),
  }));
}

export function summarizePasskeyStore(database) {
  const store = new DatabaseSync(database);
  try {
    store.exec('PRAGMA busy_timeout=5000');
    const profile = store.prepare('SELECT count(*) AS profiles, ' +
      'sum(name=?1) AS fixtureNames, max(CASE WHEN name=?1 THEN experience END) AS experience, ' +
      'max(CASE WHEN name=?1 THEN version END) AS version FROM profiles').get(nickname);
    const passkeys = store.prepare('SELECT count(*) AS count, ' +
      'coalesce(min(sign_count),0) AS minimumCounter, ' +
      'coalesce(max(sign_count),0) AS maximumCounter, ' +
      'coalesce(sum(algorithm=-7),0) AS es256 FROM passkeys').get();
    const inventory = store.prepare('SELECT count(*) AS rows, coalesce(sum(count),0) AS total ' +
      'FROM inventory WHERE account IN (SELECT account FROM profiles WHERE name=?)').get(nickname);
    return { profile: { ...profile }, passkeys: { ...passkeys },
      inventory: { ...inventory } };
  } finally {
    store.close();
  }
}

function preparePromptProfile(database) {
  const program = [
    'import json, sqlite3, sys',
    'from pathlib import Path',
    'from types import SimpleNamespace',
    'from tools.store import grant as tool',
    'database = Path(sys.argv[1])',
    'with sqlite3.connect(database) as db:',
    ' rows = db.execute("SELECT token FROM guests").fetchall()',
    ' if len(rows) != 1: raise RuntimeError("Expected the sole checker-owned guest")',
    ' account = rows[0][0]',
    'args = SimpleNamespace(db=database, account=account, count=1, rarity_min=0, rarity_max=0,',
    ' level=50, types=None, skip_petals=True, skip_level=False, backup=None,',
    ' no_version_bump=False, dry_run=False)',
    'report = tool.grant(args)',
    'with sqlite3.connect(database) as db:',
    ' db.execute("UPDATE profiles SET name=?,version=version+1", (sys.argv[2],))',
    ' version = db.execute("SELECT max(version) FROM profiles").fetchone()[0]',
    'print(json.dumps({"level": report["level"]["level"], "verified": report["level"]["verified"],',
    ' "profileVersion": version}))',
  ].join('\n');
  try {
    return JSON.parse(execFileSync('python3', ['-c', program, database, nickname],
      { cwd: root, encoding: 'utf8', stdio: ['ignore', 'pipe', 'pipe'] }));
  } catch {
    throw new Error('Checker-owned profile preparation failed');
  }
}

function observeCanvas() {
  globalThis.homePasskeyLabels = {};
  const nativeFillText = CanvasRenderingContext2D.prototype.fillText;
  CanvasRenderingContext2D.prototype.fillText = function(text, x, y, ...rest) {
    if (this.canvas.id === 'canvas') {
      const metrics = this.measureText(text);
      const point = this.getTransform().transformPoint({
        x: x + (this.textAlign === 'left' ? metrics.width / 2 : 0),
        y: y + (metrics.actualBoundingBoxDescent - metrics.actualBoundingBoxAscent) / 2,
      });
      globalThis.homePasskeyLabels[text] = {
        x: point.x / devicePixelRatio, y: point.y / devicePixelRatio,
        alpha: this.globalAlpha, time: performance.now(),
      };
    }
    return nativeFillText.call(this, text, x, y, ...rest);
  };
}

async function until(read, predicate, description, timeout = 20000) {
  const deadline = Date.now() + timeout;
  let value;
  do {
    value = await read();
    if (predicate(value)) return value;
    await new Promise(resolve => setTimeout(resolve, 50));
  } while (Date.now() < deadline);
  throw new Error(`${description}: ${JSON.stringify(value)}`);
}

export async function clickHomeLabel(page, text) {
  assert.notEqual(text, 'Ready', 'This checker must never enter gameplay');
  let previous;
  let stable = 0;
  const point = await until(() => page.evaluate(label => {
    const value = globalThis.homePasskeyLabels?.[label];
    if (!value || value.alpha < 0.99 || performance.now() - value.time > 250) return null;
    const canvas = document.getElementById('canvas');
    const bounds = canvas.getBoundingClientRect();
    return canvas.dataset.fakeLandscape === 'true'
      ? { x: bounds.left + bounds.width - value.y, y: bounds.top + value.x }
      : { x: bounds.left + value.x, y: bounds.top + value.y };
  }, text), value => {
    stable = value && previous &&
      Math.hypot(value.x - previous.x, value.y - previous.y) < 0.5 ? stable + 1 : 0;
    previous = value;
    return stable >= 4;
  }, `Stable native ${text} label`);
  await page.mouse.move(point.x, point.y);
  await page.mouse.click(point.x, point.y, { delay: 80 });
}

async function readPixels(page) {
  const value = await page.evaluate(() => {
    const canvas = document.getElementById('canvas');
    const pixels = canvas.getContext('2d')
      .getImageData(0, 0, canvas.width, canvas.height).data;
    let opaque = 0, nonwhite = 0;
    for (let index = 0; index < pixels.length; index += 4) {
      if (pixels[index + 3] === 255) ++opaque;
      if (pixels[index] !== 255 || pixels[index + 1] !== 255 ||
          pixels[index + 2] !== 255) ++nonwhite;
    }
    return { opaque, nonwhite, total: canvas.width * canvas.height };
  });
  assert.equal(value.opaque, value.total);
  assert(value.nonwhite > value.total / 2);
  return value;
}

export async function checkHomePasskeys({
  candidate, nativeBinary, output, browserPath,
} = {}) {
  assert(candidate, 'A candidate directory is required');
  assert(output, 'An output directory is required');
  candidate = path.resolve(root, candidate);
  output = path.resolve(root, output);
  await fs.mkdir(output, { recursive: true });
  const manifest = JSON.parse(await fs.readFile(path.join(candidate, 'manifest.json'), 'utf8'));
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-home-passkeys-'));
  const database = path.join(temporary, 'guests.sqlite');
  const report = {
    schema: 'florr.client-home-passkey-browser-check/1',
    result: 'incomplete', homepageComplete: false, readyClicked: false,
    wasmSha256: manifest.wasm.sha256, jsSha256: manifest.js.sha256,
    browser: { virtualAuthenticator: true, credentialMaterialExported: false,
      credentialAdded: 0, credentialAsserted: 0 },
    errors: { page: 0, console: 0 }, externalRequests: 0, responses: [],
    stages: [], checks: [],
    limitations: [
      'This is functional WebAuthn interoperability, not a security audit.',
      'The fixture raises only the sole temporary account to level 50 and sets its nickname.',
      'A same-tab virtual authenticator retains its resident credential internally across reloads.',
      'Ready and all gameplay remain outside this checker.',
      'Complete homepage rendering and all account-menu operations remain unaccepted.',
    ],
  };
  let browser, context, page, cdp, authenticatorId, host;
  let stage = 'startup';
  const readClient = async () => {
    const value = await page.evaluate(() => globalThis.homeClient?.snapshot() ?? null);
    return publicHomeSnapshot(value);
  };
  const readSessions = async () => {
    const response = await fetch(new URL('/world/test/state', host.url));
    assert.equal(response.status, 200);
    return publicHomeSessions((await response.json()).connections);
  };
  const capture = async name => {
    stage = name;
    const state = await readClient();
    const sessions = await readSessions();
    assert(sessions.every(value => value.session.playing === false));
    assert(sessions.every(value => value.session.unsupportedTypes === 0));
    assert.equal(state.readyChecked, false);
    const pixels = await readPixels(page);
    await page.screenshot({ path: path.join(output, `${name}.png`) });
    report.stages.push({ name, state, sessions, pixels,
      store: summarizePasskeyStore(database) });
    return state;
  };
  const waitReady = () => until(readClient, value => value?.profileReady &&
    value.hasAccountData && value.titleStage === 7 && value.readyRendered &&
    value.readyLayoutProgress > 0.9999 && value.readyVisualProgress > 0.9999,
  'Native account Ready row without gameplay');
  const waitAnonymous = () => until(readClient, value => value?.hasConnectionToken &&
    value.snapshotComplete && value.titleStage === 0 && value.passkeyChallengeBytes === 32,
  'Anonymous native homepage with challenge');
  try {
    host = await startHomeServer({ candidate, database,
      ...(nativeBinary ? { nativeBinary: path.resolve(root, nativeBinary) } : {}) });
    browser = await launchBrowser(browserPath);
    context = await browser.newContext({ viewport: { width: 1280, height: 720 },
      locale: 'en-US', serviceWorkers: 'block' });
    await context.addInitScript(observeCanvas);
    await context.route('**/*', async route => {
      if (new URL(route.request().url()).origin === new URL(host.url).origin)
        await route.continue();
      else {
        ++report.externalRequests;
        await route.abort('blockedbyclient');
      }
    });
    page = await context.newPage();
    page.on('pageerror', () => { ++report.errors.page; });
    page.on('console', message => {
      if (message.type() === 'error') ++report.errors.console;
    });
    page.on('response', response => {
      const url = new URL(response.url());
      if (url.pathname.startsWith('/world/accounts/') ||
          url.pathname.startsWith('/world/discovery/'))
        report.responses.push({ path: url.pathname, status: response.status() });
    });
    cdp = await context.newCDPSession(page);
    await cdp.send('WebAuthn.enable');
    ({ authenticatorId } = await cdp.send('WebAuthn.addVirtualAuthenticator', {
      options: { protocol: 'ctap2', ctap2Version: 'ctap2_1', transport: 'internal',
        hasResidentKey: true, hasUserVerification: true, isUserVerified: true,
        automaticPresenceSimulation: true },
    }));
    cdp.on('WebAuthn.credentialAdded', () => { ++report.browser.credentialAdded; });
    cdp.on('WebAuthn.credentialAsserted', () => { ++report.browser.credentialAsserted; });
    await page.goto(host.url, { waitUntil: 'domcontentloaded' });
    await waitAnonymous();
    await capture('anonymous');
    await clickHomeLabel(page, 'Play as guest');
    await waitReady();
    await capture('guest');

    stage = 'prepare-prompt';
    report.fixture = preparePromptProfile(database);
    assert.equal(report.fixture.level, 50);
    assert.equal(report.fixture.verified, true);
    await page.reload({ waitUntil: 'domcontentloaded' });
    await until(readClient, value => value?.network.authorization.bearerVerified &&
      value.hasConnectionToken && value.snapshotComplete, 'Verified stored guest bearer');
    await clickHomeLabel(page, 'Play as guest');
    await until(readClient, value => value?.profileReady && value.displayedLevel === 50 &&
      value.titleStage === 6 && value.passkeyPromptRendered &&
      value.passkeyPromptLayoutProgress > 0.9999 &&
      value.passkeyPromptVisualProgress > 0.9999, 'Natural high-level Passkey prompt');
    await capture('passkey-prompt');
    const beforeCreate = summarizePasskeyStore(database);
    assert.equal(beforeCreate.passkeys.count, 0);
    await clickHomeLabel(page, 'Add a Passkey');
    await until(() => summarizePasskeyStore(database), value => value.passkeys.count === 1,
      'Native server committed browser-created Passkey');
    await waitReady();
    const registered = await capture('registered');
    assert.equal(report.browser.credentialAdded, 1);
    assert.equal(registered.passkeyMode, 0);
    assert.equal(registered.passkeyPendingCreate, 0);
    assert.equal(registered.passkeyInFlight, false);
    const afterCreate = summarizePasskeyStore(database);
    assert.equal(afterCreate.profile.profiles, 1);
    assert.equal(afterCreate.profile.fixtureNames, 1);
    assert.equal(afterCreate.profile.experience, beforeCreate.profile.experience);
    assert.deepEqual(afterCreate.inventory, beforeCreate.inventory);
    assert.equal(afterCreate.passkeys.es256, 1);
    report.checks.push('natural-prompt-and-browser-registration');

    stage = 'clear-bearer';
    await page.evaluate(() => localStorage.removeItem('cp6_player_id'));
    await page.reload({ waitUntil: 'domcontentloaded' });
    const fresh = await waitAnonymous();
    assert.equal(fresh.network.authorization.bearerVerified, false);
    await capture('fresh-sign-in');
    await clickHomeLabel(page, 'Sign in with Passkey');
    await waitReady();
    const signedIn = await capture('signed-in');
    assert.equal(signedIn.displayedLevel, 50);
    assert.equal(signedIn.passkeyMode, 1);
    assert.equal(signedIn.passkeyPendingGet, 0);
    assert.equal(signedIn.passkeyInFlight, false);
    assert.equal(report.browser.credentialAsserted, 1);
    const afterLogin = summarizePasskeyStore(database);
    assert.equal(afterLogin.profile.fixtureNames, 1);
    assert.equal(afterLogin.profile.experience, afterCreate.profile.experience);
    assert.deepEqual(afterLogin.inventory, afterCreate.inventory);
    assert(afterLogin.passkeys.maximumCounter > afterCreate.passkeys.maximumCounter);
    assert.equal(afterLogin.passkeys.count, 1);
    report.checks.push('resident-passkey-sign-in-without-bearer-export');

    stage = 'physical-resume';
    const priorSessions = await readSessions();
    const prior = priorSessions.find(value => value.session.identified &&
      value.session.currentController);
    assert(prior);
    assert.equal(await page.evaluate(() => homeClient.reconnect()), true);
    await until(readClient, value => value?.snapshotComplete && value.profileReady &&
      value.nativeTick > signedIn.nativeTick && value.socketPhase === 2,
    'Physical socket resumed native homepage');
    const resumed = await capture('resumed');
    assert.equal(resumed.authorizationOwnerGeneration, signedIn.authorizationOwnerGeneration);
    assert.equal(resumed.nativeEpoch, signedIn.nativeEpoch);
    assert.equal(resumed.requestAck, signedIn.requestAck);
    assert.equal(resumed.firstViewHandle, signedIn.firstViewHandle);
    const resumedSessions = await readSessions();
    const resumedOwner = resumedSessions.find(value => value.id !== prior.id &&
      value.session.group === prior.session.group && value.session.currentController);
    assert(resumedOwner);
    assert.equal(resumedOwner.session.acceptedRequests, prior.session.acceptedRequests);
    assert.equal(summarizePasskeyStore(database).passkeys.count, 1);
    assert.equal(report.browser.credentialAdded, 1);
    assert.equal(report.browser.credentialAsserted, 1);
    report.checks.push('physical-resume-preserves-owner-and-request-stream');

    stage = 'stored-authorization';
    await page.reload({ waitUntil: 'domcontentloaded' });
    await until(readClient, value => value?.network.authorization.bearerVerified &&
      value.snapshotComplete, 'Passkey identity persisted for real HTTP verification');
    await clickHomeLabel(page, 'Play as guest');
    await waitReady();
    const stored = await capture('stored-authorization');
    assert.equal(stored.displayedLevel, 50);
    assert.equal(report.browser.credentialAdded, 1);
    assert.equal(report.browser.credentialAsserted, 1);
    report.checks.push('returned-account-http-verification-and-native-profile');

    stage = 'revoke-temporary-credential';
    const store = new DatabaseSync(database);
    try {
      store.exec('PRAGMA busy_timeout=5000');
      assert.equal(store.prepare('DELETE FROM passkeys').run().changes, 1);
    } finally {
      store.close();
    }
    await page.evaluate(() => localStorage.removeItem('cp6_player_id'));
    await page.reload({ waitUntil: 'domcontentloaded' });
    const beforeRejection = await waitAnonymous();
    await clickHomeLabel(page, 'Sign in with Passkey');
    await until(readClient, value => value?.passkeyMode === 0 &&
      !value.passkeyInFlight && value.authorizationOwnerGeneration >
        beforeRejection.authorizationOwnerGeneration && value.snapshotComplete &&
      value.profileReady && value.titleStage === 0,
    'Real server failure reset and deferred logical-owner refresh');
    const rejected = await capture('server-rejected');
    // The replacement anonymous session receives its own ordinary server profile.
    assert.equal(rejected.hasAccountData, beforeRejection.hasAccountData);
    assert.equal(rejected.displayedLevel, beforeRejection.displayedLevel);
    assert.equal(rejected.network.authorization.bearerVerified, false);
    assert.equal(rejected.passkeyPendingGet, 0);
    assert.equal(rejected.guestSelected, false);
    assert.equal(report.browser.credentialAsserted, 2);
    await clickHomeLabel(page, 'Play as guest');
    await waitReady();
    const recovered = await capture('guest-after-rejection');
    assert.equal(recovered.displayedLevel, 1);
    assert.equal(recovered.passkeyMode, 0);
    report.checks.push('real-server-rejection-reset-and-guest-recovery');

    assert.equal(report.externalRequests, 0);
    assert.deepEqual(report.errors, { page: 0, console: 0 });
    report.result = 'pass';
  } catch (error) {
    report.result = 'fail';
    report.failure = { stage, name: error?.name ?? 'Error',
      message: String(error?.message ?? 'Unknown failure')
        .replace(/[a-f0-9]{32,}/gi, '[redacted]')
        .replace(/[A-Za-z0-9+/_-]{40,}={0,2}/g, '[redacted]') };
    report.lastClient = await readClient().catch(() => null);
    if (page) await page.screenshot({ path: path.join(output, 'failure.png') }).catch(() => {});
  } finally {
    if (cdp && authenticatorId)
      await cdp.send('WebAuthn.removeVirtualAuthenticator', { authenticatorId }).catch(() => {});
    await context?.close().catch(() => {});
    await browser?.close().catch(() => {});
    await host?.close().catch(() => {});
    await fs.rm(temporary, { recursive: true, force: true });
    await fs.writeFile(path.join(output, 'report.json'), `${JSON.stringify(report, null, 2)}\n`);
  }
  return report;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const { values } = parseArgs({ options: {
    candidate: { type: 'string' }, native: { type: 'string' },
    out: { type: 'string', default: 'reports/client/home-passkey' },
    browser: { type: 'string' },
  } });
  const report = await checkHomePasskeys({ candidate: values.candidate,
    nativeBinary: values.native, output: values.out, browserPath: values.browser });
  console.log(JSON.stringify({ result: report.result, checks: report.checks,
    failure: report.failure, output: path.resolve(root, values.out) }));
  if (report.result !== 'pass') process.exitCode = 1;
}
