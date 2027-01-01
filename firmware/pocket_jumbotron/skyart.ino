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
// The sun: R = its ball, the rays reach out to about twice that (rays: longer or shorter, 1 = as they are). t in seconds.
static void skSunDraw(float cx, float cy, float R, float t, float rays, bool calm) {
  static const uint32_t BALL[] = {0xE65000, 0xFF7D00, 0xFFA514, 0xFFC832, 0xFFE66E, 0xFFFAC8}, RAY[] = {0xFFD746, 0xFFBE28, 0xFF9600, 0xFF6E00};
  const bool small = R < 7; const int N = small ? 8 : 12;
  const float seg = 2 * PI / N, spin = calm ? 0.56f : 0.15f, boil = calm ? 0.64f : 0.4f, ct = cosf(t * spin), st = sinf(t * spin), f = R / 3.1f, reach = R * (small ? 1.05f : 0.98f) * rays, sway = calm ? 0 : small ? 0.07f : 0.13f;
  float len[12], far = 0;
  for (int i = 0; i < N; i++) {
    len[i] = calm ? reach * (0.86f + 0.14f * sinf(t * 2.4f + (i & 1) * PI)) : reach * (i & 1 ? 0.56f : 0.95f) * (1 + 0.13f * sinf(t * 2.6f + i * 2.4f) + 0.09f * sinf(t * 4.1f + i * 4));
    far = std::max(far, len[i]);
  }
  far += R; const int M = far + 1;
  for (int Y = std::max(0, (int)floorf(cy) - M); Y <= cy + M && Y < wxClipY; Y++) for (int X = floorf(cx) - M; X <= cx + M; X++) {
    const float x = X + 0.5f - cx, y = Y + 0.5f - cy, dd = x * x + y * y;
    if (dd >= far * far) continue;
    if (dd <= R * R) {                             // the ball turns, its surface boils, the rim is a deeper orange
      const float u = x / R, v = y / R, z = sqrtf(1 - dd / (R * R)), a = (u * ct + z * st) * f, b = v * f, c = (z * ct - u * st) * f;
      const float n = skNoise(a + 9, b + 9, c + t * boil + 9) * 0.55f + skNoise(a * 1.9f + 30, b * 1.9f + 30, c * 1.9f + t * boil * 2 + 30) * 0.45f;
      wxPx(X, Y, skRamp(BALL, 6, (n - 0.5f) * 1.35f + (small ? 0.02f + 0.8f * z : 0.1f + 0.68f * z)));
      continue;
    }
    const float d = sqrtf(dd), e = d - R, k = e / reach, a = atan2f(y, x) + t * (calm ? 0.4f : 0.12f) + sway * sinf(k * 4 - t * 3.2f) * k + 20 * PI;   // the rays sway like flames
    const int i = (int)(a / seg + 0.5f); const float l = len[i % N], q = 1 - e / l;
    if (q <= 0) continue;
    const float hw = PI * (R + 0.5f) / N * (calm ? 0.6f : small ? (i & 1 ? 0.55f : 0.75f) : i & 1 ? 0.8f : 1.0f) * q * (1.25f - 0.25f * q) + (calm ? 0.5f : 0.3f);
    if (fabsf(a - i * seg) * d < hw) wxPx(X, Y, skRamp(RAY, 4, 1 - q));
  }
}
static void skSun(float cx, float cy, float R, float t, float rays) { skSunDraw(cx, cy, R, t, rays, false); }
// For small places next to other pictures (12 hours, 5 days): eight short, even rays that turn slowly.
static void skSunCalm(float cx, float cy, float R, float t, float rays) { skSunDraw(cx, cy, R, t, rays, true); }
// ---- The sky's own colors behind a picture ----
// Three stops, top to horizon. SK_DAY: 0 clear, 1 cloudy or fog, 2 rain, 3 snow, 4 thunderstorm.
static const uint32_t SK_DAY[5][3] = {{0x50A0E9, 0x7DC6FA, 0xBEE9FF},   // (Hog picked these blues on the panel)
  {0x141A26, 0x263042, 0x404C62}, {0x0E141A, 0x1E2A32, 0x34464E}, {0x282E3A, 0x444C5C, 0x687284}, {0x08080E, 0x16161E, 0x2A2A34}};
