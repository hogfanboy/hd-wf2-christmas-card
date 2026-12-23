// Fast canvas push: builds the panel's DMA rows directly instead of drawing pixel by pixel.
// drawPixelRGB888 does 8 read-modify-writes and a table lookup per pixel through a function call: ~9 ms for a full
// picture on the WF2, so a scrolling strip was often caught half drawn. Here each panel row pair (top + bottom
// half, 8 bit planes x 128) is rebuilt in one go with the library's own math (lumConvTab, bit d of the level in
// plane d, RGB1 = bits 0-2, RGB2 = bits 3-5), and row pairs whose pixels did not change (rowsChanged) are skipped. Control bits
// (address, latch, OE/brightness) are kept as they are.
// Dark shades (pictures and video only): the library's 8-bit table jumps 0, 1, 2, 3 at the dark end, so soft dark
// areas came out as flat grey patches with tinted edges. With lin != nullptr the exact level (8.8 fixed point, from
// applyBrightness) is spread over a fixed 4x4 pattern of the two nearest levels, so the area's average is right.
// Below half a level stays black (no dots in black areas from codec noise).
// PSRAM panel buffers (Waveshare, SPIRAM_DMA_BUFFER): each row is copied to fast RAM, rebuilt there, copied back
// and flushed to PSRAM once (dma_writeback.cpp); drawing straight into PSRAM was 51 ms a video frame.
// Returns false (caller draws pixel by pixel) unless the panel is the plain 8-bit, unrotated 128-wide layout.
#include <stdint.h>
#include <string.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include "wall.h"                                 // panel
void dmaFlush(const void *addr, uint32_t size);   // dma_writeback.cpp (PSRAM panel buffers)

// The library keeps its frame buffer pointer private: reach it with the explicit-instantiation access trick
// (like panel.ino's dma_bus), so CI keeps using the stock library.
template <typename Tag, typename Tag::type M> struct PrReach { friend typename Tag::type get(Tag) { return M; } };
struct PrFbTag { typedef frameStruct *MatrixPanel_I2S_DMA::*type; friend type get(PrFbTag); };
template struct PrReach<PrFbTag, &MatrixPanel_I2S_DMA::fb>;

extern const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};   // also wall.cpp

// Level -> bit d of it in byte d, all 8 planes at once. raw: without the CIE table (dithered levels are final).
const uint64_t *panelSpread(bool raw) {
  static uint64_t spread[256], spreadRaw[256];
  static bool spreadOk = false;
  if (!spreadOk) {
    for (int i = 0; i < 256; i++) {
      uint64_t v = 0, u = 0;
      for (int d = 0; d < 8; d++) { v |= (uint64_t)((lumConvTab[i] >> d) & 1) << (8 * d); u |= (uint64_t)((i >> d) & 1) << (8 * d); }
      spread[i] = v; spreadRaw[i] = u;
    }
    spreadOk = true;
  }
  return raw ? spreadRaw : spread;
}

// Which of the picture's 64 rows differ from the last call (bit y = row y). Remembers two 32-bit checksums per row
// instead of a copy of the picture: 512 bytes, was 24 KB.
uint64_t rowsChanged(const uint8_t *rgb) {
  static uint32_t sums[PIC_H][2];
  uint64_t changed = 0;
  const uint32_t *p = (const uint32_t *)rgb;       // the canvas is 4-byte aligned, a row is 96 words
  for (int y = 0; y < PIC_H; y++) {
    uint32_t a = 0x9E3779B9, b = 0x85EBCA6B;
    for (int i = 0; i < PIC_W * 3 / 4; i++) {
      const uint32_t v = *p++;
      a = (a ^ v) * 0xCC9E2D51; a = a << 15 | a >> 17;
      b = (b + v) * 0x1B873593; b = b << 13 | b >> 19;
    }
    if (a != sums[y][0] || b != sums[y][1]) { sums[y][0] = a; sums[y][1] = b; changed |= 1ULL << y; }
  }
  return changed;
}

// changed = the rows to draw (bit y = row y).
bool panelPushFast(const uint8_t *rgb, uint64_t changed, const uint8_t *lr, const uint8_t *lg, const uint8_t *lb,
                   const uint16_t *linR, const uint16_t *linG, const uint16_t *linB) {
  const uint64_t *spread = panelSpread(false), *spreadRaw = panelSpread(true);
  static const int w = 128, h = 64, half = 32;
  frameStruct *f = panel ? panel->*get(PrFbTag()) : nullptr;
  if (!f || panel->getCfg().getPixelColorDepthBits() != 8 || panel->getRotation() != 0 || (int)f->rowBits.size() != half) return false;
  for (int r = 0; r < half; r++) {
    rowBitStruct &rb = *f->rowBits[r];
    if (rb.width != (size_t)w || rb.colour_depth != 8) return false;
  }
  const size_t rowBytes = (size_t)w * 3;
  bool dither = linR && linG && linB;
  for (int r = 0; r < half; r++) {
    const uint8_t *top = rgb + r * rowBytes, *bot = rgb + (r + half) * rowBytes;
    if (!(changed >> r & 1) && !(changed >> (r + half) & 1)) continue;
#ifdef SPIRAM_DMA_BUFFER
    static uint16_t tmp[8 * 128];
    uint16_t *dma = f->rowBits[r]->getDataPtr(0), *row = tmp;
    memcpy(tmp, dma, sizeof(tmp));
#else
    uint16_t *row = f->rowBits[r]->getDataPtr(0);
#endif
    for (int x = 0; x < w; x++, top += 3, bot += 3) {
      uint64_t v;
      if (!dither) {
        v = spread[lr[top[0]]] | spread[lg[top[1]]] << 1 | spread[lb[top[2]]] << 2
          | spread[lr[bot[0]]] << 3 | spread[lg[bot[1]]] << 4 | spread[lb[bot[2]]] << 5;
      } else {
        uint32_t tt = BAYER[r & 3][x & 3] * 16 + 8, tb = BAYER[(r + half) & 3][x & 3] * 16 + 8;
        uint8_t c[6];
        const uint16_t *lin[3] = {linR, linG, linB};
        for (int k = 0; k < 3; k++) {
          uint32_t a = lin[k][top[k]], b = lin[k][bot[k]];
          uint32_t la = a < 128 ? 0 : (a + tt) >> 8, lb2 = b < 128 ? 0 : (b + tb) >> 8;
          c[k] = la > 255 ? 255 : la; c[k + 3] = lb2 > 255 ? 255 : lb2;
        }
        // c = final panel levels (no lumConvTab): spread them with the plain table, all 8 planes at once
        v = spreadRaw[c[0]] | spreadRaw[c[1]] << 1 | spreadRaw[c[2]] << 2
          | spreadRaw[c[3]] << 3 | spreadRaw[c[4]] << 4 | spreadRaw[c[5]] << 5;
      }
      uint16_t *p = row + x;
      for (int d = 0; d < 8; d++, p += w, v >>= 8) *p = (*p & 0xFFC0) | (uint16_t)(v & 0x3F);
    }
#ifdef SPIRAM_DMA_BUFFER
    memcpy(dma, tmp, sizeof(tmp));
    dmaFlush(dma, sizeof(tmp));
#endif
  }
  return true;
}
