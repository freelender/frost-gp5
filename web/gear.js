// Frost web: the drawn gear of the live editor (pedals, amp heads, capture heads, cabinets) as SVG.
// Every block carries its category colour, the same as the pedal's own screen (effects.json "colors",
// engine/control_catalog.h): a stompbox is painted in it, an amp or capture head and a cabinet show it on the
// piping, the control strip and the nameplate. The skin's CSS variables (rig.css, [data-skin]) only restyle
// what carries no category (tolex, grille, knobs, cables). Pure functions: they return SVG text.

const CAB = 3, NAM = 33, AMP_CATEGORY = 7;
/** What a block looks like: 'pedal', 'amp', 'capture', 'cab' or 'empty'. */
export const gearKind = (type, eff) => !eff ? 'empty' : type === CAB ? 'cab' : type === NAM ? 'capture' : eff.category === AMP_CATEGORY ? 'amp' : 'pedal';
/** [width / height, height relative to a pedal] of each kind: a pedal is 100 x 175; amps are wide and short, cabinets squarer. */
export const GEAR_SHAPE = { pedal: [100 / 175, 1], amp: [170 / 104, 0.52], capture: [170 / 104, 0.52], cab: [118 / 124, 0.66], empty: [100 / 175, 1] };
const CHIPS = ['OD', 'DS', 'DLY', 'REV', 'MOD', 'DYN', 'UTL', 'AMP', 'PIT'];
/** The short tag above a block: its category and its number among the blocks of that category. */
export const gearChip = (type, eff, nth) => !eff ? '—' : type === CAB ? 'CAB' : type === NAM ? 'NAM' : `${CHIPS[eff.category] || 'FX'} ${nth}`;

let uid = 0;
const esc = s => String(s).replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' })[c]);
const angle = p => -135 + 270 * ((p.initial - p.min) / ((p.max - p.min) || 1));

function miniKnob(x, y, r, a, id) {
  return `<g transform="translate(${x} ${y})"><circle r="${r + 1.2}" fill="#000" opacity=".5"/><circle r="${r}" fill="url(#mk${id})"/>` +
    `<circle r="${r * 0.62}" fill="url(#mc${id})"/><line y2="${-r + 0.8}" stroke="#fff" stroke-width="${Math.max(0.8, r / 5)}" stroke-linecap="round" transform="rotate(${a})"/></g>`;
}
const miniDefs = id => `<radialGradient id="mk${id}" cx="40%" cy="35%"><stop offset="0" stop-color="#4a4f56"/><stop offset="1" stop-color="#0d0f11"/></radialGradient>` +
  `<radialGradient id="mc${id}" cx="35%" cy="30%"><stop offset="0" stop-color="#f3f6f9"/><stop offset=".6" stop-color="#9aa4ae"/><stop offset="1" stop-color="#4b525a"/></radialGradient>`;
const tolex = id => `<pattern id="tx${id}" width="3" height="3" patternUnits="userSpaceOnUse"><rect width="3" height="3" style="fill:var(--gear-tolex)"/><circle cx="1" cy="1" r=".55" style="fill:var(--gear-tolex-dot)"/></pattern>`;
const grille = (id, w) => `<pattern id="gr${id}" width="${w}" height="${w}" patternUnits="userSpaceOnUse" patternTransform="rotate(45)"><rect width="${w}" height="${w}" style="fill:var(--gear-grille)"/><line x1="0" y1="0" x2="0" y2="${w}" style="stroke:var(--gear-grille-line)" stroke-width="${w * 0.46}"/></pattern>`;
const corners = pts => pts.map(([x, y]) => `<circle cx="${x}" cy="${y}" r="4.5" style="fill:var(--gear-corner)" stroke="#0007" stroke-width=".6"/>`).join('');

/** The ink for text printed on paint of this colour: whichever of near-black and white contrasts more with it
 * (WCAG relative luminance). The category colours are all light, so their pedals get dark lettering. */
