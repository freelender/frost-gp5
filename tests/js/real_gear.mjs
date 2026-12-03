// The realistic pedals (web/real.js): every effect has a face whose controls stay on the enclosure, above the label, and do
// not overlap each other, and every picture it asks for exists.
import assert from 'node:assert/strict';
import { readFileSync, existsSync } from 'node:fs';
const web = new URL('../../web/', import.meta.url);
const R = await import('../../web/real.js?v=1.13.0'), { isGraphicEq } = await import('../../web/gear.js?v=1.13.0');
const { effects, colors } = JSON.parse(readFileSync(new URL('effects.json', web), 'utf8'));
const pictures = new Set(), sizes = new Set();
for (const [t, eff] of Object.entries(effects)) {
  const lay = R.realLayout(eff, isGraphicEq(eff)), F = R.realFace(lay), name = `${t} ${eff.short} (${lay.size})`;
  sizes.add(lay.size);
  const all = [...lay.knobs, ...lay.toggles, ...lay.rest, ...lay.sliders];
  assert.equal(new Set(all).size, all.length, `${name}: a parameter appears twice`);
  assert.equal(all.length, eff.params.length - (eff.short === 'NAM' ? 1 : 0), `${name}: every parameter has a place`);
  if (eff.short !== 'IR') {
    assert.equal(F.knobs.length, lay.knobs.length, name); assert.equal(F.switches.length, lay.toggles.length, name);
    const c = [...F.knobs.map(k => [k.x, k.y, k.k * 0.42]), ...F.switches.map(s => [s.x, s.y, 5.5])];
    c.forEach(([x, y, r], i) => {
      assert.ok(x - r >= 0 && x + r <= F.W && y - r >= R.TOP && y + r <= F.label.y, `${name}: control ${i} leaves the face`);
      c.slice(i + 1).forEach(([x2, y2, r2]) => assert.ok(Math.hypot(x - x2, y - y2) >= r + r2 - 0.5, `${name}: controls overlap`));
    });
  }
  for (const on of [true, false]) for (const bare of [true, false]) for (const m of R.realPedal(eff, colors[eff.category], on, bare, lay).matchAll(/href="([^"?]+)\?/g)) pictures.add(m[1]);
  for (const m of (R.realKnobHtml(eff) + R.realToggleHtml()).matchAll(/src="([^"?]+)\?/g)) pictures.add(m[1]);
}
assert.deepEqual([...sizes].sort(), ['L', 'M', 'S', 'XS']);

// The painted pedals (web/color.js, Skin · Color): the same checks, every effect has its pictogram.
const C = await import('../../web/color.js?v=1.13.0'), { ICONS } = await import('../../web/color_icons.js?v=1.13.0');
for (const [t, eff] of Object.entries(effects)) {
  const lay = C.colorLayout(eff, isGraphicEq(eff)), F = C.colorFace(lay), name = `color ${t} ${eff.short} (${lay.size})`;
  assert.ok(ICONS[eff.short], `${name}: no pictogram`);
  const all = [...lay.knobs, ...lay.toggles, ...lay.rest, ...lay.sliders];
  assert.equal(new Set(all).size, all.length, name); assert.equal(all.length, eff.params.length - (eff.short === 'NAM' ? 1 : 0), name);
  if (eff.short !== 'IR') {
    const c = [...F.knobs.map(k => [k.x, k.y, k.k / 1.044 * 0.75]), ...F.switches.map(s => [s.x, s.y, 4.5]), [F.icon.x, F.icon.y, F.icon.k / 2], [F.led.x, F.led.y, 1.5]];
    c.forEach(([x, y, r], i) => {
      assert.ok(x - r >= 0 && x + r <= F.W && y - r >= 0 && y + r <= 80, `${name}: control ${i} leaves the face`);   // 80 mm: the arrows of the jacks
      c.slice(i + 1).forEach(([x2, y2, r2]) => assert.ok(Math.hypot(x - x2, y - y2) >= r + r2 - 1, `${name}: controls overlap`));
    });
  }
  for (const m of C.colorPedal(eff, colors[eff.category], true, false, lay).matchAll(/href="([^"?]+)\?/g)) pictures.add(m[1]);
}
for (const m of C.colorKnobHtml().matchAll(/src="([^"?]+)\?/g)) pictures.add(m[1]);
for (const p of pictures) assert.ok(existsSync(new URL(p, web)), `missing picture ${p}`);
console.log('real and color gear ok', pictures.size, 'pictures');
