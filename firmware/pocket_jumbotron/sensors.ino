// HAS_SENSORS boards (Waveshare): sound (ES8311 codec over I2S, amp enable GPIO 11) and motion (QMI8658 IMU), both on I2C 47/48.
// Chips and addresses from Waveshare's board page and a working ESPHome config: IMU QMI8658 @0x6B (0x6A on some
// builds), codec ES8311 @0x18, mic ADC ES7210 @0x40 (HAS_VOICE: voice.ino reads it), RTC PCF85063 (unused). Other boards get the do-nothing stand-ins at the end.
// Test API: POST /api/sound-test (chime), GET /api/sensors (accel, shake count), POST /api/sensors?chime=1|0
// (chime on every shake, not saved), POST /api/sensors?tap=0.15 (knock threshold in g, not saved; for tuning).
// A shake is also a firmware event: sensorShakeCount / sensorShakeMs (the snow globe reads imuAgit).
// Motion controls (gestureService has the tap matrix): taps by face, right = next, left = previous, top = mute,
// double on top = kitchen timer, front = weather now, double on front = hold this item. Laid flat = screen off, standing
// up = on (only after it stood up once, so a loose board on a desk never sleeps). On its side = tall clock. Picked up = hi.
#if HAS_SENSORS
#include <Wire.h>
#include <ESP_I2S.h>
#include "voice_clips.h"                // spoken prompts (tools/make-voice.py)

static const int PIN_SDA = 47, PIN_SCL = 48;
static const int PIN_BCLK = 43, PIN_LRC = 38, PIN_DOUT = 21, PIN_DIN = 39, PIN_MCLK = 12, PIN_AMP = 11;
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
  i2cWrite(A, 0x32, 0xA0);                       // DAC volume (0xBF = 0 dB): a bit under, the speaker is small
  return true;
}

#if HAS_VOICE
// ES7210 mic ADC @0x40: two mics on MIC1 / MIC2, I2S slave on our clocks (same bus as the ES8311: 48 kHz, MCLK
// 12.288 MHz), 16-bit, mic 1 on the left slot, mic 2 on the right, out on GPIO 39. Register sequence = Espressif's
// esp_codec_dev es7210 driver (open + start, slave mode, MIC1|MIC2, as Waveshare's own BSP for this board uses it);
// its clock row for 12.288 MHz / 48 kHz (adc_div 1, dll, doubler, osr 0x20, lrck 0x0100) is the same as for 16 kHz.
static bool es7210Init() {
  const uint8_t A = 0x40, GAIN = 10;               // 30 dB (3 dB steps)
  if (i2cRead(A, 0x00) < 0) return false;
  auto upd = [&](uint8_t reg, uint8_t mask, uint8_t val) {
    int v = i2cRead(A, reg); return v >= 0 && i2cWrite(A, reg, (uint8_t)((v & ~mask) | (val & mask))); };
  auto micSelect = [&]() {
    bool ok = true;
    for (uint8_t i = 0; i < 4; i++) ok &= upd(0x43 + i, 0x10, 0x00);
    ok &= i2cWrite(A, 0x4B, 0xFF); ok &= i2cWrite(A, 0x4C, 0xFF);
    for (uint8_t i = 0; i < 2; i++) {               // MIC1, MIC2
      ok &= upd(0x01, 0x0B, 0x00); ok &= i2cWrite(A, 0x4B, 0x00);
      ok &= upd(0x43 + i, 0x10, 0x10); ok &= upd(0x43 + i, 0x0F, GAIN);
    }
    ok &= i2cWrite(A, 0x12, 0x00);                  // no TDM
    return ok;
  };
  bool ok = true;
  ok &= i2cWrite(A, 0x00, 0xFF); ok &= i2cWrite(A, 0x00, 0x41);   // reset
  ok &= i2cWrite(A, 0x01, 0x3F);                  // clocks off while setting up
  ok &= i2cWrite(A, 0x09, 0x30); ok &= i2cWrite(A, 0x0A, 0x30);   // state / power-on cycles
  ok &= i2cWrite(A, 0x23, 0x2A); ok &= i2cWrite(A, 0x22, 0x0A);   // high-pass filters
  ok &= i2cWrite(A, 0x20, 0x0A); ok &= i2cWrite(A, 0x21, 0x2A);
  ok &= upd(0x08, 0x01, 0x00);                    // slave
  ok &= i2cWrite(A, 0x40, 0x43);                  // analog: VDDA 3.3 V
  ok &= i2cWrite(A, 0x41, 0x70); ok &= i2cWrite(A, 0x42, 0x70);   // mic bias 2.87 V
  ok &= i2cWrite(A, 0x07, 0x20);                  // oversampling
  ok &= i2cWrite(A, 0x02, 0xC1);                  // adc_div 1, doubler, dll
  ok &= i2cWrite(A, 0x04, 0x01); ok &= i2cWrite(A, 0x05, 0x00);   // LRCK divider 256
  ok &= micSelect();
  ok &= upd(0x11, 0xE3, 0x60);                    // 16-bit, normal I2S
  int clk = i2cRead(A, 0x01);                     // start: clocks as the mic select left them
  ok &= clk >= 0 && i2cWrite(A, 0x01, (uint8_t)clk);
  ok &= i2cWrite(A, 0x06, 0x00);                  // power up
  ok &= i2cWrite(A, 0x40, 0x43);
  for (uint8_t i = 0; i < 4; i++) ok &= i2cWrite(A, 0x47 + i, 0x08);
  ok &= micSelect();
  ok &= i2cWrite(A, 0x40, 0x43);
  ok &= i2cWrite(A, 0x00, 0x71); ok &= i2cWrite(A, 0x00, 0x41);   // release reset
  return ok;
}
#endif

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
    i2s.write((uint8_t *)buf, k * 4);
  }
}

