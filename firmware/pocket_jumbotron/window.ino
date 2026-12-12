// Living window weather scene, TEST BUILD (card 2): a 3D lake scene baked offline (tools/window-bake -> /window.pjw)
// and re-lit on the card each frame (window_core.h). For now it runs as a demo from the API, not as a show item:
//   POST /api/window (raw body = window.pjw)   store the scene file
//   POST /api/window-play?min=10[&day=30][&hour=H][&wx=0-7]   play: a 24 h time-lapse in `day` seconds with the
//        demo weather (or a still hour H, weather preset wx: 0 clear 1 mist 2 partly 3 cloudy 4 rain 5 storm 6 snow 7 fog)
//   GET  /api/window   memory and frame time of the last run (also printed on the serial log every 5 s)
// The S1 button ends it. Needs the scene file in LittleFS (190 KB).
#include "window_core.h"

static uint16_t windowMin = 10, windowDay = 30;
static float windowHour = -1;
static int8_t windowWx = -1;
static String windowStats = "{\"run\":false}";
static File windowUp;
static uint32_t windowUpBytes = 0;

// Second core: pass 1 and pass 2 of each frame are split in rows; core 0 takes the odd rows.
static win::Scene *winS = nullptr;
static uint8_t (*winImg)[W][3] = nullptr;
static SemaphoreHandle_t winGo = nullptr, winDone = nullptr;
static volatile int8_t winJob = 0;                 // 1 pass 1, 2 pass 2, -1 stop
static void winWorker(void *) {
  for (;;) {
    xSemaphoreTake(winGo, portMAX_DELAY);
    int j = winJob;
    if (j == 1) win::pass1(*winS, winImg, 1, 2);
    else if (j == 2) win::pass2(*winS, winImg, 1, 2);
    xSemaphoreGive(winDone);
    if (j < 0) vTaskDelete(nullptr);
  }
}
static void winBoth(int job) {
  bool two = winGo != nullptr;
  if (two) { winJob = job; xSemaphoreGive(winGo); }
  if (job == 1) win::pass1(*winS, winImg, 0, two ? 2 : 1); else win::pass2(*winS, winImg, 0, two ? 2 : 1);
  if (two) xSemaphoreTake(winDone, portMAX_DELAY);
}
static void winStartWorker() {
  winGo = xSemaphoreCreateBinary(); winDone = xSemaphoreCreateBinary();
  if (winGo && winDone && xTaskCreatePinnedToCore(winWorker, "window", 4096, nullptr, 2, nullptr, 0) == pdPASS) return;
  if (winGo) vSemaphoreDelete(winGo);
  if (winDone) vSemaphoreDelete(winDone);
  winGo = winDone = nullptr;                       // no room: one core
  Serial.println("window: no second core worker, rendering on one core");
}
static void winStopWorker() {
  if (!winGo) return;
  winJob = -1; xSemaphoreGive(winGo); xSemaphoreTake(winDone, portMAX_DELAY);
  vTaskDelay(2);                                   // let it delete itself before its semaphores go
  vSemaphoreDelete(winGo); vSemaphoreDelete(winDone); winGo = winDone = nullptr;
}

static bool winRead(void *ctx, uint32_t off, void *dst, uint32_t n) {
  File *f = (File *)ctx;
  return f->seek(off) && f->read((uint8_t *)dst, n) == n;
}

// PJ text with a global fade (0..1), for the hour label crossfade
static void winText(const String &s, int x, int base, uint32_t col, float fade) {
  if (!pjf || fade <= 0) return;
  uint8_t r = col >> 16, g = col >> 8, b = col;
  for (unsigned k = 0; k < s.length(); k++) {
    const PJGlyph &gl = pjGlyph(s[k]);
    const uint8_t *bits = pjf->bits + gl.off;
    for (int i = 0, n = gl.w * gl.h; i < n; i++) {
      float a = ((bits[i >> 1] >> (i & 1 ? 0 : 4)) & 15) / 15.0f * fade;
      if (a <= 0) continue;
      int px = x + gl.dx + i % gl.w, py = base + gl.dy + i / gl.w;
      if ((unsigned)px >= (unsigned)W || (unsigned)py >= (unsigned)H) continue;
      uint8_t *p = canvas[py][px];
      p[0] = p[0] + (r - p[0]) * a; p[1] = p[1] + (g - p[1]) * a; p[2] = p[2] + (b - p[2]) * a;
    }
    x += gl.adv;
  }
}
static int winTextW(const String &s) { int w = 0; for (unsigned k = 0; k < s.length(); k++) w += pjGlyph(s[k]).adv; return w; }
static void winShadowText(const String &s, int x, int base, float fade) {
  winText(s, x + 1, base + 1, 0x000000, fade * 0.8f);
  winText(s, x, base, 0xFFFFFF, fade);
}
static String winHourLabel(int h) { h = ((h % 24) + 24) % 24; return String(h % 12 ? h % 12 : 12) + (h < 12 ? " AM" : " PM"); }

