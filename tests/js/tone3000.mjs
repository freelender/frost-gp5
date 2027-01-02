// TONE3000 (web/tone3000.js): the PKCE pair and authorize address follow OAuth 2.0 S256, the callback is read back,
// only NAM A2 captures (lite first) or IRs are offered, every API call carries the token, and a local relay is used only
// at a localhost address.
import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import { createHash, webcrypto } from 'node:crypto';
const root = new URL('../../web/', import.meta.url);
const app = await fs.readFile(new URL('app.js', root), 'utf8');
const version = app.match(/export const VERSION = '([^']+)'/)[1];
// Flat phones intentionally clip redundant page headings; keep the library's
// interactive Browse action visible rather than clipping its containing row.
const mobileCss = await fs.readFile(new URL('mobile.css', root), 'utf8');
assert.match(mobileCss, /#view-models > \.heading:has\(\.t3k-entry\)\s*\{[^}]*clip-path:\s*none\s*!important/);
assert.match(mobileCss, /#view-models #model-tone3000\s*\{[^}]*min-height:\s*44px/);

const T = await import(new URL(`tone3000.js?v=${version}`, root));

// PKCE: a 64-character url-safe verifier; the challenge is base64url(SHA-256(verifier)), no padding.
const { verifier, challenge } = await T.pkcePair(webcrypto);
assert.match(verifier, /^[A-Za-z0-9_-]{43,128}$/);
assert.equal(challenge, createHash('sha256').update(verifier).digest('base64url'));
assert.notEqual((await T.pkcePair(webcrypto)).verifier, verifier, 'a new verifier every time');
assert.equal(T.base64url(new Uint8Array([251, 255, 191])), '-_-_');

// The authorize address: TONE3000's own page, PKCE S256, select one tone, filtered by kind.
const a = new URL(T.authorizeUrl({ clientId: 'pk_test', redirectUri: 'https://me.example/frost/tone3000_callback.html', challenge, state: 's1', kind: 'amps' }));
assert.equal(a.origin + a.pathname, 'https://www.tone3000.com/api/v1/oauth/authorize');
const q = Object.fromEntries(a.searchParams);
assert.deepEqual(q, { client_id: 'pk_test', redirect_uri: 'https://me.example/frost/tone3000_callback.html', response_type: 'code', code_challenge: challenge,
  code_challenge_method: 'S256', state: 's1', prompt: 'select_tone', format: 'nam', architecture: '2', menubar: 'true', preview: 'true' });
assert.equal(new URL(T.authorizeUrl({ clientId: 'x', redirectUri: 'r', challenge: 'c', state: 's', kind: 'cabs' })).searchParams.get('format'), 'ir');
const auth=new URL(T.authorizeUrl({clientId:'pk',redirectUri:'r',challenge:'c',state:'s',kind:'amps',flow:'auth'}));
assert.deepEqual(Object.fromEntries(auth.searchParams),{client_id:'pk',redirect_uri:'r',response_type:'code',code_challenge:'c',code_challenge_method:'S256',state:'s',menubar:'true'});
assert.deepEqual(T.filterDisplayedTones([{title:'Marshall Plexi',user:{username:'fixture'}},{title:'Fender'}],'marshall fixture').map(x=>x.title),['Marshall Plexi']);
assert.equal(T.filterDisplayedTones([{title:'Marshall'}],'jazz').length,0);
assert.deepEqual(T.parseCallback('?code=abc&state=s1&tone_id=42'), { code: 'abc', state: 's1', toneId: '42', canceled: false, error: null });
assert.equal(T.parseCallback('?canceled=true&state=s1').canceled, true);
assert.equal(T.CLIENT_ID, '', 'no client id is shipped: the site owner registers the app');

// The relay is used only at a localhost address.
const store = v => ({ getItem: () => v });
assert.equal(T.apiBase(store(null)), T.API);
assert.equal(T.apiBase(store('http://127.0.0.1:8787')), 'http://127.0.0.1:8787/api/v1');
assert.equal(T.apiBase(store('http://localhost:9000/')), 'http://localhost:9000/api/v1');
for (const bad of ['https://evil.com', 'http://127.0.0.1.evil.com:8787', 'http://localhost:80/x', 'javascript:alert(1)']) assert.equal(T.apiBase(store(bad)), T.API, bad);
assert.equal(T.relayRoot(store('http://127.0.0.1:8787')), 'http://127.0.0.1:8787');
assert.equal(T.relayRoot(store(null)), '');

// Which files are offered.
const models = [
  { name: 'Std', size: 'standard', architecture_version: '2', model_url: 'https://cdn.tone3000.com/u1' },
  { name: 'A1', size: 'standard', architecture_version: '1', model_url: 'https://cdn.tone3000.com/u2' },
  { name: 'Lite', size: 'lite', architecture_version: '2', model_url: 'https://cdn.tone3000.com/u3' },
  { name: 'Nano', size: 'nano', architecture_version: '2', model_url: 'https://cdn.tone3000.com/u4' },
  { name: 'NoUrl', size: 'lite', architecture_version: '2' },
];
assert.deepEqual(T.usable(models, 'amps').map(m => m.name), ['Lite', 'Std', 'Nano'], 'A2 only, lite first; A1 cannot be converted');
assert.deepEqual(T.usable([{ name: 'ir', model_url: 'w' }, { name: 'x' }], 'cabs').map(m => m.name), ['ir']);
assert.equal(T.fileName({ name: 'Plexi/Crunch <A2>' }, null, 'amps'), 'Plexi Crunch A2.nam');
assert.equal(T.fileName({}, { title: 'Greenback 4x12' }, 'cabs'), 'Greenback 4x12.wav');
assert.equal(T.credit({ user: { username: 'ampfan' } }), 'by ampfan on TONE3000');
assert.equal(T.credit(null), 'from TONE3000');

// The calls: the code exchange is a form POST with the verifier and no secret; reads and downloads carry the token.
const calls = [];
const fake = async (url, opt = {}) => {
  calls.push({ url, ...opt });
  if (url.endsWith('/oauth/token')) return { ok: true, json: async () => ({ access_token: 'tok', token_type: 'bearer' }) };
  if (url.includes('/tones/')) return { ok: true, json: async () => ({ id:42, format:'nam', a2_models_count:3, title: 'Plexi', user: { username: 'ampfan' } }) };
  if (url.includes('/models?')) return { ok: true, json: async () => ({ data: models }) };
  if (url.includes('u3')) return { ok: true, arrayBuffer: async () => new Uint8Array([1, 2, 3]).buffer };
  return { ok: false, status: 404 };
};
const token = await T.exchangeCode({ code: 'c0de', verifier, redirectUri: 'https://me.example/cb', clientId: 'pk', fetchFn: fake });
assert.equal(token, 'tok');
const body = Object.fromEntries(new URLSearchParams(calls[0].body));
assert.deepEqual(body, { grant_type: 'authorization_code', code: 'c0de', code_verifier: verifier, redirect_uri: 'https://me.example/cb', client_id: 'pk' });
assert.equal(calls[0].method, 'POST'); assert.equal(calls[0].headers['Content-Type'], 'application/x-www-form-urlencoded');
assert.ok(!('client_secret' in body));
const { tone, models: got } = await T.toneFiles({ toneId: '42', token, fetchFn: fake });
assert.equal(tone.title, 'Plexi'); assert.equal(got.length, 5);
assert.equal(calls.at(-1).url, 'https://www.tone3000.com/api/v1/models?tone_id=42&page=1&page_size=300&architecture=2');
assert.equal(calls.at(-1).headers.Authorization, 'Bearer tok');
const bytes = await T.download({ model: T.usable(got, 'amps')[0], token, fetchFn: fake });
assert.deepEqual(Array.from(bytes), [1, 2, 3]); assert.equal(calls.at(-1).headers.Authorization, 'Bearer tok');
await T.download({ model: { model_url: 'https://cdn.tone3000.com/u3.nam' }, token, relay: 'http://127.0.0.1:8787', fetchFn: fake });
assert.equal(calls.at(-1).url, 'http://127.0.0.1:8787/fetch?url=https%3A%2F%2Fcdn.tone3000.com%2Fu3.nam');
await assert.rejects(T.exchangeCode({ code: 'x', verifier, redirectUri: 'r', fetchFn: async () => ({ ok: false, status: 400 }) }), /refused/);
await assert.rejects(T.download({ model: { model_url: 'https://www.tone3000.com/nope' }, token, fetchFn: fake }), /404/);
await assert.rejects(T.download({model:{model_url:'https://www.tone3000.com/expired'},token,fetchFn:async()=>({ok:false,status:401})}),e=>e.status===401 && /Sign in again/.test(e.message));
// Personal publishable key is separate from a secret. Never store an OAuth access token.
let mem = new Map(), storage = {getItem:k=>mem.get(k), setItem:(k,v)=>mem.set(k,v), removeItem:k=>mem.delete(k)};
assert.equal(T.clientId(storage),'');
assert.throws(()=>T.saveClientId('t3k_cs_not_for_client',storage),/not a secret/);
assert.equal(T.saveClientId('t3k_pub_test_app_123',storage),'t3k_pub_test_app_123');
assert.equal(T.clientId(storage),'t3k_pub_test_app_123');
T.clearClientId(storage);assert.equal(T.clientId(storage),'');
// Catalog browsing uses the official picker, and lists use only the bounded endpoints.
const libFetch=async (url,opt)=>{calls.push({url,...opt});return {ok:true,json:async()=>({data:[{id:1,format:'ir'},{id:2,format:'nam',a2_models_count:1},{id:3,format:'nam',a2_models_count:0}],total_pages:3})}};
const irs=await T.libraryTones({section:'favorited',kind:'cabs',page:2,query:'4x12',token,fetchFn:libFetch});
assert.deepEqual(irs.tones.map(t=>t.id),[1]);assert.equal(irs.more,true);
assert.match(calls.at(-1).url,/tones\/favorited\?gear=cab&page=2&page_size=20&query=4x12/);
const names=await T.libraryTones({section:'latest',kind:'amps',token,fetchFn:libFetch});assert.deepEqual(names.tones.map(t=>t.id),[2]);assert.equal(names.more,false);
await assert.rejects(T.libraryTones({section:'search',kind:'amps',token,fetchFn:libFetch}),/Unknown/);
await assert.rejects(T.toneFiles({toneId:'42',kind:'cabs',token,fetchFn:fake}),/not a cabinet/);
// Refuse a credential-bearing URL on any untrusted origin.
for (const u of ['http://tone3000.com/a','https://tone3000.com.evil.net/a','https://evil.net/x','https://user:pass@tone3000.com/a','https://tone3000.com:444/a']) {
  await assert.rejects(T.download({model:{model_url:u},token,fetchFn:()=>{throw new Error('network must not run')}}),/Unrecognized/);
}
await assert.rejects(T.download({model:{model_url:'https://tone3000.com/a'},token,fetchFn:async()=>({ok:true,headers:{get:()=>String(T.MAX_MODEL_BYTES+1)}})}),/too large/);
const stream=new Response(new Uint8Array([82,73,70,70]));
assert.deepEqual(Array.from(await T.download({model:{model_url:'https://tone3000.com/a'},token,fetchFn:async()=>stream})),[82,73,70,70]);
console.log('tone3000 direct imports, key setup, bounded library, model filtering and token safety passed');

// Exercise the actual popup controller with a fake browser host. The state
// and popup-source checks occur before the exchange; an aborted dialog
// cannot import an late callback.
const { selectTone } = await import(new URL(`tone3000_browser.js?v=${version}`,root));
function popupFixture(response) {
  const listeners=new Map(), calls=[];
  const host={location:{href:'https://example.test/frost/index.html#models/amps',origin:'https://example.test'},
    addEventListener:(n,f)=>listeners.set(n,f),removeEventListener:(n,f)=>{if(listeners.get(n)===f)listeners.delete(n)}};
  const popup={closed:false,close(){this.closed=true},location:{}};
  Object.defineProperty(popup.location,'href',{set(value){
    const args=new URL(value).searchParams; calls.push(args);
    queueMicrotask(()=>response(args,popup,host,listeners));
  }});
  return {host,popup,calls,open:()=>popup,listeners};
}
let popup=popupFixture((args,pop,host,listeners)=>{
  listeners.get('message')({origin:'https://other.test',source:pop,data:{tone3000:'?state='+args.get('state')+'&code=ignored'}});
  listeners.get('message')({origin:host.location.origin,source:{},data:{tone3000:'?state='+args.get('state')+'&code=ignored'}});
  listeners.get('message')({origin:host.location.origin,source:pop,data:{tone3000:'?state=wrong&code=not-exchanged'}});
});
await assert.rejects(selectTone({clientId:'t3k_pub_test_app_123',kind:'amps',...popup}),/did not match/);
assert.equal(popup.popup.closed,true);assert.equal(popup.listeners.size,0);
popup=popupFixture((args,pop,host,listeners)=>{
  listeners.get('message')({origin:host.location.origin,source:pop,data:{tone3000:'?state='+args.get('state')+'&canceled=true'}});
});
assert.equal(await selectTone({clientId:'t3k_pub_test_app_123',kind:'cabs',...popup}),null);
assert.equal(popup.popup.closed,true);assert.equal(popup.listeners.size,0);
await assert.rejects(selectTone({clientId:'x',kind:'amps',host:{},open:()=>null}),/Allow pop-ups/);
console.log('TONE3000 popup state, same-origin/source, cancel, and popup blocker passed');

// Exercise the real modal controller with delayed list requests. Rebuilding the
// tabs while a request is running must not allow a different section to win
// the UI selection while the old response wins the rows.
class ModalNode extends EventTarget {
  constructor(tag) {
    super(); this.tagName=tag; this.children=[]; this.dataset={};
    this.attributes=new Map(); this.classList={toggle(){}};
    this.disabled=false; this.open=false; this.hidden=false;
  }
  append(...children){this.children.push(...children);}
  replaceChildren(...children){this.children=children;}
  setAttribute(k,v){this.attributes.set(k,v);}
  querySelectorAll(tag){return this.children.flatMap(c=>c instanceof ModalNode?[...(c.tagName===tag?[c]:[]),...c.querySelectorAll(tag)]:[]);}
  showModal(){this.open=true;}
  close(){this.open=false;this.dispatchEvent(new Event('close'));}
  remove(){}
  scrollIntoView(){}
}
const {openToneBrowser}=await import(new URL(`tone3000_browser.js?v=${version}`,root));
const original={};
for(const key of ['document','window','location','localStorage','fetch'])original[key]=Object.getOwnPropertyDescriptor(globalThis,key);
const replace=(k,v)=>Object.defineProperty(globalThis,k,{configurable:true,writable:true,value:v});
const pending=[], requested=[]; let popups=0;
let modal;
try {
  const body=new ModalNode('body');
  replace('document',{createElement:t=>new ModalNode(t),body});
  popup=popupFixture((args,pop,host,listeners)=>{
    listeners.get('message')({origin:host.location.origin,source:pop,data:{tone3000:'?state='+args.get('state')+'&code=ok'}});
  });
  replace('window',{...popup.host,open:()=>{popups++;return popup.open();}});
  replace('location',popup.host.location);
  replace('localStorage',{getItem:k=>k===T.CLIENT_KEY?'t3k_pub_test_app_123':null});
  replace('fetch',async url=>{
    const u=new URL(url), path=u.pathname, p=Number(u.searchParams.get('page'));
    if(path.endsWith('/oauth/token'))return {ok:true,json:async()=>({access_token:'fixture'})};
    if(path.endsWith('/user'))return {ok:true,json:async()=>({username:'fixture'})};
    const section=path.split('/').pop();
    requested.push([section,p]);
    return new Promise(resolve=>pending.push(()=>resolve({ok:true,json:async()=>({data:[{id:p,format:'nam',title:section+' page '+p,a2_models_count:1}],total_pages:2})})));
  });
  const until=async fn=>{for(let i=0;i<400;i++){if(fn())return;await new Promise(r=>setTimeout(r,5));}throw new Error('Timed out waiting for modal fixture');};
  modal=openToneBrowser({kind:'amps',importFile:async()=>true});
  const find=label=>modal.querySelectorAll('button').find(b=>b.textContent===label);
  const tabs=['Favorites','Created','Downloaded','Trending','Latest'];
  assert.equal(popups,0,'show in-app browser before launching any sign-in');
  assert.equal(find('Trending').attributes.get('aria-pressed'),'true');
  assert.equal(find('Sign in to TONE3000').hidden,false);
  find('Sign in to TONE3000').onclick();
  await until(()=>pending.length===1);
  assert.equal(popup.calls[0].get('prompt'),null,'sign-in must not open a catalog picker');
  assert.deepEqual(requested,[['trending',0]]);
  pending.shift()();
  await until(()=>!find('Trending').disabled);
  find('Favorites').onclick();
  await until(()=>pending.length===1);
  assert.ok(tabs.every(t=>find(t).disabled),'recreated tabs must stay disabled during initial fetch');
  find('Created').onclick(); // synthetic click also cannot change the section
  assert.equal(find('Favorites').attributes.get('aria-pressed'),'true');
  pending.shift()();
  await until(()=>!find('Favorites').disabled);
  find('Load more').onclick();
  await until(()=>pending.length===1);
  assert.ok(tabs.every(t=>find(t).disabled),'recreated tabs must stay disabled during pagination');
  find('Downloaded').onclick();
  pending.shift()();
  await until(()=>!find('Favorites').disabled);
  assert.deepEqual(requested,[['trending',0],['favorited',1],['favorited',2]]);
  find('Created').onclick();
  await until(()=>pending.length===1);
  assert.equal(find('Created').attributes.get('aria-pressed'),'true');
  assert.ok(tabs.every(t=>find(t).disabled));
  pending.shift()();
  await until(()=>!find('Created').disabled);
  find('Load more').onclick();
  await until(()=>pending.length===1);
  pending.shift()();
  await until(()=>!find('Created').disabled);
  assert.deepEqual(requested,[['trending',0],['favorited',1],['favorited',2],['created',1],['created',2]]);
  modal.close();
  modal=openToneBrowser({kind:'cabs',importFile:async()=>true});
  await until(()=>pending.length===1);
  assert.equal(popups,1,'opening a second browser must reuse the in-tab session');
  assert.equal(find('Trending').attributes.get('aria-pressed'),'true');
  pending.shift()();
  await until(()=>!find('Trending').disabled);
  find('Sign out of Frost').onclick();
  assert.equal(find('Sign in to TONE3000').hidden,false);
  modal.close();
  modal=openToneBrowser({kind:'amps',importFile:async()=>true});
  assert.equal(popups,1,'reopen after sign-out does not initiate OAuth automatically');
  assert.equal(find('Sign in to TONE3000').hidden,false);
  console.log('TONE3000 modal tab locking and correct pagination during delayed requests passed');
}finally{
  modal?.close();
  for(const [k,d] of Object.entries(original)){if(d)Object.defineProperty(globalThis,k,d);else delete globalThis[k];}
}
