// Shared EQ graph, accessible controls, paced device edits and local drag preview.
const NS = 'http://www.w3.org/2000/svg', DRAG_UPDATE_MS = 200;
const MIN_FREQUENCY = 20, MAX_FREQUENCY = 18000, DISPLAY_LIMIT = 22000;
const CONTROL_RATIO = MAX_FREQUENCY / MIN_FREQUENCY;
let bandGradientId = 0;
const clamp = (x, lo, hi) => Math.max(lo, Math.min(hi, x));
export function frequencyReadout(hz, compact = false) {
  const khz = hz >= 1000;
  const value = khz ? (hz / 1000).toFixed(2) : String(hz);
  return compact ? value + (khz ? 'k' : '') : value + (khz ? ' kHz' : ' Hz');
}
export const frequencyPosition = hz => Math.log(clamp(hz, MIN_FREQUENCY, MAX_FREQUENCY) / MIN_FREQUENCY) / Math.log(CONTROL_RATIO);
export const positionFrequency = position => MIN_FREQUENCY * CONTROL_RATIO ** clamp(position, 0, 1);
// Leave 3 dB beyond the control endpoints. Grid ticks stay 6 dB apart.
function gainAxis(controls) {
  const step = 6;
  const min = Math.min(-6, ...controls.map(point => point.min - 3));
  const max = Math.max(6, ...controls.map(point => point.max + 3));
  return { min, max, step };
}
function svg(tag, attributes = {}, text) {
  const node = document.createElementNS(NS, tag);
  for (const [key, value] of Object.entries(attributes)) node.setAttribute(key, String(value));
  if (text !== undefined) node.textContent = text;
  return node;
}

