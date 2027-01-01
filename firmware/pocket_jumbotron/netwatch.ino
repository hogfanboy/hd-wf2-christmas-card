// ---------- Staying on the home WiFi for months, and saying so when that doesn't work ----------
// A card hangs on a wall and nobody looks after it: routers restart, get replaced or get a new password, and a WiFi
// connection can look fine while nothing gets through any more. From small to big:
//  * Offline: the core joins again by itself after most kinds of lost WiFi, but not all (a mesh router that moves the card to
//    another point, a router that just restarted and turns it away). So it is asked again every 3 minutes.
//  * "Connected", but the router doesn't answer: asked once a minute (ARP: every router answers that one), unless something
//    came through lately. No answer 3 times in a row = join again, 8 times = a quiet restart.
//  * The WiFi works, but the card's own page doesn't: every 10 minutes without a visit the card opens its own page. No
//    answer 3 times in a row = a quiet restart.
//  * Offline for an hour after it worked = a quiet restart, once.
//  * Never online since the start (card 1, 2027-01-01: 20 minutes without WiFi after an update, the show played on): joining
//    starts over from the beginning after 6 minutes, and after 10 minutes the card restarts quietly. If that doesn't help, again
//    after an hour, then every 6 hours (rtcNoNet), because a router can be off for long or have a new password.
// Only what worked since the start can break: a router that never answers these questions restarts nothing, so there is no
// loop of restarts. And never in the first hour, so once an hour at most (but for the 10 minutes above, once).
// healthService does the restart, between two items of the show. /api/info "net": what happened since the start.
#include <lwip/etharp.h>
#include <lwip/tcpip.h>
#include <esp_netif_net_stack.h>
static const uint32_t NET_RETRY = 180000, NET_ASK = 60000, NET_QUIET = 240000, NET_OFF_MAX = 3600000, NET_SELF = 600000;
static uint32_t offlineSince = 0;                // millis() when the WiFi went (or the start), 0 = connected
static uint32_t netProof = 0;                    // millis() of the last sign that something came through
static uint16_t netRejoins = 0, netSilent = 0, selfFails = 0;   // for /api/info
enum { NR_OFFLINE = 1, NR_ROUTER = 2, NR_SELF = 4, NR_START = 8 };
static uint8_t netRestart = 0;                   // why healthService should restart the card (NR_*), 0 = all is well

void netAlive() { netProof = millis() | 1; }
uint32_t offlineMs() { return offlineSince ? std::max<uint32_t>(1, millis() - offlineSince) : 0; }
bool netWantsRestart() { return netRestart && (upSec() > 3600 || netRestart & NR_START); }

// All channels are looked at, and the strongest point of a mesh is taken. The default is the first one found, which after a
// power cut can be the one at the other end of the house.
static void wifiJoin(const String &ssid, const String &pass) {
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  WiFi.begin(ssid.c_str(), pass.c_str());
}

static void offlineWatch() {
  static uint32_t asked = 0;
  static bool was = false; static uint8_t tries = 0;
  if (WiFi.status() == WL_CONNECTED) { offlineSince = 0; was = true; rtcNoNet = 0; tries = 0; netRestart &= ~(NR_OFFLINE | NR_START); return; }
  const uint32_t now = millis() | 1;
  if (!offlineSince) offlineSince = asked = now;
  if (was && now - offlineSince > NET_OFF_MAX) netRestart |= NR_OFFLINE;
  if (!was && now - offlineSince > (rtcNoNet == 0 ? 600000u : rtcNoNet == 1 ? 3600000u : 21600000u)) netRestart |= NR_START;
  if (now - asked < NET_RETRY) return;
  asked = now;
  Serial.printf("WiFi: offline for 3 minutes, joining again (last reason %u)\n", netWhy);
  if (!tries++) { WiFi.reconnect(); return; }
  WiFi.disconnect();                               // from the beginning: a new search on all channels
  wifiJoin(staSsid, staPass);
}

// Asks the router for its hardware address; later: has it answered? The network task's lock is held for a moment only.
static bool routerAsk(bool forget) {
  netif *n = (netif *)esp_netif_get_netif_impl(WiFi.STA.netif());
  ip4_addr_t gw; gw.addr = (uint32_t)WiFi.gatewayIP();
  if (!n || !gw.addr) return false;
  LOCK_TCPIP_CORE();
  if (forget) etharp_cleanup_netif(n);             // an old answer doesn't count
  etharp_request(n, &gw);
  UNLOCK_TCPIP_CORE();
  return true;
}
static bool routerAnswered() {
  netif *n = (netif *)esp_netif_get_netif_impl(WiFi.STA.netif());
  ip4_addr_t gw; gw.addr = (uint32_t)WiFi.gatewayIP();
  if (!n) return false;
  eth_addr *mac; const ip4_addr_t *ip;
  LOCK_TCPIP_CORE();
  const bool ok = etharp_find_addr(n, &gw, &mac, &ip) >= 0;
  UNLOCK_TCPIP_CORE();
  return ok;
}
static void routerWatch() {
  static uint32_t at = 0; static uint8_t asks = 0, missed = 0; static bool seen = false;
  const uint32_t now = millis();
  if (WiFi.status() != WL_CONNECTED) { asks = 0; return; }   // (missed stays: joining again didn't help yet)
  if (!asks) {
    if (netProof && now - netProof < NET_QUIET) { missed = 0; netRestart &= ~NR_ROUTER; return; }
    if (at && now - at < NET_ASK) return;
    if (holdPlayback || !routerAsk(true)) return;
    at = now; asks = 1;
    return;
  }
  if (now - at < asks * 700u) return;            // three questions, 0.7 s apart
  if (routerAnswered()) { asks = 0; seen = true; netAlive(); return; }
  if (asks < 3) { asks++; routerAsk(false); return; }
  asks = 0;
  if (!seen) return;
  netSilent++;
  Serial.printf("WiFi: connected, but the router doesn't answer (%u)\n", ++missed);
  if (missed == 3) { netRejoins++; wifiJoin(staSsid, staPass); }   // (leaves the old connection first)
  if (missed >= 8) netRestart |= NR_ROUTER;
}

