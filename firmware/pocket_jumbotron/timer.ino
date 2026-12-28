// The kitchen timer's own clockwork (HAS_SENSORS boards). The taps are in sensors.ino (gestureService), its screen in screens.ino
// (playTimer). It has to ring whatever else happens:
// - the sound task rings by itself (timerRing), so a phone sending pictures or a slow drawing loop can't hold the alarm back;
// - every change is kept in NVS with the time of day it ends, so it goes on after a restart, a crash or a power cut (after a
//   power cut as soon as the time is in from the internet; one that ended less than 10 minutes ago rings then);
// - it rings for 2 minutes, then DONE and how long ago stay up for 15 more, in case nobody was near;
// - paused, it says so every 2 minutes (five times), as a forgotten pause means it never rings.
#if HAS_SENSORS
static const uint32_t KT_RING_MS = 120000, KT_SIGN_MS = 15 * 60000UL, KT_MAX_MS = 24 * 3600000UL;
static const uint32_t KT_LATE_S = 600, KT_REMIND_MS = 120000;
struct KtSave { uint32_t end, paused, total; };          // end = time of day (0 while paused), paused and total in ms
static uint32_t ktPausedAt = 0; static uint8_t ktReminded = 0;

uint32_t timerLeft() { return kTimerPaused ? kTimerPaused : kTimerEnd ? (uint32_t)std::max<int32_t>(0, (int32_t)(kTimerEnd - millis())) : 0; }
// The order of the writes matters: the sound task reads these at any moment (timerRing).
void timerStart(uint32_t ms) {
  kTimerRinging = false;
  uint32_t e = millis() + ms; kTimerEnd = e ? e : 1;
  kTimerPaused = 0; kTimerTotal = ms;
}
void timerClear() { kTimerEnd = 0; kTimerRinging = false; kTimerPaused = 0; kTimerTotal = 0; }
void timerPause() { ktPausedAt = millis(); ktReminded = 0; kTimerPaused = std::max<uint32_t>(1, timerLeft()); }
void timerResume() { uint32_t e = millis() + kTimerPaused; kTimerEnd = e ? e : 1; kTimerPaused = 0; }
void timerAdd(int minutes) {                             // never under a minute by taking away, never over a day
  uint32_t left = timerLeft(), to = left;
  for (; minutes > 0 && to + 60000 <= KT_MAX_MS; minutes--) to += 60000;
  for (; minutes < 0 && to > 61000; minutes++) to -= 60000;
  if (kTimerPaused) kTimerPaused = to;
  else { uint32_t e = kTimerEnd + (to - left); kTimerEnd = e ? e : 1; }
  if (to > kTimerTotal) kTimerTotal = to;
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
  // A screen that is dark for the night (or laid down, once it rings) lights up for it (net.ino applyBrightness).
  const uint8_t show = kTimerRinging ? 2 : kTimerEnd ? 1 : 0;
  if (show != shown && !addrUntil && !portalActive && !tuneUntil) { shown = show; applyBrightness(); }
}
#else
void timerClear() {}
#endif
