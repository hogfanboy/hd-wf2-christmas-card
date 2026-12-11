# IDEAS.md (parking lot)

Raw, untested ideas parked so they don't derail the current task. Not settled truth.
At the end of a session: promote what was built and verified to PROJECT-NOTES.md, move a new direction to PROGRESS.md, delete the rest.

## Big features (ambitious, roughly in order)
1. **Content packs**: done (0.6.3; source moved to the private repo in 0.9.6, family codes dropped). Next: the card fetches new packs daily by itself (HTTPS on the card; tight on RAM, pause the player while downloading).
2. **Per-family messages**: done in 0.6.3 via `cards` in pack.json. Next: card shows a "new pack for you" hint on the panel.
3. **Show builder**: done in 0.7.0 (messages, clock, countdown, seconds per item). Effects + weather in 0.8.0. Next: two-line messages, drag to reorder.
9. **Finance / market item**: done in 0.9.7 (stocks item, hourly feed on Pages).
5. **Night schedule**: done in 0.7.0.
6. **Updates from GitHub**: one-tap button on the card page done in 0.7.0. Next: card checks by itself.
7. **Short videos**: done in 1.0 (page reads MP4/MOV/WEBM, start + length, up to 30 s). Next: crop/zoom per clip.
8. **Built-in effects library**: done in 0.8.0 (9 effects); 1.0 added sleigh, balloons, aquarium, rain, "match the weather"; 1.0.0-beta7 Christmas lights. Next: bigger full-screen sleigh scene.

## Easier setup (no typing 192.168...)
- QR code on the address screen: done (0.7.1, styles in 0.7.3). Pixel camera app ignores it; try a QR to an https forwarding page on the website.
- Home-screen icon: done on the website (`go.html` + manifest, remembers screens). The card page itself is http, so no install there.
- Bluetooth: Web Bluetooth works on Android Chrome only (not iPhone). BLE stack costs ~30-50 KB RAM (we have ~75 KB free with WiFi); flash for it is fine (content has its own 4.3 MB partition). Only worth it for setup, then BLE off.

## Private content
- The 3 GIFs once in public `content/` are still in public git history (would need a history rewrite + force push).

## Smaller improvements
- Explain the Android "Nearby devices" permission in the website help and on the setup screens.
- **VBUS check**: does the board back-feed the PC port? The install steps unplug the power supply, so it only matters for "Change the WiFi only" (screen stays powered).
- Dark grays weak at the very dark end at 60 Hz. Color depth A/B (8 vs 10/12-bit). Text-heavy GIF cleanup. People with no home WiFi.

## Owners with no computer
Phone OTG install dropped (no iPhone path). Options: borrow any Chrome/Edge computer or a Chromebook; mail-in, or mail them a pre-flashed spare WF2 to swap (1 ribbon + 2 power screws). Long shot: Huidu's own WiFi update (LedArt) with a small stage-1 firmware (Huidu app slots are 1 MB, ours is 1.08 MB). Test only on the spare WF2.

## Separate track: Waveshare ESP32-S3-RGB-Matrix
3 boards ordered (N32R16, microSD, ES8311 audio, USB-C; no speaker included, so a 4–8 Ω speaker is needed). Idea: MJPEG video + audio from SD. Confirm it drives a 128x64 panel (2x 64x64 chained). Don't mix assumptions with the WF2 (it has no PSRAM). Distribute only your own family video, not commercial specials.

**Board arrived 11-24.** Its panel plug is smaller than the panel's HUB75 header (keyed). Before powering: check pin 1 and every signal line against Waveshare's pinout with a meter; don't trust the key alone.

