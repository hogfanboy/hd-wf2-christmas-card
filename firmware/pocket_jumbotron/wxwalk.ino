#if HAS_BUDWALK
// ---------- The weather buddy walks the 12 hours (boards with HAS_BUDWALK) ----------
// The next 12 hours are one landscape: over each hour its own sky (sun, clouds, rain, snow, fog, moon and stars) and
// under it its own ground (sunlit grass, puddles, snow), so the whole day reads at a glance. The buddy walks through it
// and the weather happens to it: rain splashes off its umbrella, snow piles up on its hat and shows its footprints,
// clouds and night dim it, the sun moves along over it. It dresses for every hour, with no drawings per weather change:
// there are six pieces of clothing (WC_*), each hour's forecast says which ones it needs (wwDress), and only the pieces
// that differ move: off flies over the shoulder, on is the same path backwards. Under the best hour to go outside
// (wwBest) a dog waits with the time over it; the buddy stops there and walks it. The art is loose pieces from
// tools/make-buddy.py (BS_WALK_*), moved by whole LEDs. Rows: numbers 1-11, scene 12-35, ground 36-37, rain bars
// 39-52, hours 56-63. One step per 40 ms; wwMs plays the walk without drawing to know how long it takes.
enum { WC_SHADES, WC_UMB, WC_HAT, WC_MUFFS, WC_BAND, WC_SCARF, WC_COUNT };   // shades: 1 = pushed up, 2 = on
enum { WW_ENTER, WW_START, WW_WALK, WW_CHANGE, WW_PLAY, WW_END, WW_LEAVE, WW_DONE };
static const int WW_TOP = 12, WW_GROUND = 36;      // the scene's first row, the ground's row
static const int WW_NIGHT = 16;                    // added to a sky (WX_*) for a clear or partly cloudy night
static const float WW_STEP = 17 * 0.04f;           // LEDs per step
static struct {
  uint8_t phase, i;                                // i = the next hour to dress for
  int16_t j, n, len;                               // step in this phase, step since the start, steps of this change
  bool off, on, met, lead, trot;                   // clothes coming off / going on; dog: met, on the leash, moving
  int8_t best, side, face;                    // best hour (-1 = none), the dog's side of the buddy, its direction
  uint8_t kind[13]; bool snowy[13];                // every hour's sky (WX_*, + WW_NIGHT) and whether snow lies on its ground
  uint8_t sky;                                     // the sky over the buddy
  uint8_t from[WC_COUNT], to[WC_COUNT];
  float val[WC_COUNT], x, h, age, dog, light;      // clothes 0..1 (shades ..2), hour 0-12, seconds under this sky, how bright it is
  float pace;                                      // changes go quicker on a day with many of them
} ww;
static bool wwIsWet(int k) { return k == WX_RAIN || k == WX_SNOW || k == WX_STORM; }
static int wwKind(int h) { return wgKind(wx.hrCode[h], wx.hrT[h], wx.hrPop[h]); }
static int wwSkyId(int h) { int k = wwKind(h); return k + (!wx.hrDay[h] && (k == WX_SUN || k == WX_PARTLY) ? WW_NIGHT : 0); }
// The whole wardrobe rule: which pieces hour h needs. was = what it wears now: a few degrees of slack, so it doesn't
// dress and undress at every degree. Cold = 40F / 4C or less, hot = 85F / 29C or more.
static void wwDress(int h, const uint8_t *was, uint8_t *o) {
  float t = wx.hrT[h]; bool f = wxF(); int k = wwKind(h);
  bool cold = t <= (f ? 40 : 4) + (was && was[WC_SCARF] ? (f ? 3 : 2) : 0);
  bool hot = t >= (f ? 85 : 29) - (was && was[WC_BAND] ? (f ? 3 : 2) : 0);
  bool wet = k == WX_RAIN || k == WX_STORM;
  uint8_t r[WC_COUNT] = {0};
  r[WC_UMB] = wet; r[WC_SCARF] = cold; r[WC_HAT] = k == WX_SNOW;
  r[WC_MUFFS] = cold && k != WX_SNOW; r[WC_BAND] = hot && !cold && !wet && k != WX_SNOW;
  if (wx.hrDay[h] && (k == WX_SUN || k == WX_PARTLY)) r[WC_SHADES] = k == WX_SUN || r[WC_MUFFS] || r[WC_BAND] ? 2 : 1;   // no room on the forehead then
  memcpy(o, r, sizeof(r));
}
// The nicest hour to be outside: dry (under 30%), daylight, the best sky, then the most comfortable temperature (55-75F).
static int wwBest() {
  static const float SKY[] = {3, 2, 1, 0};         // sun, partly, cloud, fog
  int best = -1; float top = -1;
  for (int h = 0; h < 13; h++) {
    int k = wwKind(h);
    if (!wx.hrDay[h] || wx.hrPop[h] >= 30 || wwIsWet(k) || k > WX_FOG) continue;
    float t = wxF() ? wx.hrT[h] : wx.hrT[h] * 1.8f + 32;
    float s = SKY[k] - wx.hrPop[h] / 40.0f - fabsf(t - constrain(t, 55.f, 75.f)) / 12 + t / 500;
    if (best < 0 || s > top) { best = h; top = s; }
  }
  return best;                                     // -1: rain or dark all along, the dog stays home
}
static float wwX(float h) {                        // where hour h is: under its number
  int k = constrain((int)(h / 3), 0, 3);
  return wgX(k) + (wgX(k + 1) - wgX(k)) * (h / 3 - k);
}
static int wwEdge(int h) { return h <= 0 ? 0 : h >= 13 ? W : (int)lroundf((wwX(h - 1) + wwX(std::min(h, 12))) / 2); }   // the first column of hour h
static float wwLight(int sky) {                    // how bright it is under each sky
  static const float L[] = {1, 0.97f, 0.9f, 0.86f, 0.88f, 0.94f, 0.82f};
  return sky >= WW_NIGHT ? 0.86f : L[sky];
}
static void wwStart() {
  memset(&ww, 0, sizeof(ww));
  uint8_t a[WC_COUNT], b[WC_COUNT]; int changes = 0;
  wwDress(0, nullptr, a);
  for (int k = 0; k < WC_COUNT; k++) { ww.to[k] = a[k]; ww.val[k] = a[k]; }
  for (int h = 1; h < 13; h++) { wwDress(h, a, b); changes += memcmp(a, b, sizeof(a)) != 0; memcpy(a, b, sizeof(a)); }
  ww.pace = std::min(0.95f, 6.5f / std::max(1, changes));
  for (int h = 0; h < 13; h++) {                   // snow stays on the ground while it is freezing
    ww.kind[h] = wwSkyId(h);
    ww.snowy[h] = ww.kind[h] == WX_SNOW || (h && ww.snowy[h - 1] && wx.hrT[h] <= (wxF() ? 34 : 1));
  }
  ww.sky = ww.kind[0]; ww.age = 0; ww.light = wwLight(ww.sky);
  ww.i = 1; ww.x = -12; ww.face = 1;
  ww.best = wwBest(); ww.side = 1;
  if (ww.best >= 0) { ww.dog = wwX(ww.best); if (ww.dog > 100) ww.side = -1; }
}
static void wwPhase(int p) { ww.phase = p; ww.j = 0; }
static void wwFollow() {                           // the dog, the light and the sun follow the buddy
  if (ww.best >= 0) {
    ww.lead = (fabsf(ww.dog - ww.x) < 17.5f || ww.lead) && ww.h <= ww.best + 0.45f && ww.phase < WW_LEAVE;
    float to = ww.lead ? constrain(ww.x + 17 * ww.side, 6.f, 121.f) : wwX(ww.best);
    float nx = ww.dog + constrain(to - ww.dog, -2.4f, 2.4f);
    ww.trot = fabsf(nx - ww.dog) > 0.05f;
    ww.face = ww.lead ? ww.side : nx < ww.dog - 0.05f || (!ww.trot && ww.x < nx) ? -1 : 1;
    ww.dog = nx;
  }
  ww.light += (wwLight(ww.sky) - ww.light) * 0.12f;
}
static void wwNext() {                             // one step of 40 ms
  ww.n++; ww.age += 0.04f; ww.j++;
  switch (ww.phase) {
    case WW_ENTER: ww.x += WW_STEP * 1.5f; if (ww.x >= 11) { ww.x = 11; wwPhase(WW_START); } break;
    case WW_START: if (ww.j >= 17) wwPhase(WW_WALK); break;
    case WW_WALK: {
      ww.h = std::min(12.f, ww.h + WW_STEP * 12 / 106); ww.x = wwX(ww.h);
      if (ww.best >= 0 && !ww.met && ww.h >= std::min(12.f, ww.best + 0.1f)) { ww.met = true; wwPhase(WW_PLAY); break; }
      if (ww.i < 13 && ww.h >= ww.i - 0.5f) {      // into the next hour: its sky, and its clothes if they differ
        if (ww.kind[ww.i] != ww.sky) { ww.sky = ww.kind[ww.i]; ww.age = 0; }
        memcpy(ww.from, ww.to, sizeof(ww.to));
        wwDress(ww.i++, ww.from, ww.to);
        ww.off = ww.on = false;
        for (int k = 0; k < WC_COUNT; k++) { ww.off |= ww.to[k] < ww.from[k]; ww.on |= ww.to[k] > ww.from[k]; }
        if (ww.off || ww.on) { ww.len = std::max(6, (int)(ww.pace * (ww.off && ww.on ? 25 : 18.75f))); wwPhase(WW_CHANGE); }
      } else if (ww.h >= 12) wwPhase(WW_END);
      break; }
    case WW_CHANGE: {
      float q = ww.j / (float)ww.len;              // first off, then on
      for (int k = 0; k < WC_COUNT; k++) {
        int a = ww.from[k], b = ww.to[k];
        if (b < a) ww.val[k] = a + (b - a) * budSmooth((q - 0.12f) / (ww.on ? 0.4f : 0.75f));
        if (b > a) ww.val[k] = a + (b - a) * budSmooth((q - (ww.off ? 0.5f : 0.15f)) / (ww.off ? 0.42f : 0.65f));
      }
      if (ww.j >= ww.len) { for (int k = 0; k < WC_COUNT; k++) ww.val[k] = ww.to[k]; wwPhase(WW_WALK); }
      break; }
    case WW_PLAY: if (ww.j >= 47) wwPhase(WW_WALK); break;
    case WW_END: if (ww.j >= 35) wwPhase(WW_LEAVE); break;
    case WW_LEAVE: ww.x += WW_STEP * 1.5f; if (ww.x >= 142) wwPhase(WW_DONE); break;
  }
  wwFollow();
}
static uint32_t wwMs(uint32_t sec) {               // how long the screen lasts: whole walks, at least sec seconds
  uint32_t n = 0;
  for (wwStart(); ww.phase != WW_DONE && n < 2000; n++) wwNext();
  uint32_t one = std::max<uint32_t>(n, 1) * 40;
  ww.n = 0; ww.phase = WW_DONE;                    // the first picture starts a new walk
  return (sec * 1000 + one - 1) / one * one;
}

