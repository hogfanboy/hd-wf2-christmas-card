#!/bin/sh
# Rebuilds web/pjh264.wasm (the app's H.264 encoder, "Smaller video") from minih264 (lieff/minih264, CC0 public domain).
# Needs clang + wasm-ld with the wasm32 target (no Emscripten, no libc). Then: node tools/build-web.mjs.
cd "$(dirname "$0")"
clang --target=wasm32 -O2 -nostdlib -ffreestanding -Iinc -fno-builtin -Wl,--no-entry \
  -Wl,--export=pj_init -Wl,--export=pj_encode -Wl,--export=pj_out \
  -o ../../web/pjh264.wasm pjh264.c && ls -l ../../web/pjh264.wasm
