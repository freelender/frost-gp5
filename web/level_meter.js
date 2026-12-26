// Input and output level meters on the Live board: the DSP's own peak meters (firmware/dsp/firmware.h
// frost_meter_read), read through the platform's DSP bridge (7E 03 stages a DSP frame, 7E 04 sends it and
// returns the DSP's reply). Version 2 of the input (0x7f36) and output (0x7f35) reads gives the peak since the
// previous version-2 read, so each poll shows the loudest moment since the last one. A firmware without it
// answers "bad version": the meters then say so and stop asking. Read-only: nothing is written to the pedal.
// Each read is one DSP command (like one step of the VOL knob), a few per second at most and only over USB.
// The DSP measures the input before GLOBAL SETTINGS -> AUDIO -> INPUT (the input gain). The gain it plays with is read too
// (0x7f4a GET, firmware/protocol/global_wire.h) and added, so IN shows the level into the effects and follows that setting.
// Red still comes from the measured level: a clipped input stays clipped at any gain.
export const INPUT = 0x7f36, OUTPUT = 0x7f35, GLOBAL = 0x7f4a;
const BAD_VERSION = 3, FLOOR = -60, GAIN_EVERY = 1000;
/** From where a lane is red. The output clips past full scale. A clipping input can only reach the converter's end: the
 *  positive end is a hair under 1 (0x7fffff00 of 2^31), so the last 0.1 dB counts. */
const CLIP_DB = { [INPUT]: -0.1, [OUTPUT]: 0 };
const le32 = x => [x & 255, (x >>> 8) & 255, (x >>> 16) & 255, (x >>> 24) & 255];
const u32 = (b, o) => (b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | (b[o + 3] << 24)) >>> 0;

/** The 12-byte DSP request: command, length 12, version 2, token. */
export const meterRequest = (cmd, token) => [cmd & 255, cmd >> 8, 12, 0, ...le32(2), ...le32(token)];
/**
 * A 48-byte DSP reply as { peak } with full scale = 1 (the output can pass it: the chain's float runs to 16),
 * { old: true } for a firmware without windowed reads, or null for anything else (lost, mismatched, refused).
 */
export function decodeMeter(cmd, data, token) {
  if (!data || data.length !== 48 || (data[0] | (data[1] << 8)) !== cmd || data[2] !== 48 || data[3] || u32(data, 8) !== token) return null;
  const version = u32(data, 4), status = u32(data, 12);
  if (status === BAD_VERSION) return { old: true };
  if (status || version !== 2) return null;
  if (cmd === INPUT) return { peak: u32(data, 28) / 2147483648 };   // absolute Q31 peak (INT32_MIN = 2^31)
  const f = new DataView(Uint8Array.from(data.slice(20, 24)).buffer).getFloat32(0, true);
  return Number.isFinite(f) && f >= 0 && f <= 16 ? { peak: f } : null;
}
/** The 28-byte request for the global audio settings: version 1, token, GET (0), nothing to set. */
export const gainRequest = token => [GLOBAL & 255, GLOBAL >> 8, 28, 0, ...le32(1), ...le32(token), ...Array(16).fill(0)];
/** Its 32-byte reply -> the input gain in dB, or null for anything else. */
export function decodeGain(data, token) {
  if (!data || data.length !== 32 || (data[0] | (data[1] << 8)) !== GLOBAL || data[2] !== 32 || data[3]) return null;
  if (u32(data, 4) !== 1 || u32(data, 8) !== token || u32(data, 12)) return null;
  const tenths = u32(data, 16) | 0;
  return Math.abs(tenths) <= 200 ? tenths / 10 : null;
}
/** dBFS of a linear peak, -Infinity for silence. */
export const toDb = peak => peak > 0 ? 20 * Math.log10(peak) : -Infinity;
/** "-18 dB", "-∞" under the floor, "+2 dB" over full scale. */
export const dbText = db => db <= FLOOR ? '-∞' : `${db > 0 ? '+' : ''}${Math.round(db)} dB`;
/** Bar fill 0..1 over FLOOR..0 dBFS. */
export const fill = db => Math.max(0, Math.min(1, (db - FLOOR) / -FLOOR));

/** One DSP request through the bridge -> the DSP's reply, or null. ask = MidiPedal.ask. */
async function askDsp(ask, request) {
  const staged = await ask([0x7e, 0x03, 0, 0, ...request]);
  if (!staged || staged[1] !== 0x03 || staged[2] !== 1) return null;
  const r = await ask([0x7e, 0x04, request.length, 0, 30]);   // send the bytes, wait up to 300 ms for the DSP
  if (!r || r[1] !== 0x04 || r.length < 4 || r.length < 4 + r[3]) return null;
  return r.slice(4, 4 + r[3]);
}
/** One windowed read: { peak }, { old: true } or null. */
export const readMeter = async (ask, cmd, token) => decodeMeter(cmd, await askDsp(ask, meterRequest(cmd, token)), token);
/** The input gain in dB the DSP plays with now, or null. */
export const readGain = async (ask, token) => decodeGain(await askDsp(ask, gainRequest(token)), token);

/**
 * The two meters in the board's title line. start(ask, ready) polls while ready() is true (no transfer
 * running, page visible); stop() ends it. Peaks hold 1.5 s, the bar falls 24 dB a second (PPM-like).
 */
