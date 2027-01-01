// Talking to the screen (load/send the show), picture packs, software updates, brightness/time/night settings.
// Part of the card app: tools/build-web.mjs joins web/app/*.js in name order into one <script> in web/index.html.
// ---------- Talking to the screen ----------
const wait = (ms) => new Promise(r => setTimeout(r, ms));
// opts.ms: give up after that long without an answer. opts.tries: ask again when the WiFi drops out (only for calls that
// may safely arrive twice).
async function api(path, { ms, tries = 1, ...opts } = {}) {
  const once = async () => {
    const stop = ms ? new AbortController() : null, t = stop && setTimeout(() => stop.abort(), ms);
    try {
      const r = await fetch(path, stop ? { ...opts, signal: stop.signal } : opts);
      return { r, body: await r.text() };
    } catch (err) { throw netError(); }
    finally { clearTimeout(t); }
  };
  let got;
  for (let n = 1; !got; n++) try { got = await once(); } catch (err) { if (n >= tries) throw err; await wait(1500); }
  const { r, body } = got;
  if (!r.ok) throw httpError(body || r.status, r.status);
  return r.headers.get('content-type')?.includes('json') ? JSON.parse(body) : body;
}
const httpError = (msg, status) => Object.assign(new Error(msg), { status });
const netError = () => Object.assign(new Error('the screen stopped answering'), { net: true });
// A picture or video, sent again (from its start) when the WiFi drops out for a moment.
async function sendFile(blob, name, onp) {
  if (canResume(name)) return sendRest(blob, name, 0, onp);
  for (let n = 1; ; n++) try { return await uploadFile(blob, name, onp); } catch (err) { if (!err.net || n >= 3) throw err; await wait(1500); }
}
// A video for the SD card goes on where the WiFi cut it off (putResume cards keep what came). `before`: how much of the
// file is there already (a long video goes in pieces). Gives up when nothing more arrives for RESUME_TRIES tries.
const RESUME_TRIES = 5;
const canResume = (name) => !!(card && card.rawUp && card.putResume && card.sd === 'ok' && /\.pjv$/i.test(name));
async function sendRest(blob, name, before, onp) {
  for (let got = 0, tries = 0; ;) {
    try { return await uploadFile(got ? blob.slice(got) : blob, name, (a) => onp(got + a, blob.size), before + got > 0); }
    catch (err) { if (!err.net || ++tries > RESUME_TRIES) throw err; }
    const there = await sizeOnCard(name) - before;
    if (there < 0 || there > blob.size) throw new Error('the screen lost the start of the video');
    if (there === blob.size) return;             // all of it had come, only the answer was lost
    if (there > got) tries = 0;
    got = there;
  }
}
// How much of a file the screen has (0: none). Waits up to about a minute for the WiFi to come back.
async function sizeOnCard(name) {
  for (const t0 = performance.now(); ;) {
    await wait(2000);
    try {
      const stop = new AbortController(), t = setTimeout(() => stop.abort(), 10000);
      try {
        const r = await fetch('/api/file?max=1&name=' + encodeURIComponent(name), { signal: stop.signal, cache: 'no-store' });
        if (r.status === 404) return 0;
        if (r.ok) return +r.headers.get('X-Full-Size') || (await r.arrayBuffer()).byteLength;
      } finally { clearTimeout(t); }
    } catch {}
    if (performance.now() - t0 > 50000) throw netError();
  }
}
// Upload one picture/video with progress (fetch can't report upload progress): onp(sent, total).
const STALL_MS = 90000;                    // nothing sent and no answer for this long: the screen is gone (making room for a big video takes a while)
function uploadFile(blob, name, onp, append = false) {
  return new Promise((ok, bad) => {
    const x = new XMLHttpRequest(), fast = card && card.rawUp;   // rawUp: the card takes the file as the plain body (much faster than a form post)
    if (fast) { x.open('POST', '/api/put'); x.setRequestHeader('Content-Type', 'application/octet-stream'); x.setRequestHeader('X-Name', name); x.setRequestHeader('X-Size', blob.size); if (append) x.setRequestHeader('X-Append', '1'); if (canResume(name)) x.setRequestHeader('X-Resume', '1'); }   // X-Append: add to the end of the file (putAppend cards, SD only)   // name and size ride in headers: the card reads URL arguments only after the body
    else x.open('POST', '/api/upload?size=' + blob.size);   // size: the screen shows a progress bar too
    let stall; const alive = () => { clearTimeout(stall); stall = setTimeout(() => x.abort(), STALL_MS); };
    x.onloadend = () => clearTimeout(stall);
    x.upload.onprogress = (e) => { alive(); if (e.lengthComputable) onp(e.loaded, e.total); };
    x.onload = () => x.status < 300 ? ok() : bad(new Error(x.responseText || x.status));
    x.onerror = x.onabort = () => bad(netError());
    alive();
    if (fast) x.send(blob); else { const fd = new FormData(); fd.append('file', blob, name); x.send(fd); }
  });
}
// "1.0.0-beta2" < "1.0.0" (a release beats its betas); same rule as the card's verNum (online.ino).
const verKey = (s) => { const m = /^(\d+)\.(\d+)\.(\d+)(-[a-z]*(\d*))?/i.exec(String(s)) || [];
  return [+m[1] || 0, +m[2] || 0, +m[3] || 0, m[4] ? +(m[5] || 0) : 99]; };
