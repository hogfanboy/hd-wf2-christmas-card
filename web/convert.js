// Picture conversion shared by the card app (web/index.html) and the pack builder (tools/pack-builder.mjs), so
// the builder previews exactly what a phone will send: any picture or video in, 128x64 frames out, then GIF or
// full color (.pjm). Needs omggif (GifReader), gifenc and the jpeg-js encoder loaded first.
const W = 128, H = 64, MAX_FRAMES = 150, STILL_MS = 10000, JPEG_Q = 92;   // jpeg-js quality 1-100
// 2 = the screen is a wall of 256x128 LEDs (/api/info wall.fine): pictures and videos are made at that size. Set by the
// app (5-card.js loadInfo) before anything is converted; the pack builder and every other screen stay at 1.
let PICX = 1;
// Two panels (/api/info wall.both): a picture or video can fill both, 256x64 or 128x128. it.both = that size, else the
// ordinary one. The card knows it by the size in the file.
const bothDims = (w, h) => (w === 256 && h === 64) || (w === 128 && h === 128);
const picDims = (it) => (it && it.both) || [W * PICX, H * PICX];

// ---------- Decoding pictures ----------
// Returns full-size frames as canvases + delays (ms). Long animations keep every Nth frame, and each kept
// frame lasts as long as the frames it stands for, so the timing stays right.
function sniffType(buf, fallback) {
  const s = (a, b) => String.fromCharCode(...buf.slice(a, b));
  if (s(0, 3) === 'GIF') return 'image/gif';
  if (s(0, 4) === 'RIFF' && s(8, 12) === 'WEBP') return 'image/webp';
  if (buf[0] === 0x89 && s(1, 4) === 'PNG') return 'image/png';
  if (s(0, 4) === 'PJM1') return 'pjm';
  if (/^PJV[1-4]$/.test(s(0, 4))) return 'pjv';
  return fallback || 'image/jpeg';
}
const imgCanvas = (img) => { const c = document.createElement('canvas'); c.width = img.width; c.height = img.height; c.getContext('2d').putImageData(img, 0, 0); return c; };
const pxCanvas = (px, it) => imgCanvas(new ImageData(px, ...picDims(it)));   // RGBA bytes of a picture that size
function keepFrames(n, delayOf, grab) {
  const step = Math.max(1, Math.ceil(n / MAX_FRAMES));
  const out = [];
  for (let i = 0; i < n; i += step) {
    let d = 0; for (let k = i; k < Math.min(n, i + step); k++) d += delayOf(k);
    out.push(grab(i, d));
  }
  return out;
}
const toCanvas = (src, w, h) => { const c = document.createElement('canvas'); c.width = w; c.height = h; c.getContext('2d').drawImage(src, 0, 0); return c; };

