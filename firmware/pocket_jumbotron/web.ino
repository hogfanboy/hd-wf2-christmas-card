// Web API for the app, the starter page that loads the app from the website, and the built-in app (/local, HAS_LOCAL_APP).

#include "pages.h"

// ---------- Common HTTP helpers ----------
// Only the card's own page may use the API. Any website the owner visits could otherwise make their browser POST
// to the card (wipe the show, flash firmware): browsers send such posts without asking. The page runs on the
// card's address, so its posts carry Origin = Host. Tools (curl, node) send no Origin and are fine. The Host
// check stops DNS rebinding (an attacker's name pointed at the card's IP): Host must be an IP or the card's name.
static bool fromOwnPage() {
  if (portalActive) return true;                   // hotspot: no internet, only the setup page can reach it
  String host = web->hostHeader();
  int colon = host.lastIndexOf(':');
  if (colon > 0 && host[0] != '[') host = host.substring(0, colon);
  host.toLowerCase();
  bool ip = host.length() > 0;
  for (char c : host) if (!isdigit(c) && c != '.') ip = false;
  if (!ip && host[0] != '[') {                       // its name, alone or with an ending only a home router gives out
    String me = hostName; me.toLowerCase();
    if (!host.startsWith(me)) return false;
    const String end = host.substring(me.length());
    bool home = false;
    for (const char *e : {"", ".local", ".lan", ".home", ".localdomain", ".home.arpa", ".internal", ".fritz.box", ".attlocal.net"}) home |= end == e;
    if (!home) return false;
  }
  if (web->method() != HTTP_POST || !web->hasHeader("Origin")) return true;
  String o = web->header("Origin"); o.toLowerCase();
  return o == "http://" + host || o.startsWith("http://" + host + ":");
}
static bool touch() {
  lastActivity = millis(); netAlive();
  Serial.printf("HTTP %s %s\n", web->method() == HTTP_POST ? "POST" : "GET", web->uri().c_str());
  if (fromOwnPage()) return true;
  Serial.printf("  refused: Host %s, Origin %s\n", web->hostHeader().c_str(), web->header("Origin").c_str());
  web->send(403, "text/plain", "only the card's own page can do this");
  return false;
}
static String jsonEsc(String s) { s.replace("\\", "\\\\"); s.replace("\"", "\\\""); return s; }
static void sendJson(const String &s) { web->send(200, "application/json", s); }
// What the app's page may talk to, however it got here: the card, its websites, and the services the app asks itself.
static void sendAppRules() {
  const char *s[3]; const int n = siteList(s); String w;
  for (int i = 0; i < n; i++) w += " https://" + hostOf(s[i]);
  web->sendHeader("Content-Security-Policy", "default-src 'self' blob: data: 'unsafe-inline' 'unsafe-eval'; connect-src 'self' blob: data: https://*.open-meteo.com https://api.weather.gov https://mesonet.agron.iastate.edu https://api.rainviewer.com https://tilecache.rainviewer.com https://cdn.jsdelivr.net" + w +
                  "; img-src 'self' blob: data:" + w + "; form-action 'self'; base-uri 'none'; object-src 'none'; frame-src 'none'");
}
static void sendPage(const uint8_t *gz, size_t len) {
  web->sendHeader("Content-Encoding", "gzip");
  web->sendHeader("Cache-Control", "no-store");
  web->send_P(200, "text/html", (const char *)gz, len);
}

