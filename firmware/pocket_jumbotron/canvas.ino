// Drawing helpers: text and pixels into the RGB canvas (pushed by player.ino), and plain panel text.

// ---------- Drawing text into the canvas (so updates go through pushCanvas: no flicker) ----------
// Walls of 256x128 LEDs (fine.h): while a FineMask is up, what px() and cg draw is collected per color and put on the
// wall with its diagonal steps smoothed (Scale2x), instead of as 2x2 blocks. For small shapes and the classic fonts; the
// PJ letters and the weather icons have their own pictures at that size, the effects stay pixel art.
#if HAS_FINE
static uint8_t *fineMask = nullptr;                // W x H, 1 = drawn; only used while maskOn
static bool maskOn = false;
static uint32_t maskC = 0;
static int maskX0 = W, maskY0 = H, maskX1 = -1, maskY1 = -1;
static void fineDot(int X, int Y, uint32_t c) { finePut(canvas, X, Y, c >> 16, c >> 8, c); }
static void maskFlush() {
  auto at = [](int x, int y) { return (unsigned)x < (unsigned)W && (unsigned)y < (unsigned)H ? fineMask[y * W + x] : 0; };
  for (int y = maskY0 - 1; y <= maskY1 + 1; y++) for (int x = maskX0 - 1; x <= maskX1 + 1; x++) {
    const uint8_t e = at(x, y), b = at(x, y - 1), d = at(x - 1, y), f = at(x + 1, y), h = at(x, y + 1);
    if (!(e | b | d | f | h)) continue;
    if (d == b && b != f && d != h ? d : e) fineDot(2 * x, 2 * y, maskC);
    if (b == f && b != d && f != h ? f : e) fineDot(2 * x + 1, 2 * y, maskC);
    if (d == h && d != b && h != f ? d : e) fineDot(2 * x, 2 * y + 1, maskC);
    if (h == f && d != h && b != f ? f : e) fineDot(2 * x + 1, 2 * y + 1, maskC);
  }
  for (int y = maskY0; y <= maskY1; y++) memset(fineMask + y * W + maskX0, 0, maskX1 - maskX0 + 1);
  maskX0 = W; maskY0 = H; maskX1 = maskY1 = -1;
}
static void maskPut(int x, int y, uint32_t c) {      // x, y on the canvas
  if (c != maskC && maskX1 >= 0) maskFlush();
  maskC = c;
  fineMask[y * W + x] = 1;
  maskX0 = std::min(maskX0, x); maskX1 = std::max(maskX1, x); maskY0 = std::min(maskY0, y); maskY1 = std::max(maskY1, y);
}
struct FineMask {
  bool mine = false;
  FineMask() {
    if (!fineOn() || maskOn) return;
    if (!fineMask) fineMask = (uint8_t *)calloc(1, W * H);
    mine = maskOn = fineMask != nullptr;
  }
  ~FineMask() { if (mine) { if (maskX1 >= 0) maskFlush(); maskOn = false; } }
};
// A straight line on the fine layer, w LEDs thick, between points in half picture pixels.
static void fineLine(float x0, float y0, float x1, float y1, float w, uint32_t c) {
  const float r = w / 2, vx = x1 - x0, vy = y1 - y0, l2 = vx * vx + vy * vy;
  for (int Y = floorf(std::min(y0, y1) - r); Y <= std::max(y0, y1) + r; Y++) for (int X = floorf(std::min(x0, x1) - r); X <= std::max(x0, x1) + r; X++) {
    const float qx = X + 0.5f - x0, qy = Y + 0.5f - y0, t = l2 ? constrain((qx * vx + qy * vy) / l2, 0.f, 1.f) : 0, ex = vx * t - qx, ey = vy * t - qy;
    if (ex * ex + ey * ey <= r * r) fineDot(X, Y, c);
  }
}
#else
static const bool maskOn = false;
static void maskPut(int, int, uint32_t) {}
struct FineMask { FineMask() {} };
#endif
class CanvasGFX : public Adafruit_GFX {
 public:
  uint8_t r = 255, g = 255, b = 255;
  CanvasGFX() : Adafruit_GFX(W, H) {}
  void drawPixel(int16_t x, int16_t y, uint16_t) override {
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    if (maskOn) { maskPut(x, y, r << 16 | g << 8 | b); return; }
    canvas[y][x][0] = r; canvas[y][x][1] = g; canvas[y][x][2] = b;
  }
  void rgb(uint32_t c) { r = c >> 16; g = c >> 8; b = c; }
  const GFXfont *font() const { return gfxFont; }
  uint8_t size() const { return textsize_x; }
};
static CanvasGFX cg;

