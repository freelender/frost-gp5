import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { crc32 } from '../../web/pedal.js?v=1.21.21';
import { Store, checkPreset, copyPresetEffects, presetEffectPositions, recordStride, samePresetRecord } from '../../web/store.js?v=1.21.21';
import { DemoStore, buildPresetRecord, readPresetRecord } from '../../web/demo_store.js?v=1.21.21';
const seal = r => { new DataView(r.buffer).setUint32(r.length - 4, crc32(r.subarray(0, -4)), true); return r; };
function fixture(name, n, native, source) {
  const types = source ? [29, 42, 3, 255, 1, 19] : [1, 3, 8, 255, 29, 255];
  const chain = { native, types: [...types, ...Array(n-6).fill(255)],
    enabled: [...[1, 0, 1, 0, 1, 1], ...Array(n-6).fill(0)],
    values: Array.from({length:n}, (_, k) => types[k] === 255 || k >= 6 ? [] : [k + 0.125, k + 0.75]),
    order: [...(source ? [5, 1, 2, 0, 4, 3] : [2, 1, 5, 0, 4, 3]), ...Array.from({length:n-6},(_,k)=>k+6)],
    cabs: Array.from({length:n},(_,k)=>types[k]===3?7:0) };
  const r = buildPresetRecord(name, chain);
  r[n===6?27:30] = source ? 2 : 1<<5;  // source TAPE marked CTL, destination empty slot had bit
  r[32 + recordStride(r) * (source ? 1 : 0) + 2] = 1; // bypass field
  return seal(r);
}
for (const [n,native] of [[6,false],[9,false],[9,true]]) {
  const s = fixture('SOURCE', n, native, true), d = fixture('DEST', n, native, false);
  const s0 = s.slice(), d0 = d.slice(), stride = recordStride(d);
  const { record, changes } = copyPresetEffects(s,d,[{from:1,to:2},{from:0,to:0}]);
  assert.deepEqual(changes,[{from:1,to:2,type:42,replaced:null},{from:0,to:0,type:19,replaced:8}]);
  checkPreset(record);
  assert.equal(readPresetRecord(record).name,'DEST');
  assert.deepEqual(readPresetRecord(record).order,readPresetRecord(d).order);
  assert.deepEqual(readPresetRecord(record).cabs,readPresetRecord(d).cabs);
  assert.deepEqual(record.subarray(32+stride*5,32+stride*6),s.subarray(32+stride,32+stride*2)); // exact fractional params, on/off & bypass
  assert.deepEqual(record.subarray(32+stride*2,32+stride*3),s.subarray(32+stride*5,32+stride*6));
  assert.equal(record[n===6?27:30],32); // CTL moved with source, all other bits unchanged
  const allowed = new Set([n===6?27:30,...Array.from({length:stride},(_,k)=>32+stride*5+k),...Array.from({length:stride},(_,k)=>32+stride*2+k),...Array.from({length:4},(_,k)=>record.length-4+k)]);
  for (let k=0;k<record.length;k++) if (!allowed.has(k)) assert.equal(record[k],d[k]);
  assert.deepEqual(s,s0); assert.deepEqual(d,d0);
  assert.throws(()=>copyPresetEffects(s,d,[]),/Select at least/);
  assert.throws(()=>copyPresetEffects(s,d,[{from:1,to:2},{from:0,to:2}]),/different valid/);
  assert.throws(()=>copyPresetEffects(s,d,[{from:2,to:0}]),/Capture and cabinet/);
  assert.throws(()=>copyPresetEffects(s,d,[{from:1,to:1}]),/Capture and cabinet/);
  assert.throws(()=>copyPresetEffects(s,d,[{from:5,to:0}]),/empty block/);
  assert.throws(()=>copyPresetEffects(s,d,[{from:-1,to:0}]),/valid destination/);
  const bad = d.slice(); bad[22]=bad[21]; seal(bad); assert.throws(()=>presetEffectPositions(bad),/Invalid preset block order/);
}
assert.throws(()=>copyPresetEffects(fixture('S',6,false,true),fixture('D',9,false,false),[{from:0,to:0}]),/different record formats/);
const catalog = JSON.parse(readFileSync(new URL('../../web/effects.json',import.meta.url)));
const demo = new DemoStore(catalog), src=await demo.presetGet(0), dst=await demo.presetGet(1);
const patch = copyPresetEffects(src,dst,[{from:5,to:4}]).record;
await demo.presetReplaceChecked(1,dst,patch);
assert.ok(samePresetRecord(await demo.presetGet(1),patch));
assert.ok(samePresetRecord(await demo.presetGet(0),src));
await assert.rejects(demo.presetReplaceChecked(1,dst,patch),/changed since preview/);
// Exercise real Store method with a synthetic grouped file and expected seq.
const store=new Store({},4), G=store.group('pst'); let data=new Uint8Array(G.size*G.slots), writes=0;
data.set(src,0); data.set(dst,G.size);
store.scan=async()=>[{seq:17,firm:G.firm,name:G.prefix+'0'}];
store.readGroup=async()=>data.slice();
store.writeGroup=async(kind,g,updated,say,seq)=>{assert.equal(kind,'pst'); assert.equal(g,0); assert.equal(seq,17);writes++;data=updated.slice();};
await store.presetReplaceChecked(1,dst,patch);
assert.equal(writes,1);assert.deepEqual(data.subarray(0,G.size),src);assert.deepEqual(data.subarray(G.size,2*G.size),patch);
await assert.rejects(store.presetReplaceChecked(1,dst,patch),/changed since preview/);assert.equal(writes,1);
console.log('Preset effect copy: exact slot data, CTL, untouched blocks, stale write guard and validation passed');
