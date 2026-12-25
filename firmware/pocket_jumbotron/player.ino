// GIF and full-color (.pjm) players, the RGB canvas and pushing it to the panel.

// ---- AnimatedGIF file callbacks (stream from LittleFS) ----
static File gifFile;
void *gifOpen(const char *name, int32_t *size) {
  gifFile = LittleFS.open(name, "r");
  if (!gifFile) return nullptr;
  *size = gifFile.size();
  return &gifFile;
}
void gifClose(void *h) { if (h) static_cast<File *>(h)->close(); }
int32_t gifRead(GIFFILE *f, uint8_t *buf, int32_t len) {
  File *file = static_cast<File *>(f->fHandle);
  int32_t n = std::min(len, f->iSize - f->iPos);
  if (n <= 0) return 0;
  n = file->read(buf, n);
  f->iPos = file->position();
  return n;
}
int32_t gifSeek(GIFFILE *f, int32_t pos) {
  File *file = static_cast<File *>(f->fHandle);
  file->seek(pos);
  f->iPos = file->position();
  return f->iPos;
}

// GIF "disposal" says what to do with a frame's area *after* it has been shown, before the next frame.
// 2 = clear it to background, 3 = restore what was there before it. We remember the previous frame's
// rule and apply it when the next frame starts (including when the animation loops back to frame 1).
struct PendingDisposal { uint8_t method; int x, y, w, h; } pending = {0, 0, 0, 0, 0};

#if HAS_FINE
static FineLut fineLut() { return {gammaLutR, gammaLutG, gammaLutB, pushDither ? linR : nullptr, linG, linB}; }
#endif
static void ditherCheck() {                        // dark-shade smoothing switched on or off: draw everything again
  static bool last = false;
  if (pushDither != last) { last = pushDither; shownValid = false; }
}
// Pictures are put together here: the canvas, or 256x128 in bigPic when the file has that size (made for a wall with that
// many LEDs, fine.h; on a smaller one it is shown at half size), or 256x64 / 128x128 for both of two panels (bothShow).
static uint8_t *pic = nullptr, *bigPic = nullptr;
static int picW = W, picH = H;
static bool bothSize(int w, int h) { return HAS_SIDE && ((w == 2 * W && h == H) || (w == W && h == 2 * H)); }   // a picture made for two panels
static size_t picBytes() { return (size_t)picW * picH * 3; }
static void picStart(int w, int h) {               // w, h: the file's size. Black.
  pic = (uint8_t *)canvas; picW = W; picH = H;
#if HAS_FINE
  if (w == FINE_W && h == FINE_H && (bigPic || (bigPic = (uint8_t *)ps_malloc(FINE_W * FINE_H * 3)))) { pic = bigPic; picW = FINE_W; picH = FINE_H; }
#endif
  if (bothSize(w, h) && (bigPic || (bigPic = (uint8_t *)ps_malloc(w * h * 3)))) { pic = bigPic; picW = w; picH = h; }
  memset(pic, 0, picBytes());
}
// A picture for both panels: the clock steps aside until the next ordinary one (xside.ino). On another wall it is shown at half size.
static void bothShow(const uint8_t *rgb, int w, int h) {
  if (wallTwo(w, h)) {
    pushes++; ditherCheck(); sideLeave();
    if (wallPush(rgb, ~0ULL, gammaLutR, gammaLutG, gammaLutB, pushDither ? linR : nullptr, linG, linB, -1, true)) return;
  }
  memset(canvas, 0, CANVAS_BYTES);
  const int x0 = (W - w / 2) / 2, y0 = (H - h / 2) / 2;
  for (int y = 0; y < h / 2; y++) for (int x = 0; x < w / 2; x++) { const uint8_t *p = rgb + (2 * y * w + 2 * x) * 3, *q = p + w * 3; for (int c = 0; c < 3; c++) canvas[y0 + y][x0 + x][c] = (p[c] + p[c + 3] + q[c] + q[c + 3] + 2) >> 2; }
  pushCanvas();
}
static void picShow() {
  if (pic == bigPic && bothSize(picW, picH)) { bothShow(pic, picW, picH); return; }
#if HAS_FINE
  if (picW != W) {
    if (fineOn()) { pushes++; ditherCheck(); finePushRgb(bigPic, !shownValid, fineLut()); shownValid = true; return; }
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { const uint8_t *p = bigPic + (2 * y * FINE_W + 2 * x) * 3, *q = p + FINE_W * 3; for (int c = 0; c < 3; c++) canvas[y][x][c] = (p[c] + p[c + 3] + q[c] + q[c + 3] + 2) >> 2; }
  }
#endif
  pushCanvas();
}
static void picEnd() { free(bigPic); bigPic = nullptr; }
static void fillRect(int x0, int y0, int w, int h, const uint8_t *src) {
  for (int y = std::max(0, y0); y < std::min(picH, y0 + h); y++)
    for (int x = std::max(0, x0); x < std::min(picW, x0 + w); x++)
      for (int c = 0; c < 3; c++) pic[(y * picW + x) * 3 + c] = src ? src[(y * picW + x) * 3 + c] : 0;
}

static void beginFrame(GIFDRAW *d) {
  if (pending.method == 2) fillRect(pending.x, pending.y, pending.w, pending.h, nullptr);
  else if (pending.method == 3 && saved) fillRect(pending.x, pending.y, pending.w, pending.h, saved);
  pending = {d->ucDisposalMethod, d->iX + offX, d->iY + offY, d->iWidth, d->iHeight};
  if (pending.method == 3) { if (!saved) saved = (uint8_t *)malloc(picBytes()); if (saved) memcpy(saved, pic, picBytes()); }
}

// Called once per line of each frame: composite into the canvas (skips transparent pixels).
void gifDraw(GIFDRAW *d) {
  if (d->y == 0) beginFrame(d);
  int y = d->iY + d->y + offY;
  if (y < 0 || y >= picH) return;
  const uint8_t *pal = d->pPalette24;
  const uint8_t *src = d->pPixels;
  int x0 = d->iX + offX;
  uint8_t *row = pic + y * picW * 3;
  for (int i = 0; i < d->iWidth; i++) {
    uint8_t idx = src[i];
    if (d->ucHasTransparency && idx == d->ucTransparent) continue;
    int x = x0 + i;
    if (x < 0 || x >= picW) continue;
    const uint8_t *c = pal + idx * 3;
    row[x * 3] = c[0]; row[x * 3 + 1] = c[1]; row[x * 3 + 2] = c[2];
  }
}

// Single-buffered: only rows that changed since the last push are redrawn, which keeps each update
// short (less chance of a visible half-drawn frame). rowsChanged (panel_rows.cpp) knows them by a checksum per row.
// panelPushFast (panel_rows.cpp) builds whole panel rows at once; pixel by pixel is the fallback.
void pushCanvas() {
  pushes++;
  ditherCheck();
  const int part = sidePart();                            // two panels, one of them with the clock (xside.ino); -1 = everywhere
  { static uint32_t last = 0; const uint32_t now = millis();   // does a radar load hold up the screen? (/api/info radar gapMs)
    if (rdLoading && last && now - last > rdStat.gapMs) rdStat.gapMs = now - last;
    last = rdLoading ? now : 0; }
#if HAS_FINE
  if (fineOn()) { finePushCanvas((const uint8_t *)canvas, !shownValid, fineLut()); shownValid = true; return; }   // 256x128 wall
#endif
  if (part >= 0 && recvPush()) return;                    // a new show is coming in: both panels squeezed, with a strip at the bottom (xstrip.ino)
  const uint8_t *rgb = (const uint8_t *)canvas;
  uint64_t changed = rowsChanged(rgb);
  if (doubleBuffered || !shownValid) changed = ~0ULL;     // draw everything
  shownValid = true;
#if HAS_SIDE
  if (part >= 0) rgb = roamShow(rgb, changed);            // the buddy may be on this panel (xroam.ino)
#endif
  if (!changed) return;
  const uint16_t *lin = pushDither ? linR : nullptr;
  if (wallStd() ? panelPushFast(rgb, changed, gammaLutR, gammaLutG, gammaLutB, lin, linG, linB)
                : wallPush(rgb, changed, gammaLutR, gammaLutG, gammaLutB, lin, linG, linB, part)) {   // wall.cpp: other panels and walls
    if (doubleBuffered) panel->flipDMABuffer();
    return;
  }
  dmaWriteBackBegin();   // PSRAM panel: one cache flush for the whole fallback draw (dma_writeback.cpp)
  for (int y = 0; y < H; y++)
    if (changed >> y & 1)
      for (int x = 0; x < W; x++)
        panel->drawPixelRGB888(x, y, gammaLutR[canvas[y][x][0]], gammaLutG[canvas[y][x][1]], gammaLutB[canvas[y][x][2]]);
  dmaWriteBackEnd();
  if (doubleBuffered) panel->flipDMABuffer();
}

