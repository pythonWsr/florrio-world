import assert from 'node:assert/strict';
import test from 'node:test';
import {
  openTouchRoutingOriginal,
  probeTouchRoutingEvidence,
} from '../../tools/client/recovery/touch-routing-evidence.mjs';

const report = await probeTouchRoutingEvidence();
const frames = name => {
  const item = report.cases.find(candidate => candidate.name === name);
  assert(item, name);
  return item.frames;
};
const target = (frame, id) => {
  const item = frame.targets.find(candidate => candidate.id === id);
  assert(item, id);
  return item;
};

test('touch observer preserves every original function body and data section', () => {
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert.equal(report.transformation.dataUnchanged, true);
  assert.deepEqual(report.transformation.regions.map(({ begin, end }) => [begin, end]),
    [[0x19d8e5, 0x19d8ef], [0x19ee1d, 0x19fcea], [0x19fef0, 0x1a05c4]]);
  assert.equal(report.cases.length, 42);
  for (const item of report.cases) {
    assert(item.hostCalls.every(call => call.module === 'a' && call.name === 'Ka'));
    for (const frame of item.frames) {
      assert.equal(frame.queuedEvents, 0, item.name);
      for (const button of frame.targets.filter(candidate =>
        candidate.registered && !candidate.destroyed)) {
        assert.equal(button.generation, frame.generation, item.name);
        if (Object.keys(frame.mouseInput).length || item.name.startsWith('focus-'))
          continue;
        assert.deepEqual(button.mouse, {
          primaryDown: false, primaryPressed: false, keyboardDown: false,
          keyboardPressed: false, released: false, secondaryPressed: false,
          hovered: false, retainedCapture: false,
        });
      }
    }
  }
});

test('independent signed-i64 contacts retain owners and release separately', () => {
  const observed = frames('independent-multiple-touches');
  assert.deepEqual(observed.map(frame => frame.generation), [1, 2, 3, 4]);
  assert.deepEqual(observed[0].started,
    ['-9223372036854775808', '9223372036854775807']);
  assert.deepEqual(observed[0].contacts.map(contact => ({
    id: contact.id, clickOwner: contact.clickOwner, gestureOwner: contact.gestureOwner,
    current: contact.current, previous: contact.previous, newlyStarted: contact.newlyStarted,
  })), [
    { id: '-9223372036854775808', clickOwner: 'left', gestureOwner: null,
      current: [200, 100], previous: [200, 100], newlyStarted: true },
    { id: '9223372036854775807', clickOwner: 'right', gestureOwner: null,
      current: [700, 100], previous: [700, 100], newlyStarted: true },
  ]);
  assert.deepEqual(target(observed[1], 'left').active, ['-9223372036854775808']);
  assert.deepEqual(target(observed[1], 'right').released, ['9223372036854775807']);
  assert.equal(observed[1].contacts[0].newlyStarted, false);
  assert.deepEqual(target(observed[2], 'left').released, ['-9223372036854775808']);
  assert.deepEqual(target(observed[2], 'right').released, []);
  assert.deepEqual(observed[2].contacts, []);
  assert.deepEqual(observed[3].targets.flatMap(item => item.released), []);
});

test('cross-target and outside ends never activate another target', () => {
  for (const name of ['cross-target-end', 'outside-end']) {
    const observed = frames(name);
    assert.equal(observed[0].contacts[0].clickOwner, 'left');
    assert.deepEqual(observed[1].contacts, []);
    assert.deepEqual(observed[1].targets.flatMap(item => item.active), []);
    assert.deepEqual(observed[1].targets.flatMap(item => item.released), []);
  }
});

test('moves preserve ownership and a return before end completes the original target', () => {
  const observed = frames('move-out-and-back');
  assert.deepEqual(observed.slice(0, 3).map(frame => frame.contacts[0].clickOwner),
    ['left', 'left', 'left']);
  assert.deepEqual(observed[1].contacts[0].current, [900, 450]);
  assert.deepEqual(observed[1].contacts[0].previous, [200, 100]);
  assert.deepEqual(observed[2].contacts[0].current, [200, 100]);
  assert.deepEqual(observed[2].contacts[0].previous, [900, 450]);
  assert.deepEqual(target(observed[3], 'left').released, ['44']);
});

