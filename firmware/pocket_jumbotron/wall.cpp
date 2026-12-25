// Panel walls: other panel types and several panels in one chain (wall.h). Three coordinate systems:
//   picture  128x64, what every screen draws (on small walls some screens draw only its top left corner: wallNative)
//   wall     the LEDs as you see them from the front, all panels together
//   chain    what the card shifts out: all panels side by side in cable order. The panel on the card's cable gets the
//            last pixels of each row, so it is the right end of the chain; from the front each row runs right to left.
// The picture fills the wall at 1x or 2x (at 2x, fine.cpp adds the full detail), or half size when the wall is smaller than the picture. If more than one
// whole picture fits (e.g. 4x2 P5 = 256x64), it is repeated; what is left over stays black.
#include "wall.h"
#include <Preferences.h>
#include <esp_heap_caps.h>
#include <string.h>
#pragma GCC optimize("O2")

WallCfg wall;
bool wallNative = false, wallDirect = false;
uint8_t wallSide = 0;
bool wallOne = false;
int8_t wallOnly = -1;
void dmaFlush(const void *addr, uint32_t size);   // dma_writeback.cpp (PSRAM panel buffers)

// ---------- Layout ----------
static const uint8_t KIND_W[WALL_KINDS] = {128, 64}, KIND_H[WALL_KINDS] = {64, 32};
int wallPanelW() { return KIND_W[wall.kind]; }
int wallPanelH() { return KIND_H[wall.kind]; }
int wallChain() { return wall.cols * wall.rows; }
bool wallStd() { return wall.kind == WALL_P25 && wall.cols == 1 && wall.rows == 1 && !wall.turn; }
bool wallSmall() { return wall.kind == WALL_P5 && wall.cols == 1 && wall.rows <= 2; }
bool wallFine() { return HAS_FINE && KIND_W[wall.kind] * wall.cols == 2 * PIC_W && KIND_H[wall.kind] * wall.rows == 2 * PIC_H; }
bool wallTwo(int pw, int ph) {
  const int w = KIND_W[wall.kind] * wall.cols, h = KIND_H[wall.kind] * wall.rows;
  return ((w == 2 * PIC_W && h == PIC_H) || (w == PIC_W && h == 2 * PIC_H)) && (!pw || (pw == w && ph == h));
}
int wallHalf() { return KIND_H[wall.kind] / 2; }
int wallH() { return KIND_H[wall.kind] * wall.rows; }
bool wallValid(const WallCfg &c) {
  if (c.kind >= WALL_KINDS || c.cols < 1 || c.rows < 1 || c.cols > 8 || c.rows > 8 || c.first > 1 || c.snake > 1 || c.turn > 1) return false;
  return (int)c.cols * c.rows * KIND_W[c.kind] * KIND_H[c.kind] <= WALL_MAX_LEDS;
}

// NVS "pj": "wall" = the layout, "walltry" = 1 new, 2 started once. A new layout that crashes the card before it has
// run for a while is dropped, so a card can't get stuck in a restart loop. Unplugging it (to swap panels) is fine.
void wallLoad(bool crashed) {
  Preferences p;
  if (!p.begin("pj", false)) return;
  WallCfg c;
  bool ok = p.getBytesLength("wall") == sizeof(c) && p.getBytes("wall", &c, sizeof(c)) == sizeof(c) && wallValid(c);
  uint8_t t = p.getUChar("walltry", 0);
  if (ok && t == 2 && crashed) {
    Serial.println("Panel layout crashed the card: back to one 128x64 panel");
    p.remove("wall"); p.putUChar("walltry", 0); ok = false;
  } else if (ok && t == 1) p.putUChar("walltry", 2);
  wallSide = p.getUChar("wallside", 0); wallOne = wallSide == 3; wallSide = wallOne ? 1 : wallSide > 2 ? 0 : wallSide;
  p.end();
#ifdef TWO_PANEL_TEST                                // test file: starts with two P2.5 next to each other, as one picture
  if (!ok) { c = WallCfg(); c.cols = 2; ok = true; wallSide = 1; wallOne = true; }
#endif
  wall = ok ? c : WallCfg();
}
void wallSave(const WallCfg &c) {
  Preferences p;
  if (!p.begin("pj", false)) return;
  p.putBytes("wall", &c, sizeof(c)); p.putUChar("walltry", 1);
  p.end();
}
void wallSideSave(uint8_t side) {                 // its own key: a bigger WallCfg would forget the layouts saved so far
  Preferences p;
  if (!p.begin("pj", false)) return;
  p.putUChar("wallside", side);
  p.end();
}
void wallStable() {
  Preferences p;
  if (!p.begin("pj", false)) return;
  if (p.getUChar("walltry", 0)) p.putUChar("walltry", 0);
  p.end();
}

