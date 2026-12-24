// ---------- Two panels: the weather buddy visits both ----------
// While the clock stays on one panel and the show plays on the other (xside.ino), the buddy comes by every few minutes
// for 6 to 17 seconds, in today's clothes, and goes away again:
//   next to each other   it walks over to the show, waves and walks back; rides the skateboard (in snow the sled) across
//                        both; throws its ball over to the far end of the show and catches it
//   stacked              it jumps down to the show, waves and floats back up on a balloon (in rain with its umbrella), or
//                        up first and then down; rides across one and then the other; throws its ball down or up
//   a video plays        it stays on the clock's panel and watches
// What it never does: cover the time or the temperature (it passes behind them, roamBlit), or change the show: the
// show's picture stays as it is and the buddy is laid over a copy of it on the way to the panel (roamShow). It moves by
// the clock and only in the time that is left before the show's next frame (roamStep). It doesn't come from 10 pm to
// 6 am (like the big clock's, HlIn.sleep), with "No buddy", during an effect that leaves too little time, or while the show has a buddy itself (weather, stocks,
// clocks, a holiday's countdown); when one of those begins it leaves at once. POST /api/buddy?k=110..113 plays a visit now.
#if HAS_SIDE
enum { RV_NONE, RV_VISIT, RV_RIDE, RV_BALL, RV_WATCH };
enum { RL_NO, RL_WALK, RL_DROP };                  // leaving early: walks out of the clock's panel, or drops out at the bottom
static struct { uint8_t kind = 0, leave = 0, wish = 0, last = 0; bool mirror = false; uint32_t start = 0, leaveAt = 0, next = 0; float lx = 0, ly = 0; } rv;
// Where it is and what it does. x, y = its body's top left (20 x 21 LEDs) and the ball's (7 x 7) on both panels together:
// next to each other x runs from the clock's outer edge to the show's, whichever side the clock is on; stacked y runs
// from the top panel's first row to the bottom one's last.
static struct { bool on, left, walk, air, hand, ride, ball; int x, y, bx, by, eyes, mouth, air3; uint8_t dry; } rp;
static PixRow *roamOut[2] = {}, *roamPic = nullptr, *roamArt = nullptr;   // what the panels show; the show without the buddy; the buddy alone
static PixRow *roamClock = nullptr;                // the clock without the buddy (xside.ino sets it)
static uint64_t roamAt[2] = {}, roamDue = 0, roamBack = 0;   // rows with the buddy in them; rows still to send: of the show's panel, of the clock's after roamOff
static uint32_t roamShown = 0, roamMoved = 0, roamCost = 3;   // when the show sent a picture, when the buddy moved, ms a move takes
static int roamLeft = 0, roamRoom = 0;             // ms the show left over in this picture, and in the last ones on average
static HlIn roamIn;
static const int ROAM_BEHIND = 43;                 // above this row of the clock it is behind what is lit
static const uint8_t ROAM_KEY = 1;                 // roamArt: nothing here

