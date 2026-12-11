// H.264 A/B test on the Waveshare board over WiFi (Node 18+, no packages).
//   node tools/h264-ab.mjs backup  <ip> <dir>      save the board's show + every picture it uses into <dir>
//   node tools/h264-ab.mjs load    <ip> <dir>      replace the show with every .pjv in <dir> (name order), timing each upload
//   node tools/h264-ab.mjs measure <ip> <dir>      play each .pjv alone and read /api/info "vid" (fps, decode time, CPU, RAM)
//   node tools/h264-ab.mjs show    <ip> <dir>      show list = every .pjv in <dir> in name order, then play
//   node tools/h264-ab.mjs restore <ip> <dir>      put a backup made by "backup" back (pictures + show)
// Results go to <dir>/results.csv. The board only takes uploads from its own address (curl-style Host = its IP is fine).
import fs from 'node:fs';
import path from 'node:path';

const [cmd, ip, dir] = process.argv.slice(2);
if (!cmd || !ip || !dir) { console.error('usage: node tools/h264-ab.mjs backup|load|measure|show|restore <ip> <dir>'); process.exit(1); }
const base = `http://${ip}`;
const sleep = ms => new Promise(r => setTimeout(r, ms));
const info = async () => (await fetch(base + '/api/info')).json();
const pjvs = () => fs.readdirSync(dir).filter(f => /\.pjv$/i.test(f)).sort();
const showOf = names => names.map(n => `pic\t0\t${n}\t@`).join('\n') + '\n';

async function clear() {
  for (let i = 0; i < 40; i++) { const r = await fetch(base + '/api/clear', { method: 'POST' }); if (r.ok) return; await sleep(250); }
  throw new Error('board stayed busy');
}
async function put(name, bytes) {
  const t = Date.now();
  const r = await fetch(base + '/api/put', { method: 'POST', headers: { 'X-Name': name, 'X-Size': String(bytes.length), 'Content-Type': 'application/octet-stream' }, body: bytes });
  const txt = await r.text();
  if (!r.ok) throw new Error(`${name}: ${txt}`);
  return Date.now() - t;
}
async function setShow(text) {
  let r = await fetch(base + '/api/show', { method: 'POST', headers: { 'Content-Type': 'text/plain' }, body: text });
  if (!r.ok) throw new Error('show: ' + await r.text());
  r = await fetch(base + '/api/play', { method: 'POST' });
  if (!r.ok) throw new Error('play: ' + await r.text());
}

const i0 = await info();
console.log(`board ${i0.id} fw ${i0.fw}, video store ${(i0.vused / 1048576).toFixed(1)} of ${(i0.vtotal / 1048576).toFixed(1)} MB used`);
if (cmd === 'backup') {
  fs.mkdirSync(dir, { recursive: true });
  const show = await (await fetch(base + '/api/show')).text();
  fs.writeFileSync(path.join(dir, 'show.txt'), show);
  for (const line of show.split('\n')) {
    const f = line.split('\t'); if (f[0] !== 'pic' || !f[2]) continue;
    const b = Buffer.from(await (await fetch(base + '/api/file?name=' + encodeURIComponent(f[2]))).arrayBuffer());
    fs.writeFileSync(path.join(dir, f[2]), b); console.log(`saved ${f[2]} ${b.length} bytes`);
  }
} else if (cmd === 'load') {
  await clear();
  const rows = ['file,bytes,upload_ms,KB_per_s'];
  for (const n of pjvs()) {
    const b = fs.readFileSync(path.join(dir, n)), ms = await put(n, b);
    rows.push(`${n},${b.length},${ms},${Math.round(b.length / 1.024 / ms)}`); console.log(rows.at(-1));
  }
  fs.writeFileSync(path.join(dir, 'upload.csv'), rows.join('\n') + '\n');
  await setShow(showOf(pjvs()));
} else if (cmd === 'measure') {
  const rows = ['file,fmt,bytes,frames,fps,late,decode_avg_us,decode_max_us,cpu_pct,decoder_ram_internal,decoder_ram_psram,errors,heap_free,block'];
  for (const n of pjvs()) {
    await setShow(showOf([n]));
    let v = null;
    for (let t = 0; t < 60; t++) {                     // the board fills "vid" when the clip finishes (8 s or more)
      await sleep(1000);
      const i = await info();
      if (i.vid && i.vid.name === n && i.vid.frames) { v = i.vid; v.heap = i.heap; v.block = i.block; break; }
    }
    if (!v) { console.log(`${n}: no result`); rows.push(`${n},,,,,,,,,,,,,`); continue; }
    rows.push([n, v.fmt, v.bytes, v.frames, (v.frames * 1000 / v.ms).toFixed(1), v.late, v.decAvgUs, v.decMaxUs, (v.cpuPm / 10).toFixed(1), v.decInt, v.decPs, v.errs, v.heap, v.block].join(','));
    console.log(rows.at(-1));
  }
  fs.writeFileSync(path.join(dir, 'results.csv'), rows.join('\n') + '\n');
  await setShow(showOf(pjvs()));
} else if (cmd === 'show') {
  await setShow(showOf(pjvs()));
} else if (cmd === 'restore') {
  const show = fs.readFileSync(path.join(dir, 'show.txt'), 'utf8');
  await clear();
  for (const line of show.split('\n')) {
    const f = line.split('\t'); if (f[0] !== 'pic' || !f[2]) continue;
    const b = fs.readFileSync(path.join(dir, f[2])); await put(f[2], b); console.log(`put back ${f[2]}`);
  }
  await setShow(show);
}
console.log('done');
