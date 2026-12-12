// HAS_VOICE boards (Waveshare): offline voice commands. Say "Hi E S P", wait for the chime, then "weather" (or "show
// the weather", "what is the weather"): the show's weather plays now, like a front tap. Recognition is Espressif's
// ESP-SR in the Arduino core (WakeNet "Hi ESP" + MultiNet English), all on the chip; nothing is sent anywhere. The two
// recognizers are called directly from one task, not through ESP_SR / Espressif's audio front end: that pulls in noise
// suppression and echo tables worth ~40 KB of internal RAM, which the panel and H.264 2x need. Its stack is in PSRAM.
// Sound: the speaker and the two microphones (ES7210, sensors.ino) share one I2S bus at 48 kHz, so the verified
// speaker setup is unchanged; voiceRead() turns the mics into the 16 kHz mono the recognizers want (low-pass + keep 1 in 3).
// Models: srmodels.bin (from the core, ~3.3 MB) lives in the "model" flash partition. It is sent once over WiFi:
// POST /api/voice-model (multipart, like /api/update). Until it is there, voice stays off and nothing else changes.
// API (web.ino): GET /api/voice (state, mic level, what was heard), POST /api/voice?on=0|1 (saved), ?test=1 (act as if heard).
#if HAS_VOICE
#include <esp_partition.h>
#include "esp_wn_iface.h"
#include "esp_wn_models.h"
#include "esp_mn_iface.h"
#include "esp_mn_models.h"
#include "esp_mn_speech_commands.h"
extern "C" char *flite_g2p(const char *graphemes, int sws);   // flite_g2p.h has no C++ guard

enum { VC_WEATHER = 1 };
struct VoicePhrase { uint8_t id; const char *say; };
static const VoicePhrase VOICE_PHRASES[] = {
  {VC_WEATHER, "weather"}, {VC_WEATHER, "show the weather"}, {VC_WEATHER, "show me the weather"},
  {VC_WEATHER, "what is the weather"}, {VC_WEATHER, "how is the weather"}, {VC_WEATHER, "weather forecast"},
};

static const esp_partition_t *vmPart = nullptr;
static bool voiceOn = true;                        // the user's switch (NVS "voice"); on by default once the models are there
static bool voiceRunning = false, voiceModelOk = false;
static bool voiceCrashed = false;                  // the recognizer's start crashed the last boot: sit this boot out (no reboot loop)
static uint32_t voiceStartedMs = 0;
static volatile uint8_t voiceReq = 0;              // set by the recognizer task, acted on by voiceService() (main loop)
static volatile uint32_t voiceWakes = 0, voiceHeardN = 0, voiceTimeouts = 0, voiceHeardMs = 0;
static volatile int32_t voiceLevel = 0;            // mic loudness (peak of the last chunk, 0-32767): for /api/voice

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

// Fills out[outN] with 16 kHz mono: reads 3 x outN frames of 48 kHz stereo from the shared I2S bus.
static void voiceRead(int16_t *out, size_t outN) {
  size_t inFrames = outN * 3;
  if (inFrames > vfBufFrames) {
    free(vfBuf); vfBuf = (int16_t *)ps_malloc(inFrames * 4); vfBufFrames = vfBuf ? inFrames : 0;
    if (!vfBuf) { memset(out, 0, outN * 2); vTaskDelay(10); return; }
  }
  size_t got = i2s.readBytes((char *)vfBuf, inFrames * 4) / 4;
  size_t k = 0; int32_t peak = 0;
  for (size_t i = 0; i < got && k < outN; i++) {
    float v = 0.5f * ((float)vfBuf[2 * i] + (float)vfBuf[2 * i + 1]);   // both mics together
    vfHist[vfPos] = v; vfPos = (vfPos + 1) % VF_TAPS;
    if (++vfPhase < 3) continue;
    vfPhase = 0;
    float acc = 0;
    for (int t = 0, p = vfPos; t < VF_TAPS; t++, p = (p + 1) % VF_TAPS) acc += vfCoef[t] * vfHist[p];
    int32_t s = (int32_t)lrintf(acc); s = s > 32767 ? 32767 : s < -32768 ? -32768 : s;
    out[k++] = (int16_t)s; if (abs(s) > peak) peak = abs(s);
  }
  if (!got) vTaskDelay(10);
  while (k < outN) out[k++] = 0;
  voiceLevel = peak;
}

