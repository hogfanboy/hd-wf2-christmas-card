// ---------- Stocks: all of them on one screen, then each one with the buddy walking its day ----------
// A stocks item plays (128x64 picture):
//   the board   up to five on a screen, as a race from the checkered start to the finish: how far = how big the move, all on one
//               scale; a buddy in the green for a gain, a bear in the red for a loss (2 or 3 of them: the price too)
//   each one    name, price (its digits roll in), change, in front of today's prices a scene that goes with the day
//               (stkKind: up, great, down, bear, flat; an earlier day's price: in the dark, the buddy sleeps)
//   week, year  after each one's scene, when the website sent them (stkCard): today, the week and the year in three rows. Once
//               per round, for the first one, stkZoom instead: the camera pulls back from today to the week and the year
// Every price says when it was made (stkAsOf): "AS OF 2:45 PM" while it trades, "TODAY'S CLOSE", "FRI CLOSE".
// Option view=board|each (show.ino): only one of the two. One symbol has no board. Walls of 256x128 LEDs and "No buddy":
// the same without the buddy, the hill gets its room.
// An effect picked for the item is drawn in place of the chart. Small walls draw one symbol at a time (xsmall.ino smStock).
// The quotes come from the website (online.ino marketGet, tools/build-feeds.mjs), newer prices from quotes.ino. POST /api/buddy?k=110 board, 111..117
// one made-up day each: big day, up, down, bear, weekend, no change, up over 1 %; 118 the week and the year, 119 pulling back. The app draws the same in web/app/9-stocks.js.
static const uint32_t STK_UP = 0x30DC6E, STK_DOWN = 0xFF4650;
static const uint32_t STK_EACH = 5000, STK_BOARD = 5000, STK_CARD = 4000, STK_ZOOM = 6600;   // ms on the panel when the item has no time of its own
static const int STK_ROWS = 5;                    // symbols on one board
static const int SKY0 = 27;                       // the scene's first row, under the price
static uint32_t stkColor(const StkQ &q) { return q.up ? STK_UP : STK_DOWN; }

static uint8_t stkLine(const String &s, uint8_t *v, unsigned room) {   // a line of the feed, '0'..'o' = 0-63
  uint8_t n = 0; for (unsigned i = 0; i < s.length() && n < room; i++) v[n++] = constrain(s[i] - '0', 0, 63);
  return n;
}
static void stkReadMore(const String &l, StkQ &q) {   // the week and the year (fields 10-14, all or none)
  const String w = field(l, 10), y = field(l, 11), sp = field(l, 14); if (w.isEmpty() || y.isEmpty()) return;
  q.wk = constrain(w.toFloat(), -100.f, 9999.f); q.yt = constrain(y.toFloat(), -100.f, 9999.f); q.more = true;
  q.nw = stkLine(field(l, 12), q.wv, sizeof(q.wv)); q.ny = stkLine(field(l, 13), q.yv, sizeof(q.yv));
  const int a = sp.indexOf(','), b = sp.indexOf(',', a + 1); if (a < 0 || b < 0) { q.nw = q.ny = 0; return; }   // no lines: no pulling back
  q.span[0] = sp.substring(0, a).toFloat(); q.span[1] = sp.substring(a + 1, b).toFloat(); q.span[2] = sp.substring(b + 1).toFloat();
}
// One line of markets.txt. Without the fields 6-9 (an old copy) there is no time and the coarse line.
static bool stkRead(const String &l, StkQ &q) {
  q = StkQ();
  q.name = field(l, 1); q.price = withCommas(field(l, 2)); q.chg = field(l, 3); q.pct = field(l, 4);
  if (q.name.isEmpty() || q.price.isEmpty()) return false;
  q.p = q.pct.toFloat(); q.up = q.chg[0] != '-';
  if (q.chg[0] == '-') q.chg.remove(0, 1);
  if (q.pct[0] == '-') q.pct.remove(0, 1);
  q.chg = String(q.up ? "+" : "-") + withCommas(q.chg); q.pct = String(q.up ? "+" : "-") + q.pct + "%";
  q.at = field(l, 6).toInt(); q.closed = field(l, 7) == "c";
  if (q.at) q.part = constrain((int)field(l, 8).toInt(), 1, 100);
  stkReadMore(l, q);
  const String s = field(l, 9);
  if (s.length() > 2) { q.prev = constrain(s[0] - '0', 0, 63); for (unsigned i = 1; i < s.length() && q.n < sizeof(q.v); i++) q.v[q.n++] = constrain(s[i] - '0', 0, 63); return true; }
  const String o = field(l, 5);
  for (int a = 0; a < (int)o.length() && q.n < sizeof(q.v);) { int e = o.indexOf(',', a); if (e < 0) e = o.length(); q.v[q.n++] = constrain((int)o.substring(a, e).toInt(), 0, 15) * 4; a = e + 1; }
  if (q.n) q.prev = q.v[0];
  return true;
}
// Days since the price was made, by the card's calendar.
static int stkDays(const StkQ &q, struct tm &lt) {
  time_t now = time(nullptr); struct tm n; localtime_r(&now, &n); localtime_r(&q.at, &lt);
  n.tm_hour = 12; n.tm_min = n.tm_sec = 0; n.tm_isdst = -1; struct tm a = lt; a.tm_hour = 12; a.tm_min = a.tm_sec = 0; a.tm_isdst = -1;
  return lroundf((float)(mktime(&n) - mktime(&a)) / 86400);
}
static String stkClock(const struct tm &lt, bool shrt) {
  char b[12];
  if (!geoUsesF()) snprintf(b, sizeof(b), "%d:%02d", lt.tm_hour, lt.tm_min);
  else snprintf(b, sizeof(b), shrt ? "%d:%02d%s" : "%d:%02d %sM", lt.tm_hour % 12 ? lt.tm_hour % 12 : 12, lt.tm_min, lt.tm_hour < 12 ? "A" : "P");
  return b;
}
// When the price was made, the longest wording that fits (w: how wide one is). "" = the website didn't say.
static String stkAsOf(const StkQ &q, int room, int (*w)(const String &)) {
  if (!q.at) return "";
  struct tm lt; const int d = stkDays(q, lt);
  const String day = d > 6 || d < 0 ? String(MONTH3[lt.tm_mon]) + " " + String(lt.tm_mday) : String(WX_DOW[lt.tm_wday]);
  String f[4]; int n = 0;
  if (q.closed) { if (d) { f[n++] = day + " CLOSE"; f[n++] = day; } else { f[n++] = "TODAY'S CLOSE"; f[n++] = "AT CLOSE"; f[n++] = "CLOSE"; } }
  else { const String c = stkClock(lt, false); if (d) { f[n++] = day + " " + c; f[n++] = day; } else { f[n++] = "AS OF " + c; f[n++] = c; f[n++] = stkClock(lt, true); } }
  for (int i = 0; i < n; i++) if (w(f[i]) <= room) return f[i];
  return "";
}
static String stkShort(const String &name) { const int e = name.indexOf(' '); return e > 0 && name.length() > 10 ? name.substring(0, e) : name; }   // where it is narrow
static bool stkOld(const StkQ &q) { struct tm lt; return q.at && q.closed && stkDays(q, lt) > 0; }

static bool stkWalks() { return hlOn() && !noBuddy; }   // the buddy is there

