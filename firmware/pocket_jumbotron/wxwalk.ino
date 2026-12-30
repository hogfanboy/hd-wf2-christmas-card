// ---------- The weather buddy walks the 12 hours ----------
// The next 12 hours are one scene: over each hour its own sky (sun, drifting clouds, moon and stars), at the bottom its
// chance of rain or snow as a bar. Rain falls from the clouds onto the bars, snow lies on them, and the buddy walks past
// in front of the bars while the weather happens to it: rain splashes off its umbrella, snow piles up on its hat, clouds
// and night dim it, the sun moves along over it. It dresses for every hour, with no drawings per weather change: there
// are eight pieces of clothing (WC_*), each hour's forecast says which ones it needs (wwDress), and only the pieces that
// differ move: off flies over the shoulder, on is the same path backwards. With "Best time to walk the dog" (show.txt
// option dog) a dog waits under the best hour to go outside (wwBest), the time over it; the buddy stops there and walks
// it. The buddy's art is loose pieces from tools/make-buddy.py (BS_WALK_*), moved by whole LEDs; clouds are worked out
// from circles (wwCloud). Between the weather it has little things to do (wwPlan): on a dry cloudy day it whistles, waves
// and kicks a leaf (or a snowball where snow lies) along; at night it carries a lantern and from 9 pm to 6 am it sleepwalks; on a holiday, birthday
// or countdown day it wears that day's hat (wgFindHolidays, by each hour's own date) with confetti at the end; every
// lightning makes it jump. It also has toys for the weather (xplay.ino). POST /api/buddy?k=30..34 plays one walk with a made-up forecast to see them (wwDemo). Rows: numbers 1-11, sky 12-28, buddy 33-53 (its hat or umbrella from 27), rain bars 41-53,
// hours 56-63. One step per 40 ms; wwMs plays the walk without drawing to know how long it takes.
enum { WC_SHADES, WC_UMB, WC_HAT, WC_MUFFS, WC_BAND, WC_SCARF, WC_LAMP, WC_HOL, WC_MASK, WC_CAP, WC_PHONES, WC_COUNT };   // shades: 1 = pushed up, 2 = on; HOL = the day's hat
enum { WW_ENTER, WW_START, WW_WALK, WW_PLAY, WW_DRIP, WW_CATCH, WW_END, WW_LEAVE, WW_DONE };
// What it walks through: 13 hours, or the next 2 hours by quarters (xrain.ino: soon, up to 8 of them, 16 LEDs each), or a
// day or a night from end to end (xsun.ino: soon and sun, 8 pieces of 16 LEDs).
static struct { bool soon, sun, air; uint8_t n; float t[13]; uint8_t kind[13], pop[13], bar[13], lvl[13]; bool day[13]; } wwF;
// On one picture of 128x64 and, drawn smaller (xsmallwalk.ino), on one P5. Two stacked P5 have their own hours
// (xsmall.ino), 256x128 walls the graph in full detail.
static bool wwOn() { return !(HAS_FINE && wallFine()) && !(wallSmall() && wallH() == 64); }
static const int WW_TOP = 12, WW_FLOOR = 54;       // the scene's first row, the row under the feet and the bars
static uint32_t wwSteps = 1;                       // steps in one walk (wwMs)
static bool wwDogOn = false;                       // the show item's dog option (wwMs sets it)
static const int WW_NIGHT = 16;                    // added to a sky (WX_*) for a clear or partly cloudy night
static const float WW_STEP = 0.72f, WW_HSTEP = 0.5f, WW_QSTEP = 1.24f;   // LEDs per step: the next 2 hours (xrain.ino), the 12 hours, air and sun
static const float WW_QX = 22.25f;                       // where the buddy is on the first picture of a quick look (rain, air, sun, wind)
static struct {
  uint8_t phase, i;                                // i = the next hour to dress for
  int16_t j, n, len, cj, wv;                       // step in this phase, step since the start, steps of this change of clothes (0 = none) and the one it is at, step of a wave (0 = none)
  bool off, on, met, lead, trot;                   // clothes coming off / going on; dog: met, on the leash, moving
  int8_t best, side, face;                    // best hour (-1 = none), the dog's side of the buddy, its direction
  uint8_t kind[13]; bool snowy[13];                // every hour's sky (WX_*, + WW_NIGHT) and whether snow lies there
  uint8_t sky;                                     // the sky over the buddy
  uint8_t from[WC_COUNT], to[WC_COUNT];
  float val[WC_COUNT], x, h, age, dog, light;      // clothes 0..1 (shades ..2), hour 0-12, seconds under this sky, how bright it is
  float pace;                                      // changes go quicker on a day with many of them
  int8_t hol[13]; uint8_t hat;                     // each hour's outfit (HO_*, -1 = none), the one it wears
  uint16_t whistle, kick, wave, sleep; int16_t nap; // what it does in which hour, one bit each; steps asleep
  int8_t zap; uint8_t bolt;                        // steps since the last lightning, which bolt
  uint8_t hop; bool dripped, caught, rainbow;      // the rain screen: steps left of a jump into a puddle, first drop, a flake caught
  float hx;                                        // where the last jump lands
  bool ball, snowball; uint8_t kicked, turn;       // the leaf or snowball: there, which; steps left of a kick, how it lies
  uint8_t cough, sniff; float fly;                 // the air screen (xair.ino): step of a cough, of a deep breath, how near the butterfly is
  uint8_t toy[13], toyOn, star, starJ; uint16_t jump; float toyV;   // xplay.ino: each hour's toy (WT_*), the one it has and how far it is there; the shooting star's hour and step; hours with a jump
  float bx, by, bvx, bvy;                          // where it is (LEDs above the ground) and how it flies
} ww;
static bool wwIsWet(int k) { return k == WX_RAIN || k == WX_SNOW || k == WX_STORM; }
static int wwKind(int h) { return wwF.kind[h]; }
static bool wwQuick() { return wwF.soon || wwF.air; }   // rain on the way (7 s), air and sun (4 s): it is there from the first picture
static float wwPace() { return wwF.sun || wwF.air ? WW_QSTEP : WW_HSTEP; }
static int wwLast() { return wwF.n - 1; }
static void wwHours() {                            // the 12 hours from the forecast
  wwF.soon = false; wwF.n = 13;
  for (int h = 0; h < 13; h++) {
    wwF.t[h] = wx.hrT[h]; wwF.pop[h] = wx.hrPop[h]; wwF.day[h] = wx.hrDay[h]; wwF.lvl[h] = 0;
    wwF.kind[h] = wgKind(wx.hrCode[h], wx.hrT[h], wx.hrPop[h]); wwF.bar[h] = lroundf(wx.hrPop[h] * 0.13f);
  }
}
static int wwSkyId(int h) { int k = wwKind(h); return k + (!wwF.day[h] && (k == WX_SUN || k == WX_PARTLY) ? WW_NIGHT : 0); }
// The whole wardrobe rule: which pieces hour h needs. was = what it wears now: a few degrees of slack, so it doesn't
// dress and undress at every degree. Cold = 40F / 4C or less, hot = 85F / 29C or more.
static void wwDress(int h, const uint8_t *was, uint8_t *o) {
  float t = wwF.t[h]; bool f = wxF(); int k = wwKind(h);
  bool cold = t <= (f ? 40 : 4) + (was && was[WC_SCARF] ? (f ? 3 : 2) : 0);
  bool hot = t >= (f ? 85 : 29) - (was && was[WC_BAND] ? (f ? 3 : 2) : 0);
  bool wet = k == WX_RAIN || k == WX_STORM;
  uint8_t r[WC_COUNT] = {0};
  r[WC_UMB] = wet; r[WC_SCARF] = cold; r[WC_HAT] = k == WX_SNOW;
  r[WC_MUFFS] = cold && k != WX_SNOW; r[WC_BAND] = hot && !cold && !wet && k != WX_SNOW;
  r[WC_LAMP] = !wwF.day[h] && !wet;               // (one hand: the umbrella goes first)
  r[WC_HOL] = ww.hol[h] >= 0; r[WC_MASK] = wwF.air && wwF.lvl[h] > 2;
  if (r[WC_HOL]) r[WC_HAT] = r[WC_BAND] = 0;       // the day's hat instead of the wool hat or sweatband
  if (!wwF.soon && !wwF.air) wmDress(h, r);        // nightcap, headphones (xplaymore.ino)
  if (wwF.day[h] && (k == WX_SUN || k == WX_PARTLY)) r[WC_SHADES] = k == WX_SUN ? 2 : r[WC_HOL] ? 0 : r[WC_MUFFS] || r[WC_BAND] ? 2 : 1;   // no room on the forehead then
  memcpy(o, r, sizeof(r));
}
// The nicest hour to be outside: dry (under 30%), daylight, the best sky, then the most comfortable temperature (55-75F).
static int wwBest() {
  static const float SKY[] = {3, 2, 1, 0};         // sun, partly, cloud, fog
  int best = -1; float top = -1;
  for (int h = 0; h < 13; h++) {
    int k = wwKind(h);
    if (!wwF.day[h] || wwF.pop[h] >= 30 || wwIsWet(k) || k > WX_FOG) continue;
    float t = wxF() ? wwF.t[h] : wwF.t[h] * 1.8f + 32;
    float s = SKY[k] - wwF.pop[h] / 40.0f - fabsf(t - constrain(t, 55.f, 75.f)) / 12 + t / 500;
    if (best < 0 || s > top) { best = h; top = s; }
  }
  return best;                                     // -1: rain or dark all along, the dog stays home
}
static float wwX(float h) {                        // where hour h is: under its number
  if (wwF.soon) return (h + 0.5f) * W / wwF.n;
  int k = constrain((int)(h / 3), 0, 3);
  return wgX(k) + (wgX(k + 1) - wgX(k)) * (h / 3 - k);
}
static int wwEdge(int h) { return h <= 0 ? 0 : h >= wwF.n ? W : wwF.soon ? h * W / wwF.n : (int)lroundf((wwX(h - 1) + wwX(std::min(h, 12))) / 2); }   // the first column of hour h
static float wwLight(int sky) {                    // how bright it is under each sky
  static const float L[] = {1, 0.97f, 0.9f, 0.86f, 0.88f, 0.94f, 0.82f};
  return sky >= WW_NIGHT ? 0.86f : L[sky];
}
static int8_t wwHolTest = -1;                      // demo: this outfit all day
static uint8_t wpTurn = 0;                         // which sunny toy is next (xplay.ino)
// Which hours have something to do. Dry cloudy daytime: from 2 hours on it whistles, from 4 on it also waves and then kicks
// something along. Bedtime (9 pm to 6 am, dark): it walks on asleep (only thunder wakes it).
// All of it, dressing too, happens while it walks: in the 12 hours it stops for nothing but the dog.
static void wwPlan() {
  if (wwF.sun) { zsPlan(); return; }
  if (wwF.soon) { wsPlan(); return; }
  for (int h = 0; h < 13; h++) {
    int k = wwKind(h), n = 0, clock = (wx.hr0 + h) % 24;
    if (!wwF.day[h] && k != WX_STORM && (clock >= 21 || clock < 6)) ww.sleep |= 1 << h;
    auto calm = [&](int i) { return i < 13 && wwF.day[i] && wwKind(i) >= WX_PARTLY && wwKind(i) <= WX_FOG; };
    if (h && calm(h - 1)) continue;                // the first hour of a calm stretch
    while (calm(h + n)) n++;
    int w = n < 4 ? n : (n + 2) / 3;
    if (n < 2) continue;
    for (int i = 0; i < n; i++) (i < w ? ww.whistle : ww.kick) |= 1 << (h + i);
    if (n >= 4) ww.wave |= 1 << (h + w);
  }
  if (!wwF.air) wpPlan();
  if (wwF.air) for (int h = 0; h < 13; h++) {      // no fun in poor air; in good air a butterfly instead of the leaf
    if (wwF.lvl[h] > 1) ww.whistle &= ~(1 << h);
    if (wwF.lvl[h] != 1) ww.kick &= ~(1 << h);
    if (std::max(wwF.lvl[h], wwF.lvl[std::min(12, h + 1)]) > 1) ww.wave &= ~(1 << h);
  }
}
static void wwStart() {
  if (wwF.sun) zsSlots(); else if (wwF.soon) wsSlots(); else wwHours();
  if (wwF.air) xaSlots();
  memset(&ww, 0, sizeof(ww));
  for (int h = 0; h < 13; h++) ww.hol[h] = wwHolTest >= 0 ? wwHolTest : wgHol[wwF.soon ? 0 : (wx.hr0 + h) / 24];
  ww.hat = std::max<int>(0, ww.hol[0]);
  wwPlan();
  uint8_t a[WC_COUNT], b[WC_COUNT]; int changes = 0;
  const int h0 = wwF.air;                          // air starts under hour 1
  wwDress(h0, nullptr, a);
  for (int k = 0; k < WC_COUNT; k++) { ww.to[k] = a[k]; ww.val[k] = a[k]; }
  for (int h = h0 + 1; h < wwF.n; h++) { wwDress(h, a, b); changes += memcmp(a, b, sizeof(a)) != 0; memcpy(a, b, sizeof(a)); }
  ww.pace = std::min(0.95f, 6.5f / std::max(1, changes));
  for (int h = 0; h < wwF.n; h++) {                   // snow stays lying while it is freezing
    ww.kind[h] = wwSkyId(h);
    ww.snowy[h] = ww.kind[h] == WX_SNOW || (h && ww.snowy[h - 1] && wwF.t[h] <= (wxF() ? 34 : 1));
  }
  ww.sky = ww.kind[0]; ww.age = 0; ww.light = wwLight(ww.sky);
  ww.i = h0 + 1; ww.x = -16; ww.face = 1;
  if (wwQuick()) { ww.phase = WW_WALK; ww.x = WW_QX; ww.h = wwF.soon ? WW_QX * wwF.n / W - 0.5f : (WW_QX - 11) * 12 / 106.0f; }
  ww.best = wwDogOn && !wwF.soon ? wwBest() : -1; ww.side = 1;
  if (ww.best >= 0) { ww.dog = wwX(ww.best); if (ww.dog > 100) ww.side = -1; }
}
static int wwHour() { return wwF.soon ? constrain((int)lroundf(ww.h), 0, wwLast()) : std::min(12, (int)ww.h); }
static bool wwAsleep() { return ww.sleep >> std::min(12, (int)(ww.h + 0.5f)) & 1; }
static bool wwRainWalk() { return wwF.soon && !wwF.sun; }   // the next 2 hours
static bool wwParty() { return ww.phase == (wwRainWalk() ? WW_END : WW_LEAVE) && ww.val[WC_HOL] > 0.9f; }   // confetti time
static void wwPhase(int p) { ww.phase = p; ww.j = 0; }
static void wwFollow() {                           // the dog, the light and the sun follow the buddy
  if (ww.best >= 0) {
    ww.lead = (fabsf(ww.dog - ww.x) < 21.5f || ww.lead) && ww.h <= ww.best + 0.45f && ww.phase < WW_LEAVE;
    float to = ww.lead ? constrain(ww.x + 21 * ww.side, 9.f, 118.f) : wwX(ww.best);
    float nx = ww.dog + constrain(to - ww.dog, -2.4f, 2.4f);
    ww.trot = fabsf(nx - ww.dog) > 0.05f;
    ww.face = ww.lead ? ww.side : nx < ww.dog - 0.05f || (!ww.trot && ww.x < nx) ? -1 : 1;
    ww.dog = nx;
  }
  ww.light += (wwLight(ww.sky) - ww.light) * 0.12f;
}
// The leaf falls from the clouds in front of it (a snowball rolls itself up on the ground), the foot sends it off in a
// low arc, and when there is nothing more to play the last kick sends it off the screen.
static void wwBall() {
  int h = wwHour(); bool walk = ww.phase == WW_WALK || ww.phase == WW_LEAVE;
  if (ww.kicked) ww.kicked--;
  bool play = ww.kick >> h & 1 && ww.phase != WW_LEAVE && (ww.best < 0 || ww.h > ww.best + 1);   // (not into the waiting dog)
  if (!ww.ball) {
    if (!play || ww.phase != WW_WALK || ww.x > W - 40 || !(ww.kick >> std::min(wwLast(), h + 2) & 1)) return;
    ww.ball = true; ww.snowball = ww.snowy[h];
    ww.bx = ww.x + 25; ww.by = ww.snowball ? 0 : 25; ww.bvx = ww.bvy = 0; ww.turn = 0;
    return;
  }
  if (ww.by > 0 || ww.bvy > 0) {
    if (ww.bvx == 0) { ww.by -= 1.4f; ww.bx += 0.6f * sinf(ww.n * 0.35f); }   // the leaf sails down
    else { ww.by += ww.bvy; ww.bvy -= 0.16f; ww.bx += ww.bvx; }
    if (ww.n % 3 == 0) ww.turn++;
    if (ww.by <= 0) { ww.by = 0; ww.bvy = 0; if (ww.bvx < 3) ww.bvx = 0; }
  } else if (walk && ww.bx - ww.x < 13) {          // kick!
    ww.bvx = play ? 1.6f : 4; ww.bvy = play ? 1.3f : 1.5f; ww.kicked = 6;
    ww.by = 0.1f;
  }
  if (ww.bx > W + 4) ww.ball = false;
}
static void wwInto() {                             // into the next hour: its sky, and its clothes if they differ
  if (ww.kind[ww.i] != ww.sky) { ww.sky = ww.kind[ww.i]; ww.age = 0; if (ww.sky == WX_STORM) ww.zap = -1; }
  if (ww.hol[ww.i] >= 0) ww.hat = ww.hol[ww.i];
  uint8_t o[WC_COUNT], b[WC_COUNT]; int h = ww.i++, n = 1;
  wwDress(h, ww.to, o);
  if (!memcmp(o, ww.to, sizeof(o))) return;
  memcpy(ww.from, ww.to, sizeof(o)); memcpy(ww.to, o, sizeof(o));
  ww.off = ww.on = false;
  for (int k = 0; k < WC_COUNT; k++) { ww.off |= ww.to[k] < ww.from[k]; ww.on |= ww.to[k] > ww.from[k]; }
  ww.cj = 0; ww.len = ww.off && ww.on ? 25 : 18;
  if (wwF.sun) return;                             // (has all the time)
  if (wwF.soon) { ww.len = std::max(6, (int)(ww.pace * ww.len)); return; }
  for (; h + n < 13; n++) { wwDress(h + n, o, b); if (memcmp(b, o, sizeof(b))) break; }   // done before the next change
  if (h + n < 13) ww.len = std::min<int>(ww.len, n * 106 / 12 / wwPace() - 1);
}
static void wwChange() {                           // one step of dressing: first off, then on
  if (!ww.len) return;
  float q = ++ww.cj / (float)ww.len;
  for (int k = 0; k < WC_COUNT; k++) {
    int a = ww.from[k], b = ww.to[k];
    if (b < a) ww.val[k] = a + (b - a) * budSmooth((q - 0.12f) / (ww.on ? 0.4f : 0.75f));
    if (b > a) ww.val[k] = a + (b - a) * budSmooth((q - (ww.off ? 0.5f : 0.15f)) / (ww.off ? 0.42f : 0.65f));
  }
  if (ww.cj < ww.len) return;
  for (int k = 0; k < WC_COUNT; k++) ww.val[k] = ww.to[k];
  ww.len = 0;
  if (ww.sky == WX_STORM) ww.zap = -1;             // lightning right away, so a short storm has one too
}
static void wwNext() {                             // one step of 40 ms
  ww.n++; ww.age += 0.04f; ww.j++;
  if (ww.hop) ww.hop--;
  if (++ww.zap >= 37) { ww.zap = 0; ww.bolt++; }
  if (ww.wv && ++ww.wv >= 34) ww.wv = 0;
  wwChange();
  switch (ww.phase) {
    case WW_ENTER: ww.x += WW_HSTEP; if (ww.x > 10.9f) { ww.x = 11; wwPhase(WW_WALK); } break;
    case WW_WALK: {
      if (wwF.sun) { zsWalk(); break; }
      if (wwF.soon) { wsWalk(); break; }
      ww.h = std::min(12.f, ww.h + wwPace() * 12 / 106); ww.x = wwX(ww.h);
      if (ww.best >= 0 && !ww.met && ww.h >= std::min(12.f, ww.best + 0.1f)) { ww.met = true; if (!wwAsleep()) wwPhase(WW_PLAY); break; }
      uint16_t now = 1 << (int)ww.h;
      if (ww.wave & now) { ww.wave &= ~now; ww.wv = 1; }
      bool soon = ww.i < 13 && !ww.len && wwIsWet(ww.kind[ww.i]) && !wwIsWet(ww.sky);   // the umbrella opens before the rain
      if (ww.i < 13 && ww.h >= ww.i - (soon ? 1.3f : 0.5f)) wwInto();
      if (ww.h >= 12) wwPhase(WW_LEAVE);
      break; }
    case WW_PLAY: if (ww.j >= 47) wwPhase(WW_WALK); break;
    case WW_DRIP: case WW_CATCH: case WW_END: wsWalk(); break;   // (xrain.ino only)
    case WW_LEAVE: ww.x += wwPace(); if (ww.x >= 146) wwPhase(WW_DONE); break;
  }
  ww.nap = wwAsleep() ? ww.nap + 1 : 0;
  if (wwF.air) xaNext();
  wpNext();
  wwBall();
  wwFollow();
}
static uint32_t wwWalks(uint32_t sec, uint32_t one) { return std::max<uint32_t>(1, (sec * 1000 + one / 2 - 1) / one); }   // as many as come closest, the shorter one if in doubt
static uint32_t wwMs(uint32_t sec, bool dog, uint8_t what) {   // how long the screen lasts: whole walks, at least sec seconds (rain, air, sun: as many as come closest, 0 = one)
  wwDogOn = dog && !noBuddy; wwF.soon = what == 1 || what == 2; wwF.sun = what == 2; wwF.air = what == 3;   // 0 = the 12 hours, 1 = rain on the way, 2 = sun and moon, 3 = air quality
  wgFindHolidays();
  if (!what) wpTurn++;                             // another toy each time
  uint32_t n = 0;
  for (wwStart(); ww.phase != WW_DONE && n < 2000; n++) wwNext();
  wwSteps = std::max<uint32_t>(n, 1);
  uint32_t one = wwSteps * 40;
  ww.n = 0; ww.phase = WW_DONE;                    // the first picture starts a new walk
  if (wwQuick()) return wwWalks(sec, one) * one;
  return (sec * 1000 + one - 1) / one * one;
}

