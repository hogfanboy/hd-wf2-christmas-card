// ---------- Getting the weather without stopping the show ----------
// The forecast, air quality, US alerts and radar pictures take 1-10 s to download. A task on core 0 (the WiFi's core) does that while
// core 1 keeps drawing, normally during the item before the weather. Rules that keep it safe:
//  * The task only writes to its own WxJob (weather.ino). The drawing loop copies it over between show items (wxTake),
//    so the numbers never change in the middle of a screen.
//  * Boards without PSRAM: HTTPS (the alerts) needs ~50 KB, the radar almost as much. The GIF player and the row-skip copy are lent out for it
//    (playerLend), which effects, clocks and weather screens don't need. So it never starts during a picture or video,
//    and an item before a picture plays a little longer if the download is still going (wxHold).
#include <atomic>
static std::atomic<bool> wjDone{false}, wjSkip{false};   // the task is finished; leave out the parts not started yet
static TaskHandle_t wjTask = nullptr;
static bool wjHold = false;                      // the next item can't start before the download is in
static const uint32_t WX_NEW = 10UL * 60 * 1000, WX_OK = 30UL * 60 * 1000;   // older: ask again in the background / wait for it

static void wxTaskRun(void *) {
  uint32_t t0 = millis();
  for (uint8_t p : {WJ_FC, WJ_AIR, WJ_ALERTS, WJ_RADAR}) {
    if (!(wj->parts & p) || wjSkip) continue;
    if (p == WJ_FC) wj->fcOk = forecastGet(wj->extra);
    else if (p == WJ_AIR) wj->aqi = airGet(wj->extra);
    else if (p == WJ_ALERTS) alertsGet(wj->extra);
    else rdLoad(wj->rd);
    wj->did |= p;
  }
  Serial.printf("Weather task: %u ms, parts %u of %u, stack left %u, free heap %u\n", (unsigned)(millis() - t0), wj->did, wj->parts,
                (unsigned)uxTaskGetStackHighWaterMark(nullptr), (unsigned)ESP.getFreeHeap());
  wjDone = true;                                 // from here on wj belongs to the drawing loop
  for (;;) vTaskSuspend(nullptr);                // the loop deletes the task, so its stack is free right then
}
bool wxBusy() { return wj && !wjDone; }
static void wxTaskEnd() {                         // after wjDone: gives the task's stack back
  if (!wjTask) return;
  while (eTaskGetState(wjTask) != eSuspended) delay(1);
  vTaskDelete(wjTask); wjTask = nullptr;
}
// Something needs the memory in one piece (HTTPS, radar, panel restart, hotspot): wait for the task. now = leave out
// what it hasn't started. Boards with PSRAM have room for both.
void wxWait(bool now) {
#if !HAS_PSRAM
  if (!wj) return;
  if (now) wjSkip = true;
  wj->rd.stop = true;                            // the radar can go on later where it stopped
  while (!wjDone) delay(5);
  wxTaskEnd();
#endif
}
// The radar pictures only: also in the middle of a weather item. True = there were some to take.
bool wxTakeRadar() {
  if (!wj || !wjDone || !(wj->did & WJ_RADAR)) return false;
  rdTake(wj->rd); wj->did &= ~WJ_RADAR;
  return true;
}
// The task's results become the weather on the screen. Only between show items.
static void wxTake() {
  if (!wj || !wjDone) return;
  wxTakeRadar();
  wxTaskEnd();
  uint32_t now = millis();
  if (wj->did & WJ_FC) { if (wj->fcOk) wx = wj->fc; else wx.failAt = now | 1; }
  if (wj->did & WJ_AIR) {
    String key = wj->extra.substring(wj->extra.indexOf(',') + 1);
    if (aq.key != key) { aq = {}; aq.key = key; }
    if (wj->aqi >= 0) { aq.aqi = wj->aqi; aq.n = wj->aqN; aq.hr0 = wj->aqHr0; memcpy(aq.h, wj->aqH, sizeof(aq.h)); aq.at = now; aq.failAt = 0; } else aq.failAt = now | 1;
  }
  if (wj->did & WJ_ALERTS) {
    String key = alertKey(wj->extra);
    if (wa.key != key) { wa = {}; wa.key = key; }
    if (wj->alCode == 200) { memcpy(wa.a, wj->al, sizeof(wa.a)); wa.n = wj->alN; wa.at = now; wa.failAt = 0; wa.covered = true; }
    else if (wj->alCode == 400 || wj->alCode == 404) { wa.n = 0; wa.at = now; wa.covered = false; }   // not a US place
    else wa.failAt = now | 1;
  }
  delete wj; wj = nullptr;
}
static bool wxWithin(uint32_t at, uint32_t ms) { return at && (int32_t)(millis() - at) < (int32_t)ms; }   // signed: failure times are made odd, so can be 1 ms ahead
// What should be asked again for this town (WJ_*): the forecast after 10 minutes, alerts after 8 (6 hours outside the
// US), air quality after 25; 5-10 minutes after a failure.
static uint8_t wxDue(const String &extra, uint8_t alerts) {
  uint8_t due = 0;
  if (!(wx.ok && wx.key == extra && millis() - wx.at < WX_NEW) && !wxWithin(wx.failAt, 5UL * 60 * 1000)) due |= WJ_FC;
  bool same = aq.key == extra.substring(extra.indexOf(',') + 1);
  if (!(same && (wxWithin(aq.at, 25UL * 60 * 1000) || wxWithin(aq.failAt, 10UL * 60 * 1000)))) due |= WJ_AIR;
  if (alerts == 1 && timeValid()) {              // checking the certificate needs the date
    same = wa.key == alertKey(extra);
    if (!(same && (wxWithin(wa.at, (wa.covered ? 8UL : 360UL) * 60 * 1000) || wxWithin(wa.failAt, 5UL * 60 * 1000)))) due |= WJ_ALERTS;
  }
  return due;
}
// Starts the task. False: nothing to get, no WiFi, one is still going, or no memory for it.
static bool wxAsk(const String &extra, uint8_t parts, uint8_t rzoom) {   // rzoom: the radar range
  if (!parts || wj || WiFi.status() != WL_CONNECTED) return false;
  wj = new (std::nothrow) WxJob();
  if (!wj) return false;
  wj->extra = extra; wj->parts = parts;
  if (parts & WJ_RADAR) { float lat, lon; wxLatLon(extra, lat, lon); rdStart(wj->rd, lat, lon, rzoom); }
  wjDone = false; wjSkip = false;
  if (xTaskCreatePinnedToCore(wxTaskRun, "wx", 8192, nullptr, 1, &wjTask, 0) != pdPASS) {
    Serial.println("Weather task: no memory");
    wjTask = nullptr; delete wj; wj = nullptr;
    return false;
  }
#if !HAS_PSRAM
  if (parts & (WJ_ALERTS | WJ_RADAR)) playerLend();           // after the task's stack is placed, so that doesn't land in the middle of it
#endif
  return true;
}
// A weather item's town as "F,lat,lon". "auto" = the card's own location (online.ino); when that isn't known (no answer
// from the lookup): Naperville, IL, so a fresh card still shows weather.
static String wxTown(const ShowItem &it) {
  String e = it.extra;
  if (e.indexOf("auto") > 0) e = String(geoOk ? e[0] : 'F') + "," + (geoOk ? String(geoLat, 3) + "," + String(geoLon, 3) : String("41.786,-88.148"));
  if (e[0] == 'A') e.setCharAt(0, geoUsesF() ? 'F' : 'C');
  return e;
}
static void wxLatLon(const String &extra, float &lat, float &lon) {
  const int c1 = extra.indexOf(','), c2 = extra.indexOf(',', c1 + 1);
  lat = extra.substring(c1 + 1, c2).toFloat(); lon = extra.substring(c2 + 1).toFloat();
}
// The item has a radar screen, it will play (rain or snow on the way), and it is time for new pictures.
static bool wxRadarDue(const ShowItem &it, const String &extra) {
  if (!(it.wxPages & WXP_RADAR)) return false;
  bool snow; int ends;
  if (!(it.wxPages & WXP_RADAR_ALWAYS) && !(wx.ok && wx.key == extra && rainSoon(&snow, &ends) >= 0)) return false;
  float lat, lon; wxLatLon(extra, lat, lon);
  return rdDue(lat, lon, it.rzoom);
}
// Asks for the radar alone. A finished download of this town that is still waiting to be taken over goes first.
static bool wxAskRadar(const String &extra, uint8_t rzoom) {
  if (wj && wjDone && wj->extra == extra) wxTake();
  return wxAsk(extra, WJ_RADAR, rzoom);
}
// Good enough to show right away: up to 30 minutes old (front tap: 3 hours).
static bool wxFresh(const String &extra) { return wx.ok && wx.key == extra && millis() - wx.at < (weatherQuick ? 3UL * 3600 * 1000 : WX_OK); }
// Nothing to show yet: the item's effect with a short line over it until the forecast is in. False = interrupted.
// Also ends when it can't be had (no WiFi, service down); the caller then shows the last numbers, if any.
static bool wxGetting(const ShowItem &item) {
  ShowItem it = item;
  if (it.effect == FX_AUTO) it.effect = FX_NONE;
  effectInit(it); FxGuard fxg;
  pjLabels = isPJ(it.font);
  shownValid = false;
  uint32_t start = millis();
  for (uint32_t frame = 0; millis() - start < 40000; frame++) {
    if (!wxBusy()) {
      wxTake();
      if (wxFresh(it.extra)) return true;
      uint8_t due = wxDue(it.extra, it.alerts);
      if (!(due & WJ_FC) || !wxAsk(it.extra, weatherQuick ? WJ_FC : due, 0)) return true;
    }
    uint32_t t0 = millis();
    paintBackground(it, frame);
    int dots = 40;
    if (smOn()) { dots = vH / 2 + 10; smC("GETTING", vW / 2, dots - 21, th().acc); smC("WEATHER", vW / 2, dots - 11, th().acc); }   // small walls (xsmall.ino)
    else labelC("GETTING WEATHER", W / 2, 24, th().acc);
    for (int i = 0; i < 3; i++) for (int k = 0; k < 4; k++) px(vW / 2 - 8 + i * 7 + k % 2, dots + k / 2, (int)(frame / 10 % 3) == i ? th().main : th().dim);
    pushCanvas();
    int32_t wait = 40 - (int32_t)(millis() - t0);
    if (waitMs(wait > 0 ? wait : 1)) return false;
  }
  return true;
}
// Item loops ask this when their time is up: true = keep going a moment, the next item has to wait for the download.
bool wxHold(uint32_t over) { return wjHold && wxBusy() && over < 15000; }
static bool wxNoLend(const ShowItem &it) { return !HAS_PSRAM && (it.type == 'p' || it.type == 's'); }   // needs the memory itself
// Called as each item starts: takes in what the task brought, then sends it out for the next weather item in the show.
void wxService(const ShowItem &it) {
  wjHold = false;
  if (wxNoLend(it)) wxWait(false);
  wxTake();
  // Lent memory comes back here; a piece that can't be had yet is tried again at every item. Only pictures can't do without.
  if (!wj && !playerWhole() && !playerAlloc() && it.type == 'p') quietRestart(BOOT_LOWMEM);
  const ShowItem *next = nullptr, *town = nullptr;
  size_t n = playOrder.size();
  for (size_t k = 0; k < n && !(next && town); k++) {
    const ShowItem &c = playlist[playOrder[(playIdx + k) % n]];   // playIdx is already past this item
    if (!itemActive(c)) continue;
    if (!next) next = &c;
    if (!town && c.type == 'w') town = &c;
  }
  wjHold = next && wxNoLend(*next);
  if (!town) return;
  String key = wxTown(*town);
  if (next == town && !wxFresh(key)) wjHold = true;
  if (wj || it.type == 'p' || it.type == 's') return;
  if (it.type == 'w' && !wxFresh(wxTown(it))) return;   // nothing for this one yet: playWeather gets it first
  wxAsk(key, wxDue(key, town->alerts) | (wxRadarDue(*town, key) ? WJ_RADAR : 0), town->rzoom);
}
