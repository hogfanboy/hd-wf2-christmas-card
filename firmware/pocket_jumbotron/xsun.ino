// ---------- Sunrise and sunset: the buddy walks through the day ----------
// By day the picture is today's sky from sunrise to sunset with the sun on its path where it is now: the path behind it
// is gold, ahead white. By night it is the night from sunset to sunrise in the same way, with the moon as it looks tonight. On top the two times,
// each over its own end, at the bottom how long it still takes. The buddy walks past in front (wxwalk.ino, wwF.sun):
// out of the dark with its lantern, sunglasses on, a wave at the sun, and the lantern again after sunset. At night it
// is the other way round (asleep from 9 pm to 6 am), and the sun comes up in front of it at the end. One walk, no stops:
// about 4 seconds.
static const uint32_t ZS_UP = 0xFFDC46, ZS_DOWN = 0xFF8232;
static const int ZS_A = 16, ZS_B = 112;            // the columns of sunrise and sunset
static struct { bool night, waved; int16_t from, to; } zs;   // what is on: minutes after midnight, to may be tomorrow
static bool zsOk() { return wx.sunrise >= 0 && wx.sunset > wx.sunrise + 30 && wx.sunset - wx.sunrise < 1410; }   // (not near the poles)
static int zsNow() { int m = nowMin(); return zs.night && m < zs.from ? m + 1440 : m; }
static void zsSlots() {
  int now = nowMin();
  zs.waved = false;
  zs.night = now < wx.sunrise || now >= wx.sunset;
  zs.from = zs.night ? wx.sunset : wx.sunrise;
  zs.to = !zs.night ? wx.sunset : 1440 + (now >= wx.sunset && wx.sunrise2 >= 0 ? wx.sunrise2 : wx.sunrise);
  int k = wxKind(wx.code);
  wwF.n = 8;
  for (int h = 0; h < 8; h++) {
    wwF.day[h] = zs.night ? !h || h == 7 : h && h < 7;
    wwF.t[h] = wx.temp; wwF.kind[h] = wwF.day[h] && k > WX_PARTLY ? WX_CLOUD : WX_SUN;   // no sunglasses under clouds
    wwF.pop[h] = wwF.bar[h] = wwF.lvl[h] = 0;
  }
}
static void zsPlan() {
  int m = nowMin();
  if (zs.night && (m >= 21 * 60 || m < 6 * 60)) ww.sleep = 0x3E;          // (wakes up as the sun rises)
  if (!zs.night) ww.whistle = 0x7E;
}
static float zsAt() { return constrain((zsNow() - zs.from) / (float)(zs.to - zs.from), 0.f, 1.f); }   // how much of it is over, 0..1
static int zsX() { return ZS_A + lroundf(zsAt() * (ZS_B - ZS_A)); }
static int zsHigh(float u) { return 1 + lroundf(22 * sinf(PI * constrain(u, 0.f, 1.f))); }   // how high the path is, rows above the ground
static void zsWalk() {                             // one step of WW_WALK
  ww.h += WW_QSTEP / 16; ww.x = wwX(ww.h);
  if (ww.i < 8 && ww.h >= ww.i - 0.5f - (ww.i == 7 ? 0.9f : 0))   // (dressed for it as its nose gets there)
    { wwInto(); return; }
  if (!zs.night && !zs.waved && ww.x >= zsX() - 14 && ww.h > 1) { zs.waved = true; ww.wv = 1; }
  if (ww.x >= (zs.night ? 100 : 116)) wwPhase(WW_LEAVE);
}
static float zsRise() { return noBuddy ? 0 : constrain((ww.x - 82) / 30, 0.f, 1.f); }   // at the end of the night: how far the sun is up
// The moon as it looks tonight: the lit part's edge is half an ellipse.
static void zsMoon(int cx, int cy, float r) {
  float a = moonIcon(moonPhase(), wxLatNow) / 8.0f, k = cosf(2 * PI * a);
  for (int y = -7; y <= 7; y++) for (int x = -7; x <= 7; x++) if (x * x + y * y <= r * r) {
    float w = sqrtf(r * r - y * y);
    bool lit = a < 0.5f ? x > k * w : x < -k * w;
    bool spot = (x + 2) * (x + 2) + (y - 2) * (y - 2) < 4 || (x - 2) * (x - 2) + (y + 2) * (y + 2) < 2;
    wwDot(cx + x, cy + y, !lit ? 0x2A2A46 : spot ? 0xC8B98C : 0xFFF8DC);
  }
}
// The sky of the whole day (or night), every column in the colors of its own time, black past the evening's end.
static void zsSky() {
  const int sk = skOf(wxKind(wx.code));
  for (int x = 0; x < W; x++) {
    const int t = zs.from + (x - ZS_A) * (zs.to - zs.from) / (ZS_B - ZS_A);
    const int in = std::min(t - zs.from, zs.to - t), past = zs.night ? std::max(in, 6) : std::min(-in, 40);   // (dusk at both ends)
    uint32_t c[3];
    for (int q = 0; q < 3; q++) c[q] = !sk ? skEve(past, q) : mix(0, SK_DAY[sk][q], zs.night ? 0 : budClamp((40 - past) / 80.0f));
    skSky(x, x + 1, 21, WW_FLOOR, c, 0);
  }
}
static void zsScene() {
  const int now = zsX();
  zsSky();
  for (int i = 0; i < 18; i++) {                   // stars where it is dark
    int x = 2 + i * 7 + (i * 5) % 5, y = 21 + (i * 11) % 24; uint8_t v = 70 + sin8(ww.n * 3 + i * 51) * 7 / 10;
    if (zs.night && canvas[y][x][2] < 40) wwDot(x, y, v << 16 | v << 8 | v);
  }
  for (int i = 0; i <= ZS_B - ZS_A; i += 3)        // the path: gold behind, white ahead
    wwDot(ZS_A + i, WW_FLOOR - 1 - zsHigh(i / (float)(ZS_B - ZS_A)), ZS_A + i < now ? 0xFFA000 : 0xFFFFFF);
  for (int x = 0; x < W; x++) wwDot(x, WW_FLOOR - 1, 0x143C1E);   // the ground
  const int y = constrain(WW_FLOOR - 1 - zsHigh(zsAt()), 28, 45);
  if (zs.night) zsMoon(now, y, 6.4f); else wxMini(WX_SUN, now, y, ww.n);
  if (zs.night && zsRise() > 0) wxMini(WX_SUN, 119, 46 - (int)(18 * zsRise()), ww.n);   // the sun comes up for the buddy
}
static String zsClock(int m) { String s = hhmm(m % 1440); int sp = s.indexOf(' '); return sp > 0 ? s.substring(0, sp) : s; }   // the arrow says which half of the day
static int zsArrow(int x, bool up) {               // 7 LEDs wide, in the big numbers' height
  for (int r = 0; r < 4; r++) for (int d = -r; d <= r; d++) px(x + 3 + d, up ? 1 + r : 9 - r, up ? ZS_UP : ZS_DOWN);
  for (int r = 0; r < 5; r++) for (int d = -1; d <= 1; d++) px(x + 3 + d, up ? 5 + r : 1 + r, up ? ZS_UP : ZS_DOWN);
  return x + 9;
}
static String zsLong(int m) { return m < 60 ? String(m) + " MIN" : String(m / 60) + "H " + String(m % 60) + "M"; }
static void drawSunWalk(const ShowItem &, uint32_t, uint32_t ms) {
  wwPlay(ms);
  zsScene();
  wwBuddyScene();
  String a = zsClock(zs.from), b = zsClock(zs.to);
  setFont(9);
  printAt(a, zsArrow(0, !zs.night), pjf->cap, zs.night ? ZS_DOWN : ZS_UP);
  int x = W - textWidth(b);
  printAt(b, x, pjf->cap, zs.night ? ZS_UP : ZS_DOWN); zsArrow(x - 9, zs.night);
  int d = wx.sunset - wx.sunrise;
  wgSmall(zs.night ? String(MOON_NAME[moonPhase()]) : String(d / 60) + "H " + String(d % 60) + "M OF DAYLIGHT", 64, 12, zs.night ? 0xFFF8DC : 0x9AA4B4);
  String l = zs.night ? "SUNRISE IN " : "SUNSET IN ", t = zsLong(std::max(1, zs.to - zsNow()));
  int w = wsW(l + t), lw = wsW(l);
  wgSmall(l, 64 - w / 2 + lw / 2, 56, WG_LABEL); wgSmall(t, 64 - w / 2 + lw + 1 + wsW(t) / 2, 56, zs.night ? ZS_UP : ZS_DOWN);
}
// ---------- Trying it out ----------
// POST /api/buddy?k=50 the day, 51 the night, whatever the time is (buttons on the card's page /buddy): the sun comes up
// and goes down around the clock's real time. Only in memory, like wwDemo (wxwalk.ino).
static uint8_t zsDemo = 0;
static void zsDemoAsk(int k) { if (wwOn()) { zsDemo = k - 49; buttonAction = BTN_NEXT; } }   // ends what is on now
bool zsDemoPlay() {                                // loop(): true = it played one
  if (!zsDemo) return false;
  bool night = zsDemo == 2; zsDemo = 0;
  if (!timeValid()) return false;
  Weather *real = new (std::nothrow) Weather(wx);
  if (!real) return false;
  int m = nowMin();
  if (!wx.key.length()) wx.key = "F";
  if (!wx.ok) { wx.temp = wxF() ? 60 : 16; wx.code = 1; }
  if (!night) { wx.sunrise = std::max(0, m - 300); wx.sunset = std::min(1439, m + 180); }
  else if (m >= 720) { wx.sunset = m - 120; wx.sunrise = std::max(0, m - 840); }
  else { wx.sunrise = m + 180; wx.sunset = std::min(1439, m + 1140); }
  wx.sunrise2 = wx.sunrise;
  ShowItem it; it.type = 'w'; it.sec = 1; it.effect = FX_NONE;
  uint32_t frame = 0;
  SmallView sv;                                    // one P5: LED by LED
  effectInit(it); pjLabels = true;
  if (zsOk()) { wxMinMs = wwMs(1, false, 2); wxScreen(it, frame, smOn() ? swSunWalk : drawSunWalk); }
  wx = *real; delete real;
  return true;
}
