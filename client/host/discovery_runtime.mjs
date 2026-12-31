async function discoveryJson(request, path) {
  const response = await request(path);
  return response.status === 200 ? response.json() : null;
}

// The native owner chooses candidates and produces every probe packet.
export async function discoverHomeServer({
  runtime,
  environment = globalThis,
  request,
  signal,
  mapEndpoint = 'florrio-map-0-green',
  serverId = '',
} = {}) {
  if (typeof runtime?.HomeDiscovery !== 'function' ||
      typeof request !== 'function' || !environment.location ||
      typeof environment.WebSocket !== 'function' || signal?.aborted) return null;
  const native = new runtime.HomeDiscovery();
  let cleanup = () => {};
  try {
    if (serverId) {
      const response = await discoveryJson(request,
        `/world/discovery/server/${encodeURIComponent(serverId)}`);
      if (signal?.aborted) return null;
      native.serverResponse(response);
    } else {
      const response = await discoveryJson(request,
        `/world/discovery/endpoint/${encodeURIComponent(mapEndpoint)}/findEach/`);
      if (signal?.aborted) return null;
      native.endpointResponse(response);
    }
    if (native.phase() === 'latency') {
      const response = await discoveryJson(request,
        '/world/discovery/endpoint/latency/findEach/');
      if (signal?.aborted) return null;
      native.latencyResponse(response);
    }
    if (native.phase() === 'probing') {
      await new Promise((resolve, reject) => {
        const sockets = new Map();
        let settled = false;
        const release = index => {
          const entry = sockets.get(index);
          if (!entry) return;
          sockets.delete(index);
          for (const [type, listener] of Object.entries(entry.listeners))
            entry.socket.removeEventListener(type, listener);
          try { entry.socket.close(); } catch {}
        };
        const finish = error => {
          if (settled) return;
          settled = true;
          cleanup();
          if (error) reject(error);
          else resolve();
        };
        const onAbort = () => finish();
        cleanup = () => {
          signal?.removeEventListener('abort', onAbort);
          for (const index of sockets.keys()) release(index);
        };
        const complete = () => {
          if (native.phase() === 'complete') finish();
        };
        try {
          for (const [index, row] of native.probes().entries()) {
            const url = new URL(`/world/socket/${encodeURIComponent(row.id)}`,
              environment.location.href);
            url.protocol = url.protocol === 'https:' ? 'wss:' : 'ws:';
            const socket = new environment.WebSocket(url.href);
            socket.binaryType = 'arraybuffer';
            const send = packet => {
              if (packet === null || socket.readyState !== 1) return;
              try { socket.send(new Uint8Array(packet)); } catch {}
            };
            const listeners = {
              open() { if (!settled) send(native.probeOpened(index)); },
              message(event) {
                if (settled || !(event.data instanceof ArrayBuffer)) return;
                send(native.probeMessage(index, new Uint8Array(event.data)));
                complete();
              },
              close() {
                if (settled) return;
                native.probeClosed(index);
                release(index);
                complete();
              },
            };
            sockets.set(index, { socket, listeners });
            for (const [type, listener] of Object.entries(listeners))
              socket.addEventListener(type, listener);
          }
          signal?.addEventListener('abort', onAbort, { once: true });
          if (signal?.aborted) onAbort();
        } catch (error) { finish(error); }
      });
    }
    return signal?.aborted ? null : native.result();
  } finally {
    cleanup();
    native.delete();
  }
}
