// ---------- Radar (a weather screen: the last hour of rain or snow gliding over a map with home and the cities on it) ----------
// Only plays when rain or snow is on the way (weather.ino: same test as the "rain on the way" screen).
// Radar: RainViewer free API over plain http (no TLS memory): api.rainviewer.com/public/weather-maps.json lists the last
// 2 hours (13 pictures, 10 min apart); one 256x256 tile per picture (color scheme 2). Range = the LED's map zoom: 7 close,
// 6 normal, 5 wide, 4 regional (item rzoom; 0 = Auto); the tile is zoom + 1 shrunk 2:1, except close (zoom 7 = the free
// tier's maximum, used 1:1). Home sits right of the middle (RD_HX) because weather mostly comes from the west. Personal
// use, credit "RainViewer" (on the page), 100 requests/min per IP.
// Loading: the background task (wxfetch.ino, core 0) runs rdLoad() while other screens play. It only writes to its own RdJob
// and to new files in /rdr (4 KB a picture, one of 15 levels per LED in 4 bits, named by time, range and town); between
// screens the drawing loop takes the result over (rdTake) and removes the files nobody needs. The old pictures, and the old
// range, play until the new ones are complete, so the "RADAR" screen mostly shows after a restart. Memory: ~46 KB in pieces
// of 5 KB or less (png_rows.h), from what the player lends out (playerLend), so it never loads next to a picture or video.
// Map: the page draws it when the show is sent (web/app/3-weather.js buildRadarMap): /gifs/radar.map, radar2.map ... one per
// town and range: "PJRM", float lat, float lon, uint8 zoom, uint8 RD_HX, 2 spare bytes, then one class per LED row by row:
// 0 land, 1 water, 2 shore, 4 state line, 6 country line, 7 city dot, 8 city name, 9 black around those. (3 and 5 were roads
// and county lines before 1.2.1: not drawn any more.)
static const uint16_t RD_STEP_MS = 850, RD_HOLD_MS = 2500;   // ms per 10 minutes of radar, how long "now" stays
static const uint8_t RD_MIN_ALPHA = 96;         // fainter radar stays map
static const uint8_t RD_HX = 85;                // home's column (home row = H / 2)
static const uint8_t RD_LOOK_HX = 170;          // home's column in the Auto look's tile (map zoom 5, home in the regional picture's place)
static const size_t RD_FRAME = W * H / 2;
static const uint32_t RD_ASK = 5UL * 60 * 1000; // new pictures are asked for this often
static const uint32_t RD_OLD = 25 * 60;         // seconds: older radar isn't "now" any more
static const uint32_t RD_C_MAP[10] = {0, 0x001440, 0x0050B4, 0, 0x3A3A3A, 0, 0x6A6A6A, 0xFFFFFF, 0xA8A8A8, 0},
                      RD_C_SHORE_WET = 0x3C8CFF, RD_C_TEXT = 0xA8A8A8, RD_C_NOW = 0xFFC83C, RD_C_BAR = 0x282828, RD_C_PIN = 0xFF1E00;
// RainViewer "Universal Blue" levels (rainviewer.com/files/rainviewer_api_colors_table.csv): the tile color each
// level is matched by, and the LED color it is shown in. 0 = none, 1-10 rain, 11-15 snow.
static const uint32_t RD_MATCH[16] = {0, 0xDED097, 0x6CD1EB, 0x00A3E0, 0x005A8C, 0xFFE000, 0xFF9500, 0xEB2800, 0x8F0000,
                                      0xFF78FF, 0xFFFFFF, 0xC7FFFF, 0x98D8FF, 0x5895FF, 0x2262FF, 0x0000FF};
static const uint32_t RD_LED[16] = {0, 0x003C00, 0x006400, 0x009600, 0x00DC00, 0xFFDC00, 0xFF8C00, 0xFF1E00, 0xB40000,
                                    0xFF00C8, 0xFFFFFF, 0x28324A, 0x5A7096, 0x96B4DC, 0xD2E6FF, 0xFFFFFF};
static RdSet rdSets[3];                         // what is on the flash: a town at one range each
static RdTown rdTowns[3];                       // what the show's weather items ask for
RdStat rdStat;                                  // for /api/info
volatile bool rdLoading = false;                // rdLoad() is at work
volatile bool rdShowing = false;                // the radar screen has its pictures in memory (wxfetch.ino)

static inline uint8_t rdAt(const uint8_t *f, int i) { return (f[i >> 1] >> ((~i & 1) * 4)) & 15; }
static inline void rdPut(uint8_t *f, int i, uint8_t v) { const int s = (~i & 1) * 4; f[i >> 1] = (f[i >> 1] & ~(15 << s)) | v << s; }
static inline int rdQ(uint8_t lv) { return lv > 10 ? lv - 10 : lv; }   // how hard, rain or snow
static uint16_t rdHash(float lat, float lon) { return (uint32_t)(lroundf(lat * 1e4f) * 31 + lroundf(lon * 1e4f)) * 2654435761u >> 16; }
// /rdr/<time>-<range><town>.bin; range 's' = the Auto look (all around home, zoom 5)
static String rdFile(uint32_t t, char z, uint16_t town) { char s[40]; snprintf(s, sizeof(s), "/rdr/%lu-%c%04x.bin", (unsigned long)t, z, town); return s; }
static bool rdRead(const String &name, uint8_t *to) {
  File f = LittleFS.open(name, "r");
  const bool ok = f && f.size() == RD_FRAME && f.read(to, RD_FRAME) == RD_FRAME;
  if (f) f.close();
  return ok;
}
static bool rdWrite(const String &name, const uint8_t *from) {
  File f = LittleFS.open(name, "w");
  const bool ok = f && f.write(from, RD_FRAME) == RD_FRAME;
  if (f) f.close();
  if (!ok) LittleFS.remove(name);
  return ok;
}