void playWindow() {
  if (!playerAlloc()) return;
  free(shown); shown = nullptr; shownValid = false;   // every pixel changes each frame anyway: its 24 KB goes to the scene
  uint32_t free0 = ESP.getFreeHeap(), big0 = ESP.getMaxAllocHeap();
  File f = LittleFS.open("/window.pjw", "r");
  win::Scene *s = f ? (win::Scene *)calloc(1, sizeof(win::Scene)) : nullptr;
  bool ok = s && win::loadScene(*s, winRead, &f);
  if (!ok) {
    Serial.printf("window: %s\n", !f ? "no /window.pjw" : !s ? "no RAM for the scene" : "scene load failed");
    windowStats = String("{\"run\":false,\"error\":\"") + (!f ? "no scene file" : "load failed") + "\",\"free\":" + free0 + ",\"largest\":" + big0 + "}";
    if (s) { win::freeScene(*s); free(s); }
    memset(canvas, 0, CANVAS_BYTES); setFont(8); winShadowText(!f ? "NO SCENE FILE" : "SCENE LOAD FAILED", 4, 36, 1); pushCanvas();
    waitMs(4000);
    return;
  }
  uint32_t free1 = ESP.getFreeHeap(), big1 = ESP.getMaxAllocHeap(), minFree = free1;
  Serial.printf("window: scene %u B RAM (+%u struct); free %u -> %u, largest %u -> %u\n", (unsigned)s->bytes, (unsigned)sizeof(win::Scene),
                (unsigned)free0, (unsigned)free1, (unsigned)big0, (unsigned)big1);
  pushDither = true;                               // smooth dark shades (night)
  shownValid = false;
  winS = s; winImg = (uint8_t (*)[W][3])canvas;
  winStartWorker();
  uint32_t start = millis(), total = windowMin * 60000UL, frames = 0, renderUs = 0, renderMax = 0, pushUs = 0, last = start;
  uint32_t stUs[4] = {0, 0, 0, 0};                 // setFrame, pass 1, pass 2, lights + finish
  while (millis() - start < total) {
    uint32_t t0 = millis();
    float tsec = (t0 - start) / 1000.0f;
    float hh = windowHour >= 0 ? windowHour : 6.5f + 24.0f * fmodf(tsec / windowDay, 1.0f);   // demo day starts 6:30 AM
    win::Weather w = windowWx >= 0 ? win::presetMix(windowWx, windowWx, 0) : win::demoWeather(hh < 6.5f ? hh + 24 : hh);
    if (windowWx == 6) w.snowcover = 0.85f;
    uint32_t a = micros();
    win::setFrame(*s, hh, tsec, w);
    uint32_t u1 = micros(); stUs[0] += u1 - a;
    winBoth(1);
    uint32_t u2 = micros(); stUs[1] += u2 - u1;
    win::lights(*s, winImg);
    uint32_t u3 = micros();
    winBoth(2);
    uint32_t u4 = micros(); stUs[2] += u4 - u3;
    win::finish(*s, winImg);
    stUs[3] += micros() - u4 + u3 - u2;
    uint32_t ru = micros() - a; renderUs += ru; if (ru > renderMax) renderMax = ru;
    // temperature (top left) and the hour (top right), the hour fading into the next one
    setFont(10);
    winShadowText(String(win::demoTemp(hh < 6.5f ? hh + 24 : hh)) + "\x7f", 4, 4 + pjf->cap, 1);
    setFont(8);
    int h0 = (int)floorf(hh); float fh = win::ss(0.78f, 1.0f, hh - h0);
    String l0 = winHourLabel(h0), l1 = winHourLabel(h0 + 1);
    if (windowHour >= 0) fh = 0;
    winShadowText(l0, W - 4 - winTextW(l0), 3 + pjf->cap, 1 - fh);
    if (fh > 0) winShadowText(l1, W - 4 - winTextW(l1), 3 + pjf->cap, fh);
    a = micros();
    pushCanvas();
    pushUs += micros() - a;
    frames++;
    uint32_t fr = ESP.getFreeHeap(); if (fr < minFree) minFree = fr;
    if (millis() - last >= 5000 || frames == 1) {
      last = millis();
      char b[400];
      snprintf(b, sizeof(b), "{\"run\":true,\"cores\":%d,\"frames\":%u,\"fps\":%.1f,\"renderMs\":%.1f,\"renderMaxMs\":%.1f,\"setMs\":%.1f,"
               "\"pass1Ms\":%.1f,\"pass2Ms\":%.1f,\"restMs\":%.1f,\"pushMs\":%.1f,\"sceneRam\":%u,"
               "\"freeBefore\":%u,\"largestBefore\":%u,\"freeAfterLoad\":%u,\"largestAfterLoad\":%u,\"minFree\":%u,\"hour\":%.2f}",
               winGo ? 2 : 1, (unsigned)frames, frames * 1000.0f / (millis() - start + 1), renderUs / 1000.0f / frames, renderMax / 1000.0f,
               stUs[0] / 1000.0f / frames, stUs[1] / 1000.0f / frames, stUs[2] / 1000.0f / frames, stUs[3] / 1000.0f / frames,
               pushUs / 1000.0f / frames, (unsigned)(s->bytes + sizeof(win::Scene)), (unsigned)free0, (unsigned)big0,
               (unsigned)free1, (unsigned)big1, (unsigned)minFree, hh);
      windowStats = b;
      Serial.printf("window: %s\n", b);
    }
    int32_t wait = 40 - (int32_t)(millis() - t0);  // up to 25 frames a second
    if (waitMs(wait > 0 ? wait : 1)) break;
  }
  pushDither = false;
  winStopWorker();
  win::freeScene(*s); free(s);
  f.close();
}

