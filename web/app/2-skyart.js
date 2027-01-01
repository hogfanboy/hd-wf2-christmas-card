// The sun and the clouds, worked out LED by LED: a copy of the card's skyart.ino (change both together). put(x, y, color)
// draws one LED; skP is the one for the preview's canvas, the buddy screens pass their own.
const skHash = (x, y, z) => { let h = Math.imul(x, 374761393) + Math.imul(y, 668265263) + Math.imul(z, 1274126177) | 0; h = Math.imul(h ^ (h >>> 13), 1274126177); return (h ^ (h >>> 16)) >>> 8 & 255; };
function skNoise(x, y, z) {                       // smooth noise, 0..1
  const X = Math.floor(x), Y = Math.floor(y), Z = Math.floor(z), sm = (f) => f * f * (3 - 2 * f), u = sm(x - X), v = sm(y - Y), w = sm(z - Z);
  const r = [0, 1].map(k => {
    const a = skHash(X, Y, Z + k), b = skHash(X + 1, Y, Z + k), c = skHash(X, Y + 1, Z + k), d = skHash(X + 1, Y + 1, Z + k), p = a + (b - a) * u, q = c + (d - c) * u;
    return p + (q - p) * v;
  });
  return (r[0] + (r[1] - r[0]) * w) / 255;
}
function skRamp(c, v) { v = Math.max(0, Math.min(1, v)) * (c.length - 1); const i = Math.min(tr(v), c.length - 2); return mixC(c[i], c[i + 1], v - i); }
const skP = (x, y, c) => P(x, y, hexC(c));
const SK_BALL = [0xE65000, 0xFF7D00, 0xFFA514, 0xFFC832, 0xFFE66E, 0xFFFAC8], SK_RAY = [0xFFD746, 0xFFBE28, 0xFF9600, 0xFF6E00];
function skSun(cx, cy, R, t, rays = 1, put = skP, clipY = H, calm = false) {   // R = its ball; t in seconds; calm: see skSunCalm
  const small = R < 7, N = small ? 8 : 12, seg = 2 * Math.PI / N, spin = calm ? 0.56 : 0.15, boil = calm ? 0.64 : 0.4, ct = Math.cos(t * spin), st = Math.sin(t * spin), f = R / 3.1, reach = R * (small ? 1.05 : 0.98) * rays, sway = calm ? 0 : small ? 0.07 : 0.13;
  const len = Array.from({ length: N }, (_, i) => calm ? reach * (0.86 + 0.14 * Math.sin(t * 2.4 + (i & 1) * Math.PI)) : reach * (i & 1 ? 0.56 : 0.95) * (1 + 0.13 * Math.sin(t * 2.6 + i * 2.4) + 0.09 * Math.sin(t * 4.1 + i * 4))), far = Math.max(...len) + R, m = tr(far + 1);
  for (let Y = Math.max(0, Math.floor(cy) - m); Y <= cy + m && Y < clipY; Y++) for (let X = Math.max(0, Math.floor(cx) - m); X <= cx + m && X < W; X++) {
    const x = X + 0.5 - cx, y = Y + 0.5 - cy, dd = x * x + y * y;
    if (dd >= far * far) continue;
    if (dd <= R * R) {                            // the ball turns, its surface boils, the rim is a deeper orange
      const u = x / R, v = y / R, z = Math.sqrt(1 - dd / (R * R)), a = (u * ct + z * st) * f, b = v * f, c = (z * ct - u * st) * f;
      const n = skNoise(a + 9, b + 9, c + t * boil + 9) * 0.55 + skNoise(a * 1.9 + 30, b * 1.9 + 30, c * 1.9 + t * boil * 2 + 30) * 0.45;
      put(X, Y, skRamp(SK_BALL, (n - 0.5) * 1.35 + (small ? 0.02 + 0.8 * z : 0.1 + 0.68 * z)));
      continue;
    }
    const d = Math.sqrt(dd), e = d - R, k = e / reach, a = Math.atan2(y, x) + t * (calm ? 0.4 : 0.12) + sway * Math.sin(k * 4 - t * 3.2) * k + 20 * Math.PI, i = tr(a / seg + 0.5), q = 1 - e / len[i % N];
    if (q <= 0) continue;
    const hw = Math.PI * (R + 0.5) / N * (calm ? 0.6 : small ? (i & 1 ? 0.55 : 0.75) : i & 1 ? 0.8 : 1) * q * (1.25 - 0.25 * q) + (calm ? 0.5 : 0.3);
    if (Math.abs(a - i * seg) * d < hw) put(X, Y, skRamp(SK_RAY, 1 - q));
  }
}
// For small places next to other pictures (12 hours, 5 days): eight short, even rays that turn slowly.
const skSunCalm = (cx, cy, R, t, rays, put = skP, clipY = H) => skSun(cx, cy, R, t, rays, put, clipY, true);
const SK_DOME = [[[-27, 8, 11], [-12, 18, 14], [8, 23, 16], [25, 11, 12], [4, 8, 13]], [[-28, 9, 10], [-14, 15, 13], [6, 20, 16], [22, 14, 12], [32, 6, 8]],
  [[-29, 8, 10], [-15, 18, 13], [2, 13, 14], [16, 22, 15], [30, 9, 10]], [[-25, 11, 13], [-7, 22, 15], [12, 18, 13], [27, 9, 11], [2, 7, 13]]];
