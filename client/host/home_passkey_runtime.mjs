const ownedBytes = value => new Uint8Array(value).slice();
const optionalBytes = value => new Uint8Array(value || 0).slice();

// Only native browser adaptation lives here. C++ chooses modes, lifetimes,
// challenges, callback identities and protocol effects.
export function createHomePasskeyRuntime({
  environment = globalThis,
  onCreate,
  onGet,
} = {}) {
  if (typeof onCreate !== 'function' || typeof onGet !== 'function') {
    throw new TypeError('Passkey completion callbacks are unavailable');
  }
  let controller;
  let disposed = false;
  let relyingParty;
  let storageUnavailable;

  const rpId = () => {
    if (relyingParty === undefined) {
      const hostname = environment.location.hostname;
      relyingParty = hostname === 'florr.io' || hostname.endsWith('.florr.io')
        ? 'florr.io' : hostname;
    }
    return relyingParty;
  };
  const signal = () => {
    let result;
    try {
      controller?.abort();
      controller = new environment.AbortController();
      result = controller.signal;
    } catch {}
    return result;
  };
  const base64url = bytes => environment.btoa(
    Array.from(bytes, byte => String.fromCharCode(byte)).join(''),
  ).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
  const create = request => {
    if (disposed) return;
    const requestId = request.requestId;
    const currentSignal = signal();
    const failure = () => {
      if (!disposed) onCreate(requestId, undefined);
    };
    try {
      environment.navigator.credentials.create({
        signal: currentSignal,
        publicKey: {
          authenticatorSelection: {
            userVerification: 'discouraged',
            residentKey: 'required',
            requireResidentKey: true,
          },
          attestation: 'none',
          challenge: ownedBytes(request.challenge),
          pubKeyCredParams: [
            { alg: -7, type: 'public-key' },
            { alg: -257, type: 'public-key' },
          ],
          rp: { id: rpId(), name: 'florr.io' },
          user: {
            id: ownedBytes(request.userId),
            name: request.name,
            displayName: request.displayName,
          },
        },
      }).then(credential => {
        let result;
        try {
          const response = credential.response;
          const publicKey = response.getPublicKey();
          const algorithm = response.getPublicKeyAlgorithm();
          if (publicKey) {
            result = {
              credentialId: ownedBytes(credential.rawId),
              publicKey: ownedBytes(publicKey),
              algorithm,
              clientData: ownedBytes(response.clientDataJSON),
            };
          }
        } catch {}
        if (!result) {
          failure();
          return;
        }
        if (!disposed) onCreate(requestId, result);
      }, failure);
    } catch {
      failure();
    }
  };
  const get = request => {
    if (disposed) return;
    const requestId = request.requestId;
    const currentSignal = signal();
    const failure = () => {
      if (!disposed) onGet(requestId, undefined);
    };
    try {
      environment.navigator.credentials.get({
        signal: currentSignal,
        mediation: 'optional',
        publicKey: {
          challenge: ownedBytes(request.challenge),
          rpId: rpId(),
          userVerification: 'discouraged',
        },
      }).then(credential => {
        let result;
        try {
          const response = credential.response;
          result = {
            clientData: optionalBytes(response.clientDataJSON),
            authenticatorData: optionalBytes(response.authenticatorData),
            signature: optionalBytes(response.signature),
            userHandle: optionalBytes(response.userHandle),
            credentialId: optionalBytes(credential.rawId),
          };
        } catch {}
        if (!result) {
          failure();
          return;
        }
        if (!disposed) onGet(requestId, result);
      }, failure);
    } catch {
      failure();
    }
  };
  const preventSilentAccess = () => {
    if (disposed) return;
    try {
      environment.navigator.credentials?.preventSilentAccess?.().catch(() => {});
    } catch {}
  };
  const currentUserDetails = details => {
    if (disposed) return;
    try {
      environment.PublicKeyCredential?.signalCurrentUserDetails?.({
        rpId: rpId(),
        userId: base64url(details.userId),
        name: details.name,
        displayName: details.displayName,
      }).catch(() => {});
    } catch {}
  };
  const unknownCredential = credentialId => {
    if (disposed) return;
    try {
      environment.PublicKeyCredential?.signalUnknownCredential?.({
        rpId: rpId(), credentialId: base64url(credentialId),
      }).catch(() => {});
    } catch {}
  };
  const clearExternalLogin = () => {
    if (disposed) return;
    if (storageUnavailable === undefined) {
      try {
        environment.localStorage;
        storageUnavailable = false;
      } catch {
        storageUnavailable = true;
      }
    }
    if (!storageUnavailable) {
      delete environment.localStorage.oauth2_data_DO_NOT_SHARE;
    }
  };
  return Object.freeze({
    create,
    get,
    preventSilentAccess,
    currentUserDetails,
    unknownCredential,
    clearExternalLogin,
    dispose() {
      if (disposed) return;
      disposed = true;
      try { controller?.abort(); } catch {}
    },
  });
}

export function bindHomePasskeyRuntime({ app, environment = globalThis } = {}) {
  for (const name of ['setPasskeyHost', 'passkeyCreateResult', 'passkeyGetResult']) {
    if (typeof app?.[name] !== 'function') {
      throw new TypeError(`Missing Passkey application API: ${name}`);
    }
  }
  const runtime = createHomePasskeyRuntime({
    environment,
    onCreate: (requestId, result) => app.passkeyCreateResult(requestId, result),
    onGet: (requestId, result) => app.passkeyGetResult(requestId, result),
  });
  try {
    const accepted = app.setPasskeyHost(
      runtime.create, runtime.get, runtime.preventSilentAccess,
      runtime.currentUserDetails, runtime.unknownCredential,
      runtime.clearExternalLogin,
    );
    if (accepted === false) throw new Error('Passkey host registration was rejected');
  } catch (error) {
    runtime.dispose();
    throw error;
  }
  return runtime;
}