const newer = (a, b) => { const x = verKey(a), y = verKey(b); for (let i = 0; i < 4; i++) if (x[i] !== y[i]) return x[i] > y[i]; return false; };
function setConn(ok, name) {
  $('conn').className = 'pill ' + (ok ? 'on' : 'off');
  $('connText').textContent = ok ? name : 'Not connected';
  $('connHelp').hidden = ok;
}
// Not reachable: keep trying, so the page comes alive by itself once the phone or the screen is back on the WiFi.
let infoTimer;
function retryInfo() { clearTimeout(infoTimer); infoTimer = setTimeout(() => document.hidden || sending ? retryInfo() : loadInfo(), 5000); }
// After an update: reload once the screen answers again (it is away for about 20 seconds, on slow WiFi longer).
async function reloadWhenBack() {
  await wait(20000);
  for (let n = 0; n < 40; n++) { try { await api('/api/info', { ms: 4000 }); break; } catch { await wait(2000); } }
  leaving = true; location.reload();
}
async function loadInfo() {
  try {
    card = await api('/api/info', { ms: 20000 });
    // What the card can play (raw video, 2x H.264, sound, shake = snow globe). Firmware before 1.1.8 names only its board.
    for (const k of ['raw', 'x2', 'sound', 'shake']) card[k] ??= card.board === 'waveshare';
    PICX = card.wall?.fine ? 2 : 1;                 // 256x128 LEDs: pictures and videos are made that big (convert.js)
    if (PICX > 1) card.raw = false;                 // "Best video" (raw) is 128x64 only: H.264 there
    $('diag').textContent = cardReport(card);
    setConn(true, card.name || 'your screen');
    const n = card.items ?? card.files;
    $('about').innerHTML = [['Name', card.name], ['Playing', n + ' item' + (n === 1 ? '' : 's')], ['Location', card.place || 'not found yet'],
      ['Software', card.fw], ['App', location.pathname === '/local' ? 'built-in' : APP_BUILD], ['Space used', card.total ? kb(card.used) + ' of ' + kb(card.total) : '']]
      .filter(r => r[1]).map(([k, v]) => `<dt>${k}</dt><dd>${esc(v)}</dd>`).join('');
    $('bright').value = card.brightness;
    brightNote(card.brightness);
    if (card.theme !== undefined) themeIx = card.theme;
    drawThemes();
    showTime();
    checkUpdate();
    // Every time the page opens, start from what the screen is playing, so adding one reminder can't wipe the rest.
    if (showState === 'start') loadShow(true);
  } catch { setConn(false); retryInfo(); }
  updateSpace();
}
loadInfo();

// Card report: the numbers someone helping a tester needs, readable, then the raw /api/info for anything else.
// Older firmware leaves the newer fields out; those lines are just skipped.
function cardReport(c) {
  const dur = (s) => s >= 86400 ? Math.floor(s / 86400) + ' d ' + Math.floor(s % 86400 / 3600) + ' h'
    : s >= 3600 ? Math.floor(s / 3600) + ' h ' + Math.floor(s % 3600 / 60) + ' min' : Math.floor(s / 60) + ' min';
  const sig = (r) => r + ' dBm (' + (r >= -60 ? 'strong' : r >= -70 ? 'good' : r >= -80 ? 'weak' : 'very weak') + ')';
  const rows = [
    ['Card', [c.name, c.id && 'id ' + c.id].filter(Boolean).join(', ')],
    ['Software', c.fw + ' · app ' + (location.pathname === '/local' ? 'built-in' : APP_BUILD)],
    ['Chip', c.chip],
    ['Panels', c.wall && wallName(c.wall)],
    ['App size', c.app && kb(c.app) + ' of ' + kb(c.appMax)],
    ['Up', c.up !== undefined && dur(c.up) + ', started by ' + c.boot + (c.bootWhy ? ' (' + c.bootWhy + ')' : '')],
    ['Since power-on', c.crashes !== undefined && c.crashes + ' crashes, ' + c.quietRestarts + ' quiet restarts'],
    ['Whole life', c.boots && c.boots + ' starts, ' + c.lifeCrashes + ' crashes' + (c.lastCrash ? ' (last: ' + c.lastCrash + ')' : '')],
    ['Memory', c.block && 'free ' + kb(c.heap) + ', biggest piece ' + kb(c.block) + ', lowest ' + kb(c.minHeap)],
    ['WiFi', c.rssi ? sig(c.rssi) : ''],
    ['Show', (c.items ?? c.files) + ' items, ' + kb(c.used) + ' of ' + kb(c.total) + ' used'],
    ['Place', [c.place, c.tz].filter(Boolean).join(' · ')],
    ['Clock', c.time ? new Date(c.time * 1000).toISOString().replace('T', ' ').slice(0, 16) + ' UTC' + (c.night ? ', night mode on' : '') : 'not set'],
    ['Phone', navigator.userAgent],
    ['Report made', new Date().toString()],
  ].filter((r) => r[1]);
  return 'Pocket Jumbotron card report\n' + rows.map(([k, v]) => k + ': ' + v).join('\n') + '\n\nraw: ' + JSON.stringify(c);
}
$('diagCopy').onclick = async () => {
  try { await navigator.clipboard.writeText($('diag').textContent); $('diagCopy').textContent = 'Copied'; }
  catch { getSelection().selectAllChildren($('diag')); $('diagCopy').textContent = 'Selected: copy it'; }
  setTimeout(() => { $('diagCopy').textContent = 'Copy report'; }, 2500);
};
if (navigator.share) {
  $('diagShare').hidden = false;
  $('diagShare').onclick = () => navigator.share({ title: 'Pocket Jumbotron card report', text: $('diag').textContent }).catch(() => {});
}

