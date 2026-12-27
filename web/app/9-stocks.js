// Stocks: the preview of the card's xstocks.ino, step for step (see the notes there): all of them on one screen, then each
// one with the buddy walking its day. Only in the website copy of the app, for screens that report stocks: 2.
const STK_UP = 0x30DC6E, STK_DOWN = 0xFF4650, STK_EACH = 4500, STK_BOARD = 5000;
const stkShown = () => (card.stocks || card.fw === '?') && card.looks !== false;   // (false: a wall or P5 panels)
function stkRead(f) {                             // one line of markets.txt, split at its TABs
  const neg = f[3][0] === '-', s = f[9] || '', lv = (c) => wwClamp(c.charCodeAt(0) - 48, 0, 63);
  const old = (f[5] || '').split(',').filter(Boolean).map(v => +v * 4), v = s.length > 2 ? [...s.slice(1)].map(lv) : old;
  return { name: f[1], price: commas(f[2]), chg: (neg ? '-' : '+') + commas(f[3]), pct: (neg ? '-' : '+') + f[4].replace('-', '') + '%', p: +f[4], up: !neg, c: neg ? STK_DOWN : STK_UP,
    at: +f[6] || 0, closed: f[7] === 'c', part: +f[6] ? wwClamp(+f[8] || 1, 1, 100) : 100, v, prev: s.length > 2 ? lv(s) : v[0] || 0 };
}
const stkDays = (q) => { const d = new Date(q.at * 1000), n = new Date(); return Math.round((new Date(n.getFullYear(), n.getMonth(), n.getDate()) - new Date(d.getFullYear(), d.getMonth(), d.getDate())) / 864e5); };
function stkAsOf(q, room) {                       // when the price was made, the longest wording that fits
  if (!q.at) return '';
  const d = new Date(q.at * 1000), n = stkDays(q), h = d.getHours(), m = String(d.getMinutes()).padStart(2, '0'), F = usesF();
  const day = n > 6 || n < 0 ? `${HL_MON[d.getMonth()]} ${d.getDate()}` : HL_DAY[d.getDay()].slice(0, 3), c = F ? `${h % 12 || 12}:${m} ${h < 12 ? 'A' : 'P'}M` : `${h}:${m}`;
  const forms = q.closed ? (n ? [day + ' CLOSE', day] : ['TODAY\'S CLOSE', 'AT CLOSE', 'CLOSE']) : n ? [`${day} ${c}`, day] : ['AS OF ' + c, c, c.replace(/ (.)M/, '$1')];
  return forms.find(f => hlLineW(f) <= room) || '';
}
const stkOld = (q) => q.at && q.closed && stkDays(q) > 0, stkShort = (s) => s.length > 10 ? s.split(' ')[0] : s;
function stkSameTime(q) {
  if (q.some(k => !k.at || k.closed !== q[0].closed)) return null;
  const s = q.slice().sort((a, b) => a.at - b.at), a = s[0], b = s[s.length - 1];
  return (a.closed ? stkDays(a) === stkDays(b) : b.at - a.at < 900) ? a : null;
}
const stkGrab = () => wwBuf.set(tctx.getImageData(0, 0, W, H).data);
const stkLabel = (s, x, y, c) => L(s, x, y, hexC(c));
function stkSpark(q, x0, w, top, h) {
  if (q.v.length < 2 || w < 8) return;
  for (let x = 0, last = -1; x < w; x++) {
    const f = x * (q.v.length - 1) / (w - 1), i = Math.min(q.v.length - 2, tr(f)), y = top + h - 1 - wwRound((q.v[i] + (q.v[i + 1] - q.v[i]) * (f - i)) * (h - 1) / 63);
    for (let k = y + 1; k < top + h; k++) wwPx(x0 + x, k, mixC(0, q.c, 0.22));
    for (let k = last < 0 ? y : Math.min(y, last); k <= Math.max(y, last); k++) wwPx(x0 + x, k, q.c);
    last = y;
  }
}
function stkBoard(it, all, q, t) {
  const n = q.length, one = stkSameTime(all), two = n < 3, tall = n < 4, rh = two ? 26 : tall ? 18 : n === 4 ? 13 : 11, y0 = 65 - n * rh, mid = tall ? 8 : 3, big = (s) => { setF(9); return M(s); };
  const nameW = Math.max(...q.map(s => Math.max(two ? LW(s.name) : hlLineW(stkShort(s.name)), tall ? hlLineW(s.price) : 0))), pctW = Math.max(...q.map(s => tall ? big(s.pct) : LW(s.pct)));
  const sx = nameW + 5, sw = W - 1 - pctW - 4 - sx, row = (i) => y0 + i * rh + (two ? 4 : n === 4 ? 2 : 0), dim = TH().dim;
  stkGrab();
  q.forEach((s, i) => { if (one || !s.at) stkSpark(s, sx + Math.max(0, sw - 40), Math.min(sw, 40), row(i) + mid - (tall ? 7 : 4), tall ? 14 : 8); });
  wwShow();
  L('STOCKS', 1, 0, TH().acc);
  if (one) { const s = stkAsOf(one, 80); hlLine(s, W - 1 - hlLineW(s), 1, dim); }
  q.forEach((s, i) => {
    const y = row(i), [r, g, b] = hsvRGB(tr(t / 4 + i * 240) % 1536), ink = it.rainbow ? hexC(r << 16 | g << 8 | b) : it.fg;
    if (two) L(s.name, 1, y - 1, ink); else hlLine(stkShort(s.name), 1, y, ink);
    if (tall) hlLine(s.price, 1, y + 9 + two, dim);
    if (!one && s.at) { const a = stkAsOf(s, sw); hlLine(a, sx + sw - hlLineW(a), y + mid - 3, dim); }
    if (tall) hlFont(9, s.pct, W - 1 - big(s.pct), y + mid - 5 + 11, hexC(s.c)); else stkLabel(s.pct, W - 1 - LW(s.pct), y - 1 + !curLabels, s.c);
  });
}
const stkTo = (endX) => wwClamp(endX - 19, 0, W - 21);
function stkHill(q, ground, n) {
  const buddy = !noBud(), last = Math.max(14, tr(127 * q.part / 100)), amp = !buddy ? 28 : last < 45 ? 6 : 11, old = 62 - wwRound(q.prev * amp / 63), N = q.v.length;
  let was = -1;
  for (let x = 0; x < W; x++) {
    ground[x] = 63;
    if (x <= last && N > 1) {
      const f = x * (N - 1) / last, i = Math.min(N - 2, tr(f)), v = q.v[i] + (q.v[i + 1] - q.v[i]) * (f - i), y = 62 - wwRound(v * amp / 63), c = v >= q.prev ? STK_UP : STK_DOWN, top = was < 0 ? y : Math.min(y, was + 1);
      for (let k = y; k < H; k++) wwPx(x, k, k < y + 2 ? c : mixC(0, c, k < old ? 0.38 : 0.17));
      for (let k = top; k < y; k++) wwPx(x, k, c);
      if (was >= 0 && y < was - 1) for (let k = y; k < was; k++) wwPx(x, k, c);
      ground[x] = Math.min(y, top); was = y;
    }
    if (x % 5 < 2) wwPx(x, old, ground[x] <= old && x <= last ? 0xC8DCD2 : 0x6E7382);   // the close before
  }
  if (!q.closed) { const c = mixC(0, 0xFFFFFF, 0.55 + 0.45 * sin8(n * 9) / 255), e = Math.min(W - 2, last); for (let k = -1; k <= 1; k++) { wwPx(e + k, was, c); wwPx(e, was + k, c); } }
  return last;
}
function stkBuddy(it, q, ground, endX, n, way, clear) {
  const outfit = wgHolidays()[0], pace = 1.5, to = stkTo(endX), x = Math.min(to, to - way + n * pace), walk = x < to, bx = wwRound(x), k = walk ? 0 : n - tr(way / pace), storm = q.p <= -2, flat = Math.abs(q.p) < 0.05;
  const s = { day: true, sleep: false, outfit, on: storm ? { umb: true } : q.p >= 1 ? { shades: true } : {} };
  let g = 63; for (let i = 4; i < 16; i++) if (bx + i >= 0 && bx + i < W) g = Math.min(g, ground[bx + i]);
  const o = it.stk ??= { by: 0 };
  o.by = n ? o.by + (g - 21 - o.by) * 0.5 : g - 21; o.n = n;
  let y = o.by, eyes = walk ? 'EYES_RIGHT' : 'EYES', mouth = q.up && !flat ? 'GRIN' : 'SMILE', air = false;
  if (storm) for (let i = 0; i < W; i += 2) {
    if (i < clear) continue;
    const seed = (i * i * 7 + i * 31 + 5) % 23, r = 28 + tr((n * 0.04 * (40 + seed) + seed * 7.7) % 40), top = i >= bx - 3 && i < bx + 23 ? tr(y) - 6 + tr(Math.abs(i - bx - 10) / 3) : ground[i];
    if (r < top) { wwPx(i, r, 0x82C8FF); if (r > 28) wwPx(i, r - 1, 0x2A64D2); } else if (r < top + 4 && top > 28) { wwPx(i - 1, top - 1, 0xB4DCFF); wwPx(i + 1, top - 1, 0xB4DCFF); }
  }
  if (!walk && k > 2) {
    if (stkOld(q)) s.sleep = k > 8;
    else if (storm) { mouth = k % 60 < 30 ? 'WAVY' : 'OH'; eyes = k % 70 > 55 ? 'EYES_SHUT' : k % 70 > 30 ? 'EYES_UP' : 'EYES'; }
    else if (flat) { mouth = 'WHISTLE'; if (k % 60 < 4) eyes = 'EYES_BLINK'; else if (k % 60 > 34) eyes = 'EYES_RIGHT'; }
    else if (q.up) { const j = Math.abs(Math.sin(k * 0.17)); y -= (outfit >= 0 ? 2 : q.p >= 2 ? 6 : 4) * j; air = j > 0.5; eyes = 'EYES_HAPPY'; }
    else { mouth = 'WAVY'; eyes = k % 50 < 4 ? 'EYES_BLINK' : k % 50 > 28 ? 'EYES_UP' : 'EYES'; }
  }
  if (s.sleep) { eyes = 'EYES_BLINK'; mouth = n % 50 < 25 ? 'SMILE' : 'OH'; }
  if (q.p >= 2 && !stkOld(q) && k > 2) for (let i = 0; i < 30; i++) {   // confetti
    const f = k + i * 23 % 64, cx = i * 37 % W + ((tr(f / 6) + i) & 1), cy = 28 + tr(k * (5 + i % 3) / 8) - i * 11 % 40, c = WW_PARTY[1][i % 3];
    if (cy < 28 || cx < clear || cy >= ground[Math.min(cx, W - 1)]) continue;
    wwPx(cx, cy, c); if ((tr(f / 4) + i) & 1) wwPx(cx + 1, cy, c); else wwPx(cx, cy + 1, c);
  }
  hlBuddy(o, s, bx, wwRound(y), eyes, mouth, walk, air);
  if (!q.up && !flat && !storm && !s.sleep && k > 14 && k % 34 < 16) { const dy = wwRound(y) + 3 + tr(k % 34 / 3); [0x82C8FF, 0xDCF0FF, 0x82C8FF].forEach((c, i) => wwPx(bx - 2, dy + i, c)); }
}
function stkOne(it, q, n, t) {
  const ground = [], cw = hlLineW(q.chg), c = hexC(q.c), buddy = !noBud();
  stkGrab(); const endX = stkHill(q, ground, n); wwShow();
  const way = stkTo(endX) - cw - 6, under = buddy && way > 20, asOf = stkAsOf(q, W - 6 - LW(q.name));
  L(q.name, 1, 0, TH().acc); hlLine(asOf, W - 1 - hlLineW(asOf), 1, TH().dim);
  setF(9); const pw = M(q.pct); hlFont(9, q.pct, W - 1 - pw, 22, c);
  hlLine(q.chg, under ? 1 : W - 1 - cw, under ? 31 : 24, c);
  setF(it.font >= 8 ? 10 : 2); if (M(q.price) > W - 6 - pw) setF(9);
  tctx.textBaseline = 'alphabetic'; drawStr(it, q.price, 1, tr(11 + (17 + capOf()) / 2), t);
  if (buddy) { stkGrab(); stkBuddy(it, q, ground, endX, n, under ? Math.min(63, way) : 63, under ? cw + 3 : 0); wwShow(); }
}
function drawStocksNew(it, list, t) {
  const q = list.map(stkRead), N = q.length, pages = N > 1 && it.view !== 'each' ? Math.ceil(N / 5) : 0, each = N < 2 || it.view !== 'board';
  const all = pages + (each ? N : 0), own = it.secs ? Math.max(3000, tr(it.secs * 1000 / all)) : 0, len = (k) => own || (k < pages ? STK_BOARD : STK_EACH);
  let total = 0; for (let k = 0; k < all; k++) total += len(k);
  let ms = Math.max(0, t) % total, k = 0; while (ms >= len(k)) ms -= len(k++);
  if (k < pages) stkBoard(it, q, q.slice(tr(k * N / pages), tr((k + 1) * N / pages)), t); else stkOne(it, q[k - pages], tr(ms / 40), t);
}
