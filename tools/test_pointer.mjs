// SPDX-License-Identifier: Apache-2.0
import assert from 'node:assert/strict';
import test from 'node:test';
import {attachPointer} from './simulator/pointer.js';

class Events {
  handlers = new Map();
  addEventListener(type, handler) { this.handlers.set(type, handler); }
  fire(type, data = {}) { this.handlers.get(type)?.({pointerId: 1, isPrimary: true, button: 0, clientX: 70, clientY: 100, preventDefault() {}, ...data}); }
}
function setup() {
  const canvas = new Events(), doc = new Events(), win = new Events();
  canvas.width = 480; canvas.height = 320;
  canvas.getBoundingClientRect = () => ({left: 10, top: 20, width: 240, height: 160});
  const captured = new Set(), actions = [], resolvers = [];
  canvas.setPointerCapture = id => captured.add(id);
  canvas.hasPointerCapture = id => captured.has(id);
  canvas.releasePointerCapture = id => { captured.delete(id); canvas.fire('lostpointercapture', {pointerId: id}); };
  attachPointer(canvas, action => {
    actions.push(action);
    return action.action === 'touch_move' ? new Promise(resolve => resolvers.push(resolve)) : Promise.resolve();
  }, doc, win);
  return {canvas, doc, win, actions, resolvers};
}
async function drain(resolvers) {
  let count = 0;
  while (resolvers.length) {
    assert.ok(++count <= 34, 'A contact must not queue an unbounded path');
    resolvers.shift()();
    await Promise.resolve();
  }
}
test('scaled coordinates, one contact, bounded moves and ordered release', async () => {
  const {canvas, actions, resolvers} = setup();
  canvas.fire('pointerdown');
  assert.deepEqual(actions[0], {action: 'touch_down', a: 120, b: 160});
  canvas.fire('pointerdown', {pointerId: 2, isPrimary: false});
  canvas.fire('pointermove', {pointerId: 2, clientX: 200});
  canvas.fire('pointermove', {clientX: 80});
  for (let x = 81; x <= 180; ++x) canvas.fire('pointermove', {clientX: x});
  assert.equal(actions.length, 2); // Slow renderer: only one request in flight.
  canvas.fire('pointermove', {clientX: 190});
  canvas.fire('pointerup', {clientX: 200});
  await drain(resolvers);
  assert.ok(actions.length <= 35);
  assert.deepEqual(actions.at(-1), {action: 'touch_up', a: 380, b: 160});
  const length = actions.length;
  canvas.fire('lostpointercapture'); await Promise.resolve();
  assert.equal(actions.length, length); // No stale move after release/capture loss.
});
test('a fast circle retains its intermediate points before release', async () => {
  const {canvas, actions, resolvers} = setup();
  const circle = [[120,45],[145,60],[155,85],[145,110],[120,125],[95,110],[85,85],[95,60],[120,45]];
  canvas.fire('pointerdown', {clientX: circle[0][0], clientY: circle[0][1]});
  for (const [clientX, clientY] of circle.slice(1)) canvas.fire('pointermove', {clientX, clientY});
  canvas.fire('pointerup', {clientX: circle[0][0], clientY: circle[0][1]});
  assert.equal(actions.length, 2);
  await drain(resolvers);
  assert.deepEqual(actions.filter(a => a.action === 'touch_move').map(({a,b}) => [a,b]), circle.slice(1).map(([x,y]) => [(x-10)*2,(y-20)*2]));
  assert.equal(actions.at(-1).action, 'touch_up');
});
test('cancellation and a new contact discard a partially drained path', async () => {
  for (const next of ['cancel', 'new']) {
    const {canvas, win, actions, resolvers} = setup();
    canvas.fire('pointerdown');
    canvas.fire('pointermove', {clientX: 90});
    canvas.fire('pointermove', {clientX: 100});
    canvas.fire('pointerup', {clientX: 110});
    if (next === 'cancel') win.fire('blur');
    else canvas.fire('pointerdown', {clientX: 120});
    await drain(resolvers);
    assert.deepEqual(actions.map(a => a.action), ['touch_down','touch_move','touch_cancel', ...(next === 'new' ? ['touch_down'] : [])]);
  }
});
test('outside release and pointer cancellation never become a clamped tap', () => {
  for (const end of ['pointerup', 'pointercancel', 'lostpointercapture']) {
    const {canvas, actions} = setup();
    canvas.fire('pointerdown');
    canvas.fire(end, {clientX: 400});
    canvas.fire('pointerup');
    assert.deepEqual(actions.map(a => a.action), ['touch_down', 'touch_cancel']);
  }
});
test('leaving the screen, switching tabs and losing focus cancel the drag', () => {
  for (const reason of ['outside', 'hidden', 'blur']) {
    const {canvas, doc, win, actions} = setup();
    canvas.fire('pointerdown');
    if (reason === 'outside') canvas.fire('pointermove', {clientY: 999});
    if (reason === 'hidden') { doc.hidden = true; doc.fire('visibilitychange'); }
    if (reason === 'blur') win.fire('blur');
    canvas.fire('pointerup');
    assert.deepEqual(actions.map(a => a.action), ['touch_down', 'touch_cancel']);
  }
});
test('secondary mouse buttons and an orphan release have no effect', () => {
  const {canvas, actions} = setup();
  canvas.fire('pointerdown', {button: 2});
  canvas.fire('pointerup');
  canvas.fire('pointermove');
  assert.equal(actions.length, 0);
});
