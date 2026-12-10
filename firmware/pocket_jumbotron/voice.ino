// Waveshare only: offline voice commands. Microphones (ES7210) come from sensors.ino; recognition is Espressif's
// ESP-SR (WakeNet wake word + MultiNet commands, all on the chip, no cloud). Nothing here runs on the HD-WF2.
// Modes (saved in NVS, set from the phone app):
//   0 off (the recognizer is not even started)   1 wake word "Hi ESP" then a command   2 "OK Jumbo" then a command
//   (experimental: "OK Jumbo" is an ordinary MultiNet phrase, not a trained wake word)   3 commands only, always listening
// A heard command sets voiceReq; the main loop (pocket_jumbotron.ino voiceApply) acts on it between show items.
// API: GET /api/voice, POST /api/voice?mode=0-3&mask=<bit per command>&test=<id> (web.ino).
#ifdef BOARD_WAVESHARE
#include <Preferences.h>

// VC_* ids are declared in pocket_jumbotron.ino (the main loop acts on them).
struct VoiceCmdInfo { uint8_t id; const char *name; const char *say; };
static const VoiceCmdInfo VOICE_CMDS[] = {
  {VC_WEATHER, "Weather", "weather"}, {VC_CLOCK, "Clock", "clock"}, {VC_NEXT, "Next", "next"},
  {VC_PREV, "Previous", "go back"}, {VC_STOP, "Stop (pause)", "stop"}, {VC_PLAY, "Play (resume)", "play"},
  {VC_MUTE, "Mute sound", "mute"}, {VC_UNMUTE, "Sound on", "unmute"},
};
static const int VOICE_N = sizeof(VOICE_CMDS) / sizeof(VOICE_CMDS[0]);

uint8_t voiceMode = 0;                      // see the top of the file
uint8_t voiceMask = 0xFF;                   // bit (id-1) set = that command is on
static bool voiceRunning = false;
static uint32_t voiceArmedUntil = 0;        // mode 2: commands are accepted until then
static char voiceHeard[24] = "";
static uint32_t voiceHeardMs = 0;
static uint32_t voiceCount = 0;
static Preferences vprefs;

static const char *voiceName(int id) { for (int i = 0; i < VOICE_N; i++) if (VOICE_CMDS[i].id == id) return VOICE_CMDS[i].name; return "?"; }

// Called by the recognizer's task: keep it short, only set flags.
static void voiceAccept(int id) {
  if (id < 1 || id > 8 || !(voiceMask & (1 << (id - 1)))) return;
  strlcpy(voiceHeard, voiceName(id), sizeof(voiceHeard)); voiceHeardMs = millis(); voiceCount++;
  if (id == VC_MUTE || id == VC_UNMUTE) {                // sound on/off: nothing to do with the show, so no interrupt
    soundSetMuted(id == VC_MUTE);
    if (id == VC_UNMUTE) soundBeep();
    return;
  }
  voiceReq = id;
  soundBeep();
}

#ifdef VOICE_AVAILABLE
static const sr_cmd_t SR_PHRASES[] = {
  {VC_WEATHER, "weather"}, {VC_WEATHER, "show the weather"},
  {VC_CLOCK, "clock"}, {VC_CLOCK, "show the clock"}, {VC_CLOCK, "what time is it"},
  {VC_NEXT, "next"}, {VC_NEXT, "next one"}, {VC_NEXT, "skip"},
  {VC_PREV, "go back"}, {VC_PREV, "previous"},
  {VC_STOP, "stop"}, {VC_STOP, "pause"},
  {VC_PLAY, "play"}, {VC_PLAY, "resume"},
  {VC_MUTE, "mute"}, {VC_MUTE, "be quiet"}, {VC_UNMUTE, "unmute"}, {VC_UNMUTE, "sound on"},
  {VC_JUMBO, "ok jumbo"},
};

