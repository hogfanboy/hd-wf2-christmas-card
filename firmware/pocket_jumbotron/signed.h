// Signed updates: with a key in the build (PJ_KEY_N, site_url.h, from release/keys.json) the card only takes software made with
// that key, over WiFi: at night, from the app and as a file. So whoever gets hold of the website still can't put anything on
// the cards. Without a key (a copy of the project that never made one) every file is taken, as before. USB always works.
// A signed file ends with 128 more bytes (tools/release.mjs): "PJSIGN1\0", board[16], version[24], length of the signature,
// signature[72] (ECDSA P-256, DER), 7 x 0. Signed is everything before the length: the software, board and version.
#pragma once
#include "mbedtls/sha256.h"
#include "mbedtls/pk.h"

// Is sig this copy's signature of the hash d? Without a key in the build: always yes, as before there were any.
static bool keySigned(const uint8_t d[32], const uint8_t *sig, size_t len) {
#if PJ_KEY_N
  static const uint8_t KEYS[PJ_KEY_N][91] = PJ_KEYS;
  bool ok = false;
  for (int i = 0; i < PJ_KEY_N && !ok; i++) {
    mbedtls_pk_context pk; mbedtls_pk_init(&pk);
    ok = !mbedtls_pk_parse_public_key(&pk, KEYS[i], sizeof(KEYS[i])) && !mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, d, 32, sig, len);
    mbedtls_pk_free(&pk);
  }
  return ok;
#else
  return true;
#endif
}
struct SignedFile {
  static const size_t TAIL = 128, NAMED = 48;
  mbedtls_sha256_context sha; uint8_t tail[TAIL]; size_t n = 0; bool open = false;
  ~SignedFile() { end(); }
  void end() { if (open) mbedtls_sha256_free(&sha); open = false; }
  void begin() { end(); mbedtls_sha256_init(&sha); mbedtls_sha256_starts(&sha, 0); n = 0; open = true; }
  void add(const uint8_t *p, size_t len) {         // the last 128 bytes so far wait in tail[]
    if (!open) return;
    if (len >= TAIL) {
      mbedtls_sha256_update(&sha, tail, n); mbedtls_sha256_update(&sha, p, len - TAIL);
      memcpy(tail, p + len - TAIL, TAIL); n = TAIL; return;
    }
    if (n + len > TAIL) { const size_t out = n + len - TAIL; mbedtls_sha256_update(&sha, tail, out); memmove(tail, tail + out, n - out); n -= out; }
    memcpy(tail + n, p, len); n += len;
  }
  // nullptr = fine, else why not, in plain words. version: what it must say it is (nullptr = any).
  const char *check(const char *board, const char *version) {
#if PJ_KEY_N
    const char *const NO = "this file isn't signed for this screen";
    if (!open || n != TAIL || memcmp(tail, "PJSIGN1", 8) || tail[23] || tail[47] || tail[48] > 72) return NO;
    uint8_t d[32];
    mbedtls_sha256_update(&sha, tail, NAMED); mbedtls_sha256_finish(&sha, d); end();
    if (!keySigned(d, tail + 49, tail[48])) return NO;
    if (strcmp((char *)tail + 8, board)) return "this update is for a different board";
    if (version && strcmp((char *)tail + 24, version)) return "this file is another version than the website says";
#endif
    return nullptr;
  }
};
