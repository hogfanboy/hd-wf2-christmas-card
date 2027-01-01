// Which weather buddy the card has. The golden one is part of its software; any other is one file on the website
// (docs/buddies/, made by tools/make-buddy.py), which the app sends when it is picked, so a card only ever holds that one.
// "No buddy" is a setting of its own (nobud): the card keeps the buddy it has, for when it is wanted again.
// The same file draws the previews here (the card's bud_pack.h tells how it is laid out). Website copy only, like 8-walk.js.
const BUDDIES = [['', 'Golden buddy'], ['razorback', 'Razorback'], ['beaky', 'Beaky'], ['penguin', 'Penguin'], ['frog', 'Frog'], ['puppy', 'Puppy'], ['cat', 'Cat'], ['panda', 'Panda'], ['owl', 'Owl'], ['unicorn', 'Unicorn'], ['dino', 'Dino'], ['robot', 'Robot'], ['monster', 'Monster']];   // a new one: tools/buddies/<id>.py, then a line here
const NO_BUDDY = '-', budNow = () => card.nobuddy ? NO_BUDDY : card.buddy || '';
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
  const ink = {}, sm = {};                        // its small pictures (one P5's; here: the stocks' board), one letter per LED
  for (let i = 4; i < inks; i++) ink[String.fromCharCode(b[40 + i * 4])] = rgb(41 + i * 4);
  for (let i = 0; i < b[6]; i++) { const o = list + sprites * 10 + i * 8; let a = ''; for (let p = v.getUint16(o + 6, true); b[p]; p++) a += String.fromCharCode(b[p]); sm[v.getUint16(o, true)] = { w: b[o + 2], dx: v.getInt8(o + 3), dy: v.getInt8(o + 4), a }; }
  return { colors: [0, 1, 2, 3].map(i => rgb(40 + i * 4 + 1)), reach: b[9], spr, ink, sm };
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
function budNone(cv) {                            // the sun and the temperature colors, nobody there
  const c = cv.getContext('2d'), S = 4, dot = (x, y, v) => { c.fillStyle = hexC(v); c.fillRect(x * S, y * S, S - 1, S - 1); };
  cv.width = cv.height = 28 * S; c.fillStyle = '#000'; c.fillRect(0, 0, cv.width, cv.height); cv.drawn = true;
  for (let y = -5; y <= 5; y++) for (let x = -5; x <= 5; x++) if (x * x + y * y < 28) dot(19 + x, 8 + y, 0xFFC81E);
  for (let x = 2; x < 26; x++) for (let y = 27 - tr(5 + 4 * Math.sin(x / 4 - 1)); y < 27; y++) dot(x, y, mixC(0x3CDCC8, 0xFFB428, x / 26));
}
let budBusy = false;
function budMark() {
  $('budList').querySelectorAll('button').forEach(b => { const on = b.dataset.id === budNow(); b.setAttribute('aria-pressed', on); b.style.outline = on ? '2px solid var(--gold,#ffbe3c)' : ''; b.disabled = budBusy; });
  $('budTry').hidden = !card.budwalk || !!card.nobuddy;   // (two P5 one above the other have no walk)
}
function budLoad() {                              // the card's answer is in (5-card.js showTime)
  $('budBox').hidden = !card.buddies;
  if (!card.buddies) { bpUse(''); return; }
  if (!budBusy) bpUse(card.buddy || '');
  if (!$('budList').children.length) for (const [id, name] of card.nobuddy === undefined ? BUDDIES : [...BUDDIES, [NO_BUDDY, 'No buddy: clean, professional look']]) {
    const b = document.createElement('button'), cv = document.createElement('canvas'), t = document.createElement('span');
    b.className = 'secondary'; b.dataset.id = id; b.style.cssText = 'display:flex;flex-direction:column;align-items:center;gap:6px;padding:8px;width:calc(50% - 6px);max-width:170px';
    cv.style.cssText = 'width:84px;height:84px;border-radius:6px;background:#000'; t.textContent = name;
    b.append(cv, t); b.onclick = () => budPick(id, name); $('budList').append(b);
    if (!id) bpPortrait(cv, null);
    if (id === NO_BUDDY) budNone(cv);
  }
  for (const b of $('budList').children) {        // the others' pictures come from the website: not there? again with the card's next answer
    const cv = b.querySelector('canvas'), id = b.dataset.id;
    if (id && id !== NO_BUDDY && !cv.drawn) bpFile(id).then(f => { if (!cv.drawn) { cv.drawn = true; bpPortrait(cv, f.art); } }).catch(() => {});
  }
  budMark(); budFresh();
}
async function budSend(id) {                      // the card gets this one's file; it turns the buddy back on by itself
  const fd = new FormData();                      // a form even for golden: the card reads nothing else at this address
  if (id) {
    const f = await bpFile(id).catch(() => { throw new Error('this needs the internet, try again in a moment'); });
    fd.append('file', new Blob([f.bytes]), id + '.bud');
  } else fd.append('own', '1');
  await api('/api/buddy-art', { method: 'POST', body: fd, ms: 60000, tries: 3 });
  card.buddy = id;
}
// The card's buddy was drawn anew since it was picked: it gets today's file by itself, once each time the app opens.
// Not while a show is being sent, and not when the buddy is off (a new file would turn it on again).
let budAsked = false;
async function budFresh() {
  const id = card.buddy;
  if (budAsked || budBusy || sending || !id || !card.buddyCrc || card.nobuddy || !BUDDIES.some(b => b[0] === id)) return;
  budAsked = true;
  try {
    const { bytes } = await bpFile(id);
    if (new DataView(bytes.buffer).getUint32(20, true) === card.buddyCrc || budBusy || sending || card.buddy !== id || card.nobuddy) return;
    budBusy = true; budMark();
    await budSend(id);
  } catch {} finally { if (budBusy) { budBusy = false; budMark(); } }   // (no internet, no room: the one it has stays)
}
async function budPick(id, name) {
  if (budBusy || id === budNow()) return;
  const st = $('budStatus'), none = id === NO_BUDDY; st.className = 'status'; st.textContent = none ? 'Saving…' : `Sending ${name}…`;
  budBusy = true; budMark();
  try {
    if (none || (card.nobuddy && id === (card.buddy || ''))) await api('/api/settings?nobud=' + +none, { method: 'POST', tries: 3 });   // off, or the one it has comes back
    else await budSend(id);
    if (card.nobuddy !== undefined) card.nobuddy = none;
    items.forEach(i => i.visitRow?.());
    st.className = 'status ok'; st.textContent = none ? 'The buddy is off: clean weather screens and clocks from now on.' : `${name} is on your screen now.`;
  } catch (err) { st.className = 'status err'; st.textContent = 'Didn\'t work: ' + err.message; }
  budBusy = false; budMark(); bpUse(card.buddy || ''); updateSpace();
}
$('budTry').onclick = async () => {               // one walk with made-up weather, then the show goes on
  const st = $('budStatus'); st.className = 'status'; st.textContent = '';
  try { await api('/api/buddy?k=30', { method: 'POST' }); st.className = 'status ok'; st.textContent = 'Look at your screen: it takes one walk, then your show goes on.'; }
  catch (err) { st.className = 'status err'; st.textContent = 'Didn\'t work: ' + err.message; }
};
