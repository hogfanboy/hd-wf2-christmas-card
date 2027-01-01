// Another buddy than the built-in golden one: one small file, /buddy.bud, that the app sends when it is picked (web.ino
// /api/buddy-art; made by tools/make-buddy.py from tools/buddies/*.py). It holds that buddy's pieces, each found by a
// hash of its name (BUD_KEY); a piece it lacks, or one a newer firmware added, comes from the built-in art. Without the
// file, or with a broken one, everything is the golden buddy. The walking pieces and the small art for one P5 stay in RAM
// (~5 KB, only while another buddy is picked); the ones that pop in are read from flash when their pose changes.
// The file, little endian: "PJBD", version, sprites, small pictures, inks, colors, reach on the big and the small walk (1 byte each), 1 free, uint32 file size,
// uint32 bytes kept in RAM, uint32 CRC-32 of all after these 24 bytes, id (16, ends with 0), then the lists of BpInk (the
// first 4 = foot, its sole, hand, its shade), colors (3 bytes each, 0 = see-through and not listed), BpSprite, BpSmall, then the
// pictures: run lengths like bud_sprites.h, and letters ending with 0.
#pragma once
struct __attribute__((packed)) BpHead { char magic[4]; uint8_t ver, sprites, smalls, inks, colors, reach, reachSmall, pad; uint32_t size, core, crc; char id[16]; };
struct __attribute__((packed)) BpInk { char c; uint8_t rgb[3]; };
struct __attribute__((packed)) BpSprite { uint16_t key; uint8_t w, h; int8_t ax, ay; uint16_t len, at; };
struct __attribute__((packed)) BpSmall { uint16_t key; uint8_t w; int8_t dx, dy; uint8_t pad; uint16_t at; };
static const uint8_t BP_VERSION = 1;
static const char *const BP_FILE = "/buddy.bud", *const BP_NEW = "/buddy.new";   // the second: one that is still coming in (web.ino)
static bool bpNoMem = false;                     // the last bpLoad failed for want of memory: the file itself is fine
static const uint32_t BP_MOST = 60000, BP_CORE = 12000;   // the largest file, and the most of it kept in RAM
static const uint16_t BP_POSE = 900;             // the longest pose read from flash
static const int BP_IDS = sizeof(BUD_SPR) / sizeof(BUD_SPR[0]);
static uint8_t *bpMem = nullptr;                 // the file's start, then room for two poses; nullptr = the golden buddy
static const BpHead *bpHead; static const BpInk *bpInks; static const uint8_t *bpPal; static const BpSprite *bpSpr; static const BpSmall *bpSm;
static uint8_t bpOf[BP_IDS];                     // each BS_*: its place in the file + 1, 0 = built in
static int bpHas[2]; static uint8_t bpTurn;      // which poses are in those two rooms (-1 = none)

