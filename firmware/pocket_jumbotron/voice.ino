// HAS_VOICE boards (Waveshare): offline voice commands. Say "Hi E S P", wait for the chime, then "weather" (or "show
// the weather", "what is the weather"): the show's weather plays now, like a front tap. Recognition is Espressif's
// ESP-SR in the Arduino core (WakeNet "Hi ESP" + MultiNet English), all on the chip; nothing is sent anywhere.
// Sound: the speaker and the two microphones (ES7210, sensors.ino) share one I2S bus at 48 kHz, so the verified
// speaker setup is unchanged; voiceFill() turns the mics into the 16 kHz mono the recognizer wants (low-pass + keep 1 in 3).
// Models: srmodels.bin (from the core, ~3.3 MB) lives in the "model" flash partition. It is sent once over WiFi:
// POST /api/voice-model (multipart, like /api/update). Until it is there, voice stays off and nothing else changes.
// API: GET /api/voice (state, mic level, what was heard), POST /api/voice?on=0|1 (saved), ?test=1 (act as if heard).
#if HAS_VOICE
#include <esp_partition.h>

enum { VC_WEATHER = 1 };
static const sr_cmd_t SR_PHRASES[] = {
  {VC_WEATHER, "weather"}, {VC_WEATHER, "show the weather"}, {VC_WEATHER, "show me the weather"},
  {VC_WEATHER, "what is the weather"}, {VC_WEATHER, "how is the weather"}, {VC_WEATHER, "weather forecast"},
};

static const esp_partition_t *vmPart = nullptr;
static bool voiceOn = true;                        // the user's switch (NVS "voice"); on by default once the models are there
static bool voiceRunning = false, voiceModelOk = false;
static volatile uint8_t voiceReq = 0;              // set by the recognizer's task, acted on by voiceService() (main loop)
static volatile uint32_t voiceWakes = 0, voiceHeardN = 0, voiceTimeouts = 0, voiceHeardMs = 0;
static volatile int32_t voiceLevel = 0;            // mic loudness (peak of the last ~0.1 s, 0-32767): for /api/voice

// ---- Microphones -> recognizer: 48 kHz stereo in, 16 kHz mono out ----
// 31-tap windowed-sinc low-pass (cutoff 7 kHz at 48 kHz) before keeping every third sample, so nothing above 8 kHz
// folds back into the speech band.
static const int VF_TAPS = 31;
static float vfCoef[VF_TAPS], vfHist[VF_TAPS];
static int vfPos = 0, vfPhase = 0;
static int16_t *vfBuf = nullptr;                    // raw I2S frames (PSRAM)
static size_t vfBufFrames = 0;

static void voiceFilterInit() {
  float sum = 0;
  for (int i = 0; i < VF_TAPS; i++) {
    float m = i - (VF_TAPS - 1) / 2.0f, x = 2.0f * 7000.0f / 48000.0f;
    float s = m == 0 ? x : sinf(PI * x * m) / (PI * m);
    float w = 0.54f - 0.46f * cosf(2.0f * PI * i / (VF_TAPS - 1));     // Hamming
    vfCoef[i] = s * w; sum += vfCoef[i];
  }
  for (int i = 0; i < VF_TAPS; i++) vfCoef[i] /= sum;
}

// The recognizer's feed task asks for `len` bytes of 16 kHz mono; read 3x as many frames of 48 kHz stereo.
static esp_err_t voiceFill(void *, void *out, size_t len, size_t *bytesRead, uint32_t) {
  size_t outN = len / 2, inFrames = outN * 3;
  if (inFrames > vfBufFrames) {
    free(vfBuf); vfBuf = (int16_t *)ps_malloc(inFrames * 4); vfBufFrames = vfBuf ? inFrames : 0;
    if (!vfBuf) { *bytesRead = 0; return ESP_FAIL; }
  }
  size_t got = i2s.readBytes((char *)vfBuf, inFrames * 4) / 4;
  int16_t *o = (int16_t *)out; size_t k = 0; int32_t peak = 0;
  for (size_t i = 0; i < got && k < outN; i++) {
    float v = 0.5f * ((float)vfBuf[2 * i] + (float)vfBuf[2 * i + 1]);   // both mics together
    vfHist[vfPos] = v; vfPos = (vfPos + 1) % VF_TAPS;
    if (++vfPhase < 3) continue;
    vfPhase = 0;
    float acc = 0;
    for (int t = 0, p = vfPos; t < VF_TAPS; t++, p = (p + 1) % VF_TAPS) acc += vfCoef[t] * vfHist[p];
    int32_t s = (int32_t)lrintf(acc); s = s > 32767 ? 32767 : s < -32768 ? -32768 : s;
    o[k++] = (int16_t)s; if (abs(s) > peak) peak = abs(s);
  }
  while (k < outN) o[k++] = 0;
  voiceLevel = peak;
  *bytesRead = len;
  return ESP_OK;
}

