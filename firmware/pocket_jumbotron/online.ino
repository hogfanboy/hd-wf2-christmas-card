// Things the card looks up on the internet (weather is in weather.ino):
//  * Where it is, once per start (http://ip-api.com, free, no key): a time zone when the page never set one, and
//    the town for "weather here" items (lat "auto" in the show line). A fresh install works with no setup.
//  * Market quotes over HTTPS from the website (docs/feeds/, rebuilt hourly by CI with
//    tools/build-feeds.mjs, so the card only reads a small text file). The prices in between: quotes.ino.
// Both are fetched by the background task while other screens play (wxfetch.ino says when), so the picture never waits.
// Update checks still stop the screen (3 am, or the page's button): they free the player's memory for HTTPS themselves.
#include <WiFiClientSecure.h>
#include "site_ca.h"

// Which website: sites.ino.

// ---------- HTTPS GET from the website ----------
// loose: without checking the certificate, only for what is signed (updateCheck). Returns the HTTP code, < 0 = no connection.
static int siteAsk(const String &site, const String &path, String &body, size_t maxLen, bool loose) {   // the caller sees to the memory (~50 KB)
  body = "";
  uint32_t t0 = millis();
  unsigned before = ESP.getFreeHeap(), block = ESP.getMaxAllocHeap();
  int code = -1;
  {
    String hold;
    WiFiClientSecure tls;
    if (loose) tls.setInsecure(); else tls.setCACert(siteCa(site, hold));
    tls.setHandshakeTimeout(8);
    HTTPClient http;
    http.setConnectTimeout(5000);
    http.setTimeout(6000);
    if (gateOpen(site + path) >= 0 && http.begin(tls, site + path)) {
      code = http.GET();
      int len = http.getSize();
      if (code == 200 && len <= (int)maxLen) body = http.getString();
      if (body.length() > maxLen) body = "";
      http.end();
    }
  }
  Serial.printf("HTTPS %s: %d, %u bytes, %u ms, heap before %u (block %u)\n", path.c_str(), code, (unsigned)body.length(),
                (unsigned)(millis() - t0), before, block);
  return code;
}
static bool siteFetch(const String &path, String &body, size_t maxLen) {
  const int code = siteAsk(siteNow(), path, body, maxLen, false);
  if (code != 200) siteMissed();                 // the next request asks the next address (there may be only one)
  return code == 200 && body.length();
}

