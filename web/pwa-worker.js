// The Pages builder prefixes BUILD and ASSETS (path, SHA-256 pairs).
// Only the generated, verified app shell is cached. No firmware, user content,
// OAuth callbacks or external API requests are intercepted.
const scope = self.registration.scope;
const prefix = 'frost-studio:' + scope + ':';
const cacheName = prefix + BUILD;
const assets = new Map(ASSETS.map(([path, hash]) => [new URL(path, scope).href, hash]));
const index = new URL('index.html', scope).href;
const hex = bytes => [...new Uint8Array(bytes)].map(n => n.toString(16).padStart(2, '0')).join('');

self.addEventListener('install', event => {
  event.waitUntil((async () => {
    const cache = await caches.open(cacheName);
    try {
      // Bound concurrency, and verify bytes against the staged release. A
      // partially propagated Pages deployment must not replace the last good one.
      const entries = [...assets];
      for (let i = 0; i < entries.length; i += 8) {
        const results = await Promise.allSettled(entries.slice(i, i + 8).map(async ([url, expected]) => {
          const request = new URL(url);
          request.searchParams.set('frost-build', BUILD);
          const response = await fetch(request, { cache: 'reload', redirect: 'error' });
          if (!response.ok || hex(await crypto.subtle.digest('SHA-256', await response.clone().arrayBuffer())) !== expected)
            throw new Error('Incomplete Frost release: ' + url);
          await cache.put(url, response);
        }));
        if (results.some(result => result.status === 'rejected')) throw new Error('Incomplete Frost release');
      }
    } catch (error) {
      await caches.delete(cacheName);
      throw error;
    }
  })());
});

self.addEventListener('activate', event => {
  event.waitUntil((async () => {
    for (const name of await caches.keys()) {
      if (name.startsWith(prefix) && name !== cacheName) await caches.delete(name);
    }
    // Do not claim unrelated/open pages from the first online load.
  })());
});

self.addEventListener('message', event => {
  if (event.data?.type !== 'FROST_ACTIVATE_UPDATE' || !event.source) return;
  event.waitUntil((async () => {
    const windows = (await self.clients.matchAll({ type: 'window', includeUncontrolled: true }))
      .filter(client => client.url.startsWith(scope));
    if (windows.length !== 1 || windows[0].id !== event.source.id) {
      event.source.postMessage({ type: 'FROST_UPDATE_CLOSE_OTHERS' });
      return;
    }
    await self.skipWaiting();
  })());
});

async function readShell(url, request) {
  const cache = await caches.open(cacheName);
  const hit = await cache.match(url);
  if (hit) return hit;
  // Never mix newly published assets into an old shell if a cache entry was
  // evicted. Refuse mismatched bytes rather than silently using them.
  const response = await fetch(request, { cache: 'reload' });
  if (!response.ok || hex(await crypto.subtle.digest('SHA-256', await response.clone().arrayBuffer())) !== assets.get(url))
    return Response.error();
  return response;
}

self.addEventListener('fetch', event => {
  const request = event.request;
  if (request.method !== 'GET' || request.headers.has('range')) return;
  const url = new URL(request.url);
  if (!url.href.startsWith(scope)) return;
  // Only explicitly listed editor pages are cached navigations. Keep
  // matching HTML and assets together until the next release activates.
  if (request.mode === 'navigate') {
    if (url.search) return;
    const page = url.href === scope ? index : url.href;
    if (!page.endsWith('.html') || !assets.has(page)) return;
    event.respondWith(readShell(page, new Request(page)));
    return;
  }
  if (url.search && url.search !== '?v=' + WEB_VERSION) return;
  url.search = '';
  if (!assets.has(url.href)) return;
  event.respondWith(readShell(url.href, request));
});
