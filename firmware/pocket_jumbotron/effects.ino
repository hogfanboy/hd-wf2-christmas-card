// ---------- Effects library (drawn by the card: no storage, any length) ----------
// Used full screen (the "fx" item) or behind a message / clock / countdown / weather. Positions are in
// 1/16 pixel so slow things move smoothly. Fire borrows an 8 KB heat map only while it plays.

static Flake flakes[48];
struct Spark { int16_t x, y, vx, vy; uint8_t life, max; uint16_t hue; };   // the sleigh's glitter
static Spark sparks[96];
struct Shell { int8_t t; uint8_t x, y, kind, c, c2; };       // a firework: t = steps since launch (below 0: waits)
static Shell shells[4];
static bool heatOn = false;                       // this item has a fire
static uint8_t *heat = nullptr;                  // fire heat map vW x (vH + 1), 0..255
static uint8_t mHead[22], mLen[22], mSpd[22];    // matrix rain: head row in 1/4 rows, trail length, speed
static char mGlyph[22][8];
static int16_t sleighX; static uint8_t sleighWait, sleighBundle;  // sleigh position in 1/16 px, frames to wait off screen
static const char MGLYPHS[] = "0123456789ABCDEFXZ$#@%&*+=<>";

static void starReset(Flake &f) { f.x = (int16_t)rnd(1024) - 512; f.y = (int16_t)rnd(512) - 256; f.bri = 200 + rnd(56); f.spd = 1 + rnd(3); }
// Small walls (vW x vH, xsmall.ino): the same effects, laid out for that size; pictures too big for one P5 have small
// ones of their own (xsmallfx.ino).
static void shellNew(int i, int wait) {
  shells[i] = {(int8_t)-wait, (uint8_t)(vW * 14 / 100 + rnd(vW * 72 / 100)), (uint8_t)(vH / 5 + rnd(vH / 4)), (uint8_t)rnd(3), (uint8_t)rnd(6), (uint8_t)rnd(7)};
}
static void effectInit(const ShowItem &it) {
  rs ^= millis() | 1;
  for (auto &f : flakes) { f.x = random(vW * 16); f.y = random(vH * 16); f.spd = 4 + random(10); f.bri = 90 + random(166); }
  if (it.effect == FX_STARS) for (auto &f : flakes) { starReset(f); f.bri = 30 + rnd(225); }
  if (it.effect == FX_HEARTS) for (auto &f : flakes) f.y = random(vH * 24);
  for (auto &s : sparks) s.life = 0;
  for (int i = 0; i < 4; i++) shellNew(i, i * 15);
  for (int c = 0; c < 22; c++) { mHead[c] = rnd(40); mLen[c] = 3 + rnd(5); mSpd[c] = 1 + rnd(3); for (int r = 0; r < 8; r++) mGlyph[c][r] = MGLYPHS[rnd(sizeof(MGLYPHS) - 1)]; }
  heatOn = it.effect == FX_FIRE;
  sleighX = it.effect == FX_SLEIGH && it.type == 'f' ? -94 * 16 : it.effect == FX_TURKEY ? -36 * 16 : it.effect == FX_BUNNY ? -32 * 16 : it.effect == FX_BABY ? -36 * 16 : -50 * 16;
  sleighWait = 0;
}
static void effectEnd() { free(heat); heat = nullptr; heatOn = false; }
struct FxGuard { ~FxGuard() { effectEnd(); } };    // frees the fire heat map however the item ends

// Fireworks: a rocket climbs and bursts into rays of light that sink and go out: a ball with a second color inside, a wide
// star, or a golden willow that hangs down. Each ray is drawn whole, from its tip back, so a burst is a flower and not a
// ring of dots. Up to four at a time.
static void fxFireworks(uint32_t, bool full) {   // full: over the town (xscenes.ino), with fatter sparks
  static const uint32_t C[] = {0xFF3232, 0x50C8FF, 0xFFC828, 0x50FF78, 0xFF64DC, 0xB478FF, 0xFFFFFF};
  const int UP = 22, LIFE = 48;
  const float big = vH == 32 ? 11 : full ? 23 : 21;
  auto most = [](int x, int y, uint32_t c, float v) {   // the brighter of what is there and this
    if ((unsigned)x >= (unsigned)vW || (unsigned)y >= (unsigned)vH) return;
    uint8_t *q = canvas[y][x];
    for (int i = 0; i < 3; i++) q[i] = std::max<int>(q[i], (c >> (16 - 8 * i) & 255) * v);
  };
  for (auto &s : shells) {
    if (++s.t < 0) continue;
    if (s.t < UP) {
      const float q = 1 - s.t / (float)UP; const int y = vH - lroundf((vH - s.y) * (1 - q * q)), x = s.x + lroundf(1.2f * sinf(s.t * 0.5f) * q);
      for (int k = 0; k < 6; k++) most(x, y + k, k < 2 ? 0xFFF0C0 : 0xFF8228, 1 - k * 0.16f);
      continue;
    }
    const int t = s.t - UP;
    if (t > LIFE) { shellNew(&s - shells, rnd(10)); continue; }
    const bool willow = s.kind == 2, star = s.kind == 1;
    const float dim = std::min(1.f, (LIFE - t) / 18.0f);
    for (int ring = 0; ring < (willow ? 1 : 2); ring++) {
      const int n = ring ? 8 : star ? 20 : 16;
      const float R = big * (ring ? 0.5f : willow ? 0.8f : 1);
      const float out = R * (1 - expf(-(t + 1) * 0.12f)), in = out * std::max(0.f, (t - 6) * (ring ? 0.03f : 0.021f)), sink = t * t * (willow ? 0.011f : 0.0045f) * big / 21;
      const int len = std::max(2, (int)lroundf(out - in));   // it goes out from the middle
      for (int i = 0; i < n; i++) {
        const float a = (i + (ring ? 0.5f : 0)) * 2 * PI / n + s.x, ca = cosf(a), sa = sinf(a), far = star && !ring && i & 1 ? 0.65f : 1;
        if (t > LIFE - 16 && rnd(3) == 0) continue;   // crackles at the end
        for (int k = len; k >= 0; k--) {
          const float r = std::max(0.f, out - k), q = out > 0 ? r / out : 0;   // what is further out hangs lower
          most(lroundf(s.x + ca * r * far), lroundf(s.y + sa * r * far + sink * q * q), k == 0 && t < 30 ? 0xFFFFFF : willow ? 0xFFB43C : C[ring ? s.c2 : s.c], dim * (1 - 0.7f * k / len));
          if (full && !ring && k < 5) most(lroundf(s.x + ca * r * far) + 1, lroundf(s.y + sa * r * far + sink * q * q), willow ? 0xFFB43C : C[s.c], dim * (0.9f - 0.12f * k));
        }
      }
    }
    if (t < 3) for (int y = -3; y <= 3; y++) for (int x = -3; x <= 3; x++) if (x * x + y * y <= 10 - t * 3) most(s.x + x, s.y + y, 0xFFFFFF, 1);
  }
}

