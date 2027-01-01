// Effects as whole scenes: the preview of the card's xscenes.ino, step for step (change both together; see the notes
// there). Only for an effect on its own; behind words the old ones of 2-effects.js stay. Only in the website copy of the app.
const SC_VISITS = ['fish', 'snow', 'confetti', 'stars', 'rain', 'balloons'];   // the buddy comes by in these
let scAlone = false;                              // nobody visits the scene being drawn
const scOn = () => !!card.scenes || card.fw === '?';   // the card's software has them, on the panel it drives
const SC_PARTY = PARTY.map(c => c[0] << 16 | c[1] << 8 | c[2]);
const scPx = (x, y, c) => { x = tr(x); y = tr(y); if (x < 0 || y < 0 || x >= W || y >= H) return; const o = (y * W + x) * 4; wwBuf[o] = c >> 16; wwBuf[o + 1] = c >> 8 & 255; wwBuf[o + 2] = c & 255; };
const scAt = (x, y) => { const o = (y * W + x) * 4; return wwBuf[o] << 16 | wwBuf[o + 1] << 8 | wwBuf[o + 2]; };
const scHash = (i, k) => skHash(i, k, 77) / 255, scWave = (a) => sin8(tr(a * 40.743665)) / 127.5 - 1, scFract = (v) => v - Math.floor(v), scMod = (a, b) => a % b;
const scRamp = (c, n, v) => { v = wwClamp(v) * (n - 1); const i = Math.min(tr(v), n - 2); return mixC(c[i], c[i + 1], v - i); };
function scBlend(a, b, f) {                       // a toward b, f 0..256
  const k = (s) => { const u = a >> s & 255; return (u + (((b >> s & 255) - u) * f >> 8)) << s; };
  return k(16) | k(8) | k(0);
}
const scPal = (c, n, out) => { for (let i = 0; i < 64; i++) out[i] = scRamp(c, n, i / 63); }, sc64 = (v) => v <= 0 ? 0 : v >= 1 ? 63 : tr(v * 63 + 0.5);
const scMix = (x, y, c, a) => { x = tr(x); y = tr(y); if (x >= 0 && y >= 0 && x < W && y < H) scPx(x, y, scBlend(scAt(x, y), c, a <= 0 ? 0 : a >= 1 ? 256 : tr(a * 256))); };
const scSky = (c, n, y0, y1) => { for (let y = y0; y < y1; y++) { const k = scRamp(c, n, (y - y0) / (y1 - y0 - 1)); for (let x = 0; x < W; x++) scPx(x, y, k); } };
function scBall(cx, cy, rx, ry, tone, n, shine) {  // a round thing with the light from the top left
  for (let y = Math.max(0, Math.floor(cy - ry)); y <= cy + ry && y < H; y++) for (let x = Math.max(0, Math.floor(cx - rx)); x <= cx + rx && x < W; x++) {
    const u = (x + 0.5 - cx) / rx, v = (y + 0.5 - cy) / ry, d = u * u + v * v; if (d > 1) continue;
    const l = -0.45 * u - 0.6 * v + 0.66 * Math.sqrt(1 - d); let c = scRamp(tone, n, 0.12 + 0.9 * l);
    if (shine > 0 && Math.hypot(u + 0.42, v + 0.48) < shine) c = mixC(c, 0xFFFFFF, 0.85);
    scPx(x, y, c);
  }
}
const scTones = (c, t) => { t[0] = mixC(0, c, 0.28); t[1] = mixC(0, c, 0.62); t[2] = c; t[3] = mixC(c, 0xFFFFFF, 0.4); };
function scBuddy(x, y, f, on, eyes, mouth, walk = false, air = false) {
  if (!scAlone) hlBuddy({ n: f }, { day: true, on, outfit: -1 }, x, y, f % 80 < 4 ? 'EYES_BLINK' : eyes, mouth, walk, air);
}

// ---- Fish: a reef with sunlight falling through the water ----
function scFish(cx, cy, len, dir, k, t, deep) {
  const hgt = len * (k.kind === 1 ? 0.2 : k.kind === 2 ? 0.4 : 0.28);
  const tone = []; scTones(k.a, tone); const band = []; scTones(k.b, band);
  const sea = 0x0A3C78;
  for (let X = tr(cx - len * 0.62) - 1; X <= cx + len * 0.6; X++) {
    if (X < 0 || X >= W) continue;
    const u = (X + 0.5 - cx) * dir / (len * 0.5);              // -1 the tail's end .. 1 its nose
    const bend = scWave(t * 7 - u * 2.6) * len * 0.045 * (0.9 - u);   // it swims with its tail
    const b = (u + 0.42) / 1.42;                                // 0 where the tail begins
    const h = b >= 0 && u <= 1 ? hgt * Math.pow(Math.max(0, Math.sin(Math.PI * Math.pow(b, 0.72))), 0.62) : -1;
    const tl = u < -0.36 && u > -1.02 ? hgt * (0.14 + (-0.36 - u) * 1.05) : -1;   // the tail fin
    const fin = u > -0.3 && u < 0.42 ? h + hgt * (k.kind === 2 ? 0.6 : 0.42) * (0.42 - u) / 0.72 * (0.9 + 0.1 * scWave(t * 9 + u * 9)) : -1;
    for (let Y = tr(cy - hgt * 1.9) - 1; Y <= cy + hgt * 1.7 + 1; Y++) {
      if (Y < 0 || Y >= H) continue;
      const v = Y + 0.5 - cy - bend, av = Math.abs(v); let c;
      if (av <= h) {
        const s = v / h, z = Math.sqrt(Math.max(0, 1 - s * s)), l = 0.42 - 0.5 * s + 0.35 * z * (u > 0 ? 1 : 0.8);
        const stripe = k.kind === 0 ? Math.abs(u - 0.38 + 0.1 * z) < 0.1 || Math.abs(u + 0.08 + 0.08 * z) < 0.1 : k.kind === 1 ? Math.abs(s + 0.1) < 0.28 : Math.abs(u - 0.5) < 0.09 || Math.abs(u - 0.05) < 0.12;
        c = scRamp(stripe ? band : tone, 4, l);
        if (Math.abs(s + 0.55) < 0.16 && u > -0.1 && u < 0.45) c = mixC(c, 0xFFFFFF, 0.45);
      } else if (tl > 0 && av <= tl) { if (u < -0.86 && av < tl * 0.35) continue; c = mixC(k.kind === 1 ? k.b : k.a, 0, 0.12 + ((tr(v * 2) & 1) ? 0.3 : 0)); }
      else if (fin > 0 && av <= fin) c = mixC(k.kind === 0 ? k.a : k.b, 0, 0.35);
      else continue;
      scPx(X, Y, mixC(c, sea, deep));
    }
  }
  const ex = Math.floor(cx + dir * len * 0.33), ey = Math.floor(cy - hgt * 0.2 + scWave(t * 7 - 1.7) * len * 0.01);
  if (len > 13) { for (let a = 0; a < 2; a++) for (let b = 0; b < 2; b++) scPx(ex + a, ey + b, mixC(0xFFFFFF, sea, deep)); scPx(ex + (dir > 0), ey + 1, 0x05050F); scPx(ex + (dir > 0), ey, 0x05050F); }
  else scPx(ex, ey, 0x05050F);
}
function scSea(f) {
  const t = f * 0.03;
  const WATER = [0x1E96C8, 0x0F64AA, 0x083C82, 0x05235A, 0x04163C];
  const ray = new Uint8Array(W + H);                              // sunbeams: they lean, and wander
  for (let i = 0; i < W + H; i++) ray[i] = 255 * Math.pow(skNoise(i * 0.085 + t * 0.10, t * 0.35, 3) * 0.6 + skNoise(i * 0.22 - t * 0.22, t * 0.5, 8) * 0.4, 2.4);
  for (let y = 0; y < H; y++) {
    const c = scRamp(WATER, 5, y / 60); const k = tr(386 * Math.max(0, 58 - y) / 58);
    for (let x = 0; x < W; x++) scPx(x, y, scBlend(c, 0x8CF0F0, Math.min(256, ray[x + tr(y / 2)] * k >> 8)));
  }
  for (let x = 0; x < W; x++) {                    // the surface, seen from below
    const s = 1.4 + 1.3 * scWave(x * 0.21 + t * 1.7) * scWave(x * 0.09 - t * 1.1);
    for (let y = 0; y < s; y++) scPx(x, y, y + 1 > s ? 0x8CE6F0 : 0xD2FFFF);
  }
  for (let i = 0; i < 9; i++) {                    // a school of small ones far away
    const q = scMod(t * 5 + 300, 230) - 40; const x = tr(q - i % 3 * 7 - tr(i / 3) * 4), y = 15 + tr(i / 3) * 5 + i % 3 * 2 + wwRound(1.5 * scWave(t * 1.4 + i));
    for (let k = 0; k < 5; k++) scPx(x - k, y, k > 3 ? 0x2878AA : 0x50A5CD); scPx(x - 1, y + 1, 0x2878AA); scPx(x - 2, y + 1, 0x2878AA); scPx(x - 5, y - 1, 0x2878AA); scPx(x - 5, y + 1, 0x2878AA);
  }
  const KIND = [{ a: 0xFF7814, b: 0xFFFFFF, kind: 0 }, { a: 0x2878FF, b: 0xFFDC1E, kind: 1 }, { a: 0xFFD21E, b: 0x283CB4, kind: 2 }, { a: 0xF03C96, b: 0xFFC8DC, kind: 0 }, { a: 0x3CDC96, b: 0xF0FF82, kind: 1 }];
  const swim = (i, len, y, speed, deep) => {
    const road = W + len * 2 + 24, go = t * speed + scHash(i, 1) * road; const lap = tr(go / road), dir = (i + lap) & 1 ? 1 : -1;
    const x = go - lap * road - len;
    scFish(dir > 0 ? x : W - x, y + scHash(i, lap) * 8 + 2.5 * scWave(t * 0.7 + i * 2), len, dir, KIND[(i + lap) % 5], t * (0.7 + speed * 0.03) + i, deep);
  };
  swim(1, 13, 14, 7, 0.4); swim(4, 14, 34, 6, 0.35);
  // sand, with the light of the waves on it
  for (let x = 0; x < W; x++) {
    const g = 57.5 + 1.6 * scWave(x * 0.055 + 1) + 0.7 * scWave(x * 0.13);
    for (let y = tr(g); y < H; y++) {
      const w = scWave(x * 0.42 + y * 0.9 + t * 1.6) + scWave(x * 0.31 - y * 1.3 - t * 1.2), d = Math.max(0, (y - g) / 7);
      scPx(x, y, mixC(mixC(0xC8AA6E, 0x5F5A5F, d), 0xFFFFD2, w > 1.0 ? 0.55 : w > 0.5 ? 0.2 : 0));
    }
  }
  // seaweed: ribbons that sway in the swell
  const WEED = [[6, 26, 0], [11, 34, 1], [16, 20, 0], [91, 18, 1], [118, 30, 0], [123, 22, 1]];
  for (const w of WEED) for (let k = 0; k < w[1]; k++) {
    const u = k / w[1], x = w[0] + scWave(t * 1.1 - k * 0.16 + w[0]) * 5 * u * u + scWave(k * 0.55 + w[0]) * 1.1, half = 1.9 * (1 - u * u) + 0.5; const y = 60 - k;
    for (let X = wwRound(x - half); X <= wwRound(x + half) - 1; X++) { const s = (X - x) / half; scPx(X, y, w[2] ? mixC(s < 0 ? 0x5AD246 : 0x14783C, 0x0F5A50, 0.4 * (1 - u)) : mixC(s < 0 ? 0xDC4678 : 0x78195A, 0x5A145A, 0.4 * (1 - u))); }
  }
  // coral
  const CORAL = [[0x781432, 0xD23246, 0xFF7864, 0xFFC8AA], [0x5A2882, 0x8C46C8, 0xC882FF, 0xF0C8FF], [0x965000, 0xE68C14, 0xFFC83C, 0xFFF0A0]];
  const KNOB = [[32, 57, 5, 0], [38, 54, 5, 0], [44, 58, 4, 0], [35, 50, 3, 0], [101, 58, 4, 1], [106, 54, 5, 1], [112, 58, 4, 1], [108, 48, 3, 1], [74, 60, 3, 2], [79, 58, 4, 2], [84, 61, 3, 2]];
  for (const k of KNOB) scBall(k[0], k[1], k[2] + 0.4, k[2] + 0.4, CORAL[k[3]], 4, 0);
  swim(2, 22, 36, 9, 0);
  for (let i = 0; i < 14; i++) {                   // bubbles, strings of them from the bottom
    const q = scFract(t * (0.10 + 0.02 * (i % 3)) + i * 0.193); const x = (i % 2 ? 53 : 97) + wwRound(2.6 * scWave(q * 14 + i)), y = tr(58 - q * 58), r = 1 + (q > 0.35) + (i % 5 === 0);
    if (r === 1) { scPx(x, y, 0xBEF5FF); continue; }
    for (let Y = -r; Y <= r; Y++) for (let X = -r; X <= r; X++) { const d = X * X + Y * Y; if (d <= r * r + 1 && d > (r - 1) * (r - 1)) scPx(x + X, y + Y, X + Y < tr(-r / 2) ? 0xFFFFFF : 0x64C8E6); }
  }
  if (!scAlone) {                                  // the buddy goes by in its own bubble of air
    const q = scMod(t * 9 + 60, 330) - 40; const x = wwRound(q), y = 25 + wwRound(4 * scWave(t * 0.9));
    if (q < 160) {
      scBuddy(x - 10, y - 10, f, {}, tr(t / 2) & 1 ? 'EYES_RIGHT' : 'EYES', tr(t / 2) & 1 ? 'GRIN' : 'OH', false, true);
      for (let Y = -16; Y <= 16; Y++) for (let X = -16; X <= 16; X++) {
        const d = Math.sqrt(X * X + Y * Y) + 0.35 * scWave(Math.atan2(Y, X) * 3 + t * 4); if (d > 16 || d < 11.5) continue;
        const lit = X + Y < -15; scMix(x + X, y + Y, lit ? 0xFFFFFF : 0xA0F0FF, d > 15 ? (lit ? 1 : 0.75) : d > 13.2 && d < 14.6 && X < 0 && Y < 0 && Math.abs(X - Y) < 8 ? 0.8 : 0.1);
      }
    }
  }
  swim(0, 27, 30, 11, 0); swim(3, 20, 8, 13, 0);
}

