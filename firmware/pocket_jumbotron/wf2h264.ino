// H.264 speed test for the HD-WF2 (compiled only with -DH264_BENCH; see tools/build-wf2-h264bench.sh).
// Question it answers: can the WF2 decode 128x64 H.264 (PJV3 1x) fast enough with the decoder running from flash?
// (The Waveshare runs it from IRAM, which the WF2 can't spare.) Clips are kept in /h264 on LittleFS, away from the
// show: POST /api/h264put (multipart, like /api/upload), POST /api/h264bench?name=<file>[&show=0][&loops=2] queues a
// run between show items (the player's memory is freed meanwhile, as for radar), GET /api/h264bench = last result,
// POST /api/h264del?name=<file>. Nothing here touches the show or /gifs.
#ifdef H264_BENCH
#include <tinyh264_wf2.h>

static String benchReq, benchResult = "{\"state\":\"idle\"}";
static int benchShow = 1, benchLoops = 2;
static File benchUp;
static String benchUpErr;

// AU ends: offsets in the file where each frame's NALs end (one slice per frame, as the app and make-h264 write).
// Scans the stream from the file in 2 KB pieces. Returns a malloc'd array of count+1 offsets (au[0] = start).
static uint32_t *benchIndex(File &f, uint32_t start, uint32_t len, uint32_t &count, uint32_t &maxAu) {
  uint32_t cap = 128; count = 0; maxAu = 0;
  uint32_t *au = (uint32_t *)malloc(cap * 4);
  if (!au) return nullptr;
  au[0] = start;
  uint8_t buf[2048];
  int zeros = 0, prevType = -1; bool wantHdr = false; uint32_t scStart = 0;
  f.seek(start);
  for (uint32_t pos = 0; pos < len;) {
    int n = f.read(buf, std::min((uint32_t)sizeof(buf), len - pos));
    if (n <= 0) break;
    for (int i = 0; i < n; i++, pos++) {
      uint8_t b = buf[i];
      if (wantHdr) {                                     // first byte after a start code: the NAL type
        wantHdr = false;
        if (prevType == 1 || prevType == 5) {             // the slice before this start code ended a frame
          if (count + 2 > cap) { cap *= 2; uint32_t *n2 = (uint32_t *)realloc(au, cap * 4); if (!n2) { free(au); return nullptr; } au = n2; }
          au[++count] = start + scStart;
          maxAu = std::max(maxAu, au[count] - au[count - 1]);
        }
        prevType = b & 31;
      }
      if (b == 0) { zeros++; continue; }
      if (b == 1 && zeros >= 2) { scStart = pos - (zeros >= 3 ? 3 : 2); wantHdr = true; }
      zeros = 0;
    }
  }
  if (prevType == 1 || prevType == 5) {
    if (count + 2 > cap) { uint32_t *n2 = (uint32_t *)realloc(au, (cap + 2) * 4); if (!n2) { free(au); return nullptr; } au = n2; }
    au[++count] = start + len;
    maxAu = std::max(maxAu, au[count] - au[count - 1]);
  }
  return au;
}

static inline uint8_t benchClip(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static void benchYuv(const uint8_t *pic) {               // I420 128x64 (full-range BT.601) -> canvas, same math as PR 23
  const uint8_t *Y = pic, *U = pic + W * H, *V = U + (W / 2) * (H / 2);
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
    int yy = Y[y * W + x], u = U[(y >> 1) * (W / 2) + (x >> 1)] - 128, v = V[(y >> 1) * (W / 2) + (x >> 1)] - 128;
    canvas[y][x][0] = benchClip(yy + ((359 * v) >> 8));
    canvas[y][x][1] = benchClip(yy - ((88 * u + 183 * v) >> 8));
    canvas[y][x][2] = benchClip(yy + ((454 * u) >> 8));
  }
}

struct BenchT { uint64_t sum = 0; uint32_t max = 0, n = 0; void add(uint32_t v) { sum += v; n++; if (v > max) max = v; } uint32_t avg() const { return n ? sum / n : 0; } };

