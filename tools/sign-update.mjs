// Signs updates on the owner's computer (why: tools/release.mjs). The private keys stay out of the repository and off GitHub.
// Somebody with a stolen GitHub login can change everything in the repository, this file too. So signing is done by a fixed copy
// outside of it (setup), from a commit that was looked through (review), with a build made here (release).
//
// Once, in your clone:
//   node tools/sign-update.mjs new-keys      makes two keys in <home>/.pocket-jumbotron and release/keys.json (commit that).
//                                            update-key.pem signs; keep a copy of spare-key.pem off this PC, not on GitHub.
//   node tools/sign-update.mjs setup         puts the fixed copy into <home>/.pocket-jumbotron/signer. Only again when these tools
//                                            changed, after reading what changed: setup --replace
// From then on:  S=<home>/.pocket-jumbotron/signer/tools/sign-update.mjs
//   node S review [--since=<commit>]         what came to main since the last signed version. Runs nothing of it. READ IT.
//   node S release --commit=<commit> [--days=3 | --now | --hold] [--board=wf2]
//                                            builds that commit here, signs it, puts it up as a GitHub release (gh) and writes
//                                            release/<board>.json into the clone: commit + push = cards that go first get it, everyone after 3 days
//   node S everyone --now|--hold|--days=N    changes only that date
//   node S file <build.bin> --board=wf2      signs a test build for your own card: <build>-<board>-signed.bin
//   node S moves backup=https://name.example/ [usual=off] [weather=http://...] [air=http://...] [stocks=https://...symbols=]
//                                            where cards find a second website, or a service that moved (sites.ino). usual=off: the
//                                            built-in address isn't yours any more. Names everything that differs; no names = all as usual.
// --key=<file>: another key (the spare one). Lost both = cards only take updates over USB.
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import crypto from 'node:crypto';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { REPO, SITE } from './site.mjs';
import { BOARDS, checkSigned, checkText, isSigned, keysFor, makeTail, sha256, signText } from './release.mjs';

const self = fileURLToPath(import.meta.url), root = path.join(path.dirname(self), '..'), win = process.platform === 'win32';
const args = process.argv.slice(2), opt = (n) => { const a = args.find(x => x === '--' + n || x.startsWith(`--${n}=`)); return a && (a.split('=').slice(1).join('=') || true); };
const [cmd, file] = args.filter(a => !a.startsWith('--'));
const home = path.join(os.homedir(), '.pocket-jumbotron'), fixed = path.join(home, 'signer'), keyFile = opt('key') || path.join(home, 'update-key.pem');
const die = (m) => { console.error(m); process.exit(1); }, stop = (m) => { throw new Error(m); };   // stop: tidies up first
const readJson = (f, or = null) => fs.existsSync(f) ? JSON.parse(fs.readFileSync(f, 'utf8')) : or;
const writeJson = (f, o) => { fs.mkdirSync(path.dirname(f), { recursive: true }); fs.writeFileSync(f, JSON.stringify(o, null, 2) + '\n'); };
const signer = readJson(path.join(root, 'signer.json')), clone = signer ? signer.clone : root, dir = path.join(clone, 'release');
const git = (...a) => execFileSync('git', a, { cwd: clone, maxBuffer: 1 << 28 }).toString().trim();
const day = () => opt('now') ? new Date().toISOString() : opt('hold') ? 'hold' : new Date(Date.now() + (+opt('days') || 3) * 864e5).toISOString();
const keys = keysFor();                          // the fixed copy has its own list
const privateKey = () => fs.existsSync(keyFile) ? crypto.createPrivateKey(fs.readFileSync(keyFile)) : die(`no key at ${keyFile}`);
function sign(bin, board, version) {
  const tail = makeTail(bin, board, version, privateKey());
  if (!checkSigned(Buffer.concat([bin, tail]), board, version, keys)) stop('this key is not one of the two in release/keys.json');
  return tail;
}
const boards = opt('board') ? [opt('board')] : Object.keys(BOARDS);
if (boards.some(b => !BOARDS[b])) die('board: ' + Object.keys(BOARDS).join(' or '));
if (['review', 'release', 'file', 'moves', 'everyone'].includes(cmd) && keys.length && !signer)
  die(`Use the fixed copy, not the one in the repository:\n  node ${path.join(fixed, 'tools/sign-update.mjs')} ${args.join(' ')}\n(first time: node tools/sign-update.mjs setup)`);
