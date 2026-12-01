// Live effect editing (firmware/controller/live_host.h, 7E 14..18; 7E 1F order and
// 7E 20 save in slot_editor.h): the pedal's
// editor does the work, so the pedal screen, SAVE and the DSP stay in sync.
// effects.json is generated from the firmware catalog (tools/export_effects.py).
import { gearKind, gearChip, gearSvg, cabSvg, knobSvg, toggleSvg, gearShape, niceName } from './gear.js?v=1.12.0';
import { keepName } from './i18n.js?v=1.12.0';
/** "SQUASH on" (Studio: "Squash on"; short codes such as NR or DST stay as they are). */
const stateText = (eff, on) => `${eff.short.length > 3 ? niceName(eff.short) : eff.short} ${on ? 'on' : 'off'}`;
const EMPTY = 255;
let catalog = null;
export async function loadCatalog() {
  if (!catalog) catalog = await (await fetch('effects.json', { cache: 'no-cache' })).json();
  return catalog;
}
const i16 = (b, o) => { const v = b[o] | (b[o + 1] << 8); return v & 0x8000 ? v - 0x10000 : v; };

export class LiveChain {
  /** ask(payload) -> reply payload or null (pedal.js MidiPedal.ask). */
  constructor(ask) { this.ask = ask; this.revision = null; }
  async chain() {
    const r = await this.ask([0x7e, 0x18]);
    if (!r || r.length < 26) return null;
    const rev = (r[21] | (r[22] << 8) | (r[23] << 16) | (r[24] << 24)) >>> 0;
    // beta.12: r[26] counts chains the pedal refused, r[27] says why (1 CHAIN TOO BIG, 2 DSP LIMIT).
    return { ready: !!r[2], types: [...r.slice(3, 9)], order: [...r.slice(9, 15)], enabled: [...r.slice(15, 21)], revision: rev, editable: !!r[25],
      refusals: r.length >= 28 ? r[26] : null, refused: r.length >= 28 ? r[27] : 0 };
  }
  async slot(s) {
    const r = await this.ask([0x7e, 0x14, s]);
    if (!r || r.length < 24) return null;
    const count = r[7], values = []; for (let i = 0; i < count; i++) values.push(i16(r, 8 + 2 * i));
    return { type: r[4], enabled: !!r[5], position: r[6], values };
  }
  async setParam(s, p, v) { const r = await this.ask([0x7e, 0x15, s, p, v & 255, (v >> 8) & 255]); return !!(r && r[2]); }
  async setEnabled(s, on) { const r = await this.ask([0x7e, 0x16, s, on ? 1 : 0]); return !!(r && r[2]); }
  /** Replace block `s`. The pedal rebuilds the block and reports not-ready for a moment (about 100-300 ms, measured on a
   *  GP-5): parameter and switch writes sent in that window are refused, so this resolves only once it is ready again. */
  async setType(s, type, { timeout = 3000, delay = ms => new Promise(r => setTimeout(r, ms)) } = {}) {
    const r = await this.ask([0x7e, 0x17, s, type]);
    if (!(r && r[2])) return false;
    for (const until = Date.now() + timeout; Date.now() < until;) {
      const c = await this.chain();
      if (c?.ready) return true;
      await delay(40);
    }
    return false;
  }
  /** order[position] = slot, a permutation of 0..5 (7E 1F; Frost 32p or later). */
  async setOrder(order) { const r = await this.ask([0x7e, 0x1f, ...order]); return !!(r && r.length === 3 && r[2] === 1); }
  /** Save the live sound as preset `index` (0..59) named `name` (7E 20, the pedal's PRESETS -> SAVE). */
  async savePreset(index, name, { timeout = 20000, delay = ms => new Promise(r => setTimeout(r, ms)) } = {}) {
    if (!Number.isInteger(index) || index < 0 || index >= 60) throw new Error('Preset must be 1–60.');
    const label = [...new TextEncoder().encode((name || '').replace(/[^ -~]/g, '?').slice(0, 16))];
    const r = await this.ask([0x7e, 0x20, index, ...label]);
    if (!r) throw new Error('Saving from the website needs a newer Frost firmware. Save on the pedal: PRESETS → SAVE.');
    if (r[2] !== 1) throw new Error('The pedal is busy and did not start saving. Finish the current operation and try again.');
    const until = Date.now() + timeout;
    do {
      await delay(150);
      const s = await this.ask([0x7e, 0x20]);
      if (s && s.length >= 6 && s[2] === 1 && !s[3]) {
        if (s[4]) throw new Error(s[6] === 5 ? 'The pedal could not write the preset to its storage (storage busy or full). Try again in a moment.'
          : 'The pedal could not read the current sound back to save it (the sound kept changing). Try again in a moment.');
        return true;
      }
    } while (Date.now() < until);
    throw new Error('Saving did not finish. Read the presets again to check the result.');
  }
  async presetStatus() {
    const r = await this.ask([0x7e, 0x1c]);
    if (!r || r.length !== 10 || r[2] !== 1) return null;
    return { current: r[3], queued: r[4], busy: !!r[5], error: r[6], bypass: !!r[7], volume: r[8], ready: !!r[9] };
  }
  async loadPreset(index, { timeout = 15000, delay = ms => new Promise(r => setTimeout(r, ms)) } = {}) {
    if (!Number.isInteger(index) || index < 0 || index >= 60) throw new Error('Preset must be 1–60.');
    if (!await this.presetStatus()) throw new Error('Patch loading needs Frost 0.1.0-beta.2 or newer.');
    // A recall is sent once. Poll completion; never repeat a timed-out load.
    const r = await this.ask([0x7e, 0x1d, index]);
    if (!r || r[2] !== 1) throw new Error('The pedal did not accept the preset. Reconnect and read its current sound.');
    const until = Date.now() + timeout;
    do {
      const s = await this.presetStatus();
      if (!s) throw new Error('Lost contact during preset loading. Reconnect to check the current sound.');
      if (s.queued === 255 && !s.busy) {
        if (s.error === 3) throw new Error('The pedal refused this preset: together its effects would overload the audio processor (DSP LIMIT). Replace a heavy effect (OCTAVE, NAM capture, a high-gain amp head, a reverb) and save it again.');
        if (s.error === 2) throw new Error('The pedal refused this preset: its effects do not fit together in the effect memory of the pedal. Replace one of the larger effects (NAM capture, OBSESS, OCTAVE, amp head, ENVWAH, MOUSE) and save it again.');
        if (s.error) throw new Error('Preset loading failed on the pedal.');
        if (s.current === index && s.ready) return s;
        if (s.current !== index) throw new Error('Another controller changed the preset. Read the pedal again.');
      }
      await delay(100);
    } while (Date.now() < until);
    throw new Error('The pedal is still busy. Exit the tuner or finish the current operation, then read it again.');
  }
  async cab(s) {
    const r=await this.ask([0x7e,0x19,s]);
    if(!r || r.length!==25 || !r[2])return null;
    return {number:r[4],busy:!!r[5],error:!!r[6],exists:!!r[7],override:!!r[24],name:new TextDecoder().decode(r.slice(8,24)).replace(/\0.*$/s,'')};
  }
  async setCab(s,cab) { if(!Number.isInteger(cab) || cab<0 || cab>63)return false;const r=await this.ask([0x7e,0x1a,s,cab]);return !!(r && r[2]); }
  async hasCabControl() { const r=await this.ask([0x7e,0x19,255]);return !!(r && r.length===3 && r[0]===0x7e && r[1]===0x19); }
}

export function formatValue(p, v) {
  if (p.labels) return p.labels[v - p.min] ?? String(v);
  const x = v / p.scale, digits = p.scale >= 100 ? 2 : p.scale >= 10 ? 1 : 0;
  return x.toFixed(digits) + (p.unit ? ' ' + p.unit.toLowerCase().replace('db', 'dB').replace('hz', 'Hz').replace('ms', 'ms') : '');
}

