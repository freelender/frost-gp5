// Interaction pattern follows Mic Mechanic X's EQ view: drag frequency/gain,
// scroll Q or Shelf, arrows for frequency/gain and Alt+arrows for Q. No audio access.
// Response math mirrors effects/parametric_eq's TPT state-variable sections.
import { EqView, frequencyPosition, positionFrequency } from './eq_visualizer.js?v=1.21.24';
const FS = 48000;
const TYPES = ['Bell', 'Low Shelf', 'High Shelf'];
export const DEFAULTS = [0, 71, 250, 0, 71, 1000, 0, 71, 4000, 0];
const clamp = (x, lo, hi) => Math.max(lo, Math.min(hi, x));
const countBands = values => Math.max(1, (values.length - 1) / 3);
export const isShelf = (shelves, band, count = 3) => shelves >= count || (shelves >= 1 && band === 0) || (shelves >= 2 && band === count - 1);
export function newLastShelfShape(values, shelves, count) {
  const shape = 3 * count - 2;
  return count > 1 && shelves >= 2 && values[0] < 2 && values[shape] > 1 ? shape : null;
}
export const bandType = (values, band) => isShelf(values[0], band, countBands(values)) ? (values[band * 3 + 1] === 1 ? 2 : 1) : 0;
export function peqValue(values, index, raw = values[index]) {
  if (index > 0 && index % 3 === 1) return isShelf(values[0], (index - 1) / 3, countBands(values)) ? (raw === 1 ? 1 : 0) : raw < 25 ? 71 : raw;
  return raw;
}
export function peqParameter(p, index, values = DEFAULTS) {
  if (!/^B[123] Q\/SHAPE$/.test(p.name || '')) return p;
  const band = (index - 1) / 3;
  return isShelf(values[0], band, countBands(values))
    ? {...p, name: `B${band + 1} Shelf`, min: 0, max: 1, step: 1, initial: 0, scale: 1, labels: ['LOW', 'HIGH']}
    : {...p, name: `B${band + 1} Q`, min: 25, max: 1000, step: 5, initial: 71, scale: 100};
}
export { frequencyPosition, positionFrequency };
export function quantizeParameter(index, value, values = DEFAULTS) {
  if (!index) return clamp(Math.round(value), 0, countBands(values));
  if (index % 3 === 1) return isShelf(values[0], (index - 1) / 3, countBands(values)) ? clamp(Math.round(value), 0, 1) : clamp(Math.round(value), 25, 1000);
  if (index % 3 === 2) {
    if (value <= 20 || value >= 18000) return clamp(Math.round(value), 20, 18000);
    const current = values[index];
    return clamp(current + Math.round((value - current) / 10) * 10, 20, 18000);
  }
  return clamp(Math.round(value), -180, 180);
}
const bellQ = raw => raw < 25 ? 71 : raw;
function prepareBand(values, band, type = bandType(values, band), gainLimit = 18, shelfQ = Math.SQRT1_2) {
  const at = band * 3;
  const hz = clamp(values[at + 2], 20, 18000), db = clamp(values[at + 3] / 10, -gainLimit, gainLimit);
  const q = type ? shelfQ : clamp(bellQ(values[at + 1]) / 100, .25, 10);
  return prepareSection(type, hz, q, db);
}
export function prepareSection(type, hz, q, db) {
  if (!db) return null;
  const A = 10 ** (db / 40);
  let g = Math.tan(Math.PI * hz / FS), k = 1 / q, m0 = 1, m1 = 0, m2 = 0;
  if (type === 0) { k /= A; m1 = k * (A * A - 1); }
  else if (type === 1) { g /= Math.sqrt(A); m1 = k * (A - 1); m2 = A * A - 1; }
  else if (type === 2) { g *= Math.sqrt(A); m0 = A * A; m1 = k * (1 - A) * A; m2 = 1 - A * A; }
  else return null;
  return {g, k, m0, m1, m2};
}
export function sectionDb(section, warpedFrequency) {
  if (!section) return 0;
  const {g, k, m0, m1, m2} = section;
  const r = warpedFrequency / g, real = 1 - r * r, imaginary = k * r;
  const nr = m0 * real + m2, ni = m0 * imaginary + m1 * r;
  return 10 * Math.log10(Math.max(1e-24, (nr * nr + ni * ni) / (real * real + imaginary * imaginary)));
}
export function bandResponseDb(values, band, frequency) {
  return sectionDb(prepareBand(values, band), Math.tan(Math.PI * frequency / FS));
}
export function responseDb(values, frequency) {
  let total = 0;
  for (let band = 0; band < countBands(values); band++) total += bandResponseDb(values, band, frequency);
  return total;
}