// Load the current show back from the screen, so it can be changed instead of rebuilt.
// showState: start, loading, ok (loaded or the screen is empty), failed. Send warns unless it's ok.
let showState = 'start';
// Play order: in order (top to bottom) or shuffle (the screen picks a new random order every round, fw 1.0+).
let shuffle = false;
function setShuffle(v) {
  shuffle = v;
  $('ordIn').classList.toggle('on', !v); $('ordShuf').classList.toggle('on', v);
  $('ordHelp').textContent = v ? 'Items play in a random order, a new one every time through (never the same one twice in a row).'
    : 'Items play top to bottom, then start over.';
}
// ---------- Pictures by content ----------
// Send names each picture by a hash of its bytes, so the screen can keep pictures it already has (POST
// /api/clear?keep=name:size,...; older screens ignore it and get everything). The page also keeps pictures it
// read from this screen in the browser (IndexedDB, by that name), so opening the page again doesn't pull them
// over WiFi again. Only content names are cached: an older name like 01.gif can hold a different picture later.
function picHash(b) {                     // cyrb53-style, 56 bits as 14 hex digits (crypto.subtle needs https)
  let h1 = 0xdeadbeef, h2 = 0x41c6ce57;
  for (let i = 0; i < b.length; i++) { h1 = Math.imul(h1 ^ b[i], 2654435761); h2 = Math.imul(h2 ^ b[i], 1597334677); }
  h1 = Math.imul(h1 ^ (h1 >>> 16), 2246822507) ^ Math.imul(h2 ^ (h2 >>> 13), 3266489909);
  h2 = Math.imul(h2 ^ (h2 >>> 16), 2246822507) ^ Math.imul(h1 ^ (h1 >>> 13), 3266489909);
  return ((h2 >>> 0) & 0xffffff).toString(16).padStart(6, '0') + (h1 >>> 0).toString(16).padStart(8, '0');
}
const CONTENT_NAME = /^[0-9a-f]{14}\.(gif|pjm|pjv)$/;
// A long video still being read, sent while it grows: the card adds each piece to the end of the file on its SD card.
const canStream = (it) => !!(it.stream && !it.stream.failed && card && card.rawUp && card.putAppend && card.sd === 'ok');
async function uploadStream(it, name, onp) {
  const s = it.stream; let i = 0, sent = 0;
  for (;;) {
    while (i >= s.parts.length && !s.done && !s.failed) await s.wait();
    if (s.failed) throw new Error(`Reading “${it.name}” failed: add the video file again`);
    if (i >= s.parts.length) return sent;
    const piece = new Blob(s.parts.slice(i)); i = s.parts.length;
    const onPiece = (a) => onp(sent + a, s);
    await (canResume(name) ? sendRest(piece, name, sent, onPiece) : uploadFile(piece, name, onPiece, sent > 0));   // (older screens: a piece can't be sent twice)
    sent += piece.size;
  }
}
async function picName(it) {
  if (it.stream && !it.stream.failed) return it.picName = it.stream.name ??= picHash(new TextEncoder().encode(it.stream.key)) + '.pjv';   // named by its source + settings (sent before its bytes were all known)
  if (it.cardFile && it.blob === it.cardFile && CONTENT_NAME.test(it.cardFile.name)) return it.picName = it.cardFile.name;   // already named by its bytes (and maybe only its start was read)
  if (it.picBlob !== it.blob) { it.picBlob = it.blob; it.picName = picHash(new Uint8Array(await it.blob.arrayBuffer())) + '.' + it.ext; }
  return it.picName;
}
let picDbP;
const picDb = () => picDbP ??= new Promise((res) => {
  try { const r = indexedDB.open('pj-pictures', 1); r.onupgradeneeded = () => r.result.createObjectStore('pics'); r.onsuccess = () => res(r.result); r.onerror = r.onblocked = () => res(null); }
  catch { res(null); }
});
async function picStore(mode, fn) {      // never throws: no cache (private window, old browser) = read from the screen
  const db = await picDb(); if (!db) return null;
  return new Promise((res) => {
    try { const t = db.transaction('pics', mode), r = fn(t.objectStore('pics')); t.oncomplete = () => res(r?.result ?? null); t.onerror = t.onabort = () => res(null); }
    catch { res(null); }
  });
}
const cacheGet = (name) => picStore('readonly', (s) => s.get(name));
const cachePut = async (name, blob) => { try { const buf = await blob.arrayBuffer(); await picStore('readwrite', (s) => s.put(buf, name)); } catch {} };
const cacheOnly = (names) => picStore('readwrite', (s) => {          // forget pictures no longer on the screen (names only: reading the pictures too takes memory)
  const r = s.getAllKeys(); r.onsuccess = () => r.result.forEach(k => { if (!names.has(k)) s.delete(k); });
});
async function cardPicture(name) {       // a picture on the screen: from the browser's copy if it has one
  if (CONTENT_NAME.test(name)) { const buf = await cacheGet(name); if (buf) return new File([buf], name); }
  // Videos: only the start at first (a long video can be 100+ MB; its start holds the length and a still). Screens
  // that know max= say X-Full-Size when they cut it; a short or older video is then read whole.
  const vid = /\.pjv$/i.test(name);
  let r = await fetch('/api/file?name=' + encodeURIComponent(name) + (vid ? '&max=' + PJV4_HDR : ''));
  if (r.status === 404) return null;             // not on the screen any more
  if (!r.ok) throw httpError('picture ' + name, r.status);
  let b = await r.blob();
  const full = +r.headers.get('X-Full-Size') || 0;
  if (full) {
    if (new Uint8Array(await b.slice(0, 4).arrayBuffer())[3] === 0x34) { const f = new File([b], name); f.fullSize = full; return f; }   // PJV4: the start is enough
    r = await fetch('/api/file?name=' + encodeURIComponent(name)); if (!r.ok) throw httpError('picture ' + name, r.status); b = await r.blob();
  }
  const f = new File([b], name);
  if (CONTENT_NAME.test(name) && b.size < 64 * 1048576) cachePut(name, f);
  return f;
}