// A clear evening, m minutes after sunset (a sunrise is its mirror): day blue, a touch of orange, violet, navy, black.
// From violet on, top and horizon are the same color, so the dark steps run straight up (no rings).
static uint32_t skEve(float m, int q) {
  static const int8_t AT[7] = {-84, -48, -18, 6, 30, 54, 78};
  static const uint32_t E[7][3] = {{0x50A0E9, 0x7DC6FA, 0xBEE9FF}, {0x3C8CE6, 0x6EAAF5, 0xBED7FA}, {0x376ED2, 0x8282E1, 0xFFBE82},
    {0x284BAA, 0x6450B4, 0xE6785A}, {0x322D8C, 0x322D8C, 0x322D8C}, {0x0F195A, 0x0F195A, 0x0F195A}, {0, 0, 0}};
  int n = 0; while (n < 5 && m >= AT[n + 1]) n++;
  return mix(E[n][q], E[n + 1][q], budClamp((m - AT[n]) / (AT[n + 1] - AT[n])));
}
// Rows y0 to y1 - 1, columns x0 to x1 - 1, corners rounded by r.
static void skSky(int x0, int x1, int y0, int y1, const uint32_t *c, int r) {
  for (int y = y0; y < y1; y++) {
    const float v = (y - y0) * 2.0f / (y1 - 1 - y0); const int q = v < 1 ? 0 : 1; const uint32_t rgb = mix(c[q], c[q + 1], v - q);
    for (int x = x0; x < x1; x++) {
      const int dx = r - std::min(x - x0, x1 - 1 - x), dy = r - std::min(y - y0, y1 - 1 - y);
      if (dx <= 0 || dy <= 0 || dx * dx + dy * dy <= r * r + 1) px(x, y, rgb);
    }
  }
}
// The sky's last rows (5 up to y1) melt into the black below.
static void skyFade(int y1) {
  static const uint8_t K[5] = {214, 166, 112, 62, 24};
  for (int q = 0; q < 5; q++) { uint8_t *p = canvas[y1 - 5 + q][0]; for (int i = 0; i < W * 3; i++) p[i] = p[i] * K[q] >> 8; }
}
// The now screen's cloud throws a soft shadow on the sky, 3 LEDs to the lower right: ck.on = where the cloud was one picture
// (40 ms) ago, so the shadow can be drawn before it. Bit x of row y, the first 48 rows and columns; rec: skCloud notes it.
static struct { uint64_t on[48]; bool rec; } ck;
static void cloudShadow(int y1) {
  for (int y = 2; y < y1; y++) {
    uint64_t r[3], any = 0;
    for (int j = 0; j < 3; j++) { r[j] = y + j < 4 ? 0 : ck.on[y - 4 + j] << 2; any |= r[j] | r[j] << 1 | r[j] << 2; }   // bits x - 4 to x - 2
    any &= ~ck.on[y];                              // (the cloud itself covers the rest)
    for (int x = 2; x < 54; x++) if (any >> x & 1) {
      int n = 0; for (int j = 0; j < 3; j++) n += __builtin_popcount((uint32_t)((r[j] << 2) >> x) & 7);
      for (int k = 0; k < 3; k++) canvas[y][x][k] = canvas[y][x][k] * (14 - n) / 14;
    }
  }
}
// ---- Clouds ----
// A cloud's billows: about 40 x 20 LEDs at size 1, shape 0-3 (4-7 = mirrored), its flat bottom at row base, only columns lo to
// hi. put gets every LED with how much light falls on it (0 = deep shade, 1 = full light); lx: the side the light is on;
// tall: under 1 = flatter; kids: small billows on each big one (0 = as many as suit the size, -1 = none: quick to draw).
static void skBillows(float cx, float base, int shape, float size, float tall, int id, float t, int lo, int hi, float lx, const std::function<void(int, int, float)> &put, int kids = 0) {
  static const int8_t DOME[4][5][3] = {              // half LEDs: middle, height above the bottom, radius
    {{-27, 8, 11}, {-12, 18, 14}, {8, 23, 16}, {25, 11, 12}, {4, 8, 13}}, {{-28, 9, 10}, {-14, 15, 13}, {6, 20, 16}, {22, 14, 12}, {32, 6, 8}},
    {{-29, 8, 10}, {-15, 18, 13}, {2, 13, 14}, {16, 22, 15}, {30, 9, 10}}, {{-25, 11, 13}, {-7, 22, 15}, {12, 18, 13}, {27, 9, 11}, {2, 7, 13}}};
  struct Puff { float x, y, z, r; } p[50]; int n = 0;
  float top = 0; if (!kids) kids = size < 0.7f ? 5 : 9;
  for (int i = 0; i < 5; i++) {
    const int8_t *q = DOME[shape & 3][i];
    const float r = q[2] * size / 2 * (1 + 0.04f * sinf(t * 2 + i * 2 + id)), x = cx + (shape & 4 ? -q[0] : q[0]) * size / 2, y = -q[1] * size / 2;
    p[n++] = {x, y, 0, r * 0.93f}; top = std::min(top, (y - r) * tall);
    for (int k = 0; k < kids; k++) {                 // billows: each swells up in front, rolls over the dome and sinks behind it
      const float ph = fmodf(k * 0.618f + i * 0.37f + id * 0.21f + t * (0.07f + 0.024f * ((k * 7 + i) % 3)), 1.f), el = -0.5f + ph * 2.3f, out = r * 0.8f;
      const float az = (skHash(k, i, id) / 127.5f - 1) * 1.45f, rr = r * 0.5f * (0.75f + 0.5f * skHash(i, k, id + 9) / 255.f) * std::min(1.f, sinf(ph * PI) * 1.8f);
      if (rr >= 0.6f) p[n++] = {x + sinf(az) * cosf(el) * out, y - sinf(el) * out, cosf(az) * cosf(el) * out, rr};
    }
  }
  const int half = 21 * size + 3, x0 = std::max(lo, (int)(cx - half)), x1 = std::min(std::min(hi, (int)(cx + half)), x0 + 63), y1 = std::min((int)lroundf(base), wxClipY);
  float deep[64], light[64];                       // one row: the ball that sticks out furthest in every column
  for (int Y = std::max(0, (int)floorf(base + top) - 2); Y < y1; Y++) {
    for (int i = 0; i <= x1 - x0; i++) deep[i] = -99;
    for (int i = 0; i < n; i++) {
      const float r = p[i].r, b = (Y + 0.5f - base) / tall - p[i].y, w2 = r * r - b * b; if (w2 <= 0) continue;
      const float w = sqrtf(w2), px_ = p[i].x - 0.5f;
      for (int X = std::max(x0, (int)ceilf(px_ - w)), e = std::min(x1, (int)floorf(px_ + w)); X <= e; X++) {
        const float a = X - px_, z = sqrtf(std::max(0.f, w2 - a * a));
        if (p[i].z + z > deep[X - x0]) { deep[X - x0] = p[i].z + z; light[X - x0] = (a * lx - b * 0.85f + z * 0.45f) / r; }
      }
    }
    const float high = 0.13f + 0.34f * (Y + 0.5f - base) / top;   // darker toward the bottom
    for (int i = 0; i <= x1 - x0; i++) if (deep[i] > -90) put(x0 + i, Y, high + 0.68f * light[i]);
  }
}
enum { SK_WHITE, SK_GRAY, SK_RAIN, SK_STORM, SK_FLASH, SK_NIGHT, SK_SKY, SK_SKYRAIN };
// sun: middle and radius of a sun beside the cloud (or null): it is golden there.
static void skCloud(float cx, float base, int shape, float size, int id, float t, uint8_t tone, int lo, int hi, const float *sun) {
  static const uint32_t TONE[][5] = {                // from the shade to the light
    {0x4B5E94, 0x8094C0, 0xB7C5E2, 0xF2F6FF, 0xFFFFFF}, {0x3C4664, 0x5F6C8E, 0x8996B2, 0xB4BED2, 0xD2DAE6}, {0x3A486C, 0x5E6F96, 0x8C9BBE, 0xBEC8DC, 0xE1E8F2},
    {0x282C56, 0x424878, 0x6A70A0, 0xA0A6C8, 0xCDD2E6}, {0x7878C8, 0xAAAFEB, 0xDCE1FF, 0xFFFFFF, 0xFFFFF0}, {0x3C4B9B, 0x5566AF, 0x6E82C3, 0x96AAE1, 0xBECDF5},
    {0x7D9BD7, 0xA5BEE8, 0xCDDCF5, 0xF5F8FF, 0xFFFFFF}, {0x5F78A5, 0x7D94BC, 0xA0B4D2, 0xC8D4E6, 0xE6ECF5}};   // the last three on a blue sky (xlive.ino): no dark spots in the digits
  skBillows(cx, base, shape, size, 1, id, t, lo, hi, !sun ? -0.25f : sun[0] < cx ? -0.4f : 0.4f, [&](int X, int Y, float v) {
    uint32_t c = skRamp(TONE[tone], 5, v);
    if (sun) {
      const float g = 1 - fabsf(hypotf(X + 0.5f - sun[0], Y + 0.5f - sun[1]) - sun[2]) / (sun[2] * 0.8f);
      if (g > 0) c = mix(c, v > 0.5f ? 0xFFF0BE : 0xF0B47D, g * (size < 0.7f ? 0.45f : 0.75f));
    }
    wxPx(X, Y, c);
    if (ck.rec && (unsigned)X < 48 && (unsigned)Y < 48) ck.on[Y] |= 1ULL << X;
  });
}