// ---------- Geometry ----------
static int pw = 128, ph = 64, half = 32;          // one panel; rows per address half
static int ww = 128, wh = 64, cw = 128;           // wall and chain size
static int zoom = 1;                              // LEDs per picture pixel; 0 = picture at half size
static int srcW = 128;                            // width of the picture copy that is shown (64 at half size)
static int copX = 1, copY = 1, left = 0, top = 0;     // copies of the picture across and down; black LEDs beside and above them
static int16_t *colSrc = nullptr, *rowSrc = nullptr;   // wall column / row -> picture column / row, -1 = black
typedef WallSeg Seg;
#define segs wallSegs
WallSeg *wallSegs = nullptr;                      // [half][panels]
bool wallControlNew = true;
static uint64_t *rowNeeds = nullptr;              // [half]: picture rows this chain row shows
static uint8_t *halfPic = nullptr;                // 64x32 copy of the picture
static uint16_t *rowBuf = nullptr;                // PSRAM panel buffers: one chain row in fast RAM

// Wall -> chain. Panels are counted from the card: along the first row, then the next one.
static void wallToChain(int x, int y, int &cx, int &cy) {
  if (wall.turn) { x = ww - 1 - x; y = wh - 1 - y; }
  int c = x / pw, r = y / ph, lx = x % pw, ly = y % ph;
  int n = wall.first ? wall.rows - 1 - r : r;       // rows counted along the cable
  bool upsideDown = wall.snake && (n & 1);
  int k = n * wall.cols + (upsideDown ? c : wall.cols - 1 - c);
  if (upsideDown) { lx = pw - 1 - lx; ly = ph - 1 - ly; }
  cx = (wallChain() - 1 - k) * pw + lx; cy = ly;
}