// Fire: a few flames wander along the bottom. Heat rises, cools and spreads a little to the sides, and sways with the draft,
// so it stays one smooth tongue instead of noise. Full screen: tall, with sparks; behind a message: low.
static void fxFire(bool behind) {
  if (!heat && heatOn && !wxTight()) heat = (uint8_t *)calloc(vW, vH + 1);   // (the fire starts a few seconds later during an HTTPS download)
  if (!heat) return;
  static uint32_t f = 0; f++;
  const int n = vW / 14 + 1, low = vH == 32 ? 2 : 0;
  uint8_t *src = heat + vH * vW;
  int mid[10], half[10], hot[10];
  for (int i = 0; i < n; i++) {
    mid[i] = 6 + i * 14 + ((int)sin8(f * (1 + i % 3) / 2 + i * 85) - 128) / 25;
    half[i] = 6 + i % 3;
    hot[i] = 183 + ((int)sin8(f * (4 + i % 4) + i * 98) - 128) * 72 / 128;
  }
  for (int x = 0; x < vW; x++) {
    int a = 0;
    for (int i = 0; i < n; i++) { const int d = x - mid[i]; a = std::max(a, hot[i] - hot[i] * d * d / (half[i] * half[i] * 2)); }
    src[x] = a;
  }
  for (int y = 0; y < vH; y++) {
    const uint8_t *b = heat + (y + 1) * vW, *b2 = heat + std::min(vH, y + 2) * vW;
    const int cool = (behind ? 8 : 3) + low * 2 + (y < vH / 3 ? 3 : 0);
    for (int x = 0; x < vW; x++) {
      const int sway = ((int)sin8(y * 11 + f * 5 + x * 2) - 128) / 100, X = std::min(vW - 1, std::max(0, x + sway));
      const int v = (b[X ? X - 1 : 0] + 2 * b[X] + b[X < vW - 1 ? X + 1 : X] + 2 * b2[X]) / 6 - cool - (rnd() & 0x300 ? 0 : 4);
      heat[y * vW + x] = v < 0 ? 0 : v;
    }
  }
  static const uint32_t P[] = {0x000000, 0x380200, 0x960A00, 0xE62800, 0xFF6400, 0xFFA00A, 0xFFDC3C, 0xFFFAC8, 0xFFFAC8};
  uint8_t pal[256][3];
  for (int v = 0; v < 256; v++) { const uint32_t c = mixC(P[v >> 5], P[(v >> 5) + 1], v & 31, 32); pal[v][0] = c >> 16; pal[v][1] = c >> 8; pal[v][2] = c; }
  for (int y = 0; y < vH; y++) for (int x = 0; x < vW; x++) { const int v = heat[y * vW + x]; if (v > 17) memcpy(canvas[y][x], pal[v], 3); }
  if (behind) return;
  for (int i = 0; i < vW / 9; i++) {               // sparks
    const int q = (f * (2 + i % 3) + i * 37) % 150; if (q > 95) continue;
    px((i * 41 + f / 150 * 23) % vW + ((int)sin8(f * 3 + i * 60) - 128) / 30, vH - 12 - q * vH / 128, q < 50 ? 0xFFC850 : q < 75 ? 0xE66414 : 0x78280A);
  }
}

static void fxMatrix(uint32_t frame) {
  const GFXfont *keep = cg.font(); uint8_t ks = cg.size();
  cg.setFont(nullptr); cg.setTextSize(1);
  for (int c = 0; c < 21; c++) {
    if (frame % mSpd[c] == 0) mHead[c]++;
    int head = mHead[c] / 4;
    if (head - mLen[c] > 8) { mHead[c] = 0; mLen[c] = 3 + rnd(6); mSpd[c] = 1 + rnd(3); }
    if (rnd(6) == 0) mGlyph[c][rnd(8)] = MGLYPHS[rnd(sizeof(MGLYPHS) - 1)];
    for (int r = 0; r < 8; r++) {
      int age = head - r;
      if (age < 0 || age > mLen[c]) continue;
      uint8_t v = 255 - age * 200 / (mLen[c] + 1);
      if (age == 0) cg.rgb(0xC8FFC8); else cg.rgb((uint32_t)(v / 6) << 16 | (uint32_t)v << 8 | (v / 5));
      cg.drawChar(c * 6 + 1, r * 8, mGlyph[c][r], 0, 0, 1);
    }
  }
  cg.setFont(keep); cg.setTextSize(ks);
}


// ---------- Sprite effects: sleigh, balloons, fish, rain, holidays ----------
// The pictures are shaded sprites with hard edges drawn by tools/make-fxsprites.mjs (fx_sprites.h, 24-bit color);
// the page preview (web/fxsprites.js + web/app/2-effects.js) uses the same pixels.
static const uint32_t PARTY[7] = {0xFF2030, 0xFFC020, 0x3070FF, 0x30D060, 0xFF50B0, 0xA050FF, 0xFF8020};
static uint32_t mixC(uint32_t a, uint32_t b, int num, int den) {     // a toward b by num/den
  uint32_t o = 0;
  for (int s = 0; s <= 16; s += 8) { int ca = (a >> s) & 255, cb = (b >> s) & 255; o |= (uint32_t)(ca + (cb - ca) * num / den) << s; }
  return o;
}
// Draws sprite id with its top left at x, y. flip = mirror left-right. col = the color of a tint sprite, or of a
// color sprite's glow pixels.
static void fxSpr(int id, int x, int y, bool flip, uint32_t col) {
  const FxSprite &s = FX_SPR[id];
  const uint8_t *ix = s.px;
  int cr = col >> 16 & 255, cgg = col >> 8 & 255, cb = col & 255;
  for (int j = 0; j < s.h; j++) for (int i = 0; i < s.w; i++, ix++) {
    if (!*ix) continue;
    const uint8_t *p = s.pal + (*ix - 1) * 3 - 1;   // p[1..3] = the palette color, as in the old 4-byte layout
    int X = x + (flip ? s.w - 1 - i : i), Y = y + j;
    if ((unsigned)X >= (unsigned)vW || (unsigned)Y >= (unsigned)vH) continue;
    uint8_t *q = canvas[Y][X];
    if (s.tint) {
      int sh = p[1], wt = p[2], r = cr * sh / 255, g = cgg * sh / 255, b = cb * sh / 255;
      q[0] = r + (255 - r) * wt / 255; q[1] = g + (255 - g) * wt / 255; q[2] = b + (255 - b) * wt / 255;
    } else if (p[1] == 255 && p[2] == 0 && p[3] == 255) { q[0] = cr; q[1] = cgg; q[2] = cb; }
    else { q[0] = p[1]; q[1] = p[2]; q[2] = p[3]; }
  }
}
static void fxLine(int x0, int y0, int x1, int y1, uint32_t c) {     // reins
  int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
  for (;;) {
    px(x0, y0, c);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * e;
    if (e2 >= dy) { e += dy; x0 += sx; }
    if (e2 <= dx) { e += dx; y0 += sy; }
  }
}
// Night sky: deep blue fading lighter toward the horizon, with twinkling stars (flakes 0..n-1).
static void fxNightSky(uint32_t frame, int n) {
  for (int y = 0; y < vH; y++) {
    uint32_t c = mixC(0x00020C, 0x0E1434, y < 44 ? y : 44, 44);
    for (int x = 0; x < vW; x++) px(x, y, c);
  }
  for (int i = 0; i < n; i++) {
    Flake &f = flakes[i];
    pxAdd(f.x / 16, f.y / 32, 0xDCE6FF, (sin8(frame * (f.spd / 4 + 1) + i * 41) * f.bri) >> 9);
  }
}