// ---- Snow: a winter night, northern lights over the hills ----
function scFlake(x, y, big, c) {   // a crystal, not a blob
  const A = 'x.x.x.xxx.xx.xx.xxx.x.x.x', B = '...x....x.x.x...xxx..xxx.xxx..xxx...x.x.x....x...';
  const n = big ? 7 : 5; const a = big ? B : A;
  for (let i = 0; i < n * n; i++) if (a[i] === 'x') scPx(x + i % n - tr(n / 2), y + tr(i / n) - tr(n / 2), c);
}
function scPine(cx, foot, hgt, t) {   // a fir with snow on its boughs
  const half = hgt * 0.36; const tiers = hgt > 16 ? 4 : 3;
  for (let k = 0; k < hgt; k++) {
    const y = foot - hgt + k; const u = k / hgt, s = scFract(u * tiers), wide = half * (0.16 + 0.84 * u) * (0.55 + 0.45 * s) + 0.4, sway = scWave(t * 0.8 + cx) * (1 - u) * 0.7;
    for (let x = tr(Math.floor(cx + sway - wide)); x <= cx + sway + wide; x++) {
      const v = (x + 0.5 - cx - sway) / wide; if (Math.abs(v) > 1) continue;
      scPx(x, y, s < 0.36 - 0.25 * Math.abs(v) + (v < 0 ? 0.12 : 0) ? (v < 0.2 ? 0xF0F8FF : 0x96B4E6) : v < -0.2 ? 0x1E7850 : v < 0.45 ? 0x0F5041 : 0x0A2D37);
    }
  }
  for (let x = 0; x < 2; x++) for (let y = 0; y < 2; y++) scPx(tr(cx) - 1 + x, foot + y, 0x46281E);
}
function scSnow(f) {
  const t = f * 0.03;
  const NIGHT = [0x040820, 0x081440, 0x122864, 0x1E3C78], LIGHTS = [0x3CFFA0, 0x28E6B4, 0x3CA0DC, 0x8C46D2];
  scSky(NIGHT, 4, 0, 50);
  for (let i = 0; i < 26; i++) { const v = 70 + tr(sin8(f * 3 + i * 47) * 2 / 3); scPx(scHash(i, 2) * 127, scHash(i, 3) * 34, v << 16 | v << 8 | v); }
  const pal = []; scPal(LIGHTS, 4, pal);
  for (let x = 0; x < W; x++) for (let k = 0; k < 2; k++) {   // two curtains of light, each a fold that wanders
    const n = skNoise(x * 0.028 + t * 0.10 + k * 9, t * 0.12, k * 5), low = 16 + k * 9 + 20 * (n - 0.5) + 3 * scWave(x * 0.06 + t * 0.5 + k), ray = skNoise(x * 0.33 + k * 40 - t * 0.7, t * 0.6, 20), high = 12 + 16 * ray;
    const on = Math.min(1, 1.9 * skNoise(x * 0.022 - t * 0.13, 40 + k * 7, t * 0.1)) * (0.5 + 0.5 * ray) * (k ? 1 : 0.75);
    for (let y = Math.max(0, tr(low - high)); y < low + 2; y++) {
      const u = (low - y) / high; scMix(x, y, pal[sc64(u)], on * (u < 0 ? 0.5 : (1 - u) * (1 - u * 0.4)));
    }
  }
  const hill = (base, a, w, p, lit, dark) => {
    let was = 0; for (let x = 0; x < W; x++) {
      const y0 = base + a * scWave(x * w + p) + a * 0.35 * scWave(x * w * 2.3 + p * 2), slope = x ? y0 - was : 0; was = y0;
      for (let y = Math.max(0, Math.ceil(y0)); y < H; y++) { const d = y - y0; const c = scBlend(lit, dark, tr(256 * wwClamp(d / 13 + Math.max(0, slope * 1.6), 0, 1))); scPx(x, y, d < 6 ? scBlend(c, 0x3CC8A0, 31) : c); }
    }
  };
  hill(42, 3.5, 0.045, 1, 0x5078BE, 0x1E326E);
  const FAR = [[7, 9], [15, 11], [23, 8], [70, 9], [77, 11], [120, 10]];
  for (const p of FAR) scPine(p[0], 43 + wwRound(3.5 * scWave(p[0] * 0.045 + 1)), p[1], t);
  hill(51, 3, 0.036, tr(3.4), 0xAAC8F0, 0x325096);
  // a cabin with a fire inside
  for (let y = 0; y < 9; y++) for (let x = 0; x < 17; x++) scPx(93 + x, 45 + y, y % 3 === 2 ? 0x3C1E19 : x > 13 ? 0x5A2D1E : 0x874628);
  for (let y = 0; y < 8; y++) for (let x = -9 - y; x <= 9 + y; x++) if (y > 0 || Math.abs(x) < 8) scPx(101 + tr(x / 1 * 11 / 17), 38 + y, y < 5 ? (x < 6 ? 0xF0F8FF : 0xAAC3F0) : 0x7D96D2);
  const fire = 0.75 + 0.25 * skNoise(t * 5, 1, 1);
  for (let y = 0; y < 4; y++) for (let x = 0; x < 9; x++) if (x < 4 || x > 4) scPx(96 + x, 47 + y, mixC(0x501400, y === 0 ? 0xFFE678 : 0xFFAA28, fire));
  for (let y = 34; y < 39; y++) for (let x = 107; x < 110; x++) scPx(x, y, y === 34 ? 0xF0F8FF : 0x78503C);
  for (let i = 0; i < 6; i++) { const q = scFract(t * 0.16 + i / 6), r = 1 + q * 2.6, X = 108.5 + q * 11 + scWave(t + i * 2) * 1.5 * q, Y = 33 - q * 20; for (let b = -3; b <= 3; b++) for (let a = -3; a <= 3; a++) if (a * a + b * b < r * r) scMix(X + a, Y + b, a + b < 0 ? 0xE6F0FF : 0x96A5D2, 0.85 * (1 - q)); }
  for (let y = 54; y < 60; y++) for (let x = 92 - (y - 54); x < 108; x++) scMix(x, y, 0xFFB450, 0.35 * fire * (1 - (y - 54) / 6));   // the window's light on the snow
  const NEAR = [[12, 60, 26], [30, 57, 18], [122, 61, 24]];
  for (const p of NEAR) scPine(p[0], p[1], p[2], t);
  // the buddy on its sled, down the hill in front
  hill(60, 1.6, 0.05, 5, 0xF0F8FF, 0x6E91D7);
  const q = scMod(t * 24 + 60, 420) - 30;
  if (q < 160 && !scAlone) {
    const x = tr(q), y = 35 + wwRound(1.6 * scWave(q * 0.05 + 5)) - wwRound(3 * Math.max(0, Math.sin(q * 0.05)));
    wwWhole = true; wwLean = 0; for (wwPass = 0; wwPass < 2; wwPass++) wpArt({ light: 1 }, WP_SLED, 24, x - 1, y + 18); wwWhole = false;
    scBuddy(x, y, f, { hat: true, scarf: true }, 'EYES_HAPPY', 'GRIN', false, true);
    for (let i = 0; i < 12; i++) { const s = scFract(t * 2.2 + i * 0.31); scPx(x - 2 - s * 13, y + 22 - Math.sin(s * Math.PI) * (2 + i % 5), i & 1 ? 0xFFFFFF : 0xB4D2FF); }
  }
  for (let i = 0; i < 74; i++) {                   // near flakes are bigger and faster
    const k = i < 44 ? 0 : i < 66 ? 1 : 2; const sp = k === 2 ? 13 + 5 * scHash(i, 9) : k ? 9 : 5 + scHash(i, 9) * 2;
    const road = H + 14, go = t * sp + scHash(i, 4) * road; const lap = tr(go / road); const y = go - lap * road - 7, x = scHash(i, lap + 20) * (W + 8) - 4 + scWave(t * 0.9 + i) * (1 + k * 2);
    if (k === 2) scFlake(tr(Math.floor(x)), tr(Math.floor(y)), i & 1, 0xFFFFFF); else if (k) { scPx(x, y, 0xFFFFFF); scPx(x + 1, y, 0xD2E1FF); scPx(x, y + 1, 0xD2E1FF); scPx(x + 1, y + 1, 0x96AFE1); } else scMix(x, y, 0xDCE6FF, 0.75);
  }
}

