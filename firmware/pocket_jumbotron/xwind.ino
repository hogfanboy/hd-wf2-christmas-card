// ---------- Wind, and humidity: two still screens with the walking buddy ----------
// Wind: the speed in big numbers, a word for it, an arrow flying the way the wind blows, gusts and direction below.
// Between them pines, grass and leaves (rain or snow when it falls) move as hard as it really blows, east or west like
// outside, and the buddy walks through it: whistling when it is calm, flying a kite in a breeze, leaning into a strong wind that blows
// its hat off. A gust bends everything and lights up the gust number.
// Humidity: the number and how it feels, over a scale from dry to humid. The buddy walks along the scale and stops at
// today's spot, there until the screen ends. Dry: a tumbleweed rolls by and it hops over; comfortable: it waves; sticky: it sweats
// in front of a fan; damp: a frog hops in its puddle beside it.
// The art and clothes are those of the 12 hours (wxwalk.ino). Everything is worked out from the time, nothing is kept.
static bool wnOn() { return wwOn(); }             // one P5: the same two screens in xwsmall.ino
static const uint32_t WN_MS = 4000;                // one walk (WW_QX out at the right, 1.24 LEDs a step), for a quick look
static uint32_t wnMs(const ShowItem &it) { return wwWalks(it.sec, WN_MS) * WN_MS; }   // whole walks
static float wnMph(float v) { return isnan(v) ? 0 : wxF() ? v : v * 0.621f; }
static String wnNum(float v) { return isnan(v) ? String("-") : String((int)lroundf(v)); }
static int wnSmall(const String &s, int x, uint32_t c, bool right) {   // small letters on the bottom row from x, or ending there
  int w = wsW(s); wgSmall(s, right ? x - w + w / 2 + 1 : x + w / 2, 56, c); return w;
}
// The big number on the left with its unit, and a word for it below the unit.
static void wnHead(const String &n, const char *unit, const char *word, uint32_t c) {
  setFont(11);
  int x = printAt(n, 1, 1 + pjf->cap, th().main) + 1;
  label(unit, x, 1, th().dim);
  setFont(9);
  printAt(word, x, 14 + pjf->cap, c);
}
static int wnKind() { return wgKind(wx.code, wx.temp, wx.code > 48 ? 100 : 0); }   // what the sky does now
static void wnDress(uint32_t ms, float x, int phase) {   // the buddy's state for wwBuddyDraw: today's clothes, now
  float t = wxF() ? wx.temp : wx.temp * 1.8f + 32;
  int k = wnKind();
  memset(&ww, 0, sizeof(ww));
  wwF.soon = wwF.sun = wwF.air = false;
  ww.n = ms / 40; ww.zap = 30; ww.best = -1; ww.phase = phase; ww.x = x;
  ww.sky = k == WX_STORM ? WX_RAIN : k; ww.light = wx.day ? 1 : 0.88f;
  if (noBuddy) return;                             // (nothing to wear, so nothing blows away)
  bool wet = k == WX_RAIN || k == WX_STORM;
  ww.val[WC_SCARF] = t <= 45; ww.val[WC_UMB] = wet; ww.val[WC_HAT] = k == WX_SNOW;
  ww.val[WC_MUFFS] = t <= 32 && k != WX_SNOW; ww.val[WC_BAND] = t >= 85 && !wet;
  ww.val[WC_SHADES] = wx.day && k == WX_SUN ? 2 : 0;
}
static void wnBuddy(int up) {
  int x = lroundf(ww.x) - 10, y = WW_FLOOR - 21 - up;
  for (wwPass = 0; wwPass < 2; wwPass++) wwBuddyDraw(x, y);
}

