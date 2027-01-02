// TONE3000 personal library + the provider's official Select flow.
// A user-authorized session stays in memory for this tab, never in storage.
import * as T from './tone3000.js?v=1.21.27';

function el(tag, props = {}, ...children) {
  const node = Object.assign(document.createElement(tag), props);
  node.append(...children);
  return node;
}
const button = (text, click, primary = false) => el('button', {type:'button', className:'btn ' + (primary ? 'primary' : 'ghost') + ' small', textContent:text, onclick:click});
const safeImage = raw => { try { const u = new URL(raw); return u.protocol === 'https:' && !u.username && !u.password ? u.href : ''; } catch { return ''; } };
function image(raw, cls) {
  const src = safeImage(raw);
  return src ? el('img', {src, alt:'', className:cls, loading:'lazy', referrerPolicy:'no-referrer'}) : el('span', {className:cls+' t3k-placeholder', textContent:'♪'});
}
function toneCard(tone, action) {
  return el('button', {type:'button', className:'t3k-card', onclick:action},
    image(tone.images?.[0],'t3k-cover'),
    el('span',{className:'t3k-card-info'}, el('strong',{textContent:tone.title || 'Untitled tone'}),
      el('small',{textContent:(tone.gear || 'Gear')+' · '+String(tone.format || '').toUpperCase()}),
      el('span',{className:'t3k-creator'},image(tone.user?.avatar_url,'t3k-avatar'),el('small',{textContent:T.credit(tone)}))));
}

/** Popup opened synchronously from the user's click (PKCE hashing is asynchronous).
 *  Only the popup itself and exact returned state can authorize a session. */
