// HAS_SENSORS boards (Waveshare): sound (ES8311 codec over I2S, amp enable GPIO 11) and motion (QMI8658 IMU), both on I2C 47/48.
// Chips and addresses from Waveshare's board page and a working ESPHome config: IMU QMI8658 @0x6B (0x6A on some
// builds), codec ES8311 @0x18, clock PCF85063 @0x51 (unused: no battery). Other boards get the do-nothing stand-ins at the end.
// Test API: POST /api/sound-test (chime), GET /api/sensors (accel, shake count), POST /api/sensors?chime=1|0
// (chime on every shake, not saved), POST /api/sensors?tap=0.15 (knock threshold in g, not saved; for tuning),
// ?top=0.6 (top-tap threshold in g, not saved).
// A shake is also a firmware event: sensorShakeCount / sensorShakeMs (the snow globe reads imuAgit).
// Motion controls (gestureService has the tap matrix): double taps by face, right = next, left = previous, top = kitchen
// timer, front = weather now; then single taps on the sides work for 10 s. Three on top = sound. Laid flat = screen off, standing
// up = on (only after it stood up once, so a loose board on a desk never sleeps). On its side = tall clock. Picked up = hi.
#if HAS_SENSORS
#include <Wire.h>
#include <ESP_I2S.h>
#include "voice_clips.h"                // spoken prompts (tools/make-voice.py)

static const int PIN_SDA = 47, PIN_SCL = 48;
static const int PIN_BCLK = 43, PIN_LRC = 38, PIN_DOUT = 21, PIN_MCLK = 12, PIN_AMP = 11;
static const uint32_t SND_RATE = 48000;

volatile uint32_t sensorShakeCount = 0;          // shakes seen since boot
volatile uint32_t sensorShakeMs = 0;             // millis() of the last shake
volatile float sensorShakeG = 0;                 // strength of the last shake (g above or below 1 g)
volatile float imuAgit = 0;                      // how hard it is being shaken right now: peak of |g - 1|, fading ~0.92 per 20 ms
volatile float imuAx = 0, imuAy = 0, imuAz = 0;  // latest acceleration in g
bool imuOk = false, soundOk = false;
uint8_t imuAddr = 0;
static bool chimeOnShake = false;
static float tapG = 0.3f;                         // a knock = the reading jumps this far (g) between two samples (4 ms)
// A tap on top (sound on/off, timer) needs a harder knock: a glass or cup set down on the counter also arrives as a top
// tap (0.22 g measured, more on a hard counter; Hog 2026-12-22: the kitchen board kept switching sound). 0.6 g = a firm tap.
static float topG = 0.6f;
static const float TAP_EVEN = 0.35f;              // (a guess, not measured on a board yet: the serial log shows both knocks)
static volatile uint8_t gestureEv = 0;            // set by the IMU task, handled by gestureService(): GE_* bits
enum { GE_DOWN = 4, GE_UP = 8, GE_SIDE = 32, GE_LEVEL = 64, GE_PICKUP = 128 };
static volatile int8_t sideDir = 0;               // GE_SIDE: which way it was turned
// The QMI8658 axis gravity runs along when the panel stands normally (0 = x, 1 = y); the other in-plane axis is
// "on its side". Set from Hog's board (the board plugs onto the panel's HUB75 header, so it sits the same way on every panel).
#define IMU_DOWN_AXIS 0
static volatile float knockLastG = 0;             // for tuning (/api/sensors): the last knock and how many were seen
static volatile uint32_t knockN = 0, tapN = 0, doubleN = 0;
enum { FACE_TOP = 1, FACE_LEFT, FACE_RIGHT, FACE_FRONT };
static volatile uint8_t tapEv = 0;                // a tap group: count << 4 | TAP_UNSURE | FACE_*, handled by gestureService()
#define TAP_UNSURE 8
static float faceR = 1;                           // left/right sign (/api/sensors?flip=1 for testing)
static char groupFace = 'T';
static bool groupUnsure = false;                  // the group's side (L/R) was a close call (see imuTask)
static char faceLog[11] = "          ";           // the last 10 knocks' faces (T L R F), newest last: for the tap probe
static char rawLog[31] = "                              ";   // the same knocks as the board's strongest axis and sign
static volatile uint8_t sndReq = 0;              // 1 = chime, 2 = beep, ... 0x80 + SAY_* = spoken prompt; set by anyone, played by the sound task
static volatile bool alarmVoice = false;          // the next alarm ring starts with "Time's up!"
static I2SClass i2s;
static const int16_t *volatile pcmData = nullptr;   // video sound: 24 kHz mono 16-bit, owned by the player
static volatile uint32_t pcmN = 0;
static volatile bool pcmStop = false, pcmBusy = false;
// Streamed video sound (long PJV4 videos): a ring of 24 kHz samples in PSRAM; the player's decode task writes
// (pcmWr), the sound task reads (pcmRd). Both count samples since the start, the ring index is count % pcmRingN.
static int16_t *pcmRing = nullptr;
static uint32_t pcmRingN = 0;
static volatile uint32_t pcmWr = 0, pcmRd = 0, pcmUnder = 0;

static bool i2cWrite(uint8_t addr, uint8_t reg, uint8_t val) {
  Wire.beginTransmission(addr); Wire.write(reg); Wire.write(val);
  return Wire.endTransmission() == 0;
}
static int i2cRead(uint8_t addr, uint8_t reg) {
  Wire.beginTransmission(addr); Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom((int)addr, 1) != 1) return -1;
  return Wire.read();
}

