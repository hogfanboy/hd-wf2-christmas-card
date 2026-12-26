// The clock chip on the board keeps the time while the card has no power, so the clock, the countdowns and items with
// hours also work without WiFi. HD-WF2: BM8563 on its own two pins, with a battery on the board. Waveshare: PCF85063 on
// the sensors' I2C bus; its battery is an extra (plug on the board). Both: address 0x51, the same seven time registers
// (from CLOCK_REG on, board.h), and the top bit of the seconds says "I stopped once: don't trust me".
//   Every answer from the internet's clock sets the chip (UTC), and every start without a time reads it.
//   Huidu's firmware sets the WF2's chip to its own local time, so a time only counts once we have set it ("clk" in NVS).
//   Test: GET /api/info "clock": chip none / new (never set by us) / stopped (battery) / ok; saved = set since this
//   start; off = how many seconds the chip was wrong at the first answer from the internet (null = not known yet).
#include <esp_sntp.h>
#if CLOCK_WIRE
#include <Wire.h>
#endif
static const uint8_t CLK_ADDR = 0x51;
static const char *clkState = "none";
static bool clkThere = false, clkSaved = false;
static time_t clkAt = 0;                         // the chip's time at this start (0 = none), and when it was read
static int64_t clkUs = 0;
static int32_t clkOff = INT32_MIN;
static volatile bool clkSynced = false;          // set by the network task

#if CLOCK_WIRE
static void clkBus() { Wire.begin(CLOCK_SDA, CLOCK_SCL, 400000); }   // sensorsBegin() begins it again: does nothing then
static bool clkPut(uint8_t reg, const uint8_t *b, int n) {
  Wire.beginTransmission(CLK_ADDR); Wire.write(reg); Wire.write(b, n);
  return Wire.endTransmission() == 0;
}
static bool clkGet(uint8_t reg, uint8_t *b, int n) {   // only before the motion task runs: they share the receive buffer
  Wire.beginTransmission(CLK_ADDR); Wire.write(reg);
  if (Wire.endTransmission() != 0 || Wire.requestFrom((int)CLK_ADDR, n) != n) return false;
  for (int i = 0; i < n; i++) b[i] = Wire.read();
  return true;
}
#else
// I2C by hand, ~80 kHz: the real driver takes 22 KB of the WF2's program space (noi2c.cpp). ~1.5 ms for a whole time.
static void clkSda(bool v) { gpio_set_level((gpio_num_t)CLOCK_SDA, v); delayMicroseconds(5); }
static void clkScl(bool v) { gpio_set_level((gpio_num_t)CLOCK_SCL, v); delayMicroseconds(5); }
static bool clkBit() { return gpio_get_level((gpio_num_t)CLOCK_SDA); }
static void clkStart() { clkSda(1); clkScl(1); clkSda(0); clkScl(0); }
static void clkStop() { clkSda(0); clkScl(1); clkSda(1); }
static bool clkOut(uint8_t v) {
  for (int i = 0; i < 8; i++, v <<= 1) { clkSda(v & 0x80); clkScl(1); clkScl(0); }
  clkSda(1); clkScl(1); const bool ack = !clkBit(); clkScl(0);
  return ack;
}
static uint8_t clkIn(bool more) {
  uint8_t v = 0;
  clkSda(1);
  for (int i = 0; i < 8; i++) { clkScl(1); v = v << 1 | clkBit(); clkScl(0); }
  clkSda(!more); clkScl(1); clkScl(0); clkSda(1);
  return v;
}
static void clkBus() {
  for (int p : {CLOCK_SDA, CLOCK_SCL}) { gpio_set_level((gpio_num_t)p, 1); pinMode(p, OUTPUT_OPEN_DRAIN | PULLUP); }
  for (int i = 0; i < 9 && !clkBit(); i++) { clkScl(0); clkScl(1); }   // a restart in the middle of a read: let the chip finish its byte
  clkStop();
}
static bool clkPut(uint8_t reg, const uint8_t *b, int n) {
  clkStart();
  bool ok = clkOut(CLK_ADDR << 1) && clkOut(reg);
  for (int i = 0; ok && i < n; i++) ok = clkOut(b[i]);
  clkStop();
  return ok;
}
static bool clkGet(uint8_t reg, uint8_t *b, int n) {
  clkStart();
  bool ok = clkOut(CLK_ADDR << 1) && clkOut(reg);
  if (ok) { clkStart(); ok = clkOut(CLK_ADDR << 1 | 1); }
  for (int i = 0; ok && i < n; i++) b[i] = clkIn(i < n - 1);
  clkStop();
  return ok;
}
#endif