// The market quotes (~5 KB; only the lines of the show's own symbols are kept, ~150 B each). A failed refresh keeps the last good copy.
static struct { String body, want; uint32_t at = 0, failAt = 0; } market;   // want: the symbols it was kept for
static String marketWant;                        // the same for the download that is on its way (set before the task starts)
static String marketSyms() {                     // every symbol in the show: ",^GSPC,AAPL,"
  String s = ",";
  for (const ShowItem &it : playlist) if (it.type == 's') { s += it.extra; s += ','; }
  s.replace(" ", "");
  return s;
}
void marketAsked() { marketWant = marketSyms(); }
static String marketNew;                         // the task's answer, until the loop takes it over
const String &marketText() { return market.body; }
static String liveUrlNew;                        // where the website says the live prices are, "" = it says nothing
void marketGet() {                               // runs in the task
  if (!siteFetch("feeds/markets.txt", marketNew, 8000)) return;
  liveUrlNew = String();
  // Field 5 is the coarse line for firmware up to 1.6.0: not kept when there is a finer one (field 9), it would be 1 KB of memory.
  String kept = "\n";                            // (never empty: the show's symbols may all be unknown, that is no failure)
  for (int a = 0; a < (int)marketNew.length();) {
    int e = marketNew.indexOf('\n', a); if (e < 0) e = marketNew.length();
    const int tab = marketNew.indexOf('\t', a);
    if (tab == a + 5 && tab < e && marketNew.startsWith("@live", a)) liveUrlNew = marketNew.substring(tab + 1, e);   // quotes.ino
    if (tab < 0 || tab > e || marketWant.indexOf("," + marketNew.substring(a, tab) + ",") < 0) { a = e + 1; continue; }
    int f = 0, cut = 0, on = 0;
    for (int i = a; i < e; i++) if (marketNew[i] == '\t') { f++; if (f == 5) cut = i + 1; if (f == 6) on = i; }
    if (f >= 9) { kept += marketNew.substring(a, cut); kept += marketNew.substring(on, e); } else kept += marketNew.substring(a, e);
    kept += '\n'; a = e + 1;
  }
  marketNew = kept;
}
void marketTake() {
  if (marketNew.length()) { market.body = marketNew; market.want = marketWant; market.at = millis(); market.failAt = 0; liveFrom(liveUrlNew); }
  else market.failAt = millis() | 1;
  marketNew = String();
}
static bool marketHas() { return market.body.length() && market.want == marketSyms(); }   // false: none yet, or a new show with other symbols
bool marketDue() {                               // time to ask: after 20 minutes, 5 after a failure
  if (WiFi.status() != WL_CONNECTED || !timeValid()) return false;
  if (marketHas() && millis() - market.at < 20UL * 60 * 1000) return false;
  return !(market.failAt && millis() - market.failAt < 5UL * 60 * 1000);
}
bool marketGone() { return !market.body.length() && market.failAt; }   // asked, and nothing there
bool marketFresh() { return marketHas() && millis() - market.at < 40UL * 60 * 1000; }   // good enough to show right away
static String field(const String &line, int n) {           // n-th TAB field
  int a = 0;
  for (int i = 0; i < n; i++) { a = line.indexOf('\t', a); if (a < 0) return ""; a++; }
  int e = line.indexOf('\t', a);
  return line.substring(a, e < 0 ? line.length() : e);
}