$('ordIn').onclick = () => setShuffle(false);
$('ordShuf').onclick = () => setShuffle(true);
$('loadShow').onclick = () => {
  if (items.length && !confirm('Throw away the changes on this page and load what the screen is playing?')) return;
  loadShow(false);
};
let loadRun = 0;                           // Reload while a load is still going: the older one stops
async function loadShow(auto) {
  if (sending) return;                     // Send has just emptied the screen
  const run = ++loadRun, old = () => run !== loadRun;
  const st = $('showStatus'); st.className = 'status'; st.style.margin = '0'; st.textContent = 'Reading what\'s on the screen…';
  showState = 'loading'; loadingShow = false;
  const mine = auto ? items.slice() : [];          // added before the screen answered: keep them, after its items
  try {
    const all = (await api('/api/show', { ms: 30000, tries: 2 })).split('\n').filter(Boolean);
    if (old()) return;
    const ord = all.find(l => l.startsWith('order\t'));
    setShuffle(!!ord && ord.split('\t')[1] === 'shuffle');
    const lines = all.filter(l => l !== ord);
    if (!auto) items.slice().forEach(remove);
    noUndo();
    if (!lines.length) { onScreenNow([]); showState = 'ok'; st.textContent = 'The screen is empty. Add something below, then Send.'; return; }
    loadingShow = true;
    let lost = 0;                          // pictures the screen has but couldn't hand over
    // Fetch the pictures one after another in the background while the page decodes the previous one
    // (the screen answers one request at a time, so this overlaps phone work with the screen's work).
    const fetched = new Map();
    (async () => { for (const ln of lines) { if (old()) return; const f = ln.split('\t'); if (f[0] === 'pic') { const pr = cardPicture(f[2]).catch(() => wait(1500).then(() => cardPicture(f[2]))); fetched.set(ln, pr); try { await pr; } catch {} } } })();
    for (const ln of lines) {
      const f = ln.split('\t'), secs = +f[1] || 0;
      const op = f.length > 3 && f[f.length - 1].startsWith('@') ? parseOpts(f.pop()) : parseOpts('@');
      let added = null;
      if (f[0] === 'pic') {
        while (!fetched.has(ln)) { if (old()) return; await wait(20); }
        let file = null;
        try { file = await fetched.get(ln); } catch (err) { if (!err.status) throw netError(); lost++; }
        if (old()) return;
        if (file) added = await addFile(file, secs, true);
      } else {
        const o = { lead: op.lead, alerts: op.alerts, dog: !!op.dog, nudge: op.nudge !== false, rzoom: op.rzoom || '6', radarAlways: !!op.radarAlways, ...Object.fromEntries(WX_KEYS.map((k) => [k, !!op[k]])), secs, fg: f[2] === 'rainbow' ? '#ffffff' : f[2] === 'theme' ? TH().main : '#' + f[2], useTheme: f[2] === 'theme', rainbow: f[2] === 'rainbow', bg: '#' + f[3], font: +f[4] >= 8 && +f[4] <= 12 ? +f[4] : +f[4] >= 5 && +f[4] <= 7 ? +f[4] - 3 : Math.max(1, Math.min(4, +f[4] || 3)), effect: FX[f[5]] ? f[5] : 'none' };
        if (f[0] === 'text') added = addDrawn('text', { ...o, text: f[6] });
        if (f[0] === 'clock') added = addDrawn('clock', { ...o, h24: f[6] === '24', big: !!op.big, look: op.look || '' });
        if (f[0] === 'countdown') added = addDrawn('countdown', { ...o, date: f[6], text: f[7] || '' });
        if (f[0] === 'fx' && o.effect !== 'none') added = addDrawn('fx', { ...o, quiet: f[6] === 'quiet' });
        if (f[0] === 'weather') { const w = added = addDrawn('weather', { ...o, unit: f[6] || 'F', lat: f[7] || '', lon: f[8] || '', place: f[9] || '' }); if (!card.wxHome && w.lat) wxRemember(w); }
        if (f[0] === 'stocks') added = addDrawn('stocks', { ...o, syms: f[6] || '', view: op.view || '' });
        if (f[0] === 'dates' && !items.some(i => i.kind === 'dates')) {
          const d = added = addDates({ ...o, lead: o.lead || '7' });
          try { d.dates = await readDates(); } catch { d.unread = true; }   // Send reads it again
          if (old()) return;
          d.drawDates(); d.relabel();
          if (d.dates.length) { try { localStorage.setItem(datesKey(), JSON.stringify(d.dates)); } catch {} } else d.offerRestore();
        }
      }
      if (old()) return;
      if (added) { Object.assign(added.when, op.when); added.whenRefresh(); }
    }
    loadingShow = false;
    onScreenNow(items.filter(it => !mine.includes(it)));
    if (!mine.length && items.length) select(items[0]);
    mine.filter(it => items.includes(it)).forEach(it => { items.splice(items.indexOf(it), 1); items.push(it); $('items').appendChild(it.el); });
    showState = 'ok';
    st.className = 'status ok'; st.textContent = `✓ Your screen plays ${lines.length > 1 ? `these ${lines.length} items` : 'this item'}. Tap one to change it, then Send.`;
    if (lost) { showState = 'failed'; st.className = 'status err'; st.textContent = `${lost} picture${lost > 1 ? 's' : ''} on the screen couldn't be read, so Send would erase ${lost > 1 ? 'them' : 'it'}. Tap Reload to try again.`; }
    items.forEach(i => { const s = i.el.querySelector('.secs'); s.value = i.secs || ''; });
  } catch (err) { if (old()) return; loadRun++; showState = 'failed'; st.className = 'status err'; st.textContent = 'Couldn\'t read what\'s on the screen (' + err.message + '). Tap Reload.'; }
  loadingShow = false;
}

