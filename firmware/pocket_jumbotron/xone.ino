// ---------- Two panels as one picture ----------
// Settings > Panels > "One big picture" (wallOne): the time, the weather now and one line under them never move; they fill
// the top (or left) panel. The other panel takes turns: a weather item plays the next hours, the next days and the air
// quality there, 5 s each, and everything else in the show plays there as well. A photo or video made for both panels still
// fills both (bothShow, player.ino).
// Rain or snow within the hour: the line says when (it blinks for 2 s as it comes up), and the weather item plays the radar
// and the hours only; the nudge (xrain.ino) brings the radar at once.
// It uses the machinery of xside.ino: oneFrame draws the still part, the show's canvas is the other. A clock item is left
// out, or plays the weather's turns when the show has no weather item.
// Digits: tools/make-onefont.mjs. Try it: POST /api/buddy?k=38 (made-up rain and its nudge).
#if HAS_SIDE
#include "one_font.h"
static const uint32_t ONE_RAIN = 0x5AB4FF, ONE_SNOW = 0xDCEBFF, ONE_FADE = 240;
static const uint16_t ONE_SEC = 5;                 // seconds a turn, when the item has no time of its own
bool oneOn() { return wallOne && sideOn(); }
static bool oneTall() { return wallH() > PIC_H; }  // one above the other
static int oneSoon(bool *snow, int *ends) {        // minutes until rain or snow within the hour, 0 = now, -1 = none
  const int m = wxHere() ? rainSoon(snow, ends) : -1;
  return m > 60 ? -1 : m;
}
static void oneC(uint8_t font, const String &s, int cx, int base, uint32_t c) {
  setFont(font); const int w = textWidth(s); printAt(s, constrain(cx - w / 2, 0, std::max(0, W - w)), base, c);
}
static String oneDeg(float t) { return String((int)lroundf(t)); }
// A temperature in a column: thin when three figures wouldn't leave a gap to the next one.
static void oneTemp(float t, int cx, int base, uint32_t c) {
  const String s = oneDeg(t); setFont(9);
  oneC(textWidth(s) > (W - oneX0()) / 5 - 3 ? 8 : 9, s, cx, base, c);
}
// One of the letters at twice the size (pj_font2.h), LED by LED. x, base: LEDs. Returns the width; draws when c >= 0.
static int oneBig(const String &s, int x, int base, int32_t c) {
  const PJFontDef &f = PJX2_FONTS[2]; const int x0 = x;
  setFont(10);
  for (unsigned i = 0; i < s.length(); i++) {
    const uint8_t u = s[i]; const PJGlyph &g = f.g[(u >= 32 && u <= 127 ? u : '?') - 32]; const uint8_t *b = f.bits + g.off;
    if (c >= 0) for (int k = 0; k < g.w * g.h; k++) if (b[k >> 3] << (k & 7) & 128) px(x + g.dx + k % g.w, base + g.dy + k / g.w, c);
    x += pjGlyph(s[i]).adv * 2;
  }
  return x - x0;
}

