#if HAS_BUDWALK
// ---------- The weather buddy walks the 12 hours (boards with HAS_BUDWALK) ----------
// It walks along the temperature line from now to 12 hours ahead, one sky picture (the hour it is at) moving with it,
// and dresses for every hour. No drawings per weather change: there are six pieces of clothing (WC_*), each hour's
// forecast says which ones it needs (wwDress), and only the pieces that differ move: off flies over the shoulder, on is
// the same path backwards. Under the best hour to go outside (wwBest) a dog waits with the time over it; the buddy
// stops there and walks it. The art is loose pieces from tools/make-buddy.py (BS_WALK_*), moved by whole LEDs.
// Everything stays between the numbers (rows 1-11) and the temperature line. One step per 40 ms; wwMs plays the walk
// without drawing to know how long it takes, so the screen always lasts whole walks.
enum { WC_SHADES, WC_UMB, WC_HAT, WC_MUFFS, WC_BAND, WC_SCARF, WC_COUNT };   // shades: 1 = pushed up, 2 = on
enum { WW_ENTER, WW_START, WW_WALK, WW_CHANGE, WW_PLAY, WW_END, WW_LEAVE, WW_DONE };
static const int WW_TOP = 12;                      // first row under the numbers
static const float WW_STEP = 17 * 0.04f;           // LEDs per step
static struct {
  uint8_t phase, i;                                // i = the next hour to dress for
  int16_t j, n, len;                               // step in this phase, step since the start, steps of this change
  bool off, on, met, lead, trot;                   // clothes coming off / going on; dog: met, on the leash, moving
  int8_t best, side, face, cur;                    // best hour (-1 = none), the dog's side of the buddy, its direction, the sky's side
  int8_t sky, was;                                 // sky picture now and before: WX_* (+ 16 at night)
  uint8_t from[WC_COUNT], to[WC_COUNT];
  float val[WC_COUNT], x, h, age, dog, sx;         // clothes 0..1 (shades ..2), hour 0-12, seconds since the sky changed
  float pace;                                      // changes go quicker on a day with many of them
} ww;
static bool wwIsWet(int k) { return k == WX_RAIN || k == WX_SNOW || k == WX_STORM; }
static int wwKind(int h) { return wgKind(wx.hrCode[h], wx.hrT[h], wx.hrPop[h]); }
static int wwSkyId(int h) { int k = wwKind(h); return k + (!wx.hrDay[h] && (k == WX_SUN || k == WX_PARTLY) ? 16 : 0); }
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
static float wwX(float h) {                        // where hour h is: under its number (wgX)
  int k = constrain((int)(h / 3), 0, 3);
  return wgX(k) + (wgX(k + 1) - wgX(k)) * (h / 3 - k);
}
static void wwStart() {
  memset(&ww, 0, sizeof(ww));
  uint8_t a[WC_COUNT], b[WC_COUNT]; int changes = 0;
  wwDress(0, nullptr, a);
  for (int k = 0; k < WC_COUNT; k++) { ww.to[k] = a[k]; ww.val[k] = a[k]; }
  for (int h = 1; h < 13; h++) { wwDress(h, a, b); changes += memcmp(a, b, sizeof(a)) != 0; memcpy(a, b, sizeof(a)); }
  ww.pace = std::min(0.95f, 6.5f / std::max(1, changes));
  ww.sky = ww.was = wwSkyId(0); ww.age = 9;
  ww.i = 1; ww.x = -12; ww.face = 1;
  ww.best = wwBest(); ww.side = 1;
  if (ww.best >= 0) { ww.dog = wwX(ww.best); if (ww.dog > 100) ww.side = -1; }
  ww.cur = 18; ww.sx = 99;
}
static void wwPhase(int p) { ww.phase = p; ww.j = 0; }
static void wwDogSky() {                           // the dog and the sky picture follow the buddy
  float X = ww.best >= 0 ? wwX(ww.best) : 0, bx = constrain(ww.x, 11.f, 117.f);
  if (ww.best >= 0) {
    bool near = fabsf(ww.dog - ww.x) < 17.5f || ww.lead;
    ww.lead = near && ww.h <= ww.best + 0.45f && ww.phase < WW_LEAVE;
    float to = ww.lead ? constrain(ww.x + 17 * ww.side, 6.f, 121.f) : X;
    float nx = ww.dog + constrain(to - ww.dog, -2.4f, 2.4f);
    ww.trot = fabsf(nx - ww.dog) > 0.05f;
    ww.face = ww.lead ? ww.side : nx < ww.dog - 0.05f || (!ww.trot && ww.x < nx) ? -1 : 1;
    ww.dog = nx;
  }
  static const int8_t SIDE[] = {18, -18, 36, -36};
  auto fits = [&](int c) { return bx + c >= 9 && bx + c <= 118 && (ww.best < 0 || fabsf(bx + c - ww.dog) >= 17); };
  if (!fits(ww.cur)) for (int8_t c : SIDE) if (fits(c)) { ww.cur = c; break; }
  if (ww.sx > 90) ww.sx = ww.cur;
  ww.sx += constrain(ww.cur - ww.sx, -3.2f, 3.2f);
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
        int s = wwSkyId(ww.i);
        if (s != ww.sky) { ww.was = ww.sky; ww.sky = s; ww.age = 0; }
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
  wwDogSky();
}
static uint32_t wwMs(uint32_t sec) {               // how long the screen lasts: whole walks, at least sec seconds
  uint32_t n = 0;
  for (wwStart(); ww.phase != WW_DONE && n < 2000; n++) wwNext();
  uint32_t one = std::max<uint32_t>(n, 1) * 40;
  ww.n = 0; ww.phase = WW_DONE;                    // the first picture starts a new walk
  return (sec * 1000 + one - 1) / one * one;
}