// Every picture goes through trimBorders: empty borders (a plain color around the art, like small text in a big
// square) are cut off so the art fills the 128x64 screen instead of being a tiny patch in the middle.
async function decode(file, it) {
  if (it) it.audio = null;
  const frames = trimBorders(await decodeRaw(file, it), it);
  if (frames.length === 1) frames[0].canvas = shrinkStill(frames[0].canvas);
  return frames;
}
// A still is kept for as long as its show item (Fill / Fit starts from it again). A phone photo at full size is 48 MB
// of memory, and phones run out after a few, so the copy kept is at most 1024 dots on its longer side (4 to 8 times the screen).
const STILL_MAX = 1024;
function shrinkStill(c) {
  const k = STILL_MAX / Math.max(c.width, c.height);
  if (k >= 1) return c;
  const s = document.createElement('canvas'); s.width = Math.max(1, Math.round(c.width * k)); s.height = Math.max(1, Math.round(c.height * k));
  const g = s.getContext('2d'); g.imageSmoothingQuality = 'high'; g.drawImage(c, 0, 0, s.width, s.height);
  c.width = c.height = 0;                        // gives the big copy's memory back now (Safari holds on to it otherwise)
  return s;
}
async function decodeRaw(file, it) {
  if (/^video\//.test(file.type) || /\.(mp4|mov|m4v|webm)$/i.test(file.name)) return decodeVideo(file, it);
  const buf = new Uint8Array(await file.arrayBuffer());
  const type = sniffType(buf, file.type);
  if (type === 'image/gif') return decodeGif(buf);
  if (type === 'pjm') return decodePjm(buf);
  if (type === 'pjv') return decodePjv(buf);
  // Animated WEBP/PNG: ImageDecoder gives fully composited frames (Chrome, Edge, Android). Elsewhere: a still.
  if ('ImageDecoder' in window && (type === 'image/webp' || type === 'image/png')) {
    try {
      const dec = new ImageDecoder({ data: buf, type });
      await dec.tracks.ready;
      const n = dec.tracks.selectedTrack.frameCount;
      if (n > 1) {
        const step = Math.max(1, Math.ceil(n / MAX_FRAMES));
        const ms = [], kept = [];
        for (let i = 0; i < n; i++) {
          const { image } = await dec.decode({ frameIndex: i });
          ms.push(Math.max(20, Math.round((image.duration || 100000) / 1000)));
          if (i % step === 0) kept[i] = toCanvas(image, image.displayWidth, image.displayHeight);
          image.close();
        }
        dec.close();
        return keepFrames(n, k => ms[k], (i, d) => ({ canvas: kept[i], delay: d }));
      }
      dec.close();
    } catch (e) { console.warn('ImageDecoder failed, using a still', e); }
  }
  // ImageDecoder only exists on https pages; the card page is http, so animated WEBP is split here instead.
  if (type === 'image/webp') {
    try { const fr = await decodeWebpAnim(buf); if (fr) return fr; }
    catch (e) { console.warn('WEBP split failed, using a still', e); }
  }
  const bmp = await createImageBitmap(file), canvas = toCanvas(bmp, bmp.width, bmp.height);
  bmp.close();
  return [{ canvas, delay: STILL_MS }];
}
// Video (MP4/MOV/WEBM, whatever this browser can play): frames grabbed by seeking a hidden <video>, from
// it.vStart for it.vLen seconds, at up to VIDEO_FPS (fewer for long clips, so it stays within MAX_FRAMES).
// Frames are kept small (the screen is 128x64). Sound: the Waveshare board has a speaker, so best-quality video also carries its sound track (extractAudio).
const VIDEO_FPS = 12, VIDEO_MAX_S = 30;
const SEEK_IN = 0.012;   // a seek to exactly where a picture starts often lands on the one before it: a little inside is right
const LONG_RATE = 2;   // long videos are read at this speed (decodeVideoLong)
const HQ_FPS = 24, HQ_MAX_S = 20, HQ_SS = 4, HQ_SHARP = 0.3, HQ_DARK = 0;   // best-quality video (Waveshare, raw .pjv): 24 fps, up to 20 s, 4x supersampled
// it.readRun: goes up when this read is no longer wanted (item removed, or another part or shape chosen: 4-show.js); it.stop() then
// ends it at once.
const stopped = () => Object.assign(new Error('stopped'), { stopped: true });
async function decodeVideo(file, it = {}) {
  const run = it.readRun, gone = () => it.readRun !== run;
  let v = document.createElement('video');
  v.muted = true; v.playsInline = true; v.preload = 'auto';
  const url = URL.createObjectURL(file);
  const once = (ev) => new Promise((ok, bad) => {
    const t = setTimeout(() => bad(new Error('video ' + ev + ' timed out')), 15000);
    v.addEventListener(ev, () => { clearTimeout(t); ok(); }, { once: true });
    v.addEventListener('error', () => { clearTimeout(t); bad(new Error('this browser cannot play this video')); }, { once: true });
  });
  try {
    let plays = true;                                // false: this browser can't play it (HEVC in Firefox, AVI...); ffmpeg still reads it
    try { const meta = once('loadeddata'); v.src = url; await meta; }
    catch (err) { if (gone() || !it.hq) throw err; console.warn(err); plays = false; }
    if (!plays) { if (it.metaEl) it.metaEl.textContent = FF_FIRST; const el = v; v = await ffProbe(file); el.removeAttribute('src'); el.load(); }
    else if (!isFinite(v.duration)) { const sk = once('seeked'); v.currentTime = 1e7; await sk; }   // recorded WEBMs: length unknown until the end
    const dur = isFinite(v.duration) && v.duration > 0 ? v.duration : 10;
    it.vDur = dur;
    const start = Math.max(0, Math.min(it.vStart || 0, Math.max(0, dur - 0.2)));
    const len = Math.max(0.2, Math.min(it.vLen || 10, it.longOk ? dur : VIDEO_MAX_S, dur - start));
    it.longBlob = null; it.stream = null;
    if (it.hq && it.longOk && len > HQ_MAX_S) {    // long: streamed PJV4. First choice: decode the file itself (fast, page may be hidden); else play it through once
      try { return await decodeVideoFF(v, file, it, start, len); }
      catch (err) { if (gone() || !plays) throw err; console.warn('ffmpeg reading failed, playing it through instead', err); it.stream = null; it.ffWhy = (err && err.message) || 'error'; }
      return await decodeVideoLong(v, file, it, start, len);
    }
    if (it.hq) {
      const t0 = performance.now();
      const ff = async (canQuit) => {              // first choice: the background reader (ffmpeg.wasm): exact frames and sound, no seeking
        const r = await ffRun(v, file, it, start, Math.min(len, HQ_MAX_S), 'frames', canQuit);
        it.readMs = Math.round(performance.now() - t0);
        it.audioWhy = ''; it.audio = it.noSound ? null : r.pcm;
        if (!it.noSound && !r.pcm) it.audioWhy = 'no sound track';
        return r.frames;
      };
      if (!it.ffSlow) {
        try { return await ff(plays); }
        catch (err) { if (gone() || !plays) throw err; it.ffSlow = !!err.slow; console.warn('ffmpeg reading failed, seeking instead', err); }
      }
      let frames;                                  // a 4K phone video: the browser reads it with the phone's video chip, much faster
      try { frames = await decodeVideoHq(v, it, start, len, once); }
      catch (err) { if (gone() || !it.ffSlow) throw err; return await ff(false); }
      it.readMs = Math.round(performance.now() - t0);   // H.264 test: how long reading + shrinking the frames took
      it.audioWhy = ''; it.audio = it.noSound ? null : await extractAudio(file, start, frames.length * frames[0].delay / 1000, it, v);   // sound for the Waveshare speaker (or null)
      return frames;
    }
    const fps = Math.min(VIDEO_FPS, MAX_FRAMES / len), n = Math.max(1, Math.floor(len * fps)), delay = Math.round(1000 / fps);
    const k = Math.min(1, 320 / Math.max(v.videoWidth, v.videoHeight));
    const w = Math.max(1, Math.round(v.videoWidth * k)), h = Math.max(1, Math.round(v.videoHeight * k));
    const out = [];
    for (let i = 0; i < n; i++) {
      const sk = once('seeked'); v.currentTime = start + i / fps + SEEK_IN; await sk;
      if (gone()) throw stopped();
      const c = document.createElement('canvas'); c.width = w; c.height = h;
      c.getContext('2d').drawImage(v, 0, 0, w, h);
      out.push({ canvas: c, delay });
      if (it.metaEl && i % 5 === 0) it.metaEl.textContent = `Reading the video… ${Math.round(i * 100 / n)}%`;
    }
    return out;
  } finally { URL.revokeObjectURL(url); if (v.load) { v.removeAttribute('src'); v.load(); } }
}
// Sound track of a video: decoded by the browser, mixed to mono, resampled to 24 kHz, 16-bit. Small files are
// decoded whole (fast). Big files (a whole game, hours long) can't be held in memory, so the chosen clip is played
// once, muted to the speakers, and recorded (takes as long as the clip). null (with it.audioWhy) when there is no
// sound or this browser cannot read it: the picture still plays, silent.
const AUDIO_RATE = 24000;
async function extractAudio(file, start, len, it = {}, v = null) {
  let ac = null;
  try {
    const Ctx = window.AudioContext || window.webkitAudioContext, OCtx = window.OfflineAudioContext || window.webkitOfflineAudioContext;
    if (!Ctx || !OCtx) { it.audioWhy = 'browser has no audio decoder'; return null; }
    ac = new Ctx();
    let src = null, off = start, why = '';
    if (file.size <= 300 * 1048576) {
      try { src = await new Promise(async (ok, bad) => { try { const p = ac.decodeAudioData(await file.arrayBuffer(), ok, bad); if (p && p.catch) p.catch(bad); } catch (e) { bad(e); } }); }
      catch (e) { why = (e && (e.name || e.message)) || 'error'; src = null; }
    } else why = 'big file';
    if (!src && v) {                                  // record the clip while it plays
      try { src = await recordClipAudio(ac, v, start, len, it); off = 0; } catch (e) { why += ' / ' + ((e && (e.name || e.message)) || 'error'); src = null; }
    }
    if (!src) { it.audioWhy = 'browser could not read the sound (' + why + ')'; return null; }
    if (!src.length || off >= src.duration) { it.audioWhy = 'no sound track'; return null; }
    const n = Math.max(1, Math.floor(Math.min(len, src.duration - off) * AUDIO_RATE));
    const oc = new OCtx(1, n, AUDIO_RATE), node = oc.createBufferSource();   // the offline context mixes down to mono and resamples
    node.buffer = src; node.connect(oc.destination); node.start(0, off, n / AUDIO_RATE);
    const f = (await oc.startRendering()).getChannelData(0);
    let peak = 0; for (let i = 0; i < f.length; i++) { const a = Math.abs(f[i]); if (a > peak) peak = a; }
    if (peak < 0.003) { it.audioWhy = 'sound track is silent here'; return null; }
    const g = Math.min(4, 0.9 / peak), out = new Int16Array(f.length);   // lift quiet recordings (VHS), never past 4x
    for (let i = 0; i < f.length; i++) out[i] = Math.max(-32767, Math.min(32767, Math.round(f[i] * g * 32767)));
    return out;
  } catch (e) { it.audioWhy = 'browser could not read the sound (' + ((e && (e.name || e.message)) || 'error') + ')'; return null; }
  finally { if (ac) try { ac.close(); } catch (e) {} }
}
async function recordClipAudio(ac, v, start, len, it) {
  const node = ac.createMediaElementSource(v), dest = ac.createMediaStreamDestination();
  node.connect(dest);                                  // only to the recorder: nothing comes out of the speakers
  if (ac.state === 'suspended') await ac.resume();
  const mime = ['audio/webm;codecs=opus', 'audio/webm', 'audio/mp4'].find(m => window.MediaRecorder && MediaRecorder.isTypeSupported(m));
  if (!window.MediaRecorder) throw new Error('no recorder');
  const rec = new MediaRecorder(dest.stream, mime ? { mimeType: mime } : {}), chunks = [];
  rec.ondataavailable = (e) => { if (e.data && e.data.size) chunks.push(e.data); };
  const sk = new Promise(r => v.addEventListener('seeked', r, { once: true })); v.currentTime = start; await sk;
  v.muted = false; v.volume = 1;
  const stopped = new Promise(r => { rec.onstop = r; });
  rec.start(); await v.play();
  const t0 = performance.now();
  while (performance.now() - t0 < len * 1000 && !v.ended) {
    if (it.metaEl) it.metaEl.textContent = `Recording the sound… ${Math.round((performance.now() - t0) / 1000)} / ${Math.round(len)} s`;
    await new Promise(r => setTimeout(r, 250));
  }
  v.pause(); rec.stop(); await stopped; v.muted = true;
  if (!chunks.length) throw new Error('nothing recorded');
  return await new Promise(async (ok, bad) => { try { const p = ac.decodeAudioData(await new Blob(chunks).arrayBuffer(), ok, bad); if (p && p.catch) p.catch(bad); } catch (e) { bad(e); } });
}
// Best-quality video: every frame is drawn at 4x the screen size (512x256, fit/fill as chosen), then averaged down
// 4x4 in LINEAR light (an sRGB average greys and darkens fine detail) and sharpened a touch (LED pixels read soft).
// Returns 128x64 canvases, already fitted. Same math as tools/make-video.mjs.
// The frame the <video> shows now, as an ImageData of the item's size (128x64; drawn at 512x256, averaged in linear light, sharpened a touch).
const keepAt = (it) => it.cropAt ?? 0.5;               // Fill cuts off what doesn't fit: which part stays, 0 = top or left, 1 = bottom or right (4-show.js pickRow)
function hqGrabber(v, it) {
  const fit = it.fit, [W, H] = picDims(it); let at = keepAt(it);
  const SS = HQ_SS / PICX, N = SS * SS;
  const IW = W * SS, IH = H * SS, k = (fit === 'fill' ? Math.max : Math.min)(IW / v.videoWidth, IH / v.videoHeight);
  const dw = v.videoWidth * k, dh = v.videoHeight * k; if (fit !== 'fill') at = 0.5;
  const big = document.createElement('canvas'); big.width = IW; big.height = IH;
  const bg = big.getContext('2d', { willReadFrequently: true });
  bg.imageSmoothingEnabled = true; bg.imageSmoothingQuality = 'high';
  const lin = new Float32Array(W * H * 3), blur = new Float32Array(W * H * 3);
  return () => {
    bg.fillStyle = '#000'; bg.fillRect(0, 0, IW, IH); bg.drawImage(v, (IW - dw) * at, (IH - dh) * at, dw, dh);
    const d = bg.getImageData(0, 0, IW, IH).data;
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
      let r = 0, g = 0, b = 0;
      for (let dy = 0; dy < SS; dy++) { let o = ((y * SS + dy) * IW + x * SS) * 4; for (let dx = 0; dx < SS; dx++, o += 4) { r += toLin[d[o]]; g += toLin[d[o + 1]]; b += toLin[d[o + 2]]; } }
      const j = (y * W + x) * 3; lin[j] = r / N; lin[j + 1] = g / N; lin[j + 2] = b / N;
    }
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) for (let c = 0; c < 3; c++) {   // 3x3 blur (1-2-1) for the unsharp mask
      let s = 0, w = 0;
      for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) {
        const yy = y + dy, xx = x + dx; if (yy < 0 || yy >= H || xx < 0 || xx >= W) continue;
        const wt = (dx ? 1 : 2) * (dy ? 1 : 2); s += lin[(yy * W + xx) * 3 + c] * wt; w += wt;
      }
      blur[(y * W + x) * 3 + c] = s / w;
    }
    const img = new ImageData(W, H), p = img.data;
    for (let q = 0, o = 0; q < lin.length; q += 3, o += 4) {
      for (let c = 0; c < 3; c++) { const v2 = lin[q + c] + HQ_SHARP * (lin[q + c] - blur[q + c]); p[o + c] = fromLinTab[Math.max(0, Math.min(4095, Math.round(v2 * 4095)))]; }
      p[o + 3] = 255;
    }
    return img;
  };
}
async function decodeVideoHq(v, it, start, len, once) {
  const vr = v.videoWidth / v.videoHeight;
  if (!it.fit || it.fit === 'auto') it.fit = vr >= 1.6 ? 'fill' : 'fit';
  const fps = Math.min(HQ_FPS, 480 / Math.min(len, HQ_MAX_S)), n = Math.max(1, Math.floor(Math.min(len, HQ_MAX_S) * fps)), delay = Math.round(1000 / fps);
  const grab = hqGrabber(v, it), out = [], run = it.readRun;
  for (let i = 0; i < n; i++) {
    const sk = once('seeked'); v.currentTime = start + i / fps + SEEK_IN; await sk;
    if (it.readRun !== run) throw stopped();
    const img = grab(), p = img.data;
    if (HQ_DARK) for (let o = 0; o < p.length; o += 4) {   // dark areas lose their colour (VHS colour speckle on black cloth)
      const g = 0.299 * p[o] + 0.587 * p[o + 1] + 0.114 * p[o + 2];
      if (g >= HQ_DARK) continue;
      const k = Math.max(0, (g - 8) / (HQ_DARK - 8));
      for (let c = 0; c < 3; c++) p[o + c] = g + (p[o + c] - g) * k;
    }
    out.push({ canvas: imgCanvas(img), delay });
    if (it.metaEl && i % 5 === 0) it.metaEl.textContent = `Reading the video… ${Math.round(i * 100 / n)}%`;
  }
  return out;
}
async function longRate(v, start) {
  if (LONG_RATE <= 1) return 1;
  const sk = new Promise(r => v.addEventListener('seeked', r, { once: true })); v.currentTime = start; await sk;
  const seen = new Set(); let dt = 1, last = -1, on = true;
  const cb = (now, md) => { if (!on) return; seen.add(md.mediaTime); if (last >= 0 && md.mediaTime > last) dt = Math.min(dt, md.mediaTime - last); last = md.mediaTime; v.requestVideoFrameCallback(cb); };
  v.muted = true; v.playbackRate = LONG_RATE; v.requestVideoFrameCallback(cb);
  try { await v.play(); await new Promise(r => setTimeout(r, 2000)); } catch (e) { on = false; return 1; }
  on = false; v.pause();
  const mt = v.currentTime - start, got = seen.size / Math.max(0.1, mt), want = Math.min(PJV4_FPS, 1 / dt);
  const rate = got >= want * 0.95 ? LONG_RATE : 1;
  console.log(`Long video trial at ${LONG_RATE}x: ${got.toFixed(1)} of ${want.toFixed(1)} pictures a second -> reading at ${rate}x`);
  v.playbackRate = 1;
  return rate;
}
// Long video, first choice: ffmpeg compiled to WebAssembly (ffmpeg.wasm core, ~32 MB, fetched once from FF_BASE and
// cached by the browser) decodes the file in workers, several times faster than real time, and the page can be in
// the background. Pictures come out at twice the size in 20 s pieces (hq2x halves them; a 256x128 wall gets 256x128 as it is), sound exactly from the
// file. Each worker runs the PJV4 part of this file plus the H.264 encoder. A piece is 10 whole PJV4 chunks (each
// starts on a key frame), so up to FF_PAR workers read different pieces at once and the page joins them in order:
// the decoder runs on one core per worker, so this is ~3x faster on a 4-core computer. -skip_loop_filter: the
// decoder skips its deblocking pass (~20% faster; invisible once 1080p is shrunk to 128x64).
const FF_BASE = 'https://cdn.jsdelivr.net/npm/@ffmpeg/core@0.12.10/dist/umd/', FF_SEG = 20, FF_PAR = 4;
const FF_WORKER = `
let core, cfg, enc, inp, log = '', color = '', hdr = '';
function look() {                                    // length, size and colors of the video, from what ffmpeg says about the file
  log = ''; core.exec('-hide_banner', '-i', inp);
  const vid = (log.match(/Stream #.*?: Video: .*/g) || []).find(l => !/attached pic/.test(l)), d = /Duration: (\\d+):(\\d+):([\\d.]+)/.exec(log), s = vid && /, (\\d{2,5})x(\\d{2,5})/.exec(vid);
  const all = log; log = null;
  if (!s) return null;
  let w = +s[1], h = +s[2];
  const sar = /SAR (\\d+):(\\d+)/.exec(vid), pal = (/yuvj?4[^(,]*\\(([^)]*)\\)/.exec(vid) || [])[1] || '';
  // HDR (iPhones record it unless told not to): brought back to normal colors once the pictures are small, else they come out gray.
  if (/arib-std-b67|smpte2084/.test(pal)) hdr = ',format=yuv444p10le,zscale=t=linear:npl=203,format=gbrpf32le,zscale=p=bt709,tonemap=mobius:param=0.7:desat=0,zscale=t=bt709:m=bt709:r=tv,format=yuv444p,scale=in_color_matrix=bt709';
  else if (Math.min(w, h) >= 720 && !/bt709|bt2020|bt470|smpte|fcc|ycgco|gbr/.test(pal)) color = ':in_color_matrix=bt709';   // HD that doesn't say: as browsers do
  if (sar && +sar[1] && +sar[2]) w = Math.round(w * sar[1] / sar[2]);
  const rot = /rotation of (-?[\\d.]+)/.exec(all); if (rot && Math.round(Math.abs(rot[1]) / 90) % 2) [w, h] = [h, w];
  return { duration: d ? d[1] * 3600 + d[2] * 60 + +d[3] : NaN, videoWidth: w, videoHeight: h };
}
onmessage = async (e) => {
  const m = e.data;
  try {
    if (m.init) {
      cfg = m.init;
      importScripts(cfg.base + 'ffmpeg-core.js');
      core = await createFFmpegCore({ mainScriptUrlOrBlob: cfg.base + 'ffmpeg-core.js#' + btoa(JSON.stringify({ wasmURL: cfg.base + 'ffmpeg-core.wasm', workerURL: '' })) });
      core.FS.mkdir('/in'); core.FS.mount(core.FS.filesystems.WORKERFS, { files: [cfg.file] }, '/in');
      inp = '/in/' + cfg.file.name;
      core.setLogger((l) => { if (log !== null) log += l.message + '\\n'; });
      const info = look();
      if (cfg.mode === 'frames') core.setProgress((p) => postMessage({ prog: p.time / 1e6 }));
      if (cfg.mode === 'pjv4') enc = new WebAssembly.Instance(new WebAssembly.Module(cfg.enc)).exports;
      postMessage({ ready: 1, info });
    } else if (m.sound) {                          // the whole sound track, 24 kHz mono 16-bit
      let pcm = null, peak = 0;
      try {
        core.exec('-v', 'error', '-ss', String(cfg.start), '-t', String(cfg.len), '-i', inp, '-vn', '-ac', '1', '-ar', String(PJV4_RATE), '-f', 's16le', '/a.raw');
        const a = core.FS.readFile('/a.raw'); core.FS.unlink('/a.raw');
        pcm = new Int16Array(a.buffer, a.byteOffset, a.length >> 1);
        for (let i = 0; i < pcm.length; i++) { const v = Math.abs(pcm[i]); if (v > peak) peak = v; }
      } catch (err) {}
      if (pcm && peak > 100) postMessage({ pcm, peak }, [pcm.buffer]); else postMessage({ pcm: null });
    } else if (m.seg !== undefined) {              // one piece: frames f0 .. f0+want-1
      const FPS = PJV4_FPS, TW = cfg.w * (cfg.fine ? 1 : 2), TH = cfg.h * (cfg.fine ? 1 : 2), FB = TW * TH * 4, f0 = m.seg * cfg.seg * FPS, want = m.want;
      const wide = cfg.ar >= TW / TH, fill = cfg.fit === 'fill', even = (x) => Math.max(2, Math.round(x / 2) * 2);   // cfg.ar: the shape it is shown in (old camcorder files have dots that aren't square)
      const vf = 'fps=' + FPS + ',scale=' + (wide === fill ? even(TH * cfg.ar) + ':' + TH : TW + ':' + even(TW / cfg.ar)) + ':flags=area' + color + (fill ? ',crop=' + TW + ':' + TH + ':(iw-ow)*' + cfg.at + ':(ih-oh)*' + cfg.at : '') + hdr
        + (fill ? '' : ',pad=' + TW + ':' + TH + ':(ow-iw)/2:(oh-ih)/2:black');
      core.exec('-v', 'error', '-skip_loop_filter', 'all', '-ss', String(cfg.start + f0 / FPS), '-i', inp, '-an', '-vf', vf, '-frames:v', String(want), '-pix_fmt', 'rgba', '-f', 'rawvideo', '/v.raw');
      let v = null; try { v = core.FS.readFile('/v.raw'); core.FS.unlink('/v.raw'); } catch (err) {}
      const got = v ? Math.floor(v.length / FB) : 0;
      let last = m.last || null;                   // a piece that comes out short repeats its last picture (or the one before it)
      if (!got && !last) { if (!m.seg) throw new Error('ffmpeg could not read the pictures'); last = new Uint8ClampedArray(cfg.w * cfg.h * 4); for (let q = 3; q < last.length; q += 4) last[q] = 255; }   // past the end: black
      const wr = cfg.mode === 'frames' ? { frames: 0, out: [], add(f) { this.out.push(f); this.frames++; } }
        : new Pjv4Writer(enc, { x2: cfg.x2, both: cfg.both, qp: cfg.qp, pack: (parts) => { const o = new Uint8Array(parts.reduce((a, p) => a + p.length, 0)); let q = 0; for (const p of parts) { o.set(p, q); q += p.length; } return o; } });
      const preview = [];
      for (let k = 0; k < want; k++) {
        if (k < got) { const px = v.subarray(k * FB, (k + 1) * FB); last = cfg.fine ? new Uint8ClampedArray(px) : hq2x(px, cfg.sharp, cfg.w, cfg.h); }
        wr.add(cfg.mode === 'frames' ? last.slice(0) : last);
        if (f0 + k < 10 * FPS && cfg.mode !== 'frames') preview.push(last.slice(0));
      }
      v = null;
      if (cfg.mode === 'frames') { postMessage({ seg: m.seg, frames: wr.out, last }); return; }
      wr.flush();
      postMessage({ seg: m.seg, chunks: wr.chunks, thumb: m.seg === 0 ? wr.thumb : null, preview, last });
    }
  } catch (err) { postMessage({ error: (err && err.message) || String(err) }); }
};`;
const FF_FIRST = 'Reading the video… (the first time, the video reader is downloaded: about 32 MB)';
async function ffProbe(file) {                        // a video this browser can't play: its length and size, as a <video> would tell
  const url = URL.createObjectURL(new Blob([FF_WORKER], { type: 'text/javascript' })), wk = new Worker(url);
  try {
    const info = await new Promise((ok, bad) => { wk.onerror = (e) => bad(new Error(e.message || 'worker failed')); wk.onmessage = (e) => e.data.error ? bad(new Error(e.data.error)) : ok(e.data.info); wk.postMessage({ init: { file, base: FF_BASE, mode: 'probe' } }); });
    if (!info) throw new Error('not a video ffmpeg can read');
    return info;
  } finally { wk.terminate(); URL.revokeObjectURL(url); }
}
function pjv4Source() {                               // the PJV4 part of this file, as text (from the page's own script)
  for (const sc of document.scripts) {
    const m = '// ==== PJV4 ', t = sc.textContent, a = t.indexOf(m + 'begin'), b = t.indexOf(m + 'end');   // (split so this line doesn't match itself)
    if (a >= 0 && b > a) return t.slice(a, b);
  }
  return null;
}
async function decodeVideoFF(v, file, it, start, len) {
  // it.stream: the file as it is made (parts in order); Send can upload it before reading ends. Its name comes from
  // the source and settings (the bytes aren't known yet), so a later Send finds it on the screen again.
  const waits = [];
  it.stream = { key: ['2', file.name, file.size, file.lastModified, start, len, it.fit, itX2(it), h264Qp(itX2(it)), ...(it.both ? ['both' + it.both.join('x')] : PICX > 1 ? ['256'] : []), ...(it.fit === 'fill' && keepAt(it) !== 0.5 ? ['at' + it.cropAt] : [])].join('|'), parts: [], done: false, failed: null,
    poke() { waits.splice(0).forEach(f => f()); }, wait() { return new Promise(r => waits.push(r)); } };
  if (typeof updateSpace === 'function') updateSpace();   // the app: Send may start now
  const t0 = performance.now(), res = await ffRun(v, file, it, start, len, 'pjv4');
  it.longBlob = res.blob; it.longFrames = res.frames; it.longSecs = res.frames / PJV4_FPS; it.longMissed = 0; it.longDups = 0;
  it.audio = res.sound ? true : null; it.audioWhy = res.sound ? '' : 'no sound track';
  console.log(`Long video (ffmpeg): ${res.frames} frames, ${(res.blob.size / 1048576).toFixed(1)} MB, ${((performance.now() - t0) / 1000).toFixed(0)} s`);
  return res.preview;
}
const FF_SLOW_S = 60;   // a short clip that would take ffmpeg longer than this (4K HEVC on a phone): give up and let the browser seek through it
async function ffRun(v, file, it, start, len, mode, canQuit = false) {
  const run = it.readRun;
  if (!window.Worker || !window.WebAssembly) throw new Error('no workers');
  const lib = pjv4Source(); if (!lib) throw new Error('page code not found');
  if (!(await loadH264()) || !pjh264Bytes) throw new Error('couldn’t load the video encoder');
  if (!it.fit || it.fit === 'auto') it.fit = v.videoWidth / v.videoHeight >= 1.6 ? 'fill' : 'fit';
  const FPS = PJV4_FPS, n = Math.max(1, Math.floor(len * FPS)), SEGF = FF_SEG * FPS, nSeg = Math.ceil(n / SEGF);
  // workers: one per spare core, up to FF_PAR (each holds ~200 MB while it reads a piece; low-memory phones get one)
  const par = Math.max(1, Math.min(FF_PAR, nSeg, (navigator.hardwareConcurrency || 2) - 1, navigator.deviceMemory && navigator.deviceMemory < 4 ? 1 : 99));
  const url = URL.createObjectURL(new Blob([lib, FF_WORKER], { type: 'text/javascript' }));
  const wks = [], preview = [], t0 = performance.now();
  const mmss = (t) => Math.floor(t / 60) + ':' + String(Math.floor(t % 60)).padStart(2, '0');
  const cfg = { file, start, len, fit: it.fit, at: keepAt(it), x2: itX2(it), both: it.both, qp: h264Qp(itX2(it)), ar: v.videoWidth / v.videoHeight, w: picDims(it)[0], h: picDims(it)[1], fine: PICX > 1 && !it.both, sharp: HQ_SHARP, enc: pjh264Bytes.slice(0), base: FF_BASE, seg: FF_SEG, mode };
  const segs = new Array(nSeg); let next = 0, done = 0, pcm = null, soundKnown = mode === 'frames';
  // pjv4: the file is put together in order while the pieces come in (it.stream: Send can upload it as it grows)
  const x2 = cfg.x2, wr = Object.assign(Object.create(Pjv4Writer.prototype), { EW: cfg.both ? cfg.w : x2 ? 256 : 128, EH: cfg.both ? cfg.h : x2 ? 128 : 64, chunks: [], cur: [], frames: n, thumb: null });
  const nChunks = Math.ceil(n / PJV4_CHUNK), out = [], ima = { idx: 0 }, stream = mode === 'frames' ? null : it.stream;
  let emit = 0, ef = 0, audio = null;
  const pump = () => {
    if (mode === 'frames' || !soundKnown) return;
    while (emit < nSeg && segs[emit]) {
      const s = segs[emit++];
      if (!out.length) { wr.thumb = s.thumb; out.push(...wr.head(audio, nChunks)); }
      for (const c of s.chunks) { out.push(...wr.chunkParts(c, ef, audio, ima)); ef += c.nf; }
      s.chunks = null;
      if (stream) { stream.parts.push(...out.slice(stream.parts.length)); stream.poke(); }
    }
  };
  let slowT = 0;
  try {
    await new Promise((ok, bad) => {
      it.stop = () => bad(stopped());
      if (it.readRun !== run) return it.stop();
      let soundLeft = mode === 'frames' && it.noSound ? 0 : 1, busy = 0, prog = 0, picT0 = 0;
      const give = (wk) => {                       // hand this worker the next job: the sound first, then the pieces in order
        if (soundLeft) { soundLeft = 0; busy++; wk.postMessage({ sound: 1 }); return; }
        if (next >= nSeg) { if (!busy && done === n) ok(); return; }
        const k = next++; busy++;
        if (mode === 'frames') {                   // short clips are one piece: say how far it is, and stop if it crawls
          if (it.metaEl) it.metaEl.textContent = 'Reading the video…';
          if (canQuit) slowT = setInterval(() => {
            const s = (performance.now() - picT0) / 1000;
            if (s > 8 && (prog > 0 ? s * len / prog : s > 20 ? 1e9 : 0) > FF_SLOW_S) bad(Object.assign(new Error(`too slow: ${prog.toFixed(1)} of ${len} s in ${s.toFixed(0)} s`), { slow: true }));
          }, 1000);
          picT0 = performance.now();
        }
        wk.postMessage({ seg: k, want: Math.min(SEGF, n - k * SEGF), last: k && segs[k - 1] ? segs[k - 1].last : null });
      };
      if (it.metaEl) it.metaEl.textContent = soundLeft ? FF_FIRST.replace('video', 'sound') : FF_FIRST;
      for (let i = 0; i < par; i++) {
        const wk = new Worker(url); wks.push(wk);
        wk.onerror = (e) => bad(new Error(e.message || 'worker failed'));
        wk.onmessage = (e) => {
          const m = e.data;
          if (m.error) return bad(new Error(m.error));
          if (m.ready) return give(wk);
          if (m.prog !== undefined) {              // (also comes while the sound is read: not counted)
            if (picT0 && m.prog > prog) { prog = m.prog; if (it.metaEl) it.metaEl.textContent = `Reading the video… ${Math.min(99, Math.round(prog * 100 / len))}%`; }
            return;
          }
          busy--;
          if ('pcm' in m) {
            pcm = m.pcm ? { pcm: m.pcm, peak: m.peak } : null; soundKnown = true;
            if (pcm && mode !== 'frames') { const p = pcm.pcm, g = Math.min(4, 0.9 * 32767 / pcm.peak); audio = { n: Math.min(p.length, Math.round(n * PJV4_RATE / FPS)), at: (i) => Math.max(-32767, Math.min(32767, Math.round(p[i] * g))) }; }
            pump();
          }
          else {
            segs[m.seg] = m;
            if (m.preview) for (const px of m.preview) preview.push({ canvas: pxCanvas(px, it), delay: 1000 / FPS });
            m.preview = null;
            if (m.chunks) for (const c of m.chunks) c.video = new Blob([c.video]);   // the browser may keep finished pieces on disk
            pump();
            done += Math.min(SEGF, n - m.seg * SEGF);
            if (it.metaEl && mode !== 'frames') {
              const ms = performance.now() - t0, left = ms / done * (n - done) / 1000;
              it.metaEl.textContent = `Reading the video… ${mmss(done / FPS)} of ${mmss(n / FPS)} (about ${Math.max(1, Math.round(left / 60))} min left; you can use other windows)`;
            }
          }
          give(wk);
        };
        wk.postMessage({ init: cfg });
      }
    });
  } catch (err) { if (stream) { stream.failed = err; stream.poke(); } throw err; }
  finally { clearInterval(slowT); if (it.readRun === run) it.stop = null; wks.forEach(w => w.terminate()); URL.revokeObjectURL(url); }
  console.log(`ffmpeg read ${n} frames with ${par} worker(s) in ${((performance.now() - t0) / 1000).toFixed(1)} s`);
  if (mode === 'frames') {
    let audio = null;
    if (pcm) { const g = Math.min(4, 0.9 * 32767 / pcm.peak), out = new Int16Array(Math.min(pcm.pcm.length, Math.round(n * PJV4_RATE / FPS)));
      for (let i = 0; i < out.length; i++) out[i] = Math.max(-32767, Math.min(32767, Math.round(pcm.pcm[i] * g))); audio = out; }
    return { pcm: audio, frames: segs.flatMap(s => s.frames).map(px => ({ canvas: pxCanvas(px, it), delay: Math.round(1000 / FPS) })) };
  }
  pump();
  if (emit < nSeg) throw new Error('pieces missing');
  if (stream) { stream.done = true; stream.poke(); }
  return { blob: new Blob(out, { type: 'application/octet-stream' }), frames: n, sound: !!audio, preview };
}
// Long video (Waveshare with a card that streams PJV4, over HQ_MAX_S): the clip plays through ONCE, muted to the
// speakers, and each picture is taken as it is shown (requestVideoFrameCallback), shrunk and H.264-encoded on the
// spot, so a whole film never sits in memory. The sound is recorded during the same pass and added at the end.
// Takes as long as the clip; the page must stay open and on screen (browsers stop drawing video in hidden tabs).
// Sets it.longBlob (the .pjv) and returns the first 10 s of pictures for the preview.
async function decodeVideoLong(v, file, it, start, len) {
  const e = await loadH264();
  if (!e) throw new Error('couldn’t load the video encoder');
  if (!('requestVideoFrameCallback' in v)) throw new Error('this browser can’t read long videos (try Chrome)');
  if (!it.fit || it.fit === 'auto') it.fit = v.videoWidth / v.videoHeight >= 1.6 ? 'fill' : 'fit';
  const grab = hqGrabber(v, it), FPS = PJV4_FPS, n = Math.max(1, Math.floor(len * FPS)), PREV = 10 * FPS, preview = [];
  // Played at LONG_RATE x: a picture costs ~5 ms, so the limit is the screen's refresh (a 60 Hz screen hands over at
  // most 60 pictures a second; 2x needs 48). The sound is recorded sped up WITHOUT pitch correction, so it is the same
  // sound at twice the pitch: read back at half speed it is exact (the board's 24 kHz keeps sound up to 12 kHz).
  // A slow computer can't hand over pictures that fast: a 2 s trial at LONG_RATE x picks 1x when pictures would be lost.
  const R = await longRate(v, start);
  const wr = new Pjv4Writer(e, { x2: itX2(it), both: it.both, qp: h264Qp(itX2(it)), pack: parts => new Blob(parts) });
  const mmss = (t) => Math.floor(t / 60) + ':' + String(Math.floor(t % 60)).padStart(2, '0');
  // Sound: the element plays into a recorder only (nothing comes out of the speakers).
  let ac = null, rec = null, recT = 0, chunks = [], why = '';
  v.playbackRate = R; v.preservesPitch = v.mozPreservesPitch = v.webkitPreservesPitch = false;
  try {
    ac = new (window.AudioContext || window.webkitAudioContext)();
    const node = ac.createMediaElementSource(v), dest = ac.createMediaStreamDestination();
    dest.channelCount = 1; node.connect(dest);
    const mime = ['audio/webm;codecs=opus', 'audio/webm', 'audio/mp4'].find(m => window.MediaRecorder && MediaRecorder.isTypeSupported(m));
    if (!window.MediaRecorder) throw new Error('no recorder');
    rec = new MediaRecorder(dest.stream, mime ? { mimeType: mime, audioBitsPerSecond: 96000 } : {});
    rec.ondataavailable = (ev) => { if (ev.data && ev.data.size) chunks.push(ev.data); };
    if (ac.state === 'suspended') await ac.resume();
  } catch (err) { why = (err && (err.name || err.message)) || 'error'; rec = null; }
  const sk = new Promise(r => v.addEventListener('seeked', r, { once: true })); v.currentTime = start; await sk;
  v.muted = !rec; v.volume = 1;
  const run = it.readRun;
  let onVis = null, missed = 0, last = null, used = false, tick = 0, dups = 0, lastMt = -1, dt = 1 /* source frame time: learnt as it plays */, firstAt = 0, t0 = performance.now(), shownAt = 0;
  const emit = () => {
    if (used) dups++; used = true;
    wr.add(last.data);
    if (tick < PREV) preview.push({ canvas: imgCanvas(last), delay: 1000 / FPS });
    tick++;
  };
  await new Promise((done, fail) => {
    let over = false;
    const finish = () => { if (over) return; over = true; try { while (last && tick < n) emit(); } catch (err) { fail(err); return; } done(); };
    it.stop = () => { over = true; fail(stopped()); };
    const cb = (now, md) => {
      if (over) return;
      try {
        if (it.readRun !== run) { it.stop(); return; }
        const t = md.mediaTime - start;
        if (lastMt >= 0 && md.mediaTime > lastMt) {
          const gap = md.mediaTime - lastMt;
          if (dt < 1 && gap > dt * 1.5) missed += Math.round(gap / dt) - 1;   // pictures the browser never handed over
          dt = Math.min(dt, gap) || dt;
        }
        lastMt = md.mediaTime;
        if (!firstAt) firstAt = md.expectedDisplayTime - (md.mediaTime - start) * 1000 / R;   // when media time "start" was (would be) on screen
        while (last && tick < n && tick / FPS < t - 0.001) emit();   // ticks before this picture use the one before it
        if (tick >= n || t >= len) { finish(); return; }
        if (!last || tick / FPS < t + dt * 0.999) { last = grab(); used = false; }   // only pictures a tick will use are shrunk
        if (performance.now() - shownAt > 1000) {
          shownAt = performance.now();
          if (it.metaEl) it.metaEl.textContent = `Reading the video… ${mmss(t)} of ${mmss(len)} (about ${Math.max(1, Math.round((len - t) / R / 60))} min left). Keep this page open and on screen.`;
        }
        v.requestVideoFrameCallback(cb);
      } catch (err) { over = true; fail(err); }
    };
    v.requestVideoFrameCallback(cb);
    v.addEventListener('ended', finish, { once: true });
    // A hidden or covered page gets no pictures while the video (and its sound) keeps going: those parts of the film
    // would freeze on the screen. So reading pauses (picture and sound together) until the page is back on screen.
    onVis = () => {
      if (over) return;
      if (document.hidden) { v.pause(); if (rec && rec.state === 'recording') rec.pause(); if (it.metaEl) it.metaEl.textContent = 'Paused: bring this page back on screen to keep reading the video.'; }
      else { if (rec && rec.state === 'paused') rec.resume(); v.play().catch(() => {}); shownAt = 0; }
    };
    document.addEventListener('visibilitychange', onVis);
    if (rec) { rec.start(1000); recT = performance.now(); }
    v.play().catch((err) => {                         // sound not allowed to start here: read the pictures without it
      if (err && err.name === 'NotAllowedError' && !v.muted) { v.muted = true; why = 'the browser didn’t let it play with sound'; if (rec) { rec.ondataavailable = null; try { rec.stop(); } catch (e2) {} rec = null; } v.play().catch(fail); }
      else fail(err);
    });
  }).finally(() => { v.pause(); document.removeEventListener('visibilitychange', onVis); });
  // Sound: decode what was recorded, at the board's 24 kHz.
  it.audio = null; it.audioWhy = '';
  let audio = null;
  if (rec) {
    const stopped = new Promise(r => { rec.onstop = r; }); rec.stop(); await stopped;
    const latency = ((ac.outputLatency || 0) + (ac.baseLatency || 0)) * 1000;
    try { ac.close(); } catch (err) {}
    let dc = null;
    try {
      try { dc = new (window.AudioContext || window.webkitAudioContext)({ sampleRate: PJV4_RATE * R }); } catch (err) { dc = new (window.AudioContext || window.webkitAudioContext)(); }
      const buf = await new Promise(async (ok, bad) => { try { const pr = dc.decodeAudioData(await new Blob(chunks).arrayBuffer(), ok, bad); if (pr && pr.catch) pr.catch(bad); } catch (err) { bad(err); } });
      const k = buf.sampleRate / PJV4_RATE / R, ch = [...Array(buf.numberOfChannels)].map((_, i) => buf.getChannelData(i));
      const skip = Math.max(0, (firstAt - recT - latency) / 1000 * buf.sampleRate);   // recording started a moment before the picture
      const raw = (i) => { const x = skip + i * k, a = Math.floor(x), f = x - a; let s = 0; for (const c of ch) s += (c[a] || 0) * (1 - f) + (c[a + 1] || 0) * f; return s / ch.length; };
      const nS = Math.max(0, Math.min(Math.round(tick * PJV4_RATE / FPS), Math.floor((buf.length - skip) / k)));
      let peak = 0; for (let i = 0; i < nS; i += 7) { const a = Math.abs(raw(i)); if (a > peak) peak = a; }
      if (peak < 0.003) it.audioWhy = 'sound track is silent here';
      else { const g = Math.min(4, 0.9 / peak) * 32767; audio = { n: nS, at: i => Math.max(-32767, Math.min(32767, Math.round(raw(i) * g))) }; it.audio = true; }
      console.log(`Long video sound: ${(nS / PJV4_RATE).toFixed(1)} s, started ${(skip / buf.sampleRate * 1000).toFixed(0)} ms into the recording`);
    } catch (err) { it.audioWhy = 'browser could not read the sound (' + ((err && (err.name || err.message)) || 'error') + ')'; }
    finally { if (dc) try { dc.close(); } catch (err) {} }
  } else if (why) it.audioWhy = 'browser could not record the sound (' + why + ')';
  else if (ac) try { ac.close(); } catch (err) {}
  if (it.metaEl) it.metaEl.textContent = 'Putting the video together…';
  await new Promise(r => setTimeout(r));
  it.longBlob = new Blob(wr.finish(audio), { type: 'application/octet-stream' });
  it.longSecs = tick / FPS; it.longFrames = tick;
  const secs = (performance.now() - t0) / 1000;
  console.log(`Long video: ${tick} frames (${mmss(tick / FPS)}), ${dups} repeated (fewer pictures in the source, or the page fell behind), ${(it.longBlob.size / 1048576).toFixed(1)} MB, read in ${secs.toFixed(0)} s`);
  it.longDups = dups; it.longMissed = missed;
  console.log(`Long video: ${missed} source pictures missed`);
  return preview;
}
// Short clips for a board that plays PJV4: the same file as a long one (sound 4x smaller than PCM).
async function encodePjv4(frames, audio, it = {}) {
  if (!('WebAssembly' in window)) { it.h264Why = 'this browser can’t run the video encoder'; return null; }
  const e = await loadH264();
  if (!e) { it.h264Why = 'couldn’t load the video encoder'; return null; }
  const t0 = performance.now();
  let wr;
  try {
    wr = new Pjv4Writer(e, { x2: itX2(it), both: it.both, qp: h264Qp(itX2(it)), pack: parts => new Blob(parts) });
    // PJV4 runs at exactly 24 fps; a short clip is read at 24 fps too (fewer only past 20 s, which goes the long way).
    const step = Math.max(1, Math.round(frames[0].delay * PJV4_FPS / 1000));
    for (let i = 0; i < frames.length; i++) {
      for (let r = 0; r < step; r++) wr.add(frames[i].img.data);
      if (i % 24 === 23) { if (it.metaEl) it.metaEl.textContent = `Making the smaller video… ${Math.round(i * 100 / frames.length)}%`; await new Promise(r => setTimeout(r)); }
    }
  } catch (err) { it.h264Why = err.message; return null; }
  const parts = wr.finish(audio && audio.length ? { n: Math.min(audio.length, Math.round(wr.frames * PJV4_RATE / PJV4_FPS)), at: i => audio[i] } : null);
  it.h264Ms = Math.round(performance.now() - t0);
  return { blob: new Blob(parts, { type: 'application/octet-stream' }), shown: frames.map(f => ({ img: f.img, delay: f.delay })) };
}
// Animated WEBP without ImageDecoder: each ANMF frame is wrapped as its own still WEBP, decoded by the
// browser, then composited (blend + dispose) onto a canvas the size of the animation.
async function decodeWebpAnim(buf) {
  const u24 = o => buf[o] | buf[o + 1] << 8 | buf[o + 2] << 16;
  const u32 = o => (u24(o) | buf[o + 3] << 24) >>> 0;
  const tag = o => String.fromCharCode(buf[o], buf[o + 1], buf[o + 2], buf[o + 3]);
  let W = 0, H = 0; const raw = [];
  for (let p = 12; p + 8 <= buf.length;) {
    const id = tag(p), len = u32(p + 4), d = p + 8;
    if (id === 'VP8X') { W = u24(d + 4) + 1; H = u24(d + 7) + 1; }
    if (id === 'ANMF') raw.push({ x: u24(d) * 2, y: u24(d + 3) * 2, w: u24(d + 6) + 1, h: u24(d + 9) + 1,
      ms: u24(d + 12), noBlend: (buf[d + 15] & 2) !== 0, dispose: (buf[d + 15] & 1) !== 0, body: buf.subarray(d + 16, d + len) });
    p = d + len + (len & 1);
  }
  if (raw.length < 2 || !W) return null;
  const chunk = (id, data) => {
    const out = new Uint8Array(8 + data.length + (data.length & 1));
    for (let i = 0; i < 4; i++) out[i] = id.charCodeAt(i);
    new DataView(out.buffer).setUint32(4, data.length, true); out.set(data, 8); return out;
  };
  const still = f => {                 // standalone WEBP: VP8X header + the frame's ALPH/VP8/VP8L chunks
    const hasAlpha = String.fromCharCode(...f.body.subarray(0, 4)) === 'ALPH';
    const x = new Uint8Array(10); x[0] = hasAlpha ? 0x10 : 0;
    x[4] = (f.w - 1) & 255; x[5] = (f.w - 1) >> 8 & 255; x[6] = (f.w - 1) >> 16;
    x[7] = (f.h - 1) & 255; x[8] = (f.h - 1) >> 8 & 255; x[9] = (f.h - 1) >> 16;
    const vp8x = chunk('VP8X', x), size = 4 + vp8x.length + f.body.length;
    const out = new Uint8Array(8 + size);
    out.set([82, 73, 70, 70]); new DataView(out.buffer).setUint32(4, size, true);
    out.set([87, 69, 66, 80], 8); out.set(vp8x, 12); out.set(f.body, 12 + vp8x.length);
    return new Blob([out], { type: 'image/webp' });
  };
  const n = raw.length, step = Math.max(1, Math.ceil(n / MAX_FRAMES));
  const cv = document.createElement('canvas'); cv.width = W; cv.height = H;
  const ctx = cv.getContext('2d'); const kept = []; let prev = null;
  for (let i = 0; i < n; i++) {
    const f = raw[i];
    if (prev && prev.dispose) ctx.clearRect(prev.x, prev.y, prev.w, prev.h);
    const bmp = await createImageBitmap(still(f));
    if (f.noBlend) ctx.clearRect(f.x, f.y, f.w, f.h);
    ctx.drawImage(bmp, f.x, f.y); bmp.close();
    if (i % step === 0) kept[i] = toCanvas(cv, W, H);
    prev = f;
  }
  return keepFrames(n, k => Math.max(20, raw[k].ms || 100), (i, d) => ({ canvas: kept[i], delay: d }));
}
function decodeGif(buf) {
  const r = new GifReader(buf);
  const n = r.numFrames(), step = Math.max(1, Math.ceil(n / MAX_FRAMES));
  const rgba = new Uint8ClampedArray(r.width * r.height * 4);
  const full = [];
  let prevInfo = null, saved = null;
  for (let i = 0; i < n; i++) {
    const info = r.frameInfo(i);
    if (prevInfo && prevInfo.disposal === 2) clearRect(rgba, r.width, prevInfo);
    if (prevInfo && prevInfo.disposal === 3 && saved) rgba.set(saved);
    if (info.disposal === 3) saved = rgba.slice();
    r.decodeAndBlitFrameRGBA(i, rgba);
    prevInfo = info;
    let canvas = null;
    if (i % step === 0) {
      canvas = document.createElement('canvas'); canvas.width = r.width; canvas.height = r.height;
      canvas.getContext('2d').putImageData(new ImageData(rgba, r.width, r.height), 0, 0);
    }
    full.push({ delay: Math.max(20, (info.delay || 10) * 10), canvas });
  }
  if (n === 1) full[0].delay = STILL_MS;
  return keepFrames(n, k => full[k].delay, (i, d) => ({ canvas: full[i].canvas, delay: d }));
}
async function decodePjv(buf) {           // raw video (Waveshare, RGB888 "PJV1" or RGB565 "PJV2"): frames for the preview, no re-encoding
  if (buf[3] === 0x33) return decodePjv3(buf);
  if (buf[3] === 0x34) {                                // long H.264 video: the page only has its start, show the still
    const inf = pjv4Info(buf);
    return [{ canvas: imgCanvas(new ImageData(inf.still, inf.sw, inf.sh)), delay: STILL_MS, pjv4: inf }];
  }
  const dv = new DataView(buf.buffer, buf.byteOffset, buf.byteLength), c565 = buf[3] === 0x32, bpp = c565 ? 2 : 3;
  const w = dv.getUint16(4, true), h = dv.getUint16(6, true), delay = dv.getUint16(8, true), n = dv.getUint32(12, true), out = [];
  for (let i = 0; i < n && 16 + (i + 1) * w * h * bpp <= buf.length; i++) {
    const img = new ImageData(w, h), p = img.data, o = 16 + i * w * h * bpp;
    if (c565) for (let q = 0, r = 0; q < w * h; q++, r += 4) {
      const v = buf[o + q * 2] | buf[o + q * 2 + 1] << 8, R = v >> 11, G = (v >> 5) & 63, B = v & 31;
      p[r] = R << 3 | R >> 2; p[r + 1] = G << 2 | G >> 4; p[r + 2] = B << 3 | B >> 2; p[r + 3] = 255;
    }
    else for (let q = 0, r = 0; q < w * h * 3; q += 3, r += 4) { p[r] = buf[o + q]; p[r + 1] = buf[o + q + 1]; p[r + 2] = buf[o + q + 2]; p[r + 3] = 255; }
    const c = document.createElement('canvas'); c.width = w; c.height = h; c.getContext('2d').putImageData(img, 0, 0);
    out.push({ canvas: c, delay });
  }
  return out;
}
async function decodePjm(buf) {           // our own full-color format, read back from the screen
  const dv = new DataView(buf.buffer, buf.byteOffset, buf.byteLength), out = [];
  for (let p = 4; p + 8 <= buf.length;) {
    const len = dv.getUint32(p, true), delay = dv.getUint16(p + 4, true);
    const bmp = await createImageBitmap(new Blob([buf.slice(p + 8, p + 8 + len)], { type: 'image/jpeg' }));
    out.push({ canvas: toCanvas(bmp, bmp.width, bmp.height), delay });
    p += 8 + len;
  }
  return out;
}
// Border = all four corners the same plain color. The box holding everything else (over up to 20 frames, so
// moving parts stay inside) plus a small margin is kept, if it is clearly smaller than the picture. Frames already
// at screen size, and those read back from a screen, are left alone.
const TRIM_DIFF = 48;                      // summed RGB difference from the border color that counts as content
function trimBorders(frames, it) {
  const w = frames[0].canvas.width, h = frames[0].canvas.height;
  if (it?.fromCard || (w === W && h === H) || (w === W * PICX && h === H * PICX)) return frames;
  const px = (c) => c.getContext('2d', { willReadFrequently: true }).getImageData(0, 0, w, h).data;
  const first = px(frames[0].canvas), at = (x, y) => (y * w + x) * 4;
  const bg = [first[0], first[1], first[2]];
  const near = (d, o) => Math.abs(d[o] - bg[0]) + Math.abs(d[o + 1] - bg[1]) + Math.abs(d[o + 2] - bg[2]) <= TRIM_DIFF;
  if (![at(w - 1, 0), at(0, h - 1), at(w - 1, h - 1)].every(o => near(first, o))) return frames;
  let x0 = w, y0 = h, x1 = -1, y1 = -1;
  const step = Math.max(1, Math.ceil(frames.length / 20));
  for (let i = 0; i < frames.length; i += step) {
    const d = i ? px(frames[i].canvas) : first;
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
      if (near(d, at(x, y))) continue;
      if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y;
    }
  }
  if (x1 < 0) return frames;                                   // nothing but border
  const m = Math.round(Math.max(x1 - x0, y1 - y0) * 0.03);
  x0 = Math.max(0, x0 - m); y0 = Math.max(0, y0 - m); x1 = Math.min(w - 1, x1 + m); y1 = Math.min(h - 1, y1 + m);
  const cw = x1 - x0 + 1, ch = y1 - y0 + 1;
  if (cw * ch > 0.8 * w * h) return frames;                    // hardly any border: keep the whole picture
  return frames.map(f => {
    const c = document.createElement('canvas'); c.width = cw; c.height = ch;
    const g = c.getContext('2d'); g.fillStyle = '#000'; g.fillRect(0, 0, cw, ch);
    g.drawImage(f.canvas, x0, y0, cw, ch, 0, 0, cw, ch);
    return { canvas: c, delay: f.delay };
  });
}
function clearRect(rgba, w, f) {
  for (let y = f.y; y < f.y + f.height; y++) rgba.fill(0, (y * w + f.x) * 4, (y * w + f.x + f.width) * 4);
}

