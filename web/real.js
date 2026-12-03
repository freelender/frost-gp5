// The realistic pedals ("Skin · Realistic": the Studio skin with data-gear="real"). They are put together from pictures
// (web/gear/real, cut from the user's hardware catalog by the kit's tools/cut_catalog.py): four enclosures, knobs, tape,
// switch, LEDs and display. Everything is laid out in millimetres: an enclosure is 122 mm tall and comes in XS, S, M and L,
// picked by how many controls the effect has. Knob and label colours come from the effect's category. Pure functions that
// return SVG text.
import { colorLayout, colorFace, colorKnobHtml, colorPedal, colorEmpty, colorShape, knobLabel as colorLabel, COLOR_CAB, COLOR_PICK, CSIZES, paint } from './color.js?v=1.13.0';
const V = '1.13.0', pic = n => `gear/real/${n}.webp?v=${V}`;
const gear = () => (typeof document !== 'undefined' ? document.documentElement?.dataset?.gear : null);
/** Pedals made from pictures: "real" (Skin · Realistic) or "color" (Skin · Color, color.js: every function below hands over to it). */
export const isReal = () => gear() === 'real' || gear() === 'color';
export const isColor = () => gear() === 'color';
/** Enclosure widths; the art box is TOP mm (the jacks) + 122 mm (the body). */
export const SIZES = { XS: 41.3, S: 67.2, M: 92.9, L: 121.4 }, TOP = 5, BODY = 122, TALL = TOP + BODY;
/** [width / height, 1]: the same form as gear.js GEAR_SHAPE. */
export const realShape = size => (isColor() ? colorShape(size) : [(SIZES[size] || SIZES.S) / TALL, 1]);

