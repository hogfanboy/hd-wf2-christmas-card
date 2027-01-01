// Quick checks that run in CI before anything is published (and locally: node tools/test.mjs after build-web.mjs).
// They catch the mistakes that would otherwise reach every card at 3 am: a page that doesn't parse, the page and
// the firmware disagreeing on effect names or version order, a malformed version string.
import fs from 'node:fs';
import path from 'node:path';
import vm from 'node:vm';
import zlib from 'node:zlib';
import os from 'node:os';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

import { ORIGINAL, SITE, IS_ORIGINAL, siteFor } from './site.mjs';

const root = path.join(path.dirname(fileURLToPath(import.meta.url)), '..');
const read = (p) => fs.readFileSync(path.join(root, p), 'utf8');
let failed = 0;
const check = (name, ok, detail = '') => { console.log(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok || !detail ? '' : ': ' + detail}`); if (!ok) failed++; };

// 1. Every inline script in the pages people open parses (a syntax error = a blank page on every phone).
const pages = ['docs/app/index.html', 'docs/builder/index.html', 'docs/install.html', 'docs/index.html', 'docs/go.html', 'docs/make-your-own.html', 'web/wifi.html'];
for (const p of pages) {
  if (!fs.existsSync(path.join(root, p))) { check(p, false, 'missing (run node tools/build-web.mjs first)'); continue; }
  const html = read(p);
  const scripts = [...html.matchAll(/<script(?![^>]*\bsrc=)([^>]*)>([\s\S]*?)<\/script>/g)];
  let err = '';
  for (const [, attrs, code] of scripts) {
    if (!/type=["']?module/.test(attrs)) { try { new vm.Script(code); } catch (e) { err = e.message; break; } continue; }
    const tmp = path.join(os.tmpdir(), `pj-check-${process.pid}.mjs`);   // modules: let node parse it as one
    fs.writeFileSync(tmp, code);
    try { execFileSync(process.execPath, ['--check', tmp], { stdio: 'pipe' }); }
    catch (e) { err = String(e.stderr).split('\n').find(l => /Error/.test(l)) || 'module does not parse'; }
    finally { fs.rmSync(tmp, { force: true }); }
    if (err) break;
  }
  check(`${p} scripts parse (${scripts.length})`, !err, err);
}

// The website address is filled in from where the code lives (tools/site.mjs). The original's must never change (cards out
// there only know that one), and nobody else's copy may carry it.
{
  const own = 'https://hogfanboy.github.io/hd-wf2-christmas-card/';
  check('the original keeps its address', siteFor(ORIGINAL) === own, siteFor(ORIGINAL));
  check('a copy gets its own', siteFor('Some-One/my-sign') === 'https://some-one.github.io/my-sign/' && siteFor('Ann/ann.github.io') === 'https://ann.github.io/'
    && siteFor('a/b', 'https://sign.example.com') === 'https://sign.example.com/');
  const dir = 'firmware/pocket_jumbotron/', src = [...fs.readdirSync(path.join(root, dir)).filter(f => /\.(ino|cpp|h)$/.test(f) && f !== 'site_url.h').map(f => dir + f),
    ...fs.readdirSync(path.join(root, 'web/app')).map(f => 'web/app/' + f), 'docs/install.html', 'docs/go.html', 'docs/friend.js'];
  const bad = src.filter(f => /hogfanboy/i.test(read(f)));
  check('no address written into the code', !bad.length, bad.join(', '));
  check(`this build uses ${SITE}`, read(dir + 'site_url.h').includes(`"${SITE}"`) && read('docs/app/index.html').includes(SITE) && !/\/\*(PJ_SITE|PJ_REPO|CONTENT_REPO)\*\//.test(read('docs/app/index.html') + read('docs/builder/index.html'))
    && (IS_ORIGINAL || !read('docs/app/index.html').includes(own)));
}

// Every request the firmware makes goes through the gate (gate.ino): allowed addresses, so many an hour.
{
  const bad = [];
  for (const f of fs.readdirSync(path.join(root, 'firmware/pocket_jumbotron')).filter(f => /\.(ino|cpp)$/.test(f))) {
    const l = read('firmware/pocket_jumbotron/' + f).split('\n');
    l.forEach((t, i) => { if (/http\.begin\(/.test(t) && !/^\s*\/\//.test(t) && !l.slice(Math.max(0, i - 2), i + 1).some(x => /gateOpen\(/.test(x))) bad.push(`${f}:${i + 1}`); });
  }
  check('every request goes through the gate', !bad.length, bad.join(', '));
  // ... and the card's page rules (web.ino sendAppRules) let the app reach every service it asks itself.
  const rules = /connect-src ([^;"]*)/.exec(read('firmware/pocket_jumbotron/web.ino'))[1].split(' ');
  const asked = new Set(fs.readdirSync(path.join(root, 'web/app')).flatMap(f => [...read('web/app/' + f).matchAll(/fetch\(\s*[`'"](https:\/\/[^/`'"$]+)/g)].map(m => m[1])));
  const shut = [...asked].filter(a => !rules.some(r => r === a || (r.includes('*.') && a.endsWith(r.slice(r.indexOf('*') + 1)))));
  check(`the page rules allow the app's services (${asked.size})`, asked.size > 3 && !shut.length, shut.join(', '));
}

