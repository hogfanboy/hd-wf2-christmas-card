// ---------- The now screen as cards since the new themes draw it (weather.ino tempDraw, fogDeck, wxFog; skyart.ino skSky) ----------
// The sky across the top melting into black, the cloud's shadow on it, the big temperature with a lit front, a dark side and a
// black line around it, and the fog. LED by LED, a copy of the card's code: change both together. Only in the website copy.
const SK_DAY = [[0x50A0E9, 0x7DC6FA, 0xBEE9FF], [0x141A26, 0x263042, 0x404C62], [0x0E141A, 0x1E2A32, 0x34464E], [0x282E3A, 0x444C5C, 0x687284], [0x08080E, 0x16161E, 0x2A2A34]];
const SK_EVE_AT = [-84, -48, -18, 6, 30, 54, 78], SK_EVE = [[0x50A0E9, 0x7DC6FA, 0xBEE9FF], [0x3C8CE6, 0x6EAAF5, 0xBED7FA], [0x376ED2, 0x8282E1, 0xFFBE82],
  [0x284BAA, 0x6450B4, 0xE6785A], [0x322D8C, 0x322D8C, 0x322D8C], [0x0F195A, 0x0F195A, 0x0F195A], [0, 0, 0]];
function skEve(m, q) { let n = 0; while (n < 5 && m >= SK_EVE_AT[n + 1]) n++; return mixC(SK_EVE[n][q], SK_EVE[n + 1][q], wwClamp((m - SK_EVE_AT[n]) / (SK_EVE_AT[n + 1] - SK_EVE_AT[n]), 0, 1)); }
function nowSky(w, kind) {                        // its three colors, or null at night; low: around sunrise and sunset
  const s = { sun: 0, partly: 0, rain: 2, snow: 3, storm: 4 }[kind] ?? 1;
  if (s || w.sunrise == null || !(w.sunset > 0)) return { c: w.day ? SK_DAY[s] : null, low: false };
  const now = townMin(w), eve = now - w.sunset, morn = w.sunrise - now, past = Math.abs(eve) < Math.abs(morn) ? eve : morn;
  if (Math.abs(eve) >= 84 && Math.abs(morn) >= 84) return { c: w.day ? SK_DAY[0] : null, low: false };
  return { c: past < 78 ? [0, 1, 2].map(q => skEve(past, q)) : null, low: true };
}
const nowGet = (d, x, y) => { const o = (y * W + x) * 4; return d[o] << 16 | d[o + 1] << 8 | d[o + 2]; };
const nowPut = (d, x, y, c) => { const o = (y * W + x) * 4; d[o] = c >> 16; d[o + 1] = c >> 8 & 255; d[o + 2] = c & 255; d[o + 3] = 255; };
const nowDim = (d, x, y, a, b) => { const o = (y * W + x) * 4; for (let k = 0; k < 3; k++) d[o + k] = tr(d[o + k] * a / b); };
class FogNoise {                                  // worked out at every 4th LED of every 2nd row and blended in between
  constructor(kx, ky, x0, y0, z) { Object.assign(this, { kx, ky, x0, y0, z, have: -1, b: null }); this.b = this.fill(0); }
  fill(y) { return Array.from({ length: 33 }, (_, i) => skNoise(i * 4 * this.kx + this.x0, y * this.ky + this.y0, this.z)); }
  row(y) { while (this.have < tr(y / 2)) { this.have++; this.a = this.b; this.b = this.fill(this.have * 2 + 2); } this.mid = y & 1 ? this.a.map((v, i) => (v + this.b[i]) / 2) : this.a; }
  at(x) { const i = x >> 2; return this.mid[i] + (this.mid[i + 1] - this.mid[i]) * (x & 3) * 0.25; }
}
const FOG_DOTS = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]];
function fogDeck(p, f, day) {
  const d = f * 0.012, lum = day ? 1 : 0.5, big = new FogNoise(0.055, 0.10, d, 3, d * 0.5), small = new FogNoise(0.13, 0.26, d * 1.6, 20, d + 7);
  for (let y = 0; y < 30; y++) {
    big.row(y); small.row(y);
    for (let x = 0; x < W; x++) {
      const n = big.at(x) * 0.65 + small.at(x) * 0.35, cover = (15 + n * 20 - y) / 13;
      if (cover * 16 <= FOG_DOTS[y & 3][x & 3]) continue;
      const v = Math.max(34, (150 - y * 4.2) * (0.62 + 0.76 * n)) * lum;
      nowPut(p, x, y, tr(v * 0.92) << 16 | tr(v) << 8 | Math.min(255, tr(v * 1.14)));
    }
  }
}
function fogBank(p, cx, cy, f, day) {
  const N = 92, END = 54, d = f * 0.02, sm = wwSmooth, lum = day ? 1 : 0.62, roll = new FogNoise(0.07, 0.22, d, 0, d * 0.4), half = tr(f / 2);
  const col = Array.from({ length: N }, (_, x) => {
    const out = sm((x - 32) / 60);
    return { far: cy + wxWave(x * 6 - f) / 45 + wxWave(x * 13 + half) / 80 + out * 26, near: cy + 8 + wxWave(x * 8 - f + 120) / 50 + wxWave(x * 11 + half + 180) / 90 + out * 16,
      farA: tr(255 * (1 - sm((x - 34) / 34))), nearA: tr(255 * (1 - sm((x - 40) / 54))), wispA: tr(128 * (1 - sm((x - 34) / 22)) * sm(x / 6)),
      wisp: x < 60 ? cy - 4.5 + 7 * skNoise(x * 0.06 + d * 2, 40, d * 0.3) + x * 0.06 : 0 };
  });
  for (let y = Math.max(0, cy - 20); y < END; y++) {
    roll.row(y); const melt = sm((END - y) / 9) / 255;
    for (let x = 0; x < N; x++) {
      const q = col[x], dx = x - cx, tree = Math.abs(dx) < 23 && y < cy + 24, n = roll.at(x), o = (y * W + x) * 4; let t;
      const veil = (a, g) => { if (a <= 0.01) return; const k = tr(Math.min(a, 0.94) * 256), G = tr(g * lum); [G, G + 7, Math.min(255, G + 18)].forEach((v, i) => { p[o + i] = (p[o + i] * (256 - k) + v * k) >> 8; }); };
      if (tree) { if (t = wxFir(dx + 12, y - cy + 11, 0x1E5A40, 0x143E2C)) nowPut(p, x, y, t); if (t = wxFir(dx - 13, y - cy + 8, 0x1E5A40, 0x143E2C)) nowPut(p, x, y, t); }
      if (y >= q.far && q.farA) veil(Math.min(0.62, 0.15 + (y - q.far) * 0.10) * (0.6 + 0.7 * n) * q.farA * melt, 91 + 50 * n);
      if (tree && (t = wxFir(dx + 1, y - cy + 20, day ? 0x37B468 : 0x288250, day ? 0x1E7D46 : 0x165A34))) nowPut(p, x, y, t);
      if (q.wispA) { const c = Math.abs(y - q.wisp); if (c < 3.5) veil(q.wispA * (1 - c / 3.5) / 256, 150); }
      if (y >= q.near && q.nearA) veil(Math.min(0.95, 0.14 + (y - q.near) * 0.12) * (0.55 + 0.75 * n) * q.nearA * melt, 137 + 70 * n);
    }
  }
}
function nowTemp(p, on, ink, x0, x1, y1, deg, light) {   // the card's tempDraw: on, ink = the digits' LEDs and colors
  const side = new Uint8Array(W * H), at = (x, y) => x >= 0 && x < W && y >= 0 && y < 52 && on[y * W + x], sd = (x, y) => x >= 0 && x < W && y >= 0 && y < 52 && side[y * W + x];
  for (let y = 1; y < 52; y++) for (let x = 1; x < W; x++) if (!at(x, y) && (at(x - 1, y - 1) || (x < deg && at(x - 2, y - 2)))) side[y * W + x] = 1;
  const hole = (x, y) => { let l, r, u, d; for (let k = 1; k < 7; k++) { l ||= x - k >= deg && at(x - k, y); r ||= at(x + k, y); u ||= at(x, y - k); d ||= at(x, y + k); } return l && r && u && d; };
  const src = p.slice();
  for (let y = 0; y < 52; y++) for (let x = 40; x < W; x++) {
    const v = wwClamp((y - y1) / 35, 0, 1);
    if (at(x, y) || sd(x, y)) {
      const c0 = ink[x] || hlInt(TH().main); let c;
      if (at(x, y)) { c = digitFront(c0, digitLow(c0), v); if (light === 1) c = mixC(c, 0xFF8C50, 0.15); if (light === 2) c = mixC(mixC(0xF4F6FF, 0xB4BEDC, v), c, 0.12); }
      else { c = digitSide(c0); if (light === 2) c = mixC(c, 0, 0.2); }
      nowPut(p, x, y, c); continue;
    }
    let edge = false, n = 0;
    for (let j = -1; j < 2; j++) for (let i = -1; i < 2; i++) { edge ||= at(x + i, y + j) || sd(x + i, y + j); n += !!at(x - 4 + i, y - 4 + j); }
    if (edge) { if (x < deg || !hole(x, y)) nowPut(p, x, y, 0); } else if (light !== 2 && n) nowDim(p, x, y, 14 - n, 14);
  }
}
const nowLook = () => (card.themes || 0) > 15 || card.fw === '?';
// The screen's picture: sky, icon and temperature (the lines below it are the same as before). On the canvas, which has the item's background.
function drawNow(it, w, kind, f, t, sign) {
  const grab = () => tctx.getImageData(0, 0, W, H), bg = grab(), temp = String(Math.round(w.temp)) + (curLabels ? '\x7f' : ''), dw = curLabels ? 0 : 8;
  // the digits' shape, on an empty canvas
  tctx.fillStyle = '#000'; tctx.fillRect(0, 0, W, H); tctx.textBaseline = 'alphabetic';
  fitBig(it.font, temp, curLabels ? 78 : 70);
  const tw = M(temp), x = 48 + Math.floor((80 - tw - dw) / 2), cap = capOf(), base = curLabels ? 2 + tr((40 - cap) / 2) + cap : Math.round(2 + (38 + cap) / 2);
  drawStr(it, temp, x, base, t);
  if (!curLabels) { tctx.strokeStyle = it.rainbow ? '#fff' : it.fg; tctx.lineWidth = 1.5; tctx.beginPath(); tctx.arc(x + tw + 4.5, base - cap + 3.5, 2, 0, 6.2832); tctx.stroke(); }
  const shape = grab().data, on = new Uint8Array(W * H), ink = new Int32Array(W);
  for (let i = 0; i < 52 * W; i++) { const o = i * 4; if (Math.max(shape[o], shape[o + 1], shape[o + 2]) > (curLabels ? 0 : 90)) { on[i] = 1; ink[i % W] = it.rainbow ? shape[o] << 16 | shape[o + 1] << 8 | shape[o + 2] : hlInt(it.fg); } }
  const deg = curLabels ? x + M(temp.slice(0, -1)) : x + tw, { c, low } = nowSky(w, kind), fog = kind === 'fog', p = bg.data;
  if (fog) fogDeck(p, f, w.day);
  else if (c) {
    const dark = [214, 166, 112, 62, 24];
    for (let y = 0; y < 42; y++) {
      const v = y * 2 / 41, q = v < 1 ? 0 : 1, rgb = mixC(c[q], c[q + 1], v - q);
      for (let X = 0; X < W; X++) { const a = 3 - Math.min(X, W - 1 - X), b = 3 - Math.min(y, 41 - y); if (a <= 0 || b <= 0 || a * a + b * b <= 10) nowPut(p, X, y, rgb); if (y > 36) { const o = (y * W + X) * 4; for (let k = 0; k < 3; k++) p[o + k] = p[o + k] * dark[y - 37] >> 8; } }
    }
    skSeen = new Uint8Array(W * H); wxIcon(kind, w.day, Math.max(0, f - 1)); const seen = skSeen; skSeen = null;   // the cloud one picture ago throws the shadow
    const was = (X, y) => X >= 0 && X < 48 && y >= 0 && y < 48 ? seen[y * W + X] : 0;
    if (f > 0) for (let y = 2; y < 42; y++) for (let X = 2; X < 54; X++) if (!was(X, y)) { let n = 0; for (let j = -4; j < -1; j++) for (let i = -4; i < -1; i++) n += was(X + i, y + j); if (n) nowDim(p, X, y, 14 - n, 14); }
  }
  if (fog) fogBank(p, 23, 23, f, w.day);
  tctx.putImageData(bg, 0, 0);
  if (!fog) wxIcon(kind, w.day, f);
  const im = grab(); nowTemp(im.data, on, ink, x, x + tw, base - cap, deg, fog ? (w.day ? 0 : 2) : !c ? 2 : low ? 1 : 0);
  tctx.putImageData(im, 0, 0);
  if (sign) sign();
}