// ---------- Drawing ----------
static int8_t wwTopRow[W];                           // the buddy's highest LED in each column (99 = none), for rain and snow
static uint8_t wwPass;                             // 0 = a black edge around everything, 1 = the colors
static bool wwWhole = false;                       // the buddy may be anywhere on the panel (the big clock, xlive.ino)
static bool wwFree(int x, int y) { return (unsigned)x < (unsigned)W && (wwWhole ? (unsigned)y < (unsigned)H : y >= (wwF.sun ? 20 : WW_TOP) && y < WW_FLOOR); }
static void wwDot(int x, int y, uint32_t c) { if (wwFree(x, y)) px(x, y, c); }
static int8_t wwLean = 0, wwBlown = 0;             // the wind screen (xwind.ino): LEDs its head is ahead of its feet; the scarf's end flies
static void wwPut(int x, int y, uint32_t c, bool buddy, float light) {
  if (noBuddy) return;
  if (buddy && wwLean) x += (WW_FLOOR - y) * wwLean / 16;
  if (!wwFree(x, y)) return;
  if (wwPass) { px(x, y, mix(0, c, light)); return; }
  if (!maskOn && x > 0 && x < W - 1 && wwFree(x, y - 1) && wwFree(x, y + 1)) for (int j = -1; j <= 1; j++) memset(canvas[y + j][x - 1], 0, 9);   // the usual case, quicker
  else for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) wwDot(x + i, y + j, 0);
  if (buddy && y < wwTopRow[x]) wwTopRow[x] = y;
}
static uint32_t wwPal(uint8_t ix) { const uint8_t *c = budPal + ix * 3; return c[0] << 16 | c[1] << 8 | c[2]; }
static void wwPiece(int id, int x, int y, int cols = 99) {   // piece id with the body's top left at x, y; its first cols columns
  budUnpack(id); const BudSprite &s = budSpr;
  for (int r = 0; r < s.h; r++) for (int c = 0; c < s.w && c < cols; c++) {
    uint8_t ix = budPix[r * s.w + c];
    if (ix) wwPut(x - s.ax + c, y - s.ay + r, wwPal(ix), true, ww.light);
  }
}
// A piece on its way: on = 1 worn, less = along the arc over the shoulder and down behind it.
static void wwToss(int id, float on, int x, int y) {
  if (on < 0.03f) return;
  float q = 1 - on;
  wwPiece(id, x - lroundf(24 * q), y + lroundf(18 * q * q - 11 * sinf(PI * std::min(1.f, q * 1.15f))));
}
static bool wwWhistles() { return !ww.dripped && !ww.sniff && !(wwF.air && wwF.lvl[wwHour()]) && ww.phase == WW_WALK && !ww.len && !ww.wv && !ww.toyOn && ww.whistle >> wwHour() & 1 && ww.val[WC_BAND] < 0.5f; }   // (too hot: it pants)
static bool wwAir() { return ww.sky == WX_STORM && !ww.len && ww.zap >= 1 && ww.zap <= 12; }   // jumping at the lightning
static bool wwBare() { return ww.val[WC_HAT] < 0.4f && ww.val[WC_CAP] < 0.4f && (ww.val[WC_HOL] < 0.4f || ww.hat == HO_FATHERS); }   // no hat on its head (a bow tie is none)
static void wwBuddyDraw(int x, int y) {
  const float *v = ww.val; bool air = wwAir() || ww.hop > 10;
  int k = ww.sky & 15; bool walk = ww.phase != WW_START && ww.phase != WW_PLAY;
  if (air) walk = false;
  const bool ride = wpRides() && ww.toyV > 0.5f, ahead = walk || ride;   // on the skateboard or sled its feet stand still
  if (ride) walk = false;
  wpRide(x, WW_FLOOR - 21 - wpLift() - y);
  bool cold = v[WC_SCARF] > 0.5f, hot = v[WC_BAND] > 0.5f;
  int step = walk ? (int)((ww.x + 16) / 4) & 1 : 0;
  for (int f = 0; f < 2; f++) for (int i = 0; i < 4; i++) {   // two feet; walking, one is up
    int fx = walk ? (f ? (step ? 13 : 10) : (step ? 3 : 6)) : (f ? 12 : 4);
    bool up = walk && (f == 0) == (step == 1);
    if (f && ww.kicked && !air) { fx = 15; up = true; }   // the foot swings at the leaf
    if (v[WC_UMB] > 0.5f) { if (!i) wmBoot(x + fx, y + 17, up); continue; }
    for (int r = 0; r < (up ? 2 : 3); r++) wwPut(x + fx + i, y + 18 + r, r == (up ? 1 : 2) ? bpColor(BP_SOLE, 0xBE5A00) : bpColor(BP_FOOT, 0xFF9614), true, ww.light);
  }
  if (walk && (int)((ww.x + 16) / 2) & 1) y--;     // bobs up and down
  wwPiece(BS_WALK_BODY, x, y);
  if (wwBare()) wwPiece(BS_WALK_TOP, x, y);        // what a hat would hide
  wwPiece(cold && k != WX_SNOW ? BS_WALK_CHEEKS_COLD : hot ? BS_WALK_CHEEKS_HOT : BS_WALK_CHEEKS, x, y);
  int eyes = ahead ? BS_WALK_EYES_RIGHT : BS_WALK_EYES, mouth = BS_WALK_SMILE;
  if (wwAsleep()) { eyes = BS_WALK_EYES_BLINK; mouth = ww.nap % 50 < 25 ? BS_WALK_SMILE : BS_WALK_OH; }   // breathes
  else if (ww.len && (wwF.soon || ww.cj * 2 < ww.len)) {   // looks up, surprised, then pleased
    float q = ww.cj / (float)ww.len;
    eyes = q < 0.3f ? BS_WALK_EYES_UP : q > 0.85f ? BS_WALK_EYES_HAPPY : BS_WALK_EYES;
    mouth = q < 0.55f ? BS_WALK_OH : q > 0.85f ? BS_WALK_GRIN : BS_WALK_SMILE;
  } else if ((ww.phase == WW_PLAY && ww.j > 6) || (ww.phase == WW_END && ww.j > 7) || ww.phase == WW_LEAVE) {
    eyes = BS_WALK_EYES_HAPPY; mouth = BS_WALK_GRIN;
  } else if (ww.cough) { eyes = BS_WALK_EYES_SHUT; mouth = BS_WALK_OH; }
  else if (ww.sniff) { eyes = BS_WALK_EYES_BLINK; mouth = ww.sniff < 22 ? BS_WALK_SMILE : BS_WALK_WHISTLE; }
  else if (ww.wv) { eyes = BS_WALK_EYES_HAPPY; mouth = BS_WALK_GRIN; }
  else if (ww.phase == WW_DRIP) {                // looks around happily, plonk, up
    eyes = ww.j < 9 ? BS_WALK_EYES : ww.j < 12 ? BS_WALK_EYES_SHUT : BS_WALK_EYES_UP; mouth = ww.j < 9 ? BS_WALK_WHISTLE : BS_WALK_OH;
  } else if (ww.phase == WW_CATCH) {               // a flake on its tongue
    eyes = ww.j < 28 ? BS_WALK_EYES_UP : BS_WALK_EYES_HAPPY; mouth = ww.j < 4 ? BS_WALK_SMILE : ww.j < 28 ? BS_WALK_PANT : BS_WALK_GRIN;
  } else if (ww.hop) { eyes = BS_WALK_EYES_HAPPY; mouth = BS_WALK_GRIN; }
  else if (air) { eyes = BS_WALK_EYES_UP; mouth = BS_WALK_OH; }
  else if (k == WX_STORM && ww.zap > 12 && ww.zap < 22) { eyes = BS_WALK_EYES_SHUT; mouth = BS_WALK_WAVY; }
  else {
    if (ww.n % 70 < 4) eyes = BS_WALK_EYES_BLINK;
    mouth = hot ? BS_WALK_PANT : cold && k != WX_SNOW ? (ww.n % 50 < 25 ? BS_WALK_WAVY : BS_WALK_SMILE) : ww.sky == WX_SUN || k == WX_SNOW ? BS_WALK_GRIN : BS_WALK_SMILE;
    if (wwWhistles()) mouth = v[WC_PHONES] > 0.5f ? BS_WALK_GRIN : BS_WALK_WHISTLE;
    if (v[WC_PHONES] > 0.9f && ww.n % 40 < 20) eyes = BS_WALK_EYES_HAPPY;
    wpFace(eyes, mouth);
  }
  if (v[WC_SHADES] < 1.7f || eyes == BS_WALK_EYES_BLINK) wwPiece(eyes, x, y);   // (else hidden by the shades)
  wwPiece(mouth, x, y);
  wwToss(BS_WALK_MASK, v[WC_MASK], x, y);
  if (v[WC_SCARF] > 0.05f) { wwPiece(BS_WALK_SCARF, x, y, lroundf(v[WC_SCARF] * 20)); if (!wwBlown) wwPiece(walk && (ww.n / 5) & 1 ? BS_WALK_TAIL_UP : BS_WALK_TAIL, x, y); }
  wwToss(BS_WALK_BAND, v[WC_BAND], x, y);
  wwToss(BS_WALK_MUFFS, v[WC_MUFFS], x, y);
  wwToss(BS_WALK_HAT, v[WC_HAT], x, y);
  wwToss(BS_WALK_CAP, v[WC_CAP], x, y);
  wwToss(BS_WALK_PHONES, v[WC_PHONES], x, y);
  if (ww.hat != HO_FATHERS || !v[WC_SCARF]) wwToss(BS_WALK_HOL_XMAS + ww.hat, v[WC_HOL], x, y);   // (the bow tie goes under a scarf)
  float s = v[WC_SHADES];                          // 2 = on the nose, 1 = pushed up, then off
  int glass = s == 2 && ww.n % 60 >= 20 && ww.n % 60 < 27 ? BS_WALK_SHADES_GLINT : BS_WALK_SHADES;
  if (s >= 1) wwPiece(glass, x, y - lroundf(4 * (2 - s))); else wwToss(glass, s, x, y - 4);
  wwToss(BS_WALK_LAMP, v[WC_LAMP], x, y);
  wpHand(x, y);
  if (ww.wv) wwPiece(BS_WALK_HAND, x + (ww.wv > 4 && ww.wv < 30 && ww.wv / 5 & 1 ? 2 : 0), y + (ww.wv < 3 || ww.wv > 31 ? 4 : 0));
  float u = v[WC_UMB];
  if (u > 0.12f) wwPiece(u < 0.4f ? BS_WALK_UMB_SHUT : u < 0.8f ? BS_WALK_UMB_HALF : BS_WALK_UMB, x, y);
}
// The dog, 18 x 13 LEDs, looking right; the last 3 rows = its legs (standing, two steps), rows 1-5 of a wagging tail.
static const char *const WW_DOG =
  "...........aaaa..." "a.........aaaaaa.." "a........ddaaaaa.." "aa.......ddakaaaa." "aa.......ddaaaaakk"
  ".aa......ddaaaawww" "..aaaaaaaadrrrww.." "..aaaaaaaaaawww..." "..aaaaaaaaaawww..." "..baaaaaaaaaww....";
