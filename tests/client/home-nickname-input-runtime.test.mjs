import assert from 'node:assert/strict';
import test from 'node:test';
import {
  bindHomeNicknameInputRuntime,
} from '../../client/host/home_nickname_input_runtime.mjs';

function fixture(options = {}) {
  const children = [];
  const events = [];
  let callbacks;
  let focusNotifications = 0;
  const documentRef = {
    activeElement: null,
    createElement(type) {
      assert.equal(type, 'input');
      const input = {
        style: {}, value: '', selectionStart: 0, selectionEnd: 0,
        selectionDirection: 'none',
        focus() {
          events.push(['focus', input]);
          if (documentRef.activeElement === input) return;
          documentRef.activeElement = input;
          input.onfocus?.();
        },
        blur() {
          events.push(['blur', input]);
          if (documentRef.activeElement === input) documentRef.activeElement = null;
          input.onblur?.();
        },
      };
      events.push(['create', input]);
      return input;
    },
    getElementById(id) {
      assert.equal(id, 'textInputContainer');
      return container;
    },
  };
  const container = {
    appendChild(input) {
      children.push(input);
      events.push(['append', input]);
    },
    removeChild(input) {
      const index = children.indexOf(input);
      assert.notEqual(index, -1);
      children.splice(index, 1);
      if (documentRef.activeElement === input) documentRef.activeElement = null;
      events.push(['remove', input]);
    },
  };
  const app = {
    setNicknameInputHost(...values) { callbacks = values; },
    nicknameInputFocus() { ++focusNotifications; },
  };
  const canvas = { width: 1600 };
  const windowRef = { innerWidth: 800, innerHeight: 600 };
  const runtime = bindHomeNicknameInputRuntime({
    app, canvas, documentRef, windowRef, ...options,
  });
  const [place, poll, hide, setValue, selection, setSelection, focus, blur] = callbacks;
  return {
    runtime, app, canvas, documentRef, windowRef, container, children, events,
    callbacks, place, poll, hide, setValue, selection, setSelection, focus, blur,
    focusNotifications: () => focusNotifications,
  };
}

function layout(overrides = {}) {
  return {
    initialValue: 'AbC_123',
    x: 55, y: 35, width: 345, height: 40, fontSize: 32.123456,
    color: { red: 12, green: 34, blue: 56 },
    padding: 7.68, maxLength: 13,
    framebufferWidth: 1600,
    heightRelative: false, centered: false, enabled: true, focused: false,
    ...overrides,
  };
}

test('binding registers eight callbacks without allocating or focusing an input', () => {
  const state = fixture();
  assert.equal(state.callbacks.length, 8);
  assert(state.callbacks.every(value => typeof value === 'function'));
  assert.deepEqual(state.events, []);
  assert.equal(state.poll(''), undefined);
  assert.equal(state.selection(), undefined);
  state.setValue('unused');
  state.setSelection(0, 1);
  state.focus();
  state.blur();
  state.hide();
  assert.deepEqual(state.events, []);
});

test('placement reproduces original fixed input and backing-pixel CSS scaling', () => {
  const state = fixture();
  state.place(layout());
  const [input] = state.children;
  assert.equal(input.type, 'text');
  assert.equal(input.className, 'textInput');
  assert.equal(input.value, 'AbC_123');
  assert.equal(input.maxLength, 13);
  assert.equal(input.disabled, false);
  assert.deepEqual(input.style, {
    position: 'fixed',
    left: '27.5px', top: '17.5px', width: '164.82px', height: '20px',
    fontSize: `${((2048 * 32.123456) | 0) / 2048 / 2}px`,
    color: 'rgb(12, 34, 56)',
    paddingLeft: '3.84px', paddingRight: '3.84px', textAlign: 'start',
  });
  assert.equal(state.focusNotifications(), 0);
  assert.deepEqual(state.events.map(([event]) => event), ['create', 'append']);
});

test('placement consumes initial text only on creation and obeys owned focus', () => {
  const state = fixture();
  state.place(layout({ focused: true }));
  const [input] = state.children;
  assert.equal(state.documentRef.activeElement, input);
  assert.equal(state.focusNotifications(), 1);
  input.value = 'in-progress edit';
  state.place(layout({ initialValue: 'do not overwrite', focused: true }));
  assert.equal(input.value, 'in-progress edit');
  assert.equal(state.events.filter(([event]) => event === 'focus').length, 1);
  state.place(layout({ focused: false }));
  assert.equal(state.documentRef.activeElement, null);
  assert.equal(state.events.filter(([event]) => event === 'blur').length, 1);
  assert.equal(state.focusNotifications(), 1);
  assert.equal(input.onblur, undefined);
  state.place(layout({ focused: false }));
  assert.equal(state.events.filter(([event]) => event === 'blur').length, 1);
});

test('placement uses the current framebuffer extent before canvas resize flushes', () => {
  const state = fixture();
  state.place(layout({ framebufferWidth: 800 }));
  const [input] = state.children;
  assert.equal(state.canvas.width, 1600);
  assert.equal(input.style.left, '55px');
  assert.equal(input.style.top, '35px');
  assert.equal(input.style.width, '329.64px');
  assert.equal(input.style.height, '40px');
  assert.equal(input.style.paddingLeft, '7.68px');
  state.place(layout({
    framebufferWidth: 1200, heightRelative: true,
  }));
  assert.equal(state.canvas.width, 1600);
  assert.equal(input.style.left, '27.5px');
  assert.equal(input.style.top, '17.5px');
});