// ---- Hearts: a big glossy heart that beats and turns, small ones around it ----
function scHeartF(x, y, z) { return x * x + 2.25 * z * z + y * y - 1 - y * Math.cbrt(x * x + 0.1125 * z * z); }   // below 0 = inside
function scHeart(cx, cy, R, turn, tone, n) {
  const ct = Math.cos(turn), st = Math.sin(turn), step = R > 12 ? 0.2 : 0.32;
  const pal = []; scPal(tone, n, pal);
  for (let Y = tr(Math.floor(cy - R * 1.28)); Y <= cy + R * 1.05; Y++) { let was = -9; for (let X = tr(Math.floor(cx - R * 1.18)); X <= cx + R * 1.18; X++) {
    if (X < 0 || X >= W || Y < 0 || Y >= H) continue;
    const u = (X + 0.5 - cx) / R, v = (cy - Y - 0.5) / R; if (v < -0.95) continue;
    const at = (a, b, z) => { return scHeartF(a * ct + z * st, b, z * ct - a * st); };
    let z = 1.0; let hit = false;
    if (was > -9 && at(u, v, was + step) > 0) z = was + step;   // its left neighbor was hit here: start close to it
    for (; z > -0.7; z -= step) if (at(u, v, z) < 0) { hit = true; break; }
    if (!hit && at(u, v, 0) < 0) { hit = true; z = 0; }   // the thin tip, between two steps
    was = hit ? z : -9; if (!hit) continue;
    let a = z, b = z + step; for (let k = 0; k < 4; k++) { const m = (a + b) / 2; if (at(u, v, m) < 0) a = m; else b = m; }
    z = b; const e = 0.03, f0 = at(u, v, z); let nx = at(u + e, v, z) - f0, ny = at(u, v + e, z) - f0, nz = at(u, v, z + e) - f0;
    const len = Math.sqrt(nx * nx + ny * ny + nz * nz) + 1e-9; nx /= len; ny /= len; nz /= len;
    const l = -0.42 * nx + 0.55 * ny + 0.72 * nz, s = Math.max(0, -0.36 * nx + 0.48 * ny + 0.8 * nz), s2 = s * s, s8 = s2 * s2 * s2 * s2;
    const rim = Math.max(0, 0.5 * nx - 0.6 * ny) * (1 - nz);   // a little light from below right
    scPx(X, Y, mixC(scBlend(pal[sc64(0.02 + 0.92 * l)], 0xFF5AB4, tr(rim * 180)), 0xFFFFFF, s8 * s8 * s8 > 0.6 ? 0.95 : 0));
  } }
}
function scHearts(f) {
  const RED = [0x5A0028, 0x960023, 0xD20023, 0xFF1428, 0xFF4646, 0xFF8C82], PINK = [0x641450, 0xC82878, 0xFF5AAA, 0xFFAAD2], VIO = [0x3C1478, 0x7832C8, 0xB464FF, 0xDCB4FF];
  const t = f * 0.03, p = scMod(t, 1.15);
  const beat = 0.13 * Math.exp(-p * 7) * Math.sin(Math.min(1, p * 14) * Math.PI / 2) + (p > 0.27 ? 0.09 * Math.exp(-(p - 0.27) * 7) : 0);   // ba-bum
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {   // a wave of light goes out with every beat
    const d = Math.hypot(x - 63.5, (y - 31) * 1.1), w = Math.abs(d - 18 - p * 62), a = w < 5 ? (1 - w / 5) * (1 - p / 1.15) : 0;
    const c = scBlend(0x28000F, 0x0F0014, Math.min(256, tr(d * 4))); scPx(x, y, a > 0 ? scBlend(c, 0xC81446, tr(a * 154)) : c);
  }
  for (let i = 0; i < 12; i++) {                   // the small ones rise and turn on their way
    const sp = 6 + 5 * scHash(i, 1), road = 84, go = t * sp + scHash(i, 2) * road; const lap = tr(go / road); const y = 74 - (go - lap * road), r = 2.6 + 3.2 * scHash(i, 3);
    let x = scHash(i, lap + 9) * 40; x = i & 1 ? x : 127 - x;
    scHeart(x + 2 * scWave(t + i * 2), y, r, 0.9 * scWave(t * 1.3 + i), i % 3 ? PINK : VIO, 4);
  }
  scHeart(63.5, 33, 21.5 * (1 + beat), 0.62 * scWave(t * 0.8), RED, 6);
}

