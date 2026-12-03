// "Skin · Color": the Studio skin with data-gear="color". Painted pedals made from the user's renders (web/gear/color,
// made by the kit's tools/make_color_pedals.py): the enclosure in the category's colour, always the same knob, white
// labels, a small LED, a white pictogram in the middle (color_icons.js) and the name at the bottom left. real.js asks
// this module for everything when the gear is "color"; the board code (live.js) is the same as for the realistic pedals.
// Units are millimetres: an enclosure is 66 mm wide (99 mm for many controls) and 117.5 mm tall.
import { ICONS } from './color_icons.js?v=1.13.0';
import { realDisplaySvg, switchText } from './real.js?v=1.13.0';

const V = '1.13.0', pic = n => `gear/color/${n}.webp?v=${V}`, realPic = n => `gear/real/${n}.webp?v=${V}`;
// widths: S one knob, N most effects, W many controls, XS a free place
export const CSIZES = { S: 48, N: 66, W: 99, XS: 34 }, CTOP = 0.6, CBODY = 117.5, CTALL = CTOP + CBODY + 1.2;
export const colorShape = size => [(CSIZES[size] || CSIZES.N) / CTALL, 1];
const esc = s => String(s).replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' })[c]);
const img = (src, x, y, w, h, more = '') => `<image href="${src}" x="${x.toFixed(2)}" y="${y.toFixed(2)}" width="${w.toFixed(2)}" height="${h.toFixed(2)}"${more}/>`;
const KEEP = new Set(['BBD', 'NAM', 'IR', 'EQ', 'OD', 'US', 'FCM', 'DB', 'MS', 'HZ']);
/** A knob's name as printed: "E.Level", "Low Cut", "Treble". */
export const knobLabel = p => String(p.name).toLowerCase().replace(/(^|[\s.-])([a-z])/g, (m, a, b) => a + b.toUpperCase()).replace(/\b(\w+)\b/g, w => (KEEP.has(w.toUpperCase()) ? w.toUpperCase() : w)).slice(0, 10);

// ---- what goes where ----------------------------------------------------------------------------------------------
const displayParam = eff => (eff?.category === 2 ? (eff.params || []).findIndex(p => p.name === 'TIME' && /MS/i.test(p.unit || '')) : -1);
export function colorLayout(eff, graphicEq) {
  const params = eff?.params || [];
  if (graphicEq) return { knobs: [], toggles: [], rest: [], sliders: params.map((p, i) => i), size: 'W', display: -1 };
  if (eff?.short === 'IR') return { knobs: [0, 1, 2], toggles: [], rest: [], sliders: [], size: 'N', display: -1 };
  const knobs = [], toggles = [], rest = [], display = displayParam(eff);
  params.forEach((p, i) => {
    if (eff.short === 'NAM' && i === 0) return;   // the model: live.js modelField, in the "more" popover
    (!p.labels ? (knobs.length < 8 ? knobs : rest) : p.labels.length === 2 && toggles.length < 2 ? toggles : rest).push(i);
  });
  return { knobs, toggles, rest, sliders: [], size: display >= 0 ? 'N' : knobs.length > 4 ? 'W' : knobs.length === 1 && toggles.length <= 1 ? 'S' : 'N', display };
}
/** Knob boxes are 1.044 times the skirt (the picture's margin). `up`: the label above the knob, else below it. */
const KB = 1.044, RING = 0.72;
/** The wide pedals (99 mm) have no LED between the rows: two rows of knobs over the whole upper area (names 5.5 to 55.5 mm), as big
 * as the width of the row and the height allow (the ring of dots, radius 0.72 of the skirt, of one knob never reaches the next). */