// ES8311 as a slave to our I2S clocks, 48 kHz, MCLK 256 x fs = 12.288 MHz, 16-bit I2S. Register values follow
// Espressif's es8311 driver (coefficient row for 12.288 MHz / 48 kHz).
static bool es8311Init() {
  const uint8_t A = 0x18;
  if (i2cRead(A, 0xFD) < 0) return false;        // chip id register: no answer = not there
  i2cWrite(A, 0x00, 0x1F); delay(20);            // reset
  i2cWrite(A, 0x00, 0x00);
  i2cWrite(A, 0x00, 0x80);                       // power on, slave mode
  i2cWrite(A, 0x01, 0x3F);                       // all clocks on, clock from the MCLK pin
  i2cWrite(A, 0x02, 0x00);                       // pre-divider 1, multiplier 1
  i2cWrite(A, 0x03, 0x10);                       // ADC osr
  i2cWrite(A, 0x04, 0x10);                       // DAC osr
  i2cWrite(A, 0x05, 0x00);                       // ADC / DAC divider 1
  i2cWrite(A, 0x06, 0x03);                       // BCLK divider (unused as slave)
  i2cWrite(A, 0x07, 0x00); i2cWrite(A, 0x08, 0xFF);   // LRCK divider 256
  i2cWrite(A, 0x09, 0x0C); i2cWrite(A, 0x0A, 0x0C);   // I2S, 16-bit in and out
  i2cWrite(A, 0x0D, 0x01);                       // power up the analog circuits
  i2cWrite(A, 0x0E, 0x02);
  i2cWrite(A, 0x12, 0x00);                       // power up the DAC
  i2cWrite(A, 0x13, 0x10);                       // enable the output driver
  i2cWrite(A, 0x1C, 0x6A);
  i2cWrite(A, 0x37, 0x08);                       // DAC equalizer bypass
  i2cWrite(A, 0x31, 0x00);                       // DAC unmuted
  i2cWrite(A, 0x32, 0xBF);                       // DAC volume 0 dB = full clean volume (above this clips on the small speaker)
  return true;
}

// Everything the speaker plays goes through here, so the tap sensing knows when the speaker itself may shake the board.
static volatile float sndJoltNow = 0;             // for tuning (/api/sensors): the jolt (g) the speaker gives at full loudness
static volatile uint32_t sndHeardAt = 0;          // millis() when something louder than a whisper last went out (0 = never)
static volatile float sndLevel = 0;               // how loud the low notes (they do the shaking) are now: 0..1, fading in ~0.2 s
static volatile uint32_t duckAt = 0, duckN = 0;   // a first knock during a video: its sound is turned down for a moment (0 = not)
static void sndWrite(uint8_t *b, size_t n) {
  const int16_t *v = (const int16_t *)b;
  static float lp = 0; float top = 0; bool heard = false;
  for (size_t i = 0; i < n / 2; i += 2) { lp += (v[i] - lp) / 16; top = std::max(top, fabsf(lp)); heard |= v[i] > 1500 || v[i] < -1500; }
  sndLevel = std::max(top / 32768, sndLevel * expf(-(float)(n / 4) / (SND_RATE / 5)));
  if (heard) sndHeardAt = std::max<uint32_t>(1, millis());
  i2s.write(b, n);
}

// One note with a short fade in and out, written as 16-bit stereo frames.
static void sndNote(float hz, int ms, float vol) {
  const int total = SND_RATE * ms / 1000, fade = SND_RATE / 200;     // 5 ms fades: no clicks
  int16_t buf[256 * 2];
  float ph = 0, step = 2.0f * PI * hz / SND_RATE;
  for (int n = 0; n < total;) {
    int k = 0;
    for (; k < 256 && n < total; k++, n++) {
      float e = 1.0f;
      if (n < fade) e = (float)n / fade; else if (n > total - fade) e = (float)(total - n) / fade;
      float tail = 1.0f - 0.6f * n / total;                          // chime-like decay
      int16_t s = (int16_t)(sinf(ph) * 32000.0f * vol * e * tail);
      buf[2 * k] = buf[2 * k + 1] = s;
      ph += step; if (ph > 2 * PI) ph -= 2 * PI;
    }
    sndWrite((uint8_t *)buf, k * 4);
  }
}

// One spoken prompt (voice_clips.h): mu-law 16 kHz, expanded and tripled to 48 kHz stereo (linear). A prompt always
// plays to the end (Hog: cut-off words were hard to follow); quick taps don't queue a string of words because sndReq
// holds only the newest request, so after "3 minutes" comes straight to the latest count. If a video starts while a
// prompt is being said (e.g. "No weather" and the show moves on to a video), the rest of the prompt is mixed into the
// video's sound instead of being cut off; if the video stops first, the prompt carries on from where it was.
static int16_t ulaw(uint8_t u) { u = ~u; int t = (((u & 0x0F) << 3) + 0x84) << ((u & 0x70) >> 4); return (u & 0x80) ? 0x84 - t : t - 0x84; }
static volatile int8_t mixReq = -1;               // SAY_* waiting to be mixed into a video's sound
static volatile uint32_t sayFrom = 0;             // where the next prompt starts (16 kHz samples): >0 = carrying on
static const uint8_t *mixD = nullptr;
static uint32_t mixN = 0, mixPos = 0;             // clip length and position in 48 kHz samples (each 16 kHz sample x3)
static uint8_t mixClip = 0;
// Returns true if a video took over and the rest of the prompt went to the mixer.
static bool sndClip(uint8_t c, uint32_t from) {
  if (c >= SAY_COUNT) return false;
  const uint8_t *d = voiceData + voiceClipAt[c][0]; uint32_t n = voiceClipAt[c][1];
  if (from >= n) return false;
  int16_t out[128 * 6];
  int prev = ulaw(d[from]) * 15 / 16;              // near full scale (Hog: 9/16 was too quiet)
  uint32_t i = from;
  for (; i < n && sndReq != 3 && sndReq != 5;) {
    int k = 0;
    for (; k < 128 && i < n; k++, i++) {
      int cur = ulaw(d[i]) * 15 / 16;
      for (int j = 0; j < 3; j++) { int16_t v = (int16_t)(prev + (cur - prev) * (j + 1) / 3); out[6 * k + 2 * j] = out[6 * k + 2 * j + 1] = v; }
      prev = cur;
    }
    sndWrite((uint8_t *)out, k * 12);
  }
  if (i >= n) return false;
  mixClip = c; mixD = d; mixN = n * 3; mixPos = i * 3;   // a video started: the mixer says the rest over it
  return true;
}

