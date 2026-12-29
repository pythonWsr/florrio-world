import createRuntime from './client.mjs';
import { createHomeCanvasRuntime } from './home_canvas_runtime.mjs';
import { createHomeTextRuntime } from './home_text_runtime.mjs';
import { createHomeIoRuntime } from './home_io_runtime.mjs';
import { bindHomeNicknameInputRuntime } from './home_nickname_input_runtime.mjs';
import { bindHomePasskeyRuntime } from './home_passkey_runtime.mjs';
import { bindHomeSettingsPreferencesRuntime } from './home_settings_preferences_runtime.mjs';

export async function startHome({
  canvas,
  runtimeFactory = createRuntime,
  rendererFactory = createHomeCanvasRuntime,
  textRuntimeFactory = createHomeTextRuntime,
  ioRuntimeFactory = createHomeIoRuntime,
  nicknameInputRuntimeFactory = bindHomeNicknameInputRuntime,
  passkeyRuntimeFactory = bindHomePasskeyRuntime,
  settingsPreferencesRuntimeFactory = bindHomeSettingsPreferencesRuntime,
  environment = globalThis,
} = {}) {
  if (!canvas) throw new TypeError('A canvas is required');
  const text = textRuntimeFactory({
    document: environment.document,
    OffscreenCanvas: environment.OffscreenCanvas,
    TextMetrics: environment.TextMetrics,
  });
  await text.ready();
  const runtime = await runtimeFactory({ canvas });
  const listeners = [];
  let renderer;
  let app;
  let nicknameInput;
  let passkey;
  let settingsPreferences;
  let io;
  let animation = null;
  let disposed = false;
  const dispose = () => {
    if (disposed) return;
    disposed = true;
    const errors = [];
    const release = operation => {
      try { operation(); } catch (error) { errors.push(error); }
    };
    if (animation !== null) {
      const pending = animation;
      animation = null;
      release(() => environment.cancelAnimationFrame(pending));
    }
    for (const remove of listeners.splice(0)) release(remove);
    release(() => io?.dispose());
    release(() => settingsPreferences?.dispose());
    release(() => passkey?.dispose());
    release(() => app?.dispose());
    release(() => nicknameInput?.dispose());
    release(() => app?.delete());
    release(() => renderer?.dispose());
    if (errors.length) throw new AggregateError(errors, 'Homepage disposal failed');
  };
  const failure = error => {
    try { dispose(); } catch (cleanup) {
      return new AggregateError([error, cleanup], 'Homepage failed during cleanup');
    }
    return error;
  };
  try {
    renderer = rendererFactory({ canvas });
    app = runtime.createHomeApplication(bytes => renderer.consume(bytes));
    if (!app.setTextHost(text.width, text.fontBounds))
      throw new Error('Homepage text host rejected');
    // The original integer-valued browser probe coerces the property itself.
    const preferredClockAvailable =
      ((typeof environment.performance !== 'undefined' && environment.performance.now) | 0) !== 0;
    const clock = preferredClockAvailable
      ? () => environment.performance.now()
      : () => (environment.Date ?? Date).now();
    if (!app.setClockHost(clock, preferredClockAvailable))
      throw new Error('Homepage clock host rejected');
    const openUrl = url => {
      try {
        const opened = environment.open(url, '_blank');
        if (opened && typeof opened.focus === 'function') opened.focus();
      } catch (error) {
        environment.console?.error?.(error);
      }
    };
    if (typeof app.setOpenUrlHost === 'function' &&
        !app.setOpenUrlHost(openUrl)) {
      throw new Error('Homepage URL host rejected');
    }
    settingsPreferences = settingsPreferencesRuntimeFactory({ app, environment });
    const previous = clock();
    let held = false;
    let pressed = false;
    let released = false;
    let secondary = false;
    let pointerX = -1;
    let pointerY = -1;
    let cssWidth = 0;
    let cssHeight = 0;
    let ratio = 0;
    const agent = environment.navigator?.userAgent ?? '';
    const mobile = /iPhone|iPad|Android|Mobile|Tablet/.test(agent);
    let fakeLandscape = mobile &&
      (environment.innerWidth ?? 0) < (environment.innerHeight ?? 0);
    if (canvas.dataset) canvas.dataset.fakeLandscape = String(fakeLandscape);
    const inputContainer = environment.document?.getElementById?.('textInputContainer');
    if (inputContainer?.dataset)
      inputContainer.dataset.fakeLandscape = String(fakeLandscape);
    nicknameInput = nicknameInputRuntimeFactory({
      app, canvas, container: inputContainer, documentRef: environment.document,
      windowRef: environment,
    });
    passkey = passkeyRuntimeFactory({ app, environment });

    const listen = (target, type, handler) => {
      target.addEventListener(type, handler);
      listeners.push(() => target.removeEventListener(type, handler));
    };
    const device = () => {
      if (/iPad|Tablet/.test(agent)) return runtime.UiDevice.tablet;
      return /iPhone|Android|Mobile/.test(agent)
        ? runtime.UiDevice.phone : runtime.UiDevice.desktop;
    };
    app.configureBrowser(environment.navigator?.language ?? '',
      mobile,
      false, typeof environment.PublicKeyCredential !== 'undefined');
    const updateSurface = () => {
      const nextLandscape = mobile &&
        (environment.innerWidth ?? 0) < (environment.innerHeight ?? 0);
      if (nextLandscape !== fakeLandscape) {
        fakeLandscape = nextLandscape;
        if (canvas.dataset) canvas.dataset.fakeLandscape = String(fakeLandscape);
        if (inputContainer?.dataset)
          inputContainer.dataset.fakeLandscape = String(fakeLandscape);
      }
      const bounds = canvas.getBoundingClientRect();
      const nextRatio = environment.devicePixelRatio || 1;
      if (bounds.width <= 0 || bounds.height <= 0) return false;
      app.browserViewport(environment.innerWidth, environment.innerHeight);
      const nextWidth = fakeLandscape ? bounds.height : bounds.width;
      const nextHeight = fakeLandscape ? bounds.width : bounds.height;
      if (nextWidth !== cssWidth || nextHeight !== cssHeight ||
          nextRatio !== ratio) {
        cssWidth = nextWidth;
        cssHeight = nextHeight;
        ratio = nextRatio;
        app.resize(Math.max(1, Math.trunc(cssWidth * ratio)),
          Math.max(1, Math.trunc(cssHeight * ratio)), device());
      }
      return true;
    };
    const position = event => {
      const bounds = canvas.getBoundingClientRect();
      const x = event.clientX - bounds.left;
      const y = event.clientY - bounds.top;
      pointerX = fakeLandscape ? y : x;
      pointerY = fakeLandscape ? bounds.width - x : y;
    };
    const dispatchPointer = () => {
      app.pointer(pointerX * ratio, pointerY * ratio,
        held, pressed, released, secondary);
      pressed = released = secondary = false;
    };
    const blur = () => {
      app.blur();
      held = false;
      pressed = released = secondary = false;
      pointerX = pointerY = -1;
    };
    listen(canvas, 'pointermove', position);
    listen(canvas, 'pointerdown', event => {
      position(event);
      canvas.focus({ preventScroll: true });
      if (event.button === 0) {
        held = true;
        pressed = true;
      } else if (event.button === 2) {
        secondary = true;
      }
    });
    listen(environment, 'pointerup', event => {
      position(event);
      if (event.button === 0) {
        held = false;
        released = true;
      }
    });
    listen(canvas, 'pointerleave', () => {
      if (!held) pointerX = pointerY = -1;
    });
    listen(canvas, 'wheel', event => {
      app.wheel(event.deltaX ?? 0, event.deltaY ?? 0);
    });
    const locations = [runtime.KeyLocation.standard, runtime.KeyLocation.left,
      runtime.KeyLocation.right, runtime.KeyLocation.keypad];
    for (const type of ['keydown', 'keyup']) {
      listen(environment, type, event => {
        app.key(event.keyCode, locations[event.location] ?? locations[0],
          event.key, type === 'keydown');
      });
    }
    listen(environment, 'blur', blur);
    if (environment.document) {
      listen(environment.document, 'visibilitychange', () => {
        if (environment.document.hidden) blur();
      });
    }
    const frame = () => {
      if (disposed) return;
      animation = null;
      try {
        const sample = clock();
        if (updateSurface()) {
          dispatchPointer();
          if (!app.frame(sample)) throw new Error('Homepage frame rejected');
          io?.pump?.();
        }
        animation = environment.requestAnimationFrame(frame);
      } catch (error) {
        throw failure(error);
      }
    };
    if (!updateSurface()) throw new Error('Homepage canvas has no extent');
    dispatchPointer();
    const first = clock();
    if (!app.start(previous, first)) throw new Error('Homepage startup rejected');
    animation = environment.requestAnimationFrame(frame);
    io = ioRuntimeFactory({ runtime, app, environment });
    const networkReady = io?.start();

    return {
      snapshot: () => ({ ...app.snapshot(), network: io?.snapshot() ?? null }),
      networkReady,
      reconnect: () => io?.reconnect() ?? false,
      async idle() { await renderer.idle(); },
      dispose,
    };
  } catch (error) {
    throw failure(error);
  }
}

if (globalThis.document) {
  const canvas = document.getElementById('canvas');
  if (canvas) {
    startHome({ canvas }).then(home => {
      globalThis.homeClient = home;
    }).catch(error => {
      globalThis.homeClientError = String(error);
      console.error(error);
    });
  }
}