// Santa's sleigh and two reindeer crossing with a glitter trail. Full screen it is a night scene: stars, the moon,
// a snowy town with lit windows (now and then one goes dark), falling snow, and a big sleigh crossing the moon.
static void fxSleigh(uint32_t frame, bool behind) {
  if (!behind) {
    fxNightSky(frame, 24);
    fxSpr(FXS_MOON, 99, 2, false, 0);
    fxSpr(FXS_TOWN, 0, vH - 30, false, 0);
    int nw = sizeof(FX_WINDOWS) / sizeof(FX_WINDOWS[0]);
    for (int k = 0; k < nw; k++) {
      const uint8_t *w = FX_WINDOWS[k];
      bool dark = (frame / 150 + k * 3) % 9 == 0;
      for (int y = 0; y < w[3]; y++) for (int x = 0; x < w[2]; x++)
        px(w[0] + x, vH - 30 + w[1] + y, dark ? 0x241810 : (y == 0 || x == w[2] - 1) ? 0xD88A28 : 0xFFC860);
    }
  }
  // sizes in design units (make-fxsprites.mjs): big sprites are 0.8 px per unit, small ones 0.42
  int team = behind ? 50 : 94;                                    // whole team's width + gap, in px
  if (sleighWait) sleighWait--;
  else if ((sleighX += behind ? 9 : 16) > (vW + 4) * 16) { sleighX = -team * 16; sleighWait = 20 + rnd(60); }
  float k = behind ? 0.42f : 0.8f;
  int x = sleighX / 16, y = (behind ? 1 : 5) + ((int)sin8(frame * 2) - 128) / (behind ? 40 : 26);
  for (int n = 0; !sleighWait && n < 3; n++)                      // glitter from the back of the sleigh
    for (auto &s : sparks)
      if (!s.life) {
        s = {(int16_t)((x + (int)(4 * k)) * 16 + rnd((int)(80 * k))), (int16_t)((y + (int)(14 * k) + rnd((int)(10 * k) + 1)) * 16), (int16_t)-(2 + rnd(8)), (int16_t)((int)rnd(5) - 2), (uint8_t)(14 + rnd(18)), 0, 0};
        s.max = s.life; break;
      }
  for (auto &s : sparks) {
    if (!s.life) continue;
    s.x += s.vx; s.y += s.vy; s.life--;
    pxAdd(s.x / 16, s.y / 16, s.life > s.max - 3 ? 0xFFFFFF : 0xFFD060, 255 * s.life / s.max);
  }
  if (!sleighWait) {
    bool step = (frame / 4) & 1;
    int d1 = x + (int)(50 * k), d2 = x + (int)(83 * k), dy = y - (int)(3 * k);
    int hx = (int)(20.5f * k), hy = (int)(13 * k);                // harness on a deer sprite
    uint32_t rein = 0xC89030;
    fxLine(x + (int)(30.5f * k), y + (int)(15 * k), d1 + hx, dy + step + hy, rein);
    fxLine(d1 + hx, dy + step + hy, d2 + hx, dy + !step + hy, rein);
    fxSpr(behind ? (step ? FXS_DEER0_S : FXS_DEER1_S) : (step ? FXS_DEER0 : FXS_DEER1), d1, dy + step, false, 0);
    fxSpr(behind ? (step ? FXS_DEER1R_S : FXS_DEER0R_S) : (step ? FXS_DEER1R : FXS_DEER0R), d2, dy + !step, false, 0);
    fxSpr(behind ? FXS_SLEIGH_S : FXS_SLEIGH, x, y, false, 0);
  }
  for (int i = 24; !behind && i < 44; i++) {                     // gentle snow in front
    Flake &f = flakes[i];
    f.y += f.spd / 3 + 2;
    if (f.y >= vH * 16) { f.y = 0; f.x = rnd(vW) * 16; }
    pxAdd(f.x / 16 + (((frame + i * 7) / 24) & 1), f.y / 16, 0xFFFFFF, f.bri * 3 / 4);
  }
}

static void fxBalloons(uint32_t frame, bool behind) {
  for (int i = 0; i < (behind ? 6 : 10); i++) {
    Flake &f = flakes[i];
    f.y -= f.spd / 3 + 2;
    if (f.y < -21 * 16) { f.y = vH * 16 + rnd(320); f.x = rnd(vW - 10) * 16; f.bri = rnd(7); }
    int x = f.x / 16 + ((int)sin8(frame * 2 + i * 50) - 128) / 48, y = f.y / 16;
    for (int r = 0; r < 7; r++) px(x + 5 + (((frame / 6 + r + i) & 2) ? 1 : 0), y + 14 + r, 0x8C8C8C);   // string
    fxSpr(FXS_BALLOON, x, y, false, PARTY[f.bri % 7]);
  }
}

// Fish swimming both ways with bubbles, on black (a background for text).
static void fxFish(uint32_t frame, bool behind) {
  for (int i = 16; i < (behind ? 26 : 36); i++) {                // bubbles
    Flake &f = flakes[i];
    f.y -= f.spd / 3 + 3;
    if (f.y < 0) { f.y = vH * 16 + rnd(400); f.x = rnd(vW) * 16; }
    int x = f.x / 16 + (((frame / 8 + i) & 1) ? 1 : 0), y = f.y / 16;
    if (f.spd > 10) { pxAdd(x, y, 0x80B0FF, 150); pxAdd(x + 1, y, 0x80B0FF, 150); pxAdd(x, y + 1, 0x80B0FF, 90); pxAdd(x + 1, y + 1, 0x80B0FF, 90); }
    else pxAdd(x, y, 0xA0C8FF, 170);
  }
  for (int i = 0; i < (behind ? 4 : 7); i++) {                   // fish (bri: bit 7 = swims left, low bits = color)
    Flake &f = flakes[i];
    bool left = f.bri & 128;
    f.x += left ? -(f.spd / 3 + 2) : f.spd / 3 + 2;
    if (f.x < -16 * 16 || f.x > (vW + 4) * 16) {
      f.bri = (rnd(2) ? 128 : 0) | rnd(7); f.spd = 4 + rnd(10);
      f.x = (f.bri & 128) ? (vW + 2) * 16 : -16 * 16; f.y = (2 + rnd(vH - 12)) * 16;
    }
    int y = f.y / 16 + ((int)sin8(frame * 3 + i * 70) - 128) / 64;
    fxSpr(FXS_FISH, f.x / 16, y, left, PARTY[(f.bri & 7) % 7]);
  }
}

static void fxRain(uint32_t frame, bool behind) {
  for (int i = 0; i < (behind ? 28 : 48); i++) {
    Flake &f = flakes[i];
    f.y += f.spd * 2 + 14; f.x -= 3;
    if (f.y >= vH * 16) {
      if (!behind) { pxAdd(f.x / 16 - 1, vH - 1, 0x8CAAFF, 140); pxAdd(f.x / 16 + 1, vH - 1, 0x8CAAFF, 140); }   // splash
      f.y = -(int)rnd(64); f.x = rnd(vW + 16) * 16;
    }
    int x = f.x / 16, y = f.y / 16;
    uint8_t v = behind ? f.bri * 3 / 4 : f.bri;
    pxAdd(x, y, 0x8CAAFF, v); pxAdd(x, y - 1, 0x8CAAFF, v / 2); pxAdd(x, y - 2, 0x8CAAFF, v / 4);
  }
}