// ---------- The board ----------
// One time for the whole list, at the top: the one most of them have (up to 7.5 minutes apart: the oldest of those; or the
// same close). Only a price from another time says its own next to it (gold and oil come 10 minutes late, the Russell 15).
static bool stkSame(const StkQ &a, const StkQ &k) {
  if (!a.at || !k.at || a.closed != k.closed) return false;
  if (!a.closed) return k.at >= a.at && k.at - a.at < 450;
  struct tm x, y; localtime_r(&a.at, &x); localtime_r(&k.at, &y);
  return x.tm_yday == y.tm_yday;
}
// The short time next to such a price: "2:05", the header says the rest; "MON", "CLOSE" when it is from another day or the close.
static String stkOwn(const StkQ &q, int room) {
  struct tm lt; if (q.closed || stkDays(q, lt)) return stkAsOf(q, room, hlLineW);
  const String c = stkClock(lt, false); const int e = c.indexOf(' ');
  return e > 0 ? c.substring(0, e) : c;
}
static const StkQ *stkMain(const std::vector<StkQ> &q) {
  const StkQ *m = nullptr; int most = 0;
  for (auto &a : q) {
    int n = 0; for (auto &k : q) n += stkSame(a, k);
    if (n > most || (n && n == most && a.at > m->at)) { most = n; m = &a; }
  }
  return m;
}
// ---------- Drawing ----------
// Pictures (stk_art.h, tools/make-stockart.py), sticks and arms, all with a black edge. Nothing is drawn above row stkTop.
static int stkTop = SKY0;
static uint32_t stkAt(int x, int y) { const uint8_t *p = canvas[y][x]; return p[0] << 16 | p[1] << 8 | p[2]; }
static void stkDot(int x, int y, uint32_t c) { if (y >= stkTop) px(x, y, c); }
static void stkMix(int x, int y, uint32_t c, float a) { if ((unsigned)x < (unsigned)W && (unsigned)y < (unsigned)H) px(x, y, mix(stkAt(x, y), c, a)); }
static void stkPic(const StkPic &a, int x, int y, bool flip) {
  if (noBuddy) return;
  for (int pass = 0; pass < 2; pass++) {
    const uint8_t *d = a.d;
    for (int i = 0; i < a.w * a.h; d++) for (int k = *d >> 6; k >= 0; k--, i++) {
      if (!(*d & 63)) continue;
      const int X = x + (flip ? a.w - 1 - i % a.w : i % a.w), Y = y + i / a.w;
      if (pass) stkDot(X, Y, STK_PAL[*d & 63]); else { stkDot(X - 1, Y, 0); stkDot(X + 1, Y, 0); stkDot(X, Y - 1, 0); stkDot(X, Y + 1, 0); }
    }
  }
}
static void stkStick(float x0, float y0, float x1, float y1, float r, uint32_t lit, uint32_t c, uint32_t dark) {   // r thick, lit from the top left
  const float vx = x1 - x0, vy = y1 - y0, l2 = vx * vx + vy * vy + 0.001f;
  for (int pass = 0; pass < 2; pass++) for (int y = floorf(std::min(y0, y1) - r - 1); y <= std::max(y0, y1) + r + 1; y++) for (int x = floorf(std::min(x0, x1) - r - 1); x <= std::max(x0, x1) + r + 1; x++) {
    const float qx = x - x0, qy = y - y0, t = budClamp((qx * vx + qy * vy) / l2), ex = qx - vx * t, ey = qy - vy * t, d = sqrtf(ex * ex + ey * ey);
    if (!pass) { if (d <= r + 1) stkDot(x, y, 0); }
    else if (d <= r) { const float s = (-ex * 0.5f - ey) / r; stkDot(x, y, s > 0.45f ? lit : s < -0.45f ? dark : c); }
  }
}
static void stkArm(float x0, float y0, float x1, float y1) {   // the buddy's arm, in the color of its feet
  const uint32_t f = bpColor(BP_FOOT, 0xFF9614); stkStick(x0, y0, x1, y1, 1.3f, mix(f, 0xFFFFFF, 0.45f), f, mix(f, 0x641E00, 0.4f));
}
// Big numbers with a solid side to the lower right and a black line around it all, light at the top, deeper at the bottom.
// The letters' shape is kept as one bit per LED, so all of it takes a few shifts per row.
struct StkBits { uint32_t r[30][4]; };
static void stkShift(uint32_t *to, const uint32_t *r, int k) {   // ORs row r into to, moved k LEDs to the right (negative: left)
  for (int i = 0; i < 4; i++) to[i] |= k > 0 ? r[i] << k | (i ? r[i - 1] >> (32 - k) : 0) : k < 0 ? r[i] >> -k | (i < 3 ? r[i + 1] << (32 + k) : 0) : r[i];
}
static StkInk stkInkOf(uint32_t c) { return {c, digitLow(c), digitSide(c)}; }
// s at x on baseline base. up (may be null): how many rows higher each letter is (digits that roll in).
static void stkSolid(const String &s, int x, int base, int side, const StkInk &ink, bool rainbow, const int8_t *up) {
  const int cap = pjf->cap, top = base - cap - 4; const int R = cap + 12;   // rows top .. top + R - 1
  if (R > 30) return;
  StkBits g = {}, d = {};
  auto each = [&](auto f) {                        // every lit LED: letter, column, row
    int X = x;
    for (unsigned k = 0; k < s.length(); k++) {
      const PJGlyph &q = pjGlyph(s[k]); const uint8_t *bits = pjf->bits + q.off; const int y0 = base + q.dy - (up ? up[k] : 0);
      for (int i = 0, n = q.w * q.h; i < n; i++) if (bits[i >> 3] << (i & 7) & 128) { const int cx = X + q.dx + i % q.w, cy = y0 + i / q.w; if ((unsigned)cx < (unsigned)W && cy >= top && cy < top + R) f(k, cx, cy); }
      X += q.adv;
    }
  };
  each([&](int, int cx, int cy) { g.r[cy - top][cx >> 5] |= 1u << (cx & 31); });
  for (int y = 0; y < R; y++) {                    // d: the side. Inside a letter (8, 0, 6) it is only 1 LED deep, so the hole stays open
    uint32_t a[4] = {}, b[4] = {}, l[4] = {}, r[4] = {}, u[4] = {}, o[4] = {}, n[4] = {};
    if (y) stkShift(a, g.r[y - 1], 1);
    if (y > 1 && side > 1) stkShift(b, g.r[y - 2], 2);
    for (int k = 1; k < 6; k++) { stkShift(l, g.r[y], k); stkShift(r, g.r[y], -k); }
    for (int k = 1; k < 9; k++) { if (y >= k) stkShift(u, g.r[y - k], 0); if (y + k < R) stkShift(o, g.r[y + k], 0); }
    stkShift(n, g.r[y], -1);
    for (int i = 0; i < 4; i++) { const uint32_t hole = l[i] & r[i] & u[i] & o[i]; d.r[y][i] = (a[i] | (b[i] & ~hole)) & ~g.r[y][i] & ~(n[i] & ~hole); }   // (black right before the next letter)
  }
  for (int y = 0; y < R; y++) {
    if ((unsigned)(top + y) >= (unsigned)H) continue;
    uint32_t e[4] = {};
    for (int j = std::max(0, y - 1); j <= y + 1 && j < R; j++) for (int k = -1; k <= 1; k++) { stkShift(e, g.r[j], k); stkShift(e, d.r[j], k); }
    for (int i = 0; i < 4; i++) for (uint32_t m = e[i] & ~g.r[y][i]; m; m &= m - 1) { const int b = __builtin_ctz(m); px(i * 32 + b, top + y, d.r[y][i] >> b & 1 ? ink.side : 0); }
  }
  uint32_t shade[30]; int was = -1;
  each([&](int k, int cx, int cy) {
    if (k != was) {
      if (was < 0 || rainbow || up) { const StkInk c = rainbow ? stkInkOf(hsv((millis() / 4 + k * 120) % 1536)) : ink;
        for (int y = 0; y < R; y++) { const float v = budClamp((top + y + (up ? up[k] : 0) - base + cap) / (cap - 1.f)); shade[y] = digitFront(c.main, c.low, v); } }
      was = k;
    }
    px(cx, cy, shade[cy - top]);
  });
}
static bool stkPlainText() {                       // the classic fonts and walls of 256x128 LEDs: letters without the side
#if HAS_FINE
  if (fineOn()) return true;
#endif
  return !pjf;
}
static void stkPctText(const String &s, int x, bool up, int top = 11) {   // a percent: green or red
  setFont(9);
  if (stkPlainText()) { printAt(s, x + 1, top + pjf->cap, up ? STK_UP : STK_DOWN); return; }
  stkSolid(s, x, top + pjf->cap, 1, up ? StkInk{STK_UP, 0x14B450, 0x04401C} : StkInk{0xFF505A, 0xE1283C, 0x5A0614}, false, nullptr);
}

