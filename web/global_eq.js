import { EqView } from './eq_visualizer.js?v=1.21.25';
import { LiveView } from './live.js?v=1.21.25';
import { createParametricEqModel } from './parametric_eq.js?v=1.21.25';

export const GLOBAL_EQ_COMMAND = 0x24;
const SHELF_MASKS = [0, 1, 5, 7];
const BAND_FIELDS = ['gain', 'hz', 'q', 'shape'];
const LIMITS = [[-120, 120], [20, 18000], [25, 1000], [1, 2]];
const POWER = 10;
const CONTROL_ID = 'global-eq';
const el = (tag, className, text) => {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== undefined) node.textContent = text;
  return node;
};
const u16 = (bytes, index) => bytes[index] | bytes[index + 1] << 8;
const shelfAt = (values, band) => !!(values[0] & (1 << band));

export function defaultGlobalEq() {
  return { enabled: false, bands: [250, 791, 2500].map((hz, i) => ({ hz, q: 71, gain: 0, shape: [1, 0, 2][i] })) };
}

export function globalEqReply(state) {
  return Uint8Array.from([0x7e, GLOBAL_EQ_COMMAND, 1, Number(state.enabled),
    ...state.bands.flatMap(({hz, q, gain, shape}) => [hz & 255, hz >> 8, q & 255, q >> 8, gain, shape])]);
}

function parseGlobalEq(reply) {
  if (reply?.length !== 22 || reply[0] !== 0x7e || reply[1] !== GLOBAL_EQ_COMMAND || reply[2] !== 1 || reply[3] > 1) return null;
  const bands = Array.from({length: 3}, (_, band) => {
    const at = 4 + 6 * band;
    return { hz: u16(reply, at), q: u16(reply, at + 2), gain: reply[at + 4] << 24 >> 24, shape: reply[at + 5] };
  });
  if (bands.some(({hz, q, gain, shape}) => hz < 20 || hz > 18000 || q < 25 || q > 1000 || Math.abs(gain) > 120 || shape > 2)) return null;
  return { enabled: !!reply[3], bands };
}

export function editGlobalEq(state, index, value) {
  if (!Number.isInteger(index) || !Number.isInteger(value)) return null;
  if (index === 0) return value === 0 || value === 1 ? {...state, enabled: !!value} : null;
  if (index === 1) {
    const mask = SHELF_MASKS[value];
    if (mask === undefined) return null;
    return {...state, bands: state.bands.map((band, i) => ({...band, shape: mask & (1 << i) ? band.shape || (i === 2 ? 2 : 1) : 0}))};
  }
  if (index < 2 || index >= 14) return null;
  const band = Math.floor((index - 2) / 4), field = (index - 2) % 4;
  const [min, max] = LIMITS[field], current = state.bands[band];
  if (value < min || value > max || (field === 2 && current.shape) || (field === 3 && !current.shape)) return null;
  const bands = state.bands.slice();
  bands[band] = {...current, [BAND_FIELDS[field]]: value};
  return {...state, bands};
}

export function globalEqValues({bands}) {
  const mask = bands.reduce((bits, band, i) => bits | (band.shape ? 1 << i : 0), 0);
  return [mask, ...bands.flatMap(({hz, q, gain, shape}) => [shape ? shape - 1 : q, hz, gain]), ...bands.map(band => band.q)];
}
export const globalEqModel = createParametricEqModel(globalEqValues(defaultGlobalEq()), 'Global EQ', {
  count: 3, gainLimit: 12, shelfAt, shelfQAt: (values, band) => values[10 + band] / 100,
});

function editFromControl(state, index, value) {
  if (index === POWER) return [0, value];
  if (index === 0) return [1, value];
  const band = Math.floor((index - 1) / 3), control = (index - 1) % 3;
  const shelf = control === 0 && state.bands[band].shape;
  const field = shelf ? 3 : [2, 1, 0][control];
  return [2 + 4 * band + field, shelf ? value + 1 : value];
}

function controls(values) {
  const shelves = SHELF_MASKS.includes(values[0]) ? ['0', '1', '2', '3'] : ['0', '1', '2', '3', 'Custom'];
  const params = [{name: 'SHELVES', min: 0, max: shelves.length - 1, step: 1, initial: 2, labels: shelves}];
  for (let band = 0; band < 3; band++) {
    const name = `B${band + 1}`, shelf = shelfAt(values, band);
    params.push(
      shelf ? {name: `${name} Shelf`, min: 0, max: 1, step: 1, initial: Number(band === 2), labels: ['LOW', 'HIGH']}
        : {name: `${name} Q`, min: 25, max: 1000, step: 5, scale: 100, initial: 71},
      {name: `${name} FREQ`, unit: 'HZ', min: 20, max: 18000, step: 10, scale: 1, initial: globalEqModel.defaults[2 + 3 * band]},
      {name: `${name} GAIN`, unit: 'DB', min: -120, max: 120, step: 1, scale: 10, initial: 0});
  }
  return params;
}

