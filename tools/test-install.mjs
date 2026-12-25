// The installer (docs/install.html) in a real browser against a made-up card: the install itself is faked (no esptool), the
// WiFi step talks Improv to a pretend USB port. Also: phones and browsers without USB get the "use a computer" box.
// Needs Chrome (or CHROME_PATH). Usage: node tools/test-install.mjs [folder for screenshots]
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import { fileURLToPath } from 'node:url';
import { chromium } from 'playwright-core';

const docs = path.join(path.dirname(fileURLToPath(import.meta.url)), '../docs'), shots = process.argv[2];
const image = Buffer.alloc(200000, 7), SITE = 'https://pj.test/card/';
const info = { version: '9.9.9', install: { file: 'i.bin', size: image.length, sha256: crypto.createHash('sha256').update(image).digest('hex') } };
const ESPTOOL = `export class Transport { constructor(p) { this.p = p; } async setDTR() {} async setRTS() {} async disconnect() {} }
export class ESPLoader { async main() { if (window.fake.noChip) throw new Error('no chip'); return 'ESP32-S3'; }
  async writeFlash(o) { for (const k of [0, .5, 1]) o.reportProgress(0, k * 100, 100); } }`;
const TYPES = { '.html': 'text/html', '.js': 'text/javascript', '.svg': 'image/svg+xml' };

// Runs in the page before its own code: a card on USB that knows three networks; the right password is "right-password".
function fakeSerial() {
  const f = window.fake = { answers: true, joins: [], noChip: false, noPick: false };
  const packet = (type, d) => { const p = [73, 77, 80, 82, 79, 86, 1, type, d.length, ...d]; p.push(p.reduce((a, b) => a + b, 0) & 255); return p; };
  const strs = (cmd, list) => { const b = list.flatMap(s => [s.length, ...new TextEncoder().encode(s)]); return packet(4, [cmd, b.length, ...b]); };
  const port = {
    readable: null, writable: null, getInfo: () => ({ usbVendorId: 0x303a }),
    async open() {
      let out; port.readable = new ReadableStream({ start(c) { out = c; } });
      const say = (...packets) => packets.forEach(p => out.enqueue(new Uint8Array(p)));
      port.writable = new WritableStream({ write(p) {
        if (f.gone) throw new Error('gone');
        if (!f.answers) return;
        const cmd = p[9];
        if (cmd === 2) say(packet(1, [2]));
        if (cmd === 4) say(strs(4, ['Neighbor', '-40', 'YES']), strs(4, ['Home', '-50', 'YES']), strs(4, ['Cafe', '-70', 'NO']), strs(4, []));
        if (cmd === 1) {
          const n = p[11], ssid = new TextDecoder().decode(p.slice(12, 12 + n)), pass = new TextDecoder().decode(p.slice(13 + n, 13 + n + p[12 + n]));
          f.joins.push([ssid, pass]);
          if (pass === 'right-password' || ssid === 'Cafe') say(packet(1, [4]), strs(1, ['http://192.168.1.23'])); else say(packet(2, [3]), packet(1, [2]));
        }
      } });
    },
    async close() { port.readable = port.writable = null; },
  };
  const serial = new EventTarget();
  serial.requestPort = async () => { if (f.noPick) throw new Error('cancelled'); return port; };
  serial.getPorts = async () => f.unplugged ? [] : [port];
  Object.defineProperty(navigator, 'serial', { value: serial, configurable: true });
}

