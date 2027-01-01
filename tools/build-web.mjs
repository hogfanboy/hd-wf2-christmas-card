// Builds the phone setup page that the card serves:
//  web/index.html + vendored libs (omggif, gifenc: MIT; jpeg-js encoder: BSD) -> one self-contained page,
//  gzipped into firmware/pocket_jumbotron/web_index.h (built-in copy at /local) and copied to docs/app/ (the
//  website copy that the card's front page loads). Also writes firmware/build/web/index.html for testing.
import fs from 'node:fs';
import path from 'node:path';
import zlib from 'node:zlib';
import { fileURLToPath } from 'node:url';
import { SITE, REPO, CONTENT_REPO, siteHeader } from './site.mjs';
import crypto from 'node:crypto';
import { keysFor } from './release.mjs';

const here = path.dirname(fileURLToPath(import.meta.url));
const root = path.join(here, '..');
const nm = path.join(here, 'node_modules');

const omggif = fs.readFileSync(path.join(nm, 'omggif/omggif.js'), 'utf8');
let gifenc = fs.readFileSync(path.join(nm, 'gifenc/dist/gifenc.esm.js'), 'utf8').replace(/\/\/# sourceMappingURL.*$/m, '');
gifenc = gifenc.replace(/export\{([^}]*)\};?/, (_, list) => {
  const pairs = list.split(',').map(s => s.trim().split(/\s+as\s+/)).map(([local, name]) => `${name || local}:${local}`);
  return `window.gifenc={${pairs.join(',')}};`;
});
// jpeg-js encoder: 4:4:4 JPEGs (full color resolution; the browser's own JPEGs halve it and smear reds/greens).
const jpegjs = fs.readFileSync(path.join(nm, 'jpeg-js/lib/encoder.js'), 'utf8');
const convert = fs.readFileSync(path.join(root, 'web/convert.js'), 'utf8');   // decoding/encoding pictures
const pjfont = fs.readFileSync(path.join(root, 'web/pjfont.js'), 'utf8');   // our font: same pixels as the card
const wxicons = fs.readFileSync(path.join(root, 'web/wxicons.js'), 'utf8');   // weather icon sprites (tools/make-wxicons.mjs)
const fxsprites = fs.readFileSync(path.join(root, 'web/fxsprites.js'), 'utf8');   // effect sprites (tools/make-fxsprites.mjs)
// The website copy goes out without comments and spare spaces (about a quarter less to download). Names stay as they are:
// the scripts share one scope. The libraries keep their license notes. The PJV4 markers in
// convert.js stay too: the page cuts its worker's code out between them (pjv4Source).
let esbuild = null; try { esbuild = await import('esbuild'); } catch { console.warn('esbuild is missing (run npm ci in tools/): the website copy keeps its comments'); }
const squeeze = (js) => esbuild ? esbuild.transformSync(js, { minifyWhitespace: true, charset: 'utf8', target: 'esnext' }).code : js;
const squeezeLib = (js) => (js.match(/\/\*[\s\S]*?\*\/|(?:^[ \t]*\/\/[^\n]*\n)+/gm) || []).filter(c => /copyright|\(c\)|permission|license/i.test(c)).join('\n') + '\n' + squeeze(js);
const squeezeConvert = (js) => {
  const [, a, begin, mid, end, z] = /^([\s\S]*?)(\/\/ ==== PJV4 begin[^\n]*\n)([\s\S]*?)(\/\/ ==== PJV4 end[^\n]*\n)([\s\S]*)$/.exec(js);
  return squeeze(a) + '\n' + begin + squeeze(mid) + '\n' + end + squeeze(z);
};
// The H.264 encoder ("Smaller video", tools/pjh264/build.sh) travels inside the page, zipped, as text (loadH264 in convert.js), so a
// phone's saved copy of the app makes videos without internet and the card needs no room for it.
const wasm = fs.readFileSync(path.join(root, 'web/pjh264.wasm'));
const h264Text = `const PJH264_GZ='${zlib.gzipSync(wasm, { level: 9 }).toString('base64')}';`;
const vendor = (small) => `<script>/* omggif (MIT) */${small ? squeezeLib(omggif) : omggif}</script>\n<script>/* gifenc (MIT, Matt DesLauriers) */(function(){${gifenc}})();</script>\n<script>/* jpeg-js encoder (BSD, Adobe / Andreas Ritter) */(function(){var module;${small ? squeezeLib(jpegjs) : jpegjs}})();</script>
<script>${h264Text}</script>
<script>${small ? squeezeConvert(convert) : convert}</script>
<script>${small ? squeeze(pjfont) : pjfont}</script>\n<script>${wxicons}</script>\n<script>${fxsprites}</script>`;

