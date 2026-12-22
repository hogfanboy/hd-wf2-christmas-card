// ---------- Start-up, WiFi, address and message screens for small walls (one P5 = 64x32, two stacked = 64x64) ----------
// Drawn straight on the panel, LED by LED (wallDirect), because the player's memory may be gone and the QR screens
// run in fast scan. On a P5 one LED per module is as big as two on a P2.5 panel, so the codes read from just as far.
static const uint32_t SF_GOLD = 0xFF0E00, SF_SKY = 0x000EFF, SF_WHITE = 0xFFFFFF, SF_GREEN = 0x00FF05, SF_PINK = 0xFF0505;   // the FAST_* colors
static bool smLogo() { return wallH() == 64; }
// Up to three centered lines ("" = none); two panels: under the logo if there is one. Lines too long are cut.
static void smNote(const String &a, uint32_t ca, const String &b, uint32_t cb, const String &c, uint32_t cc, bool logo) {
  SmDirect d;
  panel->clearScreen();
  const String *s[3] = {&a, &b, &c};
  const uint32_t col[3] = {ca, cb, cc};
  int n = 0, y0 = 0, h = wallH();
  for (auto p : s) n += p->length() > 0;
  if (logo && smLogo()) { logoIcon(23, 6); y0 = 22; h -= 24; }
  int y = y0 + (h - (n * 10 - 3)) / 2;
  for (int i = 0; i < 3; i++) {
    if (!s[i]->length()) continue;
    String t = *s[i];
    while (smW(t) > 64) t.remove(t.length() - 1);
    smC(t, 32, y, col[i]); y += 10;
  }
}
// Progress bar along the bottom. It only grows, so it is never wiped.
static void smBar(int pct) {
  SmDirect d;
  int y = wallH() - 4, w = 60 * constrain(pct, 0, 100) / 100;
  if (w > 0) pfill(2, y, w, 3, 0x4E, 0xE0, 0x8A);
  if (w < 60) pfill(2 + w, y + 1, 60 - w, 1, 60, 60, 70);
}
static void smUpdating(const String &ver, int pct) {
  if (pct <= 0) {
    if (smLogo()) smNote("UPDATING", SM_GOLD, ver, SM_WHITE, "KEEP IT ON", SM_PINK, true);
    else {
      SmDirect d;
      panel->clearScreen();
      smC("UPDATING", 32, 0, SM_GOLD); smC(ver, 32, 9, SM_WHITE); smC("KEEP IT ON", 32, 18, SM_PINK);
    }
  }
  smBar(pct);
}

// ---- QR codes: one LED per module, centered in a white box ----
static int smQx, smQy, smQw, smQh;
static void smQrDraw(const uint8_t *q) {
  int n = esp_qrcode_get_size(q), x0 = smQx + (smQw - n) / 2, y0 = smQy + (smQh - n) / 2;
  for (int y = 0; y < smQh; y++) for (int x = 0; x < smQw; x++) {      // every LED once, so a redraw doesn't blink
    int mx = smQx + x - x0, my = smQy + y - y0;
    uint8_t v = mx >= 0 && my >= 0 && mx < n && my < n && esp_qrcode_get_module(q, mx, my) ? 0 : 255;
    panel->drawPixelRGB888(smQx + x, smQy + y, v, v, v);
  }
}
static bool smQr(const String &s, int x, int y, int w, int h) {
  smQx = x; smQy = y; smQw = w; smQh = h;
  esp_qrcode_config_t cfg = {smQrDraw, 5, ESP_QRCODE_ECC_LOW};
  return esp_qrcode_generate(&cfg, s.c_str()) == ESP_OK;
}