/** Short value for the little knobs on a pedal: 0.8, 200, 12k, -3 (the unit and the full value stay in the title/aria). */
export function compactValue(p, v) {
  if (p.labels) return p.labels[v - p.min] ?? String(v);
  let x = v / p.scale; const hz = /^hz$/i.test(p.unit || '');
  if (hz && Math.abs(x) >= 1000) return `${+(x / 1000).toFixed(Math.abs(x) >= 10000 ? 0 : 1)}k`;
  const a = Math.abs(x);
  return String(a >= 100 ? Math.round(x) : +x.toFixed(a >= 10 ? 1 : 2));
}

const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; };

/**
 * The live editor: a six-block chain strip and an inspector for the selected
 * slot, kept in sync with the pedal by polling 7E 18 / 7E 14.
 * ui: { state(text), edited(), refused(text), lost(), limit(kind), changed(chain) }
 * limit(1 | 2): the pedal refused a chain (CHAIN TOO BIG / DSP LIMIT), as its popup.
 */
export class LiveView extends EventTarget {
  constructor(strip, inspector, ui) {
    super();
    Object.assign(this, { strip, inspector, ui, live: null, timer: null, busy: false, paused: false, misses: 0, selected: null, inspType: null, pending: new Map(), vals: {}, hist: { undo: [], redo: [] } });
    strip.addEventListener('keydown', e => this.key(e));
    try { this.buildStage(); } catch { /* no page around it (tests) */ }
    // Ctrl+Z / Ctrl+Shift+Z / Ctrl+Y anywhere on the page (text fields keep their own undo).
    if (typeof document !== 'undefined' && document.addEventListener) document.addEventListener('keydown', e => this.histKey(e));
    // A skin change redraws the board (the Studio skin has its own gear art and Title Case names).
    if (typeof document !== 'undefined' && document.addEventListener) document.addEventListener('skinchange', () => { if (this.live && this.chainState) this.render(this.chainState); });
    this.fxCategory = -1; this.fxPage = 0;
    this.fxSearch = document.getElementById('fx-search');
    this.fxResults = document.getElementById('fx-results');
    this.fxSearch.addEventListener('input', () => { this.fxPage = 0; this.renderLibrary(); });
    // The library is a dialog over the rig, shown a page at a time (no scrolling list).
    this.fxDialog = document.getElementById('fx-dialog');
    const on = (id, fn) => { const b = document.getElementById(id); if (b) b.onclick = fn; };
    on('fx-close', () => this.closeLibrary());
    on('fx-prev', () => { this.fxPage--; this.renderLibrary(); });
    on('fx-next', () => { this.fxPage++; this.renderLibrary(); });
    // The chain is sized to the space it has: every block fits, whatever the window.
    if (typeof ResizeObserver === 'function' && strip.parentElement) new ResizeObserver(() => { this.layoutChain(); if (this.fxDialog?.open) this.renderLibrary(); }).observe(strip.parentElement);
  }
  openLibrary() {
    if (!this.fxDialog) { this.fxSearch.focus(); return; }
    if (!this.fxDialog.open) this.fxDialog.showModal();
    this.fxPage = 0; this.renderLibrary(); this.fxSearch.focus();
  }
  closeLibrary() { if (this.fxDialog?.open) this.fxDialog.close(); }
  /** The rig stage: an overview strip of the whole chain on top, the selected group's board under it. */
  buildStage() {
    const strip = this.strip, signal = strip.parentElement;
    if (!signal?.classList || signal.querySelector?.(':scope > .groupboard')) return;
    const ov = el('div', 'overview'); ov.setAttribute('role', 'group'); ov.setAttribute('aria-label', 'Signal chain overview');
    const ends = [...signal.querySelectorAll(':scope > .chainend')], inEnd = ends.find(e => e.classList.contains('chainin')), outEnd = ends.find(e => e.classList.contains('chainout'));
    this.ovGroups = el('div', 'ovgroups');
    if (inEnd) ov.append(inEnd);
    ov.append(this.ovGroups);
    if (outEnd) ov.append(outEnd);
    const board = el('div', 'groupboard'), head = el('div', 'boardhead'), floor = el('div', 'boardstage');
    this.boardHead = head; this.boardStage = floor;
    floor.append(strip); board.append(head, floor);
    signal.replaceChildren(ov, board);
    // The undo/redo/Compare/Save tools sit on the title line, beside the preset switcher.
    const bar = document.querySelector('#view-live .editor-heading .headingbuttons');
    for (const id of ['edit-tools', 'savebox']) { const t = document.getElementById(id); if (bar && t && t.parentElement !== bar) bar.append(t); }
  }
  /** Blocks in the board, sized from the room in it: pedals, wide amp heads and cabinets keep their proportions. */
  layoutChain() {
    const strip = this.strip, row = strip.parentElement, blocks = [...strip.children].filter(b => !b.hidden);
    if (!row || !blocks.length || !row.getBoundingClientRect) return;
    const st = typeof getComputedStyle === 'function' ? getComputedStyle(row) : null;
    const padX = st ? (parseFloat(st.paddingLeft) || 0) + (parseFloat(st.paddingRight) || 0) : 32;
    const studio = typeof document !== 'undefined' && document.documentElement?.dataset?.skin === 'studio';
    if (!studio) { row.style.paddingBottom = ''; row.style.paddingTop = ''; strip.style.removeProperty('--sknob'); }
    let padB = st ? parseFloat(st.paddingBottom) || 0 : 126, padT = st ? parseFloat(st.paddingTop) || 0 : 24;
    // Studio: the knobs under each pedal grow with the board (about 56-64px at 1440x900); the room under the pedal follows them.
    if (studio) {
      const knob = Math.max(34, Math.min(64, Math.round(row.clientHeight * 0.15)));
      padT = 48; padB = blocks.some(b => b.querySelector('.block-knobs > *')) ? knob + 78 : 62;
      row.style.paddingTop = `${padT}px`; row.style.paddingBottom = `${padB}px`; strip.style.setProperty('--sknob', `${knob}px`);
    }
    const W = row.clientWidth - padX, H = row.clientHeight - padT - padB, gap = 0.3;
    const shape = b => gearShape(b.dataset.kind);
    const sum = blocks.reduce((t, b) => t + shape(b)[0] * shape(b)[1], 0);
    const tallest = Math.max(...blocks.map(b => shape(b)[1]));
    const minU = innerWidth <= 900 ? 84 : 56;
    let U = Math.max(minU, Math.min(H / tallest, W / (sum + gap * (blocks.length - 1)), 420)), gapPx = Math.round(gap * U);
    if (studio && blocks.length > 1) {   // the knobs under a pedal may be wider than the pedal: widen the gaps so neighbours never overlap
      const knob = parseFloat(strip.style.getPropertyValue('--sknob')) || 48, nk = Math.max(0, ...blocks.map(b => b.querySelector('.block-knobs')?.children.length || 0));
      const kw = Math.max(nk ? nk * (knob + 4) + (nk - 1) * 8 + 8 : 0, ...blocks.map(b => (b.querySelector('.block-state')?.offsetWidth || 0) + 8));
      for (let i = 0; i < 3; i++) {
        const pw = Math.min(...blocks.map(b => shape(b)[0] * shape(b)[1])) * U;
        gapPx = Math.max(Math.round(gap * U), Math.round(kw - pw + 6));
        U = Math.max(minU, Math.min(H / tallest, (W - gapPx * (blocks.length - 1)) / sum, 420));
      }
    }
    strip.style.setProperty('--gap', `${gapPx}px`);
    for (const b of blocks) { const [a, h] = shape(b); const w = Math.round(a * h * U); b.style.width = `${w}px`; b.style.height = `${Math.round(h * U)}px`; b.style.setProperty('--bw', `${w}px`); }
  }
  /** "Before the amp" / "Amp & cab" / "After the amp", from where the amp is. Without an amp: one group. */
  computeGroups(c) {
    const kinds = c.order.map(s => gearKind(c.types[s], catalog.effects[c.types[s]])), a = kinds.findIndex(k => k === 'amp' || k === 'capture');
    const drag = 'Drag a pedal to reorder.';
    if (a < 0) return [{ key: 'all', label: 'Signal chain', hint: drag, slots: [...c.order] }];
    let s = a, e = a;
    if (kinds[a + 1] === 'cab') e = a + 1; else if (kinds[a - 1] === 'cab') s = a - 1;
    return [
      { key: 'pre', label: 'Before the amp', hint: drag, slots: c.order.slice(0, s) },
      { key: 'amp', label: 'Amp & cab', hint: "The amp's controls stay in the strip below.", slots: c.order.slice(s, e + 1) },
      { key: 'post', label: 'After the amp', hint: drag, slots: c.order.slice(e + 1) },
    ].filter(g => g.slots.length);
  }
  groupOf(s) { return (this.groups || []).find(g => g.slots.includes(s)); }
  /** Show only the selected block's group on the board, and mark it in the overview. */
  applyGroup() {
    const g = this.groupOf(this.selected) || this.groups?.[0];
    this.group = g?.key;
    for (const b of this.strip.children) b.hidden = !!g && !g.slots.includes(Number(b.dataset.slot));
    if (this.boardStage?.dataset) this.boardStage.dataset.group = g?.key || '';
    if (this.boardHead && g) {
      this.boardHead.textContent = '';
      const keys = el('span', 'boardkeys'); keys.append(el('kbd', '', '←'), el('kbd', '', '→'), ' block ', el('kbd', '', 'Space'), ' on/off ', el('kbd', '', 'M'), ' change model');
      this.boardHead.append(el('b', 'boardname', g.label), el('span', 'boardhint', g.hint), keys);
    }
    this.markOverview();
    this.layoutChain();
    if (typeof requestAnimationFrame === 'function') requestAnimationFrame(() => this.layoutChain());   // once the page has laid the board out
  }
  markOverview() {
    const box = this.ovGroups; if (!box?.querySelectorAll) return;
    for (const x of box.querySelectorAll('.ovgroup')) { const on = x.dataset.group === this.group; x.classList.toggle('sel', on); x.setAttribute('aria-pressed', on); }
    for (const x of box.querySelectorAll('.ovthumb')) x.classList.toggle('active', Number(x.dataset.slot) === this.selected);
  }
  /** The overview: every block as a small gear thumbnail, in signal order, grouped. A click picks the group (or the block in it). */
  renderOverview(c) {
    const box = this.ovGroups; if (!box) return;
    box.textContent = '';
    for (const g of this.groups || []) {
      const grp = el('div', 'ovgroup'); grp.dataset.group = g.key; grp.setAttribute('role', 'button'); grp.tabIndex = 0;
      grp.setAttribute('aria-label', `${g.label}: show these blocks on the board`);
      const row = el('div', 'ovrow');
      for (const s of g.slots) {
        const type = c.types[s], eff = catalog.effects[type], on = !!c.enabled[s];
        const t = el('span', 'ovthumb' + (eff ? '' : ' empty') + (eff && !on ? ' off' : '')); t.dataset.slot = s; t.dataset.kind = gearKind(type, eff);
        t.title = eff ? `${niceName(eff.name)}${on ? '' : ' (off)'}` : 'Empty slot';
        t.innerHTML = gearSvg(type, eff, eff ? catalog.colors[eff.category] : '', on);
        t.onclick = e => { e.stopPropagation(); this.select(s); };
        row.append(t);
      }
      const pick = () => this.pickGroup(g.key);
      grp.onclick = pick;
      grp.onkeydown = e => { if (e.target === grp && (e.key === 'Enter' || e.key === ' ')) { e.preventDefault(); pick(); } };
      grp.append(el('span', 'ovlabel', g.label), row); box.append(grp);
    }
  }
  /** Show another group on the board; the selection moves into it (to its first block) when it is elsewhere. */
  async pickGroup(key) {
    const g = (this.groups || []).find(x => x.key === key); if (!g) return;
    if (!g.slots.includes(this.selected)) await this.select(g.slots[0]);
  }
  get attached() { return !!this.live; }
  async attach(ask) {
    this.live = new LiveChain(ask); this.misses = 0; this.vals = {}; this.clearHistory(); await loadCatalog();
    // Loading a preset replaces the whole chain: what was edited before cannot be undone onto it.
    const load = this.live.loadPreset.bind(this.live), live = this.live;
    live.loadPreset = async (...a) => { try { return await load(...a); } finally { if (this.live === live) this.clearHistory(); } };
    const c = await this.live.chain();
    if (!c) { this.live = null; return false; }
    this.selected = c.order[0]; this.refusalsSeen = c.refusals; await this.render(c); this.poll(); return true;
  }
  detach() { clearTimeout(this.timer); this.timer = null; this.live = null; this.chainState = null; this.vals = {}; this.clearHistory(); this.strip.textContent = ''; if (this.ovGroups) this.ovGroups.textContent = ''; this.groups = null; this.inspector.textContent = ''; }
  /** Pause polling. pause(true) returns a promise that settles when a poll already in flight is over: `await live.pause(true)` before a save, recall or upload so nothing overlaps. */
  pause(on) { this.paused = on; return on ? (this.inflight || Promise.resolve()) : undefined; }
  /** The pedal's refusal count has moved: show its popup once (website edits and pedal edits alike). */
  noteRefusals(c) {
    if (c.refusals == null) return;
    if (this.refusalsSeen != null && c.refusals !== this.refusalsSeen && c.refused) this.ui.limit?.(c.refused);
    this.refusalsSeen = c.refusals;
  }
  /** Take the current count as seen (after a preset load that reports its own error). */
  async ackRefusals() { try { const c = await this.live?.chain(); if (c) this.refusalsSeen = c.refusals; } catch { /* next poll */ } }

