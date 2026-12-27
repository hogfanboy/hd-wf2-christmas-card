// ---------- One P5 panel (64x32 LEDs): the weather buddy walks the 12 hours ----------
// The same walk as on the big panel (wxwalk.ino: its steps, clothes, little games and rules; positions there are for 128
// columns, swPos turns them into ours), drawn by hand for this size: the buddy is 11 LEDs wide, every picture one letter
// per LED. Rows: temperatures 0-6, sky 8-13, buddy 14-25 (its hat or umbrella from 10), rain bars 19-25, hours 27-31.
static const int SW_TOP = 8, SW_FLOOR = 26;       // the scene's first row, the row under the feet and the bars
static float swPos(float x) { return wwF.soon ? x / 2 : 6 + (x - wgX(0)) * 52 / (wgX(4) - wgX(0)); }
static int swEdge(int h) { return h <= 0 ? 0 : h >= wwF.n ? 64 : wwF.soon ? h * 64 / wwF.n : (int)lroundf(swPos((wwX(h - 1) + wwX(std::min(h, 12))) / 2)); }
static uint32_t swInk(char c) {
  uint32_t own; if (bpInk(c, own)) return own;     // another buddy (bud_pack.h)
  switch (c) {
    case '1': return 0xFFE678; case '2': return 0xFFC828; case '3': return 0xE1910F;                                   // body: lit, plain, shaded
    case 'H': return 0xFFB41E; case 'k': return 0x000000; case 'w': return 0xFFFFFF; case 's': return 0x96A0C8;
    case 'm': return 0x82001E; case 't': return 0xFF6E8C; case 'p': return 0xFF7850; case 'c': return 0x82BEF0;       // mouth, tongue, cheeks
    case 'R': return 0xFF1E28; case 'T': return 0x14C8B4; case 'G': return 0x1EBE3C; case 'V': return 0xA03CFF; case 'B': return 0x3278FF;
    case 'P': return 0xFF50B4; case 'K': return 0x78788C; case 'y': return 0xFFDC32; case 'o': return 0xFF6E14; case 'b': return 0x96501E;
    case 'f': return 0x280F5A; case 'u': return 0xC846DC; case 'g': return 0xA0A0B4; case 'D': return 0xFF9614; case 'd': return 0xD26400;   // (its feet)
  }
  return 0;
}
static bool swAll = false;                        // anywhere on the picture, not only in the small walk's rows (xstocks.ino, xsmclock.ino)
static void swDot(int x, int y, uint32_t c) { if (swAll) { if ((unsigned)x < (unsigned)W && (unsigned)y < (unsigned)H) px(x, y, c); } else if ((unsigned)x < 64u && y >= SW_TOP && y < SW_FLOOR) px(x, y, c); }
static void swPut(int x, int y, uint32_t c, bool buddy, float light) {   // like wwPut: first a black edge, then the colors
  if (noBuddy) return;
  if (buddy && wwLean) x += (SW_FLOOR - y) * wwLean / 16;   // (the wind screen)
  if (swAll ? (unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H : (unsigned)x >= 64u || y < SW_TOP || y >= SW_FLOOR) return;
  if (wwPass) { px(x, y, mix(0, c, light)); return; }
  for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) swDot(x + i, y + j, 0);
  if (buddy && y < wwTopRow[x]) wwTopRow[x] = y;
}
static uint16_t swKey(const SmArt &a);
static void swArt(const SmArt &a, int x, int y, int cols = 99) {
  if (const BpSmall *o = bpMem ? bpSmall(swKey(a)) : nullptr) {   // another buddy's picture, placed from the same spot
    const char *d = (const char *)bpMem + o->at;
    for (int i = 0; d[i]; i++) if (d[i] != '.' && i % o->w < cols) swPut(x + o->dx + i % o->w, y + o->dy + i / o->w, swInk(d[i]), true, ww.light);
    return;
  }
  for (int i = 0; a.d[i]; i++) if (a.d[i] != '.' && i % a.w < cols) swPut(x + i % a.w, y + i / a.w, swInk(a.d[i]), true, ww.light);
}
static void swToss(const SmArt &a, float on, int x, int y) {   // on its way over the shoulder, like wwToss
  if (on < 0.03f) return;
  float q = 1 - on;
  swArt(a, x - lroundf(13 * q), y + lroundf(10 * q * q - 6 * sinf(PI * std::min(1.f, q * 1.15f))));
}
static const SmArt SW_BODY = {11, "...12222..." ".111222222." ".112222222." "11222222223" "12222222223" "22222222233" "22222222233" ".222222333." ".222233333." "...33333..."};
static const SmArt SW_TOP_ = {1, ""};             // what a hat would hide: nothing on the golden buddy
static const SmArt SW_EYES = {7, "wk...wk" "kk...kk" "kk...kk"}, SW_EYES_UP = {7, "wk...wk" "kk...kk"}, SW_BLINK = {7, "kk...kk"},
  SW_HAPPY = {9, ".k.....k." "k.k...k.k"}, SW_SHUT = {9, "kk.....kk" "..k...k.." "kk.....kk"};