const hex6 = (c) => c.replace('#', '').toUpperCase();
const clean = (s) => String(s).replace(/[\t\r\n]/g, ' ').trim();
function showLine(it, fileName) { return showLineBase(it, fileName) + '\t' + optsField(it); }
function showLineBase(it, fileName) {
  const sec = it.secs || 0;
  if (it.kind === 'pic') return ['pic', sec, fileName].join('\t');
  const fgOut = it.rainbow ? 'rainbow' : it.useTheme ? (card.theme !== undefined ? 'theme' : hex6(TH().main)) : hex6(it.fg);
  const common = [sec, fgOut, hex6(it.bg), it.font, it.effect];
  if (it.kind === 'text') return ['text', ...common, clean(it.text) || ' '].join('\t');
  if (it.kind === 'clock') return ['clock', ...common, it.h24 ? '24' : '12'].join('\t');
  if (it.kind === 'fx') return ['fx', ...common, it.quiet ? 'quiet' : ''].join('\t');
  if (it.kind === 'weather') return ['weather', ...common, it.unit, it.lat, it.lon, clean(it.place)].join('\t');
  if (it.kind === 'stocks') return ['stocks', ...common, it.syms].join('\t');
  if (it.kind === 'dates') return ['dates', ...common].join('\t');
  return ['countdown', ...common, it.date, clean(it.text)].join('\t');
}

