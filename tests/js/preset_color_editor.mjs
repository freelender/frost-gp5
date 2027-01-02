// Exercise the actual editor palette handlers with a minimal DOM and simulated store.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { runInNewContext } from 'node:vm';
import { BOARD_COLORS, samePresetRecord } from '../../web/store.js';
import { DemoStore } from '../../web/demo_store.js';
const store = new DemoStore(JSON.parse(readFileSync(new URL('../../web/effects.json', import.meta.url))));
class Element {
  constructor() { this.dataset = {}; this.attrs = {}; this.style = { setProperty: (k,v) => this.style[k] = v }; this.children = []; this.open = false; }
  setAttribute(k,v) { this.attrs[k] = v; }
  append(...items) { this.children.push(...items); }
  replaceChildren() { this.children = []; }
  querySelector() { return this.children.find(c => c.attrs['aria-pressed'] === 'true'); }
  focus() {}
  close() { this.open = false; }
  showModal() { this.open = true; }
}
const elements = new Map(), $ = id => { if (!elements.has(id)) elements.set(id, new Element()); return elements.get(id); };
const hx = (tag, cls, text) => Object.assign(new Element(), {tag, cls, text});
const state = { mode:'demo', store, current:0, presets:await store.presets() };
const live = { attached:true, live:{presetStatus:async () => ({current:state.current,queued:255,busy:false})} };
const refreshPresets = async () => { state.presets=await store.presets(); render(); };
let writes=0; const originalSet=store.presetSetBoardColor.bind(store);
store.presetSetBoardColor=async (...args) => { writes++; await originalSet(...args); };
const messages=[];
const exclusive=async (what,fn,refresh) => { try { await fn(); await refresh(); return true; } catch(e) { messages.push(e.message); return false; } };
const source=readFileSync(new URL('../../web/app.js',import.meta.url),'utf8');
const start=source.indexOf('function editorColorTarget()'), end=source.indexOf('/** Preview the actual firmware palette',start);
assert.ok(start>=0&&end>start);
const context={state,live,lib:{pending:null},$,hx,BOARD_COLORS,samePresetRecord,exclusive,refreshPresets,isBusy:()=>false,toast:m=>messages.push(m),pad2:i=>String(i).padStart(2,'0')};
const render=runInNewContext(source.slice(start,end)+'\nrenderEditorColor;',context);
const button=$('editor-preset-color'), dialog=$('editor-color-palette'), options=$('editor-color-options');
render();assert.equal(button.hidden,false);assert.equal(button.disabled,false);
button.onclick();assert.equal(dialog.open,true);assert.equal(options.children.length,16);assert.equal(options.querySelector().attrs['aria-label'],'Default');
await options.children[13].onclick();
assert.equal(dialog.open,false);assert.equal(writes,1);assert.equal(button.attrs['aria-label'],'Preset display color: Purple');
state.current=1;render();assert.equal(button.attrs['aria-label'],'Preset display color: Default');
state.current=0;render();assert.equal(button.attrs['aria-label'],'Preset display color: Purple');
button.onclick();await options.children[13].onclick();assert.equal(writes,1); // selecting existing color is a no-op
button.onclick();state.current=1;render();assert.equal(dialog.open,false);await options.children[3].onclick();assert.equal(writes,1);
state.current=0;render();button.onclick();live.live.presetStatus=async()=>({current:1,queued:255,busy:false});
await options.children[3].onclick();assert.equal(writes,1);assert.ok(messages.some(m=>m.includes('playing preset changed')));
state.dirty=true;render();assert.equal(button.disabled,true);
state.dirty=false;store.boardColors=false;render();assert.equal(button.hidden,true);
store.boardColors=true;state.fresh=true;render();assert.equal(button.hidden,true);
console.log('Editor swatch palette, immediate checked save, current/unsupported/dirty/stale guards passed.');