export class LevelMeters {
  constructor(host, { interval = 250, now = () => performance.now(), wait = ms => new Promise(r => setTimeout(r, ms)), onInput = null } = {}) {
    this.host = host; this.interval = interval; this.now = now; this.wait = wait; this.run = 0; this.token = 1;
    this.lanes = {}; this.inGain = 0;
    if (host) {
      host.textContent = '';
      for (const [cmd, name] of [[INPUT, 'In'], [OUTPUT, 'Out']]) {
        const box = document.createElement('div'), label = document.createElement('span'), bar = document.createElement('span'), level = document.createElement('i'), hold = document.createElement('b'), value = document.createElement('span');
        box.className = 'lvlmeter'; label.className = 'lvlname'; bar.className = 'lvlbar'; value.className = 'lvlvalue';
        label.textContent = name; value.textContent = '—'; bar.append(level, hold); box.append(label, bar, value);
        box.title = cmd === INPUT ? 'Input level into the effects, after INPUT GAIN, peak in dB below full scale. Amber: loud. Red: the signal clips before the gain, so turn the guitar or microphone down. Click for the input settings.' : 'Output level: what reaches the GP-5 outputs, after VOL, peak in dB below full scale; red at full scale, where the output clips';
        if (cmd === INPUT) {
          this.gain = document.createElement('span'); this.gain.className = 'lvlgain'; this.gain.hidden = true; box.append(this.gain);
          if (onInput) {   // the input panel explains the meter and shows the gain, also where there is no tooltip
            box.tabIndex = 0; box.setAttribute('role', 'button'); box.onclick = onInput;
            box.onkeydown = e => { if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); onInput(); } };
          }
        }
        host.append(box);
        this.lanes[cmd] = { box, level, hold, value, db: -Infinity, peak: -Infinity, peakAt: 0, at: 0 };
      }
    }
  }
  /** Show one reading: the bar falls slowly from a louder one, the peak tick holds. */
  show(cmd, peak) {
    const l = this.lanes[cmd]; if (!l) return;
    const t = this.now(), db = toDb(peak), fallen = l.db - 24 * (t - l.at) / 1000;
    l.db = Math.max(db, fallen); l.at = t;
    if (db >= l.peak || t - l.peakAt > 1500) { l.peak = db; l.peakAt = t; }
    this.draw(cmd);
  }
  /** Draw a lane: the levels are kept as measured, IN is shown with the input gain added. */
  draw(cmd) {
    const l = this.lanes[cmd], add = cmd === INPUT ? this.inGain : 0, peak = l.peak + add, clip = l.peak >= CLIP_DB[cmd];
    l.level.style.width = `${(fill(l.db + add) * 100).toFixed(1)}%`;
    l.hold.style.left = `${(fill(peak) * 100).toFixed(1)}%`;
    l.hold.hidden = peak <= FLOOR;
    l.value.textContent = dbText(peak);
    l.box.classList.toggle('clip', clip);
    l.box.classList.toggle('hot', !clip && peak >= -6);
  }
  /** The input gain, added to IN and shown beside it; nothing at 0 dB or when it is not known. */
  showGain(db) {
    if (!this.gain) return;
    if (this.inGain !== (db || 0)) { this.inGain = db || 0; this.draw(INPUT); }
    this.gain.hidden = !db; this.gain.textContent = db ? `GAIN ${db > 0 ? '+' : ''}${db} dB` : '';
  }
  /** No reading: dashes (the pedal did not answer) or the firmware's own limit. */
  blank(text, why) {
    this.showGain(null);
    for (const l of Object.values(this.lanes)) {
      l.db = l.peak = -Infinity; l.level.style.width = '0%'; l.hold.hidden = true; l.value.textContent = text;
      l.box.classList.remove('clip', 'hot'); if (why) l.box.title = why;
    }
  }
  start(ask, ready = () => true) {
    const run = ++this.run;
    if (this.host) this.host.hidden = false;
    (async () => {
      let misses = 0, gainAt = -Infinity;
      while (run === this.run) {
        if (ready()) {
          let old = false, any = false;
          for (const cmd of [INPUT, OUTPUT]) {
            if (run !== this.run || !ready()) break;
            this.token = this.token % 0xfffffff0 + 1;
            let r = null; const read = this.inflight = readMeter(ask, cmd, this.token).catch(() => null);
            try { r = await read; } finally { if (this.inflight === read) this.inflight = null; }
            if (run !== this.run) return;
            if (r?.old) { old = true; break; }
            if (r) { any = true; this.show(cmd, r.peak); }
          }
          if (old) { this.blank('n/a', 'Level meters need a newer Frost firmware (windowed input and output peaks).'); return; }
          misses = any ? 0 : misses + 1;
          if (misses === 3) this.blank('—');
          // now and then the input gain: it can be changed on the pedal at any time
          if (any && this.now() - gainAt >= GAIN_EVERY && run === this.run && ready()) {
            gainAt = this.now(); this.token = this.token % 0xfffffff0 + 1;
            const read = this.inflight = readGain(ask, this.token).catch(() => null);
            let db = null; try { db = await read; } finally { if (this.inflight === read) this.inflight = null; }
            if (run !== this.run) return;
            if (db !== null) this.showGain(db);
          }
        }
        await this.wait(this.interval);
      }
    })();
  }
  /** Settles when a read already in flight is over (before a transfer that must not overlap it). */
  settle() { return this.inflight || Promise.resolve(); }
  stop() { this.run++; this.blank('—'); if (this.host) this.host.hidden = true; }
}
