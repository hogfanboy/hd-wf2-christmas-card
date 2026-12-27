// ---------- Stocks: all of them on one screen, then each one with the buddy walking its day ----------
// A stocks item plays (128x64 picture):
//   the board   up to five on a screen: name, today's line, change in percent (2 or 3 of them: the price too)
//   each one    name, price, change, and today's prices as a hill: green above the close before, red below it (the dotted
//               line). The weather buddy walks up to now: over +2 % confetti, over +1 % shades, up it hops, down it
//               worries, below -2 % it rains on its umbrella; the price is from an earlier day (weekend) = it sleeps.
// Every price says when it was made (stkAsOf): "AS OF 2:45 PM" while it trades, "TODAY'S CLOSE", "FRI CLOSE".
// Option view=board|each (show.ino): only one of the two. One symbol has no board. Walls of 256x128 LEDs and "No buddy":
// the same without the buddy, the hill gets its room. Small walls draw one symbol at a time (xsmall.ino smStock).
// The quotes come from the website (online.ino marketGet, tools/build-feeds.mjs). POST /api/buddy?k=110 board, 111..115
// one made-up day each: big day, up, down, stormy, weekend. The app draws the same in web/app/9-stocks.js.
static const uint32_t STK_UP = 0x30DC6E, STK_DOWN = 0xFF4650;
static const uint32_t STK_EACH = 4500, STK_BOARD = 5000;   // ms on the panel when the item has no time of its own
static const int STK_ROWS = 5;                    // symbols on one board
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
static void stkSpark(const StkQ &q, int x0, int w, int top, int h, uint32_t c) {   // today's line, small
  if (q.n < 2 || w < 8) return;
  const uint32_t dim = mix(0, c, 0.22f);
  int last = -1;
  for (int x = 0; x < w; x++) {
    const float f = x * (q.n - 1.f) / (w - 1); const int i = std::min<int>(q.n - 2, f);
    const int y = top + h - 1 - lroundf((q.v[i] + (q.v[i + 1] - q.v[i]) * (f - i)) * (h - 1) / 63);
    for (int k = y + 1; k < top + h; k++) px(x0 + x, k, dim);
    for (int k = last < 0 ? y : std::min(y, last); k <= (last < 0 ? y : std::max(y, last)); k++) px(x0 + x, k, c);
    last = y;
  }
}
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
static void stkBoard(const ShowItem &it, const std::vector<StkQ> &q, int from, int n) {
  const StkQ *one = stkSameTime(q);
  label("STOCKS", 1, 0, th().acc);
  if (one) { const String t = stkAsOf(*one, 80, hlLineW); FineMask fm; hlLine(t, W - 1 - hlLineW(t), 1, th().dim); }
  const bool two = n < 3, tall = n < 4;            // tall: room for the price under the name; two: and for bigger names
  const int rh = two ? 26 : tall ? 18 : n == 4 ? 13 : 11, y0 = 65 - n * rh, mid = tall ? 8 : 3;   // mid: the row of a line's middle
  auto wide = [&](const String &t) { return two ? labelW(t) : hlLineW(t); };
  int nameW = 0, pctW = 0;
  for (int i = from; i < from + n; i++) {
    nameW = std::max(nameW, std::max(wide(two ? q[i].name : stkShort(q[i].name)), tall ? hlLineW(q[i].price) : 0));
    if (tall) setFont(9); else labelFont();
    pctW = std::max(pctW, textWidth(q[i].pct));
  }
  const int sx = nameW + 5, sw = W - 1 - pctW - 4 - sx;
  for (int i = from; i < from + n; i++) {
    const StkQ &s = q[i]; const int y = y0 + (i - from) * rh + (two ? 4 : n == 4 ? 2 : 0); const uint32_t c = stkColor(s);
    const uint32_t ink = it.rainbow ? hsv((millis() / 4 + i * 240) % 1536) : it.fg;
    if (two) label(s.name, 1, y - 1, ink); else { FineMask fm; hlLine(stkShort(s.name), 1, y, ink); }
    if (tall) { FineMask fm; hlLine(s.price, 1, y + 9 + two, th().dim); }
    if (one || !s.at) stkSpark(s, sx + std::max(0, sw - 40), std::min(sw, 40), y + mid - (tall ? 7 : 4), tall ? 14 : 8, c);
    else { const String t = stkAsOf(s, sw, hlLineW); FineMask fm; hlLine(t, sx + sw - hlLineW(t), y + mid - 3, th().dim); }   // not all from the same time: each says its own
    if (tall) { setFont(9); printAt(s.pct, W - 1 - textWidth(s.pct), y + mid - 5 + pjf->cap, c); }
    else label(s.pct, W - 1 - labelW(s.pct), y - 1 + !pjLabels, c);
  }
}