export class GlobalEqView {
  constructor(root) {
    this.root = root;
    this.status = root.querySelector('[role="status"]');
    this.inspector = root.querySelector('.inspector');
  }
  attach(device) {
    if (this.session?.device === device || (!this.session && !device)) return;
    clearTimeout(this.timer);
    this.finishKnobDrag?.();
    this.eqGraph?.view.destroy();
    this.eqGraph = null; this.controlDrag = null; this.state = null;
    this.inspector.replaceChildren();
    this.session = device ? { device, pending: new Map() } : null;
    if (this.active) this.refresh();
  }
  show(active) {
    if (this.active === active) return;
    if (!active) { this.finishKnobDrag?.(); this.eqGraph?.view.stopDrag(); }
    this.active = active;
    if (active) this.refresh();
  }
  announce(message) { this.status.textContent = message; this.status.hidden = !message; }
  refresh() {
    if (!this.session) { this.announce('Connect a GP-5 running Frost to edit Global EQ.'); return; }
    if (!this.state) this.announce('Reading Global EQ…');
    this.schedule(0);
  }
  schedule(delay) {
    clearTimeout(this.timer);
    this.timer = setTimeout(() => this.exchange(this.session), delay);
  }
  async exchange(session) {
    if (!session || session.running || (!this.active && !session.pending.size)) return;
    if (this.paused) return;
    session.running = true;
    const edits = [...session.pending];
    session.pending.clear();
    let reply, failed = false;
    try {
      for (const [index, value] of edits) {
        reply = await session.device.ask([0x7e, GLOBAL_EQ_COMMAND, index, value & 255, value >> 8 & 255]);
        if (session !== this.session) return;
        if (!parseGlobalEq(reply)) failed = true;
      }
      if (failed || (!edits.length && !this.controlDrag)) reply = await session.device.ask([0x7e, GLOBAL_EQ_COMMAND]);
      if (session !== this.session) return;
      const state = parseGlobalEq(reply);
      if (state?.enabled) this.wasOn = true;
      const noRoom = this.wasOn && state && !state.enabled && !session.pending.size && this.state?.enabled;   // the pedal switched it off itself
      if (state && !state.enabled) this.wasOn = false;
      if (!session.pending.size && !this.controlDrag && state) {
        this.apply(state);
        if (failed) this.announce('The pedal did not confirm a Global EQ change.');
        else if (noRoom) this.announce('Global EQ was switched off on the pedal. If the pedal showed DSP LIMIT, this chain leaves no room for it.');
        else if (state.enabled || !this.status.textContent.startsWith('Global EQ was')) this.announce('');
      } else if (!this.state || failed) {
        this.announce(this.state ? 'The pedal did not confirm a Global EQ change.' : 'Global EQ requires newer Frost firmware.');
      }
    } catch {
      if (session === this.session) this.announce('Could not read Global EQ from the pedal.');
    } finally {
      session.running = false;
      if (session === this.session && (this.active || session.pending.size)) this.schedule(session.pending.size ? 100 : 500);
    }
  }
  queue(_slot, index, value) {
    const session = this.session;
    if (!session || !this.active || !this.state) return;
    const [wireIndex, wireValue] = editFromControl(this.state, index, value);
    const state = editGlobalEq(this.state, wireIndex, wireValue);
    if (!state) return;
    const first = !session.pending.size;
    session.pending.set(wireIndex, wireValue);
    this.apply(state);
    if (first && !session.running) this.schedule(100);
  }
  pause(paused) {
    if (this.paused === paused) return;
    this.paused = paused;
    if (!paused && (this.active || this.session?.pending.size)) this.schedule(0);
  }
  workbenchToggleField(...args) { return LiveView.prototype.workbenchToggleField.call(this, ...args); }
  apply(state) {
    const oldMask = this.state ? globalEqValues(this.state)[0] : -1;
    this.state = state;
    const values = globalEqValues(state);
    const shown = values.slice(0, POWER);
    const count = SHELF_MASKS.indexOf(values[0]);
    shown[0] = count < 0 ? 4 : count;
    if (!this.eqGraph) {
      const graph = new EqView({model: globalEqModel, values, enabled: state.enabled,
        canEdit: () => this.active && !!this.session,
        change: edits => { for (const [index, value] of Object.entries(edits)) this.queue(0, Number(index), value); },
        begin: element => { this.finishKnobDrag?.(); this.controlDrag = element; },
        end: () => { this.controlDrag = null; this.apply(this.state); },
        previewChange: (index, value, preview) => this.syncControl(index, value, preview),
      });
      this.eqGraph = {slot: CONTROL_ID, view: graph};
      const head = el('div', 'inspectorhead');
      const actions = el('div', 'headbtns');
      this.powerButton = el('button', 'btn ghost small workbench-power');
      this.powerButton.type = 'button';
      this.powerButton.setAttribute('role', 'switch');
      this.powerButton.setAttribute('aria-label', 'Global EQ power');
      this.powerButton.onclick = () => this.queue(CONTROL_ID, POWER, Number(!this.state.enabled));
      this.powerLight = el('span', 'stripled');
      this.powerText = el('span');
      this.powerButton.append(this.powerLight, this.powerText);
      actions.append(this.powerButton);
      head.append(el('h2', '', 'Global EQ'), actions);
      this.knobs = el('div', 'knobrow');
      const box = el('fieldset', 'pedalface workbench-controls');
      box.setAttribute('aria-label', 'Global EQ controls');
      box.append(this.knobs);
      this.inspector.append(head, box, graph.element);
    }
    if (oldMask !== values[0]) {
      const params = controls(values);
      this.knobs.style.setProperty('--n', params.length);
      this.knobs.replaceChildren(...params.map((p, i) => LiveView.prototype.field.call(this, CONTROL_ID, i, p, shown[i])));
    }
    this.powerButton.setAttribute('aria-checked', String(state.enabled));
    this.powerLight.className = state.enabled ? 'stripled lit' : 'stripled';
    this.powerText.textContent = state.enabled ? 'ON' : 'OFF';
    this.eqGraph.view.update(values, {enabled: state.enabled});
    shown.forEach((value, index) => this.syncControl(index, value));
  }
  syncControl(index, value, preview) {
    const input = this.knobs.querySelector(`[data-p="${index}"]`);
    if (!input || input === this.controlDrag) return;
    const changed = Number(input.value) !== value;
    if (changed) input.value = value;
    if (changed || preview !== undefined) input.dispatchEvent(new CustomEvent('sync', {detail: preview}));
  }
}