test('height-relative and alignment flags come from the application unchanged', () => {
  const state = fixture();
  state.canvas.width = 1800;
  state.windowRef.innerWidth = 900;
  state.windowRef.innerHeight = 600;
  state.place(layout({
    x: 90, y: 60, width: 360, height: 45, padding: 9, fontSize: 30,
    heightRelative: true, centered: true, enabled: false, maxLength: -1,
    framebufferWidth: 1800,
  }));
  const [input] = state.children;
  assert.equal(input.style.left, '30px');
  assert.equal(input.style.top, '20px');
  assert.equal(input.style.width, '114px');
  assert.equal(input.style.height, '15px');
  assert.equal(input.style.fontSize, '10px');
  assert.equal(input.style.textAlign, 'center');
  assert.equal(input.disabled, true);
  assert.equal(input.maxLength, null);
  state.place(layout({ maxLength: 0 }));
  assert.equal(input.maxLength, 0);
  assert.equal(input.disabled, false);
  assert.equal(input.style.textAlign, 'start');
});

test('poll preserves raw DOM text and leaves byte limits and NUL adoption to C++', () => {
  const state = fixture();
  state.place(layout());
  const [input] = state.children;
  assert.equal(state.poll('AbC_123'), undefined);
  for (const value of ['12345678901234', '\u00e9\u4e2d\ud83d\ude00', 'abc\0def', '']) {
    input.value = value;
    assert.deepEqual(state.poll('previous'), { value });
    assert.equal(input.value, value);
    assert.equal(state.poll(value), undefined);
  }
  state.setValue('corrected');
  assert.equal(input.value, 'corrected');
  assert.equal(state.poll('corrected'), undefined);
  assert.equal(state.focusNotifications(), 0);
});

test('selection reads preserve browser anchor and focus direction', () => {
  const state = fixture();
  state.place(layout());
  const [input] = state.children;
  input.selectionStart = 2;
  input.selectionEnd = 6;
  for (const direction of ['forward', 'none', null]) {
    input.selectionDirection = direction;
    assert.deepEqual(state.selection(), { anchor: 2, focus: 6 });
  }
  input.selectionDirection = 'backward';
  assert.deepEqual(state.selection(), { anchor: 6, focus: 2 });
});

test('selection writes use the original directional browser properties', () => {
  const state = fixture();
  state.place(layout());
  const [input] = state.children;
  for (const [anchor, focus, expected] of [
    [2, 6, [2, 6, 'forward']],
    [6, 2, [2, 6, 'backward']],
    [3, 3, [3, 3, 'none']],
    [0, 13, [0, 13, 'forward']],
  ]) {
    state.setSelection(anchor, focus);
    assert.deepEqual(
      [input.selectionStart, input.selectionEnd, input.selectionDirection], expected);
    assert.deepEqual(state.selection(), { anchor, focus });
  }
  assert.equal(state.documentRef.activeElement, null);
  assert.equal(state.focusNotifications(), 0);
});

test('explicit focus and blur callbacks directly invoke the native operations', () => {
  const state = fixture();
  state.place(layout());
  const [input] = state.children;
  state.focus();
  state.focus();
  assert.equal(state.focusNotifications(), 1);
  assert.equal(state.events.filter(([event]) => event === 'focus').length, 2);
  state.blur();
  assert.equal(state.documentRef.activeElement, null);
  assert.equal(state.focusNotifications(), 1);
  input.focus();
  assert.equal(state.focusNotifications(), 2);
});

test('hiding removes the native instance but retains no hidden editor or new model', () => {
  const state = fixture();
  state.place(layout({ focused: true }));
  const [previous] = state.children;
  const staleFocus = previous.onfocus;
  state.hide();
  assert.deepEqual(state.children, []);
  assert.equal(state.documentRef.activeElement, null);
  assert.equal(state.poll(''), undefined);
  assert.equal(state.selection(), undefined);
  staleFocus();
  assert.equal(state.focusNotifications(), 1);
  state.hide();
  state.place(layout({ initialValue: 'owned model', focused: false }));
  const [next] = state.children;
  assert.notEqual(next, previous);
  assert.equal(next.value, 'owned model');
  assert.equal(state.events.filter(([event]) => event === 'create').length, 2);
  staleFocus();
  assert.equal(state.focusNotifications(), 1);
});

test('disposal is idempotent and leaves registered callbacks inert', () => {
  const state = fixture();
  state.place(layout());
  const [input] = state.children;
  const staleFocus = input.onfocus;
  state.runtime.dispose();
  state.runtime.dispose();
  state.place(layout({ focused: true }));
  state.setValue('ignored');
  state.setSelection(0, 2);
  state.focus();
  state.blur();
  staleFocus();
  assert.deepEqual(state.children, []);
  assert.equal(state.poll(''), undefined);
  assert.equal(state.selection(), undefined);
  assert.equal(state.focusNotifications(), 0);
  assert.equal(state.events.filter(([event]) => event === 'remove').length, 1);
});

test('missing application or browser boundaries fail before creating an input', () => {
  assert.throws(() => bindHomeNicknameInputRuntime(), TypeError);
  assert.throws(() => fixture({ app: {} }), /application callbacks/);
  assert.throws(() => fixture({ documentRef: {} }), /browser environment/);
  assert.throws(() => fixture({ container: {} }), /container/);
});
