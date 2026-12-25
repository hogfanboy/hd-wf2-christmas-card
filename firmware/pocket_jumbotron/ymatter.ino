// ---------- What matters right now: the display picks what to show ----------
// The card's second mode (settings mt=, NVS "matter", the switch at the top of the app); the normal show stays as it is and
// comes back when this is turned off. The big clock (xlive.ino) is home. After each clock (20 s) one thing steps in for
// about 7 s, then the clock again:
//   urgent        a weather warning in its first hour, rain or snow starting within the hour: nothing of the own show meanwhile
//   other things  today's birthday, holiday or countdown; other weather alerts; the umbrella (5 to 10 am); a much warmer or
//                 colder day tomorrow (from 5 pm); a birthday, holiday or countdown tomorrow; wind, air, humidity and UV
//                 only when unusual; no WiFi. They take turns.
//   the own show  its next item, in turn with the other things. Its clocks, weather and dates items are left out: this
//                 mode shows those itself, with their town and the clock's color.
// At night (the hours from Settings, else 10 pm to 6 am) only the clock, plus a new weather warning every 2 minutes.
// The town is the one of the show's first weather item, else where the card is. The three parts can be switched off (MT_*).
// Only where the big clocks play (hlOn) and once the time is known; else the normal show plays.
// New screens here: UMBRELLA, WARMER / COLDER, TOMORROW. Try them: POST /api/buddy?k=110 umbrella, 111 colder, 112 warmer,
// 113 a birthday tomorrow, 114 a holiday tomorrow.
enum { MK_CLOCK, MK_WARN, MK_RAIN,                 // what can step in; the first two are urgent
       MK_BIRTHDAY, MK_HOLIDAY, MK_COUNT, MK_ALERT, MK_UMBRELLA, MK_CHANGE, MK_TOMORROW, MK_TOMORROW2, MK_TOMORROW3,
       MK_WIND, MK_AIR, MK_HUMID, MK_OFFLINE, MK_OWN };
static const uint32_t MT_MS = 7000;                // how long a thing steps in
static const uint32_t MT_FRESH = 60UL * 60 * 1000; // a warning is urgent this long; one can last for days (floods)
static struct { uint8_t last = MK_OWN, in = MK_OWN, urgent = 0, other = 0; uint32_t warnAt = 0; } mt;   // the last thing played, the last that stepped in, the last of each kind; when the last warning at night was

bool mtOn() { return (matters & MT_ON) && hlOn() && timeValid(); }
bool mtDates() {                                   // are birthdays and dates wanted? In a normal show: when it has a dates item
  if (mtOn()) return matters & MT_DATES;
  for (auto &it : playlist) if (it.type == 'b') return true;
  return false;
}
void mtHome() { mt.last = mt.in = MK_OWN; }        // the clock is next
bool mtNight() {
  const int h = nowMin() / 60;
  return nightNow || (nightFrom < 0 && (h >= 22 || h < 6));
}
const ShowItem &mtTown() {                         // the town as a weather item
  static ShowItem t;
  t.type = 'w'; t.extra = "A,auto,auto"; t.alerts = matters & MT_WEATHER ? 1 : 0; t.wxPages = 0;
  for (auto &p : playlist) if (p.type == 'w') { t.extra = p.extra; break; }
  return t;
}
static ShowItem mtClock() {                        // the show's own clock, as a big one
  ShowItem c; c.themed = true; c.extra = wxTown(mtTown())[0] == 'F' ? "12" : "24";
  for (int big = 1; big >= 0; big--) for (auto &p : playlist) if (p.type == 'c' && (p.look || !big)) { c = p; big = -1; break; }
  c.type = 'c'; c.sec = 0;
  if (c.themed) c.fg = th().main;
  if (!c.look) c.look = LK_MIX;
  if (mtNight()) c.look = LK_BUDDY;                // asleep (no buddy: the clean one)
  return c;
}
static bool mtWx() { return wx.ok && wx.key == wxTown(mtTown()) && millis() - wx.at < 2UL * 3600 * 1000; }

