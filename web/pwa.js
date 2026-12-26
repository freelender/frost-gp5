// The Pages builder injects a content-derived build ID in index.html and sw.js.
// A source-directory preview remains a normal website, without a service worker.
export async function initPwa({ version, blocked, confirm }) {
  const build = document.querySelector('meta[name="frost-build"]')?.content;
  if (!build || !('serviceWorker' in navigator)) return;
  const $ = id => document.getElementById(id);
  const panel = $('pwa-panel'), status = $('pwa-status'), check = $('pwa-check');
  const update = $('pwa-update'), badge = $('pwa-badge'), install = $('pwa-install');
  if (!panel || !status || !check || !update || !badge || !install) return;
  panel.hidden = false;
  $('pwa-version').textContent = version + ' (' + build.slice(0, 12) + ')';
  let reg, prompt, applying = false, checking = false, updateTimer;
  const resetApply = () => {
    clearTimeout(updateTimer); applying = false; update.disabled = false; document.body.inert = false;
  };
  const say = message => { status.textContent = message; };
  const render = () => {
    const waiting = !!reg?.waiting;
    update.hidden = badge.hidden = !waiting;
    if (waiting) say('Update available. Save your work before reloading.');
    else if (reg?.installing) say('Downloading application files…');
    else if (reg?.active) say('Ready for offline use.');
  };
  const watch = worker => worker?.addEventListener('statechange', () => {
    if (worker.state === 'redundant') {
      if (applying) resetApply();
      if (!reg?.waiting) say('Update could not be downloaded. Try again when online.');
      else render();
    }
    else render();
  });
  window.addEventListener('beforeinstallprompt', event => {
    event.preventDefault(); prompt = event; install.hidden = false;
  });
  window.addEventListener('appinstalled', () => { prompt = null; install.hidden = true; });
  install.onclick = async () => {
    if (!prompt) return;
    const event = prompt; prompt = null; install.hidden = true;
    try { await event.prompt(); } catch { say('Use the browser menu to install Frost Studio.'); }
  };
  navigator.serviceWorker.addEventListener('controllerchange', () => {
    // Do not reload an open performance or another window on first install.
    if (applying) { clearTimeout(updateTimer); location.reload(); }
  });
  navigator.serviceWorker.addEventListener('message', event => {
    if (event.source !== reg?.waiting && event.source !== reg?.active) return;
    if (event.data?.type === 'FROST_UPDATE_CLOSE_OTHERS') {
      resetApply();
      say('Close other Frost tabs and app windows, then try again.');
    }
  });
  const checkNow = async (manual = false) => {
    if (!reg || checking || applying || (!manual && blocked())) return;
    if (reg.waiting) { render(); return; }
    checking = true; check.disabled = true;
    if (manual) say('Checking for updates…');
    try { await reg.update(); render(); if (manual && !reg.waiting && !reg.installing) say('Application is up to date.'); }
    catch { if (manual) say('Could not check for updates. Check your connection and try again.'); }
    finally { checking = false; check.disabled = false; }
  };
  check.onclick = () => checkNow(true);
  update.onclick = async () => {
    if (!reg?.waiting || applying) return;
    if (blocked()) { say('Save your work, finish controller operations, stop audio and disconnect the pedal before updating.'); return; }
    if (!await confirm() || blocked() || !reg.waiting) return;
    applying = true; update.disabled = true; document.body.inert = true;
    say('Preparing the application update…');
    updateTimer = setTimeout(() => { resetApply(); say('Update did not finish. Save your work and reopen Frost Studio.'); }, 30000);
    try { reg.waiting.postMessage({ type: 'FROST_ACTIVATE_UPDATE' }); }
    catch { resetApply(); say('Update could not be started. Try again.'); }
  };
  try {
    reg = await navigator.serviceWorker.register(new URL('sw.js', document.baseURI), { scope: './', updateViaCache: 'none' });
    reg.addEventListener('updatefound', () => { watch(reg.installing); render(); });
    watch(reg.installing); watch(reg.waiting); render();
    document.addEventListener('visibilitychange', () => { if (!document.hidden) checkNow(); });
    window.addEventListener('online', () => checkNow());
    window.addEventListener('focus', () => checkNow());
    setInterval(() => { if (!document.hidden) checkNow(); }, 5 * 60 * 1000);
  } catch { say('Offline installation is unavailable. Frost Studio still works online.'); }
}