// ---------- Drawing ----------
static int wwTopRow[W];                            // the group's highest LED in each column (99 = none), for the rain
static int8_t wwRow[W];                            // the temperature line's top row in each column: nothing is drawn on the line
static uint8_t wwPass;                             // 0 = a black edge around everything, 1 = the colors
static bool wwFree(int x, int y) { return (unsigned)x < (unsigned)W && y >= WW_TOP && y < wwRow[x]; }
static void wwDot(int x, int y, uint32_t c) { if (wwFree(x, y)) px(x, y, c); }
static void wwPut(int x, int y, int ground, uint32_t c, bool buddy) {
  if (y >= ground || !wwFree(x, y)) return;
  if (wwPass) { px(x, y, c); return; }
  for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++)
    if (y + j < ground) wwDot(x + i, y + j, 0);
  if (buddy && y < wwTopRow[x]) wwTopRow[x] = y;
}
static void wwPiece(int id, int x, int y, int ground, int cols = 99) {   // piece id with the body's top left at (x, y), its first cols columns
  budUnpack(id); const BudSprite &s = BUD_SPR[id];
  for (int r = 0; r < s.h; r++) for (int c = 0; c < s.w && c < cols; c++) {
    uint8_t ix = budPix[r * s.w + c];
    if (ix) wwPut(x - s.ax + c, y - s.ay + r, ground, pgm_read_byte(&BUD_PAL[ix][0]) << 16 | pgm_read_byte(&BUD_PAL[ix][1]) << 8 | pgm_read_byte(&BUD_PAL[ix][2]), true);
  }
}
// A piece on its way: on = 1 worn, less = along the arc over the shoulder and down behind it.
static void wwToss(int id, float on, int x, int y, int ground) {
  if (on < 0.03f) return;
  float q = 1 - on;
  wwPiece(id, x - lroundf(17 * q), y + lroundf(13 * q * q - 9 * sinf(PI * std::min(1.f, q * 1.15f))), ground);
}
static void wwBuddyDraw(int x, int y, int ground) {
  const float *v = ww.val;
  int k = ww.sky & 15; bool walk = ww.phase == WW_ENTER || ww.phase == WW_WALK || ww.phase == WW_LEAVE;
  bool cold = v[WC_SCARF] > 0.5f, hot = v[WC_BAND] > 0.5f;
  int step = walk ? (int)((ww.x + 12) / 3) & 1 : 0;
  for (int f = 0; f < 2; f++) for (int i = 0; i < 3; i++) {   // two feet
    int fx = walk ? (f ? (step ? 9 : 7) : (step ? 2 : 4)) : (f ? 8 : 3);
    wwPut(x + fx + i, y + 12, ground, 0xFF9614, true);
    if (!walk || (f == 0) != (step == 1)) wwPut(x + fx + i, y + 13, ground, 0xBE5A00, true);
  }
  wwPiece(BS_WALK_BODY, x, y, ground);
  wwPiece(cold && k != WX_SNOW ? BS_WALK_CHEEKS_COLD : hot ? BS_WALK_CHEEKS_HOT : BS_WALK_CHEEKS, x, y, ground);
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
  if (v[WC_SHADES] < 1.7f || eyes == BS_WALK_EYES_BLINK) wwPiece(eyes, x, y, ground);   // (else hidden by the shades)
  wwPiece(mouth, x, y, ground);
  if (v[WC_SCARF] > 0.05f) { wwPiece(BS_WALK_SCARF, x, y, ground, lroundf(v[WC_SCARF] * 14)); wwPiece(walk && (ww.n / 5) & 1 ? BS_WALK_TAIL_UP : BS_WALK_TAIL, x, y, ground); }
  wwToss(BS_WALK_BAND, v[WC_BAND], x, y, ground);
  wwToss(BS_WALK_MUFFS, v[WC_MUFFS], x, y, ground);
  wwToss(BS_WALK_HAT, v[WC_HAT], x, y, ground);
  float s = v[WC_SHADES];                          // 2 = on the nose, 1 = pushed up, then off
  int glass = s == 2 && ww.n % 60 >= 20 && ww.n % 60 < 27 ? BS_WALK_SHADES_GLINT : BS_WALK_SHADES;
  if (s >= 1) wwPiece(glass, x, y - lroundf(3 * (2 - s)), ground); else wwToss(glass, s, x, y - 3, ground);
  float u = v[WC_UMB];
  if (u > 0.12f) wwPiece(u < 0.4f ? BS_WALK_UMB_SHUT : u < 0.8f ? BS_WALK_UMB_HALF : BS_WALK_UMB, x, y, ground);
}
// The dog, 13 x 9 LEDs, looking right; rows 7-8 = its legs (standing, two steps), rows 1-3 of a wagging tail.
static const char *const WW_DOG = "........aaa..a......ddaaa.a......ddakaaaa.....ddaaak.aaaaaaarwww..aaaaaaaaww...baaaaaaaw...";
static const char *const WW_LEGS[] = {".a.b...a.b....w.b...w.b...", "..ab....ab.....w.....w....", "b..a..b..a...b..w..b...w.."};
static const char *const WW_TAIL = "a...a..aa";
static void wwDogDraw(int ground, int hop) {
  int gx = lroundf(ww.dog), k = ww.trot || (ww.lead && ww.phase == WW_WALK) ? 1 + (ww.n / 3) % 2 : 0;
  bool wag = (ww.lead || ww.n % 50 < 22) && (ww.n / 3) & 1;
  for (int r = 0; r < 9; r++) for (int c = 0; c < 13; c++) {
    char ch = r < 7 ? WW_DOG[r * 13 + c] : WW_LEGS[k][(r - 7) * 13 + c];
    if (wag && c < 3 && r >= 1 && r <= 3) ch = WW_TAIL[(r - 1) * 3 + c];
    if (ch == '.') continue;
    uint32_t col = ch == 'a' ? 0xF0A55A : ch == 'd' ? 0x964B19 : ch == 'w' ? 0xFFF2DC : ch == 'r' ? 0xFF2D2D : ch == 'b' ? 0xB97337 : 0;
    wwPut(gx + (c - 6) * ww.face, ground - 9 + r - hop, ground, col, false);
  }
  if (wwPass && ww.lead && fabsf(ww.dog - ww.x - 17 * ww.side) < 3)      // the leash, from the hand to the collar's back
    for (int d = 8; d <= 11; d++) wwDot(lroundf(ww.x) + d * ww.side, ground - 6 + (d > 8 && d < 11), 0xC83C3C);
}
static void wwLabel() {                            // the best hour's time over the dog
  String s = wgHour(ww.best);
  int w = -1, cx = lroundf(ww.dog);
  for (unsigned i = 0; i < s.length(); i++) w += wgChar(s[i], 0, 0, 0, false);
  cx = constrain(cx, w / 2, W - 1 - w / 2);
  if (!wwPass) { for (int y = WW_TOP; y < 21; y++) for (int x = cx - w / 2 - 1; x <= cx + w / 2 + 1; x++) wwDot(x, y, 0); return; }
  wgSmall(s, cx, 13, 0xFFE15A);
}
static void wwSky(uint32_t frame) {                // drawn before the temperature line: this hour's sky beside the buddy
  int x = lroundf(constrain(ww.x, 11.f, 117.f) + ww.sx); float m = ww.age / 0.35f;
  if (m < 1) { wxAlpha = 255 * (1 - m); wxMiniDN(ww.was & 15, ww.was < 16, x, 21, frame); wxAlpha = std::max(1, (int)(255 * m)); }
  wxMiniDN(ww.sky & 15, ww.sky < 16, x, 21, frame);
  wxAlpha = 255;
}
static void wwDraw() {                             // drawn after the line: the dog, the weather around the buddy, the buddy
  int bx = lroundf(ww.x), ground = wgTop(bx), k = ww.sky & 15;
  auto hop = [&](float shift) { return ww.phase == WW_PLAY && ww.j > 6 && ww.j < 40 ? (int)lroundf(2 * fabsf(sinf(PI * ww.j * 0.1f + shift))) : 0; };
  int x = bx - 7, y = ground - 14 - hop(0), dg = ww.best >= 0 ? wgTop(lroundf(ww.dog)) : 0, dh = hop(1.2f);
  for (int i = 0; i < W; i++) { wwTopRow[i] = 99; wwRow[i] = i < 4 || i > 123 ? 36 : wgTop(i); }
  if (ww.best >= 0) for (wwPass = 0; wwPass < 2; wwPass++) { wwLabel(); wwDogDraw(dg, dh); }
  wwPass = 0; wwBuddyDraw(x, y, ground);
  float t = ww.n * 0.04f;
  if (k == WX_RAIN || k == WX_STORM) {             // rain around it, splashing off the umbrella
    for (int i = 0; i < 9; i++) {
      int X = bx - 13 + i * 3 + (i & 1), Y = WW_TOP + (int)fmodf((t + i * 0.29f) * (30 + (i % 3) * 7), ground - WW_TOP + 2);
      if ((unsigned)X >= (unsigned)W) continue;
      int top = std::min(wwTopRow[X], ground);
      if (Y < top) { wwDot(X, Y, 0x78BEFF); wwDot(X, Y - 1, 0x2A64D2); }
      else if (Y - top < 3 && top < ground) { wwDot(X - 1, top - 1, 0xC8E6FF); wwDot(X + 1, top - 1, 0xC8E6FF); }
    }
    if (k == WX_STORM && ww.n % 33 < 5) {
      static const int8_t BOLT[][2] = {{0, 0}, {-1, 1}, {-1, 2}, {-2, 3}, {-1, 3}, {0, 3}, {-1, 4}, {-2, 5}, {-2, 6}, {-3, 7}};
      for (auto &p : BOLT) wwDot(bx + (ww.sx > 0 ? -13 : 15) + p[0], 13 + p[1], 0xFFF07A);
    }
  }
  if (k == WX_SNOW) {
    static const int8_t FL[6][3] = {{-14, 7, 0}, {11, 9, 5}, {-5, 6, 9}, {6, 8, 3}, {-10, 5, 7}, {14, 6, 2}};   // x, speed, phase
    for (int i = 0; i < 6; i++) wwDot(bx + FL[i][0] + (((int)(t * 1.5f + i)) & 1), WW_TOP + (int)fmodf(t * FL[i][1] + FL[i][2] * 3.1f, ground - WW_TOP), 0xFFFFFF);
  }
  wwPass = 1; wwBuddyDraw(x, y, ground);
  if (k == WX_FOG) for (int i = 0; i < 2; i++) for (int c = 0; c < 24 + i * 4; c++)   // two drifting wisps
    { int X = bx - 12 - i * 2 + c + (int)(4 * sinf(t * 1.3f + i * 2)), Y = ground - 3 - i * 3; if ((c + i * 5) % 11 < 9 && wwFree(X, Y)) budPx(X, Y, 0x969EB0, 0.65f); }
  if (ww.phase == WW_CHANGE) return;
  if (ww.val[WC_SCARF] > 0.9f && k != WX_SNOW) {   // breath in the cold
    float q = fmodf(t * 0.8f, 1);
    if (q < 0.6f) { int X = bx + 8 + (int)(5 * q), Y = ground - 6 - (int)(3 * q); wwDot(X, Y, 0xD2E6FF); wwDot(X + 1, Y, 0x8296BE); }
  }
  if (ww.val[WC_BAND] > 0.9f) { float q = fmodf(t * 0.9f, 1); int Y = ground - 10 + (int)(7 * q * q); wwDot(bx - 8, Y, 0x3C96FF); wwDot(bx - 8, Y - 1, 0x8CD2FF); }   // sweat
}
static void wwPlay(uint32_t ms) {                  // plays up to this time of the screen; a new screen or a finished walk starts over
  static uint32_t done = 0;
  uint32_t k = ms / 40;
  if (!k || k < done) { wwStart(); wwDogSky(); done = k; }
  for (; done < k; done++) { wwNext(); if (ww.phase == WW_DONE) { wwStart(); wwDogSky(); } }
}
#endif
