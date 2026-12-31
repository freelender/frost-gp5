import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { paramCC, paramOf, toMessage, actionBytes, actionOf } from '../../web/chocolate.js?v=1.21.24';
import { DemoStore, buildPresetRecord, readPresetRecord } from '../../web/demo_store.js?v=1.21.24';
import { convertPreset, storageLayout, recordSlots, recordStride } from '../../web/store.js?v=1.21.24';
import { simulatedPedal } from '../../web/sim.js?v=1.21.24';
import { LiveChain } from '../../web/live.js?v=1.21.24';

assert.equal(paramCC(2, 3), 22);
assert.deepEqual(toMessage({ kind: 'bypass', on: true }), { channel: 1, type: 1, d1: 0, d2: 127 });
assert.deepEqual(actionBytes({ kind: 'bypass', mode: 'toggle' }), [3, 0, 0, 0]);
assert.deepEqual(actionOf([3, 0, 0, 0]), { kind: 'bypass', mode: 'toggle' });
assert.deepEqual(actionOf([1, 119, 127, 0]), { kind: 'midi', type: 1, d1: 119, d2: 127 });
for (let block = 1; block <= 9; block++) {
  assert.equal(toMessage({ kind: 'block', block, on: true }).d1, block);
  const toggle = { kind: 'block', block, mode: 'toggle' };
  assert.deepEqual(actionBytes(toggle), [3, block, 0, 0]);
  assert.deepEqual(actionOf(actionBytes(toggle)), toggle);
  for (let knob = 1; knob <= 10; knob++) {
    const cc = 10 * block + knob - 1;
    assert.equal(paramCC(block, knob), cc);
    assert.deepEqual(paramOf(cc), { block, knob });
    const action = { kind: 'param', block, knob, value: 42, value2: 127 };
    assert.deepEqual(actionOf(actionBytes(action)), action);
  }
}
for (const cc of [0, 8, 9, 100, 101, 127]) assert.equal(paramOf(cc), null);
assert.deepEqual(storageLayout(4).groups.pst, { firm: 0x54535046, prefix: 'psx-', files: 7, slots: 9, size: 436 });
const chain = { types: [31, ...Array(8).fill(255)], enabled: [1, ...Array(8).fill(0)],
  order: Array.from({ length: 9 }, (_, i) => i), values: [Array.from({ length: 10 }, (_, i) => i), ...Array.from({ length: 8 }, () => [])] };
const record = buildPresetRecord('TEN', chain);
assert.equal(record.length, 436); assert.equal(record[2], 3); assert.equal(recordSlots(record), 9); assert.equal(recordStride(record), 44);
assert.deepEqual(readPresetRecord(record).values, chain.values);
assert.deepEqual(convertPreset(record, 9, 10), record);
assert.throws(() => convertPreset(record, 9, 8), /ten parameters/);
assert.throws(() => convertPreset(record, 6, 8), /ten parameters/);
const legacy = buildPresetRecord('EIGHT', { ...chain, types: [36, ...Array(5).fill(255)], enabled: chain.enabled.slice(0, 6),
  order: chain.order.slice(0, 6), values: [chain.values[0].slice(0, 8), [], [], [], [], []] });
