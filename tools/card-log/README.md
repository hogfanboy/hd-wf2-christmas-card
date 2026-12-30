# Card log

A private Google Sheet with one row per card: last seen, software, panels, crashes in the last 7 days. The cards fill it in once a day
(`firmware/pocket_jumbotron/checkin.ino`); owners can leave out the card's id in the app
(Settings > Daily health report). Cards without an id are only counted per day, on the tab "Without id".

1. Open https://sheets.new and name the sheet, for example "Pocket Jumbotron cards".
2. Menu Extensions > Apps Script. Delete what is there, paste all of `Code.gs`, press the save icon.
3. Pick `setup` in the list at the top and press Run. Google asks for permission: choose your account; at "Google hasn't
   verified this app" press Advanced > Go to ... (it is your own script), then Allow.
4. Deploy (top right) > New deployment > gear > Web app. "Execute as": Me. "Who has access": Anyone. Deploy, and copy the
   Web app URL (ends in `/exec`). Opening it says "The Pocket Jumbotron card log is working."
5. Put that URL as the only line in `docs/checkin.txt` and publish. `off` there stops every card's check-in.

The sheet emails you (its owner) in the morning when a card has been quiet for two days, and when the daily check of the weather and
stock sources (`tools/source-check/`) stopped running: at most one email a day, each thing once.

**"Was this you?"** Put your website's address in `SITE` at the top of the script before you run `setup`. Every 15 minutes the sheet
then looks whether the website offers the cards other software, and emails you. It runs at Google, so somebody who got into your GitHub
account can't switch it off. It also tells you when the website hasn't answered for a day. Other software under the same version
number isn't noticed: cards don't install that by themselves.

After changing the script: paste it, save, run `setup` again (it may ask for a new permission), then Deploy > Manage deployments > pencil > Version: New version. A *new deployment* would get another URL.
"Anyone" only lets cards send a check-in; the sheet itself stays private. Someone could send made-up cards: delete those rows.
