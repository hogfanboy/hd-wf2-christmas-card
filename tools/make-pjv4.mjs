// Long H.264 video for the Waveshare board (.pjv "PJV4", streamed from the SD card), made on a PC with ffmpeg and the
// page's own encoder code (the PJV4 part of web/convert.js + web/pjh264.wasm), so it's the same file the phone makes.
//   node tools/make-pjv4.mjs <in.mp4> <out.pjv> [--start=S] [--len=S] [--fit=fill|fit] [--qp=20 (16 with --x1)] [--x1] [--wall] [--mute]
// Needs ffmpeg on PATH. Frames: 24 fps, 128x64 (area-averaged), fill crops to the screen, fit adds black bars.
// Sound: 24 kHz mono, lifted like the page does (peak to 90%, at most 4x). Upload: tools/upload-to-card.mjs or
// curl -H "X-Name: movie.pjv" -H "X-Size: <bytes>" --data-binary @out.pjv http://<ip>/api/put (after /api/clear).
import { spawn, spawnSync } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.join(path.dirname(fileURLToPath(import.meta.url)), '..');
const args = process.argv.slice(2);
const opt = (k, d) => { const a = args.find(a => a === `--${k}` || a.startsWith(`--${k}=`)); return a ? (a.includes('=') ? a.split('=')[1] : true) : d; };
const [inp, out] = args.filter(a => !a.startsWith('--'));
if (!inp || !out) { console.error('usage: node tools/make-pjv4.mjs in.mp4 out.pjv [--start=S] [--len=S] [--fit=fill|fit] [--qp=20] [--x1] [--wall] [--mute]'); process.exit(1); }
const start = +opt('start', 0), len = +opt('len', 0), fit = opt('fit', 'fill'), x2 = !opt('x1', false), qp = +opt('qp', x2 ? 20 : 16), mute = !!opt('mute', false);
const wall = !!opt('wall', false), PW = wall ? 256 : 128, PH = PW / 2;   // --wall: every picture 256x128, for a wall of that many LEDs

// The PJV4 section of the page's converter, run here as is.
const src = fs.readFileSync(path.join(root, 'web/convert.js'), 'utf8');
const sec = src.slice(src.indexOf('// ==== PJV4 begin'), src.indexOf('// ==== PJV4 end'));
const { Pjv4Writer, PJV4_RATE, PJV4_FPS } = new Function(sec + '\nreturn { Pjv4Writer, PJV4_RATE, PJV4_FPS };')();
const enc = (await WebAssembly.instantiate(fs.readFileSync(path.join(root, 'web/pjh264.wasm')))).instance.exports;

const cut = [...(start ? ['-ss', String(start)] : []), '-i', inp, ...(len ? ['-t', String(len)] : [])];
// ---- sound first (small: 48 KB a second as 16-bit) ----
let audio = null;
if (!mute) {
  const a = spawnSync('ffmpeg', ['-v', 'error', ...cut, '-vn', '-ac', '1', '-ar', String(PJV4_RATE), '-f', 's16le', '-'], { maxBuffer: 1 << 30 });
  if (a.status === 0 && a.stdout.length > 1000) {
    const pcm = new Int16Array(a.stdout.buffer, a.stdout.byteOffset, a.stdout.length >> 1);
    let peak = 0; for (let i = 0; i < pcm.length; i++) { const v = Math.abs(pcm[i]); if (v > peak) peak = v; }
    const g = peak > 100 ? Math.min(4, 0.9 * 32767 / peak) : 1;
    audio = { n: pcm.length, at: i => Math.max(-32767, Math.min(32767, Math.round(pcm[i] * g))) };
    console.log(`sound: ${(pcm.length / PJV4_RATE).toFixed(1)} s, gain ${g.toFixed(2)}`);
  } else console.log('no sound track');
}
// ---- pictures, one at a time ----
const vf = fit === 'fit' ? `scale=${PW}:${PH}:force_original_aspect_ratio=decrease:flags=area,pad=${PW}:${PH}:(ow-iw)/2:(oh-ih)/2`
  : `scale=${PW}:${PH}:force_original_aspect_ratio=increase:flags=area,crop=${PW}:${PH}`;
const ff = spawn('ffmpeg', ['-v', 'error', ...cut, '-an', '-vf', `fps=${PJV4_FPS},${vf}`, '-pix_fmt', 'rgba', '-f', 'rawvideo', '-']);
const wr = new Pjv4Writer(enc, { x2, qp, pack: parts => Buffer.concat(parts) });
const FB = PW * PH * 4, t0 = Date.now();
let pend = Buffer.alloc(0);
for await (const d of ff.stdout) {
  pend = pend.length ? Buffer.concat([pend, d]) : d;
  while (pend.length >= FB) {
    wr.add(new Uint8Array(pend.subarray(0, FB)));
    pend = pend.subarray(FB);
    if (wr.frames % 1440 === 0) console.log(`${wr.frames / PJV4_FPS / 60} min, ${(wr.bytes / 1048576).toFixed(1)} MB of pictures`);
  }
}
if (!wr.frames) { console.error('no frames read'); process.exit(1); }
if (audio) audio.n = Math.min(audio.n, Math.round(wr.frames * PJV4_RATE / PJV4_FPS));
const parts = wr.finish(audio);
fs.writeFileSync(out, Buffer.concat(parts.map(p => Buffer.from(p.buffer, p.byteOffset, p.byteLength))));
const size = fs.statSync(out).size, secs = wr.frames / PJV4_FPS;
console.log(`${out}: ${wr.frames} frames (${(secs / 60).toFixed(1)} min), ${wr.chunks.length} chunks, ${(size / 1048576).toFixed(1)} MB `
  + `(${Math.round(wr.bytes / secs / 1024)} KB/s pictures${audio ? ', 12 KB/s sound' : ''}), ${((Date.now() - t0) / 1000).toFixed(0)} s`);
