// ---------- Weather (Open-Meteo: free, no key, plain http so no TLS memory) ----------
struct Weather {
  bool ok = false; uint32_t at = 0; String key; float temp = 0, feels = 0, hi = 0, lo = 0; int code = 0; bool day = true;
  float hum = NAN, wind = NAN, gust = NAN, dew = NAN, uv = NAN; int windDir = -1;   // now (wind in mph or km/h)
  int fcN = 0, fcCode[16]; float fcHi[16], fcLo[16], fcRain[16], fcSnow[16], fcWet[16];   // daily forecast, [0] = today at the town; rain = chance %, snow = cm, wet = mm of rain + melted snow
  uint8_t fcSky[16];                                   // how much of the day the sun is hidden: 0 sunny ... 4 gray, 255 = not known (wxSky)
  int hrN = 0, hr0 = 0; float hrT[25]; uint8_t hrCode[25], hrPop[25], hrWind[25] = {0}; bool hrDay[25];   // hourly from this hour (hr0 0-23)
  int mnN = 0, mn0 = 0; float mnRain[9], mnSnow[9];   // 15-minute steps, each the mm / cm in the 15 minutes before it;
                                                       // mn0 = time of the first step, minutes after midnight
  int sunrise = -1, sunset = -1, sunrise2 = -1;        // today, minutes after midnight; sunrise2 = tomorrow
  bool wetNow = false;                                 // the airport nearby reports rain or snow (reportGet)
  uint32_t failAt = 0;                                 // last failed fetch (back off 5 min)
};
static Weather wx;                                     // what the screens show; only the drawing loop changes it
// One trip to the weather services, made by a task on the other core so the screen keeps moving (wxfetch.ino). The task
// fills this in; the drawing loop copies it over between show items (wxTake).
static const int AQ_HOURS = 15;                         // the 12 hours and a little more: they are up to 2 hours old
enum { WJ_FC = 1, WJ_AIR = 2, WJ_ALERTS = 4, WJ_RADAR = 8, WJ_GEO = 16, WJ_FEED = 32, WJ_CHECKIN = 64, WJ_LIVE = 128 };   // GEO, FEED: online.ino, CHECKIN: checkin.ino, LIVE: quotes.ino
struct WxJob {
  String extra; uint8_t parts = 0;                     // the town ("F,lat,lon") and what to get (WJ_*)
  uint8_t did = 0;                                     // what was asked for (the rest was skipped: someone needs the memory)
  bool fcOk = false; Weather fc;
  int aqi = -1; uint8_t aqN = 0, aqHr0 = 0; uint16_t aqH[AQ_HOURS];
  int alCode = -1; uint8_t alN = 0; WxAlert al[3];
  RdJob rd;                                            // radar.ino
};
static WxJob *wj = nullptr;
static float jsonNum(const String &s, const char *key, int from) {
  if (from < 0) return NAN;
  int i = s.indexOf(key, from);
  return i < 0 ? NAN : s.substring(i + strlen(key), i + strlen(key) + 16).toFloat();
}
// Reads up to n numbers of a JSON array that starts right after key (key ends with '[').
static int jsonArr(const String &s, const char *key, int from, float *out, int n) {
  if (from < 0) return 0;
  int i = s.indexOf(key, from);
  if (i < 0) return 0;
  const char *p = s.c_str() + i + strlen(key);
  int k = 0;
  while (k < n && *p && *p != ']') {
    if (!strncmp(p, "null", 4)) { out[k++] = NAN; p += 4; while (*p == ',' || *p == ' ') p++; continue; }
    char *end; float v = strtof(p, &end);
    if (end == p) break;
    out[k++] = v; p = end;
    while (*p == ',' || *p == ' ') p++;
  }
  return k;
}
// The time of the first "YYYY-MM-DDTHH:MM" in the array after key (key ends with '["'), minutes after midnight; -1 = none.
static int jsonHM(const String &s, const char *key, int from) {
  if (from < 0) return -1;
  int i = s.indexOf(key, from);
  if (i < 0) return -1;
  int t = i + strlen(key) + 10;
  if (t + 6 > (int)s.length() || s[t] != 'T') return -1;
  return s.substring(t + 1, t + 3).toInt() * 60 + s.substring(t + 4, t + 6).toInt();
}
// How cloudy a day is, 0 sunny ... 4 gray: two parts how long the sun is hidden (thin high clouds let it through), one part
// the clouds' share of the sky, with the weather service's limits (1/8, 3/8, 5/8, 7/8). The day's weather code can't tell:
// it is the worst moment of the 24 hours, so one gray hour in the night made a sunny day "cloudy" (71 % of 372 dry days in
// ten towns; more than half of those had sun three quarters of the day), and mist at dawn made it "fog". Such a code is
// put right here too, for every screen that shows the day.
static time_t isoTime(const char *s);              // below, with the alerts
static uint8_t wxSky(int &code, float sun, float light, float cover) {
  if (isnan(sun) || isnan(light) || isnan(cover) || light < 1800) return 255;   // not known, or a polar night
  const float x = (2 * std::max(0.f, 1 - sun / light / 0.93f) * 100 + cover) / 3;   // 0.93: a cloudless day (low sun doesn't count)
  const uint8_t sky = (x >= 12.5f) + (x >= 37.5f) + (x >= 62.5f) + (x >= 87.5f);
  if (code <= 3 || ((code == 45 || code == 48) && sky < 3)) code = std::min((int)sky, 3);
  return sky;
}
// The hours: "cloudy" (code 3) counts every cloud, also a thin layer the sun shines right through, so a bright day was cloudy
// from morning to evening. An hour with sun for a third of the time or more is sun and clouds (2). sun = seconds of sunshine
// in the hour BEFORE each time, so an hour is judged by the half hour on either side of its start. Copy in 3-weather.js.
static bool hrSunny(const float *sun, int i, int n) {
  if (i >= n || isnan(sun[i])) return false;
  const float next = i + 1 < n && !isnan(sun[i + 1]) ? sun[i + 1] : sun[i];
  return (sun[i] + next) / 2 >= 1200;
}
// "Feels like" as the US weather service works it out: wind chill up to 50 °F, heat index from 80 °F, else the temperature.
// (Open-Meteo's own number also counts sun and damp air, so it was 2-5 °F under every US forecast.)
static float feelsUS(float t, float mph, float hum) {
  if (t <= 50 && mph >= 3) { const float v = powf(mph, 0.16f); return std::min(t, 35.74f + 0.6215f * t - 35.75f * v + 0.4275f * t * v); }
  if (t < 80 || isnan(hum)) return t;
  const float easy = 0.5f * (t + 61 + (t - 68) * 1.2f + hum * 0.094f);
  if ((easy + t) / 2 < 80) return easy;
  float h = -42.379f + 2.04901523f * t + 10.14333127f * hum - 0.22475541f * t * hum - 0.00683783f * t * t - 0.05481717f * hum * hum
          + 0.00122874f * t * t * hum + 0.00085282f * t * hum * hum - 0.00000199f * t * t * hum * hum;
  if (hum < 13 && t <= 112) h -= (13 - hum) / 4 * sqrtf((17 - fabsf(t - 95)) / 17);
  else if (hum > 85 && t <= 87) h += (hum - 85) / 10 * (87 - t) / 5;
  return h;
}
static bool wxMainland(float lat, float lon) { return lat > 24 && lat < 50 && lon > -125 && lon < -66; }   // where the gusts below were measured
// The latest report of the nearest airport (US, up to 25 miles away). It comes from weather.gov over the connection the alerts
// open anyway (reportAsk, called by alertsGet: https takes ~74 KB to start, a second question on it nothing more) and is used
// by the next forecast. Without one from there in the last 25 minutes (just started, alerts off, no answer) Iowa State
// University is asked over plain http (reportIowa), which is often too busy to answer since 2027-01. The reports are hourly,
// so the last one counts until it is 80 minutes old, and "now" doesn't jump between the airport and the forecast.
// Only the task touches this (wxfetch.ino).
static struct { char id[4]; time_t at; String raw; uint32_t govAt; } seenRep = {};   // govAt: millis() of weather.gov's last answer
static const WxStation *reportStation(float lat, float lon) {   // the nearest one; another one than before = nothing seen yet
  const WxStation *best = nullptr; float far = 40;     // km
  for (const WxStation &a : WX_STATIONS) {
    const float dy = (a.lat / 100.0f - lat) * 111.2f, dx = (a.lon / 100.0f - lon) * 111.2f * cosf(lat * 0.01745f), d = sqrtf(dx * dx + dy * dy);
    if (d < far) { far = d; best = &a; }
  }
  if (best && memcmp(seenRep.id, best->id, 4)) { seenRep = {}; memcpy(seenRep.id, best->id, 4); }
  return best;
}
static void reportKeep(time_t at, const char *raw) { if (at >= seenRep.at) { seenRep.at = at; seenRep.raw = raw; } }
// False = no airport near, or nothing newer than 80 minutes: then "now" is the forecast's, as everywhere else.
static bool reportGet(float lat, float lon, WxReport &rep) {
  const WxStation *s = timeValid() ? reportStation(lat, lon) : nullptr;
  if (!s) return false;
  const bool gov = seenRep.govAt && millis() - seenRep.govAt < 25UL * 60 * 1000;
  if (!gov) reportIowa(s->id);
  const long age = seenRep.at ? (long)(time(nullptr) - seenRep.at) : 1L << 30;
  Serial.printf("Report %.4s (%s): %ld min old, %s\n", s->id, gov ? "weather.gov" : "Iowa State", age / 60, seenRep.raw.c_str());
  if (age > 80 * 60 || age < -20 * 60) return false;
  rep = reportRead(seenRep.raw.c_str());
  return rep.wet || rep.fog || rep.cover >= 0;
}
// Asks weather.gov on an open connection. Stops reading at the newest report (5-20 KB).
static void reportAsk(HTTPClient &http, WiFiClientSecure &tls, float lat, float lon) {
  const WxStation *s = reportStation(lat, lon);
  if (!s) return;
  char url[96]; snprintf(url, sizeof(url), "https://api.weather.gov/stations/%s%.4s/observations?limit=13", s->id[3] ? "" : "K", s->id);   // (Alaska, Hawaii...: 4 letters)
  const uint32_t t0 = millis(); uint32_t bytes = 0; bool found = false;
  const int g = gateOpen(url);
  if (g < 0 || !http.begin(tls, url)) return;
  http.addHeader("Accept", "application/geo+json");
  const int code = http.GET(); gateDone(g, code);
  if (code == 200) {
    ReportScan scan; uint8_t buf[256]; uint32_t last = millis();
    const int len = http.getSize();
    WiFiClient *st = http.getStreamPtr();
    while (!found && bytes < 90000 && (len < 0 || bytes < (uint32_t)len) && millis() - t0 < 8000 && millis() - last < 3000) {
      const size_t av = st->available();
      if (!av) { if (!st->connected()) break; delay(2); continue; }
      const int n = st->readBytes(buf, std::min(av, sizeof(buf)));
      if (n <= 0) continue;
      bytes += n; last = millis();
      for (int i = 0; i < n && !found; i++) found = scan.feed(buf[i]);
    }
    const time_t at = found ? isoTime(scan.at) : 0;
    if (at) { reportKeep(at, scan.raw); seenRep.govAt = millis() | 1; }
  }
  Serial.printf("Report %.4s from weather.gov: HTTP %d, %u bytes, %u ms%s\n", s->id, code, (unsigned)bytes, (unsigned)(millis() - t0), found ? "" : ", none");
}
static void reportIowa(const char *id) {
  char url[160]; snprintf(url, sizeof(url), "http://mesonet.agron.iastate.edu/cgi-bin/request/asos.py?station=%.4s&data=metar&hours=2&format=onlycomma&report_type=3&report_type=4", id);
  HTTPClient http;
  http.setConnectTimeout(3000);
  http.setTimeout(4000);
  const int g = gateOpen(url);
  if (g < 0 || !http.begin(url)) return;
  const int code = http.GET(); gateDone(g, code);
  const String body = code == 200 ? http.getString() : "";
  http.end();
  time_t at; String raw;
  if (reportSplit(body.c_str(), at, raw)) reportKeep(at, raw.c_str());
  else Serial.printf("Report %.4s from Iowa State: HTTP %d, none\n", id, code);
}
// The newest line of the answer: "DPA,2027-01-01 15:52,KDPA 011552Z 36003KT ..." (UTC).
static bool reportSplit(const char *s, time_t &at, String &raw) {
  at = 0;
  for (s = strchr(s, '\n'); s && *++s; s = strchr(s, '\n')) {   // the first line: names
    int Y, M, D, h, m;
    const char *c1 = strchr(s, ','), *c2 = c1 ? strchr(c1 + 1, ',') : nullptr;
    if (!c2 || sscanf(c1 + 1, "%d-%d-%d %d:%d", &Y, &M, &D, &h, &m) != 5) continue;
    char iso[40]; snprintf(iso, sizeof(iso), "%04d-%02d-%02dT%02d:%02d:00Z", Y, M, D, h, m);
    const time_t t = isoTime(iso);
    if (t <= at) continue;
    at = t; raw = "";
    for (const char *p = c2 + 1; *p && *p != '\r' && *p != '\n'; p++) raw += *p;
  }
  return at && raw.length() > 10;
}
// In the US the sky of the dry hours comes from the National Weather Service's blend of forecasts (NBM, also from Open-Meteo):
// against 14 airports over three weeks in December it called 6 of 863 clear hours cloudy, the usual forecast 44 (17 with
// hrSunny). Cloudy from 70 % on: the service's own 80 % missed more of the gray hours. A second small request (~1 KB); elsewhere the service answers 400 and hrSunny stays. Copy in 3-weather.js (wxFetch).
// Fog in the usual forecast counts only where the blend also sees less than 1 km (FOG_M): 2026-12-30 it was announced all morning
// and the sun shone. Gives the blend's visibility now in meters, NAN = not known.
static const float FOG_M = 1000;
static bool wxFog(int c) { return c == 45 || c == 48; }
static float skyGet(const String &lat, const String &lon) {
  Weather &wx = wj->fc;
  static String none;                                  // the last town it doesn't know
  const String town = lat + "," + lon;
  if (town == none || !wx.hrN) return NAN;
  HTTPClient http;
  http.setConnectTimeout(3000);
  http.setTimeout(4000);
  const String url = weatherAt() + "/v1/forecast?latitude=" + lat + "&longitude=" + lon +
                     "&hourly=cloud_cover,visibility&forecast_hours=25&timezone=auto&models=ncep_nbm_conus";
  const int g = gateOpen(url);
  if (g < 0 || !http.begin(url)) return NAN;
  const int code = http.GET(); gateDone(g, code);
  const String body = code == 200 ? http.getString() : "";
  http.end();
  if (code == 400) none = town;
  float sky[25], vis[25];
  const int hr = body.indexOf("\"hourly\":{"), h0 = jsonHM(body, "\"time\":[\"", hr);
  const int n = h0 >= 0 && h0 / 60 == wx.hr0 ? std::min(wx.hrN, jsonArr(body, "\"cloud_cover\":[", hr, sky, 25)) : 0;
  const int nv = n ? jsonArr(body, "\"visibility\":[", hr, vis, 25) : 0;
  Serial.printf("Sky by the hour: HTTP %d, %d hours\n", code, n);
  for (int i = 0; i < n; i++) {
    const bool noFog = i < nv && vis[i] > FOG_M;
    if (isnan(sky[i]) || (wx.hrCode[i] > 3 && !(wxFog(wx.hrCode[i]) && noFog))) continue;   // rain and snow stay with the usual forecast
    wx.hrCode[i] = (sky[i] >= 20) + (sky[i] >= 50) + (sky[i] >= 70);
    if (!i && (wx.code <= 3 || (wxFog(wx.code) && noFog))) wx.code = wx.hrCode[0];    // now goes with its hour
  }
  return n && nv ? vis[0] : NAN;
}
// The forecast for a town, extra = "F,lat,lon" (runs in the task; when it is due: wxDue). One request gets everything
// the extra screens need (~5 KB): now, the next 2 hours by 15 minutes, 25 hours, 14 days.
static bool forecastGet(const String &extra) {
  Weather &wx = wj->fc;                                // the task's own copy, not the one on the screen
  int c1 = extra.indexOf(','), c2 = extra.indexOf(',', c1 + 1);
  bool F = extra.startsWith("F");
  static bool noSky = false;                           // the service doesn't know one of these: weather without them (wxSky) beats none
  String url = weatherAt() + "/v1/forecast?latitude=" + extra.substring(c1 + 1, c2) + "&longitude=" + extra.substring(c2 + 1) +
               "&current=temperature_2m,apparent_temperature,weather_code,is_day,relative_humidity_2m,wind_speed_10m,wind_gusts_10m,"
               "wind_direction_10m,uv_index,dew_point_2m&minutely_15=precipitation,snowfall&forecast_minutely_15=9"
               "&hourly=temperature_2m,weather_code,precipitation_probability,is_day,wind_speed_10m" + String(noSky ? "" : ",sunshine_duration") + "&forecast_hours=25"
               "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,snowfall_sum,precipitation_sum,sunrise,sunset" + String(noSky ? "" : ",sunshine_duration,daylight_duration,cloud_cover_mean") +
               "&timezone=auto&forecast_days=14" + String(F ? "&temperature_unit=fahrenheit&wind_speed_unit=mph" : "");
  HTTPClient http;
  http.setConnectTimeout(3000);
  http.setTimeout(4000);
  uint32_t t0 = millis();
  const int g = gateOpen(url);
  if (g < 0 || !http.begin(url)) return false;
  int code = http.GET(); gateDone(g, code);
  String body = code == 200 ? http.getString() : "";
  http.end();
  if (code == 400) noSky = true;                       // left out at the next try, in 5 minutes
  int cur = body.indexOf("\"current\":{"), day = body.indexOf("\"daily\":{");
  int hr = body.indexOf("\"hourly\":{"), mn = body.indexOf("\"minutely_15\":{");
  Serial.printf("Weather: HTTP %d, %u bytes, %u ms, free heap %u\n", code, (unsigned)body.length(), (unsigned)(millis() - t0), (unsigned)ESP.getFreeHeap());
  if (cur < 0 || day < 0) return false;
  float t = jsonNum(body, "\"temperature_2m\":", cur);
  if (isnan(t)) return false;
  wx.temp = t;
  wx.feels = jsonNum(body, "\"apparent_temperature\":", cur);
  if (isnan(wx.feels)) wx.feels = t;
  wx.code = (int)jsonNum(body, "\"weather_code\":", cur);
  wx.day = jsonNum(body, "\"is_day\":", cur) != 0;
  wx.hum = jsonNum(body, "\"relative_humidity_2m\":", cur);
  wx.wind = jsonNum(body, "\"wind_speed_10m\":", cur);
  wx.gust = jsonNum(body, "\"wind_gusts_10m\":", cur);
  const float lat = extra.substring(c1 + 1, c2).toFloat(), lon = extra.substring(c2 + 1).toFloat();
  // Gusts: of the hours forecast at 30 mph and more only half had them. Up to 1.8 times the wind it is right 9 times out of 10.
  if (wxMainland(lat, lon) && !isnan(wx.wind) && !isnan(wx.gust)) wx.gust = std::max(wx.wind, std::min(wx.gust, 1.8f * wx.wind));
  if (F && !isnan(wx.wind)) wx.feels = feelsUS(t, wx.wind, wx.hum);
  float wd = jsonNum(body, "\"wind_direction_10m\":", cur);
  wx.windDir = isnan(wd) ? -1 : (int)wd;
  wx.uv = jsonNum(body, "\"uv_index\":", cur);
  wx.dew = jsonNum(body, "\"dew_point_2m\":", cur);
  wx.hi = jsonNum(body, "\"temperature_2m_max\":[", day);
  wx.lo = jsonNum(body, "\"temperature_2m_min\":[", day);
  float tmp[25];
  int n = jsonArr(body, "\"weather_code\":[", day, tmp, 16);
  for (int i = 0; i < n; i++) wx.fcCode[i] = (int)tmp[i];
  n = std::min(n, jsonArr(body, "\"temperature_2m_max\":[", day, wx.fcHi, 16));
  n = std::min(n, jsonArr(body, "\"temperature_2m_min\":[", day, wx.fcLo, 16));
  for (int i = 0; i < 16; i++) wx.fcRain[i] = wx.fcSnow[i] = wx.fcWet[i] = NAN;
  jsonArr(body, "\"precipitation_sum\":[", day, wx.fcWet, 16);
  jsonArr(body, "\"snowfall_sum\":[", day, wx.fcSnow, 16);
  jsonArr(body, "\"precipitation_probability_max\":[", day, wx.fcRain, 16);
  float *light = wx.hrT, *cover = wx.mnRain;       // scratch: the hours and quarter hours are read below
  int ns = std::min(jsonArr(body, "\"sunshine_duration\":[", day, tmp, 9), jsonArr(body, "\"daylight_duration\":[", day, light, 9));
  ns = std::min(ns, jsonArr(body, "\"cloud_cover_mean\":[", day, cover, 9));   // 9 days are more than any screen shows
  for (int i = 0; i < 16; i++) wx.fcSky[i] = i < ns && i < n ? wxSky(wx.fcCode[i], tmp[i], light[i], cover[i]) : 255;
  wx.fcN = n;
  wx.sunrise = jsonHM(body, "\"sunrise\":[\"", day);
  wx.sunset = jsonHM(body, "\"sunset\":[\"", day);
  wx.sunrise2 = jsonHM(body, "\",\"", body.indexOf("\"sunrise\":[\"", day));
  // hourly (it comes after minutely_15 and before daily, so its keys are the first ones after "hourly")
  int h0 = jsonHM(body, "\"time\":[\"", hr);
  n = jsonArr(body, "\"temperature_2m\":[", hr, wx.hrT, 25);
  int k = jsonArr(body, "\"weather_code\":[", hr, tmp, 25); n = std::min(n, k);
  for (int i = 0; i < k; i++) wx.hrCode[i] = (uint8_t)tmp[i];
  k = jsonArr(body, "\"precipitation_probability\":[", hr, tmp, 25); n = std::min(n, k);
  for (int i = 0; i < k; i++) wx.hrPop[i] = isnan(tmp[i]) ? 0 : (uint8_t)tmp[i];
  k = jsonArr(body, "\"is_day\":[", hr, tmp, 25); n = std::min(n, k);
  for (int i = 0; i < k; i++) wx.hrDay[i] = tmp[i] != 0;
  k = jsonArr(body, "\"wind_speed_10m\":[", hr, tmp, 25);
  for (int i = 0; i < 25; i++) wx.hrWind[i] = i < k && tmp[i] > 0 ? (uint8_t)std::min(tmp[i], 255.0f) : 0;
  k = noSky ? 0 : jsonArr(body, "\"sunshine_duration\":[", hr, tmp, 25);
  if (wx.code == 3 && wx.day && hrSunny(tmp, 0, k)) wx.code = 2;   // now goes with its hour
  for (int i = 0; i < n; i++) if (wx.hrCode[i] == 3 && wx.hrDay[i] && hrSunny(tmp, i, k)) wx.hrCode[i] = 2;
  // Today's chance of rain is the highest of the hours that are left, not of the whole day: it stood there in the evening
  // when the rain was long over. (The last hour ends at midnight.)
  if (h0 >= 0 && n > 0 && wx.fcN) {
    int left = 0;
    for (int i = 0; i < n && h0 / 60 + i < 24; i++) left = std::max(left, (int)wx.hrPop[i]);
    if (!isnan(wx.fcRain[0])) wx.fcRain[0] = std::min(wx.fcRain[0], (float)left);
  }
  wx.hr0 = h0 / 60; wx.hrN = h0 < 0 ? 0 : n;
  // the next 2 hours, 15 minutes at a time
  wx.mn0 = jsonHM(body, "\"time\":[\"", mn);
  n = jsonArr(body, "\"precipitation\":[", mn, wx.mnRain, 9);
  for (int i = 0; i < 9; i++) wx.mnSnow[i] = 0;
  jsonArr(body, "\"snowfall\":[", mn, wx.mnSnow, 9);
  wx.mnN = wx.mn0 < 0 ? 0 : n;
  Serial.printf("Weather: %.0f now, %d days, %d hours, %d quarter hours, sun %d-%d\n", wx.temp, wx.fcN, wx.hrN, wx.mnN, wx.sunrise, wx.sunset);
  body = String();                                     // its memory back before the next request
  const float vis = skyGet(extra.substring(c1 + 1, c2), extra.substring(c2 + 1));
  // Now: what the airport nearby sees goes before the forecast. The first hour shows the same.
  // Rain and snow need two of three: airport, forecast, radar. The radar is only asked when one of the others has some.
  WxReport rep;
  const bool seen = reportGet(lat, lon, rep), fcWet = wx.code > 48;
  int chance = wx.hrN > 1 ? std::max(wx.hrPop[0], wx.hrPop[1]) : 100;
  const int radar = (fcWet || rep.wet) && wxMainland(lat, lon) ? rdNear(lat, lon, &wj->rd.stop) : -1;   // (elsewhere no radar = no echo)
  const bool wet = radar >= 0 && nowWet(rep.wet, fcWet, radar);
  if (radar >= 0) {
    Serial.printf("Rain or snow: airport %d, forecast %d, radar %d: %s\n", rep.wet, fcWet ? wx.code : 0, radar, wet ? "yes" : "no");
    if (wet) chance = 100;
    else {
      rep.wet = 0;
      if (fcWet) wx.code = 3;                          // the airport knows the sky
      for (int i = 0; i < wx.mnN && i < 3; i++) wx.mnRain[i] = wx.mnSnow[i] = 0;   // no "RAINING NOW" either: dry for half an hour
    }
  }
  if (seen) wx.code = reportCode(rep, wx.code, chance, vis > FOG_M);
  wx.wetNow = wx.code > 48 && (rep.wet || wet);
  if (wx.hrN && wx.wetNow) { wx.hrCode[0] = wx.code; wx.hrPop[0] = std::max<int>(wx.hrPop[0], 60); }
  else if (wx.hrN && wx.code <= 48 && wx.hrPop[0] < 50) wx.hrCode[0] = wx.code;
  wx.key = extra; wx.at = millis(); wx.ok = true; wx.failAt = 0;
  return true;
}
// Air quality (Open-Meteo's air quality API, also free over plain http): the US AQI, 0-500. Every 30 minutes.
static struct { String key; uint32_t at = 0, failAt = 0; int aqi = -1; uint8_t n = 0, hr0 = 0; uint16_t h[AQ_HOURS]; } aq;   // h = by the hour from hr0
static int airGet(const String &extra) {                 // runs in the task; -1 = no answer
  int c1 = extra.indexOf(','), c2 = extra.indexOf(',', c1 + 1);
  HTTPClient http;
  http.setConnectTimeout(3000);
  http.setTimeout(4000);
  const String url = airAt() + "/v1/air-quality?latitude=" + extra.substring(c1 + 1, c2) + "&longitude=" +
                  extra.substring(c2 + 1) + "&current=us_aqi&hourly=us_aqi&timezone=auto&forecast_hours=" + String(AQ_HOURS);
  const int g = gateOpen(url);
  if (g < 0 || !http.begin(url)) return -1;
  int code = http.GET(); gateDone(g, code);
  String body = code == 200 ? http.getString() : "";
  http.end();
  float v = jsonNum(body, "\"us_aqi\":", body.indexOf("\"current\":{"));
  float h[AQ_HOURS]; int hs = body.indexOf("\"hourly\":{"), t = jsonHM(body, "\"time\":[\"", hs), n = jsonArr(body, "\"us_aqi\":[", hs, h, AQ_HOURS);
  wj->aqN = 0; wj->aqHr0 = t < 0 ? 0 : t / 60;
  while (t >= 0 && wj->aqN < n && !isnan(h[wj->aqN])) { wj->aqH[wj->aqN] = constrain(h[wj->aqN], 0.f, 500.f); wj->aqN++; }
  Serial.printf("Air: HTTP %d, AQI %.0f, %d hours\n", code, v, wj->aqN);
  return isnan(v) ? -1 : (int)v;
}
static int aqiNow() { return aq.at && millis() - aq.at < 2UL * 3600 * 1000 ? aq.aqi : -1; }   // -1 = not known
static uint8_t aqiCat(int a) { return a <= 50 ? 0 : a <= 100 ? 1 : a <= 150 ? 2 : a <= 200 ? 3 : a <= 300 ? 4 : 5; }
static const uint32_t AQI_COLOR[] = {0x00E400, 0xFFE600, 0xFF7E00, 0xFF1E1E, 0xB040FF, 0xC00040};
static const char *const AQI_WORD[] = {"GOOD", "MODERATE", "BAD FOR SENSITIVE", "UNHEALTHY", "VERY UNHEALTHY", "HAZARDOUS"};
enum { WX_SUN, WX_PARTLY, WX_CLOUD, WX_FOG, WX_RAIN, WX_SNOW, WX_STORM };
static int wxKind(int c) {                       // WMO weather codes
  if (c <= 1) return WX_SUN;
  if (c == 2) return WX_PARTLY;
  if (c == 3) return WX_CLOUD;
  if (c == 45 || c == 48) return WX_FOG;
  if ((c >= 71 && c <= 77) || c == 85 || c == 86) return WX_SNOW;
  if (c >= 95) return WX_STORM;
  return WX_RAIN;
}
// ---------- Weather buddy (drawn by buddy.ino): which mood, and when ----------
// Over the weather "now" screen, the clock and stocks on two P5, 1.2 s after the screen starts; everything under it keeps going.
// Never over pictures or video. Weather screen: every time; clock and stocks: at most once every 2 minutes (shared).
// One mood, first that fits: rain or storm = under a teal and white umbrella, rain splashing off it; snow = beanie and scarf,
// holds a snowflake, catches one on its tongue; hot (feels like 85°F / 29°C or more) = sweatband, ice pop, sweating;
// cold (feels like 40°F / 4°C or less) = earmuffs and scarf, shivers, breath puffs; sunny daytime = shades and a juice,
// grooves, glint, grin; cloudy or fog = peeks up from behind a cloud, looks around. POST /api/buddy?k=1..6 (cold, rain, snow, hot, sun,
// cloudy) forces one for testing, k=7 = demo (every mood in turn, every screen), k=8 = holiday outfits demo, k=16..25 =
// one outfit (HO_* + 16), k=0 back to the real weather (not saved). k=9 (boards with the kitchen timer) = a 5-second
// timer, to see its celebration. k=30..35, 80..95 = the 12-hour walk with a made-up forecast (wxwalk.ino wwDemo; page /buddy),
// 36..39 = rain, snow on the way and their nudges (xrain.ino), 40..46 = wind and humidity (xwind.ino), 50, 51 = sun by day and by night (xsun.ino), 60..62 = air quality (xair.ino),
// 110..119 = stocks (xstocks.ino), 120, 121 = the sun and the clouds (skDemoPlay), 70..73 = the radar now, made-up storms, light rain, snow (radar.ino), 80..85 = the walk with its toys (wxwalk.ino).
static uint8_t budForce = 0, skDemo = 0;
static uint32_t budLast = 0;
void budTest(int k) {
#if HAS_SENSORS
  if (k == 9) { timerStart(5000); buttonAction = BTN_NEXT; return; }
#endif
  if (k >= 36 && k <= 39) { wsDemoAsk(k); return; }   // the rain screen and the nudge (xrain.ino)
  if (k >= 40 && k <= 47) { wnDemoAsk(k); return; }   // wind and humidity (xwind.ino)
  if (k == 50 || k == 51) { zsDemoAsk(k); return; }   // sunrise and sunset (xsun.ino)
  if (k >= 60 && k <= 62) { xaDemoAsk(k); return; }   // air quality (xair.ino)
  if (k >= 100 && k <= 102) { hlDemoAsk(k); return; }   // the big clocks (xlive.ino)
  if (k >= 110 && k <= 119) { stkDemoAsk(k); return; }   // stocks (xstocks.ino)
  if (k == 120 || k == 121) { skDemo = k; buttonAction = BTN_NEXT; return; }   // the sun and the clouds (skDemoPlay)
  if (k >= 70 && k <= 73) { rdDemoAsk(k); return; }   // radar (radar.ino)
  if (k >= 130 && k <= 132) { fwDemoAsk(k); return; }   // fireworks (xfworks.ino)
  if (k >= 30) { wwDemoAsk(k); return; }           // the walking buddy's effects (wxwalk.ino)
  budForce = k >= BUD_HOL && k < BUD_HOL + HO_COUNT ? k : constrain(k, 0, (int)BUD_HOL_DEMO); budLast = 0; }