const upgraded = convertPreset(legacy, 9, 10);
assert.deepEqual(readPresetRecord(upgraded).values[0], chain.values[0].slice(0, 8));
assert.deepEqual(convertPreset(upgraded, 6, 8), legacy);
const catalog = JSON.parse(readFileSync(new URL('../../web/effects.json', import.meta.url)));
assert.deepEqual(catalog.effects[31].params.map(p => p.name), ['62.5','125','250','500','1K','2K','4K','8K','16K','LEVEL']);
assert.equal(catalog.effects[31].short, 'EQ-9');
assert.equal(Object.values(catalog.effects).some(e => e.short === 'EQ-7'), false);
const pedal = simulatedPedal(catalog);
await pedal.ask([0x7e, 0x17, 0, 31]);
await pedal.ask([0x7e, 0x18]); await pedal.ask([0x7e, 0x18]);
await pedal.ask([0x7e, 0x15, 0, 9, 100, 0]);
const slot = await new LiveChain(q => pedal.ask(q)).slot(0);
assert.equal(slot.values.length, 10); assert.equal(slot.values[9], 100);
const { isGraphicEq, pedalLayout } = await import('../../web/gear.js?v=1.21.24');
assert.equal(isGraphicEq(catalog.effects[31]), true);
assert.equal(pedalLayout(catalog.effects[31]).sliders.length, 10);
const nativeCatalog = JSON.parse(readFileSync(new URL('../../web/effects-48k.json', import.meta.url)));
const eqCategory = nativeCatalog.categories.indexOf('EQ');
assert.deepEqual(nativeCatalog.picker[eqCategory].map(id => nativeCatalog.effects[id].short),
  ['HLPF', 'LHSHELF', 'EQ-3', 'EQ-5', 'EQ-7', 'BASSEQ', 'EQ-9', 'PEQ-1', 'PEQ-2', 'PEQ-3']);
assert.equal(nativeCatalog.effects[2].name, '3-BAND GRAPHIC EQ');
assert.equal(pedalLayout(nativeCatalog.effects[2]).sliders.length, 4);
for (const [type, names] of [
  [2, ['INSTR', 'LEVEL', '125', '1K', '8K']],
  [118, ['INSTR', 'LEVEL', '80', '240', '750', '2.2K', '6.6K']],
  [119, ['INSTR', 'LEVEL', '80', '170', '350', '750', '1.5K', '3.2K', '6.6K']],
  [31, ['LEVEL', '62.5', '125', '250', '500', '1K', '2K', '4K', '8K', '16K']],
  [116, ['LEVEL', '50', '120', '400', '500', '800', '4.5K', '10K']],
]) {
  assert.deepEqual(nativeCatalog.effects[type].params.map(p => p.name), names);
  const simulator = simulatedPedal(nativeCatalog);
  await simulator.ask([0x7e, 0x17, 0, type]);
  await simulator.ask([0x7e, 0x18]);
  await simulator.ask([0x7e, 0x18]);
  const value = type === 31 || type === 116 ? 55 : 1;
  assert.equal((await simulator.ask([0x7e, 0x15, 0, 0, value, 0]))[2], 1);
  const snapshot = await simulator.ask([0x7e, 0x14, 0]);
  assert.equal(snapshot[8], value, 'editing the first indexed control changes the first value');
}
// The demo keeps the graphic EQs as the pedal does: saved and recalled, every knob is where it was.
for (const [type, kept] of [[2, [3, 4, 5, 2, 1]], [31, [2, 3, 4, 5, 6, 7, 8, 9, 10, 1]], [116, [2, 3, 4, 5, 6, 7, 8, 1]]]) {
  const store = new DemoStore(nativeCatalog), pedal = simulatedPedal(nativeCatalog, store), n = kept.length;
  await pedal.ask([0x7e, 0x17, 0, type]); await pedal.ask([0x7e, 0x18]); await pedal.ask([0x7e, 0x18]);
  const set = Array.from({ length: n }, (_, i) => (type === 2 ? [1, 2, 3, 4, 5][i] : i + 1));
  for (let i = 0; i < n; i++) assert.equal((await pedal.ask([0x7e, 0x15, 0, i, set[i], 0]))[2], 1);
  assert.equal((await pedal.ask([0x7e, 0x20, 30]))[2], 1);
  assert.deepEqual(readPresetRecord(store.record(30)).values[0], kept);
  await pedal.ask([0x7e, 0x15, 0, 1, 0, 0]); await pedal.ask([0x7e, 0x1d, 30]);
  const back = await pedal.ask([0x7e, 0x14, 0]);
  assert.deepEqual(Array.from({ length: n }, (_, i) => back[8 + 2 * i]), set);
}
console.log('Ten-parameter addressing, records, legacy conversion and live replies passed');
