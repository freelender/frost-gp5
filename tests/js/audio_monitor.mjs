import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

// This is an actionable status, not the optional help copy that Flat skins
// visually hide on narrow screens.
const html = readFileSync(new URL('../../web/index.html', import.meta.url), 'utf8');
const statusTag = html.match(/<span[^>]*\bdata-monitor-status\b[^>]*>/)?.[0];
assert.ok(statusTag, 'monitor status exists');
assert.equal(statusTag.match(/class="([^"]+)"/)?.[1], 'audio-monitor-status');
assert.match(statusTag, /role="status"/);
import { AudioMonitor, monitorOutput, computerOutputs } from '../../web/audio_monitor.js';
const inDev = { kind: 'audioinput', deviceId: 'gp5', label: 'GP-5 Open FW' };
const mic = { kind: 'audioinput', deviceId: 'mic', label: 'Internal microphone' };
const gpOut = { kind: 'audiooutput', deviceId: 'pedal-out', label: 'GP-5 Open FW' };
const speakers = { kind: 'audiooutput', deviceId: 'speakers', label: 'Mac speakers' };
const phones = { kind: 'audiooutput', deviceId: 'phones', label: 'Headphones' };
const defaultPedal = { kind: 'audiooutput', deviceId: 'default', label: 'Default - GP-5 Open FW' };
const defaultMac = { kind: 'audiooutput', deviceId: 'default', label: 'Default - Mac speakers' };
const list = [mic, inDev, gpOut, speakers, phones, defaultPedal];
assert.equal(monitorOutput(list).deviceId, 'speakers');
assert.equal(monitorOutput(list, 'phones').deviceId, 'phones');
assert.equal(monitorOutput([...list.filter(d => d !== defaultPedal), defaultMac]).deviceId, 'speakers');
const defaultPhones = { kind: 'audiooutput', deviceId: 'default', label: 'Default - Headphones', groupId: 'phones-group' };
const groupedPhones = { ...phones, groupId: 'phones-group' };
assert.equal(monitorOutput([inDev, speakers, groupedPhones, defaultPhones]).deviceId, 'phones');
assert.deepEqual(computerOutputs(list), [speakers, phones]);
assert.equal(monitorOutput([gpOut, defaultPedal]), null);
const streams = [], contexts = [];
function stream(id) {
  const track = { readyState: 'live', stopped: 0, getSettings: () => ({ sampleRate: 48000, deviceId: id }), stop() { this.stopped++; }, addEventListener(name, fn) { this[name] = fn; } };
  const result = { track, getTracks: () => [track], getAudioTracks: () => [track] };
  streams.push(result); return result;
}
class Context {
  constructor(config) { this.config = config; this.state = 'suspended'; this.currentTime = 0; this.destination = {}; this.closed = false; contexts.push(this); }
  async setSinkId(id) { if (id === 'fail') throw new Error('bad output'); this.sinkId = id; }
  createGain() { return this.gain = { gain: { value: 1, setTargetAtTime(v) { this.value = v; }, cancelScheduledValues() {}, setValueAtTime(v) { this.value = v; } }, connect: dest => { this.connected = dest; }, disconnect: () => { this.disconnected = true; } }; }
  createMediaStreamSource(s) { this.stream = s; return { connect: dest => { this.sourceDestination = dest; }, disconnect: () => { this.sourceDisconnected = true; } }; }
  async resume() { this.state = 'running'; }
  async close() { this.closed = true; this.state = 'closed'; }
}
let devices = list, requests = [], callback, get = async opts => stream(opts.audio.deviceId?.exact || 'mic');
const media = { enumerateDevices: async () => devices, getUserMedia: async opts => { requests.push(opts); return get(opts); }, addEventListener: (name, cb) => { callback = cb; } };
const m = new AudioMonitor({ media, Context });
await m.start();
assert.equal(m.active, true);
assert.deepEqual(requests[0], { audio: { echoCancellation: false, noiseSuppression: false, autoGainControl: false, channelCount: 2, deviceId: { exact: 'gp5' } } });
const c = contexts.at(-1);
assert.equal(c.config.latencyHint, 'interactive'); assert.equal(c.config.sampleRate, 48000);
assert.equal(c.sinkId, 'speakers'); assert.equal(c.stream.track.getSettings().deviceId, 'gp5');
assert.equal(c.sourceDestination, c.gain); assert.equal(c.connected, c.destination);
assert.equal(c.gain.gain.value, .25);
m.setVolume(63); assert.equal(c.gain.gain.value, .63);
await m.selectOutput('pedal-out'); assert.equal(c.sinkId, 'speakers');
await m.selectOutput('phones'); assert.equal(c.sinkId, 'phones'); assert.equal(c.gain.gain.value, .63);
devices = list.filter(d => d !== phones);
await callback();
assert.equal(m.active, false); assert.equal(c.closed, true); assert.equal(c.stream.track.stopped, 1);
devices = list; await m.start(); m.session.stream.track.ended(); assert.equal(m.active, false);
devices = [mic, speakers]; requests = []; await m.start();
assert.equal(requests.length, 0); assert.match(m.message, /not found/);
devices = [{ kind: 'audioinput', deviceId: 'hidden', label: '' }, speakers];
requests = []; get = async opts => { if (!opts.audio.deviceId) { devices = list; return stream('mic'); } return stream(opts.audio.deviceId.exact); };
await m.start(); assert.equal(m.active, true); assert.equal(requests.length, 2); assert.equal(streams.at(-2).track.stopped, 1); m.stop();
devices = list; get = async () => stream('mic'); await m.start(); assert.equal(m.active, false); assert.equal(streams.at(-1).track.stopped, 1); assert.match(m.message, /changed/);
get = async () => { throw Object.assign(new Error('denied'), { name: 'NotAllowedError' }); }; await m.start(); assert.match(m.message, /blocked the audio input/);
let resolve; get = () => new Promise(r => { resolve = r; }); const later = m.start();
await Promise.resolve(); await Promise.resolve(); m.stop(); const orphan = stream('gp5'); resolve(orphan); await later; assert.equal(orphan.track.stopped, 1); assert.equal(m.active, false);
get = async opts => stream(opts.audio.deviceId.exact); devices = [inDev, gpOut, defaultPedal]; await m.start(); assert.equal(m.active, false); assert.match(m.message, /No computer/);
devices = [inDev, speakers, {kind:'audiooutput',deviceId:'fail',label:'Failed headphones'}]; await m.start(); await m.selectOutput('fail'); assert.equal(m.active, false); assert.equal(contexts.at(-1).closed, true);
// A change behind the default alias must not continue through speakers.
const aliasOnlyPhones = { ...defaultPhones, label: 'Default - USB headset' };
const aliasList = [inDev, speakers, gpOut, aliasOnlyPhones];
devices = aliasList; m.preferred = '';
await m.start(); assert.equal(m.session.output, 'default');
const aliasContext = contexts.at(-1);
devices = [inDev, speakers, gpOut, defaultMac]; await callback();
assert.equal(m.active, false); assert.equal(aliasContext.closed, true);
// Prefer the physical default USB headset, so unplugging cannot silently
// redirect the context to the default computer speakers.
devices = [inDev, speakers, gpOut, groupedPhones, defaultPhones]; m.preferred = '';
await m.start(); assert.equal(m.session.output, 'phones');
const physical = contexts.at(-1);
assert.equal(physical.sinkId, 'phones');
devices = [inDev, speakers, gpOut, defaultMac]; await callback();
assert.equal(m.active, false); assert.equal(physical.closed, true);
// Explicitly choosing the default alias also pins the physical device.
devices = [inDev, speakers, groupedPhones, defaultPhones]; m.preferred = 'speakers';
await m.start(); await m.selectOutput('default');
assert.equal(m.session.output, 'phones'); assert.equal(contexts.at(-1).sinkId, 'phones'); m.stop();
// Even without AudioContext.setSinkId, a system output change stops.
class DefaultContext extends Context {}
DefaultContext.prototype.setSinkId = undefined;
const fallback = new AudioMonitor({ media, Context: DefaultContext });
devices = [inDev, speakers, groupedPhones, defaultPhones];
await fallback.start(); assert.equal(fallback.active, true);
devices = [inDev, speakers, defaultMac]; await callback();
assert.equal(fallback.active, false); assert.equal(contexts.at(-1).closed, true);
console.log('Audio monitor: exact GP-5 input, no fallback, speaker routing, volume, cancellation, permission and device loss.');
