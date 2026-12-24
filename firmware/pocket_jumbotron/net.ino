// Networking.
//  * Home WiFi (normal): the card joins the user's WiFi and serves the full page (web/index.html) at its
//    IP address while GIFs keep playing. Short-press S1 shows the address on the panel.
//  * WiFi setup hotspot (hold S1 2 s): the card makes its own network with a sign-in pop-up page
//    (web/wifi.html) where the user picks their home WiFi. Saving restarts the card onto that WiFi.
// Why not upload pictures over the hotspot: Android only lets its limited sign-in window use a WiFi
// without internet (no photo picker there), and Chrome can't reach the card at all. See plan notes.
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <esp_image_format.h>
#include <lwip/sockets.h>
#include <qrcode.h>
#include "web_index.h"

static const uint32_t PORTAL_IDLE_MS = 10UL * 60 * 1000;   // hotspot gives up after 10 min idle
static const uint32_t NET_BOOTING = 180000;                // after a power cut the router needs a few minutes too
static const uint32_t HOLD_IDLE_MS = 2UL * 60 * 1000;      // resume playing if a phone stops mid-upload

struct PjWeb : WebServer {
  using WebServer::WebServer;
  // From inside a raw handler: the rest of this request belongs to the caller, the server neither reads nor answers it.
  NetworkClient take() { NetworkClient c = _currentClient; _currentClient = NetworkClient(); _clientContentLength = 0; return c; }
};
static PjWeb *web = nullptr;
static DNSServer dns;
static Preferences prefs;
void checkinSave() { prefs.putUShort("ckday", checkinDay); }   // checkin.ino
static String apSsid, apPass, hostName, staSsid, staPass;
static String scanJson = "[]";
static uint32_t lastActivity = 0, staBeganAt = 0;
static bool webStarted = false, restartRequested = false, staFailShown = false;
static File upFile;
static String upError;
static int upCount = 0;
static uint32_t webMsLast = 0, webMsMax = 0;             // how long answering the phone held up the show (/api/info webMs)
static uint32_t lastUpBytes = 0, lastUpMs = 0, lastUpWriteMs = 0;   // timing of the last upload (shown by /api/info)
static size_t upFree = 0;  // free space measured once per file (usedBytes() walks the whole FS: slow)

