// Weather buddy: a soft, shaded little character pops in for about 3.4 s and acts out the weather.
// Poses are pre-rendered (tools/make-buddy.py -> bud_sprites.h, ~8 KB); here they are scaled with a springy pop,
// squashed, shaken and moved, and the small live bits (rain, flakes, breath, sweat, sparkles) are drawn on top.
// It's small: on the weather screen it slides in from the right edge beside the temperature, on the clock and stocks
// it pops up from the bottom right corner. Which mood and when: budPick (weather.ino).
#include "bud_sprites.h"
enum { BUD_NONE, BUD_COLD, BUD_RAIN, BUD_SNOW, BUD_HOT, BUD_SUN, BUD_CLOUD, BUD_DEMO };
static const uint32_t BUD_DELAY = 1200;          // after the screen starts
static const uint32_t BUD_LEN = 3400;            // one cameo
static bool budSlot = true;                      // true = weather screen (slides in), false = clock/stocks (pops up)
static float budOx = 0, budOy = 0;               // live bits are laid out at full size and drawn at BUD_Z
static const float budZ = 0.625f;                // around (budOx, budOy): the size make-buddy.py draws the poses at

static float budClamp(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static float budSmooth(float t) { t = budClamp(t); return t * t * (3 - 2 * t); }
static float budSpring(float t) {                // 0 -> 1 with a bouncy overshoot
  if (t <= 0) return 0;
  const float w = 16, z = 0.42f, wd = w * 0.9075f;   // sqrt(1 - z*z)
  return 1 - expf(-z * w * t) * (cosf(wd * t) + z * w / wd * sinf(wd * t));
}
static inline void budBlend(int x, int y, float r, float g, float b, float a) {   // premultiplied colour over
  if ((unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H || a <= 0.004f) return;
  uint8_t *p = canvas[y][x]; float k = 1 - a;
  p[0] = (uint8_t)std::min(255.0f, p[0] * k + r); p[1] = (uint8_t)std::min(255.0f, p[1] * k + g); p[2] = (uint8_t)std::min(255.0f, p[2] * k + b);
}
// A soft round dot (gaussian), colour c, strength a (0..1).
static void budDot(float x, float y, float s, uint32_t c, float a) {
  if (a <= 0.01f) return;
  x = budOx + (x - budOx) * budZ; y = budOy + (y - budOy) * budZ; s *= budZ;
  int r = (int)(s * 2.2f) + 1;
  for (int yy = (int)y - r; yy <= (int)y + r; yy++)
    for (int xx = (int)x - r; xx <= (int)x + r; xx++) {
      float dx = xx + 0.5f - x, dy = yy + 0.5f - y, w = a * expf(-(dx * dx + dy * dy) / (2 * s * s));
      if (w > 1) w = 1;
      budBlend(xx, yy, ((c >> 16) & 255) * w, ((c >> 8) & 255) * w, (c & 255) * w, w);
    }
}
// Reads a run-length coded pose one row at a time (rows only ever move down).
struct BudRows {
  const BudSprite *s; const uint8_t *p; int run = 0; bool lit = false; int row = -1;
  uint8_t a[64], b[64];                          // rows row and row + 1
  void next(uint8_t *out) {
    for (int x = 0; x < s->w; x++) {
      if (!run) { uint8_t n = pgm_read_byte(p++); lit = n < 128; run = lit ? n + 1 : n - 127; }
      out[x] = lit ? pgm_read_byte(p++) : 0; run--;
    }
  }
  int got = 0;                                   // rows read so far
  void begin(const BudSprite *sp) { s = sp; p = sp->d; memset(a, 0, sizeof a); next(b); got = 1; row = -1; }   // a = row -1
  void at(int r) {                               // make a = row r, b = row r + 1 (see-through outside the pose)
    while (row < r) {
      memcpy(a, b, sizeof a);
      if (got < s->h) { next(b); got++; } else memset(b, 0, sizeof b);
      row++;
    }
  }
};
// Draws pose id with its bottom centre at (ax, ay), scaled sx by sy, bilinear; rows at or below clipY are skipped, fade 0..1.
static void budSprite(int id, float ax, float ay, float sx, float sy, float clipY, float fade) {
  const BudSprite &s = BUD_SPR[id];
  ax = budOx + (ax - budOx) * budZ; ay = budOy + (ay - budOy) * budZ;   // the poses are already drawn small
  if (clipY < 999) clipY = budOy + (clipY - budOy) * budZ;
  if (sx < 0.02f || sy < 0.02f || s.w > 64) return;
  float sax = s.ax4 / 4.0f, say = s.ay4 / 4.0f;
  int x0 = (int)floorf(ax - sax * sx) - 1, x1 = (int)ceilf(ax + (s.w - sax) * sx) + 1;
  int y0 = (int)floorf(ay - say * sy) - 1, y1 = (int)ceilf(ay + (s.h - say) * sy) + 1;
  x0 = std::max(x0, 0); x1 = std::min(x1, W); y1 = std::min(y1, H); if (clipY < y1) y1 = (int)clipY;
  BudRows rd; rd.begin(&s);
  for (int y = std::max(y0, 0); y < y1; y++) {
    float fy = (y + 0.5f - ay) / sy + say - 0.5f;
    int r0 = (int)floorf(fy); float wy = fy - r0;
    if (r0 >= s.h) break;
    if (r0 < -1) continue;
    rd.at(r0);
    for (int x = x0; x < x1; x++) {
      float fx = (x + 0.5f - ax) / sx + sax - 0.5f;
      int c0 = (int)floorf(fx); float wx = fx - c0;
      if (c0 < -1 || c0 >= s.w) continue;
      float acc[4] = {0, 0, 0, 0};
      const uint8_t *rows[2] = {rd.a, rd.b};
      for (int j = 0; j < 2; j++)
        for (int i = 0; i < 2; i++) {
          int c = c0 + i; if (c < 0 || c >= s.w) continue;
          uint8_t ix = rows[j][c]; if (!ix) continue;
          float w = (i ? wx : 1 - wx) * (j ? wy : 1 - wy);
          for (int k = 0; k < 4; k++) acc[k] += w * pgm_read_byte(&BUD_PAL[ix][k]);
        }
      if (acc[3] < 1) continue;
      budBlend(x, y, acc[0] * fade, acc[1] * fade, acc[2] * fade, acc[3] * fade / 255);
    }
  }
}
// One cameo of mood k at t seconds (0..3.4).
static void budCameo(uint8_t k, float t) {
  const float T_IN = 0.15f, T_OUT = 2.75f;
  float scale, st;
  if (t > T_OUT) {                               // a little squash down, then pop away
    float q = (t - T_OUT) / 0.42f;
    if (q < 0.4f) { scale = 1; st = -0.16f * budSmooth(q / 0.4f); }
    else { float kk = budClamp((q - 0.4f) / 0.6f); scale = 1 - kk * kk * (2.7f * kk - 1.7f); st = 0.18f * (1 - kk); }
    if (scale < 0) scale = 0;
  } else {
    scale = budSpring(t - T_IN);
    float dp = (budSpring(t - T_IN + 0.01f) - scale) / 0.01f;
    st = std::max(-0.18f, std::min(0.22f, dp * 0.022f));
  }
  float ax = budSlot ? W - 11 : W - 13, ay = budSlot ? 41 : H + 4;   // body's bottom centre: right of the temperature /
                                                 // clock corner (live bits below are in full-size units)
  float slide = 0;                               // weather screen: slides in from the right instead of popping
  if (budSlot) {
    float in = budSpring((t - T_IN) * 0.8f), out = t > T_OUT ? budSmooth((t - T_OUT) / 0.5f) : 0;
    slide = (1 - in) * 48 + out * out * 48;
    st = t > T_OUT ? 0 : std::max(-0.12f, std::min(0.12f, (in - 1) * 0.6f));   // leans as it brakes
    scale = 1;
  }
  budOx = ax; budOy = ay;
  if (scale <= 0.01f && t < T_OUT) return;
  float breathe = 0.015f * sinf(2 * PI * 0.9f * t);
  float dx = 0, dy = 0, clip = 999;
  int pose = 0;
  auto in = [&](float a, float b) { return t >= a && t < b; };
  switch (k) {
    case BUD_COLD: {
      for (float b0 : {0.95f, 2.0f}) { float b1 = b0 + (b0 < 1 ? 0.6f : 0.5f);
        if (in(b0, b1)) dx += 0.65f * sinf(PI * (t - b0) / (b1 - b0)) * sinf(2 * PI * 12.5f * t); }
      pose = in(1.1f, 1.62f) ? BS_COLD_UP : in(1.62f, 2.05f) ? BS_COLD_O : in(2.15f, 2.31f) ? BS_COLD_BLINK : t > 2.45f ? BS_COLD_SMILE : BS_COLD_WAVY;
      break; }
    case BUD_RAIN:
      dx = 0.6f * sinf(2 * PI * 0.7f * t);
      pose = in(1.0f, 2.0f) ? BS_RAIN_HAPPY : in(2.2f, 2.36f) ? BS_RAIN_BLINK : t >= 2.36f ? BS_RAIN_HAPPY : BS_RAIN_UP;
      break;
    case BUD_SUN: {
      for (float b0 : {1.0f, 1.45f, 1.9f}) if (in(b0, b0 + 0.3f)) st -= 0.09f * sinf(PI * (t - b0) / 0.3f);   // grooving
      pose = in(1.9f, 2.25f) ? BS_SUN_COOL : t >= 2.25f ? BS_SUN_WINK : BS_SUN_SHADES;
      break; }
    case BUD_CLOUD: {
      float up = budSpring(t - 0.45f) - (t > 2.45f ? budSmooth((t - 2.45f) / 0.3f) : 0);
      dy = 15 * (1 - up) * scale; clip = ay - 1 * scale;
      pose = in(0.95f, 1.45f) ? BS_CLOUD_LEFT : in(1.5f, 2.0f) ? BS_CLOUD_RIGHT : in(2.25f, 2.4f) ? BS_CLOUD_BLINK : BS_CLOUD_UP;
      break; }
    case BUD_HOT:
      dx = 0.5f * sinf(2 * PI * 0.5f * t);
      pose = in(1.55f, 2.15f) ? BS_HOT_LICK : in(0.5f, 1.5f) && ((int)(t * 4) & 1) ? BS_HOT_SHUT : BS_HOT_PANT;
      break;
    case BUD_SNOW:
      if (in(1.75f, 2.15f)) dy -= 2.5f * sinf(PI * (t - 1.75f) / 0.4f);   // happy hop
      pose = t < 1.2f ? BS_SNOW_UP : t < 1.7f ? BS_SNOW_TONGUE : BS_SNOW_HAPPY;
      break;
  }
  float sy = scale * (1 + st) * (1 + breathe), sx = scale * (1 - 0.7f * st) * (1 - 0.6f * breathe);
  float bx = ax + dx + slide, by = ay + dy;
  // the body's centre and size on screen (for the live bits)
  float cx = bx, cy = by - 13.4f * sy, live = budClamp(scale * 2) * (1 - budClamp(slide / 30));
  if (k == BUD_RAIN) {                           // rain falls around the umbrella, splashing off it
    for (int i = 0; i < 9; i++) {
      float x = ax - 22 + i * 5.3f + (i % 3) * 0.7f, sp = 46 + (i % 4) * 5;
      float y = fmodf((t + i * 0.37f) * sp, 60) - 6;
      float ux = (x - (bx + 2 * sx)) / (21 * sx), canopy = ux * ux < 1 ? by - 29 * sy - 13.5f * sy * sqrtf(1 - ux * ux) : 999;
      if (y > canopy) {                           // hit the umbrella: a tiny splash
        float q = (y - canopy) / 8; if (q < 1) { budDot(x - 1.5f * q * 3, canopy - 1 - 2 * q, 0.45f, 0xBFE0FF, (1 - q) * live); budDot(x + 1.5f * q * 3, canopy - 1 - 2 * q, 0.45f, 0xBFE0FF, (1 - q) * live); }
        continue;
      }
      for (int j = 0; j < 4; j++) budDot(x - j * 0.15f, y - j, 0.45f, 0x8CC8FF, (0.9f - j * 0.2f) * live);
    }
  }
  if (k == BUD_CLOUD) {                           // behind the cloud, clipped at its middle
    budSprite(pose, bx, by, sx, sy, clip, 1);
    float cs = budSlot ? 1 : budSpring(t - 0.05f) * (t > T_OUT ? scale : 1);
    budSprite(BS_CLOUD_FRONT, ax + slide, ay, cs, cs, 999, 1);
  } else budSprite(pose, bx, by, sx, sy, 999, 1);
  switch (k) {
    case BUD_COLD:
      for (int i = 0; i < 2; i++) { float t0 = 1.64f + 0.12f * i, q = (t - t0) / 0.9f;   // breath clouds
        if (q > 0 && q < 1) budDot(cx - 3 - 9 * q - i, cy + 2.2f - 7 * q * q - 2 * q, 0.8f + 2.2f * q, 0xD2E6FF, 0.55f * powf(1 - q, 1.5f)); }
      [[fallthrough]];                            // snowflakes in front too
    case BUD_SNOW: {
      static const float FL[4][3] = {{6, 9, 0.0f}, {39, 11, 0.5f}, {18, 8, 0.9f}, {31, 10, 0.3f}};
      for (int i = 0; i < 4; i++) {
        float y = fmodf((t + FL[i][2]) * FL[i][1], 70) - 4, x = ax - 24 + FL[i][0] + 1.2f * sinf(t * 2 + i);
        budDot(x, y, 0.65f, 0xFFFFFF, 0.95f * live);
      }
      if (k == BUD_SNOW && t < 1.45f) {           // one flake drifts down onto the tongue
        float q = budSmooth(t / 1.45f);
        budDot(cx + 6 - 6 * q + 1.5f * sinf(t * 5), cy - 18 + (18 + 3.2f * sy) * q, 0.7f, 0xFFFFFF, live);
      }
      break; }
    case BUD_SUN:
      if (in(1.1f, 1.7f)) {                       // a glint on the left lens
        float q = (t - 1.1f) / 0.6f, a = sinf(PI * q) * live, gx = cx - 5.5f * sx, gy = cy - 2.5f * sy;
        for (int j = -3; j <= 3; j++) { float w = a * (1 - fabsf(j) / 4); budDot(gx + j * 0.9f, gy, 0.5f, 0xFFFFFF, w); budDot(gx, gy + j * 0.9f, 0.5f, 0xFFFFFF, w); }
      }
      break;
    case BUD_HOT:
      for (int i = 0; i < 2; i++) {               // sweat drops slide off the head
        float q = fmodf(t * 0.9f + i * 0.5f, 1);
        float sgn = i ? 1 : -1, x = cx + sgn * (8.5f + 2.5f * q) * sx, y = cy - 7 * sy + 10 * q * q;
        budDot(x, y, 0.6f, 0x9AD8FF, 0.9f * live * (1 - q * q));
      }
      { float q = fmodf(t * 1.1f, 1);             // the ice pop drips
        budDot(cx + 19 * sx, cy + 0.5f * sy + 9 * q * q, 0.5f, 0xF070D0, live * (1 - q)); }
      break;
  }
  if (!budSlot && t > T_OUT + 0.17f) {           // sparkles as it pops away
    float q = (t - T_OUT - 0.17f) / 0.45f;
    if (q < 1) for (int i = 0; i < 7; i++) {
      float an = i * 2 * PI / 7 + 0.3f, rr = 6 + 10 * budSmooth(q);
      budDot(ax + rr * cosf(an), ay - 13.5f + rr * 0.8f * sinf(an), 0.75f, 0xFFEBB4, 1 - q);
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
