// Optional Virtual Rig artwork. This is a presentation layer only: the Frost
// workbench owns every live control, value, state and editing operation.
import { graphicBandIndex, graphicBandLabel } from './eq_models.js?v=1.21.26';
export const virtualRig = () => typeof document !== 'undefined' && document.documentElement?.dataset?.appearance === 'virtual-rig';
const familyPaint = ['#b76828','#a93637','#466c45','#e4e4df','#326b6a','#953d35','#4a5057','#363a40','#5f8041'];
// Reference silhouettes and finishes follow the manufacturer's product pages
// and the Frost Effects list. They are original drawings, not product photos.
// The names and controls remain Frost's actual DSP models.
const profiles = {
  SCREAM: ['ts','#387744'], BLUESY: ['hinged','#2e62ad'], HORSE: ['centaur','#c7a560'],
  BREAK: ['wide','#242427'], OBSESS: ['compact','#e6e0d0'], YELLOW: ['hinged','#dbaa19'],
  RANGER: ['vintage','#8b8c80'], CLEARDRV: ['compact','#c5a77c'],
  ORANGE: ['hinged','#dd6320'], MOUSE: ['rat','#242629'], PLUS: ['compact','#d9af28'],
  MEGA: ['hinged','#242425'], SAW: ['hinged','#292a2b'], FACE: ['round','#c63b32'],
  'BIG PI': ['muff','#b9b7ad'], BLAST: ['hinged','#a1a3a2'], OCTAVIA: ['wide','#d8d6ca'],
  DIGI: ['hinged','#f1eee3'], BBD: ['hinged','#b74e78'], SPACE: ['hinged','#17191a'],
  SPRING: ['rack','#aa9469'], PAD: ['wide','#9bafa8'], GRAIN: ['wide','#e4dfd0'],
  PHASE: ['compact','#df7b28'], WARM: ['hinged','#53b2cf'], LADY: ['muff','#bfc2b5'],
  JET: ['wide','#727b83'], VIBE: ['vibe','#242323'], WARBLE: ['hinged','#436ab3'],
  TREM: ['hinged','#39804a'], ENVWAH: ['hinged','#b0a13e'], WAH: ['wah','#25272a'],
  SWELL: ['hinged','#26272a'], SLICER: ['hinged','#73a5be'], SUBOCT: ['hinged','#986b40'], BASSWAH: ['compact','#486477'], FOXY: ['wide','#bf9c5b'], RICOCHET: ['wide','#b73129'], DOUBLER: ['compact','#e0dfd8'],
  SQUASH: ['compact','#ba2e32'], BLEND: ['compact','#303d47'], 'EQ-9': ['graphic','#a4a9ac'],
  BASSEQ: ['graphic','#ac9a60'], CALIEQ: ['graphic','#292c30'], NOISE: ['hinged','#e5e1d3'],
  NOISEX: ['hinged','#d8dce0'], OPTO: ['rack','#b9bbba'], GAIN: ['compact','#e9e5d9'],
  ACOUST: ['hinged','#e3c75a'], LINESEL: ['screen','#dedfe0'], RAINSEL: ['screen','#6085a4'],
  SPLIT: ['screen','#4c737a'], OCTAVE: ['wide','#b8bdb9'], BASS: ['hinged','#865c35'],
  SYNTH: ['wide','#909d9d'], WHAMMY: ['wah','#b7342d'], HARMNY: ['wide','#356793'],
  TAPE: ['tape','#526e4a'], DUALECHO: ['screen','#57636d'], FREEZE: ['compact','#bcb3ae'],
  HLPF: ['rack','#9eabad'], 'MB-CMP': ['rack','#5c7179'], DEESS: ['rack','#a1a6b0'],
  LOFI: ['tape','#a78258'], CLEARCOAT: ['rack','#64747d'], ANTDLY: ['compact','#be795f'],
};
export const rigStyle = e => !e ? 'compact' : e.category === 7 ? 'amp' : e.short === 'IR' ? 'cab' :
  profiles[e.short]?.[0] || (graphic(e) ? 'graphic' : e.params?.length > 6 ? 'wide' : ['compact','rat','screen','rack','wide','compact','screen','amp','wide'][e.category] || 'compact');