// ---------- The part that stays ----------
static void oneIcon(int kind, bool day, int cx, int cy, int n) {
  const bool wet = kind == WX_RAIN || kind == WX_STORM, moon = !day && (kind == WX_SUN || kind == WX_PARTLY);
  if (wet || kind == WX_SNOW) for (int i = 0; i < 6; i++) {
    int x = cx - 9 + i * 37 % 20;
    if (wet) { const int y = (int)(n * 2.6f + i * 23) % 9; for (int k = 0; k < 3 && k <= y; k++) px(x - (y - k) / 5, cy + 6 + y - k, k < 2 ? 0x46AAFF : 0x2A6EB4); }
    else { const int y = (int)(n * (0.45f + i % 5 * 0.09f) + i * 29) % 9; x += lroundf(1.6f * sinf(n * 0.05f + i)); for (int k = 0; k < (i % 3 ? 1 : 4); k++) px(x + k % 2, cy + 6 + y + k / 2, i % 3 ? 0xB4C8E6 : 0xFFFFFF); }
  }
  if (kind == WX_STORM && n / 4 % 12 < 2) for (int k = 0; k < 9; k++) for (int i = 0; i < 2; i++) px(cx + i + (k < 5 ? 3 - k : 7 - k), cy + 7 + k, 0xFFF07A);
  const WxSprite2 &s = WX_MID[moon ? kind == WX_SUN ? 7 : 8 : kind]; const uint16_t *q = s.px;
  for (int j = 0; j < s.h; j++) for (int i = 0; i < s.w; i++, q++) if (const uint16_t c = *q) px(cx + s.ox + i, cy + s.oy + j, (c >> 11) << 19 | (c >> 5 & 63) << 10 | (c & 31) << 3);
}
static void oneLine(const HlIn &s) {               // the date and today's high (from 6 pm the night's low), or the rain that comes
  static uint32_t since = 0; static bool was = false;
  const int base = oneTall() ? 57 : 62;
  bool snow = false; int ends = -1; const int m = oneSoon(&snow, &ends);
  String r;
  if (m > 0) r = rainSoonText(m, snow, ends);
  else if (!m && ends > 0) r = String(snow ? "SNOW" : "RAIN") + " UNTIL " + zsClock((nowMin() + ends + 7) / 15 * 15);
  if (r.length()) {
    const uint32_t now = millis();
    if (!was) { was = true; since = now; }
    oneC(9, r, oneTall() ? 64 : 60, base, now - since < 2000 && now / 480 & 1 ? 0xFFFFFF : snow ? ONE_SNOW : ONE_RAIN);
    return;
  }
  was = false;
  setFont(8);
  printAt(s.wx ? String(WX_DOW[s.dow]) + " " + MONTH3[s.mon] + " " + String(s.date) : String(DAY7[s.dow]), 1, base, s.dim);
  if (!s.wx || wx.fcN < 1) return;
  const bool late = nowMin() >= 18 * 60 && wx.fcN > 1; const float v = late ? wx.fcLo[1] : wx.fcHi[0];
  if (isnan(v)) return;
  const String t = String(late ? "LOW " : "HIGH ") + oneDeg(v);
  printAt(t, W - 1 - textWidth(t), base, late ? WX_LO : WX_HI);
}
void oneFrame(const HlIn &s) {                     // sideDraw, xside.ino
  memset(canvas, 0, CANVAS_BYTES);
  if (hl.mv && (hl.cur[0] == ' ') != (hl.nxt[0] == ' ')) { strcpy(hl.cur, hl.nxt); hl.mv = 0; }   // 9:59 to 10:00: other digits, nothing to roll
  static const int8_t X1[4] = {0, 0, 37, 66}, X2[4] = {-4, 16, 45, 67};
  const bool two = hl.cur[0] != ' ';
  for (int k = two ? 0 : 1; k < 4; k++) hlRoll(s, k, two ? ONE2_BITS : ONE1_BITS, two ? ONE2_G : ONE1_G, two ? 21 : 27, ONE_CAP, two ? X2[k] : X1[k], 1, false);
  const int d = two ? 5 : 6;                       // the colon
  for (int k = 0; k < 2; k++) for (int y = 0; y < d; y++) for (int x = 0; x < d; x++) px((two ? 39 : 29) + x, (two ? 11 : 11) + k * 15 + y, s.ink);
  hlRolled();
  if (s.wx) {
    oneIcon(s.kind, s.day, 110, 13, hl.n);
    const String t = String(s.temp) + "\x7f"; setFont(10);
    const bool fits = textWidth(t) <= 34; if (!fits) setFont(9);
    const int w = textWidth(t); printAt(t, std::min((fits ? 111 : 112) - w / 2, W - w), fits ? 43 : 41, tempColor(s.temp));
  } else { wgSmall(MONTH3[s.mon], 111, 8, s.dim); oneC(10, String(s.date), 111, 40, s.ink); }
  oneLine(s);
}