// ---- What is there to tell? ----
static bool mtWarnFresh() {                        // a warning is on, for less than an hour
  static uint32_t was = 0, since = 0;
  uint32_t k = 0;
  if (alertsTop() >= 3 && wa.key == alertKey(wxTown(mtTown()))) for (uint8_t i = 0; i < wa.n; i++) if (wa.a[i].level >= 3 && alertOn(wa.a[i])) {
    uint32_t h = 2166136261u;
    for (const char *p = wa.a[i].title; *p; p++) h = (h ^ (uint8_t)*p) * 16777619u;
    k += h | 1;
  }
  if (k != was) { was = k; since = millis(); }
  return k && millis() - since < MT_FRESH;
}
static bool mtAlert(uint8_t i, bool urgent) { return alertOn(wa.a[i]) && (urgent ? wa.a[i].level >= 3 : wa.a[i].level < 3 || !mtWarnFresh()); }
static bool mtRain() {
  bool snow; int ends; const int m = rainSoon(&snow, &ends); float mm = 0;
  for (int i = 0; i < wx.mnN; i++) mm += wx.mnRain[i];
  return m > 0 && m <= 60 && mm >= WS_TRACE;
}
// Today's next rain that starts after this hour and by 8 pm: from and to in hours, 24 = into the night.
static bool mtRainHours(int &from, int &to) {
  const int now = nowMin() / 60, first = -((now - wx.hr0 + 24) % 24);   // the forecast's first hour, seen from now
  from = to = -1;
  for (int i = 0; i < wx.hrN; i++) {
    const int h = now + first + i; if (h <= now) continue;
    if (h >= 24) break;
    const int k = wgKind(wx.hrCode[i], wx.hrT[i], wx.hrPop[i]);
    if (k == WX_RAIN || k == WX_STORM) { if (from < 0) { if (h > 20) return false; from = h; } to = h + 1; }
    else if (from >= 0 && h > to) break;           // two dry hours: that was it
  }
  return from >= 0;
}
static bool mtUmbrella() {
  int a, b; bool snow; const int h = nowMin() / 60;
  if (h < 5 || h >= 10 || wwIsWet(wnKind())) return false;
  const int m = rainSoon(&snow, &a);
  return (m < 0 || m > 60) && mtRainHours(a, b);
}
static bool mtChange() {                           // 15 F or 8 C from today's high to tomorrow's
  if (nowMin() < 17 * 60 || wx.fcN < 2 || isnan(wx.fcHi[0]) || isnan(wx.fcHi[1])) return false;
  return abs(lroundf(wx.fcHi[1]) - lroundf(wx.fcHi[0])) >= (wxF() ? 15 : 8);
}
static int mtHoliday(int days) {                   // the holiday in so many days, -1 = none
  time_t t = time(nullptr); struct tm lt; localtime_r(&t, &lt);
  lt.tm_mday += days; lt.tm_hour = 12; lt.tm_isdst = -1; mktime(&lt);
  for (int i = 0; i < N_HOLIDAYS; i++) { int m, d; holidayDay(i, lt.tm_year + 1900, m, d); if (m == lt.tm_mon + 1 && d == lt.tm_mday) return i; }
  return -1;
}
static const ShowItem *mtCount(int days) {         // a countdown of the show for a day of its own (no holiday)
  for (auto &p : playlist) { int hol; if (p.type == 'd' && itemActive(p) && countdownDays(p.extra, &hol) == days && hol < 0) return &p; }
  return nullptr;
}
// Tomorrow's day number n: its name in one line and the outfit. Birthdays and dates first, then the holiday, then a countdown.
static bool mtTomorrow(int n, String &name, int &outfit) {
  auto fits = [](const String &s) { return wsW(s) <= W - 4; };
  String had;
  for (const DateHit &h : datesComing(1, 9)) {
    if (h.days != 1) continue;
    const String nm = upcase(h.name); had += "\n" + nm + "\n";
    if (n--) continue;
    outfit = h.kind == 'a' ? HO_HEART : HO_BDAY; name = nm;
    if (h.kind != 'o') for (const char *w : {h.kind == 'a' ? "'S ANNIVERSARY" : "'S BIRTHDAY", h.kind == 'a' ? "'S ANNIV" : "'S BDAY"}) if (fits(nm + w)) { name = nm + w; break; }
    while (!fits(name)) name.remove(name.length() - 1);
    return true;
  }
  const int hol = mtHoliday(1);
  if (hol >= 0 && had.indexOf(String("\n") + HOLIDAYS[hol].name + "\n") < 0 && !n--) { name = HOLIDAYS[hol].name; outfit = HOLIDAYS[hol].bud; return true; }
  const ShowItem *c = mtCount(1);
  if (!c || n) return false;
  name = c->text.length() ? upcase(c->text) : String("BABY"); outfit = HO_BDAY;
  while (!fits(name)) name.remove(name.length() - 1);
  return true;
}
static bool mtMuggy() {                            // far from ordinary, also in a humid summer
  return (wx.day && !isnan(wx.uv) && wx.uv >= 9) || (!isnan(wx.dew) && wx.dew >= (wxF() ? 75 : 24));
}
static bool mtHas(uint8_t k) {
  if (k >= MK_WARN && k <= MK_HUMID && k != MK_BIRTHDAY && k != MK_HOLIDAY && k != MK_COUNT && (k < MK_TOMORROW || k > MK_TOMORROW3)) {
    if (!(matters & MT_WEATHER)) return false;
    if (k == MK_WARN) return mtWarnFresh();
    if (k == MK_ALERT) { if (alertsTop() && wa.key == alertKey(wxTown(mtTown()))) for (uint8_t i = 0; i < wa.n; i++) if (mtAlert(i, false)) return true; return false; }
    if (!mtWx()) return false;
    return k == MK_RAIN ? mtRain() : k == MK_UMBRELLA ? mtUmbrella() : k == MK_CHANGE ? mtChange() : k == MK_WIND ? wxStrongWind() :
           k == MK_AIR ? wxBadAir() && xaOn() : mtMuggy();
  }
  if (k == MK_OFFLINE) return WiFi.status() != WL_CONNECTED && (wx.ok ? millis() - wx.at > WX_TOO_OLD : upSec() > 600);
  if (!(matters & MT_DATES)) return false;
  String name; int o;
  if (k == MK_BIRTHDAY) return !datesComing(0, 1).empty();
  if (k == MK_HOLIDAY) return mtHoliday(0) >= 0;
  if (k == MK_COUNT) return mtCount(0) != nullptr;
  return mtTomorrow(k - MK_TOMORROW, name, o);
}
static uint8_t mtNext(uint8_t after, uint8_t from, uint8_t to) {   // the one whose turn it is, 0 = none
  const int n = to - from + 1, at = after >= from && after <= to ? after - from + 1 : 0;
  for (int i = 0; i < n; i++) { const uint8_t k = from + (at + i) % n; if (mtHas(k)) return k; }
  return 0;
}
// The own show's next item: its place in playOrder, -1 = nothing to play.
static int mtOwn() {
  if (!(matters & MT_OWN)) return -1;
  const size_t n = playOrder.size();
  for (size_t k = 0; k < n; k++) {
    const size_t i = (playIdx + k) % n; const ShowItem &c = playlist[playOrder[i]];
    if (c.type == 'c' || c.type == 'w' || c.type == 'b' || !itemActive(c) || itemSkipped(c)) continue;
    if (c.type == 'd' && (matters & MT_DATES)) { const int d = countdownDays(c.extra, nullptr); if (d == 0 || d == 1) continue; }   // steps in by itself
    return i;
  }
  return -1;
}
static uint8_t mtPick() {                          // what follows a clock; MK_CLOCK = nothing, so the clock goes on
  if (mtNight()) return mtHas(MK_WARN) && (!mt.warnAt || millis() - mt.warnAt > 120000UL) ? MK_WARN : MK_CLOCK;
  const uint8_t u = mtNext(mt.urgent, MK_WARN, MK_RAIN), o = mtNext(mt.other, MK_BIRTHDAY, MK_OFFLINE);
  const bool own = !u && mtOwn() >= 0;
  if (u && !(o && (mt.in == MK_WARN || mt.in == MK_RAIN))) return u;
  if (o && !(own && mt.in != MK_OWN)) return o;
  return own ? MK_OWN : MK_CLOCK;
}
// For wxService (wxfetch.ino): the item after the clock if it is one of the show, and a stocks item to get quotes for.
void mtComing(const ShowItem *&next, const ShowItem *&stock) {
  next = stock = nullptr;
  if (mt.last != MK_CLOCK) return;
  const int i = mtPick() == MK_OWN ? mtOwn() : -1;
  if (i < 0) return;
  next = &playlist[playOrder[i]];
  if (next->type == 's') stock = next;
}