export function inkOn(color) {
  const m = /^#?([0-9a-f]{6})$/i.exec(String(color || '').trim());
  if (!m) return '#fff';
  const lin = v => (v <= 0.03928 ? v / 12.92 : ((v + 0.055) / 1.055) ** 2.4);
  const [r, g, b] = [0, 2, 4].map(i => lin(parseInt(m[1].slice(i, i + 2), 16) / 255));
  const L = 0.2126 * r + 0.7152 * g + 0.0722 * b, dark = 0.0081;   // #10161d
  return (L + 0.05) / (dark + 0.05) >= 1.05 / (L + 0.05) ? '#10161d' : '#fff';
}
// ---- The stompbox: a tall 100 x 175 box. Its knob panel is at the top, then the switches, the LED, the name plate and
// the footswitch. The board lays the working controls (live.js) over the art at the same coordinates, in units of the
// pedal's width (1 unit = 1cqw inside the block), so what is drawn here and what you turn always line up. ----
export const PEDAL_W = 100, PEDAL_H = 175;
/** The recessed knob panel [x, y, w, h], and the y of the row of small switches under it. */
export const PANEL = { x: 8, y: 11, w: 84, h: 71 }, SWITCH_Y = 87;
const MAX_KNOBS = 6, MAX_SWITCHES = 2;
/** Which parameters sit on the pedal: range knobs (up to 6), two-way switches (up to 2); the rest are "more controls". */
/** A graphic EQ (bands named by frequency, like the 7-BAND GRAPHIC EQ): drawn with vertical sliders, not knobs. */
export const isGraphicEq = eff => !!eff && /GRAPHIC EQ/i.test(eff.name || '') && (eff.params || []).length <= 8 && (eff.params || []).every(p => !p.labels);
/** Where `n` EQ sliders go on the panel (centres, pedal units); the track runs from SLIDER.top for SLIDER.h. */
export const SLIDER = { top: PANEL.y + 6, h: 50 };
/** Studio pedals have their own face (studioPedal): the controls sit lower, under the name and the LED. */
export const sliderGeom = () => (isStudio() ? { top: 21, h: 40 } : SLIDER);
export const switchY = () => (isStudio() ? 96 : SWITCH_Y);
export const sliderCells = n => Array.from({ length: n }, (_, j) => PANEL.x + PANEL.w * (j + 0.5) / n);
export function pedalLayout(eff) {
  if (isGraphicEq(eff)) return { knobs: [], toggles: [], rest: [], sliders: eff.params.map((p, i) => i) };
  const knobs = [], toggles = [], rest = [];
  (eff?.params || []).forEach((p, i) => {
    if (!p.labels) (knobs.length < MAX_KNOBS ? knobs : rest).push(i);
    else if (p.labels.length === 2) (toggles.length < MAX_SWITCHES ? toggles : rest).push(i);
    else rest.push(i);
  });
  return { knobs, toggles, rest, sliders: [] };
}
/** Where `n` knobs go on the panel: [{x: centre, y: top of the knob box, k: box size}] in pedal units. One row up to
 *  three, two rows of two for four, two rows of three for five and six. */
export function knobCells(n) {
  if (isStudio()) return studioKnobCells(n);
  const cols = n <= 3 ? Math.max(1, n) : n === 4 ? 2 : 3, rows = Math.ceil(n / cols);
  const k = cols === 1 ? 42 : cols === 2 ? (rows === 1 ? 38 : 30) : 30, pitchX = cols === 1 ? 0 : cols === 2 ? 42 : 28;
  const top = rows === 1 ? PANEL.y + (PANEL.h - (k * 0.86 + 7)) / 2 : PANEL.y + 3;
  return Array.from({ length: n }, (_, i) => {
    const r = Math.floor(i / cols), c = i % cols, m = Math.min(cols, n - r * cols);
    return { x: PANEL.x + PANEL.w / 2 + (c - (m - 1) / 2) * pitchX, y: top + r * 33, k };
  });
}
/** Where `n` small switches go under the panel (centres, pedal units). */
export const switchCells = n => (n === 1 ? [50] : [31, 69]).slice(0, n);
const screw = (x, y) => `<circle cx="${x}" cy="${y}" r="2.3" fill="#8b929a" stroke="#0007" stroke-width=".5"/><path d="M${x - 1.5} ${y + 0.6}L${x + 1.5} ${y - 0.6}" stroke="#2a2e33" stroke-width=".6"/>`;
/** The graphic EQ's panel: a 0 dB line and the +/- marks; on library cards (not bare) also the slider tracks and caps. */
function eqArt(eff, idx, bare, ink) {
  const g = sliderGeom(), xs = sliderCells(idx.length), t = g.top, h = g.h, mid = t + h / 2, x0 = PANEL.x + 2, x1 = PANEL.x + PANEL.w - 2;
  let out = `<path d="M${x0} ${mid}H${x1}" stroke="${ink}" stroke-opacity=".35" stroke-width=".5" stroke-dasharray="1.2 1.2"/>` +
    [t, t + h].map(y => `<path d="M${x0} ${y}H${x1}" stroke="${ink}" stroke-opacity=".16" stroke-width=".4"/>`).join('');
  if (!bare) out += idx.map((pi, j) => {
    const p = eff.params[pi], v = p.initial ?? 0, y = t + h * (1 - (v - p.min) / ((p.max - p.min) || 1)), x = xs[j];
    return `<rect x="${x - 0.8}" y="${t}" width="1.6" height="${h}" rx=".8" fill="#000" fill-opacity=".55"/>` +
      `<rect x="${x - 3.4}" y="${y - 1.8}" width="6.8" height="3.6" rx=".8" fill="#e9ecef" stroke="#000" stroke-opacity=".45" stroke-width=".4"/>` +
      `<text x="${x}" y="${t + h + 7}" text-anchor="middle" class="gear-font" font-size="3.6" font-weight="700" fill="${ink}" fill-opacity=".85">${esc(eqLabel(p.name))}</text>`;
  }).join('');
  return out;
}
/** Short label under an EQ slider: the band ("1.6K") or LVL for the level. */
export const eqLabel = name => /^LEVEL$/i.test(name) ? 'LVL' : name;
/** A stompbox in its category colour. `bare` (the board): no knobs or switches are drawn, the editor puts the working
 *  ones on the panel; otherwise little knobs are drawn on it (library cards). */
