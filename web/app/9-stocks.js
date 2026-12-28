// Stocks: the preview of the card's xstocks.ino, step for step (see the notes there): all of them as a race, then each one
// in its own scene. Only in the website copy of the app, for screens that report stocks: 2.
const STK_UP = 0x30DC6E, STK_DOWN = 0xFF4650, STK_EACH = 5000, STK_BOARD = 5000, STK_CARD = 4000, STK_ZOOM = 6600, SKY0 = 27;
const stkShown = () => (card.stocks || card.fw === '?') && card.looks !== false;   // (false: a wall or P5 panels)
function stkRead(f) {                             // one line of markets.txt, split at its TABs
  const neg = f[3][0] === '-', s = f[9] || '', lv = (c) => wwClamp(c.charCodeAt(0) - 48, 0, 63);
  const old = (f[5] || '').split(',').filter(Boolean).map(v => +v * 4), v = s.length > 2 ? [...s.slice(1)].map(lv) : old;
  const more = !!(f[10] && f[11]), sp = (f[14] || '').split(',').map(Number), lines = sp.length === 3;
  return { more, wk: +f[10] || 0, yt: +f[11] || 0, wv: lines ? [...(f[12] || '')].map(lv) : [], yv: lines ? [...(f[13] || '')].map(lv) : [], span: sp,
    name: f[1], price: commas(f[2]), chg: (neg ? '-' : '+') + commas(f[3]), pct: (neg ? '-' : '+') + f[4].replace('-', '') + '%', p: +f[4], up: !neg, c: neg ? STK_DOWN : STK_UP,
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
const stkSame = (a, k) => a.at && k.at && a.closed === k.closed && (a.closed ? stkDays(a) === stkDays(k) : k.at >= a.at && k.at - a.at < 450);
const stkOwn = (q) => q.closed || stkDays(q) ? stkAsOf(q, 25) : stkAsOf({ ...q }, 99).replace(/^AS OF | .M$/g, '');   // "2:05": the header says the rest
function stkMain(q) {                             // the time at the top of the list: the one most of them have
  let m = null, most = 0;
  for (const a of q) { const n = q.filter(k => stkSame(a, k)).length; if (n > most || (n && n === most && a.at > m.at)) { most = n; m = a; } }
  return m;
}
const stkGrab = () => wwBuf.set(tctx.getImageData(0, 0, W, H).data);
const stkLabel = (s, x, y, c) => L(s, x, y, hexC(c));
const budSmooth = (t) => { t = wwClamp(t); return t * t * (3 - 2 * t); };
const budSpring = (t) => t <= 0 ? 0 : 1 - Math.exp(-6.72 * t) * (Math.cos(14.52 * t) + 0.42 / 0.9075 * Math.sin(14.52 * t));   // 0 -> 1 with a bouncy overshoot
const SW_INK = { 1: 0xFFE678, 2: 0xFFC828, 3: 0xE1910F, k: 0, w: 0xFFFFFF, m: 0x82001E, t: 0xFF6E8C, D: 0xFF9614, d: 0xD26400, p: 0xFF7850 };
const SW_ART = { BODY: [11, '...12222....111222222..112222222.1122222222312222222223222222222332222222233.222222333..222233333....33333...'], TOP: [1, ''], EYES: [7, 'wk...wkkk...kkkk...kk'], HAPPY: [9, '.k.....k.k.k...k.k'], GRIN: [5, 'mmmmm.ttt.'] };
const swInk = (c) => bpArt?.ink?.[c] ?? SW_INK[c] ?? 0;
function swArt(id, x, y) {                        // the small buddy's pictures (xsmallwalk.ino)
  const o = bpArt?.sm?.[bpKey(id)]; let [w, a] = SW_ART[id];
  if (o) { w = o.w; a = o.a; x += o.dx; y += o.dy; }
  for (let i = 0; i < a.length; i++) if (a[i] !== '.') wwPut(x + i % w, y + tr(i / w), swInk(a[i]), true, 1);
}
function stkMini(x, y, n, walk) {
  const step = tr(n / 4) & 1, by = y - (walk && step ? 1 : 0);
  wwLean = 0; wwWhole = true;
  for (wwPass = 0; wwPass < 2; wwPass++) {
    for (let f = 0; f < 2; f++) for (let i = 0; i < 3; i++) {
      const fx = walk ? (f ? (step ? 7 : 5) : (step ? 1 : 3)) : (f ? 6 : 2), up = walk && (f === 0) === (step === 1);
      for (let r = 0; r < (up ? 1 : 2); r++) wwPut(x + fx + i, y + 10 + r, swInk(r === (up ? 0 : 1) ? 'd' : 'D'), true, 1);
    }
    swArt('BODY', x, by); swArt('TOP', x, by);
    if (walk) swArt('EYES', x, by + 2); else swArt('HAPPY', x + 1, by + 2);
    swArt('GRIN', x + (walk ? 2 : 3), by + 6);
  }
  wwWhole = false;
}
const STK_INK = { b: 0xB4642D, d: 0x78371E, t: 0xF0BE8C, k: 0x140A05, w: 0xFFFFFF, r: 0xE61E32, c: 0x28A0FF, C: 0x1450C8, a: 0xAAB4C8, n: 0xC87832, N: 0x7D411E };   // the rest: WP_C
function stkArt(art, w, x, y, flip) {             // a picture, one letter per LED, with a black edge
  wwWhole = true; wwLean = 0;
  for (wwPass = 0; wwPass < 2; wwPass++) for (let i = 0; i < art.length; i++) if (art[i] !== '.') wwPut(x + (flip ? w - 1 - i % w : i % w), y + tr(i / w), STK_INK[art[i]] ?? WP_C[art[i]], true, 1);
  wwWhole = false;
}
const STK_CUB = 'bb.....bb..bbbbbbbbb..bwkbbbwkb..bbbtttbbbbbbbttkttbbbb.bbtttbbbbb..bbbbbbbbb', STK_BEAR = '.............bbb.....bbb..............btbbbbbbbtb..............bbkkbbbkkbb.............bbbwkbbbwkbbb...bbbbbbb..bbbkkbbbkkbbb.bbbbbbbbbbbbbbttttttbbb.bbbbbbbbbbbbbbtttkkttttb.bbbbbbbbbbbbbbttttttttt..bbbbbbbbbbbbbbbtrrrrrt...bbbbbbbbbbbbbbbbwrrrw....dbbbbbbbbbbbbbbbbttt......dbbbbbbbbbbbbbbb........', STK_PAWS = ['bbbb..bbb....bbb..bbbb...bbb....bb....bb....bbb...ddd....dd....dd....ddd...', '..bbbb.......bbbbb..........bbbb......bbbb...........dddd......dddd........', '.bbbb.bbbb...bbbb.bbbb....bbbb.bbbb...bbbb.bbbb....dddd.dddd...dddd.dddd...'];
const STK_CAR = 'ccc......................ccccCc......................cCccCcc....................ccCccccccccccccccccccccccccccccccyyyyyyyyyyyyyyyyyyyyyyyyyyccccccccccccccccccccccccccccc.CCCCCCCCCCCCCCCCCCCCCCCCCC....aka................aka......aaa................aaa...', STK_BED = 'nn........................nnnnwwwwwwwwwwwwwwwwwwwwwwwwnnnnccccccccccccccccccccccccnnnnccyccccccyccccccyccccccynnnnccccccccccccccccccccccccnnnncccccyccccccyccccccyccccnnnnCCCCCCCCCCCCCCCCCCCCCCCCnnNNNNNNNNNNNNNNNNNNNNNNNNNNNNNN........................NN';
const STK_RACKET = '..rrr....rwgwr..rwgwgwr.rgwgwgr.rwgwgwr..rwgwr....rrr......n.......nn.......n...', STK_ROCKET = 'rr..........................rrr..wwwwwwwwwwwwwwwww......rrrrwwwwwwwwwwwwwwwwwwrrr....rrgwwbbwwwbbwwwbbwwwwrrrrr..rrgwwbBwwwbBwwwbBwwwwrrrrrr..ggWWWWWWWWWWWWWWWWWWRRRRR.RRRRWWWWWWWWWWWWWWWWWWRRR...RRR...ggggggggggggggg.......RR..........................';
function stkCub(x, foot, step) {                  // the small bear
  stkArt(STK_CUB, 11, x, foot - 9); stkArt(step ? '..bb.bb..bb..kk.kk..kk' : '..bb..bb.bb..kk..kk.kk', 11, x, foot - 2);
}
function stkBoard(it, all, q, f, t) {             // a race: green bars grow to the right, red ones to the left
  const n = q.length, one = stkMain(all), own = (s) => s.at && !stkSame(one, s), two = n < 3, tall = n < 4, rh = two ? 26 : tall ? 18 : n === 4 ? 13 : 11, y0 = 65 - n * rh, bh = two ? 22 : tall ? 16 : n === 4 ? 11 : 9, big = (s) => { setF(9); return M(s); };
  const nameW = Math.max(...q.map(s => Math.max(two ? LW(s.name) : hlLineW(stkShort(s.name)), tall ? hlLineW(s.price) : 0))), pctW = Math.max(...q.map(s => tall ? big(s.pct) : LW(s.pct)));
  const right = W - pctW - 4, room = Math.max(4, right - nameW - (q.some(own) ? 28 : 18)), most = Math.max(0.5, ...q.map(s => Math.abs(s.p))), hi = Math.max(...q.map(s => s.p)), lo = Math.min(...q.map(s => s.p));
  const best = hi > 0.05 ? q.findIndex(s => s.p === hi) : -1, worst = lo < -0.05 ? q.findIndex(s => s.p === lo) : -1;
  const bar = q.map((s, k) => { const go = budSpring((f - 4 - k * 3) * 0.028), len = Math.max(0, wwRound((2 + (room - 2) * Math.abs(s.p) / most) * go)); return { go, y: y0 + k * rh, a: s.up ? 0 : right - len, b: s.up ? nameW + 4 + len : right }; });
  stkGrab();
  q.forEach((s, k) => {
    const { go, y, a, b } = bar[k];
    for (let x = Math.max(0, a); x < b; x++) {
      const v = b > a + 1 ? (x - a) / (b - a - 1) : 1, e = s.up ? v : 1 - v;
      for (let r = 0; r < bh; r++) {
        const z = (s.up ? x - tr(f / 2) : x + tr(f / 2)) + 1200 + (s.up ? 1 : -1) * Math.abs(r - tr(bh / 2));
        wwPx(x, y + r, mixC(0, s.c, (0.16 + 0.42 * e * e) * (z % 14 < 4 ? 1.5 : 1) * (r === bh - 1 ? 0.6 : 1)));
      }
    }
    if (b > a) for (let r = 0; r < bh; r++) for (let j = 0; j < 2; j++) wwPx(s.up ? b - 1 - j : a + j, y + r, j ? s.c : mixC(s.c, 0xFFFFFF, 0.55));
    if (noBud() || own(s)) return;
    if (k === best) { const walk = go < 0.97 && f < 34 + k * 3; stkMini(b + 1, y + bh - 12 - (walk ? 0 : tr(2.4 * Math.abs(Math.sin(f * 0.2)))), f, walk); }
  });
  if (worst >= 0 && !own(q[worst])) { const { go, y, a } = bar[worst]; stkCub(a - 12, y + bh, tr(f / 4) & 1 && go < 0.97); }
  wwShow();
  L('STOCKS', 1, 0, TH().acc);
  if (one) { const s = stkAsOf(one, best === 0 && bh < 12 && !noBud() ? 40 : 80); hlLine(s, W - 1 - hlLineW(s), 1, TH().dim); }
  q.forEach((s, i) => {
    const { y } = bar[i], [r, g, b] = hsvRGB(tr(f * 10 + i * 240) % 1536), ink = it.rainbow ? hexC(r << 16 | g << 8 | b) : it.fg;
    if (two) L(s.name, 2, y + 2, ink); else hlLine(stkShort(s.name), 2, y + 1 + (n === 4), ink);
    if (tall) hlLine(s.price, 2, y + 9 + two * 4, '#DCE1F0');
    if (own(s)) { const a = stkOwn(s), full = wwRound(2 + (room - 2) * Math.abs(s.p) / most); hlLine(a, s.up ? nameW + 7 + full : right - full - 3 - hlLineW(a), y + tr(bh / 2) - 3, TH().dim); }
    if (tall) hlFont(9, s.pct, W - 1 - big(s.pct), y + tr(bh / 2) + 6, hexC(s.c)); else stkLabel(s.pct, W - 1 - LW(s.pct), y + tr(bh / 2) - 4 + !curLabels, s.c);
  });
}
// ---------- One of them, in the scene of its day ----------
const [SS_UP, SS_GREAT, SS_DOWN, SS_BEAR, SS_FLAT] = [0, 1, 2, 3, 4];
const stkTo = (endX) => wwClamp(endX - 19, 0, W - 21);
const stkKind = (q) => Math.abs(q.p) < 0.1 ? SS_FLAT : q.p >= 2 ? SS_GREAT : q.p <= -2 ? SS_BEAR : q.up ? SS_UP : SS_DOWN;
const stkHash = (i) => { i = i * 7919 + 1301 | 0; return (i ^ i >> 7) & 1023; };
function stkDisc(cx, cy, r, c, below = SKY0) {
  for (let y = Math.max(below, tr(cy - r)); y <= cy + r && y < H; y++) for (let x = Math.max(0, tr(cx - r)); x <= cx + r && x < W; x++) if ((x - cx) ** 2 + (y - cy) ** 2 < r * r) wwPx(x, y, c);
}
const STK_BACK = [[0x001414, 0x00322D, 0x005A46], [0x0A0032, 0x280A78, 0x7814A0], [0x190014, 0x3C0523, 0x640F28], [0x190A00, 0x3C1400, 0x642300], [0x050F1E, 0x0F1E37, 0x1E375A]];
function stkBack(kind, night, n) {                // behind it: stars for the rocket, else the candles of a stock chart
  const s = STK_BACK[kind], dim = night ? 0.45 : 1, row = [];
  for (let y = SKY0; y < H; y++) {
    const g = tr((y - SKY0) / 3) * 3;
    row[y] = mixC(0, g < 6 ? mixC(0, s[0], (g + 2) / 8) : g < 18 ? mixC(s[0], s[1], (g - 6) / 12) : mixC(s[1], s[2], Math.min(1, (g - 18) / 12)), dim);
    for (let x = 0; x < W; x++) wwPx(x, y, row[y]);
  }
  if (kind === SS_GREAT) {
    for (let i = 0; i < 34; i++) {
      const h = stkHash(i), v = 1 + h % 3, x = (h + 4096 - tr(n * v * 0.8) % 1024) % 160 - 10, y = SKY0 + 2 + stkHash(i + 50) % 32;
      for (let k = 0; k < v * 2; k++) wwPx(x + k, y, mixC(mixC(0, 0xFFFFFF, (0.3 + v * 0.2) * dim), 0, k * 0.16));
    }
    return;
  }
  for (let x = 0; x < W; x++) {
    const X = x + tr(n / 6), id = tr(X / 10), m = X % 10, h = stkHash(id), mid = 42 + (kind === SS_UP ? 6 - tr(x / 11) : kind === SS_FLAT ? 0 : tr(x / 14) - 4) + h % 9 - 4, b = 3 + tr(h / 16) % 5, wick = b + 2 + tr(h / 128) % 4, tall = m === 4 ? wick : b;
    if (m < 1 || m > 7) continue;
    const c = kind === SS_UP ? (h % 4 ? STK_UP : STK_DOWN) : kind === SS_FLAT ? 0x82A0DC : h % 4 ? STK_DOWN : STK_UP;
    for (let y = Math.max(SKY0 + 1, mid - tall); y <= mid + tall && y < H; y++) wwPx(x, y, mixC(row[y], c, (Math.abs(y - mid) <= b ? 0.3 : 0.45) * dim));
  }
}
// Nobody wins: two buddies play tennis, the day's line is on the court.
function stkTennis(it, q, cw, endX, n) {
  const lx = wwClamp(cw + 7, 22, 44), rx = W - 25, T = 22, F = 55, net = tr((lx + rx + 21) / 2), j = n % T, back = tr(n / T) & 1, N = q.v.length, o = it.stk ??= { by: 0 };
  for (let y = F; y < H; y++) for (let x = 0; x < W; x++) wwPx(x, y, y === F || x === net ? 0xDCEBFF : mixC(0x1450A0, 0x0A2850, (y - F) / 8));
  for (let x = 0, was = -1; N > 1 && x <= endX; x++) {
    const f = x * (N - 1) / endX, i = Math.min(N - 2, tr(f)), v = q.v[i] + (q.v[i + 1] - q.v[i]) * (f - i), y = H - 2 - wwRound(v * 4 / 63);
    for (let k = was < 0 ? y : Math.min(y, was); k <= Math.max(y, was); k++) wwPx(x, k, v >= q.prev ? STK_UP : STK_DOWN);
    was = y;
  }
  for (let y = F - 13; y < F; y++) for (let x = net - 2; x <= net + 2; x++) wwPx(x, y, Math.abs(x - net) === 2 ? 0 : y < F - 11 ? 0xFFFFFF : (x + y) & 1 ? 0x8C96B4 : 0x141E32);
  o.n = n;
  for (let p = 0; p < 2; p++) {
    const mine = back === p, hits = mine && j < 7, ready = !mine && j > T - 7, hop = hits ? wwRound(3 * Math.sin(j * 0.45)) : 0, x = p ? rx : lx, y = F - 21 - hop;
    hlBuddy(o, { day: true, sleep: false, outfit: wgHolidays()[0], on: p ? { band: true } : {} }, x, y, n % 70 < 4 ? 'EYES_BLINK' : p ? 'EYES' : 'EYES_RIGHT', hits ? 'OH' : 'GRIN', false, hop > 1);
    stkArt(STK_RACKET, 8, p ? x - 7 + 2 * ready : x + 20 - 2 * ready, y + (hits ? -1 : ready ? 8 : 5), p);
  }
  const u = j / T, X = wwRound(back ? rx - 7 + (lx + 34 - rx) * u : lx + 27 + (rx - 34 - lx) * u), Y = 43 - wwRound(11 * 4 * u * (1 - u));
  for (let a = -3; a <= 3; a++) for (let b = -3; b <= 3; b++) { const A = Math.abs(a), B = Math.abs(b); if (A + B < 5) wwPx(X + a, Y + b, A + B === 4 || A === 3 || B === 3 ? 0 : a + b < -1 ? 0xFFFFD2 : 0xD2FF28); }
  return lx;
}
function stkHill(q, kind, night, ground, n) {
  const tall = night || bpArt || wgHolidays()[0] >= 0 ? 4 : 0, last = Math.max(14, tr(127 * q.part / 100)), amp = kind === SS_FLAT ? (noBud() ? 12 : 5) : noBud() ? 24 : last < 45 ? (kind === SS_GREAT ? 4 : 8) : kind === SS_GREAT ? 9 - tall : 14 - tall;
  const low = 61, old = low - wwRound(q.prev * amp / 63), dim = night ? 0.5 : 1, N = q.v.length;
  let was = -1;
  for (let x = 0; x < W; x++) {
    ground[x] = 63;
    if (x <= last && N > 1) {
      const f = x * (N - 1) / last, i = Math.min(N - 2, tr(f)), v = q.v[i] + (q.v[i + 1] - q.v[i]) * (f - i), y = low - wwRound(v * amp / 63), c = v >= q.prev ? STK_UP : STK_DOWN, top = was < 0 ? y : Math.min(y, was + 1);
      for (let k = y; k < H; k++) {
        const d = k - y; let b;
        if (kind === SS_DOWN && d > 1) { if (x % 9 < 2 || (x + k) % 9 === 0) wwPx(x, k, mixC(0, x % 9 === 0 ? 0xE1965A : 0x96552D, dim * (1 - d / 40))); continue; }   // the coaster's posts
        if (v >= q.prev) b = stkHash(x * 5 + k * 131) % 41 === 0 ? (x & 1 ? 0xFFE650 : 0xFF82B4) : mixC(tr((x + k * 2) / 7) & 1 ? 0x148C32 : 0x0A6428, 0x04280F, Math.min(1, d / 16));
        else b = mixC(k % 5 < 2 ? 0xB43C1E : k % 5 < 4 ? 0x821E14 : 0x500F14, 0x280508, Math.min(1, d / 18));
        wwPx(x, k, mixC(0, d < 2 ? c : b, dim));
      }
      for (let k = top; k < y; k++) wwPx(x, k, mixC(0, c, dim));
      if (was >= 0 && y < was - 1) for (let k = y; k < was; k++) wwPx(x, k, mixC(0, c, dim));
      ground[x] = Math.min(y, top); was = y;
    }
    if (x % 5 < 2) wwPx(x, old, mixC(0, 0xFFFFFF, night ? 0.4 : 0.8));   // the close before
  }
  if (!q.closed && was > 0) { const c = mixC(0, 0xFFFFFF, 0.55 + 0.45 * sin8(n * 9 & 255) / 255), e = Math.min(W - 2, last); for (let k = -1; k <= 1; k++) { wwPx(e + k, was, c); wwPx(e, was + k, c); } }
  return last;
}
function stkFireworks(k, ground) {
  for (let b = 0; k > 0 && b < 4; b++) {
    const j = k - b * 8, t = j % 36, id = b * 7 + tr(j / 36); if (j < 0 || t > 25) continue;
    const cx = 12 + stkHash(id) % 78, cy = 36 + stkHash(id + 9) % 9, r = 13 * (1 - Math.exp(-t * 0.16)), [R, G, B] = hsvRGB(tr(stkHash(id + 5) * 3 / 2)), c = R << 16 | G << 8 | B;
    for (let i = 0; i < 16; i++) for (let e = 0; e < 5; e++) {
      if (t > 14 && stkHash(i * 3 + e + t) % 12 < t - 14) continue;
      const a = i * (Math.PI / 8) + id, q = Math.max(0, r - e * 1.1), x = tr(cx + Math.cos(a) * q), y = tr(cy + Math.sin(a) * q * 0.8 + t * t * 0.007);
      if (y >= SKY0 && x >= 0 && x < W && y < ground[x]) wwPx(x, y, mixC(t < 4 || !e ? 0xFFFFFF : c, 0, e * 0.12));
    }
  }
}
function stkBuddy(it, q, kind, night, ground, endX, n) {
  const outfit = wgHolidays()[0], rocket = kind === SS_GREAT, car = kind === SS_DOWN, bed = night && !rocket && !car, bear = kind === SS_BEAR && !bed, ride = rocket || car, up = kind === SS_UP && !bed, golf = up && q.p < 1, pin = Math.max(27, Math.min(W - 5, endX - 3));
  const to = Math.min(golf ? Math.max(0, pin - 25) : stkTo(endX), ride || bed ? W - 27 : W), from = ride ? -34 : -22, all = Math.max(18, (to - from) / (ride ? 2.2 : 1.9)), t = bed ? 1 : n / all;
  const x = from + (to - from) * (ride ? 1 - (1 - wwClamp(t)) ** 2 : wwClamp(t)), there = t >= 1, walk = !there && !ride, bx = wwRound(x), k = bed ? n + 9 : there ? n - tr(all) : 0;
  const s = { day: true, sleep: false, outfit, on: rocket || (kind === SS_UP && q.p >= 1) ? { shades: true } : {} };
  let g = 63; for (let i = ride || bed ? 0 : 4; i < (ride || bed ? 22 : 16); i++) if (bx + i >= 0 && bx + i < W) g = Math.min(g, ground[bx + i]);
  if (rocket) g -= 1 + tr(sin8(n * 5 & 255) / 100);
  const o = it.stk ??= { by: 0 };
  o.by = n ? o.by + (g - o.by) * 0.4 : g; o.n = n;
  const foot = wwRound(o.by); let y = foot - 21 - (rocket ? 6 : car ? 3 : bed ? 1 : 0), eyes = walk ? 'EYES_RIGHT' : 'EYES', mouth = kind === SS_UP || rocket ? 'GRIN' : 'SMILE', dx = 0, air = false;
  if (rocket && !night) stkFireworks(k, ground);
  if (up && !golf) for (let i = 0, cx = 14; cx < endX - 6; i++, cx += 15) {   // the coins on the line
    const past = n - Math.ceil((cx - 12 - from) / 1.9); if (past > 6) continue;
    const r = past > 0 ? 2 : [2, 1, 0, 1][(tr(n / 4) + i) & 3], cy = Math.min(ground[cx], ground[cx + 2]) - 6 - (past > 0 ? past * 2 : 0);
    for (let a = -r - 1; a <= r + 1; a++) for (let b = -3; b <= 3; b++) {
      const A = Math.abs(a), B = Math.abs(b), edge = A > r || B === 3; if (edge && A + B > r + 2 + (r === 0)) continue;
      if (cy + b >= SKY0) wwPx(cx + a, cy + b, edge ? 0 : past > 3 ? 0xFFFFFF : r && a === 0 && B < 2 ? 0xC87D0A : a < 0 || !r ? 0xFFF08C : 0xFFC814);
    }
  }
  if (up && k > 3) for (let yy = SKY0 + 1; yy < H; yy++) for (let xx = 0; xx < W; xx++) if (yy < ground[xx] && tr(Math.atan2(yy - (y + 11), xx - (bx + 10)) * (8 / Math.PI) + n * 0.03 + 32) & 1) {   // it shines at the top
    const p = (yy * W + xx) * 4; wwPx(xx, yy, mixC(wwBuf[p] << 16 | wwBuf[p + 1] << 8 | wwBuf[p + 2], 0x28FF96, 0.28 * Math.min(1, (k - 3) / 10) * Math.min(1, (yy - SKY0) / 10)));
  }
  if (there && k > 2) {
    if (night) s.sleep = k > 5;
    else if (bear) { mouth = k % 40 < 20 ? 'WAVY' : 'OH'; eyes = 'EYES'; dx = tr(n / 2) & 1; }
    else if (rocket) eyes = 'EYES_HAPPY';
    else if (kind === SS_UP) { const j = Math.abs(Math.sin(k * 0.17)); y -= (outfit >= 0 ? 2 : 4) * j; air = j > 0.5; eyes = 'EYES_HAPPY'; }
    else { mouth = 'WAVY'; eyes = k % 50 < 4 ? 'EYES_BLINK' : k % 50 > 28 ? 'EYES_UP' : 'EYES'; }
  } else if (car || bear) mouth = 'OH';
  if (s.sleep) { eyes = 'EYES_BLINK'; mouth = n % 50 < 25 ? 'SMILE' : 'OH'; }
  const dot = (X, Y, c) => { if (X >= 0 && X < W && Y >= SKY0 && Y < ground[X]) wwPx(X, Y, c); };
  if (rocket && !(night && there)) {               // its smoke and flame
    for (let i = 5; i >= 0; i--) { const X = bx - 14 - i * 7 - (n * 2) % 7; if (X > -4 && X < W) stkDisc(X, Math.min(foot, ground[Math.max(0, X)]) - 5 + stkHash(i + tr(n / 4)) % 3, 3.4 - i * 0.4, mixC(0xC8C8E6, 0x28145A, i / 6)); }
    const f = 9 + stkHash(tr(n / 2)) % 5;
    for (let i = 0; i < f; i++) { const w = tr((f - i) * 3 / f); for (let j = -w; j <= w; j++) dot(bx - 5 - i, foot - 5 + j, i < 3 ? 0xFFFFC8 : i < tr(f * 2 / 3) ? (Math.abs(j) === w ? 0xFF8C14 : 0xFFDC32) : 0xFF4614); }
  }
  if (car && !there) for (let i = 0; i < 9; i++) { const d = (n * 2 + i * 5) % 18; dot(bx - 1 - d, foot - 1 - tr(d * (0.2 + i * 0.08) * (1 - d / 26)), i & 1 ? 0xFFF08C : 0xFF8C14); }   // sparks
  const fx = bx > 8 ? bx - 4 : bx + 24;
  if (up && !golf && k > 3 && fx < W) {            // its flag
    const h = wwRound(17 * budSpring((k - 3) * 0.05)), base = ground[fx];
    for (let r = 0; r < h; r++) for (let i = -1; i <= 1; i++) wwPx(fx + i, base - r, i ? 0 : 0xE6EBFF);
    if (h > 8) for (let i = 1; i < 12; i++) { const e = wwRound(1.2 * Math.sin(i * 0.7 + n * 0.35) * i / 11), X = fx > bx ? fx + i : fx - i, w = 7 - tr(i / 3); for (let r = -1; r <= w; r++) wwPx(X, base - h + 1 + r + e + tr(i / 6), r < 0 || r === w ? 0 : i > 3 && i < 7 ? 0xFFFFFF : 0x1EDC5A); }
  }
  if (golf) {                                      // the hole with its flag, the ball rolls ahead of it and drops in
    const base = ground[pin], go = wwClamp((n + 4) / all), X = Math.min(pin, x + 25 + 4 * Math.sin(go * 9));
    for (let i = -2; i <= 2; i++) wwPx(pin + i, base, 0);
    for (let r = 1; r < 22; r++) for (let i = -1; i <= 1; i++) wwPx(pin + i, base - r, i ? 0 : 0xFFFFFF);
    for (let i = 1; i < 12; i++) { const e = wwRound(1.2 * Math.sin(i * 0.6 + n * 0.3) * i / 11), a = tr(i / 2), b = 8 - tr(i / 3); for (let r = a - 1; r <= b; r++) wwPx(pin < W - 13 ? pin + i : pin - i, base - 21 + r + e, r < a || r === b ? 0 : 0xFF2832); }
    if (go < 1 && X > 0) { const X1 = wwRound(X), Y1 = ground[Math.min(X1, W - 1)] - 2 - tr(5 * (1 - go) * Math.abs(Math.sin(n * 0.32))); for (let a = -2; a <= 2; a++) for (let b = -2; b <= 2; b++) if (Math.abs(a) + Math.abs(b) < 4) wwPx(X1 + a, Y1 + b, Math.abs(a) === 2 || Math.abs(b) === 2 ? 0 : 0xFFFFFF); }
    if (k > 0 && k < 26) for (let i = 0; i < 12; i++) { const a = i * 0.52, d = 3 + k * 0.7, X1 = tr(pin + Math.cos(a) * d), Y1 = tr(base - 6 + Math.sin(a) * d * 0.8 + k * k * 0.012), c = WW_PARTY[1][i % 3]; dot(X1, Y1, c); dot(X1 + 1, Y1, c); }   // it's in
  }
  hlBuddy(o, s, bx + dx, wwRound(y), eyes, mouth, walk, air);
  if (golf) stkArt('aa....a....a.....a....a....a.....a....a....ww...ww', 5, bx + 18, wwRound(y) + 11 - (walk && tr(n / 4) & 1 ? 1 : 0));   // its club
  if (rocket) stkArt(STK_ROCKET, 28, bx - 4, foot - 9);
  if (car) stkArt(STK_CAR, 28, bx - 4, foot - 9);
  if (bed) stkArt(STK_BED, 28, bx - 4, foot - 9);
  if (bear) {                                      // behind it, or in front of it where there is no room yet
    const left = bx > 34 || to > 34, X = left ? bx - 30 + Math.min(3, tr(k / 10)) : wwRound(W + (bx + 24 - W) * budSmooth(n / 40)), run = left ? !there : n < 40, hop = run && tr(n / 3) & 1 ? 1 : 0, roar = !run && k % 24 < 8 ? 1 : 0;
    let G = 63; for (let i = 2; i < 22; i++) if (X + i >= 0 && X + i < W) G = Math.min(G, ground[X + i]);
    stkArt(STK_BEAR, 25, X, G - 15 - hop - roar, !left); stkArt(STK_PAWS[run ? tr(n / 3) & 1 : 2], 25, X, G - 3 - hop, !left);
    if (left) return X;
  }
  if ((car || bear) && !night && k > 14 && k % 34 < 16) { const Y = wwRound(y) + 3 + tr(k % 34 / 3); [0x82C8FF, 0xDCF0FF, 0x82C8FF].forEach((c, i) => wwPx(bx - 2, Y + i, c)); }
  return bx;
}
function stkEdged(s, x, y, c) {                   // small text over the scene
  for (let i = 0; i < 9; i++) if (i !== 4) hlLine(s, x + i % 3 - 1, y + tr(i / 3) - 1, '#000000');
  hlLine(s, x, y, c);
}
function stkPrice(it, p, n, t) {
  tctx.textBaseline = 'alphabetic'; const y = tr(11 + (17 + capOf()) / 2), len = p.length;
  if (it.font < 8 || n > 8 + len * 3) { drawStr(it, p, 1, y, t); return; }
  [...p].forEach((c, i) => {                 // its digits roll in
    const left = 8 + i * 3 - n;
    drawStr(it, left > 0 && /\d/.test(c) ? String((+c + left) % 10) : c, 1 + (i ? M(p.slice(0, i)) : 0), y - Math.max(0, Math.min(3, tr(left / 3))), t);
  });
}
function stkOne(it, q, n, t) {
  const ground = [], cw = hlLineW(q.chg), kind = stkKind(q), night = stkOld(q), end = Math.max(14, tr(127 * q.part / 100)); let at = W;
  stkGrab();
  if (it.effect === 'none') stkBack(kind, night, n);
  const tennis = kind === SS_FLAT && !night && !noBud(), endX = tennis ? end : stkHill(q, kind, night, ground, n);
  if (tennis) at = stkTennis(it, q, cw, endX, n); else if (!noBud()) at = stkBuddy(it, q, kind, night, ground, endX, n); else if (kind === SS_GREAT && !night) stkFireworks(n - 18, ground);
  wwShow();
  const under = tennis || stkTo(endX) - cw - 8 > 8, asOf = stkAsOf(q, W - 6 - LW(q.name));
  L(q.name, 1, 0, TH().acc); hlLine(asOf, W - 1 - hlLineW(asOf), 1, TH().dim);
  setF(9); const pw = M(q.pct); hlFont(9, q.pct, W - 1 - pw + wwRound(50 * (1 - budSpring(n * 0.045))), 22, hexC(q.c));
  if (!under || at > cw + 4) {   // the change, once the buddy is past it
    const x = under ? 2 : W - 2 - cw, y = under ? 31 : 25;
    stkEdged(q.chg, x, y, hexC(mixC(q.c, 0xFFFFFF, 0.35)));
  }
  setF(it.font >= 8 ? 10 : 2); if (M(q.price) > W - 6 - pw) setF(9);
  stkPrice(it, q.price, n, t);
}
// ---------- The week and the year ----------
const stkPct = (f) => (f < 0 ? '-' : '+') + Math.abs(f).toFixed(Math.abs(f) < 99.95 ? 1 : 0) + '%';
const stkToday = (q) => !stkOld(q) ? 'TODAY' : stkDays(q) > 6 ? 'DAY' : HL_DAY[new Date(q.at * 1000).getDay()].slice(0, 3);
function stkCard(it, q, n) {                      // three rows: the day, the week, the year
  const v = [q.p, q.wk, q.yt], names = [stkToday(q), 'WEEK', 'YEAR'], pw = hlLineW(q.price), nm = LW(q.name) + pw + 44 > W ? stkShort(q.name) : q.name, nw = LW(nm), asOf = stkAsOf(q, W - 14 - nw - pw);
  const rows = v.map((f, k) => { const down = k ? f < 0 : !q.up; setF(9); const s = k ? stkPct(f) : q.pct; return { down, c: down ? STK_DOWN : STK_UP, s, sw: M(s), y: 11 + k * 18, X: wwRound((1 - budSpring((n - 3 - k * 7) * 0.05)) * W) }; }), bh = 17;
  stkGrab();
  rows.forEach(({ down, c, y, X, sw }, k) => {
    for (let x = Math.max(0, X); x < W; x++) for (let r = 0; r < bh; r++) {
      const z = (down ? r : bh - r) + tr(Math.abs(x % 24 - 12) / 2) + 60 + tr(n / 3);
      wwPx(x, y + r, mixC(0, c, (0.07 + 0.17 * Math.max(0, (x - 20) / 108)) * (z % 12 < 4 ? 1.45 : 1) * (r === 0 || r === bh - 1 ? 0.5 : 1)));
    }
    for (let r = 0; r < bh; r++) for (let j = 0; j < 2; j++) wwPx(X + j, y + r, c);
    const bx = X + 50; if (bx > W - 12 || sw > W - 66) return;
    if (noBud()) { for (let r = 0; r < 5; r++) for (let i = -r; i <= r; i++) wwPx(bx + 5 + i, down ? y + 10 - r : y + 6 + r, c); }
    else if (down) stkCub(bx, y + bh - 2, false);
    else stkMini(bx, y + bh - 14 - tr(2.6 * Math.abs(Math.sin((n + k * 9) * 0.2))), n, false);
  });
  wwShow();
  L(nm, 1, 0, TH().acc); hlLine(q.price, nw + 7, 1, it.fg); hlLine(asOf, W - 1 - hlLineW(asOf), 1, TH().dim);
  rows.forEach(({ c, y, X, s, sw }, k) => { stkLabel(names[k], X + 5, y + 4, 0xE6EBFF); hlFont(9, s, X + W - 2 - sw, y + 14, hexC(c)); });
}
// The camera pulls back: today's line shrinks into the week's, that into the year's, the percent counts along.
const stkYearDays = (q) => { const d = new Date(q.at * 1000); return tr(Math.round((new Date(d.getFullYear(), d.getMonth(), d.getDate()) - new Date(d.getFullYear(), 0, 1)) / 864e5) * 5 / 7) + 1; };
const stkCanZoom = (q) => q.more && q.at && q.v.length > 1 && q.wv.length > 2 && q.yv.length > 2 && stkYearDays(q) > 7;
function stkAgo(q, t, days) {
  const s = t <= 1 ? 0 : t <= 5 ? 1 : 2, v = [q.v, q.wv, q.yv][s], n = v.length, f = (1 - wwClamp(t / [1, 5, days][s])) * (n - 1), i = Math.min(n - 2, tr(f));
  return (v[i] + (v[i + 1] - v[i]) * (f - i) - v[n - 1]) * q.span[s] / 63;
}
function stkZoom(it, q, n, t) {
  const STAY = 34, MOVE = 24, endX = 104, top = 35, low = 61, days = stkYearDays(q), z1 = budSmooth((n - STAY) / MOVE), z2 = budSmooth((n - STAY * 2 - MOVE) / MOVE), win = Math.exp(z1 * Math.log(5) + z2 * Math.log(days / 5));
  const part = z2 >= 0.5 ? 2 : z1 >= 0.5 ? 1 : 0, still = (z1 <= 0 || z1 >= 1) && (z2 <= 0 || z2 >= 1), base = stkAgo(q, win, days), v = [];
  for (let x = 0; x <= endX; x++) v[x] = stkAgo(q, win * (endX - x) / endX, days);
  const lo = Math.min(base, ...v), hi = Math.max(lo + 0.01, base, ...v), pc = !still ? 100 / (1 + Math.max(-99, base) / 100) - 100 : part === 2 ? q.yt : part ? q.wk : q.p;
  const down = still && !part ? !q.up : pc < 0, c = down ? STK_DOWN : STK_UP, Y = (f) => low - wwRound((f - lo) / (hi - lo) * (low - top)), start = Y(base);
  stkGrab();
  if (it.effect === 'none') for (let y = SKY0; y < H; y++) { const b = mixC(0, down ? 0x4B0F1E : 0x003C46, (y - SKY0) / 40); for (let x = 0; x < W; x++) wwPx(x, y, b); }
  for (let set = 0; set < 2; set++) {             // a line for every day, then one for every month
    const a = set ? z2 : z1 * (1 - z2), step = set ? 21 : 1; if (a <= 0) continue;
    for (let d = step; d <= win && d < step * 13; d += step) for (let y = SKY0 + 2; y < H; y += 2) wwPx(endX - wwRound(d / win * endX), y, mixC(0x0A1E28, 0xA0C8E6, 0.55 * a));
  }
  let was = Y(v[0]);
  for (let x = 0; x <= endX; x++) {
    const g = Y(v[x]), k = v[x] >= base ? STK_UP : STK_DOWN;
    for (let y = Math.max(g, was) + 1; y < H; y++) wwPx(x, y, mixC(0, k, 0.42 * (1 - (y - g) / 34)));
    for (let y = Math.min(g, was); y <= Math.max(g, was); y++) wwPx(x, y, k);
    if (x % 5 < 2) wwPx(x, start, 0xDCE6FF);
    was = g;
  }
  if (noBud()) { for (let k = -1; k <= 1; k++) { wwPx(endX + k, was, 0xFFFFFF); wwPx(endX, was + k, 0xFFFFFF); } }
  else if (z1 < 0.9) {
    const o = it.stk ??= { by: 0 }; o.n = n;
    hlBuddy(o, { day: true, sleep: false, outfit: wgHolidays()[0], on: {} }, endX - 10, Math.max(27, Math.min(was, 58) - 21 - tr(down ? 0 : 2 * Math.abs(Math.sin(n * 0.17)))), down ? 'EYES' : 'EYES_HAPPY', down ? 'WAVY' : 'GRIN', false, false);
  } else stkMini(endX - 5, Math.max(28, was - 12), n, false);
  wwShow();
  const asOf = stkAsOf(q, W - 6 - LW(q.name)), name = part === 2 ? 'THIS YEAR' : part ? 'THIS WEEK' : stkToday(q), s = still && !part ? q.pct : stkPct(pc);
  L(q.name, 1, 0, TH().acc); hlLine(asOf, W - 1 - hlLineW(asOf), 1, TH().dim);
  stkEdged(name, 2, 30, '#FFFFFF');
  setF(9); hlFont(9, s, W - 1 - M(s), 22, hexC(c));
  setF(it.font >= 8 ? 10 : 2); if (M(q.price) > W - 56) setF(9);
  stkPrice(it, q.price, n, t);
}
function drawStocksNew(it, list, t) {
  const q = list.map(stkRead), N = q.length, pages = N > 1 && it.view !== 'each' ? Math.ceil(N / 5) : 0, each = N < 2 || it.view !== 'board';
  let steps;                                      // the pages of the board, then each one's scene, its week and year (the first one: the camera pulls back)
  for (let more = each && (card.stocks >= 3 || card.fw === '?'); ; more = false) {
    steps = Array.from({ length: pages }, (_, i) => ['b', i]);
    if (each) q.forEach((s, i) => { steps.push(['s', i]); if (more && s.more) steps.push([!i && stkCanZoom(s) ? 'z' : 'c', i]); });
    if (!more || !it.secs || tr(it.secs * 1000 / steps.length) >= 3000) break;   // its own time is too short for them
  }
  const own = it.secs ? Math.max(3000, tr(it.secs * 1000 / steps.length)) : 0;
  if (own && own < STK_ZOOM) steps.forEach(s => { if (s[0] === 'z') s[0] = 'c'; });
  const len = ([k]) => own || { b: STK_BOARD, s: STK_EACH, c: STK_CARD, z: STK_ZOOM }[k];
  let ms = Math.max(0, t) % steps.reduce((a, s) => a + len(s), 0), k = 0; while (ms >= len(steps[k])) ms -= len(steps[k++]);
  const [kind, i] = steps[k], n = tr(ms / 40);
  if (kind === 'b') stkBoard(it, q, q.slice(tr(i * N / pages), tr((i + 1) * N / pages)), n, t);
  else if (kind === 'c') stkCard(it, q[i], n); else if (kind === 'z') stkZoom(it, q[i], n, t); else stkOne(it, q[i], n, t);
}