// A spoken prompt during a video (Hog: a top double tap while a video played started the timer silently): the sound
// task mixes it into the video's sound, which drops to a third while the words play. Muted video stays silent. A new
// prompt waits for the one being said to finish (never cut off mid-word); only the newest waiting one is kept.
static void mixStart() {
  int8_t c = mixReq;
  if (c >= 0 && !mixN) {
    mixReq = -1; mixClip = c; mixD = voiceData + voiceClipAt[c][0]; mixN = voiceClipAt[c][1] * 3;
    mixPos = sayFrom * 3; sayFrom = 0; if (mixPos >= mixN) mixN = 0;
  }
}
static int duckGain = 256;                        // the video's sound, 0..256: down and up again in 2 ms, without a click
static bool duckOn = false; static const int DUCK_TO = 40;   // a sixth: too little to be felt as a knock
static inline int16_t mixOne(int16_t v) {
  if (soundMuted) v = 0;
  if (duckOn ? duckGain > DUCK_TO : duckGain < 256) duckGain += duckOn ? -2 : 2;
  v = v * duckGain / 256;
  if (!mixN) return v;
  int o = v / 3 + ulaw(mixD[mixPos / 3]) * 15 / 16;
  if (++mixPos >= mixN) mixN = 0;
  return (int16_t)(o > 32767 ? 32767 : o < -32768 ? -32768 : o);
}

// The video stopped before its prompt was said (the tap itself usually ends the video, e.g. starting the timer): say
// it on its own right after. One that was half said carries on from where it was (no repeated words).
static void mixLeftover() {
  if (mixN) { if (!sndReq) { sayFrom = mixPos / 3; sndReq = 0x80 + mixClip; } mixN = 0; return; }   // a waiting mixReq follows
  int8_t c = mixReq;
  if (c >= 0 && !sndReq) { mixReq = -1; sndReq = 0x80 + c; }
}
// A video is starting: a prompt still waiting in sndReq would be overwritten, so it moves to the mixer.
static void sayOverVideo() { uint8_t q = sndReq; if (q >= 0x80) mixReq = q - 0x80; }

// A video asking for its sound just as the task finished the sound before could lose pcmBusy: then closing the video
// freed the sound the task was still reading (a crash). So the task says itself that it is busy, before it looks at pcmStop.
static void sndFilmStart() { pcmBusy = true; __sync_synchronize(); }
static void soundTask(void *) {
  bool ampWarm = false;                            // the amp is still on from the sound just before
  for (;;) {
    if (!sndReq && !pcmBusy && mixReq >= 0) { sndReq = 0x80 + mixReq; mixReq = -1; }   // asked for just as a video ended
    uint8_t r = sndReq;
    if (!r) { timerRing(); if (sndReq) continue; if (ampWarm) { ampWarm = false; digitalWrite(PIN_AMP, LOW); } vTaskDelay(20); continue; }
    sndReq = 0;
    // Tap feedback (ticks, mute blips, spoken prompts) and the timer alarm ignore mute (Hog): mute is for content sound.
    bool always = r >= 6 && r != 12;               // (12 = the rain nudge, content sound: mute silences it)
    if (soundMuted && r != 3 && r != 5 && !always) continue;   // muted: chimes are skipped, video sound plays silently
    bool ampOn = always || !soundMuted || mixN || mixReq >= 0;   // a prompt carries on over muted video
    if (ampOn && !ampWarm) {                       // amp waking up: 120 ms of silence first so the first word isn't lost
      digitalWrite(PIN_AMP, HIGH); delay(30);
      int16_t z[128 * 2] = {0}; for (int i = 0; i < 23; i++) sndWrite((uint8_t *)z, sizeof(z));
    } else if (!ampOn) digitalWrite(PIN_AMP, LOW);
    ampWarm = false;
    auto ampFollow = [&ampOn]() {                  // tap during a video: mute / unmute, or a prompt to speak
      duckOn = duckAt != 0;
      mixStart();
      bool want = !soundMuted || mixN;
      if (want != ampOn) { ampOn = want; digitalWrite(PIN_AMP, ampOn ? HIGH : LOW); }
    };
    if (r == 3 || r == 5) sndFilmStart();
    if (r >= 0x80) {                                                               // spoken prompt
      uint32_t from = sayFrom; sayFrom = 0;
      if (sndClip(r - 0x80, from)) { ampWarm = ampOn; continue; }                  // a video took over: it says the rest
    }
    else if (r == 6) { sndNote(1318.5f, 90, 0.4f); sndNote(880.0f, 160, 0.4f); }     // muted: falling blip
    else if (r == 7) { sndNote(880.0f, 90, 0.4f); sndNote(1318.5f, 160, 0.4f); }     // unmuted: rising blip
    else if (r == 12) { sndNote(1568.0f, 150, 0.2f); sndNote(1318.5f, 150, 0.2f); sndNote(1046.5f, 420, 0.2f); }   // rain or snow is close
    else if (r == 9) sndNote(2637.0f, 40, 0.35f);                                   // tap ack: forward / more
    else if (r == 10) sndNote(1760.0f, 40, 0.35f);                                  // tap ack: back / less
    else if (r == 8) {                                                              // timer alarm (even when muted)
      if (alarmVoice) { alarmVoice = false; sndClip(SAY_TIMES_UP, 0); for (int i = 0; i < 2; i++) { sndNote(2093.0f, 120, 0.5f); sndNote(1568.0f, 120, 0.5f); } }
      else for (int i = 0; i < 3; i++) { sndNote(2093.0f, 120, 0.5f); sndNote(1568.0f, 120, 0.5f); }
    }
    else if (r == 4) { sndNote(2093.0f, 90, 0.22f); sndNote(2637.0f, 90, 0.22f); sndNote(3136.0f, 90, 0.22f); sndNote(4186.0f, 260, 0.2f); }   // soft music-box tinkle (snow globe)
    else
    if (r == 3) {                                  // video sound, doubled to 48 kHz stereo (linear), in short chunks so Stop is quick
      const int16_t *d = pcmData; uint32_t n = pcmN;
      int16_t out[256 * 2];
      for (uint32_t i = 0; i < n && !pcmStop;) {
        ampFollow();
        int k = 0;
        for (; k < 128 && i < n; k++, i++) {
          int16_t a = d[i], b = (i + 1 < n) ? d[i + 1] : a, m = (int16_t)(((int)a + b) / 2);
          out[4 * k] = out[4 * k + 1] = mixOne(a); out[4 * k + 2] = out[4 * k + 3] = mixOne(m);
        }
        sndWrite((uint8_t *)out, k * 8);
      }
      mixLeftover();
    } else if (r == 5) {                           // streamed video sound: same doubling, from the ring; silence while it is empty
      int16_t out[128 * 4];
      uint32_t owed = 0;                           // samples the silence stood for: left out once there is sound again, so it stays with the picture
      while (!pcmStop) {
        ampFollow();
        uint32_t have = pcmWr - pcmRd;
        if (have && owed) { const uint32_t cut = have < owed ? have : owed; pcmRd += cut; owed -= cut; continue; }
        const uint32_t k = have < 128 ? have : 128;
        if (!k) { owed += 128; for (int j = 0; j < 128 * 2; j++) out[2 * j] = out[2 * j + 1] = mixOne(0); sndWrite((uint8_t *)out, 128 * 8); pcmUnder++; continue; }
        for (uint32_t j = 0; j < k; j++) {
          uint32_t i = pcmRd + j;
          int16_t a = pcmRing[i % pcmRingN], b = j + 1 < k ? pcmRing[(i + 1) % pcmRingN] : a, m = (int16_t)(((int)a + b) / 2);
          out[4 * j] = out[4 * j + 1] = mixOne(a); out[4 * j + 2] = out[4 * j + 3] = mixOne(m);
        }
        __sync_synchronize();
        pcmRd += k;
        sndWrite((uint8_t *)out, k * 8);
      }
      mixLeftover();
    } else if (r == 1) { sndNote(1318.5f, 160, 0.5f); sndNote(1760.0f, 160, 0.5f); sndNote(2093.0f, 320, 0.5f); }   // E6 A6 C7
    else sndNote(880.0f, 250, 0.5f);
    int16_t z[128 * 2] = {0}; sndWrite((uint8_t *)z, sizeof(z));   // a little silence before the amp goes off
    delay(20);
    if (sndReq != 3 && sndReq != 5) pcmBusy = false;   // a video asked to start meanwhile: it is still busy
    if (sndReq && ampOn) ampWarm = true;           // another sound is waiting: keep the amp on (no lost start)
    else digitalWrite(PIN_AMP, LOW);
  }
}

