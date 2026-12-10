#!/bin/bash
# Rebuilds firmware/libraries/tinyh264/src/esp32s3/libtinyh264.a from Espressif's original (esp_h264 1.5.1,
# esp_h264/sw/libs/esp32s3/libtinyh264.a) with the decoder's per-macroblock code moved to IRAM: every .text/.literal
# section is renamed .iram1.tinyh264.* (IRAM) and every .rodata section .dram1.tinyh264.* (internal RAM)
# (Espressif does the same with a linker fragment, CONFIG_ESP_H264_DECODER_IRAM). Without it the 16 KB instruction
# cache thrashes and decoding runs ~20x slower than Espressif's figures. ~73 KB of IRAM + ~9 KB of DRAM.
# Usage: tools/tinyh264-iram.sh <original libtinyh264.a> <xtensa-esp-elf bin dir>
set -e
SRC="$(realpath "$1")"; X="$2"; OUT="$(cd "$(dirname "$0")/.." && pwd)/firmware/libraries/tinyh264/src/esp32s3/libtinyh264.a"
T=$(mktemp -d); cd "$T"
"$X/xtensa-esp-elf-ar" t "$SRC" > order.txt
"$X/xtensa-esp-elf-ar" x "$SRC"
for f in $(cat order.txt); do
  h=$(basename $f .c.obj); h=${h#h264bsd_}; args=""
  for s in $("$X/xtensa-esp-elf-objdump" -h $f | awk '$2 ~ /^\.(text|literal|rodata)/ {print $2}'); do
    n=$(echo $s | sed -E 's/^\.(text|literal|rodata)\.?//'); [ -z "$n" ] && n=$h
    case $s in .literal*) t=".iram1.tinyh264.$n.literal";; .rodata*) t=".dram1.tinyh264.$h.$n";; *) t=".iram1.tinyh264.$n";; esac
    args="$args --rename-section $s=$t"
  done
  "$X/xtensa-esp-elf-objcopy" $args $f
done
rm -f libtinyh264.a; "$X/xtensa-esp-elf-ar" rcs libtinyh264.a $(cat order.txt)
cp libtinyh264.a "$OUT"; echo "wrote $OUT"
