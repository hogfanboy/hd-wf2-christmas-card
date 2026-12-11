# PROGRESS

## Working state (2026-12-11: 1.1.7 = WF2 H.264 video + Waveshare H.264/SD, all merged to main; 2026-12-10: 1.1.6 = upload progress bar on the screen + phone; 2026-11-29: 1.1.5 = stork flies all through a baby countdown; 1.1.4 = skip re-sending pictures, every add scrolls into view; 1.1.3 = first show adds a countdown to the next holiday; 1.1.2 = both panel headers (75EX1 + 75EX2); 1.1.1 released; 2026-11-24: 1.1.0; card 2 = 1.1.0, auto-update on; card 1 = dev card)
- **WF2 H.264 video (2026-12-11, released in 1.1.7 with PRs 23-26, on card 2, VERIFIED by Hog 2026-12-11: a 20 s app-made Smaller video plays perfectly):** speed test on card 2 passed (decoder from flash: 4-11 ms/frame, push 9.3, colour 1.9 -> 24 fps on one core; decoder RAM 43 KB with 1 ref, 68 KB with 3). Player `playPjv` (WF2 part of player.ino) reads PJV3 1x from LittleFS a frame at a time, lends the GIF player + `shown` (48 KB) to the decoder. App: WF2 videos = "Smaller video" 1x, no sound; minih264 now writes VUI max_dec_frame_buffering=1 (else tinyH264 reserves 13 pictures = 160 KB). Flash: siscanf (-9.7 KB), rgbLedWrite stub (-21 KB), weather icons as palette (-60 KB, lossless) -> app 1.725 MB with H.264 (110 KB free). WF2 builds now need `--libraries libraries` (tinyh264_wf2). Bench build: tools/build-wf2-h264bench.sh. The WF2 also serves /pjh264.wasm (26 KB; site lacks it until release); app 1.752 MB (83 KB free). Merge order: PR 23 -> 24 -> 26. Next: consolidate WF2 + Waveshare video code (separate thread).
- **Waveshare video (2026-12-10, branch claude/project-thread-pkvx0l, PR into PR 10's branch):** `.pjv` = "PJV1", u16 w, h, frame ms, u16 0, u32 frames, raw RGB888 frames (no codec). Plays from PSRAM (<=9 MB) else streams from LittleFS; 23.8 fps, 0 late on the card. Phone page (`/local` until the card's starter page loads the new app) imports MP4 on a Waveshare as 24 fps, up to 20 s: frame at 4x (512x256), 4x4 box average in linear light, 0.3 unsharp (`decodeVideoHq` in web/convert.js; same math in tools/make-video.mjs). Upload shows a % on the phone and a bar on the panel (`?size=`). Compared by eye on a VHS wedding clip: raw as converted looked best; temporal hold/blend filters (STAB 6-32), blur and frame averaging ghosted faces or blurred them, so STAB=0 (code kept, off). VHS grain is partly a limit of 128x64. Next: Waveshare-side pick of 15/24/30 fps?, longer clips (flash is the limit: 24 KB/frame), YouTube helper parked in IDEAS.md.
- **Upload progress bar (2026-12-10, released in 1.1.6 via PR 19):** page sends `?size=` and shows a % bar (XHR); card draws "Receiving #n" + % + bar, "Saved" at the end. Never fillRect width 0 (library paints the whole row; PROJECT-NOTES gotchas). Verified on card 2.
- **1.1.4 skip re-send (branch claude/project-thread-auxywj):** Send names pictures by a 56-bit hash of their
  bytes (`<14 hex>.gif|pjm`) and calls `POST /api/clear?keep=name:size,...`; the card keeps matching files and answers
  `kept:[...]`, the app uploads only the rest (older cards: no `kept`, everything is sent). Pictures read from the card
  keep their bytes (no re-encode) and are cached in the browser (IndexedDB `pj-pictures`, content names only), so
  reopening the page reads nothing over WiFi. Verified on fake-card (`OLD=1` = older card). On card 1 (app 1.73 MB, 94%); phone Send test pending.