// One spoken prompt (voice_clips.h): mu-law 16 kHz, expanded and tripled to 48 kHz stereo (linear). A prompt always
// finishes (Hog: cut-off words were hard to follow); quick taps don't queue a string of words because sndReq holds only
// the newest request, so after "3 minutes" comes straight to the latest count. Only a video's sound cuts it short, with
// a 10 ms fade (no click).
static int16_t ulaw(uint8_t u) { u = ~u; int t = (((u & 0x0F) << 3) + 0x84) << ((u & 0x70) >> 4); return (u & 0x80) ? 0x84 - t : t - 0x84; }
static void sndClip(uint8_t c) {
  if (c >= SAY_COUNT) return;
  const uint8_t *d = voiceData + voiceClipAt[c][0]; uint32_t n = voiceClipAt[c][1];
  int16_t out[128 * 6];
  int prev = ulaw(d[0]) * 15 / 16;                 // near full scale (Hog: 9/16 was too quiet)
  uint32_t i = 0;
  for (; i < n && sndReq != 3 && sndReq != 5;) {
    int k = 0;
    for (; k < 128 && i < n; k++, i++) {
      int cur = ulaw(d[i]) * 15 / 16;
      for (int j = 0; j < 3; j++) { int16_t v = (int16_t)(prev + (cur - prev) * (j + 1) / 3); out[6 * k + 2 * j] = out[6 * k + 2 * j + 1] = v; }
      prev = cur;
    }
    i2s.write((uint8_t *)out, k * 12);
  }
  if (i < n) {                                     // cut short by a video: fade out over 10 ms
    const int F = SND_RATE / 100;
    for (int m = 0; m < F;) {
      int k = 0;
      for (; k < 128 * 3 && m < F; k++, m++) out[2 * k] = out[2 * k + 1] = (int16_t)(prev * (F - m) / F);
      i2s.write((uint8_t *)out, k * 4);
    }
  }
}

// A spoken prompt during a video (Hog: a top double tap while a video played started the timer silently): the sound
// task mixes it into the video's sound, which drops to a third while the words play. Muted video stays silent.
static volatile int8_t mixReq = -1;               // SAY_* waiting to be mixed in
static const uint8_t *mixD = nullptr;
static uint32_t mixN = 0, mixPos = 0;             // clip length and position in 48 kHz samples (each 16 kHz sample x3)
static uint8_t mixClip = 0;
static void mixStart() {
  int8_t c = mixReq;
  if (c >= 0) { mixReq = -1; mixClip = c; mixD = voiceData + voiceClipAt[c][0]; mixN = voiceClipAt[c][1] * 3; mixPos = 0; }   // newest wins
}
static inline int16_t mixOne(int16_t v) {
  if (soundMuted) v = 0;
  if (!mixN) return v;
  int o = v / 3 + ulaw(mixD[mixPos / 3]) * 15 / 16;
  if (++mixPos >= mixN) mixN = 0;
  return (int16_t)(o > 32767 ? 32767 : o < -32768 ? -32768 : o);
}