static void handleWindowGet() { sendJson(windowStats); }
static void handleWindowData() {                   // raw body: the scene file
  HTTPRaw &raw = web->raw();
  if (raw.status == RAW_START) {
    windowUpBytes = 0;
    if (!fromOwnPage()) return;
    windowUp = LittleFS.open("/window.tmp", "w");
  } else if (raw.status == RAW_WRITE && windowUp) {
    windowUp.write(raw.buf, raw.currentSize); windowUpBytes += raw.currentSize;
  } else if (raw.status == RAW_END && windowUp) {
    windowUp.close();
    if (windowUpBytes < 96) { LittleFS.remove("/window.tmp"); windowUpBytes = 0; return; }   // an empty POST (?play=1) keeps the scene
    LittleFS.remove("/window.pjw"); LittleFS.rename("/window.tmp", "/window.pjw");
  } else if (raw.status == RAW_ABORTED && windowUp) { windowUp.close(); LittleFS.remove("/window.tmp"); }
}
static void handleWindowPost() {
  if (!touch()) return;
  sendJson(String("{\"ok\":") + (windowUpBytes ? "true" : "false") + ",\"stored\":" + windowUpBytes + "}");
  windowUpBytes = 0;
}
static void handleWindowPlay() {                   // own route: the server skips URL arguments on routes with a raw body
  if (!touch()) return;
  {
    windowMin = constrain((int)(web->hasArg("min") ? web->arg("min").toInt() : 10), 1, 600);
    windowDay = constrain((int)(web->hasArg("day") ? web->arg("day").toInt() : 30), 5, 86400);
    windowHour = web->hasArg("hour") ? constrain(web->arg("hour").toFloat(), 0.0f, 23.99f) : -1;
    windowWx = web->hasArg("wx") ? constrain((int)web->arg("wx").toInt(), 0, 7) : -1;
    windowReq = true;
    holdPlayback = false;
    buttonAction = BTN_NEXT;                        // end the item that is playing now
  }
  sendJson(String("{\"ok\":true,\"play\":") + (windowReq ? "true" : "false") + ",\"scene\":" + (LittleFS.exists("/window.pjw") ? "true" : "false") + "}");
}
void windowRoutes() {
  web->on("/api/window", HTTP_GET, handleWindowGet);
  web->on("/api/window", HTTP_POST, handleWindowPost, handleWindowData);
  web->on("/api/window-play", HTTP_POST, handleWindowPlay);
}
