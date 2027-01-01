// ---------- Getting the weather, stocks and location without stopping the show ----------
// The forecast, air quality, US alerts, radar pictures, market quotes and the card's location (online.ino) take 1-10 s to download. A task on core 0 (the WiFi's core) does that while
// core 1 keeps drawing, normally during the item before the weather. Rules that keep it safe:
//  * The task only writes to its own WxJob (weather.ino). The drawing loop copies it over between show items (wxTake),
//    so the numbers never change in the middle of a screen.
//  * The location is taken over as soon as it is in (wxTakeGeo): only the time zone changes with it.
//  * Boards without PSRAM: HTTPS (alerts, quotes, check-in) needs ~50 KB, the radar almost as much. The GIF player is lent out for it
//    (playerLend), which effects, clocks and weather screens don't need. So it never starts during a picture or video,
//    and an item before a picture plays a little longer if the download is still going (wxHold).
//  * There too: HTTPS takes ~74 KB for a moment (certificates), ~50 KB until it is done, and leaves ~28 KB. So it doesn't run
//    together with the radar screen, which needs 12 KB more: each waits for the other (rdShowing, wxSecure).
#include <atomic>
static std::atomic<bool> wjDone{false}, wjSkip{false};   // the task is finished; leave out the parts not started yet
static const uint8_t WJ_HTTPS = WJ_ALERTS | WJ_FEED | WJ_LIVE | WJ_CHECKIN;
static TaskHandle_t wjTask = nullptr;
static uint32_t wjSince = 0;                     // millis() when it started
static std::atomic<bool> wjSecure{false};        // an HTTPS download is at work: the lowest free memory there is
static bool wjHold = false;                      // the next item can't start before the download is in
static const uint32_t WX_NEW = 10UL * 60 * 1000, WX_OK = 30UL * 60 * 1000;   // older: ask again in the background / wait for it

// The lowest free memory during the last download of each kind, and what was free before it (/api/info "https": alerts, stocks, check-in, live prices).
uint32_t wxLow[4][2] = {};
static void wxTaskRun(void *) {
  uint32_t t0 = millis();
  for (uint8_t p : {WJ_GEO, WJ_FC, WJ_AIR, WJ_ALERTS, WJ_FEED, WJ_LIVE, WJ_RADAR, WJ_CHECKIN}) {
    if (!(wj->parts & p) || wjSkip) continue;
    if (p == WJ_GEO) geoGet();
    else if (p == WJ_FC) wj->fcOk = forecastGet(wj->extra);
    else if (p == WJ_AIR) wj->aqi = airGet(wj->extra);
    else if (p & WJ_HTTPS) {
      for (uint32_t t = millis(); !HAS_PSRAM && (rdShowing || cuOn) && !wjSkip && millis() - t < 30000;) delay(50);   // the radar screen's 12 KB first, the large buddy's 4
      if (wjSkip) continue;
      wjSecure = true;
      uint32_t *low = wxLow[p == WJ_ALERTS ? 0 : p == WJ_FEED ? 1 : p == WJ_CHECKIN ? 2 : 3];
      low[0] = ESP.getFreeHeap();
      const bool watch = heap_caps_monitor_local_minimum_free_size_start() == ESP_OK;
      if (p == WJ_ALERTS) alertsGet(wj->extra); else if (p == WJ_FEED) marketGet(); else if (p == WJ_LIVE) liveGet(); else checkinGet();
      if (watch) { low[1] = ESP.getMinFreeHeap(); heap_caps_monitor_local_minimum_free_size_stop(); }
      wjSecure = false;
    }
    else rdLoad(wj->rd);
    wj->did |= p;
  }
  Serial.printf("Weather task: %u ms, parts %u of %u, stack left %u, free heap %u\n", (unsigned)(millis() - t0), wj->did, wj->parts,
                (unsigned)uxTaskGetStackHighWaterMark(nullptr), (unsigned)ESP.getFreeHeap());
  wjDone = true;                                 // from here on wj belongs to the drawing loop
  for (;;) vTaskSuspend(nullptr);                // the loop deletes the task, so its stack is free right then
}
bool wxBusy() { return wj && !wjDone; }
bool wxStuck() { return wxBusy() && millis() - wjSince > 15UL * 60 * 1000; }   // every wait in there ends by itself; should one not, no weather, update or nightly restart would ever come again
bool wxSecure() { return !HAS_PSRAM && wjSecure; }   // big pieces of memory should wait a moment (radar screen)
// An HTTPS download is at work or comes next in the task. Screens leave out what they can do without for these seconds
// (the crumbs of the buddy clock, 4 KB; the fire, 8 KB), or a WF2 gets down to a few KB.
bool wxTight() { return !HAS_PSRAM && wxBusy() && (wj->parts & ~wj->did & WJ_HTTPS); }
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
  for (int did = -1; !wjDone; delay(5)) if (wj->did != did) { did = wj->did; hangBeat(); }   // each part may take its time, a stuck one not
  wxTaskEnd();
