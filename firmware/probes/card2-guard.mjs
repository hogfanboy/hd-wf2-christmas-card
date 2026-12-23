// Freeze guard + background stocks test on card 2. node guard.mjs   (after: card2.mjs save, flash; then card2.mjs restore)
import fs from 'node:fs'; import path from 'node:path'; import http from 'node:http'; import { fileURLToPath } from 'node:url';
const here = path.dirname(fileURLToPath(import.meta.url)), B = path.join(here, 'backup'), HOST = '192.168.50.200', base = 'http://' + HOST;
const sleep = s => new Promise(r => setTimeout(r, s * 1000));
const log = (...a) => { const l = new Date().toLocaleTimeString() + ' ' + a.join(' '); console.log(l); fs.appendFileSync(path.join(here, 'log.txt'), l + '\n'); };
const get = (p, o = {}) => fetch(base + p, { signal: AbortSignal.timeout(20000), ...o });
const post = (p, body) => get(p, { method: 'POST', body, headers: body === undefined ? {} : { 'Content-Type': 'text/plain' } });
const info = async () => { const i = await (await get('/api/info')).json(); if (i.id !== '5df8') throw new Error('NOT CARD 2: ' + i.id); return i; };
const line = i => `up ${i.up} heap ${i.heap} minHeap ${i.minHeap} block ${i.block} boot ${i.boot}/${i.bootWhy} crashes ${i.crashes} life ${i.lifeCrashes} last "${i.lastCrash}" place "${i.place}" tz ${i.tz}`;
const setShow = async t => { const r = await post('/api/show', t); await post('/api/play'); log('show', r.status, JSON.stringify(t).slice(0, 160)); };
const watch = async (sec, what) => { let low = 1e9, up0 = -1, slow = 0, fails = 0; for (const end = Date.now() + sec * 1000; Date.now() < end; await sleep(1)) { const t = Date.now(); try { const i = await info(); if (i.up < up0) log('!! RESTARTED during', what, line(i)); up0 = i.up; low = Math.min(low, i.heap); } catch (e) { if (/NOT CARD/.test(e)) throw e; fails++; } slow = Math.max(slow, Date.now() - t); } log(`${what}: lowest heap ${low}, slowest answer ${slow} ms, ${fails} no answer | ${line(await info())}`); };
let i = await info(); const life0 = i.lifeCrashes; log('GUARD TEST', line(i));
if (!('play' in i)) throw new Error('not the new build');
// 1. stocks, fetched while other screens play (serial log: "HTTPS feeds/markets.txt: 200", "Weather task ...")
await post('/api/restart?quiet=1'); await sleep(15); await info();
await setShow('clock\t12\tFFFFFF\t000000\t1\tnone\t12\nfx\t8\tFFFFFF\t000000\t1\tfireworks\nstocks\t10\tFFFFFF\t000000\t1\tnone\t^GSPC,AAPL\n');
await watch(100, 'STOCKS');
// 2. an upload that takes longer than the guard's 2 minutes (150 s): must not restart the card
const keep = fs.readdirSync(B).filter(f => f.startsWith('f_')).map(f => f.slice(2) + ':' + fs.statSync(path.join(B, f)).size).join(',');
for (let t = 0; t < 60; t++) { const r = await post('/api/clear?keep=' + encodeURIComponent(keep)); log('clear', r.status, await r.text()); if (r.ok) break; await sleep(0.3); }
const data = fs.readFileSync(path.join(here, 'pjtest.pjv')), b = 'xxGUARDxx';
const head = Buffer.from(`--${b}\r\nContent-Disposition: form-data; name="file"; filename="pjguard.pjv"\r\nContent-Type: application/octet-stream\r\n\r\n`), tail = Buffer.from(`\r\n--${b}--\r\n`);
const t0 = Date.now(); i = await info(); const upBefore = i.up;
const res = await new Promise((ok, bad) => { const q = http.request({ host: HOST, path: '/api/upload?size=' + data.length, method: 'POST', headers: { 'Content-Type': 'multipart/form-data; boundary=' + b, 'Content-Length': head.length + data.length + tail.length } }, r => { let s = ''; r.on('data', d => s += d); r.on('end', () => ok(r.statusCode + ' ' + s)); }); q.on('error', bad);
  (async () => { q.write(head); const n = 100, k = Math.ceil(data.length / n); for (let p = 0; p < data.length; p += k) { q.write(data.subarray(p, p + k)); await sleep(1.5); } q.end(tail); })(); }).catch(e => 'FAILED ' + e);
i = await info(); log(`slow upload: ${res} after ${Math.round((Date.now() - t0) / 1000)} s, ${i.up > upBefore ? 'no restart' : '!! RESTARTED'} | ${line(i)}`);
// 3. the loop hangs on purpose: back within ~2:10 + start
await setShow('clock\t30\tFFFFFF\t000000\t1\tnone\t12\n'); await sleep(8);
const h0 = Date.now(); log('hang-test', (await post('/api/hang-test')).status);
await sleep(20); let dead = false; try { await get('/api/info', { signal: AbortSignal.timeout(5000) }); } catch { dead = true; } log('hangs:', dead);
let back; while (!back && Date.now() - h0 < 240000) { await sleep(3); try { back = await get('/api/info', { signal: AbortSignal.timeout(4000) }).then(r => r.json()); } catch {} }
if (!back) log('!! NOT BACK after 4 minutes'); else log(`back after ${Math.round((Date.now() - h0) / 1000)} s: ${line(back)} | ${back.boot === 'hang' && back.lifeCrashes === life0 + 1 ? 'GUARD OK' : '!! UNEXPECTED'}`);
await watch(30, 'AFTER THE HANG');