// The page /buddy: tries the walking buddy's effects now, whatever the weather is (wxwalk.ino wwDemo). Changes nothing.
static const char BUDDY_PAGE[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Buddy effects</title>
<style>body{font:18px system-ui;background:#14161c;color:#eee;max-width:420px;margin:0 auto;padding:20px}button{display:block;width:100%;margin:12px 0;padding:16px;font:600 18px system-ui;border:0;border-radius:12px;background:#ffc83c;color:#222}p{color:#aab}</style>
<h2>Try the buddy</h2><p>Tap one and look at the display. It plays once with made-up weather, then your show goes on. Nothing is saved.</p>
<button value="35">All four in a row</button><button value="30">Cloudy day</button><button value="34">Cloudy day with snow</button><button value="31">Night</button><button value="32">Holiday (tap again: next outfit)</button><button value="33">Thunderstorm</button><h2>Things to play with</h2><button value="85">All five in a row</button><button value="80">Morning coffee, then kite, skateboard or bubbles (tap again: next one)</button><button value="81">Hot day: ice cream</button><button value="82">Rain: puddles</button><button value="83">Snow: the sled</button><button value="84">Clear evening: shooting star</button><h2>More to wear, play with and do</h2><button value="95">All nine in a row</button><button value="86">Basketball</button><button value="87">Balloon (one P5 only)</button><button value="88">Headphones</button><button value="89">Rain: rubber boots and a duck</button><button value="90">Snow: the rolling snowball</button><button value="91">Summer night: nightcap</button><button value="92">December evening: Christmas lights</button><button value="93">Christmas Eve: the sleigh</button><button value="94">New Year's Eve: the sparkler</button><h2>Rain and snow on the way</h2><button value="38">The nudge: rain is close</button><button value="39">The nudge: snow is close</button><button value="36">Rain screen</button><button value="37">Snow screen</button><h2>Wind and humidity</h2><button value="40">All seven in a row</button><button value="41">Breezy day: the kite</button><button value="42">Strong cold wind</button><button value="43">Strong wind and rain</button><button value="44">Dry air</button><button value="45">Comfortable air</button><button value="46">Muggy air</button><button value="47">Damp: the frog</button><h2>Sunrise and sunset</h2><button value="50">By day</button><button value="51">By night</button><h2>Air quality</h2><button value="60">Clean air</button><button value="61">Bad air that clears up</button><button value="62">Clean winter air</button><h2>The big clocks (a minute lasts 5 seconds)</h2><button value="100">The buddy runs the clock</button><button value="101">The sky in the numbers</button><button value="102">Clean</button><h2>Sun and clouds (made up)</h2><button value="120">Every weather, then five skies</button><button value="121">The sky clock at noon</button><h2>Stocks (made up)</h2><button value="110">All on one screen</button><button value="112">Up: golf</button><button value="117">Up over 1%: coins</button><button value="111">Up over 2%: rocket</button><button value="116">No change: tennis</button><button value="113">Down: roller coaster</button><button value="114">Down over 2%: bear</button><button value="115">Weekend</button><button value="118">Today, week and year</button><button value="119">From today back to the year</button><h2>Fireworks</h2><button value="130">July 4th show</button><button value="131">New Year's midnight</button><button value="132">Behind the screens (2 minutes)</button><h2>Radar</h2><button value="70">The real radar, now</button><button value="71">Storms on the way (made up)</button><button value="72">Light rain (made up)</button><button value="73">Snow (made up)</button><p id="s"></p>
<script>document.querySelectorAll('button').forEach(b=>b.onclick=async()=>{const s=document.getElementById('s');s.textContent='...';try{s.textContent=(await fetch('/api/buddy?k='+b.value,{method:'POST'})).ok?'Playing: '+b.textContent:'The display said no.'}catch(e){s.textContent='No answer from the display.'}})</script></html>)HTML";

// ---------- Home-WiFi page + API ----------
#if HAS_LOCAL_APP
static void handleIndex() { if (!touch()) return; sendAppRules(); sendPage(WEB_INDEX_GZ, WEB_INDEX_GZ_LEN); }
#endif

static int countPictures() {
  int n = 0;
  File dir = LittleFS.open("/gifs");
  if (dir && dir.isDirectory()) for (File f = dir.openNextFile(); f; f = dir.openNextFile()) n++;
  return n + vsN;                                    // + videos in the raw store (vstore.ino; 0 without one)
}
// What this card can play, so the app needn't know boards (board.h). h264: PJV3 ("Smaller video") at 1x, x2: also
// 256x128; raw: raw .pjv ("Best video"); sound: plays a video's sound; shake: the snow globe effect; pjv4: streams long PJV4 videos;
// wxgraph: 12 hours and 5 days of weather are still graphs (older firmware slides them; the preview follows);
// play: it has toys on that walk (xplay.ino); budwalk: the weather buddy walks the 12 hours, with the dog option; rainwalk: also the rain screen; nudge: it breaks into the show;
// radarmap: radar with Auto range (rzoom=auto), and it knows city names on its maps;
// stocks: the board, the buddy on the day's line and the time of each price (xstocks.ino);
// wxturns: the shorter weather round, where wind, humidity, air and sun take turns (weather.ino).
#define JB(x) ((x) ? "true" : "false")
#define BOARD_JSON ",\"board\":\"" BOARD_NAME "\",\"h264\":true,\"x2\":%s,\"raw\":%s,\"sound\":%s,\"shake\":%s,\"pjv4\":%s,\"wxgraph\":true,\"play\":2,\"budwalk\":%s,\"rainwalk\":%s,\"nudge\":true,\"radarmap\":true,\"wxturns\":true,\"stocks\":3"
#define BOARD_ARGS JB(HAS_PSRAM), JB(HAS_PSRAM), JB(HAS_SENSORS), JB(HAS_SENSORS), JB(HAS_PSRAM), JB(wwOn()), JB(wwOn() && !wallSmall())
// Storage helpers: videos live on the SD card when there is one.
// (sdOk and the video store are constant false / empty on boards without them, so this is plain LittleFS there.)
uint64_t sdUsedByUs() { uint64_t n = 0; if (!sdOk) return 0; File d = SD_FS.open("/gifs"); if (d) for (File f = d.openNextFile(); f; f = d.openNextFile()) n += f.size(); return n; }
uint64_t spaceTotal() { return (uint64_t)LittleFS.totalBytes() - (appCopySize() + 4095) / 4096 * 4096 + (sdOk ? sdTotal : 0) + vsTotalBytes(); }
// How full it is and how many pictures there are. Counting walks the whole storage (~0.1 s), so /api/info gives the last
// count, else every look from the phone made scrolling text stumble. Counted at the start and as a new show begins to
// play; whatever else adds or removes files calls stoChanged(), then the next /api/info counts again. The radar's few
// small files come and go by themselves: its download refreshes stoFs (radar.ino).
uint32_t stoFs = 0;                                  // LittleFS bytes used
static uint64_t stoSd = 0;                           // our videos on the SD card
static uint32_t stoSdMB = 0, stoPics = 0;            // everything on the SD card; pictures and videos
static bool stoStale = true;
void stoChanged() { stoStale = true; }
void stoCount() {
  stoFs = LittleFS.usedBytes();
  stoPics = countPictures();
#if HAS_SD
  if (sdOk) { stoSd = sdUsedByUs(); stoSdMB = SD_MMC.usedBytes() >> 20; }
#endif
  stoStale = false;
}
uint64_t spaceUsed() { return (uint64_t)stoFs - (appCopySize() + 4095) / 4096 * 4096 + stoSd + vsUsedBytes(); }
// The size of this software and of its slot. (ESP.getSketchSize() would check the whole program, 1.7 MB, for the same number.)
static uint32_t appSize = 0, appMax = 0;
void appMeasure() {
  const esp_partition_t *p = esp_ota_get_running_partition();
  esp_image_metadata_t m = {};
  if (p) { const esp_partition_pos_t pos = {p->address, p->size}; if (esp_image_get_metadata(&pos, &m) == ESP_OK) appSize = m.image_len; }
  appMax = ESP.getFreeSketchSpace();                 // = the app slot size
}
bool pictureExists(const String &p) { return LittleFS.exists(p) || (sdOk && SD_FS.exists(p)) || (vsReady() && vsFind(p.substring(6)) >= 0); }
static void handleInfo() {
  if (!touch()) return;
  static const size_t N = 3072;                  // not on the stack: this runs on top of whatever screen is playing
  char *buf = (char *)malloc(N), cardId[8];
  if (!buf) { web->send(503, "text/plain", "out of memory, try again"); return; }
  if (stoStale) stoCount();
  uint8_t mac[6]; WiFi.macAddress(mac); snprintf(cardId, sizeof(cardId), "%02x%02x", mac[4], mac[5]);   // e.g. eed0
  snprintf(buf, N, "{\"api\":1,\"fw\":\"%s\",\"name\":\"%s\",\"total\":%llu,\"used\":%llu,\"files\":%d,\"items\":%u,\"brightness\":%u,\"heap\":%u,"
           "\"up\":%u,\"minHeap\":%u,\"block\":%u,\"boot\":\"%s\",\"bootWhy\":\"%s\",\"quietRestarts\":%u,\"crashes\":%u,"
           "\"tz\":\"%s\",\"nightFrom\":%d,\"nightTo\":%d,\"nightLevel\":%u,\"hwMin\":%u,\"night\":%s,\"time\":%lu,\"place\":\"%s\",\"tzAuto\":%s,\"autoUpdate\":%s,\"theme\":%u,\"themes\":%u,\"wxHome\":\"%s\","
           "\"id\":\"%s\",\"rssi\":%d,\"chip\":\"%s rev %u\",\"app\":%u,\"appMax\":%u,\"boots\":%u,\"lifeCrashes\":%u,\"lastCrash\":\"%s\"" BOARD_JSON "}",
           FW_VERSION, hostName.c_str(), (unsigned long long)spaceTotal(), (unsigned long long)spaceUsed(), (int)stoPics,
           (unsigned)playlist.size(), brightnessPct, (unsigned)ESP.getFreeHeap(),
           (unsigned)upSec(), (unsigned)ESP.getMinFreeHeap(), (unsigned)ESP.getMaxAllocHeap(), BOOT_NAME[bootKind], bootDetail,
           (unsigned)rtcQuietN, (unsigned)rtcCrashN, jsonEsc(tzString).c_str(), nightFrom, nightTo, nightLevel, (unsigned)hwMin,
           nightNow ? "true" : "false", timeValid() ? (unsigned long)time(nullptr) : 0UL,
           geoOk ? jsonEsc(geoCity.substring(0, 40)).c_str() : "", tzAuto ? "true" : "false", autoUpdate ? "true" : "false", themeIx, THEME_N, jsonEsc(wxHome).c_str(),
           cardId, WiFi.status() == WL_CONNECTED ? (int)WiFi.RSSI() : 0, ESP.getChipModel(), (unsigned)ESP.getChipRevision(),
           (unsigned)appSize, (unsigned)appMax, (unsigned)lifeBoots,
           (unsigned)lifeCrashes, lifeLast, BOARD_ARGS);
  { size_t n = strlen(buf);                       // rawUp: the app may use the fast /api/put; lastUp: timing of the previous upload (every board)
    if (n > 1 && buf[n - 1] == '}') snprintf(buf + n - 1, N - n + 1, ",\"rawUp\":%s,\"lastUp\":{\"bytes\":%u,\"ms\":%u,\"writeMs\":%u,\"eraseMs\":%u},\"updTooBig\":\"%s\",\"wall\":{\"one\":%s,\"kind\":%u,\"cols\":%u,\"rows\":%u,\"first\":%u,\"snake\":%u,\"turn\":%u,\"blocks\":true,\"max\":%u,\"fine\":%s,\"pushUs\":%u},\"radar\":{\"z\":%u,\"got\":%u,\"loadMs\":%u,\"waitMs\":%u,\"gapMs\":%u}}",
                                             JB(HAS_FAST_UPLOAD), (unsigned)lastUpBytes, (unsigned)lastUpMs, (unsigned)lastUpWriteMs, (unsigned)vsEraseMs, updTooBig.c_str(),
                                             JB(!HAS_WALL), wall.kind, wall.cols, wall.rows, wall.first, wall.snake, wall.turn, (unsigned)WALL_MAX_LEDS, JB(fineOn()), (unsigned)finePushUs, rdStat.z, rdStat.got, (unsigned)rdStat.loadMs, (unsigned)rdStat.waitMs, (unsigned)rdStat.gapMs); }
  { size_t n = strlen(buf);                       // buddies: the version of buddy files it takes (bud_pack.h); buddy: the one it has, "" = the golden one
    if (n > 1 && buf[n - 1] == '}') snprintf(buf + n - 1, N - n + 1, ",\"buddies\":%u,\"buddy\":\"%s\",\"buddyCrc\":%u}", BP_VERSION, bpMem ? jsonEsc(bpHead->id).c_str() : "", bpMem ? (unsigned)bpHead->crc : 0); }
  { size_t n = strlen(buf);                       // looks: it has the big clocks (xlive.ino) on these panels; nobuddy: the buddy is turned off (settings nobud)
    if (n > 1 && buf[n - 1] == '}') snprintf(buf + n - 1, N - n + 1, ",\"gate\":[%u,%u,%u],\"scenes\":%s,\"looks\":%s,\"early\":%s,\"signed\":%s,\"nobuddy\":%s,\"stocksMs\":[%u,%u],\"drawMs\":[%u,%u]}", gateNo, gateFull, quickStarts, JB(HAS_SCENES && !smOn()), JB(hlOn()), JB(updEarly), JB(PJ_KEY_N), JB(noBuddy), stkSteps ? (unsigned)(stkMs / stkSteps) : 0, stkWorst, drawn.n ? (unsigned)(drawn.ms / drawn.n) : 0, (unsigned)drawn.worst); }
  { size_t n = strlen(buf);                       // the daily check-in (checkin.ino): with the id or without, and the last answer (0 = none yet)
    if (n > 1 && buf[n - 1] == '}') snprintf(buf + n - 1, N - n + 1, ",\"checkin\":%s,\"checkinCode\":%d,\"https\":[[%u,%u],[%u,%u],[%u,%u],[%u,%u]],\"live\":{\"ok\":%u,\"failed\":%u,\"noRoom\":%u,\"code\":%d,\"n\":%u,\"at\":%u}}", JB(checkIn), checkinCode,
                                             (unsigned)wxLow[0][0], (unsigned)wxLow[0][1], (unsigned)wxLow[1][0], (unsigned)wxLow[1][1], (unsigned)wxLow[2][0], (unsigned)wxLow[2][1],
                                             (unsigned)wxLow[3][0], (unsigned)wxLow[3][1], (unsigned)live.oks, (unsigned)live.bad, (unsigned)live.noRoom, live.code, (unsigned)live.q.size(), (unsigned)live.time); }
  { size_t n = strlen(buf);                       // the panel's refresh stopped and was started again (panelWatch); webMs: how long answering the phone held up the show, last and longest
    if (n > 1 && buf[n - 1] == '}') snprintf(buf + n - 1, N - n + 1, ",\"panelStops\":%u,\"panelStop\":\"%s\",\"webMs\":[%u,%u],\"net\":{\"silent\":%u,\"rejoins\":%u,\"selfFails\":%u,\"why\":[%u,%u]},\"skipped\":%u}", (unsigned)panelStops, panelStopInfo, (unsigned)webMsLast, (unsigned)webMsMax,
                                             netSilent, netRejoins, selfFails, netWhy, (unsigned)rtcNetWhy, itemsSkipped()); }
#if HAS_CLOCK_CHIP
  { size_t n = strlen(buf); char c[64];           // the clock chip (clockchip.ino)
    clockChipJson(c, sizeof(c));
    if (n > 1 && buf[n - 1] == '}') snprintf(buf + n - 1, N - n + 1, ",\"clock\":%s}", c); }
#endif
#ifdef SPIRAM_DMA_BUFFER
  { size_t n = strlen(buf);                       // the last load test (POST /api/panel-load)
    if (panelLoadKB && n > 1 && buf[n - 1] == '}') snprintf(buf + n - 1, N - n + 1, ",\"panelLoad\":{\"on\":%s,\"kb\":%u}}", JB(panelLoadOn), (unsigned)panelLoadKB); }
#endif
#if HAS_SD
  { size_t n = strlen(buf);                       // putAppend: long videos stream to the SD card in pieces; putResume: an upload the WiFi cut off goes on where it stopped
    if (n > 1 && buf[n - 1] == '}') snprintf(buf + n - 1, N - n + 1, ",\"putAppend\":true,\"putResume\":true,\"sd\":\"%s\",\"sdMB\":%u,\"sdUsedMB\":%u,\"vtotal\":%u,\"vused\":%u}",
                                             sdWhy, (unsigned)(sdOk ? SD_MMC.totalBytes() >> 20 : 0), (unsigned)stoSdMB,
                                             (unsigned)vsTotalBytes(), (unsigned)vsUsedBytes());
    n = strlen(buf);                              // vid: the last video played (H.264 test numbers)
    if (vidStats.fmt && n > 1 && buf[n - 1] == '}') snprintf(buf + n - 1, N - n + 1, ",\"vid\":{\"name\":\"%s\",\"fmt\":\"%s\",\"bytes\":%u,\"frames\":%u,\"ms\":%u,\"late\":%u,"
      "\"decAvgUs\":%u,\"decMaxUs\":%u,\"cpuPm\":%u,\"decInt\":%u,\"decPs\":%u,\"errs\":%u,\"noPic\":%u,\"cpuMHz\":%u,\"heapInt\":%u,\"heapPs\":%u}}", jsonEsc(vidStats.name).c_str(), vidStats.fmt, (unsigned)vidStats.bytes,
      (unsigned)vidStats.frames, (unsigned)vidStats.ms, (unsigned)vidStats.late, (unsigned)vidStats.decAvgUs, (unsigned)vidStats.decMaxUs, (unsigned)vidStats.cpuPm,
      (unsigned)vidStats.decInt, (unsigned)vidStats.decPs, (unsigned)vidStats.errs, (unsigned)vidStats.noPic, (unsigned)getCpuFrequencyMhz(),
      (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM)); }
#endif
  web->send_P(200, "application/json", buf);       // (send would copy it once more)
  free(buf);
}

// "Replace everything": stop playing, then wipe all pictures. While a GIF is still open the phone is
// told to retry in a moment (the player closes it within one frame).
// ?keep=name:size,name:size keeps those pictures (the app names them by their content), and the answer lists
// the ones kept, so the phone sends only new pictures. Older cards ignore keep and the phone sends everything.
static void handleClear() {
  if (!touch()) return;
  holdPlayback = true;
  if (playing) { web->send(503, "text/plain", "busy"); return; }
  if (LittleFS.exists("/show.txt")) LittleFS.rename("/show.txt", "/show.old");   // first of all: it comes back if the new show never does (showRestore)
  std::vector<String> names;
  String keep = String(",") + web->arg("keep") + ",", kept;
  File dir = LittleFS.open("/gifs");
  if (dir && dir.isDirectory()) for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
    String n = f.name();
    if (keep.indexOf(String(",") + n + ":" + String((unsigned)f.size()) + ",") >= 0) { kept += kept.length() ? ",\"" : "\""; kept += n; kept += '"'; }
    else names.push_back(String("/gifs/") + n);
  }
  dir.close();
  for (auto &n : names) { LittleFS.remove(n); hangBeat(); }
#if HAS_VSTORE
  if (vsReady()) {                                   // same rule for the raw video store
    for (int i = vsN - 1; i >= 0; i--) {
      String n = vsDir[i].name;
      if (keep.indexOf(String(",") + n + ":" + String((unsigned)vsDir[i].size) + ",") >= 0) { kept += kept.length() ? ",\"" : "\""; kept += n; kept += '"'; }
      else { vsRemoveAt(i); names.push_back(String()); }
    }
    vsSaveDir();
  }
#endif
  if (sdOk) {                                        // same rule for the videos on the SD card
    std::vector<String> sdNames;
    File sd = SD_FS.open("/gifs");
    if (sd && sd.isDirectory()) for (File f = sd.openNextFile(); f; f = sd.openNextFile()) {
      String n = f.name();
      if (keep.indexOf(String(",") + n + ":" + String((unsigned)f.size()) + ",") >= 0) { kept += kept.length() ? ",\"" : "\""; kept += n; kept += '"'; }
      else sdNames.push_back(String("/gifs/") + n);
    }
    sd.close();
    for (auto &n : sdNames) { SD_FS.remove(n); hangBeat(); }
    names.insert(names.end(), sdNames.begin(), sdNames.end());
  }
  LittleFS.mkdir("/gifs");
  stoChanged();
  playlist.clear();
  playOrder.clear();
  upCount = 0;
  Serial.printf("Cleared %u pictures, %u KB used\n", (unsigned)names.size(), (unsigned)(LittleFS.usedBytes() / 1024));
  if (wallSmall()) smNote("RECEIVING", SM_GREEN, "PICTURES", SM_GREEN, "", 0, true);
  else { panel->clearScreen(); text(28, "Receiving pictures", C(78, 224, 138)); }
  if (doubleBuffered) panel->flipDMABuffer();
  sendJson("{\"ok\":true,\"kept\":[" + kept + "]}");
}