export function wideKnobs(n, W) {
  // the rows are a whole ring of dots plus `vgap` apart, so the dots of one row never touch the other's
  const per = Math.ceil(n / 2), top = 5.5, area = 52.5, name = 3.9, gap = 1.8, vgap = 3.5;
  const R = Math.min((area - vgap - 2 * name) / 4, (W - 9 - 1.8 * (per - 1)) / (1.976 * (per - 1) + 2));   // the ring's radius
  const pr = (W - 9 - 2 * R) / (per - 1), p = Math.min(pr, 36), dy = 2 * R + vgap;
  const y1 = top + (area - (dy + 2 * R + 2 * name)) / 2 + name + R, d = R / RING;
  return Array.from({ length: n }, (_, i) => {
    const r = i < per ? 0 : 1, c = r ? i - per : i, m = r ? n - per : per;
    return { x: W / 2 + (c - (m - 1) / 2) * p, y: y1 + r * dy, k: d * KB, up: !r };
  });
}
export function colorFace(lay) {
  // the controls start 4 mm lower than the edge allows, so the names above the top knobs keep a margin
  const W = CSIZES[lay.size], n = lay.knobs.length, d = lay.display >= 0, T = CTOP + 4, at = (x, y, k, up) => ({ x, y: T + y, k: k * KB, up });
  let knobs;
  const xs = m => (m === 1 ? [.5] : m === 2 ? [.3, .7] : m === 3 ? [.2, .5, .8] : [.14, .38, .62, .86]).map(f => f * W);
  const low = d && n > 3;   // a display and two rows of knobs: the LED and the switches go lower
  if (d && n <= 3) knobs = xs(n).map(x => at(x, 31, 13, true));
  else if (d) { const a = Math.ceil(n / 2); knobs = [...xs(a).map(x => at(x, 26.5, 12, true)), ...xs(n - a).map(x => at(x, 43.5, 12, false))]; }
  else if (n === 1) knobs = [at(W / 2, 22, 18, true)];
  else if (n === 2) knobs = [at(W * .28, 22, 16, true), at(W * .72, 22, 16, true)];
  else if (n === 3) knobs = [at(W * .25, 35, 15, false), at(W / 2, 16, 15, true), at(W * .75, 35, 15, false)];
  else if (n === 4) knobs = [at(W * .28, 15, 14, true), at(W * .72, 15, 14, true), at(W * .28, 37.5, 14, false), at(W * .72, 37.5, 14, false)];
  else if (lay.size === 'W') knobs = wideKnobs(n, W);
  else { const per = Math.ceil(n / 2), k = per > 3 ? 12.5 : 14; knobs = Array.from({ length: n }, (_, i) => { const r = i < per ? 0 : 1, c = r ? i - per : i, m = r ? n - per : per; return at(W * (r ? .14 + .72 * (c + .5) / m : .14 + .72 * (c + .5) / m), r ? 37.5 : 15, k, !r); }); }
  // switches: between the lower knobs (three knobs, one switch), else beside the LED or under it, clear of the knob names
  const t = lay.toggles.length, row = (xs, y) => xs.slice(0, t).map(x => ({ x, y: T + y }));
  const sw = d ? row([W * .2, W * .8], low ? 67 : 51.5) : n === 3 && t === 1 ? row([W / 2], 36) : n >= 3 ? row(t === 1 ? [W * .8] : [W * .2, W * .8], lay.size === 'W' ? 64 : 62) : row(t === 1 ? [lay.size === 'S' ? W * .25 : W * .8] : [W * .2, W * .8], 51.5);
  // a knob in the middle of the lower row takes the LED's place: the LED goes lower; every pictogram sits on one line (71 mm), over the footswitch
  const wideOn = lay.size === 'W' && !d, mid = !wideOn && !low && knobs.some(k => Math.abs(k.x - W / 2) < 8 && !k.up);
  return { W, swH: 10, knobs, switches: sw, slider: lay.sliders.length ? (wideOn ? { top: 9, h: 42, w: 8 } : { top: T + 9, h: 34, w: 6.4 }) : null, display: d ? { x: W / 2 - 13, y: T + (low ? 3.4 : 5), w: 26, h: 9.4 } : null,
    led: wideOn ? { x: W / 2 + 14, y: CTOP + 90.6 } : { x: W / 2 + 0.2, y: T + (low ? 59 : mid ? 58.5 : 51.5) }, icon: { x: W / 2, y: CTOP + 71, k: low || mid ? 13 : 15 }, feet: [{ x: wideOn ? W / 2 : W / 2 + 0.2, y: CTOP + 90.6, k: 17 }], title: { x: 4.6, y: CTOP + 109.2, w: lay.size === 'S' ? W - 12 : W / 2 - 13 } };
}
/** The cabinet's controls (live.js cabKit), in 1/100 of its width: three knobs and the IR selector. */
export const COLOR_CAB = [{ x: 20, y: 24, k: 14 * KB / 66 * 100 }, { x: 50, y: 24, k: 14 * KB / 66 * 100 }, { x: 80, y: 24, k: 14 * KB / 66 * 100 }], COLOR_PICK = { x: 50, y: 58 };
// The light of the cap: it turns about the middle of its round part, which sits above the knob's centre (the picture's
// perspective): in the knob box at (48.65 %, 33.65 %), and its picture is a knob box centred there.
const CAP = { x: .4865, y: .3365 };
/** The working knob: its shadow, the still skirt and the turning cap (.knob-sprite, turned by css). */
export const colorKnobHtml = () => `<img class="knob-cast" src="${pic('knob-shadow')}" alt="" draggable="false"><img class="knob-still" src="${pic('knob-base')}" alt="" draggable="false"><img class="knob-sprite" src="${pic('knob-turn')}" alt="" draggable="false">`;

