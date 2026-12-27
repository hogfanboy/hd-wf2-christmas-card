// ---------- Small walls: one P5 (64x32 LEDs) or two, one above the other (64x64) ----------
// The normal screens are laid out for 128x64; shrunk to half their size, small letters fall apart, big ones get grey
// edges and slides wobble. So on a small wall a SmallView (main file) makes the card draw LED by LED, and the screens
// use the layouts here. Every letter is fully lit or off (no in-between shades): the 5x7 font with tight spacing for
// words, the tall narrow digits (fonts 13 and 14, 20 and 32 LEDs high) for numbers. Slides move one LED per frame.
void SmallView::set(int w, int h, bool native) {
  vW = w; vH = h; wallNative = native;
  textEdge = false;
  shownValid = false;                              // every LED means something else now: draw them all
}
static inline bool smOn() { return vW != W; }      // a small layout is wanted
static inline bool smTall() { return vH == 64; }   // two panels

// ---- 5x7 letters, only as wide as their ink ----
class SmGlyph : public Adafruit_GFX {              // catches one letter of the built-in font, a byte per column
 public:
  uint8_t col[6];
  SmGlyph() : Adafruit_GFX(6, 8) {}
  void drawPixel(int16_t x, int16_t y, uint16_t) override { if (x >= 0 && x < 6 && y >= 0 && y < 8) col[x] |= 1 << y; }
};
static int smChar(char ch, int x, int top, uint32_t c, bool draw) {   // returns the width with 1 LED of space
  static SmGlyph g;
  if (ch == ' ') return 4;
  memset(g.col, 0, sizeof(g.col));
  if (ch == '\x7f') { g.col[0] = g.col[2] = 7; g.col[1] = 5; }        // degree sign
  else g.drawChar(0, 0, ch, 1, 1, 1);
  int a = 0, b = 5;
  while (a < 5 && !g.col[a]) a++;
  while (b > a && !g.col[b]) b--;
  if (draw) for (int i = a; i <= b; i++) for (int y = 0; y < 8; y++) if (g.col[i] >> y & 1) {
    if (wallDirect) panel->drawPixelRGB888(x + i - a, top + y, c >> 16, c >> 8, c); else px(x + i - a, top + y, c);
  }
  return b - a + 2;
}
static int smW(const String &s) { int w = 0; for (unsigned i = 0; i < s.length(); i++) w += smChar(s[i], 0, 0, 0, false); return w - 1; }
static int smText(const String &s, int x, int top, uint32_t c) {      // returns the x after it
  if (textEdge && !wallDirect) for (int k = 0; k < 9; k++) for (int i = 0, X = x + k % 3 - 1; i < (int)s.length(); i++) X += smChar(s[i], X, top + k / 3 - 1, 0, true);
  for (unsigned i = 0; i < s.length(); i++) x += smChar(s[i], x, top, c, true);
  return x;
}
static void smC(const String &s, int cx, int top, uint32_t c) { smText(s, cx - smW(s) / 2, top, c); }
// A line that fits is centered. A longer one shows its start, slides to its end and starts over.
static void smLine(const String &s, int top, uint32_t c, uint32_t frame) {
  int w = smW(s), over = w - (vW - 2);
  if (over <= 0) { smText(s, (vW - w) / 2, top, c); return; }
  int t = frame % (30 + over + 30);
  smText(s, 1 - std::min(over, std::max(0, t - 30)), top, c);
}
// The first of these fonts in which s is at most maxW wide (else the last one).
static void smFit(const String &s, int maxW, std::initializer_list<uint8_t> fonts) {
  for (uint8_t f : fonts) { setFont(f); if (textWidth(s) <= maxW) return; }
}

// ---- Clock ----
static void smClock(const ShowItem &it, const struct tm &lt, const char *hm, bool h12, uint32_t now) {
  setFont(smTall() ? 14 : 13);
  int top = smTall() ? 4 : 1;
  drawText(hm, (vW - textWidth(hm)) / 2, top + pjf->cap, it, now);
  char d[16];
  if (!smTall()) {                                 // no room for AM / PM on one panel
    strftime(d, sizeof(d), "%a %b ", &lt);
    smC(upcase(String(d) + String(lt.tm_mday)), vW / 2, 24, th().acc);
    return;
  }
  strftime(d, sizeof(d), "%A", &lt);
  smC(upcase(d), vW / 2, 42, th().acc);
  strftime(d, sizeof(d), "%b ", &lt);
  String day = upcase(String(d) + String(lt.tm_mday)), pm = h12 ? (lt.tm_hour < 12 ? "AM" : "PM") : "";
  int w = smW(day) + (h12 ? 6 + smW(pm) : 0), x = smText(day, (vW - w) / 2, 53, th().acc);
  if (h12) smText(pm, x + 5, 53, th().main);
}

// ---- Countdown and dates: a number with "DAYS UNTIL" and a name, or a word ("TODAY!") with a line under it ----
static void smCount(const ShowItem &it, const String &big, const String &l1, const String &l2, int drop, uint32_t frame, uint32_t now) {
  bool num = isdigit((unsigned char)big[0]);
  if (smTall()) {
    smFit(big, vW - 2, {uint8_t(num ? 14 : 10), 9, 8});
    drawText(big, (vW - textWidth(big)) / 2, textBaseline(curFont, 2, 38) - drop, it, now);
    smLine(l1, 42 - drop, th().main, frame);
    smLine(l2, 53 - drop, th().acc, frame);
    return;
  }
  if (!num) {
    smFit(big, vW - 2, {10, 9, 8});
    drawText(big, (vW - textWidth(big)) / 2, textBaseline(curFont, 1, 20) - drop, it, now);
    smLine(l2.length() ? l1 + " " + l2 : l1, 24 - drop, th().acc, frame);
    return;
  }
  String side = l1.substring(0, l1.indexOf(' '));   // "DAYS" over "TO", right of the number
  int sw = smW(side);
  smFit(big, vW - 6 - sw, {13, 10, 9});
  int bw = textWidth(big), x = (vW - bw - 4 - sw) / 2;
  drawText(big, x, textBaseline(curFont, 1, 20) - drop, it, now);
  smText(side, x + bw + 4, 3 - drop, th().main);
  smText("TO", x + bw + 4 + (sw - smW("TO")) / 2, 13 - drop, th().main);
  smLine(l2, 24 - drop, th().acc, frame);
}

