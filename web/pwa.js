// The Pages builder injects a content-derived build ID in index.html and sw.js.
// A source-directory preview remains a normal website, without a service worker.
export async function initPwa({ version, blocked, confirm, updated = () => {} }) {
  const build = document.querySelector('meta[name="frost-build"]')?.content;
  if (!build || !('serviceWorker' in navigator)) return;
  const $ = id => document.getElementById(id);
  const panel = $('pwa-panel'), status = $('pwa-status'), check = $('pwa-check');
  const update = $('pwa-update'), badge = $('pwa-badge'), install = $('pwa-install');
  if (!panel || !status || !check || !update || !badge || !install) return;
  const sw = navigator.serviceWorker;
  // A per-window, per-app receipt reports success only after the new shell
  // actually loads. Never clear or change the user's preset/model storage.
  const receiptKey = 'frost-update:' + new URL('./', document.baseURI).href;
  try {
    const previous = sessionStorage.getItem(receiptKey);
    sessionStorage.removeItem(receiptKey);
    if (previous && previous !== build) updated();
  } catch { /* Storage may be unavailable; confirmation still works. */ }
  panel.hidden = false;
  $('pwa-version').textContent = version + ' (' + build.slice(0, 12) + ')';
  let reg, prompt, applying = false, confirming = false, checkTask, manual = false;
  let updateTimer, lastCheck = 0, reloading = false, applyingWorker, pendingUpdate;
  // The new shell is already active and this older page only has to reload.
  let reloadReady = false;
  const watched = new WeakSet();
  const delay = ms => new Promise(resolve => setTimeout(resolve, ms));
  const say = message => { status.textContent = message; };
  const controls = () => {
    update.hidden = badge.hidden = !reg?.waiting && !reloadReady;
    update.disabled = applying || confirming;
    check.disabled = !reg || applying || confirming || (manual && !!checkTask);
  };
  const render = () => {
    controls();
    // Do not overwrite progress, a close-other-windows warning during an
    // activation, or a manual check's result with a worker state event.
    if (applying || confirming || checkTask) return;
    if (reg?.waiting || reloadReady) say('Update available. Save your work before reloading.');
    else if (reg?.installing) say('Downloading application files…');
    else if (reg?.active) say('Ready for offline use.');
  };
  const resetApply = () => {
    clearTimeout(updateTimer);
    applying = false; applyingWorker = null;
    document.body.inert = false; controls();
  };
  const reloadApproved = () => {
    if (!applying || reloading) return;
    reloading = true; clearTimeout(updateTimer);
    try { sessionStorage.setItem(receiptKey, build); } catch { /* optional receipt */ }
    location.reload();
  };
  const watch = worker => {
    if (!worker || watched.has(worker)) return;
    watched.add(worker);
    worker.addEventListener('statechange', () => {
      if (worker === applyingWorker) {
        if (worker.state === 'activated') { reloadApproved(); return; }
        if (worker.state === 'redundant') {
          resetApply(); say('Update could not be activated. Check for updates and try again.'); return;
        }
      }
      // The worker's state can change just before registration.waiting is set.
      // Re-read registration slots on the next task instead of inferring them
      // from the event or relying on a subsequent page navigation.
      setTimeout(() => {
        render();
        if (worker.state === 'redundant' && !reg?.waiting && !checkTask && !applying)
          say('Update could not be downloaded. Try again when online.');
      }, 0);
    });
  };
  window.addEventListener('beforeinstallprompt', event => {
    event.preventDefault(); prompt = event; install.hidden = false;
  });
  window.addEventListener('appinstalled', () => { prompt = null; install.hidden = true; });
  install.onclick = async () => {
    if (!prompt) return;
    const event = prompt; prompt = null; install.hidden = true;
    try { await event.prompt(); } catch { say('Use the browser menu to install Frost Studio.'); }
  };
  sw.addEventListener('controllerchange', () => { if (sw.controller === applyingWorker) reloadApproved(); });
  sw.addEventListener('message', event => {
    if (!applying || event.source !== applyingWorker) return;
    if (event.data?.type === 'FROST_UPDATE_CLOSE_OTHERS') {
      resetApply();
      say('Close other Frost tabs and app windows, then try again.');
    }
  });

  const requestApply = async () => {
    const worker = reg?.waiting || null;
    if ((!worker && !reloadReady) || applying || confirming) return;
    if (blocked()) {
      say('Update available. Save your work, finish controller operations, stop audio and disconnect the pedal before updating.'); return;
    }
    confirming = true; controls();
    let approved = false;
    try { approved = await confirm(); }
    catch { say('Could not open the update confirmation. Try Update and reload again.'); }
    finally { confirming = false; controls(); }
    if (!approved) return;
    if (blocked()) {
      say('Update available. Finish your work and disconnect the pedal before updating.'); return;
    }
    if ((reg.waiting || null) !== worker) {
      say('The available update changed. Check for updates again.'); return;
    }
    applying = true; applyingWorker = worker; watch(worker); controls();
    document.body.inert = true;
    if (!worker) { reloadApproved(); return; }
    say('Preparing the application update…');
    updateTimer = setTimeout(() => {
      resetApply(); say('Update did not finish. Save your work and try again.');
    }, 30000);
    try { worker.postMessage({ type: 'FROST_ACTIVATE_UPDATE' }); }
    catch { resetApply(); say('Update could not be started. Try again.'); }
  };

  // The worker remains the authority for whether a complete, hash-verified
  // update is ready. The uncached version marker merely helps distinguish a
  // new deployment still propagating from "up to date".
  const newerBuild = async () => {
    try {
      const url = new URL('version.json', document.baseURI);
      url.searchParams.set('check', Date.now());
      const response = await fetch(url, { cache: 'no-store', signal: AbortSignal.timeout(5000) });
      if (!response.ok) return null;
      const latest = (await response.json()).build;
      return typeof latest === 'string' && /^[a-f0-9]{24}$/.test(latest) && latest !== build ? latest : null;
    } catch { return null; }
  };
  // A page the worker does not control (first visit, hard reload) cannot hold
  // back a new worker: it activates without ever waiting. Its verified cache
  // (named in pwa-worker.js) then shows that a plain reload opens that build.
  const alreadyActive = async latest => {
    if (!latest) return false;
    try {
      const stored = await caches.has('frost-studio:' + reg.scope + ':' + latest);
      return stored && !!reg.active && !reg.installing && !reg.waiting;
    } catch { return false; }
  };
  const updateWorker = async () => {
    // A suspended or offline browser must not leave the manual button grayed
    // out indefinitely. Keep at most one outstanding registration.update().
    if (!pendingUpdate) {
      pendingUpdate = Promise.resolve().then(() => reg.update())
        .finally(() => { pendingUpdate = null; });
    }
    let timer;
    try {
      await Promise.race([pendingUpdate, new Promise((_, reject) => {
        timer = setTimeout(() => reject(new Error('Update check timed out')), 20000);
      })]);
    } finally { clearTimeout(timer); }
  };
  const performCheck = async () => {
    const deadline = Date.now() + 90000;
    let failed = false, dropped = false;
    const published = reg.waiting ? null : await newerBuild();
    for (let attempt = 0; attempt < 6 && Date.now() < deadline; attempt++) {
      if (reg.waiting) break;
      if (await alreadyActive(published)) { reloadReady = true; break; }
      // Never start another background download once a pedal is connected or
      // other work has begun. An explicit check may continue.
      if (!manual && blocked()) break;
      try {
        // If a browser-initiated check already downloaded the worker, join it.
        if (!reg.installing) await updateWorker();
        failed = false;
      } catch { failed = true; }
      const worker = reg.installing;
      watch(worker);
      // update() resolves when the update check completes, not when every
      // application asset has been downloaded and the new worker is waiting.
      // Also allow a short grace for a queued updatefound/statechange event.
      const grace = Date.now() + 500;
      while (!reg.waiting && Date.now() < deadline && (reg.installing || Date.now() < grace)) {
        if (reg.installing) { watch(reg.installing); say('Downloading application files…'); }
        await delay(100);
      }
      dropped = worker?.state === 'redundant';
      failed ||= dropped;
      if (await alreadyActive(published)) { reloadReady = true; break; }
      if (reg.waiting || !published || reg.installing) break;
      if (attempt < 5) { say('New release is publishing. Retrying…'); await delay(attempt === 0 ? 3000 : 10000); }
    }
    controls();
    if (reg.waiting || reloadReady) say('Update available. Save your work before reloading.');
    else if (reg.installing) say('Still downloading application files. The update button will appear when ready.');
    else if (published) say('New release is not ready yet. Keep Frost open or check again shortly.');
    else if (failed && manual) say('Could not check for updates. Check your connection and try again.');
    else if (dropped) say('Update could not be downloaded. Try again when online.');
    else if (manual) say('Application is up to date.');
    else if (reg.active) say('Ready for offline use.');
  };
  const checkNow = async (explicit = false) => {
    if (!reg || applying || confirming || (!explicit && blocked())) return;
    if (explicit) {
      manual = true;
      say(reg.installing ? 'Downloading application files…' : 'Checking for updates…');
    }
    if (checkTask) { controls(); return checkTask; }
    if (!explicit && Date.now() - lastCheck < 15000) return;
    lastCheck = Date.now();
    if (reg.waiting) {
      render(); manual = false;
      if (explicit) await requestApply();
      return;
    }
    checkTask = (async () => {
      try { await performCheck(); }
      catch { if (manual) say('Could not check for updates. Check your connection and try again.'); }
      // Only the explicit Check button can open a confirmation. Background
      // checks advertise availability without interrupting a performance.
      const offer = manual && !document.hidden && !$('view-about')?.hidden;
      checkTask = null; manual = false; controls();
      if (offer && (reg.waiting || reloadReady)) await requestApply();
    })();
    controls(); return checkTask;
  };
  check.onclick = () => checkNow(true);
  update.onclick = requestApply;
  controls(); say('Starting update service…');
  try {
    reg = await sw.register(new URL('sw.js', document.baseURI), { scope: './', updateViaCache: 'none' });
    reg.addEventListener('updatefound', () => { watch(reg.installing); render(); });
    watch(reg.installing); watch(reg.waiting); render();
    document.addEventListener('visibilitychange', () => { if (!document.hidden) checkNow(); });
    window.addEventListener('online', () => { lastCheck = 0; checkNow(); });
    window.addEventListener('focus', () => checkNow());
    setInterval(() => { if (!document.hidden) checkNow(); }, 5 * 60 * 1000);
    // Registration itself may not start a fresh check (especially when
    // opening a long-lived installed application). Check once on startup.
    // Defer until initialization completes so the user can immediately use
    // the About buttons while the automatic check is running.
    setTimeout(() => { if (!document.hidden) checkNow(); }, 0);
  } catch { say('Offline installation is unavailable. Frost Studio still works online.'); }
}
