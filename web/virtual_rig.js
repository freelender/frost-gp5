// Optional Virtual Rig artwork. This is a presentation layer only: the Frost
// workbench owns every live control, value, state and editing operation.
export const virtualRig = () => typeof document !== 'undefined' && document.documentElement?.dataset?.appearance === 'virtual-rig';
const familyPaint = ['#b76828','#a93637','#466c45','#e4e4df','#326b6a','#953d35','#4a5057','#363a40','#5f8041'];
const paint = {
  SQUASH: '#b92d30', HORSE: '#c8a552', TREM: '#397a49', SPACE: '#e4e4df', TAPE: '#52704a',
  EQ: '#27292d', 'EQ-7': '#e0e0df', 'EQ-9': '#24272b', VIBE: '#39322d', JET: '#717982',
  SCREAM: '#467d42', PHASE:'#d57b27', WARM:'#79aeca', LADY:'#c4c3b7', YELLOW:'#d5a138', DIGI:'#e0e4dd', BBD:'#517f65', WAH:'#303235',
};
const ampPaint = {
  'UK-800': '#c4a66b', 'US-DLX': '#bfc5ca', 'US-DBL':'#bfc5ca', CHIME: '#a98a59', BROWN: '#c1c4c5',
  CALI: '#aeb2b5', 'SL-100':'#c4a66b', JAZZ:'#b3b8bd', BASSAMP:'#a4afb1',
};
export const rigFinish = eff => !eff ? '#3c4045' : eff.short === 'IR' ? '#35393e' :
  eff.category === 7 ? (ampPaint[eff.short] || (eff.short === 'NAM' ? '#a9b0b9' : '#c4a66b')) :
  paint[eff.short] || familyPaint[eff.category] || '#4b5055';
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
function miniKnob(x,y,r,p,i,value,id,ink,caption=p.name) {
  return `<text x="${x}" y="${y-r-4}" font-family="system-ui,sans-serif" font-size="${caption.length>6?4.5:5.5}" font-weight="700" text-anchor="middle" fill="${ink}">${escape(caption)}</text>
    <circle cx="${x}" cy="${y+1.5}" r="${r+1}" fill="#141414" opacity=".65"/>
    <circle cx="${x}" cy="${y}" r="${r}" fill="url(#rig-knob-${id})" stroke="#0b0c0d" stroke-width=".7"/>
    <circle cx="${x}" cy="${y}" r="${r-1.1}" fill="none" stroke="#b4b9bb" stroke-opacity=".34" stroke-width="1" stroke-dasharray=".8 1.6"/>
    <g data-rig-pointer="${i}" transform="rotate(${angle(p,value)} ${x} ${y})"><path d="M${x} ${y-2}V${y-r+1.8}" stroke="#eee9dc" stroke-width="1.5" stroke-linecap="round"/></g>`;
}
const label = (x,y,text,size=9,ink='#f4f2eb') => `<text x="${x}" y="${y}" font-family="system-ui,sans-serif" font-size="${size}" font-weight="800" text-anchor="middle" fill="${ink}">${escape(text)}</text>`;
const led = (x,y) => `<circle class="vr-led" cx="${x}" cy="${y}" r="3.1" stroke="#252525" stroke-width=".9" fill="#b62525"/>`;
const foot = (x,y,id) => `<circle cx="${x}" cy="${y+2}" r="11.5" fill="#111" opacity=".65"/><circle cx="${x}" cy="${y}" r="11" fill="url(#rig-metal-${id})" stroke="#282a2e" stroke-width="1"/><circle cx="${x}" cy="${y}" r="7" fill="#999da0" stroke="#f0f2f3" stroke-width="1.2"/>`;
const ports = (x0,x1,y,id) => `<g fill="url(#rig-metal-${id})" stroke="#343638" stroke-width=".7"><rect x="${x0-6}" y="${y-4}" width="8" height="8" rx="2"/><rect x="${x1-2}" y="${y-4}" width="8" height="8" rx="2"/></g>`;
function hardware(eff, vals, id) {
  const ps = eff.params || [], c = rigFinish(eff), short = eff.short;
  const amp = eff.category === 7, cab = short === 'IR', eq = graphic(eff);
  const ink = ['HORSE','SPACE','EQ-7','WARM','PHASE','LADY','DIGI','YELLOW'].includes(short) || amp ? '#191d20' : '#f4f1e8';
  if (cab) {
    return `<rect x="24" y="19" width="112" height="143" rx="5" fill="url(#rig-tolex-${id})" stroke="#060707" stroke-width="3"/>
      <rect x="33" y="28" width="94" height="124" rx="3" fill="#171717" stroke="#95886e" stroke-width="1.5"/>
      ${[57,103].flatMap(x=>[60,120].map(y=>`<circle cx="${x}" cy="${y}" r="21" fill="#111" stroke="#686968" stroke-width="1.3"/><circle cx="${x}" cy="${y}" r="12" fill="#252525"/>`)).join('')}
      <rect x="33" y="28" width="94" height="124" rx="3" fill="url(#rig-grille-${id})" opacity=".64"/>
      ${[30,130].flatMap(x=>[25,156].map(y=>screw(x,y,id))).join('')}
      <rect x="58" y="81" width="44" height="18" rx="2" fill="#1f2022" stroke="#777"/>${label(80,93,'CAB IR',9)}
      ${ports(24,136,103,id)}`;
  }
  if (amp) {
    // All amp-head controls, and at most the first seven displayable capture
    // controls. Any extra CAB/QUALITY/model selectors stay in the inspector.
    const which = ps.map((p,i)=>({p,i})).filter(({p})=>!p.labels && p.name!=='MODEL').slice(0,7);
    const x = j=>24+112*(j+.5)/Math.max(1,which.length);
    const britishChime=short==='CHIME', us=short.startsWith('US-'), modern=short==='BROWN';
    const grille=britishChime?'#604632':us?'#72777d':modern?'#303034':`url(#rig-grille-${id})`;
    const accent=britishChime?'#c8a16f':us?'#b9bfc5':modern?'#b93838':'#a68d5b';
    return `<path d="M57 39q0-15 23-15t23 15" fill="none" stroke="#151516" stroke-width="6"/><path d="M56 38h8m32 0h8" stroke="#c5a973" stroke-width="4"/>
      <rect x="5" y="39" width="150" height="105" rx="6" fill="url(#rig-tolex-${id})" stroke="#080909" stroke-width="3"/>
      <rect x="13" y="49" width="134" height="48" rx="3" fill="${grille}" stroke="${accent}" stroke-width="1.4"/>
      ${britishChime?Array.from({length:11},(_,i)=>`<path d="M${15+i*12} 49l24 48M${15+i*12} 97l24 -48" stroke="#c6a478" stroke-opacity=".36" stroke-width=".8"/>`).join(''):''}
      ${modern?'<path d="M17 54h126M17 92h126" stroke="#b93838" stroke-width="2"/>':''}
      ${label(80,78,short,13)}
      <rect x="12" y="98" width="136" height="36" rx="2" fill="url(#rig-body-${id})" stroke="#493f2c" stroke-width="1.2"/>
      ${led(18,124)}${which.map(({p,i},j)=>miniKnob(x(j)+5,119,6,p,i,vals[i],id,ink,p.name.length>4?p.name.slice(0,3):p.name)).join('')}
      ${ports(5,155,91,id)}`;
  }
  if (eq) {
    const w = 136/Math.max(ps.length,1);
    return `<rect x="5" y="20" width="150" height="140" rx="7" fill="#161719" stroke="#87898b" stroke-width="1.4"/>
      <rect x="11" y="27" width="138" height="84" rx="2" fill="url(#rig-tolex-${id})" stroke="#606267" stroke-width=".8"/>
      ${ps.map((p,i)=>{ const x=12+w*(i+.5), y=42+53*(1-fraction(p,vals[i]));return `${label(x,36,p.name,5.5)}<rect x="${x-1.6}" y="41" width="3.2" height="56" rx="1.6" fill="#070808" stroke="#464747" stroke-width=".5"/><rect data-rig-slider="${i}" x="${x-3.2}" y="${y}" width="6.4" height="6" rx="1" fill="#d04440" stroke="#eee" stroke-width=".55"/>`;}).join('')}
      ${label(80,126,short,13)}${foot(80,144,id)}${ports(5,155,103,id)}`;
  }
  if(short==='WAH') return `<rect x="31" y="12" width="98" height="156" rx="8" fill="#131415" stroke="#727579" stroke-width="2"/>
    <rect x="40" y="20" width="80" height="134" rx="4" fill="url(#rig-tolex-${id})" stroke="#4e5153" stroke-width="2"/>
    ${Array.from({length:15},(_,i)=>`<path d="M46 ${28+i*7}H114" stroke="#5c5d5e" stroke-width="2"/>`).join('')}
    ${label(80,146,'WAH',12)}${ports(31,129,98,id)}${led(80,161)}`;
  const wide = ['HORSE','TAPE','JET','VIBE'].includes(short), left=wide?20:30, right=160-left;
  let controls = ps.map((p,i)=>({p,i})).filter(({p})=>!p.labels || p.knob || p.name==='MODE');
  // A miniature is not a parameter editor. The main face shows the rest.
  if (short==='TAPE') controls=controls.filter(({p})=>['TIME','REPEAT','MIX'].includes(p.name));
  if (short==='SPACE') controls=controls.filter(({p})=>['MIX','TONE','TIME','MODE'].includes(p.name));
  controls=controls.slice(0,6);
  const cols=controls.length<=3?Math.max(controls.length,1):3, rows=Math.ceil(controls.length/cols);
  const x=(i)=>left+9+(right-left-18)*((i%cols+.5)/cols);
  const y=(i)=>44+Math.floor(i/cols)*31;
  const treadle=short==='SPACE';
  const r=cols===1?12:cols===2?10:8;
  return `<rect x="${left}" y="12" width="${right-left}" height="156" rx="7" fill="#101112" stroke="#0a0a0b" stroke-width="2"/>
    <rect x="${left+2}" y="13" width="${right-left-4}" height="151" rx="6" fill="url(#rig-body-${id})" stroke="#c5c5c5" stroke-opacity=".55" stroke-width="1.2"/>
    ${short==='TAPE'?'<rect x="25" y="18" width="110" height="53" rx="3" fill="#e7d9b0" stroke="#3a4537"/>':''}
    ${[left+7,right-7].flatMap(x=>[20,158].map(y=>screw(x,y,id))).join('')}
    ${controls.map(({p,i},j)=>miniKnob(x(j),y(j),r,p,i,vals[i],id,short==='TAPE'?'#29271f':ink)).join('')}
    ${led(80,rows>1?91:78)}
    ${label(80,113,short,short.length>8?9:13,ink)}
    ${treadle?`<rect x="${left+7}" y="121" width="${right-left-14}" height="37" rx="3" fill="#242424" stroke="#101010" stroke-width="2"/>
    ${[127,133,139,145,151].map(y=>`<path d="M${left+13} ${y}H${right-13}" stroke="#525252" stroke-width="1.6"/>`).join('')}`:foot(80,144,id)}
    ${ports(left,right,98,id)}`;
}
/** Decorative preview, generated only from the catalog and current raw values. */
export function virtualRigArt(eff, vals = [], on = true) {
  if (!eff) return '';
  const id = ++serial;
  const wide = eff.category === 7 || graphic(eff) || ['HORSE','TAPE','JET','VIBE'].includes(eff.short);
  const view=eff.category===7?'0 20 160 140':wide?'8 8 144 164':eff.short==='IR'?'18 12 124 156':'22 8 116 164';
  return `<svg class="virtual-gear${on?'':' virtual-gear-off'}" viewBox="${view}" aria-hidden="true" focusable="false">${defs(id,rigFinish(eff))}${hardware(eff,vals,id)}</svg>`;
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