static const char *const WW_LEGS[] = {
  "..aab.....aab....." "..aab.....aab....." "..www.....www.....", "..aa.bb...aa.bb..." "...aa.bb...aabb..." "...ww..ww...wwww..",
  "..bbaa....bbaa...." "..bb.aa..bb..aa..." ".ww...ww.ww...ww.."};
static const char *const WW_TAIL = "...a" "..aa" "..a." ".aa." ".aa.";
static void wwDogDraw(int hop) {
  int gx = lroundf(ww.dog), k = ww.trot || (ww.lead && ww.phase == WW_WALK) ? 1 + (ww.n / 4) % 2 : 0;
  bool wag = (ww.lead || ww.n % 50 < 22) && (ww.n / 3) & 1;
  for (int r = 0; r < 13; r++) for (int c = 0; c < 18; c++) {
    char ch = r < 10 ? WW_DOG[r * 18 + c] : WW_LEGS[k][(r - 10) * 18 + c];
    if (wag && c < 4 && r >= 1 && r <= 5) ch = WW_TAIL[(r - 1) * 4 + c];
    if (ch == '.') continue;
    uint32_t col = ch == 'a' ? 0xF0A55A : ch == 'd' ? 0x964B19 : ch == 'w' ? 0xFFF2DC : ch == 'r' ? 0xFF2D2D : ch == 'b' ? 0xB97337 : 0;
    wwPut(gx + (c - 9) * ww.face, WW_FLOOR - 13 + r - hop, col, false, 1);
  }
  if (wwPass && ww.lead && fabsf(ww.dog - ww.x - 21 * ww.side) < 3)      // the leash, from the hand to the collar's back
    for (int d = 11; d <= 22; d++) { float u = (d - 11) / 11.0f; wwDot(lroundf(ww.x) + d * ww.side, WW_FLOOR - 11 + lroundf(4 * u - 4 * u * (1 - u)), 0xC83C3C); }
}
static void wwLabel() {                            // the best hour's time over the dog
  String s = wgHour(ww.best);
  int w = -1;
  for (unsigned i = 0; i < s.length(); i++) w += wgChar(s[i], 0, 0, 0, false);
  int cx = constrain((int)lroundf(ww.dog), w / 2, W - 1 - w / 2);
  if (wwPass) wgSmall(s, cx, 32, 0xFFE15A);
  else for (int y = 31; y < 40; y++) for (int x = cx - w / 2 - 1; x <= cx + w / 2 + 1; x++) wwDot(x, y, 0);
}