test('same-frame ordered tap releases immediately and clears in the next frame', () => {
  const observed = frames('same-frame-fast-tap');
  assert.deepEqual(observed[0].started, ['45']);
  assert.deepEqual(observed[0].contacts, []);
  assert.deepEqual(target(observed[0], 'left').active, []);
  assert.deepEqual(target(observed[0], 'left').released, ['45']);
  assert.deepEqual(observed[1].started, []);
  assert.deepEqual(target(observed[1], 'left').released, []);
});

test('multi-frame contacts reset per-frame flags and apply current frame dimensions', () => {
  const observed = frames('multi-frame-held-contact');
  assert.equal(observed[0].contacts[0].newlyStarted, true);
  assert.equal(observed[1].contacts[0].newlyStarted, false);
  assert.deepEqual(observed[1].started, []);
  assert.deepEqual(observed[2].dimensions, [2000, 1000]);
  assert.deepEqual(observed[2].contacts[0].current, [200, 100]);
  assert.deepEqual(target(observed[3], 'left').released, ['46']);
});

test('cancel encoded as 1793 follows the exact original end path', () => {
  const observed = frames('cancel-injected-as-original-end');
  assert.equal(observed[1].events[0].originalType, 1793);
  assert.deepEqual(target(observed[1], 'left').released, ['47']);
  assert.deepEqual(observed[1].contacts, []);
});

test('missing starts and starts outside every target do not create owners', () => {
  const observed = frames('missing-start');
  assert.deepEqual(observed.map(frame => frame.contacts), [[], [], []]);
  assert.deepEqual(observed[1].started, ['49']);
  for (const frame of observed)
    assert.deepEqual(frame.targets.flatMap(item => [...item.active, ...item.released]), []);
});

test('original target destruction clears contact ownership before end', () => {
  const observed = frames('target-destruction');
  assert.equal(observed[0].contacts[0].clickOwner, 'left');
  assert.equal(target(observed[1], 'left').destroyed, true);
  assert.equal(target(observed[1], 'left').registered, false);
  assert.deepEqual(target(observed[1], 'left').active, []);
  assert.equal(observed[1].contacts[0].clickOwner, null);
  assert.equal(observed[1].contacts[0].gestureOwner, null);
  assert.deepEqual(observed[2].contacts, []);
  assert.deepEqual(target(observed[2], 'right').released, []);
});

test('registration order chooses the last button while a back gesture target captures separately', () => {
  const overlap = frames('overlapping-buttons-last-registered-wins');
  assert.equal(overlap[0].contacts[0].clickOwner, 'front');
  assert.deepEqual(target(overlap[1], 'back').released, []);
  assert.deepEqual(target(overlap[1], 'front').released, ['51']);
  const gesture = frames('click-front-gesture-back');
  assert.deepEqual(gesture[0].contacts.map(contact =>
    [contact.clickOwner, contact.gestureOwner]), [['front', 'back'], ['front', 'back']]);
  assert.deepEqual(target(gesture[0], 'back').active, []);
  assert.deepEqual(target(gesture[0], 'back').gesture, ['52', '53']);
  assert.deepEqual(target(gesture[0], 'front').active, ['52', '53']);
  assert.deepEqual(target(gesture[1], 'back').gesture, ['52']);
  assert.deepEqual(target(gesture[1], 'front').released, ['53']);
  assert.deepEqual(target(gesture[2], 'back').gesture, []);
  assert.deepEqual(target(gesture[2], 'front').released, ['52']);
});

test('original vectors grow beyond five target IDs and thirty-two contacts', () => {
  const observed = frames('contact-and-target-vector-growth');
  const burst = Array.from({ length: 40 }, (_, index) => String(100 + index));
  assert.deepEqual(target(observed[0], 'left').active, burst);
  assert.deepEqual(observed[0].contacts.map(contact => contact.id), burst);
  const odd = burst.filter((_, index) => index % 2);
  const even = burst.filter((_, index) => !(index % 2));
  assert.deepEqual(target(observed[1], 'left').active, even);
  assert.deepEqual(target(observed[1], 'left').released, odd);
  assert.deepEqual(observed[1].contacts.map(contact => contact.id), even);
  assert.deepEqual(target(observed[2], 'left').released, even);
  assert.deepEqual(observed[2].contacts, []);
  assert.deepEqual(target(observed[3], 'left').released, []);
  const calls = report.cases.find(item =>
    item.name === 'contact-and-target-vector-growth').hostCalls;
  assert(calls.length > 0, 'Original large-copy runtime bridge was executed');
});

