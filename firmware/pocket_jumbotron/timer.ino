// The kitchen timer's own clockwork (HAS_SENSORS boards). The taps are in sensors.ino (gestureService), its screen in screens.ino
// (playTimer). It has to ring whatever else happens:
// - the sound task rings by itself (timerRing), so a phone sending pictures or a slow drawing loop can't hold the alarm back;
// - every change is kept in NVS with the time of day it ends, so it goes on after a restart, a crash or a power cut (after a
//   power cut as soon as the time is in from the internet; one that ended less than 10 minutes ago rings then);
// - it rings for 2 minutes, then DONE and how long ago stay up for 15 more, in case nobody was near;
// - paused, it says so every 2 minutes (five times), as a forgotten pause means it never rings.
// It only fills the screen (timerBig) for 10 s after it was set or tapped, in its last minute and while it rings. In between the
// show goes on, and timerOverlay draws on top of whatever is shown (Hog, 2026-12-28).
#if HAS_SENSORS
static const uint32_t KT_RING_MS = 120000, KT_SIGN_MS = 15 * 60000UL, KT_MAX_MS = 24 * 3600000UL;
static const uint32_t KT_LATE_S = 600, KT_REMIND_MS = 120000;
struct KtSave { uint32_t end, paused, total; };          // end = time of day (0 while paused), paused and total in ms
static uint32_t ktPausedAt = 0; static uint8_t ktReminded = 0;
static const uint32_t KT_BIG_MS = 10000, KT_LAST_MS = 60000;
static uint32_t ktBigAt = 0;                             // when it was last set, tapped or called up

uint32_t timerLeft() { return kTimerPaused ? kTimerPaused : kTimerEnd ? (uint32_t)std::max<int32_t>(0, (int32_t)(kTimerEnd - millis())) : 0; }
void timerShow() { ktBigAt = millis(); }                 // the whole screen for the next 10 s
// Does the timer have the screen to itself? Also when there is no show to go on with (none sent, the night hours are off) and on
// walls with full detail (fine.h), where pictures don't pass through the canvas.
bool timerBig() {
  if (!timerOn()) return false;
  return kTimerRinging || timerLeft() <= KT_LAST_MS || millis() - ktBigAt < KT_BIG_MS || playlist.empty() || (nightNow && !nightLevel) || (HAS_FINE && wallFine());
}
// The order of the writes matters: the sound task reads these at any moment (timerRing).
void timerStart(uint32_t ms) {
  kTimerRinging = false;
  uint32_t e = millis() + ms; kTimerEnd = e ? e : 1;
  kTimerPaused = 0; kTimerTotal = ms;
  timerShow();
}
void timerClear() { kTimerEnd = 0; kTimerRinging = false; kTimerPaused = 0; kTimerTotal = 0; }
void timerPause() { ktPausedAt = millis(); ktReminded = 0; kTimerPaused = std::max<uint32_t>(1, timerLeft()); timerShow(); }
void timerResume() { uint32_t e = millis() + kTimerPaused; kTimerEnd = e ? e : 1; kTimerPaused = 0; timerShow(); }
void timerAdd(int minutes) {                             // never under a minute by taking away, never over a day
  uint32_t left = timerLeft(), to = left;
  for (; minutes > 0 && to + 60000 <= KT_MAX_MS; minutes--) to += 60000;
  for (; minutes < 0 && to > 61000; minutes++) to -= 60000;
  if (kTimerPaused) kTimerPaused = to;
  else { uint32_t e = kTimerEnd + (to - left); kTimerEnd = e ? e : 1; }
  if (to > kTimerTotal) kTimerTotal = to;
  timerShow();
}
static void timerDone(uint32_t agoMs) {
  kTimerRangAt = millis(); kTimerDoneAt = kTimerRangAt - agoMs;
  kTimerRinging = true; kTimerEnd = 0; kTimerPaused = 0;
}
// The sound task, whenever it has nothing to play.
void timerRing() {
  static uint32_t last = 0;
  const uint32_t now = millis();
  const bool due = kTimerRinging ? now - kTimerRangAt < KT_RING_MS : kTimerEnd && !kTimerPaused && (int32_t)(kTimerEnd - now) <= 0;
  if (!due || now - last < 2000) return;
  last = now; soundAlarm();
}

