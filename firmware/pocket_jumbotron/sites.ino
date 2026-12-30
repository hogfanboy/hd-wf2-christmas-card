// Where the card finds its website, and what it does without one.
//  * Up to three addresses, tried in this order: the one built in (PJ_SITE), the backup from the last signed message, and one
//    the owner typed on the card's own page /repair. One that doesn't answer makes the next request go to the next. The typed
//    one is last, as anything in the home network can set it: it can help out, but not come before the others.
//    A signed message can also say that the built-in address isn't ours any more ("usual=off").
//    Updates and signed messages are looked for at all of them (online.ino updateCheck), so one bad website can't hold them back.
//  * The signed message ("moves" in info.json, tools/sign-update.mjs moves): where the backup website is, and where to get
//    the weather, the air quality or the stock prices should a service close. The card keeps it, so it holds without a website.
//  * A copy of the phone app in the picture storage (/app.gz, HAS_LOCAL_APP 0 only: the others have one built in), fetched
//    after the nightly update check when it changed. A phone that can't load the app from any website gets it at /local.
// None of the addresses can bring in foreign software: updates must be signed (signed.h).
static char siteOwn[104] = "", siteBackup[104] = "";   // "https://.../" or "" (arrays: the background task reads them too)
static char mvWeather[104] = "", mvAir[104] = "", mvStocks[164] = "";   // moved services, "" = the usual one
static bool siteGone = false;                    // the built-in address isn't ours any more
static long mvNo = 0;                            // the message's number: only a higher one replaces it
static volatile uint8_t siteAt = 0;

static bool siteOk(const String &s) {
  if (!s.startsWith("https://") || s.length() < 12 || s.length() > 100 || !s.endsWith("/")) return false;
  for (char c : s) if (!isalnum((unsigned char)c) && !strchr("./:-_~", c)) return false;
  return hostOf(s).length();                     // a name, no number and no port (gate.ino)
}
void sitesLoad() {                               // loadSettings
  const String a = prefs.getString("site", "");
  if (siteOk(a)) strlcpy(siteOwn, a.c_str(), sizeof(siteOwn));
  movesUse(prefs.getString("moves", ""));
}
static int siteList(const char *out[3]) {
  int n = 0;
  if (!siteGone) out[n++] = PJ_SITE;
  if (siteBackup[0] && strcmp(siteBackup, PJ_SITE)) out[n++] = siteBackup;
  if (siteOwn[0] && strcmp(siteOwn, PJ_SITE) && strcmp(siteOwn, siteBackup)) out[n++] = siteOwn;
  return n;
}
int siteCount() { const char *s[3]; return siteList(s); }
String siteNow() { const char *s[3]; const int n = siteList(s); return s[siteAt % n]; }
void siteMissed() { siteAt = (siteAt + 1) % siteCount(); }
void siteFirst() { siteAt = 0; }
String siteNr(int i) { const char *s[3]; return i < siteList(s) ? String(s[i]) : String(); }
bool siteTyped(const String &s) { return s == siteOwn && s != siteBackup && s != PJ_SITE; }
// The built-in address uses Let's Encrypt; a backup may be with another host, so all the roots the card has count there.
// The connection keeps the pointer: `hold` must live as long as it does.
const char *siteCa(const String &site, String &hold) {
  if (site == PJ_SITE) return SITE_CA;
  hold = String(SITE_CA) + GOOGLE_CA + QUOTE_CA;
  return hold.c_str();
}
bool siteHost(const String &h) { const char *s[3]; for (int i = siteList(s) - 1; i >= 0; i--) if (h == hostOf(s[i])) return true; return false; }