// ---------- Settings (NVS) ----------
void settingsLoad() {
  prefs.begin("pj", false);
  brightnessPct = prefs.getUChar("bright", 50);      // a new card starts at 50%
  staSsid = prefs.getString("ssid", "");
  staPass = prefs.getString("pass", "");
  apPass = prefs.getString("appass", "");
  tzString = prefs.getString("tz", "");
  tzAuto = tzString.isEmpty();
  geoTz = prefs.getString("tzgeo", "");            // the zone the last location lookup found (online.ino)
  geoLoad(prefs.getString("geo", ""));            // and the town (online.ino)
  if (tzAuto) tzString = geoTz.length() ? geoTz : String("UTC0");
  if (prefs.isKey("fc")) prefs.remove("fc");   // old family code (0.9.5 and older), no longer used
  nightFrom = prefs.getChar("nfrom", -1);
  nightTo = prefs.getChar("nto", -1);
  nightLevel = prefs.getUChar("nlevel", 0);
  memcpy(calGain, CAL_DEFAULT, sizeof(calGain));
  if (prefs.getBytesLength("cal") == sizeof(calGain)) prefs.getBytes("cal", calGain, sizeof(calGain));
  else if (prefs.getBytesLength("cal") == sizeof(calGain) + 3) {   // old table with a night 5% level first: drop it
    uint8_t old[CAL_N + 1][3];
    prefs.getBytes("cal", old, sizeof(old));
    memcpy(calGain, old[1], sizeof(calGain));
    prefs.putBytes("cal", calGain, sizeof(calGain));
  }
  hwMin = prefs.getUChar("hwmin", 12);
  if (nightLevel > 25) nightLevel = 25;            // night levels are 10 and 25 (old 50 -> 25, old 5 -> 10)
  else if (nightLevel && nightLevel < 10) nightLevel = 10;
  autoUpdate = prefs.getBool("aupd", true);
#if !HAS_WEB_UPDATES
  autoUpdate = false;                              // no website builds for this board yet
#endif
  // New cards start in ice blue. A card from before that change (it has a hotspot password already) that never picked
  // a color keeps the soft gold it has been showing.
  if (!prefs.isKey("theme")) prefs.putUChar("theme", apPass.length() ? 2 : 3);
  themeIx = prefs.getUChar("theme", 3);
  noBuddy = prefs.getBool("nobud", false);
  checkIn = prefs.getBool("ckin", true);
  checkinDay = prefs.getUShort("ckday", 999);
  wxHome = prefs.getString("wxhome", "");
  // This card's own hotspot password: two easy 4-letter words (8 letters = the WPA2 minimum). The hotspot is up only
  // for the minute or two of WiFi setup. Cards from before 1.1.9 had 8 digits: those get words too.
  if (apPass.length() != 8 || isdigit((unsigned char)apPass[0])) {
    static const char *const WORDS[] = {"bird", "fish", "frog", "bear", "duck", "goat", "lion", "wolf", "deer", "moon",
      "star", "rain", "snow", "wind", "tree", "leaf", "rose", "lake", "hill", "sand", "cake", "milk", "corn", "plum",
      "pear", "lime", "soup", "rice", "boat", "ship", "kite", "drum", "bell", "book", "lamp", "door", "home", "ring",
      "sock", "shoe", "coat", "blue", "pink", "gold", "jump", "sing", "play", "warm", "cozy", "glow"};
    static const int N = sizeof(WORDS) / sizeof(WORDS[0]);
    String a, b;
    a = WORDS[esp_random() % N];
    do b = WORDS[esp_random() % N]; while (b == a);
    apPass = a + b;
    prefs.putString("appass", apPass);
  }
  uint64_t mac = ESP.getEfuseMac();                // bytes in order, lowest byte first
  char id[8];
  snprintf(id, sizeof(id), "%02X%02X", (unsigned)((mac >> 32) & 0xff), (unsigned)((mac >> 40) & 0xff));
  apSsid = String("Pocket Jumbo ") + id;              // not "PocketJumbo-": phones remembered that name with the old 8-digit password
  hostName = String("pocketjumbo-") + id;
  hostName.toLowerCase();
}
// The color balance at panel level E: the table blended in log steps (each level is about double the one before).
void calAt(float E, float out[3]) {
  int i = 0;
  while (i < CAL_N - 2 && E > CAL_LEVEL[i + 1]) i++;
  float f = E <= CAL_LEVEL[i] ? 0 : E >= CAL_LEVEL[i + 1] ? 1
          : (log2f(E) - log2f(CAL_LEVEL[i])) / (log2f(CAL_LEVEL[i + 1]) - log2f(CAL_LEVEL[i]));
  for (int c = 0; c < 3; c++) out[c] = (calGain[i][c] + (calGain[i + 1][c] - calGain[i][c]) * f) / 100.0f;
}
float panelLevel() {                               // the panel level (of 255) wanted right now
  if (tuneUntil && tuneLevel >= 0) return CAL_LEVEL[tuneLevel];
  return (float)MAX_BRIGHTNESS * brightnessPct * (nightNow ? nightLevel : 100) / 10000.0f;
}
// The library's CIE 1931 curve (lumConvTab_8bit) without its rounding: panel level x 256 for an input 0..255.
static uint16_t cieLin(float v) {
  float L = std::min(255.0f, v) / 255.0f * 100.0f;
  float Y = L <= 8 ? L / 902.3f : powf((L + 16) / 116.0f, 3);
  return (uint16_t)std::min(65280.0f, Y * 255.0f * 256.0f + 0.5f);
}
void applyBrightness() {
  float E = panelLevel();
  // The panel dims by shortening each row's on-time; at a few steps out of 255 the rows no longer match and
  // text shows bands. So the panel never goes under hwMin; dimmer than that is done by darkening the colors.
  bool dark = ((nightNow && !nightLevel) || motionAsleep) && !(tuneUntil && tuneLevel >= 0);   // night = Off, or laid down
  uint8_t hw = dark ? 0 : (uint8_t)(E + 0.5f);
  float soft = 1;
  if (!dark && E < hwMin) { hw = hwMin; soft = E / hwMin; if (soft < 0.02f) soft = 0.02f; }
  panel->setBrightness8(hw);
  // The LEDs don't keep their balance at short on-times, so each color is scaled by the tuned table.
  float k[3];
  calAt(E, k);
  static float last[4] = {-1, -1, -1, -1};
  if (soft != last[0] || k[0] != last[1] || k[1] != last[2] || k[2] != last[3]) {
    last[0] = soft; last[1] = k[0]; last[2] = k[1]; last[3] = k[2];
    for (int i = 0; i < 256; i++) {
      float g = powf(i / 255.0f, GAMMA) * 255.0f * soft;
      gammaLut[i] = (uint8_t)(g + 0.5f);
      gammaLutR[i] = (uint8_t)std::min(255.0f, g * k[0] + 0.5f);
      gammaLutG[i] = (uint8_t)std::min(255.0f, g * k[1] + 0.5f);
      gammaLutB[i] = (uint8_t)std::min(255.0f, g * k[2] + 0.5f);
      linR[i] = cieLin(g * k[0]); linG[i] = cieLin(g * k[1]); linB[i] = cieLin(g * k[2]);
    }
    shownValid = false;                            // redraw everything with the new colors
  }
}