// Scale one source frame into an ImageData of the item's size (picDims; fill = crop to cover, fit = letterbox on black).
const work = document.createElement('canvas'); work.width = W; work.height = H;
const wctx = work.getContext('2d', { willReadFrequently: true });
const workSize = (w, h) => { if (work.width !== w || work.height !== h) { work.width = w; work.height = h; } };
function scale(src, fit, raw, at = 0.5, [W, H] = picDims()) {   // at: which part Fill keeps (keepAt)
  workSize(W, H);
  const sw = src.width, sh = src.height;
  const k = fit === 'fill' ? Math.max(W / sw, H / sh) : Math.min(W / sw, H / sh);
  const dw = sw * k, dh = sh * k;
  wctx.fillStyle = '#000'; wctx.fillRect(0, 0, W, H);
  wctx.imageSmoothingEnabled = !(PICX > 1 && sw === 128 && sh === 64);   // an old 128x64 picture: every dot doubled, as the card shows it
  wctx.imageSmoothingQuality = 'high';
  if (fit !== 'fill') at = 0.5;
  wctx.drawImage(src, (W - dw) * at, (H - dh) * at, dw, dh);
  const img = wctx.getImageData(0, 0, W, H), d = img.data;
  if (raw) return img;                                         // raw video: nothing is floored
  // near-black = black (no faint glow, GIF too)
  for (let i = 0; i < d.length; i += 4) if (d[i] < BLACK_FLOOR && d[i + 1] < BLACK_FLOOR && d[i + 2] < BLACK_FLOOR) d[i] = d[i + 1] = d[i + 2] = 0;
  return img;
}