// ---- Loading (runs in the background task: nothing here may touch the screen or rdSets / rdTowns) ----
static uint8_t rdLevel(uint8_t r, uint8_t g, uint8_t b) {
  uint8_t best = 1; uint32_t bd = UINT32_MAX;
  for (uint8_t i = 1; i < 16; i++) {
    int dr = (int)(RD_MATCH[i] >> 16) - r, dg = (int)((RD_MATCH[i] >> 8) & 255) - g, db = (int)(RD_MATCH[i] & 255) - b;
    uint32_t d = dr * dr + dg * dg + db * db;
    if (d < bd) { bd = d; best = i; }
  }
  return best;
}
// A tile's part that becomes a picture: from pixel x0, y0, f x f pixels per LED (the strongest one counts).
static bool rdTileRow(void *ctx, const PngInfo &p, int y, const uint8_t *row) {
  RdTile &t = *(RdTile *)ctx;
  uint8_t lv[256], c[4]; uint32_t last = 0; uint8_t lastLv = 0;
  bool more = false;
  for (auto &v : t.cut) if (v.to) more |= y < v.y0 + v.f * H - 1;
  for (int x = 0; x < p.w; x++) {
    pngPixel(p, row, x, c);
    if (c[3] < RD_MIN_ALPHA) { lv[x] = 0; continue; }
    const uint32_t k = 1u << 24 | c[0] << 16 | c[1] << 8 | c[2];
    if (k != last) { last = k; lastLv = rdLevel(c[0], c[1], c[2]); }
    lv[x] = lastLv;
  }
  for (auto &v : t.cut) {
    const int Y = y - v.y0;
    if (!v.to || Y < 0 || Y >= v.f * H) continue;
    for (int X = 0; X < W; X++) for (int k = 0; k < v.f; k++) {
      const int x = v.x0 + X * v.f + k, i = Y / v.f * W + X;
      if (x >= 0 && x < p.w && lv[x] > rdAt(v.to, i)) rdPut(v.to, i, lv[x]);
    }
  }
  return more;
}
static int rdNetRead(void *ctx, uint8_t *to, int n) {
  RdTile &t = *(RdTile *)ctx;
  n = std::min<int>(n, t.left);
  for (uint32_t t0 = millis(); n > 0 && !*t.stop && millis() - t0 < 5000; delay(2)) {
    const int have = t.net->available();
    if (have > 0) { const int got = t.net->read(to, std::min(n, have)); if (got > 0) { t.left -= got; return got; } }
    else if (!t.net->connected()) break;
  }
  return 0;
}
// Lone LEDs of light rain are noise.
static void rdClean(uint8_t *f) {
  uint8_t up[W] = {}, me[W], dn[W];
  for (int x = 0; x < W; x++) me[x] = rdAt(f, x);
  for (int y = 0; y < H; y++) {
    for (int x = 0; x < W; x++) dn[x] = y < H - 1 ? rdAt(f, (y + 1) * W + x) : 0;
    for (int x = 0; x < W; x++) {
      const uint8_t v = me[x];
      if (!v || (v > 3 && v < 11) || v > 12) continue;
      int n = -1;
      for (int i = std::max(0, x - 1); i <= std::min(W - 1, x + 1); i++) n += (up[i] > 0) + (me[i] > 0) + (dn[i] > 0);
      if (n < 3) rdPut(f, y * W + x, 0);
    }
    memcpy(up, me, W); memcpy(me, dn, W);
  }
}
// Downloads one tile around lat, lon and hands its rows to row().
static int rdFetch(RdTile &t, const char *path, float lat, float lon, uint8_t zoom, volatile bool *stop, PngRow row) {
  char url[160];
  snprintf(url, sizeof(url), "http://tilecache.rainviewer.com%s/256/%u/%.4f/%.4f/2/0_1.png", path, (unsigned)zoom, lat, lon);
  const uint32_t t0 = millis();
  HTTPClient http; http.setConnectTimeout(4000); http.setTimeout(5000); http.setReuse(false);
  int code = -1, len = 0, res = PNG_ROWS_BAD;
  const int g = gateOpen(url);
  if (g >= 0 && http.begin(url)) {
    code = http.GET(); gateDone(g, code); len = http.getSize();
    if (code == 200 && len > 0) { t.net = http.getStreamPtr(); t.left = len; t.stop = stop; res = pngRows(rdNetRead, &t, row, &t); }
    http.end();
  }
  Serial.printf("  radar tile, zoom %u: HTTP %d, %d B, %u ms%s\n", (unsigned)zoom, code, len, (unsigned)(millis() - t0),
                res == PNG_ROWS_OK ? "" : res == PNG_ROWS_MEMORY ? " NO MEMORY" : " FAILED");
  return res;
}
// One tile into the cuts of t. lat, lon = the tile's middle.
static bool rdTile(RdJob &j, RdTile &t, const char *path, float lat, float lon, uint8_t zoom) {
  for (auto &c : t.cut) if (c.to) memset(c.to, 0, RD_FRAME);
  const bool ok = rdFetch(t, path, lat, lon, zoom, &j.stop, rdTileRow) == PNG_ROWS_OK;
  if (ok) for (auto &c : t.cut) if (c.to) rdClean(c.to);
  return ok;
}
static String rdList() {                          // the list of pictures (~1.5 KB), "" = no answer
  HTTPClient http; http.setConnectTimeout(4000); http.setTimeout(5000);
  String body; int code = -1;
  const String url = "http://api.rainviewer.com/public/weather-maps.json";
  const int g = gateOpen(url);
  if (g >= 0 && http.begin(url)) { code = http.GET(); gateDone(g, code); if (code == 200) body = http.getString(); http.end(); }
  if (code != 200) Serial.printf("Radar list: HTTP %d\n", code);
  return body;
}
// Is there rain or snow within 3 miles (5 km) of home on the newest picture? 1 = yes, 0 = no, -1 = can't say. For the now screen
// (forecastGet), which only asks when the forecast or the airport has rain or snow: two small downloads, 35 KB for a moment.
// Echoes from about 5 dBZ on count (RD_MIN_ALPHA; compared with NOAA's own radar on 2027-01-01). Copy in 3-weather.js (radarNear).
static const int RD_NEAR_KM = 5;
static const uint32_t RD_NEAR_ROOM = 65000;       // free memory it takes on a board without PSRAM
struct RdNear : RdTile { int r = 0; bool wet = false; };
static bool rdNearRow(void *ctx, const PngInfo &p, int y, const uint8_t *row) {
  RdNear &n = *(RdNear *)(RdTile *)ctx;
  const int dy = y - 128; uint8_t c[4];
  for (int x = 128 - n.r; abs(dy) <= n.r && x <= 128 + n.r && x < p.w && !n.wet; x++) {
    if ((x - 128) * (x - 128) + dy * dy > n.r * n.r) continue;
    pngPixel(p, row, x, c);
    n.wet = c[3] >= RD_MIN_ALPHA;
  }
  return !n.wet && dy < n.r;                       // the rest of the picture isn't needed
}
int rdNear(float lat, float lon, volatile bool *stop) {
  if (!timeValid() || (!HAS_PSRAM && ESP.getFreeHeap() < RD_NEAR_ROOM)) return -1;
  String path; uint32_t at = 0;
  {
    const String body = rdList();
    const int past = body.indexOf("\"past\""), end = body.indexOf(']', past);
    const int t = past < 0 || end < 0 ? -1 : body.lastIndexOf("\"time\":", end), q = t < past ? -1 : body.indexOf("\"path\":\"", t);
    if (t < past || q < 0 || q > end) return -1;
    at = body.substring(t + 7).toInt(); path = body.substring(q + 8, body.indexOf('"', q + 8));
  }
  if (labs((long)(time(nullptr) - at)) > (long)RD_OLD) return -1;
  RdNear n; n.r = lroundf(RD_NEAR_KM / (40075.0f * cosf(lat * 0.01745f) / (256 << 7)));   // pixels at zoom 7
  return rdFetch(n, path.c_str(), lat, lon, 7, stop, rdNearRow) == PNG_ROWS_OK ? n.wet : -1;
}
// How far off picture b is from a moved by dx, dy (step 2 = every second LED both ways; 99 = too little left to compare).
static float rdOff(const uint8_t *a, const uint8_t *b, int dx, int dy, int step) {
  const int x0 = std::max(0, dx), x1 = std::min(W, W + dx), y0 = std::max(0, dy), y1 = std::min(H, H + dy);
  if ((x1 - x0) * (y1 - y0) < 2000) return 99;
  uint32_t sum = 0, n = 0;
  for (int y = y0; y < y1; y += step) for (int x = x0; x < x1; x += step, n++)
    sum += abs(rdQ(rdAt(a, (y - dy) * W + x - dx)) - rdQ(rdAt(b, y * W + x)));
  return (float)sum / n;
}
// Which way the rain went between pictures: one shift for all pairs (r = how far to look), then the best one near it for each.
// pair(i, a, b) reads the two pictures of pair i.
static bool rdMotion(RdJob &j, int pairs, int r, uint8_t *a, uint8_t *b, int8_t (*v)[2], const RdPair &pair) {
  const int n = r + 1;                             // steps of 2
  float *sum = (float *)calloc(n * n, sizeof(float));
  if (!sum) return false;
  for (int i = 0; i < pairs && !j.stop; i++) {
    if (!pair(i, a, b)) { free(sum); return false; }
    for (int k = 0; k < n * n; k++) { sum[k] += rdOff(a, b, k % n * 2 - r, k / n * 2 - r, 2); if (k % n == 0) delay(1); }
  }
  int gx = 0, gy = 0; float best = 1e9f;
  for (int k = 0; k < n * n; k++) {
    const int dx = k % n * 2 - r, dy = k / n * 2 - r;
    const float c = sum[k] + 0.002f * (abs(dx) + abs(dy));
    if (c < best) { best = c; gx = dx; gy = dy; }
  }
  free(sum);
  for (int i = 0; i < pairs && !j.stop; i++) {
    if (pairs > 1 && !pair(i, a, b)) return false;
    best = 1e9f;
    for (int dy = gy - 2; dy <= gy + 2; dy++) for (int dx = gx - 2; dx <= gx + 2; dx++) {
      const float c = rdOff(a, b, dx, dy, 1) + 0.0005f * (abs(dx - gx) + abs(dy - gy));
      if (c < best) { best = c; v[i][0] = dx; v[i][1] = dy; }
    }
    delay(1);
  }
  return !j.stop;
}
// Auto: the closest range that still tells the story. s = zoom 5 around home now, reg = regional now (one tile gives both);
// vx, vy = how the rain moves there, LEDs per minute; prev = the range so far (0 = none), again = looks in a row that wanted
// another one. A range fits when rain covers 3-55% of it, rain that is 45 minutes away is in it, and so is heavy rain that will
// pass within ~12 miles in the next 2 hours. Else regional; nothing around = normal. A change waits for 3 looks
// (30 minutes) as long as the old range still about fits. Tried on 77 hours of real radar: a change every hour and a half.
static uint8_t rdPick(const uint8_t *s, const uint8_t *reg, float vx, float vy, uint8_t prev, uint8_t &again) {
  float cov[8] = {}, most = 0; int heavy = 0, outside[8] = {};
  for (uint8_t z = 5; z <= 7; z++) {               // each range's part of the zoom 5 picture
    const int k = z - 5, x0 = RD_HX - (RD_HX >> k), x1 = RD_HX + ((W - RD_HX) >> k), y0 = H / 2 - ((H / 2) >> k), y1 = H / 2 + ((H / 2) >> k);
    int n = 0;
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) n += rdAt(s, y * W + x) >= 2;
    cov[z] = (float)n / ((x1 - x0) * (y1 - y0));
  }
  { int n = 0; for (int i = 0; i < W * H; i++) n += rdAt(reg, i) >= 2; cov[4] = (float)n / (W * H); }
  for (uint8_t z = 4; z <= 7; z++) most = std::max(most, cov[z]);
  const float vv = vx * vx + vy * vy;
  for (int i = 0; i < W * H; i++) {
    const uint8_t lv = rdAt(s, i);
    if (lv < 5 || (lv > 10 && lv < 14)) continue;  // yellow or worse, or heavy snow
    const float x = i % W - RD_HX, y = i / W - H / 2, t = vv > 0 ? constrain(-(x * vx + y * vy) / vv, 0.0f, 120.0f) : 0, cx = x + vx * t, cy = y + vy * t;
    if (cx * cx + cy * cy >= 25) continue;
    heavy++;
    for (uint8_t z = 5; z <= 7; z++) { const int k = 1 << (z - 5); if (x * k < 1 - RD_HX || x * k > W - 2 - RD_HX || y * k < 1 - H / 2 || y * k > H / 2 - 2) outside[z]++; }
  }
  auto fits = [&](uint8_t z, bool loose) {
    if ((z > 4 && cov[z] > (loose ? 0.65f : 0.55f)) || cov[z] < (loose ? 0.015f : 0.03f)) return false;
    const float k = 1 << (z > 5 ? z - 5 : 0), m = loose ? 30 : 45;
    if (z > 5 && most < 0.9f && (fabsf(vy * m * k) > 31 || vx * m * k < -41 || vx * m * k > 84)) return false;
    return !(z > 4 && heavy && outside[z] > (loose ? 0.10f : 0.02f) * heavy);
  };
  uint8_t best = 0;
  for (uint8_t z = 7; z >= 4 && !best; z--) if (fits(z, false)) best = z;
  if (!best) best = most < 0.03f ? 6 : 4;
  again = prev && best != prev ? again + 1 : 0;
  if (prev && prev != best && again < 3 && fits(prev, true)) best = prev;
  if (best != prev) again = 0;
  return best;
}
// The middle of the picture for home at (RD_HX, H / 2) on LED zoom z (same as the page's radarView).
static float rdCenterLon(float lon, uint8_t z) { return lon - (RD_HX - W / 2) * 360.0f / (256.0f * (1 << z)); }
static bool rdLook(RdJob &j, uint32_t t, uint32_t t0, const char *path, const char *path0, uint8_t *a, uint8_t *b) {
  const float mid = rdCenterLon(j.town.lon, 4);
  const uint16_t h = rdHash(j.town.lat, j.town.lon);
  RdTile tile;
  const int x0 = RD_LOOK_HX - RD_HX, y0 = 128 - H / 2;
  if (!LittleFS.exists(rdFile(t0, 's', h))) {      // half an hour ago: from an earlier look, or fetched the first time
    tile.cut[0] = {a, x0, y0, 1};
    if (t0 != t && !(rdTile(j, tile, path0, j.town.lat, mid, 5) && rdWrite(rdFile(t0, 's', h), a))) return false;
  }
  tile.cut[0] = {a, x0, y0, 1}; tile.cut[1] = {b, 0, 128 - H, 2};
  if (!rdTile(j, tile, path, j.town.lat, mid, 5) || !rdWrite(rdFile(t, 's', h), a)) return false;
  // the rain's way first needs both pictures, and the regional one after it: on the flash meanwhile
  const String reg = rdFile(t, 'r', h);
  int8_t v[1][2] = {};
  const float mins = t > t0 ? (t - t0) / 60.0f : 30;
  if (t0 != t && (!rdWrite(reg, b) || !rdMotion(j, 1, 26, b, a, v, [&](int, uint8_t *p, uint8_t *q) { return rdRead(rdFile(t0, 's', h), p) && rdRead(rdFile(t, 's', h), q); }) || !rdRead(reg, b))) { LittleFS.remove(reg); return false; }
  LittleFS.remove(reg);
  if (t - j.town.lookT > 3600) { j.town.want = 0; j.town.again = 0; }   // the last look is too long ago to hold on to
  const uint8_t was = j.town.want;
  j.town.want = rdPick(a, b, v[0][0] / mins, v[0][1] / mins, was, j.town.again);
  j.town.lookT = t;
  Serial.printf("  radar Auto: range %u (was %u), rain moves %d, %d in %d min\n", j.town.want, was, v[0][0], v[0][1], (int)mins);
  return true;
}
// Brings one town's pictures up to date. j.out = what is on the flash after it, j.town = with the new range and times.
void rdLoad(RdJob &j) {
  rdStat.gapMs = 0; rdLoading = true;
  rdLoadAll(j);
  rdLoading = false;
}
static void rdLoadAll(RdJob &j) {
  const uint32_t start = millis();
  RdTown &tw = j.town;
  j.ok = false; j.out = RdSet();
  // the list (~1.5 KB)
  uint32_t times[RD_NF]; String paths[RD_NF]; int n = 0;
  {
    const String body = rdList();
    int past = body.indexOf("\"past\""), end = body.indexOf(']', past);
    if (past < 0 || end < 0) return;
    for (int p = past;;) {
      int t = body.indexOf("\"time\":", p); if (t < 0 || t > end) break;
      int q = body.indexOf("\"path\":\"", t); if (q < 0 || q > end) break;
      if (n == RD_NF) { for (int i = 1; i < n; i++) { times[i - 1] = times[i]; paths[i - 1] = paths[i]; } n--; }   // the last ones
      times[n] = body.substring(t + 7).toInt(); paths[n] = body.substring(q + 8, body.indexOf('"', q + 8)); n++; p = q + 8;
    }
  }
  if (n < 2 || j.stop) return;
  LittleFS.mkdir("/rdr");
  uint8_t *a = (uint8_t *)malloc(RD_FRAME), *b = (uint8_t *)malloc(RD_FRAME);
  const uint16_t h = rdHash(tw.lat, tw.lon);
  stoFs = LittleFS.usedBytes();                    // (also for /api/info)
  const bool room = LittleFS.totalBytes() - stoFs > (RD_NF + 4) * 4096 + 32768;
  if (!room) Serial.println("Radar: storage full");
  const int half = std::max(0, n - 4);             // the picture from 30 minutes ago
  bool ok = a && b && room;
  if (ok && !tw.rz && tw.lookT != times[n - 1]) ok = rdLook(j, times[n - 1], times[half], paths[n - 1].c_str(), paths[half].c_str(), a, b);
  const uint8_t z = tw.rz ? tw.rz : tw.want;
  RdSet &o = j.out;
  int got = 0, first = n;
  if (ok) {
    o.lat = tw.lat; o.lon = tw.lon; o.z = z;
    for (int i = n - 1; i >= 0 && !j.stop; i--) {  // the newest first: what is there is always in one piece up to now
      const String name = rdFile(times[i], '0' + z, h);
      if (!LittleFS.exists(name)) {
        RdTile tile; const int f = z >= 7 ? 1 : 2;
        tile.cut[0] = {a, 128 - f * W / 2, 128 - f * H / 2, (uint8_t)f};
        if (!rdTile(j, tile, paths[i].c_str(), tw.lat, rdCenterLon(tw.lon, z), std::min<uint8_t>(7, z + 1)) || !rdWrite(name, a)) break;   // trouble: later again
        got++;
      }
      first = i;
    }
    o.n = n - first;
    for (int i = 0; i < o.n; i++) o.t[i] = times[first + i];
    if (o.n > 1 && !rdMotion(j, o.n - 1, z >= 7 ? 24 : 14, a, b, o.v, [&](int i, uint8_t *p, uint8_t *q) { return rdRead(rdFile(o.t[i], '0' + z, h), p) && rdRead(rdFile(o.t[i + 1], '0' + z, h), q); })) memset(o.v, 0, sizeof(o.v));
    o.whole = first == 0 && !j.stop;
    j.ok = o.whole;
  }
  free(a); free(b);
  j.ms = millis() - start; j.got = got;
  Serial.printf("Radar: range %u, %u of %d pictures, %d new, %u ms%s\n", z, o.n, n, got, (unsigned)j.ms, j.stop ? ", stopped" : "");
}