// Video sound (the player calls these). The buffer must stay valid until soundStopPcm() returns.
void soundStopPcm() { pcmStop = true; __sync_synchronize(); uint32_t t = millis(); while (pcmBusy && millis() - t < 400) delay(2); }
void soundPlayPcm(const int16_t *d, uint32_t n) {
  if (!soundOk || !d || !n) return;
  soundStopPcm();
  pcmData = d; pcmN = n; pcmStop = false; pcmBusy = true; sayOverVideo(); sndReq = 3;
}
// Streamed video sound: open a ring of n samples (PSRAM), write into it as the video is read, start it with the first
// picture, close at the end. soundStreamRoom() = samples that fit now.
bool soundStreamOpen(uint32_t n) {
  if (!soundOk) return false;
  soundStopPcm();
  free(pcmRing); pcmRing = (int16_t *)ps_malloc(n * 2); pcmRingN = pcmRing ? n : 0;
  pcmWr = pcmRd = pcmUnder = 0;
  return pcmRing != nullptr;
}
uint32_t soundStreamRoom() { return pcmRing ? pcmRingN - (pcmWr - pcmRd) : 0; }
void soundStreamWrite(const int16_t *d, uint32_t n) {     // the caller checked soundStreamRoom()
  for (uint32_t i = 0; i < n; i++) pcmRing[(pcmWr + i) % pcmRingN] = d[i];
  __sync_synchronize();
  pcmWr += n;
}
void soundStreamPlay() { if (pcmRing) { pcmStop = false; pcmBusy = true; sayOverVideo(); sndReq = 5; } }
uint32_t soundStreamClose() { soundStopPcm(); uint32_t u = pcmUnder; free(pcmRing); pcmRing = nullptr; pcmRingN = 0; return u; }
// Show sounds never replace a prompt that is waiting to be said.
void soundChime() { if (soundOk && sndReq < 0x80 && !pcmBusy) sndReq = 1; }
void soundBeep() { if (soundOk && sndReq < 0x80 && !pcmBusy) sndReq = 2; }
void soundNudge() { if (soundOk && sndReq < 0x80 && !pcmBusy) sndReq = 12; }
void soundTinkle() { if (soundOk && sndReq < 0x80 && !pcmBusy) sndReq = 4; }       // the snow globe's shake sound
// Kitchen timer: rings every 2 s even when muted; says "Time's up!" on the first two rings and then every 5th.
void soundAlarm() {
  static uint32_t lastMs = 0, ring = 0;
  if (!soundOk || pcmBusy || sndReq >= 0x80) return;   // let a waiting prompt be said first
  uint32_t now = millis(); if (now - lastMs > 5000) ring = 0; lastMs = now;
  alarmVoice = ring < 2 || ring % 5 == 0; ring++;
  sndReq = 8;
}
static void sndAck(uint8_t r) { if (soundOk && !pcmBusy) { if (r >= 0x80) sayFrom = 0; sndReq = r; } }   // tap acknowledgement (silent during a video)
static void sndSay(uint8_t c) { if (soundOk && pcmBusy) mixReq = c; else sndAck(0x80 + c); }   // spoken prompt (voice_clips.h); over a video: mixed in
void timerSayPaused() { sndSay(SAY_PAUSED); }                                  // reminder (timer.ino)
static void sayMinutesLeft(uint32_t ms) {                                     // "7 minutes" after a timer change
  uint32_t m = (ms + 30000) / 60000; if (!m) m = 1;
  sndSay(m > 60 ? SAY_OVER_HOUR : SAY_MIN_1 + m - 1);
}

