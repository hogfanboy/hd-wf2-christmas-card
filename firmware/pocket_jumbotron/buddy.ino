// Weather buddy: a little golden character slides in for about 3.4 s and acts out the weather.
// The poses are hand-placed pixel art, one dot per LED, shaded to look round (tools/make-buddy.py -> bud_sprites.h,
// ~7 KB). They are only ever moved by whole LEDs, never scaled, so they stay sharp. The small live bits (rain, flakes,
// breath, sweat, sparkles) are single LEDs too. On the weather screen it slides in from the right edge beside the
// temperature; on the clock and stocks it bobs up from the bottom right corner. Which mood and when: budPick (weather.ino).
#include "bud_sprites.h"
#include "bud_pack.h"                         // another buddy, sent by the app
enum { BUD_NONE, BUD_COLD, BUD_RAIN, BUD_SNOW, BUD_HOT, BUD_SUN, BUD_CLOUD, BUD_DEMO, BUD_HOL_DEMO };
// Holiday buddy: on a holiday, birthday or countdown day it wears the day's outfit instead (cameo BUD_HOL + outfit).
// Outfit order = HOLIDAY_POSES in tools/make-buddy.py (two poses each: main, happy).
enum { HO_XMAS, HO_BDAY, HO_NEWYEAR, HO_FLAG, HO_HALLOWEEN, HO_HEART, HO_STPAT, HO_EASTER, HO_THANKS, HO_FATHERS, HO_COUNT };
static const uint8_t BUD_HOL = 16;
static const uint32_t BUD_DELAY = 1200;          // after the screen starts
static const uint32_t BUD_LEN = 3400;            // one cameo
static bool budSlot = true;                      // true = weather screen (slides in), false = clock/stocks (bobs up)

