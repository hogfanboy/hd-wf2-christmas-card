// ---------- The daily check-in ----------
// Once a day, and a few minutes after a start, the card says that it is running, so the maker can see which cards are in
// use and whether they are up to date. It sends five things and nothing else:
//   id (the last 6 digits of the MAC), board ("wf2"), software version, panels ("p2.5 1x1"), crashes over the card's life.
// Never the name, WiFi, address, town, pictures or messages. The switch in the app (Settings > Daily health report) leaves out
// the id, and then also the panels and crashes: only board and software are sent, so the maker can count the card but
// not tell which one it is. Such a card sends once per calendar day at most (NVS "ckday"), or restarts would be counted twice.
//
// It goes to a private Google Sheet (tools/card-log/). The address isn't in the firmware: it is the one line of
// docs/checkin.txt on the website, so it can be moved or switched off (any other text) for every card without an update.
// Normally the background task sends it while another screen plays (wxfetch.ino).
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include "google_ca.h"
int checkinCode = 0;                             // the last answer: 200/302 = arrived, 1 = switched off on the website, below 0 = failed
static int checkinNew = 0;                       // the task's answer, until the loop takes it over
static uint32_t checkinOkAt = 0, checkinTryAt = 0;   // 0 = not since the start
static bool checkinSoon = false;                 // just switched on: don't wait
static const uint32_t CHECKIN_FIRST = 5UL * 60 * 1000, CHECKIN_EVERY = 24UL * 3600 * 1000, CHECKIN_RETRY = 3600UL * 1000;
static const uint32_t CHECKIN_ROOM = 75000;      // free bytes it wants before the player lends its part (wxfetch.ino): it takes about 80 KB with its task

static int checkinDay = -1;                      // without the id: the day of the year it last arrived (kept in NVS, net.ino)
static int checkinToday() { time_t t = time(nullptr); struct tm lt; localtime_r(&t, &lt); return lt.tm_yday; }
void checkinAgain() { checkinOkAt = checkinTryAt = 0; checkinSoon = true; }
bool checkinDue() {
  if (WiFi.status() != WL_CONNECTED || !timeValid()) return false;   // checking the certificates needs the date
  if (!checkinSoon && millis() < CHECKIN_FIRST && !checkinOkAt) return false;
  if (!checkIn) {
    if (checkinDay == checkinToday()) return false;
  } else if (checkinOkAt && millis() - checkinOkAt < CHECKIN_EVERY) return false;
  return !(checkinTryAt && millis() - checkinTryAt < CHECKIN_RETRY);
}
void checkinGet() {                              // runs in the task
  checkinNew = -1;
  String to;
  if (!siteFetch("checkin.txt", to, 300)) return;
  to.trim();
  if (!to.startsWith("https://script.google.com/macros/s/")) { checkinNew = 1; return; }
  uint8_t mac[6]; WiFi.macAddress(mac);
  char body[160];
  if (!checkIn) snprintf(body, sizeof(body), "board=" BOARD_NAME "&fw=%s", FW_VERSION);
  else snprintf(body, sizeof(body), "id=%02x%02x%02x&board=" BOARD_NAME "&fw=%s&panels=%s+%ux%u&crashes=%u", mac[3], mac[4], mac[5], FW_VERSION,
           wall.kind == WALL_P5 ? "p5" : "p2.5", wall.cols, wall.rows, (unsigned)lifeCrashes);
  WiFiClientSecure tls;
  tls.setCACert(GOOGLE_CA);
  tls.setHandshakeTimeout(8);
  HTTPClient http;
  http.setConnectTimeout(5000);
  http.setTimeout(10000);                        // the sheet can take a few seconds
  const int g = gateOpen(to);
  if (g < 0 || !http.begin(tls, to)) return;
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");
  checkinNew = http.POST((uint8_t *)body, strlen(body)); gateDone(g, checkinNew);   // Google answers 302 to a page with the script's reply: not needed
  http.end();
}
void checkinTake() {                             // drawing loop
  checkinCode = checkinNew;
  checkinSoon = false;
  checkinTryAt = millis() | 1;
  if (checkinCode == 200 || checkinCode == 302 || checkinCode == 1) {
    checkinOkAt = checkinTryAt;
    if (!checkIn) { checkinDay = checkinToday(); checkinSave(); }
  }
  Serial.printf("Check-in: %d\n", checkinCode);
}
// A show with nothing but pictures, or one that fills the memory, never leaves the task a moment for this: it checks in at 3 am, where the update check
// stops the screen anyway.
void checkinNight() {
  if (checkinOkAt || holdPlayback || wxBusy() || !checkinDue()) return;
  time_t t = time(nullptr); struct tm lt; localtime_r(&t, &lt);
  uint8_t mac[6]; WiFi.macAddress(mac);
  if (lt.tm_hour != 3 || lt.tm_min < mac[5] % 50) return;
  playerFree();
  checkinGet();
  checkinTake();
  if (!playerAlloc()) { delay(200); ESP.restart(); }
}