// QMI8658: WHO_AM_I (reg 0) = 0x05. Accelerometer only, +-4 g (8192 LSB/g), 125 Hz.
static bool imuInit() {
  for (uint8_t a : {(uint8_t)0x6B, (uint8_t)0x6A}) {
    if (i2cRead(a, 0x00) != 0x05) continue;
    imuAddr = a;
    i2cWrite(a, 0x60, 0xB0); delay(15);          // soft reset
    i2cWrite(a, 0x02, 0x40);                     // auto-increment registers
    i2cWrite(a, 0x03, 0x13);                     // accel +-4 g, 1000 Hz: a tap's first push lasts only a few ms
    i2cWrite(a, 0x08, 0x01);                     // enable the accelerometer
    return true;
  }
  return false;
}

static bool imuRead(float &x, float &y, float &z) {
  Wire.beginTransmission(imuAddr); Wire.write(0x35);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)imuAddr, 6) != 6) return false;
  int16_t v[3];
  for (int i = 0; i < 3; i++) { uint8_t lo = Wire.read(), hi = Wire.read(); v[i] = (int16_t)((hi << 8) | lo); }
  x = v[0] / 8192.0f; y = v[1] / 8192.0f; z = v[2] / 8192.0f;
  return true;
}

// 1000 Hz. A shake = the total acceleration jumps more than 0.7 g away from 1 g, at most twice a second.
// Taps: a knock starts when the reading jumps more than tapG away from the slow gravity (a sharp jolt; tilting or carrying
// it changes slowly). The case rings after a knock: the next knock counts after 100 ms if it stands out from the ringing.
// Knocks less than 0.45 s apart group (acted on sooner when more knocks would change nothing: tapsWanted); gestureService decides what 1, 2, 3 or more mean. A double tap's second knock must be
// at least TAP_EVEN of the first: something set down bounces weaker and weaker, a finger knocks about the same twice. The group's face is the one most of its first three knocks agree on, else the first's. A group is ignored if the
// board was moving (slow gravity g* changed > 0.15 g within 0.5 s: picked up, set down), just turned, or asleep.
// Orientation from g*: flat = |z| > 0.85 g, upright = |z| < 0.5 g.
// How many knocks on this face are enough to act on at once (3 = the most any face uses). While a video's sound plays the
// sides always need two: a single one could be the speaker.
static bool filmSound() { return pcmBusy && !soundMuted; }   // a video's sound is on
static uint8_t tapsWanted(char face) {
  if (kTimerRinging || helloUntil) return 1;
  if (face == 'L' || face == 'R') return tapsAwake() && !filmSound() ? 1 : 2;
  return face == 'F' ? 2 : 3;
}

