// ---------- Weather graphs: the next 12 hours and the next 5 days, each on one still screen ----------
// Both read the same way: numbers on top, a shape in the temperature colors, blue bars for the chance of rain or
// snow, and the hour or weekday at the bottom. Hours: one line. Days: a band from each day's low to its high.
// The 24-hour and 10-day choices keep the sliding strips (weather.ino). The app draws the same in web/app/3-weather.js.
static const uint32_t WG_LABEL = 0xF0E4CC, WG_BASE = 0x28323C;
// A chance of rain or snow also shows in its bar's color: under 50% stays a dim gray-blue (it probably won't), then
// brighter blue in steps from 50%, 70% and 90%.
static uint32_t wgRain(int pop) { return pop < 50 ? 0x34485E : pop < 70 ? 0x2878D2 : pop < 90 ? 0x46AAFF : 0x96E1FF; }
class WgGlyph : public Adafruit_GFX {              // catches one letter of the built-in 5x7 font, a byte per column
 public:
  uint8_t col[6];
  WgGlyph() : Adafruit_GFX(6, 8) {}
  void drawPixel(int16_t x, int16_t y, uint16_t) override { if (x >= 0 && x < 6 && y >= 0 && y < 8) col[x] |= 1 << y; }
};
static int wgChar(char ch, int x, int top, uint32_t c, bool draw) {   // as wide as its ink; returns that + 1
  static WgGlyph g;
  memset(g.col, 0, sizeof(g.col));
  g.drawChar(0, 0, ch, 1, 1, 1);
  int a = 0, b = 5;
  while (a < 5 && !g.col[a]) a++;
  while (b > a && !g.col[b]) b--;
  if (draw) for (int i = a; i <= b; i++) for (int y = 0; y < 8; y++) if (g.col[i] >> y & 1) px(x + i - a, top + y, c);
  return b - a + 2;
}
static void wgSmall(const String &s, int cx, int top, uint32_t c) {   // small letters, centered
  int w = -1;
  for (unsigned i = 0; i < s.length(); i++) w += wgChar(s[i], 0, 0, 0, false);
  int x = cx - w / 2;
  for (unsigned i = 0; i < s.length(); i++) x += wgChar(s[i], x, top, c, true);
}
static void wgBig(float t, int cx, int top, uint32_t c) {             // an 11-LED-high temperature, kept on the panel
  String s = String((int)lroundf(t));
  setFont(9);
  int w = textWidth(s);
  printAt(s, constrain(cx - w / 2, 0, W - w), top + pjf->cap, c);
}
static int wgX(int k) { return 11 + k * 26 + (k == 4 ? 2 : 0); }       // the middle of column k (0-4)
static void wgSpan(float &lo, float &hi, float least) {               // a steady day stays a nearly flat line
  if (hi - lo < least) { float m = (hi + lo) / 2; lo = m - least / 2; hi = m + least / 2; }
}
static bool wgHoursOk() { return wx.hrN >= 13; }
static bool wgDaysOk() {
  if (wx.fcN < 5) return false;
  for (int i = 0; i < 5; i++) if (isnan(wx.fcHi[i]) || isnan(wx.fcLo[i])) return false;
  return true;
}
// Rain, snow or lightning over the hours and days that expect it (a chance of 50% or more, like the bright bars), in
// rows 13-35 only: never on a number, and behind the lines (wgTop / wgBot = each column's line rows).
static uint8_t wgTop[W], wgBot[W];
static void wgPut(int x, int y, uint32_t c) {
  if (x < 0 || x >= W || y < 13 || y > 35 || y == wgTop[x] || y == wgTop[x] + 1 || y == wgBot[x] || y == wgBot[x] + 1) return;
  px(x, y, c);
}
static void wgFall(int code, float t, int pop, int x0, int w, int n, uint32_t f) {   // n = drops at 50%; 70% and 90% add more
  if (pop < 50) return;
  int kind = wxKind(code);
  if (kind != WX_RAIN && kind != WX_SNOW && kind != WX_STORM) kind = t <= (wxF() ? 32 : 0) ? WX_SNOW : WX_RAIN;
  n += (pop >= 70) + (pop >= 90);
  for (int i = 0; i < n; i++) {
    int x = x0 + 1 + i * (w > 15 ? 8 : 3) % (w - 2);
    if (kind == WX_SNOW) {
      int y = 12 + (f / 3 + i * 9) % 25;
      wgPut(x, y, 0xFFFFFF); wgPut(x - 1, y, 0xFFFFFF); wgPut(x + 1, y, 0xFFFFFF); wgPut(x, y - 1, 0xFFFFFF); wgPut(x, y + 1, 0xFFFFFF);
    } else {
      int y = 13 + (f * 3 / 4 + i * 9) % 24;
      wgPut(x, y, WX_DROP); wgPut(x, y - 1, WX_DROP); wgPut(x, y - 2, WX_DROP);
    }
  }
  if (kind == WX_STORM && (f / 4) % 14 < 2) {      // a bolt
    static const int8_t B[] = {2, 1, 0, 0, -1, 2, 1, 0, 0, -1, -2};
    for (int j = 0; j < 11; j++) for (int d = 0; d < 2; d++) px(x0 + w / 2 + B[j] + d, 14 + j, 0xFFF07A);
  }
}
// How much snow ("3", "<1"), or on a really wet day rain (about 1 inch / 24 mm or more), day k is expected to bring: inches
// with °F, else cm of snow and mm of rain. "" when it isn't likely (under 50%) or too little to matter (light rain:
// the bar says enough). A whole day's total: today's includes what already fell.
static String wgAmount(int k, bool *snow) {
  *snow = false;
  if (k >= wx.fcN || isnan(wx.fcRain[k]) || wx.fcRain[k] < 50) return "";
  float v = isnan(wx.fcSnow[k]) ? 0 : wx.fcSnow[k] / (wxF() ? 2.54f : 1);
  if (v >= 0.1f) { *snow = true; return v < 1 ? String("<1") : String((int)lroundf(v)); }
  if (isnan(wx.fcWet[k]) || wx.fcWet[k] < 24) return "";
  return String((int)lroundf(wx.fcWet[k] / (wxF() ? 25.4f : 1)));
}
// A steady day (the 12 hours stay within 5 °F / 3 °C) has a nearly flat line, so the sky fills the room above it: an
// icon for every 3 hours, rain or snow only at 50% or more.
static bool wgSteady() {
  float lo = 999, hi = -999;
  for (int i = 0; i < 13; i++) { lo = std::min(lo, wx.hrT[i]); hi = std::max(hi, wx.hrT[i]); }
  return hi - lo <= (wxF() ? 5.5f : 3);
}
static void wgSky(uint32_t frame) {
  for (int k = 0; k < 5; k++) {
    int c = k * 3, best = c;
    for (int i = c; i < c + 3 && i < 13; i++) if (wx.hrPop[i] >= 50 && wx.hrPop[i] > wx.hrPop[best]) best = i;
    int kind = wxKind(wx.hrCode[best]);
    if (wx.hrPop[best] < 50 && (kind == WX_RAIN || kind == WX_SNOW || kind == WX_STORM)) kind = WX_CLOUD;
    wxMiniDN(kind, wx.hrDay[best], wgX(k), 21, frame + k * 7);
  }
}
static void drawHoursGraph(const ShowItem &, uint32_t frame, uint32_t) {
  float lo = 999, hi = -999;
  for (int i = 0; i < 13; i++) { lo = std::min(lo, wx.hrT[i]); hi = std::max(hi, wx.hrT[i]); }
  wgSpan(lo, hi, wxF() ? 8 : 4.5f);
  bool sky = wgSteady();
  if (sky) wgSky(frame);
  for (int x = 4; x < 124; x++) {
    float h = (x - 4) / 119.0f * 12;
    int i = std::min(11, (int)h);
    float f = h - i, t = wx.hrT[i] * (1 - f) + wx.hrT[i + 1] * f;
    int top = sky ? 34 - (int)lroundf((t - lo) / (hi - lo) * 4) : 32 - (int)lroundf((t - lo) / (hi - lo) * 16);
    uint32_t c = tempColor(t), fill = mix(0, c, 0.28f);
    for (int y = top; y < 36; y++) px(x, y, y < top + 2 ? c : fill);
    wgTop[x] = wgBot[x] = top;
    int pop = wx.hrPop[std::min(12, (int)(h + 0.5f))], b = (int)lroundf(pop * 0.14f);
    if ((x - 4) % 10 < 9) for (int y = 52 - b; y < 53; y++) px(x, y, b ? wgRain(pop) : WG_BASE);
  }
  for (int k = 0; k < 13; k++) {
    int a = std::max(4, 4 + (k * 119 - 59) / 12), z = std::min(124, 4 + (k * 119 + 60) / 12);
    if (!sky && z - a > 3) wgFall(wx.hrCode[k], wx.hrT[k], wx.hrPop[k], a, z - a, 2, frame + k * 11);
  }
  for (int k = 0; k < 5; k++) {
    wgBig(wx.hrT[k * 3], wgX(k), 1, tempColor(wx.hrT[k * 3]));
    String s = k ? hourName(wx.hr0 + k * 3) : String("NOW");
    if (s.endsWith("M")) s.remove(s.length() - 1);                    // "6P": 5 of them fit
    wgSmall(s, wgX(k), 56, WG_LABEL);
  }
}
// A little picture (9 x 11 LEDs) for a holiday, birthday or countdown day among the 5 days, one per HO_* outfit.
// Letters are colors (holColor); 1-3 are the tree's lights, which take turns.
static const char *const HOL_ART[HO_COUNT] = {
  "....Y....""....G....""...GGG...""..GG1GG..""...GGG...""..G2GGG.."".GGGGG3G.""..GGGGG.."".GG1GGGG.""GGGGGG2GG""....N....",   // Christmas tree
  "....Y....""....O....""....B....""....B....""..WWWWW.."".WPWPWPW."".PPPPPPP."".PYPYPYP."".PPPPPPP."".PPPPPPP.""WWWWWWWWW",   // birthday cake
  ".........""....Y....""R...Y...B"".R..Y..B.""..R...B..""YYY.W.YYY""..B...R.."".B..Y..R.""B...Y...R""....Y...."".........",  // fireworks
  "S........""SBWBRRRRR""SWBWWWWWW""SBWBRRRRR""SWWWWWWWW""SRRRRRRRR""SWWWWWWWW""SRRRRRRRR""S........""S........""S........",   // flag
  ".....G...""....G....""..OOOOO.."".OOOOOOO.""OOYOOOYOO""OYYYOYYYO""OOOOOOOOO""OYOYOYOYO""OOYYYYYOO"".OOOOOOO.""..OOOOO..",   // pumpkin
  "........."".RR...RR.""RRRR.RRRR""RWWRRRRRR""RWRRRRRRR""RRRRRRRRR"".RRRRRRR.""..RRRRR..""...RRR...""....R...."".........",  // heart
  "...G.G...""..GGGGG..""..GGGGG..""...GGG..."".GG.G.GG.""GGGGGGGGG""GGGGGGGGG"".GG.G.GG.""....G....""....GG...""......G..",   // shamrock
  "...PPP...""..PPPPP..""..YYYYY.."".PYPYPYP."".BBBBBBB.""BWBBWBBWB""BBBBBBBBB""PYPYPYPYP""PPPPPPPPP"".PPPPPPP.""..PPPPP..",   // egg
  "..R.O.R..""O.ROYOR.O""YOROYOROY""YOONNNOOY"".YNWNWNY.""..NNYNN.."".NNNRNNN."".NNNNNNN."".NNNNNNN.""..NNNNN..""..Y...Y..",   // turkey
  "..BBBBB..""...BBB...""....B....""...BBB...""...BWB...""..BBBBB..""..BWBBB..""..BBBWB..""..BBBBB..""...BBB...""....B....",   // tie
};
static uint32_t holColor(char c, uint32_t frame) {
  if (c >= '1' && c <= '3') c = "RYB"[(c - '1' + frame / 15) % 3];
  switch (c) {
    case 'G': return 0x1EC846; case 'R': return 0xFF2828; case 'Y': return 0xFFD23C; case 'B': return 0x3C78FF;
    case 'O': return 0xFF7814; case 'W': return 0xFFFFFF; case 'P': return 0xFF6EB4; case 'N': return 0x96501E;
    case 'S': return 0xA0A0AA; default: return 0;
  }
}
static int8_t wgHol[5];                            // each day's picture (HO_*), -1 = none
static void wgFindHolidays() {                     // the same days the buddy dresses up for (budOutfit)
  for (int k = 0; k < 5; k++) wgHol[k] = -1;
  if (!timeValid()) return;
  time_t now = time(nullptr); struct tm lt; localtime_r(&now, &lt);
  bool dates = false;
  for (auto &it : playlist) {
    int n;
    if (it.type == 'b') dates = true;
    if (it.type == 'd' && (n = countdownDays(it.extra, nullptr)) >= 0 && n < 5) wgHol[n] = it.extra.startsWith("baby") ? HO_HEART : HO_BDAY;
  }
  for (int y = 0; y < 2; y++) for (int i = 0; i < N_HOLIDAYS; i++) {   // this year's and (from late December) next year's
    int m, d; holidayDay(i, lt.tm_year + 1900 + y, m, d);
    int n = daysTo(lt.tm_year + 1900 + y, m, d);
    if (n >= 0 && n < 5) wgHol[n] = HOLIDAYS[i].bud;
  }
  if (dates) for (auto &h : datesComing(4, 8)) wgHol[h.days] = h.kind == 'a' ? HO_HEART : HO_BDAY;
}
static void drawDaysGraph(const ShowItem &, uint32_t frame, uint32_t ms) {
  if (!ms) wgFindHolidays();
  float lo = 999, hi = -999;
  for (int i = 0; i < 5; i++) { lo = std::min(lo, wx.fcLo[i]); hi = std::max(hi, wx.fcHi[i]); }
  wgSpan(lo, hi, wxF() ? 12 : 7);
  auto rowOf = [&](float t) { return 33 - (int)lroundf((t - lo) / (hi - lo) * 18); };
  for (int x = 4; x < 124; x++) {
    int i = 0;
    while (i < 3 && x >= wgX(i + 1)) i++;
    float f = constrain((x - wgX(i)) / (float)(wgX(i + 1) - wgX(i)), 0.f, 1.f);
    float H1 = wx.fcHi[i] * (1 - f) + wx.fcHi[i + 1] * f, L1 = wx.fcLo[i] * (1 - f) + wx.fcLo[i + 1] * f;
    int a = rowOf(H1), b = std::max(rowOf(L1), a + 1);
    for (int y = a; y <= b + 1; y++) {
      float t = hi - (y - 15) / 18.0f * (hi - lo);
      uint32_t c = y < a + 2 ? tempColor(H1) : y >= b ? tempColor(L1) : mix(0, tempColor(t), 0.28f);
      px(x, y, c);
    }
    wgTop[x] = a; wgBot[x] = b;
  }
  int today = wxToday();
  for (int k = 0; k < 5; k++) {
    int cx = wgX(k), pop = isnan(wx.fcRain[k]) ? 0 : (int)wx.fcRain[k], b = (int)lroundf(pop * 0.08f);
    wgFall(wx.fcCode[k], wx.fcHi[k], pop, cx - 10, 21, 5, frame + k * 11);
    wgBig(wx.fcHi[k], cx, 1, tempColor(wx.fcHi[k]));
    wgSmall(String((int)lroundf(wx.fcLo[k])), cx, 37, WX_LO);
    int bx = cx - 8, bw = 17, right = 0;           // the chance bar; beside a picture it is narrower
    if (wgHol[k] >= 0) {
      const char *a = HOL_ART[wgHol[k]];
      int x = std::max(0, cx - 12);
      for (int i = 0; i < 99; i++) if (a[i] != '.') px(x + i % 9, 45 + i / 9, holColor(a[i], frame));
      bx = cx - 1; bw = 11; right = 5;
    }
    bool snow; String amt = wgAmount(k, &snow);
    if (amt.length()) {                            // a snow day or a very wet one: how much, instead of the chance bar
      static const uint8_t FL[] = {0x15, 0x0E, 0x1F, 0x0E, 0x15};
      bool icon = !right && (wxF() || !snow);                  // "20CM" needs the room; rain in mm: the drop and just the number
      if (icon && !snow) wxDrop(cx - 10, 48);
      if (icon && snow) for (int j = 0; j < 5; j++) for (int i = 0; i < 5; i++) if (FL[j] >> i & 1) px(cx - 10 + i, 48 + j, 0x96E1FF);
      wgSmall(amt + (wxF() ? "\"" : snow ? "CM" : ""), cx + (right ? right : icon ? 4 : 0), 47, snow ? 0xFFFFFF : WX_PCT);
    } else for (int x = bx; x < bx + bw; x++) for (int y = 54 - b; y < 55; y++) px(x, y, b ? wgRain(pop) : WG_BASE);
    wgSmall(WX_DOW[(today + k) % 7], cx, 57, WG_LABEL);
  }
}
