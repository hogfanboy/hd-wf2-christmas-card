// "Open the windows?": the preview of the card's xwindow.ino, step for step (see the notes there; change them together).
// The limits, in whole degrees F: up to and including these it's fine to open.
const WO_DEW = 59, WO_COLD = 55, WO_HOT = 80, WO_AIR = 100;
const WO_WORD = [['COMFY', 0x46E05A], ['DRY', 0xFFA03C], ['STICKY', 0x50B4FF], ['MUGGY', 0x50B4FF], ['RAIN', 0x50B4FF], ['SNOW', 0xD2EBFF], ['BAD AIR', 0xE6AA3C], ['COLD', 0xA0DCFF], ['HOT', 0xFF8C28]];
const [WO_COMFY, WO_DRY, WO_STICKY, WO_MUGGY, WO_RAIN, WO_SNOW, WO_BADAIR, WO_COOL, WO_WARM] = WO_WORD.keys();   // the first two: open
const woF = (w, v) => w.F ? wwRound(v) : wwRound(wwRound(v) * 1.8 + 32);   // as shown, in F
const woKind = (w) => WW_KIND.indexOf(wgKind(w.code, w.temp, w.F, w.code > 48 ? 100 : 0));
function woWhy(w) {
  const k = woKind(w), t = woF(w, w.temp), d = w.dew == null ? 0 : woF(w, w.dew);
  return k === K_SNOW ? WO_SNOW : k === K_RAIN || k === K_STORM ? WO_RAIN : w.aqi > WO_AIR ? WO_BADAIR : d >= 70 ? WO_MUGGY : d > WO_DEW ? WO_STICKY
    : t < WO_COLD ? WO_COOL : t > WO_HOT ? WO_WARM : w.hum != null && w.hum < 32 ? WO_DRY : WO_COMFY;
}
const WO_X0 = 70, WO_X1 = 123, WO_Y0 = 5, WO_Y1 = 51;   // the window's opening
const woPx = (x, y, c, a) => { if (x >= WO_X0 && x < WO_X1 && y >= WO_Y0 && y < WO_Y1) wwPx(x, y, c, a); };
const woRect = (x0, y0, x1, y1, c) => { for (let y = y0; y < y1; y++) for (let x = x0; x < x1; x++) wwPx(x, y, c); };
function woNumber(s, x0, top) {                   // a lit front and a solid side in the theme's own darker shades
  const m = parseInt(TH().main.slice(1), 16), on = Array.from({ length: 27 }, () => []);
  const shade = (k, n) => [16, 8, 0].reduce((c, q) => c << 8 | tr(k * ((m >> q & 255) / 255) ** n), 0), low = shade(255, 3), side = shade(148, 5);
  PJFont.draw(11, s, x0, top + PJFont.SIZES[11][0], (x, y) => { if (on[y - top] && x < 62) on[y - top][x] = 1; });
  for (let y = 0; y < 26; y++) {
    const v = y / 23, c = v < 0.45 ? mixC(mixC(m, 0xFFFFFF, 0.45), m, v / 0.45) : mixC(m, low, Math.min(1, (v - 0.45) / 0.55));
    for (let x = 0; x < 64; x++) if (on[y][x]) wwPx(x, top + y, c); else if (on[y - 1]?.[x - 1] || on[y - 2]?.[x - 2]) wwPx(x, top + y, side);
  }
}
function woTree(cx, gy, k, c, sway) {             // three round lumps of leaves on a trunk
  const B = [[cx + sway, gy - 7 * k, 3.6 * k], [cx - 2.6 * k + sway * 0.7, gy - 4.6 * k, 2.8 * k], [cx + 2.7 * k + sway * 0.7, gy - 4.8 * k, 2.7 * k]];
  for (let y = tr(gy - 3 * k); y < gy + 2; y++) for (let i = 0; i < (k > 1 ? 2 : 1); i++) woPx(wwRound(cx) + i, y, c[4]);
  for (let y = Math.floor(gy - 11 * k); y <= gy - 1.5 * k; y++) for (let x = Math.floor(cx - 6 * k); x <= cx + 6 * k; x++) {
    let z = -1, l = 0;
    for (const b of B) { const dx = x - b[0], dy = y - b[1], q = b[2] * b[2] - dx * dx - dy * dy; if (q > 0 && Math.sqrt(q) > z) { z = Math.sqrt(q); l = (-0.45 * dx - 0.62 * dy + 0.64 * z) / b[2]; } }
    if (z >= 0) woPx(x, y, skRamp(c.slice(0, 4), l * 0.85 + 0.15));
  }
}
const WO_SKY = { mist: [0x50737D, 0x829E8A, 0xC3BE8C], hot: [0xF05A00, 0xFFA023, 0xFFE68C], haze: [0x6E5532, 0x9B783C, 0xB49655], cold: [0x5A8CD2, 0x96BEEB, 0xDCEBFA],
  night: [0x060A28, 0x14215A, 0x4664AA], gray: [0x5F7896, 0x8CA5C3, 0xC8D7E6], rain: [0x2D3746, 0x465569, 0x6E8291], clear: [0x1E6EE0, 0x50AAFF, 0xC8EBFF] };
