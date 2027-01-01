// The whole way of a signed release on the owner's PC (sign-update.mjs) with a made-up repository, compiler and GitHub.
// Usage: node tools/test-signer.mjs
import fs from 'node:fs'; import os from 'node:os'; import path from 'node:path';
import { execFileSync, spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { checkSigned } from './release.mjs';
const here = path.dirname(fileURLToPath(import.meta.url)), T = fs.mkdtempSync(path.join(os.tmpdir(), 'pj-signer-')), at = (...p) => path.join(T, ...p);
let failed = 0; const ok = (n, c, more = '') => { console.log(c ? 'ok  ' : 'FAIL', n, c ? '' : more); if (!c) failed++; };
const write = (f, s, mode) => { fs.mkdirSync(path.dirname(f), { recursive: true }); fs.writeFileSync(f, s, { mode }); };
const env = { ...process.env, HOME: at('home'), USERPROFILE: at('home'), GITHUB_REPOSITORY: '', PJ_SITE: '', ARDUINO_CLI: at('cli'), GH: at('gh'),
  GIT_AUTHOR_NAME: 'T', GIT_AUTHOR_EMAIL: 't@example.com', GIT_COMMITTER_NAME: 'T', GIT_COMMITTER_EMAIL: 't@example.com' }; delete env.GITHUB_REPOSITORY; delete env.PJ_SITE;
const git = (...a) => execFileSync('git', a, { cwd: at('clone'), env, stdio: ['ignore', 'pipe', 'ignore'] }).toString().trim();
const node = (f, ...a) => { const r = spawnSync(process.execPath, [f, ...a], { cwd: T, env, encoding: 'utf8' }); return { ok: r.status === 0, out: r.stdout + r.stderr }; };
const ino = (v) => write(at('clone/firmware/pocket_jumbotron/pocket_jumbotron.ino'), `static const char *FW_VERSION = "${v}";\n`);
const push = (m) => { git('add', '-A'); git('commit', '-qm', m); git('push', '-q', 'origin', 'HEAD:main'); return git('rev-parse', 'HEAD'); };
try {
  // the "compiler" puts version, keys and some filling into the file; build-web is a stand-in that writes the keys down
  const COMPILE = `import fs from 'node:fs';const v=/"(.*)"/.exec(fs.readFileSync('firmware/pocket_jumbotron/pocket_jumbotron.ino','utf8'))[1],k=JSON.parse(fs.readFileSync('release/keys.json')).keys;const b=Buffer.concat([Buffer.from([0xE9]),Buffer.alloc(3000,7),Buffer.from(v),...k.map(x=>Buffer.from(x,'hex'))]);`;
  write(at('cli'), `#!/bin/sh\nexec "${process.execPath}" tools/fake.mjs pocket_jumbotron\n`, 0o755);
  write(at('gh'), `#!/bin/sh\necho "$@" >> "${at('gh.log')}"\n[ "$2" = view ] && exit 1\nfor f in "$@"; do case "$f" in *signed.bin) cp "$f" "${T}/";; esac; done\nexit 0\n`, 0o755);
  execFileSync('git', ['init', '-q', '--bare', '-b', 'main', at('ann/cards.git')], { env }); fs.mkdirSync(at('clone')); git('init', '-q', '-b', 'main'); git('remote', 'add', 'origin', at('ann/cards.git'));
  for (const f of ['sign-update.mjs', 'release.mjs', 'site.mjs']) write(at('clone/tools', f), fs.readFileSync(path.join(here, f)));
  write(at('clone/tools/build-web.mjs'), ''); write(at('clone/tools/fake.mjs'), COMPILE + `const d='firmware/build/'+process.argv[2];fs.mkdirSync(d,{recursive:true});fs.writeFileSync(d+'/pocket_jumbotron.ino.bin',b);`);
  write(at('clone/tools/build-waveshare.sh'), `"${process.execPath}" tools/fake.mjs waveshare\n`); write(at('clone/.gitignore'), 'firmware/build/\n');
  write(at('clone/tools/package.json'), '{"name":"t","version":"1.0.0"}'); write(at('clone/tools/package-lock.json'), '{"name":"t","version":"1.0.0","lockfileVersion":3,"packages":{"":{"name":"t","version":"1.0.0"}}}');
  ino('1.0.0'); const c1 = push('first');
  const inRepo = at('clone/tools/sign-update.mjs'), S = at('home/.pocket-jumbotron/signer/tools/sign-update.mjs');
  let r = node(inRepo, 'new-keys'); ok('keys made', r.ok, r.out);
  r = node(inRepo, 'new-keys'); ok('never a second time', !r.ok);
  push('keys'); r = node(inRepo, 'setup'); ok('fixed copy', r.ok && fs.existsSync(S), r.out);
  r = node(inRepo, 'release', '--commit=' + c1); ok('the copy in the repository doesn\'t sign', !r.ok && r.out.includes('fixed copy'), r.out);
  r = node(S, 'review'); ok('first review asks where to start', !r.ok && r.out.includes('--since'), r.out);
  ino('1.0.1'); write(at('clone/tools/extra.mjs'), 'x'); const c2 = push('second');
  r = node(S, 'release', '--commit=' + c2); ok('not reviewed: not signed', !r.ok && r.out.includes('review'), r.out);
  r = node(S, 'review', '--since=' + c1); ok('review names commits and the files to look at', r.ok && r.out.includes('second') && /special care[^]*tools\/extra\.mjs/.test(r.out) && r.out.includes(c2), r.out);
  ino('6.6.6');                                   // not committed: must not get in
  r = node(S, 'release', '--commit=' + c2, '--hold');
  const keys = JSON.parse(fs.readFileSync(at('clone/release/keys.json'))).keys, order = (b) => JSON.parse(fs.readFileSync(at('clone/release', b + '.json')));
  ok('built from the commit, signed, put up', r.ok && ['wf2', 'waveshare'].every(b => checkSigned(fs.readFileSync(at(`${b}-1.0.1-signed.bin`)), b, '1.0.1', keys) && order(b).commit === c2 && order(b).everyone === 'hold'), r.out);
  ok('the release points at that commit', fs.readFileSync(at('gh.log'), 'utf8').includes('--target ' + c2)); ok('no working copy left behind', git('worktree', 'list').split('\n').length === 1);
  r = node(S, 'everyone', '--now'); ok('everyone now', r.ok && Date.parse(order('wf2').everyone) <= Date.now(), r.out);
  git('checkout', '-q', '--', 'firmware'); push('signed');
  write(at('clone/tools/release.mjs'), fs.readFileSync(at('clone/tools/release.mjs')) + '\n// changed'); write(at('clone/.gitattributes'), '*.ino -diff\n'); push('tools changed\x1b[2K\x1b[1A');
  r = node(S, 'review'); ok('next review starts at the signed one, whatever the repository says', r.ok && r.out.includes('tools changed') && !r.out.includes(': second'), r.out);
  ok('nothing can hide: no escape codes, .gitattributes is pointed out', !r.out.includes('\x1b') && /special care[^]*\.gitattributes/.test(r.out), r.out);
  r = node(inRepo, 'setup'); ok('changed tools don\'t replace the fixed ones by themselves', !r.ok && r.out.includes('--replace') && !fs.readFileSync(at('home/.pocket-jumbotron/signer/tools/release.mjs'), 'utf8').includes('// changed'), r.out);
  const kf = at('clone/release/keys.json'), good = fs.readFileSync(kf, 'utf8'); fs.writeFileSync(kf, good.replace(/3059(\w{178})"\n/, (x, y) => `3059${[...y].reverse().join('')}"\n`)); const c3 = push('other keys');
  node(S, 'review'); r = node(S, 'release', '--commit=' + c3); ok('a commit with other keys is refused, and tidied up', !r.ok && r.out.includes('other keys') && git('worktree', 'list').split('\n').length === 1, r.out);
  r = node(inRepo, 'setup', '--replace'); ok('and can\'t get into the fixed copy', !r.ok, r.out); fs.writeFileSync(kf, good); push('back');
  r = node(S, 'moves', 'usual=off'); ok('usual=off needs a backup', !r.ok); r = node(S, 'moves', 'backup=https://b.example/x/', 'usual=off'); ok('moves signed', r.ok && r.out.includes('no=1;'), r.out);
  fs.rmSync(at('clone/release/moves.json')); r = node(S, 'moves', 'backup=https://b.example/x/'); ok('its number goes up even if the repository lost it', r.out.includes('no=2;'), r.out);
  const mf = at('clone/release/moves.json'); fs.writeFileSync(mf, fs.readFileSync(mf, 'utf8').replace('no=2;', 'no=99999999999;')); r = node(S, 'moves', 'backup=https://b.example/x/'); ok('a number we didn\'t sign is ignored', r.ok && r.out.includes('no=3;'), r.out);
  git('checkout', '-q', '--orphan', 'new'); git('commit', '-qm', 'rewritten'); git('push', '-qf', 'origin', 'HEAD:main'); r = node(S, 'review'); ok('rewritten history is noticed', !r.ok && r.out.includes('rewrote'), r.out);
} finally { fs.rmSync(T, { recursive: true, force: true }); }
process.exit(failed ? 1 : 0);
