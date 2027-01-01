// ---------- Effects as whole scenes: full screen on one 128x64 picture ----------
// The effects of effects.ino are light patterns to put behind words. Played on their own ("fx" item) these take their
// place: every LED is worked out for each picture from round shapes with a light on them (like skyart.ino), nothing is
// stored. scScene() draws effect fx at step f (30 ms) or returns false: then the old one plays. All of it is a function
// of the step, so there is nothing to set up or to free. Small walls and everything behind words keep the old ones.
// The buddy visits some of them: not with "No buddy", and not where the item says nobuddy (show.txt). The app offers that
// choice for the effects in its SC_VISITS (web/app/9-scenes.js): add a new visit there too.
#if HAS_SCENES
static const float SC_PI = 3.14159265f;             // (PI is a double: slow and long)
static float scHash(int i, int k) { return skHash(i, k, 77) / 255.f; }
static float scWave(float a) { return sin8((int)(a * 40.743665f) & 255) / 127.5f - 1; }   // a quick sine, a in radians
static float scFract(float v) { return v - floorf(v); }
static uint32_t scBlend(uint32_t a, uint32_t b, int f) {   // a toward b, f 0..256: two channels at a time
  const uint32_t rb = a & 0xFF00FF, g = a & 0x00FF00; return ((rb + (((b & 0xFF00FF) - rb) * f >> 8)) & 0xFF00FF) | ((g + (((b & 0x00FF00) - g) * f >> 8)) & 0x00FF00);
}
static void scPal(const uint32_t *c, int n, uint32_t *out) { for (int i = 0; i < 64; i++) out[i] = skRamp(c, n, i / 63.f); }   // a ramp of n tones as 64 colors
static int sc64(float v) { return v <= 0 ? 0 : v >= 1 ? 63 : (int)(v * 63 + 0.5f); }
static uint32_t scAt(int x, int y) { const uint8_t *p = canvas[y][x]; return p[0] << 16 | p[1] << 8 | p[2]; }
static void scMix(int x, int y, uint32_t c, float a) { if ((unsigned)x < (unsigned)W && (unsigned)y < (unsigned)H) px(x, y, scBlend(scAt(x, y), c, a <= 0 ? 0 : a >= 1 ? 256 : (int)(a * 256))); }
static void scSky(const uint32_t *c, int n, int y0, int y1) { for (int y = y0; y < y1; y++) { const uint32_t k = skRamp(c, n, (y - y0) / (y1 - y0 - 1.f)); for (int x = 0; x < W; x++) px(x, y, k); } }
// A round thing with the light from the top left: tones from its shade to its light, and a shine.
static void scBall(float cx, float cy, float rx, float ry, const uint32_t *tone, int n, float shine) {
  for (int y = std::max(0, (int)floorf(cy - ry)); y <= cy + ry && y < H; y++) for (int x = std::max(0, (int)floorf(cx - rx)); x <= cx + rx && x < W; x++) {
    const float u = (x + 0.5f - cx) / rx, v = (y + 0.5f - cy) / ry, d = u * u + v * v; if (d > 1) continue;
    const float z = sqrtf(1 - d), l = -0.45f * u - 0.6f * v + 0.66f * z, s = u + 0.42f, q = v + 0.48f;
    uint32_t c = skRamp(tone, n, 0.12f + 0.9f * l);
    if (shine > 0 && s * s + q * q < shine * shine) c = mix(c, 0xFFFFFF, 0.85f);
    px(x, y, c);
  }
}
static void scTones(uint32_t c, uint32_t *t) { t[0] = mix(0, c, 0.28f); t[1] = mix(0, c, 0.62f); t[2] = c; t[3] = mix(c, 0xFFFFFF, 0.4f); }
static bool scAlone = false;                        // nobody visits the scene being drawn
// The buddy, anywhere.
static void scBuddy(int x, int y, uint32_t f, uint8_t clothes, int eyes, int mouth, bool walk = false, bool air = false) {
  if (scAlone) return;
  HlIn s; s.day = true; s.clothes = clothes; s.outfit = -1; hl.n = f; hl.walk = walk;
  hlBuddy(s, x, y, f % 80 < 4 ? BS_WALK_EYES_BLINK : eyes, mouth, walk, air);
}

