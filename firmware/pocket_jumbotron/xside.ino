// ---------- Two panels: the clock stays on one, the show plays on the other ----------
// With two 128x64 panels next to each other or stacked (or 4x2 / 2x4 P5; wall.h wallTwo) the wall has room for two whole
// pictures. wallSide 0 = the same picture on both. 1 or 2 = the time, the weather and what matters next (the clean big
// clock, xlive.ino) stay on the first or second one all the time, and the show plays on the other. The show's own clock is
// not played then, it only says how this one looks (12/24 hours, color). Setup, address and upload screens are on both.
// The show must not stumble over it: this one is drawn in the time that is left before the show's next frame
// (sideService, called by waitMs), in two steps: the picture (sideDraw, as often as there is time, at least once a
// second), then only the rows that changed, one row of the chain at a time. The seconds line has its own way in
// (sideBar): one more LED every 0.47 s, right on time, however busy the show is.
#if HAS_SIDE
static PixRow *sideCanvas = nullptr;
static uint32_t sideAt = 0, sideMinAt = 0, sideCost = 6;   // when it was drawn, when the minute began to change, ms a drawing takes
static uint64_t sideRows = 0;                    // rows of the picture that still have to go to the panel
static uint32_t sideSum[H];                      // checksum of every row the panel shows
static int sideFull = 0;                         // LEDs lit in the seconds line
static const int SIDE_BAR = 44;                  // its row (hlFrameC)
static decltype(hl) sideHl;                      // the clock's own state: the show may play a big clock at the same time
static int sideNews = -1;                        // which 20 seconds the weather and the news were read in
static HlIn sideIn; static std::vector<HlSay> sideSay;
static bool sideAway = false;                    // a picture is on both panels (bothShow, player.ino): no clock until the next ordinary one
void sideLeave() { sideAway = true; shownValid = false; roamGone(); }
static bool sideStay = false;                    // a new show is coming in, and the clock stays on its panel (sideHold)
static struct { uint32_t fg; bool themed, rainbow, h24, known; } sideLook;   // how the show's clock looked: the show is gone while a new one comes in
static void sideDraw();
static bool sidePush(uint64_t rows);

