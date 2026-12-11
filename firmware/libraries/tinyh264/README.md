Prebuilt tinyH264 decoder (esp32s3) copied unchanged from github.com/espressif/esp-h264-component
v1.5.1 (`esp_h264/sw/libs/esp32s3/libtinyh264.a`, headers from `sw/libs/tinyh264_inc/`). Apache-2.0.
Linked only into the Waveshare build (`tools/build-waveshare.sh` passes `--libraries firmware/libraries`).

The archive here is patched by `tools/tinyh264-iram.sh`: the decoder code (~62 KB) is renamed into
`.iram1.*` sections (IRAM) and its tables (~10 KB) into `.dram1.*` (internal RAM), like Espressif's `CONFIG_ESP_H264_DECODER_IRAM` but for all of it. The code itself is unchanged.
