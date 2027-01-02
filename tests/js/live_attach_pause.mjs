// A Bluetooth link lost while its storage was read leaves LiveView paused: the next attach starts unpaused.
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
globalThis.fetch = async url => {
  const text = await readFile(new URL('../../web/' + String(url).replace(/\?.*/, '').split('/').pop(), import.meta.url), 'utf8');
  return { ok: true, json: async () => JSON.parse(text), text: async () => text };
};
const { LiveView } = await import('../../web/live.js');
const view = Object.create(LiveView.prototype);
Object.assign(view, { ui: {}, paused: true, clearHistory() {} });
assert.equal(await view.attach(async () => null), false);   // this pedal does not answer: enough to see the flag
assert.equal(view.paused, false);
console.log('LiveView attach: a pause left by a lost link is cleared.');