bool wallBegin() {
  pw = wallPanelW(); ph = wallPanelH(); half = ph / 2;
  ww = pw * wall.cols; wh = ph * wall.rows; cw = pw * wallChain();
  if (wallStd()) return true;                      // panel_rows.cpp needs no tables
  zoom = std::min(ww / PIC_W, wh / PIC_H);
  srcW = zoom ? PIC_W : PIC_W / 2;
  int srcH = zoom ? PIC_H : PIC_H / 2, z = zoom ? zoom : 1;
  if (!colSrc) {                                   // once: the layout only changes with a restart
    colSrc = (int16_t *)malloc(ww * sizeof(int16_t)); rowSrc = (int16_t *)malloc(wh * sizeof(int16_t));
    segs = (Seg *)malloc(half * wallChain() * sizeof(Seg)); rowNeeds = (uint64_t *)calloc(half, sizeof(uint64_t));
    if (!zoom) halfPic = (uint8_t *)malloc(PIC_W * PIC_H * 3 / 4);
#ifdef SPIRAM_DMA_BUFFER
    if (!wallFine()) {                             // (fine.cpp has its own)
      rowBuf = (uint16_t *)heap_caps_malloc(cw * 8 * sizeof(uint16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
      if (!rowBuf) return false;
    }
#endif
    if (!colSrc || !rowSrc || !segs || !rowNeeds || (!zoom && !halfPic)) return false;
  }
  copX = ww / (srcW * z); copY = zoom ? wh / (srcH * z) : 1;   // two P5 one above the other: one picture in the middle
  left = (ww - copX * srcW * z) / 2; top = (wh - copY * srcH * z) / 2;
  for (int x = 0; x < ww; x++) colSrc[x] = x < left || x >= left + copX * srcW * z ? -1 : ((x - left) / z) % srcW;
  for (int y = 0; y < wh; y++) rowSrc[y] = y < top || y >= top + copY * srcH * z ? -1 : ((y - top) / z) % srcH;
  for (int y = 0; y < wh; y++)
    for (int c = 0; c < wall.cols; c++) {
      int x0, x1, cy, y1;
      wallToChain(c * pw, y, x0, cy); wallToChain(c * pw + 1, y, x1, y1);
      int dir = x1 - x0, first = dir > 0 ? x0 : x0 - (pw - 1);
      Seg &s = segs[(cy % half) * wallChain() + first / pw];
      s.x = dir > 0 ? c * pw : c * pw + pw - 1; s.dir = dir;
      (cy < half ? s.yTop : s.yBot) = y;
      if (rowSrc[y] >= 0) rowNeeds[cy % half] |= zoom ? 1ULL << rowSrc[y] : 3ULL << (2 * rowSrc[y]);
    }
  return true;
}

// ---------- Drawing straight on the panel ----------
WallPanel::WallPanel(const HUB75_I2S_CFG &c) : MatrixPanel_I2S_DMA(c) { wallControlNew = true; if (!wallStd()) { _width = PIC_W; _height = PIC_H; } }
void WallPanel::setBrightness8(uint8_t b) {
#ifdef PANEL_LEVEL_CAP                             // test files for a weak supply: nothing gets brighter, setup and QR screens neither
  if (b > PANEL_LEVEL_CAP) b = PANEL_LEVEL_CAP;
#endif
  MatrixPanel_I2S_DMA::setBrightness8(b); wallControlNew = true;
}
void WallPanel::drawPixelRGB888(int16_t x, int16_t y, uint8_t r, uint8_t g, uint8_t b) {
  if (wallStd()) { MatrixPanel_I2S_DMA::drawPixelRGB888(x, y, r, g, b); return; }
  if (wallDirect) {
    int cx, cy;
    if (x < 0 || y < 0 || x >= ww || y >= wh) return;
    wallToChain(x, y, cx, cy); updateMatrixDMABuffer(cx, cy, r, g, b);
    return;
  }
  if (x < 0 || y < 0 || x >= PIC_W || y >= PIC_H) return;
  if (!zoom) { if ((x | y) & 1) return; x /= 2; y /= 2; }   // half size: every second pixel (QR codes with 2 LEDs per module still work, small text does not)
  int z = zoom ? zoom : 1, sh = zoom ? PIC_H : PIC_H / 2, cx, cy;
  for (int Y = top + y * z; Y + z <= wh - top; Y += sh * z)
    for (int X = left + x * z; X + z <= ww - left; X += srcW * z) if (wallOnly < 0 || (X >= PIC_W || Y >= PIC_H) == (wallOnly == 1))
      for (int j = 0; j < z; j++) for (int i = 0; i < z; i++) { wallToChain(X + i, Y + j, cx, cy); updateMatrixDMABuffer(cx, cy, r, g, b); }
}
void WallPanel::clearScreen() { if (wallOnly < 0) MatrixPanel_I2S_DMA::clearScreen(); else fillRect(0, 0, PIC_W, PIC_H, 0); }
void WallPanel::drawPixel(int16_t x, int16_t y, uint16_t color) {
  if (wallStd()) { MatrixPanel_I2S_DMA::drawPixel(x, y, color); return; }
  uint8_t r, g, b; color565to888(color, r, g, b); drawPixelRGB888(x, y, r, g, b);
}
void WallPanel::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  if (wallStd()) { MatrixPanel_I2S_DMA::fillRect(x, y, w, h, color); return; }
  for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) drawPixel(x + i, y + j, color);
}
void WallPanel::drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) {
  if (wallStd()) MatrixPanel_I2S_DMA::drawFastVLine(x, y, h, color); else fillRect(x, y, 1, h, color);
}
void WallPanel::drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) {
  if (wallStd()) MatrixPanel_I2S_DMA::drawFastHLine(x, y, w, color); else fillRect(x, y, w, 1, color);
}