  poll() {
    clearTimeout(this.timer);
    this.timer = setTimeout(async () => {
      if (!this.live) return;
      if (!this.busy && !this.paused && !this.pending.size) {
        const run = this.inflight = this.pollOnce();
        try { await run; } catch { /* next round */ } finally { if (this.inflight === run) this.inflight = null; }
        if (!this.live) return;
        if (this.lost) { this.lost = false; this.ui.lost(); return; }
      }
      this.poll();
    }, 1000);
  }
  /** One poll round; every step re-checks that the page has not paused (or detached) meanwhile. */
  async pollOnce() {
    const live = this.live; let c = null;
    try { c = await live.chain(); } catch { c = null; }
    if (this.live !== live || this.paused) return;
    if (!c) { if (++this.misses >= 3) this.lost = true; return; }
    this.misses = 0; this.noteRefusals(c);
    try {
      if (this.changed(c)) { if (this.chainState && (this.chainState.types.join() !== c.types.join() || this.chainState.order.join() !== c.order.join())) this.clearHistory(); await this.render(c, true); this.ui.changed?.(c); }
      else await this.refresh(c);
    } catch { /* next round */ }
  }
  changed(c) {
    const o = this.chainState;
    return !o || o.revision !== c.revision || o.editable !== c.editable || ['types', 'order', 'enabled'].some(k => o[k].join() !== c[k].join());
  }

