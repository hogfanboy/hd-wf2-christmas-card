// What an airport's weather report (METAR) says about the sky and what falls from it. Plain C++, so it runs on a PC too.
// Copy in web/app/3-weather.js (obsRead, obsCode).
#pragma once
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
struct WxReport { int wet = 0; bool fog = false; int cover = -1, base = 0; };   // wet = weather code of rain, snow..., 0 = dry;
// cover 0 = clear, 1 = few, 2 = scattered, 3 = a ceiling (base = its height in 100 ft), 9 = nothing below 12,000 ft (the
// machine sees no higher), -1 = not said
static WxReport reportRead(const char *raw) {
  WxReport r;
  char t[12];
  for (int k = 0; *raw; k++) {
    while (*raw == ' ') raw++;
    size_t n = strcspn(raw, " ");
    if (!n) break;
    const size_t m = n < sizeof(t) - 1 ? n : sizeof(t) - 1;
    memcpy(t, raw, m); t[m] = 0; raw += n;
    if (!strcmp(t, "RMK")) break;                  // from here on: remarks
    if (k < 2 || n > 9) continue;                  // the airport and the time
    if (!strcmp(t, "CLR")) { if (r.cover < 0) r.cover = 9; continue; }
    if (!strcmp(t, "SKC")) { r.cover = 0; continue; }
    const bool vv = !strncmp(t, "VV", 2) && n == 5;
    const int c = vv || !strncmp(t, "BKN", 3) || !strncmp(t, "OVC", 3) ? 3 : !strncmp(t, "SCT", 3) ? 2 : !strncmp(t, "FEW", 3) ? 1 : 0;
    if (c && n >= 5) {
      const int h = atoi(t + (vv ? 2 : 3));
      if (r.cover == 9 || c > r.cover) { r.cover = c; r.base = h; }   // layers go up: the first ceiling is the lowest
      continue;
    }
    // weather: an optional - or +, then pairs of letters ("-RASN", "+TSRA", "FZFG"); VC.. = only in the vicinity
    const char *p = t; const char how = *p == '-' || *p == '+' ? *p++ : 0;
    const size_t l = strlen(p);
    if (l < 2 || l % 2 || l > 8 || strspn(p, "ABCDEFGHIJKLMNOPQRSTUVWXYZ") != l || !strncmp(p, "VC", 2)) continue;
    bool ts = false, sn = false, ra = false, dz = false, fz = false, fg = false, part = false, known = true;
    for (size_t i = 0; i < l; i += 2) {
      auto is = [&](const char *w) { return !strncmp(p + i, w, 2); };
      if (is("TS")) ts = true; else if (is("SN") || is("SG") || is("PL") || is("GS")) sn = true; else if (is("RA") || is("UP") || is("GR")) ra = true;
      else if (is("DZ")) dz = true; else if (is("FZ")) fz = true; else if (is("FG")) fg = true;
      else if (is("MI") || is("BC") || is("PR") || is("BL") || is("DR")) part = true;
      else if (!is("SH") && !is("BR") && !is("HZ") && !is("FU")) known = false;
    }
    if (!known) continue;
    if (part) { if (fg || sn) continue; }          // patches of fog, blowing snow: nothing falls
    if (fg) r.fog = true;
    const int code = ts ? 95 : sn ? (how == '-' ? 71 : how == '+' ? 75 : 73) : ra ? (fz ? 66 : how == '-' ? 61 : how == '+' ? 65 : 63) : dz ? (fz ? 56 : 51) : 0;
    if (code > r.wet) r.wet = code;
  }
  return r;
}
// Finds the newest airport report in weather.gov's list of observations, byte by byte as it arrives (up to 60 KB, never kept).
// Newest first; the ones every 5 minutes have no report (rawMessage ""), the hourly and special ones do.
struct ReportScan {
  char at[32] = "", raw[200] = "";                 // "2027-01-01T15:52:00+00:00", "KDPA 011552Z ..."
  uint8_t hit[2] = {0, 0}, vs = 0, n = 0; int8_t key = -1;
  bool feed(char c) {                              // true = found
    static const char *const K[] = {"\"timestamp\":", "\"rawMessage\":"};
    if (key >= 0) {                                // the value: vs 0 = before it, 1 = in "...", 2 = after a backslash
      char *to = key ? raw : at; const size_t room = key ? sizeof(raw) : sizeof(at);
      if (!vs) { if (c == ' ') return false; if (c == '"') { vs = 1; n = 0; to[0] = 0; return false; } key = -1; return false; }   // null
      if (vs == 1 && c == '"') { const bool found = key == 1 && n > 10 && at[0]; key = -1; return found; }
      if (vs == 1 && c == '\\') { vs = 2; return false; }
      vs = 1;
      if (n + 1u < room) { to[n++] = c; to[n] = 0; }
      return false;
    }
    for (int k = 0; k < 2; k++) {
      if (c == K[k][hit[k]]) { if (!K[k][++hit[k]]) { key = k; vs = 0; hit[0] = hit[1] = 0; break; } }
      else hit[k] = c == '"';
    }
    return false;
  }
};
// The code for now: the forecast's (code), put right by the report. Measured at ten pairs of airports, 14 days: whether it is
// gray was right 89-92 % of the time at an airport 20 miles away, 79-86 % in the forecast. But fog and a stray shower are local:
// * Rain or snow at the airport only counts with a chance of 20 % or more here this hour or the next (chance): below that
//   it was dry here 2 times out of 3. The forecast's own rain stays.
// * With fog there, the town was in fog less than half the time, so it needs the forecast's word too (noFog = it sees further
//   than 1 km here; both agreeing was right 9 times out of 10). Else a report from within the fog says nothing about the sky
//   here either: 2026-12-30 DuPage had freezing fog and snow, and in Naperville, 10 miles away, the sun was out.
static int reportCode(const WxReport &r, int code, int chance, bool noFog) {
  if (r.wet && (chance >= 20 || code > 48)) return r.wet;
  if (code > 48) return code;
  if (r.fog && !noFog) return 45;
  if (r.fog || (r.cover == 3 && r.base < 5)) return code;
  switch (r.cover) {
    case 0: return 0;
    case 1: return 1;
    case 2: return 2;
    case 3: return r.base < 80 ? 3 : r.base < 180 ? (code < 3 ? 2 : 3) : 2;   // low = gray; medium: as the forecast says; high clouds are thin
    case 9: return code > 3 ? 2 : code;   // clouds higher up: the forecast knows
  }
  return code;
}
// Does rain or snow fall here now? Two of three decide: the airport nearby, the forecast, the radar over the town. Measured on
// 14 December days at 130 airports with a neighbor 7-25 miles away: the neighbor reports rain or snow and the radar shows
// nothing within 3 miles = wet here 1 time in 5; something = 8 times in 10. Alone it never decides, as it misses one light
// snow in five and half the drizzle. Copy in 3-weather.js (wxPutRight).
static bool nowWet(bool airport, bool forecast, bool radar) { return airport + forecast + radar >= 2; }