// ---- Fish: a reef with sunlight falling through the water ----
static void scFish(float cx, float cy, float len, int dir, const ScFish &k, float t, float deep) {
  const float hgt = len * (k.kind == 1 ? 0.2f : k.kind == 2 ? 0.4f : 0.28f);
  uint32_t tone[4]; scTones(k.a, tone); uint32_t band[4]; scTones(k.b, band);
  const uint32_t sea = 0x0A3C78;
  for (int X = (int)(cx - len * 0.62f) - 1; X <= cx + len * 0.6f; X++) {
    if ((unsigned)X >= (unsigned)W) continue;
    const float u = (X + 0.5f - cx) * dir / (len * 0.5f);              // -1 the tail's end .. 1 its nose
    const float bend = scWave(t * 7 - u * 2.6f) * len * 0.045f * (0.9f - u);   // it swims with its tail
    const float b = (u + 0.42f) / 1.42f;                                // 0 where the tail begins
    const float h = b >= 0 && u <= 1 ? hgt * powf(std::max(0.f, sinf(SC_PI * powf(b, 0.72f))), 0.62f) : -1;
    const float tl = u < -0.36f && u > -1.02f ? hgt * (0.14f + (-0.36f - u) * 1.05f) : -1;   // the tail fin
    const float fin = u > -0.3f && u < 0.42f ? h + hgt * (k.kind == 2 ? 0.6f : 0.42f) * (0.42f - u) / 0.72f * (0.9f + 0.1f * scWave(t * 9 + u * 9)) : -1;
    for (int Y = (int)(cy - hgt * 1.9f) - 1; Y <= cy + hgt * 1.7f + 1; Y++) {
      if ((unsigned)Y >= (unsigned)H) continue;
      const float v = Y + 0.5f - cy - bend, av = fabsf(v); uint32_t c;
      if (av <= h) {
        const float s = v / h, z = sqrtf(std::max(0.f, 1 - s * s)), l = 0.42f - 0.5f * s + 0.35f * z * (u > 0 ? 1 : 0.8f);
        const bool stripe = k.kind == 0 ? fabsf(u - 0.38f + 0.1f * z) < 0.1f || fabsf(u + 0.08f + 0.08f * z) < 0.1f : k.kind == 1 ? fabsf(s + 0.1f) < 0.28f : fabsf(u - 0.5f) < 0.09f || fabsf(u - 0.05f) < 0.12f;
        c = skRamp(stripe ? band : tone, 4, l);
        if (fabsf(s + 0.55f) < 0.16f && u > -0.1f && u < 0.45f) c = mix(c, 0xFFFFFF, 0.45f);
      } else if (tl > 0 && av <= tl) { if (u < -0.86f && av < tl * 0.35f) continue; c = mix(k.kind == 1 ? k.b : k.a, 0, 0.12f + (((int)(v * 2) & 1) ? 0.3f : 0)); }
      else if (fin > 0 && av <= fin) c = mix(k.kind == 0 ? k.a : k.b, 0, 0.35f);
      else continue;
      px(X, Y, mix(c, sea, deep));
    }
  }
  const int ex = (int)floorf(cx + dir * len * 0.33f), ey = (int)floorf(cy - hgt * 0.2f + scWave(t * 7 - 1.7f) * len * 0.01f);
  if (len > 13) { for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) px(ex + a, ey + b, mix(0xFFFFFF, sea, deep)); px(ex + (dir > 0), ey + 1, 0x05050F); px(ex + (dir > 0), ey, 0x05050F); }
  else px(ex, ey, 0x05050F);
}
static void scSea(uint32_t f) {
  const float t = f * 0.03f;
  static const uint32_t WATER[] = {0x1E96C8, 0x0F64AA, 0x083C82, 0x05235A, 0x04163C};
  uint8_t ray[W + H];                              // sunbeams: they lean, and wander
  for (int i = 0; i < W + H; i++) ray[i] = 255 * powf(skNoise(i * 0.085f + t * 0.10f, t * 0.35f, 3) * 0.6f + skNoise(i * 0.22f - t * 0.22f, t * 0.5f, 8) * 0.4f, 2.4f);
  for (int y = 0; y < H; y++) {
    const uint32_t c = skRamp(WATER, 5, y / 60.f); const int k = 386 * std::max(0, 58 - y) / 58;
    for (int x = 0; x < W; x++) px(x, y, scBlend(c, 0x8CF0F0, std::min(256, ray[x + y / 2] * k >> 8)));
  }
  for (int x = 0; x < W; x++) {                    // the surface, seen from below
    const float s = 1.4f + 1.3f * scWave(x * 0.21f + t * 1.7f) * scWave(x * 0.09f - t * 1.1f);
    for (int y = 0; y < s; y++) px(x, y, y + 1 > s ? 0x8CE6F0 : 0xD2FFFF);
  }
  for (int i = 0; i < 9; i++) {                    // a school of small ones far away
    const float q = fmodf(t * 5 + 300, 230) - 40; const int x = q - i % 3 * 7 - i / 3 * 4, y = 15 + i / 3 * 5 + i % 3 * 2 + lroundf(1.5f * scWave(t * 1.4f + i));
    for (int k = 0; k < 5; k++) px(x - k, y, k > 3 ? 0x2878AA : 0x50A5CD); px(x - 1, y + 1, 0x2878AA); px(x - 2, y + 1, 0x2878AA); px(x - 5, y - 1, 0x2878AA); px(x - 5, y + 1, 0x2878AA);
  }
  static const ScFish KIND[] = {{0xFF7814, 0xFFFFFF, 0}, {0x2878FF, 0xFFDC1E, 1}, {0xFFD21E, 0x283CB4, 2}, {0xF03C96, 0xFFC8DC, 0}, {0x3CDC96, 0xF0FF82, 1}};
  auto swim = [&](int i, float len, float y, float speed, float deep) {
    const float road = W + len * 2 + 24, go = t * speed + scHash(i, 1) * road; const int lap = go / road, dir = (i + lap) & 1 ? 1 : -1;
    const float x = go - lap * road - len;
    scFish(dir > 0 ? x : W - x, y + scHash(i, lap) * 8 + 2.5f * scWave(t * 0.7f + i * 2), len, dir, KIND[(i + lap) % 5], t * (0.7f + speed * 0.03f) + i, deep);
  };
  swim(1, 13, 14, 7, 0.4f); swim(4, 14, 34, 6, 0.35f);
  // sand, with the light of the waves on it
  for (int x = 0; x < W; x++) {
    const float g = 57.5f + 1.6f * scWave(x * 0.055f + 1) + 0.7f * scWave(x * 0.13f);
    for (int y = g; y < H; y++) {
      const float w = scWave(x * 0.42f + y * 0.9f + t * 1.6f) + scWave(x * 0.31f - y * 1.3f - t * 1.2f), d = std::max(0.f, (y - g) / 7);
      px(x, y, mix(mix(0xC8AA6E, 0x5F5A5F, d), 0xFFFFD2, w > 1.0f ? 0.55f : w > 0.5f ? 0.2f : 0));
    }
  }
  // seaweed: ribbons that sway in the swell
  static const uint8_t WEED[][3] = {{6, 26, 0}, {11, 34, 1}, {16, 20, 0}, {91, 18, 1}, {118, 30, 0}, {123, 22, 1}};
  for (auto &w : WEED) for (int k = 0; k < w[1]; k++) {
    const float u = k / (float)w[1], x = w[0] + scWave(t * 1.1f - k * 0.16f + w[0]) * 5 * u * u + scWave(k * 0.55f + w[0]) * 1.1f, half = 1.9f * (1 - u * u) + 0.5f; const int y = 60 - k;
    for (int X = lroundf(x - half); X <= lroundf(x + half) - 1; X++) { const float s = (X - x) / half; px(X, y, w[2] ? mix(s < 0 ? 0x5AD246 : 0x14783C, 0x0F5A50, 0.4f * (1 - u)) : mix(s < 0 ? 0xDC4678 : 0x78195A, 0x5A145A, 0.4f * (1 - u))); }
  }
  // coral
  static const uint32_t CORAL[][4] = {{0x781432, 0xD23246, 0xFF7864, 0xFFC8AA}, {0x5A2882, 0x8C46C8, 0xC882FF, 0xF0C8FF}, {0x965000, 0xE68C14, 0xFFC83C, 0xFFF0A0}};
  static const uint8_t KNOB[][4] = {{32, 57, 5, 0}, {38, 54, 5, 0}, {44, 58, 4, 0}, {35, 50, 3, 0}, {101, 58, 4, 1}, {106, 54, 5, 1}, {112, 58, 4, 1}, {108, 48, 3, 1}, {74, 60, 3, 2}, {79, 58, 4, 2}, {84, 61, 3, 2}};
  for (auto &k : KNOB) scBall(k[0], k[1], k[2] + 0.4f, k[2] + 0.4f, CORAL[k[3]], 4, 0);
  swim(2, 22, 36, 9, 0);
  for (int i = 0; i < 14; i++) {                   // bubbles, strings of them from the bottom
    const float q = scFract(t * (0.10f + 0.02f * (i % 3)) + i * 0.193f); const int x = (i % 2 ? 53 : 97) + lroundf(2.6f * scWave(q * 14 + i)), y = 58 - q * 58, r = 1 + (q > 0.35f) + (i % 5 == 0);
    if (r == 1) { px(x, y, 0xBEF5FF); continue; }
    for (int Y = -r; Y <= r; Y++) for (int X = -r; X <= r; X++) { const int d = X * X + Y * Y; if (d <= r * r + 1 && d > (r - 1) * (r - 1)) px(x + X, y + Y, X + Y < -r / 2 ? 0xFFFFFF : 0x64C8E6); }
  }
  if (!scAlone) {                                  // the buddy goes by in its own bubble of air
    const float q = fmodf(t * 9 + 60, 330) - 40; const int x = lroundf(q), y = 25 + lroundf(4 * scWave(t * 0.9f));
    if (q < 160) {
      scBuddy(x - 10, y - 10, f, 0, (int)(t / 2) & 1 ? BS_WALK_EYES_RIGHT : BS_WALK_EYES, (int)(t / 2) & 1 ? BS_WALK_GRIN : BS_WALK_OH, false, true);
      for (int Y = -16; Y <= 16; Y++) for (int X = -16; X <= 16; X++) {
        const float d = sqrtf(X * X + Y * Y) + 0.35f * scWave(atan2f(Y, X) * 3 + t * 4); if (d > 16 || d < 11.5f) continue;
        const bool lit = X + Y < -15; scMix(x + X, y + Y, lit ? 0xFFFFFF : 0xA0F0FF, d > 15 ? (lit ? 1 : 0.75f) : d > 13.2f && d < 14.6f && X < 0 && Y < 0 && abs(X - Y) < 8 ? 0.8f : 0.1f);
      }
    }
  }
  swim(0, 27, 30, 11, 0); swim(3, 20, 8, 13, 0);
}

