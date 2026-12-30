// Signs updates on the owner's computer (why: tools/release.mjs). The private keys stay out of the repository and off GitHub.
//   node tools/sign-update.mjs new-keys              once: makes two keys in <home>/.pocket-jumbotron and release/keys.json
//                                                    (commit that). update-key.pem signs; keep a copy of spare-key.pem off this PC, not on GitHub.
//   node tools/sign-update.mjs release [--days=3 | --now | --hold] [--board=wf2]
//                                                    signs the builds waiting on the website and writes release/<board>.json:
//                                                    commit + push = cards that go first get it now, everyone after 3 days
//   node tools/sign-update.mjs everyone --now|--hold|--days=N     changes only that date
//   node tools/sign-update.mjs file <build.bin> --board=wf2       signs a test build for your own card: <build>-<board>-signed.bin
//   node tools/sign-update.mjs moves backup=https://name.example/ [weather=http://...] [air=http://...] [stocks=https://...symbols=]
//                                                    where cards find a second website, or a service that moved (sites.ino).
//                                                    Names everything that differs from the usual; no names = all as usual.
// --key=<file>: another key (the spare one). Lost both = cards only take updates over USB.
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import crypto from 'node:crypto';
import { fileURLToPath } from 'node:url';
import { REPO, SITE } from './site.mjs';
import { BOARDS, checkSigned, fwVersion, isSigned, keysFor, makeTail, sha256, signText } from './release.mjs';

const root = path.join(path.dirname(fileURLToPath(import.meta.url)), '..'), dir = path.join(root, 'release');
const args = process.argv.slice(2), opt = (n) => { const a = args.find(x => x === '--' + n || x.startsWith(`--${n}=`)); return a && (a.split('=').slice(1).join('=') || true); };
const [cmd, file] = args.filter(a => !a.startsWith('--'));
const home = path.join(os.homedir(), '.pocket-jumbotron'), keyFile = opt('key') || path.join(home, 'update-key.pem');
const die = (m) => { console.error(m); process.exit(1); };
const day = () => opt('now') ? new Date().toISOString() : opt('hold') ? 'hold' : new Date(Date.now() + (+opt('days') || 3) * 864e5).toISOString();
function sign(bin, board, version) {
  if (!fs.existsSync(keyFile)) die(`no key at ${keyFile}`);
  const tail = makeTail(bin, board, version, crypto.createPrivateKey(fs.readFileSync(keyFile)));
  if (!checkSigned(Buffer.concat([bin, tail]), board, version, keysFor())) die('this key is not one of the two in release/keys.json');
  return tail;
}
const boards = opt('board') ? [opt('board')] : Object.keys(BOARDS);
if (boards.some(b => !BOARDS[b])) die('board: ' + Object.keys(BOARDS).join(' or '));

