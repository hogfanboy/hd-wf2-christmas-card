// ---------- One P5 panel (64x32 LEDs): the buddy's other weather screens ----------
// Rain or snow on the way, wind, humidity, air quality, sunrise and sunset: the same screens as xrain, xwind, xair and
// xsun.ino on the big panel, with their rules and steps (positions there are for 128 columns, here half), drawn by hand
// for this size with the small buddy (xsmallwalk.ino). Rows: the headline 0-6 (a big number to 10), the scene 8-25, tiny
// letters 27-31; what doesn't fit there takes turns.
static int swTinyW(const String &s) { int w = -1; for (unsigned i = 0; i < s.length(); i++) w += smTinyChar(s[i], 0, 0, 0, false); return w; }
static int swTiny(const String &s, int x, uint32_t c) { for (unsigned i = 0; i < s.length(); i++) x += smTinyChar(s[i], x, 27, c, true); return x; }
static void swTinyR(const String &s, uint32_t c) { swTiny(s, 64 - swTinyW(s), c); }   // at the right end
static void swTwice(const SmArt &a, int x, int y) { for (wwPass = 0; wwPass < 2; wwPass++) swArt(a, x, y); }   // with its black edge

// ---------- Rain or snow on the way ----------
static void swRainClouds(int a, int b) {           // over their own quarters (columns a to b), swaying a little
  static const uint8_t ID[] = {0, 1, 0, 2};
  int n = std::max(1, (b - a + 3) / 11); float t = ww.n * 0.04f, step = (b - a) / (float)n;
  auto one = [&](int id, float mid, int y, float sway, float dim) {
    int x = lroundf(mid - SW_CLOUD[id].w / 2.0f + sway);
    if (a > 0) x = std::max(x, a - 1);
    if (b < 64) x = std::min(x, b + 1 - SW_CLOUD[id].w);
    swCloud(id, x, y, dim, 0, 64);
  };
  for (int i = 0; i + 1 < n; i++) one(1, a + step * (i + 1), 8, sinf(t * 0.4f + i * 2 + 1), 0.4f);
  for (int i = 0; i < n; i++) one(ID[(i + a) % 4], a + step * (i + 0.5f), 9 + i % 2, sinf(t * 0.6f + i * 1.7f), 1);
}
static void swRainbow() {                          // like wsRainbow
  static const uint32_t C[] = {0xFF1E28, 0xFF8200, 0xFFE100, 0x1EDC3C, 0x1E8CFF, 0xA03CFF};
  if (!ww.rainbow) return;
  float to = ww.phase == WW_END ? ww.j / 22.0f : 1; int cx = lroundf(wsEndX() / 2), dry = swEdge(wsTo);
  int sx = ww.kind[wwLast()] == WX_SUN ? std::max((dry + 64) / 2, 59) : 99;   // room for the sun
  for (int y = SW_TOP; y < SW_FLOOR - 1; y++) for (int x = dry; x < 64; x++) {
    if (x > sx || (x - sx) * (x - sx) + (y - 10) * (y - 10) < 28) continue;
    float dx = x - cx, dy = SW_FLOOR - 1 - y; int k = (int)floorf(17.5f - sqrtf(dx * dx + dy * dy));
    if (k >= 0 && k < 6 && atan2f(dy, -dx) / PI <= to) swDot(x, y, C[k]);
  }
}
static void swSplash() {
  if (ww.hop && ww.hop <= 11) for (int i = 0; i < 8; i++) {   // out of the puddle to both sides
    float q = 11.5f - ww.hop, d = 5 + i / 2 * 0.6f + q * (0.3f + i / 2 * 0.12f), up = q * (1.9f - i / 2 * 0.2f) - q * q * 0.17f;
    int x = lroundf(swPos(ww.hx) + (i & 1 ? d : -d)), y = SW_FLOOR - 1 - lroundf(up);
    if (up >= 0) { swDot(x, y, 0xFFFFFF); swDot(x, y + 1, 0xBEE6FF); }
  }
}
static void swDrops() {                            // like wsExtras: the first drop or flake, the one it catches, splashes
  if (noBuddy) return;
  bool snow = wsFrom >= 0 && wwKind(wsFrom) == WX_SNOW; int j = ww.j, bx = lroundf(ww.x / 2), top = SW_FLOOR - 12;
  auto flake = [](int x, int y) { for (int i = 0; i < 9; i++) if (i % 2 == 0) swDot(x + i % 3 - 1, y + i / 3 - 1, 0xFFFFFF); };
  if (ww.phase == WW_DRIP) {
    if (j < 9) {
      int y = top - 6 + j * 2 / 3;
      if (snow) flake(bx + 1, y);
      else { swDot(bx + 1, y - 2, 0x50AAFF); for (int c = 0; c < 3; c++) for (int r = 0; r < 2; r++) swDot(bx + c, y - 1 + r, c || r ? 0x50AAFF : 0xFFFFFF); }
    } else if (j < 17) for (int i = -2; i <= 2; i++) if (i) {
      float q = j - 8; swDot(bx + 1 + lroundf(i * q * 0.5f), top - 1 - lroundf(q * 0.8f - q * q * 0.09f), snow ? 0xFFFFFF : 0x8CD2FF);
    }
    if (j > 9) for (int r = 0; r < 6; r++) if (r != 4) swDot(bx + 8, top + r, WS_GOLD);   // !
  }
  if (ww.phase == WW_CATCH && j < 25) flake(bx + lroundf(2 * sinf(j * 0.35f) * (1 - j / 25.0f)), top - 4 + j * 11 / 25);
  swSplash();
}
static void swRainTop() {                          // "RAIN IN 20 MIN", the little words small
  bool snow; int ends, m = rainSoon(&snow, &ends);
  auto r5 = [](int v) { return String(std::max(5, (v + 2) / 5 * 5)); };
  String a = snow ? "SNOW" : "RAIN", in = "IN", b, e = "MIN";
  uint32_t c = snow ? WS_SNOW : WS_RAIN;
  if (m > 0) b = r5(m);
  else if (m == 0 && ends > 0 && snow && wsTo > 0) { in = "ENDS"; b = wsClock(wsTo); e = ""; if (b.length() > 4) { a = in; in = ""; } }
  else if (m == 0 && ends > 0) { a = "DRY"; b = r5(ends); }
  else { smC(a + " NOW", 32, 0, c); return; }
  int wa = smW(a), wi = swTinyW(in), wb = smW(b), we = swTinyW(e);
  int room = 64 - wa - wi - wb - we, gap = constrain((room - 1) / 2, 1, 3), last = constrain(room - 2 * gap, 1, 2), x = std::max(0, (room - 2 * gap - last) / 2);
  auto tiny = [&](const String &s) { for (unsigned i = 0; i < s.length(); i++) x += smTinyChar(s[i], x, 2, c, true); };
  smText(a, x, 0, c); x += wa + gap;
  tiny(in); x += gap - 1;
  smText(b, x, 0, WS_GOLD); x += wb + last;
  tiny(e);
}
static void swRainTimes() {                        // like wsTimes: when it starts and when it is dry again
  int from = std::max<int>(0, wsFrom);
  bool snow = wsFrom >= 0 && wwKind(wsFrom) == WX_SNOW;
  String a = from ? wsClock(from) : "NOW", b = wsTo > 0 ? (!snow ? "DRY " : from ? "ENDS " : "") + wsClock(wsTo) : "";
  int wa = swTinyW(a), xa = constrain(swEdge(from) - wa / 2, 0, 64 - wa);
  if (b.length()) {
    int wb = swTinyW(b), xb = constrain(swEdge(wsTo) - wb / 2, 0, 64 - wb);
    xa = std::max(0, std::min(xa, xb - 4 - wa)); xb = std::max(xb, xa + wa + 4);
    swTiny(b, xb, WS_GOLD);
  } else if (from < wwF.n - 3) swTinyR(wsClock(wwF.n), SM_LABEL);
  swTiny(a, xa, snow ? WS_SNOW : WS_RAIN);
  if (from && xa > 17) swTiny("NOW", 0, SM_LABEL);
}
static void swRainWalk(const ShowItem &, uint32_t, uint32_t ms) {
  wwPlay(ms);
  swRainbow();
  swSky();
  swBars();
  swScene();
  swWeather();
  swDrops();
  swRainTop();
  swRainTimes();
}