// ---- Snow: a winter night, northern lights over the hills ----
static void scFlake(int x, int y, bool big, uint32_t c) {   // a crystal, not a blob
  static const char *const A = "x.x.x.xxx.xx.xx.xxx.x.x.x", *const B = "...x....x.x.x...xxx..xxx.xxx..xxx...x.x.x....x...";
  const int n = big ? 7 : 5; const char *a = big ? B : A;
  for (int i = 0; i < n * n; i++) if (a[i] == 'x') px(x + i % n - n / 2, y + i / n - n / 2, c);
}
static void scPine(float cx, int foot, int hgt, float t) {   // a fir with snow on its boughs
  const float half = hgt * 0.36f; const int tiers = hgt > 16 ? 4 : 3;
  for (int k = 0; k < hgt; k++) {
    const int y = foot - hgt + k; const float u = k / (float)hgt, s = scFract(u * tiers), wide = half * (0.16f + 0.84f * u) * (0.55f + 0.45f * s) + 0.4f, sway = scWave(t * 0.8f + cx) * (1 - u) * 0.7f;
    for (int x = floorf(cx + sway - wide); x <= cx + sway + wide; x++) {
      const float v = (x + 0.5f - cx - sway) / wide; if (fabsf(v) > 1) continue;
      px(x, y, s < 0.36f - 0.25f * fabsf(v) + (v < 0 ? 0.12f : 0) ? (v < 0.2f ? 0xF0F8FF : 0x96B4E6) : v < -0.2f ? 0x1E7850 : v < 0.45f ? 0x0F5041 : 0x0A2D37);
    }
  }
  for (int x = 0; x < 2; x++) for (int y = 0; y < 2; y++) px((int)cx - 1 + x, foot + y, 0x46281E);
}
static void scSnow(uint32_t f) {
  const float t = f * 0.03f;
  static const uint32_t NIGHT[] = {0x040820, 0x081440, 0x122864, 0x1E3C78}, LIGHTS[] = {0x3CFFA0, 0x28E6B4, 0x3CA0DC, 0x8C46D2};
  scSky(NIGHT, 4, 0, 50);
  for (int i = 0; i < 26; i++) { const uint8_t v = 70 + sin8(f * 3 + i * 47) * 2 / 3; px(scHash(i, 2) * 127, scHash(i, 3) * 34, v << 16 | v << 8 | v); }
  uint32_t pal[64]; scPal(LIGHTS, 4, pal);
  for (int x = 0; x < W; x++) for (int k = 0; k < 2; k++) {   // two curtains of light, each a fold that wanders
    const float n = skNoise(x * 0.028f + t * 0.10f + k * 9, t * 0.12f, k * 5), low = 16 + k * 9 + 20 * (n - 0.5f) + 3 * scWave(x * 0.06f + t * 0.5f + k), ray = skNoise(x * 0.33f + k * 40 - t * 0.7f, t * 0.6f, 20), high = 12 + 16 * ray;
    const float on = std::min(1.f, 1.9f * skNoise(x * 0.022f - t * 0.13f, 40 + k * 7, t * 0.1f)) * (0.5f + 0.5f * ray) * (k ? 1 : 0.75f);
    for (int y = std::max(0, (int)(low - high)); y < low + 2; y++) {
      const float u = (low - y) / high; scMix(x, y, pal[sc64(u)], on * (u < 0 ? 0.5f : (1 - u) * (1 - u * 0.4f)));
    }
  }
  auto hill = [&](float base, float a, float w, float p, uint32_t lit, uint32_t dark) {
    float was = 0; for (int x = 0; x < W; x++) {
      const float y0 = base + a * scWave(x * w + p) + a * 0.35f * scWave(x * w * 2.3f + p * 2), slope = x ? y0 - was : 0; was = y0;
      for (int y = std::max(0, (int)ceilf(y0)); y < H; y++) { const float d = y - y0; const uint32_t c = scBlend(lit, dark, 256 * constrain(d / 13 + std::max(0.f, slope * 1.6f), 0.f, 1.f)); px(x, y, d < 6 ? scBlend(c, 0x3CC8A0, 31) : c); }
    }
  };
  hill(42, 3.5f, 0.045f, 1, 0x5078BE, 0x1E326E);
  static const uint8_t FAR[][2] = {{7, 9}, {15, 11}, {23, 8}, {70, 9}, {77, 11}, {120, 10}};
  for (auto &p : FAR) scPine(p[0], 43 + lroundf(3.5f * scWave(p[0] * 0.045f + 1)), p[1], t);
  hill(51, 3, 0.036f, 3.4f, 0xAAC8F0, 0x325096);
  // a cabin with a fire inside
  for (int y = 0; y < 9; y++) for (int x = 0; x < 17; x++) px(93 + x, 45 + y, y % 3 == 2 ? 0x3C1E19 : x > 13 ? 0x5A2D1E : 0x874628);
  for (int y = 0; y < 8; y++) for (int x = -9 - y; x <= 9 + y; x++) if (y > 0 || abs(x) < 8) px(101 + x / 1 * 11 / 17, 38 + y, y < 5 ? (x < 6 ? 0xF0F8FF : 0xAAC3F0) : 0x7D96D2);
  const float fire = 0.75f + 0.25f * skNoise(t * 5, 1, 1);
  for (int y = 0; y < 4; y++) for (int x = 0; x < 9; x++) if (x < 4 || x > 4) px(96 + x, 47 + y, mix(0x501400, y == 0 ? 0xFFE678 : 0xFFAA28, fire));
  for (int y = 34; y < 39; y++) for (int x = 107; x < 110; x++) px(x, y, y == 34 ? 0xF0F8FF : 0x78503C);
  for (int i = 0; i < 6; i++) { const float q = scFract(t * 0.16f + i / 6.f), r = 1 + q * 2.6f, X = 108.5f + q * 11 + scWave(t + i * 2) * 1.5f * q, Y = 33 - q * 20; for (int b = -3; b <= 3; b++) for (int a = -3; a <= 3; a++) if (a * a + b * b < r * r) scMix(X + a, Y + b, a + b < 0 ? 0xE6F0FF : 0x96A5D2, 0.85f * (1 - q)); }
  for (int y = 54; y < 60; y++) for (int x = 92 - (y - 54); x < 108; x++) scMix(x, y, 0xFFB450, 0.35f * fire * (1 - (y - 54) / 6.f));   // the window's light on the snow
  static const uint8_t NEAR[][3] = {{12, 60, 26}, {30, 57, 18}, {122, 61, 24}};
  for (auto &p : NEAR) scPine(p[0], p[1], p[2], t);
  // the buddy on its sled, down the hill in front
  hill(60, 1.6f, 0.05f, 5, 0xF0F8FF, 0x6E91D7);
  const float q = fmodf(t * 24 + 60, 420) - 30;
  if (q < 160 && !scAlone) {
    const int x = q, y = 35 + lroundf(1.6f * scWave(q * 0.05f + 5)) - lroundf(3 * std::max(0.f, sinf(q * 0.05f)));
    wwWhole = true; ww.light = 1; wwLean = 0; for (wwPass = 0; wwPass < 2; wwPass++) wpArt(WP_SLED, 24, x - 1, y + 18); wwWhole = false;
    scBuddy(x, y, f, HC_HAT | HC_SCARF, BS_WALK_EYES_HAPPY, BS_WALK_GRIN, false, true);
    for (int i = 0; i < 12; i++) { const float s = scFract(t * 2.2f + i * 0.31f); px(x - 2 - s * 13, y + 22 - sinf(s * SC_PI) * (2 + i % 5), i & 1 ? 0xFFFFFF : 0xB4D2FF); }
  }
  for (int i = 0; i < 74; i++) {                   // near flakes are bigger and faster
    const int k = i < 44 ? 0 : i < 66 ? 1 : 2; const float sp = k == 2 ? 13 + 5 * scHash(i, 9) : k ? 9 : 5 + scHash(i, 9) * 2;
    const float road = H + 14, go = t * sp + scHash(i, 4) * road; const int lap = go / road; const float y = go - lap * road - 7, x = scHash(i, lap + 20) * (W + 8) - 4 + scWave(t * 0.9f + i) * (1 + k * 2);
    if (k == 2) scFlake(floorf(x), floorf(y), i & 1, 0xFFFFFF); else if (k) { px(x, y, 0xFFFFFF); px(x + 1, y, 0xD2E1FF); px(x, y + 1, 0xD2E1FF); px(x + 1, y + 1, 0x96AFE1); } else scMix(x, y, 0xDCE6FF, 0.75f);
  }
}

// ---- Hearts: a big glossy heart that beats and turns, small ones around it ----
static float scRoot3(float v) { union { float f; uint32_t i; } u = {v}; u.i = u.i / 3 + 709921077; const float y = u.f; return y * 0.6667f + v / (3 * y * y + 1e-9f); }   // a quick cube root
static float scHeartF(float x, float y, float z) { return x * x + 2.25f * z * z + y * y - 1 - y * scRoot3(x * x + 0.1125f * z * z); }   // below 0 = inside
static void scHeart(float cx, float cy, float R, float turn, const uint32_t *tone, int n) {
  const float ct = cosf(turn), st = sinf(turn), step = R > 12 ? 0.2f : 0.32f;
  uint32_t pal[64]; scPal(tone, n, pal);
  for (int Y = floorf(cy - R * 1.28f); Y <= cy + R * 1.05f; Y++) { float was = -9; for (int X = floorf(cx - R * 1.18f); X <= cx + R * 1.18f; X++) {
    if ((unsigned)X >= (unsigned)W || (unsigned)Y >= (unsigned)H) continue;
    const float u = (X + 0.5f - cx) / R, v = (cy - Y - 0.5f) / R; if (v < -0.95f) continue;
    auto at = [&](float a, float b, float z) { return scHeartF(a * ct + z * st, b, z * ct - a * st); };
    float z = 1.0f; bool hit = false;
    if (was > -9 && at(u, v, was + step) > 0) z = was + step;   // its left neighbor was hit here: start close to it
    for (; z > -0.7f; z -= step) if (at(u, v, z) < 0) { hit = true; break; }
    if (!hit && at(u, v, 0) < 0) { hit = true; z = 0; }   // the thin tip, between two steps
    was = hit ? z : -9; if (!hit) continue;
    float a = z, b = z + step; for (int k = 0; k < 4; k++) { const float m = (a + b) / 2; if (at(u, v, m) < 0) a = m; else b = m; }
    z = b; const float e = 0.03f, f0 = at(u, v, z); float nx = at(u + e, v, z) - f0, ny = at(u, v + e, z) - f0, nz = at(u, v, z + e) - f0;
    const float len = sqrtf(nx * nx + ny * ny + nz * nz) + 1e-9f; nx /= len; ny /= len; nz /= len;
    const float l = -0.42f * nx + 0.55f * ny + 0.72f * nz, s = std::max(0.f, -0.36f * nx + 0.48f * ny + 0.8f * nz), s2 = s * s, s8 = s2 * s2 * s2 * s2;
    const float rim = std::max(0.f, 0.5f * nx - 0.6f * ny) * (1 - nz);   // a little light from below right
    px(X, Y, mix(scBlend(pal[sc64(0.02f + 0.92f * l)], 0xFF5AB4, rim * 180), 0xFFFFFF, s8 * s8 * s8 > 0.6f ? 0.95f : 0));
  } }
}
static void scHearts(uint32_t f) {
  static const uint32_t RED[] = {0x5A0028, 0x960023, 0xD20023, 0xFF1428, 0xFF4646, 0xFF8C82}, PINK[] = {0x641450, 0xC82878, 0xFF5AAA, 0xFFAAD2}, VIO[] = {0x3C1478, 0x7832C8, 0xB464FF, 0xDCB4FF};
  const float t = f * 0.03f, p = fmodf(t, 1.15f);
  const float beat = 0.13f * expf(-p * 7) * sinf(std::min(1.f, p * 14) * SC_PI / 2) + (p > 0.27f ? 0.09f * expf(-(p - 0.27f) * 7) : 0);   // ba-bum
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {   // a wave of light goes out with every beat
    const float d = hypotf(x - 63.5f, (y - 31) * 1.1f), w = fabsf(d - 18 - p * 62), a = w < 5 ? (1 - w / 5) * (1 - p / 1.15f) : 0;
    const uint32_t c = scBlend(0x28000F, 0x0F0014, std::min(256, (int)(d * 4))); px(x, y, a > 0 ? scBlend(c, 0xC81446, a * 154) : c);
  }
  for (int i = 0; i < 12; i++) {                   // the small ones rise and turn on their way
    const float sp = 6 + 5 * scHash(i, 1), road = 84, go = t * sp + scHash(i, 2) * road; const int lap = go / road; const float y = 74 - (go - lap * road), r = 2.6f + 3.2f * scHash(i, 3);
    float x = scHash(i, lap + 9) * 40; x = i & 1 ? x : 127 - x;
    scHeart(x + 2 * scWave(t + i * 2), y, r, 0.9f * scWave(t * 1.3f + i), i % 3 ? PINK : VIO, 4);
  }
  scHeart(63.5f, 33, 21.5f * (1 + beat), 0.62f * scWave(t * 0.8f), RED, 6);
}

