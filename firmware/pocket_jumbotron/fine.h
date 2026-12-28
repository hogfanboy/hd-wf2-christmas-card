// Full detail on big walls: 4x4 P5 or 2x2 P2.5 = 256x128 LEDs (HAS_FINE boards). The screens still lay themselves out in
// the 128x64 picture (the canvas), so every effect works as it is, shown as 2x2 blocks. Letters, icons and lines also
// go into a second layer with all 256x128 LEDs (finePx); pictures and video can fill the wall directly (finePushRgb,
// finePushYuv). Where something was drawn on the canvas over a fine letter later, the canvas wins, block by block.
#pragma once
#include <stdint.h>
#include "board.h"
#include "wall.h"
#if HAS_FINE
static const int FINE_W = 2 * PIC_W, FINE_H = 2 * PIC_H;
typedef uint8_t FineRow[FINE_W][3];
struct FineLayer {
  uint8_t rgb[FINE_H][FINE_W][3];
  uint8_t key[PIC_H][PIC_W][3];                    // the canvas color when the block was drawn: still the same = show the block
  uint8_t has[PIC_H][PIC_W];
  bool row[PIC_H];
};
extern FineLayer *fine;                            // nullptr: the wall is not 256x128
static inline bool fineOn() { return fine; }
typedef uint8_t FineCanvasRow[PIC_W][3];
// One LED of the wall, X 0..255, Y 0..127. The canvas gets the color too: what is drawn on top later blends with it.
static inline void finePut(FineCanvasRow *canvas, int X, int Y, uint8_t r, uint8_t g, uint8_t b) {
  if ((unsigned)X >= (unsigned)FINE_W || (unsigned)Y >= (unsigned)FINE_H) return;
  const int x = X >> 1, y = Y >> 1;
  uint8_t *c = canvas[y][x], *k = fine->key[y][x];
  if (!fine->has[y][x] || c[0] != k[0] || c[1] != k[1] || c[2] != k[2]) {   // first LED of this block: start from the canvas
    for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) { uint8_t *p = fine->rgb[2 * y + j][2 * x + i]; p[0] = c[0]; p[1] = c[1]; p[2] = c[2]; }
    fine->has[y][x] = 1; fine->row[y] = true;
  }
  uint8_t *p = fine->rgb[Y][X];
  p[0] = c[0] = k[0] = r; p[1] = c[1] = k[1] = g; p[2] = c[2] = k[2] = b;
}
struct FineLut { const uint8_t *r, *g, *b; const uint16_t *linR, *linG, *linB; };   // as wallPush: linR = nullptr: no dark-shade smoothing
bool fineBegin();                                  // after wallBegin
void fineEnd();                                    // the wall didn't start: one panel instead
bool finePushCanvas(const uint8_t *canvas, bool full, const FineLut &l);   // canvas + fine layer, then empties the layer
bool finePushRgb(const uint8_t *rgb, bool full, const FineLut &l);         // a 256x128 picture
bool finePushYuv(const uint8_t *i420, bool full, const FineLut &l);        // a decoded 256x128 video picture
struct FineTune { uint8_t mode = 2, burst = 64; uint16_t chunk = 1024, gap = 0; };   // how rows go to PSRAM: 0 whole, 1 processor, 2 pieces
extern FineTune fineTune;
extern uint32_t finePushUs;                        // time the last push took (/api/info)
#else
static inline bool fineOn() { return false; }
static const uint32_t finePushUs = 0;
static inline bool fineBegin() { return true; }
static inline void fineEnd() {}
#endif