// ---- Taking it over (drawing loop, between screens) ----
static bool rdSame(float a, float b) { return fabsf(a - b) < 0.0001f; }
static RdTown &rdTownFor(float lat, float lon, uint8_t rz) {
  RdTown *old = &rdTowns[0];
  for (auto &t : rdTowns) {
    if (t.used && rdSame(t.lat, lat) && rdSame(t.lon, lon) && t.rz == rz) { t.used = millis() | 1; return t; }
    if (!t.used || (old->used && (int32_t)(t.used - old->used) < 0)) old = &t;
  }
  *old = RdTown(); old->lat = lat; old->lon = lon; old->rz = rz; old->used = millis() | 1;
  return *old;
}
static RdSet *rdSetFor(const RdTown &t, uint8_t z) {
  for (auto &s : rdSets) if (z && s.n && s.z == z && rdSame(s.lat, t.lat) && rdSame(s.lon, t.lon)) return &s;
  return nullptr;
}
static bool rdFresh(const RdSet *s) { return s && s->n > 1 && (!timeValid() || (uint32_t)time(nullptr) < s->t[s->n - 1] + RD_OLD); }
// The pictures to play for this town: the range so far until the new one is complete. nullptr = none, or too old.
static const RdSet *rdReady(const RdTown &t) {
  RdSet *s = rdSetFor(t, t.z);
  if (rdFresh(s)) return s;
  s = rdSetFor(t, t.rz ? t.rz : t.want);
  return rdFresh(s) ? s : nullptr;
}
bool rdDue(float lat, float lon, uint8_t rz) {
  const RdTown &t = rdTownFor(lat, lon, rz);
  return !(t.at && millis() - t.at < RD_ASK) && !(t.failAt && millis() - t.failAt < RD_ASK);
}
void rdStart(RdJob &j, float lat, float lon, uint8_t rz) { j.town = rdTownFor(lat, lon, rz); }
void rdTake(const RdJob &j) {
  RdTown &t = rdTownFor(j.town.lat, j.town.lon, j.town.rz);
  const uint32_t now = millis() | 1;
  t.want = j.town.want; t.again = j.town.again; t.lookT = j.town.lookT;
  if (j.ok) { t.at = now; t.failAt = 0; t.z = j.out.z; } else if (!j.stop) t.failAt = now;   // stopped = the memory was needed: again soon
  if (j.out.n) {
    RdSet *s = rdSetFor(t, j.out.z);
    if (!s || j.out.whole || !rdFresh(s)) {
      if (!s) {                                    // a free place, else the one played longest ago (never this town's current range)
        const RdSet *keep = rdSetFor(t, t.z);
        for (auto &q : rdSets) if (&q != keep && (!s || !q.n || (s->n && (int32_t)(q.used - s->used) < 0))) s = &q;
      }
      *s = j.out; s->used = now;
    }
  }
  // files nobody needs any more
  std::vector<String> old;
  File dir = LittleFS.open("/rdr");
  if (dir && dir.isDirectory()) for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
    unsigned long ft = 0; char z = 0; unsigned h = 0; bool keep = false;
    if (siscanf(f.name(), "%lu-%c%4x", &ft, &z, &h) == 3) {
      for (auto &s : rdSets) if (s.n && z == '0' + s.z && h == rdHash(s.lat, s.lon)) for (int i = 0; i < s.n; i++) keep |= s.t[i] == ft;
      if (z == 's') for (auto &q : rdTowns) keep |= q.used && !q.rz && h == rdHash(q.lat, q.lon) && ft + 2400 > q.lookT;
    }
    if (!keep) old.push_back(String("/rdr/") + f.name());
  }
  if (dir) dir.close();
  for (auto &o : old) LittleFS.remove(o);
  rdStat.loadMs = j.ms; rdStat.got = j.got; rdStat.z = t.z;
}

