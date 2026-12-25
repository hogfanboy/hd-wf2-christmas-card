// ---------- Two panels: the show goes on while the phone sends a new one ----------
// Like the end of a film on TV: the picture makes room for a strip at the very bottom: RECEIVING #1  43% and a bar. The
// clock (xside.ino) makes that room, it gets shorter; the show keeps its size, and moves up when it is on the panel below.
// Next to each other the strip is under the clock, and the show stays where it is. Photos, GIFs and videos can't go on:
// Send replaces their files and needs the room, so a show of nothing else shows "Receiving" on its panel, as before
// (SideKeep). recvShow (handleClear, web.ino) says which of the two it is. The file comes in on the other core (putRxTask).
// Leaving out every 4th row, or blending rows, breaks or blurs thin letters. So the clock gives up the rows that show the
// least: empty ones, and those that look like the next one (the sides of the big digits). See sqChoose.
#if HAS_SIDE
static const int RECV_H = 16, RECV_MS = 400;     // the strip's rows, and how long it takes to come up
static uint32_t sqCost[H], sqNow[H];             // the clock's rows: how different each was from the next one lately, and is now
static uint8_t sqOut[RECV_H];                    // the ones to leave out, the least missed first
static uint32_t sqAt = 0, sqChose = 0;           // last looked at, last chosen (millis, 0 = never)
static uint8_t *recvPic = nullptr;               // the whole wall, as it goes to the panels
static uint32_t recvSum[2 * H];                  // checksum of every row the panels show
static bool recvAll = true;                      // something else was on them
static char recvTitle[24] = "RECEIVING";
static int recvPct = -1;                         // -1 = not known yet: no bar
static bool recvNew = false;                     // the strip or the clock changed
static float recvPos = 0;                        // rows it is up now
static uint32_t recvFrom = 0, recvAt = 0, recvDrawn = 0;
bool recvBusy() { return recvPos > 0; }          // the panels show one squeezed picture: nobody else draws on them
void recvTouch() { recvNew = true; }

