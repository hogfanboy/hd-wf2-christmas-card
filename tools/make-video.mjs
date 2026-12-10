// Video -> 128x64 for the Pocket Jumbotron. Needs ffmpeg on PATH.
//   node tools/make-video.mjs <in.mp4> <out> [--mode=pjv|pjm|gif] [--fps=24] [--start=0] [--len=10] [--fit=cover|contain]
//        [--sharp=0.3] [--floor=0] [--sim=sheet.png]
// mode pjv (default, Waveshare): raw RGB888 frames, no codec. The frame is decoded at 4x the screen size
//   (512x256), then averaged down 4x4 in LINEAR light (a plain sRGB average darkens/greys detail), then optionally
//   sharpened a little (LED pixels look soft otherwise). No palette, no JPEG, so nothing flickers from frame to frame.
// mode pjm / gif: what the phone app does today (320 px intermediate, browser-style smoothing, 12 fps default,
//   per-frame JPEG q92 or per-frame 254-color palette) for A/B comparison on the same panel.
import { spawnSync } from 'node:child_process';
import fs from 'node:fs';
import sharp from 'sharp';
import jpeg from 'jpeg-js';
import { encodeFrames } from './gif-encode.mjs';

const W = 128, H = 64, SS = 4;
const args = process.argv.slice(2);
const opt = (k, d) => (args.find(a => a.startsWith(`--${k}=`)) || `--${k}=${d}`).split('=')[1];
const [inp, out] = args.filter(a => !a.startsWith('--'));
const mode = opt('mode', 'pjv'), start = +opt('start', 0), len = +opt('len', 10), fit = opt('fit', 'cover');
const fps = +opt('fps', mode === 'pjv' ? 24 : 12), sharp_ = +opt('sharp', 0.15), stab = +opt('stab', 8), floor = +opt('floor', 0), sim = opt('sim', '');
if (!inp || !out) { console.error('usage: node make-video.mjs in.mp4 out.pjv [--mode= --fps= --start= --len= --fit= --sharp= --floor=]'); process.exit(1); }

// ffmpeg: fixed-fps raw RGB at the intermediate size, aspect handled here (cover = crop, contain = black bars).
const [iw, ih] = mode === 'pjv' ? [W * SS, H * SS] : [320, 160];
const vf = fit === 'cover'
  ? `fps=${fps},scale=${iw}:${ih}:force_original_aspect_ratio=increase:flags=lanczos,crop=${iw}:${ih}`
  : `fps=${fps},scale=${iw}:${ih}:force_original_aspect_ratio=decrease:flags=lanczos,pad=${iw}:${ih}:(ow-iw)/2:(oh-ih)/2:black`;
const r = spawnSync('ffmpeg', ['-v', 'error', '-ss', String(start), '-t', String(len), '-i', inp, '-vf', vf, '-pix_fmt', 'rgb24', '-f', 'rawvideo', '-'],
  { maxBuffer: 1 << 30 });
if (r.status) { console.error(String(r.stderr)); process.exit(1); }
const fsz = iw * ih * 3, n = Math.floor(r.stdout.length / fsz), delay = Math.round(1000 / fps);

// sRGB <-> linear
const toLin = new Float32Array(256).map((_, i) => { const c = i / 255; return c <= 0.04045 ? c / 12.92 : ((c + 0.055) / 1.055) ** 2.4; });
const fromLin = v => { v = Math.min(1, Math.max(0, v)); return 255 * (v <= 0.0031308 ? v * 12.92 : 1.055 * v ** (1 / 2.4) - 0.055); };

