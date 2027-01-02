// What was changed here and isn't on the screen yet: undo for ✕, and a warning before the page is left with unsent changes.
// Part of the card app: tools/build-web.mjs joins web/app/*.js in name order into one <script> in web/index.html.
let sentSig = '', sentItems = [];                 // the show the screen has: as text, and its items
let leaving = false;                              // the page reloads itself: don't ask
const blobIds = new WeakMap(); let blobId = 0;
// The show as text, as Send would send it: the same text = nothing to send.
const showSig = (list = ready()) => (shuffle ? 'shuffle\n' : '') + list.map(it => {
  if (it.kind !== 'pic') return showLine(it) + (it.kind === 'dates' ? datesText(it.dates) : '');
  if (!blobIds.has(it.blob)) blobIds.set(it.blob, ++blobId);
  return showLine(it, blobIds.get(it.blob));
}).join('\n');
function onScreenNow(list, sig) { sentItems = list.slice(); sentSig = sig ?? showSig(ready().filter(i => list.includes(i))); }
const takenOut = () => sentItems.filter(i => !items.includes(i));
const unsent = () => (showState === 'ok' || showState === 'failed') && (showSig() !== sentSig || items.some(i => i.busy));
// Nothing to send: Send is dimmed. Only when the page knows what the screen plays, and a second Send wouldn't help either
// (a radar map that couldn't be made, a birthday list that couldn't be read, a weather item whose missing town Send explains).
let sendAgain = false;
const nothingNew = () => showState === 'ok' && !unsent() && !sendAgain && !items.some(i => (i.kind === 'weather' && !i.lat) || i.unread);
addEventListener('beforeunload', (e) => { if (!leaving && (sending || unsent())) e.preventDefault(); });

// ✕ leaves a line with Undo where the item was, until the next ✕ or for 10 seconds.
let undoRow = null, undoTimer;
function noUndo() { clearTimeout(undoTimer); undoRow?.remove(); undoRow = null; }
function takeOut(it) {
  noUndo();
  const at = items.indexOf(it), after = it.el.nextSibling, back = !it.busy && !it.failed;
  remove(it);
  if (!back) return;
  const row = undoRow = document.createElement('div'); row.className = 'flex undo';
  row.innerHTML = '<span class="muted" style="flex:1;min-width:0;overflow-wrap:anywhere"></span><button class="chip">↩ Undo</button>';
  row.firstElementChild.textContent = 'Taken out: ' + label(it);
  row.querySelector('button').onclick = () => {
    noUndo();
    if (it.kind === 'dates' && items.some(i => i.kind === 'dates')) return;   // one list is enough
    items.splice(Math.min(at, items.length), 0, it);
    items.forEach(x => $('items').appendChild(x.el));
    setMini(it, true); select(it); updateSpace();
  };
  $('items').insertBefore(row, after);
  undoTimer = setTimeout(noUndo, 10000);
}