function skBillows(cx, base, shape, size, tall, id, t, lo, hi, lx, put, clipY = H, kids = size < 0.7 ? 5 : 9) {   // put(x, y, light): 0 = deep shade, 1 = full light
  const p = []; let top = 0;
  SK_DOME[shape & 3].forEach((q, i) => {
    const r = q[2] * size / 2 * (1 + 0.04 * Math.sin(t * 2 + i * 2 + id)), x = cx + (shape & 4 ? -q[0] : q[0]) * size / 2, y = -q[1] * size / 2, out = r * 0.8;
    p.push([x, y, 0, r * 0.93]); top = Math.min(top, (y - r) * tall);
    for (let k = 0; k < kids; k++) {              // billows: each swells up in front, rolls over the dome and sinks behind it
      const ph = (k * 0.618 + i * 0.37 + id * 0.21 + t * (0.07 + 0.024 * ((k * 7 + i) % 3))) % 1, el = -0.5 + ph * 2.3;
      const az = (skHash(k, i, id) / 127.5 - 1) * 1.45, rr = r * 0.5 * (0.75 + 0.5 * skHash(i, k, id + 9) / 255) * Math.min(1, Math.sin(ph * Math.PI) * 1.8);
      if (rr >= 0.6) p.push([x + Math.sin(az) * Math.cos(el) * out, y - Math.sin(el) * out, Math.cos(az) * Math.cos(el) * out, rr]);
    }
  });
  const half = tr(21 * size + 3), x0 = Math.max(lo, tr(cx - half)), x1 = Math.min(hi, tr(cx + half), x0 + 63), y1 = Math.min(Math.floor(base + 0.5), clipY);
  for (let Y = Math.max(0, Math.floor(base + top) - 2); Y < y1; Y++) {
    const deep = [], light = [];                  // one row: the ball that sticks out furthest in every column
    for (const [bx, by, bz, r] of p) {
      const b = (Y + 0.5 - base) / tall - by, w2 = r * r - b * b; if (w2 <= 0) continue;
      const w = Math.sqrt(w2), px = bx - 0.5;
      for (let X = Math.max(x0, Math.ceil(px - w)), e = Math.min(x1, Math.floor(px + w)); X <= e; X++) {
        const a = X - px, z = Math.sqrt(Math.max(0, w2 - a * a));
        if (!(bz + z <= deep[X - x0])) { deep[X - x0] = bz + z; light[X - x0] = (a * lx - b * 0.85 + z * 0.45) / r; }
      }
    }
    const high = 0.13 + 0.34 * (Y + 0.5 - base) / top;   // darker toward the bottom
    for (let i = 0; i <= x1 - x0; i++) if (light[i] !== undefined) put(x0 + i, Y, high + 0.68 * light[i]);
  }
}
const SK_TONE = {                                 // from the shade to the light
  white: [0x4B5E94, 0x8094C0, 0xB7C5E2, 0xF2F6FF, 0xFFFFFF], gray: [0x3C4664, 0x5F6C8E, 0x8996B2, 0xB4BED2, 0xD2DAE6], rain: [0x3A486C, 0x5E6F96, 0x8C9BBE, 0xBEC8DC, 0xE1E8F2],
  storm: [0x282C56, 0x424878, 0x6A70A0, 0xA0A6C8, 0xCDD2E6], flash: [0x7878C8, 0xAAAFEB, 0xDCE1FF, 0xFFFFFF, 0xFFFFF0], night: [0x3C4B9B, 0x5566AF, 0x6E82C3, 0x96AAE1, 0xBECDF5],
  sky: [0x7D9BD7, 0xA5BEE8, 0xCDDCF5, 0xF5F8FF, 0xFFFFFF], skyrain: [0x5F78A5, 0x7D94BC, 0xA0B4D2, 0xC8D4E6, 0xE6ECF5] };
let skSeen = null;                               // the LEDs clouds were drawn on, while someone wants to know (9-now.js)
function skCloud(cx, base, shape, size, id, t, tone, lo, hi, sun, put = skP, clipY = H) {   // sun: [x, y, radius] beside it, or nothing: golden there
  skBillows(cx, base, shape, size, 1, id, t, lo, hi, !sun ? -0.25 : sun[0] < cx ? -0.4 : 0.4, (X, Y, v) => {
    let c = skRamp(SK_TONE[tone], v);
    if (sun) {
      const g = 1 - Math.abs(Math.hypot(X + 0.5 - sun[0], Y + 0.5 - sun[1]) - sun[2]) / (sun[2] * 0.8);
      if (g > 0) c = mixC(c, v > 0.5 ? 0xFFF0BE : 0xF0B47D, g * (size < 0.7 ? 0.45 : 0.75));
    }
    put(X, Y, c);
    if (skSeen) skSeen[Y * W + X] = 1;
  }, clipY);
}
