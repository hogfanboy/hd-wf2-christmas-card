// The 256x128 wall's way to the panels (fine.h). A row of the chain is 1024 LEDs x 8 bit planes = 16 KB in PSRAM, 256 KB
// for a picture, so this has to be quicker than wallPush: only the color bits are worked out, two LEDs at a time; the
// control bits (address, latch, brightness) are remembered as runs instead of read back from PSRAM; and what is already
// on the wall is known by a checksum per row of LEDs instead of a copy of the picture.
#include "fine.h"
#if HAS_FINE
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <string.h>
#include <algorithm>
#include <vector>
#pragma GCC optimize("O2")
void dmaFlush(const void *addr, uint32_t size);    // dma_writeback.cpp
extern const uint8_t BAYER[4][4];                  // panel_rows.cpp
const uint64_t *panelSpread(bool raw);

FineLayer *fine = nullptr;
uint32_t finePushUs = 0;
bool testIcons = true, testShades = true, testSmooth = false;
template <typename Tag, typename Tag::type M> struct FineReach { friend typename Tag::type get(Tag) { return M; } };
struct FineFbTag { typedef frameStruct *MatrixPanel_I2S_DMA::*type; friend type get(FineFbTag); };
template struct FineReach<FineFbTag, &MatrixPanel_I2S_DMA::fb>;

static int half, cw, pw, nSeg, ww, edge;           // rows per address half, chain width, panel width, panels, wall width, black LEDs left of the picture
static uint8_t *lineBuf = nullptr;                 // the rows of LEDs one chain row shows (two per row of panels), fast RAM
static uint32_t *rowOut = nullptr;                 // one chain row, 8 planes, fast RAM
static uint8_t (*ditherLv)[3][256] = nullptr;      // [step 0-15 of the 4x4 pattern][color][value] = level 0-255, fast RAM (12 KB)
static uint32_t sums[FINE_H];
struct Run { uint16_t n, v; };                     // n equal control words
static std::vector<Run> runs;
static std::vector<uint32_t> runAt;                // first run of [row * 8 + plane]

