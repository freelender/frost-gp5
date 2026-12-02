// The knobs of the Studio pedals. Every effect keeps one look, picked from its short code, so a board mixes looks and a
// pedal never changes its own. A look is drawn on a 48 x 48 grid by two functions (x, y) => colour or null, x and y from
// the centre (y down): `base` stays still, `turn` is drawn pointing up and is rotated around `pivot`.
import { KNOB_ART } from './knob_art.js?v=1.13.0';
const N = 48, cache = new Map();
/** The look of an effect: an id of KNOB_ART, or null for the cream knob (knob.png). */
export function knobLook(key, art = KNOB_ART) {
  const ids = [null, ...Object.keys(art)];
  let h = 2166136261; for (const c of String(key || '')) h = Math.imul(h ^ c.charCodeAt(0), 16777619) >>> 0;
  h ^= h >>> 15; h = Math.imul(h, 2246822519) >>> 0; h ^= h >>> 13;
  return ids[(h >>> 0) % ids.length];
}
/** One layer as a data URI: a bitmap (two pixels per grid pixel), which the browser scales down smoothly to the small
 *  knobs of a board. Without a canvas (tests), an SVG of rectangles. */
function layer(id, part, art) {
  const k = `${id}/${part}`; if (art === KNOB_ART && cache.has(k)) return cache.get(k);
  const runs = [];
  for (let r = 0; r < N; r++) for (let c = 0; c < N;) {
    const at = q => art[id][part](q - N / 2 + 0.5, r - N / 2 + 0.5) || null, fill = at(c); let e = c + 1;
    while (e < N && at(e) === fill) e++;
    if (fill) runs.push([c, r, e - c, fill]);
    c = e;
  }
  const cv = globalThis.document?.createElement?.('canvas'), g = cv?.getContext?.('2d'); let uri;
  if (g?.fillRect && cv.toDataURL) {
    cv.width = cv.height = N * 2;
    for (const [x, y, w, fill] of runs) { g.fillStyle = fill; g.fillRect(x * 2, y * 2, w * 2, 2); }
    uri = cv.toDataURL('image/png');
  } else uri = 'data:image/svg+xml,' + encodeURIComponent(`<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 ${N} ${N}'>` + runs.map(([x, y, w, fill]) => `<rect x='${x}' y='${y}' width='${w}' height='1' fill='${fill}'/>`).join('') + '</svg>');
  if (art === KNOB_ART) cache.set(k, uri);
  return uri;
}
const pivotOf = a => [0, 1].map(i => (a.pivot?.[i] || 0) / N);
/** The working knob (board): the turning layer carries .knob-sprite, which css rotates with the value. */
export function knobHtml(key, png, art = KNOB_ART) {
  const id = knobLook(key, art), img = (src, cls, st = '') => `<img class="${cls}" src="${src}" alt="" draggable="false"${st}>`;
  if (!id) return img(png, 'knob-sprite');
  const [px, py] = pivotOf(art[id]).map(v => (50 + v * 100).toFixed(2));
  return img(layer(id, 'base', art), 'knob-base') + img(layer(id, 'turn', art), 'knob-sprite', ` style="transform-origin:${px}% ${py}%"`);
}
/** The still knob (library cards): svg images in a box of size k at (x, y), turned by `deg`. */
export function knobImages(key, png, x, y, k, deg, art = KNOB_ART) {
  const id = knobLook(key, art), [px, py] = id ? pivotOf(art[id]) : [0, 0];
  const img = (src, tr = '') => `<image href="${src}" x="${x}" y="${y}" width="${k}" height="${k}"${tr}/>`;
  const turn = ` transform="rotate(${deg.toFixed(1)} ${x + k * (0.5 + px)} ${y + k * (0.5 + py)})"`;
  return id ? img(layer(id, 'base', art)) + img(layer(id, 'turn', art), turn) : img(png, turn);
}
