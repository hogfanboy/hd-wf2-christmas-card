// See png_rows.h. The unpacking follows the deflate format (RFC 1951) the simple way, bit by bit: a radar tile takes a few
// dozen milliseconds, far less than its download.
#include "png_rows.h"
#include <stdlib.h>
#include <string.h>
#include <new>

namespace {
const int WIN = 32768, PIECE = 4096;               // deflate looks back up to 32 KB: kept in eight pieces
struct Huff { uint16_t count[16], sym[288]; };
struct Png {
  PngInfo p;
  PngRead read; void *rctx; PngRow row; void *wctx;
  uint8_t in[512]; int inN = 0, inPos = 0;
  uint32_t chunk = 0;                              // bytes left in this IDAT chunk
  uint32_t bitBuf = 0; int bitN = 0;
  bool bad = false, done = false;                  // broken or cut off; every row that is needed is out
  uint8_t *win[WIN / PIECE] = {}; uint32_t out = 0;
  uint8_t line[2][1025]; int cur = 0, fill = 0, rowBytes = 0, bpp = 0, y = 0;   // [0] = filter type
  Huff lit, dist;
  uint8_t lens[320];

  ~Png() { for (auto w : win) free(w); }
  int byte() {                                     // next byte of the file, -1 = gone
    if (inPos == inN) { inPos = 0; inN = bad ? 0 : read(rctx, in, sizeof(in)); if (inN <= 0) { inN = 0; bad = true; return -1; } }
    return in[inPos++];
  }
  uint32_t u32() { uint32_t v = 0; for (int i = 0; i < 4; i++) v = v << 8 | (byte() & 255); return v; }
  void skip(uint32_t n) { while (n-- && byte() >= 0) {} }
  int data() {                                     // next byte of the picture data, across IDAT chunks
    while (!chunk) {
      skip(4);                                     // the last chunk's CRC
      chunk = u32();
      if (u32() != 0x49444154 || bad) { bad = true; return 0; }
    }
    chunk--;
    return byte() & 255;
  }
  int bits(int n) {
    while (bitN < n) { bitBuf |= (uint32_t)data() << bitN; bitN += 8; }
    int v = bitBuf & ((1u << n) - 1);
    bitBuf >>= n; bitN -= n;
    return v;
  }
  void endRow() {
    uint8_t *a = line[cur] + 1; const uint8_t *b = line[cur ^ 1] + 1;
    const int f = a[-1];
    if (f > 4) { bad = true; return; }
    for (int i = 0; f && i < rowBytes; i++) {
      const int l = i >= bpp ? a[i - bpp] : 0, u = b[i], c = i >= bpp ? b[i - bpp] : 0;
      int add = f == 1 ? l : f == 2 ? u : (l + u) >> 1;
      if (f == 4) { const int e = l + u - c, pa = abs(e - l), pb = abs(e - u), pc = abs(e - c); add = pa <= pb && pa <= pc ? l : pb <= pc ? u : c; }
      a[i] += add;
    }
    if (!row(wctx, p, y, a) || ++y == p.h) done = true;
    cur ^= 1; fill = 0;
  }
  void put(uint8_t b) {
    win[(out & (WIN - 1)) / PIECE][out & (PIECE - 1)] = b; out++;
    line[cur][fill++] = b;
    if (fill > rowBytes) endRow();
  }
  static void build(Huff &h, const uint8_t *len, int n) {
    uint16_t at[16];
    memset(h.count, 0, sizeof(h.count));
    for (int i = 0; i < n; i++) h.count[len[i]]++;
    h.count[0] = 0; at[1] = 0;
    for (int i = 1; i < 15; i++) at[i + 1] = at[i] + h.count[i];
    for (int i = 0; i < n; i++) if (len[i]) h.sym[at[len[i]]++] = i;
  }
  int symbol(const Huff &h) {
    int code = 0, first = 0, idx = 0;
    for (int l = 1; l < 16 && !bad; l++) {
      code |= bits(1);
      const int n = h.count[l];
      if (code - n < first) return h.sym[idx + code - first];
      idx += n; first = (first + n) << 1; code <<= 1;
    }
    bad = true;
    return 256;
  }
  void tables(int type) {
    if (type == 1) {
      for (int i = 0; i < 288; i++) lens[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
      build(lit, lens, 288);
      memset(lens, 5, 30); build(dist, lens, 30);
      return;
    }
    static const uint8_t ORDER[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    const int nl = bits(5) + 257, nd = bits(5) + 1, nc = bits(4) + 4;
    memset(lens, 0, 19);
    for (int i = 0; i < nc; i++) lens[ORDER[i]] = bits(3);
    if (nl > 286 || nd > 30) { bad = true; return; }
    build(lit, lens, 19);
    for (int i = 0; i < nl + nd && !bad;) {
      int s = symbol(lit), n = 1, v = s;
      if (s == 16) { if (!i) { bad = true; return; } v = lens[i - 1]; n = 3 + bits(2); }
      else if (s == 17) { v = 0; n = 3 + bits(3); }
      else if (s == 18) { v = 0; n = 11 + bits(7); }
      else if (s > 15) { bad = true; return; }
      if (i + n > nl + nd) { bad = true; return; }
      while (n--) lens[i++] = v;
    }
    build(lit, lens, nl); build(dist, lens + nl, nd);
  }
  void inflate() {
    static const uint16_t LBASE[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static const uint8_t LEXT[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const uint16_t DBASE[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    if ((bits(8) & 15) != 8) { bad = true; return; }
    bits(8);
    for (bool last = false; !last && !bad && !done;) {
      last = bits(1);
      const int type = bits(2);
      if (type == 3) bad = true;
      else if (type == 0) {
        bitBuf = 0; bitN = 0;
        int n = bits(16); bits(16);
        while (n-- && !bad && !done) put(bits(8));
      } else {
        tables(type);
        while (!bad && !done) {
          int s = symbol(lit);
          if (bad || s == 256) break;
          if (s < 256) { put(s); continue; }
          if ((s -= 257) > 28) { bad = true; break; }
          int n = LBASE[s] + bits(LEXT[s]);
          const int d = symbol(dist);
          if (bad || d > 29) { bad = true; break; }
          const uint32_t back = DBASE[d] + bits(d < 2 ? 0 : (d >> 1) - 1);
          if (back > out) { bad = true; break; }
          while (n-- && !bad && !done) { const uint32_t q = (out - back) & (WIN - 1); put(win[q / PIECE][q & (PIECE - 1)]); }
        }
      }
    }
  }
  int run() {
    if (u32() != 0x89504E47 || u32() != 0x0D0A1A0A) return PNG_ROWS_BAD;
    memset(line, 0, sizeof(line));
    for (int i = 0; i < 256; i++) p.pal[i][3] = 255;
    for (;;) {
      const uint32_t len = u32(), kind = u32();
      if (bad) return PNG_ROWS_BAD;
      if (kind == 0x49484452) {                    // IHDR
        p.w = u32(); p.h = u32(); p.bits = byte(); p.type = byte(); byte(); byte();
        const int lace = byte(), ch = p.type == 6 ? 4 : p.type == 2 ? 3 : p.type == 4 ? 2 : 1;
        if (bad || lace || p.w < 1 || p.w > 256 || p.h < 1 || p.type > 6 || p.type == 5 || p.type == 1 || (p.type == 3 ? p.bits > 8 : p.bits != 8)) return PNG_ROWS_BAD;
        rowBytes = (p.w * ch * p.bits + 7) >> 3; bpp = ch;
      } else if (kind == 0x504C5445 && len <= 768) { for (uint32_t i = 0; i < len; i++) p.pal[i / 3][i % 3] = byte(); }   // PLTE
      else if (kind == 0x74524E53 && p.type == 3 && len <= 256) { for (uint32_t i = 0; i < len; i++) p.pal[i][3] = byte(); }   // tRNS
      else if (kind == 0x49444154) { chunk = len; break; }   // IDAT
      else { if (kind == 0x49454E44) return PNG_ROWS_BAD; skip(len); }
      skip(4);
    }
    if (!rowBytes) return PNG_ROWS_BAD;
    for (auto &w : win) if (!(w = (uint8_t *)malloc(PIECE))) return PNG_ROWS_MEMORY;
    inflate();
    return done ? PNG_ROWS_OK : PNG_ROWS_BAD;
  }
};
}

int pngRows(PngRead read, void *readCtx, PngRow row, void *rowCtx) {
  Png *z = new (std::nothrow) Png();
  if (!z) return PNG_ROWS_MEMORY;
  z->read = read; z->rctx = readCtx; z->row = row; z->wctx = rowCtx;
  const int r = z->run();
  delete z;
  return r;
}