// far hill, its foot, near hill, its foot; the leaves from shade to light, the trunk
const WO_LAND = [[0x5AB4A0, 0x3C8C82, 0x96E646, 0x1E8C32, 0x0F5A28, 0x238C32, 0x5AC83C, 0xB4F064, 0x78461E], [0x8C9B82, 0x6E7D69, 0xA0A55A, 0x5F692D, 0x374B28, 0x556932, 0x828C41, 0xAFB464, 0x64411E],
  [0xC8D7EB, 0xAABED7, 0xFFFFFF, 0x96B4E1, 0x375F5F, 0x6E9696, 0xE1EBFA, 0xFFFFFF, 0x78461E], [0x78A08C, 0x6E9678, 0x6EA050, 0x376E3C, 0x235537, 0x377346, 0x5A9655, 0x82B46E, 0x503C28],
  [0xC86E1E, 0xA05014, 0xE1B43C, 0x96641E, 0x6E5A14, 0x968220, 0xC8AA32, 0xF0D25A, 0x78461E], [0x82693C, 0x735A32, 0x6E5F32, 0x463719, 0x372D14, 0x4B3C1E, 0x645028, 0x786432, 0x3C2814],
  [0x465F69, 0x3C5055, 0x3C7846, 0x19412D, 0x0F3223, 0x1E5032, 0x326E41, 0x4B8C55, 0x322319]];