// A freshly installed update must confirm itself, or the next reboot goes back to the previous version
// (see rollback.cpp). We confirm once the show has run for a minute (loop), or when the card restarts on purpose before that
// (setup). A crash, a freeze or a power cut in the first minute = back to the previous version, which tries again at night
// (updateService, three times at most).
void markAppValid() {
  const esp_partition_t *running = esp_ota_get_running_partition();
  esp_ota_img_states_t state;
  if (esp_ota_get_state_partition(running, &state) == ESP_OK && state == ESP_OTA_IMG_PENDING_VERIFY) {
    esp_ota_mark_app_valid_cancel_rollback();
    Serial.println("New firmware confirmed (rollback cancelled)");
  }
}

// ---------- Panel screens ----------

// Address screen: a white QR code of HTTP://<ip> on the left; at the right the app's logo, why to scan it (to add or
// change pictures) and the address on one line for typing.
// The panel is in fast scan while it's up (fewer color bits, much higher refresh), which is what lets phone cameras
// read it (0.8.4). Everything here is drawn with drawPixelRGB888 in the colors below: see FAST_GOLD.
// The URL is upper case so the QR encoder uses alphanumeric mode: version 1 (21 modules) with a full 4-module
// quiet zone. The screen switches every 2.5 s between a big code (2 LEDs per module, 58 px), which phones read
// from about 4 to 7 ft, and a small one (1 LED per module, 29 px) for about 1.5 to 4 ft (QR probe, 2026-11-21).
// Brightness made no difference to the distance, so it's not at full: half for the big code, a quarter for the small.
// The small code is a different link: https://...github.io/.../go#<ip>, our website's go page, which opens the card.
// The Pixel camera app ignores plain http links but offers https ones, and the go page also tells Android users
// to allow Chrome's "Nearby devices" question. That URL is byte mode, version 4 (33 modules, 41 px with the quiet
// zone), so it only fits as the small code; it sits centered in the big code's 58 px column so the text stays put.