$('send').onclick = async () => {
  let list = ready();
  const streamable = items.filter(i => i.busy && canStream(i));   // long videos being read can go while they're read
  if (working > streamable.length || items.some(i => i.busy && !streamable.includes(i))) { alert('Still getting a picture or video ready. Send starts when it\'s done.'); return; }
  if (showState === 'loading' || showState === 'start') { alert('Still reading what\'s on the screen. Try again in a moment.'); return; }
  if (showState === 'failed' && !confirm('This page couldn\'t read what the screen is playing, so Send will erase it. Send anyway?')) return;
  const noTown = items.filter(i => i.kind === 'weather' && !i.lat).length;
  if (noTown && !confirm(`${noTown === 1 ? 'A weather item has' : noTown + ' weather items have'} no town and won't be sent. Send the rest?`)) return;
  const gone = showState === 'ok' ? takenOut() : [];   // ask only when something on the screen would go away
  if (gone.length && !confirm(`Send takes ${gone.slice(0, 3).map(label).join(', ')}${gone.length > 3 ? ` and ${gone.length - 3} more` : ''} off the screen. Go on?`)) return;
  const st = $('sendStatus'); st.className = 'status';
  sending = true; $('send').disabled = true; $('send').textContent = 'Sending…';
  try {
    const dl = items.find(i => i.kind === 'dates');   // the birthday list: its own file on the card, kept when the show changes
    if (dl && dl.unread) {                       // it couldn't be read before: add these to what is there, never replace it unseen
      st.textContent = 'Reading the birthday list…';
      const mine = dl.dates; dl.dates = await readDates();
      mine.forEach(dl.addDate); dl.unread = false; dl.drawDates(); dl.relabel();
      if (dl.dates.length && !list.includes(dl)) list = ready();
    }
    const sig = showSig(list), pics = list.filter(i => i.kind === 'pic');
    const sigIds = new Map(pics.map(i => [i, blobIds.get(i.blob)]));
    for (const it of pics) await picName(it);
    const streaming = pics.filter(i => i.busy && canStream(i));   // long videos still being read: sent as they grow
    const sizes = new Map(pics.map(i => [i.picName, streaming.includes(i) ? -1 : i.fullSize || i.blob.size]));     // a picture used twice goes over once (-1: never kept)
    st.textContent = 'Clearing old pictures…';
    let have, drops = 0;
    for (let tries = 0; ; tries++) {          // the screen finishes its current frame first (503 = busy)
      let r;
      try { r = await fetch('/api/clear?keep=' + encodeURIComponent([...sizes].map(([k, v]) => k + ':' + v).join(',')), { method: 'POST' }); }
      catch { if (++drops > 2) throw netError(); await wait(1500); continue; }
      if (r.ok) { have = new Set((await r.json().catch(() => ({}))).kept || []); break; }   // older screens keep nothing
      if (r.status !== 503 || tries > 30) throw new Error(await r.text());
      await wait(300);
    }
    const already = have.size, toSend = [...sizes.keys()].filter(k => !have.has(k)).length;
    const lines = shuffle ? ['order\tshuffle'] : [];
    let n = 0;
    for (const it of list) {
      if (it.kind !== 'pic') { lines.push(showLine(it)); continue; }
      const name = it.picName;
      if (!have.has(name)) {
        if (it.fullSize) throw new Error(`The long video “${it.name}” is no longer on the screen: add the video file again`);
        n++;
        st.textContent = `Sending picture ${n} of ${toSend}…`;
        const bar = st.querySelector('progress') || st.appendChild(document.createElement('progress'));
        bar.max = 100; bar.value = 0; bar.style.cssText = 'display:block;width:100%;margin-top:6px';
        const label = `Sending picture ${n} of ${toSend}…`;
        if (streaming.includes(it)) {
          const id = sigIds.get(it);
          await uploadStream(it, name, (a, s) => { st.firstChild.nodeValue = `${label} ${kb(a)} sent, the rest as it’s read${s.done ? '' : '…'}`; bar.removeAttribute('value'); });
          while (it.busy) await wait(300);   // the page finishes the item (its preview) right after reading
          if (id) blobIds.set(it.blob, id);  // the finished film is the one that was sent, not a change (showSig)
        } else {
          await sendFile(it.blob, name, (a, t) => { bar.value = a * 100 / t; st.firstChild.nodeValue = `${label} ${Math.round(a * 100 / t)}% (${kb(a)} of ${kb(t)})`; });
          if (it.blob.size < 64 * 1048576) cachePut(name, it.blob);   // not long films: the browser would hold a second copy
        }
        bar.remove();
        have.add(name);
      }
      lines.push(showLine(it, name));
    }
    cacheOnly(new Set(sizes.keys()));
    // radar maps (one per town and range), for screens with radar software
    const maps = radarNeeds(list); let noMap = false;
    if (maps.length && !newer('1.1.0-beta1', card.fw)) {
      let k = 0;
      for (const [lat, lon, z] of maps) {
        st.textContent = maps.length > 1 ? `Making the radar maps, ${k + 1} of ${maps.length}…` : 'Making the radar map…';
        const m = await radarMap(lat, lon, z);
        if (!m) { noMap = true; continue; }                           // no map (website unreachable): the radar shows on black
        const fd = new FormData();
        fd.append('file', new Blob([m]), `radar${++k > 1 ? k : ''}.map`);
        await api('/api/upload', { method: 'POST', body: fd, tries: 3 });
      }
    }
    if (list.includes(dl) && !newer('1.1.0-beta2', card.fw)) {
      st.textContent = 'Saving the birthday list…';
      await api('/api/dates', { method: 'POST', headers: { 'Content-Type': 'text/plain' }, body: datesText(dl.dates), tries: 3 });
    }
    await api('/api/show', { method: 'POST', headers: { 'Content-Type': 'text/plain' }, body: lines.join('\n') + '\n', tries: 3 });
    await api('/api/play', { method: 'POST', tries: 3 });
    onScreenNow(list, sig); sendAgain = noMap;
    if (showState === 'failed') { showState = 'ok'; $('showStatus').className = 'status ok'; $('showStatus').textContent = '✓ Your screen plays the list below.'; }
    st.className = 'status ok'; st.textContent = `Done! ${list.length} item${list.length > 1 ? 's are' : ' is'} now playing.`
      + (already ? ` ${already} picture${already > 1 ? 's were' : ' was'} already on the screen, so ${already > 1 ? 'they weren’t' : 'it wasn’t'} sent again.` : '');
    if (card.fw && !newer(card.fw, '1.1.0') && list.some(i => i.kind === 'countdown' && isBaby(i.date)))   // older screens skip it
      st.textContent += ' The baby countdown needs the newest screen software: update the screen to see it.';
  } catch (err) {
    sentSig = null;                              // (the old show may be gone already)
    st.className = 'status err'; st.textContent = 'Something went wrong: ' + err.message + '. Try again.';
  }
  sending = false; updateSpace();
  loadInfo();
};

// ---------- Picture packs from the Pocket Jumbotron website ----------
function packBox(p, getFile) {
  const el = document.createElement('div'); el.className = 'box'; el.style.marginTop = '0';
  el.innerHTML = `<b></b><div class="muted"></div><button class="secondary" style="margin-top:8px">Add these ${p.files.length}</button>`;
  el.querySelector('b').textContent = (p.cards ? '🎁 ' : '') + p.title;
  el.querySelector('.muted').textContent = p.about || '';
  const b = el.querySelector('button');
  b.onclick = async () => {
    b.disabled = true;
    let missed = 0;
    for (let i = 0; i < p.files.length; i++) {
      b.textContent = `Adding ${i + 1} of ${p.files.length}…`;
      const s = (p.pics || {})[p.files[i]] || {}, clip = /\.mp4$/i.test(p.files[i]);   // a video clip: the card's best video format, whatever the pack says
      try { await addFile(await getFile(p.files[i]), 0, false, { fit: s.fit, format: clip ? 'auto' : s.format || p.format, clip }); } catch (e) { console.warn(e); missed++; }
    }
    b.textContent = missed ? `${missed} of ${p.files.length} couldn't be downloaded. Press Send to put the others on the screen.` : 'Added. Press Send to put them on the screen.';
  };
  $('packs').appendChild(el);
}
const forThisCard = (p) => !p.cards || p.cards.some(c => c.toLowerCase() === (card.name || '').toLowerCase());
$('packBtn').onclick = async () => {
  const st = $('packStatus'), box = $('packs');
  st.className = 'status'; st.textContent = 'Checking for new pictures…';
  box.innerHTML = ''; box.hidden = false;
  let shown = 0, problem = '';
  try {
    const r = await fetch(SITE + 'packs/manifest.json', { cache: 'no-store' });
    if (!r.ok) throw new Error(r.status);
    for (const p of (await r.json()).packs.filter(forThisCard)) {
      shown++;
      packBox(p, async (name) => {
        const f = await fetch(SITE + 'packs/' + p.id + '/' + encodeURIComponent(name));
        if (!f.ok) throw new Error(name + ' ' + f.status);
        return new File([await f.blob()], name, { type: f.headers.get('content-type') || '' });
      });
    }
  } catch (err) { problem = "Couldn't reach the Pocket Jumbotron website. Is your WiFi connected to the internet?"; }
  st.className = problem ? 'status err' : 'status';
  st.textContent = problem || (shown ? '' : 'Nothing new right now.');
};

