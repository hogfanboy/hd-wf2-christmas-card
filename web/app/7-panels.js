// Panels: which LED panels are connected and how they are chained (the card's wall.cpp).
// Part of the card app: tools/build-web.mjs joins web/app/*.js in name order into one <script> in web/index.html.
const WALL_KIND = [{ n: 'P2.5', w: 128, h: 64 }, { n: 'P5', w: 64, h: 32 }];   // = WALL_P25, WALL_P5; both 320 x 160 mm
const WALL_LAYOUTS = [[0, 1, 1], [1, 1, 1], [1, 1, 2], [1, 2, 2], [1, 4, 2], [1, 4, 4], [1, 5, 4], [1, 6, 4], [0, 2, 2]];   // kind, across, down
const wallName = (w) => { const k = WALL_KIND[w.kind], n = w.cols * w.rows;
  return `${n} ${k.n} panel${n > 1 ? 's' : ''}` + (n === 2 && w.rows === 2 ? ', one above the other' : n > 1 ? `, ${w.cols} across x ${w.rows} down` : ` (${k.w}x${k.h})`); };
function wallPicked() {
  const [kind, cols, rows] = $('wallLay').value.split(',').map(Number), [first, snake] = $('wallRun').value.split(',').map(Number);
  return { kind, cols, rows, first: rows > 1 ? first : 0, snake: rows > 1 && (snake < 2 || cols > 3) ? snake : 0, turn: $('wallTurn').checked ? 1 : 0 };
}
// The panel at column c, row r from the front: its number along the cable and whether it hangs upside down.
// Same rule as the card's wallToChain(); with the picture turned the numbers turn with it.
function wallPanelAt(w, c, r) {
  if (w.turn) { c = w.cols - 1 - c; r = w.rows - 1 - r; }
  const n = w.first ? w.rows - 1 - r : r, flip = w.snake === 1 && !!(n & 1);
  if (w.snake >= 2) {                                         // blocks two panels wide; 3-6: four panels try the middle or a corner
    const x0 = w.snake === 3 ? w.cols - 2 >> 1 : w.snake === 4 || w.snake === 6 ? 0 : w.cols - 2, y0 = w.snake === 3 ? w.rows - 2 >> 1 : w.snake >= 5 ? w.rows - 2 : 0;
    const a = (x0 + 1 - c + w.cols) % w.cols, b = (r - y0 + w.rows) % w.rows, left = w.cols - (a >> 1) * 2;
    return { k: (a >> 1) * 2 * w.rows + b * (left < 2 ? 1 : 2) + a % 2 + 1, flip: !!w.turn };
  }
  return { k: n * w.cols + (flip ? c : w.cols - 1 - c) + 1, flip: flip !== !!w.turn };
}
function wallDraw() {
  const w = wallPicked(), k = WALL_KIND[w.kind], n = w.cols * w.rows, ww = k.w * w.cols, wh = k.h * w.rows;
  let h = '';
  for (let r = 0; r < w.rows; r++) for (let c = 0; c < w.cols; c++) {
    const p = wallPanelAt(w, c, r);
    h += `<div style="aspect-ratio:2;display:flex;flex-direction:column;align-items:center;justify-content:center;border:1px solid var(--line,#555);border-radius:4px;${w.snake > 2 && p.k > 4 ? 'opacity:.3;' : ''}${p.k === 1 ? 'outline:2px solid var(--gold,#ffbe3c);' : ''}"><b>${p.k}</b>${p.flip ? '<span class="muted" style="font-size:11px">upside down</span>' : ''}</div>`;
  }
  $('wallMap').style.cssText = `display:grid;gap:3px;max-width:${Math.min(w.cols * 110, 440)}px;grid-template-columns:repeat(${w.cols},1fr)`;
  $('wallMap').innerHTML = h;
  $('wallCable').hidden = w.rows < 2;
  for (const o of $('wallRun').options) if (+o.value.split(',')[1] >= 2) o.hidden = o.disabled = w.cols < 4 || (card.wall && !card.wall.blocks);
  if ($('wallRun').selectedOptions[0]?.disabled) $('wallRun').value = w.first + ',0';
  const copies = ww > 256 ? 1 : Math.floor(ww / 128) * Math.floor(wh / 64) / Math.max(1, Math.min(Math.floor(ww / 128), Math.floor(wh / 64))) ** 2;
  $('wallInfo').textContent = `${(w.cols * 12.6).toFixed(0)} x ${(w.rows * 6.3).toFixed(0)} inches, ${ww} x ${wh} LEDs. ` +
    (ww < 128 ? 'Clock, weather, countdown and text have their own big-letter layout for this size. Photos and videos are shown at half size. ' : copies > 1 ? 'Shows the picture twice, side by side. ' : ww >= 256 ? (ww > 256 ? 'A first test: the picture is 256 x 128, in the middle, with black beside it. ' : '') + 'Letters, icons, photos and videos use every LED. Pictures already on the screen stay blocky: add them again to make them sharp. ' : '') +
    (w.snake > 2 ? 'Connect only panels 1 to 4, wired like a 2 across x 2 down wall. They show their part of the big picture; the dim ones are not there.' : n > 1 ? `Power: a 5 V supply of at least ${n * 4} A, with its own power lead to every panel. Never power the panels through the card.` : '');
}
function wallLoad() {
  const w = card.wall;
  $('wallBox').hidden = !w;
  if (!w || $('wallBox').open) return;                       // don't overwrite a choice being made
  $('wallBox').querySelectorAll('.multi').forEach((e) => { e.hidden = !!w.one; });   // one: the $7 card drives one P2.5 only
  const list = WALL_LAYOUTS.filter(([k, c, r]) => c * r * WALL_KIND[k].w * WALL_KIND[k].h <= w.max && !(w.one && (k || c * r > 1)));
  if (!list.some(([k, c, r]) => k === w.kind && c === w.cols && r === w.rows)) list.push([w.kind, w.cols, w.rows]);
  $('wallLay').innerHTML = list.map(([kind, cols, rows]) => `<option value="${kind},${cols},${rows}">${wallName({ kind, cols, rows })}</option>`).join('');
  $('wallLay').value = [w.kind, w.cols, w.rows].join(); $('wallRun').value = w.first + ',' + w.snake; $('wallTurn').checked = !!w.turn;
  $('wallNow').textContent = 'now: ' + wallName(w);
  wallDraw();
}
$('wallLay').onchange = $('wallRun').onchange = $('wallTurn').onchange = wallDraw;
async function wallCall(path, msg) {
  const st = $('wallStatus'); st.className = 'status'; st.textContent = '';
  try { await api(path, { method: 'POST' }); st.className = 'status ok'; st.textContent = msg; return true; }
  catch (err) { st.className = 'status err'; st.textContent = 'Didn\'t work: ' + err.message; }
}
// Other panels, other choices (the clock's Look, sharper pictures): once the screen has restarted, open the page again.
// With changes that aren't sent yet it stays, so they aren't lost. People may be changing panels: it waits 15 minutes.
let wallWait = 0;
async function wallBack() {
  const run = ++wallWait, t0 = performance.now();
  while (performance.now() - t0 < 900000) {
    await wait(3000);
    if (run !== wallWait) return;
    const c = await api('/api/info', { ms: 4000 }).catch(() => null);
    if (!c || c.up > (performance.now() - t0) / 1000 + 2) continue;   // away, or not restarted yet
    if (!sending && !unsent()) { leaving = true; location.reload(); return; }
    $('wallStatus').textContent = 'The screen is back with the new panels. Send your changes, then open this page again: some choices depend on the panels.';
    return;
  }
}
$('wallSave').onclick = async () => {
  if (await wallCall('/api/wall?' + new URLSearchParams(wallPicked()), 'Saved. The screen is restarting. If you are changing panels, unplug the power now, connect them, and plug it back in.')) wallBack();
};
$('wallTest').onclick = () => wallCall('/api/cal?level=-1&pattern=5', 'The test is on the panels for 10 minutes, or until you press Stop test.');
$('wallStop').onclick = () => wallCall('/api/cal?pattern=0', '');
$('wallBox').ontoggle = () => { if ($('wallBox').open) wallDraw(); };
