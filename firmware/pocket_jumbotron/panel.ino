// Panel driver setup: RUL6024 config registers, fast scan for the QR screen, restarting the driver.

// RUL6024 config registers, found by experiment on card 2 (no datasheet). A register is written by holding
// LAT high for the last N clocks of the chain; the panel keeps it until power-off.
//  - N=12/13 with the FM6126A values: smoother dark grays than the library's DP3246 init leaves.
//  - N=11 all ones: LED current/brightness (Huidu-level bright; the library's value left it dim).
//  - N=14 = 0x0100: removes the fixed noise in the lower middle-right. Other bits there either do nothing,
//    make the noise worse, or roughen the gradient.
// The pins are taken from the LCD peripheral for a moment as plain GPIO, then handed back.
// Both panel headers (1.1.2): the colour data also goes out on 75EX2, so a panel works on either header (a card
// whose 75EX1 is damaged still works). 75EX2's colour pins: R1/G1/B1 = GPIO 4/8/12, R2/G2/B2 = 5/9/13 (verified
// on card 1, 2026-11-28); A-E, CLK, LAT and OE are shared with 75EX1 on the board.
// Waveshare (HAS_75EX2 0): those GPIOs are its address B/E, colour and I2S lines, so no mirroring (it scrambled the rows).
#if HAS_75EX2
#define X2_N 6
static const uint8_t X2_DATA[6] = {4, 8, 12, 5, 9, 13};
#else
#define X2_N 0
static const uint8_t X2_DATA[1] = {0};
#endif
static void panelMirrorX2() {
  const uint8_t x1[6] = {PINS.r1, PINS.g1, PINS.b1, PINS.r2, PINS.g2, PINS.b2};
  for (int i = 0; i < X2_N; i++) {
    gpio_reset_pin((gpio_num_t)X2_DATA[i]);
    gpio_set_direction((gpio_num_t)X2_DATA[i], GPIO_MODE_OUTPUT);
    gpio_set_drive_capability((gpio_num_t)X2_DATA[i], GPIO_DRIVE_CAP_3);
    GPIO.func_out_sel_cfg[X2_DATA[i]].val = GPIO.func_out_sel_cfg[x1[i]].val;   // same LCD signal as the 75EX1 pin
  }
}
static void panelRegWrite(const bool reg[16], int latClocks) {
#if HAS_75EX2
  const uint8_t steal[] = {PINS.r1, PINS.g1, PINS.b1, PINS.r2, PINS.g2, PINS.b2, PINS.clk, PINS.lat, PINS.oe, 4, 8, 12, 5, 9, 13};
  const uint8_t data[] = {PINS.r1, PINS.g1, PINS.b1, PINS.r2, PINS.g2, PINS.b2, 4, 8, 12, 5, 9, 13};
#else
  const uint8_t steal[] = {PINS.r1, PINS.g1, PINS.b1, PINS.r2, PINS.g2, PINS.b2, PINS.clk, PINS.lat, PINS.oe};
  const uint8_t data[] = {PINS.r1, PINS.g1, PINS.b1, PINS.r2, PINS.g2, PINS.b2};
#endif
  uint32_t saved[sizeof(steal)];
  gpio_set_level((gpio_num_t)PINS.oe, 1); gpio_set_level((gpio_num_t)PINS.lat, 0); gpio_set_level((gpio_num_t)PINS.clk, 0);
  for (int i = 0; i < (int)sizeof(steal); i++) { saved[i] = GPIO.func_out_sel_cfg[steal[i]].val; GPIO.func_out_sel_cfg[steal[i]].val = 0x100; }
  const int len = wallPanelW() * wallChain();       // every chip in the chain gets the same 16 bits
  for (int l = 0; l < len; l++) {
    for (uint8_t p : data) gpio_set_level((gpio_num_t)p, reg[l % 16]);
    if (l == len - latClocks) gpio_set_level((gpio_num_t)PINS.lat, 1);
    gpio_set_level((gpio_num_t)PINS.clk, 1); gpio_set_level((gpio_num_t)PINS.clk, 0);
  }
  gpio_set_level((gpio_num_t)PINS.lat, 0);
  for (uint8_t p : data) gpio_set_level((gpio_num_t)p, 0);
  gpio_set_level((gpio_num_t)PINS.clk, 1); gpio_set_level((gpio_num_t)PINS.clk, 0);
  for (int i = 0; i < (int)sizeof(steal); i++) GPIO.func_out_sel_cfg[steal[i]].val = saved[i];
}
void panelRegInit() {
  static const bool REG1[16] = {0,0,0,0,0,1,1,1,1,1,1,0,0,0,0,0};
  static const bool REG2[16] = {0,0,0,0,0,0,0,0,0,1,0,0,0,0,0,0};
  static const bool GAIN[16] = {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1};
  static const bool R14[16]  = {0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0};   // 0x0100, MSB first
  panelRegWrite(REG1, 12);
  panelRegWrite(REG2, 13);
  panelRegWrite(GAIN, 11);
  panelRegWrite(R14, 14);
}