// ---- Confetti: two party poppers, paper that tumbles in the light, and streamers ----
function scPaper(cx, cy, w, h, turn, flip, c) {   // one piece, turned in the plane and flipped over
  const k = Math.cos(flip), ca = Math.cos(turn), sa = Math.sin(turn), hh = Math.max(0.45, h * Math.abs(k)); const m = tr(w + 1);
  c = k > 0 ? mixC(c, 0xFFFFFF, 0.5 * k * k * k) : mixC(c, 0, 0.3);
  for (let y = -m; y <= m; y++) for (let x = -m; x <= m; x++) {
    const X = Math.floor(cx) + x + 0.5 - cx, Y = Math.floor(cy) + y + 0.5 - cy; if (Math.abs(X * ca + Y * sa) <= w && Math.abs(Y * ca - X * sa) <= hh) scPx(Math.floor(cx) + x, Math.floor(cy) + y, c);
  }
}
function scConfetti(f) {
  const t = f * 0.03, P = 7.2;
  const C = [0xFF283C, 0xFFC314, 0x2896FF, 0x32D75A, 0xFF50BE, 0xA050FF, 0xFF7814, 0x28DCDC], BACK = [0x05030F, 0x0F0623, 0x230A3C];
  scSky(BACK, 3, 0, H);
  const fly = (i, late) => {   // thrown from a corner, slowed by the air, then it sinks
    const go = t + P - late - scHash(i, 1) * 0.25; const lap = tr(go / P); const age = go - lap * P, right = i & 1;
    const a = 0.72 + 0.75 * scHash(i, lap + 3), v = 95 + 95 * scHash(i, lap + 5), k = 1.9, e = (1 - Math.exp(-k * age)) / k, sink = 11 + 7 * scHash(i, 7);
    return [(right ? 121 : 6) + (right ? -1 : 1) * Math.cos(a) * v * e, 58 - Math.sin(a) * v * e + sink * (age - e), age];
  };
  for (let i = 0; i < 6; i++) {                    // streamers: a curl of ribbon, light side and dark side
    const [x, y, age] = fly(i + 200, 0.1); const grow = Math.min(1, age * 1.2);
    for (let pass = 0; pass < 2; pass++) for (let k = 0; k < 60; k++) {
      const a = k * 0.30 - t * 4 + i, z = scWave(a + 1.57), X = x + 3.4 * scWave(a) * grow + (i & 1 ? 0.12 : -0.12) * k, Y = y + k * 0.42 * grow; if (+(z > 0) !== pass) continue;   // its far side first
      const q = z > 0 ? mixC(C[i], 0xFFFFFF, 0.45 * z) : mixC(C[i], 0, 0.55); for (let o = 0; o < 3; o++) scPx(Math.floor(X), Math.floor(Y) + o, q);
    }
  }
  for (let i = 0; i < 70; i++) {
    if (i === 67) {
  if (!scAlone) {                                  // the buddy, dressed up, jumps for joy
        const j = Math.abs(Math.sin(t * 3.4)); 
        hlBuddy({ n: f }, { day: true, on: {}, outfit: WW_HATS.indexOf('BDAY') }, 54, 42 - wwRound(5 * j), 'EYES_HAPPY', 'GRIN', false, j > 0.5);
      }
    }
    const [x, y, age] = fly(i, i % 5 > 2 ? 3.6 : 0); if (y > H + 3 || y < -4) continue;
    const big = i % 3 === 0 ? 2.6 : 1.7, flut = Math.min(1, age);
    scPaper(x + 4 * flut * scWave(t * 1.7 + i), y, big, big * 0.7, i + t * (scHash(i, 11) - 0.5) * 4, t * (3 + 4 * scHash(i, 12)) + i, C[i & 7]);
  }
  for (let s = 0; s < 2; s++) {                    // the poppers, with a flash
    const age = scMod(t, P), kick = age < 0.35 ? 3 * (1 - age / 0.35) : 0; const d = s ? -1 : 1;
    for (let k = 0; k < 15; k++) for (let j = -4; j <= 4; j++) { const half = 0.6 + k * 0.26; if (Math.abs(j) > half) continue; const X = (s ? 127 : 0) + d * wwRound(k * 0.72 - j * 0.72 - kick * 0.7), Y = 66 + wwRound(-k * 0.72 - j * 0.72 + kick * 0.7); const c = k > 12 ? 0xFFF0B4 : (tr(k / 3)) & 1 ? 0xFFC828 : 0xE62850; for (let o = 0; o < 2; o++) scPx(X + o, Y, mixC(c, j > 0 ? 0 : 0xFFFFFF, j > 0 ? 0.4 : 0.15)); }
    if (age < 0.16) scBall(s ? 113 : 14, 52, 7 - age * 20, 7 - age * 20, C.slice(1), 2, 1);
  }
}

// ---- Stars: past turning planets ----
function scPlanet(cx, cy, R, kind, t) {   // 0 ringed, 1 blue with clouds, 2 red with an ice cap, 3 striped giant
  const TONE = [[0x966432, 0xDCA050, 0xFFDC96, 0xC88246, 0xFFEBB4, 0xF0B464], [0x0A3296, 0x145AD2, 0x1E82F0, 0x32AA50, 0x82BE3C, 0xD2C878], [0x6E1E14, 0xA53719, 0xD75523, 0xF07832, 0xC84B1E, 0xFFAA64], [0x64285A, 0xB43C64, 0xF0735A, 0xFFC38C, 0xD2505F, 0xFFE6C8]];
  const M = kind ? R + 1 : R * 2.3, tilt = 0.36, ca = Math.cos(tilt), sa = Math.sin(tilt), ct = Math.cos(t * 0.35), st = Math.sin(t * 0.35);
  for (let Y = Math.max(0, tr(cy - M)); Y <= cy + M && Y < H; Y++) for (let X = Math.max(0, tr(cx - M)); X <= cx + M && X < W; X++) {
    const a = (X + 0.5 - cx) / R, b = (Y + 0.5 - cy) / R, u = a * ca + b * sa, v = b * ca - a * sa, d = u * u + v * v;   // u, v: along its equator and its axis
    const rr = Math.sqrt(u * u + v * v * 12), ring = kind ? 0 : rr > 1.35 && rr < 2.2 && Math.abs(rr - 1.84) > 0.06 ? 1 : 0;
    if (ring && (v > 0 || d > 1)) {                // in front of it, or beside it; its shadow falls on the ring behind
      const dark = v < 0 && u > 0.1 && u < 1.5 && Math.abs(v + 0.2) < 0.55;
      scPx(X, Y, mixC(0, mixC(0xC89664, 0xFFF0C8, 0.5 + 0.5 * scWave(rr * 26)), dark ? 0.25 : 1)); continue;
    }
    if (d > 1) continue;
    const z = Math.sqrt(1 - d), l = -0.62 * a - 0.45 * b + 0.62 * z, px0 = u * ct + z * st, pz = z * ct - u * st; let c;
    if (kind === 1) {
      const n = skNoise(px0 * 1.9 + 7, v * 1.9 + 7, pz * 1.9 + 7) * 0.65 + skNoise(px0 * 4.2 + 3, v * 4.2, pz * 4.2 + 9) * 0.35, w = skNoise(px0 * 2.4 + 20 + t * 0.1, v * 4.5 + 20, pz * 2.4 + 20);
      c = n > 0.53 ? scRamp(TONE[1].slice(3), 3, (n - 0.53) * 5) : scRamp(TONE[1], 3, n * 1.8); if (w > 0.58 || Math.abs(v) > 0.86) c = 0xF5FAFF;
    } else if (kind === 2) {
      const n = skNoise(px0 * 2.4 + 7, v * 2.4 + 7, pz * 2.4 + 7) * 0.6 + skNoise(px0 * 5 + 3, v * 5, pz * 5 + 9) * 0.4; c = v < -0.84 + 0.1 * n ? 0xF0F5FF : scRamp(TONE[2], 6, (n - 0.22) * 1.7);
    } else {
      const n = skNoise(px0 * 2 + 9, v * 3 + 9, pz * 2 + 9); c = scRamp(TONE[kind], 6, scFract(0.5 + 0.5 * scWave(v * (kind ? 11 : 8) + n * 2.2)));
      if (kind === 3) { const s = px0 - 0.35, q = v - 0.3; if (pz > 0 && s * s * 5 + q * q * 16 < 0.32) c = 0xFF3C28; }
    }
    if (!kind && v < 0.02 && v > -0.16 - 0.1 * z) c = mixC(c, 0, 0.5);   // the ring's shadow
    c = mixC(0x080A28, c, wwClamp(0.1 + 1.35 * l, 0, 1)); if (d > 0.84 && l > 0.2) c = mixC(c, kind === 1 ? 0x8CD2FF : 0xFFFFFF, 0.35);   // its air in the light
    scPx(X, Y, c);
  }
}
const SC_INK = { w: 0xFFFFFF, r: 0xE61E32, c: 0x28A0FF, C: 0x1450C8, a: 0xAAB4C8 };   // the rest: WP_C
function scRocket(art, w, x, y) {                 // one letter per LED, with a black edge like the buddy's
  wwWhole = true; wwLean = 0;
  for (wwPass = 0; wwPass < 2; wwPass++) for (let i = 0; i < art.length; i++) if (art[i] !== '.') wwPut(x + i % w, y + tr(i / w), SC_INK[art[i]] ?? WP_C[art[i]], true, 1);
  wwWhole = false;
}
function scSpace(f) {
  const t = f * 0.03;
  const FOG = [0x020210, 0x0A0628, 0x280A50, 0x64146E, 0xBE3C78, 0xFF9678];
  const neb = [];                                  // the nebula is worked out every 4th LED and blended between (the card: a quarter of it each time)
  for (let y = 0; y < 17; y++) for (let x = 0; x < 33; x++) { const X = x * 0.18 + t * 0.05, Y = y * 0.18, q = skNoise(X * 0.7 + 40, Y * 0.7, t * 0.03); (neb[y] ??= new Uint8Array(33))[x] = 255 * wwClamp((skNoise(X + q * 2.4, Y + q * 1.6, 5) * 0.65 + skNoise(X * 2.3 + q * 3, Y * 2.3, 9) * 0.35 - 0.32) * 1.55, 0, 1); }
  const fog = []; scPal(FOG, 6, fog);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const a = x >> 2, b = y >> 2, i = x & 3, j = y & 3; const v = ((neb[b][a] * (4 - i) + neb[b][a + 1] * i) * (4 - j) + (neb[b + 1][a] * (4 - i) + neb[b + 1][a + 1] * i) * j) >> 4;
    scPx(x, y, fog[v >> 2]);
  }
  for (let i = 0; i < 70; i++) {                   // stars, the near ones pass faster
    const sp = 1.5 + 13 * scHash(i, 2) * scHash(i, 2), go = scHash(i, 1) * 140 + 1400 - scMod(t * sp, 1400); const x = tr(go) % 140 - 6, y = tr(scHash(i, 3) * 64), v = tr(120 + 135 * scHash(i, 4) * (0.6 + 0.4 * scWave(t * 3 + i)));
    const TINT = [0xFFFFFF, 0xB4D2FF, 0xFFE6B4, 0xFFC8C8]; const c = mixC(0, TINT[i & 3], v / 255); scPx(x, y, c);
    if (sp > 8) { scPx(x + 1, y, mixC(0, c, 0.6)); scPx(x + 2, y, mixC(0, c, 0.3)); }
    else if (i % 11 === 0) { const d = mixC(0, c, 0.45); scPx(x - 1, y, d); scPx(x + 1, y, d); scPx(x, y - 1, d); scPx(x, y + 1, d); }
  }
  const P = 11, go = t + 5.2; const lap = tr(go / P); const q = go / P - lap;   // one planet after the other, a small far one with each
  const SIZE = [15, 20, 15, 23];
  scPlanet(150 - 172 * scFract(q + 0.55), 13 + 5 * (lap & 1), 5, (lap + (q > 0.45) + 1) % 4 ? (lap + (q > 0.45) + 1) % 4 : 2, t);
  const e = q - 0.5, X = 63 - 210 * (e * 0.42 + e * e * e * 2.32); scPlanet(X, 33, SIZE[lap & 3], lap & 3, t);
  if (!scAlone) {                                  // the buddy's rocket
    const ROCKET = 'rr..........................rrr..wwwwwwwwwwwwwwwww......rrrrwwwwwwwwwwwwwwwwwwrrr....rrgwwccwwwccwwwccwwwwrrrrr..rrgwwcCwwwcCwwwcCwwwwrrrrrr..ggaaaaaaaaaaaaaaaaaarrrrr.rrrraaaaaaaaaaaaaaaaaarrr...rrr..aaaaaaaaaaaaaaaaa......rr..........................';
    const s = scMod(t * 17 + 20, 300) - 40; const x = tr(s), y = 26 + wwRound(7 * scWave(t * 0.7));
    if (s < 170) {
      for (let i = 0; i < 30; i++) { const u = scFract(t * 2.1 + i * 0.381); const r = u < 0.35 ? 2 : u < 0.7; for (let a = 0; a <= r; a++) for (let b = 0; b <= r; b++) scPx(x - 5 - u * 24 + a, y + 21 + (scHash(i, 5) - 0.5) * (4 + 7 * u) - 1 + b, u < 0.2 ? 0xFFFFD2 : u < 0.45 ? 0xFFC828 : u < 0.7 ? 0xFF6414 : 0x821E32); }
      scBuddy(x, y, f, { shades: true }, 'EYES_RIGHT', 'GRIN', false, true);
      scRocket(ROCKET, 28, x - 4, y + 15);
    }
  }
}

