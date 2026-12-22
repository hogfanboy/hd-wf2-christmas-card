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
- **Installer: choose the panel and layout** (the app has it now: Settings > Panels), so a new card can start on P5 panels.
- **Small walls, next steps** (one P5 or two stacked): stocks, setup/address screens and the Waveshare timer in their own 64-wide layouts; app previews drawn at 64x32 / 64x64.
- **Walls, next steps**: 2x videos at full 256x128 on a doubled wall; two different items side by side on wide walls (4x2 P5); 5x5 and 6x4 P5 (raise `WALL_MAX_LEDS`, picture 2x with black sides).
- **Two P2.5 panels on the WF2** (6-bit colour, little RAM left) or its 2nd HUB75 port as a second output.
- **Waveshare option in the USB installer** (today it needs tools/build-waveshare.sh).
- **WF2: USB flash drive** on the card's USB port (ESP32-S3 USB host/OTG) for video storage, like the Waveshare SD card. Check port wiring, 5V power and flash cost.

## Kitchen companion (Waveshare)
A family kitchen display that feels alive and proactive, not a voice assistant: it notices the day and brings content to you.
- **Gentle nudges**: rain in 20 minutes -> umbrella animation + soft chime; trash day; countdowns to holidays/trips.
- **Morning greeting and routines**: first sound in the morning (sound level only, nothing recorded) = greeting with today's weather and reminders; breakfast, after school, dinner, bedtime screens built from the show schedule.
- **Family notes**: a parent sends "Proud of you!" or "Dinner at 6" from their phone; the card chimes softly and shows it.

## Housekeeping
- **Free flash** (approved 2026-11-29, do only when a feature needs room): move the built-in app copy (`/local`, `WEB_INDEX_GZ`, 106 KB) out of firmware; the card downloads it from the website into LittleFS. Risks: `/api/clear` must keep it, a card that never reached the site needs a tiny fallback page. Don't repartition (needs a USB reinstall).

## Dropped (decided with Hog, don't re-propose)
Voice listening, remote control, sports, flights, news/sports tickers, living-window weather, card fetching packs by itself + "new pack" hint, bigger sleigh scene, soft font edges, more weather icon frames, Bluetooth setup, "on this day" photo memories, per-clip crop/zoom, YouTube to the board, fingernail swipe gesture, picture sharing between owners, GitHub/HDPlayer research scan, public-history cleanup, VBUS check, dark-gray/color-depth tests, Huidu WiFi-update (LedArt) long shot (mail a pre-flashed spare instead).