static bool roamStacked() { return wallH() > PIC_H; }
static int roamClockPart() { return wallSide == 1 ? 0 : 1; }
static bool roamUp() { return roamStacked() && roamClockPart() == 1; }   // the show is the upper one
static bool roamAlloc() {
  if (roamArt) return true;
  PixRow *p = (PixRow *)ps_malloc(CANVAS_BYTES * 4);
  if (!p) return false;
  roamOut[0] = p; roamOut[1] = p + H; roamPic = p + 2 * H; roamArt = p + 3 * H;
  return true;
}
// The show has no buddy of its own now, and isn't one that a visitor would spoil.
static bool roamWelcome() {
  const char t = hangItem;
  return t == 'p' || t == 't' || t == 'f' || t == 'b' || (t == 'd' && roamIn.outfit < 0);
}
static void roamDress() {                          // today's clothes; the show's weather may be using the same variables
  const auto w = ww; const auto f = wwF;
  ShowItem it; hlRead(roamIn, it, LK_BUDDY);
  ww = w; wwF = f;
}
static void roamBegin(uint8_t kind) {
  static uint8_t turn = 0;
  if (!kind) kind = roamVideo ? RV_WATCH : RV_VISIT + turn++ % 3;
  rv.kind = kind; rv.leave = RL_NO; rv.start = millis();
  // stacked, it comes from either side; but on the way up it is always where the clock has the most room
  rv.mirror = roamStacked() ? !roamUp() && (rv.start >> 7 & 1) : roamClockPart() == 1;
  memcpy(roamOut[roamClockPart()], roamClock, CANVAS_BYTES); memcpy(roamOut[!roamClockPart()], roamPic, CANVAS_BYTES);
  roamAt[0] = roamAt[1] = 0; rp.on = false; roamMoved = rv.start;
}
// ---------- What it does: rp for s seconds after the start; false = the visit is over ----------
static bool roamWalk(float &s, float from, float to, float speed) {   // true = on its way; else s = the time since it got there
  const float d = fabsf(to - from) / speed;
  rp.x = lroundf(s < d ? from + (to - from) * s / d : to);
  if (s < d) { rp.walk = true; rp.left = to < from; return true; }
  s -= d; return false;
}
static void roamWave(float s) {                    // looks at what is on, then waves
  if (s < 1) { rp.eyes = BS_WALK_EYES_UP; rp.mouth = BS_WALK_OH; }
  else { rp.eyes = BS_WALK_EYES_HAPPY; rp.mouth = BS_WALK_GRIN; rp.hand = s < 3; }
}
static bool roamFly(float &s, float from, float to) {   // from one floor to the other, on the balloon or with the umbrella
  const float d = fabsf(to - from) / 27, q = budClamp(s / d);
  if (s >= d) { s -= d; rp.y = lroundf(to); return false; }
  rp.y = lroundf(from + (to - from) * q); rp.x += lroundf(1.6f * sinf(s * 2.6f)); rp.air = true; rp.eyes = BS_WALK_EYES_HAPPY; rp.mouth = BS_WALK_GRIN;
  return true;
}
static bool roamFall(float &s, float from, float to) {   // a hop, then down; in rain it glides
  if (roamIn.clothes & HC_UMB) return roamFly(s, from, to);
  const float up = 70, g = 330, d = (up + sqrtf(up * up + 2 * g * (to - from))) / g;
  if (s < d) { const float y = from - up * s + g * s * s / 2; rp.y = lroundf(y); rp.air = true; rp.eyes = y > from ? BS_WALK_EYES_SHUT : BS_WALK_EYES_UP; rp.mouth = BS_WALK_OH; return true; }
  s -= d; rp.y = lroundf(to - (s < 0.3f ? 3 * sinf(PI * s / 0.3f) : 0));
  return false;
}
static void roamBall(float s, int x, int hand, int floor) {   // dribbles it: x = its left, hand = its row in the hand
  const float u = s / 0.56f; const float q = 2 * (u - floorf(u)) - 1;
  rp.ball = true; rp.bx = x; rp.by = lroundf(hand + (floor - hand) * (1 - q * q));
}
static const float RP_IN = -24, RP_PACE = 24;      // just outside; LEDs a second
static bool roamBeside(float s) {                  // next to each other
  const int floor = H - 21;
  rp.y = floor;
  if (rv.kind == RV_RIDE) {
    const float x = RP_IN - 8 + s * 48; if (x > 2 * W + 8) return false;
    const float q = (x - 98) / 40;                 // a jump over the gap
    rp.x = lroundf(x); rp.y = floor - (q > 0 && q < 1 ? lroundf(11 * 4 * q * (1 - q)) : 0);
    rp.ride = true; rp.air = rp.y < floor; rp.eyes = rp.air ? BS_WALK_EYES_HAPPY : BS_WALK_EYES_RIGHT; rp.mouth = BS_WALK_GRIN;
    return true;
  }
  if (rv.kind == RV_BALL) {
    const float t = s, at0 = 35; const int hand = H - 20, low = H - 7;   // (between the date and the news)
    if (roamWalk(s, RP_IN, at0, RP_PACE)) { roamBall(t, rp.x + 21, hand, low); return true; }
    const float far = 2 * W - 7, at = at0 + 21, way = 0.56f * 4, wait = (ceilf((t - s) / 0.56f) * 0.56f - (t - s));   // it leaves when the ball is in its hand
    if (s < wait) { roamBall(t, at, hand, low); return true; }
    s -= wait;
    if (s < 2 * way) {                             // over to the far end, off its edge and back
      roamBall(s, lroundf(s < way ? at + (far - at) * s / way : far - (far - at) * (s - way) / way), hand, low);
      rp.hand = s < 0.4f || s > 2 * way - 0.5f; rp.eyes = s < 0.4f ? BS_WALK_EYES_HAPPY : BS_WALK_EYES_RIGHT; rp.mouth = s < 0.4f ? BS_WALK_GRIN : BS_WALK_OH;
      return true;
    }
    s -= 2 * way;
    if (s < 1.12f) { roamBall(s, at, hand, low); rp.eyes = BS_WALK_EYES_HAPPY; rp.mouth = BS_WALK_GRIN; return true; }
    s -= 1.12f; const float u = s;
    if (!roamWalk(s, at0, RP_IN - 12, RP_PACE)) return false;
    roamBall(u, rp.x - 8 + (u < 0.3f ? lroundf(29 * (1 - u / 0.3f)) : 0), hand, low);   // to its other hand as it turns
    return true;
  }
  const bool watch = rv.kind == RV_WATCH; const float to = watch ? W - 22 : W + 12;
  if (roamWalk(s, RP_IN, to, RP_PACE)) return true;
  if (watch) {
    if (s < 6) { rp.eyes = BS_WALK_EYES_RIGHT; if (s > 2.5f && s < 4) { rp.mouth = BS_WALK_GRIN; rp.y -= lroundf(3 * fabsf(sinf((s - 2.5f) * 2 * PI / 1.5f))); } return true; }
    s -= 6;
  } else { if (s < 4) { roamWave(s); return true; } s -= 4; }
  return roamWalk(s, to, RP_IN, RP_PACE * 1.3f);
}
static bool roamStack(float s) {                   // one above the other
  const bool up = roamUp(), wet = roamIn.clothes & HC_UMB;
  const int here = H - 21 + (up ? H : 0), there = H - 21 + (up ? 0 : H);   // on the clock's floor, on the show's
  rp.y = here;
  if (rv.kind == RV_RIDE) {                        // across the clock, then back across the show
    const float x = RP_IN - 8 + s * 56, len = W + 40; if (x > RP_IN - 8 + 2 * len) return false;
    const bool back = x > RP_IN - 8 + len;
    rp.x = lroundf(back ? W + 8 - (x - (RP_IN - 8 + len)) : x); rp.left = back; if (back) rp.y = there;
    const float q = (rp.x - 38) / 34.f; if (q > 0 && q < 1) rp.y -= lroundf((back ? 9 : 3) * 4 * q * (1 - q));
    rp.ride = true; rp.eyes = q > 0 && q < 1 ? BS_WALK_EYES_HAPPY : BS_WALK_EYES_RIGHT; rp.mouth = BS_WALK_GRIN;
    return true;
  }
  if (rv.kind == RV_BALL) {                        // it stands at the edge, the ball beside it goes to the other panel and back
    const float t = s, at = up ? 95 : 10; const int hand = here + 1, low = here + 14;
    if (roamWalk(s, W + 4, at, RP_PACE)) { roamBall(t, rp.x - 8, hand, low); return true; }
    const float wait = ceilf((t - s) / 0.56f) * 0.56f - (t - s);
    rp.left = true;
    if (s < wait) { roamBall(t, rp.x - 8, hand, low); return true; }
    s -= wait;
    const float once = 1.5f; const int n = s / once;
    if (n < 3) {
      const float u = s - n * once, q = u / once, p = up ? 1 - (2 * q - 1) * (2 * q - 1) : q < 0.5f ? 4 * q * q : 4 * (1 - q) * (1 - q);   // down: falls and bounces back
      rp.ball = true; rp.bx = rp.x - 8; rp.by = lroundf(hand + (up ? 14 - hand : there + 14 - hand) * p);
      rp.hand = q < 0.15f || q > 0.85f; rp.eyes = rp.hand ? BS_WALK_EYES_HAPPY : up ? BS_WALK_EYES_UP : BS_WALK_EYES; rp.mouth = rp.hand ? BS_WALK_GRIN : BS_WALK_OH;
      return true;
    }
    s -= 3 * once; const float u = s;
    if (!roamWalk(s, at, W + 12, RP_PACE)) return false;
    roamBall(u, rp.x + 21 - (u < 0.3f ? lroundf(29 * (1 - u / 0.3f)) : 0), hand, low);
    return true;
  }
  if (rv.kind == RV_WATCH) {
    if (roamWalk(s, RP_IN, 35, RP_PACE)) return true;
    if (s < 5) { if (up && s < 3) rp.eyes = BS_WALK_EYES_UP; else roamWave(s < 1 ? 1 : s - 1); return true; }
    s -= 5; return roamWalk(s, 35, W + 4, RP_PACE * 1.3f);
  }
  const float at = up ? 79 : 5;                    // up: where the clock has the most room
  if (up ? roamWalk(s, RP_IN, at, RP_PACE) : roamWalk(s, W + 4, at, RP_PACE)) return true;
  auto balloon = [&](float t) { if (!wet) rp.air3 = lroundf(34 * (1 - budSmooth(budClamp(t / 0.8f)))); };   // it comes down into its hand
  if (up) {
    if (s < 1) { balloon(s); rp.eyes = BS_WALK_EYES_UP; rp.mouth = BS_WALK_GRIN; return true; }
    s -= 1; balloon(1);
    if (roamFly(s, here, there)) return true;
    rp.air3 = !wet && s < 0.8f ? lroundf(50 * s * s / 0.64f) : 99;   // lets go of it
    if (s < 4) { roamWave(s); return true; }
    s -= 4; rp.air3 = 99;
    if (roamFall(s, there, here)) return true;
    if (s < 0.6f) { rp.eyes = BS_WALK_EYES_HAPPY; rp.mouth = BS_WALK_GRIN; return true; }
    s -= 0.6f; return roamWalk(s, at, W + 4, RP_PACE);
  }
  if (s < 0.7f) { rp.mouth = BS_WALK_OH; return true; }
  s -= 0.7f;
  if (roamFall(s, here, there)) return true;
  if (s < 4) { roamWave(s); if (s > 3) balloon(s - 3); return true; }
  s -= 4; balloon(1);
  if (roamFly(s, there, here)) return true;
  if (s < 0.4f) return true;
  s -= 0.4f; return roamWalk(s, at, RP_IN - 8, RP_PACE);
}
static bool roamPose(uint32_t now) {
  const float s = (now - rv.start) / 1000.0f;
  memset(&rp, 0, sizeof(rp)); rp.on = true; rp.eyes = BS_WALK_EYES; rp.mouth = BS_WALK_SMILE; rp.air3 = 99;
  if (rv.leave) {
    const float t = (now - rv.leaveAt) / 1000.0f;
    rp.x = lroundf(rv.lx); rp.y = lroundf(rv.ly);
    if (rv.leave == RL_WALK) { rp.walk = rp.left = true; rp.eyes = BS_WALK_EYES_RIGHT; rp.x -= lroundf(t * 45); return rp.x > -26; }
    rp.y += lroundf(-70 * t + 165 * t * t); rp.air = true; rp.eyes = BS_WALK_EYES_HAPPY; rp.mouth = BS_WALK_OH;
    return rp.y < wallH() + 12;
  }
  const bool on = roamStacked() ? roamStack(s) : roamBeside(s);
  if (rp.walk) { rp.eyes = BS_WALK_EYES_RIGHT; if (rv.kind != RV_BALL && roamIn.kind <= WX_SUN) rp.mouth = BS_WALK_GRIN; }
  return on;
}
static void roamLeave(uint32_t now) {              // the show brings its own buddy, or something else took the panels
  if (rv.leave) return;
  const bool clock = rp.on && !rp.air && rp.y >= 0 && (roamStacked() ? rp.y / H == roamClockPart() : rp.x < W - 10);
  rv.leave = clock ? RL_WALK : RL_DROP; rv.leaveAt = now; rv.lx = rp.x; rv.ly = rp.y;
}
// ---------- Drawing ----------
static const int RA_X = 54, RA_Y = 33, RA_X0 = 36, RA_X1 = 92;   // where it stands in roamArt (its feet on WW_FLOOR, as everywhere), the columns it may use
static void roamPaint(uint32_t now) {              // the buddy as rp says, and the ball in the corner of roamArt
  PixRow *const cv = canvas; const auto h = hl; const auto w = ww; const bool whole = wwWhole, mask = maskOn; const uint8_t pass = wwPass; const int8_t lean = wwLean;
  canvas = roamArt; maskOn = false; memset(canvas, ROAM_KEY, CANVAS_BYTES);
  hl.n = (now - rv.start) / 40; ww.n = hl.n; ww.light = 1; wwLean = 0; wwWhole = true;
  int y = RA_Y;
  if (rp.ride) {
    ww.toyOn = roamIn.kind == WX_SNOW ? WT_SLED : WT_BOARD; ww.toyV = 1; y -= wpLift();
    for (wwPass = 0; wwPass < 2; wwPass++) wpRide(RA_X, 0);
  }
  if (rp.air3 < 99) for (wwPass = 0; wwPass < 2; wwPass++) {   // the balloon and its string; air3 = how far above its place it is
    const int hx = RA_X + 20, hy = y + 3, bx = hx - 6 + lroundf(1.5f * sinf(hl.n * 0.065f)), by = hy - 9 - rp.air3;
    if (wwPass) for (int i = 0; i < 9; i++) wwDot(hx + (bx - hx) * i / 9, hy - i - rp.air3, 0xC8D2E6);
    wpArt(WM_BALLOON, 9, bx - 4, by - 11);
  }
  hlBuddy(roamIn, RA_X, y, rp.eyes, rp.mouth, rp.walk, rp.air);
  wwWhole = true;
  if (rp.hand || rp.air3 < 20) for (wwPass = 0; wwPass < 2; wwPass++) wwPiece(BS_WALK_HAND, RA_X + (rp.hand && hl.n / 5 & 1 ? 2 : 0), y);
  if (rp.ball) for (wwPass = 0; wwPass < 2; wwPass++) wpArt(WM_BALL[hl.n / 4 & 1], 7, 1, 1);
  canvas = cv; hl = h; ww = w; wwWhole = whole; maskOn = mask; wwPass = pass; wwLean = lean;
}
// Lays w x h LEDs of roamArt from sx, sy over one panel's picture; X, Y = where they are on both panels together.
// On the clock it passes behind what stands above ROAM_BEHIND (the time, the temperature, the sky): roamHidden.
static void roamHidden(int y, bool *hid) {         // row y of the clock: what is lit, its dark edge and the holes in the digits
  memset(hid, 0, W);
  for (int x = 0, last = -99; x < W; x++) {
    bool lit = false; for (int j = std::max(0, y - 1); j <= y + 1 && !lit; j++) { const uint8_t *q = roamClock[j][x]; lit = q[0] | q[1] | q[2]; }
    if (!lit) continue;
    for (int i = x - last <= 12 ? last : std::max(0, x - 1); i <= std::min(W - 1, x + 1); i++) hid[i] = true;
    last = x;
  }
}
static void roamBlit(int part, int sx, int sy, int w, int h, int X, int Y, bool flip) {
  if (rv.mirror) { X = (roamStacked() ? W : 2 * W) - w - X; flip = !flip; }
  if (roamStacked()) Y -= part * H; else X -= part * W;
  const bool clock = part == roamClockPart(); PixRow *const out = roamOut[part];
  const int x0 = std::max(0, -X), x1 = std::min(w, W - X);
  if (x0 >= x1) return;
  for (int r = std::max(0, -Y); r < h && Y + r < H; r++) {
    const int y = Y + r; const uint8_t *src = roamArt[sy + r][0]; bool any = false, hid[W];
    const bool behind = clock && y < ROAM_BEHIND; if (behind) roamHidden(y, hid);
    for (int c = x0; c < x1; c++) {
      const uint8_t *s = src + (sx + (flip ? w - 1 - c : c)) * 3;
      if (s[0] == ROAM_KEY && s[1] == ROAM_KEY && s[2] == ROAM_KEY) continue;
      const int x = X + c;
      if (behind && hid[x]) continue;
      uint8_t *d = out[y][x]; d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; any = true;
    }
    if (any) roamAt[part] |= 1ULL << y;
  }
}
// Puts the buddy into one panel's picture, at the place rp says; the rows it was or is in.
static uint64_t roamBlend(int part) {
  const uint64_t was = roamAt[part]; const PixRow *clean = part == roamClockPart() ? roamClock : roamPic;
  for (int y = 0; y < H; y++) if (was >> y & 1) memcpy(roamOut[part][y], clean[y], sizeof(PixRow));
  roamAt[part] = 0;
  if (rv.kind && rp.on && !noBuddy) {
    if (rp.ball) roamBlit(part, 0, 0, 9, 9, rp.bx - 1, rp.by - 1, false);
    // its body stays where it is when it turns around: it is 20 LEDs wide, the columns around it are not the same on both sides
    const int l = RA_X - RA_X0, r = RA_X1 - RA_X - 20;
    roamBlit(part, RA_X0, 0, RA_X1 - RA_X0, WW_FLOOR, rp.x - (rp.left ? r : l), rp.y - RA_Y, rp.left);
  }
  return was | roamAt[part];
}
// ---------- Its place in the show ----------
// The visit is over at once, whatever it was doing: the rows it was in are sent again without it.
static void roamOff() {
  if (!rv.kind) return;
  rv.kind = RV_NONE; roamBack |= roamAt[roamClockPart()]; roamDue |= roamBlend(!roamClockPart());
  roamAt[0] = roamAt[1] = 0; rv.next = millis() + 60000;
}
// pushCanvas: the show's picture (rgb) on its way to the panel, with the buddy if it is there now. changed = the rows to send.
const uint8_t *roamShow(const uint8_t *rgb, uint64_t &changed) {
  if (!roamArt) { if (!roamAlloc()) return rgb; changed = ~0ULL; }
  if (recvBusy()) roamOff();                       // a new show comes in: its strip has this panel's floor
  const int part = !roamClockPart(); const bool here = rv.kind || roamDue;
  for (int y = 0; y < H; y++) if (changed >> y & 1) { const uint8_t *row = rgb + y * sizeof(PixRow); memcpy(roamPic[y], row, sizeof(PixRow)); if (here) memcpy(roamOut[part][y], row, sizeof(PixRow)); }
  roamShown = millis(); roamRoom += roamLeft - roamRoom / 64; roamLeft = 0;   // (in 1/64 ms, over the last 64 or so)
  if (!here) return rgb;
  if (rv.kind) roamBlend(part);                    // (over the new rows; the others are as they were)
  changed |= roamDue; roamDue = 0;
  return (const uint8_t *)roamOut[part];
}
// sideDraw: these rows of the clock are new. The rows next to them that change with them (the dark edge behind the digits).
static uint64_t roamClockNew(uint64_t rows) {
  if (!rv.kind || !rows) return 0;
  const int part = roamClockPart();
  for (int y = 0; y < H; y++) if (rows >> y & 1) memcpy(roamOut[part][y], roamClock[y], sizeof(PixRow));
  return roamBlend(part) & (rows << 1 | rows >> 1);
}
static const PixRow *roamClockOut() { return rv.kind ? roamOut[roamClockPart()] : roamClock; }
// Starts, moves and ends a visit; left: ms until the show's next frame. The clock's rows that have to be sent again.
static uint64_t roamStep(int32_t left) {
  const uint32_t now = millis();
  if (!roamArt || !roamClock || !shownValid) return 0;
  if (recvBusy()) roamOff();
  if (roamBack) { const uint64_t rows = roamBack; roamBack = 0; return rows; }
  if (recvBusy()) return 0;                        // no visit while a new show comes in (xstrip.ino)
  if (!rv.next) rv.next = now + 30000;
  if (!rv.kind) {
    if ((!rv.wish && ((int32_t)(now - rv.next) < 0 || (left < 100 && roamRoom < 640))) || noBuddy || left <= (int32_t)roamCost + 1) return 0;
    roamDress();
    const bool night = roamIn.sleep || nightNow;
    if (rv.wish && !roamWelcome()) return 0;       // a test waits for the next picture
    if (!rv.wish && (night || !roamWelcome())) { rv.next = now + 5000; return 0; }
    if (rv.wish) roamIn.sleep = false;
    roamBegin(rv.wish == 9 ? 0 : rv.wish); rv.wish = 0;
  } else if (now - roamMoved < 40 || (left <= (int32_t)roamCost + 1 && now - roamMoved < 1000)) return 0;
  static uint8_t slow = 0;                         // steps in a row that had to wait long: a show with little time left
  slow = now - roamMoved > 140 ? slow + 1 : 0;
  if (!roamWelcome() || slow > 4) { roamLeave(now); slow = 0; }
  roamMoved = now;
  const bool on = !noBuddy && roamPose(now);
  if (on) roamPaint(now); else rp.on = false;
  roamDue |= roamBlend(!roamClockPart());
  const uint64_t rows = roamBlend(roamClockPart());
  if (!on) { rv.kind = RV_NONE; rv.next = now + 150000 + now % 90000; }   // back in 2.5 to 4 minutes
  roamCost = std::max<uint32_t>(millis() - now, roamCost - (roamCost > 2));
  return rows;
}
// Something else is drawn on the panels (sideLeave, SideKeep): no visit now, and none in the first minute after it.
static void roamGone() {
  rv.kind = RV_NONE; roamAt[0] = roamAt[1] = roamDue = roamBack = 0;
  if ((int32_t)(rv.next - millis()) < 60000) rv.next = millis() + 60000;
}
static void roamAsk(int k) { if (sideOn()) { roamOff(); rv.wish = k == 113 ? RV_WATCH : k == 110 ? RV_VISIT : k == 111 ? RV_RIDE : RV_BALL; } }
#endif