  /** Read every non-empty block (in parallel) into this.vals, so the pedals can show their own knobs. */
  async loadValues(c, detect = false) {
    if (!this.live) return;
    this.vals ??= {};
    const live = this.live, seq = this.edits || 0, seen = [];
    for (const s of c.order) {
      if (this.live !== live || this.paused) return;      // paused or detached mid-way: stop asking the pedal
      if (!catalog.effects[c.types[s]]) { delete this.vals[s]; continue; }
      let d = null; try { d = await live.slot(s); } catch { d = null; }
      if (d) seen.push([s, d]);
    }
    // A slot the history touches that moved without this page: the pedal was edited elsewhere, undo would write stale values.
    const quiet = detect && seq === (this.edits || 0) && !this.busy && !this.pending.size && !this.stepping && !this.locked;
    for (const [s, d] of seen) {
      const o = this.vals[s];
      if (quiet && o && (o.type !== d.type || o.enabled !== d.enabled || o.values.join() !== d.values.join()) && [...this.hist.undo, ...this.hist.redo].some(e => e.s === s && e.kind !== 'order')) this.clearHistory();
      this.vals[s] = d;
    }
    this.loadedAt = Date.now();
  }
  /** The knobs shown on a pedal: its first three range parameters (choices and the NAM model stay in the inspector). */
  miniParams(type, eff) {
    const out = [];
    eff.params.forEach((p, i) => { if (!p.labels && !(type === 33 && i === 0) && out.length < 3) out.push([i, p]); });
    return out;
  }
  async render(c, detect = false) {
    this.chainState = c;
    this.ui.state(c.editable ? 'Live: changes apply immediately.' : 'The pedal is busy (a menu or transfer). Editing resumes when it is idle.');
    if (!c.order.includes(this.selected)) this.selected = c.order[0];
    const mark = this.renderMark = (this.renderMark || 0) + 1;
    try { await this.loadValues(c, detect); } catch { /* the pedals show their default knob values */ }
    if (mark !== this.renderMark || !this.live) return;
    const was = document.activeElement, back = was && this.strip.contains?.(was) ? { slot: was.closest?.('.block')?.dataset.slot, sw: was.classList?.contains('block-sw') } : null;
    this.strip.textContent = '';
    const nth = {};                                    // blocks so far per category, for the tags (OD 1, OD 2, ...)
    c.order.forEach((s, pos) => {
      const type = c.types[s], eff = catalog.effects[type], empty = !eff, on = !!c.enabled[s], kind = gearKind(type, eff);
      // A group, not a button: it holds the switch, the model name and the knobs, which are buttons and inputs themselves.
      const b = el('div', 'block' + (empty ? ' empty' : on ? '' : ' off') + (s === this.selected ? ' active' : ''));
      b.setAttribute('role', 'group'); b.tabIndex = 0; b.dataset.slot = s; b.dataset.kind = kind;
      if (s === this.selected) b.setAttribute('aria-current', 'true');
      if (!empty) b.style.setProperty('--effect-color', catalog.colors[eff.category]);
      b.setAttribute('aria-label', `Block ${pos + 1}: ${empty ? 'empty' : `${eff.name}, ${on ? 'on' : 'off'}`}`);
      if (!empty) nth[eff.category] = (nth[eff.category] || 0) + 1;
      const art = el('span', 'gear-art'); art.innerHTML = gearSvg(type, eff, empty ? '' : catalog.colors[eff.category], on);
      b.append(el('span', 'gear-halo'), el('span', 'gear-chip', empty ? `${pos + 1}` : gearChip(type, eff, nth[eff.category])), art);
      if (empty) b.append(el('span', 'gear-name', 'Empty slot'));
      else {
        // Above the pedal: its model, a button that opens the picker.
        const model = el('button', 'block-model'); model.type = 'button'; model.disabled = !c.editable;
        model.title = `${niceName(eff.name)} - change the effect model (M)`; model.setAttribute('aria-label', `${eff.name}: choose another effect`);
        model.append(el('span', 'block-dot'), el('span', 'block-model-name', niceName(eff.name)), el('span', 'block-caret', '▾'));
        model.onclick = async e => { e.stopPropagation(); await this.select(s); this.openLibrary(); };
        // Below it: the switch and its state, then the first knobs, the same controls as the inspector's.
        const foot = el('div', 'block-foot'), row = el('div', 'block-state');
        const sw = el('button', 'block-sw'); sw.type = 'button'; sw.setAttribute('role', 'switch'); sw.setAttribute('aria-checked', on);
        sw.setAttribute('aria-label', `${eff.name} on`); sw.title = 'Switch this block on or off (Space)'; sw.disabled = !c.editable;
        sw.append(el('span', 'block-sw-thumb'));
        sw.onclick = e => { e.stopPropagation(); if (this.selected !== s) this.select(s); this.toggle(s, sw.getAttribute('aria-checked') !== 'true'); };
        row.append(sw, el('span', 'block-state-text', stateText(eff, on)));
        const mini = kind === 'pedal' ? this.miniParams(type, eff) : [], knobs = el('div', 'block-knobs');
        const values = this.vals?.[s]?.values || [];
        for (const [i, p] of mini) { const f = this.field(s, i, p, values[i] ?? p.initial, true); const inp = f.querySelector?.('input,select'); if (inp) inp.disabled = !c.editable; knobs.append(f); }
        if (mini.length) foot.append(knobs);
        foot.append(row);   // the knobs first, the switch under them
        b.append(model, foot);
        // A press on a control must not start dragging the pedal (and so must not reorder the chain).
        b.addEventListener('pointerdown', e => {
          if (!e.target.closest?.('.block-foot, .block-model')) return;
          b.draggable = false;
          const restore = () => { b.draggable = c.editable; removeEventListener('pointerup', restore, true); removeEventListener('pointercancel', restore, true); };
          addEventListener('pointerup', restore, true); addEventListener('pointercancel', restore, true);
        });
      }
      b.onclick = async () => {
        await this.select(s);
        if (empty && c.editable) this.openLibrary();
      };
      // Drag a block onto another position to reorder the chain (7E 1F).
      b.draggable = c.editable;
      // An effect card dragged from the library onto a block loads it there (7E 15).
      b.ondragstart = e => {
        if (e.target !== b) { e.preventDefault(); return; }
        this.dragging = s; b.classList.add('dragging'); e.dataTransfer.effectAllowed = 'move'; e.dataTransfer.setData('text/plain', String(s));
      };
      b.ondragend = () => this.clearDrag();
      b.ondragover = e => {
        if (this.dragEffect != null) {
          if (!this.chainState?.editable) return;
          e.preventDefault(); e.dataTransfer.dropEffect = 'copy'; b.classList.add('dropinto'); return;
        }
        if (this.dragging == null || this.dragging === s) return;
        e.preventDefault(); e.dataTransfer.dropEffect = 'move';
        const after = c.order.indexOf(s) > c.order.indexOf(this.dragging);
        b.classList.toggle('dropafter', after); b.classList.toggle('dropbefore', !after);
      };
      b.ondragleave = e => { if (!b.contains(e.relatedTarget)) b.classList.remove('dropbefore', 'dropafter', 'dropinto'); };
      b.ondrop = e => {
        e.preventDefault(); const from = this.dragging, t = this.dragEffect; this.clearDrag();
        if (t != null) this.loadInto(s, t);
        else if (from != null && from !== s) this.moveTo(from, c.order.indexOf(s));
      };
      this.strip.appendChild(b);
    });
    this.groups = this.computeGroups(c);
    try { this.renderOverview(c); } catch { /* no overview on a stub page */ }
    this.applyGroup();
    this.renderLibrary();
    if (back) { const blk = this.strip.querySelector(`[data-slot="${back.slot}"]`); (back.sw ? blk?.querySelector('.block-sw') : blk)?.focus?.({ preventScroll: true }); }
    await this.renderInspector();
    try { this.dispatchEvent(new CustomEvent('render')); } catch { /* no event target */ }
  }
  clearDrag() {
    this.dragging = null; this.dragEffect = null;
    for (const x of this.strip.children) x.classList.remove('dragging', 'dropbefore', 'dropafter', 'dropinto');
    for (const x of this.fxResults.children) x.classList.remove('dragging');
  }
  /** Load effect type `t` into block `s` (library click or drop); the block becomes selected. */
  async loadInto(s, t) {
    if (this.locked) { this.ui.refused?.('Press Compare to go back to your edits before changing the effect.'); return; }
    if (this.busy || this.paused || this.pending.size || !this.chainState?.editable) { this.ui.refused?.('The pedal is busy; try again in a moment.'); return; }
    if (this.selected !== s) await this.select(s);
    const from = this.chainState.types[s];
    if (from === t) return;
    this.fxResults.setAttribute('aria-busy', 'true');
    const before = this.snap(s, from);
    try { if (await this.act(() => this.live.setType(s, t), 'effect', true)) this.record({ kind: 'type', s, p: 0, from, to: t, before }); } finally { this.fxResults.removeAttribute('aria-busy'); }
  }
  /** The slot's type, switch and knob values as last seen, to put back after an undo/redo of a type change. */
  snap(s, type) { const d = this.vals?.[s]; return d && d.type === type ? { type, enabled: d.enabled, values: [...d.values] } : null; }
  async restore(s, snap) {
    if (!snap) return;
    const d = this.vals?.[s];
    if (d && d.type !== snap.type) return;
    snap.values.forEach((v, i) => { if (d?.values[i] !== v) this.queue(s, i, v, false); });
    if (d?.enabled !== snap.enabled) await this.toggle(s, snap.enabled, { record: false });
  }
  /** Move block `slot` to chain position `pos` (0..5); the other blocks keep their order. */
  moveTo(slot, pos) {
    const was = this.chainState.order, order = was.filter(x => x !== slot);
    order.splice(Math.max(0, Math.min(5, pos)), 0, slot);
    if (order.join() === was.join()) return;
    this.selected = slot;
    const done = this.act(() => this.live.setOrder(order), 'order', true);
    done.then(ok => { if (ok) this.record({ kind: 'order', s: slot, p: 0, from: [...was], to: order }); });
    return done;
  }
  /**
   * Switch block `s` on or off: the inspector's switch, the pedal's own switch and the Space key all come here.
   * The pedal and the inspector change at once; the chain is read back (and redrawn) when the pedal has answered.
   */
  toggle(s, on, { record = true } = {}) {
    if (!this.live || !this.chainState?.editable || !catalog?.effects[this.chainState.types[s]]) return false;
    const was = this.vals?.[s]?.enabled ?? !!this.chainState.enabled[s];
    if (was === on) return true;   // already in that state: nothing to do, nothing to record
    if (this.vals?.[s]) this.vals[s].enabled = on;
    this.paintSwitch(s, on);
    const done = this.act(() => this.live.setEnabled(s, on), 'switch', true);
    if (record) done.then(ok => { if (ok) this.record({ kind: 'switch', s, p: 0, from: was, to: on }); });
    return done;
  }
  /** Show block `s` on or off on its pedal and, when selected, in the inspector. */
  paintSwitch(s, on) {
    const b = this.strip?.querySelector?.(`[data-slot="${s}"]`), eff = catalog?.effects[this.chainState?.types[s]];
    this.ovGroups?.querySelector?.(`.ovthumb[data-slot="${s}"]`)?.classList.toggle('off', !on);
    if (b) {
      b.classList.toggle('off', !on);
      b.querySelector('.block-sw')?.setAttribute('aria-checked', on);
      const t = b.querySelector('.block-state-text'); if (t && eff) t.textContent = stateText(eff, on);
      if (eff) b.setAttribute('aria-label', `Block ${this.chainState.order.indexOf(s) + 1}: ${eff.name}, ${on ? 'on' : 'off'}`);
    }
    if (this.selected === s) {
      this.paintStrip(on);
    }
  }
  /** The strip's switch, its ON/OFF caption and the bypassed look. */
  paintStrip(on) {
    this.switchEl?.setAttribute('aria-checked', on);
    if (this.switchText) this.switchText.textContent = on ? 'ON' : 'OFF';
    this.inspector.querySelector?.('.pedalface')?.classList.toggle('bypassed', !on);
  }
  /** Show a parameter value on the other copy of its knob (the pedal's and the inspector's stay equal). */
  mirror(s, p, v) {
    const roots = [this.strip?.querySelector?.(`[data-slot="${s}"]`), this.selected === s ? this.inspector : null];
    for (const r of roots) {
      const inp = r?.querySelector?.(`[data-p="${p}"]`);
      if (inp && Number(inp.value) !== v) { inp.value = v; inp.dispatchEvent(new Event('sync')); }
    }
  }

