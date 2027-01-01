// ---------- Prices no older than 5 minutes ----------
// While the US stock market is open the card asks Yahoo itself for the prices of the show's own symbols, just before they come up:
// no account, nothing in between, so every copy of this project works by itself. The website's file (online.ino) still
// brings the names and the lines of the day, week and year; liveApply puts a newer price on top of them. No answer, or a
// price that isn't newer: the website's stays, so a broken service only means older prices, and they always say their time.
// A signed message can send the cards somewhere else for the same kind of answer (sites.ino stocks=); a line "@live<TAB>address" in
// the website's markets.txt only to an address the gate knows (gate.ino), "off" = nowhere.
// No website at all: the prices alone still make a screen (liveOnly), at any hour, every half hour.
static const char *const LIVE_URL = "https://query1.finance.yahoo.com/v8/finance/spark?range=1d&interval=1d&symbols=";
static const int LIVE_MAX = 20;                  // symbols in one request; Yahoo refuses more
static const uint32_t LIVE_EVERY = 200UL * 1000, LIVE_REST = 30UL * 60 * 1000;   // (wxService: once a round at most) LIVE_REST: a holiday, or it keeps failing
static const uint32_t LIVE_ROOM = 84UL * 1024;   // free memory it takes to start (no PSRAM): these prices can wait, the card must not run dry

static struct {
  std::vector<LiveQ> q; String want, url = LIVE_URL;
  uint32_t asked = 0, time = 0, oks = 0, bad = 0, noRoom = 0;   // asked: millis() of the last answer or failure; time: the newest price's
  int code = 0; uint8_t row = 0;                 // code: of the last request; row: failures in a row
} live;
static std::vector<LiveQ> liveNew;               // the task's answer, until the loop takes it over
static int liveCode = 0;

// New York's calendar and clock (the stock exchange's), whatever the card's time zone is.
static struct tm nyTime(time_t t) {
  struct tm u; time_t e = t - 5 * 3600; gmtime_r(&e, &u);
  const int sun = u.tm_mday - u.tm_wday;         // the last Sunday's date
  if ((u.tm_mon > 2 && u.tm_mon < 10) || (u.tm_mon == 2 && sun >= 8) || (u.tm_mon == 10 && sun < 1)) { e += 3600; gmtime_r(&e, &u); }
  return u;
}
static int nyMinute(const struct tm &t) { return t.tm_hour * 60 + t.tm_min; }
static const int NY_OPEN = 9 * 60 + 30, NY_CLOSE = 16 * 60;