// ---- Drawing ----
static uint16_t rdGlyph(char c) {                // 3x5 letters for the small labels
  static const char *chars = "0123456789:- .ABCDEFGHIJKLMNOPQRSTUVWXYZ";
  static const uint16_t bits[] = {
    0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7292, 0x7BEF, 0x7BCF, 0x0410, 0x01C0, 0x0000, 0x0002,
    0x2BED, 0x6BAE, 0x3923, 0x6B6E, 0x79A7, 0x79A4, 0x396B, 0x5BED, 0x7497, 0x126A, 0x5BAD, 0x4927, 0x5FED, 0x6B6D, 0x2B6A,
    0x6BA4, 0x2B73, 0x6BAD, 0x388E, 0x7492, 0x5B6F, 0x5B6A, 0x5BFD, 0x5AAD, 0x5A92, 0x72A7};
  const char *p = strchr(chars, toupper(c));
  return p && c ? bits[p - chars] : 0;
}
// M, N and W are wider than the others, to be readable. Returns the width; draws when c isn't -1.
static int rdText(const char *s, int x, int y, int32_t c) {
  static const uint8_t WIDE[3][5] = {{17, 27, 21, 17, 17}, {9, 13, 11, 9, 9}, {17, 17, 21, 27, 17}};
  const int x0 = x;
  for (; *s; s++) {
    const uint8_t *g = *s == 'M' ? WIDE[0] : *s == 'N' ? WIDE[1] : *s == 'W' ? WIDE[2] : nullptr;
    const int w = g ? (*s == 'N' ? 4 : 5) : *s == ' ' ? 2 : 3;
    const uint16_t b = g ? 0 : rdGlyph(*s);
    if (c >= 0) for (int j = 0; j < 5; j++) for (int i = 0; i < w; i++)
      if (g ? g[j] >> (w - 1 - i) & 1 : *s != ' ' && (b & (0x4000 >> (j * 3 + i)))) px(x + i, y + j, c);
    x += w + 1;
  }
  return x - x0 - 1;
}
static void rdBox(int x0, int y0, int x1, int y1, uint32_t c) { for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) px(x, y, c); }
static float rdMilesPerLed(float lat, uint8_t z) { return 156543.03f / (1 << z) * cosf(lat * DEG_TO_RAD) / 1609.34f; }
// The page's map for this town and range, two LEDs per byte (4 KB, freed by the caller), or nullptr.
static uint8_t *rdLoadMap(float lat, float lon, uint8_t z) {
  for (int k = 1; k <= 12; k++) {
    File f = LittleFS.open(k == 1 ? String("/gifs/radar.map") : "/gifs/radar" + String(k) + ".map", "r");
    if (!f) return nullptr;
    char head[16]; float mlat, mlon;
    bool match = f.size() == 16 + W * H && f.read((uint8_t *)head, 16) == 16 && !memcmp(head, "PJRM", 4);
    if (match) { memcpy(&mlat, head + 4, 4); memcpy(&mlon, head + 8, 4); match = fabsf(mlat - lat) < 0.01f && fabsf(mlon - lon) < 0.01f && (uint8_t)head[12] == z && (uint8_t)head[13] == RD_HX; }
    uint8_t *m = match ? (uint8_t *)calloc(1, RD_FRAME) : nullptr, row[W];
    for (int y = 0; m && y < H; y++) {
      if (f.read(row, W) != W) { free(m); m = nullptr; break; }
      for (int x = 0; x < W; x++) if (row[x] < 10 && row[x] != 3 && row[x] != 5) rdPut(m, y * W + x, row[x]);
    }
    f.close();
    if (m) return m;
  }
  return nullptr;
}
// One picture: the map, the rain between radar pictures a and b (moved by v from a to b; t = 0..256 on the way; a nullptr =
// none), the pin (its tip is home), how long ago it was, the scale, and a bar that fills up to now (bar < 0 = none).
// ring = a ring around home (loading), 0 = none.
static void rdCompose(const uint8_t *map, const uint8_t *a, const uint8_t *b, const int8_t *v, int t, uint8_t z, float lat, bool miles,
                      const char *label, bool now, int bar, int ring) {
  // Small walls: two P5 show the 64 columns around home at full detail, one P5 the whole map at half size (strongest
  // LED of each 2x2, so thin lines and light rain stay). No room for the city names there.
  const bool small = smOn(), tall = small && smTall();
  const int f = small && !tall ? 2 : 1, ox = tall ? RD_HX - 40 : 0;
  int ax = 0, ay = 0, bx = 0, by = 0;
  if (a) { ax = lroundf(v[0] * t / 256.0f); ay = lroundf(v[1] * t / 256.0f); bx = -lroundf(v[0] * (256 - t) / 256.0f); by = -lroundf(v[1] * (256 - t) / 256.0f); }
  auto in = [](int x, int y) { return x >= 0 && x < W && y >= 0 && y < H; };
  for (int y = 0; y < vH; y++) for (int x = 0; x < vW; x++) {
    uint8_t k = 0, lv = 0;
    for (int i = 0; i < f * f; i++) {
      const int X = x * f + ox + i % 2, Y = y * f + i / 2;
      if (map) { const uint8_t m = rdAt(map, Y * W + X); if (!small || m < 7) k = std::max(k, m); }
      if (!a) continue;
      const bool ia = in(X - ax, Y - ay), ib = in(X - bx, Y - by);
      uint8_t p = ia ? rdAt(a, (Y - ay) * W + X - ax) : 0, q = ib ? rdAt(b, (Y - by) * W + X - bx) : 0;
      if (!ia) p = q; else if (!ib) q = p;
      if (!p && !q) continue;
      uint8_t l = (rdQ(p) * (256 - t) + rdQ(q) * t + 128) >> 8, near = t < 128 ? p : q;
      if (!near) near = std::max(p, q);
      if (l && near > 10) l = std::min<uint8_t>(l, 5) + 10;
      lv = std::max(lv, l);
    }
    px(x, y, !lv || k >= 7 ? RD_C_MAP[k] : k == 2 ? RD_C_SHORE_WET : RD_LED[lv]);   // the shore stays on top of the rain
  }
  const int hx = (RD_HX - ox) / f, hy = vH / 2;
  if (ring) for (int i = 0; i < 180; i++) px(hx + (int)lroundf(ring * cosf(i * DEG_TO_RAD * 2)), hy + (int)lroundf(ring * sinf(i * DEG_TO_RAD * 2)), 0x009600);
  static const char *const PIN[] = {"..###..", ".#####.", ".##o##.", ".#####.", "..###..", "...#...", "...#..."}, *const PIN2[] = {"###", "#o#", "###", ".#."};
  const int pw = f == 2 ? 3 : 7, ph = f == 2 ? 4 : 7;
  for (int pass = 0; pass < 2; pass++) for (int j = 0; j < ph; j++) for (int i = 0; i < pw; i++) {
    const char c = f == 2 ? PIN2[j][i] : PIN[j][i]; const int x = hx - pw / 2 + i, y = hy - ph + 1 + j;
    if (c == '.') continue;
    if (pass) px(x, y, c == 'o' ? RD_C_PIN : 0xFFFFFF); else rdBox(x - 1, y - 1, x + 2, y + 2, 0);
  }
  const int bot = vH - (f == 2 ? 1 : 2);           // the labels sit right above the bar
  int w = rdText(label, 0, 0, -1);
  rdBox(vW - w - 3, bot - 7, vW, bot, 0);
  rdText(label, vW - w - 1, bot - 6, now ? RD_C_NOW : RD_C_TEXT);
  if (!small) {
    const int d = miles ? (z >= 6 ? 10 : 50) : z >= 6 ? 20 : 100, len = std::min<int>(40, lroundf((miles ? d : d / 1.609f) / rdMilesPerLed(lat, z)));
    char s[8]; snprintf(s, sizeof(s), "%d %s", d, miles ? "MI" : "KM");
    w = rdText(s, 0, 0, -1);
    rdBox(0, bot - 7, len + w + 6, bot, 0);
    for (int x = 0; x < len; x++) px(1 + x, H - 5, RD_C_TEXT);
    for (int y = H - 7; y <= H - 3; y++) { px(1, y, RD_C_TEXT); px(len, y, RD_C_TEXT); }
    rdText(s, len + 4, bot - 6, RD_C_TEXT);
  }
  if (bar >= 0) { rdBox(0, bot, vW, vH, 0); for (int x = 0; x < vW; x++) px(x, vH - 1, x < bar ? RD_C_NOW : RD_C_BAR); }
}
// Made-up radar for the /buddy page (the app's preview draws the same: change both): kind 1 a storm line heading for home,
// 2 light rain, 3 snow. Everything moves by RD_FAKE_V from one picture to the next.
static const int8_t RD_FAKE_V[3][2] = {{8, 1}, {6, 2}, {5, -1}};
static void rdFake(uint8_t kind, int i, uint8_t *to) {
  const int8_t *v = RD_FAKE_V[kind - 1];
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
    const float X = x - v[0] * i, Y = y - v[1] * i, n = sinf(X * 0.55f + Y * 0.31f) + sinf(X * 0.23f - Y * 0.47f + 2) + sinf(Y * 0.8f + X * 0.12f);
    float l;
    if (kind == 1) { const float d = X - 22 - 6 * sinf(Y * 0.09f) - 3 * sinf(Y * 0.23f + 1); l = d > 0 ? 7.6f - d * 1.1f + n * 0.7f : std::max(7.6f + d * 0.6f, 3.2f + (d < -24 ? (d + 24) * 0.3f : 0)) + n * 0.5f; }
    else { l = 1.6f + 1.5f * sinf(X * 0.07f + 1) * sinf(Y * 0.11f + X * 0.03f) + n * 0.5f; if (kind == 3) l += 0.8f; }
    const int q = constrain((int)l, 0, kind == 1 ? 9 : 5);
    rdPut(to, y * W + x, q && kind == 3 ? q + 10 : q);
  }
}
// The radar screen for a weather item (lat/lon = the item's town). fake = 1-3: made-up radar. True = interrupted.
static bool playRadar(const ShowItem &it, float lat, float lon, uint8_t fake) {
  const bool miles = it.extra.startsWith("F");
  RdTown &town = rdTownFor(lat, lon, it.rzoom);
  RdSet s;
  shownValid = false;
  if (fake) {
    s.z = it.rzoom ? it.rzoom : 6; s.n = RD_NF;
    for (int i = 0; i < RD_NF; i++) { s.t[i] = i * 600; if (i) { s.v[i - 1][0] = RD_FAKE_V[fake - 1][0]; s.v[i - 1][1] = RD_FAKE_V[fake - 1][1]; } }
  } else {                                         // normally there already; else the map with "RADAR" until it is
    const uint32_t start = millis();
    const uint8_t z = it.rzoom ? it.rzoom : town.want ? town.want : 6;
    uint8_t *map = nullptr; bool asked = false, stop = false, shows = false;
    const RdSet *r;
    while ((!(r = rdReady(town)) || wxSecure()) && millis() - start < 40000) {   // (an HTTPS download needs the memory first, a second or two)
      if (!wxBusy()) {
        if (wxTakeRadar()) continue;
        if (asked || !rdDue(lat, lon, it.rzoom) || !wxAskRadar(it.extra, it.rzoom)) break;
        asked = true;
      }
      if (!shows) { map = rdLoadMap(lat, lon, z); shows = true; }
      rdCompose(map, nullptr, nullptr, nullptr, 0, z, lat, miles, "RADAR", false, -1, 3 + (millis() - start) / 40 % (smOn() ? 24 : 48));
      pushCanvas();
      if ((stop = waitMs(40))) break;
    }
    free(map);
    if (shows) rdStat.waitMs = millis() - start;
    if (stop) return true;
    if (!r) return false;                          // no radar to be had: on to the next screen
    s = *r;
    for (auto &q : rdSets) if (&q == r) q.used = millis() | 1;
  }
  rdShowing = true;
  uint8_t *map = rdLoadMap(lat, lon, s.z), *a = (uint8_t *)malloc(RD_FRAME), *b = (uint8_t *)malloc(RD_FRAME);
  bool stop = false;
  if (a && b) {
    auto get = [&](int i, uint8_t *to) { if (fake) rdFake(fake, i, to); else if (!rdRead(rdFile(s.t[i], '0' + s.z, rdHash(lat, lon)), to)) memset(to, 0, RD_FRAME); };
    const uint32_t run = (s.n - 1) * RD_STEP_MS, loop = run + RD_HOLD_MS, want = (it.sec ? it.sec : 10) * 1000UL;
    const uint32_t total = std::max<uint32_t>(1, (want + loop / 2) / loop) * loop, start = millis();   // whole loops: once for up to 11 s
    int have = -1;
    for (uint32_t ms = 0; !stop && ms < total; ms = millis() - start) {
      const uint32_t at = std::min(ms % loop, run);
      const int k = std::min<int>(s.n - 2, at / RD_STEP_MS), t = (at - k * RD_STEP_MS) * 256 / RD_STEP_MS;
      if (k != have) {
        if (k == have + 1 && have >= 0) std::swap(a, b); else get(k, a);
        get(k + 1, b); have = k;
      }
      const uint32_t ago = (s.t[s.n - 1] - s.t[k] - (s.t[k + 1] - s.t[k]) * t / 256 + 150) / 300 * 5;
      char label[16]; snprintf(label, sizeof(label), ago ? "%u MIN AGO" : "NOW", (unsigned)ago);
      rdCompose(map, a, b, s.v[k], t, s.z, lat, miles, label, !ago, at * vW / run, 0);
      pushCanvas();
      const int32_t wait = 50 - (int32_t)(millis() - start - ms);
      stop = waitMs(wait > 0 ? wait : 1);
    }
  }
  free(a); free(b); free(map);
  rdShowing = false;
  return stop;
}
// Trying it out: POST /api/buddy?k=70 the real radar now, rain or not; 71 made-up storms, 72 light rain, 73 snow (buttons on
// the card's page /buddy). For the show's first weather item, else where the screen is.
static uint8_t rdDemo = 0;
static void rdDemoAsk(int k) { rdDemo = k - 69; buttonAction = BTN_NEXT; }
bool rdDemoPlay() {                                // loop(): true = it played one
  if (!rdDemo) return false;
  const uint8_t kind = rdDemo - 1; rdDemo = 0;
  ShowItem it; it.type = 'w'; it.extra = "auto"; it.rzoom = 0;
  for (const ShowItem &w : playlist) if (w.type == 'w') { it = w; break; }
  it.extra = wxTown(it); it.sec = 1;
  float lat, lon; wxLatLon(it.extra, lat, lon);
  SmallView sv;                                    // one P5: LED by LED
  playRadar(it, lat, lon, kind);
  return true;
}
