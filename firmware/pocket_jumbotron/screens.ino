// ---------- Text / clock / countdown items ----------
// The end of an animation's frame that began at t0: waits until ms have passed. True = something interrupts (waitMs).
static bool waitFrame(uint32_t t0, int32_t ms) {
  const int32_t left = ms - (int32_t)(millis() - t0);
  return waitMs(left > 0 ? left : 1);
}

static void playText(const ShowItem &item) {
  SmallView sv;
  ShowItem it = item;
  if (vH == 32) it.font = it.font == 12 ? 11 : it.font == 4 ? 3 : it.font;   // one P5: the largest letters are too tall
  pjLabels = isPJ(it.font);
  setFont(it.font);
  effectInit(it); FxGuard fxg;
  int tw = textWidth(it.text);
  int base = textBaseline(it.font, 0, vH);
  bool scroll = tw > vW - 4;
  // Scrolling moves exactly 1 px per 40-ms frame on a fixed clock (25 px/s, same as the weather strips): every step
  // the same size, so it looks smooth. One pass = vW + tw frames.
  uint32_t total = it.sec ? it.sec * 1000UL : scroll ? (uint32_t)(vW + tw) * 40 : 6000;
  uint32_t start = millis(), frame = 0;
  shownValid = false;
  for (uint32_t k = 0; k * 40 < total || (!scroll && wxHold(k * 40 - total)); k++) {
    paintBackground(it, frame);
    int x = scroll ? vW - (int)(k % (uint32_t)(vW + tw)) : (vW - tw) / 2;
    drawText(it.text, x, base, it, start + k * 40);
    pushCanvas();
    frame++;
    int32_t wait = (int32_t)(start + (k + 1) * 40 - millis());
    if (waitMs(wait > 0 ? wait : 1)) return;
  }
}

static void playClock(const ShowItem &item) {
  if (!timeValid()) return;
  if (item.look && playBig(item, false)) return;   // one of the big clocks (xlive.ino)
  SmallView sv;
  ShowItem it = item;
  if (it.effect == FX_AUTO) it.effect = wxMatchFx();   // "match the weather" (weather.ino)
  effectInit(it); FxGuard fxg;
  uint32_t total = (it.sec ? it.sec : 8) * 1000UL, start = millis(), frame = 0;
  bool h12 = it.extra != "24";
  pjLabels = isPJ(it.font);
  uint8_t bud = vH == 32 ? 0 : budPick(false);   // weather buddy cameo (weather.ino); on one P5 it would hide the time
  const bool full = fullOn() && !it.wxPages && wxHere();   // wxPages: the item asks for the big time only (show.txt "big")
  start = millis();
  shownValid = false;
  while (millis() - start < total || wxHold(millis() - start - total)) {
    uint32_t t0 = millis();
    time_t t = time(nullptr); struct tm lt; localtime_r(&t, &lt);
    char hm[8], date[24];
    int hour = h12 ? (lt.tm_hour % 12 ? lt.tm_hour % 12 : 12) : lt.tm_hour;
    snprintf(hm, sizeof(hm), h12 ? "%d:%02d" : "%02d:%02d", hour, lt.tm_min);
    strftime(date, sizeof(date), "%a %b %e", &lt);
    paintBackground(it, frame);
    if (smOn()) smClock(it, lt, hm, h12, millis());   // xsmall.ino
    else if (!full || !fullClock(it, lt, hm, h12, frame, millis())) {   // xfull.ino: with the weather, on a 256x128 wall
    // 12-hour: a small AM/PM beside the time, its top level with the digits (11 px wide + 2 px gap).
    const int PM_W = h12 ? labelW("PM") + 2 : 0;
    fitBig(it.font, hm, W - 2, PM_W);
    int tw = textWidth(hm), x = (W - tw - PM_W) / 2, base = textBaseline(curFont, 2, 40);
    int top = digitTop(base);
    drawText(hm, x, base, it, millis());
    if (h12) label(lt.tm_hour < 12 ? "AM" : "PM", x + tw + 2, top, it.rainbow ? 0xFFFFFF : it.fg);
    labelC(upcase(date), W / 2, 50, th().acc);     // accent, not dim: the brown-ish dims read muddy on LEDs
    }
    budDraw(bud, millis() - start);
    fwBehind();                                      // xfworks.ino
    pushCanvas();
    frame++;
    if (waitFrame(t0, 40)) return;
  }
}