// The small buddy (the one of the P5 panels) with its body's top left at x, y.
static void stkMini(int x, int y, uint32_t n, bool walk) {
  if (noBuddy) return;
  const bool step = n / 4 & 1; const int by = y - (walk && step);
  swAll = true; ww.light = 1; wwLean = 0;
  for (wwPass = 0; wwPass < 2; wwPass++) {
    for (int f = 0; f < 2; f++) for (int i = 0; i < 3; i++) {
      const int fx = walk ? (f ? (step ? 7 : 5) : (step ? 1 : 3)) : (f ? 6 : 2); const bool up = walk && !f == step;
      for (int r = 0; r < (up ? 1 : 2); r++) swPut(x + fx + i, y + 10 + r, swInk(r == (up ? 0 : 1) ? 'd' : 'D'), true, 1);
    }
    swArt(SW_BODY, x, by); swArt(SW_TOP_, x, by);
    if (walk) swArt(SW_EYES, x, by + 2); else swArt(SW_HAPPY, x + 1, by + 2);
    swArt(SW_GRIN, x + (walk ? 2 : 3), by + 6);
  }
  swAll = false;
}
// The board is a race: a row for each, green for a gain with the small buddy in it, red for a loss with a bear, from the
// checkered start towards the finish. How far = how big the move is, all on one scale.
static void stkBoard(const ShowItem &it, const std::vector<StkQ> &q, int from, int n, uint32_t f) {
  const StkQ *one = stkMain(q);
  label("STOCKS", 1, 0, th().acc); stkTop = 0;
  const bool two = n < 3, tall = n < 4;            // tall: room for the price under the name; two: and for bigger names
  const int rh = two ? 26 : tall ? 18 : n == 4 ? 13 : 11, y0 = 65 - n * rh, bh = rh - 1;
  int nameW = 0, pctW = 0, far = from; bool late = false; float most = 0.5f;
  for (int i = from; i < from + n; i++) {
    nameW = std::max(nameW, std::max(two ? labelW(q[i].name) : hlLineW(stkShort(q[i].name)), tall ? hlLineW(q[i].price) : 0));
    if (tall) setFont(9); else labelFont();
    pctW = std::max(pctW, textWidth(q[i].pct)); late |= q[i].at && !stkSame(*one, q[i]);
    if (fabsf(q[i].p) > most) { most = fabsf(q[i].p); far = i; }
  }
  if (one) { const String t = stkAsOf(*one, 80, hlLineW); FineMask fm; hlLine(t, W - 1 - hlLineW(t), 1, th().dim); }
  const int a = nameW + 5, b = W - pctW - 5, r0 = a + 3, room = std::max(0, b - 2 - r0 - 10);   // the start, the finish, how far one can run
  for (int k = 0; k < n; k++) for (int r = 0; r < bh; r++) {
    const int y = y0 + k * rh + r; const uint32_t c = q[from + k].up ? 0x1EC85A : 0xE6283C; const bool edge = !r || r == bh - 1;
    const uint32_t name = mix(0, c, !r ? 0.34f : r == bh - 1 ? 0.12f : 0.26f - r * 0.12f / bh), lane = mix(0, c, edge ? 0.10f : 0.15f);
    for (int x = 0; x < b; x++) px(x, y, x < a ? name : lane);
    for (int i = 0; i < 3; i++) { px(a + i, y, (i + y) & 1 ? 0xF0F5FF : 0x141823); px(b - i, y, (i + y) & 1 ? 0xF0F5FF : 0x141823); }
  }
  for (int k = 0; k < n; k++) {
    const StkQ &s = q[from + k]; const int y = y0 + k * rh; const uint32_t c = s.up ? 0x28DC64 : 0xFF3C4B;
    const float go = budSpring(((int)f - 4 - k * 3) * 0.028f); const int len = constrain((int)lroundf(room * fabsf(s.p) / most * go), 0, room), e = r0 + len;
    const bool own = s.at && !stkSame(*one, s);
    for (int r = 1; r < bh - 1; r++) {
      const uint32_t ink = r == 1 ? mix(c, 0xFFFFFF, 0.45f) : r >= bh - 3 ? mix(c, 0, 0.45f) : c;
      for (int x = r0; x < e + 3; x++) px(x, y + r, mix(0, ink, (0.30f + 0.54f * (x - r0 + 1) / (len + 3)) * ((x - (int)f / 2 + 1200 - abs(r - bh / 2)) % 9 < 3 ? 1.18f : 0.92f)));   // arrows run along it
    }
    const uint32_t ink = it.rainbow ? hsv((f * 10 + (from + k) * 240) % 1536) : it.fg; const String nm = two ? s.name : stkShort(s.name);
    for (int p = 1; p >= 0; p--) {                 // with a shadow
      const int ny = y + (two ? 3 : tall ? 1 : 2 + (n == 4)) + p;
      if (two) label(nm, 2 + p, ny, p ? 0 : ink); else { FineMask fm; hlLine(nm, 2 + p, ny, p ? 0 : ink); }
      if (tall) { FineMask fm; hlLine(s.price, 2 + p, y + (two ? 15 : 9) + p, p ? 0 : 0xDCE1F0); }
    }
    if (tall) { setFont(9); stkPctText(s.pct, W - 2 - textWidth(s.pct), s.up, y + bh / 2 - 5); } else label(s.pct, W - 1 - labelW(s.pct), y + bh / 2 - 4 + !pjLabels, s.up ? 0x3CF078 : 0xFF5A64);
    if (own) { const String t = stkOwn(s, std::min(25, b - r0 - 4)); FineMask fm; stkEdged(t, b - 4 - hlLineW(t), y + bh / 2 - 3, th().dim); continue; }   // its own time, in the lane
    if (!stkWalks()) { for (int r = 0; r < bh; r++) for (int j = 1; j < 3; j++) px(e + j, y + r, j == 2 ? c : mix(c, 0xFFFFFF, 0.55f)); continue; }
    const bool walk = go < 0.97f; const int hop = walk || from + k == far ? (int)(2.2f * fabsf(sinf((f + k * 5) * 0.3f))) : (f + k * 11) % 40 < 5;
    if (s.up) stkMini(e - 1, y + bh - 12 - hop, f + k * 3, walk); else stkPic((f + k * 3) / 4 & 1 && walk ? STK_CUB1 : STK_CUB0, e, y + bh - 12 - hop, false);
  }
  stkTop = SKY0;
}

