// Tiny H.264 encoder for the Pocket Jumbotron app: minih264 (lieff, CC0) compiled to WebAssembly with no libc.
// Works on plain-http pages (WebCodecs' VideoEncoder only exists on https). Output: Annex-B, constrained baseline.
#define H264E_SVC_API 0
#define H264E_MAX_THREADS 0
#define H264E_ENABLE_DENOISE 0
#define MINIH264_IMPLEMENTATION
#include "minih264e.h"
void *memset(void *d, int c, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
void *memmove(void *d, const void *s, size_t n) { unsigned char *p = d; const unsigned char *q = s; if (p < q) while (n--) *p++ = *q++; else { p += n; q += n; while (n--) *--p = *--q; } return d; }
int memcmp(const void *a, const void *b, size_t n) { const unsigned char *p = a, *q = b; for (; n; n--, p++, q++) if (*p != *q) return *p - *q; return 0; }
extern unsigned char __heap_base;
static unsigned char *brk = 0;
static void *grab(unsigned n) {                       // bump allocator; grows wasm memory as needed
  if (!brk) brk = &__heap_base;
  unsigned char *p = (unsigned char *)(((unsigned long)brk + 63) & ~63UL);
  unsigned long end = (unsigned long)p + n, have = __builtin_wasm_memory_size(0) * 65536UL;
  if (end > have && __builtin_wasm_memory_grow(0, (end - have + 65535) / 65536) < 0) return 0;
  brk = (unsigned char *)end; return p;
}
static H264E_persist_t *enc; static H264E_scratch_t *scr; static unsigned char *yuv; static int W, H;
static unsigned char *out; static int outLen;
// Returns the address of the I420 input buffer (w*h*3/2 bytes) or 0.
unsigned char *pj_init(int w, int h, int gop) {
  brk = 0; W = w; H = h;
  H264E_create_param_t cp; memset(&cp, 0, sizeof cp);
  cp.width = w; cp.height = h; cp.gop = gop; cp.const_input_flag = 1;
  int sp, ss; if (H264E_sizeof(&cp, &sp, &ss)) return 0;
  enc = grab(sp); scr = grab(ss); yuv = grab(w * h * 3 / 2);
  if (!enc || !scr || !yuv || H264E_init(enc, &cp)) return 0;
  return yuv;
}
// Encodes the frame in the input buffer at a fixed quantizer; returns the byte count (pj_out() = where), <0 on error.
int pj_encode(int qp, int speed) {
  H264E_run_param_t rp; memset(&rp, 0, sizeof rp);
  rp.encode_speed = speed; rp.qp_min = rp.qp_max = qp; rp.desired_frame_bytes = W * H * 4;
  H264E_io_yuv_t io; io.yuv[0] = yuv; io.yuv[1] = yuv + W * H; io.yuv[2] = yuv + W * H * 5 / 4;
  io.stride[0] = W; io.stride[1] = io.stride[2] = W / 2;
  int e = H264E_encode(enc, scr, &rp, &io, &out, &outLen);
  return e ? -e : outLen;
}
unsigned char *pj_out(void) { return out; }
