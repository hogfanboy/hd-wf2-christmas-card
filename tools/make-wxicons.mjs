// Draws our weather icons (shaded sun with turning rays, moon, layered clouds, lightning bolt, small forecast icons)
// and writes them as sprites for the card: firmware/pocket_jumbotron/wx_icons.h (RGB565 + alpha per pixel) and
// web/wxicons.js (the same pixels for the page preview). Shading inside the shapes, but hard outer edges: a pixel
// is fully on or off (no soft rim, no glow), because LEDs look best sharp with black around everything.
// Rain, snow, twinkles, drifting and the lightning flash are animated by the firmware on top of these.
//   node tools/make-wxicons.mjs [preview.png]
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.join(path.dirname(fileURLToPath(import.meta.url)), '..');
const SS = 4;                                    // supersampling per pixel

const ON = 0.5;                                  // a pixel lights when this much of it is covered
// A sprite canvas: draw at SS x resolution as RGBA floats, then box-filter down (color only; alpha is on/off).
// Z: pixels per unit the shapes are drawn in; 2 for the icons of 256x128 walls (w, h in pixels).
let Z = 1;
function sprite(w, h) {
  const W = w * SS, H = h * SS, c = new Float32Array(W * H * 4);
  const S = {
    w, h, W, H, c,
    // Paint with fn(x, y) -> [r, g, b, a] | null over every subsample (x, y in sprite pixels), "over" blending.
    paint(fn) {
      for (let j = 0; j < H; j++) for (let i = 0; i < W; i++) {
        const v = fn((i + 0.5) / SS / Z, (j + 0.5) / SS / Z); if (!v || v[3] <= 0) continue;
        const o = (j * W + i) * 4, a = Math.min(1, v[3]), ia = 1 - a;
        c[o] = v[0] * a + c[o] * ia; c[o + 1] = v[1] * a + c[o + 1] * ia; c[o + 2] = v[2] * a + c[o + 2] * ia; c[o + 3] = a + c[o + 3] * ia;
      }
    },
    out() {                                       // premultiplied average -> straight color + alpha, 0..255
      const px = [];
      for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
        let r = 0, g = 0, b = 0, a = 0;
        for (let j = 0; j < SS; j++) for (let i = 0; i < SS; i++) { const o = ((y * SS + j) * W + x * SS + i) * 4; r += c[o]; g += c[o + 1]; b += c[o + 2]; a += c[o + 3]; }
        const n = SS * SS; px.push(a / n >= ON ? [r / a, g / a, b / a, 1] : [0, 0, 0, 0]);
      }
      return px;
    },
  };
  return S;
}
const mix = (a, b, t) => a.map((v, i) => v + (b[i] - v) * Math.max(0, Math.min(1, t)));
const hex = (n) => [(n >> 16) & 255, (n >> 8) & 255, n & 255];
const clamp01 = (t) => Math.max(0, Math.min(1, t));