void liveFrom(const String &url) { live.url = url.length() ? url : stocksAt(); live.url.trim(); }
bool liveDue() {
  if (WiFi.status() != WL_CONNECTED || !timeValid() || !live.url.startsWith("http")) return false;
  const struct tm n = nyTime(time(nullptr)); const int m = nyMinute(n);
  const bool shut = n.tm_wday < 1 || n.tm_wday > 5 || m <= NY_OPEN || m > NY_CLOSE + 15;   // a little longer, for the closing prices
  if (shut && !marketGone()) return false;
  if (!live.asked || (live.want != marketSyms() && !live.row)) return true;
  const bool rest = shut || live.row >= 3 || (!live.row && time(nullptr) - (time_t)live.time > 45 * 60);
  return millis() - live.asked >= (rest ? LIVE_REST : LIVE_EVERY);
}
// One symbol's part of the answer: {"AAPL":{"timestamp":[179..],"symbol":"AAPL","chartPreviousClose":345.67,"close":[344.54],..},..}
// The order of the fields changes from answer to answer. fulldayChange belongs to another price: not used.
static bool liveRead(const String &b, const String &sym, LiveQ &q) {
  const int s = b.indexOf("\"symbol\":\"" + sym + "\""); if (s < 0) return false;
  const int from = b.lastIndexOf('{', s), to = b.indexOf('}', s); if (from < 0 || to < 0) return false;
  const String o = b.substring(from, to);
  const int t = o.indexOf("\"timestamp\":["), c = o.indexOf("\"close\":["), p = o.indexOf("\"chartPreviousClose\":");
  if (t < 0 || c < 0 || p < 0) return false;
  strlcpy(q.sym, sym.c_str(), sizeof(q.sym));
  q.at = strtoul(o.c_str() + t + 13, nullptr, 10); q.price = atof(o.c_str() + c + 9); q.prev = atof(o.c_str() + p + 21);
  return q.at > 1700000000UL && q.price > 0 && q.prev > 0;
}
void liveGet() {                                 // runs in the task, after marketAsked()
  liveNew.clear(); liveCode = 0;
  if (!HAS_PSRAM && ESP.getFreeHeap() < LIVE_ROOM) return;
  std::vector<String> syms;
  for (int a = 1; a < (int)marketWant.length();) {
    int e = marketWant.indexOf(',', a); if (e < 0) e = marketWant.length();
    const String s = marketWant.substring(a, e); a = e + 1;
    if (s.length() && s.length() < sizeof(LiveQ::sym) && std::find(syms.begin(), syms.end(), s) == syms.end()) syms.push_back(s);
  }
  if (syms.empty()) return;
  liveNew.reserve(syms.size());
  const uint32_t t0 = millis(); const unsigned before = ESP.getFreeHeap();
  {
    WiFiClientSecure tls; WiFiClient tcp;
    const bool secure = live.url.startsWith("https:");
    String hold;
    if (secure) { tls.setCACert(live.url.indexOf(".yahoo.com/") > 0 ? QUOTE_CA : siteCa(live.url, hold)); tls.setHandshakeTimeout(8); }
    HTTPClient http;
    http.setConnectTimeout(5000);
    http.setTimeout(6000);
    for (size_t i = 0; i < syms.size(); i += LIVE_MAX) {
      const size_t end = std::min(syms.size(), i + LIVE_MAX);
      String u = live.url;
      for (size_t k = i; k < end; k++) { String s = syms[k]; s.replace("^", "%5E"); s.replace("=", "%3D"); if (k > i) u += ','; u += s; }
      // The second request goes over the same connection: another handshake would be another dip in the free memory.
      const int g = gateOpen(u); if (g < 0) { liveCode = -1; break; }
      if (!(i ? http.setURL(u.substring(u.indexOf('/', 8))) : http.begin(secure ? (WiFiClient &)tls : tcp, u))) { liveCode = -1; break; }
      liveCode = http.GET(); gateDone(g, liveCode);
      if (liveCode < 0 && secure) { char why[64]; const int e = tls.lastError(why, sizeof(why)); if (e) liveCode = e; }   // -32512: no memory for the connection
      if (liveCode != 200 || http.getSize() > 12000) break;
      const String body = http.getString();
      LiveQ q; for (size_t k = i; k < end; k++) if (liveRead(body, syms[k], q)) liveNew.push_back(q);
    }
    http.end();
  }
  Serial.printf("Live prices: %d, %u of %u, %u ms, heap before %u\n", liveCode, (unsigned)liveNew.size(), (unsigned)syms.size(), (unsigned)(millis() - t0), before);
}
void liveTake() {
  live.asked = millis() | 1; live.code = liveCode;
  if (liveNew.size()) {
    live.q.swap(liveNew); live.want = marketWant; live.row = 0; live.oks++; live.time = 0;
    for (const LiveQ &q : live.q) live.time = std::max(live.time, q.at);
  } else if (!liveCode) live.noRoom++;
  else { live.bad++; if (live.row < 255) live.row++; }
  std::vector<LiveQ>().swap(liveNew);
}
static float liveNum(String s) { s.replace(",", ""); return s.toFloat(); }   // "+1,234.50"
// A stock the website said nothing about: name and price from the live prices alone. false = no price either.
bool liveOnly(const String &sym, StkQ &q) {
  static const char *const N[][2] = {{"^GSPC", "S&P 500"}, {"^DJI", "DOW"}, {"^IXIC", "NASDAQ"}, {"^RUT", "RUSSELL 2000"}, {"GC=F", "GOLD"}, {"CL=F", "OIL"}, {"BTC-USD", "BITCOIN"}, {"ETH-USD", "ETHEREUM"}};
  q = StkQ(); q.name = sym;
  for (auto &n : N) if (sym == n[0]) q.name = n[1];
  q.price = "1"; q.chg = "+0"; q.at = 1;         // liveApply puts everything in
  liveApply(sym, q);
  return q.at > 1;
}
// Puts the newer price into what the website sent for this symbol: the numbers, the time, and the day's line goes on to it.
void liveApply(const String &sym, StkQ &q) {
  const LiveQ *l = nullptr;
  for (const LiveQ &k : live.q) if (sym == k.sym) l = &k;
  if (!l || !q.at || (time_t)l->at <= q.at) return;
  const float old = liveNum(q.price), oldPrev = old - liveNum(q.chg), d = l->price - l->prev;
  if (old <= 0) return;
  const struct tm a = nyTime(q.at), b = nyTime(l->at);
  const bool newDay = a.tm_yday != b.tm_yday || fabsf(l->prev - oldPrev) > l->prev * 0.001f;
  const int dec = l->price >= 1000 ? 0 : 2;
  q.p = d / l->prev * 100; q.up = d >= 0;
  q.price = withCommas(String(l->price, dec));
  q.chg = String(q.up ? "+" : "-") + withCommas(String(fabsf(d), dec)); q.pct = String(q.up ? "+" : "-") + String(fabsf(q.p), 2) + "%";
  if (sym.indexOf('=') < 0 && !sym.endsWith("-USD")) {   // (gold, oil and Bitcoin trade around the clock)
    const int m = nyMinute(b);
    q.closed = m >= NY_CLOSE; q.part = q.closed ? 100 : constrain((m - NY_OPEN) * 100 / (NY_CLOSE - NY_OPEN), 1, 100);
  }
  if (newDay) {                                  // the website still has the day before: from the close to now, until its next file
    q.prev = q.v[0] = d > 0 ? 0 : d < 0 ? 63 : 31; q.v[1] = 63 - q.v[0]; q.n = 2; q.more = false;
  } else {
    if (q.more) { q.wk = ((1 + q.wk / 100) * l->price / old - 1) * 100; q.yt = ((1 + q.yt / 100) * l->price / old - 1) * 100; }
    if (q.n > 1 && q.span[0] > 0) {
      const float v = q.v[q.n - 1] + (l->price - old) / old * 100 / q.span[0] * 63;
      const float lo = std::min(0.f, v), k = 63 / (std::max(63.f, v) - lo);   // a new high or low of the day: the rest moves closer together
      if (k < 1) { for (int i = 0; i < q.n; i++) q.v[i] = lroundf((q.v[i] - lo) * k); q.prev = lroundf((q.prev - lo) * k); q.span[0] /= k; }
      if (q.n == sizeof(q.v)) q.n--;
      q.v[q.n++] = constrain(lroundf((v - lo) * k), 0L, 63L);
    }
  }
  q.at = l->at;
}