static void onSrEvent(sr_event_t event, int command_id, int phrase_id) {
  uint32_t now = millis();
  switch (event) {
    case SR_EVENT_WAKEWORD: break;                      // stereo input: wait for the channel event
    case SR_EVENT_WAKEWORD_CHANNEL:
      Serial.println("Voice: wake word");
      soundChime();
      ESP_SR.setMode(SR_MODE_COMMAND);
      break;
    case SR_EVENT_TIMEOUT:
      ESP_SR.setMode(voiceMode == 1 ? SR_MODE_WAKEWORD : SR_MODE_COMMAND);
      break;
    case SR_EVENT_COMMAND:
      Serial.printf("Voice: command %d (phrase %d)\n", command_id, phrase_id);
      if (command_id == VC_JUMBO) {
        if (voiceMode == 2) { voiceArmedUntil = now + 6000; soundChime(); }
      } else if (voiceMode == 2 && (int32_t)(voiceArmedUntil - now) <= 0) {
        // heard a command without "OK Jumbo" first: ignore it
      } else {
        voiceAccept(command_id);
      }
      ESP_SR.setMode(SR_MODE_COMMAND);          // stay open for follow-up commands until the timeout
      break;
    default: break;
  }
}
#endif

static bool voiceStart() {
#ifdef VOICE_AVAILABLE
  if (voiceRunning) return true;
  if (!micOk) return false;
  ESP_SR.onEvent(onSrEvent);
  bool ok = ESP_SR.begin(i2s, SR_PHRASES, sizeof(SR_PHRASES) / sizeof(SR_PHRASES[0]), SR_CHANNELS_STEREO,
                         voiceMode == 1 ? SR_MODE_WAKEWORD : SR_MODE_COMMAND, "MM");
  Serial.printf("Voice recognizer: %s (free heap %u, PSRAM %u)\n", ok ? "started" : "FAILED", (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
  voiceRunning = ok;
  return ok;
#else
  return false;
#endif
}

// Apply a new mode: starts the recognizer the first time, pauses it for "off".
void voiceSetMode(uint8_t m) {
  voiceMode = m > 3 ? 0 : m;
  vprefs.putUChar("mode", voiceMode);
#ifdef VOICE_AVAILABLE
  if (voiceMode == 0) { if (voiceRunning) ESP_SR.pause(); return; }
  if (!voiceRunning) { voiceStart(); return; }
  ESP_SR.resume();
  ESP_SR.setMode(voiceMode == 1 ? SR_MODE_WAKEWORD : SR_MODE_COMMAND);
#endif
}

void voiceSetMask(uint8_t mask) { voiceMask = mask; vprefs.putUChar("mask", voiceMask); }

void voiceBegin() {
  vprefs.begin("pjvoice", false);
  voiceMode = vprefs.getUChar("mode", 0);
  voiceMask = vprefs.getUChar("mask", 0xFF);
  if (voiceMode > 3) voiceMode = 0;
  if (voiceMode) voiceStart();
}

// For the phone's "test" button: act as if the command was heard (works without a microphone).
void voiceTest(int id) { voiceAccept(id); }

void voiceJson(char *b, size_t n) {
  int k = snprintf(b, n, "{\"available\":%s,\"mic\":%s,\"running\":%s,\"muted\":%s,\"mode\":%u,\"mask\":%u,\"count\":%u,\"heard\":\"%s\",\"heardAgoMs\":%u,\"cmds\":[",
#ifdef VOICE_AVAILABLE
                   "true",
#else
                   "false",
#endif
                   micOk ? "true" : "false", voiceRunning ? "true" : "false", soundMuted ? "true" : "false", voiceMode, voiceMask, (unsigned)voiceCount, voiceHeard,
                   voiceCount ? (unsigned)(millis() - voiceHeardMs) : 0u);
  for (int i = 0; i < VOICE_N && k < (int)n - 80; i++)
    k += snprintf(b + k, n - k, "%s{\"id\":%u,\"name\":\"%s\",\"say\":\"%s\"}", i ? "," : "", VOICE_CMDS[i].id, VOICE_CMDS[i].name, VOICE_CMDS[i].say);
  snprintf(b + k, n - k, "]}");
}
#endif