static uint16_t bpKey(const char *s) {           // = key() in tools/make-buddy.py
  uint32_t h = 2166136261u;
  while (*s) h = (h ^ (uint8_t)*s++) * 16777619u;
  return h ^ h >> 16;
}
static uint32_t bpCrc(uint32_t c, const uint8_t *p, size_t n) {
  while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0); }
  return c;
}
static void bpFree() { free(bpMem); bpMem = nullptr; }
// Reads and checks a buddy file. use = false: only checks it.
static bool bpLoad(const char *path, bool use) {
  bpNoMem = false;
  if (use) bpFree();
  if (!LittleFS.exists(path)) return false;      // (open would log an error at every start)
  File f = LittleFS.open(path, "r");
  if (!f) return false;
  BpHead h; uint8_t *m = nullptr;
  bool ok = f.read((uint8_t *)&h, sizeof(h)) == sizeof(h) && !memcmp(h.magic, "PJBD", 4) && h.ver == BP_VERSION && h.size == f.size() && h.size <= BP_MOST &&
            h.inks >= 4 && !h.id[15] && h.core <= std::min(h.size, BP_CORE);
  const uint32_t lists = sizeof(BpHead) + h.inks * sizeof(BpInk) + h.colors * 3 + h.sprites * sizeof(BpSprite) + h.smalls * sizeof(BpSmall);
  ok = ok && h.core > lists;
  if (ok) {                                      // all of it unharmed?
    uint8_t b[256]; uint32_t c = bpCrc(~0u, (const uint8_t *)h.id, sizeof(h.id)); size_t n;
    while ((n = f.read(b, sizeof(b))) > 0 && n <= sizeof(b)) c = bpCrc(c, b, n);
    ok = ~c == h.crc;
  }
  if (ok) { m = (uint8_t *)(HAS_PSRAM ? ps_malloc(h.core + 2 * BP_POSE) : malloc(h.core + 2 * BP_POSE)); bpNoMem = !m; ok = m && f.seek(0) && f.read(m, h.core) == h.core; }
  f.close();
  if (ok) {                                      // every picture inside the file, so drawing needn't look
    const BpSprite *s = (const BpSprite *)(m + lists - h.smalls * sizeof(BpSmall) - h.sprites * sizeof(BpSprite));
    const BpSmall *a = (const BpSmall *)(m + lists - h.smalls * sizeof(BpSmall));
    for (int i = 0; i < h.sprites; i++) {
      uint32_t end = (uint32_t)s[i].at + s[i].len;
      ok = ok && s[i].w * s[i].h <= 1600 && s[i].at >= lists && (end <= h.core || (s[i].at >= h.core && end <= h.size && s[i].len <= BP_POSE));
    }
    for (int i = 0; i < h.smalls; i++) ok = ok && a[i].w && a[i].at >= lists && a[i].at < h.core && memchr(m + a[i].at, 0, h.core - a[i].at);
  }
  if (!ok || !use) { free(m); return ok; }
  bpMem = m; bpHead = (const BpHead *)m; bpInks = (const BpInk *)(m + sizeof(BpHead)); bpPal = (const uint8_t *)(bpInks + h.inks);
  bpSpr = (const BpSprite *)(bpPal + h.colors * 3); bpSm = (const BpSmall *)(bpSpr + h.sprites);
  bpHas[0] = bpHas[1] = -1;
  for (int i = 0; i < BP_IDS; i++) { bpOf[i] = 0; for (int k = 0; k < h.sprites; k++) if (bpSpr[k].key == BUD_KEY[i]) bpOf[i] = k + 1; }
  return true;
}
// Sprite id's packed picture in s.d, its end and its colors (index 1 = the first).
static BudSprite bpSprite(int id, const uint8_t *&end, const uint8_t *&pal) {
  if (bpMem && bpOf[id]) {
    const BpSprite &p = bpSpr[bpOf[id] - 1]; const uint8_t *d = bpMem + p.at;
    if (p.at >= bpHead->core) {                  // a pose that pops in: is it in one of the two rooms?
      int r = bpHas[0] == id ? 0 : bpHas[1] == id ? 1 : -1;
      if (r < 0) {
        File f = LittleFS.open(BP_FILE, "r");
        r = bpTurn ^= 1; bpHas[r] = -1;
        if (f && f.seek(p.at) && f.read(bpMem + bpHead->core + r * BP_POSE, p.len) == p.len) bpHas[r] = id; else r = -1;
        if (f) f.close();
      }
      d = r < 0 ? nullptr : bpMem + bpHead->core + r * BP_POSE;
    }
    if (d) { end = d + p.len; pal = bpPal - 3; return {p.w, p.h, p.ax, p.ay, d}; }
  }
  end = nullptr; pal = &BUD_PAL[0][0];
  return BUD_SPR[id];
}
// Strip i of the large drawing of a walking piece (xlook.ino), nullptr = it has none (left). Key: the piece's + 4096 * (i + 1).
static const BpSprite *bpBig(int id, int i) {
  const uint16_t k = BUD_KEY[id] + 4096 * (i + 1);
  if (bpMem) for (int n = 0; n < bpHead->sprites; n++) if (bpSpr[n].key == k) return bpSpr[n].at >= bpHead->core ? &bpSpr[n] : nullptr;
  return nullptr;
}
static uint32_t bpColor(int i, uint32_t own) { return bpMem ? bpInks[i].rgb[0] << 16 | bpInks[i].rgb[1] << 8 | bpInks[i].rgb[2] : own; }   // i: BP_*, own = the golden buddy's
// How many LEDs further out it holds its toys (one with a beak that sticks out); on one P5: small.
static int bpReach(bool small = false) { return !bpMem ? 0 : small ? bpHead->reachSmall : bpHead->reach; }
enum { BP_FOOT, BP_SOLE, BP_HAND, BP_HAND2 };
static bool bpInk(char c, uint32_t &rgb) {       // a letter's own color in this buddy's small pictures
  if (bpMem) for (int i = 4; i < bpHead->inks; i++) if (bpInks[i].c == c) { rgb = bpColor(i, 0); return true; }
  return false;
}
static const BpSmall *bpSmall(uint16_t key) {
  if (bpMem) for (int i = 0; i < bpHead->smalls; i++) if (bpSm[i].key == key) return &bpSm[i];
  return nullptr;
}