function toScreen(src) {                       // intermediate -> 128x64 RGB888 (Uint8)
  const o = new Uint8Array(W * H * 3);
  if (mode === 'pjv') {
    const lin = new Float32Array(W * H * 3), k = 1 / (SS * SS);
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) for (let c = 0; c < 3; c++) {
      let s = 0;
      for (let dy = 0; dy < SS; dy++) for (let dx = 0; dx < SS; dx++) s += toLin[src[((y * SS + dy) * iw + x * SS + dx) * 3 + c]];
      lin[(y * W + x) * 3 + c] = s * k;
    }
    if (sharp_ > 0) {                           // unsharp in linear light: v + a * (v - blur3x3(v))
      const b = new Float32Array(lin.length);
      for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) for (let c = 0; c < 3; c++) {
        let s = 0, w = 0;
        for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) {
          const yy = y + dy, xx = x + dx; if (yy < 0 || yy >= H || xx < 0 || xx >= W) continue;
          const wt = (dx ? 1 : 2) * (dy ? 1 : 2); s += lin[(yy * W + xx) * 3 + c] * wt; w += wt;
        }
        b[(y * W + x) * 3 + c] = s / w;
      }
      for (let i = 0; i < lin.length; i++) lin[i] += sharp_ * (lin[i] - b[i]);
    }
    for (let i = 0; i < o.length; i++) o[i] = Math.round(fromLin(lin[i]));
  } else {                                      // like the app: canvas 'high' smoothing from 320 px, i.e. a bilinear-ish resize
    return null;
  }
  return o;
}
let frames = [];
if (mode === 'pjv') {
  for (let i = 0; i < n; i++) frames.push(toScreen(r.stdout.subarray(i * fsz, (i + 1) * fsz)));
} else {
  for (let i = 0; i < n; i++) {
    const rgba = await sharp(Buffer.from(r.stdout.subarray(i * fsz, (i + 1) * fsz)), { raw: { width: iw, height: ih, channels: 3 } })
      .resize(W, H, { kernel: 'cubic' }).ensureAlpha().raw().toBuffer();
    frames.push(rgba);
  }
}
if (stab && mode === 'pjv') stabilise(frames, stab);
if (floor) for (const f of frames) { const s = mode === 'pjv' ? 3 : 4; for (let i = 0; i < f.length; i += s) if (f[i] < floor && f[i + 1] < floor && f[i + 2] < floor) f[i] = f[i + 1] = f[i + 2] = 0; }

let bytes;
if (mode === 'pjv') {
  const h = Buffer.alloc(16); h.write('PJV1'); h.writeUInt16LE(W, 4); h.writeUInt16LE(H, 6); h.writeUInt16LE(delay, 8); h.writeUInt32LE(n, 12);
  bytes = Buffer.concat([h, ...frames.map(f => Buffer.from(f))]);
} else if (mode === 'pjm') {
  const parts = [Buffer.from('PJM1')];
  for (const f of frames) {
    const d = Buffer.from(f);
    for (let i = 0; i < d.length; i += 4) if (d[i] < 16 && d[i + 1] < 16 && d[i + 2] < 16) d[i] = d[i + 1] = d[i + 2] = 0;
    const jpg = jpeg.encode({ data: d, width: W, height: H }, 92).data;
    const hd = Buffer.alloc(8); hd.writeUInt32LE(jpg.length, 0); hd.writeUInt16LE(delay, 4); parts.push(hd, jpg);
  }
  bytes = Buffer.concat(parts);
} else bytes = encodeFrames(frames.map(f => ({ rgba: new Uint8Array(f), delay })));
fs.writeFileSync(out, bytes);
console.log(`${mode}: ${n} frames @ ${fps} fps, ${(bytes.length / 1048576).toFixed(2)} MB -> ${out}`);

// Contact sheet (every ~1 s, 4x enlarged) so a frame can be checked without the panel.
if (sim) {
  const pick = [0, 1, 2, 3].map(k => frames[Math.min(n - 1, Math.floor(k * n / 4))]);
  const tiles = await Promise.all(pick.map(f => sharp(Buffer.from(f), { raw: { width: W, height: H, channels: mode === 'pjv' ? 3 : 4 } })
    .removeAlpha().resize(W * 3, H * 3, { kernel: 'nearest' }).png().toBuffer()));
  await sharp({ create: { width: W * 6 + 6, height: H * 6 + 6, channels: 3, background: '#222' } })
    .composite(tiles.map((t, i) => ({ input: t, left: (i % 2) * (W * 3 + 6), top: Math.floor(i / 2) * (H * 3 + 6) }))).png().toFile(sim);
}

// Steady background (same math as web/convert.js decodeVideoHq): a pixel that moved <= stab on every channel keeps
// last frame's value, up to 3x stab it blends in, more passes straight through.
function stabilise(frames, stab) {
  for (let i = 1; i < frames.length; i++) {
    const a = frames[i - 1], b = frames[i];
    for (let q = 0; q < b.length; q += 3) {
      const d = Math.max(Math.abs(b[q] - a[q]), Math.abs(b[q + 1] - a[q + 1]), Math.abs(b[q + 2] - a[q + 2]));
      if (d >= 3 * stab) continue;
      const k = d <= stab ? 0 : (d - stab) / (2 * stab);
      for (let c = 0; c < 3; c++) b[q + c] = Math.round(a[q + c] + (b[q + c] - a[q + c]) * k);
    }
  }
}