// ---------- Wind ----------
static const char *wnWord(float m, uint32_t *c) {
  static const uint8_t TO[] = {3, 13, 20, 30, 40, 255};
  static const char *const S[] = {"CALM", "LIGHT", "BREEZY", "WINDY", "STRONG", "GALE"};
  static const uint32_t C[] = {0x64DC78, 0x64DC78, 0x5AC8FF, 0xFFD23C, 0xFF8232, 0xFF3C3C};
  int i = 0; while (m >= TO[i]) i++;
  *c = C[i]; return S[i];
}
static void wnArrow(float deg) {                   // a dial, north marked, with an arrow flying where the wind goes
  const int cx = 114, cy = 13; float a = (deg + 180) * PI / 180, s = sinf(a), c = -cosf(a);
  for (int y = -13; y <= 13; y++) for (int x = -13; x <= 13; x++) {
    int r = x * x + y * y;
    if (r >= 143 && r < 170) px(cx + x, cy + y, y < -10 && abs(x) < 2 ? 0xFF5046 : (!x || !y) ? 0xC8D2E6 : 0x3C5078);
    float u = x * s + y * c, v = fabsf(y * s - x * c);
    if ((u > 0 && u < 9.5f && v < (9.5f - u) * 0.62f) || (u <= 0 && u > -9 && v < 1.3f)) px(cx + x, cy + y, u > 0 ? 0xFFE15A : 0xFFB428);
  }
}
static void wnPine(int x, int h, float bend, bool snow) {   // three layers of branches; the higher, the further it bends
  for (int r = 0; r < h; r++) {
    float up = (h - r) / (float)h; int dx = lroundf(bend * up * up), w = r > h - 4 ? 1 : 1 + r % (h / 3) * 2 / 3 + r / 5;
    for (int i = -w; i <= w; i++) wwDot(x + i + dx, WW_FLOOR - h + r, r > h - 4 ? 0x6E4623 : snow && r % (h / 3) < 2 ? 0xDCE6FF : i < 0 ? 0x2D965A : 0x14643C);
  }
}
// How it blows at this moment, for both sizes (xwsmall.ino). A gust every WN_MS, in the middle of the walk: g = how far it is up, blown = how far
// the air has moved.
static struct { float wind, gust, feel, g, blown, now, bend; int dir; bool rain, strong, kite; } wnd;
static void wnBlow(float t) {
  const float wind = wnMph(wx.wind), gust = std::max(wind, wnMph(wx.gust)), feel = std::max(wind, gust * 0.7f);
  const int dir = wx.windDir > 0 && wx.windDir < 180 ? -1 : 1;   // from the east it blows to the left
  float q = std::max(0.f, fmodf(t + 1, 4) - 2), g = gust > wind + 4 ? sinf(PI * q / 2) * sinf(PI * q / 2) : 0;
  wnd.blown = wind * t + (gust - wind) * (floorf((t + 1) / 4) + q / 2 - sinf(PI * q) / (2 * PI));
  wnd.now = wind + (gust - wind) * g;
  wnd.wind = wind; wnd.gust = gust; wnd.feel = feel; wnd.g = g; wnd.dir = dir;
  wnd.rain = wwIsWet(wnKind()); wnd.strong = feel >= 20; wnd.kite = !noBuddy && feel >= 8 && !wnd.strong && !wnd.rain;
  wnd.bend = dir * (std::min(wnd.now, 45.f) * 0.2f + std::min(1.5f, wnd.now * 0.08f) * sinf(t * 5));
}
static void drawWind(const ShowItem &, uint32_t, uint32_t ms0) {
  const uint32_t P = WN_MS, ms = ms0 % P;
  const float t = ms0 / 1000.0f;
  wnBlow(t);
  const float feel = wnd.feel, g = wnd.g, blown = wnd.blown, now = wnd.now, bend = wnd.bend;
  const int dir = wnd.dir; const bool rain = wnd.rain, strong = wnd.strong, kite = wnd.kite;
  // the walk: a gust from ahead pushes it back for a moment, one from behind along
  float u = ms / (float)P;
  wnDress(ms0, WW_QX + (146 - WW_QX) * u + dir * g * (strong ? 7 : 2), WW_WALK);
  const bool snow = ww.sky == WX_SNOW;
  uint32_t sc[3];
  if (skNow(wnKind(), sc)) skSky(0, W, 26, WW_FLOOR, sc, 4);
  for (int x = 0; x < W; x++) {                    // grass
    wwDot(x, WW_FLOOR - 1, snow ? 0xDCE6FF : 0x286E32);
    if (x % 4 == 1) for (int i = 1; i < 4 + x % 3; i++) wwDot(x + lroundf(bend * i * i * 0.05f), WW_FLOOR - 1 - i, snow ? 0x8296BE : 0x3CA046);
  }
  wnPine(17, 25, bend, snow); wnPine(71, 19, bend, snow); wnPine(107, 26, bend, snow);
  if (feel >= 3) for (int i = 0; i < 4; i++) {     // gusts drawn the way everybody draws them: a line that ends in a curl
    static const int8_t CX[] = {1, 2, 3, 4, 4, 4, 3, 2, 1, 1, 2}, CY[] = {0, 0, 0, -1, -2, -3, -4, -4, -3, -2, -2};
    int len = 9 + std::min<int>(22, now * 0.7f), span = W + 60, y = 31 + i * 6, up = i == 3 ? 1 : i % 2 ? -1 : 1;   // (up: which way it curls)
    int x = (int)fmodf(blown * (1.6f + i % 3 * 0.4f) + i * 53, span) - 30;
    for (int k = 0; k < len; k++) { int X = x - k; budPx(dir > 0 ? X : W - 1 - X, y, 0xFFFFFF, 0.9f * (1 - k / (float)len)); }
    for (int k = 0; k < 11; k++) { int X = x + CX[k]; budPx(dir > 0 ? X : W - 1 - X, y + up * CY[k], 0xFFFFFF, 0.9f); }
  }
  if (rain) for (int i = 0; i < 40; i++) {         // rain or snow comes in at a slant
    int y = (int)fmodf(t * (snow ? 9 : 34) + i * 7.3f, 28), X = (int)fmodf(blown * (snow ? 1.2f : 0.5f) + dir * y * 0.3f + i * 37 + 512, W);
    if (dir < 0) X = W - 1 - X;
    wwDot(X, 27 + y, snow ? 0xFFFFFF : 0x82C8FF); if (!snow) wwDot(X - (now > 12 ? dir : 0), 26 + y, 0x2A64D2);
  }
  // in a strong wind the umbrella, or on cold days the hat, is only held until halfway: then it flies off
  const bool umb = ww.val[WC_UMB] > 0, loose = strong && (umb || ww.val[WC_SCARF] > 0);
  const float fly = loose ? ((int)ms - (int)(P * 0.45f)) / 1000.0f : -1;
  if (loose) { ww.val[WC_UMB] = umb && fly < 0; ww.val[WC_HAT] = !umb && fly < 0; ww.val[WC_MUFFS] = 0; }
  if (strong) wwLean = dir < 0 ? 2 + lroundf(2 * g) : -1 - lroundf(2 * g);   // into the wind, or leaning back on it
  wwBlown = feel >= 8 ? dir : 0;
  if (feel < 3 && !rain) ww.whistle = 0xFFFF;
  int bx = lroundf(ww.x);
  wnBuddy(0);
  if (wwBlown && ww.val[WC_SCARF] > 0.5f) for (int i = 0; i < 9 + std::min(5, (int)now / 8); i++) {   // the scarf's end flies
    int y = WW_FLOOR - 8 - i / 5 + lroundf(1.3f * sinf(i * 0.7f - t * 14)), x = bx + dir * (7 + i) + wwLean / 2;
    for (int k = 0; k < 3; k++) wwDot(x, y + k, i % 5 > 2 ? 0xE6FFFA : k < 2 ? 0x28C8BE : 0x147D82);
  }
  if (fly >= 0) { int x = bx - 10 + lroundf(dir * fly * 45), y = WW_FLOOR - 21 - lroundf(10 * sinf(std::min(3.f, fly * 2.2f))); for (wwPass = 0; wwPass < 2; wwPass++) wwPiece(umb ? BS_WALK_UMB : BS_WALK_HAT, x, y); }
  wwLean = wwBlown = 0;
  if (kite) {                                      // the string from its hand, the kite downwind, tugging
    float kx = bx + dir * (29 + 3 * sinf(t * 1.9f) + 3 * g), ky = 34 - 4 * g + 2.5f * sinf(t * 2.7f), hx = bx + dir * 8;
    for (int i = 0; i <= 20; i++) { float f = i / 20.0f; wwDot(lroundf(hx + (kx - hx) * f), lroundf(43 + (ky - 43) * f + 4 * f * (1 - f)), 0xB4B4C8); }
    for (int y = -8; y <= 8; y++) for (int x = -8; x <= 8; x++) {
      float a = (x * dir - y) * 0.7f, b = (x * dir + y) * 0.7f;   // along the kite, across it
      if (fabsf(a - 1) / 8.5f + fabsf(b) / 6 < 1) px(lroundf(kx) + x, lroundf(ky) + y, (a > 1) == (b > 0) ? 0xFF3C3C : 0xFFD228);
    }
    for (int i = 0; i < 9; i++) { int x = lroundf(kx - dir * (4 + i * 0.6f)), y = lroundf(ky + 6.5f + i); wwDot(x + lroundf(1.6f * sinf(i * 0.9f - t * 9)), y, i % 3 ? 0x78B4FF : 0xFFFFFF); }
  }
  if (feel >= 8 && !rain) for (int i = 0; i < (strong ? 9 : 3); i++) {   // leaves tumble by
    int X = (int)fmodf(blown * (1.1f + i % 4 * 0.2f) + i * 41, W + 20) - 10, y = 30 + (i * 11) % 20 + lroundf(3 * sinf(t * 4 + i * 2));
    if (dir < 0) X = W - 1 - X;
    uint32_t c = i % 3 == 0 ? 0xFF6414 : i % 3 == 1 ? 0xFFB428 : 0x96C83C;
    bool flat = (ww.n / 3 + i) & 1; wwDot(X, y, c); wwDot(X + 1, y, c); if (flat) wwDot(X + 2, y - 1, c); else { wwDot(X, y - 1, c); wwDot(X + 1, y + 1, c); }
  }
  uint32_t c; const char *w = wnWord(feel, &c);
  wnHead(wnNum(wx.wind), wxF() ? "WIND MPH" : "WIND KMH", w, c);
  if (wx.windDir >= 0 && !isnan(wx.wind)) {
    wnArrow(wx.windDir + (3 + 9 * g) * sinf(t * 7) * std::min(1.f, now / 15));
    wnSmall(String("FROM ") + WIND_DIR[((wx.windDir + 22) / 45) % 8], W - 2, WG_LABEL, true);
  }
  wnSmall("GUSTS " + wnNum(wx.gust), 1, mix(0xFFB428, 0xFFFFFF, g), false);
}