export async function selectTone({clientId, kind, signal, flow = 'select', base = T.apiBase(), open = (...args) => window.open(...args), host = window}) {
  const pop = open('about:blank','_blank','popup,width=640,height=800');
  if (!pop) throw new Error('Allow pop-ups for Frost Studio, then try signing in or opening the full catalog again.');
  const redirectUri = new URL('tone3000_callback.html',host.location.href).href.replace(/[?#].*$/,'');
  let cleanup = () => {};
  try {
    const {verifier,challenge} = await T.pkcePair(), state = T.base64url(crypto.getRandomValues(new Uint8Array(24)));
    if (signal?.aborted || pop.closed) return null;
    const result = new Promise(resolve => {
      let closing = 0;
      const on = e => {
        if (e.origin === host.location.origin && e.source === pop && typeof e.data?.tone3000 === 'string') finish(e.data.tone3000);
      };
      const abort = () => finish(null);
      const timer = setInterval(() => { if (pop.closed && ++closing >= 3) finish(null); }, 200);
      const expiry = setTimeout(() => finish(null), 10 * 60 * 1000);
      function finish(value) { cleanup(); resolve(value); }
      cleanup = () => { clearInterval(timer); clearTimeout(expiry); host.removeEventListener('message',on); signal?.removeEventListener('abort',abort); };
      host.addEventListener('message',on);
      signal?.addEventListener('abort',abort,{once:true});
    });
    pop.location.href = T.authorizeUrl({clientId, redirectUri, challenge, state, kind, flow});
    const search = await result;
    if (!search || signal?.aborted) return null;
    const cb = T.parseCallback(search);
    if (cb.state !== state) throw new Error('The TONE3000 response did not match this request.');
    if (cb.error) throw new Error('TONE3000 sign-in was not completed.');
    if (!cb.code) return null;
    const token = await T.exchangeCode({code:cb.code,verifier,redirectUri,clientId,base});
    return {token, toneId:cb.canceled ? null : cb.toneId};
  } finally { cleanup(); try { pop.close(); } catch {} }
}

/** Modal is created only on demand. Imports enter the normal file pipeline,
 *  so validation, slot selection and overwrite protection are unchanged. */
let active = null, session = null;
const sessionKey = () => JSON.stringify([T.clientId(),T.apiBase()]);
function currentSession() {
  if(session?.key !== sessionKey()) session=null;
  return session;
}
export function openToneBrowser({kind, importFile, isBlocked = () => false}) {
  if (active?.open) { active.focus(); return; }
  const abort = new AbortController();
  let token = currentSession()?.token || '', section = 'trending', page = 1, more = false, selected = null, variants = [], modelPage = 1, modelMore = false, busy = false, displayed = [], profile = currentSession()?.profile || null;
  let lastQuery = ''; // pagination uses the exact query of the last successful request
  const bounded = () => ['trending','latest'].includes(section);
  const d = active = el('dialog',{className:'t3k-dialog'}); d.setAttribute('aria-labelledby','t3k-title');
  const title = el('h2',{id:'t3k-title',textContent:'TONE3000 · '+(kind === 'cabs' ? 'Cabinet IRs' : 'NAM captures')});
  const status = el('p',{className:'hint',textContent:''}); status.setAttribute('role','status');
  const account = el('div',{className:'t3k-account'});
  const keyInput = el('input',{type:'text',value:T.clientId(),autocomplete:'off',spellcheck:false,placeholder:'Publishable client ID'});
  const keyLink = el('a',{href:T.SITE+'/settings',target:'_blank',rel:'noopener noreferrer',textContent:'TONE3000 settings'});
  const keySetup = el('details',{className:'t3k-setup',open:!T.clientId(),hidden:!!T.CLIENT_ID},el('summary',{textContent:'Connection settings'}),
    el('p',{className:'hint'},'Generate a publishable key in ',keyLink,'. This is not the secret key. Enter it once on each device.'),
    el('label',{className:'t3k-key'},el('span',{className:'inputlabel',textContent:'Publishable client ID'}),keyInput));
  const setupSave = button('Save connection',()=>{try{T.saveClientId(keyInput.value); resetSession(); keySetup.open=false; setStatus('Connection saved. Sign in to load Trending tones.'); render();}catch(e){setStatus(e.message,true);}},true);
  const forget = button('Forget key',()=>{try{T.clearClientId(); keyInput.value=''; resetSession(); setStatus('TONE3000 connection cleared.');render();}catch(e){setStatus('Could not clear connection.',true);}});
  keySetup.append(el('div',{className:'actions'},setupSave,forget),el('p',{className:'hint',textContent:'OAuth callback: '+new URL('tone3000_callback.html',location.href).href.replace(/[?#].*$/,'')}));
  const signin = button('Sign in to TONE3000',()=>startBrowse('auth'),true);
  const browse = button('Search full catalog ↗',()=>startBrowse('select'));
  const signout = button('Sign out of Frost',()=>{ if(!busy){resetSession();render();setStatus('Signed out of Frost. Sign in to browse Trending tones.');} });
  const query = el('input',{type:'search',placeholder:'Filter Trending tones',autocomplete:'off',oninput:()=>{if(token && !busy && bounded())renderRows();}});
  query.setAttribute('aria-label','Search TONE3000 tones');
  const runSearch=()=>{if(!busy && token){if(bounded())renderRows();else loadList(true);}};
  const search = button('Search',runSearch);
  const scope = el('p',{className:'hint t3k-scope'});
  const tabs = el('div',{className:'t3k-tabs'});
  const rows = el('div',{className:'t3k-grid'});
  const next = button('Load more',()=>loadList(false)); next.hidden=true;
  const library = el('section',{},el('div',{className:'t3k-list-heading'},el('h3',{textContent:'Discover tones'}),tabs),el('form',{className:'t3k-search',onsubmit:e=>{e.preventDefault();runSearch();}},query,search),scope,rows,next);
  const details = el('section',{className:'t3k-details',hidden:true});
  const close = button('Close',()=>d.close());
  const heading = el('div',{className:'t3k-head'},el('div',{},el('div',{className:'eyebrow',textContent:'Direct import'}),title),close);
  const intro = el('p',{className:'hint',textContent:'Browse NAM captures and cabinet IRs here, then import directly into Frost. Sign in once per open Frost tab; no download or manual file transfer.'});
  d.append(heading,intro,keySetup,el('div',{className:'t3k-toolbar'},el('div',{className:'t3k-account-actions'},signin,account,signout),browse),status,details,library);
  document.body.append(d);
  d.addEventListener('close',()=>{abort.abort(); token=''; selected=null; variants=[]; displayed=[]; active=null; d.remove();},{once:true});
  const alive = () => !abort.signal.aborted && d.open;
  const setStatus = (msg,error=false) => { if(alive()){status.textContent=msg;status.classList.toggle('why',error);} };
  function resetSession(){
    session=null; token=''; profile=null; selected=null; variants=[]; displayed=[]; more=false; page=1;
    section='trending'; query.value=''; lastQuery=''; rows.replaceChildren(); details.hidden=true; account.replaceChildren(); renderTabs();
  }
  function render() {
    signin.hidden=!!token; signin.disabled=busy || !T.clientId();
    signout.hidden=!token; signout.disabled=busy;
    browse.disabled=busy || !T.clientId(); setupSave.disabled=busy; forget.disabled=busy; keyInput.disabled=busy;
    next.hidden=!token || !more; next.disabled=busy || !token;
    query.disabled=search.disabled=busy || !token;
    query.placeholder=bounded()? 'Filter '+(section==='trending'?'Trending':'Latest')+' tones':'Search your '+section+' tones';
    scope.textContent=!token?'Sign in to see Trending tones.':bounded()?'Filter the displayed '+(section==='trending'?'Trending':'Latest')+' list. Search full catalog opens TONE3000 for all tones.':'Search this account library. Search full catalog opens TONE3000 for all tones.';
    for (const b of tabs.querySelectorAll('button')) b.disabled=busy || !token;
    for (const b of rows.querySelectorAll('button')) b.disabled=busy;
    for (const b of details.querySelectorAll('button')) b.disabled=busy || (b.dataset.requiresVariant==='true' && !variants.length);
  }
  async function task(fn) {
    if(busy || !alive()) return;
    busy=true; render();
    try { await fn(); }
    catch(e) { if(alive()){if(e.status===401)resetSession();setStatus(e.message || 'TONE3000 could not be reached.',true);} }
    finally { busy=false; if(alive()) render(); }
  }
  const api = () => {
    if(session?.key !== sessionKey() || session?.token !== token) {resetSession(); throw new Error('Connection changed. Sign in again.');}
    return {token,base:T.apiBase(),signal:abort.signal};
  };
  function renderTabs() {
    tabs.replaceChildren(...[['trending','Trending'],['latest','Latest'],['favorited','Favorites'],['created','Created'],['downloaded','Downloaded']].map(([id,label])=>{
      const b=button(label,()=>{if(busy || !alive() || !token) return; section=id; query.value=''; selected=null; variants=[]; details.hidden=true; loadList(true);},section===id);
      b.disabled=busy || !token; b.setAttribute('aria-pressed',String(section===id));return b;
    }));
  }
  function renderRows(){
    const list=bounded()?T.filterDisplayedTones(displayed,query.value):displayed;
    rows.replaceChildren(...list.map(t=>toneCard(t,()=>task(()=>loadTone(t.id)))));
    for(const b of rows.querySelectorAll('button')) b.disabled=busy;
    setStatus(list.length?'':(displayed.length?'No matches in this list. Try a different filter or search the full catalog.':'No compatible tones in this list. Search the full catalog for more.'));
  }
  async function fetchList(reset) {
    const requested=reset?1:page+1, requestedQuery=bounded()?'':(reset?query.value:lastQuery);
    if(reset){rows.replaceChildren();displayed=[];more=false;}
    renderTabs(); render(); setStatus('Loading tones…');
    const out=await T.libraryTones({section,kind,page:requested,query:requestedQuery,...api()});
    if(!alive()) return;
    page=requested; more=out.more; lastQuery=requestedQuery;
    displayed.push(...out.tones); renderRows(); render();
  }
  const loadList = reset => task(()=>fetchList(reset));
  function showAccount(){
    account.replaceChildren();
    if(profile)account.append(image(profile.avatar_url,'t3k-avatar'),el('span',{textContent:'@'+profile.username}));
    else if(token)account.append(el('span',{textContent:'Signed in'}));
  }
  async function startBrowse(flow) {
    await task(async()=>{
      setStatus(flow==='auth'?'Complete TONE3000 sign-in; the Trending list will open here.':'Choose a tone in TONE3000’s full catalog.');
      const key=sessionKey();
      const result=await selectTone({clientId:T.clientId(),kind,flow,base:T.apiBase(),signal:abort.signal});
      if(!alive())return;
      if(!result){setStatus(flow==='auth'?'Sign-in canceled.':'No tone selected.');return;}
      if(key!==sessionKey()){resetSession();throw new Error('Connection changed. Sign in again.');}
      resetSession();token=result.token;
      session={key,token,profile};
      renderTabs();render();
      try {const u=await T.userProfile(api());if(alive()){profile={username:u.username,avatar_url:u.avatar_url};session.profile=profile;}}catch(e){if(e.status===401)throw e;}
      if(!alive())return;
      showAccount();
      if(flow==='select' && result.toneId) {
        await loadTone(result.toneId);
        try { await fetchList(true); } catch(e) { if(e.status===401)throw e; }
        if(alive()) details.scrollIntoView({block:'nearest'});
      } else await fetchList(true);
    });
  }
  async function loadTone(id, append=false) {
    setStatus('Loading available files…');
    if(!append){selected=null;variants=[];modelPage=1;details.hidden=true;}else modelPage++;
    const out=await T.toneFiles({toneId:id,kind,page:modelPage,...api()});
    if(!alive())return;
    selected=out.tone;modelMore=out.more;variants.push(...T.usable(out.models,kind));
    showDetails();
    setStatus(variants.length?'':'No compatible files on this page. Choose another tone or load more variants.');
  }
  function showDetails(){
    details.hidden=false;
    const picker=el('select'); picker.setAttribute('aria-label','Model or IR variant');
    variants.forEach((m,i)=>picker.append(el('option',{value:String(i),textContent:m.name+(kind==='amps'&&m.size?' · '+m.size:'')})));
    const load=button('Import into Frost',()=>task(async()=>{
      const model=variants[Number(picker.value)];if(!model||!selected)return;
      if(isBlocked())throw new Error('Finish the current pedal operation or conversion before importing.');
      const tone=selected;setStatus('Importing '+model.name+'…');
      const {token:authorizedToken}=api();
      const data=await T.download({model,token:authorizedToken,signal:abort.signal,relay:T.relayRoot()});
      if(!alive())return;
      api(); // do not import the previous account's response after a connection change
      if(isBlocked())throw new Error('Another operation started. Finish it, then import again.');
      const file=new File([data],T.fileName(model,tone,kind));
      const ok=await importFile(file,tone);
      if(alive() && ok!==false){d.close();}
      else if(alive())setStatus('The file could not be imported. Check the library or choose another model.',true);
    }),true);
    load.dataset.requiresVariant='true'; load.disabled=!variants.length;
    const buttons=el('div',{className:'actions'},load);
    if(modelMore)buttons.append(button('More variants',()=>task(()=>loadTone(selected.id,true))));
    const body=el('div',{className:'t3k-details-body'},el('h3',{textContent:selected.title}),el('p',{className:'t3k-creator'},image(selected.user?.avatar_url,'t3k-avatar'),el('span',{textContent:T.credit(selected)+' · '+selected.gear+' · '+String(selected.format).toUpperCase()})),el('p',{className:'hint',textContent:selected.description||''}), ...((typeof selected.license==='string' && selected.license) ? [el('small',{className:'hint',textContent:'License: '+selected.license})] : []));
    details.replaceChildren(el('div',{className:'t3k-detail-head'},image(selected.images?.[0],'t3k-cover'),body),el('label',{},el('span',{className:'inputlabel',textContent:'Choose a file'}),picker),buttons);
    details.scrollIntoView({block:'nearest'});
  }
  d.showModal(); renderTabs(); showAccount(); render();
  if(token)loadList(true);
  else setStatus(T.clientId()?'Sign in once to load Trending tones here. A secure sign-in window opens only when needed.':'Add your publishable client ID to get started.');
  return d;
}