// ---- Recognizer events (its own task: only set flags here) ----
static void voiceEvent(void *, sr_event_t ev, int cmd, int) {
  switch (ev) {
    case SR_EVENT_WAKEWORD_CHANNEL:                 // "Hi ESP" (checked on both mic channels' mix): listen for a command
      voiceWakes++;
      Serial.println("Voice: Hi ESP");
      soundChime();
      sr_set_mode(SR_MODE_COMMAND);
      break;
    case SR_EVENT_COMMAND:
      Serial.printf("Voice: command %d\n", cmd);
      if (cmd == VC_WEATHER) { voiceHeardN++; voiceHeardMs = millis(); voiceReq = VC_WEATHER; }
      sr_set_mode(SR_MODE_WAKEWORD);
      break;
    case SR_EVENT_TIMEOUT:                          // nothing understood within ~6 s: back to waiting for "Hi ESP"
      voiceTimeouts++;
      sr_set_mode(SR_MODE_WAKEWORD);
      break;
    default: break;
  }
}

// The "model" partition holds srmodels.bin: a model count (a few), then the models. Erased flash reads 0xFFFFFFFF.
static bool voiceModelPresent() {
  if (!vmPart) return false;
  uint32_t n = 0;
  return esp_partition_read(vmPart, 0, &n, 4) == ESP_OK && n >= 1 && n <= 32;
}

static void voiceStart() {
  if (voiceRunning || !voiceOn || !voiceModelOk || !micOk) return;
  voiceFilterInit();
  esp_err_t e = sr_start(voiceFill, nullptr, SR_CHANNELS_MONO, SR_MODE_WAKEWORD, "M", SR_PHRASES,
                         sizeof(SR_PHRASES) / sizeof(SR_PHRASES[0]), voiceEvent, nullptr);
  voiceRunning = e == ESP_OK;
  Serial.printf("Voice: %s (internal free %u, PSRAM free %u)\n", voiceRunning ? "listening for Hi ESP" : "start FAILED",
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)ESP.getFreePsram());
}

void voiceBegin() {
  vmPart = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "model");
  voiceModelOk = voiceModelPresent();
  voiceOn = prefs.getBool("voice", true);
  Serial.printf("Voice: models %s, mics %s, %s\n", vmPart ? (voiceModelOk ? "ok" : "not sent yet") : "no partition",
                micOk ? "ok" : "missing", voiceOn ? "on" : "off");
  // Not started here: the first minute after boot (WiFi, location, weather over TLS) needs nearly all the internal
  // RAM, and the recognizer's tasks take ~20 KB of it. voiceService() starts it once that is over.
}

// Main loop side (from pollButton): act on what was heard.
void voiceService() {
  static bool tried = false;
  if (!tried && millis() > 60000) { tried = true; voiceStart(); }
  uint8_t r = voiceReq;
  if (!r) return;
  voiceReq = 0;
  if (r == VC_WEATHER) { weatherNow = true; weatherPeek = true; buttonAction = BTN_NEXT; }
}

static void voiceSetOn(bool on) {
  voiceOn = on; prefs.putBool("voice", on);
  if (on && !voiceRunning) { if (millis() > 60000) voiceStart(); }
  else if (voiceRunning) { if (on) sr_resume(); else sr_pause(); }
}

void voiceJson(char *b, size_t n) {
  snprintf(b, n, "{\"on\":%s,\"running\":%s,\"model\":%s,\"mic\":%s,\"level\":%d,\"wakes\":%u,\"heard\":%u,\"timeouts\":%u,\"heardAgoMs\":%u,\"internalFree\":%u,\"internalMin\":%u,\"say\":\"Hi E S P, then: weather\"}",
           voiceOn ? "true" : "false", voiceRunning ? "true" : "false", voiceModelOk ? "true" : "false", micOk ? "true" : "false",
           (int)voiceLevel, (unsigned)voiceWakes, (unsigned)voiceHeardN, (unsigned)voiceTimeouts,
           voiceHeardN ? (unsigned)(millis() - voiceHeardMs) : 0u, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
           (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
}

void voiceTest() { voiceHeardN++; voiceHeardMs = millis(); voiceReq = VC_WEATHER; }

// srmodels.bin upload (POST /api/voice-model, web.ino): into the "model" partition, erased 64 KB at a time as it arrives.
static size_t vmPos = 0, vmErased = 0;
static String voiceModelBegin() {
  vmPos = vmErased = 0;
  if (!vmPart) return "no model partition (needs the Waveshare partition table)";
  if (voiceRunning) return "voice is running: POST /api/voice?on=0, restart, then send the models";
  return "";
}
static String voiceModelWrite(const uint8_t *d, size_t n) {
  if (vmPos + n > vmPart->size) return "file is bigger than the model partition";
  while (vmErased < vmPos + n) {
    if (esp_partition_erase_range(vmPart, vmErased, 65536) != ESP_OK) return "erase failed";
    vmErased += 65536;
  }
  if (esp_partition_write(vmPart, vmPos, d, n) != ESP_OK) return "write failed";
  vmPos += n;
  return "";
}
static bool voiceModelEnd() { voiceModelOk = voiceModelPresent(); return voiceModelOk; }
#else
void voiceBegin() {}
void voiceService() {}
#endif