// Sun (no glow halo: it read as an off-color disc on the panel; LEDs want black around it): disc, gradient from a pale center to deep gold, 8 tapered rays (long/short), rotated by `rot`; `k` = length and width of the rays.
function sun(S, cx, cy, r, rot, k = 1) {
  const core = hex(0xFFF6B0), edge = hex(0xFFB01E), ray = hex(0xFFC22E);
  S.paint((x, y) => {
    const dx = x - cx, dy = y - cy, d = Math.hypot(dx, dy);
    const seg = (2 * Math.PI) / 8;
    const a = Math.atan2(dy, dx) - rot + 20 * Math.PI;
    const idx = Math.round(a / seg), off = Math.abs(a - idx * seg) * d;   // distance from the nearest ray's center line
    const inner = r + 2.2 * k, outer = r + (idx % 2 ? 5.5 : 8.5) * k;
    if (d < inner || d > outer) return null;
    const halfW = 1.6 * k * (1 - (d - inner) / (outer - inner)) + 0.35;
    return off < halfW ? [...ray, 1] : null;
  });
  S.paint((x, y) => {
    const d = Math.hypot(x - cx, y - cy); if (d > r) return null;
    const t = Math.hypot(x - (cx - r * 0.35), y - (cy - r * 0.35)) / (r * 1.3);
    return [...mix(core, edge, t), 1];
  });
}
// Moon at phase p (0 new, 0.25 first quarter, 0.5 full, 0.75 last quarter; seen from the north, waxing = lit on the
// right). Lit part shaded with craters; the dark part is left off (black or effects show through). Only the new
// moon gets a thin dim rim so it is still a round shape (a gray arc around the dark side looked odd on the panel).
// The lit/dark line leans like in the real sky: an upright half moon behind a cloud read as a slab. Craters are shaded
// bowls with a bright far edge, big enough to tell the moon from a plain disc across the room.
const CRATERS = [[-0.4, -0.3, 0.26], [0.35, -0.1, 0.2], [-0.1, 0.45, 0.24], [0.15, -0.62, 0.14], [0.5, 0.45, 0.15], [-0.62, 0.25, 0.13]], LEAN = -0.42;
function moon(S, cx, cy, r, p) {
  const rim = hex(0x50505C);
  // k = how far the lit/dark line bulges (as part of r). Snapped so the bulge is a whole number of pixels: half a
  // pixel more leaves a 2-pixel step sticking out in the middle of the line.
  const k0 = Math.cos(2 * Math.PI * p), k = Math.sign(k0) * Math.round(r * Math.abs(k0) * Z) / (r * Z);
  // The outline and the lit/dark line are decided per whole pixel by its center (not by how much of it is covered):
  // that gives a clean pixel circle with flat runs at the top, bottom and sides instead of 2-pixel nubs sticking out.
  S.paint((x, y) => {
    const X = (Math.floor(x * Z) + 0.5) / Z, Y = (Math.floor(y * Z) + 0.5) / Z;
    const d = Math.hypot(X - cx, Y - cy); if (d > r) return null;
    const ux = (X - cx) / r, uy = (Y - cy) / r, lean = p === 0 || p === 0.5 ? 0 : LEAN;
    const nx = ux * Math.cos(lean) + uy * Math.sin(lean), ny = uy * Math.cos(lean) - ux * Math.sin(lean), w = Math.sqrt(Math.max(0, 1 - ny * ny));
    if (!(p <= 0.5 ? nx > w * k : nx < -w * k)) return p === 0 && d > r - 1.1 ? [...rim, 1] : null;
    const v = 1 - 0.28 * clamp01((ux + uy) * 0.5 + 0.3) - 0.12 * (ux * ux + uy * uy);
    let c = [255 * v, 246 * v, 220 * v];
    for (const [a, b, q] of CRATERS) {
      const dx = ux - a, dy = uy - b, dd = Math.hypot(dx, dy) / q;
      if (dd < 1) c = mix(hex(0xA0967D), hex(0x6E6450), 0.5 - (dx + dy) / q * 0.6);   // the bowl: its near side is in the shade
      else if (dd < 1.35 && dx + dy > 0) c = [255, 255, 240];
    }
    return [...c, 1];
  });
}
// Cloud: union of round puffs on a flat base, lit from the top left, darker underneath, with a bright rim.
function cloud(S, cx, cy, sc, top, bottom) {
  const puffs = [[-8, 3, 6.5], [0, -3, 9.5], [10, 0, 8], [16, 5, 4.5]].map(([x, y, r]) => [cx + x * sc, cy + y * sc, r * sc]);
  const bx0 = cx - 9 * sc, bx1 = cx + 16 * sc, by = cy + 5 * sc, br = 4.5 * sc;   // flat bottom: a capsule
  const inside = (x, y) => {
    let m = -1e9;
    for (const [px, py, r] of puffs) m = Math.max(m, r - Math.hypot(x - px, y - py));
    const qx = Math.max(bx0, Math.min(bx1, x));
    m = Math.max(m, br - Math.hypot(x - qx, y - by));
    return m;                                     // >0 inside, roughly the distance to the edge
  };
  const T = hex(top), Bt = hex(bottom), rim = mix(hex(top), [255, 255, 255], 0.6);
  const y0 = cy - 12.5 * sc, y1 = cy + 9.5 * sc, under = mix(hex(bottom), [0, 0, 0], 0.25);
  S.paint((x, y) => {
    const m = inside(x, y); if (m <= 0) return null;
    let c = mix(T, Bt, (y - y0) / (y1 - y0));
    const lx = inside(x + 0.9, y + 0.9);          // lit from the top left: edges facing it get the rim color
    if (lx < m && m < 1.3) c = mix(c, rim, 0.55 * (1.3 - m));
    else if (lx > m && m < 1.2 && y > cy) c = mix(c, under, 0.8);   // shadowed lower edge
    return [...c, 1];
  });
}
function bolt(S, ox, oy) {
  const P = [[7, 0], [2, 9], [6, 9], [1, 18], [11, 6], [7, 6], [11, 0]].map(([x, y]) => [ox + x, oy + y]);
  const inPoly = (x, y) => { let c = false; for (let i = 0, j = P.length - 1; i < P.length; j = i++) { const [xi, yi] = P[i], [xj, yj] = P[j]; if ((yi > y) !== (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi) c = !c; } return c; };
  S.paint((x, y) => (inPoly(x, y) ? [255, 248, 170, 1] : null));
}

const SPR = [], SPR2 = [];                         // SPR2: the same icons at twice the size. [name, w, h, ox, oy, px] (ox/oy: where the sprite's 0,0 sits from the anchor)
// prune: drop lit pixels with no lit neighbor above, below, left or right (a crescent's tip hanging on by a corner).
function add(name, w, h, draw, prune) {
  const S = sprite(w, h); draw(S); const px = S.out();
  if (prune) {
    const on = (x, y) => x >= 0 && y >= 0 && x < w && y < h && px[y * w + x][3] > 0;
    const drop = px.map((_, i) => { const x = i % w, y = Math.floor(i / w); return on(x, y) && !on(x - 1, y) && !on(x + 1, y) && !on(x, y - 1) && !on(x, y + 1); });
    drop.forEach((d, i) => { if (d) px[i] = [0, 0, 0, 0]; });
  }
  if (Z === 2) { SPR2.push([name, w, h, -2 * Math.floor(w / 4), -2 * Math.floor(h / 4), px]); return; }
  SPR.push([name, w, h, -Math.floor(w / 2), -Math.floor(h / 2), px]);
  Z = 2; add(name, 2 * w, 2 * h, draw, prune); Z = 1;
}
const SUN_FRAMES = 6;
for (let f = 0; f < SUN_FRAMES; f++) add(`SUN${f}`, 40, 40, (S) => sun(S, 20, 20, 9, (f / SUN_FRAMES) * (Math.PI / 4)));
for (let f = 0; f < SUN_FRAMES; f++) add(`SUNS${f}`, 30, 30, (S) => sun(S, 15, 15, 6.5, (f / SUN_FRAMES) * (Math.PI / 4)));
// 8 phases: new, waxing crescent, first quarter, waxing gibbous, full, waning gibbous, last quarter, waning crescent
// (crescents a bit fatter than 1/8 so they read on the panel).
const PHASE = [0, 0.16, 0.25, 0.34, 0.5, 0.66, 0.75, 0.84];   // gibbous at 0.34: a clear dark bite, so it never reads as full
PHASE.forEach((p, i) => add(`MOON${i}`, 24, 24, (S) => moon(S, 12, 12, 10.5, p), p > 0));
PHASE.forEach((p, i) => add(`MOONS${i}`, 18, 18, (S) => moon(S, 9, 9, 7.5, p), p > 0));
add('CLOUD_L', 38, 26, (S) => cloud(S, 16, 14, 1, 0xF8FAFF, 0xA8B2C6));
add('CLOUD_M', 38, 26, (S) => cloud(S, 16, 14, 1, 0xC6CCD8, 0x7C8498));
add('CLOUD_D', 38, 26, (S) => cloud(S, 16, 14, 1, 0x8C92A4, 0x4A5064));
add('CLOUD_B', 30, 21, (S) => cloud(S, 13, 11, 0.78, 0xA4AAB8, 0x6E7486));
add('BOLT', 16, 22, (S) => bolt(S, 2, 2));
// Forecast icons (column 25 px wide): sun, partly, cloudy, fog, rain, snow, storm (particles added on the card).
const MINI = [
  (S) => sun(S, 12, 9, 4.2, 0.2),
  (S) => { sun(S, 9, 6, 3.4, 0.2); cloud(S, 11, 10, 0.5, 0xF8FAFF, 0xA8B2C6); },
  (S) => { cloud(S, 8, 6, 0.42, 0xA4AAB8, 0x6E7486); cloud(S, 11, 10, 0.5, 0xF8FAFF, 0xA8B2C6); },
  (S) => { cloud(S, 10, 6, 0.5, 0xC6CCD8, 0x7C8498); },
  (S) => { cloud(S, 10, 6, 0.5, 0xC6CCD8, 0x7C8498); },
  (S) => { cloud(S, 10, 6, 0.5, 0xF8FAFF, 0xA8B2C6); },
  (S) => { cloud(S, 10, 6, 0.5, 0x8C92A4, 0x4A5064); },
  (S) => moon(S, 12, 9, 7, 0.5),                   // 7, 8: night hours (hourly screen): full moon when clear, moon behind a cloud
  (S) => { moon(S, 7, 6, 5.5, 0.5); cloud(S, 11, 10, 0.5, 0xF8FAFF, 0xA8B2C6); },
];
MINI.forEach((d, i) => add(`MINI${i}`, 24, 18, d));
// The sun of the 5 days, its rays turning (one column is 26 px wide).
for (let f = 0; f < SUN_FRAMES; f++) add(`SUNM${f}`, 22, 22, (S) => sun(S, 11, 11, 4.8, (f / SUN_FRAMES) * (Math.PI / 4), 0.64));

// ---- header ----
// Palette form (2026-12-11, saves ~60 KB of flash): every distinct (alpha, RGB565) of all sprites goes in WX_PAL (3 bytes
// each, entry 0 = transparent), and each pixel is one byte: its palette index. Same pixels as before, lossless.
const pal = [[0, 0]], palIx = new Map([['0,0', 0]]);
const quant = ([r, g, b, a]) => { const A = Math.round(a * 255); return [A, A ? ((Math.round(r) >> 3) << 11) | ((Math.round(g) >> 2) << 5) | (Math.round(b) >> 3) : 0]; };
for (const [, , , , , px] of SPR) for (const p of px) { const [A, c] = quant(p), k = A + ',' + c; if (!palIx.has(k)) { palIx.set(k, pal.length); pal.push([A, c]); } }
if (pal.length > 256) throw new Error(`weather icons use ${pal.length} colors; the palette holds 256`);
let h = `// Generated by tools/make-wxicons.mjs - do not edit. Weather icon sprites: one palette index per pixel; WX_PAL holds
// alpha, then RGB565 (hi, lo) per entry (entry 0 = transparent).
#pragma once
#include <stdint.h>
struct WxSprite { uint8_t w, h; int8_t ox, oy; const uint8_t *px; };
static const uint8_t WX_PAL[] = {${pal.map(([A, c], i) => (i % 8 === 0 ? '\n  ' : '') + `${A},${c >> 8},${c & 255},`).join('')}
};
`;
let bytes = pal.length * 3;
for (const [name, w, hh, , , px] of SPR) {
  let s = '';
  px.forEach((p, i) => { const [A, c] = quant(p); s += (i % 24 === 0 ? '\n  ' : '') + palIx.get(A + ',' + c) + ','; });
  bytes += px.length;
  h += `static const uint8_t WX_${name}_PX[] = {${s}\n};\n`;
}
h += `static const WxSprite WX_SPR[] = {\n${SPR.map(([n, w, hh, ox, oy]) => `  {${w}, ${hh}, ${ox}, ${oy}, WX_${n}_PX},   // ${n}`).join('\n')}\n};\n`;
h += `enum { ${SPR.map(([n], i) => `WXS_${n} = ${i}`).join(', ')} };\n`;
fs.writeFileSync(path.join(root, 'firmware/pocket_jumbotron/wx_icons.h'), h);
console.log(`wx_icons.h: ${SPR.length} sprites, ${(bytes / 1024).toFixed(1)} KB`);

// ---- header for walls of 256x128 LEDs (fine.h): full colors, each pixel is a number in WX_PAL2, 0 = transparent ----
// (RGB565 rounds red and blue in bigger steps than green, which showed as faint rainbows in the gray clouds.)
{
  const pal2 = [0], ix2 = new Map();
  const col2 = (p) => { if (!p[3]) return 0; const c = [0, 1, 2].reduce((v, i) => v << 8 | Math.max(0, Math.min(255, Math.round(p[i]))), 0);
    if (!ix2.has(c)) { ix2.set(c, pal2.length); pal2.push(c); } return ix2.get(c); };
  let h2 = `// Generated by tools/make-wxicons.mjs - do not edit. The weather icons at twice the size, same order as WX_SPR
// (wx_icons.h), for walls of 256x128 LEDs (fine.h). Per pixel the number of its color in WX_PAL2, 0 = transparent.
#pragma once
#include <stdint.h>
struct WxSprite2 { uint8_t w, h; int8_t ox, oy; const uint16_t *px; };
`, bytes2 = 0;
  for (const [name, , , , , px] of SPR2) {
    h2 += `static const uint16_t WX2_${name}[] = {${px.map((p, i) => (i % 24 === 0 ? '\n  ' : '') + col2(p) + ',').join('')}\n};\n`;
    bytes2 += px.length * 2;
  }
  h2 += `static const WxSprite2 WX_SPR2[] = {\n${SPR2.map(([n, w, hh, ox, oy]) => `  {${w}, ${hh}, ${ox}, ${oy}, WX2_${n}},`).join('\n')}\n};\n`;
  // The forecast icons at 1.5 times, for the five columns of the fuller screens (xfull.ino), same order as MINI.
  Z = 1.5;
  h2 += `static const WxSprite2 WX_MID[] = {\n${MINI.map((d, i) => { const S = sprite(36, 27); d(S); const px = S.out(); bytes2 += px.length * 2;
    return `  {36, 27, -18, -13, (const uint16_t[]){${px.map((p) => col2(p) + ',').join('')}}},`; }).join('\n')}\n};\n`;
  Z = 1;
  if (pal2.length > 65535) throw new Error('too many colors in wx_icons2.h');
  h2 += `static const uint32_t WX_PAL2[] = {${pal2.map((c, i) => (i % 16 === 0 ? '\n  ' : '') + c + ',').join('')}\n};\n`;
  bytes2 += pal2.length * 4;
  fs.writeFileSync(path.join(root, 'firmware/pocket_jumbotron/wx_icons2.h'), h2);
  console.log(`wx_icons2.h: ${SPR2.length} sprites, ${(bytes2 / 1024).toFixed(1)} KB`);
}

// ---- the same sprites for the page preview: one PNG sheet as a data URL (web/wxicons.js, inlined by build-web) ----
{
  const sharp = (await import('sharp')).default;
  const SW = 256, spr = {};
  let x = 0, y = 0, rowH = 0;
  for (const [name, w, hh, ox, oy] of SPR) { if (x + w > SW) { x = 0; y += rowH; rowH = 0; } spr[name] = [x, y, w, hh, ox, oy]; x += w; rowH = Math.max(rowH, hh); }
  const SH = y + rowH, raw = Buffer.alloc(SW * SH * 4);
  for (const [name, w, hh, , , px] of SPR) {
    const [x0, y0] = spr[name];
    px.forEach(([r, g, b, al], i) => { const o = ((y0 + Math.floor(i / w)) * SW + x0 + (i % w)) * 4; raw[o] = r; raw[o + 1] = g; raw[o + 2] = b; raw[o + 3] = Math.round(al * 255); });
  }
  const png = await sharp(raw, { raw: { width: SW, height: SH, channels: 4 } }).png({ compressionLevel: 9 }).toBuffer();
  fs.writeFileSync(path.join(root, 'web/wxicons.js'), `// Generated by tools/make-wxicons.mjs - do not edit. Weather icon sprites for the page preview (same as the card).
window.WXI = { spr: ${JSON.stringify(spr)}, img: new Image() };
WXI.img.src = 'data:image/png;base64,${png.toString('base64')}';
`);
  console.log(`web/wxicons.js: ${(png.length / 1024).toFixed(1)} KB PNG`);
}

// ---- preview: each sprite over a dark panel background, scaled 6x ----
const out = process.argv[2];
if (out) {
  const sharp = (await import('sharp')).default;
  const SC = 6, cols = 6, cell = 42, rows = Math.ceil(SPR.length / cols);
  const PW = cols * cell, PH = rows * cell, img = Buffer.alloc(PW * SC * PH * SC * 3);
  const bg = [8, 8, 14];
  const buf = new Array(PW * PH).fill(0).map(() => [...bg]);
  SPR.forEach(([, w, hh, , , px], k) => {
    const x0 = (k % cols) * cell + Math.floor((cell - w) / 2), y0 = Math.floor(k / cols) * cell + Math.floor((cell - hh) / 2);
    px.forEach(([r, g, b, a], i) => { const x = x0 + (i % w), y = y0 + Math.floor(i / w), o = buf[y * PW + x]; buf[y * PW + x] = [o[0] + (r - o[0]) * a, o[1] + (g - o[1]) * a, o[2] + (b - o[2]) * a]; });
  });
  for (let y = 0; y < PH; y++) for (let x = 0; x < PW; x++) for (let j = 0; j < SC - 1; j++) for (let i = 0; i < SC - 1; i++) {
    const o = ((y * SC + j) * PW * SC + x * SC + i) * 3; const c = buf[y * PW + x];
    img[o] = c[0]; img[o + 1] = c[1]; img[o + 2] = c[2];
  }
  await sharp(img, { raw: { width: PW * SC, height: PH * SC, channels: 3 } }).png().toFile(out);
  console.log('preview:', out);
}