if (cmd === 'new-keys') {
  if (keysFor().length) die('release/keys.json has this copy\'s keys already. New ones would lock out every card that knows them.');
  const names = ['update-key.pem', 'spare-key.pem'].map(n => path.join(home, n));
  if (names.some(n => fs.existsSync(n))) die(`there are keys in ${home} already`);
  fs.mkdirSync(home, { recursive: true, mode: 0o700 });
  const keys = names.map(n => {
    const { publicKey, privateKey } = crypto.generateKeyPairSync('ec', { namedCurve: 'prime256v1' });
    fs.writeFileSync(n, privateKey.export({ type: 'pkcs8', format: 'pem' }), { mode: 0o600, flag: 'wx' });
    return publicKey.export({ type: 'spki', format: 'der' }).toString('hex');
  });
  fs.mkdirSync(dir, { recursive: true });
  fs.writeFileSync(path.join(dir, 'keys.json'), JSON.stringify({ repo: REPO, keys }, null, 2) + '\n');
  console.log(`Keys: ${home}\nKeep a copy of spare-key.pem somewhere else (your own cloud drive, not GitHub). Commit release/keys.json.`);
} else if (cmd === 'release') {
  for (const board of boards) {
    const get = async (p) => { const r = await fetch(`${SITE}firmware/next/${p}?t=${Date.now()}`); if (!r.ok) die(`${p}: HTTP ${r.status}. Has the build finished?`); return Buffer.from(await r.arrayBuffer()); };
    const next = JSON.parse(await get(board + '.json')), bin = await get(board + '.bin');
    if (sha256(bin) !== next.sha256 || !bin.includes(next.version)) die(`${board}: the download is damaged, try again`);
    if (next.version !== fwVersion()) die(`${board}: the website has ${next.version} waiting, this folder is ${fwVersion()}. Pull main, or wait for the build.`);
    const order = { version: next.version, sha256: next.sha256, tail: sign(bin, board, next.version).toString('hex'), signed: new Date().toISOString(), everyone: day() };
    fs.writeFileSync(path.join(dir, board + '.json'), JSON.stringify(order, null, 2) + '\n');
    console.log(`${board} ${next.version}: signed. Everyone: ${order.everyone}`);
  }
  console.log('Commit and push release/ to main.');
} else if (cmd === 'everyone') {
  if (!opt('now') && !opt('hold') && !opt('days')) die('--now, --hold or --days=N');
  for (const board of boards) {
    const f = path.join(dir, board + '.json'); if (!fs.existsSync(f)) continue;
    const o = JSON.parse(fs.readFileSync(f, 'utf8')); o.everyone = day(); fs.writeFileSync(f, JSON.stringify(o, null, 2) + '\n');
    console.log(`${board} ${o.version}: everyone ${o.everyone}. Commit and push release/ to main.`);
  }
} else if (cmd === 'moves') {
  const f = path.join(dir, 'moves.json'), old = fs.existsSync(f) ? JSON.parse(fs.readFileSync(f, 'utf8')) : null;
  const no = old?.repo === REPO ? +/;no=(\d+)/.exec(old.moves)[1] + 1 : 1, m = args.filter(a => !a.startsWith('--')).slice(1);
  for (const x of m) {
    const [, k, u] = /^(\w+)=(.*)$/.exec(x) || [];
    const ok = { backup: /^https:\/\/[a-z0-9.-]*[a-z][a-z0-9.-]*\/([\w.~-]+\/)*$/i, weather: /^http:\/\/[\w.\/-]+[^\/]$/, air: /^http:\/\/[\w.\/-]+[^\/]$/, stocks: /^https:\/\/[^;\s"\\]+=$/ }[k];
    if (!ok || !ok.test(u) || u.length > (k === 'stocks' ? 160 : 100)) die('not usable: ' + x);
  }
  const moves = ['PJMOVES1', 'no=' + no, ...m].join(';');
  if (keysFor().length && !fs.existsSync(keyFile)) die(`no key at ${keyFile}`);
  fs.mkdirSync(dir, { recursive: true });
  fs.writeFileSync(f, JSON.stringify({ repo: REPO, moves, sig: keysFor().length ? signText(moves, crypto.createPrivateKey(fs.readFileSync(keyFile))) : '' }, null, 2) + '\n');
  console.log(moves + '\nCommit and push release/ to main.');
} else if (cmd === 'file' && file && opt('board')) {
  const bin = fs.readFileSync(file), version = opt('version') || fwVersion(), board = opt('board');
  if (isSigned(bin)) die('signed already');
  if (bin[0] !== 0xE9 || !bin.includes(version)) die(`not a build of ${version} (--version=...)`);
  const out = file.replace(/\.bin$/, '') + `-${board}-signed.bin`;
  fs.writeFileSync(out, Buffer.concat([bin, sign(bin, board, version)])); console.log(out);
} else die(fs.readFileSync(fileURLToPath(import.meta.url), 'utf8').split('\n').filter(l => l.startsWith('//')).join('\n'));