// ---- Confetti: two party poppers, paper that tumbles in the light, and streamers ----
static void scPaper(float cx, float cy, float w, float h, float turn, float flip, uint32_t c) {   // one piece, turned in the plane and flipped over
  const float k = cosf(flip), ca = cosf(turn), sa = sinf(turn), hh = std::max(0.45f, h * fabsf(k)); const int m = w + 1;
  c = k > 0 ? mix(c, 0xFFFFFF, 0.5f * k * k * k) : mix(c, 0, 0.3f);
  for (int y = -m; y <= m; y++) for (int x = -m; x <= m; x++) {
    const float X = floorf(cx) + x + 0.5f - cx, Y = floorf(cy) + y + 0.5f - cy; if (fabsf(X * ca + Y * sa) <= w && fabsf(Y * ca - X * sa) <= hh) px(floorf(cx) + x, floorf(cy) + y, c);
  }
}
static void scConfetti(uint32_t f) {
  const float t = f * 0.03f, P = 7.2f;
  static const uint32_t C[] = {0xFF283C, 0xFFC314, 0x2896FF, 0x32D75A, 0xFF50BE, 0xA050FF, 0xFF7814, 0x28DCDC}, BACK[] = {0x05030F, 0x0F0623, 0x230A3C};
  scSky(BACK, 3, 0, H);
  auto fly = [&](int i, float late, float &x, float &y, float &age) {   // thrown from a corner, slowed by the air, then it sinks
    const float go = t + P - late - scHash(i, 1) * 0.25f; const int lap = go / P; age = go - lap * P; const bool right = i & 1;
    const float a = 0.72f + 0.75f * scHash(i, lap + 3), v = 95 + 95 * scHash(i, lap + 5), k = 1.9f, e = (1 - expf(-k * age)) / k, sink = 11 + 7 * scHash(i, 7);
    x = (right ? 121 : 6) + (right ? -1 : 1) * cosf(a) * v * e; y = 58 - sinf(a) * v * e + sink * (age - e);
  };
  for (int i = 0; i < 6; i++) {                    // streamers: a curl of ribbon, light side and dark side
    float x, y, age; fly(i + 200, 0.1f, x, y, age); const float grow = std::min(1.f, age * 1.2f);
    for (int pass = 0; pass < 2; pass++) for (int k = 0; k < 60; k++) {
      const float a = k * 0.30f - t * 4 + i, z = scWave(a + 1.57f), X = x + 3.4f * scWave(a) * grow + (i & 1 ? 0.12f : -0.12f) * k, Y = y + k * 0.42f * grow; if ((z > 0) != pass) continue;   // its far side first
      const uint32_t q = z > 0 ? mix(C[i], 0xFFFFFF, 0.45f * z) : mix(C[i], 0, 0.55f); for (int o = 0; o < 3; o++) px(floorf(X), floorf(Y) + o, q);
    }
  }
  for (int i = 0; i < 70; i++) {
    if (i == 67) {
  if (!scAlone) {                                  // the buddy, dressed up, jumps for joy
        const float j = fabsf(sinf(t * 3.4f)); HlIn s; s.day = true; s.outfit = HO_BDAY; hl.n = f; hl.walk = false;
        hlBuddy(s, 54, 42 - lroundf(5 * j), BS_WALK_EYES_HAPPY, BS_WALK_GRIN, false, j > 0.5f);
      }
    }
    float x, y, age; fly(i, i % 5 > 2 ? 3.6f : 0, x, y, age); if (y > H + 3 || y < -4) continue;
    const float big = i % 3 == 0 ? 2.6f : 1.7f, flut = std::min(1.f, age);
    scPaper(x + 4 * flut * scWave(t * 1.7f + i), y, big, big * 0.7f, i + t * (scHash(i, 11) - 0.5f) * 4, t * (3 + 4 * scHash(i, 12)) + i, C[i & 7]);
  }
  for (int s = 0; s < 2; s++) {                    // the poppers, with a flash
    const float age = fmodf(t, P), kick = age < 0.35f ? 3 * (1 - age / 0.35f) : 0; const int d = s ? -1 : 1;
    for (int k = 0; k < 15; k++) for (int j = -4; j <= 4; j++) { const float half = 0.6f + k * 0.26f; if (fabsf(j) > half) continue; const int X = (s ? 127 : 0) + d * lroundf(k * 0.72f - j * 0.72f - kick * 0.7f), Y = 66 + lroundf(-k * 0.72f - j * 0.72f + kick * 0.7f); const uint32_t c = k > 12 ? 0xFFF0B4 : (k / 3) & 1 ? 0xFFC828 : 0xE62850; for (int o = 0; o < 2; o++) px(X + o, Y, mix(c, j > 0 ? 0 : 0xFFFFFF, j > 0 ? 0.4f : 0.15f)); }
    if (age < 0.16f) scBall(s ? 113 : 14, 52, 7 - age * 20, 7 - age * 20, C + 1, 1 + 1, 1);
  }
}

// ---- Stars: past turning planets ----
static void scRocket(const char *art, int w, int x, int y) {   // one letter per LED, with a black edge like the buddy's
  wwWhole = true; wwLean = 0;
  for (wwPass = 0; wwPass < 2; wwPass++) for (int i = 0; art[i]; i++) {
    const char k = art[i]; if (k == '.') continue;
    wwPut(x + i % w, y + i / w, k == 'w' ? 0xFFFFFF : k == 'r' ? 0xE61E32 : k == 'c' ? 0x28A0FF : k == 'C' ? 0x1450C8 : k == 'a' ? 0xAAB4C8 : wpColor(k), true, 1);
  }
  wwWhole = false;
}
static void scPlanet(float cx, float cy, float R, int kind, float t) {   // 0 ringed, 1 blue with clouds, 2 red with an ice cap, 3 striped giant
  static const uint32_t TONE[][6] = {{0x966432, 0xDCA050, 0xFFDC96, 0xC88246, 0xFFEBB4, 0xF0B464}, {0x0A3296, 0x145AD2, 0x1E82F0, 0x32AA50, 0x82BE3C, 0xD2C878}, {0x6E1E14, 0xA53719, 0xD75523, 0xF07832, 0xC84B1E, 0xFFAA64}, {0x64285A, 0xB43C64, 0xF0735A, 0xFFC38C, 0xD2505F, 0xFFE6C8}};
  const float M = kind ? R + 1 : R * 2.3f, tilt = 0.36f, ca = cosf(tilt), sa = sinf(tilt), ct = cosf(t * 0.35f), st = sinf(t * 0.35f);
  for (int Y = std::max(0, (int)(cy - M)); Y <= cy + M && Y < H; Y++) for (int X = std::max(0, (int)(cx - M)); X <= cx + M && X < W; X++) {
    const float a = (X + 0.5f - cx) / R, b = (Y + 0.5f - cy) / R, u = a * ca + b * sa, v = b * ca - a * sa, d = u * u + v * v;   // u, v: along its equator and its axis
    const float rr = sqrtf(u * u + v * v * 12), ring = kind ? 0 : rr > 1.35f && rr < 2.2f && fabsf(rr - 1.84f) > 0.06f ? 1 : 0;
    if (ring && (v > 0 || d > 1)) {                // in front of it, or beside it; its shadow falls on the ring behind
      const bool dark = v < 0 && u > 0.1f && u < 1.5f && fabsf(v + 0.2f) < 0.55f;
      px(X, Y, mix(0, mix(0xC89664, 0xFFF0C8, 0.5f + 0.5f * scWave(rr * 26)), dark ? 0.25f : 1)); continue;
    }
    if (d > 1) continue;
    const float z = sqrtf(1 - d), l = -0.62f * a - 0.45f * b + 0.62f * z, px0 = u * ct + z * st, pz = z * ct - u * st; uint32_t c;
    if (kind == 1) {
      const float n = skNoise(px0 * 1.9f + 7, v * 1.9f + 7, pz * 1.9f + 7) * 0.65f + skNoise(px0 * 4.2f + 3, v * 4.2f, pz * 4.2f + 9) * 0.35f, w = skNoise(px0 * 2.4f + 20 + t * 0.1f, v * 4.5f + 20, pz * 2.4f + 20);
      c = n > 0.53f ? skRamp(TONE[1] + 3, 3, (n - 0.53f) * 5) : skRamp(TONE[1], 3, n * 1.8f); if (w > 0.58f || fabsf(v) > 0.86f) c = 0xF5FAFF;
    } else if (kind == 2) {
      const float n = skNoise(px0 * 2.4f + 7, v * 2.4f + 7, pz * 2.4f + 7) * 0.6f + skNoise(px0 * 5 + 3, v * 5, pz * 5 + 9) * 0.4f; c = v < -0.84f + 0.1f * n ? 0xF0F5FF : skRamp(TONE[2], 6, (n - 0.22f) * 1.7f);
    } else {
      const float n = skNoise(px0 * 2 + 9, v * 3 + 9, pz * 2 + 9); c = skRamp(TONE[kind], 6, scFract(0.5f + 0.5f * scWave(v * (kind ? 11 : 8) + n * 2.2f)));
      if (kind == 3) { const float s = px0 - 0.35f, q = v - 0.3f; if (pz > 0 && s * s * 5 + q * q * 16 < 0.32f) c = 0xFF3C28; }
    }
    if (!kind && v < 0.02f && v > -0.16f - 0.1f * z) c = mix(c, 0, 0.5f);   // the ring's shadow
    c = mix(0x080A28, c, constrain(0.1f + 1.35f * l, 0.f, 1.f)); if (d > 0.84f && l > 0.2f) c = mix(c, kind == 1 ? 0x8CD2FF : 0xFFFFFF, 0.35f);   // its air in the light
    px(X, Y, c);
  }
}
static void scSpace(uint32_t f) {
  const float t = f * 0.03f;
  static const uint32_t FOG[] = {0x020210, 0x0A0628, 0x280A50, 0x64146E, 0xBE3C78, 0xFF9678};
  static uint8_t neb[17][33];                      // the nebula is worked out every 4th LED and blended between, a quarter of it each time
  for (int y = 0; y < 17; y++) if (f < 4 || (f + y) % 4 == 0) for (int x = 0; x < 33; x++) { const float X = x * 0.18f + t * 0.05f, Y = y * 0.18f, q = skNoise(X * 0.7f + 40, Y * 0.7f, t * 0.03f); neb[y][x] = 255 * constrain((skNoise(X + q * 2.4f, Y + q * 1.6f, 5) * 0.65f + skNoise(X * 2.3f + q * 3, Y * 2.3f, 9) * 0.35f - 0.32f) * 1.55f, 0.f, 1.f); }
  uint32_t fog[64]; scPal(FOG, 6, fog);
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
    const int a = x >> 2, b = y >> 2, i = x & 3, j = y & 3; const int v = ((neb[b][a] * (4 - i) + neb[b][a + 1] * i) * (4 - j) + (neb[b + 1][a] * (4 - i) + neb[b + 1][a + 1] * i) * j) >> 4;
    px(x, y, fog[v >> 2]);
  }
  for (int i = 0; i < 70; i++) {                   // stars, the near ones pass faster
    const float sp = 1.5f + 13 * scHash(i, 2) * scHash(i, 2), go = scHash(i, 1) * 140 + 1400 - fmodf(t * sp, 1400); const int x = (int)go % 140 - 6, y = scHash(i, 3) * 64, v = 120 + 135 * scHash(i, 4) * (0.6f + 0.4f * scWave(t * 3 + i));
    static const uint32_t TINT[] = {0xFFFFFF, 0xB4D2FF, 0xFFE6B4, 0xFFC8C8}; const uint32_t c = mix(0, TINT[i & 3], v / 255.f); px(x, y, c);
    if (sp > 8) { px(x + 1, y, mix(0, c, 0.6f)); px(x + 2, y, mix(0, c, 0.3f)); }
    else if (i % 11 == 0) { const uint32_t d = mix(0, c, 0.45f); px(x - 1, y, d); px(x + 1, y, d); px(x, y - 1, d); px(x, y + 1, d); }
  }
  const float P = 11, go = t + 5.2f; const int lap = go / P; const float q = go / P - lap;   // one planet after the other, a small far one with each
  static const uint8_t SIZE[] = {15, 20, 15, 23};
  scPlanet(150 - 172 * scFract(q + 0.55f), 13 + 5 * (lap & 1), 5, (lap + (q > 0.45f) + 1) % 4 ? (lap + (q > 0.45f) + 1) % 4 : 2, t);
  const float e = q - 0.5f, X = 63 - 210 * (e * 0.42f + e * e * e * 2.32f); scPlanet(X, 33, SIZE[lap & 3], lap & 3, t);
  if (!scAlone) {                                  // the buddy's rocket
    static const char *const ROCKET = "rr.........................." "rrr..wwwwwwwwwwwwwwwww......" "rrrrwwwwwwwwwwwwwwwwwwrrr..." ".rrgwwccwwwccwwwccwwwwrrrrr." ".rrgwwcCwwwcCwwwcCwwwwrrrrrr" "..ggaaaaaaaaaaaaaaaaaarrrrr." "rrrraaaaaaaaaaaaaaaaaarrr..." "rrr..aaaaaaaaaaaaaaaaa......" "rr..........................";
    const float s = fmodf(t * 17 + 20, 300) - 40; const int x = s, y = 26 + lroundf(7 * scWave(t * 0.7f));
    if (s < 170) {
      for (int i = 0; i < 30; i++) { const float u = scFract(t * 2.1f + i * 0.381f); const int r = u < 0.35f ? 2 : u < 0.7f; for (int a = 0; a <= r; a++) for (int b = 0; b <= r; b++) px(x - 5 - u * 24 + a, y + 21 + (scHash(i, 5) - 0.5f) * (4 + 7 * u) - 1 + b, u < 0.2f ? 0xFFFFD2 : u < 0.45f ? 0xFFC828 : u < 0.7f ? 0xFF6414 : 0x821E32); }
      scBuddy(x, y, f, HC_SHADES, BS_WALK_EYES_RIGHT, BS_WALK_GRIN, false, true);
      scRocket(ROCKET, 28, x - 4, y + 15);
    }
  }
}