static String benchRun(const String &name, int show, int loops) {
  String path = "/h264/" + name;
  File f = LittleFS.open(path, "r");
  if (!f) return "{\"error\":\"no such file in /h264\"}";
  uint8_t hd[20];
  if (f.read(hd, 20) != 20 || memcmp(hd, "PJV3", 4)) { f.close(); return "{\"error\":\"not PJV3\"}"; }
  int vw = hd[4] | hd[5] << 8, vh = hd[6] | hd[7] << 8, frameMs = hd[8] | hd[9] << 8;
  uint32_t sb = hd[16] | hd[17] << 8 | hd[18] << 16 | (uint32_t)hd[19] << 24;
  if (vw != W || vh != H) { f.close(); return "{\"error\":\"only 1x (128x64) clips on the WF2\"}"; }
  if (!sb || 20 + sb > f.size()) { f.close(); return "{\"error\":\"bad stream size\"}"; }

  uint32_t freeBefore = ESP.getFreeHeap(), blockBefore = ESP.getMaxAllocHeap();
  uint32_t t0 = millis(), nau = 0, maxAu = 0;
  uint32_t *au = benchIndex(f, 20, sb, nau, maxAu);
  uint32_t indexMs = millis() - t0;
  if (!au || !nau) { free(au); f.close(); return "{\"error\":\"no frames found\"}"; }
  uint8_t *buf = (uint8_t *)malloc(maxAu + 16);
  if (show) canvas = (PixRow *)calloc(1, CANVAS_BYTES);
  uint32_t freeA = ESP.getFreeHeap();
  h264bsd_cfg_t cfg = H264BSD_CFG_DEFAULT();
  h264bsd_hd_t dec = buf && (!show || canvas) ? h264bsdAlloc(&cfg) : nullptr;
  uint32_t decBase = freeA - ESP.getFreeHeap();
  if (!dec) {
    free(buf); free(au); free(canvas); canvas = nullptr; f.close();
    char e[160]; snprintf(e, sizeof(e), "{\"error\":\"no memory\",\"maxAu\":%u,\"free\":%u,\"block\":%u}", (unsigned)maxAu, (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
    return e;
  }
  uint32_t decPics = 0, minFree = ESP.getFreeHeap(), minBlock = ESP.getMaxAllocHeap();
  BenchT tRead, tDec, tDecI, tDecP, tYuv, tPush, tAll;
  uint32_t errs = 0, pics = 0, noPic = 0;
  u32 picW = 0, picH = 0;
  for (int pass = 0; pass < loops; pass++) for (uint32_t k = 0; k < nau; k++) {
    int64_t a = esp_timer_get_time();
    uint32_t len = au[k + 1] - au[k];
    f.seek(au[k]);
    if (f.read(buf, len) != (int)len) { errs++; break; }
    bool idr = false;                                    // key frame: SPS + PPS + IDR slice, all near the start
    for (uint32_t i = 0; i + 4 < len && i < 96; i++) if (!buf[i] && !buf[i + 1] && buf[i + 2] == 1 && (buf[i + 3] & 31) == 5) { idr = true; break; }
    int64_t b = esp_timer_get_time();
    uint8_t *p = buf, *last = nullptr; uint32_t left = len;
    while (left) {
      u32 rem = left, pw = 0, ph = 0; uint8_t *pic = nullptr;
      u32 r = h264bsdDecode(dec, p, &rem, &pic, &pw, &ph);
      uint32_t used = left - rem; p += used; left = rem;
      if (pw && ph) { picW = pw; picH = ph; }            // the decoder reports the size only with key frames (PR 23)
      if (r == H264BSD_PIC_RDY && pic) last = pic;
      else if (r == H264BSD_ERROR || r == H264BSD_PARAM_SET_ERROR || r == H264BSD_MEMALLOC_ERROR) errs++;
      if (!used) break;
    }
    int64_t c = esp_timer_get_time();
    if (!decPics && last) { decPics = freeA - decBase - ESP.getFreeHeap(); }   // picture memory comes with the first SPS
    if (last && (int)picW == W && (int)picH == H) pics++; else noPic++;
    int64_t d = c, e = c;
    if (show && last) { benchYuv(last); d = esp_timer_get_time(); pushCanvas(); e = esp_timer_get_time(); }
    tRead.add(b - a); tDec.add(c - b); (idr ? tDecI : tDecP).add(c - b);
    if (show) { tYuv.add(d - c); tPush.add(e - d); }
    tAll.add(e - a);
    minFree = std::min(minFree, (uint32_t)ESP.getFreeHeap()); minBlock = std::min(minBlock, (uint32_t)ESP.getMaxAllocHeap());
    pollButton();
    vTaskDelay(1);                                       // let WiFi and the idle tasks run
  }
  h264bsdShutdown(dec); h264bsdFree(dec);
  free(buf); free(au); free(canvas); canvas = nullptr; f.close();
  volatile uint32_t acc = 0; int64_t c0 = esp_timer_get_time();   // CPU check: ~8300 us at 240 MHz (as PR 23)
  for (uint32_t i = 0; i < 1000000; i++) acc += i ^ (acc >> 3);
  uint32_t cpuUs = esp_timer_get_time() - c0;
  char r[900];
  snprintf(r, sizeof(r),
    "{\"name\":\"%s\",\"frames\":%u,\"loops\":%d,\"pics\":%u,\"noPic\":%u,\"errs\":%u,\"frameMs\":%d,\"streamBytes\":%u,\"maxAu\":%u,\"indexMs\":%u,"
    "\"readUs\":[%u,%u],\"decUs\":[%u,%u],\"decIdrUs\":[%u,%u],\"decPUs\":[%u,%u],\"yuvUs\":[%u,%u],\"pushUs\":[%u,%u],\"allUs\":[%u,%u],"
    "\"decRamBase\":%u,\"decRamPics\":%u,\"freeBefore\":%u,\"blockBefore\":%u,\"minFree\":%u,\"minBlock\":%u,\"cpuUs\":%u,\"cpuMHz\":%u,\"show\":%d}",
    jsonEsc(name).c_str(), (unsigned)nau, loops, (unsigned)pics, (unsigned)noPic, (unsigned)errs, frameMs, (unsigned)sb, (unsigned)maxAu, (unsigned)indexMs,
    (unsigned)tRead.avg(), (unsigned)tRead.max, (unsigned)tDec.avg(), (unsigned)tDec.max, (unsigned)tDecI.avg(), (unsigned)tDecI.max,
    (unsigned)tDecP.avg(), (unsigned)tDecP.max, (unsigned)tYuv.avg(), (unsigned)tYuv.max, (unsigned)tPush.avg(), (unsigned)tPush.max,
    (unsigned)tAll.avg(), (unsigned)tAll.max, (unsigned)decBase, (unsigned)decPics, (unsigned)freeBefore, (unsigned)blockBefore,
    (unsigned)minFree, (unsigned)minBlock, (unsigned)cpuUs, (unsigned)getCpuFrequencyMhz(), show);
  return r;
}

// Called from loop() before the show picks its next item. Returns true when it ran (loop() then starts over).
bool h264BenchService() {
  if (!benchReq.length() || playing) return false;
  String name = benchReq; benchReq = "";
  Serial.printf("H.264 bench %s (show %d, loops %d)\n", name.c_str(), benchShow, benchLoops);
  panel->clearScreen(); shownValid = false;
  if (!benchShow) { panel->setTextColor(panel->color565(90, 200, 255)); panel->setCursor(2, 28); panel->print("H.264 test..."); }
  playerFree();                                          // the decoder needs the player's memory (radar does the same)
  benchResult = benchRun(name, benchShow, benchLoops);
  Serial.println(benchResult);
  if (!playerAlloc()) { Serial.println("Player memory lost after the H.264 bench: restarting"); delay(200); ESP.restart(); }
  panel->clearScreen(); shownValid = false;
  holdPlayback = false;
  return true;
}

static void benchPutData() {
  lastActivity = millis();
  HTTPUpload &up = web->upload();
  if (up.status == UPLOAD_FILE_START) {
    benchUpErr = "";
    if (!fromOwnPage()) { benchUpErr = "refused"; return; }
    String name = up.filename; name.replace("/", ""); name.replace("\\", "");
    LittleFS.mkdir("/h264");
    benchUp = LittleFS.open("/h264/" + name, "w");
    if (!benchUp) benchUpErr = "can't create file";
  } else if (up.status == UPLOAD_FILE_WRITE && benchUp) {
    if (up.totalSize + up.currentSize + 32768 > LittleFS.totalBytes() - LittleFS.usedBytes()) { benchUpErr = "not enough room"; benchUp.close(); }
    else if (benchUp.write(up.buf, up.currentSize) != up.currentSize) { benchUpErr = "write failed"; benchUp.close(); }
  } else if (up.status == UPLOAD_FILE_END || up.status == UPLOAD_FILE_ABORTED) {
    String p = benchUp ? String("/h264/") + benchUp.name() : String();
    if (benchUp) benchUp.close();
    if (up.status == UPLOAD_FILE_ABORTED && !benchUpErr.length()) benchUpErr = "upload interrupted";
    if (benchUpErr.length() && p.length()) LittleFS.remove(p);
  }
}

void h264BenchRoutes() {
  web->on("/api/h264put", HTTP_POST, []() { if (!touch()) return; if (benchUpErr.length()) web->send(500, "text/plain", benchUpErr); else sendJson("{\"ok\":true}"); }, benchPutData);
  web->on("/api/h264bench", HTTP_POST, []() {
    if (!touch()) return;
    benchReq = web->arg("name"); benchShow = web->hasArg("show") ? web->arg("show").toInt() : 1; benchLoops = web->hasArg("loops") ? constrain(web->arg("loops").toInt(), 1, 5) : 2;
    benchResult = "{\"state\":\"queued\"}";
    holdPlayback = true;                                 // stop the current item; the bench runs before the next
    sendJson("{\"ok\":true,\"state\":\"queued\"}");
  });
  web->on("/api/h264bench", HTTP_GET, []() { if (!touch()) return; sendJson(benchResult); });
  web->on("/api/h264del", HTTP_POST, []() { if (!touch()) return; sendJson(LittleFS.remove("/h264/" + web->arg("name")) ? "{\"ok\":true}" : "{\"ok\":false}"); });
  web->on("/api/h264list", HTTP_GET, []() {
    if (!touch()) return;
    String r = "{\"free\":" + String((unsigned)(LittleFS.totalBytes() - LittleFS.usedBytes())) + ",\"files\":[";
    File dir = LittleFS.open("/h264"); bool first = true;
    if (dir && dir.isDirectory()) for (File x = dir.openNextFile(); x; x = dir.openNextFile()) { r += first ? "" : ","; first = false; r += "[\"" + jsonEsc(x.name()) + "\"," + String((unsigned)x.size()) + "]"; }
    sendJson(r + "]}");
  });
}
#endif
