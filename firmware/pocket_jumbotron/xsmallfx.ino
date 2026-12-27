// ---------- Effects redrawn for small walls (xsmall.ino) ----------
// On one P5 (64x32) the effects with pictures get small ones of their own: flat colors, clear shapes, whole-LED moves.
// Two P5 (64x64) use the normal pictures, which are about that size anyway; only the flag is laid out anew.
// A picture is a string, one letter per LED (smInk), '.' = nothing there.
static const SmArt SM_BALLOON = {7, "..###.." ".#w###." "#w#####" "#######" ".#####." ".#####." "..###.." "...#..."};
static const SmArt SM_HEART = {7, ".##.##." "#w#####" "#######" ".#####." "..###.." "...#..."};
static const SmArt SM_HEART_S = {5, "##.##" "#####" "#####" ".###." "..#.."};
static const SmArt SM_CLOVER = {9, "..##.##.." "..#####.." "...###..." "##..#..##" "###.#.###" ".###-###." "###.-.###" ".#..-..#." "...--...."};
static const SmArt SM_CLOVER_S = {7, "..#.#.." "..###.." "#..#..#" "###-###" "#..-..#" "...-..."};
static const SmArt SM_FISH = {11, "#...#####.." "##.#######." "#######wk##" "##.#######." "#...#####.."};
static const SmArt SM_BAT0 = {13, "#...........#" "###..#.#..###" ".####y#y####." "..#########.." "...##.#.##..."};
static const SmArt SM_BAT1 = {13, ".....#.#....." "..###y#y###.." ".###########." "###..###..###" "#.....#.....#"};
static const SmArt SM_PUMPKIN = {11, ".....g....." "....gg....." "..ooooooo.." ".oo#ooo#oo." "oo##ooo##oo" "ooooooooooo" "oo#o#o#o#oo" ".oo#####oo." "..ooooooo.."};
static const SmArt SM_EGG = {6, "..##.." ".####." "wwwwww" "######" "w#w#w#" "######" ".####."};
static const SmArt SM_BUNNY0 = {15, ".........pw.pw." ".........pw.pw." ".........ww.ww." "..........wwww." ".........wwwkww" "...wwwwwwwwwwwp" "..wwwwwwwwwwww."
  ".wwwwwwwwwwww.." "wwwwwwwwwwwww.." "w.wwwwwwwwwww.." "..www....www..." "..wwww...wwww.."};
static const SmArt SM_BUNNY1 = {15, "..............." "......wwpp....." ".......wwwpww.." "..........wwww." "....wwwwwwwwkww" "..wwwwwwwwwwwwp" ".wwwwwwwwwwwww."
  "wwwwwwwwwwwwww." "w.wwwwwwwwwwww." ".www.......wwww" "www..........ww" "..............."};
static const SmArt SM_TURKEY = {18, ".................." ".................." ".....ooorr........" "...rrryyyroo......" "..oryyybyyyooccc.." ".ooyoobbobbyrckcyy" ".rybbobbbbboydcr.." "rryobbbdddooyddr.."
  "ryyobdddddddydd..." "oybbddddddddddo..." "oyybdddddddddyr..." "....ddddddddd....." "....ddddddddd....." ".....ddddddd......" ".......yddy......." ".......yy.yy......"};