// ---- Rain: a storm over a pond ----
static void scRain(uint32_t f) {
  const float t = f * 0.03f; const float z = fmodf(t, 5.3f), zap = z < 0.1f ? 1 : z < 0.18f ? 0.25f : z < 0.36f ? 0.85f : z < 0.7f ? (0.7f - z) * 1.2f : 0; const int bolt = t / 5.3f, SHORE = 42;
  static const uint32_t AIR[] = {0x0A1028, 0x14233C, 0x233C55}, POND[] = {0x1E3C55, 0x0F283F, 0x081728};
  scSky(AIR, 3, 0, SHORE); scSky(POND, 3, SHORE, H);
  for (int x = 0; x < W; x++) { const int h = 5 + 3 * scWave(x * 0.05f) + 2 * scWave(x * 0.17f + 2); for (int k = 0; k < h; k++) { px(x, SHORE - 1 - k, 0x0A1E28); if (k < 5) px(x, SHORE + k, 0x0A1A28); } }   // the far bank and its reflection
  if (zap > 0) for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) scMix(x, y, 0xAAB9FF, zap * (y < SHORE ? 0.5f : 0.35f));
  if (z < 0.36f) {                                 // the lightning, and on the water
    float x = 24 + scHash(bolt, 1) * 80;
    for (int y = 12; y < SHORE - 3; y++) { x += (scHash(bolt * 9 + y / 3, 2) - 0.5f) * 3.4f; for (int k = 0; k < 2; k++) px(x + k, y, 0xFFFFFF); if (y > 19 && y < 32) { const int b = x + (y - 19) * (bolt & 1 ? 0.9f : -0.9f) + 2 * scHash(y / 2, bolt); px(b, y, 0xDCE1FF); } if (y > 24) px(x + 2 * scWave(y + t * 30), SHORE + (SHORE - y) / 1, 0xB4C3FF); }
  }
  const uint8_t tone = zap > 0.2f ? SK_FLASH : SK_STORM;
  skCloud(20 + 5 * scWave(t * 0.13f), 17, 1, 1.15f, 3, t * 0.8f, SK_STORM, 0, W - 1, nullptr); skCloud(106 - 5 * scWave(t * 0.11f), 16, 6, 1.2f, 5, t * 0.8f, tone, 0, W - 1, nullptr); skCloud(63 + 4 * scWave(t * 0.17f + 2), 14, 2, 1.25f, 8, t * 0.8f, tone, 0, W - 1, nullptr);
  for (int i = 0; i < 13; i++) {                   // rings on the water: flat ovals, wider when they are near
    const float go = t * 0.95f + scHash(i, 1); const int lap = go; const float q = go - lap, row = (i % 5 + scHash(i, lap + 31)) / 5, y = SHORE + 3.5f + 17 * row, x = scHash(i, lap + 7) * 128, R = 1.5f + (6 + 9 * row) * q;
    for (int Y = floorf(y - R * 0.34f - 1); Y <= y + R * 0.34f + 1; Y++) for (int X = floorf(x - R - 1); X <= x + R + 1; X++) {
      const float a = X + 0.5f - x, b = (Y + 0.5f - y) / 0.34f, d = sqrtf(a * a + b * b), e = fabsf(d - R) / (1 + 1.6f * fabsf(b) / (d + 0.1f)); if (e < 0.8f && Y > SHORE) scMix(X, Y, b < 0 ? 0xD2F0FF : 0x5AA0CD, (1 - q) * (1 - e * e));
    }
    if (q < 0.22f) { const int h = 4 * sinf(q / 0.22f * SC_PI); px(x, y - h, 0xFFFFFF); px(x - 1 - h / 2, y - h / 2, 0xBEE6FF); px(x + 1 + h / 2, y - h / 2, 0xBEE6FF); }
  }
  const int bx = 86, by = 29;                      // the buddy on a stone, dry under its umbrella
  if (!scAlone) {
    static const uint32_t STONE[] = {0x1E2832, 0x46505F, 0x788291, 0xAAB4BE};
    scBall(bx + 10, by + 25, 15, 5.5f, STONE, 4, 0);
    scBuddy(bx, by, f, HC_UMB, z < 0.9f ? BS_WALK_EYES_UP : BS_WALK_EYES, z < 0.9f ? BS_WALK_OH : BS_WALK_SMILE);
  }
  for (int i = 0; i < 110; i++) {                  // the rain, near drops longer, brighter and faster
    const int k = i % 3; const float sp = 62 + 34 * k + 12 * scHash(i, 2), road = 74, go = t * sp + scHash(i, 3) * road; const int lap = go / road; const float y = go - lap * road - 8, x = scHash(i, lap % 61) * 146; const int len = 3 + 2 * k;
    if (y > SHORE + 4 + 18 * scHash(i, 5) || y < 10) continue;
    if (!scAlone && x > bx - 5 && x < bx + 25 && y > by - 7) continue;
    for (int j = 0; j < len; j++) scMix(x, floorf(y) - j, k == 2 ? 0xD2EBFF : 0x7DAFE6, (0.45f + 0.25f * k) * (1 - j / (len + 1.f)));
  }
  if (!scAlone) for (int i = 0; i < 7; i++) {      // drops jump off the umbrella
    const float q = scFract(t * 2.6f + i * 0.37f); const int s = i & 1 ? 1 : -1; px(bx + 10 + s * (4 + i + q * 5), by - 6 + i / 2 - 3 * sinf(q * SC_PI) + q * 3, 0xD2F0FF);
  }
}

