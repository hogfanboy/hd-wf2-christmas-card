// Writes web/pjh264dec.wasm from tinyh264's TinyH264.js (the wasm is a base64 data: URL inside it).
import fs from 'fs'; import path from 'path'; import url from 'url';
const t = fs.readFileSync(process.argv[2], 'utf8');
const m = t.match(/wasmBinaryFile = "data:application\/octet-stream;base64,([^"]+)"/);
const out = path.join(path.dirname(url.fileURLToPath(import.meta.url)), '../../web/pjh264dec.wasm');
fs.writeFileSync(out, Buffer.from(m[1], 'base64')); console.log('wrote', out);