static void imuTask(void *) {
  float gx = 0, gy = 0, gz = 0, px = 0, py = 0, pz = 0, peak = 0;
  float hist[3][6] = {};                              // g* every 100 ms for the last 0.6 s (moving check)
  bool first = true, seenUpright = false, asleep = false, armed = true, moved = false;
  uint32_t lastKnock = 0, quietSince = 0, uprightSince = 0, flatSince = 0, turnedAt = 0, histAt = 0;
  int knocks = 0, hi = 0;
  float peak1 = 0, env = 0;
  int8_t side = 0, sideSeen = 0;
  float lift = 0;
  uint32_t sideSince = 0, levelSince = 0, stillSince2 = 0, helloAt = 0;
  uint32_t gap = 0;                                   // between the last two knocks
  bool ticked = false;
  char kf[3] = {}; bool ku[3] = {};                   // the first three knocks' faces, and whether each was a close call
  // The speaker shakes the board too (measured on Hog's spare 2026-12-28: jolts of 0.39 to 0.77 g on the front and the
  // sides, even two in a row; the show jumped to the weather). A high bar for the whole video meant very hard taps (Hog).
  // So: 1. the bar for the first knock follows how loud the video is just now: sndJolt (the hardest the speaker shook the
  // board so far, reckoned for full loudness, fading by half in a minute) x sndLevel and a quarter more, at most FILM_MAX_G. 2. That first
  // knock turns the video down to a sixth for as long as a second one may follow: the speaker can't make that one, so a light one will do.
  // The last 0.8 s don't count for sndJolt, or a tap would raise the bar for itself. Spoken prompts: SAY_KNOCK_G.
  const float FILM_MIN_G = 0.25f, FILM_MAX_G = 0.7f, SAY_KNOCK_G = 0.4f;
  float sndJolt = 0.8f, slot[8] = {}; int slotI = 0; uint32_t slotAt = 0;
  for (;;) {
    float x, y, z;
    if (imuRead(x, y, z)) {
      imuAx = x; imuAy = y; imuAz = z;
      uint32_t now = millis();
      float d = sqrtf(x * x + y * y + z * z) - 1.0f, a = fabsf(d);
      imuAgit = std::max(a, imuAgit * 0.9958f);       // same fade as before (~0.92 per 20 ms)
      if (a > 0.7f && now - sensorShakeMs > 500) {
        sensorShakeMs = now; sensorShakeG = a; sensorShakeCount++;
        if (chimeOnShake) soundBeep();
      }
      if (first) {
        gx = px = x; gy = py = y; gz = pz = z; first = false;
        for (int i = 0; i < 6; i++) { hist[0][i] = x; hist[1][i] = y; hist[2][i] = z; }
      }
      float jx = x - gx, jy = y - gy, jz = z - gz, j = sqrtf(jx * jx + jy * jy + jz * jz);   // the jolt: away from gravity
      // The panel rings and rocks after a knock (a hard top tap for a long time). A new knock must stand out from that:
      // more than 1.6 x the ringing's envelope, which falls by half in ~70 ms.
      float envPrev = env;
      env = std::max(j, env * 0.99f);
      px = x; py = y; pz = z;
      gx += 0.005f * (x - gx); gy += 0.005f * (y - gy); gz += 0.005f * (z - gz);   // slow gravity, ~0.2 s
      if (now - histAt >= 100) { histAt = now; hi = (hi + 1) % 6; hist[0][hi] = gx; hist[1][hi] = gy; hist[2][hi] = gz; }
      float mv = 0;                                   // how far g* moved in the last 0.5 s
      for (int i = 0; i < 6; i++) mv = std::max(mv, fabsf(gx - hist[0][i]) + fabsf(gy - hist[1][i]) + fabsf(gz - hist[2][i]));
      const uint32_t heard = sndHeardAt;
      const bool film = filmSound(), loud = film || (heard && (int32_t)(now - heard) < 250);   // (signed: it may be a moment newer than now)
      const float level = sndLevel;
      if (film && !duckAt && level > 0.15f) slot[slotI] = std::max(slot[slotI], j / level);
      if (now - slotAt >= 100) {
        slotAt = now; slotI = (slotI + 1) % 8;
        if (film) sndJolt = std::min(2.0f, std::max({0.4f, sndJolt * 0.99885f, slot[slotI]}));   // (the oldest one)
        slot[slotI] = 0; sndJoltNow = sndJolt;
      }
      const float knockG = std::max(tapG * 0.6f, !loud || (film && knocks) ? 0 : film ? std::min(FILM_MAX_G, std::max(FILM_MIN_G, sndJolt * level * 1.25f)) : SAY_KNOCK_G);
      bool moving = mv > 0.15f || now - turnedAt < 1500 || asleep;
      // Knocks
      if (!armed && now - lastKnock >= 100) armed = true;
      // Sides and front are stiffer (the panel stands on its base): they need 0.6 x tapG. The top needs topG (checked
      // when the group ends), because a knock on the counter also arrives as a top tap.
      if (armed && j > knockG && j > envPrev * 1.6f) {
        gap = now - lastKnock; armed = false; lastKnock = now; peak = j; knockN++;
        // Which face: the jolt pushes the panel away from the tapped face. Measured against how it stands now (up =
        // slow gravity), so left/right follow the viewer when it is on its side. faceR flips left/right.
        float un = sqrtf(gx * gx + gy * gy + gz * gz); if (un < 0.1f) un = 1;
        float ux = gx / un, uy = gy / un, uz = gz / un, rx = -uy * faceR, ry = ux * faceR;
        float pu = jx * ux + jy * uy + jz * uz, pr = jx * rx + jy * ry, pz = jz;
        char f = fabsf(pu) >= fabsf(pr) && fabsf(pu) >= fabsf(pz) ? 'T' : fabsf(pr) >= fabsf(pz) ? (pr < 0 ? 'R' : 'L') : pz > 0 ? 'F' : 'R';
        // A side call is unsure when it came from the -z rule below or the sideways push barely won: a panel still
        // rocking from the last tap can tip those either way (Hog: the second left tap on the timer sometimes went up).
        bool unsure = (f == 'L' || f == 'R') && (fabsf(pr) < fabsf(pz) || fabsf(pr) < 1.5f * std::max(fabsf(pu), fabsf(pz)));
        // (Measured on Hog's panel 2026-12-11: front = +z; a tap on the right edge twists the panel and the board,
        // which sits left of centre, moves forward: -z. Nobody taps the back, so -z counts as right.)
        {
        float ax = fabsf(jx) >= fabsf(jy) && fabsf(jx) >= fabsf(jz) ? jx : fabsf(jy) >= fabsf(jz) ? jy : jz;
        char rawA = fabsf(jx) >= fabsf(jy) && fabsf(jx) >= fabsf(jz) ? 'x' : fabsf(jy) >= fabsf(jz) ? 'y' : 'z';
        memmove(faceLog, faceLog + 1, sizeof(faceLog) - 2); faceLog[sizeof(faceLog) - 2] = f;
        memmove(rawLog, rawLog + 3, sizeof(rawLog) - 4); rawLog[sizeof(rawLog) - 4] = ax < 0 ? '-' : '+'; rawLog[sizeof(rawLog) - 3] = rawA; rawLog[sizeof(rawLog) - 2] = ' ';
        if (!knocks) { groupFace = f; groupUnsure = unsure; peak1 = j; Serial.printf("Knock on %c (jolt %+.2f %+.2f %+.2f)\n", f, jx, jy, jz); }
        if (!knocks) { moved = false; ticked = false; }
        if (knocks < 3) { kf[knocks] = f; ku[knocks] = unsure; }
        // One knock can be read on the wrong side: of three, the side two of them agree on counts (else the first one's).
        if (knocks == 2 && kf[1] == kf[2] && kf[0] != kf[1]) { groupFace = kf[1]; groupUnsure = ku[1] && ku[2]; }
        if (knocks < 99) knocks++;
        if (film) { if (!duckAt) duckN++; duckAt = now ? now : 1; }
        }
      } else if (!armed && now - lastKnock < 60) { peak = std::max(peak, j); if (knocks == 1) peak1 = peak; }
      if (knocks) moved |= moving;
      // Act as soon as the group can't mean anything else (Hog, 2026-12-28: taps lag). The sides and the front have no triple tap, so
      // their second knock acts at once, and so does every single one while single taps count. The top has to wait
      // for a third knock, but only about as long as the first two were apart. (70 ms: the knock's own peak is in.)
      uint8_t want = knocks ? tapsWanted(groupFace) : 0;
      if (knocks == 2 && want == 2 && kf[0] != kf[1]) want = 3;   // two that disagree: a third one may settle it
      if (knocks == 2 && !ticked && !moved && want == 3 && now - lastKnock >= 70 && (groupFace != 'T' || peak1 > topG) && peak >= peak1 * TAP_EVEN) { ticked = true; sndAck(9); }   // felt it
      const uint32_t rest = knocks >= want && !(moved && kTimerRinging) ? 70 : knocks == 2 ? std::min<uint32_t>(450, std::max<uint32_t>(250, gap + 120)) : 450;
      if (knocks && now - lastKnock > rest && (armed || rest == 70)) {
        knockLastG = peak;
        // The top needs topG (its first knock's peak), because a knock on the counter also arrives as a top tap
        // (a glass set down); sides and front only 0.6 x tapG.
        if (groupFace == 'T' && peak1 <= topG) moved = true;
        if (kTimerRinging && knocks >= 2) moved = false;   // slapped to stop the alarm: that rocks it, and it counts
        Serial.printf("Knocks: %d (first %.2f, last %.2f g)%s\n", knocks, peak1, peak, moved ? " ignored: moving" : "");
        if (knocks == 2 && peak < peak1 * TAP_EVEN && !kTimerRinging) { knocks = 1; Serial.println("  the second is only a bounce"); }
        uint8_t fi = groupFace == 'T' ? FACE_TOP : groupFace == 'L' ? FACE_LEFT : groupFace == 'R' ? FACE_RIGHT : FACE_FRONT;
        uint8_t us = groupUnsure ? TAP_UNSURE : 0;
        if (!moved && knocks == 1) { tapEv = 0x10 | us | fi; tapN++; }
        else if (!moved && knocks == 2) { tapEv = 0x20 | us | fi; doubleN++; }
        else if (!moved) tapEv = std::min(knocks, 15) << 4 | us | fi;   // three or more: minutes on the timer, or to stop the alarm
        if (!moved && (knocks > 1 || !film)) memset(slot, 0, sizeof(slot));   // that was a finger, not the speaker
        knocks = 0; duckAt = 0;
      }
      // Picked up: it was still for 10 s, then it tilts or is lifted (the jolt averaged over ~0.1 s, so a tap's short
      // spike doesn't count). At most every 30 s.
      lift += 0.01f * (a - lift);
      if (mv > 0.05f || lift > 0.03f) {
        if ((mv > 0.15f || (lift > 0.08f && !loud)) && now - stillSince2 > 10000 && now - helloAt > 30000 && !asleep) {
          helloAt = now; gestureEv |= GE_PICKUP; Serial.printf("Picked up (tilt %.2f, lift %.2f)\n", mv, lift);
        }
        stillSince2 = now;
      }
      // Orientation (from the slow gravity, so knocks and shakes don't count)
      float gDown = IMU_DOWN_AXIS ? gy : gx, gSide = IMU_DOWN_AXIS ? gx : gy;
      int8_t sideNow = fabsf(gz) < 0.5f && fabsf(gSide) > 0.8f ? (gSide > 0 ? 1 : -1) : 0;
      bool levelNow = fabsf(gz) < 0.5f && fabsf(gDown) > 0.8f;
      if (sideNow != sideSeen) { sideSeen = sideNow; sideSince = now; }
      if (sideNow && sideNow != side && now - sideSince > 1000) { side = sideNow; sideDir = side; gestureEv |= GE_SIDE; Serial.printf("On its side (%d): tall clock\n", side); }
      if (side && levelNow && now - levelSince > 1000) { side = 0; gestureEv |= GE_LEVEL; Serial.println("Level again"); }
      if (!levelNow) levelSince = now;
      float az = fabsf(gz);
      bool upright = az < 0.5f, flat = az > 0.85f;
      if (!upright) uprightSince = now;
      if (!flat) flatSince = now;
      if (upright && now - uprightSince > 1000) seenUpright = true;
      if (!asleep && seenUpright && flat && now - flatSince > 1500) { asleep = true; turnedAt = now; gestureEv |= GE_DOWN; Serial.println("Laid down: screen off"); }
      if (asleep && upright && now - uprightSince > 500) { asleep = false; turnedAt = now; gestureEv |= GE_UP; Serial.println("Stood up: screen on"); }
    }
    vTaskDelay(1);                                    // ~1 ms (1 kHz tick)
  }
}

