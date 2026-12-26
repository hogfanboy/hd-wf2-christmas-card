// Things the card looks up on the internet (weather is in weather.ino):
//  * Where it is, once per start (http://ip-api.com, free, no key): a time zone when the page never set one, and
//    the town for "weather here" items (lat "auto" in the show line). A fresh install works with no setup.
//  * Market quotes over HTTPS from the website (docs/feeds/, rebuilt hourly by CI with
//    tools/build-feeds.mjs, so the card only reads a small text file and never talks to quote sites).
// Both are fetched by the background task while other screens play (wxfetch.ino says when), so the picture never waits.
// Update checks still stop the screen (3 am, or the page's button): they free the player's memory for HTTPS themselves.
#include <WiFiClientSecure.h>
#include "site_ca.h"

static const char *SITE = "https://hogfanboy.github.io/hd-wf2-christmas-card/";

// ---------- HTTPS GET from the website ----------
static bool siteFetch(const String &path, String &body, size_t maxLen) {   // the caller sees to the memory (~50 KB)
  body = "";
  uint32_t t0 = millis();
  unsigned before = ESP.getFreeHeap(), block = ESP.getMaxAllocHeap();
  int code = -1;
  {
    WiFiClientSecure tls;
    tls.setCACert(SITE_CA);
    tls.setHandshakeTimeout(8);
    HTTPClient http;
    http.setConnectTimeout(5000);
    http.setTimeout(6000);
    if (http.begin(tls, String(SITE) + path)) {
      code = http.GET();
      int len = http.getSize();
      if (code == 200 && len <= (int)maxLen) body = http.getString();
      if (body.length() > maxLen) body = "";
      http.end();
    }
  }
  Serial.printf("HTTPS %s: %d, %u bytes, %u ms, heap before %u (block %u)\n", path.c_str(), code, (unsigned)body.length(),
                (unsigned)(millis() - t0), before, block);
  return code == 200 && body.length();
}
bool siteGet(const String &path, String &body, size_t maxLen) {   // stops the screen
  body = "";
  if (WiFi.status() != WL_CONNECTED || !timeValid()) return false;   // checking the certificate needs the date
  playerFree();
  const bool ok = siteFetch(path, body, maxLen);
  if (!playerAlloc()) { Serial.println("Player memory lost after HTTPS: restarting"); delay(200); ESP.restart(); }
  return ok;
}

// The market quotes (~2 KB). A failed refresh keeps the last good copy.
static struct { String body; uint32_t at = 0, failAt = 0; } market;
static String marketNew;                         // the task's answer, until the loop takes it over
void marketGet() { siteFetch("feeds/markets.txt", marketNew, 8000); }   // runs in the task
void marketTake() {
  if (marketNew.length()) { market.body = marketNew; market.at = millis(); market.failAt = 0; }
  else market.failAt = millis() | 1;
  marketNew = String();
}
bool marketDue() {                               // time to ask: after 20 minutes, 5 after a failure
  if (WiFi.status() != WL_CONNECTED || !timeValid()) return false;
  if (market.body.length() && millis() - market.at < 20UL * 60 * 1000) return false;
  return !(market.failAt && millis() - market.failAt < 5UL * 60 * 1000);
}
bool marketFresh() { return market.body.length() && millis() - market.at < 40UL * 60 * 1000; }   // good enough to show right away
static void splitLines(const String &s, std::vector<String> &out) {
  int a = 0;
  while (a < (int)s.length()) {
    int e = s.indexOf('\n', a); if (e < 0) e = s.length();
    String l = s.substring(a, e); l.trim();
    if (l.length() && l[0] != '#') out.push_back(l);
    a = e + 1;
  }
}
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
  if (!http.begin("http://ip-api.com/json/?fields=status,countryCode,city,lat,lon,timezone,offset")) return;
  int code = http.GET();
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