function woOutside(w, why, kind, t) {
  const clear = kind === K_SUN || kind === K_PARTLY, mist = why === WO_STICKY || why === WO_MUGGY, day = w.day, bad = why === WO_BADAIR, snow = why === WO_SNOW;
  const s = bad ? 'haze' : mist ? 'mist' : kind === K_RAIN || kind === K_STORM ? 'rain' : !clear ? 'gray' : why === WO_WARM ? 'hot' : why === WO_COOL ? 'cold' : 'clear';
  const g = bad ? 5 : mist ? 3 : why === WO_RAIN ? 6 : snow ? 2 : why === WO_COOL ? 1 : why === WO_WARM ? 4 : 0;
  const sky = WO_SKY[s].map((c, q) => day ? c : mixC(WO_SKY.night[q], c, ['clear', 'hot', 'cold'].includes(s) ? 0 : 0.22)), c = WO_LAND[g].map(c => day ? c : mixC(0x0A1440, c, 0.34));
  for (let y = WO_Y0; y < WO_Y1; y++) { const k = skRamp(sky, (y - WO_Y0) / 34); for (let x = WO_X0; x < WO_X1; x++) wwPx(x, y, k); }
  const drawn = clear && !bad && !mist;
  if (!day && clear) for (let i = 0; i < 14; i++) woPx(WO_X0 + 2 + i * 23 % 49, WO_Y0 + 2 + i * 11 % 27, 0xFFFFFF, 0.45 + 0.4 * Math.sin(t * 2 + i * 1.9));
  if (bad || mist) {                              // a dull disc behind the haze
    if (day && kind <= K_FOG) for (let y = 7; y < 23; y++) for (let x = 76; x < 93; x++) { const d = Math.hypot(x - 84, y - 14.5); if (mist) woPx(x, y, 0xF0F0D2, 0.7 * wwClamp(1.6 - d / 5)); else if (d < 4.6) woPx(x, y, d < 3.2 ? 0xE68232 : 0xC85A1E); }
  } else if (drawn) { if (day) skSun(84.5, 15, why === WO_WARM ? 5.5 : 4.9, t, why === WO_WARM ? 1 : 0.7, wwPx); else wwDisc(84, 18); }
  if (drawn && kind === K_PARTLY) for (let i = 0; i < 2; i++) skCloud(62 + (i * 34 + 27 + t * 1.5) % 72, i ? 29 : 21, i, i ? 0.36 : 0.44, i, t, day ? 'white' : 'night', WO_X0, WO_X1 - 1, null, wwPx);
  else if (!clear && !mist && !bad) for (let i = 0; i < 4; i++) skCloud(61 + (i * 18 + t * 1.5) % 72, 15 + i % 2 * 3, i, 0.5, i, t, !day ? 'night' : kind === K_STORM ? 'storm' : kind === K_RAIN ? 'rain' : kind === K_SNOW ? 'gray' : 'white', WO_X0, WO_X1 - 1, null, wwPx);
  const near = [];
  for (let x = WO_X0; x < WO_X1; x++) {
    const far = 37.2 + 2.3 * Math.sin(x / 9 + 1) + 1.4 * Math.sin(x / 4.1), n = near[x - WO_X0] = 41.8 + 2.5 * Math.sin(x / 13 + 3.4);
    for (let y = Math.ceil(far); y < WO_Y1; y++) wwPx(x, y, y < n ? mixC(c[0], c[1], wwClamp((y - far) / 7.4)) : mixC(c[2], c[3], wwClamp((y - n) / 10)));
  }
  const sway = g === 3 || g === 5 ? 0 : 0.5 * Math.sin(t * 1.7);
  woTree(80, near[10] + 0.5, 1.05, c.slice(4), sway); woTree(114, near[44] + 0.5, 0.85, c.slice(4), sway);
  if (why === WO_RAIN) for (let i = 0; i < 46; i++) {
    const x = WO_X0 + i * 37.7 % 66, b = (i * 23.3 + t * 62) % 54 - 5;
    [0x5A8CC8, 0x78B4F0, 0xA0D2FF, 0xD2F0FF].forEach((c, k) => woPx(wwRound(x - k * 0.34 - b * 0.1), WO_Y0 + tr(b) + k, c, 0.85));
  }
  if (snow) for (let i = 0; i < 52; i++) woPx(WO_X0 + wwRound((i * 29.3 + 55 + 2 * Math.sin(t * 1.3 + i)) % 53), WO_Y0 + tr((i * 17.9 + t * (6 + i % 3 * 2)) % 46), 0xFFFFFF, 0.95);
}
function woBead(x, y, large) {                    // a drop on the glass: dark above, light below, a glint
  const C = [0x145078, 0x1E78B4, 0x50AAE1, 0xBEEBFF], n = large ? 4 : 2;
  for (let j = 0; j < n; j++) for (let i = 0; i < n; i++) if (!large || i % 3 || j % 3) woPx(x + i, y + j, C[large ? j : j * 2 + 1], 0.95);
  woPx(x + large, y + large, 0xFFFFFF);
}
function woGlass(w, why, on, t) {                 // on = how far the window is shut: fog and drops, rain, frost; haze either way
  const mist = why === WO_STICKY || why === WO_MUGGY, rain = why === WO_RAIN, haze = why === WO_BADAIR, ice = woF(w, w.temp) <= 32 && !haze, dark = w.day ? 1 : 0.4;
  if (mist || haze || ice) for (let y = WO_Y0; y < WO_Y1; y += 2) for (let x = WO_X0; x < WO_X1; x += 2) {
    const n = haze ? skNoise(x * 0.07 + t * 0.15, y * 0.14, t * 0.2) : skNoise(x * (ice ? 0.5 : 0.13), y * (ice ? 0.5 : 0.13), 3);
    for (let j = 0; j < 2; j++) for (let i = 0; i < 2; i++) {
      const X = x + i, Y = y + j;
      if (!ice) { woPx(X, Y, mixC(0, haze ? 0x9B7837 : 0xB4D2DC, dark), haze ? 0.34 + 0.22 * n : 0.08 + on * (0.2 + 0.42 * n)); continue; }
      const half = X < 96 ? X - WO_X0 : WO_X1 - 1 - X, inn = X < 96 ? 95 - X : X - 96, e = Math.min(half, inn, Y - WO_Y0, WO_Y1 - 1 - Y), q = WO_Y1 - 1 - Y;
      woPx(X, Y, mixC(0, 0xFFFFFF, w.day ? 1 : 0.6), on * wwClamp(Math.min(0.9, 0.62 + 0.6 * n - Math.min(e / 3.5, Math.hypot(half, q) / 11))));
    }
  }
  if (!(mist || rain) || on < 0.9) return;
  for (let i = 0; i < (rain ? 12 : 22); i++) woBead(WO_X0 + 1 + (i * 19 + tr(i / 5) * 3) % 49, WO_Y0 + 2 + i * 13 % 41, +(i % 3 === 0));
  for (let i = 0; i < 4; i++) {                   // some run down and leave a clear track
    const x = WO_X0 + 4 + i * 13, y = WO_Y0 - 3 + tr((t * (3 + i * 0.8) + i * 19) % 66);
    for (let k = 1; k < 20; k++) woPx(x + wwRound(0.7 * Math.sin((y - k) * 0.35 + i)), y - k, mist ? 0x375F64 : 0x283C50, 0.6 * (1 - k / 20) * dark);
    woBead(x + wwRound(0.7 * Math.sin(y * 0.35 + i)), y, 0);
  }
}
function woSash(xe, side, o) {                    // one of the two halves; o: 0 = shut, 1 = swung out, seen from the side
  const wide = 26.5 - 17.5 * o, lean = 6 * o;
  for (let u = 0; u < wide; u++) {
    const f = u / wide, a = WO_Y0 + lean * f, b = WO_Y1 - lean * 0.8 * f, thick = 1 + o * 0.9, far = u >= wide - thick, x = xe + side * u;
    for (let y = Math.ceil(a); y < b; y++) {
      if (far || (u < 1 && o > 0.2) || y < a + thick || y >= b - thick || y === 27) woPx(x, y, far ? 0xFFF5E1 : 0xDCC8AA);
      else if (o > 0.2) woPx(x, y, 0xC8F0FF, (u + y) % 13 < 3 ? 0.4 : 0.2);
    }
  }
}
const WO_CLOTH = [0x0A4655, 0x147887, 0x28AAB4, 0x82E6E1];
function woCurtain(xe, side, y0, y1, wide, blow, t) {   // from row y0 to y1 at the edge xe; the breeze lifts its hem by blow LEDs
  const sin = Math.sin, bot = y1 - Math.abs(blow) * 0.28 * (1 + 0.25 * sin(t * 2.1)), way = blow < 0 ? -1 : 1, lift = Math.min(1, Math.abs(blow));
  for (let y = y0; y < y1 + 2; y++) {
    const v = (y - y0) / (y1 - y0), push = (blow * v ** 1.6 * (1 + 0.22 * sin(t * 2.1 - v * 3.2)) + 0.9 * lift * way * v * sin(t * 3.4 - v * 6)) * side;
    const lo = push > 0 ? push * 0.35 : push, hi = wide * (1 + 0.25 * v) + push;
    for (let u = Math.ceil(lo - 0.01); u < hi; u++) {
      const a = (u - lo) / (hi - lo) * 4 * Math.PI, hem = bot + 1.3 * sin(a + t * 2 * lift);
      if (y >= hem) continue;
      const l = 0.52 + 0.42 * sin(a + v * 1.2 * way + 0.5) + 0.12 * (1 - v);
      wwPx(xe + u * side, y, skRamp(WO_CLOTH, hem - y < 1.6 ? l * 0.75 : l));
    }
  }
}
function woBreeze(x, y, t, ph, a0) {              // a line of fresh air that comes in and ends in a curl
  const q = (t * 0.33 + ph) % 1, head = x - q * 62, a = a0 * budSmooth(Math.min(q * 5, (1 - q) * 3.2)), at = (X) => wwRound(y + 1.5 * Math.sin(X * 0.22 + ph * 9));
  for (let k = 0; k < 17; k++) wwPx(wwRound(head + k), at(head + k), 0xDCF5FF, a * (1 - k / 17) * 0.95);
  for (const [dx, dy] of [[1, 0], [2, -1], [3, -2], [3, -3], [2, -4], [1, -3], [0, -2]]) wwPx(wwRound(head) - dx, at(head) + dy, 0xDCF5FF, a * 0.95);
}
function woBuddy(w, why, ms, t) {                 // on the windowsill, dressed for the answer
  const sweat = why === WO_STICKY || why === WO_MUGGY, hour = tr(((Date.now() / 1000 + (w.off ?? 0)) % 86400 + 86400) % 86400 / 3600), s = wnDress(w, ms, 97, 'start'), v = s.val;
  v.fill(0); s.light = 1; s.sky = why === WO_SNOW ? K_SNOW : why <= WO_DRY ? K_SUN : K_CLOUD;
  if (why === WO_COMFY && !w.day && (hour >= 21 || hour < 6)) { v[C_CAP] = 1; s.sleep.add(0); s.nap = s.n; }
  else if (why === WO_COMFY) { const here = (t + 3) % 4; if (here < 1.4) s.wv = 1 + tr(here * 25); }
  if ((why === WO_DRY || why === WO_WARM) && w.day) v[C_SHADES] = 2;
  if (sweat || why === WO_WARM) v[C_BAND] = 1;
  if (why === WO_RAIN) v[C_PHONES] = 1;
  if (why === WO_SNOW) v[C_HAT] = 1;
  if (why === WO_COOL) v[C_MUFFS] = 1;
  if (why === WO_SNOW || why === WO_COOL) v[C_SCARF] = 1;
  if (why === WO_BADAIR) v[C_MASK] = 1;
  wnBuddy(s, 0);
  if (!noBud() && (sweat || why === WO_WARM)) for (let i = 0; i < 2; i++) {
    const q = (t * 0.8 + i * 0.5) % 1, X = 97 + (i ? 12 : -13), y = WW_FLOOR - 17 + tr(13 * q * q);
    for (let k = 0; k < 4; k++) wwPx(X + (k & 1), y + tr(k / 2), k ? 0x46A0FF : 0xE6F5FF);
    wwPx(X, y - 1, 0x46A0FF);
  }
}
function drawWindow(it, w, ms) {
  const why = woWhy(w), open = why <= WO_DRY, t = ms / 1000, swing = budSmooth((t - 0.2) / 0.8), o = open ? swing : 1 - swing;   // it swings open, or shut
  woNumber(wnNum(w.dew), 1, 12);
  woOutside(w, why, woKind(w), t + 40);
  woGlass(w, why, 1 - o, t + 40);
  woSash(WO_X0, 1, o); woSash(WO_X1 - 1, -1, o);
  woRect(WO_X0 - 2, 2, WO_X1 + 2, 3, 0);          // the wall over it, the frame, the rod and the sill
  woRect(WO_X0 - 2, 3, WO_X1 + 2, 5, 0xFFF5E1); woRect(WO_X0 - 2, 5, WO_X0, 52, 0xFFF5E1); woRect(WO_X1, 5, WO_X1 + 2, 52, 0xE6D2B4); woRect(WO_X0, WO_Y1, WO_X1, 52, 0xB49678);
  woRect(62, 0, W, 1, 0xE6BE82); woRect(62, 1, W, 2, 0x8C643C);
  if (o > 0.5) { woBreeze(112, 15, t, 0.1, o * 2 - 1); woBreeze(114, 24, t, 0.6, o * 2 - 1); }
  woCurtain(W, -1, 1, 53, 7 - 2 * o, -2.5 * o, t + 0.7); woCurtain(WO_X0 - 5 + wwRound(2 * o), 1, 1, 53 + wwRound(o), 7 - o, -9 * o, t);
  woRect(WO_X0 - 4, 52, W, 54, 0xFFF5E1); woRect(WO_X0 - 4, 54, W, 56, 0xC8AA82); woRect(WO_X0 - 3, 56, W - 1, 57, 0x6E5037);
  woBuddy(w, why, ms, t);
  wwShow();
  L('DEW POINT', 1, 1, TH().dim);
  setF(9); tctx.textBaseline = 'alphabetic'; tctx.fillStyle = hexC(WO_WORD[why][1]); T(WO_WORD[why][0], 1, 40 + capOf());
  L('HUMID', 1, 54, TH().dim); L(wnNum(w.hum) + '%', LW('HUMID ') + 1, 54, TH().main);
}