// ---- Weather icons, 23 x 21 LEDs around cx, cy: flat colors and clear shapes (the shaded ones turn to crumbs this small).
// low: 17 x 17, for the columns of the hours and days. ----
static void smDisc(int cx, int cy, float r, uint32_t c) {
  for (int y = -(int)r; y <= (int)r; y++) for (int x = -(int)r; x <= (int)r; x++) if (x * x + y * y <= r * r + 0.5f) px(cx + x, cy + y, c);
}
static void smSunIcon(int cx, int cy, int r, int ray, uint32_t frame) {   // the rays (ray LEDs long) grow and shrink in turn
  for (int i = 0; i < 8; i++) {
    static const int8_t D[8][2] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};
    bool diag = i & 1, lng = ((frame / 12 + i) & 1);
    int from = diag ? (r * 7 + 18) / 10 : r + 2;
    for (int k = 0; k < ray - !lng; k++) px(cx + D[i][0] * (from + k), cy + D[i][1] * (from + k), 0xFFA000);
  }
  smDisc(cx, cy, r, 0xFFC828);
}
static void smCloud(int x, int y, uint32_t c, bool low) {            // 17 x 10 (low: 13 x 8), top left at x, y
  static const uint8_t LS[8] = {5, 4, 2, 1, 0, 0, 0, 1}, ES[8] = {7, 9, 10, 11, 12, 12, 12, 11};
  if (low) { for (int r = 0; r < 8; r++) for (int i = LS[r]; i <= ES[r]; i++) px(x + i, y + r, c); return; }
  static const uint8_t L[10] = {6, 5, 4, 2, 1, 0, 0, 0, 0, 1}, E[10] = {9, 11, 12, 13, 15, 16, 16, 16, 16, 15};   // first and last LED of each row
  for (int r = 0; r < 10; r++) for (int i = L[r]; i <= E[r]; i++) px(x + i, y + r, c);
}
static void smIcon(int kind, bool day, int moon, int cx, int cy, bool low, uint32_t frame) {
  const uint32_t WHITE = 0xE6EBF5, GREY = 0x8C96AA, DARK = 0x5F697D;
  int drift = (sin8(frame * 2) - 128) / 100;
  switch (kind) {
    case WX_SUN:
      if (day) { smSunIcon(cx, cy, low ? 4 : 5, low ? 2 : 3, frame); break; }
      [[fallthrough]];
    case WX_PARTLY:
      if (kind == WX_PARTLY && day) smSunIcon(cx - 3, cy - 3, low ? 3 : 4, low ? 2 : 3, frame);
      else {                                       // the moon as it is tonight, with a few stars
        int mx = kind == WX_SUN ? cx : cx - 3, my = kind == WX_SUN ? cy : cy - 3, r = kind == WX_SUN ? 7 : 5;
        for (int i = 0; i < 3; i++) { static const int8_t S[3][2] = {{-10, -7}, {9, -8}, {10, 5}}; pxAdd(cx + (low ? S[i][0] * 4 / 5 : S[i][0]), cy + S[i][1], 0xFFFFFF, sin8(frame * 3 + i * 80)); }
        float edge = cosf(moon * PI / 4) * r;      // where light and dark meet on the middle row
        for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) {
          if (x * x + y * y > r * r + 1) continue;
          float e = edge * sqrtf(std::max(0.f, 1 - (float)(y * y) / (r * r + 1)));
          bool lit = moon == 4 || (moon && (moon < 4 ? x >= e : x <= -e));
          px(mx + x, my + y, lit ? 0xFFF0B4 : 0x1E2332);
        }
      }
      if (kind == WX_PARTLY) smCloud(cx - (low ? 5 : 6) + drift, cy - (low ? 0 : 1), WHITE, low);
      break;
    case WX_CLOUD:
      if (low) { smCloud(cx - 8, cy - 6, GREY, true); smCloud(cx - 5 + drift, cy - 1, WHITE, true); }
      else { smCloud(cx - 11 - drift, cy - 7, GREY, false); smCloud(cx - 6 + drift, cy - 2, WHITE, false); }
      break;
    case WX_FOG:
      if (!low) { wgFog(cx, cy - 11, frame); break; }
      smCloud(cx - (low ? 6 : 8), cy - (low ? 7 : 9), GREY, low);
      for (int i = 0; i < 3; i++) for (int x = 0; x < (low ? 13 : 17); x++) px(cx - (low ? 8 : 10) + x + (frame / 8 + i * 3) % 5, cy + 3 + i * 3, i == 1 ? WHITE : GREY);
      break;
    default: {                                     // rain, storm, snow
      const int fall = low ? 8 : 11;               // rows below the cloud
      bool snow = kind == WX_SNOW, flash = kind == WX_STORM && (frame / 4) % 14 < 4;
      for (int i = 0; i < (snow ? 5 : 6) - low; i++) {
        int y = (int)((snow ? frame / 5 : frame * 2 / 5) + i * 7) % fall, x = cx - (low ? 5 : 7) + i * (snow && !low ? 4 : 3) - (snow ? 0 : y / 4);
        if (snow) { px(x + ((frame / 20 + i) & 1), cy + y, 0xFFFFFF); continue; }
        for (int k = 0; k < 3; k++) if (y - k >= 0) px(x, cy + y - k, 0x3C96FF);
      }
      if (flash) for (int k = 0; k < fall - 2; k++) { static const int8_t B[9] = {2, 1, 0, -1, 2, 1, 0, -1, -2}; for (int d = 0; d < 2; d++) px(cx + B[k] + d, cy + 1 + k, 0xFFE628); }
      smCloud(cx - (low ? 6 : 8), cy - (low ? 8 : 9), kind == WX_STORM && !flash ? DARK : snow || flash ? WHITE : GREY, low);
    }
  }
}