// The renderer only sees points, parameter edits and a prepared response function.
export function createParametricEqModel(defaults, name, {
  count = countBands(defaults), gainLimit = 18, shelfAt = (values, band) => isShelf(values[0], band, count),
  shelfQAt = () => Math.SQRT1_2
} = {}) {
  const bandIndices = Array.from({length: count}, (_, i) => i);
  const typeAt = (values, band) => shelfAt(values, band) ? (values[band * 3 + 1] === 1 ? 2 : 1) : 0;
  // Cascaded bands can add their full gains at the same frequency.
  const responseRange = Math.ceil((count * gainLimit + 6) / 12) * 12;
  return {
    defaults, count, name,
    bandResponses: true,
    responseAxis: {min: -responseRange, max: responseRange, step: responseRange <= 24 ? 6 : 12},
    help: 'Drag: frequency / gain · Scroll: Q / Shelf · ← →: 10 Hz · ↑ ↓: 0.1 dB · Alt + ↑ ↓: Q / Shelf · Shift: larger steps · Home: 0 dB',
    quantize(index, value, values) {
      if (index % 3 === 1) return shelfAt(values, (index - 1) / 3) ? clamp(Math.round(value), 0, 1) : clamp(Math.round(value), 25, 1000);
      if (index && index % 3 === 0) return clamp(Math.round(value), -gainLimit * 10, gainLimit * 10);
      return quantizeParameter(index, value, values);
    },
    topology: index => index === 0,
    indices: band => [band * 3 + 2, band * 3 + 3],
    point(values, band) {
      const at = band * 3, type = typeAt(values, band);
      return {hz: values[at + 2], gain: values[at + 3] / 10, type: TYPES[type],
        detail: type ? TYPES[type] : `Q ${(bellQ(values[at + 1]) / 100).toFixed(2)}`,
        min: -gainLimit, max: gainLimit, frequencyStep: 10, gainStep: .1, shape: true};
    },
    move(values, band, {hz, gain, shape, reset, coarse = false}) {
      const at = band * 3, edits = {};
      if (hz !== undefined) edits[at + 2] = hz;
      if (gain !== undefined || reset) edits[at + 3] = reset ? 0 : gain * 10;
      if (shape !== undefined) edits[at + 1] = shelfAt(values, band) ? (shape > 0 ? 1 : 0) : bellQ(values[at + 1]) + shape * (coarse ? 50 : 5);
      return edits;
    },
    curveKey: values => bandIndices.map(band => {
      const at = band * 3;
      const type = typeAt(values, band);
      return values[at + 3] === 0 ? 'flat' : [type, ...values.slice(at + 1, at + 4), type ? shelfQAt(values, band) : ''].join(',');
    }).join('|'),
    prepare(values) {
      const bands = bandIndices.map(band => prepareBand(values, band, typeAt(values, band), gainLimit, shelfQAt(values, band)));
      return (frequency, bandDb) => {
        const warped = Math.tan(Math.PI * frequency / FS);
        let total = 0;
        for (let band = 0; band < bands.length; band++) {
          const db = sectionDb(bands[band], warped);
          if (bandDb) bandDb[band] = db;
          total += db;
        }
        return total;
      };
    }
  };
}

export const parametricEqModel = createParametricEqModel(DEFAULTS, '3-Band Parametric EQ');

// Retain the dedicated entry point for callers that only need PEQ.
export class ParametricEqView extends EqView {
  constructor(options) { super({...options, model: parametricEqModel}); }
}
