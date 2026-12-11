// H.264 test videos for the Waveshare board (.pjv "PJV3"), made from a raw .pjv (PJV1/PJV2) so both start from the
// exact same 128x64 frames. Needs ffmpeg (libx264) on PATH.
//   node tools/make-h264.mjs <in.pjv> <out.pjv> [--qp=22] [--x2] [--gop=48] [--label=B] [--raw] [--audio=<any audio file>]
// --qp     constant quantizer (lower = better, bigger). --x2: encode at 256x128 (each pixel doubled) so the decoder's
//          half-size colour planes are one per panel pixel (no 4:2:0 colour smear); the board averages luma back down.
// --fast   cheaper to decode: 1 reference frame, no deblocking filter (decoder speed test).
// --label  burns a letter into the top-left corner (blind A/B tests). --raw writes a labelled raw PJV2 instead.
// --from=F --frames=N  use only frames F..F+N-1 (short A/B clips fit the video store together).
// --audio  appends a 24 kHz mono sound track (AUD1), cut to the clip length (only to test decoding with sound on).
// PJV3 = "PJV3", u16 w, u16 h, u16 frame ms, u16 0, u32 frames, u32 stream bytes, Annex-B stream, [AUD1 ...].
// Colour: I420, full-range BT.601 (the board converts back with the same matrix, player.ino yuvToCanvas).
import { spawnSync } from 'node:child_process';
import fs from 'node:fs';

const W = 128, H = 64;
const args = process.argv.slice(2);
const opt = (k, d) => { const a = args.find(a => a === `--${k}` || a.startsWith(`--${k}=`)); return a ? (a.includes('=') ? a.split('=')[1] : true) : d; };
const [inp, out] = args.filter(a => !a.startsWith('--'));
if (!inp || !out) { console.error('usage: node make-h264.mjs in.pjv out.pjv [--qp=22] [--x2] [--gop=48] [--label=B] [--raw] [--from=0 --frames=N] [--audio=f]'); process.exit(1); }
const fast = !!opt('fast', false), from = +opt('from', 0), take = +opt('frames', 0), qp = +opt('qp', 22), x2 = !!opt('x2', false), gop = +opt('gop', 48), label = opt('label', ''), raw = !!opt('raw', false), audio = opt('audio', '');

// ---- read the raw .pjv ----
const b = fs.readFileSync(inp);
const magic = b.toString('latin1', 0, 4);
if (magic !== 'PJV1' && magic !== 'PJV2') { console.error('input must be PJV1/PJV2'); process.exit(1); }
const delay = b.readUInt16LE(8), all = b.readUInt32LE(12), bpp = magic === 'PJV2' ? 2 : 3;
const n = Math.max(1, Math.min(all - from, take || all));
const frames = [];
for (let i = 0; i < n; i++) {
  const f = new Uint8Array(W * H * 3), o = 16 + (from + i) * W * H * bpp;
  for (let q = 0; q < W * H; q++) {
    if (bpp === 3) { f[q * 3] = b[o + q * 3]; f[q * 3 + 1] = b[o + q * 3 + 1]; f[q * 3 + 2] = b[o + q * 3 + 2]; }
    else { const v = b[o + q * 2] | b[o + q * 2 + 1] << 8, R = v >> 11, G = (v >> 5) & 63, B = v & 31; f[q * 3] = R << 3 | R >> 2; f[q * 3 + 1] = G << 2 | G >> 4; f[q * 3 + 2] = B << 3 | B >> 2; }
  }
  frames.push(f);
}

// ---- corner letter (5x7, white on a black box) ----
const FONT = { A: ['01110', '10001', '10001', '11111', '10001', '10001', '10001'], B: ['11110', '10001', '10001', '11110', '10001', '10001', '11110'],
  C: ['01110', '10001', '10000', '10000', '10000', '10001', '01110'], D: ['11110', '10001', '10001', '10001', '10001', '10001', '11110'],
  E: ['11111', '10000', '10000', '11110', '10000', '10000', '11111'], F: ['11111', '10000', '10000', '11110', '10000', '10000', '10000'],
  G: ['01110', '10001', '10000', '10111', '10001', '10001', '01111'], H: ['10001', '10001', '10001', '11111', '10001', '10001', '10001'] };
if (label) for (const f of frames) {
  for (let y = 0; y < 9; y++) for (let x = 0; x < 7; x++) f.fill(0, (y * W + x) * 3, (y * W + x) * 3 + 3);
  FONT[label].forEach((row, y) => [...row].forEach((c, x) => { if (c === '1') f.fill(255, ((y + 1) * W + x + 1) * 3, ((y + 1) * W + x + 1) * 3 + 3); }));
}

