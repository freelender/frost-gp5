// Show a large live value while a knob or slider is dragged with mouse, touch or pen.
// Keep it above the control and away from the pointer or finger.
const GAP = 12, FINGER = 48, EDGE = 8;   // px: over the control, over the middle of the fingertip, from the screen's edges

/** Where the bubble goes (left, top): over the control, or over the finger once that is higher; beside it at the top of the screen. */
export function bubblePlace(control, finger, size, screen, clearance = FINGER) {
  const inside = x => Math.min(screen.width - EDGE - size.width, Math.max(EDGE, x));
  const top = Math.min(control.top - GAP, finger.y - clearance) - size.height;
  if (top >= EDGE) return { left: inside(control.left + control.width / 2 - size.width / 2), top };
  const room = finger.x + clearance + size.width + EDGE <= screen.width;
  return { left: inside(room ? finger.x + clearance : finger.x - clearance - size.width), top: EDGE };
}

let box = null, stop = null;
/** Show `read()` for the drag that starts with pointerdown `ev` on `control`. Call the result after each move. */
export function valueBubble(ev, control, read) {
  if (!['mouse', 'touch', 'pen'].includes(ev.pointerType)) return () => {};
  stop?.();
  if (!box) {
    box = document.createElement('div'); box.className = 'valuebubble';
    box.setAttribute('aria-hidden', 'true'); box.setAttribute('data-i18n-skip', '');   // the range input says its value itself
    document.body.append(box);
  }
  const id = ev.pointerId, clearance = ev.pointerType === 'mouse' ? 16 : FINGER;
  const paint = e => {
    if (stop !== cancel || e.pointerId !== id) return;
    box.textContent = read();
    const at = bubblePlace(control.getBoundingClientRect(), { x: e.clientX, y: e.clientY }, { width: box.offsetWidth, height: box.offsetHeight }, { width: innerWidth, height: innerHeight }, clearance);
    box.style.left = `${Math.round(at.left)}px`; box.style.top = `${Math.round(at.top)}px`;
  };
  // on the window: the bubble goes even if the control was redrawn under the finger
  const events = ['pointerup', 'pointercancel', 'lostpointercapture'];
  const end = e => { if (e.pointerId === id) cancel(); };
  const cancel = () => {
    if (stop !== cancel) return;
    stop = null; box.hidden = true;
    for (const type of events) removeEventListener(type, end, true);
    removeEventListener('blur', cancel, true);
  };
  stop = cancel;
  for (const type of events) addEventListener(type, end, true);
  addEventListener('blur', cancel, true);
  box.hidden = false; paint(ev);
  return paint;
}
