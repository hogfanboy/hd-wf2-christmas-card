# License, and what in here isn't ours

Pocket Jumbotron: Copyright (C) 2026 hogfanboy. The code and our own artwork (fonts, icons, buddies, intro, holiday drawings)
are free software under the **GNU General Public License, version 3** ([LICENSE](LICENSE), SPDX `GPL-3.0-only`). In short:
use it, change it, even sell it, but whoever passes it on, changed or not, also passes on the source code under the same license.
There is no warranty.

**Additional permission under section 7 of the GPL, version 3:** you may link or combine this program with the libraries
Espressif supplies for its chips (ESP-IDF and the Arduino core for ESP32, including the parts that come only as compiled
files, such as WiFi), and pass on the result. The source you must offer then doesn't have to include those libraries' source.

## Parts by others, under their own licenses

| Part | Where | License |
|---|---|---|
| tinyH264 decoder (from Espressif's esp-h264-component; h264bsd, The Android Open Source Project) | `firmware/libraries/`, `web/pjh264dec.wasm` | Apache 2.0 |
| minih264 encoder | `tools/pjh264/`, `web/pjh264.wasm` | CC0 |
| esptool-js | `docs/vendor/` | Apache 2.0 |
| qrcode-generator (Kazuhiko Arase) | `docs/vendor/` | MIT |
| omggif, gifenc (put into the app by the build) | npm | MIT |
| jpeg-js (put into the app by the build) | npm | BSD 3-Clause |
| ESP32 HUB75 LED MATRIX PANEL DMA Display, Adafruit BusIO | Arduino libraries | MIT |
| Adafruit GFX | Arduino library | BSD |
| AnimatedGIF, JPEGDEC, bb_spi_lcd | Arduino libraries | Apache 2.0 |
| Spoken prompts (Waveshare only), made with the [Kokoro](https://huggingface.co/hexgrad/Kokoro-82M) voice "af_heart" by `tools/make-voice.py` | `firmware/pocket_jumbotron/voice_clips.h` | Apache 2.0 (the voice model; the model itself isn't in here) |
| Map shores, borders and cities | `docs/map/` | Natural Earth, public domain |

## Not in here

The picture packs on the original website aren't part of this project and aren't licensed to you. The online services the
screens ask (Open-Meteo, RainViewer, ip-api.com, weather.gov) have terms of their own; some allow only non-commercial use for free.
