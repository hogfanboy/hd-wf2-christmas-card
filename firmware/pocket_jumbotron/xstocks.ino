// ---------- Stocks: all of them on one screen, then each one with the buddy walking its day ----------
// A stocks item plays (128x64 picture):
//   the board   up to five on a screen, as a race: a green bar grows to the right with a gain, a red one to the left with a
//               loss, all on one scale; the small buddy pushes the best one, a bear pulls the worst (2 or 3 of them: the price too)
//   each one    name, price (its digits roll in), change, and today's prices as the ground of a scene that goes with the day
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
    if (walk) swArt(SW_EYES, x, by + 2); else swArt(SW_HAPPY, x + 1, by + 2);   // it looks at the bar it pushes
    swArt(SW_GRIN, x + (walk ? 2 : 3), by + 6);
  }
  swAll = false;
}
// The board is a race: a green bar grows to the right with every gain, a red one to the left with every loss, all on one
// scale. The small buddy pushes the best one's, a bear pulls the worst one's.
static uint32_t stkInk(char c) {
  switch (c) {
    case 'b': return 0xB4642D; case 'd': return 0x78371E; case 't': return 0xF0BE8C; case 'k': return 0x140A05; case 'w': return 0xFFFFFF; case 'r': return 0xE61E32;   // the bear
    case 'c': return 0x28A0FF; case 'C': return 0x1450C8; case 'a': return 0xAAB4C8; case 'n': return 0xC87832; case 'N': return 0x7D411E;                    // the car, the bed; the rest: wpColor
  }
  return wpColor(c);
}
// A picture of ours, one letter per LED, with a black edge like the buddy's.
static void stkArt(const char *art, int w, int x, int y, bool flip = false) {
  wwWhole = true; wwLean = 0;
  for (wwPass = 0; wwPass < 2; wwPass++) for (int i = 0; art[i]; i++) if (art[i] != '.') wwPut(x + (flip ? w - 1 - i % w : i % w), y + i / w, stkInk(art[i]), true, 1);
  wwWhole = false;
}
static void stkCub(int x, int foot, bool step) {   // the small bear
  stkArt("bb.....bb.." "bbbbbbbbb.." "bwkbbbwkb.." "bbbtttbbbbb" "bbttkttbbbb" ".bbtttbbbbb" "..bbbbbbbbb", 11, x, foot - 9);
  stkArt(step ? "..bb.bb..bb" "..kk.kk..kk" : "..bb..bb.bb" "..kk..kk.kk", 11, x, foot - 2);
}
static void stkBoard(const ShowItem &it, const std::vector<StkQ> &q, int from, int n, uint32_t f) {
  const StkQ *one = stkMain(q);
  label("STOCKS", 1, 0, th().acc);
  const bool two = n < 3, tall = n < 4;            // tall: room for the price under the name; two: and for bigger names
  const int rh = two ? 26 : tall ? 18 : n == 4 ? 13 : 11, y0 = 65 - n * rh, bh = two ? 22 : tall ? 16 : n == 4 ? 11 : 9;   // bh: a bar's height
  int nameW = 0, pctW = 0, best = -1, worst = -1; float most = 0.5f; bool late = false;
  for (int i = from; i < from + n; i++) {
    nameW = std::max(nameW, std::max(two ? labelW(q[i].name) : hlLineW(stkShort(q[i].name)), tall ? hlLineW(q[i].price) : 0));
    if (tall) setFont(9); else labelFont();
    pctW = std::max(pctW, textWidth(q[i].pct));
    most = std::max(most, fabsf(q[i].p)); late |= q[i].at && !stkSame(*one, q[i]);
    if (q[i].p > 0.05f && (best < 0 || q[i].p > q[best].p)) best = i;
    if (q[i].p < -0.05f && (worst < 0 || q[i].p < q[worst].p)) worst = i;
  }
  if (one) {                                       // the buddy's head reaches up into it from the first row: the short wording then
    const String t = stkAsOf(*one, best == from && bh < 12 && stkWalks() ? 40 : 80, hlLineW); FineMask fm; hlLine(t, W - 1 - hlLineW(t), 1, th().dim);
  }
  const int right = W - pctW - 4, room = std::max(4, right - nameW - (late ? 28 : 18));   // the bars end here; what one can grow by
  for (int i = from; i < from + n; i++) {
    const StkQ &s = q[i]; const int k = i - from, y = y0 + k * rh; const uint32_t c = stkColor(s);
    const float go = budSpring(((int)f - 4 - k * 3) * 0.028f); const int len = std::max(0, (int)lroundf((2 + (room - 2) * fabsf(s.p) / most) * go));
    const int a = s.up ? 0 : right - len, b = s.up ? nameW + 4 + len : right;
    for (int x = std::max(0, a); x < b; x++) {
      const float v = b > a + 1 ? (x - a) / (b - a - 1.f) : 1, e = s.up ? v : 1 - v;   // e: 1 at the end that moves
      for (int r = 0; r < bh; r++) {
        const int z = (s.up ? x - (int)f / 2 : x + (int)f / 2) + 1200 + (s.up ? 1 : -1) * abs(r - bh / 2);   // arrows run along it
        px(x, y + r, mix(0, c, (0.16f + 0.42f * e * e) * (z % 14 < 4 ? 1.5f : 1) * (r == bh - 1 ? 0.6f : 1)));
      }
    }
    if (b > a) for (int r = 0; r < bh; r++) for (int j = 0; j < 2; j++) px(s.up ? b - 1 - j : a + j, y + r, j ? c : mix(c, 0xFFFFFF, 0.55f));
    const uint32_t ink = it.rainbow ? hsv((f * 10 + i * 240) % 1536) : it.fg;
    if (two) label(s.name, 2, y + 2, ink); else { FineMask fm; hlLine(stkShort(s.name), 2, y + 1 + (n == 4), ink); }
    if (tall) { FineMask fm; hlLine(s.price, 2, y + 9 + two * 4, 0xDCE1F0); }
    const bool own = s.at && !stkSame(*one, s);
    if (own) {                                     // where the bar ends, on the free side
      const int full = (int)lroundf(2 + (room - 2) * fabsf(s.p) / most); const String t = stkOwn(s, 25); FineMask fm;
      hlLine(t, s.up ? nameW + 7 + full : right - full - 3 - hlLineW(t), y + bh / 2 - 3, th().dim);
    }
    if (tall) { setFont(9); printAt(s.pct, W - 1 - textWidth(s.pct), y + bh / 2 - 5 + pjf->cap, c); }
    else label(s.pct, W - 1 - labelW(s.pct), y + bh / 2 - 4 + !pjLabels, c);
    if (own || !hlOn()) continue;
    if (i == best) { const bool walk = go < 0.97f && f < 34 + k * 3u; stkMini(b + 1, y + bh - 12 - (walk ? 0 : (int)(2.4f * fabsf(sinf(f * 0.2f)))), f, walk); }
    if (i == worst) stkCub(a - 12, y + bh, f / 4 & 1 && go < 0.97f);
  }
}

