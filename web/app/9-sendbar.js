// The bar at the bottom of the page while something here isn't on the screen yet: says so and sends it, from anywhere on
// the page. Gone while the real Send button is in view (that one has its own status line).
// Also sets the real button: dimmed when the screen already has all of this, with a line that says so.
// Part of the card app: tools/build-web.mjs joins web/app/*.js in name order into one <script> in web/index.html.
let sendInView = false, barDone = 0;
new IntersectionObserver((l) => { sendInView = l[l.length - 1].isIntersecting; sendBar(); }).observe($('send'));
new MutationObserver(() => {                       // Send sets its status line's color when it ends
  if ($('sendStatus').classList.contains('ok')) barDone = performance.now() + 5000;
  sendBar();
}).observe($('sendStatus'), { attributes: true, attributeFilter: ['class'] });
$('barSend').onclick = () => $('send').click();
function sendButton() {
  let same = false;
  try { same = !sending && nothingNew() && ready().length > 0; } catch {}   // in doubt Send stays usable
  $('send').disabled = sending || sendBlocked || same;
  const hint = same ? 'Nothing new to send: your screen already plays the list above.' : 'Your screen then plays the list above. Anything you took out of the list goes away.';
  if ($('sendHint').textContent !== hint) $('sendHint').textContent = hint;
}
function sendBar() {
  sendButton();
  const st = $('sendStatus'), failed = !sending && st.classList.contains('err');
  const done = performance.now() < barDone, todo = !sending && unsent();
  const show = !sendInView && (sending || todo || done);
  $('sendBar').hidden = !show; document.body.classList.toggle('hasBar', show);
  if (!show) return;
  $('barSend').hidden = sending || !todo; $('barSend').disabled = $('send').disabled;
  $('barText').className = todo && failed ? 'err' : !todo && done ? 'ok' : '';
  $('barText').textContent = sending ? st.firstChild?.nodeValue || 'Sending…' : !todo ? '✓ On your screen now' : failed ? st.textContent
    : $('bar').classList.contains('over') ? 'Too much for the screen: take something out' : $('send').disabled ? (ready().length ? 'Getting the pictures ready…' : 'The list is empty: add something') : 'Not on your screen yet';
}
setInterval(sendBar, 400);