// Keeps the timer in NVS: one small write a second after the last change, at once when it is over.
static void timerSave() {
  static uint32_t seenEnd = 0, seenPaused = 0, changedAt = 0; static bool saved = true;
  if (kTimerRinging) return;                             // the note stays until somebody has stopped it
  const uint32_t now = millis();
  if (kTimerEnd != seenEnd || kTimerPaused != seenPaused) { seenEnd = kTimerEnd; seenPaused = kTimerPaused; changedAt = now; saved = false; }
  if (saved) return;
  if (!kTimerEnd) { prefs.remove("ktimer"); saved = true; return; }
  if (now - changedAt < 1000 || (!kTimerPaused && !timeValid())) return;   // no time of day yet: as soon as there is one
  const KtSave s = {kTimerPaused ? 0 : (uint32_t)time(nullptr) + (timerLeft() + 500) / 1000, kTimerPaused, kTimerTotal};
  prefs.putBytes("ktimer", &s, sizeof(s)); saved = true;
}
// After a start: go on with the timer that was running. True once there is nothing (more) to look for.
static bool timerRestore() {
  static int8_t have = -1; static KtSave s;
  if (kTimerEnd || kTimerRinging) return true;           // a new one was set meanwhile
  if (have < 0) have = prefs.getBytesLength("ktimer") == sizeof(s) && prefs.getBytes("ktimer", &s, sizeof(s)) == sizeof(s);
  if (!have) return true;
  if (s.paused) {
    timerStart(std::min(s.paused, KT_MAX_MS)); timerPause();
  } else {
    if (!timeValid()) { if (millis() < KT_LATE_S * 1000) return false; prefs.remove("ktimer"); return true; }
    const int64_t left = (int64_t)s.end - time(nullptr);
    if (left > (int64_t)(KT_MAX_MS / 1000) || left < -(int64_t)KT_LATE_S) { prefs.remove("ktimer"); return true; }
    if (left > 0) timerStart((uint32_t)left * 1000); else timerDone((uint32_t)-left * 1000);
  }
  if (s.total <= KT_MAX_MS) kTimerTotal = std::max(kTimerTotal, s.total);
  Serial.printf("Kitchen timer goes on: %u s left%s\n", (unsigned)(timerLeft() / 1000), kTimerPaused ? ", paused" : "");
  if (buttonAction == BTN_NONE) buttonAction = BTN_NEXT;   // onto the screen now
  return true;
}

// From gestureService(), so on every screen, while waiting for a phone too.
void timerService() {
  static bool restored = false; static uint8_t shown = 0;
  const uint32_t now = millis();
  if (!restored) restored = timerRestore();
  if (kTimerEnd && !kTimerPaused && (int32_t)(kTimerEnd - now) <= 0) timerDone(now - kTimerEnd);
  if (kTimerRinging && now - kTimerRangAt > KT_RING_MS + KT_SIGN_MS) timerClear();
  if (kTimerPaused && ktReminded < 5 && now - ktPausedAt >= KT_REMIND_MS * (ktReminded + 1u)) { ktReminded++; timerSayPaused(); }
  if (restored) timerSave();
  // Its last minute (or the ringing) begins while the show plays: it takes the screen.
  static bool big = false;
  if (timerBig() != big) { big = !big; if (big && buttonAction == BTN_NONE) buttonAction = BTN_NEXT; if (!big) tapsAt = 0; }
  // A screen that is dark for the night (or laid down, once it rings) lights up for it (net.ino applyBrightness).
  const uint8_t show = kTimerRinging ? 2 : kTimerEnd ? 1 : 0;
  if (show != shown && !addrUntil && !portalActive && !tuneUntil) { shown = show; applyBrightness(); }
}

// ---------- On top of the show ----------
// A fuse around the edge of the panel burns down with the time, a spark at its end. It goes behind letters and numbers, but in front of
// pictures and video. The time left comes into the top right corner for 3 s when a new screen starts (timerTag), at most every 10 s,
// and every 30 s on a long one: that corner is in use on nearly every screen, so it doesn't stay.
// Screens and the GIF player build on the picture they drew before, so pushCanvas takes all of it off the canvas again.
static const uint32_t KO_TAG_MS = 3000, KO_GAP_MS = 10000, KO_LONG_MS = 30000, KO_SLIDE_MS = 240;
struct KoUndo { uint16_t at; uint8_t c[3]; };
static const int KO_MAX = 3000;                          // the fuse, its sparks and the tag; four canvas pixels for an LED where the picture is halved
static KoUndo *koUndo = nullptr; static int koN = 0;
static int koW = W, koH = H, koS = 1;                    // the LEDs of the panel, and the canvas pixels each of them takes
static uint32_t koTagAt = 0, koPushAt = 0; static bool koWant = false, koLive = false;