// The weather for a screen that isn't a weather item: the show's last forecast (up to 2 hours old), else the
// weather where the screen is: asked for now, so there for the next screen (never waits).
static int skOf(int kind) { return kind <= WX_PARTLY ? 0 : kind == WX_RAIN ? 2 : kind == WX_SNOW ? 3 : kind == WX_STORM ? 4 : 1; }   // SK_DAY
// The sky over the town right now, c = its three stops. false = night: no sky, the screen stays black.
static bool skNow(int kind, uint32_t *c) {
  const int s = skOf(kind);
  for (int q = 0; q < 3; q++) c[q] = SK_DAY[s][q];
  if (s || wx.sunrise < 0 || wx.sunset < 0 || !timeValid()) return wx.day;
  const int now = nowMin(), eve = now - wx.sunset, morn = wx.sunrise - now, past = abs(eve) < abs(morn) ? eve : morn;
  if (abs(eve) >= 84 && abs(morn) >= 84) return wx.day;   // well away from both
  for (int q = 0; q < 3; q++) c[q] = skEve(past, q);
  return past < 78;
}
// The now screen's big temperature stands out of its sky (Hog picked it from pictures, 2027-01-01): a front lit from above, a
// solid side to the lower right in the theme's dark shade, a black line around it all and a soft shadow. Its shape is taken
// on an empty canvas (tempShape), and drawn after the sky and the icon (tempDraw). on, side: bit x of row y (only the rows it can use).
static struct { uint32_t on[52][4], side[52][4], ink[128]; int y1, deg; } bt;   // deg: the degree sign's first column
static bool btAt(int x, int y) { return (unsigned)x < 128 && (unsigned)y < 52 && bt.on[y][x >> 5] >> (x & 31) & 1; }
static void tempShape(const ShowItem &it, const String &temp) {
  memset(canvas, 0, CANVAS_BYTES);
  const uint8_t f = fitBig(it.font, temp, pjLabels ? 78 : 70, 0);
  const int tw = textWidth(temp), x = 48 + (80 - tw - (pjLabels ? 0 : 8)) / 2, base = textBaseline(f, 2, 40);
  bt.y1 = digitTop(base); bt.deg = x + (pjLabels ? textWidth(temp.substring(0, temp.length() - 1)) : tw);
  drawText(temp, x, base, it, millis());
  if (!pjLabels) { const uint32_t c = it.rainbow ? 0xFFFFFF : it.fg; cg.rgb(c); cg.drawCircle(x + tw + 4, bt.y1 + 3, 2, 0); cg.drawCircle(x + tw + 4, bt.y1 + 3, 1, 0); }
  memset(bt.on, 0, sizeof(bt.on)); memset(bt.side, 0, sizeof(bt.side));
  for (int Y = 0; Y < 52; Y++) for (int X = 0; X < 128; X++) {
    const uint8_t *q = canvas[Y][X];
    if (q[0] | q[1] | q[2]) { bt.on[Y][X >> 5] |= 1u << (X & 31); bt.ink[X] = q[0] << 16 | q[1] << 8 | q[2]; }
  }
  for (int Y = 1; Y < 52; Y++) for (int X = 1; X < 128; X++)   // 2 LEDs deep, the small degree sign 1
    if (!btAt(X, Y) && (btAt(X - 1, Y - 1) || (X < bt.deg && btAt(X - 2, Y - 2)))) bt.side[Y][X >> 5] |= 1u << (X & 31);
}
static bool btHole(int X, int Y) {                 // inside the degree sign's ring: the sky shows there
  bool l = false, r = false, u = false, d = false;
  for (int k = 1; k < 7; k++) { l |= X - k >= bt.deg && btAt(X - k, Y); r |= btAt(X + k, Y); u |= btAt(X, Y - k); d |= btAt(X, Y + k); }
  return l && r && u && d;
}
// light: 0 = day, 1 = around sunrise and sunset (a little warmer), 2 = night (moonlight, only the side keeps the theme's color)
static void tempDraw(int light) {
  uint32_t near[3][4] = {};                        // the rows above, here and below: digits and side, one LED wider on both sides
  auto wide = [](int Y, uint32_t *o) {
    uint32_t a[4]; for (int i = 0; i < 4; i++) a[i] = Y < 52 ? bt.on[Y][i] | bt.side[Y][i] : 0;
    for (int i = 0; i < 4; i++) o[i] = a[i] | a[i] << 1 | (i ? a[i - 1] >> 31 : 0) | a[i] >> 1 | (i < 3 ? a[i + 1] << 31 : 0);
  };
  wide(0, near[2]);
  for (int Y = 0; Y < 52; Y++) {
    memmove(near[0], near[1], sizeof(near[0]) * 2); wide(Y + 1, near[2]);
    const float v = budClamp((Y - bt.y1) / 35.0f);
    uint32_t was = 0x1000000, front = 0, side = 0;   // worked out once a row (a rainbow has more)
    for (int X = 40; X < 128; X++) {
      const int i = X >> 5; const uint32_t b = 1u << (X & 31);
      const bool on = bt.on[Y][i] & b, sd = bt.side[Y][i] & b;
      if (on || sd) {
        const uint32_t ink = bt.ink[X] ? bt.ink[X] : th().main;
        if (ink != was) {
          was = ink; front = digitFront(ink, digitLow(ink), v); side = digitSide(ink);
          if (light == 1) front = mix(front, 0xFF8C50, 0.15f);
          if (light == 2) { front = mix(mix(0xF4F6FF, 0xB4BEDC, v), front, 0.12f); side = mix(side, 0, 0.2f); }
        }
        px(X, Y, on ? front : side);
      } else if ((near[0][i] | near[1][i] | near[2][i]) & b) { if (X < bt.deg || !btHole(X, Y)) px(X, Y, 0); }
      else if (light != 2) {
        int n = 0;
        for (int q = -1; q <= 1; q++) for (int p = -1; p <= 1; p++) n += btAt(X - 4 + p, Y - 4 + q);
        if (n) for (int k = 0; k < 3; k++) canvas[Y][X][k] = canvas[Y][X][k] * (14 - n) / 14;
      }
    }
  }
}
static bool wxHere() {
  if (!(wx.ok && millis() - wx.at < 2UL * 3600 * 1000) && geoOk) {
    String here = String(geoUsesF() ? "F," : "C,") + String(geoLat, 3) + "," + String(geoLon, 3);
    wxAsk(here, wxDue(here, 0) & WJ_FC, 0);
  }
  return wx.ok && millis() - wx.at <= 2UL * 3600 * 1000;
}
// Holiday buddy: today's outfit (HO_*), or -1 for an ordinary day. A birthday or anniversary in the dates list
// (when the show has a dates item), then a built-in holiday, then the date of any countdown in the show (a party).
// Worked out at most every 10 minutes.
static int budOutfit() {
  static int cached = -1; static uint32_t at = 0; static bool have = false;
  if (!timeValid()) return -1;
  if (have && millis() - at < 600000UL) return cached;
  have = true; at = millis(); cached = -1;
  time_t now = time(nullptr); struct tm lt; localtime_r(&now, &lt);
  bool dates = false;
  for (auto &it : playlist) if (it.type == 'b') dates = true;
  if (dates) { auto h = datesComing(0, 1); if (!h.empty()) return cached = h[0].kind == 'a' ? HO_HEART : HO_BDAY; }
  for (int i = 0; i < N_HOLIDAYS; i++) {
    int m, d; holidayDay(i, lt.tm_year + 1900, m, d);
    if (m == lt.tm_mon + 1 && d == lt.tm_mday) return cached = HOLIDAYS[i].bud;
  }
  for (auto &it : playlist) if (it.type == 'd' && countdownDays(it.extra, nullptr) == 0) return cached = HO_BDAY;
  return cached;
}
// Which cameo this screen gets (call once as it starts). weatherItem = the weather screen itself (always).
// On a holiday, birthday or countdown day the buddy wears the day's outfit instead of acting out the weather.
uint8_t budPick(bool weatherItem) {
  budSlot = weatherItem; cuFree();
  if (noBuddy) return BUD_NONE;
  if (budForce == BUD_DEMO || budForce == BUD_HOL_DEMO) return budForce;
  if (!weatherItem && budLast && millis() - budLast < 120000UL) return BUD_NONE;
  uint8_t k = budForce;
  int o = k ? -1 : budOutfit();
  if (o >= 0) k = BUD_HOL + o;
  if (!k && (weatherItem || wxHere())) {
    int kind = wxKind(wx.code);
    bool f = wx.key.startsWith("F");
    k = (kind == WX_RAIN || kind == WX_STORM) ? BUD_RAIN : kind == WX_SNOW ? BUD_SNOW :
        wx.feels >= (f ? 85 : 29) ? BUD_HOT : wx.feels <= (f ? 40 : 4) ? BUD_COLD :
        kind == WX_SUN || kind == WX_PARTLY ? (wx.day ? BUD_SUN : BUD_NONE) : BUD_CLOUD;
  }
  if (k) budLast = millis();
  return k;
}
// "Match the weather": snow or rain while it does, else no effect. A weather item uses its own town's weather; a
// clock uses the weather the show fetched last (up to 2 hours old), or else fetches the weather where the screen is.
uint8_t wxMatchFx() {
  if (!wxHere()) return FX_NONE;
  int k = wxKind(wx.code);
  return k == WX_SNOW ? FX_SNOW : (k == WX_RAIN || k == WX_STORM) ? FX_RAIN : FX_NONE;
}
static const char *wxWord(int c, bool day) {
  if (day && c <= 1) return c ? "MOSTLY SUNNY" : "SUNNY";
  if (c == 0) return "CLEAR"; if (c == 1) return "MOSTLY CLEAR"; if (c == 2) return "PARTLY CLOUDY"; if (c == 3) return "CLOUDY";
  if (c == 45 || c == 48) return "FOG"; if (c >= 51 && c <= 57) return "DRIZZLE"; if (c >= 61 && c <= 67) return "RAIN";
  if (c >= 71 && c <= 77) return "SNOW"; if (c >= 80 && c <= 82) return "SHOWERS"; if (c == 85 || c == 86) return "SNOW SHOWERS";
  if (c >= 95) return "THUNDERSTORM"; return "";
}
// Moon phase from the date (no internet needed): 0 new, 1 waxing crescent, 2 first quarter, 3 waxing gibbous, 4 full,
// 5 waning gibbous, 6 last quarter, 7 waning crescent. The icons are drawn as seen from the north (waxing = lit on
// the right); south of the equator the lit side flips, which is the mirror phase.
static const char *const MOON_NAME[] = {"NEW MOON", "WAXING CRESCENT", "FIRST QUARTER", "WAXING GIBBOUS", "FULL MOON",
                                        "WANING GIBBOUS", "LAST QUARTER", "WANING CRESCENT"};
