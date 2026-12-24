// Which weather buddy the card has. The golden one is part of its software; any other is one file on the website
// (docs/buddies/, made by tools/make-buddy.py), which the app sends when it is picked, so a card only ever holds that one.
// The same file draws the previews here (the card's bud_pack.h tells how it is laid out). Website copy only, like 8-walk.js.
const BUDDIES = [['', 'Golden buddy'], ['razorback', 'Razorback'], ['beaky', 'Beaky'], ['penguin', 'Penguin'], ['frog', 'Frog'], ['puppy', 'Puppy'], ['cat', 'Cat'], ['panda', 'Panda'], ['owl', 'Owl'], ['unicorn', 'Unicorn'], ['dino', 'Dino'], ['robot', 'Robot'], ['monster', 'Monster']];   // a new one: tools/buddies/<id>.py, then a line here
const bpFiles = {};                               // id -> promise of { bytes, art }
let bpArt = null, bpWant = '';                    // the art in the previews now, null = golden; the buddy it should be
const bpColor = (i, own) => bpArt ? bpArt.colors[i] : own;   // 0 = foot, its sole, hand, its shade
const bpReach = () => bpArt ? bpArt.reach : 0;     // how much further out it holds its toys (a beak in the way)
function bpKey(s) {                               // = bpKey in bud_pack.h
  let h = 2166136261;
  for (const c of s) h = Math.imul(h ^ c.charCodeAt(0), 16777619) >>> 0;
  return (h ^ h >>> 16) & 0xFFFF;
}
function bpParse(b) {                             // a buddy file -> { colors, reach, spr: walking pieces like wwPieceArt's }
  const v = new DataView(b.buffer, b.byteOffset, b.length), rgb = (o) => b[o] << 16 | b[o + 1] << 8 | b[o + 2];
  if (String.fromCharCode(...b.slice(0, 4)) !== 'PJBD' || b[4] !== 1 || v.getUint32(12, true) !== b.length) throw new Error('not a buddy file');
  const [sprites, , inks, colors] = b.slice(5, 9), pal = 40 + inks * 4, list = pal + colors * 3, spr = {};
  const names = Object.fromEntries(Object.keys(BUDW.spr).map(n => [bpKey('WALK_' + n), n]));
  for (let i = 0; i < sprites; i++) {
    const o = list + i * 10, n = names[v.getUint16(o, true)], w = b[o + 2], h = b[o + 3], c = [];
    if (!n) continue;                             // (one that pops in: no preview of those)
    for (let p = v.getUint16(o + 8, true); c.length < w * h;) {
      const k = b[p++];
      if (k < 128) for (let j = 0; j <= k; j++) c.push(rgb(pal + b[p++] * 3 - 3)); else for (let j = 127; j < k; j++) c.push(-1);
    }
    spr[n] = { w, h, ax: v.getInt8(o + 4), ay: v.getInt8(o + 5), c };
  }
  return { colors: [0, 1, 2, 3].map(i => rgb(40 + i * 4 + 1)), reach: b[9], spr };
}
const bpFile = (id) => bpFiles[id] ??= (async () => {
  const r = await fetch(SITE + 'buddies/' + id + '.bud', { cache: 'no-cache' });
  if (!r.ok) throw new Error('buddy ' + r.status);
  const bytes = new Uint8Array(await r.arrayBuffer());
  return { bytes, art: bpParse(bytes) };
})().catch(e => { delete bpFiles[id]; throw e; });
async function bpUse(id) {                        // the previews show this buddy (golden until its file is here)
  bpWant = id;
  if (!id) { bpArt = null; return; }
  try { const f = await bpFile(id); if (bpWant === id) bpArt = f.art; } catch { if (bpWant === id) bpArt = null; }
}
function bpPortrait(cv, art) {                    // the buddy standing, 28 x 28 LEDs
  const keep = bpArt, c = cv.getContext('2d'), S = 4, X = art?.reach ? 3 : 5, Y = 7;
  cv.width = cv.height = 28 * S; c.fillStyle = '#000'; c.fillRect(0, 0, cv.width, cv.height);
  const dot = (x, y, v) => { c.fillStyle = '#' + v.toString(16).padStart(6, '0'); c.fillRect(x * S, y * S, S - 1, S - 1); };
  bpArt = art;
  try {
    for (const f of [4, 12]) for (let r = 0; r < 3; r++) for (let i = 0; i < 4; i++) dot(X + f + i, Y + 18 + r, r === 2 ? bpColor(1, 0xBE5A00) : bpColor(0, 0xFF9614));
    for (const id of ['BODY', 'TOP', 'CHEEKS', 'EYES', 'SMILE']) {
      const a = wwPieceArt(id);
      a.c.forEach((v, i) => { if (v >= 0) dot(X - a.ax + i % a.w, Y - a.ay + tr(i / a.w), v); });
    }
  } finally { bpArt = keep; }
}
let budBusy = false;
function budMark() {
  $('budList').querySelectorAll('button').forEach(b => { const on = b.dataset.id === (card.buddy || ''); b.setAttribute('aria-pressed', on); b.style.outline = on ? '2px solid var(--gold,#ffbe3c)' : ''; b.disabled = budBusy; });
}
function budLoad() {                              // the card's answer is in (5-card.js showTime)
  $('budBox').hidden = !card.buddies;
  if (!card.buddies) { bpUse(''); return; }
  $('budTry').hidden = !card.budwalk;             // (two P5 one above the other have no walk)
  if (!budBusy) bpUse(card.buddy || '');
  if (!$('budList').children.length) for (const [id, name] of BUDDIES) {
    const b = document.createElement('button'), cv = document.createElement('canvas'), t = document.createElement('span');
    b.className = 'secondary'; b.dataset.id = id; b.style.cssText = 'display:flex;flex-direction:column;align-items:center;gap:6px;padding:8px;width:calc(50% - 6px);max-width:170px';
    cv.style.cssText = 'width:84px;height:84px;border-radius:6px;background:#000'; t.textContent = name;
    b.append(cv, t); b.onclick = () => budPick(id, name); $('budList').append(b);
    if (!id) bpPortrait(cv, null);
  }
  for (const b of $('budList').children) {        // the others' pictures come from the website: not there? again with the card's next answer
    const cv = b.querySelector('canvas'), id = b.dataset.id;
    if (id && !cv.drawn) bpFile(id).then(f => { if (!cv.drawn) { cv.drawn = true; bpPortrait(cv, f.art); } }).catch(() => {});
  }
  budMark();
}
async function budPick(id, name) {
  if (budBusy || id === (card.buddy || '')) return;
  const st = $('budStatus'); st.className = 'status'; st.textContent = `Sending ${name}…`;
  budBusy = true; budMark();
  try {
    const fd = new FormData();                    // a form even for golden: the card reads nothing else at this address
    if (id) {
      const f = await bpFile(id).catch(() => { throw new Error('this needs the internet, try again in a moment'); });
      fd.append('file', new Blob([f.bytes]), id + '.bud');
    } else fd.append('own', '1');
    await api('/api/buddy-art', { method: 'POST', body: fd, ms: 60000, tries: 3 });
    card.buddy = id; st.className = 'status ok'; st.textContent = `${name} is on your screen now.`;
  } catch (err) { st.className = 'status err'; st.textContent = 'Didn\'t work: ' + err.message; }
  budBusy = false; budMark(); bpUse(card.buddy || ''); updateSpace();
}
$('budTry').onclick = async () => {               // one walk with made-up weather, then the show goes on
  const st = $('budStatus'); st.className = 'status'; st.textContent = '';
  try { await api('/api/buddy?k=30', { method: 'POST' }); st.className = 'status ok'; st.textContent = 'Look at your screen: it takes one walk, then your show goes on.'; }
  catch (err) { st.className = 'status err'; st.textContent = 'Didn\'t work: ' + err.message; }
};