#if HAS_SENSORS
// ---------- Kitchen timer (double tap on top, sensors.ino gestureService) ----------
// Big minutes:seconds and a bar that empties; then DONE flashes with a chime every 2 s until a tap or the button;
// after 2 minutes it goes quiet, DONE stays for 15 more. While it runs (sensors.ino gestureService): double tap right/left = +-1 minute, then every tap for
// 10 s ("-1" and "+1" show while that is so); double tap front = pause, top = cancel.
static void playTimer() {
  SmallView sv;
  ShowItem it; it.font = 12; it.type = 't';
  uint32_t total = kTimerTotal, frame = 0, hintFrom = millis();
  pjLabels = true;
  shownValid = false;
  while (timerBig()) {                             // timer.ino counts, rings and ends it, and says when the show goes on
    uint32_t t0 = millis();
    paintBackground(it, frame);
    if (kTimerRinging) {
      // First the chef buddy cheers in a burst of confetti (buddy.ino partyDraw), then DONE flashes under the falling confetti.
      const uint32_t rang = t0 - kTimerRangAt, ago = (t0 - kTimerDoneAt) / 60000;
      float pt = rang / 1000.0f;
      if (pt >= PARTY_LEN / 1000.0f) {
        bool on = (rang - PARTY_LEN) % 1000 < 600;
        // Nobody came at once: how long ago takes turns with how to stop it.
        const String word = ago && t0 / 3000 % 2 ? String((unsigned)ago) + " MIN AGO" : String("TAP TO STOP");
        if (smOn()) smTimer("DONE", on, -1, word, th().acc);   // xsmall.ino
        else {
        fitBig(12, "DONE", W - 4, 0);
        if (on) printAt("DONE", (W - textWidth("DONE")) / 2, textBaseline(curFont, 6, 36), th().acc);
        labelC(word, W / 2, 50, th().main);
        }
      }
      partyDraw(BS_CHEF, BS_CHEF_CHEER, pt);
    } else {
      const uint32_t leftMs = timerLeft();
      uint32_t left = (leftMs + 999) / 1000;          // whole seconds, rounded up (shows 5:00 right after starting)
      if (kTimerTotal != total) { total = kTimerTotal; hintFrom = t0; }   // time added: bar full again, hint
      char mmss[12];
      if (left >= 3600) snprintf(mmss, sizeof(mmss), "%u:%02u:%02u", (unsigned)(left / 3600), (unsigned)(left / 60 % 60), (unsigned)(left % 60));
      else snprintf(mmss, sizeof(mmss), "%u:%02u", (unsigned)(left / 60), (unsigned)(left % 60));
      const bool lit = !kTimerPaused || (t0 / 500) % 2;   // paused: blinks
      // How to stop it (Hog): for 4 s at the start, then 3 s every minute.
      uint32_t since = t0 - hintFrom;
      bool hint = since < 4000 || (since > 60000 && since % 60000 < 3000);
      if (smOn()) smTimer(mmss, lit, total ? (int)std::min<uint64_t>(1000, (uint64_t)1000 * leftMs / total) : 0, kTimerPaused ? "PAUSED" : hint ? "2 TAPS: STOP" : tapsAwake() ? "-1 MIN +1" : "TIMER", hint ? th().main : th().acc);
      else {
      fitBig(12, mmss, W - 4, 0);
      int base = textBaseline(curFont, 4, 38);
      if (lit) printAt(mmss, (W - textWidth(mmss)) / 2, base, th().main);
      int bw = total ? (int)std::min<uint64_t>(W - 16, (uint64_t)(W - 16) * leftMs / total) : 0;   // bar 8..W-8, rows 46-47
      for (int x = 8; x < W - 8; x++) { uint32_t c = x - 8 < bw ? th().acc : 0x202020; px(x, 46, c); px(x, 47, c); }
      // Hint must fit the 128-wide panel (Hog: "DOUBLE TAP TOP: CANCEL" ran off the edges); a double tap on top stops it.
      const char *hintTxt = labelW("DOUBLE TAP: STOP") <= W - 2 ? "DOUBLE TAP: STOP" : "TAP TAP: STOP";
      labelC(kTimerPaused ? "PAUSED" : hint ? hintTxt : "TIMER", W / 2, 52, hint ? th().main : th().acc);
      if (tapsAwake()) { label("-1", 2, 52, th().main); label("+1", W - 2 - labelW("+1"), 52, th().main); }   // a single tap on this side works now
      }
    }
    pushCanvas();
    frame++;
    if (waitFrame(t0, 40)) {
      if (buttonAction == BTN_NEXT) buttonAction = BTN_NONE;   // our own gestures (added time, cancel): keep going
      else return;                                             // button, phone, address screen: loop() decides
    }
  }
}

