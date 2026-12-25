// ---------- Rain or snow on the way: the buddy walks the next 2 hours ----------
// The screen for the next 2 hours by quarters, only on when rain or snow is coming (rainSoon, weather.ino). On top how
// long it still takes ("RAIN IN 35 MIN", or "DRY IN 25 MIN" when it already rains), below the time it starts and the time
// it is dry again, each under its own spot. Between them the scene of the 12 hours (wxwalk.ino, wwF.soon) with up to 8
// quarters of 16 LEDs: the clouds hang where the rain will be, the bars show how hard. The buddy strolls along whistling,
// the first drop lands on its head and it opens the umbrella, it jumps into the puddles, and when it is dry again by day
// there is a rainbow. In snow it puts on its hat, catches a flake with its tongue and kicks a snowball. It never stops
// walking for any of it: about 7 seconds.
static const uint32_t WS_RAIN = 0x5AB4FF, WS_SNOW = 0xE6F0FF, WS_GOLD = 0xFFDC46;
static int8_t wsFrom, wsTo;                        // the first wet quarter, the first dry one after it (-1 = none)
static int16_t wsT0;                               // when the first quarter starts, minutes after midnight
static void wsSlots() {                            // the quarters that aren't over yet
  int now = nowMin(), n = 0;
  wsFrom = wsTo = -1; wsT0 = now;
  for (int i = 0; i < wx.mnN && n < 8; i++) {
    int end = wx.mn0 + 15 * i - now;               // each step is the 15 minutes before its time
    if (end < -720) end += 1440; else if (end > 720) end -= 1440;
    if (end <= 0) continue;
    if (!n) wsT0 = (now + end + 1425) % 1440;
    int k = constrain(((wsT0 + 15 * n + 7 - wx.hr0 * 60 + 2880) % 1440) / 60, 0, std::max(0, wx.hrN - 1));   // its hour
    bool wet = wx.mnRain[i] >= 0.1f, hr = wx.hrN > 0;
    float rate = wx.mnRain[i] * 4;                 // mm per hour
    int sky = hr ? wgKind(wx.hrCode[k], wx.hrT[k], wx.hrPop[k]) : WX_CLOUD;
    wwF.t[n] = hr ? wx.hrT[k] : wx.temp; wwF.day[n] = hr ? wx.hrDay[k] : wx.day;
    wwF.pop[n] = wet ? 90 : 0; wwF.lvl[n] = rate < 2.5f ? 0 : rate < 7.6f ? 1 : 2;
    wwF.bar[n] = wet ? std::max(4, wxRainBar(i, 15)) : 0;
    wwF.kind[n] = !wet ? (wwIsWet(sky) ? WX_CLOUD : sky) : wx.mnSnow[i] > 0 ? WX_SNOW : hr && wx.hrCode[k] >= 95 ? WX_STORM : WX_RAIN;
    if (wet && wsFrom < 0) wsFrom = n;
    if (!wet && wsFrom >= 0 && wsTo < 0) wsTo = n;
    n++;
  }
  if (!n) { wwF.t[0] = wx.temp; wwF.day[0] = wx.day; wwF.kind[0] = WX_CLOUD; wwF.pop[0] = wwF.bar[0] = 0; n = 1; }
  wwF.n = n;
}
static void wsPlan() {                             // whistles while it is dry, jumps into puddles (wave), kicks a snowball
  for (int h = 0; h < wwF.n; h++) {
    int k = wwKind(h);
    if (!wwIsWet(k) && (wsFrom < 0 || h < wsFrom) && wwF.day[h]) ww.whistle |= 1 << h;
    if (k == WX_RAIN && ((h - wsFrom) % 2 == 1 || wsTo == wsFrom + 1)) ww.wave |= 1 << h;
    if (k == WX_SNOW && h > wsFrom) ww.kick |= 1 << h;
  }
}
static uint32_t wsColor(int h) {                   // a bar: how hard it rains
  static const uint32_t C[] = {0x2878D2, 0x46AAFF, 0x96E1FF};
  return wwKind(h) == WX_SNOW ? 0xAAC8F0 : C[wwF.lvl[h]];
}
// The clouds stay over their own quarters (a to b), so the edge of the rain is easy to see: big ones side by side,
// swaying a little, darker ones looking out behind them.
static void wsClouds(int a, int b) {
  static const uint8_t ID[] = {1, 2, 0, 2, 1, 3};
  int n = std::max(1, (b - a + 6) / 21); float t = ww.n * 0.04f, step = (b - a) / (float)n;
  memset(wwFade, 255, sizeof(wwFade));
  auto one = [&](int id, float mid, int y, float sway, float dim) {
    int w = WW_SHAPE[id].w, x = lroundf(mid - w / 2.0f + sway);
    if (a > 0) x = std::max(x, a - 3);
    if (b < W) x = std::min(x, b + 3 - w);
    wwCloud(id, x, y, dim);
  };
  for (int i = 0; i + 1 < n || !i; i++) one(i % 2 ? 1 : 0, a + step * (i + 1), 12, 2 * sinf(t * 0.4f + i * 2 + 1), 0.42f);
  for (int i = 0; i < n; i++) one(ID[(i + a) % 6], a + step * (i + 0.5f), 15 + i % 2, 1.6f * sinf(t * 0.6f + i * 1.7f), 1);
}
static bool wsDryEnd() { return wsTo >= 0 && !wwIsWet(wwKind(wwLast())); }
static float wsEndX() { return wsDryEnd() ? constrain((wwEdge(wsTo) + W) / 2.0f + 4, 40.f, 115.f) : 110; }   // the middle of the rainbow
static void wsWalk() {                             // one step
  float per = W / (float)wwF.n; int h = wwHour();
  ww.h += WW_STEP / per; ww.x = wwX(ww.h);
  if (ww.x >= 146) { wwPhase(WW_DONE); return; }
  if (ww.hop == 11) ww.hx = ww.x;
  if (ww.phase == WW_DRIP) { if (ww.j >= 17) { wwPhase(WW_WALK); wwInto(); } return; }
  if (ww.phase == WW_CATCH && ww.j >= 40) wwPhase(WW_WALK);
  if (ww.i < wwF.n) {
    bool was = wwIsWet(ww.kind[ww.i - 1]), wet = wwIsWet(ww.kind[ww.i]);
    // the first drop as its nose reaches the rain; it folds the umbrella when all of it is out
    if (ww.h >= ww.i - 0.5f + (wet && !was ? -10 / per : was && !wet ? std::min(12, 111 - wwEdge(ww.i)) / per : 0)) {
      if (wet && !was && !ww.dripped) { ww.dripped = true; wwPhase(WW_DRIP); } else wwInto();
      return;
    }
  }
  if (ww.wave >> h & 1 && ww.h > h - 0.25f && ww.sky == WX_RAIN && !ww.hop) { ww.wave &= ~(1 << h); ww.hop = 24; }
  if (ww.phase == WW_WALK && ww.sky == WX_SNOW && !ww.caught && ww.h > ww.i - 1 + 0.2f) { ww.caught = true; wwPhase(WW_CATCH); return; }
  if (ww.phase != WW_END && !ww.hop && ww.x >= wsEndX() - 10) { ww.rainbow = wsDryEnd() && wwKind(wsFrom) != WX_SNOW && wwF.day[wwLast()]; wwPhase(WW_END); }
}
static void wsRainbow() {                          // grows from the left foot to the right one, over the buddy
  static const uint32_t C[] = {0xFF1E28, 0xFF8200, 0xFFE100, 0x1EDC3C, 0x1E8CFF, 0xA03CFF};
  if (!ww.rainbow) return;
  float to = ww.phase == WW_END ? ww.j / 22.0f : 1; int cx = lroundf(wsEndX());
  bool sun = ww.kind[wwLast()] == WX_SUN; int dry = wwEdge(wsTo), sx = std::max((dry + W) / 2, W - 9);   // room for the sun
  for (int y = WW_TOP; y < WW_FLOOR - 1; y++) for (int x = std::max(0, cx - 36); x <= std::min(W - 1, cx + 36); x++) {
    float dx = x - cx, dy = WW_FLOOR - 1 - y, r = sqrtf(dx * dx + dy * dy);
    if (sun && x > sx && cx > W - 34) continue;    // no sliver of it beyond the sun
    if ((x < dry && y > WW_FLOOR - 17) || (sun && (x - sx) * (x - sx) + (y - 21) * (y - 21) < 115)) continue;
    int k = (int)floorf((34.5f - r) / 1.6f);
    if (k >= 0 && k < 6 && (atan2f(dy, -dx) / PI) <= to) wwDot(x, y, C[k]);
  }
}
static void wsSplash() {
  if (ww.hop && ww.hop <= 11) for (int i = 0; i < 12; i++) {   // out of the puddle to both sides, big drops
    float q = 11.5f - ww.hop, d = 8 + i / 2 + q * (0.5f + i / 2 * 0.2f), up = q * (3.6f - i / 2 * 0.3f) - q * q * 0.33f;
    int x = lroundf(ww.hx + (i & 1 ? d : -d)), y = WW_FLOOR - 1 - lroundf(up);
    if (up >= 0) for (int k = 0; k < 4; k++) wwDot(x + (k & 1), y + k / 2, k ? 0xBEE6FF : 0xFFFFFF);
  }
}
static void wsExtras(int bx) {                     // the first drop or flake, the one it catches, splashes
  if (noBuddy) return;
  bool snow = wsFrom >= 0 && wwKind(wsFrom) == WX_SNOW; int j = ww.j, top = WW_FLOOR - 21;
  auto flake = [](int x, int y) { static const uint8_t F[] = {0x15, 0x0E, 0x1F, 0x0E, 0x15}; for (int r = 0; r < 5; r++) for (int c = 0; c < 5; c++) if (F[r] >> c & 1) wwDot(x + c - 2, y + r - 2, 0xFFFFFF); };
  if (ww.phase == WW_DRIP) {
    if (j < 9) {
      int y = top - 10 + j;
      if (snow) flake(bx + 2, y);
      else for (int r = 0; r < 5; r++) for (int c = -(r > 1); c <= (r > 1); c++) wwDot(bx + 2 + c, y - 4 + r, r == 2 && c < 0 ? 0xFFFFFF : 0x50AAFF);
    } else if (j < 17) for (int i = -3; i <= 3; i++) if (i) {
      float q = j - 8; wwDot(bx + 2 + lroundf(i * q * 0.6f), top - 1 - lroundf(q * (1.6f - abs(i) * 0.25f) - q * q * 0.17f), snow ? 0xFFFFFF : 0x8CD2FF);
    }
    if (j > 9) for (int r = 0; r < 9; r++) for (int c = 0; c < 2; c++) if (r != 6) wwDot(bx + 14 + c, top - 1 + r - (j < 12), WS_GOLD);
  }
  if (ww.phase == WW_CATCH && j < 25) flake(bx + lroundf(3 * sinf(j * 0.35f) * (1 - j / 25.0f)), top - 6 + j * 19 / 25);
  wsSplash();
}
// The two lines of text: big on top, the times below.
static void wsTop() {
  bool snow; int ends, m = rainSoon(&snow, &ends); String a, b;
  auto r5 = [](int v) { return String(std::max(5, (v + 2) / 5 * 5)); };
  uint32_t c = snow ? WS_SNOW : WS_RAIN;
  if (m > 0) { a = snow ? "SNOW IN " : "RAIN IN "; b = r5(m); }
  else if (m == 0 && ends > 0 && snow && wsTo > 0) { a = "SNOW ENDS "; b = wsClock(wsTo); }
  else if (m == 0 && ends > 0) { a = "DRY IN "; b = r5(ends); }
  else { a = snow ? "SNOWING NOW" : "RAINING NOW"; }
  setFont(9);
  String e = b.length() && b.indexOf(':') < 0 ? " MIN" : "";
  int x = (W - textWidth(a + b + e)) / 2, y = pjf->cap;
  x = printAt(a, x, y, c); x = printAt(b, x, y, WS_GOLD); printAt(e, x, y, c);
}
static String wsClock(int slot) {                  // "3:15" (no AM or PM: it is within 2 hours) or "15:15"
  String s = hhmm((wsT0 + 15 * slot) % 1440); int sp = s.indexOf(' ');
  return sp > 0 ? s.substring(0, sp) : s;
}
static int wsW(const String &s) { int w = -1; for (unsigned i = 0; i < s.length(); i++) w += wgChar(s[i], 0, 0, 0, false); return w; }
static void wsTimes() {
  int from = wsFrom < 0 ? 0 : wsFrom;
  String a = from ? wsClock(from) : "NOW", b = wsTo > 0 ? "DRY " + wsClock(wsTo) : "";
  bool snow = wsFrom >= 0 && wwKind(wsFrom) == WX_SNOW;
  if (wsTo > 0 && snow) b = (from ? "ENDS " : "") + wsClock(wsTo);
  int wa = wsW(a), wb = b.length() ? wsW(b) : 0, xa = wwEdge(from), xb = W - wb;
  int ca = constrain(xa, wa / 2, W - 1 - wa / 2);
  if (wb) {
    int cb = constrain(wwEdge(wsTo), wb / 2, W - 1 - wb / 2);
    ca = std::min(ca, std::max(wa / 2, cb - wb / 2 - 5 - (wa - wa / 2)));
    cb = std::max(cb, ca + wa / 2 + 5 + wb / 2);
    wgSmall(b, cb, 56, WS_GOLD); xb = cb - wb / 2;
  } else if (from < wwF.n - 2) { String z = wsClock(wwF.n); wgSmall(z, W - 1 - wsW(z) / 2, 56, WG_LABEL); }
  wgSmall(a, ca, 56, snow ? WS_SNOW : WS_RAIN);
  if (from && ca - wa / 2 > 22) wgSmall("NOW", 8, 56, WG_LABEL);
}
static void drawRainWalk(const ShowItem &, uint32_t, uint32_t ms) {
  wwPlay(ms);
  wsRainbow();
  wwSky();
  wwBars();
  wwBuddyScene();
  wwWeather();
  wsExtras(lroundf(ww.x));
  wsTop();
  wsTimes();
}
// The nudge breaks into the show: what is on the panel runs down like water (drifts down like snow) in narrow strands,
// each at its own speed, and the rain screen follows. About a second; it only needs the canvas. true = interrupted.
static bool wsWash(bool snow) {
  uint8_t gone[W / 2] = {0};                       // how far each strand (2 LEDs wide) has come down
  bool all = false;
  for (int k = 1; !all; k++) {
    all = true;
    for (int g = 0; g < W / 2; g++) {
      int seed = (g * g * 7 + g * 13 + g / 5 * 11) % 17;
      float q = std::max(0.f, k - seed * 0.45f);
      int to = std::min<int>(H, lroundf(snow ? q * 3.6f : q * q * 0.2f + q)), d = to - gone[g];
      all &= to >= H;
      if (d <= 0) continue;
      gone[g] = to;
      for (int y = H - 1; y >= 0; y--) for (int x = 2 * g; x < 2 * g + 2; x++) {
        if (y >= to) memcpy(canvas[y][x], canvas[y - d][x], 3);
        else memset(canvas[y][x], 0, 3);
      }
      if (to < H) for (int x = 2 * g; x < 2 * g + 2; x++) for (int i = 1; i < 4; i++) px(x, to - i, i > 2 ? (snow ? 0x8296BE : 0x1E50AA) : snow ? 0xFFFFFF : 0x64BEFF);
    }
    pushCanvas();
    if (waitMs(40)) return true;
  }
  return false;
}
// ---------- The nudge: rain or snow is close, so its screen breaks into the show once ----------
// Before each show item loop() asks wsNudge(): when rain or snow starts within 30 minutes (and it is more than a trace), its
// screen plays right away, with a soft chime on boards with a speaker (mute silences it). Once per rain: showers less than
// WS_GAP apart count as one, and so does a rain whose start moves in the forecast. Not at night: the night hours from Settings, or 10 pm
// to 6 am when none are set. It watches the town of the show's first weather item with the "rainsoon" screen; option
// "nonudge" there turns it off. It uses the forecast that item has already brought and never waits or interrupts a picture
// or video. Rain that is falling already doesn't nudge.
static const int WS_LEAD = 30;                     // minutes ahead
static const int WS_GAP = 90;                      // minutes dry before a rain counts as a new one
static const float WS_TRACE = 0.3f;                // mm in the coming 2 hours: less isn't worth it
static void wsShow(bool nudge) {
  bool snow; int ends;
  rainSoon(&snow, &ends);
  if (nudge) {
    soundNudge();
    if (oneOn() && oneNudge()) return;             // two panels as one picture: the radar beside the time (xone.ino)
    if (!wallSmall() && !(HAS_FINE && wallFine()) && wsWash(snow)) return;
  }
  ShowItem it; it.type = 'w'; it.sec = wwOn() ? 1 : 10; it.font = 12; it.effect = FX_NONE; it.fg = th().main;
  uint32_t frame = 0;
  SmallView sv;                                    // small walls: LED by LED
  effectInit(it); pjLabels = true;
  if (wwOn()) { wxMinMs = wwMs(it.sec, false, true); wxScreen(it, frame, smOn() ? swRainWalk : drawRainWalk); }
  else wxScreen(it, frame, smOn() ? smRainSoon : drawRainSoon);
}
bool wsNudge() {                                   // true = it played
  static time_t wet = 0;                           // when it last rained, or when the rain that had its nudge starts
  if (!timeValid() || !wx.ok || millis() - wx.at > 40UL * 60 * 1000) return false;
  const ShowItem *home = nullptr;
  for (const ShowItem &p : playlist) if (p.type == 'w' && (p.wxPages & WXP_RAINSOON)) { home = &p; break; }
  if (!home || (home->wxPages & WXP_NONUDGE) || wx.key != wxTown(*home)) return false;
  bool snow; int ends, m = rainSoon(&snow, &ends);
  if (m < 0) return false;
  time_t starts = time(nullptr) + m * 60;
  if (!m) wet = std::max(wet, starts);             // raining
  if (!m || starts - wet < WS_GAP * 60) return false;
  int hour = nowMin() / 60; float mm = 0;
  for (int i = 0; i < wx.mnN; i++) mm += wx.mnRain[i];
  if (m > WS_LEAD || mm < WS_TRACE || nightNow || (nightFrom < 0 && (hour >= 22 || hour < 6))) return false;
  wet = starts;
  Serial.printf("Nudge: %s in %d min\n", snow ? "snow" : "rain", m);
  wsShow(true);
  return true;
}
// Trying them out with a made-up forecast: POST /api/buddy?k=36 rain, 37 snow, 38 the nudge with rain, 39 with snow
// (buttons on the card's page /buddy). Only in memory: the real forecast is back right after it.
static uint8_t wsDemo = 0;
static void wsDemoAsk(int k) { wsDemo = k - 35; buttonAction = BTN_NEXT; }   // ends what is on now
bool wsDemoPlay() {                                // loop(): true = it played one
  if (!wsDemo) return false;
  int d = wsDemo - 1; wsDemo = 0;
  if (!timeValid()) return false;
  Weather *real = new (std::nothrow) Weather(wx);
  if (!real) return false;
  static const float R[2][9] = {{0, 0, 0, 0.4f, 2.2f, 0.8f, 0, 0, 0}, {0, 0, 0, 0.2f, 0.3f, 0.5f, 0.6f, 0.6f, 0.5f}};
  int now = nowMin(); bool f = wx.key.length() ? wxF() : true, snow = d & 1;
  if (!wx.key.length()) wx.key = "F";
  wx.at = millis(); wx.mnN = 9; wx.mn0 = now - now % 15; wx.hrN = 25; wx.hr0 = now / 60;   // starts in 16-30 minutes
  for (int i = 0; i < 9; i++) { wx.mnRain[i] = R[snow][i]; wx.mnSnow[i] = snow ? R[1][i] * 0.7f : 0; }
  for (int h = 0; h < 25; h++) {
    float t = snow ? 29 : 58;
    wx.hrT[h] = lroundf(f ? t : (t - 32) / 1.8f); wx.hrCode[h] = snow ? 73 : h ? 1 : 2; wx.hrPop[h] = snow ? 80 : 5; wx.hrDay[h] = true;
  }
  wsShow(d > 1);
  wx = *real; delete real;
  return true;
}
