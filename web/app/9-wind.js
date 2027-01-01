// Wind, with the weather buddy: the preview of the card's xwind.ino, step for step (see the notes there).
// Everything is worked out from the time. Only in the website copy of the app.
const WN_MS = 4000, wnMs = (it) => wwWalks(it.secs, WN_MS) * WN_MS;   // whole walks
const wnMph = (w, v) => v == null ? 0 : w.F ? v : v * 0.621;
const wnNum = (v) => v == null ? '-' : String(wwRound(v));
function wnSmall(s, x, c, right) { const w = wsW(s); wgSmall(s, right ? x - w + tr(w / 2) + 1 : x + tr(w / 2), 56, c); }   // from x, or ending there
function wnHead(n, unit, word, c) {               // the big number, its unit and a word for it
  setF(11); tctx.textBaseline = 'alphabetic'; tctx.fillStyle = TH().main;
  T(n, 1, 1 + capOf());
  const x = 2 + M(n) + PJFont.font(11).gap;
  L(unit, x, 1, TH().dim);
  setF(9); tctx.textBaseline = 'alphabetic'; tctx.fillStyle = hexC(c); T(word, x, 14 + capOf());
}
function wnDress(w, ms, x, phase) {               // the buddy's state for wwBuddyDraw: today's clothes, now
  const t = w.F ? w.temp : w.temp * 1.8 + 32, k = WW_KIND.indexOf(wgKind(w.code, w.temp, w.F, w.code > 48 ? 100 : 0)), wet = k === K_RAIN || k === K_STORM;
  wwF = { soon: false, n: 13 };
  const s = { n: tr(ms / 40), j: 0, h: 0, zap: 30, wv: 0, hop: 0, len: 0, nap: 0, hat: 0, kicked: 0, whistle: new Set(), sleep: new Set(), phase, x,
    sky: k === K_STORM ? K_RAIN : k, light: w.day ? 1 : 0.88, val: WC.map(() => 0) };
  if (noBud()) return s;                          // (nothing to wear, so nothing blows away)
  s.val[C_SCARF] = +(t <= 45); s.val[C_UMB] = +wet; s.val[C_HAT] = +(k === K_SNOW);
  s.val[C_MUFFS] = +(t <= 32 && k !== K_SNOW); s.val[C_BAND] = +(t >= 85 && !wet); s.val[C_SHADES] = w.day && k === K_SUN ? 2 : 0;
  return s;
}
function wnBuddy(s, up) { const x = wwRound(s.x) - 10, y = WW_FLOOR - 21 - up; for (wwPass = 0; wwPass < 2; wwPass++) wwBuddyDraw(s, x, y); }
// ---------- Wind ----------
const WN_WORD = [[3, 'CALM', 0x64DC78], [13, 'LIGHT', 0x64DC78], [20, 'BREEZY', 0x5AC8FF], [30, 'WINDY', 0xFFD23C], [40, 'STRONG', 0xFF8232], [255, 'GALE', 0xFF3C3C]];
const WN_DIR = ['N', 'NE', 'E', 'SE', 'S', 'SW', 'W', 'NW'];
function wnArrow(deg) {                           // a dial, north marked, with an arrow flying where the wind goes
  const cx = 114, cy = 13, a = (deg + 180) * Math.PI / 180, s = Math.sin(a), c = -Math.cos(a);
  for (let y = -13; y <= 13; y++) for (let x = -13; x <= 13; x++) {
    const r = x * x + y * y, u = x * s + y * c, v = Math.abs(y * s - x * c);
    if (r >= 143 && r < 170) wwPx(cx + x, cy + y, y < -10 && Math.abs(x) < 2 ? 0xFF5046 : !x || !y ? 0xC8D2E6 : 0x3C5078);
    if ((u > 0 && u < 9.5 && v < (9.5 - u) * 0.62) || (u <= 0 && u > -9 && v < 1.3)) wwPx(cx + x, cy + y, u > 0 ? 0xFFE15A : 0xFFB428);
  }
}
function wnPine(x, h, bend, snow) {
  const third = tr(h / 3);
  for (let r = 0; r < h; r++) {
    const up = (h - r) / h, dx = wwRound(bend * up * up), trunk = r > h - 4, w = trunk ? 1 : 1 + tr(r % third * 2 / 3) + tr(r / 5);
    for (let i = -w; i <= w; i++) wwDot(x + i + dx, WW_FLOOR - h + r, trunk ? 0x6E4623 : snow && r % third < 2 ? 0xDCE6FF : i < 0 ? 0x2D965A : 0x14643C);
  }
}
function drawWind(it, w, ms0) {
  const P = WN_MS, PI = Math.PI, ms = ms0 % P, t = ms0 / 1000;
  const wind = wnMph(w, w.wind), gust = Math.max(wind, wnMph(w, w.gust)), feel = Math.max(wind, gust * 0.7), dir = w.windDir > 0 && w.windDir < 180 ? -1 : 1;
  const q = Math.max(0, (t + 1) % 4 - 2), g = gust > wind + 4 ? Math.sin(PI * q / 2) ** 2 : 0;   // a gust every WN_MS
  const blown = wind * t + (gust - wind) * (Math.floor((t + 1) / 4) + q / 2 - Math.sin(PI * q) / (2 * PI)), now = wind + (gust - wind) * g;
  const bend = dir * (Math.min(now, 45) * 0.2 + Math.min(1.5, now * 0.08) * Math.sin(t * 5));
  const s = wnDress(w, ms0, 0, 'walk'), rain = wwIsWet(s.sky), strong = feel >= 20, kite = !noBud() && feel >= 8 && !strong && !rain, snow = s.sky === K_SNOW;
  s.x = WW_QX + (146 - WW_QX) * ms / P + dir * g * (strong ? 7 : 2);
  for (let x = 0; x < W; x++) {                   // grass
    wwDot(x, WW_FLOOR - 1, snow ? 0xDCE6FF : 0x286E32);
    if (x % 4 === 1) for (let i = 1; i < 4 + x % 3; i++) wwDot(x + wwRound(bend * i * i * 0.05), WW_FLOOR - 1 - i, snow ? 0x8296BE : 0x3CA046);
  }
  wnPine(17, 25, bend, snow); wnPine(71, 19, bend, snow); wnPine(107, 26, bend, snow);
  if (feel >= 3) for (let i = 0; i < 4; i++) {    // gusts: a line that ends in a curl
    const len = 9 + Math.min(22, tr(now * 0.7)), y = 31 + i * 6, x = tr((blown * (1.6 + i % 3 * 0.4) + i * 53) % (W + 60)) - 30, up = i === 3 ? 1 : i % 2 ? -1 : 1, X = (v) => dir > 0 ? v : W - 1 - v;
    for (let k = 0; k < len; k++) wwPx(X(x - k), y, 0xBEDCFF, 0.9 * (1 - k / len));
    [[1, 0], [2, 0], [3, 0], [4, -1], [4, -2], [4, -3], [3, -4], [2, -4], [1, -3], [1, -2], [2, -2]].forEach(([dx, dy]) => wwPx(X(x + dx), y + up * dy, 0xBEDCFF, 0.9));
  }
  if (rain) for (let i = 0; i < 40; i++) {        // rain or snow comes in at a slant
    const y = tr((t * (snow ? 9 : 34) + i * 7.3) % 28); let X = tr((blown * (snow ? 1.2 : 0.5) + dir * y * 0.3 + i * 37 + 512) % W);
    if (dir < 0) X = W - 1 - X;
    wwDot(X, 27 + y, snow ? 0xFFFFFF : 0x82C8FF); if (!snow) wwDot(X - (now > 12 ? dir : 0), 26 + y, 0x2A64D2);
  }
  // in a strong wind the umbrella, or on cold days the hat, is only held until halfway: then it flies off
  const v = s.val, umb = v[C_UMB] > 0, loose = strong && (umb || v[C_SCARF] > 0), fly = loose ? (ms - tr(P * 0.45)) / 1000 : -1;
  if (loose) { v[C_UMB] = +(umb && fly < 0); v[C_HAT] = +(!umb && fly < 0); v[C_MUFFS] = 0; }
  if (strong) wwLean = dir < 0 ? 2 + wwRound(2 * g) : -1 - wwRound(2 * g);
  wwBlown = feel >= 8 ? dir : 0;
  if (feel < 3 && !rain) s.whistle = new Set(Array(13).keys());
  const bx = wwRound(s.x);
  wnBuddy(s, 0);
  if (wwBlown && v[C_SCARF] > 0.5) for (let i = 0; i < 9 + Math.min(5, tr(tr(now) / 8)); i++) {   // the scarf's end flies
    const y = WW_FLOOR - 8 - tr(i / 5) + wwRound(1.3 * Math.sin(i * 0.7 - t * 14)), x = bx + dir * (7 + i) + tr(wwLean / 2);
    for (let k = 0; k < 3; k++) wwDot(x, y + k, i % 5 > 2 ? 0xE6FFFA : k < 2 ? 0x28C8BE : 0x147D82);
  }
  if (fly >= 0) { const x = bx - 10 + wwRound(dir * fly * 45), y = WW_FLOOR - 21 - wwRound(10 * Math.sin(Math.min(3, fly * 2.2))); for (wwPass = 0; wwPass < 2; wwPass++) wwPiece(s, umb ? 'UMB' : 'HAT', x, y); }
  wwLean = wwBlown = 0;
  if (kite) {                                     // the string from its hand, the kite downwind, tugging
    const kx = bx + dir * (29 + 3 * Math.sin(t * 1.9) + 3 * g), ky = 34 - 4 * g + 2.5 * Math.sin(t * 2.7), hx = bx + dir * 8;
    for (let i = 0; i <= 20; i++) { const f = i / 20; wwDot(wwRound(hx + (kx - hx) * f), wwRound(43 + (ky - 43) * f + 4 * f * (1 - f)), 0xB4B4C8); }
    for (let y = -8; y <= 8; y++) for (let x = -8; x <= 8; x++) {
      const a = (x * dir - y) * 0.7, b = (x * dir + y) * 0.7;
      if (Math.abs(a - 1) / 8.5 + Math.abs(b) / 6 < 1) wwPx(wwRound(kx) + x, wwRound(ky) + y, (a > 1) === (b > 0) ? 0xFF3C3C : 0xFFD228);
    }
    for (let i = 0; i < 9; i++) wwDot(wwRound(kx - dir * (4 + i * 0.6)) + wwRound(1.6 * Math.sin(i * 0.9 - t * 9)), wwRound(ky + 6.5 + i), i % 3 ? 0x78B4FF : 0xFFFFFF);
  }
  if (feel >= 8 && !rain) for (let i = 0; i < (strong ? 9 : 3); i++) {   // leaves tumble by
    let X = tr((blown * (1.1 + i % 4 * 0.2) + i * 41) % (W + 20)) - 10; const y = 30 + i * 11 % 20 + wwRound(3 * Math.sin(t * 4 + i * 2)), c = [0xFF6414, 0xFFB428, 0x96C83C][i % 3];
    if (dir < 0) X = W - 1 - X;
    wwDot(X, y, c); wwDot(X + 1, y, c); if ((tr(s.n / 3) + i) & 1) wwDot(X + 2, y - 1, c); else { wwDot(X, y - 1, c); wwDot(X + 1, y + 1, c); }
  }
  const dial = w.windDir != null && w.wind != null, [, word, c] = WN_WORD.find(([to]) => feel < to) || WN_WORD[5];
  if (dial) wnArrow(w.windDir + (3 + 9 * g) * Math.sin(t * 7) * Math.min(1, now / 15));
  wwShow();
  wnHead(wnNum(w.wind), w.F ? 'WIND MPH' : 'WIND KMH', word, c);
  if (dial) wnSmall('FROM ' + WN_DIR[tr((w.windDir + 22) / 45) % 8], W - 2, WG_LABEL, true);
  wnSmall('GUSTS ' + wnNum(w.gust), 1, hexC(mixC(0xFFB428, 0xFFFFFF, g)), false);
}
// Wind and "Open the windows?" (9-window.js): both under one checkbox, one after the other.
function drawWindHumidity(it, w, ms) {
  const one = wnMs(it), k = tr(ms / one) & 1;
  wwClear(); (k ? drawWindow : drawWind)(it, w, ms % one);
}
