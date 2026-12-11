// Proves (or disproves) that the board's H.264 decoder gives the right pictures for a WHOLE clip, twice through
// (as the player loops it): ffmpeg decodes the same stream on the PC, the board decodes it in /api/h264bench?crcs=1,
// and the luma CRC32 of every picture is compared (Node 18+, ffmpeg on PATH; build 7 or later on the board).
//   node tools/h264-crc.mjs <ip> <file.pjv> [name on the board]     (name defaults to the file name)
//   node tools/h264-crc.mjs --local <file.pjv>                        (ffmpeg CRCs only)
import { spawnSync } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';

const args = process.argv.slice(2);
const local = args[0] === '--local';
const [ip, file, nameArg] = local ? [null, args[1], null] : args;
if (!file) { console.error('usage: node tools/h264-crc.mjs <ip> <file.pjv> [name] | --local <file.pjv>'); process.exit(1); }

const T = new Int32Array(256).map((_, n) => { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ (c >>> 1) : c >>> 1; return c; });
const crc32 = (b, s, e) => { let c = -1; for (let i = s; i < e; i++) c = T[(c ^ b[i]) & 255] ^ (c >>> 8); return ((c ^ -1) >>> 0).toString(16).padStart(8, '0'); };

const b = fs.readFileSync(file);
if (b.toString('latin1', 0, 4) !== 'PJV3') { console.error('not a PJV3 (H.264) file'); process.exit(1); }
const w = b.readUInt16LE(4), h = b.readUInt16LE(6), sb = b.readUInt32LE(16);
const r = spawnSync('ffmpeg', ['-v', 'error', '-f', 'h264', '-i', '-', '-fps_mode', 'passthrough', '-f', 'rawvideo', '-'], { input: b.subarray(20, 20 + sb), maxBuffer: 1 << 29 });
if (r.status) { console.error(String(r.stderr)); process.exit(1); }
const fsz = w * h * 3 / 2, n = r.stdout.length / fsz;
if (n !== Math.floor(n)) { console.error(`ffmpeg output is not ${w}x${h} 4:2:0 (${r.stdout.length} bytes)`); process.exit(1); }
const ref = [];
for (let i = 0; i < n; i++) ref.push(crc32(r.stdout, i * fsz, i * fsz + w * h));
if (local) { console.log(ref.join('\n')); process.exit(0); }

const name = nameArg || path.basename(file);
const j = await (await fetch(`http://${ip}/api/h264bench?name=${encodeURIComponent(name)}&crcs=1`, { method: 'POST' })).json();
if (!j.crc) { console.error('board answered:', JSON.stringify(j)); process.exit(1); }
const bad = [];
for (let i = 0; i < Math.max(n, j.crc.length); i++) if (ref[i] !== j.crc[i]) bad.push(i);
console.log(`${name}: ${w}x${h}, ffmpeg ${n} pictures, board ${j.crc.length} (decode avg ${j.avgUs} us, max ${j.maxUs} us)`);
console.log(`  pass 1 vs ffmpeg: ${bad.length ? `${bad.length} pictures DIFFER, first at frame ${bad[0]} (frames ${bad.slice(0, 12).join(', ')}${bad.length > 12 ? ', ...' : ''})` : 'every picture matches'}`);
console.log(`  pass 2 vs pass 1: ${j.pass2Diff ? `${j.pass2Diff} pictures DIFFER (the decoder is not reset properly when the clip loops)` : 'every picture matches'}`);
if (j.sizeBad) console.log(`  ${j.sizeBad} pictures came back with the wrong size (the player would not draw them)`);