// ---------- The part that takes turns ----------
static void oneFade(uint32_t ms) {                 // comes up from black
  if (ms < ONE_FADE) for (uint8_t *p = (uint8_t *)canvas, *e = p + CANVAS_BYTES; p < e; p++) *p = *p * ms / ONE_FADE;
}
static int oneX0() { return oneTall() ? 0 : 6; }   // next to the time: some room
static int oneCol(int k) { return oneX0() + (W - oneX0()) * (2 * k + 1) / 10; }
static void drawOneHours(const ShowItem &, uint32_t frame, uint32_t ms) {   // now, then every second hour; the bars: the chance of rain or snow
  const int wide = (W - oneX0()) / 5 - 4, foot = 51;
  for (int k = 0; k < 5; k++) {
    const float q = budSmooth(budClamp(ms / 1000.f * 1.6f - k * 0.12f)); if (q <= 0) continue;
    const int h = k ? 2 * k - 1 : 0, h2 = k ? h + 1 : 0, cx = oneCol(k), at = wx.hrPop[h2] > wx.hrPop[h] ? h2 : h, pop = wx.hrPop[at];   // the wetter one of its two hours
    const int kind = wgKind(wx.hrCode[at], wx.hrT[at], pop), bar = std::max<int>(1, lroundf(20 * pop / 100.f * q));
    oneC(8, wgHour(h), cx, 63, k ? th().dim : th().main);
    const uint32_t c = pop < 50 ? 0x34485E : kind == WX_SNOW ? 0xC8DCFF : 0x2878D2;
    for (int j = 0; j < bar; j++) for (int i = 0; i < wide; i++) px(cx - wide / 2 + i, foot - j, pop >= 50 && j == bar - 1 ? 0xE6E6E6 : c);
    oneTemp(wx.hrT[h], cx, 11, tempColor(wx.hrT[h]));
    wxMiniDN(kind <= WX_FOG ? kind : WX_CLOUD, wx.hrDay[h], cx, 24, frame);
  }
  oneFade(ms);
}
static void drawOneDays(const ShowItem &, uint32_t frame, uint32_t ms) {
  const int first = wxToday();
  for (int k = 0; k < 5; k++) {
    const int cx = oneCol(k), pop = isnan(wx.fcRain[k]) ? 0 : lroundf(wx.fcRain[k]);
    oneC(8, WX_DOW[(first + k) % 7], cx, 9, k ? th().dim : th().main);
    wxMini(wgKind(wx.fcCode[k], wx.fcHi[k], pop), cx, 19, frame + k * 17);
    oneTemp(wx.fcHi[k], cx, 40, WX_HI);
    oneTemp(wx.fcLo[k], cx, 53, WX_LO);
    if (pop >= 30) oneC(8, String(pop) + "%", cx, 64, WX_DROP);
  }
  oneFade(ms);
}
static void drawOneAir(const ShowItem &, uint32_t, uint32_t ms) {
  static const char *const WORD[] = {"GOOD", "FAIR", "POOR", "BAD", "VERY BAD", "DANGER"};
  const int a = std::max(0, aqiNow()), l = aqiCat(a), x0 = oneX0(); const uint32_t c = AQI_COLOR[l];
  setFont(8); printAt("AIR QUALITY", x0 + 3, 9, th().dim);
  const int nx = x0 + 2 + oneBig(String(a), x0 + 2, 44, c), mid = (nx + 4 + W) / 2;
  const String w = WORD[l]; const int sp = w.indexOf(' ');
  setFont(9); const uint8_t f = textWidth(w) <= W - nx - 6 ? 9 : 8;
  if (sp > 0) { oneC(9, w.substring(0, sp), mid, 26, c); oneC(9, w.substring(sp + 1), mid, 41, c); } else oneC(f, w, mid, 33, c);
  const int part = (W - x0 - 6) / 5;
  for (int x = 0; x < part * 5; x++) for (int j = 0; j < 5; j++) px(x0 + 3 + x, 55 + j, x % part == part - 1 ? 0 : AQI_COLOR[x / part]);
  const int m = x0 + 3 + std::min(a <= 200 ? a * part / 50 : 4 * part + (a - 200) * part / 100, part * 5 - 3);
  for (int j = 0; j < 4; j++) for (int i = -j; i <= j; i++) px(m + i, 53 - j, 0xFFFFFF);
  oneFade(ms);
}
// A weather item's turns (playWeather, after it has made sure there is a forecast). Taps step through them.
void oneWeather(const ShowItem &item) {
  ShowItem it = item; it.effect = FX_NONE; if (!it.sec) it.sec = ONE_SEC;
  const uint16_t pg = it.wxPages;
  const bool any = pg & (WXP_HOURLY | WXP_DAYS5);  // neither picked: both
  bool snow; int ends; const bool rain = oneSoon(&snow, &ends) >= 0;
  std::vector<uint8_t> steps;
  if ((pg & WXP_RADAR) && (rain || (pg & WXP_RADAR_ALWAYS))) steps.push_back(S_RADAR);
  if (wgHoursOk() && (!any || (pg & WXP_HOURLY) || rain)) steps.push_back(S_HOURS);
  if (!rain && wgDaysOk() && (!any || (pg & WXP_DAYS5))) steps.push_back(S_DAYS);
  if (!rain && (pg & WXP_AIR) && aqiNow() >= 0) steps.push_back(S_AIR);
  effectInit(it); FxGuard fxg; pjLabels = true;
  uint32_t frame = 0;
  wxNav = 0; inWeather = true;
  for (int i = 0; i < (int)steps.size();) {
    bool stop;
    if (steps[i] == S_RADAR) { float lat, lon; wxLatLon(it.extra, lat, lon); stop = playRadar(it, lat, lon, 0); }
    else stop = wxScreen(it, frame, steps[i] == S_HOURS ? drawOneHours : steps[i] == S_DAYS ? drawOneDays : drawOneAir);
    if (!stop) { i++; continue; }
    const int8_t nav = wxNav; wxNav = 0;
    if (buttonAction != BTN_NEXT || !nav) break;
    if (i + nav < 0) { goBack = true; break; }
    if (i + nav >= (int)steps.size()) break;
    buttonAction = BTN_NONE; i += nav;
  }
  inWeather = false; wxNav = 0;
}
// A clock item in a show without weather: the weather where the screen is.
void oneClock(const ShowItem &item) {
  ShowItem w = item; w.type = 'w'; w.extra = "A,auto"; w.text = ""; w.effect = FX_NONE; w.font = 12; w.rzoom = 0;
  w.wxPages = WXP_HOURLY | WXP_DAYS5 | WXP_AIR | WXP_RADAR;
  playWeather(w);
}
// The nudge: the radar right away. False = this show has no radar screen, or there is none to be had.
bool oneNudge() {
  for (const ShowItem &p : playlist) if (p.type == 'w' && (p.wxPages & WXP_RADAR)) {
    ShowItem it = p; it.extra = wxTown(p); float lat, lon; wxLatLon(it.extra, lat, lon);
    const uint32_t n = pushes; const bool stop = playRadar(it, lat, lon, 0);
    return stop || pushes != n;
  }
  return false;
}
#else
bool oneOn() { return false; }
void oneWeather(const ShowItem &) {}
void oneClock(const ShowItem &) {}
bool oneNudge() { return false; }
#endif