void timerTag() { koWant = true; }                       // a new screen starts
void timerOverlayOff() { koLive = false; }               // something was drawn past the canvas: timerTick leaves it alone
static void koPut(int x, int y, uint32_t c) {
  if (x < 0 || y < 0 || x >= koW || y >= koH) return;
  for (int j = 0; j < koS; j++) for (int i = 0; i < koS && koN < KO_MAX; i++) {
    const int at = (y * koS + j) * W + x * koS + i;
    uint8_t *p = (uint8_t *)canvas + at * 3;
    koUndo[koN++] = {(uint16_t)at, {p[0], p[1], p[2]}};
    p[0] = c >> 16; p[1] = c >> 8; p[2] = c;
  }
}
static bool koFree(int x, int y) {                       // may the fuse cover this LED?
  if (pushDither) return true;                           // a picture or a video
  x = std::max(0, std::min(koW - 1, x)); y = std::max(0, std::min(koH - 1, y));
  const uint8_t *p = canvas[y * koS][x * koS];
  return std::max(p[0], std::max(p[1], p[2])) <= 90;
}
static void koEdge(int i, int &x, int &y) {              // LED i of the edge, clockwise from the middle of the top
  const int r = koW - 1, b = koH - 1;
  i += koW / 2; const int n = 2 * (r + b); if (i >= n) i -= n;
  if (i <= r) { x = i; y = 0; } else if (i <= r + b) { x = r; y = i - r; }
  else if (i <= 2 * r + b) { x = 2 * r + b - i; y = b; } else { x = 0; y = n - i; }
}
static void koFuse(uint32_t left) {
  const int n = 2 * (koW + koH - 2), burnt = n - (int)((uint64_t)n * std::min(left, kTimerTotal) / std::max<uint32_t>(1, kTimerTotal));
  int x, y;
  for (int i = burnt; i < n; i++) {
    koEdge(i, x, y);
    const int d = i - burnt;
    if (koFree(x, y)) koPut(x, y, kTimerPaused || d > 2 ? 0xEB3E14 : d == 0 ? 0xFFFFEB : d == 1 ? 0xFFE16E : 0xFF961E);
  }
  if (kTimerPaused || burnt >= n) return;                // paused: it doesn't burn
  static uint32_t r = 0x2545F491;
  koEdge(burnt, x, y);
  for (int k = 0; k < 5; k++) {
    r ^= r << 13; r ^= r >> 17; r ^= r << 5;
    const int sx = x + (int)(r % 7) - 3, sy = y + (int)(r / 7 % 7) - 3;
    static const uint32_t C3[] = {0xFFDC5A, 0xFF8214, 0xFFFAD2};
    if (koFree(sx, sy)) koPut(sx, sy, C3[r / 49 % 3]);
  }
}
// The tag: a stopwatch and the time left. `in` = how many rows it has come down from the top edge (up to KO_TAG_H, a small one is there sooner).
static const int KO_TAG_H = 13;
static void koTag(uint32_t left, int in) {
  static const uint8_t D9[10][9] = {{14,17,17,17,17,17,17,17,14},{2,6,2,2,2,2,2,2,2},{30,1,1,1,14,16,16,16,31},{30,1,1,1,15,1,1,1,30},{16,16,16,18,18,31,2,2,2},
                                    {31,16,16,16,30,1,1,1,30},{15,16,16,16,30,17,17,17,14},{31,1,2,2,6,4,4,8,8},{31,17,17,17,31,17,17,17,14},{14,17,17,17,15,1,1,1,30}};
  static const uint8_t D7[10][7] = {{6,9,9,9,9,9,6},{2,6,2,2,2,2,2},{14,1,1,6,8,8,15},{14,1,1,6,1,1,14},{8,8,10,10,15,2,2},
                                    {15,8,8,14,1,1,14},{7,8,8,14,9,9,6},{15,1,2,2,4,4,4},{6,9,9,6,9,9,6},{6,9,9,7,1,1,14}};
  static const char *const WATCH[8] = {"..rrr..", "...r...", ".rrrrr.", "rwwkwwr", "rwwkwwr", "rwwkkwr", "rwwwwwr", ".rrrrr."};
  const bool small = koW <= 64;
  const int dw = small ? 4 : 5, dh = small ? 7 : 9, h = dh + 4;
  const uint32_t s = (left + 999) / 1000;
  char t[12];
  if (s >= 3600) snprintf(t, sizeof(t), "%u:%02u:%02u", (unsigned)(s / 3600), (unsigned)(s / 60 % 60), (unsigned)(s % 60));
  else snprintf(t, sizeof(t), "%u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
  int w = 11; for (const char *c = t; *c; c++) w += *c == ':' ? 2 : dw + 1;
  const int x0 = koW - 1 - w, y0 = std::min(1, 1 + in - h);   // one LED in from the edge: the fuse runs there
  const auto dot = [&](int x, int y, uint32_t c) { if (y0 + y >= 1) koPut(x0 + x, y0 + y, c); };
  for (int x = x0; x < koW; x++) koPut(x, 0, 0);         // no scraps of the screen between it and the edge
  for (int y = 1; y < y0 + h; y++) koPut(koW - 1, y, 0);
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
    const char c = x >= 2 && x < 9 && y >= 1 + (small ? 0 : 1) && y < 9 + (small ? 0 : 1) ? WATCH[y - 1 - (small ? 0 : 1)][x - 2] : '.';
    dot(x, y, c == 'r' ? 0xFF461E : c == 'w' ? 0xFFF0E1 : c == 'k' ? 0x1E1414 : y == h - 1 || !x ? 0x691B09 : 0);
  }
  if (kTimerPaused && millis() / 500 % 2) return;        // paused: the time blinks
  int x = 11;
  for (const char *c = t; *c; c++) {
    if (*c == ':') { dot(x, 2 + dh / 3 - 1, 0xFFF0E1); dot(x, 2 + dh * 2 / 3, 0xFFF0E1); x += 2; continue; }
    for (int y = 0; y < dh; y++) { const uint8_t b = small ? D7[*c - '0'][y] : D9[*c - '0'][y]; for (int i = 0; i < dw; i++) if (b >> (dw - 1 - i) & 1) dot(x + i, 2 + y, 0xFFF0E1); }
    x += dw + 1;
  }
}
// pushCanvas: draws the timer on the canvas (true = timerOverlayUndo has to follow).
bool timerOverlay() {
  const uint32_t now = millis();
  koPushAt = now; koLive = false;
  if (!timerOn() || addrUntil || tuneUntil || portalActive) return false;
  if (timerBig()) { koTagAt = now - KO_TAG_MS; koWant = false; return false; }   // the whole screen is the timer: no tag right after it either
  if (!koUndo && !(koUndo = (KoUndo *)ps_malloc(KO_MAX * sizeof(KoUndo)))) return false;
  const bool half = wallSmall() && !wallNative;          // a small wall shows this picture at half size
  koW = half ? W / 2 : vW; koH = half ? H / 2 : vH; koS = half ? 2 : 1; koN = 0;
  const uint32_t left = timerLeft();
  if (now - koTagAt >= (koWant ? KO_GAP_MS : KO_LONG_MS)) { koTagAt = now; koWant = false; }
  const uint32_t t = now - koTagAt;
  if (t < KO_TAG_MS && !motionSideways)                  // (on its side the corner would be the wrong way round)
    koTag(left, std::min<int>(KO_TAG_H, KO_TAG_H * std::min(t + 40, KO_TAG_MS - t) / KO_SLIDE_MS));
  koFuse(left);
  koLive = true;
  return true;
}
void timerOverlayUndo() {
  while (koN) { const KoUndo &u = koUndo[--koN]; memcpy((uint8_t *)canvas + u.at * 3, u.c, 3); }
}
// waitMs: a photo is drawn once and then stands; the fuse and the tag still move.
void timerTick() { if (koLive && canvas && shownValid && !timerBig() && millis() - koPushAt >= 60) pushCanvas(); }
#else
void timerClear() {}
#endif