// ---------- One of them ----------
// Every kind of day has its own scene around the line (stkKind). Nothing in it may look like the weather (Hog): no sun,
// clouds, rain, moon; behind it are the candles of a stock chart.
//   up       golf: the ball rolls up the line ahead of the buddy and into the hole; from +1 % it collects the coins on the
//            line and plants its flag
//   great    from +2 %: on a rocket among the stars, fireworks when it arrives
//   down     the line is a roller coaster
//   bear     from -2 %: a bear chases it down the line
//   flat     nobody wins: two of them play tennis, the line is on the court
//   An earlier day's price: the same in the dark, the buddy asleep (in the rocket, the car, else in its bed).
enum { SS_UP, SS_GREAT, SS_DOWN, SS_BEAR, SS_FLAT };
static int stkKind(const StkQ &q) { return fabsf(q.p) < 0.1f ? SS_FLAT : q.p >= 2 ? SS_GREAT : q.p <= -2 ? SS_BEAR : q.up ? SS_UP : SS_DOWN; }
static int stkHash(int i) { i = i * 7919 + 1301; return (i ^ i >> 7) & 1023; }
static void stkDisc(float cx, float cy, float r, uint32_t c, int below) {
  for (int y = std::max(below, (int)(cy - r)); y <= cy + r && y < H; y++) for (int x = std::max(0, (int)(cx - r)); x <= cx + r && x < W; x++)
    if ((x - cx) * (x - cx) + (y - cy) * (y - cy) < r * r) px(x, y, c);
}
static void stkBack(int kind, bool night, uint32_t n) {
  static const uint32_t BACK[5][3] = {{0x001414, 0x00322D, 0x005A46}, {0x0A0032, 0x280A78, 0x7814A0}, {0x190014, 0x3C0523, 0x640F28}, {0x190A00, 0x3C1400, 0x642300}, {0x050F1E, 0x0F1E37, 0x1E375A}};
  const uint32_t *s = BACK[kind]; const float dim = night ? 0.45f : 1;
  uint32_t row[H];
  for (int y = SKY0; y < H; y++) {
    const int g = (y - SKY0) / 3 * 3;              // in stripes of three rows
    row[y] = mix(0, g < 6 ? mix(0, s[0], (g + 2) / 8.f) : g < 18 ? mix(s[0], s[1], (g - 6) / 12.f) : mix(s[1], s[2], std::min(1.f, (g - 18) / 12.f)), dim);
    for (int x = 0; x < W; x++) px(x, y, row[y]);
  }
  if (kind == SS_GREAT) {                          // stars, they fly past the rocket
    for (int i = 0; i < 34; i++) {
      const int h = stkHash(i), v = 1 + h % 3, x = (h + 4096 - (int)(n * v * 0.8f) % 1024) % 160 - 10, y = SKY0 + 2 + stkHash(i + 50) % 32;
      for (int k = 0; k < v * 2; k++) px(x + k, y, mix(mix(0, 0xFFFFFF, (0.3f + v * 0.2f) * dim), 0, k * 0.16f));
    }
    return;
  }
  const int off = n / 6;                           // the candles of a chart, moving on slowly
  for (int x = 0; x < W; x++) {
    const int X = x + off, id = X / 10, m = X % 10, h = stkHash(id), mid = 42 + (kind == SS_UP ? 6 - x / 11 : kind == SS_FLAT ? 0 : x / 14 - 4) + h % 9 - 4, b = 3 + h / 16 % 5, wick = b + 2 + h / 128 % 4;
    if (m < 1 || m > 7) continue;
    const uint32_t c = kind == SS_UP ? (h % 4 ? STK_UP : STK_DOWN) : kind == SS_FLAT ? 0x82A0DC : h % 4 ? STK_DOWN : STK_UP;
    for (int y = std::max(SKY0 + 1, mid - (m == 4 ? wick : b)); y <= mid + (m == 4 ? wick : b) && y < H; y++) px(x, y, mix(row[y], c, (abs(y - mid) <= b ? 0.3f : 0.45f) * dim));
  }
}
// The day's line as the ground: green above the close before, red below it (the dotted line).
static void stkHill(const StkQ &q, int kind, bool night, uint8_t *ground, int &endX, uint32_t n) {
  const int tall = night || bpMem || budOutfit() >= 0 ? 4 : 0;   // ears, a hat, a nightcap: they stay below the percent
  const int last = std::max(14, 127 * q.part / 100), amp = kind == SS_FLAT ? (stkWalks() ? 5 : 12) : !stkWalks() ? 24 : last < 45 ? (kind == SS_GREAT ? 4 : 8) : kind == SS_GREAT ? 9 - tall : 14 - tall, low = 61, old = low - lroundf(q.prev * amp / 63.f);
  const float dim = night ? 0.5f : 1;
  endX = last;
  int was = -1;
  for (int x = 0; x < W; x++) {
    ground[x] = 63;
    if (x <= last && q.n > 1) {
      const float f = x * (q.n - 1.f) / last; const int i = std::min<int>(q.n - 2, f);
      const float v = q.v[i] + (q.v[i + 1] - q.v[i]) * (f - i);
      const int y = low - lroundf(v * amp / 63);
      const uint32_t c = v >= q.prev ? STK_UP : STK_DOWN;
      const int top = was < 0 ? y : std::min(y, was + 1);   // steep parts stay one line
      for (int k = y; k < H; k++) {
        const int d = k - y; uint32_t b;
        if (kind == SS_DOWN && d > 1) {            // the coaster's posts and beams
          if (x % 9 < 2 || (x + k) % 9 == 0) px(x, k, mix(0, x % 9 == 0 ? 0xE1965A : 0x96552D, dim * (1 - d / 40.f)));
          continue;
        }
        if (v >= q.prev) b = stkHash(x * 5 + k * 131) % 41 == 0 ? (x & 1 ? 0xFFE650 : 0xFF82B4) : mix((x + k * 2) / 7 & 1 ? 0x148C32 : 0x0A6428, 0x04280F, std::min(1.f, d / 16.f));   // grass, with flowers
        else b = mix(k % 5 < 2 ? 0xB43C1E : k % 5 < 4 ? 0x821E14 : 0x500F14, 0x280508, std::min(1.f, d / 18.f));   // red rock
        px(x, k, mix(0, d < 2 ? c : b, dim));
      }
      for (int k = top; k < y; k++) px(x, k, mix(0, c, dim));
      if (was >= 0 && y < was - 1) for (int k = y; k < was; k++) px(x, k, mix(0, c, dim));
      ground[x] = std::min(y, top); was = y;
    }
    if (x % 5 < 2) px(x, old, mix(0, 0xFFFFFF, night ? 0.4f : 0.8f));   // the close before
  }
  if (!q.closed && was > 0) {                      // now
    const float g = 0.55f + 0.45f * sin8(n * 9) / 255.f; const uint32_t c = mix(0, 0xFFFFFF, g);
    for (int k = -1; k <= 1; k++) { px(std::min(W - 2, last) + k, was, c); px(std::min(W - 2, last), was + k, c); }
  }
}
static void stkFireworks(int k, const uint8_t *ground) {
  for (int b = 0; k > 0 && b < 4; b++) {
    const int j = k - b * 8, t = j % 36, id = b * 7 + j / 36; if (j < 0 || t > 25) continue;
    const float cx = 12 + stkHash(id) % 78, cy = 36 + stkHash(id + 9) % 9, r = 13 * (1 - expf(-t * 0.16f)); const uint32_t c = hsv(stkHash(id + 5) * 3 / 2);
    for (int i = 0; i < 16; i++) for (int e = 0; e < 5; e++) {
      if (t > 14 && stkHash(i * 3 + e + t) % 12 < t - 14) continue;   // it goes out in sparks
      const float a = i * (2 * PI / 16) + id, q = std::max(0.f, r - e * 1.1f); const int x = cx + cosf(a) * q, y = cy + sinf(a) * q * 0.8f + t * t * 0.007f;
      if (y >= SKY0 && x >= 0 && x < W && y < ground[x]) px(x, y, mix(t < 4 || !e ? 0xFFFFFF : c, 0, e * 0.12f));
    }
  }
}
// A day without a winner: two buddies play tennis over a net, the day's line is on the court. Returns the first one's column.
static int stkTennis(const StkQ &q, int cw, int endX, uint32_t n) {
  static const char *const RACKET = "..rrr..." ".rwgwr.." "rwgwgwr." "rgwgwgr." "rwgwgwr." ".rwgwr.." "..rrr..." "...n...." "...nn..." "....n...";
  const int lx = constrain(cw + 7, 22, 44), rx = W - 25, T = 22, F = 55, net = (lx + rx + 21) / 2, j = n % T; const bool back = n / T & 1;
  for (int y = F; y < H; y++) for (int x = 0; x < W; x++) px(x, y, y == F || (x == net && y < H) ? 0xDCEBFF : mix(0x1450A0, 0x0A2850, (y - F) / 8.f));
  for (int x = 0, was = -1; q.n > 1 && x <= endX; x++) {
    const float f = x * (q.n - 1.f) / endX; const int i = std::min<int>(q.n - 2, f); const float v = q.v[i] + (q.v[i + 1] - q.v[i]) * (f - i); const int y = H - 2 - lroundf(v * 4 / 63);
    for (int k = was < 0 ? y : std::min(y, was); k <= std::max(y, was); k++) px(x, k, v >= q.prev ? STK_UP : STK_DOWN);
    was = y;
  }
  for (int y = F - 13; y < F; y++) for (int x = net - 2; x <= net + 2; x++) px(x, y, abs(x - net) == 2 ? 0 : y < F - 11 ? 0xFFFFFF : (x + y) & 1 ? 0x8C96B4 : 0x141E32);
  hl.n = n; hl.walk = false;
  HlIn s; s.day = true; s.outfit = budOutfit();
  for (int p = 0; p < 2; p++) {                    // p: 0 = left, 1 = right
    const bool hits = back == (p == 1) && j < 7; const int hop = hits ? lroundf(3 * sinf(j * 0.45f)) : 0, x = p ? rx : lx, y = F - 21 - hop, ready = back != (p == 1) && j > T - 7;
    s.clothes = p ? HC_BAND : 0;
    hlBuddy(s, x, y, n % 70 < 4 ? BS_WALK_EYES_BLINK : p ? BS_WALK_EYES : BS_WALK_EYES_RIGHT, hits ? BS_WALK_OH : BS_WALK_GRIN, false, hop > 1);
    stkArt(RACKET, 8, p ? x - 7 + 2 * ready : x + 20 - 2 * ready, y + (hits ? -1 : ready ? 8 : 5), p);
  }
  const float u = j / (float)T; const int X = lroundf(back ? rx - 7 + (lx + 34 - rx) * u : lx + 27 + (rx - 34 - lx) * u), Y = 43 - lroundf(11 * 4 * u * (1 - u));
  for (int a = -3; a <= 3; a++) for (int b = -3; b <= 3; b++) if (abs(a) + abs(b) < 5) px(X + a, Y + b, abs(a) + abs(b) == 4 || abs(a) == 3 || abs(b) == 3 ? 0 : a + b < -1 ? 0xFFFFD2 : 0xD2FF28);
  return lx;
}
static float stkTo(int endX) { return constrain(endX - 19, 0, W - 21); }   // where the buddy stops
static const char *const STK_BEAR = ".............bbb.....bbb." ".............btbbbbbbbtb." ".............bbkkbbbkkbb." "............bbbwkbbbwkbbb" "...bbbbbbb..bbbkkbbbkkbbb" ".bbbbbbbbbbbbbbttttttbbb." "bbbbbbbbbbbbbbtttkkttttb." "bbbbbbbbbbbbbbttttttttt.." "bbbbbbbbbbbbbbbtrrrrrt..." "bbbbbbbbbbbbbbbbwrrrw...." "dbbbbbbbbbbbbbbbbttt....." ".dbbbbbbbbbbbbbbb........";
static const char *const STK_PAWS[] = {"bbbb..bbb....bbb..bbbb..." "bbb....bb....bb....bbb..." "ddd....dd....dd....ddd...", "..bbbb.......bbbbb......." "...bbbb......bbbb........" "...dddd......dddd........", ".bbbb.bbbb...bbbb.bbbb..." ".bbbb.bbbb...bbbb.bbbb..." ".dddd.dddd...dddd.dddd..."};   // running, standing
// The buddy on its way over the line; returns the first column that is taken by it (or by what is behind it).
static int stkBuddy(const StkQ &q, int kind, bool night, const uint8_t *ground, int endX, uint32_t n) {
  static const char *const ROCKET = "rr.........................." "rrr..wwwwwwwwwwwwwwwww......" "rrrrwwwwwwwwwwwwwwwwwwrrr..." ".rrgwwbbwwwbbwwwbbwwwwrrrrr." ".rrgwwbBwwwbBwwwbBwwwwrrrrrr" "..ggWWWWWWWWWWWWWWWWWWRRRRR." "RRRRWWWWWWWWWWWWWWWWWWRRR..." "RRR...ggggggggggggggg......." "RR..........................";
  static const char *const CAR = "ccc......................ccc" "cCc......................cCc" "cCcc....................ccCc" "cccccccccccccccccccccccccccc" "cyyyyyyyyyyyyyyyyyyyyyyyyyyc" "cccccccccccccccccccccccccccc" ".CCCCCCCCCCCCCCCCCCCCCCCCCC." "...aka................aka..." "...aaa................aaa...";
  static const char *const BED = "nn........................nn" "nnwwwwwwwwwwwwwwwwwwwwwwwwnn" "nnccccccccccccccccccccccccnn" "nnccyccccccyccccccyccccccynn" "nnccccccccccccccccccccccccnn" "nncccccyccccccyccccccyccccnn" "nnCCCCCCCCCCCCCCCCCCCCCCCCnn" "NNNNNNNNNNNNNNNNNNNNNNNNNNNN" "NN........................NN";
  static float by = 0;
  HlIn s; s.outfit = budOutfit(); s.day = true;
  const bool rocket = kind == SS_GREAT, car = kind == SS_DOWN, bed = night && !rocket && !car, bear = kind == SS_BEAR && !bed, ride = rocket || car;
  const bool up = kind == SS_UP && !bed, golf = up && q.p < 1; const int pin = std::max(27, std::min(W - 5, endX - 3));   // pin: the hole's column
  const float to = std::min<float>(golf ? std::max(0, pin - 25) : stkTo(endX), ride || bed ? W - 27 : W), from = ride ? -34 : -22, all = std::max(18.f, (to - from) / (ride ? 2.2f : 1.9f)), t = bed ? 1 : n / all;   // all: steps on the way
  const float x = from + (to - from) * (ride ? 1 - (1 - budClamp(t)) * (1 - budClamp(t)) : budClamp(t));
  const bool there = t >= 1, walk = !there && !ride; const int bx = lroundf(x), k = bed ? n + 9 : there ? n - (int)all : 0;   // k: steps since it got there
  if (kind == SS_UP && q.p >= 1) s.clothes = HC_SHADES; else if (rocket) s.clothes = HC_SHADES;
  int g = 63;
  for (int i = ride || bed ? 0 : 4; i < (ride || bed ? 22 : 16); i++) if (bx + i >= 0 && bx + i < W) g = std::min<int>(g, ground[bx + i]);
  if (rocket) g -= 1 + sin8(n * 5) / 100;
  by = n ? by + (g - by) * 0.4f : g;
  const int foot = lroundf(by); float y = foot - 21 - (rocket ? 6 : car ? 3 : bed ? 1 : 0);
  int eyes = walk ? BS_WALK_EYES_RIGHT : BS_WALK_EYES, mouth = kind == SS_UP || rocket ? BS_WALK_GRIN : BS_WALK_SMILE, dx = 0; bool air = false;
  if (rocket && !night) stkFireworks(k, ground);
  if (up && !golf) {                               // the coins on the line: it collects them, each one pops up and is gone
    for (int i = 0, cx = 14; cx < endX - 6; i++, cx += 15) {
      const int past = (int)n - (int)ceilf((cx - 12 - from) / 1.9f), rise = past > 0 ? past * 2 : 0; if (past > 6) continue;
      const int r = past > 0 ? 2 : (int[]){2, 1, 0, 1}[(n / 4 + i) & 3], cy = std::min<int>(ground[cx], ground[cx + 2]) - 6 - rise;
      for (int a = -r - 1; a <= r + 1; a++) for (int b = -3; b <= 3; b++) {
        const bool edge = abs(a) > r || abs(b) == 3; if (edge && abs(a) + abs(b) > r + 2 + (r == 0)) continue;
        if (cx + a >= 0 && cx + a < W && cy + b >= SKY0) px(cx + a, cy + b, edge ? 0 : past > 3 ? 0xFFFFFF : r && a == 0 && abs(b) < 2 ? 0xC87D0A : a < 0 || !r ? 0xFFF08C : 0xFFC814);
      }
    }
  }
  if (up) {
    if (k > 3) for (int yy = SKY0 + 1; yy < H; yy++) for (int xx = 0; xx < W; xx++) if (yy < ground[xx]) {   // it shines at the top
      const float a = atan2f(yy - (y + 11), xx - (bx + 10)) * (16 / (2 * PI)) + n * 0.03f + 32;
      if ((int)a & 1) { const uint8_t *p = canvas[yy][xx]; px(xx, yy, mix(p[0] << 16 | p[1] << 8 | p[2], 0x28FF96, 0.28f * std::min(1.f, (k - 3) / 10.f) * std::min(1.f, (yy - SKY0) / 10.f))); }
    }
  }
  if (there && k > 2) {
    if (night) s.sleep = k > 5;
    else if (bear) { mouth = k % 40 < 20 ? BS_WALK_WAVY : BS_WALK_OH; eyes = BS_WALK_EYES; dx = n / 2 & 1; }   // it shivers
    else if (rocket) eyes = BS_WALK_EYES_HAPPY;
    else if (kind == SS_UP) { const float j = fabsf(sinf(k * 0.17f)); y -= (s.outfit >= 0 ? 2 : 4) * j; air = j > 0.5f; eyes = BS_WALK_EYES_HAPPY; }
    else { mouth = BS_WALK_WAVY; eyes = k % 50 < 4 ? BS_WALK_EYES_BLINK : k % 50 > 28 ? BS_WALK_EYES_UP : BS_WALK_EYES; }
  } else if (car || bear) mouth = BS_WALK_OH;
  if (s.sleep) { eyes = BS_WALK_EYES_BLINK; mouth = n % 50 < 25 ? BS_WALK_SMILE : BS_WALK_OH; }
  auto dot = [&](int X, int Y, uint32_t c) { if (X >= 0 && X < W && Y >= SKY0 && Y < ground[X]) px(X, Y, c); };
  if (rocket && !(night && there)) {               // its smoke and flame
    for (int i = 5; i >= 0; i--) { const int X = bx - 14 - i * 7 - (n * 2) % 7; if (X > -4 && X < W) stkDisc(X, std::min(foot, (int)ground[std::max(0, X)]) - 5 + stkHash(i + n / 4) % 3, 3.4f - i * 0.4f, mix(0xC8C8E6, 0x28145A, i / 6.f), SKY0); }
    const int f = 9 + stkHash(n / 2) % 5;
    for (int i = 0; i < f; i++) { const int w = (f - i) * 3 / f; for (int j = -w; j <= w; j++) dot(bx - 5 - i, foot - 5 + j, i < 3 ? 0xFFFFC8 : i < f * 2 / 3 ? (abs(j) == w ? 0xFF8C14 : 0xFFDC32) : 0xFF4614); }
  }
  if (car && !there) for (int i = 0; i < 9; i++) { const int d = (n * 2 + i * 5) % 18; dot(bx - 1 - d, foot - 1 - (int)(d * (0.2f + i * 0.08f) * (1 - d / 26.f)), i & 1 ? 0xFFF08C : 0xFF8C14); }   // sparks
  const int fx = bx > 8 ? bx - 4 : bx + 24;
  if (up && !golf && k > 3 && fx < W) {   // its flag
    const int h = lroundf(17 * budSpring((k - 3) * 0.05f)), base = ground[fx];
    for (int r = 0; r < h; r++) for (int i = -1; i <= 1; i++) px(fx + i, base - r, i ? 0 : 0xE6EBFF);
    if (h > 8) for (int i = 1; i < 12; i++) { const int o = lroundf(1.2f * sinf(i * 0.7f + n * 0.35f) * i / 11), X = fx > bx ? fx + i : fx - i, w = 7 - i / 3; for (int r = -1; r <= w; r++) if (X >= 0 && X < W) px(X, base - h + 1 + r + o + i / 6, r < 0 || r == w ? 0 : i > 3 && i < 7 ? 0xFFFFFF : 0x1EDC5A); }
  }
  if (golf) {                                      // the hole with its flag, the ball rolls ahead of it and drops in
    const int base = ground[pin]; const float go = budClamp((n + 4) / all), X = std::min<float>(pin, x + 25 + 4 * sinf(go * 9));
    for (int i = -2; i <= 2; i++) px(pin + i, base, 0);
    for (int r = 1; r < 22; r++) for (int i = -1; i <= 1; i++) if (pin + i < W) px(pin + i, base - r, i ? 0 : 0xFFFFFF);
    for (int i = 1; i < 12; i++) { const int o = lroundf(1.2f * sinf(i * 0.6f + n * 0.3f) * i / 11), a = i / 2, b = 8 - i / 3, fx1 = pin < W - 13 ? pin + i : pin - i; for (int r = a - 1; r <= b; r++) px(fx1, base - 21 + r + o, r < a || r == b ? 0 : 0xFF2832); }
    if (go < 1 && X > 0) { const int bx1 = lroundf(X), up1 = 2 + (int)(5 * (1 - go) * fabsf(sinf(n * 0.32f))), b0 = ground[std::min(bx1, W - 1)] - up1; for (int a = -2; a <= 2; a++) for (int b = -2; b <= 2; b++) if (abs(a) + abs(b) < 4 && bx1 + a >= 0 && bx1 + a < W) px(bx1 + a, b0 + b, abs(a) == 2 || abs(b) == 2 ? 0 : 0xFFFFFF); }
    for (int i = 0; k > 0 && k < 26 && i < 12; i++) { const float a = i * 0.52f, d = 3 + k * 0.7f; const int X1 = pin + cosf(a) * d, Y1 = base - 6 + sinf(a) * d * 0.8f + k * k * 0.012f; dot(X1, Y1, WW_PARTY[1][i % 3]); dot(X1 + 1, Y1, WW_PARTY[1][i % 3]); }   // it's in
  }
  hl.n = n; hl.walk = walk;
  hlBuddy(s, bx + dx, lroundf(y), eyes, mouth, walk, air);
  if (golf) stkArt("aa..." ".a..." ".a..." "..a.." "..a.." "..a.." "...a." "...a." "...ww" "...ww", 5, bx + 18, lroundf(y) + 11 - (walk && n / 4 & 1));   // its club
  if (rocket) stkArt(ROCKET, 28, bx - 4, foot - 9);
  if (car) stkArt(CAR, 28, bx - 4, foot - 9);
  if (bed) stkArt(BED, 28, bx - 4, foot - 9);
  if (bear) {                                      // behind it, or in front of it where there is no room yet
    const bool left = bx > 34 || to > 34; const int back = 30 - std::min(3, k / 10); const float in = budSmooth(n / 40.f);
    const int X = left ? bx - back : lroundf(W + (bx + 24 - W) * in); int G = 63;
    for (int i = 2; i < 22; i++) if (X + i >= 0 && X + i < W) G = std::min<int>(G, ground[X + i]);
    const bool run = left ? !there : in < 1; const int hop = run && n / 3 & 1, roar = !run && k % 24 < 8;
    stkArt(STK_BEAR, 25, X, G - 15 - hop - roar, !left); stkArt(STK_PAWS[run ? n / 3 & 1 : 2], 25, X, G - 3 - hop, !left);
    if (left) return X;
  }
  if ((car || bear) && !night && k > 14) { const int d = k % 34; if (d < 16) { const int X = bx - 2, Y = lroundf(y) + 3 + d / 3; px(X, Y, 0x82C8FF); px(X, Y + 1, 0xDCF0FF); px(X, Y + 2, 0x82C8FF); } }   // a drop of sweat
  return bx;
}
static void stkEdged(const String &t, int x, int y, uint32_t c) {   // small text over the scene
  for (int i = 0; i < 9; i++) if (i != 4) hlLine(t, x + i % 3 - 1, y + i / 3 - 1, 0);
  hlLine(t, x, y, c);
}
static void stkPrice(const ShowItem &it, const String &p, uint32_t n) {   // its digits roll in, the last one stops last
  const int y = textBaseline(curFont, 11, 17), len = p.length();
  if (!pjf || (int)n > 8 + len * 3) { drawText(p, 1, y, it, millis()); return; }
  for (int i = 0; i < len; i++) {
    const int left = 8 + i * 3 - (int)n; char c = p[i];
    if (left > 0 && isdigit((uint8_t)c)) c = '0' + (c - '0' + left) % 10;
    drawText(String(c), 1 + (i ? textWidth(p.substring(0, i)) : 0), y - std::max(0, std::min(3, left / 3)), it, millis());
  }
}
static void stkOne(const ShowItem &it, const StkQ &q, uint32_t n) {
  const uint32_t c = stkColor(q); const int kind = stkKind(q); const bool night = stkOld(q);
  uint8_t ground[W]; int endX = std::max(14, 127 * q.part / 100);
  if (it.effect == 0) stkBack(kind, night, n);
  const int cw = hlLineW(q.chg); const bool tennis = kind == SS_FLAT && !night && stkWalks(); int at = W;
  if (tennis) at = stkTennis(q, cw, endX, n);
  else {
    stkHill(q, kind, night, ground, endX, n);
    if (stkWalks()) at = stkBuddy(q, kind, night, ground, endX, n); else if (kind == SS_GREAT && !night) stkFireworks(n - 18, ground);
  }
  label(q.name, 1, 0, th().acc);
  { const String t = stkAsOf(q, W - 6 - labelW(q.name), hlLineW); FineMask fm; hlLine(t, W - 1 - hlLineW(t), 1, th().dim); }
  setFont(9); const int pw = textWidth(q.pct);
  printAt(q.pct, W - 1 - pw + lroundf(50 * (1 - budSpring(n * 0.045f))), 11 + pjf->cap, c);
  const bool under = tennis || stkTo(endX) - cw - 8 > 8;   // the change is under the price, unless the buddy ends there
  if (!under || at > cw + 4) { FineMask fm; stkEdged(q.chg, under ? 2 : W - 2 - cw, under ? 31 : 25, mix(c, 0xFFFFFF, 0.35f)); }   // (once it is past)
  setFont(isPJ(it.font) ? 10 : 2);
  if (textWidth(q.price) > W - 6 - pw) setFont(9);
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
  for (int k = 0; k < 3; k++) {
    const int y = 11 + k * 18, bh = 17, X = lroundf((1 - budSpring(((int)n - 3 - k * 7) * 0.05f)) * W);
    const bool down = k ? v[k] < 0 : !q.up; const uint32_t c = down ? STK_DOWN : STK_UP;
    for (int x = std::max(0, X); x < W; x++) for (int r = 0; r < bh; r++) {
      const int z = (down ? r : bh - r) + abs(x % 24 - 12) / 2 + 60 + (int)n / 3;   // arrows run up or down in it
      px(x, y + r, mix(0, c, (0.07f + 0.17f * std::max(0.f, (x - 20) / 108.f)) * (z % 12 < 4 ? 1.45f : 1) * (r == 0 || r == bh - 1 ? 0.5f : 1)));
    }
    for (int r = 0; r < bh; r++) for (int j = 0; j < 2; j++) if (X + j >= 0 && X + j < W) px(X + j, y + r, c);
    label(name[k], X + 5, y + 4, 0xE6EBFF);
    const String s = k ? stkPct(v[k]) : q.pct; setFont(9); const int sw = textWidth(s); printAt(s, X + W - 2 - sw, y + 3 + pjf->cap, c);
    const int bx = X + 50; if (bx > W - 12 || sw > W - 66) continue;
    if (!stkWalks()) for (int r = 0; r < 5; r++) for (int i = -r; i <= r; i++) px(bx + 5 + i, down ? y + 10 - r : y + 6 + r, c);
    else if (down) stkCub(bx, y + bh - 2, false);
    else stkMini(bx, y + bh - 14 - (int)(2.6f * fabsf(sinf((n + k * 9) * 0.2f))), n, false);
  }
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
  const bool down = still && !part ? !q.up : pc < 0; const uint32_t c = down ? STK_DOWN : STK_UP;
  if (it.effect == 0) for (int y = SKY0; y < H; y++) { const uint32_t b = mix(0, down ? 0x4B0F1E : 0x003C46, (y - SKY0) / 40.f); for (int x = 0; x < W; x++) px(x, y, b); }
  for (int set = 0; set < 2; set++) {              // a line for every day, then one for every month: they close up
    const float a = set ? z2 : z1 * (1 - z2), step = set ? 21 : 1; if (a <= 0) continue;
    for (float t = step; t <= win && t < step * 13; t += step) for (int y = SKY0 + 2; y < H; y += 2) px(endX - lroundf(t / win * endX), y, mix(0x0A1E28, 0xA0C8E6, 0.55f * a));
  }
  auto Y = [&](float f) { return low - (int)lroundf((f - lo) / (hi - lo) * (low - top)); };
  const int start = Y(base); int was = Y(v[0]);
  for (int x = 0; x <= endX; x++) {
    const int g = Y(v[x]); const uint32_t k = v[x] >= base ? STK_UP : STK_DOWN;
    for (int y = std::max(g, was) + 1; y < H; y++) px(x, y, mix(0, k, 0.42f * (1 - (y - g) / 34.f)));
    for (int y = std::min(g, was); y <= std::max(g, was); y++) px(x, y, k);
    if (x % 5 < 2) px(x, start, 0xDCE6FF);
    was = g;
  }
  if (!stkWalks()) { for (int k = -1; k <= 1; k++) { px(endX + k, was, 0xFFFFFF); px(endX, was + k, 0xFFFFFF); } }
  else if (z1 < 0.9f) {
    HlIn s; s.outfit = budOutfit(); s.day = true; hl.n = n; hl.walk = false;
    hlBuddy(s, endX - 10, std::max(27, std::min(was, 58) - 21 - (int)(down ? 0 : 2 * fabsf(sinf(n * 0.17f)))), down ? BS_WALK_EYES : BS_WALK_EYES_HAPPY, down ? BS_WALK_WAVY : BS_WALK_GRIN, false, false);
  } else stkMini(endX - 5, std::max(28, was - 12), n, false);
  label(q.name, 1, 0, th().acc);
  { FineMask fm; const String t = stkAsOf(q, W - 6 - labelW(q.name), hlLineW); hlLine(t, W - 1 - hlLineW(t), 1, th().dim); }
  { FineMask fm; stkEdged(part == 2 ? "THIS YEAR" : part ? "THIS WEEK" : stkToday(q), 2, 30, 0xFFFFFF); }
  setFont(9); const String s = still && !part ? q.pct : stkPct(pc); const int pw = textWidth(s); printAt(s, W - 1 - pw, 11 + pjf->cap, c);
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