// ---------- Where am I (time zone + weather town) ----------
String geoCity, geoCountry;
float geoLat = 0, geoLon = 0;
bool geoOk = false;
static bool geoAnswered = false;                 // looked up since the start (geoOk is also true for the town of last time)
static uint32_t geoTry = 0;
static uint8_t geoTries = 0;
static String jsonText(const String &s, const char *key) {   // "key":"value" -> value
  int i = s.indexOf(key);
  if (i < 0) return "";
  i += strlen(key);
  return s.substring(i, s.indexOf('"', i));
}
// IANA zone name -> POSIX TZ rule (the C library only understands POSIX). Others: the current UTC offset, fixed.
static String posixFor(const String &z, long offset) {
  static const char *const T[][2] = {
    {"America/Phoenix", "MST7"}, {"America/Boise", "MST7MDT,M3.2.0,M11.1.0"}, {"America/Indiana/Knox", "CST6CDT,M3.2.0,M11.1.0"},
    {"America/Indiana/Tell_City", "CST6CDT,M3.2.0,M11.1.0"}, {"America/New_York", "EST5EDT,M3.2.0,M11.1.0"},
    {"America/Detroit", "EST5EDT,M3.2.0,M11.1.0"}, {"America/Indiana", "EST5EDT,M3.2.0,M11.1.0"}, {"America/Kentucky", "EST5EDT,M3.2.0,M11.1.0"},
    {"America/Toronto", "EST5EDT,M3.2.0,M11.1.0"}, {"America/Chicago", "CST6CDT,M3.2.0,M11.1.0"}, {"America/Menominee", "CST6CDT,M3.2.0,M11.1.0"},
    {"America/North_Dakota", "CST6CDT,M3.2.0,M11.1.0"}, {"America/Winnipeg", "CST6CDT,M3.2.0,M11.1.0"}, {"America/Denver", "MST7MDT,M3.2.0,M11.1.0"},
    {"America/Edmonton", "MST7MDT,M3.2.0,M11.1.0"}, {"America/Los_Angeles", "PST8PDT,M3.2.0,M11.1.0"}, {"America/Vancouver", "PST8PDT,M3.2.0,M11.1.0"},
    {"America/Anchorage", "AKST9AKDT,M3.2.0,M11.1.0"}, {"America/Juneau", "AKST9AKDT,M3.2.0,M11.1.0"}, {"America/Sitka", "AKST9AKDT,M3.2.0,M11.1.0"},
    {"America/Nome", "AKST9AKDT,M3.2.0,M11.1.0"}, {"America/Halifax", "AST4ADT,M3.2.0,M11.1.0"}, {"America/St_Johns", "NST3:30NDT,M3.2.0,M11.1.0"},
    {"Pacific/Honolulu", "HST10"}, {"America/Puerto_Rico", "AST4"},
    {"Europe/London", "GMT0BST,M3.5.0/1,M10.5.0"}, {"Europe/Dublin", "IST-1GMT0,M10.5.0,M3.5.0/1"}, {"Europe/Lisbon", "WET0WEST,M3.5.0/1,M10.5.0"},
    {"Europe/Helsinki", "EET-2EEST,M3.5.0/3,M10.5.0/4"}, {"Europe/Athens", "EET-2EEST,M3.5.0/3,M10.5.0/4"}, {"Europe/Kyiv", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {"Europe/Kiev", "EET-2EEST,M3.5.0/3,M10.5.0/4"}, {"Europe/Bucharest", "EET-2EEST,M3.5.0/3,M10.5.0/4"}, {"Europe/Sofia", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {"Europe/Riga", "EET-2EEST,M3.5.0/3,M10.5.0/4"}, {"Europe/Vilnius", "EET-2EEST,M3.5.0/3,M10.5.0/4"}, {"Europe/Tallinn", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {"Europe/Moscow", "MSK-3"}, {"Europe/Istanbul", "<+03>-3"}, {"Europe/", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Australia/Brisbane", "AEST-10"}, {"Australia/Sydney", "AEST-10AEDT,M10.1.0,M4.1.0/3"}, {"Australia/Melbourne", "AEST-10AEDT,M10.1.0,M4.1.0/3"},
    {"Australia/Hobart", "AEST-10AEDT,M10.1.0,M4.1.0/3"}, {"Australia/Adelaide", "ACST-9:30ACDT,M10.1.0,M4.1.0/3"}, {"Australia/Darwin", "ACST-9:30"},
    {"Australia/Perth", "AWST-8"}, {"Pacific/Auckland", "NZST-12NZDT,M9.5.0,M4.1.0/3"},
  };
  for (auto &t : T) if (z.startsWith(t[0])) return t[1];
  long m = labs(offset) / 60;
  char b[24];
  snprintf(b, sizeof(b), m % 60 ? "<LOC>%c%ld:%02ld" : "<LOC>%c%ld", offset > 0 ? '-' : '+', m / 60, m % 60);   // POSIX sign is reversed
  return b;
}
// One small http request per start (retried after 1 min, from the 4th try on every 10 min, until it works).
bool geoDue() {
  return !geoAnswered && WiFi.status() == WL_CONNECTED && !(geoTry && millis() - geoTry < (geoTries < 4 ? 1UL : 10UL) * 60 * 1000);
}
void geoAsked() { geoTry = millis() | 1; if (geoTries < 4) geoTries++; }
// The town is kept (NVS), so with the lookup service down a restart doesn't turn "weather here" into the weather of
// Naperville, IL (wxTown). The lookup still runs at every start: the card may have moved.
void geoLoad(const String &s) {                  // "lat,lon,US,Town"
  const int a = s.indexOf(','), b = s.indexOf(',', a + 1), c = s.indexOf(',', b + 1);
  if (a < 1 || b < 0 || c < 0) return;
  geoLat = s.substring(0, a).toFloat(); geoLon = s.substring(a + 1, b).toFloat();
  geoCountry = s.substring(b + 1, c); geoCity = s.substring(c + 1);
  geoOk = true;
}
static void geoSave() {
  const String s = String(geoLat, 3) + "," + String(geoLon, 3) + "," + geoCountry + "," + geoCity;
  if (s != prefs.getString("geo", "")) prefs.putString("geo", s);
}
static String geoNew;                            // the task's answer, until the loop takes it over
void geoGet() {                                  // runs in the task
  geoNew = "";
  HTTPClient http;
  http.setConnectTimeout(3000);
  http.setTimeout(4000);
  const String url = "http://ip-api.com/json/?fields=status,countryCode,city,lat,lon,timezone,offset";
  const int g = gateOpen(url);
  if (g < 0 || !http.begin(url)) return;
  int code = http.GET(); gateDone(g, code);
  if (code == 200) geoNew = http.getString();
  http.end();
  if (geoNew.indexOf("\"success\"") < 0) { Serial.printf("Location: HTTP %d, no answer\n", code); geoNew = ""; }
}
void geoTake() {                                 // drawing loop
  const String b = geoNew;
  geoNew = String();
  int la = b.indexOf("\"lat\":"), lo = b.indexOf("\"lon\":"), of = b.indexOf("\"offset\":");
  if (la < 0 || lo < 0) return;
  geoLat = b.substring(la + 6).toFloat(); geoLon = b.substring(lo + 6).toFloat();
  geoCity = jsonText(b, "\"city\":\""); geoCountry = jsonText(b, "\"countryCode\":\"");
  geoOk = geoAnswered = true;
  geoSave();
  String zone = jsonText(b, "\"timezone\":\"");
  Serial.printf("Location: %s, %s (%.2f, %.2f) %s\n", geoCity.c_str(), geoCountry.c_str(), geoLat, geoLon, zone.c_str());
  if (zone.isEmpty()) return;
  String tz = posixFor(zone, of < 0 ? 0 : b.substring(of + 9).toInt());
  if (tz != geoTz) { geoTz = tz; prefs.putString("tzgeo", geoTz); }   // the next start has the right time at once
  if (tzAuto) {                                  // the page never set a time zone: use this one
    tzString = geoTz;
    setenv("TZ", tzString.c_str(), 1); tzset();
    Serial.printf("Time zone (automatic): %s\n", tzString.c_str());
    forceNightCheck();
  }
}
bool geoUsesF() { return !geoOk || geoCountry == "US" || geoCountry == "LR" || geoCountry == "MM" || geoCountry == "PR"; }

// Stocks: the screens are in xstocks.ino.
static String withCommas(const String &n) {
  int dot = n.indexOf('.'); if (dot < 0) dot = n.length();
  int start = n[0] == '-' ? 1 : 0;
  String s = n.substring(dot);
  for (int i = dot - 1, k = 0; i >= start; i--, k++) { if (k && k % 3 == 0) s = "," + s; s = n[i] + s; }
  return (start ? "-" : "") + s;
}

// ---------- Automatic updates ----------
// Once a day at 3:xx in the morning (or in the daytime after a week without: updMissed; minute picked from the card's MAC so cards don't all ask at once) the card
// reads firmware/info.json from the website. A newer version is downloaded over HTTPS straight into the other app
// slot, checked against the SHA-256 in info.json, then the card restarts into it. A new version that fails to
// start goes back to the old one by itself (rollback.cpp). Off with the page's "Automatic updates" switch.
static String jsonStr(const String &s, const char *key) {      // "key" : "value" (spaces allowed) -> value
  int k = s.indexOf(String("\"") + key + "\""); if (k < 0) return "";
  int c = s.indexOf(':', k), q = c < 0 ? -1 : s.indexOf('"', c + 1), e = q < 0 ? -1 : s.indexOf('"', q + 1);
  return e < 0 ? "" : s.substring(q + 1, e);
}
// "1.0.0-beta2" -> 1.0.0 beta 2; a release counts as 99 so it beats its betas (same rule as the page's verKey).
static long verNum(const String &v) {
  int a = 0, b = 0, c = 0, pre = 99;
  siscanf(v.c_str(), "%d.%d.%d", &a, &b, &c);           // siscanf: integer-only scanf (sscanf pulls in ~10 KB of float code)
  int dash = v.indexOf('-');
  if (dash >= 0) { pre = 0; for (int i = dash; i < (int)v.length(); i++) if (isdigit(v[i])) { pre = v.substring(i).toInt(); break; } }
  return ((long)a * 10000 + b * 100 + c) * 100 + pre;
}
static void updateScreen(const String &ver, int pct) {
  if (wallSmall()) { smUpdating(ver, pct); return; }
  panel->fillScreen(0);
  panel->setFont(nullptr); panel->setTextSize(1);
  text(14, "UPDATING TO", C(255, 190, 60));
  text(26, ver.c_str(), C(230, 230, 230));
  panel->drawRect(1, 42, W - 2, 8, C(90, 90, 110));
  if (pct > 0) panel->fillRect(3, 44, (W - 6) * pct / 100, 4, C(60, 200, 110));
  text(54, "DON'T UNPLUG", C(140, 140, 160));
}
// An update bigger than this card's app slot can't go over WiFi: the card says so in plain words for 20 s
// (instead of failing quietly) and /api/info "updTooBig" lets the app point to the USB installer.
String updTooBig;
static bool updateManual = false;                // updateCheck runs for the page's "Update now"                                // the version that didn't fit ("" = none)
static void textC(int y, const char *s, uint16_t color) { panel->setTextColor(color); panel->setCursor((W - 6 * (int)strlen(s)) / 2, y); panel->print(s); }
void showTooBig() {
  if (wallSmall()) smNote("NEW VERSION", SM_GOLD, "REINSTALL", SM_WHITE, "OVER USB", SM_WHITE, true);
  else {
    panel->fillScreen(0);
    panel->setFont(nullptr); panel->setTextSize(1);
    textC(12, "NEW VERSION IS", C(255, 190, 60));
    textC(24, "TOO BIG FOR WIFI", C(255, 190, 60));
    textC(42, "REINSTALL OVER USB", C(230, 230, 230));
  }
  if (doubleBuffered) panel->flipDMABuffer();
  shownValid = false;
  holdPlayback = true; lastActivity = millis(); holdIdleMs = 20000;   // keep it up 20 s, then the show goes on
}
static bool updFailed = false;                   // the last try to install didn't work: updateService tries again
// How often a version was installed by itself. One that crashes in its first minute is thrown out again (markAppValid), and
// without a limit the card would install it again every night. "Update now" on the page always tries.
static int updTries(const String &ver) { return prefs.getString("updver", "") == ver ? prefs.getUChar("updn", 0) : 0; }
static bool otaFromSite(const String &site, bool loose, const String &ver, const String &file, int size, const String &sha) {
  Serial.printf("Update: %s -> %s (%d bytes)\n", FW_VERSION, ver.c_str(), size);
  playerFree();
  markAppValid();                                // before the new one is in: from then on this would confirm that one, unseen
  updateScreen(ver, 0);
  bool ok = false;
  String err;
  uint32_t t0 = millis();
  {
    String hold;
    WiFiClientSecure tls;
    if (loose) tls.setInsecure(); else tls.setCACert(siteCa(site, hold));
    tls.setHandshakeTimeout(8);
    HTTPClient http;
    http.setConnectTimeout(5000);
    http.setTimeout(10000);
    if (gateOpen(site + "firmware/" + file) >= 0 && http.begin(tls, site + "firmware/" + file)) {
      int code = http.GET(), len = http.getSize();
      if (code != 200 || len != size) err = "HTTP " + String(code) + ", size " + String(len);
      else if (!Update.begin(len, U_FLASH)) err = Update.errorString();
      else {
        WiFiClient *st = http.getStreamPtr();
        mbedtls_sha256_context c; mbedtls_sha256_init(&c); mbedtls_sha256_starts(&c, 0);
        SignedFile sig; sig.begin();
        uint8_t buf[1024];
        int got = 0, shown = -1;
        uint32_t last = millis();
        while (got < len && millis() - last < 15000) {
          size_t av = st->available();
          if (!av) { if (!st->connected()) break; delay(2); continue; }
          int n = st->readBytes(buf, std::min(av, sizeof(buf)));
          if (n <= 0) continue;
          mbedtls_sha256_update(&c, buf, n); sig.add(buf, n);
          if (Update.write(buf, n) != (size_t)n) { err = Update.errorString(); break; }
          got += n; last = millis(); hangBeat();
          int pct = (int)(got * 100LL / len);
          if (pct != shown) { shown = pct; updateScreen(ver, pct); }
        }
        uint8_t d[32]; mbedtls_sha256_finish(&c, d); mbedtls_sha256_free(&c);
        char hex[65]; for (int i = 0; i < 32; i++) sprintf(hex + i * 2, "%02x", d[i]);
        if (!err.length() && got != len) err = "download stopped at " + String(got);
        else if (!err.length() && sha != hex) err = "checksum does not match";
        if (!err.length()) if (const char *why = sig.check(BOARD_NAME, ver.c_str())) err = why;   // before it can start (signed.h)
        if (!err.length() && Update.end(true)) ok = true;
        else { if (!err.length()) err = Update.errorString(); Update.abort(); }
      }
      http.end();
    } else err = "no connection";
  }
  Serial.printf("Update: %s in %u s %s\n", ok ? "installed" : "FAILED", (unsigned)((millis() - t0) / 1000), err.c_str());
  if (ok) {
    const int n = updTries(ver) + 1;
    prefs.putString("updver", ver); prefs.putUChar("updn", std::min(n, 200));
    delay(300); ESP.restart();
  }
  updFailed = true;
  panel->clearScreen();
  if (!playerAlloc()) { delay(200); ESP.restart(); }
  shownValid = false;
  return false;
}
// Reads the board's info file (UPDATE_INFO, board.h; a card that gets new versions first: its -early twin) from EVERY address it
// knows and installs the newest app there is; one that isn't signed for this card (or doesn't arrive) makes it try the next
// address's. So a website that was taken over, or stopped being looked after, can't keep the others' updates and signed messages away.
// Returns the newest version ("" if none answered).
// Certificates: if the website's company changed to one the card doesn't know, nothing would ever arrive again. So after 5
// nights without an answer (NVS "nocert") these two, both signed, are also taken without that check. Never the app's copy.
static uint8_t certNights = 0;                   // nights in a row that none of our own addresses answered
static bool usualOk = false;                     // one of them did, certificate and all (a typed address doesn't count)
String updateCheck(bool install) {
#if !HAS_WEB_UPDATES
  return "";                                     // no builds for this board on the website
#endif
  usualOk = false; certNights = prefs.getUChar("nocert", 0);
  if (WiFi.status() != WL_CONNECTED || !timeValid()) return "";   // checking the certificate needs the date
  String list = UPDATE_INFO; if (updEarly) list.replace(".json", "-early.json");
  struct { String site, body, ver; bool loose; } got[3]; int n = 0, copy = -1;
  playerFree();
  for (int i = 0, turns = 0; i < siteCount() && turns < 7; i++, turns++) {
    const String site = siteNr(i); String body; bool loose = false;
    int code = siteAsk(site, list, body, 2000, false); hangBeat();
    if (code < 0 && PJ_KEY_N && certNights >= 5) { loose = true; code = siteAsk(site, list, body, 2000, true); hangBeat(); }
    if (code != 200 || !body.length()) continue;
    if (!loose && !siteTyped(site)) usualOk = true;
    if (movesTake(body)) { i = -1; n = 0; copy = -1; continue; }   // the addresses may be others now: once more
    const String ver = jsonStr(body, "version");
    if (!ver.length() || body.indexOf("\"app\"") < 0) continue;
    int at = n++;                                // the newest first; the same version: the order of the addresses
    for (; at > 0 && verNum(ver) > verNum(got[at - 1].ver); at--) got[at] = got[at - 1];
    got[at] = {site, body, ver, loose};
  }
  if (!playerAlloc()) { Serial.println("Player memory lost after HTTPS: restarting"); delay(200); ESP.restart(); }
  if (!n) return "";
  for (int i = 0; i < n && install && verNum(got[i].ver) > verNum(FW_VERSION); i++) {
    const String &ver = got[i].ver, rest = got[i].body.substring(got[i].body.indexOf("\"app\""));
    const String file = jsonStr(rest, "file"), sha = jsonStr(rest, "sha256");
    const int sz = rest.indexOf("\"size\""), colon = sz < 0 ? -1 : rest.indexOf(':', sz), size = colon >= 0 ? rest.substring(colon + 1).toInt() : 0;
    Serial.printf("Update check: %s has %s, this card %s\n", got[i].site.c_str(), ver.c_str(), FW_VERSION);
    if (!file.length() || sha.length() != 64 || size <= 100000) continue;
    if ((uint32_t)size > ESP.getFreeSketchSpace()) {   // = the other app slot's size
      Serial.printf("Update: %s is %d bytes, slot %u: too big for WiFi\n", ver.c_str(), size, (unsigned)ESP.getFreeSketchSpace());
      updTooBig = ver;
      if (updateManual) showTooBig();            // the nightly check stays quiet (3 am); the app tells the user
    } else if (!updateManual && updTries(ver) >= 3) Serial.println("Update: this version didn't start here three times, leaving it out");
    else otaFromSite(got[i].site, got[i].loose, ver, file, size, sha);   // (restarts when it worked)
  }
  for (int i = n - 1; i >= 0; i--) if (!got[i].loose && (copy < 0 || !siteTyped(got[i].site))) copy = i;
  if (copy >= 0 && !updateManual) appCopyGet(got[copy].site, got[copy].body);
  return got[0].ver;
}
bool updateNow = false;                          // the page's "Update now" (web.ino): install from the website next turn
// A card that is switched off every night (a timer plug, a light switch) never sees 3 am. After a week without a finished
// check it looks 10 minutes after a start, whatever the time. NVS "updday" = the day (since 1970) of the last one.
static const int UPD_MISSED = 7;
static int updDay = 0;
static void updChecked(int day) { if (day != updDay) { updDay = day; prefs.putInt("updday", day); } }
static bool updMissed(int day) {
  if (!updDay) updDay = prefs.getInt("updday", 0);
  if (!updDay || updDay > day) updChecked(day);    // counts from the first day with this software
  return day - updDay >= UPD_MISSED && upSec() > 600 && millis() - lastActivity > 120000;   // (not while someone uses the app)
}
// With automatic updates off it still looks (the backup address, the app's copy: sites.ino) but installs nothing.
void updateService() {
  static int doneDay = -1;
  if (updateNow) { updateNow = false; updateManual = true; updateCheck(true); updateManual = false; return; }
  if (kTimerEnd || kTimerRinging) return;        // the kitchen timer goes first (Waveshare)
  if (holdPlayback || WiFi.status() != WL_CONNECTED || !timeValid()) return;   // (a new show is coming in: after it)
  time_t t = time(nullptr); struct tm lt; localtime_r(&t, &lt);
  uint8_t mac[6]; WiFi.macAddress(mac);
  const int day = t / 86400;
  if (lt.tm_yday == doneDay || (!updMissed(day) && (lt.tm_hour != 3 || lt.tm_min < mac[5] % 50))) return;
  // The website or the WiFi may be away right then: three tries, 3 minutes apart, instead of waiting for the next night.
  static uint32_t at = 0; static uint8_t tries = 0;
  if (tries && millis() - at < 180000) return;
  if (!tries) siteFirst();
  at = millis(); updFailed = false;
  const bool ok = updateCheck(autoUpdate).length() && !updFailed;
  if (ok) updChecked(day);
  if (ok || ++tries >= 3) {
    doneDay = lt.tm_yday; tries = 0;
    const uint8_t was = certNights; certNights = usualOk ? 0 : std::min(was + 1, 200);
    if (certNights != was) prefs.putUChar("nocert", certNights);
  }
}