// Christmas lights. Full screen: strings of big bulbs hang across it in swags, over gentle snow, and change pattern every
// ~6 s (twinkle, chase, alternate). Behind a message: a wire around the edge with small bulbs that twinkle. No glow around
// a bulb: on LEDs that reads as a smudge.
static const uint32_t BULB[4] = {0xFF1020, 0xFFB020, 0x20E040, 0x2050FF};
static int bulbGlow(int i, uint32_t frame, int mode) {           // 0..255
  return mode == 0 ? 70 + (sin8(frame * 3 + i * 53) * 185 >> 8) : mode == 1 ? ((i + frame / 8) % 3 == 0 ? 255 : 40) : (int)(i & 1) == (int)((frame / 20) & 1) ? 255 : 40;
}
// A bulb whose socket starts at x, y (its middle LED). dir: which way it hangs, 0 down, 1 up, 2 right, 3 left.
static void fxBulb(int x, int y, uint32_t col, int v, int dir, bool big) {
  static const char *const BIG = "..k.."".kkk."".###.""w###_""w###_""####_""####_"".##_.""..#..", *const TINY = ".k.""w##""###"".#.";
  const char *a = big ? BIG : TINY; const int w = big ? 5 : 3;
  const uint32_t lit = mixC(0, col, 40 + v * 215 / 255, 255), hi = mixC(lit, 0xFFFFFF, v * 3 / 4, 255);
  for (int i = 0; a[i]; i++) {
    if (a[i] == '.') continue;
    const int s = i % w - w / 2, d = i / w;                      // sideways, and away from the wire
    px(x + (dir == 2 ? d : dir == 3 ? -d : s), y + (dir == 0 ? d : dir == 1 ? -d : s), a[i] == 'k' ? 0x1E8232 : a[i] == 'w' ? hi : a[i] == '_' ? mixC(0, lit, 5, 8) : lit);
  }
}
static void fxLights(uint32_t frame, bool behind) {
  int n = 0;
  if (behind) {
    for (int x = 0; x < vW; x++) { px(x, 0, 0x0F5A23); px(x, vH - 1, 0x0F5A23); }
    for (int y = 0; y < vH; y++) { px(0, y, 0x0F5A23); px(vW - 1, y, 0x0F5A23); }
    const int nx = vW / 8, ny = vH / 8 - 2;                      // bulbs across and down: 16 and 6
    for (int i = 0; i < nx; i++, n++) fxBulb(4 + i * 8, 1, BULB[n % 4], bulbGlow(n, frame, 0), 0, false);
    for (int i = 0; i < ny; i++, n++) fxBulb(vW - 2, 11 + i * 8, BULB[n % 4], bulbGlow(n, frame, 0), 3, false);
    for (int i = nx - 1; i >= 0; i--, n++) fxBulb(3 + i * 8, vH - 2, BULB[n % 4], bulbGlow(n, frame, 0), 1, false);
    for (int i = ny - 1; i >= 0; i--, n++) fxBulb(1, 11 + i * 8, BULB[n % 4], bulbGlow(n, frame, 0), 2, false);
    return;
  }
  for (int i = 0; i < (smOn() ? 14 : 30); i++) {                 // snow behind the strings
    Flake &f = flakes[i];
    f.y += f.spd / 2 + 1;
    if (f.y >= vH * 16) { f.y = 0; f.x = rnd(vW) * 16; }
    pxAdd(f.x / 16, f.y / 16, 0xFFFFFF, f.bri * 2 / 3);
  }
  const int mode = (frame / 200) % 3, rows = vH == 32 ? 2 : 3, gap = vH == 32 ? 16 : 21;
  for (int r = 0; r < rows; r++) {
    auto wire = [&](int x) { const int u = (x + r * 21) % 42; return r * gap + (vH == 32 ? 0 : 1) + u * (42 - u) * (vH == 32 ? 4 : 7) / 441 + (int)(sin8(frame * 2 + r * 70) >> 7); };
    for (int x = 0; x < vW; x++) { px(x, wire(x), 0x148232); if (x & 1) px(x, wire(x) + 1, 0x0A461A); }
    for (int x = 5 + (r & 1) * 5; x < vW; x += 13, n++) fxBulb(x, wire(x) + 1, BULB[(n + r) % 4], bulbGlow(n, frame, mode), 0, true);
  }
}

// ---------- Holiday effects: turkey, bunny, bats, shamrocks, flag ----------
static const uint32_t LEAF[4] = {0xE04010, 0xFF9020, 0xF0C030, 0x9A4A18};
static const uint32_t PASTEL[5] = {0xFF90C0, 0xB090FF, 0x80E8A0, 0xFFE070, 0x80C0FF};
static const uint32_t GREENS[3] = {0x20C040, 0x40E060, 0x109030};

// Autumn leaves tumbling down; full screen a turkey struts across the leaf-covered ground.
static void fxTurkey(uint32_t frame, bool behind) {
  for (int i = 0; i < (behind ? 14 : 30); i++) {
    Flake &f = flakes[i];
    f.y += f.spd / 4 + 1;
    if (f.y >= vH * 16) { f.y = -32; f.x = rnd(vW) * 16; }
    int x = f.x / 16 + ((int)sin8(frame * 2 + i * 37) - 128) / 36, y = f.y / 16;
    uint32_t c = LEAF[i & 3];
    px(x, y, c);
    if ((frame / 8 + i) & 1) px(x + 1, y, c); else px(x, y + 1, c);
    if (f.spd > 10) px(x + 1, y + 1, c);
  }
  if (behind) return;
  for (int x = 0; x < vW; x++) { px(x, vH - 1, 0x4A2810); px(x, vH - 2, mixC(LEAF[(x * 7 + x / 3) & 3], 0, 1, 2)); }   // leafy ground
  if (sleighWait) { sleighWait--; return; }
  if ((sleighX += 9) > (vW + 2) * 16) { sleighX = -36 * 16; sleighWait = 40 + rnd(60); return; }
  bool step = (frame / 6) & 1;
  fxSpr(step ? FXS_TURKEY1 : FXS_TURKEY0, sleighX / 16, vH - 2 - 34 + 1 - step, false, 0);
}

// Easter: a bunny hops across the grass past painted eggs; behind a message, eggs float up.
static void fxBunny(uint32_t frame, bool behind) {
  if (behind) {
    for (int i = 0; i < 7; i++) {
      Flake &f = flakes[i];
      f.y -= f.spd / 4 + 1;
      if (f.y < -11 * 16) { f.y = vH * 16 + rnd(320); f.x = rnd(vW - 8) * 16; }
      fxSpr(FXS_EGG, f.x / 16 + ((int)sin8(frame * 2 + i * 50) - 128) / 60, f.y / 16, false, PASTEL[i % 5]);
    }
    return;
  }
  for (int i = 0; i < 16; i++) { Flake &f = flakes[i]; pxAdd(f.x / 16, f.y / 32, 0xFFFFFF, (sin8(frame * 2 + i * 41) * f.bri) >> 10); }   // faint stars
  for (int x = 0; x < vW; x++) {                                  // grass with blades and a few flowers
    for (int y = vH - 3; y < vH; y++) px(x, y, y == vH - 3 ? 0x28922F : 0x1E7A28);
    int k = (x * 37) % 11;
    if (k < 4) px(x, vH - 4, 0x30B040);
    if (k == 0 && (x & 1)) px(x, vH - 5, 0x30B040);
    if (x % 19 == 7) px(x, vH - 5, x % 38 == 7 ? 0xFF8CB4 : 0xFFE040);
  }
  static const uint8_t EGG_X[5] = {8, 32, 60, 86, 112};
  static const uint8_t EGG_S[3] = {4, 28, 52};                   // two stacked P5
  for (int e = 0; e < (smOn() ? 3 : 5); e++) fxSpr(FXS_EGG, smOn() ? EGG_S[e] : EGG_X[e], vH - 11, false, PASTEL[e]);
  if (sleighWait) { sleighWait--; return; }
  int ph = frame % 30, hop = 0;
  if (ph < 20) { hop = ((int)sin8(ph * 128 / 20) - 128) * 14 / 127; sleighX += 28; }   // in the air: moving
  if (sleighX > (vW + 2) * 16) { sleighX = -32 * 16; sleighWait = 30 + rnd(50); return; }
  fxSpr(hop > 3 ? FXS_BUNNY1 : FXS_BUNNY0, sleighX / 16, vH - 3 - 26 - hop, false, 0);
}

