// Replace all pictures on a card over WiFi, using the same API as the phone page's "Send" button.
// Usage: node tools/upload-to-card.mjs <card-ip> <folder-or-gif-or-pjv>...  (.pjv videos go to /api/put: Waveshare)
import fs from 'node:fs';
import path from 'node:path';

const [ip, ...inputs] = process.argv.slice(2);
if (!ip || !inputs.length) { console.error('usage: node upload-to-card.mjs <card-ip> <folder-or-gif>...'); process.exit(1); }
const base = `http://${ip}`;
const files = inputs.flatMap(p => fs.statSync(p).isDirectory()
  ? fs.readdirSync(p).filter(f => /\.(gif|pjm|pjv)$/.test(f)).sort().map(f => path.join(p, f)) : [p]);

const info = await (await fetch(`${base}/api/info`)).json();
console.log(`Card fw ${info.fw}, ${info.files} pictures, heap ${info.heap}`);
for (let tries = 0; ; tries++) {
  const r = await fetch(`${base}/api/clear`, { method: 'POST' });
  if (r.ok) break;
  if (r.status !== 503 || tries > 40) throw new Error(`clear failed: ${r.status} ${await r.text()}`);
  await new Promise(res => setTimeout(res, 300));
}
let n = 0, bytes = 0;
const sent = [];
const t0 = Date.now();
for (const f of files) {
  const name = String(++n).padStart(2, '0') + '-' + path.basename(f).slice(0, 20);
  const size = fs.statSync(f).size; bytes += size;
  let r;
  if (/\.pjv$/i.test(f)) {                          // videos (Waveshare): raw body to /api/put, streamed from disk (can be 100+ MB)
    const t1 = Date.now();
    r = await fetch(`${base}/api/put`, { method: 'POST', body: await fs.openAsBlob(f), headers: { 'Content-Type': 'application/octet-stream', 'X-Name': name, 'X-Size': String(size) } });
    console.log(`     ${(size / 1024 / ((Date.now() - t1) / 1000)).toFixed(0)} KB/s`);
  } else {
    const fd = new FormData();
    fd.append('file', new Blob([fs.readFileSync(f)], { type: 'image/gif' }), name.endsWith('.gif') ? name : name + '.gif');
    r = await fetch(`${base}/api/upload`, { method: 'POST', body: fd });
  }
  console.log(`${String(n).padStart(3)}/${files.length} ${r.ok ? 'ok ' : 'ERR'} ${(size / 1024).toFixed(0).padStart(4)} KB ${path.basename(f)}${r.ok ? '' : ' -> ' + await r.text()}`);
  if (!r.ok) break;
  sent.push(/\.pjv$/i.test(f) ? name : name.endsWith('.gif') ? name : name + '.gif');
}
// The show list: one picture line per uploaded file (the card plays only what the list names).
await fetch(`${base}/api/show`, { method: 'POST', headers: { 'Content-Type': 'text/plain' }, body: sent.map(nm => `pic\t0\t${nm}`).join('\n') + '\n' });
await fetch(`${base}/api/play`, { method: 'POST' });
const after = await (await fetch(`${base}/api/info`)).json();
console.log(`Done: ${after.files} pictures, ${(bytes / 1048576).toFixed(2)} MB in ${((Date.now() - t0) / 1000).toFixed(0)} s, card heap ${after.heap}`);
