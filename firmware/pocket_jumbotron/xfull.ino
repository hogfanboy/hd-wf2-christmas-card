// Fuller screens for walls of 256x128 LEDs (4x4 P5 or 2x2 P2.5, fine.h): there is room to show more at a glance, so the
// clock also shows the weather now and the next hours, and the weather screen also shows the next five days. Everything
// else plays as on one panel with every LED used. Positions here are in LEDs (256x128), not canvas pixels.
#if HAS_FINE
// Letter heights on this wall, in LEDs: our PJ letters at their normal size (thin 9, 11, 16, 24) and at double size.
enum : uint8_t { FF_9, FF_11, FF_16, FF_24, FF_34, FF_18T, FF_22, FF_32, FF_48, FF_68 };
static bool ffEdge = false;                        // a black edge around the letters: an effect plays behind them
static const PJFontDef &ffDef(uint8_t f) { return f < FF_18T ? PJ_FONTS[f] : PJX2_FONTS[f - FF_18T]; }
static int ffAdv(uint8_t f, char c) {              // the double size steps exactly twice as far
  const uint8_t u = c, i = (u >= 32 && u <= 127 ? u : '?') - 32;
  return f < FF_18T ? PJ_FONTS[f].g[i].adv : 2 * PJ_FONTS[f - FF_18T].g[i].adv;
}
static int ffW(uint8_t f, const String &s) {
  int w = 0; for (unsigned i = 0; i < s.length(); i++) w += ffAdv(f, s[i]);
  return s.length() ? w - (f < FF_18T ? PJ_FONTS[f].gap : 2 * PJ_FONTS[f - FF_18T].gap) : 0;
}
static int ffText(uint8_t f, const String &s, int X, int top, uint32_t c, int rainbow = -1) {   // returns the X after it; rainbow = time: a color per letter
  const PJFontDef &d = ffDef(f);
  const int base = top + d.cap;
  if (ffEdge) for (int k = 0; k < 9; k++) if (k != 4) for (int i = 0, x = X + k % 3 - 1; i < (int)s.length(); i++) { fineGlyph(d, s[i], x, base + k / 3 - 1, 0); x += ffAdv(f, s[i]); }
  for (unsigned i = 0; i < s.length(); i++) { fineGlyph(d, s[i], X, base, rainbow < 0 ? c : hsv((rainbow / 4 + i * 120) % 1536)); X += ffAdv(f, s[i]); }
  return X;
}
static void ffC(uint8_t f, const String &s, int cx, int top, uint32_t c) { ffText(f, s, cx - ffW(f, s) / 2, top, c); }
static uint8_t ffFit(const String &s, int maxW, std::initializer_list<uint8_t> fonts) {   // the first that fits, else the last
  uint8_t f = FF_9;
  for (uint8_t k : fonts) { f = k; if (ffW(f, s) <= maxW) break; }
  return f;
}
static String ffDeg(float t) { return String((int)lroundf(t)) + "\x7f"; }
static void ffRule(int Y) { for (int X = 6; X < FINE_W - 6; X++) fineDot(X, Y, 0x303848); }
static const int FF_COL = FINE_W / 5;              // five columns along the bottom, from Y 70 down
static void ffColumn(int c, const String &head, uint32_t headC, int kind, bool day, uint32_t frame) {
  const int cx = 1 + c * FF_COL + FF_COL / 2;
  ffC(FF_11, head, cx, 74, headC);
  frame += c * 7;
  const bool snow = kind == WX_SNOW, moonUp = !day && (kind == WX_SUN || kind == WX_PARTLY);
  if (snow || kind == WX_RAIN || kind == WX_STORM) fineFall(snow, cx - 10, 22, 102, 13, 3, frame);
  if (kind == WX_STORM && (frame / 4) % 12 < 2) { fineLine(cx + 2, 102, cx - 3, 108, 2, 0xFFF07A); fineLine(cx - 3, 108, cx + 2, 108, 2, 0xFFF07A); fineLine(cx + 2, 108, cx - 2, 114, 2, 0xFFF07A); }
  fineSprite(WX_MID[moonUp ? kind == WX_SUN ? 7 : 8 : kind], kind == WX_SUN || kind == WX_PARTLY || kind == WX_CLOUD ? cx : cx + 3, 101);
}
bool fullOn() { return fineOn(); }
// Clock: the time and date on the left, the weather now on the right, below them the next hours (every second one).
// false = no weather known: the caller draws the plain big clock.
bool fullClock(const ShowItem &it, const struct tm &lt, const char *hm, bool h12, uint32_t frame, uint32_t now) {
  if (!wx.ok || !wx.hrN || millis() - wx.at > 3UL * 3600 * 1000) return false;
  ffEdge = it.effect != FX_NONE;
  const int right = 220;                           // center of the weather; the time gets what is left of it
  const char *pm = lt.tm_hour < 12 ? "AM" : "PM";
  const int pw = h12 ? ffW(FF_16, pm) + 5 : 0;
  const uint8_t f = ffFit(hm, 180 - pw, {FF_48, FF_34});
  int x = 92 - (ffW(f, hm) + pw) / 2;
  x = ffText(f, hm, std::max(3, x), 4, it.fg, it.rainbow ? (int)(now % 6144) : -1);
  if (h12) ffText(FF_16, pm, x - 2, 4, it.rainbow ? 0xFFFFFF : it.fg);
  char d[24]; strftime(d, sizeof(d), "%A %b %e", &lt);
  String date = upcase(d); date.replace("  ", " ");
  ffC(ffFit(date, 180, {FF_11, FF_9}), date, 92, 56, th().acc);
  wxMiniDN(wxKind(wx.code), wx.day, right / 2, 9, frame);
  const String t = ffDeg(wx.temp);
  ffC(FF_24, t, right + 4, 42, it.rainbow ? 0xFFFFFF : it.fg);
  ffRule(70);
  const int first = 1 + std::max(0, (int)((millis() - wx.at) / 3600000UL));   // the forecast can be an hour or two old
  for (int c = 0; c < 5; c++) {
    const int k = first + 2 * c;
    if (k >= wx.hrN) break;
    const int hr = wx.hr0 + k;
    ffColumn(c, hourName(hr), th().acc, wxKind(wx.hrCode[k]), wx.hrDay[k], frame);
    ffC(FF_11, ffDeg(wx.hrT[k]), 3 + c * FF_COL + FF_COL / 2, 116, tempColor(wx.hrT[k]));
  }
  ffEdge = false;
  return true;
}
// Weather now: icon, temperature, today's high and low, the line that takes turns, and the next five days below.
void fullNow(const ShowItem &it, int kind, int moon, const String &line, uint32_t lineC, uint32_t frame, uint32_t now) {
  ffEdge = it.effect != FX_NONE;
  wxIcon(kind, wx.day, moon, frame, 21, 17);
  const String t = ffDeg(wx.temp);
  const uint8_t f = ffFit(t, 112, {FF_48, FF_34});
  ffText(f, t, 144 - ffW(f, t) / 2, 4, it.fg, it.rainbow ? (int)(now % 6144) : -1);
  const String hl[2] = {String((int)lroundf(wx.hi)), String((int)lroundf(wx.lo))};
  for (int i = 0; i < 2; i++) {
    const uint8_t n = ffFit(hl[i], 37, {FF_16, FF_11});
    ffText(n, hl[i], ffText(FF_16, i ? "L" : "H", 204, 6 + 24 * i, i ? WX_LO : WX_HI) + 1, (n == FF_16 ? 6 : 11) + 24 * i, th().main);
  }
  ffC(ffFit(line, 166, {FF_11, FF_9}), line, 170, 56, lineC);
  ffRule(70);
  const int today = wxToday();
  for (int c = 0; c < 5 && c + 1 < wx.fcN; c++) {
    const int i = c + 1;                           // today is above
    if (isnan(wx.fcHi[i]) || isnan(wx.fcLo[i])) continue;
    ffColumn(c, WX_DOW[(today + i) % 7], th().acc, wxKind(wx.fcCode[i]), true, frame);
    const String hi = String((int)lroundf(wx.fcHi[i])), lo = String((int)lroundf(wx.fcLo[i]));
    const uint8_t n = ffFit(hi + lo, FF_COL - 11, {FF_11, FF_9});
    const int cx = 1 + c * FF_COL + FF_COL / 2, y = n == FF_11 ? 116 : 117, w = ffW(n, hi) + 7 + ffW(n, lo);
    ffText(n, hi, cx - w / 2, y, th().main); ffText(n, lo, cx - w / 2 + w - ffW(n, lo), y, WX_LO);
  }
  ffEdge = false;
}
#else
bool fullOn() { return false; }
bool fullClock(const ShowItem &, const struct tm &, const char *, bool, uint32_t, uint32_t) { return false; }
void fullNow(const ShowItem &, int, int, const String &, uint32_t, uint32_t, uint32_t) {}
#endif
