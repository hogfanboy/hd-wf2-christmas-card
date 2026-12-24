// Video store (HAS_VSTORE boards: Waveshare): a raw flash partition "video" that holds the .pjv videos.
// LittleFS erases 4 KB at a time (about 40 ms each), which capped uploads near 110 KB/s. Here a video is written as
// one run of 64 KB blocks, erased 64 KB at a time (the flash chip's fast erase), with no filesystem overhead.
// Layout: first 64 KB block = directory (magic "VST1", count, entries, crc32; only its first 4 KB sector is used),
// then the videos, each starting on a 64 KB boundary. A video is listed only after it has been written completely,
// so a power cut mid-upload leaves nothing half-listed. Free space is found first-fit between the listed videos.
#if HAS_VSTORE
#define VS_BLOCK 65536u
#define VS_MAX 24
struct VsEntry { char name[40]; uint32_t off, size; };      // 48 bytes; off is from the partition start
static const esp_partition_t *vsPart = nullptr;
static VsEntry vsDir[VS_MAX];
static int vsN = 0;
static bool vsWriting = false;
static uint32_t vsWOff = 0, vsWPos = 0, vsWCap = 0, vsErasedTo = 0;   // current write: start, bytes written, reserved bytes, erased up to (relative to the start)
static char vsWName[40];
static uint32_t vsEraseMs = 0;                                        // time spent erasing in the current/last write

