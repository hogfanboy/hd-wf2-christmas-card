// HTTPS memory on boards with PSRAM. The core's TLS library takes all its memory from fast internal RAM, and a
// connection needs two ~17 KB blocks in one piece. When fast RAM runs low (it did with voice listening,
// largest block ~31 KB) the weather-alerts connection failed at once (HTTP -1). Here blocks of 4 KB and up go to PSRAM (as the core's
// own "external memory" option would do), smaller ones stay internal. Boards without PSRAM keep the core's default.
#include "board.h"
#include <stddef.h>
#if HAS_PSRAM
#include <esp_heap_caps.h>
#include <mbedtls/platform.h>
static void *tlsCalloc(size_t n, size_t size) {
  if (n && size >= 4096 / n) {
    void *p = heap_caps_calloc(n, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (p) return p;
  }
  return heap_caps_calloc(n, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}
static void tlsFree(void *p) { heap_caps_free(p); }
void tlsMemBegin() { mbedtls_platform_set_calloc_free(tlsCalloc, tlsFree); }
#else
void tlsMemBegin() {}
#endif
