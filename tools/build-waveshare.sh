#!/bin/bash
# Compile-only build of the Waveshare ESP32-S3-RGB-Matrix target (32 MB flash, OPI PSRAM, 6 MB app slots).
# firmware/libraries (Waveshare only): the prebuilt tinyH264 decoder for H.264 videos.
# Panel DMA buffers live in PSRAM (SPIRAM_DMA_BUFFER, frees ~60 KB internal RAM); the --wrap lets dma_writeback.cpp flush
# the cache once per picture instead of once per pixel bit,
# and (with Cache_Invalidate_Addr) keeps the two cores from syncing the cache at the same moment.
# --wrap=esp_restart_noos: restart_dma.cpp stops the panel's DMA before a restart.
# -mtext-section-literals: each function keeps its constants next to it. The sketch is one piece of over 256 KB here, and the linker
# gave up on constants further away than that ("l32r: literal target out of range").
# Uses a scratch copy of the sketch so the WF2 partitions.csv is untouched. Usage: tools/build-waveshare.sh <arduino-cli>
set -e
A="${1:-arduino-cli}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
T="$ROOT/firmware/build/ws_sketch/pocket_jumbotron"
rm -rf "$ROOT/firmware/build/ws_sketch"; mkdir -p "$T"
find "$ROOT/firmware/pocket_jumbotron" -maxdepth 1 -type f -exec cp {} "$T"/ \;   # files only: skip any local build/ folder
cp "$ROOT/firmware/partitions_waveshare_32mb.csv" "$T/partitions.csv"
"$A" compile -b "esp32:esp32:esp32s3:FlashMode=opi,FlashSize=32M,CDCOnBoot=cdc,USBMode=hwcdc,PSRAM=opi" \
  --build-property "compiler.cpp.extra_flags=-DBOARD_WAVESHARE -DHTTP_RAW_BUFLEN=16384 -DSPIRAM_DMA_BUFFER -mtext-section-literals" \
  --build-property "compiler.c.elf.extra_flags=-Wl,--wrap=Cache_WriteBack_Addr -Wl,--wrap=Cache_Invalidate_Addr -Wl,--wrap=esp_restart_noos" --build-property upload.maximum_size=6291456 \
  --libraries "$ROOT/firmware/libraries" --output-dir "$ROOT/firmware/build/waveshare" "$T"