// ---------- Wind ----------
static void swBig(const String &n, const String &unit, const String &word, uint32_t c, int right) {   // the number, its word in the room up to right
  setFont(n.length() > 2 ? 8 : 9);
  int x = printAt(n, 0, pjf->cap, th().main);
  if (unit.length()) x = smText(unit, x, 0, th().main);
  int w = smW(word); smText(word, std::max(x + 1, x + (right - x - w) / 2), 0, c);
}
static void swWindArrow(int x0, uint32_t c) {      // 7 x 7 LEDs, one of 8 directions: where the wind goes
  static const char *const A[] = {"...a..." "..aaa.." ".aaaaa." "aaaaaaa" "..aaa.." "..aaa.." "..aaa..", ".aaaaaa" "....aaa" "...aaaa" "..aaa.a" ".aaa..a" "aaa...a" ".a....."};
  int d = ((wx.windDir + 180 + 22) / 45) % 8;
  for (int r = 0; r < 7; r++) for (int k = 0; k < 7; k++) {
    int x = k, y = r; for (int q = 0; q < d / 2; q++) { int t = x; x = 6 - y; y = t; }   // quarter turns
    if (A[d & 1][r * 7 + k] == 'a') px(x0 + x, y, c);
  }
}
static void swPine(int x, int h, float bend, bool snow) {
  for (int r = 0; r < h; r++) {
    float up = (h - r) / (float)h; int dx = lroundf(bend * up * up * 0.5f), w = r > h - 3 ? 0 : r ? 1 + (r - 1) % 4 / 2 + r / 5 : 0;
    for (int i = -w; i <= w; i++) swDot(x + i + dx, SW_FLOOR - 1 - h + r, r > h - 3 ? 0x6E4623 : snow && r % 4 == 1 ? 0xDCE6FF : i < 0 ? 0x2D965A : 0x14643C);
  }
}
static void swStand() { for (wwPass = 0; wwPass < 2; wwPass++) swBuddyDraw(lroundf(ww.x / 2) - 5, SW_FLOOR - 12 - (int)ww.by); }   // by: how high it is
static void swWind(const ShowItem &, uint32_t, uint32_t ms0) {
  const uint32_t P = WN_MS, ms = ms0 % P; const float t = ms0 / 1000.0f;
  wnBlow(t);
  const float g = wnd.g, now = wnd.now, blown = wnd.blown / 2, bend = wnd.bend; const int dir = wnd.dir;
  wnDress(ms0, WW_QX + (146 - WW_QX) * ms / (float)P + dir * g * (wnd.strong ? 7 : 2), WW_WALK);
  const bool snow = ww.sky == WX_SNOW;
  uint32_t c; const char *w = wnWord(wnd.feel, &c);
  if (wx.windDir >= 0 && !isnan(wx.wind)) swWindArrow(57, 0xFFE15A);
  for (int x = 0; x < 64; x++) {                   // grass
    swDot(x, SW_FLOOR - 1, snow ? 0xDCE6FF : 0x286E32);
    if (x % 3 == 1) for (int i = 1; i < 2 + x % 2; i++) swDot(x + lroundf(bend * i * 0.12f), SW_FLOOR - 1 - i, snow ? 0x8296BE : 0x3CA046);
  }
  swPine(9, 11, bend, snow); swPine(36, 9, bend, snow); swPine(54, 13, bend, snow);
  if (wnd.feel >= 3) for (int i = 0; i < 3; i++) { // streaks of wind
    int len = 5 + std::min<int>(12, now * 0.4f), x = (int)fmodf(blown * (1.6f + i * 0.4f) + i * 31, 94) - 15;
    static const int8_t CX[] = {1, 2, 3, 3, 2, 1}, CY[] = {0, 0, -1, -2, -3, -2};   // ends in a curl
    for (int k = 0; k < len; k++) { int X = x - k; if ((unsigned)X < 64u) budPx(dir > 0 ? X : 63 - X, 12 + i * 5, 0xBEDCFF, 0.9f * (1 - k / (float)len)); }
    for (int k = 0; k < 6; k++) { int X = x + CX[k]; if ((unsigned)X < 64u) budPx(dir > 0 ? X : 63 - X, 12 + i * 5 + CY[k], 0xBEDCFF, 0.9f); }
  }
  if (wnd.rain) for (int i = 0; i < 18; i++) {     // rain or snow comes in at a slant
    int y = (int)fmodf(t * (snow ? 5 : 17) + i * 7.3f, 18), X = (int)fmodf(blown * (snow ? 1.2f : 0.5f) + dir * y * 0.3f + i * 23 + 512, 64);
    if (dir < 0) X = 63 - X;
    if (X < 19 && y < 4) continue;                 // (not on the number)
    swDot(X, 8 + y, snow ? 0xFFFFFF : 0x82C8FF); if (!snow && y) swDot(X - (now > 12 ? dir : 0), 7 + y, 0x2A64D2);
  }
  // a strong wind takes the umbrella, or on cold days the hat, halfway
  const bool umb = ww.val[WC_UMB] > 0, loose = wnd.strong && (umb || ww.val[WC_SCARF] > 0);
  const float fly = loose ? ((int)ms - (int)(P * 0.45f)) / 1000.0f : -1;
  if (loose) { ww.val[WC_UMB] = umb && fly < 0; ww.val[WC_HAT] = !umb && fly < 0; ww.val[WC_MUFFS] = 0; }
  if (wnd.strong) wwLean = dir < 0 ? 2 + lroundf(g) : -2 - lroundf(g);
  wwBlown = wnd.feel >= 8 ? dir : 0;
  if (wnd.feel < 3 && !wnd.rain) ww.whistle = 0xFFFF;
  const int bx = lroundf(ww.x / 2);
  swStand();
  if (wwWhistles() && !noBuddy) swNotes(bx);
  if (wwBlown && ww.val[WC_SCARF] > 0.5f) for (int i = 0; i < 5 + std::min(3, (int)now / 12); i++) {   // the scarf's end flies
    int y = SW_FLOOR - 4 + lroundf(0.8f * sinf(i * 0.9f - t * 14)), x = bx + dir * (5 + i);
    swDot(x, y, i % 4 > 2 ? 0xE6FFFA : 0x14C8B4); swDot(x, y + 1, i % 4 > 2 ? 0xE6FFFA : 0x14C8B4);
  }
  if (fly >= 0) swTwice(umb ? SW_UMB : SW_HAT, bx - (umb ? 7 : 5) + lroundf(dir * fly * 23), SW_FLOOR - (umb ? 16 : 15) - lroundf(3 * sinf(std::min(3.f, fly * 2.2f))));
  wwLean = wwBlown = 0;
  swBig(wnNum(wx.wind), "", w, c, 57);             // over the buddy, so a hat never hides the number
  if (wnd.kite) {                                  // the string from its hand, the kite downwind, tugging
    static const SmArt KITE[2] = {{7, "..RRyyy" ".RRRyyy" "RRRRyyy" "RRRyRRR" "yyyRRRR" ".yyRRR." "..yRR.."}, {7, "yyyRR.." "yyyRRR." "yyyRRRR" "RRRyRRR" "RRRRyyy" ".RRRyy." "..RRy.."}};
    float kx = bx + dir * (15 + 1.5f * sinf(t * 1.9f) + 2 * g), ky = 12.4f - g + 1.2f * sinf(t * 2.7f), hx = bx + dir * 5;
    for (int i = 0; i <= 12; i++) { float f = i / 12.0f; swDot(lroundf(hx + (kx - hx) * f), lroundf(21 + (ky + 1 - 21) * f + 2 * f * (1 - f)), 0xB4B4C8); }
    for (int i = 0; i < 4; i++) swDot(lroundf(kx - dir * (3 + i * 0.4f) + 0.9f * sinf(i * 1.2f - t * 9)), lroundf(ky + 4 + i), i % 2 ? 0x78B4FF : 0xFFFFFF);
    swArt(KITE[dir < 0], lroundf(kx) - 3, lroundf(ky) - 3);
  }
  if (wnd.feel >= 8 && !wnd.rain) for (int i = 0; i < (wnd.strong ? 5 : 2); i++) {   // leaves tumble by
    int X = (int)fmodf(blown * (1.1f + i % 4 * 0.2f) + i * 23, 72) - 4, y = 14 + (i * 7) % 9 + lroundf(1.5f * sinf(t * 4 + i * 2));
    if (dir < 0) X = 63 - X;
    uint32_t l = i % 3 == 0 ? 0xFF6414 : i % 3 == 1 ? 0xFFB428 : 0x96C83C;
    swDot(X, y, l); swDot(X + 1, y - ((ww.n / 3 + i) & 1), l);
  }
  if (wx.windDir >= 0 && ms > P / 2) { String s = String("WIND FROM ") + WIND_DIR[((wx.windDir + 22) / 45) % 8]; swTiny(s, (64 - swTinyW(s)) / 2, SM_LABEL); }
  else { swTiny(wxF() ? "WIND MPH" : "WIND KMH", 0, SM_LABEL); swTinyR("GUST " + wnNum(wx.gust), mix(0xFFB428, 0xFFFFFF, g)); }
}