// ---------- Encoding for the screen ----------
// GIF: up to 255 colors per frame, exact, small for cartoons, text and most animated stickers. Full color
// (.pjm): JPEG per frame, for photos, gradients and video. "auto" tries GIF first and keeps it when its palette
// copies the picture closely (cartoons often have 1000+ colors only from smoothing, yet look perfect as GIF);
// otherwise full color. The preview then shows the encoded result, i.e. exactly what the screen will show.
const GIF_OK = 4.5;                        // average error (0-255 per channel) up to which GIF counts as a match
const BLACK_FLOOR = 16;                    // darker than this on every channel = black (LEDs show the faintest glow)
function gifQuant(rgba) {                  // 254 colors + exact black (letterbox bars and black stay pure black)
  const { quantize, applyPalette } = gifenc;
  const pal = quantize(rgba, 254); pal.push([0, 0, 0]);
  const idx = applyPalette(rgba, pal), BLACK = pal.length - 1;
  for (let i = 0; i < idx.length; i++) if (rgba[i * 4] + rgba[i * 4 + 1] + rgba[i * 4 + 2] === 0) idx[i] = BLACK;
  return { pal, idx };
}
function gifError(img) {                   // root-mean-square difference after palette reduction
  const d = img.data, { pal, idx } = gifQuant(d);
  let e = 0;
  for (let i = 0; i < idx.length; i++) { const c = pal[idx[i]]; e += (c[0] - d[i * 4]) ** 2 + (c[1] - d[i * 4 + 1]) ** 2 + (c[2] - d[i * 4 + 2]) ** 2; }
  return Math.sqrt(e / (idx.length * 3));
}
function gifFits(frames) {                 // checks up to 6 frames spread over the animation
  const n = frames.length, k = Math.min(6, n);
  let worst = 0;
  for (let j = 0; j < k; j++) worst = Math.max(worst, gifError(frames[Math.floor(j * n / k)].img));
  return worst <= GIF_OK;
}
// GIF like tools/gif-encode.mjs: after the first frame, pixels that look the same as what's already on the
// screen are stored as transparent (kept from the previous frame), which shrinks animations a lot.
// Returns the blob and the frames as the screen will show them.
function encodeGif(frames) {
  const { GIFEncoder } = gifenc, SAME = 10;
  const g = GIFEncoder(), W = frames[0].img.width, H = frames[0].img.height, shown = new Uint8ClampedArray(W * H * 4).fill(255), out = [];
  frames.forEach((f, n) => {
    const d = f.img.data, { pal, idx } = gifQuant(d), TRANSP = pal.length;
    pal.push([0, 0, 0]);
    for (let i = 0; i < idx.length; i++) {
      const o = i * 4;
      if (n > 0 && Math.abs(d[o] - shown[o]) + Math.abs(d[o + 1] - shown[o + 1]) + Math.abs(d[o + 2] - shown[o + 2]) <= SAME) { idx[i] = TRANSP; continue; }
      const c = pal[idx[i]]; shown[o] = c[0]; shown[o + 1] = c[1]; shown[o + 2] = c[2];
    }
    g.writeFrame(idx, W, H, { palette: pal, delay: f.delay, transparent: n > 0, transparentIndex: TRANSP, dispose: 1 });
    out.push({ img: new ImageData(shown.slice(), W, H), delay: f.delay });
  });
  g.finish();
  return { blob: new Blob([g.bytes()], { type: 'image/gif' }), shown: out };
}
// Full color: near-black made pure black first, then a 4:4:4 JPEG (jpeg-js) at high quality. The browser's own
// JPEG keeps color at half resolution, which smears reds and greens badly at 128x64.
async function encodePjm(frames) {
  const W = frames[0].img.width, H = frames[0].img.height;
  workSize(W, H);
  const parts = [new TextEncoder().encode('PJM1')], out = [];
  for (const f of frames) {
    const d = new Uint8ClampedArray(f.img.data);
    for (let i = 0; i < d.length; i += 4) if (d[i] < BLACK_FLOOR && d[i + 1] < BLACK_FLOOR && d[i + 2] < BLACK_FLOOR) d[i] = d[i + 1] = d[i + 2] = 0;
    const jpg = window['jpeg-js'].encode({ data: d, width: W, height: H }, JPEG_Q).data;
    const hdr = new DataView(new ArrayBuffer(8));
    hdr.setUint32(0, jpg.length, true); hdr.setUint16(4, Math.min(65535, Math.round(f.delay)), true);
    parts.push(new Uint8Array(hdr.buffer), jpg);
    // What the screen shows: the decoded JPEG with the screen's black floor (player.ino jpegDraw).
    const bmp = await createImageBitmap(new Blob([jpg], { type: 'image/jpeg' }));
    wctx.drawImage(bmp, 0, 0); bmp.close();
    const img = wctx.getImageData(0, 0, W, H), p = img.data;
    for (let i = 0; i < p.length; i += 4) if (p[i] < 16 && p[i + 1] < 16 && p[i + 2] < 16) p[i] = p[i + 1] = p[i + 2] = 0;
    out.push({ img, delay: f.delay });
  }
  return { blob: new Blob(parts, { type: 'application/octet-stream' }), shown: out };
}

