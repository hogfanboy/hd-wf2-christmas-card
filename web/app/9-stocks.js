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
const stkOwn = (q, room) => q.closed || stkDays(q) ? stkAsOf(q, room) : stkAsOf({ ...q }, 99).replace(/^AS OF | .M$/g, '');   // "2:05": the header says the rest
function stkMain(q) {                             // the time at the top of the list: the one most of them have
  let m = null, most = 0;
  for (const a of q) { const n = q.filter(k => stkSame(a, k)).length; if (n > most || (n && n === most && a.at > m.at)) { most = n; m = a; } }
  return m;
}
const stkGrab = () => wwBuf.set(tctx.getImageData(0, 0, W, H).data);
const stkLabel = (s, x, y, c) => L(s, x, y, hexC(c));
const budSmooth = (t) => { t = wwClamp(t); return t * t * (3 - 2 * t); };
const budSpring = (t) => t <= 0 ? 0 : 1 - Math.exp(-6.72 * t) * (Math.cos(14.52 * t) + 0.42 / 0.9075 * Math.sin(14.52 * t));   // 0 -> 1 with a bouncy overshoot
// ---------- Drawing ----------
// Pictures (9-stockart.js, tools/make-stockart.py), sticks and arms, all with a black edge. Nothing is drawn above row stkTop.
let stkTop = SKY0;
const stkAt = (x, y) => { const o = (y * W + x) * 4; return wwBuf[o] << 16 | wwBuf[o + 1] << 8 | wwBuf[o + 2]; };
const stkDot = (x, y, c) => { if (y >= stkTop && y < H && x >= 0 && x < W) wwPx(x, y, c); };
const stkMix = (x, y, c, a) => { if (x >= 0 && x < W && y >= 0 && y < H) wwPx(x, y, mixC(stkAt(x, y), c, a)); };
const stkText = (f) => { wwShow(); f(); stkGrab(); };   // small letters go on the canvas, everything else into the buffer
const stkPics = {};                               // unpacked: a color or -1 per LED
function stkPic(id, x, y, flip) {
  if (noBud()) return;
  const [w, h] = STK_PIC[id], c = stkPics[id] ??= [...atob(STK_PIC[id][2])].flatMap(ch => { const b = ch.charCodeAt(0), k = b & 63; return Array((b >> 6) + 1).fill(k ? parseInt(STK_PAL.substr(k * 6 - 6, 6), 16) : -1); });
  for (let pass = 0; pass < 2; pass++) for (let i = 0; i < w * h; i++) {
    if (c[i] < 0) continue;
    const X = x + (flip ? w - 1 - i % w : i % w), Y = y + tr(i / w);
    if (pass) stkDot(X, Y, c[i]); else { stkDot(X - 1, Y, 0); stkDot(X + 1, Y, 0); stkDot(X, Y - 1, 0); stkDot(X, Y + 1, 0); }
  }
}
function stkStick(x0, y0, x1, y1, r, lit, c, dark) {   // r thick, lit from the top left
  const vx = x1 - x0, vy = y1 - y0, l2 = vx * vx + vy * vy + 0.001;
  for (let pass = 0; pass < 2; pass++) for (let y = Math.floor(Math.min(y0, y1) - r - 1); y <= Math.max(y0, y1) + r + 1; y++) for (let x = Math.floor(Math.min(x0, x1) - r - 1); x <= Math.max(x0, x1) + r + 1; x++) {
    const qx = x - x0, qy = y - y0, t = wwClamp((qx * vx + qy * vy) / l2), ex = qx - vx * t, ey = qy - vy * t, d = Math.hypot(ex, ey);
    if (!pass) { if (d <= r + 1) stkDot(x, y, 0); } else if (d <= r) { const s = (-ex * 0.5 - ey) / r; stkDot(x, y, s > 0.45 ? lit : s < -0.45 ? dark : c); }
  }
}
function stkArm(x0, y0, x1, y1) { const f = bpColor(0, 0xFF9614); stkStick(x0, y0, x1, y1, 1.3, mixC(f, 0xFFFFFF, 0.45), f, mixC(f, 0x641E00, 0.4)); }   // the buddy's arm, in the color of its feet
// Big numbers with a solid side to the lower right and a black line around it all, light at the top, deeper at the bottom.
const stkInkOf = (c) => [c, digitLow(c), digitSide(c)], stkRGB = ([r, g, b]) => r << 16 | g << 8 | b;
function stkSolid(s, x, base, side, ink, rainbow, up, t) {
  const cap = PJFont.SIZES[curPJ][0], gap = PJFont.font(curPJ).gap, top = base - cap - 4, R = cap + 12, g = new Uint8Array(W * R), d = new Uint8Array(W * R), lit = [];
  const G = (a, X, Y) => X >= 0 && X < W && Y >= 0 && Y < R ? a[Y * W + X] : 0;
  let X = x;
  [...s].forEach((ch, k) => { PJFont.draw(curPJ, ch, X, base - (up ? up[k] : 0), (px, py) => { if (px >= 0 && px < W && py >= top && py < top + R) { g[(py - top) * W + px] = 1; lit.push([k, px, py]); } }); X += PJFont.width(curPJ, ch) + gap; });
  for (let y = 0; y < R; y++) for (let i = 0; i < W; i++) {   // d: the side. Inside a letter (8, 0, 6) it is only 1 LED deep, so the hole stays open
    const a = G(g, i - 1, y - 1), b = side > 1 && G(g, i - 2, y - 2); if (!(a || b) || G(g, i, y)) continue;
    let l = 0, r = 0, u = 0, o = 0; for (let k = 1; k < 6; k++) { l |= G(g, i - k, y); r |= G(g, i + k, y); } for (let k = 1; k < 9; k++) { u |= G(g, i, y - k); o |= G(g, i, y + k); }
    const hole = l & r & u & o; if ((a || !hole) && (hole || !G(g, i + 1, y))) d[y * W + i] = 1;
  }
  for (let y = 0; y < R; y++) for (let i = 0; i < W; i++) {
    if (G(g, i, y)) continue;
    let e = 0; for (let j = -1; j <= 1; j++) for (let k = -1; k <= 1; k++) e |= G(g, i + k, y + j) | G(d, i + k, y + j);
    if (e && top + y >= 0 && top + y < H) wwPx(i, top + y, G(d, i, y) ? ink[2] : 0);
  }
  for (const [k, px, py] of lit) {
    const c = rainbow ? stkInkOf(stkRGB(hsvRGB((tr(t / 4) + k * 120) % 1536))) : ink;
    if (py >= 0 && py < H) wwPx(px, py, digitFront(c[0], c[1], wwClamp((py + (up ? up[k] : 0) - base + cap) / (cap - 1))));
  }
}
function stkPctText(s, x, up, top = 11) { setF(9); stkSolid(s, x, top + PJFont.SIZES[9][0], 1, up ? [STK_UP, 0x14B450, 0x04401C] : [0xFF505A, 0xE1283C, 0x5A0614]); }   // a percent: green or red

