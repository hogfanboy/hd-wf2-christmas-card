// The sun and the clouds, worked out LED by LED for every picture instead of stored: a boiling ball of fire whose rays
// lick outward, and clouds of many round billows that keep rising, lit from the side the sun is on.
static uint8_t wxAlpha = 255;                      // under 255: icons are drawn see-through (one sky melting into the next)
static int wxClipY = H;                            // icons draw nothing from this row down (a sun coming up from behind it)
static uint8_t skHash(int x, int y, int z) { uint32_t h = x * 374761393u + y * 668265263u + z * 1274126177u; h = (h ^ (h >> 13)) * 1274126177u; return (h ^ (h >> 16)) >> 8; }
static float skNoise(float x, float y, float z) {   // smooth noise, 0..1
  const int X = floorf(x), Y = floorf(y), Z = floorf(z);
  auto sm = [](float f) { return f * f * (3 - 2 * f); };
  const float u = sm(x - X), v = sm(y - Y), w = sm(z - Z); float r[2];
  for (int k = 0; k < 2; k++) {
    const float a = skHash(X, Y, Z + k), b = skHash(X + 1, Y, Z + k), c = skHash(X, Y + 1, Z + k), d = skHash(X + 1, Y + 1, Z + k);
    const float p = a + (b - a) * u, q = c + (d - c) * u; r[k] = p + (q - p) * v;
  }
  return (r[0] + (r[1] - r[0]) * w) / 255;
}
static uint32_t skRamp(const uint32_t *c, int n, float v) {   // v 0..1 along n colors
  v = constrain(v, 0.f, 1.f) * (n - 1); const int i = std::min((int)v, n - 2); return mix(c[i], c[i + 1], v - i);
}
// The sun: R = its ball, the rays reach out to about twice that. t in seconds.
static void skSun(float cx, float cy, float R, float t) {
  static const uint32_t BALL[] = {0xE65000, 0xFF7D00, 0xFFA514, 0xFFC832, 0xFFE66E, 0xFFFAC8}, RAY[] = {0xFFD746, 0xFFBE28, 0xFF9600, 0xFF6E00};
  const bool small = R < 7; const int N = small ? 8 : 12, M = R * 2.2f + 2;
  const float seg = 2 * PI / N, ct = cosf(t * 0.15f), st = sinf(t * 0.15f), f = R / 3.1f, reach = R * (small ? 1.05f : 0.98f);
  float len[12];
  for (int i = 0; i < N; i++) len[i] = reach * (i & 1 ? 0.56f : 0.95f) * (1 + 0.13f * sinf(t * 2.6f + i * 2.4f) + 0.09f * sinf(t * 4.1f + i * 4));
  for (int Y = floorf(cy) - M; Y <= cy + M && Y < wxClipY; Y++) for (int X = floorf(cx) - M; X <= cx + M; X++) {
    const float x = X + 0.5f - cx, y = Y + 0.5f - cy, d = sqrtf(x * x + y * y);
    if (d <= R) {                                  // the ball turns, its surface boils, the rim is a deeper orange
      const float u = x / R, v = y / R, z = sqrtf(std::max(0.f, 1 - u * u - v * v)), a = (u * ct + z * st) * f, b = v * f, c = (z * ct - u * st) * f;
      const float n = skNoise(a + 9, b + 9, c + t * 0.4f + 9) * 0.55f + skNoise(a * 1.9f + 30, b * 1.9f + 30, c * 1.9f + t * 0.8f + 30) * 0.45f;
      wxPx(X, Y, skRamp(BALL, 6, (n - 0.5f) * 1.35f + (small ? 0.02f + 0.8f * z : 0.1f + 0.68f * z)));
      continue;
    }
    const float e = d - R; if (e > reach * 1.2f) continue;
    const float k = e / reach, a = atan2f(y, x) + t * 0.12f + (small ? 0.07f : 0.13f) * sinf(k * 4 - t * 3.2f) * k + 20 * PI;   // the rays sway like flames
    const int i = (int)lroundf(a / seg); const float off = fabsf(a - i * seg) * d, l = len[i % N];
    if (e >= l) continue;
    const float hw = PI * (R + 0.5f) / N * (small ? (i & 1 ? 0.55f : 0.75f) : i & 1 ? 0.8f : 1.0f) * powf(1 - e / l, 0.8f) + 0.3f;
    if (off < hw) wxPx(X, Y, skRamp(RAY, 4, e / l));
  }
}
// ---- Clouds ----
enum { SK_WHITE, SK_GRAY, SK_RAIN, SK_STORM, SK_FLASH };
static const uint32_t SK_TONE[][5] = {               // from the shade to the light
  {0x4B5E94, 0x8094C0, 0xB7C5E2, 0xF2F6FF, 0xFFFFFF}, {0x3C4664, 0x5F6C8E, 0x8996B2, 0xB4BED2, 0xD2DAE6},
  {0x3A486C, 0x5E6F96, 0x8C9BBE, 0xBEC8DC, 0xE1E8F2}, {0x282C56, 0x424878, 0x6A70A0, 0xA0A6C8, 0xCDD2E6}, {0x7878C8, 0xAAAFEB, 0xDCE1FF, 0xFFFFFF, 0xFFFFF0}};
