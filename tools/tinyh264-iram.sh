#!/bin/bash
# Rebuilds firmware/libraries/tinyh264/src/esp32s3/libtinyh264.a from Espressif's original (esp_h264 1.5.1,
# esp_h264/sw/libs/esp32s3/libtinyh264.a) with the decoder's per-macroblock code moved to IRAM: every .text/.literal
# section of the hot objects is renamed .iram1.tinyh264.*, which the ESP-IDF linker script places in IRAM
# (Espressif does the same with a linker fragment, CONFIG_ESP_H264_DECODER_IRAM). Without it the 16 KB instruction
# cache thrashes and decoding runs ~20x slower than Espressif's figures. ~40 KB of IRAM.
# Usage: tools/tinyh264-iram.sh <original libtinyh264.a> <xtensa-esp-elf bin dir>
set -e
SRC="$(realpath "$1")"; X="$2"; OUT="$(cd "$(dirname "$0")/.." && pwd)/firmware/libraries/tinyh264/src/esp32s3/libtinyh264.a"
T=$(mktemp -d); cd "$T"
"$X/xtensa-esp-elf-ar" t "$SRC" > order.txt
"$X/xtensa-esp-elf-ar" x "$SRC"
for h in reconstruct cavlc transform vlc stream intra_prediction deblocking inter_prediction slice_data macroblock_layer neighbour util byte_stream image; do
  f=h264bsd_$h.c.obj; args=""
  for s in $("$X/xtensa-esp-elf-objdump" -h $f | awk '$2 ~ /^\.(text|literal)/ {print $2}'); do
    n=$(echo $s | sed -E 's/^\.(text|literal)\.?//'); [ -z "$n" ] && n=$h
    case $s in .literal*) t=".iram1.tinyh264.$n.literal";; *) t=".iram1.tinyh264.$n";; esac
    args="$args --rename-section $s=$t"
  done
  "$X/xtensa-esp-elf-objcopy" $args $f
done
rm -f libtinyh264.a; "$X/xtensa-esp-elf-ar" rcs libtinyh264.a $(cat order.txt)
cp libtinyh264.a "$OUT"; echo "wrote $OUT"
