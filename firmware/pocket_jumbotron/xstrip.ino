// ---------- Two panels: the show goes on while the phone sends a new one ----------
// The show's panel moves its picture up and makes room for a strip at the bottom: RECEIVING #1  43% and a bar. The rest of
// the show keeps playing above it (the clock has its own panel, xside.ino). Photos, GIFs and videos can't: Send replaces their
// files and needs the room, so a show of nothing else shows "Receiving" on its panel, as before (SideKeep).
// recvShow (handleClear, web.ino) says which of the two it is. The file itself comes in on the other core (putRxTask).
#if HAS_SIDE
static const int RECV_H = 20, RECV_MS = 400;     // the strip's rows, and how long it takes to come up
static PixRow *recvPic = nullptr;                // the show's picture with the strip on it, as it goes to the panel
static char recvTitle[24] = "RECEIVING";
static int recvPct = -1;                         // -1 = not known yet: no bar
static bool recvNew = false;                     // the strip says something else now
static float recvPos = 0;                        // rows it is up now
static uint32_t recvFrom = 0, recvAt = 0, recvDrawn = 0;

// A new show begins to come in. Can this one go on? What it can't do without its files is taken out of it.
bool recvBegin() {
  recvShow = false;
  if (!sideOn() || !canvas || tuneUntil) return false;
  if (!recvPic && !(recvPic = (PixRow *)ps_malloc(CANVAS_BYTES))) return false;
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
  recvAt = now;
  const bool up = holdPlayback && recvShow && (int32_t)(now - recvFrom) >= 0;
  recvPos = up ? std::min<float>(RECV_H, recvPos + (float)dt * RECV_H / RECV_MS) : std::max<float>(0, recvPos - (float)dt * RECV_H / RECV_MS);
  return (int)recvPos;
}
// The picture for the panel: the canvas, or with the strip under it. The show moves up by half the strip, so what is in the
// middle of the picture stays in the middle of what can be seen.
const uint8_t *recvOver() {
  const int up = recvRows();
  recvDrawn = millis(); recvNew = false;
  if (!up || !recvPic) return (const uint8_t *)canvas;
  memcpy(recvPic, canvas[up / 2], sizeof(PixRow) * (H - up));
  memset(recvPic[H - up], 0, sizeof(PixRow) * up);
  PixRow *const cv = canvas; const uint8_t font = curFont; const bool edge = textEdge, mask = maskOn;
  canvas = recvPic; textEdge = false; maskOn = false;
  const int top = H - up;
  setFont(8);
  printAt(recvTitle, 4, top + 4 + pjf->cap, 0x4EE08A);
  if (recvPct >= 0) {
    char b[8]; snprintf(b, sizeof(b), "%d%%", recvPct);
    printAt(b, W - 4 - textWidth(b), top + 4 + pjf->cap, 0xFFFFFF);
    for (int y = 15; y < 18; y++) for (int x = 4; x < W - 4; x++) px(x, top + y, (x - 4) * 100 < recvPct * (W - 8) ? 0x4EE08A : 0x282C38);
  }
  canvas = cv; textEdge = edge; maskOn = mask; setFont(font);
  return (const uint8_t *)recvPic;
}
bool recvBusy() { return holdPlayback || recvPos > 0; }   // a new show is coming in, or its strip is still going down
// Between two pictures of the show (waitMs), for one that stands still: the strip moves, or its number changed.
void recvTick() {
  const bool up = holdPlayback && recvShow && (int32_t)(millis() - recvFrom) >= 0;
  if (!canvas || sideAway || !(up || recvPos > 0)) return;
  const bool moves = up ? recvPos < RECV_H : recvPos > 0;
  if (millis() - recvDrawn < (moves ? 40u : 250u) || !(moves || recvNew)) return;
  const uint32_t n = pushes; pushCanvas(); pushes = n;   // (no new picture of the show)
}
#else
bool recvBegin() { return false; }
void recvSay(const char *, int) {}
const uint8_t *recvOver() { return (const uint8_t *)canvas; }
bool recvBusy() { return holdPlayback; }
void recvTick() {}
#endif