// Address screen: the https link (the one the Pixel camera opens) in turn with the plain address, like on a 128x64 panel.
// One panel: the https link has the address as one number (192.168.1.2 = 3232235778), so that it fits; go.html knows both.
bool qrMixed(const char *caps, const char *text, size_t textLen, const char *digits, uint8_t out[107]);   // qr_mixed.cpp
static bool smQrLink(int x, int y, int w, int h) {
  uint8_t q[107];
  IPAddress ip = WiFi.localIP();
  uint32_t n = (uint32_t)ip[0] << 24 | (uint32_t)ip[1] << 16 | (uint32_t)ip[2] << 8 | ip[3];
  static const char PATH[] = "hd-wf2-christmas-card/go#";
  if (!qrMixed("HTTPS://HOGFANBOY.GITHUB.IO/", PATH, sizeof(PATH) - 1, String(n).c_str(), q)) return false;
  smQx = x; smQy = y; smQw = w; smQh = h;
  smQrDraw(q);
  return true;
}
static void smAddress() {
  panel->setBrightness8(128);
  if (staSsid.isEmpty()) { smNote("NO WIFI YET", SF_WHITE, "HOLD BUTTON", SF_GOLD, "2 SECONDS", SF_GOLD, true); return; }
  if (WiFi.status() != WL_CONNECTED) { smNote("CAN'T JOIN", SF_PINK, staSsid, SF_WHITE, "HOLD BUTTON", SF_GOLD, true); return; }
  SmDirect d;
  String ip = WiFi.localIP().toString(), url = "HTTP://" + ip;
  if (smLogo()) {
    addrHasQr = smQr(qrSmall ? url : "https://hogfanboy.github.io/hd-wf2-christmas-card/go#" + ip, 0, 0, 40, 41) || smQr(url, 0, 0, 40, 41);
    pfill(40, 0, 24, 41, 0, 0, 0); pfill(0, 41, 64, 23, 0, 0, 0);
    logoIcon(43, 5);
    smC("SCAN", 52, 25, SF_GOLD);
    smC("TO ADD PICS", 32, 45, SF_WHITE);
    int w = digits47(ip, 0, 0, 0, 0, 0, false) - 1, dot = ip.lastIndexOf('.') + 1, x = std::max(0, 32 - w / 2);
    x = digits47(ip.substring(0, dot), x, 56, FAST_SKY, true);
    digits47(ip.substring(dot), w > 64 ? x - 1 : x, 56, FAST_SKY, true);     // the longest addresses are 65 LEDs wide
    return;
  }
  if (!qrSmall && smQrLink(0, 0, 33, 32)) {
    addrHasQr = true;
    pfill(33, 0, 31, 32, 0, 0, 0);
    smC("SCAN", 49, 2, SF_GOLD); smC("ADD", 49, 12, SF_WHITE); smC("PICS", 49, 22, SF_WHITE);
    return;
  }
  addrHasQr = smQr(url, 0, 0, 29, 32);
  pfill(29, 0, 35, 32, 0, 0, 0);
  int cut = ip.indexOf('.', ip.indexOf('.') + 1);      // 192.168 / .50.200
  String a = ip.substring(0, cut), b = ip.substring(cut);
  logoIcon(38, 0);
  digits47(a, 47 - (digits47(a, 0, 0, 0, 0, 0, false) - 1) / 2, 16, FAST_WHITE, true);
  digits47(b, 47 - (digits47(b, 0, 0, 0, 0, 0, false) - 1) / 2, 25, FAST_WHITE, true);
}