// ---------- Tall clock (turned on its side) ----------
// Hours in the top half, minutes below, as tall as they fit. Drawn upright into the two 64x64 halves of the canvas
// (left = top of the tall screen), then turned a quarter so it reads the right way up whichever way it was turned.
static void tallTurn(int8_t dir) {
  static uint8_t *tmp = nullptr;
  if (!tmp) tmp = (uint8_t *)ps_malloc(CANVAS_BYTES);
  if (!tmp) return;
  memcpy(tmp, canvas, CANVAS_BYTES);
  for (int v = 0; v < 2 * H; v++) for (int u = 0; u < H; u++) {      // tall screen: u across (0..63), v down (0..127)
    const uint8_t *s = tmp + ((v % H) * W + u + (v >= H ? H : 0)) * 3;
    int x = dir > 0 ? v : W - 1 - v, y = dir > 0 ? H - 1 - u : u;
    memcpy(canvas[y][x], s, 3);
  }
}
static void playTallClock() {
  ShowItem it; it.font = 12; it.type = 't';
  pjLabels = true;
  shownValid = false;
  for (uint32_t frame = 0; motionSideways; frame++) {
    uint32_t t0 = millis();
    char hh[4] = "--", mm[4] = "--";
    bool pm = false;
    if (timeValid()) {
      time_t t = time(nullptr); struct tm lt; localtime_r(&t, &lt);
      snprintf(hh, sizeof(hh), "%d", lt.tm_hour % 12 ? lt.tm_hour % 12 : 12);
      snprintf(mm, sizeof(mm), "%02d", lt.tm_min);
      pm = lt.tm_hour >= 12;
    }
    paintBackground(it, frame);
    fitBig(12, "00", H - 4, 0);
    int base = textBaseline(curFont, 4, 50);
    printAt(hh, (H - textWidth(hh)) / 2, base, th().main);
    printAt(mm, H + (H - textWidth(mm)) / 2, base - 4, th().acc);
    if (timeValid()) labelC(pm ? "PM" : "AM", H + H / 2, 52, th().main);
    tallTurn(-motionSideways);                     // sign checked on Hog's board
    pushCanvas();
    if (waitFrame(t0, 200)) return;
  }
}