// ---- Flag: cloth in the wind, with folds that catch the light ----
static void scFlag(uint32_t f) {
  const float t = f * 0.03f;
  static const uint32_t CLOTH[3][4] = {{0x3C0014, 0x96051E, 0xE61428, 0xFF5A5A}, {0x46466E, 0x9BA0C3, 0xF0F0FF, 0xFFFFFF}, {0x050A32, 0x0F1E6E, 0x1E3CB4, 0x5078E6}};   // red, white, blue: from the fold's shade to its light
  uint32_t pal[3][64]; for (int i = 0; i < 3; i++) scPal(CLOTH[i], 4, pal[i]);
  float a, b, k;                                   // two waves run along it, slack at the pole
  auto wave = [&](float u, float y) { k = std::min(1.f, u / 34 + 0.12f); a = u * 0.115f - t * 3.6f + y * 0.022f; b = u * 0.052f - t * 2.1f - y * 0.05f + 2; };
  auto down = [&](float u) { return 5 + u * 0.012f + k * (2.6f * scWave(a) + 2.2f * scWave(b)); };
  auto along = [&]() { return k * (1.6f * scWave(a + 1) + 1.2f * scWave(b + 1)); };
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
    const float u = x - 4; if (u < 0) { px(x, y, 0); continue; }
    wave(u, y); const float v = y + 0.5f - down(u), s = u + along();   // where on the cloth this LED looks
    if (v < 0 || v >= 53 || s > 121.5f) { px(x, y, 0); continue; }
    const float l = 0.62f - k * (scWave(a + 1.57f) * 0.46f + scWave(b + 1.57f) * 0.34f), p = v * (13 / 53.f), e = (p - (int)p) * (53 / 13.f); const int i = p, q = sc64(l);
    uint32_t c;
    if (s < 51 && p < 7) c = pal[2][q];
    else { c = pal[i & 1][q]; const float m = e < 0.5f && i ? 0.5f - e : e > 3.57f && i < 12 ? e - 3.57f : 0; if (m > 0) c = scBlend(c, pal[~i & 1][q], m * 256); }   // smooth seams
    px(x, y, c);
  }
  for (int row = 0; row < 9; row++) for (int col = 0; col < (row & 1 ? 5 : 6); col++) {   // 50 stars, one LED each, carried by the cloth
    const float s = (row & 1 ? 8.3f : 4.2f) + col * 8.2f, v = 2.6f + row * 2.9f; float u = s, y = v + 5;
    for (int n = 0; n < 3; n++) { wave(u, y); y = v + down(u); u = s - along(); }
    px(u + 4, y, 0xFFFFFF);
  }
  for (int y = 2; y < H; y++) { px(0, y, 0x7D828C); px(1, y, 0xE6EBF0); px(2, y, 0xA0A5AF); px(3, y, 0x50555F); }
  static const uint32_t GOLD[] = {0x784600, 0xD28C0A, 0xFFC828, 0xFFF0A0}; scBall(1.9f, 2.2f, 2.6f, 2.6f, GOLD, 4, 0.4f);
}

// ---- Fireworks: over a town by the water ----
static void scTown(uint32_t f) {
  const int SHORE = 49; const float t = f * 0.03f;
  static const uint32_t DUSK[] = {0x01020C, 0x03061A, 0x0A0A2D, 0x230F3C};
  static const uint32_t C[] = {0xFF3232, 0x50C8FF, 0xFFC828, 0x50FF78, 0xFF64DC, 0xB478FF, 0xFFFFFF};   // as in fxFireworks
  auto lit = [&](int x) { uint32_t c = 0x141E46; for (auto &s : shells) if (s.t > 22) c = mix(c, s.kind == 2 ? 0xFFB43C : C[s.c], std::max(0.f, 1 - (s.t - 22) / 30.f) * std::max(0.f, 1 - abs(x - s.x) / 60.f)); return c; };   // the bursts light up the roofs
  uint32_t pal[64], light[W]; scPal(DUSK, 4, pal);
  for (int x = 0; x < W; x++) { const uint32_t c = light[x] = lit(x); for (int y = 0; y < SHORE; y++) px(x, y, scBlend(pal[y * 21 / 16], c, 22)); }
  fxFireworks(f, true);
  for (int x = 0, i = 0; x < W; i++) {
    const int w = 6 + scHash(i, 1) * 7, h = 5 + scHash(i, 2) * (i % 5 == 2 ? 15 : 9), top = SHORE - h; const uint32_t wall = mix(0x080C20, 0x101634, scHash(i, 3));
    for (int X = x; X < x + w && X < W; X++) for (int y = top; y < SHORE; y++) {
      const int a = X - x, b = y - top; const bool pane = a > 0 && a < w - 1 && a % 2 == 1 && b % 3 == 2 && y < SHORE - 1, on = scHash(X * 7 + y, 5 + (int)(t / 6 + scHash(X, y))) > 0.45f;
      px(X, y, pane && on ? (scHash(X, y) > 0.8f ? 0xB4DCFF : 0xFFBE50) : b == 0 ? light[X] : b < 7 ? scBlend(wall, light[X], 72 - b * 10) : wall);
    }
    if (i % 5 == 2) { px(x + w / 2, top - 1, 0x3C3C64); px(x + w / 2, top - 2, f / 16 & 1 ? 0xFF2828 : 0x500A0A); }
    x += w;
  }
  for (int y = SHORE; y < H; y++) for (int x = 0; x < W; x++) {   // the water: all of it upside down, broken up by small waves
    const int d = y - SHORE; const float w = scWave(d * 1.9f - t * 3 + scWave(x * 0.11f + t) * 1.4f) * (0.6f + d * 0.16f);
    const int Y = SHORE - 1 - lroundf(d * 2.9f), X = constrain((int)lroundf(x + w), 0, W - 1);
    const uint32_t c = scBlend(scAt(X, std::max(0, Y)), 0x04143C, 64 + d * 5); px(x, y, scWave(x * 0.23f + d * 2.3f + t * 1.7f) * scWave(x * 0.07f - t) > 0.72f ? mix(c, 0x78A0E6, 0.35f) : c);
  }
}

