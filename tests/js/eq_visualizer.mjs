import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { EqView } from '../../web/eq_visualizer.js';
import { eqModel } from '../../web/eq_models.js';
const catalog = JSON.parse(readFileSync(new URL('../../web/effects-48k.json', import.meta.url)));
const {effects} = catalog;
const models = [2,31,118,117,119,120,121,122].map(id => eqModel(effects[id]));
const eqCategory = catalog.categories.indexOf('EQ');
assert.deepEqual(catalog.picker[eqCategory], [37,122,2,118,119,116,31,120,121,117]);
for (const id of [59,109,116]) assert.ok(effects[id], `preserved upstream ID ${id}`);
for (const [id, frequencies] of [[2,[125,1000,8000]], [118,[80,240,750,2200,6600]],
  [119,[80,170,350,750,1500,3200,6600]], [116,[50,120,400,500,800,4500,10000]]]) {
  const model = eqModel(effects[id]);
  assert.deepEqual(Array.from({length: model.count}, (_, band) => model.point(model.defaults, band).hz), frequencies);
}
const passModel = eqModel(effects[37]);
assert.equal(passModel.point(passModel.defaults, 0).off, false);
assert.equal(passModel.point(passModel.defaults, 1).off, true);
const passValues = [1000, 71, 1000, 71, 0, 0];
assert.ok(Math.abs(passModel.prepare(passValues)(1000) - 40 * Math.log10(.71)) < 1e-10);
assert.ok(passModel.prepare(passValues)(100) < -39 && passModel.prepare(passValues)(10000) < -39);
assert.equal(passModel.prepare([1000,71,1000,71,2,2])(1000), 0);
for (const [slope, order] of [[3,1],[0,2],[4,3],[1,4]]) {
  const values = [1000, 71, 1000, 71, slope, 2];
  const cutoffDb = Math.floor(order / 2) * 20 * Math.log10(.71) - (order % 2) * 10 * Math.log10(2);
  assert.ok(Math.abs(passModel.prepare(values)(1000) - cutoffDb) < 1e-10);
}
const shelfModel = models.at(-1), shelfValues = [...shelfModel.defaults];
shelfValues[2] = 120; shelfValues[5] = -120;
const shelfResponse = shelfModel.prepare(shelfValues);
assert.ok(shelfResponse(20) > 11.9 && shelfResponse(20000) < -11.9);
const lowShelfOff = shelfValues.slice(); lowShelfOff[1] = 0;
assert.equal(shelfModel.point(lowShelfOff, 0).off, true);
assert.ok(Math.abs(shelfModel.prepare(lowShelfOff)(20)) < .01);
assert.equal(eqModel(effects[3]), null);
for (const model of models) {
  const response = model.prepare(model.defaults);
  for (const hz of [20,62.5,250,1000,8000,18000]) assert.ok(Math.abs(response(hz)) < 1e-10, `${model.name} defaults are flat`);
}
for (const id of [2,31,116,118,119]) {
  const model = eqModel(effects[id]);
  for (let band = 0; band < model.count; band++) for (const gain of [-120,120]) {
    const values = [...model.defaults]; values[model.indices(band)[0]] = gain;
    assert.ok(Math.abs(model.prepare(values)(model.point(values,band).hz) - gain / (id === 31 && band === 8 ? 20 : 10)) < .001);
  }
  const level = [...model.defaults]; level[effects[id].eq_level] = 65;
  for (const hz of [20,1000,18000]) assert.ok(Math.abs(model.prepare(level)(hz) - 6.5) < 1e-9);
}
class Element {
  constructor(tag){this.tag=tag;this.children=[];this.attributes={};this.listeners={};this.dataset={};}
  append(...nodes){this.children.push(...nodes);}
  replaceChildren(...nodes){this.children=nodes;}
  setAttribute(k,v){this.attributes[k]=String(v);}
  removeAttribute(k){delete this.attributes[k];}
  getAttribute(k){return this.attributes[k];}
  addEventListener(k,f){this.listeners[k]=f;}
  getBoundingClientRect(){return {width:900,height:300};}
  focus(){} setPointerCapture(){}
}
globalThis.document={createElement:t=>new Element(t),createElementNS:(_,t)=>new Element(t)};
const event = extra=>({button:0,pointerId:1,clientX:300,clientY:120,preventDefault(){},stopPropagation(){},...extra});
const passEdits = [], pass = new EqView({model: passModel, change: edits => passEdits.push(edits)});
const hp = pass.nodes[0];
assert.equal(hp.readout.textContent, '80 Hz');
assert.equal(hp.detailLabel.textContent, 'High Pass · 12 dB/oct · Q 0.71');
assert.equal(hp.node.getAttribute('aria-valuenow'), '80');
hp.node.listeners.keydown(event({key: 'ArrowRight'}));
hp.node.listeners.wheel(event({deltaY: -1}));
hp.node.listeners.keydown(event({key: 'Home'}));
assert.deepEqual(passEdits, [{0: 90}, {4: 4}, {4: 2}]);
pass.draw();
assert.equal(hp.node.getAttribute('data-off'), 'true');
pass.destroy();
const selectionEdits = [];
const selection = new EqView({model: models[1], change: edits => selectionEdits.push(edits)});
const first = selection.nodes[0], second = selection.nodes[1];
first.node.listeners.pointerdown(event());
first.node.listeners.pointerup(event());
assert.equal(first.node.getAttribute('data-selected'), 'true');
selection.update(selection.defaults.map((v, i) => i === models[1].indices(1)[0] ? 50 : v));
assert.equal(first.node.getAttribute('data-selected'), 'true');
second.node.listeners.click();
assert.equal(first.node.getAttribute('data-selected'), undefined);
assert.equal(second.node.getAttribute('data-selected'), 'true');
assert.equal(second.readout.textContent, '125 Hz · 5.0 dB');
assert.deepEqual(selectionEdits, []);
selection.destroy();
for (const model of models) {
  const edits=[], graph=new EqView({model,values:model.defaults,change:e=>edits.push(e)});
  assert.equal(graph.nodes.length,model.count);assert.equal(edits.length,0);
  const last=model.count-1, node=graph.nodes[last].node;
  const point=model.point(graph.values,last);
  node.listeners.keydown(event({key:'ArrowUp'}));
  assert.deepEqual(edits.at(-1), {[model.indices(last).at(-1)]:point.gainStep ? 1 : 5});
  if (!point.frequencyStep) {
    const before=graph.values.slice();
    node.listeners.keydown(event({key:'ArrowRight'}));node.listeners.wheel(event({deltaY:-1}));node.listeners.keydown(event({key:'ArrowUp',altKey:true}));
    assert.deepEqual(graph.values,before,'fixed bands cannot change frequency or Q');
  }
  node.listeners.pointerdown(event());node.listeners.pointermove(event({clientX:650,clientY:90}));
  assert.ok(model.point(graph.values,last).gain>0);
  if (!point.frequencyStep) assert.equal(model.point(graph.values,last).hz,point.hz);
  node.listeners.pointerup(event());
  assert.ok(Object.keys(edits.at(-1)).every(i=>model.indices(last).includes(Number(i))));
  graph.setEnabled(false);assert.equal(graph.element.dataset.bypassed,'true');
  graph.update(model.defaults,{editable:false});const before=edits.length;
  node.listeners.keydown(event({key:'ArrowDown'}));assert.equal(edits.length,before);
  assert.equal(node.getAttribute('tabindex'),'-1');
  graph.update(model.defaults,{editable:true});node.listeners.keydown(event({key:'Home'}));
  assert.ok(!/NaN|Infinity/.test(graph.curve.getAttribute('d')));graph.destroy();
}
console.log('All EQ response models match their DSP designs; shared fixed-band edits, bounds, bypass and cleanup passed');

