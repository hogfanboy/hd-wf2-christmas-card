// The home page's "Weather buddy" demo: records one walk through the 12 hours from the app's own preview
// (the same LEDs as the card) into docs/demo-buddy.png, all frames under each other, 128x64 each (docs/panel.js plays it).
// Usage: node tools/build-web.mjs && node tools/make-demo.mjs   (needs Chrome, or CHROME_PATH)
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { chromium } from 'playwright-core';
import sharp from 'sharp';

const root = path.join(path.dirname(fileURLToPath(import.meta.url)), '..'), out = path.join(root, 'docs/demo-buddy.png');
const STEP = 80;                                  // ms per frame (= BUDDY_MS in docs/panel.js)
const SKIP = 10;                                  // frames left out at the start: the buddy isn't in the picture yet
// Made-up day from 7 AM: snow, rain, fog, clouds, sun. [temperature, WMO code, chance, daylight]
const temp = [31, 32, 34, 37, 40, 43, 46, 50, 54, 57, 58, 56, 53], code = [75, 73, 73, 63, 63, 61, 3, 3, 2, 0, 0, 0, 0], pop = [85, 80, 70, 80, 75, 55, 20, 10, 5, 0, 0, 0, 0];
const w = { F: true, off: -21600, hr0: 7, hr: temp.map((t, i) => [t, code[i], pop[i], i < 12]) };

const b = await chromium.launch(process.env.CHROME_PATH ? { executablePath: process.env.CHROME_PATH } : { channel: 'chrome' }), p = await b.newPage();
await p.route('**/*', r => /^(file|data|blob):/.test(r.request().url()) ? r.continue() : r.abort());
await p.goto(pathToFileURL(path.join(root, 'docs/app/index.html')).href);
await p.waitForTimeout(800);
const url = await p.evaluate(({ w, STEP, SKIP }) => {
  wgHolidays = () => [-1, -1, -1, -1, -1]; wpTurn = 0;   // an ordinary day, always the same games
  const it = { secs: 1 }, n = Math.floor(wwMs(it, w) / STEP) - SKIP, c = document.createElement('canvas'), g = c.getContext('2d');
  c.width = 128; c.height = 64 * n;
  for (let k = 0; k < n; k++) {
    tctx.globalAlpha = 1; tctx.fillStyle = '#000'; tctx.fillRect(0, 0, 128, 64);
    drawHoursWalk(it, w, (k + SKIP) * STEP);
    g.putImageData(tctx.getImageData(0, 0, 128, 64), 0, k * 64);
  }
  return c.toDataURL('image/png');
}, { w, STEP, SKIP });
await b.close();
await sharp(Buffer.from(url.split(',')[1], 'base64')).removeAlpha().png({ palette: true, colours: 256, dither: 0, effort: 10 }).toFile(out);
console.log(`${(fs.statSync(out).size / 1024).toFixed(0)} KB  ${out}`);