// ---------- Humidity ----------
static void swFrog(int cx, float t) {              // like whFrog
  static const char F[] = "www...www" "wkw...wkw" "ggggggggg" "gkgggggkg" "ggkkkkkgg" ".gyyyyyg." "dd.d.d.dd";
  const bool shut = fmodf(t, 2.6f) < 0.16f; const int up = lroundf(5 * whHop(t));
  for (int x = -8; x <= 8; x++) for (int y = 0; y < 2; y++) if (abs(x) < 7 + 2 * y) swDot(cx + x, SW_FLOOR - 2 + y, !y ? 0xAADCFF : (x + (int)(t * 6)) % 5 == 0 ? 0x96D2FF : 0x2878DC);
  for (wwPass = 0; wwPass < 2; wwPass++) for (int i = 0; i < 9 * 7; i++) {
    char c = F[i]; if (c == '.') continue;
    if (shut && i < 18) c = i < 9 ? 'g' : 'k';
    swPut(cx - 4 + i % 9, SW_FLOOR - 8 + i / 9 - up, c == 'w' ? 0xFFFFFF : c == 'k' ? 0 : c == 'y' ? 0xE6F0A0 : c == 'd' ? 0x148232 : 0x3CC846, false, 1);
  }
  const float z = whLand(t);
  if (z >= 0) for (int k = 0; k < 6; k++) { float d = 5 + z * (0.3f + k / 2 * 0.15f), u = z * (1.6f - k / 2 * 0.25f) - z * z * 0.18f; if (u >= 0) swDot(lroundf(cx + (k & 1 ? d : -d)), SW_FLOOR - 1 - (int)u, 0xFFFFFF); }
}
static void swHumidity(const ShowItem &, uint32_t, uint32_t ms0) {
  static const char *const WORD[] = {"DRY", "COMFY", "DAMP", "STICKY", "MUGGY"};
  const uint32_t P = WN_MS, ms = ms0 % P;
  const float hum = isnan(wx.hum) ? 50 : wx.hum, spot = constrain(hum * 64 / 100, 7.f, 57.f), t = ms0 / 1000.0f;
  const int f = whFeel();
  const float from = std::max(5.f, spot - 18);
  const float go = from + t * 13.75f, here = whHere(t, (spot - from) / 13.75f);   // a few steps to its spot, and there it stays
  const bool in = go < spot, tired = f >= WH_STICKY && !noBuddy;
  wnDress(ms0, 2 * (in ? go : spot), in ? WW_WALK : WW_START);
  if (f == WH_COMFY && !in && here >= 0 && here < 1.4f) ww.wv = 1 + (int)(here * 25);
  if (tired) { ww.val[WC_BAND] = !ww.val[WC_UMB]; ww.val[WC_SHADES] = 0; }
  int lit = lroundf(hum * 16 / 100);
  for (int i = 0; i < 16; i++) {                   // the scale, up to today's lit
    uint32_t b = whColor(i / 15.0f);
    for (int y = SW_FLOOR - 2 - i / 3; y < SW_FLOOR; y++) for (int k = 0; k < 3; k++) px(i * 4 + k, y, i < lit ? b : mix(0, b, 0.2f));
  }
  const int by = spot > 30 ? -1 : 1;               // on which side of it there is room
  if (whFrogDay(f)) swFrog(spot + by * 16, t); else if (tired) whFan(spot + by * 17, 5, t, -by);
  float weed = spot - (here - 1.2f) * 17, up = f == WH_DRY && !in ? 1 - (here - 1.2f) * (here - 1.2f) / 0.17f : 0;
  if (up > 0) { ww.hop = 20; ww.by = lroundf(7 * up); }   // over the tumbleweed
  swStand();
  swBig(wnNum(wx.hum), "%", WORD[f], whColor(hum / 100), 64);
  if (f == WH_DRY && !noBuddy) for (int y = -3; y <= 3; y++) for (int X = -3; X <= 3; X++) {
    int r = X * X + y * y; if (r > 11) continue;
    float a = -t * 7, p = X * cosf(a) - y * sinf(a), q = X * sinf(a) + y * cosf(a);
    if (r > 7 || fabsf(p) < 0.6f || fabsf(q) < 0.6f) swDot(lroundf(weed) + X, SW_FLOOR - 4 + y - abs((int)(2 * sinf(t * 6))), r > 7 ? 0xC88C46 : 0x8C5A28);
  }
  if (tired && !in) for (int i = 0; i < 2; i++) {  // sweat
    float q = fmodf(t * 0.9f + i * 0.5f, 1); swDot(lroundf(ww.x / 2) + (i ? 7 : -7), SW_FLOOR - 9 + (int)(7 * q * q), 0x50AAFF);
  }
  swTiny("HUMIDITY", 0, SM_LABEL);
  if (wx.day && !isnan(wx.uv) && wx.uv >= 0.5f && ms > P / 2) swTinyR("UV " + wnNum(wx.uv), uvColor(wx.uv));
  else swTinyR("DEW " + wnNum(wx.dew), SM_LABEL);
}