// ---------- Stocks: one symbol at a time: name, price, day change, today's line ----------
static String withCommas(const String &n) {
  int dot = n.indexOf('.'); if (dot < 0) dot = n.length();
  int start = n[0] == '-' ? 1 : 0;
  String s = n.substring(dot);
  for (int i = dot - 1, k = 0; i >= start; i--, k++) { if (k && k % 3 == 0) s = "," + s; s = n[i] + s; }
  return (start ? "-" : "") + s;
}
// it.extra = symbols separated by commas (Yahoo style: ^GSPC, AAPL, BTC-USD). sec 0 = 5 s each.
static void playStocks(const ShowItem &it) {
  SmallView sv;
  // Normally fetched while an earlier item played. None yet, or old ones: a moving "getting stocks" until they are in.
  if (!marketFresh() && marketDue() && !wxGetMarket(it)) return;
  std::vector<String> lines, pick;
  splitLines(market.body, lines);
  for (int a = 0; a < (int)it.extra.length();) {
    int e = it.extra.indexOf(',', a); if (e < 0) e = it.extra.length();
    String sym = it.extra.substring(a, e); sym.trim(); a = e + 1;
    for (auto &l : lines) if (l.startsWith(sym + "\t")) { pick.push_back(l); break; }
  }
  if (pick.empty()) return;
  lines = std::vector<String>();                 // (its memory back)
  pjLabels = isPJ(it.font);
  effectInit(it); FxGuard fxg;
  uint32_t per = it.sec ? std::max<uint32_t>(3000, it.sec * 1000UL / pick.size()) : 5000, frame = 0;
  uint8_t bud = budPick(false);                  // weather buddy cameo (weather.ino), once over the first symbols
  uint32_t itemStart = millis();
  shownValid = false;
  for (auto &l : pick) {
    String name = field(l, 1), price = withCommas(field(l, 2)), chg = field(l, 3), pct = field(l, 4), sp = field(l, 5);
    bool up = chg[0] != '-';
    if (!up) { chg.remove(0, 1); pct.remove(0, 1); }
    uint32_t col = up ? 0x30DC6E : 0xFF4650;
    String pctS = (up ? "+" : "-") + pct + "%", chgS = withCommas(chg);
    uint8_t v[40]; int n = 0;
    for (int a = 0; a < (int)sp.length() && n < 40;) { int e = sp.indexOf(',', a); if (e < 0) e = sp.length(); v[n++] = constrain((int)sp.substring(a, e).toInt(), 0, 15); a = e + 1; }
    uint32_t start = millis();
    while (millis() - start < per || (&l == &pick.back() && wxHold(millis() - start - per))) {
      uint32_t t0 = millis();
      paintBackground(it, frame);
      if (smOn()) {                             // small walls (xsmall.ino)
        smStock(it, name, price, pct + "%", up, v, n, millis() - start);
        if (smTall()) budDraw(bud, millis() - itemStart);
        pushCanvas();
        frame++;
        int32_t rest = 40 - (int32_t)(millis() - t0);
        if (waitMs(rest > 0 ? rest : 1)) return;
        continue;
      }
      ::label(name, 2, 1, th().acc);
      ::label(pctS, W - 1 - labelW(pctS), 1, col);
      uint8_t f = fitBig(std::min<uint8_t>(it.font, isPJ(it.font) ? 11 : 3), price, W - 2, 0);   // big would overflow the 64 rows
      drawText(price, (W - textWidth(price)) / 2, textBaseline(f, 9, 30), it, t0);
      int cw = labelW(chgS), cx = (W - cw - 9) / 2;
      cg.rgb(col);
      { FineMask fm; if (up) cg.fillTriangle(cx, 47, cx + 6, 47, cx + 3, 41, 0); else cg.fillTriangle(cx, 41, cx + 6, 41, cx + 3, 47, 0); }
      ::label(chgS, cx + 9, pjLabels ? 40 : 41, col);
      for (int i = 1; i < n; i++) {             // today's prices, rows 49-63
        int x0 = 2 + (i - 1) * (W - 4) / (n - 1), x1 = 2 + i * (W - 4) / (n - 1);
#if HAS_FINE
        if (fineOn()) { fineLine(4 + (i - 1) * 247.f / (n - 1), 125 - v[i - 1] * 28 / 15.f, 4 + i * 247.f / (n - 1), 125 - v[i] * 28 / 15.f, 2.4f, col); continue; }
#endif
        cg.drawLine(x0, 63 - v[i - 1] * 14 / 15, x1, 63 - v[i] * 14 / 15, 0);
      }
      budDraw(bud, millis() - itemStart);
      pushCanvas();
      frame++;
      int32_t wait = 40 - (int32_t)(millis() - t0);
      if (waitMs(wait > 0 ? wait : 1)) return;
    }
  }
}