// ---------- Drawing ----------
static int wwTopRow[W];                            // the buddy's highest LED in each column (99 = none), for rain and snow
static uint8_t wwPass;                             // 0 = a black edge around everything, 1 = the colors
static bool wwFree(int x, int y) { return (unsigned)x < (unsigned)W && y >= WW_TOP && y < WW_GROUND; }
static void wwDot(int x, int y, uint32_t c) { if (wwFree(x, y)) px(x, y, c); }
static void wwPut(int x, int y, uint32_t c, bool buddy, float light) {
  if (!wwFree(x, y)) return;
  if (wwPass) { px(x, y, mix(0, c, light)); return; }
  for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) wwDot(x + i, y + j, 0);
  if (buddy && y < wwTopRow[x]) wwTopRow[x] = y;
}
static uint32_t wwPal(uint8_t ix) { return pgm_read_byte(&BUD_PAL[ix][0]) << 16 | pgm_read_byte(&BUD_PAL[ix][1]) << 8 | pgm_read_byte(&BUD_PAL[ix][2]); }
static void wwPiece(int id, int x, int y, int cols = 99) {   // piece id with the body's top left at x, y; its first cols columns
  budUnpack(id); const BudSprite &s = BUD_SPR[id];
  for (int r = 0; r < s.h; r++) for (int c = 0; c < s.w && c < cols; c++) {
    uint8_t ix = budPix[r * s.w + c];
    if (ix) wwPut(x - s.ax + c, y - s.ay + r, wwPal(ix), true, ww.light);
  }
}
// A piece on its way: on = 1 worn, less = along the arc over the shoulder and down behind it.
static void wwToss(int id, float on, int x, int y) {
  if (on < 0.03f) return;
  float q = 1 - on;
  wwPiece(id, x - lroundf(17 * q), y + lroundf(13 * q * q - 9 * sinf(PI * std::min(1.f, q * 1.15f))));
}
static void wwBuddyDraw(int x, int y) {
  const float *v = ww.val;
  int k = ww.sky & 15; bool walk = ww.phase == WW_ENTER || ww.phase == WW_WALK || ww.phase == WW_LEAVE;
  bool cold = v[WC_SCARF] > 0.5f, hot = v[WC_BAND] > 0.5f;
  int step = walk ? (int)((ww.x + 12) / 3) & 1 : 0;
  for (int f = 0; f < 2; f++) for (int i = 0; i < 3; i++) {   // two feet
    int fx = walk ? (f ? (step ? 9 : 7) : (step ? 2 : 4)) : (f ? 8 : 3);
    wwPut(x + fx + i, y + 12, 0xFF9614, true, ww.light);
    if (!walk || (f == 0) != (step == 1)) wwPut(x + fx + i, y + 13, 0xBE5A00, true, ww.light);
  }
  wwPiece(BS_WALK_BODY, x, y);
  wwPiece(cold && k != WX_SNOW ? BS_WALK_CHEEKS_COLD : hot ? BS_WALK_CHEEKS_HOT : BS_WALK_CHEEKS, x, y);
  int eyes = walk ? BS_WALK_EYES_RIGHT : BS_WALK_EYES, mouth = BS_WALK_SMILE;
  if (ww.phase == WW_CHANGE) {                     // looks up, surprised, then pleased
    float q = ww.j / (float)ww.len;
    eyes = q < 0.3f ? BS_WALK_EYES_UP : q > 0.85f ? BS_WALK_EYES_HAPPY : BS_WALK_EYES;
    mouth = q < 0.55f ? BS_WALK_OH : q > 0.85f ? BS_WALK_GRIN : BS_WALK_SMILE;
  } else if ((ww.phase == WW_PLAY && ww.j > 6) || (ww.phase == WW_END && ww.j > 7) || ww.phase == WW_LEAVE) {
    eyes = BS_WALK_EYES_HAPPY; mouth = BS_WALK_GRIN;
  } else if (k == WX_STORM && ww.n % 33 < 9) { eyes = BS_WALK_EYES_SHUT; mouth = BS_WALK_WAVY; }
  else {
    if (ww.n % 70 < 4) eyes = BS_WALK_EYES_BLINK;
    mouth = hot ? BS_WALK_PANT : cold && k != WX_SNOW ? (ww.n % 50 < 25 ? BS_WALK_WAVY : BS_WALK_SMILE) : ww.sky == WX_SUN || k == WX_SNOW ? BS_WALK_GRIN : BS_WALK_SMILE;
  }
  if (v[WC_SHADES] < 1.7f || eyes == BS_WALK_EYES_BLINK) wwPiece(eyes, x, y);   // (else hidden by the shades)
  wwPiece(mouth, x, y);
  if (v[WC_SCARF] > 0.05f) { wwPiece(BS_WALK_SCARF, x, y, lroundf(v[WC_SCARF] * 14)); wwPiece(walk && (ww.n / 5) & 1 ? BS_WALK_TAIL_UP : BS_WALK_TAIL, x, y); }
  wwToss(BS_WALK_BAND, v[WC_BAND], x, y);
  wwToss(BS_WALK_MUFFS, v[WC_MUFFS], x, y);
  wwToss(BS_WALK_HAT, v[WC_HAT], x, y);
  float s = v[WC_SHADES];                          // 2 = on the nose, 1 = pushed up, then off
  int glass = s == 2 && ww.n % 60 >= 20 && ww.n % 60 < 27 ? BS_WALK_SHADES_GLINT : BS_WALK_SHADES;
  if (s >= 1) wwPiece(glass, x, y - lroundf(3 * (2 - s))); else wwToss(glass, s, x, y - 3);
  float u = v[WC_UMB];
  if (u > 0.12f) wwPiece(u < 0.4f ? BS_WALK_UMB_SHUT : u < 0.8f ? BS_WALK_UMB_HALF : BS_WALK_UMB, x, y);
}
// The dog, 13 x 9 LEDs, looking right; rows 7-8 = its legs (standing, two steps), rows 1-3 of a wagging tail.
static const char *const WW_DOG = "........aaa..a......ddaaa.a......ddakaaaa.....ddaaak.aaaaaaarwww..aaaaaaaaww...baaaaaaaw...";
static const char *const WW_LEGS[] = {".a.b...a.b....w.b...w.b...", "..ab....ab.....w.....w....", "b..a..b..a...b..w..b...w.."};
static const char *const WW_TAIL = "a...a..aa";
static void wwDogDraw(int hop) {
  int gx = lroundf(ww.dog), k = ww.trot || (ww.lead && ww.phase == WW_WALK) ? 1 + (ww.n / 3) % 2 : 0;
  bool wag = (ww.lead || ww.n % 50 < 22) && (ww.n / 3) & 1;
  for (int r = 0; r < 9; r++) for (int c = 0; c < 13; c++) {
    char ch = r < 7 ? WW_DOG[r * 13 + c] : WW_LEGS[k][(r - 7) * 13 + c];
    if (wag && c < 3 && r >= 1 && r <= 3) ch = WW_TAIL[(r - 1) * 3 + c];
    if (ch == '.') continue;
    uint32_t col = ch == 'a' ? 0xF0A55A : ch == 'd' ? 0x964B19 : ch == 'w' ? 0xFFF2DC : ch == 'r' ? 0xFF2D2D : ch == 'b' ? 0xB97337 : 0;
    wwPut(gx + (c - 6) * ww.face, WW_GROUND - 9 + r - hop, col, false, 1);
  }
  if (wwPass && ww.lead && fabsf(ww.dog - ww.x - 17 * ww.side) < 3)      // the leash, from the hand to the collar's back
    for (int d = 8; d <= 11; d++) wwDot(lroundf(ww.x) + d * ww.side, WW_GROUND - 6 + (d > 8 && d < 11), 0xC83C3C);
}
static void wwLabel() {                            // the best hour's time over the dog
  String s = wgHour(ww.best);
  int w = -1;
  for (unsigned i = 0; i < s.length(); i++) w += wgChar(s[i], 0, 0, 0, false);
  int cx = constrain((int)lroundf(ww.dog), w / 2, W - 1 - w / 2);
  if (wwPass) wgSmall(s, cx, 19, 0xFFE15A);
  else for (int y = 19; y < 27; y++) for (int x = cx - w / 2 - 1; x <= cx + w / 2 + 1; x++) wwDot(x, y, 0);
}

