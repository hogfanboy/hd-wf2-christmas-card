// Panels: which LED panels are connected and how they are chained (the card's wall.cpp).
// Part of the card app: tools/build-web.mjs joins web/app/*.js in name order into one <script> in web/index.html.
const WALL_KIND = [{ n: 'P2.5', w: 128, h: 64 }, { n: 'P5', w: 64, h: 32 }];   // = WALL_P25, WALL_P5; both 320 x 160 mm
const WALL_LAYOUTS = [[0, 1, 1], [0, 2, 1], [0, 1, 2], [1, 1, 1], [1, 1, 2], [1, 2, 2], [1, 4, 2], [1, 4, 4], [0, 2, 2]];   // kind, across, down
const wallName = (w) => { const k = WALL_KIND[w.kind], n = w.cols * w.rows;
  return `${n} ${k.n} panel${n > 1 ? 's' : ''}` + (n === 2 ? (w.rows === 2 ? ', one above the other' : ', side by side') : n > 1 ? `, ${w.cols} across x ${w.rows} down` : ` (${k.w}x${k.h})`); };
const wallTwo = (w) => { const k = WALL_KIND[w.kind], x = k.w * w.cols, y = k.h * w.rows; return (x === 256 && y === 64) || (x === 128 && y === 128); };   // room for two whole pictures (the card's xside.ino)
function wallPicked() {
  const [kind, cols, rows] = $('wallLay').value.split(',').map(Number), [first, snake] = $('wallRun').value.split(',').map(Number);
  return { kind, cols, rows, first: rows > 1 ? first : 0, snake: rows > 1 ? snake : 0, turn: $('wallTurn').checked ? 1 : 0, ...(card.wall?.side >= 0 ? { side: +$('wallSide').value } : {}) };
}
// The panel at column c, row r from the front: its number along the cable and whether it hangs upside down.
// Same rule as the card's wallToChain(); with the picture turned the numbers turn with it.
function wallPanelAt(w, c, r) {
  if (w.turn) { c = w.cols - 1 - c; r = w.rows - 1 - r; }
  const n = w.first ? w.rows - 1 - r : r, flip = !!(w.snake && n & 1);
  return { k: n * w.cols + (flip ? c : w.cols - 1 - c) + 1, flip: flip !== !!w.turn };
}
function wallDraw() {
  const w = wallPicked(), k = WALL_KIND[w.kind], n = w.cols * w.rows, ww = k.w * w.cols, wh = k.h * w.rows;
  let h = '';
  for (let r = 0; r < w.rows; r++) for (let c = 0; c < w.cols; c++) {
    const p = wallPanelAt(w, c, r);
    h += `<div style="aspect-ratio:2;display:flex;flex-direction:column;align-items:center;justify-content:center;border:1px solid var(--line,#555);border-radius:4px;${p.k === 1 ? 'outline:2px solid var(--gold,#ffbe3c);' : ''}"><b>${p.k}</b>${p.flip ? '<span class="muted" style="font-size:11px">upside down</span>' : ''}</div>`;
  }
  $('wallMap').style.cssText = `display:grid;gap:3px;max-width:${Math.min(w.cols * 110, 440)}px;grid-template-columns:repeat(${w.cols},1fr)`;
  $('wallMap').innerHTML = h;
  $('wallCable').hidden = w.rows < 2;
  const two = wallTwo(w), sides = two && w.side >= 0;
  $('wallSideBox').hidden = !sides;
  if (two) $('wallSide').options[0].textContent = `One big picture: time and weather ${w.rows * k.h > 64 ? 'on top, the rest below' : 'on the left, the rest on the right'}`;
  if (two) [0, 1].forEach((i) => { $('wallSide').options[i + 1].textContent = `Clock and weather always on the ${(w.rows * k.h > 64 ? ['top', 'bottom'] : ['left', 'right'])[i]}, the show ${(w.rows * k.h > 64 ? ['below', 'above'] : ['on the right', 'on the left'])[i]}`; });
  const copies = Math.floor(ww / 128) * Math.floor(wh / 64) / Math.max(1, Math.min(Math.floor(ww / 128), Math.floor(wh / 64))) ** 2;
  $('wallInfo').textContent = `${(w.cols * 12.6).toFixed(0)} x ${(w.rows * 6.3).toFixed(0)} inches, ${ww} x ${wh} LEDs. ` +
    (ww < 128 ? 'Clock, weather, countdown and text have their own big-letter layout for this size. Photos and videos are shown at half size. ' : sides && w.side === 3 ? 'The rest takes turns: the next hours, the next days, air quality, the radar when rain is close, and everything else in your show. A photo or video can also fill both panels: pick Full screen on it. ' : sides && w.side ? 'A photo or video can also fill both panels: pick Full screen on it. The clock takes its color and 12 or 24 hours from the clock in your show, which is not played as well. ' : copies > 1 ? 'Shows the same picture twice. ' + (sides ? 'A photo or video can also fill both panels: pick Full screen on it. ' : '') : ww === 256 ? 'Letters, icons, photos and videos use every LED. Pictures already on the screen stay blocky: add them again to make them sharp. ' : '') +
    (n > 1 ? `Power: a 5 V supply of at least ${n * 4} A, with its own power lead to every panel. Never power the panels through the card.` : '');
}
function wallLoad() {
  const w = card.wall;
  $('wallBox').hidden = !w;
  if (!w || $('wallBox').open) return;                       // don't overwrite a choice being made
  const list = WALL_LAYOUTS.filter(([k, c, r]) => c * r * WALL_KIND[k].w * WALL_KIND[k].h <= w.max);
  if (!list.some(([k, c, r]) => k === w.kind && c === w.cols && r === w.rows)) list.push([w.kind, w.cols, w.rows]);
  $('wallLay').innerHTML = list.map(([kind, cols, rows]) => `<option value="${kind},${cols},${rows}">${wallName({ kind, cols, rows })}</option>`).join('');
  $('wallLay').value = [w.kind, w.cols, w.rows].join(); $('wallRun').value = w.first + ',' + w.snake; $('wallTurn').checked = !!w.turn;
  if (w.side >= 0) $('wallSide').value = wallTwo(w) ? w.side : 3;   // new to two panels: one big picture
  $('wallNow').textContent = 'now: ' + wallName(w);
  wallDraw();
}
$('wallLay').onchange = $('wallRun').onchange = $('wallSide').onchange = $('wallTurn').onchange = wallDraw;
async function wallCall(path, msg) {
  const st = $('wallStatus'); st.className = 'status'; st.textContent = '';
  try { await api(path, { method: 'POST' }); st.className = 'status ok'; st.textContent = msg; }
  catch (err) { st.className = 'status err'; st.textContent = 'Didn\'t work: ' + err.message; }
}
$('wallSave').onclick = () => wallCall('/api/wall?' + new URLSearchParams(wallPicked()), 'Saved. The screen is restarting. If you are changing panels, unplug the power now, connect them, and plug it back in.');
$('wallTest').onclick = () => wallCall('/api/cal?level=-1&pattern=5', 'The test is on the panels for 10 minutes, or until you press Stop test.');
$('wallStop').onclick = () => wallCall('/api/cal?pattern=0', '');
$('wallBox').ontoggle = () => { if ($('wallBox').open) wallDraw(); };
