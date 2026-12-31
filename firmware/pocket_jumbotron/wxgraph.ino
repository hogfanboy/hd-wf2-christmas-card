// ---------- Weather graphs: the next 12 hours and the next 5 days, each on one still screen ----------
// Both read the same way: numbers on top, the sky, the chance of rain or snow, and the hour or weekday at the bottom.
// Hours: one sky picture gliding across, over a slim line in the temperature colors, and blue bars for the chance;
// days: an icon for each, over the low, and the chance as a number where it matters.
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
  FineMask fm;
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
static bool wgHoursOk() { return wx.hrN >= 13; }
static bool wgDaysOk() {
  if (wx.fcN < 5) return false;
  for (int i = 0; i < 5; i++) if (isnan(wx.fcHi[i]) || isnan(wx.fcLo[i])) return false;
  return true;
}
// What the sky is drawn as: rain, snow or a storm only from a 50% chance (like the bright bars), and then always.
static int wgKind(int code, float t, int pop) {
  int kind = wxKind(code);
  bool wet = kind == WX_RAIN || kind == WX_SNOW || kind == WX_STORM;
  if (pop < 50) return wet ? WX_CLOUD : kind;
  return wet ? kind : t <= (wxF() ? 32 : 0) ? WX_SNOW : WX_RAIN;
}
// How much of the sky is covered on day k: 0 sunny, 1 mostly sunny, 2 half and half, 3 mostly cloudy, 4 gray. A day with a
// chance of rain on it is never just sunny.
static int wgSky(int k) {
  const int kind = wxKind(wx.fcCode[k]), sky = wx.fcSky[k] < 5 ? wx.fcSky[k] : kind == WX_SUN ? wx.fcCode[k] : kind == WX_PARTLY ? 2 : 4;
  return !isnan(wx.fcRain[k]) && wx.fcRain[k] >= 30 ? std::max(sky, 2) : sky;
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
// The sky over the 12 hours: one picture glides from left to right, 1 LED per frame, and over each hour it is that hour's
// sky; between two hours that differ, the next one appears over the old one, which then fades away.
static const int WG_PASS = W + 26;                 // LEDs from just off the left edge to just off the right
static uint32_t wgSkyMs(uint32_t sec) { uint32_t p = WG_PASS * 40; return (sec * 1000 + p - 1) / p * p; }   // whole passes only
static void wgSky(uint32_t frame, uint32_t ms) {
  int x = (int)(ms / 40 % WG_PASS) - 13;
  float h = constrain((x - 4) / 119.0f * 12, 0.f, 12.f);
  int i = std::min(11, (int)h);
  float u = h - i;
  int a = wgKind(wx.hrCode[i], wx.hrT[i], wx.hrPop[i]), b = wgKind(wx.hrCode[i + 1], wx.hrT[i + 1], wx.hrPop[i + 1]);
  bool same = a == b && (wx.hrDay[i] == wx.hrDay[i + 1] || (a != WX_SUN && a != WX_PARTLY));
  if (!same) wxAlpha = std::min(255, (int)(510 * (1 - u)));
  wxMiniDN(a, wx.hrDay[i], x, 21, frame);
  if (!same) { wxAlpha = std::min(255, (int)(510 * u)); wxMiniDN(b, wx.hrDay[i + 1], x, 21, frame); }
  wxAlpha = 255;
}
static String wgHour(int k) {                       // "NOW", "6P" (5 of them fit) or "18H"
  if (!k) return "NOW";
  String s = hourName(wx.hr0 + k);
  if (s.endsWith("M")) s.remove(s.length() - 1);
  return s;
}
// The sunny hours stand still too, above the rain bars: a small sun and "2P", "3-6P" or "TO 4P" (Hog looks for the best
// hour to walk the dog, and the gliding picture is over an hour in half a second).
static bool wgSunny(int k) { return wx.hrDay[k] && wgKind(wx.hrCode[k], wx.hrT[k], wx.hrPop[k]) == WX_SUN; }
static void wgSuns() {
  static const uint8_t SUN[] = {0x08, 0x22, 0x1C, 0x5D, 0x1C, 0x22, 0x08};
  const uint32_t GOLD = 0xFFC81E;
  int right = -4;                                  // where the last one ends: a sun or a time without room is left out
  for (int k = 0; k < 13; k++) {
    if (!wgSunny(k)) continue;
    int a = k;
    while (k < 12 && wgSunny(k + 1)) k++;
    String s = wgHour(a), end = wgHour(std::min(12, k + 1));
    if (k > a) {
      if (a && wxF()) s.remove(s.length() - 1);    // "3-6P"
      s = a ? s + "-" + end : "TO  " + end;
    }
    int w = -1;
    for (unsigned i = 0; i < s.length(); i++) w += wgChar(s[i], 0, 0, 0, false);
    int mid = 4 + (a + k) * 119 / 24, cx = constrain(mid, w / 2, W - 1 - w / 2);
    bool text = cx - w / 2 >= right + 3;
    if (!text) { cx = mid; w = 7; if (cx - 3 < right + 3) continue; }
    for (int y = 0; y < 7; y++) for (int x = 0; x < 7; x++) if (SUN[y] >> x & 1) px(cx - 3 + x, 37 + y, GOLD);
    if (text) wgSmall(s, cx, 44, GOLD);
    right = cx + w / 2;
  }
}
static void drawHoursGraph(const ShowItem &, uint32_t frame, uint32_t ms) {
  float lo = 999, hi = -999;
  for (int i = 0; i < 13; i++) { lo = std::min(lo, wx.hrT[i]); hi = std::max(hi, wx.hrT[i]); }
  float mid = (lo + hi) / 2, span = std::max(hi - lo, wxF() ? 8.f : 4.5f);   // a steady day stays a nearly flat line
  lo = mid - span / 2;
  wgSky(frame, ms);
  for (int x = 4; x < 124; x++) {
    float h = (x - 4) / 119.0f * 12;
    int i = std::min(11, (int)h);
    float f = h - i, t = wx.hrT[i] * (1 - f) + wx.hrT[i + 1] * f;
    int top = 34 - (int)lroundf((t - lo) / span * 4);
    uint32_t c = tempColor(t), fill = mix(0, c, 0.28f);
    if (!fineOn()) for (int y = top; y < 36; y++) px(x, y, y < top + 2 ? c : fill);
    int pop = wx.hrPop[std::min(12, (int)(h + 0.5f))], b = (int)lroundf(pop * 0.14f);
    if ((x - 4) % 10 < 9) for (int y = 52 - b; y < 53; y++) px(x, y, b ? wgRain(pop) : WG_BASE);
  }
#if HAS_FINE
  if (fineOn()) for (int X = 8; X < 248; X++) {     // the same line with every LED of a 256x128 wall
    float h = (X - 8) / 239.0f * 12;
    int i = std::min(11, (int)h);
    float f = h - i, t = wx.hrT[i] * (1 - f) + wx.hrT[i + 1] * f;
    int top = 68 - (int)lroundf((t - lo) / span * 8);
    uint32_t c = tempColor(t), fill = mix(0, c, 0.28f);
    for (int Y = top; Y < 72; Y++) fineDot(X, Y, Y < top + 4 ? c : fill);
  }
#endif
  for (int k = 0; k < 5; k++) {
    wgBig(wx.hrT[k * 3], wgX(k), 1, tempColor(wx.hrT[k * 3]));
    wgSmall(wgHour(k * 3), wgX(k), 56, WG_LABEL);
  }
  wgSuns();
}
// A little picture (9 or 11 LEDs wide, 11 high) for a holiday, birthday or countdown day among the 5 days, one per HO_*
// outfit. Letters are colors (holColor); 1-3 are the tree's lights, which take turns. The fireworks are drawn by holBurst.
static const char *const HOL_ART[HO_COUNT] = {
  "....Y....""....G....""...GGG...""..GG1GG..""...GGG...""..G2GGG.."".GGGGG3G.""..GGGGG.."".GG1GGGG.""GGGGGG2GG""....N....",   // Christmas tree
  "....Y....""....O....""....B....""....B....""..WWWWW.."".WPWPWPW."".PPPPPPP."".PYPYPYP."".PPPPPPP."".PPPPPPP.""WWWWWWWWW",   // birthday cake
  nullptr,                                         // fireworks
  "S........""SBWBRRRRR""SWBWWWWWW""SBWBRRRRR""SWWWWWWWW""SRRRRRRRR""SWWWWWWWW""SRRRRRRRR""S........""S........""S........",   // flag
  ".....GG...." ".....G....." "..OOoOoOO.." ".OOoOOOoOO." "OOKOOOOOKOO" "OKKKOOOKKKO" "OOOOOKOOOOO" "OKOOOOOOOKO" "OKKOKKKOKKO" ".OKKKKKKKO." "..OOOOOOO..",   // jack-o'-lantern
  "........."".RR...RR.""RRRR.RRRR""RWWRRRRRR""RWRRRRRRR""RRRRRRRRR"".RRRRRRR.""..RRRRR..""...RRR...""....R...."".........",  // heart
  "..lG.lG..""..GGGGG..""...GGG...""lG..G..lG""GGGgGgGGG"".GGGgGGG.""GGG.g.GGG"".G..g..G.""....g....""...gg....""...g.....",   // shamrock
  "...PPP...""..PPPPP..""..YYYYY.."".PYPYPYP."".BBBBBBB.""BWBBWBBWB""BBBBBBBBB""PYPYPYPYP""PPPPPPPPP"".PPPPPPP.""..PPPPP..",   // egg
  "..RRR......" ".ROOORR...." "ROYYYOOR.TT" "ROYNNYYORTK" "ROYNNNNYTTY" ".ROYNNNNTR." "..RNNNNNNR." "...NNNTNN.." "...NNNNNN.." ".....Y.Y..." "....YY.YY..",   // turkey, from the side: fan, neck, red wattle
  "WW.....WW""WWW...WWW"".WWBBBWW.""..WBBBW..""...BBB...""...YBB...""..BYYBB..""..BBYYB..""..YBBYB..""...YBB...""....B....",   // collar and tie
};
static uint32_t holColor(char c, uint32_t frame) {
  if (c >= '1' && c <= '3') c = "RYB"[(c - '1' + frame / 15) % 3];
  switch (c) {
    case 'G': return 0x1EC846; case 'R': return 0xFF2828; case 'Y': return 0xFFD23C; case 'B': return 0x3C78FF;
    case 'O': return 0xFF7814; case 'W': return 0xFFFFFF; case 'P': return 0xFF6EB4; case 'N': return 0x96501E;
    case 'S': return 0xA0A0AA; case 'T': return 0xDC965A; case 'K': return 0x140500; case 'o': return 0xC84600; case 'l': return 0x78F082; case 'g': return 0x0A7828;
    default: return 0;
  }
}
// Fireworks, 11 x 11: a rocket climbs, bursts into eight rays and fades, each time in another color.
static void holBurst(int x, int y, uint32_t frame) {
  static const uint32_t C[] = {0xFF2828, 0xFFD23C, 0x3C78FF, 0x1EC846, 0xFF6EB4};
  const int t = frame % 50, cx = x + 5, cy = y + 4;
  const uint32_t c = C[frame / 50 % 5], c2 = C[(frame / 50 + 1) % 5];
  if (t < 9) { px(cx, y + 10 - t * 2 / 3, 0xFFF0C0); if (t) px(cx, y + 11 - t * 2 / 3, 0xFF7814); return; }
  const int r = std::min(5, 1 + (t - 9) / 2), from = t < 34 ? 1 : 1 + (t - 34) / 3;   // the rays grow, then go out from the middle
  if (t < 32) px(cx, cy, 0xFFFFFF);
  for (int i = 0; i < 8; i++) {
    static const int8_t D[8][2] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};
    for (int k = from; k <= (i & 1 ? r * 4 / 5 : r); k++) px(cx + D[i][0] * k, cy + D[i][1] * k, k == r && t < 24 ? 0xFFFFFF : i & 1 ? c2 : c);
  }
  if (r == 5 && t < 42 && t / 3 % 2) for (int i = 0; i < 8; i++) { static const int8_t E[8][2] = {{2, -4}, {4, -2}, {4, 2}, {2, 4}, {-2, 4}, {-4, 2}, {-4, -2}, {-2, -4}}; px(cx + E[i][0], cy + E[i][1], 0xFFF0C0); }
}
static int holW(int h) { return h == HO_NEWYEAR ? 11 : strlen(HOL_ART[h]) / 11; }
static void holDraw(int h, int x, int y, uint32_t frame) {
  const char *a = HOL_ART[h]; const int w = holW(h);
  if (!a) { holBurst(x, y, frame); return; }
  for (int i = 0; a[i]; i++) if (a[i] != '.') px(x + i % w, y + i / w, holColor(a[i], frame));
}
static int8_t wgHol[5];                            // each day's picture (HO_*), -1 = none
static void wgFindHolidays() {                     // the same days as budOutfit, the buddy's outfits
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
// The days have no bars (Hog): the chance of rain or snow is a number, and only from 30% on (his wife reads 10-20% as "it
// will rain"); 30-49% stays gray, from 50% it is blue, like the sky picture that turns to rain there.
static String wgChance(int pop) { return pop < 30 ? String("") : pop < 100 ? String(pop) + "%" : String("100"); }
static uint32_t wgChanceColor(int pop) { return pop < 50 ? 0x788CAA : pop < 90 ? 0x46AAFF : 0x96E1FF; }
// The sky of day k, rows 13-35 around column cx, in motion (Hog: the still icons looked plain). Every day has its own
// clouds (Hog: four cloudy days side by side looked like one picture moving in step): shape, arrangement, speed and
// direction differ from the neighbors' and are new each time the screen comes up, and how much of the sky they cover is
// how much of that day the sun is hidden (wxSky). Suns and clouds: skyart.ino.
static uint8_t wgSeed = 0;
static int wgSway(int amp, int id, uint32_t ms) {  // eighths of an LED, -amp..amp; neighboring days (id 3 apart) set off in opposite directions
  const int a = (int)sin8(wgSeed * 3 + id * 40 + ms / (30 + (id * 7 + wgSeed) % 5 * 4)) - 128, b = (int)sin8(wgSeed + id * 77 + ms / 19) - 128;
  return (a * 3 + b) * amp / 508;
}
static int wgRise(uint32_t ms, int k, int depth) {  // how far the sun of day k is still below its place
  const int q = 900 + k * 120 - (int)std::min<uint32_t>(ms, 2000);
  return q <= 0 ? 0 : q >= 900 ? depth : depth * q / 900 * q / 900;
}
static void wgFall(bool snow, int cx, int k, uint32_t ms) {   // rows 24-35 under the cloud: 3-LED streaks, or flakes large and small
  static const uint8_t AT[7] = {0, 7, 3, 10, 5, 1, 8};
  const uint32_t f = ms / 40 + k * 7;
  for (int i = 0; i < 7; i++) {
    const int y = (f / (snow ? 4 : 1) + AT[i]) % 12, x = cx - 7 + i * 5 / 2;
    if (!snow) { for (int j = 0; j < 3; j++) if (y >= j) wxPx(x - (y - j) / 4, 24 + y - j, j < 2 ? 0x46AAFF : 0x2A6EB4); continue; }
    const int sx = x - 1 + ((int)sin8(f * 3 + i * 50) - 128) / 64;
    wxPx(sx, 24 + y, 0xFFFFFF);
    if (i % 3 == 0) { wxPx(sx - 1, 24 + y, 0xFFFFFF); wxPx(sx + 1, 24 + y, 0xFFFFFF); wxPx(sx, 23 + y, 0xFFFFFF); if (y < 11) wxPx(sx, 25 + y, 0xFFFFFF); }
  }
}
// Fog: two fir trees, their feet lost in a gray bank whose top rolls along (Hog: a cloud with three lines looked odd).
static void wgFog(int cx, int y0, uint32_t f) {   // rows y0 to y0 + 22
  static const uint8_t HALF[] = {0, 0, 1, 1, 2, 1, 2, 2, 3, 3, 2, 3, 3, 4, 4, 3, 4, 4, 5, 5, 5, 5, 5};   // half a tree's width, from its tip down
  for (int x = -11; x <= 11; x++) {
    const int top = 25 + ((int)sin8(x * 18 + f * 2) - 128) / 50 + ((int)sin8(x * 11 - f + 90) - 128) / 90;
    for (int y = 13; y < 36; y++) {
      const bool left = y >= 15 && abs(x + 5) <= HALF[y - 15], right = abs(x - 5) <= HALF[y - 13];
      const uint32_t tree = right ? 0x2E9658 : left ? 0x1F6E40 : 0;
      const int Y = y - 13 + y0;
      if (y < top) { if (tree) wxPx(cx + x, Y, tree); continue; }
      int a = std::min(255, 90 + (y - top) * 40);  // thicker toward the ground, thin at the sides
      if (abs(x) > 7) a = a * (12 - abs(x)) / 5;
      const int g = 140 + ((int)sin8(x * 9 - f * 2 + y * 40) - 128) / 5;
      const int r = ((tree >> 16) * (255 - a) + g * a) / 255, gr = ((tree >> 8 & 255) * (255 - a) + (g + 8) * a) / 255, bl = ((tree & 255) * (255 - a) + (g + 22) * a) / 255;
      wxPx(cx + x, Y, r << 16 | gr << 8 | bl);
    }
  }
}
#if HAS_FINE
// A cloud on a flat base; X, base in eighths of an LED, shape 0-7 (4-7 = mirrored), size 8 = about 18 x 11 LEDs.
static void wgCloud(int X, int base, int shape, int size, int id, uint32_t ms, uint32_t top, uint32_t under, int lo, int hi) {
  static const int8_t PUFF[4][4][3] = {{{-44, -26, 26}, {40, -30, 30}, {-6, -46, 40}, {14, -24, 24}}, {{46, -22, 22}, {8, -38, 34}, {-34, -36, 36}, {-4, -22, 22}},
    {{-50, -20, 20}, {50, -18, 18}, {-18, -34, 30}, {20, -28, 26}}, {{-40, -32, 32}, {36, -40, 40}, {-2, -30, 26}, {14, -20, 20}}};
  int p[4][3], x0 = 9999, x1 = -9999;
  for (int i = 0; i < 4; i++) {
    const int8_t *q = PUFF[shape & 3][i];
    p[i][0] = X + (shape & 4 ? -q[0] : q[0]) * size / 8; p[i][1] = base + q[1] * size / 8;
    p[i][2] = q[2] * size / 8 + ((int)sin8(id * 41 + i * 85 + ms / 14) - 128) * size / 256;
    x0 = std::min(x0, p[i][0]); x1 = std::max(x1, p[i][0]);
  }
  const int u = 4, body = base - 22 * size / 8;
  for (int y = (base - 11 * size) / u; y * u + u / 2 < base; y++) for (int x = lo * 8 / u; x < (hi + 1) * 8 / u; x++) {
    const int px8 = x * u + u / 2, py8 = y * u + u / 2;
    int v = px8 >= x0 && px8 <= x1 && py8 >= body ? 220 : -1;   // how far into the shade, 0-255
    for (int i = 0; i < 4; i++) {
      const int dx = px8 - p[i][0], dy = py8 - p[i][1], r = p[i][2];
      if (dx * dx + dy * dy <= r * r) v = constrain(110 + (dx * 2 + dy * 5) * 26 / r, 0, 255);
    }
    if (v < 0) continue;
    uint32_t c = 0;
    for (int s = 0; s < 24; s += 8) c |= (uint32_t)(((int)(top >> s & 255) * (255 - v) + (int)(under >> s & 255) * v) / 255) << s;
    fineBlend(x, y, c);
  }
}
static void wgDaySkyFine(int kind, int sky, int cx, int k, uint32_t ms) {   // the suns and clouds of 256x128 walls
  const uint32_t f = ms / 40 + k * 7;
  const int sun = WXS_SUNM0 + f / 5 % 6, one = (wgSeed + k * 3) & 7, two = (wgSeed / 8 + k * 5 + 2) & 7, side = (wgSeed / 3 + k) & 1 ? 1 : -1;
  const int lo = cx - 12, hi = cx + 12, X = cx * 8 + 4;
  auto cloud = [&](int dx, int base, int shape, int size, int amp, int id, uint32_t top, uint32_t under) {
    wgCloud(X + dx * 8 + wgSway(amp, k * 3 + id, ms), base * 8 + wgSway(5, k * 3 + id + 40, ms), shape, size, k * 3 + id, ms, top, under, lo, hi);
  };
  const uint32_t WT = 0xF8FAFF, WU = 0xA0AABE, GT = 0xB9C0CD, GU = 0x687084, DT = 0x868D9E, DU = 0x4A5163;
  if (kind == WX_RAIN || kind == WX_STORM || kind == WX_SNOW) {
    const bool storm = kind == WX_STORM, snow = kind == WX_SNOW, flash = storm && f / 4 % 12 < 2;
    cloud(0, 24, one, 8, 20, 0, flash || snow ? WT : storm ? DT : GT, flash || snow ? WU : storm ? DU : GU);
  } else if (sky == 0) wxSprite(sun, cx, 24 + wgRise(ms, k, 22));
  else if (sky == 1) {                             // mostly sunny: a small cloud passes under the sun
    wxSprite(sun, cx, 23 + wgRise(ms, k, 22));
    cloud(side * 2, 35, one, 5, 44, 0, WT, WU);
  } else if (sky == 2) {                           // half and half
    wxSprite(sun, cx - side, 23 + wgRise(ms, k, 22));
    cloud(side, 35, one, 8, 26, 0, WT, WU);
  } else if (sky == 3) {                           // mostly cloudy: the sun looks out from behind
    wxSprite(sun, cx + side * 2, 23 + wgRise(ms, k, 22));
    cloud(-side, 28, two, 7, 24, 1, GT, GU);
    cloud(side, 35, one, 8, 24, 0, WT, WU);
  } else {                                         // gray all day
    cloud(-side * 4, 25, two, 6, 24, 1, DT, DU);
    cloud(side * 4, 29, two + 3, 6, 24, 2, DT, DU);
    cloud(0, 35, one, 8, 24, 0, 0xCDD3DE, 0x7A8296);
  }
}
#endif
static void wgDaySky(int kind, int sky, int cx, int k, uint32_t ms) {
  const uint32_t f = ms / 40 + k * 7;
  const bool wet = kind == WX_RAIN || kind == WX_STORM || kind == WX_SNOW, storm = kind == WX_STORM, snow = kind == WX_SNOW, flash = storm && f / 4 % 12 < 2;
  const int one = (wgSeed + k * 3) & 7, two = (wgSeed / 8 + k * 5 + 2) & 7, side = (wgSeed / 3 + k) & 1 ? 1 : -1, lo = cx - 12, hi = cx + 12;
  if (kind == WX_FOG) { wgFog(cx, 13, f); return; }
  wxClipY = 36;
  if (wet) {
    if (snow) for (int x = -9; x <= 9; x++) for (int j = 0; j < std::min((90 - x * x) / 28, (int)(ms / 1200)); j++) wxPx(cx + x, 35 - j, j ? 0xFFFFFF : 0xA0BEE6);
    wgFall(snow, cx, k, ms);
    if (flash) { FineMask fm; cg.rgb(0xFFF07A); for (int d = 0; d < 2; d++) { cg.drawLine(cx + 2 + d, 24, cx - 2 + d, 29, 0); cg.drawLine(cx - 2 + d, 29, cx + 2 + d, 29, 0); cg.drawLine(cx + 2 + d, 29, cx - 2 + d, 35, 0); } }
  }
#if HAS_FINE
  if (fineOn()) { wgDaySkyFine(kind, sky, cx, k, ms); wxClipY = H; return; }
#endif
  const float at[] = {cx + 0.5f - (sky == 3 ? side * 3 : sky == 2 ? side * 2 : 0), (sky ? 22.5f : 24.5f) + wgRise(ms, k, 22), sky ? 5.3f : 5.5f}, t = ms / 1000.f + k * 5;
  auto cloud = [&](float dx, float base, int shape, float size, int amp, int id, uint8_t tone, bool lit) {
    skCloud(cx + 0.5f + dx + wgSway(amp, k * 3 + id, ms) / 8.f, base, shape, size, k * 3 + id + wgSeed, t, tone, lo, hi, lit ? at : nullptr);
  };
  if (!wet && sky < 4) skSunCalm(at[0], at[1], at[2], t + 40, 0.69f);
  if (wet) cloud(0, 25, one, 0.62f, 12, 0, flash ? SK_FLASH : snow ? SK_WHITE : storm ? SK_STORM : SK_RAIN, false);
  else if (sky == 1) cloud(side * 2, 36, one, 0.4f, 44, 0, SK_WHITE, true);    // mostly sunny: a small cloud passes under the sun
  else if (sky == 2) cloud(side * 2, 36, one, 0.58f, 20, 0, SK_WHITE, true);   // half and half
  else if (sky == 3) { cloud(side * 4, 29, two, 0.42f, 20, 1, SK_GRAY, false); cloud(0, 36, one, 0.62f, 12, 0, SK_WHITE, true); }   // the sun looks out from behind
  else if (sky > 3) { cloud(-side * 3, 29, two, 0.55f, 20, 1, SK_GRAY, false); cloud(0, 36, one, 0.62f, 12, 0, SK_RAIN, false); }   // gray all day
  wxClipY = H;
}
static void wgDayColors(int k, uint32_t *c) {     // day k's sky; a mostly cloudy one is part gray
  const int pop = isnan(wx.fcRain[k]) ? 0 : (int)wx.fcRain[k], kind = wgKind(wx.fcCode[k], wx.fcHi[k], pop), n = wgSky(k);
  int s = skOf(kind); if (s == 1 && kind != WX_FOG && n <= 3) s = 0;
  for (int q = 0; q < 3; q++) c[q] = !s && kind != WX_FOG && n == 3 ? mix(SK_DAY[0][q], SK_DAY[1][q], 0.45f) : SK_DAY[s][q];
}
static void wgBand() {                             // rows 13-35
  int x = 0;
  for (int k = 0; k < 5; k++) {
    const int end = k < 4 ? (wgX(k) + wgX(k + 1)) / 2 : W;
    uint32_t c[3], l[3], r[3], m[3];
    wgDayColors(k, c); wgDayColors(k ? k - 1 : 0, l); wgDayColors(k < 4 ? k + 1 : 4, r);
    for (const int first = x; x < end; x++) {
      const int dl = x - first, dr = end - 1 - x;
      for (int q = 0; q < 3; q++) m[q] = dl < 4 && k ? mix(c[q], l[q], 0.5f - (dl + 0.5f) / 8) : dr < 4 && k < 4 ? mix(c[q], r[q], 0.5f - (dr + 0.5f) / 8) : c[q];
      skSky(x, x + 1, 13, 36, m, 0);
    }
  }
}
static void drawDaysGraph(const ShowItem &, uint32_t frame, uint32_t ms) {
  if (!ms) { wgFindHolidays(); wgSeed = random(256); }
  int today = wxToday();
  if (!fineOn()) wgBand();                        // (256x128 walls stay as they were)
  for (int k = 0; k < 5; k++) {
    int cx = wgX(k), pop = isnan(wx.fcRain[k]) ? 0 : (int)wx.fcRain[k];
    wgDaySky(wgKind(wx.fcCode[k], wx.fcHi[k], pop), wgSky(k), cx, k, ms);
    wgBig(wx.fcHi[k], cx, 1, tempColor(wx.fcHi[k]));
    wgSmall(String((int)lroundf(wx.fcLo[k])), cx, 37, WX_LO);
    const bool fog = wgKind(wx.fcCode[k], wx.fcHi[k], pop) == WX_FOG;
    bool snow, hol = wgHol[k] >= 0; String s = wgAmount(k, &snow);
    bool amt = s.length() > 0;                     // a snow day or a very wet one: how much, instead of the chance
    if (amt) s += wxF() ? "\"" : snow ? "CM" : ""; else s = wgChance(pop);
    if (hol) {                                     // a holiday's picture is centered when it is alone
      const int w = holW(wgHol[k]);
      holDraw(wgHol[k], s.length() ? std::max(0, cx - 3 - w - (k == 4) * 4) : cx - w / 2, 45, frame);
    }
    if (s.length()) {
      static const uint8_t FL[] = {0x15, 0x0E, 0x1F, 0x0E, 0x15};
      bool flake = amt ? snow : wgKind(wx.fcCode[k], wx.fcHi[k], pop) == WX_SNOW;
      bool icon = !hol && s.length() < 4 && (wxF() || !amt || !snow);   // "20CM" needs the room; rain in mm: the drop and just the number
      int left = std::max(0, cx - (amt ? 10 : 12));
      if (icon && !flake) wxDrop(left, 48);
      if (icon && flake) for (int j = 0; j < 5; j++) for (int i = 0; i < 5; i++) if (FL[j] >> i & 1) px(left + i, 48 + j, 0x96E1FF);
      if (hol && !amt && s.endsWith("%")) s.remove(s.length() - 1);     // beside a picture there is room for the number only
      wgSmall(s, cx + (hol ? 6 - (k == 4) * 2 : icon ? 3 + amt : 0), 47, amt ? (snow ? 0xFFFFFF : WX_PCT) : wgChanceColor(pop));
    }
    else if (fog && !hol) wgSmall("FOG", cx, 47, 0xA0A8B8);
    wgSmall(WX_DOW[(today + k) % 7], cx, 57, WG_LABEL);
  }
}