// ---- Rain: a storm over a pond ----
function scRain(f) {
  const t = f * 0.03; const z = scMod(t, 5.3), zap = z < 0.1 ? 1 : z < 0.18 ? 0.25 : z < 0.36 ? 0.85 : z < 0.7 ? (0.7 - z) * 1.2 : 0; const bolt = tr(t / 5.3), SHORE = 42;
  const AIR = [0x0A1028, 0x14233C, 0x233C55], POND = [0x1E3C55, 0x0F283F, 0x081728];
  scSky(AIR, 3, 0, SHORE); scSky(POND, 3, SHORE, H);
  for (let x = 0; x < W; x++) { const h = tr(5 + 3 * scWave(x * 0.05) + 2 * scWave(x * 0.17 + 2)); for (let k = 0; k < h; k++) { scPx(x, SHORE - 1 - k, 0x0A1E28); if (k < 5) scPx(x, SHORE + k, 0x0A1A28); } }   // the far bank and its reflection
  if (zap > 0) for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) scMix(x, y, 0xAAB9FF, zap * (y < SHORE ? 0.5 : 0.35));
  if (z < 0.36) {                                 // the lightning, and on the water
    let x = 24 + scHash(bolt, 1) * 80;
    for (let y = 12; y < SHORE - 3; y++) { x += (scHash(bolt * 9 + tr(y / 3), 2) - 0.5) * 3.4; for (let k = 0; k < 2; k++) scPx(x + k, y, 0xFFFFFF); if (y > 19 && y < 32) { const b = tr(x + (y - 19) * (bolt & 1 ? 0.9 : -0.9) + 2 * scHash(tr(y / 2), bolt)); scPx(b, y, 0xDCE1FF); } if (y > 24) scPx(x + 2 * scWave(y + t * 30), SHORE + (SHORE - y) / 1, 0xB4C3FF); }
  }
  const tone = zap > 0.2 ? 'flash' : 'storm';
  skCloud(20 + 5 * scWave(t * 0.13), 17, 1, 1.15, 3, t * 0.8, 'storm', 0, W - 1, null, scPx); skCloud(106 - 5 * scWave(t * 0.11), 16, 6, 1.2, 5, t * 0.8, tone, 0, W - 1, null, scPx); skCloud(63 + 4 * scWave(t * 0.17 + 2), 14, 2, 1.25, 8, t * 0.8, tone, 0, W - 1, null, scPx);
  for (let i = 0; i < 13; i++) {                   // rings on the water: flat ovals, wider when they are near
    const go = t * 0.95 + scHash(i, 1); const lap = tr(go); const q = go - lap, row = (i % 5 + scHash(i, lap + 31)) / 5, y = SHORE + 3.5 + 17 * row, x = scHash(i, lap + 7) * 128, R = 1.5 + (6 + 9 * row) * q;
    for (let Y = tr(Math.floor(y - R * 0.34 - 1)); Y <= y + R * 0.34 + 1; Y++) for (let X = tr(Math.floor(x - R - 1)); X <= x + R + 1; X++) {
      const a = X + 0.5 - x, b = (Y + 0.5 - y) / 0.34, d = Math.sqrt(a * a + b * b), e = Math.abs(d - R) / (1 + 1.6 * Math.abs(b) / (d + 0.1)); if (e < 0.8 && Y > SHORE) scMix(X, Y, b < 0 ? 0xD2F0FF : 0x5AA0CD, (1 - q) * (1 - e * e));
    }
    if (q < 0.22) { const h = tr(4 * Math.sin(q / 0.22 * Math.PI)); scPx(x, y - h, 0xFFFFFF); scPx(x - 1 - tr(h / 2), y - tr(h / 2), 0xBEE6FF); scPx(x + 1 + tr(h / 2), y - tr(h / 2), 0xBEE6FF); }
  }
  const bx = 86, by = 29;                      // the buddy on a stone, dry under its umbrella
  if (!scAlone) {
    const STONE = [0x1E2832, 0x46505F, 0x788291, 0xAAB4BE];
    scBall(bx + 10, by + 25, 15, 5.5, STONE, 4, 0);
    scBuddy(bx, by, f, { umb: true }, z < 0.9 ? 'EYES_UP' : 'EYES', z < 0.9 ? 'OH' : 'SMILE');
  }
  for (let i = 0; i < 110; i++) {                  // the rain, near drops longer, brighter and faster
    const k = i % 3; const sp = 62 + 34 * k + 12 * scHash(i, 2), road = 74, go = t * sp + scHash(i, 3) * road; const lap = tr(go / road); const y = go - lap * road - 8, x = scHash(i, lap % 61) * 146; const len = 3 + 2 * k;
    if (y > SHORE + 4 + 18 * scHash(i, 5) || y < 10) continue;
    if (!scAlone && x > bx - 5 && x < bx + 25 && y > by - 7) continue;
    for (let j = 0; j < len; j++) scMix(x, Math.floor(y) - j, k === 2 ? 0xD2EBFF : 0x7DAFE6, (0.45 + 0.25 * k) * (1 - j / (len + 1)));
  }
  if (!scAlone) for (let i = 0; i < 7; i++) {      // drops jump off the umbrella
    const q = scFract(t * 2.6 + i * 0.37); const s = i & 1 ? 1 : -1; scPx(bx + 10 + s * (4 + i + q * 5), by - 6 + tr(i / 2) - 3 * Math.sin(q * Math.PI) + q * 3, 0xD2F0FF);
  }
}

