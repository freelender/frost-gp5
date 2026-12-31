// The page follows the pedal: merged GAIN / HLPF, or the separate GAIN, BOOST, HPF and LPF of an earlier Frost (web/gain_filters.js).
import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import { eqSuiteOf, fitSwitch, hasEqSuite, isOld, oldPair, playedBlock, storedOtherwise, storedValues, useEqSuite, useOldPairs, wholeCatalog } from '../../web/gain_filters.js?v=1.21.24';
import { storedValuesToHuman } from '../../web/stored_units.js?v=1.21.24';
const read = async () => JSON.parse(await fs.readFile(new URL('../../web/effects.json', import.meta.url), 'utf8'));
const cat = await read(), fresh = await read();

assert.equal(cat.effects[0].params[0].unit, 'DB'); assert.equal(cat.effects[37].short, 'HLPF');
assert.ok(!cat.picker.flat().includes(38) && !cat.picker.flat().includes(57));
// what a block's answer says
assert.equal(oldPair(0, 1), true); assert.equal(oldPair(0, 2), false); assert.equal(oldPair(37, 3), true); assert.equal(oldPair(37, 6), false);
assert.equal(oldPair(38, 3), true); assert.equal(oldPair(57, 2), true); assert.equal(oldPair(9, 3), null);
// an earlier pedal: GAIN is 0..100 again, the four effects are offered, and back
assert.equal(useOldPairs(cat, null), false); assert.equal(useOldPairs(cat, false), false);
assert.equal(useOldPairs(cat, true), true); assert.equal(useOldPairs(cat, true), false); assert.ok(isOld(cat));
assert.deepEqual([cat.effects[0].params.length, cat.effects[0].params[0].max, cat.effects[37].params.length], [1, 100, 3]);
for (const t of [0, 37, 38, 57]) assert.equal(cat.picker.flat().filter(x => x === t).length, 1, `type ${t} offered once`);
assert.equal(useOldPairs(cat, false), true); assert.deepEqual(cat, fresh);
// blocks of earlier presets, as the pedal with the merged effects plays them
const human = (t, v) => { const b = playedBlock(t, v); return [b.type, ...storedValuesToHuman(b.type, b.values)]; };
assert.deepEqual(human(0, [1]), [0, 0, 0]); assert.deepEqual(human(0, [2]), [0, 60, 0]); assert.deepEqual(human(0, [0]), [0, -240, 0]);
assert.deepEqual(human(0, [-6, 1]), [0, -60, 1]); assert.deepEqual(human(57, [6, 1]), [0, 60, 1]);
assert.deepEqual(human(37, [120, 0.71, 1]), [37, 120, 71, 18000, 71, 1, 1]);
assert.deepEqual(human(38, [5000, 1, 1]), [37, 20, 71, 5000, 100, 0, 1]);
assert.deepEqual(human(9, [10, 20, 30]), [9, 10, 20, 30]);
// BREAK and MOUSE: the switch shows only on a pedal that has it, and comes back for the next one
for (const t of [12, 15]) {
  assert.equal(cat.effects[t].params.length, 5); assert.equal(fitSwitch(cat, t, 5), false);
  assert.equal(fitSwitch(cat, t, 3), true); assert.equal(fitSwitch(cat, t, 3), false); assert.equal(cat.effects[t].params.length, 3);
  assert.equal(fitSwitch(cat, t, 0), false); assert.equal(fitSwitch(cat, t, 2), false);
  assert.equal(fitSwitch(cat, t, 4), true); assert.equal(cat.effects[t].params.length, 4); assert.ok(cat.effects[t].params[3].labels);
}
// INSTR (GTR / BASS): hidden on a pedal whose blocks answer without it, back for the next one
assert.equal(fitSwitch(cat, 9, 4), true); assert.equal(cat.effects[9].params.length, 4); assert.equal(fitSwitch(cat, 9, 5), true);
assert.equal(cat.effects[9].params.at(-1).name, 'INSTR'); assert.equal(fitSwitch(cat, 88, 5), true); assert.equal(cat.effects[88].params.length, 5);
wholeCatalog(cat); assert.deepEqual(cat, fresh); assert.equal(fitSwitch(cat, 9, 3), false); assert.equal(fitSwitch(cat, 1, 0), false);
console.log('gain and filter variants ok');