export function pedalSvg(eff, color, on, { bare = false } = {}) {
  if (isStudio()) return studioPedal(eff, color, on, bare);
  const id = ++uid, ink = inkOn(color), dark = ink === '#fff', name = String(eff.name || '').toUpperCase();
  const lay = pedalLayout(eff), cells = knobCells(lay.knobs.length);
  let lines = [name], size = fitSize(name, 72, 11.5, 0.66);
  if (size < 7.6 && name.includes(' ')) {
    const w = name.split(' '); let cut = 1, best = 1e9;
    for (let i = 1; i < w.length; i++) { const d = Math.abs(w.slice(0, i).join(' ').length - w.slice(i).join(' ').length); if (d < best) { best = d; cut = i; } }
    lines = [w.slice(0, cut).join(' '), w.slice(cut).join(' ')]; size = Math.min(10, ...lines.map(l => fitSize(l, 72, 10, 0.66)));
  }
  const two = lines.length > 1, ph = two ? 24 : 18, py = two ? 111 : 114;
  const noise = bare ? `<filter id="nz${id}" x="0" y="0" width="100%" height="100%"><feTurbulence type="fractalNoise" baseFrequency=".012 .9" numOctaves="2" seed="${(eff.name || '').length + 3}"/><feColorMatrix values="0 0 0 0 ${dark ? 1 : 0}  0 0 0 0 ${dark ? 1 : 0}  0 0 0 0 ${dark ? 1 : 0}  0 0 0 .5 -.12"/></filter>` : '';
  return `<svg viewBox="0 0 ${PEDAL_W} ${PEDAL_H}" aria-hidden="true" focusable="false"><defs>${miniDefs(id)}${noise}
    <clipPath id="cp${id}"><rect x="1" y="1" width="98" height="173" rx="8"/></clipPath>
    <linearGradient id="bd${id}" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="color-mix(in srgb, ${color} 86%, #fff)"/><stop offset=".5" stop-color="${color}"/><stop offset="1" stop-color="color-mix(in srgb, ${color} 72%, #000)"/></linearGradient>
    <linearGradient id="pn${id}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#000" stop-opacity=".42"/><stop offset=".12" stop-color="#000" stop-opacity=".24"/><stop offset="1" stop-color="#000" stop-opacity=".16"/></linearGradient>
    <radialGradient id="fs${id}" cx="40%" cy="32%"><stop offset="0" stop-color="#fff"/><stop offset=".5" stop-color="#aab2bb"/><stop offset="1" stop-color="#3e444b"/></radialGradient></defs>
    <rect x="1" y="1" width="98" height="173" rx="8" style="fill:url(#bd${id})"/>
    ${bare ? `<g clip-path="url(#cp${id})"><rect x="1" y="1" width="98" height="173" filter="url(#nz${id})"/></g>` : ''}
    <rect x="1.5" y="1.5" width="97" height="172" rx="7.5" fill="none" stroke="#fff" stroke-opacity=".38" stroke-width=".8"/>
    <rect x="1" y="1" width="98" height="173" rx="8" fill="none" stroke="#000" stroke-opacity=".35" stroke-width=".6"/>
    ${[[7, 7], [93, 7], [7, 168], [93, 168]].map(([x, y]) => screw(x, y)).join('')}
    <rect x="${PANEL.x}" y="${PANEL.y}" width="${PANEL.w}" height="${PANEL.h}" rx="4" fill="url(#pn${id})" stroke="#fff" stroke-opacity=".22" stroke-width=".7"/>
    <rect x="${PANEL.x}" y="${PANEL.y}" width="${PANEL.w}" height="${PANEL.h}" rx="4" fill="none" stroke="#000" stroke-opacity=".3" stroke-width=".8"/>
    ${lay.sliders.length ? eqArt(eff, lay.sliders, bare, ink) : ''}
    ${bare ? '' : lay.knobs.map((pi, j) => { const c = cells[j], p = eff.params[pi]; return miniKnob(c.x, c.y + c.k / 2, c.k * 0.27, angle(p), id) + `<text x="${c.x}" y="${c.y + c.k * 0.86 + 5}" text-anchor="middle" class="gear-font" font-size="5.2" font-weight="600" fill="${ink}" fill-opacity=".8">${esc(p.name.slice(0, 7))}</text>`; }).join('')}
    <circle cx="50" cy="106" r="2.7" fill="${on ? '#ff3b30' : '#4a1512'}" stroke="#0006" stroke-width=".5"${on ? ' style="filter:drop-shadow(0 0 3px #ff3b30)"' : ''}/>
    <rect x="10" y="${py}" width="80" height="${ph}" rx="2.2" fill="#0d0e10" stroke="#fff" stroke-opacity=".14" stroke-width=".6"/>
    ${lines.map((l, i) => `<text x="50" y="${two ? py + 10 + i * 9.5 : py + ph / 2 + size * 0.36}" text-anchor="middle" class="gear-font" font-weight="800" font-size="${size.toFixed(1)}" letter-spacing=".2" fill="#fff">${esc(l)}</text>`).join('')}
    <rect x="37" y="140" width="26" height="26" rx="5" fill="#6d757e" stroke="#2a2e33" stroke-width=".9"/>
    <circle cx="50" cy="153" r="10.5" fill="#000" opacity=".3" transform="translate(0 1.5)"/>
    <circle cx="50" cy="153" r="10.5" style="fill:url(#fs${id})" stroke="#2a2e33" stroke-width=".9"/>
    <circle cx="50" cy="153" r="5.4" fill="none" stroke="#fff" stroke-opacity=".55" stroke-width=".8"/>
  </svg>`;
}

