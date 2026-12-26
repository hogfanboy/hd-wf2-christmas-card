// ---------- One P5 panel: xplaymore.ino's things to wear, play with and do, drawn by hand for this size ----------
// When each one is there, and how it comes and goes, is xplaymore.ino's. Letters: wpColor's; its hand: swInk's H.
static void smMore(const char *art, int w, int x, int y) {
  for (int i = 0; art[i]; i++) if (art[i] != '.') swPut(x + i % w, y + i / w, art[i] == 'h' ? swInk('H') : wpColor(art[i]), true, ww.light);
}
static void smBoot(int x, int y, bool up) { smMore("rrr." "rrr." "RRRR", 4, x, y - up); }
static void smMoreHand(int x, int y, int dx, int dy) {
  const int r0 = bpReach(true);
  if (ww.toyOn == WT_BALL) {                       // bounces once in 15 steps, like the big one
    const float u = (ww.n % 15) / 15.0f, up = 1 - (2 * u - 1) * (2 * u - 1);
    const int far = lroundf((1 - ww.toyV) * 34), by = SW_FLOOR - 4 - lroundf(5 * up);
    smMore(ww.n / 4 & 1 ? ".qq." "qqQq" "qQqq" ".qq." : ".qq." "qQqq" "qqQq" ".qq.", 4, x + 11 + r0 + far, by);
    if (!far) smMore("hh", 2, x + 11 + r0, std::max(y + 3, by - 1 > y + 6 ? y + 5 : by - 1));
  } else if (ww.toyOn == WT_ROLL) {
    const float rr = (1.6f + 3 * wmPart()) * budSmooth(ww.toyV), an = ww.x / std::max(1.f, rr * 2);
    const int R = (int)ceilf(rr), cx = x + 11 + r0 + lroundf(rr), cy = SW_FLOOR - 1 - lroundf(rr), mx = lroundf(rr * 0.5f * cosf(an)), my = lroundf(rr * 0.5f * sinf(an));
    for (int b = -R; b <= R; b++) for (int a = -R; a <= R; a++) if (a * a + b * b <= rr * rr + rr * 0.6f)
      swPut(cx + a, cy + b, rr > 2 && a == mx && b == my ? 0x7896DC : mix(0x6482C8, 0xFFFFFF, budClamp(0.85f - (a + b) / (rr * 3.2f))), false, 1);
    smMore("hh" "hh", 2, x + 10 + r0, y + 5);
  } else if (ww.toyOn == WT_BALLOON) swArt(SW_HAND, x + 10, y + (ww.toyV < 0.4f ? 4 : 1));
  else if (ww.toyOn == WT_SPARK) {
    const int X = x + 10 + dx, Y = y + 2 + dy, tx = X + 3, ty = Y;
    smMore("...g" "..g." "hhg." "hh..", 4, X, Y);
    if (wwPass) for (int i = 0; i < 10; i++) {
      const float a = i * 0.628f + ww.n / 4 * 1.9f; const int l = 1 + (ww.n + i * 3) % 5;
      swDot(tx + lroundf(l * cosf(a)), ty + lroundf(l * sinf(a)), l < 2 ? 0xFFFFFF : l < 4 ? 0xFFE66E : 0xFF9628);
    }
    if (wwPass) swDot(tx, ty, 0xFFFFFF);
  }
}
static void smMoreBehind(int x, int y) {
  if (!wwPass) wmGlow();
  if (wmLit > 0.02f) for (int i = 0; i < (int)(25 * wmLit); i++) {   // the Christmas lights
    static const uint32_t C[] = {0xFF1E1E, 0x1EE63C, 0xFFC814, 0x2878FF, 0xFF46C8};
    const int X = x + 1 - i, Y = y + 4 + lroundf(1.8f * fabsf(sinf(i * PI / 8)) + sinf(ww.n * 0.12f - i * 0.24f) * i / 25), k = i / 4;
    if (i % 4 != 2) { if (wwPass) swDot(X, Y, 0x1E9641); continue; }
    const uint32_t c = mix(0, C[k % 5], (k + ww.n / 9) % 3 ? 1 : 0.4f);
    swPut(X, Y, c, false, 1); swPut(X, Y + 1, c, false, 1);
  }
  if (wmEve && !wwPass && ww.n > 60 && ww.n < 230) {   // the sleigh
    static const char *const S = "...rrr.........." "..rrrrr........." ".wwwwww......n.n" "nn.sks.......nnr" "nnwwwww.ggnnnnn." "nnrwwwrsy.nnnn.." "yyyyyyyyy.n..n.." "RRRRRRRR........";
    const int X = lroundf(-17 + (ww.n - 60) * 0.75f), Y = 8 + (sinf(ww.n * 0.09f) > 0);
    for (int i = 0; S[i]; i++) if (S[i] != '.') swDot(X + i % 16, Y + i / 16, wpColor(S[i]));
    for (int i = 0; i < 5; i++) if ((i * 7 + ww.n / 2) % 4) swDot(X - 2 - i * 2, Y + 6 + (i * 5 + ww.n / 3) % 3 - 1, i < 2 ? 0xFFF0A0 : 0x967832);
  }
  if (ww.toyOn == WT_BALLOON && ww.toyV > 0.05f) {
    const float t = ww.n * 0.05f, v = budSmooth(ww.toyV);
    const int hx = x + 12, hy = y + 1, bx = hx + 2 + lroundf(0.8f * sinf(t * 1.3f)), by = hy - 2 - lroundf((1 - v) * 14);
    if (wwPass) for (int i = 0; i < 3; i++) swDot(hx + (bx - hx) * i / 2, hy - i, 0xC8D2E6);
    smMore(".rrr." "rwrrr" "rrrrr" "rrrrR" ".rrR.", 5, bx - 2, std::max(SW_TOP, by - 5));
  }
  if (ww.toyOn == WT_DUCK && ww.toyV > 0.02f) {
    const int X = x - 9 - lroundf((1 - ww.toyV) * 24), Y = SW_FLOOR - 6 - (ww.n / 6 % 4 == 1);
    if (wwPass) for (int i = 0; i <= 5; i++) swDot(X + 6 + (x + 1 - X - 6) * i / 5, Y + 3 + (y + 7 - Y - 3) * i / 5, 0xF0F0FF);
    smMore("...yy.." "...ykq." "y.yyy.." "yyyyy.." ".yyy...", 7, X, Y);
    if (wwPass) for (int i = -1; i < 7; i++) if ((i + ww.n / 5) % 3) swDot(X + i, SW_FLOOR - 1, 0xDCF5FF);
  }
}
static void smMoreExtras(int bx, int y) {
  if (ww.val[WC_PHONES] > 0.9f) for (int i = 0; i < 2; i++) {   // music from both ears
    const int q = (ww.n + i * 18) % 36, X = bx + (i ? 9 + q / 8 : -11 - q / 8), Y = y + 4 - q / 4; const uint32_t c = (ww.n + i * 18) / 36 & 1 ? i ? 0x3CDCFF : 0xFFDC32 : i ? 0x78FF64 : 0xFF6EC8;
    if (q > 2 && q < 32) { swDot(X + 1, Y, c); swDot(X + 2, Y, c); swDot(X + 1, Y + 1, c); swDot(X, Y + 2, c); swDot(X + 1, Y + 2, c); }
  }
  if (wmFire > 0.05f) for (int i = 0; i < 9; i++) {   // fireflies
    const float t = ww.n * 0.03f + i * 2.4f, p = budClamp(0.35f + 1.5f * sinf(t * 1.7f + i)) * wmFire;
    const int X = bx - 22 + i * 5 + lroundf(3 * sinf(t * 0.9f + i)), Y = 16 + lroundf(7 * sinf(t * 0.63f + i * 1.9f));
    if (p > 0.08f && !((unsigned)X < 64u && wwTopRow[X] <= Y)) swDot(X, Y, mix(0, 0xE6FF50, p));
  }
}
