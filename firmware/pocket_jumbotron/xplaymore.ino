// ---------- More for the walking buddy to wear, play with and do (the 12 hours, wxwalk.ino and xplay.ino) ----------
// To wear: a nightcap while it sleepwalks, headphones on a cloudy stretch (every other time, else it whistles), rubber
// boots under the umbrella. To play with: a basketball and a balloon on sunny stretches, in snow a snowball that grows as
// it rolls (every other time, else the sled), in the rain a rubber duck on a string (every other time). To do: December
// evenings a string of Christmas lights trails behind it, on Christmas Eve Santa crosses the sky in his sleigh, warm clear nights
// have fireflies, and on the evenings of July 4th and New Year it holds a sparkler (on New Year's Eve it stays up).
static uint16_t wmLights, wmFlies; static bool wmEve;   // one bit per hour; is Christmas Eve's night among them
static void wmPlan() {                             // before the toys: which evening is it?
  wmLights = wmFlies = 0; wmEve = false;
  time_t now = time(nullptr); struct tm lt; localtime_r(&now, &lt);
  if (wmDate) { lt.tm_mon = wmDate / 100 - 1; lt.tm_mday = wmDate % 100; }
  for (int h = 0; h < 13; h++) {
    struct tm d = lt; d.tm_hour = wx.hr0 + h; d.tm_min = d.tm_sec = 0; d.tm_isdst = -1; mktime(&d);
    const int mon = d.tm_mon + 1, day = d.tm_mday, clock = d.tm_hour;
    if (wwF.day[h] || !(wmDate || timeValid())) continue;
    const bool dry = !wwIsWet(wwKind(h));
    if (wwHolTest < 0 && ((mon == 12 && day == 31 && clock >= 17) || (mon == 1 && day == 1 && !clock))) { ww.hol[h] = HO_NEWYEAR; ww.sleep &= ~(1 << h); }
    if (dry && !wwDogOn && !(ww.sleep >> h & 1) && (ww.hol[h] == HO_NEWYEAR || ww.hol[h] == HO_FLAG)) ww.toy[h] = WT_SPARK;
    if (dry && mon == 12 && day < 27) { wmLights |= 1 << h; wmEve |= day == 24; }
    if (wwKind(h) <= WX_PARTLY && wwF.t[h] >= (wxF() ? 62 : 17)) wmFlies |= 1 << h;
  }
  ww.hat = std::max<int>(0, ww.hol[0]);
}
static uint8_t wmSunny() { static const uint8_t T[] = {WT_KITE, WT_BALL, WT_BOARD, WT_BALLOON, WT_BUBBLES}; return T[wpTurn % 5]; }
static void wmPlan2() {                            // after them: the duck, on a long rain
  if (wwDogOn || !(wpTurn % 2)) return;
  for (int h = 0, n; h < 13; h += std::max(1, n)) {
    for (n = 0; h + n < 13 && wwKind(h + n) == WX_RAIN; n++);
    if (n >= 3) for (int i = 0; i < n; i++) ww.toy[h + i] = WT_DUCK;
  }
}
static void wmDress(int h, uint8_t *r) {
  const bool head = r[WC_HOL] || r[WC_HAT];
  r[WC_CAP] = !head && (ww.sleep >> h & 1);
  if (r[WC_CAP]) r[WC_MUFFS] = 0;
  r[WC_PHONES] = !head && !r[WC_MUFFS] && !r[WC_BAND] && wpTurn % 2 && ((ww.whistle | ww.kick) >> h & 1) && !ww.toy[h];
  if (ww.toy[h] == WT_SPARK) r[WC_LAMP] = 0;
}
static void wmBoot(int x, int y, bool up) {
  static const char *const B = "rrrr." "rrrr." "rrrrr" "RRRRR";
  wpArt(B, 5, x, y - up);
}
static float wmPart() {                            // how far it is through this toy's hours: 0..1
  int a = std::min(12, (int)(ww.h + 0.5f)), b = a; const uint8_t t = ww.toyOn;
  if (ww.toy[a] != t) return 1;
  while (a && ww.toy[a - 1] == t) a--;
  while (b < 12 && ww.toy[b + 1] == t) b++;
  return budClamp((ww.h - a + 0.5f) / (b - a + 1));
}
static const char *const WM_BALL[] = {"..qqq.." ".qqQqq." "qqqQqqq" "QQQQQQQ" "qqqQqqq" ".qqQqq." "..qqq..", "..qqQ.." ".Qqqqq." "qqQqqQQ" "qqqQQqq" "qQQqQqq" ".qqqqQ." "..Qqq.."};
static const char *const WM_BALLOON = "..rrrrr.." ".rrwwrrr." "rrwwrrrrr" "rrwrrrrrr" "rrrrrrrrR" "rrrrrrrrR" "rrrrrrrRR" ".rrrrrRR." "..rrrRR.." "...rRR..." "....R....";
static void wmHand(int x, int y, int dx, int dy) {
  static const char *const PALM = "hhh." "hhhh" "Hhh.";
  const int r0 = bpReach();
  if (ww.toyOn == WT_BALL) {                       // dribbles it along; it bounces in from ahead and away again
    float u = (ww.n % 15) / 15.0f, up = 1 - (2 * u - 1) * (2 * u - 1);
    int far = lroundf((1 - ww.toyV) * 70), by = WW_FLOOR - 7 - lroundf(10 * up);
    wpArt(WM_BALL[ww.n / 4 & 1], 7, x + 21 + r0 + far, by);
    if (!far) wpArt(PALM, 4, x + 19 + r0, std::max(y + 6, by - 3 > y + 12 ? y + 10 : by - 3));
  } else if (ww.toyOn == WT_ROLL) {                // pushes it, bigger and bigger
    const float rr = (3 + 6.5f * wmPart()) * budSmooth(ww.toyV), an = ww.x / std::max(1.f, rr);
    const int cx = x + 21 + r0 + lroundf(rr), cy = WW_FLOOR - 1 - lroundf(rr), R = (int)ceilf(rr);
    for (int b = -R; b <= R; b++) for (int a = -R; a <= R; a++) {
      float d = a * a + b * b; if (d > rr * rr + rr * 0.6f) continue;
      float v = budClamp(0.85f - (a + b) / (rr * 3.2f)), ca = a * cosf(an) + b * sinf(an), cb = b * cosf(an) - a * sinf(an);
      bool mark = rr > 3.5f && ((fabsf(ca - rr * 0.4f) < 1.1f && fabsf(cb) < 0.8f) || (fabsf(ca + rr * 0.45f) < 0.8f && fabsf(cb - rr * 0.35f) < 1.1f) || (fabsf(ca) < 0.8f && fabsf(cb + rr * 0.55f) < 0.8f));   // dents that turn with it
      wwPut(cx + a, cy + b, mark ? 0x7896DC : mix(0x6482C8, 0xFFFFFF, v), false, 1);
    }
    wpArt(PALM, 4, x + 18 + r0, y + 9);
  } else if (ww.toyOn == WT_BALLOON) wwPiece(BS_WALK_HAND, x, y + (ww.toyV < 0.4f ? 4 : 0));
  else if (ww.toyOn == WT_SPARK) {
    static const char *const STICK = ".....g" "....g." "...g.." "hhg..." "hhh..." "Hhh...";
    const int X = x + 18 + dx, Y = y + 5 + dy, tx = X + 5, ty = Y - 1;
    wpArt(STICK, 6, X, Y);
    if (wwPass) for (int i = 0; i < 16; i++) {     // sparks fly off in all directions, new ones all the time
      float a = i * 0.393f + (ww.n / 4 * 1.9f), l = 1 + (ww.n * 2 + i * 5) % 9;
      uint32_t c = l < 3 ? 0xFFFFFF : l < 6 ? 0xFFE66E : 0xFF9628;
      wwDot(tx + lroundf(l * cosf(a)), ty + lroundf(l * sinf(a)), c);
      if (l > 2) wwDot(tx + lroundf((l - 1) * cosf(a)), ty + lroundf((l - 1) * sinf(a)), 0xFFC83C);
    }
    if (wwPass) for (int i = -1; i < 2; i++) for (int j = -1; j < 2; j++) if (!i || !j) wwDot(tx + i, ty + j, 0xFFFFFF);
  }
}
static float wmLit, wmFire;                       // how bright the Christmas lights and the fireflies are
static bool wmNow(uint16_t hours) { return hours >> std::min(12, (int)(ww.h + 0.5f)) & 1; }
static void wmGlow() {                             // once a picture
  if (!ww.n) wmLit = wmFire = 0;
  wmLit = budClamp(wmLit + (wmNow(wmLights) && ww.phase != WW_ENTER ? 0.03f : -0.06f));
  wmFire = budClamp(wmFire + (wmNow(wmFlies) ? 0.03f : -0.05f));
}
static void wmBehind(int x, int y) {               // behind the buddy
  if (!wwPass) wmGlow();
  if (wmLit > 0.02f) {
    static const uint32_t C[] = {0xFF1E1E, 0x1EE63C, 0xFFC814, 0x2878FF, 0xFF46C8};
    const int len = 46 * wmLit;
    for (int i = 0; i < len; i++) {                // a wire in arcs, a bulb every 5 LEDs
      int X = x + 2 - i, Y = y + 9 + lroundf(3.2f * fabsf(sinf(i * PI / 15)) + 1.5f * sinf(ww.n * 0.12f - i * 0.12f) * i / 46);
      if (i % 5 != 3) { if (wwPass) wwDot(X, Y, 0x1E9641); continue; }
      int k = i / 5; bool on = (k + ww.n / 9) % 3 != 0; uint32_t c = mix(0, C[k % 5], on ? 1 : 0.4f);
      for (int b = 0; b < 3; b++) for (int a = 0; a < 2; a++) wwPut(X + a, Y + b, c, false, 1);
      if (on && wwPass) wwDot(X, Y + 1, 0xFFFFFF);
    }
  }
  if (wmEve && !wwPass && ww.n > 60 && ww.n < 230) {   // the sleigh, one pass over the evening
    static const char *const S = "..........rrr..................." "........rrrrrr.................." ".......rrrrrrrr................." ".....wwwwwwwwww..............n.n" ".NNN.ww..sssks...............nnn" "NnnnN...wwsssss.............nknr" "NnnnnN..wwwwwww..y..........nnn." "NnnnnnNrrwwwwwr..yggg..nnnnnn..." "NnnnnnNrrrwwwrrssy....nnnnnnn..." "yyyyyyyyyyyyyyyyyy...n.nnnnnn..." "RrrrrrrrrrrrrrrrR......n.n.n.n.." ".RRRRRRRRRRRRRRR.......n.n.n.n.." "...g.....g....g..g.............." "gggggggggggggggggg..............";
    const int X = lroundf(-33 + (ww.n - 60) * 0.95f), Y = 14 + lroundf(1.6f * sinf(ww.n * 0.09f));
    for (int i = 0; S[i]; i++) if (S[i] != '.') wwDot(X + i % 32, Y + i / 32, wpColor(S[i]));
    for (int i = 0; i < 12; i++) if ((i * 7 + ww.n / 2) % 4) wwDot(X - 2 - i * 2, Y + 11 + (i * 5 + ww.n / 3) % 4 - 1, i < 5 ? 0xFFF0A0 : 0x967832);
  }
  if (ww.toyOn == WT_BALLOON && ww.toyV > 0.05f) {
    const float t = ww.n * 0.05f, v = budSmooth(ww.toyV); const int hx = x + 20, hy = y + 3;
    const int bx = hx + 5 + lroundf(1.5f * sinf(t * 1.3f)), by = hy - 6 + lroundf(1.3f * sinf(t * 2.1f)) - lroundf((1 - v) * 34);
    if (wwPass) for (int i = 0; i < 6 + (int)((1 - v) * 20); i++) wwDot(hx + (bx - hx) * i / 6, hy - i, 0xC8D2E6);
    wpArt(WM_BALLOON, 9, bx - 4, by - 11);
  }
  if (ww.toyOn == WT_DUCK && ww.toyV > 0.02f) {
    static const char *const D = "......yyy.." ".....yyyyy." ".....yykyqq" "y....yyyyq." "yy..yyyyy.." "yyyyyyyyyy." "yyyoooyyyy." ".yyyyyyyy..";
    const int X = x - 17 - lroundf((1 - ww.toyV) * 44), Y = WW_FLOOR - 9 - (ww.n / 6 % 4 == 1) + (ww.n / 6 % 4 == 3);
    if (wwPass) for (int i = 0; i <= 10; i++) wwDot(X + 9 + (x + 2 - X - 9) * i / 10, Y + 5 + lroundf((y + 13 - Y - 5) * i / 10.0f + 3 * (i / 10.0f) * (1 - i / 10.0f)), 0xF0F0FF);
    wpArt(D, 11, X, Y);
    if (wwPass) for (int i = -1; i < 13; i++) if ((i + ww.n / 5) % 4) wwDot(X + i, WW_FLOOR - 1, 0xDCF5FF);
  }
}
static void wmExtras(int bx, int y) {              // around it
  static const uint32_t C[] = {0xFFDC32, 0x3CDCFF, 0xFF6EC8, 0x78FF64};
  if (ww.val[WC_PHONES] > 0.9f) for (int i = 0; i < 4; i++) {   // the music comes out of both ears
    static const uint8_t ONE[] = {6, 2, 2, 3, 3}, TWO[] = {31, 17, 17, 27, 27};
    const int q = (ww.n + i * 11) % 44, right = i & 1, X = bx + (right ? 14 + q / 5 : -18 - q / 5) + (q / 7 & 1), Y = y + 7 - q * 2 / 5;
    const uint8_t *a = i & 2 ? TWO : ONE;
    if (q > 2 && q < 38) for (int r = 0; r < 5; r++) for (int c = 0; c < 5; c++) if (a[r] >> c & 1) wwDot(X + c, Y + r, C[(ww.n + i * 11) / 44 % 2 * 2 + right]);
  }
  if (wmFire > 0.05f) for (int i = 0; i < 14; i++) { // fireflies, each blinking in its own time
    float t = ww.n * 0.03f + i * 2.4f, p = budClamp(0.35f + 1.5f * sinf(t * 1.7f + i)) * wmFire;
    int X = bx - 45 + i * 7 + lroundf(6 * sinf(t * 0.9f + i)), Y = 37 + lroundf(13 * sinf(t * 0.63f + i * 1.9f));
    if (p < 0.08f || (X >= 0 && X < W && wwTopRow[X] <= Y + 1)) continue;   // (not in front of the buddy)
    if (p > 0.5f) for (int e = -1; e < 2; e += 2) { wwDot(X + e, Y, mix(0, 0x78BE14, p)); wwDot(X, Y + e, mix(0, 0x78BE14, p)); }
    wwDot(X, Y, mix(0, 0xE6FF50, p));
  }
}