// ---- Flag: cloth in the wind, with folds that catch the light ----
function scFlag(f) {
  const t = f * 0.03;
  const CLOTH = [[0x3C0014, 0x96051E, 0xE61428, 0xFF5A5A], [0x46466E, 0x9BA0C3, 0xF0F0FF, 0xFFFFFF], [0x050A32, 0x0F1E6E, 0x1E3CB4, 0x5078E6]];   // red, white, blue: from the fold's shade to its light
  const pal = [[], [], []]; for (let i = 0; i < 3; i++) scPal(CLOTH[i], 4, pal[i]);
  let a, b, k;                                   // two waves run along it, slack at the pole
  const wave = (u, y) => { k = Math.min(1, u / 34 + 0.12); a = u * 0.115 - t * 3.6 + y * 0.022; b = u * 0.052 - t * 2.1 - y * 0.05 + 2; };
  const down = (u) => { return 5 + u * 0.012 + k * (2.6 * scWave(a) + 2.2 * scWave(b)); };
  const along = () => { return k * (1.6 * scWave(a + 1) + 1.2 * scWave(b + 1)); };
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const u = x - 4; if (u < 0) { scPx(x, y, 0); continue; }
    wave(u, y); const v = y + 0.5 - down(u), s = u + along();   // where on the cloth this LED looks
    if (v < 0 || v >= 53 || s > 121.5) { scPx(x, y, 0); continue; }
    const l = 0.62 - k * (scWave(a + 1.57) * 0.46 + scWave(b + 1.57) * 0.34), p = v * (13 / 53), e = (p - tr(p)) * (53 / 13); const i = tr(p), q = sc64(l);
    let c;
    if (s < 51 && p < 7) c = pal[2][q];
    else { c = pal[i & 1][q]; const m = e < 0.5 && i ? 0.5 - e : e > 3.57 && i < 12 ? e - 3.57 : 0; if (m > 0) c = scBlend(c, pal[~i & 1][q], tr(m * 256)); }   // smooth seams
    scPx(x, y, c);
  }
  for (let row = 0; row < 9; row++) for (let col = 0; col < (row & 1 ? 5 : 6); col++) {   // 50 stars, one LED each, carried by the cloth
    const s = (row & 1 ? 8.3 : 4.2) + col * 8.2, v = 2.6 + row * 2.9; let u = s, y = v + 5;
    for (let n = 0; n < 3; n++) { wave(u, y); y = v + down(u); u = s - along(); }
    scPx(u + 4, y, 0xFFFFFF);
  }
  for (let y = 2; y < H; y++) { scPx(0, y, 0x7D828C); scPx(1, y, 0xE6EBF0); scPx(2, y, 0xA0A5AF); scPx(3, y, 0x50555F); }
  const GOLD = [0x784600, 0xD28C0A, 0xFFC828, 0xFFF0A0]; scBall(1.9, 2.2, 2.6, 2.6, GOLD, 4, 0.4);
}

// ---- Fireworks: over a town by the water ----
function scTown(f, s) {
  const SHORE = 49; const t = f * 0.03;
  const DUSK = [0x01020C, 0x03061A, 0x0A0A2D, 0x230F3C];
  const C = [0xFF3232, 0x50C8FF, 0xFFC828, 0x50FF78, 0xFF64DC, 0xB478FF, 0xFFFFFF];   // as in fxFireworks
  const lit = (x) => { let c = 0x141E46; for (const b of s.shells) if (b.t > 22) c = mixC(c, b.kind === 2 ? 0xFFB43C : C[b.c], Math.max(0, 1 - (b.t - 22) / 30) * Math.max(0, 1 - Math.abs(x - b.x) / 60)); return c; };   // the bursts light up the roofs
  const pal = [], light = []; scPal(DUSK, 4, pal);
  for (let x = 0; x < W; x++) { const c = light[x] = lit(x); for (let y = 0; y < SHORE; y++) scPx(x, y, scBlend(pal[tr(y * 21 / 16)], c, 22)); }
  s.full = true; fxStep(s, wwBuf); s.full = false;
  for (let x = 0, i = 0; x < W; i++) {
    const w = tr(6 + scHash(i, 1) * 7), h = tr(5 + scHash(i, 2) * (i % 5 === 2 ? 15 : 9)), top = SHORE - h; const wall = mixC(0x080C20, 0x101634, scHash(i, 3));
    for (let X = x; X < x + w && X < W; X++) for (let y = top; y < SHORE; y++) {
      const a = X - x, b = y - top; const pane = a > 0 && a < w - 1 && a % 2 === 1 && b % 3 === 2 && y < SHORE - 1, on = scHash(X * 7 + y, 5 + tr(t / 6 + scHash(X, y))) > 0.45;
      scPx(X, y, pane && on ? (scHash(X, y) > 0.8 ? 0xB4DCFF : 0xFFBE50) : b === 0 ? light[X] : b < 7 ? scBlend(wall, light[X], 72 - b * 10) : wall);
    }
    if (i % 5 === 2) { scPx(x + tr(w / 2), top - 1, 0x3C3C64); scPx(x + tr(w / 2), top - 2, tr(f / 16) & 1 ? 0xFF2828 : 0x500A0A); }
    x += w;
  }
  for (let y = SHORE; y < H; y++) for (let x = 0; x < W; x++) {   // the water: all of it upside down, broken up by small waves
    const d = y - SHORE; const w = scWave(d * 1.9 - t * 3 + scWave(x * 0.11 + t) * 1.4) * (0.6 + d * 0.16);
    const Y = SHORE - 1 - wwRound(d * 2.9), X = wwClamp(wwRound(x + w), 0, W - 1);
    const c = scBlend(scAt(X, Math.max(0, Y)), 0x04143C, 64 + d * 5); scPx(x, y, scWave(x * 0.23 + d * 2.3 + t * 1.7) * scWave(x * 0.07 - t) > 0.72 ? mixC(c, 0x78A0E6, 0.35) : c);
  }
}