  // ---- Undo / redo: the edits made on this page, sent back through the same protocol calls. ----
  get canUndo() { return !!this.hist?.undo.length; }
  get canRedo() { return !!this.hist?.redo.length; }
  emitHistory() { try { this.dispatchEvent(new CustomEvent('history', { detail: { canUndo: this.canUndo, canRedo: this.canRedo } })); } catch { /* no event target */ } }
  clearHistory() {
    const had = this.canUndo || this.canRedo;
    this.hist = { undo: [], redo: [] };
    if (had) this.emitHistory();
  }
  /** Remember an edit {kind: param|switch|type|order, s, p, from, to}. Turns of one control within 1 s become one step. */
  record(e) {
    const h = this.hist ??= { undo: [], redo: [] }, now = Date.now(), last = h.undo[h.undo.length - 1];
    if (last && (e.kind === 'param' || e.kind === 'switch') && last.kind === e.kind && last.s === e.s && last.p === e.p && now - last.at < 1000) {
      last.to = e.to; last.at = now;
      if (last.from === last.to) h.undo.pop();
    } else { h.undo.push({ ...e, at: now }); if (h.undo.length > 200) h.undo.shift(); }
    h.redo.length = 0;
    this.emitHistory();
  }
  undo() { return this.step('undo'); }
  redo() { return this.step('redo'); }
  async step(dir) {
    const h = this.hist, src = dir === 'undo' ? h?.undo : h?.redo, dst = dir === 'undo' ? h?.redo : h?.undo;
    if (!src?.length || !this.live || !this.chainState?.editable || this.busy || this.stepping || this.locked) return false;   // locked: the page is playing a saved version (Compare)
    this.stepping = true;
    const e = src.pop(), v = dir === 'undo' ? e.from : e.to; let ok = true;
    try {
      if (e.kind === 'order') ok = await this.act(() => this.live.setOrder(v), 'order', true);
      else {
        if (this.selected !== e.s) await this.select(e.s);
        if (e.kind === 'param') this.queue(e.s, e.p, v, false);
        else if (e.kind === 'switch') ok = (await this.toggle(e.s, v, { record: false })) !== false;
        else {
          if (dir === 'undo') e.after = this.snap(e.s, e.to);
          ok = await this.act(() => this.live.setType(e.s, v), 'effect', true);
          if (ok) await this.restore(e.s, dir === 'undo' ? e.before : e.after);
        }
      }
    } catch { ok = false; } finally { this.stepping = false; }
    (ok ? dst : src).push(e); e.at = 0;           // the next edit of this control starts a new step
    this.emitHistory();
    return ok;
  }
  histKey(e) {
    if (!(e.ctrlKey || e.metaKey) || e.altKey || !this.live || !this.chainState || this.locked) return;
    const k = String(e.key).toLowerCase(), dir = k === 'z' ? (e.shiftKey ? 'redo' : 'undo') : k === 'y' && !e.shiftKey ? 'redo' : null;
    if (!dir || !this.strip.getClientRects?.().length) return;
    if (e.target?.closest?.('input:not([type="range"]), textarea, select, [contenteditable="true"], dialog')) return;
    e.preventDefault(); this[dir]();
  }
  key(e) {
    const t = e.target, blk = t.closest?.('.block');
    if (t.closest?.('input, select, textarea') || e.ctrlKey || e.metaKey) return;          // a knob's own arrow keys, text fields, shortcuts
    const slot = blk ? Number(blk.dataset.slot) : this.selected;
    if ((e.key === ' ' || e.key === 'Spacebar') && !t.closest?.('button') && !e.altKey) {   // Space: switch the block (a focused button keeps its own)
      e.preventDefault();
      if (!this.chainState || slot == null) return;
      if (!catalog?.effects[this.chainState.types[slot]]) { blk?.click(); return; }
      if (this.selected !== slot) this.select(slot);
      this.toggle(slot, !(this.vals?.[slot]?.enabled ?? !!this.chainState.enabled[slot]));
      return;
    }
    if (e.key === 'Enter' && t === blk) { e.preventDefault(); blk.click(); return; }
    if ((e.key === 'm' || e.key === 'M') && !e.altKey && this.chainState && slot != null && !t.closest?.('dialog')) {   // M: the model picker
      e.preventDefault(); this.select(slot).then(() => this.openLibrary()); return;
    }
    if (e.altKey && (e.key === 'ArrowLeft' || e.key === 'ArrowRight') && this.chainState?.editable) {   // Alt+arrow moves the block
      e.preventDefault(); const pos = this.chainState.order.indexOf(this.selected);
      this.moveTo(this.selected, pos + (e.key === 'ArrowLeft' ? -1 : 1))?.then(() => this.strip.querySelector(`[data-slot="${this.selected}"]`)?.focus());
      return;
    }
    if (!['ArrowLeft', 'ArrowRight', 'Home', 'End'].includes(e.key) || !this.chainState) return;
    const order = this.chainState.order, from = e.target.closest?.('.block')?.dataset.slot;
    const pos = order.indexOf(from != null ? Number(from) : this.selected);
    const next = e.key === 'Home' ? 0 : e.key === 'End' ? 5 : Math.max(0, Math.min(5, pos + (e.key === 'ArrowLeft' ? -1 : 1)));
    e.preventDefault();
    this.select(order[next]).then(() => this.strip.querySelector(`[data-slot="${order[next]}"]`)?.focus());
  }
  async select(s) {
    this.selected = s;
    for (const b of this.strip.children) { const on = Number(b.dataset.slot) === s; b.classList.toggle('active', on); if (on) b.setAttribute('aria-current', 'true'); else b.removeAttribute('aria-current'); }
    if (this.groups) this.applyGroup();
    this.renderLibrary();
    await this.renderInspector();
  }