Plan to get it running with our project:
1. Find the board's HUB75 pins, mic/speaker (ES8311 I2S) pins, SD pins and buttons from the Waveshare wiki/schematic.
2. Probe sketch: test card on the 128x64 panel (same chip setup as the WF2?), then a beep, then mic levels.
3. Port the firmware with a board switch (`#if BOARD_WAVESHARE`): pin map, PSRAM on (16 MB lets us skip the WF2's memory tricks), bigger app slot, SD as picture storage.
4. Installer and app: detect the board and show its extra features only when present.

Direction (spitballing, 11-24): a family kitchen display that feels **alive and proactive**, not a voice assistant. The Nest Hub Max waits for you to talk; this one notices the day and brings content to you. No noise meter / stadium stuff.
- **A pixel character that lives on the panel:** reacts to the weather (umbrella in rain, sunglasses in sun, scarf in snow), yawns and sleeps at night, perks up when someone comes into the kitchen, dresses up for holidays and birthdays. This is the wow.
- **Notices people, never listens:** the mic only measures "is the room busy or quiet" (a sound level, nothing recorded or sent). First sound in the morning = good-morning greeting with today's weather and reminders; quiet room = calm screen or dim.
- **Time-of-day routines:** breakfast (weather, "jacket today", school bus countdown), after school, dinner, bedtime wind-down. Built from the show schedule we already have.
- **Proactive nudges:** rain in 20 minutes -> umbrella animation + soft chime; trash day; a birthday shows a celebration all day; countdowns to holidays/trips.
- **Family notes:** a parent sends "Proud of you!" or "Dinner at 6" from their phone; the card chimes softly and shows it when someone is in the room.
- **Memories:** "on this day" family pictures, a different one every morning.
- **Sound = gentle chimes only** (timers, nudges, the character's little noises), plus a kitchen timer from the button or phone.
- Video with sound from SD stays on the list (family videos).

## Parking Lot
- Installer: choose the panel (128x64 P2.5, P3, P4, P5, 64x32, 64x64...: size and resolution) and several panels joined into one display (chain length, rows x columns, which way each panel faces). Firmware would read W/H/layout from NVS instead of constants.
- 2nd HUB75 port on the WF2: find its pins and whether the DMA library can drive two outputs (or chain through it). Long-term goal: a 2x2 panel display (256x128).
- Bring soft font edges back for the huge font only, if it looks better there (`SOFT = { 34: 1 }` in web/pjfont.js).
- Weather icon animation frames beyond the breathing sun (cloud puff wobble, raindrop splash) if the crisp set is liked.
- Research: scan GitHub for projects built on the ESP32-HUB75-MatrixPanel-DMA library, and Huidu's HDPlayer feature list, for things worth adding.
- Share pictures between owners (beta tester ask, 11-24): easiest = a Share button on a picture in the card app (phone share sheet: text/email the file; the friend adds it with + Pictures). Bigger = a shared community pack on GitHub, needs moderation/abuse checks.
- Free flash (approved 2026-11-29, do when a feature needs room or in a slow time; app 1.73 of 1.75 MB): (1) weather icons in `wx_icons.h` as 1 byte/pixel + shared palette like `fx_sprites.h` (now 3 bytes/px, only 2 alpha values, 175 colors): ~60 KB, lossless, change `tools/make-wxicons.mjs` + the draw code. (2) Built-in app copy (`/local`, `WEB_INDEX_GZ`, 106 KB) out of firmware: card downloads it from the website into LittleFS and serves it from there; risks: `/api/clear` must keep it, a card that never reached the site needs a tiny fallback page. Don't repartition: OTA can't change the table, it needs a USB reinstall (wipes pictures/WiFi).
- YouTube link to board (Hog, 2026-12-10): paste a YouTube address and it plays on the Waveshare. Options: (a) home helper (PC/small server, yt-dlp + ffmpeg + tools/make-video.mjs) converts to .pjv and pushes over WiFi (offline-style, reuses the raw video path); (b) live stream via a relay that sends 128x64 raw frames at 24 fps (~0.6 MB/s) over a websocket. Caveat: YouTube terms forbid downloading outside their player, so personal use only, not a shipped feature.
- WF2: if an over-the-air update is too big for the app slot, show a friendly message telling the user to reinstall over USB (needed if we ever repartition).
- Waveshare: longer clips with "Smaller video" (H.264 is ~3x smaller than raw, so the 20 s / 480 frame cap could grow; check PSRAM for the stream + sound).
- Waveshare: preview of a Smaller video (PJV3) read back from the card is blank on the card's http page (VideoDecoder is https-only); a small WebAssembly decoder would fix it.
- WF2: investigate a USB flash drive on the card's USB port (ESP32-S3 USB host/OTG) for video storage, like the Waveshare SD card. Check port wiring, 5V power and flash cost.
