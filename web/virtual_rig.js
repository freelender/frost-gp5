// Optional Virtual Rig artwork. This is a presentation layer only: the Frost
// workbench owns every live control, value, state and editing operation.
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
  SWELL: ['hinged','#26272a'], SLICER: ['hinged','#73a5be'], SUBOCT: ['hinged','#986b40'], FOXY: ['wide','#bf9c5b'], RICOCHET: ['wide','#b73129'], DOUBLER: ['compact','#e0dfd8'],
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
export const ampProfile = e => ampLooks[e?.short]?.[0] || 'head';
const ampPaint = Object.fromEntries(Object.entries(ampLooks).map(([k,v])=>[k,v[1]]));
/** A filename/label is not proof of hardware. Infer speaker layout only from
 * explicit sizes or an unambiguous model name; do not claim a speaker, mic,
 * enclosure, or actual IR contents for unknown/default/missing cabinets. */
export function cabProfile(name = '') {
  const n=String(name).toUpperCase(), m=n.match(/(?:^|[^0-9])([12468])\s*[X×]\s*(8|10|12|15)(?=$|[^0-9])/);
  const model= /\b1960[ABV]*\b/.test(n)?[4,12]:/\bSVT[- ]?810\b/.test(n)?[8,10]:null;
  const count=m?Number(m[1]):model?.[0]||0, size=m?Number(m[2]):model?.[1]||0;
  const finish=/TWEED|\b59 BASSMAN/.test(n)?'tweed':/VOX|\bAC30\b/.test(n)?'diamond':/FENDER|BLACKFACE|DELUXE REVERB|TWIN REVERB|SILVERFACE/.test(n)?'silver':/MESA|RECTO|RECTIFIER|MODERN/.test(n)?'modern':/MARSHALL|1960/.test(n)?'british':/AMPEG|SVT|BASS/.test(n)?'bass':'neutral';
  return {count,size,finish,caption:count?count+'×'+size:'CAB IR'};
}
export const rigFinish = eff => !eff ? '#3c4045' : eff.short === 'IR' ? '#35393e' :
  eff.category === 7 ? (ampPaint[eff.short] || (eff.short === 'NAM' ? '#a9b0b9' : '#c4a66b')) :
  profiles[eff.short]?.[1] || familyPaint[eff.category] || '#4b5055';