  renderLibrary() {
    if (!catalog || !this.chainState) return;
    const c=this.chainState,s=this.selected,pos=c.order.indexOf(s),current=c.types[s];
    document.getElementById('fx-target').textContent=`Slot ${pos+1} · ${niceName(catalog.effects[current]?.name) || 'Empty'}${c.editable?'':' · Pedal busy'}`;
    const filters=document.getElementById('fx-filters');
    if (!filters.children.length) ['All',...catalog.categories].forEach((name,i)=>{
      const b=el('button','fx-filter',name);b.type='button';b.dataset.category=i-1;
      b.onclick=()=>{this.fxCategory=i-1;this.fxPage=0;this.renderLibrary();};filters.append(b);
    });
    for(const b of filters.children)b.setAttribute('aria-pressed',Number(b.dataset.category)===this.fxCategory);
    const q=this.fxSearch.value.trim().toLowerCase();
    const ids=[...new Set(catalog.picker.flat())].filter(t=>{const e=catalog.effects[t];return e&&t!==EMPTY&&(this.fxCategory===-1||e.category===this.fxCategory)&&`${e.name} ${e.short} ${catalog.categories[e.category]}`.toLowerCase().includes(q);});
    document.getElementById('fx-count').textContent=`${ids.length} effects`;
    this.fxResults.replaceChildren();
    for(const t of ids){
      const e=catalog.effects[t],b=el('button','fx-card');b.type='button';b.dataset.effect=t;b.style.setProperty('--effect-color',catalog.colors[e.category]);b.disabled=!c.editable;if(t===current){b.classList.add('current');b.setAttribute('aria-current','true');}
      // Drag the card onto any block in the chain to load it there.
      b.draggable=c.editable;
      b.ondragstart=ev=>{this.dragEffect=t;this.dragging=null;b.classList.add('dragging');ev.dataTransfer.effectAllowed='copy';ev.dataTransfer.setData('text/plain',e.name);};
      b.ondragend=()=>this.clearDrag();
      const art=el('span','fx-mini');art.setAttribute('aria-hidden','true');art.innerHTML=gearSvg(t,e,catalog.colors[e.category],true);
      const info=el('span','fx-info');info.append(el('strong','',niceName(e.name)),el('small','',catalog.categories[e.category]));
      b.append(art,info,el('span','fx-add',t===current?'✓':'+'));
      b.setAttribute('aria-label',`${e.name}, ${t===current?'currently loaded':'load into slot '+(pos+1)}`);
      b.title=t===current?'Loaded in the selected block':'Click to load into the selected block, or drag onto any block';
      b.onclick=()=>{if(t!==current&&this.selected===s){this.closeLibrary();this.loadInto(s,t);}};
      this.fxResults.append(b);
    }
    if(!ids.length)this.fxResults.append(el('p','fx-no-results','No matching effects. Try another search or category.'));
    this.paginate();
  }
  /** Show the cards a page at a time: as many as fit in the dialog, with ◀ ▶ instead of a scrolling list. */
  paginate() {
    const box=this.fxResults,cards=[...box.querySelectorAll?.('.fx-card')||[]],page=document.getElementById('fx-page');
    const prev=document.getElementById('fx-prev'),next=document.getElementById('fx-next');
    for(const c of cards)c.hidden=false;
    if(!page||!this.fxDialog?.open||!cards.length||!box.clientWidth){if(page)page.textContent='';return;}
    const r=cards[0].getBoundingClientRect(),st=getComputedStyle(box),gx=parseFloat(st.columnGap)||0,gy=parseFloat(st.rowGap)||0;
    const cols=Math.max(1,Math.floor((box.clientWidth+gx)/(r.width+gx))),rows=Math.max(1,Math.floor((box.clientHeight+gy)/(r.height+gy)));
    const per=cols*rows,pages=Math.max(1,Math.ceil(cards.length/per));
    this.fxPage=Math.max(0,Math.min(this.fxPage,pages-1));
    cards.forEach((c,i)=>{c.hidden=Math.floor(i/per)!==this.fxPage;});
    page.textContent=`${this.fxPage+1} / ${pages}`;prev.disabled=this.fxPage===0;next.disabled=this.fxPage>=pages-1;
  }

