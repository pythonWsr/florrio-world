import assert from 'node:assert/strict';
import { DatabaseSync } from 'node:sqlite';
import { mkdir, mkdtemp, rm, writeFile } from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { launchBrowser, observedPage } from './browser.mjs';
import { startWorldHost } from './serve.mjs';
import { accountFixture } from '../../tests/account-fixture.mjs';
import { readNativeUi, toolbarButton } from './native-ui.mjs';

// Use an isolated account and empty world. Every shop pixel, click, request
// and account update below uses the unmodified client.
const temporary = await mkdtemp(path.join(os.tmpdir(), 'world-shop-browser-'));
const database = path.join(temporary, 'guests.sqlite');
const output = path.resolve(process.env.WORLD_SHOP_OUTPUT || 'reports/local/shop');
await mkdir(output, { recursive: true });
let host, browser, observed;
const db = action => {
  const connection = new DatabaseSync(database);
  try { connection.exec('PRAGMA busy_timeout=2500'); return action(connection); }
  finally { connection.close(); }
};

try {
  host = await startWorldHost({ nativeBinary: path.resolve('build/world/native/world_host_dev'), database });
  const { token } = await accountFixture(database, 'ShopBrowser', 'example-password');
  const rotation = Math.floor(Date.now() / 1000 / 72000);
  const offers = [[2, 4, 0], [5, 4, 1], [3, 5, 2], [6, 5, 3], [7, 5, 0],
    [8, 6, 0], [9, 6, 0], [10, 6, 0], [11, 7, 0], [12, 7, 0]];
  db(connection => {
    // The host caches world_settings until the admin API changes them (a raw SQL
    // UPDATE is invisible to it), so daily_login_stars goes through the API below.
    // The host may already have created the single shop row (ensure_shop) while
    // loading the account profile, so upsert instead of inserting a duplicate id.
    connection.prepare('INSERT INTO shop_rotation(id,rotation,refreshed_at) VALUES(1,?,?)'
      + ' ON CONFLICT(id) DO UPDATE SET rotation=excluded.rotation, refreshed_at=excluded.refreshed_at')
      .run(rotation, rotation * 72000);
    connection.exec('DELETE FROM shop_offers');
    const insert = connection.prepare('INSERT INTO shop_offers VALUES(?,?,?,?)');
    offers.forEach((offer, slot) => insert.run(slot, ...offer));
    connection.prepare('INSERT INTO inventory(account,type,rarity,count) VALUES(?,1,7,1)').run(token);
    connection.prepare('UPDATE guests SET is_admin=1 WHERE token=?').run(token);
  });
  const adminHeaders = { Authorization: 'Bearer ' + token, 'Content-Type': 'application/json' };
  const current = await (await fetch(host.url + 'world/admin/settings', {
    headers: adminHeaders })).json();
  const settings = await fetch(host.url + 'world/admin/settings', {
    method: 'PUT', headers: adminHeaders,
    body: JSON.stringify({ ...current, dailyLoginStars: 5000 }),
  });
  assert.equal(settings.status, 200,
    'daily login stars must be applied through the settings API: ' + await settings.text());
  db(connection => connection.prepare('UPDATE guests SET is_admin=0 WHERE token=?').run(token));
  browser = await launchBrowser();
  observed = await observedPage(browser, host.url, { storageState: {
    cookies: [], origins: [{ origin: new URL(host.url).origin,
      localStorage: [{ name: 'cp6_player_id', value: token }] }],
  } });
  const { page } = observed;
  const until = async (read, predicate, description) => {
    const deadline = Date.now() + 18000;
    let value;
    while (Date.now() < deadline) {
      value = await read();
      if (predicate(value)) return value;
      await page.waitForTimeout(75);
    }
    throw new Error(`Timed out: ${description}: ${JSON.stringify(value)}`);
  };
  const label = async text => {
    let last, stableSince = Date.now();
    return until(async () => (await readNativeUi(page)).find(row => row.text === text), row => {
      if (!row || !last || Math.hypot(row.x - last.x, row.y - last.y) > .25) stableSince = Date.now();
      last = row;
      return row && Date.now() - stableSince >= 150;
    }, text);
  };
  const clickAt = async (x, y) => {
    await page.mouse.move(x, y);
    await page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
    await page.mouse.click(x, y, { delay: 80 });
  };
  const click = async text => { const row = await label(text); await clickAt(row.x, row.y); };
  const profile = () => db(connection => connection.prepare(
    'SELECT stars,last_stars_day FROM profiles WHERE account=?').get(token));
  const native = () => page.evaluate(() => ({
    stars: Number(new DataView(Module.HEAPU8.buffer).getBigInt64(5650800, true)),
    locked: Module.HEAPU8[5661254],
  }));
  const enter = async () => {
    await click('Ready');
    const player = await until(async () => (await (await fetch(host.url + 'world/test/state')).json())
      .connections.find(row => row.session?.playing && row.session.life), Boolean, 'native Ready');
    // A kill can unlock Mob Gallery between hovering Shop and clicking it.
    // Stop incidental combat before looking up the current toolbar layout.
    const fixture = await fetch(host.url + `world/test/fixture?name=empty&group=${player.session.group}`,
      { method: 'POST' });
    assert.equal(fixture.status, 200);
    assert.equal((await fixture.json()).queued, true);
  };
  const openShop = async () => {
    const button = await toolbarButton(page, 'Shop');
    await clickAt(button.x, button.y);
    await label("Today's offers:");
  };
  await enter();
  await until(native, row => row.stars === 5000, 'login Stars in native profile');
  assert.equal(profile().stars, 5000);
  await openShop();
  await label('Lock');
  await until(() => readNativeUi(page), rows => rows.some(row => /Store will change in/.test(row.text)),
    'native rotation countdown');
  await page.screenshot({ path: path.join(output, 'offers.png') });
  await click('80');
  await label('Confirm');
  await page.screenshot({ path: path.join(output, 'confirm.png') });
  await click('80');
  await until(profile, row => row.stars === 4920, 'authoritative purchase debit');
  await until(native, row => row.stars === 4920, 'native Stars after purchase');
  assert.equal(db(connection => connection.prepare(
    'SELECT count FROM inventory WHERE account=? AND type=2 AND rarity=4').get(token).count), 1);
  await until(() => readNativeUi(page), rows => !rows.some(row => row.text === "Today's offers:"),
    'native purchase closes the shop');
  await openShop();
  await click('Lock');
  await until(native, row => row.locked === 1, 'native shop lock');
  assert.equal(db(connection => connection.prepare('SELECT count(*) AS n FROM locked_shop_offers WHERE account=?').get(token).n), 10);
  await page.screenshot({ path: path.join(output, 'locked.png') });
  await page.reload();
  await enter();
  await openShop();
  assert.equal(profile().stars, 4920, 'same-day reload cannot repeat gift');
  await until(native, row => row.stars === 4920 && row.locked === 1, 'restored locked shop and Stars');
  await click('Lock');
  await until(native, row => row.locked === 0, 'native unlock');
  const state = await (await fetch(host.url + 'world/test/state')).json();
  assert.ok(state.connections.filter(row => row.session?.identified)
    .every(row => row.session.unsupportedTypes === 0), 'shop requests supported');
  assert.deepEqual(observed.errors, []);
  assert.deepEqual(observed.external, []);
  await writeFile(path.join(output, 'report.json'), JSON.stringify({
    passed: true, native: await native(), loginGift: 5000, purchased: offers[0],
    sameDayGiftDeduplicated: true, lockPersisted: true, errors: observed.errors,
  }, null, 2) + '\n');
  console.log('Original Shop UI: offers, countdown, purchase, Stars, lock/unlock and reload passed');
} catch (error) {
  if (observed) {
    await observed.page.screenshot({ path: path.join(output, 'failure.png') }).catch(() => {});
    await writeFile(path.join(output, 'failure.json'), JSON.stringify({
      labels: await readNativeUi(observed.page), errors: observed.errors,
    }, null, 2) + '\n');
  }
  throw error;
} finally {
  await browser?.close();
  await host?.close();
  await rm(temporary, { recursive: true, force: true });
}
