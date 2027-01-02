// Studio color feature detection / safe controller saves, using a transport double.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { BOARD_COLORS, Store, presetBoardColor, withPresetBoardColor, recordCrc, renamePreset } from '../../web/store.js';
import { DemoStore, buildPresetRecord } from '../../web/demo_store.js';
import { simulatedPedal } from '../../web/sim.js';
import { crc32 } from '../../web/pedal.js';
const chain = {native:true,types:Array(9).fill(255),enabled:Array(9).fill(0),values:Array.from({length:9},()=>[]),order:Array.from({length:9},(_,i)=>i),cabs:Array(9).fill(0)};
const original = buildPresetRecord('PRESENT',chain);
original[30]=0x5a; original[31]=1;
new DataView(original.buffer).setUint32(original.length-4,crc32(original.subarray(0,-4)),true);
const le = x=>[x&255,(x>>>8)&255,(x>>>16)&255,x>>>24];
let actual=original, calls=[], refuse=false, missAck=false, busy=false, wrongRead=false, lose=0;
const files={ask:async q=>{
  calls.push(q);
  assert.equal(q[0],0x7e);assert.equal(q[1],0x25);
  if(q.length===2)return Uint8Array.of(0x7e,0x25,1,0x43,0x4c,16);
  if(q.length===3&&lose>0&&calls.some(c=>c.length===8)){lose--;return null;}
  if(q.length===3)return Uint8Array.of(0x7e,0x25,1,q[2],presetBoardColor(actual),busy?1:0,...le(recordCrc(actual)));
  if(q.length===8){
    assert.deepEqual(q.slice(4),le(recordCrc(actual)));
    if(!refuse)actual=withPresetBoardColor(actual,q[3]);
    return missAck?null:Uint8Array.of(0x7e,0x25,refuse?0:1,q[2]);
  }
  throw Error('unexpected request');
}};
const store=new Store(files,6);
store.presetGet=async()=>wrongRead?original:actual;
assert.equal(await store.detectBoardColors(),true);
await store.presetSetBoardColor(0,original,3);
assert.deepEqual(actual,withPresetBoardColor(original,3));
assert.equal(actual[30],0x5a);assert.equal(actual[31]&1,1);
assert.equal(calls.filter(q=>q.length===8).length,1);
await assert.rejects(store.presetSetBoardColor(0,original,7),/changed/);
assert.equal(calls.filter(q=>q.length===8).length,1);
const saved=actual; busy=true;
await assert.rejects(store.presetSetBoardColor(0,saved,4),/busy/);busy=false;
refuse=true;await assert.rejects(store.presetSetBoardColor(0,saved,4),/refused/);
assert.equal(actual,saved);refuse=false;
missAck=true;await store.presetSetBoardColor(0,saved,4);missAck=false;
assert.equal(presetBoardColor(actual),4);
calls=[];lose=2;await store.presetSetBoardColor(0,actual,5);   // lost status replies: asked again, not a failed save
assert.equal(presetBoardColor(actual),5);assert.equal(calls.filter(q=>q.length===8).length,1);
calls=[];lose=9;await assert.rejects(store.presetSetBoardColor(0,actual,4),/could not be confirmed/);lose=0;
wrongRead=true;await assert.rejects(store.presetSetBoardColor(0,actual,7),/verify/);wrongRead=false;
assert.equal(presetBoardColor(actual),7);
assert.equal(await new Store({ask:async()=>{throw Error('non-native probed');}},4).detectBoardColors(),false);
assert.equal(await new Store({ask:async()=>null},6).detectBoardColors(),false);
assert.equal(await new Store({ask:async()=>Uint8Array.of(0x7e,0x25,1,0x43,0x4c,15)},6).detectBoardColors(),false);
assert.equal(BOARD_COLORS.length,16);
const lum = c=>c<=.04045?c/12.92:((c+.055)/1.055)**2.4;
for(const color of BOARD_COLORS){
  const [r,g,b]=color.background.match(/\d+/g).map(Number).map(n=>lum(n/255));
  const l=.2126*r+.7152*g+.0722*b;
  assert.ok(color.ink==='#fff'?1.05/(l+.05)>=4.5:(l+.05)/.05>=4.5,color.name);
}
// Demo color saves stay with their preset; v3 demo tags never leave exports.
const catalog=JSON.parse(readFileSync(new URL('../../web/effects.json',import.meta.url)));
const demo=new DemoStore(catalog);
const before=await demo.presetGet(0), other=await demo.presetGet(1);
await demo.presetSetBoardColor(0,before,8);
assert.equal((await demo.presets())[0].boardColor,8);assert.deepEqual(await demo.presetGet(1),other);
await demo.presetRename(0,'NEW NAME');
assert.equal((await demo.presets())[0].boardColor,8);
const sim=simulatedPedal(catalog,demo);
await sim.ask([0x7e,0x20,0,65]);
assert.equal((await demo.presets())[0].boardColor,8);
const file=await demo.presetFile(0), exp=Uint8Array.from(atob(file.record),x=>x.charCodeAt(0));
assert.equal(presetBoardColor(exp,true),0);
await demo.presetSwap(0,1);
assert.equal((await demo.presets())[1].boardColor,8);
console.log('Studio capability, palette contrast, stale/busy/refused/missing-ack/readback, demo roundtrip passed.');

// Older firmware never answers the question for colors: it is asked once everything is read, and nothing waits for it.
const appSource=readFileSync(new URL('../../web/app.js',import.meta.url),'utf8');
const connectSource=appSource.slice(appSource.indexOf('async function connect(link)'),appSource.indexOf('function disconnect()'));
assert.ok(connectSource.lastIndexOf('detectColors();')>connectSource.lastIndexOf('await refreshAll()'));
assert.ok(!connectSource.includes('await detectColors()'));
