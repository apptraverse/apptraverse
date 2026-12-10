// Provider-owned GIS UI, outside the application graph. Native accounts owns
// app/sender/nonce/audience binding; this bridge returns only a transient proof.
(() => {
  let library, active;
  function load() {
    if (window.google?.accounts?.id) return Promise.resolve();
    if (!library) library = new Promise((resolve, reject) => {
      const script = document.createElement('script');
      script.src = 'https://accounts.google.com/gsi/client';
      script.async = true; script.crossOrigin = 'anonymous';
      script.onload = () => window.google?.accounts?.id ? resolve() : reject();
      script.onerror = reject; document.head.appendChild(script);
    });
    return library;
  }
  function finish(context, proof, error) {
    if (active !== context) return;
    active = undefined;
    context.dialog?.close(); context.dialog?.remove();
    const token = stringToNewUTF8(proof), reason = stringToNewUTF8(error);
    try { Module._EditorGoogleComplete(context.request, token, reason); }
    finally {
      HEAPU8.fill(0, token, token + proof.length);
      HEAPU8.fill(0, reason, reason + error.length);
      _free(token); _free(reason);
    }
  }
  async function start(client, nonce, request) {
    if (active) finish(active, '', 'cancelled');
    const context = { request }; active = context;
    if (!/^[A-Za-z0-9_.-]+\.apps\.googleusercontent\.com$/.test(client) ||
        typeof nonce !== 'string' || !nonce.length || nonce.length > 256 ||
        !Number.isSafeInteger(request) || request < 1) {
      finish(context, '', 'unavailable'); return false;
    }
    // Keep COOP/COEP and the native WASM workers intact. GIS FedCM uses the
    // browser's own account chooser instead of a cross-window popup channel.
    if (crossOriginIsolated && !('IdentityCredential' in window)) {
      finish(context, '', 'unavailable'); return false;
    }
    const dialog = document.createElement('dialog'); context.dialog = dialog;
    dialog.setAttribute('aria-label', 'Google sign in');
    const holder = document.createElement('div'), cancel = document.createElement('button');
    cancel.textContent = 'Cancel'; cancel.onclick = () => finish(context, '', 'cancelled');
    dialog.oncancel = event => { event.preventDefault(); finish(context, '', 'cancelled'); };
    dialog.appendChild(holder); dialog.appendChild(cancel); document.body.appendChild(dialog); dialog.show();
    try {
      await load(); if (active !== context) return false;
      google.accounts.id.initialize({client_id: client, nonce, auto_select: false,
        use_fedcm_for_button: true, callback: response => {
          if (typeof response.credential !== 'string' || !response.credential.length || response.credential.length > 16384)
            finish(context, '', 'invalid-response');
          else finish(context, response.credential, '');
        }});
      google.accounts.id.renderButton(holder, {type: 'standard', theme: 'outline', size: 'large', text: 'signin_with'});
      return true;
    } catch { finish(context, '', 'unavailable'); return false; }
  }
  window.AppTraverseEditorGoogle = {start, cancel() {
    if (active) finish(active, '', 'cancelled');
  }};
})();
