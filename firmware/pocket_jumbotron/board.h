// What each board has. The rest of the firmware checks these features, never the board's name, so adding a board
// means adding one block here (and its pins). Default = Huidu HD-WF2; build with -DBOARD_WAVESHARE for the Waveshare
// ESP32-S3-RGB-Matrix (tools/build-waveshare.sh). Included by pocket_jumbotron.ino and the .cpp files.
#pragma once

#ifdef BOARD_WAVESHARE
// Waveshare ESP32-S3-RGB-Matrix: 32 MB flash, 16 MB PSRAM, microSD, ES8311 speaker, QMI8658 motion sensor.
#define BOARD_NAME "waveshare"
#define HUB75_PINS {/*R1*/ 4, /*G1*/ 5, /*B1*/ 6, /*R2*/ 7, /*G2*/ 15, /*B2*/ 16, \
                    /*A*/ 18, /*B*/ 8, /*C*/ 3, /*D*/ 42, /*E*/ 9, /*LAT*/ 40, /*OE*/ 2, /*CLK*/ 41}
#define BUTTON_GPIO 0          // BOOT button, active LOW
#define HAS_CLOCK_CHIP 0       // it has one (PCF85063), but no battery comes with the board: no use
#define HAS_PSRAM 1            // videos load into PSRAM; H.264 decodes on core 0 (also 2x = 256x128) from IRAM
#define HAS_SD 1               // microSD: videos are stored there when a card is in (setup() mounts it)
#define HAS_SENSORS 1          // sensors.ino: speaker (video sound, chimes) and motion sensor (snow globe)
#define HAS_VSTORE 1           // vstore.ino: raw "video" flash partition (partitions_waveshare_32mb.csv)
#define HAS_FAST_UPLOAD 1      // POST /api/put (raw body, 16 KB reads: -DHTTP_RAW_BUFLEN) and WiFi modem sleep off
#define HAS_WEB_UPDATES 1      // nightly update check + "Update" button fetch the website's build for this board
#define UPDATE_INFO "firmware/info-waveshare.json"   // its own list (tools/publish-waveshare.mjs)
#define UPDATE_NAMED 1         // an uploaded file must have the board's name in it: a WF2 build would fit the slot
#define HAS_75EX2 0            // second panel header: none (those GPIOs are address, colour and I2S lines here)
#define HAS_WALL 1             // wall.h: P5 panels and walls of several panels (their own screens: xsmall*, xwsmall)
#define WALL_MAX_LEDS 49152    // wall.h: 6 panels of 128x64 or 24 of 64x32 in one chain (panel buffers in PSRAM)
#define HAS_FINE 1             // fine.h: walls of 256x128 LEDs in full detail (needs PSRAM)
#define HAS_LOCAL_APP 1        // a built-in copy of the app at /local, for phones without internet (~120 KB)
#define HAS_RGB_LED 1          // keep the core's RGB LED driver (noled.cpp)
#define HAS_SCENES 1           // xscenes.ino: 12 effects as whole scenes (35 KB of program)
#else
// Huidu HD-WF2 (confirmed on V7.2, see PROJECT-NOTES.md): 8 MB flash, no PSRAM.
#define BOARD_NAME "wf2"
#define HUB75_PINS {/*R1*/ 2, /*G1*/ 6, /*B1*/ 10, /*R2*/ 3, /*G2*/ 7, /*B2*/ 11, \
                    /*A*/ 39, /*B*/ 38, /*C*/ 37, /*D*/ 36, /*E*/ 21, /*LAT*/ 33, /*OE*/ 35, /*CLK*/ 34}
#define BUTTON_GPIO 17         // S1, active LOW (found by pin scan)
#define HAS_CLOCK_CHIP 1       // clockchip.ino: BM8563 with a battery, the time without WiFi
#define CLOCK_SDA 41
#define CLOCK_SCL 42
#define HAS_PSRAM 0            // H.264 1x only, read frame by frame from flash, decoder runs from flash
#define HAS_SD 0
#define HAS_SENSORS 0
#define HAS_VSTORE 0
#define HAS_FAST_UPLOAD 0
#define HAS_WEB_UPDATES 1      // nightly update check + "Update" button fetch the website's build
#define UPDATE_INFO "firmware/info.json"
#define UPDATE_NAMED 0         // (a Waveshare build is too big for the slot)
#define HAS_75EX2 1            // colour data mirrored to 75EX2 (R1/G1/B1 4/8/12, R2/G2/B2 5/9/13; verified card 1)
#define HAS_WALL 0             // one 128x64 P2.5 panel only; P5 and walls are left out to save program space (-67 KB)
#define WALL_MAX_LEDS 8192     // wall.h: that one panel
#define HAS_FINE 0
#define HAS_LOCAL_APP 0        // no room for it: the app comes from the website, and the phone keeps a copy
#define HAS_RGB_LED 0          // no RGB LED: noled.cpp stubs the driver out (-21 KB flash)
#define HAS_SCENES 1           // xscenes.ino: 12 effects as whole scenes (35 KB of program)
#endif