static uint32_t vsCrc(const uint8_t *p, size_t n) { uint32_t c = 0xFFFFFFFFu; while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1))); } return ~c; }
static void vsSaveDir() {
  static uint8_t blk[4096];
  memset(blk, 0xFF, sizeof(blk));
  memcpy(blk, "VST1", 4);
  uint32_t n = vsN; memcpy(blk + 4, &n, 4);
  memcpy(blk + 12, vsDir, sizeof(VsEntry) * vsN);
  uint32_t crc = vsCrc(blk + 12, sizeof(VsEntry) * VS_MAX); memcpy(blk + 8, &crc, 4);   // covers all slots (unused ones are 0xFF)
  esp_partition_erase_range(vsPart, 0, 4096);
  esp_partition_write(vsPart, 0, blk, sizeof(blk));
}
static bool vsBegin() {
  vsPart = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, (esp_partition_subtype_t)0x40, "video");
  if (!vsPart) { Serial.println("No video partition (old layout): videos use the file system"); return false; }
  static uint8_t blk[4096];
  vsN = 0;
  if (esp_partition_read(vsPart, 0, blk, sizeof(blk)) == ESP_OK && !memcmp(blk, "VST1", 4)) {
    uint32_t n, crc; memcpy(&n, blk + 4, 4); memcpy(&crc, blk + 8, 4);
    if (n <= VS_MAX && crc == vsCrc(blk + 12, sizeof(VsEntry) * VS_MAX)) { memcpy(vsDir, blk + 12, sizeof(VsEntry) * n); vsN = n; }
  }
  Serial.printf("Video store: %u KB, %d videos\n", (unsigned)(vsPart->size / 1024), vsN);
  return true;
}
static uint32_t vsTotalBytes() { return vsPart ? vsPart->size - VS_BLOCK : 0; }
static uint32_t vsUsedBytes() { uint32_t u = 0; for (int i = 0; i < vsN; i++) u += (vsDir[i].size + VS_BLOCK - 1) / VS_BLOCK * VS_BLOCK; return u; }
static int vsFind(const String &name) { for (int i = 0; i < vsN; i++) if (name == vsDir[i].name) return i; return -1; }
static void vsRemoveAt(int i) { for (int j = i; j < vsN - 1; j++) vsDir[j] = vsDir[j + 1]; vsN--; memset(&vsDir[vsN], 0xFF, sizeof(VsEntry)); }
// First gap of at least `need` bytes (multiple of 64 KB); returns the offset or 0xFFFFFFFF.
static uint32_t vsAlloc(uint32_t need) {
  uint32_t pos = VS_BLOCK;
  for (;;) {
    uint32_t next = vsPart->size;                              // the next listed video after pos (or the end)
    for (int i = 0; i < vsN; i++) if (vsDir[i].off >= pos && vsDir[i].off < next) next = vsDir[i].off;
    if (next - pos >= need && !(next == pos)) return pos;
    int hit = -1;
    for (int i = 0; i < vsN; i++) if (vsDir[i].off == next) hit = i;
    if (hit < 0) return 0xFFFFFFFFu;
    pos = next + (vsDir[hit].size + VS_BLOCK - 1) / VS_BLOCK * VS_BLOCK;
    if (pos >= vsPart->size) return 0xFFFFFFFFu;
  }
}
static bool vsOpenWrite(const String &name, uint32_t size) {
  if (!vsPart || vsWriting || vsN >= VS_MAX || name.length() >= sizeof(vsDir[0].name) || size == 0) return false;
  uint32_t need = (size + VS_BLOCK - 1) / VS_BLOCK * VS_BLOCK;
  uint32_t off = vsAlloc(need);
  if (off == 0xFFFFFFFFu) return false;
  strncpy(vsWName, name.c_str(), sizeof(vsWName)); vsWName[sizeof(vsWName) - 1] = 0;
  vsWOff = off; vsWPos = 0; vsWCap = need; vsErasedTo = 0; vsEraseMs = 0; vsWriting = true;
  return true;
}
static bool vsWrite(const uint8_t *p, size_t len) {
  if (!vsWriting || vsWPos + len > vsWCap) return false;
  while (vsErasedTo < vsWPos + len) {                          // erase ahead in 64 KB blocks
    uint32_t t = millis();
    if (esp_partition_erase_range(vsPart, vsWOff + vsErasedTo, VS_BLOCK) != ESP_OK) return false;
    vsEraseMs += millis() - t;
    vsErasedTo += VS_BLOCK;
  }
  if (esp_partition_write(vsPart, vsWOff + vsWPos, p, len) != ESP_OK) return false;
  vsWPos += len;
  return true;
}
// ok: list the video (replacing one of the same name). Not ok: forget it (the blocks are simply free again).
static void vsClose(bool ok) {
  if (!vsWriting) return;
  vsWriting = false;
  if (!ok || vsN >= VS_MAX) return;
  int old = vsFind(String(vsWName));
  if (old >= 0) vsRemoveAt(old);
  VsEntry e; memset(&e, 0, sizeof(e));
  strncpy(e.name, vsWName, sizeof(e.name) - 1); e.off = vsWOff; e.size = vsWPos;
  vsDir[vsN++] = e;
  vsSaveDir();
}
static size_t vsRead(int idx, uint32_t pos, void *dst, size_t len) {
  if (idx < 0 || idx >= vsN || pos >= vsDir[idx].size) return 0;
  if (pos + len > vsDir[idx].size) len = vsDir[idx].size - pos;
  return esp_partition_read(vsPart, vsDir[idx].off + pos, dst, len) == ESP_OK ? len : 0;
}
static bool vsReady() { return vsPart != nullptr; }
static uint32_t vsSizeAt(int idx) { return idx >= 0 && idx < vsN ? vsDir[idx].size : 0; }
#else
// No video partition: the store is always empty, so the readers need no board checks.
static const int vsN = 0;
static uint32_t vsEraseMs = 0, vsWPos = 0;            // (never change: no store)
static bool vsOpenWrite(const String &, uint32_t) { return false; }
static bool vsWrite(const uint8_t *, size_t) { return false; }
static void vsClose(bool) {}
static bool vsBegin() { return false; }
static bool vsReady() { return false; }
static int vsFind(const String &) { return -1; }
static size_t vsRead(int, uint32_t, void *, size_t) { return 0; }
static uint32_t vsSizeAt(int) { return 0; }
static uint32_t vsTotalBytes() { return 0; }
static uint32_t vsUsedBytes() { return 0; }
#endif