// ---------- Hello (just picked up) ----------
// A round little character waves and blinks next to a big HI!, for 4 s.
static void playHello() {
  ShowItem it; it.type = 't';
  pjLabels = true;
  shownValid = false;
  for (uint32_t frame = 0; helloUntil && (int32_t)(helloUntil - millis()) > 0; frame++) {
    uint32_t t0 = millis();
    paintBackground(it, frame);
    const int cx = 34, cy = 34, R = 16;
    const uint32_t body = 0xFFBE3C;
    { FineMask fm;
    for (int y = -R; y <= R; y++) for (int x = -R; x <= R; x++) if (x * x + y * y <= R * R) px(cx + x, cy + y, body);
    bool blink = frame % 60 < 4;
    for (int e : {-6, 6}) for (int y = blink ? 2 : 0; y < (blink ? 3 : 5); y++) for (int x = 0; x < 3; x++) px(cx + e - 1 + x, cy - 7 + y, 0);
    for (int x = -6; x <= 6; x++) px(cx + x, cy + 6 + (x * x) / 12, 0);                   // smile
    for (int x = -7; x <= 7; x += 14) px(cx + x, cy + 3, 0xFF6060);                       // cheeks
    int wy = cy - 14 + ((frame / 5) % 2 ? -3 : 0);                                         // waving hand
    for (int i = 0; i < 6; i++) px(cx + R - 2 + i, cy - 4 - (i * (cy - 4 - wy)) / 6, body);
    for (int y = -3; y <= 3; y++) for (int x = -3; x <= 3; x++) if (x * x + y * y <= 9) px(cx + R + 5 + x, wy + y, body);
    }
    fitBig(12, "HI!", W - 64, 0);
    printAt("HI!", 64 + (W - 64 - textWidth("HI!")) / 2, textBaseline(curFont, 0, H), th().main);
    pushCanvas();
    if (waitFrame(t0, 40)) return;
  }
  helloUntil = 0;
}
#endif

// ---------- US holidays: a countdown's date is MM-DD, a holiday key (thanksgiving, easter...) or "next" ----------
// wd -1: fixed month/day. wd 7: Easter. Else the n-th weekday (0 = Sunday) of the month, n -1 = the last one.
// Names have no apostrophes (label font). The page has the same list (web/app/3-weather.js HOLIDAYS).
struct Holiday { const char *key, *name; uint8_t m, d; int8_t wd, n; uint8_t fx, bud; };   // bud: the buddy's outfit (HO_*)
static const Holiday HOLIDAYS[] = {
  {"newyear", "NEW YEAR", 1, 1, -1, 0, FX_FIREWORKS, HO_NEWYEAR},       {"mlk", "MLK DAY", 1, 0, 1, 3, FX_STARS, HO_FLAG},
  {"valentine", "VALENTINES DAY", 2, 14, -1, 0, FX_HEARTS, HO_HEART}, {"presidents", "PRESIDENTS DAY", 2, 0, 1, 3, FX_FLAG, HO_FLAG},
  {"stpatrick", "ST PATRICKS DAY", 3, 17, -1, 0, FX_SHAMROCKS, HO_STPAT}, {"easter", "EASTER", 0, 0, 7, 0, FX_BUNNY, HO_EASTER},
  {"mothers", "MOTHERS DAY", 5, 0, 0, 2, FX_HEARTS, HO_HEART},        {"memorial", "MEMORIAL DAY", 5, 0, 1, -1, FX_FLAG, HO_FLAG},
  {"fathers", "FATHERS DAY", 6, 0, 0, 3, FX_BALLOONS, HO_FATHERS},    {"july4", "JULY 4TH", 7, 4, -1, 0, FX_FIREWORKS, HO_FLAG},
  {"labor", "LABOR DAY", 9, 0, 1, 1, FX_FLAG, HO_FLAG},              {"halloween", "HALLOWEEN", 10, 31, -1, 0, FX_BATS, HO_HALLOWEEN},
  {"veterans", "VETERANS DAY", 11, 11, -1, 0, FX_FLAG, HO_FLAG},     {"thanksgiving", "THANKSGIVING", 11, 0, 4, 4, FX_TURKEY, HO_THANKS},
  {"christmas", "CHRISTMAS", 12, 25, -1, 0, FX_SLEIGH, HO_XMAS}};
