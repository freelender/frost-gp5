// Demo preset store and the simulated pedal's preset recall / save (7E 1C, 1D, 20). Host evidence only.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { DemoStore, buildPresetRecord, readPresetRecord } from '../../web/demo_store.js?v=1.12.0';
import { simulatedPedal } from '../../web/sim.js?v=1.12.0';
const catalog = JSON.parse(readFileSync(new URL('../../web/effects.json', import.meta.url)));
const store = new DemoStore(catalog);
// seeds
const list = await store.presets();
assert.deepEqual(Object.keys(list).map(Number), [0, 1, 2, 3, 4, 5, 6, 7]);
assert.equal(list[0].name, 'CLEAN SPARKLE'); assert.equal(list[7].name, 'ACOUSTIC SHEEN');
for (let i = 0; i < 8; i++) assert.equal((await store.presetGet(i)).length, 264);
assert.equal(await store.presetGet(8), null);
// round trip
const chain = { types: [1, 3, 45, 255, 22, 19], enabled: [1, 0, 1, 0, 1, 1], values: [[30], [], [32, 62, 60], [], [40], [22, 2]], order: [2, 0, 1, 5, 4, 3], cabs: [0, 0, 0, 0, 0, 0] };
const back = readPresetRecord(buildPresetRecord('ROUND TRIP', chain));
assert.equal(back.name, 'ROUND TRIP'); assert.deepEqual(back.types, chain.types); assert.deepEqual(back.enabled, chain.enabled);
assert.deepEqual(back.values, chain.values); assert.deepEqual(back.order, chain.order);
assert.throws(() => readPresetRecord(new Uint8Array(264)));   // not a preset
// saving changes what presetGet returns
const before = await store.presetGet(2);
await store.presetPut(2, buildPresetRecord('CHANGED', chain));
const after = await store.presetGet(2);
assert.notDeepEqual([...before], [...after]); assert.equal(readPresetRecord(after).name, 'CHANGED');
const copy = await store.presetGet(2); copy[0] = 0; assert.equal((await store.presetGet(2))[0], 0x46);   // copies, not references
// simulated pedal
const sim = simulatedPedal(catalog, new DemoStore(catalog));
const q = (...b) => sim.ask(b);
const st = await q(0x7e, 0x1c); assert.equal(st.length, 10); assert.equal(st[2], 1); assert.equal(st[3], 0);
const seed = readPresetRecord(await new DemoStore(catalog).presetGet(4));
assert.deepEqual([...(await q(0x7e, 0x1d, 4)).subarray(0, 3)], [0x7e, 0x1d, 1]);
assert.equal((await q(0x7e, 0x1c))[3], 4);
for (let s = 0; s < 6; s++) {
  const r = await q(0x7e, 0x14, s);
  assert.equal(r[4], seed.types[s]); assert.equal(r[5], seed.enabled[s]);
  for (let k = 0; k < r[7]; k++) assert.equal(((r[8 + 2 * k] | (r[9 + 2 * k] << 8)) << 16) >> 16, seed.values[s][k]);
}
assert.equal((await q(0x7e, 0x1d, 30))[2], 0);   // empty preset: refused, chain unchanged
assert.equal((await q(0x7e, 0x14, 0))[4], seed.types[0]);
// save writes back
await q(0x7e, 0x16, 0, 0);
const name = [...new TextEncoder().encode('SAVED ONE')];
assert.equal((await q(0x7e, 0x20, 9, ...name))[2], 1);
await q(0x7e, 0x1d, 0); await q(0x7e, 0x1d, 9);
assert.equal((await q(0x7e, 0x14, 0))[5], 0);
assert.equal((await q(0x7e, 0x14, 0))[4], seed.types[0]);
assert.equal((await q(0x7e, 0x20, 60, ...name))[2], 0);
// without a store: as before
const plain = simulatedPedal(catalog);
assert.equal(await plain.ask([0x7e, 0x1c]), null); assert.equal(await plain.ask([0x7e, 0x1d, 0]), null);
assert.deepEqual([...await plain.ask([0x7e, 0x20, 1, 65])], [0x7e, 0x20, 0]);
assert.equal((await plain.ask([0x7e, 0x14, 0]))[4], 34);
console.log('demo store checks passed');