// Build stamp shown on the page ("app 2026-11-20 abc1234"); the website copy is what cards normally run.
let rev = ''; try { rev = (await import('node:child_process')).execSync('git rev-parse --short HEAD', { cwd: root }).toString().trim(); } catch (e) {}
let revDay = ''; try { revDay = (await import('node:child_process')).execSync('git show -s --format=%cs HEAD', { cwd: root }).toString().trim(); } catch (e) {}
const stamp = (revDay || new Date().toISOString().slice(0, 10)) + (rev ? ' ' + rev : '');
// The app's own code: web/app/*.js joined in name order into one script (one shared scope, as if one file).
const appDir = path.join(root, 'web/app');
// The walking buddy's preview (8-walk.js, 9-*.js, budwalk.js) is only in the website copy: the card's built-in copy shows the gliding
// sky and the plain rain bars instead, which saves flash on the HD-WF2.
const WEBSITE_ONLY = ['8-walk.js', '9-air.js', '9-buddy.js', '9-clock.js', '9-now.js', '9-play.js', '9-playmore.js', '9-rain.js', '9-scenes.js', '9-stockart.js', '9-stocks.js', '9-sun.js', '9-wind.js', '9-window.js'];
const appCode = (all) => fs.readdirSync(appDir).filter(f => f.endsWith('.js') && (all || !WEBSITE_ONLY.includes(f))).sort().map(f => fs.readFileSync(path.join(appDir, f), 'utf8')).join('\n');
const budwalk = fs.readFileSync(path.join(root, 'web/budwalk.js'), 'utf8');   // its sprites (tools/make-buddy.py)
const livefont = fs.readFileSync(path.join(root, 'web/livefont.js'), 'utf8');   // the big clocks' digits (tools/make-livefont.mjs)
const page = (all) => fs.readFileSync(path.join(root, 'web/index.html'), 'utf8').replace('<!--VENDOR-->', () => vendor(all) + (all ? `\n<script>${budwalk}</script>\n<script>${livefont}</script>` : ''))
  .replace('<!--APP-->', () => `<script>\n${all ? squeeze(appCode(all)) : appCode(all)}</script>`).replace('/*APP_BUILD*/', stamp).replaceAll('/*PJ_SITE*/', SITE);
const html = page(true);
// The website this copy's cards use (tools/site.mjs).
fs.writeFileSync(path.join(root, 'firmware/pocket_jumbotron/site_url.h'), siteHeader(SITE, REPO, keysFor()));
console.log(`website for this build: ${SITE}`);
const outDir = path.join(root, 'firmware/build/web');
fs.mkdirSync(outDir, { recursive: true });
fs.writeFileSync(path.join(outDir, 'index.html'), html);
// The website copy the card's starter page loads (published by CI from docs/app/, not committed).
fs.mkdirSync(path.join(root, 'docs/app'), { recursive: true });
fs.writeFileSync(path.join(root, 'docs/app/index.html'), html);
// Packed for the card's own copy (firmware sites.ino). key.txt: the app without its build stamp, so a day without changes is no new copy.
fs.writeFileSync(path.join(root, 'docs/app/index.html.gz'), zlib.gzipSync(html, { level: 9 }));
fs.writeFileSync(path.join(root, 'docs/app/key.txt'), crypto.createHash('sha256').update(html.replaceAll(stamp, '')).digest('hex').slice(0, 16) + '\n');
// The pack builder's hosted copy (docs/builder/): the same page tools/pack-builder.mjs serves on this PC, with the
// picture libraries inlined; on the website it edits the private content repo through the GitHub API.
const builderVendor = `<script>${omggif}</script>
<script>(function(){${gifenc}})();</script>
<script>(function(){var module;${jpegjs}})();</script>
<script>${convert}</script>`;
fs.mkdirSync(path.join(root, 'docs/builder'), { recursive: true });
fs.writeFileSync(path.join(root, 'docs/builder/index.html'), fs.readFileSync(path.join(here, 'pack-builder.html'), 'utf8').replace('/*CONTENT_REPO*/', CONTENT_REPO).replace('/*PJ_REPO*/', REPO).replace('<!--VENDOR-->', () => builderVendor));

const toC = (name, text) => {
  const gz = zlib.gzipSync(text, { level: 9 });
  let hex = '';
  for (let i = 0; i < gz.length; i++) hex += (i % 20 === 0 ? '\n  ' : '') + '0x' + gz[i].toString(16).padStart(2, '0') + ',';
  console.log(`${name}: ${(text.length / 1024).toFixed(1)} KB -> gzip ${(gz.length / 1024).toFixed(1)} KB`);
  return `static const uint8_t ${name}[] = {${hex}
};
static const size_t ${name}_LEN = sizeof(${name});
`;
};
const wifi = fs.readFileSync(path.join(root, 'web/wifi.html'), 'utf8');
fs.writeFileSync(path.join(outDir, 'wifi.html'), wifi);
const header = `// Generated by tools/build-web.mjs from web/*.html - do not edit.
#pragma once
#include <stdint.h>
#include <stddef.h>
${toC('WEB_INDEX_GZ', page(false))}${toC('WEB_WIFI_GZ', wifi)}`;
fs.writeFileSync(path.join(root, 'firmware/pocket_jumbotron/web_index.h'), header);
// The H.264 encoder as a file on the website: for apps saved on a phone before it moved into the page, old browsers and the pack builder.
fs.writeFileSync(path.join(root, 'docs/app/pjh264.wasm'), wasm);
// H.264 decoder for previews of a "Smaller video" read back from the card (tools/pjh264dec/): website only, not in the firmware.
fs.copyFileSync(path.join(root, 'web/pjh264dec.wasm'), path.join(root, 'docs/app/pjh264dec.wasm'));