let uid = 0;
const esc = s => String(s).replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' })[c]);
const hash = s => { let h = 2166136261; for (const c of String(s || '')) h = Math.imul(h ^ c.charCodeAt(0), 16777619) >>> 0; h ^= h >>> 15; h = Math.imul(h, 2246822519) >>> 0; return (h ^ (h >>> 13)) >>> 0; };
const rgb = h => { const m = /^#?([0-9a-f]{6})$/i.exec(h || ''); return m ? [0, 2, 4].map(i => parseInt(m[1].slice(i, i + 2), 16)) : [136, 136, 136]; };
const mix = (a, b, t) => { const x = rgb(a), y = rgb(b); return '#' + x.map((v, i) => Math.round(v + (y[i] - v) * t).toString(16).padStart(2, '0')).join(''); };
const img = (src, x, y, w, h, more = '') => `<image href="${src}" x="${x.toFixed(2)}" y="${y.toFixed(2)}" width="${w.toFixed(2)}" height="${h.toFixed(2)}"${more}/>`;

// ---- what goes where ----------------------------------------------------------------------------------------------
/** A delay time shown on the pedal's little display: the index of its TIME parameter (milliseconds), or -1. */
export const displayParam = eff => (eff?.category === 2 ? (eff.params || []).findIndex(p => p.name === 'TIME' && /MS/i.test(p.unit || '')) : -1);
/** Which parameters sit on the pedal (the same form as gear.js pedalLayout) and the enclosure it needs. */
export function realLayout(eff, graphicEq) {
  if (isColor()) return colorLayout(eff, graphicEq);
  const params = eff?.params || [];
  if (graphicEq) return { knobs: [], toggles: [], rest: [], sliders: params.map((p, i) => i), size: 'M', display: -1 };
  if (eff?.short === 'IR') return { knobs: [0, 1, 2], toggles: [], rest: [], sliders: [], size: 'M', display: -1 };   // the cabinet: live.js cabKit
  const knobs = [], toggles = [], rest = [], display = displayParam(eff);
  params.forEach((p, i) => {
    if (eff.short === 'NAM' && i === 0) return;   // the model number: picked in the strip below
    (!p.labels ? (knobs.length < 8 ? knobs : rest) : p.labels.length === 2 && toggles.length < 3 ? toggles : rest).push(i);
  });
  if (knobs.length > 4) rest.unshift(...toggles.splice(0));
  const k = knobs.length, t = toggles.length, d = display >= 0;
  const size = k > 6 ? 'L' : k > 4 || t > 2 || (k === 4 && (t || d)) || (k === 3 && d && t) || (k === 3 && t > 1) ? 'M' : k <= 1 && t <= 1 ? 'XS' : 'S';
  return { knobs, toggles, rest, sliders: [], size, display };
}
// What the pictures fix: the tape, the footswitch and the place of the LED (millimetres from the art box's top left).
const at = (x, w, lx, ...feet) => ({ label: { x, y: TOP + 74.5, w, h: 10.2 }, led: { x: lx, y: TOP + 103.7, k: 6.8 }, feet: feet.map(f => ({ x: f, y: TOP + 103.7, k: 21 })) });
const FIX = { XS: at(3.4, 34.4, 7, 21), S: at(4.2, 58.8, 16.3, 34), M: at(5, 83, 28.8, 46.5), L: at(5.6, 110.2, 38.5, 21.3, 100.1) };
/** The face in millimetres: knobs {x, y, k} (centre, box size), switches {x, y}, the slider band, the display, the tape, the LED, the footswitches. */
export function realFace(lay) {
  if (isColor()) return colorFace(lay);
  const W = SIZES[lay.size], mid = W / 2, n = lay.knobs.length, t = lay.toggles.length, d = lay.display >= 0;
  const row = (m, y, k, pad = 0) => Array.from({ length: m }, (_, i) => ({ x: pad + (W - 2 * pad) * (i + 0.5) / m, y, k }));
  const y0 = TOP + (d ? 13 : 0);
  let knobs = [], sw = [];
  if (lay.size === 'XS') { knobs = row(n, TOP + (t ? 18.5 : 24), t ? 29 : 32); sw = row(t, TOP + 56.5, 0); }
  else if (lay.size === 'S') {
    if (n === 4) knobs = [...row(2, TOP + 19, 27, 1), ...row(2, TOP + 52, 27, 1)];
    else if (n === 3) {
      const k = t ? 23 : d ? 25 : 28, [l, r] = row(2, y0 + 19, k, t ? -3.5 : 1);
      knobs = [l, { x: mid, y: TOP + (d ? 55 : 52), k }, r];   // the second control sits below the other two
      sw = row(t, TOP + 20, 0);
    } else { knobs = row(n, y0 + 21, 29, 1); sw = row(t, TOP + 55, 0, t > 1 ? 4 : 0); }
  } else {
    const L = lay.size === 'L', per = L ? 4 : 3;
    if (n > per && !(n === 4 && t)) { const a = Math.ceil(n / 2), k = d ? 22 : 26; knobs = [...row(a, y0 + (d ? 15 : 19), k, 3), ...row(n - a, TOP + (d ? 56 : 52), k, 3)]; }
    else { knobs = row(n, y0 + (d ? 16 : 20), d || n > 3 ? 22 : 26, n > 3 ? 1 : 3); sw = row(t, TOP + (d ? 59.5 : 56), 0, t > 2 ? 4 : 14); }
  }
  return { W, knobs, switches: sw, swText: lay.size === 'S' && n === 3 ? 3.9 : 4.9, slider: lay.sliders.length ? { top: TOP + 9, h: 46 } : null, display: d ? { x: mid - 17, y: TOP + 4.5, w: 34, h: 12.2 } : null, ...FIX[lay.size] };
}
export const sliderXs = (n, W) => Array.from({ length: n }, (_, j) => 6 + (W - 12) * (j + 0.5) / n);

// ---- colours and parts --------------------------------------------------------------------------------------------
// Two knob shapes per category, always in the category's colour: OVERDRIVE, DISTORTION, DELAY, REVERB, MODULATION, DYNAMICS,
// UTILITY, AMP, PITCH (the same table as tools/cut_catalog.py, which makes knob-<category>-<shape>-<layer>.webp).
const SHAPES = [['ringed', 'bakelite'], ['bakelite', 'fluted'], ['fluted', 'anodized'], ['anodized', 'fluted'], ['fluted', 'anodized'], ['cream', 'knurled'], ['slate', 'knurled'], ['knurled', 'knurled'], ['ringed', 'anodized']];
const STILL = new Set(['bakelite', 'anodized', 'ringed', 'knurled']);   // these have a body that keeps its light while the pointer turns
const tapeColor = color => mix(color, '#f4f1e8', 0.34);
/** The pictures of an effect's knob, bottom to top: [shadow, body or null, what turns]. */
const layers = eff => { const c = SHAPES[eff?.category] ? eff.category : 6, sh = SHAPES[c][hash(eff?.short) % 2]; return [pic('knob-shadow'), STILL.has(sh) ? pic(`knob-${c}-${sh}-base`) : null, pic(`knob-${c}-${sh}-turn`)]; };
/** The working knob: the last layer carries .knob-sprite, which css rotates with the value. */
export const realKnobHtml = eff => isColor() ? colorKnobHtml() : layers(eff).map((u, i) => (u ? `<img class="${i === 2 ? 'knob-sprite' : i ? 'knob-still' : 'knob-cast'}" src="${u}" alt="" draggable="false">` : '')).join('');
/** The working toggle switch (css turns it over for "down"). */
export const realToggleHtml = () => `<img class="bat" src="${pic('toggle')}" alt="" draggable="false">`;

// Seven-segment digits for the display (a b c d e f g), in a 6 x 10 cell.
const SEG = { 0: 'abcdef', 1: 'bc', 2: 'abged', 3: 'abgcd', 4: 'fgbc', 5: 'afgcd', 6: 'afgedc', 7: 'abc', 8: 'abcdefg', 9: 'abcdfg', '-': 'g' };
const SEGPATH = { a: 'M1 .6H5', b: 'M5.4 1V4.6', c: 'M5.4 5.4V9', d: 'M1 9.4H5', e: 'M.6 5.4V9', f: 'M.6 1V4.6', g: 'M1 5H5' };
/** The text of the display ("650 ms"): lit segments over dim ones. */
export function realDisplaySvg(text) {
  const s = String(text).replace(/[^0-9-]/g, '').slice(-4).padStart(4, ' ');
  return '<svg viewBox="0 0 44 15.8" aria-hidden="true" focusable="false">' +
    [...s].map((ch, i) => `<g transform="translate(${5 + i * 7.1} 3) skewX(-5)" fill="none" stroke-width="1.05" stroke-linecap="round">${Object.entries(SEGPATH).map(([k, d]) => `<path d="${d}" stroke="${(SEG[ch] || '').includes(k) ? '#eaf6ff' : '#ffffff0d'}"/>`).join('')}</g>`).join('') +
    '<text x="33.8" y="12.6" font-size="5" font-weight="700" fill="#eaf6ff" font-family="ui-monospace,Consolas,monospace">ms</text></svg>';
}

// ---- the pedal ----------------------------------------------------------------------------------------------------
const enclosure = size => img(pic(`box-${size}`), -5.2, TOP - 7.28, SIZES[size] + 10.4, 130.84);
/** A strip of label tape in the category's colour with the name on it. */
function tape(x, y, w, h, text, size, filter, seed) {
  const fs = Math.min(h * 0.6, (w - 7) / Math.max(1, text.length * 0.69));
  return `<g transform="rotate(${((seed % 9) / 12 - 0.35).toFixed(2)} ${x + w / 2} ${y + h / 2})">` + img(pic(`tape-${size}`), x, y, w, h, ` preserveAspectRatio="none" filter="url(#${filter})"`) +
    `<text x="${(x + w / 2).toFixed(2)}" y="${(y + h / 2 + fs * 0.36).toFixed(2)}" text-anchor="middle" class="gear-font" font-weight="700" font-size="${fs.toFixed(2)}" letter-spacing=".05" fill="#17191d">${esc(text)}</text></g>`;
}
/** The name on one strip, or on two where one would be too small to read (narrow enclosures). */
function labels(name, L, size, filter) {
  const text = String(name || '').toUpperCase(), seed = hash(text), words = text.split(' ');
  if (words.length > 1 && (L.w - 7) / (text.length * 0.69) < 3.8) {
    let cut = 1, best = 1e9;
    for (let i = 1; i < words.length; i++) { const d = Math.abs(words.slice(0, i).join(' ').length - words.slice(i).join(' ').length); if (d < best) { best = d; cut = i; } }
    const h = 7.6, two = [words.slice(0, cut).join(' '), words.slice(cut).join(' ')];
    return two.map((s, i) => { const w = Math.min(L.w, Math.max(18, s.length * 3.5 + 8)); return tape(L.x + (L.w - w) * (i ? 0.75 : 0.25), L.y - 3.2 + i * (h - 0.2), w, h, s, size, filter, seed >>> (i * 5)); }).join('');
  }
  return tape(L.x, L.y, L.w, L.h, text, size, filter, seed);
}
const hand = (x, y, size, text) => `<text x="${x.toFixed(2)}" y="${y.toFixed(2)}" text-anchor="middle" class="hand-font" font-size="${size}" fill="#f2f0e9">${esc(text)}</text>`;
/** What is written beside a switch: its two positions, or only its name for OFF / ON. */
export const switchText = p => (/^off$/i.test(p.labels[0]) && /^on$/i.test(p.labels[1]) ? [p.name.slice(0, 8), ''] : [p.labels[1].slice(0, 8), p.labels[0].slice(0, 8)]);

/** A whole pedal. `bare` (the board): the working knobs, switches, sliders and display are laid over it by live.js. */
export function realPedal(eff, color, on, bare, lay) {
  if (isColor()) return colorPedal(eff, color, on, bare, lay);
  const F = realFace(lay), W = F.W, l = F.led, id = ++uid, t = rgb(tapeColor(color)).map(v => (v / 255 / 0.85).toFixed(3));
  const blue = lay.size === 'XS', bulb = lit => `<g class="led-${lit ? 'lit' : 'dark'}">` + img(pic(`led-${blue ? 'blue' : 'red'}-${lit ? 'on' : 'off'}`), l.x - l.k / 2, l.y - l.k / 2, l.k, l.k) + (lit ? `<circle cx="${l.x}" cy="${l.y}" r="4.6" fill="${blue ? '#4d9bff' : '#ff3b2a'}" opacity=".22"/>` : '') + '</g>';
  let art = '';
  if (F.display) art += img(pic('display'), F.display.x, F.display.y, F.display.w, F.display.h);
  if (eff.short === 'IR') art += img(pic('display'), 6, TOP + 45, W - 12, 15, ' preserveAspectRatio="none"');
  if (!bare) {
    const K = eff.short === 'IR' ? REAL_CAB.map(c => ({ x: c.x * W / 100, y: (c.y + c.k / 2) * W / 100, k: c.k * W / 100 })) : F.knobs;
    art += K.map((c, j) => {
      const p = eff.params[lay.knobs[j]], a = -135 + 270 * ((p.initial - p.min) / ((p.max - p.min) || 1)), x = c.x - c.k / 2, y = c.y - c.k / 2, [sh, body, turn] = layers(eff);
      return img(sh, c.x - c.k * 0.75, c.y - c.k * 0.75, c.k * 1.5, c.k * 1.5) + (body ? img(body, x, y, c.k, c.k) : '') + img(turn, x, y, c.k, c.k, ` transform="rotate(${a.toFixed(1)} ${c.x} ${c.y})"`) + hand(c.x, c.y + c.k * 0.42 + 8.6, 5.6, p.name.slice(0, 8));
    }).join('');
    art += F.switches.map((c, j) => { const [a, b] = switchText(eff.params[lay.toggles[j]]); return img(pic('toggle'), c.x - 6.5, c.y - 7.2, 13, 14.4) + hand(c.x, c.y - 8.4, F.swText, a) + hand(c.x, c.y + 8.2 + F.swText * 0.76, F.swText, b); }).join('');
    if (F.slider) art += sliderXs(lay.sliders.length, W).map((x, j) => {
      const p = eff.params[lay.sliders[j]], y = F.slider.top + F.slider.h * (1 - (p.initial - p.min) / ((p.max - p.min) || 1));
      return `<rect x="${x - 0.8}" y="${F.slider.top}" width="1.6" height="${F.slider.h}" rx=".8" fill="#05060a"/><rect x="${x - 3.2}" y="${y - 2}" width="6.4" height="4" rx=".8" fill="${mix(color, '#20242b', 0.16)}" stroke="#000" stroke-opacity=".5" stroke-width=".4"/>` + hand(x, F.slider.top + F.slider.h + 6.4, 5.4, p.name.slice(0, 5));
    }).join('');
    if (F.display) art += `<svg x="${F.display.x}" y="${F.display.y}" width="${F.display.w}" height="${F.display.h}" viewBox="0 0 44 15.8">${realDisplaySvg(eff.params[lay.display].initial)}</svg>`;
  }
  return `<svg viewBox="0 0 ${W} ${TALL}" class="realpedal" aria-hidden="true" focusable="false"><defs><filter id="tp${id}" color-interpolation-filters="sRGB"><feColorMatrix values="${t[0]} 0 0 0 0  0 ${t[1]} 0 0 0  0 0 ${t[2]} 0 0  0 0 0 1 0"/></filter></defs>
    ${enclosure(lay.size)}${art}${labels(eff.name, F.label, lay.size, `tp${id}`)}${bare ? bulb(true) + bulb(false) : bulb(on)}</svg>`;
}
/** The outline of a free place on the board. */
export const realEmpty = () => isColor() ? colorEmpty() : `<svg viewBox="0 0 ${SIZES.XS} ${TALL}" aria-hidden="true" focusable="false"><rect x="1.5" y="${TOP + 1}" width="${SIZES.XS - 3}" height="${BODY - 2}" rx="4.6" fill="#0003" stroke="#fff" stroke-opacity=".28" stroke-width=".7" stroke-dasharray="3 2.4"/><text x="${SIZES.XS / 2}" y="${TOP + 66}" text-anchor="middle" class="gear-font" font-size="15" fill="#fff" fill-opacity=".45">+</text></svg>`;
/** The cabinet's working controls (live.js cabKit), in 1/100 of its width: three knobs, and the IR selector on the display. */
export const REAL_CAB = [{ x: 19, y: 9, k: 30 }, { x: 50, y: 9, k: 30 }, { x: 81, y: 9, k: 30 }], REAL_PICK = { x: 50, y: 55.2 };
/** The cabinet's controls for live.js cabKit: knob boxes and the IR selector in 1/100 of the width, and that width (mm). */
export const cabSpots = () => (isColor() ? { knobs: COLOR_CAB, pick: COLOR_PICK, w: CSIZES.N } : { knobs: REAL_CAB, pick: REAL_PICK, w: SIZES.M });
/** A knob's name on the pedal. */
export const knobLabel = p => (isColor() ? colorLabel(p) : p.name.slice(0, 8));
/** An effect category's colour on the page (chain squares, dots, accents): the paint of the Color look, else the catalog's. */
export const effectColor = (catalog, cat) => (isColor() && paint()[cat] ? paint()[cat] : catalog.colors[cat]);
