// Air quality: the buddy walks the air of the next 12 hours. The preview of the card's xair.ino, step for step (see the
// notes there), on the same walk as the 12 hours (8-walk.js). Only in the website copy of the app.
const XA_WORD = ['GOOD AIR', 'FAIR AIR', 'POOR AIR', 'BAD AIR', 'VERY BAD', 'DANGER'], XA_COLOR = AQI_COLOR.map(c => parseInt(c.slice(1), 16));
const xaOn = (w) => w.hr?.length >= 13 && w.aqi >= 0 && w.aqH?.length >= 13;
function xaAqi(w, h) {                            // hour h from now
  let off = (w.hr0 - w.aqHr0 + 24) % 24; if (off > 2) off = 0;
  return h ? w.aqH[Math.min(h + off, w.aqH.length - 1)] : w.aqi;
}
function xaPos(a, n) { const B = [0, 50, 100, 150, 200, 300, 500], c = aqiCat(a); return wwClamp(tr((a - B[c]) * n / (B[c + 1] - B[c])), 0, n - 1); }
function xaSlots(w) {
  const f = wwHours(w); f.air = true; f.F = w.F;
  for (let h = 0; h < 13; h++) { const a = xaAqi(w, h); f.lvl[h] = aqiCat(a); f.kind[h] = K_CLOUD; f.pop[h] = 0; f.bar[h] = 3 + f.lvl[h] * 3 + xaPos(a, 3); }
  return f;
}
const xaWarm = (h, f) => wwF.t[h] >= (wwF.F ? f : (f - 32) / 1.8);
const xaAt = (x) => { let h = 0; while (h < 12 && x >= wwEdge(h + 1)) h++; return h; };
function xaPlan(s) {                              // no fun in poor air; in good air a butterfly instead of the leaf
  for (let h = 0; h < 13; h++) {
    if (wwF.lvl[h] > 1) s.whistle.delete(h);
    if (wwF.lvl[h] !== 1) s.kick.delete(h);
    if (Math.max(wwF.lvl[h], wwF.lvl[Math.min(12, h + 1)]) > 1) s.wave.delete(h);
  }
}
function xaNext(s) {                              // one step: coughs, breaths and the butterfly, all while it walks
  const h = xaAt(s.x + 6), l = wwF.lvl[h], was = xaAt(s.x + 6 - WW_QSTEP) !== h && l < 2 && wwF.lvl[h - 1] > 1;
  if (s.cough && ++s.cough > 11) s.cough = 0;
  if (s.sniff && ++s.sniff > 34) s.sniff = 0;
  const free = !s.wv && !wwAsleep(s) && s.phase === 'walk';
  if (free && l > 1 && !s.to[C_MASK] && !s.cough && s.n % 28 === 0) { s.cough = 1; s.sniff = 0; }
  if (free && l < 2 && (was || (s.x > WW_QX + 3 && s.x <= WW_QX + 3 + WW_QSTEP))) s.sniff = 1;
  const b = xaAt(s.x + 19), near = !wwF.lvl[b] && wwF.day[b] && xaWarm(b, 55) && s.x < 108;
  s.fly = wwClamp(s.fly + (near ? 0.05 : -0.05));
}
function xaGround(s) {
  const STEM = [0x00961E, 0x966E00], BLADE = [0x3CF050, 0xFFDC32], HEAD = [0xFF5AAA, 0xFFFFFF, 0xFFC81E, 0x78B4FF], t = s.n * 0.04;
  for (let h = 0; h < 13; h++) for (let x = wwEdge(h); x < wwEdge(h + 1); x++) {
    const l = wwF.lvl[h], b = wwF.bar[h];
    if (l < 2) {                                  // grass; frost on it in the cold
      const top = b + (x * 7 + tr(x / 3)) % 3, sway = Math.sin(t * 1.6 + x * 0.21) > 0.35;
      for (let y = 0; y < top; y++) wwPx(x + (y === top - 1 && sway), WW_FLOOR - 1 - y, y === top - 1 && !xaWarm(h, 41) ? 0xD2EBFF : y > top - 3 ? BLADE[l] : STEM[l]);
    } else if (x < wwEdge(h + 1) - 1) for (let y = 0; y < b; y++) wwPx(x, WW_FLOOR - 1 - y, mixC(0, XA_COLOR[l], y === b - 1 ? 1 : 0.7));
  }
  for (let i = 0; i < 12; i++) {                  // flowers, or little fir trees with snow in the cold; only in good air, dandelions in fair air
    const x = 5 + i * 11 + i * 7 % 5, h = xaAt(x), y = WW_FLOOR - 6 - wwF.bar[h] - i % 3;
    if (wwF.lvl[h] > 1 || xaAt(x - 2) !== h || xaAt(x + 2) !== h) continue;
    if (wwF.lvl[h]) {                             // fair air has pollen in it: dandelion clocks, their seeds fly off (xaFloat)
      if (i % 2 || !xaWarm(h, 41)) continue;
      for (let k = y; k < WW_FLOOR - 3; k++) wwPx(x, k, 0x8CA028);
      for (let r = -3; r <= 3; r++) for (let c = -3; c <= 3; c++) { const d = r * r + c * c; if (d < 11 && (d > 4 || !((r + c) & 1))) wwPx(x + c, y - 2 + r, !d ? 0xB48C46 : d > 7 ? 0xBEC8DC : 0xFFFFFF); }
      continue;
    }
    if (!xaWarm(h, 41)) {
      const a = 10 + i % 3 * 2;
      for (let r = 0; r < a; r++) { const w = tr((r % 4 + 1) / 2) + tr(r / 4); for (let c = -w; c <= w; c++) wwPx(x + c, WW_FLOOR - 2 - wwF.bar[h] - a + r, r < 2 || (r % 4 === 3 && Math.abs(c) === w) ? 0xFFFFFF : c < 0 ? 0x1EB45A : 0x0A6E3C); }
      continue;
    }
    const sway = +(Math.sin(t * 1.6 + x * 0.21) > 0.35);
    for (let k = y + 2; k < WW_FLOOR - 3; k++) wwPx(x, k, 0x28C83C);
    for (let r = -1; r <= 1; r++) for (let c = -1; c <= 1; c++) if (r || c) wwPx(x + sway + c, y + r, HEAD[i % 4]);
    wwPx(x + sway, y, i % 4 === 2 ? 0xFF6400 : 0xFFDC1E);
  }
}
function xaSmoke(s) {
  const TONE = [[0, 0], [0, 0], [0x5A4628, 0xD2AA78], [0x5A322D, 0xC88C7D], [0x463055, 0xAA82BE], [0x46202D, 0xAA6478]], t = s.n * 0.04; let any = false;
  for (let x = 0; x < W; x++) {
    const l = wwF.lvl[xaAt(x)]; let n = 0;
    for (let i = -4; i <= 4; i++) n += wwF.lvl[xaAt(wwClamp(x + i, 0, W - 1))] > 1;
    any ||= l > 1; wwFade[x] = l > 1 ? tr(255 * Math.max(0, 2 * n - 9) / 9) / 255 : 0;   // thins out towards better air
    wwTone[x] = TONE[l].map(c => [c >> 16, c >> 8 & 255, c & 255]);
  }
  if (!any) return;
  wwN = s.n;
  const layer = (L, speed, dim) => { for (const [id, at, y] of L) for (let x = (at + tr(t * speed)) % 150 - 150; x < W; x += 150) wwCloud(id, x, y, dim); };
  layer([[1, 10, 26], [2, 62, 27], [0, 100, 26]], 1.3, 0.45);
  layer([[2, 0, 29], [0, 34, 28], [1, 78, 30], [3, 122, 31]], 3, 1);
}
function xaFloat(s) {                             // what hangs in the air: dandelion seeds, fireflies, glitter or dust
  const t = s.n * 0.04;
  for (let i = 0; i < 22; i++) {
    const p = (i * 37.7 + t * (2.5 + i % 3)) % (W + 6) - 3, h = xaAt(p), l = wwF.lvl[h], x = wwRound(p), y = 28 + i * 11 % 18 + wwRound(1.5 * Math.sin(t * 1.3 + i));
    if (l === 0 && !xaWarm(h, 41)) { if (i % 2 && Math.sin(t * 3 + i * 1.9) > 0.6) wwDot(x, y, 0xC8E6FF); }
    else if (l === 0 && !wwF.day[h]) { if (i % 2 && Math.sin(t * 2.2 + i * 1.9) > 0) { wwDot(x, y, 0xE6FF50); wwDot(x + 1, y, 0x647814); } }
    else if (l === 0) continue;                   // nothing: that is what makes it good
    else if (l === 1) { if (i % 3 === 0 && xaWarm(h, 41)) { for (let c = -1; c <= 1; c++) wwDot(x + c, y - 1 - !c, 0xFFFFFF); wwDot(x, y, 0xC8D2E6); wwDot(x, y + 1, 0xB48C46); } }
    else wwDot(x, y + 6, mixC(XA_COLOR[l], 0xFFFFFF, 0.3));
  }
}
const XA_WING = ['aa...aaaba.aba.aabaa.aba.aba.a...a.', '.a...a..ba.ab...aba....a.a.........'];
function xaButterfly(s) {
  if (s.fly < 0.02) return;
  const t = s.n * 0.04, x = wwRound(s.x + 15 + 4 * Math.sin(t * 1.7)), y = wwRound(29 + 3 * Math.sin(t * 2.9) - 24 * (1 - s.fly)), a = XA_WING[tr(s.n / 3) & 1];
  for (wwPass = 0; wwPass < 2; wwPass++) for (let i = 0; i < 35; i++) if (a[i] !== '.') wwPut(x + i % 7, y + tr(i / 7), a[i] === 'a' ? 0xFF8C1E : 0xFFFFFF, false, 1);
}
function xaBreath(s, bx) {
  if (noBud()) return;
  if (s.sniff && s.sniff < 20) for (let i = 0; i < 3; i++) {   // fresh air streams in
    const q = (s.sniff + i * 3) % 10, x = bx + 22 - q - i, y = WW_FLOOR - 12 + tr((i - 1) * (10 - q) / 2);
    for (let k = 0; k < 3; k++) wwDot(x + k, y, k ? 0x3CA0E6 : 0xBEF0FF);
  }
  if (s.cough > 2) for (let i = 0; i < 7; i++) {
    const q = s.cough - 2, x = bx + 6 + wwRound(q * (1 + i % 3 * 0.45)), y = WW_FLOOR - 9 + wwRound((i - 3) * q * 0.22);
    wwDot(x, y, 0xFFFFFF); if (i & 1) wwDot(x + 1, y, 0xBEBEBE);
  }
}
const xaMs = (it, w) => wwOwnMs(it, w, 'air', xaSlots);
function drawAirWalk(it, w, ms) {
  const s = wwOwnPlay(it, w, 'air', xaSlots, ms), l = aqiCat(w.aqi);
  wwClear(); xaSmoke(s); xaGround(s); xaFloat(s); xaButterfly(s); wwScene(s); xaBreath(s, wwRound(s.x));
  for (let y = WW_TOP; y < 26; y++) for (let x = 0; x < W; x++) wwPx(x, y, 0);   // nothing flies through the numbers
  wwShow();
  for (let k = 0; k < 5; k++) {
    const v = xaAqi(w, k * 3);
    if (k) wgSmall(String(v), wgX(k), 18, AQI_COLOR[aqiCat(v)]);
    wgSmall(wgHour(w, k * 3), wgX(k), 56, WG_LABEL);
  }
  const n = String(w.aqi); setF(10); const nw = M(n); setF(9);
  const x = tr((W - nw - 7 - M(XA_WORD[l])) / 2);
  tctx.textBaseline = 'alphabetic'; tctx.fillStyle = AQI_COLOR[l];
  T(XA_WORD[l], x + nw + 7, 16); setF(10); T(n, x, 16);
}
