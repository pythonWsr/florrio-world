import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { mkdir, mkdtemp, rm, writeFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { launchBrowser, observedPage } from './browser.mjs';
import { readNativeUi } from './native-ui.mjs';
import { runtimeLayout } from './runtime-layout.mjs';
import { startWorldHost } from './serve.mjs';

const output = path.resolve(process.env.WORLD_PASSKEY_OUTPUT || 'reports/local/passkey');
await mkdir(output, { recursive: true });
const temporary = await mkdtemp(path.join(tmpdir(), 'world-passkey-'));
const database = path.join(temporary, 'guests.sqlite');
const stages = [];
let host, browser, observed;
const sql = (query, params = []) =>
  JSON.parse(
    execFileSync(
      'python3',
      [
        '-c',
        'import sqlite3,json,sys\n' +
          'with sqlite3.connect(sys.argv[1]) as db:\n' +
          ' rows=db.execute(sys.argv[2],json.loads(sys.argv[3])).fetchall()\n' +
          ' print(json.dumps(rows))',
        database,
        query,
        JSON.stringify(params),
      ],
      { encoding: 'utf8' },
    ),
  );
const until = async (read, predicate, description, timeout = 15000) => {
  const deadline = Date.now() + timeout;
  let value;
  do {
    value = await read();
    if (predicate(value)) return value;
    await new Promise((resolve) => setTimeout(resolve, 60));
  } while (Date.now() < deadline);
  throw new Error(`${description}: ${JSON.stringify(value)}`);
};
const flags = (o) =>
  o.page.evaluate(
    (layout) => ({
      hasPasskey: Module.HEAPU8[layout.globals.hasPasskey],
      level: Module.HEAP32[layout.globals.displayedLevel >>> 2],
      skipped: Module.HEAPU8[layout.globals.passkeySkipped],
      token: localStorage.cp6_player_id,
    }),
    runtimeLayout,
  );
const passkeyControls = (labels) => labels.filter((label) =>
  label === 'Play as guest' || label === 'Add a Passkey' ||
  label === 'Sign in with Passkey' || label === 'Add a Passkey to keep playing' ||
  /^Skip(?: \(\d+\))?$/.test(label));
try {
  host = await startWorldHost({
    nativeBinary: path.resolve('build/world/native/world_host_dev'),
    database,
  });
  browser = await launchBrowser();
  observed = await observedPage(browser, host.url);
  const { page } = observed;
  await until(() => readNativeUi(page), (labels) =>
    labels.some((label) => label.text === 'Ready'), 'native title');
  const titleLabels = await readNativeUi(page);
  assert.ok(!titleLabels.some((label) => label.text === 'Play as guest'),
    'the direct native title skips the guest chooser');
  const token = await page.evaluate(() => localStorage.cp6_player_id);
  assert.match(token, /^[0-9a-f]{64}$/);
  sql('UPDATE profiles SET experience=1000000000000,name=?,version=version+1 WHERE account=?', [
    'Passkey_Test',
    token,
  ]);
  await page.reload();
  await until(() => readNativeUi(page), (labels) =>
    labels.some((label) => label.text === 'Ready'), 'high-level guest title');
  const high = await flags(observed);
  assert.ok(high.level >= 50);
  assert.equal(high.token, token);
  assert.equal(high.hasPasskey, 0, 'guest remains without a Passkey');
  assert.equal(high.skipped, 1, 'the Passkey reminder is skipped');
  const shown = await page.evaluate(() => window.__worldProbe.labels);
  assert.deepEqual(passkeyControls(shown), [],
    'the current title never renders Passkey prompts or controls');
  stages.push({ name: 'high-level-guest-title', flags: high, labels: shown.filter((text) =>
    text === 'Passkey_Test' || text === 'Ready') });
  await page.screenshot({ path: path.join(output, 'high-level-guest-title.png') });
  await page.mouse.click(72, 26);
  const account = await until(() => readNativeUi(page), (labels) =>
    labels.some((label) => label.text === 'Account ID:'), 'native account menu opens');
  assert.ok(account.some((label) => label.text === 'Account ID:'), 'account menu shows the linked ID');
  assert.ok(!account.some((label) => label.text === 'Logout'), 'account menu hides the removed Logout button');
  assert.deepEqual(passkeyControls(account.map((label) => label.text)), [],
    'the new account menu hides the Passkey controls');
  assert.ok(!account.some((label) => label.text.startsWith('Support PIN:')),
    'the cleaned account menu hides support PIN hints');
  stages.push({ name: 'account-menu', labels: account.map((label) => label.text) });
  await page.screenshot({ path: path.join(output, 'account-menu.png') });
  assert.equal(sql('SELECT count(*) FROM passkeys WHERE account=?', [token])[0][0], 0,
    'opening the account menu does not fabricate a credential');
  assert.deepEqual(observed.errors, []);
  assert.deepEqual(observed.external, []);
  const report = {
    result: 'pass',
    buildHash: runtimeLayout.buildHash,
    originalCanvasOnly: true,
    stages,
    checks: [
      'direct native title skips the guest chooser',
      'high-level guest skips the Passkey reminder',
      'Passkey controls are hidden in the title and account menu',
      'opening the account menu does not create a credential',
      'no external requests',
      'no runtime errors',
    ],
  };
  await writeFile(path.join(output, 'report.json'), JSON.stringify(report, null, 2) + '\n');
  console.log(JSON.stringify({ result: 'pass', output, checks: report.checks }));
} catch (error) {
  await observed?.page.screenshot({ path: path.join(output, 'failure.png') }).catch(() => {});
  await writeFile(path.join(output, 'failure.json'), JSON.stringify({
    error: String(error),
    stages,
    labels: observed ? await readNativeUi(observed.page) : null,
    errors: observed?.errors,
    nativeLog: host?.nativeLog,
  }, null, 2) + '\n');
  throw error;
} finally {
  await observed?.context.close().catch(() => {});
  await browser?.close();
  await host?.close();
  await rm(temporary, { recursive: true, force: true });
}
