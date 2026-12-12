// PC check of the card's living-window renderer (firmware/pocket_jumbotron/window_core.h).
// g++ -O2 -I../../firmware/pocket_jumbotron winsim.cpp -o winsim && ./winsim window.pjw out <frames> [hour]
// Writes out/0000.ppm ... (the 30 s demo day at 24 fps, or still frames at one hour).
#include <stdio.h>
#include <chrono>
#include "window_core.h"
static FILE *F;
static bool rd(void *, uint32_t off, void *dst, uint32_t n) { fseek(F, off, SEEK_SET); return fread(dst, 1, n, F) == n; }
int main(int argc, char **argv) {
  F = fopen(argv[1], "rb"); if (!F) return 1;
  static win::Scene s;
  if (!win::loadScene(s, rd, nullptr)) { puts("load failed"); return 1; }
  printf("RAM %u bytes\n", s.bytes);
  int n = argc > 3 ? atoi(argv[3]) : 720; float fixed = argc > 4 ? atof(argv[4]) : -1;
  static uint8_t img[win::H][win::W][3];
  double tot = 0;
  for (int i = 0; i < n; i++) {
    float hh = fixed >= 0 ? fixed : 6.5f + 24.0f * i / n, t = i / 24.0f * 3;
    win::Weather w = win::demoWeather(fixed >= 0 ? (fixed < 6.5f ? fixed + 24 : fixed) : hh);
    auto a = std::chrono::steady_clock::now();
    win::setFrame(s, hh, t, w); win::render(s, img);
    tot += std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count();
    char p[256]; snprintf(p, sizeof p, "%s/%04d.ppm", argv[2], i);
    FILE *o = fopen(p, "wb"); fprintf(o, "P6 %d %d 255\n", win::W, win::H); fwrite(img, 1, sizeof img, o); fclose(o);
  }
  printf("%.2f ms/frame on this PC\n", tot / n * 1000);
}