static String upPath;                              // file being received (removed again if it fails)
static bool upOnSd = false;
static uint32_t upTotal = 0, upDrawn = 0, upT0 = 0, upWrite = 0;   // size announced by the page (?size=), last bar redraw, start, ms spent writing flash
static char upTitle[24];
// Thin progress bar + percent under "Receiving #n" (redrawn at most 4 times a second).
// Never wiped and redrawn: wiping strobed on the Waveshare (panel memory in PSRAM, which a video upload keeps busy, so
// the wiped strip reached the LEDs before the redraw). Instead every pixel goes straight from its old value to the new
// one: the percent is drawn with a black text background over the old number (it only grows within one file), and the
// bar only grows. Plain panel drawing, no canvas, so it never touches the player's buffers.
static void upTitleScreen() {
  if (wallSmall()) { smNote("RECEIVING", SM_GREEN, strchr(upTitle, '#') ? strchr(upTitle, '#') : "", SM_WHITE, "", 0, false); if (upTotal) smBar(0); return; }
  panel->clearScreen();
  text(upTotal ? 22 : 28, upTitle, C(78, 224, 138));
  if (upTotal) panel->drawRect(13, 48, 102, 6, C(90, 90, 90));
  if (doubleBuffered) panel->flipDMABuffer();
}
static void savedScreen() {
  if (wallSmall()) smNote("SAVED", SM_GREEN, "", 0, "", 0, false);
  else { panel->clearScreen(); text(28, "Saved", C(78, 224, 138)); }
  if (doubleBuffered) panel->flipDMABuffer();
}
static void upProgress(uint32_t got) {
  if (!upTotal || millis() - upDrawn < 250) return;
  upDrawn = millis();
  if (got >= upTotal) return;                              // never draw the final 100%: the next screen replaces this one at once
  int pc = constrain((int)(got * 100ULL / upTotal), 0, 99);   // always inside the frame
  if (wallSmall()) { smBar(pc); return; }
  char b[8]; snprintf(b, sizeof(b), "%d%% ", pc);          // trailing space: opaque blank after the number
  dmaWriteBackBegin();                                      // PSRAM panel: one flush at the end
  panel->setTextColor(C(255, 255, 255), 0); panel->setCursor(1, 36); panel->print(b);
  panel->setTextColor(C(255, 255, 255));                    // back to transparent text for other screens
  // Never fillRect with width 0: library 3.1.0's fillRectDMA then wraps around and paints the whole row,
  // x 0..127 (the "long green bar" big files showed at 0%). Width 1 or more is drawn correctly.
  if (pc > 0) panel->fillRect(14, 49, pc, 4, C(78, 224, 138));
  dmaWriteBackEnd();
  if (doubleBuffered) panel->flipDMABuffer();               // (not used: both boards are single buffered)
}
static void handleUploadData() {
  hangBeat();
  lastActivity = millis();
  HTTPUpload &up = web->upload();
  if (up.status == UPLOAD_FILE_START) {
    upError = ""; holdIdleMs = HOLD_IDLE_MS;
    if (!fromOwnPage()) { upError = "refused"; return; }
    if (!holdPlayback || playing) { upError = "not ready"; return; }
    snprintf(upTitle, sizeof(upTitle), "Receiving #%d", ++upCount);   // first: wipe the last file's bar before the slow flash work below
    upTotal = web->hasArg("size") ? (uint32_t)web->arg("size").toInt() : 0; upDrawn = 0; upT0 = millis(); upWrite = 0;
    upTitleScreen();
    String name = up.filename;
    name.replace("/", ""); name.replace("\\", "");
    String low = name; low.toLowerCase();
    if (!low.endsWith(".gif") && !low.endsWith(".pjm") && !low.endsWith(".pjv") && !low.endsWith(".map")) name += ".gif";   // .map = radar map
    upFree = LittleFS.totalBytes() - LittleFS.usedBytes();
    upPath = "/gifs/" + name;
    upOnSd = false;
    if (sdOk && low.endsWith(".pjv")) { upOnSd = true; { uint64_t u = sdUsedByUs(), f = sdTotal > u ? sdTotal - u : 0; upFree = f > 0xFFFFFFF0ULL ? 0xFFFFFFF0UL : (uint32_t)f; } }   // videos go to the SD card
    upFile = upOnSd ? SD_FS.open(upPath, "w") : LittleFS.open(upPath, "w");
    if (!upFile) upError = "can't create file";
  } else if (up.status == UPLOAD_FILE_WRITE && upFile) {
    if (up.totalSize + up.currentSize + 16384 > upFree) { upError = "screen is full"; upFile.close(); }
    else { uint32_t w0 = millis(); size_t wr = upFile.write(up.buf, up.currentSize); upWrite += millis() - w0;
      if (wr != up.currentSize) { upError = "write failed"; upFile.close(); } else upProgress(up.totalSize + up.currentSize); }
  } else if (up.status == UPLOAD_FILE_END || up.status == UPLOAD_FILE_ABORTED) {
    if (upFile) upFile.close();
    if (up.status == UPLOAD_FILE_ABORTED) upError = "upload interrupted";
    if (!upError.length() && upTotal) {            // done: replace the bar at once, so no old bar waits on screen for the next file
      savedScreen();
    }
    if (upError.length()) holdIdleMs = 10000;     // page gave up: go back to the show soon instead of staying on "Receiving"
    if (upError.length() && upPath.length()) { if (upOnSd) SD_FS.remove(upPath); else LittleFS.remove(upPath); }   // no half pictures left taking up space
    upPath = "";
    stoChanged();
    uint32_t ms = millis() - upT0;
    lastUpBytes = up.totalSize; lastUpMs = ms; lastUpWriteMs = upWrite;
    Serial.printf("Upload %s -> %s: %u bytes in %u ms (%u KB/s, %u ms of it writing) %s\n", up.filename.c_str(), upOnSd ? "SD" : "flash", (unsigned)up.totalSize, (unsigned)ms,
                  (unsigned)(up.totalSize / (ms ? ms : 1)), (unsigned)upWrite, upError.c_str());
  }
}
static void handleUploadDone() {
  if (!touch()) return;
  if (upError.length()) web->send(500, "text/plain", upError);
  else sendJson("{\"ok\":true}");
}

