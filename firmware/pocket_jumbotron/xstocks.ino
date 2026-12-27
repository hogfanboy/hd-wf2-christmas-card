// ---------- Stocks: all of them on one screen, then each one with the buddy walking its day ----------
// A stocks item plays (128x64 picture):
//   the board   up to five on a screen, as a race: a green bar grows to the right with a gain, a red one to the left with a
//               loss, all on one scale; the small buddy pushes the best one, it rains on the worst (2 or 3 of them: the price too)
//   each one    name, price (its digits roll in), change, and today's prices as the ground of a scene that goes with the day
//               (stkKind: up, great, down, storm, flat; an earlier day's price: by night, the buddy sleeps)
// Every price says when it was made (stkAsOf): "AS OF 2:45 PM" while it trades, "TODAY'S CLOSE", "FRI CLOSE".
// Option view=board|each (show.ino): only one of the two. One symbol has no board. Walls of 256x128 LEDs and "No buddy":
// the same without the buddy, the hill gets its room.
// An effect picked for the item is drawn in place of the sky. Small walls draw one symbol at a time (xsmall.ino smStock).
// The quotes come from the website (online.ino marketGet, tools/build-feeds.mjs). POST /api/buddy?k=110 board, 111..115
// one made-up day each: big day, up, down, stormy, weekend. The app draws the same in web/app/9-stocks.js.
static const uint32_t STK_UP = 0x30DC6E, STK_DOWN = 0xFF4650;
static const uint32_t STK_EACH = 5000, STK_BOARD = 5000;   // ms on the panel when the item has no time of its own
static const int STK_ROWS = 5;                    // symbols on one board
static const int SKY0 = 27;                       // the scene's first row, under the price
static uint32_t stkColor(const StkQ &q) { return q.up ? STK_UP : STK_DOWN; }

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

// ---------- The board ----------
// Do all of them have the same time? Prices of the same close, or of the same quarter of an hour, count as one.
static const StkQ *stkSameTime(const std::vector<StkQ> &q) {
  const StkQ *old = &q[0]; time_t lo = q[0].at, hi = lo;
  for (auto &k : q) {
    if (!k.at || k.closed != q[0].closed) return nullptr;
    if (k.at < old->at) old = &k;
    lo = std::min(lo, k.at); hi = std::max(hi, k.at);
  }
  struct tm a, b; localtime_r(&lo, &a); localtime_r(&hi, &b);
  return (q[0].closed ? a.tm_yday == b.tm_yday : hi - lo < 900) ? old : nullptr;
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
// scale. The small buddy pushes the best one's, over the worst one's it rains.
static void stkBoard(const ShowItem &it, const std::vector<StkQ> &q, int from, int n, uint32_t f) {
  const StkQ *one = stkSameTime(q);
  label("STOCKS", 1, 0, th().acc);
  if (one) { const String t = stkAsOf(*one, 80, hlLineW); FineMask fm; hlLine(t, W - 1 - hlLineW(t), 1, th().dim); }
  const bool two = n < 3, tall = n < 4;            // tall: room for the price under the name; two: and for bigger names
  const int rh = two ? 26 : tall ? 18 : n == 4 ? 13 : 11, y0 = 65 - n * rh, bh = two ? 22 : tall ? 16 : n == 4 ? 11 : 9;   // bh: a bar's height
  int nameW = 0, pctW = 0, best = -1, worst = -1; float most = 0.5f;
  for (int i = from; i < from + n; i++) {
    nameW = std::max(nameW, std::max(two ? labelW(q[i].name) : hlLineW(stkShort(q[i].name)), tall ? hlLineW(q[i].price) : 0));
    if (tall) setFont(9); else labelFont();
    pctW = std::max(pctW, textWidth(q[i].pct));
    most = std::max(most, fabsf(q[i].p));
    if (q[i].p > 0.05f && (best < 0 || q[i].p > q[best].p)) best = i;
    if (q[i].p < -0.05f && (worst < 0 || q[i].p < q[worst].p)) worst = i;
  }
  const int right = W - pctW - 4, room = std::max(4, right - nameW - 18);   // the bars end here; what one can grow by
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
    if (!one && s.at) { const String t = stkAsOf(s, room + 12, hlLineW); FineMask fm; hlLine(t, right - 2 - hlLineW(t), y + bh / 2 - 3, th().dim); }   // not all from the same time: each says its own
    if (tall) { setFont(9); printAt(s.pct, W - 1 - textWidth(s.pct), y + bh / 2 - 5 + pjf->cap, c); }
    else label(s.pct, W - 1 - labelW(s.pct), y + bh / 2 - 4 + !pjLabels, c);
    if (!one || !hlOn()) continue;
    if (i == best) { const bool walk = go < 0.97f && f < 34 + k * 3u; stkMini(b + 1, y + bh - 12 - (walk ? 0 : (int)(2.4f * fabsf(sinf(f * 0.2f)))), f, walk); }
    if (i == worst && f > 26) {
      const int cx = a - 13, cy = y - 1;
      for (int r = 0; r < 5; r++) for (int x = 0; x < 11; x++) if ("...www........wwwwww...wwwwwwwww.gwwwwwwwwwg.ggggggggg."[r * 11 + x] != '.') px(cx + x, cy + r, r > 3 ? 0x5A6E96 : 0xA0B4DC);
      for (int j = 0; j < 4; j++) { const int d = (f / 2 + j * 5) % 9; if (d < bh - 5) { px(cx + 1 + j * 3, cy + 6 + d, 0x50AAFF); } }
    }
  }
}