/** An amp head (or a NAM capture head): handle, control strip, pilot light, grille and nameplate, the piping
 *  and the nameplate in the category colour. */
export function headSvg(eff, on, capture, color = '#E8B85A') {
  if (isStudio()) return studioHead(eff, on, capture, color);
  const id = ++uid;
  const top = capture ? 'NAM CAPTURE' : eff.short.replace('-', ' ');
  const sub = capture ? 'CAPTURE MODEL' : eff.name;
  const plate = Math.min(128, 20 + top.length * 10.8);
  return `<svg viewBox="0 0 170 104" aria-hidden="true" focusable="false"><defs>${miniDefs(id)}${tolex(id)}${grille(id, 2.6)}
    <linearGradient id="hd${id}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#5d646c"/><stop offset="1" stop-color="#1c1f23"/></linearGradient></defs>
    <ellipse cx="85" cy="102" rx="80" ry="2.5" fill="#000" opacity=".6"/>
    <path d="M58 12 v-6 q0-4 4-4 h46 q4 0 4 4 v6" fill="none" stroke="url(#hd${id})" stroke-width="4" stroke-linecap="round"/>
    <rect x="3" y="11" width="164" height="89" rx="7" style="fill:url(#tx${id})" stroke="#000" stroke-width="1.5"/>
    <rect x="9" y="16" width="152" height="19" rx="2.5" fill="#0c0d0f" stroke="#ffffff22" stroke-width=".6"/><rect x="9" y="33" width="152" height="2" rx="1" fill="${color}"/>
    ${Array.from({ length: 8 }, (_, i) => miniKnob(36 + i * 14.5, 25.5, 4.2, -40 + i * 25, id)).join('')}
    <rect x="14" y="21.5" width="8" height="8" rx="1" fill="#26292d"/><circle cx="18" cy="25.5" r="2.2" fill="#111"/>
    <circle cx="153" cy="25.5" r="3.4" fill="${on ? '#ff2d22' : '#3a0d0a'}"${on ? ' style="filter:drop-shadow(0 0 4px #ff2d22)"' : ''}/>
    <rect x="9" y="39" width="152" height="55" rx="3" style="fill:url(#gr${id})" stroke="${color}" stroke-width="1.6"/>
    ${capture ? '<path d="M24 66 q8 -14 16 0 t16 0 t16 0" fill="none" style="stroke:var(--accent-ice, #64caff)" stroke-width="1.6" opacity=".8"/>' : ''}
    <rect x="${85 - plate / 2}" y="54" width="${plate}" height="25" rx="2" fill="#0009" stroke="${color}" stroke-opacity=".7" stroke-width=".8"/>
    <text x="85" y="69" text-anchor="middle" class="gear-font" font-weight="600" font-size="13" letter-spacing="1" fill="${color}">${esc(top)}</text>
    <text x="85" y="76" text-anchor="middle" class="gear-font" font-size="4.6" letter-spacing="1.2" style="fill:var(--gear-logo)" opacity=".75">${esc(sub.toUpperCase())}</text>
    ${corners([[7, 15], [163, 15], [7, 96], [163, 96]])}
  </svg>`;
}