// Fast scan (QR screen): the panel normally sends 8 bit planes per row, so a phone camera's rolling shutter
// catches bands. A QR code is black and white, so the address screen restarts the panel at 2-bit color,
// which refreshes about 10x faster, and goes back to full color after.
// The library never frees its GDMA channel on delete, so we free it ourselves (members reached through the
// standard explicit-instantiation access trick; no library edits, CI uses the stock library).
#include "esp_private/gdma.h"
template <typename Tag, typename Tag::type M> struct Reach { friend typename Tag::type get(Tag) { return M; } };
struct BusTag  { typedef Bus_Parallel16 MatrixPanel_I2S_DMA::*type; friend type get(BusTag); };
struct ChanTag { typedef gdma_channel_handle_t Bus_Parallel16::*type; friend type get(ChanTag); };
template struct Reach<BusTag, &MatrixPanel_I2S_DMA::dma_bus>;
template struct Reach<ChanTag, &Bus_Parallel16::dma_chan>;
bool panelFast = false;
static void panelStop() {
  panel->stopDMAoutput();
  gdma_channel_handle_t ch = (panel->*get(BusTag())).*get(ChanTag());
  if (ch) { gdma_disconnect(ch); gdma_del_channel(ch); }
  delete panel; panel = nullptr;
}

bool startPanel(bool dbl, bool fast) {
  HUB75_I2S_CFG cfg(wallPanelW(), wallPanelH(), wallChain(), PINS);
  // A long chain takes longer per row. The library counts with 8 MHz, but PSRAM boards run at 13.3 MHz, so 40 here is
  // ~74 Hz for four 128x64 panels, with more gray steps than at the default 60.
  if (!fast && wallPanelW() * wallChain() * wallPanelH() > 16384) cfg.min_refresh_rate = 40;
  // A small wall is sent out in a quarter or half of the time. Left at 60, the library would spend all of that on more
  // gray steps and the rows would light up ~9 ms apart, which shows as rows moving late in a slide. Asked for this, one
  // P5 runs at ~340 Hz and two at ~170 Hz with the same gray steps as a 128x64 panel (~85 Hz).
  else if (!fast && wallSmall()) cfg.min_refresh_rate = 60 * 4 / wallChain();
  if (fast) { cfg.setPixelColorDepthBits(fastBits); cfg.min_refresh_rate = fastBits <= 2 ? 300 : 120; }
  // One setup for both panel types the cards came with (FM6124C and RUL6024), tested 2026-11-18:
  // the library's DP3246 mode gives the 3-clock latch the RUL6024 needs, but it also inverts the clock,
  // which shifts the RUL6024 image one column and misaligns the FM6124C's two halves. So after begin()
  // the clock pin goes back to the original edge (the library applies the inversion in the GPIO matrix).
  cfg.driver = HUB75_I2S_CFG::DP3246;
  cfg.double_buff = dbl;
  panel = new WallPanel(cfg);
  if (panel->begin()) {
    GPIO.func_out_sel_cfg[PINS.clk].inv_sel = 0;
    panelMirrorX2();
    doubleBuffered = dbl;
    panelFast = fast;
    return true;
  }
  delete panel; panel = nullptr;                    // (its DMA channel may never have been set up)
  return false;
}
// Switches between full color and fast scan. If the panel can't restart, the card reboots.
void panelSetFast(bool on) {
  if (!panel || on == panelFast) return;
  wxWait(true);                                  // the new panel buffers need their memory in one piece
  bool dbl = doubleBuffered;
  uint32_t t = millis();
  panelStop();
  if (!startPanel(dbl, on) && !startPanel(false, on)) { Serial.println("Panel restart failed, rebooting"); ESP.restart(); }
  panelRegInit();
  applyBrightness();
  panel->clearScreen();
  shownValid = false;
  Serial.printf("Panel %s: %d Hz (%u ms), free heap %u\n", on ? "fast scan" : "full color",
                panel->calculated_refresh_rate, (unsigned)(millis() - t), (unsigned)ESP.getFreeHeap());
}