// The video stopped before its prompt was said (the tap itself usually ends the video, e.g. starting the timer): say
// it on its own right after.
static void mixLeftover() {
  int8_t c = mixReq; if (c < 0 && mixN) c = mixClip;
  mixReq = -1; mixN = 0;
  if (c >= 0 && !sndReq) sndReq = 0x80 + c;
}

static void soundTask(void *) {
  bool ampWarm = false;                            // the amp is still on from the sound just before
  for (;;) {
    if (!sndReq && !pcmBusy && mixReq >= 0) { sndReq = 0x80 + mixReq; mixReq = -1; }   // asked for just as a video ended
    uint8_t r = sndReq;
    if (!r) { if (ampWarm) { ampWarm = false; digitalWrite(PIN_AMP, LOW); } vTaskDelay(20); continue; }
    sndReq = 0;
    // Tap feedback (ticks, mute blips, spoken prompts) and the timer alarm ignore mute (Hog): mute is for content sound.
    bool always = r >= 6;
    if (soundMuted && r != 3 && r != 5 && !always) continue;   // muted: chimes are skipped, video sound plays silently
    bool ampOn = always || !soundMuted;
    if (ampOn && !ampWarm) {                       // amp waking up: 120 ms of silence first so the first word isn't lost
      digitalWrite(PIN_AMP, HIGH); delay(30);
      int16_t z[128 * 2] = {0}; for (int i = 0; i < 23; i++) i2s.write((uint8_t *)z, sizeof(z));
    } else if (!ampOn) digitalWrite(PIN_AMP, LOW);
    ampWarm = false;
    auto ampFollow = [&ampOn]() {                  // tap during a video: mute / unmute, or a prompt to speak
      mixStart();
      bool want = !soundMuted || mixN;
      if (want != ampOn) { ampOn = want; digitalWrite(PIN_AMP, ampOn ? HIGH : LOW); }
    };
    if (r >= 0x80) sndClip(r - 0x80);                                              // spoken prompt
    else if (r == 13) { sndNote(1318.5f, 110, 0.45f); sndNote(1760.0f, 110, 0.45f); sndNote(2093.0f, 180, 0.45f); }   // voice: "Hi ESP" heard, say a command
    else if (r == 6) { sndNote(1318.5f, 90, 0.4f); sndNote(880.0f, 160, 0.4f); }     // muted: falling blip
    else if (r == 7) { sndNote(880.0f, 90, 0.4f); sndNote(1318.5f, 160, 0.4f); }     // unmuted: rising blip
    else if (r == 9) sndNote(2637.0f, 40, 0.35f);                                   // tap ack: forward / more
    else if (r == 10) sndNote(1760.0f, 40, 0.35f);                                  // tap ack: back / less
    else if (r == 8) {                                                              // timer alarm (even when muted)
      if (alarmVoice) { alarmVoice = false; sndClip(SAY_TIMES_UP); for (int i = 0; i < 2; i++) { sndNote(2093.0f, 120, 0.5f); sndNote(1568.0f, 120, 0.5f); } }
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
        i2s.write((uint8_t *)out, k * 8);
      }
      mixLeftover();
    } else if (r == 5) {                           // streamed video sound: same doubling, from the ring; silence while it is empty
      int16_t out[128 * 4];
      while (!pcmStop) {
        ampFollow();
        uint32_t have = pcmWr - pcmRd, k = have < 128 ? have : 128;
        if (!k) { for (int j = 0; j < 128 * 2; j++) out[2 * j] = out[2 * j + 1] = mixOne(0); i2s.write((uint8_t *)out, 128 * 8); pcmUnder++; continue; }
        for (uint32_t j = 0; j < k; j++) {
          uint32_t i = pcmRd + j;
          int16_t a = pcmRing[i % pcmRingN], b = j + 1 < k ? pcmRing[(i + 1) % pcmRingN] : a, m = (int16_t)(((int)a + b) / 2);
          out[4 * j] = out[4 * j + 1] = mixOne(a); out[4 * j + 2] = out[4 * j + 3] = mixOne(m);
        }
        __sync_synchronize();
        pcmRd += k;
        i2s.write((uint8_t *)out, k * 8);
      }
      mixLeftover();
    } else if (r == 1) { sndNote(1318.5f, 160, 0.5f); sndNote(1760.0f, 160, 0.5f); sndNote(2093.0f, 320, 0.5f); }   // E6 A6 C7
    else sndNote(880.0f, 250, 0.5f);
    int16_t z[128 * 2] = {0}; i2s.write((uint8_t *)z, sizeof(z));   // a little silence before the amp goes off
    delay(20);
    pcmBusy = false;
    if (sndReq && ampOn) ampWarm = true;           // another sound is waiting: keep the amp on (no lost start)
    else digitalWrite(PIN_AMP, LOW);
  }
}