// 2. Effect names: the page offers exactly the effects the firmware knows (an unknown name plays as none).
const ino = fs.readdirSync(path.join(root, 'firmware/pocket_jumbotron')).filter(f => f.endsWith('.ino'))
  .map(f => read('firmware/pocket_jumbotron/' + f)).join('\n');
const fw = [...(/FX_NAMES\[\]\s*=\s*\{([^}]*)\}/.exec(ino)?.[1] ?? '').matchAll(/"(\w+)"/g)].map(m => m[1]);
const appJs = fs.readdirSync(path.join(root, 'web/app')).sort().map(f => read('web/app/' + f)).join('\n');
const pageFx = [...(/const FX = \{([\s\S]*?)\};/.exec(appJs)?.[1] ?? '').matchAll(/(\w+):\s*['"]/g)].map(m => m[1]);
const missing = pageFx.filter(n => !fw.includes(n)), unused = fw.filter(n => !pageFx.includes(n));
check('effect names match (firmware FX_NAMES vs page FX)', fw.length > 0 && !missing.length && !unused.length,
  `page only: ${missing.join(',') || '-'}; firmware only: ${unused.join(',') || '-'}`);

// 3. Version: well formed, and the page's version order agrees with the card's (online.ino verNum).
const version = /FW_VERSION = "([^"]+)"/.exec(ino)?.[1] ?? '';
check(`firmware version "${version}" is x.y.z or x.y.z-betaN`, /^\d+\.\d+\.\d+(-beta\d+)?$/.test(version));
const verKeySrc = /const verKey = [\s\S]*?\};/.exec(appJs)?.[0], newerSrc = /const newer = [^\n]*/.exec(appJs)?.[0];
const verNum = (v) => {                                   // JS copy of the firmware's verNum
  const [a = 0, b = 0, c = 0] = v.split('-')[0].split('.').map(n => parseInt(n) || 0);
  const dash = v.indexOf('-'); let pre = 99;
  if (dash >= 0) { const m = /\d+/.exec(v.slice(dash)); pre = m ? +m[0] : 0; }
  return ((a * 10000 + b * 100 + c) * 100) + pre;
};
let orderErr = '';
try {
  const newer = new Function(`${verKeySrc}\n${newerSrc}\nreturn newer;`)();
  const cases = [['1.0.0', '1.0.0-beta6'], ['1.0.0-beta6', '1.0.0-beta5'], ['1.0.0-beta10', '1.0.0-beta9'], ['1.0.1', '1.0.0'], ['1.1.0', '1.0.9'], ['2.0.0', '1.9.9']];
  for (const [hi, lo] of cases) {
    if (!newer(hi, lo) || newer(lo, hi)) orderErr += ` page: ${hi} vs ${lo};`;
    if (!(verNum(hi) > verNum(lo))) orderErr += ` card: ${hi} vs ${lo};`;
  }
  if (newer(version, version)) orderErr += ' a version is newer than itself;';
} catch (e) { orderErr = e.message; }
check('version order (release > its betas, beta10 > beta9)', !orderErr, orderErr);

