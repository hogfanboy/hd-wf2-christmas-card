// Living window weather scene: the relight renderer (window.ino runs it on the card; tools/window-bake/winsim.cpp
// runs the same code on a PC). The lake scene is baked offline into /window.pjw (tools/window-bake): per pixel
// albedo, surface direction, distance, sky/water coverage, foliage, snow, lit windows and the water's mirror lookup;
// per 10 minutes of the day the physical sky (sun, moon, twilight) and exposure; sun shadows over the day; a tiling
// cloud texture. Each frame this lights it with the time of day and the weather: clouds and their shadows, haze,
// mist, wind ripples, rain rings and streaks, snow falling and settling, lit windows, smoke, stars and moon.
// Speed (WF2 has no time to spare): fast sin/exp/atan2/asin/sqrt below instead of the C library ones, distances
// from a table, the frame split in rows across both cores (window.ino runs the second half on core 0), and -O2.
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#pragma GCC push_options
#pragma GCC optimize("O2", "no-math-errno")

namespace win {
static const int W = 128, H = 64;

// ---- fast maths (errors ~1e-5 or better: no visible change against the C library) ----
static inline int ffloor(float x) { int i = (int)x; return i - (x < i); }
static inline float fexp(float x) {               // e^x
  if (x < -80) return 0;
  if (x > 80) x = 80;
  float y = x * 1.44269504f; int i = ffloor(y); float f = y - i;
  float p = 1 + f * (0.69314718f + f * (0.24022650f + f * (0.05550411f + f * (0.00961813f + f * 0.00133336f))));
  union { float f; int32_t i; } u; u.f = p; u.i += i << 23; return u.f;
}
static inline float fsin(float x) {               // sin(x), any x
  float t = x * 0.15915494f; t -= ffloor(t + 0.5f);              // turns, -0.5..0.5
  if (t > 0.25f) t = 0.5f - t; else if (t < -0.25f) t = -0.5f - t;
  float z = t * 6.28318531f, z2 = z * z;
  return z * (1 + z2 * (-0.16666667f + z2 * (0.00833333f + z2 * (-0.00019841f + z2 * 2.7557e-6f))));
}
static inline float frsqrt(float x) {             // 1/sqrt(x), x > 0
  union { float f; int32_t i; } u; u.f = x; u.i = 0x5f375a86 - (u.i >> 1);
  float y = u.f; y = y * (1.5f - 0.5f * x * y * y); y = y * (1.5f - 0.5f * x * y * y); return y * (1.5f - 0.5f * x * y * y);
}
static inline float fsqrt(float x) { return x > 0 ? x * frsqrt(x) : 0; }
static inline float fatan(float z) {              // |z| <= 1
  float z2 = z * z;
  return z * (0.99997726f + z2 * (-0.33262347f + z2 * (0.19354346f + z2 * (-0.11643287f + z2 * (0.05265332f + z2 * -0.01172120f)))));
}
static inline float fatan2(float y, float x) {
  float ax = fabsf(x), ay = fabsf(y);
  if (ax == 0 && ay == 0) return 0;
  float r = ay <= ax ? fatan(ay / ax) : 1.57079633f - fatan(ax / ay);
  if (x < 0) r = 3.14159265f - r;
  return y < 0 ? -r : r;
}
static inline float fasin(float x) {              // x in -1..1
  float a = fabsf(x); if (a > 1) a = 1;
  float p = -0.0012624911f; p = p * a + 0.0066700901f; p = p * a - 0.0170881256f; p = p * a + 0.0308918810f;
  p = p * a - 0.0501743046f; p = p * a + 0.0889789874f; p = p * a - 0.2145988016f; p = p * a + 1.5707963050f;
  float r = 1.57079633f - fsqrt(1 - a) * p;
  return x < 0 ? -r : r;
}
typedef bool (*ReadFn)(void *ctx, uint32_t off, void *dst, uint32_t n);

struct Sample {                    // one time of day (window_pack.py time_sample), values already exposed
  float sun[3], moon[3], expo, night, moonVis, sunc[3], disc[3], clsun[3], zen[3], hz[3], moonc[3];
};
struct Weather { float cloud, dark, rain, snow, fog, wind, mist, snowcover; };

struct Scene {
  ReadFn rd = nullptr; void *rctx = nullptr;
  uint16_t nT = 0, nLit = 0, cloudN = 0, tsz = 0; uint8_t GA = 0, GE = 0, nVill = 0;
  float azMax, elMax, skyMax, rise, set, s0, s1, smokeU, smokeV, texel;
  uint32_t offTime = 0, offLit = 0;
  uint8_t *rows[H] = {}; uint16_t rowLen[H] = {};
  uint8_t *cloud = nullptr;
  float vill[8][5];
  // per frame
  uint8_t *tbuf = nullptr;         // two time samples, raw
  int tA = -1, tB = -1;
  float *grid = nullptr;           // GE*GA*3 sky, interpolated
  Sample S;
  uint8_t *lit = nullptr; int litA = -1, litB = -1; float litF = 0; bool litOn = false;
  float sun[3], moon[3], amb[3], hz[3], att[256][3], expo, t, hh;
  Weather wx;
  uint16_t tone[1024];             // exposed linear (sqrt-indexed) -> 0..65535 display, per channel
  float inv[256];                  // display byte -> exposed linear (approximate inverse of tone)
  float dist[256];                 // distance code -> world distance
  // per frame, worked out in setFrame for the render stages
  float on1, on2, fl, dusk, rainDark, amp, tt, deep[3], ring[64][3]; int nRing; bool sunUp;
  uint8_t *wbuf = nullptr;         // pass 2 output (3 bytes per water pixel), so both cores read pass 1's picture
  uint16_t wrow[H + 1] = {};       // first water pixel of each row in wbuf
  uint32_t bytes = 0;              // RAM held
};

static inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float ss(float a, float b, float x) { float t = clampf((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
static inline uint32_t hsh(int32_t a, int32_t b, uint32_t s) {
  uint32_t h = (uint32_t)a * 0x8da6b343u ^ (uint32_t)b * 0xd8163841u ^ s * 0xcb1ab31fu;
  h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15; return h;
}
static inline float hsf(int32_t a, int32_t b, uint32_t s) { return (hsh(a, b, s) & 0xFFFFFF) / 16777216.0f; }

static const float CAMY = 3.2f, UNIT = 20.0f, CLOUD_Y = 75.0f;
static const float TANH = 0.62486935f;          // tan(32 deg): HFOV 64
static const float TANV = TANH * H / W;
static const float CP = 0.99965732f, SP = -0.02617695f;   // pitch -1.5 deg
static const float HFOV = 1.11701072f, VFOV = 0.60453f;   // 2*atan(TANV)

static inline void pixelDir(int x, int y, float d[3]) {
  float u = ((x + 0.5f) / W * 2 - 1) * TANH, v = (1 - (y + 0.5f) / H * 2) * TANV;
  float dx = u, dy = v * CP + SP, dz = -v * SP + CP, l = frsqrt(dx * dx + dy * dy + dz * dz);
  d[0] = dx * l; d[1] = dy * l; d[2] = dz * l;
}
static inline float distDecode(uint8_t q) { return expm1f(q / 255.0f * 6.398595f); }   // log1p(600); render uses s.dist
static inline uint8_t distEncode(float t) { float q = log1pf(t > 0 ? t : 0) / 6.398595f * 255 + 0.5f; return q > 255 ? 255 : (uint8_t)q; }

// ---- loading ----
template <class T> static inline T rdv(const uint8_t *p) { T v; memcpy(&v, p, sizeof(T)); return v; }

static void freeScene(Scene &s) {
  for (int y = 0; y < H; y++) { free(s.rows[y]); s.rows[y] = nullptr; }
  free(s.cloud); free(s.tbuf); free(s.grid); free(s.lit); free(s.wbuf);
  s.cloud = nullptr; s.tbuf = nullptr; s.grid = nullptr; s.lit = nullptr; s.wbuf = nullptr; s.bytes = 0;
}

static bool loadScene(Scene &s, ReadFn rd, void *ctx) {
  s.rd = rd; s.rctx = ctx;
  uint8_t h[96];
  if (!rd(ctx, 0, h, 96) || memcmp(h, "PJW2", 4) || rdv<uint16_t>(h + 4) != W || rdv<uint16_t>(h + 6) != H) return false;
  s.nT = rdv<uint16_t>(h + 8); s.nLit = rdv<uint16_t>(h + 10); s.GA = h[12]; s.GE = h[13];
  s.cloudN = rdv<uint16_t>(h + 14); s.tsz = rdv<uint16_t>(h + 16); s.nVill = (uint8_t)rdv<uint16_t>(h + 18);
  float f[10]; memcpy(f, h + 20, 40);
  s.azMax = f[0]; s.elMax = f[1]; s.skyMax = f[2]; s.rise = f[3]; s.set = f[4]; s.s0 = f[5]; s.s1 = f[6];
  s.smokeU = f[7]; s.smokeV = f[8]; s.texel = f[9];
  uint32_t o[6]; memcpy(o, h + 60, 24);
  s.offTime = o[2]; s.offLit = o[3];
  uint16_t lens[H];
  if (!rd(ctx, o[0], lens, sizeof(lens))) return false;
  // the bigger pieces first, while the heap still has room for them; then the rows (small pieces)
  uint32_t cn = (uint32_t)s.cloudN * s.cloudN;
  s.cloud = (uint8_t *)malloc(cn);
  s.tbuf = (uint8_t *)malloc(2 * s.tsz);
  s.grid = (float *)malloc(s.GE * s.GA * 3 * sizeof(float));
  s.lit = (uint8_t *)malloc(2 * W * H / 8);
  if (!s.cloud || !s.tbuf || !s.grid || !s.lit || !rd(ctx, o[4], s.cloud, cn)) { freeScene(s); return false; }
  s.bytes = cn + 2 * s.tsz + s.GE * s.GA * 12 + W * H / 4;
  uint32_t at = o[1];
  for (int y = 0; y < H; y++) {
    s.rowLen[y] = lens[y];
    s.rows[y] = (uint8_t *)malloc(lens[y]);
    if (!s.rows[y] || !rd(ctx, at, s.rows[y], lens[y])) { freeScene(s); return false; }
    at += lens[y]; s.bytes += lens[y];
  }
  uint32_t nw = 0;
  for (int y = 0; y < H; y++) {
    s.wrow[y] = (uint16_t)nw;
    const uint8_t *p = s.rows[y];
    for (int x = 0; x < W; x++) { uint8_t cw = *p++; if (cw >> 4) p += 6; if (cw & 15) { p += 2; nw++; } }
  }
  s.wrow[H] = (uint16_t)nw;
  s.wbuf = (uint8_t *)malloc(nw * 3 + 3);
  if (!s.wbuf) { freeScene(s); return false; }
  s.bytes += nw * 3 + 3;
  for (int q = 0; q < 256; q++) s.dist[q] = distDecode(q);
  if (s.nVill > 8) s.nVill = 8;
  if (s.nVill && !rd(ctx, o[5], s.vill, s.nVill * 20)) s.nVill = 0;
  s.tA = s.tB = s.litA = s.litB = -1;
  // tone curve (relight_ref.py tonemap, per channel part): ACES fit, gamma 2.2; the saturation and S-curve run per pixel
  for (int i = 0; i < 1024; i++) {
    float x = (i / 1023.0f); x = x * x * 16;
    float y = (x * (2.51f * x + 0.03f)) / (x * (2.43f * x + 0.59f) + 0.14f);
    y = powf(clampf(y, 0, 1), 1 / 2.2f);
    s.tone[i] = (uint16_t)(y * 65535 + 0.5f);
  }
  for (int b = 0; b < 256; b++) {               // invert: S-curve, then the curve above (by search)
    float y = b / 255.0f, g = y;
    for (int k = 0; k < 6; k++) { float f2 = g + 0.12f * (g * g * (3 - 2 * g) - g) - y; float df = 1 + 0.12f * (6 * g - 6 * g * g - 1); g -= f2 / df; g = clampf(g, 0, 1); }
    uint16_t want = (uint16_t)(g * 65535); int lo = 0, hi = 1023;
    while (lo < hi) { int m = (lo + hi) / 2; if (s.tone[m] < want) lo = m + 1; else hi = m; }
    float x = lo / 1023.0f; s.inv[b] = x * x * 16;
  }
  return true;
}

// ---- sampling ----
static inline float noise2(const Scene &s, float x, float z) {   // tiling fbm 0..1; 1 unit = one base lattice cell
  const int N = s.cloudN; float u = x * (N / 4), v = z * (N / 4);   // 4 base lattice cells per tile
  int iu = ffloor(u), iv = ffloor(v); float fu = u - iu, fv = v - iv;
  int x0 = iu & (N - 1), x1 = (iu + 1) & (N - 1), y0 = iv & (N - 1), y1 = (iv + 1) & (N - 1);
  const uint8_t *c = s.cloud;
  float a = c[y0 * N + x0], b = c[y0 * N + x1], cc = c[y1 * N + x0], d = c[y1 * N + x1];
  return ((a + (b - a) * fu) * (1 - fv) + (cc + (d - cc) * fu) * fv) * (1 / 255.0f);
}
static inline float cloudDens(const Scene &s, float x, float z) {
  float ox = s.wx.wind * s.t * 0.9f; return noise2(s, (x + ox) * 0.011f, (z + ox * 0.3f) * 0.011f);
}
static inline float cloudAlpha(float n, float c) { return ss(1 - c - 0.05f, 1 - c + 0.28f, n); }

static void skyGrid(const Scene &s, const float d[3], float out[3]) {
  float y = d[1] > 0 ? d[1] : 0, az = fatan2(d[0], d[2]);
  float el = fasin(clampf(y * frsqrt(d[0] * d[0] + y * y + d[2] * d[2] + 1e-12f), 0, 1));
  float fa = clampf((az + s.azMax) / (2 * s.azMax) * (s.GA - 1), 0, s.GA - 1.001f);
  float fe = clampf(fsqrt(el / s.elMax) * (s.GE - 1), 0, s.GE - 1.001f);
  int a0 = (int)fa, e0 = (int)fe; float ta = fa - a0, te = fe - e0;
  const float *g = s.grid; int GA = s.GA;
  for (int c = 0; c < 3; c++) {
    float p = g[(e0 * GA + a0) * 3 + c], q = g[(e0 * GA + a0 + 1) * 3 + c];
    float r = g[((e0 + 1) * GA + a0) * 3 + c], t = g[((e0 + 1) * GA + a0 + 1) * 3 + c];
    out[c] = (p + (q - p) * ta) * (1 - te) + (r + (t - r) * ta) * te;
  }
}

static void sky(const Scene &s, const float d[3], float col[3], bool clouds) {
  skyGrid(s, d, col);
  const Sample &S = s.S;
  // stars
  if (d[1] > 0 && S.night > 0.01f) {
    float el = fasin(clampf(d[1], -1, 1)), az = fatan2(d[0], d[2]);
    int gi = ffloor(az / 0.0105f), gj = ffloor(el / 0.0105f);
    float hs = hsf(gi, gj, 77);
    if (hs > 0.975f) {
      float st = (hs - 0.975f) / 0.025f * ss(0, 0.08f, d[1]) * (0.6f + 0.4f * fsin(s.t * 7 + hs * 500)) * 0.004f * s.expo;
      col[0] += st * 0.9f; col[1] += st * 0.95f; col[2] += st;
    }
  }
  float mu = d[0] * s.sun[0] + d[1] * s.sun[1] + d[2] * s.sun[2];
  if (mu > 0.9994f) { float k = ss(0.99945f, 0.99966f, mu); for (int c = 0; c < 3; c++) col[c] += k * S.disc[c]; }
  if (S.moonVis > 0.5f) {
    const float *m = s.moon; float mm = d[0] * m[0] + d[1] * m[1] + d[2] * m[2];
    if (mm > 0.99966f) {
      float disc = ss(0.99966f, 0.99982f, mm);
      float rx = -m[2], rz = m[0], rl = 1.0f / (fsqrt(rx * rx + rz * rz) + 1e-9f);
      float side = ((d[0] - m[0]) * rx + (d[2] - m[2]) * rz) * rl / 0.02618f;
      disc *= ss(-0.55f, -0.25f, -side) * 0.03f * s.expo;
      col[0] += disc * 0.95f; col[1] += disc * 0.97f; col[2] += disc;
    }
    if (mm > 0.99f) { float gl = fexp(-(1 - mm) * 900) * 0.004f * s.expo; col[0] += gl * 0.7f; col[1] += gl * 0.8f; col[2] += gl; }
  }
  const Weather &w = s.wx;
  if (!clouds || w.cloud <= 0.01f || d[1] <= 0.004f) return;
  float tt = (CLOUD_Y - CAMY) / d[1], cx = d[0] * tt, cz = d[2] * tt;
  float n = cloudDens(s, cx, cz), a = cloudAlpha(n, w.cloud) * fexp(-tt * (1 / 1800.0f));
  if (a < 0.002f) return;
  float sx = s.sun[0], sz = s.sun[2], ln = fsqrt(sx * sx + sz * sz) + 1e-6f;
  float n2 = cloudDens(s, cx + sx / ln * 14, cz + sz / ln * 14);
  float selfsh = clampf(0.65f + (n - n2) * 3.2f, 0.12f, 1), thick = clampf((n - (1 - w.cloud)) / 0.45f, 0, 1);
  float silver = fexp(-(1 - mu) * 18) * (1 - thick) * 3;
  float k = (1 - 0.55f * thick * w.dark) * (1 - 0.35f * w.dark);
  for (int c = 0; c < 3; c++) {
    float cc = (S.clsun[c] * (selfsh * (1 - 0.75f * w.dark) + silver) + S.zen[c] * 2.2f * (1 - 0.6f * w.dark)) * k;
    col[c] = col[c] * (1 - a) + cc * a;
  }
}

// ---- per frame setup ----
static bool loadTime(Scene &s, int i, uint8_t *dst) { return s.rd(s.rctx, s.offTime + (uint32_t)i * s.tsz, dst, s.tsz); }
static bool loadLit(Scene &s, int i, uint8_t *dst) { return s.rd(s.rctx, s.offLit + (uint32_t)i * (W * H / 8), dst, W * H / 8); }

static void setFrame(Scene &s, float hour, float tsec, const Weather &w) {
  s.wx = w; s.t = tsec; s.hh = fmodf(hour + 24, 24);
  float ft = s.hh / 24 * s.nT; int i0 = (int)ft % s.nT, i1 = (i0 + 1) % s.nT; float f = ft - floorf(ft);
  if (s.tA != i0 || s.tB != i1) {
    if (s.tB == i0) { memcpy(s.tbuf, s.tbuf + s.tsz, s.tsz); loadTime(s, i1, s.tbuf + s.tsz); }
    else { loadTime(s, i0, s.tbuf); loadTime(s, i1, s.tbuf + s.tsz); }
    s.tA = i0; s.tB = i1;
  }
  float A[27], B[27]; memcpy(A, s.tbuf, 108); memcpy(B, s.tbuf + s.tsz, 108);
  float *o = (float *)&s.S;
  for (int k = 0; k < 27; k++) o[k] = A[k] + (B[k] - A[k]) * f;
  s.S.moonVis = A[8] > 0.5f && B[8] > 0.5f ? 1 : 0;
  int ng = s.GE * s.GA * 3; const uint8_t *qa = s.tbuf + 108, *qb = s.tbuf + s.tsz + 108;
  for (int k = 0; k < ng; k++) {
    float a = qa[k] / 255.0f, b = qb[k] / 255.0f; s.grid[k] = (a * a + (b * b - a * a) * f) * s.skyMax;
  }
  for (int v = 0; v < 2; v++) {
    float *src = v ? s.S.moon : s.S.sun, *dst = v ? s.moon : s.sun;
    float l = 1.0f / (sqrtf(src[0] * src[0] + src[1] * src[1] + src[2] * src[2]) + 1e-9f);
    for (int c = 0; c < 3; c++) dst[c] = src[c] * l;
  }
  s.expo = s.S.expo;
  // sun shadows: the baked planes cover s0..s1 of the sun's path (0 = sunrise, 1 = sunset)
  float sp = (s.hh - s.rise) / (s.set - s.rise), fl = (sp - s.s0) / (s.s1 - s.s0) * (s.nLit - 1);
  s.litOn = fl >= 0 && fl <= s.nLit - 1;
  if (s.litOn) {
    int l0 = (int)fl, l1 = l0 + 1 < s.nLit ? l0 + 1 : l0; s.litF = fl - l0;
    if (s.litA != l0 || s.litB != l1) {
      if (s.litB == l0) memcpy(s.lit, s.lit + W * H / 8, W * H / 8); else loadLit(s, l0, s.lit);
      loadLit(s, l1, s.lit + W * H / 8); s.litA = l0; s.litB = l1;
    }
  }
  // ambient = the upper sky with its clouds (mean of rows 0-19) * 1.7 + zenith * 0.6
  float acc[3] = {0, 0, 0}; int n = 0;
  for (int y = 0; y < 20; y += 2) for (int x = 2; x < W; x += 4) {
    float d[3], c[3]; pixelDir(x, y, d); sky(s, d, c, true); acc[0] += c[0]; acc[1] += c[1]; acc[2] += c[2]; n++;
  }
  for (int c = 0; c < 3; c++) { s.amb[c] = acc[c] / n * 1.7f + s.S.zen[c] * 0.6f; s.hz[c] = s.S.hz[c] + s.amb[c] * 0.25f; }
  const float ext[3] = {(5.8e-6f * 1.8f + 21e-6f * 0.5f), (13.5e-6f * 1.8f + 21e-6f * 0.5f), (33.1e-6f * 1.8f + 21e-6f * 0.5f)};
  for (int q = 0; q < 256; q++) {
    float dist = s.dist[q] * UNIT * (1 + 8 * w.fog);
    for (int c = 0; c < 3; c++) s.att[q][c] = fexp(-ext[c] * dist);
  }
  // the render stages' per-frame values
  float hh = s.hh, tt = hh > 12 ? hh : hh + 24; s.tt = tt;
  s.dusk = ss(0.06f, -0.02f, s.sun[1]);
  s.on1 = s.dusk * (1 - ss(23.4f, 23.6f, tt));
  s.on2 = s.dusk * (1 - ss(25.0f, 25.2f, tt)) * ((hh > 15 || hh < 1.5f) ? 1 : 0);
  if (hh < 6.5f && hh > 1.5f) s.on1 = s.on2 = 0;
  if (hh > 5.9f && hh < 7.6f) s.on1 = ss(5.9f, 6.1f, hh) * (1 - ss(7.4f, 7.6f, hh));
  s.fl = (1 + 0.04f * fsin(s.t * 13) + 0.03f * fsin(s.t * 7.3f)) * 0.05f * s.expo;
  s.rainDark = 1 - 0.25f * (w.rain < 1 ? w.rain : 1);
  s.sunUp = s.sun[1] > 0.01f;
  s.amp = (0.004f + w.wind * 0.0011f) * (1 + 0.5f * w.rain);
  s.nRing = (int)(40 * w.rain);
  {
    uint32_t r = 0x9E3779B9u ^ (uint32_t)(s.t * 8);
    for (int k = 0; k < s.nRing && k < 64; k++) {
      r = r * 1664525u + 1013904223u; s.ring[k][0] = -14 + 28 * ((r >> 8) / 16777216.0f);
      r = r * 1664525u + 1013904223u; s.ring[k][1] = 12 + 28 * ((r >> 8) / 16777216.0f);
      r = r * 1664525u + 1013904223u; s.ring[k][2] = (r >> 8) / 16777216.0f;
    }
    if (s.nRing > 64) s.nRing = 64;
  }
  s.deep[0] = 0.008f * s.amb[0] * 2; s.deep[1] = 0.022f * s.amb[1] * 2; s.deep[2] = 0.026f * s.amb[2] * 2;
}

// ---- output ----
static inline float toneCh(const Scene &s, float x) {
  if (x <= 0) return 0;
  float i = fsqrt(x * (1 / 16.0f)) * 1023; if (i > 1023) i = 1023;
  int k = (int)i; float f = i - k; uint16_t a = s.tone[k], b = s.tone[k < 1023 ? k + 1 : k];
  return (a + (b - a) * f) * (1 / 65535.0f);
}
static inline void tonePix(const Scene &s, float c[3], uint8_t *out) {
  float n = s.S.night;
  if (n > 0) {
    float l = (c[0] * 0.2126f + c[1] * 0.7152f + c[2] * 0.0722f) * 0.35f * n, k = 1 - 0.35f * n;
    c[0] = c[0] * k + l * 0.75f; c[1] = c[1] * k + l * 0.9f; c[2] = c[2] * k + l * 1.25f;
  }
  float y[3] = {toneCh(s, c[0]), toneCh(s, c[1]), toneCh(s, c[2])};
  float l = y[0] * 0.3f + y[1] * 0.59f + y[2] * 0.11f;
  for (int k = 0; k < 3; k++) {
    float v = clampf(l + (y[k] - l) * 1.25f, 0, 1);
    v += 0.12f * (v * v * (3 - 2 * v) - v);
    out[k] = (uint8_t)(clampf(v, 0, 1) * 255 + 0.5f);
  }
}
// blend a colour (exposed linear) into the finished picture, bilinear over 4 pixels
static void splat(const Scene &s, uint8_t (*img)[W][3], float x, float y, const float col[3], float a, bool add) {
  int x0 = ffloor(x), y0 = ffloor(y); float fx = x - x0, fy = y - y0;
  const float wt[4] = {(1 - fx) * (1 - fy), fx * (1 - fy), (1 - fx) * fy, fx * fy};
  for (int k = 0; k < 4; k++) {
    int xx = x0 + (k & 1), yy = y0 + (k >> 1);
    if (xx < 0 || xx >= W || yy < 0 || yy >= H) continue;
    uint8_t *p = img[yy][xx]; float w = a * wt[k];
    for (int c = 0; c < 3; c++) {
      float v = s.inv[p[c]]; v = add ? v + col[c] * w : v * (1 - w) + col[c] * w;
      float o = toneCh(s, v); o += 0.12f * (o * o * (3 - 2 * o) - o); p[c] = (uint8_t)(clampf(o, 0, 1) * 255 + 0.5f);
    }
  }
}

static inline float litBit(const Scene &s, int idx) {
  float a = (s.lit[idx >> 3] >> (idx & 7)) & 1, b = (s.lit[W * H / 8 + (idx >> 3)] >> (idx & 7)) & 1;
  return a + (b - a) * s.litF;
}

// Render one frame into img (RGB888) in four stages (call setFrame first). pass1 and pass2 work on rows
// y0, y0 + step, ...: with step 2 two cores each take half (rows independent; pass 2 reads only pass 1's picture
// and writes to wbuf). finish puts the water in and draws the rain and snow; render() runs everything on one core.
static void pass1(Scene &s, uint8_t (*img)[W][3], int y0, int step) {
  const Weather &w = s.wx; const Sample &S = s.S;
  const float warm[3] = {1.0f, 0.52f, 0.18f}, snowc[3] = {0.78f, 0.82f, 0.88f};
  const float on1 = s.on1, on2 = s.on2, fl = s.fl, rainDark = s.rainDark; const bool sunUp = s.sunUp;
  for (int y = y0; y < H; y += step) {
    const uint8_t *p = s.rows[y];
    for (int x = 0; x < W; x++) {
      uint8_t cw = *p++; int c = cw >> 4, wq = cw & 15, sk = 15 - c - wq;
      if (!c && !sk) { if (wq) p += 2; img[y][x][0] = img[y][x][1] = img[y][x][2] = 0; continue; }
      float d[3]; pixelDir(x, y, d);
      float out[3] = {0, 0, 0};
      if (sk > 0) { float sc[3]; sky(s, d, sc, true); for (int k = 0; k < 3; k++) out[k] = sc[k] * sk; }
      if (c) {
        uint16_t c565 = p[0] | p[1] << 8;
        float a[3] = {(c565 >> 11) * (1 / 31.0f), ((c565 >> 5) & 63) * (1 / 63.0f), (c565 & 31) * (1 / 31.0f)};
        for (int k = 0; k < 3; k++) a[k] *= a[k];
        float ox = p[2] * (1 / 127.5f) - 1, oy = p[3] * (1 / 127.5f) - 1, ony = 1 - fabsf(ox) - fabsf(oy);
        if (ony < 0) { float tx = ox; ox = (1 - fabsf(oy)) * (ox >= 0 ? 1 : -1); oy = (1 - fabsf(tx)) * (oy >= 0 ? 1 : -1); }
        float nl = frsqrt(ox * ox + ony * ony + oy * oy); float N[3] = {ox * nl, ony * nl, oy * nl};
        uint8_t dq = p[4]; float fol = (p[5] >> 5) * (1 / 7.0f), snw = ((p[5] >> 2) & 7) * (1 / 7.0f); uint8_t em = p[5] & 3;
        p += 6;
        float T = s.dist[dq], P[3] = {d[0] * T, CAMY + d[1] * T, d[2] * T};
        float lit = 0;
        if (s.litOn && sunUp) {
          lit = litBit(s, y * W + x);
          if (lit > 0 && w.cloud > 0.01f) {
            float k = (CLOUD_Y - P[1]) / s.sun[1];
            lit *= 1 - 0.85f * cloudAlpha(cloudDens(s, P[0] + s.sun[0] * k, P[2] + s.sun[2] * k), w.cloud);
          }
        }
        float sn = w.snowcover * snw;
        for (int k = 0; k < 3; k++) a[k] = (a[k] * (1 - sn) + snowc[k] * sn) * rainDark;
        float ndl = N[0] * s.sun[0] + N[1] * s.sun[1] + N[2] * s.sun[2];
        if (fol > 0.05f) ndl = (ndl + 0.35f) * (1 / 1.35f);
        float diff = clampf(ndl, 0, 1) * lit;
        float mdl = s.moon[1] > 0 ? clampf(N[0] * s.moon[0] + N[1] * s.moon[1] + N[2] * s.moon[2], 0, 1) : 0;
        float af = 0.55f + 0.45f * N[1];
        float e = (em == 1 ? on1 : em == 2 ? on2 : 0) * fl;
        float mist = 0;
        if (w.mist > 0) mist = 0.56f * w.mist * clampf(1 - P[1] / 2, 0, 1) * ss(20, 60, T) * (0.6f + 0.4f * noise2(s, P[0] * 0.08f + s.t * 0.15f, P[2] * 0.08f));
        for (int k = 0; k < 3; k++) {
          float v = a[k] * (S.sunc[k] * diff + s.amb[k] * af + S.moonc[k] * mdl) + warm[k] * e;
          v = v * s.att[dq][k] + s.hz[k] * (1 - s.att[dq][k]);
          if (mist > 0) v = v * (1 - mist) + s.hz[k] * 1.25f * mist;
          out[k] += v * c;
        }
      }
      if (wq) p += 2;
      float inv = 1.0f / (c + sk); for (int k = 0; k < 3; k++) out[k] *= inv; tonePix(s, out, img[y][x]);
    }
  }
}

// village lights and chimney smoke (on the land, before the water mirrors it); one core
static void lights(Scene &s, uint8_t (*img)[W][3]) {
  const Weather &w = s.wx; float tt = s.tt;
  for (int i = 0; i < s.nVill; i++) {
    const float *v = s.vill[i];
    if (v[2] < tt && tt < v[3] && s.dusk > 0.3f) {
      float c[3] = {1.0f, v[4] > 0.5f ? 0.8f : 0.62f, v[4] > 0.5f ? 0.55f : 0.25f};
      for (int k = 0; k < 3; k++) c[k] *= 0.012f * s.expo;
      splat(s, img, v[0], v[1], c, 1, true);
    }
  }
  float sm[3] = {s.amb[0] * 1.1f, s.amb[1] * 1.1f, s.amb[2] * 1.1f};
  float wet = 1 - 0.7f * clampf(w.rain + w.snow, 0, 1);
  for (int k = 0; k < 40; k++) {
    float age = fmodf(s.t * 0.25f + k / 40.0f, 1.0f);
    float x = s.smokeU + age * 10 * (0.2f + w.wind / 12) + fsin(age * 5 + k * 1.7f) * age * 2, y = s.smokeV - age * 8;
    splat(s, img, x, y, sm, 0.10f * (1 - age) * wet, false);
  }
}

// water: reflections look up the picture above (pass 1 + lights), the result goes to wbuf
static void pass2(Scene &s, uint8_t (*img)[W][3], int y0, int step) {
  const Weather &w = s.wx;
  const float amp = s.amp, t = s.t; const int nRing = s.nRing; const float (*ring)[3] = s.ring;
  const float pxr = W / HFOV, pyr = H / VFOV, *deep = s.deep;
  const float ext[3] = {(5.8e-6f * 1.8f + 21e-6f * 0.5f), (13.5e-6f * 1.8f + 21e-6f * 0.5f), (33.1e-6f * 1.8f + 21e-6f * 0.5f)};
  const float fog = UNIT * (1 + 8 * w.fog);
  for (int y = y0; y < H; y += step) {
    if (s.wrow[y] == s.wrow[y + 1]) continue;
    const uint8_t *p = s.rows[y];
    uint8_t *wo = s.wbuf + s.wrow[y] * 3;
    for (int x = 0; x < W; x++) {
      uint8_t cw = *p++; int c = cw >> 4, wq = cw & 15;
      if (c) p += 6;
      if (!wq) continue;
      uint8_t mu = p[0], mv = p[1]; p += 2;
      float d[3]; pixelDir(x, y, d);
      float dy = d[1] < -1e-3f ? d[1] : -1e-3f, tw = -CAMY / dy, X = d[0] * tw, Z = d[2] * tw;
      float nx = amp * (0.6f * fsin(X * 1.7f + t * 2.3f) + 0.5f * fsin(X * 0.9f - Z * 1.3f + t * 1.7f) + 0.3f * fsin(Z * 3.1f + t * 3.1f));
      float nz = amp * (0.7f * fsin(Z * 2.2f - t * 2.0f) + 0.5f * fsin(X * 1.1f + Z * 0.7f + t * 1.3f));
      for (int k = 0; k < nRing; k++) {   // only rings within 1.05 of this point (q in -3..3) count
        float dx = X - ring[k][0], dz = Z - ring[k][1], d2 = dx * dx + dz * dz, r = ring[k][2] * 2, hi = r + 1.05f, lo = r - 1.05f;
        if (d2 >= hi * hi || (lo > 0 && d2 <= lo * lo)) continue;
        float q = (fsqrt(d2) - r) * (1 / 0.35f);
        float rg = fexp(-q * q) * (1 - ring[k][2]); nz += rg * 0.03f; nx += rg * 0.01f * (dx >= 0 ? 1 : -1);
      }
      float refl[3];
      if (mu == 255) {
        float rd[3] = {d[0] + 2 * nx, -d[1] - 2 * nz, d[2] + 0.6f * nz}, l = frsqrt(rd[0] * rd[0] + rd[1] * rd[1] + rd[2] * rd[2]);
        for (int k = 0; k < 3; k++) rd[k] *= l;
        sky(s, rd, refl, true);
      } else {
        float u = clampf(mu * 0.5f + nx * pxr, 0, W - 1.001f), v = clampf(mv * 0.5f + nz * pyr, 0, H - 1.001f);
        int u0 = (int)u, v0 = (int)v; float fu = u - u0, fv = v - v0;
        for (int k = 0; k < 3; k++) {
          float a = s.inv[img[v0][u0][k]], b = s.inv[img[v0][u0 + 1][k]], cc = s.inv[img[v0 + 1][u0][k]], dd = s.inv[img[v0 + 1][u0 + 1][k]];
          refl[k] = (a + (b - a) * fu) * (1 - fv) + (cc + (dd - cc) * fu) * fv;
        }
      }
      float ci = clampf(-d[1], 0, 1), om = 1 - ci, Fr = clampf(0.02f + 0.98f * om * om * om * om * om + 0.05f, 0, 1);
      float dist = tw * fog;
      float mist = 0;
      if (w.mist > 0) mist = 0.56f * w.mist * ss(20, 60, tw) * (0.6f + 0.4f * noise2(s, X * 0.08f + t * 0.15f, Z * 0.08f));
      float o[3]; float wf = wq * (1 / 15.0f);
      for (int k = 0; k < 3; k++) {
        float v = refl[k] * Fr + deep[k] * (1 - Fr), at = fexp(-ext[k] * dist);
        v = v * at + s.hz[k] * (1 - at);
        if (mist > 0) v = v * (1 - mist) + s.hz[k] * 1.25f * mist;
        o[k] = c ? s.inv[img[y][x][k]] * (1 - wf) + v * wf : v;
      }
      tonePix(s, o, wo); wo += 3;
    }
  }
}

// the water into the picture, then falling rain and snow; one core
static void finish(Scene &s, uint8_t (*img)[W][3]) {
  const Weather &w = s.wx;
  for (int y = 0; y < H; y++) {
    if (s.wrow[y] == s.wrow[y + 1]) continue;
    const uint8_t *p = s.rows[y], *wo = s.wbuf + s.wrow[y] * 3;
    for (int x = 0; x < W; x++) {
      uint8_t cw = *p++;
      if (cw >> 4) p += 6;
      if (cw & 15) { p += 2; memcpy(img[y][x], wo, 3); wo += 3; }
    }
  }
  if (w.rain > 0) {
    float rc[3] = {s.amb[0] * 1.5f + 0.01f * s.expo, s.amb[1] * 1.5f + 0.01f * s.expo, s.amb[2] * 1.5f + 0.012f * s.expo};
    float slant = w.wind * 0.03f; uint32_t r = 12345;
    int n = (int)(90 * w.rain);
    for (int k = 0; k < n; k++) {
      r = r * 1664525u + 1013904223u; float z = 0.2f + 0.8f * ((r >> 8) / 16777216.0f);
      r = r * 1664525u + 1013904223u; float x0 = -10 + (W + 20) * ((r >> 8) / 16777216.0f);
      r = r * 1664525u + 1013904223u; float y0 = (H + 20) * ((r >> 8) / 16777216.0f);
      float y = fmodf(y0 + s.t * (70 + 90 * z), H + 20) - 10, L = 1.5f + 4.5f * z;
      int steps = (int)(L * 2) + 1;
      for (int q = 0; q <= steps; q++) { float f = (float)q / steps, yy = y - f * L; splat(s, img, x0 + slant * yy, yy, rc, 0.13f * z * (1 - f * 0.6f), false); }
    }
  }
  if (w.snow > 0) {
    float sc[3] = {s.amb[0] * 2.6f + 0.02f * s.expo, s.amb[1] * 2.6f + 0.02f * s.expo, s.amb[2] * 2.6f + 0.02f * s.expo};
    uint32_t r = 777; int n = (int)(130 * w.snow);
    for (int k = 0; k < n; k++) {
      r = r * 1664525u + 1013904223u; float z = 0.2f + 0.8f * ((r >> 8) / 16777216.0f);
      r = r * 1664525u + 1013904223u; float y0 = (H + 4) * ((r >> 8) / 16777216.0f);
      r = r * 1664525u + 1013904223u; float x0 = W * ((r >> 8) / 16777216.0f);
      float y = fmodf(y0 + s.t * (4 + 10 * z), H + 4) - 2;
      float x = fmodf(x0 + fsin(s.t * 1.3f + k) * 2 * z + s.t * w.wind * 0.3f * z, (float)W); if (x < 0) x += W;
      splat(s, img, x, y, sc, 0.35f + 0.55f * z, false);
      if (z > 0.75f) splat(s, img, x + 0.5f, y + 0.5f, sc, 0.4f, false);
    }
  }
}

static void render(Scene &s, uint8_t (*img)[W][3]) { pass1(s, img, 0, 1); lights(s, img); pass2(s, img, 0, 1); finish(s, img); }

// The demo day (relight_ref.py timelapse): weather keyframes over 24 h starting 6:30 AM
static const float WX_PRESET[8][8] = {   // cloud dark rain snow fog wind mist  (snowcover is separate)
  {0.08f, 0, 0, 0, 0, 4, 0, 0},       // 0 clear
  {0.10f, 0, 0, 0, 0, 1, 1, 0},       // 1 mist
  {0.42f, 0, 0, 0, 0, 8, 0, 0},       // 2 partly
  {0.80f, 0.35f, 0, 0, 0.1f, 10, 0, 0},   // 3 cloudy
  {0.97f, 0.8f, 1, 0, 0.35f, 14, 0, 0},   // 4 rain
  {1.0f, 1.0f, 1.4f, 0, 0.4f, 22, 0, 0},  // 5 storm
  {0.95f, 0.45f, 0, 1, 0.45f, 6, 0, 0},   // 6 snow
  {0.7f, 0.2f, 0, 0, 1.0f, 1, 0.6f, 0},   // 7 fog
};
static Weather presetMix(int a, int b, float f) {
  Weather w; float *o = (float *)&w;
  for (int k = 0; k < 7; k++) o[k] = WX_PRESET[a][k] * (1 - f) + WX_PRESET[b][k] * f;
  w.snowcover = 0; return w;
}
static Weather demoWeather(float hh) {        // hh 6.5 .. 30.5
  static const float T[16] = {6.5f, 8.6f, 9.6f, 11.0f, 12.2f, 12.9f, 14.6f, 15.2f, 15.6f, 17.2f, 18.0f, 26.0f, 27.0f, 28.5f, 29.3f, 30.5f};
  static const uint8_t K[16] = {1, 1, 0, 2, 3, 6, 6, 3, 2, 2, 0, 0, 3, 3, 7, 1};
  Weather w = presetMix(0, 0, 0);
  for (int i = 0; i < 15; i++) if (T[i] <= hh && hh <= T[i + 1]) { float f = (hh - T[i]) / (T[i + 1] - T[i]); f = f * f * (3 - 2 * f); w = presetMix(K[i], K[i + 1], f); break; }
  w.snowcover = clampf((hh - 13.0f) / 2.0f, 0, 0.85f);
  return w;
}
static int demoTemp(float hh) {
  static const float A[8] = {6.5f, 10, 13, 15, 17, 21, 26, 30.5f}, B[8] = {22, 27, 33, 31, 29, 25, 22, 20};
  for (int i = 0; i < 7; i++) if (hh <= A[i + 1]) { float f = (hh - A[i]) / (A[i + 1] - A[i]); return (int)lroundf(B[i] + (B[i + 1] - B[i]) * clampf(f, 0, 1)); }
  return 20;
}
}  // namespace win
#pragma GCC pop_options