static const SmArt SW_SMILE = {5, "m...m" ".mmm."}, SW_GRIN = {5, "mmmmm" ".ttt."}, SW_OH = {3, "mmm" "mmm"}, SW_WAVY = {5, "m.m.m" ".m.m."}, SW_WHISTLE = {2, "mm" "mm"};
static const SmArt SW_SHADES = {11, "fffffffffff" "fuVVf.fuVVf" ".fff...fff."}, SW_BAND = {9, "RwRRRRRRR" "RRRRRRRRR"};
static const SmArt SW_HAT = {11, "....www...." "...RRRRR..." ".RRRRRRRRR." ".RRRRRRRRR." "wwwwwwwwwww"};
static const SmArt SW_MUFFS = {15, "....TTTTTTT...." "..TTT.....TTT.." ".TT.........TT." "wwT.........Tww" "www.........www" "www.........www" ".ss.........ss."};
static const SmArt SW_SCARF = {11, ".TTTTTTTTT." "..TTTTTTT.."}, SW_TAIL = {2, "TT" "TT" "w."}, SW_TAIL_UP = {3, ".TT" "TT." "w.."};
static const SmArt SW_UMB = {15, ".....TwwwT....." "...TTwwwwwTT..." ".wTTTwwwwwTTTw." "wwTTTwwwwwTTTww" ".............g." ".............g." ".............g." ".............g." "............HH." "............HH."};
static const SmArt SW_UMB_HALF = {7, "...T..." ".TTwTT." "TTTwTTT" "...g..." "...g..." "...g..." "..HH..." "..HH..."}, SW_UMB_SHUT = {2, "TT" "Tw" "Tw" "TT" ".g" "HH" "HH"};
static const SmArt SW_CAP = {14, ".....BBBBBB..." "...wwwwwwwwww." "..BBBBBBBBBBB." ".ww.BBBBBBBBB." ".w.wwwwwwwwwww" "yy............"};
static const SmArt SW_PHONES = {15, "....KKKKKKK...." "..KKK.....KKK.." ".KK.........KK." "RRK.........KRR" "RRR.........RRR" "RRR.........RRR" ".RR.........RR."};
static const SmArt SW_MASK = {9, "wwwwwwwww" "swwwwwwws" ".swwwwws." "..sssss.."};
static const SmArt SW_LAMP = {4, "HH.." ".RRR" ".ywy" ".yoy" ".RRR"}, SW_HAND = {3, ".HH" "HHH" "H.."};
// The day's hat, in the order of HO_*, with the place of its top left LED from the body's. All fit under the umbrella.
static const struct { SmArt a; int8_t x, y; } SW_HOL[HO_COUNT] = {
  {{13, "....RRRR....." "..RRRRRRRR..." ".RRRRRRRRRRR." ".RRRRRRRRRRww" "wwwwwwwwwwwww" "wwwwwwwwwww.."}, 0, -4},
  {{5, "..y.." ".PPP." ".BBB." "PPPPP" "BBBBB"}, 3, -4}, {{5, "..w.." ".yyy." ".VVV." "yyyyy" "VVVVV"}, 3, -4},
  {{11, "..RwRwRwR.." "..RwRwRwR.." "..BwBwBwB.." "..BBBBBBB.." "wwwwwwwwwww"}, 0, -3},
  {{13, "......VV....." ".....VVV....." "....VVVVV...." "....GGyGG...." "VVVVVVVVVVVVV"}, -1, -4},
  {{9, "R.R...R.R" "RRR...RRR" ".R.....R." ".y.....y." "RRRRRRRRR"}, 1, -3},
  {{11, "..GGGGGGG.." "..GGGGGGG.." "..GGyyyGG.." "..GGyGyGG.." "GGGGGGGGGGG"}, 0, -3},
  {{9, ".w.....w." "wPw...wPw" "wPw...wPw" "wPw...wPw" ".w.....w."}, 1, -4},
  {{11, "..KKKKKKK.." "..KKKKKKK.." "..wwyyyww.." "KKKKKKKKKKK"}, 0, -2},
  {{7, "BB...BB" "BBBwBBB" "BB...BB"}, 2, 8},
};
// The pictures another buddy can bring, by name (tools/make-buddy.py SMALL).
static uint16_t swKey(const SmArt &a) {
  static const struct { const SmArt *a; const char *name; } ALL[] = {
    {&SW_BODY, "BODY"}, {&SW_TOP_, "TOP"}, {&SW_EYES, "EYES"}, {&SW_EYES_UP, "EYES_UP"}, {&SW_BLINK, "BLINK"}, {&SW_HAPPY, "HAPPY"}, {&SW_SHUT, "SHUT"},
    {&SW_SMILE, "SMILE"}, {&SW_GRIN, "GRIN"}, {&SW_OH, "OH"}, {&SW_WAVY, "WAVY"}, {&SW_WHISTLE, "WHISTLE"}, {&SW_SHADES, "SHADES"}, {&SW_BAND, "BAND"},
    {&SW_HAT, "HAT"}, {&SW_MUFFS, "MUFFS"}, {&SW_SCARF, "SCARF"}, {&SW_TAIL, "TAIL"}, {&SW_TAIL_UP, "TAIL_UP"}, {&SW_UMB, "UMB"}, {&SW_UMB_HALF, "UMB_HALF"},
    {&SW_UMB_SHUT, "UMB_SHUT"}, {&SW_MASK, "MASK"}, {&SW_LAMP, "LAMP"}, {&SW_HAND, "HAND"}, {&SW_CAP, "CAP"}, {&SW_PHONES, "PHONES"}};
  static const char *const HOL[HO_COUNT] = {"XMAS", "BDAY", "NEWYEAR", "FLAG", "HALLOWEEN", "HEART", "STPAT", "EASTER", "THANKS", "FATHERS"};
  for (auto &k : ALL) if (k.a == &a) return bpKey(k.name);
  for (int i = 0; i < HO_COUNT; i++) if (&SW_HOL[i].a == &a) return bpKey(HOL[i]);
  return 0;                                        // (a toy: the same for every buddy)
}
static void swBuddyDraw(int x, int y) {          // x, y = the body's top left; the poses are wwBuddyDraw's
  const float *v = ww.val; bool air = wwAir() || ww.hop > 10, ride = wpRides() && ww.toyV > 0.5f, walk = !air && !ride && ww.phase != WW_START && ww.phase != WW_PLAY;
  int k = ww.sky & 15, step = walk ? (int)((ww.x + 16) / 5) & 1 : 0;
  bool cold = v[WC_SCARF] > 0.5f && k != WX_SNOW, hot = v[WC_BAND] > 0.5f;
  spRide(x, SW_FLOOR - 12 - spLift() - y);
  for (int f = 0; f < 2; f++) for (int i = 0; i < 3; i++) {
    int fx = walk ? (f ? (step ? 7 : 5) : (step ? 1 : 3)) : (f ? 6 : 2);
    bool up = walk && (f == 0) == (step == 1);
    if (f && ww.kicked && !air) { fx = 8; up = true; }
    if (v[WC_UMB] > 0.5f) { if (!i) smBoot(x + fx, y + 9, up); continue; }
    for (int r = 0; r < (up ? 1 : 2); r++) swPut(x + fx + i, y + 10 + r, swInk(r == (up ? 0 : 1) ? 'd' : 'D'), true, ww.light);
  }
  if (walk && (int)((ww.x + 16) / 5) & 1) y--;
  swArt(SW_BODY, x, y);
  if (wwBare()) swArt(SW_TOP_, x, y);
  if (v[WC_MUFFS] < 0.5f) { swPut(x + 1, y + 6, swInk(cold ? 'c' : 'p'), true, ww.light); if (!bpReach(true)) swPut(x + 9, y + 6, swInk(cold ? 'c' : 'p'), true, ww.light); }
  enum { E_OPEN, E_UP, E_BLINK, E_HAPPY, E_SHUT };
  int eyes = E_OPEN; const SmArt *mouth = &SW_SMILE;
  if (wwAsleep()) { eyes = E_BLINK; mouth = ww.nap % 50 < 25 ? &SW_SMILE : &SW_OH; }
  else if (ww.len && ww.cj * 2 < ww.len) { eyes = ww.cj < ww.len * 0.3f ? E_UP : E_OPEN; mouth = &SW_OH; }
  else if (ww.cough) { eyes = E_SHUT; mouth = &SW_OH; }
  else if (ww.sniff) { eyes = E_BLINK; mouth = ww.sniff < 22 ? &SW_SMILE : &SW_WHISTLE; }
  else if (ww.phase == WW_DRIP) { eyes = ww.j < 9 ? E_OPEN : ww.j < 12 ? E_SHUT : E_UP; mouth = ww.j < 9 ? &SW_WHISTLE : &SW_OH; }   // plonk, the first drop
  else if (ww.phase == WW_CATCH) { eyes = ww.j < 28 ? E_UP : E_HAPPY; mouth = &SW_GRIN; }   // a flake on its tongue
  else if ((ww.phase == WW_PLAY && ww.j > 6) || (ww.phase == WW_END && ww.j > 7) || ww.phase == WW_LEAVE || ww.wv || ww.hop) { eyes = E_HAPPY; mouth = &SW_GRIN; }
  else if (air) { eyes = E_UP; mouth = &SW_OH; }
  else if (k == WX_STORM && ww.zap > 12 && ww.zap < 22) { eyes = E_SHUT; mouth = &SW_WAVY; }
  else {
    if (ww.n % 70 < 4) eyes = E_BLINK;
    mouth = wwWhistles() && v[WC_PHONES] < 0.5f ? &SW_WHISTLE : hot ? &SW_GRIN : cold ? (ww.n % 50 < 25 ? &SW_WAVY : &SW_SMILE) : ww.sky == WX_SUN || k == WX_SNOW ? &SW_GRIN : &SW_SMILE;
    if (v[WC_PHONES] > 0.9f) { mouth = &SW_GRIN; if (ww.n % 40 < 20) eyes = E_HAPPY; }
    spFace(eyes, mouth);
  }
  int look = walk || ride ? 1 : 0;                         // walking, it looks ahead
  if (v[WC_SHADES] < 1.7f || eyes == E_BLINK) swArt(eyes == E_UP ? SW_EYES_UP : eyes == E_BLINK ? SW_BLINK : eyes == E_HAPPY ? SW_HAPPY : eyes == E_SHUT ? SW_SHUT : SW_EYES,
    x + (eyes >= E_HAPPY ? 1 : 2 + look), y + (eyes == E_BLINK ? 4 : 2));
  swArt(*mouth, x + (mouth == &SW_WHISTLE ? 6 : mouth == &SW_OH ? 4 : 3) + (mouth == &SW_WHISTLE ? 0 : look), y + 6);
  swToss(SW_MASK, v[WC_MASK], x + 1, y + 5);
  if (v[WC_SCARF] > 0.05f) { swArt(SW_SCARF, x, y + 8, lroundf(v[WC_SCARF] * 11)); if (wwBlown) ; else if (walk && (ww.n / 5) & 1) swArt(SW_TAIL_UP, x - 2, y + 7); else swArt(SW_TAIL, x - 1, y + 8); }
  swToss(SW_BAND, v[WC_BAND], x + 1, y);
  swToss(SW_MUFFS, v[WC_MUFFS], x - 2, y - 1);
  swToss(SW_HAT, v[WC_HAT], x, y - 3);
  swToss(SW_CAP, v[WC_CAP], x - 3, y - 3);
  swToss(SW_PHONES, v[WC_PHONES], x - 2, y - 1);
  if (ww.hat != HO_FATHERS || !v[WC_SCARF]) swToss(SW_HOL[ww.hat].a, v[WC_HOL], x + SW_HOL[ww.hat].x, y + SW_HOL[ww.hat].y);
  float s = v[WC_SHADES];
  if (s >= 1) swArt(SW_SHADES, x, y + 2 - lroundf(2 * (2 - s))); else swToss(SW_SHADES, s, x, y);
  swToss(SW_LAMP, v[WC_LAMP], x + 10, y + 5);
  spHand(x, y);
  if (ww.wv) swArt(SW_HAND, x + 10 + (ww.wv / 5 & 1), y + (ww.wv < 3 || ww.wv > 31 ? 4 : 1));
  float u = v[WC_UMB];
  if (u > 0.12f) { if (u < 0.4f) swArt(SW_UMB_SHUT, x + 10, y - 1); else if (u < 0.8f) swArt(SW_UMB_HALF, x + 8, y - 2); else swArt(SW_UMB, x - 2, y - 4); }
}
static void swDogDraw(int hop) {                 // the dog and its hour (option dog)
  static const SmArt DOG[2] = {{11, "......baa.." "a.....bakaa" "a.....aaaak" ".aaaaaRaww." ".aaaaaaaw.." ".a.a...a.a." ".w.w...w.w."}, {11, "......baa.." ".a....bakaa" "a.....aaaak" ".aaaaaRaww." ".aaaaaaaw.." "..aa...aa.." "..ww...ww.."}};
  bool go = ww.trot || (ww.lead && ww.phase == WW_WALK);
  const SmArt &a = DOG[(go || ww.n % 50 < 22) && ww.n / 4 & 1];
  int gx = lroundf(swPos(ww.dog));
  for (int i = 0; a.d[i]; i++) if (a.d[i] != '.') {
    char ch = a.d[i];
    swPut(gx + (i % 11 - 5) * ww.face, SW_FLOOR - 7 + i / 11 - hop, ch == 'a' ? 0xF0A55A : ch == 'w' ? 0xFFF2DC : swInk(ch), false, 1);
  }
  String t = wgHour(ww.best);
  if (t == "NOW") return;
  int w = -1;
  for (unsigned i = 0; i < t.length(); i++) w += smTinyChar(t[i], 0, 0, 0, false);
  int x = constrain(gx - w / 2, 1, 63 - w);
  if (!wwPass) { for (int j = 12; j < 19; j++) for (int i = -1; i <= w; i++) swDot(x + i, j, 0); return; }
  for (unsigned i = 0; i < t.length(); i++) x += smTinyChar(t[i], x, 13, 0xFFE15A, true);
}