bool fineBegin() {
  if (!wallFine()) return true;
  half = wallPanelH() / 2; pw = wallPanelW(); nSeg = wallChain(); cw = pw * nSeg; ww = pw * wall.cols; edge = (ww - FINE_W) / 2;
  lineBuf = (uint8_t *)heap_caps_calloc(FINE_H / half, ww * 3, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  rowOut = (uint32_t *)heap_caps_aligned_alloc(64, cw * 8 * 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  ditherLv = (uint8_t (*)[3][256])heap_caps_malloc(16 * 3 * 256, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  FineLayer *f = (FineLayer *)heap_caps_calloc(1, sizeof(FineLayer), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!lineBuf || !rowOut || !ditherLv || !f) { free(f); fineEnd(); return false; }
  fine = f;
  return true;
}

void fineEnd() { free(fine); free(lineBuf); free(rowOut); free(ditherLv); fine = nullptr; lineBuf = nullptr; rowOut = nullptr; ditherLv = nullptr; }

// A finished row goes to PSRAM by the processor, never by DMA (esp_async_memcpy): that is 13 ms a picture quicker, but it
// keeps the panel's own DMA waiting for the same PSRAM until the LCD unit runs dry and stops. Measured on a 4x4 P5
// (2026-12-27): 4 stops a second in a video with any piece size or burst, 0 in a whole 5-minute video this way.
static void rowSend(void *dma, size_t n) { memcpy(dma, rowOut, n); dmaFlush(dma, n); }

// Bit planes and light: the library shows the planes up to its "transition bit" equally long, so on a long chain (5 of 8:
// 4x4 P5) level 1 is as bright as level 32. The light of those planes is cut to its half, quarter... here, which makes the
// shades right at any refresh rate; the price is a darker full white (4x4: 2/3). A plane is latched at the end of its own
// words, so it shines while the next one is sent: the light of plane d - 1 is in the words of plane d, that of the last
// plane in those of plane 0 (cutting plane d's own words took the light from the brightest plane: rainbows in the clouds).
struct FineBitTag { typedef int MatrixPanel_I2S_DMA::*type; friend type get(FineBitTag); };
template struct FineReach<FineBitTag, &MatrixPanel_I2S_DMA::lsbMsbTransitionBit>;
static void readControl(frameStruct *f) {
  const int even = testShades ? panel->*get(FineBitTag()) : 0;
  runs.clear(); runAt.clear();
  for (int r = 0; r < half; r++) for (int d = 0; d < 8; d++) {
    const uint16_t *p = f->rowBits[r]->getDataPtr(d);
    int on0 = 0, on1 = cw;                         // the lit part of the row (OE low) and what stays of it
    while (on0 < cw && p[on0] & BIT_OE) on0++;
    while (on1 > on0 && p[on1 - 1] & BIT_OE) on1--;
    if (d >= 1 && d <= even && on1 > on0) { const int n = std::max(1, (on1 - on0) >> (even - (d - 1))); on0 += (on1 - on0 - n) / 2; on1 = on0 + n; }
    runAt.push_back(runs.size());
    for (int x = 0; x < cw; x++) {
      uint16_t v = (p[x] & 0xFFC0 & ~BIT_OE) | (x < on0 || x >= on1 ? BIT_OE : 0);
      if (!x || v != runs.back().v) runs.push_back({0, v});
      runs.back().n++;
    }
  }
}

typedef void (*LineFn)(const void *src, int y, uint8_t *out);   // makes one row of 256 LEDs
static void lineCanvas(const void *src, int Y, uint8_t *o) {
  const int y = Y >> 1;
  const uint8_t *c = (const uint8_t *)src + y * PIC_W * 3;
  if (!fine->row[y]) {
    for (int x = 0; x < PIC_W; x++, c += 3, o += 6) { o[0] = o[3] = c[0]; o[1] = o[4] = c[1]; o[2] = o[5] = c[2]; }
    return;
  }
  const uint8_t *k = fine->key[y][0], *h = fine->has[y], *p = fine->rgb[Y][0];
  for (int x = 0; x < PIC_W; x++, c += 3, k += 3, p += 6, o += 6) {
    if (h[x] && c[0] == k[0] && c[1] == k[1] && c[2] == k[2]) { for (int i = 0; i < 6; i++) o[i] = p[i]; continue; }
    o[0] = o[3] = c[0]; o[1] = o[4] = c[1]; o[2] = o[5] = c[2];
  }
}
static void lineRgb(const void *src, int Y, uint8_t *o) { memcpy(o, (const uint8_t *)src + Y * FINE_W * 3, FINE_W * 3); }
static inline uint8_t clip(int v) { return (unsigned)v < 256 ? v : v < 0 ? 0 : 255; }
static void lineYuv(const void *src, int Y, uint8_t *o) {       // full-range BT.601, as yuvToRgb (player.ino)
  const uint8_t *l = (const uint8_t *)src + Y * FINE_W, *u = (const uint8_t *)src + FINE_W * FINE_H + (Y >> 1) * (FINE_W / 2), *v = u + FINE_W * FINE_H / 4;
  for (int x = 0; x < FINE_W / 2; x++, l += 2, o += 6) {
    int cu = u[x] - 128, cv = v[x] - 128, r = (359 * cv) >> 8, g = (88 * cu + 183 * cv) >> 8, b = (454 * cu) >> 8;
    o[0] = clip(l[0] + r); o[1] = clip(l[0] - g); o[2] = clip(l[0] + b);
    o[3] = clip(l[1] + r); o[4] = clip(l[1] - g); o[5] = clip(l[1] + b);
  }
}
static uint32_t sum(const uint8_t *p) {
  const uint32_t *w = (const uint32_t *)p; uint32_t h = 0x9E3779B9;
  for (int i = 0; i < FINE_W * 3 / 4; i++) h = ((h << 5 | h >> 27) ^ w[i]) * 0x9E3779B1u;
  return h;
}

// Dark-shade smoothing worked out once per brightness instead of for every LED (that took 7 ms of each picture).
static void ditherTables(const uint16_t *const lin[3]) {
  static uint32_t was = 0;
  uint32_t h = 1;
  for (int k = 0; k < 3; k++) for (int i = 0; i < 256; i++) h = (h ^ lin[k][i]) * 0x01000193u;
  if (h == was) return;
  was = h;
  for (int b = 0; b < 16; b++) for (int k = 0; k < 3; k++) for (int i = 0; i < 256; i++) {
    const uint32_t v = lin[k][i];
    ditherLv[b][k][i] = v < 128 ? 0 : std::min<uint32_t>(255, (v + b * 16 + 8) >> 8);
  }
}

static bool push(LineFn line, const void *src, bool full, const FineLut &l) {
  frameStruct *f = panel ? panel->*get(FineFbTag()) : nullptr;
  if (!fine || !f || panel->getCfg().getPixelColorDepthBits() != 8 || (int)f->rowBits.size() != half || (int)f->rowBits[0]->width != cw) return false;
  int64_t t0 = esp_timer_get_time();
  if (wallControlNew) { wallControlNew = false; readControl(f); full = true; }
  const uint32_t *S = (const uint32_t *)panelSpread(true);     // [level * 2]: planes 0-3 (bit d in byte d), [+1]: planes 4-7
  const bool dither = l.linR;
  static uint8_t L[3][256];
  if (!dither) for (int i = 0; i < 256; i++) { L[0][i] = lumConvTab[l.r[i]]; L[1][i] = lumConvTab[l.g[i]]; L[2][i] = lumConvTab[l.b[i]]; }
  const uint16_t *lin[3] = {l.linR, l.linG, l.linB};
  if (dither) ditherTables(lin);
  const int LB = ww * 3;
  for (int r = 0; r < half; r++) {
    bool changed = full;
    for (int s = 0; s < nSeg; s++) {                           // the rows of LEDs this chain row shows
      const WallSeg &g = wallSegs[r * nSeg + s];
      if (g.x != 0 && g.x != pw - 1) continue;                 // one panel of each row is enough
      for (int y : {(int)g.yTop, (int)g.yBot}) {
        uint8_t *b = lineBuf + y / half * LB + edge * 3;
        line(src, y, b);
        uint32_t h = sum(b);
        if (h != sums[y]) { sums[y] = h; changed = true; }
      }
    }
    if (!changed) continue;
    for (int s = 0; s < nSeg; s++) {
      const WallSeg &g = wallSegs[r * nSeg + s];
      const uint8_t *t = lineBuf + g.yTop / half * LB + g.x * 3, *b = lineBuf + g.yBot / half * LB + g.x * 3;
      const int st = g.dir * 3;
      uint32_t *o = rowOut + s * pw / 2;
      const int step = cw / 2;
      const uint8_t *bt = BAYER[g.yTop & 3], *bb = BAYER[g.yBot & 3];
      for (int i = 0, x = g.x; i < pw / 2; i++, o++) {
        uint32_t lo[2], hi[2];
        for (int e = 0; e < 2; e++, t += st, b += st, x += g.dir) {
          const uint8_t (*lt)[256] = dither ? ditherLv[bt[x & 3]] : L, (*lb)[256] = dither ? ditherLv[bb[x & 3]] : L;
          const uint32_t *q;
          uint32_t a, c;
          q = S + lt[0][t[0]] * 2; a = q[0]; c = q[1];
          q = S + lt[1][t[1]] * 2; a |= q[0] << 1; c |= q[1] << 1;
          q = S + lt[2][t[2]] * 2; a |= q[0] << 2; c |= q[1] << 2;
          q = S + lb[0][b[0]] * 2; a |= q[0] << 3; c |= q[1] << 3;
          q = S + lb[1][b[1]] * 2; a |= q[0] << 4; c |= q[1] << 4;
          q = S + lb[2][b[2]] * 2; a |= q[0] << 5; c |= q[1] << 5;
          lo[e] = a; hi[e] = c;
        }
        uint32_t *p = o;
        for (int d = 0; d < 32; d += 8, p += step) *p = (lo[0] >> d & 0xFF) | (lo[1] >> d & 0xFF) << 16;
        for (int d = 0; d < 32; d += 8, p += step) *p = (hi[0] >> d & 0xFF) | (hi[1] >> d & 0xFF) << 16;
      }
    }
    for (int d = 0; d < 8; d++) {                              // the control bits
      const Run *q = &runs[runAt[r * 8 + d]];
      uint16_t *w = (uint16_t *)rowOut + d * cw;
      for (int x = 0; x < cw; q++) {
        int n = q->n; const uint32_t v2 = q->v | (uint32_t)q->v << 16;
        x += n;
        if (!q->v) { w += n; continue; }
        if ((uintptr_t)w & 2) { *w++ |= q->v; n--; }
        uint32_t *w2 = (uint32_t *)w;
        for (int i = n >> 1; i; i--) *w2++ |= v2;
        w += n & ~1;
        if (n & 1) *w++ |= q->v;
      }
    }
    rowSend(f->rowBits[r]->getDataPtr(0), cw * 16);
  }
  finePushUs = esp_timer_get_time() - t0;
  return true;
}
bool finePushCanvas(const uint8_t *canvas, bool full, const FineLut &l) {
  bool ok = push(lineCanvas, canvas, full, l);
  for (int y = 0; y < PIC_H; y++) if (fine->row[y]) { fine->row[y] = false; memset(fine->has[y], 0, PIC_W); }
  return ok;
}
bool finePushRgb(const uint8_t *rgb, bool full, const FineLut &l) { return push(lineRgb, rgb, full, l); }
bool finePushYuv(const uint8_t *i420, bool full, const FineLut &l) { return push(lineYuv, i420, full, l); }
#endif