static const int N_HOLIDAYS = sizeof(HOLIDAYS) / sizeof(HOLIDAYS[0]);
static int dowOf(int y, int m, int d) {                         // 0 = Sunday (Sakamoto)
  static const uint8_t t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (m < 3) y--;
  return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
}
static void holidayDay(int i, int y, int &m, int &d) {           // HOLIDAYS[i] in year y
  const Holiday &h = HOLIDAYS[i];
  m = h.m; d = h.d;
  if (h.wd == 7) {                                               // Easter (anonymous Gregorian algorithm)
    int a = y % 19, b = y / 100, c = y % 100, e = (19 * a + b - b / 4 - (b - (b + 8) / 25 + 1) / 3 + 15) % 30;
    int l = (32 + 2 * (b % 4) + 2 * (c / 4) - e - c % 4) % 7, k = (a + 11 * e + 22 * l) / 451;
    m = (e + l - 7 * k + 114) / 31; d = (e + l - 7 * k + 114) % 31 + 1;
  } else if (h.wd >= 0 && h.n > 0) d = 1 + (h.wd - dowOf(y, m, 1) + 7) % 7 + (h.n - 1) * 7;
  else if (h.wd >= 0) { static const uint8_t DIM[] = {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}; int dl = DIM[m - 1]; d = dl - (dowOf(y, m, dl) - h.wd + 7) % 7; }
}
static int daysTo(int y, int m, int d) {                         // whole days from today to y-m-d (negative = past)
  time_t now = time(nullptr); struct tm lt; localtime_r(&now, &lt);
  struct tm a = lt; a.tm_hour = 12; a.tm_min = a.tm_sec = 0; a.tm_isdst = -1;
  struct tm b = a; b.tm_year = y - 1900; b.tm_mon = m - 1; b.tm_mday = d;
  time_t ta = mktime(&a), tb = mktime(&b);
  return (int)floor((double)(tb - ta) / 86400 + 0.5);
}
// A baby's due date: the countdown's date is "baby:YYYY-MM-DD" (once, not every year). days = days to go (negative =
// past due). False if it isn't one. Past the date it says "any day now" for BABY_LATE days, then the item rests.
static const int BABY_LATE = 21;
static bool babyDue(const String &when, int &days) {
  if (!when.startsWith("baby:") || when.length() < 15) return false;
  int y = when.substring(5, 9).toInt(), m = when.substring(10, 12).toInt(), d = when.substring(13, 15).toInt();
  if (y < 2000 || m < 1 || m > 12 || d < 1 || d > 31) return false;
  days = daysTo(y, m, d);
  return true;
}
// Days until a countdown's date (0 = today, -1 = not a date) and which holiday it is (-1 = none).
static int countdownDays(const String &when, int *hol) {
  int bd;
  if (babyDue(when, bd)) { if (hol) *hol = -1; return bd >= 0 ? bd : bd >= -BABY_LATE ? 0 : -1; }
  time_t now = time(nullptr); struct tm lt; localtime_r(&now, &lt);
  int y = lt.tm_year + 1900, best = -1, bi = -1;
  for (int i = 0; i < N_HOLIDAYS; i++) {
    if (when != "next" && when != HOLIDAYS[i].key) continue;
    for (int yy = y; yy <= y + 1; yy++) {
      int m, d; holidayDay(i, yy, m, d);
      int n = daysTo(yy, m, d);
      if (n < 0) continue;
      if (best < 0 || n < best) { best = n; bi = i; }
      break;
    }
  }
  if (bi < 0 && when.length() >= 5 && isdigit((unsigned char)when[0])) {   // MM-DD, every year
    int m = when.substring(0, 2).toInt(), d = when.substring(3, 5).toInt(), yy = y;
    best = daysTo(y, m, d);
    if (best < 0) best = daysTo(++yy, m, d);
    for (int i = 0; i < N_HOLIDAYS && bi < 0; i++) { int hm, hd; holidayDay(i, yy, hm, hd); if (hm == m && hd == d) bi = i; }
  }
  if (hol) *hol = bi;
  return best;
}