const graphicAliases = { effects: { 59: {alias: 118} } };
assert.deepEqual(playedBlock(59, [1, 2, 3, 4, 5, -6, 1], graphicAliases), {type: 118, values: [1, -6, 1, 2, 3, 4, 5]});
assert.deepEqual(playedBlock(59, [1], graphicAliases), {type: 118, values: [0, 0, 1, 0, 0, 0, 0]});
assert.deepEqual(playedBlock(116, [1, 2, 3, 4, 5, 6, 7, -8], graphicAliases), {type: 116, values: [1, 2, 3, 4, 5, 6, 7, -8]});

// The equalizers of a 48 kHz pedal up to 0.5.1: its own names, ranges and list, and back for the next pedal
const readNative = async () => JSON.parse(await fs.readFile(new URL('../../web/effects-48k.json', import.meta.url), 'utf8'));
const eqs = await readNative(), eqsFresh = await readNative();
assert.equal(eqSuiteOf(2, 3), false); assert.equal(eqSuiteOf(2, 5), true); assert.equal(eqSuiteOf(118, 7), true); assert.equal(eqSuiteOf(59, 7), null);
assert.ok(hasEqSuite(eqs)); assert.ok(!hasEqSuite(cat)); assert.equal(useEqSuite(cat, false), false); assert.equal(useEqSuite(eqs, null), false);
// Presets keep the bands first, as 0.5.1 saved them; the knobs start with INSTR and LEVEL.
assert.deepEqual(playedBlock(2, [1, 1, 2], eqs), {type: 2, values: [0, 0, 1, 1, 2]});   // an old preset on the new firmware
for (const [t, kept, knobs] of [[2, [3, 4, 5, -6, 1], [1, -6, 3, 4, 5]], [31, [1, 2, 3, 4, 5, 6, 7, 8, 9, -3], [-3, 1, 2, 3, 4, 5, 6, 7, 8, 9]], [116, [1, 2, 3, 4, 5, 6, 7, -8], [-8, 1, 2, 3, 4, 5, 6, 7]]]) {
  assert.deepEqual(playedBlock(t, kept, eqs), {type: t, values: knobs}); assert.deepEqual(storedValues(t, knobs, eqs), kept);
  assert.ok(storedOtherwise(t, eqs)); assert.ok(!storedOtherwise(t, cat)); assert.deepEqual(playedBlock(t, kept, cat).values, kept); assert.deepEqual(storedValues(t, kept, cat), kept);
}
assert.ok(storedOtherwise(59, eqs)); assert.ok(!storedOtherwise(119, eqs)); assert.deepEqual(storedValues(119, [1, 2, 3], eqs), [1, 2, 3]);
assert.equal(useEqSuite(eqs, false), true); assert.equal(useEqSuite(eqs, false), false); assert.ok(!hasEqSuite(eqs));
assert.deepEqual([eqs.effects[2].short, eqs.effects[2].params.map(p => [p.name, p.min, p.max])], ['EQ', [['BASS', 0, 100], ['MID', 0, 100], ['TREBLE', 0, 100]]]);
assert.deepEqual(eqs.effects[37].params.slice(4).map(p => [p.max, p.labels]), [[1, ['12 DB', '24 DB']], [1, ['12 DB', '24 DB']]]);
for (const t of [31, 116]) { assert.equal(eqs.effects[t].params.at(-1).name, 'LEVEL'); assert.notEqual(eqs.effects[t].params[0].name, 'LEVEL'); }
assert.equal(eqs.effects[116].eq_level, 7); assert.deepEqual(playedBlock(31, [1, 2, 3], eqs).values, [1, 2, 3]);
const offered = eqs.picker.flat();
for (const t of [117, 118, 119, 120, 121, 122]) assert.ok(!offered.includes(t), `${t} is not on that pedal`);
for (const t of [2, 31, 37, 59, 116]) assert.equal(offered.filter(x => x === t).length, 1, `${t} offered once`);
assert.deepEqual(playedBlock(59, [1, 2, 3, 4, 5, -6, 1], eqs), {type: 59, values: [1, 2, 3, 4, 5, -6, 1]});
assert.deepEqual(playedBlock(2, [1, 1, 2], eqs), {type: 2, values: [1, 1, 2]});
assert.deepEqual(storedValuesToHuman(2, [1, 0, 2], hasEqSuite(eqs)), [50, 0, 100]);
useOldPairs(eqs, true); assert.equal(wholeCatalog(eqs), true); assert.deepEqual(eqs, eqsFresh);