#if HAS_FAST_UPLOAD
// Fast upload (HAS_FAST_UPLOAD): POST /api/put?name=..&size=.. with the file as the plain body (no multipart). The stock
// multipart parser hands out 1436-byte pieces and stalls 2 ms whenever the socket runs dry; this reads 16 KB at a
// time (-DHTTP_RAW_BUFLEN) and a second task on the other core writes to flash while the next piece arrives.
#if HAS_PSRAM
#define PUT_BUFS 6
#else
#define PUT_BUFS 3                                  // no PSRAM: a few pieces of internal RAM
#endif
#define PUT_BUFLEN HTTP_RAW_BUFLEN
struct PutChunk { uint8_t idx; uint16_t len; };
static uint8_t *putBuf[PUT_BUFS];
static QueueHandle_t putFree = nullptr, putFull = nullptr;
static SemaphoreHandle_t putDone = nullptr;
static volatile bool putWriterFailed = false;
static volatile uint32_t putWriteMs = 0;
static bool putActive = false, putOnVs = false, putAppend = false, putResume = false;
static void putWriterTask(void *) {
  PutChunk c;
  for (;;) {
    xQueueReceive(putFull, &c, portMAX_DELAY);
    if (c.len == 0) break;                           // end marker
    if (!putWriterFailed) {
      uint32_t w0 = millis();
      bool okw = putOnVs ? vsWrite(putBuf[c.idx], c.len) : upFile.write(putBuf[c.idx], c.len) == c.len;
      if (!okw) putWriterFailed = true;
      putWriteMs = putWriteMs + (millis() - w0);
    }
    xQueueSend(putFree, &c.idx, portMAX_DELAY);
  }
  xSemaphoreGive(putDone);
  vTaskDelete(nullptr);
}
static void putStop() {                              // flush what is queued, stop the writer, free the buffers
  if (!putActive) return;
  PutChunk end = {0, 0};
  xQueueSend(putFull, &end, portMAX_DELAY);
  xSemaphoreTake(putDone, portMAX_DELAY);
  for (int i = 0; i < PUT_BUFS; i++) { free(putBuf[i]); putBuf[i] = nullptr; }
  vQueueDelete(putFree); vQueueDelete(putFull); vSemaphoreDelete(putDone);
  putFree = putFull = nullptr; putDone = nullptr;
  putActive = false;
}
static void handlePutData() {
  hangBeat();
  lastActivity = millis();
  HTTPRaw &raw = web->raw();
  if (raw.status == RAW_START) {
    upError = ""; putActive = false; putOnVs = false; putAppend = false; upPath = ""; vsEraseMs = 0;
    if (!fromOwnPage()) { upError = "refused"; return; }
    if (!holdPlayback || playing) { upError = "not ready"; return; }
    String name = web->header("X-Name");               // headers, not ?name=: the web server reads the URL arguments only after the body
    name.replace("/", ""); name.replace("\\", "");
    String low = name; low.toLowerCase();
    if (!low.endsWith(".gif") && !low.endsWith(".pjm") && !low.endsWith(".pjv") && !low.endsWith(".map")) name += ".gif";
    low = name; low.toLowerCase();
    upTotal = (uint32_t)web->header("X-Size").toInt();
    upPath = "/gifs/" + name;
    upOnSd = false; putOnVs = false;
    bool isVid = low.endsWith(".pjv");                 // videos: SD card first (when one is in), else the raw flash video store
    putAppend = web->header("X-Append") == "1";       // a long video sent while the page still reads it: add to the end (SD only)
    putResume = isVid && sdOk && web->header("X-Resume") == "1";   // cut off? Keep what came: the page asks how much that is (/api/file?max=1) and appends the rest
    if (putAppend && !(isVid && sdOk)) { upError = "append needs the SD card"; upPath = ""; return; }
    if (isVid && !sdOk && vsReady() && upTotal) {
      if (!vsOpenWrite(name, upTotal)) { upError = "screen is full"; upPath = ""; return; }
      putOnVs = true; upFree = 0xFFFFFFFFu;
    }
    else {
      upFree = LittleFS.totalBytes() - LittleFS.usedBytes();
      if (sdOk && low.endsWith(".pjv")) { upOnSd = true; { uint64_t u = sdUsedByUs(), f = sdTotal > u ? sdTotal - u : 0; upFree = f > 0xFFFFFFF0ULL ? 0xFFFFFFF0UL : (uint32_t)f; } }
      upFile = upOnSd ? SD_FS.open(upPath, putAppend ? FILE_APPEND : FILE_WRITE) : LittleFS.open(upPath, "w");
      if (!upFile) { upError = "can't create file"; return; }
    }
    for (int i = 0; i < PUT_BUFS; i++) { putBuf[i] = (uint8_t *)ps_malloc(PUT_BUFLEN); if (!putBuf[i]) putBuf[i] = (uint8_t *)malloc(PUT_BUFLEN); }
    for (int i = 0; i < PUT_BUFS; i++) if (!putBuf[i]) { upError = "out of memory"; for (int j = 0; j < PUT_BUFS; j++) { free(putBuf[j]); putBuf[j] = nullptr; } if (putOnVs) vsClose(false); else upFile.close(); return; }
    putFree = xQueueCreate(PUT_BUFS, sizeof(uint8_t));
    putFull = xQueueCreate(PUT_BUFS + 1, sizeof(PutChunk));
    putDone = xSemaphoreCreateBinary();
    putWriterFailed = false; putWriteMs = 0;
    if (putFree && putFull && putDone) for (uint8_t i = 0; i < PUT_BUFS; i++) xQueueSend(putFree, &i, 0);
    putActive = putFree && putFull && putDone && xTaskCreatePinnedToCore(putWriterTask, "putwr", 4096, nullptr, 2, nullptr, 0) == pdPASS;
    if (!putActive) {                                // without the writer the upload would wait for it forever
      for (int j = 0; j < PUT_BUFS; j++) { free(putBuf[j]); putBuf[j] = nullptr; }
      if (putFree) vQueueDelete(putFree); if (putFull) vQueueDelete(putFull); if (putDone) vSemaphoreDelete(putDone);
      putFree = putFull = nullptr; putDone = nullptr;
      upError = "out of memory"; if (putOnVs) vsClose(false); else upFile.close();
      return;
    }
    if (!putAppend) snprintf(upTitle, sizeof(upTitle), "Receiving #%d", ++upCount);   // the pieces of one long video keep its title
    upDrawn = 0; upT0 = millis(); upWrite = 0;
    upTitleScreen();
  } else if (raw.status == RAW_WRITE) {
    if (!putActive || upError.length()) return;
    if (putWriterFailed) { upError = "write failed"; return; }
    if (raw.totalSize + HTTP_RAW_BUFLEN > upFree) { upError = "screen is full"; return; }
    PutChunk c; uint8_t idx;
    xQueueReceive(putFree, &idx, portMAX_DELAY);
    memcpy(putBuf[idx], raw.buf, raw.currentSize);
    c.idx = idx; c.len = raw.currentSize;
    xQueueSend(putFull, &c, portMAX_DELAY);
    upProgress(raw.totalSize);
  } else if (raw.status == RAW_END || raw.status == RAW_ABORTED) {
    putStop();
    if (putWriterFailed && !upError.length()) upError = "write failed";
    const bool cutOff = raw.status == RAW_ABORTED && putResume && upOnSd && !upError.length();
    if (raw.status == RAW_ABORTED) upError = "upload interrupted";
    if (putOnVs) { if (vsWPos != upTotal) upError = upError.length() ? upError : "size mismatch"; vsClose(!upError.length()); putOnVs = false; }
    else {
      if (upFile) upFile.close();
      if (upError.length() && upPath.length() && !cutOff) { if (upOnSd) SD_FS.remove(upPath); else LittleFS.remove(upPath); }
    }
    if (!upError.length() && upTotal) savedScreen();
    if (upError.length()) holdIdleMs = cutOff ? 60000 : 10000;   // cut off: time for the phone's WiFi to come back
    upPath = "";
    stoChanged();
    uint32_t ms = millis() - upT0;
    lastUpBytes = raw.totalSize; lastUpMs = ms; lastUpWriteMs = putWriteMs;
    Serial.printf("Fast upload -> %s: %u bytes in %u ms (%u KB/s, %u ms of it writing, %u erasing) %s\n", upOnSd ? "SD" : "flash", (unsigned)raw.totalSize, (unsigned)ms,
                  (unsigned)(raw.totalSize / (ms ? ms : 1)), (unsigned)putWriteMs, (unsigned)vsEraseMs, upError.c_str());
  }
}
#endif

