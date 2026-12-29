export const AuthorizationPhase = Object.freeze({
  idle: 0,
  policyPending: 1,
  storagePending: 2,
  verificationPending: 3,
  persistencePending: 4,
  linkCleanupPending: 5,
  anonymousAvailable: 6,
  verified: 7,
  loginRequired: 8,
  failed: 9,
  cancelled: 10,
});

const Action = Object.freeze({
  none: 0,
  policy: 1,
  storage: 2,
  verify: 3,
  persist: 4,
  cleanup: 5,
});

// The generated Module owns the model. This bridge only executes its effects.
export function createAccountAuthorization(runtime, host = {}) {
  const encoder = new TextEncoder();
  const decoder = new TextDecoder();
  const fetchResource = host.fetch ?? globalThis.fetch.bind(globalThis);
  const getUrl = host.getUrl ?? (() => globalThis.location.href);
  const replaceUrl = host.replaceUrl ??
    (value => globalThis.history.replaceState(null, '', value));
  const getStorage = host.getStorage ?? (scope => scope === 'session'
    ? globalThis.sessionStorage : globalThis.localStorage);
  let controller;

  const call = (name, ...args) =>
    runtime['_account_authorization_' + name](...args);
  const withText = (value, use) => {
    const bytes = encoder.encode(value);
    const pointer = runtime._malloc(bytes.length || 1);
    if (!pointer) throw new Error('Account authorization allocation failed');
    try {
      runtime.HEAPU8.set(bytes, pointer);
      return use(pointer, bytes.length);
    } finally {
      runtime._free(pointer);
    }
  };
  const token = () => {
    const length = call('token_length');
    if (!length) return '';
    const pointer = runtime._malloc(length);
    if (!pointer) throw new Error('Account authorization allocation failed');
    try {
      if (call('token_copy', pointer, length) !== length)
        throw new Error('Account authorization credential copy failed');
      return decoder.decode(runtime.HEAPU8.subarray(pointer, pointer + length));
    } finally {
      runtime._free(pointer);
    }
  };
  const state = () => Object.freeze({
    generation: call('generation'),
    phase: call('phase'),
    action: call('action'),
    error: call('error'),
    source: call('source'),
    storage: call('storage'),
    allowGuests: Boolean(call('allow_guests')),
    bearerVerified: Boolean(call('bearer_verified')),
    authorizationReady: Boolean(call('can_start_session')),
    profileReady: Boolean(call('profile_ready')),
  });
  const current = generation => call('generation') === generation;
  const storage = () => getStorage(call('storage') ? 'session' : 'local');

  async function drive(generation, signal) {
    try {
      while (current(generation) && !signal.aborted) {
        switch (call('action')) {
          case Action.none:
            return state();
          case Action.policy: {
            let status = 0;
            let valid = false;
            let allowGuests = false;
            let rift = false;
            try {
              const response = await fetchResource('/world/accounts/policy', {
                cache: 'no-store',
                credentials: 'omit',
                referrerPolicy: 'no-referrer',
                signal,
              });
              status = response.status;
              if (status === 200) {
                const policy = await response.json();
                valid = policy !== null && typeof policy === 'object' &&
                  !Array.isArray(policy) && typeof policy.allowGuests === 'boolean' &&
                  (policy.rift === undefined || typeof policy.rift === 'boolean');
                if (valid) {
                  allowGuests = policy.allowGuests;
                  rift = policy.rift === true;
                }
              }
            } catch {}
            call('policy_response', generation, status, Number(valid),
              Number(allowGuests), Number(rift));
            break;
          }
          case Action.storage: {
            let available = false;
            let value = '';
            try {
              value = storage().getItem(call('storage')
                ? 'world_rift_player_id' : 'cp6_player_id') ?? '';
              available = typeof value === 'string';
            } catch {}
            withText(value, (pointer, length) =>
              call('storage_response', generation, Number(available), pointer, length));
            break;
          }
          case Action.verify: {
            let status = 0;
            try {
              const response = await fetchResource('/world/accounts/verify', {
                method: 'POST',
                headers: { 'Content-Type': 'application/json' },
                body: JSON.stringify({ token: token() }),
                cache: 'no-store',
                credentials: 'omit',
                referrerPolicy: 'no-referrer',
                signal,
              });
              status = response.status;
            } catch {}
            call('verification_response', generation, status);
            break;
          }
          case Action.persist: {
            let saved = false;
            try {
              const credential = token();
              const target = storage();
              target.setItem('cp6_player_id', credential);
              saved = target.getItem('cp6_player_id') === credential;
            } catch {}
            call('persistence_response', generation, Number(saved));
            break;
          }
          case Action.cleanup: {
            let removed = false;
            try {
              const url = new URL(getUrl());
              url.searchParams.delete('token');
              replaceUrl(url.pathname + url.search + url.hash);
              removed = true;
            } catch {}
            call('link_cleanup_response', generation, Number(removed));
            break;
          }
          default:
            call('host_failed', generation);
            return state();
        }
      }
      return state();
    } catch {
      call('host_failed', generation);
      return state();
    }
  }

  async function start({ signal } = {}) {
    controller?.abort();
    const active = new AbortController();
    controller = active;
    let generation;
    try {
      const values = new URL(getUrl()).searchParams.getAll('token');
      generation = withText(values[0] ?? '', (pointer, length) =>
        call('begin', pointer, length, values.length));
    } catch {
      generation = call('begin', 0, 0, 0);
      call('host_failed', generation);
      return state();
    }
    const abort = () => {
      call('cancel', generation);
      active.abort();
    };
    signal?.addEventListener('abort', abort, { once: true });
    if (signal?.aborted) abort();
    try {
      return await drive(generation, active.signal);
    } finally {
      signal?.removeEventListener('abort', abort);
      if (controller === active) controller = undefined;
    }
  }

  return Object.freeze({
    start,
    state,
    cancel() {
      call('cancel', call('generation'));
      controller?.abort();
    },
    reset() {
      call('reset');
      controller?.abort();
    },
    useGuest() {
      const accepted = Boolean(call('use_guest', call('generation')));
      if (accepted) controller?.abort();
      return accepted;
    },
    sessionCredential() {
      return call('can_start_session') ? token() : null;
    },
  });
}