// ---------- Sky, bars, weather ----------
static uint32_t swTone(int k, bool day) {         // the lit color of the clouds over an hour
  static const uint32_t C[] = {0xF0F4FF, 0xF0F4FF, 0xD2DCF0, 0xAAB4C3, 0x8C9BBE, 0xE6F0FF, 0x5F648C};
  return mix(0, C[k == WX_STORM && wwFlash() ? WX_SNOW : k], day ? 1 : 0.65f);
}
static const SmArt SW_CLOUD[3] = {{13, "....####....." "..#######.##." ".###########." "#############" ".-----------."}, {9, "...###..." ".######.." "#########" ".-------."}, {7, "..##..." ".#####." "#######" ".-----."}};
static const uint32_t XS_SMOKE[] = {0, 0, 0xBE9664, 0xB97D6E, 0x9B73AF, 0x9B5A6E};   // the air screen: smoke in each level's color
static void swCloud(int id, int x0, int y0, float dim, int a, int b) {   // only over columns a..b-1
  const SmArt &s = SW_CLOUD[id]; int h = 0;
  for (int i = 0; s.d[i]; i++) {
    int x = x0 + i % s.w;
    if (s.d[i] == '.' || x < a || x >= b || (unsigned)x >= 64u) continue;
    for (h = 0; h < wwLast() && x >= swEdge(h + 1);) h++;
    swDot(x, y0 + i / s.w, mix(0, wwF.air ? XS_SMOKE[wwF.lvl[h]] : swTone(ww.kind[h] & 15, wwF.day[h]), dim * (s.d[i] == '-' ? 0.45f : 1)));
  }
}
static void swSun(int cx, int cy, bool sun, bool rays) {
  for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) if (x * x + y * y < 8) swDot(cx + x, cy + y, sun ? (x + y < -1 ? 0xFFF08C : 0xFFC31E) : (x == 1 && y == 0) || (x == -1 && y == 1) ? 0x8C7D5A : 0xFFF0BE);
  static const int8_t R[6][2] = {{-4, 0}, {-3, 3}, {3, 3}, {4, 0}, {3, -2}, {-3, -2}};
  if (rays) for (int i = 0; i < 6; i++) {
    swDot(cx + R[i][0], cy + R[i][1], 0xFFA000);
    if ((ww.n / 12 + i) & 1 && i % 3 == 0) swDot(cx + R[i][0] * 5 / 4, cy, 0xFFA000);
  }
}
static void swSky() {
  float t = ww.n * 0.04f;
  for (int pass = 0; pass < 2; pass++) for (int h = 0; h < wwF.n;) {   // stretches of the same sky, like wwSky
    int k = ww.kind[h], e = h + 1; bool bank = wwBank(k);
    while (e < wwF.n && (bank ? wwBank(ww.kind[e]) : ww.kind[e] == k)) e++;
    int a = swEdge(h), b = swEdge(e), mid = (a + b) / 2, from = h;
    h = e;
    if (bank != !pass) continue;
    if (k >= WW_NIGHT) for (int i = 0; i < 10; i++) {
      int x = 2 + i * 6 + (i * 5) % 4; uint8_t v = 60 + sin8(ww.n * 3 + i * 51) * 6 / 10;
      if (x >= a && x < b) swDot(x, 8 + (i * 7) % 11, v << 16 | v << 8 | v);
    }
    if (bank && b - a < 13) { int id = b - a > 7 ? 1 : 2; swCloud(id, constrain(mid - SW_CLOUD[id].w / 2, 0, 64 - SW_CLOUD[id].w), 9, 1, 0, 64); }
    else if (bank && wwF.soon) swRainClouds(a, b);
    else if (bank) {
      static const uint8_t BACK[][3] = {{1, 9, 8}, {2, 30, 9}, {1, 48, 8}}, FRONT[][3] = {{0, 0, 9}, {2, 16, 8}, {1, 26, 10}, {0, 38, 8}, {2, 55, 10}};
      auto layer = [&](const uint8_t (*L)[3], int n, int len, float speed, float dim) {
        int off = (int)(t * speed) % len;
        for (int i = 0; i < n; i++) for (int x = (L[i][1] + off) % len - len; x < 64; x += len) swCloud(L[i][0], x, L[i][2], dim, a, b);
      };
      layer(BACK, 3, 73, 0.6f, 0.4f);
      layer(FRONT, 5, 67, 1.4f, 1);
    } else if ((k & 15) == WX_SUN) swSun(constrain(wwF.soon ? (from ? 64 : 0) : (int)lroundf(swPos(ww.x)), std::min(mid, a + 4), std::max(mid, b - 5)), 10, k == WX_SUN, k == WX_SUN);
    else {
      int n = std::max(1, (b - a + 4) / 14);
      int clear = k == WX_PARTLY ? WX_SUN : WX_SUN + WW_NIGHT;                    // right next to a clear hour: just the cloud
      bool lit = (from && ww.kind[from - 1] == clear) || (e < wwF.n && ww.kind[e] == clear);
      for (int i = 0; i < n; i++) {
        int c = a + (b - a) * (2 * i + 1) / (2 * n);
        if (!lit || (k == WX_PARTLY && b - a > 11)) swSun(c - 2, 10, k == WX_PARTLY, false);
        swCloud(2, c - 2 + (int)lroundf(sinf(t * 0.7f + i * 2.1f + a)), 10, 1, 0, 64);
      }
    }
  }
}
static int swBar(int h) { return wwF.soon ? (wwF.bar[h] + 1) / 2 : (int)lroundf(wwF.pop[h] * 0.06f); }
static int swBarTop(int h) { return SW_FLOOR - 1 - swBar(h) - (ww.snowy[h] ? 1 : 0); }
static void swBars() {
  int side = wwF.soon ? 0 : 2;
  for (int h = 0; h < wwF.n; h++) for (int x = std::max(side, swEdge(h)); x < std::min(64 - side, swEdge(h + 1) - 1); x++) {
    int b = swBar(h);
    for (int y = SW_FLOOR - 1 - b; y < SW_FLOOR; y++) px(x, y, !b ? SM_NORAIN : wwF.soon ? wsColor(h) : smRainColor(wwF.pop[h]));
    if (ww.snowy[h]) px(x, SW_FLOOR - 2 - b, 0xFFFFFF);
  }
}
static void swFog() {                            // behind the buddy: its face is too small to look through fog
  for (int h = 0; h < wwF.n; h++) if (ww.kind[h] == WX_FOG) for (int i = 0; i < 4; i++) for (int x = swEdge(h); x < swEdge(h + 1); x++)
    if ((x + (int)(3 * sinf(ww.n * 0.028f + i * 1.7f)) + i * 5 + 64) % 11 < 8) budPx(x, 14 + i * 3, 0x8C96A8, 0.45f);
}
static void swWeather() {
  float t = ww.n * 0.04f;
  for (int h = 0; h < wwF.n; h++) {
    int k = ww.kind[h], a = swEdge(h), b = swEdge(h + 1);
    for (int x = a; x < b; x++) {
      int top = std::min<int>(wwTopRow[x], swBarTop(h)), seed = (x * x * 7 + x * 31 + 5) % 23;
      if ((k == WX_RAIN && (wwF.lvl[h] ? x % 2 : x % 3 == 1)) || (k == WX_STORM && x % 2)) {
        int y = 13 + (int)fmodf(t * (13 + seed % 5) + seed * 2.7f, 14);
        if (y < top) { swDot(x, y, 0x82C8FF); if (y > 13) swDot(x, y - 1, 0x2A64D2); }
        else if (y - top < 2) { swDot(x - 1, top - 1, 0xA0D2FF); swDot(x + 1, top - 1, 0xA0D2FF); }
      }
      if (k == WX_SNOW && x % 2) { int y = 13 + (int)fmodf(t * (3 + seed % 3) + seed * 2.9f, 13); if (y < top) swDot(x + ((int)(t * 1.4f + seed) & 1), y, 0xFFFFFF); }
    }
    if (k == WX_STORM && wwFlash() && (h == 0 || ww.kind[h - 1] != WX_STORM)) {
      int e = h; while (e < wwLast() && ww.kind[e + 1] == WX_STORM) e++;
      static const int8_t BOLT[] = {1, 0, 0, -1, 1, 0, 0, -1, -1};
      int x = a + 2 + (ww.bolt * 7) % std::max(1, swEdge(e + 1) - a - 3);
      for (int i = 0; i < 9; i++) for (int d = 0; d < 2; d++) if (12 + i < std::min<int>(swBarTop(h), wwTopRow[constrain(x + BOLT[i] + d, 0, 63)])) swDot(x + BOLT[i] + d, 12 + i, d ? 0xFFC828 : 0xFFF7AA);
    }
  }
}
static void swBallDraw() {                       // the leaf or snowball
  static const char *const LEAF[] = {".r..rrroorrr..b.", "..r.rrr.brrr..o.", ".b..rrroorrr..r.", ".o..rrrb.rrr.r.."}, *const SNOW = ".ww.wwwwwwws.ss.";
  if (!ww.ball) return;
  const char *a = ww.snowball ? SNOW : LEAF[ww.turn & 3];
  bool warm = wwF.t[wwHour()] >= (wxF() ? 65 : 18);
  int x = lroundf(swPos(ww.bx)) - 2, y = SW_FLOOR - 4 - lroundf(ww.by * 0.55f);
  for (int i = 0; i < 16; i++) if (a[i] != '.') swPut(x + i % 4, y + i / 4, ww.snowball || a[i] == 'b' ? swInk(a[i]) : a[i] == 'r' ? (warm ? 0x28BE3C : 0xFF6414) : warm ? 0xA0F050 : 0xFFC832, false, 1);
}
static void swZs(int bx) {                       // asleep: like wwZs
  for (int i = 0; i < 2; i++) if (ww.nap > i * 30) {
    int q = (ww.nap - i * 30) % 60, n = 4, x = std::max(0, bx - 5 - q / 5), y = SW_FLOOR - 13 - q / 11;
    for (int r = 0; r < n; r++) for (int c = 0; c < n; c++) if (!r || r == n - 1 || c == n - 1 - r) swPut(x + c, y + r, 0xB4C8FF, false, 1);
  }
}
static void swNotes(int bx) {                    // whistling
  for (int i = 0; i < 2; i++) {
    static const uint32_t C[] = {0xFFDC32, 0x3CDCFF, 0xFF6EC8};
    int n = ww.n + i * 16, q = n % 32, X = bx + 7 + (q / 8 & 1) + i, Y = SW_FLOOR - 8 - q / 3; uint32_t c = C[n / 32 % 3];
    if (q < 28) { swDot(X + 1, Y, c); swDot(X + 2, Y, c); swDot(X + 1, Y + 1, c); swDot(X, Y + 2, c); swDot(X + 1, Y + 2, c); }
  }
}
static void swScene() {
  memset(wwTopRow, 99, sizeof(wwTopRow));
  if (noBuddy) return;
  int bx = lroundf(swPos(ww.x)), k = ww.sky; float light = ww.light, t = ww.n * 0.04f;
  bool cheer = wwParty() && !wwAsleep();
  auto hop = [&](float shift) { return (ww.phase == WW_PLAY || cheer) && ww.j > 6 && ww.j < 40 ? (int)lroundf(1.4f * fabsf(sinf(PI * ww.j * 0.1f + shift))) : 0; };
  int x = bx - 5, y = SW_FLOOR - 12 - hop(0) - spLift();
  if (wwAir()) y -= lroundf(3.4f * sinf(PI * ww.zap / 13));
  if (ww.hop > 10) y -= lroundf((wpRides() ? 2 : 4) * sinf(PI * (ww.hop - 10) / 14));   // (room for its hat)
  if (k == WX_STORM && wwFlash()) ww.light = 1;
  if (ww.best >= 0) for (wwPass = 0; wwPass < 2; wwPass++) swDogDraw(hop(1.2f));
  for (wwPass = 0; wwPass < 2; wwPass++) swBallDraw();
  for (wwPass = 0; wwPass < 2; wwPass++) swZs(bx);
  for (wwPass = 0; wwPass < 2; wwPass++) spBehind(x, y);
  for (wwPass = 0; wwPass < 2; wwPass++) swBuddyDraw(x, y);
  if (!wwQuick()) spExtras(bx, y);
  ww.light = light;
  if (wwWhistles() && ww.val[WC_PHONES] < 0.5f) swNotes(bx);
  if (wwParty()) for (int i = 0; i < 12; i++) {        // confetti
    int q = ww.j - 3 - i % 4 * 3, X = std::min(bx, 58) - 11 + i * 9 % 23 + ((q / 4 + i) & 1);
    if (q >= 0) swDot(X, SW_TOP + q * (3 + i % 3) / 5, WW_PARTY[ww.hat][i % 3]);
  }
  if (k == WX_SNOW && ww.age > 1.6f && !ww.len && (ww.val[WC_HAT] > 0.9f || ww.val[WC_HOL] > 0.9f))   // snow on the hat
    for (int X = bx - 4; X <= bx + 4; X++) if ((unsigned)X < 64u && wwTopRow[X] < 99) swDot(X, wwTopRow[X] - 1, 0xFFFFFF);
  if (ww.len) return;
  if (ww.val[WC_SCARF] > 0.9f && k != WX_SNOW) { float q = fmodf(t * 0.8f, 1); if (q < 0.6f) { int X = bx + 8 + bpReach(true) + (int)(4 * q), Y = SW_FLOOR - 5 - (int)(3 * q); swDot(X, Y, 0xD2E6FF); swDot(X + 1, Y, 0x8296BE); } }
  if (ww.val[WC_BAND] > 0.9f) { float q = fmodf(t * 0.9f, 1); swDot(bx - 7, SW_FLOOR - 9 + (int)(7 * q * q), 0x50AAFF); }   // sweat
}
static void smHoursWalk(const ShowItem &, uint32_t, uint32_t ms) {
  wwPlay(ms);
  swSky();
  swBars();
  swFog();
  swScene();
  swWeather();
  smTemps(wx.hrT, 3, 0, false);
  smHourNames();
}