// ---------- Automatic updates ----------
// Once a day at 3:xx in the morning (or in the daytime after a week without: updMissed; minute picked from the card's MAC so cards don't all ask at once) the card
// reads firmware/info.json from the website. A newer version is downloaded over HTTPS straight into the other app
// slot, checked against the SHA-256 in info.json, then the card restarts into it. A new version that fails to
// start goes back to the old one by itself (rollback.cpp). Off with the page's "Automatic updates" switch.
#include "mbedtls/sha256.h"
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
static bool otaFromSite(const String &ver, const String &file, int size, const String &sha) {
  Serial.printf("Update: %s -> %s (%d bytes)\n", FW_VERSION, ver.c_str(), size);
  playerFree();
  markAppValid();                                // before the new one is in: from then on this would confirm that one, unseen
  updateScreen(ver, 0);
  bool ok = false;
  String err;
  uint32_t t0 = millis();
  {
    WiFiClientSecure tls;
    tls.setCACert(SITE_CA);
    tls.setHandshakeTimeout(8);
    HTTPClient http;
    http.setConnectTimeout(5000);
    http.setTimeout(10000);
    if (http.begin(tls, String(SITE) + "firmware/" + file)) {
      int code = http.GET(), len = http.getSize();
      if (code != 200 || len != size) err = "HTTP " + String(code) + ", size " + String(len);
      else if (!Update.begin(len, U_FLASH)) err = Update.errorString();
      else {
        WiFiClient *st = http.getStreamPtr();
        mbedtls_sha256_context c; mbedtls_sha256_init(&c); mbedtls_sha256_starts(&c, 0);
        uint8_t buf[1024];
        int got = 0, shown = -1;
        uint32_t last = millis();
        while (got < len && millis() - last < 15000) {
          size_t av = st->available();
          if (!av) { if (!st->connected()) break; delay(2); continue; }
          int n = st->readBytes(buf, std::min(av, sizeof(buf)));
          if (n <= 0) continue;
          mbedtls_sha256_update(&c, buf, n);
          if (Update.write(buf, n) != (size_t)n) { err = Update.errorString(); break; }
          got += n; last = millis(); hangBeat();
          int pct = (int)(got * 100LL / len);
          if (pct != shown) { shown = pct; updateScreen(ver, pct); }
        }
        uint8_t d[32]; mbedtls_sha256_finish(&c, d); mbedtls_sha256_free(&c);
        char hex[65]; for (int i = 0; i < 32; i++) sprintf(hex + i * 2, "%02x", d[i]);
        if (!err.length() && got != len) err = "download stopped at " + String(got);
        else if (!err.length() && sha != hex) err = "checksum does not match";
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
// Reads the board's info file (UPDATE_INFO, board.h); installs a newer app if there is one. Returns the website's version ("" if unreachable).
String updateCheck(bool install) {
#if !HAS_WEB_UPDATES
  return "";                                     // no builds for this board on the website
#endif
  String body;
  if (!siteGet(UPDATE_INFO, body, 2000)) return "";
  String ver = jsonStr(body, "version");
  int app = body.indexOf("\"app\"");
  if (!ver.length() || app < 0) return "";
  String rest = body.substring(app);
  String file = jsonStr(rest, "file"), sha = jsonStr(rest, "sha256");
  int sz = rest.indexOf("\"size\""), colon = sz < 0 ? -1 : rest.indexOf(':', sz);
  int size = colon >= 0 ? rest.substring(colon + 1).toInt() : 0;
  Serial.printf("Update check: website has %s, this card %s\n", ver.c_str(), FW_VERSION);
  if (install && verNum(ver) > verNum(FW_VERSION) && file.length() && sha.length() == 64 && size > 100000) {
    if ((uint32_t)size > ESP.getFreeSketchSpace()) {   // = the other app slot's size
      Serial.printf("Update: %s is %d bytes, slot %u: too big for WiFi\n", ver.c_str(), size, (unsigned)ESP.getFreeSketchSpace());
      updTooBig = ver;
      if (updateManual) showTooBig();            // the nightly check stays quiet (3 am); the app tells the user
    } else if (!updateManual && updTries(ver) >= 3) Serial.println("Update: this version didn't start here three times, leaving it out");
    else otaFromSite(ver, file, size, sha);
  }
  return ver;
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
void updateService() {
  static int doneDay = -1;
  if (updateNow) { updateNow = false; updateManual = true; updateCheck(true); updateManual = false; return; }
  if (kTimerEnd || kTimerRinging) return;        // the kitchen timer goes first (Waveshare)
  if (!autoUpdate || holdPlayback || WiFi.status() != WL_CONNECTED || !timeValid()) return;   // (a new show is coming in: after it)
  time_t t = time(nullptr); struct tm lt; localtime_r(&t, &lt);
  uint8_t mac[6]; WiFi.macAddress(mac);
  const int day = t / 86400;
  if (lt.tm_yday == doneDay || (!updMissed(day) && (lt.tm_hour != 3 || lt.tm_min < mac[5] % 50))) return;
  // The website or the WiFi may be away right then: three tries, 3 minutes apart, instead of waiting for the next night.
  static uint32_t at = 0; static uint8_t tries = 0;
  if (tries && millis() - at < 180000) return;
  at = millis(); updFailed = false;
  const bool ok = updateCheck(true).length() && !updFailed;
  if (ok) updChecked(day);
  if (ok || ++tries >= 3) { doneDay = lt.tm_yday; tries = 0; }
}
