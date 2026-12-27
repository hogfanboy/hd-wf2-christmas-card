// ---------- The big clocks: one screen with the time, the weather and what matters next ----------
// A clock item with the option look= (show.ino) plays one of three screens instead of the plain clock:
//   buddy  the time stands on the panel's floor as big digits and the weather buddy lives on top of them. It changes the
//          minute itself (stamps the old digit to pieces, jumps clear of a falling one, runs the next one in; asleep it
//          just fades) in today's clothes, and rain and snow land on the digits. The date is in the corner a one-digit hour leaves free.
//   sky    digits as tall as fits, and the real sky shows through them: sun, clouds, rain, snow, stars.
//   clean  slim digits, the weather beside them, a line that fills up with the seconds, the date.
//   mix    another one each time the clock comes on (hlPick): buddy and sky; with the buddy turned off (noBuddy) sky and clean.
// All three have the temperature and one line of what matters next (hlLines): rain that is close goes first, then a
// birthday or holiday, snow, rain later, tomorrow. Without a weather forecast they are still a clock with the date.
// One picture of 128x64 LEDs; one P5 and two P5 one above the other have them drawn for their size (xsmclock.ino). 256x128
// walls keep the plain clock (hlOn). The digits take the
// item's color; its background and effect are not used. POST /api/buddy?k=100 buddy, 101 sky, 102 clean plays one with the
// minutes changing every few seconds. Digits: tools/make-livefont.mjs. The app draws the same in web/app/9-clock.js.
#include "live_font.h"
static const uint8_t SC_X[4] = {2, 16, 36, 50};    // small panels (xsmclock.ino): where the buddy clock's digits stand
// Short names for them of the holidays, in the order of HOLIDAYS (screens.ino).
static const char *const SC_HOL[] = {"NEW YEAR", "MLK DAY", "FEB 14", "HOLIDAY", "ST PAT", "EASTER", "MOMS DAY", "HOLIDAY", "DADS DAY", "JULY 4", "HOLIDAY", "OCT 31", "HOLIDAY", "TURKEY", "XMAS"};