// A label line that fits is centered. A longer one (a long name) shows its start, slides to its end, then starts over.
static void labelSlide(const String &s, int top, uint32_t c, uint32_t ms) {
  int w = labelW(s);
  if (w <= W - 2) { label(s, (W - w) / 2, top, c); return; }
  int over = w - (W - 4), t = ms % (2400 + over * 30), sh = t < 1200 ? 0 : min(over, (int)(t - 1200) / 30);
  label(s, 2 - sh, top, c);
}

static void playCountdown(const ShowItem &item) {
  if (!timeValid()) return;
  int hol, days = countdownDays(item.extra, &hol), bd = 0;
  if (days < 0) return;
  bool baby = babyDue(item.extra, bd);
  SmallView sv;
  ShowItem it = item;
  if (it.effect == FX_AUTO) it.effect = baby ? FX_BABY : hol >= 0 ? HOLIDAYS[hol].fx : FX_SPARKLE;   // "match the holiday"
  if (days == 0 && it.lead >= 0 && !baby) it.effect = FX_FIREWORKS;   // a reminder's big day
  String name = item.extra == "next" && hol >= 0 ? String(HOLIDAYS[hol].name) : it.text.length() ? it.text : hol >= 0 ? String(HOLIDAYS[hol].name) : String(baby ? "BABY" : "");
  effectInit(it); FxGuard fxg;
  String big = days == 0 ? "TODAY!" : String(days);
  String l1 = days == 0 ? "" : days == 1 ? "DAY UNTIL" : "DAYS UNTIL";
  String l2 = upcase(name);
  if (days == 0) { l1 = l2; l2 = ""; }
  if (baby && bd <= 0) { l1 = upcase(name); l2 = bd == 0 ? "IS DUE" : "ANY DAY NOW"; if (bd < 0) big = "SOON!"; }
  // The big day: a celebration first (buddy.ino partyDraw) in the day's outfit (a party hat for your own dates),
  // then the text drops in under the falling confetti. Its time is added, so the text still shows for the item's time.
  bool party = days == 0 && !(baby && bd < 0);
  int outfit = BS_HOL_XMAS + 2 * (hol >= 0 ? HOLIDAYS[hol].bud : HO_BDAY);
  uint32_t total = (it.sec ? it.sec : 8) * 1000UL + (party ? PARTY_LEN : 0), start = millis(), frame = 0;
  pjLabels = isPJ(it.font);
  shownValid = false;
  while (millis() - start < total || wxHold(millis() - start - total)) {
    uint32_t t0 = millis();
    float pt = (t0 - start) / 1000.0f;
    int drop = party ? partyTextDrop(pt) : 0;
    paintBackground(it, frame);
    if (drop < 99 && smOn()) smCount(it, big, l1, l2, drop, frame, millis());   // xsmall.ino
    else if (drop < 99) {
      fitBig(it.font, big, W - 2, 0);
      drawText(big, (W - textWidth(big)) / 2, textBaseline(curFont, 0, 40) - drop, it, millis());
      if (l1.length()) labelSlide(l1, 42 - drop, th().main, millis() - start);
      if (l2.length()) labelSlide(l2, 53 - drop, th().acc, millis() - start);
    }
    if (party) partyDraw(outfit, outfit + 1, pt);
    pushCanvas();
    frame++;
    if (waitFrame(t0, 40)) return;
  }
}