static int moonPhase() {
  if (!timeValid()) return 1;
  const double SYN = 29.530588853;                 // days from new moon to new moon
  double age = fmod((time(nullptr) - 947182440.0) / 86400.0, SYN);   // 947182440 = new moon, 2000-01-06 18:14 UTC
  if (age < 0) age += SYN;
  return (int)(age / SYN * 8 + 0.5) % 8;
}
static int moonIcon(int phase, float lat) { return lat < 0 ? (8 - phase) % 8 : phase; }
static float wxLat(const ShowItem &it) { int c = it.extra.indexOf(','); return c < 0 ? 0 : it.extra.substring(c + 1).toFloat(); }
// Icons: shaded sprites with hard edges drawn by tools/make-wxicons.mjs (wx_icons.h), animated here with drifting clouds, a turning
// sun, rain streaks, swaying snowflakes, twinkling stars and lightning flashes.
static void wxPx(int x, int y, uint32_t c) {
  if (wxAlpha == 255) { px(x, y, c); return; }
  if ((unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H) return;
  uint8_t *q = canvas[y][x];
  for (int i = 0; i < 3; i++) q[i] = (q[i] * (255 - wxAlpha) + (c >> (16 - 8 * i) & 255) * wxAlpha) / 255;
}
#if HAS_FINE
static void fineBlend(int X, int Y, uint8_t r, uint8_t g, uint8_t b) {   // one LED of a 256x128 wall, see-through under wxAlpha 255
  if (wxAlpha < 255) {
    if ((unsigned)X >= (unsigned)FINE_W || (unsigned)Y >= (unsigned)FINE_H) return;
    const int x = X >> 1, y = Y >> 1, a = wxAlpha;
    const uint8_t *q = canvas[y][x];
    if (fine->has[y][x] && !memcmp(q, fine->key[y][x], 3)) q = fine->rgb[Y][X];
    r = (q[0] * (255 - a) + r * a) / 255; g = (q[1] * (255 - a) + g * a) / 255; b = (q[2] * (255 - a) + b * a) / 255;
  }
  finePut(canvas, X, Y, r, g, b);
}
static void fineBlend(int X, int Y, uint32_t c) { fineBlend(X, Y, c >> 16, c >> 8, c); }
static void fineSprite(const WxSprite2 &s2, int X, int Y) {   // X, Y = the sprite's center, in LEDs of a 256x128 wall
  const uint16_t *q = s2.px;
  for (int j = 0; j < s2.h && Y + s2.oy + j < 2 * wxClipY; j++) for (int i = 0; i < s2.w; i++, q++)
    if (const uint16_t c = *q) fineBlend(X + s2.ox + i, Y + s2.oy + j, (c >> 11) << 3 | (c >> 13), ((c >> 5) & 63) << 2 | ((c >> 9) & 3), (c & 31) << 3 | ((c >> 2) & 7));
}
// The fall below with every LED (positions in LEDs): thin slanted streaks, small six-armed flakes.
static void fineFall(bool snow, int X0, int w, int Y0, int h, int n, uint32_t frame) {
  for (int i = 0; i < n; i++) {
    const int X = X0 + (i * 74) % w, Y = (int)((snow ? frame * 2 / 3 : frame * 5) + i * 22) % h;
    if (!snow) { for (int k = 0; k < 7; k++) for (int d = 0; d < 2; d++) if (Y >= k) fineBlend(X - (Y - k) / 4 + d, Y0 + Y - k, k < 4 ? 0x46AAFF : 0x2A6EB4); continue; }
    static const uint8_t FL[7] = {0x08, 0x49, 0x2A, 0x1C, 0x2A, 0x49, 0x08};
    const int sx = X + (sin8(frame * 3 + i * 50) - 128) / 32;
    for (int j = 0; j < 7; j++) for (int k = 0; k < 7; k++) if (FL[j] >> k & 1) fineBlend(sx + k - 3, Y0 + Y + j - 3, 0xFFFFFF);
  }
}
#endif
static void wxSprite(int id, int x, int y) {      // x, y = the sprite's center
#if HAS_FINE
  if (fineOn()) { fineSprite(WX_SPR2[id], 2 * x, 2 * y); return; }
#endif
  const WxSprite &sp = WX_SPR[id];
  const uint8_t *p = sp.px;
  int x0 = x + sp.ox, y0 = y + sp.oy;
  for (int j = 0; j < sp.h && y0 + j < wxClipY; j++) for (int i = 0; i < sp.w; i++, p++) {
    const uint8_t *e = WX_PAL + *p * 3;            // palette entry: alpha, RGB565 hi, lo
    uint8_t a = e[0] * wxAlpha / 255;
    int X = x0 + i, Y = y0 + j;
    if (!a || (unsigned)X >= (unsigned)W || (unsigned)Y >= (unsigned)H) continue;
    uint16_t c = e[1] << 8 | e[2];
    uint8_t r = (c >> 11) << 3 | (c >> 13), g = ((c >> 5) & 63) << 2 | ((c >> 9) & 3), b = (c & 31) << 3 | ((c >> 2) & 7);
    uint8_t *q = canvas[Y][X];
    if (a == 255) { q[0] = r; q[1] = g; q[2] = b; continue; }
    q[0] = (q[0] * (255 - a) + r * a) / 255; q[1] = (q[1] * (255 - a) + g * a) / 255; q[2] = (q[2] * (255 - a) + b * a) / 255;
  }
}
// Rain drops (2 px, slanted fall) or snowflakes (solid plus) falling through rows [y0, y0+h) across x0..x0+w.
static void wxFall(bool snow, int x0, int w, int y0, int h, int n, uint32_t frame) {
#if HAS_FINE
  if (fineOn()) { fineFall(snow, 2 * x0, 2 * w, 2 * y0, 2 * h, n, frame); return; }
#endif
  for (int i = 0; i < n; i++) {
    int x = x0 + (i * 37) % w, sp = snow ? 1 : 5;
    int y = (int)((frame * sp / (snow ? 3 : 2) + i * 11) % h);
    if (snow) {
      int sx = x + (sin8(frame * 3 + i * 50) - 128) / 64;
      wxPx(sx, y0 + y, 0xFFFFFF); wxPx(sx - 1, y0 + y, 0xFFFFFF); wxPx(sx + 1, y0 + y, 0xFFFFFF);   // solid white plus
      wxPx(sx, y0 + y - 1, 0xFFFFFF); wxPx(sx, y0 + y + 1, 0xFFFFFF);
    } else {
      int sx = x - y / 4;
      wxPx(sx, y0 + y, 0x46AAFF); wxPx(sx, y0 + y - 1, 0x46AAFF);                       // solid 2 px drop
    }
  }
}
static void wxStars(int cx, int cy, uint32_t frame) {
  static const int8_t S[][2] = {{-17, -12}, {13, -16}, {18, 4}, {-19, 9}, {4, 17}};
  for (int i = 0; i < 5; i++) pxAdd(cx + S[i][0], cy + S[i][1], 0xFFFFFF, sin8(frame * 3 + i * 51));
}
// The big fog, rain, storm and snow of the "now" screen, 41 x 45 around cx, cy, each LED by LED.
static int wxWave(int a) { return (int)sin8(a) - 128; }
// Fog: a tall fir with smaller ones further back (the 5 days' fog, wgFog, up close).
static uint32_t wxFir(int dx, int d, uint32_t lit, uint32_t dark) {   // d rows under the tip, dx from the trunk; 0 = no tree here
  if (d < 0) return 0;
  const int in = d % 7, w = d < 2 ? 0 : d / 7 * 2 + (in * 5 + 3) / 7;   // tiers of branches, 7 rows each
  if (abs(dx) > w || (in == 6 && (dx + w) & 1 && w > 2)) return 0;
  return dx > 0 || in > 4 ? dark : lit;
}
// Smooth noise over the picture, worked out at every 4th LED of every 2nd row and blended in between: row(y) readies
// row y (go down from 0), at(x) reads it, 0..1.
struct FogNoise {
  float kx, ky, x0, y0, z; float a[33], b[33]; int have;
  FogNoise(float kx_, float ky_, float x0_, float y0_, float z_) : kx(kx_), ky(ky_), x0(x0_), y0(y0_), z(z_), have(-1) { fill(b, 0); }
  void fill(float *o, int y) { for (int i = 0; i < 33; i++) o[i] = skNoise(i * 4 * kx + x0, y * ky + y0, z); }
  void row(int y) {
    while (have < y / 2) { have++; memcpy(a, b, sizeof(a)); fill(b, have * 2 + 2); }
    if (y & 1) for (int i = 0; i < 33; i++) mid[i] = (a[i] + b[i]) / 2; else memcpy(mid, a, sizeof(a));
  }
  float mid[33];
  float at(int x) const { const int i = x >> 2; return mid[i] + (mid[i + 1] - mid[i]) * (x & 3) * 0.25f; }
};
// A foggy sky: low gray cloud across the whole panel that hangs in soft lumps, drifts slowly and breaks up into dots.
static void fogDeck(uint32_t f, bool day) {
  static const uint8_t DOTS[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  const float d = f * 0.012f, lum = day ? 1 : 0.5f;
  FogNoise big(0.055f, 0.10f, d, 3, d * 0.5f), small(0.13f, 0.26f, d * 1.6f, 20, d + 7);
  for (int y = 0; y < 30; y++) {
    big.row(y); small.row(y);
    for (int x = 0; x < W; x++) {
      const float n = big.at(x) * 0.65f + small.at(x) * 0.35f, cover = (15 + n * 20 - y) / 13;   // under 1: fewer and fewer dots
      if (cover * 16 <= DOTS[y & 3][x & 3]) continue;
      const float v = std::max(34.f, (150 - y * 4.2f) * (0.62f + 0.76f * n)) * lum;
      px(x, y, (int)(v * 0.92f) << 16 | (int)v << 8 | std::min(255, (int)(v * 1.14f)));
    }
  }
}
// The firs in a bank of mist that rolls over their feet and runs out to the right, under the number (drawn later). It is
// gone by the line with the high and the low.
static void wxFog(int cx, int cy, uint32_t f, bool day) {
  static const int N = 92, END = 54;
  const float d = f * 0.02f;
  float far[N], near[N]; uint8_t farA[N], nearA[N], wispA[N]; float wisp[N];   // per column: where each veil starts and how thick it is
  for (int x = 0; x < N; x++) {
    const float out = budSmooth((x - 32) / 60.f);  // past the trees it sinks and thins
    far[x] = cy + wxWave(x * 6 - f) / 45.f + wxWave(x * 13 + f / 2) / 80.f + out * 26;
    near[x] = cy + 8 + wxWave(x * 8 - f + 120) / 50.f + wxWave(x * 11 + f / 2 + 180) / 90.f + out * 16;
    farA[x] = 255 * (1 - budSmooth((x - 34) / 34.f)); nearA[x] = 255 * (1 - budSmooth((x - 40) / 54.f));
    wispA[x] = 128 * (1 - budSmooth((x - 34) / 22.f)) * budSmooth(x / 6.f);
    wisp[x] = x < 60 ? cy - 4.5f + 7 * skNoise(x * 0.06f + d * 2, 40, d * 0.3f) + x * 0.06f : 0;
  }
  const uint32_t back[2] = {0x1E5A40, 0x143E2C}, front[2] = {day ? 0x37B468u : 0x288250u, day ? 0x1E7D46u : 0x165A34u};
  const float lum = day ? 1 : 0.62f;
  FogNoise roll(0.07f, 0.22f, d, 0, d * 0.4f);
  for (int y = std::max(0, cy - 20); y < END; y++) {
    roll.row(y);
    const float melt = budSmooth((END - y) / 9.f) / 255;
    for (int x = 0; x < N; x++) {
      const int dx = x - cx; const bool tree = abs(dx) < 23 && y < cy + 24;
      const float n = roll.at(x); uint8_t *q = canvas[y][x];
      auto veil = [&](float a, float g) {
        if (a <= 0.01f) return;
        const int k = std::min(a, 0.94f) * 256; g *= lum; const int v[3] = {(int)g, (int)g + 7, std::min(255, (int)g + 18)};
        for (int i = 0; i < 3; i++) q[i] = (q[i] * (256 - k) + v[i] * k) >> 8;
      };
      if (tree) for (int s = 0; s < 2; s++) if (const uint32_t t = s ? wxFir(dx - 13, y - cy + 8, back[0], back[1]) : wxFir(dx + 12, y - cy + 11, back[0], back[1])) px(x, y, t);
      if (y >= far[x] && farA[x]) veil(std::min(0.62f, 0.15f + (y - far[x]) * 0.10f) * (0.6f + 0.7f * n) * farA[x] * melt, 91 + 50 * n);
      if (tree) if (const uint32_t t = wxFir(dx + 1, y - cy + 20, front[0], front[1])) px(x, y, t);
      if (wispA[x]) { const float c = fabsf(y - wisp[x]); if (c < 3.5f) veil(wispA[x] * (1 - c / 3.5f) / 256, 150); }   // a wisp across the trees
      if (y >= near[x] && nearA[x]) veil(std::min(0.95f, 0.14f + (y - near[x]) * 0.12f) * (0.55f + 0.75f * n) * nearA[x] * melt, 137 + 70 * n);
    }
  }
}
// Rain in two depths that splashes on the ground; in a storm a forked bolt stands for half a second, every other one mirrored.
static void wxRainBig(int cx, int cy, uint32_t f, bool storm) {
  const int top = cy + 4, rows = 20;
  const uint32_t q = f % 50; const bool bolt = storm && (q < 4 || (q > 5 && q < 18));
  for (int i = 0; i < 15; i++) {
    const int lane = i * 7 % 15; const bool near = i % 3;
    const int y = (int)((f * (near ? 5 : 3) / 4 + lane * 13) % (rows + 4)), x = cx - 10 + i * 2;
    for (int k = 0; k < (near ? 4 : 2); k++) if (y >= k && y - k < rows) wxPx(x - (y - k) / 4, top + y - k, !near ? 0x24589A : k == 0 ? 0xBEE6FF : k < 3 ? 0x46AAFF : 0x2A6EB4);
    if (near && y >= rows) { const int s = y - rows + 1; for (int e = -1; e <= 1; e += 2) wxPx(x - 5 + e * s, top + rows - (s == 2), 0x82C8FF); }
  }
  if (bolt) {
    static const int8_t P[] = {5, 4, 4, 3, 2, 2, 1, 0, 0, -1, 3, 3, 2, 1, 1, 0, -1, -1, -2, -3, -3, -4};
    const int m = f / 50 % 2 ? -1 : 1;
    for (int y = 0; y < 22; y++) {
      const int x = cx + m * P[y];
      wxPx(x - 1, top - 2 + y, 0xFFC828); wxPx(x, top - 2 + y, 0xFFFFDC); if (y < 17) wxPx(x + 1, top - 2 + y, 0xFFE650);
    }
    for (int x = -1; x < 4; x++) wxPx(cx + m * x, top + 7, 0xFFF096);
    for (int k = 0; k < 6; k++) wxPx(cx + m * (3 + k), top + 9 + k, k < 4 ? 0xFFE650 : 0xFFC828);
  }
  skCloud(cx + 1, cy + 5, storm ? 1 : 0, 1.05f, storm ? 4 : 2, f * 0.04f, bolt && q < 8 ? SK_FLASH : storm ? SK_STORM : SK_RAIN, 0, 47, nullptr);
}
// Snow: a few big crystals among small flakes, onto a drift.
static void wxSnowBig(int cx, int cy, uint32_t f) {
  static const uint8_t FL[5] = {0x15, 0x0E, 0x1B, 0x0E, 0x15};
  const int top = cy + 3, bot = cy + 24;
  for (int x = -18; x <= 18; x++) {
    const int h = std::max(1, (int)lroundf((4.6f + 1.2f * sinf(x * 0.33f + 1)) * (1 - x * x / 380.0f)));
    for (int j = 0; j < h; j++) wxPx(cx + x, bot - j, j == h - 1 ? 0xFFFFFF : j == h - 2 ? 0xC8DCFF : 0x8CAADC);
  }
  for (int i = 0; i < 11; i++) {
    const bool big = i % 4 == 0;
    const int y = top + (int)((f / (big ? 3 : 4) + i * (big ? 6 : 5) + i / 4) % 20), x = cx - 13 + i * 10 % 29 + wxWave(f * 2 + i * 50) / 60;
    if (!big) { wxPx(x, y, 0xFFFFFF); if (i & 1) wxPx(x + 1, y, 0x96B4E6); continue; }
    for (int j = 0; j < 5; j++) for (int k = 0; k < 5; k++) if (FL[j] >> k & 1) wxPx(x + k - 2, y + j - 2, (j == 2) != (k == 2) ? 0xFFFFFF : 0xAAD2FF);
  }
  skCloud(cx + 1, cy + 4, 2, 1.05f, 3, f * 0.04f, SK_WHITE, 0, 47, nullptr);
}
static void wxIcon(int kind, bool day, int moon, uint32_t frame, int cx, int cy) {
  const bool flash = kind == WX_STORM && (frame / 4) % 12 < 2;
#if HAS_FINE
  if (fineOn()) {                                  // 256x128 walls: sprites with every LED
    const int drift = (sin8(frame * 2) - 128) / 64, sunF = (frame / 5) % 6;
    switch (kind) {
      case WX_SUN:
        if (day) wxSprite(WXS_SUN0 + sunF, cx, cy); else { wxStars(cx, cy, frame); wxSprite(WXS_MOON4, cx, cy); }   // clear night: full moon
        break;
      case WX_PARTLY:
        if (day) wxSprite(WXS_SUNS0 + sunF, cx - 7, cy - 7); else { wxStars(cx, cy, frame); wxSprite(WXS_MOONS0 + moon, cx - 7, cy - 7); }
        wxSprite(WXS_CLOUD_L, cx + 3 + drift, cy + 6);
        break;
      case WX_CLOUD: wxSprite(WXS_CLOUD_B, cx - 4 - drift, cy - 6); wxSprite(WXS_CLOUD_L, cx + 3 + drift, cy + 5); break;
      case WX_FOG:
        wxSprite(WXS_CLOUD_M, cx + 1, cy - 5);
        for (int i = 0; i < 3; i++) { cg.rgb(i == 1 ? 0xA0A8B8 : 0x8C94A4); cg.drawFastHLine(cx - 15 + ((frame / 6 + i * 3) % 6), cy + 10 + i * 4, 26, 0); }
        break;
      case WX_RAIN: case WX_STORM:
        wxFall(false, cx - 12, 26, cy + 4, cy < 20 ? 13 : 20, 8, frame);   // the fuller screen: something is right below
        if (flash) wxSprite(WXS_BOLT, cx + 1, cy + 12);
        wxSprite(flash ? WXS_CLOUD_L : kind == WX_STORM ? WXS_CLOUD_D : WXS_CLOUD_M, cx + 1, cy - 6);
        break;
      case WX_SNOW:
        wxFall(true, cx - 13, 28, cy + 3, cy < 20 ? 13 : 20, 9, frame);
        wxSprite(WXS_CLOUD_L, cx + 1, cy - 6);
        break;
    }
    return;
  }
#endif
  const bool two = smOn();                         // two stacked P5: the temperature is close below
  const float t = frame * 0.04f, sway = 1.5f * sinf(t * 0.5f); const int lo = std::max(0, cx - 24), hi = cx + 24;
  switch (kind) {
    case WX_SUN: if (day) skSun(cx, cy, two ? 9 : 10.5f, t + 40, two ? 0.95f : 1); else { wxStars(cx, cy, frame); wxSprite(WXS_MOON4, cx, cy); } break;   // clear night: full moon
    case WX_PARTLY: {
      const float at[] = {cx - 7.f, cy - (two ? 5.f : 6.f), two ? 7.5f : 8.5f};
      if (day) skSun(at[0], at[1], at[2], t + 40, two ? 0.8f : 1); else { wxStars(cx, cy, frame); wxSprite(WXS_MOONS4, cx - 7, cy - 7); }   // full: a half one behind a cloud reads as a chimney
      skCloud(cx + 3 + sway, cy + (two ? 16 : 19), 3, two ? 0.95f : 1.05f, 1, t, SK_WHITE, lo, hi, day ? at : nullptr);
      break;
    }
    case WX_CLOUD:
      skCloud(cx - 4 - sway, cy + (two ? 3 : 6), 2, 0.85f, 5, t + 9, SK_GRAY, lo, hi, nullptr);
      skCloud(cx + 2 + sway, cy + (two ? 16 : 21), 3, two ? 0.95f : 1.05f, 1, t, SK_WHITE, lo, hi, nullptr);
      break;
    case WX_FOG: if (two) wgFog(cx, 9, frame); else wxFog(cx, cy + 2, frame, day); break;
    case WX_RAIN: case WX_STORM:
      if (!two) { wxRainBig(cx, cy, frame, kind == WX_STORM); break; }
      wxFall(false, cx - 12, 26, cy + 4, 13, 8, frame);
      if (flash) wxSprite(WXS_BOLT, cx + 1, cy + 12);
      skCloud(cx + 1, cy + 5, kind == WX_STORM ? 1 : 0, 1, kind, t, flash ? SK_FLASH : kind == WX_STORM ? SK_STORM : SK_RAIN, lo, hi, nullptr);
      break;
    case WX_SNOW:
      if (!two) { wxSnowBig(cx, cy, frame); break; }
      wxFall(true, cx - 13, 28, cy + 3, 13, 9, frame);
      skCloud(cx + 1, cy + 4, 2, 1, 3, t, SK_WHITE, lo, hi, nullptr);
      break;
  }
}
// Small icons for the column screens (5 days, next hours), with rain/snow falling and the storm flashing.
static void wxMini(int kind, int cx, int cy, uint32_t frame) {
  if (kind == WX_RAIN || kind == WX_STORM || kind == WX_SNOW) wxFall(kind == WX_SNOW, cx - 6, 13, cy + 2, 8, 3, frame);
  if (kind == WX_STORM && wxAlpha == 255 && (frame / 4) % 12 < 2) { FineMask fm; cg.rgb(0xFFF07A); cg.drawLine(cx + 1, cy + 2, cx - 2, cy + 6, 0); cg.drawLine(cx - 2, cy + 6, cx + 1, cy + 6, 0); cg.drawLine(cx + 1, cy + 6, cx - 2, cy + 10, 0); }
  const float t = frame * 0.04f;
  const bool fine = fineOn();                      // (256x128 walls keep their sprites)
  if (!fine) switch (kind) {
    case WX_SUN: skSunCalm(cx + 0.5f, cy + 1.5f, 4.9f, t + 40, 0.69f); return;
    case WX_CLOUD: skCloud(cx - 3 - 0.8f * sinf(t * 0.5f), cy + 2, 2, 0.4f, 5, t, SK_GRAY, 0, W - 1, nullptr); skCloud(cx + 1 + 0.8f * sinf(t * 0.5f), cy + 7, 3, 0.52f, 1, t, SK_WHITE, 0, W - 1, nullptr); return;
    case WX_PARTLY: { const float at[] = {cx - 2.5f, cy - 0.5f, 4.2f}; skSunCalm(at[0], at[1], at[2], t + 40, 0.55f); skCloud(cx + 1.5f + 0.8f * sinf(t * 0.5f), cy + 7, 3, 0.5f, 1, t, SK_WHITE, 0, W - 1, at); return; }
    default: skCloud(cx + 1.5f, cy + 3, kind & 3, 0.52f, kind, t, kind == WX_SNOW ? SK_WHITE : kind == WX_STORM ? wxAlpha == 255 && (frame / 4) % 12 < 2 ? SK_FLASH : SK_STORM : SK_RAIN, 0, W - 1, nullptr); return;
  }
  wxSprite(WXS_MINI0 + kind, kind == WX_SUN || kind == WX_PARTLY || kind == WX_CLOUD ? cx : cx + 2, cy + 1);
}
static const uint32_t WX_DROP = 0x46AAFF, WX_PCT = 0xC8E6FF;
static void wxDrop(int x, int y) {                 // 5x5 rain drop, top-left at x, y
  FineMask fm;
  static const uint8_t D[5] = {0x04, 0x0E, 0x1F, 0x1F, 0x0E};
  for (int j = 0; j < 5; j++) for (int i = 0; i < 5; i++) if (D[j] >> (4 - i) & 1) px(x + i, y + j, WX_DROP);
}
// ---------- The extra screens (each plays for the item's seconds; the background effect carries on) ----------
static bool wxF() { return wx.key.startsWith("F"); }            // °F: mph and 12-hour times; °C: km/h and 24-hour
static int nowMin() { time_t t = time(nullptr); struct tm lt; localtime_r(&t, &lt); return lt.tm_hour * 60 + lt.tm_min; }
static int wxToday() { if (!timeValid()) return 0; time_t t = time(nullptr); struct tm lt; localtime_r(&t, &lt); return lt.tm_wday; }
static String hhmm(int mins) {                                   // "6:52 AM" or "16:33"
  int h = (mins / 60) % 24, m = mins % 60;
  String mm = String(m < 10 ? ":0" : ":") + String(m);
  if (!wxF()) return String(h) + mm;
  return String(h % 12 ? h % 12 : 12) + mm + (h < 12 ? " AM" : " PM");
}
static String hourName(int h) {                                  // "3PM" or "15H"
  h %= 24;
  if (!wxF()) return String(h) + "H";
  return String(h % 12 ? h % 12 : 12) + (h < 12 ? "AM" : "PM");
}
static uint32_t mix(uint32_t a, uint32_t b, float f) {
  uint32_t r = 0;
  for (int s = 0; s < 24; s += 8) r |= (uint32_t)(((a >> s) & 255) * (1 - f) + ((b >> s) & 255) * f + 0.5f) << s;
  return r;
}
// A color for a temperature, the same in °F and °C: lavender very cold, blue near freezing, teal and green mild,
// yellow warm, orange and red hot.
static uint32_t tempColor(float t) {
  float c = wxF() ? (t - 32) / 1.8f : t;
  static const float T[] = {-10, 0, 10, 18, 25, 32, 40};
  static const uint32_t K[] = {0xC8A0FF, 0x5096FF, 0x3CDCC8, 0x8CF050, 0xFFD23C, 0xFF7832, 0xFF2828};
  if (c <= T[0]) return K[0];
  for (int i = 1; i < 7; i++) if (c < T[i]) return mix(K[i - 1], K[i], (c - T[i - 1]) / (T[i] - T[i - 1]));
  return K[6];
}
static const char *uvWord(float u) { return u < 3 ? "LOW" : u < 6 ? "MODERATE" : u < 8 ? "HIGH" : u < 11 ? "VERY HIGH" : "EXTREME"; }
static uint32_t uvColor(float u) { return u < 3 ? 0x00E400 : u < 6 ? 0xFFE600 : u < 8 ? 0xFF7E00 : u < 11 ? 0xFF1E1E : 0xB040FF; }
// Rain or snow in the next 2 hours (15-minute steps): minutes until it starts (0 = now), -1 = none coming.
// *snow = it is snow; *ends = minutes until it stops (-1 = not within the 2 hours).
static int rainSoon(bool *snow, int *ends) {
  *snow = false; *ends = -1;
  if (!wx.mnN || !timeValid() || millis() - wx.at > 45UL * 60 * 1000) return -1;
  int now = nowMin(), start = -1;
  for (int i = 0; i < wx.mnN; i++) {
    int end = wx.mn0 + 15 * i - now;             // each step is the 15 minutes before its time
    if (end < -720) end += 1440; else if (end > 720) end -= 1440;
    if (end <= 0) continue;                       // already over
    bool wet = wx.mnRain[i] >= 0.1f;
    if (start < 0) { if (wet) { start = std::max(0, end - 15); *snow = wx.mnSnow[i] > 0; } }
    else if (!wet) { *ends = std::max(0, end - 15); break; }
  }
  return start > 0 && wx.wetNow ? 0 : start;     // it already does
}
static String rainSoonText(int m, bool snow, int ends) {
  String w = snow ? "SNOW" : "RAIN";
  auto r5 = [](int v) { return String(std::max(5, (v + 2) / 5 * 5)); };
  if (m > 0) return w + " IN " + r5(m) + " MIN";
  if (ends > 0) return w + " STOPS IN " + r5(ends) + " MIN";
  return snow ? "SNOWING NOW" : "RAINING NOW";
}
// Quarter hour i of the next 2 hours: its bar (up to maxH LEDs, by how hard it rains) and its radar color.
static int wxRainBar(int i, int maxH) {
  if (wx.mnRain[i] < 0.05f) return 0;
  return constrain((int)lroundf(maxH / 2 * (log10f(wx.mnRain[i] * 4) + 1)), 3, maxH);
}
static uint32_t wxRainColor(int i) {
  float rate = wx.mnRain[i] * 4;                 // mm per hour
  return wx.mnSnow[i] > 0 ? 0xDCF0FF : rate < 2.5f ? 0x32D250 : rate < 7.6f ? 0xFFD200 : rate < 25 ? 0xFF8C00 : 0xFF1E1E;
}
// Rain or snow coming: a radar-colored bar for every 15 minutes of the next 2 hours (height = how hard).
static void drawRainSoon(const ShowItem &it, uint32_t frame, uint32_t ms) {
  bool snow; int ends, m = rainSoon(&snow, &ends);
  labelC(rainSoonText(m, snow, ends), W / 2, 1, snow ? 0xFFFFFF : WX_PCT);
  const int base = 51;
  float grow = std::min(1.f, ms / 600.f);
  for (int i = 0; i < wx.mnN; i++) {
    int h = (int)(wxRainBar(i, 36) * grow);
    uint32_t c = wxRainColor(i);
    for (int y = base - h; y < base; y++) for (int dx = 0; dx < 12; dx++) px(1 + i * 14 + dx, y, c);
  }
  for (int x = 1; x < W - 1; x++) px(x, base, 0x505A6E);
  label("NOW", 1, 55, th().acc);
  labelC("1H", 70, 55, th().dim);
  label("2H", W - 1 - labelW("2H"), 55, th().dim);
}
// Strips on small walls: wider than the panels, so they hold still on their first columns for 3 s, slide left one LED
// per frame until the last column is in, and hold 2 s (a strip that fits just stands still).
static const uint32_t STRIP_HOLD0 = 3000, STRIP_HOLD1 = 2000, STRIP_PXMS = 55;   // 18 LEDs a second (Hog: 25 too fast, 12 jerky)
static int stripMax(int w) { return std::max(0, w - vW); }                    // how far a strip w px wide slides
static uint32_t stripMs(int w) { int m = stripMax(w); return m ? STRIP_HOLD0 + m * STRIP_PXMS + STRIP_HOLD1 : 0; }
static int stripOff(uint32_t ms, int w) { return ms < STRIP_HOLD0 ? 0 : std::min(stripMax(w), (int)((ms - STRIP_HOLD0) / STRIP_PXMS)); }
static void wxMiniDN(int kind, bool day, int cx, int cy, uint32_t frame) {   // moon icons at night
  if (!day && kind == WX_PARTLY && !fineOn()) {
    wxSprite(WXS_MINI7, cx - 3, cy - 1); skCloud(cx + 1.5f, cy + 7, 3, 0.5f, 1, frame * 0.04f, SK_WHITE, 0, W - 1, nullptr);
  } else if (!day && (kind == WX_SUN || kind == WX_PARTLY)) wxSprite(kind == WX_SUN ? WXS_MINI7 : WXS_MINI8, cx, cy + 1);
  else wxMini(kind, cx, cy, frame);
}
static const char *const WX_DOW[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
// The next 12 hours and 5 days, never more (Hog, 2026-12-22: nobody waits for a longer scroll). Two stacked P5 panels
// show them in columns (xsmall.ino); every other size has a still screen each (wxwalk.ino, wxgraph.ino, xsmall.ino).
static const int WX_HOURS = 12, WX_DAYS = 5;
static int hourStripW() { return std::min(WX_HOURS + 1, wx.hrN) * SM_COL + 1; }
static int dayStripW() { return std::min(WX_DAYS, wx.fcN) * SM_COL + 1; }
// Details: wind (direction it comes from), gusts, humidity, UV index (colored by level), dew point.
static const char *const WIND_DIR[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
static void drawDetails(const ShowItem &it, uint32_t frame, uint32_t) {
  String unit = wxF() ? " MPH" : " KM/H";
  auto num = [](float v) { return isnan(v) ? String("-") : String((int)lroundf(v)); };
  String rows[5][2] = {
    {"WIND", (wx.windDir >= 0 ? String(WIND_DIR[((wx.windDir + 22) / 45) % 8]) + " " : String("")) + num(wx.wind) + unit},
    {"GUSTS", num(wx.gust) + unit},
    {"HUMIDITY", num(wx.hum) + "%"},
    {"UV INDEX", num(wx.uv) + (isnan(wx.uv) ? "" : String(" ") + uvWord(wx.uv))},
    {"DEW POINT", num(wx.dew) + (pjLabels ? "\x7f" : "")},
  };
  for (int r = 0; r < 5; r++) {
    int y = 2 + r * 12;
    label(rows[r][0], 2, y, th().acc);
    label(rows[r][1], W - 2 - labelW(rows[r][1]), y, r == 3 && !isnan(wx.uv) ? uvColor(wx.uv) : th().main);
  }
}
// Where an AQI sits within its level's part of the scale, 0..w-1.
static int aqiPos(int a, int w) {
  static const int B[] = {0, 50, 100, 150, 200, 300, 500};
  int c = aqiCat(a);
  return constrain((a - B[c]) * w / (B[c + 1] - B[c]), 0, w - 1);
}
// Air quality: the US AQI in big numbers in its color, the level, and the color scale with a marker.
static void drawAir(const ShowItem &it, uint32_t frame, uint32_t) {
  int a = aqiNow();
  if (a < 0) return;
  uint8_t c = aqiCat(a);
  labelC("AIR QUALITY", W / 2, 1, th().acc);
  String s(a);
  uint8_t f = fitBig(std::min<uint8_t>(it.font, isPJ(it.font) ? 11 : 3), s, 90, 0);   // not the huge size: it would reach the title
  printAt(s, (W - textWidth(s)) / 2, textBaseline(f, 11, 28), AQI_COLOR[c]);
  labelC(AQI_WORD[c], W / 2, 42, AQI_COLOR[c]);
  for (int k = 0; k < 6; k++) for (int x = 4 + k * 20; x < 4 + k * 20 + 19; x++) for (int y = 58; y < 61; y++) px(x, y, AQI_COLOR[k]);
  int p = 4 + c * 20 + aqiPos(a, 19);
  FineMask fm;
  for (int r = 0; r < 3; r++) for (int x = p - 2 + r; x <= p + 2 - r; x++) px(x, 53 + r, 0xFFFFFF);
}
// Sun and moon: the moon tonight (big, its phase name below), sunrise and sunset, and how long the day is.
static void sunGlyph(int x, int y, bool rise) {  // 11 x 9: an arrow (up for sunrise) over half a sun on the horizon
  FineMask fm;
  uint32_t c = rise ? 0xFFC83C : 0xFF8C32;
  for (int r = 0; r < 3; r++) { int half = rise ? r : 2 - r; for (int d = -half; d <= half; d++) px(x + 5 + d, y + r, c); }
  for (int j = 0; j < 4; j++) { int dy = 4 - j; for (int i = -4; i <= 4; i++) if (i * i + dy * dy <= 20) px(x + 5 + i, y + 4 + j, c); }
  for (int i = -5; i <= 5; i++) px(x + 5 + i, y + 8, c);
}
static float wxLatNow = 0;                        // latitude of the weather item playing (moon icon side)
static void drawSun(const ShowItem &it, uint32_t frame, uint32_t) {
  int phase = moonPhase();
  wxStars(23, 24, frame);
  wxSprite(WXS_MOON0 + moonIcon(phase, wxLatNow), 23, 24);
  if (wx.sunrise >= 0) { sunGlyph(52, 4, true); label(hhmm(wx.sunrise), 67, 5, th().main); }
  if (wx.sunset >= 0) { sunGlyph(52, 20, false); label(hhmm(wx.sunset), 67, 21, th().main); }
  if (wx.sunrise >= 0 && wx.sunset > wx.sunrise) {
    int d = wx.sunset - wx.sunrise;
    label("DAY " + String(d / 60) + "H " + String(d % 60) + "M", 52, 37, th().dim);
  }
  labelC(MOON_NAME[phase], W / 2, 55, th().acc);
}
static uint32_t wxMinMs = 0;                     // a strip's length: the screen lasts at least this long
static uint32_t wxTick = 40;                    // ms per frame of the next wxScreen
static void drawTook(uint32_t t0) { const uint32_t ms = millis() - t0; drawn.ms += ms; drawn.n++; drawn.worst = std::max(drawn.worst, ms); }
static bool wxScreen(const ShowItem &it, uint32_t &frame, WxDraw draw) {   // true = interrupted (button, new show)
#if HAS_SENSORS
  timerTag();                                      // timer.ino
#endif
  uint32_t total = std::max((it.sec ? it.sec : 10) * 1000UL, wxMinMs), start = millis();
  const uint32_t tick = wxTick;
  wxMinMs = 0; wxTick = 40;
  shownValid = false;
  drawn = {};
  uint32_t lateSteps = 0; int32_t worst = 0;      // steps that missed their 40-ms slot (logged: scroll hiccups)
  for (uint32_t k = 0; k * tick < total; k++) {   // fixed clock (40 ms); draw gets the frame's ideal time, so slides step evenly
    const uint32_t t0 = millis();
    paintBackground(it, frame);
    draw(it, frame, k * tick);
    pushCanvas(); drawTook(t0);
    frame++;
    int32_t wait = (int32_t)(start + (k + 1) * tick - millis());
    if (wait <= 0) { lateSteps++; if (-wait > worst) worst = -wait; }
    if (waitMs(wait > 0 ? wait : 1)) return true;
  }
  if (lateSteps) Serial.printf("Weather screen: %u of %u steps late, worst %d ms\n", lateSteps, (unsigned)(total / tick), (int)worst);
  return false;
}
// ---------- Weather alerts (US only: the National Weather Service, api.weather.gov, free, no key) ----------
// HTTPS (same Let's Encrypt root as the website, so SITE_CA works), and the answer can be 50+ KB of text, so it is
// read as a stream and only a few fields are kept per alert: event ("Winter Storm Warning"), ends/expires, and the
// message type (cancellations are skipped). Warnings/emergencies = level 3 (red), watches 2 (orange), advisories
// and alerts 1 (yellow); statements and outlooks are left out. Checked at most every 10 minutes per town.
static struct {
  String key; uint32_t at = 0, failAt = 0; bool covered = true; uint8_t n = 0; WxAlert a[3];
} wa;
static const uint32_t ALERT_COLOR[] = {0, 0xFFD200, 0xFF8C00, 0xFF1E1E};
static const char *const ALERT_WORD[] = {"", "ADVISORY", "WATCH", "WARNING"};
static uint8_t alertLevel(const char *ev) {
  const char *sp = strrchr(ev, ' ');
  const char *last = sp ? sp + 1 : ev;
  if (!strcmp(last, "Warning") || !strcmp(last, "Emergency")) return 3;
  if (!strcmp(last, "Watch")) return 2;
  if (!strcmp(last, "Advisory") || !strcmp(last, "Alert")) return 1;
  return 0;
}
static time_t isoTime(const char *s) {            // "2026-11-22T07:00:00-09:00" -> UTC seconds (0 if not a time)
  int Y, M, D, h, m, sec, oh = 0, om = 0; char sg = 'Z';
  if (siscanf(s, "%d-%d-%dT%d:%d:%d%c%d:%d", &Y, &M, &D, &h, &m, &sec, &sg, &oh, &om) < 6) return 0;
  Y -= M <= 2;                                     // days from 1970-01-01 (civil calendar)
  int era = (Y >= 0 ? Y : Y - 399) / 400, yoe = Y - era * 400, doy = (153 * (M + (M > 2 ? -3 : 9)) + 2) / 5 + D - 1;
  long days = era * 146097L + (yoe * 365 + yoe / 4 - yoe / 100 + doy) - 719468;
  long off = (oh * 3600L + om * 60L) * (sg == '-' ? -1 : sg == '+' ? 1 : 0);
  return (time_t)(days * 86400L + h * 3600L + m * 60L + sec - off);
}
static void alertAdd(WxAlert *list, uint8_t &n, const char *ev, time_t until) {
  uint8_t lvl = alertLevel(ev);
  if (!lvl || (until && until < time(nullptr))) return;
  char title[32];
  const char *sp = strrchr(ev, ' ');
  size_t len = std::min((size_t)(sp && sp != ev ? sp - ev : strlen(ev)), sizeof(title) - 1);
  for (size_t i = 0; i < len; i++) title[i] = toupper(ev[i]);
  title[len] = 0;
  for (uint8_t i = 0; i < n; i++)                  // the same alert for several zones or as updates: keep one
    if (list[i].level == lvl && !strcmp(list[i].title, title)) { if (until > list[i].until) list[i].until = until; return; }
  uint8_t at = n;
  if (n == 3) { at = 0; for (uint8_t i = 1; i < 3; i++) if (list[i].level < list[at].level) at = i; if (list[at].level >= lvl) return; }
  else n++;
  strcpy(list[at].title, title); list[at].level = lvl; list[at].until = until;
  std::sort(list, list + n, [](const WxAlert &a, const WxAlert &b) { return a.level > b.level; });
}
static void alertsDemo() {                         // alerts=demo: a made-up warning and watch, to see the screens
  if (wa.key == "demo") return;
  wa = {}; wa.key = "demo"; wa.at = millis();
  alertAdd(wa.a, wa.n, "Winter Storm Warning", time(nullptr) + 5 * 3600);
  alertAdd(wa.a, wa.n, "Wind Chill Watch", time(nullptr) + 30 * 3600);
}
static String alertKey(const String &extra) {
  int c1 = extra.indexOf(','), c2 = extra.indexOf(',', c1 + 1);
  return String(extra.substring(c1 + 1, c2).toFloat(), 4) + "," + String(extra.substring(c2 + 1).toFloat(), 4);
}
static void alertsGet(const String &extra) {       // runs in the task: fills wj->al, alN and alCode
  String key = alertKey(extra);
  WxAlert *got = wj->al; uint8_t &n = wj->alN;
  int &code = wj->alCode; uint32_t bytes = 0, t0 = millis();
  {
    WiFiClientSecure tls;
    tls.setCACert(SITE_CA);
    tls.setHandshakeTimeout(8);
    HTTPClient http;
    http.setConnectTimeout(5000);
    http.setTimeout(6000);
    http.setUserAgent("PocketJumbotron/1.0 (" PJ_REPO ")");   // weather.gov asks for one
    bool whole = false;                            // the answer was read to its end: the connection can take the next question
    const String url = "https://api.weather.gov/alerts/active?status=actual&point=" + key;
    const int g = gateOpen(url);
    if (g >= 0 && http.begin(tls, url)) {
      http.addHeader("Accept", "application/geo+json");
      code = http.GET(); gateDone(g, code);
      if (code < 0) {                              // why it failed (TLS error text, memory) for the log
        char err[96] = ""; tls.lastError(err, sizeof(err));
        Serial.printf("Alerts: connect failed (%s), free %u, largest block %u\n", err,
                      (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
      }
      if (code == 200) {
        static const char *const K[] = {"\"expires\":", "\"ends\":", "\"messageType\":", "\"event\":"};
        uint8_t ks[4] = {0, 0, 0, 0};
        int kk = -1, vs = 0, vl = 0;              // reading the value of K[kk]: vs 0 = before it, 1 = in "...", 2 = after '\'
        char val[48];
        time_t expires = 0, ends = 0; bool cancel = false;
        uint8_t buf[512];
        WiFiClient *st = http.getStreamPtr();
        uint32_t last = millis();
        const int len = http.getSize();            // -1 = not said
        uint64_t tail = 0;                         // the last 7 bytes: an answer in pieces (no length) ends with an empty one
        whole = !len;
        while (!whole && bytes < 150000 && millis() - t0 < 12000 && millis() - last < 4000) {
          size_t av = st->available();
          if (!av) { if (!st->connected()) break; delay(2); continue; }
          int got_n = st->readBytes(buf, std::min(av, sizeof(buf)));
          if (got_n <= 0) continue;
          bytes += got_n; last = millis();
          for (int b = 0; b < got_n; b++) {
            char c = buf[b];
            tail = (tail << 8 | (uint8_t)c) & 0xFFFFFFFFFFFFFF;
            if (len < 0 && tail == 0x0D0A300D0A0D0A) whole = true;   // "\r\n0\r\n\r\n"
            if (kk >= 0) {
              if (vs == 0) { if (c == ' ') continue; if (c == '"') { vs = 1; vl = 0; continue; } vl = 0; }   // null or a number
              else if (vs == 2) { vs = 1; if (vl < 47) val[vl++] = c; continue; }
              else if (c == '\\') { vs = 2; continue; }
              else if (c != '"') { if (vl < 47) val[vl++] = c; continue; }
              val[vl] = 0;
              if (kk == 0) expires = isoTime(val);
              else if (kk == 1) ends = isoTime(val);
              else if (kk == 2) cancel = !strcmp(val, "Cancel");
              else { if (!cancel) alertAdd(got, n, val, ends ? ends : expires); expires = ends = 0; cancel = false; }
              kk = -1;
              continue;
            }
            for (int k = 0; k < 4; k++) {
              if (c == K[k][ks[k]]) { if (!K[k][++ks[k]]) { kk = k; vs = 0; memset(ks, 0, sizeof(ks)); break; } }
              else ks[k] = c == '"';
            }
          }
          if (len >= 0 && bytes >= (uint32_t)len) whole = true;
        }
      }
      http.end();
      if (whole && tls.connected()) {              // the nearest airport's report comes along: nothing to do with the alerts
        const int c = key.indexOf(',');
        reportAsk(http, tls, key.substring(0, c).toFloat(), key.substring(c + 1).toFloat());
      }
    }
  }
  Serial.printf("Alerts %s: HTTP %d, %u bytes, %u ms, %u alerts\n", key.c_str(), code, (unsigned)bytes, (unsigned)(millis() - t0), n);
  for (uint8_t i = 0; i < n; i++) Serial.printf("  %s %s until %ld\n", got[i].title, ALERT_WORD[got[i].level], (long)got[i].until);
}
// Alerts that are still on: not past their end, and checked in the last 40 minutes (else they may be over).
static bool alertOn(const WxAlert &a) { return !a.until || a.until > time(nullptr); }
static uint8_t alertsTop() {
  if (!wa.n || !wa.at || millis() - wa.at > 40UL * 60 * 1000) return 0;
  uint8_t top = 0;
  for (uint8_t i = 0; i < wa.n; i++) if (alertOn(wa.a[i])) top = std::max(top, wa.a[i].level);
  return top;
}
static String alertUntil(time_t u) {
  if (!u) return "IN EFFECT";
  static const char *const DOW[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
  time_t now = time(nullptr); struct tm lt, nt; localtime_r(&u, &lt); localtime_r(&now, &nt);
  int h = lt.tm_hour % 12 ? lt.tm_hour % 12 : 12;
  String s = "UNTIL " + String(h) + (lt.tm_min ? (lt.tm_min < 10 ? ":0" : ":") + String(lt.tm_min) : "") + (lt.tm_hour < 12 ? " AM" : " PM");
  if (lt.tm_yday != nt.tm_yday || lt.tm_year != nt.tm_year) s += String(" ") + DOW[lt.tm_wday];
  return s;
}
static void alertTriangle(int cx, int top, uint32_t c, uint32_t mark) {   // 11 x 10 warning sign with a "!"
  FineMask fm;
  for (int r = 0; r < 10; r++) { int half = r * 5 / 9; for (int x = cx - half; x <= cx + half; x++) px(x, top + r, c); }
  for (int r = 3; r <= 6; r++) px(cx, top + r, mark);
  px(cx, top + 8, mark);
}
// One alert, full screen: a colored bar with the level ("WARNING", flashing for warnings), what it is in big
// letters (wrapped, largest font that fits) and until when. Black around everything, no effects: it should stand out.
static bool playAlert(const WxAlert &a, uint32_t ms) {
  SmallView sv;
  uint32_t col = ALERT_COLOR[a.level], start = millis(), frame = 0;
  String until = alertUntil(a.until);
  // pick the biggest Jumbo font where the title fits in at most 2 lines (3 in the thin one) between the bar and the bottom
  std::vector<String> words, lines;
  { String t = a.title; int s = 0; while (s < (int)t.length()) { int e = t.indexOf(' ', s); if (e < 0) e = t.length(); if (e > s) words.push_back(t.substring(s, e)); s = e + 1; } }
  uint8_t font = 8;
  for (uint8_t f : {11, 10, 9, 8}) {
    setFont(f);
    std::vector<String> l; String cur;
    bool fits = true;
    for (auto &w : words) {
      String tryS = cur.length() ? cur + " " + w : w;
      if (textWidth(tryS) <= 124) cur = tryS;
      else { if (cur.length()) l.push_back(cur); cur = w; if (textWidth(w) > 124) fits = false; }
    }
    if (cur.length()) l.push_back(cur);
    int maxL = f == 11 ? 1 : f == 8 ? 3 : 2;
    if (fits && (int)l.size() <= maxL && (int)l.size() * pjf->cap + ((int)l.size() - 1) * 4 <= 38) { lines = l; font = f; break; }
    lines = l;
  }
  shownValid = false;
  while (millis() - start < ms) {
    uint32_t t0 = millis();
    memset(canvas, 0, CANVAS_BYTES);
    bool lit = a.level < 3 || (millis() / 400) % 2 == 0;   // warnings flash
    if (smOn()) smAlert(a, until, lit, frame++);   // xsmall.ino
    else {
    uint32_t barC = lit ? col : 0, ink = lit ? 0 : col;
    for (int y = 0; y < 13; y++) for (int x = 0; x < W; x++) px(x, y, barC);
    if (!lit) for (int x = 0; x < W; x++) { px(x, 0, col); px(x, 12, col); }
    setFont(9);
    String word = ALERT_WORD[a.level];
    printAt(word, (W - textWidth(word)) / 2, 1 + pjf->cap, ink);
    alertTriangle(7, 2, ink, barC); alertTriangle(W - 8, 2, ink, barC);
    setFont(font);
    int lh = pjf->cap, total = lines.size() * lh + (lines.size() - 1) * 4, y = 15 + (38 - total) / 2;
    for (auto &l : lines) { printAt(l, (W - textWidth(l)) / 2, y + lh, 0xFFFFFF); y += lh + 4; }
    setFont(8);
    printAt(until, (W - textWidth(until)) / 2, 54 + pjf->cap, col);
    }
    pushCanvas();
    if (waitFrame(t0, 40)) return true;
  }
  return false;
}
static bool playAlerts(uint8_t minLevel, uint32_t ms) {   // every alert on at this level or higher; true = interrupted
  for (uint8_t i = 0; i < wa.n; i++)
    if (wa.a[i].level >= minLevel && alertOn(wa.a[i]) && playAlert(wa.a[i], ms)) return true;
  return false;
}
// Called after every other item: while a warning is on, it comes back after every 2 items (the weather item
// shows all alerts itself). Only for shows that have a weather item with alerts turned on.
void alertsBetweenItems() {
  static uint8_t gap = 0;
  bool want = false;
  for (auto &it : playlist) if (it.type == 'w' && it.alerts) { want = true; break; }
  if (!want || alertsTop() < 3) { gap = 0; return; }
  if (++gap < 2) return;
  gap = 0;
  playAlerts(3, 5000);
}

// A round = the weather item once through its screens, about half a minute on a dry day (Hog: a glance). "Now" and the
// 5 days take WX_LOOK_S and WX_DAYS_S unless the item has its own seconds. Wind, humidity, air quality and sun/moon take turns, one a
// round; while it matters (wxStrongWind, wxBadAir) wind or air plays every round, before the one whose turn it is.
// The app's wxRound (3-weather.js) works out the same: change them together.
static const uint32_t WX_LOOK_S = 6, WX_DAYS_S = 8;   // (the 5 days: Hog, 2026-12-30, 6 were too short to read them)
static const uint32_t WX_TOO_OLD = 3UL * 3600 * 1000;   // a "now" from longer ago isn't one
static bool wxStrongWind() { return !isnan(wx.gust) && wx.gust >= (wxF() ? 30 : 50); }   // mph, km/h
static bool wxBadAir() { return aqiNow() > 100; }
enum { S_NOW, S_RAINSOON, S_RADAR, S_HOURS, S_DAYS, S_WIND, S_HUMIDITY, S_DETAILS, S_AIR, S_SUN };   // in the order they play
// Which screen had the last turn, kept per town and choice of screens, so two weather items don't take each other's turns.
static uint8_t &wxLastTurn(const String &key) {
  static struct { uint32_t key; uint8_t last; } kept[6];
  static uint8_t next = 0;
  uint32_t h = 2166136261u;
  for (unsigned i = 0; i < key.length(); i++) h = (h ^ (uint8_t)key[i]) * 16777619u;
  for (auto &k : kept) if (k.key == h) return k.last;
  auto &k = kept[next++ % 6];
  k.key = h; k.last = 0;
  return k.last;
}

static void playWeather(const ShowItem &item) {
  SmallView sv;
  ShowItem it = item;
  if (it.extra.indexOf("auto") > 0 && !geoOk && !wxGetGeo(it)) return;   // the card's own town, and it isn't known yet
  if (it.extra.indexOf("auto") > 0 && it.text.isEmpty()) it.text = geoOk ? geoCity : String("Naperville");
  it.extra = wxTown(item);
  // The numbers were normally fetched while the item before this one played (wxfetch.ino). Only when there are none
  // yet, or old ones: a moving "getting weather" screen until they are in.
  if (!wxFresh(it.extra) && !wxGetting(it)) return;
  if (it.alerts == 2) alertsDemo();
  else if (wa.key != alertKey(it.extra)) wa = {};  // another town's alerts
  if (aq.key != it.extra.substring(it.extra.indexOf(',') + 1)) aq = {};
  if (it.alerts && !weatherQuick && alertsTop() && playAlerts(1, 4500)) return;   // first, so a warning is seen even without a forecast
  // No numbers, or so old that they would be wrong: with the WiFi gone, say so (a new router or password is easy to miss
  // otherwise). With the WiFi fine it is the weather service: leave the weather out until it is back.
  if (!wx.ok || wx.key != it.extra || millis() - wx.at > WX_TOO_OLD) {
    if (WiFi.status() != WL_CONNECTED) noWifiScreen(6000);
    return;
  }
  if (!wxBusy() && wxRadarDue(it, it.extra)) wxAskRadar(it.extra, it.rzoom);   // loads while the first screens play
  bool matchFx = it.effect == FX_AUTO;
  if (it.effect == FX_AUTO) it.effect = wxMatchFx();   // "match the weather": this town's, just fetched
  effectInit(it); FxGuard fxg;
  String temp = String((int)lroundf(wx.temp));
  String line2 = "H" + String((int)lroundf(wx.hi)) + " L" + String((int)lroundf(wx.lo)) + " " + upcase(it.text);
  if (line2.length() > 21) line2 = line2.substring(0, 21);
  int lPos = line2.indexOf(" L") + 1;              // the "L" (the "H" is at 0)
  int townPos = line2.indexOf(' ', lPos); if (townPos < 0) townPos = line2.length();
  int kind = wxKind(wx.code);
  wxLatNow = wxLat(it);
  pjLabels = isPJ(it.font);
  if (pjLabels) temp += '\x7f';                    // the PJ font has a degree sign
  // The line under the temperature takes turns: the sky ("PARTLY CLOUDY"), then only what matters today: rain/snow
  // on the way in the next 2 hours (or today's chance when 10% or more), strong gusts, a high UV index in the daytime,
  // unhealthy air; then feels like. Each in its own color where the color means something. The screen stays long
  // enough to show every line for 2.5 s.
  struct Say { String s; uint32_t c; };
  std::vector<Say> say;
  say.push_back({wxWord(wx.code, wx.day), th().acc});
  bool snow; int ends, soon = rainSoon(&snow, &ends);
  if (soon >= 0) say.push_back({rainSoonText(soon, snow, ends), snow ? 0xFFFFFF : WX_PCT});
  else if (!wx.wetNow && wx.fcN && !isnan(wx.fcRain[0]) && wx.fcRain[0] >= 10)
    say.push_back({String(wxKind(wx.fcCode[0]) == WX_SNOW ? "SNOW " : "RAIN ") + String((int)lroundf(wx.fcRain[0])) + "%", th().acc});
  bool amtSnow; String amt = wgAmount(0, &amtSnow);
  if (amt.length()) say.push_back({(amtSnow ? "SNOW TODAY " : "RAIN TODAY ") + amt + (wxF() ? " IN" : amtSnow ? " CM" : " MM"), amtSnow ? 0xFFFFFF : WX_PCT});
  if (wxStrongWind()) say.push_back({"GUSTS " + String((int)lroundf(wx.gust)) + (wxF() ? " MPH" : " KM/H"), th().acc});
  if (wx.day && !isnan(wx.uv) && wx.uv >= 6) say.push_back({"UV " + String((int)lroundf(wx.uv)) + " " + uvWord(wx.uv), uvColor(wx.uv)});
  int aqi = aqiNow();
  if (wxBadAir()) say.push_back({"AIR " + String(aqi) + " " + (aqiCat(aqi) == 2 ? "POOR" : AQI_WORD[aqiCat(aqi)]), AQI_COLOR[aqiCat(aqi)]});
  say.push_back({"FEELS " + String((int)lroundf(wx.feels)) + (pjLabels ? "\x7f" : ""), th().acc});
  if (smOn() || fullOn()) {                        // small walls (xsmall.ino): short words; one line for everything, so high and low take a turn
    if (smOn()) for (auto &w : say) w.s = smShort(w.s);
    if (smOn() && !smTall()) say.insert(say.begin() + 1, {"", 0});
    int towns = 0;
    for (auto &p : playlist) towns += p.type == 'w';
    if (towns > 1 && it.text.length()) say.insert(say.begin(), {upcase(it.text), th().main});   // more than one town: say which
  }
  int moon = moonIcon(moonPhase(), wxLatNow);
  uint32_t total = std::max<uint32_t>((it.sec ? it.sec : WX_LOOK_S) * 1000UL, say.size() * 2500), start = millis(), frame = 0;
  uint32_t per = total / say.size();
  bool warn = alertsTop() >= 3;
  uint8_t bud = budPick(true);
  auto nowScreen = [&]() -> bool {                 // true = interrupted
  start = millis();
  shownValid = false; drawn = {};
  size_t sayWas = 99; uint32_t sayFrom = 0; bool shaped = false;
  memset(ck.on, 0, sizeof(ck.on));
  while (millis() - start < total) {
    uint32_t t0 = millis();
    const bool deep = !smOn() && !(fullOn() && wx.fcN > 1) && !fineOn();   // the temperature with its shadow
    if (deep && (!shaped || it.rainbow)) { tempShape(it, temp); shaped = true; }
    paintBackground(it, frame);
    if (smOn()) {
      size_t si = std::min<size_t>(say.size() - 1, (millis() - start) / per);
      if (si != sayWas) { sayWas = si; sayFrom = frame; }
      smNow(it, kind, moon, !budHere(bud, millis() - start), say[si].s, say[si].c, frame - sayFrom, frame);
    } else if (fullOn() && wx.fcN > 1) {           // 256x128 LEDs (xfull.ino): the next days too
      const Say &w = say[std::min<size_t>(say.size() - 1, (millis() - start) / per)];
      fullNow(it, kind, moon, w.s, w.c, frame, millis());
    } else {
    uint32_t sc[3]; const bool sky = skNow(kind, sc);
    if (deep && kind == WX_FOG) fogDeck(frame, wx.day);
    else if (sky) { skSky(0, W, 0, 42, sc, 3); skyFade(42); if (deep) cloudShadow(42); }
    if (deep) { memset(ck.on, 0, sizeof(ck.on)); ck.rec = true; }
    wxIcon(kind, wx.day, moon, frame, 23, 21); ck.rec = false;
    uint8_t f = fitBig(it.font, temp, pjLabels ? 78 : 70, 0);
    int deg = pjLabels ? 0 : 8;
    int tw = textWidth(temp), x = 48 + (80 - tw - deg) / 2, base = textBaseline(f, 2, 40);
    int y1 = digitTop(base);
    if (deep) {
      const int now = nowMin();
      const bool low = kind <= WX_PARTLY && wx.sunrise >= 0 && wx.sunset >= 0 && std::min(abs(now - wx.sunset), abs(now - wx.sunrise)) < 84;
      tempDraw(!sky ? 2 : low ? 1 : 0);
    } else {
      drawText(temp, x, base, it, millis());
      if (!pjLabels) { FineMask fm; cg.rgb(it.rainbow ? 0xFFFFFF : it.fg); cg.drawCircle(x + tw + 4, y1 + 3, 2, 0); cg.drawCircle(x + tw + 4, y1 + 3, 1, 0); }
    }
    {   // centered under the temperature; a long one slides left so it fits (the icon ends above it)
      const Say &w = say[std::min<size_t>(say.size() - 1, (millis() - start) / per)];
      int ww = labelW(w.s), wx0 = std::max(0, std::min(48 + 40 - ww / 2, W - 1 - ww));
      label(w.s, wx0, 44, w.c);
    }
    {   // "H" warm and "L" cool with 1 px after each, the numbers in the theme's main color, the town dim
      labelFont();
      int x = W / 2 - (textWidth(line2) + 2) / 2, y = pjLabels ? 55 + pjf->cap : 55;
      for (unsigned k = 0; k < line2.length(); k++) {
        uint32_t c = k == 0 ? WX_HI : (int)k == lPos ? WX_LO : (int)k < townPos ? th().main : th().dim;
        x = printAt(String(line2[k]), x, y, c);
        if (k == 0 || (int)k == lPos) x++;
      }
    }
    }
    if (warn && (millis() / 400) % 2 == 0) alertTriangle(5, 0, ALERT_COLOR[3], 0);   // a warning is on: flashing sign
    budDraw(bud, millis() - start);
    fwBehind();                                      // xfworks.ino
    pushCanvas();
    frame++;
    if (waitFrame(t0, 40)) return true;
  }
  return false;
  };
  // The screens: "now", then the extra ones the item asks for, in this order, each only when there is something to
  // show. Right / left taps step through all of them (sensors.ino sets wxNav), also those whose turn it isn't; past the
  // last or before the first goes on to the next or previous show item.
  uint16_t pg = it.wxPages;
  std::vector<uint8_t> steps = {S_NOW};
  if ((pg & WXP_RAINSOON) && rainSoon(&snow, &ends) >= 0) steps.push_back(S_RAINSOON);
  if ((pg & WXP_RADAR) && ((pg & WXP_RADAR_ALWAYS) || rainSoon(&snow, &ends) >= 0)) steps.push_back(S_RADAR);   // only when rain/snow is on the way
  if ((pg & WXP_HOURLY) && (smOn() ? wx.hrN > 0 : wgHoursOk())) steps.push_back(S_HOURS);
  if ((pg & WXP_DAYS5) && (smOn() ? wx.fcN > 0 : wgDaysOk())) steps.push_back(S_DAYS);
  std::vector<uint8_t> turns;
  if (pg & WXP_DETAILS) {
    if (!wnOn()) (wxStrongWind() ? steps : turns).push_back(S_DETAILS);   // both on one old screen
    else { (wxStrongWind() ? steps : turns).push_back(S_WIND); turns.push_back(S_HUMIDITY); }
  }
  if ((pg & WXP_AIR) && aqiNow() >= 0) (wxBadAir() ? steps : turns).push_back(S_AIR);
  if (pg & WXP_SUN) turns.push_back(S_SUN);
  const size_t always = steps.size();              // these play every round, then one of the turns
  uint8_t &lastTurn = wxLastTurn(it.extra + "/" + String((int)pg)), turn = turns.empty() ? 0 : turns[0];
  for (uint8_t s : turns) if (s > lastTurn) { turn = s; break; }
  steps.insert(steps.end(), turns.begin(), turns.end());
  wxNav = 0;
  inWeather = true;
  ShowItem graph = it;                             // the graphs have their own rain and snow, only where it's expected
  if (matchFx) graph.effect = FX_NONE;
  ShowItem quick = graph; quick.sec = 1;           // rain, wind, humidity, air and sun: as long as their walk (wxMinMs)
  ShowItem look = graph;                           // the 5 days are read at a glance
  if (!look.sec) look.sec = WX_DAYS_S;
  bool tapped = false;                             // a tap brought this one up
  for (int i = 0; i < (int)steps.size();) {
    if (i >= (int)always) {
      if (steps[i] == turn) lastTurn = turn;
      else if (!tapped) { i++; continue; }         // not its turn
    }
    tapped = false;
    bool stop = false;
    pushDither = !smOn() && (steps[i] == S_NOW || steps[i] == S_DAYS || steps[i] == S_WIND || steps[i] == S_SUN);   // skies
    switch (steps[i]) {
      case S_NOW: stop = nowScreen(); break;
      case S_RAINSOON:
        if (wwOn()) { wxMinMs = wwMs(it.sec, false, true); stop = wxScreen(quick, frame, smOn() ? swRainWalk : drawRainWalk); break; }   // xrain.ino, one P5: xwsmall.ino
        stop = wxScreen(it, frame, smOn() ? smRainSoon : drawRainSoon); break;
      case S_RADAR: {
        float lat, lon; wxLatLon(it.extra, lat, lon);
        stop = playRadar(it, lat, lon, 0);
        break;
      }
      // still screens; only two stacked P5 (and one P5 with numbers missing) have columns (xsmall.ino)
      case S_HOURS:
        if (smStillHours()) { wxMinMs = wwMs(it.sec ? it.sec : 10, pg & WXP_DOG, false); stop = wxScreen(graph, frame, smHoursWalk); break; }   // one P5 (xsmallwalk.ino)
        if (wwOn()) { wxMinMs = wwMs(it.sec ? it.sec : 10, pg & WXP_DOG, false); pushDither = true; stop = wxScreen(graph, frame, drawHoursWalk); break; }   // wxwalk.ino; dithered: the sky's dark shades would show as bands
        if (!smOn()) { wxMinMs = wgSkyMs(it.sec ? it.sec : 10); stop = wxScreen(graph, frame, drawHoursGraph); break; }
        wxMinMs = SM_FLIP_HOURS ? smFlipMs(smHourN()) : stripMs(hourStripW()); wxTick = SM_FLIP_HOURS ? 40 : STRIP_PXMS;
        stop = wxScreen(it, frame, smHours); break;
      case S_DAYS:
        if (smStillDays()) { look.effect = it.effect; stop = wxScreen(look, frame, smDays5); break; }
        if (!smOn()) { stop = wxScreen(look, frame, drawDaysGraph); break; }
        wxMinMs = SM_FLIP_DAYS ? smFlipMs(std::min(WX_DAYS, wx.fcN)) : stripMs(dayStripW()); wxTick = SM_FLIP_DAYS ? 40 : STRIP_PXMS;
        stop = wxScreen(it, frame, smDays); break;
      case S_WIND: wxMinMs = wnMs(it); stop = wxScreen(quick, frame, smOn() ? swWind : drawWind); break;   // xwind.ino
      case S_HUMIDITY: wxMinMs = wnMs(it); stop = wxScreen(quick, frame, smOn() ? swHumidity : drawWindow); break;   // xwindow.ino
      case S_DETAILS:
        stop = wxScreen(it, frame, smOn() ? smDetails : drawDetails); break;
      case S_AIR:
        if (xaOn()) { wxMinMs = wwMs(it.sec, false, 3); stop = wxScreen(quick, frame, smOn() ? swAirWalk : drawAirWalk); break; }   // xair.ino
        stop = wxScreen(it, frame, smOn() ? smAir : drawAir); break;
      case S_SUN:
        if (wwOn() && zsOk()) { wxMinMs = wwMs(it.sec, false, 2); stop = wxScreen(quick, frame, smOn() ? swSunWalk : drawSunWalk); break; }   // xsun.ino
        stop = wxScreen(it, frame, smOn() ? smSun : drawSun); break;
    }
    pushDither = false;
    if (!stop) { i++; continue; }
    int8_t nav = wxNav; wxNav = 0;
    if (buttonAction != BTN_NEXT || !nav) break;    // button, phone, sleep...: leave
    int to = i + nav;
    if (to < 0) { goBack = true; break; }           // before the first screen: the previous show item
    if (to >= (int)steps.size()) break;             // past the last: the next show item
    buttonAction = BTN_NONE; i = to; tapped = true;                // another screen of this weather item
  }
  inWeather = false;
  wxNav = 0;
}
// ---------- Trying out the sun and the clouds ----------
// 120: the picture of the now screen for every weather, by day and by night, then the five skies of the 5 days.
// 121: the sky clock, partly cloudy at noon. Made-up weather, the real one is back afterwards.
static void skDemoIcon(const ShowItem &, uint32_t frame, uint32_t ms) {
  static const struct { uint8_t kind; bool day; const char *a, *b; } S[] = {{WX_SUN, true, "SUNNY", ""}, {WX_PARTLY, true, "PARTLY", "CLOUDY"}, {WX_CLOUD, true, "CLOUDY", ""},
    {WX_RAIN, true, "RAIN", ""}, {WX_STORM, true, "THUNDER", "STORM"}, {WX_SNOW, true, "SNOW", ""}, {WX_PARTLY, false, "CLOUDS", "AT NIGHT"}};
  const auto &s = S[std::min<uint32_t>(ms / 4000, 6)];
  wxIcon(s.kind, s.day, 4, frame, 23, 21);
  label(s.a, 88 - labelW(s.a) / 2, 20, th().main); label(s.b, 88 - labelW(s.b) / 2, 31, th().main);
}
bool skDemoPlay() {                                // loop(): true = it played one
  const int k = skDemo; skDemo = 0;
  if (!k || !hlOn() || !timeValid()) return false;
  std::unique_ptr<Weather> real(new (std::nothrow) Weather(wx));
  if (!real) return false;
  if (!wx.key.length()) wx.key = "F";
  const bool f = wxF(); uint32_t frame = 0; pjLabels = true;
  ShowItem it; it.type = 'w'; it.font = 12; it.fg = th().main; it.effect = FX_NONE;
  wx.ok = true; wx.at = millis(); wx.temp = f ? 72 : 22; wx.code = 2; wx.day = true; wx.fcN = 5; wx.mnN = 0;
  for (int i = 0; i < 5; i++) { wx.fcHi[i] = f ? 72 - i * 3 : 22 - i; wx.fcLo[i] = wx.fcHi[i] - (f ? 14 : 8); wx.fcCode[i] = i > 2 ? 3 : i; wx.fcSky[i] = i; wx.fcRain[i] = wx.fcSnow[i] = wx.fcWet[i] = 0; }
  if (k == 121) { wx.sunrise = 0; wx.sunset = nowMin() * 5 / 2 + 1; it.type = 'c'; it.look = LK_SKY; it.sec = 15; playBig(it, true); }
  else { it.sec = 28; if (!wxScreen(it, frame, skDemoIcon)) { it.sec = 12; frame = 0; wxScreen(it, frame, drawDaysGraph); } }
  wx = *real;
  return true;
}
