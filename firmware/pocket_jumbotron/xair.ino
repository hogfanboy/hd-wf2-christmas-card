// ---------- Air quality: the buddy walks the air of the next 12 hours ----------
// On top the US AQI now, big, with a plain word; below it the numbers of the coming hours over a landscape that is the
// chart: every hour's strip is as high as its AQI and has its color. Clean air is a low meadow with flowers and a
// butterfly (fireflies at night), fair air has dandelions and their seeds, bad air a tall block under drifting smoke. The buddy walks past in front of it
// (wxwalk.ino, wwF.air): it takes a deep breath where the air is good, coughs from "poor" on (over 100) and puts on a mask
// from "bad" on (over 150). Clothes, lantern and bedtime are the ones of the 12 hours.
static const char *const XA_WORD[] = {"GOOD AIR", "FAIR AIR", "POOR AIR", "BAD AIR", "VERY BAD", "DANGER"};
static int xaAqi(int h) {                          // hour h from now
  int off = (wx.hr0 - aq.hr0 + 24) % 24;           // the air's hours can be older than the forecast's
  if (off > 2) off = 0;                            // or an hour newer
  return !h ? aqiNow() : aq.h[std::min(h + off, aq.n - 1)];
}
static bool xaOn() { return wwOn() && wgHoursOk() && aqiNow() >= 0 && aq.n >= 13; }
static void xaSlots() {                            // no weather here, only the air
  for (int h = 0; h < 13; h++) {
    int a = xaAqi(h);
    wwF.lvl[h] = aqiCat(a); wwF.kind[h] = WX_CLOUD; wwF.pop[h] = 0;
    wwF.bar[h] = 3 + wwF.lvl[h] * 3 + aqiPos(a, 3);
  }
}
static bool xaWarm(int h, int f) { return wwF.t[h] >= (wxF() ? f : (f - 32) / 1.8f); }
static int xaAt(float x) { int h = 0; while (h < 12 && x >= wwEdge(h + 1)) h++; return h; }
static void xaNext() {                             // one step: coughs, breaths and the butterfly, all while it walks
  int h = xaAt(ww.x + 6), l = wwF.lvl[h]; bool was = xaAt(ww.x + 6 - WW_QSTEP) != h && l < 2 && wwF.lvl[h - 1] > 1;
  if (ww.cough && ++ww.cough > 11) ww.cough = 0;
  if (ww.sniff && ++ww.sniff > 34) ww.sniff = 0;
  bool free = !ww.wv && !wwAsleep() && ww.phase == WW_WALK;
  if (free && l > 1 && !ww.to[WC_MASK] && !ww.cough && ww.n % 28 < 14 && ww.n % 14 == 0) { ww.cough = 1; ww.sniff = 0; }
  if (free && l < 2 && (was || (ww.x > WW_QX + 3 && ww.x <= WW_QX + 3 + WW_QSTEP))) ww.sniff = 1;
  int b = xaAt(ww.x + 19); bool near = !wwF.lvl[b] && wwF.day[b] && xaWarm(b, 55) && ww.x < 108;
  ww.fly = constrain(ww.fly + (near ? 0.05f : -0.05f), 0.f, 1.f);
}
static void xaGround() {
  static const uint32_t STEM[] = {0x00961E, 0x966E00}, BLADE[] = {0x3CF050, 0xFFDC32}, HEAD[] = {0xFF5AAA, 0xFFFFFF, 0xFFC81E, 0x78B4FF};
  float t = ww.n * 0.04f;
  for (int h = 0; h < 13; h++) for (int x = wwEdge(h); x < wwEdge(h + 1); x++) {
    int l = wwF.lvl[h], b = wwF.bar[h];
    if (l < 2) {                                   // grass: blades of different heights, bright tips that sway
      int top = b + (x * 7 + x / 3) % 3, sway = sinf(t * 1.6f + x * 0.21f) > 0.35f;
      for (int y = 0; y < top; y++) px(x + (y == top - 1 && sway), WW_FLOOR - 1 - y, y == top - 1 && !xaWarm(h, 41) ? 0xD2EBFF : y > top - 3 ? BLADE[l] : STEM[l]);   // frost on it in the cold
    } else if (x < wwEdge(h + 1) - 1) for (int y = 0; y < b; y++) px(x, WW_FLOOR - 1 - y, mix(0, AQI_COLOR[l], y == b - 1 ? 1 : 0.7f));
  }
  for (int i = 0; i < 12; i++) {                   // flowers, only in good air
    int x = 5 + i * 11 + (i * 7) % 5, h = xaAt(x), y = WW_FLOOR - 6 - wwF.bar[h] - i % 3;
    if (wwF.lvl[h] > 1 || xaAt(x - 2) != h || xaAt(x + 2) != h) continue;
    if (wwF.lvl[h]) {                              // fair air has pollen in it: dandelion clocks, their seeds fly off (xaFloat)
      if (i % 2 || !xaWarm(h, 41)) continue;
      for (int k = y; k < WW_FLOOR - 3; k++) px(x, k, 0x8CA028);
      for (int r = -3; r <= 3; r++) for (int c = -3; c <= 3; c++) { int d = r * r + c * c; if (d < 11 && (d > 4 || !((r + c) & 1))) px(x + c, y - 2 + r, !d ? 0xB48C46 : d > 7 ? 0xBEC8DC : 0xFFFFFF); }
      continue;
    }
    if (!xaWarm(h, 41)) {                          // little fir trees with snow on them in the cold
      int a = 10 + i % 3 * 2;
      for (int r = 0; r < a; r++) { int w = (r % 4 + 1) / 2 + r / 4; for (int c = -w; c <= w; c++) px(x + c, WW_FLOOR - 2 - wwF.bar[h] - a + r, r < 2 || (r % 4 == 3 && abs(c) == w) ? 0xFFFFFF : c < 0 ? 0x1EB45A : 0x0A6E3C); }
      continue;
    }
    int s = sinf(t * 1.6f + x * 0.21f) > 0.35f;
    for (int k = y + 2; k < WW_FLOOR - 3; k++) px(x, k, 0x28C83C);
    for (int r = -1; r <= 1; r++) for (int c = -1; c <= 1; c++) if (r || c) px(x + s + c, y + r, HEAD[i % 4]);
    px(x + s, y, i % 4 == 2 ? 0xFF6400 : 0xFFDC1E);
  }
}
static void xaSmoke() {
  static const uint32_t TONE[][2] = {{0, 0}, {0, 0}, {0x5A4628, 0xD2AA78}, {0x5A322D, 0xC88C7D}, {0x463055, 0xAA82BE}, {0x46202D, 0xAA6478}};
  float t = ww.n * 0.04f; bool any = false;
  uint8_t lvl[W];                                  // the level in every column
  for (int h = 0; h < 13; h++) for (int x = wwEdge(h); x < wwEdge(h + 1); x++) lvl[x] = wwF.lvl[h];
  for (int x = 0; x < W; x++) {
    int l = lvl[x], n = 0;
    for (int i = -4; i <= 4; i++) n += lvl[constrain(x + i, 0, W - 1)] > 1;
    any |= l > 1; wwFade[x] = l > 1 ? 255 * std::max(0, 2 * n - 9) / 9 : 0;   // thins out towards better air
    for (int q = 0; q < 2; q++) for (int j = 0; j < 3; j++) wwTone[x][q][j] = TONE[l][q] >> (16 - 8 * j) & 255;
  }
  if (any) {
    static const uint8_t B[][3] = {{1, 10, 26}, {2, 62, 27}, {0, 100, 26}}, F[][3] = {{2, 0, 29}, {0, 34, 28}, {1, 78, 30}, {3, 122, 31}};
    for (int i = 0; i < 3; i++) for (int x = (B[i][1] + (int)(t * 1.3f)) % 150 - 150; x < W; x += 150) wwCloud(B[i][0], x, B[i][2], 0.45f, -W, 2 * W);
    for (int i = 0; i < 4; i++) for (int x = (F[i][1] + (int)(t * 3)) % 150 - 150; x < W; x += 150) wwCloud(F[i][0], x, F[i][2], 1, -W, 2 * W);
  }
}
static void xaFloat() {                            // what hangs in the air: dandelion seeds, fireflies, or dust
  float t = ww.n * 0.04f;
  for (int i = 0; i < 22; i++) {
    float p = fmodf(i * 37.7f + t * (2.5f + i % 3), W + 6) - 3; int h = xaAt(p), l = wwF.lvl[h];
    int x = lroundf(p), y = 28 + (i * 11) % 18 + lroundf(1.5f * sinf(t * 1.3f + i));
    if (l == 0 && !xaWarm(h, 41)) { if (i % 2 && sinf(t * 3 + i * 1.9f) > 0.6f) wwDot(x, y, 0xC8E6FF); }   // crisp cold air glitters
    else if (l == 0 && !wwF.day[h]) { if (i % 2 && sinf(t * 2.2f + i * 1.9f) > 0) { wwDot(x, y, 0xE6FF50); wwDot(x + 1, y, 0x647814); } }
    else if (l == 0) ;                             // nothing: that is what makes it good
    else if (l == 1) { if (i % 3 == 0 && xaWarm(h, 41)) { for (int c = -1; c <= 1; c++) wwDot(x + c, y - 1 - !c, 0xFFFFFF); wwDot(x, y, 0xC8D2E6); wwDot(x, y + 1, 0xB48C46); } }
    else { wwDot(x, y + 6, mix(AQI_COLOR[l], 0xFFFFFF, 0.3f)); }
  }
}
static void xaButterfly() {
  static const char *const WING[] = {"aa...aa" "aba.aba" ".aabaa." "aba.aba" ".a...a.", ".a...a." ".ba.ab." "..aba.." "..a.a.." "......."};
  if (ww.fly < 0.02f) return;
  float t = ww.n * 0.04f; int x = lroundf(ww.x + 15 + 4 * sinf(t * 1.7f)), y = lroundf(29 + 3 * sinf(t * 2.9f) - 24 * (1 - ww.fly));
  const char *a = WING[ww.n / 3 & 1];
  for (wwPass = 0; wwPass < 2; wwPass++) for (int r = 0; r < 5; r++) for (int c = 0; c < 7; c++)
    if (a[r * 7 + c] != '.') wwPut(x + c, y + r, a[r * 7 + c] == 'a' ? 0xFF8C1E : 0xFFFFFF, false, 1);
}
static void xaBreath(int bx) {
  if (noBuddy) return;
  if (ww.sniff && ww.sniff < 20) for (int i = 0; i < 3; i++) {   // fresh air streams in
    int q = (ww.sniff + i * 3) % 10, x = bx + 22 - q - i, y = WW_FLOOR - 12 + (i - 1) * (10 - q) / 2;
    for (int k = 0; k < 3; k++) wwDot(x + k, y, k ? 0x3CA0E6 : 0xBEF0FF);
  }
  if (ww.cough > 2) for (int i = 0; i < 7; i++) {
    float q = ww.cough - 2; int x = bx + 6 + lroundf(q * (1 + i % 3 * 0.45f)), y = WW_FLOOR - 9 + lroundf((i - 3) * q * 0.22f);
    wwDot(x, y, 0xFFFFFF); if (i & 1) wwDot(x + 1, y, 0xBEBEBE);
  }
}
static void drawAirWalk(const ShowItem &, uint32_t, uint32_t ms) {
  wwPlay(ms);
  int a = aqiNow(), l = aqiCat(a);
  xaSmoke();
  xaGround();
  xaFloat();
  xaButterfly();
  wwBuddyScene();
  xaBreath(lroundf(ww.x));
  memset(canvas[WW_TOP], 0, (26 - WW_TOP) * sizeof(canvas[0]));   // nothing flies through the numbers
  for (int k = 0; k < 5; k++) {
    int v = xaAqi(k * 3);
    if (k) wgSmall(String(v), wgX(k), 18, AQI_COLOR[aqiCat(v)]);
    wgSmall(wgHour(k * 3), wgX(k), 56, WG_LABEL);
  }
  String s(a); setFont(10); int w = textWidth(s); setFont(9);
  int x = (W - w - 7 - textWidth(XA_WORD[l])) / 2;
  printAt(XA_WORD[l], x + w + 7, 16, AQI_COLOR[l]);
  setFont(10); printAt(s, x, 16, AQI_COLOR[l]);
}
// ---------- Trying it out: made-up air ----------
// POST /api/buddy?k=60 clean air on a warm day, 61 bad air that clears up, 62 a clean winter day (buttons on the card's
// page /buddy). Only in memory, like wwDemo (wxwalk.ino): the real numbers are back right after it.
static uint8_t xaDemo = 0;
static void xaDemoAsk(int k) { if (wwOn()) { xaDemo = k - 59; buttonAction = BTN_NEXT; } }   // ends what is on now
bool xaDemoPlay() {                                // loop(): true = it played one
  if (!xaDemo) return false;
  static const struct { uint8_t hr0; int8_t temp; uint8_t a[13]; } D[] = {
    {8, 68, {38, 36, 34, 33, 32, 31, 30, 30, 31, 32, 33, 35, 36}}, {7, 71, {178, 186, 192, 188, 176, 162, 148, 126, 104, 82, 62, 49, 44}},
    {9, 26, {34, 35, 36, 38, 41, 44, 46, 47, 49, 48, 45, 41, 38}}};
  const auto &d = D[xaDemo - 1]; xaDemo = 0;
  Weather *real = new (std::nothrow) Weather(wx);
  if (!real) return false;
  auto was = aq;
  bool f = wx.key.length() ? wxF() : true;
  if (!wx.key.length()) wx.key = "F";
  wx.hr0 = d.hr0; wx.hrN = 25;
  for (int h = 0; h < 25; h++) {
    int clock = (d.hr0 + h) % 24;
    wx.hrT[h] = f ? d.temp : roundf((d.temp - 32) / 1.8f); wx.hrCode[h] = 1; wx.hrPop[h] = 0; wx.hrDay[h] = clock > 6 && clock < 19;
  }
  aq.at = millis(); aq.aqi = d.a[0]; aq.hr0 = d.hr0; aq.n = AQ_HOURS;
  for (int i = 0; i < AQ_HOURS; i++) aq.h[i] = d.a[std::min(i, 12)];
  ShowItem it; it.type = 'w'; it.sec = 1; it.effect = FX_NONE;
  uint32_t frame = 0;
  SmallView sv;                                    // one P5: LED by LED
  effectInit(it); pjLabels = true;
  if (xaOn()) { wxMinMs = wwMs(1, false, 3); wxScreen(it, frame, smOn() ? swAirWalk : drawAirWalk); }
  aq = was; wx = *real; delete real;
  return true;
}