// Amp silhouettes: combo vs. head, the control-panel finish and grille
// are matched to the named inspiration, not a fabricated brand logo.
const ampLooks = {
  'US-DLX': ['blackface-single-combo','#222529'], 'US-DBL': ['blackface-twin-combo','#222529'],
  CHIME: ['diamond-combo','#a98a59'], JAZZ: ['silver-cone-combo','#363c40'],
  'UK-800': ['gold-head','#c4a66b'], 'SL-100': ['soldano-head','#dad9cb'],
  CALI: ['diamond-head','#aeb2b5'], BROWN: ['striped-head','#deddd4'],
  NAM: ['capture-rack','#a9b0b9'], BASSAMP: ['bass-head','#a4afb1'],
};
// Named families are used only to pick artwork. They never assert which
// hardware was captured, change a file, or change the audio model.
// Specific models outrank a bare brand; competing specific models are
// intentionally ambiguous. A verified neighboring IR is a fallback hint.
export const AMP_VISUAL_CATALOG = [
  {brand:'Fender',family:'Deluxe / Princeton',badge:'DELUXE',style:'blackface-single-combo',finish:'#222529',cab:'silver',sample:'Fender Deluxe Reverb',model:/\b(?:DELUXE(?: REVERB)?|PRINCETON|US DLX|DLX(?: REV)?)\b/},
  {brand:'Fender',family:'Twin / Super Reverb',badge:'TWIN',style:'blackface-twin-combo',finish:'#222529',cab:'silver',sample:'Fender Twin Reverb',model:/\b(?:TWIN(?: REVERB)?|SUPER REVERB|US DBL|CLEAN COMBO 2X12)\b/,brandMatch:/\bFENDER\b/},
  {brand:'Fender',family:'Tweed / Bassman',badge:'TWEED',style:'tweed-combo',finish:'#c9aa69',cab:'tweed',sample:'Fender Bassman Tweed',model:/\b(?:BASSMAN|TWEED|5E3|5F6A)\b/},
  {brand:'Vox',family:'AC15 / AC30',badge:'CHIME',style:'diamond-combo',finish:'#a98a59',cab:'diamond',sample:'Vox AC30',model:/\b(?:AC ?(?:15|30)(?:C2|CC2|HW)?|V212C|CHIME 30|BRIT CHIME)\b/,brandMatch:/\bVOX\b/},
  {brand:'Marshall',family:'JCM800 / JCM900 / DSL / JVM',badge:'UK-800',style:'gold-head',finish:'#c4a66b',cab:'british',sample:'Marshall JCM800',model:/\b(?:JCM ?(?:800|900|2000)?|JVM(?: ?(?:205|210|410))?|DSL(?: ?(?:1|5|20|40|100)[A-Z]?)?|2203|2204|UK 800|1960[ABV]+)\b/,brandMatch:/\bMARSHALL\b/},
  {brand:'Marshall',family:'Silver Jubilee',badge:'JUBILEE',style:'jubilee-head',finish:'#bfc4c5',cab:'british',sample:'Marshall Silver Jubilee 2555',model:/\b(?:SILVER JUBILEE|JUBILEE|2555X?|2550|2525)\b/},
  {brand:'Marshall',family:'Plexi / JTM',badge:'PLEXI',style:'plexi-head',finish:'#c6a765',cab:'british',sample:'Marshall Plexi',model:/\b(?:PLEXI|JTM ?(?:30|45)|1959SLP|BRIT 50 CRUNCH)\b/},
  {brand:'Mesa/Boogie',family:'Rectifier / Mark',badge:'CALI',style:'diamond-head',finish:'#aeb2b5',cab:'modern',sample:'Mesa Dual Rectifier',model:/\b(?:DUAL RECTIFIER|TRIPLE RECTIFIER|RECTO|RECTIFIER|MARK (?:IIC\+?|II|III|IV|V|VII)|CALI HIGH GAIN|MODERN HIGH GAIN)\b/,brandMatch:/\b(?:MESA|BOOGIE)\b/},
  {brand:'Soldano',family:'SLO',badge:'SLO',style:'soldano-head',finish:'#dad9cb',cab:'modern',sample:'Soldano SLO-100',model:/\b(?:SLO ?(?:30|100)|SL 100|LEAD 100 HOT)\b/,brandMatch:/\bSOLDANO\b/},
  {brand:'EVH / Peavey',family:'5150 / 6505',badge:'5150',style:'striped-head',finish:'#deddd4',cab:'modern',sample:'EVH 5150',model:/\b(?:5150(?:III|II)?|6505(?:\+|PLUS)?)\b/,brandMatch:/\b(?:EVH|PEAVEY)\b/},
  {brand:'Roland',family:'Jazz Chorus',badge:'JAZZ',style:'silver-cone-combo',finish:'#363c40',cab:'silver',sample:'Roland JC-120',model:/\b(?:JC ?(?:40|77|120)|JAZZ CHORUS)\b/,brandMatch:/\bROLAND\b/},
  {brand:'Orange',family:'Rocker / Rockerverb / OR',badge:'ROCKER',style:'orange-head',finish:'#e07128',cab:'orange',sample:'Orange Rockerverb',model:/\b(?:ROCKERVERB|ROCKER ?(?:15|30)|OR ?(?:15|50|80|100|120)|TH ?(?:30|100)|TINY TERROR|PPC ?(?:212|412))\b/,brandMatch:/\bORANGE\b/},
  {brand:'Hiwatt',family:'Custom / DR103',badge:'CUSTOM',style:'hiwatt-head',finish:'#e0ded2',cab:'hiwatt',sample:'Hiwatt DR103',model:/\b(?:DR ?103|DR ?504|HIWATT CUSTOM)\b/,brandMatch:/\bHIWATT\b/},
  {brand:'Friedman',family:'BE / Dirty Shirley',badge:'BROWN EYE',style:'friedman-head',finish:'#bfa162',cab:'british',sample:'Friedman BE100',model:/\b(?:BE ?(?:50|100)|BROWN EYE|DIRTY SHIRLEY|RUNT ?(?:20|50))\b/,brandMatch:/\bFRIEDMAN\b/},
  {brand:'Blackstar',family:'HT / Studio / Artisan',badge:'HT',style:'blackstar-head',finish:'#2b2d30',cab:'blackstar',sample:'Blackstar HT Club 40',model:/\b(?:HT (?:CLUB|STAGE|METAL|STUDIO)|BLACKSTAR STUDIO|ARTISAN ?(?:15|30|100))\b/,brandMatch:/\bBLACKSTAR\b/},
  {brand:'Bogner',family:'Ecstasy / Uberschall',badge:'ECSTASY',style:'bogner-head',finish:'#bca166',cab:'modern',sample:'Bogner Ecstasy',model:/\b(?:ECSTASY|UBERSCHALL|SHIVA)\b/,brandMatch:/\bBOGNER\b/},
  {brand:'Diezel',family:'VH4 / Herbert',badge:'VH4',style:'diezel-head',finish:'#acb3b7',cab:'modern',sample:'Diezel VH4',model:/\b(?:VH ?4|HERBERT|HAGEN)\b/,brandMatch:/\bDIEZEL\b/},
  {brand:'ENGL',family:'Powerball / Savage',badge:'POWER',style:'engl-head',finish:'#464a4d',cab:'modern',sample:'ENGL Powerball',model:/\b(?:POWERBALL|FIREBALL|SAVAGE ?120)\b/,brandMatch:/\bENGL\b/},
  {brand:'Matchless',family:'DC-30',badge:'CHIEF',style:'matchless-combo',finish:'#dad1af',cab:'diamond',sample:'Matchless DC30',model:/\b(?:DC ?30|CHIEFTAIN|LIGHTNING ?15)\b/,brandMatch:/\bMATCHLESS\b/},
  {brand:'Dumble',family:'Overdrive Special',badge:'ODS',style:'dumble-head',finish:'#949b9e',cab:'silver',sample:'Dumble Overdrive Special',model:/\b(?:OVERDRIVE SPECIAL|ODS|STEEL STRING SINGER)\b/,brandMatch:/\bDUMBLE\b/},
  {brand:'Ampeg',family:'SVT / B-15',badge:'BASS',style:'bass-head',finish:'#a4afb1',cab:'bass',sample:'Ampeg SVT',model:/\b(?:SVT(?: ?(?:CL|VR|810))?|B ?15|BASS TUBE 300)\b/,brandMatch:/\bAMPEG\b/},
];
const normalizedName = n => String(n||'').toUpperCase().replace(/[_.–—-]+/g,' ').replace(/\s+/g,' ').trim();
function nameProfile(name) {
  const n=normalizedName(name);
  if(!n || /^(?:NAM|UNKNOWN|EMPTY|NO CAPTURE|BUILT IN|DEFAULT|MODEL \d+)$/.test(n))return null;
  let models=AMP_VISUAL_CATALOG.filter(p=>p.model.test(n));
  // Tweed Deluxe/5E3 is specifically the tweed enclosure, not blackface.
  if (/\b(?:TWEED|5E3)\b/.test(n) && models.every(p=>p.brand==='Fender')) {
    models=models.filter(p=>p.style==='tweed-combo');
  }
  if(models.length===1)return {...models[0],match:'model'};
  if(models.length>1)return null;
  const brands=AMP_VISUAL_CATALOG.filter(p=>p.brandMatch?.test(n));
  return brands.length===1?{...brands[0],match:'brand'}:null;
}
const genericAmp = {brand:'',family:'Neutral capture',badge:'NAM',style:'capture-rack',finish:'#a9b0b9',cab:'neutral'};
// Do not infer an amp from a cabinet's brand if the capture name already
// identifies another amp. Multiple conflicting capture names stay neutral.
export function captureProfile(name='',cabName='') {
  const first=normalizedName(name).split(/\s+(?:WITH|INTO|THROUGH|CAB)\s+|\s*\+\s*/)[0];
  const own=nameProfile(first);
  if(own)return {...own,badge:own.match==='brand'?'NAM':own.badge,source:'capture'};
  const hasConflict=AMP_VISUAL_CATALOG.filter(p=>p.model.test(first)||p.brandMatch?.test(first)).length>1;
  const fromCab=!hasConflict&&nameProfile(cabName);
  if(fromCab)return {...fromCab,badge:'NAM',source:'cabinet'};
  return {...genericAmp,source:'neutral'};
}
export const ampProfile = (e,name='',cabName='') => e?.short==='NAM'?captureProfile(name,cabName).style:ampLooks[e?.short]?.[0] || 'head';
const ampPaint = Object.fromEntries(Object.entries(ampLooks).map(([k,v])=>[k,v[1]]));
/** A filename/label is not proof of hardware. Infer speaker layout only from
 * explicit sizes or an unambiguous model name; do not claim a speaker, mic,
 * enclosure, or actual IR contents for unknown/default/missing cabinets. */
export function cabProfile(name = '') {
  const n=normalizedName(name), m=n.match(/(?:^|[^0-9])([12468])\s*[X×]\s*(8|10|12|15)(?=$|[^0-9])/);
  const model= /\b1960[ABV]*\b/.test(n)?[4,12]:/\bSVT ?810\b/.test(n)?[8,10]:/\bPPC ?412\b/.test(n)?[4,12]:/\bPPC ?212\b/.test(n)?[2,12]:null;
  const count=m?Number(m[1]):model?.[0]||0, size=m?Number(m[2]):model?.[1]||0;
  const named=nameProfile(n);
  const finish=/TWEED|\b59 BASSMAN/.test(n)?'tweed':/VOX|\bAC ?30\b/.test(n)?'diamond':/FENDER|BLACKFACE|DELUXE REVERB|TWIN REVERB|SILVERFACE/.test(n)?'silver':/MESA|RECTO|RECTIFIER|MODERN/.test(n)?'modern':/MARSHALL|1960/.test(n)?'british':/AMPEG|SVT|BASS/.test(n)?'bass':/PPC ?(?:212|412)|ORANGE/.test(n)?'orange':named?.cab||'neutral';
  return {count,size,finish,caption:count?count+'×'+size:'CAB IR'};
}
export const rigFinish = (eff, name='', cabName='') => !eff ? '#3c4045' : eff.short === 'IR' ? '#35393e' :
  eff.category === 7 ? (eff.short==='NAM'?captureProfile(name,cabName).finish:ampPaint[eff.short] || '#c4a66b') :
  profiles[eff.short]?.[1] || familyPaint[eff.category] || '#4b5055';
