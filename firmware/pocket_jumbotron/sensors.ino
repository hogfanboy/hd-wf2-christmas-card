// HAS_SENSORS boards (Waveshare): sound (ES8311 codec over I2S, amp enable GPIO 11) and motion (QMI8658 IMU), both on I2C 47/48.
// Chips and addresses from Waveshare's board page and a working ESPHome config: IMU QMI8658 @0x6B (0x6A on some
// builds), codec ES8311 @0x18, mic ADC ES7210 @0x40 (unused), RTC PCF85063 (unused). Other boards get the do-nothing stand-ins at the end.
// Test API: POST /api/sound-test (chime), GET /api/sensors (accel, shake count), POST /api/sensors?chime=1|0
// (chime on every shake, not saved). A shake is also a firmware event: sensorShakeCount / sensorShakeMs, for a
// later snow-globe screen to read. Not hooked into the show yet.
#if HAS_SENSORS
#include <Wire.h>
#include <ESP_I2S.h>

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
static volatile uint8_t sndReq = 0;              // 1 = chime, 2 = beep, set by anyone, played by the sound task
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

static void soundTask(void *) {
  for (;;) {
    uint8_t r = sndReq;
    if (!r) { vTaskDelay(20); continue; }
    sndReq = 0;
    digitalWrite(PIN_AMP, HIGH); delay(30);
    if (r == 4) { sndNote(2093.0f, 90, 0.22f); sndNote(2637.0f, 90, 0.22f); sndNote(3136.0f, 90, 0.22f); sndNote(4186.0f, 260, 0.2f); }   // soft music-box tinkle (snow globe)
    else
    if (r == 3) {                                  // video sound, doubled to 48 kHz stereo (linear), in short chunks so Stop is quick
      const int16_t *d = pcmData; uint32_t n = pcmN;
      int16_t out[256 * 2];
      for (uint32_t i = 0; i < n && !pcmStop;) {
        int k = 0;
        for (; k < 128 && i < n; k++, i++) {
          int16_t a = d[i], b = (i + 1 < n) ? d[i + 1] : a, m = (int16_t)(((int)a + b) / 2);
          out[4 * k] = out[4 * k + 1] = a; out[4 * k + 2] = out[4 * k + 3] = m;
        }
        i2s.write((uint8_t *)out, k * 8);
      }
    } else if (r == 5) {                           // streamed video sound: same doubling, from the ring; silence while it is empty
      int16_t out[128 * 4];
      while (!pcmStop) {
        uint32_t have = pcmWr - pcmRd, k = have < 128 ? have : 128;
        if (!k) { memset(out, 0, sizeof(out)); i2s.write((uint8_t *)out, 128 * 8); pcmUnder++; continue; }
        for (uint32_t j = 0; j < k; j++) {
          uint32_t i = pcmRd + j;
          int16_t a = pcmRing[i % pcmRingN], b = j + 1 < k ? pcmRing[(i + 1) % pcmRingN] : a, m = (int16_t)(((int)a + b) / 2);
          out[4 * j] = out[4 * j + 1] = a; out[4 * j + 2] = out[4 * j + 3] = m;
        }
        __sync_synchronize();
        pcmRd += k;
        i2s.write((uint8_t *)out, k * 8);
      }
    } else if (r == 1) { sndNote(1318.5f, 160, 0.5f); sndNote(1760.0f, 160, 0.5f); sndNote(2093.0f, 320, 0.5f); }   // E6 A6 C7
    else sndNote(880.0f, 250, 0.5f);
    int16_t z[128 * 2] = {0}; i2s.write((uint8_t *)z, sizeof(z));   // a little silence before the amp goes off
    delay(20);
    digitalWrite(PIN_AMP, LOW);
    pcmBusy = false;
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

// QMI8658: WHO_AM_I (reg 0) = 0x05. Accelerometer only, +-4 g (8192 LSB/g), 125 Hz.
static bool imuInit() {
  for (uint8_t a : {(uint8_t)0x6B, (uint8_t)0x6A}) {
    if (i2cRead(a, 0x00) != 0x05) continue;
    imuAddr = a;
    i2cWrite(a, 0x60, 0xB0); delay(15);          // soft reset
    i2cWrite(a, 0x02, 0x40);                     // auto-increment registers
    i2cWrite(a, 0x03, 0x16);                     // accel +-4 g, 125 Hz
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

// 50 Hz. A shake = the total acceleration jumps more than 0.7 g away from 1 g, at most twice a second.
static void imuTask(void *) {
  for (;;) {
    float x, y, z;
    if (imuRead(x, y, z)) {
      imuAx = x; imuAy = y; imuAz = z;
      float d = sqrtf(x * x + y * y + z * z) - 1.0f, a = fabsf(d);
      imuAgit = std::max(a, imuAgit * 0.92f);
      uint32_t now = millis();
      if (a > 0.7f && now - sensorShakeMs > 500) {
        sensorShakeMs = now; sensorShakeG = a; sensorShakeCount++;
        Serial.printf("Shake %u (%.1f g)\n", (unsigned)sensorShakeCount, a);
        if (chimeOnShake) soundBeep();
      }
    }
    vTaskDelay(20 / portTICK_PERIOD_MS);
  }
}

void sensorsBegin() {
  pinMode(PIN_AMP, OUTPUT); digitalWrite(PIN_AMP, LOW);
  Wire.begin(PIN_SDA, PIN_SCL, 400000);
  imuOk = imuInit();
  Serial.printf("IMU QMI8658: %s\n", imuOk ? (imuAddr == 0x6B ? "ok at 0x6B" : "ok at 0x6A") : "not found");
  i2s.setPins(PIN_BCLK, PIN_LRC, PIN_DOUT, -1, PIN_MCLK);
  bool codec = es8311Init();
  soundOk = codec && i2s.begin(I2S_MODE_STD, SND_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  Serial.printf("Sound ES8311: %s\n", soundOk ? "ok" : (codec ? "I2S failed" : "codec not found"));
  if (soundOk) xTaskCreate(soundTask, "snd", 4096, nullptr, 1, nullptr);
  if (imuOk) xTaskCreate(imuTask, "imu", 4096, nullptr, 1, nullptr);
}

// Read by the web handlers (web.ino).
void sensorsJson(char *b, size_t n) {
  snprintf(b, n, "{\"imu\":%s,\"imuAddr\":%u,\"ax\":%.2f,\"ay\":%.2f,\"az\":%.2f,\"shakes\":%u,\"shakeAgoMs\":%u,\"shakeG\":%.1f,\"sound\":%s,\"chimeOnShake\":%s}",
           imuOk ? "true" : "false", imuAddr, imuAx, imuAy, imuAz, (unsigned)sensorShakeCount,
           sensorShakeCount ? (unsigned)(millis() - sensorShakeMs) : 0u, sensorShakeG, soundOk ? "true" : "false", chimeOnShake ? "true" : "false");
}
void sensorsSetChime(bool on) { chimeOnShake = on; }
#else
// No speaker or motion sensor: nothing to start, every sound is silent, the snow globe never shakes.
bool imuOk = false, soundOk = false;
volatile float imuAgit = 0;
void sensorsBegin() {}
void soundPlayPcm(const int16_t *, uint32_t) {}
void soundStopPcm() {}
void soundChime() {}
void soundTinkle() {}
bool soundStreamOpen(uint32_t) { return false; }
uint32_t soundStreamRoom() { return 0; }
void soundStreamWrite(const int16_t *, uint32_t) {}
void soundStreamPlay() {}
uint32_t soundStreamClose() { return 0; }
#endif
