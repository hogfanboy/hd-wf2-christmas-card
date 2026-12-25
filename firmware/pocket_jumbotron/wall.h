// The wall: which panels are connected and how they are chained. Everything else in the firmware draws one
// 128x64 picture; wall.cpp puts that picture on the real LEDs. One 128x64 P2.5 panel (the default) keeps the
// original code path (panel_rows.cpp), so nothing changes there.
#pragma once
#include <stdint.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include "board.h"

static const int PIC_W = 128, PIC_H = 64;        // the picture every screen draws (= W, H in the sketch)
// Small walls (one P5 = 64x32, two P5 one above the other = 64x64): pictures and video show at half size, but clock,
// weather, countdown, dates, text and effects are drawn LED by LED in the picture's top left corner (wallNative on).

enum { WALL_P25 = 0, WALL_P5 = 1, WALL_KINDS };   // 128x64 1/32 scan (P2.5) | 64x32 1/16 scan (P5); both 320x160 mm
struct WallCfg {
  uint8_t kind = WALL_P25;
  uint8_t cols = 1, rows = 1;                    // panels across and down, seen from the front
  uint8_t first = 0;                             // row the card's cable goes to: 0 top, 1 bottom. Always its right end from the front.
  uint8_t snake = 0;                             // 1: every second row is mounted upside down (short cables)
  uint8_t turn = 0;                              // 1: turn the whole picture 180 degrees
};
extern WallCfg wall;

// Panel output that knows the wall: everything drawn straight on the panel (setup screens, progress bars) uses
// picture coordinates 0..127, 0..63 and lands on the right LEDs whatever the layout.
class WallPanel : public MatrixPanel_I2S_DMA {
 public:
  explicit WallPanel(const HUB75_I2S_CFG &c);
  void rawPixel(int x, int y, uint8_t r, uint8_t g, uint8_t b) { updateMatrixDMABuffer(x, y, r, g, b); }   // chain coordinates
  void drawPixelRGB888(int16_t x, int16_t y, uint8_t r, uint8_t g, uint8_t b);
  void setBrightness8(uint8_t b);                  // hides the library's: the control bits change
  void clearScreen();                              // hides the library's: only one panel while wallOnly says so
  void drawPixel(int16_t x, int16_t y, uint16_t color) override;
  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) override;
  void drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) override;
  void drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) override;
};
extern WallPanel *panel;

extern bool wallNative;                          // the picture's top left corner goes 1:1 on the LEDs (small walls)
bool wallSmall();                                // 64x32 or 64x64 LEDs: the screens have their own layouts (xsmall.ino)
extern bool wallDirect;                          // drawPixelRGB888 takes the LEDs of a small wall as they are, not picture pixels
extern int8_t wallOnly;                          // straight drawing goes to the first (0) or second (1) of two pictures only; -1 = everywhere (SideKeep, xside.ino)
bool wallFine();                                 // 256x128 LEDs on a HAS_FINE board: full detail (fine.h)
struct WallSeg { int16_t x, yTop, yBot; int8_t dir; };   // one panel's part of a chain row: wall x of its first pixel, wall rows
extern WallSeg *wallSegs;                        // [half][panels]
extern bool wallControlNew;                      // brightness or panel driver changed: fine.cpp reads the control bits again
extern bool wallOne;                             // two panels as one picture (xone.ino; NVS and /api/wall side=3): works like wallSide 1
extern uint8_t wallSide;                         // two pictures next to each other or stacked: 0 the same on both, 1 the clock on the left / top one, 2 on the other
bool wallTwo(int w = 0, int h = 0);              // room for exactly two whole pictures at 1x (two 128x64 panels, or 4x2 / 2x4 P5); w, h: and this is its size
int wallHalf();                                  // chain rows
void wallSideSave(uint8_t side);
int wallH();                                     // rows of LEDs
bool wallStd();                                  // one 128x64 panel, not turned: the original code path
bool wallValid(const WallCfg &c);                // known panel, and small enough for this board
int wallChain();                                 // panels in the chain
int wallPanelW();
int wallPanelH();
void wallLoad(bool crashed);                     // before the panel starts: reads NVS; undoes a layout that crashed the card
void wallSave(const WallCfg &c);                 // takes effect at the next start
void wallStable();                               // running fine for a while: keep the layout
bool wallBegin();                                // builds the lookup tables; false = no memory
uint64_t rowsChanged(const uint8_t *rgb);        // panel_rows.cpp: the rows (bit y) that differ from the last call
bool wallPush(const uint8_t *rgb, uint64_t changed, const uint8_t *lr, const uint8_t *lg, const uint8_t *lb,
              const uint16_t *linR, const uint16_t *linG, const uint16_t *linB, int part = -1, bool whole = false);   // changed = rows to draw, all bits = everything; part = only the first (0) or second (1) of two pictures; whole = the picture is as big as a wallTwo() wall, and changed = rows of the chain (wallHalf()); false = draw it pixel by pixel
void wallTest();                                 // panel test screen: number, arrow and colors on every panel