// Raw video (.pjv, Waveshare): "PJV2", u16 width, u16 height, u16 frame ms, u16 0, u32 frames, then RGB565 frames (little-endian,
// a third smaller than the older "PJV1" RGB888 files, which the card still plays).
function encodePjv(frames, audio) {   // 128x64 only (a 256x128 wall gets H.264)
    // audio: optional Int16Array, 24 kHz mono, appended as "AUD1", u32 samples, u32 rate, PCM
  const parts = [], h = new DataView(new ArrayBuffer(16));
  new TextEncoder().encodeInto('PJV2', new Uint8Array(h.buffer));
  h.setUint16(4, W, true); h.setUint16(6, H, true); h.setUint16(8, Math.round(frames[0].delay), true); h.setUint32(12, frames.length, true);
  parts.push(new Uint8Array(h.buffer));
  for (const f of frames) {
    const d = f.img.data, o = new Uint16Array(W * H);   // typed array = the phone's byte order, little-endian on every phone/PC
    for (let i = 0, q = 0; i < d.length; i += 4, q++) o[q] = (Math.round(d[i] * 31 / 255) << 11) | (Math.round(d[i + 1] * 63 / 255) << 5) | Math.round(d[i + 2] * 31 / 255);
    parts.push(o);
  }
  if (audio && audio.length) {
    const ah = new DataView(new ArrayBuffer(12));
    new TextEncoder().encodeInto('AUD1', new Uint8Array(ah.buffer)); ah.setUint32(4, audio.length, true); ah.setUint32(8, AUDIO_RATE, true);
    parts.push(new Uint8Array(ah.buffer), new Uint8Array(audio.buffer, audio.byteOffset, audio.byteLength));   // little-endian on every phone/PC
  }
  return { blob: new Blob(parts, { type: 'application/octet-stream' }), shown: frames.map(f => ({ img: f.img, delay: f.delay })) };
}