// ---------- One of them ----------
// Every kind of day has its own scene (stkKind) in front of the day's real prices: the bars behind are about 40 minutes each,
// green above the close before, red below it, and the ground's edge (the track, the line behind the court) is the day's line.
// Nothing in it may look like the weather (Hog): no sun, clouds, rain; moon and stars only while the market sleeps.
//   up       golf: a swing, the ball flies to the green and rolls in; from +1 % it dances on a heap of coins
//   great    from +2 %: on a rocket among the stars, with fireworks
//   down     the line is a roller coaster
//   bear     from -2 %: a bear chases it down the line
//   flat     nobody wins: two of them play tennis
//   An earlier day's price: in bed. "No buddy" and 256x128 walls: the line alone, with more room (stkAlone).
enum { SS_UP, SS_GREAT, SS_DOWN, SS_BEAR, SS_FLAT };
static int stkKind(const StkQ &q) { return fabsf(q.p) < 0.1f ? SS_FLAT : q.p >= 2 ? SS_GREAT : q.p <= -2 ? SS_BEAR : q.up ? SS_UP : SS_DOWN; }
static int stkHash(int i) { i = i * 7919 + 1301; return (i ^ i >> 7) & 1023; }
static void stkBack(const StkQ &q, StkScene &o, int kind, bool night) {
  static const uint32_t B[5][3] = {{0x00140F, 0x003C2A, 0x006E46}, {0x0C0032, 0x320A82, 0x8C1EB4}, {0x1E0014, 0x500A2A, 0x8C1432}, {0x1E0800, 0x501400, 0x962800}, {0x06101E, 0x10284B, 0x1E4678}};
  const uint32_t *s = B[kind];
  for (int y = SKY0 - 1; y < H; y++) {
    const float v = (y - SKY0 + 1) / 37.f;
    o.row[y] = mix(0, v < 0.25f ? mix(0, s[0], v * 4) : v < 0.6f ? mix(s[0], s[1], (v - 0.25f) / 0.35f) : mix(s[1], s[2], (v - 0.6f) / 0.4f), night ? 0.28f : 1);
    for (int x = 0; x < W; x++) px(x, y, o.row[y]);
  }
  if (kind == SS_GREAT && !night) {                // stars, they fly past the rocket
    for (int i = 0; i < 40; i++) {
      const int h = stkHash(i), v = 1 + h % 3, x = (h + 4096 - (int)(o.n * v) % 1024) % 160 - 10, y = SKY0 + 2 + stkHash(i + 50) % 33;
      for (int k = 0; k < v * 2; k++) stkMix(x + k, y, 0xFFFFFF, (0.25f + v * 0.2f) * (1 - k / (v * 2.f)));
    }
    return;
  }
  if (q.n < 6 || o.endX < 30) return;
  const int K = std::max(1, (int)lroundf(10 * q.part / 100.f));
  for (int k = 0; k < K; k++) {                    // the bars, they grow one after the other
    const int b = (k + 1) * (q.n - 1) / K, x0 = k * (o.endX + 1) / K + 1, x1 = (k + 1) * (o.endX + 1) / K - 2;
    const int t = 63 - lroundf((8 + lroundf(q.v[b] * 24 / 63.f)) * budClamp(((int)o.n - k) / 6.f)); const float d = night ? 0.4f : 0.8f;
    const uint32_t c = q.v[b] >= q.prev ? STK_UP : STK_DOWN, lit = mix(c, 0xFFFFFF, 0.35f);
    for (int y = t; y < H; y++) { const float f = 0.42f * (1 - (y - t) / 34.f) * d; if (f > 0) for (int x = x0; x <= x1; x++) stkMix(x, y, y == t || x == x0 ? lit : c, y == t ? 0.62f * d : x == x1 ? f * 0.5f : f); }
  }
}
static void stkGround(const StkQ &q, StkScene &o, int low, int amp) {   // the day's line between rows low - amp and low; past now it stays level
  for (int x = 0; x < W; x++) {
    if (q.n < 2) { o.g[x] = low; o.up[x] = q.up; continue; }
    const float f = std::min(x, o.endX) * (q.n - 1.f) / o.endX; const int i = std::min<int>(q.n - 2, f); const float v = q.v[i] + (q.v[i + 1] - q.v[i]) * (f - i);
    o.g[x] = low - lroundf(v * amp / 63); o.up[x] = v >= q.prev;
  }
}
static void stkGlow(StkScene &o, float dim, bool live) {   // the line itself; live: a cross blinks at now
  for (int x = 0; x <= o.endX; x++) {
    const uint32_t c = mix(0, o.up[x] ? 0x46FF82 : 0xFF5A5F, dim); const int g = o.g[x], p = x ? o.g[x - 1] : g;
    for (int y = std::min(g, p + (p < g)); y <= std::max(g, p - (p > g)); y++) stkDot(x, y, c);
    stkMix(x, g + 1, c, 0.55f); stkMix(x, g - 1, c, 0.28f);
  }
  if (!live) return;
  const float a = 0.5f + 0.5f * sin8(o.n * 9) / 255.f;
  for (int k = -2; k <= 2; k++) { stkMix(o.endX + k, o.g[o.endX], 0xFFFFFF, abs(k) == 2 ? a * 0.4f : a); stkMix(o.endX, o.g[o.endX] + k, 0xFFFFFF, abs(k) == 2 ? a * 0.4f : a); }
}
static void stkBuddy(StkScene &o, int x, int y, int eyes, int mouth, bool walk, bool air) { hl.n = o.n; hl.walk = walk; hlBuddy(o.s, x, y, eyes, mouth, walk, air); }
static void stkBurst(StkScene &o, int t, int id) {   // a firework: rays of sparks with bright ends
  static const uint32_t C[] = {0x50E6FF, 0xFFD23C, 0xFF64B4, 0x78FF8C}; static const uint8_t X[] = {46, 22, 112, 60, 12, 36}, Y[] = {43, 47, 38, 40, 44, 41};
  if (t < 0 || t > 30) return;
  const int cx = X[id % 6], cy = Y[id % 6]; const uint32_t c = C[id & 3]; const float r = 13 * (1 - expf(-t * 0.17f)), fade = t < 14 ? 1 : 1 - (t - 14) / 17.f;
  for (int i = 0; i < 14; i++) {
    const float a = i * (2 * PI / 14) + id * 0.7f, ca = cosf(a), sa = sinf(a);
    for (int e = 0; e < 6; e++) {
      if (t > 12 && (stkHash(i * 5 + e * 3 + t / 2 + id) & 15) < t - 13) continue;
      const float q = r * (i & 1 ? 0.68f : 1) - e * 1.5f; if (q < 1) continue;
      const int x = lroundf(cx + ca * q), y = lroundf(cy + sa * q * 0.9f + t * t * 0.006f); if (y < SKY0 + 1 || (unsigned)x >= (unsigned)W || y >= o.g[x]) continue;
      stkMix(x, y, e == 0 ? 0xFFFFFF : e & 1 ? c : mix(c, 0xFFFFFF, 0.5f), (e == 0 ? 1 : 1 - e * 0.15f) * fade);
    }
  }
  if (t < 5) for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) if (abs(i) + abs(j) < 4 - t / 2) stkDot(cx + i, cy + j, 0xFFFFFF);
}
static void stkFireworks(StkScene &o) { for (int i = 0; i < 3; i++) { const int t = (int)o.n - 26 - i * 13; if (t >= 0) stkBurst(o, t % 39, t / 39 * 3 + i); } }
static void stkPuff(float cx, float cy, float r, uint32_t lit, uint32_t dark) {   // smoke, dust: a ball in four tones
  for (int y = floorf(cy - r); y <= cy + r; y++) for (int x = floorf(cx - r); x <= cx + r; x++) {
    const float dx = x - cx, dy = y - cy, d = dx * dx + dy * dy; if (d > r * r) continue;
    stkDot(x, y, mix(dark, lit, floorf(budClamp(0.5f + (-dx * 0.4f - dy * 0.7f) / r * 0.6f + sqrtf(r * r - d) / r * 0.15f) * 4) / 4));
  }
}
static void stkGrass(StkScene &o) {
  for (int x = 0; x < W; x++) for (int y = o.g[x]; y < H; y++) {
    const int d = y - o.g[x];
    stkDot(x, y, !d ? 0x46D25A : d > 2 && stkHash(x * 5 + y * 131) % 53 == 0 ? (x & 1 ? 0xFFE650 : 0xFF96C8) : mix((x + d * 2) / 9 & 1 ? 0x1EAA3C : 0x128232, 0x032D12, std::min(1.f, d / 15.f)));   // mown in stripes, with flowers
  }
}
static void stkGolf(const StkQ &q, StkScene &o) {
  const int n = o.n, pin = 111, bx = 52, hit = 30, land = 62, in = 80;
  stkGround(q, o, 61, 9); stkGrass(o);
  for (int x = std::max(pin - 12, o.endX + 1); x < W; x++) for (int y = o.g[x]; y < o.g[x] + 3 && y < H; y++) stkDot(x, y, y == o.g[x] ? 0x8CFF78 : 0x50C850);   // the green
  stkGlow(o, 1, !q.closed);
  const int base = o.g[pin], foot = o.g[bx + 10] + 1, tee = bx + 26;
  for (int i = -2; i <= 2; i++) { stkDot(pin + i, base, 0); stkDot(pin + i, base + 1, abs(i) < 2 ? 0x041E0A : 0); }   // the hole and its flag
  for (int r = 1; r < 25; r++) for (int i = -1; i <= 1; i++) stkDot(pin + i, base - r, i ? 0 : r % 8 < 4 ? 0xFFFFFF : 0xC8D2E6);
  for (int i = 1; i < 14; i++) {
    const float w = sinf(i * 0.6f - n * 0.35f) * i / 12; const int e = lroundf(1.5f * w), a = i * 2 / 5, b = 10 - i * 2 / 5;
    for (int r = a - 1; r <= b; r++) stkDot(pin + i, base - 24 + r + e, r < a || r == b || i == 13 ? 0 : w > 0.25f ? 0xFF6450 : w < -0.25f ? 0xB40A1E : 0xF0283C);
  }
  // the swing: arm and club turn around the shoulder, a = from straight down towards the flag
  const float a = n <= 14 ? 0.7f + 0.05f * sinf(n * 0.5f) : n <= 25 ? 0.7f - 2.85f * budSmooth((n - 14) / 11.f) : n <= hit ? -2.15f + 2.85f * (n - 25) / (hit - 25.f) : 0.7f + 1.8f * budSmooth((n - hit) / 6.f);
  const bool won = n > in; const float hop = won ? fabsf(sinf((n - in) * 0.2f)) : 0, ty = o.g[tee] - 2, gy = o.g[pin - 11] - 2; const int y = foot - 21 - lroundf(5 * hop);
  float X = tee, Y = ty;                           // the ball
  if (n > hit && n <= land) { const float u = (n - hit) / (float)(land - hit); X = tee + (pin - 11 - tee) * u; Y = ty + (gy - ty) * u - 76 * u * (1 - u); }
  else if (n > land) { const float u = budClamp((n - land) / (float)(in - land)); X = pin - 11 + 11 * u; Y = o.g[(int)X] - 2 - 4 * fabsf(sinf(u * 6)) * (1 - u); }
  if (n > hit && n < land + 12) for (int i = 2; i < 22; i += 2) { const float u = (n - hit - i) / (float)(land - hit); if (u > 0 && u < 1) stkMix(lroundf(tee + (pin - 11 - tee) * u), std::max<int>(SKY0 + 1, lroundf(ty + (gy - ty) * u - 76 * u * (1 - u))), 0xFFFFFF, 0.75f - i * 0.03f); }
  const float sx = bx + 17, sy = y + 12, ca = cosf(a), sa = sinf(a), hx = sx + 5 * sa, hy = sy + 5 * ca, ex = sx + 13 * sa, ey = sy + 13 * ca;
  auto club = [&] { stkStick(hx, hy, ex, ey, 0.5f, 0xFFFFFF, 0xDCE6FF, 0x96A0BE); stkStick(ex, ey, ex + 2 * ca, ey - 2 * sa, 1, 0xFFFFFF, 0xC8D2E6, 0x8C96B4); stkArm(sx, sy, hx, hy); };
  if (!won && a < 0.3f) club();                    // behind it
  stkBuddy(o, bx, y, won ? BS_WALK_EYES_HAPPY : n > hit ? BS_WALK_EYES_UP : n % 60 < 4 ? BS_WALK_EYES_BLINK : BS_WALK_EYES_RIGHT, won || n <= hit ? BS_WALK_GRIN : BS_WALK_OH, false, hop > 0.5f);
  if (won) { stkArm(bx + 2, y + 11, bx - 3, y + 6); stkArm(bx + 17, y + 11, bx + 22, y + 6); } else if (a >= 0.3f) club();
  if (!won) for (int b = -2; b <= 2; b++) for (int c = -2; c <= 2; c++) if (abs(b) + abs(c) < 4) stkDot(lroundf(X) + b, lroundf(Y) + c, abs(b) == 2 || abs(c) == 2 ? 0 : b + c > 0 ? 0xBEC8DC : 0xFFFFFF);
  const int k = n - in;
  if (k > 0 && k <= 40) for (int i = 0; i < 22; i++) {   // it's in
    const float d = -PI * (0.08f + 0.84f * (i / 21.f)), v = (1.1f + stkHash(i) % 100 / 90.f) * k; const int x = lroundf(pin + cosf(d) * v * 0.75f), yy = lroundf(base - 6 + sinf(d) * v * 0.8f + k * k * 0.03f);
    if ((unsigned)x >= (unsigned)W || yy >= o.g[x]) continue;
    const uint32_t c = hsv(i * 211 % 1536); stkDot(x, yy, c); if ((k / 3 + i) & 1) stkDot(x + 1, yy, c); else stkDot(x, yy + 1, c);
  }
}
static void stkCoin(float cx, float cy, int turn, bool spark) {   // seven LEDs high, turning
  static const float R[6] = {3.4f, 2.6f, 1.3f, 0.4f, 1.3f, 2.6f}; const float r = R[turn % 6], in = std::max(0.2f, r - 0.9f); const int X = lroundf(cx), Y = lroundf(cy);
  for (int p = 0; p < 2; p++) for (int j = -4; j <= 4; j++) for (int i = -5; i <= 5; i++) {
    const float a = i / (r + (p ? 0.3f : 1.3f)), b = j / (p ? 3.3f : 4.3f); if (a * a + b * b > 1) continue;
    stkDot(X + i, Y + j, !p ? 0 : (i / in) * (i / in) + (j / 2.4f) * (j / 2.4f) > 1 ? (i + j < 0 ? 0xFFF5AA : 0xDC8C0A) : i == 0 && abs(j) < 2 ? 0xA05A00 : i + j < 0 ? 0xFFD73C : 0xFFB914);
  }
  if (spark) for (int k = -1; k <= 1; k++) { stkDot(X - 2 + k, Y - 2, 0xFFFFFF); stkDot(X - 2, Y - 2 + k, 0xFFFFFF); }
}
static void stkCoins(const StkQ &q, StkScene &o) {
  const int n = o.n, hx = 62, bx = hx + 22, top = 45 + 3 * o.tall + lroundf(22 * (1 - budSpring(n * 0.06f)));   // the heap comes up from below
  stkGround(q, o, 61, 12);
  for (int x = 0; x < W; x++) for (int y = o.g[x] + 1; y < H; y++) stkDot(x, y, mix(mix(o.up[x] ? 0x0F8246 : 0x8C1E32, o.row[y], 0.15f), 0x001E14, std::min(1.f, (y - o.g[x]) / 13.f)));
  stkGlow(o, 1, false);
  for (int i = 0; i < 7; i++) {                    // coins fly up from behind the heap
    const int t = (n + i * 17) % 46; if (n < i * 4 + 8) continue;
    const float u = t / 46.f, X = hx + 32 + (i * 2 % 7 - 3) / 3.f * (14 + 18 * u), Y = top + 8 - 100 * u * (1 - u) * (0.72f + 0.1f * (i % 3)) + 10 * u; if (Y > SKY0 + 2) stkCoin(X, Y, n / 3 + i, (n / 5 + i) % 7 == 0);
  }
  const float j = fabsf(sinf(n * 0.17f)); const int y = std::max(25, top - 18 - (int)lroundf((o.tall ? 1 : 3) * j)), w = lroundf(2 * sinf(n * 0.34f));
  o.s.clothes = HC_SHADES;
  if (y < 47) { stkBuddy(o, bx, y, BS_WALK_EYES_HAPPY, BS_WALK_GRIN, false, j > 0.5f); stkArm(bx + 2, y + 11, bx - 4, y + 5 + w); stkArm(bx + 17, y + 11, bx + 23, y + 5 - w); }
  stkPic(STK_HEAP, hx, top, false);
  for (int i = 0; i < 3; i++) {                    // it glitters
    const int k = (n + i * 9) % 27, h = stkHash(n / 27 + i * 31); if (k > 6) continue;
    const int X = hx + 12 + h % 40, Y = top + 7 + h / 40 % 10, r = k < 4 ? k / 2 + 1 : (7 - k) / 2 + 1; for (int z = -r; z <= r; z++) { stkDot(X + z, Y, 0xFFFFFF); stkDot(X, Y + z, 0xFFFFFF); }
  }
}
static void stkRocket(const StkQ &q, StkScene &o) {
  const int n = o.n; stkGround(q, o, 62, 7); stkFireworks(o);
  const float e = 1 - budClamp(n / 34.f); const int rx = lroundf(68 - 110 * e * e), ry = lroundf(33 + 3 * o.tall + 26 * e * e + 1.4f * sinf(n * 0.16f)), bx = rx + 9, by = ry - 7;
  const float tx = rx + 2.5f, ty = ry + 20, L = 11 + stkHash(n / 2) % 5;   // the nozzle, the flame's length
  for (int i = 7; i >= 0; i--) { const float k = i + (n & 3) / 4.f; stkPuff(tx - 11 - k * 5.5f, std::min(57.f, ty + 4 + k * 0.5f) + stkHash(i) % 3, 4.4f - k * 0.3f, mix(0xFFFFFF, 0xA078DC, k / 9), mix(0x8C78C8, 0x320F78, k / 9)); }
  for (int x = 0; x < W; x++) for (int y = o.g[x] + 1; y < H; y++) stkDot(x, y, mix(o.up[x] ? 0x0A7846 : 0x8C1E50, 0x0A0A32, std::min(1.f, (y - o.g[x]) / 9.f)));
  for (int i = 0; i < L; i++) {
    const float w = 3.4f * (1 - i / L) + 0.3f;
    for (float j = -w; j <= w; j += 0.5f) stkDot(lroundf(tx - i * 0.94f + j * 0.34f), lroundf(ty + i * 0.34f + j * 0.94f), fabsf(j) > w - 0.9f ? (i > L * 0.6f ? 0xE6280A : 0xFF7800) : i < L * 0.4f ? 0xFFFFDC : i < L * 0.7f ? 0xFFDC3C : 0xFF960A);
  }
  stkGlow(o, 1, !q.closed);
  o.s.clothes = HC_SHADES; stkBuddy(o, bx, by, BS_WALK_EYES_HAPPY, BS_WALK_GRIN, false, false);
  stkPic(STK_ROCKET, rx, ry, false);
  stkArm(bx + 17, by + 12, bx + 21, by + 15); stkArm(bx + 2, by + 11, bx - 4, by + 5 + lroundf(2 * sinf(n * 0.3f)));
}
static void stkTennis(const StkQ &q, StkScene &o) {
  const int n = o.n, far = 50, lx = 20, rx = 100, F = 61, T = 24, j = n % T, X0 = lx + 27, X1 = rx - 7; const bool back = n / T & 1; const float u = j / (float)T;
  stkGround(q, o, 48, 7); stkGlow(o, 0.55f, false);
  for (int y = far; y < H; y++) {                  // the court, seen from the side and a little from above
    const float v = (y - far) / 13.f, l = 12 - 16 * v, r = W - 1 - l, sv = l + 24 - 2 * v, sw = W - 1 - sv; const uint32_t in = mix(0x1E6ED2, 0x0F3C96, v), out = y == far ? 0x1C7040 : mix(0x28A05A, 0x0F5A32, v);
    for (int x = 0; x < W; x++) {
      const bool c = x >= l && x <= r && y > far;
      px(x, y, !c ? out : x < l + 1.5f || x > r - 1.5f || y == far + 1 ? 0xF0F5FF : fabsf(x - sv) < 0.7f || fabsf(x - sw) < 0.7f || (y == far + 6 && x > sv && x < sw) ? 0xC8DCFF : in);
    }
  }
  for (int k = 0; k <= 12; k++) { const int x = 67 + k / 2, b = far + 1 + k; for (int y = b - 12; y <= b; y++) stkDot(x, y, y < b - 10 ? 0xFFFFFF : (x + y + k) & 1 ? 0xA0AAC8 : 0x1E2846); }   // the net and its posts
  for (int e = 0; e < 2; e++) for (int y = e ? far : far - 13; y <= (e ? 63 : far + 1); y++) for (int i = -1; i <= 1; i++) stkDot((e ? 74 : 66) + i, y, i ? 0 : 0xC8D2E6);
  auto at = [&](float w, int &X, int &Y) { X = lroundf(back ? X1 + (X0 - X1) * w : X0 + (X1 - X0) * w); Y = lroundf(46 - 60 * w * (1 - w)); };
  int X, Y;
  for (int i = 1; i < 7; i++) { const float w = u - i * 0.035f; if (w > 0) { at(w, X, Y); stkMix(X, Y, 0xDCFF50, 0.7f - i * 0.1f); } }
  for (int p = 0; p < 2; p++) {                    // p: 0 = left, 1 = right
    const bool hits = back == (p == 1) && j < 7, ready = back != (p == 1) && j > T - 8; const int hop = hits ? lroundf(4 * sinf(j * 0.45f)) : 0, x = p ? rx : lx, y = F - 21 - hop;
    o.s.clothes = p ? HC_BAND : 0;
    stkBuddy(o, x, y, n % 70 < 4 ? BS_WALK_EYES_BLINK : p ? BS_WALK_EYES : BS_WALK_EYES_RIGHT, hits ? BS_WALK_OH : BS_WALK_GRIN, false, hop > 1);
    const int ry = y + (hits ? -5 : ready ? 5 : 1), rr = p ? x - 11 + 2 * ready : x + 18 - 2 * ready;
    stkPic(STK_RACKET, rr, ry, p); stkArm(p ? x + 2 : x + 17, y + 13, rr + 6, ry + 15);
  }
  at(u, X, Y);
  for (int a = -3; a <= 3; a++) for (int b = -3; b <= 3; b++) if (const int d = a * a + b * b; d <= 11) stkDot(X + a, Y + b, d > 6 ? 0 : a + b < -1 ? 0xFAFFB4 : a + b > 1 ? 0x96C800 : 0xD7FF28);
}
static int stkCoaster(const StkQ &q, StkScene &o) {   // returns the first column of the car
  const int n = o.n, endX = o.endX; stkGround(q, o, 60, o.tall ? 9 : 12);
  for (int x = 0; x <= std::min(W - 1, endX + 2); x++) {
    const int g = o.g[x], p = x ? o.g[x - 1] : g, m = x % 10; const uint32_t c = o.up[x] ? 0x46FF82 : 0xFF5A5F;
    for (int y = g + 4; y < H; y++) if (m < 2) stkDot(x, y, m ? 0x6E5A82 : 0xD2C8E6); else if ((y * 2 + x) % 20 == 0 || (y * 2 - x + 200) % 20 == 0) stkDot(x, y, 0x785A8C);   // its posts and beams
    if (x % 4 == 0) { stkDot(x, g + 1, 0xFFD2A0); stkDot(x, g + 2, 0xC88C50); }
    for (int y = std::min(g, p); y <= std::max(g, p); y++) { stkDot(x, y + 3, 0xA01432); stkDot(x, y, c); }   // two rails
    stkMix(x, g - 1, c, 0.25f);
  }
  const float u = 1 - budClamp(n / 52.f); const int to = std::max(0, endX - 31), cx = lroundf(-36 + (to + 36) * (1 - u * u)), bob = u <= 0 ? n / 6 & 1 : n & 1;
  const int y1 = o.g[constrain(cx + 7, 0, W - 1)], y2 = o.g[constrain(cx + 25, 0, W - 1)], sl = y2 - y1, rail = std::min(y1, y2) + abs(sl) / 2, cy = rail - 21 - (abs(sl) > 2), bx = cx + 6, by = cy - 6 - bob, w = lroundf(2 * sinf(n * 0.5f));
  const bool go = u > 0.02f;
  stkBuddy(o, bx, by, !go && n % 50 < 4 ? BS_WALK_EYES_BLINK : BS_WALK_EYES, go ? BS_WALK_OH : BS_WALK_WAVY, false, false);
  if (go) {
    stkArm(bx + 2, by + 11, bx - 4, by + 3 + w); stkArm(bx + 17, by + 11, bx + 23, by + 3 - w);
    for (int i = 0; i < 5; i++) for (int k = 0; k < 7; k++) stkMix(cx - 4 - (n * 3 + i * 7) % 12 - k, cy + 2 + i * 4, 0xFFFFFF, 0.4f - k * 0.05f);   // the wind of it
  }
  stkPic(sl > 2 ? STK_CAR_DOWN : sl < -2 ? STK_CAR_UP : STK_CAR, cx, cy, false);
  if (!go) { stkArm(bx + 2, by + 14, bx - 1, by + 14); stkArm(bx + 17, by + 14, bx + 20, by + 14); }   // it holds on to the car
  else for (int i = 0; i < 10; i++) { const int d = (n * 2 + i * 5) % 18; stkDot(cx + 3 - d, rail - 1 - (int)(d * (0.2f + i * 0.08f) * (1 - d / 24.f)), i & 1 ? 0xFFF08C : 0xFF8C14); }   // sparks
  return cx;
}
static int stkBear(const StkQ &q, StkScene &o) {   // returns the bear's first column
  const int n = o.n; stkGround(q, o, 61, 10);
  for (int x = 0; x < W; x++) for (int y = o.g[x]; y < H; y++) { const int d = y - o.g[x]; stkDot(x, y, !d ? 0xE66432 : mix(mix(0xA03C1E, 0x6E1E14, stkHash((x + y * 3) / 5 * 3 + y / 4 * 17) % 100 / 100.f), 0x280508, std::min(1.f, d / 17.f))); }   // rock
  stkGlow(o, 1, !q.closed);
  const float in = budSmooth(n / 36.f); const int bx = lroundf(-20 + 117 * in), rx = lroundf(-60 + 111 * in) + (int)lroundf(3 * sinf(n * 0.07f)), st = n / 4 & 1;
  auto G = [&](int a, int b) { int m = 63; for (int x = std::max(0, a); x <= b && x < W; x++) m = std::min<int>(m, o.g[x]); return m; };
  const int by = G(bx + 4, bx + 15) - 20 - (n / 2 % 4 == 1) * 2, ry = G(rx + 6, rx + 26) - 23 - st;
  for (int i = 0; i < 4; i++) { const int k = (n + i * 5) % 20; stkPuff(rx + 2 - k * 0.9f, G(rx, rx + 4) - 1 - k * 0.3f, 2.6f - k * 0.1f, 0xE6A078, 0x8C4628); }   // dust
  for (int i = 0; i < 3; i++) for (int k = 0; k < 6; k++) stkMix(bx - 5 - (n * 2 + i * 5) % 7 - k, by + 5 + i * 4, 0xFFFFFF, 0.45f - k * 0.07f);
  stkPic(st ? STK_BEAR1 : STK_BEAR0, rx, ry, false);
  stkBuddy(o, bx, by, BS_WALK_EYES, BS_WALK_OH, true, false);
  stkArm(bx + 2, by + 11, bx - 3, by + 6 + st * 3); stkArm(bx + 17, by + 11, bx + 22, by + 9 - st * 3);
  for (int i = 0; i < 3; i++) { const int k = (n + i * 7) % 20; if (k < 12) { const int X = bx + 2 - k / 2 - i * 2, Y = by - 1 - k / 3 + i * 3; stkDot(X, Y, 0xB4F0FF); stkDot(X, Y + 1, 0x50B4FF); } }   // it sweats
  return rx;
}
static void stkNight(const StkQ &q, StkScene &o) {   // the market sleeps: stars, the moon, the buddy in its bed
  const int n = o.n, X = 76, Y = 36; stkGround(q, o, 60, 9);
  for (int i = 0; i < 26; i++) {
    const int x = 34 + stkHash(i + 7) % 94, y = SKY0 + 1 + stkHash(i + 90) % 24; const float a = 0.25f + 0.55f * sin8(n * 3 + i * 47) / 255.f; if (x >= 84 && y <= 30) continue;
    stkMix(x, y, 0xDCE6FF, a); if (i % 6 == 0) for (int k = -1; k <= 1; k += 2) { stkMix(x + k, y, 0xA0B4FF, a * 0.5f); stkMix(x, y + k, 0xA0B4FF, a * 0.5f); }
  }
  for (int y = -6; y <= 6; y++) for (int x = -6; x <= 6; x++) if (x * x + y * y <= 38 && (x + 3.4f) * (x + 3.4f) + (y + 1.6f) * (y + 1.6f) > 27) stkDot(54 + x, 38 + y, x + y > 5 ? 0xFFD264 : x * x + y * y > 30 ? 0xFFE696 : 0xFFF5C8);
  for (int x = 0; x < W; x++) for (int y = o.g[x] + 1; y < H; y++) stkDot(x, y, mix(o.up[x] ? 0x0A4628 : 0x461020, 0x00050A, std::min(1.f, (y - o.g[x]) / 10.f)));
  stkGlow(o, 0.5f, false);
  if (!stkWalks()) return;
  stkPic(STK_BED, X + 2, Y - 2, false);
  o.s.sleep = true; hlAwake = 0.9f; stkBuddy(o, X + 15, Y - 5, BS_WALK_EYES_BLINK, n % 50 < 25 ? BS_WALK_SMILE : BS_WALK_OH, false, false); hlAwake = 0.6f;
  stkPic(STK_QUILT, X, 49, false);
}
static void stkAlone(const StkQ &q, StkScene &o, int kind) {   // nobody there: the line has the room
  stkGround(q, o, 61, kind == SS_FLAT ? 12 : 24);
  if (kind == SS_GREAT) stkFireworks(o);
  for (int x = 0; x <= o.endX; x++) for (int y = o.g[x] + 1; y < H; y++) stkMix(x, y, o.up[x] ? STK_UP : STK_DOWN, 0.5f * (1 - (y - o.g[x]) / 40.f));
  stkGlow(o, 1, !q.closed);
}
static void stkEdged(const String &t, int x, int y, uint32_t c) {   // small text over the scene
  for (int i = 0; i < 9; i++) if (i != 4) hlLine(t, x + i % 3 - 1, y + i / 3 - 1, 0);
  hlLine(t, x, y, c);
}
static void stkPrice(const ShowItem &it, const String &p, uint32_t n) {   // its digits roll in, the last one stops last
  const int y = textBaseline(curFont, 11, 17), len = p.length();
  if (!pjf) { drawText(p, 1, y, it, millis()); return; }
  String s = p; int8_t up[24] = {}; const bool roll = (int)n <= 8 + len * 3 && len <= 24;
  if (roll) for (int i = 0; i < len; i++) { const int left = 8 + i * 3 - (int)n; if (left > 0 && isdigit((uint8_t)p[i])) s[i] = '0' + (p[i] - '0' + left) % 10; up[i] = std::max(0, std::min(3, left / 3)); }
  if (!stkPlainText()) { stkSolid(s, 1, y, curFont == 10 ? 2 : 1, stkInkOf(it.fg), it.rainbow, roll ? up : nullptr); return; }
  if (!roll) { drawText(p, 1, y, it, millis()); return; }
  for (int i = 0; i < len; i++) drawText(String(s[i]), 1 + (i ? textWidth(p.substring(0, i)) : 0), y - up[i], it, millis());
}
static void stkOne(const ShowItem &it, const StkQ &q, uint32_t n) {
  const int kind = stkKind(q); const bool night = stkOld(q);
  StkScene o; memset(o.row, 0, sizeof(o.row)); o.n = n; o.endX = constrain(127 * q.part / 100, 14, 127); o.s.day = true; o.s.outfit = budOutfit(); o.tall = bpMem || o.s.outfit >= 0;
  if (it.effect == 0) stkBack(q, o, kind, night);
  int at = W;                                      // the first column somebody is in
  if (night) stkNight(q, o); else if (!stkWalks()) stkAlone(q, o, kind);
  else if (kind == SS_FLAT) stkTennis(q, o); else if (kind == SS_GREAT) stkRocket(q, o); else if (kind == SS_DOWN) at = stkCoaster(q, o);
  else if (kind == SS_BEAR) at = stkBear(q, o); else if (q.p < 1) stkGolf(q, o); else stkCoins(q, o);
  label(q.name, 1, 0, th().acc);
  { const String t = stkAsOf(q, W - 6 - labelW(q.name), hlLineW); FineMask fm; hlLine(t, W - 1 - hlLineW(t), 1, th().dim); }
  setFont(9); const int pw = textWidth(q.pct);
  stkPctText(q.pct, W - 2 - pw + lroundf(50 * (1 - budSpring(n * 0.045f))), q.up);
  if (at > hlLineW(q.chg) + 4 || at < -34) { FineMask fm; stkEdged(q.chg, 2, 32, mix(stkColor(q), 0xFFFFFF, 0.4f)); }   // the change (not over somebody coming in)
  setFont(isPJ(it.font) ? 10 : 2);
  if (textWidth(q.price) > W - 7 - pw) setFont(9);
  stkPrice(it, q.price, n);
}

