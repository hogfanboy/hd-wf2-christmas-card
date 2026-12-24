// Power limit: keeps the panel's current within what a USB plug can give, by dimming very bright pictures.
// The LEDs' current follows the light a picture asks for: nothing for black, the most for a full white screen. Before a
// picture goes on the panel, powerPicture() adds up its light (the panel levels of linR/G/B) and works out the brightest
// level that stays within the limit (powerCap). Darker is set at once, with the picture that needs it; back up goes in small
// steps after a second (powerTick), so nothing pumps or flickers; a new item of the show starts at its own level.
// Only for one or two panels: bigger walls have a real supply. The panel setup screens (QR codes, upload bars) have
// their own fixed level and are left alone.
// NVS "plug" = what the power plug can give in mA, 0 = no limit. Cards from before this setting have none (they came with
// a 10 A supply), new ones start with 2400. App: Settings > Brightness; POST /api/settings?plug=. /api/info "power":
// draw = the estimate for this picture in mA (compare it with a USB meter), dim = the level in percent of the wanted one.
//
// Measured by Hog with a USB meter, 2026-12-24, Waveshare with P2.5 panels at level 28: one panel dark 0.30 A, one all white
// 0.74 A, two all white 1.27 A. So the board takes 0.21 A, a dark panel 0.09 A, and the white of one panel 0.44 A, which
// is 4.1 A at level 255 if the current follows the level. Rounded up here; not measured yet: a higher level, a WF2.
// P5: still a guess on the careful side (one P5: 0.6 A weather, 0.7 A video at level 126).
static const float PW_CARD = 250, PW_PANEL = 100;   // mA: the card with WiFi, a panel showing black
static const float PW_WHITE[WALL_KINDS] = {4500, 6000};   // mA of one panel, all white at level 255 (100% in the app = 140)
static const float PW_USE = 0.88f;               // part of the plug's rating that is used
// A panel lights its rows one after the other, 1/16 or 1/32 at a time, so a white band at the top draws its current in one
// burst per picture. A meter shows the average, the plug feels the burst: it may be this much over the average.
static const float PW_BURST = 1.6f;

static uint32_t pwRow[H];                        // light of each picture row (sum of the panel levels, 8.8 fixed)
static bool pwStale = true;                      // the rows have to be added up again
static float pwAvg = 0, pwLoad = 0;              // light of the picture, 1 = all white: average, and with bursts counted
static uint8_t pwWant = 0, pwHw = 0;             // the level the brightness setting asks for, the level set now
static bool pwFresh = false, pwJump = false;     // a new item's first picture is next; it is on the panel and may go straight up
static bool pwRising = false;                    // on the way back up
static uint32_t pwAt = 0;                        // last time it had to be this dim, or last step up

static bool powerOn() { return plugMa && wallChain() <= 2; }

static void powerSum(uint64_t changed) {
  static bool wasNative = false;
  const bool native = wallNative && wallSmall();   // only the picture's top left corner is on the LEDs
  if (pwStale || native != wasNative) changed = ~0ULL;
  if (!canvas || !changed) return;
  pwStale = false; wasNative = native;
  const int w = native ? wallPanelW() : W, h = native ? wallH() : H;
  // the quarter of the scan a row belongs to
  const int half = wallPanelH() / 2, shrink = wallSmall() && !native ? 2 : 1;
  float all = 0, part[4] = {0, 0, 0, 0};
  for (int y = 0; y < h; y++) {
    if (changed >> y & 1) {
      const uint8_t *p = canvas[y][0];
      uint32_t s = 0;
      for (int x = 0; x < w; x++, p += 3) s += linR[p[0]] + linG[p[1]] + linB[p[2]];
      pwRow[y] = s;
    }
    all += pwRow[y]; part[(y / shrink % half) * 4 / half] += pwRow[y];
  }
  float k = 1.0f / (65280.0f * 3 * w * h);
  if (shrink == 2 && wall.rows == 2) k /= 2;     // two P5: the picture fills half of the LEDs
  pwAvg = all * k;
  pwLoad = std::max(pwAvg, *std::max_element(part, part + 4) * 4 * k / PW_BURST);
}
static float powerIdle() { return PW_CARD + PW_PANEL * wallChain(); }
static float powerWhite() { return PW_WHITE[wall.kind] * wallChain(); }
static uint8_t powerCap() {                      // the brightest level this picture may have
  const float room = std::max(100.0f, plugMa * PW_USE - powerIdle()) * 255;
  const float need = powerWhite() * pwLoad;
  return room >= need * 255 ? 255 : (uint8_t)(room / need);
}
static void powerSet(uint8_t hw) {
  pwHw = hw; pwAt = millis();
  panel->setBrightness8(hw);
}
// The level for the brightness setting (applyBrightness): the same, or less if the picture on the panel is too bright for it.
uint8_t powerLevel(uint8_t want) {
  pwWant = pwHw = want; pwStale = true;          // (the color tables may be new too)
  if (powerOn()) {
    powerSum(~0ULL); pwHw = std::min(want, powerCap()); pwAt = millis(); pwRising = false;
    pwStale = true;                              // the next picture may be half drawn by now: all of it again
  }
  return pwHw;
}
// Before a picture goes on the panel (pushCanvas); changed = its new rows.
void powerPicture(uint64_t changed) {
  if (!powerOn()) return;
  powerSum(changed);
  if (wallLevel != pwHw) return;                 // a setup screen's own level
  const uint8_t to = std::min(pwWant, powerCap());
  if (to < pwHw) powerSet(to);
  if (to <= pwHw) { pwAt = millis(); pwRising = false; }
  pwJump = pwFresh && to > pwHw;                 // only once the old picture is gone (powerTick)
  pwFresh = false;
}
void powerNewItem() { pwFresh = true; }
void powerTick() {                               // from waitMs: back up, one step of the panel's on-time (2 levels) at a time
  if (pwHw >= pwWant || wallLevel != pwHw || !powerOn()) return;
  if (!pwJump && millis() - pwAt < (pwRising ? 60 : 1000)) return;
  const uint8_t to = std::min(pwWant, powerCap());
  if (to < pwHw + (pwRising ? 1 : 4) && to != pwWant) return;   // not worth starting for less than ~3%
  powerSet(pwJump ? to : (uint8_t)std::min<int>(to, pwHw + 2));
  pwRising = !pwJump; pwJump = false;
}
String powerJson() {                             // for /api/info
  if (!powerOn()) pwStale = true;                // not kept up to date without a limit
  powerSum(0);
  return String("{\"plug\":") + plugMa + ",\"draw\":" + (int)(powerIdle() + powerWhite() * wallLevel / 255 * pwAvg) +
         ",\"dim\":" + (pwWant ? pwHw * 100 / pwWant : 100) + ",\"on\":" + (powerOn() ? "true" : "false") + "}";
}
