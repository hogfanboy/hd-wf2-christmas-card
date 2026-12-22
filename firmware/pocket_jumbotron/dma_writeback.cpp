// Panel DMA buffers in PSRAM (Waveshare, built with -DSPIRAM_DMA_BUFFER and -Wl,--wrap=Cache_WriteBack_Addr).
// The panel library flushes the CPU cache to PSRAM after every bit of every pixel it draws: about 65,000 ROM calls
// per full picture, which cut playback to a third of its speed. While pushCanvas draws, this wrapper only notes the
// address range; dmaWriteBackEnd() then flushes, once, each panel row buffer inside that range. Only the rows' own
// bytes: one flush across the gaps between rows also hit other PSRAM data (I2C driver locks) and crashed the card.
// Outside pushCanvas every call goes straight through.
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
static volatile TaskHandle_t wbDefer = nullptr;      // the drawing task; other tasks' flushes (SD, drivers) are never deferred
static uint32_t wbLo = 0xFFFFFFFF, wbHi = 0;
// IRAM: drivers may call this with the flash cache off.
extern "C" IRAM_ATTR uint32_t __wrap_Cache_WriteBack_Addr(uint32_t addr, uint32_t size) {
  if (!wbDefer || xTaskGetCurrentTaskHandle() != wbDefer) return __real_Cache_WriteBack_Addr(addr, size);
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
      if (a < wbHi && a + n > wbLo) __real_Cache_WriteBack_Addr(a, n);
    }
  wbLo = 0xFFFFFFFF; wbHi = 0;
}

void dmaFlush(const void *addr, uint32_t size) { __real_Cache_WriteBack_Addr((uint32_t)addr, size); }
#else
void dmaWriteBackBegin() {}
void dmaWriteBackEnd() {}
void dmaFlush(const void *, uint32_t) {}
#endif