// ---------- The week and the year ----------
static String stkPct(float f) { char b[12]; snprintf(b, sizeof(b), fabsf(f) < 99.95f ? "%+.1f%%" : "%+.0f%%", f); return b; }
static String stkToday(const StkQ &q) {            // what the day's change is called: an earlier day has its name
  if (!stkOld(q)) return "TODAY";
  struct tm lt; const int d = stkDays(q, lt); return d > 6 ? "DAY" : WX_DOW[lt.tm_wday];
}
// Three rows: the day, the week, the year. The buddy cheers for a gain, a bear stands by a loss.
static void stkCard(const ShowItem &it, const StkQ &q, uint32_t n) {
  const float v[3] = {q.p, q.wk, q.yt}; const String name[3] = {stkToday(q), "WEEK", "YEAR"};
  const int pw = hlLineW(q.price); const String nm = labelW(q.name) + pw + 44 > W ? stkShort(q.name) : q.name; const int nw = labelW(nm);
  label(nm, 1, 0, th().acc);
  { FineMask fm; hlLine(q.price, nw + 7, 1, it.fg); const String t = stkAsOf(q, W - 14 - nw - pw, hlLineW); hlLine(t, W - 1 - hlLineW(t), 1, th().dim); }
  stkTop = 0;
  for (int k = 0; k < 3; k++) {
    const int y = 11 + k * 18, bh = 17, X = lroundf((1 - budSpring(((int)n - 3 - k * 7) * 0.05f)) * W);
    const bool down = k ? v[k] < 0 : !q.up; const uint32_t c = down ? 0xE6283C : 0x1EC85A;
    for (int x = std::max(0, X); x < W; x++) for (int r = 0; r < bh; r++) {
      const int z = (down ? r : bh - r) + abs(x % 24 - 12) / 2 + 60 + (int)n / 3;   // arrows run up or down in it
      px(x, y + r, mix(0, r ? c : mix(c, 0xFFFFFF, 0.25f), r == 0 ? 0.55f : r == bh - 1 ? 0.1f : (0.10f + 0.22f * std::max(0.f, (x - 16) / 112.f)) * (z % 12 < 4 ? 1.5f : 1) * (1.25f - r * 0.035f)));
    }
    for (int r = 0; r < bh; r++) for (int j = 0; j < 3; j++) px(X + j, y + r, j == 0 ? mix(c, 0xFFFFFF, 0.5f) : j == 1 ? c : mix(c, 0, 0.5f));
    label(name[k], X + 7, y + 5, 0); label(name[k], X + 6, y + 4, 0xFFFFFF);
    const String s = k ? stkPct(v[k]) : q.pct; setFont(9); const int sw = textWidth(s); stkPctText(s, X + W - 3 - sw, !down, y + 3);
    const int bx = X + 49; if (bx > W - 12 || sw > W - 66) continue;
    if (!stkWalks()) for (int r = 0; r < 5; r++) for (int i = -r; i <= r; i++) px(bx + 5 + i, down ? y + 10 - r : y + 6 + r, c);
    else if (down) stkPic((n + k * 5) / 8 & 1 ? STK_CUB1 : STK_CUB0, bx, y + bh - 13, false);
    else stkMini(bx, y + bh - 13 - (int)(2.6f * fabsf(sinf((n + k * 9) * 0.2f))), n, false);
  }
  stkTop = SKY0;
}
// The camera pulls back: today's line shrinks into the week's, that into the year's, the percent counts along.
static int stkYearDays(const StkQ &q) { struct tm lt; localtime_r(&q.at, &lt); return lt.tm_yday * 5 / 7 + 1; }   // trading days since New Year
static bool stkCanZoom(const StkQ &q) { return q.more && q.at && q.n > 1 && q.nw > 2 && q.ny > 2 && stkYearDays(q) > 7; }
static float stkAgo(const StkQ &q, float t, float days) {   // the price t trading days ago: how many % of today's it is away from it
  const int s = t <= 1 ? 0 : t <= 5 ? 1 : 2, n = s == 0 ? q.n : s == 1 ? q.nw : q.ny; const uint8_t *v = s == 0 ? q.v : s == 1 ? q.wv : q.yv;
  const float f = (1 - budClamp(t / (s == 0 ? 1 : s == 1 ? 5 : days))) * (n - 1); const int i = std::min(n - 2, (int)f);
  return (v[i] + (v[i + 1] - v[i]) * (f - i) - v[n - 1]) * q.span[s] / 63;
}
static void stkZoom(const ShowItem &it, const StkQ &q, uint32_t n) {
  const int STAY = 34, MOVE = 24, endX = 104, top = 35, low = 61; const float days = stkYearDays(q);
  const float z1 = budSmooth(((int)n - STAY) / (float)MOVE), z2 = budSmooth(((int)n - STAY * 2 - MOVE) / (float)MOVE), win = expf(z1 * logf(5) + z2 * logf(days / 5));   // win: how many days are in view
  const int part = z2 >= 0.5f ? 2 : z1 >= 0.5f ? 1 : 0; const bool still = (z1 <= 0 || z1 >= 1) && (z2 <= 0 || z2 >= 1);
  float v[W]; const float base = stkAgo(q, win, days); float lo = base, hi = base;
  for (int x = 0; x <= endX; x++) { v[x] = stkAgo(q, win * (endX - x) / endX, days); lo = std::min(lo, v[x]); hi = std::max(hi, v[x]); }
  if (hi - lo < 0.01f) hi = lo + 0.01f;
  const float pc = !still ? 100 / (1 + std::max(-99.f, base) / 100) - 100 : part == 2 ? q.yt : part ? q.wk : q.p;
  const bool down = still && !part ? !q.up : pc < 0;
  if (it.effect == 0) for (int y = SKY0; y < H; y++) { const uint32_t b = mix(0, down ? 0x8C1432 : 0x006E46, (y - SKY0) / 40.f); for (int x = 0; x < W; x++) px(x, y, b); }
  for (int set = 0; set < 2; set++) {              // a line for every day, then one for every month: they close up
    const float a = set ? z2 : z1 * (1 - z2), step = set ? 21 : 1; if (a <= 0) continue;
    for (float t = step; t <= win && t < step * 13; t += step) for (int y = SKY0 + 2; y < H; y += 2) px(endX - lroundf(t / win * endX), y, mix(0x0A1E28, 0xA0C8E6, 0.55f * a));
  }
  auto Y = [&](float f) { return low - (int)lroundf((f - lo) / (hi - lo) * (low - top)); };
  const int start = Y(base); int was = Y(v[0]);
  for (int x = 0; x <= endX; x++) {
    const int g = Y(v[x]); const uint32_t k = v[x] >= base ? STK_UP : STK_DOWN;
    for (int y = std::max(g, was) + 1; y < H; y++) px(x, y, mix(0, k, 0.62f * (1 - (y - g) / 40.f)));
    for (int y = std::min(g, was); y <= std::max(g, was); y++) px(x, y, mix(k, 0xFFFFFF, 0.3f));
    if (x % 5 < 2) px(x, start, 0xDCE6FF);
    was = g;
  }
  if (!stkWalks()) { for (int k = -1; k <= 1; k++) { px(endX + k, was, 0xFFFFFF); px(endX, was + k, 0xFFFFFF); } }
  else if (z1 < 0.9f) {
    HlIn s; s.outfit = budOutfit(); s.day = true; hl.n = n; hl.walk = false;
    hlBuddy(s, endX - 10, std::max(27, std::min(was, 58) - 21 - (int)(down ? 0 : 2 * fabsf(sinf(n * 0.17f)))), down ? BS_WALK_EYES : BS_WALK_EYES_HAPPY, down ? BS_WALK_WAVY : BS_WALK_GRIN, false, false);
  } else if (down) stkPic(n / 8 & 1 ? STK_CUB1 : STK_CUB0, endX - 5, constrain(was - 12, 28, 52), false); else stkMini(endX - 5, constrain(was - 12, 28, 52), n, false);
  label(q.name, 1, 0, th().acc);
  { FineMask fm; const String t = stkAsOf(q, W - 6 - labelW(q.name), hlLineW); hlLine(t, W - 1 - hlLineW(t), 1, th().dim); }
  { FineMask fm; stkEdged(part == 2 ? "THIS YEAR" : part ? "THIS WEEK" : stkToday(q), 2, 33, 0xFFFFFF); }
  setFont(9); const String s = still && !part ? q.pct : stkPct(pc); stkPctText(s, W - 2 - textWidth(s), !down);
  setFont(isPJ(it.font) ? 10 : 2); if (textWidth(q.price) > W - 56) setFont(9);
  stkPrice(it, q.price, n);
}

