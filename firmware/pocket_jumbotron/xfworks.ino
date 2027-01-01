// ---------- Fireworks on special nights (July 4th and New Year's Eve) ----------
// From 9 PM (New Year's Eve until 12:30 AM): bursts in the dark of the clock and "now" screens, never closer than 2 LEDs
// to anything bright, so the time and temperature stay readable. On the hour (9, 10, 11 PM, and New Year's midnight) a
// short show breaks into the show once: the sky first, then the words over a little town. Nothing is stored: every burst
// is worked out from the clock, so it costs no memory. One 128x64 picture only (not one P5 or the big walls).
enum { FW_NONE, FW_JULY, FW_EVE, FW_NEWYEAR };     // which night; FW_NEWYEAR = the midnight that starts a year
static const int FW_FROM = 21;                     // the hour it starts
static int fwShown = -1;                           // day * 24 + hour of the last show
static uint8_t fwDemo = 0;                         // trying it out (/buddy): 1 July show, 2 midnight, 3 behind the screens
static uint32_t fwDemoUntil = 0;

static bool fwFits() { return !wallSmall() && !(HAS_FINE && wallFine()); }
static int fwNight(const struct tm &lt) {
  if (lt.tm_mon == 6 && lt.tm_mday == 4 && lt.tm_hour >= FW_FROM) return FW_JULY;
  if (lt.tm_mon == 11 && lt.tm_mday == 31 && lt.tm_hour >= FW_FROM) return FW_EVE;
  if (lt.tm_mon == 0 && lt.tm_mday == 1 && lt.tm_hour == 0 && lt.tm_min < 30) return FW_NEWYEAR;
  return FW_NONE;
}
static int fwTonight() {
  if (!timeValid()) return FW_NONE;
  time_t t = time(nullptr); struct tm lt; localtime_r(&t, &lt);
  return fwNight(lt);
}
// A show is due: the first minutes of an hour of a special night, once. (Night mode "Off" = dark, no show.)
static bool fwDue() {
  if (!timeValid() || !fwFits() || (nightNow && !nightLevel)) return false;
  time_t t = time(nullptr); struct tm lt; localtime_r(&t, &lt);
  const int night = fwNight(lt);
  return night && lt.tm_min < 2 && fwShown != lt.tm_yday * 24 + lt.tm_hour;
}
bool fwCut() { return fwArmed && fwDue(); }        // waitMs: end what is on, so midnight is on time

// ---- The sky ----
static const uint32_t FW_USA[6] = {0xFF1E1E, 0xFFF0DC, 0x285AFF, 0xFF1E1E, 0x285AFF, 0xFFAA1E};
static const uint32_t FW_PARTY[6] = {0xFFAA1E, 0x28DCFF, 0xFF32C8, 0x28FF5A, 0xAA3CFF, 0xFFF0DC};
static uint32_t fwKeep[H][4];                      // LEDs the fireworks leave alone
static uint32_t fwHash(uint32_t x) { x ^= x >> 16; x *= 0x7FEB352D; x ^= x >> 15; x *= 0x846CA68B; return x ^ (x >> 16); }

