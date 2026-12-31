// Older/current Studio's raw native record operations preserve Board palette
// metadata without interpreting it as additional CTL slots.
import assert from 'node:assert/strict';
import { crc32 } from '../../web/pedal.js';
import { Store, checkPreset, convertPreset, copyPresetEffects, renamePreset, parsePresetFile, remapPreset } from '../../web/store.js';
import { buildPresetRecord, readPresetRecord } from '../../web/demo_store.js';
const plain=buildPresetRecord('BOARD',{native:true,types:[0,1,255,255,255,255,255,255,255],
  order:[0,1,2,3,4,5,6,7,8],enabled:[1,0,0,0,0,0,0,0,0],values:[[3],[0],[],[],[],[],[],[],[]]});
plain[30]=1;
const seal=r=>{new DataView(r.buffer).setUint32(r.length-4,crc32(r.subarray(0,-4)),true);return r;};
seal(plain);
const tagged=plain.slice();tagged[31]=(64+9)<<1;seal(tagged);checkPreset(tagged);
assert.deepEqual(readPresetRecord(tagged),readPresetRecord(plain));
assert.deepEqual(convertPreset(tagged,9,10,true),tagged);
assert.throws(()=>convertPreset(tagged,9,10,false),/native NAM/);
assert.equal(renamePreset(tagged,'NEW')[31],tagged[31]);
assert.equal(copyPresetEffects(plain,tagged,[{from:0,to:1}]).record[31],tagged[31]);
assert.equal(remapPreset(tagged)[31],tagged[31]);
const s=new Store({},5);s.presetGet=async()=>tagged;
const exported=await s.presetFile(0);
assert.deepEqual(parsePresetFile(JSON.stringify(exported)).record,tagged);
console.log('Native Board color record playback, Studio rename/copy/export/import and legacy refusal passed.');