#endif
}
// The radar pictures only: also in the middle of a weather item. True = there were some to take.
bool wxTakeRadar() {
  if (!wj || !wjDone || !(wj->did & WJ_RADAR)) return false;
  rdTake(wj->rd); wj->did &= ~WJ_RADAR;
  return true;
}
// The location: at any time. Without other results waiting, the job is over with it.
void wxTakeGeo() {
  if (!wj || !wjDone || !(wj->did & WJ_GEO)) return;
  wj->did &= ~WJ_GEO;
  geoTake();
  if (!wj->did) { wxTaskEnd(); delete wj; wj = nullptr; }
}
// ---- More than one town in the show ----
// wx, aq and wa hold one town; the others wait here, so that switching between them doesn't ask the services every time.
struct TownKept { Weather w; decltype(aq) a; decltype(wa) al; };
static std::vector<TownKept *> townsKept;        // three at most, the longest unused goes first
static void townUse(const String &extra) {       // brings a town that waits onto the screen's place
  if (wx.key == extra) return;
  for (size_t i = 0; i < townsKept.size(); i++) if (townsKept[i]->w.key == extra) {
    TownKept *k = townsKept[i];
    const uint32_t fail = wx.failAt;             // (the service's trouble, not the town's)
    std::swap(k->w, wx); std::swap(k->a, aq); std::swap(k->al, wa); wx.failAt = fail;
    townsKept.erase(townsKept.begin() + i); townsKept.push_back(k);
    return;
  }
}
static void townKeep() {                         // before another town's forecast takes its place
  if (!wx.ok || wx.key.indexOf(',') < 0) return;
  TownKept *k = nullptr;
  if (townsKept.size() >= 3) { k = townsKept[0]; townsKept.erase(townsKept.begin()); } else k = new (std::nothrow) TownKept;
  if (!k) return;
  k->w = wx; k->a = aq; k->al = wa; townsKept.push_back(k);
  aq = {}; wa = {};
}
// The task's results become the weather on the screen. Only between show items.
static void wxTake() {
  if (!wj || !wjDone) return;
  wxTakeGeo();
  if (!wj) return;
  wxTakeRadar();
  wxTaskEnd();
  if (wj->did & WJ_FEED) marketTake();
  if (wj->did & WJ_LIVE) liveTake();
  if (wj->did & WJ_CHECKIN) checkinTake();
  uint32_t now = millis();
  if (((wj->did & WJ_FC) && wj->fcOk) || ((wj->did & WJ_AIR) && wj->aqi >= 0) || ((wj->did & WJ_ALERTS) && wj->alCode > 0)) netAlive();
  if (wj->did & (WJ_FC | WJ_AIR | WJ_ALERTS)) townUse(wj->extra);
  if ((wj->did & WJ_FC) && wj->fcOk && wx.key != wj->extra) townKeep();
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
  townUse(extra);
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
  if (parts & (WJ_FEED | WJ_LIVE)) marketAsked();
  wjDone = false; wjSkip = false; wjSince = millis();
  if (xTaskCreatePinnedToCore(wxTaskRun, "wx", 8192, nullptr, 1, &wjTask, 0) != pdPASS) {
    Serial.println("Weather task: no memory");
    wjTask = nullptr; delete wj; wj = nullptr;
    return false;
  }
#if !HAS_PSRAM
  if (parts & (WJ_HTTPS | WJ_RADAR)) playerLend();           // after the task's stack is placed, so that doesn't land in the middle of it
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
  if (wj && wjDone && (wj->extra == extra || wj->extra.isEmpty())) wxTake();
  return wxAsk(extra, WJ_RADAR, rzoom);
}
// Good enough to show right away: up to 30 minutes old (front tap: 3 hours).
static bool wxFresh(const String &extra) { townUse(extra); return wx.ok && wx.key == extra && millis() - wx.at < (weatherQuick ? 3UL * 3600 * 1000 : WX_OK); }
// Nothing to show yet: the item's effect with a short line over it ("GETTING" + what) until ready() says so, 40 s at most.
// False = interrupted.
static bool wxGettingScreen(const ShowItem &item, const char *what, const std::function<bool()> &ready) {
  ShowItem it = item;
  if (it.effect == FX_AUTO) it.effect = FX_NONE;
  effectInit(it); FxGuard fxg;
  pjLabels = isPJ(it.font);
  shownValid = false;
  uint32_t start = millis();
  for (uint32_t frame = 0; millis() - start < 40000; frame++) {
    if (!wxBusy()) { wxTake(); if (ready()) return true; }
    uint32_t t0 = millis();
    paintBackground(it, frame);
    int dots = 40;
    if (smOn()) { dots = vH / 2 + 10; smC("GETTING", vW / 2, dots - 21, th().acc); smC(what, vW / 2, dots - 11, th().acc); }   // small walls (xsmall.ino)
    else labelC((String("GETTING ") + what).c_str(), W / 2, 24, th().acc);
    for (int i = 0; i < 3; i++) for (int k = 0; k < 4; k++) px(vW / 2 - 8 + i * 7 + k % 2, dots + k / 2, (int)(frame / 10 % 3) == i ? th().main : th().dim);
    pushCanvas();
    int32_t wait = 40 - (int32_t)(millis() - t0);
    if (waitMs(wait > 0 ? wait : 1)) return false;
  }
  return true;
}
// These also end when it can't be had (no WiFi, service down); the caller then shows what it has, if anything.
static bool wxGetting(const ShowItem &it) {
  return wxGettingScreen(it, "WEATHER", [&]() {
    if (wxFresh(it.extra)) return true;
    const uint8_t due = wxDue(it.extra, it.alerts);
    return !(due & WJ_FC) || !wxAsk(it.extra, weatherQuick ? WJ_FC : due, 0);
  });
}
static bool wxGetMarket(const ShowItem &it) {
  return wxGettingScreen(it, "STOCKS", []() { return marketFresh() || !marketDue() || !wxAsk("", WJ_FEED, 0); });
}
static bool geoAsk() { if (!geoDue()) return false; geoAsked(); return wxAsk("", WJ_GEO, 0); }
static bool geoGoing() { return wj && (wj->parts & WJ_GEO); }
static bool wxGetGeo(const ShowItem &it) {
  if (!geoGoing() && !geoDue()) return true;
  return wxGettingScreen(it, "WEATHER", []() { return geoOk || !geoAsk(); });
}
// Item loops ask this when their time is up: true = keep going a moment, the next item has to wait for the download.
bool wxHold(uint32_t over) { return wjHold && wxBusy() && over < 15000; }
static bool wxNoLend(const ShowItem &it) { return !HAS_PSRAM && (it.type == 'p'); }   // needs the memory itself
static bool isGif(const ShowItem &it) { return it.type == 'p' && it.file.endsWith(".gif"); }
// Between items, and while the address is up (next = nullptr). The location is one small plain request, so next to a GIF it
// is fine. Boards without PSRAM: a video or full-color picture needs that memory too, so then a calmer item is waited for;
// a show without any stops for it, for a second as a rule (wxService).
void geoService(const ShowItem *next) {
  wxTakeGeo();
  if (!geoDue() || wxBusy()) return;
  if (next && wxNoLend(*next) && !isGif(*next))
    for (const ShowItem &c : playlist) if (!wxNoLend(c) || isGif(c)) return;
  wxTake();
  geoAsk();
}
// Called as each item starts: takes in what the task brought, then sends it out for the next weather item in the show.
void wxService(const ShowItem &it) {
  wjHold = false;
  if (wxNoLend(it) && !(isGif(it) && wj && wj->parts == WJ_GEO && playerWhole())) wxWait(false);   // (the location alone may go on next to a GIF)
  wxTake();
  // Lent memory comes back here; a piece that can't be had yet is tried again at every item. Only pictures can't do without.
  if (!wj && !playerWhole() && !playerAlloc() && it.type == 'p') quietRestart(BOOT_LOWMEM);
  const ShowItem *next = nullptr, *town = nullptr, *stock = nullptr;
  size_t n = playOrder.size();
  // The stocks screen holds up to 6 KB and takes more while it starts: without PSRAM no HTTPS for it while it is on itself,
  // unless the show has nothing calmer. The newest prices come during the last item before it, so once a round at most.
  bool calm = false, last = false, seen = false;   // calm: there is an item to load them in; last: this is the last one before the stocks
  for (size_t k = 0; k < n; k++) {
    const ShowItem &c = playlist[playOrder[(playIdx + k) % n]];   // playIdx is already past this item
    if (!itemActive(c)) continue;
    if (!next) next = &c;
    if (c.type != 'p') { if (!seen) last = c.type == 's'; seen = true; if (c.type != 's') calm = true; }
    if (!town && c.type == 'w') town = &c;
    if (!stock && c.type == 's') stock = &c;
  }
  wjHold = next && wxNoLend(*next);
  String key;
  if (town) key = wxTown(*town);
  if (town && next == town && !wxFresh(key)) wjHold = true;
  if (stock && next == stock && !marketFresh()) wjHold = true;
  if (wj || it.type == 'p') return;
  if (it.type == 'w' && !wxFresh(wxTown(it))) return;   // nothing for this one yet: playWeather gets it first
  if (it.type == 's' && !marketFresh() && marketDue()) return;   // the same for playStocks
  const bool now = it.type != 's' || !calm || HAS_PSRAM;
  uint8_t parts = stock && now && marketDue() ? WJ_FEED : 0;
  if (stock && now && (last || !calm) && liveDue()) parts |= WJ_LIVE;
  if (town) parts |= wxDue(key, town->alerts) | (wxRadarDue(*town, key) ? WJ_RADAR : 0);
  // Once a day (checkin.ino). It takes the most memory of all, so without PSRAM it goes alone and only while there is plenty,
  // not next to the big clocks or the stocks. A show that never leaves that much checks in at 3 am (checkinNight).
  if (HAS_PSRAM) { if (checkinDue()) parts |= WJ_CHECKIN; }
  else if (!parts && now && !(it.type == 'c' && it.look) && ESP.getFreeHeap() >= CHECKIN_ROOM && checkinDue()) parts = WJ_CHECKIN;
  if (wxAsk(key, parts, town ? town->rzoom : 0) && !HAS_PSRAM && next && next->type == 's' && it.type != 's' && (parts & WJ_HTTPS)) wjHold = true;   // through before the stocks start
}
