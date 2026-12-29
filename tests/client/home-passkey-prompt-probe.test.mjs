import assert from 'node:assert/strict';
import { test } from 'node:test';

import {
  openHomePasskeyPromptOriginal,
  probeHomePasskeyPrompt,
} from '../../tools/client/recovery/home-passkey-prompt-probe.mjs';

const original = await probeHomePasskeyPrompt();
const observed = name => {
  const result = original.observations.find(item => item.name === name);
  assert(result, name);
  return result;
};
const text = item => item.drawCommands.filter(command => command.kind === 'fill_text');
const rectangles = item => item.drawCommands.filter(command => command.kind === 'rounded_rect');

test('original Passkey-required prompt retains its text tree, geometry and existing icon', () => {
  assert.equal(original.result, 'observed-not-accepted');
  assert.equal(original.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(original.transformation.originalBodyCount, 7572);
  assert.equal(original.transformation.slice.instructionsSha256,
    'bd925ac8c29d8263af8fd2e2354aa1382bbac35d697a2decdd4b2238a8cf7ffe');
  const { construction } = original;
  assert.equal(construction.title.text, 'Add a Passkey to keep playing');
  assert.equal(construction.title.fontSize, 20);
  assert.equal(construction.primaryLabel.text, 'Add a Passkey');
  assert.equal(construction.primaryLabel.fontSize, 18);
  assert.deepEqual(construction.primaryColor, [255, 231, 99]);
  assert.deepEqual(construction.primarySize, [248, 35]);
  assert.deepEqual(construction.skipSize, [79, 27]);
  assert.equal(construction.skipLabel.fontSize, 14);
  assert.equal(construction.alignment, 1);
  assert.deepEqual(construction.info.map(line => line.minimumHeight), [0, 12]);
  assert.deepEqual(construction.warning.map(line => line.minimumHeight), [0, 12]);
  assert(construction.info.every(line => line.horizontal === 1 && line.vertical === 2));
  assert(construction.warning.every(line => line.horizontal === 1 && line.vertical === 2));
  assert(construction.info.flatMap(line => line.runs).every(run =>
    run.fontSize === 14 && run.fill.join() === '255,255,255'));
  assert(construction.warning.flatMap(line => line.runs).every(run =>
    run.fontSize === 14 && run.fill.join() === '255,51,51'));
  const first = observed('first-visible');
  assert.deepEqual(first.measured, [378, Math.fround(221.4), 378, Math.fround(221.4),
    378, Math.fround(221.4)]);
  assert.deepEqual(text(first).map(command => command.text), [
    'Add a Passkey to keep playing', 'Add a Passkey',
    'A Passkey protects you from losing your account:',
    'it lets you sign back in from any of your devices.',
    'NEVER delete your Passkey from your browser.',
    'You will no longer be able to sign in to your account.', 'Skip (10)',
  ]);
  assert.equal(first.commands.filter(command => command.opcode === 36).length, 1);
  assert.deepEqual(first.commands.find(command => command.opcode === 0).operands,
    [1, 24, 24, 3]);
  assert.deepEqual(rectangles(first).map(command => command.color),
    [[207, 187, 80], [255, 231, 99], [96, 96, 96], [119, 119, 119]]);
});

test('original countdown preserves exact threshold, unsigned level and reset or clip behavior', () => {
  assert.equal(observed('first-visible').skipLabel.text, 'Skip (10)');
  assert.deepEqual(observed('first-visible').timer, { started: true, start: 1000 });
  assert.equal(observed('countdown-1999.999').skipLabel.text, 'Skip (10)');
  assert.equal(observed('countdown-2000').skipLabel.text, 'Skip (9)');
  assert.equal(observed('countdown-10999.999').skipLabel.text, 'Skip (1)');
  assert.equal(observed('countdown-11000').skipLabel.text, 'Skip');
  for (const item of original.observations.filter(row => row.name.startsWith('reset-'))) {
    assert.equal(item.skipLabel.text, 'Skip (10)', item.name);
    assert.equal(item.timer.started, false, item.name);
  }
  assert.deepEqual(observed('restart-after-reset').timer, { started: true, start: 20000 });
  assert.equal(observed('unsigned-level').skipLabel.text, 'Skip (9)');
  assert.equal(observed('negative-elapsed').skipLabel.text, 'Skip (11)');
  const clipped = observed('outside-clip-does-not-start');
  assert.equal(clipped.timer.started, false);
  assert.equal(clipped.commands.length, 0);
  assert.equal(observed('outside-clip-does-not-reset').timer.started, true);
  const skipClipped = observed('skip-clipped-only-does-not-start');
  assert.equal(skipClipped.timer.started, false);
  assert(skipClipped.commands.length > 0);
  assert(!text(skipClipped).some(command => command.text.startsWith('Skip')));
  assert.deepEqual(observed('visible-again-starts').timer, { started: true, start: 40000 });
  assert.deepEqual(rectangles(observed('countdown-11000')).slice(2).map(row => row.color),
    [[73, 129, 177], [90, 159, 219]]);
});

test('original prompt preserves linked or pending presentation and current-generation Skip activation', () => {
  assert.deepEqual(rectangles(observed('mode-two-disabled-primary')).slice(0, 2)
    .map(row => row.color), [[96, 96, 96], [119, 119, 119]]);
  assert.equal(text(observed('mode-two-disabled-primary'))[1].text, 'Add a Passkey');
  assert.equal(text(observed('linked-primary'))[1].text, 'Linked');
  assert.deepEqual(rectangles(observed('operation-in-flight')).slice(0, 2)
    .map(row => row.color), [[207, 187, 80], [255, 231, 99]]);
  assert.equal(observed('early-skip-not-activated').skipped, false);
  assert.equal(observed('stale-skip-not-activated').skipped, false);
  assert.equal(observed('skip-release').skipped, true);
  assert.equal(observed('skip-touch').skipped, true);
  assert(original.observations.every(row => row.imports.every(call =>
    call.name === 'a.Ka' || (call.name === 'a.c' && call.args[0] === 4614462))));
});

test('original countdown preserves unordered and nonfinite clock behavior', async () => {
  const runtime = await openHomePasskeyPromptOriginal();
  const draw = now => runtime.draw({ timerStarted: true, timerStart: 1000, now });
  assert.equal(draw(NaN).skipLabel.text, 'Skip (-2147483648)');
  assert.equal(draw(-Infinity).skipLabel.text, 'Skip (-2147483648)');
  assert.equal(draw(Infinity).skipLabel.text, 'Skip');
  assert.equal(runtime.draw({ timerStarted: true, timerStart: NaN, now: 1000 })
    .skipLabel.text, 'Skip (-2147483648)');
});