// ---------- Humidity ----------
// How the air feels: sticky and muggy go by the dew point, dry and damp by the humidity.
enum { WH_DRY, WH_COMFY, WH_DAMP, WH_STICKY, WH_MUGGY };
static int whFeel() {
  float d = isnan(wx.dew) ? 0 : wxF() ? wx.dew : wx.dew * 1.8f + 32;
  return d >= 70 ? WH_MUGGY : d >= 62 ? WH_STICKY : wx.hum >= 80 ? WH_DAMP : wx.hum < 32 ? WH_DRY : WH_COMFY;
}
static uint32_t whColor(float v) { return v < 0.5f ? mix(0xFF9632, 0x46D25A, std::max(0.f, v * 4 - 1)) : mix(0x46D25A, 0x2D82FF, v * 2 - 1); }   // tan, green, blue
// Seconds on its spot, which it reaches at in; on a longer screen what happens there (a wave, the tumbleweed) comes again every WN_MS.
static float whHere(float t, float in) { return fmodf(t, WN_MS / 1000.0f) - in; }
// Who keeps the buddy company: a frog when it is damp (or warm and raining), a fan when it is sticky.
static bool whWarm() { return wx.temp > (wxF() ? 33 : 0.5f); }
static bool whFrogDay(int f) { return !noBuddy && whWarm() && (f == WH_DAMP || (f >= WH_STICKY && ww.val[WC_UMB] > 0)); }
static float whHop(float t) { float q = fmodf(t + 0.4f, 2); return q < 0.5f ? sinf(PI * q * 2) : 0; }   // up and back, every 2 s
static float whLand(float t) { float q = fmodf(t + 0.4f, 2) - 0.5f; return q > 0 && q < 0.36f ? q * 25 : -1; }   // steps since it landed
static void whFrog(int cx, float t) {              // in its puddle; it blinks and its throat goes
  static const char A[] = "..www.....www.." ".wwkww...wwkww." ".gwwwg...gwwwg." ".ggggggggggggg." "gGGgggggggggggg" "gggkgggggggkggg" "ggggkkkkkkkgggg"
                          ".ggyyyyyyyyygg." "ggdyyyyyyyyydgg" "ggdgyyyyyyygdgg" "gggdgyyyyygdggg" ".ggg.gg.gg.ggg.";
  const bool shut = fmodf(t, 2.6f) < 0.16f, puff = sinf(t * 6) > 0; const int up = lroundf(10 * whHop(t));
  for (int x = -15; x <= 15; x++) for (int y = 0; y < 3; y++) if (abs(x) <= (y == 1 ? 15 : 12)) wwDot(cx + x, WW_FLOOR - 3 + y, !y ? 0xAADCFF : (x + (int)(t * 8) + y * 3) % 7 == 0 ? 0x96D2FF : 0x2878DC);
  for (wwPass = 0; wwPass < 2; wwPass++) for (int i = 0; i < 15 * 12; i++) {
    int x = i % 15, y = i / 15; char c = A[i]; if (c == '.') continue;
    if (shut && y < 3) c = y == 1 ? 'k' : 'g';
    if (puff && y == 7) c = 'y';
    wwPut(cx - 7 + x, WW_FLOOR - 14 + y - up, c == 'w' ? 0xFFFFFF : c == 'k' ? 0x061E0A : c == 'G' ? 0xA0F078 : c == 'd' ? 0x148232 : c == 'y' ? 0xE6F0A0 : 0x3CC846, false, 1);
  }
  const float z = whLand(t);                       // splash
  if (z >= 0) for (int k = 0; k < 8; k++) {
    float d = 9 + k / 2 + z * (0.5f + k / 2 * 0.2f), u = z * (2.8f - k / 2 * 0.3f) - z * z * 0.33f; int X = lroundf(cx + (k & 1 ? d : -d)), y = WW_FLOOR - 2 - (int)u;
    if (u >= 0) { wwDot(X, y, 0xFFFFFF); wwDot(X, y + 1, 0x82C8FF); }
  }
}
static void whFan(int cx, int r, float t, int to) {   // a fan on its foot, r = its size; to = the way it blows
  const int cy = (r > 5 ? WW_FLOOR : 26) - 5 - r; const float a = t * 9;
  auto dot = [&](int x, int y, uint32_t c) { wwPut(cx + x, cy + y, c, false, 1); };
  for (wwPass = 0; wwPass < 2; wwPass++) {
    for (int y = r; y < r + 4; y++) for (int x = -(r > 5); x <= (r > 5); x++) dot(x, y, x < 0 ? 0xF0F5FF : 0x9BA5B9);
    for (int x = -r + 2; x <= r - 2; x++) dot(x, r + 4, 0xC8D2E6);
    for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) {
      const float d = sqrtf(x * x + y * y); if (d > r + 0.4f) continue;
      const float s = fmodf(atan2f(y, x) - a + d * 0.12f + 100 * PI, 2 * PI / 3);   // three blades
      dot(x, y, d > r - 0.6f ? 0xDCE6FF : d < 1.5f ? 0xFFDC46 : s < 1.15f ? (s < 0.4f ? 0x8CDCFF : 0x1E96F0) : 0x0A1E3C);
    }
  }
  for (int i = 0; i < 3; i++) {                    // the breeze
    int q = (int)(t * 14 + i * 3) % 9, x = cx + to * (r + 2 + q * r / 8), y = cy + (i - 1) * r / 2;
    for (int k = 0; k < (r > 5 ? 3 : 2); k++) wwDot(x + to * k, y, 0xAADCFF);
  }
}
static void drawHumidity(const ShowItem &, uint32_t, uint32_t ms0) {
  static const char *const WORD[] = {"DRY", "COMFY", "DAMP", "STICKY", "MUGGY"};
  const float hum = isnan(wx.hum) ? 50 : wx.hum, spot = constrain(hum * W / 100, 14.f, 114.f), t = ms0 / 1000.0f;
  const int f = whFeel(); const uint32_t c = whColor(hum / 100);
  // a few steps to its spot, and there it stays: no time for more
  const float from = std::max(10.f, spot - 36);
  const float go = from + t * 27.5f, here = whHere(t, (spot - from) / 27.5f);
  const bool in = go < spot;
  bool tired = f >= WH_STICKY && !noBuddy;
  wnDress(ms0, in ? go : spot, in ? WW_WALK : WW_START);
  if (f == WH_COMFY && !in && here >= 0 && here < 1.4f) ww.wv = 1 + (int)(here * 25);
  if (tired) { ww.val[WC_BAND] = !ww.val[WC_UMB]; ww.val[WC_SHADES] = 0; }
  int lit = lroundf(hum * 32 / 100);
  for (int i = 0; i < 32; i++) {                   // the scale: bars from dry to humid, up to today's lit
    int h = 3 + i * 10 / 31; uint32_t b = whColor(i / 31.0f);
    for (int y = WW_FLOOR - h; y < WW_FLOOR; y++) for (int k = 0; k < 3; k++) px(i * 4 + k, y, i < lit ? b : mix(0, b, 0.2f));
  }
  const int by = spot > 60 ? -1 : 1;               // on which side of it there is room
  if (whFrogDay(f)) whFrog(spot + by * 30, t); else if (tired) whFan(spot + by * 32, 9, t, -by);
  // the tumbleweed comes from the right, passing its spot after 1.2 s there
  float weed = spot - (here - 1.2f) * 34, up = f == WH_DRY && !in ? 1 - (here - 1.2f) * (here - 1.2f) / 0.17f : 0;
  if (up > 0) ww.hop = 20;
  wnBuddy(up > 0 ? lroundf(12 * up) : 0);
  if (f == WH_DRY && !noBuddy) for (int y = -5; y <= 5; y++) for (int X = -5; X <= 5; X++) {
    int r = X * X + y * y; if (r > 29) continue;
    float a = -t * 7, p = X * cosf(a) - y * sinf(a), q = X * sinf(a) + y * cosf(a);
    if (r > 19 || fabsf(p) < 0.6f || fabsf(q - 2) < 0.6f || fabsf(p + q + 2) < 0.8f) wwDot(lroundf(weed) + X, WW_FLOOR - 6 + y - abs((int)(3 * sinf(t * 6))), r > 19 ? 0xC88C46 : 0x8C5A28);
  }
  if (tired && !in) for (int i = 0; i < 2; i++) {  // sweat
    float q = fmodf(t * 0.8f + i * 0.5f, 1); int X = lroundf(ww.x) + (i ? 12 : -13), y = WW_FLOOR - 17 + (int)(13 * q * q);
    for (int k = 0; k < 4; k++) wwDot(X + (k & 1), y + k / 2, k ? 0x46A0FF : 0xE6F5FF);
    wwDot(X, y - 1, 0x46A0FF);
  }
  wnHead(wnNum(wx.hum) + "%", "HUMIDITY", WORD[f], c);
  wnSmall("DEW POINT " + wnNum(wx.dew), 1, WG_LABEL, false);
  if (wx.day && !isnan(wx.uv) && wx.uv >= 0.5f) wnSmall("UV " + wnNum(wx.uv), W - 2, uvColor(wx.uv), true);
}
// ---------- Trying them out: made-up weather ----------
// POST /api/buddy?k=41 a breezy day, 42 strong cold wind from the east, 43 strong wind with rain, 44 dry, 45 comfortable,
// 46 muggy, 47 damp, 40 = all seven in a row (buttons on the card's page /buddy). Only in memory, like wwDemo (wxwalk.ino).
static uint8_t wnDemo = 0;                         // waiting to play, one bit each
static void wnDemoAsk(int k) {
  if (!wnOn()) return;
  wnDemo = k == 40 ? 127 : 1 << (k - 41); buttonAction = BTN_NEXT;   // ends what is on now
}
bool wnDemoPlay() {                                // loop(): true = it played one
  if (!wnDemo) return false;
  static const struct { int8_t temp; uint8_t code, wind, gust; int16_t dir; uint8_t hum, dew, uv; } D[] = {
    {24, 3, 14, 27, 315, 45, 6, 1}, {34, 2, 26, 41, 90, 50, 17, 1}, {58, 63, 24, 38, 270, 90, 55, 1},
    {70, 1, 5, 9, 200, 18, 24, 5}, {68, 1, 5, 9, 200, 48, 48, 5}, {86, 2, 5, 9, 200, 82, 79, 8}, {52, 3, 5, 9, 200, 88, 48, 1}};
  int d = 0; while (!(wnDemo >> d & 1)) d++;
  wnDemo &= ~(1 << d);
  Weather *real = new (std::nothrow) Weather(wx);
  if (!real) return false;
  bool f = wx.key.length() ? wxF() : true;
  if (!wx.key.length()) wx.key = "F";
  auto deg = [&](int t) { return f ? (float)t : roundf((t - 32) / 1.8f); };
  float mph = f ? 1 : 1.61f;
  wx.temp = deg(D[d].temp); wx.dew = deg(D[d].dew); wx.code = D[d].code; wx.day = true;
  wx.wind = D[d].wind * mph; wx.gust = D[d].gust * mph; wx.windDir = D[d].dir; wx.hum = D[d].hum; wx.uv = D[d].uv;
  ShowItem it; it.type = 'w'; it.sec = 1; it.effect = FX_NONE; it.font = 12;
  uint32_t frame = 0;
  SmallView sv;                                    // one P5: LED by LED
  effectInit(it); pjLabels = true;
  wxMinMs = wnMs(it);
  if (wxScreen(it, frame, d < 3 ? (smOn() ? swWind : drawWind) : smOn() ? swHumidity : drawHumidity) && buttonAction != BTN_NEXT) wnDemo = 0;   // the button or the phone: enough
  wx = *real; delete real;
  return true;
}
