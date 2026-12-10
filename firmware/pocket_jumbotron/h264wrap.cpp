// H.264 test (Waveshare): the tinyH264 decoder asks for memory with heap_caps_*_prefer; tools/build-waveshare.sh links
// with --wrap so these run instead. Same behaviour (first caps list entry that works), except test modes 2/3
// (POST /api/h264?mode=) put the decoder's own buffers all in PSRAM / all in internal RAM. In IRAM: IDF code may call
// these with the flash cache off. A .cpp file, not .ino, so Arduino's prototype generator leaves the C linkage alone.
#ifdef BOARD_WAVESHARE
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <stdarg.h>
DRAM_ATTR uint8_t h264Mode = 0;                       // 0 normal, 1 dual-task decoder, 2 decoder memory all PSRAM, 3 all internal
DRAM_ATTR volatile bool h264InDec = false;            // set by player.ino around decoder calls
extern "C" IRAM_ATTR void *__wrap_heap_caps_malloc_prefer(size_t size, size_t num, ...) {
  uint32_t caps[4] = {0}; size_t n = num > 4 ? 4 : num;
  va_list ap; va_start(ap, num); for (size_t i = 0; i < n; i++) caps[i] = va_arg(ap, uint32_t); va_end(ap);
  void *p = nullptr;
  if (h264InDec && h264Mode == 2) p = heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (h264InDec && h264Mode == 3) p = heap_caps_malloc(size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  for (size_t i = 0; !p && i < n; i++) p = heap_caps_malloc(size, caps[i]);
  return p;
}
extern "C" IRAM_ATTR void *__wrap_heap_caps_calloc_prefer(size_t cnt, size_t size, size_t num, ...) {
  uint32_t caps[4] = {0}; size_t n = num > 4 ? 4 : num;
  va_list ap; va_start(ap, num); for (size_t i = 0; i < n; i++) caps[i] = va_arg(ap, uint32_t); va_end(ap);
  void *p = nullptr;
  if (h264InDec && h264Mode == 2) p = heap_caps_calloc(cnt, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (h264InDec && h264Mode == 3) p = heap_caps_calloc(cnt, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  for (size_t i = 0; !p && i < n; i++) p = heap_caps_calloc(cnt, size, caps[i]);
  return p;
}
#endif
