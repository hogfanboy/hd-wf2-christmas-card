// ---------- Open the windows? ----------
// Is the air outside good to let in? The dew point decides (more moisture than that and the AC has to take it out again),
// then rain, bad air, cold and heat. No word says "open" or "shut": the window does, and swings that way as the screen
// comes on. Open, its curtain blows into the room; shut, the glass fogs up, runs with rain or freezes. One word gives the
// reason (COMFY, MUGGY, RAIN...), the big number is the dew point. The buddy on the windowsill is dressed for it.
// Outside it looks like the weather does now. Takes the place of the old humidity screen; one P5 keeps that (xwsmall.ino).
// Worked out from the time, LED by LED; the app's copy is web/app/9-window.js (change them together).
// The limits, in whole degrees F (also where the card shows C). Up to and including these it's fine to open:
static const int WO_DEW = 59, WO_COLD = 55, WO_HOT = 80, WO_AIR = 100;   // dew point, coldest and warmest outside, US air quality index
enum { WO_COMFY, WO_DRY, WO_STICKY, WO_MUGGY, WO_RAIN, WO_SNOW, WO_BADAIR, WO_COOL, WO_WARM };   // the first two: open
static int woF(float v) { return wxF() ? lroundf(v) : lroundf(lroundf(v) * 1.8f + 32); }   // as shown, in F
static int woWhy() {
  const int k = wnKind(), t = woF(wx.temp), d = isnan(wx.dew) ? 0 : woF(wx.dew);
  return k == WX_SNOW ? WO_SNOW : k == WX_RAIN || k == WX_STORM ? WO_RAIN : aqiNow() > WO_AIR ? WO_BADAIR : d >= 70 ? WO_MUGGY : d > WO_DEW ? WO_STICKY
    : t < WO_COLD ? WO_COOL : t > WO_HOT ? WO_WARM : wx.hum < 32 ? WO_DRY : WO_COMFY;
}
static const int WO_X0 = 70, WO_X1 = 123, WO_Y0 = 5, WO_Y1 = 51;   // the window's opening
static void woPx(int x, int y, uint32_t c, float a = 1) { if (x >= WO_X0 && x < WO_X1 && y >= WO_Y0 && y < WO_Y1) budPx(x, y, c, a); }
static void woRect(int x0, int y0, int x1, int y1, uint32_t c) { for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) px(x, y, c); }
// The number with a lit front and a solid side in the theme's own darker shades.
static void woNumber(const String &s, int x, int top) {
  const uint32_t m = th().main; uint32_t low = 0, side = 0; uint64_t on[26] = {0};
  for (int q = 16; q >= 0; q -= 8) { const float v = (m >> q & 255) / 255.0f, c = v * v * v; low = low << 8 | (int)(255 * c); side = side << 8 | (int)(148 * c * v * v); }
  setFont(11); printAt(s, x, top + pjf->cap, 0xFFFFFF);
  for (int y = 0; y < 24; y++) for (int X = 0; X < 62; X++) if (canvas[top + y][X][1]) on[y] |= 1ULL << X;
  for (int y = 0; y < 26; y++) {
    const float v = y / 23.0f; const uint32_t c = v < 0.45f ? mix(mix(m, 0xFFFFFF, 0.45f), m, v / 0.45f) : mix(m, low, std::min(1.f, (v - 0.45f) / 0.55f));
    const uint64_t behind = (y ? on[y - 1] << 1 : 0) | (y > 1 ? on[y - 2] << 2 : 0);
    for (int X = 0; X < 64; X++) if (on[y] >> X & 1) px(X, top + y, c); else if (behind >> X & 1) px(X, top + y, side);
  }
}
static void woTree(float cx, float gy, float k, const uint32_t *c, float sway) {   // three round lumps of leaves on a trunk
  const float B[3][3] = {{cx + sway, gy - 7 * k, 3.6f * k}, {cx - 2.6f * k + sway * 0.7f, gy - 4.6f * k, 2.8f * k}, {cx + 2.7f * k + sway * 0.7f, gy - 4.8f * k, 2.7f * k}};
  for (int y = gy - 3 * k; y < gy + 2; y++) for (int i = 0; i < (k > 1 ? 2 : 1); i++) woPx(lroundf(cx) + i, y, c[4]);
  for (int y = floorf(gy - 11 * k); y <= gy - 1.5f * k; y++) for (int x = floorf(cx - 6 * k); x <= cx + 6 * k; x++) {
    float z = -1, l = 0;
    for (auto &b : B) { const float dx = x - b[0], dy = y - b[1], q = b[2] * b[2] - dx * dx - dy * dy; if (q > 0 && sqrtf(q) > z) { z = sqrtf(q); l = (-0.45f * dx - 0.62f * dy + 0.64f * z) / b[2]; } }
    if (z >= 0) woPx(x, y, skRamp(c, 4, l * 0.85f + 0.15f));
  }
}
// What is outside. light: 1 by day, less at night.
static void woOutside(int why, int kind, float t) {
  enum { S_MIST, S_HOT, S_HAZE, S_COLD, S_NIGHT, S_GRAY, S_RAIN, S_CLEAR };
  static const uint32_t SKY[][3] = {{0x50737D, 0x829E8A, 0xC3BE8C}, {0xF05A00, 0xFFA023, 0xFFE68C}, {0x6E5532, 0x9B783C, 0xB49655}, {0x5A8CD2, 0x96BEEB, 0xDCEBFA},
    {0x060A28, 0x14215A, 0x4664AA}, {0x5F7896, 0x8CA5C3, 0xC8D7E6}, {0x2D3746, 0x465569, 0x6E8291}, {0x1E6EE0, 0x50AAFF, 0xC8EBFF}};
  // far hill, its foot, near hill, its foot; the leaves from shade to light, the trunk
  static const uint32_t LAND[][9] = {{0x5AB4A0, 0x3C8C82, 0x96E646, 0x1E8C32, 0x0F5A28, 0x238C32, 0x5AC83C, 0xB4F064, 0x78461E}, {0x8C9B82, 0x6E7D69, 0xA0A55A, 0x5F692D, 0x374B28, 0x556932, 0x828C41, 0xAFB464, 0x64411E},
    {0xC8D7EB, 0xAABED7, 0xFFFFFF, 0x96B4E1, 0x375F5F, 0x6E9696, 0xE1EBFA, 0xFFFFFF, 0x78461E}, {0x78A08C, 0x6E9678, 0x6EA050, 0x376E3C, 0x235537, 0x377346, 0x5A9655, 0x82B46E, 0x503C28},
    {0xC86E1E, 0xA05014, 0xE1B43C, 0x96641E, 0x6E5A14, 0x968220, 0xC8AA32, 0xF0D25A, 0x78461E}, {0x82693C, 0x735A32, 0x6E5F32, 0x463719, 0x372D14, 0x4B3C1E, 0x645028, 0x786432, 0x3C2814},
    {0x465F69, 0x3C5055, 0x3C7846, 0x19412D, 0x0F3223, 0x1E5032, 0x326E41, 0x4B8C55, 0x322319}};
  const bool clear = kind == WX_SUN || kind == WX_PARTLY, mist = why == WO_STICKY || why == WO_MUGGY;
  const int s = why == WO_BADAIR ? S_HAZE : mist ? S_MIST : kind == WX_RAIN || kind == WX_STORM ? S_RAIN : !clear ? S_GRAY : why == WO_WARM ? S_HOT : why == WO_COOL ? S_COLD : S_CLEAR;
  const int g = why == WO_BADAIR ? 5 : mist ? 3 : why == WO_RAIN ? 6 : why == WO_SNOW ? 2 : why == WO_COOL ? 1 : why == WO_WARM ? 4 : 0;
  uint32_t eve[3], sky[3], c[9]; bool day = wx.day;
  const bool dusk = clear && skNow(WX_SUN, eve) && eve[0] != SK_DAY[0][0];   // the real colors of a sunrise or sunset
  for (int q = 0; q < 3; q++) sky[q] = dusk ? eve[q] : day ? SKY[s][q] : mix(SKY[S_NIGHT][q], SKY[s][q], s == S_CLEAR || s == S_HOT || s == S_COLD ? 0 : 0.22f);
  for (int q = 0; q < 9; q++) c[q] = day ? LAND[g][q] : mix(0x0A1440, LAND[g][q], 0.34f);
  for (int y = WO_Y0; y < WO_Y1; y++) { const uint32_t k = skRamp(sky, 3, (y - WO_Y0) / 34.0f); for (int x = WO_X0; x < WO_X1; x++) px(x, y, k); }
  const bool drawn = clear && why != WO_BADAIR && !mist;
  if (!day && clear && !dusk) for (int i = 0; i < 14; i++) woPx(WO_X0 + 2 + (i * 23) % 49, WO_Y0 + 2 + (i * 11) % 27, 0xFFFFFF, 0.45f + 0.4f * sinf(t * 2 + i * 1.9f));
  if (why == WO_BADAIR || mist) {                  // a dull disc behind the haze
    if (day && kind <= WX_FOG) for (int y = 7; y < 23; y++) for (int x = 76; x < 93; x++) { const float d = hypotf(x - 84, y - 14.5f); if (mist) woPx(x, y, 0xF0F0D2, 0.7f * budClamp(1.6f - d / 5)); else if (d < 4.6f) woPx(x, y, d < 3.2f ? 0xE68232 : 0xC85A1E); }
  } else if (drawn) { if (day) skSun(84.5f, 15, why == WO_WARM ? 5.5f : 4.9f, t, why == WO_WARM ? 1.0f : 0.7f); else wwDisc(84, 18); }
  if (drawn && kind == WX_PARTLY) for (int i = 0; i < 2; i++) skCloud(62 + fmodf(i * 34 + 27 + t * 1.5f, 72), i ? 29 : 21, i, i ? 0.36f : 0.44f, i, t, day ? SK_WHITE : SK_NIGHT, WO_X0, WO_X1 - 1, nullptr);
  else if (!clear && !mist && why != WO_BADAIR) for (int i = 0; i < 4; i++) skCloud(61 + fmodf(i * 18 + t * 1.5f, 72), 15 + i % 2 * 3, i, 0.5f, i, t, !day ? SK_NIGHT : kind == WX_STORM ? SK_STORM : kind == WX_RAIN ? SK_RAIN : kind == WX_SNOW ? SK_GRAY : SK_WHITE, WO_X0, WO_X1 - 1, nullptr);
  float near[53];
  for (int x = WO_X0; x < WO_X1; x++) {
    const float far = 37.2f + 2.3f * sinf(x / 9.0f + 1) + 1.4f * sinf(x / 4.1f), n = near[x - WO_X0] = 41.8f + 2.5f * sinf(x / 13.0f + 3.4f);
    for (int y = ceilf(far); y < WO_Y1; y++) px(x, y, y < n ? mix(c[0], c[1], budClamp((y - far) / 7.4f)) : mix(c[2], c[3], budClamp((y - n) / 10)));
  }
  const float sway = g == 3 || g == 5 ? 0 : 0.5f * sinf(t * 1.7f);
  woTree(80, near[10] + 0.5f, 1.05f, c + 4, sway); woTree(114, near[44] + 0.5f, 0.85f, c + 4, sway);
  if (why == WO_RAIN) for (int i = 0; i < 46; i++) {
    const float x = WO_X0 + fmodf(i * 37.7f, 66), b = fmodf(i * 23.3f + t * 62, 54) - 5;
    static const uint32_t D[] = {0x5A8CC8, 0x78B4F0, 0xA0D2FF, 0xD2F0FF};
    for (int k = 0; k < 4; k++) woPx(lroundf(x - k * 0.34f - b * 0.1f), WO_Y0 + (int)b + k, D[k], 0.85f);
  }
  if (why == WO_SNOW) for (int i = 0; i < 52; i++) woPx(WO_X0 + lroundf(fmodf(i * 29.3f + 55 + 2 * sinf(t * 1.3f + i), 53)), WO_Y0 + (int)fmodf(i * 17.9f + t * (6 + i % 3 * 2), 46), 0xFFFFFF, 0.95f);
}
static void woBead(int x, int y, bool large) {     // a drop on the glass: dark above, light below, a glint
  static const uint32_t C[] = {0x145078, 0x1E78B4, 0x50AAE1, 0xBEEBFF};
  const int n = large ? 4 : 2;
  for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) if (!large || (i % 3 || j % 3)) woPx(x + i, y + j, C[large ? j : j * 2 + 1], 0.95f);
  woPx(x + large, y + large, 0xFFFFFF);
}
// The glass of a shut window, on = how far it is shut: fog and drops, rain, frost; haze hangs in the air either way.
static void woGlass(int why, float on, float t) {
  const bool mist = why == WO_STICKY || why == WO_MUGGY, rain = why == WO_RAIN, haze = why == WO_BADAIR, ice = woF(wx.temp) <= 32 && !haze;
  const float dark = wx.day ? 1 : 0.4f;
  if (mist || haze || ice) for (int y = WO_Y0; y < WO_Y1; y += 2) for (int x = WO_X0; x < WO_X1; x += 2) {
    const float n = haze ? skNoise(x * 0.07f + t * 0.15f, y * 0.14f, t * 0.2f) : skNoise(x * (ice ? 0.5f : 0.13f), y * (ice ? 0.5f : 0.13f), 3);
    for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) {
      const int X = x + i, Y = y + j;
      if (!ice) { woPx(X, Y, mix(0, haze ? 0x9B7837 : 0xB4D2DC, dark), haze ? 0.34f + 0.22f * n : 0.08f + on * (0.2f + 0.42f * n)); continue; }
      const int half = X < 96 ? X - WO_X0 : WO_X1 - 1 - X, in = X < 96 ? 95 - X : X - 96, e = std::min(std::min(half, in), std::min(Y - WO_Y0, WO_Y1 - 1 - Y)), q = WO_Y1 - 1 - Y;
      woPx(X, Y, mix(0, 0xFFFFFF, wx.day ? 1 : 0.6f), on * budClamp(std::min(0.9f, 0.62f + 0.6f * n - std::min(e / 3.5f, sqrtf(half * half + q * q) / 11))));
    }
  }
  if (!(mist || rain) || on < 0.9f) return;
  for (int i = 0; i < (rain ? 12 : 22); i++) woBead(WO_X0 + 1 + (i * 19 + i / 5 * 3) % 49, WO_Y0 + 2 + (i * 13) % 41, i % 3 == 0);
  for (int i = 0; i < 4; i++) {                    // some run down and leave a clear track
    const int x = WO_X0 + 4 + i * 13, y = WO_Y0 - 3 + (int)fmodf(t * (3 + i * 0.8f) + i * 19, 66);
    for (int k = 1; k < 20; k++) woPx(x + lroundf(0.7f * sinf((y - k) * 0.35f + i)), y - k, mist ? 0x375F64 : 0x283C50, 0.6f * (1 - k / 20.0f) * dark);
    woBead(x + lroundf(0.7f * sinf(y * 0.35f + i)), y, false);
  }
}
// One of the two halves, hinged at column xe; side 1 = it reaches to the right. o: 0 = shut, 1 = swung out, seen from the side.
static void woSash(int xe, int side, float o) {
  const float wide = 26.5f - 17.5f * o, lean = 6 * o;
  for (int u = 0; u < wide; u++) {
    const float f = u / wide, a = WO_Y0 + lean * f, b = WO_Y1 - lean * 0.8f * f, thick = 1 + o * 0.9f;
    for (int y = ceilf(a); y < b; y++) {
      const bool far = u >= wide - thick; const int x = xe + side * u;
      if (far || (u < 1 && o > 0.2f) || y < a + thick || y >= b - thick || y == 27) woPx(x, y, far ? 0xFFF5E1 : 0xDCC8AA);
      else if (o > 0.2f) woPx(x, y, 0xC8F0FF, (u + y) % 13 < 3 ? 0.4f : 0.2f);   // glass
    }
  }
}
// A curtain from row y0 to y1 at the edge xe, side as above; the breeze lifts its hem by blow LEDs.
static void woCurtain(int xe, int side, int y0, int y1, float wide, float blow, float t) {
  static const uint32_t C[] = {0x0A4655, 0x147887, 0x28AAB4, 0x82E6E1};
  const float bot = y1 - fabsf(blow) * 0.28f * (1 + 0.25f * sinf(t * 2.1f)), way = blow < 0 ? -1 : 1, lift = std::min(1.f, fabsf(blow));
  for (int y = y0; y < y1 + 2; y++) {
    const float v = (y - y0) / (float)(y1 - y0), push = (blow * powf(v, 1.6f) * (1 + 0.22f * sinf(t * 2.1f - v * 3.2f)) + 0.9f * lift * way * v * sinf(t * 3.4f - v * 6)) * side;
    const float lo = push > 0 ? push * 0.35f : push, hi = wide * (1 + 0.25f * v) + push;
    for (int u = ceilf(lo - 0.01f); u < hi; u++) {
      const float q = (u - lo) / (hi - lo), a = q * 4 * PI, hem = bot + 1.3f * sinf(a + t * 2 * lift);
      if (y >= hem) continue;
      const float l = 0.52f + 0.42f * sinf(a + v * 1.2f * way + 0.5f) + 0.12f * (1 - v);
      px(xe + u * side, y, skRamp(C, 4, hem - y < 1.6f ? l * 0.75f : l));
    }
  }
}
static void woBreeze(float x, float y, float t, float ph, float a0) {   // a line of fresh air that comes in and ends in a curl
  static const int8_t C[][2] = {{1, 0}, {2, -1}, {3, -2}, {3, -3}, {2, -4}, {1, -3}, {0, -2}};
  const float q = fmodf(t * 0.33f + ph, 1), head = x - q * 62, a = a0 * budSmooth(std::min(q * 5, (1 - q) * 3.2f));
  auto at = [&](float X) { return lroundf(y + 1.5f * sinf(X * 0.22f + ph * 9)); };
  for (int k = 0; k < 17; k++) budPx(lroundf(head + k), at(head + k), 0xDCF5FF, a * (1 - k / 17.0f) * 0.95f);
  for (auto &c : C) budPx(lroundf(head) - c[0], at(head) + c[1], 0xDCF5FF, a * 0.95f);
}
static void woBuddy(int why, uint32_t ms, float t) {   // on the windowsill, dressed for the answer
  const bool sweat = why == WO_STICKY || why == WO_MUGGY;
  const int hour = timeValid() ? nowMin() / 60 : 12;
  wnDress(ms, 97, WW_START);
  memset(ww.val, 0, sizeof(ww.val));
  ww.light = 1; ww.sky = why == WO_SNOW ? WX_SNOW : why <= WO_DRY ? WX_SUN : WX_CLOUD;
  float *v = ww.val;
  if (why == WO_COMFY && !wx.day && (hour >= 21 || hour < 6)) { v[WC_CAP] = 1; ww.sleep = 1; ww.nap = ww.n; }   // sleeps well in the fresh air
  else if (why == WO_COMFY) { const float here = fmodf(t + 3, 4); if (here < 1.4f) ww.wv = 1 + (int)(here * 25); }
  if ((why == WO_DRY || why == WO_WARM) && wx.day) v[WC_SHADES] = 2;
  if (sweat || why == WO_WARM) v[WC_BAND] = 1;
  if (why == WO_RAIN) v[WC_PHONES] = 1;
  if (why == WO_SNOW) v[WC_HAT] = 1;
  if (why == WO_COOL) v[WC_MUFFS] = 1;
  if (why == WO_SNOW || why == WO_COOL) v[WC_SCARF] = 1;
  if (why == WO_BADAIR) v[WC_MASK] = 1;
  wnBuddy(0);
  if (!noBuddy && (sweat || why == WO_WARM)) for (int i = 0; i < 2; i++) {
    const float q = fmodf(t * 0.8f + i * 0.5f, 1); const int X = 97 + (i ? 12 : -13), y = WW_FLOOR - 17 + (int)(13 * q * q);
    for (int k = 0; k < 4; k++) px(X + (k & 1), y + k / 2, k ? 0x46A0FF : 0xE6F5FF);
    px(X, y - 1, 0x46A0FF);
  }
}
static void drawWindow(const ShowItem &, uint32_t, uint32_t ms) {
  static const struct { const char *s; uint32_t c; } WORD[] = {{"COMFY", 0x46E05A}, {"DRY", 0xFFA03C}, {"STICKY", 0x50B4FF}, {"MUGGY", 0x50B4FF}, {"RAIN", 0x50B4FF}, {"SNOW", 0xD2EBFF},
    {"BAD AIR", 0xE6AA3C}, {"COLD", 0xA0DCFF}, {"HOT", 0xFF8C28}};
  const int why = woWhy(); const bool open = why <= WO_DRY; const float t = ms / 1000.0f;
  const float swing = budSmooth((t - 0.2f) / 0.8f), o = open ? swing : 1 - swing;   // it swings open, or shut
  woNumber(wnNum(wx.dew), 1, 12);
  woOutside(why, wnKind(), t + 40);
  woGlass(why, 1 - o, t + 40);
  woSash(WO_X0, 1, o); woSash(WO_X1 - 1, -1, o);
  woRect(WO_X0 - 2, 2, WO_X1 + 2, 3, 0);           // the wall over it, the frame, the rod and the sill
  woRect(WO_X0 - 2, 3, WO_X1 + 2, 5, 0xFFF5E1); woRect(WO_X0 - 2, 5, WO_X0, 52, 0xFFF5E1); woRect(WO_X1, 5, WO_X1 + 2, 52, 0xE6D2B4); woRect(WO_X0, WO_Y1, WO_X1, 52, 0xB49678);
  woRect(62, 0, W, 1, 0xE6BE82); woRect(62, 1, W, 2, 0x8C643C);
  if (o > 0.5f) { woBreeze(112, 15, t, 0.1f, o * 2 - 1); woBreeze(114, 24, t, 0.6f, o * 2 - 1); }
  woCurtain(W, -1, 1, 53, 7 - 2 * o, -2.5f * o, t + 0.7f); woCurtain(WO_X0 - 5 + lroundf(2 * o), 1, 1, 53 + lroundf(o), 7 - o, -9 * o, t);
  woRect(WO_X0 - 4, 52, W, 54, 0xFFF5E1); woRect(WO_X0 - 4, 54, W, 56, 0xC8AA82); woRect(WO_X0 - 3, 56, W - 1, 57, 0x6E5037);
  woBuddy(why, ms, t);
  label("DEW POINT", 1, 1, th().dim);
  setFont(9); printAt(WORD[why].s, 1, 40 + pjf->cap, WORD[why].c);
  label("HUMID", 1, 54, th().dim); label(wnNum(wx.hum) + "%", labelW("HUMID ") + 1, 54, th().main);
}