// ---------- Software updates from the website ----------
// Each board has its own build and info file on the website (old WF2 software doesn't name its board). No file for a
// board = no offer.
const isWf2 = () => !card.board || card.board === 'wf2';
const updInfo = () => (isWf2() ? 'firmware/info.json' : 'firmware/info-' + card.board + '.json').replace('.json', card.early ? '-early.json' : '.json');   // early: this screen gets new versions first
const updatesItself = () => isWf2() || newer(card.fw, '1.6.1');   // the Waveshare's software looks at the website since 1.6.2
let latest = null;
// An update bigger than the screen's app space can't go over WiFi (the screen says so too): point to the USB installer.
const USB_FIX = 'it is too big to install over WiFi. Reinstall it with a USB cable from a computer: ' + SITE + 'install.html';
async function sendFirmware(blob, name) {
  if (card.appMax && blob.size > card.appMax) throw new Error(USB_FIX);
  const fd = new FormData(); fd.append('firmware', blob, name);
  try { await api('/api/update', { method: 'POST', body: fd }); }
  catch (err) { throw /too big/i.test(err.message) ? new Error(USB_FIX) : err; }
}
async function checkUpdate() {
  try {
    latest = await (await fetch(SITE + updInfo(), { cache: 'no-store' })).json();
    if (card.fw && newer(latest.version, card.fw)) {
      $('updVer').textContent = 'version ' + latest.version; $('updBox').hidden = false;
      if (card.appMax && latest.app.size > card.appMax) {        // too big for this screen's space: USB only
        $('updBtn').hidden = true;
        $('updStatus').innerHTML = `It's too big to install over WiFi. Plug the screen into a computer with a USB cable and use the <a href="${SITE}install.html" target="_blank">installer</a>.`;
      }
    }
    const test = /\+|test/i.test(card.fw || '');                 // a test version (e.g. 1.1.0+ex2): offer the normal one back
    $('fwBack').hidden = $('fwTestNote').hidden = !test;
    if (test) { $('fwBackVer').textContent = card.fw; $('fwBackBtn').textContent = 'Go back to the normal version (' + latest.version + ')'; }
  } catch { /* no internet: no update check */ }
}
$('updBtn').onclick = async () => {
  const st = $('updStatus'); st.className = 'status';
  $('updBtn').disabled = true;
  try {
    st.textContent = 'Downloading…';
    const bin = await (await fetch(SITE + 'firmware/' + latest.app.file, { cache: 'no-store' })).blob();
    if (bin.size !== latest.app.size) throw new Error('download incomplete');
    st.textContent = 'Installing… keep this page open.';
    await sendFirmware(bin, latest.app.file);
    st.className = 'status ok'; st.textContent = 'Installed. The screen is restarting; this page reloads when it\'s back.';
    reloadWhenBack();
  } catch (err) { st.className = 'status err'; st.textContent = 'Update failed: ' + err.message; $('updBtn').disabled = false; }
};

// ---------- Brightness, time zone, night mode ----------
let brightTimer;
function brightNote(v) {
  $('brightLabel').textContent = v + '%. ' + (!card.night ? 'The screen changes right away.' : card.nightLevel ? 'Night mode is dimming the screen right now.' : 'Night mode keeps the screen dark right now.');
}
$('bright').oninput = (e) => {
  brightNote(e.target.value);
  clearTimeout(brightTimer);
  brightTimer = setTimeout(() => api('/api/brightness?v=' + e.target.value, { method: 'POST', ms: 15000, tries: 2 })
    .catch(() => { $('brightLabel').textContent = 'The screen didn\'t answer, so this isn\'t set. Try again in a moment.'; }), 250);
};
for (const id of ['nf', 'nt']) $(id).innerHTML = '<option value="-1">—</option>' +
  Array.from({ length: 24 }, (_, h) => `<option value="${h}">${new Date(2000, 0, 1, h).toLocaleTimeString([], { hour: 'numeric' })}</option>`).join('');
