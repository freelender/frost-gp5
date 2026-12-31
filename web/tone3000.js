// TONE3000 (tone3000.com): pick a NAM capture or a cabinet IR there and load it straight into the Models page.
// TONE3000's public API v1 uses OAuth 2.0 with PKCE: the page opens TONE3000's own "select a tone" window, the user signs
// in and picks there, and TONE3000 sends back a one-time code and the tone's id. The code is exchanged for a short-lived
// token (no secret: PKCE), which lists the tone's files and downloads the chosen one. Nothing is stored after the tab
// closes. Using it needs a client id from TONE3000's developer settings (an app registered by the site's owner, under
// TONE3000's terms and design requirements); without one, CLIENT_ID stays empty and the page offers the plain way:
// users can configure their own publishable key in the browser, never a secret.
export const SITE = 'https://www.tone3000.com';
export const API = SITE + '/api/v1';
/** Optional publishable client ID for a registered site. A personal key can also be entered in the UI. */
export const CLIENT_ID = '';
export const CLIENT_KEY = 'frost-tone3000-client-id';
export function validClientId(value) {
  const key = String(value || '').trim();
  return /^t3k_pub_[A-Za-z0-9_-]{8,160}$/.test(key);
}
export function clientId(storage = globalThis.localStorage) {
  if (validClientId(CLIENT_ID)) return CLIENT_ID;
  try { const key = storage?.getItem?.(CLIENT_KEY); if (validClientId(key)) return key.trim(); } catch {}
  return CLIENT_ID;
}
export function saveClientId(key, storage = globalThis.localStorage) {
  if (validClientId(CLIENT_ID)) throw new Error('This deployment already has a registered TONE3000 application.');
  if (!validClientId(key)) throw new Error('Enter the publishable client ID, not a secret key.');
  storage?.setItem?.(CLIENT_KEY, key.trim());
  return key.trim();
}
export function clearClientId(storage = globalThis.localStorage) { storage?.removeItem?.(CLIENT_KEY); }

/** Where a local relay (tools/tone3000_proxy.py) is set, if TONE3000's API does not answer this site from the browser. */
export const PROXY_KEY = 'frost-tone3000-proxy';
/** NAM sizes in the order Frost prefers them: A2 "lite" converts fastest and fits the pedal best. */
export const SIZES = ['lite', 'standard', 'feather', 'nano', 'custom'];

