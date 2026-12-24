// ---------- The big clocks on one P5 (64x32 LEDs) and on two, one above the other (64x64) ----------
// The three clocks of xlive.ino with the same steps, clothes and words, drawn LED by LED for 64 columns: every LED of a
// letter or digit fully lit, one flat color for each cloud. The digits are the P5_* of live_font.h (two P5: P5T_*).
//   buddy  digits on the floor, the small buddy (xsmallwalk.ino) on the last one; beside it the temperature and the line
//   sky    digits from edge to edge; the temperature and the line under them
//   clean  slim digits, the weather beside them, the seconds, then the date and the line in turns
static ScFont scFont(uint8_t look) {
  if (smTall()) return look == LK_BUDDY ? ScFont{P5T_BLOCK_BITS, P5T_BLOCK_G, 12, P5T_BLOCK_CAP} : look == LK_SKY ? ScFont{P5T_LIVE_BITS, P5T_LIVE_G, 14, P5T_LIVE_CAP} : ScFont{P5T_SLIM_BITS, P5T_SLIM_G, 10, P5T_SLIM_CAP};
  return look == LK_BUDDY ? ScFont{P5_BLOCK_BITS, P5_BLOCK_G, 12, P5_BLOCK_CAP} : look == LK_SKY ? ScFont{P5_LIVE_BITS, P5_LIVE_G, 14, P5_LIVE_CAP} : ScFont{P5_SLIM_BITS, P5_SLIM_G, 10, P5_SLIM_CAP};
}
static ScFont scF;                                 // the one that plays
static bool scLit(char c, int x, int y) { return c >= '0' && c <= '9' && hlBitAt(scF.bits, scF.g[c - '0'], x, y); }
static void scDigit(char c, int x, int y, uint32_t col, int x0 = 0, int x1 = 64) {
  for (int r = std::max(0, -y); r < scF.cap && y + r < vH; r++) for (int i = 0; i < scF.cell; i++) if (x + i >= x0 && x + i < x1 && scLit(c, i, r)) px(x + i, y + r, col);
}
static void scColon(int x, int top, int n, const HlIn *sky, uint32_t c) {   // two squares of n x n LEDs
  for (int k = 0; k < 2; k++) for (int i = 0; i < n * n; i++) { const int X = x + i % n, y = scF.cap * (k ? 5 : 2) / 7 - n / 2 + i / n; px(X, top + y, sky ? hbAt(*sky, X, y) : c); }
}
static String scTemp(const HlIn &s) { return String(s.temp) + "\x7f"; }
static uint32_t scTempC(const HlIn &s) { return s.sleep ? 0x6E82BE : tempColor(s.temp); }
static String scDate(const HlIn &s) { return String(MONTH3[s.mon]) + " " + String(s.date); }
static int scMini(const HlIn &s, int cx, int top) { smMini(s.kind, s.day, cx, top, hl.n); return cx + 6; }