$('au').onchange = async () => {
  const st = $('auStatus'); st.className = 'status';
  try { await api('/api/settings?au=' + ($('au').checked ? 1 : 0), { method: 'POST' }); st.className = 'status ok'; st.textContent = 'Saved.'; }
  catch (err) { st.className = 'status err'; st.textContent = 'Couldn\'t save: ' + err.message; }
};
$('early').onchange = async () => {
  const st = $('auStatus'); st.className = 'status';
  try {
    await api('/api/settings?early=' + ($('early').checked ? 1 : 0), { method: 'POST' });
    card.early = $('early').checked; st.className = 'status ok'; st.textContent = 'Saved.'; $('updBox').hidden = true; checkUpdate();
  } catch (err) { $('early').checked = !$('early').checked; st.className = 'status err'; st.textContent = 'Couldn\'t save: ' + err.message; }
};
$('ck').onchange = async () => {
  const st = $('ckStatus'); st.className = 'status';
  try { await api('/api/settings?ck=' + ($('ck').checked ? 1 : 0), { method: 'POST' }); card.checkin = $('ck').checked; st.className = 'status ok'; st.textContent = 'Saved.'; }
  catch (err) { $('ck').checked = !$('ck').checked; st.className = 'status err'; st.textContent = 'Couldn\'t save: ' + err.message; }
};
function showTime() {
  if (typeof tuneLoad === 'function') tuneLoad();
  if (typeof wallLoad === 'function') wallLoad();
  if (typeof budLoad === 'function') budLoad();
  if (card.autoUpdate !== undefined && updatesItself()) { $('auBox').hidden = false; $('au').checked = card.autoUpdate; }
  if (card.early !== undefined) { $('earlyRow').hidden = false; $('early').checked = card.early; }
  if (card.checkin !== undefined) { $('ckBox').hidden = false; $('ck').checked = card.checkin; }
  $('nf').value = card.nightFrom ?? -1; $('nt').value = card.nightTo ?? -1; $('nl').value = card.nightLevel ?? 0;
  if (card.time === undefined) { $('timeInfo').textContent = 'Needs newer screen software.'; return; }
  $('timeInfo').textContent = card.time ? 'The screen\'s clock is set' + (card.night ? ' (night mode is on now).' : '.') : 'The screen hasn\'t got the time yet (needs internet).';
}
$('saveTime').onclick = async () => {
  const st = $('timeStatus'), nf = +$('nf').value, nt = +$('nt').value, nl = +$('nl').value; st.className = 'status';
  if ((nf < 0) !== (nt < 0) || (nf >= 0 && nf === nt)) {      // the screen would take it as off
    st.className = 'status err'; st.textContent = nf === nt ? 'Pick two different hours.' : 'Pick both hours, or — for both to turn night mode off.'; return;
  }
  try {
    await api(`/api/settings?${card.tzAuto === false ? 'tz=auto&' : ''}nf=${nf}&nt=${nt}&nl=${nl}`, { method: 'POST' });
    st.className = 'status ok'; st.textContent = nf < 0 ? 'Saved. Night mode is off.' : `Saved. The screen ${nl ? 'dims to ' + nl + '%' : 'goes dark'} from ${hourName(nf)} to ${hourName(nt)}.`;
    setTimeout(loadInfo, 3000);
  } catch (err) { st.className = 'status err'; st.textContent = 'Couldn\'t save: ' + err.message; }
};

$('forget').onclick = async () => {
  if (!confirm('Make the screen forget this WiFi?')) return;
  leaving = true;
  try { await api('/api/forget-wifi', { method: 'POST' }); } catch {}
  document.querySelector('main').innerHTML = '<h1>Pocket <span>Jumbotron</span></h1><div class="box">Done. The screen is restarting. Hold its button for 2 seconds to connect it to a WiFi network.</div>';
};

$('fw').onchange = async (e) => {
  const f = e.target.files[0]; if (!f) return;
  const st = $('fwStatus'); st.className = 'status';
  if (!confirm(`Install update "${f.name}"? The screen restarts when it's done.`)) { e.target.value = ''; return; }
  st.textContent = 'Installing… keep this page open.';
  try {
    await sendFirmware(f, f.name);
    st.className = 'status ok'; st.textContent = 'Update installed. The screen is restarting.';
  } catch (err) { st.className = 'status err'; st.textContent = 'Update failed: ' + err.message; }
  e.target.value = '';
};

// Test versions for one tester (docs/test/<code>.bin on the website): the phone downloads it, then installs it
// on this screen like a chosen file. Nothing reaches other screens.
$('fwCodeBtn').onclick = async () => {
  const code = $('fwCode').value.trim().toLowerCase(), st = $('fwStatus');
  if (!/^[a-z0-9-]{1,20}$/.test(code)) { st.className = 'status err'; st.textContent = 'Type the test code you were given.'; return; }
  st.className = 'status'; st.textContent = 'Downloading…';
  $('fwCodeBtn').disabled = true;
  try {
    const r = await fetch(SITE + 'test/' + code + '.bin', { cache: 'no-store' });
    if (!r.ok) throw new Error(r.status === 404 ? 'no test version with that code' : 'download failed (' + r.status + ')');
    const bin = await r.blob();
    if (bin.size < 100000) throw new Error('download incomplete');
    st.textContent = 'Installing… keep this page open.';
    await sendFirmware(bin, code + '.bin');
    st.className = 'status ok'; st.textContent = 'Installed. The screen is restarting; this page reloads when it\'s back.';
    reloadWhenBack();
  } catch (err) { st.className = 'status err'; st.textContent = 'Couldn\'t install it: ' + err.message; }
  $('fwCodeBtn').disabled = false;
};

$('fwBackBtn').onclick = async () => {
  const st = $('fwStatus'); st.className = 'status';
  if (!latest) { st.className = 'status err'; st.textContent = 'Couldn\'t reach the website. Check the phone\'s internet and try again.'; return; }
  $('fwBackBtn').disabled = true;
  try {
    st.textContent = 'Downloading…';
    const bin = await (await fetch(SITE + 'firmware/' + latest.app.file, { cache: 'no-store' })).blob();
    if (bin.size !== latest.app.size) throw new Error('download incomplete');
    st.textContent = 'Installing… keep this page open.';
    await sendFirmware(bin, latest.app.file);
    st.className = 'status ok'; st.textContent = 'Installed version ' + latest.version + '. The screen is restarting; this page reloads when it\'s back.';
    reloadWhenBack();
  } catch (err) { st.className = 'status err'; st.textContent = 'Couldn\'t install it: ' + err.message; }
  $('fwBackBtn').disabled = false;
};
