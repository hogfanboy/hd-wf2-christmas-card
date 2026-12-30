// The card's own front page and /repair (firmware pages.h) in Chrome against a made-up card and websites: usual address gone,
// backup, a stranger's page at the old address, the phone's and the card's copy. Usage: node tools/test-pages.mjs
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { chromium } from 'playwright-core';
import { SITE } from './site.mjs';

const root = path.join(path.dirname(fileURLToPath(import.meta.url)), '..');
const src = fs.readFileSync(path.join(root, 'firmware/pocket_jumbotron/pages.h'), 'utf8');
const page = (name) => { const a = src.indexOf(name + '[] PROGMEM = R"HTML('), t = src.slice(a + name.length + 21, src.indexOf(')HTML";', a)); return t.replaceAll(')HTML" PJ_SITE R"HTML(', SITE); };
const SHELL = page('SHELL_HTML'), REPAIR = page('REPAIR_PAGE'), BACKUP = 'https://backup.example/', app = (n) => `<!doctype html><p id=a>${n}</p><script>/* '/api/show' */document.title=(window.PJ_SITE||'none')</script>`;
let failed = 0; const ok = (n, c, x = '') => { console.log(c ? 'ok  ' : 'FAIL', n, c ? '' : JSON.stringify(x)); if (!c) failed++; };
const b = await chromium.launch(process.env.CHROME_PATH ? { executablePath: process.env.CHROME_PATH } : { channel: 'chrome' });
async function open({ usual, backup, copy = false, old, api = true, sites = [SITE, BACKUP] }) {
  const p = await (await b.newContext()).newPage(), posts = [];
  await p.route('**/*', async r => {
    const u = r.request().url(), k = new URL(u).pathname, m = r.request().method(), cors = { 'Access-Control-Allow-Origin': '*' };
    if (u.startsWith('http://card.test/')) {
      if (k === '/') return r.fulfill({ contentType: 'text/html', body: SHELL });
      if (k === '/local') return r.fulfill({ contentType: 'text/html', body: app('card copy') });
      if (k === '/repair') return r.fulfill({ contentType: 'text/html', body: REPAIR });
      if (k === '/seed') return r.fulfill({ contentType: 'text/html', body: `<script>localStorage.setItem('pjApp',${JSON.stringify(old || '').replaceAll('</', '<\\/')})</script>` });
      if (k === '/api/site' && m === 'POST') { posts.push(decodeURIComponent(u.split('own=')[1])); return r.fulfill({ json: { ok: true } }); }
      if (k === '/api/site') return api ? r.fulfill({ json: { sites, own: '', usual: SITE, copy } }) : r.fulfill({ status: 404, body: 'x' });
      if (k === '/api/update') { posts.push('file'); return r.fulfill({ status: 500, body: "this file isn't signed for this screen" }); }
      return r.fulfill({ status: 404, body: '' });
    }
    const a = u.startsWith(SITE) ? usual : backup;
    return a ? r.fulfill({ status: 200, contentType: 'text/html', headers: cors, body: a }) : a === null ? r.abort() : r.fulfill({ status: 404, headers: cors, body: 'gone' });
  });
  if (old) await p.goto('http://card.test/seed');
  await p.goto('http://card.test/');
  await p.waitForFunction(() => document.querySelector('#a,h2'), null, { timeout: 15000 });
  return [p, () => p.evaluate(() => [document.querySelector('#a,h2').textContent, document.title, (localStorage.getItem('pjApp') || '').includes('id=a')].join('|')), posts];
}
const see = async (o) => (await open(o))[1]();
let r;
ok('usual website', (r = await see({ usual: app('usual'), backup: app('backup') })) === `usual|${SITE}|true`, r);
ok('usual gone (404): backup, and the app knows it', (r = await see({ backup: app('backup') })) === `backup|${BACKUP}|true`, r);
ok('usual unreachable: backup', (r = await see({ usual: null, backup: app('backup') })) === `backup|${BACKUP}|true`, r);
ok("a stranger's page is not taken and the phone's copy stays", (r = await see({ usual: '<h1>Buy this domain</h1>', old: app('phone copy') })) === 'phone copy|none|true', r);
ok("no website, new phone: the card's copy", (r = await see({ copy: true })) === 'card copy|none|false', r);
r = await open({}); ok('nothing at all: says so, with the way to /repair', (await r[1]()).startsWith('No internet') && await r[0].locator('a[href="/repair"]').count() === 1);
ok('no answer about addresses: the usual one', (r = await see({ usual: app('usual'), api: false })) === `usual|${SITE}|true`, r);
const [p, , posts] = await open({ usual: app('usual') });
await p.goto('http://card.test/repair'); await p.waitForFunction(() => document.getElementById('d').textContent);
await p.fill('#u', 'my.example/sign'); await p.click('#b'); await p.waitForFunction(() => /Saved/.test(document.getElementById('s').textContent));
await p.fill('#u', ''); await p.click('#b'); await p.waitForTimeout(200);
ok('repair: address tidied, empty = usual', posts[0] === 'https://my.example/sign/' && posts[1] === '', posts);
await p.setInputFiles('#f', { name: 'x.bin', mimeType: 'application/octet-stream', buffer: Buffer.from('x') });
await p.waitForFunction(() => /Not installed/.test(document.getElementById('s').textContent)); ok('repair: says why a file is refused', /signed/.test(await p.textContent('#s')));
await b.close(); process.exit(failed ? 1 : 0);