  /** The amp strip: the selected block's controls in a row of large knobs, its name very large on the right, its switch at the far right. */
  async renderInspector() {
    const s = this.selected, d = await this.live?.slot(s);
    if (s !== this.selected) return;
    this.inspector.textContent = '';
    if (d) (this.vals ??= {})[s] = d;
    if (!d) { this.inspType = null; this.switchEl = null; this.switchText = null; this.inspector.appendChild(el('p', 'noparams', 'Could not read this block from the pedal.')); return; }
    const c = this.chainState, eff = catalog.effects[d.type], pos = c.order.indexOf(s), kind = gearKind(d.type, eff);
    this.inspType = d.type;
    this.inspector.style.setProperty('--effect-color', eff ? catalog.colors[eff.category] : '#56606b');
    const head = el('div', 'inspectorhead'), title = el('div', 'bandtitle');
    const cat = eff ? catalog.categories[eff.category] : '';
    title.append(el('h2', '', eff ? niceName(eff.name) : 'Empty slot'), el('div', 'eyebrow', eff ? (kind === 'cab' ? 'Cabinet' : kind === 'amp' ? 'Amp head' : kind === 'capture' ? 'NAM capture' : cat) : `Block ${pos + 1}`));
    const box = el('fieldset', 'pedalface' + (eff ? '' : ' emptyface') + (eff && !d.enabled ? ' bypassed' : '')); box.disabled = !c.editable;
    box.dataset.kind = kind;
    if (eff) box.style.setProperty('--effect-color', catalog.colors[eff.category]);
    this.switchEl = null; this.switchText = null;
    const browse = el('button', 'btn primary small browse-effects', eff ? 'Replace effect' : 'Add Effect');
    browse.type = 'button'; browse.disabled = !c.editable; browse.onclick = () => this.openLibrary();
    const caption = el('span', 'stripcap', eff ? `Block ${pos + 1} · ${cat}` : `Block ${pos + 1}`);
    let sw = null;
    if (!eff) { const side = el('div', 'headbtns'); side.append(browse); head.append(caption, side); }
    else {
      sw = el('button', 'switch'); sw.type = 'button'; sw.setAttribute('role', 'switch'); sw.setAttribute('aria-checked', d.enabled);
      sw.setAttribute('aria-label', `${eff.name} on`); sw.title = 'Switch this block on or off (Space)'; sw.disabled = !c.editable;
      sw.onclick = () => this.toggle(s, sw.getAttribute('aria-checked') !== 'true');
      const rm = el('button', 'btn small danger', 'Remove'); rm.type = 'button'; rm.disabled = !c.editable;
      rm.title = 'Remove this effect from the chain'; rm.setAttribute('aria-label', `Remove ${eff.name} from block ${pos + 1}`);
      rm.onclick = async () => {
        const yes = this.ui.confirm ? await this.ui.confirm(`Remove ${eff.name}?`, `Block ${pos + 1} becomes empty. Like every live edit, this is not saved until you save a preset on the pedal.`) : confirm(`Remove ${eff.name}?`);
        if (yes && this.selected === s) this.loadInto(s, EMPTY);
      };
      const left = el('button', 'btn small ghost', '◀'), right = el('button', 'btn small ghost', '▶');
      left.type = right.type = 'button'; left.title = 'Move this block one place earlier (or drag it on the board)'; right.title = 'Move this block one place later';
      left.setAttribute('aria-label', `Move ${eff.name} earlier`); right.setAttribute('aria-label', `Move ${eff.name} later`);
      left.disabled = !c.editable || pos === 0; right.disabled = !c.editable || pos === 5;
      left.onclick = () => this.moveTo(s, pos - 1); right.onclick = () => this.moveTo(s, pos + 1);
      const side = el('div', 'headbtns'); side.append(left, right, rm, browse);
      this.switchEl = sw; head.append(caption, side);
    }
    this.inspector.append(head, box);
    // Left: what picks a model (type, NAM capture, cabinet). Middle: the knobs. Right: name, category and the switch.
    const left = el('div', 'stripleft');
    if (eff) {
      const pick = el('label', 'typepick'), sel = el('select');
      sel.disabled = !c.editable;
      for (const t of catalog.picker[eff.category] || []) if (catalog.effects[t] && t !== EMPTY) sel.add(new Option(niceName(catalog.effects[t].name), t));
      sel.value = d.type; sel.onchange = () => this.loadInto(s, Number(sel.value));
      pick.append(el('span', 'inputlabel', 'Type'), sel);
      left.append(pick);
    } else left.append(el('span', 'typeinfo', 'Choose an effect to fill this block. A new block starts switched off.'));
    if (eff && d.type === 3) {
      const cab = await this.live.cab(s); if (s !== this.selected) return;
      left.appendChild(cab ? this.cabField(s, cab) : el('p', 'noparams', 'Cabinet selection requires the IR-control firmware update.'));
    }
    if (eff && d.type === 33) left.appendChild(this.modelField(s, d.values[0] ?? eff.params[0].initial));
    box.append(left);
    if (eff) {
      if (!eff.params.length) box.appendChild(el('p', 'noparams', 'This effect has no settings.'));
      const knobs = el('div', 'knobrow'); knobs.title = 'Drag a knob up or down or scroll on it (Shift: fine), double-click for the default, or use the arrow keys.';
      eff.params.forEach((p, i) => { if (d.type !== 33 || i !== 0) knobs.appendChild(this.field(s, i, p, d.values[i] ?? p.initial)); });
      knobs.style.setProperty('--n', Math.max(1, knobs.children.length));
      if (eff.params.length) box.appendChild(knobs); else box.appendChild(el('span', 'knobrow'));
      const right = el('div', 'stripright'), pw = el('div', 'stripsw');
      this.switchText = el('span', 'switchcap', d.enabled ? 'ON' : 'OFF');
      pw.append(sw, this.switchText);
      right.append(title, pw);
      box.append(right);
    }
  }
  modelField(s,value) {
    const row=el('label','picker'), sel=el('select');
    row.append(el('span','inputlabel','MODEL'),sel);
    sel.id=`p-${s}-0`;sel.dataset.p=0;
    sel.setAttribute('aria-label','MODEL');
    for(let i=0;i<=63;i++)sel.add(new Option('',i));
    if(this.ui.addFile)sel.add(new Option('Add a model…','add'));
    const show=()=>{
      const models=this.ui.models?.() || {}, options=sel.options || sel.children;
      for(let i=0;i<=63;i++){options[i].text=`${String(i).padStart(2,'0')} · ${models[i]?.label || (i===0?'Built-in default':'Empty — default fallback')}`;keepName(options[i],!!models[i]?.label);}
    };
    show();sel.value=value;
    sel.addEventListener('sync',()=>{value=Number(sel.value);show();});
    sel.addEventListener('change',()=>{
      if(sel.value==='add'){sel.value=value;this.ui.addFile('amps',s);return;}
      value=Number(sel.value);this.queue(s,0,value);
    });
    return row;
  }
  cabField(s,cab) {
    const row=el('label','picker'), sel=el('select'), status=el('p','noparams');
    row.append(el('span','inputlabel','CAB'),sel,status);sel.dataset.cab='1';
    sel.setAttribute('aria-label','CAB');
    sel.add(new Option('00 · Built in',0));const cabs=this.ui.cabs?.() || {};
    for(let i=1;i<=63;i++)sel.add(keepName(new Option(`${String(i).padStart(2,'0')} · ${cabs[i-1]?.label || (cab.number===i && cab.exists?cab.name:'Empty — built-in fallback')}`,i),!!(cabs[i-1]?.label || (cab.number===i && cab.exists))));
    if(this.ui.addFile)sel.add(new Option('Add a cabinet…','add'));
    const show=c=>{
      const latest=this.ui.cabs?.() || {}, options=sel.options || sel.children;
      for(let i=1;i<=63;i++){options[i].text=`${String(i).padStart(2,'0')} · ${latest[i-1]?.label || (c.number===i && c.exists?c.name:'Empty — built-in fallback')}`;keepName(options[i],!!(latest[i-1]?.label || (c.number===i && c.exists)));}
      cab=c;sel.value=c.number;status.textContent=c.override?'Cabinet bypassed: CAB OVERRIDE is on in pedal settings.':c.busy?'Loading cabinet…':c.error?'Cabinet unavailable — using built in.':!c.exists?'Empty cabinet slot — using built in.':'Cabinet choice is saved with the preset.';
    };
    show(cab);this.cabSync=show;
    sel.onchange=()=>{
      if(sel.value==='add'){sel.value=cab.number;this.ui.addFile('cabs',s);return;}
      return this.act(()=>this.live.setCab(s,Number(sel.value)),'cabinet',true);
    };
    return row;
  }
  /**
   * One parameter as a pedal control. Choices: a drop-down pill. Ranges: a knob.
   * The knob is drawn over a real range input (visually hidden), which stays the
   * value, the keyboard control and what refresh()/'sync' update. Drag up/down or
   * use the wheel to turn it (Shift: fine), double-click: back to the default.
   */
  field(s, i, p, v, mini = false) {
    const id = `${mini ? 'm' : 'p'}-${s}-${i}`, label = el('label', 'knoblabel', mini ? p.name.replace(/\s+/g, '').slice(0, 6) : p.name);
    label.htmlFor = id;
    if (mini) { label.title = p.name; label.setAttribute('aria-label', p.name); }
    if (p.labels && p.labels.length === 2) {
      // A two-way choice is a bat-lever toggle over the same <select> (value, keyboard and 'sync' stay on it).
      const row = el('div', 'field togglefield'), inp = el('select', 'togglevalue'), tog = el('button', 'toggle');
      p.labels.forEach((l, k) => inp.add(new Option(l, p.min + k)));
      inp.id = id; inp.value = v; inp.dataset.p = i; tog.type = 'button';
      const show = () => {
        const up = Number(inp.value) !== p.min;
        tog.innerHTML = toggleSvg(up); tog.setAttribute('aria-pressed', up);
        tog.setAttribute('aria-label', `${p.name}: ${p.labels[Number(inp.value) - p.min]}`);
      };
      tog.onclick = () => { inp.value = Number(inp.value) === p.min ? p.min + 1 : p.min; show(); this.queue(s, i, Number(inp.value)); };
      inp.addEventListener('change', () => { show(); this.queue(s, i, Number(inp.value)); });
      inp.addEventListener('sync', show); show();
      row.append(el('span', 'togglelabel', p.labels[1]), tog, el('span', 'togglelabel', p.labels[0]), inp, label); return row;
    }
    if (p.labels) {
      const row = el('div', 'field choicefield'), inp = el('select'), wrap = el('div', 'choicepill');
      p.labels.forEach((l, k) => inp.add(new Option(l, p.min + k)));
      inp.id = id; inp.value = v; inp.dataset.p = i;
      inp.addEventListener('change', () => this.queue(s, i, Number(inp.value)));
      wrap.append(inp, el('span', 'choicecaret', '▾'));
      row.append(el('div', 'knobvalue choicehead', ' '), wrap, label); return row;
    }
    const row = el('div', 'field knobfield' + (mini ? ' minifield' : '')), out = el('output', 'knobvalue'), inp = el('input', 'knobinput');
    inp.type = 'range'; inp.min = p.min; inp.max = p.max; inp.step = p.step; inp.id = id; inp.value = v; inp.dataset.p = i;
    out.htmlFor = id;
    const knob = el('div', 'knob');
    knob.innerHTML = knobSvg(); knob.title = `${p.name}: drag up or down, or scroll (Shift: fine). Double-click: default.`;
    const pointer = knob.querySelector?.('.knob-pointer');
    const span = p.max - p.min || 1;
    const show = () => {
      const x = Number(inp.value), t = formatValue(p, x), pct = (x - p.min) / span;
      out.textContent = mini ? compactValue(p, x) : t; if (mini) out.title = `${p.name}: ${t}`; inp.setAttribute('aria-valuetext', t);
      knob.style.setProperty('--pct', pct.toFixed(4));
      pointer?.setAttribute('transform', `rotate(${(-135 + 270 * pct).toFixed(1)} 60 60)`);
    };
    const set = x => {
      const before = inp.value; inp.value = Math.min(p.max, Math.max(p.min, x));
      if (inp.value !== before) { show(); this.queue(s, i, Number(inp.value)); }
    };
    show(); inp.addEventListener('sync', show);
    inp.addEventListener('input', () => { show(); this.queue(s, i, Number(inp.value)); });
    let drag = null;
    knob.addEventListener('pointerdown', e => {
      if (inp.matches(':disabled') || e.button) return;
      e.preventDefault(); inp.focus({ preventScroll: true });
      knob.setPointerCapture(e.pointerId); drag = { y: e.clientY, v: Number(inp.value) }; knob.classList.add('turning');
    });
    knob.addEventListener('pointermove', e => {
      if (!drag) return;
      const px = e.shiftKey ? 600 : 160;          // pixels for a full sweep
      set(drag.v + (drag.y - e.clientY) / px * span);
    });
    const end = () => { drag = null; knob.classList.remove('turning'); };
    knob.addEventListener('pointerup', end); knob.addEventListener('pointercancel', end);
    knob.addEventListener('wheel', e => {
      if (inp.matches(':disabled')) return;
      e.preventDefault();
      const step = Math.max(Number(p.step) || 1, e.shiftKey ? 0 : span / 50);
      set(Number(inp.value) + (e.deltaY < 0 ? step : -step));
    }, { passive: false });
    knob.addEventListener('dblclick', () => { if (!inp.matches(':disabled')) set(p.initial); });
    const dial = el('div', 'knobdial'); dial.append(knob, inp);
    row.append(out, dial, label); return row;
  }
  async refresh(c) {
    this.chainState = c;
    if (this.strip?.querySelector) await this.syncStrip(c);
    if (this.paused) return;
    const s = this.selected, d = await this.live?.slot(s);
    if (!d || s !== this.selected || this.busy || this.pending.size || this.paused) return;
    if (d.type !== this.inspType) { await this.renderInspector(); return; }
    this.paintStrip(d.enabled);
    if(d.type===3){const cab=await this.live.cab(s);if(cab && s===this.selected && !this.busy && document.activeElement!==this.inspector.querySelector('[data-cab]'))this.cabSync?.(cab);}
    d.values.forEach((v, p) => {
      const inp = this.inspector.querySelector(`[data-p="${p}"]`);
      if (inp && document.activeElement !== inp) {
        const changed=Number(inp.value)!==v;
        if(changed)inp.value=v;
        if(changed || (d.type===33 && p===0))inp.dispatchEvent(new Event('sync'));
      }
    });
  }