// ---- Bats: a haunted hill under a big moon ----
static void scPumpkin(float cx, float cy, float r, float glow) {   // ribs, a face with a candle behind it
  for (int y = floorf(cy - r); y <= cy + r; y++) for (int x = floorf(cx - r * 1.25f); x <= cx + r * 1.25f; x++) {
    const float u = (x + 0.5f - cx) / (r * 1.25f), v = (y + 0.5f - cy) / r, d = u * u + v * v; if (d > 1) continue;
    static const uint32_t O[] = {0x501400, 0xA03200, 0xEB6400, 0xFF9628, 0xFFC864};
    const float z = sqrtf(1 - d), rib = fabsf(sinf(asinf(constrain(u / sqrtf(1 - v * v + 0.001f), -1.f, 1.f)) * 3.5f)), l = -0.45f * u - 0.55f * v + 0.6f * z; uint32_t c = skRamp(O, 5, 0.12f + 0.75f * l - 0.3f * (1 - rib) * (1 - rib));
    const float au = fabsf(u); const bool eye = v > -0.42f && v < -0.02f && fabsf(au - 0.38f) < 0.05f + (v + 0.42f) * 0.42f, nose = au < (v + 0.02f) * 0.6f && v > -0.02f && v < 0.17f, grin = au < 0.68f && v > 0.26f - 0.32f * u * u + 0.0f && v < 0.62f - 0.6f * u * u && !(v < 0.4f - 0.3f * u * u && fabsf(au - 0.22f) < 0.08f);
    if (eye || nose || grin) c = mix(0xE65000, 0xFFF078, glow * (0.7f + 0.5f * v));
    px(x, y, c);
  }
  for (int y = 0; y < 3; y++) for (int x = 0; x < 2; x++) px(cx - 0.5f + x - (y == 2), cy - r - y, x ? 0x3C6E1E : 0x78B432);
}
static void scNight(uint32_t f) {
  const float t = f * 0.03f;
  static const uint32_t SKY[] = {0x05020F, 0x140528, 0x320A46, 0x6E1E46}, MOON[] = {0x5A2300, 0xAA5A0A, 0xF0A028, 0xFFD264, 0xFFF0AA}; uint32_t pal[64]; scPal(MOON, 5, pal);
  scSky(SKY, 4, 0, 56);
  for (int i = 0; i < 18; i++) { const uint8_t v = 60 + sin8(f * 3 + i * 47) / 2; px(scHash(i, 2) * 127, scHash(i, 3) * 26, v << 16 | v << 8 | v); }
  const float mx = 78, my = 23, R = 19.5f;         // the moon: seas and craters
  for (int y = my - R; y <= my + R; y++) for (int x = mx - R; x <= mx + R; x++) {
    const float u = (x + 0.5f - mx) / R, v = (y + 0.5f - my) / R, d = u * u + v * v; if (d > 1 || y < 0) continue;
    float l = 0.62f + 0.34f * sqrtf(1 - d) - 0.12f * u - 0.16f * v - 0.42f * std::max(0.f, skNoise(u * 2.2f + 5, v * 2.2f + 5, 2) - 0.45f) * 2;
    static const int8_t PIT[][3] = {{-9, -7, 4}, {4, -10, 3}, {7, 4, 4}, {-5, 7, 3}, {-12, 3, 2}, {1, 0, 2}, {11, -4, 2}, {3, 12, 2}};
    for (auto &p : PIT) { const float a = u * R - p[0], b = v * R - p[1], q = sqrtf(a * a + b * b) / p[2]; if (q < 1) l += -0.12f + 0.2f * (a + b) / p[2] * q; else if (q < 1.35f && a + b > 0) l += 0.05f; }
    px(x, y, pal[sc64(l)]);
  }
  for (int i = 0; i < 2; i++) skCloud(fmodf(t * (2.2f + i) + i * 90 + 60, 200) - 36, 22 + i * 17, 1 + i * 4, 0.62f, 11 + i, t * 0.5f, SK_STORM, 0, W - 1, nullptr);
  auto ground = [&](int x) { return 51.5f - 9 * expf(-(x - 30) * (x - 30) / 620.f) + 1.2f * scWave(x * 0.12f); };
  for (int x = 0; x < W; x++) { const float g = ground(x); for (int y = g; y < H; y++) px(x, y, y - g < 1 ? 0x503C78 : skRamp(SKY, 2, 0.9f - (y - g) / 24)); }
  // the house, crooked, with someone at the windows
  static const char *const HOUSE = "............b..........." "............b..........." "...........bbb.........." "..........bbbbb........." ".........bbbbbbb........" "........bbbbbbbbb......." "..........bwwb.........." "....b.....bwwb.....b...." "...bbb....bbbb....bbb..." "..bbbbb..bbbbbb..bbbbb.." ".bbbbbbbbbbbbbbbbbbbbbb." "..bbbbbbbbbbbbbbbbbbbb.." "..bbxxbbbbbbbbbbbbyybb.." "..bbxxbbbbzzzzbbbbyybb.." "..bbxxbbbbzzzzbbbbyybb.." "..bbbbbbbbzzzzbbbbbbbb.." "..bbbbbbbbzzzzbbbbbbbb..";
  for (int i = 0; HOUSE[i]; i++) if (HOUSE[i] != '.') {
    const int x = i % 24, y = i / 24, w = HOUSE[i] == 'w' ? 1 : HOUSE[i] == 'x' ? 2 : HOUSE[i] == 'y' ? 3 : HOUSE[i] == 'z' ? 4 : 0; const bool edge = !w && (!y || HOUSE[i - 24] == '.' || i % 24 == 23 || HOUSE[i + 1] == '.');
    const float on = w == 4 ? 0.35f : skNoise(t * 1.3f, w * 7, 1) > 0.35f ? 0.8f + 0.2f * skNoise(t * 7, w, 3) : 0.12f; const bool ghost = w > 1 && w < 4 && (int)(t / 3) % 3 == w - 2 && (y == 13 || (y == 12 && x % 2 == 0)); px(18 + x, 27 + y, w ? (ghost ? 0x3C1400 : mix(0x1E0A1E, 0xFFBE32, on)) : edge ? 0x64468C : 0x140A23);
  }
  for (int s = 0; s < 2; s++) {                    // a bare tree
    float x = 114, y = 54, a = -1.57f; for (int k = 0; k < 24; k++) { px(x, y, 0x0A0514); px(x + (k < 13), y, 0x322046); x += cosf(a); y += sinf(a) * 1.1f; a += 0.05f * (s ? 1 : -1) + 0.09f * scWave(k * 0.9f); if (k > 7 && k % 4 == 1) { float X = x, Y = y, A = a + (k & 4 ? 0.9f : -0.9f); for (int j = 0; j < 9; j++) { px(X, Y, 0x0A0514); X += cosf(A); Y += sinf(A); A += 0.12f * scWave(j + k); } } }
  }
  for (int x = 0; x < W; x++) for (int y = 48; y < H; y++) { const float n = skNoise(x * 0.055f - t * 0.35f, y * 0.16f, t * 0.18f) - 0.42f; if (n > 0) scMix(x, y, 0x8C82BE, std::min(0.55f, n * 2.4f) * std::min(1.f, (y - 47) / 8.f)); }   // mist
  scPumpkin(66, 56, 6.6f, 0.55f + 0.45f * skNoise(t * 6, 1, 1)); scPumpkin(9, 58, 4.6f, 0.55f + 0.45f * skNoise(t * 6, 9, 1)); scPumpkin(98, 58.5f, 4.6f, 0.55f + 0.45f * skNoise(t * 6, 5, 1));
  for (int i = 0; i < 7; i++) {                    // bats: their wings beat, some are far away
    const float sp = 14 + 12 * scHash(i, 1), len = i < 3 ? 9 : 5, road = W + 40, go = t * sp + scHash(i, 2) * road; const int lap = go / road; const float q = go - lap * road - 20, x = (i + lap) & 1 ? q : W - q, y = 8 + 26 * scHash(i, lap + 3) + 4 * scWave(t * 1.9f + i), flap = scWave(t * (i < 3 ? 13 : 17) + i);
    for (int a = -len; a <= len; a++) { const float u = fabsf(a) / len, lift = -flap * u * len * 0.55f + 1.6f * sinf(u * SC_PI) * -1, thick = (1 - u) * len * 0.34f + (fabsf(fmodf(u * 3, 1) - 0.5f) * 1.6f); for (int b = 0; b <= thick; b++) px(x + a, y + lift + b, b ? 0x3C1964 : 0xA573E6); }
    for (int b = -1; b < len * 0.4f; b++) for (int a = -1; a <= 1; a++) px(x + a, y + b, b < 0 && !a ? 0x3C1964 : 0x50288C); if (i < 3) { px(x - 1, y, 0xFFC828); px(x + 1, y, 0xFFC828); }
  }
}

// ---- Bunny: an Easter meadow with rolling painted eggs ----
static void scEgg(float cx, float cy, float r, int kind, float roll) {
  static const uint32_t A[] = {0xFF78B4, 0x5AB4FF, 0xFFD23C, 0xFF8C28, 0xB482FF}, B[] = {0xFFFFFF, 0xFFF08C, 0xFF6482, 0xFFFFFF, 0xFFC8F0};
  const float ca = cosf(roll), sa = sinf(roll); const uint32_t a = A[kind], b = B[kind];
  for (int y = floorf(cy - r * 1.35f); y <= cy + r * 1.35f; y++) for (int x = floorf(cx - r * 1.35f); x <= cx + r * 1.35f; x++) {
    const float X = (x + 0.5f - cx) / r, Y = (y + 0.5f - cy) / r, u = X * ca + Y * sa, v = (Y * ca - X * sa) / 1.26f, w = u * (1 - 0.0f) / (1 + 0.16f * v), d = w * w + v * v; if (d > 1) continue;
    const float z = sqrtf(1 - d), l = -0.42f * X - 0.5f * Y + 0.6f * z, g = asinf(constrain(w / sqrtf(1 - v * v + 0.001f), -1.f, 1.f)); bool p;
    if (kind % 3 == 0) p = fabsf(v - 0.13f * (fabsf(scFract(g * 1.3f) - 0.5f) * 4 - 1)) < 0.13f || fabsf(fabsf(v) - 0.62f) < 0.07f;   // a zigzag
    else if (kind % 3 == 1) { const float q = v * 2.6f, h = g * 1.7f + ((int)lroundf(q) & 1) * 0.5f, e = q - lroundf(q), k = h - lroundf(h); p = e * e + k * k < 0.085f; }   // dots
    else p = scFract(v * 1.9f + 0.25f) < 0.42f;    // bands
    uint32_t c = p ? b : a; c = l < 0.55f ? mix(mix(c, 0x3C1E78, 0.62f), c, std::max(0.f, l) / 0.55f) : mix(c, 0xFFFFFF, (l - 0.55f) * 0.9f); if ((X + 0.38f) * (X + 0.38f) + (Y + 0.55f) * (Y + 0.55f) < 0.04f) c = 0xFFFFFF; px(x, y, c);
  }
}
static void scMeadow(uint32_t f) {
  const float t = f * 0.03f;
  static const uint32_t DAWN[] = {0x1464D2, 0x3C96F0, 0x8CC8FF, 0xFFDCB4}, GRASS[] = {0x0A5023, 0x14782D, 0x32AA37, 0x82D746, 0xD2F064};
  scSky(DAWN, 4, 0, 42);
  const float sun[3] = {104, 14, 7}; skSun(sun[0], sun[1], 7, t, 1);
  skCloud(fmodf(t * 1.6f + 70, 190) - 30, 21, 1, 0.8f, 3, t, SK_WHITE, 0, W - 1, nullptr); skCloud(fmodf(t * 1.1f + 150, 190) - 30, 15, 6, 0.6f, 6, t, SK_WHITE, 0, W - 1, nullptr);
  uint32_t pal[64]; scPal(GRASS, 5, pal);
  auto hill = [&](float base, float amp, float w, float p, float dim) { for (int x = 0; x < W; x++) { const float g = base + amp * scWave(x * w + p), slope = scWave(x * w + p + 1.57f); for (int y = ceilf(g); y < H; y++) px(x, y, pal[sc64(dim - (y - g) * 0.022f - 0.13f * slope + ((x * 7 + y * 13) % 5 == 0 ? 0.07f : 0))]); } };
  hill(37, 3, 0.05f, 2, 0.5f); hill(43, 3.5f, 0.037f, 0.4f, 0.78f);
  for (int i = 0; i < 26; i++) {                   // flowers nod in the wind
    const int x = scHash(i, 1) * 127, y = 47 + scHash(i, 2) * 9, s = lroundf(scWave(t * 1.5f + x * 0.08f)); static const uint32_t P[] = {0xFF5A78, 0xFFFFFF, 0xFFDC28, 0xC878FF}; const uint32_t c = P[i & 3];
    px(x, y, 0x145A23); px(x, y - 1, 0x145A23); px(x + s, y - 3, c); px(x + s - 1, y - 2, c); px(x + s + 1, y - 2, c); px(x + s, y - 1, c); px(x + s, y - 2, i & 1 ? 0xFFB428 : 0xFFF5B4);
  }
  hill(57, 1.2f, 0.09f, 1, 0.95f);
  static const uint8_t EX[] = {10, 34, 60, 88, 115}, ER[] = {6, 5, 7, 5, 6};
  const float q = fmodf(t * 20 + 30, 230) - 34, ph = fmodf(q + 40, 26) / 26, hop = ph < 0.72f ? sinf(ph / 0.72f * SC_PI) : 0;
  const int bx = q - (ph >= 0.72f ? (ph - 0.72f) * 10 : 0), by = H - 6 - 26 - lroundf(12 * hop);
  if (q < W + 30) fxSpr(hop > 0.2f ? FXS_BUNNY1 : FXS_BUNNY0, bx, by, false, 0);
  for (int i = 0; i < 5; i++) { const float d = bx + 14 - EX[i], push = d > 0 && q < W + 30 ? expf(-d / 34) : 0, roll = 1.1f * sinf(d * 0.13f) * push + 0.10f * scWave(t * 1.3f + i); scEgg(EX[i] + roll * 3, 61.5f - ER[i] * 1.16f, ER[i], i, roll); }   // it brushes past: they rock
  for (int i = 0; i < 3; i++) {                    // butterflies
    const float a = t * 0.5f + i * 2.1f; const int x = 64 + 52 * scWave(a) + 8 * scWave(t * 1.3f + i), y = 28 + 11 * scWave(a * 1.7f + i), w = 1 + fabsf(scWave(t * 7 + i)) * 2.6f; static const uint32_t K[] = {0xFF8214, 0xFFFFFF, 0xFF50C8}; for (int k = 1; k <= w; k++) for (int s = -1; s <= 1; s += 2) { px(x + s * k, y - 1 - k / 2, K[i]); px(x + s * k, y - k / 2, K[i]); if (k < 3) px(x + s * k, y + 1, mix(K[i], 0, 0.3f)); } for (int k = -1; k < 2; k++) px(x, y + k, 0x1E0F1E);
  }
}