/** A 4x12 cabinet: the speakers show through the grille cloth; piping and label in the category colour. */
export function cabSvg(on, label = '4X12', color = '#C5D0DE') {
  if (isStudio()) return studioCab(on, label, color);
  const id = ++uid;
  return `<svg viewBox="0 0 118 124" aria-hidden="true" focusable="false"><defs>${tolex(id)}${grille(id, 2.4)}
    <radialGradient id="cn${id}"><stop offset="0" stop-color="#7a828c"/><stop offset=".16" stop-color="#24272b"/><stop offset=".24" stop-color="#3a3f45"/><stop offset=".8" stop-color="#16181b"/><stop offset=".93" stop-color="#5b626b"/><stop offset="1" stop-color="#2a2e33"/></radialGradient>
    <linearGradient id="sh${id}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#fff" stop-opacity=".10"/><stop offset=".5" stop-color="#fff" stop-opacity="0"/></linearGradient></defs>
    <ellipse cx="59" cy="122" rx="56" ry="2.5" fill="#000" opacity=".6"/>
    <rect x="3" y="3" width="112" height="117" rx="6" style="fill:url(#tx${id})" stroke="#000" stroke-width="1.5"/>
    <rect x="10" y="10" width="98" height="103" rx="3" fill="#060607"/>
    ${[[35, 37], [83, 37], [35, 86], [83, 86]].map(([x, y]) => `<circle cx="${x}" cy="${y}" r="21" fill="url(#cn${id})"/><circle cx="${x}" cy="${y}" r="5" fill="#2e3237"/>`).join('')}
    <rect x="10" y="10" width="98" height="103" rx="3" style="fill:url(#gr${id})" opacity=".68"/>
    <rect x="10" y="10" width="98" height="103" rx="3" fill="url(#sh${id})" stroke="${color}" stroke-width="1.6"/>
    <rect x="16" y="102" width="26" height="7" rx="1.2" fill="#0009"/><text x="29" y="107.6" text-anchor="middle" class="gear-font" font-size="5" letter-spacing=".6" fill="${color}">${esc(label)}</text>
    ${corners([[7, 7], [111, 7], [7, 116], [111, 116]])}
    ${on ? '' : '<rect x="3" y="3" width="112" height="117" rx="6" fill="#0006"/>'}
  </svg>`;
}

const emptySvg = () => `<svg viewBox="0 0 100 175" aria-hidden="true" focusable="false"><rect x="5" y="3" width="90" height="169" rx="8" fill="#ffffff05" style="stroke:var(--gear-empty)" stroke-width="1.6" stroke-dasharray="6 5"/><text x="50" y="98" text-anchor="middle" class="gear-font" font-size="30" style="fill:var(--gear-empty)">+</text></svg>`;

// ---- Studio skin: flat, rounded gear (the skin is read at call time, so a switch shows on the next redraw) ----
const isStudio = () => typeof document !== 'undefined' && document.documentElement?.dataset?.skin === 'studio';
if (typeof document !== 'undefined') {   // tell the editor to redraw when the skin <select> changes
  document.addEventListener('change', e => { if (e.target && e.target.id === 'skin') document.dispatchEvent(new CustomEvent('skinchange', { detail: document.documentElement.dataset.skin })); });
}
const studioDefs = id => `<radialGradient id="sf${id}" cx="40%" cy="32%"><stop offset="0" stop-color="#f4f5f7"/><stop offset=".55" stop-color="#a8adb4"/><stop offset="1" stop-color="#5b6068"/></radialGradient>` +
  `<pattern id="sg${id}" width="3.2" height="3.2" patternUnits="userSpaceOnUse"><rect width="3.2" height="3.2" fill="#0b0c0d"/><circle cx="1.6" cy="1.6" r=".7" fill="#2b2d31"/></pattern>`;
const fitSize = (text, width, max, k = 0.58) => Math.min(max, width / Math.max(1, text.length * k));