enum { HC_SHADES = 1, HC_UMB = 2, HC_HAT = 4, HC_MUFFS = 8, HC_SCARF = 16, HC_BAND = 32 };   // the clothes, one bit each
enum { HM_NONE, HM_STAMP, HM_DROP, HM_RUN, HM_QUIET };   // how the minute changes
static const int HL_TOP = 30, HL_CAP = 34, HL_N = 520;   // the digits' first row and height, the most crumbs
static const uint8_t HL_X[4] = {9, 35, 72, 98};    // where the four digits stand
struct HlBit { int16_t x, y; int8_t vx, vy; uint8_t c; };   // a crumb of 2x2 LEDs, in 1/8 LED
static HlBit *hlBit = nullptr; static int hlBits = 0, hlMost = 0;   // only there while the buddy clock plays (4 KB, one P5 1.3 KB); hlMost: room for so many
// cur, nxt: the digits on the panel and the ones they change to; mv, j: how (HM_*) and the step it is at; ch: which
// digits change, one bit each; n: step since the start (40 ms); bx: the buddy; snow: how deep it lies in each column (1/32 LED)
static struct { char cur[5], nxt[5]; uint8_t mv, ch; int16_t j; int32_t n; float bx; uint8_t snow[W]; bool walk; int8_t shake; } hl;
static bool hlOn() { return wwOn() || wallSmall(); }
static bool hlLit(char c, int gx, int gy) {        // is LED gx, gy of digit c lit?
  if (c < '0' || c > '9') return false;
  setFont(12); const PJGlyph &g = pjGlyph(c); const int x = gx - g.dx;
  if (x < 0 || x >= g.w || gy < 0 || gy >= g.h) return false;
  const int i = gy * g.w + x; return pjf->bits[g.off + (i >> 3)] << (i & 7) & 128;
}
static void hlDigit(char c, int x, int y, uint32_t col, int x0 = 0, int x1 = W) {
  for (int r = std::max(0, -y); r < HL_CAP && y + r < H; r++) for (int i = 0; i < 22; i++) if (x + i >= x0 && x + i < x1 && hlLit(c, i, r)) px(x + i, y + r, col);
}
static void hlShatter(int slot, char c, bool snow) {
  for (int r = 0; r < HL_CAP; r += 2) for (int i = 0; i < 22; i += 2) if (hlLit(c, i, r) || hlLit(c, i + 1, r + 1)) {
    if (!hlBit || hlBits >= hlMost) return;
    hlBit[hlBits++] = {(int16_t)((HL_X[slot] + i) * 8), (int16_t)((HL_TOP + r) * 8), (int8_t)((i - 10) * 6 / 5 + (int)rnd(9) - 4), (int8_t)(-(int)rnd(14) - (HL_CAP - r) / 5), (uint8_t)(snow && r < 4 ? 1 : 0)};
  }
  for (int x = HL_X[slot] - 1; x < HL_X[slot] + 22; x++) hl.snow[x] = 0;
}
static void hlBuddy(const HlIn &s, int x, int y, int eyes, int mouth, bool walk, bool air) {
  const uint8_t c = s.clothes; const bool hat = (c & HC_HAT) || (s.outfit >= 0 && s.outfit != HO_FATHERS);
  ww.light = s.sleep ? 0.6f : s.day ? 1 : 0.9f; wwLean = 0;
  wwWhole = true;
  const int step = (hl.n / 4) & 1, by = y + (s.sleep ? 3 : 0) - (walk && (hl.n / 2) & 1);
  for (wwPass = 0; wwPass < 2; wwPass++) {
    if (!s.sleep) for (int f = 0; f < 2; f++) for (int i = 0; i < 4; i++) {   // the feet, as in wwBuddyDraw
      const int fx = walk ? (f ? (step ? 13 : 10) : (step ? 3 : 6)) : (f ? 12 : 4); const bool up = walk && (f == 0) == (step == 1);
      if (c & HC_UMB) { if (!i) wmBoot(x + fx, y + 17, up); continue; }   // rubber boots
      for (int r = 0; r < (up ? 2 : 3); r++) wwPut(x + fx + i, y + 18 + r, r == (up ? 1 : 2) ? bpColor(BP_SOLE, 0xBE5A00) : bpColor(BP_FOOT, 0xFF9614), true, ww.light);
    }
    auto wear = [&](uint8_t what, int id) { if (c & what) wwPiece(id, x, by); };
    wwPiece(BS_WALK_BODY, x, by);
    if (!hat && !s.sleep) wwPiece(BS_WALK_TOP, x, by);
    wwPiece(c & HC_SCARF ? BS_WALK_CHEEKS_COLD : c & HC_BAND ? BS_WALK_CHEEKS_HOT : BS_WALK_CHEEKS, x, by);
    if (!(c & HC_SHADES) || eyes == BS_WALK_EYES_BLINK) wwPiece(eyes, x, by);
    wwPiece(mouth, x, by);
    wear(HC_SCARF, BS_WALK_SCARF); wear(HC_SCARF, air || (walk && (hl.n / 5) & 1) ? BS_WALK_TAIL_UP : BS_WALK_TAIL);
    wear(HC_BAND, BS_WALK_BAND); wear(HC_MUFFS, BS_WALK_MUFFS); wear(HC_HAT, BS_WALK_HAT);
    if (s.outfit >= 0) wwPiece(BS_WALK_HOL_XMAS + s.outfit, x, by);
    if (s.sleep && !hat) wwPiece(BS_WALK_CAP, x, by);   // its nightcap
    wear(HC_SHADES, hl.n % 70 < 7 ? BS_WALK_SHADES_GLINT : BS_WALK_SHADES);
    wear(HC_UMB, BS_WALK_UMB);
    if (s.sleep) for (int i = 0; i < 3; i++) { const int q = (hl.n + i * 20) % 60; wwZ(x - 6 - q * 3 / 10, y + 5 - q / 5, 4 + q / 24); }
  }
  wwWhole = false;
}
static int hlSpring(float q) { return std::max(-2, (int)lroundf(HL_CAP * (1 - budSpring(q)))); }
// Starts the change to the digits in nx.
static void hlGo(const char *nx, uint8_t mv) { strcpy(hl.nxt, nx); hl.mv = mv; hl.j = 0; hl.ch = 0; for (int i = 0; i < 4; i++) if (hl.cur[i] != nx[i]) hl.ch |= 1 << i; if (hl.ch != 8 && (mv == HM_DROP || mv == HM_RUN)) hl.mv = HM_STAMP; }   // more than the last digit: always the stamp
static int hlTopAt(int x) {                        // the row weather lands on in column x
  for (int k = 0; k < 4; k++) if (!(hl.mv && hl.ch >> k & 1) && x >= HL_X[k] && x < HL_X[k] + 22) for (int r = 0; r < HL_CAP; r++) if (hlLit(hl.cur[k], x - HL_X[k], r)) return HL_TOP + r;
  if (x >= 61 && x < 67) return HL_TOP + 8;
  return H;
}
static void hlSky(const HlIn &s, int bx, int by) {
  const float t = hl.n * 0.04f; const bool umb = s.clothes & HC_UMB;
  if (!s.day && s.kind <= WX_PARTLY) for (int i = 0; i < 22; i++) {
    int x = 4 + i * 29 % 121, y = 1 + i * 17 % 27; uint8_t v = 50 + sin8(hl.n * 2 + i * 51) * 5 / 10; if (x > 66 || y > 27) px(x, y, v << 16 | v << 8 | v);
  }
  static uint8_t top[W];
  if (s.kind == WX_RAIN || s.kind == WX_SNOW || s.kind == WX_STORM) for (int x = 0; x < W; x++) {
    top[x] = hlTopAt(x) - (hl.snow[x] >> 5);
    if (umb && x >= bx - 3 && x < bx + 23) top[x] = std::min<int>(top[x], std::max(0, by - 6 + abs(x - bx - 10) / 3)); else if (x >= bx && x < bx + 20) top[x] = std::min<int>(top[x], by + 1);
  }
  if (s.kind == WX_RAIN || s.kind == WX_STORM) for (int two = 0; two < 2; two++) for (int x = two; x < W; x += 2) {
    const int seed = (x * x * 7 + x * 31 + 5) % 23, y = (int)fmodf(t * (44 + seed % 9 * 2) + seed * 7.7f, 78) - 4;
    const bool words = x < 72 && y < 28;
    if (y < top[x]) { px(x, y, words ? 0x142C5A : 0x82C8FF); px(x, y - 1, words ? 0x0C1C3C : 0x2A64D2); if (!words) px(x, y - 2, 0x183C82); }
    else if (y - top[x] < 4 && top[x] < H) { int q = (y - top[x]) / 2; px(x - 1 - q, top[x] - 1 - q, 0xB4DCFF); px(x + 1 + q, top[x] - 1 - q, 0xB4DCFF); }
  }
  if (s.kind == WX_SNOW) for (int x = 1; x < W; x += 3) for (int two = 0; two < 2; two++) {
    const int seed = (x * x * 7 + x * 31 + two * 11) % 23, y = (int)fmodf(t * (8 + seed % 5) + seed * 5.3f + two * 31, 66), X = x + ((int)(t * 1.4f + seed) & 1);
    if (X < W && y < top[X]) px(X, y, X < 72 && y < 28 ? 0x28323C : two ? 0xA0B4E6 : 0xFFFFFF);
  }
}
static void hlSnow(const HlIn &s) {                // what has fallen lies on the digits and on the floor
  for (int x = 0; x < W; x++) {
    if (s.kind == WX_SNOW && !hl.mv && hl.snow[x] < 96 + sin8(x * 23) / 5) hl.snow[x] += (hl.n + x * 7) % 3 == 0;
    const int d = hl.snow[x] >> 5; if (!d) continue;
    const int top = hlTopAt(x); bool busy = false;   // (a digit on the move carries none)
    for (int k = 0; k < 4; k++) busy |= hl.mv && hl.ch >> k & 1 && x >= HL_X[k] - 1 && x < HL_X[k] + 22;
    if (busy) continue;
    for (int k = 1; k <= d; k++) px(x, std::min(top, (int)H) - k, k == d ? 0xFFFFFF : 0xC8D7FF);
  }
}
static const char *const MONTH3[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
static const char *const DAY7[] = {"SUNDAY", "MONDAY", "TUESDAY", "WEDNESDAY", "THURSDAY", "FRIDAY", "SATURDAY"};
static int hlLineW(const String &s) { int w = -1; for (unsigned i = 0; i < s.length(); i++) w += s[i] == ' ' ? 3 : wgChar(s[i], 0, 0, 0, false); return w; }
static void hlLine(const String &s, int x, int top, uint32_t c) { for (unsigned i = 0; i < s.length(); i++) x += s[i] == ' ' ? 3 : wgChar(s[i], x, top, c, true); }
static void hlInfo(const HlIn &s) {
  const uint32_t c = s.sleep ? 0x46558C : 0xB49C78;
  if (hl.cur[0] == ' ' && hl.nxt[0] <= ' ' && s.wx) {   // one-digit hours: the date in the free corner
    wgSmall(WX_DOW[s.dow], 15, 41, c); setFont(9); const String d(s.date); printAt(d, 15 - textWidth(d) / 2, 61, c);
  }
  if (s.wx) wxMiniDN(s.kind, s.day, 9, 8, hl.n);
  setFont(10);
  if (s.wx) printAt(String(s.temp) + "\x7f", 23, 17, s.sleep ? 0x6E82BE : tempColor(s.temp));
  else printAt(String(MONTH3[s.mon]) + " " + String(s.date), 1, 17, c);   // no forecast: the date up here, the day below
  hlLine(s.line, 1, 20, s.lineC);
}
static void hlFrameA(const HlIn &s) {
  memset(canvas, 0, CANVAS_BYTES); hl.n++; if (hl.mv) hl.j++;
  const uint32_t ink = s.ink; const int j = hl.j; const float home = HL_X[3], gy = HL_TOP - 21;
  int eyes = BS_WALK_EYES, mouth = s.kind <= WX_SUN || s.kind == WX_SNOW ? BS_WALK_GRIN : BS_WALK_SMILE; bool air = false; hl.walk = false;
  int dy[4] = {0}, nd[4] = {99, 99, 99, 99};       // rows the old / new digit is below its place; 99 = not there
  float by = gy; int runX = -1; if (hl.shake) hl.shake--;
  const bool hour = hl.ch & 3;
  if (hl.mv == HM_STAMP) {
    if (j <= 8) { eyes = BS_WALK_EYES_HAPPY; by = gy + (j > 3 ? -5 * sinf(PI * (j - 3) / 5) : 0); }
    else if (j <= 19) { by = gy - 9 * sinf(PI * (j - 8) / 11.f); air = true; eyes = BS_WALK_EYES_UP; mouth = BS_WALK_GRIN; }
    const int hit = 19;
    if (j == hit) { for (int i = 0; i < 4; i++) if (hl.ch >> i & 1) hlShatter(i, hl.cur[i], hl.snow[HL_X[i] + 4] > 31); hl.shake = 5; }
    if (j >= hit) for (int i = 0; i < 4; i++) if (hl.ch >> i & 1) { dy[i] = 99; const int from = hit + 13 + (hour ? i * 5 : 0); if (j > from) nd[i] = hlSpring((j - from) * 0.03f); }
    if (j > hit) {
      const float fall = std::min(34.f, 0.55f * (j - hit) * (j - hit));
      by = gy + (nd[3] < 99 ? std::min<float>(34, nd[3]) : fall); air = fall < 34;
      eyes = nd[3] < 99 ? BS_WALK_EYES_HAPPY : BS_WALK_EYES_SHUT; mouth = nd[3] < 99 ? BS_WALK_GRIN : BS_WALK_OH;
    }
    if (j > hit + (hour ? 58 : 42)) { strcpy(hl.cur, hl.nxt); hl.mv = 0; }
  } else if (hl.mv == HM_DROP) {                   // out of the way, the new digit falls on the old one
    const float a = HL_X[2];
    if (j < 22) { hl.bx = std::max(a, hl.bx - 1.3f); hl.walk = hl.bx > a; }
    else if (j < 47) { eyes = j < 40 ? BS_WALK_EYES_UP : BS_WALK_EYES_HAPPY; mouth = j < 40 ? BS_WALK_OH : BS_WALK_GRIN; }
    else { hl.bx = std::min(home, hl.bx + 1.3f); hl.walk = hl.bx < home; eyes = BS_WALK_EYES_RIGHT; }
    const int f = j - 24; float q = f <= 0 ? -99 : -64 + 0.62f * f * f; if (q > 0) q = 0;
    if (f > 0) { nd[3] = q; dy[3] = std::max(0, (int)q + 34); if (dy[3] > 0 && hl.shake == 0 && q < 0) { hl.shake = 6; if (hlBit) for (int i = 0; i < 14 && hlBits < hlMost; i++) hlBit[hlBits++] = {(int16_t)((HL_X[3] + rnd(22)) * 8), (int16_t)(HL_TOP * 8), (int8_t)(rnd(41) - 20), (int8_t)(-(int)rnd(20) - 6), 0}; for (int x = HL_X[3] - 2; x < W; x++) hl.snow[x] = 0; } if (q >= 0) dy[3] = 99; }
    if (f >= 10 && f < 17) by -= 5 * sinf(PI * (f - 10) / 7.f);   // the bump throws it up
    if (hl.bx >= home && j > 50) { strcpy(hl.cur, hl.nxt); hl.mv = 0; }
  } else if (hl.mv == HM_RUN) {                    // runs on the spot, the next digit comes in under its feet
    hl.walk = j < 40; eyes = BS_WALK_EYES_RIGHT; runX = lroundf(32 * budSmooth(j / 38.f)); if (j > 40) { eyes = BS_WALK_EYES_HAPPY; mouth = BS_WALK_GRIN; }
    for (int x = HL_X[3] - 2; x < W; x++) hl.snow[x] = 0;
    if (j > 55) { strcpy(hl.cur, hl.nxt); hl.mv = 0; runX = -1; }
  } else if (hl.mv == HM_QUIET) { if (j > 34) { strcpy(hl.cur, hl.nxt); hl.mv = 0; } }
  else {
    const int q = hl.n % 150;
    if (q % 70 < 4) eyes = BS_WALK_EYES_BLINK; else if (q > 90 && q < 112) { eyes = BS_WALK_EYES_RIGHT; if (s.kind > WX_SUN && s.kind < WX_RAIN) mouth = BS_WALK_WHISTLE; } else if (q > 120 && q < 138) eyes = s.kind == WX_SNOW ? BS_WALK_EYES_UP : BS_WALK_EYES;
    if (s.kind == WX_SNOW && q > 120 && q < 138) mouth = BS_WALK_PANT;
    if (s.party) { eyes = BS_WALK_EYES_HAPPY; mouth = BS_WALK_GRIN; by -= 4 * fabsf(sinf(hl.n * 0.16f)); }
  }
  if (s.sleep) { eyes = BS_WALK_EYES_BLINK; mouth = hl.n % 50 < 25 ? BS_WALK_SMILE : BS_WALK_OH; hl.walk = false; }
  if (!hl.mv) hl.bx = home;
  hlSky(s, lroundf(hl.bx), lroundf(by));
  const int sh = hl.shake ? (hl.shake & 1 ? 1 : 0) : 0;
  for (int i = 0; i < 4; i++) {
    const char o = hl.cur[i], n = hl.nxt[i];
    if (!hl.mv || !(hl.ch >> i & 1)) hlDigit(o, HL_X[i], HL_TOP + sh, ink);
    else if (runX >= 0) {
      const int l = HL_X[i] - 2, r = i == 3 ? W : HL_X[i] + 24;   // the tens roll along when they change too
      hlDigit(o, HL_X[i] - runX, HL_TOP, ink, l, r); hlDigit(n, HL_X[i] + 32 - runX, HL_TOP, ink, l, r);
    } else if (hl.mv == HM_QUIET) { hlDigit(o, HL_X[i], HL_TOP, mix(ink, 0, budClamp(j / 16.f))); if (j > 16) hlDigit(n, HL_X[i], HL_TOP, mix(0, ink, budClamp((j - 16) / 16.f))); }
    else { if (dy[i] < 99) hlDigit(o, HL_X[i], HL_TOP + dy[i], ink); if (nd[i] < 99) hlDigit(n, HL_X[i], HL_TOP + nd[i], ink); }
  }
  for (int k = 0; k < 2; k++) for (int y = 0; y < 6; y++) for (int x = 0; x < 6; x++) if ((x && x < 5) || (y && y < 5)) px(61 + x, HL_TOP + 8 + k * 13 + y + sh, ink);
  hlSnow(s);
  int keep = 0;
  for (int i = 0; i < hlBits; i++) {
    HlBit b = hlBit[i]; b.x += b.vx; b.y += b.vy; b.vy = std::min(120, b.vy + 5);
    if (b.y >= (H - 2) * 8 && b.vy > 30 && rnd(3)) { b.y = (H - 2) * 8; b.vy = -b.vy / 4; }
    if (b.y < H * 8 && hl.j < 50 + (hour ? 16 : 0)) { const uint32_t c = b.c ? 0xFFFFFF : hl.j > 34 ? mix(ink, 0, budClamp((hl.j - 34) / 14.f)) : ink; for (int k = 0; k < 4; k++) px((b.x >> 3) + (k & 1), (b.y >> 3) + (k >> 1), c); hlBit[keep++] = b; }
  }
  hlBits = keep;
  if (s.party) for (int i = 0; i < 34; i++) { int q = hl.n + i * 23, x = i * 37 % W + ((q / 6 + i) & 1), y = q * (5 + i % 3) / 8 % 74 - 6; if (x > 70 || y > 28) { uint32_t c = WW_PARTY[std::max<int>(0, s.outfit)][i % 3]; px(x, y, c); if ((q / 4 + i) & 1) px(x + 1, y, c); else px(x, y + 1, c); } }
  hlBuddy(s, lroundf(hl.bx), lroundf(by), eyes, mouth, hl.walk, air);
  hlInfo(s);
}

// ---------- The sky shows through the digits ----------
// What is the same for a whole frame, worked out once: this runs for every lit LED.
// cap: the digits' height; z: 1, or 0.5 on 64 columns (xsmclock.ino), where everything in the sky is half as big and in flat colors.
static struct { uint32_t row[LIVE_CAP]; float sx, sy, z; int cap; float cx[6], cy[6], r[6]; int8_t drop[W]; int8_t flake[W / 4 + 1][2]; int sway; } hb;
static const uint8_t HB_CLOUD[6][3] = {{0, 9, 13}, {34, 20, 10}, {62, 7, 12}, {92, 17, 14}, {124, 9, 10}, {150, 24, 12}};
static void hbFrame(const HlIn &s, int cap = LIVE_CAP, float z = 1) {
  const float t = hl.n * 0.04f; hb.cap = cap; hb.z = z;
  const bool wet = s.kind == WX_RAIN || s.kind == WX_STORM;
  for (int y = 0; y < cap; y++) {
    const float v = y / (cap - 1.f); uint32_t a, b;
    if (s.sun < 0) { a = 0x1E2D9B; b = 0x5A5AE6; }                             // night
    else if (wet) { a = 0x32508C; b = 0x5A8CC8; } else if (s.kind == WX_SNOW) { a = 0x46649B; b = 0x82AAE1; }
    else if (s.kind == WX_CLOUD || s.kind == WX_FOG) { a = 0x5A78B4; b = 0xA0BEE6; }
    else if (s.sun < 0.12f || s.sun > 0.88f) { hb.row[y] = v > 0.45f ? mix(0xFF3C64, 0xFF8C1E, (v - 0.45f) / 0.55f) : mix(0x7828C8, 0xFF3C64, v / 0.45f); continue; }   // the sun is low
    else { a = 0x0064FF; b = 0x50D2FF; }
    hb.row[y] = mix(a, b, v);
  }
  const float tall = z == 1 ? 1 : cap / (float)LIVE_CAP;
  hb.sx = (s.sun < 0 ? 100 : 8 + s.sun * 112) * z; hb.sy = (s.sun < 0 ? 13 : 40 - 32 * sinf(PI * constrain(s.sun, 0.f, 1.f))) * tall;
  for (int i = 0; i < 6; i++) { hb.cx[i] = (fmodf(HB_CLOUD[i][0] + t * 5, 176) - 24) * z; hb.cy[i] = HB_CLOUD[i][1] * tall; hb.r[i] = HB_CLOUD[i][2] * z; }
  if (wet) for (int x = 0; x < W; x++) { const int seed = (x * x * 7 + x * 31 + 5) % 23; hb.drop[x] = fmodf(t * (50 + seed) * z + seed * 7.7f, cap + 10); }
  if (s.kind == WX_SNOW) for (int x = 0; x <= W / 4; x++) for (int k = 0; k < 2; k++) { const int seed = (x * 37 + k * 11) % 23; hb.flake[x][k] = fmodf(t * (9 + seed % 5) * z + seed * 5.3f + k * 27, cap + 4); }
  hb.sway = (int)(t * 1.4f) & 1;
}
static uint32_t hbAt(const HlIn &s, int x, int y) {   // the sky with everything in it
  uint32_t c = hb.row[y];
  if (!s.day && (x * 73 + y * 151) % 97 == 5) c = mix(c, 0xFFFFFF, 0.4f + 0.6f * sin8(hl.n * 3 + x * 9) / 255.f);   // stars
  if (s.kind <= WX_PARTLY) {                       // the sun with an orange rim, or the moon
    const float d2 = (x - hb.sx) * (x - hb.sx) + (y - hb.sy) * (y - hb.sy), R = (s.sun < 0 ? 64 : 100) * hb.z * hb.z;
    if (d2 < R) c = s.sun < 0 ? 0xFFF5C8 : 0xFFF078; else if (d2 < R * 1.9f && s.sun >= 0) c = 0xFFB428;
  }
  if (s.kind >= WX_PARTLY && s.kind != WX_FOG) for (int i = s.kind == WX_PARTLY; i < 6; i += s.kind == WX_PARTLY ? 2 : 1) {   // clouds, drifting
    const float r = hb.r[i], dx = x - hb.cx[i]; if (dx > r * 1.75f || dx < -r * 1.7f) continue;
    const float dy = (y - hb.cy[i]) * 1.7f; if (dy >= r * 0.55f || dy <= -r) continue;
    const float r2 = r * r - dy * dy;
    if (dx * dx >= r2 && (dx - r) * (dx - r) >= r2 - r * r * 0.5f && (dx + r) * (dx + r) >= r2 - r * r * 0.6f) continue;
    const float k = hb.z < 1 ? 1 : budClamp(0.6f - dy / r * 0.6f);
    c = s.day ? (s.kind >= WX_RAIN ? mix(0x6E82A5, 0xB4C8E6, k) : mix(0xB4C8EB, 0xFFFFFF, k)) : mix(0x5064AA, 0x8CA0DC, k);
  }
  if ((s.kind == WX_RAIN || s.kind == WX_STORM) && x % 2 && y <= hb.drop[x] && y > hb.drop[x] - 6) c = mix(c, 0xE6F5FF, 0.35f + 0.65f * (1 - (hb.drop[x] - y) / 6.f));
  if (s.kind == WX_SNOW) {
    const int X = x + hb.sway; const int8_t *f = hb.flake[X / 4];
    if (X % 4 < 2 && (y == f[0] || y == f[0] + 1 || y == f[1] || y == f[1] + 1)) c = 0xFFFFFF;
    if (y > hb.cap - 1 - (int)(hl.snow[0] / 8 * hb.z) - sin8(x * 5) / 90) c = 0xFFFFFF;   // it lies at the bottom
  }
  return c;
}
static bool hlBitAt(const uint8_t *bits, const PJGlyph &g, int x, int y) {   // is this LED of the digit's cell lit?
  x -= g.dx; if (x < 0 || x >= g.w || y < 0 || y >= g.h) return false;
  const int i = y * g.w + x; return bits[g.off + (i >> 3)] << (i & 7) & 128;
}
// Digit k of a clock whose digits roll, its cell at x0, y0: the old one goes up, the next one follows. sky: seen through it.
static void hlRoll(const HlIn &s, int k, const uint8_t *bits, const PJGlyph *G, int cell, int cap, int x0, int y0, bool sky) {
  const bool ch = hl.mv && hl.ch >> k & 1; const char a = hl.cur[k], b = hl.nxt[k];
  const int e = ch ? lroundf((cap + 4) * budSmooth(hl.j / 26.f)) : 0;
  for (int y = 0; y < cap; y++) for (int x = 0; x < cell; x++)
    if ((a >= '0' && hlBitAt(bits, G[a - '0'], x, y + e)) || (ch && b >= '0' && hlBitAt(bits, G[b - '0'], x, y - cap - 4 + e)))
      px(x0 + x, y0 + y, sky ? hbAt(s, constrain(x0 + x, 0, W - 1), y) : s.ink);
}
static void hlRolled() { if (hl.mv && hl.j > 27) { strcpy(hl.cur, hl.nxt); hl.mv = 0; } }
static void hlFrameB(const HlIn &s) {
  memset(canvas, 0, CANVAS_BYTES); hl.n++; if (hl.mv) hl.j++;
  if (s.kind == WX_SNOW && hl.n % 4 == 0 && hl.snow[0] < 110) hl.snow[0]++;
  hbFrame(s);
  static const uint8_t X[4] = {0, 29, 70, 99};
  const int off = hl.cur[0] == ' ' ? -14 : 0;      // one-digit hours: in the middle
  for (int k = 0; k < 4; k++) hlRoll(s, k, LIVE_BITS, LIVE_G, 28, LIVE_CAP, X[k] + off, 0, true);
  for (int k = 0; k < 2; k++) for (int y = 0; y < 7; y++) for (int x = 0; x < 6; x++) px(61 + off + x, 13 + k * 18 + y, hbAt(s, 61 + off + x, 13 + k * 18 + y));
  hlRolled();
  int e = -3;
  if (s.wx) { setFont(9); e = printAt(String(s.temp) + "\x7f", 1, 64, tempColor(s.temp)); }
  else { const String d = String(MONTH3[s.mon]) + " " + String(s.date); hlLine(d, 1, 55, 0xB49C78); e = hlLineW(d); }
  hlLine(s.line, std::max(e + 3, W - 1 - hlLineW(s.line)), 55, s.lineC);
}

// ---------- Clean ----------
static void hlFrameC(const HlIn &s) {
  memset(canvas, 0, CANVAS_BYTES); hl.n++; if (hl.mv) hl.j++;
  static const uint8_t X[4] = {0, 22, 52, 74};
  const int off = hl.cur[0] == ' ' ? -11 : 0, top = 2;   // the time in the left 93 columns, the weather in the rest
  for (int k = 0; k < 4; k++) hlRoll(s, k, SLIM_BITS, SLIM_G, 19, SLIM_CAP, X[k] + off, top, false);
  for (int k = 0; k < 2; k++) for (int y = 0; y < 5; y++) for (int x = 0; x < 5; x++) px(44 + off + x, top + 9 + k * 13 + y, s.ink);
  hlRolled();
  if (s.wx) {
    wxMiniDN(s.kind, s.day, 111, 11, hl.n);
    setFont(9); const String t = String(s.temp) + "\x7f"; const int w = textWidth(t); printAt(t, std::min(113 - w / 2, W - w), top + SLIM_CAP - 1, tempColor(s.temp));
  } else { wgSmall(MONTH3[s.mon], 111, 6, s.dim); setFont(10); const String d(s.date); printAt(d, 111 - textWidth(d) / 2, top + SLIM_CAP, s.ink); }
  const int full = (s.sec + 1) * W / 60;           // fills up with the seconds
  for (int x = 0; x < W; x++) px(x, 44, x < full ? s.acc : 0x282C38);
  const int x = W - 1 - hlLineW(s.line);
  String d = s.wx ? String(WX_DOW[s.dow]) + " " + MONTH3[s.mon] + " " + String(s.date) : String(DAY7[s.dow]);
  if (s.wx && hlLineW(d) > x - 6) d = String(WX_DOW[s.dow]) + " " + String(s.date);   // a long line of news: without the month
  hlLine(d, 0, 53, s.dim);
  hlLine(s.line, x, 53, s.lineC);
}

// ---------- What it shows ----------
// What matters next, the most urgent first, each at most room LEDs wide. Rain within the hour is the only one: it can't wait.
static void hlLines(std::vector<HlSay> &out, int room, bool dated) {   // on small panels in the 5x7 letters
  out.clear();
  const bool sm = smOn();
  time_t t = time(nullptr); struct tm lt; localtime_r(&t, &lt);
  // The first wording that fits: they are separated by |, 1 to 4 stand for a to d. ~ in front = only on small panels,
  // _ = never there, # at the end = as many letters as fit.
  auto add = [&](const char *forms, uint32_t c, const String &a = "", const String &b = "", const String &cc = "", const String &d = "") {
    const String *const with[] = {&a, &b, &cc, &d};
    for (const char *f = forms; *f;) {
      const bool skip = *f == (sm ? '_' : '~'); if (*f == '_' || *f == '~') f++;
      String s; bool chop = false;
      for (; *f && *f != '|'; f++) { if (*f >= '1' && *f <= '4') s += *with[*f - '1']; else if (*f == '#') chop = true; else s += *f; }
      if (*f) f++;
      auto wide = [&]() { return sm ? smW(s) : hlLineW(s); };
      while (chop && s.length() && wide() > room) s.remove(s.length() - 1);
      if (!skip && s.length() && wide() <= room) { out.push_back({s, c}); return true; }
    }
    return false;
  };
  auto day = [&](int days) { return WX_DOW[(lt.tm_wday + days) % 7]; };
  auto when = [&](int days, bool shrt) { return days == 0 ? "TODAY" : days == 1 ? (shrt ? "TOMOR." : "TOMORROW") : day(days); };
  if (wxHere()) {
    bool snow, now = false; int ends; const int m = rainSoon(&snow, &ends); const char *const w = snow ? "SNOW" : "RAIN"; const uint32_t c = snow ? 0xDCEBFF : 0x5AB4FF;
    if (m > 0) now = add("1 IN 2 MIN|~1 2 MIN|~1 2M", c, w, String(std::max(5, (m + 2) / 5 * 5))) && m <= 60;
    else if (!m) {
      String at = zsClock((nowMin() + ends + 7) / 15 * 15 % 1440); if (wxF() && at.endsWith(":00")) at = at.substring(0, at.length() - 3);   // "RAIN UNTIL 5"
      if (ends > 0) now = add(snow ? "1 UNTIL 2|ENDS AT 2|~ENDS 2" : "1 UNTIL 2|DRY AT 2|~DRY 2", c, w, at) && ends <= 60;
      else add("1ING NOW|~1 NOW", c, w);
    }
    if (now) return;
    const int kind = wnKind();
    if (m < 0 && !wwIsWet(kind)) for (int h = 1; h < 13 && h < wx.hrN; h++) {   // rain later today
      const int k = wgKind(wx.hrCode[h], wx.hrT[h], wx.hrPop[h]); if (!wwIsWet(k) || wx.hrPop[h] < 50) continue;
      add("1 AT 2|~1 2", k == WX_SNOW ? 0xDCEBFF : 0x5AB4FF, k == WX_SNOW ? "SNOW" : "RAIN", hourName(wx.hr0 + h)); break;
    }
    if (wx.fcN > 0 && wx.fcSnow[0] >= 1.3f && lt.tm_hour < 18) add("SNOW 1 2 TODAY|SNOW 1 2", 0xDCEBFF, String((int)lroundf(wxF() ? wx.fcSnow[0] / 2.54f : wx.fcSnow[0])), wxF() ? "IN" : "CM");
  }
  bool dates = false; for (auto &it : playlist) dates |= it.type == 'b';
  if (dates) for (const DateHit &h : datesComing(3, 2)) if (h.kind != 'o' || h.days) add(h.kind == 'b' ? "1 2|1 3|1 4|1|~BIRTHDAY|~1#" : "1 2|1 3|1 4|1|~1#", 0xFF6EC8, upcase(h.name), when(h.days, false), when(h.days, true), day(h.days));
  for (int i = 0; i < N_HOLIDAYS; i++) {
    int m, d; holidayDay(i, lt.tm_year + 1900, m, d); int n = daysTo(lt.tm_year + 1900, m, d);
    if (n < -300) { holidayDay(i, lt.tm_year + 1901, m, d); n = daysTo(lt.tm_year + 1901, m, d); }
    if (n >= 0 && n < 4) { add(n ? "1 2|1 4|_1|~3 4|1|~3" : "1!|_1|~3!|1|~3", 0xFF5046, HOLIDAYS[i].name, when(n, false), SC_HOL[i], day(n)); break; }
  }
  if (wxHere() && wx.fcN > 1) {
    if (lt.tm_hour >= 18) add("TOMORROW 1|~TMRW 1", 0x96AAE6, String((int)lroundf(wx.fcHi[1])));
    else add("HIGH 1 TODAY|~HIGH 1", 0xFFBE3C, String((int)lroundf(wx.fcHi[0])));
  }
  if (!dated) { if (wxHere()) add("1 2 3|~1 3", 0xB49C78, day(0), MONTH3[lt.tm_mon], String(lt.tm_mday)); else add("1|~1#", 0xB49C78, DAY7[lt.tm_wday]); }
}
// The weather as it is now, the clothes for it, the day.
static void hlRead(HlIn &s, const ShowItem &it, uint8_t look) {
  time_t t = time(nullptr); struct tm lt; localtime_r(&t, &lt);
  const int now = nowMin(), up = wx.ok && wx.sunrise >= 0 ? wx.sunrise : 420, down = wx.ok && wx.sunset > up ? wx.sunset : 1140;
  s.wx = wxHere(); s.day = now >= up && now < down; s.sun = s.day ? (now - up) / (float)(down - up) : -1;
  s.kind = s.wx ? wnKind() : WX_SUN; s.temp = s.wx ? lroundf(wx.temp) : 0;
  s.dow = lt.tm_wday; s.date = lt.tm_mday; s.mon = lt.tm_mon;
  s.sleep = look == LK_BUDDY && !s.day && (lt.tm_hour >= 22 || lt.tm_hour < 6);
  s.ink = s.sleep ? 0x5A6EB4 : it.fg; s.acc = th().acc; s.dim = th().dim;
  if (look != LK_BUDDY) return;
  s.outfit = budOutfit(); s.party = s.outfit >= 0 && !s.sleep; s.clothes = 0;
  if (s.sleep || !s.wx) return;
  const bool day = wx.day; wx.day = s.day; wnDress(0, 0, WW_START); wx.day = day;   // the clothes of the wind screen
  static const uint8_t OF[][2] = {{WC_SHADES, HC_SHADES}, {WC_UMB, HC_UMB}, {WC_HAT, HC_HAT}, {WC_MUFFS, HC_MUFFS}, {WC_SCARF, HC_SCARF}, {WC_BAND, HC_BAND}};
  for (auto &o : OF) if (ww.val[o[0]] > 0) s.clothes |= o[1];
  if (s.outfit == HO_FATHERS) { if (s.clothes & HC_SCARF) s.outfit = -1; }   // (the bow tie would be under it)
  else if (s.outfit >= 0) s.clothes &= ~(HC_HAT | HC_MUFFS | HC_BAND);
}
// Which one plays now. mix: another one than last time.
static uint8_t hlPick(uint8_t want, bool again) {
  static uint8_t last = 0; static uint32_t since = 0;
  if (noBuddy && want == LK_BUDDY) return LK_CLEAN;
  if (want != LK_MIX) return want;
  const uint8_t a = noBuddy ? LK_CLEAN : LK_BUDDY, b = LK_SKY;
  if (again && (last == a || last == b) && millis() - since < 600000UL) return last;   // the show is only this clock: 10 minutes each
  last = last == a ? b : last == b ? a : rnd(2) ? a : b; since = millis();
  return last;
}
// Plays it; false = not on this panel. demo: a minute lasts 5 seconds.
static bool playBig(const ShowItem &it, bool demo) {
  static uint32_t ended = 0; static uint8_t was = 0;
  if (!hlOn()) return false;
  SmallView sv;
  const bool again = ended && millis() - ended < 1500;   // this clock right after itself: carry on where it was
  const uint8_t look = hlPick(it.look, again && !demo);
  const bool h12 = it.extra != "24", on = again && was == look && !demo;
  hlMost = smOn() ? smTall() ? 300 : 160 : HL_N;
  std::unique_ptr<HlBit[]> bits(look == LK_BUDDY ? new (std::nothrow) HlBit[hlMost] : nullptr);
  hlBit = bits.get(); hlBits = 0;
  HlIn s; std::vector<HlSay> say;
  FxGuard fxg; pjLabels = true; shownValid = false;
  if (!on) memset(&hl, 0, sizeof(hl)); else { if (hl.mv) strcpy(hl.cur, hl.nxt); hl.mv = 0; if (hl.n > 90000) hl.n = 0; }   // (an hour: the rain's sums stay exact)
  const uint32_t total = demo ? 21000 : (it.sec ? it.sec : 20) * 1000UL, start = millis();
  const time_t first = time(nullptr);
  uint8_t mv = rnd(3); int seen = -1;
  for (uint32_t t0;;) {
    t0 = millis(); const uint32_t ms = t0 - start;
    time_t t = time(nullptr); struct tm lt; localtime_r(&t, &lt);
    // until its time is over; a minute about to change is worth staying for
    if (ms >= total && !hl.mv && !(lt.tm_sec >= (it.sec ? 57 : 52) && ms < total + 12000 && !demo) && !wxHold(ms - total)) break;
    if ((int)(ms / 1000) / 20 != seen) { seen = ms / 20000; hlRead(s, it, look); if (smOn()) scLines(say, s, look, h12); else hlLines(say, look == LK_BUDDY ? 71 : look == LK_SKY ? 92 : 120 - hlLineW("WED 24"), look == LK_CLEAN || (look == LK_BUDDY && h12 && s.wx && (lt.tm_hour + 11) % 12 < 9)); }
    t = demo ? first + ms / 5000 * 60 : t + 1; localtime_r(&t, &lt);   // a second ahead: the new digit lands as the minute begins
    char d[5]; const int h = h12 ? (lt.tm_hour % 12 ? lt.tm_hour % 12 : 12) : lt.tm_hour;
    snprintf(d, sizeof(d), h12 ? "%2d%02d" : "%02d%02d", h, lt.tm_min);
    if (!hl.cur[0]) {                              // the first picture; what has fallen lies there already
      strcpy(hl.cur, d); hl.bx = smOn() ? SC_X[3] : HL_X[3];
      if (s.kind == WX_SNOW) for (int x = 0; x < W; x++) hl.snow[x] = 60 + sin8(x * 23) / 8;
    }
    s.sec = demo ? ms % 5000 * 60 / 5000 : (lt.tm_sec + 59) % 60;
    if (!hl.mv && strcmp(d, hl.cur)) hlGo(d, s.sleep ? HM_QUIET : HM_STAMP + mv++ % 3);
    if (say.empty()) s.line = ""; else { const HlSay &l = say[ms / 5000 % say.size()]; s.line = l.s; s.lineC = s.sleep ? mix(0x3C4678, l.c, 0.35f) : l.c; }
    if (it.rainbow) s.ink = hsv(t0 / 8 % 1536);
    if (smOn()) scFrame(s, look);
    else look == LK_BUDDY ? hlFrameA(s) : look == LK_SKY ? hlFrameB(s) : hlFrameC(s);
    pushCanvas();
    if (waitFrame(t0, 40)) break;
  }
  hlBit = nullptr; ended = demo ? 0 : millis(); if (!ended) ended = 1; was = demo ? 0 : look;
  return true;
}
// ---------- Trying them out ----------
static uint8_t hlDemo = 0;
static void hlDemoAsk(int k) { if (hlOn()) { hlDemo = LK_BUDDY + k - 100; buttonAction = BTN_NEXT; } }   // ends what is on now
bool hlDemoPlay() {                                // loop(): true = it played one
  if (!hlDemo) return false;
  ShowItem it; it.type = 'c'; it.look = hlDemo; it.fg = th().main; hlDemo = 0;
  return timeValid() && playBig(it, true);
}