void showMessage(const char *line1, const char *line2) {
  if (wallSmall()) { smNote(upcase(line1), SM_GOLD, upcase(line2), SM_SKY, "", 0, true); return; }
  panel->clearScreen();
  panel->setTextColor(panel->color565(255, 190, 60));
  panel->setCursor(2, 20); panel->print(line1);
  panel->setTextColor(panel->color565(90, 200, 255));
  panel->setCursor(2, 34); panel->print(line2);
  if (doubleBuffered) panel->flipDMABuffer();
}

bool playerAlloc() {
  if (!gifp) { gifp = new (std::nothrow) AnimatedGIF(); if (gifp) gifp->begin(GIF_PALETTE_RGB888); }   // nothrow: a failed new would abort
  if (!canvas) canvas = (PixRow *)calloc(1, CANVAS_BYTES);
  shownValid = false;
  return gifp && canvas;
}
// Lends out what drawn screens can do without (the GIF player) while the weather task needs room for HTTPS. The canvas
// stays, so effects, clocks and weather keep moving.
void playerLend() { delete gifp; gifp = nullptr; }
bool playerWhole() { return gifp && canvas; }
void playerFree() {
  wxWait(true);                                  // the weather task may be using what was lent to it
  delete gifp; gifp = nullptr;
  free(canvas); canvas = nullptr;
  free(saved); saved = nullptr;
}
// Plays one GIF. sec 0: loops short ones to 8 s, cuts long ones at ~20 s. sec > 0: exactly that long.
void playOne(const String &name, uint16_t sec) {
  if (!gif.open(name.c_str(), gifOpen, gifClose, gifRead, gifSeek, gifDraw)) {
    Serial.printf("  can't open %s (err %d)\n", name.c_str(), gif.getLastError());
    return;
  }
  playing = true;
  picStart(gif.getCanvasWidth(), gif.getCanvasHeight());
  offX = (picW - gif.getCanvasWidth()) / 2;
  offY = (picH - gif.getCanvasHeight()) / 2;
  pending.method = 0;
  shownValid = false;                            // other screens may have been drawn since
  uint32_t start = millis(), frames = 0, loops = 0;
  for (;;) {
    uint32_t t0 = millis();
    int delayMs = 0;
    int more = gif.playFrame(false, &delayMs);
    picShow();
    frames++;
    if (delayMs < 20) delayMs = 100;            // GIFs with 0 delay: browsers use ~100 ms
    int32_t wait = delayMs - (int32_t)(millis() - t0);
    if (waitMs(wait > 0 ? wait : 0)) break;        // button / phone / address screen interrupts
    if (buttonAction || holdPlayback || addrUntil || tuneUntil) break;
    if (sec && millis() - start >= sec * 1000UL) break;
    if (more <= 0) {                             // end of one loop
      loops++;
      uint32_t elapsed = millis() - start;
      if (more < 0 || (!sec && elapsed >= MIN_SHOW_MS)) break;
      gif.reset();
      memset(pic, 0, picBytes());       // each loop starts from a blank screen, like browsers do
      pending.method = 0;
    } else if (!sec && millis() - start > MAX_SHOW_MS && loops > 0) break;
    if (!sec && millis() - start > MAX_SHOW_MS * 2) break;  // very long single loop: hard stop
  }
  uint32_t ms = millis() - start;
  Serial.printf("  %-36s %3dx%-3d %4u frames %2u loops %5.1f fps\n", name.c_str(), gif.getCanvasWidth(), gif.getCanvasHeight(),
                (unsigned)frames, (unsigned)loops, frames * 1000.0f / (ms ? ms : 1));
  gif.close();
  playing = false;
  if (saved) { free(saved); saved = nullptr; }
  picEnd();
}

// Startup screen: the "POCKET JUMBOTRON" arcade marquee, built into the firmware (intro_gif.h), two loops
// (~5 s). A button press skips it.
void playIntro() {
  if (wallSmall()) { smIntro(); while (digitalRead(BUTTON_PIN) == LOW) delay(5); return; }
  if (!gif.open((uint8_t *)INTRO_GIF, INTRO_GIF_LEN, gifDraw)) return;
  picStart(gif.getCanvasWidth(), gif.getCanvasHeight());
  offX = (picW - gif.getCanvasWidth()) / 2;
  offY = (picH - gif.getCanvasHeight()) / 2;
  pending.method = 0;
  shownValid = false;
  for (int loops = 0; loops < 2;) {
    uint32_t t0 = millis();
    int delayMs = 0;
    if (gif.playFrame(false, &delayMs) <= 0) { loops++; gif.reset(); memset(pic, 0, picBytes()); pending.method = 0; }
    picShow();
    if (delayMs < 20) delayMs = 100;
    while ((int32_t)(millis() - t0) < delayMs) { if (digitalRead(BUTTON_PIN) == LOW) loops = 2; delay(2); }
  }
  gif.close();
  free(saved); saved = nullptr;
  picEnd();
  while (digitalRead(BUTTON_PIN) == LOW) delay(5);   // don't count the skip press as a button action
}

// ---------- Full-color JPEG-frame pictures (.pjm) ----------
static int jpegDraw(JPEGDRAW *d) {
  const uint32_t *px = (const uint32_t *)d->pPixels;
  for (int y = 0; y < d->iHeight; y++) {
    int yy = d->y + y;
    if (yy >= picH) break;
    for (int x = 0; x < d->iWidthUsed; x++) {
      int xx = d->x + x;
      if (xx >= picW) continue;
      uint32_t c = px[y * d->iWidth + x];            // 0xAABBGGRR
      uint8_t r = c, g = c >> 8, b = c >> 16;
      // Black floor: JPEG leaves faint noise in black areas that dimly lights LEDs in odd colors; make it black.
      if (r < 16 && g < 16 && b < 16) r = g = b = 0;
      uint8_t *p = pic + (yy * picW + xx) * 3;
      p[0] = r; p[1] = g; p[2] = b;
    }
  }
  return 1;
}

