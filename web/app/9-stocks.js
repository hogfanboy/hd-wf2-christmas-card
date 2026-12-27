// Stocks: the preview of the card's xstocks.ino, step for step (see the notes there): all of them as a race, then each one
// in its own scene. Only in the website copy of the app, for screens that report stocks: 2.
const STK_UP = 0x30DC6E, STK_DOWN = 0xFF4650, STK_EACH = 5000, STK_BOARD = 5000, SKY0 = 27;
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
function stkBoard(it, all, q, f, t) {             // a race: green bars grow to the right, red ones to the left
  const n = q.length, one = stkSameTime(all), two = n < 3, tall = n < 4, rh = two ? 26 : tall ? 18 : n === 4 ? 13 : 11, y0 = 65 - n * rh, bh = two ? 22 : tall ? 16 : n === 4 ? 11 : 9, big = (s) => { setF(9); return M(s); };
  const nameW = Math.max(...q.map(s => Math.max(two ? LW(s.name) : hlLineW(stkShort(s.name)), tall ? hlLineW(s.price) : 0))), pctW = Math.max(...q.map(s => tall ? big(s.pct) : LW(s.pct)));
  const right = W - pctW - 4, room = Math.max(4, right - nameW - 18), most = Math.max(0.5, ...q.map(s => Math.abs(s.p))), hi = Math.max(...q.map(s => s.p)), lo = Math.min(...q.map(s => s.p));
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
    if (!one || noBud()) return;
    if (k === best) { const walk = go < 0.97 && f < 34 + k * 3; stkMini(b + 1, y + bh - 12 - (walk ? 0 : tr(2.4 * Math.abs(Math.sin(f * 0.2)))), f, walk); }
  });
  if (one && worst >= 0 && f > 26) {
    const { y, a } = bar[worst], cx = a - 13;
    for (let r = 0; r < 5; r++) for (let x = 0; x < 11; x++) if ('...www........wwwwww...wwwwwwwww.gwwwwwwwwwg.ggggggggg.'[r * 11 + x] !== '.') wwPx(cx + x, y - 1 + r, r > 3 ? 0x5A6E96 : 0xA0B4DC);
    for (let j = 0; j < 4; j++) { const d = (tr(f / 2) + j * 5) % 9; if (d < bh - 5) wwPx(cx + 1 + j * 3, y + 5 + d, 0x50AAFF); }
  }
  wwShow();
  L('STOCKS', 1, 0, TH().acc);
  if (one) { const s = stkAsOf(one, 80); hlLine(s, W - 1 - hlLineW(s), 1, TH().dim); }
  q.forEach((s, i) => {
    const { y } = bar[i], [r, g, b] = hsvRGB(tr(f * 10 + i * 240) % 1536), ink = it.rainbow ? hexC(r << 16 | g << 8 | b) : it.fg;
    if (two) L(s.name, 2, y + 2, ink); else hlLine(stkShort(s.name), 2, y + 1 + (n === 4), ink);
    if (tall) hlLine(s.price, 2, y + 9 + two * 4, '#DCE1F0');
    if (!one && s.at) { const a = stkAsOf(s, room + 12); hlLine(a, right - 2 - hlLineW(a), y + tr(bh / 2) - 3, TH().dim); }
    if (tall) hlFont(9, s.pct, W - 1 - big(s.pct), y + tr(bh / 2) + 6, hexC(s.c)); else stkLabel(s.pct, W - 1 - LW(s.pct), y + tr(bh / 2) - 4 + !curLabels, s.c);
  });
}
// ---------- One of them, in the scene of its day ----------
const [SS_UP, SS_GREAT, SS_DOWN, SS_STORM, SS_FLAT] = [0, 1, 2, 3, 4];
const stkTo = (endX) => wwClamp(endX - 19, 0, W - 21);
const stkKind = (q) => Math.abs(q.p) < 0.1 ? SS_FLAT : q.p >= 2 ? SS_GREAT : q.p <= -2 ? SS_STORM : q.up ? SS_UP : SS_DOWN;
const stkHash = (i) => { i = i * 7919 + 1301 | 0; return (i ^ i >> 7) & 1023; };
function stkDisc(cx, cy, r, c, below = SKY0) {
  for (let y = Math.max(below, tr(cy - r)); y <= cy + r && y < H; y++) for (let x = Math.max(0, tr(cx - r)); x <= cx + r && x < W; x++) if ((x - cx) ** 2 + (y - cy) ** 2 < r * r) wwPx(x, y, c);
}
const stkCloud = (cx, y, r, c, shade) => { for (let p = 0; p < 2; p++) for (let i = -1; i <= 1; i++) stkDisc(cx + i * r, y + tr(Math.abs(i) * r / 3) + !p, r - Math.abs(i) * r / 4, p ? c : shade); };
const STK_SKY = [[0x00148C, 0x0064E6, 0x64D2FF], [0x0A0032, 0x280A78, 0x7814A0], [0x3C0A5A, 0xC8143C, 0xFF7814], [0x0A0F1E, 0x1E2846, 0x3C5078], [0x003C64, 0x00A0AA, 0xB4F0C8], [0x050A32, 0x0A1464, 0x283CA0]];
function stkSky(kind, night, n, endX) {
  const s = STK_SKY[night && kind !== SS_STORM ? 5 : kind], zap = n % 58, at = tr(n / 58), flash = kind === SS_STORM && !night && zap > 24 && zap < 27;
  const sx = endX > 70 ? 36 : 98, up = budSmooth(n / 45), sy = night ? 42 : kind === SS_DOWN ? 40 + 13 * budSmooth(n / 100) : 68 - 25 * up, R = night ? 7 : kind === SS_DOWN ? 13 : 10;
  for (let y = SKY0; y < H; y++) {
    const g = tr((y - SKY0) / 3) * 3, c = g < 6 ? mixC(0, s[0], (g + 2) / 8) : g < 18 ? mixC(s[0], s[1], (g - 6) / 12) : mixC(s[1], s[2], Math.min(1, (g - 18) / 12)), d = flash ? mixC(c, 0xC8DCFF, 0.45) : c;
    for (let x = 0; x < W; x++) wwPx(x, y, d);
  }
  if (night || kind === SS_GREAT) for (let i = 0; i < 34; i++) {
    const h = stkHash(i), v = 1 + h % 3, x = night ? h % W : (h + 4096 - tr(n * v * 0.8) % 1024) % 160 - 10, y = SKY0 + 2 + stkHash(i + 50) % 32, c = mixC(0, 0xFFFFFF, night ? 0.25 + 0.6 * sin8(n * 3 + i * 47 & 255) / 255 : 0.3 + v * 0.2);
    for (let k = 0; k < (night ? 1 : v * 2); k++) wwPx(x + k, y, mixC(c, 0, k * 0.16));
  }
  if (kind === SS_UP && !night) for (let y = SKY0 + 3; y < 56; y++) for (let x = 0; x < W; x++)
    if (tr(Math.atan2(y - sy, x - sx) * (8 / Math.PI) + n * 0.02 + 32) & 1) { const o = (y * W + x) * 4; wwPx(x, y, mixC(wwBuf[o] << 16 | wwBuf[o + 1] << 8 | wwBuf[o + 2], 0x96F0FF, 0.36 * up * Math.min(1, (y - SKY0) / 14))); }
  if (night) { for (let y = sy - R; y <= sy + R; y++) for (let x = sx - R; x <= sx + R; x++) if ((x - sx) ** 2 + (y - sy) ** 2 < R * R && (x - sx - 4) ** 2 + (y - sy + 2) ** 2 >= R * R) wwPx(x, y, 0xFFF5C8); }
  else if (kind === SS_DOWN) for (let y = Math.max(SKY0, tr(sy - R)); y < sy + R && y < H; y++) {
    const v = (y - sy + R) / (2 * R); if (v > 0.4 && tr(y - sy + 40) % 4 >= 4 - tr(v * 3)) continue;
    const w = tr(Math.sqrt(Math.max(0, R * R - (y - sy) ** 2))); for (let x = sx - w; x <= sx + w; x++) wwPx(x, y, mixC(0xFFE63C, 0xFF3264, wwClamp(v)));
  } else if (kind === SS_UP || kind === SS_FLAT) { stkDisc(sx, sy, R + 2, 0xFFA01E); stkDisc(sx, sy, R, 0xFFF064); }
  if ((kind === SS_UP || kind === SS_FLAT) && !night) for (let i = 0; i < 3; i++) stkCloud((i * 61 + 30 + n * (0.12 + i * 0.05)) % 170 - 20, 36 + i * 5 % 9, 4 + (i === 1), 0xFFFFFF, 0x96BEEB);
  if (kind === SS_STORM) {
    if (flash) { let x = 20 + stkHash(at + 3) % 60, y = 34; for (let k = 0; y < 58; k++) { const d = k & 1 ? 3 : -4; for (let j = 0; j < 6; j++, y++) { const X = x + tr(d * j / 6); wwPx(X, y, 0xFFFFFF); wwPx(X + 1, y, 0xFFF08C); } x += d; } }
    for (let i = 0; i < 11; i++) stkCloud((i * 15 + n * 0.25) % 165 - 18, 30 + stkHash(i) % 4, 5 + i % 3, flash ? 0xB4C3E6 : 0x46557D, flash ? 0x6E7DA5 : 0x232D4B);
  }
  if (kind === SS_FLAT) return;
  const c = night ? 0x0A1446 : [0x0F6E50, 0x3C1482, 0x6E1446, 0x141E32][kind], o = tr(n / 8);   // hills far away
  for (let x = 0; x < W; x++) {
    const X = x + o, h = 9 + tr((sin8(X * 3 & 255) * 5 + sin8(X * 7 + 40 & 255) * 3) / 255), m = X % 11, id = tr(X / 11), big = stkHash(id) % 4;
    let t = h;
    if (kind === SS_UP || kind === SS_STORM) t += big ? Math.max(0, 3 + big - Math.abs(m - 5) * 2) : 0; else if (kind === SS_GREAT) t += big && m > 1 ? big * 2 + tr(m / 5) * 2 : 0;
    for (let y = H - t; y < H; y++) wwPx(x, y, kind === SS_GREAT && y < H - h && X % 2 && y % 2 && stkHash(id * 31 + m * 7 + y) % 3 === 0 ? 0xFFC83C : c);
    if (kind === SS_DOWN && X % 37 === 9) for (let k = 0; k < 9; k++) { const y = H - h - k; wwPx(x, y, c); if (k > 2 && k < 6) wwPx(x + 2, y - 1, c); if (k > 3 && k < 7) wwPx(x - 2, y, c); if (k === 3) { wwPx(x + 1, y, c); wwPx(x - 1, y - 1, c); } }
  }
}
function stkHill(q, kind, night, ground, n) {
  const tall = bpArt || wgHolidays()[0] >= 0 ? 4 : 0, last = Math.max(14, tr(127 * q.part / 100)), sea = kind === SS_FLAT, amp = sea ? 4 : noBud() ? 24 : last < 45 ? (kind === SS_GREAT ? 4 : 8) : kind === SS_GREAT ? 9 - tall : kind === SS_UP ? 14 - tall : 11, low = sea ? 57 : 61, old = low - wwRound(q.prev * amp / 63), dim = night ? 0.5 : 1, N = q.v.length;
  let was = -1;
  for (let x = 0; x < W; x++) {
    ground[x] = 63;
    if (sea || (x <= last && N > 1)) {
      const f = Math.min(x, last) * (N - 1) / last, i = wwClamp(tr(f), 0, Math.max(0, N - 2)), v = N > 1 ? q.v[i] + (q.v[i + 1] - q.v[i]) * (f - i) : q.prev;
      const y = low - wwRound(v * amp / 63) + (sea ? wwRound(1.3 * Math.sin(x * 0.16 - n * 0.13)) : 0), c = sea ? 0xB4F0FF : v >= q.prev ? STK_UP : STK_DOWN, top = was < 0 ? y : Math.min(y, was + 1);
      for (let k = y; k < H; k++) {
        const d = k - y; let b;
        if (sea) b = (x + k * 9 + tr(n / 3)) % 17 < 4 && k % 3 === 0 ? 0x50C8FF : mixC(0x0A6EDC, 0x052878, Math.min(1, d / 8));
        else if (v >= q.prev) b = stkHash(x * 5 + k * 131) % 41 === 0 ? (x & 1 ? 0xFFE650 : 0xFF82B4) : mixC(tr((x + k * 2) / 7) & 1 ? 0x148C32 : 0x0A6428, 0x04280F, Math.min(1, d / 16));
        else b = mixC(k % 5 < 2 ? 0xB43C1E : k % 5 < 4 ? 0x821E14 : 0x500F14, 0x280508, Math.min(1, d / 18));
        wwPx(x, k, mixC(0, d < 2 ? c : b, dim));
      }
      for (let k = top; k < y; k++) wwPx(x, k, mixC(0, c, dim));
      if (was >= 0 && y < was - 1) for (let k = y; k < was; k++) wwPx(x, k, mixC(0, c, dim));
      ground[x] = Math.min(y, top); was = y;
    }
    if (!sea && x % 5 < 2) wwPx(x, old, mixC(0, 0xFFFFFF, night ? 0.4 : 0.8));   // the close before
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
const STK_ROCKET = 'rr..........................rrr..wwwwwwwwwwwwwwwww......rrrrwwwwwwwwwwwwwwwwwwrrr....rrgwwbbwwwbbwwwbbwwwwrrrrr..rrgwwbBwwwbBwwwbBwwwwrrrrrr..ggWWWWWWWWWWWWWWWWWWRRRRR.RRRRWWWWWWWWWWWWWWWWWWRRR...RRR...ggggggggggggggg.......RR..........................';
const STK_BOAT = 'n..........................nnnnnnnnnnnnnnnnnnnnnnnnnnnnnnn.wwwwwwwwwwwwwwwwwwwwwwwwwww...rrrrrrrrrrrrrrrrrrrrrrrrr.....RRRRRRRRRRRRRRRRRRRRRRR...';
function stkBuddy(it, q, kind, night, ground, endX, n) {
  const outfit = wgHolidays()[0], rocket = kind === SS_GREAT, sled = kind === SS_DOWN, boat = kind === SS_FLAT, storm = kind === SS_STORM, ride = rocket || sled || boat;
  const to = stkTo(endX), from = ride ? -34 : -22, all = Math.max(18, (to - from) / (ride ? 2.2 : 1.9)), t = n / all, x = from + (to - from) * (ride ? 1 - (1 - wwClamp(t)) ** 2 : wwClamp(t));
  const there = t >= 1, walk = !there && !ride, bx = wwRound(x), k = there ? n - tr(all) : 0, s = { day: true, sleep: false, outfit, on: storm ? { umb: true } : q.p >= 1 ? { shades: true } : {} };
  let g = 63; for (let i = ride ? 0 : 4; i < (ride ? 22 : 16); i++) if (bx + i >= 0 && bx + i < W) g = Math.min(g, ground[bx + i]);
  if (rocket) g -= 1 + tr(sin8(n * 5 & 255) / 100);
  const o = it.stk ??= { by: 0 };
  o.by = n ? o.by + (g - o.by) * 0.4 : g; o.n = n;
  const foot = wwRound(o.by); let y = foot - 21 - (rocket ? 6 : sled ? 3 : boat ? 1 : 0), eyes = walk ? 'EYES_RIGHT' : 'EYES', mouth = kind === SS_UP || rocket ? 'GRIN' : 'SMILE', air = false;
  if (storm) for (let i = 0; i < W; i += 2) {
    const seed = (i * i * 7 + i * 31 + 5) % 23, r = 34 + tr((n * 0.04 * (50 + seed) + seed * 7.7) % 34), top = i >= bx - 3 && i < bx + 23 ? tr(y) - 6 + tr(Math.abs(i - bx - 10) / 3) : ground[i];
    if (r < top) { wwPx(i, r, 0x82C8FF); if (r > 34) wwPx(i, r - 1, 0x2A64D2); } else if (r < top + 4 && top > 34) { wwPx(i - 1, top - 1, 0xB4DCFF); wwPx(i + 1, top - 1, 0xB4DCFF); }
  }
  if (rocket && !night) stkFireworks(k, ground);
  if (there && k > 2) {
    if (night) s.sleep = k > 5;
    else if (storm) { mouth = k % 60 < 30 ? 'WAVY' : 'OH'; eyes = k % 70 > 55 ? 'EYES_SHUT' : k % 70 > 30 ? 'EYES_UP' : 'EYES'; }
    else if (boat) { mouth = 'WHISTLE'; if (k % 60 < 4) eyes = 'EYES_BLINK'; else if (k % 60 > 34) eyes = 'EYES_RIGHT'; }
    else if (rocket) eyes = 'EYES_HAPPY';
    else if (kind === SS_UP) { const j = Math.abs(Math.sin(k * 0.17)); y -= (outfit >= 0 ? 2 : 4) * j; air = j > 0.5; eyes = 'EYES_HAPPY'; }
    else { mouth = 'WAVY'; eyes = k % 50 < 4 ? 'EYES_BLINK' : k % 50 > 28 ? 'EYES_UP' : 'EYES'; }
  } else if (sled) mouth = 'OH';
  if (s.sleep) { eyes = 'EYES_BLINK'; mouth = n % 50 < 25 ? 'SMILE' : 'OH'; }
  const dot = (X, Y, c) => { if (X >= 0 && X < W && Y >= SKY0 && Y < ground[X]) wwPx(X, Y, c); };
  if (rocket && !(night && there)) {               // its smoke and flame
    for (let i = 5; i >= 0; i--) { const X = bx - 14 - i * 7 - (n * 2) % 7; if (X > -4 && X < W) stkDisc(X, Math.min(foot, ground[Math.max(0, X)]) - 5 + stkHash(i + tr(n / 4)) % 3, 3.4 - i * 0.4, mixC(0xC8C8E6, 0x28145A, i / 6)); }
    const f = 9 + stkHash(tr(n / 2)) % 5;
    for (let i = 0; i < f; i++) { const w = tr((f - i) * 3 / f); for (let j = -w; j <= w; j++) dot(bx - 5 - i, foot - 5 + j, i < 3 ? 0xFFFFC8 : i < tr(f * 2 / 3) ? (Math.abs(j) === w ? 0xFF8C14 : 0xFFDC32) : 0xFF4614); }
  }
  if (sled && !there) for (let i = 0; i < 9; i++) { const d = (n * 2 + i * 5) % 18; dot(bx - 1 - d, foot - 1 - tr(d * (0.2 + i * 0.08) * (1 - d / 26)), i & 1 ? 0xFFB478 : 0xC85A32); }
  const fx = bx > 8 ? bx - 4 : bx + 24;
  if (kind === SS_UP && !night && k > 3 && fx < W) {   // its flag
    const h = wwRound(17 * budSpring((k - 3) * 0.05)), base = ground[fx];
    for (let r = 0; r < h; r++) for (let i = -1; i <= 1; i++) wwPx(fx + i, base - r, i ? 0 : 0xE6EBFF);
    if (h > 8) for (let i = 1; i < 12; i++) { const e = wwRound(1.2 * Math.sin(i * 0.7 + n * 0.35) * i / 11), X = fx > bx ? fx + i : fx - i, w = 7 - tr(i / 3); for (let r = -1; r <= w; r++) wwPx(X, base - h + 1 + r + e + tr(i / 6), r < 0 || r === w ? 0 : i > 3 && i < 7 ? 0xFFFFFF : 0x1EDC5A); }
  }
  if (night && !ride && k > 0 && fx < W) {         // its campfire
    const base = ground[fx], f = 5 + stkHash(tr(n / 3)) % 3, e = n % 24;
    for (let r = 0; r < f; r++) { const w = r < 2 ? 2 : r < 4 ? 1 : 0, d = r > 2 ? (tr(n / 4) + r) % 3 - 1 : 0; for (let i = -w; i <= w; i++) wwPx(fx + i + d, base - 2 - r, r < 2 && !i ? 0xFFFFB4 : r < 3 ? 0xFFC828 : 0xFF5014); }
    for (let i = -3; i <= 3; i++) wwPx(fx + i, base - 1, 0x8C4B1E);
    wwPx(fx + (tr(e / 5) & 1), base - 8 - tr(e / 2), e < 16 ? 0xFF7814 : 0x5A1E0A);
  }
  const b = { light: night ? 0.7 : 1 };
  wwLean = 0; wwWhole = true;
  if (boat) for (wwPass = 0; wwPass < 2; wwPass++) {   // the sail
    for (let r = 0; r < 26; r++) wwPut(bx - 2, foot - 4 - r, 0xC87832, true, b.light);
    for (let r = 0; r < 19; r++) for (let i = 0; i <= tr(r * 12 / 18); i++) wwPut(bx - 4 - i, foot - 28 + r, tr(r / 4) & 1 ? 0xFF5A28 : 0xFFFFFF, true, b.light);
  }
  hlBuddy(o, s, bx, wwRound(y), eyes, mouth, walk, air);
  wwWhole = true;
  if (ride) for (wwPass = 0; wwPass < 2; wwPass++) wpArt(b, rocket ? STK_ROCKET : sled ? WP_SLED : STK_BOAT, rocket ? 28 : sled ? 24 : 29, bx - (rocket ? 4 : sled ? 1 : 4), foot - (rocket ? 9 : sled ? 5 : 3));
  wwWhole = false;
  if (sled && !night && k > 14 && k % 34 < 16) { const dy = wwRound(y) + 3 + tr(k % 34 / 3); [0x82C8FF, 0xDCF0FF, 0x82C8FF].forEach((c, i) => wwPx(bx - 2, dy + i, c)); }
  return bx;
}
function stkOne(it, q, n, t) {
  const ground = [], cw = hlLineW(q.chg), kind = stkKind(q), night = stkOld(q), end = Math.max(14, tr(127 * q.part / 100)); let at = W;
  stkGrab();
  if (it.effect === 'none') stkSky(kind, night, n, end);
  const endX = stkHill(q, kind, night, ground, n);
  if (!noBud()) at = stkBuddy(it, q, kind, night, ground, endX, n); else if (kind === SS_GREAT && !night) stkFireworks(n - 18, ground);
  wwShow();
  const under = stkTo(endX) - cw - 8 > 8, asOf = stkAsOf(q, W - 6 - LW(q.name));
  L(q.name, 1, 0, TH().acc); hlLine(asOf, W - 1 - hlLineW(asOf), 1, TH().dim);
  setF(9); const pw = M(q.pct); hlFont(9, q.pct, W - 1 - pw + wwRound(50 * (1 - budSpring(n * 0.045))), 22, hexC(q.c));
  if (!under || at > cw + (kind === SS_FLAT ? 18 : 6)) {   // the change, once the buddy is past it
    const x = under ? 2 : W - 2 - cw, y = under ? 31 : 25;
    for (let i = 0; i < 9; i++) if (i !== 4) hlLine(q.chg, x + i % 3 - 1, y + tr(i / 3) - 1, '#000000');
    hlLine(q.chg, x, y, hexC(mixC(q.c, 0xFFFFFF, 0.35)));
  }
  setF(it.font >= 8 ? 10 : 2); if (M(q.price) > W - 6 - pw) setF(9);
  tctx.textBaseline = 'alphabetic'; const y = tr(11 + (17 + capOf()) / 2), len = q.price.length;
  if (it.font < 8 || n > 8 + len * 3) { drawStr(it, q.price, 1, y, t); return; }
  [...q.price].forEach((c, i) => {                 // its digits roll in
    const left = 8 + i * 3 - n;
    drawStr(it, left > 0 && /\d/.test(c) ? String((+c + left) % 10) : c, 1 + (i ? M(q.price.slice(0, i)) : 0), y - Math.max(0, Math.min(3, tr(left / 3))), t);
  });
}
function drawStocksNew(it, list, t) {
  const q = list.map(stkRead), N = q.length, pages = N > 1 && it.view !== 'each' ? Math.ceil(N / 5) : 0, each = N < 2 || it.view !== 'board';
  const all = pages + (each ? N : 0), own = it.secs ? Math.max(3000, tr(it.secs * 1000 / all)) : 0, len = (k) => own || (k < pages ? STK_BOARD : STK_EACH);
  let total = 0; for (let k = 0; k < all; k++) total += len(k);
  let ms = Math.max(0, t) % total, k = 0; while (ms >= len(k)) ms -= len(k++);
  if (k < pages) stkBoard(it, q, q.slice(tr(k * N / pages), tr((k + 1) * N / pages)), tr(ms / 40), t); else stkOne(it, q[k - pages], tr(ms / 40), t);
}