const KEEP_UP = new Set(['BBD', 'NAM', 'IR', 'EQ', 'OD', 'DI', 'US', 'FCM', 'LFO', 'DS']);
/** Studio skin: the catalog's ALL CAPS names in Title Case (short acronyms and model numbers stay as they are). */
export function niceName(name) {
  if (!name || !isStudio()) return name;
  return String(name).replace(/[A-Za-z0-9&+.']+/g, w => KEEP_UP.has(w) || /\d/.test(w) || w !== w.toUpperCase() ? w : w[0] + w.slice(1).toLowerCase());
}
// Studio skin: the amp head is as tall as a pedal (a 140 x 175 box) and the cabinet is a pedal-size box.
const STUDIO_HEAD = [140 / 175, 1], STUDIO_CAB = [140 / 175, 1];
export const gearShape = kind => (isStudio() && (kind === 'amp' || kind === 'capture') ? STUDIO_HEAD : isStudio() && kind === 'cab' ? STUDIO_CAB : GEAR_SHAPE[kind] || GEAR_SHAPE.pedal);
/** Studio cabinet face (pedal units, 100 x 175): three knobs across the top panel, the IR selector under it. */
export const CAB_KNOBS = [{ x: 25, y: 13.6, k: 19 }, { x: 50, y: 13.6, k: 19 }, { x: 75, y: 13.6, k: 19 }], CAB_PICK = { x: 50, y: 40 };
export { isStudio };

function studioHead(eff, on, capture, color) {
  // As tall as a pedal (140 x 175): a control panel with the name, pilot light and knob row, then the speaker grille.
  const id = ++uid, name = niceName(eff.name), words = name.split(' ');
  let lines = [name], ns = fitSize(name, 112, 20, 0.6);
  if (ns < 15 && words.length > 1) {   // a long name goes on two lines
    const cut = Math.ceil(words.length / 2); lines = [words.slice(0, cut).join(' '), words.slice(cut).join(' ')];
    ns = Math.min(18, ...lines.map(l => fitSize(l, 112, 18, 0.6)));
  }
  const ty = lines.length > 1 ? 30 : 38;
  return `<svg viewBox="0 0 140 175" aria-hidden="true" focusable="false"><defs>${studioDefs(id)}</defs>
    <ellipse cx="70" cy="173" rx="64" ry="2.2" fill="#000" opacity=".5"/>
    <rect x="3" y="3" width="134" height="167" rx="11" fill="#1a1b1e" stroke="#fff" stroke-opacity=".1" stroke-width="1"/>
    <rect x="10" y="10" width="120" height="60" rx="6" fill="#0d0e10" stroke="#fff" stroke-opacity=".08" stroke-width=".8"/>
    ${lines.map((l, i) => `<text x="17" y="${ty + i * (ns + 1)}" class="gear-font" font-weight="700" font-size="${ns.toFixed(1)}" fill="#fff">${esc(l)}</text>`).join('')}
    ${capture ? `<text x="17" y="58" class="gear-font" font-size="6" letter-spacing="1.2" fill="${color}">NAM CAPTURE</text>` : ''}
    <circle cx="121" cy="20" r="3" fill="${on ? '#ff3b30' : '#4a1512'}"${on ? ' style="filter:drop-shadow(0 0 3px #ff3b30)"' : ''}/>
    ${Array.from({ length: 6 }, (_, i) => `<circle cx="${24 + i * 18.4}" cy="${capture ? 64 : 60}" r="3.6" style="fill:url(#sf${id})" stroke="#000" stroke-opacity=".5" stroke-width=".5"/>`).join('')}
    <rect x="10" y="76" width="120" height="87" rx="6" fill="url(#sg${id})" stroke="#000" stroke-opacity=".6"/>
    <rect x="10" y="76" width="120" height="2" rx="1" fill="${color}" opacity=".8"/>
    ${on ? '' : '<rect x="3" y="3" width="134" height="167" rx="11" fill="#0007"/>'}
  </svg>`;
}

function studioCab(on, label) {
  // As tall as a pedal and as wide as the amp (140 x 175): the knob panel, the IR selector slot (the board puts the
  // working controls over both: live.js cabKit, CAB_KNOBS / CAB_PICK in 1/100 of this width), then the speakers.
  const id = ++uid, sp = [[45, 100], [95, 100], [45, 143], [95, 143]];
  return `<svg viewBox="0 0 140 175" aria-hidden="true" focusable="false"><defs>${studioDefs(id)}</defs>
    <ellipse cx="70" cy="173" rx="64" ry="2.2" fill="#000" opacity=".5"/>
    <rect x="2" y="2" width="136" height="170" rx="10" fill="#1a1b1e" stroke="#fff" stroke-opacity=".1" stroke-width="1"/>
    <rect x="8" y="8" width="124" height="43" rx="5" fill="#0d0e10" stroke="#fff" stroke-opacity=".08" stroke-width=".7"/>
    <rect x="8" y="54" width="124" height="16" rx="4" fill="#000" stroke="#fff" stroke-opacity=".12" stroke-width=".6"/>
    <rect x="8" y="74" width="124" height="92" rx="6" fill="url(#sg${id})" stroke="#000" stroke-opacity=".6"/>
    ${sp.map(([x, y]) => `<circle cx="${x}" cy="${y}" r="19.5" fill="#09090a" stroke="#2c2e33" stroke-width="1.1"/><circle cx="${x}" cy="${y}" r="4.8" fill="#000" stroke="#2c2e33" stroke-width=".8"/>`).join('')}
    <rect x="52" y="157" width="36" height="7" rx="3.5" fill="#26272b" stroke="#fff" stroke-opacity=".12" stroke-width=".5"/>
    <text x="70" y="162.2" text-anchor="middle" class="gear-font" font-weight="600" font-size="4.4" fill="#fff">${esc(label)}</text>
    ${on ? '' : '<rect x="2" y="2" width="136" height="170" rx="10" fill="#0007"/>'}
  </svg>`;
}

/** Studio stompbox face (pedal units, 100 x 175): a black control panel at the top with the LED, up to four knobs in
 *  one row (five or six: two rows of three), the labels above the knobs and the small switches under them; then the
 *  hinge, the name on the body and the rubber pad. A graphic EQ puts its sliders in the panel. */
export function studioFace(eff) {
  const lay = pedalLayout(eff), t = lay.toggles.length, sw = t === 1 ? [50] : [31, 69];
  if (lay.sliders.length) return { lay, knobs: [], switches: [], slider: { top: 21, h: 40 }, panelB: 72 };
  const n = lay.knobs.length, rows = n > 4 ? 2 : 1, per = rows === 2 ? 3 : Math.max(1, n);
  const k = n <= 1 ? 30 : n === 2 ? 27 : n === 3 ? 24 : 19, rowH = k * 0.86, top = 25;
  const knobs = lay.knobs.map((_, j) => {
    const r = Math.floor(j / per), c = j % per, m = Math.min(per, n - r * per);
    return { x: 8 + 84 * (c + 0.5) / m, y: top + r * (rowH + 10), k };
  });
  const bottom = n ? top + rows * rowH + (rows - 1) * 10 : 22, sy = bottom + 3;
  return { lay, knobs, switches: sw.slice(0, t).map(x => ({ x, y: sy })), slider: null, panelB: Math.max(40, bottom + 5 + (t ? 16 : 0)) };
}
function studioKnobCells(n) { return studioFace({ params: Array.from({ length: n }, () => ({ min: 0, max: 1 })) }).knobs; }
function studioPedal(eff, color, on, bare) {
  const id = ++uid, ink = inkOn(color), face = studioFace(eff), lay = face.lay, pb = face.panelB, hinge = pb + 5;
  const name = String(niceName(eff.name) || ''), code = String(eff.short || '').toUpperCase().slice(0, 8);
  const room = 112 - (hinge + 4);                      // the name sits between the hinge and the pad
  let lines = [name], size = Math.min(room > 22 ? 13 : 11, fitSize(name, 80, 13, 0.66));
  if (size < 10 && name.includes(' ') && room > 20) {
    const w = name.split(' '); let cut = 1, best = 1e9;
    for (let i = 1; i < w.length; i++) { const d = Math.abs(w.slice(0, i).join(' ').length - w.slice(i).join(' ').length); if (d < best) { best = d; cut = i; } }
    lines = [w.slice(0, cut).join(' '), w.slice(cut).join(' ')]; size = Math.min(11.5, ...lines.map(l => fitSize(l, 80, 11.5, 0.66)));
  }
  const nameTop = hinge + 4 + Math.max(0, (room - (lines.length * size * 1.02 + 7)) / 2);
  return `<svg viewBox="0 0 ${PEDAL_W} ${PEDAL_H}" aria-hidden="true" focusable="false"><defs>${miniDefs(id)}
    <linearGradient id="sb${id}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="color-mix(in srgb, ${color} 80%, #fff)"/><stop offset=".08" stop-color="${color}"/><stop offset="1" stop-color="color-mix(in srgb, ${color} 84%, #000)"/></linearGradient>
    <linearGradient id="st${id}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="color-mix(in srgb, ${color} 88%, #fff)"/><stop offset=".1" stop-color="${color}"/><stop offset="1" stop-color="color-mix(in srgb, ${color} 80%, #000)"/></linearGradient>
    <linearGradient id="rb${id}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#26282c"/><stop offset="1" stop-color="#121316"/></linearGradient></defs>
    <ellipse cx="50" cy="173" rx="46" ry="2" fill="#000" opacity=".5"/>
    <rect x="43" y="0.5" width="14" height="5" rx="1.2" fill="#b7bcc3" stroke="#3a3f45" stroke-width=".6"/>
    <rect x="44" y="168" width="12" height="6.5" rx="1.6" fill="#1b1c1f" stroke="#000" stroke-width=".6"/>
    ${Array.from({ length: 5 }, (_, i) => `<path d="M${46 + i * 2} 168.6V174" stroke="#fff" stroke-opacity=".12" stroke-width=".5"/>`).join('')}
    <rect x="1.5" y="4" width="97" height="165" rx="5.5" style="fill:url(#sb${id})" stroke="#000" stroke-opacity=".45" stroke-width=".7"/>
    <rect x="2.2" y="4.7" width="95.6" height="163.6" rx="5" fill="none" stroke="#fff" stroke-opacity=".28" stroke-width=".6"/>
    <rect x="6" y="8" width="88" height="${pb - 8}" rx="3" fill="#121316" stroke="#000" stroke-width=".8"/>
    <rect x="6.6" y="8.6" width="86.8" height="${pb - 9.2}" rx="2.6" fill="none" stroke="#fff" stroke-opacity=".07" stroke-width=".6"/>
    <circle cx="50" cy="14" r="2.3" fill="${on ? '#ff3b30' : '#4a1512'}" stroke="#000" stroke-width=".5"${on ? ' style="filter:drop-shadow(0 0 3px #ff3b30)"' : ''}/>
    ${lay.sliders.length ? eqArt(eff, lay.sliders, bare, '#fff') : ''}
    ${bare ? '' : face.knobs.map((c, j) => { const p = eff.params[lay.knobs[j]]; return `<text x="${c.x}" y="${c.y - 1.6}" text-anchor="middle" class="gear-font" font-size="4.6" font-weight="700" fill="#fff" fill-opacity=".9">${esc(p.name.slice(0, 7))}</text>` + `<circle cx="${c.x}" cy="${c.y + c.k * 0.43}" r="${c.k * 0.3}" fill="#0a0a0b"/><circle cx="${c.x}" cy="${c.y + c.k * 0.43}" r="${c.k * 0.22}" fill="#efe3bf"/>`; }).join('')}
    <rect x="1.5" y="${hinge - 2.4}" width="97" height="2.4" fill="#000" fill-opacity=".36"/>
    <rect x="2.2" y="${hinge}" width="95.6" height="${168.3 - hinge}" rx="0 0 5 5" style="fill:url(#st${id})"/>
    <path d="M3 ${hinge + 0.5}H97" stroke="#fff" stroke-opacity=".35" stroke-width=".6"/>
    ${lines.map((l, i) => `<text x="88" y="${(nameTop + size * 0.82 + i * size * 1.02).toFixed(1)}" text-anchor="end" class="gear-font" font-weight="800" font-size="${size.toFixed(1)}" letter-spacing="-.2" fill="${ink}" fill-opacity=".9">${esc(l)}</text>`).join('')}
    ${code ? `<text x="88" y="${(nameTop + lines.length * size * 1.02 + 5.6).toFixed(1)}" text-anchor="end" class="gear-font" font-weight="700" font-size="5.4" letter-spacing=".4" fill="${ink}" fill-opacity=".75">${esc(code)}</text>` : ''}
    <rect x="14" y="116" width="72" height="48" rx="3" style="fill:url(#rb${id})" stroke="#000" stroke-width=".8"/>
    <rect x="14.6" y="116.6" width="70.8" height="46.8" rx="2.6" fill="none" stroke="#fff" stroke-opacity=".08" stroke-width=".6"/>
    ${on ? '' : '<rect x="1.5" y="4" width="97" height="165" rx="5.5" fill="#0003"/>'}
  </svg>`;
}

/** The drawing of one block. */
export function gearSvg(type, eff, color, on, opts) {
  const kind = gearKind(type, eff);
  return kind === 'empty' ? emptySvg() : kind === 'cab' ? cabSvg(on, undefined, color || undefined) : kind === 'pedal' ? pedalSvg(eff, color, on, opts) : headSvg(eff, on, kind === 'capture', color || undefined);
}

/** A big panel knob: tick scale, knurled skirt, cap and pointer (rotate .knob-pointer to show the value). */
export function knobSvg() {
  const id = ++uid, ticks = Array.from({ length: 11 }, (_, i) => {
    const a = (-135 + 27 * i) * Math.PI / 180, s = Math.sin(a), c = Math.cos(a);
    return `M${(60 + 50 * s).toFixed(1)} ${(60 - 50 * c).toFixed(1)}L${(60 + 57 * s).toFixed(1)} ${(60 - 57 * c).toFixed(1)}`;
  }).join('');
  return `<svg class="knob-svg" viewBox="0 0 120 120" aria-hidden="true" focusable="false"><defs>
    <radialGradient id="cap${id}" cx="38%" cy="32%"><stop offset="0" style="stop-color:var(--knob-cap1)"/><stop offset=".55" style="stop-color:var(--knob-cap2)"/><stop offset="1" style="stop-color:var(--knob-cap3)"/></radialGradient></defs>
    <path d="${ticks}" style="stroke:var(--knob-tick)" stroke-width="2.4" stroke-linecap="round"/>
    <circle cx="60" cy="63" r="41" fill="#000" opacity=".45"/>
    <circle cx="60" cy="60" r="40" style="fill:var(--knob-skirt)"/>
    <circle cx="60" cy="60" r="37" fill="none" stroke="#ffffff22" stroke-width="3" stroke-dasharray="1.2 2.2"/>
    <circle cx="60" cy="60" r="29" style="fill:url(#cap${id})"/>
    <circle cx="60" cy="60" r="29" fill="none" stroke="#0006" stroke-width="1"/>
    <g class="knob-pointer"><line x1="60" y1="60" x2="60" y2="22" style="stroke:var(--knob-pointer)" stroke-width="4.5" stroke-linecap="round"/></g>
  </svg>`;
}

/** A bat-lever toggle for a two-way choice; `up` = the second choice. */
export const toggleSvg = up => `<svg viewBox="0 0 40 70" aria-hidden="true" focusable="false"><rect x="4" y="18" width="32" height="34" rx="4" fill="#0b0b0c" stroke="#ffffff22"/><circle cx="20" cy="35" r="8" fill="#9aa3ad"/><rect class="lever" x="16" y="${up ? 6 : 35}" width="8" height="30" rx="4" style="fill:var(--knob-lever)" stroke="#0008"/></svg>`;