let failed = 0;
const ok = (name, c, x = '') => { if (!c) failed++; console.log(c ? 'ok  ' : 'FAIL', name, c ? '' : JSON.stringify(x)); };
const browser = await chromium.launch(process.env.CHROME_PATH ? { executablePath: process.env.CHROME_PATH } : { channel: 'chrome' });
async function open(page, { serial = true, friends = 'off', ...ctx } = {}) {
  const c = await browser.newContext({ viewport: { width: 1100, height: 800 }, reducedMotion: 'reduce', ...ctx }), p = await c.newPage();
  p.errors = []; p.on('pageerror', e => p.errors.push(e.message));
  await c.route('**/*', (r) => {
    const u = new URL(r.request().url()), f = u.pathname.replace('/card/', '');
    if (u.host !== 'pj.test') return r.abort();
    if (f === 'firmware/info.json') return r.fulfill({ json: info });
    if (f === 'firmware/i.bin') return r.fulfill({ body: image });
    if (f === 'friends.txt') return r.fulfill({ body: friends });
    if (/esptool/.test(f)) return r.fulfill({ contentType: 'text/javascript', body: ESPTOOL });
    const file = path.join(docs, f || 'index.html');
    return fs.existsSync(file) ? r.fulfill({ contentType: TYPES[path.extname(file)] || 'text/plain', body: fs.readFileSync(file) }) : r.fulfill({ status: 404, body: '' });
  });
  if (serial) await p.addInitScript(fakeSerial); else await p.addInitScript(() => { delete Navigator.prototype.serial; });
  await p.goto(SITE + page);
  return p;
}
const shot = async (p, name) => { if (shots) { fs.mkdirSync(shots, { recursive: true }); await p.waitForTimeout(700); await p.screenshot({ path: path.join(shots, name + '.png'), fullPage: true }); } };
const shown = (p, id) => p.locator('#' + id).isVisible();
const text = (p, id) => p.locator('#' + id).innerText();
const install = async (p) => { await p.waitForSelector('#go:enabled'); await p.click('#go'); };
const form = (p) => p.waitForFunction(() => document.querySelectorAll('#wssid option').length > 2 && !document.getElementById('wgo').disabled, null, { timeout: 15000 });