test('observation API rejects lossy identifiers and unsupported event types', async () => {
  const original = await openTouchRoutingOriginal();
  original.createTarget({ id: 'button', rect: [0, 0, 100, 100] });
  assert.throws(() => original.frame({ events: [
    { type: 'begin', id: 9007199254740992, x: 0, y: 0 },
  ] }));
  assert.throws(() => original.frame({ events: [
    { type: 'begin', id: '9223372036854775808', x: 0, y: 0 },
  ] }));
  assert.throws(() => original.frame({ events: [
    { type: 1795, id: '1', x: 0, y: 0 },
  ] }));
  assert.deepEqual(original.hostCalls, []);
});

test('end tests the current target geometry and not the initial rectangle', () => {
  const observed = frames('current-target-geometry');
  assert.deepEqual(target(observed[1], 'left').released, []);
  assert.deepEqual(target(observed[3], 'left').released, ['202']);
});

test('an unregistered owner retains contact and completed IDs with a stale generation', () => {
  const observed = frames('unregistered-owner-remains-stale');
  assert.deepEqual(target(observed[1], 'left').active, ['203']);
  assert.notEqual(target(observed[1], 'left').generation, observed[1].generation);
  assert.deepEqual(target(observed[2], 'left').released, ['203']);
  assert.deepEqual(target(observed[3], 'left').released, ['203']);
  assert.deepEqual(target(observed[4], 'left').released, []);
  assert.equal(target(observed[4], 'left').generation, observed[4].generation);
});

test('registration reordering changes new owners but not a held contact owner', () => {
  const observed = frames('registration-order-changes-with-held-owner');
  assert.deepEqual(target(observed[1], 'front').released, ['204']);
  assert.deepEqual(target(observed[1], 'back').active, ['205']);
  assert.deepEqual(target(observed[2], 'back').released, ['205']);
});

test('original blur preserves active contacts and the pending touch queue', () => {
  const observed = frames('blur-preserves-active-and-pending-touches');
  assert.equal(observed[1].blur, true);
  assert.deepEqual(observed[1].contacts.map(contact => contact.id), ['300', '301']);
  assert.deepEqual(target(observed[1], 'left').active, ['300']);
  assert.deepEqual(target(observed[1], 'right').active, ['301']);
  assert.deepEqual(target(observed[2], 'left').released, ['300']);
  assert.deepEqual(target(observed[3], 'right').released, ['301']);
});

test('gesture targets also acquire button contacts and mouse input', () => {
  const observed = frames('gesture-only-also-owns-clicks');
  assert.deepEqual(observed[0].contacts.map(contact =>
    [contact.clickOwner, contact.gestureOwner]),
  [['gesture', 'gesture'], ['gesture', 'gesture']]);
  assert.deepEqual(target(observed[0], 'gesture').active,
    ['-9223372036854775808', '9223372036854775807']);
  assert.deepEqual(target(observed[3], 'gesture').gesture, ['9223372036854775807']);
  assert.deepEqual(target(observed[3], 'gesture').released, []);
  assert.deepEqual(target(observed[4], 'gesture').released, ['9223372036854775807']);
  const mouse = frames('gesture-target-receives-ordinary-mouse-input');
  assert.equal(target(mouse[0], 'gesture').mouse.primaryDown, true);
  assert.equal(target(mouse[0], 'gesture').mouse.primaryPressed, true);
  assert.equal(target(mouse[1], 'gesture').mouse.released, true);
  assert.equal(target(mouse[2], 'gesture').mouse.secondaryPressed, true);
  assert.equal(target(mouse[3], 'gesture').mouse.hovered, false);
});

test('gesture previous positions use the frame boundary, not the preceding move event', () => {
  const observed = frames('gesture-frame-history-not-last-event-history');
  assert.deepEqual(observed.slice(0, 4).map(frame => [
    frame.contacts[0].current, frame.contacts[0].previous,
    frame.contacts[0].newlyStarted,
  ]), [
    [[220, 100], [200, 100], true],
    [[240, 100], [220, 100], false],
    [[240, 100], [240, 100], false],
    [[250, 100], [240, 100], false],
  ]);
});

test('split-owner destruction detaches only the destroyed owner', () => {
  for (const removed of ['button', 'gesture']) {
    const observed = frames(`split-owners-destroy-${removed}`);
    assert.equal(observed[1].contacts[0].clickOwner,
      removed === 'button' ? null : 'button');
    assert.equal(observed[1].contacts[0].gestureOwner,
      removed === 'gesture' ? null : 'gesture');
    assert.deepEqual(observed[2].contacts, []);
    assert.deepEqual(target(observed[2], 'button').released,
      removed === 'button' ? [] : ['405']);
  }
});

