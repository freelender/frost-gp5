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
for (const p of pictures) assert.ok(existsSync(new URL(p, web)), `missing picture ${p}`);
console.log('real gear ok', pictures.size, 'pictures');