static void handlePlay() {
  if (!touch()) return;
  if (LittleFS.exists("/show.old")) LittleFS.remove("/show.old");   // the new show is complete
  itemsForgive();
  holdPlayback = false;
  // The app clears first, so nothing plays now. Without that (its clear was too long ago, so the old show came back) a video on
  // a WF2 has the memory, and a long show would be cut short: the loop reads it as soon as the video has stopped.
  if (playing) showNew = true; else showStart();
  panel->clearScreen();
  if (doubleBuffered) panel->flipDMABuffer();
  stoCount();                                      // now, before the show moves: the app asks right after this
  sendJson("{\"ok\":true}");
}

// The show list (see show.ino), sent as plain text after the pictures.
static void handleShowGet() {
  if (!touch()) return;
  File f = LittleFS.open("/show.txt", "r");
  if (!f) {                                        // older content: every picture, automatic timing
    String s;
    for (auto &it : playlist) if (it.type == 'p') s += "pic\t0\t" + it.file.substring(6) + "\n";
    web->send(200, "text/plain", s);
    return;
  }
  web->streamFile(f, "text/plain");
  f.close();
}
// One stored picture, so the page can load the current show back for editing. The phone reads every picture it has no copy
// of as the app opens. Sending them in one go stopped the screen for seconds, so a file goes out in small pieces while
// the show waits for its next frame (filePump, from waitMs and loop). Until it is through, other requests wait their turn, as before.
static struct { NetworkClient to; File f; int vs = -1; uint32_t pos = 0, total = 0, at = 0, ran = 0; uint8_t *buf = nullptr; size_t have = 0, sent = 0; } fileOut;
static const size_t FILE_PIECE = HAS_PSRAM ? 4096 : 1436;
bool fileBusy() { return fileOut.buf; }
void fileEnd() {
  if (!fileOut.buf) return;
  free(fileOut.buf); fileOut.buf = nullptr;
  if (fileOut.f) fileOut.f.close();
  fileOut.to.stop();                               // the phone knows the length: a file cut short is an error there, and it asks again
}
// Sends what the WiFi takes until `end` (millis). A show that is behind and has no time left still gives it
// a few pieces every 40 ms, so the phone is never left waiting.
void filePump(uint32_t end) {
  if (!fileOut.buf) return;
  const uint32_t now = millis();
  int must = now - fileOut.ran >= 40 ? 4 : 0;
  if ((int32_t)(end - now) > 20) end = now + 20;     // the button and the panel watch want a turn too
  while (must-- > 0 || (int32_t)(end - millis()) >= 4) {
    if (fileOut.sent == fileOut.have) {              // the next piece
      const size_t want = std::min<size_t>(FILE_PIECE, fileOut.total - fileOut.pos);
      const size_t got = !want ? 0 : fileOut.vs >= 0 ? vsRead(fileOut.vs, fileOut.pos, fileOut.buf, want) : fileOut.f.read(fileOut.buf, want);
      if (!got) { fileEnd(); return; }               // all sent (or it can't be read)
      fileOut.pos += got; fileOut.have = got; fileOut.sent = 0;
    }
    const int n = send(fileOut.to.fd(), fileOut.buf + fileOut.sent, fileOut.have - fileOut.sent, MSG_DONTWAIT);
    if (n > 0) { fileOut.sent += n; fileOut.at = fileOut.ran = millis(); continue; }
    if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != ENOMEM && errno != ENOBUFS) { fileEnd(); return; }   // the phone is gone
    if (millis() - fileOut.at > 10000) { Serial.println("  the phone stopped reading"); fileEnd(); }
    return;                                          // the WiFi has enough for now
  }
}
static void handleFileGet() {
  if (!touch()) return;
  String n = web->arg("name");
  if (n.indexOf('/') >= 0 || n.indexOf('\\') >= 0 || n.isEmpty()) { web->send(400, "text/plain", "bad name"); return; }
  const uint32_t maxB = HAS_PSRAM && web->hasArg("max") ? (uint32_t)web->arg("max").toInt() : 0;   // max=: only the start of a long video (the page needs its header + still)
  const int vi = vsReady() ? vsFind(n) : -1;         // a video in the raw store
  File f;
  if (vi < 0) {
    f = LittleFS.open("/gifs/" + n, "r");
    if (!f && sdOk) f = SD_FS.open("/gifs/" + n, "r");
    if (!f) { web->send(404, "text/plain", "not found"); return; }
  }
  const uint32_t full = vi >= 0 ? vsSizeAt(vi) : f.size(), total = maxB && full > maxB ? maxB : full;
  uint8_t *buf = (uint8_t *)(HAS_PSRAM ? ps_malloc(FILE_PIECE) : malloc(FILE_PIECE));
  if (!buf) { if (f) f.close(); web->send(500, "text/plain", "out of memory"); return; }
  if (total < full) web->sendHeader("X-Full-Size", String(full));
  web->setContentLength(total);
  web->send(200, "application/octet-stream", "");
  fileOut.to = web->client();                        // (the web server lets go of it, this keeps it open)
  fileOut.f = f; fileOut.vs = vi; fileOut.pos = 0; fileOut.total = total; fileOut.have = fileOut.sent = 0;
  fileOut.at = fileOut.ran = millis();
  fileOut.buf = buf;
}
// Birthdays & dates (/dates.txt, screens.ino): kept apart from the show, so Send and Clear leave it alone.
static void handleDatesGet() {
  if (!touch()) return;
  File f = LittleFS.open("/dates.txt", "r");
  if (!f) { web->send(200, "text/plain", ""); return; }
  web->streamFile(f, "text/plain");
  f.close();
}
// Saves the text the page sent, whole or not at all: it goes to a second file first, which then takes the old one's place.
// A full card, a power cut or too little memory to hold the text (the web server then hands over an empty one) keeps the
// old list.
static void saveText(const char *path, size_t most) {
  const String &body = web->arg("plain");
  if (body.length() > most) { web->send(400, "text/plain", "list too long"); return; }
  if (web->clientContentLength() > 0 && body.length() != (size_t)web->clientContentLength()) { web->send(500, "text/plain", "not all of it arrived"); return; }
  const String part = String(path) + ".new";
  File f = LittleFS.open(part, "w");
  bool ok = f && f.print(body) == body.length();
  if (f) f.close();
  if (ok) { f = LittleFS.open(part, "r"); ok = f && f.size() == body.length(); if (f) f.close(); }   // a full card only shows once it is closed
  stoChanged();
  if (!ok || !LittleFS.rename(part, path)) { LittleFS.remove(part); web->send(500, "text/plain", "write failed"); return; }
  sendJson("{\"ok\":true}");
}
static void handleDatesPost() {
  if (!touch()) return;
  saveText("/dates.txt", 24000);
}
static void handleShowPost() {
  if (!touch()) return;
  saveText("/show.txt", 16000);
}

