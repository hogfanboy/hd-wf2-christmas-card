// ---------- Weather time-lapse (weather screen "timelapse"): the next 24 hours as a soft little landscape ----------
// Gradient sky through dawn, day, dusk and night; a glowing sun and moon (today's phase) on arcs from the real sunrise
// and sunset; soft clouds that drift with the wind and fade in and out; two layers of hills, a tree and a house whose
// window glows at night; fine rain and snow, fog, lightning. The weather blends smoothly from hour to hour, drawn
// with sub-pixel blending (pushed with the dark-shade dither). web/app/3-weather.js sceneAt/drawTimelapse are a copy
// for the phone preview: change both.
static uint32_t scHash(uint32_t x) { x *= 0x9E3779B1u; x ^= x >> 15; x *= 0x85EBCA77u; x ^= x >> 13; return x; }
static float scClamp(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static uint32_t scDim(uint32_t c, float k) { return mix(0, c, std::min(1.0f, k)); }
static ScState scState(int c) {                   // what a weather code looks like
  int k = wxKind(c);
  ScState s = {0, 0, 0, 0, 0, 0, 0};
  if (c == 1) { s.cover = 0.05f; s.clouds = 1.5f; }
  else if (k == WX_PARTLY) { s.cover = 0.25f; s.clouds = 3.5f; }
  else if (k == WX_CLOUD) { s.cover = 0.8f; s.clouds = 7; s.dark = 0.3f; }
  else if (k == WX_FOG) { s.cover = 0.7f; s.clouds = 4; s.dark = 0.2f; s.fog = 1; }
  else if (k == WX_SNOW) { s.cover = 0.8f; s.clouds = 7; s.dark = 0.3f; s.snow = c == 73 ? 0.6f : (c == 75 || c == 86) ? 1 : 0.35f; }
  else if (k == WX_RAIN || k == WX_STORM) {
    s.cover = 0.85f; s.clouds = 7; s.dark = 0.6f;
    s.rain = (c >= 51 && c <= 57) ? 0.25f : (c == 63 || c == 81) ? 0.65f : (c == 65 || c == 82 || c == 66 || c == 67) ? 1 : 0.45f;
    if (k == WX_STORM) { s.storm = 1; s.dark = 0.9f; s.rain = 0.9f; s.cover = 0.95f; }
  }
  return s;
}
static void scPx(int x, int y, uint32_t c, float a) {   // blend c over the pixel, a = 0..1
  if ((unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H || a <= 0) return;
  if (a > 1) a = 1;
  uint8_t *p = canvas[y][x];
  p[0] += (int)((((int)(c >> 16) & 255) - p[0]) * a); p[1] += (int)((((int)(c >> 8) & 255) - p[1]) * a); p[2] += (int)((((int)c & 255) - p[2]) * a);
}
static void scAdd(int x, int y, uint32_t c, float a) {  // add light
  if ((unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H || a <= 0) return;
  uint8_t *p = canvas[y][x];
  p[0] = std::min(255, p[0] + (int)(((c >> 16) & 255) * a)); p[1] = std::min(255, p[1] + (int)(((c >> 8) & 255) * a)); p[2] = std::min(255, p[2] + (int)((c & 255) * a));
}
static void scSplat(float x, float y, uint32_t c, float a) {   // a dot at a sub-pixel position, over 4 pixels
  int x0 = floorf(x), y0 = floorf(y); float fx = x - x0, fy = y - y0;
  scPx(x0, y0, c, a * (1 - fx) * (1 - fy)); scPx(x0 + 1, y0, c, a * fx * (1 - fy)); scPx(x0, y0 + 1, c, a * (1 - fx) * fy); scPx(x0 + 1, y0 + 1, c, a * fx * fy);
}
static void scGlow(float cx, float cy, float r, uint32_t c, float a) {   // soft round glow
  for (int y = floorf(cy - r); y <= cy + r; y++) for (int x = floorf(cx - r); x <= cx + r; x++) {
    float d = sqrtf((x - cx) * (x - cx) + (y - cy) * (y - cy)) / r;
    if (d < 1) scAdd(x, y, c, a * (1 - d) * (1 - d));
  }
}
// Smooth-edged disc. moonK > -2: the moon's phase (k = cos of the phase angle; waxing = lit on the right; south flips).
static void scDisc(float cx, float cy, float r, uint32_t c, float a, float moonK, bool waxing, bool south) {
  for (int y = floorf(cy - r - 1); y <= cy + r + 1; y++) for (int x = floorf(cx - r - 1); x <= cx + r + 1; x++) {
    float dx = x - cx, dy = y - cy, e = scClamp(r + 0.5f - sqrtf(dx * dx + dy * dy), 0, 1);
    if (e <= 0) continue;
    uint32_t col = c;
    if (moonK > -2) {
      float ek = moonK * sqrtf(std::max(0.0f, r * r - dy * dy)), xs = south ? -dx : dx;
      col = mix(0x141820, c, scClamp(waxing ? xs - ek + 0.5f : -ek - xs + 0.5f, 0, 1));
    }
    scPx(x, y, col, a * e);
  }
}
static float scFarHill(float x) { return 43 - 3 * sinf(x * 0.06f + 1) - 2 * sinf(x * 0.021f + 3); }
static float scHillF(float x) { return 54 - 4 * sinf(x * 0.045f + 0.6f) - 2 * sinf(x * 0.11f); }
static void scRect(int x, int y, int rw, int rh, uint32_t c) { for (int j = 0; j < rh; j++) for (int i = 0; i < rw; i++) scPx(x + i, y + j, c, 1); }
static void sceneAt(const ScState &s, float m, float temp, float snowGround, uint32_t f, const String &corner) {
  float sr = wx.sunrise >= 0 ? wx.sunrise : 400, ss = wx.sunset > sr ? wx.sunset : 1000;
  float light = scClamp((std::min(m - sr, ss - m) + 35) / 70, 0, 1);
  float glow = std::max(0.0f, 1 - std::min(fabsf(m - sr), fabsf(m - ss)) / 60) * (1 - s.cover * 0.8f);
  uint32_t cyc = f / 60, ph = f % 60;             // lightning: a flash every 2-4 s in storms, fading over 8 frames
  float flash = s.storm > 0.5f && (scHash(cyc) & 1) && ph < 8 ? (1 - ph / 8.0f) * s.storm : 0;
  // sky
  uint32_t top = mix(0x010208, 0x1550C0, light), hor = mix(0x0A1230, 0x78B4F0, light);
  uint32_t grey = mix(0x07090D, mix(0x6E7A8A, 0x2E3440, s.dark), light), greyH = mix(0x0C0F16, mix(0x96A0AE, 0x485060, s.dark), light);
  top = mix(top, grey, s.cover); hor = mix(hor, greyH, s.cover);
  hor = mix(hor, 0xFF7A30, glow * 0.85f); top = mix(top, 0x3A2A80, glow * 0.5f);
  float sunX = -99, sunY = 0, sunA = 0, moonX = -99, moonY = 0, moonA = 0;
  if (m > sr - 25 && m < ss + 25) {
    float fr = (m - sr) / (ss - sr), alt = sinf(scClamp(fr, 0, 1) * 3.14159f);
    sunX = 4 + fr * 120; sunY = 52 - alt * 40; sunA = 1 - s.cover * 0.9f;
  } else {
    float fr = fmodf(fmodf(m - ss, 1440) + 1440, 1440) / (sr + 1440 - ss);
    if (fr <= 1) { moonX = 4 + fr * 120; moonY = 50 - sinf(fr * 3.14159f) * 36; moonA = 1 - s.cover * 0.9f; }
  }
  for (int y = 0; y < H; y++) {
    float t = std::min(1.0f, y / 48.0f);
    uint32_t c = mix(top, hor, t * t * (3 - 2 * t));
    uint8_t r = c >> 16, g = c >> 8, b = c;
    for (int x = 0; x < W; x++) { canvas[y][x][0] = r; canvas[y][x][1] = g; canvas[y][x][2] = b; }
  }
  if (glow > 0.05f && sunX > -50) scGlow(sunX, 50, 40, 0xFF6020, glow * 0.45f);
  float starA = (1 - light) * (1 - s.cover);
  if (starA > 0.02f) for (int i = 0; i < 40; i++) {
    uint32_t h = scHash(i + 7);
    scPx(h % W, (h >> 8) % 42, 0xFFFFFF, starA * (0.25f + 0.75f * sin8(f * 3 + i * 37) / 255) * (0.4f + ((h >> 20) & 7) / 12.0f));
  }
  if (sunA > 0.02f) {
    scGlow(sunX, sunY, 18, 0xFFB040, 0.8f * sunA); scGlow(sunX, sunY, 8, 0xFFE080, 0.6f * sunA);
    scDisc(sunX, sunY, 4, mix(0xFF7020, 0xFFF4B0, scClamp((52 - sunY) / 15, 0, 1)), sunA, -9, true, false);
  }
  if (moonA > 0.02f) {
    const double SYN = 29.530588853;
    double age = timeValid() ? fmod((time(nullptr) - 947182440.0) / 86400.0, SYN) : 7;
    if (age < 0) age += SYN;
    float p = age / SYN, k = cosf(p * 6.2832f);
    scGlow(moonX, moonY, 11, 0x8090C0, 0.25f * moonA * (1 - fabsf(k)) + 0.08f * moonA);
    scDisc(moonX, moonY, 4.5f, 0xF4F0DC, moonA, k, p < 0.5f, wxLatNow < 0);
  }
  // far hills, misty
  float snowG = scClamp(s.snow * 2 + snowGround, 0, 1);
  uint32_t farC = mix(mix(mix(0x0A1410, 0x3C6E5A, light), hor, 0.45f), mix(mix(0x30364A, 0xC8D2E6, light), hor, 0.3f), snowG);
  for (int x = 0; x < W; x++) { float hy = scFarHill(x); int y0 = floorf(hy); scPx(x, y0, farC, 1 - (hy - y0)); for (int y = y0 + 1; y < H; y++) scPx(x, y, farC, 1); }
  // clouds: soft puffs, lighter on top, fading in and out as the sky fills
  float wind = isnan(wx.wind) ? 5 : wxF() ? wx.wind * 1.609f : wx.wind;
  int dir = wx.windDir >= 0 && sinf(wx.windDir * 0.01745f) > 0.2f ? -1 : 1;
  float pps = std::min(10.0f, 1.2f + wind * 0.12f), lit = 0.25f + 0.75f * light + flash * 0.6f;
  uint32_t cTop = mix(mix(0xF4F6FA, 0x8A92A0, s.dark), 0xFFC090, glow * 0.5f), cBot = mix(mix(0xB8C2D0, 0x3A404C, s.dark), 0xB06070, glow * 0.4f);
  static const int8_t BL[4][3] = {{-14, 2, 9}, {-2, -4, 12}, {12, 0, 10}, {22, 4, 7}};   // blobs, in half pixels
  for (int i = 0; i < 8; i++) {
    float a = scClamp(s.clouds - i, 0, 1);
    if (a <= 0) continue;
    float sz = 0.8f + ((scHash(i + 90) >> 4) % 10) / 12.0f, span = W + 60, sp = pps * (0.6f + 0.12f * (i % 4));
    float cx = fmodf(fmodf((scHash(i + 50) % (W + 60)) + dir * (float)f * sp / 25, span) + span, span) - 30, cy = 7 + (i * 7) % 18 - i % 2;
    int x0 = floorf(cx - 13 * sz), x1 = ceilf(cx + 16 * sz), y0 = floorf(cy - 9 * sz), y1 = ceilf(cy + 5 * sz);
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
      float d = 0;
      for (int b = 0; b < 4; b++) {
        float dx = x - cx - BL[b][0] * 0.5f * sz, dy = (y - cy - BL[b][1] * 0.5f * sz) * 1.3f, e = BL[b][2] * 0.5f * sz - sqrtf(dx * dx + dy * dy);
        if (e > d) d = e;
      }
      float bottom = cy + 4 * sz - y;
      if (bottom < d) d = bottom;
      if (d <= 0) continue;
      float t = scClamp((y - (cy - 8 * sz)) / (12 * sz), 0, 1);
      scPx(x, y, scDim(mix(cTop, cBot, t), lit), a * scClamp(d / 1.6f, 0, 1) * 0.95f);
    }
  }
  if (flash > 0) {
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) scAdd(x, y, 0x5A5F78, flash);
    if (ph < 3) {
      int x = 20 + scHash(cyc * 3) % 88;
      for (int y = 16; y < scHillF(x); y++) {
        if (y % 3 == 0) x += (scHash(cyc + y) & 1) ? 1 : -1;
        scPx(x, y, 0xFFFFF0, 1); scAdd(x - 1, y, 0x8090FF, 0.4f); scAdd(x + 1, y, 0x8090FF, 0.4f);
      }
    }
  }
  // near hills, a tree and a house
  float gk = 0.2f + 0.8f * light;
  uint32_t gTop = scDim(mix(0x5AB43C, 0xFFFFFF, snowG), gk), gBot = scDim(mix(0x0E461A, 0x8C96AA, snowG), gk);
  for (int x = 0; x < W; x++) {
    float hy = scHillF(x); int y0 = floorf(hy);
    for (int y = y0; y < H; y++) scPx(x, y, mix(gTop, gBot, scClamp((y - hy) / 9, 0, 1)), y == y0 ? 1 - (hy - y0) : 1);
  }
  int tx = 22, ty = lroundf(scHillF(tx));
  for (int l = 0; l < 3; l++) for (int j = 0; j < 5; j++) {
    int half = j + l, y = ty - 15 + l * 4 + j;
    for (int x = -half; x <= half; x++) scPx(tx + x, y, scDim(snowG > 0.5f && j == 0 ? 0xF0F4FF : x < 0 ? 0x1E7832 : 0x145A26, gk), 1);
  }
  scPx(tx, ty - 1, scDim(0x6E461E, gk), 1); scPx(tx, ty - 2, scDim(0x6E461E, gk), 1);
  int hx = 94, hb = lroundf(scHillF(hx + 6));
  scRect(hx, hb - 8, 12, 8, scDim(0xC8A06E, gk)); scRect(hx + 8, hb - 8, 4, 8, scDim(0xA88050, gk));
  for (int j = 0; j < 6; j++) for (int x = j - 1; x <= 12 - j; x++) scPx(hx + x, hb - 9 - j, scDim(snowG > 0.5f && j >= 4 ? 0xF0F4FF : 0xB43228, gk), 1);
  scRect(hx + 9, hb - 16, 2, 5, scDim(0x8C3C28, gk)); scRect(hx + 2, hb - 4, 2, 4, scDim(0x5A3214, gk));
  float night = 1 - light;
  scRect(hx + 6, hb - 6, 3, 3, mix(scDim(0x283C5A, gk), 0xFFC850, night));
  if (night > 0.3f) scGlow(hx + 7, hb - 5, 6, 0xFFA030, 0.35f * night);
  float tc = wxF() ? (temp - 32) / 1.8f : temp;
  if (tc <= 10 && s.rain < 0.2f) for (int k = 0; k < 6; k++) {   // chimney smoke
    float up = fmodf(f / 2.0f + k * 5, 30), a = (1 - up / 30) * 0.5f * (0.4f + 0.6f * light);
    scSplat(hx + 9.5f + dir * up / 4 + sinf(f * 0.08f + k) * 0.8f, hb - 17 - up, 0xB4BAC4, a);
  }
  // rain: thin fading streaks at three depths; snow: soft flakes drifting at sub-pixel speeds
  int nRain = lroundf(s.rain * 70);
  float slant = (wind > 25 ? 0.35f : 0.15f) * dir;
  for (int i = 0; i < nRain; i++) {
    uint32_t h = scHash(i + 100);
    float depth = 0.45f + (i % 3) * 0.25f, sp = 2.2f + depth * 2.5f;
    float y = 10 + fmodf(f * sp + h % 60, 60), x = (float)((h >> 8) % (W + 20)) - 10 + y * slant;
    if (y >= scHillF(x)) continue;
    for (int k = 0; k < 4; k++) scSplat(x - k * slant, y - k, 0xA0C8FF, depth * (0.75f - k * 0.17f));
  }
  int nSnow = lroundf(s.snow * 80);
  for (int i = 0; i < nSnow; i++) {
    uint32_t h = scHash(i + 300);
    float depth = 0.4f + (i % 3) * 0.3f, sp = 0.15f + depth * 0.3f;
    float y = 8 + fmodf(f * sp + h % 58, 58), xr = (float)((h >> 8) % W) + sinf(f * 0.05f + i) * 1.5f + dir * f * pps / 60 * depth;
    float x = fmodf(fmodf(xr, W) + W, W);
    if (y >= scHillF(x) + 1) continue;
    scSplat(x, y, 0xFFFFFF, depth * (0.5f + 0.5f * light) + 0.2f);
    if (depth > 0.9f) { scSplat(x + 1, y, 0xFFFFFF, 0.35f); scSplat(x, y + 1, 0xFFFFFF, 0.35f); }
  }
  if (s.fog > 0) {                                // fog: soft drifting bands
    uint32_t fc = mix(0x30343C, 0xB4BAC4, light);
    for (int y = 24; y < H; y++) {
      float band = 0.5f + 0.5f * sinf(y * 0.55f + f * 0.02f);
      for (int x = 0; x < W; x++) scPx(x, y, fc, s.fog * 0.55f * band * (0.6f + 0.4f * sinf(x * 0.09f + y + f * 0.04f * (y & 1 ? 1 : -1))));
    }
  }
  // the temperature top left, the hour top right, each with a black outline
  String t = String((int)lroundf(temp)) + (pjLabels ? "\x7f" : "");
  int cx = W - 2 - labelW(corner);
  for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) if (dx || dy) { label(t, 2 + dx, 1 + dy, 0); if (corner.length()) label(corner, cx + dx, 1 + dy, 0); }
  label(t, 2, 1, 0xFFFFFF);
  if (corner.length()) label(corner, cx, 1, th().acc);
}
// The day ahead: the next 24 hours of the hourly forecast in TL_MS (15 s), blending from hour to hour, the hour top
// right. Then it holds the last hour until the screen ends.
void drawTimelapse(const ShowItem &, uint32_t frame, uint32_t ms) {
  int n = std::min(wx.hrN, 25);
  float tcNow = wxF() ? (wx.temp - 32) / 1.8f : wx.temp;
  float snowGround = wx.fcN && wxKind(wx.fcCode[0]) == WX_SNOW && tcNow <= 1 ? 1 : 0;
  if (n < 2) { sceneAt(scState(wx.code), nowMin(), wx.temp, snowGround, frame, "NOW"); return; }
  float h = std::min((float)(n - 1), (float)ms * 24 / TL_MS);
  int i = std::min(n - 2, (int)h);
  float t = h - i, e = t * t * (3 - 2 * t);
  ScState a = scState(wx.hrCode[i]), b = scState(wx.hrCode[i + 1]), s;
  s.cover = a.cover + (b.cover - a.cover) * e; s.clouds = a.clouds + (b.clouds - a.clouds) * e; s.dark = a.dark + (b.dark - a.dark) * e;
  s.rain = a.rain + (b.rain - a.rain) * e; s.snow = a.snow + (b.snow - a.snow) * e; s.fog = a.fog + (b.fog - a.fog) * e; s.storm = a.storm + (b.storm - a.storm) * e;
  float temp = wx.hrT[i] + (wx.hrT[i + 1] - wx.hrT[i]) * t, m = fmodf(fmodf(wx.hr0 * 60 + h * 60, 1440) + 1440, 1440);
  int hr = wx.hr0 + (int)lroundf(h);
  sceneAt(s, m, temp, snowGround, frame, h < 0.5f ? String("NOW") : (hr % 24 == 0 ? String(WX_DOW[(wxToday() + 1) % 7]) : hourName(hr)));
}