// ---------- The landscape ----------
static bool wwBank(int k) { return k >= WX_CLOUD && k <= WX_STORM; }   // a sky with a closed cloud cover
static bool wwFlash() { return ww.n % 37 < 3 || (ww.n % 37 > 5 && ww.n % 37 < 8); }   // lightning flickers
// The part of the cloud bank from column a up to b, rounded at its ends; how bright it is comes per column.
static void wwCloud(int a, int b, int shift, const float *bright, bool roundA, bool roundB) {
  static const uint8_t FROM[] = {3, 2, 1, 1}, TO[] = {5, 6, 6, 6};     // the rows that are left near an end
  budUnpack(BS_WALK_CLOUDS);
  const BudSprite &s = BUD_SPR[BS_WALK_CLOUDS];
  for (int x = std::max(a, 0); x < std::min(b, W); x++) {
    int d = std::min(roundA ? x - a : 9, roundB ? b - 1 - x : 9);
    for (int y = d < 4 ? FROM[d] : 0; y < (d < 4 ? TO[d] : 6); y++) {
      uint8_t ix = budPix[y * s.w + ((x + shift) & 63)];
      if (ix && y < s.h) wwDot(x, WW_TOP + 1 + y, mix(0, wwPal(ix), bright[x]));
    }
  }
}
static const uint8_t WW_DISC[] = {0x1E, 0x3F, 0x3F, 0x3F, 0x3F, 0x1E};   // sun and moon: 6 x 6, rows 13-18
static void wwSunAt(int cx, bool big) {            // the sun, with twinkling rays when nothing covers it
  for (int y = 0; y < 6; y++) for (int x = 0; x < 6; x++) if (WW_DISC[y] >> x & 1) wwDot(cx - 3 + x, 13 + y, y + x < 4 ? 0xFFF5A0 : y + x < 8 ? 0xFFD228 : 0xFFA50F);
  static const int8_t RAY[][4] = {{-5, 2, -6, 2}, {4, 3, 5, 3}, {-5, 6, -6, 7}, {4, 6, 5, 7}, {-5, -1, 4, -1}, {-1, 7, -1, 8}, {0, 7, 0, 8}};   // two dots each, from the disc's top middle
  if (big) for (int i = 0; i < 7; i++) {
    uint32_t c = (ww.n / 6 + i) % 4 ? 0xFFBE1E : 0x8C5A0A;
    wwDot(cx + RAY[i][0], 13 + RAY[i][1], c); wwDot(cx + RAY[i][2], 13 + RAY[i][3], c);
  }
}
static void wwMoonAt(int cx) {
  for (int y = 0; y < 6; y++) for (int x = 0; x < 6; x++) if (WW_DISC[y] >> x & 1)
    wwDot(cx - 3 + x, 13 + y, (x == 2 && y == 1) || (x == 3 && y == 4) || (x == 4 && y == 2) ? 0xB4AA82 : x + y < 6 ? 0xFFF8DC : 0xDCD2AA);
}
static void wwLandscape() {                        // sky and ground of all 13 hours, before the buddy
  uint8_t hour[W]; float bright[W];
  static const float B[] = {1, 1, 0.8f, 0.5f, 0.5f, 0.85f, 0.32f};
  for (int h = 0; h < 13; h++) for (int x = wwEdge(h); x < wwEdge(h + 1); x++) hour[x] = h;
  float t = ww.n * 0.04f; int bx = lroundf(ww.x);
  for (int x = 0; x < W; x++) {                    // cloud colors melt into each other over 8 columns
    float s = 0; int n = 0;
    for (int i = x - 4; i <= x + 4; i++) if ((unsigned)i < (unsigned)W) {
      int k = ww.kind[hour[i]] & 15; if (!wwBank(k)) continue;
      s += k == WX_STORM && wwFlash() ? 0.9f : B[k] * (wx.hrDay[hour[i]] ? 1 : 0.8f); n++;
    }
    bright[x] = n ? s / n : 0.9f;
  }
  for (int h = 0; h < 13;) {                       // one stretch of the same kind of sky at a time
    int k = ww.kind[h], e = h + 1; bool bank = wwBank(k);
    while (e < 13 && (bank ? wwBank(ww.kind[e]) : ww.kind[e] == k)) e++;
    int a = wwEdge(h), b = wwEdge(e);
    if (bank) wwCloud(a - (h ? 1 : 0), b + (e < 13 ? 1 : 0), 0, bright, h > 0, e < 13);
    else if ((k & 15) == WX_SUN) {                 // clear: the sun (or moon) moves along over the buddy
      int lo = std::min((a + b) / 2, a + 5), hi = std::max((a + b) / 2, b - 6), cx = constrain(bx, lo, hi);
      if (k == WX_SUN) {
        for (int i = 0; i < 3; i++) for (int d = 0; d < 13; d++) {     // sunbeams, shimmering down to the ground
          int x = cx + (i - 1) * (5 + d / 2), y = 23 + d;
          if (x >= a && x < b && (d - ww.n / 3 + i) % 4) wwDot(x, y, 0x82600F);
        }
        wwSunAt(cx, true);
      } else wwMoonAt(cx);
    }
    if (k >= WW_NIGHT) for (int i = 0; i < 18; i++) {                  // stars
      int x = 3 + i * 7 + (i * 5) % 5, y = 13 + (i * 7) % 16; uint8_t v = 70 + sin8(ww.n * 3 + i * 51) * 7 / 10;
      if (x >= a && x < b) wwDot(x, y, v << 16 | v << 8 | v);
    }
    if ((k & 15) == WX_PARTLY) {                   // partly: small clouds, each with the sun (or moon) looking out behind it
      int n = std::max(1, (b - a + 6) / 24);
      float flat[W]; for (float &f : flat) f = k == WX_PARTLY ? 1 : 0.6f;
      for (int i = 0; i < n; i++) {
        int c = a + (b - a) * (2 * i + 1) / (2 * n) + (sin8(ww.n + i * 90) - 128) / 100, half = std::min(7, (b - a) / 2);
        if (k == WX_PARTLY) wwSunAt(c - half + 3, false); else wwMoonAt(c - half + 3);
        for (int x = c - half + 2; x < c + half + 2; x++) for (int y = 2; y < 8; y++) if (x > c - half + 3 || y > 4) wwDot(x, WW_TOP + y, 0);
        wwCloud(c - half + 2, c + half + 2, 26 - c, flat, true, true);
      }
    }
    h = e;
  }
  for (int x = 0; x < W; x++) {                    // the ground
    int h = hour[x], k = ww.kind[h]; bool day = wx.hrDay[h];
    uint32_t c = k == WX_SUN ? 0x82D21E : k == WX_PARTLY ? 0x46A01E : 0x287828, d = 0x0F3C14;
    if (!day) { c = 0x14503C; d = 0x0A281E; }
    if (k == WX_RAIN || k == WX_STORM) { bool wet = (x * 5 + 3) % 11 < 6; c = wet ? ((x + ww.n / 4) % 7 ? 0x1E50AA : 0x64AAF0) : 0x1E5A28; }
    if (ww.snowy[h]) {                             // snow, with the buddy's footprints behind it
      bool step = x < bx - 5 && x % 6 < 2;
      c = step ? 0x465A82 : day ? 0xE6F0FF : 0x96AAD2; d = day ? 0x78879F : 0x465578;
    }
    if (k == WX_SUN && abs(x - bx) < 6) c = 0x2D5A0A;                  // its shadow
    px(x, WW_GROUND, c); px(x, WW_GROUND + 1, d);
  }
}
static void wwWeather() {                          // what falls or drifts over everything; it lands on the buddy where it stands
  float t = ww.n * 0.04f;
  for (int h = 0; h < 13; h++) {
    int k = ww.kind[h], a = wwEdge(h), b = wwEdge(h + 1);
    for (int x = a; x < b; x++) {
      int top = std::min(wwTopRow[x], WW_GROUND), seed = x * 37 % 23;
      if ((k == WX_RAIN && x % 3 == 1) || (k == WX_STORM && x % 2)) {
        for (int two = 0; two < 2; two++) {
          int y = 19 + (int)fmodf(t * (24 + seed % 9) + seed * 3.7f + two * 11, 20);
          if (y < top) { wwDot(x, y, 0x82C8FF); if (y > 19) wwDot(x, y - 1, 0x2A64D2); }
          else if (y - top < 2) { wwDot(x - 1, top - 1, 0xA0D2FF); wwDot(x + 1, top - 1, 0xA0D2FF); }   // splash: umbrella, dog or ground
        }
      }
      if (k == WX_SNOW && x % 3 == 1) {
        int y = 19 + (int)fmodf(t * (5 + seed % 4) + seed * 2.9f, 17), X = x + ((int)(t * 1.4f + seed) & 1), y2 = 19 + (y - 10) % 17;
        if (y < top) wwDot(X, y, 0xFFFFFF);
        if (y2 < top) wwDot(X, y2, 0xB4C8F0);
      }
    }
    if (k == WX_FOG) for (int i = 0; i < 4; i++) for (int x = a; x < b; x++) {
      int y = 21 + i * 4;
      if (((x + (int)(4 * sinf(t * 0.7f + i * 1.7f)) + i * 9 + 64) % 19) < 14) budPx(x, y, 0x8C96A8, 0.5f);
    }
    if (k == WX_STORM && wwFlash() && (h == 0 || ww.kind[h - 1] != WX_STORM)) {   // one bolt per storm, somewhere else each time
      int e = h; while (e < 12 && ww.kind[e + 1] == WX_STORM) e++;
      static const int8_t BOLT[] = {0, -1, -1, -2, -3, -1, 0, -1, -1, -2, -2, -3, -3, -4};
      int w = wwEdge(e + 1) - a, x = a + 3 + (ww.n / 37 * 13) % std::max(1, w - 3);
      for (int i = 0; i < 14; i++) if (19 + i < std::min(WW_GROUND, wwTopRow[constrain(x + BOLT[i], 0, W - 1)])) wwDot(x + BOLT[i], 19 + i, i % 5 ? 0xFFF07A : 0xFFFFFF);
    }
  }
}
static void wwBuddyScene() {
  int bx = lroundf(ww.x), k = ww.sky; float light = ww.light;
  bool walk = ww.phase == WW_ENTER || ww.phase == WW_WALK || ww.phase == WW_LEAVE;
  auto hop = [&](float shift) { return ww.phase == WW_PLAY && ww.j > 6 && ww.j < 40 ? (int)lroundf(2 * fabsf(sinf(PI * ww.j * 0.1f + shift))) : 0; };
  int x = bx - 7, y = WW_GROUND - 14 - hop(0);
  if (k == WX_STORM && ww.n % 37 < 6 && ww.phase != WW_CHANGE) y -= 1;   // jumps at the lightning
  if (k == WX_STORM && wwFlash()) ww.light = 1;
  for (int i = 0; i < W; i++) wwTopRow[i] = 99;
  if (ww.best >= 0) for (wwPass = 0; wwPass < 2; wwPass++) { wwLabel(); wwDogDraw(hop(1.2f)); }
  for (wwPass = 0; wwPass < 2; wwPass++) wwBuddyDraw(x, y);
  ww.light = light;
  if (k == WX_SNOW && ww.val[WC_HAT] > 0.9f) {     // snow piles up on the hat
    int deep = ww.age < 1.6f ? 0 : ww.age < 3 ? 1 : 2;
    for (int i = 0; i < deep; i++) for (int X = bx - 5 + i * 2; X <= bx + 4 - i * 2; X++)
      if ((unsigned)X < (unsigned)W && wwTopRow[X] < 99) wwDot(X, wwTopRow[X] - 1 - i, 0xFFFFFF);
  }
  if (ww.phase == WW_CHANGE && ww.from[WC_HAT] && !ww.to[WC_HAT] && ww.age < 0.7f)    // and flies off with it
    for (int i = 0; i < 8; i++) { float an = PI + i * PI / 7, r = 6 + ww.age * 16; wwDot(bx + (int)lroundf(r * cosf(an)), y + 2 + (int)lroundf(r * sinf(an) + ww.age * ww.age * 24), 0xFFFFFF); }
  if (walk && (k == WX_RAIN || k == WX_STORM)) {   // splashes through the puddles
    int s = (int)((ww.x + 12) * 1.5f) % 5;
    if (s < 3) for (int d = -1; d <= 1; d += 2) wwDot(bx + d * (6 + s), WW_GROUND - 1 - (s == 1 ? 1 : 0), 0x64AAF0);
  }
  if (ww.phase == WW_CHANGE) return;
  float t = ww.n * 0.04f;
  if (ww.val[WC_SCARF] > 0.9f && k != WX_SNOW) {   // breath in the cold
    float q = fmodf(t * 0.8f, 1);
    if (q < 0.6f) { int X = bx + 8 + (int)(5 * q), Y = WW_GROUND - 6 - (int)(3 * q); wwDot(X, Y, 0xD2E6FF); wwDot(X + 1, Y, 0x8296BE); }
  }
  if (ww.val[WC_BAND] > 0.9f) { float q = fmodf(t * 0.9f, 1); int Y = WW_GROUND - 10 + (int)(7 * q * q); wwDot(bx - 8, Y, 0x3C96FF); wwDot(bx - 8, Y - 1, 0x8CD2FF); }   // sweat
}
static void wwPlay(uint32_t ms) {                  // plays up to this time of the screen; a new screen or a finished walk starts over
  static uint32_t done = 0;
  uint32_t k = ms / 40;
  if (!k || k < done) { wwStart(); done = k; }
  for (; done < k; done++) { wwNext(); if (ww.phase == WW_DONE) wwStart(); }
}
static void drawHoursWalk(const ShowItem &, uint32_t, uint32_t ms) {
  wwPlay(ms);
  wwLandscape();
  wwBuddyScene();
  wwWeather();
  for (int h = 0; h < 13; h++) {                   // the chance of rain, each bar under its own stretch of sky
    int pop = wx.hrPop[h], b = (int)lroundf(pop * 0.13f);
    for (int x = std::max(4, wwEdge(h)); x < std::min(124, wwEdge(h + 1) - 1); x++) for (int y = 52 - b; y < 53; y++) px(x, y, b ? wgRain(pop) : WG_BASE);
  }
  for (int k = 0; k < 5; k++) {
    wgBig(wx.hrT[k * 3], wgX(k), 1, tempColor(wx.hrT[k * 3]));
    wgSmall(wgHour(k * 3), wgX(k), 56, WG_LABEL);
  }
}
#endif
