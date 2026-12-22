// The weather buddy walks the 12 hours: the preview of the card's wxwalk.ino, step for step (see the notes there).
// Only in the website copy of the app (tools/build-web.mjs WEBSITE_ONLY). Pictures: web/budwalk.js (tools/make-buddy.py).
// Everything is drawn into one 128x64 buffer first (wwBuf), the numbers go on top with the app's own letters.
const WW_TOP = 12, WW_FLOOR = 54, WW_NIGHT = 16, WW_STEP = 17 * 0.04;
const WW_KIND = ['sun', 'partly', 'cloud', 'fog', 'rain', 'snow', 'storm'], [K_SUN, K_PARTLY, K_CLOUD, K_FOG, K_RAIN, K_SNOW, K_STORM] = WW_KIND.keys();
const WC = ['shades', 'umb', 'hat', 'muffs', 'band', 'scarf'], [C_SHADES, C_UMB, C_HAT, C_MUFFS, C_BAND, C_SCARF] = WC.keys();
const wwRound = (v) => Math.sign(v) * Math.round(Math.abs(v)), wwClamp = (v, a = 0, b = 1) => Math.max(a, Math.min(b, v));
const wwSmooth = (v) => { v = wwClamp(v); return v * v * (3 - 2 * v); };
const wwX = (h) => { const k = wwClamp(tr(h / 3), 0, 3); return wgX(k) + (wgX(k + 1) - wgX(k)) * (h / 3 - k); };
const wwEdge = (h) => h <= 0 ? 0 : h >= 13 ? W : wwRound((wwX(h - 1) + wwX(Math.min(h, 12))) / 2);
const wwLight = (sky) => sky >= WW_NIGHT ? 0.86 : [1, 0.97, 0.9, 0.86, 0.88, 0.94, 0.82][sky];
const wwBank = (k) => k >= K_CLOUD && k <= K_STORM;
const wwKindOf = (w, h) => WW_KIND.indexOf(wgKind(w.hr[h][1], w.hr[h][0], w.F, w.hr[h][2]));
function wwDress(w, h, was) {                     // which pieces hour h needs
  const [t, , , day] = w.hr[h], k = wwKindOf(w, h), F = w.F;
  const cold = t <= (F ? 40 : 4) + (was?.[C_SCARF] ? (F ? 3 : 2) : 0), hot = t >= (F ? 85 : 29) - (was?.[C_BAND] ? (F ? 3 : 2) : 0);
  const wet = k === K_RAIN || k === K_STORM, r = [0, +wet, +(k === K_SNOW), +(cold && k !== K_SNOW), +(hot && !cold && !wet && k !== K_SNOW), +cold];
  if (day && (k === K_SUN || k === K_PARTLY)) r[C_SHADES] = k === K_SUN || r[C_MUFFS] || r[C_BAND] ? 2 : 1;
  return r;
}
function wwBest(w) {                              // the nicest hour to be outside, -1 = none
  let best = -1, top = -1;
  for (let h = 0; h < 13; h++) {
    const [t0, , pop, day] = w.hr[h], k = wwKindOf(w, h);
    if (!day || pop >= 30 || k > K_FOG) continue;
    const t = w.F ? t0 : t0 * 1.8 + 32, s = 3 - k - (pop || 0) / 40 - Math.abs(t - wwClamp(t, 55, 75)) / 12 + t / 500;
    if (best < 0 || s > top) { best = h; top = s; }
  }
  return best;
}
function wwStart(w, dog) {
  const s = { w, phase: 'enter', i: 1, j: 0, n: 0, len: 0, off: false, on: false, met: false, lead: false, trot: false, best: dog ? wwBest(w) : -1, side: 1, face: 1,
    kind: [], snowy: [], x: -16, h: 0, age: 0, dog: 0 };
  let a = wwDress(w, 0), changes = 0;
  s.to = a.slice(); s.from = [0, 0, 0, 0, 0, 0]; s.val = a.slice();
  for (let h = 1; h < 13; h++) { const b = wwDress(w, h, a); if (b.some((v, i) => v !== a[i])) changes++; a = b; }
  s.pace = Math.min(0.95, 6.5 / Math.max(1, changes));
  for (let h = 0; h < 13; h++) {
    const k = wwKindOf(w, h);
    s.kind[h] = k + (!w.hr[h][3] && k <= K_PARTLY ? WW_NIGHT : 0);
    s.snowy[h] = s.kind[h] === K_SNOW || !!(h && s.snowy[h - 1] && w.hr[h][0] <= (w.F ? 34 : 1));
  }
  s.sky = s.kind[0]; s.light = wwLight(s.sky);
  if (s.best >= 0) { s.dog = wwX(s.best); if (s.dog > 100) s.side = -1; }
  return s;
}
function wwNext(s) {                              // one step of 40 ms
  const go = (p) => { s.phase = p; s.j = 0; };
  s.n++; s.age += 0.04; s.j++;
  if (s.phase === 'enter') { s.x += WW_STEP * 1.5; if (s.x >= 11) { s.x = 11; go('start'); } }
  else if (s.phase === 'start') { if (s.j >= 17) go('walk'); }
  else if (s.phase === 'walk') {
    s.h = Math.min(12, s.h + WW_STEP * 12 / 106); s.x = wwX(s.h);
    if (s.best >= 0 && !s.met && s.h >= Math.min(12, s.best + 0.1)) { s.met = true; go('play'); }
    else if (s.i < 13 && s.h >= s.i - 0.5) {
      if (s.kind[s.i] !== s.sky) { s.sky = s.kind[s.i]; s.age = 0; }
      s.from = s.to; s.to = wwDress(s.w, s.i++, s.from);
      s.off = s.to.some((v, k) => v < s.from[k]); s.on = s.to.some((v, k) => v > s.from[k]);
      if (s.off || s.on) { s.len = Math.max(6, tr(s.pace * (s.off && s.on ? 25 : 18.75))); go('change'); }
    } else if (s.h >= 12) go('end');
  } else if (s.phase === 'change') {
    const q = s.j / s.len;                        // first off, then on
    WC.forEach((_, k) => {
      const a = s.from[k], b = s.to[k];
      if (b < a) s.val[k] = a + (b - a) * wwSmooth((q - 0.12) / (s.on ? 0.4 : 0.75));
      if (b > a) s.val[k] = a + (b - a) * wwSmooth((q - (s.off ? 0.5 : 0.15)) / (s.off ? 0.42 : 0.65));
    });
    if (s.j >= s.len) { s.val = s.to.slice(); go('walk'); }
  } else if (s.phase === 'play') { if (s.j >= 47) go('walk'); }
  else if (s.phase === 'end') { if (s.j >= 35) go('leave'); }
  else if (s.phase === 'leave') { s.x += WW_STEP * 1.5; if (s.x >= 146) go('done'); }
  if (s.best >= 0) {                              // the dog follows
    s.lead = (Math.abs(s.dog - s.x) < 21.5 || s.lead) && s.h <= s.best + 0.45 && s.phase !== 'leave' && s.phase !== 'done';
    const to = s.lead ? wwClamp(s.x + 21 * s.side, 9, 118) : wwX(s.best), nx = s.dog + wwClamp(to - s.dog, -2.4, 2.4);
    s.trot = Math.abs(nx - s.dog) > 0.05;
    s.face = s.lead ? s.side : nx < s.dog - 0.05 || (!s.trot && s.x < nx) ? -1 : 1;
    s.dog = nx;
  }
  s.light += (wwLight(s.sky) - s.light) * 0.12;
}
function wwMs(it, w) {                            // whole walks, at least the item's seconds (kept until the forecast changes)
  const key = JSON.stringify([w.hr.slice(0, 13), w.F, !!it.dog, it.secs]);
  if (it.wwKey !== key) {
    const s = wwStart(w, it.dog); let n = 0;
    while (s.phase !== 'done' && n < 2000) { wwNext(s); n++; }
    it.wwKey = key; it.wwLen = Math.ceil((it.secs || 10) * 1000 / (n * 40)) * n * 40; it.ww = null;
  }
  return it.wwLen;
}
// ---------- Drawing ----------
const wwImg = new ImageData(W, H), wwBuf = wwImg.data, wwTopRow = new Uint8Array(W), wwCan = document.createElement('canvas');
wwCan.width = W; wwCan.height = H;
let wwPass = 0, wwSunPix = null;
const wwPx = (x, y, c, a = 1) => {
  if (x < 0 || x >= W || y < 0 || y >= H) return;
  const o = (y * W + x) * 4;
  for (let j = 0; j < 3; j++) { const v = c >> (16 - 8 * j) & 255; wwBuf[o + j] = a === 1 ? v : tr(wwBuf[o + j] * (1 - a) + v * a); }
};
const wwDot = (x, y, c) => { if (y >= WW_TOP && y < WW_FLOOR) wwPx(x, y, c); };
function wwPut(x, y, c, buddy, light) {           // pass 0: a black edge around everything, pass 1: the colors
  if (x < 0 || x >= W || y < WW_TOP || y >= WW_FLOOR) return;
  if (wwPass) { wwPx(x, y, mixC(0, c, light)); return; }
  for (let j = -1; j <= 1; j++) for (let i = -1; i <= 1; i++) wwDot(x + i, y + j, 0);
  if (buddy && y < wwTopRow[x]) wwTopRow[x] = y;
}
const wwArt = {};                                 // unpacked pieces: { w, h, ax, ay, c: a color or -1 per LED }
function wwPieceArt(id) {
  return wwArt[id] ??= (([w, h, ax, ay, b]) => ({ w, h, ax, ay, c: [...atob(b)].map(ch => { const k = ch.charCodeAt(0); return k ? parseInt(BUDW.pal.substr(k * 6 - 6, 6), 16) : -1; }) }))(BUDW.spr[id]);
}
function wwPiece(s, id, x, y, cols = 99) {
  const a = wwPieceArt(id);
  for (let r = 0; r < a.h; r++) for (let c = 0; c < a.w && c < cols; c++) { const v = a.c[r * a.w + c]; if (v >= 0) wwPut(x - a.ax + c, y - a.ay + r, v, true, s.light); }
}
function wwToss(s, id, on, x, y) {                // on its way: over the shoulder and down behind the buddy
  if (on < 0.03) return;
  const q = 1 - on;
  wwPiece(s, id, x - wwRound(24 * q), y + wwRound(18 * q * q - 11 * Math.sin(Math.PI * Math.min(1, q * 1.15))));
}
function wwBuddyDraw(s, x, y) {
  const v = s.val, k = s.sky & 15, walk = ['enter', 'walk', 'leave'].includes(s.phase), cold = v[C_SCARF] > 0.5, hot = v[C_BAND] > 0.5;
  const step = walk ? tr((s.x + 16) / 4) & 1 : 0;
  for (let f = 0; f < 2; f++) for (let i = 0; i < 4; i++) {
    const fx = walk ? (f ? (step ? 13 : 10) : (step ? 3 : 6)) : (f ? 12 : 4), up = walk && (f === 0) === (step === 1);
    for (let r = 0; r < (up ? 2 : 3); r++) wwPut(x + fx + i, y + 18 + r, r === (up ? 1 : 2) ? 0xBE5A00 : 0xFF9614, true, s.light);
  }
  if (walk && tr((s.x + 16) / 2) & 1) y--;
  const P = (id, dy = 0, cols) => wwPiece(s, id, x, y + dy, cols);
  P('BODY'); P(cold && k !== K_SNOW ? 'CHEEKS_COLD' : hot ? 'CHEEKS_HOT' : 'CHEEKS');
  let eyes = walk ? 'EYES_RIGHT' : 'EYES', mouth = 'SMILE';
  if (s.phase === 'change') {
    const q = s.j / s.len;
    eyes = q < 0.3 ? 'EYES_UP' : q > 0.85 ? 'EYES_HAPPY' : 'EYES'; mouth = q < 0.55 ? 'OH' : q > 0.85 ? 'GRIN' : 'SMILE';
  } else if ((s.phase === 'play' && s.j > 6) || (s.phase === 'end' && s.j > 7) || s.phase === 'leave') { eyes = 'EYES_HAPPY'; mouth = 'GRIN'; }
  else if (k === K_STORM && s.n % 33 < 9) { eyes = 'EYES_SHUT'; mouth = 'WAVY'; }
  else {
    if (s.n % 70 < 4) eyes = 'EYES_BLINK';
    mouth = hot ? 'PANT' : cold && k !== K_SNOW ? (s.n % 50 < 25 ? 'WAVY' : 'SMILE') : s.sky === K_SUN || k === K_SNOW ? 'GRIN' : 'SMILE';
  }
  if (v[C_SHADES] < 1.7 || eyes === 'EYES_BLINK') P(eyes);
  P(mouth);
  if (v[C_SCARF] > 0.05) { P('SCARF', 0, wwRound(v[C_SCARF] * 20)); P(walk && tr(s.n / 5) & 1 ? 'TAIL_UP' : 'TAIL'); }
  wwToss(s, 'BAND', v[C_BAND], x, y); wwToss(s, 'MUFFS', v[C_MUFFS], x, y); wwToss(s, 'HAT', v[C_HAT], x, y);
  const g = v[C_SHADES], glass = g === 2 && s.n % 60 >= 20 && s.n % 60 < 27 ? 'SHADES_GLINT' : 'SHADES';
  if (g >= 1) P(glass, -wwRound(4 * (2 - g))); else wwToss(s, glass, g, x, y - 4);
  const u = v[C_UMB];
  if (u > 0.12) P(u < 0.4 ? 'UMB_SHUT' : u < 0.8 ? 'UMB_HALF' : 'UMB');
}
const WW_DOG = '...........aaaa...a.........aaaaaa..a........ddaaaaa..aa.......ddakaaaa.aa.......ddaaaaakk.aa......ddaaaawww..aaaaaaaadrrrww....aaaaaaaaaawww.....aaaaaaaaaawww.....baaaaaaaaaww....';
const WW_LEGS = ['..aab.....aab.......aab.....aab.......www.....www.....', '..aa.bb...aa.bb......aa.bb...aabb......ww..ww...wwww..', '..bbaa....bbaa......bb.aa..bb..aa....ww...ww.ww...ww..'];
const WW_TAIL = '...a..aa..a..aa..aa.', WW_DOGC = { a: 0xF0A55A, d: 0x964B19, w: 0xFFF2DC, r: 0xFF2D2D, b: 0xB97337, k: 0 };
function wwDogDraw(s, hop) {
  const gx = wwRound(s.dog), k = s.trot || (s.lead && s.phase === 'walk') ? 1 + tr(s.n / 4) % 2 : 0, wag = (s.lead || s.n % 50 < 22) && tr(s.n / 3) & 1;
  for (let r = 0; r < 13; r++) for (let c = 0; c < 18; c++) {
    const ch = wag && c < 4 && r >= 1 && r <= 5 ? WW_TAIL[(r - 1) * 4 + c] : r < 10 ? WW_DOG[r * 18 + c] : WW_LEGS[k][(r - 10) * 18 + c];
    if (ch !== '.') wwPut(gx + (c - 9) * s.face, WW_FLOOR - 13 + r - hop, WW_DOGC[ch], false, 1);
  }
  if (wwPass && s.lead && Math.abs(s.dog - s.x - 21 * s.side) < 3) for (let d = 11; d <= 22; d++) { const u = (d - 11) / 11; wwDot(wwRound(s.x) + d * s.side, WW_FLOOR - 11 + wwRound(4 * u - 4 * u * (1 - u)), 0xC83C3C); }
}
function wwLabel(s) {                             // the best hour's time over the dog
  const t = wgHour(s.w, s.best), tw = [...t].reduce((n, ch) => n + wgChar(ch), 0) - 1, cx = wwClamp(wwRound(s.dog), tr(tw / 2), W - 1 - tr(tw / 2));
  if (!wwPass) { for (let y = 31; y < 40; y++) for (let x = cx - tr(tw / 2) - 1; x <= cx + tr(tw / 2) + 1; x++) wwDot(x, y, 0); return; }
  let x = cx - tr(tw / 2);
  for (const ch of t) {
    const k = WG_CHARS.indexOf(ch), col = [0, 1, 2, 3, 4].map(i => parseInt(WG_BITS.substr((k * 5 + i) * 2, 2), 16)), a = Math.max(0, col.findIndex(b => b)), n = wgChar(ch) - 1;
    for (let i = 0; i < n; i++) for (let y = 0; y < 8; y++) if (col[a + i] >> y & 1) wwPx(x + i, 32 + y, 0xFFE15A);
    x += n + 1;
  }
}
// ---------- Sky, bars and weather ----------
const WW_SHAPE = [[35, 14, 4, [[12, 6.5, 6.5], [22, 8, 5.5], [28, 10, 3.5]]], [28, 12, 3.5, [[8, 7.5, 4], [16, 5.5, 5.5], [22.5, 8, 3.2]]], [22, 11, 3.5, [[8.5, 5.5, 5.5], [15, 7, 3.6]]], [17, 9, 3, [[7, 4.5, 4.5], [12, 5.6, 3]]]];
const WW_TONE = [[0x7884AA, 0xFFFFFF], [0x7884AA, 0xFFFFFF], [0x5F6A8C, 0xF5F7FF], [0x505A6E, 0xBEC6D2], [0x3C465F, 0xAAB4CD], [0x6E7DAA, 0xF0F5FF], [0x232841, 0x7D82A0]];
const wwShade = WW_SHAPE.map(([w, h, r, puffs]) => Array.from({ length: w * h }, (_, i) => {   // how bright each LED of a cloud is, -1 = none
  const X = i % w + 0.5, Y = tr(i / w) + 0.5, ax = X - wwClamp(X, r, w - r), ay = Y - (h - r), z = r * r - ax * ax - ay * ay;
  let best = -1, nx = 0, ny = 0;
  if (z > 0) { best = Math.sqrt(z); nx = ax / r; ny = ay / r; }
  for (const [px, py, pr] of puffs) { const q = pr * pr - (X - px) ** 2 - (Y - py) ** 2; if (q > 0 && Math.sqrt(q) > best) { best = Math.sqrt(q); nx = (X - px) / pr; ny = (Y - py) / pr; } }
  return best < 0 ? -1 : wwClamp(0.55 - 0.3 * nx - 0.5 * ny - 0.35 * (Y / h - 0.4));
}));
const wwTone = Array.from({ length: W }, () => [[0, 0, 0], [0, 0, 0]]), wwFade = new Float32Array(W);
function wwCloud(id, x0, y0, dim) {
  const [w, h] = WW_SHAPE[id], sh = wwShade[id];
  for (let x = Math.max(0, -x0); x < w && x0 + x < W; x++) {
    const f = wwFade[x0 + x] * dim, [lo, hi] = wwTone[x0 + x];
    if (f > 0.05) for (let y = 0; y < h; y++) {
      const v = sh[y * w + x], o = ((y0 + y) * W + x0 + x) * 4;
      if (v >= 0) for (let j = 0; j < 3; j++) wwBuf[o + j] = tr((lo[j] + (hi[j] - lo[j]) * v) * f);
    }
  }
}
function wwDisc(cx, cy, sun) {
  for (let y = -5; y <= 5; y++) for (let x = -5; x <= 5; x++) if (x * x + y * y <= 29) {
    const spot = !sun && ((x + 2) ** 2 + (y - 2) ** 2 < 3 || (x - 2) ** 2 + (y + 1) ** 2 < 2 || (x === -1 && y === -3)), v = wwClamp(0.6 - 0.09 * (x + y));
    wwDot(cx + x, cy + y, sun ? mixC(0xFF9B0F, 0xFFF08C, v) : mixC(0x96875F, 0xFFF8DC, spot ? v * 0.45 : v));
  }
}
function wwSun(cx) {                              // the clear hour's sun: the small weather icon
  const r = WXI.spr['MINI' + MINI_IX.sun]; if (!r || !WXI.img.complete) return;
  if (!wwSunPix) { const c = document.createElement('canvas'); c.width = r[2]; c.height = r[3]; const g = c.getContext('2d'); g.drawImage(WXI.img, r[0], r[1], r[2], r[3], 0, 0, r[2], r[3]); wwSunPix = g.getImageData(0, 0, r[2], r[3]).data; }
  for (let i = 0; i < r[2] * r[3]; i++) { const o = i * 4, a = wwSunPix[o + 3] / 255; if (a) wwPx(cx + r[4] + i % r[2], 22 + r[5] + tr(i / r[2]), wwSunPix[o] << 16 | wwSunPix[o + 1] << 8 | wwSunPix[o + 2], a); }
}
const wwFlash = (s) => s.n % 37 < 3 || (s.n % 37 > 5 && s.n % 37 < 8);
function wwSky(s) {
  const hour = [], t = s.n * 0.04, lit = wwFlash(s);
  for (let h = 0; h < 13; h++) for (let x = wwEdge(h); x < wwEdge(h + 1); x++) hour[x] = h;
  for (let x = 0; x < W; x++) {
    const c = [[0, 0, 0], [0, 0, 0]]; let n = 0;
    for (let i = Math.max(0, x - 5); i <= Math.min(W - 1, x + 5); i++) {
      const k = s.kind[hour[i]] & 15, b = s.w.hr[hour[i]][3] ? 1 : 0.72;
      if (!wwBank(k) && wwBank(s.kind[hour[x]])) continue;
      WW_TONE[k === K_STORM && lit ? K_SNOW : k].forEach((v, q) => { for (let j = 0; j < 3; j++) c[q][j] += (v >> (16 - 8 * j) & 255) * b; });
      n++;
    }
    wwTone[x] = c.map(q => q.map(v => tr(v / n)));
  }
  for (let pass = 0; pass < 2; pass++) for (let h = 0; h < 13;) {
    const k = s.kind[h], bank = wwBank(k), from = h; let e = h + 1;
    while (e < 13 && (bank ? wwBank(s.kind[e]) : s.kind[e] === k)) e++;
    const a = wwEdge(h), b = wwEdge(e), mid = tr((a + b) / 2);
    h = e;
    if (bank !== !pass) continue;
    if (k >= WW_NIGHT) for (let i = 0; i < 18; i++) { const x = 3 + i * 7 + (i * 5) % 5, v = 70 + tr(sin8(s.n * 3 + i * 51) * 7 / 10); if (x >= a && x < b) wwDot(x, 13 + (i * 7) % 24, v << 16 | v << 8 | v); }
    wwFade.fill(1);
    if (bank && b - a < 26) wwCloud(b - a > 14 ? 2 : 3, wwClamp(mid - (b - a > 14 ? 11 : 8) + wwRound(1.5 * Math.sin(t * 0.6 + a)), 0, W - 22), 15, 1);
    else if (bank) {
      for (let x = 0; x < W; x++) wwFade[x] = wwClamp(Math.min(a ? (x - a + 3) / 6 : 1, b < W ? (b + 2 - x) / 6 : 1));
      const layer = (L, len, speed, dim) => {
        const off = tr(t * speed) % len;
        for (const [id, at, y] of L) for (let x = (at + off) % len - len; x < W; x += len) if (x + 35 > a && x < b) wwCloud(id, x, y, dim);
      };
      layer([[1, 14, 12], [3, 53, 13], [0, 80, 12], [2, 126, 13]], 156, 1.2, 0.42);
      layer([[0, 0, 14], [3, 42, 18], [2, 66, 14], [1, 94, 16], [3, 129, 13]], 152, 2.6, 1);
    } else if ((k & 15) === K_SUN) {
      const cx = wwClamp(wwRound(s.x), Math.min(mid, a + 8), Math.max(mid, b - 9));
      if (k === K_SUN) wwSun(cx); else wwDisc(cx, 20, false);
    } else {
      const n = Math.max(1, tr((b - a + 8) / 27)), moon = s.kind[from - 1] === K_SUN + WW_NIGHT || s.kind[e] === K_SUN + WW_NIGHT;
      for (let i = 0; i < n; i++) {
        const c = a + tr((b - a) * (2 * i + 1) / (2 * n)), id = n === 1 || i % 2 ? 3 : 2;
        if (k === K_PARTLY || !moon) wwDisc(c - 4, 18 + i % 2, k === K_PARTLY);
        wwCloud(id, c - (id === 2 ? 8 : 5) + wwRound(1.6 * Math.sin(t * 0.7 + i * 2.1 + a)), id === 2 ? 17 : 18 + i % 2, 1);
      }
    }
  }
}
const wwPop = (s, h) => tr(s.w.hr[h][2] || 0), wwBar = (s, h) => wwRound(wwPop(s, h) * 0.13), wwBarTop = (s, h) => WW_FLOOR - 1 - wwBar(s, h) - (s.snowy[h] ? 1 : 0);
function wwBars(s) {
  for (let h = 0; h < 13; h++) for (let x = Math.max(4, wwEdge(h)); x < Math.min(124, wwEdge(h + 1) - 1); x++) {
    const b = wwBar(s, h), c = parseInt((b ? wgRain(wwPop(s, h)) : WG_BASE).slice(1), 16);
    for (let y = WW_FLOOR - 1 - b; y < WW_FLOOR; y++) wwPx(x, y, c);
    if (s.snowy[h]) { wwPx(x, WW_FLOOR - 1 - b, 0xFFFFFF); wwPx(x, WW_FLOOR - 2 - b, x % 5 < 3 ? 0xE6F0FF : 0x8296BE); }
  }
}
function wwWeather(s) {                           // what falls: onto the bars, and on the buddy where it stands
  const t = s.n * 0.04;
  for (let h = 0; h < 13; h++) {
    const k = s.kind[h], a = wwEdge(h), b = wwEdge(h + 1);
    for (let x = a; x < b; x++) {
      const top = Math.min(wwTopRow[x], wwBarTop(s, h)), seed = (x * x * 7 + x * 31 + 5) % 23;
      if ((k === K_RAIN && x % 3 === 1) || (k === K_STORM && x % 2)) for (let i = 0; i < 3; i++) {
        const y = 27 + tr((t * (26 + seed % 9) + seed * 3.7 + i * 9.3) % 28);
        if (y < top) { wwDot(x, y, 0x82C8FF); if (y > 27) wwDot(x, y - 1, 0x2A64D2); } else if (y - top < 2) { wwDot(x - 1, top - 1, 0xA0D2FF); wwDot(x + 1, top - 1, 0xA0D2FF); }
      }
      if (k === K_SNOW && x % 3 === 1) {
        const y = 27 + tr((t * (5 + seed % 4) + seed * 2.9) % 26), X = x + (tr(t * 1.4 + seed) & 1), y2 = 27 + (y - 14) % 26;
        if (y < top) wwDot(X, y, 0xFFFFFF);
        if (y2 < top) wwDot(X, y2, 0xB4C8F0);
      }
    }
    if (k === K_FOG) for (let i = 0; i < 6; i++) for (let x = a; x < b; x++) if ((x + tr(4 * Math.sin(t * 0.7 + i * 1.7)) + i * 9 + 64) % 19 < 14) wwPx(x, 28 + i * 4, 0x8C96A8, 0.45);
    if (k === K_STORM && wwFlash(s) && s.kind[h - 1] !== K_STORM) {
      let e = h; while (e < 12 && s.kind[e + 1] === K_STORM) e++;
      const x = a + 4 + (tr(s.n / 37) * 13) % Math.max(1, wwEdge(e + 1) - a - 4);
      [0, 0, -1, -1, -2, -2, -3, -1, 0, 0, -1, -1, -2, -2, -3, -3, -4, -4].forEach((dx, i) => { for (let d = 0; d < 2; d++) if (26 + i < Math.min(wwBarTop(s, h), wwTopRow[wwClamp(x + dx + d, 0, W - 1)])) wwDot(x + dx + d, 26 + i, d ? 0xFFC828 : 0xFFF7AA); });
    }
  }
}
function wwScene(s) {
  const bx = wwRound(s.x), k = s.sky, light = s.light, t = s.n * 0.04;
  const hop = (shift) => s.phase === 'play' && s.j > 6 && s.j < 40 ? wwRound(2 * Math.abs(Math.sin(Math.PI * s.j * 0.1 + shift))) : 0;
  const x = bx - 10, y = WW_FLOOR - 21 - hop(0) - (k === K_STORM && s.n % 37 < 6 && s.phase !== 'change' ? 1 : 0);
  if (k === K_STORM && wwFlash(s)) s.light = 1;
  wwTopRow.fill(99);
  if (s.best >= 0) for (wwPass = 0; wwPass < 2; wwPass++) { wwLabel(s); wwDogDraw(s, hop(1.2)); }
  for (wwPass = 0; wwPass < 2; wwPass++) wwBuddyDraw(s, x, y);
  s.light = light;
  if (k === K_SNOW && s.val[C_HAT] > 0.9) {       // snow piles up on the hat
    const deep = s.age < 1.6 ? 0 : s.age < 3 ? 1 : 2;
    for (let i = 0; i < deep; i++) for (let X = bx - 8 + i * 2; X <= bx + 7 - i * 2; X++) if (X >= 0 && X < W && wwTopRow[X] < 99) wwDot(X, wwTopRow[X] - 1 - i, 0xFFFFFF);
  }
  if (s.phase === 'change') {
    if (s.from[C_HAT] && !s.to[C_HAT] && s.age < 0.7) for (let i = 0; i < 8; i++) { const an = Math.PI + i * Math.PI / 7, r = 9 + s.age * 20; wwDot(bx + wwRound(r * Math.cos(an)), y + 2 + wwRound(r * Math.sin(an) + s.age * s.age * 24), 0xFFFFFF); }
    return;
  }
  if (s.val[C_SCARF] > 0.9 && k !== K_SNOW) {     // breath in the cold
    const q = t * 0.8 % 1, X = bx + 11 + tr(6 * q), Y = WW_FLOOR - 9 - tr(4 * q);
    if (q < 0.6) { wwDot(X, Y, 0xD2E6FF); wwDot(X + 1, Y, 0x8296BE); wwDot(X, Y - 1, 0x8296BE); }
  }
  if (s.val[C_BAND] > 0.9) { const q = t * 0.9 % 1, Y = WW_FLOOR - 16 + tr(11 * q * q); wwDot(bx - 12, Y, 0x3C96FF); wwDot(bx - 12, Y - 1, 0x8CD2FF); }   // sweat
}
function drawHoursWalk(it, w, ms) {
  wwMs(it, w);                                    // (a new forecast or setting starts over)
  const k = tr(ms / 40);
  if (!it.ww || k < it.wwDone) { it.ww = wwStart(w, it.dog); it.wwDone = 0; }
  for (; it.wwDone < k; it.wwDone++) { wwNext(it.ww); if (it.ww.phase === 'done') it.ww = wwStart(w, it.dog); }
  const s = it.ww;
  for (let i = 0; i < wwBuf.length; i += 4) { wwBuf[i] = wwBuf[i + 1] = wwBuf[i + 2] = 0; wwBuf[i + 3] = 255; }
  wwSky(s); wwBars(s); wwScene(s); wwWeather(s);
  wwCan.getContext('2d').putImageData(wwImg, 0, 0); tctx.drawImage(wwCan, 0, 0);
  for (let i = 0; i < 5; i++) {
    const t = w.hr[i * 3][0];
    wgBig(t, wgX(i), tempColor(t, w.F));
    wgSmall(wgHour(w, i * 3), wgX(i), 56, WG_LABEL);
  }
}
