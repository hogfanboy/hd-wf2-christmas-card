// Asks every weather, radar and stock source the same questions a card asks and checks that the answers still hold what the
// card reads (.github/workflows/source-check.yml runs it; README.md here). A source that changes its format breaks every
// card at once, and the cards only show older numbers then, so nobody would notice for a while.
//   - The addresses are taken out of the firmware's own code, so they can't drift apart. A source in the firmware that isn't
//     known here fails tools/test.mjs (sources()).
//   - Like the card: no redirects, plain text search instead of a JSON parser, and for https ONLY the certificates built
//     into the firmware. A website that changes its certificate company would lose every card, updates included.
//   - "broken" = an answer the cards can't use. "down" = no answer, too busy, or this computer isn't welcome: may pass.
// Nothing here belongs to one owner: the website is worked out from GITHUB_REPOSITORY (or PJ_SITE for an address of your own).
// Usage: node tools/source-check/check.mjs [--gap=seconds between tries] [--out=report.json] [--ping] [--pretend=id]
//   --ping     tells the card log (docs/checkin.txt) that the check is alive
//   --pretend  spoils this source's answer, to try the alert
import fs from 'node:fs';
import path from 'node:path';
import http from 'node:http';
import https from 'node:https';
import { pathToFileURL, fileURLToPath } from 'node:url';
import { checkSigned, isSigned, keysFor } from '../release.mjs';

const root = path.join(path.dirname(fileURLToPath(import.meta.url)), '../..'), FW = path.join(root, 'firmware/pocket_jumbotron');
const LAT = '39.100', LON = '-94.580', AIRPORT = 'MCI';   // Kansas City: any US town will do
const HOUR = 3600;