// A new show begins to come in. Can this one go on? What it can't do without its files is taken out of it.
bool recvBegin() {
  recvShow = false;
  if (!sideOn() || !canvas || tuneUntil || !sideAt) return false;
  if (!recvPic && !(recvPic = (uint8_t *)ps_malloc(2 * CANVAS_BYTES))) return false;
  bool any = false;
  for (const ShowItem &c : playlist) any |= c.type != 'p' && c.type != 'c' && itemActive(c) && !itemSkipped(c);
  if (!any) return false;
  playlist.erase(std::remove_if(playlist.begin(), playlist.end(), [](const ShowItem &c) { return c.type == 'p'; }), playlist.end());
  playOrder.clear(); playIdx = 0;
  strcpy(recvTitle, "RECEIVING"); recvPct = -1; recvNew = true;
  recvFrom = millis() + 700;                       // nothing but words changed: the new show is there before the strip is
  return recvShow = true;
}
void recvSay(const char *title, int pct) {         // title nullptr = as it is
  if (title) { snprintf(recvTitle, sizeof(recvTitle), "%s", title); for (char *p = recvTitle; *p; p++) *p = toupper(*p); recvFrom = millis(); recvNew = true; }
  if (pct != recvPct) { recvPct = pct; recvNew = true; }
}
static int recvRows() {                            // how far up the strip is now
  const uint32_t now = millis(), dt = std::min<uint32_t>(now - recvAt, 60);
  if (now - recvAt > 1000) recvPos = 0;            // something else had the panels for a while
  recvAt = now;
  const bool up = holdPlayback && recvShow && (int32_t)(now - recvFrom) >= 0;
  recvPos = up ? std::min<float>(RECV_H, recvPos + (float)dt * RECV_H / RECV_MS) : std::max<float>(0, recvPos - (float)dt * RECV_H / RECV_MS);
  return (int)recvPos;
}
// Which rows this picture can do without. Chosen again only when others are clearly better: every change moves a part of the
// picture by a row.
static void sqChoose() {
  const PixRow *p = sideCanvas;
  const uint32_t t = millis();
  uint32_t moved = 0, all = 0;
  for (int y = 0; y < H; y++) {
    uint32_t d = 0;
    if (y < H - 1) { const uint8_t *a = p[y][0], *b = p[y + 1][0]; for (size_t i = 0; i < sizeof(PixRow); i++) d += abs(a[i] - b[i]); }
    if (y > SIDE_BAR && d) d += 20000;             // the line of small letters stays whole
    moved += sqChose ? (d > sqNow[y] ? d - sqNow[y] : sqNow[y] - d) : 0; all += d;
    sqNow[y] = d;
  }
  const bool cut = !sqChose || t - sqAt > 500 || moved > all;   // another screen
  const uint32_t keep = cut ? 0 : 256 - std::min<uint32_t>((t - sqAt) / 8, 64);   // a row that was needed is let go of over 2 s
  for (int y = 0; y < H; y++) sqCost[y] = std::max(sqNow[y], (sqCost[y] >> 8) * keep);
  sqAt = t;
  if (!cut && t - sqChose < 1500) return;
  uint8_t out[RECV_H]; uint32_t near[H] = {}, was = 0, is = 0; bool gone[H] = {};
  for (int k = 0; k < RECV_H; k++) {
    int best = -1;
    for (int y = 0; y < H; y++) if (!gone[y] && (best < 0 || sqCost[y] + near[y] < sqCost[best] + near[best])) best = y;
    out[k] = best; gone[best] = true; is += sqCost[best]; was += cut ? 0 : sqCost[sqOut[k]];
    for (int y = 0; y < H; y++) near[y] += 3000 / std::max(1, abs(y - best));   // from all over the picture, not all in one place
  }
  if (cut || was > is * 2 + 6000) { memcpy(sqOut, out, RECV_H); sqChose = t | 1; }
}
// The show has a new picture (pushCanvas). True: it is on the panels, with the clock and the strip.
bool recvPush() {
  const bool was = recvPos > 0;
  const int up = recvRows();
  if (!was && recvPos <= 0) return false;
  if (!recvPic || !sideCanvas) return false;
  const uint32_t t = millis();
  recvDrawn = t; recvNew = false;
  if (!was || !shownValid) recvAll = true;
  const bool tall = wallH() == 2 * H;               // one above the other, or next to each other
  const int ww = tall ? W : 2 * W, wh = tall ? 2 * H : H, stride = ww * 3;
  const int at = wallSide == 1 ? 0 : 1;            // which of the two pictures is the clock
  sqChoose();
  uint64_t gone = 0; for (int k = 0; k < up; k++) gone |= 1ULL << sqOut[k];
  uint8_t *o = recvPic + (tall ? 0 : at * W * 3);
  auto put = [&](const PixRow *p, uint64_t skip) { for (int y = 0; y < H; y++) if (!(skip >> y & 1)) { memcpy(o, p[y], sizeof(PixRow)); o += stride; } };
  if (tall && at) put(canvas, 0);
  put(sideCanvas, gone);
  uint8_t *const under = o;                        // next to each other: the strip goes here
  if (!tall) o = recvPic + !at * W * 3;
  if (!tall || !at) put(canvas, 0);
  if (up) {                                        // the strip
    static PixRow *strip = nullptr;
    if (!strip) strip = (PixRow *)ps_malloc(CANVAS_BYTES);
    if (strip) {
      PixRow *const cv = canvas; const uint8_t font = curFont; const bool edge = textEdge, mask = maskOn;
      canvas = strip; textEdge = false; maskOn = false;
      memset(strip, 0, sizeof(PixRow) * RECV_H);
      setFont(8);
      char b[8] = ""; if (recvPct >= 0) snprintf(b, sizeof(b), "%d%%", recvPct);
      printAt(recvTitle, 4, 3 + pjf->cap, 0x4EE08A);
      printAt(b, W - 4 - textWidth(b), 3 + pjf->cap, 0xFFFFFF);
      canvas = cv; textEdge = edge; maskOn = mask; setFont(font);
      if (recvPct >= 0) for (int y = RECV_H - 3; y < RECV_H - 1; y++) for (int x = 4; x < W - 4; x++) {
        const uint32_t c = (x - 4) * 100 < recvPct * (W - 8) ? 0x4EE08A : 0x282C38; uint8_t *q = strip[y][x]; q[0] = c >> 16; q[1] = c >> 8; q[2] = c;
      }
      o = tall ? recvPic + (wh - up) * stride : under;
      for (int y = 0; y < up; y++, o += stride) memcpy(o, strip[y], sizeof(PixRow));
    }
  }
  bool diff[2 * H]; uint64_t chain = 0;
  for (int y = 0; y < wh; y++) {
    uint32_t a = 2166136261u; const uint32_t *p = (const uint32_t *)(recvPic + y * stride);
    for (int i = 0; i < stride / 4; i++) a = (a ^ p[i]) * 16777619u;
    diff[y] = recvAll || a != recvSum[y]; recvSum[y] = a;
  }
  const int half = wallHalf(), n = wallChain();
  for (int r = 0; r < half; r++) for (int s = 0; s < n; s++) if (diff[wallSegs[r * n + s].yTop] || diff[wallSegs[r * n + s].yBot]) chain |= 1ULL << r;
  recvAll = !wallPush(recvPic, chain, gammaLutR, gammaLutG, gammaLutB, pushDither ? linR : nullptr, linG, linB, -1, true);
  shownValid = recvPos > 0;                         // down again: each panel gets its own picture back, all of it
  return true;
}
// Between two pictures of the show (waitMs), for one that stands still: the strip moves, or its number or the clock changed.
void recvTick() {
  const bool up = holdPlayback && recvShow && (int32_t)(millis() - recvFrom) >= 0;
  if (!canvas || sideAway || !(up || recvPos > 0)) return;
  const bool moves = up ? recvPos < RECV_H : recvPos > 0;
  if (millis() - recvDrawn < (moves ? 40u : 80u) || !(moves || recvNew)) return;
  const uint32_t n = pushes; pushCanvas(); pushes = n;   // (no new picture of the show)
}
#else
bool recvBegin() { return false; }
void recvSay(const char *, int) {}
bool recvPush() { return false; }
bool recvBusy() { return false; }
void recvTick() {}
#endif