// ---- The recognizer task: wait for "Hi ESP" (WakeNet), then up to ~6 s for a command (MultiNet), then wait again ----
static const esp_wn_iface_t *wn = nullptr;
static const esp_mn_iface_t *mn = nullptr;
static model_iface_data_t *wnData = nullptr, *mnData = nullptr;

static void voiceTask(void *) {
  int wnN = wn->get_samp_chunksize(wnData), mnN = mn->get_samp_chunksize(mnData);
  int16_t *buf = (int16_t *)ps_malloc(sizeof(int16_t) * std::max(wnN, mnN));
  bool listening = false;                          // false = waiting for "Hi ESP", true = waiting for a command
  for (;;) {
    if (!voiceOn || !buf) { vTaskDelay(200); continue; }
    voiceRead(buf, listening ? mnN : wnN);
    if (!listening) {
      if (wn->detect(wnData, buf) == WAKENET_DETECTED) {
        voiceWakes++;
        Serial.println("Voice: Hi ESP");
        soundVoiceChime();                         // plays even when muted (Hog's rule for prompts)
        mn->clean(mnData);
        listening = true;
      }
      continue;
    }
    esp_mn_state_t st = mn->detect(mnData, buf);
    if (st == ESP_MN_STATE_DETECTING) continue;
    if (st == ESP_MN_STATE_DETECTED) {
      esp_mn_results_t *r = mn->get_results(mnData);
      int id = r && r->num > 0 ? r->command_id[0] : -1;
      Serial.printf("Voice: command %d (%.2f)\n", id, r && r->num > 0 ? r->prob[0] : 0.0f);
      if (id == VC_WEATHER) { voiceHeardN++; voiceHeardMs = millis(); voiceReq = VC_WEATHER; }
    } else voiceTimeouts++;                        // nothing understood: back to waiting for "Hi ESP"
    listening = false;                             // (no wn->clean(): WakeNet resets itself after a detection, and its
                                                   // clean() crashed in dl_convq_queue_bzero on the board)
  }
}

// The "model" partition holds srmodels.bin: a model count (a few), then the models. Erased flash reads 0xFFFFFFFF.
static bool voiceModelPresent() {
  if (!vmPart) return false;
  uint32_t n = 0;
  return esp_partition_read(vmPart, 0, &n, 4) == ESP_OK && n >= 1 && n <= 32;
}

// The models can't be memory-mapped where they live (0x1C20000: the S3 maps only the first 16 MB of flash for data),
// so the ones we use are copied into PSRAM (~3 MB) as a smaller srmodels image and loaded from there (srmodel_load).
// srmodels layout: count, then per model: name[32], file count, per file: name[32], offset from the start, size.
static srmodel_list_t *voiceLoadModels() {
  const char *want[] = {"fst", "wn9_hiesp", "mn7_en"};
  auto rd32 = [](uint32_t off) { uint32_t v = 0; esp_partition_read(vmPart, off, &v, 4); return v; };
  struct F { char name[32]; uint32_t off, size; };
  struct M { char name[32]; uint32_t nf; F f[6]; };
  M keep[3]; int nk = 0;
  uint32_t n = rd32(0), pos = 4, total = 4, dataBytes = 0;
  for (uint32_t i = 0; i < n && i < 32; i++) {
    M m; esp_partition_read(vmPart, pos, m.name, 32); m.name[31] = 0; pos += 32;
    m.nf = rd32(pos); pos += 4;
    for (uint32_t j = 0; j < m.nf; j++) {
      F f; esp_partition_read(vmPart, pos, f.name, 32); f.name[31] = 0; f.off = rd32(pos + 32); f.size = rd32(pos + 36); pos += 40;
      if (j < 6) m.f[j] = f;
    }
    bool use = m.nf <= 6 && nk < 3;
    if (use) { use = false; for (const char *w : want) use |= !strcmp(m.name, w); }
    if (!use) continue;
    keep[nk++] = m; total += 36 + 40 * m.nf;
    for (uint32_t j = 0; j < m.nf; j++) dataBytes += (m.f[j].size + 15) & ~15u;
  }
  if (nk < 2) return nullptr;
  total = (total + 15) & ~15u;
  uint8_t *img = (uint8_t *)heap_caps_aligned_alloc(16, total + dataBytes, MALLOC_CAP_SPIRAM);
  if (!img) { Serial.printf("Voice: no PSRAM for the models (%u KB)\n", (unsigned)((total + dataBytes) / 1024)); return nullptr; }
  // Flash is read through our own small internal buffer. Read straight into PSRAM, the flash driver borrows the largest
  // free internal block (up to 16 KB) for every read: ~200 times in a row, while WiFi and the panel were running. That
  // was the dip to ~100 bytes free at voice start (and the freeze/stutter risk).
  static const uint32_t VM_CHUNK = 4096;
  uint8_t *bounce = (uint8_t *)heap_caps_malloc(VM_CHUNK, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!bounce) { heap_caps_free(img); Serial.println("Voice: no RAM for the model copy"); return nullptr; }
  uint32_t h = 0, d = total;
  auto w32 = [&](uint32_t v) { memcpy(img + h, &v, 4); h += 4; };
  w32(nk);
  for (int i = 0; i < nk; i++) {
    memcpy(img + h, keep[i].name, 32); h += 32; w32(keep[i].nf);
    for (uint32_t j = 0; j < keep[i].nf; j++) {
      F &f = keep[i].f[j];
      memcpy(img + h, f.name, 32); h += 32; w32(d); w32(f.size);
      for (uint32_t o = 0; o < f.size; o += VM_CHUNK) {  // small reads with a pause: each one stops the other core's
        uint32_t k = std::min<uint32_t>(VM_CHUNK, f.size - o);   // flash access
        esp_partition_read(vmPart, f.off + o, bounce, k);
        memcpy(img + d + o, bounce, k);
        if ((o & 16383) == 0) vTaskDelay(1);
      }
      d += (f.size + 15) & ~15u;
    }
  }
  heap_caps_free(bounce);
  Serial.printf("Voice: %d models copied to PSRAM (%u KB)\n", nk, (unsigned)(d / 1024));
  return srmodel_load(img);                        // the image stays: the recognizers read their weights from it
}

