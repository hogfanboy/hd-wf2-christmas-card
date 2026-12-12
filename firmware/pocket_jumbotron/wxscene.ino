// ---------- Live weather window (weather screen "scene"): a little pixel landscape of the sky outside right now ----------
// The sun crosses the sky between the real sunrise and sunset and sets behind the hills; dawn and dusk glow orange;
// at night stars twinkle and the moon (in today's phase) crosses the sky. Clouds drift with the wind (more and darker
// for cloudy, rain and storms), rain or snow falls as hard as it does outside, lightning flashes in storms, fog
// drifts, and the ground turns white when snow lies. The house window lights up at night and its chimney smokes
// when it is cold. The temperature sits in the top left corner. web/app/3-weather.js drawScene is a copy for the
// phone preview: change both.
static uint32_t scHash(uint32_t x) { x *= 0x9E3779B1u; x ^= x >> 15; x *= 0x85EBCA77u; x ^= x >> 13; return x; }
static uint32_t scDim(uint32_t c, float k) { return mix(0, c, k); }
static uint8_t scHill[W];                         // ground line (first ground row) per column
static const int SC_HZ = 50;                      // the horizon the sun and moon set on
static void scDisc(int cx, int cy, int r, uint32_t c) {
  for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) if (x * x + y * y <= r * r + r) px(cx + x, cy + y, c);
}
// The moon in its phase: lit part bright, dark part just a shade over the night sky so it hides the stars.
static void scMoon(int cx, int cy, float lat) {
  const double SYN = 29.530588853;
  double age = timeValid() ? fmod((time(nullptr) - 947182440.0) / 86400.0, SYN) : 7;
  if (age < 0) age += SYN;
  float p = age / SYN, k = cosf(p * 6.2832f);     // k = 1 new, -1 full
  const int r = 5;
  for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) {
    if (x * x + y * y > r * r + r) continue;
    float e = k * sqrtf((float)(r * r + r - y * y)), xs = lat < 0 ? -x : x;   // south: lit side flips
    bool lit = p < 0.5f ? xs > e : xs < -e;
    px(cx + x, cy + y, lit ? 0xF0F0D2 : 0x10141E);
  }
}
static void scCloud(int cx, int cy, int s, uint32_t top, uint32_t body) {   // s = size 0..2
  static const int8_t B[3][3][3] = {{{-4, 0, 3}, {0, -1, 4}, {4, 0, 3}}, {{-6, 0, 4}, {0, -2, 5}, {6, 0, 4}}, {{-9, 0, 5}, {0, -3, 7}, {9, 0, 5}}};
  for (int b = 0; b < 3; b++) {
    int bx = B[s][b][0], by = B[s][b][1], r = B[s][b][2];
    for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) {
      if (x * x + y * y > r * r + r || by + y > 2) continue;   // flat bottom
      px(cx + bx + x, cy + by + y, by + y < -2 - s ? top : body);
    }
  }
}
// One scene: weather code c at minute m of the day (sun and moon placed from today's sunrise and sunset), temperature
// temp top left, corner = text top right (the time-lapse's hour). day = is it day, when there is no sunrise.
static void sceneAt(int c, int m, float temp, bool day, uint32_t frame, const String &corner) {
  if (!scHill[0]) for (int x = 0; x < W; x++) scHill[x] = (uint8_t)lroundf(53 - 4 * sinf(x * 0.045f + 0.6f) - 2 * sinf(x * 0.11f));
  int kind = wxKind(c);
  float cover = c == 0 ? 0 : c == 1 ? 0.1f : kind == WX_PARTLY ? 0.3f : kind == WX_FOG ? 0.7f : kind == WX_STORM ? 0.95f : 0.85f;
  // How light it is: 0 night .. 1 day, from the real sunrise and sunset (half light at each); glow = dawn / dusk.
  int sr = wx.sunrise, ss = wx.sunset;
  float light = day ? 1 : 0, glow = 0;
  if (sr >= 0 && ss > sr && timeValid()) {
    int near = std::min(m - sr, ss - m);          // minutes inside the day (negative = night)
    light = constrain((near + 30) / 60.0f, 0.0f, 1.0f);
    glow = std::max(0.0f, 1 - std::min(abs(m - sr), abs(m - ss)) / 50.0f);
  }
  // Lightning: about every other 3 s, a bolt for 4 frames; the sky lights up for the first 2.
  uint32_t cyc = frame / 75, ph = frame % 75;
  bool bolt = kind == WX_STORM && (scHash(cyc) & 1) && ph < 4;
  // Sky: top to horizon, darker and grey under clouds, orange low down at dawn and dusk.
  uint32_t top = mix(0, 0x0A3C9C, light), hor = mix(0x02061A, 0x4A8CD8, light);
  bool wet = kind == WX_RAIN || kind == WX_STORM;  // rain: a darker sky so the drops show
  uint32_t grey = mix(0x06080C, wet ? 0x262C36 : 0x5A6470, light);
  top = mix(top, grey, cover * 0.9f); hor = mix(hor, mix(0x0A0C12, wet ? 0x3C4450 : 0x7A8492, light), cover * 0.9f);
  hor = mix(hor, 0xFF6A28, glow * 0.8f * (1 - cover)); top = mix(top, 0x2A2068, glow * 0.5f * (1 - cover));
  if (bolt && ph < 2) { top = mix(top, 0xB4BEDC, 0.5f); hor = mix(hor, 0xB4BEDC, 0.5f); }
  for (int y = 0; y < H; y++) {
    uint32_t col = mix(top, hor, std::min(1.0f, y / (float)SC_HZ));
    uint8_t r = col >> 16, g = col >> 8, b = col;
    for (int x = 0; x < W; x++) { canvas[y][x][0] = r; canvas[y][x][1] = g; canvas[y][x][2] = b; }
  }
  // Stars and moon at night, the sun by day (hidden when it is overcast).
  if (light < 0.6f && cover < 0.8f) {
    int n = cover > 0.2f ? 14 : 28;
    for (int i = 0; i < n; i++) {
      uint32_t h = scHash(i + 7);
      int v = (int)((sin8(frame * 2 + i * 37) * (1 - light) * 200) / 255) + 40;
      px(h % W, (h >> 8) % 40, (uint32_t)v * 0x010101);
    }
  }
  if (cover < 0.8f && sr >= 0 && ss > sr) {
    if (m > sr - 20 && m < ss + 20) {             // sun: east (left) to west (right), sets behind the hills
      float f = (m - sr) / (float)(ss - sr), alt = sinf(constrain(f, 0.0f, 1.0f) * 3.1416f);
      scDisc(4 + (int)(f * 120), SC_HZ + 2 - (int)(alt * 40), 4, mix(0xFF7828, 0xFFDC50, std::min(1.0f, alt * 3)));
    } else {                                      // moon: sunset to sunrise
      int len = sr + 1440 - ss, t = ((m - ss) % 1440 + 1440) % 1440;
      float f = t / (float)len;
      if (f <= 1) scMoon(4 + (int)(f * 120), SC_HZ - (int)(sinf(f * 3.1416f) * 36), wxLatNow);
    }
  }
  // Clouds drift with the wind (toward where it blows), faster when windy.
  float wind = isnan(wx.wind) ? 5 : wxF() ? wx.wind * 1.609f : wx.wind;
  int dir = wx.windDir >= 0 && sinf(wx.windDir * 0.01745f) > 0.2f ? -1 : 1;   // wind from the east blows left
  float pps = std::min(12.0f, 1.5f + wind * 0.15f);   // pixels per second
  int clouds = c == 0 ? 0 : c == 1 ? 1 : kind == WX_PARTLY ? 3 : kind == WX_STORM ? 7 : 6;
  uint32_t cTop = 0xE6EBF5, cBody = 0xB4BECD;
  if (kind == WX_CLOUD || kind == WX_FOG || kind == WX_SNOW) { cTop = 0xA0AAB9; cBody = 0x7D8796; }
  else if (kind == WX_RAIN) { cTop = 0x6E7887; cBody = 0x4A5462; }
  else if (kind == WX_STORM) { cTop = bolt ? 0xC8D2E6 : 0x5A6070; cBody = bolt ? 0x8C96AA : 0x3C424E; }
  float ck = 0.3f + 0.7f * light;
  cTop = scDim(cTop, ck); cBody = scDim(cBody, ck);
  for (int i = 0; i < clouds; i++) {
    int span = W + 40, s = clouds > 3 ? 1 + (i & 1) : i % 3;
    int x = (int)((scHash(i + 50) % span) + dir * frame * pps * (0.7f + 0.15f * (i % 3)) / 25) % span;
    if (x < 0) x += span;
    scCloud(x - 20, 6 + (i * 5) % 14, s, cTop, cBody);
  }
  if (bolt) {                                     // a zigzag from the cloud to the ground
    int x = 20 + scHash(cyc * 3) % 88;
    for (int y = 14; y < scHill[x]; y++) { if (y % 4 == 0) x += (scHash(cyc + y) & 1) ? 1 : -1; px(x, y, 0xFFF5B4); }
  }
  // Ground: green hills, white when snow lies (snowing now, or today is a snow day and it is freezing).
  float tc = wxF() ? (temp - 32) / 1.8f : temp;
  bool snowy = kind == WX_SNOW || (wx.fcN && wxKind(wx.fcCode[0]) == WX_SNOW && tc <= 1);
  uint32_t gTop = snowy ? 0xFFFFFF : 0x3CA03C, gBody = snowy ? 0xB4BED2 : 0x1E6E28;
  float gk = 0.35f + 0.65f * light;
  gTop = scDim(gTop, gk); gBody = scDim(gBody, gk);
  for (int x = 0; x < W; x++) for (int y = scHill[x]; y < H; y++) px(x, y, y == scHill[x] ? gTop : gBody);
  // A pine tree and a little house (window lit at night, smoke when it is cold).
  int tx = 22, ty = scHill[tx];
  for (int l = 0; l < 3; l++) for (int j = 0; j < 5; j++) {   // three layers, each wider
    int half = j + l, y = ty - 15 + l * 4 + j;
    for (int x = -half; x <= half; x++) px(tx + x, y, snowy && j == 0 ? scDim(0xFFFFFF, gk) : scDim(0x146428, gk));
  }
  px(tx, ty - 1, scDim(0x6E461E, gk)); px(tx, ty - 2, scDim(0x6E461E, gk));
  int hx = 94, hb = scHill[hx + 6];
  for (int y = hb - 8; y < hb; y++) for (int x = 0; x < 12; x++) px(hx + x, y, scDim(0xC8A06E, gk));
  for (int j = 0; j < 6; j++) for (int x = j - 1; x <= 12 - j; x++) px(hx + x, hb - 9 - j, scDim(snowy && j >= 4 ? 0xFFFFFF : 0xB43228, gk));
  for (int y = hb - 16; y < hb - 11; y++) { px(hx + 9, y, scDim(0x8C3C28, gk)); px(hx + 10, y, scDim(0x8C3C28, gk)); }
  for (int y = hb - 4; y < hb; y++) { px(hx + 2, y, scDim(0x5A3214, gk)); px(hx + 3, y, scDim(0x5A3214, gk)); }
  uint32_t win = light < 0.5f ? 0xFFC83C : scDim(0x283C5A, gk);
  for (int y = hb - 6; y < hb - 3; y++) for (int x = 6; x < 10; x++) px(hx + x, y, win);
  if (tc <= 10 && kind != WX_RAIN && kind != WX_STORM)
    for (int k = 0; k < 4; k++) {
      int up = (frame / 3 + k * 6) % 24;
      px(hx + 9 + dir * up / 5 + (sin8(frame * 4 + k * 60) > 160), hb - 17 - up, scDim(0x9AA0AA, ck * (1 - up / 30.0f)));
    }
  // Rain (2-px streaks, slanted in wind) or snow (drifting flakes, some near and big), as hard as it falls.
  int n = 0;
  if (kind == WX_SNOW) n = (c == 73) ? 45 : (c == 75 || c == 86) ? 70 : 25;
  else if (kind == WX_RAIN || kind == WX_STORM) n = c >= 95 ? 55 : (c >= 51 && c <= 57) ? 14 : (c == 63 || c == 81) ? 40 : (c == 65 || c == 82 || c == 66 || c == 67) ? 60 : 24;
  int slant = wind > 25 ? 3 : 8;
  for (int i = 0; i < n; i++) {
    uint32_t h = scHash(i + 100);
    if (kind == WX_SNOW) {
      int y = 10 + (int)((frame * (1 + i % 2) / 3 + h % 54) % 54);
      int x = (int)((h >> 8) % W) + (sin8(frame * 2 + i * 40) - 128) / 48 + dir * (int)(frame * pps / 50);
      x = ((x % W) + W) % W;
      if (y >= scHill[x]) continue;
      uint32_t f = scDim(0xFFFFFF, 0.5f + 0.5f * light);
      px(x, y, f);
      if (i % 5 == 0) { px(x - 1, y, f); px(x + 1, y, f); px(x, y - 1, f); px(x, y + 1, f); }
    } else {
      int y = 12 + (int)((frame * (3 + i % 3) + h % 52) % 52);
      int x = (int)((h >> 8) % (W + 20)) - 10 + dir * y / slant;
      if (x < 0 || x >= W || y >= scHill[x]) continue;
      px(x, y, 0x64B4FF); px(x, y - 1, 0x64B4FF); px(x, y - 2, 0x2D6EB4);   // 3-px streak, bright head
    }
  }
  // Fog: grey bands drifting across the lower half.
  if (kind == WX_FOG)
    for (int b = 0; b < 6; b++) {
      int y = 28 + b * 5, off = (int)(frame / 4) * (b & 1 ? 1 : -1) + b * 13;
      uint32_t fc = scDim(b & 1 ? 0xA0A8B8 : 0x8C94A4, 0.45f + 0.55f * light);
      for (int x = 0; x < W; x++) if (((x + off) % 24 + 24) % 24 < 16) px(x, y, fc);
    }
  // The temperature, top left, with a black outline so it reads over anything.
  String t = String((int)lroundf(temp)) + (pjLabels ? "\x7f" : "");
  int cx = W - 2 - labelW(corner);
  for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) if (dx || dy) { label(t, 2 + dx, 1 + dy, 0); if (corner.length()) label(corner, cx + dx, 1 + dy, 0); }
  label(t, 2, 1, 0xFFFFFF);
  if (corner.length()) label(corner, cx, 1, th().acc);
}
void drawScene(const ShowItem &, uint32_t frame, uint32_t) { sceneAt(wx.code, nowMin(), wx.temp, wx.day, frame, ""); }
// The day ahead (weather screen "timelapse"): the next 24 hours of the hourly forecast as the same scene in 15 s,
// about 0.6 s an hour, with the hour top right. Then it holds the last hour until the screen ends.
static const uint32_t TL_MS = 15000;
void drawTimelapse(const ShowItem &, uint32_t frame, uint32_t ms) {
  int n = std::min(wx.hrN, 25);
  if (n < 2) { drawScene(ShowItem(), frame, ms); return; }
  float h = std::min((float)(n - 1), (float)ms * 24 / TL_MS);
  int i = std::min(n - 1, (int)h), m = ((wx.hr0 * 60 + (int)(h * 60)) % 1440 + 1440) % 1440;
  int hr = wx.hr0 + i;
  sceneAt(wx.hrCode[i], m, wx.hrT[i], wx.hrDay[i], frame, i == 0 ? String("NOW") : (hr % 24 == 0 ? String(WX_DOW[(wxToday() + 1) % 7]) : hourName(hr)));
}