export function rigLightFinish(eff,name='',cabName='') {
  const c=rigFinish(eff,name,cabName), channels=[1,3,5].map(i=>parseInt(c.slice(i,i+2),16));
  return channels[0]*.299+channels[1]*.587+channels[2]*.114 >= 155;
}
const escape = s => String(s ?? '').replace(/[&<>"']/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'})[c]);
const fraction = (p, value) => Math.max(0, Math.min(1, ((Number.isFinite(value) ? value : p.initial) - p.min) / ((p.max - p.min) || 1)));
const angle = (p, v) => -135 + 270 * fraction(p, v);
const graphic = e => /^EQ-\d+$/.test(e.short) || /GRAPHIC EQ/i.test(e.name || '');
let serial = 0;
/** A graphic EQ's band is named after its frequency, which INSTR (GTR / BASS) moves on EQ-3, EQ-5 and EQ-7. */
const bandName = (eff, vals, i) => {
  const band = eff.eq_bass_bands ? graphicBandIndex(eff, i) : -1;
  return band >= 0 ? graphicBandLabel(eff, vals, band) : eff.params[i].name;
};

function defs(id, color) {
  return `<defs>
  <linearGradient id="rig-metal-${id}" x1="0" y1="0" x2="0" y2="1"><stop stop-color="#e5e7e8"/><stop offset=".28" stop-color="#94999f"/><stop offset=".5" stop-color="#e0e2e3"/><stop offset="1" stop-color="#555a60"/></linearGradient>
  <linearGradient id="rig-body-${id}" x1="0" y1="0" x2="1" y2="1"><stop stop-color="color-mix(in srgb,${color} 92%, white)"/><stop offset=".45" stop-color="${color}"/><stop offset="1" stop-color="color-mix(in srgb,${color} 72%,black)"/></linearGradient>
  <radialGradient id="rig-knob-${id}" cx=".35" cy=".26" r=".78"><stop stop-color="#5c6167"/><stop offset=".55" stop-color="#26292d"/><stop offset="1" stop-color="#111213"/></radialGradient>
  <pattern id="rig-grille-${id}" width="4" height="4" patternUnits="userSpaceOnUse"><path d="M0 0h4v4H0z" fill="#1b1e20"/><path d="M0 0h4M0 2h4M0 0v4M2 0v4" stroke="#494b4b" stroke-width=".45"/></pattern>
  <pattern id="rig-tolex-${id}" width="5" height="5" patternUnits="userSpaceOnUse"><rect width="5" height="5" fill="#222427"/><path d="M1 0L4 1 3 3 1 4M0 2L2 1" stroke="#35383a" stroke-width=".55" fill="none"/></pattern>
  </defs>`;
}
const screw = (x,y,id) => `<circle cx="${x}" cy="${y}" r="2.2" fill="url(#rig-metal-${id})" stroke="#36393c" stroke-width=".6"/><path d="M${x-1.4} ${y+0.7}l2.8 -1.4" stroke="#41454a" stroke-width=".6"/>`;
/** A fixed fitting width keeps decorative lettering inside its assigned panel
 *  on every platform, even when a different fallback font is available. */
export function fitRigLabel(text, size, max) {
  const units = [...String(text)].reduce((n,c)=>n+(/[MW@%&]/.test(c)?.91:/[Il1i .,:!|]/.test(c)?.34:/[A-Z0-9]/.test(c)?.68:.54),0);
  const safe=Math.max(1,max-Math.min(max>=30?4.5:2.5,max*.22)); // reserve room for glyph overhang
  const fontSize=Math.max(3.4,Math.min(size,safe/Math.max(units,.01)));
  return { size: Math.round(fontSize*100)/100, width: Math.min(safe,Math.max(1,fontSize*units)) };
}
function fittedText(x,y,text,size,ink,max,opts={}) {
  const fit=fitRigLabel(text,size,max);
  return `<text x="${x}" y="${y}" font-family="${opts.family||'system-ui,sans-serif'}" font-size="${fit.size}" font-weight="${opts.weight||800}" font-style="${opts.fontStyle||'normal'}" text-anchor="middle" fill="${ink}" data-fit-width="${max}" textLength="${fit.width.toFixed(2)}" lengthAdjust="spacingAndGlyphs"${opts.extra||''}>${escape(text)}</text>`;
}
function miniKnob(x,y,r,p,i,value,id,ink,caption=p.name,cap=null,max=28) {
  return `${fittedText(x,y-r-4,caption,caption.length>6?4.5:5.5,ink,max,{weight:700,extra:' class="vr-control-caption"'})}
    <circle cx="${x}" cy="${y+1.5}" r="${r+1}" fill="#141414" opacity=".65"/>
    <circle cx="${x}" cy="${y}" r="${r}" fill="${cap || `url(#rig-knob-${id})`}" stroke="#0b0c0d" stroke-width=".7"/>
    <circle cx="${x}" cy="${y}" r="${r-1.1}" fill="none" stroke="#b4b9bb" stroke-opacity=".34" stroke-width="1" stroke-dasharray=".8 1.6"/>
    <g data-rig-pointer="${i}" transform="rotate(${angle(p,value)} ${x} ${y})"><path d="M${x} ${y-2}V${y-r+1.8}" stroke="${cap === '#bfc4c3' ? '#151515' : '#eee9dc'}" stroke-width="1.5" stroke-linecap="round"/></g>`;
}
const label = (x,y,text,size=9,ink='#f4f2eb',max=96) => fittedText(x,y,text,size,ink,max);
// Lettering is inspired by the reference enclosure families, with ordinary
// available fonts and Frost model names instead of copied brand wordmarks.
const typeLooks = {
  hinged:['Avenir Next, Century Gothic, Futura, Jost, Arial, sans-serif',600,'normal'],
  ts:['Arial, Helvetica, sans-serif',800,'italic'],
  centaur:['Georgia, Times New Roman, serif',700,'normal'],
  round:['Arial Black, Impact, sans-serif',900,'normal'],
  rat:['Impact, Arial Narrow, sans-serif',900,'normal'],
  muff:['Impact, Barlow Condensed, Arial Black, sans-serif',900,'normal'],
  vibe:['Georgia, Times New Roman, serif',800,'italic'],
  tape:['Georgia, Times New Roman, serif',600,'italic'],
  compact:['Arial Narrow, Arial, sans-serif',800,'normal'],
  wide:['Arial Black, Arial, sans-serif',800,'normal'],
  rack:['Arial Narrow, Barlow Condensed, Helvetica, sans-serif',700,'normal'],
  screen:['Arial, Helvetica, sans-serif',700,'normal'],
  graphic:['Arial Narrow, Arial, sans-serif',700,'normal'],
  wah:['Arial Black, Impact, sans-serif',800,'italic'],
  'blackface-single-combo':['Snell Roundhand, Brush Script MT, Z003, cursive, Georgia, serif',700,'italic'],
  'blackface-twin-combo':['Snell Roundhand, Brush Script MT, Z003, cursive, Georgia, serif',700,'italic'],
  'diamond-combo':['Georgia, Times New Roman, serif',900,'normal'],
  'silver-cone-combo':['Arial, Helvetica, sans-serif',700,'italic'],
  'gold-head':['Snell Roundhand, Brush Script MT, Z003, cursive, Georgia, serif',700,'italic'],
  'diamond-head':['Georgia, Times New Roman, serif',900,'italic'],
  'striped-head':['Impact, Barlow Condensed, Arial Black, sans-serif',900,'italic'],
  'soldano-head':['Arial Black, Arial, sans-serif',900,'italic'],
  'capture-rack':['Arial Narrow, Barlow Condensed, Helvetica, sans-serif',700,'normal'],
  'tweed-combo':['Georgia, Times New Roman, serif',700,'italic'],
  'plexi-head':['Snell Roundhand, Brush Script MT, Z003, cursive, serif',700,'italic'],
  'jubilee-head':['Snell Roundhand, Brush Script MT, Z003, cursive, serif',700,'italic'],
  'orange-head':['Cooper Black, Georgia, serif',900,'normal'],
  'hiwatt-head':['Arial Black, Arial, sans-serif',900,'normal'],
  'friedman-head':['Arial Narrow, Barlow Condensed, Arial, sans-serif',900,'italic'],
  'blackstar-head':['Arial Black, Arial, sans-serif',800,'normal'],
  'bogner-head':['Georgia, Times New Roman, serif',800,'italic'],
  'diezel-head':['Arial Black, Arial, sans-serif',900,'normal'],
  'engl-head':['Impact, Barlow Condensed, Arial, sans-serif',900,'normal'],
  'matchless-combo':['Georgia, Times New Roman, serif',800,'normal'],
  'dumble-head':['Snell Roundhand, Brush Script MT, Z003, cursive, serif',700,'italic'],
  orange:['Cooper Black, Georgia, serif',900,'normal'],
  hiwatt:['Arial Black, Arial, sans-serif',900,'normal'],
  blackstar:['Arial Black, Arial, sans-serif',800,'normal'],
  'bass-head':['Arial Black, Arial, sans-serif',800,'normal'],
  tweed:['Georgia, Times New Roman, serif',700,'italic'],
  silver:['Snell Roundhand, Brush Script MT, Z003, cursive, Georgia, serif',700,'italic'],
  diamond:['Georgia, Times New Roman, serif',900,'normal'],
  british:['Snell Roundhand, Brush Script MT, Z003, cursive, Georgia, serif',700,'italic'],
  modern:['Impact, Barlow Condensed, Arial Black, sans-serif',800,'italic'],
  bass:['Arial Black, Helvetica, sans-serif',800,'normal'],
};
export const rigType = style => typeLooks[style] || typeLooks.compact;
const gearTitle = (x,y,text,size,ink,style,max=112) => {
  const [family,weight,fontStyle]=rigType(style);
  return fittedText(x,y,text,size,ink,max,{family,weight,fontStyle,extra:` class="vr-gear-title" data-rig-type="${style}"`});
};
const led = (x,y) => `<circle class="vr-led" cx="${x}" cy="${y}" r="3.1" stroke="#252525" stroke-width=".9" fill="#b62525"/>`;
const foot = (x,y,id) => `<circle cx="${x}" cy="${y+2}" r="11.5" fill="#111" opacity=".65"/><circle cx="${x}" cy="${y}" r="11" fill="url(#rig-metal-${id})" stroke="#282a2e" stroke-width="1"/><circle cx="${x}" cy="${y}" r="7" fill="#999da0" stroke="#f0f2f3" stroke-width="1.2"/>`;
const ports = (x0,x1,y,id) => `<g fill="url(#rig-metal-${id})" stroke="#343638" stroke-width=".7"><rect data-rig-port="in" x="${x0-6}" y="${y-4}" width="8" height="8" rx="2"/><rect data-rig-port="out" x="${x1-2}" y="${y-4}" width="8" height="8" rx="2"/></g>`;
/** The board's patch leads are decorative and use measured jack coordinates. The
 *  outer jacket, boot and nickel right-angle plugs stay legible in narrow gaps. */
export function patchCable(a,b) {
  if (![a?.x,a?.y,b?.x,b?.y].every(Number.isFinite) || b.x <= a.x) return '';
  const gap=b.x-a.x, reach=Math.min(10,gap*.22), r=Math.min(6,reach*.7);
  const x=a.x+reach, y=b.x-reach, sag=Math.min(18,Math.max(8,gap*.25));
  const low=Math.max(a.y,b.y)+sag, d=`M ${x} ${a.y+4} Q ${x} ${low} ${x+r} ${low} C ${(x+y)/2} ${low} ${(x+y)/2} ${low} ${y-r} ${low} Q ${y} ${low} ${y} ${b.y+4}`;
  const plug=(p,dir)=>`<g transform="translate(${p.x} ${p.y}) scale(${dir} 1)">
    <rect x="-1" y="-2.5" width="${reach}" height="5" rx="1" fill="#c3c6c7" stroke="#303437" stroke-width=".65"/>
    <path d="M2 -1.4H${reach-1}" stroke="#f5f5f0" stroke-width=".8"/>
    <rect x="${reach-3.8}" y="-3.7" width="7.6" height="11" rx="2.4" fill="#25272a" stroke="#090a0b" stroke-width=".9"/>
    <path d="M${reach-2.1} -1.8v6.8" stroke="#65696c" stroke-width="1" stroke-linecap="round"/>
    <path d="M${reach-2.9} 6h5.8m-5.8 1.9h5.8" stroke="#999b9c" stroke-width=".75"/>
  </g>`;
  return `<g class="vr-patch"><path d="${d}" fill="none" stroke="#08090a" stroke-width="6" stroke-linecap="round"/><path d="${d}" fill="none" stroke="#35393d" stroke-width="3.6" stroke-linecap="round"/><path d="${d}" fill="none" stroke="#94999f" stroke-opacity=".6" stroke-width="1" stroke-linecap="round"/>${plug(a,1)}${plug(b,-1)}</g>`;
}
const speaker = (x,y,r,bright=false) => `<g><circle cx="${x}" cy="${y}" r="${r}" fill="#121415" stroke="#888" stroke-width="1"/><circle cx="${x}" cy="${y}" r="${r*.8}" fill="#24282a" stroke="#4e5556" stroke-width=".7"/><circle cx="${x}" cy="${y}" r="${r*.42}" fill="${bright?'#b9bec1':'#34393c'}" stroke="#555" stroke-width=".8"/></g>`;
const speakerGrid = (count,x,y,w,h,bright=false) => {
  if(!count)return '';
  const cols=count===1?1:2, rows=Math.ceil(count/cols), dx=w/cols, dy=h/rows, r=Math.min(dx,dy)*.45;
  return Array.from({length:count},(_,i)=>speaker(x+dx*(i%cols+.5),y+dy*(Math.floor(i/cols)+.5),r,bright)).join('');
};
function cabinet(name,id) {
  const p=cabProfile(name), tall=p.count>=6, wide=p.count===2, x=wide?8:tall?36:20, y=wide?40:18, w=160-2*x, h=wide?102:144;
  const finish=p.finish==='tweed'?'#b89a58':p.finish==='orange'?'#df6a22':'#202326', grille=({tweed:'#a97037',diamond:'#654635',silver:'#888f94',modern:'#151719',british:'#222426',bass:'#484b4e',orange:'#cdbb93',hiwatt:'#747775',blackstar:'#26292b',neutral:'#45484a'})[p.finish]||'#45484a';
  const piping=p.finish==='british'?'#bc9b62':p.finish==='tweed'?'#d2b471':p.finish==='orange'?'#f3ddb3':p.finish==='hiwatt'?'#f3f1e5':'#8c9190';
  return `<g data-cab-finish="${p.finish}" data-cab-count="${p.count}"><rect x="${x}" y="${y}" width="${w}" height="${h}" rx="5" fill="${finish}" stroke="#080909" stroke-width="3"/>
    <rect x="${x+5}" y="${y+5}" width="${w-10}" height="${h-10}" rx="3" fill="${grille}" stroke="${piping}" stroke-width="1.6"/>
    ${speakerGrid(p.count,x+8,y+8,w-16,h-16)}
    <rect x="${x+6}" y="${y+6}" width="${w-12}" height="${h-12}" rx="2" fill="url(#rig-grille-${id})" opacity="${p.finish==='silver'?'.3':'.50'}"/>
    ${p.finish==='diamond'?Array.from({length:7},(_,i)=>`<path d="M${x+8} ${y+13+i*11}h${w-16}" stroke="#b69669" stroke-opacity=".5" stroke-dasharray="2 4"/>`).join(''):''}
    ${[x+4,x+w-4].flatMap(a=>[y+4,y+h-4].map(b=>screw(a,b,id))).join('')}
    <rect x="54" y="81" width="52" height="18" rx="2" fill="#181a1b" stroke="${piping}"/>${gearTitle(80,93,p.caption,11,'#e4dfcc',p.finish,48)}
    ${ports(x,x+w,y+h*.58,id)}</g>`;
}
export function virtualCabArt(name='',on=true) {
  const id=++serial;return `<svg class="virtual-gear${on?'':' virtual-gear-off'}" data-rig-style="cab" viewBox="0 8 160 164" aria-hidden="true" focusable="false">${defs(id,'#35393e')}${cabinet(name,id)}</svg>`;
}
function amplifier(eff,vals,id,name='',cabName='') {
  const look=eff.short==='NAM'?captureProfile(name,cabName):null, short=look?.badge||eff.short, style=ampProfile(eff,name,cabName), c=rigFinish(eff,name,cabName), ps=eff.params||[];
  const which=ps.map((p,i)=>({p,i})).filter(({p})=>!p.labels&&!['MODEL','CAB VOL','LOW CUT','HIGH CUT'].includes(p.name)).slice(0,7);
  const combo=style.endsWith('combo'), chime=style==='diamond-combo', jazz=style==='silver-cone-combo', tweed=style==='tweed-combo', matchless=style==='matchless-combo';
  const knobs=(y,ink,left=23,width=116)=>which.length?which.map(({p,i},j)=>miniKnob(left+width*(j+.5)/which.length,y,6,p,i,vals[i],id,ink,p.name,null,width/which.length-2.5)).join(''):
    Array.from({length:5},(_,j)=>`<circle cx="${left+width*(j+.5)/5}" cy="${y}" r="5.5" fill="url(#rig-knob-${id})" stroke="#151719" stroke-width=".6"/>`).join('');
  if(combo){
    const w=style==='blackface-single-combo'?122:150,x=(160-w)/2, panelY=chime?31:37, panelH=28,gY=panelY+panelH;
    const grille=chime?'#624632':tweed?'#9d693e':matchless?'#c9c1a4':jazz?'#777f83':'#9aa0a3',trim=chime||tweed?'#d2b782':'#d2d5d7';
    return `<g data-amp-look="${style}"><path d="M59 24q0-12 21-12t21 12" stroke="#1c1d1d" stroke-width="5" fill="none"/>
      <rect x="${x}" y="23" width="${w}" height="141" rx="5" fill="${tweed?'#c3a263':matchless?'#302f2a':`url(#rig-tolex-${id})`}" stroke="#090909" stroke-width="3"/>
      <rect x="${x+5}" y="${panelY}" width="${w-10}" height="${panelH}" rx="2" fill="${chime||tweed?'#b19b64':matchless?'#e5deca':'#222527'}" stroke="${trim}" stroke-width=".9"/>
      ${knobs(panelY+18,chime||tweed||matchless?'#181919':'#f1efea',x+10,w-20)}${led(x+9,panelY+19)}
      <rect x="${x+7}" y="${gY+3}" width="${w-14}" height="${155-gY}" rx="2" fill="${grille}" stroke="${trim}" stroke-width="2"/>
      ${speakerGrid(style==='blackface-single-combo'?1:tweed?4:2,x+10,gY+9,w-20,140-gY,jazz)}
      <rect x="${x+8}" y="${gY+4}" width="${w-16}" height="${153-gY}" fill="url(#rig-grille-${id})" opacity="${jazz ? .35 : .45}"/>
      ${chime?`<path d="M${x+6} ${gY+6}h${w-12}" stroke="#d5af75" stroke-width="3"/>${Array.from({length:11},(_,i)=>`<path d="M${x+7+i*12} ${gY+4}l24 78m-24 0l24-78" stroke="#bda47a" stroke-opacity=".55" stroke-width=".6"/>`).join('')}`:''}
      <rect x="53" y="123" width="54" height="18" rx="2" fill="#252729" stroke="${trim}"/>${gearTitle(80,135,short,12,chime?'#e8c982':'#f4f0e5',style,48)}
      ${ports(x,x+w,100,id)}</g>`;
  }
  const gold=['gold-head','plexi-head','friedman-head','bogner-head'].includes(style), recto=style==='diamond-head', stripe=style==='striped-head';
  const orange=style==='orange-head', hiwatt=style==='hiwatt-head', plexi=style==='plexi-head', jubilee=style==='jubilee-head', friedman=style==='friedman-head', bogner=style==='bogner-head', dark=['blackstar-head','engl-head'].includes(style), metal=['diezel-head','dumble-head'].includes(style);
  const soldano=style==='soldano-head';
  const trim=jubilee?'#e0e0db':gold?'#c6aa63':orange?'#f1ce9e':hiwatt?'#efece4':recto||metal?'#abaeb0':stripe?'#bfc4c4':soldano?'#d2d0c4':'#a4a7a6';
  const panel=jubilee?'#dededb':gold?c:orange||hiwatt?'#e8e2ce':stripe?'#e3e1d9':recto||dark?'#242627':c;
  return `<g data-amp-look="${style}"><path d="M54 39q0-14 26-14t26 14" fill="none" stroke="#161718" stroke-width="6"/><path d="M54 38h10m32 0h10" stroke="${trim}" stroke-width="3"/>
    <rect x="5" y="39" width="150" height="105" rx="6" fill="${orange?'#dc6b21':jubilee?'#b7b9b6':hiwatt?'#292b2b':`url(#rig-tolex-${id})`}" stroke="#080909" stroke-width="3"/>
    <rect x="13" y="49" width="134" height="47" rx="3" fill="${recto||metal?'#899095':orange?'#e1c9a1':`url(#rig-grille-${id})`}" stroke="${trim}" stroke-width="1.4"/>
    ${recto?Array.from({length:7},(_,i)=>Array.from({length:3},(_,j)=>`<path d="M${18+i*18} ${54+j*13}l8 6-8 5-5-5z" fill="#d0d1ce" stroke="#4b5051" stroke-width=".5"/>`).join('')).join(''):''}
    ${plexi?'<path d="M16 53H144M16 92H144" stroke="#dab777" stroke-width="2"/>':''}
    ${friedman?'<rect x="18" y="54" width="124" height="37" rx="2" fill="#131416" stroke="#a78c56" stroke-width=".8"/>':''}
    ${bogner?'<path d="M17 54H143M17 88H143" stroke="#c7a76b" stroke-width="2"/>':''}
    ${hiwatt?'<path d="M16 52H144V94H16Z" fill="none" stroke="#efede0" stroke-width="1.5"/>':''}
    ${stripe?'<path d="M18 91l47-41 15 0-47 41M51 94l47-44 12 0-48 44M97 94l46-42v12L112 94" fill="#55595b" stroke="#bbb" stroke-width=".5"/>':''}
    ${soldano?'<rect x="15" y="51" width="130" height="43" fill="#dedacf" opacity=".17"/><path d="M14 94h132" stroke="#e1ddd0" stroke-width="3"/>':''}
    <rect x="51" y="66" width="58" height="19" rx="2" fill="${orange?'#e4d8be':'#242629'}" stroke="${trim}"/>${gearTitle(80,79,short,13,orange?'#38231d':gold?'#f6f2e3':soldano?'#f3eae1':'#f4f2eb',style,52)}
    <rect x="12" y="98" width="136" height="36" rx="2" fill="${panel}" stroke="${trim}" stroke-width="1.2"/>${knobs(119,recto||dark?'#f0f0ec':'#181818')}${led(18,124)}
    ${ports(5,155,91,id)}</g>`;
}
const compactTitles={BLUESY:'Blues Drive',YELLOW:'Super OD',ORANGE:'Distortion',MEGA:'Metal Dist',SAW:'Heavy Metal',BLAST:'Fuzz',DIGI:'Digital Delay',BBD:'Analog Delay',SPACE:'Reverb',WARM:'Chorus',WARBLE:'Vibrato',TREM:'Tremolo',ENVWAH:'Auto Wah',NOISE:'Noise Suppressor',NOISEX:'Noise Suppressor',ACOUST:'Acoustic Sim',BASS:'Bass Octave',SUBOCT:'Sub Octave',SLICER:'Slicer',SWELL:'Slow Swell'};
/** Shared enclosure metadata for the full-size, interactive workbench.
 * The large panel uses the same original model families as the chain art;
 * controls are always built by the live editor, never baked into artwork. */
export function rigPanelProfile(eff, name='', cabName='') {
  const style=rigStyle(eff), amp=eff.category===7, cab=eff.short==='IR';
  const look=amp?ampProfile(eff,name,cabName):'';
  const family=amp?(look.endsWith('combo')?'combo':'head'):cab?'cab':
    eff.peq_bands || /^PEQ-/.test(eff.short)?'parametric':(graphic(eff)||style==='graphic')?(eff.short==='BASSEQ'?'bass-eq':'eq'):style;
  const raw=rigFinish(eff,name,cabName);
  const dark=(amp && (/^blackface|silver-cone|blackstar|engl|diamond-head/.test(look))) ||
    cab || family==='eq' || family==='bass-eq' || family==='parametric' || ['DIGI','SPACE','NOISEX'].includes(eff.short) || style==='rat' || style==='vibe';
  const finish=dark?'#25282a':raw;
  const luminance=color=>[1,3,5].map(i=>parseInt(color.slice(i,i+2),16)/255).map(c=>c<=.04045?c/12.92:Math.pow((c+.055)/1.055,2.4)).reduce((n,c,i)=>n+c*[.2126,.7152,.0722][i],0);
  const ink=luminance(finish)>.179?'#000000':'#ffffff', bodyInk=luminance(raw)>.179?'#000000':'#ffffff';
  const title=amp?(eff.short==='NAM'?captureProfile(name,cabName).badge:eff.short):
    cab?'CABINET IR':(compactTitles[eff.short] || eff.short);
  const lettering=rigType(amp?look:style);
  return {family,style,look,finish,ink,bodyInk,title,lettering,
    cap:eff.short==='DIGI'?'blue':eff.short==='BLAST'?'silver':'black'};
}
function hingedPedal(short,controls,vals,id,ink) {
  const blackPanel=['DIGI','SPACE','NOISEX'].includes(short), panelInk=blackPanel?'#f0f2ed':ink;
  const cols=Math.max(1,Math.min(controls.length,controls.length>4?3:4)), rows=Math.ceil(controls.length/cols);
  const x=j=>34+92*((j%cols+.5)/cols), y=j=>rows>1?37+25*Math.floor(j/cols):47;
  const r=rows>1?8:cols===2?13:cols===3?10:8.5;
  const title=compactTitles[short]||short;
  return `<g data-rig-enclosure="hinged-compact">
    <path d="M28 16q0-5 5-5h94q5 0 5 5l3 144q0 9-8 9H33q-8 0-8-9z" fill="#111315" stroke="#0a0b0c" stroke-width="2"/>
    <path d="M30 17q0-4 5-4h90q5 0 5 4l2 141q0 7-7 7H35q-7 0-7-7z" fill="url(#rig-body-${id})" stroke="#deded5" stroke-opacity=".58" stroke-width="1.25"/>
    <path d="M34 18H126V${rows>1?81:75}H34z" fill="${blackPanel?'#1d2022':'#0000001a'}" stroke="#08090a" stroke-opacity=".6" stroke-width="1"/>
    <path d="M34 18h92M34 19v55M126 19v55" stroke="#f5f2e8" stroke-opacity=".4" stroke-width=".9"/>
    ${controls.map(({p,i},j)=>miniKnob(x(j),y(j),r,p,i,vals[i],id,panelInk,p.name,short==='DIGI'?'#4c9cc7':short==='BLAST'?'#bfc4c3':null,92/cols-3)).join('')}
    ${led(80,rows>1?78:23)}
    <path d="M29 83H131" stroke="#151617" stroke-width="1.6"/>
    <path d="M31 84H129" stroke="#edece0" stroke-opacity=".5" stroke-width=".8"/>
    <path d="M33 90h9m76 0h9" stroke="${ink}" stroke-opacity=".65" stroke-width="1.1"/>
    ${gearTitle(80,101,title,title.length>13?10:13,ink,'hinged',88)}
    ${label(80,113,short,7.5,ink,78)}
    <path d="M28 121l8-5h88l8 5v39l-6 6H34l-6-6z" fill="url(#rig-body-${id})" stroke="#171919" stroke-width="1.3"/>
    <rect x="34" y="121" width="92" height="39" rx="1.6" fill="#111314" stroke="#080909" stroke-width="1.6"/>
    <rect x="36" y="123" width="88" height="35" rx="1.2" fill="#292b2b" stroke="#454747" stroke-width=".65"/>
    ${Array.from({length:7},(_,k)=>`<path d="M${40+k*12} 127v27" stroke="#171919" stroke-width="1.6" opacity=".72"/>`).join('')}
    <text x="80" y="148" font-family="Arial Black, Helvetica, sans-serif" font-size="17" font-weight="900" fill="#181a1a" text-anchor="middle" stroke="#444746" stroke-width=".35">FROST</text>
    ${screw(80,163,id)}${ports(28,132,87,id)}
  </g>`;
}
function hardware(eff, vals, id,name='',cabName='') {
  const ps = eff.params || [], c = rigFinish(eff,name,cabName), short = eff.short;
  const amp = eff.category === 7, eq = graphic(eff);
  const style = rigStyle(eff);
  const rgb = [1,3,5].map(i=>parseInt(c.slice(i,i+2),16));
  const ink = amp || (rgb[0]*.299 + rgb[1]*.587 + rgb[2]*.114 > 145) ? '#181a1b' : '#f4f1e8';
    if (amp) return amplifier(eff,vals,id,name,cabName);
  if (short === 'BASSEQ') {
    const w=90/ps.length;
    return `<g data-rig-enclosure="hinged-compact"><rect x="27" y="12" width="106" height="155" rx="5" fill="url(#rig-body-${id})" stroke="#111315" stroke-width="3"/>
      <rect x="33" y="20" width="94" height="82" rx="2" fill="#3b3d3d" stroke="#181a1a"/>
      ${ps.map((p,i)=>{const x=35+w*(i+.5), y=42+53*(1-fraction(p,vals[i]));return `${label(x,32,p.name,3.9,'#f4f2eb',w-2)}<rect x="${x-1.4}" y="41" width="2.8" height="56" rx="1.4" fill="#111" stroke="#666" stroke-width=".5"/><rect data-rig-slider="${i}" x="${x-3.2}" y="${y}" width="6.4" height="6" rx="1.1" fill="#d1d1c9" stroke="#888" stroke-width=".55"/>`;}).join('')}
      ${gearTitle(80,115,'Bass Equalizer',11,'#171919','hinged',93)}
      <rect x="32" y="121" width="96" height="40" rx="2" fill="#161819" stroke="#111" stroke-width="1.2"/>
      <rect x="35" y="124" width="90" height="34" rx="1" fill="#2c2e2e" stroke="#585c5c" stroke-width=".7"/>
      <text x="80" y="147" font-family="Arial Black, Helvetica, sans-serif" font-size="17" font-weight="900" fill="#181a1a" stroke="#444746" stroke-width=".35" text-anchor="middle">FROST</text>
      ${screw(80,164,id)}${ports(27,133,107,id)}</g>`;
  }
  if (eq || style === "graphic" && ps.length > 4 && ps.every(p=>!p.labels)) {
    // Switches (INSTR) are not sliders; each slider keeps its own parameter number.
    const sliders = ps.map((p,i)=>({p,i})).filter(({p})=>!p.labels), w = 136/Math.max(sliders.length,1);
    return `<rect x="5" y="20" width="150" height="140" rx="7" fill="url(#rig-metal-${id})" stroke="#858b90" stroke-width="1.4"/>
      <rect x="11" y="27" width="138" height="84" rx="2" fill="url(#rig-tolex-${id})" stroke="#606267" stroke-width=".8"/>
      ${sliders.map(({p,i},j)=>{ const x=12+w*(j+.5), y=42+53*(1-fraction(p,vals[i]));return `${fittedText(x,36,bandName(eff,vals,i),5.5,'#f4f2eb',w-2,{extra:` data-rig-band="${i}"`})}<rect x="${x-1.6}" y="41" width="3.2" height="56" rx="1.6" fill="#070808" stroke="#464747" stroke-width=".5"/><rect data-rig-slider="${i}" x="${x-3.2}" y="${y}" width="6.4" height="6" rx="1" fill="#62b7f4" stroke="#dcefff" stroke-width=".55"/>`;}).join('')}
      ${gearTitle(80,126,short,13,'#18191a','graphic')}${foot(80,144,id)}${ports(5,155,103,id)}`;
  }
  if(style==='wah' && short==='WAH') {
    const rocker='M43 19 Q44 13 51 13 H109 Q116 13 117 19 L124 123 Q124 132 115 134 H45 Q36 132 36 123 Z';
    const grip='M47 23 Q48 19 54 19 H106 Q112 19 113 23 L119 115 Q119 122 112 124 H48 Q41 122 41 115 Z';
    return `<g data-rig-enclosure="wah-rocker">
      <path d="M35 23Q35 17 43 17H117Q125 17 125 23L130 152Q130 165 120 168H40Q30 165 30 152z" fill="#090a0a" stroke="#151719" stroke-width="3"/>
      <path d="M38 25H122L126 152Q126 160 118 163H42Q34 160 34 152z" fill="url(#rig-tolex-${id})" stroke="#54595b" stroke-width="1"/>
      <rect x="48" y="124" width="64" height="27" rx="3" fill="#080909"/>
      <path d="M45 130h70" stroke="#94999b" stroke-width="3" stroke-linecap="round"/>
      <circle cx="44" cy="130" r="4" fill="url(#rig-metal-${id})" stroke="#161719"/>
      <circle cx="116" cy="130" r="4" fill="url(#rig-metal-${id})" stroke="#161719"/>
      <path d="${rocker}" transform="translate(0 5)" fill="#090a0b" stroke="#060707" stroke-width="3"/>
      <path d="${rocker}" fill="url(#rig-body-${id})" stroke="#727679" stroke-width="1.6"/>
      <defs><clipPath id="wah-grip-${id}"><path d="${grip}"/></clipPath></defs>
      <path d="${grip}" fill="#141617" stroke="#080909" stroke-width="1.5"/>
      <g clip-path="url(#wah-grip-${id})">${Array.from({length:18},(_,i)=>`<path d="M38 ${25+i*5.3}H122" stroke="#464a4b" stroke-width="2.6"/><path d="M38 ${27+i*5.3}H122" stroke="#080909" stroke-width="1"/>`).join('')}</g>
      <path d="M46 25L41 116M114 25L119 116" fill="none" stroke="#93999c" stroke-opacity=".45" stroke-width="1"/>
      <rect x="42" y="141" width="76" height="17" rx="3" fill="#0b0c0c" stroke="#676d71" stroke-width=".8"/>
      ${gearTitle(80,153,'Classic Wah',10,'#eceeec','wah',69)}
      ${ports(31,129,99,id)}
    </g>`;
  }
  if(style==='wah') return `<g data-rig-enclosure="pitch-expression">
    <rect x="9" y="12" width="142" height="156" rx="7" fill="url(#rig-body-${id})" stroke="#35191a" stroke-width="2.5"/>
    <path d="M15 19h130v142H15z" fill="#b82d28" stroke="#e0756e" stroke-width=".9"/>
    <rect x="18" y="35" width="59" height="105" rx="4" fill="#303233" stroke="#0c0d0d" stroke-width="1.5"/>
    ${Array.from({length:15},(_,i)=>`<path d="M22 ${39+i*6.6}h51" stroke="#111314" stroke-width="3"/>`).join('')}
    ${gearTitle(111,31,'PITCH',10,'#f3ede1','wah',57)}
    <rect x="87" y="42" width="47" height="24" fill="#1c2123" stroke="#8e9189" rx="3"/>
    ${label(110,57,'SHIFT',8,'#e1eadf',38)}
    ${gearTitle(111,91,short,10,'#f3f1e9','wah',55)}
    ${foot(110,132,id)}${led(110,108)}
    ${ports(9,151,101,id)}
    </g>`;
  let controls = ps.map((p,i)=>({p,i})).filter(({p})=>!p.labels || p.knob || p.name==='MODE');
  if (short==='TAPE') controls=controls.filter(({p})=>['TIME','REPEAT','MIX'].includes(p.name));
  if (short==='SPACE') controls=controls.filter(({p})=>['MIX','TONE','TIME','MODE'].includes(p.name));
  controls=controls.slice(0,6);
  if (style==='hinged') return hingedPedal(short,controls,vals,id,ink);
  if(style==='centaur') {
    return `<path d="M17 21q0-9 10-9h106q10 0 10 9v126l-9 14H26l-9-14z" fill="#090a0a" stroke="#1f2020" stroke-width="2"/>
      <path d="M20 22q0-7 8-7h104q8 0 8 7v122l-8 14H28l-8-14z" fill="url(#rig-body-${id})" stroke="#e6d5a0" stroke-width="1.2"/>
      <rect x="26" y="20" width="108" height="11" rx="2" fill="#e6cf93" opacity=".8"/>
      ${controls.map(({p,i},j)=>miniKnob(39+41*j,48,12,p,i,vals[i],id,'#242018',p.name,null,37)).join('')}
      <path d="M33 82h94m-94 3h94" stroke="#9d7836" stroke-width="1"/>
      ${gearTitle(80,101,'GOLDEN',8.5,'#29221a','centaur',98)}${gearTitle(80,119,'HORSE',15,'#29221a','centaur',98)}${led(80,126)}${foot(80,145,id)}${ports(17,143,96,id)}`;
  }
  if(style==='round') {
    return `<circle cx="80" cy="90" r="69" fill="#111" stroke="#303030" stroke-width="3"/>
      <circle cx="80" cy="88" r="65" fill="url(#rig-body-${id})" stroke="#e49b91" stroke-width="1.4"/>
      <path d="M36 116q44 26 88 0" stroke="#efab9b" stroke-width="1.4" fill="none"/>
      ${controls.map(({p,i},j)=>miniKnob(48+64*j/Math.max(1,controls.length-1),62,13,p,i,vals[i],id,ink,p.name,null,Math.min(31,64/Math.max(1,controls.length-1)-3))).join('')}
      ${led(80,95)}${gearTitle(80,111,short,14,ink,'round')}${foot(80,136,id)}${ports(13,147,95,id)}`;
  }
  if(style==='vibe') {
    // Shin-ei's vintage black/gray enclosure, brushed panel and red/white
    // chorus/vibrato selector; Frost's speed remains a real model parameter.
    return `<rect x="8" y="26" width="144" height="128" rx="6" fill="#121213" stroke="#080809" stroke-width="3"/>
      <path d="M13 30h134l-5 70H18z" fill="url(#rig-metal-${id})" stroke="#666" stroke-width="1.3"/>
      <rect x="17" y="106" width="126" height="39" rx="3" fill="#252627" stroke="#4d5050"/>
      ${controls.map(({p,i},j)=>miniKnob(17+(126*(j+.5)/Math.max(1,controls.length)),69,10,p,i,vals[i],id,'#141719',p.name,null,126/Math.max(1,controls.length)-4)).join('')}
      <rect x="29" y="92" width="24" height="8" rx="2" fill="#b8322d"/><rect x="55" y="92" width="24" height="8" rx="2" fill="#f6f3e9"/>
      ${label(80,119,'PHOTOCELL',7.7,'#f4f2eb',92)}${gearTitle(80,137,'VIBE',13,'#f4f2eb','vibe')}${led(132,120)}${ports(8,152,111,id)}`;
  }
  if(style==='rack') {
    const cols=Math.min(4,Math.max(1,controls.length));
    return `<rect x="5" y="32" width="150" height="116" rx="4" fill="#171819" stroke="#050505" stroke-width="3"/>
      <rect x="14" y="39" width="132" height="99" rx="2" fill="url(#rig-body-${id})" stroke="#83888a"/>
      <rect x="22" y="45" width="50" height="29" rx="2" fill="#24251d" stroke="#858471"/>
      <path d="M28 66q19-28 38 0" stroke="#e4da9e" fill="none"/><path d="M47 68l13-17" stroke="#e9be70" stroke-width="1.5"/>
      ${gearTitle(108,60,short,10,ink,'rack',64)}${led(136,69)}
      ${controls.map(({p,i},j)=>miniKnob(25+(110*(j%cols+.5)/cols),92+26*Math.floor(j/cols),8,p,i,vals[i],id,ink,p.name,null,110/cols-3)).join('')}
      ${[10,150].flatMap(x=>[38,142].map(y=>screw(x,y,id))).join('')}${ports(5,155,103,id)}`;
  }
  const wide = ['wide','tape','muff','rat','screen'].includes(style), left=wide?12:30, right=160-left;
  const cols=controls.length<=3?Math.max(controls.length,1):3, rows=Math.ceil(controls.length/cols);
  const x=i=>left+8+(right-left-16)*((i%cols+.5)/cols);
  const y=i=>style==='rat'?47+Math.floor(i/cols)*29:44+Math.floor(i/cols)*31;
  const r=cols===1?13:cols===2?11:8;
  const hinged=style==='hinged', ts=style==='ts';
  const accent=['MEGA','SAW','MOUSE'].includes(short)?'#e66f4a':ink;
  const faceInsert=style==='tape'?'<rect x="18" y="19" width="124" height="61" rx="3" fill="#e7d9b0" stroke="#3a4537"/><rect x="24" y="91" width="110" height="20" rx="3" fill="#161b18" stroke="#ac9d76"/><circle cx="48" cy="101" r="7" fill="#8e997b" stroke="#d7cda9"/><circle cx="112" cy="101" r="7" fill="#8e997b" stroke="#d7cda9"/>':
      style==='muff'?'<path d="M16 18h128v137H16z" fill="#a7aaa8" stroke="#4d4e4c"/><path d="M21 80h118v35H21z" fill="#171819"/><path d="M21 116h118" stroke="#df453a" stroke-width="3"/>':
      style==='screen'?'<rect x="27" y="92" width="106" height="22" rx="4" fill="#0a1720" stroke="#788b99"/>':
      hinged?'<path d="M33 17h94v62H33z" fill="#000" opacity=".10"/><path d="M33 82h94" stroke="#121212" stroke-opacity=".65" stroke-width="1.5"/>':
      style==='rat'?'<path d="M18 20h124v68H18z" fill="#151515" stroke="#7d807d"/><path d="M20 105h120" stroke="#e3e1d2" stroke-width="1.2"/>':'';
  const titleY=style==='tape'?127:style==='screen'?107:112;
  return `<rect x="${left}" y="12" width="${right-left}" height="156" rx="${hinged?4:7}" fill="#101112" stroke="#0a0a0b" stroke-width="2"/>
    <rect x="${left+2}" y="13" width="${right-left-4}" height="151" rx="${hinged?3:6}" fill="url(#rig-body-${id})" stroke="#c5c5c5" stroke-opacity=".55" stroke-width="1.2"/>
    ${faceInsert}
    ${[left+7,right-7].flatMap(x=>[20,158].map(y=>screw(x,y,id))).join('')}
    ${controls.map(({p,i},j)=>miniKnob(x(j),y(j),r,p,i,vals[i],id,style==='tape'?'#29271f':style==='rat'?'#f1f1eb':ink,p.name,null,(right-left-16)/cols-3)).join('')}
    ${led(80,rows>1?91:78)}
    ${gearTitle(80,titleY,short,short.length>8?9:13,['muff','screen'].includes(style)?'#f4f0e5':accent,style,right-left-14)}
    ${hinged||ts?`<path d="M${left+7} 121h${right-left-14}v35h-${right-left-14}z" fill="${ts?'url(#rig-metal-'+id+')':'#202224'}" stroke="#101010" stroke-width="1.8"/>${[128,134,140,146,152].map(y=>`<path d="M${left+12} ${y}H${right-12}" stroke="#5e605f" stroke-width="1.4" opacity=".65"/>`).join('')}`:style==='tape'?foot(80,148,id):foot(80,144,id)}
    ${ports(left,right,98,id)}`;

}
/** Decorative preview, generated only from the catalog and current raw values. */
export function virtualRigArt(eff, vals = [], on = true, cabName = '', name = '') {
  if (!eff) return '';
  if (eff.short === 'IR') return virtualCabArt(cabName,on);
  const id = ++serial;
  const style = rigStyle(eff);
  const wide = eff.short === 'WHAMMY' || eff.short !== 'BASSEQ' && ['amp','graphic','wide','tape','muff','rat','round','rack','screen','vibe','centaur'].includes(style);
  const view=eff.category===7?(ampProfile(eff,name,cabName).endsWith('combo')?'0 8 160 164':'0 20 160 140'):wide?'0 8 160 164':eff.short==='IR'?'18 12 124 156':'22 8 116 164';
  return `<svg class="virtual-gear${on?'':' virtual-gear-off'}" data-rig-style="${style}"${eff.short==='NAM'?` data-amp-source="${captureProfile(name,cabName).source}"`:''} viewBox="${view}" aria-hidden="true" focusable="false">${defs(id,rigFinish(eff,name,cabName))}${hardware(eff,vals,id,name,cabName)}</svg>`;
}
// The library shares the exact style renderer used by the Editor. A schematic
// library preview has no values; the actual NAM controls are shown in Editor.
export const virtualNamArt = (name='',cabName='',on=true) => virtualRigArt({short:'NAM',category:7,params:[]},[],on,cabName,name);
export function paintRigValue(svg, eff, i, v) {
  const p = eff?.params?.[i]; if (!svg || !p) return;
  const k = svg.querySelector(`[data-rig-pointer="${i}"]`);
  if(k) { const old=k.getAttribute('transform').match(/^rotate\([^ ]+ ([^ ]+) ([^)]+)\)$/);if(old)k.setAttribute('transform',`rotate(${angle(p,v)} ${old[1]} ${old[2]})`); }
  const s = svg.querySelector(`[data-rig-slider="${i}"]`);
  if(s) s.setAttribute('y',42+53*(1-fraction(p,v)));
}
/** Name the drawn EQ bands again after INSTR changed. */
export function paintRigBands(svg, eff, vals) {
  svg?.querySelectorAll('[data-rig-band]').forEach(t => {
    const name = bandName(eff, vals, Number(t.dataset.rigBand));
    if (t.textContent === name) return;
    const fit = fitRigLabel(name, 5.5, Number(t.dataset.fitWidth));
    t.textContent = name; t.setAttribute('font-size', fit.size); t.setAttribute('textLength', fit.width.toFixed(2));
  });
}
export const paintRigOn = (svg,on)=>svg?.classList.toggle('virtual-gear-off',!on);
export const rigGraphic = eff => !!eff && graphic(eff);
