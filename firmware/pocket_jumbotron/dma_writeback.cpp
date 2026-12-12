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
#include <Arduino.h>
#include <esp_cpu.h>
#include <esp_private/esp_clk.h>
extern MatrixPanel_I2S_DMA *panel;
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

// Whole-picture push for PSRAM panel buffers. Even with the flush deferred, drawing pixel by pixel costs 8
// read-modify-writes in PSRAM per pixel (51 ms for a video frame). Instead each panel row (2 KB: 8 bit planes x 128)
// is copied to fast RAM, all its colour bits are rebuilt there (same math as the library's updateMatrixDMABuffer:
// lumConvTab, bit d of the value in plane d, RGB1 = bits 0-2 for the top half, RGB2 = bits 3-5 for the bottom half),
// then copied back and flushed once. Control bits (address, latch, OE/brightness) are kept as they are.
// Returns false (caller draws pixel by pixel) unless the panel is the plain full-colour, unrotated layout.
// prev (optional): what the panel shows now; row pairs with no change are skipped (scrolling strips, clocks).
// Timing of the phases is printed every 300 pushes (Serial) while we tune this.
static uint32_t ptN, ptRows; static uint64_t ptIn, ptBuild, ptOut, ptWb;
bool panelPushRows(const uint8_t *rgb, const uint8_t *prev, int w, int h, const uint8_t *lr, const uint8_t *lg, const uint8_t *lb) {
  static uint16_t tmp[8 * 128];
  static uint64_t spread[256];                    // level -> one bit per byte (built once from lumConvTab)
  static bool spreadOk = false;
  if (!spreadOk) {
    for (int i = 0; i < 256; i++) { uint64_t v = 0; for (int d = 0; d < 8; d++) v |= (uint64_t)((lumConvTab[i] >> d) & 1) << (8 * d); spread[i] = v; }
    spreadOk = true;
  }
  frameStruct *f = panel ? panel->*get(WbFbTag()) : nullptr;
  if (!f || panel->getCfg().getPixelColorDepthBits() != 8 || panel->getRotation() != 0 || w != 128
      || (int)f->rowBits.size() * 2 != h) return false;
  int half = h / 2;
  size_t rowBytes = (size_t)w * 3;
  for (int r = 0; r < half; r++) {
    rowBitStruct &rb = *f->rowBits[r];
    if (rb.width != (size_t)w || rb.colour_depth != 8) return false;
  }
  for (int r = 0; r < half; r++) {
    if (prev && !memcmp(rgb + r * rowBytes, prev + r * rowBytes, rowBytes)
             && !memcmp(rgb + (r + half) * rowBytes, prev + (r + half) * rowBytes, rowBytes)) continue;
    rowBitStruct &rb = *f->rowBits[r];
    uint16_t *row = rb.getDataPtr(0);
    size_t n = rb.getColorDepthSize(false);
    uint32_t t0 = esp_cpu_get_cycle_count();
    memcpy(tmp, row, n);
    uint32_t t1 = esp_cpu_get_cycle_count();
    const uint8_t *top = rgb + (size_t)r * w * 3, *bot = rgb + (size_t)(r + half) * w * 3;
    for (int x = 0; x < w; x++, top += 3, bot += 3) {
      // byte d of each spread value = bit d of the CIE-corrected level, so all 8 planes are built at once
      uint64_t v = spread[lr[top[0]]] | spread[lg[top[1]]] << 1 | spread[lb[top[2]]] << 2
                 | spread[lr[bot[0]]] << 3 | spread[lg[bot[1]]] << 4 | spread[lb[bot[2]]] << 5;
      uint16_t *p = tmp + x;
      for (int d = 0; d < 8; d++, p += 128, v >>= 8) *p = (*p & 0xFFC0) | (uint16_t)(v & 0x3F);
    }
    uint32_t t2 = esp_cpu_get_cycle_count();
    memcpy(row, tmp, n);
    uint32_t t3 = esp_cpu_get_cycle_count();
    __real_Cache_WriteBack_Addr((uint32_t)row, n);
    uint32_t t4 = esp_cpu_get_cycle_count();
    ptRows++; ptIn += t1 - t0; ptBuild += t2 - t1; ptOut += t3 - t2; ptWb += t4 - t3;
  }
  if (++ptN == 300) {
    uint32_t mhz = esp_clk_cpu_freq() / 1000000;
    Serial.printf("Panel push (300): %u rows, per push us: in %u, build %u, out %u, flush %u\n", (unsigned)ptRows,
           (unsigned)(ptIn / mhz / 300), (unsigned)(ptBuild / mhz / 300), (unsigned)(ptOut / mhz / 300), (unsigned)(ptWb / mhz / 300));
    ptN = ptRows = ptIn = ptBuild = ptOut = ptWb = 0;
  }
  return true;
}
#else
void dmaWriteBackBegin() {}
void dmaWriteBackEnd() {}
bool panelPushRows(const uint8_t *, const uint8_t *, int, int, const uint8_t *, const uint8_t *, const uint8_t *) { return false; }
#endif