// The app's colors in fast scan (2-bit). The library looks each value up in its CIE table (lumConvTab_8bit) and
// at 2-bit the panel shows only the low 2 bits of the result, so only these inputs give a known level:
// 0 = off, 5 = 1/3, 14 = 2/3, 255 = full (565 colors went wrong for this reason). Gold = the app's #ffbe3c,
// sky = its #5ac8ff, red = the logo's rim.
#define FAST_GOLD  255, 14, 0
#define FAST_SKY   0, 14, 255
#define FAST_RED   14, 0, 0
#define FAST_WHITE 255, 255, 255
#define FAST_GREEN 0, 255, 5
#define FAST_PINK  255, 5, 5
static void pfill(int x, int y, int w, int h, uint8_t r, uint8_t g, uint8_t b) {
  for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) panel->drawPixelRGB888(i, j, r, g, b);
}
static int qrSize = 0, qrRight = 0;            // the big code's size (the text column goes to the right of it); the drawn code's right edge
static bool qrSmall = false, addrHasQr = false;
static uint32_t qrFlipAt = 0;
static int qrTop = -1;                         // the code's top row, or -1 = centered
static int qrBox = 0;                          // width of the column the code is centered in, or 0 = its own big size
static void qrDraw(const uint8_t *q) {        // q is an esp_qrcode_handle_t
  int n = esp_qrcode_get_size(q), qz = 4, big = (n + 2 * qz) * 2 <= 64 ? 2 : 1, px = qrSmall ? 1 : big;
  int bigSz = qrBox ? qrBox : (n + 2 * qz) * big, sz = (n + 2 * qz) * px, x0 = 2 + (bigSz - sz) / 2, y0 = qrTop >= 0 ? qrTop : (64 - sz) / 2;
  qrSize = bigSz;
  qrRight = x0 + sz;
  pfill(x0, y0, sz, sz, 255, 255, 255);
  for (int y = 0; y < n; y++)
    for (int x = 0; x < n; x++)
      if (esp_qrcode_get_module(q, x, y)) pfill(x0 + (qz + x) * px, y0 + (qz + y) * px, px, px, 0, 0, 0);
}
static bool drawQr(const String &s) {
  esp_qrcode_config_t cfg = {qrDraw, 5, ESP_QRCODE_ECC_LOW};
  return esp_qrcode_generate(&cfg, s.c_str()) == ESP_OK;
}
// 4x7 digits (and '.') so a whole IP address fits on one line in 60 px.
static int digits47(const String &s, int x, int y, uint8_t r, uint8_t g, uint8_t b, bool draw) {
  static const uint8_t D[10][7] = {{6,9,9,9,9,9,6},{2,6,2,2,2,2,7},{6,9,1,2,4,8,15},{14,1,1,6,1,1,14},{2,6,10,10,15,2,2},
                                   {15,8,14,1,1,9,6},{6,8,8,14,9,9,6},{15,1,2,2,4,4,4},{6,9,9,6,9,9,6},{6,9,9,7,1,1,6}};
  for (unsigned k = 0; k < s.length(); k++) {
    char c = s[k];
    if (c == '.') { if (draw) panel->drawPixelRGB888(x, y + 6, r, g, b); x += 2; continue; }
    if (c < '0' || c > '9') continue;
    if (draw) for (int j = 0; j < 7; j++) for (int i = 0; i < 4; i++) if (D[c - '0'][j] >> (3 - i) & 1) panel->drawPixelRGB888(x + i, y + j, r, g, b);
    x += 5;
  }
  return x;
}
// Our Jumbo font straight to the panel.
static int pjPanel(const String &s, uint8_t font, int x, int base, uint8_t r, uint8_t g, uint8_t b, bool draw) {
  setFont(font);
  for (unsigned k = 0; k < s.length(); k++) {
    const PJGlyph &gl = pjGlyph(s[k]);
    const uint8_t *bits = pjf->bits + gl.off;
    if (draw) for (int i = 0, n = gl.w * gl.h; i < n; i++)
      if (bits[i >> 3] << (i & 7) & 128) panel->drawPixelRGB888(x + gl.dx + i % gl.w, base + gl.dy + i / gl.w, r, g, b);
    x += gl.adv;
  }
  return x - pjf->gap;
}
static int pjWidth(const String &s, uint8_t font) { return pjPanel(s, font, 0, 0, 0, 0, 0, false); }
static void pjCenter(const String &s, uint8_t font, int cx, int base, uint8_t r, uint8_t g, uint8_t b) {
  pjPanel(s, font, cx - pjWidth(s, font) / 2, base, r, g, b, true);
}
// The app's icon (a gold P and a sky J in a red rounded frame), 18x14 LEDs.
static void logoIcon(int x, int y) {
  static const uint8_t P[5] = {7, 5, 7, 4, 4}, J[5] = {7, 1, 1, 5, 2};
  pfill(x + 1, y, 16, 1, FAST_RED); pfill(x + 1, y + 13, 16, 1, FAST_RED);
  pfill(x, y + 1, 1, 12, FAST_RED); pfill(x + 17, y + 1, 1, 12, FAST_RED);
  for (int r = 0; r < 5; r++)
    for (int c = 0; c < 3; c++) {
      if (P[r] >> (2 - c) & 1) pfill(x + 2 + c * 2, y + 2 + r * 2, 2, 2, FAST_GOLD);
      if (J[r] >> (2 - c) & 1) pfill(x + 10 + c * 2, y + 2 + r * 2, 2, 2, FAST_SKY);
    }
}
// "Pocket Jumbotron" on one line, as the app writes it (gold + sky), centered on cx.
static void brandLine(int cx, int base) {
  int w = pjWidth("Pocket", 8) + 4 + pjWidth("Jumbotron", 8);
  int x = pjPanel("Pocket", 8, cx - w / 2, base, FAST_GOLD, true) + 4;
  pjPanel("Jumbotron", 8, x, base, FAST_SKY, true);
}
// WiFi setup screen (hotspot on). Top left: a QR code that joins the hotspot (phone cameras offer to join the
// network, then the setup page pops up by itself). To its right, the app's logo and why to scan it (to connect to
// the home WiFi), like the address screen. Along the bottom: the name and password, for phones that can't scan. The
// password is two 4-letter words, see settingsLoad. The QR text has semicolons, so it is byte mode: version 3 (29
// modules), 1 LED per module (37 px with the quiet zone), read from up to about 4 ft. Drawn in fast scan like the
// address screen; leaving the hotspot always restarts the card. A status (Starting, Saved, Restarting) replaces
// the why; "" = the why.
static uint32_t portalStartedAt = 0;
static void showHotspotScreen(const char *status) {
  panelSetFast(true);
  if (wallSmall()) { smHotspot(status); return; }
  panel->clearScreen();
  panel->setBrightness8(96);
  qrSmall = false;
  qrTop = 1;
  bool qr = drawQr("WIFI:T:WPA;S:" + apSsid + ";P:" + apPass + ";;");
  qrTop = -1;
  int L = qr ? qrRight + 3 : 0, cx = L + (W - L) / 2;
  logoIcon(cx - 9, 1);
  if (*status) pjCenter(status, 9, cx, 32, FAST_GREEN);
  else {
    pjCenter(qr ? "Scan to set up" : "Join on your phone", 8, cx, 25, FAST_GOLD);
    pjCenter(qr ? "home WiFi" : "to set up WiFi", 8, cx, 36, FAST_WHITE);
  }
  pjCenter(apSsid, 8, W / 2, 51, FAST_WHITE);
  // The password's two words in two colors (typed together, no space).
  String p1 = apPass.substring(0, 4), p2 = apPass.substring(4);
  int lw = pjWidth("Password", 8) + 5;
  int x = W / 2 - (lw + pjWidth(apPass, 8)) / 2;
  x = pjPanel("Password", 8, x, 62, FAST_SKY, true) + 5;
  x = pjPanel(p1, 8, x, 62, FAST_WHITE, true) + pjf->gap;
  pjPanel(p2, 8, x, 62, FAST_GOLD, true);
  if (doubleBuffered) panel->flipDMABuffer();
}