// ---------- Birthdays & dates (show item "dates") ----------
// The list lives in /dates.txt, apart from the show, so Send, Clear and firmware updates never touch it (the page
// reads and writes it with GET/POST /api/dates and keeps a copy on the phone). One date per line, TABs:
//   MM-DD <year born / married, or empty> <kind: b birthday, a anniversary, o other> <name>
// The item plays only when a date is within `lead` days (default 7), one screen per date, soonest first.
static std::vector<DateHit> datesComing(int lead, size_t maxN) {
  std::vector<DateHit> hits;
  File f = LittleFS.open("/dates.txt", "r");
  if (!f) return hits;
  time_t now = time(nullptr); struct tm lt; localtime_r(&now, &lt);
  const int y = lt.tm_year + 1900;
  while (f.available()) {
    String line = f.readStringUntil('\n'); line.replace("\r", "");
    int t1 = line.indexOf('\t'), t2 = line.indexOf('\t', t1 + 1), t3 = line.indexOf('\t', t2 + 1);
    if (t1 != 5 || t2 < 0 || t3 < 0) continue;
    int m = line.substring(0, 2).toInt(), d = line.substring(3, 5).toInt();
    if (m < 1 || m > 12 || d < 1 || d > 31) continue;
    int yy = y, n = daysTo(y, m, d);
    if (n < 0) n = daysTo(++yy, m, d);
    if (n < 0 || n > lead) continue;
    int born = line.substring(t1 + 1, t2).toInt();
    hits.push_back({n, born > 1800 && born <= yy ? yy - born : 0, line[t2 + 1], line.substring(t3 + 1)});
  }
  f.close();
  std::stable_sort(hits.begin(), hits.end(), [](const DateHit &a, const DateHit &b) { return a.days < b.days; });
  if (hits.size() > maxN) hits.resize(maxN);
  return hits;
}
static int datesLead(const ShowItem &it) { return it.lead >= 0 ? it.lead : 7; }
// The first text that fits the width.
static String fitLabel(std::initializer_list<String> tries) {
  String last;
  for (const String &s : tries) { last = s; if (s.length() && (smOn() || labelW(s) <= W - 2)) return s; }   // small walls: the longest one, it slides
  return last;
}
static void playDates(const ShowItem &item) {
  if (!timeValid()) return;
  SmallView sv;
  auto hits = datesComing(datesLead(item), 6);
  pjLabels = isPJ(item.font);
  for (auto &h : hits) {
    ShowItem it = item;
    if (h.days == 0) it.effect = FX_FIREWORKS;                  // the big day
    String nm = upcase(h.name), big, l1, l2, n = String(h.years);
    if (h.days == 0) {
      big = nm;                                                 // the name big; too long for that: under "TODAY!"
      l1 = h.kind == 'b' ? "HAPPY BIRTHDAY" : h.kind == 'a' ? "HAPPY ANNIVERSARY" : "TODAY";
      l2 = h.years ? (h.kind == 'b' ? "TURNS " + n : h.kind == 'a' ? n + " YEARS" : "") : "";
      fitBig(it.font, big, W - 2, 0);
      if (smOn() || textWidth(big) > W - 2) { big = "TODAY!"; if (h.kind == 'o') l1 = ""; l2 = fitLabel({l2.length() ? nm + " " + l2 : "", nm}); }
    } else {
      big = String(h.days);
      l1 = h.days == 1 ? "DAY UNTIL" : "DAYS UNTIL";
      if (h.kind == 'b') l2 = fitLabel({h.years ? nm + " TURNS " + n : "", nm + "'S BIRTHDAY", nm + "'S BDAY", nm});
      else if (h.kind == 'a') l2 = fitLabel({nm + "'S ANNIVERSARY", h.years ? nm + " " + n + " YRS" : "", nm + "'S ANNIV", nm});
      else l2 = nm;
    }
    effectInit(it); FxGuard fxg;
    uint32_t total = (it.sec ? it.sec : 6) * 1000UL, start = millis(), frame = 0;
    shownValid = false;
    while (millis() - start < total || wxHold(millis() - start - total)) {
      uint32_t t0 = millis();
      paintBackground(it, frame);
      if (smOn()) smCount(it, big, l1, l2, 0, frame, millis());   // xsmall.ino
      else {
        fitBig(it.font, big, W - 2, 0);
        drawText(big, (W - textWidth(big)) / 2, textBaseline(curFont, 0, 40), it, millis());
        if (l1.length()) labelC(l1, W / 2, 42, th().main);
        if (l2.length()) labelC(l2, W / 2, 53, th().acc);
      }
      pushCanvas();
      frame++;
      if (waitFrame(t0, 40)) return;
    }
  }
}
