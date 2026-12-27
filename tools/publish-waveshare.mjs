// Puts the Waveshare build (tools/build-waveshare.sh, run first) where the app and the board look for updates:
//   docs/firmware/pocket-jumbotron-waveshare.bin   the app only (the board refuses a file without its name)
//   docs/firmware/info-waveshare.json              version, size, sha256 (the WF2's own list is info.json: build-install.mjs)
// Usage: node tools/publish-waveshare.mjs
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import { fileURLToPath } from 'node:url';

const root = path.join(path.dirname(fileURLToPath(import.meta.url)), '..'), out = path.join(root, 'docs/firmware');
const bin = fs.readFileSync(path.join(root, 'firmware/build/waveshare/pocket_jumbotron.ino.bin'));
const version = /FW_VERSION = "([^"]+)"/.exec(fs.readFileSync(path.join(root, 'firmware/pocket_jumbotron/pocket_jumbotron.ino'), 'utf8'))[1];
if (bin[0] !== 0xE9 || !bin.includes(version)) throw new Error('the Waveshare build is missing or of another version');
if (bin.length > 0x600000) throw new Error('the Waveshare build is too big for its 6 MB slot');
const file = 'pocket-jumbotron-waveshare.bin';
fs.mkdirSync(out, { recursive: true });
fs.writeFileSync(path.join(out, file), bin);
fs.writeFileSync(path.join(out, 'info-waveshare.json'), JSON.stringify({ version, built: new Date().toISOString(),
  app: { file, size: bin.length, sha256: crypto.createHash('sha256').update(bin).digest('hex') } }, null, 2));
console.log(`Waveshare update v${version}: ${(bin.length / 1048576).toFixed(2)} MB -> docs/firmware/`);
