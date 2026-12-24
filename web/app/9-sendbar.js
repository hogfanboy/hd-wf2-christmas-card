// The bar at the bottom of the page while something here isn't on the screen yet: says so and sends it, from anywhere on
// the page. Gone while the real Send button is in view (that one has its own status line).
// Part of the card app: tools/build-web.mjs joins web/app/*.js in name order into one <script> in web/index.html.
let sendInView = false, barDone = 0;
new IntersectionObserver((l) => { sendInView = l[l.length - 1].isIntersecting; sendBar(); }).observe($('send'));
new MutationObserver(() => {                       // Send sets its status line's color when it ends
  if ($('sendStatus').classList.contains('ok')) barDone = performance.now() + 5000;
  sendBar();
}).observe($('sendStatus'), { attributes: true, attributeFilter: ['class'] });
$('barSend').onclick = () => $('send').click();
function sendBar() {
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
