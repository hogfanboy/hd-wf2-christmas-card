# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

Pocket Jumbotron: replacement firmware for Huidu HD-WF2 LED cards (ESP32-S3, 8 MB flash, no PSRAM, 128x64 HUB75, 1/32 scan).
This folder is the clone of github.com/hogfanboy/hd-wf2-christmas-card (public). Pushing to `main` makes GitHub Actions
build the firmware and publish `docs/` (website + online installer) to GitHub Pages.

**Read [PROGRESS.md](PROGRESS.md) first.** [PROJECT-NOTES.md](PROJECT-NOTES.md) is the spec and settled truth (features, hardware, panel setup, decisions, gotchas); read only the part you need.

## Docs (four files, one job each)
- `CLAUDE.md`: permanent rules and commands only. No brainstorming.
- `PROGRESS.md`: current target, what just broke, next step. If an idea changes direction, replace the old target.
- `PROJECT-NOTES.md`: the spec (acts as the FSD) and settled truth. Add only things that are built and verified; no history or failed attempts.
- `IDEAS.md`: backlog and parking lot for untested ideas. Don't read it unless asked or when picking the next task. When the user says "park this", append one line under "Backlog / Parking Lot" and go back to the current task without discussing it. At session end, if asked, promote verified items to PROJECT-NOTES.md and remove them.

## Rules
- Don't read `firmware/build/`, `tools/node_modules/`, `~/.arduino15`, Arduino `libraries/`, `firmware-backup/` or `media/` unless asked.
- Never commit `media/` (user's pictures) or `firmware-backup/` (Huidu dumps). Commit as hogfanboy (noreply), never the Gmail.
- Before a USB flash, confirm which card is plugged in (`esptool read-mac`); use `flash-watch.ps1 -WaitGone` when switching cards.
- The user judges the panel by eye: give them test-card probes, not photos.
- After any driver, feature or bug fix, update PROGRESS.md (under 60 lines): working state and verified pins, active bug or next task, key decisions (no failed attempts). Then say: "Task complete and PROGRESS.md updated. Ready for /clear."

## Layout
- `firmware/pocket_jumbotron/`: one file per job (map at the top of `pocket_jumbotron.ino`): `board.h` (pins + feature flags per board: code checks HAS_* features, never board names), `pocket_jumbotron.ino` (config, shared types/globals/includes, setup, loop, button), `panel` (chip registers, fast scan), `player` (GIF/.pjm, canvas push), `canvas` (drawing helpers), `effects`, `screens` (text/clock/countdown), `xlive` (the big clocks), `xscenes` (effects as whole scenes; copy in `web/app/9-scenes.js`), `quotes` (stock prices from Yahoo while the market is open), `weather` (the now screen's app copy is `web/app/9-now.js`), `xwindow` ("Open the windows?"; its limits are the `WO_*` numbers at the top, same in `web/app/9-window.js`), `xlook` (the buddies with a large drawing look in), `skyart` (the sun and the clouds, worked out LED by LED; copy in `web/app/2-skyart.js`), `show` (show list format, schedule, time, night mode), `clockchip` (time without WiFi), `net` (WiFi, NVS, hotspot, QR screen), `web` (API, starter page), `timer` (kitchen timer, Waveshare), `gate` (every internet request), `sites` (website addresses, signed moves, the app's copy), `signed.h` (update signatures), `pages.h` (starter page, /repair), `rollback.cpp`, `partitions.csv`. Arduino joins the .ino files in name order, so shared types and globals go in the main file; functions with default arguments need a declaration there. `web_index.h` is generated.
- The card's `/` is a starter page that loads the app from `docs/app/` (built by `tools/build-web.mjs` in CI); `/local` is the built-in copy (Waveshare only, `HAS_LOCAL_APP`; the WF2 has no room, so there the phone's saved copy is the only fallback).
- `web/` pages served by the card (`index.html`, `wifi.html`). The app's code is `web/app/*.js` (joined in name order into one script: 1-preview, 2-effects, 3-weather, 4-show, 5-card); `index.html` holds the markup and CSS. `node tools/build-web.mjs` regenerates `web_index.h` (run after editing `web/`, then recompile).
- Checks: `node tools/test.mjs` (after build-web; CI runs it before publishing): pages parse, effect names and version order match between page and firmware. `node tools/test-app.mjs`: the built app in Chrome against a made-up card (old and new software, WiFi drops). `node tools/test-install.mjs [shots folder]`: the installer page against a made-up card (WiFi step, phones, other browsers).
- Picture packs: the pictures live in the private repo hogfanboy/pocket-jumbotron-content (cloned at `../pocket-jumbotron-content`); CI runs `tools/build-packs.mjs private-content` to publish them to `docs/packs/`. Keep `content/` here empty: never commit pictures to this public repo.
- Every request the firmware makes goes through `gateOpen` (`gate.ino`: allowed addresses, so many an hour); a new source needs a line in its table, and in `sendAppRules` (`web.ino`) when the app asks it too. `tools/test.mjs` checks the first.
- Releases are signed on the owner's computer, never on GitHub (`tools/sign-update.mjs` explains): raise `FW_VERSION`, merge to `main`, then with the fixed copy outside the repo (`S=~/.pocket-jumbotron/signer/tools/sign-update.mjs`) `node $S review`, read what changed, `node $S release --commit=...` (builds and signs here, needs gh) and push `release/`. Cards with "Get new versions first" get it that night, everyone 3 days later (`everyone --hold|--now` changes that). First release with a new way of updating: `--hold`, let a card fetch it from the website, then open it. A test build for a card needs `node $S file <bin> --board=wf2|waveshare`. Never sign a commit nobody looked through; `setup --replace` only after comparing. The private keys never go into the repo, a chat or GitHub. Without `release/keys.json` nothing is signed or checked.
- Never write the website address into code: `tools/site.mjs` works it out from the repository, so a fork uses its own (`PJ_SITE` in the firmware, written to `site_url.h` by build-web, which must run once before the first compile; `SITE` in the app and tools). Friends' code of the installer: `node tools/friend-code.mjs CODE|off`.
- `docs/` website + `install.html` (browser USB installer); `docs/firmware/` is built by `node tools/build-install.mjs` (CI does this).
- `firmware/probes/`: one-off panel probes/tests.