// Controls have headroom and the graph retains the same limits at extremes.
for (const [model, min, max] of [[models[0], -36, 36], [models[1], -48, 48], [models[2], -48, 48], [models[3], -60, 60], [models[4], -48, 48]]) {
  const graph = new EqView({model, change() {}});
  assert.equal(graph.axis.min, min);
  assert.equal(graph.axis.max, max);
  assert.equal(graph.bandCurves.length, model.count);
  graph.destroy();
}
const eq9Model = models[1];
const shelf = [...eq9Model.defaults];
shelf[eq9Model.indices(8)[0]] = 120;
assert.equal(eq9Model.point(shelf, 8).type, 'High Shelf');
assert.ok(Math.abs(eq9Model.prepare(shelf)(1000)) < .01);
assert.ok(eq9Model.prepare(shelf)(22000) > 11.5);
const scaled = new EqView({model: eq9Model, change() {}});
scaled.update(eq9Model.defaults.map(() => 150));
assert.equal(scaled.axis.max, 48, 'stacked boosts do not expand the axis');
scaled.update(eq9Model.defaults.map(() => -150));
assert.equal(scaled.axis.min, -48, 'stacked cuts do not expand the axis');
scaled.destroy();


// Full boosts and cuts must fit, including Level and overlapping bands.
for (const id of [2, 118, 119, 31]) {
  const effect = effects[id], model = eqModel(effect);
  const graph = new EqView({model, change() {}});
  for (const mode of effect.eq_bass_bands ? [0, 1] : [0]) {
    for (const gain of [-150, 150]) {
      const values = model.defaults.map((_, i) => i === effect.eq_instr ? mode : gain);
      graph.update(values);
      const response = model.prepare(values);
      for (let i = 0; i <= 2048; ++i) {
        const db = response(graph.frequencyAt(i / 2048));
        assert.ok(db >= graph.axis.min + 2.5 && db <= graph.axis.max - 2.5,
          `${effect.short} mode ${mode} plots ${db.toFixed(2)} dB with headroom`);
      }
    }
  }
  graph.destroy();
}