// WiFi setup screen: the code that joins the hotspot, in turn with its name and password for phones that can't scan
// (two panels: the code stays up and only the lines under it change).
static int smPortalPage = -1;                    // -1 = a status is up, nothing takes turns
static uint32_t smPortalAt = 0;
static void smHotspot(const char *status) {
  panel->setBrightness8(96);
  smPortalPage = -1;
  if (*status) { String s(status); s.replace(".", ""); smNote("WIFI SETUP", SF_SKY, upcase(s), SF_GREEN, "", 0, true); return; }
  smPortalPage = 0;
  smPortalDraw();
}
static void smPortalDraw() {
  SmDirect d;
  smPortalAt = millis();
  int cut = apSsid.lastIndexOf(' ');               // "Pocket Jumbo 5DF8" on two lines: Pocket / Jumbo 5DF8
  cut = cut > 0 ? apSsid.lastIndexOf(' ', cut - 1) : -1;
  String n1 = cut > 0 ? apSsid.substring(0, cut) : apSsid, n2 = cut > 0 ? apSsid.substring(cut + 1) : String();
  String p1 = apPass.substring(0, 4), p2 = apPass.substring(4), join = "WIFI:T:WPA;S:" + apSsid + ";P:" + apPass + ";;";
  bool tall = smLogo();
  int y = 0;
  if (tall) {
    if (smQr(join, 0, 0, 40, 40)) { pfill(40, 0, 24, 40, 0, 0, 0); logoIcon(43, 5); smC("SCAN", 52, 25, SF_GOLD); }
    y = 40;
    pfill(0, y, 64, 24, 0, 0, 0);
    if (smPortalPage == 0) { smC("TO SET UP", 32, 44, SF_WHITE); smC("HOME WIFI", 32, 54, SF_WHITE); return; }
  } else {
    if (smPortalPage == 0 && smQr(join, 0, 0, 33, 32)) {
      pfill(33, 0, 31, 32, 0, 0, 0);
      smC("SCAN", 49, 2, SF_GOLD); smC("FOR", 49, 12, SF_WHITE); smC("WIFI", 49, 22, SF_WHITE);
      return;
    }
    panel->clearScreen();
  }
  if (!tall || smPortalPage == 1) { smC(n1, 32, y, SF_WHITE); smC(n2, 32, y + 8, SF_WHITE); }
  if (tall && smPortalPage == 1) return;
  if (!tall) y = 16;
  smC("PASSWORD", 32, y, SF_SKY);
  int x = 32 - smW(apPass) / 2;                    // two words in two colors, typed together
  smText(p2, smText(p1, x, y + 8, SF_WHITE), y + 8, SF_GOLD);
}
void smPortalTick() {
  if (smPortalPage < 0 || !wallSmall() || millis() - smPortalAt < (smPortalPage ? 4000 : 6000)) return;
  smPortalPage = (smPortalPage + 1) % (smLogo() ? 3 : 2);
  smPortalDraw();
}

// Startup marquee: like the built-in one (gold POCKET with a shine, sky JUMBOTRON, running red lights, stars), ~5 s.
static void smIntro() {
  SmallView sv;
  const int top = smTall() ? 24 : 3;
  for (uint32_t f = 0; f < 125; f++) {
    memset(canvas, 0, CANVAS_BYTES);
    for (int i = 0; i < 14; i++) pxAdd((i * 37 + 11) % 64, (i * 23 + 5) % vH, 0xFFE696, sin8(f * 5 + i * 90) / 2);
    if (smTall()) {
      static const uint8_t P[5] = {7, 5, 7, 4, 4}, J[5] = {7, 1, 1, 5, 2};
      for (int r = 0; r < 10; r++) for (int c = 0; c < 6; c++) {
        if (P[r / 2] >> (2 - c / 2) & 1) px(25 + c, 6 + r, SM_GOLD);
        if (J[r / 2] >> (2 - c / 2) & 1) px(33 + c, 6 + r, SM_SKY);
      }
      for (int i = 0; i < 16; i++) { px(24 + i, 4, 0xFF3250); px(24 + i, 17, 0xFF3250); if (i < 12) { px(23, 5 + i, 0xFF3250); px(40, 5 + i, 0xFF3250); } }
    }
    smFit("POCKET", 62, {9, 8});
    int w = textWidth("POCKET"), x0 = (vW - w) / 2, shine = (int)(f % 50) * 3 - 20;
    printAt("POCKET", x0, top + pjf->cap, SM_GOLD);
    for (int y = top - 1; y <= top + pjf->cap; y++) for (int k = 0; k < 4; k++) {     // the shine: gold LEDs turn white as it passes
      int x = shine + k - (y - top) / 2;
      if (x >= x0 && x < x0 + w && canvas[y][x][0] == 0xFF && canvas[y][x][1] == 0xBE) px(x, y, 0xFFFFFF);
    }
    smC("JUMBOTRON", vW / 2, top + pjf->cap + 4, SM_SKY);
    int by = top + pjf->cap + 14;
    for (int x = 4; x < vW - 4; x++) if ((x + f / 2) % 6 < 3) px(x, by, 0xFF3250);
    pushCanvas();
    uint32_t t0 = millis();
    while (millis() - t0 < 40) { if (digitalRead(BUTTON_PIN) == LOW) f = 1000; delay(2); }
  }
}