// Shown at startup once WiFi connects, and on a short S1 press.
void showAddress(uint32_t ms) {
  qrSmall = false;
  drawAddress();
  qrFlipAt = millis();
  if (addrHasQr) Serial.printf("Address screen: %d-bit fast scan, big/small QR\n", fastBits);
  addrUntil = millis() + ms;
  if (!addrUntil) addrUntil = 1;
}
// While the address screen is up (loop): switch between the big and the small QR code.
void addressTick() {
  if (!addrHasQr || millis() - qrFlipAt < 2500) return;
  qrSmall = !qrSmall;
  qrFlipAt = millis();
  drawAddress();
}
static void drawAddress() {
  addrHasQr = false;
  panelSetFast(true);                         // fast scan for phone cameras and the colors above (back to full color after)
  if (wallSmall()) { smAddress(); return; }
  panel->clearScreen();
  panel->setTextSize(1);
  if (staSsid.isEmpty()) {
    panel->setBrightness8(128);
    logoIcon(55, 1);
    brandLine(W / 2, 26);
    pjCenter("Not on WiFi yet", 8, W / 2, 40, FAST_WHITE);
    pjCenter("Hold the button", 8, W / 2, 51, FAST_GOLD);
    pjCenter("for 2 seconds", 8, W / 2, 62, FAST_GOLD);
  } else if (WiFi.status() == WL_CONNECTED) {
    String ip = WiFi.localIP().toString();
    panel->setBrightness8(qrSmall ? 64 : 128);
    qrBox = 58;                               // the big code's column (version 1, 2 LEDs per module)
    addrHasQr = drawQr(qrSmall ? "https://hogfanboy.github.io/hd-wf2-christmas-card/go#" + ip : "HTTP://" + ip);
    if (!addrHasQr && qrSmall) addrHasQr = drawQr("HTTP://" + ip);    // just in case: the old small code
    qrBox = 0;
    if (!addrHasQr) qrSize = 0;
    int L = qrSize ? 2 + qrSize + 2 : 0, cx = L + (W - L) / 2;       // the right-hand column is x L..127
    logoIcon(cx - 9, 1);
    if (qrSize) {                             // why scan it, in plain words
      pjCenter("Scan to add", 8, cx, 25, FAST_GOLD);
      pjCenter("or change", 8, cx, 36, FAST_WHITE);
      pjCenter("pictures", 8, cx, 47, FAST_WHITE);
    } else {
      pjCenter("To add pictures", 8, cx, 30, FAST_GOLD);
      pjCenter("on your phone open", 8, cx, 43, FAST_WHITE);
    }
    int iw = digits47(ip, 0, 0, 0, 0, 0, false) - 1;
    digits47(ip, cx - iw / 2, 56, FAST_WHITE, true);
  } else {
    panel->setBrightness8(128);
    logoIcon(55, 1);
    pjCenter("Can't join WiFi", 8, W / 2, 28, FAST_PINK);
    pjCenter(staSsid, 8, W / 2, 39, FAST_WHITE);
    pjCenter("Hold the button", 8, W / 2, 51, FAST_GOLD);
    pjCenter("2 sec to fix it", 8, W / 2, 62, FAST_GOLD);
  }
  if (doubleBuffered) panel->flipDMABuffer();
}