// ---------- Whole pictures ----------
// Same idea and same math as panel_rows.cpp (see there): whole chain rows at once, unchanged ones skipped.
template <typename Tag, typename Tag::type M> struct WallReach { friend typename Tag::type get(Tag) { return M; } };
struct WallFbTag { typedef frameStruct *MatrixPanel_I2S_DMA::*type; friend type get(WallFbTag); };
template struct WallReach<WallFbTag, &MatrixPanel_I2S_DMA::fb>;
extern const uint8_t BAYER[4][4];                 // panel_rows.cpp
const uint64_t *panelSpread(bool raw);

bool wallPush(const uint8_t *rgb, uint64_t changed, const uint8_t *lr, const uint8_t *lg, const uint8_t *lb,
              const uint16_t *linR, const uint16_t *linG, const uint16_t *linB, int part, bool whole) {
  const uint64_t *spread = panelSpread(false), *spreadRaw = panelSpread(true);
  frameStruct *f = panel ? panel->*get(WallFbTag()) : nullptr;
  if (!f || !segs || panel->getCfg().getPixelColorDepthBits() != 8 || (int)f->rowBits.size() != half || (int)f->rowBits[0]->width != cw) return false;
  if (!changed) return true;
  const uint8_t *src = rgb;
  if (whole && !wallTwo()) return false;
  const bool native = whole || (wallNative && wallSmall());   // rows and columns 1:1
  const int stride = whole ? ww : native ? PIC_W : srcW;
  if (!zoom && !native) {                          // half size: the average of each 2x2 block
    for (int y = 0; y < PIC_H / 2; y++) {
      if (!(changed >> (2 * y) & 3)) continue;
      const uint8_t *a = rgb + 2 * y * PIC_W * 3, *b = a + PIC_W * 3;
      uint8_t *o = halfPic + y * srcW * 3;
      for (int x = 0; x < srcW; x++, a += 6, b += 6, o += 3) for (int k = 0; k < 3; k++) o[k] = (a[k] + a[k + 3] + b[k] + b[k + 3] + 2) >> 2;
    }
    src = halfPic;
  }
  static const uint8_t black[3] = {0, 0, 0};
  const bool dither = linR && linG && linB;
  const uint16_t *lin[3] = {linR, linG, linB};
  const int n = wallChain();
  for (int r = 0; r < half; r++) {
    if (changed != ~0ULL) {                        // (all rows: the empty borders too)
      if (whole && !(changed >> r & 1)) continue;
      uint64_t need = whole ? ~0ULL : rowNeeds[r];
      if (native && !whole) { need = 0; for (int s = 0; s < n; s++) need |= 1ULL << segs[r * n + s].yTop | 1ULL << segs[r * n + s].yBot; }
      if (!(need & changed)) continue;
    }
    uint16_t *dma = f->rowBits[r]->getDataPtr(0), *row = dma;
    if (rowBuf) { if (part < 0) memcpy(rowBuf, dma, cw * 8 * sizeof(uint16_t)); row = rowBuf; }
    for (int s = 0; s < n; s++) {
      const Seg &g = segs[r * n + s];
      if (part >= 0 && (g.x >= PIC_W || g.yTop >= PIC_H) != (part == 1)) continue;   // the other picture's panel (wallTwo: a panel never shows both)
      if (rowBuf && part >= 0) for (int d = 0; d < 8; d++) memcpy(rowBuf + d * cw + s * pw, dma + d * cw + s * pw, pw * sizeof(uint16_t));   // only its own LEDs
      const int yt = native ? g.yTop : rowSrc[g.yTop], yb = native ? g.yBot : rowSrc[g.yBot];
      const uint8_t *rowT = yt < 0 ? nullptr : src + yt * stride * 3, *rowB = yb < 0 ? nullptr : src + yb * stride * 3;
      uint16_t *out = row + s * pw;
      for (int i = 0, x = g.x; i < pw; i++, x += g.dir, out++) {
        int c = native ? x : colSrc[x];
        const uint8_t *t = rowT && c >= 0 ? rowT + c * 3 : black, *b = rowB && c >= 0 ? rowB + c * 3 : black;
        uint64_t v;
        if (!dither) {
          v = spread[lr[t[0]]] | spread[lg[t[1]]] << 1 | spread[lb[t[2]]] << 2
            | spread[lr[b[0]]] << 3 | spread[lg[b[1]]] << 4 | spread[lb[b[2]]] << 5;
        } else {
          uint32_t tt = BAYER[g.yTop & 3][x & 3] * 16 + 8, tb = BAYER[g.yBot & 3][x & 3] * 16 + 8;
          v = 0;
          for (int k = 0; k < 3; k++) {
            uint32_t p = lin[k][t[k]], q = lin[k][b[k]];
            p = p < 128 ? 0 : (p + tt) >> 8; q = q < 128 ? 0 : (q + tb) >> 8;
            v |= spreadRaw[p > 255 ? 255 : p] << k | spreadRaw[q > 255 ? 255 : q] << (k + 3);
          }
        }
        uint16_t *p = out;
        for (int d = 0; d < 8; d++, p += cw, v >>= 8) *p = (*p & 0xFFC0) | (uint16_t)(v & 0x3F);
      }
      if (rowBuf && part >= 0) for (int d = 0; d < 8; d++) {
        const int o = d * cw + s * pw;
        memcpy(dma + o, rowBuf + o, pw * sizeof(uint16_t)); dmaFlush(dma + o, pw * sizeof(uint16_t));
      }
    }
    if (rowBuf && part < 0) { memcpy(dma, rowBuf, cw * 8 * sizeof(uint16_t)); dmaFlush(dma, cw * 8 * sizeof(uint16_t)); }
  }
  return true;
}

