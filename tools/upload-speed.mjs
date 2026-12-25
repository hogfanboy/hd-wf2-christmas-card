// Upload speed test: times the form upload (/api/upload) against the raw-body upload (/api/put) on one card.
// The card's own pictures and show are left as they are (the test file is removed at the end).
// Usage: node tools/upload-speed.mjs <card-ip> [--kb=600] [--runs=3] [--sd]   (--sd: raw only, as a video, which goes to the SD card)
const [ip, ...rest] = process.argv.slice(2);
if (!ip) { console.error('usage: node tools/upload-speed.mjs <card-ip> [--kb=600] [--runs=3] [--sd]'); process.exit(1); }
const opt = Object.fromEntries(rest.map(a => a.replace(/^--/, '').split('=')));
const base = `http://${ip}`, runs = +(opt.runs || 3);
const sleep = (ms) => new Promise(r => setTimeout(r, ms));
const info = async () => (await fetch(`${base}/api/info`)).json();

const i0 = await info();
console.log(`Card ${i0.id} (${i0.board || 'WF2'}) fw ${i0.fw}, heap ${i0.heap}, min ${i0.minHeap}, rawUp ${i0.rawUp}, free ${((i0.total - i0.used) / 1024) | 0} KB`);
if (!('lastUp' in i0)) console.log('(older firmware: no card-side timing, wall clock only)');

// Keep every picture the show uses (name:size), so holding playback deletes nothing that plays.
const show = await (await fetch(`${base}/api/show`)).text();
const names = [...new Set(show.split('\n').map(l => l.split('\t')).filter(f => f[0] === 'pic' && f[2]).map(f => f[2]))];
const keep = [];
for (const n of names) {
  const r = await fetch(`${base}/api/file?name=${encodeURIComponent(n)}&max=1`);
  const size = +(r.headers.get('X-Full-Size') || (await r.arrayBuffer()).byteLength);
  if (r.ok) keep.push(`${n}:${size}`);
}
const unlisted = i0.files - keep.length;
if (unlisted > 0) console.log(`Note: ${unlisted} picture(s) on the card are not in the show; they would be removed. Stopping to be safe.`) || process.exit(1);
const hold = async () => {
  for (let t = 0; t < 50; t++) {
    const r = await fetch(`${base}/api/clear?keep=${encodeURIComponent(keep.join(','))}`, { method: 'POST' });
    if (r.ok) return; await sleep(300);
  }
  throw new Error('card stayed busy');
};

const sd = 'sd' in opt;
if (sd && i0.sd !== 'ok') { console.error('no SD card in this one'); process.exit(1); }
const kb = sd ? +(opt.kb || 8000) : Math.min(+(opt.kb || 600), Math.floor((i0.total - i0.used) / 1024 / 2));
const data = new Uint8Array(kb * 1024); for (let i = 0; i < data.length; i++) data[i] = (i * 2654435761) >>> 24;
const name = sd ? 'zz-speedtest.pjv' : 'zz-speedtest.gif';
const results = { form: [], raw: [] };
await hold();
for (let r = 0; r < runs; r++) for (const how of sd ? ['raw'] : i0.rawUp ? ['form', 'raw'] : ['form']) {
  const t0 = Date.now();
  let res;
  if (how === 'raw') res = await fetch(`${base}/api/put`, { method: 'POST', body: data, headers: { 'Content-Type': 'application/octet-stream', 'X-Name': name, 'X-Size': String(data.length) } });
  else { const fd = new FormData(); fd.append('file', new Blob([data], { type: 'image/gif' }), name); res = await fetch(`${base}/api/upload?size=${data.length}`, { method: 'POST', body: fd }); }
  const wall = Date.now() - t0, txt = await res.text(), i = await info();
  const u = i.lastUp || { ms: '?', writeMs: '?' };
  results[how].push(wall);
  console.log(`${how.padEnd(4)} ${res.ok ? 'ok ' : 'ERR'} ${kb} KB in ${wall} ms = ${(kb / (wall / 1000)).toFixed(0)} KB/s (card: ${u.ms} ms, ${u.writeMs} ms writing) heap ${i.heap} min ${i.minHeap}${res.ok ? '' : ' ' + txt}`);
}
await hold();                                         // removes the test file, keeps the show's pictures
await fetch(`${base}/api/show`, { method: 'POST', body: show, headers: { 'Content-Type': 'text/plain' } });   // clear drops the show list: put it back as it was
await fetch(`${base}/api/play`, { method: 'POST' });
const avg = (a) => a.length ? a.reduce((s, x) => s + x, 0) / a.length : 0;
const f = avg(results.form), w = avg(results.raw);
const say = (ms) => `${(kb / (ms / 1000)).toFixed(0)} KB/s`;
console.log('\nAverage: ' + [f && `form ${say(f)}`, w && `raw ${say(w)}`, f && w && `${(f / w).toFixed(2)}x`].filter(Boolean).join(', '));
