export function bindHomeSettingsPreferencesRuntime({
  app,
  environment = globalThis,
} = {}) {
  if (typeof app?.setSettingsPreferencesHost !== 'function' ||
      typeof app?.settingsLocalSaveTimer !== 'function') {
    throw new TypeError('Settings preferences application callbacks are unavailable');
  }
  if (typeof environment?.setTimeout !== 'function' ||
      typeof environment?.clearTimeout !== 'function') {
    throw new TypeError('Settings preferences timers are unavailable');
  }
  const timers = new Set();
  let disposed = false;
  const available = () => {
    if (disposed) return false;
    try {
      void environment.localStorage;
      return true;
    } catch {
      return false;
    }
  };
  const read = key => disposed ? null : environment.localStorage[key] || null;
  const write = (key, value) => {
    if (!disposed) environment.localStorage[key] = value;
  };
  const remove = key => {
    if (!disposed) delete environment.localStorage[key];
  };
  const schedule = delay => {
    if (disposed) return;
    const timer = environment.setTimeout(() => {
      timers.delete(timer);
      if (!disposed) app.settingsLocalSaveTimer();
    }, delay);
    timers.add(timer);
  };
  if (!app.setSettingsPreferencesHost(available, read, write, remove, schedule)) {
    throw new TypeError('Settings preferences host registration was rejected');
  }
  return {
    dispose() {
      if (disposed) return;
      disposed = true;
      for (const timer of timers) environment.clearTimeout(timer);
      timers.clear();
    },
  };
}
