// Re-filter an existing .pjv (e.g. one made by the phone) with the steady-background filter, to try settings.
// Usage: node tools/pjv-filter.mjs in.pjv out.pjv [stab=8]   (stab 0 = off; compares by flicker: node tools/video-flicker.mjs f.pjv pjv)
import fs from 'node:fs';
const src = fs.readFileSync(process.argv[2]), stab = +(process.argv[4] ?? 8);
const n = src.readUInt32LE(12), FB = 128 * 64 * 3, frames = [];
for (let i = 0; i < n; i++) frames.push(Uint8Array.from(src.subarray(16 + i * FB, 16 + (i + 1) * FB)));
// same math as make-video.mjs stabilise() (copied: that file runs a conversion when imported)
for (let i = 1; i < n; i++) {
  const a = frames[i - 1], b = frames[i];
  for (let q = 0; q < b.length; q += 3) {
    const d = Math.max(Math.abs(b[q] - a[q]), Math.abs(b[q + 1] - a[q + 1]), Math.abs(b[q + 2] - a[q + 2]));
    if (stab <= 0 || d >= 3 * stab) continue;
    const k = d <= stab ? 0 : (d - stab) / (2 * stab);
    for (let c = 0; c < 3; c++) b[q + c] = Math.round(a[q + c] + (b[q + c] - a[q + c]) * k);
  }
}
fs.writeFileSync(process.argv[3], Buffer.concat([src.subarray(0, 16), ...frames.map(f => Buffer.from(f))]));
console.log('filtered', n, 'frames, stab', stab);