// ---------- The buddy runs the clock ----------
static const int SC_TEXT = 48;                     // the words' columns, left of the buddy
static void scShatter(int k, char c, bool snow) {
  for (int r = 0; r < scF.cap; r += 2) for (int i = 0; i < scF.cell; i += 2) if (scLit(c, i, r) || scLit(c, i + 1, r + 1)) {
    if (!hlBit || hlBits >= HL_N) return;
    hlBit[hlBits++] = {(int16_t)((SC_X[k] + i) * 8), (int16_t)((vH - scF.cap + r) * 8), (int8_t)((i - 6) + (int)rnd(7) - 3), (int8_t)(-(int)rnd(12) - (scF.cap - r) / 3), (uint8_t)(snow && r < 2 ? 1 : 0)};
  }
  for (int x = SC_X[k] - 1; x < SC_X[k] + 13; x++) hl.snow[x] = 0;
}
static int scTopAt(int x) {                        // the row weather lands on in column x
  const int top = vH - scF.cap;
  for (int k = 0; k < 4; k++) if (!(hl.mv && hl.ch >> k & 1) && x >= SC_X[k] && x < SC_X[k] + 12) for (int r = 0; r < scF.cap; r++) if (scLit(hl.cur[k], x - SC_X[k], r)) return top + r;
  return x >= 30 && x < 33 ? top + scF.cap * 2 / 7 - 1 : vH;
}
static int scSpring(float q) { return std::max(-1, (int)lroundf(scF.cap * (1 - budSpring(q)))); }
static void scBuddy(const HlIn &s, int x, int y, int eyes, const SmArt *mouth, bool walk, bool air) {   // eyes: 0 open, 1 up, 2 blink, 3 happy, 4 shut, 5 ahead
  const uint8_t c = s.clothes; const bool hat = (c & HC_HAT) || (s.outfit >= 0 && s.outfit != HO_FATHERS);
  const int step = (hl.n / 4) & 1, by = y + (s.sleep ? 2 : 0) - (walk && (hl.n / 2) & 1), look = eyes == 5; if (look) eyes = 0;
  ww.light = s.sleep ? 0.6f : 1; wwLean = 0; swLo = 0; swHi = vH;
  for (wwPass = 0; wwPass < 2; wwPass++) {
    if (!s.sleep) for (int f = 0; f < 2; f++) for (int i = 0; i < 3; i++) {
      const int fx = walk ? (f ? (step ? 7 : 5) : (step ? 1 : 3)) : (f ? 6 : 2); const bool up = walk && (f == 0) == (step == 1);
      if (c & HC_UMB) { if (!i) smBoot(x + fx, y + 9, up); continue; }
      for (int r = 0; r < (up ? 1 : 2); r++) swPut(x + fx + i, y + 10 + r, swInk(r == (up ? 0 : 1) ? 'd' : 'D'), true, ww.light);
    }
    swArt(SW_BODY, x, by);
    if (!hat && !s.sleep) swArt(SW_TOP_, x, by);
    if (!(c & HC_MUFFS)) { const char p = c & HC_SCARF ? 'c' : 'p'; swPut(x + 1, by + 6, swInk(p), true, ww.light); if (!bpReach(true)) swPut(x + 9, by + 6, swInk(p), true, ww.light); }
    if (!(c & HC_SHADES) || eyes == 2) swArt(eyes == 1 ? SW_EYES_UP : eyes == 2 ? SW_BLINK : eyes == 3 ? SW_HAPPY : eyes == 4 ? SW_SHUT : SW_EYES, x + (eyes >= 3 ? 1 : 2 + look), by + (eyes == 2 ? 4 : 2));
    swArt(*mouth, x + (mouth == &SW_WHISTLE ? 6 : (mouth == &SW_OH ? 4 : 3) + look), by + 6);
    if (c & HC_SCARF) { swArt(SW_SCARF, x, by + 8); if (air || (walk && (hl.n / 5) & 1)) swArt(SW_TAIL_UP, x - 2, by + 7); else swArt(SW_TAIL, x - 1, by + 8); }
    if (c & HC_BAND) swArt(SW_BAND, x + 1, by);
    if (c & HC_MUFFS) swArt(SW_MUFFS, x - 2, by - 1);
    if (c & HC_HAT) swArt(SW_HAT, x, by - 3);
    if (s.outfit >= 0) swArt(SW_HOL[s.outfit].a, x + SW_HOL[s.outfit].x, by + SW_HOL[s.outfit].y);
    if (s.sleep && !hat) swArt(SW_CAP, x - 3, by - 3);
    if (c & HC_SHADES) swArt(SW_SHADES, x, by + 2);
    if (c & HC_UMB) swArt(SW_UMB, x - 2, by - 4);
    if (s.sleep) for (int i = 0; i < 2; i++) {
      const int q = (hl.n + i * 30) % 60, X = x - 6 - q / 10, Y = y + 2 - q / 10;
      for (int r = 0; r < 4; r++) for (int k = 0; k < 4; k++) if (!r || r == 3 || k == 3 - r) swPut(X + k, Y + r, 0xB4C8FF, false, 1);
    }
  }
  swLo = SW_TOP; swHi = SW_FLOOR;
}
static int scEnd[4];                               // how far the words of each text row reach: no rain or confetti there
static bool scFree(int x, int y) { const int r = smTall() ? (y < 13 ? 0 : y < 22 ? 1 : y < 31 ? 2 : 3) : y < 8 ? 0 : y < 15 ? 1 : 3; return x > scEnd[r]; }
static void scInfo(const HlIn &s) {                // the temperature, under it the line
  const bool tall = smTall(); const uint32_t dimC = s.sleep ? 0x46558C : 0xB49C78;
  scEnd[0] = scEnd[1] = scEnd[2] = scEnd[3] = -1;
  if (s.wx) {
    const int x = scMini(s, 5, tall ? 2 : 0) + 2;
    if (tall) { setFont(9); scEnd[0] = printAt(scTemp(s), x, 12, scTempC(s)); } else scEnd[0] = smText(scTemp(s), x, 0, scTempC(s));
  } else scEnd[0] = smText(scDate(s), 0, 0, dimC);
  scEnd[1] = smText(s.line, 0, tall ? 15 : 8, s.lineC);
  if (tall) scEnd[2] = smText(String(WX_DOW[s.dow]) + " " + String(s.date), 0, 24, dimC);
  else if (hl.cur[0] == ' ' && hl.nxt[0] <= ' ' && s.wx) { smNarrow(WX_DOW[s.dow], 7, 17, dimC, true); smC(String(s.date), 7, 23, dimC); scEnd[3] = 14; }   // one-digit hours: the date in the free corner
}
static void scSky(const HlIn &s, int bx, int by) {
  const float t = hl.n * 0.04f; const bool umb = s.clothes & HC_UMB;
  if (!s.day && s.kind <= WX_PARTLY) for (int i = 0; i < 9; i++) {
    const int x = 3 + i * 29 % 61, y = 1 + i * 17 % (vH - scF.cap - 2); const uint8_t v = 50 + sin8(hl.n * 2 + i * 51) * 5 / 10; if (scFree(x - 1, y)) px(x, y, v << 16 | v << 8 | v);
  }
  if (!wwIsWet(s.kind)) return;
  for (int x = 0; x < 64; x++) {
    int top = scTopAt(x) - (hl.snow[x] >> 5);
    if (umb && x >= bx - 2 && x < bx + 13) top = std::min(top, std::max(0, by - 4 + abs(x - bx - 5) / 3)); else if (x >= bx && x < bx + 11) top = std::min(top, by);
    const int seed = (x * x * 7 + x * 31 + 5) % 23;
    if (s.kind != WX_SNOW) {
      if (x % 2) continue;
      const int y = (int)fmodf(t * (24 + seed % 9 * 2) + seed * 7.7f, vH + 8) - 4;
      if (y < top) { if (scFree(x, y)) px(x, y, 0x82C8FF); if (scFree(x, y - 1)) px(x, y - 1, 0x2A64D2); }
      else if (y - top < 2 && top < vH && scFree(x + 1, top - 1)) { px(x - 1, top - 1, 0xB4DCFF); px(x + 1, top - 1, 0xB4DCFF); }
    } else if (x % 3 == 1) {
      const int y = (int)fmodf(t * (5 + seed % 4) + seed * 5.3f, vH + 2), X = x + ((int)(t * 1.4f + seed) & 1);
      if (y < top && scFree(X, y)) px(X, y, 0xFFFFFF);
    }
  }
}
static void scSnow(const HlIn &s) {                // one LED deep on the digits, up to three on the floor
  for (int x = 0; x < 64; x++) {
    const int top = scTopAt(x), most = top < vH ? 32 : x <= scEnd[3] ? 64 : 96;   // (the date stands there)
    if (s.kind == WX_SNOW && !hl.mv && hl.snow[x] < most) hl.snow[x] += (hl.n + x * 7) % 3 == 0;
    bool busy = false; for (int k = 0; k < 4; k++) busy |= hl.mv && hl.ch >> k & 1 && x >= SC_X[k] - 1 && x < SC_X[k] + 13;
    if (!busy) for (int k = 1; k <= std::min<int>(hl.snow[x], most) >> 5; k++) px(x, top - k, 0xFFFFFF);
  }
}
static void scFrameA(const HlIn &s) {
  const uint32_t ink = s.ink; const int j = hl.j, cap = scF.cap, top = vH - cap; const float home = SC_X[3], gy = top - 12;
  int eyes = 0; const SmArt *mouth = s.kind <= WX_SUN || s.kind == WX_SNOW ? &SW_GRIN : &SW_SMILE; bool air = false, walk = false;
  int dy[4] = {0}, nd[4] = {99, 99, 99, 99};       // as in hlFrameA
  float by = gy; int runX = -1; if (hl.shake) hl.shake--;
  const bool hour = hl.ch & 3;
  if (hl.mv == HM_STAMP) {
    const int hit = 19;
    if (j <= 8) { eyes = 3; if (j > 3) by -= 2 * sinf(PI * (j - 3) / 5); }
    else if (j <= hit) { by -= 4 * sinf(PI * (j - 8) / 11.f); air = true; eyes = 1; mouth = &SW_GRIN; }
    if (j == hit) { for (int i = 0; i < 4; i++) if (hl.ch >> i & 1) scShatter(i, hl.cur[i], hl.snow[SC_X[i] + 4] > 31); hl.shake = 5; }
    if (j >= hit) for (int i = 0; i < 4; i++) if (hl.ch >> i & 1) { dy[i] = 99; const int from = hit + 13 + (hour ? i * 5 : 0); if (j > from) nd[i] = scSpring((j - from) * 0.03f); }
    if (j > hit) {
      const bool back = nd[3] < 99; const float fall = std::min<float>(cap, 0.4f * (j - hit) * (j - hit));
      by = gy + (back ? std::min(cap, nd[3]) : fall); air = fall < cap; eyes = back ? 3 : 4; mouth = back ? &SW_GRIN : &SW_OH;
    }
    if (j > hit + (hour ? 58 : 42)) { strcpy(hl.cur, hl.nxt); hl.mv = 0; }
  } else if (hl.mv == HM_DROP) {
    const float a = SC_X[2];
    if (j < 22) { hl.bx = std::max(a, hl.bx - 0.7f); walk = hl.bx > a; }
    else if (j < 47) { eyes = j < 40 ? 1 : 3; mouth = j < 40 ? &SW_OH : &SW_GRIN; }
    else { hl.bx = std::min(home, hl.bx + 0.7f); walk = hl.bx < home; eyes = 5; }
    const int f = j - 24; const float q = std::min(0.f, -(top + cap) + 0.31f * f * f * vH / 32);
    if (f > 0) {
      nd[3] = q; dy[3] = std::max(0, (int)q + cap);
      if (dy[3] > 0 && !hl.shake && q < 0) { hl.shake = 6; for (int i = 0; hlBit && i < 8 && hlBits < HL_N; i++) hlBit[hlBits++] = {(int16_t)((SC_X[3] + rnd(12)) * 8), (int16_t)(top * 8), (int8_t)(rnd(25) - 12), (int8_t)(-(int)rnd(14) - 5), 0}; for (int x = SC_X[3] - 1; x < 64; x++) hl.snow[x] = 0; }
      if (q >= 0) dy[3] = 99;
    }
    if (f >= 8 && f < 15) by -= 3 * sinf(PI * (f - 8) / 7.f);
    if (hl.bx >= home && j > 50) { strcpy(hl.cur, hl.nxt); hl.mv = 0; }
  } else if (hl.mv == HM_RUN) {
    walk = j < 40; eyes = j > 40 ? 3 : 5; runX = lroundf(18 * budSmooth(j / 38.f)); if (j > 40) mouth = &SW_GRIN;
    for (int x = SC_X[3] - 1; x < 64; x++) hl.snow[x] = 0;
    if (j > 55) { strcpy(hl.cur, hl.nxt); hl.mv = 0; runX = -1; }
  } else if (hl.mv == HM_QUIET) { if (j > 34) { strcpy(hl.cur, hl.nxt); hl.mv = 0; } }
  else {
    const int q = hl.n % 150;
    if (q % 70 < 4) eyes = 2; else if (q > 90 && q < 112) { eyes = 5; if (s.kind > WX_SUN && s.kind < WX_RAIN) mouth = &SW_WHISTLE; } else if (q > 120 && q < 138 && s.kind == WX_SNOW) { eyes = 1; mouth = &SW_GRIN; }
    if (s.party) { eyes = 3; mouth = &SW_GRIN; by -= 2 * fabsf(sinf(hl.n * 0.16f)); }
  }
  if (s.sleep) { eyes = 2; mouth = hl.n % 50 < 25 ? &SW_SMILE : &SW_OH; walk = false; }
  if (!hl.mv) hl.bx = home;
  const int bx = lroundf(hl.bx), Y = lroundf(by), sh = hl.shake & 1;
  scInfo(s);
  scSky(s, bx, Y);
  for (int i = 0; i < 4; i++) {
    const char o = hl.cur[i], n = hl.nxt[i]; const int x = SC_X[i];
    if (!hl.mv || !(hl.ch >> i & 1)) scDigit(o, x, top + sh, ink);
    else if (runX >= 0) { const int l = x - 1, r = i == 3 ? 64 : x + 13; scDigit(o, x - runX, top, ink, l, r); scDigit(n, x + 18 - runX, top, ink, l, r); }
    else if (hl.mv == HM_QUIET) { scDigit(o, x, top, mix(ink, 0, budClamp(j / 16.f))); if (j > 16) scDigit(n, x, top, mix(0, ink, budClamp((j - 16) / 16.f))); }
    else { if (dy[i] < 99) scDigit(o, x, top + dy[i], ink); if (nd[i] < 99) scDigit(n, x, top + nd[i], ink); }
  }
  scColon(31, top + sh, 3, nullptr, ink);
  scSnow(s);
  int keep = 0;
  for (int i = 0; i < hlBits; i++) {
    HlBit b = hlBit[i]; b.x += b.vx; b.y += b.vy; b.vy = std::min(90, b.vy + 3);
    if (b.y >= (vH - 2) * 8 && b.vy > 20 && rnd(3)) { b.y = (vH - 2) * 8; b.vy = -b.vy / 4; }
    if (b.y < vH * 8 && hl.j < 50 + (hour ? 16 : 0)) { const uint32_t c = b.c ? 0xFFFFFF : hl.j > 34 ? mix(ink, 0, budClamp((hl.j - 34) / 14.f)) : ink; for (int k = 0; k < 4; k++) if (scFree((b.x >> 3) + (k & 1), (b.y >> 3) + (k >> 1))) px((b.x >> 3) + (k & 1), (b.y >> 3) + (k >> 1), c); hlBit[keep++] = b; }
  }
  hlBits = keep;
  if (s.party) for (int i = 0; i < 12; i++) { const int q = hl.n + i * 23, x = i * 37 % 64 + ((q / 6 + i) & 1), y = q * (5 + i % 3) / 14 % (vH + 6) - 3; if (scFree(x, y)) px(x, y, WW_PARTY[std::max<int>(0, s.outfit)][i % 3]); }
  scBuddy(s, bx, Y, eyes, mouth, walk, air);
}

