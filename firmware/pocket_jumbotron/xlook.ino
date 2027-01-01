// The buddies with a large drawing of their own (razorback, puppy, dino) look in big: about 50 LEDs tall, dressed for the
// weather or the day. On the now screen it comes in from the left and stands in the weather picture's place, so the temperature
// stays readable; on a countdown's big day it comes up in the middle. Over the plain clock the walking one stands in the
// corner instead: a large one would hide the time. Every other buddy looks in as before (budCameo, holCameo in buddy.ino).
// The large pieces are in the buddy's file (tools/buddyart.py), named after the walking ones; they are read when the eyes or
// the mouth change, into one picture that only exists meanwhile (4.2 KB). No memory for it, or an HTTPS download that needs it
// (cuOn, wxfetch.ino) = the walking one stands there. Try it: POST /api/buddy?k=1 to 8 and 16 to 25, with one of the three picked.
static const int CU_X = 20, CU_Y = 16, CU_W = 74, CU_H = 58;   // the body's top left in the picture, and its size
volatile bool cuOn = false;
static uint8_t *cuPix = nullptr;                 // one color of the file per LED, 0 = see-through
static bool cuNo = false;                        // no memory this time
static uint32_t cuIs = 0;                        // what is in it
static int cuL, cuR;                             // the body's first column and the one after its last, from the body's left
void cuFree() { free(cuPix); cuPix = nullptr; cuOn = cuNo = false; cuIs = 0; }
static bool cuHas() { return hlOn() && bpBig(BS_WALK_BODY, 0); }
// Puts one large piece into the picture.
static bool cuPut(File &f, int id) {
  const BpSprite *s;
  for (int i = 0; (s = bpBig(id, i)); i++) {
    uint8_t *d = bpMem + bpHead->core + BP_POSE; bpHas[1] = -1;   // the second room for poses
    if (!f.seek(s->at) || f.read(d, s->len) != s->len) return false;
    const int x0 = CU_X - s->ax, y0 = CU_Y - s->ay;
    if (id == BS_WALK_BODY) { cuL = std::min(cuL, -s->ax); cuR = std::max(cuR, s->w - s->ax); }
    for (int p = 0, n = 0; p < s->len;) {
      int c = d[p++]; const bool lit = c < 128; c = lit ? c + 1 : c - 127;
      for (; c > 0 && p <= s->len; c--, n++) {
        const int x = x0 + n % s->w, y = y0 + n / s->w, v = lit && p < s->len ? d[p] : 0;
        if (lit) p++;
        if (v && (unsigned)x < (unsigned)CU_W && (unsigned)y < (unsigned)CU_H) cuPix[y * CU_W + x] = v;
      }
    }
  }
  return true;
}
// The picture of this face in these clothes. false = not possible now.
static bool cuMake(int eyes, int mouth, uint8_t c, int outfit, bool glint) {
  if (cuNo) return false;
  if (!cuPix) {
    if (!wxSecure() && (HAS_PSRAM || ESP.getFreeHeap() > 40000)) cuPix = (uint8_t *)malloc(CU_W * CU_H);
    if (!cuPix) { cuNo = true; return false; }
    cuOn = true; cuIs = 0;
  }
  const uint32_t is = 1u << 31 | glint << 24 | (outfit + 1) << 18 | c << 12 | (eyes - BS_WALK_BODY) << 6 | (mouth - BS_WALK_BODY);
  if (is == cuIs) return true;
  File f = LittleFS.open(BP_FILE, "r");
  memset(cuPix, 0, CU_W * CU_H); cuL = 99; cuR = -99;
  const bool hat = c & HC_HAT || (outfit >= 0 && outfit != HO_FATHERS);
  bool ok = f && cuPut(f, BS_WALK_BODY) && (hat || cuPut(f, BS_WALK_TOP)) && ((c & HC_SHADES && eyes != BS_WALK_EYES_BLINK) || cuPut(f, eyes)) && cuPut(f, mouth);   // in the order of hlBuddy (xlive.ino)
  if (c & HC_SCARF) ok = ok && cuPut(f, BS_WALK_SCARF) && cuPut(f, BS_WALK_TAIL);
  if (c & HC_BAND) ok = ok && cuPut(f, BS_WALK_BAND);
  if (c & HC_MUFFS) ok = ok && cuPut(f, BS_WALK_MUFFS);
  if (c & HC_HAT) ok = ok && cuPut(f, BS_WALK_HAT);
  if (outfit >= 0) ok = ok && cuPut(f, BS_WALK_HOL_XMAS + outfit);
  if (c & HC_SHADES) ok = ok && cuPut(f, glint ? BS_WALK_SHADES_GLINT : BS_WALK_SHADES);
  if (c & HC_UMB) ok = ok && cuPut(f, BS_WALK_UMB);
  if (f) f.close();
  if (!ok) { cuFree(); cuNo = true; return false; }
  cuIs = is;
  return true;
}
// The picture with the body's top left at x, y, a black edge around it.
static void cuShow(int x, int y) {
  x -= CU_X; y -= CU_Y;
  const uint8_t *pal = bpPal - 3;
  for (int r = 0; r < CU_H; r++) {
    if ((unsigned)(y + r) >= (unsigned)H) continue;
    const uint8_t *p = cuPix + r * CU_W;
    for (int c = std::max(0, -x); c < CU_W && x + c < W; c++) {
      uint8_t *to = canvas[y + r][x + c];
      if (p[c]) { memcpy(to, pal + p[c] * 3, 3); continue; }
      bool edge = (c && p[c - 1]) || (c < CU_W - 1 && p[c + 1]);
      for (int i = std::max(0, c - 1); i <= std::min(CU_W - 1, c + 1) && !edge; i++) edge = (r && p[i - CU_W]) || (r < CU_H - 1 && p[i + CU_W]);
      if (edge) memset(to, 0, 3);
    }
  }
}
static int cuTopAt(int c) { for (int r = 0; r < CU_H; r++) if (cuPix[r * CU_W + c]) return r; return CU_H; }
// What mood k (BUD_*) or outfit looks like at t seconds.
static void lookFace(uint8_t k, float t, int &eyes, int &mouth, uint8_t &c, int &outfit) {
  auto in_ = [&](float a, float b) { return t >= a && t < b; };
  eyes = BS_WALK_EYES; mouth = BS_WALK_SMILE; c = 0; outfit = -1;
  if (k >= BUD_HOL) { outfit = k - BUD_HOL; mouth = BS_WALK_GRIN; if (in_(1.3f, 2.1f)) eyes = BS_WALK_EYES_HAPPY; return; }
  switch (k) {
    case BUD_COLD: c = HC_MUFFS | HC_SCARF; mouth = in_(1.6f, 2.05f) ? BS_WALK_OH : t > 2.3f ? BS_WALK_SMILE : BS_WALK_WAVY; if (in_(2.1f, 2.25f)) eyes = BS_WALK_EYES_BLINK; break;
    case BUD_RAIN: c = HC_UMB; if (in_(1, 2)) { eyes = BS_WALK_EYES_HAPPY; mouth = BS_WALK_GRIN; } else if (in_(2.2f, 2.35f)) eyes = BS_WALK_EYES_BLINK; break;
    case BUD_SUN: c = HC_SHADES; mouth = BS_WALK_GRIN; break;
    case BUD_HOT: c = HC_BAND; mouth = BS_WALK_PANT; if (in_(0.9f, 1.9f)) eyes = BS_WALK_EYES_SHUT; break;
    case BUD_SNOW: c = HC_HAT | HC_SCARF; if (in_(1.1f, 1.7f)) { eyes = BS_WALK_EYES_HAPPY; mouth = BS_WALK_PANT; } else if (t >= 1.7f) mouth = BS_WALK_GRIN; break;
    default: if (in_(1.1f, 1.25f) || in_(2.1f, 2.25f)) eyes = BS_WALK_EYES_BLINK; if (t >= 1.25f) mouth = BS_WALK_GRIN;   // clouds
  }
}
// One of the three looks in, t seconds after it began. false = this buddy has no large drawing.
static bool lookDraw(uint8_t k, float t) {
  if (!cuHas()) return false;
  int eyes, mouth, outfit; uint8_t c; lookFace(k, t, eyes, mouth, c, outfit);
  const bool glint = k == BUD_SUN && t >= 1.1f && t < 1.6f, big = budSlot && cuMake(eyes, mouth, c, outfit, glint);
  const float out = t > 2.75f ? budSmooth((t - 2.75f) / 0.5f) : 0, away = std::max(big ? -0.03f : -1.0f, 1 - budSpring((t - 0.15f) * 0.8f)) + out * out;   // (a large one bounces 2 LEDs at most: the temperature is next to it)
  if (away > 0.98f) return true;
  int x = big ? std::min(-cuL, 53 - cuR) : budSlot ? 14 : W - 28, y = big ? 12 : budSlot ? 21 : H - 21;
  const int left = x + (big ? cuL : -5), right = x + (big ? cuR : 25), low = y + (big ? 42 : 21), high = low - (big ? 54 : 36);   // where its weather is
  if (budSlot) x -= (int)lroundf(away * 74); else y += (int)lroundf(away * 34);
  if (k == BUD_COLD && ((t > 0.95f && t < 1.55f) || (t > 2 && t < 2.3f))) x += (int)(t * 22) & 1;   // shivers
  if (k >= BUD_HOL || k == BUD_SUN || k == BUD_SNOW) for (float b : {1.0f, 1.4f, 1.8f}) if (t >= b && t < b + 0.3f) y -= (int)lroundf((big ? 3 : 2) * sinf(PI * (t - b) / 0.3f));   // hops
  const bool live = away < 0.06f;
  if (live && k == BUD_RAIN) for (int i = 0; i < 14; i++) {   // rain, behind it and off the umbrella
    const int px = left + (i * 37 + 5) % (right - left), py = high + (int)fmodf((t + i * 0.29f) * (40 + i % 3 * 8), low - high);
    const int cc = px - x + CU_X, roof = big ? ((unsigned)cc < (unsigned)CU_W ? y - CU_Y + cuTopAt(cc) : 99) : abs(px - x - 10) < 16 ? y - 7 : 99;
    if (py < roof) budDrop(px, py, 0x78BEFF, 0x2A64D2, 1);
    else if (py - roof < 3) { budPx(px - 1, roof - 1, 0xC8E6FF, 0.9f); budPx(px + 1, roof - 1, 0xC8E6FF, 0.9f); }
  }
  if (big) cuShow(x, y);
  else {
    HlIn s; s.clothes = c; s.outfit = outfit;
    const int32_t n = hl.n; hl.n = glint ? 1 : 20;
    hlBuddy(s, x, y, eyes, mouth, false, false); hl.n = n;
  }
  if (!live) return true;
  if (k == BUD_SNOW || k == BUD_COLD || k == BUD_HOL + HO_XMAS) for (int i = 0; i < (big ? 12 : 6); i++) {
    const int px = left + (i * 29 + 3) % (right - left) + ((int)(t * 1.5f + i) & 1), py = high + (int)fmodf(t * (9 + i % 4 * 2) + i * 17.3f, low - high);
    budPx(px, py, 0xFFFFFF, 0.95f);
  } else if (k == BUD_HOT) for (int i = 0; i < 2; i++) {      // sweat
    const float q = fmodf(t * 0.9f + i * 0.5f, 1); const int f = big ? 2 : 1;
    budDrop(x + (i ? 20 : -1) * f, y + (int)((2 + 9 * q * q) * f), 0x3C96FF, 0x8CD2FF, 1 - q * q);
  } else if (k >= BUD_HOL && t > 0.9f) for (int i = 0; i < (big ? 18 : 10); i++) {   // confetti
    const float q = t - 0.9f - i % 4 * 0.12f; if (q < 0) continue;
    const int px = left + (i * 23) % (right - left) + ((int)(q * 4 + i) & 1), py = high + (int)(q * (18 + i % 3 * 6));
    if (py < low) budPx(px, py, BUD_PARTY[i % 6], 1);
  }
  return true;
}
// A countdown's big day: the same one in the middle, dressed for it; in, hop = as partyDraw has them (buddy.ino).
static bool lookParty(int pose, bool happy, float away, int hop) {
  if (pose < BS_HOL_XMAS || pose >= BS_HOL_XMAS + 2 * HO_COUNT || !cuHas() || !cuMake(happy ? BS_WALK_EYES_HAPPY : BS_WALK_EYES, BS_WALK_GRIN, 0, (pose - BS_HOL_XMAS) / 2, false)) return false;
  cuShow(64 - (cuL + cuR) / 2, 20 + (int)lroundf(away * 62) + hop);
  return true;
}