export function rigLightFinish(eff) {
  const c=rigFinish(eff), channels=[1,3,5].map(i=>parseInt(c.slice(i,i+2),16));
  return channels[0]*.299+channels[1]*.587+channels[2]*.114 >= 155;
}
const escape = s => String(s ?? '').replace(/[&<>"']/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'})[c]);
const fraction = (p, value) => Math.max(0, Math.min(1, ((Number.isFinite(value) ? value : p.initial) - p.min) / ((p.max - p.min) || 1)));
const angle = (p, v) => -135 + 270 * fraction(p, v);
const graphic = e => /^EQ-\d+$/.test(e.short) || /GRAPHIC EQ/i.test(e.name || '');
let serial = 0;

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
function miniKnob(x,y,r,p,i,value,id,ink,caption=p.name,cap=null) {
  return `<text x="${x}" y="${y-r-4}" font-family="system-ui,sans-serif" font-size="${caption.length>6?4.5:5.5}" font-weight="700" text-anchor="middle" fill="${ink}">${escape(caption)}</text>
    <circle cx="${x}" cy="${y+1.5}" r="${r+1}" fill="#141414" opacity=".65"/>
    <circle cx="${x}" cy="${y}" r="${r}" fill="${cap || `url(#rig-knob-${id})`}" stroke="#0b0c0d" stroke-width=".7"/>
    <circle cx="${x}" cy="${y}" r="${r-1.1}" fill="none" stroke="#b4b9bb" stroke-opacity=".34" stroke-width="1" stroke-dasharray=".8 1.6"/>
    <g data-rig-pointer="${i}" transform="rotate(${angle(p,value)} ${x} ${y})"><path d="M${x} ${y-2}V${y-r+1.8}" stroke="${cap === '#bfc4c3' ? '#151515' : '#eee9dc'}" stroke-width="1.5" stroke-linecap="round"/></g>`;
}
const label = (x,y,text,size=9,ink='#f4f2eb') => `<text x="${x}" y="${y}" font-family="system-ui,sans-serif" font-size="${size}" font-weight="800" text-anchor="middle" fill="${ink}">${escape(text)}</text>`;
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
  const squeeze=String(text).length*size*.58>max?` textLength="${max}" lengthAdjust="spacingAndGlyphs"`:'';
  return `<text class="vr-gear-title" data-rig-type="${style}" x="${x}" y="${y}" font-family="${family}" font-style="${fontStyle}" font-size="${size}" font-weight="${weight}" text-anchor="middle" fill="${ink}"${squeeze}>${escape(text)}</text>`;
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
  const finish=p.finish==='tweed'?'#b89a58':'#202326', grille=({tweed:'#a97037',diamond:'#654635',silver:'#888f94',modern:'#151719',british:'#222426',bass:'#484b4e',neutral:'#45484a'})[p.finish];
  const piping=p.finish==='british'?'#bc9b62':p.finish==='tweed'?'#d2b471':'#8c9190';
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
function amplifier(eff,vals,id) {
  const short=eff.short, style=ampProfile(eff), c=rigFinish(eff), ps=eff.params||[];
  const which=ps.map((p,i)=>({p,i})).filter(({p})=>!p.labels&&p.name!=='MODEL').slice(0,7);
  const combo=style.endsWith('combo'), chime=style==='diamond-combo', jazz=style==='silver-cone-combo';
  const knobs=(y,ink)=>which.map(({p,i},j)=>miniKnob(23+116*(j+.5)/Math.max(1,which.length),y,6,p,i,vals[i],id,ink,p.name.length>4?p.name.slice(0,3):p.name)).join('');
  if(combo){
    const w=style==='blackface-single-combo'?122:150,x=(160-w)/2, panelY=chime?31:37, panelH=28,gY=panelY+panelH;
    const grille=chime?'#624632':jazz?'#777f83':'#9aa0a3',trim=chime?'#d2b782':'#d2d5d7';
    return `<g data-amp-look="${style}"><path d="M59 24q0-12 21-12t21 12" stroke="#1c1d1d" stroke-width="5" fill="none"/>
      <rect x="${x}" y="23" width="${w}" height="141" rx="5" fill="url(#rig-tolex-${id})" stroke="#090909" stroke-width="3"/>
      <rect x="${x+5}" y="${panelY}" width="${w-10}" height="${panelH}" rx="2" fill="${chime?'#b19b64':'#222527'}" stroke="${trim}" stroke-width=".9"/>
      ${knobs(panelY+18,chime?'#181919':'#f1efea')}${led(x+9,panelY+19)}
      <rect x="${x+7}" y="${gY+3}" width="${w-14}" height="${155-gY}" rx="2" fill="${grille}" stroke="${trim}" stroke-width="2"/>
      ${speakerGrid(style==='blackface-single-combo'?1:2,x+10,gY+9,w-20,140-gY,jazz)}
      <rect x="${x+8}" y="${gY+4}" width="${w-16}" height="${153-gY}" fill="url(#rig-grille-${id})" opacity="${jazz ? .35 : .45}"/>
      ${chime?`<path d="M${x+6} ${gY+6}h${w-12}" stroke="#d5af75" stroke-width="3"/>${Array.from({length:11},(_,i)=>`<path d="M${x+7+i*12} ${gY+4}l24 78m-24 0l24-78" stroke="#bda47a" stroke-opacity=".55" stroke-width=".6"/>`).join('')}`:''}
      <rect x="53" y="123" width="54" height="18" rx="2" fill="#252729" stroke="${trim}"/>${gearTitle(80,135,short,12,chime?'#e8c982':'#f4f0e5',style,48)}
      ${ports(x,x+w,100,id)}</g>`;
  }
  const gold=style==='gold-head', recto=style==='diamond-head', stripe=style==='striped-head';
  const soldano=style==='soldano-head';
  const trim=gold?'#c6aa63':recto?'#abaeb0':stripe?'#bfc4c4':soldano?'#d2d0c4':'#a4a7a6';
  const panel=gold?c:stripe?'#e3e1d9':recto?'#242627':c;
  return `<g data-amp-look="${style}"><path d="M54 39q0-14 26-14t26 14" fill="none" stroke="#161718" stroke-width="6"/><path d="M54 38h10m32 0h10" stroke="${trim}" stroke-width="3"/>
    <rect x="5" y="39" width="150" height="105" rx="6" fill="url(#rig-tolex-${id})" stroke="#080909" stroke-width="3"/>
    <rect x="13" y="49" width="134" height="47" rx="3" fill="${recto?'#899095':`url(#rig-grille-${id})`}" stroke="${trim}" stroke-width="1.4"/>
    ${recto?Array.from({length:7},(_,i)=>Array.from({length:3},(_,j)=>`<path d="M${18+i*18} ${54+j*13}l8 6-8 5-5-5z" fill="#d0d1ce" stroke="#4b5051" stroke-width=".5"/>`).join('')).join(''):''}
    ${stripe?'<path d="M18 91l47-41 15 0-47 41M51 94l47-44 12 0-48 44M97 94l46-42v12L112 94" fill="#55595b" stroke="#bbb" stroke-width=".5"/>':''}
    ${soldano?'<rect x="15" y="51" width="130" height="43" fill="#dedacf" opacity=".17"/><path d="M14 94h132" stroke="#e1ddd0" stroke-width="3"/>':''}
    <rect x="51" y="66" width="58" height="19" rx="2" fill="${recto?'#18191a':'#242629'}" stroke="${trim}"/>${gearTitle(80,79,short,13,gold?'#f6f2e3':soldano?'#f3eae1':'#f4f2eb',style,52)}
    <rect x="12" y="98" width="136" height="36" rx="2" fill="${panel}" stroke="${trim}" stroke-width="1.2"/>${knobs(119,recto?'#f0f0ec':'#181818')}${led(18,124)}
    ${ports(5,155,91,id)}</g>`;
}
const compactTitles={BLUESY:'Blues Drive',YELLOW:'Super OD',ORANGE:'Distortion',MEGA:'Metal Dist',SAW:'Heavy Metal',BLAST:'Fuzz',DIGI:'Digital Delay',BBD:'Analog Delay',SPACE:'Reverb',WARM:'Chorus',WARBLE:'Vibrato',TREM:'Tremolo',ENVWAH:'Auto Wah',NOISE:'Noise Suppressor',NOISEX:'Noise Suppressor',ACOUST:'Acoustic Sim',BASS:'Bass Octave',SUBOCT:'Sub Octave',SLICER:'Slicer',SWELL:'Slow Swell'};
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
    ${controls.map(({p,i},j)=>miniKnob(x(j),y(j),r,p,i,vals[i],id,panelInk,p.name,short==='DIGI'?'#4c9cc7':short==='BLAST'?'#bfc4c3':null)).join('')}
    ${led(80,rows>1?78:23)}
    <path d="M29 83H131" stroke="#151617" stroke-width="1.6"/>
    <path d="M31 84H129" stroke="#edece0" stroke-opacity=".5" stroke-width=".8"/>
    <path d="M33 90h9m76 0h9" stroke="${ink}" stroke-opacity=".65" stroke-width="1.1"/>
    ${gearTitle(80,104,title,title.length>13?10:14,ink,'hinged',91)}
    ${label(80,115,short,7.8,ink)}
    <path d="M28 121l8-5h88l8 5v39l-6 6H34l-6-6z" fill="url(#rig-body-${id})" stroke="#171919" stroke-width="1.3"/>
    <rect x="34" y="121" width="92" height="39" rx="1.6" fill="#111314" stroke="#080909" stroke-width="1.6"/>
    <rect x="36" y="123" width="88" height="35" rx="1.2" fill="#292b2b" stroke="#454747" stroke-width=".65"/>
    ${Array.from({length:7},(_,k)=>`<path d="M${40+k*12} 127v27" stroke="#171919" stroke-width="1.6" opacity=".72"/>`).join('')}
    <text x="80" y="148" font-family="Arial Black, Helvetica, sans-serif" font-size="17" font-weight="900" fill="#181a1a" text-anchor="middle" stroke="#444746" stroke-width=".35">FROST</text>
    ${screw(80,163,id)}${ports(28,132,87,id)}
  </g>`;
}
function hardware(eff, vals, id) {
  const ps = eff.params || [], c = rigFinish(eff), short = eff.short;
  const amp = eff.category === 7, eq = graphic(eff);
  const style = rigStyle(eff);
  const rgb = [1,3,5].map(i=>parseInt(c.slice(i,i+2),16));
  const ink = amp || (rgb[0]*.299 + rgb[1]*.587 + rgb[2]*.114 > 145) ? '#181a1b' : '#f4f1e8';
    if (amp) return amplifier(eff,vals,id);
  if (short === 'BASSEQ') {
    const w=90/ps.length;
    return `<g data-rig-enclosure="hinged-compact"><rect x="27" y="12" width="106" height="155" rx="5" fill="url(#rig-body-${id})" stroke="#111315" stroke-width="3"/>
      <rect x="33" y="20" width="94" height="82" rx="2" fill="#3b3d3d" stroke="#181a1a"/>
      ${ps.map((p,i)=>{const x=35+w*(i+.5), y=42+53*(1-fraction(p,vals[i]));return `${label(x,32,p.name,3.9)}<rect x="${x-1.4}" y="41" width="2.8" height="56" rx="1.4" fill="#111" stroke="#666" stroke-width=".5"/><rect data-rig-slider="${i}" x="${x-3.2}" y="${y}" width="6.4" height="6" rx="1.1" fill="#d1d1c9" stroke="#888" stroke-width=".55"/>`;}).join('')}
      ${gearTitle(80,115,'Bass Equalizer',11,'#171919','hinged',93)}
      <rect x="32" y="121" width="96" height="40" rx="2" fill="#161819" stroke="#111" stroke-width="1.2"/>
      <rect x="35" y="124" width="90" height="34" rx="1" fill="#2c2e2e" stroke="#585c5c" stroke-width=".7"/>
      <text x="80" y="147" font-family="Arial Black, Helvetica, sans-serif" font-size="17" font-weight="900" fill="#181a1a" stroke="#444746" stroke-width=".35" text-anchor="middle">FROST</text>
      ${screw(80,164,id)}${ports(27,133,107,id)}</g>`;
  }
  if (eq || style === "graphic" && ps.length > 4 && ps.every(p=>!p.labels)) {
    const w = 136/Math.max(ps.length,1);
    return `<rect x="5" y="20" width="150" height="140" rx="7" fill="url(#rig-metal-${id})" stroke="#858b90" stroke-width="1.4"/>
      <rect x="11" y="27" width="138" height="84" rx="2" fill="url(#rig-tolex-${id})" stroke="#606267" stroke-width=".8"/>
      ${ps.map((p,i)=>{ const x=12+w*(i+.5), y=42+53*(1-fraction(p,vals[i]));return `${label(x,36,p.name,5.5)}<rect x="${x-1.6}" y="41" width="3.2" height="56" rx="1.6" fill="#070808" stroke="#464747" stroke-width=".5"/><rect data-rig-slider="${i}" x="${x-3.2}" y="${y}" width="6.4" height="6" rx="1" fill="#62b7f4" stroke="#dcefff" stroke-width=".55"/>`;}).join('')}
      ${gearTitle(80,126,short,13,'#18191a','graphic')}${foot(80,144,id)}${ports(5,155,103,id)}`;
  }
  if(style==='wah') return `<rect x="31" y="12" width="98" height="156" rx="8" fill="url(#rig-body-${id})" stroke="#727579" stroke-width="2"/>
    <rect x="40" y="20" width="80" height="134" rx="4" fill="url(#rig-tolex-${id})" stroke="#4e5153" stroke-width="2"/>
    ${Array.from({length:15},(_,i)=>`<path d="M46 ${28+i*7}H114" stroke="#5c5d5e" stroke-width="2"/>`).join('')}
    ${gearTitle(80,146,short,12,'#f4f2eb','wah',72)}${ports(31,129,98,id)}${led(80,161)}`;
  let controls = ps.map((p,i)=>({p,i})).filter(({p})=>!p.labels || p.knob || p.name==='MODE');
  if (short==='TAPE') controls=controls.filter(({p})=>['TIME','REPEAT','MIX'].includes(p.name));
  if (short==='SPACE') controls=controls.filter(({p})=>['MIX','TONE','TIME','MODE'].includes(p.name));
  controls=controls.slice(0,6);
  if (style==='hinged') return hingedPedal(short,controls,vals,id,ink);
  if(style==='centaur') {
    return `<path d="M17 21q0-9 10-9h106q10 0 10 9v126l-9 14H26l-9-14z" fill="#090a0a" stroke="#1f2020" stroke-width="2"/>
      <path d="M20 22q0-7 8-7h104q8 0 8 7v122l-8 14H28l-8-14z" fill="url(#rig-body-${id})" stroke="#e6d5a0" stroke-width="1.2"/>
      <rect x="26" y="20" width="108" height="11" rx="2" fill="#e6cf93" opacity=".8"/>
      ${controls.map(({p,i},j)=>miniKnob(39+41*j,48,12,p,i,vals[i],id,'#242018')).join('')}
      <path d="M33 82h94m-94 3h94" stroke="#9d7836" stroke-width="1"/>
      ${gearTitle(80,105,'GOLDEN',9,'#29221a','centaur')}${gearTitle(80,119,'HORSE',16,'#29221a','centaur')}${led(80,126)}${foot(80,145,id)}${ports(17,143,96,id)}`;
  }
  if(style==='round') {
    return `<circle cx="80" cy="90" r="69" fill="#111" stroke="#303030" stroke-width="3"/>
      <circle cx="80" cy="88" r="65" fill="url(#rig-body-${id})" stroke="#e49b91" stroke-width="1.4"/>
      <path d="M36 116q44 26 88 0" stroke="#efab9b" stroke-width="1.4" fill="none"/>
      ${controls.map(({p,i},j)=>miniKnob(48+64*j/Math.max(1,controls.length-1),62,13,p,i,vals[i],id,ink)).join('')}
      ${led(80,95)}${gearTitle(80,111,short,14,ink,'round')}${foot(80,136,id)}${ports(13,147,95,id)}`;
  }
  if(style==='vibe') {
    // Shin-ei's vintage black/gray enclosure, brushed panel and red/white
    // chorus/vibrato selector; Frost's speed remains a real model parameter.
    return `<rect x="8" y="26" width="144" height="128" rx="6" fill="#121213" stroke="#080809" stroke-width="3"/>
      <path d="M13 30h134l-5 70H18z" fill="url(#rig-metal-${id})" stroke="#666" stroke-width="1.3"/>
      <rect x="17" y="106" width="126" height="39" rx="3" fill="#252627" stroke="#4d5050"/>
      ${controls.map(({p,i},j)=>miniKnob(17+(126*(j+.5)/Math.max(1,controls.length)),69,10,p,i,vals[i],id,'#141719')).join('')}
      <rect x="29" y="92" width="24" height="8" rx="2" fill="#b8322d"/><rect x="55" y="92" width="24" height="8" rx="2" fill="#f6f3e9"/>
      ${label(80,122,'PHOTOCELL',8)}${gearTitle(80,137,'VIBE',14,'#f4f2eb','vibe')}${led(132,120)}${ports(8,152,111,id)}`;
  }
  if(style==='rack') {
    const cols=Math.min(4,Math.max(1,controls.length));
    return `<rect x="5" y="32" width="150" height="116" rx="4" fill="#171819" stroke="#050505" stroke-width="3"/>
      <rect x="14" y="39" width="132" height="99" rx="2" fill="url(#rig-body-${id})" stroke="#83888a"/>
      <rect x="22" y="45" width="50" height="29" rx="2" fill="#24251d" stroke="#858471"/>
      <path d="M28 66q19-28 38 0" stroke="#e4da9e" fill="none"/><path d="M47 68l13-17" stroke="#e9be70" stroke-width="1.5"/>
      ${gearTitle(108,60,short,10,ink,'rack',64)}${led(136,69)}
      ${controls.map(({p,i},j)=>miniKnob(25+(110*(j%cols+.5)/cols),92+26*Math.floor(j/cols),8,p,i,vals[i],id,ink)).join('')}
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
    ${controls.map(({p,i},j)=>miniKnob(x(j),y(j),r,p,i,vals[i],id,style==='tape'?'#29271f':style==='rat'?'#f1f1eb':ink)).join('')}
    ${led(80,rows>1?91:78)}
    ${gearTitle(80,titleY,short,short.length>8?9:13,['muff','screen'].includes(style)?'#f4f0e5':accent,style,right-left-14)}
    ${hinged||ts?`<path d="M${left+7} 121h${right-left-14}v35h-${right-left-14}z" fill="${ts?'url(#rig-metal-'+id+')':'#202224'}" stroke="#101010" stroke-width="1.8"/>${[128,134,140,146,152].map(y=>`<path d="M${left+12} ${y}H${right-12}" stroke="#5e605f" stroke-width="1.4" opacity=".65"/>`).join('')}`:style==='tape'?foot(80,148,id):foot(80,144,id)}
    ${ports(left,right,98,id)}`;

}
/** Decorative preview, generated only from the catalog and current raw values. */
export function virtualRigArt(eff, vals = [], on = true, cabName = '') {
  if (!eff) return '';
  if (eff.short === 'IR') return virtualCabArt(cabName,on);
  const id = ++serial;
  const style = rigStyle(eff);
  const wide = eff.short !== 'BASSEQ' && ['amp','graphic','wide','tape','muff','rat','round','rack','screen','vibe','centaur'].includes(style);
  const view=eff.category===7?(ampProfile(eff).endsWith('combo')?'0 8 160 164':'0 20 160 140'):wide?'0 8 160 164':eff.short==='IR'?'18 12 124 156':'22 8 116 164';
  return `<svg class="virtual-gear${on?'':' virtual-gear-off'}" data-rig-style="${style}" viewBox="${view}" aria-hidden="true" focusable="false">${defs(id,rigFinish(eff))}${hardware(eff,vals,id)}</svg>`;
}
export function paintRigValue(svg, eff, i, v) {
  const p = eff?.params?.[i]; if (!svg || !p) return;
  const k = svg.querySelector(`[data-rig-pointer="${i}"]`);
  if(k) { const old=k.getAttribute('transform').match(/^rotate\([^ ]+ ([^ ]+) ([^)]+)\)$/);if(old)k.setAttribute('transform',`rotate(${angle(p,v)} ${old[1]} ${old[2]})`); }
  const s = svg.querySelector(`[data-rig-slider="${i}"]`);
  if(s) s.setAttribute('y',42+53*(1-fraction(p,v)));
}
export const paintRigOn = (svg,on)=>svg?.classList.toggle('virtual-gear-off',!on);
export const rigGraphic = eff => !!eff && graphic(eff);