// ---- Weather ----
static String smShort(String s) {                  // the longest weather words, shorter
  static const char *const R[][2] = {{"PARTLY CLOUDY", "SOME CLOUDS"}, {"MOSTLY CLEAR", "CLEAR"}, {"THUNDERSTORM", "STORMS"}, {"SNOW SHOWERS", "SNOW"},
    {"RAIN STOPS IN", "DRY IN"}, {"SNOW STOPS IN", "ENDS IN"}, {"RAINING NOW", "RAIN NOW"}, {"SNOWING NOW", "SNOW NOW"}, {" MPH", ""}, {" KM/H", ""}};
  for (auto &r : R) s.replace(r[0], r[1]);
  if (smW(s) > vW - 2) s.replace(" MIN", "M");
  return s;
}
static void smHiLo(int x, int top, bool stacked) {  // "H45" warm letter, "L32" cool letter
  String h((int)lroundf(wx.hi)), l((int)lroundf(wx.lo));
  int x1 = smText(h, smText("H", x, top, WX_HI), top, th().main);
  if (stacked) { x1 = x; top += 10; } else x1 += 5;
  smText(l, smText("L", x1, top, WX_LO), top, th().main);
}
static int smHiLoW() { return std::max(smW("H" + String((int)lroundf(wx.hi))), smW("L" + String((int)lroundf(wx.lo)))); }
// line: what the bottom line says now ("" = high and low). icon = false while the buddy stands in its place.
static void smNow(const ShowItem &it, int kind, int moon, bool icon, const String &line, uint32_t lineC, uint32_t lineFrame, uint32_t frame) {
  String t = String((int)lroundf(wx.temp)) + "\x7f";
  if (smTall()) {
    if (icon && wx.day && kind == WX_SUN) smSunIcon(32, 17, 9, 5, frame);
    else if (icon && wx.day && kind == WX_PARTLY) { smSunIcon(24, 12, 7, 3, frame); wxSprite(WXS_CLOUD_L, 36 + (sin8(frame * 2) - 128) / 64, 22); }
    else if (icon) wxIcon(kind, wx.day, moon, frame, 32, 17);
    int hw = smHiLoW();
    smFit(t, vW - 7 - hw, {13, 10, 9});
    int tw = textWidth(t), x = (vW - tw - 5 - hw) / 2;
    drawText(t, x, textBaseline(curFont, 35, 20), it, millis());
    smHiLo(x + tw + 5, 37, true);
    smLine(line, 57, lineC, lineFrame);
    return;
  }
  if (icon) smIcon(kind, wx.day, moon, 12, 11, false, frame);
  smFit(t, vW - 26, {13, 10, 9});
  drawText(t, 26 + (vW - 26 - textWidth(t)) / 2, textBaseline(curFont, 1, 20), it, millis());
  if (line.length()) smLine(line, 24, lineC, lineFrame);
  else {
    int w = smW("H" + String((int)lroundf(wx.hi)) + "L" + String((int)lroundf(wx.lo))) + 5;
    smHiLo((vW - w) / 2, 24, false);
  }
}
// "10PM" for a 21-LED column: the number at full size, AM / PM as small letters on the same line.
static void smHourC(int hr, int cx, int top, uint32_t c) {
  String s = hourName(hr);
  if (!s.endsWith("M")) { smC(s, cx, top, c); return; }
  static const uint8_t A[5] = {2, 5, 7, 5, 5}, P[5] = {6, 5, 6, 4, 4}, M[5] = {17, 27, 21, 17, 17};
  const uint8_t *ap = s[s.length() - 2] == 'A' ? A : P;
  s = s.substring(0, s.length() - 2);
  int x = smText(s, cx - (smW(s) + 10) / 2, top, c);
  for (int r = 0; r < 5; r++) for (int i = 0; i < 9; i++) if (i < 3 ? ap[r] >> (2 - i) & 1 : i > 3 && M[r] >> (8 - i) & 1) px(x + i, top + 2 + r, c);
}
// Three columns at a time: each page stays 4 s (2 s for the icon, 2 s for the chance of rain), then a quick slide.
static int smHourN() { return std::min(WX_HOURS, wx.hrN); }
static uint32_t smFlipMs(int n) { return (n + 2) / 3 * 4000; }
static int smFlipOff(uint32_t ms, int n) {
  const int pages = std::max(1, (n + 2) / 3), p = ms / 4000 % pages, t = ms % 4000, last = std::max(0, n - 3) * SM_COL;
  int to = std::min(p * 3 * SM_COL, last), from = ms < 4000 ? to : p ? (p - 1) * 3 * SM_COL : last;
  if (t >= 400) return to;
  float k = 1 - t / 400.f;                         // fast start, soft landing
  return to + (int)lroundf((from - to) * k * k * k);
}
// Hours and days share one look, three columns in view: name, icon, temperature, and a last line. On one panel all
// numbers have their sign (34 degrees, 60%), so a low can't be taken for a chance of rain, and the chance of rain or snow
// takes turns with the icon, 2 s each, from 10% up. Two panels have a line for it, dim under 10%.
static void smHours(const ShowItem &it, uint32_t frame, uint32_t ms) {
  int n = SM_FLIP_HOURS ? smHourN() : std::min(WX_HOURS + 1, wx.hrN), off = SM_FLIP_HOURS ? smFlipOff(ms, n) : stripOff(ms, hourStripW()), today = wxToday(), moon = moonIcon(moonPhase(), wxLatNow);
  for (int c = 0; c < n; c++) {
    int cx = c * SM_COL + SM_COL / 2 + 1 - off, hr = wx.hr0 + c, top = smTall() ? 3 : 0;
    if (cx - SM_COL / 2 >= vW || cx + SM_COL / 2 < 0) continue;
    if (c == 0) smC("NOW", cx, top, th().acc);
    else if (hr % 24 == 0) smC(WX_DOW[(today + hr / 24) % 7], cx, top, 0xFFFFFF);
    else smHourC(hr, cx, top, th().acc);
    String t((int)lroundf(wx.hrT[c]));
    uint32_t hc = it.rainbow ? hsv((millis() / 8 + c * 300) % 1536) : tempColor(wx.hrT[c]);
    if (!smTall()) {
      if (wx.hrPop[c] >= 10 && ms / 2000 % 2) smRainPct(wx.hrPop[c], cx, 8); else smMini(wxKind(wx.hrCode[c]), wx.hrDay[c], cx, 8, frame + c * 7);
      smFit(t, SM_COL - 4, {9, 8});
      int w = textWidth(t), sign = w <= SM_COL - 5 ? 2 : 0, x = cx - (w + sign) / 2;
      printAt(t, x, 19 + pjf->cap, hc);
      for (int k = 0; k < 2 * sign; k++) px(x + w + 1 + k % 2, 19 + k / 2, hc);   // a small degree sign; no room beside 100 or -10
      continue;
    }
    smIcon(wxKind(wx.hrCode[c]), wx.hrDay[c], moon, cx, 23, true, frame + c * 7);
    smFit(t, SM_COL - 2, {9, 8}); printAt(t, cx - textWidth(t) / 2, 37 + pjf->cap, hc);
    smRainPct(wx.hrPop[c], cx, 54);
  }
}
static void smRainPct(int pct, int cx, int top) { smC(pct < 100 ? String(pct) + "%" : String("100"), cx, top, pct < 10 ? 0x46586E : WX_PCT); }
// The sky in the columns of one panel, 11 x 8 LEDs (13 would touch the next one). Clouds: lit, with a dim underside.
static void smMini(int kind, bool day, int cx, int top, uint32_t frame) {
  static const SmArt SUN = {9, "....o...." ".O.yyy.O." "..yyyyy.." "o.yyyyy.o" "..yyyyy.." ".O.yyy.O." "....o...."};
  static const SmArt MOON = {9, "...mmm..." "..mm....." ".mm......" ".mm......" ".mm....m." "..mmmmm.." "...mmm..."};
  static const SmArt PARTLY = {11, "O..yyy..O.." "..yyyyy...." "o.yyy###..." "..yy######." ".##########" "###########" ".---------."};
  static const SmArt CLOUD = {11, "..gggg....." ".ggggggg..." "gggg###gg.." "ggg######g." ".g#########" "..#########" "...-------."};
  static const SmArt WET = {11, "...####...." ".#######.#." "###########" "###########" ".---------."};
  bool wet = kind != WX_SUN && kind != WX_PARTLY && kind != WX_CLOUD, flash = kind == WX_STORM && (frame / 4) % 14 < 4;
  const SmArt &a = kind == WX_SUN ? (day ? SUN : MOON) : kind == WX_PARTLY ? PARTLY : kind == WX_CLOUD ? CLOUD : WET;
  uint32_t lit = kind == WX_SNOW || flash ? 0xF0F4FF : kind == WX_STORM ? 0x5F647D : wet ? 0x8C96AA : 0xE6EBF5;
  if (kind == WX_PARTLY && !day) lit = 0x8C96AA;
  int left = cx - a.w / 2, turn = frame / 16 & 1;   // the sun's rays take turns
  for (int i = 0; a.d[i]; i++) {
    char c = a.d[i];
    if (c == '.' || (!day && (c == 'o' || c == 'O'))) continue;
    px(left + i % a.w, top + i / a.w, c == '#' ? lit : c == '-' ? mix(0, lit, 0.45f) : c == 'g' ? 0x5F697D : c == 'm' || !day ? 0xFFF0B4 :
       c == 'y' ? 0xFFC828 : (c == 'O') == turn ? 0xFFA000 : 0x8C5000);
  }
  if (kind == WX_FOG) { for (int i = 0; i < 9; i++) { px(cx - 5 + i + (frame / 16) % 3, top + 5, 0); px(cx - 5 + i + (frame / 16) % 3, top + 6, 0xE6EBF5); } return; }
  if (wet) for (int i = 0; i < 4; i++) {
    int x = cx - 4 + i * 3 - (i > 1), y = top + 5 + (frame / (kind == WX_SNOW ? 12 : 5) + i * 2) % 3;
    px(x, y, kind == WX_SNOW ? 0xFFFFFF : 0x3C96FF);
    if (kind != WX_SNOW && y < top + 7) px(x, y + 1, 0x3C96FF);
  }
  if (kind == WX_STORM) for (int k = 0; k < 5; k++) { static const int8_t B[5] = {1, 0, 1, 0, -1}; for (int d = 0; d < 2; d++) px(cx + B[k] + d, top + 3 + k, 0xFFE628); }
}
// Days: high (item color) and low (blue).
static void smDays(const ShowItem &it, uint32_t frame, uint32_t ms) {
  int n = std::min(WX_DAYS, wx.fcN), off = SM_FLIP_DAYS ? smFlipOff(ms, n) : stripOff(ms, dayStripW()), today = wxToday();
  for (int i = 0; i < n; i++) {
    int cx = i * SM_COL + SM_COL / 2 + 1 - off;
    if (cx - SM_COL / 2 >= vW || cx + SM_COL / 2 < 0 || isnan(wx.fcHi[i]) || isnan(wx.fcLo[i])) continue;
    String hi((int)lroundf(wx.fcHi[i])), lo((int)lroundf(wx.fcLo[i]));
    uint32_t hc = it.rainbow ? hsv((millis() / 8 + i * 300) % 1536) : it.fg;
    smC(WX_DOW[(today + i) % 7], cx, smTall() ? 1 : 0, th().acc);
    int rain = isnan(wx.fcRain[i]) ? 0 : (int)lroundf(wx.fcRain[i]);
    if (!smTall()) {
      if (rain >= 10 && ms / 2000 % 2) smRainPct(rain, cx, 8); else smMini(wxKind(wx.fcCode[i]), true, cx, 8, frame + i * 7);
      smC(hi + "\x7f", cx + 1, 17, hc); smC(lo + "\x7f", cx + 1, 25, WX_LO);
      continue;
    }
    smIcon(wxKind(wx.fcCode[i]), true, 4, cx, 19, true, frame + i * 7);
    smFit(hi, SM_COL - 2, {9, 8}); printAt(hi, cx - textWidth(hi) / 2, 30 + pjf->cap, hc);
    smC(lo, cx, 44, WX_LO);
    smRainPct(rain, cx, 55);
  }
}
// ---- One panel: 12 hours and 5 days, each on one still screen (Hog's wife: no scrolling) ----
// Five columns of 13 LEDs. Hours: temperatures, the buddy's walk, a bar per hour for the chance of rain or snow, the times.
// Days: highs, the sky, lows, day names; the chance of rain or snow is a number under the cloud, from 30%.
static const uint32_t SM_LABEL = 0xF0E4CC, SM_NORAIN = 0x28323C;
static const int SM_RAINDAY = 50;                  // % from which rain or snow is likely: brighter bars
// Same colors as wgRain (wxgraph.ino): dim while it probably stays dry (Hog: a blue 10% bar looked like rain)
static uint32_t smRainColor(int pct) { return pct < SM_RAINDAY ? 0x34485E : pct < 70 ? 0x2878D2 : pct < 90 ? 0x46AAFF : 0x96E1FF; }
static int smX5(int k) { return 6 + k * 13; }
// 3x5 letters; N and % are 4 wide and W 5, or they can't be read. Returns the width with 1 LED of space.
static int smTinyChar(char ch, int x, int top, uint32_t c, bool draw) {
  static const char KEYS[] = "0123456789-%\"<ADEFHIMNOPRSTUWBCGKLQVXY";
  static const uint16_t ROWS[] = {075557, 026227, 071747, 071317, 055711, 074717, 074757, 071111, 075757, 075717, 000700, 0, 055000, 012421,   // an octal digit per row
    025755, 065556, 074647, 074644, 055755, 072227, 0, 0, 075557, 075744, 065655, 034216, 072222, 055557, 0, 065656, 034443, 034553, 055655, 044447, 025563, 055522, 055255, 055222};
  static const uint8_t N[5] = {9, 13, 11, 9, 9}, WIDE[5] = {17, 17, 21, 21, 10}, MM[5] = {17, 27, 21, 17, 17}, PCT[5] = {9, 1, 6, 8, 9};
  if (ch == ' ') return 2;
  if (ch == ':') { if (draw) { px(x, top + 1, c); px(x, top + 3, c); } return 2; }
  const char *p = strchr(KEYS, ch);
  int w = ch == 'W' || ch == 'M' ? 5 : ch == 'N' || ch == '%' ? 4 : 3;
  if (draw && ch && p) for (int r = 0; r < 5; r++) {
    int bits = ch == 'W' ? WIDE[r] : ch == 'M' ? MM[r] : ch == 'N' ? N[r] : ch == '%' ? PCT[r] : ROWS[p - KEYS] >> (12 - r * 3) & 7;
    for (int k = 0; k < w; k++) if (bits >> (w - 1 - k) & 1) px(x + k, top + r, c);
  }
  return w + 1;
}
// 4x7 digits: five numbers side by side keep a clear gap
static int smSlimChar(char ch, int x, int top, uint32_t c, bool draw) {
  static const uint8_t D[10][7] = {{6, 9, 9, 9, 9, 9, 6}, {2, 6, 2, 2, 2, 2, 7}, {6, 9, 1, 2, 4, 8, 15}, {14, 1, 1, 6, 1, 1, 14}, {1, 3, 5, 9, 15, 1, 1},
    {15, 8, 14, 1, 1, 9, 6}, {6, 8, 8, 14, 9, 9, 6}, {15, 1, 1, 2, 2, 4, 4}, {6, 9, 9, 6, 9, 9, 6}, {6, 9, 9, 7, 1, 1, 6}};
  if (ch == '-') { if (draw) { px(x, top + 3, c); px(x + 1, top + 3, c); } return 3; }
  int w = ch == '1' ? 3 : 4;
  if (draw && isdigit((unsigned char)ch)) for (int r = 0; r < 7; r++) for (int k = 0; k < w; k++) if (D[ch - '0'][r] >> (w - 1 - k) & 1) px(x + k, top + r, c);
  return w + 1;
}
static void smNarrow(const String &s, int cx, int top, uint32_t c, bool tiny) {   // centered, but kept on the panel
  auto put = tiny ? smTinyChar : smSlimChar;
  int w = -1;
  for (unsigned i = 0; i < s.length(); i++) w += put(s[i], 0, 0, 0, false);
  int x = constrain(cx - w / 2, 0, vW - w);
  for (unsigned i = 0; i < s.length(); i++) x += put(s[i], x, top, c, true);
}
// Five temperatures; one of three characters (100, -10) makes the whole row small, or they would run together.
static void smTemps(const float *v, int step, int top, bool low) {
  bool tiny = false;
  for (int k = 0; k < 5; k++) { long t = lroundf(v[k * step]); tiny |= t > 99 || t < -9; }
  for (int k = 0; k < 5; k++) smNarrow(String((int)lroundf(v[k * step])), smX5(k), top + tiny, low ? WX_LO : tempColor(v[k * step]), tiny);
}
static bool smStillHours() { return smOn() && !smTall() && wx.hrN >= 13; }
static bool smStillDays() {
  if (!smOn() || smTall() || wx.fcN < 5) return false;
  for (int i = 0; i < 5; i++) if (isnan(wx.fcHi[i]) || isnan(wx.fcLo[i])) return false;
  return true;
}
static void smHourNames() {
  for (int k = 0; k < 5; k++) {
    String s = k ? hourName(wx.hr0 + k * 3) : String("NOW");
    if (s.endsWith("M")) s.remove(s.length() - 1);                    // "6P"
    smNarrow(s, smX5(k) + (k == 1) * (s.length() - 1), 27, SM_LABEL, true);   // NOW is wide: its neighbour moves over
  }
}
// The pictures of holidays, birthdays and countdown days (HOL_ART in wxgraph.ino, same colors), 9 x 8 LEDs.
static const char *const SM_HOL[HO_COUNT] = {
  "....Y....""...GGG...""..G1GGG..""...GGG...""..GG2GG.."".G3GGG1G.""GGGGG2GGG""....N....",   // Christmas tree
  "....Y....""....B....""..WWWWW.."".WPWPWPW."".PPPPPPP."".YPYPYPY."".PPPPPPP.""WWWWWWWWW",   // birthday cake
  "....Y...."".R..Y..B.""..R...B..""YY..W..YY""..B...R.."".B..Y..R.""....Y...."".........",   // fireworks
  "SBWBRRRRR""SWBWWWWWW""SBWBRRRRR""SWWWWWWWW""SRRRRRRRR""SWWWWWWWW""SRRRRRRRR""S........",   // flag
  "....GG...""..OoOoO.."".OOoOoOO.""OOKOOOKOO""OKKOOOKKO""OKOOOOOKO"".OKKKKKO.""..OOOOO..",   // pumpkin
  ".RR...RR.""RWWR.RRRR""RWRRRRRRR""RRRRRRRRR"".RRRRRRR.""..RRRRR..""...RRR...""....R....",   // heart
  "..GG.GG..""...GGG...""GG..G..GG""GGG.g.GGG"".GGGgGGG.""GG..g..GG""....g....""...gg....",   // shamrock
  "...PPP...""..YYYYY.."".PYPYPYP."".BBBBBBB.""BWBBWBBWB""PYPYPYPYP"".PPPPPPP.""..PPPPP..",   // egg
  ".RRR.....""ROOYR..T.""ROYNYRTKY""ROYNNNTR."".RNNNNNR.""..NNNNN..""...NNN...""..YY.YY..",   // turkey
  "WW.....WW"".WWBBBWW.""..WBBBW..""...BBB...""..BYYBB..""..BBYYB..""...BBB...""....B....",   // tie
};
// The same as drawDaysGraph (wxgraph.ino): high, sky, low, day, and the sky moves the same way: the suns come up and
// twinkle, every day has its own clouds going their own way. When rain or snow matters the cloud gets lower and the chance
// ("60%") or the amount (3") stands under it. A holiday's picture takes turns with that day's sky.
static void smArt(const SmArt &a, int left, int top, int end, uint32_t lit, bool turn, bool flip = false) {   // rows from end down stay dark
  for (int i = 0; a.d[i]; i++) {
    const char c = a.d[i];
    const int y = top + i / a.w, x = i % a.w;
    if (c != '.' && y < end) px(left + (flip ? a.w - 1 - x : x), y, c == '#' ? lit : c == '-' ? mix(0, lit, 0.45f) : c == 'y' ? 0xFFC828 : (c == 'O') == turn ? 0xFFA000 : 0x8C5000);
  }
}
static void smDaySky(int kind, int sky, const String &note, uint32_t c, int cx, int k, uint32_t ms) {
  if (kind == WX_FOG) {                            // two treetops over a rolling gray bank, and the word when no chance needs the room
    const uint32_t f = ms / 40 + k * 7;
    for (int x = -5; x <= 5; x++) {
      const int top = 10 + ((int)sin8(x * 24 + f * 2) - 128) / 80;
      for (int y = 8; y < 12; y++) {
        const int half = (y - 7) / 2;
        const bool tree = abs(x + 3) <= half || abs(x - 2) <= half;
        if (y >= top) px(cx + x, y, y == top ? tree ? 0x55806A : 0x4B5160 : 0x9098A8); else if (tree) px(cx + x, y, 0x2E9658);
      }
    }
    smNarrow(note.length() ? note : String("FOG"), cx, 13, note.length() ? c : 0xA0A8B8, true);
    return;
  }
  static const SmArt SUN = {9, "....o...." ".O.yyy.O." "..yyyyy.." "o.yyyyy.o" "..yyyyy.." ".O.yyy.O." "....o...."}, HALF = {9, "O..yyy..O" "..yyyyy.." "o.yyyyy.o" "..yyyyy.."},
    CLOUD[3] = {{9, "...###..." ".#######." "#########" "#########" ".-------."}, {9, ".###....." "#####.##." "#########" "#########" ".-------."}, {9, ".....###." ".##.#####" "#########" "#########" "..------."}},
    BACK = {7, "..###.." ".#####." "#######" "#######"}, PUFF = {6, "..##.." ".#####" "######"};
  const bool wet = kind == WX_RAIN || kind == WX_SNOW || kind == WX_STORM, low = note.length() > 0;   // low: only rows 8-11, the note is below
  const uint32_t f = ms / 40 + k * 7;
  const bool turn = f / 16 & 1, flash = kind == WX_STORM && f / 4 % 14 < 4, flip = wgSeed >> k & 1;
  const int side = (wgSeed / 3 + k) & 1 ? 1 : -1, end = low ? 12 : 17, one = (wgSeed + k) % 3;
  auto sway = [&](int from, int to, int id) { const int w = wgSway(100, k * 3 + id, ms) + 100; return cx + from + w * (to - from + 1) / 201; };   // a column from..to
  if (wet) {
    smArt(CLOUD[one], sway(-6, -3, 0), 8, 12, kind == WX_RAIN ? 0x8C96AA : kind == WX_STORM && !flash ? 0x5F647D : 0xE6EBF5, turn, flip);
    if (kind == WX_STORM) for (int j = 0; j < 4; j++) { static const int8_t B[4] = {1, 0, 1, 0}; for (int d = 0; d < 2; d++) px(cx + B[j] + d, 8 + j, 0xFFE628); }
  } else {
    if (sky < 4) { if (low) smArt(HALF, cx - 4 + (sky == 3) * side * 2, 8 + wgRise(ms, k, 4), end, 0, turn); else smArt(SUN, cx - 4 + (sky == 3) * side, (sky ? 8 : 9) + wgRise(ms, k, 9), end, 0, turn); }
    if (sky == 1) smArt(PUFF, sway(-6, 0, 0), low ? 10 : 14, end, 0xE6EBF5, turn, flip);
    if (sky == 4) smArt(BACK, sway(-6, -3, 1), 8, end, 0x454C5C, turn, !flip);
    if (sky >= 3) smArt(BACK, sway(-3, -1, 2), low ? 8 : 10, end, 0x5F697D, turn, flip);
    if (sky >= 2) smArt(CLOUD[one], sway(-6, -3, 0), low ? 9 : 12, end, sky == 4 ? 0x969EB0 : 0xE6EBF5, turn, flip);
  }
  if (low) smNarrow(note, cx, 13, c, true);
}
static void smDays5(const ShowItem &, uint32_t frame, uint32_t ms) {
  if (!ms) { wgFindHolidays(); wgSeed = random(256); }
  smTemps(wx.fcHi, 1, 0, false);
  smTemps(wx.fcLo, 1, 19, true);
  int today = wxToday();
  for (int k = 0; k < 5; k++) {
    int cx = smX5(k), pop = isnan(wx.fcRain[k]) ? 0 : (int)wx.fcRain[k];
    if (wgHol[k] >= 0 && ms / 2500 % 2) {
      const char *a = SM_HOL[wgHol[k]];
      for (int i = 0; i < 72; i++) if (a[i] != '.') px(cx - 4 + i % 9, 9 + i / 9, holColor(a[i], frame));
    } else {
      bool snow; String s = wgAmount(k, &snow);
      uint32_t c = snow ? 0xFFFFFF : wgChanceColor(pop);
      if (s.length()) { if (wxF()) s += '"'; } else s = wgChance(pop);
      smDaySky(wgKind(wx.fcCode[k], wx.fcHi[k], pop), wgSky(k), s, c, cx, k, ms);
    }
    smNarrow(String(WX_DOW[(today + k) % 7]).substring(0, 2), cx, 27, SM_LABEL, true);
  }
}
// Rain or snow coming: when, and a bar for every 15 minutes of the next 2 hours.
static void smRainSoon(const ShowItem &it, uint32_t frame, uint32_t ms) {
  bool snow; int ends, m = rainSoon(&snow, &ends);
  smLine(smShort(rainSoonText(m, snow, ends)), 0, snow ? 0xFFFFFF : WX_PCT, ms / 40);
  const int base = smTall() ? 52 : 30, room = base - 10;
  float grow = std::min(1.f, ms / 600.f);
  for (int i = 0; i < wx.mnN; i++) {
    int h = (int)(wxRainBar(i, room) * grow);
    for (int y = base - h; y < base; y++) for (int dx = 0; dx < 6; dx++) px(1 + i * 7 + dx, y, wxRainColor(i));
  }
  for (int x = 0; x < vW; x++) px(x, base, 0x505A6E);
  if (smTall()) { smText("NOW", 1, 56, th().acc); smC("1H", 32, 56, th().dim); smText("2H", vW - 1 - smW("2H"), 56, th().dim); }
}
// Details: two panels show all five; one panel shows them in turn, name above, value below.
static void smDetails(const ShowItem &it, uint32_t frame, uint32_t ms) {
  static const char *const NAME[] = {"WIND", "GUSTS", "HUMID", "UV", "DEW"}, *const LONG_NAME[] = {"WIND", "GUSTS", "HUMIDITY", "UV INDEX", "DEW POINT"};
  auto num = [](float v) { return isnan(v) ? String("-") : String((int)lroundf(v)); };
  String v[5] = {(wx.windDir >= 0 ? String(WIND_DIR[((wx.windDir + 22) / 45) % 8]) + " " : String("")) + num(wx.wind), num(wx.gust),
                 num(wx.hum) + "%", num(wx.uv), num(wx.dew) + "\x7f"};
  uint32_t uc = isnan(wx.uv) ? th().main : uvColor(wx.uv);
  if (smTall()) {
    for (int r = 0; r < 5; r++) { smText(NAME[r], 2, 3 + r * 12, th().acc); smText(v[r], vW - 2 - smW(v[r]), 3 + r * 12, r == 3 ? uc : th().main); }
    return;
  }
  int r = ms / 2000 % 5;
  smC(LONG_NAME[r], vW / 2, 2, th().acc);
  String unit = r < 2 ? (wxF() ? "MPH" : "KMH") : "";
  setFont(10);
  // wind: the direction small, in front of the number
  String dir = r == 0 && wx.windDir >= 0 ? v[0].substring(0, v[0].indexOf(' ')) : "", big = r == 0 ? num(wx.wind) : r == 2 ? num(wx.hum) : v[r];
  if (r == 2) unit = "%";
  int bw = textWidth(big), x = (vW - bw - (dir.length() ? smW(dir) + 3 : 0) - (unit.length() ? smW(unit) + 3 : 0)) / 2;
  if (dir.length()) x = smText(dir, x, 22, th().main) + 2;
  printAt(big, x, 13 + pjf->cap, r == 3 ? uc : th().main);
  smText(unit, x + bw + 3, 22, th().main);
}
// Air quality: the number and its level in the level's color, and the scale with a marker.
static void smAir(const ShowItem &it, uint32_t frame, uint32_t ms) {
  int a = aqiNow();
  if (a < 0) return;
  uint8_t c = aqiCat(a);
  String s(a);
  int bar = smTall() ? 57 : 20;
  if (smTall()) {
    smC("AIR QUALITY", vW / 2, 2, th().acc);
    setFont(13); printAt(s, (vW - textWidth(s)) / 2, 14 + pjf->cap, AQI_COLOR[c]);
    smLine(AQI_WORD[c], 41, AQI_COLOR[c], ms / 40);
  } else {
    setFont(10);
    int w = smW("AIR") + 5, x = (vW - w - textWidth(s)) / 2;
    smText("AIR", x, 5, th().acc); printAt(s, x + w, 0 + pjf->cap, AQI_COLOR[c]);
    smLine(AQI_WORD[c], 24, AQI_COLOR[c], ms / 40);
  }
  for (int k = 0; k < 6; k++) for (int x = 2 + k * 10; x < 11 + k * 10; x++) for (int y = bar; y < bar + 2; y++) px(x, y, AQI_COLOR[k]);
  int p = 2 + c * 10 + aqiPos(a, 9);
  for (int y = bar - 2; y < bar + 2; y++) px(p, y, 0xFFFFFF);
}
// Sun and moon: the moon tonight and its name, sunrise and sunset; two panels also how long the day is.
static void smSun(const ShowItem &it, uint32_t frame, uint32_t ms) {
  int phase = moonPhase(), y = smTall() ? 6 : 0;
  auto hm = [](int m) { String s = hhmm(m); int sp = s.indexOf(' '); return sp < 0 ? s : s.substring(0, sp); };   // the arrow says which half of the day
  wxSprite(WXS_MOON0 + moonIcon(phase, wxLatNow), 12, y + 11);
  if (wx.sunrise >= 0) { sunGlyph(27, y + 1, true); smText(hm(wx.sunrise), 41, y + 2, th().main); }
  if (wx.sunset >= 0) { sunGlyph(27, y + 13, false); smText(hm(wx.sunset), 41, y + 14, th().main); }
  if (smTall() && wx.sunrise >= 0 && wx.sunset > wx.sunrise) {
    int d = wx.sunset - wx.sunrise;
    smC("DAY " + String(d / 60) + "H " + String(d % 60) + "M", vW / 2, 39, th().dim);
  }
  smLine(MOON_NAME[phase], smTall() ? 53 : 24, th().acc, ms / 40);
}
// One alert: a bar with the level (flashing for warnings), what it is, and until when.
static void smAlert(const WxAlert &a, const String &until, bool lit, uint32_t frame) {
  uint32_t col = ALERT_COLOR[a.level], ink = lit ? 0 : col;
  for (int y = 0; y < 9; y++) for (int x = 0; x < vW; x++) px(x, y, lit || y == 0 || y == 8 ? col : 0);
  smC(ALERT_WORD[a.level], vW / 2, 1, ink);
  setFont(smTall() ? 10 : 9);
  int w = textWidth(a.title), over = w - (vW - 2), t = frame % (50 + std::max(over, 0));
  printAt(a.title, over <= 0 ? (vW - w) / 2 : 1 - std::min(over, std::max(0, t - 25)), textBaseline(curFont, smTall() ? 14 : 11, smTall() ? 34 : 11), 0xFFFFFF);
  smLine(until, smTall() ? 53 : 24, col, frame);
}
// ---- Stocks ----
// Two panels: name, price, the day's change, when that was and today's line. One: the line is beside the change and, in the
// second half, the time.
static int smTinyW(const String &s) { int w = -1; for (unsigned i = 0; i < s.length(); i++) w += smTinyChar(s[i], 0, 0, 0, false); return w; }
static void smStock(const ShowItem &it, const StkQ &q, uint32_t ms, uint32_t per) {
  const uint32_t col = stkColor(q); const String pct = q.pct.substring(1);
  smLine(stkShort(q.name), smTall() ? 1 : 0, th().acc, ms / 40);
  int bw = smW(pct) + 7, bx = smTall() ? (vW - bw) / 2 : 1, by = smTall() ? 28 : 24;
  if (smTall()) { smFit(q.price, vW - 2, {10, 9, 8}); drawText(q.price, (vW - textWidth(q.price)) / 2, textBaseline(curFont, 10, 16), it, millis()); }
  else { smFit(q.price, vW - 2, {9, 8}); drawText(q.price, (vW - textWidth(q.price)) / 2, textBaseline(curFont, 8, 14), it, millis()); }
  for (int r = 0; r < 3; r++) for (int x = -r; x <= r; x++) px(bx + 2 + x, q.up ? by + 2 + r : by + 4 - r, col);   // up or down
  smText(pct, bx + 7, by, col);
  int x0 = smTall() ? 1 : bx + bw + 3, w = vW - 1 - x0, h = smTall() ? 16 : 8, y1 = vH - 1;
  if (smTall()) smC(stkAsOf(q, vW - 2, smW), vW / 2, 37, th().dim);
  else if (ms * 2 > per) {
    const String t = stkAsOf(q, w, smTinyW); int x = vW - 1 - smTinyW(t);
    for (unsigned i = 0; i < t.length(); i++) x += smTinyChar(t[i], x, 25, th().dim, true);
    if (t.length()) return;
  }
  if (q.n < 2 || w < 8) return;
  cg.rgb(col);
  for (int i = 1; i < q.n; i++) cg.drawLine(x0 + (i - 1) * (w - 1) / (q.n - 1), y1 - q.v[i - 1] * (h - 1) / 63, x0 + i * (w - 1) / (q.n - 1), y1 - q.v[i] * (h - 1) / 63, 0);
}
// ---- Kitchen timer (boards with motion taps) ----
// Big minutes:seconds, a bar that empties (part 0..1000), and a short word. Also DONE, flashing (show).
static void smTimer(const String &num, bool show, int part, const String &word, uint32_t wordC) {
  const bool digits = isdigit((unsigned char)num[0]);   // fonts 13 and 14 have no letters
  smFit(num, vW - 2, {uint8_t(!digits ? 10 : smTall() ? 14 : 13), uint8_t(digits ? 13 : 9), 10, 9});
  int h = smTall() ? 38 : 21;
  if (show) printAt(num, (vW - textWidth(num)) / 2, textBaseline(curFont, 0, h), th().main);
  if (part >= 0) for (int x = 2; x < vW - 2; x++) for (int y = 0; y < (smTall() ? 3 : 1); y++) px(x, h + (smTall() ? 4 : 1) + y, (x - 2) * 1000 < part * (vW - 4) ? th().acc : 0x202020);
  smC(word, vW / 2, smTall() ? 53 : 25, wordC);
}
