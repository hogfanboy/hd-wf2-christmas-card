// Pocket Jumbotron card log: a Google Sheet with one row per card, filled in by the cards' daily check-in
// (firmware/pocket_jumbotron/checkin.ino). This is the sheet's script: Extensions > Apps Script. Setup: README.md here.
// The sheet stays private to its owner. The script's web address only takes check-ins; it never shows anyone the list.
const SITE = '';                 // your project's website, for the "Was this you?" email: 'https://<your name>.github.io/<your project>/'
                                 // (setup remembers it: left empty, the one from last time stays)
const SHEET = 'Cards';
const HEAD = ['Name (type it here)', 'Card', 'Status', 'Last seen', 'Software', 'Type', 'Panels', 'Crashes, last 7 days', 'First seen', 'Check-ins', 'Full id', 'Total', 'By day'];   // the last three are hidden
const NOID = 'Without id';       // cards whose owner left out the id: only counted, one row per day
const FIRST = 4;                 // first row with a card: summary, note and headings come before it
const QUIET_DAYS = 2;            // a card silent for this long: one email (a card sends once a day)
const MAX_CARDS = 500;           // the address can be found by strangers: made-up cards can't fill the sheet without end

// Run this once by hand (it also asks for the permission to write in this sheet).
function setup() {
  const ss = SpreadsheetApp.getActive();
  const sh = ss.getSheetByName(SHEET) || ss.insertSheet(SHEET, 0);
  noIdSheet(ss);
  const day = (d) => `SUMPRODUCT(('${NOID}'!A2:A=TEXT(TODAY()-${d},"yyyy-mm-dd"))*'${NOID}'!B2:B)`;   // today isn't over yet: the higher of two days
  sh.getRange('A1').setFormula(`="Cards running: "&COUNTIF(C${FIRST}:C,"On")&" of "&COUNTA(K${FIRST}:K)&IF(MAX(${day(0)},${day(1)})>0,", plus "&MAX(${day(0)},${day(1)})&" without an id","")`).setFontSize(16).setFontWeight('bold');
  sh.getRange('A2').setValue('Each card checks in once a day. On = heard from in the last day and a half. Crashes: 0 is healthy. Type the names in the first column. You get one email when a card has been quiet for ' + QUIET_DAYS + ' days.').setFontColor('#777777');
  sh.getRange(FIRST - 1, 1, 1, HEAD.length).setValues([HEAD]).setFontWeight('bold').setBackground('#1f2a44').setFontColor('#ffffff');
  sh.setFrozenRows(FIRST - 1);
  const rows = sh.getMaxRows() - FIRST + 1;
  for (const c of [2, 5, 6, 7, 11]) sh.getRange(FIRST, c, rows).setNumberFormat('@');   // plain text: 1e12 is an id, not a number
  for (const c of [4, 9]) sh.getRange(FIRST, c, rows).setNumberFormat('mmm d, h:mm am/pm');
  [170, 60, 130, 140, 80, 90, 80, 150, 140, 80, 80, 80, 80].forEach((w, i) => sh.setColumnWidth(i + 1, w));
  sh.hideColumns(11, 3);
  // Rows from before the 7-day count held the total: that becomes the starting point.
  for (let r = FIRST; r <= sh.getLastRow(); r++) {
    if (sh.getRange(r, 11).getValue() !== '' && sh.getRange(r, 12).getValue() === '') { sh.getRange(r, 12).setValue(sh.getRange(r, 8).getValue()); sh.getRange(r, 8).setValue(0); }
  }
  const status = sh.getRange(FIRST, 3, rows);
  const color = (text, back) => SpreadsheetApp.newConditionalFormatRule().whenTextStartsWith(text).setBackground(back).setRanges([status]).build();
  sh.setConditionalFormatRules([color('On', '#c6efce'), color('Quiet', '#ffeb9c'), color('Gone', '#f4c7c3'),
    SpreadsheetApp.newConditionalFormatRule().whenNumberGreaterThan(0).setBackground('#f4c7c3').setRanges([sh.getRange(FIRST, 8, rows)]).build()]);
  for (const t of ScriptApp.getProjectTriggers()) if (['daily', 'watchSite'].includes(t.getHandlerFunction())) ScriptApp.deleteTrigger(t);
  ScriptApp.newTrigger('daily').timeBased().everyDays(1).atHour(8).create();
  const props = PropertiesService.getScriptProperties();
  if (SITE && SITE !== props.getProperty('site')) { props.setProperty('site', SITE.replace(/\/*$/, '/')); props.deleteProperty('offers'); }
  if (!props.getProperty('site')) { console.log('No website at the top of the script: no "Was this you?" emails.'); return; }
  watchSite();
  ScriptApp.newTrigger('watchSite').timeBased().everyMinutes(15).create();
  console.log('Watching ' + props.getProperty('site') + ', software there now: ' + (props.getProperty('offers') || 'none found'));
}

// Every 15 minutes: does the website offer the cards other software than before? Then one email, "Was this you?". It runs at
// Google, so somebody who got into the GitHub account can't switch it off. The first look only remembers what is there.
// Cards install a higher version number by themselves, so the number is what counts, not a rebuilt file.
const OFFERS = { 'firmware/info.json': 'HD-WF2', 'firmware/info-waveshare.json': 'Waveshare' };
function watchSite() {
  const props = PropertiesService.getScriptProperties(), site = props.getProperty('site'), now = Date.now();
  if (!site) return;
  const had = JSON.parse(props.getProperty('offers') || 'null'), has = Object.assign({}, had), news = [];
  let answers = 0;
  for (const file in OFFERS) {
    let v = '';
    try {
      const r = UrlFetchApp.fetch(site + file + '?t=' + now, { muteHttpExceptions: true });
      if (r.getResponseCode() !== 200) continue;
      v = String(JSON.parse(r.getContentText()).version);
    } catch (e) { continue; }                    // no answer, or not a list: the next look is in 15 minutes
    answers++;
    if (!/^[\w.-]{1,20}$/.test(v)) v = 'unreadable';
    if (had && had[file] !== v) news.push('- ' + OFFERS[file] + ': ' + v + ' (before: ' + (had[file] || 'none') + ')');
    has[file] = v;
  }
  const mail = (subject, lines) => MailApp.sendEmail(Session.getEffectiveUser().getEmail(), 'Pocket Jumbotron: ' + subject, lines.join('\n'));
  if (news.length) mail('new software on your website. Was this you?', ['Your website now offers the cards other software:', '', ...news, '',
    'If you published it, there is nothing to do.', '',
    'If you did not, somebody may be in your GitHub account. Cards install new software by themselves between 3:00 and 3:50 AM, so before then:',
    '1. Unplug your cards, and tell friends to unplug theirs.',
    '2. Change your GitHub password and turn on two-factor sign-in: https://github.com/settings/security',
    '3. Sign out everybody else: https://github.com/settings/sessions', '', site]);
  if (answers) {                                 // after the email: if that fails, the next look tries again
    props.setProperty('offers', JSON.stringify(has));
    props.deleteProperty('siteBad');
    return;
  }
  // The website itself is gone: the cards then get no app, stocks or updates. One email after a day.
  const bad = Number(props.getProperty('siteBad')) || 0;
  if (!bad) props.setProperty('siteBad', String(now));
  else if (bad > 1 && now - bad > 864e5) { mail('your website has not answered for a day', ['The cards get their app, stock prices and updates from it: ' + site, 'Weather and clock keep working.']); props.setProperty('siteBad', '1'); }
}

// Every morning: one email if a card went quiet since the last time, or if the daily check of the weather and stock
// sources (tools/source-check/) stopped. Each is told once, and again only after it was back. Cards without an id can't be missed.
function daily() {
  const props = PropertiesService.getScriptProperties(), ss = SpreadsheetApp.getActive(), sh = ss.getSheetByName(SHEET), now = Date.now();
  const n = sh.getLastRow() - FIRST + 1, told = JSON.parse(props.getProperty('told') || '[]'), quiet = [], lines = [];
  for (const r of n > 0 ? sh.getRange(FIRST, 1, n, 11).getValues() : []) {
    const id = String(r[10]), days = (now - new Date(r[3]).getTime()) / 864e5;
    if (!id || !(days > QUIET_DAYS)) continue;
    quiet.push(id);
    if (!told.includes(id)) lines.push('- ' + (r[0] || 'No name yet') + ' (card ' + id.slice(2) + ', software ' + r[4] + '): last heard from ' + Math.floor(days) + ' days ago');
  }
  const body = [];
  if (lines.length) body.push('These cards stopped checking in. Unplugged, moved, or a new WiFi password are the usual reasons.', '', ...lines, '');
  const at = Number(props.getProperty('checkAt')) || 0, dead = at > 0 && now - at > 2 * 864e5;
  if (dead && !props.getProperty('checkTold')) body.push('The daily check of the weather and stock sources has not run for ' + Math.floor((now - at) / 864e5) + ' days. Look at the Actions page of your GitHub repository: "Source check" and "Stock clock".', '');
  if (body.length) MailApp.sendEmail(Session.getEffectiveUser().getEmail(), 'Pocket Jumbotron: ' + (lines.length ? lines.length + (lines.length > 1 ? ' cards' : ' card') + ' went quiet' : 'the daily check stopped'), body.concat(ss.getUrl()).join('\n'));
  props.setProperty('told', JSON.stringify(quiet));   // after the email: if that fails, tomorrow tries again
  if (dead) props.setProperty('checkTold', '1'); else props.deleteProperty('checkTold');
}

// A card's check-in: id=feeed0&board=wf2&fw=1.6.0&panels=p2.5+1x1&crashes=0
function doPost(e) {
  const p = (e && e.parameter) || {};
  if (p.check === '1') { PropertiesService.getScriptProperties().setProperty('checkAt', String(Date.now())); return say('ok'); }   // the daily check of the sources is alive
  if (!/^[a-z0-9]{2,12}$/.test(p.board) || !/^\d{1,3}\.\d{1,3}\.\d{1,3}(-beta\d{1,3})?$/.test(p.fw)) return say('not a check-in');
  const known = p.id !== undefined;              // no id at all: only counted
  const ok = !known || /^[0-9a-f]{6}$/.test(p.id) && /^p[\d.]{1,4} \d{1,2}x\d{1,2}$/.test(p.panels) && /^\d{1,9}$/.test(p.crashes);
  if (!ok) return say('not a check-in');
  const lock = LockService.getScriptLock();      // two cards at once
  lock.waitLock(20000);
  try {
    if (!known) return countOne(p);
    const sh = SpreadsheetApp.getActive().getSheetByName(SHEET);
    const now = new Date(), last = Math.max(sh.getLastRow(), FIRST - 1), n = last - FIRST + 1;
    const ids = n ? sh.getRange(FIRST, 11, n).getDisplayValues().map(r => r[0]) : [];
    let i = ids.indexOf(p.id);
    if (i < 0) {
      if (ids.filter(String).length >= MAX_CARDS) return say('full');
      i = n;
      if (FIRST + i > sh.getMaxRows()) sh.insertRowAfter(sh.getMaxRows());   // (takes over the formats of the row above)
      const r = FIRST + i;
      sh.getRange(r, 11).setNumberFormat('@').setValue(p.id);
      sh.getRange(r, 2).setNumberFormat('@').setValue(p.id.slice(2));        // the same 4 as in the app's card report
      sh.getRange(r, 9, 1, 2).setValues([[now, 0]]);
      sh.getRange(r, 3).setFormulaR1C1('=IF(NOW()-RC[1]<1.5,"On",IF(NOW()-RC[1]<14,"Quiet "&INT(NOW()-RC[1])&" days","Gone quiet"))');
    }
    const r = FIRST + i, count = Number(sh.getRange(r, 10).getValue()) || 0;
    sh.getRange(r, 4, 1, 5).setValues([[now, p.fw, p.board === 'wf2' ? 'Huidu WF2' : p.board === 'waveshare' ? 'Waveshare' : p.board, p.panels, recentCrashes(sh, r, Number(p.crashes), now)]]);
    sh.getRange(r, 10).setValue(count + 1);
    return say('ok');
  } finally { lock.releaseLock(); }
}

function noIdSheet(ss) {
  let sh = ss.getSheetByName(NOID);
  if (sh) return sh;
  sh = ss.insertSheet(NOID, 1);
  sh.getRange(1, 1, 1, 3).setValues([['Day', 'Screens', 'Software']]).setFontWeight('bold').setBackground('#1f2a44').setFontColor('#ffffff');
  sh.getRange(2, 1, sh.getMaxRows() - 1, 3).setNumberFormat('@');
  sh.getRange(2, 2, sh.getMaxRows() - 1).setNumberFormat('0');
  sh.setFrozenRows(1); sh.setColumnWidth(3, 300);
  return sh;
}
// A check-in without an id: today's row goes up by one. A card sends at most one a day. Software reads "wf2 1.6.0: 3, wf2 1.5.1: 1".
function countOne(p) {
  const ss = SpreadsheetApp.getActive(), sh = noIdSheet(ss);
  const day = Utilities.formatDate(new Date(), ss.getSpreadsheetTimeZone(), 'yyyy-MM-dd');
  let r = Math.max(sh.getLastRow(), 1);
  if (r < 2 || sh.getRange(r, 1).getDisplayValues()[0][0] !== day) {
    r++;
    if (r > sh.getMaxRows()) sh.insertRowAfter(sh.getMaxRows());
    sh.getRange(r, 1).setNumberFormat('@').setValue(day);
  }
  const which = p.board + ' ' + p.fw, soft = {};
  for (const part of String(sh.getRange(r, 3).getValue()).split(', ')) { const m = /^(.+): (\d+)$/.exec(part); if (m) soft[m[1]] = +m[2]; }
  if (soft[which] || Object.keys(soft).length < 20) soft[which] = (soft[which] || 0) + 1;
  sh.getRange(r, 2, 1, 2).setValues([[(Number(sh.getRange(r, 2).getValue()) || 0) + 1, Object.keys(soft).map(k => k + ': ' + soft[k]).join(', ')]]);
  return say('ok');
}

// Cards send their crashes since they were new, which says little. The sheet remembers the last total and what was added
// on which day, and shows the last 7 days. A card seen for the first time starts at 0; a lower total = freshly installed.
function recentCrashes(sh, r, total, now) {
  const before = sh.getRange(r, 12).getValue(), today = Math.floor(now / 864e5);
  let days = {};
  try { days = JSON.parse(sh.getRange(r, 13).getValue() || '{}'); } catch (e) { /* edited by hand: start again */ }
  const added = before === '' ? 0 : total >= Number(before) ? total - Number(before) : total;
  if (added) days[today] = (days[today] || 0) + added;
  for (const d in days) if (today - d >= 7) delete days[d];
  sh.getRange(r, 12, 1, 2).setValues([[total, JSON.stringify(days)]]);
  return Object.values(days).reduce((a, b) => a + b, 0);
}

// Opening the address in a browser: shows only that it works.
function doGet() { return say('The Pocket Jumbotron card log is working.'); }

function say(text) { return ContentService.createTextOutput(text); }
