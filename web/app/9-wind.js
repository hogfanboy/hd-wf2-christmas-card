// Wind, then humidity, with the weather buddy: the previews of the card's xwind.ino, step for step (see the notes there).
// Everything is worked out from the time. Only in the website copy of the app.
const wnMs = (it) => Math.max(9, it.secs || 10) * 1000;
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
  const P = wnMs(it) / Math.max(1, tr(wnMs(it) / 9000)), PI = Math.PI, ms = ms0 % tr(P), t = ms0 / 1000;
  const wind = wnMph(w, w.wind), gust = Math.max(wind, wnMph(w, w.gust)), feel = Math.max(wind, gust * 0.7), dir = w.windDir > 0 && w.windDir < 180 ? -1 : 1;
  const q = Math.max(0, (t + 3) % 4.5 - 2.5), g = gust > wind + 4 ? Math.sin(PI * q / 2) ** 2 : 0;   // a gust every 4.5 s
  const blown = wind * t + (gust - wind) * (Math.floor((t + 3) / 4.5) + q / 2 - Math.sin(PI * q) / (2 * PI)), now = wind + (gust - wind) * g;
  const bend = dir * (Math.min(now, 45) * 0.2 + Math.min(1.5, now * 0.08) * Math.sin(t * 5));
  const s = wnDress(w, ms0, 0, 'walk'), rain = wwIsWet(s.sky), strong = feel >= 20, kite = feel >= 8 && !strong && !rain, snow = s.sky === K_SNOW;
  s.x = -16 + 160 * ms / tr(P) + dir * g * (strong ? 7 : 2);
  for (let x = 0; x < W; x++) {                   // grass
    wwDot(x, WW_FLOOR - 1, snow ? 0xDCE6FF : 0x286E32);
    if (x % 4 === 1) for (let i = 1; i < 4 + x % 3; i++) wwDot(x + wwRound(bend * i * i * 0.05), WW_FLOOR - 1 - i, snow ? 0x8296BE : 0x3CA046);
  }
  wnPine(17, 25, bend, snow); wnPine(71, 19, bend, snow); wnPine(107, 26, bend, snow);
  if (feel >= 3) for (let i = 0; i < 5; i++) {    // streaks of wind, the end of some curls up
    const len = 10 + Math.min(24, tr(now * 0.8)), y = 29 + i * 5 + i * 7 % 3, x = tr((blown * (1.6 + i % 3 * 0.4) + i * 53) % (W + 60)) - 30, X = (v) => dir > 0 ? v : W - 1 - v;
    for (let k = 0; k < len; k++) wwPx(X(x - k), y, 0xA0C8F0, 0.75 * (1 - k / len));
    if (i % 2) [[1, 0], [2, 0], [3, -1], [3, -2], [2, -3], [1, -3]].forEach(([dx, dy]) => wwPx(X(x + dx), y + dy, 0xA0C8F0, 0.75));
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
// ---------- Humidity ----------
const WH_WORD = ['DRY', 'COMFY', 'DAMP', 'STICKY', 'MUGGY'], [WH_DRY, WH_COMFY, WH_DAMP, WH_STICKY, WH_MUGGY] = WH_WORD.keys();
function whFeel(w) {                              // sticky and muggy go by the dew point, dry and damp by the humidity
  const d = w.dew == null ? 0 : w.F ? w.dew : w.dew * 1.8 + 32;
  return d >= 70 ? WH_MUGGY : d >= 62 ? WH_STICKY : w.hum >= 80 ? WH_DAMP : w.hum != null && w.hum < 32 ? WH_DRY : WH_COMFY;
}
const whColor = (v) => v < 0.5 ? mixC(0xFF9632, 0x46D25A, Math.max(0, v * 4 - 1)) : mixC(0x46D25A, 0x2D82FF, v * 2 - 1);
function drawHumidity(it, w, ms0) {
  const P = tr(wnMs(it) / Math.max(1, tr(wnMs(it) / 9000))), ms = ms0 % P, hum = w.hum ?? 50, spot = wwClamp(hum * W / 100, 14, 114), t = ms0 / 1000, f = whFeel(w);
  const go = ms / 1000 * 22 - 16, out = (P - ms) / 1000 * 30, going = go < spot, away = 146 - out > spot, here = ms / 1000 - (spot + 16) / 22, tired = f >= WH_STICKY;
  const s = wnDress(w, ms0, going ? go : away ? 146 - out : spot, going ? 'walk' : away ? 'leave' : 'start');
  if (f === WH_COMFY && !going && !away && here < 1.4) s.wv = 1 + tr(here * 25);
  if (tired) { s.val[C_BAND] = +!s.val[C_UMB]; s.val[C_SHADES] = 0; }
  const lit = wwRound(hum * 32 / 100);
  for (let i = 0; i < 32; i++) {                  // the scale: bars from dry to humid, up to today's lit
    const h = 3 + tr(i * 10 / 31), b = whColor(i / 31), c = i < lit ? b : mixC(0, b, 0.2);
    for (let y = WW_FLOOR - h; y < WW_FLOOR; y++) for (let k = 0; k < 3; k++) wwPx(i * 4 + k, y, c);
  }
  if (hum >= 40) for (let i = 0; i < (hum - 30) / 2; i++) {   // the water in the air: drops floating up
    const X = (i * 37 + 11) % W + wwRound(1.5 * Math.sin(t + i)), y = 52 - tr((t * (2.5 + i % 3) + i * 7.7) % 25);
    wwDot(X, y, 0x6EBEFF); wwDot(X, y - 1, 0x2A64B4);
  }
  if (f === WH_DAMP) for (let i = 0; i < 5; i++) for (let X = 0; X < W; X++)
    if ((X + tr(5 * Math.sin(t * 0.6 + i * 1.7)) + i * 13 + 64) % 23 < 16) { wwPx(X, 30 + i * 5, 0x96A5BE, 0.3); wwPx(X + 3, 31 + i * 5, 0x96A5BE, 0.18); }
  const weed = spot - (here - 1.6) * 34, up = f === WH_DRY && !going && !away ? 1 - (here - 1.6) ** 2 / 0.17 : 0;   // the tumbleweed it hops over
  if (up > 0) s.hop = 20;
  wnBuddy(s, up > 0 ? wwRound(12 * up) : 0);
  if (f === WH_DRY && !going) for (let y = -5; y <= 5; y++) for (let X = -5; X <= 5; X++) {
    const r = X * X + y * y; if (r > 29) continue;
    const a = -t * 7, p = X * Math.cos(a) - y * Math.sin(a), q = X * Math.sin(a) + y * Math.cos(a);
    if (r > 19 || Math.abs(p) < 0.6 || Math.abs(q - 2) < 0.6 || Math.abs(p + q + 2) < 0.8) wwDot(wwRound(weed) + X, WW_FLOOR - 6 + y - Math.abs(tr(3 * Math.sin(t * 6))), r > 19 ? 0xC88C46 : 0x8C5A28);
  }
  if (tired && !going) for (let i = 0; i < 3; i++) {   // sweat
    const q = (t * 0.9 + i * 0.37) % 1, X = wwRound(s.x) + (i === 1 ? 12 : -12 - i), y = WW_FLOOR - 17 + tr(13 * q * q);
    wwDot(X, y, 0x3C96FF); wwDot(X, y - 1, 0x8CD2FF);
  }
  wwShow();
  wnHead(wnNum(w.hum) + '%', 'HUMIDITY', WH_WORD[f], whColor(hum / 100));
  wnSmall('DEW POINT ' + wnNum(w.dew), 1, WG_LABEL, false);
  if (w.day && w.uv >= 0.5) wnSmall('UV ' + wnNum(w.uv), W - 2, uvColor(w.uv), true);
}
// Both under one checkbox, one after the other.
function drawWindHumidity(it, w, ms) {
  const one = wnMs(it), k = tr(ms / one) & 1;
  wwClear(); (k ? drawHumidity : drawWind)(it, w, ms % one);
}