// ---------- One of them ----------
static bool stkWalks() { return hlOn() && !noBuddy; }   // the buddy is there
static void stkHill(const StkQ &q, uint8_t *ground, int &endX, uint32_t n) {
  const int last = std::max(14, 127 * q.part / 100), amp = !stkWalks() ? 28 : last < 45 ? 6 : 11, old = 62 - lroundf(q.prev * amp / 63.f);
  endX = last;
  int was = -1;
  for (int x = 0; x < W; x++) {
    ground[x] = 63;
    if (x <= last && q.n > 1) {
      const float f = x * (q.n - 1.f) / last; const int i = std::min<int>(q.n - 2, f);
      const float v = q.v[i] + (q.v[i + 1] - q.v[i]) * (f - i);
      const int y = 62 - lroundf(v * amp / 63); const uint32_t c = v >= q.prev ? STK_UP : STK_DOWN;
      const int top = was < 0 ? y : std::min(y, was + 1);   // steep parts stay one line
      for (int k = y; k < H; k++) px(x, k, k < y + 2 ? c : mix(0, c, k < old ? 0.38f : 0.17f));
      for (int k = top; k < y; k++) px(x, k, c);
      if (was >= 0 && y < was - 1) for (int k = y; k < was; k++) px(x, k, c);
      ground[x] = std::min(y, top); was = y;
    }
    if (x % 5 < 2) px(x, old, ground[x] <= old && x <= last ? 0xC8DCD2 : 0x6E7382);   // the close before
  }
  if (!q.closed) {                                 // now
    const float g = 0.55f + 0.45f * sin8(n * 9) / 255.f; const uint32_t c = mix(0, 0xFFFFFF, g);
    for (int k = -1; k <= 1; k++) { px(std::min(W - 2, last) + k, was, c); px(std::min(W - 2, last), was + k, c); }
  }
}
static float stkTo(int endX) { return constrain(endX - 19, 0, W - 21); }   // where the buddy stops
static void stkBuddy(const StkQ &q, const uint8_t *ground, int endX, uint32_t n, float way, int clear) {   // way: how far it walks; clear: no weather over the first columns
  static float by = 0;
  HlIn s; s.outfit = budOutfit(); s.day = true;
  const float pace = 1.5f, to = stkTo(endX), x = std::min(to, to - way + n * pace);
  const bool walk = x < to; const int bx = lroundf(x), k = walk ? 0 : n - (int)(way / pace);   // k: steps since it got there
  const bool storm = q.p <= -2, flat = fabsf(q.p) < 0.05f;
  if (storm) s.clothes = HC_UMB; else if (q.p >= 1) s.clothes = HC_SHADES;
  int g = 63;
  for (int i = 4; i < 16; i++) if (bx + i >= 0 && bx + i < W) g = std::min<int>(g, ground[bx + i]);
  by = n ? by + (g - 21 - by) * 0.5f : g - 21;
  float y = by; int eyes = walk ? BS_WALK_EYES_RIGHT : BS_WALK_EYES, mouth = q.up && !flat ? BS_WALK_GRIN : BS_WALK_SMILE; bool air = false;
  if (storm) for (int i = 0; i < W; i += 2) {      // rain, down to the hill or the umbrella
    if (i < clear) continue;
    const int seed = (i * i * 7 + i * 31 + 5) % 23, r = 28 + (int)fmodf(n * 0.04f * (40 + seed) + seed * 7.7f, 40);
    const int top = i >= bx - 3 && i < bx + 23 ? (int)y - 6 + abs(i - bx - 10) / 3 : ground[i];
    if (r < top) { px(i, r, 0x82C8FF); if (r > 28) px(i, r - 1, 0x2A64D2); } else if (r < top + 4 && top > 28) { px(i - 1, top - 1, 0xB4DCFF); px(i + 1, top - 1, 0xB4DCFF); }
  }
  if (!walk && k > 2) {
    if (stkOld(q)) s.sleep = k > 8;
    else if (storm) { mouth = k % 60 < 30 ? BS_WALK_WAVY : BS_WALK_OH; eyes = k % 70 > 55 ? BS_WALK_EYES_SHUT : k % 70 > 30 ? BS_WALK_EYES_UP : BS_WALK_EYES; }
    else if (flat) { mouth = BS_WALK_WHISTLE; if (k % 60 < 4) eyes = BS_WALK_EYES_BLINK; else if (k % 60 > 34) eyes = BS_WALK_EYES_RIGHT; }
    else if (q.up) { const float j = fabsf(sinf(k * 0.17f)); y -= (s.outfit >= 0 ? 2 : q.p >= 2 ? 6 : 4) * j; air = j > 0.5f; eyes = BS_WALK_EYES_HAPPY; }
    else { mouth = BS_WALK_WAVY; eyes = k % 50 < 4 ? BS_WALK_EYES_BLINK : k % 50 > 28 ? BS_WALK_EYES_UP : BS_WALK_EYES; }
  }
  if (s.sleep) { eyes = BS_WALK_EYES_BLINK; mouth = n % 50 < 25 ? BS_WALK_SMILE : BS_WALK_OH; }
  if (q.p >= 2 && !stkOld(q) && k > 2) for (int i = 0; i < 30; i++) {   // confetti
    const int f = k + i * 23 % 64, cx = i * 37 % W + ((f / 6 + i) & 1), cy = 28 + (k * (5 + i % 3) / 8 - i * 11 % 40);
    if (cy < 28 || cx < clear || cy >= ground[constrain(cx, 0, W - 1)]) continue;
    const uint32_t c = WW_PARTY[1][i % 3]; px(cx, cy, c); if ((f / 4 + i) & 1) px(cx + 1, cy, c); else px(cx, cy + 1, c);
  }
  hl.n = n; hl.walk = walk;
  hlBuddy(s, bx, lroundf(y), eyes, mouth, walk, air);
  if (!q.up && !flat && !storm && !s.sleep && !noBuddy && k > 14) {   // a drop of sweat
    const int d = k % 34; if (d < 16) { const int dx = bx - 2, dy = lroundf(y) + 3 + d / 3; px(dx, dy, 0x82C8FF); px(dx, dy + 1, 0xDCF0FF); px(dx, dy + 2, 0x82C8FF); }
  }
}
static void stkOne(const ShowItem &it, const StkQ &q, uint32_t n) {
  const uint32_t c = stkColor(q);
  uint8_t ground[W]; int endX;
  stkHill(q, ground, endX, n);
  label(q.name, 1, 0, th().acc);
  { const String t = stkAsOf(q, W - 6 - labelW(q.name), hlLineW); FineMask fm; hlLine(t, W - 1 - hlLineW(t), 1, th().dim); }
  setFont(9); const int pw = textWidth(q.pct);
  printAt(q.pct, W - 1 - pw, 11 + pjf->cap, c);
  const int cw = hlLineW(q.chg); const float way = stkTo(endX) - cw - 6; const bool under = stkWalks() && way > 20;   // the change is under the price, unless the buddy needs the place
  { FineMask fm; hlLine(q.chg, under ? 1 : W - 1 - cw, under ? 31 : 24, c); }
  setFont(isPJ(it.font) ? 10 : 2);
  if (textWidth(q.price) > W - 6 - pw) setFont(9);
  drawText(q.price, 1, textBaseline(curFont, 11, 17), it, millis());
  if (stkWalks()) stkBuddy(q, ground, endX, n, under ? std::min(63.f, way) : 63, under ? cw + 3 : 0);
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
      else if (k < pages) { const int from = k * N / pages; stkBoard(it, q, from, (k + 1) * N / pages - from); }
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
