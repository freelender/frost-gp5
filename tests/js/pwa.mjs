// Test the published shell worker with synthetic caches, network and clients.
// No physical pedal, browser storage or external service is accessed.
import assert from 'node:assert/strict';
import { readFile, writeFile, mkdtemp, rm, cp } from 'node:fs/promises';
import { createHash, webcrypto } from 'node:crypto';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
import vm from 'node:vm';
import { preparePages, stagePwa } from '../../tools/prepare_pages.mjs';

const temp = await mkdtemp(path.join(tmpdir(), 'frost-pwa-test-'));
const hash = b => createHash('sha256').update(b).digest('hex');
const scope = 'https://example.test/frost-gp5/';
try {
  const a = path.join(temp, 'a'), b = path.join(temp, 'b'), c = path.join(temp, 'c');
  const first = await preparePages({ out: a });
  const same = await preparePages({ out: b });
  assert.equal(first.web.build, same.web.build, 'identical editor must not trigger phantom update');
  await cp(new URL('../../web/', import.meta.url), c, { recursive: true });
  await writeFile(path.join(c, 'style.css'), (await readFile(path.join(c, 'style.css'), 'utf8')) + '\n/* fictional update */\n');
  const changed = await stagePwa(c);
  assert.equal(changed.version, first.web.version);
  assert.notEqual(changed.build, first.web.build, 'different code must update even at same source version');
  const html = await readFile(path.join(a, 'index.html'), 'utf8');
  assert.ok(html.includes('name="frost-build" content="' + first.web.build + '"'));
  assert.ok(html.includes('app.js?v=' + first.web.version + '-' + first.web.build));
  const manifest = JSON.parse(await readFile(path.join(a, 'manifest.webmanifest'), 'utf8'));
  assert.equal(manifest.scope, './'); assert.equal(manifest.start_url, './'); assert.equal(manifest.display, 'standalone');
  // Manifest IDs resolve relative to the start URL's ORIGIN, not the app's
  // directory. "./" collides with other apps sharing a GitHub Pages origin.
  const manifestUrl = new URL('manifest.webmanifest', scope);
  const start = new URL(manifest.start_url, manifestUrl);
  const identity = new URL(manifest.id, start.origin);
  const otherAppStart = new URL('/Fuel-and-Flow/', start.origin);
  const otherIdentity = new URL('./', otherAppStart.origin);
  assert.equal(identity.href, scope, 'dedicated Frost installed-app identity');
  assert.notEqual(identity.href, otherIdentity.href, 'must not replace a same-origin sibling app');
  assert.ok(html.includes('manifest.webmanifest?v=' + first.web.version + '-' + first.web.build), 'manifest shares release fingerprint');

  for (const icon of manifest.icons) {
    const bytes = await readFile(path.join(a, icon.src));
    const size = parseInt(icon.sizes);
    assert.equal(bytes.readUInt32BE(16), size); assert.equal(bytes.readUInt32BE(20), size);
  }
  const cachesData = new Map();
  const caches = {
    async open(name) {
      if (!cachesData.has(name)) cachesData.set(name, new Map());
      const data = cachesData.get(name);
      return { put: async (k, r) => data.set(k, r.clone()), match: async k => data.get(k)?.clone() };
    },
    keys: async () => [...cachesData.keys()],
    delete: async name => cachesData.delete(name)
  };
  await caches.open('other-app:do-not-delete');
  let directory = a, offline = false, invalid = false, network = [], windows = [], activations = 0;
  const fetch = async input => {
    const url = new URL(input.url ?? input);
    network.push(url.pathname);
    if (offline) throw new Error('Offline');
    const file = url.pathname.slice(new URL(scope).pathname.length);
    const bytes = await readFile(path.join(directory, file));
    return new Response(invalid && file === 'app.js' ? 'corrupted' : bytes);
  };
  async function loadWorker(dir) {
    const listeners = {};
    const self = {
      registration: { scope }, clients: { matchAll: async () => windows },
      addEventListener: (type, fn) => { listeners[type] = fn; },
      skipWaiting: async () => { activations++; }
    };
    vm.runInNewContext(await readFile(path.join(dir, 'sw.js'), 'utf8'), { self, caches, fetch, crypto: webcrypto, URL, Request, Response });
    const fire = (type, fields = {}) => {
      let promise;
      listeners[type]({ ...fields, waitUntil: p => { promise = p; }, respondWith: p => { promise = p; } });
      return promise;
    };
    return fire;
  }
  const old = await loadWorker(a);
  await old('install');
  assert.equal(activations, 0, 'new worker must wait');
  const firstCache = (await caches.keys()).find(k => k.includes(first.web.build));
  assert.ok(firstCache);
  assert.ok(!network.some(p => p.includes('/firmware/') || p.endsWith('tone3000_callback.js')));
  // Exact bytes and all versioned resources are in the cache, not only index.
  const entries = cachesData.get(firstCache);
  assert.ok(entries.size > 100);
  for (const [url, response] of entries) {
    const file = new URL(url).pathname.slice(new URL(scope).pathname.length);
    assert.equal(hash(await response.clone().arrayBuffer().then(Buffer.from)), hash(await readFile(path.join(a, file))));
  }
  const req = (suffix, mode = 'cors', method = 'GET') => ({
    url: scope + suffix, method, mode, headers: new Headers()
  });
  offline = true;
  // The editor's own addresses (#live, #presets...) are the same page: request.url keeps the # part.
  for (const page of ['', '#live', '#presets', 'index.html#about']) {
    const reply = old('fetch', { request: req(page, 'navigate') });
    assert.ok(reply, 'worker answers ' + (page || 'the start address'));
    assert.equal(await (await reply).text(), html);
  }
  assert.ok((await old('fetch', { request: req('app.js?v=' + first.web.version + '-' + first.web.build) })).ok);
  assert.ok((await old('fetch', { request: req('effects-48k.json') })).ok);
  // A cold offline skin switch must use the same fingerprint as the cached
  // shell, including dynamically generated knob, switch and enclosure URLs.
  const query = '?v=' + first.web.version + '-' + first.web.build;
  const C = await import(pathToFileURL(path.join(a, 'color.js')).href + query);
  const { isGraphicEq } = await import(pathToFileURL(path.join(a, 'gear.js')).href + query);
  const { effects, colors } = JSON.parse(await readFile(path.join(a, 'effects.json'), 'utf8'));
  const artwork = new Set();
  const collect = markup => {
    for (const m of markup.matchAll(/(?:src|href)="(gear\/[^"]+\.webp[^"]*)"/g)) artwork.add(m[1]);
  };
  try {
    for (const palette of ['poster', 'dark']) {
      globalThis.document = { documentElement: { dataset: { gear: 'color', palette } } };
      collect(C.colorKnobHtml());
      for (const eff of Object.values(effects)) {
        collect(C.colorPedal(eff, colors[eff.category], true, false, C.colorLayout(eff, isGraphicEq(eff))));
      }
    }
  } finally { delete globalThis.document; }
  const poster = await readFile(path.join(a, 'color-poster.css'), 'utf8');
  for (const m of poster.matchAll(/url\("(gear\/poster-board\.webp[^"]*)"\)/g)) artwork.add(m[1]);
  assert.ok(artwork.size > 40, 'covers both skin enclosures, knobs and switches');
  assert.ok(artwork.has('gear/poster-board.webp' + query));
  assert.ok(artwork.has('gear/color/knob-base.webp' + query));
  assert.ok([...artwork].some(url => url.startsWith('gear/color/dark/')));
  const beforeArtwork = network.length;
  for (const url of artwork) {
    assert.equal(new URL(url, scope).search, query, 'exact staged version: ' + url);
    const reply = old('fetch', { request: req(url) });
    assert.ok(reply, 'worker intercepted: ' + url);
    assert.ok((await reply).ok, 'cached artwork: ' + url);
  }
  assert.equal(network.length, beforeArtwork, 'offline artwork never goes to the network');
  for (const request of [req('firmware/manifest.json'), req('firmware/Frost_GP5_test.bin'),
    req('tone3000_callback.html', 'navigate'), req('version.json'), req('app.js?v=unexpected'),
    req('app.js', 'cors', 'POST'), { ...req('app.js'), url: 'https://another.test/app.js' }])
    assert.equal(old('fetch', { request }), undefined, 'do not intercept ' + request.url);
  offline = false; directory = c; invalid = true;
  const next = await loadWorker(c);
  await assert.rejects(next('install'), /Incomplete Frost release/);
  assert.ok(cachesData.has(firstCache));
  assert.equal(cachesData.size, 2, 'failed install must remove only incomplete cache');
  invalid = false; await next('install');
  assert.equal(cachesData.size, 3);
  let message;
  const source = { id: 'one', url: scope, postMessage: value => { message = value; } };
  windows = [source, { id: 'two', url: scope + '#firmware' }];
  await next('message', { data: { type: 'FROST_ACTIVATE_UPDATE' }, source });
  assert.equal(message.type, 'FROST_UPDATE_CLOSE_OTHERS'); assert.equal(activations, 0);
  windows = [source]; await next('message', { data: { type: 'FROST_ACTIVATE_UPDATE' }, source });
  assert.equal(activations, 1);
  await next('activate');
  assert.ok(cachesData.has('other-app:do-not-delete')); assert.ok(!cachesData.has(firstCache));
  // The old coherent navigation remains in the OLD cache until activation;
  // for an evicted entry, mismatched bytes fail safe instead.
  entries.delete(scope + 'style.css');
  // Test against a fresh currently-active cache, simulating partial server content.
  const nextCache = (await caches.keys()).find(k => k.includes(changed.build));
  cachesData.get(nextCache).delete(scope + 'style.css');
  directory = a;
  assert.equal((await next('fetch', { request: req('style.css') })).type, 'error');
  console.log('PWA version fingerprint, offline shell, verified install, network-only firmware and multi-window activation passed');
} finally { await rm(temp, { recursive: true, force: true }); }

// UI lifecycle: a new installation or a different tab must never reload this
// session. Only an explicitly approved update may activate; a busy editor
// and firmware confirmation both use the app's blocked callback.
const element = () => ({ hidden: true, disabled: false, textContent: '', onclick: null });
const elements = new Map();
const byId = id => {
  if (!elements.has(id)) elements.set(id, element());
  return elements.get(id);
};
const swEvents = {}, docEvents = {}, winEvents = {};
const watcher = () => {
  const listeners = new Map();
  return { state: 'installed', addEventListener(name, fn) { listeners.set(name, fn); },
    change(state) { this.state = state; listeners.get('statechange')?.(); },
    fire(name) { listeners.get(name)?.(); } };
};
let reloads = 0, updates = 0, blocked = true, confirms = 0, sent = 0, accept = true;
const registration = { ...watcher(), active: watcher(), waiting: null, installing: null,
  update: async () => { updates++; } };
Object.defineProperty(globalThis, 'navigator', { configurable: true, value: {
  serviceWorker: { addEventListener: (name, fn) => { swEvents[name] = fn; },
    register: async (url, opts) => {
      assert.equal(url.href, scope + 'sw.js'); assert.equal(opts.updateViaCache, 'none');
      return registration;
    } }
}});
Object.assign(globalThis, {
  document: { baseURI: scope, querySelector: () => ({ content: '123456789abc' }),
    getElementById: byId, body: { inert: false }, addEventListener: (name, fn) => { docEvents[name] = fn; } },
  window: { addEventListener: (name, fn) => { winEvents[name] = fn; } },
  location: { reload: () => { reloads++; } },
  setInterval: () => 0,
  fetch: async () => new Response(JSON.stringify({build: '123456789abc'}))
});
const { initPwa } = await import('../../web/pwa.js');
const { controllerHasWork } = await import('../../web/controller_view.js');
const controller = { dirty: false, busy: false };
await initPwa({ version: '1.21.25', blocked: () => blocked || controllerHasWork(controller), confirm: async () => { confirms++; return accept; } });
byId('view-about').hidden = false;
assert.equal(byId('pwa-badge').hidden, true);
swEvents.controllerchange(); assert.equal(reloads, 0);
await byId('pwa-check').onclick();
assert.equal(updates, 1); assert.match(byId('pwa-status').textContent, /up to date/);
const waiting = { ...watcher(), postMessage: data => { assert.equal(data.type, 'FROST_ACTIVATE_UPDATE'); sent++; } };
registration.waiting = waiting;
await byId('pwa-check').onclick();
assert.equal(byId('pwa-badge').hidden, false);
await byId('pwa-update').onclick();
assert.equal(sent, 0); assert.equal(confirms, 0);
blocked = false;
controller.dirty = true;
await byId('pwa-update').onclick();
assert.equal(sent, 0); assert.equal(confirms, 0);
controller.dirty = false; controller.busy = true;
await byId('pwa-update').onclick();
assert.equal(sent, 0); assert.equal(confirms, 0);
controller.busy = false;
// update() resolves immediately, but registration.waiting is populated only
// after the installer completes (even after the installed event fires).
registration.waiting = null;
const delayed = { ...watcher(), state: 'installing', postMessage: waiting.postMessage };
registration.update = async () => {
  updates++; registration.installing = delayed; registration.fire('updatefound');
  setTimeout(() => {
    delayed.change('installed');
    setTimeout(() => { registration.installing = null; registration.waiting = delayed; }, 30);
  }, 30);
};
accept = false;
await byId('pwa-check').onclick();
assert.equal(confirms, 1, 'manual check opens the confirmation after download, without reloading');
assert.equal(sent, 0, 'cancel does not activate'); assert.equal(reloads, 0);
assert.equal(byId('pwa-update').hidden, false);
assert.equal(byId('pwa-check').disabled, false);
await byId('pwa-check').onclick();
assert.equal(confirms, 2, 'manual recheck of waiting worker opens confirmation immediately');
assert.equal(sent, 0);
// A background check may detect the same update, but must never open a
// modal without an explicit manual request. A manual check joins an
// already running check and still requests approval exactly once.
registration.waiting = null;
winEvents.online();
await new Promise(resolve => setTimeout(resolve, 650));
assert.equal(confirms, 2, 'background check must not interrupt');
assert.equal(byId('pwa-badge').hidden, false);
registration.waiting = null;
winEvents.online();
await byId('pwa-check').onclick();
assert.equal(confirms, 3, 'manual request joins the background check');
assert.equal(sent, 0);
accept = true;
await byId('pwa-update').onclick();
assert.equal(sent, 1); assert.equal(document.body.inert, true);
swEvents.message({ source: delayed, data: { type: 'FROST_UPDATE_CLOSE_OTHERS' } });
assert.equal(document.body.inert, false); assert.equal(reloads, 0);
swEvents.controllerchange(); assert.equal(reloads, 0);
// A worker can activate without a controllerchange (an uncontrolled first
// page); the explicitly approved worker's activated state is also enough.
await byId('pwa-update').onclick(); delayed.change('activated'); swEvents.controllerchange();
assert.equal(reloads, 1, 'approved activation reloads exactly once');
console.log('PWA UI: no phantom update, explicit update only, blocked editor and multi-tab warning passed');

// Further update situations, each with its own page and a clock that skips
// the waits, so the retry loop runs in full without real delays.
const OLD = 'a'.repeat(24), NEW = 'b'.repeat(24);
const settle = () => new Promise(resolve => setImmediate(resolve));
async function openPage({ update = async () => {}, published = OLD, stored = [], isBlocked = () => false }) {
  elements.clear(); byId('view-about').hidden = false; document.hidden = false;
  document.body.inert = false;
  document.querySelector = () => ({ content: OLD });
  const page = { confirms: 0, reloads: 0, updated: 0, accept: true, stored: new Set(stored), session: new Map() };
  globalThis.fetch = async () => { if (!published) throw new TypeError('Offline'); return new Response(JSON.stringify({ build: published })); };
  Object.defineProperty(globalThis, 'caches', { configurable: true, value: { has: async name => page.stored.has(name) } });
  Object.defineProperty(globalThis, 'sessionStorage', { configurable: true, value: {
    getItem: key => page.session.get(key) ?? null, setItem: (key, value) => page.session.set(key, value),
    removeItem: key => page.session.delete(key) } });
  location.reload = () => { page.reloads++; };
  const reg = page.reg = { ...watcher(), scope, active: watcher(), waiting: null, installing: null, update: () => update(page) };
  navigator.serviceWorker.register = async () => reg;
  page.start = () => initPwa({ version: 'test', blocked: isBlocked, updated: () => { page.updated++; },
    confirm: async () => { page.confirms++; return page.accept; } });
  await page.start();
  return page;
}
const status = () => byId('pwa-status').textContent;
const cacheOf = build => 'frost-studio:' + scope + ':' + build;
const realTimeout = globalThis.setTimeout, realNow = Date.now;
let skipped = 0;
Date.now = () => realNow() + skipped;
globalThis.setTimeout = (fn, ms = 0) => realTimeout(() => { skipped += ms; fn(); }, 0);
const finish = async done => { for (let i = 0; i < 2000 && !done(); i++) await new Promise(resolve => realTimeout(resolve, 1)); assert.ok(done()); };
try {
  // No page holds the old worker, so the new one activates without waiting.
  let installs = 0;
  let page = await openPage({ published: NEW, update: async p => { installs++; p.stored.add(cacheOf(NEW)); } });
  await finish(() => !byId('pwa-badge').hidden);
  assert.equal(page.confirms, 0, 'a background check only advertises the reload');
  assert.match(status(), /Update available/);
  page.accept = false; await byId('pwa-check').onclick();
  assert.equal(page.confirms, 1); assert.equal(page.reloads, 0, 'cancel does not reload');
  assert.equal(installs, 1, 'nothing left to download or retry');
  page.accept = true; await byId('pwa-check').onclick();
  assert.equal(page.reloads, 1, 'approved reload opens the active build');
  document.querySelector = () => ({ content: NEW }); await page.start();
  assert.equal(page.updated, 1, 'the new shell reports success');
  await settle();

  // A failed background download is not repeated once a pedal is connected.
  let attempts = 0, busy = false;
  const failing = async p => {
    attempts++; const worker = { ...watcher(), state: 'installing' }; p.reg.installing = worker;
    realTimeout(() => { p.reg.installing = null; worker.change('redundant'); }, 1);
  };
  page = await openPage({ published: NEW, isBlocked: () => busy, update: async p => { await failing(p); busy = true; } });
  await finish(() => /not ready yet/.test(status()));
  assert.equal(attempts, 1, 'no new download after work begins');
  await byId('pwa-check').onclick();
  assert.equal(attempts, 7, 'an explicit check still retries');

  // Offline: a background check keeps the ready message, an explicit one reports.
  let checks = 0;
  page = await openPage({ published: null, update: async () => { checks++; throw new TypeError('Offline'); } });
  await finish(() => checks === 1); for (let i = 0; i < 50; i++) await new Promise(resolve => realTimeout(resolve, 1));
  await finish(() => status() === 'Ready for offline use.');
  await byId('pwa-check').onclick();
  assert.match(status(), /Could not check for updates/);
} finally { globalThis.setTimeout = realTimeout; Date.now = realNow; }
console.log('PWA UI: active update offered as a reload, background retries stop for work, quiet offline start passed');