// Another buddy (bud_pack.h): the app sends its file, 20 to 30 KB, as a form post; a form field own=1 without a file =
// back to the golden one (as ?own=1 it never arrives: a post with no form is taken as raw data here). Kept apart from the show, so Send and Clear leave it alone. The show goes on while it comes in: it goes to
// a second file first, and only a whole, unharmed one takes the old one's place.
static File budFile;
static String budError = "no file";
static void handleBuddyData() {
  hangBeat();
  HTTPUpload &up = web->upload();
  if (up.status == UPLOAD_FILE_START) {
    budError = "";
    if (!fromOwnPage()) { budError = "refused"; return; }
    if (LittleFS.totalBytes() - LittleFS.usedBytes() < std::min<size_t>(web->clientContentLength(), BP_MOST) + 16384) { budError = "screen is full"; return; }
    budFile = LittleFS.open(BP_NEW, "w");
    if (!budFile) budError = "can't create file";
  } else if (up.status == UPLOAD_FILE_WRITE && budFile) {
    if (up.totalSize + up.currentSize > BP_MOST) { budError = "file too big"; budFile.close(); }
    else if (budFile.write(up.buf, up.currentSize) != up.currentSize) { budError = "write failed"; budFile.close(); }
  } else if (up.status == UPLOAD_FILE_END || up.status == UPLOAD_FILE_ABORTED) {
    if (budFile) budFile.close();
    if (up.status == UPLOAD_FILE_ABORTED) { budError = "no file"; LittleFS.remove(BP_NEW); }
  }
}
static void handleBuddyDone() {
  if (!touch()) return;
  String err = budError; budError = "no file";
  stoChanged();
  auto back = []() { noBuddy = false; prefs.putBool("nobud", false); };   // picking one also turns the buddy on again
  cuFree();                                      // (xlook.ino)
  if (web->hasArg("own")) { back(); bpFree(); LittleFS.remove(BP_FILE); sendJson("{\"ok\":true,\"buddy\":\"\"}"); return; }
  if (!err.length()) for (uint32_t t = millis(); wxSecure() && millis() - t < 15000; delay(20)) hangBeat();   // the alerts' HTTPS needs the memory: a second or two
  if (!err.length() && !bpLoad(BP_NEW, false)) err = bpNoMem ? "the screen is short of memory, try again in a minute" : "this buddy doesn't fit this screen's software";
  if (!err.length()) {
    bpFree();
    if (!LittleFS.rename(BP_NEW, BP_FILE)) err = "write failed";
    if (!bpLoad(BP_FILE, true) && !err.length()) err = "out of memory, try again";
  }
  if (err.length()) { if (err != "no file") LittleFS.remove(BP_NEW); web->send(500, "text/plain", err); return; }
  back();
  sendJson(String("{\"ok\":true,\"buddy\":\"") + jsonEsc(bpHead->id) + "\"}");
}

// Time zone (POSIX TZ string from the page) and night mode hours.
static void handleSettings() {
  if (!touch()) return;
  if (web->arg("tz") == "auto") {                // back to the zone from the card's location (old pages saved the phone's)
    prefs.remove("tz"); tzAuto = true;
    if (geoTz.length()) { tzString = geoTz; timeBegin(); }
  } else if (web->hasArg("tz") && web->arg("tz").length() < 60) { tzString = web->arg("tz"); tzAuto = false; prefs.putString("tz", tzString); timeBegin(); }
  if (web->hasArg("nf")) { nightFrom = constrain((int)web->arg("nf").toInt(), -1, 23); prefs.putChar("nfrom", nightFrom); }
  if (web->hasArg("nt")) { nightTo = constrain((int)web->arg("nt").toInt(), -1, 23); prefs.putChar("nto", nightTo); }
  if (web->hasArg("theme")) { themeIx = constrain((int)web->arg("theme").toInt(), 0, THEME_N - 1); prefs.putUChar("theme", themeIx); }
  if (web->hasArg("wx") && web->arg("wx").length() < 90) {   // the page remembers the last weather town here
    wxHome = web->arg("wx"); wxHome.replace("\t", " "); prefs.putString("wxhome", wxHome);
  }
  if (web->hasArg("nobud")) { noBuddy = web->arg("nobud") != "0"; prefs.putBool("nobud", noBuddy); }
  if (web->hasArg("ck")) { checkIn = web->arg("ck") != "0"; prefs.putBool("ckin", checkIn); checkinAgain(); }
#if HAS_WEB_UPDATES
  if (web->hasArg("early")) { updEarly = web->arg("early") != "0"; prefs.putBool("early", updEarly); }
  if (web->hasArg("au")) { autoUpdate = web->arg("au") != "0"; prefs.putBool("aupd", autoUpdate); }
#endif
  if (web->hasArg("hwmin")) { hwMin = constrain((int)web->arg("hwmin").toInt(), 1, 64); prefs.putUChar("hwmin", hwMin); }
  if (web->hasArg("nl")) { nightLevel = constrain((int)web->arg("nl").toInt(), 0, 25); if (nightLevel && nightLevel < 10) nightLevel = 10; prefs.putUChar("nlevel", nightLevel); }
  forceNightCheck();
  applyBrightness();                               // night level may have changed while it's night
  sendJson("{\"ok\":true}");
}