// ---------- Air quality ----------
static int swAirBar(int h) { return (wwF.bar[h] + 1) / 2; }
static void swAirGround() {
  static const uint32_t STEM[] = {0x00961E, 0x966E00}, BLADE[] = {0x3CF050, 0xFFDC32}, HEAD[] = {0xFF5AAA, 0xFFFFFF, 0xFF8C1E, 0x78B4FF};
  float t = ww.n * 0.04f;
  for (int h = 0; h < 13; h++) for (int x = swEdge(h); x < swEdge(h + 1); x++) {
    int l = wwF.lvl[h], b = swAirBar(h);
    if (l < 2) for (int y = 0; y < b + x % 2; y++) px(x, SW_FLOOR - 1 - y, y < b - 1 + x % 2 ? STEM[l] : xaWarm(h, 41) ? BLADE[l] : 0xD2EBFF);   // grass, frost on it in the cold
    else if (x < swEdge(h + 1) - 1) for (int y = 0; y < b; y++) px(x, SW_FLOOR - 1 - y, mix(0, AQI_COLOR[l], y == b - 1 ? 1 : 0.7f));
  }
  for (int i = 0; i < 6; i++) {                    // flowers, or little fir trees in the cold: only in good air
    int x = 4 + i * 11 + i % 2 * 2, h = xaAt(x * 2), y = SW_FLOOR - 4 - swAirBar(h) - i % 2;
    if (wwF.lvl[h] > 1) continue;
    if (wwF.lvl[h]) {                              // dandelion clocks
      if (i % 2 || !xaWarm(h, 41)) continue;
      for (int k = y; k < SW_FLOOR - swAirBar(h); k++) px(x, k, 0x8CA028);
      for (int r = -2; r <= 2; r++) for (int c = -2; c <= 2; c++) if (r * r + c * c < 6) px(x + c, y - 1 + r, r || c ? 0xF0F5FF : 0xB48C46);
      continue;
    }
    if (!xaWarm(h, 41)) { for (int r = 0; r < 7; r++) for (int c = -(r + 1) / 3; c <= (r + 1) / 3; c++) px(x + c, SW_FLOOR - 8 - swAirBar(h) + r, r < 1 || (r % 3 == 2 && c) ? 0xFFFFFF : c < 0 ? 0x1EB45A : 0x0A6E3C); continue; }
    int s = sinf(t * 1.6f + x * 0.4f) > 0.35f;
    for (int k = y + 1; k < SW_FLOOR - swAirBar(h); k++) px(x, k, 0x28C83C);
    for (int k = 0; k < 5; k++) { static const int8_t F[5][2] = {{0, -1}, {-1, 0}, {1, 0}, {0, 1}, {0, 0}}; px(x + s + F[k][0], y + F[k][1], k == 4 ? 0xFFDC1E : HEAD[i % 4]); }
  }
}
static void swAirFloat() {                         // smoke over bad air; dandelion seeds, fireflies, glitter or dust
  float t = ww.n * 0.04f;
  for (int h = 0; h < 13;) {
    int e = h, a = swEdge(h);
    while (e < 13 && wwF.lvl[e] > 1) e++;
    if (e == h) { h++; continue; }
    static const uint8_t B[][3] = {{1, 5, 8}, {2, 31, 9}, {1, 50, 8}}, F[][3] = {{2, 0, 10}, {0, 17, 9}, {1, 39, 11}, {2, 61, 10}};
    for (auto &c : B) for (int x = (c[1] + (int)(t * 0.7f)) % 75 - 75; x < 64; x += 75) swCloud(c[0], x, c[2], 0.4f, a, swEdge(e));
    for (auto &c : F) for (int x = (c[1] + (int)(t * 1.5f)) % 75 - 75; x < 64; x += 75) swCloud(c[0], x, c[2], 1, a, swEdge(e));
    h = e;
  }
  for (int i = 0; i < 12; i++) {
    float p = fmodf(i * 19.7f + t * (1.3f + i % 3 * 0.5f), 64); int x = p, h = xaAt(x * 2), l = wwF.lvl[h], y = 10 + (i * 7) % 11 + lroundf(sinf(t * 1.3f + i));
    if (l > 1) swDot(x, y + 5, mix(AQI_COLOR[l], 0xFFFFFF, 0.3f));
    else if (l) { if (i % 3 == 0 && xaWarm(h, 41)) { swDot(x - 1, y - 1, 0xFFFFFF); swDot(x + 1, y - 1, 0xFFFFFF); swDot(x, y, 0xC8AA64); } }
    else if (!xaWarm(h, 41)) { if (sinf(t * 3 + i * 1.9f) > 0.4f) swDot(x, y, 0xC8E6FF); }
    else if (!wwF.day[h]) { if (sinf(t * 2.2f + i * 1.9f) > 0) swDot(x, y, 0xE6FF50); }
  }
}
static void swAirWalk(const ShowItem &, uint32_t, uint32_t ms) {
  static const SmArt FLY[2] = {{5, "oo.oo" ".owo." "o...o"}, {5, ".o.o." ".owo." ".o.o."}};
  wwPlay(ms);
  swAirFloat();
  swAirGround();
  const float t = ww.n * 0.04f; const int bx = lroundf(swPos(ww.x));
  if (ww.fly > 0.02f) swTwice(FLY[ww.n / 3 & 1], bx + 8 + lroundf(2 * sinf(t * 1.7f)), lroundf(11 + 1.5f * sinf(t * 2.9f) - 12 * (1 - ww.fly)));
  swScene();
  if (noBuddy) ww.sniff = ww.cough = 0;
  if (ww.sniff && ww.sniff < 20) for (int i = 0; i < 3; i++) {   // fresh air streams in
    int q = (ww.sniff + i * 3) % 8, x = bx + 13 - q, y = SW_FLOOR - 7 + (i - 1) * (8 - q) / 2;
    swDot(x, y, 0xBEF0FF); swDot(x + 1, y, 0x3CA0E6);
  }
  if (ww.cough > 2) for (int i = 0; i < 5; i++) swDot(bx + 5 + lroundf((ww.cough - 2) * (0.6f + i % 3 * 0.25f)), SW_FLOOR - 5 + lroundf((i - 2) * (ww.cough - 2) * 0.16f), 0xFFFFFF);
  int a = aqiNow(), l = aqiCat(a);                 // "42 GOOD AIR"
  String s(a), word = XA_WORD[l]; int ws = smW(s), w = smW(word); bool slim = ws + 4 + w > 64;   // slim digits beside a long word
  if (slim) ws = s.length() * 5 - 2;
  int x = std::max(0, (60 - ws - w) / 2);
  if (slim) for (unsigned i = 0, X = x; i < s.length(); i++) X += smSlimChar(s[i], X, 0, AQI_COLOR[l], true); else smText(s, x, 0, AQI_COLOR[l]);
  smText(word, x + ws + 4, 0, AQI_COLOR[l]);
  smHourNames();
}