static float budClamp(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static float budSmooth(float t) { t = budClamp(t); return t * t * (3 - 2 * t); }
static float budSpring(float t) {                // 0 -> 1 with a bouncy overshoot
  if (t <= 0) return 0;
  const float w = 16, z = 0.42f, wd = w * 0.9075f;   // sqrt(1 - z*z)
  return 1 - expf(-z * w * t) * (cosf(wd * t) + z * w / wd * sinf(wd * t));
}
// One LED, colour c dimmed to a (0..1) and laid over what's there (a = 1: replaces it).
static void budPx(int x, int y, uint32_t c, float a = 1) {
  if ((unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H || a <= 0.02f) return;
  uint8_t *p = canvas[y][x]; a = budClamp(a);
  p[0] = (uint8_t)(p[0] * (1 - a) + ((c >> 16) & 255) * a);
  p[1] = (uint8_t)(p[1] * (1 - a) + ((c >> 8) & 255) * a);
  p[2] = (uint8_t)(p[2] * (1 - a) + (c & 255) * a);
}
void budBegin() {
  if (LittleFS.exists(BP_NEW)) LittleFS.remove(BP_NEW);   // the power went off while one came in
  if (bpLoad(BP_FILE, true)) Serial.printf("Buddy: %s\n", bpHead->id);
}
// Unpacks pose id into budPix (one palette index per LED, row by row; 0 = see-through).
static uint8_t budPix[40 * 40];
static BudSprite budSpr;                         // the pose in budPix, and its colors
static const uint8_t *budPal;
static void budUnpack(int id) {   // (no BudSprite in signatures: Arduino lists them before the include)
  const uint8_t *end; budSpr = bpSprite(id, end, budPal);
  const BudSprite &s = budSpr;
  const uint8_t *p = s.d; int run = 0; bool lit = false;
  for (int i = 0; i < s.w * s.h; i++) {
    if (end && p >= end) { budPix[i] = 0; continue; }   // (the rest is see-through)
    if (!run) { uint8_t n = pgm_read_byte(p++); lit = n < 128; run = lit ? n + 1 : n - 127; }
    run--;
    budPix[i] = lit ? pgm_read_byte(p++) : 0;
  }
}
// Draws pose id with the body's bottom centre at (ax, ay); rows at or below clipY are left out.
static void budSprite(int id, int ax, int ay, int clipY) {
  budUnpack(id); const BudSprite &s = budSpr;
  for (int r = 0; r < s.h; r++)
    for (int c = 0; c < s.w; c++) {
      uint8_t ix = budPix[r * s.w + c]; int x = ax - s.ax + c, y = ay - s.ay + r;
      if (!ix || (unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H || y >= clipY) continue;
      for (int k = 0; k < 3; k++) canvas[y][x][k] = budPal[ix * 3 + k];
    }
}
// The top edge of the pose in budPix drawn at (ax, ay), in screen column x (99 = nothing there).
static int budTop(int ax, int ay, int x) {
  const BudSprite &s = budSpr; int c = x - (ax - s.ax);
  if (c < 0 || c >= s.w) return 99;
  for (int r = 0; r < s.h; r++) if (budPix[r * s.w + c]) return ay - s.ay + r;
  return 99;
}
// A falling streak: bright head at (x, y), dimmer tail above.
static void budDrop(int x, int y, uint32_t head, uint32_t tail, float a) { budPx(x, y, head, a); budPx(x, y - 1, tail, a); }

// Where the body's bottom centre rests. Small walls (xsmall.ino): in the weather icon's place, which makes room (budHere).
static void budSpot(int &ax, int &ay) {
  if (!budSlot) { ax = vW - 12; ay = vH + 2; }
  else if (vW == W) { ax = 117; ay = 42; }
  else { ax = vH == 32 ? 15 : 34; ay = vH == 32 ? 23 : 33; }
}
static bool budHere(uint8_t k, uint32_t ms) { return k && ms >= BUD_DELAY && (k == BUD_DEMO || k == BUD_HOL_DEMO || ms < BUD_DELAY + BUD_LEN); }
// One cameo of mood k at t seconds (0..3.4).
static void budCameo(uint8_t k, float t) {
  const float T_IN = 0.15f, T_OUT = 2.75f;
  // where the body's bottom centre rests: right of the temperature / the clock's bottom right corner
  int ax, ay; budSpot(ax, ay);
  float in = budSpring((t - T_IN) * 0.8f), out = t > T_OUT ? budSmooth((t - T_OUT) / 0.5f) : 0;
  float away = (1 - in) + out * out;             // 0 = in place
  if (budSlot) ax += (int)lroundf(away * (vH == 32 ? -40 : 40)); else ay += (int)lroundf(away * 30);
  if (away > 0.98f) return;
  float live = away < 0.06f ? 1 : 0;             // the live bits only once it has arrived
  auto in_ = [&](float a, float b) { return t >= a && t < b; };
  int dx = 0, dy = 0, pose = 0;
  switch (k) {
    case BUD_COLD:                               // shivers, puffs, blinks, then a brave smile
      if (in_(0.95f, 1.55f) || in_(2.0f, 2.5f)) dx = ((int)(t * 22) & 1) ? 1 : -1;
      pose = in_(1.6f, 2.05f) ? BS_COLD_O : in_(2.15f, 2.31f) ? BS_COLD_BLINK : t > 2.5f ? BS_COLD_SMILE : BS_COLD_WAVY;
      break;
    case BUD_RAIN:                               // happy under the umbrella
      pose = in_(1.0f, 2.0f) || t >= 2.36f ? BS_RAIN_HAPPY : in_(2.2f, 2.36f) ? BS_RAIN_BLINK : BS_RAIN_UP;
      break;
    case BUD_SUN:                                // grooves (little hops), the shades glint, then a grin
      for (float b0 : {1.0f, 1.45f, 1.9f}) if (in_(b0, b0 + 0.16f)) dy = -1;
      pose = in_(1.1f, 1.6f) ? BS_SUN_GLINT : t >= 2.05f ? BS_SUN_GRIN : BS_SUN_SHADES;
      break;
    case BUD_CLOUD: {                            // peeks up from behind a cloud, looks around, ducks back down
      float up = budSpring(t - 0.45f) - (t > 2.45f ? budSmooth((t - 2.45f) / 0.3f) : 0);
      dy = (int)lroundf(12 * (1 - up));
      pose = in_(0.95f, 1.45f) ? BS_CLOUD_LEFT : in_(1.5f, 2.0f) ? BS_CLOUD_RIGHT : in_(2.25f, 2.4f) ? BS_CLOUD_BLINK : BS_CLOUD_UP;
      break; }
    case BUD_HOT:                                // pants, squeezes its eyes, tongue out
      pose = in_(1.55f, 2.15f) ? BS_HOT_LICK : in_(0.5f, 1.5f) && ((int)(t * 4) & 1) ? BS_HOT_SHUT : BS_HOT_PANT;
      break;
    case BUD_SNOW:                               // catches a flake on its tongue, happy hop
      if (in_(1.75f, 2.15f)) dy = -(int)lroundf(2 * sinf(PI * (t - 1.75f) / 0.4f));
      pose = in_(1.2f, 1.7f) ? BS_SNOW_TONGUE : t >= 1.7f ? BS_SNOW_HAPPY : BS_SNOW_UP;
      break;
  }
  int bx = ax + dx, by = ay + dy;                // the body's bottom centre; body = bx-8..bx+7, by-15..by-1
  if (k == BUD_RAIN && live > 0) {               // rain falls around the umbrella and splashes off it
    budUnpack(pose);
    for (int i = 0; i < 9; i++) {
      int x = bx - 13 + i * 3 + (i & 1), sp = 34 + (i % 3) * 7;
      int y = by - 30 + (int)fmodf((t + i * 0.29f) * sp, 34);
      int tp = budTop(bx, by, x);
      if (y >= tp) {                             // hit the umbrella: a two-dot splash for a moment
        if (y - tp < 3) { budPx(x - 1, tp - 1, 0xC8E6FF, 0.9f); budPx(x + 1, tp - 1, 0xC8E6FF, 0.9f); }
        continue;
      }
      if (y <= by) budDrop(x, y, 0x78BEFF, 0x2A64D2, 1);
    }
  }
  budSprite(pose, bx, by, k == BUD_CLOUD ? ay - 2 : 999);   // the cloud hides the body's lower half
  if (k == BUD_CLOUD) budSprite(BS_CLOUD_FRONT, ax, ay, 999);
  if (!live) return;
  switch (k) {
    case BUD_COLD:
      for (int i = 0; i < 2; i++) {              // two breath puffs drift off to the left
        float q = (t - 1.65f - 0.22f * i) / 0.8f;
        if (q <= 0 || q >= 1) continue;
        bool up = bpReach();                     // (a beak on the other side: up from its tip)
        int px = up ? bx + 8 + i : bx - 10 - (int)(6 * q) - i, py = up ? by - 10 - (int)(8 * q) : by - 7 - (int)(2 * q), st = q < 0.2f ? 0 : q < 0.5f ? 1 : 2;
        float a = q < 0.5f ? 0.95f : 0.95f * (1 - (q - 0.5f) / 0.5f);
        budPx(px, py, 0xD2E6FF, a);
        if (st >= 1) { budPx(px - 1, py, 0xD2E6FF, a); budPx(px + 1, py, 0xD2E6FF, a * 0.7f); budPx(px, py - 1, 0xD2E6FF, a); budPx(px, py + 1, 0xD2E6FF, a * 0.7f); }
        if (st >= 2) { budPx(px - 1, py - 1, 0x96BEF0, a); budPx(px + 1, py - 1, 0x96BEF0, a * 0.6f); budPx(px - 1, py + 1, 0x96BEF0, a * 0.6f); budPx(px - 2, py, 0x96BEF0, a * 0.6f); }
      }
      [[fallthrough]];                            // snowflakes for cold too
    case BUD_SNOW: {
      static const int8_t FL[5][3] = {{-14, 7, 0}, {11, 9, 5}, {-5, 6, 9}, {6, 8, 3}, {-10, 5, 7}};   // x, speed, phase
      for (int i = 0; i < 5; i++) {
        int y = by - 32 + (int)fmodf(t * FL[i][1] + FL[i][2] * 3.1f, 34);
        int x = bx + FL[i][0] + (((int)(t * 1.5f + i)) & 1);
        if (y < by) budPx(x, y, 0xFFFFFF, 0.95f);
      }
      if (k == BUD_SNOW && t >= 0.4f && t < 1.45f) {   // one flake drifts down onto the tongue
        float q = budSmooth((t - 0.4f) / 1.05f);
        budPx(bx + 3 - (int)lroundf(3 * q), by - 26 + (int)lroundf(22 * q), 0xFFFFFF);
      }
      break; }
    case BUD_SUN:
      if (in_(1.1f, 1.6f)) {                       // a sparkle off the shades
        float a = sinf(PI * (t - 1.1f) / 0.5f); int gx = bx - 8, gy = by - 11;
        budPx(gx, gy, 0xFFFFFF, a);
        if (a > 0.5f) { budPx(gx - 1, gy, 0xFFFFFF, a * 0.6f); budPx(gx + 1, gy, 0xFFFFFF, a * 0.6f); budPx(gx, gy - 1, 0xFFFFFF, a * 0.6f); budPx(gx, gy + 1, 0xFFFFFF, a * 0.6f); }
      }
      break;
    case BUD_HOT:
      for (int i = 0; i < 2; i++) {               // sweat drops run down beside the head
        float q = fmodf(t * 0.9f + i * 0.5f, 1);
        int x = i ? bx + 8 : bx - 9, y = by - 13 + (int)(9 * q * q);
        budDrop(x, y + 1, 0x3C96FF, 0x8CD2FF, 1 - q * q);
      }
      { float q = fmodf(t * 1.1f, 1);              // the ice pop drips
        budPx(bx - 14, by - 9 + (int)(8 * q * q), 0xFF46AA, 1 - q); }
      break;
  }
  if (!budSlot && t > T_OUT && t < T_OUT + 0.45f) {   // sparkles as it ducks away
    float q = (t - T_OUT) / 0.45f;
    for (int i = 0; i < 6; i++) {
      float an = i * 2 * PI / 6 + 0.4f, rr = 7 + 8 * q;
      budPx(bx + (int)lroundf(rr * cosf(an)), by - 9 + (int)lroundf(rr * 0.8f * sinf(an)), 0xFFEBB4, 1 - q);
    }
  }
}
// A confetti piece / sparkle colour from a small party palette.
static const uint32_t BUD_PARTY[6] = {0xFF3C64, 0xFFDC32, 0x3CC8FF, 0x64F05A, 0xC864FF, 0xFFFFFF};
// One holiday cameo of outfit o at t seconds: arrives, two little hops, a happy face, the day's live bits, leaves.
static void holCameo(uint8_t o, float t) {
  const float T_IN = 0.15f, T_OUT = 2.75f;
  int ax, ay; budSpot(ax, ay);
  float in = budSpring((t - T_IN) * 0.8f), out = t > T_OUT ? budSmooth((t - T_OUT) / 0.5f) : 0;
  float away = (1 - in) + out * out;
  if (budSlot) ax += (int)lroundf(away * (vH == 32 ? -40 : 40)); else ay += (int)lroundf(away * 30);
  if (away > 0.98f) return;
  bool live = away < 0.06f;
  auto in_ = [&](float a, float b) { return t >= a && t < b; };
  int dy = 0;
  for (float b0 : {0.95f, 1.35f}) if (in_(b0, b0 + 0.25f)) dy = -(int)lroundf(2 * sinf(PI * (t - b0) / 0.25f));
  int m0 = BS_HOL_XMAS + 2 * o, pose = m0;
  bool happy = t >= 1.3f && t < 2.5f;
  switch (o) {
    case HO_BDAY: pose = m0 + (((int)(t * 6)) & 1); break;                 // the candle flickers
    case HO_FLAG: pose = m0 + (((int)(t * 5)) & 1); break;                 // the flag waves
    case HO_NEWYEAR: pose = in_(1.0f, 1.9f) ? m0 : m0 + 1; break;        // toots the horn
    case HO_HALLOWEEN: pose = in_(1.3f, 1.9f) ? m0 + 1 : m0; break;      // "boo!"
    default: if (happy) pose = m0 + 1; break;
  }
  int bx = ax, by = ay + dy;
  budSprite(pose, bx, by, 999);
  if (!live || t > T_OUT) return;
  switch (o) {
    case HO_XMAS: {                                // snowflakes
      static const int8_t FL[5][3] = {{-14, 7, 0}, {11, 9, 5}, {-5, 6, 9}, {6, 8, 3}, {-10, 5, 7}};
      for (int i = 0; i < 5; i++) {
        int y = by - 32 + (int)fmodf(t * FL[i][1] + FL[i][2] * 3.1f, 34), x = bx + FL[i][0] + (((int)(t * 1.5f + i)) & 1);
        if (y < by) budPx(x, y, 0xFFFFFF, 0.95f);
      }
      break; }
    case HO_BDAY: case HO_NEWYEAR: case HO_FATHERS: case HO_EASTER: case HO_THANKS:
      if (t < 0.9f) break;                         // confetti from above once it has hopped
      for (int i = 0; i < 12; i++) {
        float q = t - 0.9f - (i % 4) * 0.12f; if (q < 0) continue;
        int x = bx - 16 + (i * 11) % 30 + (((int)(q * 4 + i)) & 1), y = by - 34 + (int)(q * (14 + (i % 3) * 4));
        if (y < by + 2) budPx(x, y, BUD_PARTY[i % 6], 1);
      }
      break;
    case HO_HEART:                                 // little hearts float up
      for (int i = 0; i < 3; i++) {
        float q = fmodf(t * 0.7f + i * 0.33f, 1);
        int x = bx - 12 + i * 11 + (((int)(q * 6)) & 1), y = by - 14 - (int)(q * 16);
        float a = q < 0.7f ? 1 : (1 - q) / 0.3f; uint32_t c = 0xFF5078;
        budPx(x, y, c, a); budPx(x + 2, y, c, a); budPx(x, y + 1, c, a); budPx(x + 1, y + 1, c, a); budPx(x + 2, y + 1, c, a); budPx(x + 1, y + 2, c, a);
      }
      break;
    case HO_FLAG: case HO_STPAT: case HO_HALLOWEEN: {   // sparkle bursts: red/white/blue, gold, purple and orange
      static const uint32_t C3[3][2] = {{0xFF3C3C, 0x50A0FF}, {0xFFDC32, 0xFFF5B4}, {0xB464FF, 0xFF8C00}};
      const uint32_t *c = C3[o == HO_FLAG ? 0 : o == HO_STPAT ? 1 : 2];
      for (int b = 0; b < 2; b++) {
        float q = fmodf(t * 1.1f + b * 0.5f, 1);
        int cx = bx + (b ? 9 : -12), cy = by - 22 + b * 3;
        for (int i = 0; i < 8; i++) {
          float an = i * PI / 4 + b * 0.4f, rr = 1 + 6 * q;
          budPx(cx + (int)lroundf(rr * cosf(an)), cy + (int)lroundf(rr * sinf(an)), c[(i + b) & 1], 1 - q * q);
        }
      }
      break; }
  }
}
// Draws the cameo over the canvas; ms = time since the screen started (nothing before BUD_DELAY or after the end).
// The demos (POST /api/buddy?k=7 weather, k=8 holidays) play every mood in turn for as long as the screen is up.
void budDraw(uint8_t k, uint32_t ms) {
  if (!k || ms < BUD_DELAY) return;
  uint32_t t = ms - BUD_DELAY;
  if (k == BUD_DEMO || k == BUD_HOL_DEMO) {
    static const uint8_t ORDER[6] = {BUD_SUN, BUD_CLOUD, BUD_RAIN, BUD_SNOW, BUD_COLD, BUD_HOT};
    const uint32_t per = BUD_LEN + 400, n = k == BUD_DEMO ? 6 : HO_COUNT;
    static uint32_t base = 0, next = 0, last = 0;  // each new screen carries on with the next mood
    if (t < last) base = next;
    last = t; next = base + t / per + 1;
    uint32_t i = (base + t / per) % n;
    k = k == BUD_DEMO ? ORDER[i] : BUD_HOL + i; t %= per;
    if (t >= BUD_LEN) { cuFree(); return; }
  } else if (t >= BUD_LEN) { cuFree(); return; }
  if (lookDraw(k, t / 1000.0f)) return;            // one with a large drawing (xlook.ino)
  if (k >= BUD_HOL) holCameo(k - BUD_HOL, t / 1000.0f);
  else budCameo(k, t / 1000.0f);
}

// ---------- Celebration: a countdown's big day, the kitchen timer done ----------
// Confetti cannons pop from both bottom corners (twice) while the buddy springs up in the middle, hops and cheers,
// then ducks away after PARTY_LEN; the confetti keeps fluttering down over the screen until PARTY_FALL.
// Every piece follows a fixed path worked out from t alone (no state), so any frame can be drawn on its own.
const uint32_t PARTY_LEN = 2800, PARTY_FALL = 5600;
static void partyConfetti(float t) {
  static const float T0[2] = {0.2f, 1.2f};       // the two bursts
  for (int b = 0; b < 2; b++) {
    float tb = t - T0[b];
    if (tb < 0) continue;
    if (tb < 0.18f)                              // a pop at each cannon's mouth
      for (int s = 0; s < 2; s++) for (int i = 0; i < 6; i++) {
        float an = -PI / 2 + (i - 2.5f) * 0.45f + (s ? -0.5f : 0.5f), rr = 2 + 18 * tb;
        budPx((s ? vW - 3 : 2) + (int)lroundf(rr * cosf(an)), vH - 2 + (int)lroundf(rr * sinf(an)), 0xFFF0B4, 1 - tb / 0.18f);
      }
    for (int i = 0; i < 60; i++) {
      uint32_t h = (uint32_t)(i * 2654435761u) ^ (b * 0x9E3779B9u);
      auto r = [&](int sh) { return ((h >> sh) & 255) / 255.0f; };
      bool right = i & 1;
      float an = (0.12f + 0.8f * r(0)) * (right ? -1 : 1), sp = 150 + 90 * r(8);   // from straight up, tipped inwards
      float vx = sp * sinf(an), vy = -sp * cosf(an), k = 3.4f + 1.4f * r(16), g = 60, e = expf(-k * tb), ft = g / k;
      float x = (right ? vW - 3 : 2) + vx * (1 - e) / k + sinf(tb * (3 + 2 * r(24)) + i) * 2.5f * budClamp(tb - 0.6f);
      float y = vH - 2 + (vy + ft) * (1 - e) / k - ft * tb;
      if (y >= vH) continue;
      uint32_t c = BUD_PARTY[(i >> 1) % 6];
      int xi = (int)lroundf(x), yi = (int)lroundf(y), turn = ((int)(tb * (8 + 6 * r(4)) + i)) & 3;   // tumbles as it falls
      if (turn == 0) { budPx(xi, yi, c); budPx(xi + 1, yi, c); }
      else if (turn == 2) { budPx(xi, yi, c); budPx(xi, yi + 1, c); }
      else budPx(xi, yi, c, 0.55f);              // edge on: a dimmer dot
    }
  }
}
// One frame of the celebration at t seconds: the buddy in pose0 (arriving) / pose1 (cheering), then the confetti on top
// (noBuddy: only the confetti).
void partyDraw(int pose0, int pose1, float t) {
  if (t >= PARTY_LEN / 1000.0f && cuOn) cuFree();
  if (t >= PARTY_FALL / 1000.0f) return;
  if (t < PARTY_LEN / 1000.0f && !noBuddy) {
    float in = budSpring((t - 0.05f) * 0.8f), out = t > 2.35f ? budSmooth((t - 2.35f) / 0.4f) : 0;
    int dy = 0;
    for (float b0 : {0.95f, 1.35f, 1.75f}) if (t >= b0 && t < b0 + 0.3f) dy = -(int)lroundf(3 * sinf(PI * (t - b0) / 0.3f));
    if (lookParty(pose0, t >= 1.35f, (1 - in) + out * out, dy)) { partyConfetti(t); return; }
    int by = (vH == 32 ? 31 : 52) + (int)lroundf(((1 - in) + out * out) * 40) + dy;
    budSprite(t >= 0.85f ? pose1 : pose0, vW / 2, by, 999);
  }
  partyConfetti(t);
}
// The countdown's text drops in from above as the buddy leaves: how far above its place it is now (0 = landed).
int partyTextDrop(float t) { return t < 2.45f ? 99 : (int)lroundf(48 * (1 - budSpring((t - 2.45f) * 0.9f))); }
