// The floating knob value: above the control and the pointer, inside the screen.
import assert from 'node:assert/strict';
import { bubblePlace, valueBubble } from '../../web/value_bubble.js';

const size = { width: 100, height: 50 }, screen = { width: 390, height: 800 }, knob = { left: 100, top: 400, width: 60 };
assert.deepEqual(bubblePlace(knob, { x: 130, y: 430 }, size, screen), { left: 80, top: 332 }, 'over the finger on the knob');
assert.deepEqual(bubblePlace(knob, { x: 130, y: 560 }, size, screen), { left: 80, top: 338 }, 'over the knob when the finger went down');
assert.deepEqual(bubblePlace(knob, { x: 130, y: 300 }, size, screen), { left: 80, top: 202 }, 'over a finger that went up');
assert.equal(bubblePlace({ ...knob, left: 0 }, { x: 30, y: 430 }, size, screen).left, 8);
assert.equal(bubblePlace({ ...knob, left: 330 }, { x: 360, y: 430 }, size, screen).left, 282);
assert.deepEqual(bubblePlace(knob, { x: 130, y: 60 }, size, screen), { left: 178, top: 8 }, 'beside the finger at the top');
assert.deepEqual(bubblePlace(knob, { x: 360, y: 60 }, size, screen), { left: 212, top: 8 }, 'on its other side at the right edge');
assert.deepEqual(bubblePlace(knob, {x:130,y:300}, size, screen, 16), {left:80,top:234}, 'mouse pointer clearance');
let box, number = '40';
const listeners = new Map();
Object.assign(globalThis, {
  document:{createElement:()=>({style:{},setAttribute(){},offsetWidth:100,offsetHeight:50}),body:{append(el){box=el;}}},
  innerWidth:390, innerHeight:800,
  addEventListener(type,fn){listeners.set(type,fn);},
  removeEventListener(type,fn){if(listeners.get(type)===fn)listeners.delete(type);},
});
const target={getBoundingClientRect:()=>knob};
const event=(pointerType,pointerId=1,y=430)=>({pointerType,pointerId,clientX:130,clientY:y});
const mouse=valueBubble(event('mouse'),target,()=>number);
assert.equal(box.hidden,false);assert.equal(box.textContent,'40');
number='65';mouse(event('mouse',1,300));assert.equal(box.textContent,'65');assert.equal(box.style.top,'234px');
for(const type of ['pointerup','pointercancel','lostpointercapture','blur']){
  valueBubble(event('mouse'),target,()=>number);
  listeners.get(type)(event('mouse',2)); // only blur ignores pointer ID
  if(type!=='blur'){assert.equal(box.hidden,false);listeners.get(type)(event('mouse'));}
  assert.equal(box.hidden,true);assert.equal(listeners.size,0);
}
const touch=valueBubble(event('touch'),target,()=>number);
number='80';touch(event('touch',1,300));assert.equal(box.style.top,'202px');
const pen=valueBubble(event('pen',2),target,()=>number);
number='90';touch(event('touch',1));assert.equal(box.textContent,'80','old pointer cannot paint new drag');
pen(event('pen',2));assert.equal(box.textContent,'90');listeners.get('pointerup')(event('pen',2));
assert.equal(box.hidden,true);assert.equal(listeners.size,0);
valueBubble({pointerType:'unknown'},null,()=>assert.fail('unsupported pointer'))({});
console.log('Floating knob value checks passed');