const SW_INK = { 1: 0xFFE678, 2: 0xFFC828, 3: 0xE1910F, k: 0, w: 0xFFFFFF, m: 0x82001E, t: 0xFF6E8C, D: 0xFF9614, d: 0xD26400, p: 0xFF7850 };
const SW_ART = { BODY: [11, '...12222....111222222..112222222.11222222223122222222232222222223322222222233.222222333..222233333....33333...'], TOP: [1, ''], EYES: [7, 'wk...wkkk...kkkk...kk'], HAPPY: [9, '.k.....k.k.k...k.k'], GRIN: [5, 'mmmmm.ttt.'] };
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
// The board is a race: a row for each, green for a gain with the small buddy in it, red for a loss with a bear, from the
// checkered start towards the finish. How far = how big the move is, all on one scale.
function stkBoard(it, all, q, f) {
  const n = q.length, one = stkMain(all), two = n < 3, tall = n < 4, rh = two ? 26 : tall ? 18 : n === 4 ? 13 : 11, y0 = 65 - n * rh, bh = rh - 1, big = (s) => { setF(9); return M(s); };
  const nameW = Math.max(...q.map(s => Math.max(two ? LW(s.name) : hlLineW(stkShort(s.name)), tall ? hlLineW(s.price) : 0))), pctW = Math.max(...q.map(s => tall ? big(s.pct) : LW(s.pct)));
  let most = 0.5, far = 0; q.forEach((s, k) => { if (Math.abs(s.p) > most) { most = Math.abs(s.p); far = k; } });
  const a = nameW + 5, b = W - pctW - 5, r0 = a + 3, room = Math.max(0, b - 2 - r0 - 10);   // the start, the finish, how far one can run
  L('STOCKS', 1, 0, TH().acc); stkTop = 0;
  if (one) { const s = stkAsOf(one, 80); hlLine(s, W - 1 - hlLineW(s), 1, TH().dim); }
  stkGrab();
  for (let k = 0; k < n; k++) for (let r = 0; r < bh; r++) {
    const y = y0 + k * rh + r, c = q[k].up ? 0x1EC85A : 0xE6283C, edge = !r || r === bh - 1, name = mixC(0, c, !r ? 0.34 : r === bh - 1 ? 0.12 : 0.26 - r * 0.12 / bh), lane = mixC(0, c, edge ? 0.10 : 0.15);
    for (let x = 0; x < b; x++) wwPx(x, y, x < a ? name : lane);
    for (let i = 0; i < 3; i++) { wwPx(a + i, y, (i + y) & 1 ? 0xF0F5FF : 0x141823); wwPx(b - i, y, (i + y) & 1 ? 0xF0F5FF : 0x141823); }
  }
  q.forEach((s, k) => {
    const y = y0 + k * rh, c = s.up ? 0x28DC64 : 0xFF3C4B, go = budSpring((f - 4 - k * 3) * 0.028), len = wwClamp(wwRound(room * Math.abs(s.p) / most * go), 0, room), e = r0 + len, own = s.at && !stkSame(one, s);
    for (let r = 1; r < bh - 1; r++) {
      const ink = r === 1 ? mixC(c, 0xFFFFFF, 0.45) : r >= bh - 3 ? mixC(c, 0, 0.45) : c;
      for (let x = r0; x < e + 3; x++) wwPx(x, y + r, mixC(0, ink, (0.30 + 0.54 * (x - r0 + 1) / (len + 3)) * ((x - tr(f / 2) + 1200 - Math.abs(r - tr(bh / 2))) % 9 < 3 ? 1.18 : 0.92)));   // arrows run along it
    }
    const ink = it.rainbow ? hexC(stkRGB(hsvRGB((f * 10 + (all.indexOf(s)) * 240) % 1536))) : it.fg, nm = two ? s.name : stkShort(s.name);
    stkText(() => {
      for (let p = 1; p >= 0; p--) {               // with a shadow
        const ny = y + (two ? 3 : tall ? 1 : 2 + (n === 4)) + p; (two ? L : hlLine)(nm, 2 + p, ny, p ? '#000000' : ink);
        if (tall) hlLine(s.price, 2 + p, y + (two ? 15 : 9) + p, p ? '#000000' : '#DCE1F0');
      }
      if (!tall) stkLabel(s.pct, W - 1 - LW(s.pct), y + tr(bh / 2) - 4 + !curLabels, s.up ? 0x3CF078 : 0xFF5A64);
      if (own) { const o = stkOwn(s, Math.min(25, b - r0 - 4)); stkEdged(o, b - 4 - hlLineW(o), y + tr(bh / 2) - 3, TH().dim); }   // its own time, in the lane
    });
    if (tall) stkPctText(s.pct, W - 2 - big(s.pct), s.up, y + tr(bh / 2) - 5);
    if (own) return;
    if (noBud()) { for (let r = 0; r < bh; r++) for (let j = 1; j < 3; j++) wwPx(e + j, y + r, j === 2 ? c : mixC(c, 0xFFFFFF, 0.55)); return; }
    const walk = go < 0.97, hop = walk || k === far ? tr(2.2 * Math.abs(Math.sin((f + k * 5) * 0.3))) : +((f + k * 11) % 40 < 5);
    if (s.up) stkMini(e - 1, y + bh - 12 - hop, f + k * 3, walk); else stkPic(tr((f + k * 3) / 4) & 1 && walk ? 'CUB1' : 'CUB0', e, y + bh - 12 - hop, false);
  });
  stkTop = SKY0; wwShow();
}