// ---------- The item ----------
uint32_t stkMs = 0, stkSteps = 0; uint16_t stkWorst = 0;
static void stkPlay(const ShowItem &it, const std::vector<StkQ> &q, bool board, bool each) {
  SmallView sv;
  pjLabels = isPJ(it.font);
  effectInit(it); FxGuard fxg;
  const int N = q.size();
  if (N < 2 || smOn()) { board = false; each = true; }
  const int pages = board ? (N + STK_ROWS - 1) / STK_ROWS : 0;
  // What plays: the pages of the board, then each one's scene and its week and year. An item with a time of its own that is too
  // short for them goes without.
  struct Step { char kind; int i; };
  std::vector<Step> steps;
  for (int more = each && !smOn(); ; more = 0) {
    steps.clear();
    for (int k = 0; k < pages; k++) steps.push_back({'b', k});
    if (each) for (int k = 0; k < N; k++) { steps.push_back({'s', k}); if (more && q[k].more) steps.push_back({!k && stkCanZoom(q[0]) ? 'z' : 'c', k}); }
    if (!more || !it.sec || it.sec * 1000UL / steps.size() >= 3000) break;
  }
  const int all = steps.size(); uint32_t frame = 0; const uint32_t own = it.sec ? std::max<uint32_t>(3000, it.sec * 1000UL / all) : 0;
  if (own && own < STK_ZOOM) for (auto &s : steps) if (s.kind == 'z') s.kind = 'c';
  const uint8_t bud = smOn() && smTall() ? budPick(false) : 0;   // two P5: the buddy looks in, once over the first ones
  const uint32_t first = millis();
  shownValid = false; stkMs = stkSteps = stkWorst = 0;
  for (int k = 0; k < all; k++) {
    const uint32_t start = millis(), per = own ? own : steps[k].kind == 'b' ? STK_BOARD : steps[k].kind == 'c' ? STK_CARD : steps[k].kind == 'z' ? STK_ZOOM : STK_EACH; const int i = steps[k].i;
    for (uint32_t n = 0; millis() - start < per || (k == all - 1 && wxHold(millis() - start - per)); n++) {
      const uint32_t t0 = millis();
      paintBackground(it, frame++);
      if (smOn()) { smStock(it, q[i], t0 - start, per); if (smTall()) budDraw(bud, t0 - first); }
      else if (steps[k].kind == 'b') { const int from = i * N / pages; stkBoard(it, q, from, (i + 1) * N / pages - from, n); }
      else if (steps[k].kind == 'c') stkCard(it, q[i], n);
      else if (steps[k].kind == 'z') stkZoom(it, q[i], n);
      else stkOne(it, q[i], n);
      pushCanvas();
      const uint32_t took = millis() - t0; stkMs += took; stkSteps++; stkWorst = std::max<uint32_t>(stkWorst, took);
      if (waitFrame(t0, 40)) return;
    }
  }
}
// it.extra = symbols separated by commas (Yahoo style: ^GSPC, AAPL, BTC-USD).
static void playStocks(const ShowItem &it) {
  std::vector<StkQ> q;
  {
    SmallView sv;
    // Normally fetched while an earlier item played. None yet, or old ones: a moving "getting stocks" until they are in.
    if (!marketFresh() && marketDue() && !wxGetMarket(it)) return;
  }
  const String &body = marketText();
  { size_t n = 1; for (size_t i = 0; i < it.extra.length(); i++) n += it.extra[i] == ','; q.reserve(n); }   // ~260 B each; growing step by step would take up to twice that
  for (int a = 0; a < (int)it.extra.length();) {
    int e = it.extra.indexOf(',', a); if (e < 0) e = it.extra.length();
    String sym = it.extra.substring(a, e); sym.trim(); a = e + 1;
    if (sym.isEmpty()) continue;
    sym += "\t";
    int at = body.startsWith(sym) ? 0 : body.indexOf("\n" + sym); if (at < 0) { StkQ s; sym.trim(); if (liveOnly(sym, s)) q.push_back(s); continue; }
    if (at) at++;
    int end = body.indexOf('\n', at); if (end < 0) end = body.length();
    StkQ s; if (stkRead(body.substring(at, end), s)) { sym.trim(); liveApply(sym, s); q.push_back(s); }
  }
  if (!q.empty()) stkPlay(it, q, it.look != SV_EACH, it.look != SV_BOARD);
}
// ---------- Trying it out ----------
static uint8_t stkDemo = 0;
static void stkDemoAsk(int k) { stkDemo = k; buttonAction = BTN_NEXT; }   // ends what is on now
bool stkDemoPlay() {                               // loop(): true = it played one
  if (!stkDemo) return false;
  const int k = stkDemo; stkDemo = 0;
  if (!timeValid()) return false;
  static const char *const DAY[] = {
    "S\tNVIDIA\t187.42\t4.61\t2.52\t\t%ld\to\t72\t6448:=<@DCGFKNMQTSWZ]\\_bbefhkjlnmo",
    "S\tS&P 500\t6910\t38\t0.55\t\t%ld\to\t100\tB?=;<AGKNMKPTVUSRVY\\_^\\]`cbdfhgjkmno",
    "S\tAPPLE\t271.86\t-2.12\t-0.77\t\t%ld\to\t100\thklnomligecdb_\\^[XYVTRSPLJKHECB@A>=<",
    "S\tTESLA\t402.10\t-14.76\t-3.54\t\t%ld\to\t84\tolmjgeca^_]ZWXUROPMJHIFCA@=>;9853120",
    "S\tDOW\t48710\t-20\t-0.04\t\t%ld\tc\t100\tVXZ]`cfiklonlifdba^\\[YXVUTRQPONMLJEA",
    "S\tNASDAQ\t23593\t307\t1.32\t\t%ld\to\t100\t@A><=@CBEGFHKJLONQSRTVXWY[Z\\^]_abdcegfh"};
  static const char *const WEEK = "\t-2.84\t17.70\t\t\t", *const BACK = "\t1.42\t17.51\t547041061035253688:=DGKPPX]ccio\tJCA;991420124359<BEMNU[Za[_`d_eceehfhjmgnnmoo\t0.7,2.1,24";
  std::vector<StkQ> q;
  const int one = k == 116 ? 4 : k == 117 ? 5 : k == 118 ? 3 : k == 119 ? 1 : k - 111;   // 115 and 116: the same one, from an earlier day and from today
  for (int i = k == 110 ? 0 : one; i <= (k == 110 ? 4 : one); i++) {
    char l[320]; snprintf(l, sizeof(l), DAY[i], (long)(time(nullptr) - 300 - (k == 115 ? 2 * 86400L : 0)));
    if (k >= 118) strlcat(l, k == 118 ? WEEK : BACK, sizeof(l));
    StkQ s; if (stkRead(l, s)) { s.closed = k == 115; q.push_back(s); }
  }
  ShowItem it; it.type = 's'; it.fg = th().main; it.font = 11; it.sec = k >= 118 ? 0 : 7;
  stkPlay(it, q, k == 110, k != 110);
  return true;
}
