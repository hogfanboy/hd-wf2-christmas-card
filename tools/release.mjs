// Which software the website offers to which cards (build-install.mjs and publish-waveshare.mjs call offer() for their board).
//
// Without a key (release/keys.json missing or made for another copy of the project): the build goes to every card, as ever.
// With one, a build from here never reaches a card. The owner's computer builds the software itself from the commit that was looked
// through, signs it and puts it up as a GitHub release (tools/sign-update.mjs release), which then writes release/<board>.json:
//   { version, commit, sha256 (of the unsigned build), tail (the 128 signed bytes, hex), signed, everyone: date or "hold" }
//   info-early.json       cards with "Get new versions first": at once
//   info.json             everyone: from that date on ("hold" = not until somebody changes it)
// The private key never goes to GitHub, so a stolen GitHub login can't make software that the cards take.
// The files that are offered now come back from the website itself, so a new build (or a lost cache) never takes them away.
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import { fileURLToPath } from 'node:url';
import { REPO, SITE } from './site.mjs';

const root = path.join(path.dirname(fileURLToPath(import.meta.url)), '..');
export const BOARDS = {
  wf2: { info: 'info', file: 'pocket-jumbotron-app', max: 0x1C0000 },
  waveshare: { info: 'info-waveshare', file: 'pocket-jumbotron-waveshare', max: 0x600000 },
};
export const sha256 = (b) => crypto.createHash('sha256').update(b).digest('hex');
export const fwVersion = () => /FW_VERSION = "([^"]+)"/.exec(fs.readFileSync(path.join(root, 'firmware/pocket_jumbotron/pocket_jumbotron.ino'), 'utf8'))[1];

// ---------- Keys and signatures (the card's side: firmware signed.h) ----------
export function keysFor(repo = REPO, dir = path.join(root, 'release')) {
  const f = path.join(dir, 'keys.json'); if (!fs.existsSync(f)) return [];
  const k = JSON.parse(fs.readFileSync(f, 'utf8'));
  if (String(k.repo).toLowerCase() !== repo.toLowerCase()) return [];       // came along with a copy: those keys aren't its own
  if (!Array.isArray(k.keys) || !k.keys.length || k.keys.some(h => !/^3059[0-9a-f]{178}$/.test(h))) throw new Error('release/keys.json is damaged');
  return k.keys;
}
const TAIL = 128, NAMED = 48;
const field = (s, n) => { const b = Buffer.alloc(n); if (Buffer.byteLength(s) >= n) throw new Error('too long: ' + s); b.write(s); return b; };
export function makeTail(bin, board, version, privateKey) {
  const head = Buffer.concat([Buffer.from('PJSIGN1\0'), field(board, 16), field(version, 24)]);
  const sig = crypto.sign('sha256', Buffer.concat([bin, head]), privateKey);
  return Buffer.concat([head, Buffer.from([sig.length]), sig, Buffer.alloc(TAIL - NAMED - 1 - sig.length)]);
}
export const isSigned = (b) => b.length > TAIL && b.toString('latin1', b.length - TAIL, b.length - TAIL + 8) === 'PJSIGN1\0';
export const unsigned = (b) => isSigned(b) ? b.subarray(0, b.length - TAIL) : b;
export function checkSigned(b, board, version, keys) {
  if (!isSigned(b)) return false;
  const t = b.subarray(b.length - TAIL), text = (a, n) => t.toString('latin1', a, a + n).split('\0')[0];
  return text(8, 16) === board && text(24, 24) === version
    && keys.some(k => crypto.verify('sha256', b.subarray(0, b.length - TAIL + NAMED), crypto.createPublicKey({ key: Buffer.from(k, 'hex'), format: 'der', type: 'spki' }), t.subarray(49, 49 + t[48])));
}

// ---------- What is offered now ----------
async function get(site, p) {
  for (let i = 0; ; i++) {
    try {
      const r = await fetch(`${site}${p}?t=${Date.now()}`, { cache: 'no-store', signal: AbortSignal.timeout(60000) });
      if (r.status === 404) return null;
      if (r.ok) return Buffer.from(await r.arrayBuffer());
      throw new Error('HTTP ' + r.status);
    } catch (e) { if (i >= 2) throw new Error(`can't read ${site}${p} (${e.message}): nothing is published, the website stays as it is`); }
  }
}
async function live(site, info) {
  const j = await get(site, `firmware/${info}.json`); if (!j) return null;
  const o = JSON.parse(j), bin = await get(site, 'firmware/' + o.app.file);
  if (!bin || sha256(bin) !== (o.app.sha256 || sha256(bin)) || bin.length !== o.app.size) throw new Error(`the website's ${o.app.file} doesn't match ${info}.json: nothing is published`);
  return { version: o.version, built: o.built, bin };
}