// ---- optional sound ----
let aud = null;
if (audio) {
  const r = spawnSync('ffmpeg', ['-v', 'error', '-i', audio, '-t', String(n * delay / 1000), '-ac', '1', '-ar', '24000', '-f', 's16le', '-'], { maxBuffer: 1 << 28 });
  if (r.status) { console.error(String(r.stderr)); process.exit(1); }
  aud = r.stdout;
}
const audPart = () => { if (!aud) return []; const h = Buffer.alloc(12); h.write('AUD1'); h.writeUInt32LE(aud.length / 2, 4); h.writeUInt32LE(24000, 8); return [h, aud]; };

if (raw) {                                   // labelled raw PJV2 (what the phone sends today)
  const h = Buffer.alloc(16); h.write('PJV2'); h.writeUInt16LE(W, 4); h.writeUInt16LE(H, 6); h.writeUInt16LE(delay, 8); h.writeUInt32LE(n, 12);
  const parts = [h];
  for (const f of frames) {
    const o = Buffer.alloc(W * H * 2);
    for (let q = 0; q < W * H; q++) o.writeUInt16LE((Math.round(f[q * 3] * 31 / 255) << 11) | (Math.round(f[q * 3 + 1] * 63 / 255) << 5) | Math.round(f[q * 3 + 2] * 31 / 255), q * 2);
    parts.push(o);
  }
  const bytes = Buffer.concat([...parts, ...audPart()]);
  fs.writeFileSync(out, bytes);
  console.log(`raw565 ${label}: ${n} frames, ${(bytes.length / 1024).toFixed(0)} KB -> ${out}`);
  process.exit(0);
}

// ---- RGB -> I420 (full-range BT.601), chroma = average of each 2x2 block ----
const EW = x2 ? 2 * W : W, EH = x2 ? 2 * H : H;
const clip = v => v < 0 ? 0 : v > 255 ? 255 : Math.round(v);
const yuv = Buffer.alloc(n * EW * EH * 3 / 2);
frames.forEach((f, i) => {
  const base = i * EW * EH * 3 / 2, Yp = base, Up = base + EW * EH, Vp = Up + EW * EH / 4;
  const Y = (x, y) => { const q = (y * W + x) * 3; return 0.299 * f[q] + 0.587 * f[q + 1] + 0.114 * f[q + 2]; };
  const U = q => -0.168736 * f[q] - 0.331264 * f[q + 1] + 0.5 * f[q + 2] + 128;
  const V = q => 0.5 * f[q] - 0.418688 * f[q + 1] - 0.081312 * f[q + 2] + 128;
  for (let y = 0; y < EH; y++) for (let x = 0; x < EW; x++) yuv[Yp + y * EW + x] = clip(Y(x2 ? x >> 1 : x, x2 ? y >> 1 : y));
  for (let y = 0; y < EH / 2; y++) for (let x = 0; x < EW / 2; x++) {
    let u = 0, v = 0;
    if (x2) { const q = (y * W + x) * 3; u = U(q); v = V(q); }
    else { for (const [dx, dy] of [[0, 0], [1, 0], [0, 1], [1, 1]]) { const q = ((2 * y + dy) * W + 2 * x + dx) * 3; u += U(q) / 4; v += V(q) / 4; } }
    yuv[Up + y * EW / 2 + x] = clip(u); yuv[Vp + y * EW / 2 + x] = clip(v);
  }
});
const t0 = Date.now();
const r = spawnSync('ffmpeg', ['-v', 'error', '-f', 'rawvideo', '-pix_fmt', 'yuvj420p', '-s', `${EW}x${EH}`, '-r', String(1000 / delay), '-i', '-',
  '-c:v', 'libx264', '-profile:v', 'baseline', '-qp', String(qp), '-g', String(gop), '-keyint_min', String(gop), '-sc_threshold', '0', '-bf', '0',
  '-x264-params', 'slices=1:aud=0:repeat-headers=1' + (fast ? ':ref=1:no-deblock=1' : ''), '-color_range', 'pc', '-f', 'h264', '-'], { input: yuv, maxBuffer: 1 << 28 });
if (r.status) { console.error(String(r.stderr)); process.exit(1); }
const strm = r.stdout;
const h = Buffer.alloc(20); h.write('PJV3'); h.writeUInt16LE(EW, 4); h.writeUInt16LE(EH, 6); h.writeUInt16LE(delay, 8); h.writeUInt32LE(n, 12); h.writeUInt32LE(strm.length, 16);
const bytes = Buffer.concat([h, strm, ...audPart()]);
fs.writeFileSync(out, bytes);
console.log(`h264 ${x2 ? '2x ' : ''}${fast ? 'fast ' : ''}qp${qp} ${label}: ${n} frames, ${(bytes.length / 1024).toFixed(0)} KB (raw565 ${(n * W * H * 2 / 1024).toFixed(0)} KB), encode ${Date.now() - t0} ms -> ${out}`);