## Build (Arduino CLI, same toolchain as CI: esp32 core 3.3.13, HUB75 DMA 3.1.0)
```bash
A="/c/Users/hogfa/AppData/Local/Programs/arduino-cli/arduino-cli.exe"   # not on PATH
cd firmware && "$A" compile -b "esp32:esp32:esp32s3:FlashMode=dio,FlashSize=8M,CDCOnBoot=cdc,USBMode=hwcdc,PSRAM=disabled" --build-property upload.maximum_size=1835008 --libraries libraries --output-dir build/pocket_jumbotron pocket_jumbotron
```
`upload.maximum_size` = our 1.75 MB app slot; without it arduino-cli refuses apps over 1.25 MB and leaves the old .bin in place.

## Flash / talk to a card (run in a terminal tab the user can see, via `powershell -ExecutionPolicy Bypass -File ...`)
- Firmware: `tools/flash-watch.ps1 -LogSec 300 -Images "0x10000=firmware\build\pocket_jumbotron\pocket_jumbotron.ino.bin"`. A card still on Huidu: start the script, then the user plugs in holding S1.
- Serial log: `tools/serial-log.ps1 -Seconds 600`.
- Over WiFi: firmware `curl -F "firmware=@firmware/build/pocket_jumbotron/pocket_jumbotron.ino.bin" http://<ip>/api/update`. API: `GET /api/info|show|file?name=`, `POST /api/clear|upload|show|play|brightness?v=|settings|update|forget-wifi|restart[?quiet=1]`.
- esptool v5: `%LOCALAPPDATA%\Programs\esptool\esptool-windows-amd64\esptool.exe`. gh: `%LOCALAPPDATA%\Programs\gh\bin\gh.exe`.

## Media and testing without a card
- `node tools/make-gifs.mjs <outDir> <inputs> [--fit=auto|cover|contain]` converts to the card's 128x64 format (output in `media/`).
- `.claude/launch.json`: `fake-card` (port 8090, fake API), `site` (`docs/` on 8080) and `pack-builder` (8095, edits the real content repo; Publish commits + pushes it; the same page is hosted at `/builder/` and uses the GitHub API). Test the builder on a copy: `node tools/pack-builder.mjs <copy folder>`.
- Weather buddies: `python3 tools/make-buddy.py` (needs numpy, ~20 s) writes the golden one (`bud_sprites.h`, `web/budwalk.js`) and every `tools/buddies/<id>.py` as `docs/buddies/<id>.bud` (committed). `tools/buddyart.py` draws the newer ones (razorback, puppy, dino) from shapes, walking size and large. Original characters only: no team logos or mascots.
- Big clocks' digits: `node tools/make-livefont.mjs` writes `live_font.h` + `web/livefont.js`.
- Stocks pictures (bear, rocket, car, coins, bed): `python3 tools/make-stockart.py` (needs numpy) writes `stk_art.h` + `web/app/9-stockart.js`. The scenes are `xstocks.ino` and its copy `web/app/9-stocks.js`: change both.
- Effect sprites: `node tools/make-fxsprites.mjs [preview.png]` writes `fx_sprites.h` + `web/fxsprites.js` (then build-web, recompile). `node tools/fx-render.mjs out.png [frames] [effects]` renders the page's effect code to a PNG.
- Home page demo "Weather buddy": `node tools/make-demo.mjs` (after build-web) records `docs/demo-buddy.png` from the app's preview; `docs/panel.js` plays it.
- Picture conversion (decode, GIF/full-color choice, encoders) is `web/convert.js`, shared by the card app and the pack builder.
