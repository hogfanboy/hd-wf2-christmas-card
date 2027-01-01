// Puts the Waveshare build (tools/build-waveshare.sh, run first) where the app and the board look for updates:
//   docs/firmware/pocket-jumbotron-waveshare.bin   the app only (the board refuses a file without its name)
//   docs/firmware/info-waveshare.json              version, size, sha256 (the WF2's own list is info.json: build-install.mjs)
// Which version goes to whom, and signing: release.mjs.
// SELF_UPDATE false = the file goes out without its sha256: a board never installs that by itself (updateCheck, online.ino,
// wants all 64 characters), the app's Update button still offers it. Off for 1.6.2 and 1.6.3, on since 1.6.4.
// Usage: node tools/publish-waveshare.mjs
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { offer } from './release.mjs';

const SELF_UPDATE = true;
const root = path.join(path.dirname(fileURLToPath(import.meta.url)), '..');
const { version, bin } = await offer('waveshare', fs.readFileSync(path.join(root, 'firmware/build/waveshare/pocket_jumbotron.ino.bin')), SELF_UPDATE);
console.log(`Waveshare update v${version}: ${(bin.length / 1048576).toFixed(2)} MB -> docs/firmware/${SELF_UPDATE ? '' : ' (only by the app\'s button)'}`);