// Halloween: bats flapping across; full screen with an orange moon and two flickering jack-o-lanterns.
static void fxBats(uint32_t frame, bool behind) {
  if (!behind) {
    for (int i = 0; i < 16; i++) { Flake &f = flakes[i]; pxAdd(f.x / 16, f.y / 32, 0xFFFFFF, (sin8(frame * 2 + i * 41) * f.bri) >> 10); }
    fxSpr(FXS_MOON_O, smOn() ? 42 : 98, 3, false, 0);
    uint32_t glow = mixC(0xFFE040, 0xFF8000, sin8(frame * 5) / 2 + rnd(40), 255);
    fxSpr(FXS_PUMPKIN, smOn() ? 3 : 8, vH - 14, false, glow);
    fxSpr(FXS_PUMPKIN, smOn() ? 45 : 102, vH - 14, true, mixC(glow, 0xFF8000, 1, 3));
  }
  for (int i = 0; i < (smOn() ? 3 : behind ? 4 : 6); i++) {
    Flake &f = flakes[40 + i];                                   // bri bit 7: flies left
    bool left = f.bri & 128;
    f.x += left ? -(f.spd / 3 + 4) : f.spd / 3 + 4;
    if (f.x < -22 * 16 || f.x > (vW + 3) * 16) {
      f.bri = rnd(2) ? 128 : 0; f.spd = 4 + rnd(10);
      f.x = (f.bri & 128) ? (vW + 2) * 16 : -21 * 16; f.y = (2 + rnd(behind ? 20 : 34)) * 16;
    }
    int y = f.y / 16 + ((int)sin8(frame * 4 + i * 60) - 128) / 32;
    fxSpr(((frame / 5 + i) & 1) ? FXS_BAT0 : FXS_BAT1, f.x / 16, y, false, 0);
  }
}

// St Patrick's: shamrocks drifting down, big and small, with gold twinkles (full screen).
static void fxShamrocks(uint32_t frame, bool behind) {
  for (int i = 0; i < (smOn() ? 9 : behind ? 10 : 18); i++) {
    Flake &f = flakes[i];
    f.y += f.spd / 4 + 1;
    if (f.y >= vH * 16) { f.y = -14 * 16; f.x = rnd(vW) * 16; }
    int x = f.x / 16 + ((int)sin8(frame * 3 + i * 40) - 128) / 40, y = f.y / 16;
    fxSpr(f.spd > 8 ? FXS_CLOVER : FXS_CLOVER_S, x, y, false, GREENS[i % 3]);
  }
  for (int i = 30; !behind && i < 42; i++) {
    Flake &f = flakes[i];
    int ph = (frame * 2 + i * 23) % 80;
    if (ph == 0) { f.x = rnd(vW) * 16; f.y = rnd(vH) * 16; }
    int v = ph < 20 ? ph * 12 : ph < 40 ? (40 - ph) * 12 : 0, x = f.x / 16, y = f.y / 16;
    pxAdd(x, y, 0xFFC830, v);
    if (v > 150) { pxAdd(x + 1, y, 0xFFC830, v / 3); pxAdd(x - 1, y, 0xFFC830, v / 3); pxAdd(x, y + 1, 0xFFC830, v / 3); pxAdd(x, y - 1, 0xFFC830, v / 3); }
  }
}

// The US flag waving on a pole (behind a message: dimmed to a quarter so the words read).
static void fxFlag(uint32_t frame, bool behind) {
  const int top = 6, x0 = 3;
  if (!behind) {
    for (int y = top - 2; y < vH; y++) { px(0, y, 0x909090); px(1, y, 0x6A6A6A); }
    for (int y = top - 4; y < top - 2; y++) { px(0, y, 0xFFC830); px(1, y, 0xFFC830); }
  }
  for (int x = x0; x < vW; x++) {
    int a = x * 4 - (int)frame * 5, fx = x - x0;
    int dy = ((int)sin8(a) - 128) * 3 * fx / (127 * (vW - x0));
    int k = 200 + ((int)sin8(a + 64) - 128) * 55 / 127;          // crests lighter, troughs darker
    if (behind) k /= 4;
    static const uint32_t CLOTH[4] = {0xE8E8E8, 0xD01020, 0x1838A0, 0xFFFFFF};   // white, red, blue, a star
    uint32_t shade[4];                                           // the same in the light of this column
    for (int i = 0; i < 4; i++) shade[i] = mixC(CLOTH[i], 0, 255 - k, 255);
    for (int y = 0; y < 52; y++) {
      int c = (y / 4) & 1 ? 0 : 1;                               // 13 stripes of 4 px
      if (fx < 52 && y < 28) {                                   // blue field: 9 rows of 6 and 5 stars
        c = 2;
        int r = y - 2, odd = (r / 3) & 1, sx = fx - (odd ? 8 : 4);
        if (r >= 0 && r <= 24 && r % 3 == 0 && sx >= 0 && sx % 8 == 0 && sx <= 40 - odd * 8) c = 3;
      }
      px(x, top + y + dy, shade[c]);
    }
  }
}

// Baby on the way: pastel footprints, rattles and little hearts drifting up, and a stork flying across with the bundle
// (small along the top behind words, like the sleigh), its cloth a different pastel each trip.
static const uint32_t BABYC[4] = {0xFF8CC0, 0x7CC0FF, 0xFFD870, 0x8CE8A8};   // pink, blue, yellow, mint
static void fxBaby(uint32_t frame, bool behind) {
  for (int i = 0; i < (smOn() ? (behind ? 5 : 7) : behind ? 8 : 14); i++) {
    Flake &f = flakes[i];
    f.y -= f.spd / 4 + 1;
    if (f.y < -14 * 16) { f.y = vH * 16 + rnd(320); f.x = rnd(vW - 12) * 16; }
    int x = f.x / 16 + ((int)sin8(frame * 2 + i * 45) - 128) / 50, y = f.y / 16, k = i % 3;
    fxSpr(k == 2 ? FXS_HEART_S : i / 3 % 2 ? (k ? FXS_BOTTLE : FXS_TEDDY) : (k ? FXS_PACIFIER : FXS_BOTTLE), x, y, false, BABYC[(i / 3 + k) & 3]);
  }
  if (sleighWait) { sleighWait--; return; }
  if ((sleighX += behind ? 10 : 12) > (vW + 2) * 16) { sleighX = -36 * 16; sleighWait = 30 + rnd(50); sleighBundle++; return; }
  int y = (behind ? 1 : 12) + ((int)sin8(frame * 4) - 128) / 40;
  bool up = (frame / 6) & 1;
  fxSpr(behind ? (up ? FXS_STORK0_S : FXS_STORK1_S) : (up ? FXS_STORK0 : FXS_STORK1), sleighX / 16, y, false, BABYC[sleighBundle & 3]);
}