// ---- the pedal ----------------------------------------------------------------------------------------------------
// The paint of each category ("Nordic Studio": OVERDRIVE ochre, DISTORTION oxide, DELAY eucalyptus, REVERB slate violet,
// MODULATION terracotta, DYNAMICS steel blue, UTILITY titanium, AMP obsidian, PITCH moss; tools/make_color_pedals.py PAINT)
// and the ink printed on it: dark charcoal on the light ochre, white on the others.
export const PAINT = ['#D9A74A', '#9C4F4A', '#4E8076', '#6B6E9C', '#D47A6A', '#4A6B82', '#8C969E', '#2C3034', '#8A9A5B'];
export const inkOf = cat => (cat === 0 ? '#1E2224' : '#fff');
let INK = '#fff';   // the ink of the pedal being drawn (colorPedal sets it)
const text = (x, y, size, s, anchor = 'middle', weight = 700) => `<text x="${x.toFixed(2)}" y="${y.toFixed(2)}" text-anchor="${anchor}" class="gear-font" font-size="${size}" font-weight="${weight}" fill="${INK}">${esc(s)}</text>`;
function title(name, T) {
  const words = String(name).toLowerCase().split(/\s+/), lines = []; let line = '';
  for (const w of words) { if (line && (line + ' ' + w).length > 10) { lines.push(line); line = w; } else line = line ? line + ' ' + w : w; }
  if (line) lines.push(line);
  const fs = Math.min(5.2, T.w / Math.max(4, ...lines.map(l => l.length * 0.58))), lh = fs * 1.02;
  return lines.slice(-3).map((l, i, a) => text(T.x, T.y - (a.length - 1 - i) * lh, fs.toFixed(2), l, 'start', 800)).join('');
}
/** The ring of 11 dots around a knob: [x, y] points. */
export const ringDots = c => Array.from({ length: 11 }, (_, i) => { const a = (-135 + 27 * i) * Math.PI / 180, r = c.k / KB * RING; return [c.x + r * Math.sin(a), c.y - r * Math.cos(a)]; });
const dots = c => ringDots(c).map(([x, y]) => `<circle cx="${x.toFixed(2)}" cy="${y.toFixed(2)}" r=".36" fill="${INK}" fill-opacity=".92"/>`).join('');
/** The cabinet's backlit LCD (the IR selector of live.js cabKit sits on its middle line, centred at `cy`). */
function lcd(W, cy) {
  const x = 5, w = W - 10, y = cy - 9.6, h = 18.4, gx = x + 1.6, gy = y + 1.6, gw = w - 3.2, gh = h - 3.2;
  return `<defs><linearGradient id="lcdb" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#3a3f42"/><stop offset="1" stop-color="#151819"/></linearGradient>
      <linearGradient id="lcdg" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#cfe3cf"/><stop offset=".55" stop-color="#b7d3bb"/><stop offset="1" stop-color="#a3c4a8"/></linearGradient>
      <radialGradient id="lcdl" cx=".5" cy=".35" r=".75"><stop offset="0" stop-color="#fff" stop-opacity=".35"/><stop offset="1" stop-color="#fff" stop-opacity="0"/></radialGradient>
      <pattern id="lcdp" width=".7" height=".7" patternUnits="userSpaceOnUse"><rect width=".7" height=".7" fill="none"/><path d="M0 .69H.7M.69 0V.7" stroke="#2c3a2e" stroke-opacity=".07" stroke-width=".08"/></pattern></defs>
    <rect x="${x}" y="${y + .5}" width="${w}" height="${h}" rx="2.2" fill="#000" opacity=".35"/>
    <rect x="${x}" y="${y}" width="${w}" height="${h}" rx="2.2" fill="url(#lcdb)" stroke="#000" stroke-opacity=".6" stroke-width=".3"/>
    <rect x="${gx}" y="${gy}" width="${gw}" height="${gh}" rx="1.1" fill="url(#lcdg)"/><rect x="${gx}" y="${gy}" width="${gw}" height="${gh}" rx="1.1" fill="url(#lcdp)"/>
    <rect x="${gx}" y="${gy}" width="${gw}" height="${gh}" rx="1.1" fill="url(#lcdl)"/>
    <rect x="${gx}" y="${gy}" width="${gw}" height="${gh}" rx="1.1" fill="none" stroke="#000" stroke-opacity=".35" stroke-width=".35"/>
    <text x="${gx + 2}" y="${gy + 3.4}" font-size="2.3" font-weight="700" letter-spacing=".25" fill="#34463a" font-family="ui-monospace,Consolas,monospace">CABINET IR</text>
    <text x="${gx + gw - 2}" y="${gy + 3.4}" text-anchor="end" font-size="2.3" font-weight="700" letter-spacing=".25" fill="#34463a" font-family="ui-monospace,Consolas,monospace">IMPULSE</text>
    <path d="M${gx + 2} ${gy + gh - 2.6}H${gx + gw - 2}" stroke="#34463a" stroke-opacity=".35" stroke-width=".25" stroke-dasharray=".6 .6"/>
    <text x="${gx + 2}" y="${gy + gh - .9}" font-size="2" font-weight="700" letter-spacing=".25" fill="#34463a" fill-opacity=".75" font-family="ui-monospace,Consolas,monospace">VOL · LOW CUT · HIGH CUT</text>`;
}
export function colorPedal(eff, color, on, bare, lay) {
  const F = colorFace(lay), W = F.W, cat = Math.max(0, Math.min(8, eff.category | 0)); INK = inkOf(cat); const wide = lay.size === 'W', T = CTOP;
  const S = lay.size === 'S', box = wide ? ['boxw', 115.22] : S ? ['boxs', 64.22] : ['box', 82.27];   // the pictures: 9.53 px per mm, the body 8.08 mm in
  let art = img(pic(`${box[0]}-${cat}`), -8.08, T - 0.94, box[1], 119.2);
  const K = eff.short === 'IR' ? COLOR_CAB.map(c => ({ x: c.x * W / 100, y: c.y * W / 100 + c.k * W / 200, k: c.k * W / 100, up: true })) : F.knobs;
  art += K.map(c => dots(c)).join('');
  // the cabinet: its IR selector (live.js cabKit, COLOR_PICK: the top at 52 % of the width, 13 % tall) sits on the black screen
  if (eff.short === 'IR') art += lcd(W, COLOR_PICK.y * W / 100 + 0.065 * W);
  if (F.display) art += img(realPic('display'), F.display.x, F.display.y, F.display.w, F.display.h);
  if (!bare) {
    art += K.map((c, j) => {
      const p = eff.params[lay.knobs[j]], a = -135 + 270 * ((p.initial - p.min) / ((p.max - p.min) || 1)), x = c.x - c.k / 2, y = c.y - c.k / 2, px = x + CAP.x * c.k, py = y + CAP.y * c.k;
      return img(pic('knob-shadow'), c.x - c.k, c.y - c.k, 2 * c.k, 2 * c.k) + img(pic('knob-base'), x, y, c.k, c.k) + img(pic('knob-turn'), px - c.k / 2, py - c.k / 2, c.k, c.k, ` transform="rotate(${a.toFixed(1)} ${px.toFixed(2)} ${py.toFixed(2)})"`) +
        text(c.x, c.up ? c.y - c.k / KB * RING - 1.5 : c.y + c.k / KB * RING + 3.9, 3.3, knobLabel(p));
    }).join('');
    art += F.switches.map((c, j) => { const [a, b] = switchText(eff.params[lay.toggles[j]]); return img(realPic('toggle'), c.x - 4.5, c.y - 5, 9, 10) + text(c.x, c.y - 6.2, 2.9, a) + text(c.x, c.y + 8.8, 2.9, b); }).join('');
    if (F.slider) art += lay.sliders.map((pi, j) => {
      const p = eff.params[pi], x = 6 + (W - 12) * (j + .5) / lay.sliders.length, y = F.slider.top + F.slider.h * (1 - (p.initial - p.min) / ((p.max - p.min) || 1));
      return `<rect x="${x - .8}" y="${F.slider.top}" width="1.6" height="${F.slider.h}" rx=".8" fill="#0007"/><rect x="${x - F.slider.w / 2}" y="${y - 2.2}" width="${F.slider.w}" height="4.4" rx=".8" fill="#e9eaec"/>` + text(x, F.slider.top + F.slider.h + 5, 2.9, knobLabel(p));
    }).join('');
    if (F.display) art += `<svg x="${F.display.x}" y="${F.display.y}" width="${F.display.w}" height="${F.display.h}" viewBox="0 0 44 15.8">${realDisplaySvg(eff.params[lay.display].initial)}</svg>`;
  }
  const ic = ICONS[eff.short], I = F.icon;
  if (ic) art += `<svg x="${(I.x - I.k / 2).toFixed(2)}" y="${(I.y - I.k / 2).toFixed(2)}" width="${I.k}" height="${I.k}" viewBox="0 0 48 48" fill="none" stroke="${INK}" color="${INK}" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round">${ic}</svg>`;
  const L = F.led, led = lit => `<g class="led-${lit ? 'lit' : 'dark'}">${lit ? `<circle cx="${L.x}" cy="${L.y}" r="3.4" fill="#fff" opacity=".18"/><circle cx="${L.x}" cy="${L.y}" r="1.9" fill="#fff" opacity=".45"/><circle cx="${L.x}" cy="${L.y}" r="1.05" fill="#fff"/>` : `<circle cx="${L.x}" cy="${L.y}" r="1.1" fill="#0b0b0d"/><circle cx="${L.x}" cy="${L.y + .25}" r="1.1" fill="none" stroke="#fff" stroke-opacity=".18" stroke-width=".25"/>`}</g>`;
  art += bare ? led(true) + led(false) : led(on);
  return `<svg viewBox="0 0 ${W} ${CTALL.toFixed(2)}" class="realpedal colorpedal" aria-hidden="true" focusable="false">${art}${title(eff.name, F.title)}</svg>`;
}
export const colorEmpty = () => `<svg viewBox="0 0 ${CSIZES.XS} ${CTALL}" aria-hidden="true" focusable="false"><rect x="1.5" y="${CTOP + 1}" width="${CSIZES.XS - 3}" height="${CBODY - 2}" rx="5" fill="#DCE0DE" stroke="#9EA6A2" stroke-width=".7" stroke-dasharray="3 2.4"/><text x="${CSIZES.XS / 2}" y="${CTOP + 64}" text-anchor="middle" class="gear-font" font-size="15" fill="#9EA6A2">+</text></svg>`;