// Runs on the main loop (from pollButton): turns the IMU task's gestures into actions.
void gestureService() {
  timerService();                                    // timer.ino
  uint8_t e = __atomic_exchange_n(&gestureEv, 0, __ATOMIC_SEQ_CST);
  if (!e && !tapEv) return;
  if (e & GE_DOWN) { motionAsleep = true; buttonAction = BTN_NEXT; applyBrightness(); }
  if (e & GE_UP) { motionAsleep = false; applyBrightness(); }
  if (e & GE_SIDE) { motionSideways = sideDir; helloUntil = 0; buttonAction = BTN_NEXT; }
  if (e & GE_LEVEL) { motionSideways = 0; buttonAction = BTN_NEXT; }
  uint8_t t = __atomic_exchange_n(&tapEv, 0, __ATOMIC_SEQ_CST);
  if (kTimerRinging && (t || (e & (GE_DOWN | GE_UP)))) { timerClear(); tapsAt = 0; buttonAction = BTN_NEXT; return; }   // any tap stops the alarm, on every screen; so does laying it down or picking it up from the table
  if (motionAsleep || portalActive || tuneUntil) return;
  if ((e & GE_PICKUP) && !noBuddy && !motionSideways && !timerOn()) { helloUntil = millis() + 4000; if (!helloUntil) helloUntil = 1; buttonAction = BTN_NEXT; }
  if (!t) return;
  uint8_t face = t & 7, n = t >> 4;
  bool unsure = t & TAP_UNSURE;
  static uint8_t lastSide = 0; static uint32_t lastSideAt = 0;   // the last side tap on the timer
  Serial.printf("Tap x%u on %s%s\n", n, unsure ? "(unsure) " : "", face == FACE_TOP ? "top" : face == FACE_LEFT ? "left" : face == FACE_RIGHT ? "right" : "front");
  if (helloUntil) { helloUntil = 1; buttonAction = BTN_NEXT; return; }   // any tap stops it
  // Double tap first (Hog, 2026-12-24: single taps went off by accident): a bump is one knock, so one knock does nothing.
  // A double tap opens 10 seconds in which every tap on the sides counts; each one starts the 10 seconds again.
  //   right / left: next / previous (weather: its screens); timer: a minute more / less
  //   front: weather now; timer: pause / resume
  //   top: start a 5-minute timer; the show over a running timer: the timer; timer: cancel. Three = sound on / off
  const uint32_t now = millis();
  const bool side = face == FACE_LEFT || face == FACE_RIGHT, awake = tapsAwake() && !filmSound();
  if (n == 1 && !(side && awake)) return;
  if (face == FACE_TOP && n == 3) {
    soundMuted = !soundMuted; prefs.putBool("mute", soundMuted);
    sndSay(soundMuted ? SAY_SOUND_OFF : SAY_SOUND_ON);
    return;
  }
  if (kTimerEnd && !timerBig()) {                    // the show plays on while the timer runs: taps are the show's, the top calls the timer up
    if (face == FACE_TOP && n == 2) { timerShow(); tapsOpen(); sndAck(9); buttonAction = BTN_NEXT; return; }
  } else if (kTimerEnd) {                            // kitchen timer on the screen
    if (side) {
      // Taps in a row on the timer go the same way: an unsure side tap within 2.5 s of the last one repeats its side.
      if (unsure && lastSide && face != lastSide && now - lastSideAt < 2500) { Serial.println("  same side as the last tap"); face = lastSide; }
      lastSide = face; lastSideAt = now;
      const int m = awake ? n : n - 1;               // the double tap that opens it is one minute; after that every tap is (Hog)
      timerAdd(face == FACE_RIGHT ? m : -m); sayMinutesLeft(timerLeft());
      tapsOpen();
    } else if (n != 2 && !(n == 3 && face == FACE_FRONT)) {}
    else if (face == FACE_TOP) { timerClear(); tapsAt = 0; sndSay(SAY_CANCELED); buttonAction = BTN_NEXT; }
    else { if (kTimerPaused) { timerResume(); sndSay(SAY_RESUMED); } else { timerPause(); sndSay(SAY_PAUSED); } tapsOpen(); }
    return;
  }
  if (n > (face == FACE_FRONT ? 3 : 2)) return;                                 // rattling
  tapsOpen();
  if (face == FACE_TOP) { timerStart(5 * 60000UL); sndSay(SAY_TIMER_SET); buttonAction = BTN_NEXT; return; }
  if (face == FACE_FRONT) {                          // weather now (Hog: people love the weather)
    bool any = false; for (const ShowItem &w : playlist) any |= w.type == 'w';
    if (any) { weatherPeek = true; sndSay(SAY_WEATHER); buttonAction = BTN_NEXT; } else sndSay(SAY_NO_WEATHER);
    return;
  }
  if (motionSideways) return;                        // tall clock: left / right do nothing yet
  sndAck(face == FACE_RIGHT ? 9 : 10);
  if (inWeather) wxNav = face == FACE_RIGHT ? 1 : -1;   // weather: step its screens (Hog)
  else if (face == FACE_LEFT) goBack = true;
  buttonAction = BTN_NEXT;
}