bool sideOn() { return wallSide && wallTwo() && timeValid() && !panelFast; }   // before the clock is set: the show on both
// Which of the two pictures the show draws on now: 0, 1, or -1 = both.
int sidePart() {
  static bool was = false;
  const bool on = sideOn() && !tuneUntil;
  if (on != was) { was = on; shownValid = false; }
  if (sideAway) {                                  // back again: the whole clock at once, with the show's picture
    sideAway = false; shownValid = false; sideFull = 0; sideHl.cur[0] = 0; sideHl.mv = 0;
    if (on && sideCanvas) { sideDraw(); sideAt = millis() | 1; sidePush(~0ULL); }
  }
  if (!shownValid) sideRows = ~0ULL;               // something else was on the panels, or the colors changed
  return on ? wallSide == 1 : -1;
}
void sideBack() { if (sideAway) sidePart(); }      // nothing left to play: the clock doesn't stay away
static const ShowItem *sideClock() { for (const ShowItem &c : playlist) if (c.type == 'c' && itemActive(c)) return &c; return nullptr; }
// Leave this item of the show out: a clock, and there is something else to play.
bool sideHas(const ShowItem &it) {
  if (it.type != 'c' || !sideOn()) return false;
  if (wallOne) { for (const ShowItem &c : playlist) if (c.type == 'w' && itemActive(c) && !itemSkipped(c)) return true; return false; }   // (it plays the weather, xone.ino)
  for (const ShowItem &c : playlist) if (c.type != 'c' && itemActive(c) && !itemSkipped(c)) return true;
  return false;
}
static void sideWeather() {                        // a show without weather: this clock asks for it
  for (const ShowItem &c : playlist) if (c.type == 'w') return;
  if (!geoOk || wxBusy()) return;
  const String here = String(geoUsesF() ? "F," : "C,") + String(geoLat, 3) + "," + String(geoLon, 3);
  if (wallOne) { wxAsk(here, wxDue(here, 0) & (WJ_FC | WJ_AIR), 0); return; }   // (its clock item plays both, xone.ino)
  if (!wx.ok || millis() - wx.at > WX_OK) wxAsk(here, wxDue(here, 0) & WJ_FC, 0);
}
static uint32_t sideSumOf(int y) {
  uint32_t a = 2166136261u; const uint32_t *p = (const uint32_t *)sideCanvas[y];
  for (size_t i = 0; i < sizeof(PixRow) / 4; i++) a = (a ^ p[i]) * 16777619u;
  return a;
}
static bool sidePush(uint64_t rows) {
  if (recvBusy()) { recvTouch(); return true; }    // the next squeezed picture has it (xstrip.ino)
  return wallPush((const uint8_t *)roamClockOut(), rows, gammaLutR, gammaLutG, gammaLutB, nullptr, nullptr, nullptr, wallSide == 1 ? 0 : 1);
}
static int sideFill() {                            // how far the seconds line is now, 1 to W
  struct timeval tv; gettimeofday(&tv, nullptr);
  return (tv.tv_sec % 60 * 1000 + tv.tv_usec / 1000) * W / 60000 + 1;
}
// The next LED of the seconds line, without drawing the rest again (about a millisecond).
static void sideBar(int32_t left) {
  static uint32_t due = 0;                         // waiting for a free moment since then
  if (wallOne) return;                             // no seconds there
  const int full = sideFill();
  if (full == sideFull) return;
  const uint32_t now = millis();
  if (!due) due = now | 1;
  if (left < 2 && now - due < 100) return;
  due = 0; sideFull = full;
  for (int x = 0; x < W; x++) { const uint32_t c = x < full ? sideIn.acc : 0x282C38; uint8_t *p = sideCanvas[SIDE_BAR][x]; p[0] = c >> 16; p[1] = c >> 8; p[2] = c; }
  roamClockNew(1ULL << SIDE_BAR);                  // (behind the buddy)
  sideSum[SIDE_BAR] = sideSumOf(SIDE_BAR);
  if (!sidePush(1ULL << SIDE_BAR)) sideRows |= 1ULL << SIDE_BAR;
}
static void sideDraw() {
  const uint32_t now = millis();
  ShowItem it; it.fg = th().main;
  bool h24 = !geoUsesF();
  if (const ShowItem *c = sideClock()) sideLook = {c->fg, c->themed, c->rainbow, c->extra == "24", true};
  else if (!holdStop()) sideLook.known = false;
  if (sideLook.known) { it.fg = sideLook.themed ? th().main : sideLook.fg; it.rainbow = sideLook.rainbow; h24 = sideLook.h24; }
  // Everything the show may be in the middle of using is put back at the end.
  PixRow *const cv = canvas; const auto keep = hl; const uint8_t font = curFont, alpha = wxAlpha; const bool labels = pjLabels, edge = textEdge;
  canvas = sideCanvas; hl = sideHl; wxAlpha = 255; textEdge = false; pjLabels = true;
  time_t t = time(nullptr); struct tm lt; localtime_r(&t, &lt);
  if (sideNews < 0 || ((int)(now / 20000) != sideNews && !holdStop())) {   // (not in the middle of a Send: no show, and no download now)
    sideNews = now / 20000; sideWeather();
    hlRead(sideIn, it, LK_CLEAN); hlLines(sideSay, 120 - hlLineW("WED 24"), true);
  }
  sideIn.ink = it.rainbow ? hsv(now / 8 % 1536) : it.fg; if (!sideFull) sideFull = sideFill();   // (sideBar moves it on)
  sideIn.fill = sideFull;
  if (sideSay.empty()) sideIn.line = ""; else { const HlSay &l = sideSay[now / 5000 % sideSay.size()]; sideIn.line = l.s; sideIn.lineC = l.c; }
  char d[5]; snprintf(d, sizeof(d), h24 ? "%02d%02d" : "%2d%02d", h24 ? lt.tm_hour : lt.tm_hour % 12 ? lt.tm_hour % 12 : 12, lt.tm_min);
  if (!hl.cur[0]) strcpy(hl.cur, d);
  else if (!hl.mv && strcmp(d, hl.cur)) { hlGo(d, HM_STAMP); sideMinAt = now; }
  if (hl.mv) hl.j = (now - sideMinAt) / 40;        // by the clock, not by the frame: there may be time for few
  hl.n = now / 40 % 90000;
  if (wallOne) oneFrame(sideIn); else hlFrameC(sideIn);
  sideHl = hl; hl = keep; canvas = cv; wxAlpha = alpha; textEdge = edge; pjLabels = labels; setFont(font);
  uint64_t fresh = 0;
  for (int y = 0; y < H; y++) {
    const uint32_t a = sideSumOf(y);
    if (a != sideSum[y]) { sideSum[y] = a; fresh |= 1ULL << y; }
  }
  sideRows |= fresh | roamClockNew(fresh);
}
// left: ms until the show's next frame.
void sideService(int32_t left) {
  sideStay = false;                                // the show plays (again)
  if (!sideOn() || !canvas || tuneUntil || sideAway) return;
  if (!sideCanvas && !(sideCanvas = (PixRow *)ps_malloc(CANVAS_BYTES))) return;
  roamClock = sideCanvas; roamLeft = std::max<int>(roamLeft, std::min<int32_t>(left, 20));
  const uint32_t t0 = millis(), age = t0 - sideAt;
  const int half = wallHalf();
  if ((!sideAt || age >= (sideHl.mv ? 40 : 120)) && !(sideRows && age < 1000) && (left > (int32_t)sideCost + 1 || age >= 1000)) {
    sideDraw(); sideAt = t0 | 1;
    sideCost = std::max<uint32_t>(millis() - t0, sideCost - (sideCost > 3));
  }
  if (sideAt) sideBar(left - (int32_t)(millis() - t0));
  if (sideAt && !sideRows) sideRows |= roamStep(left - (int32_t)(millis() - t0));   // the buddy's visit
  // The rows, while there is time; when they have waited too long, one of them whatever the show does.
  bool must = age >= 1000;
  for (int r = 0; r < half && sideRows; r++) {
    uint64_t rows = 0; for (int y = r; y < H; y += half) rows |= 1ULL << y;
    if (!(sideRows & rows)) continue;
    if (!must && (int32_t)(millis() - t0) + 2 > left) return;
    must = false;
    if (!sidePush(rows)) return;
    sideRows &= ~rows;
  }
  // The buddy on a picture that stands still (a moving one takes it along, roamShow).
  if (roamDue && shownValid && !recvBusy() && millis() - roamShown > 60) for (int r = 0; r < half && roamDue; r++) {
    uint64_t rows = 0; for (int y = r; y < H; y += half) rows |= 1ULL << y;
    if (!(roamDue & rows)) continue;
    if ((int32_t)(millis() - t0) + 2 > left) return;
    if (!wallPush((const uint8_t *)roamOut[!roamClockPart()], rows, gammaLutR, gammaLutG, gammaLutB, pushDither ? linR : nullptr, linG, linB, !roamClockPart())) return;
    roamDue &= ~rows;
  }
}
// The phone sends a new show: "Receiving" is drawn straight on the show's panel only, the clock stays on the other one.
SideKeep::SideKeep() {
  roamGone();                                      // the buddy has left before anything is drawn
  if (!sideOn() || !canvas || tuneUntil) return;    // no clock now: on both, as always
  if (!sideCanvas && !(sideCanvas = (PixRow *)ps_malloc(CANVAS_BYTES))) return;
  if (!sideStay || sideAway) {                     // the first time: all of it, whatever was on the panels
    sideStay = true;
    if (sideAway) sideBack(); else { sideDraw(); sideAt = millis() | 1; sidePush(~0ULL); }
    sideRows = 0;
  }
  wallOnly = wallSide == 1 ? 1 : 0;
}
SideKeep::~SideKeep() { wallOnly = -1; }
// Meanwhile nothing else runs: called between two pieces of an upload and by loop(). A new LED in the seconds line, the rest
// once a second (every 40 ms while the minute changes): about 1% of the time, so the upload hardly notices.
void sideHold() {
  if (addrUntil) sideStay = false;                 // the address is on both panels: the whole clock again after it
  if (!sideStay || !holdPlayback || !sideOn() || !canvas || tuneUntil) return;
  if (millis() - sideAt >= (sideHl.mv ? 40u : 1000u)) {
    sideDraw(); sideAt = millis() | 1;
    if (sideRows && sidePush(sideRows)) sideRows = 0;
  }
  sideBar(100);
}
#else
SideKeep::SideKeep() {}
SideKeep::~SideKeep() {}
void sideHold() {}
int sidePart() { return -1; }
void sideLeave() {}
void sideBack() {}
bool sideHas(const ShowItem &) { return false; }
void sideService(int32_t) {}
#endif