// ---------- The sky shows through the digits ----------
static void scFrameB(const HlIn &s) {
  if (s.kind == WX_SNOW && hl.n % 4 == 0 && hl.snow[0] < 110) hl.snow[0]++;
  static const uint8_t X[4] = {0, 15, 35, 50};
  const int off = hl.cur[0] == ' ' ? -7 : 0;
  hbFrame(s, scF.cap, 0.5f);
  for (int k = 0; k < 4; k++) hlRoll(s, k, scF.bits, scF.g, scF.cell, scF.cap, X[k] + off, 0, true);
  scColon(31 + off, 0, 3, &s, 0);
  hlRolled();
  const String t = s.wx ? scTemp(s) : scDate(s);
  if (smTall()) {
    const String d = String(WX_DOW[s.dow]) + " " + String(s.date);
    smText(t, 0, 47, s.wx ? scTempC(s) : 0xB49C78); if (s.wx) smText(d, 64 - smW(d), 47, 0xB49C78);
    smText(s.line, 32 - smW(s.line) / 2, 57, s.lineC);
  } else { smText(t, 0, 25, s.wx ? scTempC(s) : 0xB49C78); smText(s.line, 64 - smW(s.line), 25, s.lineC); }
}

// ---------- Clean ----------
static void scFrameC(const HlIn &s) {
  static const uint8_t X[4] = {0, 11, 27, 38};
  const int off = hl.cur[0] == ' ' ? -5 : 0, cap = scF.cap, top = 1;
  for (int k = 0; k < 4; k++) hlRoll(s, k, scF.bits, scF.g, scF.cell, cap, X[k] + off, top, false);
  scColon(23 + off, top, 2, nullptr, s.ink);
  hlRolled();
  const int y = top + (smTall() ? 5 : 0);          // the weather in the last 14 columns
  if (s.wx) {
    smMini(s.kind, s.day, 57, y, hl.n);
    const String t(s.temp); const uint32_t c = scTempC(s); const int w = smW(t);
    if (w <= 11) { const int x = 56 - (w + 2) / 2, ty = y + 11; smText(t, x, ty, c); for (int k = 0; k < 4; k++) px(x + w + 1 + k % 2, ty + k / 2, c); }
    else smNarrow(t, 57, y + 11, c, false);
  } else { smNarrow(MONTH3[s.mon], 57, y + 2, s.dim, true); smC(String(s.date), 57, y + 10, s.ink); }
  const int full = (s.sec + 1) * 64 / 60, bar = top + cap + 2;
  for (int x = 0; x < 64; x++) px(x, bar, x < full ? s.acc : 0x282C38);
  const String d = s.wx ? String(WX_DOW[s.dow]) + " " + scDate(s) : String(DAY7[s.dow]);
  if (smTall()) { smC(d, 32, bar + 6, s.dim); smC(s.line, 32, bar + 18, s.lineC); }
  else if (s.line.length()) smC(s.line, 32, bar + 4, s.lineC);
}
static void scFrame(const HlIn &s, uint8_t look) {
  memset(canvas, 0, CANVAS_BYTES); hl.n++; if (hl.mv) hl.j++;
  scF = scFont(look);
  look == LK_BUDDY ? scFrameA(s) : look == LK_SKY ? scFrameB(s) : scFrameC(s);
}
static void scLines(std::vector<HlSay> &out, const HlIn &s, uint8_t look, bool h12) {
  const bool tall = smTall();
  const int room = look == LK_BUDDY ? (s.sleep ? 40 : SC_TEXT) : look == LK_SKY ? (tall ? 64 : 61 - smW(s.wx ? scTemp(s) : scDate(s))) : 64;
  hlLines(out, room, tall || (look == LK_BUDDY && s.wx && h12 && hl.cur[0] <= ' ' && hl.nxt[0] <= ' '));
}