void sensorsBegin() {
  pinMode(PIN_AMP, OUTPUT); digitalWrite(PIN_AMP, LOW);
  soundMuted = prefs.getBool("mute", false);       // settingsLoad() opened prefs already
  Wire.begin(PIN_SDA, PIN_SCL, 400000);
  imuOk = imuInit();
  Serial.printf("IMU QMI8658: %s\n", imuOk ? (imuAddr == 0x6B ? "ok at 0x6B" : "ok at 0x6A") : "not found");
  i2s.setPins(PIN_BCLK, PIN_LRC, PIN_DOUT, -1, PIN_MCLK);
  bool codec = es8311Init();
  soundOk = codec && i2s.begin(I2S_MODE_STD, SND_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  Serial.printf("Sound ES8311: %s\n", soundOk ? "ok" : (codec ? "I2S failed" : "codec not found"));
  if (soundOk) xTaskCreate(soundTask, "snd", 4096, nullptr, 1, nullptr);
  if (imuOk) xTaskCreate(imuTask, "imu", 4096, nullptr, 2, nullptr);
}

// Read by the web handlers (web.ino).
void sensorsJson(char *b, size_t n) {
  snprintf(b, n, "{\"imu\":%s,\"imuAddr\":%u,\"ax\":%.2f,\"ay\":%.2f,\"az\":%.2f,\"shakes\":%u,\"shakeAgoMs\":%u,\"shakeG\":%.1f,\"sound\":%s,\"chimeOnShake\":%s,"
           "\"sndJolt\":%.2f,\"sndLevel\":%.2f,\"ducks\":%u,\"muted\":%s,\"asleep\":%s,\"tapG\":%.2f,\"topG\":%.2f,\"knocks\":%u,\"knockG\":%.2f,\"taps\":%u,\"doubleTaps\":%u,\"faces\":\"%s\",\"raw\":\"%s\",\"faceR\":%.0f,\"timerLeft\":%u,\"timer\":\"%s\",\"sideways\":%d}",
           imuOk ? "true" : "false", imuAddr, imuAx, imuAy, imuAz, (unsigned)sensorShakeCount,
           sensorShakeCount ? (unsigned)(millis() - sensorShakeMs) : 0u, sensorShakeG, soundOk ? "true" : "false", chimeOnShake ? "true" : "false", sndJoltNow, (float)sndLevel, (unsigned)duckN,
           soundMuted ? "true" : "false", motionAsleep ? "true" : "false", tapG, topG, (unsigned)knockN, knockLastG, (unsigned)tapN, (unsigned)doubleN, faceLog, rawLog, faceR,
           (unsigned)(timerLeft() / 1000), kTimerRinging ? "ringing" : kTimerPaused ? "paused" : kTimerEnd ? "running" : "off", (int)motionSideways);
}
void sensorsSetChime(bool on) { chimeOnShake = on; }
void sensorsSetTap(float g) { if (g >= 0.1f && g <= 3.0f) tapG = g; }
void sensorsSetTop(float g) { if (g >= 0.1f && g <= 3.0f) topG = g; }
void sensorsFlip() { faceR = -faceR; }
#else
// No speaker or motion sensor: nothing to start, every sound is silent, the snow globe never shakes.
bool imuOk = false, soundOk = false;
volatile float imuAgit = 0;
void sensorsBegin() {}
void gestureService() {}
void soundPlayPcm(const int16_t *, uint32_t) {}
void soundStopPcm() {}
void soundChime() {}
void soundTinkle() {}
void soundNudge() {}
void soundAlarm() {}
bool soundStreamOpen(uint32_t) { return false; }
uint32_t soundStreamRoom() { return 0; }
void soundStreamWrite(const int16_t *, uint32_t) {}
void soundStreamPlay() {}
uint32_t soundStreamClose() { return 0; }
#endif
