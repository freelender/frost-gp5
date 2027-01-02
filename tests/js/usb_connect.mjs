// web/pedal.js MidiPedal.connect against a fake Web MIDI: the GP-5 ports are opened before use, and a port
// another program holds (Windows lets one program at a time have a MIDI port) gets its own message.
import assert from 'node:assert/strict';
import { MidiPedal, PORT_BUSY, buildSysex, parseSysex } from '../../web/pedal.js';

function port(name, id, { busy = false } = {}) {
  return { name, id, state: 'connected', opened: 0, async open() { if (busy) { const e = new Error('Port is not available'); e.name = 'InvalidAccessError'; throw e; } this.opened++; return this; }, send() {} };
}
function midi(outs, ins) {
  const access = { outputs: new Map(outs.map(p => [p.id, p])), inputs: new Map(ins.map(p => [p.id, p])), onstatechange: null };
  Object.defineProperty(globalThis, 'navigator', { value: { requestMIDIAccess: async () => access }, configurable: true });
  return access;
}

{ // the Frost port is picked and both sides are opened
  const out = port('GP-5 Open FW', 'o1'), inp = port('GP-5 Open FW', 'i1');
  const access = midi([port('Other synth', 'o0'), out], [inp]);
  const p = await MidiPedal.connect();
  assert.equal(p.out, out); assert.equal(p.inp, inp); assert.equal(out.opened, 1); assert.equal(inp.opened, 1);
  let lost = 0; p.onlost = () => lost++;
  access.onstatechange({ port: { id: 'o0', state: 'disconnected' } }); assert.equal(lost, 0, 'another device going away is not the pedal');
  access.onstatechange({ port: { id: 'i1', state: 'disconnected' } }); assert.equal(lost, 1);
  p.close();
}
{ // a port held by another program: said so, instead of "the pedal did not answer"
  midi([port('GP-5 Open FW', 'o1', { busy: true })], [port('GP-5 Open FW', 'i1')]);
  await assert.rejects(MidiPedal.connect(), e => e.message === PORT_BUSY);
}
{ // no GP-5 at all: the old message
  midi([port('Other synth', 'o0')], []);
  await assert.rejects(MidiPedal.connect(), /No GP-5 found on USB/);
}
{ // probe: firmware that does not know a question stays silent; the next question's answer says so, with no timeout
  const out = port('GP-5 Open FW', 'o1'), inp = port('GP-5 Open FW', 'i1'); midi([out], [inp]);
  const p = await MidiPedal.connect(); let knows = true, drop = 0, asked = [];
  out.send = m => { const q = parseSysex(Uint8Array.from(m)); asked.push(q[1]);
    if (q[1] === 0x25 && (!knows || drop-- > 0)) return;
    setTimeout(() => inp.onmidimessage({ data: Uint8Array.from(buildSysex([q[0], q[1], 1])) }), 2); };
  assert.deepEqual([...await p.probe([0x7e, 0x25])], [0x7e, 0x25, 1]); assert.deepEqual(asked, [0x25, 0x1c]);
  drop = 1; asked = []; assert.ok(await p.probe([0x7e, 0x25]), 'one lost reply'); assert.equal(asked.length, 4);
  knows = false; const t = Date.now(); assert.equal(await p.probe([0x7e, 0x25]), null); assert.ok(Date.now() - t < 700, 'no timeout waited for');
  p.close();
}
console.log('USB connect: ports opened first, a busy port named as such (host mocks).');
