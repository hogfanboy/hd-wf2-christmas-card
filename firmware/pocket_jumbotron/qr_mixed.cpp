// A QR code in parts, each in its tightest form (capitals, plain text, digits), which the esp_qrcode API can't do.
// With it the https link of our website fits in 29 x 29 modules, small enough for one P5 panel's 32 rows.
// The generator (qrcodegen, by Project Nayuki) is inside the esp_qrcode library, but its header isn't shipped with the
// Arduino core, so the four functions used are declared here.
#include <stdint.h>
#include <stddef.h>
#include <string.h>
extern "C" {
struct qrcodegen_Segment { int mode; int numChars; uint8_t *data; int bitLength; };
qrcodegen_Segment qrcodegen_makeBytes(const uint8_t data[], size_t len, uint8_t buf[]);
qrcodegen_Segment qrcodegen_makeNumeric(const char *digits, uint8_t buf[]);
qrcodegen_Segment qrcodegen_makeAlphanumeric(const char *text, uint8_t buf[]);
bool qrcodegen_encodeSegmentsAdvanced(const qrcodegen_Segment segs[], size_t len, int ecl, int minVersion, int maxVersion,
                                      int mask, bool boostEcl, uint8_t tempBuffer[], uint8_t qrcode[]);
}
// caps + text + digits as one code of at most 29 modules (version 3); out takes 107 bytes and works as an
// esp_qrcode_handle_t. false = too long.
bool qrMixed(const char *caps, const char *text, size_t textLen, const char *digits, uint8_t out[107]) {
  uint8_t a[48], b[48], c[16], tmp[107];
  if (textLen > sizeof(b) || strlen(caps) > 64) return false;     // (64 capitals = 44 bytes)
  const qrcodegen_Segment s[3] = {qrcodegen_makeAlphanumeric(caps, a), qrcodegen_makeBytes((const uint8_t *)text, textLen, b), qrcodegen_makeNumeric(digits, c)};
  return qrcodegen_encodeSegmentsAdvanced(s, 3, 0, 1, 3, -1, true, tmp, out);
}