static void fwMask() {                             // everything bright in the picture, and 2 LEDs around it
  for (int y = 0; y < H; y++) {
    memset(fwKeep[y], 0, sizeof(fwKeep[y]));
    for (int x = 0; x < W; x++) {
      const uint8_t *p = canvas[y][x];
      if (p[0] > 70 || p[1] > 70 || p[2] > 70) fwKeep[y][x >> 5] |= 1u << (x & 31);
    }
  }
  for (int pass = 0; pass < 2; pass++) {
    uint32_t above[4] = {0, 0, 0, 0};
    for (int y = 0; y < H; y++) {
      uint32_t was[4];
      memcpy(was, fwKeep[y], sizeof(was));
      for (int i = 0; i < 4; i++)
        fwKeep[y][i] = was[i] | was[i] << 1 | was[i] >> 1 | (i ? was[i - 1] >> 31 : 0) | (i < 3 ? was[i + 1] << 31 : 0) |
                       above[i] | (y < H - 1 ? fwKeep[y + 1][i] : 0);
      memcpy(above, was, sizeof(above));
    }
  }
}
static void fwDot(int x, int y, uint32_t c, float v) {   // the brighter of what is there and this
  if ((unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H || (fwKeep[y][x >> 5] >> (x & 31) & 1)) return;
  uint8_t *p = canvas[y][x];
  for (int i = 0; i < 3; i++) p[i] = std::max<int>(p[i], (int)((c >> (16 - 8 * i) & 255) * v));
}
// Every burst that is in the air `ms` after the start. Returns how many flashes it left in `fl` (up to 4).
static int fwBursts(uint32_t ms, const FwSky &s, FwFlash *fl) {
  static const uint8_t XS[7] = {20, 104, 64, 36, 108, 16, 88};
  int flashes = 0;
  const int now = ms / s.every;
  for (int i = std::max(0, now - 6); i <= now + 3; i++) {
    const uint32_t h = fwHash(i + 1), h2 = fwHash(h);
    const int32_t t0 = i * s.every + (int32_t)(h % (s.every * 2 / 5 + 1)) - 1100;
    float d = (int32_t)(ms - t0) / 1000.0f;
    if (d < 0) continue;
    const int sx = XS[i % 7] + (int)(h >> 8) % 9 - 4, sy = s.yLo + (h >> 12) % s.ySpan;
    const uint32_t col = s.cols[i % 6], heart = s.cols[(i + 2) % 6];
    if (d < 0.7f) {                                // the rocket climbs
      for (int j = 0; j < 6; j++) {
        const float q = std::max(0.0f, d / 0.7f - j * 0.04f), y = H - (H - sy) * (1 - (1 - q) * (1 - q));
        fwDot(sx, lroundf(y), j < 2 ? 0xFFF0C8 : 0xFF821E, 1 - j * 0.15f);
      }
      continue;
    }
    d -= 0.7f;
    if (d > 1.7f) continue;
    const float fade = std::min(1.0f, (1.7f - d) / 0.8f);
    if (d < 0.45f && flashes < 4) fl[flashes++] = {1 - d / 0.45f, sx, sy, col};
    const float R = s.rLo + (h2 % (s.rSpan * 10)) / 10.0f, out = R * (1 - expf(-3.4f * d)), sink = 2.6f * d * d;
    const float tail = std::max(2.0f, out * (0.55f - 0.2f * d)), turn = (h2 >> 16) % 628 / 100.0f;
    const int rays = 14 + (h2 >> 8) % 5;
    for (int ring = 0; ring < 2; ring++) {         // the ball, and a second color inside
      const int n = ring ? 8 : rays;
      const float part = ring ? 0.48f : 1.0f;
      for (int a = 0; a < n; a++) {
        const float ang = turn + (a + 0.5f * ring) * 2 * PI / n, ca = cosf(ang), sa = sinf(ang);
        for (float k = 0; k < tail * part; k += 0.6f) {   // each ray from its white tip back towards the middle
          const float q = std::max(0.0f, out * part - k), fall = q / std::max(out, 1.0f);
          float v = fade * (1 - 0.75f * k / (tail * part));
          if (d > 1.05f && k < 0.6f && sinf(ang * 9 + d * 40) <= 0) v *= 0.2f;   // crackles at the end
          fwDot(lroundf(sx + ca * q), lroundf(sy + sa * q + sink * fall * fall), k < 0.6f && d < 0.7f ? 0xFFFFFF : ring ? heart : col, v);
        }
      }
    }
    if (d < 0.12f) for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) fwDot(sx + x * (y ? 1 : 2), sy + y * 2, 0xFFFFFF, 1);
  }
  for (int i = 0; i < flashes; i++) {              // a new burst lights the sky around it
    const FwFlash &f = fl[i];
    for (int y = std::max(0, f.y - 30); y < std::min(H, f.y + 30); y++)
      for (int x = std::max(0, f.x - 30); x < std::min(W, f.x + 30); x++) {
        const float near = 1 - sqrtf((x - f.x) * (x - f.x) + (y - f.y) * (y - f.y)) / 30;
        if (near > 0.2f) fwDot(x, y, f.c, near * near * f.f * 0.16f);
      }
  }
  return flashes;
}
static void fwTown(const FwFlash *fl, int n) {     // dark roofs along the bottom, their tops lit by the bursts
  int roof[3] = {24, 30, 62};
  for (int i = 0; i < n; i++) for (int k = 0; k < 3; k++) roof[k] = std::max(roof[k], (int)((fl[i].c >> (16 - 8 * k) & 255) * fl[i].f * 0.45f));
  uint32_t h = 5;
  for (int x0 = 0; x0 < W;) {
    h = fwHash(h);
    const int w = 6 + h % 7, top = H - (5 + (h >> 8) % 9);
    for (int y = top; y < H; y++) for (int x = x0; x < std::min(W, x0 + w); x++) {
      const bool gap = x == x0 + w - 1, win = (y - top) % 3 == 0 && y > top && y < H - 1 && x >= x0 + 2 && x < x0 + w - 2 && (x - x0) % 3 == 2 && fwHash(x * 97 + y) % 10 < 3;
      px(x, y, gap ? 0 : win ? 0xFFAA32 : y == top ? (uint32_t)(roof[0] << 16 | roof[1] << 8 | roof[2]) : 0x080A16);
    }
    x0 += w;
  }
}
// Behind a screen that is drawn already (the clock, the big clocks, "now"): just before pushCanvas.
static void fwBehind() {
  const bool demo = fwDemoUntil && (int32_t)(millis() - fwDemoUntil) < 0;
  const int night = demo ? FW_JULY : fwTonight();
  if (!night || !fwFits()) return;
  static const FwSky USA = {750, FW_USA, 13, 15, 17, 7}, PARTY = {750, FW_PARTY, 13, 15, 17, 7};
  fwMask();
  FwFlash fl[4];
  fwBursts(millis(), night == FW_JULY ? USA : PARTY, fl);
}
// ---- The short show ----
static void fwWords(const char *s, uint8_t font, int top, int h, uint32_t c) {
  setFont(font);
  printAt(s, (W - textWidth(s)) / 2, textBaseline(font, top, h), c);
}
static void fwShow(int night, int year) {
  const FwSky sky = {420, night == FW_JULY ? FW_USA : FW_PARTY, 16, 17, 20, 7};
  const uint32_t total = night == FW_NEWYEAR ? 25000 : 12000, start = millis();
  char y[8]; snprintf(y, sizeof(y), "%d", year);
  pjLabels = true; shownValid = false; pushDither = true;
  for (uint32_t t0; (t0 = millis()) - start < total;) {
    const uint32_t ms = t0 - start;
    const bool words = ms >= 3600;
    memset(canvas, 0, CANVAS_BYTES);
    if (words) {
      if (night == FW_JULY) { fwWords("HAPPY 4TH", 10, 3, 22, 0xFFFFFF); fwWords("OF JULY", 9, 27, 16, th().main); }
      else if (night == FW_EVE) { fwWords("NEW YEAR'S", 10, 3, 22, 0xFFFFFF); fwWords("EVE", 9, 27, 16, th().main); }
      else { fwWords("HAPPY NEW YEAR", 8, 3, 12, 0xFFFFFF); fwWords(y, 12, 18, 30, th().main); }
    }
    fwMask();
    FwFlash fl[4];
    const int n = fwBursts(ms, sky, fl);
    fwTown(fl, n);
    pushCanvas();
    if (waitFrame(t0, 40)) break;
  }
  pushDither = false;
}
bool fwPlay() {                                    // loop(): true = it played one
  const uint8_t demo = fwDemo;
  int night, year = 2027;
  if (demo == 1 || demo == 2) { fwDemo = 0; night = demo == 1 ? FW_JULY : FW_NEWYEAR; }
  else {
    if (!fwDue()) return false;
    time_t t = time(nullptr); struct tm lt; localtime_r(&t, &lt);
    night = fwNight(lt);
    fwShown = lt.tm_yday * 24 + lt.tm_hour;
  }
  if (!fwFits()) return false;
  if (timeValid()) { time_t t = time(nullptr); struct tm lt; localtime_r(&t, &lt); year = lt.tm_year + 1900 + (demo == 2 && lt.tm_mon); }
  fwShow(night, year);
  return true;
}
static void fwDemoAsk(int k) {                     // POST /api/buddy?k=130 July 4th show, 131 midnight, 132 behind the screens (2 min)
  if (k == 132) fwDemoUntil = millis() + 120000;
  else fwDemo = k - 129;
  buttonAction = BTN_NEXT;                         // ends what is on now
}