// The card opens its own page (/api/ping, web.ino). The request goes in here, handleClient() answers it on one of the next
// turns, and the answer is looked for after that.
static void selfWatch() {
  static NetworkClient *c = nullptr;
  static uint32_t at = 0; static uint8_t missed = 0; static bool seen = false;
  const uint32_t now = millis();
  if (c) {
    const bool ok = c->available() > 0;
    if (!ok && now - at < 30000) return;
    c->stop(); delete c; c = nullptr;
    if (ok) { missed = 0; seen = true; netRestart &= ~NR_SELF; return; }
    if (WiFi.status() != WL_CONNECTED || !seen) return;
    selfFails++;
    Serial.printf("Web page: no answer to the card itself (%u)\n", ++missed);
    if (missed >= 3) netRestart |= NR_SELF;
    return;
  }
  if (now - lastActivity < NET_SELF) { missed = 0; netRestart &= ~NR_SELF; return; }   // a phone was here
  if (at && now - at < (missed ? NET_ASK : NET_SELF)) return;
  if (WiFi.status() != WL_CONNECTED || holdPlayback || wxBusy() || ESP.getFreeHeap() < 40000) return;   // (it takes a few KB)
  at = now;
  c = new (std::nothrow) NetworkClient();
  if (!c) return;
  if (c->connect(WiFi.localIP(), 80, 500)) c->print("GET /api/ping HTTP/1.0\r\n\r\n");
}

static void wifiWatch() {                        // netService(), at every turn
  offlineWatch();
  routerWatch();
  if (webStarted) selfWatch();
}

// ---- What the panel says when the network is why something can't play ----
// Up to three lines in the middle of the screen. True = interrupted.
static bool noticeScreen(const char *l1, uint32_t c1, const char *l2, uint32_t c2, const char *l3, uint32_t c3, uint32_t ms) {
  SmallView sv;
  ShowItem plain;                                  // black, no effect
  const char *l[3] = {l1, l2, l3}; const uint32_t c[3] = {c1, c2, c3};
  int n = 0; for (auto s : l) n += *s > 0;
  const uint32_t start = millis();
  shownValid = false; pjLabels = true;
  for (uint32_t f = 0; millis() - start < ms; f++) {
    const uint32_t t0 = millis();
    paintBackground(plain, f);
    const int step = smOn() ? 10 : 14; int y = (vH - n * step) / 2 + (smOn() ? 2 : 3);
    for (int i = 0; i < 3; i++) {
      if (!*l[i]) continue;
      if (smOn()) smC(upcase(l[i]), vW / 2, y, c[i]);
      else { setFont(i ? 8 : 9); const String s(l[i]); printAt(s, (W - textWidth(s)) / 2, y + pjf->cap, c[i]); }
      y += step;
    }
    pushCanvas();
    if (waitFrame(t0, 100)) return true;
  }
  return false;
}
static const uint32_t NC_BAD = 0xFF5A6E, NC_DO = 0xFFBE3C, NC_SAY = 0xE6E6E6;
// No WiFi. Mostly the router is just off and all comes back by itself; only a new router or password needs the button.
static bool noWifiScreen(uint32_t ms) {
  if (staSsid.length() && offlineMs() < NET_BOOTING) return noticeScreen(wallSmall() ? "JOINING WIFI" : "Joining WiFi...", 0x5AC8FF, "", 0, "", 0, ms);
  const bool sm = wallSmall();
  return noticeScreen(sm ? "NO WIFI" : staSsid.length() ? "No WiFi" : "Not on WiFi yet", NC_BAD, sm ? "HOLD BUTTON" : staSsid.length() ? "New router? Hold" : "Hold the button", NC_DO, sm ? "2 SECONDS" : staSsid.length() ? "the button 2 sec" : "for 2 seconds", NC_DO, ms);
}
// Nothing in the show can play right now. Without this the panel stayed black after a power cut with the internet down.
void idleScreen(bool broken) {
  bool online = !timeValid(), any = online;        // the time comes from the internet
  for (auto &it : playlist) if (itemActive(it)) { any = true; online |= !itemSkipped(it) && (it.type == 'w' || it.type == 's'); }
  if (!any && timerOn() && canvas) { memset(canvas, 0, CANVAS_BYTES); pushCanvas(); waitMs(1000); return; }   // dark but for the kitchen timer (timerOverlay)
  if (!any) { panel->clearScreen(); shownValid = false; waitMs(1000); return; }   // nothing is meant to play now ("only from 7 to 22"): dark, whatever the network does
  if (staSsid.isEmpty() || WiFi.status() != WL_CONNECTED) { noWifiScreen(5000); return; }
  if (online) noticeScreen(wallSmall() ? "NO INTERNET" : "No internet yet", NC_BAD, wallSmall() ? "TRYING" : "Your show starts", NC_SAY, wallSmall() ? "AGAIN..." : "by itself", NC_SAY, 5000);
  else if (broken) noticeScreen(wallSmall() ? "CAN'T PLAY" : "Can't play this", NC_BAD, wallSmall() ? "SEND YOUR" : "Send your show", NC_DO, wallSmall() ? "SHOW AGAIN" : "again from the app", NC_DO, 5000);
  else { panel->clearScreen(); shownValid = false; waitMs(1000); }
}
