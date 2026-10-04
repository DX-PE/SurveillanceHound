// SPDX-License-Identifier: Apache-2.0
// One contact, one in-flight move and one replaceable pending move. Both transports
// use the same bounded input stream; a slow renderer cannot accumulate mouse events.
export function attachPointer(canvas, request, doc = document, win = window) {
  let pointer = null;
  let pending = null;
  let moving = false;
  function point(event) {
    const bounds = canvas.getBoundingClientRect();
    const a = Math.floor((event.clientX - bounds.left) * canvas.width / bounds.width);
    const b = Math.floor((event.clientY - bounds.top) * canvas.height / bounds.height);
    return a >= 0 && b >= 0 && a < canvas.width && b < canvas.height ? {a, b} : null;
  }
  function pump() {
    if (moving || !pending || pointer === null) return;
    const value = pending;
    pending = null;
    moving = true;
    Promise.resolve(request({action: 'touch_move', ...value})).finally(() => {
      moving = false;
      pump();
    });
  }
  function end(event, cancelled) {
    if (pointer === null || (event && event.pointerId !== pointer)) return;
    const id = pointer;
    const value = event && point(event);
    pointer = null;
    pending = null;
    request(cancelled || !value ? {action: 'touch_cancel'} : {action: 'touch_up', ...value});
    if (canvas.hasPointerCapture(id)) canvas.releasePointerCapture(id);
  }
  canvas.addEventListener('pointerdown', event => {
    if (pointer !== null || !event.isPrimary || event.button !== 0) return;
    const value = point(event);
    if (!value) return;
    event.preventDefault();
    pointer = event.pointerId;
    canvas.setPointerCapture(pointer);
    request({action: 'touch_down', ...value});
  });
  canvas.addEventListener('pointermove', event => {
    if (event.pointerId !== pointer) return;
    event.preventDefault();
    pending = point(event);
    if (!pending) end(event, true);
    else pump();
  });
  canvas.addEventListener('pointerup', event => end(event, false));
  canvas.addEventListener('pointercancel', event => end(event, true));
  canvas.addEventListener('lostpointercapture', event => end(event, true));
  win.addEventListener('blur', () => end(null, true));
  doc.addEventListener('visibilitychange', () => { if (doc.hidden) end(null, true); });
}
