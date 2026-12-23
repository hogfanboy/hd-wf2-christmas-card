// Panel DMA buffers in PSRAM (Waveshare, built with -DSPIRAM_DMA_BUFFER and -Wl,--wrap=Cache_WriteBack_Addr).
// The panel library flushes the CPU cache to PSRAM after every bit of every pixel it draws: about 65,000 ROM calls
// per full picture, which cut playback to a third of its speed. While pushCanvas draws, this wrapper only notes the
// address range; dmaWriteBackEnd() then flushes, once, each panel row buffer inside that range. Only the rows' own
// bytes: one flush across the gaps between rows also hit other PSRAM data (I2C driver locks) and crashed the card.
// Outside pushCanvas every call goes straight through.
// One at a time: the chip has a single set of cache-sync registers for both cores. The system's drivers (HTTPS, SD, DMA
// copies) take turns through a lock of their own, but the panel library calls the ROM without it. A weather download on
// core 0 dropping its old cache lines while core 1 flushed a panel row could so work on the other one's addresses and
// throw away fresh data. So writing back and invalidating both go through cacheLock here (-Wl,--wrap=Cache_Invalidate_Addr).
#include <stdint.h>
#ifdef SPIRAM_DMA_BUFFER
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_attr.h>
#include <string.h>
#include "wall.h"                                 // panel
// The library keeps its frame buffer pointer private; reach it with the explicit-instantiation access trick
// (as panel.ino does for dma_bus), so CI keeps using the stock library.
template <typename Tag, typename Tag::type M> struct WbReach { friend typename Tag::type get(Tag) { return M; } };
struct WbFbTag { typedef frameStruct *MatrixPanel_I2S_DMA::*type; friend type get(WbFbTag); };
template struct WbReach<WbFbTag, &MatrixPanel_I2S_DMA::fb>;
extern "C" uint32_t __real_Cache_WriteBack_Addr(uint32_t addr, uint32_t size);
extern "C" int __real_Cache_Invalidate_Addr(uint32_t addr, uint32_t size);
static portMUX_TYPE cacheLock = portMUX_INITIALIZER_UNLOCKED;   // the drivers' own lock is always taken first, never inside
static IRAM_ATTR uint32_t cacheWriteBack(uint32_t addr, uint32_t size) {
  portENTER_CRITICAL_SAFE(&cacheLock);
  uint32_t r = __real_Cache_WriteBack_Addr(addr, size);
  portEXIT_CRITICAL_SAFE(&cacheLock);
  return r;
}
extern "C" IRAM_ATTR int __wrap_Cache_Invalidate_Addr(uint32_t addr, uint32_t size) {
  portENTER_CRITICAL_SAFE(&cacheLock);
  int r = __real_Cache_Invalidate_Addr(addr, size);
  portEXIT_CRITICAL_SAFE(&cacheLock);
  return r;
}
static volatile TaskHandle_t wbDefer = nullptr;      // the drawing task; other tasks' flushes (SD, drivers) are never deferred
static uint32_t wbLo = 0xFFFFFFFF, wbHi = 0;
// IRAM: drivers may call this with the flash cache off.
extern "C" IRAM_ATTR uint32_t __wrap_Cache_WriteBack_Addr(uint32_t addr, uint32_t size) {
  if (!wbDefer || xTaskGetCurrentTaskHandle() != wbDefer) return cacheWriteBack(addr, size);
  if (addr < wbLo) wbLo = addr;
  if (addr + size > wbHi) wbHi = addr + size;
  return 0;
}
void dmaWriteBackBegin() { wbLo = 0xFFFFFFFF; wbHi = 0; wbDefer = xTaskGetCurrentTaskHandle(); }
void dmaWriteBackEnd() {
  wbDefer = nullptr;
  frameStruct *f = panel ? panel->*get(WbFbTag()) : nullptr;
  if (f && wbHi > wbLo)
    for (auto &r : f->rowBits) {
      uint32_t a = (uint32_t)r->getDataPtr(0), n = r->getColorDepthSize(false);
      if (a < wbHi && a + n > wbLo) cacheWriteBack(a, n);
    }
  wbLo = 0xFFFFFFFF; wbHi = 0;
}

void dmaFlush(const void *addr, uint32_t size) { cacheWriteBack((uint32_t)addr, size); }
#else
void dmaWriteBackBegin() {}
void dmaWriteBackEnd() {}
void dmaFlush(const void *, uint32_t) {}
#endif