static void paintBackground(const ShowItem &it, uint32_t frame) {
  uint8_t br = it.bg >> 16, bgg = it.bg >> 8, bb = it.bg;
  bool behind = it.type != 'f';                  // something is drawn on top: keep busy effects calmer
  for (int x = 0; x < vW; x++) { canvas[0][x][0] = br; canvas[0][x][1] = bgg; canvas[0][x][2] = bb; }
  for (int y = 1; y < vH; y++) memcpy(canvas[y], canvas[0], vW * 3);
  textEdge = smOn() && behind && (it.effect || it.bg);
  if (smOn() && smEffect(it.effect, frame, behind)) return;
  if (!smOn() && !behind && scScene(it.effect, frame, it.look == FV_ALONE)) return;   // a whole scene (xscenes.ino)
  switch (it.effect) {
    case FX_SNOW:
    case FX_SNOWGLOBE:                           // WF2 and behind text: plain snow (the globe itself is Waveshare + full screen)
      for (auto &f : flakes) {
        f.y += f.spd; f.x = (f.x + (((frame + f.spd) % 16 < 8) ? 1 : -1) + vW * 16) % (vW * 16);
        if (f.y >= vH * 16) { f.y = 0; f.x = random(vW * 16); }
        int x = (f.x / 16 + vW) % vW, y = f.y / 16;
        canvas[y][x][0] = canvas[y][x][1] = canvas[y][x][2] = f.bri;
        if (!behind && f.spd > 10) { pxAdd(x + 1, y, 0xFFFFFF, f.bri / 2); pxAdd(x, y + 1, 0xFFFFFF, f.bri / 2); }   // big near flakes
      }
      break;
    case FX_SPARKLE:
      for (int i = 0; i < 48; i++) {
        Flake &f = flakes[i];
        int phase = (frame * f.spd / 4 + i * 37) % 64;                 // twinkle up and down
        uint8_t v = phase < 32 ? phase * 8 : (63 - phase) * 8;
        if (phase == 63) { f.x = random(vW * 16); f.y = random(vH * 16); }
        pxAdd(f.x / 16, f.y / 16, hsv((i * 200) % 1536), v);
      }
      break;
    case FX_HEARTS:                              // hearts floating up, big and small
      for (int i = 0; i < (behind ? 10 : 18); i++) {
        Flake &f = flakes[i];
        f.y -= f.spd / 2 + 1;
        if (f.y < -9 * 16) { f.y = vH * 16 + random(64); f.x = random(vW * 16); }
        int x = f.x / 16 + (sin8(frame * 3 + i * 40) - 128) / 40, y = f.y / 16;
        uint32_t c = (255UL << 16) | ((uint32_t)(30 + i * 37 % 90) << 8) | (90 + i * 53 % 120);
        fxSpr(f.spd > 8 ? FXS_HEART : FXS_HEART_S, x, y, false, c);
      }
      break;
    case FX_CONFETTI:
      for (int i = 0; i < 48; i++) {
        Flake &f = flakes[i];
        f.y += f.spd / 2 + 2;
        if (f.y >= vH * 16) { f.y = -16; f.x = random(vW * 16); }
        int x = f.x / 16 + (sin8(frame * 4 + i * 23) - 128) / 50, y = f.y / 16;
        uint32_t c = hsv(i * 97 % 1536);
        int o = (frame / 4 + i) % 3;
        px(x, y, c);
        if (o == 0) px(x + 1, y, c); else if (o == 1) px(x, y + 1, c);
      }
      break;
    case FX_FIREWORKS: fxFireworks(frame, false); break;
    case FX_STARS:                               // flying through space
      for (auto &f : flakes) {
        int z0 = f.bri;
        f.bri = z0 > f.spd * 2 ? z0 - f.spd * 2 : 0;
        if (f.bri < 8) { starReset(f); continue; }
        int x = vW / 2 + f.x * 16 / f.bri, y = vH / 2 + f.y * 16 / f.bri;
        int x0 = vW / 2 + f.x * 16 / z0, y0 = vH / 2 + f.y * 16 / z0;
        if ((unsigned)x >= (unsigned)vW || (unsigned)y >= (unsigned)vH) { starReset(f); continue; }
        uint8_t v = 255 - f.bri;
        pxAdd(x, y, 0xDCE6FF, v);
        if (x0 != x || y0 != y) pxAdd(x0, y0, 0xDCE6FF, v / 3);
      }
      break;
    case FX_FIRE: fxFire(behind); break;
    case FX_MATRIX:
      fxMatrix(frame);
      if (smOn() && behind) for (int y = 0; y < vH; y++) for (int x = 0; x < vW; x++) for (int k = 0; k < 3; k++) canvas[y][x][k] /= 2;   // calmer: the words take most of the screen
      break;
    case FX_SLEIGH: fxSleigh(frame, behind); break;
    case FX_BALLOONS: fxBalloons(frame, behind); break;
    case FX_FISH: fxFish(frame, behind); break;
    case FX_RAIN: fxRain(frame, behind); break;
    case FX_LIGHTS: fxLights(frame, behind); break;
    case FX_TURKEY: fxTurkey(frame, behind); break;
    case FX_BUNNY: fxBunny(frame, behind); break;
    case FX_BATS: fxBats(frame, behind); break;
    case FX_SHAMROCKS: fxShamrocks(frame, behind); break;
    case FX_FLAG: fxFlag(frame, behind); break;
    case FX_BABY: fxBaby(frame, behind); break;
  }
}

