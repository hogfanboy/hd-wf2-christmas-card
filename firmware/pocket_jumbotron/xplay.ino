// ---------- Things for the walking buddy to play with (the 12 hours, wxwalk.ino) ----------
// Each fits its hour's weather (wpPlan) and all of it happens while it walks, so the screen isn't a second longer:
// 6 to 9 am a mug of coffee; a dry sunny stretch a kite, a skateboard or soap bubbles, another one each time (wpTurn), on
// a hot day an ice cream that melts away; in the rain it jumps into puddles; through snow it rides a sled; on a clear
// evening a shooting star. What it holds or rides comes in over the shoulder or from behind and goes the same way back
// (ww.toyV), like its clothes. With the dog option its hand is for the leash. Drawings: one letter per LED (wpColor).
enum { WT_NONE, WT_COFFEE, WT_KITE, WT_BOARD, WT_BUBBLES, WT_ICE, WT_SLED, WT_BALL, WT_BALLOON, WT_ROLL, WT_DUCK, WT_SPARK };
static bool wpRides() { return ww.toyOn == WT_BOARD || ww.toyOn == WT_SLED; }
static bool wpHas(int toy) { return ww.toyOn == toy && ww.toyV > 0.95f; }
static void wpPlan() {
  wmPlan();
  auto hot = [](int h) { return wwF.t[h] >= (wxF() ? 85 : 29); };
  auto fair = [&](int h) { return h < 13 && wwF.day[h] && wwKind(h) <= WX_PARTLY && !ww.toy[h] && !(h < 12 && wwIsWet(wwKind(h + 1))); };   // (the umbrella needs the hand)
  for (int h = 0; h < 13; h++) {
    int k = wwKind(h), clock = (wx.hr0 + h) % 24;
    if (!wwDogOn && clock >= 6 && clock < 9 && wwF.day[h] && !wwIsWet(k) && !(h < 12 && wwIsWet(wwKind(h + 1)))) ww.toy[h] = WT_COFFEE;
    if (k == WX_SNOW) ww.toy[h] = wpTurn % 2 ? WT_ROLL : WT_SLED;
  }
  for (int h = 0, n; h < 13; h += std::max(1, n)) {   // sunny stretches of 3 hours or more
    int sun = 0;
    for (n = 0; fair(h + n) && hot(h + n) == hot(h); n++) sun += wwKind(h + n) == WX_SUN;
    if (n < 3 || wwDogOn || (!sun && wpTurn % 2)) continue;   // (half of the partly cloudy ones keep the leaf)
    for (int i = 0; i < n; i++) ww.toy[h + i] = hot(h) ? WT_ICE : wmSunny();
  }
  for (int h = 0, n; h < 13; h += std::max(1, n)) {   // puddles, one every 3 hours of rain
    for (n = 0; h + n < 13 && wwKind(h + n) == WX_RAIN; n++) if (n % 3 == 1 || (!n && (h == 12 || wwKind(h + 1) != WX_RAIN))) ww.jump |= 1 << (h + n);
  }
  wmPlan2();
  for (int h = 0, n; h < 13; h += std::max(1, n)) {   // a trick in the middle of every ride, a star in the middle of a clear evening
    for (n = 1; h + n < 13 && ww.toy[h + n] == ww.toy[h]; n++);
    if ((ww.toy[h] == WT_BOARD || ww.toy[h] == WT_SLED) && n > 2) ww.jump |= 1 << (h + n / 2);
  }
  for (int h = 0, n; h < 13 && !ww.star; h += std::max(1, n)) {
    for (n = 0; h + n < 13 && !wwF.day[h + n] && wwKind(h + n) <= WX_PARTLY && !(ww.sleep >> (h + n) & 1); n++);
    if (n >= 2) ww.star = std::max(1, h + (n - 1) / 2);
  }
  for (int h = 0; h < 13; h++) if (ww.toy[h]) { ww.whistle &= ~(1 << h); ww.kick &= ~(1 << h); ww.wave &= ~(1 << h); }
  ww.toyOn = ww.toy[0]; ww.toyV = 1;
}
static void wpNext() {                             // one step of 40 ms
  if (wwF.soon || wwF.air) return;
  int want = ww.phase == WW_LEAVE ? ww.toy[12] : ww.toy[std::min(12, (int)(ww.h + 0.5f))];
  if (want == ww.toyOn) ww.toyV = std::min(1.f, ww.toyV + 0.07f);
  else if ((ww.toyV -= 0.09f) <= 0) { ww.toyV = 0; ww.toyOn = want; }
  uint16_t now = 1 << std::min(12, (int)ww.h);
  if (ww.phase == WW_WALK && ww.jump & now && !ww.len && !ww.hop && (ww.sky == WX_RAIN || (wpRides() && ww.toyV == 1))) { ww.jump &= ~now; ww.hop = 24; }
  if (ww.hop == 11) ww.hx = ww.x;
  if (ww.star && !ww.starJ && ww.phase == WW_WALK && ww.h >= ww.star) ww.starJ = 1;
  if (ww.starJ && ww.starJ < 60) ww.starJ++;
}
static float wpGone() {                            // how much of the ice cream is gone: 0 at the start of its hours, 1 at the end
  int a = std::min(12, (int)(ww.h + 0.5f)), b = a;
  if (ww.toy[a] != WT_ICE) return 1;
  while (a && ww.toy[a - 1] == WT_ICE) a--;
  while (b < 12 && ww.toy[b + 1] == WT_ICE) b++;
  return budClamp((ww.h - a + 0.5f) / (b - a + 1));
}
static bool wpSips() { return wpHas(WT_COFFEE) && ww.n % 44 >= 26; }
static bool wpLicks() { return wpHas(WT_ICE) && ww.n % 30 >= 18 && wpGone() < 0.85f; }
static void wpFace(int &eyes, int &mouth) {        // what its face does with it
  if (ww.starJ > 1 && ww.starJ < 50) { eyes = ww.starJ < 28 ? BS_WALK_EYES_UP : BS_WALK_EYES_HAPPY; mouth = ww.starJ < 28 ? BS_WALK_OH : BS_WALK_GRIN; }
  else if (wpSips()) { eyes = BS_WALK_EYES_BLINK; mouth = BS_WALK_SMILE; }
  else if (wpHas(WT_COFFEE)) mouth = BS_WALK_SMILE;
  else if (wpLicks()) { eyes = BS_WALK_EYES_HAPPY; mouth = BS_WALK_PANT; }
  else if (wpHas(WT_ICE)) mouth = BS_WALK_GRIN;
  else if (wpHas(WT_KITE)) eyes = ww.n % 70 < 40 ? BS_WALK_EYES_UP : eyes;
  else if (wpHas(WT_BUBBLES)) mouth = ww.n % 48 < 24 ? BS_WALK_WHISTLE : BS_WALK_GRIN;
  else if (wpRides() || (ww.toyV > 0.95f && ww.toyOn >= WT_BALL && ww.toyOn != WT_DUCK)) mouth = BS_WALK_GRIN;
}
static uint32_t wpColor(char c) {
  switch (c) {
    case 'q': return 0xFF7814; case 'Q': return 0x7D2D08; case 'W': return 0xC8DCFF;
    case 'r': return 0xFF2828; case 'R': return 0xAA0F14; case 'y': return 0xFFDC32; case 'o': return 0xFF9614;
    case 'w': return 0xFFFFFF; case 'g': return 0xAAB4C8; case 'b': return 0x28A0FF; case 'B': return 0x1450C8;
    case 'h': return bpColor(BP_HAND, 0xFFC81E); case 'H': return bpColor(BP_HAND2, 0xDC8C0A); case 'n': return 0xC87832; case 'N': return 0x7D411E;
    case 'p': return 0xFF6EAA; case 'P': return 0xD23C78; case 't': return 0x28DCBE; case 'k': return 0x32281E; case 's': return 0xFFB48C;
  }
  return 0;
}
static void wpArt(const char *art, int w, int x, int y, int from = 0) {   // its rows from "from" on
  for (int i = from * w; art[i]; i++) if (art[i] != '.') wwPut(x + i % w, y + i / w, wpColor(art[i]), true, ww.light);
}
// In its hand: x, y = the body's top left.
static void wpHand(int x, int y) {
  static const char *const MUG = "wwwwww.." "wNNNNwg." "rrrrrr.g" "rrrrrr.g" "wwwwwgg." "hhwwwg.." "Hhh.....";
  static const char *const ICE = "...ppp..." "..pwppp.." "..ppppP.." "..ppppP.." ".wwwwwwg." ".wwwwwwg." ".wwwwwgg." "..nNnNn.." "..NnNnN.." "...nNn..." ".hhNnN..." ".Hhhn...." "..HHn....";
  static const char *const WAND = "..ttt." ".t...t" ".t...t" ".t...t" "..ttt." "...g.." "...g.." ".hhg.." ".Hhh.." "..Hg..";
  float q = 1 - ww.toyV;
  int dx = bpReach() - lroundf(24 * q), dy = lroundf(18 * q * q - 11 * sinf(PI * std::min(1.f, q * 1.15f)));   // (like wwToss)
  if (ww.toyV < 0.03f) return;
  if (ww.toyOn == WT_COFFEE) {
    int s = wpSips() ? std::min(5, std::min(ww.n % 44 - 25, 44 - ww.n % 44)) : 0;   // to the mouth and back
    wpArt(MUG, 8, x + 19 + dx - s, y + 9 + dy);
  } else if (ww.toyOn == WT_ICE) {
    int gone = lroundf(wpGone() * 7), l = wpLicks() ? 3 : 0;
    wpArt(ICE, 9, x + 19 + dx - l, y + 1 + dy, gone);
  } else if (ww.toyOn == WT_BUBBLES) wpArt(WAND, 6, x + 18 + dx, y + 4 + dy);
  else if (ww.toyOn >= WT_BALL) wmHand(x, y, dx, dy);
  else if (ww.toyOn == WT_KITE) wwPiece(BS_WALK_HAND, x, y + (ww.toyV < 0.4f ? 4 : 0));
}
// Under its feet, on the ground: x = the body's left, up = how high it jumps.
static int wpLift() { return wpRides() ? lroundf(ww.toyV * (ww.toyOn == WT_BOARD ? 4 : 3)) : 0; }
static const char *const WP_SLED = "....................rr.." "rrrrrrrrrrrrrrrrrrrr..r." "nnnnnnnnnnnnnnnnnnnnn.r." "..g....g.....g....g..g.." "ggggggggggggggggggggg...";
static void wpRide(int x, int up) {
  static const char *const BOARD[] = {"t..................t" "bttttttttttttttttttb" ".BBBBBBBBBBBBBBBBBB." "...ywy........ywy..." "...yyy........yyy...",
                                      "t..................t" "bttttttttttttttttttb" ".BBBBBBBBBBBBBBBBBB." "...yyy........yyy..." "...yyw........yyw..."};
  if (!wpRides()) return;
  int back = -lroundf((1 - ww.toyV) * 44);         // comes rolling from behind
  if (ww.toyOn == WT_BOARD) wpArt(BOARD[ww.n / 3 & 1], 20, x + back, WW_FLOOR - 5 - up);
  else wpArt(WP_SLED, 24, x - 1 + back, WW_FLOOR - 5 - up);
}
static void wpBehind(int x, int y) {               // behind the buddy: the shooting star, the kite on its string
  int bx = x + 10;
  if (!wwPass && ww.starJ > 1 && ww.starJ < 28) {
    int d = bx > 74 ? -1 : 1;                      // where there is more sky
    for (int i = 14; i >= 0; i--) {
      float q = ww.starJ * 2.6f - i * 1.3f; if (q < 0) continue;
      int X = lroundf(bx + d * (q - 14)), Y = lroundf(13 + q * 0.28f); uint8_t v = i ? 200 - i * 13 : 255;
      wwDot(X, Y, v << 16 | v << 8 | (i ? v * 3 / 4 : 255));
      if (i < 2) for (int e = -1; e <= 1; e += 2) { wwDot(X + e, Y, 0xFFF0A0); wwDot(X, Y + e, 0xFFF0A0); }
    }
  }
  wmBehind(x, y);
  if (ww.toyOn != WT_KITE || ww.toyV < 0.1f) return;
  static const char *const KITE = "....r...." "...rry..." "..rrryy.." ".rrrryyy." "rrrrryyyy" ".yyyyrrr." "..yyyrr.." "...yyr..." "....y....";
  float t = ww.n * 0.04f, v = budSmooth(ww.toyV);
  int hx = x + 20, hy = y + 3, kx = hx + lroundf(v * (17 + 3 * sinf(t * 1.6f))), ky = hy + lroundf(v * (17 + 2.5f * sinf(t * 2.7f) - hy));
  if (wwPass) for (int i = 0; i <= 20; i++) {      // the string sags a little
    float u = i / 20.0f; wwDot(lroundf(hx + (kx - hx) * u), lroundf(hy + (ky - hy) * u + 5 * u * (1 - u)), 0xA0AABE);
  }
  for (int i = 1; i <= 9; i++) {                   // its tail with bows
    int X = kx + 1 + i, Y = ky + 4 + i / 2 + lroundf(1.4f * sinf(t * 6 - i * 0.8f));
    wwPut(X, Y, i % 3 ? 0xFFFFFF : 0x3CC8FF, false, 1); if (i % 3 == 0) { wwPut(X, Y - 1, 0x3CC8FF, false, 1); wwPut(X, Y + 1, 0x3CC8FF, false, 1); }
  }
  wpArt(KITE, 9, kx - 4, ky - 4);
}
static void wpExtras(int bx, int y) {              // around it: steam, bubbles, splashes, snow from the sled
  int n = ww.n;
  if (wpHas(WT_COFFEE) && !wpSips()) for (int i = 0; i < 2; i++) for (int r = 0; r < 5; r++) {
    int q = (n / 3 + r) % 7; if (q < 5) wwDot(bx + 11 + bpReach() + i * 3 + ((r + n / 6 + i) / 2 & 1), y + 7 - r, r > 2 ? 0x6E7896 : 0xC8D2E6);
  }
  if (ww.toyOn == WT_BUBBLES && ww.toyV > 0.9f) for (int i = 0; i < 5; i++) {
    int q = (n + i * 24) % 120, r = 1 + (i * 2 + n / 120) % 3; if (n < q || q > 70) continue;   // two or three at a time, each its own size
    float X = bx + 13 + bpReach() + q * 0.75f + 2 * sinf(q * 0.12f + i), Y = y + 6 - q * 0.17f + 2 * sinf(q * 0.17f + i * 2);
    if (q > 66) { for (int k = 0; k < 6; k++) wwDot(lroundf(X + (r + 2) * cosf(k * PI / 3)), lroundf(Y + (r + 2) * sinf(k * PI / 3)), 0xBEF0FF); continue; }   // pop
    static const uint32_t RIM[] = {0x5AC8FF, 0xFF8CDC, 0x8CFFC8, 0xFFE678};
    for (int b = -r - 1; b <= r + 1; b++) for (int a = -r - 1; a <= r + 1; a++) {
      int d = a * a + b * b, o = r * r + r;
      if (d <= o && d > r * r - r) wwDot(lroundf(X) + a, lroundf(Y) + b, a < 0 && b < 0 ? 0xFFFFFF : RIM[(a > 0) + 2 * (b > 0)]);
    }
  }
  if (wpHas(WT_ICE) && wpGone() < 0.8f) { int q = n % 40; if (q < 14) wwDot(bx + 15 + bpReach(), y + 9 + q * q / 16, 0xFF6EAA); }   // it drips
  if (wpHas(WT_SLED) && ww.hop < 11) for (int i = 0; i < 7; i++) { int q = (n * 2 + i * 5) % 16; wwDot(bx - 12 - q, WW_FLOOR - 1 - (int)(q * (0.3f + i * 0.09f) * (1 - q / 22.0f)), i & 1 ? 0xFFFFFF : 0xB4C8F0); }
  wmExtras(bx, y);
  if (ww.sky == WX_RAIN) wsSplash();
}