// ---------- Sky, bars and weather ----------
static bool wwBank(int k) { return k >= WX_CLOUD && k <= WX_STORM; }   // a sky with a closed cloud cover
static bool wwFlash() { return ww.zap >= 0 && (ww.zap < 3 || (ww.zap > 5 && ww.zap < 8)); }   // lightning flickers
// The clouds are those of skyart.ino in four sizes; each takes its color from the hours it is over.
static const uint8_t WW_SHAPE[][2] = {{35, 14}, {28, 12}, {22, 11}, {17, 9}};   // width, height
static uint8_t wwTone[W][2][3];                    // each column's cloud color: shaded and lit
static uint8_t wwFade[W];                          // 0..255: how thick the clouds are in each column (bad air)
// The one sun or moon of the 12 hours: its middle; glow = how much it lights the clouds around it, dusk = the colors of
// sunrise and sunset on them. Both are 0 outside wwSky.
static struct { float x, y, glow, dusk; bool day; } wwOrb;
static void wwCloudAt(float cx, float base, int shape, float size, float tall, int id, float dim, int lo, int hi, int kids = 0) {   // as skBillows
  skBillows(cx, base, shape, size, tall, id, ww.n * 0.04f, std::max(0, lo), std::min(W - 1, hi), -0.25f, [&](int X, int Y, float v) {
    const float f = wwFade[X] / 255.0f * dim; if (f <= 0.05f) return;
    const uint8_t (*c2)[3] = wwTone[X]; uint32_t rgb = 0; v = budClamp(v * 1.3f);
    const uint8_t *bg = canvas[Y][X];              // (thin clouds let the sky through)
    for (int j = 0; j < 3; j++) rgb = rgb << 8 | (uint8_t)((c2[0][j] + (c2[1][j] - c2[0][j]) * v) * f + bg[j] * (1 - f));
    if (wwOrb.glow > 0) {
      const float g = wwOrb.glow * (1 - hypotf(X + 0.5f - wwOrb.x, Y + 0.5f - wwOrb.y) / 13);
      if (g > 0) rgb = mix(rgb, !wwOrb.day ? 0xE1E6FF : v > 0.5f ? 0xFFE696 : 0xFFA046, g * (0.35f + 0.65f * f));
    }
    if (wwOrb.dusk > 0) {                          // the undersides glow orange, further away pink
      const float d = fabsf(X + 0.5f - wwOrb.x) / 34, g = wwOrb.dusk * (1 - d) * budClamp(1.15f - v);
      if (g > 0) rgb = mix(rgb, mix(0xFF8C28, 0xFF4682, budClamp(d * 1.8f)), std::min(0.85f, g * 1.2f));
    }
    px(X, Y, rgb);
  }, kids);
}
static void wwCloud(int id, int x0, int y0, float dim) {   // its top left at x0, y0
  const uint8_t w = WW_SHAPE[id][0], h = WW_SHAPE[id][1]; const float size = (w + 1) / 40.0f;
  if (x0 < W && x0 + w >= 0) wwCloudAt(x0 + w / 2.0f, y0 + h, id, size, h / (19.5f * size), id + y0 * 5, dim, x0 - 2, x0 + w + 2);
}
// The cloudy hours in columns a to b - 1 of the 12 hours: one row of clouds that is tall and wide enough to hide the sun.
static void wwOvercast(int a, int b) {
  const int n = std::max(1, (b - a + 5) / 15); const float t = ww.n * 0.04f, step = (b - a) / (float)n, w = std::max(25.0f, step + 13);
  for (int pass = 0; pass < 2; pass++) for (int i = 0; i < n; i++) {   // plain gray ones behind, white ones in front (more billows would take a WF2 over 40 ms)
    const float cx = a + step * (i + 0.5f) + (pass ? -1 : 2) + 1.3f * sinf(t * (pass ? 0.6f : 0.45f) + i * 2.3f + a), size = w * (pass ? 1 : 1.12f) / 40, h = pass ? 15 + (i * 2 + a) % 3 : 16.5f;
    wwCloudAt(cx, 30, i + a + (pass ? 0 : 2), size, h / (19.5f * size), i * 3 + pass, pass ? 1 : 0.42f, -1, W, pass ? 5 : -1);
  }
}
// The moon, 11 LEDs wide, lit from the top left.
static void wwDisc(int cx, int cy) {               // the moon
  for (int y = -5; y <= 5; y++) for (int x = -5; x <= 5; x++) if (x * x + y * y <= 29) {
    const bool spot = (x + 2) * (x + 2) + (y - 2) * (y - 2) < 3 || (x - 2) * (x - 2) + (y + 1) * (y + 1) < 2 || (x == -1 && y == -3);
    const float v = budClamp(0.6f - 0.09f * (x + y));
    wwDot(cx + x, cy + y, mix(0x96875F, 0xFFF8DC, spot ? v * 0.45f : v));
  }
}
static void wwStars(int a, int b) {                // in columns a to b - 1
  for (int i = 0; i < 18; i++) {
    int x = 3 + i * 7 + (i * 5) % 5, y = 13 + (i * 7) % 24; uint8_t v = 70 + sin8(ww.n * 3 + i * 51) * 7 / 10;
    if (x >= a && x < b && canvas[y][x][2] < 40) wwDot(x, y, v << 16 | v << 8 | v);   // (not in a lit sky)
  }
}
// The 12 hours have one sun and one moon. They cross the sky at a steady pace just ahead of the buddy (and don't wait when it
// stops), rise from the ground by its feet where the day or the night begins and sink back where it ends. They keep their
// size: the clouds are drawn over them, and those of a cloudy hour hide them.
static void wwOrbDraw() {
  const float t = ww.n * 0.04f, x = 1 + 162.0f * ww.n / wwSteps;
  auto at = [](float x) { int h = 0; while (h < 12 && wwEdge(h + 1) <= x) h++; return h; };
  auto wet = [](int h) { return wwBank(ww.kind[h]) && ww.kind[h] != WX_CLOUD; };   // fog, rain, snow, storm
  const int h = at(x); int p = h, q = h + 1;
  const bool day = wwF.day[h];
  while (p > 0 && wwF.day[p - 1] == day) p--;
  while (q < 13 && wwF.day[q] == day) q++;
  const int a = wwEdge(p), b = wwEdge(q);          // this day's (or night's) columns
  const bool rise = p && !wet(p), set = q < 13 && !wet(q - 1);   // nobody sees it come up or go down in the rain
  if ((p && !rise && x < a + 5) || (q < 13 && !set && x > b - 5)) return;
  auto dry = [&](int from, int dir) {              // columns until it rains, 9 to 28: it is up by then
    int n = 9; while (n < 28 && !wet(at(from + dir * n))) n++;
    return std::min((float)n, (b - a) / 2.0f);
  };
  const float up = std::min(rise ? budClamp((x - a) / dry(a, 1)) : 1, set ? budClamp((b - x) / dry(b - 1, -1)) : 1);
  wwOrb.day = day; wwOrb.x = x; wwOrb.y = 61 - 39.5f * sinf(up * PI / 2);
  float clear = 1;
  for (int i = -4; i <= 4; i++) clear -= wet(at(x + i)) / 9.0f;
  wwOrb.glow = clear * 0.75f * budClamp((40 - wwOrb.y) / 12);
  wwOrb.dusk = day && up < 1 ? clear * budClamp(1.6f * sinf(up * PI)) : 0;
  if (up == 1 && wwBank(ww.kind[at(x - 5)]) && wwBank(ww.kind[h]) && wwBank(ww.kind[at(x + 5)])) return;   // right behind the clouds: no tips of rays looking out
  const int cx = lroundf(x), cy = lroundf(wwOrb.y);
  if (!day) { wwDisc(cx, cy); return; }
  wxClipY = WW_FLOOR;
  skSunCalm(cx + 0.5f, cy + 0.5f, 4.9f, t + 40, 0.69f);
  wxClipY = H;
}
// The sky's own color behind the scene (rows WW_TOP to WW_FLOOR - 1; the numbers and hours stay on black): blue by day,
// gray under clouds, sunset colors around the sunrise and sunset columns, black at night. Three stops, top to horizon.
static void wwColors(int x, float *o) {            // column x's own colors, 9 numbers
  static const uint32_t C[5][3] = {{0x50A0E9, 0x7DC6FA, 0xBEE9FF},   // clear or partly (Hog picked these blues on the panel)
    {0x141A26, 0x263042, 0x404C62}, {0x0E141A, 0x1E2A32, 0x34464E},  // cloudy or fog; rain
    {0x282E3A, 0x444C5C, 0x687284}, {0x08080E, 0x16161E, 0x2A2A34}}; // snow; thunderstorm
  // An evening, by columns from sunset (10 = an hour; a sunrise is its mirror): day blue, a touch of orange, violet, navy,
  // black. From violet on, top and horizon are the same color, so the dark steps run straight up (no rings).
  static const int8_t AT[7] = {-14, -8, -3, 1, 5, 9, 13};
  static const uint32_t E[7][3] = {{0x50A0E9, 0x7DC6FA, 0xBEE9FF}, {0x3C8CE6, 0x6EAAF5, 0xBED7FA}, {0x376ED2, 0x8282E1, 0xFFBE82},
    {0x284BAA, 0x6450B4, 0xE6785A}, {0x322D8C, 0x322D8C, 0x322D8C}, {0x0F195A, 0x0F195A, 0x0F195A}, {0, 0, 0}};
  int h = 0; while (h < 12 && wwEdge(h + 1) <= x) h++;
  const int k = ww.kind[h] & 15, s = k <= WX_PARTLY ? 0 : k == WX_RAIN ? 2 : k == WX_SNOW ? 3 : k == WX_STORM ? 4 : 1;
  float d = 99, past = wwF.day[h] ? -99 : 99;      // columns after the nearest sunset (before the nearest sunrise)
  for (int i = 1; i < 13; i++) if (wwF.day[i] != wwF.day[i - 1]) {
    float at = wwEdge(i);
    const int m = wwF.day[i] ? wx.sunrise : wx.sunset;   // its real minute, if it is the one between these two hours
    if (m >= 0) { const float t = (m - wx.hr0 * 60 + 1440) % 1440 / 60.0f; if (fabsf(t - (i - 0.5f)) <= 0.6f) at = wwX(t); }
    const float e = fabsf(x + 0.5f - at);
    if (e < d && e < 14) { d = e; past = wwF.day[i] ? at - x - 0.5f : x + 0.5f - at; }
  }
  int n = 0; while (n < 5 && past >= AT[n + 1]) n++;
  const float f = budClamp((past - AT[n]) / (AT[n + 1] - AT[n])), own = budClamp((9 - past) / 8);
  const float evening = s == 0 ? 1 : s == 1 ? 0.45f : 0;
  const bool flash = s == 4 && wwFlash();          // lightning lights up the storm's own stretch
  for (int q = 0; q < 3; q++) for (int j = 0; j < 3; j++) {
    const int sh = 16 - 8 * j;
    const float a = C[s][q] >> sh & 255, p = E[n][q] >> sh & 255, r = E[n + 1][q] >> sh & 255;
    o[q * 3 + j] = flash ? (j == 2 ? 150 : 95) : a * own * (1 - evening) + (p + (r - p) * f) * evening;
  }
}
static void wwBack() {
  uint8_t raw[W][9]; float c[9]; int sum[9] = {0};
  for (int x = 0; x < W; x++) { wwColors(x, c); for (int j = 0; j < 9; j++) raw[x][j] = c[j]; }
  for (int i = -5; i <= 5; i++) for (int j = 0; j < 9; j++) sum[j] += raw[std::max(0, i)][j];
  for (int x = 0; x < W; x++) {                    // hours melt into each other over 11 columns
    float mix9[9];
    for (int j = 0; j < 9; j++) { mix9[j] = sum[j] / 11.0f; sum[j] += raw[std::min(W - 1, x + 6)][j] - raw[std::max(0, x - 5)][j]; }
    for (int y = WW_TOP; y < WW_FLOOR; y++) {
      const float v = (y - WW_TOP) * 2.0f / (WW_FLOOR - 1 - WW_TOP); const int q = v < 1 ? 0 : 1;
      uint32_t rgb = 0;
      for (int j = 0; j < 3; j++) rgb = rgb << 8 | (uint8_t)lroundf(mix9[q * 3 + j] + (mix9[q * 3 + 3 + j] - mix9[q * 3 + j]) * (v - q));
      px(x, y, rgb);
    }
  }
}
static void wwSky() {                              // the sky of all 13 hours
  // shaded and lit color under each sky: (sun), partly, cloud, fog, rain, snow, storm
  static const uint32_t TONE[][2] = {{0x5A6CA5, 0xFFFFFF}, {0x5A6CA5, 0xFFFFFF}, {0x4B5A8C, 0xF5F7FF}, {0x505A6E, 0xBEC6D2}, {0x32406E, 0xBEC8E1}, {0x5A6CA5, 0xF0F5FF}, {0x20244B, 0x9096BE}};
  uint8_t hour[W]; float t = ww.n * 0.04f;
  for (int h = 0; h < wwF.n; h++) for (int x = wwEdge(h); x < wwEdge(h + 1); x++) hour[x] = h;
  bool lit = wwFlash();
  auto look = [&](int x) { return ww.kind[hour[x]] | wwF.day[hour[x]] << 7; };
  int even = 0;                                    // columns with the same sky, up to x + 5
  for (int x = 0; x < 5; x++) even = x && look(x) == look(x - 1) ? even + 1 : 1;
  for (int x = 0; x < W; x++) {                    // cloud colors melt into each other over 10 columns
    if (x + 5 < W) even = look(x + 5) == look(x + 4) ? even + 1 : 1; else even = 0;
    if (x > 5 && even >= 12) { memcpy(wwTone[x], wwTone[x - 1], sizeof(wwTone[x])); continue; }   // nothing new in reach
    float s[2][3] = {{0}}; int n = 0;
    for (int i = x - 5; i <= x + 5; i++) if ((unsigned)i < (unsigned)W) {
      int k = ww.kind[hour[i]] & 15; float b = wwF.day[hour[i]] ? 1 : 0.72f;
      if (!wwBank(k) && wwBank(ww.kind[hour[x]])) continue;
      for (int q = 0; q < 2; q++) { uint32_t c = TONE[k == WX_STORM && lit ? WX_SNOW : k][q]; for (int j = 0; j < 3; j++) s[q][j] += (c >> (16 - 8 * j) & 255) * b; }
      n++;
    }
    for (int q = 0; q < 2; q++) for (int j = 0; j < 3; j++) wwTone[x][q][j] = s[q][j] / n;
  }
  const bool one = !wwF.soon;                      // the 12 hours: one sun or moon for the whole screen
  if (one) {
    if (!wwF.air) wwBack();
    for (int h = 0; h < wwF.n; h++) if (ww.kind[h] >= WW_NIGHT) wwStars(wwEdge(h), wwEdge(h + 1));
    wwOrbDraw();
  }
  for (int pass = 0; pass < 2; pass++) for (int h = 0; h < wwF.n;) {   // one stretch of the same kind of sky at a time, cloudy ones first
    int k = ww.kind[h], e = h + 1; bool bank = wwBank(k);
    while (e < wwF.n && (bank ? wwBank(ww.kind[e]) : ww.kind[e] == k)) e++;
    int a = wwEdge(h), b = wwEdge(e), mid = (a + b) / 2;
    int from = h; h = e;
    if (bank != !pass) continue;
    if (!one && k >= WW_NIGHT) wwStars(a, b);
    if (bank && one) { memset(wwFade, 255, sizeof(wwFade)); wwOvercast(a, b); }
    else if (bank && b - a < 26) {                      // a short cloudy spell: one cloud
      memset(wwFade, 255, sizeof(wwFade));
      wwCloud(b - a > 14 ? 2 : 3, constrain(mid - (b - a > 14 ? 11 : 8) + (int)lroundf(1.5f * sinf(t * 0.6f + a)), 0, W - 22), 15, 1);
    } else if (bank) wsClouds(a, b);
    else if (one) {                                // partly: small clouds the sun goes behind; clear: nothing more
      if ((k & 15) != WX_PARTLY) continue;
      const int n = std::max(1, (b - a + 6) / 30);
      memset(wwFade, 255, sizeof(wwFade));
      for (int i = 0; i < n; i++) {
        const int id = b - a < 18 || i % 2 ? 3 : 2;
        wwCloud(id, a + (b - a) * (2 * i + 1) / (2 * n) - WW_SHAPE[id][0] / 2 + (int)lroundf(1.6f * sinf(t * 0.7f + i * 2.1f + a)), id == 2 ? 18 : 20, 1);
      }
    } else if ((k & 15) == WX_SUN) {               // clear: the sun (or moon)
      int cx = constrain(from ? W : 0, std::min(mid, a ? a + 11 : 8), std::max(mid, b < W ? b - 12 : b - 9));   // (not touching the hours beside it)
      if (k == WX_SUN) wxMini(WX_SUN, cx, 21, ww.n); else wwDisc(cx, 20);
    } else {                                       // partly: clouds, each with the sun (or moon) looking out behind it
      int n = std::max(1, (b - a + 8) / 27);
      bool moon = (from && ww.kind[from - 1] == WX_SUN + WW_NIGHT) || (e < wwF.n && ww.kind[e] == WX_SUN + WW_NIGHT);   // one moon is enough
      memset(wwFade, 255, sizeof(wwFade));
      for (int i = 0; i < n; i++) {
        int c = a + (b - a) * (2 * i + 1) / (2 * n), id = n == 1 || i % 2 ? 3 : 2;
        if (k == WX_PARTLY) skSunCalm(c - 3.5f, 19.5f + i % 2, 4.2f, t + i * 5, 0.55f); else if (!moon) wwDisc(c - 4, 18 + i % 2);
        wwCloud(id, c - (id == 2 ? 8 : 5) + (int)lroundf(1.6f * sinf(t * 0.7f + i * 2.1f + a)), id == 2 ? 17 : 18 + i % 2, 1);
      }
    }
  }
  wwOrb.glow = wwOrb.dusk = 0;
}
static int wwBar(int h) { return wwF.bar[h]; }
static int wwBarTop(int h) { return WW_FLOOR - 1 - wwBar(h) - (ww.snowy[h] ? 1 : 0); }   // the first row of hour h's bar (or the snow on it)
// Fog: treetops along the way, then a rolling bank from there down to the bars (like the 5 days' fog, wgFog).
static uint32_t wwFogAt(int x, int y, int a, int b, int *thick) {   // the tree at x, y (0 = none) and how thick the fog is there, 0..255
  const int f = ww.n, side = std::min(6, std::min(a ? x - a + 1 : 6, b < W ? b - x : 6));
  const int top = 38 + ((int)sin8(x * 9 + f * 2) - 128) / 45 + ((int)sin8(x * 5 - f + 90) - 128) / 70;
  *thick = y < top ? 0 : std::min(215, 70 + (y - top) * 22) * side / 6;
  const int n = (x + 7) / 17, tip = 27 + n * 5 % 4, d = y - tip, dx = x - (n * 17 + 1);   // a fir every 17 LEDs
  if (n * 17 - 5 < a || n * 17 + 7 >= b || d < 0) return 0;
  const int w = d < 2 ? 0 : std::min(6, d / 5 * 1 + (d % 5 + 1) / 2);
  return abs(dx) > w ? 0 : dx > 0 ? 0x1C6E40 : 0x2E9658;
}
static void wwFogBank() {
  for (int h = 0; h < wwF.n; h++) if (ww.kind[h] == WX_FOG) {
    int a = h, b = h + 1; while (b < wwF.n && ww.kind[b] == WX_FOG) b++;
    const int xa = wwEdge(a), xb = wwEdge(b);
    for (int x = xa; x < xb; x++) for (int y = 27; y < WW_FLOOR; y++) {
      int t; const uint32_t tree = wwFogAt(x, y, xa, xb, &t);
      if (!tree && !t) continue;
      const int g = 135 + ((int)sin8(x * 7 - ww.n * 2 + y * 34) - 128) / 6;
      px(x, y, mix(tree, g << 16 | (g + 7) << 8 | (g + 20), t / 255.0f));
    }
    h = b - 1;
  }
}
static void wwBars() {                             // the chance of rain, each bar under its own stretch of sky
  int side = wwF.soon ? 0 : 4;
  for (int h = 0; h < wwF.n; h++) for (int x = std::max(side, wwEdge(h)); x < std::min(W - side, wwEdge(h + 1) - 1); x++) {
    int pop = wwF.pop[h], b = wwBar(h);
    for (int y = WW_FLOOR - 1 - b; y < WW_FLOOR; y++) px(x, y, !b ? WG_BASE : wwF.soon ? wsColor(h) : wgRain(pop));
    if (ww.snowy[h]) { px(x, WW_FLOOR - 1 - b, 0xFFFFFF); px(x, WW_FLOOR - 2 - b, x % 5 < 3 ? 0xE6F0FF : 0x8296BE); }   // snow lies on it
  }
}
static void wwWeather() {                          // what falls: onto the bars, and on the buddy where it stands
  float t = ww.n * 0.04f;
  for (int h = 0; h < wwF.n; h++) {
    int k = ww.kind[h], a = wwEdge(h), b = wwEdge(h + 1);
    for (int x = a; x < b; x++) {
      int top = std::min<int>(wwTopRow[x], wwBarTop(h)), seed = (x * x * 7 + x * 31 + 5) % 23;
      if ((k == WX_RAIN && (wwF.lvl[h] ? x % 2 : x % 3 == 1)) || (k == WX_STORM && x % 2)) {
        for (int two = 0; two < 3; two++) {
          int y = 27 + (int)fmodf(t * (26 + seed % 9) + seed * 3.7f + two * 9.3f, 28);
          if (y < top) { wwDot(x, y, 0x82C8FF); if (y > 27) wwDot(x, y - 1, 0x2A64D2); }
          else if (y - top < 2) { wwDot(x - 1, top - 1, 0xA0D2FF); wwDot(x + 1, top - 1, 0xA0D2FF); }   // splash: umbrella, dog or bar
        }
      }
      if (k == WX_SNOW && x % 3 == 1) {
        int y = 27 + (int)fmodf(t * (5 + seed % 4) + seed * 2.9f, 26), X = x + ((int)(t * 1.4f + seed) & 1), y2 = 27 + (y - 14) % 26;
        if (y < top) wwDot(X, y, 0xFFFFFF);
        if (y2 < top) wwDot(X, y2, 0xB4C8F0);
      }
    }
    if (k == WX_FOG) for (int x = a; x < b; x++) {   // wisps around its feet, in front of it
      const int top = WW_FLOOR - 5 + ((int)sin8(x * 11 + ww.n * 3) - 128) / 50;
      for (int y = top; y < wwBarTop(h); y++) budPx(x, y, 0xA0A8BA, std::min(0.75f, 0.3f + (y - top) * 0.15f));
    }
    if (k == WX_STORM && wwFlash() && (h == 0 || ww.kind[h - 1] != WX_STORM)) {   // one bolt per storm, somewhere else each time
      int e = h; while (e < wwLast() && ww.kind[e + 1] == WX_STORM) e++;
      static const int8_t BOLT[] = {0, 0, -1, -1, -2, -2, -3, -1, 0, 0, -1, -1, -2, -2, -3, -3, -4, -4};
      int w = wwEdge(e + 1) - a, x = a + 4 + (ww.bolt * 13) % std::max(1, w - 4);
      for (int i = 0; i < 18; i++) for (int d = 0; d < 2; d++) if (26 + i < std::min<int>(wwBarTop(h), wwTopRow[constrain(x + BOLT[i] + d, 0, W - 1)])) wwDot(x + BOLT[i] + d, 26 + i, d ? 0xFFC828 : 0xFFF7AA);
    }
  }
}
// A windy hour (20 mph, 32 km/h): long streaks with a curl race through its stretch, and two leaves tumble along.
static void wwWind() {
  if (wwQuick()) return;
  const int f = ww.n;
  for (int h = 0; h < wwF.n; h++) {
    if (wx.hrWind[h] < (wxF() ? 20 : 32)) continue;
    int e = h; while (e < wwLast() && wx.hrWind[e + 1] >= (wxF() ? 20 : 32)) e++;
    const int a = wwEdge(h), b = wwEdge(e + 1), span = b - a + 16;
    auto dot = [&](int x, int y, uint32_t c) { if (x >= a && x < b) wwDot(x, y, c); };
    for (int i = 0; i < 3 + (b - a) / 16; i++) {
      const int x = a - 8 + (f * 2 + i * 23) % span, y = 28 + i * 9 % 23;
      for (int d = 0; d < 12; d++) if (x - d >= a && x - d < b && wwFree(x - d, y)) { budPx(x - d, y, 0xFFFFFF, 1 - d / 14.0f); if (wwFree(x - d, y + 1)) budPx(x - d, y + 1, 0x2864BE, 0.7f - d / 20.0f); }   // thins out into the sky, a shadow under it for the pale blue
      dot(x + 1, y - 1, 0xFFFFFF); dot(x, y - 2, 0xFFFFFF); dot(x - 1, y - 1, 0xB4C8DC); dot(x + 2, y - 1, 0x2864BE); dot(x + 1, y - 2, 0x2864BE);
    }
    for (int i = 0; i < 2; i++) {
      const int x = a + (f * 3 / 2 + i * 29) % span, y = 36 + i * 9 + ((int)sin8(f * 9 + i * 90) - 128) / 30, up = (f / 3 + i) & 1;
      dot(x, y, 0xFF8C1E); dot(x + 1, y, 0xFF8C1E); dot(x + up, y - 1, 0xFFC832); dot(x + 1 - up, y + 1, 0xD25014); dot(x - 1, y + up, 0xD25014);
    }
    h = e;
  }
}
static void wwBallDraw() {                         // the leaf (green when it's warm) or the snowball
  static const char *const LEAF = "...r....r.r.r..rrorr.rrrorrr.rrorr....b......b...";
  static const char *const SNOW = "..www...wwwww.wwwwwwswwwwwwswwwwwss.wwsss...sss..";
  if (!ww.ball) return;
  bool warm = wwF.t[wwHour()] >= (wxF() ? 65 : 18);
  int x = lroundf(ww.bx) - 3, y = WW_FLOOR - 7 - lroundf(ww.by);
  for (int r = 0; r < 7; r++) for (int c = 0; c < 7; c++) {
    int t = ww.turn & 3, i = t == 0 ? r * 7 + c : t == 1 ? (6 - c) * 7 + r : t == 2 ? 48 - r * 7 - c : c * 7 + 6 - r;   // quarter turns
    char ch = ww.snowball ? SNOW[r * 7 + c] : LEAF[i];
    if (ch != '.') wwPut(x + c, y + r, ch == 'w' ? 0xFFFFFF : ch == 's' ? 0x96B4F0 : ch == 'b' ? 0x96501E : ch == 'r' ? (warm ? 0x28BE3C : 0xFF6414) : warm ? 0xA0F050 : 0xFFC832, false, 1);
  }
}
// Each outfit's confetti.
static const uint32_t WW_PARTY[HO_COUNT][3] = {{0xFF2828, 0x28DC46, 0xFFFFFF}, {0xFF3C64, 0xFFDC32, 0x3CC8FF}, {0xFFDC32, 0xC864FF, 0xFFFFFF}, {0xFF3C3C, 0xFFFFFF, 0x50A0FF}, {0xFF8C00, 0xB464FF, 0x64F05A},
  {0xFF5078, 0xFF96B4, 0xFFFFFF}, {0x28DC46, 0xFFDC32, 0x96FF64}, {0xFF6EB4, 0xFFE15A, 0x6EC8FF}, {0xFF8C1E, 0xFFDC32, 0xD25014}, {0x50A0FF, 0xFFFFFF, 0xFFDC32}};