#if HAS_SENSORS
// ---------- Snow globe (HAS_SENSORS: the motion sensor shakes it) ----------
// The scene (night sky, moon, cottage, snowman, pines, glass dome, wooden base) is painted once into a 24 KB picture;
// each frame copies it and moves ~200 flakes on top. A shake (sensors.ino imuAgit) lifts the resting flakes and
// stirs them; they drift down, pile up on the snow and settle after ~8 s. A JS copy of this is web/app/2-snowglobe.js.
struct GFlake { float x, y, vx, vy, fs; uint8_t bri; bool big, rest; };
static const int GN = 200, G_CY = 41;
static const float G_RX = 61.0f, G_RY = 40.5f;
static uint8_t *gbg = nullptr;
static int16_t gL[H], gR[H], gTop[W];
static uint8_t gph[W];
static GFlake gfl[GN];
static int gHouseBy = 0;
static int gGround(int x) { return (int)(45 + 2.0f * sinf(x * 0.055f + 0.6f) + 1.4f * sinf(x * 0.16f + 2.1f)); }
static int gBack(int x) { return (int)(40 + 3 * sinf(x * 0.04f + 2.3f) + 1.5f * sinf(x * 0.11f)); }
static inline bool gIn(int x, int y) { return y >= 0 && y < H && x >= gL[y] && x <= gR[y]; }
static inline uint8_t gB(float v) { return v < 0 ? 0 : v > 255 ? 255 : (uint8_t)v; }
static inline void gSet(int x, int y, float r, float g, float b) {
  if ((unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H) return;
  uint8_t *p = gbg + (y * W + x) * 3; p[0] = gB(r); p[1] = gB(g); p[2] = gB(b);
}
static inline void gAdd(int x, int y, float r, float g, float b, float v) {
  if ((unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H) return;
  uint8_t *p = gbg + (y * W + x) * 3; p[0] = gB(p[0] + r * v / 255); p[1] = gB(p[1] + g * v / 255); p[2] = gB(p[2] + b * v / 255);
}
static void gFill(int x0, int x1, int y, float r, float g, float b) { for (int x = x0; x <= x1; x++) if (gIn(x, y)) gSet(x, y, r, g, b); }
static void gTree(int cx, int by, int h) {
  for (int k = 0; k < 4; k++) gSet(cx + (k & 1), by - (k >> 1), 84, 50, 30);
  for (int k = 0; k < 3; k++) {
    int yt = by - 1 - h + (int)(k * h * 0.27f), th = (int)(h * 0.42f); float wk = h * 0.15f * (k + 1.5f);
    for (int r = 0; r < th; r++) {
      int hw = (int)((r + 1) / (float)th * wk), y = yt + r;
      for (int x = cx - hw; x <= cx + 1 + hw; x++) { if (!gIn(x, y)) continue; bool lit = x > cx; gSet(x, y, lit ? 26 : 12, lit ? 104 : 60, lit ? 62 : 40); }
      if (r < 2) gFill(cx - hw, cx + 1 + hw, y, 236, 245, 255);
      else if (r == th - 1) for (int x = cx - hw; x <= cx + 1 + hw; x += 3) if (gIn(x, y)) gSet(x, y, 236, 245, 255);
    }
  }
}
static void gHouse(int x0, int by) {
  for (int y = by - 10; y < by; y++) { if (y & 1) gFill(x0, x0 + 23, y, 150, 88, 52); else gFill(x0, x0 + 23, y, 128, 72, 42); }
  for (int r = 0; r < 9; r++) {
    int hw = 3 + (int)(12 * (r + 1) / 9), y = by - 19 + r;
    if (r == 8) gFill(x0 + 12 - hw, x0 + 11 + hw, y, 70, 44, 40); else { gFill(x0 + 12 - hw, x0 + 11 + hw, y, 238, 245, 255); gFill(x0 + 12 - hw, x0 + 13 - hw, y, 196, 212, 240); }
  }
  for (int x = x0 - 2; x <= x0 + 25; x += 3) gSet(x, by - 10, 236, 245, 255);
  for (int y = by - 17; y < by - 11; y++) gFill(x0 + 17, x0 + 19, y, 122, 62, 48);
  gFill(x0 + 16, x0 + 20, by - 18, 240, 246, 255);
  for (int wi = 0; wi < 2; wi++) {
    int wx = x0 + (wi ? 16 : 3);
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) { bool fr = x == 1 || y == 1; gSet(wx + x, by - 8 + y, fr ? 120 : 255, fr ? 70 : 208, fr ? 30 : 100); }
    for (int dy = -6; dy <= 6; dy++) for (int dx = -7; dx <= 7; dx++) { float d = sqrtf(dx * dx + dy * dy); if (d < 7 && gIn(wx + 2 + dx, by - 6 + dy)) gAdd(wx + 2 + dx, by - 6 + dy, 255, 150, 40, 70 * (1 - d / 7) * (1 - d / 7)); }
    for (int dy = 0; dy < 5; dy++) for (int dx = -2; dx <= 5; dx++) gAdd(wx + dx, by + dy, 255, 170, 60, std::max(0.0f, 55 - dy * 11 - fabsf(dx - 1.5f) * 6));
  }
  for (int y = by - 6; y < by; y++) gFill(x0 + 10, x0 + 12, y, 86, 48, 30);
  gSet(x0 + 12, by - 3, 230, 190, 80);
}
static void gBall(int bx, int by, float r) {
  int n = (int)r + 1;
  for (int dy = -n; dy <= n; dy++) for (int dx = -n; dx <= n; dx++) if (sqrtf(dx * dx + dy * dy) <= r) { float s = (dx < -r * 0.3f || dy > r * 0.5f) ? 0.78f : 1.0f; gSet(bx + dx, by + dy, 246 * s, 250 * s, 255 * s); }
}
static void gSnowman(int cx, int by) {
  gBall(cx, by - 4, 4.5f); gBall(cx, by - 10, 3.4f); gBall(cx, by - 15, 2.6f);
  gSet(cx - 1, by - 16, 20, 20, 30); gSet(cx + 1, by - 16, 20, 20, 30); gSet(cx + 1, by - 15, 255, 130, 20); gSet(cx + 2, by - 15, 255, 130, 20);
  for (int x = cx - 3; x <= cx + 3; x++) gSet(x, by - 12, 220, 30, 40);
  gSet(cx + 2, by - 11, 220, 30, 40); gSet(cx + 2, by - 10, 220, 30, 40);
  for (int x = cx - 2; x <= cx + 2; x++) gSet(x, by - 18, 24, 24, 32);
  for (int x = cx - 1; x <= cx + 1; x++) { gSet(x, by - 19, 24, 24, 32); gSet(x, by - 20, 24, 24, 32); }
  gSet(cx, by - 10, 20, 20, 30); gSet(cx, by - 8, 20, 20, 30);
  for (int i = 1; i <= 4; i++) { gSet(cx - 3 - i, by - 10 - i, 96, 60, 30); gSet(cx + 3 + i, by - 10 - i, 96, 60, 30); }
}
static bool gScene() {                       // paint the globe into gbg; false if there is no memory for it
  if (!gbg) gbg = (uint8_t *)heap_caps_malloc(W * H * 3, MALLOC_CAP_SPIRAM);
  if (!gbg) gbg = (uint8_t *)malloc(W * H * 3);
  if (!gbg) return false;
  memset(gbg, 0, W * H * 3);
  for (int y = 0; y < H; y++) {
    float hw = -1;
    if (y <= G_CY) { float dy = (y + 0.5f - G_CY) / G_RY; hw = G_RX * sqrtf(1 - dy * dy); } else if (y <= 52) hw = G_RX;
    gL[y] = hw < 0 ? 1 : (int)ceilf(64 - hw); gR[y] = hw < 0 ? 0 : (int)floorf(64 + hw) - 1;
  }
  for (int x = 0; x < W; x++) { gTop[x] = 99; for (int y = 0; y <= 52; y++) if (x >= gL[y] && x <= gR[y]) { gTop[x] = y; break; } }
  uint32_t seed = 12345;
  auto lcg = [&](int n) { seed = (seed * 1103515245u + 12345u) & 0x7fffffffu; return (int)((seed >> 8) % n); };
  for (int y = 0; y <= 52; y++) for (int x = gL[y]; x <= gR[y]; x++) {            // night sky
    float t = powf(std::min(1.0f, y / 46.0f), 1.4f);
    gSet(x, y, 8 + 50 * t, 12 + 64 * t, 44 + 80 * t);
  }
  for (int i = 0; i < 38; i++) {
    int x = lcg(W), y = lcg(34), v = 110 + lcg(146);
    if (!gIn(x, y)) continue;
    gAdd(x, y, 220, 230, 255, v);
    if (i < 4) { gAdd(x - 1, y, 200, 220, 255, v / 3.0f); gAdd(x + 1, y, 200, 220, 255, v / 3.0f); gAdd(x, y - 1, 200, 220, 255, v / 3.0f); gAdd(x, y + 1, 200, 220, 255, v / 3.0f); }
  }
  for (int dy = -12; dy <= 12; dy++) for (int dx = -12; dx <= 12; dx++) {          // moon
    float d = sqrtf(dx * dx + dy * dy); int x = 92 + dx, y = 14 + dy;
    if (!gIn(x, y)) continue;
    if (d <= 4.6f) {
      float k = dx + dy > 3 ? 0.9f : 1.0f;
      if (hypotf(dx + 1.4f, dy + 1.2f) < 1.2f || hypotf(dx - 1.6f, dy - 1.4f) < 1.0f) k *= 0.88f;
      gSet(x, y, 252 * k, 248 * k, 226 * k);
    } else if (d < 12) gAdd(x, y, 90, 120, 190, 120 * (1 - d / 12) * (1 - d / 12));
  }
  for (int x = 0; x < W; x++) for (int y = gBack(x); y <= 52; y++) if (gIn(x, y)) { float t = std::min(1.0f, (y - gBack(x)) / 8.0f); gSet(x, y, 122 - 14 * t, 144 - 14 * t, 200 - 10 * t); }   // far hill
  for (int x = 0; x < W; x++) for (int y = gGround(x); y <= 52; y++) if (gIn(x, y)) {                                                   // snow in front
    float t = (y - gGround(x)) / 9.0f; gSet(x, y, 232 - 82 * t, 240 - 70 * t, 255 - 33 * t);
    if (lcg(22) == 0) gSet(x, y, 255, 255, 255);
  }
  gHouseBy = gGround(34) + 3;
  gTree(10, gGround(10) + 2, 11); gHouse(22, gHouseBy); gTree(56, gGround(56) + 2, 9);
  gSnowman(70, gGround(70) + 1); gTree(88, gGround(88) + 3, 22); gTree(101, gGround(101) + 3, 17); gTree(112, gGround(112) + 3, 12);
  for (int y = 0; y <= 52; y++) for (int x = gL[y]; x <= gR[y]; x++) {            // glass: darker, bluer rim, shadow at the foot
    float xr = (x + 0.5f - 64) / G_RX, yr = y <= G_CY ? (y + 0.5f - G_CY) / G_RY : 0, r2 = xr * xr + yr * yr;
    uint8_t *p = gbg + (y * W + x) * 3;
    float k = r2 > 0.8f ? std::min(1.0f, (r2 - 0.8f) / 0.2f) * 0.6f : 0; if (y >= 50) k = std::max(k, (y - 49) * 0.12f);
    p[0] = gB(p[0] + (16 - p[0]) * k); p[1] = gB(p[1] + (30 - p[1]) * k); p[2] = gB(p[2] + (64 - p[2]) * k);
    if ((r2 > 0.93f && y <= G_CY) || ((x == gL[y] || x == gR[y]) && y > G_CY)) gAdd(x, y, 60, 100, 170, 120);
  }
  const float RAD = 3.14159265f / 180;
  for (float a = 195; a <= 258; a += 1.5f) for (float f : {0.84f, 0.865f}) gAdd((int)(64 + f * G_RX * cosf(a * RAD)), (int)(G_CY + f * G_RY * sinf(a * RAD)), 255, 255, 255, 75 - fabsf(a - 226) * 0.9f);
  for (int a = 20; a <= 48; a += 2) gAdd((int)(64 + 0.86f * G_RX * cosf(a * RAD)), (int)(G_CY + 0.86f * G_RY * sinf(a * RAD)), 200, 225, 255, 45);
  for (int x = 2; x < 126; x++) gSet(x, 53, 205, 160, 66);                         // brass collar
  static const uint8_t WOOD[10][3] = {{196,128,60},{150,92,44},{126,76,36},{120,72,34},{116,68,32},{112,66,30},{108,62,28},{96,56,26},{66,38,18},{40,22,10}};
  for (int y = 54; y < H; y++) for (int x = 0; x < W; x++) {
    float hw = 62 + (y - 54) * 0.2f; if (fabsf(x - 63.5f) > hw) continue;
    float e = fabsf(x - 63.5f) / 64, n = sinf(x * 0.9f + y * 3.1f) * 6 + ((x * 7 + y * 13) & 7), k = 1 - 0.3f * e * e * e; const uint8_t *c = WOOD[y - 54];
    gSet(x, y, (c[0] + n) * k, (c[1] + n * 0.7f) * k, (c[2] + n * 0.4f) * k);
  }
  for (int y = 57; y <= 60; y++) for (int x = 51; x <= 76; x++) { bool e = y == 57 || y == 60 || x == 51 || x == 76; gSet(x, y, e ? 150 : 214, e ? 106 : 170, e ? 34 : 74); }
  for (int x = 53; x <= 74; x++) { if (lcg(3)) gSet(x, 58, 140, 98, 30); if (lcg(3)) gSet(x, 59, 140, 98, 30); }
  return true;
}
static void gReset() {                       // flakes start settled on the snow
  memset(gph, 0, sizeof(gph));
  for (int i = 0; i < GN; i++) {
    GFlake &f = gfl[i]; bool big = i % 7 == 0;
    f.x = rnd(W); f.fs = big ? 0.40f : 0.16f + rnd(16) / 100.0f; f.bri = big ? 255 : 130 + rnd(110); f.big = big;
    f.vx = f.vy = 0; f.rest = true; f.y = gGround((int)f.x) - 1;
  }
}
static inline float gRand() { return rnd(1000) / 1000.0f; }
static void gStep(uint32_t f0, float a) {
  float s = std::min(1.0f, std::max(0.0f, (a - 0.3f) / 2.5f));
  static float turb = 0;
  if (f0 == 0) turb = 0;
  if (a > 0.45f) turb = std::max(turb, std::min(1.6f, 0.35f + 0.6f * a));
  turb *= 0.985f;
  float sway = sinf(f0 * 0.045f);
  for (int i = 0; i < GN; i++) {
    GFlake &f = gfl[i];
    if (f.rest) {
      if (s > 0 && gRand() < s * 0.6f) { f.rest = false; int x = (int)f.x; if (gph[x]) gph[x]--; f.vy = -(0.4f + 1.2f * s) * (0.3f + 0.7f * gRand()); f.vx = (gRand() - 0.5f) * 1.6f * s; }
      continue;
    }
    if (s > 0) { f.vy -= s * 0.35f * gRand(); f.vx += (gRand() - 0.5f) * s * 0.8f; }
    f.vy += (f.fs - f.vy) * 0.05f; f.vx -= f.vx * 0.05f;
    if (turb > 0.02f) { f.vx += turb * (gRand() - 0.5f) * 0.35f; f.vy += turb * (gRand() - 0.5f) * 0.25f; if (turb > 0.4f) f.vy -= (turb - 0.4f) * 0.05f; }
    f.vx += sway * 0.012f * (f.fs + 0.5f);
    f.x += f.vx; f.y += f.vy;
    int yi = std::min(52, std::max(0, (int)f.y));
    if (f.x < gL[yi]) { f.x = gL[yi]; f.vx = fabsf(f.vx) * 0.5f; } else if (f.x > gR[yi] + 0.99f) { f.x = gR[yi] + 0.99f; f.vx = -fabsf(f.vx) * 0.5f; }
    int xi = std::min(W - 1, std::max(0, (int)f.x));
    if (f.y < gTop[xi]) { f.y = gTop[xi]; f.vy = fabsf(f.vy) * 0.4f; }
    int gl = gGround(xi) - 1 - gph[xi] / 3;
    if (f.y >= gl) { f.y = gl; f.rest = true; f.vx = f.vy = 0; if (gph[xi] < 24) gph[xi]++; }
  }
}
static void gDraw(uint32_t f0) {
  memcpy(canvas, gbg, W * H * 3);
  float wv = 24 + 16 * sinf(f0 * 0.11f) + 8 * sinf(f0 * 0.37f);                    // flickering window light, rising smoke
  for (int wx : {25, 38}) for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) if (x != 1 && y != 1) pxAdd(wx + x, gHouseBy - 8 + y, 0xFF9628, (uint8_t)wv);
  for (int k = 0; k < 4; k++) { float t = fmodf(f0 * 0.35f + k * 12, 48); pxAdd((int)(40 + sinf(t * 0.15f + k) * t * 0.1f), (int)(gHouseBy - 19 - t * 0.35f), 0xAAB4CD, (uint8_t)(70 * (1 - t / 48))); }
  for (int i = 0; i < GN; i++) {
    const GFlake &f = gfl[i]; int x = (int)f.x, y = (int)f.y;
    pxAdd(x, y, 0xEBF2FF, f.bri);
    if (f.big) { pxAdd(x + 1, y, 0xEBF2FF, f.bri * 35 / 100); pxAdd(x, y + 1, 0xEBF2FF, f.bri * 35 / 100); }
  }
}
static void playSnowGlobe(const ShowItem &it) {
  if (!gScene()) { Serial.println("Snow globe: no memory"); return; }
  gReset();
  uint32_t total = (it.sec ? it.sec : 20) * 1000UL, start = millis(), f0 = 0, lastChime = 0;
  float intro = 0, prev = 0;
  bool quiet = it.extra == "quiet";
  shownValid = false;
  while (millis() - start < total) {
    uint32_t t0 = millis();
    if (f0 == 15 || (!imuOk && f0 > 15 && f0 % 420 == 0)) intro = 2.2f;           // wakes up by itself; without an IMU it stirs now and then
    intro *= 0.88f;
    float a = imuOk ? std::max(intro, (float)imuAgit) : intro;
    if (imuOk && imuAgit > 1.0f && prev <= 1.0f && !quiet && millis() - lastChime > 2500) { soundTinkle(); lastChime = millis(); }
    prev = imuOk ? imuAgit : 0;
    gStep(f0, a);
    gDraw(f0++);
    pushCanvas();
    if (waitFrame(t0, 30)) break;
  }
  free(gbg); gbg = nullptr;
}
#endif

// ---------- Effect on its own ----------
static void playFx(const ShowItem &it) {
#if HAS_SENSORS
  if (it.effect == FX_SNOWGLOBE) { playSnowGlobe(it); return; }
#endif
  SmallView sv;
  effectInit(it); FxGuard fxg;
  uint32_t total = (it.sec ? it.sec : 10) * 1000UL, start = millis(), frame = 0;
  shownValid = false; drawn = {};
  while (millis() - start < total || wxHold(millis() - start - total)) {
    uint32_t t0 = millis();
    paintBackground(it, frame);
    pushCanvas();
    drawTook(t0);                                  // /api/info drawMs
    if (waitFrame(t0, 30)) return;
    frame = std::max<uint32_t>(frame + 1, (millis() - start) / 30);   // the scenes keep their speed when a picture takes longer
  }
}