// ---------- WiFi setup hotspot page + API ----------
static void handleWifiPage() { if (!touch()) return; sendPage(WEB_WIFI_GZ, WEB_WIFI_GZ_LEN); }
static void handleScan() { if (!touch()) return; sendJson(scanJson); }
static void handleSaveWifi() {
  if (!touch()) return;
  String ssid = web->arg("ssid"), pass = web->arg("pass");
  if (ssid.isEmpty()) { web->send(400, "text/plain", "pick a network"); return; }
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass);
  Serial.printf("Saved home WiFi: %s\n", ssid.c_str());
  sendJson("{\"ok\":true}");
  showHotspotScreen("Saved!");
  restartRequested = true;
}
// Captive portal: every unknown URL (including the phone's internet checks) goes to the setup page,
// so the phone pops it up by itself right after joining.
static void handleCaptive() {
  lastActivity = millis();
  web->sendHeader("Location", "http://192.168.4.1/", true);
  web->send(302, "text/plain", "");
}

static void buildScanJson() {
  int n = WiFi.scanNetworks(false, false);
  String js = "[";
  std::vector<String> seen;
  for (int i = 0; i < n && seen.size() < 25; i++) {      // results come sorted strongest first
    String s = WiFi.SSID(i);
    if (s.isEmpty() || std::find(seen.begin(), seen.end(), s) != seen.end()) continue;
    seen.push_back(s);
    s.replace("\\", "\\\\"); s.replace("\"", "\\\"");
    if (js.length() > 1) js += ",";
    js += "{\"ssid\":\"" + s + "\",\"rssi\":" + String(WiFi.RSSI(i)) + ",\"open\":" +
          (WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "true" : "false") + "}";
  }
  js += "]";
  WiFi.scanDelete();
  scanJson = js;
  Serial.printf("Scan: %d networks\n", (int)seen.size());
}

void portalStart() {
  playerFree();                                  // give the GIF player memory to WiFi
  showHotspotScreen("Starting...");
  fileEnd();
  if (web) { web->stop(); delete web; web = nullptr; webStarted = false; }
  WiFi.disconnect(true);
  WiFi.mode(WIFI_AP_STA);
  buildScanJson();
  WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
  WiFi.softAP(apSsid.c_str(), apPass.c_str());
  dns.start(53, "*", WiFi.softAPIP());
  web = new PjWeb(80);
  web->on("/", HTTP_GET, handleWifiPage);
  web->on("/api/scan", HTTP_GET, handleScan);
  web->on("/api/wifi", HTTP_POST, handleSaveWifi);
  web->on("/api/forget-wifi", HTTP_POST, handleForgetWifi);
  web->onNotFound(handleCaptive);
  web->begin();
  portalActive = true;
  portalStartedAt = millis();
  restartRequested = false;
  lastActivity = millis();
  showHotspotScreen("");
  Serial.printf("WiFi setup hotspot %s / %s, free heap %u\n", apSsid.c_str(), apPass.c_str(), (unsigned)ESP.getFreeHeap());
}

// Leaving the hotspot restarts the card: turning WiFi modes on/off repeatedly in one session is
// unreliable on this core, and a restart gives the player all its memory back cleanly.
void portalStop() {
  Serial.println("WiFi setup off: restarting");
  showHotspotScreen("Restarting...");
  if (web) web->stop();
  delay(300);
  ESP.restart();
}

// ---------- Start / service ----------
void netBegin() {
  if (staSsid.isEmpty()) {
    Serial.println("No home WiFi saved (hold S1 2 s to set up)");
    showAddress(15000);                          // tells a new owner to hold the button
    return;
  }
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(hostName.c_str());
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);                          // mains powered: modem sleep only slows uploads (WF2 card 2: 64 -> 88 KB/s)
  wifiJoin(staSsid, staPass);                    // netwatch.ino, which also keeps it going
  staBeganAt = millis();
  Serial.printf("Joining home WiFi %s ...\n", staSsid.c_str());
}