export function base64url(bytes) {
  let s = ''; for (const b of bytes) s += String.fromCharCode(b);
  return btoa(s).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
}
/** A PKCE pair: a random 43..128-character verifier and its S256 challenge. */
export async function pkcePair(c = globalThis.crypto) {
  const verifier = base64url(c.getRandomValues(new Uint8Array(48)));
  const challenge = base64url(new Uint8Array(await c.subtle.digest('SHA-256', new TextEncoder().encode(verifier))));
  return { verifier, challenge };
}
/** TONE3000's authorize URL for picking one tone. kind 'amps': NAM captures; 'cabs': IRs. */
export function authorizeUrl({ clientId, redirectUri, challenge, state, kind, flow = 'select' }) {
  const q = new URLSearchParams({ client_id: clientId, redirect_uri: redirectUri, response_type: 'code', code_challenge: challenge,
    code_challenge_method: 'S256', state });
  if (flow === 'auth') { q.set('menubar','true'); return `${API}/oauth/authorize?${q}`; }
  q.set('prompt','select_tone');
  if (kind === 'cabs') { q.set('format', 'ir'); q.set('gears','cab'); } else if (kind === 'amps') { q.set('format', 'nam'); q.set('architecture', '2'); }
  q.set('menubar', 'true'); q.set('preview', 'true');
  return `${API}/oauth/authorize?${q}`;
}
/** What TONE3000 put on the redirect: { code, state, toneId, canceled, error }. */
export function parseCallback(search) {
  const q = new URLSearchParams(search);
  return { code: q.get('code'), state: q.get('state'), toneId: q.get('tone_id'), canceled: q.get('canceled') === 'true', error: q.get('error') };
}
/** The API base: TONE3000 itself, or a local relay the user set up (an http://127.0.0.1 or http://localhost address only). */
export function apiBase(storage = globalThis.localStorage) {
  const p = storage?.getItem?.(PROXY_KEY);
  return p && /^http:\/\/(127\.0\.0\.1|localhost)(:\d+)?\/?$/.test(p) ? p.replace(/\/$/, '') + '/api/v1' : API;
}
/** Exchange the one-time code for a token (PKCE: no secret). */
export async function exchangeCode({ code, verifier, redirectUri, clientId = CLIENT_ID, base = API, fetchFn = fetch }) {
  const r = await fetchFn(`${base}/oauth/token`, { method: 'POST', headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
    body: new URLSearchParams({ grant_type: 'authorization_code', code, code_verifier: verifier, redirect_uri: redirectUri, client_id: clientId }) });
  if (!r.ok) throw new Error(`TONE3000 refused the sign-in (${r.status}).`);
  const j = await r.json(); if (!j.access_token) throw new Error('TONE3000 sent no access token.');
  return j.access_token;
}
async function getJson(url, token, fetchFn, signal) {
  const r = await fetchFn(url, { headers: { Authorization: `Bearer ${token}` }, signal });
  if (!r.ok) { const e = new Error(r.status === 401 ? 'Your TONE3000 session expired. Sign in again.' : r.status === 429 ? 'TONE3000 is limiting requests. Try again in a moment.' : `TONE3000 answered ${r.status}.`); e.status = r.status; throw e; }
  return r.json();
}
// Use the documented bounded library endpoints. Full-catalog search is handled by Select OAuth.
export async function userProfile({ token, base = API, fetchFn = fetch, signal }) {
  return getJson(`${base}/user`, token, fetchFn, signal);
}
export async function libraryTones({ section, kind, page = 1, query = '', token, base = API, fetchFn = fetch, signal }) {
  if (!['favorited','created','downloaded','trending','latest'].includes(section)) throw new Error('Unknown tone library.');
  const bounded = ['trending','latest'].includes(section), q = new URLSearchParams();
  if (kind === 'cabs' && section !== 'latest') q.set('gear','cab');
  if (!bounded) { q.set('page', String(page)); q.set('page_size','20'); if (query.trim()) q.set('query',query.trim()); }
  const list = await getJson(`${base}/tones/${section}${q.size ? '?' + q : ''}`, token, fetchFn, signal);
  const data = Array.isArray(list?.data) ? list.data : [];
  return { tones: data.filter(t => toneMatches(t,kind)), more: !bounded && Number(list?.total_pages) > page };
}
export function filterDisplayedTones(tones, query) {
  const words=String(query || '').trim().toLowerCase().split(/\s+/).filter(Boolean);
  if(!words.length) return tones;
  return tones.filter(t=>{
    const text=[t.title,t.gear,t.format,t.user?.username,t.creator?.username,t.description].filter(Boolean).join(' ').toLowerCase();
    return words.every(word=>text.includes(word));
  });
}
export function toneMatches(tone,kind) {
  return kind === 'cabs' ? tone?.format === 'ir' && (tone.gear == null || tone.gear === 'cab') : tone?.format === 'nam' && (tone.a2_models_count == null || tone.a2_models_count > 0);
}
/** The tone and its available file variants, with explicit pagination. */
export async function toneFiles({ toneId, token, base = API, fetchFn = fetch, signal, page = 1, kind = 'amps' }) {
  if (!/^\d+$/.test(String(toneId))) throw new Error('Invalid TONE3000 tone.');
  const id = encodeURIComponent(toneId), q = new URLSearchParams({tone_id:id, page:String(page), page_size:'300'});
  if (kind === 'amps') q.set('architecture','2');
  const tone = await getJson(`${base}/tones/${id}`, token, fetchFn, signal);
  if (!toneMatches(tone,kind)) throw new Error(kind === 'cabs' ? 'This is not a cabinet IR tone.' : 'This is not a compatible NAM A2 tone.');
  const list = await getJson(`${base}/models?${q}`, token, fetchFn, signal);
  return { tone, models: Array.isArray(list?.data) ? list.data : [], more: Number(list?.total_pages) > page };
}
/** The files Frost can use, best first: for AMP models only NAM A2 captures (lite first); for cabinets every IR. */
export function usable(models, kind) {
  const rank = m => { const k = SIZES.indexOf(String(m.size ?? '').toLowerCase()); return k < 0 ? SIZES.length : k; };
  if (kind === 'cabs') return models.filter(m => m.model_url && m.architecture_version == null);   // the picker only offers IR tones for cabinets
  return models.filter(m => m.model_url && String(m.architecture_version ?? '') === '2').sort((a, b) => rank(a) - rank(b));
}
/** A file name for a TONE3000 model, with the extension Frost's import goes by. */
export function fileName(m, tone, kind) {
  const base = String(m.name || tone?.title || tone?.name || 'tone3000').replace(/[^\w .+-]+/g, ' ').replace(/ +/g, ' ').trim().slice(0, 40) || 'tone3000';
  return base + (kind === 'cabs' ? '.wav' : '.nam');
}
/** The local relay's root (http://127.0.0.1:PORT), or '' when the page talks to TONE3000 directly. */
export function relayRoot(storage = globalThis.localStorage) { const b = apiBase(storage); return b === API ? '' : b.replace(/\/api\/v1$/, ''); }
// Never send a bearer credential to an untrusted host, even if it appeared in model metadata.
export function trustedModelUrl(raw) {
  const u = new URL(raw);
  if (u.protocol !== 'https:' || u.username || u.password || u.port ||
      !(u.hostname === 'tone3000.com' || u.hostname.endsWith('.tone3000.com'))) throw new Error('Unrecognized TONE3000 file address.');
  return u.href;
}
export const MAX_MODEL_BYTES = 20_000_000;
/** Fetch a selected model into memory. No browser download or pedal write is triggered. */
export async function download({ model, token, relay = '', fetchFn = fetch, signal }) {
  const source = trustedModelUrl(model.model_url);
  if (relay && !/^http:\/\/(127\.0\.0\.1|localhost)(:\d+)?$/.test(relay)) throw new Error('Invalid local relay.');
  const url = relay ? `${relay}/fetch?url=${encodeURIComponent(source)}` : source;
  const r = await fetchFn(url, { headers: { Authorization: `Bearer ${token}` }, signal, cache: 'no-store' });
  if (!r.ok) { const e=new Error(r.status===401?'Your TONE3000 session expired. Sign in again.':`TONE3000 download failed (${r.status}).`); e.status=r.status; throw e; }
  if (Number(r.headers?.get?.('content-length')) > MAX_MODEL_BYTES) throw new Error('The selected file is too large.');
  if (r.body?.getReader) {
    const reader = r.body.getReader(), chunks = []; let total = 0;
    try { for (;;) { const {done,value} = await reader.read(); if (done) break; total += value.byteLength; if (total > MAX_MODEL_BYTES) { await reader.cancel(); throw new Error('The selected file is too large.'); } chunks.push(value); } }
    finally { reader.releaseLock(); }
    const bytes = new Uint8Array(total); let offset = 0;
    for (const chunk of chunks) { bytes.set(chunk,offset); offset += chunk.byteLength; }
    return bytes;
  }
  const bytes = new Uint8Array(await r.arrayBuffer());
  if (bytes.byteLength > MAX_MODEL_BYTES) throw new Error('The selected file is too large.');
  return bytes;
}
/** The creator credit TONE3000 asks apps to show. */
export function credit(tone) {
  const who = tone?.user?.username || tone?.creator?.username || tone?.username;
  return who ? `by ${who} on TONE3000` : 'from TONE3000';
}