// ---------- The three new screens: big words, the buddy acting it out, one fact below ----------
static struct { float a, b; uint8_t ca, cb; String text; uint8_t outfit; } mtS;   // highs and weather codes of today and tomorrow; the line below
// The buddy walks in to column to and stays there, jumping for joy, in the clothes for this weather.
static float mtBuddyAt(uint32_t ms, float to, float temp, int code) {
  const float x = std::min(to, -16 + ms * 0.036f); const bool here = x >= to;
  const float t = wx.temp; const int c = wx.code; const bool d = wx.day;
  wx.temp = temp; wx.code = code; wx.day = true;
  wnDress(ms, x, here ? WW_PLAY : WW_WALK);
  wx.temp = t; wx.code = c; wx.day = d;
  ww.j = here ? 8 + (ms / 40) % 30 : 0; ww.light = 1;
  return x;
}
static void mtBuddy() { wnBuddy(ww.phase == WW_PLAY ? (int)lroundf(2 * fabsf(sinf(PI * ww.j * 0.1f))) : 0); }
static void mtClouds(int a, int b, float t) {      // a closed cover over columns a to b; over half the panel only a low row, below the words
  static const uint8_t ID[] = {1, 2, 0, 2, 1, 3}, DARK[] = {52, 60, 84}, LIT[] = {176, 186, 214};
  memset(wwFade, 255, sizeof(wwFade));
  for (int x = 0; x < W; x++) for (int j = 0; j < 3; j++) { wwTone[x][0][j] = DARK[j]; wwTone[x][1][j] = LIT[j]; }
  if (b - a < W) {
    for (int i = 0; i < 3; i++) { const int w = WW_SHAPE[ID[i]].w; wwCloud(ID[i], constrain(a + 1 + i * 20 + (int)lroundf(1.6f * sinf(t * 0.6f + i * 1.7f)), a, b - w), 28 + i % 2, 1); }
    return;
  }
  for (int i = 0; i < 5; i++) wwCloud(ID[(i + 2) % 6], -10 + i * 27 + lroundf(2 * sinf(t * 0.4f + i * 2)), 15, 0.42f);
  for (int i = 0; i < 6; i++) wwCloud(ID[i], -8 + i * 23 + lroundf(1.6f * sinf(t * 0.6f + i * 1.7f)), 17 + i % 2, 1);
}
static void mtDrops(int a, int b, int top, float t, int roof) {   // rain in columns a to b, off the umbrella over column roof (-99 = none)
  for (int x = a; x < b; x += 2) {
    const int i = x / 2, X = x + (i * 7 & 1), y = top + (int)fmodf(t * (40 + i * 7 % 9 * 2) + (i * i * 7 + i * 31 + 5) % 23 * 7.7f, WW_FLOOR + 4 - top);
    const int hit = abs(X - roof) < 14 ? 33 + abs(X - roof) / 3 : WW_FLOOR - 1;
    if (y < hit) { px(X, y, 0x82C8FF); px(X, y - 1, 0x2A64D2); }
    else if (y - hit < 4) { px(X - 1 - (y - hit) / 2, hit - 1, 0xB4DCFF); px(X + 1 + (y - hit) / 2, hit - 1, 0xB4DCFF); }
  }
}
static void mtBigUmbrella(int cx, int top) {       // without the buddy: the umbrella itself, 31 wide
  for (int r = 0; r < 11; r++) {
    const int w = lroundf(15.5f * sqrtf(1 - (10 - r) * (10 - r) / 110.f));
    for (int x = -w; x <= w; x++) if (r < 9 || (abs(x) + 2) % 6 > (r == 9 ? 0 : 1)) {   // its hem in arcs
      const float s = w ? x / (float)w : 0; const bool teal = (int)floorf((s + 1) * 2.5f) & 1;
      px(cx + x, top + r, mix(teal ? 0x1EBEAA : 0xF0F0E6, 0, x > 0 ? 0.3f * s : 0));
    }
  }
  for (int y = top + 11; y < WW_FLOOR - 3; y++) px(cx, y, 0xA0A0AA);
  for (int i = 0; i < 4; i++) px(cx + 1 + i, WW_FLOOR - 3 + (i == 0 || i == 3 ? -(i == 3) : 1) , 0xFFB428);
  px(cx, WW_FLOOR - 3, 0xFFB428);
}
static void drawMtUmbrella(const ShowItem &, uint32_t, uint32_t ms) {
  const float t = ms / 1000.f, x = mtBuddyAt(ms, 64, 60, 63);
  ww.val[WC_UMB] = 1; ww.val[WC_SCARF] = 0; ww.sky = WX_RAIN;
  mtClouds(0, W, t);
  for (int X = 0; X < W; X++) px(X, WW_FLOOR - 1, 0x1E50AA);
  mtDrops(0, W, 28, t, noBuddy ? 64 : lroundf(x));
  if (noBuddy) mtBigUmbrella(64, 32); else mtBuddy();
  setFont(10); printAt("UMBRELLA", (W - textWidth("UMBRELLA")) / 2, pjf->cap, WS_RAIN);
  wnSmall("RAIN", 1, WS_RAIN, false);
  wnSmall(mtS.text, W - 2, 0xF0E4CC, true);
}
static void mtHalf(int a, int b, float high, int code, float t) {   // one day's weather in columns a to b
  const int k = wgKind(code, high, code > 48 ? 100 : 0); const float f = wxF() ? high : high * 1.8f + 32;
  const bool snow = k == WX_SNOW, cold = f <= 40; const int pine = a ? 118 : 48;
  for (int X = a; X < b; X++) {
    px(X, WW_FLOOR - 1, snow ? 0xDCE6FF : cold ? 0x6E6446 : 0x286E32);
    if (snow) px(X, WW_FLOOR - 2, X % 5 ? 0xAABEE6 : 0xFFFFFF);
    else if (X % 4 == 1) for (int i = 1; i < (cold ? 2 : 4) + X % 3; i++) px(X, WW_FLOOR - 1 - i, cold ? 0x968C5A : 0x3CA046);   // green or brown grass
  }
  wnPine(pine, 22, 0, snow);
  if (k <= WX_PARTLY) {                            // the sun, small and pale when it is cold
    const int cx = a + 13, cy = 36, r = cold ? 4 : 6; const uint32_t in = cold ? 0xFFF0B4 : 0xFFE15A, rim = cold ? 0xC8AA64 : 0xFFB428;
    for (int y = -r; y <= r; y++) for (int X = -r; X <= r; X++) { const int q = X * X + y * y; if (q <= r * r) px(cx + X, cy + y, q < (r - 1) * (r - 1) ? in : rim); }
    if (!cold) for (int i = 0; i < 8; i++) for (int q = 8; q < 10; q++) px(cx + lroundf(q * cosf(i * PI / 4 + t * 0.4f)), cy + lroundf(q * sinf(i * PI / 4 + t * 0.4f)), rim);
  } else mtClouds(a, b, t);
  if (k == WX_RAIN || k == WX_STORM) mtDrops(a, b, 41, t, -99);
  if (snow) for (int i = 0; i < 26; i++) px(a + (i * 37 + (int)(t * 3) + i / 3) % (b - a), 40 + (int)fmodf(t * 9 + i * 7.3f, 14), i % 3 ? 0xFFFFFF : 0xA0B4E6);
}
static void drawMtChange(const ShowItem &, uint32_t, uint32_t ms) {
  const float t = ms / 1000.f; const int now = lroundf(mtS.a), then = lroundf(mtS.b); const bool cold = then < now;
  const float x = -16 + ms * 0.036f; const bool there = x > 64;
  mtHalf(0, 64, mtS.a, mtS.ca, t);
  mtHalf(64, W, mtS.b, mtS.cb, t);
  mtBuddyAt(ms, 96, there ? mtS.b : mtS.a, there ? mtS.cb : mtS.ca);   // changes its clothes on the way
  mtBuddy();
  setFont(11);
  const int q = printAt(String(abs(now - then)) + "\x7f", 1, 1 + pjf->cap, cold ? 0x8CD2FF : 0xFFA03C) + 3;
  label("TOMORROW", q, 1, th().dim);
  setFont(9); printAt(cold ? "COLDER" : "WARMER", q, 14 + pjf->cap, cold ? 0xDCEBFF : 0xFFDC96);
  wnSmall("HIGH " + String(now), 1, cold ? WS_GOLD : 0xDCEBFF, false);
  wnSmall("HIGH " + String(then), W - 2, cold ? 0xDCEBFF : WS_GOLD, true);
}
static void drawMtTomorrow(const ShowItem &, uint32_t, uint32_t ms) {
  const float t = ms / 1000.f; const uint32_t *C = WW_PARTY[mtS.outfit];
  mtBuddyAt(ms, 64, 60, 3);
  memset(ww.val, 0, sizeof(ww.val)); ww.val[WC_HOL] = 1; ww.hat = mtS.outfit; ww.sky = WX_SUN;
  static const uint8_t BX[] = {12, 32, 92, 112, 64};
  for (int i = 0; i < (noBuddy ? 5 : 4); i++) {    // balloons come up
    const int cx = BX[i], cy = std::max<int>(31 + i * 5 % 7, lroundf(62 - t * (16 + i * 2))) + lroundf(1.2f * sinf(t * 1.5f + i * 2)); const uint32_t c = C[i % 3];
    for (int y = -7; y <= 8; y++) for (int X = -6; X <= 6; X++) {
      const float d = X * X / 36.f + y * y / (y > 0 ? 64.f : 49.f);
      if (d < 1) px(cx + X, cy + y, X < -1 && y < -2 && d < 0.55f ? 0xFFFFFF : mix(c, 0, d > 0.72f && X + y > 2 ? 0.45f : 0));
    }
    for (int k = 9; k < 20 && cy + k < WW_FLOOR; k++) px(cx + lroundf(sinf(k * 0.7f + t * 2)), cy + k, 0x7882A0);
  }
  for (int i = 0; i < 14; i++) px((i * 41 + 9) % W, 18 + (int)fmodf(t * (9 + i % 4) + i * 9.3f, 35), C[i % 3]);
  mtBuddy();
  setFont(10); printAt("TOMORROW", (W - textWidth("TOMORROW")) / 2, pjf->cap, 0xFF6EC8);
  wgSmall(mtS.text, 64, 56, 0xF0E4CC);
}
static void mtScreen(WxDraw draw) {
  ShowItem it; it.type = 'w'; it.sec = MT_MS / 1000; it.font = 12; it.effect = FX_NONE; it.fg = th().main;
  uint32_t frame = 0;
  effectInit(it); pjLabels = true;
  wxScreen(it, frame, draw);
}
static String mtSpan(int a, int b) {               // "3 TO 6 PM", "11 AM TO 2 PM", "FROM 7 PM", or "15:00-18:00"
  if (!wxF()) return b >= 24 ? "FROM " + String(a) + ":00" : String(a) + ":00-" + String(b) + ":00";
  auto h = [](int v) { return String(v % 12 ? v % 12 : 12); }; auto half = [](int v) { return v < 12 ? " AM" : " PM"; };
  if (b >= 24) return "FROM " + h(a) + half(a);
  return h(a) + (a < 12 && b >= 12 ? " AM" : "") + " TO " + h(b) + half(b);
}