void netService() {
  improvPoll();                                    // WiFi details from the install page over USB
  if (portalActive) {
    if (millis() - portalStartedAt < 5000 && buttonAction == BTN_LONG) buttonAction = BTN_NONE;   // never cancel right away
    dns.processNextRequest();
    hangWeb = true; web->handleClient(); hangWeb = false;
    if (restartRequested) { delay(800); ESP.restart(); }
    smPortalTick();
    if (millis() - lastActivity > PORTAL_IDLE_MS) portalStop();
    return;
  }
  if (staSsid.isEmpty()) return;
  wifiWatch();
  if (!webStarted && WiFi.status() == WL_CONNECTED) {
    startHomeWeb();
    Serial.printf("Home WiFi ok: http://%s  (http://%s.local)  RSSI %d, free heap %u\n", WiFi.localIP().toString().c_str(),
                  hostName.c_str(), WiFi.RSSI(), (unsigned)ESP.getFreeHeap());
    if (!quietBoot) showAddress(10000);   // not after a quiet restart (4 am)
  }
  static uint32_t noRouter = 0;                    // the last time the home WiFi wasn't there at all
  if (WiFi.status() == WL_NO_SSID_AVAIL) noRouter = millis() | 1;
  // A wrong password shows after 30 s. No such WiFi: after a power cut the router takes a few minutes, so wait for it before
  // sending people to the button. Not after a quiet restart (4 am: bright, and nobody there to read it).
  if (!webStarted && !staFailShown && !quietBoot && millis() - staBeganAt > (noRouter && millis() - noRouter < 15000 ? NET_BOOTING : 30000)) {
    staFailShown = true;
    Serial.println("Home WiFi: can't connect (still retrying)");
    showAddress(10000);
  }
  if (webStarted) {
    putService();                                    // a file for the next show is coming in on the other core (web.ino)
    if (!fileBusy() && !putBusy()) {                 // a picture on its way to the phone goes first (filePump)
      const uint32_t t0 = millis();
      hangWeb = true; web->handleClient(); hangWeb = false;
      const uint32_t ms = millis() - t0;
      if (ms > 2 && !holdPlayback) { webMsLast = ms; webMsMax = std::max(webMsMax, ms); }
    }
    if (restartRequested) { delay(800); ESP.restart(); }
    if (holdPlayback && millis() - lastActivity > holdIdleMs) {   // phone went away mid-upload
      holdPlayback = false; breakItem = true; holdIdleMs = HOLD_IDLE_MS;
      showRestore();
      loadPlaylist();
      playIdx = 0;
    }
  }
}