static const uint32_t PJM_MAX = HAS_FINE ? 160 * 1024 : 32768;   // biggest picture (JPEG bytes); 256x128 ones need more
void playPjm(const ShowItem &it) {
  File f = LittleFS.open(it.file, "r");
  char magic[4];
  if (!f || f.read((uint8_t *)magic, 4) != 4 || memcmp(magic, "PJM1", 4)) { Serial.printf("  bad pjm %s\n", it.file.c_str()); return; }
  // The buffer only needs to hold this file's biggest frame (usually 5-12 KB): asking for less than a fixed
  // 24 KB keeps full-color pictures working when the heap is fragmented (after weather fetches, uploads...).
  size_t CAP = 0;
  for (uint8_t hdr[8]; f.read(hdr, 8) == 8;) {
    uint32_t len = hdr[0] | hdr[1] << 8 | hdr[2] << 16 | (uint32_t)hdr[3] << 24;
    if (len <= PJM_MAX && len > CAP) CAP = len;
    f.seek(f.position() + len);
  }
  f.seek(4);
  JPEGDEC *jpeg = new (std::nothrow) JPEGDEC();
  uint8_t *buf = CAP ? (uint8_t *)malloc(CAP) : nullptr;
  if (!jpeg || !buf) {
    Serial.printf("  no memory for jpeg (frame %u, free %u, largest block %u)\n", (unsigned)CAP, (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
    delete jpeg; free(buf); f.close(); return;
  }
  playing = true;
  shownValid = false;
  uint32_t start = millis(), frames = 0, loops = 0;
  bool sized = false;                            // the first picture says how big they all are
  uint32_t limit = it.sec ? it.sec * 1000UL : 0;
  for (;;) {
    uint32_t t0 = millis();
    uint8_t hdr[8];
    if (f.read(hdr, 8) != 8) {                                   // end of one loop
      loops++;
      uint32_t el = millis() - start;
      if (!frames) break;
      if (limit ? el >= limit : el >= MIN_SHOW_MS) break;
      f.seek(4);
      continue;
    }
    uint32_t len = hdr[0] | hdr[1] << 8 | hdr[2] << 16 | (uint32_t)hdr[3] << 24;
    int delayMs = hdr[4] | hdr[5] << 8;
    if (len > CAP) { f.seek(f.position() + len); continue; }
    if (f.read(buf, len) != (int)len) break;
    if (jpeg->openRAM(buf, len, jpegDraw)) {
      if (!sized) { sized = true; picStart(jpeg->getWidth(), jpeg->getHeight()); }
      jpeg->setPixelType(RGB8888);
      jpeg->decode(0, 0, 0);
      jpeg->close();
    }
    if (sized) picShow();
    frames++;
    if (delayMs < 20) delayMs = 100;
    uint32_t el = millis() - start;
    if (limit && el >= limit) break;
    if (!limit && el > MAX_SHOW_MS && loops > 0) break;
    if (!limit && el > MAX_SHOW_MS * 2) break;
    int32_t wait = delayMs - (int32_t)(millis() - t0);
    if (waitMs(wait > 0 ? wait : 0)) break;
    if (buttonAction || holdPlayback || addrUntil || tuneUntil) break;
  }
  uint32_t ms = millis() - start;
  Serial.printf("  %-36s jpeg %4u frames %2u loops %5.1f fps\n", it.file.c_str(), (unsigned)frames, (unsigned)loops, frames * 1000.0f / (ms ? ms : 1));
  free(buf);
  delete jpeg;
  picEnd();
  f.close();
  playing = false;
}

// ---------- Videos (.pjv), both boards ----------
// Formats (all start "PJVn", u16 width, u16 height, ...): PJV3 = H.264 (below; every board, 1x; 2x needs HAS_PSRAM),
// PJV1/PJV2 = raw frames and PJV4 = long streamed H.264 (HAS_PSRAM boards). The board-specific players follow.
// A video is a file (LittleFS / SD) or an entry of the raw video store; these read either one.
static File pjvFile; static int pjvVs = -1; static uint32_t pjvPos = 0;
static size_t pjvRead(void *dst, size_t n) {
  size_t all = 0;
  while (all < n) {                              // in pieces, so a big video on a slow SD card doesn't look like a freeze (hangBeat)
    const size_t k = std::min<size_t>(n - all, 262144);
    const size_t got = pjvVs >= 0 ? vsRead(pjvVs, pjvPos, (uint8_t *)dst + all, k) : pjvFile.read((uint8_t *)dst + all, k);
    pjvPos += got; all += got;
    hangBeat();
    if (got != k) break;
  }
  return all;
}
static bool pjvSeek(uint32_t pos) { pjvPos = pos; return pjvVs >= 0 ? true : pjvFile.seek(pos); }
static inline uint8_t clip8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static void yuvToRgb(const uint8_t *pic, int vw, int vh, uint8_t *d) {   // to 128x64, or as it is for two panels (bothSize)
  const uint8_t *Y = pic, *U = pic + vw * vh, *V = U + (vw / 2) * (vh / 2);
  const bool twice = vw == 2 * W && vh == 2 * H;
  const int w = twice ? W : vw, h = twice ? H : vh;
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++, d += 3) {
    int yy, u, v;
    if (twice) {                                       // 2x: average 4 luma samples, chroma is already one per pixel
      const uint8_t *p = Y + (2 * y) * vw + 2 * x;
      yy = (p[0] + p[1] + p[vw] + p[vw + 1] + 2) >> 2;
      u = U[y * (vw / 2) + x] - 128; v = V[y * (vw / 2) + x] - 128;
    } else {
      yy = Y[y * vw + x];
      u = U[(y >> 1) * (vw / 2) + (x >> 1)] - 128; v = V[(y >> 1) * (vw / 2) + (x >> 1)] - 128;
    }
    d[0] = clip8(yy + ((359 * v) >> 8));
    d[1] = clip8(yy - ((88 * u + 183 * v) >> 8));
    d[2] = clip8(yy + ((454 * u) >> 8));
  }
}
// The pictures waiting between decoder and panel: RGB (128x64, or 256x64 / 128x128 for two panels), or on a 256x128 wall a 2x video's own 256x128 I420
// (the push turns it into colors, on the other core). Both players below use these.
#if HAS_FINE
static bool vidFine(int vw, int vh) { return fineOn() && vw == 2 * W && vh == 2 * H; }
#else
static bool vidFine(int, int) { return false; }
#endif
static size_t vidBytes(int vw, int vh) { return vidFine(vw, vh) ? (size_t)vw * vh * 3 / 2 : bothSize(vw, vh) ? (size_t)vw * vh * 3 : CANVAS_BYTES; }
static bool vidSizeOk(int vw, int vh) { return (vw == W && vh == H) || (vw == 2 * W && vh == 2 * H) || bothSize(vw, vh); }
static void vidStore(const uint8_t *pic, int vw, int vh, uint8_t *slot) { if (vidFine(vw, vh)) memcpy(slot, pic, vidBytes(vw, vh)); else yuvToRgb(pic, vw, vh, slot); }
static void vidKeep(int vw, int vh, uint8_t *slot, const uint8_t *last) {   // no new picture: the last one again (or black)
  if (last) memcpy(slot, last, vidBytes(vw, vh));
  else if (vidFine(vw, vh)) { memset(slot, 0, vw * vh); memset(slot + vw * vh, 128, vw * vh / 2); }
  else memset(slot, 0, vidBytes(vw, vh));
}
static void vidShow(int vw, int vh, const uint8_t *slot) {
  if (bothSize(vw, vh)) { bothShow(slot, vw, vh); return; }
#if HAS_FINE
  if (vidFine(vw, vh)) { pushes++; ditherCheck(); finePushYuv(slot, !shownValid, fineLut()); shownValid = true; return; }
#endif
  memcpy(canvas, slot, CANVAS_BYTES); pushCanvas();
}
static bool h264Oom = false;                            // set when the decoder ran out of memory
// Decodes frame k (stream bytes au[k]..au[k+1]); returns the picture (I420) or nullptr.
static uint8_t *h264Frame(h264bsd_hd_t dec, uint8_t *strm, const uint32_t *au, uint32_t k, uint32_t &errs, u32 &pw, u32 &ph) {
  uint8_t *p = strm + au[k], *last = nullptr; uint32_t left = au[k + 1] - au[k];
  while (left) {
    u32 rem = left; uint8_t *pic = nullptr;
    u32 r = h264bsdDecode(dec, p, &rem, &pic, &pw, &ph);
    uint32_t used = left - rem; p += used; left = rem;
    if (r == H264BSD_PIC_RDY && pic) last = pic;
    else if (r == H264BSD_MEMALLOC_ERROR) { errs++; h264Oom = true; break; }   // no RAM for this video's pictures
    else if (r == H264BSD_ERROR || r == H264BSD_PARAM_SET_ERROR) errs++;
    if (!used && r != H264BSD_PIC_RDY) break;            // stuck
    if (!used && r == H264BSD_PIC_RDY && !pic) break;
  }
  return last;
}
static h264bsd_hd_t h264Open() {
  h264bsd_cfg_t cfg = H264BSD_CFG_DEFAULT();
  return h264bsdAlloc(&cfg);
}
static void h264Close(h264bsd_hd_t dec) { if (dec) { h264bsdShutdown(dec); h264bsdFree(dec); } }
static void playPjvH264(const ShowItem &it, const uint8_t *h);
#if HAS_PSRAM
static void playPjvRaw(const ShowItem &it, const uint8_t *h);
static void playPjv4(const ShowItem &it, const uint8_t *h);
#endif
void playPjv(const ShowItem &it) {
  pjvVs = vsReady() ? vsFind(it.file.substring(6)) : -1;           // it.file = "/gifs/<name>"
  pjvPos = 0;
  if (pjvVs < 0) pjvFile = (sdOk && SD_FS.exists(it.file)) ? SD_FS.open(it.file, "r") : LittleFS.open(it.file, "r");   // videos sit on the SD card when there is one
  uint8_t h[16];
  if ((pjvVs < 0 && !pjvFile) || pjvRead(h, 16) != 16 || memcmp(h, "PJV", 3)) Serial.printf("  bad pjv %s\n", it.file.c_str());
  else if (h[3] == '3') playPjvH264(it, h);
#if HAS_PSRAM
  else if (h[3] == '4') playPjv4(it, h);
  else if (h[3] == '1' || h[3] == '2') playPjvRaw(it, h);
#endif
  else Serial.printf("  %s: PJV%c videos don't play on this board\n", it.file.c_str(), h[3]);
  if (pjvFile) pjvFile.close();
}

// ---------- HAS_PSRAM boards: raw video, PJV3 decoded on core 0, PJV4 ----------
// Raw (.pjv, PJV1/PJV2):
// "PJV1" (RGB888 frames) or "PJV2" (RGB565 frames, little-endian), u16 width, u16 height, u16 frame delay ms, u16 0,
// u32 frame count, then raw frames (no compression, so no codec noise). A file up to PJV_PRELOAD bytes is loaded into PSRAM: the first
// half second before it starts, the rest in the pauses between pictures (reading it all first took seconds from an SD card);
// bigger ones stream from LittleFS one frame at a time.
#if HAS_PSRAM
static const size_t PJV_PRELOAD = 9u * 1024 * 1024;
// RGB565 little-endian -> RGB888 (PJV2 videos are a third smaller on flash and in transit).
static void expand565(const uint8_t *s, uint8_t *d, int px) {
  for (int i = 0; i < px; i++, s += 2, d += 3) {
    uint16_t v = s[0] | s[1] << 8; uint8_t r = v >> 11, g = (v >> 5) & 63, b = v & 31;
    d[0] = r << 3 | r >> 2; d[1] = g << 2 | g >> 4; d[2] = b << 3 | b >> 2;
  }
}
// H.264 video ("PJV3", test 2026-12-10): same 16-byte header (w, h = 128x64, or 256x128 = "sharp colour": the
// decoder's half-size colour planes then land 1:1 on the panel's pixels), u32 stream bytes, an H.264 baseline
// Annex-B stream (I420, full-range BT.601, one slice per frame, an IDR at the start), then the optional AUD1 sound.
// The stream is loaded into PSRAM and decoded frame by frame with Espressif's tinyH264 (software, ~19 fps at
// 320x240, so 128x64 is ~10x cheaper). /api/info "vid" reports decode time and CPU share of the last video.
VidStats vidStats;
static void playPjvRaw(const ShowItem &it, const uint8_t *h) {   // PJV1 / PJV2 (the caller opened the file)
  bool c565 = h[3] == '2';
  int vw = h[4] | h[5] << 8, vh = h[6] | h[7] << 8, delayMs = h[8] | h[9] << 8;
  uint32_t n = h[12] | h[13] << 8 | h[14] << 16 | (uint32_t)h[15] << 24;
  size_t fb = (size_t)vw * vh * (c565 ? 2 : 3);   // fb: bytes per frame in the file
  if (vw != W || vh != H || !n || delayMs < 10) { Serial.println("  pjv: wrong size"); return; }
  // Optional sound after the frames: "AUD1", u32 sample count, u32 rate (24000), then 16-bit mono PCM.
  int16_t *aud = nullptr; uint32_t audN = 0;
  if (soundOk && pjvSeek(16 + fb * n)) {
    uint8_t ah[12];
    if (pjvRead(ah, 12) == 12 && !memcmp(ah, "AUD1", 4)) {
      audN = ah[4] | ah[5] << 8 | ah[6] << 16 | (uint32_t)ah[7] << 24;
      uint32_t rate = ah[8] | ah[9] << 8 | ah[10] << 16 | (uint32_t)ah[11] << 24;
      if (rate != 24000 || !audN || audN > 24000UL * 60) audN = 0;
      if (audN && (aud = (int16_t *)ps_malloc(audN * 2)) && pjvRead((uint8_t *)aud, audN * 2) != (size_t)(audN * 2)) { free(aud); aud = nullptr; }
      Serial.printf("  pjv sound %u samples %s\n", (unsigned)audN, aud ? "loaded" : "NOT loaded");
    }
  }
  pjvSeek(16);
  uint8_t *all = nullptr, *one = nullptr;
  if (fb * n <= PJV_PRELOAD) all = (uint8_t *)ps_malloc(fb * n);
  uint32_t got = 0;                                        // frames loaded so far (all)
  auto load = [&]() { if (pjvRead(all + fb * got, fb) == fb) got++; else n = got; };   // a file cut short plays up to there
  while (all && got < n && got < 12) load();
  if (c565 && !all) one = (uint8_t *)ps_malloc(fb);        // streaming 565: one frame buffer
  if (!all && c565 && !one) { free(aud); return; }
  playing = true;
  shownValid = false;
  uint32_t start = millis(), frames = 0, loops = 0, late = 0, tNext = start;
  uint64_t decSum = 0; uint32_t decMax = 0;
  uint32_t limit = it.sec ? it.sec * 1000UL : 0;
  if (aud) soundPlayPcm(aud, audN);
  for (uint32_t i = 0;; i++) {
    while (all && got <= i && got < n) load();
    if (i >= n) {
      loops++;
      uint32_t el = millis() - start;
      if (!n) break;
      if (limit ? el >= limit : el >= MIN_SHOW_MS) break;
      i = 0;
      if (!all) pjvSeek(16);
      if (aud) soundPlayPcm(aud, audN);                 // loop the sound with the picture
    }
    int64_t t0 = esp_timer_get_time();
    if (all) { if (c565) expand565(all + fb * i, (uint8_t *)canvas, W * H); else memcpy(canvas, all + fb * i, fb); }
    else if (c565) { if (pjvRead(one, fb) != fb) break; expand565(one, (uint8_t *)canvas, W * H); }
    else if (pjvRead(canvas, fb) != fb) break;
    uint32_t du = esp_timer_get_time() - t0; decSum += du; if (du > decMax) decMax = du;
    pushCanvas();
    frames++;
    uint32_t el = millis() - start;
    if (limit && el >= limit) break;
    if (!limit && el > MAX_SHOW_MS && loops > 0) break;
    tNext += delayMs;                                   // fixed timeline: no drift
    while (all && got < n && (int32_t)(tNext - millis()) > 9) load();    // 16 KB takes ~7 ms from an SD card
    int32_t wait = (int32_t)(tNext - millis());
    if (wait < -(int32_t)delayMs) {
      late++;
      if (aud && all) { const uint32_t miss = -wait / delayMs; i += miss; tNext += miss * delayMs; }   // stay with the sound: leave out the pictures it is past
      else tNext = millis();
    }
    if (waitMs(wait > 0 ? wait : 0)) break;
    if (buttonAction || holdPlayback || addrUntil || tuneUntil) break;
  }
  uint32_t ms = millis() - start;
  Serial.printf("  %-36s pjv %4u frames %2u loops %5.1f fps (target %.1f), %u late\n", it.file.c_str(), (unsigned)frames, (unsigned)loops,
                frames * 1000.0f / (ms ? ms : 1), 1000.0f / delayMs, (unsigned)late);
  vidStats = { c565 ? "raw565" : "raw888", (uint32_t)(16 + fb * n), frames, ms, late, frames ? (uint32_t)(decSum / frames) : 0, decMax,
               ms ? (uint32_t)(decSum / ms) : 0, 0, 0 };
  strlcpy(vidStats.name, it.file.c_str() + 6, sizeof(vidStats.name));
  if (aud) soundStopPcm();
  free(aud);
  free(all);
  free(one);
  playing = false;
}
// Access units: where each frame's NALs end in the Annex-B stream (one slice per frame, so a frame ends with its
// slice NAL). The decoder is fed exactly one frame per step, the way Espressif's own test does, and shows the
// picture that frame produced: no skipped or doubled frames even if the decoder reports a picture twice.
static uint32_t *h264Index(const uint8_t *s, uint32_t len, uint32_t &count) {
  uint32_t cap = 64; count = 0;
  uint32_t *au = (uint32_t *)ps_malloc(cap * 4);
  if (!au) return nullptr;
  au[0] = 0;
  int prevType = -1; uint32_t prevStart = 0;
  for (uint32_t i = 0; i + 3 < len; i++) {
    if (s[i] || s[i + 1] || !(s[i + 2] == 1 || (s[i + 2] == 0 && s[i + 3] == 1))) continue;
    uint32_t st = i; i += s[i + 2] == 1 ? 3 : 4;
    if (prevType == 1 || prevType == 5) {               // the slice before this start code ends a frame
      if (count + 2 > cap) { cap *= 2; uint32_t *n2 = (uint32_t *)realloc(au, cap * 4); if (!n2) { free(au); return nullptr; } au = n2; }
      au[++count] = st;
    }
    prevType = i < len ? (s[i] & 31) : -1; prevStart = st;
  }
  (void)prevStart;
  if (prevType == 1 || prevType == 5) au[++count] = len;
  return au;
}
// The decode task (core 0): decodes frame after frame, looping the stream, into a ring of RGB pictures in PSRAM.
// wr counts pictures made, rd pictures taken by the player; the task waits while the ring is full.
static const int H264_RING = 4;
static const uint32_t VID_DRY_MS = 60000;               // no new picture for this long: the decode task hangs, end the video
struct H264Dec {
  h264bsd_hd_t dec; uint8_t *strm; uint32_t *au; uint32_t nau; int vw, vh;
  uint8_t *ring[H264_RING]; volatile uint32_t wr, rd; volatile bool stop, done;
  uint32_t errs, noPic, decMax; uint64_t decSum, tDec, tYuv;
};
static void h264DecTask(void *arg) {
  H264Dec &D = *(H264Dec *)arg;
  u32 picW = 0, picH = 0;                               // picture size the decoder last reported
  for (uint32_t k = 0; !D.stop;) {
    if (D.wr - D.rd >= (uint32_t)H264_RING) { vTaskDelay(1); continue; }   // ring full: wait for the player
    int64_t t0 = esp_timer_get_time();
    u32 pw = 0, ph = 0;
    uint8_t *pic = h264Frame(D.dec, D.strm, D.au, k, D.errs, pw, ph);
    int64_t t1 = esp_timer_get_time();
    // The decoder reports the picture size only with a key frame (every 48th frame) and 0x0 otherwise, so the size
    // is remembered. (Not remembering it left 470 of 480 pictures undrawn: the "few still frames" look.)
    if (pw && ph) { picW = pw; picH = ph; }
    uint8_t *slot = D.ring[D.wr % H264_RING];
    if (pic && (int)picW == D.vw && (int)picH == D.vh) vidStore(pic, D.vw, D.vh, slot);
    else { D.noPic++; vidKeep(D.vw, D.vh, slot, D.wr ? D.ring[(D.wr - 1) % H264_RING] : nullptr); }   // keep the last picture
    int64_t t2 = esp_timer_get_time();
    D.tDec += t1 - t0; D.tYuv += t2 - t1;
    uint32_t du = t2 - t0; D.decSum += du; if (du > D.decMax) D.decMax = du;
    __sync_synchronize();
    D.wr++;
    if (++k >= D.nau) k = 0;                             // the stream starts with SPS + PPS + IDR, so it simply restarts
    vTaskDelay(1);                                       // let core 0's idle task and WiFi run (task watchdog)
  }
  D.done = true;
  vTaskDelete(nullptr);
}

static void playPjvH264(const ShowItem &it, const uint8_t *h) {
  int vw = h[4] | h[5] << 8, vh = h[6] | h[7] << 8, delayMs = h[8] | h[9] << 8;
  uint32_t n = h[12] | h[13] << 8 | h[14] << 16 | (uint32_t)h[15] << 24;
  uint8_t lb[4];
  if (pjvRead(lb, 4) != 4) return;
  uint32_t sb = lb[0] | lb[1] << 8 | lb[2] << 16 | (uint32_t)lb[3] << 24;
  if (!vidSizeOk(vw, vh) || !n || !sb || sb > PJV_PRELOAD || delayMs < 10) { Serial.println("  pjv3: bad header"); return; }
  uint8_t *strm = (uint8_t *)ps_malloc(sb);
  if (!strm) return;
  uint32_t tl = millis();
  if (pjvRead(strm, sb) != sb) { free(strm); Serial.println("  pjv3: short file"); return; }
  uint32_t nau = 0, *au = h264Index(strm, sb, nau);
  Serial.printf("  pjv3 %dx%d, %u frames (%u in the stream), stream %u KB loaded in %u ms\n", vw, vh, (unsigned)n, (unsigned)nau, (unsigned)(sb / 1024), (unsigned)(millis() - tl));
  if (!au || !nau) { free(au); free(strm); return; }
  int16_t *aud = nullptr; uint32_t audN = 0;             // optional sound right after the stream (same as PJV1/2)
  uint8_t ah[12];
  if (soundOk && pjvRead(ah, 12) == 12 && !memcmp(ah, "AUD1", 4)) {
    audN = ah[4] | ah[5] << 8 | ah[6] << 16 | (uint32_t)ah[7] << 24;
    uint32_t rate = ah[8] | ah[9] << 8 | ah[10] << 16 | (uint32_t)ah[11] << 24;
    if (rate != 24000 || !audN || audN > 24000UL * 60) audN = 0;
    if (audN && (aud = (int16_t *)ps_malloc(audN * 2)) && pjvRead((uint8_t *)aud, audN * 2) != (size_t)(audN * 2)) { free(aud); aud = nullptr; }
  }
  int32_t intBefore = heap_caps_get_free_size(MALLOC_CAP_INTERNAL), psBefore = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
  h264bsd_hd_t dec = h264Open();
  if (!dec) { free(au); free(strm); free(aud); Serial.println("  pjv3: no decoder"); return; }
  int32_t decInt = 0, decPs = 0;                         // memory the decoder took (measured after the first picture)
  // Decoding runs on core 0 (h264DecTask) into a ring of RGB pictures, while this loop on core 1 only keeps time and
  // draws to the panel. Decode + colour (up to ~32 ms for 2x) and the panel push (~13-16 ms) then overlap instead of
  // adding up past the 42 ms frame time.
  H264Dec *D = (H264Dec *)calloc(1, sizeof(H264Dec));
  bool ok = D != nullptr;
  if (ok) {
    D->dec = dec; D->strm = strm; D->au = au; D->nau = nau; D->vw = vw; D->vh = vh;
    for (int i = 0; i < H264_RING; i++) ok = ok && (D->ring[i] = (uint8_t *)ps_malloc(vidBytes(vw, vh)));
    ok = ok && xTaskCreatePinnedToCore(h264DecTask, "h264", 8192, D, 5, nullptr, 0) == pdPASS;
    if (!ok) { for (int i = 0; i < H264_RING; i++) free(D->ring[i]); free(D); D = nullptr; }
  }
  if (!ok) { h264Close(dec); free(aud); free(au); free(strm); Serial.println("  pjv3: no memory for the decode task"); return; }
  playing = true;
  shownValid = false;
  uint32_t start = millis(), frames = 0, loops = 0, late = 0;
  uint64_t tPush = 0; uint32_t lastYield = millis();
  int64_t tNextUs = 0;                                   // when the next picture goes on the panel (us); 0 = at the first picture
  uint32_t limit = it.sec ? it.sec * 1000UL : 0;
  bool quit = false;
  for (uint32_t k = 0; !quit; k++) {
    if (k >= nau) {                                      // end of the clip: loop or stop (the task loops the stream itself)
      loops++;
      uint32_t el = millis() - start;
      if (!frames || (limit ? el >= limit : el >= MIN_SHOW_MS)) break;
      k = 0;
    }
    const uint32_t dry = millis();
    while (D->wr == D->rd) {                             // picture not ready yet: serve the web page and the button meanwhile
      if (millis() - dry > VID_DRY_MS) { quit = true; break; }
      if (waitMs(1)) { quit = true; break; }
    }
    if (quit) break;
    if (!frames) {
      decInt = intBefore - (int32_t)heap_caps_get_free_size(MALLOC_CAP_INTERNAL); decPs = psBefore - (int32_t)heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
      if (aud) soundPlayPcm(aud, audN);
      tNextUs = esp_timer_get_time();
    } else if (!k && aud) soundPlayPcm(aud, audN);
    // Wait for the tick and push then: every picture reaches the panel on time, evenly spaced.
    int64_t now = esp_timer_get_time();
    if (now > tNextUs + delayMs * 1000LL) { late++; tNextUs = now; }
    int32_t waitMsLeft = (int32_t)((tNextUs - now) / 1000) - 2;
    if (waitMs(waitMsLeft > 0 ? waitMsLeft : 0)) break;
    if (waitMsLeft > 0) lastYield = millis();
    else if (millis() - lastYield > 100) { delay(1); lastYield = millis(); }   // running late: let the idle task run (watchdog)
    while (esp_timer_get_time() < tNextUs) { }           // last ms: spin for an exact tick
    int64_t t4 = esp_timer_get_time();
    vidShow(vw, vh, D->ring[D->rd % H264_RING]);
    __sync_synchronize();
    D->rd++;                                             // the slot is free for the decoder again
    tPush += esp_timer_get_time() - t4;
    frames++;
    uint32_t el = millis() - start;
    if (limit && el >= limit) break;
    if (!limit && el > MAX_SHOW_MS && loops > 0) break;
    tNextUs += delayMs * 1000LL;
    if (buttonAction || holdPlayback || addrUntil || tuneUntil) break;
  }
  D->stop = true;
  while (!D->done) delay(2);
  uint32_t ms = millis() - start, made = D->wr, errs = D->errs, noPic = D->noPic, decMax = D->decMax;
  uint64_t decSum = made ? D->decSum * frames / made : 0;   // per shown frame
  if (frames && made) Serial.printf("  h264 time per frame: decode %u us, colour %u us (core 0), push %u us (core 1), sound %s\n", (unsigned)(D->tDec / made),
                                    (unsigned)(D->tYuv / made), (unsigned)(tPush / frames), aud ? "on" : "off");
  for (int i = 0; i < H264_RING; i++) free(D->ring[i]);
  free(D);
  Serial.printf("  %-36s h264 %dx%d %4u frames %2u loops %5.1f fps (target %.1f), %u late, %u errors, decode avg %u us max %u us, decoder RAM %d int + %d psram\n",
                it.file.c_str(), vw, vh, (unsigned)frames, (unsigned)loops, frames * 1000.0f / (ms ? ms : 1), 1000.0f / delayMs, (unsigned)late, (unsigned)errs,
                frames ? (unsigned)(decSum / frames) : 0, (unsigned)decMax, (int)decInt, (int)decPs);
  vidStats = { bothSize(vw, vh) ? "h264both" : vw == W ? "h264" : "h264x2", 20 + sb, frames, ms, late, frames ? (uint32_t)(decSum / frames) : 0, decMax,
               ms ? (uint32_t)(decSum / ms) : 0, (uint32_t)(decInt > 0 ? decInt : 0), (uint32_t)(decPs > 0 ? decPs : 0) };
  strlcpy(vidStats.name, it.file.c_str() + 6, sizeof(vidStats.name));
  vidStats.errs = errs; vidStats.noPic = noPic;
  if (noPic) Serial.printf("  h264 %u frames without a picture\n", (unsigned)noPic);
  if (aud) soundStopPcm();
  h264Close(dec);
  free(aud);
  free(au);
  free(strm);
  playing = false;
}
// ---------- Long H.264 video, streamed ("PJV4", 2026-12-11) ----------
// Read a bit at a time (SD card or flash), so a clip can be as long as the storage holds; sound is IMA ADPCM
// (4 bits a sample, a quarter of PCM) and rides next to the pictures it belongs to.
// Header (32 bytes, little-endian): "PJV4", u16 w, u16 h (128x64 or 256x128 as PJV3, 256x64 / 128x128 for two panels), u32 frame time in us
// (41667 = 24 fps exactly, so a movie's sound stays in step), u32 frames, u32 sound rate (24000, 0 = silent),
// u32 chunks, u32 header bytes (where chunk 1 starts), u32 0. Then an RGB565 still for the page (128x64, 16 KB; for two panels as big as the video, 32 KB).
// Each chunk (48 frames = 2 s, starts with a key frame): u32 video bytes, u32 frames, u32 sound samples,
// u32 sound bytes, the Annex-B frames, then the sound: i16 first sample, u8 step index, u8 0, then the 4-bit codes
// (low nibble first).
static const int16_t IMA_STEP[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66,
  73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
  876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894,
  6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
static const int8_t IMA_IDX[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
static void imaDecode(const uint8_t *s, uint32_t n, int16_t *d) {
  int pred = (int16_t)(s[0] | s[1] << 8), idx = s[2] > 88 ? 88 : s[2];
  s += 4;
  for (uint32_t i = 0; i < n; i++) {
    int c = (s[i >> 1] >> ((i & 1) * 4)) & 15, st = IMA_STEP[idx], df = st >> 3;
    if (c & 4) df += st; if (c & 2) df += st >> 1; if (c & 1) df += st >> 2;
    pred += (c & 8) ? -df : df; pred = pred < -32768 ? -32768 : pred > 32767 ? 32767 : pred;
    idx += IMA_IDX[c & 7]; idx = idx < 0 ? 0 : idx > 88 ? 88 : idx;
    d[i] = pred;
  }
}
static const int PJV4_RING = 8;                          // pictures decoded ahead (1/3 s): covers reading the next chunk
static const uint32_t PJV4_MAXCHUNK = 4u * 1024 * 1024, PJV4_SOUND_RING = 24000 * 8;   // 8 s of sound buffered
struct Pjv4Chunk { uint8_t *buf; uint32_t cap, vb, nf, an, ab; uint32_t *au, nau; };
struct Pjv4Dec {
  h264bsd_hd_t dec; int vw, vh; uint32_t first, chunks, rate, frameUs;
  uint8_t *ring[PJV4_RING]; volatile uint32_t wr, rd; volatile bool stop, done, failed;
  int16_t *pcm; uint32_t pcmCap; uint32_t errs, noPic, decMax, readMax, chunk; uint64_t decSum;
};
// Reads chunk header + data (core 0). Sound goes straight into the sound ring (waits for room).
static bool pjv4Load(void *dp, void *cp) {              // (void *: Arduino's generated prototypes sit above these types)
  Pjv4Dec &D = *(Pjv4Dec *)dp; Pjv4Chunk &c = *(Pjv4Chunk *)cp;
  if (D.chunk >= D.chunks) { D.chunk = 0; pjvSeek(D.first); }       // loop: back to chunk 1
  uint8_t ch[16];
  if (pjvRead(ch, 16) != 16) return false;
  c.vb = ch[0] | ch[1] << 8 | ch[2] << 16 | (uint32_t)ch[3] << 24; c.nf = ch[4] | ch[5] << 8 | ch[6] << 16 | (uint32_t)ch[7] << 24;
  c.an = ch[8] | ch[9] << 8 | ch[10] << 16 | (uint32_t)ch[11] << 24; c.ab = ch[12] | ch[13] << 8 | ch[14] << 16 | (uint32_t)ch[15] << 24;
  if (!c.vb || !c.nf || c.nf > 480 || c.vb + c.ab > PJV4_MAXCHUNK || c.an > 240000 || (c.an && c.ab < 4 + (c.an + 1) / 2)) return false;
  if (c.vb + c.ab > c.cap) { free(c.buf); c.cap = c.vb + c.ab + 65536; c.buf = (uint8_t *)ps_malloc(c.cap); if (!c.buf) { c.cap = 0; return false; } }
  if (pjvRead(c.buf, c.vb + c.ab) != c.vb + c.ab) return false;
  free(c.au); c.au = h264Index(c.buf, c.vb, c.nau);
  if (!c.au || !c.nau) return false;
  D.chunk++;
  if (D.rate) {
    // A sound track that ends before the pictures is filled up with silence, else every loop would start its sound a bit earlier.
    const uint32_t most = PJV4_SOUND_RING / 3, an = c.an <= most ? c.an : 0;   // (a chunk's sound must fit the ring with room to spare)
    const uint32_t len = std::min(most, std::max(an, (uint32_t)((uint64_t)c.nf * D.frameUs * D.rate / 1000000)));
    if (len > D.pcmCap) { free(D.pcm); D.pcm = (int16_t *)ps_malloc(len * 2); D.pcmCap = D.pcm ? len : 0; }
    if (D.pcm) {
      if (an) imaDecode(c.buf + c.vb, an, D.pcm);
      memset(D.pcm + an, 0, (len - an) * 2);
      while (soundStreamRoom() < len && !D.stop) vTaskDelay(5);
      if (!D.stop) soundStreamWrite(D.pcm, len);
    }
  }
  return true;
}
static void pjv4Task(void *arg) {
  Pjv4Dec &D = *(Pjv4Dec *)arg;
  Pjv4Chunk cur = {}, next = {};
  u32 picW = 0, picH = 0;
  // The next chunk is always loaded (and its sound queued) before the current one is decoded: the sound stays a
  // whole chunk ahead of the pictures.
  bool ok = pjv4Load(&D, &cur) && pjv4Load(&D, &next);     // a one-chunk clip simply loads chunk 1 again as "next"
  if (!ok) D.failed = true;
  while (ok && !D.stop) {
    for (uint32_t k = 0; k < cur.nau && !D.stop; k++) {
      while (D.wr - D.rd >= (uint32_t)PJV4_RING && !D.stop) vTaskDelay(1);
      if (D.stop) break;
      int64_t t0 = esp_timer_get_time();
      u32 pw = 0, ph = 0;
      uint8_t *pic = h264Frame(D.dec, cur.buf, cur.au, k, D.errs, pw, ph);
      if (pw && ph) { picW = pw; picH = ph; }
      uint8_t *slot = D.ring[D.wr % PJV4_RING];
      if (pic && (int)picW == D.vw && (int)picH == D.vh) vidStore(pic, D.vw, D.vh, slot);
      else { D.noPic++; vidKeep(D.vw, D.vh, slot, D.wr ? D.ring[(D.wr - 1) % PJV4_RING] : nullptr); }
      uint32_t du = esp_timer_get_time() - t0; D.decSum += du; if (du > D.decMax) D.decMax = du;
      __sync_synchronize();
      D.wr++;
      vTaskDelay(1);                                     // core 0's idle task and WiFi
    }
    if (D.stop) break;
    if (!next.nau) break;                                // the next chunk couldn't be read
    Pjv4Chunk t = cur; cur = next; next = t;
    int64_t t0 = esp_timer_get_time();
    if (!pjv4Load(&D, &next)) { D.failed = true; next.nau = 0; }
    uint32_t rd = esp_timer_get_time() - t0; if (rd > D.readMax) D.readMax = rd;
  }
  free(cur.buf); free(cur.au); free(next.buf); free(next.au);
  D.done = true;
  vTaskDelete(nullptr);
}
static void playPjv4(const ShowItem &it, const uint8_t *h) {
  uint8_t h2[16];
  if (pjvRead(h2, 16) != 16) return;
  auto u32at = [](const uint8_t *p) { return (uint32_t)(p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24); };
  int vw = h[4] | h[5] << 8, vh = h[6] | h[7] << 8;
  uint32_t frameUs = u32at(h + 8), n = u32at(h + 12), rate = u32at(h2), chunks = u32at(h2 + 4), first = u32at(h2 + 8);
  if (!vidSizeOk(vw, vh) || !n || !chunks || frameUs < 10000 || frameUs > 1000000 || first < 32) { Serial.println("  pjv4: bad header"); return; }
  if (rate && rate != 24000) rate = 0;
  if (!pjvSeek(first)) return;
  Pjv4Dec *D = (Pjv4Dec *)calloc(1, sizeof(Pjv4Dec));
  if (!D) return;
  D->vw = vw; D->vh = vh; D->first = first; D->chunks = chunks; D->frameUs = frameUs;
  bool snd = rate && soundStreamOpen(PJV4_SOUND_RING);
  D->rate = snd ? rate : 0;
  if (snd) { D->pcm = (int16_t *)ps_malloc(48000 * 2); D->pcmCap = D->pcm ? 48000 : 0; }
  int32_t intBefore = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
  D->dec = h264Open();
  bool ok = D->dec != nullptr;
  for (int i = 0; ok && i < PJV4_RING; i++) ok = (D->ring[i] = (uint8_t *)ps_malloc(vidBytes(vw, vh))) != nullptr;
  ok = ok && xTaskCreatePinnedToCore(pjv4Task, "pjv4", 8192, D, 5, nullptr, 0) == pdPASS;
  if (!ok) {
    Serial.println("  pjv4: no memory");
    for (int i = 0; i < PJV4_RING; i++) free(D->ring[i]);
    h264Close(D->dec); free(D->pcm); free(D); if (snd) soundStreamClose(); return;
  }
  Serial.printf("  pjv4 %dx%d, %u frames in %u chunks, %u us a frame, sound %s\n", vw, vh, (unsigned)n, (unsigned)chunks, (unsigned)frameUs, snd ? "on" : "off");
  playing = true;
  shownValid = false;
  uint32_t start = millis(), frames = 0, loops = 0, late = 0, left = 0, lastYield = millis();   // left: pictures left out to stay with the sound
  uint64_t tPush = 0;
  int64_t tNextUs = 0;
  uint32_t limit = it.sec ? it.sec * 1000UL : 0;
  bool quit = false;
  for (uint32_t k = 0; !quit; k++) {
    if (k >= n) {                                         // end of the clip: loop (the task loops the file itself) or stop
      loops++;
      uint32_t el = millis() - start;
      if (!frames || (limit ? el >= limit : el >= MIN_SHOW_MS)) break;
      k = 0;
    }
    const uint32_t dry = millis();
    while (D->wr == D->rd) {                              // picture not ready: serve the page and the button meanwhile
      if (millis() - dry > VID_DRY_MS) { quit = true; break; }
      if (D->done) { quit = true; break; }                // read error or end of a damaged file
      if (waitMs(1)) { quit = true; break; }
    }
    if (quit) break;
    if (!frames) {
      if (snd) soundStreamPlay();
      tNextUs = esp_timer_get_time();
    }
    int64_t now = esp_timer_get_time();
    if (now > tNextUs + frameUs) {                        // behind by a picture or more
      late++;
      if (!snd) tNextUs = now;
      // With sound the clock stays: leave out the pictures the sound is past, as far as they are decoded, until both agree again.
      else while (now > tNextUs + frameUs && D->wr - D->rd >= 2 && k + 1 < n) { D->rd++; k++; tNextUs += frameUs; left++; }
    }
    int32_t waitMsLeft = (int32_t)((tNextUs - now) / 1000) - 2;
    if (waitMs(waitMsLeft > 0 ? waitMsLeft : 0)) break;
    if (waitMsLeft > 0) lastYield = millis();
    else if (millis() - lastYield > 100) { delay(1); lastYield = millis(); }
    while (esp_timer_get_time() < tNextUs) { }
    int64_t t4 = esp_timer_get_time();
    vidShow(vw, vh, D->ring[D->rd % PJV4_RING]);
    __sync_synchronize();
    D->rd++;
    tPush += esp_timer_get_time() - t4;
    frames++;
    uint32_t el = millis() - start;
    if (limit && el >= limit) break;
    if (!limit && el > MAX_SHOW_MS && loops > 0) break;
    tNextUs += frameUs;
    if (buttonAction || holdPlayback || addrUntil || tuneUntil) break;
  }
  D->stop = true;
  while (!D->done) delay(2);                              // (a task waiting for room in the sound ring sees stop too)
  uint32_t under = snd ? soundStreamClose() : 0;
  uint32_t ms = millis() - start, made = D->wr;
  int32_t decInt = intBefore - (int32_t)heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
  Serial.printf("  %-36s pjv4 %dx%d %u frames %u loops %5.2f fps (target %.2f), %u late, %u left out, %u errors, %u no picture, decode avg %u us max %u us, "
                "chunk read max %u ms, push %u us, sound ran dry %u times%s\n",
                it.file.c_str(), vw, vh, (unsigned)frames, (unsigned)loops, frames * 1000.0f / (ms ? ms : 1), 1e6f / frameUs, (unsigned)late, (unsigned)left,
                (unsigned)D->errs, (unsigned)D->noPic, made ? (unsigned)(D->decSum / made) : 0, (unsigned)D->decMax, (unsigned)(D->readMax / 1000),
                frames ? (unsigned)(tPush / frames) : 0, (unsigned)under, D->failed ? ", READ FAILED" : "");
  vidStats = { bothSize(vw, vh) ? "h264boths" : vw == W ? "h264s" : "h264x2s", 0, frames, ms, late, made ? (uint32_t)(D->decSum / made) : 0, D->decMax,
               ms && made ? (uint32_t)(D->decSum * frames / made / ms) : 0, (uint32_t)(decInt > 0 ? decInt : 0), 0 };
  strlcpy(vidStats.name, it.file.c_str() + 6, sizeof(vidStats.name));
  vidStats.errs = D->errs; vidStats.noPic = D->noPic;
  for (int i = 0; i < PJV4_RING; i++) free(D->ring[i]);
  h264Close(D->dec);
  free(D->pcm);
  free(D);
  playing = false;
}
#endif

// ---------- Boards without PSRAM (HD-WF2): PJV3 at 1x = 128x64 only ----------
// Same file as on PSRAM boards (header, u32 stream bytes, Annex-B H.264 baseline stream, I420 full-range BT.601,
// optional AUD1 sound, which the WF2 skips). The decoder (Espressif's tinyH264) runs from flash: the WF2 has no RAM for
// it in IRAM. Measured on card 2 (2026-12-11): decode 4-11 ms a frame, colour 1.9 ms, panel push 9.3 ms, so 24 fps
// fits on one core. The stream is read from LittleFS one frame at a time (no PSRAM to preload it). While a video plays,
// the GIF player's memory is lent to the decoder (~43 KB with 1 reference picture, ~68 KB with
// 3) and allocated again after; if that fails the card restarts quietly, as after radar.
#if !HAS_PSRAM
// Reads the stream while it plays, 2 KB at a time, and hands out one frame's bytes per call (one slice per frame, as the
// app and make-h264 write it: a frame ends at the start code after its slice). So the first picture is there at once,
// however long the video is, and nothing has to be kept about the frames.
struct H264Reader {
  static constexpr uint32_t PIECE = 2048, GROW = 4096;
  uint8_t *buf = nullptr;                                // the frame handed out last, then what was read past it
  uint32_t start = 0, len = 0, cap = 0, have = 0, used = 0, pos = 0, left = 0, code = 0;   // used: that frame's bytes; pos: looked at up to here; code: the last start code
  int zeros = 0, prevType = -1; bool wantHdr = false, failed = false;
  bool begin(uint32_t at, uint32_t bytes) { start = at; len = bytes; cap = PIECE + GROW; buf = (uint8_t *)malloc(cap + 16); return buf && rewind(); }
  bool rewind() { have = used = pos = code = 0; left = len; zeros = 0; prevType = -1; wantHdr = false; return pjvSeek(start); }
  uint32_t next() {                                      // bytes of the next frame, at buf; 0 = the end (or failed)
    if (used) { memmove(buf, buf + used, have - used); have -= used; pos -= used; used = 0; }
    for (;;) {
      for (; pos < have; pos++) {
        const uint8_t b = buf[pos];
        if (wantHdr) {                                   // first byte after a start code: the NAL type
          wantHdr = false;
          const bool ends = prevType == 1 || prevType == 5;   // the slice before it ended a frame
          prevType = b & 31;
          if (ends) { pos++; zeros = b ? 0 : 1; return used = code; }
        }
        if (!b) { zeros++; continue; }
        if (b == 1 && zeros >= 2) { code = pos - (zeros >= 3 ? 3 : 2); wantHdr = true; }
        zeros = 0;
      }
      if (!left) return used = (prevType == 1 || prevType == 5) ? have : 0;   // the last frame has no start code after it
      const uint32_t n = std::min(PIECE, left);
      if (have + n > cap) {                              // a big frame
        uint8_t *b2 = (uint8_t *)realloc(buf, cap + GROW + 16);
        if (!b2) { failed = true; Serial.printf("  no memory for a frame over %u bytes (free %u)\n", (unsigned)have, (unsigned)ESP.getFreeHeap()); return 0; }
        buf = b2; cap += GROW;
      }
      if (pjvRead(buf + have, n) != n) { failed = true; return 0; }
      have += n; left -= n;
    }
  }
};
static void h264LendPlayer() { delete gifp; gifp = nullptr; free(saved); saved = nullptr; shownValid = false; }
static void h264TakeBackPlayer() {
  if (!playerAlloc()) { Serial.println("Player memory lost after a video: restarting"); quietRestart(BOOT_LOWMEM); }
}
static void playPjvH264(const ShowItem &it, const uint8_t *h) {   // the caller opened the file and read 16 bytes
  int vw = h[4] | h[5] << 8, vh = h[6] | h[7] << 8, delayMs = h[8] | h[9] << 8;
  uint8_t lb[4];
  uint32_t sb = pjvRead(lb, 4) == 4 ? lb[0] | lb[1] << 8 | lb[2] << 16 | (uint32_t)lb[3] << 24 : 0;
  if (vw != W || vh != H || !sb || 20 + sb > pjvFile.size() || delayMs < 10) { Serial.printf("  %s: %dx%d video (this board plays 128x64 only)\n", it.file.c_str(), vw, vh); return; }
  const uint32_t t0 = millis();
  uint32_t firstMs = 0;                                  // how long until the first picture was on the panel
  h264LendPlayer();
  H264Reader rd;
  h264bsd_hd_t dec = rd.begin(20, sb) ? h264Open() : nullptr;
  if (!dec) {
    Serial.printf("  %s: no memory for the decoder (free %u, block %u)\n", it.file.c_str(), (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
    free(rd.buf); h264TakeBackPlayer(); return;
  }
  playing = true;
  h264Oom = false;
  memset(canvas, 0, CANVAS_BYTES);
  uint32_t start = millis(), frames = 0, loops = 0, late = 0, errs = 0, decMax = 0, minFree = ESP.getFreeHeap();
  uint64_t decSum = 0;
  uint32_t limit = it.sec ? it.sec * 1000UL : 0, tNext = start;   // tNext: when the next picture goes on the panel
  u32 picW = 0, picH = 0;                                // the decoder reports the size only with key frames: remembered
  for (;;) {
    uint32_t bytes = rd.next();
    if (!bytes && !rd.failed) {                          // end of one loop: the stream starts with SPS + PPS + IDR, so it simply restarts
      loops++;
      uint32_t el = millis() - start;
      if (!frames || (limit ? el >= limit : el >= MIN_SHOW_MS)) { const int32_t rest = (int32_t)(tNext - millis()); if (rest > 0) waitMs(rest); break; }   // the last picture stays its time
      if (rd.rewind()) bytes = rd.next();
    }
    if (!bytes) break;
    const uint32_t one[2] = {0, bytes};
    uint32_t d0 = micros();
    u32 pw = 0, ph = 0;
    uint8_t *pic = h264Frame(dec, rd.buf, one, 0, errs, pw, ph);
    if (pw && ph) { picW = pw; picH = ph; }
    uint32_t du = micros() - d0; decSum += du; if (du > decMax) decMax = du;
    if (h264Oom) { Serial.printf("  %s: not enough memory for this video's pictures (free %u)\n", it.file.c_str(), (unsigned)ESP.getFreeHeap()); break; }
    // Decoding takes 4-11 ms, more for some pictures: wait for the tick after it, so the pictures come evenly.
    if (!frames) tNext = millis();
    int32_t wait = (int32_t)(tNext - millis());
    if (wait < -delayMs) { late++; tNext = millis(); wait = 0; }   // behind by a frame: start again from now
    if (waitMs(wait > 0 ? wait : 0)) break;              // serves the web page and the button meanwhile
    if (pic && (int)picW == W && (int)picH == H) { yuvToRgb(pic, W, H, (uint8_t *)canvas); pushCanvas(); if (!frames++) firstMs = millis() - t0; }
    tNext += delayMs;                                    // keep to the clip's own clock
    minFree = std::min(minFree, (uint32_t)ESP.getFreeHeap());
    uint32_t el = millis() - start;
    if (limit && el >= limit) break;
    if (!limit && el > MAX_SHOW_MS && loops > 0) break;
    if (!limit && el > MAX_SHOW_MS * 2) break;
  }
  uint32_t ms = millis() - start;
  Serial.printf("  %-36s h264 %4u frames %2u loops %5.1f fps (target %.1f), %u late, %u errors, decode avg %u us max %u us, first picture after %u ms, lowest free %u\n",
                it.file.c_str(), (unsigned)frames, (unsigned)loops, frames * 1000.0f / (ms ? ms : 1), 1000.0f / delayMs, (unsigned)late, (unsigned)errs,
                frames ? (unsigned)(decSum / frames) : 0, (unsigned)decMax, (unsigned)firstMs, (unsigned)minFree);
  h264Close(dec);
  free(rd.buf);
  playing = false;
  h264TakeBackPlayer();
}
#endif