// Color themes (picked on the page): main text, accent (titles, weather word, day names), dim (dates, places); then for
// the big digits of the now screen and the clean clock the color they deepen to at the bottom and their dark side.
// Cards save the row number: add new rows at the end, never move or remove one. The page offers 3, 4 and 6 to 15;
// 0-2 and 5 stay for cards that already use them.
static const Theme THEMES[] = {
  {0xFFFFFF, 0xFFBE3C, 0xB4B4C8, 0xBECDEB, 0x46587E},   // 0 pure white
  {0xF0E4CC, 0xFFBE3C, 0xB4AA96, 0xD2AA6E, 0x6E4618},   // 1 warm white
  {0xFFD27A, 0xF0E4CC, 0xB49C78, 0xEB9628, 0x783C08},   // 2 soft gold (standard until 1.5.0)
  {0xA8D8FF, 0xFFD27A, 0x8CA0B8, 0x5A9BF0, 0x1E468C},   // 3 ice blue (standard on new cards)
  {0xB4F0C8, 0xFFD27A, 0x8CB49C, 0x50C882, 0x146440},   // 4 mint
  {0xFFC09A, 0xF0E4CC, 0xB49682, 0xF08246, 0x7D3214},   // 5 peach
  {0xC8C0FF, 0xFFD27A, 0xA09CC0, 0x8C78F5, 0x3C2D91},   // 6 lavender
  {0xFFA8C0, 0xFFD27A, 0xB88498, 0xF05F8C, 0x871E46},   // 7 soft rose
  {0xFFE0A8, 0x96DCE0, 0xB4A080, 0xF0AA46, 0x783E0C},   // 8 honey
  {0xFFEBB8, 0xFFD27A, 0xB4A080, 0xE1A03C, 0x7D4610},   // 9 cream and gold
  {0xFFFFFF, 0xFFD27A, 0xA8B0C0, 0xBECDEB, 0x46587E},   // 10 bright white
  {0xFFD628, 0xFFF4D0, 0xB8A060, 0xFF960A, 0x874600},   // 11 sunshine
  {0xFFB060, 0xFFE6C0, 0xB89880, 0xEB5A14, 0x7D2305},   // 12 tangerine
  {0xE6FF70, 0xFFFFFF, 0x9CB078, 0x6EC81E, 0x28640F},   // 13 lime
  {0xFFA896, 0xFFE6C0, 0xB89088, 0xF04B3C, 0x82192D},   // 14 coral
  {0x8CFAD7, 0xFFE6C0, 0x80B4A8, 0x14BE9B, 0x0A5A55},   // 15 sea glass (a fresher mint)
};
static const uint8_t THEME_N = sizeof(THEMES) / sizeof(THEMES[0]);
static inline const Theme &th() { return THEMES[themeIx < THEME_N ? themeIx : 3]; }
// What a big digit in color ink deepens to at the bottom, and its dark side: the theme's, or made from a color of its own.
static uint32_t digitLow(uint32_t ink) { return ink == th().main ? th().low : mix(ink, 0, 0.25f); }
static uint32_t digitSide(uint32_t ink) { return ink == th().main ? th().side : mix(ink, 0, 0.65f); }
// Its front at v (0 = top, 1 = bottom): lit from above.
static uint32_t digitFront(uint32_t ink, uint32_t low, float v) { return v < 0.45f ? mix(mix(ink, 0xFFFFFF, 0.45f), ink, v / 0.45f) : mix(ink, low, (v - 0.45f) / 0.55f); }
// Fixed colors that mean something whatever the theme: today's high / low (and the forecast lows).
static const uint32_t WX_HI = 0xFF8250, WX_LO = 0x78B4FF;
static uint32_t hsv(uint16_t h) {                // h 0..1535, full saturation and value
  uint8_t x = h & 255;
  switch (h >> 8) {
    case 0: return 0xFF0000 | (x << 8);
    case 1: return ((255 - x) << 16) | 0xFF00;
    case 2: return 0xFF00 | x;
    case 3: return ((255 - x) << 8) | 0xFF;
    case 4: return (x << 16) | 0xFF;
    default: return 0xFF0000 | (255 - x);
  }
}
// Fonts: 1 tiny (5x7 doubled), 2-4 classic (FreeSans Bold) small/medium/big, 8-12 our own PJ font (pj_font.h,
// crisp edges since 1.0.0-beta3): 8 thin small, 9 small, 10 medium, 11 big, 12 extra big. 13, 14: tall narrow digits
// for small walls (xsmall.ino), never picked by an item.
static const PJFontDef *pjf = nullptr;           // the current font when it's a PJ size, else null (Adafruit GFX)
static uint8_t curFont = 2;
static inline bool isPJ(uint8_t f) { return f >= 8 && f <= 12; }
static void setFont(uint8_t f) {
  static const GFXfont *const F[] = {&FreeSansBold12pt7b, &FreeSansBold18pt7b, &FreeSansBold24pt7b};
  curFont = f;
  pjf = f >= 8 && f <= 14 ? &PJ_FONTS[f - 8] : nullptr;
  if (pjf) return;
  cg.setTextWrap(false);
  if (f < 2 || f > 4) { cg.setFont(nullptr); cg.setTextSize(2); }
  else { cg.setTextSize(1); cg.setFont(F[f - 2]); }
}
static inline const PJGlyph &pjGlyph(char c) { uint8_t u = c; return pjf->g[(u >= 32 && u <= 127 ? u : '?') - 32]; }
// Small walls: words on top of an effect get a black edge one LED wide, so they stay readable (paintBackground sets it).
static bool textEdge = false;
static void pjEdge(const String &s, int x, int base);
// Draws one PJ glyph into the canvas (each pixel on or off); returns the advance.
#if HAS_FINE
// One glyph with every LED of a 256x128 wall; X, base: LEDs.
static void fineGlyph(const PJFontDef &f, char c, int X, int base, uint32_t col) {
  const uint8_t u = c;
  const PJGlyph &g = f.g[(u >= 32 && u <= 127 ? u : '?') - 32];
  const uint8_t *bits = f.bits + g.off;
  X += g.dx; base += g.dy;
  if (X >= FINE_W || X + g.w <= 0) return;
  for (int i = 0, n = g.w * g.h; i < n; i++) if (bits[i >> 3] << (i & 7) & 128) fineDot(X + i % g.w, base + i / g.w, col);
}
#endif
static int pjChar(char c, int x, int base, uint32_t col) {
  const PJGlyph &g = pjGlyph(c);
#if HAS_FINE
  if (fineOn() && isPJ(curFont)) { fineGlyph(PJX2_FONTS[curFont - 8], c, 2 * x, 2 * base, col); return g.adv; }
#endif
  const uint8_t *bits = pjf->bits + g.off;
  uint8_t r = col >> 16, gg = col >> 8, b = col;
  for (int i = 0, n = g.w * g.h; i < n; i++) {
    if (!(bits[i >> 3] << (i & 7) & 128)) continue;
    int px = x + g.dx + i % g.w, py = base + g.dy + i / g.w;
    if ((unsigned)px >= (unsigned)W || (unsigned)py >= (unsigned)H) continue;
    uint8_t *p = canvas[py][px];
    p[0] = r; p[1] = gg; p[2] = b;
  }
  return g.adv;
}
// Big numbers (clock, countdown, weather): the largest font, up to the item's size (at least medium), whose
// width for s plus extra fits in maxW. Sets it and returns it.
static int textWidth(const String &s);
static uint8_t fitBig(uint8_t f, const String &s, int maxW, int extra) {
  static const uint8_t K[] = {4, 3, 2}, P[] = {12, 11, 10};
  bool pj = isPJ(f);
  const uint8_t *l = (pj ? P : K) + (f == (pj ? 12 : 4) ? 0 : 1);
  uint8_t n = f == (pj ? 12 : 4) ? 3 : 2;
  for (uint8_t i = 0; i < n; i++) { setFont(l[i]); if (textWidth(s) + extra <= maxW || i == n - 1) return l[i]; }
  return l[n - 1];
}
// Width of a string and the y that centers it vertically in a band [top, top+h).
static int textWidth(const String &s) {
  if (pjf) { int w = 0; for (unsigned i = 0; i < s.length(); i++) w += pjGlyph(s[i]).adv; return s.length() ? w - pjf->gap : 0; }
  int16_t x1, y1; uint16_t w, h; cg.getTextBounds(s.c_str(), 0, 0, &x1, &y1, &w, &h); return w + x1;
}
static int textBaseline(uint8_t font, int top, int h) {
  if (pjf) return top + (h - pjf->cap) / 2 + pjf->cap;
  int16_t x1, y1; uint16_t w, hh;
  cg.getTextBounds("0AH", 0, 30, &x1, &y1, &w, &hh);     // cap height of this font
  return top + (h - hh) / 2 + (30 - y1);
}
// Top row of the digits for text drawn on this baseline (the AM/PM and degree sign line up with it).
static int digitTop(int base) {
  if (pjf) return base - pjf->cap;
  int16_t x1, y1; uint16_t bw, bh; cg.getTextBounds("0", 0, base, &x1, &y1, &bw, &bh); return y1;
}
static void pjEdge(const String &s, int x, int base) {
  if (!textEdge) return;
  for (unsigned i = 0; i < s.length(); i++) { int adv = 0; for (int k = 0; k < 9; k++) adv = pjChar(s[i], x + k % 3 - 1, base + k / 3 - 1, 0); x += adv; }
}
// Draws s at x (left) on baseline y in color c (current font); returns the x after it.
static int printAt(const String &s, int x, int y, uint32_t c) {
  if (pjf) { pjEdge(s, x, y); for (unsigned i = 0; i < s.length(); i++) x += pjChar(s[i], x, y, c); return x; }
  FineMask fm;
  if (textEdge) { cg.rgb(0); for (int i = 0; i < 9; i++) { cg.setCursor(x + i % 3 - 1, y + i / 3 - 1); cg.print(s); } }
  cg.rgb(c); cg.setCursor(x, y); cg.print(s); return cg.getCursorX();
}
// Draws s at x (left) on baseline y; rainbow shifts hue per letter over time.
static void drawText(const String &s, int x, int y, const ShowItem &it, uint32_t now) {
  if (!it.rainbow) { printAt(s, x, y, it.fg); return; }
  if (pjf) { pjEdge(s, x, y); for (unsigned i = 0; i < s.length(); i++) x += pjChar(s[i], x, y, hsv((now / 4 + i * 120) % 1536)); return; }
  FineMask fm;
  cg.setCursor(x, y);
  for (unsigned i = 0; i < s.length(); i++) { cg.rgb(hsv((now / 4 + i * 120) % 1536)); cg.write(s[i]); }
}
// Small labels (dates, captions, titles): the 5x7 pixel font, or our thin PJ font when the item uses PJ fonts.
// y is the top of the letters; both are 7-9 px tall. Leaves the label font set.
static bool pjLabels = false;
static void labelFont() { if (pjLabels) setFont(8); else { setFont(1); cg.setTextSize(1); } }
static int labelW(const String &s) { labelFont(); return textWidth(s); }
static void label(const String &s, int x, int top, uint32_t c) {
  labelFont();
  printAt(s, x, pjLabels ? top + pjf->cap : top, c);
}
static void labelC(const String &s, int cx, int top, uint32_t c) { label(s, cx - labelW(s) / 2, top, c); }