// The seven registers: seconds, minutes, hours, day, weekday, month, year (2000 = 0), two decimal digits each.
static void clkPack(time_t t, uint8_t *b) {
  struct tm g; gmtime_r(&t, &g);
  const int v[7] = {g.tm_sec, g.tm_min, g.tm_hour, g.tm_mday, g.tm_wday, g.tm_mon + 1, g.tm_year - 100};
  for (int i = 0; i < 7; i++) b[i] = v[i] / 10 << 4 | v[i] % 10;
}
static time_t clkUnpack(const uint8_t *b) {      // 0 = no time a clock could show
  static const uint8_t MASK[7] = {0x7F, 0x7F, 0x3F, 0x3F, 0x07, 0x1F, 0xFF}, TOP[7] = {59, 59, 23, 31, 6, 12, 99};
  int v[7];
  for (int i = 0; i < 7; i++) {
    const uint8_t r = b[i] & MASK[i];
    v[i] = (r >> 4) * 10 + (r & 15);
    if ((r & 15) > 9 || v[i] > TOP[i]) return 0;
  }
  if (!v[3] || !v[5]) return 0;
  const int y = 2000 + v[6] - (v[5] <= 2), m = (v[5] + 9) % 12;   // days since 1970, years starting in March
  const long days = 365L * y + y / 4 - y / 100 + y / 400 + (153 * m + 2) / 5 + v[3] - 1 - 719468;
  return (time_t)days * 86400 + v[2] * 3600 + v[1] * 60 + v[0];
}

static void clkOnSync(struct timeval *) { clkSynced = true; }
void clockChipBegin() {                          // setup(): after healthBoot (needs the settings), before sensorsBegin
  sntp_set_time_sync_notification_cb(clkOnSync);
  clkBus();
  uint8_t b[7];
  if ((clkThere = clkGet(CLOCK_REG, b, 7))) {
    const time_t t = clkUnpack(b);
    clkState = !prefs.getBool("clk", false) ? "new" : (b[0] & 0x80) || t <= 1700000000 ? "stopped" : "ok";
    if (!strcmp(clkState, "ok")) { clkAt = t; clkUs = esp_timer_get_time(); }
  }
  Serial.printf("Clock chip: %s\n", clkState);
  if (!clkAt || timeValid() || (tzAuto && geoTz.isEmpty())) return;   // no zone yet: better no clock than a wrong one
  const timeval tv = {clkAt, 0}; settimeofday(&tv, nullptr);
  setenv("TZ", tzString.c_str(), 1); tzset();
}
void clockChipService() {                        // loop(): the internet's time came in (every hour): set the chip
  if (!clkSynced) return;
  clkSynced = false;
  const time_t now = time(nullptr);
  if (clkAt && clkOff == INT32_MIN) clkOff = (int32_t)(clkAt + (esp_timer_get_time() - clkUs) / 1000000 - now);
  if (!clkThere) return;
  const uint8_t run[2] = {CLOCK_CTRL, 0};        // running, 24 hours, no alarms
  uint8_t b[7]; clkPack(now, b);
  clkSaved = clkPut(0, run, 2) && clkPut(CLOCK_REG, b, 7);
  if (clkSaved && !prefs.getBool("clk", false)) prefs.putBool("clk", true);
}
void clockChipJson(char *b, size_t n) {
  char off[12] = "null";
  if (clkOff != INT32_MIN) snprintf(off, sizeof(off), "%d", (int)clkOff);
  snprintf(b, n, "{\"chip\":\"%s\",\"saved\":%s,\"off\":%s}", clkState, clkSaved ? "true" : "false", off);
}