const T = {
  async 'install, wrong password, right password'() {
    const p = await open('install.html'); await install(p); await form(p); await shot(p, 'wifi');
    ok('no network is picked for you', await p.inputValue('#wssid') === '');
    await p.click('#wgo'); ok('asks for the network', /Pick your home WiFi/.test(await text(p, 'wstat')));
    await p.selectOption('#wssid', 'Home'); await p.fill('#wpass', 'short'); await p.press('#wpass', 'Enter');
    ok('too short: says so, nothing sent', /at least 8/.test(await text(p, 'wstat')) && !await p.evaluate(() => fake.joins.length));
    await p.fill('#wpass', 'wrong-password'); await p.press('#wpass', 'Enter');
    await p.waitForFunction(() => /mistyped/.test(document.getElementById('wstat').textContent));
    await p.fill('#wpass', 'right-password'); await p.press('#wpass', 'Enter');
    await p.waitForSelector('#wqr svg');
    ok('done: phone code and address', await shown(p, 'steps-wifi') && !await shown(p, 'steps-button') && await text(p, 'waddr') === 'http://192.168.1.23', await text(p, 'done'));
    ok('sent what was typed', JSON.stringify(await p.evaluate(() => fake.joins)) === '[["Home","wrong-password"],["Home","right-password"]]');
    await shot(p, 'done');
    await p.goto(SITE + 'go.html'); ok('"Open my screen" knows it', /192\.168\.1\.23/.test(await text(p, 'list')));
    ok('no page errors', !p.errors.length, p.errors);
  },
  async 'open network'() {
    const p = await open('install.html'); await install(p); await form(p); await p.selectOption('#wssid', 'Cafe');
    ok('no password asked', !await shown(p, 'wpass') && await shown(p, 'wopen'));
    await p.click('#wgo'); await p.waitForSelector('#wqr svg'); ok('open network joins', true);
  },
  async 'cable out during the WiFi step'() {
    const p = await open('install.html'); await install(p); await form(p); await p.evaluate(() => { fake.gone = true; });
    await p.selectOption('#wssid', 'Home'); await p.fill('#wpass', 'right-password'); await p.click('#wgo'); await p.waitForSelector('#wagain:visible');
    await p.evaluate(() => { fake.gone = false; }); await p.click('#wagain'); await form(p);
    await p.selectOption('#wssid', 'Home'); await p.click('#wgo'); await p.waitForSelector('#wqr svg'); ok('Try again goes on without a new install', true);
  },
  async 'window closed, then skip'() {
    const p = await open('install.html'); await p.waitForSelector('#go:enabled'); await p.evaluate(() => { fake.noPick = true; }); await p.click('#go');
    await p.waitForSelector('#trouble[open]'); ok('closed window: help opens', await shown(p, 'retry'));
    await p.evaluate(() => { fake.noPick = false; }); await install(p); await form(p); await p.click('#wskip');
    ok('skip: the button steps', await shown(p, 'steps-button') && !await shown(p, 'phone'));
  },
  async 'WiFi only'() {
    const p = await open('install.html'); await p.click('#wbtn'); await form(p); await p.selectOption('#wssid', 'Home'); await p.fill('#wpass', 'right-password'); await p.click('#wgo');
    await p.waitForSelector('#wqr svg'); ok('WiFi only: done', await shown(p, 'steps-only') && !await shown(p, 'steps-wifi') && !await shown(p, 'steps-button'));
  },
  async 'friends code'() {
    const friends = crypto.createHash('sha256').update('pj:SNOW4711').digest('hex') + '\n';
    let p = await open('install.html', { friends }); await p.waitForSelector('#gate:visible'); await shot(p, 'code');
    ok('no code: no installer, but the WiFi change stays', !await shown(p, 'installbox') && !await shown(p, 'needs') && await shown(p, 'wonly') && await p.isDisabled('#go'));
    await p.fill('#gcode', 'nope'); await p.press('#gcode', 'Enter'); await p.waitForSelector('#gbad:visible');
    ok('wrong code: still closed', !await shown(p, 'installbox'));
    await p.fill('#gcode', 'snow 4711'); await p.press('#gcode', 'Enter'); await p.waitForSelector('#go:enabled');
    ok('right code opens it', await shown(p, 'installbox') && !await shown(p, 'gate'));
    await p.goto(SITE + 'install.html'); await p.waitForSelector('#go:enabled'); ok('and is remembered', !await shown(p, 'gate') && !p.errors.length, p.errors);
    p = await open('?f=SNOW-4711', { friends }); await p.waitForTimeout(300); await p.click('.cta .btn'); await p.waitForSelector('#go:enabled');
    ok('the link on the home page: nothing to type', !await shown(p, 'gate') && !p.errors.length, p.errors);
    p = await open('install.html', { friends }); await p.waitForSelector('#gate:visible'); await p.click('#wbtn'); await form(p); await p.selectOption('#wssid', 'Cafe'); await p.click('#wgo');
    await p.waitForSelector('#wqr svg'); ok('WiFi change works without a code', !await shown(p, 'gate') && !await shown(p, 'installbox'));
    p = await open('install.html?f=snow-4711', { friends, viewport: { width: 412, height: 839 }, isMobile: true, hasTouch: true, userAgent: 'Mozilla/5.0 (Linux; Android 10; K) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/148.0.0.0 Mobile Safari/537.36' });
    await p.waitForSelector('#onphone:visible'); ok('phone: hands the code on to the computer', /SNOW-4711/.test(await text(p, 'herecode'))); await shot(p, 'phone-code');
    p = await open('install.html', { friends: '<html>404' }); await p.waitForSelector('#go:enabled'); ok('unreadable code file: open', !await shown(p, 'gate'));
  },
  async 'phones'() {
    const p = await open('install.html', { viewport: { width: 412, height: 839 }, isMobile: true, hasTouch: true, userAgent: 'Mozilla/5.0 (Linux; Android 10; K) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/148.0.0.0 Mobile Safari/537.36' });
    await p.waitForSelector('#onphone:visible');
    ok('Android Chrome (has navigator.serial): use a computer', await shown(p, 'onphone') && !await shown(p, 'installbox') && !await shown(p, 'wonly') && !p.errors.length, p.errors);
    await shot(p, 'phone');
  },
  async 'Safari/Firefox on a computer'() {
    const p = await open('install.html', { serial: false }); await p.waitForSelector('#onpc:visible');
    ok('other browser: open it in Chrome or Edge', await shown(p, 'onpc') && !await shown(p, 'onphone') && !await shown(p, 'installbox') && !p.errors.length, p.errors);
    await shot(p, 'other-browser');
  },
};
await Promise.all(Object.entries(T).map(([n, f]) => f().catch(e => { failed++; console.log('FAIL', n, e.message.split('\n')[0]); })));
await browser.close();
console.log(failed ? `\n${failed} installer test(s) failed` : '\nAll installer tests passed');
process.exit(failed ? 1 : 0);
