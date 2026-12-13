# IDEAS.md (parking lot)

Raw, untested ideas parked so they don't derail the current task. Not settled truth.
At the end of a session: promote what was built and verified to PROJECT-NOTES.md, move a new direction to PROGRESS.md, delete the rest.
Pruned with Hog on 2026-12-12; dropped ideas are listed at the bottom so they don't come back.

## Character and moments
- **Holiday buddy**: the weather buddy dresses up or does something special on holiday, birthday and countdown days.
- **Celebrate moments**: a small show when a countdown hits zero or a timer ends.
- **"Show what matters right now"**: Hog is still thinking about it.

## Panels and boards
- **Giant clock wall** (Hog builds the hardware later): replace his 32 in x 7 ft WS2812 wall clock with a Waveshare driving P5 panels (64x32 each). 5x5 (320x160) and 6x4 (384x128) worth testing; start test = his 8 spare P5 as 4x2.
- **Installer: choose the panel and layout** (128x64 P2.5, P3, P4, P5, 64x32, 64x64...; chain length, rows x columns, which way each panel faces). Firmware reads W/H/layout from NVS instead of constants.
- **2nd HUB75 port on the WF2**: find its pins and whether the DMA library can drive two outputs (or chain through it). WF2 max = 2 panels.
- **Waveshare option in the USB installer** (today it needs tools/build-waveshare.sh).
- **WF2: USB flash drive** on the card's USB port (ESP32-S3 USB host/OTG) for video storage, like the Waveshare SD card. Check port wiring, 5V power and flash cost.

## Easier everyday use
- **Show builder**: two-line messages, drag to reorder.
- **Explain Android's "Nearby devices" permission** in the website help and on the setup screens.
- **QR through a website link**: the Pixel camera app ignores the card's http QR; try a QR to an https forwarding page on the website.

## Kitchen companion (Waveshare)
A family kitchen display that feels alive and proactive, not a voice assistant: it notices the day and brings content to you.
- **Gentle nudges**: rain in 20 minutes -> umbrella animation + soft chime; trash day; countdowns to holidays/trips.
- **Morning greeting and routines**: first sound in the morning (sound level only, nothing recorded) = greeting with today's weather and reminders; breakfast, after school, dinner, bedtime screens built from the show schedule.
- **Family notes**: a parent sends "Proud of you!" or "Dinner at 6" from their phone; the card chimes softly and shows it.

## Housekeeping
- **Free flash** (approved 2026-11-29, do only when a feature needs room): move the built-in app copy (`/local`, `WEB_INDEX_GZ`, 106 KB) out of firmware; the card downloads it from the website into LittleFS. Risks: `/api/clear` must keep it, a card that never reached the site needs a tiny fallback page. Don't repartition (needs a USB reinstall).
- **Waveshare: blank preview of a Smaller video** (PJV3) read back on the card's http page (VideoDecoder is https-only); a small WebAssembly decoder would fix it.

## Dropped (decided with Hog, don't re-propose)
Voice listening, remote control, sports, flights, news/sports tickers, living-window weather, card fetching packs by itself + "new pack" hint, bigger sleigh scene, soft font edges, more weather icon frames, Bluetooth setup, "on this day" photo memories, per-clip crop/zoom, YouTube to the board, fingernail swipe gesture, picture sharing between owners, GitHub/HDPlayer research scan, public-history cleanup, VBUS check, dark-gray/color-depth tests, Huidu WiFi-update (LedArt) long shot (mail a pre-flashed spare instead).