// Asleep: Z's float up behind it, one after the other, growing.
static void wwZ(int x, int y, int n) {
  for (int r = 0; r < n; r++) for (int c = 0; c < n; c++) if (!r || r == n - 1 || c == n - 1 - r) wwPut(x + c, y + r, 0xB4C8FF, false, 1);
}
static void wwZs(int bx) {
  for (int i = 0; i < 3; i++) if (ww.nap > i * 20) { int q = (ww.nap - i * 20) % 60; if (!wwF.air || q < 9) wwZ(std::max(1, bx - 6 - q * 3 / 10), WW_FLOOR - 24 - q * 4 / 15, 4 + q / 24); }
}
// The little extras around the buddy: notes, confetti.
static void wwExtras(int bx) {
  static const uint32_t C[] = {0xFFDC32, 0x3CDCFF, 0xFF6EC8};
  if (wwWhistles() && ww.val[WC_PHONES] < 0.5f) for (int i = 0; i < 2; i++) {  // notes rise from its mouth, one every half second
    static const uint8_t NOTE[] = {6, 2, 2, 3, 3};
    int q = (ww.n + i * 13) % 26, x = bx + 13 + i * 2 + (q / 6 & 1), y = WW_FLOOR - 13 - q * 3 / 5;
    if (q < 24) for (int r = 0; r < 5; r++) for (int c = 0; c < 3; c++) if (NOTE[r] >> c & 1) wwDot(x + c, y + r, C[(ww.n + i * 13) / 26 % 3]);
  }
  if (wwParty()) for (int i = 0; i < 16; i++) {   // the day's confetti comes down around it
    int q = ww.j - 3 - i % 4 * 3, x = std::min(bx, 117) - 21 + i * 17 % 43 + ((q / 4 + i) & 1), y = WW_TOP + q * (4 + i % 3) / 3;
    if (q >= 0) { wwDot(x, y, WW_PARTY[ww.hat][i % 3]); if ((q / 3 + i) & 1) wwDot(x + 1, y, WW_PARTY[ww.hat][i % 3]); else wwDot(x, y + 1, WW_PARTY[ww.hat][i % 3]); }
  }
}
static void wwBuddyScene() {
  memset(wwTopRow, 99, sizeof(wwTopRow));
  if (noBuddy) return;                             // (the walk still sets the time: skies, clouds and the rainbow go by it)
  int bx = lroundf(ww.x), k = ww.sky; float light = ww.light;
  bool cheer = wwParty() && !wwAsleep();
  auto hop = [&](float shift) { return (ww.phase == WW_PLAY || cheer) && ww.j > 6 && ww.j < 40 ? (int)lroundf(2 * fabsf(sinf(PI * ww.j * 0.1f + shift))) : 0; };
  int x = bx - 10, y = WW_FLOOR - 21 - hop(0) - wpLift();
  if (wwAir()) y -= lroundf(6 * sinf(PI * ww.zap / 13));
  if (ww.hop > 10) y -= lroundf(8 * sinf(PI * (ww.hop - 10) / 14));
  if (k == WX_STORM && wwFlash()) ww.light = 1;
  if (ww.best >= 0) for (wwPass = 0; wwPass < 2; wwPass++) { wwLabel(); wwDogDraw(hop(1.2f)); }
  for (wwPass = 0; wwPass < 2; wwPass++) wwBallDraw();
  for (wwPass = 0; wwPass < 2; wwPass++) wwZs(bx);
  for (wwPass = 0; wwPass < 2; wwPass++) wpBehind(x, y);
  for (wwPass = 0; wwPass < 2; wwPass++) wwBuddyDraw(x, y);
  wwExtras(bx);
  if (!wwQuick()) wpExtras(bx, y);
  ww.light = light;
  if (k == WX_SNOW && (ww.val[WC_HAT] > 0.9f || ww.val[WC_HOL] > 0.9f)) {     // snow piles up on the hat
    int deep = ww.age < 1.6f ? 0 : ww.age < 3 ? 1 : 2;
    for (int i = 0; i < deep; i++) for (int X = bx - 8 + i * 2; X <= bx + 7 - i * 2; X++)
      if ((unsigned)X < (unsigned)W && wwTopRow[X] < 99) wwDot(X, wwTopRow[X] - 1 - i, 0xFFFFFF);
  }
  if (ww.len && ww.from[WC_HAT] && !ww.to[WC_HAT] && ww.age < 0.7f)    // and flies off with it
    for (int i = 0; i < 8; i++) { float an = PI + i * PI / 7, r = 9 + ww.age * 20; wwDot(bx + (int)lroundf(r * cosf(an)), y + 2 + (int)lroundf(r * sinf(an) + ww.age * ww.age * 24), 0xFFFFFF); }
  if (ww.len) return;
  float t = ww.n * 0.04f;
  if (ww.val[WC_SCARF] > 0.9f && k != WX_SNOW) {   // breath in the cold
    float q = fmodf(t * 0.8f, 1);
    if (q < 0.6f) { int X = bx + 11 + bpReach() + (int)(6 * q), Y = WW_FLOOR - 9 - (int)(4 * q); wwDot(X, Y, 0xD2E6FF); wwDot(X + 1, Y, 0x8296BE); wwDot(X, Y - 1, 0x8296BE); }
  }
  if (ww.val[WC_BAND] > 0.9f) { float q = fmodf(t * 0.9f, 1); int Y = WW_FLOOR - 16 + (int)(11 * q * q); wwDot(bx - 12, Y, 0x3C96FF); wwDot(bx - 12, Y - 1, 0x8CD2FF); }   // sweat
}
static void wwPlay(uint32_t ms) {                  // plays up to this time of the screen; a new screen or a finished walk starts over
  static uint32_t done = 0;
  uint32_t k = ms / 40;
  if (!k || k < done) { wwStart(); done = k; }
  for (; done < k; done++) { wwNext(); if (ww.phase == WW_DONE) wwStart(); }
}
static void drawHoursWalk(const ShowItem &, uint32_t, uint32_t ms) {
  wwPlay(ms);
  wwSky();
  wwFogBank();
  wwBars();
  wwBuddyScene();
  wwWeather();
  wwWind();
  for (int k = 0; k < 5; k++) {
    wgBig(wx.hrT[k * 3], wgX(k), 1, tempColor(wx.hrT[k * 3]));
    wgSmall(wgHour(k * 3), wgX(k), 56, WG_LABEL);
  }
}
// ---------- Trying the effects: one walk with a made-up forecast ----------
// POST /api/buddy?k=30 cloudy day, 31 night, 32 holiday (each time the next outfit), 33 thunderstorm, 34 snow, then a
// cloudy day (the snowball), 35 the first four in a row; the toys (xplay.ino): 80 a sunny morning (coffee, then the next
// sunny toy each time), 81 hot, 82 rain, 83 snow, 84 a clear evening, 85 all five in a row; 86..94 what xplaymore.ino adds, 95 all of that; the page /buddy has a button for each. Only in memory: the real
// forecast is back right after it, and the show and its settings aren't touched.
static uint32_t wwDemo = 0;                        // waiting to play, one bit each
static int wmDate = 0;                              // a demo's month * 100 + day for xplaymore.ino, 0 = the real date
static void wwDemoAsk(int k) {
  if (!wwOn() || !((k >= 30 && k <= 35) || (k >= 80 && k <= 95))) return;
  wwDemo = k == 35 ? 15 : k == 85 ? 31 << 5 : k == 95 ? 0x7FC00 : k > 85 ? 1 << (k - 76) : k >= 80 ? 1 << (k - 75) : 1 << (k - 30); buttonAction = BTN_NEXT;   // ends what is on now
}
bool wwDemoPlay() {                                // loop(): true = it played one
  if (!wwDemo) return false;
  static uint8_t outfit = 0;
  static const struct { uint8_t hr0, code[13]; int8_t t0, t12; } DAY[] = {
    {8, {3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3}, 48, 58}, {19, {0, 0, 0, 0, 2, 2, 0, 0, 0, 0, 0, 0, 0}, 58, 47},
    {9, {0, 0, 0, 0, 0, 2, 2, 2, 0, 0, 0, 0, 0}, 50, 60}, {12, {3, 3, 95, 95, 95, 95, 95, 95, 95, 95, 95, 3, 3}, 80, 68},
    {8, {73, 73, 73, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3}, 28, 32},
    {6, {2, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 48, 68}, {10, {0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 2, 2, 2}, 86, 96},
    {8, {3, 61, 63, 63, 63, 63, 61, 61, 61, 61, 3, 3, 3}, 52, 60}, {8, {3, 3, 73, 73, 73, 73, 73, 73, 73, 73, 73, 3, 3}, 30, 24},
    {17, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 52, 40},
    // xplaymore.ino: basketball, balloon, headphones, duck and boots, snowball, nightcap, December, Christmas Eve, New Year's Eve
    {9, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 64, 74}, {9, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 64, 74}, {8, {3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3}, 52, 60},
    {8, {3, 61, 63, 63, 63, 63, 63, 63, 63, 61, 61, 3, 3}, 52, 60}, {8, {3, 73, 73, 73, 73, 73, 73, 73, 73, 73, 73, 73, 73}, 30, 24}, {17, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 80, 68},
    {17, {0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0}, 36, 28}, {17, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 34, 26}, {17, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 44, 36}};
  static const struct { int16_t date; uint8_t turn; } MORE[] = {{615, 1}, {615, 3}, {1010, 1}, {410, 1}, {120, 1}, {710, 0}, {1210, 0}, {1224, 0}, {1231, 0}};
  int d = 0; while (!(wwDemo >> d & 1)) d++;
  wwDemo &= ~(1 << d);
  Weather *real = new (std::nothrow) Weather(wx);
  if (!real) return false;
  bool f = wx.key.length() ? wxF() : true;
  if (!wx.key.length()) wx.key = "F";
  wx.hr0 = DAY[d].hr0; wx.hrN = 25;
  for (int h = 0; h < 13; h++) {
    float t = DAY[d].t0 + (DAY[d].t12 - DAY[d].t0) * h / 12.0f; int c = DAY[d].code[h];
    wx.hrT[h] = lroundf(f ? t : (t - 32) / 1.8f); wx.hrCode[h] = c; wx.hrPop[h] = c >= 95 ? 90 : c > 50 ? 80 : 5;
    int clock = (DAY[d].hr0 + h) % 24;
    wx.hrDay[h] = d > 4 ? clock >= 6 && clock < (d == 9 || d > 15 ? 17 : d == 15 ? 18 : 21) : d == 2 ? DAY[d].hr0 + h < 18 : d != 1;
  }
  if (d == 2) { wwHolTest = outfit; outfit = (outfit + 1) % HO_COUNT; }
  const uint8_t turn = wpTurn;
  if (d > 9) { wmDate = MORE[d - 10].date; wpTurn = MORE[d - 10].turn - 1; }   // (wwMs adds one)
  ShowItem it; it.type = 'w'; it.sec = 1; it.effect = FX_NONE;
  uint32_t frame = 0;
  SmallView sv;                                    // one P5: LED by LED
  effectInit(it);
  wxMinMs = wwMs(1, false, false);
  pushDither = !smOn();
  const bool stopped = wxScreen(it, frame, smOn() ? smHoursWalk : drawHoursWalk);
  pushDither = false;
  if (stopped && buttonAction != BTN_NEXT) wwDemo = 0;   // the button or the phone: enough
  wwHolTest = -1; wx = *real; delete real;
  if (d > 9) { wmDate = 0; wpTurn = turn; }
  return true;
}