// Cloud number shape (0-3, 4-7 mirrored) of about 38 x 21 LEDs at size 1; its flat bottom is at row base, only columns lo-hi are drawn.
// sun: middle and radius of a sun beside it (or null): the cloud is golden there.
static void skCloud(float cx, float base, int shape, float size, int id, float t, uint8_t tone, int lo, int hi, const float *sun) {
  static const int8_t DOME[4][5][3] = {              // half LEDs: middle, height above the bottom, radius
    {{-27, 8, 11}, {-12, 18, 14}, {8, 23, 16}, {25, 11, 12}, {4, 8, 13}}, {{-28, 9, 10}, {-14, 15, 13}, {6, 20, 16}, {22, 14, 12}, {32, 6, 8}},
    {{-29, 8, 10}, {-15, 18, 13}, {2, 13, 14}, {16, 22, 15}, {30, 9, 10}}, {{-25, 11, 13}, {-7, 22, 15}, {12, 18, 13}, {27, 9, 11}, {2, 7, 13}}};
  struct Puff { float x, y, z, r; } p[52]; int n = 0;
  float top = 0; const int kids = size < 0.7f ? 5 : 9;
  for (int i = 0; i < 5; i++) {
    const int8_t *q = DOME[shape & 3][i];
    const float r = q[2] * size / 2 * (1 + 0.04f * sinf(t * 2 + i * 2 + id)), x = (shape & 4 ? -q[0] : q[0]) * size / 2, y = -q[1] * size / 2;
    p[n++] = {x, y, 0, r * 0.93f}; top = std::min(top, y - r);
    for (int k = 0; k < kids; k++) {                 // billows: each swells up in front, rolls over the dome and sinks behind it
      const float ph = fmodf(k * 0.618f + i * 0.37f + id * 0.21f + t * (0.07f + 0.024f * ((k * 7 + i) % 3)), 1.f), el = -0.5f + ph * 2.3f;
      const float az = (skHash(k, i, id) / 127.5f - 1) * 1.45f, g = std::min(1.f, sinf(ph * PI) * 1.8f), rr = r * 0.5f * (0.75f + 0.5f * skHash(i, k, id + 9) / 255.f) * g;
      if (rr < 0.6f) continue;
      p[n++] = {x + sinf(az) * cosf(el) * r * 0.8f, y - sinf(el) * r * 0.8f, cosf(az) * cosf(el) * r * 0.8f, rr};
    }
  }
  const float lx = sun ? (sun[0] < cx ? -0.4f : 0.4f) : -0.25f, ly = -0.85f;
  const int half = 20 * size + 2, y1 = std::min((int)lroundf(base), wxClipY);
  for (int Y = std::max(0, (int)floorf(base + top) - 2); Y < y1; Y++) for (int X = std::max(lo, (int)(cx - half)); X <= std::min(hi, (int)(cx + half)); X++) {
    const float x = X + 0.5f - cx, y = Y + 0.5f - base; float best = -99, l = 0;
    for (int i = 0; i < n; i++) {
      const float a = x - p[i].x, b = y - p[i].y; float q = p[i].r * p[i].r - a * a - b * b; if (q <= 0) continue;
      q = sqrtf(q); if (p[i].z + q > best) { best = p[i].z + q; l = (a * lx + b * ly + q * 0.45f) / p[i].r; }
    }
    if (best < -90) continue;
    const float v = 0.3f + 0.68f * l + 0.34f * (y / top - 0.5f);
    uint32_t c = skRamp(SK_TONE[tone], 5, v);
    if (sun) { const float d = hypotf(X + 0.5f - sun[0], Y + 0.5f - sun[1]) - sun[2], g = 1 - fabsf(d) / (sun[2] * 0.8f); if (g > 0) c = mix(c, v > 0.5f ? 0xFFF0BE : 0xF0B47D, g * (size < 0.7f ? 0.45f : 0.75f)); }
    wxPx(X, Y, c);
  }
}
