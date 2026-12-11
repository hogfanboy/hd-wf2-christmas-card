Espressif's tinyH264 decoder (esp_h264 1.5.1, Apache-2.0) for the HD-WF2 H.264 speed test (`-DH264_BENCH`).
Same code as `../tinyh264` (the Waveshare copy, PR 23), but with the decoder left in flash: the WF2 has no RAM to
spare for ~65 KB of IRAM. Debug info stripped. Linked only when a build passes `--libraries firmware/libraries`
and `-DH264_BENCH` (tools/build-wf2-h264bench.sh); normal WF2 builds don't include it.