// ---------- H.264 video ("Smaller video"; offered when /api/info says h264: Waveshare, and WF2 from 1.1.7) ----------
// "PJV3" = the PJV header (w, h, frame ms, frames), u32 stream bytes, an H.264 constrained-baseline Annex-B stream, then
// the same optional AUD1 sound. Made in the page by minih264 (WebAssembly): I420 that we fill ourselves with
// full-range BT.601 (the card converts back with the same numbers), constant quantizer,
// an IDR every H264_GOP frames. it.h264x2 (Waveshare) encodes at 256x128 (each pixel doubled) so the half-size colour planes are one
// per panel pixel: no colour smear on edges; it.h264x2 === false (WF2) encodes 128x64. null (with it.h264Why) when this
// browser can't: the caller sends raw (Waveshare) or GIF / full color (WF2).
const H264_QP = 20, H264_GOP = 48;   // QP 20 here looks like x264's 22 (Hog OK'd that by eye)
// WF2 (1x, 128x64): QP 16, sharper for ~40% more bytes (it has no RAM for 2x). Measured on 3 test clips: QP 20 -> 16 =
// +3.5 dB, 25-52 -> 35-74 KB/s, biggest frame under 5 KB.
const H264_QP1 = 16, h264Qp = (x2) => x2 ? H264_QP : H264_QP1;
const itX2 = (it) => it.h264x2 !== false && !it.both;   // for two panels the video has one dot per LED, as on a WF2: twice the size of 256x64 is more than the card can decode in time
// The encoder is minih264 compiled to WebAssembly (tools/pjh264/, ~70 KB): it works on the card's plain-http page,
// where browsers hide their own VideoEncoder (https only). The card serves a copy (/pjh264.wasm, no internet needed);
// otherwise it comes from the website.
let pjh264Bytes = null;
async function loadH264() {                            // a fresh encoder every time: two videos made at once must not share one (it keeps the last picture)
  if (pjh264Bytes) return (await WebAssembly.instantiate(pjh264Bytes)).instance.exports;
  for (const u of [location.protocol === 'file:' ? null : '/pjh264.wasm', typeof SITE === 'string' ? SITE + 'app/pjh264.wasm' : null]) {
    if (!u) continue;
    try {
      const r = await fetch(u); if (!r.ok) continue;
      const bytes = await r.arrayBuffer(), e = (await WebAssembly.instantiate(bytes)).instance.exports;
      pjh264Bytes = bytes;
      return e;
    } catch (e) { console.warn('H.264 encoder', u, e); }
  }
  return null;
}
async function encodeH264(frames, audio, it = {}) {
  if (!('WebAssembly' in window)) { it.h264Why = 'this browser can’t run the video encoder'; return null; }
  const e = await loadH264();
  if (!e) { it.h264Why = 'couldn’t load the video encoder'; return null; }
  const t0 = performance.now(), X2 = itX2(it), [EW, EH] = it.both || (X2 ? [2 * W, 2 * H] : [W, H]), FS = EW * EH * 3 / 2, delay = Math.round(frames[0].delay);
  const inp = e.pj_init(EW, EH, H264_GOP);
  if (!inp) { it.h264Why = 'the video encoder failed to start'; return null; }
  const chunks = [];
  for (let i = 0; i < frames.length; i++) {
    new Uint8Array(e.memory.buffer, inp, FS).set(toI420(frames[i].img.data, EW, EH, X2 && frames[i].img.width === W));   // memory may grow: make the view each time
    const n = e.pj_encode(h264Qp(X2), 0);
    if (n <= 0) { it.h264Why = 'the video encoder failed'; return null; }
    chunks.push(new Uint8Array(e.memory.buffer, e.pj_out(), n).slice());
    if (i % 24 === 23) { if (it.metaEl) it.metaEl.textContent = `Making the smaller video… ${Math.round(i * 100 / frames.length)}%`; await new Promise(r => setTimeout(r)); }
  }
  const sb = chunks.reduce((a, c) => a + c.length, 0), h = new DataView(new ArrayBuffer(20));
  new TextEncoder().encodeInto('PJV3', new Uint8Array(h.buffer));
  h.setUint16(4, EW, true); h.setUint16(6, EH, true); h.setUint16(8, delay, true); h.setUint32(12, frames.length, true); h.setUint32(16, sb, true);
  const parts = [new Uint8Array(h.buffer), ...chunks];
  if (audio && audio.length) {
    const ah = new DataView(new ArrayBuffer(12));
    new TextEncoder().encodeInto('AUD1', new Uint8Array(ah.buffer)); ah.setUint32(4, audio.length, true); ah.setUint32(8, AUDIO_RATE, true);
    parts.push(new Uint8Array(ah.buffer), new Uint8Array(audio.buffer, audio.byteOffset, audio.byteLength));
  }
  it.h264Ms = Math.round(performance.now() - t0);
  console.log(`H.264: ${frames.length} frames, ${sb} bytes, QP ${h264Qp(X2)}, ${it.h264Ms} ms`);
  return { blob: new Blob(parts, { type: 'application/octet-stream' }), shown: frames.map(f => ({ img: f.img, delay: f.delay })) };
}
// ==== PJV4 begin (no page code in here: tools/make-pjv4.mjs runs this part in Node too) ====
// "PJV4" = long H.264 video, read by the board a bit at a time (player.ino playPjv4 has the byte layout): a 32-byte
// header, an RGB565 still (the page shows it when it reads the video back; 128x64, for two panels the video's size), then chunks of 48 frames (2 s,
// each starts with a key frame) with their own sound next to them, IMA ADPCM (4 bits a sample: a quarter of PCM).
const toLin = new Float32Array(256).map((_, i) => { const c = i / 255; return c <= 0.04045 ? c / 12.92 : ((c + 0.055) / 1.055) ** 2.4; });
const fromLinTab = new Uint8Array(4096).map((_, i) => { const v = i / 4095; return Math.round(255 * (v <= 0.0031308 ? v * 12.92 : 1.055 * v ** (1 / 2.4) - 0.055)); });
const PJV4_CHUNK = 48, PJV4_FPS = 24, PJV4_RATE = 24000, PJV4_HDR = 32 + 128 * 64 * 2;
const IMA_STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107,
  118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166,
  1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630,
  9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767];