- **First show order (2026-12-07, PR pending, not flashed):** clock, holiday countdown, install-pack pictures, then weather (alerts, rain on the way, 12 hours, 10 days). Weather "here" falls back to Naperville, IL when the IP lookup fails (weather.ino playWeather); cards with a saved city are untouched.
- **1.1.3 first show:** clock, weather, countdown to the next holiday (Match the holiday, Jumbo huge, all year), starter pictures; new page countdowns default to next holiday + Match the holiday. Only the installer image changes: saved shows are untouched. Not flashed to a card yet.
- **beta20 (better effect art + card report), on card 1:** sleigh scene, turkey, bunny + eggs, bats + pumpkins +
  moon, shamrocks, balloons, fish, hearts use shaded sprites from `tools/make-fxsprites.mjs` (1 byte/pixel + palette
  per sprite: 21 KB flash, no RAM; web/fxsprites.js for the page). App 1.64 of 1.75 MB (195 KB free). Art not
  judged by eye yet. Card report: app → "Something wrong? Card report" (Copy / Share); /api/info adds id, rssi,
  chip, app, appMax, boots, lifeCrashes, lastCrash (lifetime, NVS "pjlife"). Verified on card 1.
- **beta19 (holidays):** countdown date can be MM-DD, a US holiday key or `next` (screens.ino HOLIDAYS = page
  3-weather.js list); effect `auto` on a countdown = the holiday's effect; turkey, bunny, bats, shamrocks, flag.
- **beta18 (memory safety):** quiet restart every night at 4 am (after 20 h up; every 3 days with no clock) and at
  once if the biggest free block drops under 12 KB (normal ~32 KB). Quiet = no intro, no address screen, clock kept
  through RTC memory so night mode stays dark. `/api/info` adds up, minHeap, block, boot (power/restart/crash/
  nightly/lowmem), bootWhy, quietRestarts, crashes (since power-on). `POST /api/restart?quiet=1` tests it (verified
  on card 1: boot nightly, count 1). Soak: `tools/soak-log.ps1` (CSV in `soak/`, git-ignored; `-Summary`). Card 1 ran 8.9 h clean (block 31.7 KB,
  0 crashes), then the soak moved to card 2 (family room, 20 items, flash full) on 2026-11-22 10:45, 32 h, tab
  "soak card 2". Loaded card: block 27.6 KB between items, ~17 KB while a .pjm plays; player freed 59 KB.
- Card 1 (FM6124C): 192.168.50.16 / eed0 (USB COM10). Card 2 (RUL6024): 192.168.50.199 / 5df8. Rest: PROJECT-NOTES.md.

- **1.1.2:** same picture on 75EX1 and 75EX2 (Kim, card ad04, blue top half: try 75EX2). Test versions by code
  (About this screen > Install a software update file > Test code = `docs/test/<code>.bin`; "Go back" button).