// Panels (wall.h): kind=0|1, cols=, rows=, first=0|1, snake=0..6, turn=0|1. Saved, then the card restarts with it.
static void handleWall() {
  if (!touch()) return;
  WallCfg c;
  c.kind = web->arg("kind").toInt(); c.cols = web->arg("cols").toInt(); c.rows = web->arg("rows").toInt();
  c.first = web->arg("first").toInt(); c.snake = web->arg("snake").toInt(); c.turn = web->arg("turn").toInt();
  if (!wallValid(c)) { web->send(400, "text/plain", "this card can't drive those panels"); return; }
  wallSave(c);
  sendJson("{\"ok\":true}");
  restartRequested = true;
}

// Color tune (tune.ino). GET: the table and what the test screen shows. POST (all optional, the screen comes up
// for 10 minutes): level=0..4 (-1 = the normal level), pattern=1..5 (0 = stop), color=rrggbb, r=&g=&b= (percent,
// for the level being tuned), pick=<row 0-4><col 0-6> (move the level to that grid patch), hwmin=, reset=1 (this
// level back to the default), resetall=1, save=1 (keep the table and hwmin).
static String calJson() {
  String s = "{\"levels\":[";
  for (int i = 0; i < CAL_N; i++) s += String(i ? "," : "") + String(CAL_LEVEL[i], 1);
  s += "],\"gain\":[";
  for (int i = 0; i < CAL_N; i++) s += String(i ? "," : "") + "[" + calGain[i][0] + "," + calGain[i][1] + "," + calGain[i][2] + "]";
  char tail[160];
  uint8_t saved[CAL_N][3];
  bool same = prefs.getBytesLength("cal") == sizeof(saved) ? (prefs.getBytes("cal", saved, sizeof(saved)), !memcmp(saved, calGain, sizeof(saved)))
                                                           : !memcmp(CAL_DEFAULT, calGain, sizeof(saved));
  snprintf(tail, sizeof(tail), "],\"hwMin\":%u,\"level\":%d,\"pattern\":%u,\"color\":\"%06x\",\"on\":%s,\"now\":%.1f,\"saved\":%s}",
           hwMin, tuneLevel, tuneUntil ? tunePat : 0, (unsigned)tuneCol, tuneUntil ? "true" : "false", panelLevel(), same ? "true" : "false");
  return s + tail;
}
static void handleCalGet() { sendJson(calJson()); }
static void handleCalPost() {
  if (!touch()) return;
  if (web->hasArg("resetall")) memcpy(calGain, CAL_DEFAULT, sizeof(calGain));
  if (web->hasArg("hwmin")) hwMin = constrain((int)web->arg("hwmin").toInt(), 1, 64);
  if (web->hasArg("level")) tuneLevel = constrain((int)web->arg("level").toInt(), -1, CAL_N - 1);
  if (web->hasArg("color")) tuneCol = strtoul(web->arg("color").c_str(), nullptr, 16) & 0xFFFFFF;
  int8_t L = tuneLevel;
  if (L >= 0) {
    uint8_t *g = calGain[L];
    if (web->hasArg("reset")) memcpy(g, CAL_DEFAULT[L], 3);
    const char *k[3] = {"r", "g", "b"};
    for (int c = 0; c < 3; c++) if (web->hasArg(k[c])) g[c] = constrain((int)web->arg(k[c]).toInt(), 20, 200);
    if (web->hasArg("pick")) {
      int p = web->arg("pick").toInt(), row = constrain(p / 10, 0, 4), col = constrain(p % 10, 0, 6);
      g[0] = constrain((int)lroundf(g[0] * TUNE_RED[col]), 20, 200);
      g[2] = constrain((int)lroundf(g[2] * TUNE_BLUE[row]), 20, 200);
    }
  }
  if (web->hasArg("save")) { prefs.putBytes("cal", calGain, sizeof(calGain)); prefs.putUChar("hwmin", hwMin); }
  int pat = web->hasArg("pattern") ? web->arg("pattern").toInt() : -1;
  if (pat == 0 || web->hasArg("stop")) tuneStop();
  else {
    if (pat > 0) tunePat = constrain(pat, 1, 5);
    if (pat > 0 || tuneUntil) { tuneUntil = (millis() + 10UL * 60 * 1000) | 1; tuneDirty = true; }
    applyBrightness();
  }
  sendJson(calJson());
}

static void handleBrightness() {
  if (!touch()) return;
  brightnessPct = constrain((int)web->arg("v").toInt(), 10, 100);
  prefs.putUChar("bright", brightnessPct);
  applyBrightness();
  sendJson("{\"ok\":true}");
}

// Firmware update: written to the other app slot; the bootloader switches to it on restart.
#define UPD_TOO_BIG "too big to install over WiFi; reinstall over USB"   // the app shows its own words + installer link
static SignedFile upSig;
static void handleUpdateData() {
  hangBeat();
  lastActivity = millis();
  HTTPUpload &up = web->upload();
  if (up.status == UPLOAD_FILE_START) {
    upError = "";
    if (!fromOwnPage()) { upError = "refused"; return; }
#if UPDATE_NAMED
    // The website has a build for each board: this one only takes a file named for it.
    if (up.filename.indexOf(BOARD_NAME) < 0) { upError = "this is a " BOARD_NAME " screen; that update is for a different board"; return; }
#endif
    holdPlayback = true;
    upSig.begin();
    markAppValid();                                // before the new one is in: from then on this would confirm that one, unseen
    Serial.printf("Firmware update: %s (%u bytes sent, slot %u)\n", up.filename.c_str(), (unsigned)web->clientContentLength(), (unsigned)ESP.getFreeSketchSpace());
    // The request is the file plus a few hundred bytes of form fields: more than 1 KB over the slot can't fit.
    if (web->clientContentLength() > 0 && (uint32_t)web->clientContentLength() > ESP.getFreeSketchSpace() + 1024) upError = UPD_TOO_BIG;
    else if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) upError = Update.errorString();
  } else if (up.status == UPLOAD_FILE_WRITE && !upError.length()) {
    upSig.add(up.buf, up.currentSize);
    if (Update.write(up.buf, up.currentSize) != up.currentSize) {
      upError = Update.getError() == UPDATE_ERROR_SPACE ? String(UPD_TOO_BIG) : Update.errorString(); Update.abort();
    }
  } else if (up.status == UPLOAD_FILE_END) {
    if (!upError.length()) if (const char *why = upSig.check(BOARD_NAME, nullptr)) { upError = why; Update.abort(); }   // before it can start
    if (!upError.length() && !Update.end(true)) upError = Update.errorString();
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (Update.isRunning()) Update.abort();
    upError = "upload interrupted";
  }
}
static void handleUpdateDone() {
  if (!touch()) return;
  if (upError == UPD_TOO_BIG) { showTooBig(); web->send(500, "text/plain", upError); return; }
  if (upError.length()) { holdPlayback = false; web->send(500, "text/plain", upError); return; }
  sendJson("{\"ok\":true}");
  restartRequested = true;
}

// POST /api/restart (?quiet=1: like the 4 am restart, no intro or address screen; for testing it)
static void handleRestart() {
  if (!touch()) return;
  if (web->arg("quiet") == "1") quietArm(BOOT_NIGHTLY);
  sendJson("{\"ok\":true}");
  restartRequested = true;
}

