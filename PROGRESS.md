# PROGRESS

## Working state (2026-12-12: main = 1.1.12, released, auto-update on)
- **Released:** 1.1.12 WF2 polish (PR 47): `panel_rows.cpp` pushes whole panel rows, skips unchanged row pairs (smoother scrolling, Hog OK'd on card 2); pictures/video spread dark levels over a 4x4 pattern (`linR/G/B` from applyBrightness; under half a level stays black); update bigger than the app slot = panel says "reinstall over USB", app links the installer (`updTooBig`, `sendFirmware()`); 1.1.11 setup screens in the app colors (logo + why to scan), new phone WiFi page, foolproof button; 1.1.10 clean-up + WF2 Sends ~37% faster (WiFi sleep off); 1.1.9 setup screens (address QR, WiFi-join QR, hotspot `Pocket Jumbo XXXX` + two-word password); 1.1.8 `board.h` feature flags, one video player for both boards; 1.1.7 WF2 H.264 1x + Waveshare H.264/SD/long videos; 1.1.6 upload progress bar; 1.1.5 stork; 1.1.4 skip re-send + picture cache. Older (1.1.0-1.1.3): see PROJECT-NOTES.md.
- **Boards:** WF2 = no PSRAM: GIF/PJM pictures, PJV3 1x read frame by frame from LittleFS, no sound. Waveshare = PSRAM: raw PJV1/2, PJV3 1x/2x on a core-0 ring, PJV4 long videos with sound from SD or the flash video store; never takes website updates.
- **Cards:** card 1 (FM6124C, dev) 192.168.50.16 / eed0 (USB COM10); card 2 (RUL6024) 192.168.50.199 / 5df8; Waveshare MAC 80:45:6b:61:c8:14 (32 MB flash, 16 MB PSRAM, build with `tools/build-waveshare.sh`, flash .merged.bin at 0x0).
- **Flash (WF2):** app ~1.75 of 1.75 MB slot (~83 KB free). Reserve if a feature needs room: drop the built-in `/local` app copy (~116 KB, approved).
- **Video formats:** PJV1 RGB888 / PJV2 RGB565 raw; PJV3 H.264 (app encodes with minih264 wasm, QP 20 at 2x, QP 16 at 1x = WF2 (sharper, ~40% bigger; no RAM for 2x), VUI max_dec_frame_buffering=1); PJV4 = 32-byte header + still + 48-frame chunks with IMA ADPCM sound. PC tools: `make-pjv4.mjs`, `upload-to-card.mjs`, `make-video.mjs`.
- **Pack video clips (PR 34/36, merged):** the pack builder cuts short clips (5-20 s, nudge ±1 s) from a long video with ffmpeg.wasm into 512x288 H.264 MP4s in the pack; phones add a pack clip in the card's best video format. Not yet tried on a card.
- **Uploads:** WF2 `/api/upload` (multipart, `?size=` progress bar); Waveshare `/api/put` (raw body, X-Name/X-Size, `X-Append` for streaming long videos to SD). Send skips pictures the card already has (`/api/clear?keep=`).
- **Waveshare motion controls (PRs 39 + 42, verified by Hog 2026-12-11):** taps by face: right = next, left = previous (during weather: its screens, past the last = next item), top = mute (NVS `mute`), top double = 5-min kitchen timer (sides ±1 min per tap, front pause, top/front double cancel), front = weather now (cached forecast up to 3 h, no wait), front double = hold this item; beeps (quiet when muted). On its side = tall clock; picked up after 10 s still = HI; flat 1.5 s = screen off. IMU 1 kHz; knock = jolt from slow gravity > 0.18 g (sides, front) or first-knock peak > 0.3 g (top: table knocks look like top); a 2nd knock counts after 100 ms if > 1.6x the ringing envelope. Faces on Hog's panel: top -x, left +y, right -y or -z (twist), front +z. Tune: GET `/api/sensors` (faces, raw), POST `?tap=g`, `?flip=1`. Next: spoken prompts instead of beeps (own thread).
- **Waveshare voice (branch 3l79ki, draft PR 45, `HAS_VOICE`; 70cd2fc ran 1 h on the board, no restarts):** say "Hi E S P", chime (ignores mute), then "weather" = the show's weather now (local weather if the show has none). WakeNet + MultiNet called directly (the AFE cost ~40 KB fast RAM); mics ES7210 on the shared 48 kHz I2S bus, `voice.ino` filters to 16 kHz mono; models sent once with POST `/api/voice-model`, copied to PSRAM (flash above 16 MB can't be mapped); voice starts 60 s after boot. GET `/api/voice`, POST `?on=0|1`. Never call `wn->clean` (crashes).
- **Waveshare panel buffers in PSRAM** (`SPIRAM_DMA_BUFFER` + `-Wl,--wrap=Cache_WriteBack_Addr`, in tools/build-waveshare.sh): frees ~60 KB fast RAM (free ~75 KB with voice, block 31.7 KB). `dma_writeback.cpp`: pushCanvas builds each 2 KB row in fast RAM and flushes it once (pixel-by-pixel into PSRAM was 51 ms a frame); unchanged rows skipped. Video 23.8 fps, push 22 ms; weather strip 1-3 late steps of 797. Open: weather alerts fail (HTTP -1) on the Waveshare (0ca2d64 logs the TLS error); 2 s freeze when voice starts.
- **Setup screens in the app's colors (2026-12-11, PR 37, released 1.1.11):** fast scan (2-bit) shows only the low 2 bits of lumConvTab_8bit, so 5 = 1/3, 14 = 2/3 (FAST_* gold/sky/red in net.ino). Address screen: PJ logo + "Scan to add or change pictures" + IP (Hog: no steps, say why). Hotspot screen: logo + "Scan to set up home WiFi", name + password below. wifi.html: app header, numbered steps, 2.4 GHz hint, "not the screen's password".