## Waveshare track (2026-12-10)
- **Merged to main 2026-12-10:** board support (PR 10), raw video (11), sound + IMU (12), video sound (14), fast uploads + video partition (17), snow globe (15). All behind `BOARD_WAVESHARE`; the board never takes website updates. NOT merged: voice commands (PR 13, untested, switches the shared I2S to 16 kHz). SD video storage: see below.
- **Fast video upload (2026-12-10, PR 17, NOT flashed):** measured 110 KB/s: LittleFS 4 KB erases were the limit (25 of 28 s), not WiFi. Fix: raw `video` partition (vstore.ino; 64 KB erases, directory in block 0, first-fit) + `PJV2` RGB565 videos (1/3 smaller; card still plays PJV1) + `POST /api/put` raw body (name/size in X-Name/X-Size headers: the web server parses URL args only after the body) with a core-0 writer task + WiFi sleep off. New table partitions_waveshare_32mb.csv: LittleFS 5 MB, video 11 MB (0x1120000), `model` 3.9 MB reserved for voice (0x1C20000, same as PR 13). Needs a USB reinstall (merged.bin at 0x0; wipes the show). /api/info: rawUp, vtotal, vused, lastUp{bytes,ms,writeMs,eraseMs}. Next: flash, read lastUp, judge 565 banding by eye.
- **Snow globe (2026-12-10, branch claude/project-thread-yflmz1, PR into PR 12's branch, compiled on CI for Waveshare + WF2, NOT flashed):** effect `snowglobe` (full screen only, Waveshare; WF2 plays it as plain snow). Scene painted once (dome, moon, cottage, snowman, pines, wood base); 200 flakes; shake strength = `imuAgit` (sensors.ino); settles in ~8 s; soft tinkle on a shake (`soundTinkle`), show line column 6 `quiet` = silent. Phone preview in web/app/2-snowglobe.js (click = shake). Tune by eye after flashing: shake threshold, flake count, fall speed.
- **Pin map verified by eye** (probe test card perfect on the 128x64 P2.5 panel): HUB75 R1 4 G1 5 B1 6 R2 7 G2 15 B2 16 A 18 B 8 C 3 D 42 E 9 LAT 40 OE 2 CLK 41; BOOT button GPIO0; SD 17/44/1; I2C 47/48; I2S 43/38/21/12, amp enable 11.
- **H.264 video (PJV3, Waveshare only; branch claude/project-thread-0w7kiq = draft PR 22 + fixes, build 10 flashed, Hog OK'd by eye):** tinyH264 (Espressif, prebuilt) runs from IRAM (tools/tinyh264-iram.sh); panel single-buffered to make room. Choppy cause (proven build 7): tinyH264 gives the picture size only on key frames (0x0 otherwise), so 470/480 pictures were skipped; the player remembers the size. Decode + colour run in a task on core 0 into a ring of 3 RGB pictures (PSRAM); core 1 keeps time and pushes. Every clip 23.8 fps, 0 late, incl. 2x (256x128 = full-res colour). Per frame ms (decode/colour on core 0, push on core 1): 1x 3.7/2.5/18.7, 2x 11-13/3.9/15-19. Free internal heap while 2x plays ~27 KB (watch). Checks: `/api/h264bench?crcs=1` + `tools/h264-crc.mjs` (bit-exact vs ffmpeg). App (2026-12-11): video row = "Smaller video" (default) = PJV3 made in the page by minih264 compiled to WebAssembly (tools/pjh264/, 66 KB; WebCodecs only exists on https, the card page is http; card serves /pjh264.wasm on Waveshare, else the website copy; QP 20), ~3x smaller, default; shown only when /api/info has `h264:true`, falls back to raw if it can't load). A PJV3 read back from the card previews blank on http (VideoDecoder is https-only too). Sound rides in the same file (AUD1) for both. Verified by Hog on the board 2026-12-11 (looks good, with sound).
- **Send vs video processing (2026-12-10, PR 21, flashed, verified by Hog):** Send stays disabled ("Wait: getting the pictures ready…") while any item is being read/recorded; items added during a Send wait for it. Upload screen on the double-buffered Waveshare redraws in full (partial redraws flipped back to "Receiving pictures"). Format research: JPEG/H.264 2-3x smaller on the worst-case clip.
- Board: MAC 80:45:6b:61:c8:14, 32 MB flash (needs the flash-mode fix in tools/build-waveshare.sh), 16 MB PSRAM. Factory image backed up in firmware-backup/waveshare-8045-6b61c814-factory.bin.
- **Full firmware flashed and boots** (2026-12-10): `tools/build-waveshare.sh <arduino-cli>` (-DBOARD_WAVESHARE, 6 MB slots from firmware/partitions_waveshare_32mb.csv, 1.74 MB used), flash the .merged.bin at 0x0. Serial: panel ok, LittleFS 20 MB, free heap 223 KB, no WiFi saved yet. WF2 build unchanged.

- **SD video storage (2026-12-11, PR 25):** videos go to SD:/gifs first when a card is in (FAT32), flash video store otherwise. Upload ~414-570 KB/s to SD.
- **Long videos (2026-12-11, branch claude/project-thread-t5eqjo, PR into PR 25's branch, FLASHED to the Waveshare):** `PJV4` = 32-byte header (frame time in us: exactly 24 fps so a film's sound stays in step) + 128x64 RGB565 still + chunks of 48 frames (key frame first) each with its own IMA ADPCM sound (12 KB/s). Board (player.ino playPjv4) reads one chunk ahead on core 0 into an 8-picture ring; sound streams through an 8 s PSRAM ring (sensors.ino soundStream*). Page: clips over 20 s play through ONCE while read (requestVideoFrameCallback, encoded frame by frame, sound recorded and added at the end; keep the page open and on screen); short clips also become PJV4 when /api/info has `pjv4`. Read-back fetches only the start (`/api/file?max=`, X-Full-Size). PC tool: `node tools/make-pjv4.mjs in.mp4 out.pjv --len=600` + `tools/upload-to-card.mjs <ip> out.pjv`. Verified: 10 min of CharlieBrownChristmasStretched (32.9 MB) played 14,400 frames in 600.3 s, 0 late, 0 errors, decode avg 14.4 ms. Merged (PR 27).
- **Faster long videos (2026-12-11, branch claude/project-thread-cjt98t):** reading was ~13.5 of the 17 min for a 25-min movie (ffmpeg.wasm decode, one core, ~2.3x real time). Now up to 4 ffmpeg workers read 20 s pieces at once (pieces = whole chunks, joined in order; output byte-identical to 1 worker) with `-skip_loop_filter all` (~20% faster): 120 s 1080p test clip 54 s -> 20 s on 4 cores. Send works while a long video is read: the page uploads each finished piece (`/api/put` + `X-Append: 1`, SD only, /api/info `putAppend`), file named from source + settings (`it.stream.key`). Fake card test: streamed file identical. Next: Hog flashes the Waveshare and times a 25-min movie (target ~4-5 min).


## Verified pins (HD-WF2)
- HUB75: R1 2, G1 6, B1 10, R2 3, G2 7, B2 11, A 39, B 38, C 37, D 36, E 21, LAT 33, OE 35, CLK 34. S1: GPIO17.

## Key decisions
- Card = display engine; the website = the app (loaded by the card's starter page). No bridge/popups, no https->card.
- LEDs want crisp, high-contrast pixels with black around them: no soft edges, glows or shaded rims (fonts, icons).
- Pictures: GIF unless GIF visibly loses detail; full color only as 4:4:4 JPEG (never the browser's JPEG).
- Fast-scan screens: draw with drawPixelRGB888 and 0/255 colors.
- New cards' first show = loose pictures + "install" packs (pack builder), not hard-coded in the build.
- One firmware and one panel setup for every card. Card stores GIF/JPEG frames, never WEBP (videos too).
- Structs used in function signatures go in the main .ino; no default arguments in other .ino files.
- No sports scores (2026-11-22): people who care have the game on TV.
- Test uploads with curl: `-H "Content-Type: text/plain"` for /api/show, then POST /api/play.

## Next (the user can answer with one of these commands)
00000. **1.1.1 released 11-28 (1.1.5: stork flies the whole countdown)**: baby due date countdown (Holiday > 👶 Baby due date; date `baby:YYYY-MM-DD`, once;
   effect `baby`: stork, footprints, rattles; due day stork behind "TODAY!", then "SOON! ANY DAY NOW" 21 days), names up
   to 40 letters (label slides), new items scroll into view, clock "match the weather". OK'd on card 1. tools/baby-probe.ps1.
0000. **1.1.0 released 11-24 (main = radar branch)**: radar ranges, birthdays & dates, night Off/10/25%, new cards 50%,
   Color tune (defaults = card 2's tuning; details PROJECT-NOTES). Installer step 3 now says "No compatible devices
   found" is normal. 11-24: tester 2 saw "Installing, Done" loop = step 6's example drawing (it repeats); drawing no
   longer shows "Done", drawings captioned "Example drawing"; Connect/Cancel order = Windows; a failed install shows a
   red box + "Copy the technical details"; window drawings use the real title and say "Not a button" (she may have
   clicked the drawn Connect). Starter pictures now keep the pack builder's Fill/Fit (build-install.mjs passed
   none) and GIF/Full color (make-gifs --format=full writes .pjm). New clock + weather (app and first show): theme
   color, Jumbo huge, Match the weather (clock: last weather fetched, else where the screen is: weather.ino
   wxMatchFx; firmware change, not on a card yet). Weather adds alerts + 24 h + 10 days. Item cards (app and pack
   builder): labeled settings, then a bottom bar (Plays/When; Move + Done or Delete).
   Next: tester 2 sends that copy; judge the new card layout on the phone; parked: share pictures.
000. **Soak passed (card 2, 32.3 h, 11-23)**: 0 crashes, flat memory. Card 2's auto-update stays OFF on the beta.
00. **Judge beta17 by eye** - message scrolling and the moons (sun & moon screen).
00a. **"Weather screens look good" / "change X"** - card 1: now, 24 hours sliding, 10 days sliding, details, air,
   sun & moon. Speed, hold times, column width and temperature colors are easy to change.
00. **"QR works close and far" / "change X"** - press S1 on either card; try the phone at 1.5 ft, 4 ft and 7 ft.
0. **"New effects look good" / "change X"** - run `tools/effects-probe.ps1` on card 1 (beta20): sleigh scene, turkey,
   bunny, bats, shamrocks, flag, 3 holiday countdowns, text over the flag, balloons, fish, hearts, text over the
   small sleigh. (Procedural effects like snow, fire, fireworks are already full color, not redone.)
1. **"Fonts/icons look good" / "change X"** - weather + forecast and a Jumbo text item ("use the straight rays").
2. **"Re-add the Christmas pack"** - on the phone page, ★ Get the latest pictures, add Christmas 2026, Send; they
   should now come in as GIF and look like the originals. Try Shuffle at the same time.
