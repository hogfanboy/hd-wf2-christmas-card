// Weather buddy: a little golden character slides in for about 3.4 s and acts out the weather.
// The poses are hand-placed pixel art, one dot per LED, shaded to look round (tools/make-buddy.py -> bud_sprites.h,
// ~7 KB). They are only ever moved by whole LEDs, never scaled, so they stay sharp. The small live bits (rain, flakes,
// breath, sweat, sparkles) are single LEDs too. On the weather screen it slides in from the right edge beside the
// temperature; on the clock and stocks it bobs up from the bottom right corner. Which mood and when: budPick (weather.ino).
#include "bud_sprites.h"
enum { BUD_NONE, BUD_COLD, BUD_RAIN, BUD_SNOW, BUD_HOT, BUD_SUN, BUD_CLOUD, BUD_DEMO };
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
// Unpacks pose id into budPix (one palette index per LED, row by row; 0 = see-through).
static uint8_t budPix[40 * 40];
static void budUnpack(int id) {   // (no BudSprite in signatures: Arduino lists them before the include)
  const BudSprite &s = BUD_SPR[id];
  const uint8_t *p = s.d; int run = 0; bool lit = false;
  for (int i = 0; i < s.w * s.h; i++) {
    if (!run) { uint8_t n = pgm_read_byte(p++); lit = n < 128; run = lit ? n + 1 : n - 127; }
    run--;
    budPix[i] = lit ? pgm_read_byte(p++) : 0;
  }
}
// Draws pose id with the body's bottom centre at (ax, ay); rows at or below clipY are left out.
static void budSprite(int id, int ax, int ay, int clipY) {
  budUnpack(id); const BudSprite &s = BUD_SPR[id];
  for (int r = 0; r < s.h; r++)
    for (int c = 0; c < s.w; c++) {
      uint8_t ix = budPix[r * s.w + c]; int x = ax - s.ax + c, y = ay - s.ay + r;
      if (!ix || (unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H || y >= clipY) continue;
      for (int k = 0; k < 3; k++) canvas[y][x][k] = pgm_read_byte(&BUD_PAL[ix][k]);
    }
}
// The top edge of pose id drawn at (ax, ay), in screen column x (99 = nothing there).
static int budTop(int id, int ax, int ay, int x) {
  const BudSprite &s = BUD_SPR[id]; int c = x - (ax - s.ax);
  if (c < 0 || c >= s.w) return 99;
  for (int r = 0; r < s.h; r++) if (budPix[r * s.w + c]) return ay - s.ay + r;
  return 99;
}
// A falling streak: bright head at (x, y), dimmer tail above.
static void budDrop(int x, int y, uint32_t head, uint32_t tail, float a) { budPx(x, y, head, a); budPx(x, y - 1, tail, a); }

// One cameo of mood k at t seconds (0..3.4).
static void budCameo(uint8_t k, float t) {
  const float T_IN = 0.15f, T_OUT = 2.75f;
  // where the body's bottom centre rests: right of the temperature / the clock's bottom right corner
  int ax = budSlot ? 117 : W - 12, ay = budSlot ? 42 : H + 2;
  float in = budSpring((t - T_IN) * 0.8f), out = t > T_OUT ? budSmooth((t - T_OUT) / 0.5f) : 0;
  float away = (1 - in) + out * out;             // 0 = in place
  if (budSlot) ax += (int)lroundf(away * 40); else ay += (int)lroundf(away * 30);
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
      int tp = budTop(pose, bx, by, x);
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
        int px = bx - 10 - (int)(6 * q) - i, py = by - 7 - (int)(2 * q), st = q < 0.2f ? 0 : q < 0.5f ? 1 : 2;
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
// Draws the cameo over the canvas; ms = time since the screen started (nothing before BUD_DELAY or after the end).
// The demo (POST /api/buddy?k=7) plays every mood in turn for as long as the screen is up.
void budDraw(uint8_t k, uint32_t ms) {
  if (!k || ms < BUD_DELAY) return;
  uint32_t t = ms - BUD_DELAY;
  if (k == BUD_DEMO) {
    static const uint8_t ORDER[6] = {BUD_SUN, BUD_CLOUD, BUD_RAIN, BUD_SNOW, BUD_COLD, BUD_HOT};
    const uint32_t per = BUD_LEN + 400;
    static uint32_t base = 0, next = 0, last = 0;  // each new screen carries on with the next mood
    if (t < last) base = next;
    last = t; next = base + t / per + 1;
    k = ORDER[(base + t / per) % 6]; t %= per;
    if (t >= BUD_LEN) return;
  } else if (t >= BUD_LEN) return;
  budCameo(k, t / 1000.0f);
}