## Verified pins
- HD-WF2 HUB75: R1 2, G1 6, B1 10, R2 3, G2 7, B2 11, A 39, B 38, C 37, D 36, E 21, LAT 33, OE 35, CLK 34. S1: GPIO17. 75EX2 mirror: R1/G1/B1 4/8/12, R2/G2/B2 5/9/13.
- Waveshare HUB75: R1 4 G1 5 B1 6 R2 7 G2 15 B2 16 A 18 B 8 C 3 D 42 E 9 LAT 40 OE 2 CLK 41; BOOT GPIO0; SD 17/44/1; I2C 47/48; I2S 43/38/21/12, amp enable 11.

## Key decisions
- Card = display engine; the website = the app (loaded by the card's starter page). No bridge/popups, no https->card.
- LEDs want crisp, high-contrast pixels with black around them: no soft edges, glows or shaded rims.
- Pictures: GIF unless GIF visibly loses detail; full color only as 4:4:4 JPEG. Never WEBP on the card.
- Fast-scan screens: draw with drawPixelRGB888 and the FAST_* colors (0/5/14/255 only).
- New cards' first show = loose pictures + "install" packs, not hard-coded in the build.
- One firmware and one panel setup for every WF2 card. Code checks `HAS_*` flags, never board names.
- Structs used in function signatures go in the main .ino; no default arguments in other .ino files; parameter names must not match sketch function names.
- Prove features on the Waveshare first, then bring them to the WF2. Polish over new features.
- No sports scores. Test uploads with curl: `-H "Content-Type: text/plain"` for /api/show, then POST /api/play.

## Next
1. Clean-up pass (2026-12-11, PR 33): removed old probes/tools; WiFi modem sleep off on every board = WF2 Sends 64 -> 88 KB/s (card 2, `tools/upload-speed.mjs`). Raw `/api/put` on WF2 tested: no faster (flash writes ~6.5 of 6.7 s), more RAM: not used.
2. Open asks: judge new effects (`tools/effects-probe.ps1`), fonts/icons, QR distance; tester 2 install report; Hog times a 25-min movie on the Waveshare.