// ---------- One of them ----------
// Every kind of day has its own scene around the line (stkKind). An earlier day's price: the same by night, the buddy asleep.
//   up       a blue morning, the sun comes up behind green hills; the buddy climbs the line and plants its flag
//   great    from +2 %: among the stars, on a rocket, fireworks when it arrives
//   down     the sun sets over red rocks; down the line on the sled
//   storm    from -2 %: clouds, lightning, rain on its umbrella
//   flat     nothing happened: the line is the sea, it goes sailing
enum { SS_UP, SS_GREAT, SS_DOWN, SS_STORM, SS_FLAT };
static bool stkWalks() { return hlOn() && !noBuddy; }   // the buddy is there
static int stkKind(const StkQ &q) { return fabsf(q.p) < 0.1f ? SS_FLAT : q.p >= 2 ? SS_GREAT : q.p <= -2 ? SS_STORM : q.up ? SS_UP : SS_DOWN; }
static int stkHash(int i) { i = i * 7919 + 1301; return (i ^ i >> 7) & 1023; }
static void stkDisc(float cx, float cy, float r, uint32_t c, int below) {
  for (int y = std::max(below, (int)(cy - r)); y <= cy + r && y < H; y++) for (int x = std::max(0, (int)(cx - r)); x <= cx + r && x < W; x++)
    if ((x - cx) * (x - cx) + (y - cy) * (y - cy) < r * r) px(x, y, c);
}
static void stkCloud(float cx, int y, int r, uint32_t c, uint32_t shade) {
  for (int p = 0; p < 2; p++) for (int i = -1; i <= 1; i++) stkDisc(cx + i * r, y + abs(i) * r / 3 + !p, r - abs(i) * r / 4.f, p ? c : shade, SKY0);
}
static void stkSky(int kind, bool night, uint32_t n, int endX) {
  static const uint32_t SKY[6][3] = {{0x00148C, 0x0064E6, 0x64D2FF}, {0x0A0032, 0x280A78, 0x7814A0}, {0x3C0A5A, 0xC8143C, 0xFF7814}, {0x0A0F1E, 0x1E2846, 0x3C5078}, {0x003C64, 0x00A0AA, 0xB4F0C8}, {0x050A32, 0x0A1464, 0x283CA0}};
  const uint32_t *s = SKY[night && kind != SS_STORM ? 5 : kind];
  const int zap = n % 58, at = n / 58; const bool flash = kind == SS_STORM && !night && zap > 24 && zap < 27;
  const float sx = endX > 70 ? 36 : 98, up = budSmooth(n / 45.f);
  const float sy = night ? 42 : kind == SS_DOWN ? 40 + 13 * budSmooth(n / 100.f) : 68 - 25 * up, R = night ? 7 : kind == SS_DOWN ? 13 : 10;
  for (int y = SKY0; y < H; y++) {
    const int g = (y - SKY0) / 3 * 3;              // in stripes of three rows
    const uint32_t c = g < 6 ? mix(0, s[0], (g + 2) / 8.f) : g < 18 ? mix(s[0], s[1], (g - 6) / 12.f) : mix(s[1], s[2], std::min(1.f, (g - 18) / 12.f));
    for (int x = 0; x < W; x++) px(x, y, flash ? mix(c, 0xC8DCFF, 0.45f) : c);
  }
  if (night || kind == SS_GREAT) for (int i = 0; i < 34; i++) {   // stars; they fly past the rocket
    const int h = stkHash(i), v = 1 + h % 3; const int x = night ? h % W : (h + 4096 - (int)(n * v * 0.8f) % 1024) % 160 - 10, y = SKY0 + 2 + stkHash(i + 50) % 32;
    const uint32_t c = mix(0, 0xFFFFFF, night ? 0.25f + 0.6f * sin8(n * 3 + i * 47) / 255.f : 0.3f + v * 0.2f);
    for (int k = 0; k < (night ? 1 : v * 2); k++) px(x + k, y, mix(c, 0, k * 0.16f));
  }
  if (kind == SS_UP && !night) for (int y = SKY0 + 3; y < 56; y++) for (int x = 0; x < W; x++) {   // the sun's rays turn
    const float a = atan2f(y - sy, x - sx) * (16 / (2 * PI)) + n * 0.02f + 32;
    if ((int)a & 1) { const uint8_t *p = canvas[y][x]; px(x, y, mix(p[0] << 16 | p[1] << 8 | p[2], 0x96F0FF, 0.36f * up * std::min(1.f, (y - SKY0) / 14.f))); }
  }
  if (kind == SS_UP || kind == SS_DOWN || kind == SS_FLAT || night) {
    if (night) for (int y = sy - R; y <= sy + R; y++) for (int x = sx - R; x <= sx + R; x++) {   // the moon
      if ((x - sx) * (x - sx) + (y - sy) * (y - sy) < R * R && (x - sx - 4) * (x - sx - 4) + (y - sy + 2) * (y - sy + 2) >= R * R) px(x, y, 0xFFF5C8);
    }
    else if (kind == SS_DOWN) {
      for (int y = std::max(SKY0, (int)(sy - R)); y < sy + R && y < H; y++) {
        const float v = (y - sy + R) / (2 * R); if (v > 0.4f && (int)(y - sy + 40) % 4 >= 4 - (int)(v * 3)) continue;   // the sky shows through it
        const int w = sqrtf(R * R - (y - sy) * (y - sy)); for (int x = sx - w; x <= sx + w; x++) px(x, y, mix(0xFFE63C, 0xFF3264, v));
      }
    } else { stkDisc(sx, sy, R + 2, 0xFFA01E, SKY0); stkDisc(sx, sy, R, 0xFFF064, SKY0); }
  }
  if ((kind == SS_UP || kind == SS_FLAT) && !night) for (int i = 0; i < 3; i++) stkCloud(fmodf(i * 61 + 30 + n * (0.12f + i * 0.05f), 170) - 20, 36 + i * 5 % 9, 4 + (i == 1), 0xFFFFFF, 0x96BEEB);
  if (kind == SS_STORM) {
    if (flash) {                                   // the lightning
      int x = 20 + stkHash(at + 3) % 60, y = 34;
      for (int k = 0; y < 58; k++) { const int d = k & 1 ? 3 : -4; for (int j = 0; j < 6; j++, y++) { const int X = x + d * j / 6; px(X, y, 0xFFFFFF); px(X + 1, y, 0xFFF08C); } x += d; }
    }
    for (int i = 0; i < 11; i++) stkCloud(fmodf(i * 15 + n * 0.25f, 165) - 18, 30 + stkHash(i) % 4, 5 + i % 3, flash ? 0xB4C3E6 : 0x46557D, flash ? 0x6E7DA5 : 0x232D4B);
  }
  if (kind == SS_FLAT) return;
  static const uint32_t FAR[4] = {0x0F6E50, 0x3C1482, 0x6E1446, 0x141E32};
  const uint32_t c = night ? 0x0A1446 : FAR[kind];   // hills far away, with trees or cactuses on them
  for (int x = 0; x < W; x++) {
    const int X = x + n / 8, h = 9 + (sin8(X * 3) * 5 + sin8(X * 7 + 40) * 3) / 255, m = X % 11, id = X / 11, big = stkHash(id) % 4;
    int t = h;
    if (kind == SS_UP || kind == SS_STORM) t += big ? std::max(0, 3 + big - abs(m - 5) * 2) : 0;
    else if (kind == SS_GREAT) t += big && m > 1 ? big * 2 + (m / 5) * 2 : 0;   // (a city)
    for (int y = H - t; y < H; y++) px(x, y, kind == SS_GREAT && y < H - h && (x + n / 8) % 2 && y % 2 && stkHash(id * 31 + m * 7 + y) % 3 == 0 ? 0xFFC83C : c);
    if (kind == SS_DOWN && X % 37 == 9) for (int k = 0; k < 9; k++) { px(x, H - h - k, c); if (k > 2 && k < 6) px(x + 2, H - h - k - 1, c); if (k > 3 && k < 7) px(x - 2, H - h - k, c); if (k == 3) { px(x + 1, H - h - k, c); px(x - 1, H - h - k - 1, c); } }
  }
}
// The day's line as the ground: green above the close before, red below it (the dotted line).
static void stkHill(const StkQ &q, int kind, bool night, uint8_t *ground, int &endX, uint32_t n) {
  const int tall = bpMem || budOutfit() >= 0 ? 4 : 0;   // ears, a hat: they stay below the percent
  const int last = std::max(14, 127 * q.part / 100), amp = kind == SS_FLAT ? 4 : !stkWalks() ? 24 : last < 45 ? (kind == SS_GREAT ? 4 : 8) : kind == SS_GREAT ? 9 - tall : kind == SS_UP ? 14 - tall : 11, low = kind == SS_FLAT ? 57 : 61, old = low - lroundf(q.prev * amp / 63.f);
  const float dim = night ? 0.5f : 1;
  endX = last;
  int was = -1;
  for (int x = 0; x < W; x++) {
    ground[x] = 63;
    if (kind == SS_FLAT || (x <= last && q.n > 1)) {
      const float f = std::min(x, last) * (q.n - 1.f) / last; const int i = constrain((int)f, 0, std::max(0, q.n - 2));
      const float v = q.n > 1 ? q.v[i] + (q.v[i + 1] - q.v[i]) * (f - i) : q.prev;
      int y = low - lroundf(v * amp / 63); const bool sea = kind == SS_FLAT;
      if (sea) y += lroundf(1.3f * sinf(x * 0.16f - n * 0.13f));
      const uint32_t c = sea ? 0xB4F0FF : v >= q.prev ? STK_UP : STK_DOWN;
      const int top = was < 0 ? y : std::min(y, was + 1);   // steep parts stay one line
      for (int k = y; k < H; k++) {
        const int d = k - y; uint32_t b;
        if (sea) b = (x + (int)(k * 9 + n / 3)) % 17 < 4 && k % 3 == 0 ? 0x50C8FF : mix(0x0A6EDC, 0x052878, d / 8.f);
        else if (v >= q.prev) b = stkHash(x * 5 + k * 131) % 41 == 0 ? (x & 1 ? 0xFFE650 : 0xFF82B4) : mix((x + k * 2) / 7 & 1 ? 0x148C32 : 0x0A6428, 0x04280F, std::min(1.f, d / 16.f));   // grass, with flowers
        else b = mix(k % 5 < 2 ? 0xB43C1E : k % 5 < 4 ? 0x821E14 : 0x500F14, 0x280508, std::min(1.f, d / 18.f));   // red rock
        px(x, k, mix(0, d < 2 ? c : b, dim));
      }
      for (int k = top; k < y; k++) px(x, k, mix(0, c, dim));
      if (was >= 0 && y < was - 1) for (int k = y; k < was; k++) px(x, k, mix(0, c, dim));
      ground[x] = std::min(y, top); was = y;
    }
    if (kind != SS_FLAT && x % 5 < 2) px(x, old, mix(0, 0xFFFFFF, night ? 0.4f : 0.8f));   // the close before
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
static float stkTo(int endX) { return constrain(endX - 19, 0, W - 21); }   // where the buddy stops
// The buddy on its way over the line; returns the column it is at.
static int stkBuddy(const StkQ &q, int kind, bool night, const uint8_t *ground, int endX, uint32_t n) {
  static const char *const ROCKET = "rr.........................." "rrr..wwwwwwwwwwwwwwwww......" "rrrrwwwwwwwwwwwwwwwwwwrrr..." ".rrgwwbbwwwbbwwwbbwwwwrrrrr." ".rrgwwbBwwwbBwwwbBwwwwrrrrrr" "..ggWWWWWWWWWWWWWWWWWWRRRRR." "RRRRWWWWWWWWWWWWWWWWWWRRR..." "RRR...ggggggggggggggg......." "RR..........................";
  static const char *const BOAT = "n..........................nn" "nnnnnnnnnnnnnnnnnnnnnnnnnnnnn" ".wwwwwwwwwwwwwwwwwwwwwwwwwww." "..rrrrrrrrrrrrrrrrrrrrrrrrr.." "...RRRRRRRRRRRRRRRRRRRRRRR...";
  static float by = 0;
  HlIn s; s.outfit = budOutfit(); s.day = true;
  const bool rocket = kind == SS_GREAT, sled = kind == SS_DOWN, boat = kind == SS_FLAT, storm = kind == SS_STORM, ride = rocket || sled || boat;
  const float to = stkTo(endX), from = ride ? -34 : -22, all = std::max(18.f, (to - from) / (ride ? 2.2f : 1.9f)), t = n / all;   // all: steps on the way
  const float x = from + (to - from) * (ride ? 1 - (1 - budClamp(t)) * (1 - budClamp(t)) : budClamp(t));
  const bool there = t >= 1, walk = !there && !ride; const int bx = lroundf(x), k = there ? n - (int)all : 0;   // k: steps since it got there
  if (storm) s.clothes = HC_UMB; else if (q.p >= 1) s.clothes = HC_SHADES;
  int g = 63;
  for (int i = ride ? 0 : 4; i < (ride ? 22 : 16); i++) if (bx + i >= 0 && bx + i < W) g = std::min<int>(g, ground[bx + i]);
  if (rocket) g -= 1 + sin8(n * 5) / 100;
  by = n ? by + (g - by) * 0.4f : g;
  const int foot = lroundf(by); float y = foot - 21 - (rocket ? 6 : sled ? 3 : boat ? 1 : 0);
  int eyes = walk ? BS_WALK_EYES_RIGHT : BS_WALK_EYES, mouth = kind == SS_UP || rocket ? BS_WALK_GRIN : BS_WALK_SMILE; bool air = false;
  if (storm) for (int i = 0; i < W; i += 2) {      // rain, down to the hill or the umbrella
    const int seed = (i * i * 7 + i * 31 + 5) % 23, r = 34 + (int)fmodf(n * 0.04f * (50 + seed) + seed * 7.7f, 34);
    const int top = i >= bx - 3 && i < bx + 23 ? (int)y - 6 + abs(i - bx - 10) / 3 : ground[i];
    if (r < top) { px(i, r, 0x82C8FF); if (r > 34) px(i, r - 1, 0x2A64D2); } else if (r < top + 4 && top > 34) { px(i - 1, top - 1, 0xB4DCFF); px(i + 1, top - 1, 0xB4DCFF); }
  }
  if (rocket && !night) stkFireworks(k, ground);
  if (there && k > 2) {
    if (night) s.sleep = k > 5;
    else if (storm) { mouth = k % 60 < 30 ? BS_WALK_WAVY : BS_WALK_OH; eyes = k % 70 > 55 ? BS_WALK_EYES_SHUT : k % 70 > 30 ? BS_WALK_EYES_UP : BS_WALK_EYES; }
    else if (boat) { mouth = BS_WALK_WHISTLE; if (k % 60 < 4) eyes = BS_WALK_EYES_BLINK; else if (k % 60 > 34) eyes = BS_WALK_EYES_RIGHT; }
    else if (rocket) eyes = BS_WALK_EYES_HAPPY;
    else if (kind == SS_UP) { const float j = fabsf(sinf(k * 0.17f)); y -= (s.outfit >= 0 ? 2 : 4) * j; air = j > 0.5f; eyes = BS_WALK_EYES_HAPPY; }
    else { mouth = BS_WALK_WAVY; eyes = k % 50 < 4 ? BS_WALK_EYES_BLINK : k % 50 > 28 ? BS_WALK_EYES_UP : BS_WALK_EYES; }
  } else if (sled) mouth = BS_WALK_OH;
  if (s.sleep) { eyes = BS_WALK_EYES_BLINK; mouth = n % 50 < 25 ? BS_WALK_SMILE : BS_WALK_OH; }
  auto dot = [&](int X, int Y, uint32_t c) { if (X >= 0 && X < W && Y >= SKY0 && Y < ground[X]) px(X, Y, c); };
  if (rocket && !(night && there)) {               // its smoke and flame
    for (int i = 5; i >= 0; i--) { const int X = bx - 14 - i * 7 - (n * 2) % 7; if (X > -4 && X < W) stkDisc(X, std::min(foot, (int)ground[std::max(0, X)]) - 5 + stkHash(i + n / 4) % 3, 3.4f - i * 0.4f, mix(0xC8C8E6, 0x28145A, i / 6.f), SKY0); }
    const int f = 9 + stkHash(n / 2) % 5;
    for (int i = 0; i < f; i++) { const int w = (f - i) * 3 / f; for (int j = -w; j <= w; j++) dot(bx - 5 - i, foot - 5 + j, i < 3 ? 0xFFFFC8 : i < f * 2 / 3 ? (abs(j) == w ? 0xFF8C14 : 0xFFDC32) : 0xFF4614); }
  }
  if (sled && !there) for (int i = 0; i < 9; i++) { const int d = (n * 2 + i * 5) % 18; dot(bx - 1 - d, foot - 1 - (int)(d * (0.2f + i * 0.08f) * (1 - d / 26.f)), i & 1 ? 0xFFB478 : 0xC85A32); }   // dust
  const int fx = bx > 8 ? bx - 4 : bx + 24;
  if (kind == SS_UP && !night && k > 3 && fx < W) {   // its flag
    const int h = lroundf(17 * budSpring((k - 3) * 0.05f)), base = ground[fx];
    for (int r = 0; r < h; r++) for (int i = -1; i <= 1; i++) px(fx + i, base - r, i ? 0 : 0xE6EBFF);
    if (h > 8) for (int i = 1; i < 12; i++) { const int o = lroundf(1.2f * sinf(i * 0.7f + n * 0.35f) * i / 11), X = fx > bx ? fx + i : fx - i, w = 7 - i / 3; for (int r = -1; r <= w; r++) if (X >= 0 && X < W) px(X, base - h + 1 + r + o + i / 6, r < 0 || r == w ? 0 : i > 3 && i < 7 ? 0xFFFFFF : 0x1EDC5A); }
  }
  if (night && !ride && k > 0 && fx < W) {         // its campfire
    const int base = ground[fx], f = 5 + stkHash(n / 3) % 3;
    for (int r = 0; r < f; r++) { const int w = r < 2 ? 2 : r < 4 ? 1 : 0, o = r > 2 ? (int)(n / 4 + r) % 3 - 1 : 0; for (int i = -w; i <= w; i++) px(fx + i + o, base - 2 - r, r < 2 && !i ? 0xFFFFB4 : r < 3 ? 0xFFC828 : 0xFF5014); }
    for (int i = -3; i <= 3; i++) px(fx + i, base - 1, 0x8C4B1E);
    const int e = n % 24; px(fx + (e / 5 & 1), base - 8 - e / 2, e < 16 ? 0xFF7814 : 0x5A1E0A);
  }
  hl.n = n; hl.walk = walk;
  ww.light = night ? 0.7f : 1;
  wwWhole = true;
  if (boat) for (wwPass = 0; wwPass < 2; wwPass++) {   // the sail
    for (int r = 0; r < 26; r++) wwPut(bx - 2, foot - 4 - r, 0xC87832, true, ww.light);
    for (int r = 0; r < 19; r++) for (int i = 0; i <= r * 12 / 18; i++) wwPut(bx - 4 - i, foot - 28 + r, (r / 4) & 1 ? 0xFF5A28 : 0xFFFFFF, true, ww.light);
  }
  hlBuddy(s, bx, lroundf(y), eyes, mouth, walk, air);
  wwWhole = true; ww.light = night ? 0.7f : 1;
  if (ride) for (wwPass = 0; wwPass < 2; wwPass++) wpArt(rocket ? ROCKET : sled ? WP_SLED : BOAT, rocket ? 28 : sled ? 24 : 29, bx - (rocket ? 4 : sled ? 1 : 4), foot - (rocket ? 9 : sled ? 5 : 3));
  wwWhole = false;
  if (sled && !night && k > 14) { const int d = k % 34; if (d < 16) { const int dx = bx - 2, dy = lroundf(y) + 3 + d / 3; px(dx, dy, 0x82C8FF); px(dx, dy + 1, 0xDCF0FF); px(dx, dy + 2, 0x82C8FF); } }   // a drop of sweat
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
  if (it.effect == 0) stkSky(kind, night, n, endX);
  stkHill(q, kind, night, ground, endX, n);
  const int at = stkWalks() ? stkBuddy(q, kind, night, ground, endX, n) : W;
  if (!stkWalks() && kind == SS_GREAT && !night) stkFireworks(n - 18, ground);
  label(q.name, 1, 0, th().acc);
  { const String t = stkAsOf(q, W - 6 - labelW(q.name), hlLineW); FineMask fm; hlLine(t, W - 1 - hlLineW(t), 1, th().dim); }
  setFont(9); const int pw = textWidth(q.pct);
  printAt(q.pct, W - 1 - pw + lroundf(50 * (1 - budSpring(n * 0.045f))), 11 + pjf->cap, c);
  const int cw = hlLineW(q.chg); const bool under = stkTo(endX) - cw - 8 > 8;   // the change is under the price, unless the buddy ends there
  if (!under || at > cw + (kind == SS_FLAT ? 18 : 6)) { FineMask fm; stkEdged(q.chg, under ? 2 : W - 2 - cw, under ? 31 : 25, mix(c, 0xFFFFFF, 0.35f)); }   // (once it is past)
  setFont(isPJ(it.font) ? 10 : 2);
  if (textWidth(q.price) > W - 6 - pw) setFont(9);
  stkPrice(it, q.price, n);
}

// ---------- The item ----------
static void stkPlay(const ShowItem &it, const std::vector<StkQ> &q, bool board, bool each) {
  SmallView sv;
  pjLabels = isPJ(it.font);
  effectInit(it); FxGuard fxg;
  const int N = q.size();
  if (N < 2 || smOn()) { board = false; each = true; }
  const int pages = board ? (N + STK_ROWS - 1) / STK_ROWS : 0, all = pages + (each ? N : 0);
  uint32_t frame = 0; const uint32_t own = it.sec ? std::max<uint32_t>(3000, it.sec * 1000UL / all) : 0;
  const uint8_t bud = smOn() && smTall() ? budPick(false) : 0;   // two P5: the buddy looks in, once over the first ones
  const uint32_t first = millis();
  shownValid = false;
  for (int k = 0; k < all; k++) {
    const uint32_t start = millis(), per = own ? own : k < pages ? STK_BOARD : STK_EACH;
    for (uint32_t n = 0; millis() - start < per || (k == all - 1 && wxHold(millis() - start - per)); n++) {
      const uint32_t t0 = millis();
      paintBackground(it, frame++);
      if (smOn()) { smStock(it, q[k], t0 - start, per); if (smTall()) budDraw(bud, t0 - first); }
      else if (k < pages) { const int from = k * N / pages; stkBoard(it, q, from, (k + 1) * N / pages - from, n); }
      else stkOne(it, q[k - pages], n);
      pushCanvas();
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
  for (int a = 0; a < (int)it.extra.length();) {
    int e = it.extra.indexOf(',', a); if (e < 0) e = it.extra.length();
    String sym = it.extra.substring(a, e); sym.trim(); a = e + 1;
    if (sym.isEmpty()) continue;
    sym += "\t";
    int at = body.startsWith(sym) ? 0 : body.indexOf("\n" + sym); if (at < 0) continue;
    if (at) at++;
    int end = body.indexOf('\n', at); if (end < 0) end = body.length();
    StkQ s; if (stkRead(body.substring(at, end), s)) q.push_back(s);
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
    "S\tDOW\t48710\t-20\t-0.04\t\t%ld\tc\t100\tVXZ]`cfiklonlifdba^\\[YXVUTRQPONMLJEA"};
  std::vector<StkQ> q;
  for (int i = k == 110 ? 0 : k - 111; i < (k == 110 ? 5 : k - 110); i++) {
    char l[160]; snprintf(l, sizeof(l), DAY[i], (long)(time(nullptr) - 300 - (i == 4 && k != 110 ? 2 * 86400L : 0)));
    StkQ s; if (stkRead(l, s)) { if (k == 110) s.closed = false; q.push_back(s); }
  }
  ShowItem it; it.type = 's'; it.fg = th().main; it.font = 11; it.sec = 7;
  stkPlay(it, q, k == 110, k != 110);
  return true;
}
