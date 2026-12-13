# pjh264dec.wasm (H.264 decoder for "Smaller video" previews)

`web/pjh264dec.wasm` is the WebAssembly decoder from the npm package `tinyh264` 0.0.7 (Apache-2.0, see
LICENSE-tinyh264), a fork of h264bsd (BSD). The app uses it to show a preview of a PJV3 video read back from the
card, because the card's page is plain http and browsers hide their own VideoDecoder there (https only).

Re-extract it with `node tools/pjh264dec/extract.mjs <tinyh264>/es/TinyH264.js` (the wasm is base64 inside that file).
Imports: a.a = emscripten_resize_heap, a.b = emscripten_memcpy_big. Exports: c memory, d ctors, e h264bsdInit,
f malloc, g free, h h264bsdDecode, i h264bsdShutdown, j h264bsdAlloc, k h264bsdFree.
It's only on the website (docs/app/), not built into the firmware (no flash cost); offline the preview stays blank.
