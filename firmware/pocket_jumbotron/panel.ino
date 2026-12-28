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
#include "hal/gdma_ll.h"
#include "soc/lcd_cam_struct.h"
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

// Panel buffers in PSRAM (Waveshare): the picture is read from there all the time, and everything else that copies to or
// from PSRAM by DMA takes turns with it. The panel's DMA has only a tiny reserve; once that runs dry, the LCD unit
// stops for good. HTTPS decrypts by DMA in small, slow PSRAM steps, so the panel goes first (5 = highest, 0 = default).
#define PANEL_DMA_PRIO 5
static void panelDmaPrio(uint32_t prio) {
#ifdef SPIRAM_DMA_BUFFER
  if (gdma_set_priority((panel->*get(BusTag())).*get(ChanTag()), prio) != ESP_OK) Serial.println("Panel DMA priority not set");
#endif
}

// Walls of more than 256x128 (6x4 P5, 3x2 P2.5): the bit planes up to WALL_BIT are shown once, the rest longer (fine.cpp
// readControl), and the panel clock is 16 MHz instead of 13.3 = 54 pictures a second. 6 and 7 are quicker (73, 81) but looked
// "much worse" to Hog at the same light (2026-12-27).
static int WALL_BIT = 5, WALL_CLOCK_DIV = 10;  // TEST BUILD: POST /api/wall-look changes them.   // 160 MHz / 10
static bool wallLong() { return wallPanelW() * wallChain() * wallPanelH() > 32768; }
static int wallHz(int bit) {                      // what the library works out for this plane (it counts with 8 MHz)
  return 1000000000L / ((8 + (1 << (7 - bit)) - 1) * (wallPanelW() * wallChain() * 125L) * (wallPanelH() / 2)) - 1;
}

