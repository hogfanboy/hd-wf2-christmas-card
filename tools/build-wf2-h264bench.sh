#!/bin/bash
# HD-WF2 H.264 speed test build: the normal WF2 firmware plus wf2h264.ino (-DH264_BENCH) and the tinyH264 decoder
# left in flash (firmware/libraries/tinyh264_wf2). Test cards only. Usage: tools/build-wf2-h264bench.sh <arduino-cli>
set -e
A="${1:-arduino-cli}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT/firmware"
"$A" compile -b "esp32:esp32:esp32s3:FlashMode=dio,FlashSize=8M,CDCOnBoot=cdc,USBMode=hwcdc,PSRAM=disabled" \
  --build-property upload.maximum_size=1835008 --build-property "compiler.cpp.extra_flags=-DH264_BENCH" \
  --libraries "$ROOT/firmware/libraries" --output-dir "$ROOT/firmware/build/wf2-h264bench" pocket_jumbotron