// ---------- Sunrise and sunset ----------
static void swMoon(int cx, int cy, float r) {      // as it looks tonight, like zsMoon
  float a = moonIcon(moonPhase(), wxLatNow) / 8.0f, k = cosf(2 * PI * a);
  for (int y = -4; y <= 4; y++) for (int x = -4; x <= 4; x++) if (x * x + y * y <= r * r) {
    float w = sqrtf(r * r - y * y);
    swDot(cx + x, cy + y, (a < 0.5f ? x > k * w : x < -k * w) ? 0xFFF0BE : 0x2A2A46);
  }
}
static int swSunHigh(float u) { return 2 + lroundf(7 * sinf(PI * constrain(u, 0.f, 1.f))); }
static void swSunScene() {
  const int A = ZS_A / 2, B = ZS_B / 2, n = std::max(1, (zs.to - zs.from + 30) / 60), now = A + lroundf(zsAt() * (B - A));
  for (int i = 0; i < 11; i++) {                   // stars where it is dark
    int x = 1 + i * 6 + (i * 5) % 4, y = 9 + (i * 11) % 13; uint8_t v = 70 + sin8(ww.n * 3 + i * 51) * 7 / 10;
    if (zs.night ? x < B : x < A - 1 || x > B + 1) swDot(x, y, v << 16 | v << 8 | v);
  }
  for (int x = A; x <= B; x++) {                   // hours of light (or of the night): over = dim, to come = lit
    int i = std::min(n - 1, (x - A) * n / (B - A + 1)); float u = (i + 0.5f) / n, s = sinf(PI * u);
    if (n <= 16 && (x == B || (x + 1 - A) * n / (B - A + 1) != i)) continue;   // a gap after every hour
    uint32_t c = zs.night ? mix(0x4628B4, 0x7D5FE6, s) : mix(0xFF6E1E, 0xFFC828, s * s);
    for (int y = SW_FLOOR - swSunHigh(u); y < SW_FLOOR; y++) swDot(x, y, x >= now ? c : zs.night ? 0x231946 : 0x50320F);
  }
  int y = SW_FLOOR - swSunHigh(zsAt()) - 4;
  for (int j = -4; j <= 4; j++) for (int i = -4; i <= 4; i++) if (i * i + j * j < 18) swDot(now + i, y + j, 0);
  if (zs.night) swMoon(now, y, 3.3f); else { swSun(now, y, true, true); swMoon(60, 12, 2.6f); }
  if (zs.night && zsRise() > 0) swSun(59, 22 - (int)(9 * zsRise()), true, true);   // the sun comes up for the buddy
}
static int swSunArrow(int x, bool up) {            // 5 LEDs wide
  for (int r = 0; r < 7; r++) for (int d = -2; d <= 2; d++) if (abs(d) <= (r < 3 ? r : 0)) px(x + 2 + d, up ? r : 6 - r, up ? ZS_UP : ZS_DOWN);
  return x + 6;
}
static void swSunWalk(const ShowItem &, uint32_t, uint32_t ms) {
  wwPlay(ms);
  swSunScene();
  swScene();
  String a = zsClock(zs.from), b = zsClock(zs.to);
  smText(a, swSunArrow(0, !zs.night), 0, zs.night ? ZS_DOWN : ZS_UP);
  int x = 64 - smW(b); smText(b, x, 0, zs.night ? ZS_UP : ZS_DOWN); swSunArrow(x - 6, zs.night);
  if (ms / 2300 % 3 == 1) {                        // in the middle the length of the day, or the moon's name
    int d = wx.sunset - wx.sunrise; String s = zs.night ? String(MOON_NAME[moonPhase()]) : "DAY " + String(d / 60) + "H " + String(d % 60) + "M";
    swTiny(s, (64 - swTinyW(s)) / 2, zs.night ? 0xFFF8DC : 0x9AA4B4);
    return;
  }
  String l = zs.night ? "SUNRISE IN " : "SUNSET IN ", t = zsLong(std::max(1, zs.to - zsNow()));
  if (swTinyW(l + t) > 64) l = "SUN UP IN ";       // (only a long night)
  x = swTiny(l, std::max(0, (64 - swTinyW(l + t)) / 2), SM_LABEL); swTiny(t, x, zs.night ? ZS_UP : ZS_DOWN);
}
