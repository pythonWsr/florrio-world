export function createHomeIoRuntime({ runtime, app, environment = globalThis,
  serverId = 'world-map-0' } = {}) {
  if (typeof runtime?.HomeAuthorization !== 'function' ||
      typeof environment.fetch !== 'function' || !environment.location) return null;
  const authorization = new runtime.HomeAuthorization();
  const controller = new environment.AbortController();
  let socket;
  let disposed = false;
  let persistenceFailed = false;
  let discoveryFailed = false;
  let receiveStatus = 0;
  let startPromise;
  let finalAuthorization;
  const storage = () => authorization.snapshot().sessionStorage
    ? environment.sessionStorage : environment.localStorage;
  const persist = value => {
    if (disposed) return;
    try {
      const target = storage();
      const key = authorization.snapshot().sessionStorage
        ? 'world_rift_player_id' : 'cp6_player_id';
      target.setItem(key, value);
      persistenceFailed = target.getItem(key) !== value;
    } catch {
      persistenceFailed = true;
    }
  };
  app.setNetworkHost(bytes => {
    if (disposed || !socket || socket.readyState !== 1) return false;
    try {
      socket.send(new Uint8Array(bytes));
      return true;
    } catch {
      return false;
    }
  }, persist);

  const request = (path, options = {}) => environment.fetch(path, {
    cache: 'no-store', credentials: 'omit', referrerPolicy: 'no-referrer',
    ...options, signal: controller.signal,
  });
  const openSocket = () => {
    const url = new URL(`/world/socket/${encodeURIComponent(app.nativeEndpoint())}`,
      environment.location.href);
    url.protocol = url.protocol === 'https:' ? 'wss:' : 'ws:';
    const active = new environment.WebSocket(url.href);
    socket = active;
    active.binaryType = 'arraybuffer';
    active.addEventListener('open', () => {
      if (!disposed && socket === active) app.socketOpened();
    });
    active.addEventListener('message', event => {
      if (!disposed && socket === active && event.data instanceof ArrayBuffer) {
        receiveStatus = app.socketMessage(new Uint8Array(event.data));
      }
    });
    active.addEventListener('close', () => {
      if (!disposed && socket === active) app.socketClosed();
    });
    active.addEventListener('error', () => {});
  };
  const driveAuthorization = async () => {
    const link = new URL(environment.location.href).searchParams.getAll('token');
    const generation = authorization.begin(link[0] ?? '', link.length);
    while (!disposed && authorization.snapshot().generation === generation) {
      const state = authorization.snapshot();
      switch (state.action) {
        case 0:
          return state;
        case 1: {
          let status = 0;
          let policy;
          try {
            const response = await request('/world/accounts/policy');
            status = response.status;
            if (status === 200) policy = await response.json();
          } catch {}
          if (disposed) return null;
          authorization.policyResponse(generation, status, policy);
          break;
        }
        case 2: {
          let available = false;
          let value = '';
          try {
            value = storage().getItem(state.sessionStorage
              ? 'world_rift_player_id' : 'cp6_player_id') ?? '';
            available = typeof value === 'string';
          } catch {}
          authorization.storageResponse(generation, available, value);
          break;
        }
        case 3: {
          let status = 0;
          try {
            const response = await request('/world/accounts/verify', {
              method: 'POST', headers: { 'Content-Type': 'application/json' },
              body: JSON.stringify({ token: authorization.credential() }),
            });
            status = response.status;
          } catch {}
          if (disposed) return null;
          authorization.verificationResponse(generation, status);
          break;
        }
        case 4: {
          let saved = false;
          try {
            const value = authorization.credential();
            storage().setItem('cp6_player_id', value);
            saved = storage().getItem('cp6_player_id') === value;
          } catch {}
          authorization.persistenceResponse(generation, saved);
          break;
        }
        case 5: {
          let removed = false;
          try {
            const url = new URL(environment.location.href);
            url.searchParams.delete('token');
            environment.history.replaceState(null, '', url.pathname + url.search + url.hash);
            removed = true;
          } catch {}
          authorization.cleanupResponse(generation, removed);
          break;
        }
        default:
          authorization.hostFailed(generation);
          return authorization.snapshot();
      }
    }
    return authorization.snapshot();
  };

  return {
    start() {
      if (disposed) return Promise.resolve(false);
      return startPromise ??= (async () => {
        try {
          const state = await driveAuthorization();
          if (disposed || !state?.canStartSession) return false;
          const response = await request(
            `/world/discovery/server/${encodeURIComponent(serverId)}`);
          if (disposed) return false;
          if (response.status !== 200) {
            discoveryFailed = true;
            return false;
          }
          const server = await response.json();
          if (disposed) return false;
          if (!app.acceptServer(server)) {
            discoveryFailed = true;
            return false;
          }
          app.beginNativeSession(authorization.credential(), '');
          openSocket();
          return true;
        } catch {
          if (!disposed) discoveryFailed = true;
          return false;
        }
      })();
    },
    reconnect() {
      if (disposed || !app.nativeEndpoint()) return false;
      const previous = socket;
      socket = undefined;
      previous?.close();
      app.reconnectNativeSession();
      openSocket();
      return true;
    },
    pump() {
      if (disposed || !socket || !app.nativeEndpoint() ||
          !app.takeNativeRestart()) return false;
      const previous = socket;
      socket = undefined;
      previous.close();
      openSocket();
      return true;
    },
    snapshot() {
      return { authorization: finalAuthorization ?? authorization.snapshot(), persistenceFailed,
        discoveryFailed, receiveStatus };
    },
    dispose() {
      if (disposed) return;
      disposed = true;
      controller.abort();
      authorization.cancel(authorization.snapshot().generation);
      finalAuthorization = authorization.snapshot();
      socket?.close();
      authorization.delete();
    },
  };
}