// ---------- Moves ----------
// "PJMOVES1;no=3;backup=https://.../;usual=off;weather=http://host;air=http://host;stocks=https://.../spark?...symbols=" What isn't named is as
// usual. weather, air: a service that answers like Open-Meteo, over plain http like today (https needs memory the WF2 lacks then).
static String moveGet(const String &m, const char *key) {
  const int a = m.indexOf(String(";") + key + "="); if (a < 0) return "";
  const int v = a + strlen(key) + 2, e = m.indexOf(';', v);
  return m.substring(v, e < 0 ? m.length() : e);
}
static void movesUse(const String &m) {
  if (!m.startsWith("PJMOVES1;")) return;
  const String b = moveGet(m, "backup"), w = moveGet(m, "weather"), a = moveGet(m, "air"), s = moveGet(m, "stocks");
  mvNo = moveGet(m, "no").toInt();
  strlcpy(siteBackup, siteOk(b) ? b.c_str() : "", sizeof(siteBackup));
  siteGone = siteBackup[0] && strcmp(siteBackup, PJ_SITE) && moveGet(m, "usual") == "off";
  strlcpy(mvWeather, w.startsWith("http://") && hostOf(w).length() ? w.c_str() : "", sizeof(mvWeather));
  strlcpy(mvAir, a.startsWith("http://") && hostOf(a).length() ? a.c_str() : "", sizeof(mvAir));
  strlcpy(mvStocks, hostOf(s).length() ? s.c_str() : "", sizeof(mvStocks));
}
bool movesTake(const String &info) {             // from info.json; true = a new one
  const String m = jsonStr(info, "moves"), hex = jsonStr(info, "movesSig");
  if (!m.startsWith("PJMOVES1;") || m.length() > 600 || moveGet(m, "no").toInt() <= mvNo || moveGet(m, "no").length() > 6 || hex.length() > 144) return false;
  uint8_t sig[72], d[32];
  for (size_t i = 0; i < hex.length() / 2; i++) sig[i] = strtoul(hex.substring(i * 2, i * 2 + 2).c_str(), nullptr, 16);
  mbedtls_sha256((const uint8_t *)m.c_str(), m.length(), d, 0);
  if (!keySigned(d, sig, hex.length() / 2)) { Serial.println("Moves: wrong signature"); return false; }
  prefs.putString("moves", m); movesUse(m);
  Serial.printf("Moves: %s\n", m.c_str());
  return true;
}
int moveHost(const String &h) {                  // gate.ino
  if (mvWeather[0] && h == hostOf(mvWeather)) return GT_WEATHER;
  if (mvAir[0] && h == hostOf(mvAir)) return GT_AIR;
  if (mvStocks[0] && h == hostOf(mvStocks)) return GT_STOCKS;
  return -1;
}
String weatherAt() { return mvWeather[0] ? mvWeather : "http://api.open-meteo.com"; }
String airAt() { return mvAir[0] ? mvAir : "http://air-quality-api.open-meteo.com"; }
String stocksAt() { return mvStocks[0] ? mvStocks : LIVE_URL; }

// ---------- The app's copy ----------
#if HAS_LOCAL_APP
bool appCopyHas() { return true; }
uint32_t appCopySize() { return 0; }
void appCopyGet(const String &, const String &) {}
#else
static const char *const APP_GZ = "/app.gz", *const APP_TMP = "/app.tmp";
static int32_t appGz = -1;                       // its size, 0 = none, -1 = not looked yet
uint32_t appCopySize() {
  if (appGz < 0) { File f = LittleFS.exists(APP_GZ) ? LittleFS.open(APP_GZ) : File(); appGz = f ? f.size() : 0; }
  return appGz;
}
bool appCopyHas() { return appCopySize() > 0; }
// info.json "page": file, size, sha256, key (the same key = the same app, only built on another day)
void appCopyGet(const String &site, const String &info) {   // site: where info came from
  const int at = info.indexOf("\"page\""); if (at < 0) return;
  const String page = info.substring(at), file = jsonStr(page, "file"), sha = jsonStr(page, "sha256"), key = jsonStr(page, "key");
  const int sz = page.indexOf("\"size\""), size = sz < 0 ? 0 : page.substring(page.indexOf(':', sz) + 1).toInt();
  if (!file.length() || sha.length() != 64 || !key.length() || size < 10000 || size > 400000) return;
  if (appCopyHas() && prefs.getString("pagekey", "") == key) return;
  LittleFS.remove(APP_TMP);
  if (LittleFS.totalBytes() - LittleFS.usedBytes() < (size_t)size + 65536) return;   // the pictures go first
  playerFree();
  bool ok = false;
  {
    String hold;
    WiFiClientSecure tls; tls.setCACert(siteCa(site, hold)); tls.setHandshakeTimeout(8);
    HTTPClient http; http.setConnectTimeout(5000); http.setTimeout(10000);
    if (gateOpen(site + file) >= 0 && http.begin(tls, site + file)) {
      File f;
      if (http.GET() == 200 && http.getSize() == size && (f = LittleFS.open(APP_TMP, "w"))) {
        WiFiClient *st = http.getStreamPtr();
        mbedtls_sha256_context c; mbedtls_sha256_init(&c); mbedtls_sha256_starts(&c, 0);
        uint8_t buf[1024]; int got = 0; uint32_t last = millis();
        while (got < size && millis() - last < 15000) {
          const size_t av = st->available();
          if (!av) { if (!st->connected()) break; delay(2); continue; }
          const int n = st->readBytes(buf, std::min(std::min(av, sizeof(buf)), (size_t)(size - got)));
          if (n <= 0) continue;
          mbedtls_sha256_update(&c, buf, n);
          if (f.write(buf, n) != (size_t)n) break;
          got += n; last = millis(); hangBeat();
        }
        uint8_t d[32]; char hex[65];
        mbedtls_sha256_finish(&c, d); mbedtls_sha256_free(&c);
        for (int i = 0; i < 32; i++) sprintf(hex + i * 2, "%02x", d[i]);
        f.close();
        ok = got == size && sha == hex;
      }
      http.end();
    }
  }
  if (ok) { prefs.remove("pagekey"); ok = LittleFS.rename(APP_TMP, APP_GZ); }   // (replaces the old one)
  if (ok) prefs.putString("pagekey", key); else LittleFS.remove(APP_TMP);
  appGz = -1; stoChanged();
  Serial.printf("App copy: %s\n", ok ? "saved" : "not saved");
  if (!playerAlloc()) { delay(200); ESP.restart(); }
}
#endif