// Video sound (the player calls these). The buffer must stay valid until soundStopPcm() returns.
void soundStopPcm() { pcmStop = true; uint32_t t = millis(); while (pcmBusy && millis() - t < 400) delay(2); }
void soundPlayPcm(const int16_t *d, uint32_t n) {
  if (!soundOk || !d || !n) return;
  soundStopPcm();
  pcmData = d; pcmN = n; pcmStop = false; pcmBusy = true; sndReq = 3;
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
void soundStreamPlay() { if (pcmRing) { pcmStop = false; pcmBusy = true; sndReq = 5; } }
uint32_t soundStreamClose() { soundStopPcm(); uint32_t u = pcmUnder; free(pcmRing); pcmRing = nullptr; pcmRingN = 0; return u; }
void soundChime() { if (soundOk) sndReq = 1; }
void soundBeep() { if (soundOk) sndReq = 2; }
void soundTinkle() { if (soundOk) sndReq = 4; }       // the snow globe's shake sound
// Kitchen timer: rings every 2 s even when muted; says "Time's up!" on the first two rings and then every 5th.
void soundAlarm() {
  static uint32_t lastMs = 0, ring = 0;
  if (!soundOk || pcmBusy) return;
  uint32_t now = millis(); if (now - lastMs > 5000) ring = 0; lastMs = now;
  alarmVoice = ring < 2 || ring % 5 == 0; ring++;
  sndReq = 8;
}
void soundVoiceChime() { if (soundOk && !pcmBusy) sndReq = 13; }   // voice.ino: heard "Hi ESP" (Hog: prompts ignore mute)
static void sndAck(uint8_t r) { if (soundOk && !pcmBusy) sndReq = r; }   // tap acknowledgement (silent during a video)
static void sndSay(uint8_t c) { if (soundOk && pcmBusy) mixReq = c; else sndAck(0x80 + c); }   // spoken prompt (voice_clips.h); over a video: mixed in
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
// Knocks less than 0.45 s apart group: 1 = tap, 2 = double tap, more = ignored (a shake). The group's face is the first knock's. A group is ignored if the
// board was moving (slow gravity g* changed > 0.15 g within 0.5 s: picked up, set down), just turned, or asleep.
// Orientation from g*: flat = |z| > 0.85 g, upright = |z| < 0.5 g.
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
      bool moving = mv > 0.15f || now - turnedAt < 1500 || asleep;
      // Knocks
      if (!armed && now - lastKnock >= 100) armed = true;
      // Sides and front are stiffer (the panel stands on its base): they need 0.6 x tapG. The top needs the full tapG,
      // because a knock on the table also arrives as a top tap (a glass set down: 0.22 g).
      if (armed && j > tapG * 0.6f && j > envPrev * 1.6f) {
        armed = false; lastKnock = now; peak = j; knockN++;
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
        if (!knocks) moved = false;
        if (knocks < 99) knocks++;
        }
      } else if (!armed && now - lastKnock < 60) { peak = std::max(peak, j); if (knocks == 1) peak1 = peak; }
      if (knocks) moved |= moving;
      if (knocks && now - lastKnock > 450 && armed) {
        knockLastG = peak;
        // The top needs the full tapG (its first knock's peak), because a knock on the table also arrives as a top
        // tap (a glass set down: 0.22 g); sides and front only 0.6 x tapG.
        if (groupFace == 'T' && peak1 <= tapG) moved = true;
        Serial.printf("Knocks: %d (last %.2f g)%s\n", knocks, peak, moved ? " ignored: moving" : "");
        uint8_t fi = groupFace == 'T' ? FACE_TOP : groupFace == 'L' ? FACE_LEFT : groupFace == 'R' ? FACE_RIGHT : FACE_FRONT;
        uint8_t us = groupUnsure ? TAP_UNSURE : 0;
        if (!moved && knocks == 1) { tapEv = 0x10 | us | fi; tapN++; }
        else if (!moved && knocks == 2) { tapEv = 0x20 | us | fi; doubleN++; }
        knocks = 0;
      }
      // Picked up: it was still for 10 s, then it tilts or is lifted (the jolt averaged over ~0.1 s, so a tap's short
      // spike doesn't count). At most every 30 s.
      lift += 0.01f * (a - lift);
      if (mv > 0.05f || lift > 0.03f) {
        if ((mv > 0.15f || lift > 0.08f) && now - stillSince2 > 10000 && now - helloAt > 30000 && !asleep) {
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
  uint8_t e = __atomic_exchange_n(&gestureEv, 0, __ATOMIC_SEQ_CST);
  if (!e && !tapEv) return;
  if (e & GE_DOWN) { motionAsleep = true; buttonAction = BTN_NEXT; applyBrightness(); }
  if (e & GE_UP) { motionAsleep = false; applyBrightness(); }
  if (e & GE_SIDE) { motionSideways = sideDir; helloUntil = 0; buttonAction = BTN_NEXT; }
  if (e & GE_LEVEL) { motionSideways = 0; buttonAction = BTN_NEXT; }
  if (motionAsleep || portalActive || tuneUntil) return;
  if ((e & GE_PICKUP) && !motionSideways && !kTimerEnd && !kTimerRinging) { helloUntil = millis() + 4000; if (!helloUntil) helloUntil = 1; buttonAction = BTN_NEXT; }
  uint8_t t = __atomic_exchange_n(&tapEv, 0, __ATOMIC_SEQ_CST);
  if (!t) return;
  uint8_t face = t & 7, n = t >> 4;
  bool unsure = t & TAP_UNSURE;
  static uint8_t lastSide = 0; static uint32_t lastSideAt = 0;   // the last side tap on the timer
  Serial.printf("Tap x%u on %s%s\n", n, unsure ? "(unsure) " : "", face == FACE_TOP ? "top" : face == FACE_LEFT ? "left" : face == FACE_RIGHT ? "right" : "front");
  // The tap matrix (Hog, 2026-12-11): right = forward / more, left = back / less, top = sound, front = hold this one.
  if (kTimerRinging || helloUntil) { kTimerRinging = false; if (helloUntil) helloUntil = 1; buttonAction = BTN_NEXT; return; }   // any tap stops these
  if (face == FACE_TOP && n == 1) {
    soundMuted = !soundMuted; prefs.putBool("mute", soundMuted);
    sndSay(soundMuted ? SAY_SOUND_OFF : SAY_SOUND_ON);
    return;
  }
  uint32_t now = millis();
  if (kTimerEnd) {                                   // kitchen timer running
    // Double tap on top or front: cancel. Sides: every tap is a minute, so two quick taps = 2 minutes (Hog).
    if (face == FACE_LEFT || face == FACE_RIGHT) {
      // Taps in a row on the timer go the same way: an unsure side tap within 2.5 s of the last one repeats its side.
      if (unsure && lastSide && face != lastSide && now - lastSideAt < 2500) { Serial.println("  same side as the last tap"); face = lastSide; }
      lastSide = face; lastSideAt = now;
    }
    if (n == 2 && (face == FACE_TOP || face == FACE_FRONT)) { kTimerEnd = 0; kTimerPaused = 0; sndSay(SAY_CANCELED); buttonAction = BTN_NEXT; }
    else if (face == FACE_TOP) {}                    // single on top: mute, above
    else if (face == FACE_RIGHT) { uint32_t add = 60000UL * n; if (kTimerPaused) kTimerPaused += add; else kTimerEnd += add; sayMinutesLeft(kTimerPaused ? kTimerPaused : kTimerEnd - now); }
    else if (face == FACE_LEFT) {
      for (uint8_t k = 0; k < n; k++) {
        uint32_t left = kTimerPaused ? kTimerPaused : kTimerEnd - now;
        if (left > 61000UL) { if (kTimerPaused) kTimerPaused -= 60000UL; else kTimerEnd -= 60000UL; }
      }
      sayMinutesLeft(kTimerPaused ? kTimerPaused : kTimerEnd - now);
    } else if (face == FACE_FRONT) {                 // pause / resume
      if (kTimerPaused) { kTimerEnd = now + kTimerPaused; kTimerPaused = 0; sndSay(SAY_RESUMED); }
      else { kTimerPaused = kTimerEnd - now; if (!kTimerPaused) kTimerPaused = 1; sndSay(SAY_PAUSED); }
    }
    if (!kTimerEnd && kTimerPaused) kTimerEnd = 1;
    return;
  }
  if (face == FACE_TOP) {                            // double: start a 5-minute timer
    kTimerEnd = now + 5 * 60000UL; if (!kTimerEnd) kTimerEnd = 1; kTimerPaused = 0;
    sndSay(SAY_TIMER_SET); buttonAction = BTN_NEXT; return;
  }
  if (face == FACE_FRONT && n == 2) { holdItem = !holdItem; sndSay(holdItem ? SAY_HOLDING : SAY_BACK_TO_SHOW); return; }   // double: hold this one
  if (face == FACE_FRONT) {                          // single: weather now (Hog: people love the weather)
    bool any = false; for (const ShowItem &w : playlist) any |= w.type == 'w';
    if (any) { weatherPeek = true; sndSay(SAY_WEATHER); buttonAction = BTN_NEXT; } else sndSay(SAY_NO_WEATHER);
    return;
  }
  if (motionSideways) return;                        // tall clock: left / right do nothing yet
  if (inWeather && (face == FACE_RIGHT || face == FACE_LEFT)) {   // weather: step its screens (Hog)
    wxNav = face == FACE_RIGHT ? 1 : -1; sndAck(face == FACE_RIGHT ? 9 : 10); buttonAction = BTN_NEXT; return;
  }
  if (face == FACE_RIGHT) { sndAck(9); buttonAction = BTN_NEXT; }
  if (face == FACE_LEFT) { sndAck(10); goBack = true; buttonAction = BTN_NEXT; }
}

void sensorsBegin() {
  pinMode(PIN_AMP, OUTPUT); digitalWrite(PIN_AMP, LOW);
  soundMuted = prefs.getBool("mute", false);       // settingsLoad() opened prefs already
  Wire.begin(PIN_SDA, PIN_SCL, 400000);
  imuOk = imuInit();
  Serial.printf("IMU QMI8658: %s\n", imuOk ? (imuAddr == 0x6B ? "ok at 0x6B" : "ok at 0x6A") : "not found");
  i2s.setPins(PIN_BCLK, PIN_LRC, PIN_DOUT, HAS_VOICE ? PIN_DIN : -1, PIN_MCLK);   // voice: mics in on the same bus
  bool codec = es8311Init();
  soundOk = codec && i2s.begin(I2S_MODE_STD, SND_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  Serial.printf("Sound ES8311: %s\n", soundOk ? "ok" : (codec ? "I2S failed" : "codec not found"));
#if HAS_VOICE
  if (soundOk) { micOk = es7210Init(); Serial.printf("Mics ES7210: %s\n", micOk ? "ok" : "not found"); }
#endif
  if (soundOk) xTaskCreate(soundTask, "snd", 4096, nullptr, 1, nullptr);
  if (imuOk) xTaskCreate(imuTask, "imu", 4096, nullptr, 2, nullptr);
}

// Read by the web handlers (web.ino).
void sensorsJson(char *b, size_t n) {
  snprintf(b, n, "{\"imu\":%s,\"imuAddr\":%u,\"ax\":%.2f,\"ay\":%.2f,\"az\":%.2f,\"shakes\":%u,\"shakeAgoMs\":%u,\"shakeG\":%.1f,\"sound\":%s,\"chimeOnShake\":%s,"
           "\"muted\":%s,\"asleep\":%s,\"tapG\":%.2f,\"knocks\":%u,\"knockG\":%.2f,\"taps\":%u,\"doubleTaps\":%u,\"faces\":\"%s\",\"raw\":\"%s\",\"hold\":%s,\"faceR\":%.0f,\"timerLeft\":%u,\"sideways\":%d}",
           imuOk ? "true" : "false", imuAddr, imuAx, imuAy, imuAz, (unsigned)sensorShakeCount,
           sensorShakeCount ? (unsigned)(millis() - sensorShakeMs) : 0u, sensorShakeG, soundOk ? "true" : "false", chimeOnShake ? "true" : "false",
           soundMuted ? "true" : "false", motionAsleep ? "true" : "false", tapG, (unsigned)knockN, knockLastG, (unsigned)tapN, (unsigned)doubleN, faceLog, rawLog, holdItem ? "true" : "false", faceR,
           kTimerEnd ? (unsigned)((kTimerEnd - millis()) / 1000) : 0u, (int)motionSideways);
}
void sensorsSetChime(bool on) { chimeOnShake = on; }
void sensorsSetTap(float g) { if (g >= 0.1f && g <= 3.0f) tapG = g; }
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
void soundAlarm() {}
bool soundStreamOpen(uint32_t) { return false; }
uint32_t soundStreamRoom() { return 0; }
void soundStreamWrite(const int16_t *, uint32_t) {}
void soundStreamPlay() {}
uint32_t soundStreamClose() { return 0; }
#endif