// ---------- Panel test ----------
// Every panel shows its place in the chain (1 = the one on the card's cable), an arrow that must point up, and red,
// green and blue blocks from top to bottom. The frame of each panel must be closed on all four sides.
void wallTest() {
  static const uint32_t FRAME[4] = {0xFFB000, 0x00A0FF, 0xFF40A0, 0x40FF60};
  const int u = ph / 32;                           // everything twice as big on a 128x64 panel
  panel->clearScreen();
  for (int r = 0; r < wall.rows; r++) for (int c = 0; c < wall.cols; c++) {
    int cx, cy, x0 = c * pw, y0 = r * ph;
    wallToChain(x0, y0, cx, cy);
    int k = wallChain() - cx / pw;                 // 1 = nearest to the card
    auto dot = [&](int x, int y, uint32_t col) {
      int X, Y; wallToChain(x0 + x, y0 + y, X, Y);
      panel->rawPixel(X, Y, col >> 16, col >> 8, col);
    };
    uint32_t fc = FRAME[(k - 1) & 3];
    for (int x = 0; x < pw; x++) { dot(x, 0, fc); dot(x, ph - 1, fc); }
    for (int y = 0; y < ph; y++) { dot(0, y, fc); dot(pw - 1, y, fc); }
    for (int y = 0; y < 8 * u; y++) for (int x = -y; x <= y; x++) dot(10 * u + x, 6 * u + y, 0xFFFFFF);          // arrow head
    for (int y = 14 * u; y < 26 * u; y++) for (int x = -2 * u; x <= 2 * u; x++) dot(10 * u + x, y, 0xFFFFFF);   // and shaft
    for (int y = 0; y < 21 * u; y++) for (int x = 0; x < 6 * u; x++) dot(pw - 10 * u + x, 5 * u + y, y < 7 * u ? 0xFF0000 : y < 14 * u ? 0x00FF00 : 0x0000FF);
    char num[4]; snprintf(num, sizeof(num), "%d", k);
    int len = strlen(num), size = (len > 1 ? 2 : 3) * u;
    GFXcanvas1 g(6 * len, 8);                      // the number in the 5x7 font, enlarged
    g.setCursor(0, 0); g.print(num);
    int nx = 37 * u - (6 * len - 1) * size / 2, ny = (ph - 7 * size) / 2;
    for (int y = 0; y < 7; y++) for (int x = 0; x < 6 * len; x++) if (g.getPixel(x, y))
      for (int j = 0; j < size; j++) for (int i = 0; i < size; i++) dot(nx + x * size + i, ny + y * size + j, fc);
  }
}