// Weather buddies: every one the app offers has a whole file on the website (make-buddy.py; the card checks the same: bud_pack.h).
const buds = [...(/const BUDDIES = \[(.*)\];/.exec(appJs)?.[1] ?? '').matchAll(/\['(\w+)'/g)].map(m => m[1]);
const budBad = buds.filter(id => {
  const f = path.join(root, 'docs/buddies', id + '.bud'); if (!fs.existsSync(f)) return true;
  const b = fs.readFileSync(f);
  return b.toString('latin1', 0, 4) !== 'PJBD' || b.readUInt32LE(12) !== b.length || b.readUInt32LE(20) !== zlib.crc32(b.subarray(24)) || b.toString('latin1', 24, 24 + id.length + 1) !== id + '\0';
});
check(`buddy files (${buds.join(', ')})`, buds.length > 0 && !budBad.length, budBad.join(', '));
// The color themes are one table kept in two places (a card saves the row number).
{
  const rows = (file, re) => [...(new RegExp('THEMES(?:\\[\\])? = [\\[{]\\n([\\s\\S]*?)\\n[\\]}];').exec(fs.readFileSync(path.join(root, file), 'utf8').replace(/\r/g, ''))?.[1] ?? '').matchAll(re)]
    .map(m => m.slice(1).join(' ').toLowerCase()).join('\n');
  const c = rows('firmware/pocket_jumbotron/canvas.ino', /\{0x(\w{6}), 0x(\w{6}), 0x(\w{6}), 0x(\w{6}), 0x(\w{6})\}/g);
  const p = rows('web/app/1-preview.js', /main: '#(\w{6})', acc: '#(\w{6})', dim: '#(\w{6})', low: '#(\w{6})', side: '#(\w{6})'/g);
  check('color themes match (firmware THEMES vs page THEMES)', c.length > 0 && c === p);
}

// Each board's update file: the card, the page and the publisher use the same name, and the file carries the board's name
// (a Waveshare refuses any other, a WF2 has no room for it).
{
  const bh = read('firmware/pocket_jumbotron/board.h'), pub = read('tools/publish-waveshare.mjs') + read('tools/release.mjs');
  check('update files per board', bh.includes('UPDATE_INFO "firmware/info.json"') && bh.includes('UPDATE_INFO "firmware/info-waveshare.json"')
    && pub.includes("'info-waveshare'") && pub.includes("'pocket-jumbotron-waveshare'") && appJs.includes("'firmware/info-' + card.board + '.json'") && read('firmware/pocket_jumbotron/online.ino').includes('"-early.json"') && appJs.includes("'-early.json'"));
  check('no checksum = no update by itself', read('firmware/pocket_jumbotron/online.ino').includes('sha.length() != 64 || size <= 100000) continue;') && /SELF_UPDATE = (true|false);/.test(pub));
}

// The daily source check knows every service the firmware talks to (it takes the addresses out of the firmware's code).
{
  let why = '';
  try { (await import('./source-check/check.mjs')).sources(); } catch (e) { why = e.message; }
  check('daily source check covers every source', !why, why);
}

// 4. The firmware build will pick up the app: web_index.h exists and isn't empty.
const h = path.join(root, 'firmware/pocket_jumbotron/web_index.h');
// web/app/*.js become one script: a second top-level "function x" silently replaces the first (beta20: the
// sleigh's reins called the weather code's line() and froze the page).
{
  const seen = {}, dup = [];
  for (const f of fs.readdirSync(path.join(root, 'web/app')).filter((f) => f.endsWith('.js')).sort())
    for (const m of fs.readFileSync(path.join(root, 'web/app', f), 'utf8').matchAll(/^(?:async )?function\s+([A-Za-z_$][\w$]*)/gm))
      if (seen[m[1]]) dup.push(`${m[1]} (${seen[m[1]]}, ${f})`); else seen[m[1]] = f;
  check('app functions have unique names (web/app/*.js)', !dup.length, dup.join(', '));
}
check('web_index.h present', fs.existsSync(h) && fs.statSync(h).size > 10000);

console.log(failed ? `\n${failed} check(s) failed` : '\nAll checks passed');
process.exit(failed ? 1 : 0);