// ---------- One of them ----------
// Every kind of day has its own scene (stkKind) in front of the day's real prices (see xstocks.ino).
const [SS_UP, SS_GREAT, SS_DOWN, SS_BEAR, SS_FLAT] = [0, 1, 2, 3, 4];
const stkKind = (q) => Math.abs(q.p) < 0.1 ? SS_FLAT : q.p >= 2 ? SS_GREAT : q.p <= -2 ? SS_BEAR : q.up ? SS_UP : SS_DOWN;
const stkHash = (i) => { i = i * 7919 + 1301 | 0; return (i ^ i >> 7) & 1023; };
const STK_BACK = [[0x00140F, 0x003C2A, 0x006E46], [0x0C0032, 0x320A82, 0x8C1EB4], [0x1E0014, 0x500A2A, 0x8C1432], [0x1E0800, 0x501400, 0x962800], [0x06101E, 0x10284B, 0x1E4678]];
// o, one picture: g the line's row in every column, up: above the close before there, row the color behind, endX now, n, tall: it wears a hat or has ears, s the buddy
function stkBack(q, o, kind, night) {
  const s = STK_BACK[kind];
  for (let y = SKY0 - 1; y < H; y++) {
    const v = (y - SKY0 + 1) / 37;
    o.row[y] = mixC(0, v < 0.25 ? mixC(0, s[0], v * 4) : v < 0.6 ? mixC(s[0], s[1], (v - 0.25) / 0.35) : mixC(s[1], s[2], (v - 0.6) / 0.4), night ? 0.28 : 1);
    for (let x = 0; x < W; x++) wwPx(x, y, o.row[y]);
  }
  if (kind === SS_GREAT && !night) {              // stars, they fly past the rocket
    for (let i = 0; i < 40; i++) {
      const h = stkHash(i), v = 1 + h % 3, x = (h + 4096 - o.n * v % 1024) % 160 - 10, y = SKY0 + 2 + stkHash(i + 50) % 33;
      for (let k = 0; k < v * 2; k++) stkMix(x + k, y, 0xFFFFFF, (0.25 + v * 0.2) * (1 - k / (v * 2)));
    }
    return;
  }
  const N = q.v.length; if (N < 6 || o.endX < 30) return;
  const K = Math.max(1, wwRound(10 * q.part / 100));
  for (let k = 0; k < K; k++) {                   // the bars, they grow one after the other
    const b = tr((k + 1) * (N - 1) / K), x0 = tr(k * (o.endX + 1) / K) + 1, x1 = tr((k + 1) * (o.endX + 1) / K) - 2;
    const t = 63 - wwRound((8 + wwRound(q.v[b] * 24 / 63)) * wwClamp((o.n - k) / 6)), d = night ? 0.4 : 0.8, c = q.v[b] >= q.prev ? STK_UP : STK_DOWN, lit = mixC(c, 0xFFFFFF, 0.35);
    for (let y = t; y < H; y++) { const f = 0.42 * (1 - (y - t) / 34) * d; if (f > 0) for (let x = x0; x <= x1; x++) stkMix(x, y, y === t || x === x0 ? lit : c, y === t ? 0.62 * d : x === x1 ? f * 0.5 : f); }
  }
}
function stkGround(q, o, low, amp) {              // the day's line between rows low - amp and low; past now it stays level
  const N = q.v.length;
  for (let x = 0; x < W; x++) {
    if (N < 2) { o.g[x] = low; o.up[x] = q.up; continue; }
    const f = Math.min(x, o.endX) * (N - 1) / o.endX, i = Math.min(N - 2, tr(f)), v = q.v[i] + (q.v[i + 1] - q.v[i]) * (f - i);
    o.g[x] = low - wwRound(v * amp / 63); o.up[x] = v >= q.prev;
  }
}
function stkGlow(o, dim, live) {                  // the line itself; live: a cross blinks at now
  for (let x = 0; x <= o.endX; x++) {
    const c = mixC(0, o.up[x] ? 0x46FF82 : 0xFF5A5F, dim), g = o.g[x], p = x ? o.g[x - 1] : g;
    for (let y = Math.min(g, p + (p < g)); y <= Math.max(g, p - (p > g)); y++) stkDot(x, y, c);
    stkMix(x, g + 1, c, 0.55); stkMix(x, g - 1, c, 0.28);
  }
  if (!live) return;
  const a = 0.5 + 0.5 * sin8(o.n * 9) / 255, y = o.g[o.endX];
  for (let k = -2; k <= 2; k++) { const f = Math.abs(k) === 2 ? a * 0.4 : a; stkMix(o.endX + k, y, 0xFFFFFF, f); stkMix(o.endX, y + k, 0xFFFFFF, f); }
}
const stkBuddy = (o, x, y, eyes, mouth, walk, air, on = {}) => hlBuddy(o, { ...o.s, on }, x, y, eyes, mouth, walk, air);
function stkBurst(o, t, id) {                     // a firework: rays of sparks with bright ends
  if (t < 0 || t > 30) return;
  const cx = [46, 22, 112, 60, 12, 36][id % 6], cy = [43, 47, 38, 40, 44, 41][id % 6], c = [0x50E6FF, 0xFFD23C, 0xFF64B4, 0x78FF8C][id & 3], r = 13 * (1 - Math.exp(-t * 0.17)), fade = t < 14 ? 1 : 1 - (t - 14) / 17;
  for (let i = 0; i < 14; i++) {
    const a = i * (2 * Math.PI / 14) + id * 0.7, ca = Math.cos(a), sa = Math.sin(a);
    for (let e = 0; e < 6; e++) {
      if (t > 12 && (stkHash(i * 5 + e * 3 + tr(t / 2) + id) & 15) < t - 13) continue;
      const q = r * (i & 1 ? 0.68 : 1) - e * 1.5; if (q < 1) continue;
      const x = wwRound(cx + ca * q), y = wwRound(cy + sa * q * 0.9 + t * t * 0.006); if (y < SKY0 + 1 || x < 0 || x >= W || y >= o.g[x]) continue;
      stkMix(x, y, e === 0 ? 0xFFFFFF : e & 1 ? c : mixC(c, 0xFFFFFF, 0.5), (e === 0 ? 1 : 1 - e * 0.15) * fade);
    }
  }
  if (t < 5) for (let j = -2; j <= 2; j++) for (let i = -2; i <= 2; i++) if (Math.abs(i) + Math.abs(j) < 4 - tr(t / 2)) stkDot(cx + i, cy + j, 0xFFFFFF);
}
const stkFireworks = (o) => { for (let i = 0; i < 3; i++) { const t = o.n - 26 - i * 13; if (t >= 0) stkBurst(o, t % 39, tr(t / 39) * 3 + i); } };
function stkPuff(cx, cy, r, lit, dark) {          // smoke, dust: a ball in four tones
  for (let y = Math.floor(cy - r); y <= cy + r; y++) for (let x = Math.floor(cx - r); x <= cx + r; x++) {
    const dx = x - cx, dy = y - cy, d = dx * dx + dy * dy; if (d > r * r) continue;
    stkDot(x, y, mixC(dark, lit, Math.floor(wwClamp(0.5 + (-dx * 0.4 - dy * 0.7) / r * 0.6 + Math.sqrt(r * r - d) / r * 0.15) * 4) / 4));
  }
}
function stkGolf(q, o) {
  const n = o.n, pin = 111, bx = 52, hit = 30, land = 62, hole = 80, sin = Math.sin;
  stkGround(q, o, 61, 9);
  for (let x = 0; x < W; x++) for (let y = o.g[x]; y < H; y++) {   // the grass, mown in stripes, with flowers
    const d = y - o.g[x]; stkDot(x, y, !d ? 0x46D25A : d > 2 && stkHash(x * 5 + y * 131) % 53 === 0 ? (x & 1 ? 0xFFE650 : 0xFF96C8) : mixC(tr((x + d * 2) / 9) & 1 ? 0x1EAA3C : 0x128232, 0x032D12, Math.min(1, d / 15)));
  }
  for (let x = Math.max(pin - 12, o.endX + 1); x < W; x++) for (let y = o.g[x]; y < o.g[x] + 3 && y < H; y++) stkDot(x, y, y === o.g[x] ? 0x8CFF78 : 0x50C850);   // the green
  stkGlow(o, 1, !q.closed);
  const base = o.g[pin], foot = o.g[bx + 10] + 1, tee = bx + 26;
  for (let i = -2; i <= 2; i++) { stkDot(pin + i, base, 0); stkDot(pin + i, base + 1, Math.abs(i) < 2 ? 0x041E0A : 0); }   // the hole and its flag
  for (let r = 1; r < 25; r++) for (let i = -1; i <= 1; i++) stkDot(pin + i, base - r, i ? 0 : r % 8 < 4 ? 0xFFFFFF : 0xC8D2E6);
  for (let i = 1; i < 14; i++) {
    const w = sin(i * 0.6 - n * 0.35) * i / 12, e = wwRound(1.5 * w), a = tr(i * 2 / 5), b = 10 - tr(i * 2 / 5);
    for (let r = a - 1; r <= b; r++) stkDot(pin + i, base - 24 + r + e, r < a || r === b || i === 13 ? 0 : w > 0.25 ? 0xFF6450 : w < -0.25 ? 0xB40A1E : 0xF0283C);
  }
  // the swing: arm and club turn around the shoulder, a = from straight down towards the flag
  const a = n <= 14 ? 0.7 + 0.05 * sin(n * 0.5) : n <= 25 ? 0.7 - 2.85 * budSmooth((n - 14) / 11) : n <= hit ? -2.15 + 2.85 * (n - 25) / (hit - 25) : 0.7 + 1.8 * budSmooth((n - hit) / 6);
  const won = n > hole, hop = won ? Math.abs(sin((n - hole) * 0.2)) : 0, ty = o.g[tee] - 2, gy = o.g[pin - 11] - 2, y = foot - 21 - wwRound(5 * hop);
  const fly = (u) => [tee + (pin - 11 - tee) * u, ty + (gy - ty) * u - 76 * u * (1 - u)];
  let [X, Y] = [tee, ty];                         // the ball
  if (n > hit && n <= land) [X, Y] = fly((n - hit) / (land - hit));
  else if (n > land) { const u = wwClamp((n - land) / (hole - land)); X = pin - 11 + 11 * u; Y = o.g[tr(X)] - 2 - 4 * Math.abs(sin(u * 6)) * (1 - u); }
  if (n > hit && n < land + 12) for (let i = 2; i < 22; i += 2) { const u = (n - hit - i) / (land - hit); if (u > 0 && u < 1) { const [fx, fy] = fly(u); stkMix(wwRound(fx), Math.max(SKY0 + 1, wwRound(fy)), 0xFFFFFF, 0.75 - i * 0.03); } }
  const sx = bx + 17, sy = y + 12, ca = Math.cos(a), sa = sin(a), hx = sx + 5 * sa, hy = sy + 5 * ca, ex = sx + 13 * sa, ey = sy + 13 * ca;
  const club = () => { stkStick(hx, hy, ex, ey, 0.5, 0xFFFFFF, 0xDCE6FF, 0x96A0BE); stkStick(ex, ey, ex + 2 * ca, ey - 2 * sa, 1, 0xFFFFFF, 0xC8D2E6, 0x8C96B4); stkArm(sx, sy, hx, hy); };
  if (!won && a < 0.3) club();                    // behind it
  stkBuddy(o, bx, y, won ? 'EYES_HAPPY' : n > hit ? 'EYES_UP' : n % 60 < 4 ? 'EYES_BLINK' : 'EYES_RIGHT', won || n <= hit ? 'GRIN' : 'OH', false, hop > 0.5);
  if (won) { stkArm(bx + 2, y + 11, bx - 3, y + 6); stkArm(bx + 17, y + 11, bx + 22, y + 6); } else if (a >= 0.3) club();
  if (!won) for (let b = -2; b <= 2; b++) for (let c = -2; c <= 2; c++) if (Math.abs(b) + Math.abs(c) < 4) stkDot(wwRound(X) + b, wwRound(Y) + c, Math.abs(b) === 2 || Math.abs(c) === 2 ? 0 : b + c > 0 ? 0xBEC8DC : 0xFFFFFF);
  const k = n - hole;
  if (k > 0 && k <= 40) for (let i = 0; i < 22; i++) {   // it's in
    const d = -Math.PI * (0.08 + 0.84 * (i / 21)), v = (1.1 + stkHash(i) % 100 / 90) * k, x = wwRound(pin + Math.cos(d) * v * 0.75), yy = wwRound(base - 6 + sin(d) * v * 0.8 + k * k * 0.03);
    if (x < 0 || x >= W || yy >= o.g[x]) continue;
    const c = stkRGB(hsvRGB(i * 211 % 1536)); stkDot(x, yy, c); if ((tr(k / 3) + i) & 1) stkDot(x + 1, yy, c); else stkDot(x, yy + 1, c);
  }
}
function stkCoin(cx, cy, turn, spark) {           // seven LEDs high, turning
  const r = [3.4, 2.6, 1.3, 0.4, 1.3, 2.6][turn % 6], inn = Math.max(0.2, r - 0.9), X = wwRound(cx), Y = wwRound(cy);
  for (let p = 0; p < 2; p++) for (let j = -4; j <= 4; j++) for (let i = -5; i <= 5; i++) {
    const a = i / (r + (p ? 0.3 : 1.3)), b = j / (p ? 3.3 : 4.3); if (a * a + b * b > 1) continue;
    stkDot(X + i, Y + j, !p ? 0 : (i / inn) ** 2 + (j / 2.4) ** 2 > 1 ? (i + j < 0 ? 0xFFF5AA : 0xDC8C0A) : i === 0 && Math.abs(j) < 2 ? 0xA05A00 : i + j < 0 ? 0xFFD73C : 0xFFB914);
  }
  if (spark) for (let k = -1; k <= 1; k++) { stkDot(X - 2 + k, Y - 2, 0xFFFFFF); stkDot(X - 2, Y - 2 + k, 0xFFFFFF); }
}
function stkCoins(q, o) {
  const n = o.n, hx = 62, bx = hx + 22, top = 45 + 3 * o.tall + wwRound(22 * (1 - budSpring(n * 0.06)));   // the heap comes up from below
  stkGround(q, o, 61, 12);
  for (let x = 0; x < W; x++) for (let y = o.g[x] + 1; y < H; y++) stkDot(x, y, mixC(mixC(o.up[x] ? 0x0F8246 : 0x8C1E32, o.row[y], 0.15), 0x001E14, Math.min(1, (y - o.g[x]) / 13)));
  stkGlow(o, 1, false);
  for (let i = 0; i < 7; i++) {                   // coins fly up from behind the heap
    const t = (n + i * 17) % 46; if (n < i * 4 + 8) continue;
    const u = t / 46, X = hx + 32 + (i * 2 % 7 - 3) / 3 * (14 + 18 * u), Y = top + 8 - 100 * u * (1 - u) * (0.72 + 0.1 * (i % 3)) + 10 * u; if (Y > SKY0 + 2) stkCoin(X, Y, tr(n / 3) + i, (tr(n / 5) + i) % 7 === 0);
  }
  const j = Math.abs(Math.sin(n * 0.17)), y = Math.max(25, top - 18 - wwRound((o.tall ? 1 : 3) * j)), w = wwRound(2 * Math.sin(n * 0.34));
  if (y < 47) { stkBuddy(o, bx, y, 'EYES_HAPPY', 'GRIN', false, j > 0.5, { shades: true }); stkArm(bx + 2, y + 11, bx - 4, y + 5 + w); stkArm(bx + 17, y + 11, bx + 23, y + 5 - w); }
  stkPic('HEAP', hx, top, false);
  for (let i = 0; i < 3; i++) {                   // it glitters
    const k = (n + i * 9) % 27, h = stkHash(tr(n / 27) + i * 31); if (k > 6) continue;
    const X = hx + 12 + h % 40, Y = top + 7 + tr(h / 40) % 10, r = k < 4 ? tr(k / 2) + 1 : tr((7 - k) / 2) + 1; for (let z = -r; z <= r; z++) { stkDot(X + z, Y, 0xFFFFFF); stkDot(X, Y + z, 0xFFFFFF); }
  }
}
function stkRocket(q, o) {
  const n = o.n; stkGround(q, o, 62, 7); stkFireworks(o);
  const e = 1 - wwClamp(n / 34), rx = wwRound(68 - 110 * e * e), ry = wwRound(33 + 3 * o.tall + 26 * e * e + 1.4 * Math.sin(n * 0.16)), bx = rx + 9, by = ry - 7, tx = rx + 2.5, ty = ry + 20, LEN = 11 + stkHash(tr(n / 2)) % 5;   // the nozzle, the flame's length
  for (let i = 7; i >= 0; i--) { const k = i + (n & 3) / 4; stkPuff(tx - 11 - k * 5.5, Math.min(57, ty + 4 + k * 0.5) + stkHash(i) % 3, 4.4 - k * 0.3, mixC(0xFFFFFF, 0xA078DC, k / 9), mixC(0x8C78C8, 0x320F78, k / 9)); }
  for (let x = 0; x < W; x++) for (let y = o.g[x] + 1; y < H; y++) stkDot(x, y, mixC(o.up[x] ? 0x0A7846 : 0x8C1E50, 0x0A0A32, Math.min(1, (y - o.g[x]) / 9)));
  for (let i = 0; i < LEN; i++) {
    const w = 3.4 * (1 - i / LEN) + 0.3;
    for (let j = -w; j <= w; j += 0.5) stkDot(wwRound(tx - i * 0.94 + j * 0.34), wwRound(ty + i * 0.34 + j * 0.94), Math.abs(j) > w - 0.9 ? (i > LEN * 0.6 ? 0xE6280A : 0xFF7800) : i < LEN * 0.4 ? 0xFFFFDC : i < LEN * 0.7 ? 0xFFDC3C : 0xFF960A);
  }
  stkGlow(o, 1, !q.closed);
  stkBuddy(o, bx, by, 'EYES_HAPPY', 'GRIN', false, false, { shades: true });
  stkPic('ROCKET', rx, ry, false);
  stkArm(bx + 17, by + 12, bx + 21, by + 15); stkArm(bx + 2, by + 11, bx - 4, by + 5 + wwRound(2 * Math.sin(n * 0.3)));
}
function stkTennis(q, o) {
  const n = o.n, far = 50, lx = 20, rx = 100, F = 61, T = 24, j = n % T, X0 = lx + 27, X1 = rx - 7, back = tr(n / T) & 1, u = j / T;
  stkGround(q, o, 48, 7); stkGlow(o, 0.55, false);
  for (let y = far; y < H; y++) {                 // the court, seen from the side and a little from above
    const v = (y - far) / 13, l = 12 - 16 * v, r = W - 1 - l, sv = l + 24 - 2 * v, sw = W - 1 - sv, inn = mixC(0x1E6ED2, 0x0F3C96, v), out = y === far ? 0x1C7040 : mixC(0x28A05A, 0x0F5A32, v);
    for (let x = 0; x < W; x++) {
      const c = x >= l && x <= r && y > far;
      wwPx(x, y, !c ? out : x < l + 1.5 || x > r - 1.5 || y === far + 1 ? 0xF0F5FF : Math.abs(x - sv) < 0.7 || Math.abs(x - sw) < 0.7 || (y === far + 6 && x > sv && x < sw) ? 0xC8DCFF : inn);
    }
  }
  for (let k = 0; k <= 12; k++) { const x = 67 + tr(k / 2), b = far + 1 + k; for (let y = b - 12; y <= b; y++) stkDot(x, y, y < b - 10 ? 0xFFFFFF : (x + y + k) & 1 ? 0xA0AAC8 : 0x1E2846); }   // the net and its posts
  for (let e = 0; e < 2; e++) for (let y = e ? far : far - 13; y <= (e ? 63 : far + 1); y++) for (let i = -1; i <= 1; i++) stkDot((e ? 74 : 66) + i, y, i ? 0 : 0xC8D2E6);
  const at = (w) => [wwRound(back ? X1 + (X0 - X1) * w : X0 + (X1 - X0) * w), wwRound(46 - 60 * w * (1 - w))];
  for (let i = 1; i < 7; i++) { const w = u - i * 0.035; if (w > 0) stkMix(...at(w), 0xDCFF50, 0.7 - i * 0.1); }
  for (let p = 0; p < 2; p++) {                   // p: 0 = left, 1 = right
    const hits = back === p && j < 7, ready = back !== p && j > T - 8, hop = hits ? wwRound(4 * Math.sin(j * 0.45)) : 0, x = p ? rx : lx, y = F - 21 - hop;
    stkBuddy(o, x, y, n % 70 < 4 ? 'EYES_BLINK' : p ? 'EYES' : 'EYES_RIGHT', hits ? 'OH' : 'GRIN', false, hop > 1, p ? { band: true } : {});
    const ry = y + (hits ? -5 : ready ? 5 : 1), rr = p ? x - 11 + 2 * ready : x + 18 - 2 * ready;
    stkPic('RACKET', rr, ry, p); stkArm(p ? x + 2 : x + 17, y + 13, rr + 6, ry + 15);
  }
  const [X, Y] = at(u);
  for (let a = -3; a <= 3; a++) for (let b = -3; b <= 3; b++) { const d = a * a + b * b; if (d <= 11) stkDot(X + a, Y + b, d > 6 ? 0 : a + b < -1 ? 0xFAFFB4 : a + b > 1 ? 0x96C800 : 0xD7FF28); }
}
function stkCoaster(q, o) {                       // returns the first column of the car
  const n = o.n, endX = o.endX; stkGround(q, o, 60, o.tall ? 9 : 12);
  for (let x = 0; x <= Math.min(W - 1, endX + 2); x++) {
    const g = o.g[x], p = x ? o.g[x - 1] : g, m = x % 10, c = o.up[x] ? 0x46FF82 : 0xFF5A5F;
    for (let y = g + 4; y < H; y++) if (m < 2) stkDot(x, y, m ? 0x6E5A82 : 0xD2C8E6); else if ((y * 2 + x) % 20 === 0 || (y * 2 - x + 200) % 20 === 0) stkDot(x, y, 0x785A8C);   // its posts and beams
    if (x % 4 === 0) { stkDot(x, g + 1, 0xFFD2A0); stkDot(x, g + 2, 0xC88C50); }
    for (let y = Math.min(g, p); y <= Math.max(g, p); y++) { stkDot(x, y + 3, 0xA01432); stkDot(x, y, c); }   // two rails
    stkMix(x, g - 1, c, 0.25);
  }
  const u = 1 - wwClamp(n / 52), to = Math.max(0, endX - 31), cx = wwRound(-36 + (to + 36) * (1 - u * u)), bob = u <= 0 ? tr(n / 6) & 1 : n & 1;
  const y1 = o.g[wwClamp(cx + 7, 0, W - 1)], y2 = o.g[wwClamp(cx + 25, 0, W - 1)], sl = y2 - y1, rail = Math.min(y1, y2) + tr(Math.abs(sl) / 2), cy = rail - 21 - (Math.abs(sl) > 2), bx = cx + 6, by = cy - 6 - bob, w = wwRound(2 * Math.sin(n * 0.5)), go = u > 0.02;
  stkBuddy(o, bx, by, !go && n % 50 < 4 ? 'EYES_BLINK' : 'EYES', go ? 'OH' : 'WAVY', false, false);
  if (go) {
    stkArm(bx + 2, by + 11, bx - 4, by + 3 + w); stkArm(bx + 17, by + 11, bx + 23, by + 3 - w);
    for (let i = 0; i < 5; i++) for (let k = 0; k < 7; k++) stkMix(cx - 4 - (n * 3 + i * 7) % 12 - k, cy + 2 + i * 4, 0xFFFFFF, 0.4 - k * 0.05);   // the wind of it
  }
  stkPic(sl > 2 ? 'CAR_DOWN' : sl < -2 ? 'CAR_UP' : 'CAR', cx, cy, false);
  if (!go) { stkArm(bx + 2, by + 14, bx - 1, by + 14); stkArm(bx + 17, by + 14, bx + 20, by + 14); }   // it holds on to the car
  else for (let i = 0; i < 10; i++) { const d = (n * 2 + i * 5) % 18; stkDot(cx + 3 - d, rail - 1 - tr(d * (0.2 + i * 0.08) * (1 - d / 24)), i & 1 ? 0xFFF08C : 0xFF8C14); }   // sparks
  return cx;
}
function stkBear(q, o) {                          // returns the bear's first column
  const n = o.n; stkGround(q, o, 61, 10);
  for (let x = 0; x < W; x++) for (let y = o.g[x]; y < H; y++) { const d = y - o.g[x]; stkDot(x, y, !d ? 0xE66432 : mixC(mixC(0xA03C1E, 0x6E1E14, stkHash(tr((x + y * 3) / 5) * 3 + tr(y / 4) * 17) % 100 / 100), 0x280508, Math.min(1, d / 17))); }   // rock
  stkGlow(o, 1, !q.closed);
  const go = budSmooth(n / 36), bx = wwRound(-20 + 117 * go), rx = wwRound(-60 + 111 * go) + wwRound(3 * Math.sin(n * 0.07)), st = tr(n / 4) & 1;
  const G = (a, b) => { let m = 63; for (let x = Math.max(0, a); x <= b && x < W; x++) m = Math.min(m, o.g[x]); return m; };
  const by = G(bx + 4, bx + 15) - 20 - (tr(n / 2) % 4 === 1) * 2, ry = G(rx + 6, rx + 26) - 23 - st;
  for (let i = 0; i < 4; i++) { const k = (n + i * 5) % 20; stkPuff(rx + 2 - k * 0.9, G(rx, rx + 4) - 1 - k * 0.3, 2.6 - k * 0.1, 0xE6A078, 0x8C4628); }   // dust
  for (let i = 0; i < 3; i++) for (let k = 0; k < 6; k++) stkMix(bx - 5 - (n * 2 + i * 5) % 7 - k, by + 5 + i * 4, 0xFFFFFF, 0.45 - k * 0.07);
  stkPic(st ? 'BEAR1' : 'BEAR0', rx, ry, false);
  stkBuddy(o, bx, by, 'EYES', 'OH', true, false);
  stkArm(bx + 2, by + 11, bx - 3, by + 6 + st * 3); stkArm(bx + 17, by + 11, bx + 22, by + 9 - st * 3);
  for (let i = 0; i < 3; i++) { const k = (n + i * 7) % 20; if (k < 12) { const X = bx + 2 - tr(k / 2) - i * 2, Y = by - 1 - tr(k / 3) + i * 3; stkDot(X, Y, 0xB4F0FF); stkDot(X, Y + 1, 0x50B4FF); } }   // it sweats
  return rx;
}
function stkNight(q, o) {                         // the market sleeps: stars, the moon, the buddy in its bed
  const n = o.n, X = 76, Y = 36; stkGround(q, o, 60, 9);
  for (let i = 0; i < 26; i++) {
    const x = 34 + stkHash(i + 7) % 94, y = SKY0 + 1 + stkHash(i + 90) % 24, a = 0.25 + 0.55 * sin8(n * 3 + i * 47) / 255; if (x >= 84 && y <= 30) continue;
    stkMix(x, y, 0xDCE6FF, a); if (i % 6 === 0) for (let k = -1; k <= 1; k += 2) { stkMix(x + k, y, 0xA0B4FF, a * 0.5); stkMix(x, y + k, 0xA0B4FF, a * 0.5); }
  }
  for (let y = -6; y <= 6; y++) for (let x = -6; x <= 6; x++) if (x * x + y * y <= 38 && (x + 3.4) ** 2 + (y + 1.6) ** 2 > 27) stkDot(54 + x, 38 + y, x + y > 5 ? 0xFFD264 : x * x + y * y > 30 ? 0xFFE696 : 0xFFF5C8);
  for (let x = 0; x < W; x++) for (let y = o.g[x] + 1; y < H; y++) stkDot(x, y, mixC(o.up[x] ? 0x0A4628 : 0x461020, 0x00050A, Math.min(1, (y - o.g[x]) / 10)));
  stkGlow(o, 0.5, false);
  if (noBud()) return;
  stkPic('BED', X + 2, Y - 2, false);
  o.s.sleep = true; o.s.awake = 0.9; stkBuddy(o, X + 15, Y - 5, 'EYES_BLINK', n % 50 < 25 ? 'SMILE' : 'OH', false, false);
  stkPic('QUILT', X, 49, false);
}
function stkAlone(q, o, kind) {                   // nobody there: the line has the room
  stkGround(q, o, 61, kind === SS_FLAT ? 12 : 24);
  if (kind === SS_GREAT) stkFireworks(o);
  for (let x = 0; x <= o.endX; x++) for (let y = o.g[x] + 1; y < H; y++) stkMix(x, y, o.up[x] ? STK_UP : STK_DOWN, 0.5 * (1 - (y - o.g[x]) / 40));
  stkGlow(o, 1, !q.closed);
}
function stkEdged(s, x, y, c) {                   // small text over the scene
  for (let i = 0; i < 9; i++) if (i !== 4) hlLine(s, x + i % 3 - 1, y + tr(i / 3) - 1, '#000000');
  hlLine(s, x, y, c);
}
function stkPrice(it, p, n, t) {                  // its digits roll in, the last one stops last
  const y = curPJ ? tr(11 + (17 - capOf()) / 2) + capOf() : tr(11 + (17 + capOf()) / 2), len = p.length, left = (i) => 8 + i * 3 - n, roll = n <= 8 + len * 3;
  const s = roll ? [...p].map((c, i) => left(i) > 0 && /\d/.test(c) ? String((+c + left(i)) % 10) : c).join('') : p, up = roll ? [...p].map((_, i) => Math.max(0, Math.min(3, tr(left(i) / 3)))) : null;
  if (curPJ) stkSolid(s, 1, y, curPJ === 10 ? 2 : 1, stkInkOf(hlInt(it.fg)), it.rainbow, up, t);
  else stkText(() => { tctx.textBaseline = 'alphabetic'; drawStr(it, p, 1, y, t); });
}
function stkOne(it, q, n, t) {
  const kind = stkKind(q), night = stkOld(q), outfit = wgHolidays()[0], pj = it.font >= 8;
  const o = { g: [], up: [], row: Array(H).fill(0), endX: wwClamp(tr(127 * q.part / 100), 14, 127), n, tall: +(!!bpArt || outfit >= 0), s: { day: true, sleep: false, outfit, on: {} } };
  stkGrab();
  if (it.effect === 'none') stkBack(q, o, kind, night);
  let at = W;                                     // the first column somebody is in
  if (night) stkNight(q, o); else if (noBud()) stkAlone(q, o, kind);
  else if (kind === SS_FLAT) stkTennis(q, o); else if (kind === SS_GREAT) stkRocket(q, o); else if (kind === SS_DOWN) at = stkCoaster(q, o);
  else if (kind === SS_BEAR) at = stkBear(q, o); else if (q.p < 1) stkGolf(q, o); else stkCoins(q, o);
  stkText(() => { const s = stkAsOf(q, W - 6 - LW(q.name)); L(q.name, 1, 0, TH().acc); hlLine(s, W - 1 - hlLineW(s), 1, TH().dim); });
  setF(9); const pw = M(q.pct);
  stkPctText(q.pct, W - 2 - pw + wwRound(50 * (1 - budSpring(n * 0.045))), q.up);
  if (at > hlLineW(q.chg) + 4 || at < -34) stkText(() => stkEdged(q.chg, 2, 32, hexC(mixC(q.c, 0xFFFFFF, 0.4))));   // the change (not over somebody coming in)
  setF(pj ? 10 : 2); if (M(q.price) > W - 7 - pw) setF(9);
  stkPrice(it, q.price, n, t); wwShow();
}
// ---------- The week and the year ----------
const stkPct = (f) => (f < 0 ? '-' : '+') + Math.abs(f).toFixed(Math.abs(f) < 99.95 ? 1 : 0) + '%';
const stkToday = (q) => !stkOld(q) ? 'TODAY' : stkDays(q) > 6 ? 'DAY' : HL_DAY[new Date(q.at * 1000).getDay()].slice(0, 3);
function stkCard(it, q, n) {                      // three rows: the day, the week, the year
  const v = [q.p, q.wk, q.yt], names = [stkToday(q), 'WEEK', 'YEAR'], pw = hlLineW(q.price), nm = LW(q.name) + pw + 44 > W ? stkShort(q.name) : q.name, nw = LW(nm), asOf = stkAsOf(q, W - 14 - nw - pw);
  const bh = 17;
  L(nm, 1, 0, TH().acc); hlLine(q.price, nw + 7, 1, it.fg); hlLine(asOf, W - 1 - hlLineW(asOf), 1, TH().dim);
  stkGrab(); stkTop = 0;
  v.forEach((f, k) => {
    const down = k ? f < 0 : !q.up, c = down ? 0xE6283C : 0x1EC85A, s = k ? stkPct(f) : q.pct, y = 11 + k * 18, X = wwRound((1 - budSpring((n - 3 - k * 7) * 0.05)) * W);
    for (let x = Math.max(0, X); x < W; x++) for (let r = 0; r < bh; r++) {
      const z = (down ? r : bh - r) + tr(Math.abs(x % 24 - 12) / 2) + 60 + tr(n / 3);   // arrows run up or down in it
      wwPx(x, y + r, mixC(0, r ? c : mixC(c, 0xFFFFFF, 0.25), r === 0 ? 0.55 : r === bh - 1 ? 0.1 : (0.10 + 0.22 * Math.max(0, (x - 16) / 112)) * (z % 12 < 4 ? 1.5 : 1) * (1.25 - r * 0.035)));
    }
    for (let r = 0; r < bh; r++) for (let j = 0; j < 3; j++) wwPx(X + j, y + r, j === 0 ? mixC(c, 0xFFFFFF, 0.5) : j === 1 ? c : mixC(c, 0, 0.5));
    stkText(() => { stkLabel(names[k], X + 7, y + 5, 0); stkLabel(names[k], X + 6, y + 4, 0xFFFFFF); });
    setF(9); const sw = M(s); stkPctText(s, X + W - 3 - sw, !down, y + 3);
    const bx = X + 49; if (bx > W - 12 || sw > W - 66) return;
    if (noBud()) { for (let r = 0; r < 5; r++) for (let i = -r; i <= r; i++) wwPx(bx + 5 + i, down ? y + 10 - r : y + 6 + r, c); }
    else if (down) stkPic(tr((n + k * 5) / 8) & 1 ? 'CUB1' : 'CUB0', bx, y + bh - 13, false);
    else stkMini(bx, y + bh - 13 - tr(2.6 * Math.abs(Math.sin((n + k * 9) * 0.2))), n, false);
  });
  stkTop = SKY0; wwShow();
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
  const down = still && !part ? !q.up : pc < 0, Y = (f) => low - wwRound((f - lo) / (hi - lo) * (low - top)), start = Y(base);
  stkGrab();
  if (it.effect === 'none') for (let y = SKY0; y < H; y++) { const b = mixC(0, down ? 0x8C1432 : 0x006E46, (y - SKY0) / 40); for (let x = 0; x < W; x++) wwPx(x, y, b); }
  for (let set = 0; set < 2; set++) {             // a line for every day, then one for every month
    const a = set ? z2 : z1 * (1 - z2), step = set ? 21 : 1; if (a <= 0) continue;
    for (let d = step; d <= win && d < step * 13; d += step) for (let y = SKY0 + 2; y < H; y += 2) wwPx(endX - wwRound(d / win * endX), y, mixC(0x0A1E28, 0xA0C8E6, 0.55 * a));
  }
  let was = Y(v[0]);
  for (let x = 0; x <= endX; x++) {
    const g = Y(v[x]), k = v[x] >= base ? STK_UP : STK_DOWN;
    for (let y = Math.max(g, was) + 1; y < H; y++) wwPx(x, y, mixC(0, k, 0.62 * (1 - (y - g) / 40)));
    for (let y = Math.min(g, was); y <= Math.max(g, was); y++) wwPx(x, y, mixC(k, 0xFFFFFF, 0.3));
    if (x % 5 < 2) wwPx(x, start, 0xDCE6FF);
    was = g;
  }
  if (noBud()) { for (let k = -1; k <= 1; k++) { wwPx(endX + k, was, 0xFFFFFF); wwPx(endX, was + k, 0xFFFFFF); } }
  else if (z1 < 0.9) {
    const o = { n };
    hlBuddy(o, { day: true, sleep: false, outfit: wgHolidays()[0], on: {} }, endX - 10, Math.max(27, Math.min(was, 58) - 21 - tr(down ? 0 : 2 * Math.abs(Math.sin(n * 0.17)))), down ? 'EYES' : 'EYES_HAPPY', down ? 'WAVY' : 'GRIN', false, false);
  } else if (down) stkPic(tr(n / 8) & 1 ? 'CUB1' : 'CUB0', endX - 5, wwClamp(was - 12, 28, 52), false); else stkMini(endX - 5, wwClamp(was - 12, 28, 52), n, false);
  const asOf = stkAsOf(q, W - 6 - LW(q.name)), name = part === 2 ? 'THIS YEAR' : part ? 'THIS WEEK' : stkToday(q), s = still && !part ? q.pct : stkPct(pc);
  stkText(() => { L(q.name, 1, 0, TH().acc); hlLine(asOf, W - 1 - hlLineW(asOf), 1, TH().dim); stkEdged(name, 2, 33, '#FFFFFF'); });
  setF(9); stkPctText(s, W - 2 - M(s), !down);
  setF(it.font >= 8 ? 10 : 2); if (M(q.price) > W - 56) setF(9);
  stkPrice(it, q.price, n, t); wwShow();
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
  if (kind === 'b') stkBoard(it, q, q.slice(tr(i * N / pages), tr((i + 1) * N / pages)), n);
  else if (kind === 'c') stkCard(it, q[i], n); else if (kind === 'z') stkZoom(it, q[i], n, t); else stkOne(it, q[i], n, t);
}