const doneFile = path.join(home, 'signed.json'), done = readJson(doneFile, {});   // here, not in the repository: { commit, version, reviewed }
const PARTS = ['sign-update.mjs', 'release.mjs', 'site.mjs'];

if (cmd === 'new-keys') {
  if (keys.length) die('release/keys.json has this copy\'s keys already. New ones would lock out every card that knows them.');
  const names = ['update-key.pem', 'spare-key.pem'].map(n => path.join(home, n));
  if (names.some(n => fs.existsSync(n))) die(`there are keys in ${home} already`);
  fs.mkdirSync(home, { recursive: true, mode: 0o700 });
  const made = names.map(n => {
    const { publicKey, privateKey } = crypto.generateKeyPairSync('ec', { namedCurve: 'prime256v1' });
    fs.writeFileSync(n, privateKey.export({ type: 'pkcs8', format: 'pem' }), { mode: 0o600, flag: 'wx' });
    return publicKey.export({ type: 'spki', format: 'der' }).toString('hex');
  });
  writeJson(path.join(dir, 'keys.json'), { repo: REPO, keys: made });
  console.log(`Keys: ${home}\nKeep a copy of spare-key.pem somewhere else (your own cloud drive, not GitHub). Commit release/keys.json, then: node tools/sign-update.mjs setup`);
} else if (cmd === 'setup') {
  if (signer) die('run this one from your clone');
  if (!keys.length) die('no keys yet: node tools/sign-update.mjs new-keys');
  const to = (p) => path.join(fixed, 'tools', p), from = (p) => path.join(root, 'tools', p);
  if (fs.existsSync(fixed)) {
    const other = PARTS.filter(p => !fs.existsSync(to(p)) || !fs.readFileSync(to(p)).equals(fs.readFileSync(from(p))));
    const known = readJson(path.join(fixed, 'release/keys.json'));
    if (JSON.stringify(known?.keys) !== JSON.stringify(keys)) die('release/keys.json is not the one the fixed copy knows. Nothing changed. Did you change the keys?');
    if (!other.length) { console.log('The fixed copy is up to date.'); process.exit(0); }
    if (!opt('replace')) die(`Different from the fixed copy: ${other.join(', ')}. Compare them first:\n${other.map(p => `  git diff --no-index "${to(p)}" "${from(p)}"`).join('\n')}\nthen: setup --replace`);
  }
  fs.mkdirSync(path.join(fixed, 'tools'), { recursive: true });
  for (const p of PARTS) fs.copyFileSync(from(p), to(p));
  writeJson(path.join(fixed, 'release/keys.json'), { repo: REPO, keys });
  writeJson(path.join(fixed, 'signer.json'), { repo: REPO, site: SITE, clone: root });
  console.log(`Ready: node ${to('sign-update.mjs')} review`);
} else if (cmd === 'review') {
  git('fetch', 'origin', 'main');
  const now = git('rev-parse', 'FETCH_HEAD'), since = opt('since') || done.commit;
  if (!since) die('No version was signed here yet. Say from where to look: --since=<commit of the last version you trust>');
  if (since.startsWith('-')) die('not a commit: ' + since);
  const a = git('rev-parse', '--verify', since + '^{commit}');
  try { git('merge-base', '--is-ancestor', a, now); } catch { die(`${a} isn't part of main any more: somebody rewrote its history. Find out why before you sign anything.`); }
  // What others wrote is shown without characters that could hide lines on the screen.
  const plain = (t) => t.replace(/[\x00-\x08\x0b-\x1f\x7f-\x9f\u200b-\u200f\u2028-\u202e\u2066-\u2069]/g, '?');
  const files = git('diff', '--name-only', '--no-renames', '-z', a, now).split('\0').filter(Boolean);
  console.log(plain(`Commits since ${a.slice(0, 10)}:\n${git('log', '--no-merges', '--date=short', '--format=%h %ad %an: %s', a + '..' + now)}\n\nFiles:\n${git('diff', '--stat=150', '--no-renames', '--text', a, now)}`));
  const care = files.filter(f => /^(tools\/|\.github\/|release\/|firmware\/libraries\/)|\.(a|bin|wasm|gz|ps1|sh)$|(^|\/)\.git[a-z]+$|partitions|signed\.h|gate\.ino|sites\.ino|online\.ino/.test(f));
  if (care.length) console.log(plain(`\nLook at these with special care (they run on this PC, guard the cards, or can hide changes):\n  ${care.join('\n  ')}`));
  writeJson(doneFile, { ...done, reviewed: now });
  console.log(`\nEverything in it: git diff --text --no-ext-diff --no-textconv ${a.slice(0, 10)} ${now.slice(0, 10)}\nOnly if all of it is yours: node ${self} release --commit=${now}`);
} else if (cmd === 'release') {
  const commit = opt('commit');
  if (!/^[0-9a-f]{40}$/.test(commit || '')) die('--commit=<all 40 characters, as review says them>');
  if (commit !== done.reviewed) die('Look through this commit first: review');
  privateKey();
  const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'pj-sign-')), tree = path.join(tmp, 'src'), out = [];
  const env = { ...process.env, GITHUB_REPOSITORY: REPO, PJ_SITE: SITE }, run = (c, a) => execFileSync(c, a, { cwd: tree, env, stdio: ['ignore', 'inherit', 'inherit'] });
  const cli = process.env.ARDUINO_CLI || (win ? path.join(os.homedir(), 'AppData/Local/Programs/arduino-cli/arduino-cli.exe') : 'arduino-cli');
  const gitBash = 'C:/Program Files/Git/bin/bash.exe', bash = win && fs.existsSync(gitBash) ? gitBash : 'bash';
  git('worktree', 'add', '--detach', tree, commit);   // nothing from the clone's own folder gets in
  try {
    const version = /FW_VERSION = "([\w.-]+)"/.exec(fs.readFileSync(path.join(tree, 'firmware/pocket_jumbotron/pocket_jumbotron.ino'), 'utf8'))[1];
    const k = readJson(path.join(tree, 'release/keys.json'));
    if (JSON.stringify(k?.keys) !== JSON.stringify(keys)) stop('this commit has other keys in release/keys.json: cards with it would take somebody else\'s software');
    execFileSync('npm', ['ci', '--ignore-scripts', '--no-audit', '--no-fund'], { cwd: path.join(tree, 'tools'), env, stdio: ['ignore', 'inherit', 'inherit'], shell: win });   // (Windows: npm is a .cmd)
    run(process.execPath, ['tools/build-web.mjs']);
    for (const board of boards) {
      if (board === 'wf2') run(cli, ['compile', '-b', 'esp32:esp32:esp32s3:FlashMode=dio,FlashSize=8M,CDCOnBoot=cdc,USBMode=hwcdc,PSRAM=disabled', '--build-property', 'upload.maximum_size=1835008', '--libraries', 'firmware/libraries', '--output-dir', 'firmware/build/pocket_jumbotron', 'firmware/pocket_jumbotron']);
      else run(bash, ['tools/build-waveshare.sh', cli.replaceAll('\\', '/')]);
      const bin = fs.readFileSync(path.join(tree, `firmware/build/${board === 'wf2' ? 'pocket_jumbotron' : 'waveshare'}/pocket_jumbotron.ino.bin`));
      if (bin[0] !== 0xE9 || !bin.includes(version) || keys.some(x => !bin.includes(Buffer.from(x, 'hex')))) stop(`${board}: the build is not right`);
      const tail = sign(bin, board, version), name = path.join(tmp, `${board}-${version}-signed.bin`);
      if (bin.length + tail.length > BOARDS[board].max) stop(`${board}: too big for its slot`);
      fs.writeFileSync(name, Buffer.concat([bin, tail]));
      out.push({ board, name, order: { version, commit, sha256: sha256(bin), tail: tail.toString('hex'), signed: new Date().toISOString(), everyone: day() } });
    }
    const gh = process.env.GH || (win && fs.existsSync(path.join(os.homedir(), 'AppData/Local/Programs/gh/bin/gh.exe')) ? path.join(os.homedir(), 'AppData/Local/Programs/gh/bin/gh.exe') : 'gh');
    if (!opt('no-upload')) {
      let there = true; try { execFileSync(gh, ['release', 'view', 'v' + version, '--repo', REPO], { stdio: 'ignore' }); } catch { there = false; }
      execFileSync(gh, there ? ['release', 'upload', 'v' + version, ...out.map(o => o.name), '--clobber', '--repo', REPO]
        : ['release', 'create', 'v' + version, ...out.map(o => o.name), '--target', commit, '--title', version, '--notes', 'Signed update files. New screens: use the installer on the website.', '--repo', REPO], { stdio: 'inherit' });
    }
    for (const o of out) { writeJson(path.join(dir, o.board + '.json'), o.order); console.log(`${o.board} ${version}: signed. Everyone: ${o.order.everyone}`); }
    writeJson(doneFile, { ...done, commit, version });
    if (opt('no-upload')) console.log(`Files: ${tmp}`);
    console.log(`Commit and push release/ to main (in ${clone}).`);
  } finally {
    try { git('worktree', 'remove', '--force', tree); } catch {}
    if (!opt('no-upload')) fs.rmSync(tmp, { recursive: true, force: true });
  }
} else if (cmd === 'everyone') {
  if (!opt('now') && !opt('hold') && !opt('days')) die('--now, --hold or --days=N');
  for (const board of boards) {
    const f = path.join(dir, board + '.json'), o = readJson(f); if (!o) continue;
    o.everyone = day(); writeJson(f, o);
    console.log(`${board} ${o.version}: everyone ${o.everyone}. Commit and push release/ to main.`);
  }
} else if (cmd === 'moves') {
  const f = path.join(dir, 'moves.json'), old = readJson(f), m = args.filter(a => !a.startsWith('--')).slice(1);
  // The number only goes up: a lower one would never be taken by the cards. The repository's counts only with our signature, or
  // somebody could push it to the end of the numbers.
  const real = old?.repo === REPO && (!keys.length || checkText(String(old.moves), String(old.sig), keys));
  if (old && !real) console.log('release/moves.json isn\'t signed by you: its number is ignored.');
  const no = Math.max(done.moves || 0, real ? +/;no=(\d+)/.exec(old.moves)[1] : 0) + 1;
  if (no > 999999) die('the number is too high for the cards');
  for (const x of m) {
    const [, k, u] = /^(\w+)=(.*)$/.exec(x) || [];
    const ok = { backup: /^https:\/\/[a-z0-9.-]*[a-z][a-z0-9.-]*\/([\w.~-]+\/)*$/i, usual: /^off$/, weather: /^http:\/\/[\w.\/-]+[^\/]$/, air: /^http:\/\/[\w.\/-]+[^\/]$/, stocks: /^https:\/\/[^;\s"\\]+=$/ }[k];
    if (!ok || !ok.test(u) || u.length > (k === 'stocks' ? 160 : 100)) die('not usable: ' + x);
  }
  if (m.includes('usual=off') && !m.some(x => x.startsWith('backup='))) die('usual=off needs backup=, or cards would have no website at all');
  const moves = ['PJMOVES1', 'no=' + no, ...m].join(';');
  writeJson(f, { repo: REPO, moves, sig: keys.length ? signText(moves, privateKey()) : '' });
  writeJson(doneFile, { ...done, moves: no });
  console.log(moves + '\nCommit and push release/ to main.');
} else if (cmd === 'file' && file && opt('board')) {
  const board = opt('board'), bin = fs.readFileSync(file);
  if (isSigned(bin)) die('signed already');
  const version = opt('version') || /FW_VERSION = "([^"]+)"/.exec(fs.readFileSync(path.join(clone, 'firmware/pocket_jumbotron/pocket_jumbotron.ino'), 'utf8'))[1];
  if (bin[0] !== 0xE9 || !bin.includes(version)) die(`not a build of ${version} (--version=...)`);
  const out = file.replace(/\.bin$/, '') + `-${board}-signed.bin`;
  fs.writeFileSync(out, Buffer.concat([bin, sign(bin, board, version)])); console.log(out);
} else die(fs.readFileSync(self, 'utf8').split('\n').filter(l => l.startsWith('//')).join('\n'));