test('last gesture wins without retargeting held contacts after reordering', () => {
  const observed = frames('last-gesture-wins-and-held-owner-survives-reordering');
  assert.equal(observed[0].contacts[0].gestureOwner, 'front');
  assert.deepEqual(observed[1].contacts.map(contact =>
    [contact.clickOwner, contact.gestureOwner]), [['front', 'front'], ['back', 'back']]);
  assert.deepEqual(target(observed[2], 'front').released, ['402']);
  assert.deepEqual(target(observed[2], 'back').released, ['403']);
});

test('wheel targets are selected independently behind ordinary click targets', () => {
  const observed = frames('wheel-behind-ordinary-click-target');
  assert.deepEqual(observed.map(frame => frame.secondaryMouseTarget),
    ['gesture', 'gesture', 'gesture']);
  assert.equal(target(observed[0], 'button').mouse.primaryPressed, true);
  assert.equal(target(observed[0], 'gesture').mouse.hovered, false);
  assert.equal(target(observed[1], 'button').mouse.released, true);
  assert.equal(target(observed[2], 'button').mouse.secondaryPressed, true);
});

test('wheel arbitration uses the last eligible current registration and geometry', () => {
  assert.deepEqual(frames('wheel-last-eligible-registration-wins').map(
    frame => frame.secondaryMouseTarget), ['front', 'back', 'back', null]);
  assert.deepEqual(frames('wheel-current-geometry-includes-boundaries').map(
    frame => frame.secondaryMouseTarget), ['gesture', 'gesture', null, null, 'gesture']);
  assert.deepEqual(frames('wheel-registration-and-destruction').map(
    frame => frame.secondaryMouseTarget), ['gesture', null, 'gesture', null, 'right', null]);
  assert.deepEqual(frames('wheel-target-registration-vector-growth').map(
    frame => frame.secondaryMouseTarget), ['wheel-47', 'wheel-0', 'wheel-42', null]);
});

test('touch ownership does not replace the wheel recipient', () => {
  const observed = frames('wheel-owner-is-independent-of-touch-owner');
  assert.deepEqual(observed.map(frame => frame.secondaryMouseTarget),
    ['right', 'gesture', null]);
  assert.equal(observed[0].contacts[0].gestureOwner, 'gesture');
  assert.equal(observed[1].contacts[0].gestureOwner, 'gesture');
  assert.deepEqual(target(observed[2], 'gesture').released, ['500']);
});

test('non-text focus follows eligible press owners, not hover or release', () => {
  assert.deepEqual(frames('focus-primary-press-not-hover-or-release')
    .map(frame => frame.focusedTarget), [null, 'left', 'left', 'right', null]);
  assert.deepEqual(frames('focus-ineligible-front-clears-instead-of-falling-through')
    .map(frame => frame.focusedTarget), ['left', null, 'left']);
  assert.deepEqual(frames('focus-touch-physics-ignores-desktop-press')
    .map(frame => frame.focusedTarget), [null, 'left', 'left', null]);
});

test('all three activation keys have independent pressed and held lifetimes', () => {
  for (const key of ['enter', 'return2', 'keypadEnter']) {
    const observed = frames(`focus-keyboard-${key}-edge-hold-release`);
    assert.deepEqual(observed.map(frame => [
      target(frame, 'left').mouse.keyboardDown,
      target(frame, 'left').mouse.keyboardPressed,
    ]), [[false, false], [true, true], [true, false], [false, true], [false, false]]);
  }
});

test('Escape runs before desktop reacquisition and stale owners lose focus', () => {
  assert.deepEqual(frames('focus-escape-precedes-desktop-reacquisition')
    .map(frame => frame.focusedTarget), ['left', 'left', 'right', null]);
  assert.deepEqual(frames('focus-stale-registration-and-destruction')
    .map(frame => frame.focusedTarget), ['left', 'left', null, 'left', null]);
});

test('touch begin focus precedes desktop press and does not follow a held contact', () => {
  assert.deepEqual(frames('focus-touch-begin-not-held-move-or-end')
    .map(frame => frame.focusedTarget), ['left', 'left', 'left', 'right', null]);
  assert.deepEqual(frames('focus-new-touch-then-desktop-press-order')
    .map(frame => frame.focusedTarget), ['left', 'right', null]);
});