// ---------- Playing ----------
static void mtStep(uint8_t k) {                    // one thing steps in
  ShowItem it; it.themed = false; it.fg = th().main; it.font = 12; it.effect = FX_AUTO; it.sec = MT_MS / 1000;
  ShowItem walk; walk.type = 'w'; walk.sec = 1; walk.font = 12; walk.fg = th().main;   // as long as its walk (wxMinMs)
  uint32_t frame = 0; int a, b, o;
  switch (k) {
    case MK_WARN: case MK_ALERT: {
      if (k == MK_WARN) { mt.warnAt = millis(); if (!mt.warnAt) mt.warnAt = 1; }
      uint8_t n = 0;
      for (uint8_t i = 0; i < wa.n; i++) n += mtAlert(i, k == MK_WARN);
      for (uint8_t i = 0; i < wa.n; i++) if (mtAlert(i, k == MK_WARN) && playAlert(wa.a[i], n > 1 ? 5000 : MT_MS)) return;
      return; }
    case MK_RAIN: wsShow(false); return;
    case MK_BIRTHDAY: it.type = 'b'; it.lead = 0; it.effect = FX_CONFETTI; playDates(it); return;
    case MK_HOLIDAY: if ((o = mtHoliday(0)) < 0) return; it.type = 'd'; it.extra = HOLIDAYS[o].key; playCountdown(it); return;
    case MK_COUNT: { const ShowItem *c = mtCount(0); if (!c) return; it = *c; if (it.themed) it.fg = th().main; it.sec = MT_MS / 1000; playCountdown(it); return; }
    case MK_UMBRELLA: if (!mtRainHours(a, b)) return; mtS.text = mtSpan(a, b); mtScreen(drawMtUmbrella); return;
    case MK_CHANGE: mtS.a = wx.fcHi[0]; mtS.b = wx.fcHi[1]; mtS.ca = wx.fcCode[0]; mtS.cb = wx.fcCode[1]; mtScreen(drawMtChange); return;
    case MK_TOMORROW: case MK_TOMORROW2: case MK_TOMORROW3:
      if (!mtTomorrow(k - MK_TOMORROW, mtS.text, o)) return;
      mtS.outfit = o; mtScreen(drawMtTomorrow); return;
    case MK_WIND: case MK_HUMID: case MK_AIR:
      effectInit(walk); pjLabels = true;
      wxMinMs = k == MK_AIR ? wwMs(MT_MS / 1000, false, 3) : 2 * WN_MS;
      wxScreen(walk, frame, k == MK_AIR ? drawAirWalk : k == MK_WIND ? drawWind : drawHumidity); return;
    case MK_OFFLINE: noWifiScreen(6000); return;
  }
}
static uint8_t mtDemo = 0;
static void mtDemoAsk(int k) { if (hlOn()) { mtDemo = k - 109; buttonAction = BTN_NEXT; } }   // ends what is on now
bool mtDemoPlay() {                                // loop(): true = it played one
  if (!mtDemo) return false;
  const uint8_t d = mtDemo; mtDemo = 0;
  const bool f = !wx.key.length() || wxF();
  const float hot = f ? 58 : 14, cold = f ? 36 : 2;
  if (d == 1) { mtS.text = f ? "3 TO 6 PM" : "15:00-18:00"; mtScreen(drawMtUmbrella); return true; }
  if (d <= 3) { mtS.a = d == 2 ? hot : cold; mtS.b = d == 2 ? cold : hot; mtS.ca = d == 2 ? 1 : 3; mtS.cb = d == 2 ? 73 : 1; mtScreen(drawMtChange); return true; }
  mtS.text = d == 4 ? "MOM'S BIRTHDAY" : "CHRISTMAS"; mtS.outfit = d == 4 ? HO_BDAY : HO_XMAS; mtScreen(drawMtTomorrow);
  return true;
}
bool mtPlay() {                                    // loop(): true = this mode played something
  if (!mtOn()) { mtHome(); return false; }
  if (playOrder.size() != playlist.size()) shuffleOrder();
  if (playIdx >= playlist.size()) { playIdx = 0; shuffleOrder(); }
  const bool hold = holdItem && !navMoved;         // front tap: the same thing again
  navMoved = false;
  uint8_t k = hold ? mt.last : mt.last == MK_CLOCK ? mtPick() : (uint8_t)MK_CLOCK;
  if (hold && k == MK_OWN && playIdx) playIdx--;
  int own = k == MK_OWN ? mtOwn() : -1;
  if (k == MK_OWN && own < 0) k = MK_CLOCK;
  mt.last = k;
  const ShowItem it = own >= 0 ? playlist[playOrder[own]] : mtClock();   // (a copy: the show may be replaced while it plays)
  geoService(&it);
  wxService(it);                                   // may bring new weather, so the thing is looked at once more
  if (k != MK_CLOCK && k != MK_OWN && !mtHas(k)) { k = MK_CLOCK; mt.last = k; }
  if (k != MK_CLOCK) { mt.in = k; if (k <= MK_RAIN) mt.urgent = k; else if (k < MK_OWN) mt.other = k; }
  hangItem = own >= 0 ? it.type : k == MK_CLOCK ? 'c' : 'w';
  if (own >= 0) { playIdx = own + 1; itemBegins(it); playItem(it); itemEnds(); }
  else if (k == MK_CLOCK) playBig(it, false);
  else mtStep(k);
  return true;
}