// { all, early }: each { version, built, bin }
export const released = (board, version, repo = REPO) => `https://github.com/${repo}/releases/download/v${version}/${board}-${version}-signed.bin`;
async function fromRelease(board, version) {
  try { const r = await fetch(released(board, version), { signal: AbortSignal.timeout(60000) }); return r.ok ? Buffer.from(await r.arrayBuffer()) : null; } catch { return null; }
}
export async function choose({ board, bin, version, keys = keysFor(), order, site = SITE, now = Date.now(), fetchSigned = fromRelease }) {
  const built = { version, built: new Date(now).toISOString(), bin };
  if (!keys.length) return { all: built, early: built };
  const b = BOARDS[board], all = await live(site, b.info), early = all && await live(site, b.info + '-early') || all;
  let signed = null;
  if (order) {
    const find = (l) => l.map(x => x && unsigned(x)).find(x => x && sha256(x) === order.sha256);
    const src = find([early?.bin, all?.bin, bin]) || find([await fetchSigned(board, order.version)]);
    if (src) {
      signed = { version: order.version, built: order.signed, bin: Buffer.concat([src, Buffer.from(order.tail, 'hex')]) };
      if (!checkSigned(signed.bin, board, order.version, keys)) throw new Error(`release/${board}.json: the signature is wrong`);
      if (signed.bin.length > b.max) throw new Error('the signed file is too big for its slot');
    } else console.log(`::warning::release/${board}.json is signed, but its file isn't in the GitHub release v${order.version}: everything stays as it is`);
  }
  const due = signed && order.everyone !== 'hold' && now >= Date.parse(order.everyone);
  // The very first publishing of a copy has nothing online yet: its own build, or there would be nothing to install.
  return { all: (due ? signed : all) || built, early: signed || early || built };
}

// Writes a board's files and lists into docs/firmware; returns what everyone gets. extra: more fields for info.json (install image).
export async function offer(board, bin, selfUpdate = true) {
  const b = BOARDS[board], out = path.join(root, 'docs/firmware'), version = fwVersion();
  const CI = !!process.env.GITHUB_ACTIONS, keys = CI ? keysFor() : [];       // a build on a PC publishes nothing: just its own files
  if (bin[0] !== 0xE9 || !bin.includes(version)) throw new Error(`the ${board} build is missing or of another version`);
  if (bin.length + (keys.length ? TAIL : 0) > b.max) throw new Error(`the ${board} build is too big for its slot`);
  const of = path.join(root, 'release', board + '.json'), order = fs.existsSync(of) ? JSON.parse(fs.readFileSync(of, 'utf8')) : null;
  const { all, early } = await choose({ board, bin, version, keys, order });
  fs.mkdirSync(out, { recursive: true });
  const list = (r, file) => ({ version: r.version, built: r.built, app: { file, size: r.bin.length, ...(selfUpdate && { sha256: sha256(r.bin) }) } });
  const put = (name, o) => fs.writeFileSync(path.join(out, name), JSON.stringify(o, null, 2));
  const lists = { all: { ...list(all, b.file + '.bin'), ...extras() }, early: { ...list(early, b.file + '-early.bin'), ...extras() } };
  fs.writeFileSync(path.join(out, b.file + '.bin'), all.bin); fs.writeFileSync(path.join(out, b.file + '-early.bin'), early.bin);
  if (JSON.stringify(lists.all, null, 2).length > 1600) throw new Error('the list is too long: older cards read 2000 bytes, and the install image comes on top');
  put(b.info + '.json', lists.all); put(b.info + '-early.json', lists.early);
  console.log(`${board}: everyone gets ${all.version}, cards that go first ${early.version}${keys.length ? '; built ' + version : ''}`);
  return { ...all, info: lists.all };
}

// Also in every list (firmware sites.ino): the signed message about moved addresses and the app for the card's own copy. Last, and
// with these names: older cards take the first "file" after "app".
export const signText = (text, key) => crypto.sign('sha256', Buffer.from(text), key).toString('hex');
export const checkText = (text, sig, keys) => keys.some(k => crypto.verify('sha256', Buffer.from(text), crypto.createPublicKey({ key: Buffer.from(k, 'hex'), format: 'der', type: 'spki' }), Buffer.from(sig, 'hex')));
function extras() {
  const o = {}, mf = path.join(root, 'release/moves.json'), gz = path.join(root, 'docs/app/index.html.gz');
  if (fs.existsSync(mf)) {
    const m = JSON.parse(fs.readFileSync(mf, 'utf8')), keys = keysFor();
    if (m.repo.toLowerCase() === REPO.toLowerCase()) {
      if (keys.length && !checkText(m.moves, m.sig, keys)) throw new Error('release/moves.json: the signature is wrong');
      o.moves = m.moves; o.movesSig = m.sig;
    }
  }
  if (fs.existsSync(gz)) {
    const b = fs.readFileSync(gz), key = fs.readFileSync(path.join(root, 'docs/app/key.txt'), 'utf8').trim();
    o.page = { file: 'app/index.html.gz', size: b.length, sha256: sha256(b), key };
  }
  return o;
}
