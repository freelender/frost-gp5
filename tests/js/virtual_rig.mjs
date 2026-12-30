import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import { virtualRigArt, rigGraphic, virtualRig, paintRigValue, paintRigOn, rigStyle, ampProfile, cabProfile, virtualCabArt, patchCable, rigType } from '../../web/virtual_rig.js';
const catalog = async file => (JSON.parse(await fs.readFile(new URL('../../web/'+file, import.meta.url),'utf8'))).effects;
for (const file of ['effects.json','effects-48k.json']) {
  const effects=Object.values(await catalog(file)), get=short=>effects.find(e=>e.short===short);
  for (const eff of effects) {
    const art=virtualRigArt(eff,eff.params.map(p=>p.initial),false);
    assert.ok(art.includes('aria-hidden="true"'));
    assert.ok(art.includes('virtual-gear-off'));
    assert.ok(!art.includes('NaN') && !art.includes('undefined'),eff.short);
    assert.ok(!art.includes('<script'));
  }
  for(const [short,n] of [['SQUASH',2],['HORSE',3],['UK-800',7],['TREM',3],['SPACE',4],['TAPE',3]]) {
    const art=virtualRigArt(get(short));assert.equal([...art.matchAll(/data-rig-pointer=/g)].length,n,short);
  }
  const families = [['NOISE','hinged'],['VIBE','vibe'],['HORSE','centaur'],['FACE','round'],['BIG PI','muff'],['GAIN','compact'],['SCREAM','ts'],['SPRING','rack'],['TAPE','tape']];
  for(const [short,style] of families) {
    assert.equal(rigStyle(get(short)),style,short);
    assert.ok(virtualRigArt(get(short)).includes('data-rig-style="'+style+'"'),short);
  }
  for(const [short,style] of [['US-DLX','blackface-single-combo'],['US-DBL','blackface-twin-combo'],['CHIME','diamond-combo'],['JAZZ','silver-cone-combo'],['UK-800','gold-head'],['SL-100','soldano-head'],['CALI','diamond-head'],['BROWN','striped-head']]) {
    assert.equal(ampProfile(get(short)),style);
    assert.ok(virtualRigArt(get(short)).includes('data-amp-look="'+style+'"'));
  }
  for(const [name,n,size,style] of [['2X12 OPEN BACK',2,12,'neutral'],['1X12 TWEED',1,12,'tweed'],['4X12 MODERN',4,12,'modern'],['2X12 ALNICO',2,12,'neutral'],['Fender 1x12',1,12,'silver'],['Marshall 1960A',4,12,'british'],['Ampeg SVT-810',8,10,'bass'],['BUILT IN',0,0,'neutral'],['custom IR',0,0,'neutral']]) {
    const cab=cabProfile(name);assert.equal(cab.count,n);assert.equal(cab.size,size);assert.equal(cab.finish,style);
    assert.ok(virtualCabArt(name).includes('data-cab-count="'+n+'"'));
  }
  const eq=get('EQ-9'), art=virtualRigArt(eq);assert.ok(rigGraphic(eq));
  assert.equal([...art.matchAll(/data-rig-slider=/g)].length,eq.params.length);
  for(const p of eq.params)assert.ok(art.includes('>'+p.name+'</text>'),p.name);
  assert.ok(!art.includes('31.25'));
  // Update the illustration from a real control's value; does not dispatch a
  // MIDI command or mutate its catalog.
  const amp=get('UK-800'), pointer={v:'rotate(0 40 119)',getAttribute(){return this.v;},setAttribute(_,v){this.v=v;}};
  const svg={querySelector(sel){return sel.includes('data-rig-pointer')?pointer:null;}};
  paintRigValue(svg,amp,0,amp.params[0].max);assert.equal(pointer.v,'rotate(135 40 119)');
  paintRigValue(svg,amp,0,amp.params[0].min);assert.equal(pointer.v,'rotate(-135 40 119)');
  let off;paintRigOn({classList:{toggle(_,v){off=v;}}},false);assert.equal(off,true);
}
assert.equal(virtualRig(),false);
const unsafe=virtualRigArt({short:'<script>&',name:'x',category:0,params:[]});assert.ok(unsafe.includes('&lt;script&gt;&amp;'));
const attrs={},listeners={},storage=new Map();
const picker={value:'',addEventListener(event,fn){listeners[event]=fn;}};
globalThis.document={documentElement:{dataset:attrs},getElementById(){return picker;}};
globalThis.localStorage={getItem(k){return storage.get(k);},setItem(k,v){storage.set(k,v);}};
const {startSkins}=await import('../../web/skin.js');
startSkins();assert.equal(attrs.skin,'frost');assert.equal(attrs.appearance,undefined);
picker.value='virtual-rig';listeners.change();
assert.equal(attrs.skin,'frost');assert.equal(attrs.appearance,'virtual-rig');assert.equal(attrs.palette,undefined);assert.equal(attrs.gear,undefined);assert.equal(storage.get('frost.skin'),'virtual-rig');
startSkins();assert.equal(picker.value,'virtual-rig');assert.ok(virtualRig());
picker.value='posterdark';listeners.change();assert.equal(attrs.appearance,undefined);assert.equal(attrs.skin,'color');assert.equal(attrs.palette,'poster');assert.equal(attrs.tone,'dark');
picker.value='frost';listeners.change();assert.equal(attrs.skin,'frost');assert.equal(attrs.appearance,undefined);assert.equal(attrs.tone,undefined);assert.equal(attrs.palette,undefined);
console.log('Virtual Rig art, both catalog generations, param counts, live art state, escaped text, and independent skin selection passed');

const cable = patchCable({x:20,y:40},{x:70,y:47});
assert.ok(cable.includes('class="vr-patch"'));
assert.ok(cable.includes('translate(20 40) scale(1 1)'));
assert.ok(cable.includes('translate(70 47) scale(-1 1)'));
assert.equal(patchCable({x:70,y:47},{x:20,y:40}),'');
assert.equal(patchCable(null,{x:20,y:40}),'');
assert.ok(virtualCabArt('2X12 OPEN BACK').includes('data-rig-port="out"'));

assert.notDeepEqual(rigType('gold-head'),rigType('diamond-combo'));
assert.notDeepEqual(rigType('hinged'),rigType('round'));
const boss=virtualRigArt(Object.values(await catalog('effects.json')).find(e=>e.short==='WARM'));
assert.ok(boss.includes('data-rig-enclosure="hinged-compact"'));
assert.ok(boss.includes('data-rig-type="hinged"'));
assert.ok(boss.includes('>Chorus</text>'));

const bassEq=Object.values(await catalog('effects.json')).find(e=>e.short==='BASSEQ');
assert.equal([...virtualRigArt(bassEq).matchAll(/data-rig-slider=/g)].length,bassEq.params.length);
assert.ok(virtualRigArt(bassEq).includes('data-rig-enclosure="hinged-compact"'));
