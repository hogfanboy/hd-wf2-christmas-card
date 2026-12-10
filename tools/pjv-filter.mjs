// Re-filter an existing .pjv (e.g. one made by the phone) to try noise settings.
// Usage: node tools/pjv-filter.mjs in.pjv out.pjv [--stab=8] [--blur=0] [--tavg=0] [--frames=N]
//   stab  steady background: a pixel that moved <= stab (all channels) keeps last frame's value, up to 3x stab blends in
//   blur  0..1 mix of a 3x3 smoothing into every pixel BEFORE the temporal filter (soft, kills VHS dots; loses detail)
//   tavg  1 = average each pixel with the previous and next frame where they all agree within 3x stab (static areas only)
//   dark  N: colour noise in dark areas (red/green speckle on black cloth): pixels darker than N lose their colour,
//         fully grey at luma 8, full colour from luma N (skin and bright colours untouched). 0 = off
//   label  A-F: burn that letter into the top-left corner for the first 2 s (so a viewer can tell versions apart)
//   frames  keep only the first N frames
// Compare by flicker: node tools/video-flicker.mjs f.pjv pjv
import fs from 'node:fs';
const a = process.argv.slice(2), opt = (k, d) => +((a.find(x => x.startsWith(`--${k}=`)) || `--${k}=${d}`).split('=')[1]);
const [inp, out] = a.filter(x => !x.startsWith('--'));
const label = (a.find(x => x.startsWith('--label=')) || '').split('=')[1] || '';
const stab = opt('stab', 8), blur = opt('blur', 0), tavg = opt('tavg', 0), keep = opt('frames', 1e9);
const src = fs.readFileSync(inp), W = 128, H = 64, FB = W * H * 3;
const n = Math.min(keep, src.readUInt32LE(12)); let frames = [];
for (let i = 0; i < n; i++) frames.push(Float32Array.from(src.subarray(16 + i * FB, 16 + (i + 1) * FB)));
if (blur > 0) frames = frames.map(f => {
  const o = new Float32Array(f.length);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) for (let c = 0; c < 3; c++) {
    let s = 0, w = 0;
    for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) {
      const yy = y + dy, xx = x + dx; if (yy < 0 || yy >= H || xx < 0 || xx >= W) continue;
      const wt = (dx ? 1 : 2) * (dy ? 1 : 2); s += f[(yy * W + xx) * 3 + c] * wt; w += wt;
    }
    const q = (y * W + x) * 3 + c; o[q] = f[q] + blur * (s / w - f[q]);
  }
  return o;
});
if (tavg) frames = frames.map((f, i) => {
  if (!i || i === n - 1) return f;
  const p = frames[i - 1], q = frames[i + 1], o = Float32Array.from(f);
  for (let k = 0; k < f.length; k += 3) {
    const d = Math.max(...[0, 1, 2].map(c => Math.max(Math.abs(f[k + c] - p[k + c]), Math.abs(f[k + c] - q[k + c]))));
    if (d < 3 * stab) for (let c = 0; c < 3; c++) o[k + c] = (p[k + c] + 2 * f[k + c] + q[k + c]) / 4;
  }
  return o;
});
const res = frames.map(f => Uint8Array.from(f, v => Math.round(v)));
for (let i = 1; i < n; i++) {
  const p = res[i - 1], b = res[i];
  for (let q = 0; q < b.length; q += 3) {
    const d = Math.max(Math.abs(b[q] - p[q]), Math.abs(b[q + 1] - p[q + 1]), Math.abs(b[q + 2] - p[q + 2]));
    if (stab <= 0 || d >= 3 * stab) continue;
    const k = d <= stab ? 0 : (d - stab) / (2 * stab);
    for (let c = 0; c < 3; c++) b[q + c] = Math.round(p[q + c] + (b[q + c] - p[q + c]) * k);
  }
}
const dark = opt('dark', 0);
if (dark > 0) for (const f of res) for (let q = 0; q < f.length; q += 3) {
  const g = 0.299 * f[q] + 0.587 * f[q + 1] + 0.114 * f[q + 2];
  if (g >= dark) continue;
  const k = Math.max(0, (g - 8) / (dark - 8));
  for (let c = 0; c < 3; c++) f[q + c] = Math.round(g + (f[q + c] - g) * k);
}
const G = { A: ['01110','10001','10001','11111','10001','10001','10001'], B: ['11110','10001','10001','11110','10001','10001','11110'],
  C: ['01111','10000','10000','10000','10000','10000','01111'], D: ['11110','10001','10001','10001','10001','10001','11110'],
  G: ['01111','10000','10000','10011','10001','10001','01111'], E: ['11111','10000','10000','11110','10000','10000','11111'], F: ['11111','10000','10000','11110','10000','10000','10000'] };
if (label && G[label]) for (let i = 0; i < Math.min(n, 48); i++) {          // 2x scaled glyph, white on a black box
  for (let y = 0; y < 18; y++) for (let x = 0; x < 14; x++) {
    const on = x >= 2 && x < 12 && y >= 2 && y < 16 && G[label][(y - 2) >> 1][(x - 2) >> 1] === '1', q = ((y + 1) * W + x + 1) * 3;
    res[i][q] = res[i][q + 1] = res[i][q + 2] = on ? 255 : 0;
  }
}
const h = Buffer.from(src.subarray(0, 16)); h.writeUInt32LE(n, 12);
fs.writeFileSync(out, Buffer.concat([h, ...res.map(f => Buffer.from(f))]));
console.log(`filtered ${n} frames: stab ${stab}, blur ${blur}, tavg ${tavg}`);