#if HAS_SENSORS
// GET /api/sensors (IMU + sound state), POST /api/sensors?chime=1|0, POST /api/sound-test: sensors.ino
static void handleSensors() {
  if (!touch()) return;
  if (web->hasArg("chime")) sensorsSetChime(web->arg("chime") == "1");
  if (web->hasArg("tap")) sensorsSetTap(web->arg("tap").toFloat());
  if (web->hasArg("top")) sensorsSetTop(web->arg("top").toFloat());
  if (web->arg("flip") == "1") sensorsFlip();      // swap left / right taps (testing, not saved)
  char b[700]; sensorsJson(b, sizeof(b)); sendJson(b);
}
static void handleSoundTest() {
  if (!touch()) return;
  soundChime();
  sendJson(soundOk ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"no sound hardware\"}");
}
#endif

static void handleForgetWifi() {
  if (!touch()) return;
  prefs.remove("ssid"); prefs.remove("pass");
  sendJson("{\"ok\":true}");
  restartRequested = true;
}

// Browser tab icon (same as docs/favicon.svg). Chrome asks every site for /favicon.ico; a 404 = the gray globe.
static const char FAVICON_SVG[] PROGMEM = "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 32 32'><rect x='1' y='2' width='30' height='28' rx='5' fill='#0d0d14' stroke='#c8202f' stroke-width='2.5'/><path fill='#ffbe3c' d='M4 7.25h3.5v3.5h-3.5zM7.5 7.25h3.5v3.5h-3.5zM11 7.25h3.5v3.5h-3.5zM4 10.75h3.5v3.5h-3.5zM11 10.75h3.5v3.5h-3.5zM4 14.25h3.5v3.5h-3.5zM7.5 14.25h3.5v3.5h-3.5zM11 14.25h3.5v3.5h-3.5zM4 17.75h3.5v3.5h-3.5zM4 21.25h3.5v3.5h-3.5z'/><path fill='#4cc3ff' d='M17.5 7.25h3.5v3.5h-3.5zM21 7.25h3.5v3.5h-3.5zM24.5 7.25h3.5v3.5h-3.5zM24.5 10.75h3.5v3.5h-3.5zM24.5 14.25h3.5v3.5h-3.5zM17.5 17.75h3.5v3.5h-3.5zM24.5 17.75h3.5v3.5h-3.5zM21 21.25h3.5v3.5h-3.5z'/></svg>";
static void handleFavicon() { web->sendHeader("Cache-Control", "max-age=604800"); web->send_P(200, "image/svg+xml", FAVICON_SVG); }
static void handleSite() {                       // GET: what the starter page and /repair need; POST ?own=address ("" = the usual one)
  if (!touch()) return;
  if (web->method() == HTTP_POST) {
    const String u = web->arg("own");
    if (u.length() && !siteOk(u)) { web->send(400, "text/plain", "That is not a website address the screen can use. It looks like https://name.example/"); return; }
    strlcpy(siteOwn, u.c_str(), sizeof(siteOwn)); siteFirst();
    if (u.length()) prefs.putString("site", u); else prefs.remove("site");
  }
  const char *s[3]; const int n = siteList(s);
  String j = "{\"sites\":[";
  for (int i = 0; i < n; i++) { if (i) j += ','; j += '"'; j += s[i]; j += '"'; }
  sendJson(j + "],\"own\":\"" + siteOwn + "\",\"usual\":\"" PJ_SITE "\",\"copy\":" + JB(appCopyHas()) + "}");
}
static void handleShell() { if (!touch()) return; sendAppRules(); web->sendHeader("Cache-Control", "no-store"); web->send_P(200, "text/html", SHELL_HTML); }

static void startHomeWeb() {
  web = new WebServer(80);
  web->on("/", HTTP_GET, handleShell);
#if HAS_LOCAL_APP
  web->on("/local", HTTP_GET, handleIndex);              // built-in copy of the app (no internet)
#else
  web->on("/local", HTTP_GET, [] {                       // the copy in the picture storage (sites.ino); none yet: the front page
    if (!touch()) return;
    File f = appCopyHas() ? LittleFS.open(APP_GZ) : File();
    if (!f) { web->sendHeader("Location", "/"); web->send(302, "text/plain", ""); return; }
    sendAppRules(); web->sendHeader("Cache-Control", "no-store"); web->streamFile(f, "text/html"); });   // (.gz: it says so itself)
#endif
  web->on("/repair", HTTP_GET, []() { if (!touch()) return; web->send_P(200, "text/html", REPAIR_PAGE); });
  web->on("/api/site", handleSite);
  web->on("/favicon.ico", HTTP_GET, handleFavicon);
  web->on("/api/ping", HTTP_GET, [] { web->send(200, "text/plain", "ok"); });   // selfWatch (netwatch.ino); no touch(): this is no visit
  web->on("/api/info", HTTP_GET, handleInfo);
  web->on("/api/restart", HTTP_POST, handleRestart);
  web->on("/api/clear", HTTP_POST, handleClear);
  web->on("/api/upload", HTTP_POST, handleUploadDone, handleUploadData);
#if HAS_FAST_UPLOAD
  web->on("/api/put", HTTP_POST, handleUploadDone, handlePutData);   // fast raw-body upload (see handlePutData)
#endif
  web->on("/api/play", HTTP_POST, handlePlay);
  web->on("/api/brightness", HTTP_POST, handleBrightness);
  web->on("/buddy", HTTP_GET, []() { if (!touch()) return; web->send_P(200, "text/html", BUDDY_PAGE); });   // buttons for the walking buddy's effects
  web->on("/api/hang-test", HTTP_POST, []() {       // test of the freeze guard: the loop hangs, the card restarts within 2:10
    if (!touch()) return;
    sendJson("{\"ok\":true}"); web->client().stop();
    Serial.println("Freeze test: the loop stops here");
    for (;;) delay(1000);
  });
  web->on("/api/panel-stop", HTTP_POST, []() { if (!touch()) return; panelStopTest(); sendJson("{\"ok\":true}"); });   // test of panelWatch (panel.ino)
#ifdef SPIRAM_DMA_BUFFER
  web->on("/api/panel-load", HTTP_POST, []() {      // keeps PSRAM busy: does the refresh hold? (panel.ino)
    if (!touch()) return;
    bool ok = panelLoad(web->arg("what")[0], web->hasArg("sec") ? web->arg("sec").toInt() : 20, web->hasArg("prio") ? web->arg("prio").toInt() : PANEL_DMA_PRIO);
    sendJson(ok ? "{\"ok\":true}" : "{\"ok\":false}");
  });
#endif
  web->on("/api/buddy", HTTP_POST, []() { if (!touch()) return; budTest(web->arg("k").toInt()); sendJson("{\"ok\":true}"); });   // weather buddy test
  web->on("/api/buddy-art", HTTP_POST, handleBuddyDone, handleBuddyData);   // another buddy (bud_pack.h)
  web->on("/api/update", HTTP_POST, handleUpdateDone, handleUpdateData);
#if HAS_WEB_UPDATES
  web->on("/api/update-site", HTTP_POST, []() { if (!touch()) return; updateNow = true; sendJson("{\"ok\":true}"); });   // card fetches it itself
#else
  web->on("/api/update-site", HTTP_POST, []() { if (!touch()) return; web->send(400, "application/json", "{\"ok\":false,\"error\":\"no website updates for this board yet\"}"); });
#endif
#if HAS_SENSORS
  web->on("/api/sensors", HTTP_GET, handleSensors);
  web->on("/api/sensors", HTTP_POST, handleSensors);
  web->on("/api/sound-test", HTTP_POST, handleSoundTest);
#endif
  web->on("/api/forget-wifi", HTTP_POST, handleForgetWifi);
  web->on("/api/show", HTTP_GET, handleShowGet);
  web->on("/api/show", HTTP_POST, handleShowPost);
  web->on("/api/dates", HTTP_GET, handleDatesGet);
  web->on("/api/dates", HTTP_POST, handleDatesPost);
  web->on("/api/settings", HTTP_POST, handleSettings);
  web->on("/api/wall", HTTP_POST, handleWall);
  web->on("/api/cal", HTTP_GET, handleCalGet);
  web->on("/api/cal", HTTP_POST, handleCalPost);
  web->on("/api/file", HTTP_GET, handleFileGet);
  web->onNotFound([]() { web->send(404, "text/plain", "not found"); });
  static const char *HDRS[] = {"Origin", "X-Name", "X-Size", "X-Append", "X-Resume"};
  web->collectHeaders(HDRS, 5);                           // for fromOwnPage()
  web->begin();
  MDNS.begin(hostName.c_str());
  MDNS.addService("http", "tcp", 80);
  webStarted = true;
  timeBegin();
}
