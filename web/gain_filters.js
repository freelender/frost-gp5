// GAIN (type 0) and HLPF (type 37) took the places of two pairs of effects: GAIN + BOOST (57) and HPF + LPF (38).
// effects.json describes the merged ones. A pedal with an earlier Frost still has the old pairs, with GAIN as 0..100
// (not decibels) and HPF with three settings, so the page follows the pedal it is connected to: the number of settings
// a block answers with (7E 14) says which of the two it has.
const OLD = {
  0: { short: 'GAIN', name: 'INPUT GAIN', category: 6, load: 3700, params: [{ name: 'GAIN', unit: '', min: 0, max: 100, step: 1, initial: 25, scale: 1 }] },
  37: { short: 'HPF', name: 'HIGH PASS FILTER', category: 6, load: 12800, code: [37, 288], params: [
    { name: 'FREQ', unit: 'HZ', min: 20, max: 18000, step: 10, initial: 80, scale: 1 },
    { name: 'Q', unit: '', min: 50, max: 200, step: 1, initial: 71, scale: 100 },
    { name: 'SLOPE', unit: '', min: 0, max: 1, step: 1, initial: 0, scale: 1, labels: ['12 DB', '24 DB'] }] },
};
const merged = new WeakMap();   // catalog -> its own entries and picker, to go back to
/** Whether `catalog` now describes the separate GAIN, BOOST, HPF and LPF of an earlier Frost. */
export const isOld = catalog => merged.has(catalog);
/** Which ones a pedal has, from a block it reported: true = the old pairs, false = merged, null = the block does not tell. */
export function oldPair(type, count) {
  if (type === 38 || type === 57) return true;
  if (type === 0) return count === 1 ? true : count === 2 ? false : null;
  if (type === 37) return count === 3 ? true : count === 6 ? false : null;
  return null;
}
/** Make `catalog` describe the old pairs or the merged effects. Returns whether anything changed. */
export function useOldPairs(catalog, old) {
  if (!catalog || old == null || old === isOld(catalog)) return false;
  if (old) {
    merged.set(catalog, { 0: catalog.effects[0], 37: catalog.effects[37], picker: catalog.picker });
    Object.assign(catalog.effects, OLD);
    const after = (list, type, add) => list.includes(type) && !catalog.picker.flat().includes(add) ? list.flatMap(t => t === type ? [t, add] : [t]) : list;
    catalog.picker = catalog.picker.map(list => after(after(list, 37, 38), 40, 57));   // LPF beside HPF, BOOST beside RANGER, as they were
  } else {
    const m = merged.get(catalog); catalog.effects[0] = m[0]; catalog.effects[37] = m[37]; catalog.picker = m.picker; merged.delete(catalog);
  }
  return true;
}
// Settings added at the end of an effect: BREAK (12) and MOUSE (15) got a switch as their fourth setting, and the
// guitar models INSTR (GTR / BASS) as their last. A pedal with an earlier Frost answers a block with fewer settings.
const SWITCHED = { 12: [3], 15: [3] };   // earlier counts besides the one without INSTR
const whole = new WeakMap();   // the entry without its trailing settings -> the whole one
/** Show only the settings the pedal's block has (count = its settings): the switch of BREAK or MOUSE, INSTR.
 *  Returns whether anything changed. */
