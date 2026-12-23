// Reads a PNG row by row straight from the network (radar tiles, radar.ino). PNGdec does the same but needs one ~45 KB
// block, which the HD-WF2 only has when nothing is playing. This one needs 35 KB in pieces of 4 KB or less, so the radar can
// load while a clock or weather screen keeps moving. 8 bits per channel or a palette, not interlaced, up to 256 pixels wide.
#pragma once
#include <stdint.h>
struct PngInfo { int w, h, type, bits; uint8_t pal[256][4]; };   // type: 0 gray, 2 RGB, 3 palette, 4 gray + alpha, 6 RGBA
typedef int (*PngRead)(void *ctx, uint8_t *dst, int n);       // up to n bytes; 0 = no more (or give up)
typedef bool (*PngRow)(void *ctx, const PngInfo &p, int y, const uint8_t *row);   // false = that was the last one needed
enum { PNG_ROWS_OK, PNG_ROWS_MEMORY, PNG_ROWS_BAD };
int pngRows(PngRead read, void *readCtx, PngRow row, void *rowCtx);
// Pixel x of a row as R, G, B, A.
static inline void pngPixel(const PngInfo &p, const uint8_t *row, int x, uint8_t *c) {
  if (p.type == 3) {
    const uint8_t *q = p.pal[p.bits == 8 ? row[x] : (row[x * p.bits >> 3] >> (8 - p.bits - (x * p.bits & 7))) & ((1 << p.bits) - 1)];
    c[0] = q[0]; c[1] = q[1]; c[2] = q[2]; c[3] = q[3];
  } else {
    const int n = p.type == 6 ? 4 : p.type == 2 ? 3 : p.type == 4 ? 2 : 1;
    const uint8_t *q = row + x * n;
    c[0] = q[0]; c[1] = n > 2 ? q[1] : q[0]; c[2] = n > 2 ? q[2] : q[0]; c[3] = n == 4 ? q[3] : n == 2 ? q[1] : 255;
  }
}