  /** Poll: bring the knobs and switches on the pedals up to date with the pedal (what was changed there). */
  async syncStrip(c) {
    if (Date.now() - (this.loadedAt || 0) >= 4000) { try { await this.loadValues(c, true); } catch { return; } }   // the six slots are read every ~4 s, not every poll
    if (this.busy || this.pending.size || this.paused) return;
    for (const b of this.strip.children) {
      const s = Number(b.dataset.slot), d = this.vals?.[s];
      if (!d || d.type !== c.types[s]) continue;
      this.paintSwitch(s, d.enabled);
      d.values.forEach((v, p) => {
        const inp = b.querySelector(`[data-p="${p}"]`);
        if (inp && document.activeElement !== inp && Number(inp.value) !== v) { inp.value = v; inp.dispatchEvent(new Event('sync')); }
      });
    }
  }

  queue(s, p, v, record = true) {
    this.edits = (this.edits || 0) + 1;
    const d = this.vals?.[s];
    if (d) { const was = d.values[p]; if (record && was !== undefined && was !== v) this.record({ kind: 'param', s, p, from: was, to: v }); d.values[p] = v; }
    this.mirror(s, p, v);
    const key = `${s}:${p}`, was = this.pending.get(key); this.pending.set(key, v);
    if (was !== undefined) return;
    const send = async () => {
      const value = this.pending.get(key);
      await this.act(() => this.live.setParam(s, p, value), 'value');
      if (this.pending.get(key) !== value) send(); else this.pending.delete(key);
    };
    setTimeout(send, 40);
  }
  async act(fn, what, rerender = false) {
    if (!this.live) return;
    this.busy = true; this.edits = (this.edits || 0) + 1; let ok = false;
    try { ok = await fn(); } catch { ok = false; }
    finally { this.busy = false; this.edits++; }
    if (ok) this.ui.edited();
    else this.ui.refused(what === 'effect' ? 'The pedal did not accept that effect in this block (it may be busy, or the chain would not fit).'
      : what === 'order' ? 'The pedal did not accept the new order (it may be busy). Reordering from the website needs Frost 32p or later.'
      : 'The pedal is busy; try again in a moment.');
    if ((rerender || !ok) && this.live) { const c = await this.live.chain(); if (c) { this.noteRefusals(c); await this.render(c); } }
    return ok;
  }
}