// ---- Balloons: glossy ones of every size; the buddy hangs on a bunch ----
static void scBalloon(float x, float y, float r, uint32_t c, float t, int tail) {
  const float w = scWave(t * 1.6f + x); for (int k = 0; k < tail; k++) px(x + 1.3f * scWave(k * 0.5f - t * 3) * k / tail + w * 0.2f * k / 4, y + r * 1.22f + 1 + k, 0xAAB4D2);
  for (int Y = floorf(y - r * 1.15f); Y <= y + r * 1.25f; Y++) for (int X = floorf(x - r); X <= x + r; X++) {
    if ((unsigned)X >= (unsigned)W || (unsigned)Y >= (unsigned)H) continue;
    const float v = (Y + 0.5f - y) / (r * 1.2f), u = (X + 0.5f - x) / r / (1 - 0.16f * std::max(0.f, v)), d = u * u + v * v; if (d > 1) continue;
    const float z = sqrtf(1 - d), l = -0.45f * u - 0.55f * v + 0.62f * z, back = std::max(0.f, 0.6f * u + 0.6f * v - 0.42f) * 1.5f;   // light shines through on the far side
    uint32_t k = l < 0.5f ? mix(mix(c, 0x0A0528, 0.66f), c, constrain(l * 1.7f + 0.15f, 0.f, 1.f)) : mix(c, 0xFFFFFF, (l - 0.5f) * 0.5f); k = mix(k, mix(c, 0xFFFFFF, 0.35f), std::min(1.f, back));
    const float a = u + 0.4f, b = v + 0.45f; if (a * a * 1.6f + b * b + a * b * 1.2f < 0.045f) k = 0xFFFFFF;
    px(X, Y, k);
  }
  px(x, y + r * 1.22f, c); px(x - 1, y + r * 1.22f + 1, c); px(x + 1, y + r * 1.22f + 1, mix(c, 0, 0.4f));
}
static void scBalloons(uint32_t f) {
  const float t = f * 0.03f;
  static const uint32_t DAY[] = {0x0A3CA0, 0x1E6EDC, 0x5AAAFF, 0xAADCFF};
  scSky(DAY, 4, 0, H);
  skCloud(fmodf(t * 2.2f + 30, 200) - 36, 62, 0, 1, 2, t, SK_WHITE, 0, W - 1, nullptr); skCloud(fmodf(t * 2.2f + 135, 200) - 36, 40, 5, 0.75f, 4, t, SK_WHITE, 0, W - 1, nullptr);
  for (int i = 0; i < 13; i++) {                   // far ones first
    if (i == 10 && !scAlone) {
      const float q = scFract(t / 17 + 0.3f) - 0.5f; const int x = 64 + lroundf(7 * scWave(t * 0.45f)), y = 38 - lroundf(q * 60 + q * q * q * 460);   // it lingers in the middle
      if (y > -24 && y < 100) {
        static const int8_t B[][3] = {{-10, -25, 2}, {10, -26, 3}, {0, -33, 0}, {-5, -19, 1}, {6, -20, 5}};
        for (auto &b : B) for (int k = 0; k < 20; k++) { const float u = k / 20.f; px(x + b[0] * u + 0.5f, y + 3 + (b[1] + 5) * u, 0xDCE1F0); }
        for (auto &b : B) scBalloon(x + b[0] + scWave(t * 1.4f + b[0]), y + b[1], 6.4f, PARTY[b[2]], t, 0);
        scBuddy(x - 10, y, f, 0, (int)(t / 1.5f) % 3 ? BS_WALK_EYES : BS_WALK_EYES_UP, BS_WALK_GRIN, false, true);
      }
    }
    const float r = i < 5 ? 3 + scHash(i, 1) * 1.5f : i < 10 ? 6 + scHash(i, 1) * 2 : 9 + scHash(i, 1) * 2, road = 100 + r * 2, go = t * (r * 1.25f) + scHash(i, 2) * road; const int lap = go / road; const float y = 76 + r - (go - lap * road); float x = scHash(i, lap + 5) * 128; if (i > 9) x = i & 1 ? x * 0.28f : 128 - x * 0.28f;
    const uint32_t c = PARTY[(i + lap) % 7]; scBalloon(x + 3 * scWave(t * 0.8f + i * 2), y, r, i < 5 ? mix(c, 0x3C82E6, 0.35f) : c, t + i, r * 2);
  }
}

// ---- Sparkle: glitter that flares up in gold, silver and rose ----
static void scSparkle(uint32_t f) {
  const float t = f * 0.03f; static const uint32_t T[] = {0xFFC83C, 0xFFFFFF, 0xFFE696, 0xFF96C8, 0xA0D2FF};
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {   // fine dust: every grain lights up when the light sweeps over it
    const int h = skHash(x, y, 3); const float w = scWave((x + y * 0.6f) * 0.045f - t * 1.5f + 1.2f * scWave(y * 0.06f + t * 0.4f)), g = h < 60 ? std::max(0.f, w) * std::max(0.f, scWave(t * (3 + h % 5) + h)) : 0;
    const uint32_t c = scBlend(0x08030F, 0x320F3C, std::max(0.f, w) * 205); px(x, y, g > 0 ? scBlend(c, T[h % 5], g * 256) : c);
  }
  for (int i = 0; i < 24; i++) {                   // the big ones: four long points and four short
    const float go = t * (0.45f + 0.3f * scHash(i, 1)) + scHash(i, 2); const int lap = go; const float q = go - lap, s = sinf(q * SC_PI), r = (3 + 8 * scHash(i, 3) * scHash(i, 3)) * s * s; const int x = scHash(i, lap % 97 + 5) * 128, y = scHash(i, lap % 89 + 105) * 64; const uint32_t c = T[i % 5];
    for (int k = 1; k <= r; k++) { const float a = 1 - k / (r + 1); for (int j = 0; j < 4; j++) { const int dx = (int[]){1, -1, 0, 0}[j], dy = (int[]){0, 0, 1, -1}[j]; scMix(x + dx * k, y + dy * k, mix(c, 0xFFFFFF, a * 0.6f), a); if (k < r * 0.38f) scMix(x + dx * k - dy * k, y + dy * k + dx * k, c, a * 0.8f); } }
    if (s > 0.3f) px(x, y, 0xFFFFFF); if (r > 4) for (int j = 0; j < 4; j++) px(x + (int[]){1, -1, 0, 0}[j], y + (int[]){0, 0, 1, -1}[j], 0xFFFFFF);
  }
}

// Draws effect fx as a scene; false = there is none. alone: this item wants no buddy.
static bool scScene(uint8_t fx, uint32_t f, bool alone) {
  scAlone = alone || noBuddy;
  switch (fx) {
    case FX_FISH: scSea(f); return true;
    case FX_SNOWGLOBE:                             // (its own on a Waveshare)
    case FX_SNOW: scSnow(f); return true;
    case FX_HEARTS: scHearts(f); return true;
    case FX_CONFETTI: scConfetti(f); return true;
    case FX_STARS: scSpace(f); return true;
    case FX_RAIN: scRain(f); return true;
    case FX_FLAG: scFlag(f); return true;
    case FX_FIREWORKS: scTown(f); return true;
    case FX_BATS: scNight(f); return true;
    case FX_BUNNY: scMeadow(f); return true;
    case FX_BALLOONS: scBalloons(f); return true;
    case FX_SPARKLE: scSparkle(f); return true;
  }
  return false;
}
#else
static bool scScene(uint8_t, uint32_t, bool) { return false; }
#endif