static uint32_t rs = 0x9E3779B9;                 // fast xorshift: fire touches every pixel each frame
static inline uint32_t rnd() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static inline uint32_t rnd(uint32_t n) { return rnd() % n; }
static inline void px(int x, int y, uint32_t c) {
  if ((unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H) return;
  if (maskOn) { maskPut(x, y, c & 0xFFFFFF); return; }
  canvas[y][x][0] = c >> 16; canvas[y][x][1] = c >> 8; canvas[y][x][2] = c;
}
static inline void pxAdd(int x, int y, uint32_t c, uint8_t v) {      // additive glow, v = 0..255
  if ((unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H) return;
  uint8_t *p = canvas[y][x];
  p[0] = std::min(255, p[0] + (int)((c >> 16) & 255) * v / 255);
  p[1] = std::min(255, p[1] + (int)((c >> 8) & 255) * v / 255);
  p[2] = std::min(255, p[2] + (int)(c & 255) * v / 255);
}
static uint8_t sin8(uint8_t a) {                 // 0..255 sine, 0 -> 128
  static uint8_t t[256]; static bool made = false;
  if (!made) { for (int i = 0; i < 256; i++) t[i] = 128 + (int)(127 * sinf(i * 6.2832f / 256)); made = true; }
  return t[a];
}

static String upcase(String s) { s.toUpperCase(); return s; }

// ---------- Straight-to-panel text (setup and address screens) ----------
static void text(int y, const char *s, uint16_t color) { panel->setTextColor(color); panel->setCursor(1, y); panel->print(s); }
static uint16_t C(uint8_t r, uint8_t g, uint8_t b) { return panel->color565(r, g, b); }
// Pure color for fast scan (2-bit): 224 is a value whose 565-truncated table entry has both low bits set on
// every channel (255 becomes 248 for red/blue = only 1/3 lit). See the QR notes below.