// ---------- Improv WiFi over USB (the install page sends the home WiFi right after installing) ----------
// Improv Serial (improv-wifi.com): packets "IMPROV" ver type len data checksum on the USB serial port. Log lines
// on the same port are ignored by the page. On good WiFi details the card saves them, answers with its address
// and restarts into the home network (same as the hotspot setup page).
static uint8_t imBuf[200];
static uint8_t imLen = 0;
static void imSend(uint8_t type, const uint8_t *d, uint8_t n) {
  uint8_t h[9] = {'I', 'M', 'P', 'R', 'O', 'V', 1, type, n};
  uint8_t sum = 0;
  for (uint8_t b : h) sum += b;
  for (int i = 0; i < n; i++) sum += d[i];
  Serial.write(h, 9); Serial.write(d, n); Serial.write(sum); Serial.write('\n');
  Serial.flush();
}
static void imState(uint8_t s) { imSend(0x01, &s, 1); }
static void imError(uint8_t e) { imSend(0x02, &e, 1); }
static void imResult(uint8_t cmd, std::initializer_list<String> strs) {
  uint8_t d[200]; int n = 2;
  for (auto &s : strs) { int l = std::min<int>(s.length(), 60); if (n + 1 + l > (int)sizeof(d)) break; d[n++] = l; memcpy(d + n, s.c_str(), l); n += l; }
  d[0] = cmd; d[1] = n - 2;
  imSend(0x04, d, n);
}
static String myUrl() { return "http://" + WiFi.localIP().toString(); }
static void imCommand(const uint8_t *d, uint8_t n) {
  uint8_t cmd = d[0];
  if (cmd == 0x02) {                                         // current state
    if (WiFi.status() == WL_CONNECTED) { imState(0x04); imResult(0x02, {myUrl()}); } else imState(0x02);
  } else if (cmd == 0x03) {                                  // device info
    imResult(0x03, {"Pocket Jumbotron", FW_VERSION, "ESP32-S3", hostName});
  } else if (cmd == 0x04) {                                  // WiFi networks
    if (WiFi.getMode() == WIFI_OFF) WiFi.mode(WIFI_STA);    // a new card has no WiFi running yet
    int k = WiFi.scanNetworks(false, false);
    if (k < 0) {                                             // can't scan while retrying a saved network (moved house)
      WiFi.setAutoReconnect(false); WiFi.disconnect(); delay(300);
      k = WiFi.scanNetworks(false, false);
      WiFi.setAutoReconnect(true);
      if (!staSsid.isEmpty()) wifiJoin(staSsid, staPass);
    }
    std::vector<String> seen;
    for (int i = 0; i < k && seen.size() < 20; i++) {
      String s = WiFi.SSID(i);
      if (s.isEmpty() || std::find(seen.begin(), seen.end(), s) != seen.end()) continue;
      seen.push_back(s);
      imResult(0x04, {s, String(WiFi.RSSI(i)), WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "NO" : "YES"});
    }
    WiFi.scanDelete();
    imResult(0x04, {});
  } else if (cmd == 0x01 && n >= 3) {                        // WiFi settings: ssid, password
    uint8_t sl = d[2];
    if (!sl || 4 + sl > n || 4 + sl + d[3 + sl] > n) { imError(0x01); return; }
    String ssid((const char *)d + 3, sl);
    uint8_t pl = d[3 + sl];
    String pass((const char *)d + 4 + sl, pl);
    Serial.printf("Improv: joining %s ...\n", ssid.c_str());
    imState(0x03);
    playerFree();
    if (wallSmall()) smNote("JOINING WIFI", SM_SKY, ssid, SM_WHITE, "", 0, true);
    else {
      panel->fillScreen(0); panel->setFont(nullptr); panel->setTextSize(1);
      text(20, "Joining WiFi", C(90, 200, 255)); text(32, ssid.c_str(), C(255, 255, 255));
    }
    if (!portalActive) WiFi.mode(WIFI_STA);
    WiFi.setHostname(hostName.c_str());
    wifiJoin(ssid, pass);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) delay(100);
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("Improv: couldn't join");
      imError(0x03); imState(0x02);
      if (wallSmall()) smNote("WRONG", SM_PINK, "PASSWORD?", SM_PINK, "", 0, true);
      else text(44, "Wrong password?", C(255, 90, 110));
      delay(1500);
      WiFi.disconnect();                                     // back to how it was; the page lets them try again
      if (!staSsid.isEmpty()) wifiJoin(staSsid, staPass);
      panel->clearScreen();
      if (!portalActive && !playerAlloc()) ESP.restart();
      shownValid = false;
      if (!portalActive) buttonAction = BTN_NEXT;            // the picture that was playing lost its memory: end it
      return;
    }
    prefs.putString("ssid", ssid);
    prefs.putString("pass", pass);
    Serial.printf("Improv: joined, %s\n", myUrl().c_str());
    imState(0x04);
    imResult(0x01, {myUrl()});
    if (wallSmall()) smNote("ON WIFI", SM_GREEN, "", 0, "", 0, true);
    else text(44, myUrl().substring(7).c_str(), C(60, 220, 120));
    delay(1500);
    ESP.restart();
  } else imError(0x02);
}
void improvPoll() {
  while (Serial.available()) {
    uint8_t b = Serial.read();
    if (imLen < 6) {
      if (b == (uint8_t)"IMPROV"[imLen]) imBuf[imLen++] = b; else imLen = b == 'I' ? (imBuf[0] = b, 1) : 0;
      continue;
    }
    imBuf[imLen++] = b;
    if (imLen > 9 && imLen == 10 + imBuf[8]) {
      uint8_t sum = 0;
      for (int i = 0; i < imLen - 1; i++) sum += imBuf[i];
      uint8_t type = imBuf[7], n = imBuf[8];
      imLen = 0;
      if (sum != imBuf[9 + n]) { imError(0x01); continue; }
      if (type == 0x03 && n >= 2) imCommand(imBuf + 9, n);
    } else if (imLen >= sizeof(imBuf)) imLen = 0;
  }
}