// ---- Bats: a haunted hill under a big moon ----
function scPumpkin(cx, cy, r, glow) {   // ribs, a face with a candle behind it
  for (let y = tr(Math.floor(cy - r)); y <= cy + r; y++) for (let x = tr(Math.floor(cx - r * 1.25)); x <= cx + r * 1.25; x++) {
    const u = (x + 0.5 - cx) / (r * 1.25), v = (y + 0.5 - cy) / r, d = u * u + v * v; if (d > 1) continue;
    const O = [0x501400, 0xA03200, 0xEB6400, 0xFF9628, 0xFFC864];
    const z = Math.sqrt(1 - d), rib = Math.abs(Math.sin(Math.asin(wwClamp(u / Math.sqrt(1 - v * v + 0.001), -1, 1)) * 3.5)), l = -0.45 * u - 0.55 * v + 0.6 * z; let c = scRamp(O, 5, 0.12 + 0.75 * l - 0.3 * (1 - rib) * (1 - rib));
    const au = Math.abs(u); const eye = v > -0.42 && v < -0.02 && Math.abs(au - 0.38) < 0.05 + (v + 0.42) * 0.42, nose = au < (v + 0.02) * 0.6 && v > -0.02 && v < 0.17, grin = au < 0.68 && v > 0.26 - 0.32 * u * u + 0.0 && v < 0.62 - 0.6 * u * u && !(v < 0.4 - 0.3 * u * u && Math.abs(au - 0.22) < 0.08);
    if (eye || nose || grin) c = mixC(0xE65000, 0xFFF078, glow * (0.7 + 0.5 * v));
    scPx(x, y, c);
  }
  for (let y = 0; y < 3; y++) for (let x = 0; x < 2; x++) scPx(cx - 0.5 + x - (y === 2), cy - r - y, x ? 0x3C6E1E : 0x78B432);
}
function scNight(f) {
  const t = f * 0.03;
  const SKY = [0x05020F, 0x140528, 0x320A46, 0x6E1E46], MOON = [0x5A2300, 0xAA5A0A, 0xF0A028, 0xFFD264, 0xFFF0AA]; const pal = []; scPal(MOON, 5, pal);
  scSky(SKY, 4, 0, 56);
  for (let i = 0; i < 18; i++) { const v = 60 + tr(sin8(f * 3 + i * 47) / 2); scPx(scHash(i, 2) * 127, scHash(i, 3) * 26, v << 16 | v << 8 | v); }
  const mx = 78, my = 23, R = 19.5;         // the moon: seas and craters
  for (let y = tr(my - R); y <= my + R; y++) for (let x = tr(mx - R); x <= mx + R; x++) {
    const u = (x + 0.5 - mx) / R, v = (y + 0.5 - my) / R, d = u * u + v * v; if (d > 1 || y < 0) continue;
    let l = 0.62 + 0.34 * Math.sqrt(1 - d) - 0.12 * u - 0.16 * v - 0.42 * Math.max(0, skNoise(u * 2.2 + 5, v * 2.2 + 5, 2) - 0.45) * 2;
    const PIT = [[-9, -7, 4], [4, -10, 3], [7, 4, 4], [-5, 7, 3], [-12, 3, 2], [1, 0, 2], [11, -4, 2], [3, 12, 2]];
    for (const p of PIT) { const a = u * R - p[0], b = v * R - p[1], q = Math.sqrt(a * a + b * b) / p[2]; if (q < 1) l += -0.12 + 0.2 * (a + b) / p[2] * q; else if (q < 1.35 && a + b > 0) l += 0.05; }
    scPx(x, y, pal[sc64(l)]);
  }
  for (let i = 0; i < 2; i++) skCloud(scMod(t * (2.2 + i) + i * 90 + 60, 200) - 36, 22 + i * 17, 1 + i * 4, 0.62, 11 + i, t * 0.5, 'storm', 0, W - 1, null, scPx);
  const ground = (x) => { return 51.5 - 9 * Math.exp(-(x - 30) * (x - 30) / 620) + 1.2 * scWave(x * 0.12); };
  for (let x = 0; x < W; x++) { const g = ground(x); for (let y = tr(g); y < H; y++) scPx(x, y, y - g < 1 ? 0x503C78 : scRamp(SKY, 2, 0.9 - (y - g) / 24)); }
  // the house, crooked, with someone at the windows
  const HOUSE = '............b.......................b......................bbb....................bbbbb..................bbbbbbb................bbbbbbbbb.................bwwb..............b.....bwwb.....b.......bbb....bbbb....bbb.....bbbbb..bbbbbb..bbbbb...bbbbbbbbbbbbbbbbbbbbbb...bbbbbbbbbbbbbbbbbbbb....bbxxbbbbbbbbbbbbyybb....bbxxbbbbzzzzbbbbyybb....bbxxbbbbzzzzbbbbyybb....bbbbbbbbzzzzbbbbbbbb....bbbbbbbbzzzzbbbbbbbb..';
  for (let i = 0; HOUSE[i]; i++) if (HOUSE[i] !== '.') {
    const x = i % 24, y = tr(i / 24), w = HOUSE[i] === 'w' ? 1 : HOUSE[i] === 'x' ? 2 : HOUSE[i] === 'y' ? 3 : HOUSE[i] === 'z' ? 4 : 0; const edge = !w && (!y || HOUSE[i - 24] === '.' || i % 24 === 23 || HOUSE[i + 1] === '.');
    const on = w === 4 ? 0.35 : skNoise(t * 1.3, w * 7, 1) > 0.35 ? 0.8 + 0.2 * skNoise(t * 7, w, 3) : 0.12; const ghost = w > 1 && w < 4 && tr(t / 3) % 3 === w - 2 && (y === 13 || (y === 12 && x % 2 === 0)); scPx(18 + x, 27 + y, w ? (ghost ? 0x3C1400 : mixC(0x1E0A1E, 0xFFBE32, on)) : edge ? 0x64468C : 0x140A23);
  }
  for (let s = 0; s < 2; s++) {                    // a bare tree
    let x = 114, y = 54, a = -1.57; for (let k = 0; k < 24; k++) { scPx(x, y, 0x0A0514); scPx(x + (k < 13), y, 0x322046); x += Math.cos(a); y += Math.sin(a) * 1.1; a += 0.05 * (s ? 1 : -1) + 0.09 * scWave(k * 0.9); if (k > 7 && k % 4 === 1) { let X = x, Y = y, A = a + (k & 4 ? 0.9 : -0.9); for (let j = 0; j < 9; j++) { scPx(X, Y, 0x0A0514); X += Math.cos(A); Y += Math.sin(A); A += 0.12 * scWave(j + k); } } }
  }
  for (let x = 0; x < W; x++) for (let y = 48; y < H; y++) { const n = skNoise(x * 0.055 - t * 0.35, y * 0.16, t * 0.18) - 0.42; if (n > 0) scMix(x, y, 0x8C82BE, Math.min(0.55, n * 2.4) * Math.min(1, (y - 47) / 8)); }   // mist
  scPumpkin(66, 56, 6.6, 0.55 + 0.45 * skNoise(t * 6, 1, 1)); scPumpkin(9, 58, 4.6, 0.55 + 0.45 * skNoise(t * 6, 9, 1)); scPumpkin(98, 58.5, 4.6, 0.55 + 0.45 * skNoise(t * 6, 5, 1));
  for (let i = 0; i < 7; i++) {                    // bats: their wings beat, some are far away
    const sp = 14 + 12 * scHash(i, 1), len = i < 3 ? 9 : 5, road = W + 40, go = t * sp + scHash(i, 2) * road; const lap = tr(go / road); const q = go - lap * road - 20, x = (i + lap) & 1 ? q : W - q, y = 8 + 26 * scHash(i, lap + 3) + 4 * scWave(t * 1.9 + i), flap = scWave(t * (i < 3 ? 13 : 17) + i);
    for (let a = tr(-len); a <= len; a++) { const u = Math.abs(a) / len, lift = -flap * u * len * 0.55 + 1.6 * Math.sin(u * Math.PI) * -1, thick = (1 - u) * len * 0.34 + (Math.abs(scMod(u * 3, 1) - 0.5) * 1.6); for (let b = 0; b <= thick; b++) scPx(x + a, y + lift + b, b ? 0x3C1964 : 0xA573E6); }
    for (let b = -1; b < len * 0.4; b++) for (let a = -1; a <= 1; a++) scPx(x + a, y + b, b < 0 && !a ? 0x3C1964 : 0x50288C); if (i < 3) { scPx(x - 1, y, 0xFFC828); scPx(x + 1, y, 0xFFC828); }
  }
}

// ---- Bunny: an Easter meadow with rolling painted eggs ----
function scEgg(cx, cy, r, kind, roll) {
  const A = [0xFF78B4, 0x5AB4FF, 0xFFD23C, 0xFF8C28, 0xB482FF], B = [0xFFFFFF, 0xFFF08C, 0xFF6482, 0xFFFFFF, 0xFFC8F0];
  const ca = Math.cos(roll), sa = Math.sin(roll); const a = A[kind], b = B[kind];
  for (let y = tr(Math.floor(cy - r * 1.35)); y <= cy + r * 1.35; y++) for (let x = tr(Math.floor(cx - r * 1.35)); x <= cx + r * 1.35; x++) {
    const X = (x + 0.5 - cx) / r, Y = (y + 0.5 - cy) / r, u = X * ca + Y * sa, v = (Y * ca - X * sa) / 1.26, w = u * (1 - 0.0) / (1 + 0.16 * v), d = w * w + v * v; if (d > 1) continue;
    const z = Math.sqrt(1 - d), l = -0.42 * X - 0.5 * Y + 0.6 * z, g = Math.asin(wwClamp(w / Math.sqrt(1 - v * v + 0.001), -1, 1)); let p;
    if (kind % 3 === 0) p = Math.abs(v - 0.13 * (Math.abs(scFract(g * 1.3) - 0.5) * 4 - 1)) < 0.13 || Math.abs(Math.abs(v) - 0.62) < 0.07;   // a zigzag
    else if (kind % 3 === 1) { const q = v * 2.6, h = g * 1.7 + (wwRound(q) & 1) * 0.5, e = q - wwRound(q), k = h - wwRound(h); p = e * e + k * k < 0.085; }   // dots
    else p = scFract(v * 1.9 + 0.25) < 0.42;    // bands
    let c = p ? b : a; c = l < 0.55 ? mixC(mixC(c, 0x3C1E78, 0.62), c, Math.max(0, l) / 0.55) : mixC(c, 0xFFFFFF, (l - 0.55) * 0.9); if ((X + 0.38) * (X + 0.38) + (Y + 0.55) * (Y + 0.55) < 0.04) c = 0xFFFFFF; scPx(x, y, c);
  }
}
function scMeadow(f) {
  const t = f * 0.03;
  const DAWN = [0x1464D2, 0x3C96F0, 0x8CC8FF, 0xFFDCB4], GRASS = [0x0A5023, 0x14782D, 0x32AA37, 0x82D746, 0xD2F064];
  scSky(DAWN, 4, 0, 42);
  const sun = [104, 14, 7]; skSun(sun[0], sun[1], 7, t, 1, scPx);
  skCloud(scMod(t * 1.6 + 70, 190) - 30, 21, 1, 0.8, 3, t, 'white', 0, W - 1, null, scPx); skCloud(scMod(t * 1.1 + 150, 190) - 30, 15, 6, 0.6, 6, t, 'white', 0, W - 1, null, scPx);
  const pal = []; scPal(GRASS, 5, pal);
  const hill = (base, amp, w, p, dim) => { for (let x = 0; x < W; x++) { const g = base + amp * scWave(x * w + p), slope = scWave(x * w + p + 1.57); for (let y = tr(Math.ceil(g)); y < H; y++) scPx(x, y, pal[sc64(dim - (y - g) * 0.022 - 0.13 * slope + ((x * 7 + y * 13) % 5 === 0 ? 0.07 : 0))]); } };
  hill(37, 3, 0.05, 2, 0.5); hill(43, 3.5, 0.037, 0.4, 0.78);
  for (let i = 0; i < 26; i++) {                   // flowers nod in the wind
    const x = tr(scHash(i, 1) * 127), y = tr(47 + scHash(i, 2) * 9), s = wwRound(scWave(t * 1.5 + x * 0.08)); const P = [0xFF5A78, 0xFFFFFF, 0xFFDC28, 0xC878FF]; const c = P[i & 3];
    scPx(x, y, 0x145A23); scPx(x, y - 1, 0x145A23); scPx(x + s, y - 3, c); scPx(x + s - 1, y - 2, c); scPx(x + s + 1, y - 2, c); scPx(x + s, y - 1, c); scPx(x + s, y - 2, i & 1 ? 0xFFB428 : 0xFFF5B4);
  }
  hill(57, 1.2, 0.09, 1, 0.95);
  const EX = [10, 34, 60, 88, 115], ER = [6, 5, 7, 5, 6];
  const q = scMod(t * 20 + 30, 230) - 34, ph = scMod(q + 40, 26) / 26, hop = ph < 0.72 ? Math.sin(ph / 0.72 * Math.PI) : 0;
  const bx = tr(q - (ph >= 0.72 ? (ph - 0.72) * 10 : 0)), by = H - 6 - 26 - wwRound(12 * hop);
  if (q < W + 30) fxSpr(wwBuf, hop > 0.2 ? 'BUNNY1' : 'BUNNY0', bx, by);
  for (let i = 0; i < 5; i++) { const d = bx + 14 - EX[i], push = d > 0 && q < W + 30 ? Math.exp(-d / 34) : 0, roll = 1.1 * Math.sin(d * 0.13) * push + 0.10 * scWave(t * 1.3 + i); scEgg(EX[i] + roll * 3, 61.5 - ER[i] * 1.16, ER[i], i, roll); }   // it brushes past: they rock
  for (let i = 0; i < 3; i++) {                    // butterflies
    const a = t * 0.5 + i * 2.1; const x = tr(64 + 52 * scWave(a) + 8 * scWave(t * 1.3 + i)), y = tr(28 + 11 * scWave(a * 1.7 + i)), w = tr(1 + Math.abs(scWave(t * 7 + i)) * 2.6); const K = [0xFF8214, 0xFFFFFF, 0xFF50C8]; for (let k = 1; k <= w; k++) for (let s = -1; s <= 1; s += 2) { scPx(x + s * k, y - 1 - tr(k / 2), K[i]); scPx(x + s * k, y - tr(k / 2), K[i]); if (k < 3) scPx(x + s * k, y + 1, mixC(K[i], 0, 0.3)); } for (let k = -1; k < 2; k++) scPx(x, y + k, 0x1E0F1E);
  }
}

