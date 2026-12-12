// Panel DMA buffers in PSRAM (Waveshare, built with -DSPIRAM_DMA_BUFFER and -Wl,--wrap=Cache_WriteBack_Addr).
// The panel library flushes the CPU cache to PSRAM after every bit of every pixel it draws: about 65,000 ROM calls
// per full picture, which cut playback to a third of its speed. While pushCanvas draws, this wrapper only notes the
// address range; dmaWriteBackEnd() then flushes that range once. Outside pushCanvas every call goes straight through.
#include <stdint.h>
#ifdef SPIRAM_DMA_BUFFER
extern "C" uint32_t __real_Cache_WriteBack_Addr(uint32_t addr, uint32_t size);
static bool wbDefer = false;
static uint32_t wbLo = 0xFFFFFFFF, wbHi = 0;
extern "C" uint32_t __wrap_Cache_WriteBack_Addr(uint32_t addr, uint32_t size) {
  if (!wbDefer) return __real_Cache_WriteBack_Addr(addr, size);
  if (addr < wbLo) wbLo = addr;
  if (addr + size > wbHi) wbHi = addr + size;
  return 0;
}
void dmaWriteBackBegin() { wbDefer = true; wbLo = 0xFFFFFFFF; wbHi = 0; }
void dmaWriteBackEnd() {
  wbDefer = false;
  if (wbHi > wbLo) __real_Cache_WriteBack_Addr(wbLo, wbHi - wbLo);
  wbLo = 0xFFFFFFFF; wbHi = 0;
}
#else
void dmaWriteBackBegin() {}
void dmaWriteBackEnd() {}
#endif