bool startPanel(bool dbl, bool fast) {
  HUB75_I2S_CFG cfg(wallPanelW(), wallPanelH(), wallChain(), PINS);
  // A long chain takes longer per row. The library counts with 8 MHz, but PSRAM boards run at 13.3 MHz, so 40 here is
  // ~74 Hz for four 128x64 panels, with more gray steps than at the default 60.
  if (!fast && wallLong()) cfg.min_refresh_rate = wallHz(WALL_BIT);
  else if (!fast && wallPanelW() * wallChain() * wallPanelH() > 16384) cfg.min_refresh_rate = 40;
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
    if (wallLong()) { LCD_CAM.lcd_clock.lcd_clkm_div_num = WALL_CLOCK_DIV; LCD_CAM.lcd_user.lcd_update = 1; }
    panelMirrorX2();
    panelDmaPrio(PANEL_DMA_PRIO);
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

// ---------- Panel watch: is the refresh still running? ----------
// The panel has no memory: the DMA sends the picture over and over (75 times a second or more) without any help. If it ever
// stops, the panel goes dark with a few bright lines while the rest of the card runs on, so no watchdog notices (kitchen
// Waveshare, 2026-12-12 and 2026-12-22). The DMA raises a flag at the end of every picture; panelWatch() clears it and
// looks again PANEL_WATCH_MS later (longer than any picture takes). Missing twice = stopped: note the state of the hardware (/api/info
// panelStops, panelStop) and start it again where it is; the picture is still in memory. If that doesn't help for
// 2.5 seconds, a quiet restart. A card where the flag was never seen is left alone. Test: POST /api/panel-stop.
#define PANEL_WATCH_MS (HAS_PSRAM ? 60 : 250)
#define PANEL_TRIES (HAS_PSRAM ? 20 : 5)
static volatile bool panelLoadOn = false;       // panelLoad() below is running
static uint32_t panelStops = 0;                 // times it stopped since the start
static char panelStopInfo[120] = "";            // the last one
static int panelDmaCh() {                       // the DMA channel that feeds the panel (-1 = none)
  for (int i = 0; i < 5; i++) if (GDMA.channel[i].out.peri_sel.sel == 5) return i;   // 5 = LCD_CAM
  return -1;
}
#ifdef SPIRAM_DMA_BUFFER
static void panelLoadEnd();
#endif
void panelWatch() {
  static MatrixPanel_I2S_DMA *seenOn = nullptr;  // the driver the flag was last seen on (it changes with the QR screen)
  static uint32_t at = 0; static uint8_t missed = 0, tries = 0;
  uint32_t now = millis();
  if (now - at < PANEL_WATCH_MS) return;
  at = now;
#ifdef SPIRAM_DMA_BUFFER
  panelLoadEnd();
#endif
  int ch = panel ? panelDmaCh() : -1;
  if (ch < 0) { seenOn = nullptr; missed = 0; return; }
  uint32_t raw = gdma_ll_tx_get_interrupt_status(&GDMA, ch, true);
  gdma_ll_tx_clear_interrupt_status(&GDMA, ch, raw);
  if (raw & GDMA_LL_EVENT_TX_EOF) { seenOn = panel; missed = tries = 0; return; }
  if (seenOn != panel || ++missed < 2) return;
  missed = 0; panelStops++;
  snprintf(panelStopInfo, sizeof(panelStopInfo), "up %u s, int %x, fifo %x, state %x, link %x, lcd %x, item %u, weather %u", (unsigned)upSec(),
           (unsigned)raw, (unsigned)GDMA.channel[ch].out.outfifo_status.val, (unsigned)GDMA.channel[ch].out.state.val,
           (unsigned)GDMA.channel[ch].out.link.val, (unsigned)LCD_CAM.lcd_user.val, (unsigned)playIdx, wxBusy() ? 1u : 0u);
  Serial.printf("Panel refresh stopped (%u): %s\n", (unsigned)panelStops, panelStopInfo);
  if (++tries > PANEL_TRIES && !panelLoadOn) quietRestart(BOOT_PANEL);
  Bus_Parallel16 *bus = &(panel->*get(BusTag()));
  bus->dma_transfer_stop();
  LCD_CAM.lcd_user.lcd_start = 0; LCD_CAM.lcd_user.lcd_update = 1;
  gdma_reset(bus->*get(ChanTag()));
  LCD_CAM.lcd_misc.lcd_afifo_reset = 1;
  delay(1);
  bus->dma_transfer_start();
}
static void panelStopTest() {                    // the same picture on the panel as a real stop
  if (panel) (panel->*get(BusTag())).dma_transfer_stop();
}

#ifdef SPIRAM_DMA_BUFFER
// Test: keeps PSRAM busy on core 0 for some seconds, so that the panel's refresh would stop if it can (count: /api/info
// panelStops). POST /api/panel-load?what=aes|sha|copy&sec=20&prio=5: aes and sha = the DMA work of HTTPS, copy = the
// processor alone; prio=0 = as it was before the panel went first. Afterwards the panel goes first again.
#include <mbedtls/aes.h>
#include <mbedtls/sha256.h>
static char panelLoadWhat = 'a';
static uint32_t panelLoadSec = 0, panelLoadKB = 0;
static void panelLoadTask(void *) {
  const size_t N = 16384;
  uint8_t *a = (uint8_t *)heap_caps_aligned_calloc(64, 1, N, MALLOC_CAP_SPIRAM), *b = (uint8_t *)heap_caps_aligned_calloc(64, 1, N, MALLOC_CAP_SPIRAM);
  uint8_t key[16] = {1}, iv[16] = {2}, sum[32];
  mbedtls_aes_context c; mbedtls_aes_init(&c); mbedtls_aes_setkey_enc(&c, key, 128);
  for (uint32_t t0 = millis(), rest = t0; a && b && millis() - t0 < panelLoadSec * 1000;) {
    if (panelLoadWhat == 's') mbedtls_sha256(a, N, sum, 0);
    else if (panelLoadWhat == 'c') memcpy(b, a, N);
    else mbedtls_aes_crypt_cbc(&c, MBEDTLS_AES_ENCRYPT, N, iv, a, b);
    panelLoadKB += N / 1024;
    if (millis() - rest > 50) { vTaskDelay(1); rest = millis(); }   // WiFi and the idle task
  }
  mbedtls_aes_free(&c); heap_caps_free(a); heap_caps_free(b);
  Serial.printf("Panel load test: %u KB, %u stops since the start\n", (unsigned)panelLoadKB, (unsigned)panelStops);
  panelLoadOn = false;                           // the loop puts the priority back (panelLoadEnd)
  vTaskDelete(nullptr);
}
static bool panelLoadPrio = false;               // the test changed the priority
static void panelLoadEnd() { if (panelLoadPrio && !panelLoadOn && panel) { panelDmaPrio(PANEL_DMA_PRIO); panelLoadPrio = false; } }
static bool panelLoad(char what, uint32_t sec, uint32_t prio) {
  if (panelLoadOn || !panel) return false;
  panelLoadWhat = what; panelLoadSec = constrain(sec, 1, 60); panelLoadKB = 0;
  panelDmaPrio(prio > 5 ? 5 : prio); panelLoadPrio = true;
  panelLoadOn = true;
  if (xTaskCreatePinnedToCore(panelLoadTask, "pload", 6144, nullptr, 1, nullptr, 0) == pdPASS) return true;
  panelLoadOn = false;
  return false;
}
#endif
