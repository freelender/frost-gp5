import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import { virtualRigArt, rigGraphic, virtualRig, paintRigValue, paintRigBands, paintRigOn, rigStyle, ampProfile, cabProfile, virtualCabArt, patchCable, rigType, fitRigLabel, captureProfile, AMP_VISUAL_CATALOG, virtualNamArt, rigPanelProfile, rigFinish } from '../../web/virtual_rig.js';
const catalog = async file => (JSON.parse(await fs.readFile(new URL('../../web/'+file, import.meta.url),'utf8'))).effects;
for (const file of ['effects.json','effects-48k.json']) {
  const effects=Object.values(await catalog(file)), get=short=>effects.find(e=>e.short===short);
  for (const eff of effects) {
    const art=virtualRigArt(eff,eff.params.map(p=>p.initial),false);
    assert.ok(art.includes('aria-hidden="true"'));
    assert.ok(art.includes('virtual-gear-off'));
    assert.ok(!art.includes('NaN') && !art.includes('undefined'),eff.short);
    assert.ok(!art.includes('<script'));
    const panel=rigPanelProfile(eff);
    assert.ok(panel.family && panel.title && panel.lettering.length===3,eff.short);
    const lum=c=>[1,3,5].map(i=>parseInt(c.slice(i,i+2),16)/255).reduce((v,x,i)=>v+(x<=.04045?x/12.92:((x+.055)/1.055)**2.4)*[.2126,.7152,.0722][i],0);
    const contrast=(a,b)=>(Math.max(lum(a),lum(b))+.05)/(Math.min(lum(a),lum(b))+.05);
    assert.ok(contrast(panel.ink,panel.finish)>=4.5,`Panel contrast: ${eff.short}`);
    assert.ok(contrast(panel.bodyInk,rigFinish(eff))>=4.5,`Body contrast: ${eff.short}`);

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

const longFit=fitRigLabel('NOISE SUPPRESSOR',13,88);
assert.ok(longFit.width<88 && longFit.size<=13);
const wah=Object.values(await catalog('effects.json')).find(e=>e.short==='WAH');
assert.ok(virtualRigArt(wah).includes('data-rig-enclosure="wah-rocker"'));
assert.ok(virtualRigArt(wah).includes('wah-grip-'));
const autoWah=Object.values(await catalog('effects.json')).find(e=>e.short==='ENVWAH');
assert.ok(virtualRigArt(autoWah).includes('data-rig-enclosure="hinged-compact"'));
assert.ok(!virtualRigArt(autoWah).includes('data-rig-enclosure="wah-rocker"'));

for(const p of AMP_VISUAL_CATALOG){
  assert.equal(captureProfile(p.sample).style,p.style,p.sample);
  assert.ok(virtualNamArt(p.sample).includes('data-amp-look="'+p.style+'"'));
}
assert.equal(captureProfile('Mystery','Marshall 1960A').source,'cabinet');
assert.equal(captureProfile('Mystery','Marshall 1960A').style,'gold-head');
assert.equal(captureProfile('Fender Deluxe + Mesa cab','Mesa 4x12').style,'blackface-single-combo');
assert.equal(captureProfile('Marshall Plexi Fender Twin','Mesa 4x12').source,'neutral');
assert.equal(captureProfile('Some unnamed capture','2x12 OPEN BACK').style,'capture-rack');
assert.equal(captureProfile('Some unnamed capture','2x12 OPEN BACK').source,'neutral');
assert.equal(cabProfile('Orange PPC412').finish,'orange');
assert.equal(cabProfile('Orange PPC412').count,4);
assert.equal(cabProfile('Blackstar something').count,0);
assert.ok(virtualNamArt('<script>untrusted</script>').includes('data-amp-source="neutral"'));

for(const [name,style] of [['2555X OD','jubilee-head'],['JCM 800 2203','gold-head'],['AC-30 TB','diamond-combo'],['65 DLX REV','blackface-single-combo'],['Tweed Deluxe','tweed-combo'],['JC-120 Clean','silver-cone-combo'],['DUAL RECTO','diamond-head']]){
  assert.equal(captureProfile(name).style,style,name);
}
assert.equal(cabProfile('1960AV 4x12').finish,'british');
assert.equal(cabProfile('1960AV 4x12').count,4);
assert.equal(cabProfile('V30 SM57').count,0);
assert.equal(captureProfile('AC30 TB','1960AV 4x12').style,'diamond-combo');
assert.equal(captureProfile('mystery','1960AV 4x12').source,'cabinet');
delete globalThis.document; delete globalThis.localStorage;
const {LiveView}=await import('../../web/live.js');
const ctx=Object.create(LiveView.prototype);
Object.assign(ctx,{ui:{models:()=>({1:{label:'AC-30 TB'},2:{label:'Mystery'}})},paths:{slots:[2,3]},chainState:{types:[255,255,33,3]},rigCabLabels:{3:'1960AV 4x12'}});
assert.equal(ctx.rigNamContext(2,{values:[1]}).profile.style,'diamond-combo');
assert.equal(ctx.rigNamContext(2,{values:[2]}).profile.style,'gold-head');
assert.equal(ctx.rigNamContext(2,{values:[2]}).profile.source,'cabinet');
assert.equal(ctx.rigNamContext(2,{values:[0]}).profile.source,'neutral');
ctx.rigCabLabels[3]='V30 SM57';
assert.equal(ctx.rigNamContext(2,{values:[2]}).profile.source,'neutral');

// Graphic EQs of the 48 kHz catalog: INSTR is a switch, not a slider, and moves the band names.
const eqs=Object.values(await catalog('effects-48k.json')).filter(e=>rigGraphic(e) && e.eq_bass_bands);
assert.ok(eqs.length>=3);
for(const eq of eqs){
  const at=v=>eq.params.map((p,i)=>i===eq.eq_instr?v:p.initial), names=v=>[...virtualRigArt(eq,at(v)).matchAll(/data-rig-band="(\d+)"[^>]*>([^<]*)</g)].map(m=>[Number(m[1]),m[2]]);
  const hz=b=>b[0]>=1000?b[0]/1000+'K':String(b[0]), bands=v=>names(v).filter(([i])=>i!==eq.eq_level).map(x=>x[1]);
  assert.equal([...virtualRigArt(eq).matchAll(/data-rig-slider=/g)].length,eq.params.filter(p=>!p.labels).length,eq.short);
  assert.ok(!names(0).some(([i])=>i===eq.eq_instr),eq.short);
  assert.deepEqual(bands(0),eq.eq_bands.map(hz),eq.short);
  assert.deepEqual(bands(1),eq.eq_bass_bands.map(hz),eq.short);
  const texts=names(0).map(([i,t])=>({dataset:{rigBand:String(i),fitWidth:'20'},textContent:t,setAttribute(){}}));
  paintRigBands({querySelectorAll:()=>texts},eq,at(1));
  assert.deepEqual(texts.map(t=>t.textContent),names(1).map(x=>x[1]),eq.short);
}

const inspectorCatalog=Object.values(await catalog('effects.json'));
const panelFor=short=>rigPanelProfile(inspectorCatalog.find(e=>e.short===short));
for(const [model,family] of [['ORANGE','hinged'],['HORSE','centaur'],['CHIME','combo'],['UK-800','head'],['IR','cab'],['WAH','wah'],['EQ-9','eq']]) assert.equal(panelFor(model).family,family,model);
assert.equal(rigPanelProfile(inspectorCatalog.find(e=>e.short==='NAM'),'AC30 TB').family,'combo');
assert.equal(rigPanelProfile(inspectorCatalog.find(e=>e.short==='NAM'),'JCM 800 2203').look,'gold-head');
console.log('Model-matched full-size enclosures and catalog label contrasts passed');