// Runs in its own short-lived task on core 0 (voiceStart): copying 3 MB of models and building the recognizers took
// ~2 s, and on the main loop that froze the panel.
static volatile bool voiceStarting = false;
static uint32_t voiceStartLow = 0;                 // lowest free internal RAM seen up to the end of the start (for /api/voice)
static void voiceMemLog(const char *step, uint32_t lowBefore) {
  uint32_t low = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
  voiceStartLow = low;
  Serial.printf("Voice: %s, internal free %u, block %u, lowest %u%s\n", step, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL), (unsigned)low, low < lowBefore ? " (new low)" : "");
}
static void voiceStartWork() {
  int before = (int)heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
  prefs.putBool("vtry", true);                     // cleared 30 s after a good start; still set at boot = it crashed
  voiceFilterInit();
  // While the recognizers set up, every malloc() over 32 bytes goes to PSRAM first (normally only over 4 KB): their
  // buffers would otherwise take ~16 KB of the internal RAM (measured), which the WiFi and the panel need.
  uint32_t lowBefore = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
  voiceMemLog("starting", UINT32_MAX);
  srmodel_list_t *models = voiceLoadModels();
  voiceMemLog("models copied", lowBefore);
  heap_caps_malloc_extmem_enable(32);
  char *wnName = models ? esp_srmodel_filter(models, ESP_WN_PREFIX, "hiesp") : nullptr;
  char *mnName = models ? esp_srmodel_filter(models, ESP_MN_PREFIX, ESP_MN_ENGLISH) : nullptr;
  if (!wnName || !mnName) { heap_caps_malloc_extmem_enable(4096); Serial.println("Voice: models not found in the partition"); prefs.putBool("vtry", false); return; }
  wn = esp_wn_handle_from_name(wnName);
  wnData = wn ? wn->create(wnName, DET_MODE_95) : nullptr;
  mn = esp_mn_handle_from_name(mnName);
  mnData = mn ? mn->create(mnName, 6000) : nullptr;
  if (!wnData || !mnData) { heap_caps_malloc_extmem_enable(4096); Serial.println("Voice: recognizer start FAILED"); prefs.putBool("vtry", false); return; }
  esp_mn_commands_alloc(mn, mnData);
  for (const VoicePhrase &p : VOICE_PHRASES) {
    char *ph = flite_g2p(p.say, 1);
    if (ph) { esp_mn_commands_phoneme_add(p.id, p.say, ph); free(ph); }
  }
  esp_mn_commands_update();
  heap_caps_malloc_extmem_enable(4096);            // back to the core's setting (CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL)
  voiceMemLog("recognizers ready", lowBefore);
  // Stack in PSRAM (the recognizer never touches flash itself): keeps the internal RAM for the panel and video.
  voiceStartedMs = millis();
  voiceRunning = xTaskCreatePinnedToCoreWithCaps(voiceTask, "voice", 8192, nullptr, 1, nullptr, 0, MALLOC_CAP_SPIRAM) == pdPASS;
  Serial.printf("Voice: %s %s + %s, internal RAM used %d, free %u, PSRAM free %u\n", voiceRunning ? "listening," : "task FAILED,", wnName, mnName,
                before - (int)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)ESP.getFreePsram());
}
static void voiceStartTask(void *) { voiceStartWork(); voiceStarting = false; vTaskDelete(nullptr); }
static void voiceStart() {
  if (voiceRunning || voiceStarting || !voiceOn || !voiceModelOk || !micOk) return;
  voiceStarting = true;
  // Stack in internal RAM (this task reads flash); low priority, so drawing, WiFi and video decoding come first.
  if (xTaskCreatePinnedToCore(voiceStartTask, "vstart", 10240, nullptr, 1, nullptr, 0) != pdPASS) {
    voiceStarting = false; Serial.println("Voice: start task FAILED");
  }
}