// ---- Balloons: glossy ones of every size; the buddy hangs on a bunch ----
function scBalloon(x, y, r, c, t, tail) {
  const w = scWave(t * 1.6 + x); for (let k = 0; k < tail; k++) scPx(x + 1.3 * scWave(k * 0.5 - t * 3) * k / tail + w * 0.2 * k / 4, y + r * 1.22 + 1 + k, 0xAAB4D2);
  for (let Y = tr(Math.floor(y - r * 1.15)); Y <= y + r * 1.25; Y++) for (let X = tr(Math.floor(x - r)); X <= x + r; X++) {
    if (X < 0 || X >= W || Y < 0 || Y >= H) continue;
    const v = (Y + 0.5 - y) / (r * 1.2), u = (X + 0.5 - x) / r / (1 - 0.16 * Math.max(0, v)), d = u * u + v * v; if (d > 1) continue;
    const z = Math.sqrt(1 - d), l = -0.45 * u - 0.55 * v + 0.62 * z, back = Math.max(0, 0.6 * u + 0.6 * v - 0.42) * 1.5;   // light shines through on the far side
    let k = l < 0.5 ? mixC(mixC(c, 0x0A0528, 0.66), c, wwClamp(l * 1.7 + 0.15, 0, 1)) : mixC(c, 0xFFFFFF, (l - 0.5) * 0.5); k = mixC(k, mixC(c, 0xFFFFFF, 0.35), Math.min(1, back));
    const a = u + 0.4, b = v + 0.45; if (a * a * 1.6 + b * b + a * b * 1.2 < 0.045) k = 0xFFFFFF;
    scPx(X, Y, k);
  }
  scPx(x, y + r * 1.22, c); scPx(x - 1, y + r * 1.22 + 1, c); scPx(x + 1, y + r * 1.22 + 1, mixC(c, 0, 0.4));
}
function scBalloons(f) {
  const t = f * 0.03;
  const DAY = [0x0A3CA0, 0x1E6EDC, 0x5AAAFF, 0xAADCFF];
  scSky(DAY, 4, 0, H);
  skCloud(scMod(t * 2.2 + 30, 200) - 36, 62, 0, 1, 2, t, 'white', 0, W - 1, null, scPx); skCloud(scMod(t * 2.2 + 135, 200) - 36, 40, 5, 0.75, 4, t, 'white', 0, W - 1, null, scPx);
  for (let i = 0; i < 13; i++) {                   // far ones first
    if (i === 10 && !scAlone) {
      const q = scFract(t / 17 + 0.3) - 0.5; const x = 64 + wwRound(7 * scWave(t * 0.45)), y = 38 - wwRound(q * 60 + q * q * q * 460);   // it lingers in the middle
      if (y > -24 && y < 100) {
        const B = [[-10, -25, 2], [10, -26, 3], [0, -33, 0], [-5, -19, 1], [6, -20, 5]];
        for (const b of B) for (let k = 0; k < 20; k++) { const u = k / 20; scPx(x + b[0] * u + 0.5, y + 3 + (b[1] + 5) * u, 0xDCE1F0); }
        for (const b of B) scBalloon(x + b[0] + scWave(t * 1.4 + b[0]), y + b[1], 6.4, SC_PARTY[b[2]], t, 0);
        scBuddy(x - 10, y, f, {}, tr(t / 1.5) % 3 ? 'EYES' : 'EYES_UP', 'GRIN', false, true);
      }
    }
    const r = i < 5 ? 3 + scHash(i, 1) * 1.5 : i < 10 ? 6 + scHash(i, 1) * 2 : 9 + scHash(i, 1) * 2, road = 100 + r * 2, go = t * (r * 1.25) + scHash(i, 2) * road; const lap = tr(go / road); const y = 76 + r - (go - lap * road); let x = scHash(i, lap + 5) * 128; if (i > 9) x = i & 1 ? x * 0.28 : 128 - x * 0.28;
    const c = SC_PARTY[(i + lap) % 7]; scBalloon(x + 3 * scWave(t * 0.8 + i * 2), y, r, i < 5 ? mixC(c, 0x3C82E6, 0.35) : c, t + i, tr(r * 2));
  }
}

// ---- Sparkle: glitter that flares up in gold, silver and rose ----
function scSparkle(f) {
  const t = f * 0.03; const T = [0xFFC83C, 0xFFFFFF, 0xFFE696, 0xFF96C8, 0xA0D2FF];
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {   // fine dust: every grain lights up when the light sweeps over it
    const h = skHash(x, y, 3); const w = scWave((x + y * 0.6) * 0.045 - t * 1.5 + 1.2 * scWave(y * 0.06 + t * 0.4)), g = h < 60 ? Math.max(0, w) * Math.max(0, scWave(t * (3 + h % 5) + h)) : 0;
    const c = scBlend(0x08030F, 0x320F3C, tr(Math.max(0, w) * 205)); scPx(x, y, g > 0 ? scBlend(c, T[h % 5], tr(g * 256)) : c);
  }
  for (let i = 0; i < 24; i++) {                   // the big ones: four long points and four short
    const go = t * (0.45 + 0.3 * scHash(i, 1)) + scHash(i, 2); const lap = tr(go); const q = go - lap, s = Math.sin(q * Math.PI), r = (3 + 8 * scHash(i, 3) * scHash(i, 3)) * s * s; const x = tr(scHash(i, lap % 97 + 5) * 128), y = tr(scHash(i, lap % 89 + 105) * 64); const c = T[i % 5];
    for (let k = 1; k <= r; k++) { const a = 1 - k / (r + 1); for (let j = 0; j < 4; j++) { const dx = [1, -1, 0, 0][j], dy = [0, 0, 1, -1][j]; scMix(x + dx * k, y + dy * k, mixC(c, 0xFFFFFF, a * 0.6), a); if (k < r * 0.38) scMix(x + dx * k - dy * k, y + dy * k + dx * k, c, a * 0.8); } }
    if (s > 0.3) scPx(x, y, 0xFFFFFF); if (r > 4) for (let j = 0; j < 4; j++) scPx(x + [1, -1, 0, 0][j], y + [0, 0, 1, -1][j], 0xFFFFFF);
  }
}

const SC_SCENE = { fish: scSea, snow: scSnow, hearts: scHearts, confetti: scConfetti, stars: scSpace, rain: scRain, flag: scFlag, fireworks: scTown,
  bats: scNight, bunny: scMeadow, balloons: scBalloons, sparkle: scSparkle };
// Draws step f of effect s as a scene into d (null: only move on); false = there is none.
function scScene(s, d, f) {
  const draw = SC_SCENE[s.effect]; if (!draw || !scOn()) return false;
  scAlone = !!s.alone || noBud();
  if (d) { wwClear(); draw(f, s); d.set(wwBuf); } else if (s.effect === 'fireworks') { s.full = true; fxStep(s, null); s.full = false; }
  return true;
}