static const SmArt SM_BOTTLE = {5, "..w.." ".www." "#####" ".www." "wwwww" "w#w##" "w####" "#####"};
static const SmArt SM_TEDDY = {7, "##...##" "#######" ".#k#k#." ".#####." ".#www#." "..wkw.." "...w..."};
static uint32_t smInk(char c, uint32_t tint) {
  switch (c) {
    case 'w': return 0xFFFFFF; case 'k': return 0x000000; case 'o': return 0xFF7800; case 'b': return 0xA04A10; case 'd': return 0x6E2C08;
    case 'r': return 0xE61428; case 'y': return 0xFFC81E; case 'p': return 0xFF78A0; case 'g': return 0x1EA032; case 'c': return 0xBED2F0;
    case '-': return mixC(0, tint, 9, 16);
  }
  return tint;
}
static void smArt(const SmArt &a, int x, int y, uint32_t tint, bool flip) {
  for (int i = 0; a.d[i]; i++) if (a.d[i] != '.') px(x + (flip ? a.w - 1 - i % a.w : i % a.w), y + i / a.w, smInk(a.d[i], tint));
}
// The flag for both small sizes: 13 stripes, a blue field that leaves room for the stripes, stars as single LEDs.
static void smFlag(uint32_t frame, bool behind) {
  const int sh = vH / 16, top = sh + 1, fw = 26;    // stripe height 2 or 4; the field is 7 stripes high
  if (!behind) for (int y = 0; y < vH; y++) px(0, y, y < 2 ? 0xFFC830 : 0x909090);
  for (int x = behind ? 0 : 2; x < vW; x++) {
    int dy = ((int)sin8(x * 5 - (int)frame * 5) - 128) * x * sh / (127 * vW * 2 / 3);
    for (int y = 0; y < 13 * sh; y++) {
      uint32_t c = (y / sh) & 1 ? 0xFFFFFF : 0xE01020;
      if (x < fw + 2 && y < 7 * sh) {
        int step = sh == 2 ? 3 : 4, row = (y - 2) / step, sx = x - (row & 1 ? 7 : 4);
        c = y >= 2 && (y - 2) % step == 0 && y < 7 * sh - 1 && sx >= 0 && sx % 6 == 0 && x < fw + 1 ? 0xFFFFFF : 0x1030B0;
      }
      px(x, top + y + dy, behind ? mixC(c, 0, 4, 5) : c);
    }
  }
}
// Santa's team, small enough to cross a 64-wide screen; full screen over a snowy village.
static void smSleigh(uint32_t frame, bool behind) {
  if (!behind) {
    for (int i = 0; i < 12; i++) { Flake &f = flakes[i]; pxAdd(f.x / 16, f.y / 32, 0xFFFFFF, sin8(frame * (f.spd / 4 + 1) + i * 41) / 2); }
    smDisc(55, 6, 4, 0xFFF0B4);
    static const uint8_t HOUSE[4][3] = {{2, 11, 5}, {18, 13, 7}, {36, 9, 5}, {50, 12, 6}};   // left, width, wall height
    static const uint32_t WALL[4] = {0x780A28, 0x0A3C78, 0x0A6428, 0x5A2882};
    for (int h = 0; h < 4; h++) {
      int x0 = HOUSE[h][0], w = HOUSE[h][1], wall_ = 30 - HOUSE[h][2];
      for (int r = 0; r <= w / 2; r++) for (int x = x0 + r; x < x0 + w - r; x++) px(x, wall_ - r / 2 - 1, 0xFFFFFF);   // snow on the roof
      for (int y = wall_; y < 30; y++) for (int x = x0 + 1; x < x0 + w - 1; x++) px(x, y, WALL[h]);
      uint32_t win = (frame / 150 + h * 3) % 7 ? 0xFFC83C : 0x281400;
      for (int k = 0; k < 4; k++) { px(x0 + 3 + (k & 1), wall_ + 1 + k / 2, win); px(x0 + w - 5 + (k & 1), wall_ + 1 + k / 2, win); }
    }
    for (int x = 0; x < vW; x++) { px(x, 30, 0xFFFFFF); px(x, 31, 0xFFFFFF); }
  }
  if (sleighWait) { sleighWait--; return; }
  if ((sleighX += 16) > (vW + 2) * 16) { sleighX = -52 * 16; sleighWait = 30 + rnd(50); return; }
  int x = sleighX / 16, y = 3 + ((frame / 16) & 1), step = (frame / 5) & 1;
  for (int i = 0; i < 8; i++) if ((frame / 3 + i) & 1) px(x - 2 - i * 2, y + 6 + (i * 5) % 5 + (i & 1), i & 2 ? 0xFFFFFF : 0xFFC81E);   // glitter
  for (int i = x + 13; i < x + 44; i++) px(i, y + 5, 0xC87814);                                             // reins
  fxSpr(step ? FXS_DEER0_S : FXS_DEER1_S, x + 21, y - 1, false, 0);
  fxSpr(step ? FXS_DEER1R_S : FXS_DEER0R_S, x + 35, y - 1, false, 0);
  fxSpr(FXS_SLEIGH_S, x, y, false, 0);
}
// Things that rise or fall, n of them: moves flake i and says where it is. h = the picture's height.
static void smDrift(int i, int speed, int h, uint32_t frame, int &x, int &y) {
  Flake &f = flakes[i];
  f.y += speed;
  if (speed < 0 ? f.y < -h * 16 : f.y >= vH * 16) { f.y = speed < 0 ? (vH + rnd(12)) * 16 : -(int)(h + rnd(12)) * 16; f.x = rnd(vW - 6) * 16; }
  x = f.x / 16 + (int)(sin8(frame * 2 + i * 50) >> 7); y = f.y >> 4;
}
// Draws effect e for a small wall; false = the normal one fits.
static bool smEffect(uint8_t e, uint32_t frame, bool behind) {
  if (e == FX_FLAG) { smFlag(frame, behind); return true; }
  if (smTall()) return false;
  int x, y;
  switch (e) {
    case FX_SLEIGH: smSleigh(frame, behind); return true;
    case FX_HEARTS:
      for (int i = 0; i < (behind ? 6 : 10); i++) {
        smDrift(i, i & 1 ? -6 : -4, 6, frame, x, y);
        smArt(i & 1 ? SM_HEART_S : SM_HEART, x, y, i % 3 ? 0xFF1E50 : 0xFF64A0, false);
      }
      return true;
    case FX_BALLOONS:
      for (int i = 0; i < (behind ? 4 : 6); i++) {
        smDrift(i, i & 1 ? -6 : -4, 13, frame, x, y);
        for (int r = 0; r < 4; r++) px(x + 3 + (((frame / 8 + r + i) & 2) ? 1 : 0), y + 8 + r, 0xA0A0A0);
        smArt(SM_BALLOON, x, y, PARTY[i % 7], false);
      }
      return true;
    case FX_SHAMROCKS:
      for (int i = 0; i < (behind ? 6 : 9); i++) {
        smDrift(i, i & 1 ? 6 : 4, 9, frame, x, y);
        smArt(i & 1 ? SM_CLOVER_S : SM_CLOVER, x, y, i % 3 ? 0x1EC83C : 0x64F050, false);
      }
      return true;
    case FX_FISH:
      for (int i = 16; i < (behind ? 22 : 28); i++) { smDrift(i, -6, 1, frame, x, y); px(x, y, 0x50A0FF); }   // bubbles
      for (int i = 0; i < (behind ? 2 : 4); i++) {   // each in its own lane; bri bit 7: swims left
        Flake &f = flakes[i];
        bool left = f.bri & 128;
        f.x += (left ? -1 : 1) * (i & 1 ? 8 : 5);
        if (f.x < -12 * 16 || f.x > (vW + 1) * 16) { f.bri = (rnd(2) ? 128 : 0) | rnd(7); f.x = (f.bri & 128 ? vW + 1 : -12) * 16; }
        smArt(SM_FISH, f.x >> 4, (behind ? 4 + i * 18 : 1 + i * 8) + (sin8(frame * 2 + i * 70) >> 7), PARTY[(f.bri & 7) % 7], left);
      }
      return true;
    case FX_BATS:
      if (!behind) {
        smDisc(51, 8, 5, 0xFF8C14);
        uint32_t glow = (frame / 5) % 4 ? 0xFFE632 : 0xFFB400;
        smArt(SM_PUMPKIN, 3, vH - 9, glow, false); smArt(SM_PUMPKIN, 50, vH - 9, glow, false);
      }
      for (int i = 0; i < (behind ? 2 : 3); i++) {
        Flake &f = flakes[40 + i];
        bool left = f.bri & 128;
        f.x += (left ? -1 : 1) * (i & 1 ? 12 : 8);
        if (f.x < -14 * 16 || f.x > (vW + 1) * 16) { f.bri = rnd(2) ? 128 : 0; f.x = (f.bri & 128 ? vW + 1 : -14) * 16; }
        smArt((frame / 6 + i) & 1 ? SM_BAT0 : SM_BAT1, f.x >> 4, 1 + i * (behind ? 14 : 7) + (sin8(frame * 4 + i * 60) >> 6), 0xA050FF, false);
      }
      return true;
    case FX_BUNNY: {
      if (behind) { for (int i = 0; i < 4; i++) { smDrift(i, i & 1 ? -6 : -4, 7, frame, x, y); smArt(SM_EGG, x, y, PASTEL[i], false); } return true; }
      for (int i = 0; i < vW; i++) { px(i, 31, 0x14781E); px(i, 30, 0x28B432); if (i * 37 % 11 < 4) px(i, 29, 0x28B432); }
      for (int i = 0; i < 3; i++) smArt(SM_EGG, 5 + i * 24, 24, PASTEL[i], false);
      if (sleighWait) { sleighWait--; return true; }
      int ph = frame % 28, hop = ph < 18 ? (sin8(ph * 128 / 18) - 128) * 9 / 127 : 0;
      if (ph < 18) sleighX += 16;                    // in the air: moving
      if (sleighX > (vW + 1) * 16) { sleighX = -16 * 16; sleighWait = 30 + rnd(50); return true; }
      smArt(hop > 2 ? SM_BUNNY1 : SM_BUNNY0, sleighX / 16, 18 - hop, 0, false);
      return true; }
    case FX_TURKEY:
      for (int i = 0; i < (behind ? 10 : 14); i++) {   // leaves
        smDrift(i, i & 1 ? 7 : 5, 2, frame, x, y);
        px(x, y, LEAF[i & 3]); px(x + 1, y + ((frame / 10 + i) & 1), LEAF[i & 3]);
      }
      if (behind) return true;
      for (int i = 0; i < vW; i++) px(i, 31, LEAF[(i * 7 + i / 3) & 3]);
      if (sleighWait) { sleighWait--; return true; }
      if ((sleighX += 8) > (vW + 1) * 16) { sleighX = -19 * 16; sleighWait = 40 + rnd(60); return true; }
      smArt(SM_TURKEY, sleighX / 16, 15 - ((frame / 8) & 1), 0, false);
      return true;
    case FX_BABY:
      for (int i = 0; i < (behind ? 5 : 8); i++) {
        smDrift(i, i & 1 ? -6 : -4, 8, frame, x, y);
        smArt(i % 3 == 0 ? SM_BOTTLE : i % 3 == 1 ? SM_TEDDY : SM_HEART_S, x, y, BABYC[i & 3], false);
      }
      if (sleighWait) { sleighWait--; return true; }
      if ((sleighX += 8) > (vW + 1) * 16) { sleighX = -22 * 16; sleighWait = 30 + rnd(50); sleighBundle++; return true; }
      fxSpr((frame / 7) & 1 ? FXS_STORK0_S : FXS_STORK1_S, sleighX / 16, 5 + ((frame / 20) & 1), false, BABYC[sleighBundle & 3]);
      return true;
  }
  return false;
}
