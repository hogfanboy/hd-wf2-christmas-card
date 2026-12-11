// digitalWrite() would pull in the RGB-LED driver (RMT, ~21 KB of flash, 3 KB of RAM) because the ESP32-S3 dev board
// it is built for has an RGB LED pin. The WF2 has no RGB LED, so this empty one stands in for it. (Its own file: a
// function defined near the top of the .ino would make Arduino put its generated prototypes above our types.)
#ifndef BOARD_WAVESHARE
#include <stdint.h>
extern "C" void rgbLedWrite(uint8_t, uint8_t, uint8_t, uint8_t) {}
#endif
