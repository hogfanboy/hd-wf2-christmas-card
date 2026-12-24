// ---------- One P5 panel: the walking buddy's toys (xplay.ino), drawn by hand for this size, one letter per LED ----------
// Which toy when, and how it comes and goes, is xplay.ino's; the letters' colors are swInk's (xsmallwalk.ino).
static int spLift() { return wpRides() ? lroundf(ww.toyV * 2) : 0; }
static void spFace(int &eyes, const SmArt *&mouth) {   // like wpFace; eyes: 1 = up, 2 = blink, 3 = happy
  if (ww.starJ > 1 && ww.starJ < 50) { eyes = ww.starJ < 28 ? 1 : 3; mouth = ww.starJ < 28 ? &SW_OH : &SW_GRIN; }
  else if (wpSips()) { eyes = 2; mouth = &SW_SMILE; }
  else if (wpHas(WT_COFFEE)) mouth = &SW_SMILE;
  else if (wpLicks()) { eyes = 3; mouth = &SW_GRIN; }
  else if (wpHas(WT_KITE)) { if (ww.n % 70 < 40) eyes = 1; }
  else if (wpHas(WT_BUBBLES)) mouth = ww.n % 48 < 24 ? &SW_WHISTLE : &SW_GRIN;
  else if (wpRides() || wpHas(WT_ICE) || (ww.toyV > 0.95f && ww.toyOn >= WT_BALL && ww.toyOn != WT_DUCK)) mouth = &SW_GRIN;
}
static void spHand(int x, int y) {                 // in its hand: x, y = the body's top left
  static const SmArt MUG = {5, "wbbw." "RRRRw" "RRRRw" "wwww." "HH..."}, WAND = {3, "TTT" "T.T" "TTT" ".g." "HH." "HH."};
  static const char *const ICE = ".PP." "PPPP" "wwww" "wwww" ".bb." "Hbb." "HH..";
  float q = 1 - ww.toyV;
  int dx = bpReach(true) - lroundf(13 * q), dy = lroundf(10 * q * q - 6 * sinf(PI * std::min(1.f, q * 1.15f)));   // (like swToss)
  if (ww.toyV < 0.03f) return;
  if (ww.toyOn == WT_COFFEE) swArt(MUG, x + 10 + dx - (wpSips() ? std::min(2, std::min(ww.n % 44 - 25, 44 - ww.n % 44)) : 0), y + 4 + dy);
  else if (ww.toyOn == WT_ICE) {
    int gone = lroundf(wpGone() * 4);
    swArt(SmArt{4, ICE + 4 * gone}, x + 10 + dx - (wpLicks() ? 1 : 0), y + 1 + gone + dy);
  } else if (ww.toyOn == WT_BUBBLES) swArt(WAND, x + 11 + dx, y + 1 + dy);
  else if (ww.toyOn >= WT_BALL) smMoreHand(x, y, dx, dy);
  else if (ww.toyOn == WT_KITE) swArt(SW_HAND, x + 10, y + (ww.toyV < 0.4f ? 4 : 1));
}
static void spRide(int x, int up) {                // under its feet
  static const SmArt BOARD[] = {{13, "T...........T" ".TTTTTTTTTTT." "...y.....y..."}, {13, "T...........T" ".TTTTTTTTTTT." "...w.....w..."}}, SLED = {14, "...........RR." "RRRRRRRRRRR..R" "gggggggggggggR"};
  if (!wpRides()) return;
  swArt(ww.toyOn == WT_BOARD ? BOARD[ww.n / 4 & 1] : SLED, x - 1 - lroundf((1 - ww.toyV) * 24), SW_FLOOR - 3 - up);
}
static void spBehind(int x, int y) {               // the shooting star, the kite on its string
  int bx = x + 5;
  if (!wwPass && ww.starJ > 1 && ww.starJ < 28) {
    int d = bx > 37 ? -1 : 1;
    for (int i = 7; i >= 0; i--) {
      float q = ww.starJ * 1.3f - i; if (q < 0) continue;
      uint8_t v = i ? 210 - i * 26 : 255;
      swDot(lroundf(bx + d * (q - 7)), lroundf(8 + q * 0.14f), v << 16 | v << 8 | (i ? v * 3 / 4 : 255));
    }
  }
  smMoreBehind(x, y);
  if (ww.toyOn != WT_KITE || ww.toyV < 0.1f) return;
  static const SmArt KITE = {5, "..R.." ".RRy." "RRRyy" ".yyR." "..y.."};
  float t = ww.n * 0.04f, v = budSmooth(ww.toyV);
  int hx = x + 12, hy = y + 1, kx = hx + lroundf(v * (9 + 1.5f * sinf(t * 1.6f))), ky = hy + lroundf(v * (11 + sinf(t * 2.7f) - hy));
  if (wwPass) for (int i = 0; i <= 10; i++) swDot(lroundf(hx + (kx - hx) * i / 10.0f), lroundf(hy + (ky - hy) * i / 10.0f), 0x788296);
  for (int i = 1; i <= 5; i++) swPut(kx + 1 + i, ky + 2 + i / 2 + lroundf(0.7f * sinf(t * 6 - i)), i % 2 ? 0xFFFFFF : 0x3CC8FF, false, 1);   // its tail
  swArt(KITE, kx - 2, ky - 2);
}
static void spExtras(int bx, int y) {              // steam, bubbles, a drip, splashes, snow from the sled
  int n = ww.n;
  if (wpHas(WT_COFFEE) && !wpSips()) for (int r = 0; r < 3; r++) if ((n / 4 + r) % 5 < 3) swDot(bx + 6 + bpReach(true) + ((r + n / 8) & 1), y + 2 - r, r ? 0x6E7896 : 0xC8D2E6);
  if (ww.toyOn == WT_BUBBLES && ww.toyV > 0.9f) for (int i = 0; i < 4; i++) {
    int q = (n + i * 26) % 104; if (n < q || q > 60) continue;
    int X = lroundf(bx + 9 + bpReach(true) + q * 0.42f), Y = lroundf(y + 2 - q * 0.06f + sinf(q * 0.17f + i * 2));
    if (q > 56) { swDot(X - 1, Y - 1, 0xBEF0FF); swDot(X + 3, Y - 1, 0xBEF0FF); swDot(X - 1, Y + 3, 0xBEF0FF); swDot(X + 3, Y + 3, 0xBEF0FF); continue; }   // pop
    if (i & 1) { swDot(X, Y, 0xFFFFFF); swDot(X + 1, Y, 0xFF8CDC); swDot(X, Y + 1, 0x5AC8FF); swDot(X + 1, Y + 1, 0x8CFFC8); continue; }
    swDot(X + 1, Y, 0xFF8CDC); swDot(X, Y + 1, 0xFFFFFF); swDot(X + 2, Y + 1, 0xFFE678); swDot(X + 1, Y + 2, 0x5AC8FF);
  }
  if (wpHas(WT_ICE) && wpGone() < 0.8f) { int q = n % 40; if (q < 12) swDot(bx + 9 + bpReach(true), y + 5 + q * q / 24, 0xFF50B4); }
  if (wpHas(WT_SLED) && ww.hop < 11) for (int i = 0; i < 4; i++) { int q = (n + i * 3) % 9; swDot(bx - 7 - q, SW_FLOOR - 1 - (int)(q * (0.2f + i * 0.12f)), i & 1 ? 0xFFFFFF : 0xB4C8F0); }
  smMoreExtras(bx, y);
  if (ww.sky == WX_RAIN) swSplash();
}
