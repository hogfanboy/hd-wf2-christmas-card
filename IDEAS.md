# IDEAS.md (parking lot)

Raw, untested ideas parked so they don't derail the current task. Not settled truth.
At the end of a session: promote what was built and verified to PROJECT-NOTES.md, move a new direction to PROGRESS.md, delete the rest.
Pruned with Hog on 2026-12-12; dropped ideas are listed at the bottom so they don't come back.

## Character and moments
- **More walking buddy effects over time** (Hog, 2026-12-22): new little things for the buddy to do on the 12-hour screen (eight toys built 2026-12-23: coffee, kite, skateboard, bubbles, ice cream, puddles, sled, shooting star; ten more 2026-12-24: basketball, balloon, snowball, duck and boots, headphones, nightcap, fireflies, Christmas lights, sleigh, sparkler), on the big panels and one P5. Each needs both sizes and the app preview.
- **"Show what matters right now"**: Hog is still thinking about it.

## Stocks (Hog liked these 2026-12-26 and keeps them in mind; nothing may scroll or look like weather)
- **Closing bell** (suggested first): once each trading day after 3 PM CT the buddy rings a bell, the best stock stands on a podium.
- **Tug of war**: bull against bear, all your stocks pull on one rope; who wins the day shows from across the room.
- **The week as a tennis match**: an up day is a point for the buddy, a down day one for the bear ("BUDDY 3, BEAR 2"). Needs daily prices in the feed.
- **Five holes of golf**: Monday to Friday as a course, up days on the green, down days in the sand. Needs daily prices in the feed.
- **The $100 jar**: "$100 a year ago is $118 today", coins fill a jar. Needs a year of prices in the feed.
- **Overnight price** (Hog, 2026-12-26: hold on to it): a small overnight price next to the official close. Since 2026-12-06 Nasdaq and NYSE Arca trade 23 hours a day, Sunday 9 PM to Friday 8 PM ET (looked up, Sidley); the regular day and its closing price stay. Not checked: whether our price feed has overnight prices.
- **Only speak up when it matters**: no stocks until one moves 3% or so, then the buddy runs in with that one.

## Panels and boards
- **Giant clock wall** (Hog builds the hardware later): replace his 32 in x 7 ft WS2812 wall clock with a Waveshare driving P5 panels (64x32 each). 5x5 (320x160) and 6x4 (384x128) worth testing; start test = his 8 spare P5 as 4x2.
- **Lean weather wall** (waiting until January 2027, Hog): 5x4 or 5x5 P5 at one LED per pixel, only clock, weather and countdown; no photos, video or sound. Leading option: a Raspberry Pi with a Colorlight receiver card instead of the Waveshare. Try it on the 8 spare P5 before buying parts.
- **Installer: choose the panel and layout** (the app has it now: Settings > Panels), so a new card can start on P5 panels.
- **Small walls, next steps** (one P5 or two stacked): the snow globe and the Waveshare's hello/tall clock in their own 64-wide layouts; app previews drawn at 64x32 / 64x64.
- **Walls, next steps**: 2x videos at full 256x128 on a doubled wall; two different items side by side on wide walls (4x2 P5); 5x5 and 6x4 P5 (raise `WALL_MAX_LEDS`, picture 2x with black sides).
- **Two P2.5 panels on the WF2** (6-bit colour, little RAM left) or its 2nd HUB75 port as a second output.
- **Waveshare option in the USB installer** (today it needs tools/build-waveshare.sh).
- **WF2: USB flash drive** on the card's USB port (ESP32-S3 USB host/OTG) for video storage, like the Waveshare SD card. Check port wiring, 5V power and flash cost.

## Kitchen companion (Waveshare)
A family kitchen display that feels alive and proactive, not a voice assistant: it notices the day and brings content to you.
- **Gentle nudges**: trash day; countdowns to holidays/trips.
- **Morning greeting and routines**: first sound in the morning (sound level only, nothing recorded) = greeting with today's weather and reminders; breakfast, after school, dinner, bedtime screens built from the show schedule.

## Housekeeping
- **The card's own WiFi page (`web/wifi.html`), with the next firmware**: Enter/Go on the phone's keyboard does nothing (only the button works), and a password under 8 characters is sent and fails instead of being refused, as the installer now does.
- **Stocks: type any symbol** (today a list of 21): the website's feed is the same file for every card, so it would need a longer list or a file per symbol.
- **Waveshare: stop the panel's refresh before a restart**: it reads PSRAM while the chip shuts down, which may be the watchdog crash seen at restarts after a WiFi update. A guess; try after PR 79.

## Dropped (decided with Hog, don't re-propose)
Voice listening, family notes, remote control, sports, flights, news/sports tickers, living-window weather, card fetching packs by itself + "new pack" hint, bigger sleigh scene, soft font edges, more weather icon frames, Bluetooth setup, "on this day" photo memories, per-clip crop/zoom, YouTube to the board, fingernail swipe gesture, picture sharing between owners, GitHub/HDPlayer research scan, public-history cleanup, VBUS check, dark-gray/color-depth tests, Huidu WiFi-update (LedArt) long shot (mail a pre-flashed spare instead).