export function fitSwitch(catalog, type, count) {
  const now = catalog?.effects[type];
  if (!now || !count) return false;
  const e = whole.get(now) || now, allowed = [...(SWITCHED[type] || [])];
  if (e.params[e.params.length - 1]?.name === 'INSTR') allowed.push(e.params.length - 1);
  if (count !== e.params.length && !allowed.includes(count)) return false;
  if (count === now.params.length) return false;
  if (count === e.params.length) { catalog.effects[type] = e; return true; }
  const old = { ...e, params: e.params.slice(0, count) }; whole.set(old, e); catalog.effects[type] = old;
  return true;
}
/** Back to the effects of effects.json, before another pedal is read. */
export function wholeCatalog(catalog) {
  for (const t in catalog?.effects || {}) if (whole.has(catalog.effects[t])) catalog.effects[t] = whole.get(catalog.effects[t]);
  return [useOldPairs(catalog, false), useEqSuite(catalog, true)].some(Boolean);
}
// The 48 kHz firmware up to 0.5.1 has fewer equalizers than effects-48k.json: EQ has three knobs of 0..100, HLPF two
// slopes, CALIEQ is an effect of its own, and there is no EQ-3, EQ-5, EQ-7, PEQ or LHSHELF. EQ-9 and BASSEQ have LEVEL last.
const NEW_EQS = [117, 118, 119, 120, 121, 122], PLOT = ['eq_range', 'eq_level', 'eq_instr', 'eq_bands', 'eq_bass_bands', 'alias'];
const without = e => Object.fromEntries(Object.entries(e).filter(([k]) => !PLOT.includes(k)));
const levelLast = ({ params: [level, ...bands] }) => [...bands, level];
const beforeEqs = e => ({
  2: { short: 'EQ', name: 'THREE BAND EQ', category: e[2].category, load: 4900,
    params: ['BASS', 'MID', 'TREBLE'].map(name => ({ name, unit: '', min: 0, max: 100, step: 1, initial: 50, scale: 1 })) },
  31: { ...without(e[31]), code: [31, 392], params: levelLast(e[31]) },
  37: { ...e[37], load: 12700, code: [37, 704], params: e[37].params.map((p, i) => (i < 4 ? p : { ...p, max: 1, labels: p.labels.slice(0, 2) })) },
  59: { ...without(e[59]), load: 14000, code: [59, 992] },
  116: { ...e[116], load: 21100, code: [116, 408], eq_level: 7, params: levelLast(e[116]) },
});
const suites = new WeakMap();   // catalog -> its own entries and picker while it describes the earlier equalizers
/** Whether `catalog` describes the equalizers of effects-48k.json (EQ-3 with LEVEL and INSTR, EQ-5 and the others). */
export const hasEqSuite = catalog => !!catalog?.effects[117]?.peq_bands && !suites.has(catalog);
/** Which equalizers a pedal has, from a block it reported: true = the new ones, false = the earlier, null = it does not tell. */
export const eqSuiteOf = (type, count) => (NEW_EQS.includes(type) ? true : type !== 2 ? null : count === 5 ? true : count === 3 ? false : null);
/** Make `catalog` describe the new equalizers or those up to 0.5.1. Returns whether anything changed. */
export function useEqSuite(catalog, has) {
  if (!catalog || has == null || has === !suites.has(catalog) || (!has && !catalog.effects[117]?.peq_bands)) return false;
  if (has) {
    const now = suites.get(catalog); Object.assign(catalog.effects, now.effects); catalog.picker = now.picker; suites.delete(catalog);
    return true;
  }
  for (const t of [59, 116]) if (whole.has(catalog.effects[t])) catalog.effects[t] = whole.get(catalog.effects[t]);
  const old = beforeEqs(catalog.effects);
  suites.set(catalog, { picker: catalog.picker, effects: Object.fromEntries(Object.keys(old).map(t => [t, catalog.effects[t]])) });
  Object.assign(catalog.effects, old);
  catalog.picker = catalog.picker.map(list => (list.includes(117) ? [...list.filter(t => !NEW_EQS.includes(t)), 59] : list));
  return true;
}
// Presets keep EQ-3, EQ-9 and BASSEQ as Frost 0.5.1 saved them (so either version plays the other's presets): the bands,
// LEVEL, then INSTR. Their knobs start with INSTR and LEVEL. engine/graphic_eq.h frost_graphic_stored does the same.
const BANDS_FIRST = { 2: { bands: 3, first: 2, flat: 1 }, 31: { bands: 9, first: 1, flat: 0 }, 116: { bands: 7, first: 1, flat: 0 } };
const bandsFirst = (type, catalog) => (hasEqSuite(catalog) ? BANDS_FIRST[type] : undefined);
/** Whether a preset keeps a block of `type` otherwise than the pedal shows it, whatever units its values are in. */
export const storedOtherwise = (type, catalog) => !!catalog?.effects[type]?.alias || !!bandsFirst(type, catalog);
/** Values in the order of the knobs -> the order a preset keeps them in: the inverse of playedBlock for these equalizers. */
export function storedValues(type, v, catalog) {
  const e = bandsFirst(type, catalog);
  return e && v.length === e.bands + e.first ? [...v.slice(e.first), ...v.slice(0, e.first).reverse()] : v;
}
/** What a pedal with the merged effects plays for a block of an earlier preset: { type, values }, floats as stored
 *  (firmware/controller/preset_store.h store_record_to_words does the same when it loads one). */
export function playedBlock(type, v, catalog) {
  const alias = catalog?.effects[type]?.alias;
  if (alias === 118) return { type: alias, values: [v[6] ?? 0, v[5] ?? 0, ...Array.from({length: 5}, (_, i) => v[i] ?? 0)] };
  const eq = bandsFirst(type, catalog);   // what the record does not have: LEVEL 0 dB, INSTR GTR
  if (eq) return { type, values: [...Array.from({ length: eq.first }, (_, i) => v[eq.bands + eq.first - 1 - i] ?? 0), ...Array.from({ length: eq.bands }, (_, i) => v[i] ?? eq.flat)] };
  if (type === 38) return { type: 37, values: [20, 0.71, v[0] ?? 8000, v[1] ?? 0.71, 0, v[2] ?? 0] };
  if (type === 37 && v.length <= 3) return { type, values: [v[0] ?? 80, v[1] ?? 0.71, 18000, 0.71, v[2] ?? 0, v[2] ?? 0] };
  if (type === 57) return { type: 0, values: [v[0] ?? 0, v[1] ?? 0] };
  if (type === 0 && v.length < 2) { const g = v[0] ?? 1; return { type, values: [g > 0.0001 ? Math.max(-24, Math.min(24, 20 * Math.log10(g))) : -24, 0] }; }
  return { type, values: v };
}
