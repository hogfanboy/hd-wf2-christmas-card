Espressif's tinyH264 decoder (esp_h264 1.5.1, Apache-2.0) for boards without PSRAM (HD-WF2: board.h `HAS_PSRAM 0`).
Same code as `../tinyh264` (the PSRAM boards' copy, decoder in IRAM), but with the decoder left in flash: the WF2 has
no RAM to spare for ~65 KB of IRAM. Debug info stripped. Builds pass `--libraries firmware/libraries`.
