// The Effect usage page: what everyone who shares anonymous usage reports (telemetry.js) runs: how many people,
// which firmware version, and which effects their presets use. Read when the page is first opened.
import { TELEMETRY_URL, COUNTER, COLLECTOR, readCounts, readSummary } from './telemetry.js?v=1.18.19';

const el = (tag, text, cls) => { const e = document.createElement(tag); if (text != null) e.textContent = text; if (cls) e.className = cls; return e; };
/** A table; with max, a last column of bars sized by the second column. */
function table(head, rows, max, label) {
  const t = el('table', null, 'cvtable'); if (label) t.setAttribute('aria-label', label);
  const h = t.createTHead().insertRow();
  head.forEach((x, i) => h.appendChild(el('th', x, i ? 'n' : '')));
  if (max) { const th = el('th'); th.setAttribute('aria-hidden', 'true'); h.appendChild(th); }
  const body = t.createTBody();
  for (const r of rows) {
    const tr = body.insertRow();
    r.forEach((x, i) => { const c = tr.insertCell(); c.textContent = x == null ? '?' : String(x); if (i) c.className = 'n'; });
    if (max) { const c = tr.insertCell(), b = el('i', null, 'cvbar'); c.className = 'cvbarcell'; c.setAttribute('aria-hidden', 'true'); b.style.width = (100 * (r[1] || 0) / max) + '%'; c.appendChild(b); }
  }
  return t;
}

export class CommunityView {
  /** root: the page's container. catalog: () => effects.json (live.js loadCatalog), for the effect names. */
  constructor(root, { catalog, url = TELEMETRY_URL } = {}) {
    this.root = root; this.catalog = catalog; this.url = url; this.loaded = false; this.busy = false;
    root.replaceChildren();
    this.bar = el('div', null, 'cvbar-row');
    this.reload = el('button', 'Load again', 'btn ghost small'); this.reload.type = 'button'; this.reload.hidden = true;
    this.reload.onclick = () => this.load();
    this.status = el('p', '', 'muted cvstatus'); this.status.setAttribute('role', 'status');
    this.bar.append(this.status, this.reload);
    this.out = el('div', null, 'cvout');
    root.append(this.bar, this.out);
    if (!COLLECTOR.test(url) && !COUNTER.test(url)) this.status.textContent = 'Usage sharing is not set up on this website.';
  }
  /** The page was opened: read the counts the first time. */
  open() { if (!this.loaded && !this.busy) this.load(); }
  async load() {
    if (this.busy || (!COLLECTOR.test(this.url) && !COUNTER.test(this.url))) return;
    this.busy = true; this.reload.hidden = true; this.status.textContent = 'Loading…';
    try {
      const catalog = await this.catalog();
      // the collector answers at once; the public counters one by one (about 230 reads, a few minutes)
      const c = COLLECTOR.test(this.url) ? await readSummary(catalog, { url: this.url })
        : await readCounts(catalog, { url: this.url, progress: (i, n) => { this.status.textContent = `Loading… ${Math.round(100 * i / n)}%`; } });
      this.render(c); this.loaded = true;
      this.status.textContent = c.unread ? `${c.unread} counts could not be read (the service was busy): they show ?. Load again in a minute.` : '';
    } catch (e) { this.status.textContent = 'Could not load the counts: ' + (e.message || e); }
    this.busy = false; this.reload.hidden = false;
  }
  render(c) {
    const used = c.effects.filter(e => e.presets !== 0);
    const people = el('section', null, 'cvcard cvpeople');
    people.append(el('h2', 'People sharing'), el('p', c.people == null ? '?' : String(c.people), 'cvbig'),
      el('p', c.active30 != null ? `${c.active30} active in the last 30 days` : 'Each browser counts once.', 'muted'));
    const fw = el('section', null, 'cvcard cvfirmware');
    fw.append(el('h2', 'Firmware version'), c.firmware.length ? table(['Version', 'People'], c.firmware, Math.max(1, ...c.firmware.map(r => r[1])), 'Firmware version') : el('p', 'No reports yet.', 'muted'));
    const fx = el('section', null, 'cvcard cveffects');
    fx.append(el('h2', 'Effects in their presets'),
      used.length ? table(['Effect', 'People', 'Switched on'], used.map(e => [e.name, e.presets, e.on]), Math.max(1, ...used.map(e => e.presets || 0)), 'Effects in their presets') : el('p', 'No reports yet.', 'muted'));
    this.out.replaceChildren(people, fw, fx);
  }
}