// The controls still show their band gains, while the single response path
// shows the sum of overlapping filters and applies LEVEL once.
for (const model of models.slice(0, 3)) {
  const values = model.defaults.map(() => 60);
  const graph = new EqView({model, values, change() {}});
  const offset = model.plotOffset(values);
  assert.equal(graph.status.textContent, 'Configured response · 48 kHz');
  assert.ok(graph.nodes.every(({node}) => node.getAttribute('transform').endsWith(` ${graph.y(6 + offset)})`)));
  const response = model.prepare(values), hz = model.point(values, 1).hz;
  assert.ok(response(hz) > 6 + offset, 'neighboring boosts add to the selected band');
  const atBand = `${graph.x(hz).toFixed(2)},${graph.y(response(hz)).toFixed(2)}`;
  assert.ok(graph.curve.getAttribute('d').includes(atBand), 'the curve follows the combined filter response');
  assert.ok(!graph.curve.getAttribute('d').includes(`${graph.x(hz).toFixed(2)},${graph.y(6 + offset).toFixed(2)}`));
  const extreme = model.defaults.map(() => 150);
  graph.update(extreme);
  assert.ok(!/NaN|Infinity/.test(graph.curve.getAttribute("d")));
  graph.destroy();
}

for (const model of models) {
  const graph = new EqView({model, change() {}});
  const highest = model.fixedFrequencies ? model.point(model.defaults, model.count - 1).hz : 18000;
  assert.ok(graph.x(highest) < graph.width - 30, 'the highest control has room before the right edge');
  assert.equal(graph.responseGrid.at(-1).frequency, graph.frequencyMax);
  if (model.fixedFrequencies) {
    const lowest = model.frequencyBounds?.[0] ?? model.point(model.defaults, 0).hz;
    assert.ok(graph.frequencyMin >= lowest * .79 && graph.frequencyMin < lowest);
    assert.ok(!graph.grid.children.some(node => node.textContent === '0 Hz'));
  } else {
    const handle = graph.nodes.at(-1).node;
    handle.listeners.pointerdown(event());
    handle.listeners.pointermove(event({clientX: 1500}));
    assert.equal(graph.values[model.indices(model.count - 1)[0]], 18000, 'the plot margin does not extend the control range');
    handle.listeners.pointerup(event());
  }
  graph.destroy();
}