export class EqView {
  constructor({ model, values, enabled = true, editable = true, change, previewChange = () => {}, canEdit = () => true, begin = () => {}, end = () => {}, scheduler = {} }) {
    this.model = model;
    this.defaults = model.defaults;
    this.scheduler = {
      frame: callback => typeof requestAnimationFrame === 'function' ? requestAnimationFrame(callback) : setTimeout(callback, 16),
      cancelFrame: id => typeof cancelAnimationFrame === 'function' ? cancelAnimationFrame(id) : clearTimeout(id),
      timer: (callback, delay) => setTimeout(callback, delay), cancelTimer: id => clearTimeout(id),
      now: () => performance.now(), ...scheduler
    };
    this.pendingEdits = {}; this.lastPublishedAt = -Infinity;
    this.values = this.defaults.map((v, i) => values?.[i] ?? v);
    this.enabled = enabled; this.editable = editable; this.change = change; this.previewChange = previewChange; this.canEdit = canEdit; this.begin = begin; this.end = end;
    this.element = document.createElement('section'); this.element.className = 'eq-visualizer' + (model.fixedFrequencies ? ' eq-fixed-bands' : '');
    this.element.setAttribute('aria-label', `${model.name} response`);
    const header = document.createElement('div'); header.className = 'eq-graph-heading';
    const title = document.createElement('strong'); title.textContent = 'EQ response';
    this.status = document.createElement('span'); header.append(title);
    this.svg = svg('svg', { role: 'group', 'aria-label': `EQ response. ${model.help}` });
    this.svg.append(svg('desc', {}, model.help));
    this.grid = svg('g', { class: 'eq-grid', 'aria-hidden': 'true' });
    this.fill = svg('path', { class: 'eq-fill', 'aria-hidden': 'true' });
    this.curve = svg('path', { class: 'eq-curve', 'aria-hidden': 'true' });
    this.bandCurves = [];
    this.svg.append(this.fill, this.grid);
    if (model.bandResponses) {
      this.element.className += ' eq-with-band-curves';
      const legend = document.createElement('div'); legend.className = 'eq-legend';
      const combined = document.createElement('span'); combined.className = 'eq-legend-combined';
      combined.textContent = 'Combined'; legend.append(combined);
      for (let band = 1; band <= model.count; band++) {
        const label = document.createElement('span'); label.className = `eq-band-${band}`;
        label.textContent = `Band ${band}`; legend.append(label);
        const group = svg('g', { class: `eq-band-curve eq-band-${band}`, 'aria-hidden': 'true' });
        const id = `eq-band-gradient-${++bandGradientId}`;
        const gradient = svg('linearGradient', { id, gradientUnits: 'userSpaceOnUse' });
        for (const [offset, opacity] of [[0, 0], [.125, .12], [.25, .5], [.5, 1], [.75, .5], [.875, .12], [1, 0]]) {
          gradient.append(svg('stop', { offset, 'stop-opacity': opacity }));
        }
        const defs = svg('defs'); defs.append(gradient);
        const fill = svg('path', { class: 'eq-band-fill', fill: `url(#${id})` });
        group.append(defs, fill); this.svg.append(group);
        this.bandCurves.push({ group, fill, gradient });
      }
      header.append(legend);
    }
    header.append(this.status);
    this.svg.append(this.curve);
    this.nodes = Array.from({length: model.count}, (_, band) => this.makeNode(band));
    const points = this.nodes.map((_, band) => model.point(this.defaults, band));
    this.axis = model.responseAxis ?? (model.responseRange ? {min: -model.responseRange, max: model.responseRange, step: 12} :
      gainAxis(points));
    const frequencies = model.frequencyBounds ?? points.map(point => point.hz);
    this.frequencyMin = model.fixedFrequencies ? Math.max(MIN_FREQUENCY, Math.round(Math.min(...frequencies) / 1.25)) : MIN_FREQUENCY;
    this.frequencyMax = model.fixedFrequencies ? Math.min(DISPLAY_LIMIT, Math.max(...frequencies) * 1.25) : DISPLAY_LIMIT;
    this.frequencyRatio = this.frequencyMax / this.frequencyMin;
    const help = document.createElement('p'); help.className = 'eq-graph-help';
    help.textContent = model.help;
    this.element.append(header, this.svg, help);
    this.onDocumentClick = event => {
      const active = this.nodes[this.selectedBand]?.node;
      if (active && !this.drag && !active.contains(event.target)) this.selectBand();
    };
    this.element.ownerDocument?.addEventListener('click', this.onDocumentClick, true);
    this.layout();
    if (typeof ResizeObserver !== 'undefined') {
      this.resize = new ResizeObserver(() => this.layout()); this.resize.observe(this.svg);
    }
  }
  makeNode(band) {
    const point = this.model.point(this.values, band);
    const frequencyOnly = this.model.frequencyOnly;
    const node = svg('g', { class: `eq-point eq-band-${band + 1}`, tabindex: 0, role: 'slider',
      'aria-label': frequencyOnly ? `${point.type} cutoff` : `Band ${band + 1}: ${point.frequencyStep ? 'frequency and gain' : 'gain'}`,
      'aria-valuemin': point.min, 'aria-valuemax': point.max,
      'aria-keyshortcuts': frequencyOnly ? 'ArrowLeft ArrowRight Alt+ArrowUp Alt+ArrowDown Home' : 'ArrowLeft ArrowRight ArrowUp ArrowDown Alt+ArrowUp Alt+ArrowDown Home' });
    const hit = svg('circle', { r: 23, class: 'eq-hit' }), dot = svg('circle', { r: 10, class: 'eq-dot' });
    const number = svg('text', { class: 'eq-number', y: 4, 'text-anchor': 'middle' }, band + 1);
    const readout = svg('text', { class: 'eq-point-label', y: -20, 'text-anchor': 'middle', 'aria-hidden': 'true' });
    const detailLabel = svg('text', { class: 'eq-point-label', y: 25, 'text-anchor': 'middle', 'aria-hidden': 'true' });
    node.append(hit, dot, number, readout, detailLabel); this.svg.append(node);
    node.addEventListener('click', () => this.selectBand(band));
    node.addEventListener('focus', () => this.selectBand(band));
    node.addEventListener('pointerdown', event => {
      if (event.button !== 0) return;
      this.selectBand(band);
      if (!this.allowed()) return;
      event.preventDefault(); event.stopPropagation(); node.focus({ preventScroll: true });
      // Cache geometry once; pointer movement must not force layout reads.
      const rect = this.svg.getBoundingClientRect();
      if (!rect.width || !rect.height) return;
      node.setPointerCapture(event.pointerId); this.begin(this.element);
      this.drag = { band, pointer: event.pointerId, x: event.clientX, y: event.clientY,
        scaleX: this.width / rect.width, scaleY: this.height / rect.height,
        plotWidth: this.plotWidth, plotHeight: this.plotHeight,
        fx: this.x(this.model.point(this.values, band).hz), gain: this.model.point(this.values, band).gain };
    });
    node.addEventListener('pointermove', event => {
      const drag = this.drag;
      if (!drag || drag.band !== band || drag.pointer !== event.pointerId || !this.allowed()) return;
      const x = drag.fx + (event.clientX - drag.x) * drag.scaleX;
      const deltaY = (event.clientY - drag.y) * drag.scaleY;
      const point = this.model.point(this.values, band);
      const motion = {hz: clamp(this.frequencyAt((x - 48) / drag.plotWidth), MIN_FREQUENCY, MAX_FREQUENCY)};
      if (!frequencyOnly) motion.gain = clamp(drag.gain - deltaY / drag.plotHeight * (this.axis.max - this.axis.min), point.min, point.max);
      this.preview = this.model.move(this.values, band, motion);
      this.commit(this.preview, true);
    });
    for (const type of ['pointerup', 'pointercancel', 'lostpointercapture']) node.addEventListener(type, event => {
      if (this.drag?.band === band && (event.pointerId === undefined || event.pointerId === this.drag.pointer)) this.stopDrag();
    });
    node.addEventListener('wheel', event => {
      if (!this.allowed() || this.drag || event.ctrlKey || !event.deltaY || !this.model.point(this.values, band).shape) return;
      event.preventDefault(); node.focus({ preventScroll: true });
      this.commit(this.model.move(this.values, band, {shape: event.deltaY < 0 ? 1 : -1, coarse: event.shiftKey}));
    }, { passive: false });
    node.addEventListener('keydown', event => {
      if (!this.allowed() || !['ArrowLeft', 'ArrowRight', 'ArrowUp', 'ArrowDown', 'Home'].includes(event.key)) return;
      event.preventDefault(); event.stopPropagation();
      const point = this.model.point(this.values, band), step = event.shiftKey ? 10 : 1;
      let motion;
      if (event.key === 'Home') motion = {reset: true};
      else if (event.altKey && ['ArrowUp', 'ArrowDown'].includes(event.key))
        motion = {shape: event.key === 'ArrowUp' ? 1 : -1, coarse: event.shiftKey};
      else if (['ArrowLeft', 'ArrowRight'].includes(event.key))
        motion = {hz: point.hz + (event.key === 'ArrowRight' ? 1 : -1) * (point.frequencyStep || 0) * step};
      else if (frequencyOnly) return;
      else motion = {gain: point.gain + (event.key === 'ArrowUp' ? 1 : -1) * (point.gainStep ?? .5) * step, step};
      this.commit(this.model.move(this.values, band, motion));
    });
    return { node, readout, detailLabel };
  }
  selectBand(band) {
    if (this.selectedBand === band) return;
    this.nodes[this.selectedBand]?.node.removeAttribute('data-selected');
    this.bandCurves[this.selectedBand]?.group.removeAttribute('data-selected');
    this.nodes[band]?.node.setAttribute('data-selected', 'true');
    this.bandCurves[band]?.group.setAttribute('data-selected', 'true');
    this.selectedBand = band;
  }
  allowed() { return this.editable && this.canEdit(); }
  commit(changes, dragging = false) {
    if (!this.allowed()) return;
    const edits = {};
    for (const [key, raw] of Object.entries(changes)) {
      const index = Number(key), value = this.model.quantize(index, raw, this.values);
      if (value !== this.values[index]) { this.values[index] = value; edits[index] = value; }
    }
    if (dragging) {
      // Smooth local preview is independent of MIDI quantization and feedback.
      this.requestDraw();
      if (Object.keys(edits).length) {
        Object.assign(this.pendingEdits, edits);
        const delay = DRAG_UPDATE_MS - (this.scheduler.now() - this.lastPublishedAt);
        if (delay <= 0) this.flushEdits();
        else if (this.publishTimer == null) this.publishTimer = this.scheduler.timer(() => {
          this.publishTimer = null; this.flushEdits();
        }, delay);
      }
    } else if (Object.keys(edits).length) { this.requestDraw(); this.change(edits); }
  }
  ownsParameter(index) { return !!this.drag && this.model.indices(this.drag.band).includes(index); }
  requestDraw() {
    if (this.frame == null) this.frame = this.scheduler.frame(() => {
      this.frame = null;
      this.draw();
    });
  }
  cancelDraw() {
    if (this.frame != null) { this.scheduler.cancelFrame(this.frame); this.frame = null; }
  }
  flushEdits(publish = true) {
    if (this.publishTimer != null) { this.scheduler.cancelTimer(this.publishTimer); this.publishTimer = null; }
    const edits = this.pendingEdits; this.pendingEdits = {};
    if (publish && this.allowed() && Object.keys(edits).length) {
      this.lastPublishedAt = this.scheduler.now(); this.change(edits);
    }
  }
  stopDrag(publish = true) {
    if (!this.drag) return;
    const {band} = this.drag;
    publish = publish && this.allowed();
    this.cancelDraw(); this.flushEdits(publish);
    this.drag = null; this.preview = null; this.draw(); this.end(this.element, publish, band);
  }
  destroy() {
    this.element.ownerDocument?.removeEventListener('click', this.onDocumentClick, true);
    this.stopDrag(false); this.flushEdits(false); this.cancelDraw(); this.resize?.disconnect();
  }
  x(hz) { return 48 + Math.log(hz / this.frequencyMin) / Math.log(this.frequencyRatio) * this.plotWidth; }
  frequencyAt(position) { return this.frequencyMin * this.frequencyRatio ** clamp(position, 0, 1); }
  y(db) {
    const { min, max } = this.axis;
    return 32 + (max - clamp(db, min, max)) / (max - min) * this.plotHeight;
  }
  layout() {
    const rect = this.svg.getBoundingClientRect?.();
    this.width = Math.max(320, rect?.width || 900); this.height = Math.max(220, rect?.height || 300);
    this.plotWidth = this.width - 72; this.plotHeight = this.height - 68;
    this.responseGrid = Array.from({length: 320}, (_, i) => ({
      x: (48 + i / 319 * this.plotWidth).toFixed(2), frequency: this.frequencyAt(i / 319)
    }));
    this.curveKey = null;
    this.svg.setAttribute('viewBox', `0 0 ${this.width} ${this.height}`);
    this.drawGrid();
    this.draw();
  }
  drawGrid() {
    this.grid.replaceChildren();
    this.grid.append(svg('text', { x: 40, y: 18, 'text-anchor': 'end' }, 'dB'));
    const { min, max, step } = this.axis;
    for (let db = Math.ceil(min / step) * step; db <= max; db += step) {
      const y = this.y(db);
      this.grid.append(svg('line', { x1: 48, x2: this.width - 24, y1: y, y2: y, class: db === 0 ? 'eq-zero' : '' }),
        svg('text', { x: 40, y: y + 4, 'text-anchor': 'end' }, `${db > 0 ? '+' : ''}${db}`));
    }
    const frequencies = this.width < 500 ? [20, 50, 100, 250, 1000, 5000, 18000] :
      [20, 50, 100, 250, 500, 1000, 2500, 5000, 10000, 18000];
    let end = 24;
    for (const hz of frequencies) {
      if (hz < this.frequencyMin || hz > this.frequencyMax) continue;
      const x = this.x(hz), label = hz >= 1000 ? `${hz / 1000}k` : String(hz);
      const halfWidth = label.length * 3.5;
      if (x - halfWidth < end + 5 || x + halfWidth > this.width - 8) continue;
      this.grid.append(svg('line', { x1: x, x2: x, y1: 32, y2: this.height - 36 }),
        svg('text', { x, y: this.height - 12, 'text-anchor': 'middle' }, label));
      end = x + halfWidth;
    }
  }
  update(values, { enabled = this.enabled, editable = this.editable } = {}) {
    if (this.defaults.some((_, i) => this.model.topology?.(i) && values?.[i] !== this.values[i])) this.stopDrag(false);
    const next = this.defaults.map((v, i) => this.ownsParameter(i) ? this.values[i] : values?.[i] ?? v);
    if (this.enabled === enabled && this.editable === editable && next.every((v, i) => v === this.values[i]) &&
        (this.lastAllowed === this.allowed()) && (!this.drag || this.allowed())) return;
    this.enabled = enabled; this.editable = editable;
    if (!this.allowed()) this.stopDrag(false);
    this.values = this.defaults.map((v, i) => this.ownsParameter(i) ? this.values[i] : values?.[i] ?? v);
    if (this.drag) this.requestDraw(); else this.draw();
  }
  setParameter(index, value) {
    if (this.ownsParameter(index) || this.values[index] === value) return;
    if (this.model.topology?.(index)) this.stopDrag(false);
    this.values[index] = value; this.requestDraw();
  }
  previewKnob(index, value) {
    if (this.drag || this.model.topology?.(index)) return;
    this.knobPreview = value === undefined ? null : {index, value};
    this.requestDraw();
  }
  setEnabled(enabled) { if (this.enabled !== enabled) { this.enabled = enabled; if (this.drag) this.requestDraw(); else this.draw(); } }
  drawResponse(visual, offset) {
    const response = this.model.prepare(visual);
    let samples = this.responseGrid;
    const individual = this.bandCurves.map((_, band) => {
      const point = this.model.point(visual, band);
      return point.gain ? { hz: point.hz, points: [] } : null;
    });
    const bandDb = individual.length ? new Float64Array(individual.length) : undefined;
    if (individual.some(Boolean)) {
      // Include each exact band frequency so the grid captures narrow bells.
      samples = [...samples, ...individual.filter(Boolean).map(({hz}) => ({
        x: this.x(hz).toFixed(2), frequency: hz,
      }))].sort((a, b) => a.frequency - b.frequency);
    }
    const points = samples.map(({x, frequency}) => {
      const total = response(frequency, bandDb);
      for (let band = 0; band < individual.length; band++) {
        if (individual[band]) individual[band].points.push(`${x},${this.y(bandDb[band] + offset).toFixed(2)}`);
      }
      return `${x},${this.y(total).toFixed(2)}`;
    }).join(' L');
    this.curve.setAttribute('d', 'M' + points);
    if (!individual.length) {
      const bottom = this.y(this.axis.min);
      this.fill.setAttribute('d', `M48,${bottom} L${points} L${this.width - 24},${bottom} Z`);
      return;
    }
    const baseline = this.y(offset);
    // The plot is logarithmic, so fade over the same span in octaves at every node.
    const fadeWidth = Math.log(8) / Math.log(this.frequencyRatio) * this.plotWidth;
    this.bandCurves.forEach(({fill, gradient}, band) => {
      const shape = individual[band];
      const path = shape?.points.join(' L');
      if (shape) {
        const center = this.x(shape.hz);
        gradient.setAttribute('x1', center - fadeWidth);
        gradient.setAttribute('x2', center + fadeWidth);
      }
      fill.setAttribute('d', path ? `M48,${baseline} L${path} L${this.width - 24},${baseline} Z` : '');
    });
  }
  draw() {
    this.cancelDraw(); this.lastAllowed = this.allowed();
    let visual = this.values;
    if (this.preview) visual = this.values.map((v, i) => this.preview[i] ?? v);
    else if (this.knobPreview) {
      visual = this.values.slice();
      visual[this.knobPreview.index] = this.knobPreview.value;
    }
    const key = this.model.curveKey ? this.model.curveKey(visual) : visual.join(',');
    const offset = this.model.plotOffset?.(visual) ?? 0;
    if (this.curveKey !== key) {
      this.drawResponse(visual, offset);
      this.curveKey = key;
    }
    const bypassed = String(!this.enabled);
    if (this.element.dataset.bypassed !== bypassed) {
      this.element.dataset.bypassed = bypassed;
      const description = 'Configured response · 48 kHz';
      this.status.textContent = this.enabled ? description : `Bypassed · ${description}`;
    }
    for (let band = 0; band < this.model.count; band++) {
      const cached = this.nodes[band], {node, readout, detailLabel} = cached;
      const point = this.model.point(this.values, band);
      const preview = visual === this.values ? point : this.model.point(visual, band);
      const x = this.x(preview.hz), y = this.y(preview.gain + offset);
      if (cached.x !== x || cached.y !== y) {
        node.setAttribute('transform', `translate(${x} ${y})`);
        cached.x = x; cached.y = y;
      }
      const {hz, gain, type, detail} = point;
      const frequency = frequencyReadout(hz), gainText = `${gain.toFixed(1)} dB`;
      const description = detail?.startsWith(type) ? detail : [type, detail].filter(Boolean).join(', ');
      const valueText = this.model.frequencyOnly ? frequency : `${frequency} · ${gainText}`;
      const spoken = `Band ${band + 1}, ${description.replaceAll(' · ', ', ')}, ${valueText.replaceAll(' · ', ', ')}`;
      if (cached.spoken !== spoken || cached.gain !== gain) {
        node.setAttribute('aria-valuenow', this.model.frequencyOnly ? hz : gain); node.setAttribute('aria-valuetext', spoken);
        node.setAttribute('data-off', String(Boolean(point.off) || (!this.model.frequencyOnly && gain === 0)));
        readout.textContent = valueText;
        detailLabel.textContent = detail ?? '';
        cached.spoken = spoken; cached.gain = gain;
      }
      const anchor = x < 110 ? 'start' : x > this.width - 110 ? 'end' : 'middle';
      if (cached.anchor !== anchor) {
        readout.setAttribute('text-anchor', anchor);
        detailLabel.setAttribute('text-anchor', anchor);
        cached.anchor = anchor;
      }
      if (cached.allowed !== this.lastAllowed) {
        node.setAttribute('aria-disabled', String(!this.lastAllowed)); node.setAttribute('tabindex', this.lastAllowed ? 0 : -1);
        cached.allowed = this.lastAllowed;
      }
    }
    if (this.drag) {
      const indices = this.model.indices(this.drag.band);
      for (const index of indices) this.previewChange(index, this.values[index], visual[index]);
    }
  }
}