// ---------- What the firmware asks for ----------
const code = Object.fromEntries(fs.readdirSync(FW).filter((f) => f.endsWith('.ino')).map((f) => [f, fs.readFileSync(path.join(FW, f), 'utf8')]));
const all = Object.values(code).join('\n');
// Every address that starts with `start`, with the pieces of its line put together: "a=" + x + "&b=" -> "a=&b=".
function urls(start) {
  const out = [];
  for (let i = all.indexOf('"' + start); i >= 0; i = all.indexOf('"' + start, i + 1)) {
    let s = '', p = i;
    for (let m; p < all.length && !';{'.includes(all[p]); p++) if (all[p] === '"' && (m = /^"((?:[^"\\\n]|\\.)*)"/.exec(all.slice(p, p + 2000)))) { s += m[1]; p += m[0].length - 1; }
    out.push(s);
  }
  return out;
}
const one = (start, has = '') => urls(start).find((u) => u.includes(has));
const town = (u) => u && u.replace('latitude=', 'latitude=' + LAT).replace('longitude=', 'longitude=' + LON);
const num = (name) => new RegExp(`\\b${name} = (\\d+)`).exec(all)?.[1];
function certs(name) {
  for (const f of fs.readdirSync(FW).filter((f) => f.endsWith('.h'))) {
    const m = new RegExp(`char ${name}\\[\\] =([^;]*);`).exec(fs.readFileSync(path.join(FW, f), 'utf8'));
    if (m) return [...m[1].matchAll(/"([^"]*)"/g)].map((x) => x[1].replaceAll('\\n', '\n')).join('').match(/-----BEGIN[^]*?-----END CERTIFICATE-----/g);
  }
  throw new Error(`no certificates ${name} in the firmware`);
}
function website() {
  if (process.env.PJ_SITE) return process.env.PJ_SITE.replace(/\/*$/, '/');
  const [owner, repo] = (process.env.GITHUB_REPOSITORY || '').split('/');
  if (!repo) throw new Error('GITHUB_REPOSITORY=<owner>/<repo> is missing');
  const host = owner.toLowerCase() + '.github.io';
  return `https://${host}/${repo.toLowerCase() === host ? '' : repo + '/'}`;
}

// ---------- One request, the way the card does it ----------
class Broken extends Error {}
class Down extends Error {}
let last = null;                                 // the latest answer, for the report
function ask(url, { ca, headers = {}, post, max = 200000, ok = [200] } = {}) {
  return new Promise((done, fail) => {
    last = { url, status: 0, body: '' };
    const lib = url.startsWith('https:') ? https : http;
    const req = lib.request(url, { method: post ? 'POST' : 'GET', ca, agent: false, headers: { 'User-Agent': 'ESP32HTTPClient', ...headers, ...(post && { 'Content-Type': 'application/x-www-form-urlencoded', 'Content-Length': post.length }) } }, (r) => {
      const parts = [];
      r.on('data', (d) => parts.push(d)).on('error', (e) => fail(new Down(`the answer broke off (${e.code || e.message})`))).on('end', () => {
        const raw = Buffer.concat(parts), body = raw.toString('utf8'), s = r.statusCode;
        last = { url, status: s, body };
        if (!ok.includes(s)) {
          const to = s >= 300 && s < 400 ? `, moved to ${r.headers.location} (the cards don't follow)` : '';
          return fail(new (s >= 500 || [401, 403, 408, 429].includes(s) ? Down : Broken)(`answers HTTP ${s}${to}`));
        }
        if (raw.length > max) return fail(new Broken(`answer has ${raw.length} bytes, the cards take ${max}`));
        done({ status: s, body, raw, headers: r.headers });
      });
    });
    req.setTimeout(20000, () => req.destroy(new Down('no answer in 20 seconds')));
    req.on('error', (e) => fail(e instanceof Down ? e : /CERT|SELF_SIGNED|ISSUER|SIGNATURE|ALTNAME/.test(e.code || '') ? new Broken(`its certificate isn't one the cards trust (${e.code})`) : new Down(`no connection (${e.code || e.message})`)));
    req.end(post);
  });
}
const need = (yes, what) => { if (!yes) throw new Broken(what); };

// ---------- Reading like the card (jsonNum, jsonArr, jsonHM in weather.ino) ----------
const part = (b, name) => { const i = b.indexOf(`"${name}":{`); need(i >= 0, `the part "${name}" is missing`); return b.slice(i); };
function number(b, key, lo, hi) {
  const i = b.indexOf(`"${key}":`), v = i < 0 ? NaN : parseFloat(b.slice(i + key.length + 3, i + key.length + 19));
  need(i >= 0, `"${key}" is missing`); need(v >= lo && v <= hi, `"${key}" isn't a sensible number`);
  return v;
}
function list(b, key, n, some = n) {              // n numbers in a row, the first `some` of them not null
  const m = new RegExp(`"${key}":\\[([^\\]]*)\\]`).exec(b);
  need(m, `the list "${key}" is missing`);
  const v = m[1].split(',').map((x) => x.trim());
  need(v.length >= n, `the list "${key}" has ${v.length} values instead of ${n}`);
  need(v.slice(0, some).every((x) => x !== '' && isFinite(x)), `the list "${key}" has gaps`);
}
const clock = (b, key, name) => need(new RegExp(`"${key}":\\["\\d{4}-\\d\\d-\\d\\dT\\d\\d:\\d\\d`).test(b), `the times in "${name}" look different`);
const param = (u, name) => (new URL(u).searchParams.get(name) || '').split(',').filter(Boolean);

const LIMITS = { temperature_2m: [-90, 140], apparent_temperature: [-130, 180], dew_point_2m: [-130, 110], weather_code: [0, 99], is_day: [0, 1], relative_humidity_2m: [0, 100],
  wind_speed_10m: [0, 250], wind_gusts_10m: [0, 350], wind_direction_10m: [0, 360], uv_index: [0, 25] };
async function forecast(u) {
  const { body } = await ask(u, { max: 20000 });
  const cur = part(body, 'current'), hr = part(body, 'hourly'), day = part(body, 'daily'), mn = part(body, 'minutely_15');
  for (const k of param(u, 'current')) number(cur, k, ...(LIMITS[k] || [-1e6, 1e6]));
  for (const k of param(u, 'hourly')) list(hr, k, 25, 20);
  for (const k of param(u, 'minutely_15')) list(mn, k, 9);
  for (const k of param(u, 'daily')) if (k === 'sunrise' || k === 'sunset') clock(day, k, k); else list(day, k, 14, 5);
  clock(hr, 'time', 'hourly'); clock(mn, 'time', 'minutely_15');
  need(cur.indexOf('"temperature_2m":') < 400 && body.indexOf('"minutely_15":{') < body.indexOf('"hourly":{') && body.indexOf('"hourly":{') < body.indexOf('"daily":{'), 'the parts come in another order');
}
async function sky(u) {
  const hr = part((await ask(u, { max: 20000 })).body, 'hourly');
  list(hr, 'cloud_cover', 25, 20); clock(hr, 'time', 'hourly');
}
async function air(u) {
  const { body } = await ask(u, { max: 20000 });
  number(part(body, 'current'), 'us_aqi', 0, 1000);
  const hr = part(body, 'hourly'); list(hr, 'us_aqi', +num('AQ_HOURS'), 10); clock(hr, 'time', 'hourly');
}
// The card takes the title, the end and the kind of each alert as they stream by, in this order.
async function alerts(u) {
  const opt = { ca: certs('SITE_CA'), headers: { 'User-Agent': `PocketJumbotron/1.0 (github.com/${process.env.GITHUB_REPOSITORY || 'copy'})`, Accept: 'application/geo+json' } };
  need(/"features":\s*\[/.test((await ask(u + `${(+LAT).toFixed(4)},${(+LON).toFixed(4)}`, opt)).body), 'the list of alerts is missing');
  const { body } = await ask(new URL('/alerts?status=actual&limit=5', u).href, opt);   // that town may have none: the country's latest
  const f = body.split(/"properties": *\{/).slice(1);
  need(f.length, 'no alerts in the whole country');
  for (const a of f) {
    const at = ['expires', 'ends', 'messageType', 'event'].map((k) => a.search(new RegExp(`"${k}": *("|null)`)));
    need(at.every((x) => x >= 0), 'an alert without its title, kind or end'); need(at.every((x, i) => !i || x > at[i - 1]), 'an alert\'s fields come in another order');
    need(/"expires": *"\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d[+-]\d\d:\d\d"/.test(a), 'an alert\'s end is written differently');
  }
}
// The report the card takes along on the alerts' connection (reportAsk): the newest observation with a rawMessage.
async function report(u) {
  const { body } = await ask(u.replace('%s%.4s', 'K' + AIRPORT), { ca: certs('SITE_CA'), headers: { 'User-Agent': `PocketJumbotron/1.0 (github.com/${process.env.GITHUB_REPOSITORY || 'copy'})`, Accept: 'application/geo+json' } });
  need(/"timestamp": *"/.test(body) && /"rawMessage": *"/.test(body), 'the list of reports looks different');
  const m = /"timestamp": *"([^"]+)",\s*"rawMessage": *"([^"]{10,})"/.exec(body);
  if (!m) throw new Down('none of the last 13 observations has a report');
  need(/^(METAR |SPECI )?K[A-Z0-9]{3} \d{6}Z /.test(m[2]), 'the airport\'s report looks different');
  if (Date.now() - Date.parse(m[1]) > 6 * HOUR * 1000) throw new Down('the airport\'s report is over 6 hours old');
}
async function radar(u) {
  const { body } = await ask(u, { max: 8000 });
  const past = body.slice(body.indexOf('"past"'), body.indexOf(']', body.indexOf('"past"')) + 1);
  need(body.includes('"past"'), 'the list "past" is missing');
  const pics = [...past.matchAll(/"time":(\d+)[^}]*?"path":"([^"]+)"/g)];
  need(pics.length >= 2, 'no radar pictures in the list');
  const [, t, p] = pics.at(-1);
  if (Date.now() / 1000 - t > 2 * HOUR) throw new Down('the newest radar picture is over two hours old');
  const tile = one('http://tilecache').replace('%s', p).replace('%u', '5').replace('%.4f', LAT).replace('%.4f', LON);
  const { raw, headers } = await ask(tile);
  need(raw.readUInt32BE(0) === 0x89504E47, 'a radar picture isn\'t a PNG'); need(+headers['content-length'] > 0, 'a radar picture comes without its size');
  const [w, h, bits, type, lace] = [raw.readUInt32BE(16), raw.readUInt32BE(20), raw[24], raw[25], raw[28]];
  need(w === 256 && h === 256 && !lace && [0, 2, 3, 4, 6].includes(type) && (type === 3 ? bits <= 8 : bits === 8), `a radar picture of another kind (${w} x ${h}, type ${type}, ${bits} bits)`);
}
async function place(u) {
  const { body } = await ask(u, { max: 2000 });
  need(body.includes('"success"'), 'no "success" in the answer');
  number(body, 'lat', -90, 90); number(body, 'lon', -180, 180); number(body, 'offset', -50400, 50400);
  need(/"timezone":"\w+/.test(body) && /"countryCode":"\w\w"/.test(body), 'the time zone or the country is missing');
}
async function airport(u) {
  const { body } = await ask(u.replace('%.4s', AIRPORT), { max: 3000 });
  need(body.startsWith('station,valid,metar'), 'the list of reports starts differently');
  const l = body.trim().split(/\r?\n/).slice(1).map((x) => x.split(',')).sort((a, b) => (a[1] < b[1] ? 1 : -1))[0];
  if (!l) throw new Down('no report from the airport in the last 2 hours');
  need(/^\d{4}-\d\d-\d\d \d\d:\d\d$/.test(l[1]) && /^(METAR |SPECI )?K[A-Z0-9]{3} \d{6}Z /.test(l[2]), 'the airport\'s report looks different');
}

// ---------- Stocks ----------
const symbols = async (site) => (await ask(site + 'feeds/markets.txt', { ca: certs('SITE_CA'), max: 8000 })).body.split('\n').filter((l) => l && l[0] !== '@').map((l) => l.split('\t'));
let yahoo = null;                                // S&P 500's time there, to compare the website with
async function live(u, site) {
  const syms = (await symbols(site)).map((l) => l[0]), per = +num('LIVE_MAX');
  for (let i = 0; i < syms.length; i += per) {
    const some = syms.slice(i, i + per), { body } = await ask(u + some.map(encodeURIComponent).join(','), { ca: certs('QUOTE_CA'), max: 12000 });
    for (const s of some) {                      // liveRead, quotes.ino
      const k = body.indexOf(`"symbol":"${s}"`); need(k >= 0, `${s} is missing`);
      const o = body.slice(body.lastIndexOf('{', k), body.indexOf('}', k));
      const v = ['"timestamp":\\[', '"close":\\[', '"chartPreviousClose":'].map((x) => +(new RegExp(x + '([\\d.]+)').exec(o)?.[1] || 0));
      need(v[0] > 1.7e9 && v[1] > 0 && v[2] > 0, `${s} comes without its price, time or last close`);
      if (s === '^GSPC') yahoo = v[0];
    }
  }
}
async function prices(site) {
  const l = await symbols(site), now = Date.now() / 1000, by = Object.fromEntries(l.map((f) => [f[0], f]));
  need(l.length >= 10, `only ${l.length} stocks in the website's list`);
  for (const f of l) need(f.length >= 10 && +f[2] > 0 && isFinite(f[4]) && +f[6] > 1.7e9, `${f[0]}: a line the cards can't read`);
  if (by['BTC-USD'] && now - by['BTC-USD'][6] > 24 * HOUR) throw new Broken(`the website's prices stopped ${Math.round((now - by['BTC-USD'][6]) / HOUR)} hours ago (tools/build-feeds.mjs keeps the old ones when Yahoo's answers don't fit)`);
  if (yahoo && by['^GSPC'] && yahoo - by['^GSPC'][6] > 3 * HOUR) throw new Down('the website\'s S&P 500 is hours behind Yahoo\'s');
}

// ---------- Our own website ----------
async function updates(site) {
  const ca = certs('SITE_CA'), want = /FW_VERSION = "([^"]+)"/.exec(all)[1];
  // Signed releases (tools/release.mjs): what is offered must carry this copy's signature, and who gets it when is in release/.
  const keys = keysFor();
  for (const [board, info] of [['wf2', 'firmware/info.json'], ['waveshare', 'firmware/info-waveshare.json'], ...(keys.length ? [['wf2', 'firmware/info-early.json'], ['waveshare', 'firmware/info-waveshare-early.json']] : [])]) {
    const { body } = await ask(site + info, { ca, max: 2000 });
    let j; try { j = JSON.parse(body); } catch { throw new Broken(`${info} can't be read`); }
    need(j.version && j.app?.file && j.app.size > 100000, `${info} lacks the version or the file`);
    const { raw, headers } = await ask(site + 'firmware/' + j.app.file, { ca, max: 8e6 });
    need(raw.length === j.app.size && +headers['content-length'] === j.app.size, `${j.app.file} isn't as long as ${info} says`);
    last = { url: site + info, status: 200, body };
    if (keys.length) {
      const f = path.join(root, 'release', board + '.json'), o = fs.existsSync(f) && JSON.parse(fs.readFileSync(f, 'utf8'));
      const due = o && (info.includes('-early') || (o.everyone !== 'hold' && Date.now() >= Date.parse(o.everyone)));
      if (isSigned(raw) && !checkSigned(raw, board, j.version, keys)) throw new Broken(`${info} offers software with a wrong signature: was the website changed by somebody else?`);
      if (due && !isSigned(raw)) throw new Down(`${info} still offers software that isn't signed`);
      if (due && j.version !== o.version) throw new Down(`${info} still has ${j.version}, signed is ${o.version}`);
    } else if (j.version !== want) throw new Down(`the website still has ${j.version}, the code is ${want}`);
  }
}
async function checkin(site) {
  const to = (await ask(site + 'checkin.txt', { ca: certs('SITE_CA'), max: 300 })).body.trim();
  if (!to.startsWith('https://script.google.com/macros/s/')) return 'off';
  await ask(to, { ca: certs('GOOGLE_CA'), ok: [200, 302], ...(opt.ping && { post: 'check=1' }) });
  last.url = 'the address in docs/checkin.txt';
}

// id, name for people, the address in the firmware (null = our website), the check
export function sources() {
  // The weather's address and the question are apart in the firmware, as the service can be moved (sites.ino weatherAt, airAt).
  const at = (name, q, has = '') => { const base = new RegExp(`String ${name}\\(\\) \\{[^}]*"(http:[^"]+)"`).exec(all)?.[1], u = one(q, has); return base && u && base + u; };
  const l = [
    ['forecast', 'Weather forecast (Open-Meteo)', town(at('weatherAt', '/v1/forecast?', 'minutely_15')), forecast],
    ['sky', 'Clouds by the hour (Open-Meteo, US)', town(at('weatherAt', '/v1/forecast?', 'ncep_nbm')), sky],
    ['air', 'Air quality (Open-Meteo)', town(at('airAt', '/v1/air-quality?')) + num('AQ_HOURS'), air],
    ['alerts', 'Weather alerts (weather.gov)', one('https://api.weather.gov/alerts')?.replace(/point=.*/, 'point='), alerts],
    ['report', 'Airport reports (weather.gov)', one('https://api.weather.gov/stations'), report],
    ['radar', 'Rain radar (RainViewer)', one('http://api.rainviewer.com/'), radar],
    ['place', 'Town and time zone (ip-api)', one('http://ip-api.com/'), place],
    ['live', 'Live stock prices (Yahoo)', one('https://query1.finance.yahoo.com/'), live],
    ['prices', 'Stock prices on the website', null, prices],
    ['updates', 'Updates on the website', null, updates],
    ['checkin', 'Daily health report (Google)', null, checkin],
  ];
  if (all.includes('"http://mesonet.agron.iastate.edu/')) l.splice(2, 0, ['airport', 'Airport reports, backup (Iowa State)', one('http://mesonet.agron.iastate.edu/'), airport]);
  const known = /open-meteo\.com|api\.weather\.gov|rainviewer\.com|ip-api\.com|yahoo\.com|mesonet\.agron|github\.io|script\.google\.com|192\.168\.4\.1|w3\.org/i;
  const strange = [...new Set([...all.matchAll(/"(https?:\/\/[a-z0-9.-]+\.[a-z0-9]+)/gi)].map((m) => m[1]))].filter((u) => !known.test(u));
  if (strange.length) throw new Error('not in tools/source-check/check.mjs yet: ' + strange.join(', '));
  for (const [id, , u] of l) if (u === undefined || (u && !URL.canParse(u))) throw new Error(`no address for "${id}" in the firmware`);
  return l;
}

const opt = Object.fromEntries(process.argv.slice(2).map((a) => /^--(\w+)(?:=(.*))?$/.exec(a)).filter(Boolean).map((m) => [m[1], m[2] ?? true]));
async function main() {
  const site = website(), gap = +(opt.gap ?? 120), report = [];
  let left = sources();
  if (opt.pretend && !left.some((s) => s[0] === opt.pretend)) throw new Error(`--pretend=${opt.pretend}: no such source`);
  for (let t = 1; left.length && t <= 3; t++) {
    if (t > 1) await new Promise((r) => setTimeout(r, gap * 1000));
    const again = [];
    for (const s of left) {
      const [id, name, url, test] = s;
      last = null;
      let state = 'ok', what = '';
      try {
        if (opt.pretend === id) { last = { url: url || site, status: 200, body: '(made up)' }; throw new Broken('a made-up fault, to try the alert'); }
        if (await (url ? test(url, site) : test(site)) === 'off') state = 'off';
      } catch (e) {
        if (!(e instanceof Broken || e instanceof Down)) throw e;
        state = e instanceof Broken ? 'broken' : 'down'; what = e.message;
      }
      console.log(`${state.padEnd(6)} ${name}${what ? ': ' + what : ''}${state === 'ok' || state === 'off' ? '' : `   (try ${t} of 3)`}`);
      if (state !== 'ok' && state !== 'off' && t < 3) { again.push(s); continue; }
      report.push({ id, name, state, what, ...(what && last && { url: last.url, status: last.status, answer: last.body.slice(0, 1500) }) });
    }
    left = again;
  }
  if (opt.out) fs.writeFileSync(opt.out, JSON.stringify({ at: new Date().toISOString(), test: !!opt.pretend, sources: report }, null, 1));
  if (process.env.GITHUB_STEP_SUMMARY) fs.appendFileSync(process.env.GITHUB_STEP_SUMMARY, '| Source | |\n|---|---|\n' + report.map((r) => `| ${r.name} | ${r.state === 'ok' ? 'works' : r.state + (r.what ? ': ' + r.what.replaceAll('|', '/') : '')} |`).join('\n') + '\n');
}
if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) await main();
