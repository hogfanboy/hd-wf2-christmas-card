// Sets the friends' code of the installer (docs/friends.txt, live after the next push to main).
//   node tools/friend-code.mjs SOME-CODE    only people with the link or the code see the installer
//   node tools/friend-code.mjs off          open to everyone again
// Only a fingerprint (SHA-256) of the code is stored, as this repository is public. It is a "friends only" sign, not a lock:
// the software itself has to stay public, because the cards fetch their updates without a password.
// Same rule as docs/friend.js: capitals and dashes don't matter.
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import { fileURLToPath } from 'node:url';
import { SITE } from './site.mjs';

const arg = process.argv[2] || '', code = arg.toUpperCase().replace(/[^A-Z0-9]/g, '');
if (!arg || (arg !== 'off' && code.length < 6)) { console.error('usage: node tools/friend-code.mjs <code of 6 or more letters and digits> | off'); process.exit(1); }
const file = path.join(path.dirname(fileURLToPath(import.meta.url)), '../docs/friends.txt');
fs.writeFileSync(file, (arg === 'off' ? 'off' : crypto.createHash('sha256').update('pj:' + code).digest('hex')) + '\n');
console.log(arg === 'off' ? 'The installer is open to everyone.' : `Link for friends: ${SITE}?f=${arg}\nPublish docs/friends.txt (push to main) to switch it on.`);
