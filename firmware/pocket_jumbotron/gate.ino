// ---------- The gate every request to the internet goes through ----------
// So that a mistake of ours, or wrong data from a website, can't make cards flood somebody or reach into the home network:
//  * Only the addresses listed here, the card's own websites (sites.ino) and what a signed message moved (movesTake).
//    Never one that leads into the home network.
//  * So many requests an hour for each, far above what a normal show needs. The count survives restarts.
//  * After three refusals in a row by the service itself (too many requests, broken) longer and longer waits, up to an hour.
//  * A card that keeps restarting asks nothing for a while (quickStarts), except for a new version: that may be the cure.
// tools/test.mjs checks that no request goes around it. It can't stop foreign software: that is what signed.h is for.
enum { GT_WEATHER, GT_REPORT, GT_AIR, GT_ALERTS, GT_PLACE, GT_RADAR, GT_TILES, GT_STOCKS, GT_CHECKIN, GT_SITE, GT_UPDATE, GT_N };
static const struct { const char *host; uint8_t perHour; } GATES[GT_N] = {
  {"api.open-meteo.com", 60}, {"mesonet.agron.iastate.edu", 60}, {"air-quality-api.open-meteo.com", 20}, {"api.weather.gov", 80}, {"ip-api.com", 10},
  {"api.rainviewer.com", 80}, {"tilecache.rainviewer.com", 150}, {"query1.finance.yahoo.com", 60}, {"script.google.com", 6}, {"", 40}, {"", 30}};
RTC_NOINIT_ATTR static struct { uint32_t magic, hour, failAt[GT_N]; uint8_t n[GT_N], row[GT_N]; uint32_t sum; } gateRtc;
static portMUX_TYPE gateMux = portMUX_INITIALIZER_UNLOCKED;
uint16_t gateNo = 0, gateFull = 0;               // for /api/info: refused addresses, refused because it was too many
static uint8_t quickStarts = 0;                  // starts in a row that didn't last 10 minutes

static uint32_t gateSum() { uint32_t s = 0x504A4731; const uint8_t *p = (const uint8_t *)&gateRtc; for (size_t i = 0; i < offsetof(decltype(gateRtc), sum); i++) s = s * 31 + p[i]; return s; }
void gateBegin() {                               // setup, before the WiFi
  if (gateRtc.magic != 0x504A4731 || gateRtc.sum != gateSum()) { memset(&gateRtc, 0, sizeof(gateRtc)); gateRtc.magic = 0x504A4731; gateRtc.sum = gateSum(); }
  quickStarts = prefs.getUChar("quick", 0);
  if (quickStarts < 20) prefs.putUChar("quick", quickStarts + 1);
}
void gateTick() { static bool done = false; if (!done && upSec() > 600) { done = true; quickStarts = 0; prefs.putUChar("quick", 0); } }
// 5 quick starts are nothing special (someone moves the card around); then 2, 4, 8 ... 30 minutes of quiet after each.
static bool gateResting() { return quickStarts > 5 && upSec() < std::min(1800u, 60u << std::min(quickStarts - 5, 6)); }

static String hostOf(const String &url) {        // "" = not an address to use
  const int a = url.startsWith("https://") ? 8 : url.startsWith("http://") ? 7 : 0; if (!a) return "";
  int e = a; while (e < (int)url.length() && !strchr("/?#", url[e])) e++;
  String h = url.substring(a, e); h.toLowerCase();
  bool name = false;
  for (char c : h) { if (!isalnum((unsigned char)c) && c != '.' && c != '-') return ""; name |= isalpha((unsigned char)c); }   // no user@, no port
  return name && h.indexOf('.') > 0 ? h : String();
}
static bool gateHome(const IPAddress &ip) {      // inside a home (or no address at all)
  if (ip.type() != IPv4) return true;
  const uint8_t a = ip[0], b = ip[1];
  return !a || a == 10 || a == 127 || a >= 224 || (a == 172 && b >= 16 && b < 32) || (a == 192 && b == 168) || (a == 169 && b == 254) || (a == 100 && b >= 64 && b < 128);
}
int gateOf(const String &url) {                  // which one, -1 = none of ours
  const String h = hostOf(url); if (h.isEmpty()) return -1;
  for (int i = 0; i < GT_SITE; i++) if (h == GATES[i].host) return i;
  if (url.startsWith("https:") && siteHost(h)) return url.indexOf("/firmware/") > 0 ? GT_UPDATE : GT_SITE;
  return moveHost(h);
}
// Before a request: >= 0 = go ahead (and tell gateDone how it went), -1 = no.
int gateOpen(const String &url) {
  const int g = gateOf(url);
  if (g < 0) { gateNo++; Serial.printf("Gate: %.60s is not one of ours\n", url.c_str()); return -1; }
  if (g != GT_UPDATE && gateResting()) return -1;
  IPAddress ip;
  if (!WiFi.hostByName(hostOf(url).c_str(), ip)) return -1;
  if (gateHome(ip)) { gateNo++; Serial.printf("Gate: %.60s leads into the home network\n", url.c_str()); return -1; }
  const uint32_t now = time(nullptr), hour = now / 3600;
  bool ok = true;
  portENTER_CRITICAL(&gateMux);
  if (gateRtc.hour != hour) { gateRtc.hour = hour; memset(gateRtc.n, 0, sizeof(gateRtc.n)); }
  if (gateRtc.n[g] >= GATES[g].perHour) { ok = false; if (gateFull < 65535) gateFull++; }
  else if (gateRtc.row[g] >= 3 && now - gateRtc.failAt[g] < std::min(3600u, 300u << std::min(gateRtc.row[g] - 3, 4))) ok = false;
  else gateRtc.n[g]++;
  gateRtc.sum = gateSum();
  portEXIT_CRITICAL(&gateMux);
  if (!ok) Serial.printf("Gate: enough requests to %s for now\n", hostOf(url).c_str());
  return ok ? g : -1;
}
// code: HTTP status. No answer at all (below 0) is mostly the home's own internet: the callers' waits of 5 minutes do for that.
void gateDone(int g, int code) {
  if (g < 0 || g == GT_SITE || code <= 0) return;
  portENTER_CRITICAL(&gateMux);
  if (code == 429 || code == 403 || code >= 500) {
    if (gateRtc.row[g] < 200) gateRtc.row[g]++;
    if (code == 429) gateRtc.row[g] = std::max<uint8_t>(gateRtc.row[g], 4);   // it says so itself: 10 minutes at least
    gateRtc.failAt[g] = time(nullptr);
  } else gateRtc.row[g] = 0;
  gateRtc.sum = gateSum();
  portEXIT_CRITICAL(&gateMux);
}