const IMA_IDX = [-1, -1, -1, -1, 2, 4, 6, 8];
function imaEncode(at, from, n, st) {        // at(i) = 16-bit sample i; st.idx carries the step size from chunk to chunk
  const out = new Uint8Array(4 + ((n + 1) >> 1));
  let pred = n ? at(from) : 0, idx = st.idx || 0;
  out[0] = pred & 255; out[1] = (pred >> 8) & 255; out[2] = idx;
  for (let i = 0; i < n; i++) {
    let d = at(from + i) - pred, c = 0, step = IMA_STEP[idx], vd = step >> 3;
    if (d < 0) { c = 8; d = -d; }
    if (d >= step) { c |= 4; d -= step; vd += step; } step >>= 1;
    if (d >= step) { c |= 2; d -= step; vd += step; } step >>= 1;
    if (d >= step) { c |= 1; vd += step; }
    pred += c & 8 ? -vd : vd; pred = pred < -32768 ? -32768 : pred > 32767 ? 32767 : pred;
    idx += IMA_IDX[c & 7]; idx = idx < 0 ? 0 : idx > 88 ? 88 : idx;
    out[4 + (i >> 1)] |= c << ((i & 1) * 4);
  }
  st.idx = idx;
  return out;
}
// RGBA bytes -> I420 at ew x eh (full-range BT.601). x2: rgba is 128x64 and every pixel is doubled; else it is ew x eh.
function toI420(rgba, ew, eh, x2) {
  const sw = x2 ? 128 : ew;
  const out = new Uint8Array(ew * eh * 3 / 2), Up = ew * eh, Vp = Up + ew * eh / 4;
  const cl = v => v < 0 ? 0 : v > 255 ? 255 : Math.round(v);
  for (let y = 0; y < eh; y++) for (let x = 0; x < ew; x++) {
    const q = ((x2 ? y >> 1 : y) * sw + (x2 ? x >> 1 : x)) * 4;
    out[y * ew + x] = cl(0.299 * rgba[q] + 0.587 * rgba[q + 1] + 0.114 * rgba[q + 2]);
  }
  for (let y = 0; y < eh / 2; y++) for (let x = 0; x < ew / 2; x++) {
    let u = 0, v = 0, k = 0;
    for (let b = x2 ? y : 2 * y; b <= (x2 ? y : 2 * y + 1); b++) for (let a = x2 ? x : 2 * x; a <= (x2 ? x : 2 * x + 1); a++, k++) {
      const q = (b * sw + a) * 4;
      u += -0.168736 * rgba[q] - 0.331264 * rgba[q + 1] + 0.5 * rgba[q + 2]; v += 0.5 * rgba[q] - 0.418688 * rgba[q + 1] - 0.081312 * rgba[q + 2];
    }
    out[Up + y * ew / 2 + x] = cl(u / k + 128); out[Vp + y * ew / 2 + x] = cl(v / k + 128);
  }
  return out;
}
// Frames go in one at a time (add), so a whole film never sits in memory: each finished chunk is handed to pack()
// (a Blob in the page, a Buffer in Node). finish(audio) adds the sound (audio.at(i) = 16-bit sample, audio.n) and
// returns the file's parts in order.
const pjv4Still = (w, h) => (w === 256 && h === 64) || (w === 128 && h === 128) ? [w, h] : [128, 64];   // size of the still
class Pjv4Writer {
  constructor(enc, { x2 = true, both = null, qp = 20, pack = parts => parts } = {}) {   // both: [w, h] of a video for two panels
    this.e = enc; this.x2 = x2; this.qp = qp; this.pack = pack;
    [this.EW, this.EH] = both || (x2 ? [256, 128] : [128, 64]);
    this.inp = enc.pj_init(this.EW, this.EH, PJV4_CHUNK);
    if (!this.inp) throw new Error('the video encoder failed to start');
    this.chunks = []; this.cur = []; this.frames = 0; this.thumb = null; this.bytes = 0;
  }
  add(rgba) {                                       // 128x64, 256x128 (kept as it is, x2 only) or the size for two panels
    const big = this.x2 && rgba.length > 128 * 64 * 4, FS = this.EW * this.EH * 3 / 2;
    new Uint8Array(this.e.memory.buffer, this.inp, FS).set(toI420(rgba, this.EW, this.EH, this.x2 && !big));   // memory may grow: a new view each time
    const n = this.e.pj_encode(this.qp, 0);
    if (n <= 0) throw new Error('the video encoder failed');
    this.cur.push(new Uint8Array(this.e.memory.buffer, this.e.pj_out(), n).slice());
    if (!this.frames || this.frames === 72) this.thumb = big ? hq2x(rgba, 0) : rgba.slice();   // the page's still: 3 s in
    this.frames++;
    if (this.cur.length === PJV4_CHUNK) this.flush();
  }
  flush() {
    if (!this.cur.length) return;
    const vb = this.cur.reduce((a, c) => a + c.length, 0);
    this.chunks.push({ video: this.pack(this.cur), vb, nf: this.cur.length });
    this.bytes += vb; this.cur = [];
  }
  finish(audio) {
    this.flush();
    const parts = this.head(audio), st = { idx: 0 };
    let f = 0;
    for (const c of this.chunks) { parts.push(...this.chunkParts(c, f, audio, st)); f += c.nf; }
    return parts;
  }
  head(audio, nChunks = this.chunks.length) {        // 32-byte header + the still (frames: this.frames)
    const N = pjv4Still(this.EW, this.EH).reduce((a, b) => a * b), h = new DataView(new ArrayBuffer(32)), parts = [new Uint8Array(h.buffer)];
    [80, 74, 86, 52].forEach((c, i) => h.setUint8(i, c));   // "PJV4"
    h.setUint16(4, this.EW, true); h.setUint16(6, this.EH, true); h.setUint32(8, Math.round(1e6 / PJV4_FPS), true);
    h.setUint32(12, this.frames, true); h.setUint32(16, audio && audio.n ? PJV4_RATE : 0, true); h.setUint32(20, nChunks, true);
    h.setUint32(24, 32 + N * 2, true);
    const th = new Uint8Array(N * 2), t = this.thumb || new Uint8Array(N * 4);
    for (let q = 0; q < N; q++) { const v = (Math.round(t[q * 4] * 31 / 255) << 11) | (Math.round(t[q * 4 + 1] * 63 / 255) << 5) | Math.round(t[q * 4 + 2] * 31 / 255); th[q * 2] = v & 255; th[q * 2 + 1] = v >> 8; }
    parts.push(th);
    return parts;
  }
  chunkParts(c, f, audio, st) {                       // one chunk (its first frame is frame f) with its sound; chunks go in order (st carries the sound state)
    const s0 = Math.min(audio ? audio.n : 0, Math.round(f * PJV4_RATE / PJV4_FPS)), s1 = Math.min(audio ? audio.n : 0, Math.round((f + c.nf) * PJV4_RATE / PJV4_FPS));
    const snd = s1 > s0 ? imaEncode(audio.at, s0, s1 - s0, st) : null;
    const ch = new DataView(new ArrayBuffer(16));
    ch.setUint32(0, c.vb, true); ch.setUint32(4, c.nf, true); ch.setUint32(8, snd ? s1 - s0 : 0, true); ch.setUint32(12, snd ? snd.length : 0, true);
    return snd ? [new Uint8Array(ch.buffer), c.video, snd] : [new Uint8Array(ch.buffer), c.video];
  }
}
function hq2x(src, sharp, W = 128, H = 64) {       // 256x128 RGBA -> 128x64 RGBA (or 2W x 2H -> W x H): 2x2 average in linear light, then a light unsharp mask
  const lin = new Float32Array(W * H * 3), out = new Uint8ClampedArray(W * H * 4), R = W * 8;   // R: bytes in a row of src
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const o = y * 2 * R + x * 8, j = (y * W + x) * 3;
    for (let c = 0; c < 3; c++) lin[j + c] = (toLin[src[o + c]] + toLin[src[o + 4 + c]] + toLin[src[o + R + c]] + toLin[src[o + R + 4 + c]]) / 4;
  }
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) for (let c = 0; c < 3; c++) {
    let sm = 0, w = 0;
    for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) {
      const yy = y + dy, xx = x + dx; if (yy < 0 || yy >= H || xx < 0 || xx >= W) continue;
      const wt = (dx ? 1 : 2) * (dy ? 1 : 2); sm += lin[(yy * W + xx) * 3 + c] * wt; w += wt;
    }
    const v = lin[(y * W + x) * 3 + c], v2 = v + sharp * (v - sm / w);
    out[(y * W + x) * 4 + c] = fromLinTab[Math.max(0, Math.min(4095, Math.round(v2 * 4095)))];
  }
  for (let q = 3; q < out.length; q += 4) out[q] = 255;
  return out;
}
function pjv4Info(buf) {                              // header + still of a PJV4 (only its start needed: PJV4_HDR bytes, pjv4Start for two panels)
  const dv = new DataView(buf.buffer, buf.byteOffset, buf.byteLength);
  const w = dv.getUint16(4, true), h = dv.getUint16(6, true), [sw, sh] = pjv4Still(w, h), still = new Uint8ClampedArray(sw * sh * 4);
  for (let q = 0; q < sw * sh && 32 + q * 2 + 1 < buf.length; q++) {
    const v = buf[32 + q * 2] | buf[33 + q * 2] << 8, R = v >> 11, G = (v >> 5) & 63, B = v & 31;
    still[q * 4] = R << 3 | R >> 2; still[q * 4 + 1] = G << 2 | G >> 4; still[q * 4 + 2] = B << 3 | B >> 2; still[q * 4 + 3] = 255;
  }
  return { w, h, sw, sh, frameUs: dv.getUint32(8, true), frames: dv.getUint32(12, true), rate: dv.getUint32(16, true), still };
}
// ==== PJV4 end ====
// PJV3 read back from the card: decoded with WebCodecs for the preview (colour converted with the card's own math).
// A "Smaller video" (PJV3) read back from the card: the browser's own VideoDecoder where there is one (https pages),
// else tinyh264 in WebAssembly (tools/pjh264dec/; the card's page is plain http, where VideoDecoder is hidden).
let pjh264dec = null;
async function loadH264Dec() {
  if (pjh264dec) return pjh264dec;
  if (!('WebAssembly' in window) || typeof SITE !== 'string') return null;
  try {
    const r = await fetch(SITE + 'app/pjh264dec.wasm'); if (!r.ok) return null;
    let mem = null;
    const { instance } = await WebAssembly.instantiate(await r.arrayBuffer(), { a: {
      a: (want) => { want >>>= 0; try { mem.grow(Math.ceil((want - mem.buffer.byteLength) / 65536)); return 1; } catch (e) { return 0; } },   // resize_heap
      b: (d, s, n) => { new Uint8Array(mem.buffer).copyWithin(d, s, s + n); } } });                                                          // memcpy_big
    const x = instance.exports; mem = x.c; x.d();
    return pjh264dec = { mem, init: x.e, malloc: x.f, free: x.g, decode: x.h, shutdown: x.i, alloc: x.j, release: x.k };
  } catch (e) { console.warn('H.264 preview decoder', e); return null; }
}
async function decodePjv3(buf) {
  const dv = new DataView(buf.buffer, buf.byteOffset, buf.byteLength);
  const ew = dv.getUint16(4, true), eh = dv.getUint16(6, true), delay = dv.getUint16(8, true), sb = dv.getUint32(16, true);
  const [PW, PH] = bothDims(ew, eh) ? [ew, eh] : [W, H], X2 = ew === 2 * PW;
  const blank = () => { const c = document.createElement('canvas'); c.width = PW; c.height = PH; return [{ canvas: c, delay: STILL_MS }]; };
  const s = buf.subarray(20, 20 + sb), starts = [];
  for (let i = 0; i + 3 < s.length; i++) if (s[i] === 0 && s[i + 1] === 0 && (s[i + 2] === 1 || (s[i + 2] === 0 && s[i + 3] === 1))) { starts.push(i); i += 2; }
  const aus = []; let from = 0;                       // access units: everything up to and including each slice NAL
  for (let k = 0; k < starts.length; k++) {
    const o = starts[k], hdr = s[o + 2] === 1 ? o + 3 : o + 4, t = s[hdr] & 31;
    if (t === 1 || t === 5) { const end = k + 1 < starts.length ? starts[k + 1] : s.length; aus.push({ data: s.slice(from, end), key: t === 5 }); from = end; }
  }
  const out = [];
  const toFrame = (Yp, Ys, Up, Vp, Cs, Ci) => {       // planes: Y (stride Ys), U/V (stride Cs, step Ci: 1 = I420, 2 = NV12)
    const img = new ImageData(PW, PH), p = img.data, yAt = (x, y) => Yp[y * Ys + x];
    for (let y = 0; y < PH; y++) for (let x = 0; x < PW; x++) {
      const sx = X2 ? 2 * x : x, sy = X2 ? 2 * y : y;
      const yy = X2 ? (yAt(sx, sy) + yAt(sx + 1, sy) + yAt(sx, sy + 1) + yAt(sx + 1, sy + 1) + 2) >> 2 : yAt(sx, sy);
      const c = (sy >> 1) * Cs + (sx >> 1) * Ci, u = Up[c] - 128, v = Vp[c] - 128, o = (y * PW + x) * 4;
      p[o] = yy + ((359 * v) >> 8); p[o + 1] = yy - ((88 * u + 183 * v) >> 8); p[o + 2] = yy + ((454 * u) >> 8); p[o + 3] = 255;
    }
    out.push({ canvas: imgCanvas(img), delay });
  };
  if ('VideoDecoder' in window) {
    const got = [];
    const dec = new VideoDecoder({ output: f => got.push(f), error: e => console.warn('H.264 preview', e) });
    try {
      dec.configure({ codec: 'avc1.42E01F', optimizeForLatency: true });
      aus.forEach((a, i) => dec.decode(new EncodedVideoChunk({ type: a.key ? 'key' : 'delta', timestamp: i * delay * 1000, data: a.data })));
      await dec.flush(); dec.close();
    } catch (e) { console.warn('H.264 preview failed', e); }
    for (const f of got) {
      const b = new Uint8Array(f.allocationSize()), lay = await f.copyTo(b), fmt = f.format; f.close();
      if (fmt === 'NV12') toFrame(b.subarray(lay[0].offset), lay[0].stride, b.subarray(lay[1].offset), b.subarray(lay[1].offset + 1), lay[1].stride, 2);
      else toFrame(b.subarray(lay[0].offset), lay[0].stride, b.subarray(lay[1].offset), b.subarray(lay[2].offset), lay[1].stride, 1);
    }
    if (out.length) return out;
  }
  const d = await loadH264Dec();
  if (!d) return blank();
  const st = d.alloc(), pw = d.malloc(4), ph = d.malloc(4), pp = d.malloc(4);
  let bufp = 0, bufn = 0;
  try {
    d.init(st, 0);
    for (let i = 0; i < aus.length; i++) {
      const a = aus[i].data;
      if (a.length > bufn) { if (bufp) d.free(bufp); bufn = a.length + 65536; bufp = d.malloc(bufn); }
      new Uint8Array(d.mem.buffer).set(a, bufp);              // memory may grow: fresh views each time
      if (d.decode(st, bufp, a.length, pp, pw, ph) !== 1) continue;   // 1 = a picture is ready
      const v32 = new Int32Array(d.mem.buffer), w = v32[pw >> 2], h = v32[ph >> 2], pic = v32[pp >> 2] >>> 0;
      if (w !== ew || h !== eh) continue;
      const m = new Uint8Array(d.mem.buffer), Y = m.subarray(pic), U = m.subarray(pic + w * h), V = m.subarray(pic + w * h * 5 / 4);
      toFrame(Y, w, U, V, w >> 1, 1);
      if (i % 24 === 23) await new Promise(r => setTimeout(r));
    }
  } catch (e) { console.warn('H.264 preview failed', e); }
  finally { try { d.shutdown(st); d.release(st); if (bufp) d.free(bufp); d.free(pw); d.free(ph); d.free(pp); } catch (e) {} }
  return out.length ? out : blank();
}