void voiceBegin() {
  vmPart = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "model");
  voiceModelOk = voiceModelPresent();
  voiceOn = prefs.getBool("voice", true);
  voiceCrashed = prefs.getBool("vtry", false);       // no reboot loop: skip voice this boot (the next one tries again)
  if (voiceCrashed) prefs.putBool("vtry", false);
  Serial.printf("Voice: models %s, mics %s, %s\n", vmPart ? (voiceModelOk ? "ok" : "not sent yet") : "no partition",
                micOk ? "ok" : "missing", voiceOn ? "on" : "off");
  // Not started here: the first minute after boot (WiFi, location, weather over TLS) needs nearly all the internal
  // RAM. voiceService() starts the recognizer once that is over.
}

// Main loop side (from pollButton): act on what was heard.
void voiceService() {
  // Start in a quiet moment: from 60 s after boot, once the internal RAM has room to spare (no weather download,
  // upload or video start using it right then), checked once a second. After 3 more minutes it starts anyway.
  static bool tried = false;
  static uint32_t lastCheck = 0;
  uint32_t now = millis();
  if (!tried && now > 60000 && now - lastCheck >= 1000) {
    lastCheck = now;
    bool quiet = heap_caps_get_free_size(MALLOC_CAP_INTERNAL) >= 48 * 1024 &&
                 heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) >= 24 * 1024;
    if (quiet || now > 240000) { tried = true; if (!voiceCrashed) voiceStart(); }
  }
  if (voiceStartedMs && millis() - voiceStartedMs > 30000) { voiceStartedMs = 0; prefs.putBool("vtry", false); }
  uint8_t r = voiceReq;
  if (!r) return;
  voiceReq = 0;
  if (r == VC_WEATHER) { weatherNow = true; weatherPeek = true; buttonAction = BTN_NEXT; sndSay(SAY_WEATHER); }   // "Here's the weather."
}

static void voiceSetOn(bool on) {
  voiceOn = on; prefs.putBool("voice", on);
  if (on && !voiceRunning && millis() > 60000) voiceStart();   // off: the task stops reading the mics
}

void voiceJson(char *b, size_t n) {
  snprintf(b, n, "{\"on\":%s,\"running\":%s,\"model\":%s,\"mic\":%s,\"level\":%d,\"wakes\":%u,\"heard\":%u,\"timeouts\":%u,\"heardAgoMs\":%u,\"internalFree\":%u,\"internalMin\":%u,\"startLow\":%u,\"crashedLastBoot\":%s,\"say\":\"Hi E S P, then: weather\"}",
           voiceOn ? "true" : "false", voiceRunning ? "true" : "false", voiceModelOk ? "true" : "false", micOk ? "true" : "false",
           (int)voiceLevel, (unsigned)voiceWakes, (unsigned)voiceHeardN, (unsigned)voiceTimeouts,
           voiceHeardN ? (unsigned)(millis() - voiceHeardMs) : 0u, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
           (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL), (unsigned)voiceStartLow, voiceCrashed ? "true" : "false");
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
