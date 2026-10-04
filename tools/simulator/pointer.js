// SPDX-License-Identifier: Apache-2.0
// One contact, one in-flight move and at most 32 pending points. Preserve short
// circles even when all their events arrive while a frame is rendering.
export function attachPointer(canvas, request, doc = document, win = window) {
  let pointer = null;
  let contact = null;
  function point(event) {
    const bounds = canvas.getBoundingClientRect();
    const a = Math.floor((event.clientX - bounds.left) * canvas.width / bounds.width);
    const b = Math.floor((event.clientY - bounds.top) * canvas.height / bounds.height);
    return a >= 0 && b >= 0 && a < canvas.width && b < canvas.height ? {a, b} : null;
  }
  function pump(stroke) {
    if (contact !== stroke || stroke.moving) return;
    if (!stroke.points.length) {
      if (stroke.finish) {
        contact = null;
        request({action: 'touch_up', ...stroke.finish});
      }
      return;
    }
    stroke.moving = true;
    const value = stroke.points.shift();
    Promise.resolve(request({action: 'touch_move', ...value})).finally(() => {
      stroke.moving = false;
      pump(stroke);
    });
  }
  function release(id) {
    if (id !== null && canvas.hasPointerCapture(id)) canvas.releasePointerCapture(id);
  }
  function cancel() {
    if (pointer === null && !contact) return;
    const id = pointer;
    pointer = null;
    contact = null;
    request({action: 'touch_cancel'});
    release(id);
  }
  function end(event, cancelled) {
    if (pointer === null || event.pointerId !== pointer) return;
    const id = pointer;
    const value = point(event);
    if (cancelled || !value) { cancel(); return; }
    pointer = null;
    contact.finish = value;
    pump(contact);
    release(id);
  }
  canvas.addEventListener('pointerdown', event => {
    if (pointer !== null || !event.isPrimary || event.button !== 0) return;
    const value = point(event);
    if (!value) return;
    event.preventDefault();
    cancel(); // A new contact supersedes any old path still awaiting its release.
    pointer = event.pointerId;
    contact = {points: [], moving: false, finish: null, last: value};
    canvas.setPointerCapture(pointer);
    request({action: 'touch_down', ...value});
  });
  canvas.addEventListener('pointermove', event => {
    if (event.pointerId !== pointer) return;
    event.preventDefault();
    const value = point(event);
    if (!value) { cancel(); return; }
    if (Math.abs(value.a - contact.last.a) + Math.abs(value.b - contact.last.b) < 4) return;
    contact.last = value;
    if (contact.points.length === 32)
      contact.points = contact.points.filter((_, i) => i % 2 === 0 || i === 31);
    contact.points.push(value);
    pump(contact);
  });
  canvas.addEventListener('pointerup', event => end(event, false));
  canvas.addEventListener('pointercancel', event => end(event, true));
  canvas.addEventListener('lostpointercapture', event => end(event, true));
  win.addEventListener('blur', cancel);
  doc.addEventListener('visibilitychange', () => { if (doc.hidden) cancel(); });
}
