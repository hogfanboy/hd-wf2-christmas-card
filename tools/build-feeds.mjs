// Builds the small text feeds the card fetches over HTTPS from the website (docs/feeds/, published by CI hourly):
//   markets.txt       one symbol per line: "SYM<TAB>label<TAB>price<TAB>change<TAB>pct<TAB>spark<TAB>time<TAB>state<TAB>part<TAB>line"
//                     spark = today's prices as comma-separated 0-15 (0 = day low, 15 = day high), up to 32 points (firmware up to 1.6.0)
//                     time  = when the price was made (seconds since 1970); state = o (still trading) or c (closed: that day's last price)
//                     part  = how much of the trading day is over, 0-100; line = the day again, finer: one character for the
//                     close before and one per price, '0' (day low) to 'o' (day high)
//                     Firmware up to 1.6.0 drops the whole file over 8,000 bytes: 21 symbols are about 4,000.
//   index.json        what's there (the page's Stocks picker reads it)
// A source that fails keeps the last published copy (fetched back from the website), so one bad hour
// doesn't blank the screens. Never fails the CI run.
// Usage: node tools/build-feeds.mjs
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.join(path.dirname(fileURLToPath(import.meta.url)), '..');
const out = path.join(root, 'docs/feeds');
const SITE = 'https://hogfanboy.github.io/hd-wf2-christmas-card/feeds/';
const UA = { 'User-Agent': 'Mozilla/5.0 (PocketJumbotron feed builder)' };

// Yahoo symbol, label on the panel (short: 128 px wide).
export const MARKETS = [
  ['^GSPC', 'S&P 500'], ['^DJI', 'DOW'], ['^IXIC', 'NASDAQ'], ['^RUT', 'RUSSELL 2000'],
  ['AAPL', 'APPLE'], ['MSFT', 'MICROSOFT'], ['NVDA', 'NVIDIA'], ['GOOGL', 'GOOGLE'], ['AMZN', 'AMAZON'],
  ['META', 'META'], ['TSLA', 'TESLA'], ['BRK-B', 'BERKSHIRE'], ['WMT', 'WALMART'], ['DIS', 'DISNEY'],
  ['F', 'FORD'], ['GM', 'GM'], ['BA', 'BOEING'], ['COST', 'COSTCO'],
  ['BTC-USD', 'BITCOIN'], ['GC=F', 'GOLD'], ['CL=F', 'OIL'],
];

async function get(url, ms = 15000) {
  const r = await fetch(url, { headers: UA, signal: AbortSignal.timeout(ms) });
  if (!r.ok) throw new Error(`HTTP ${r.status}`);
  return r.text();
}
async function keepOld(file, why) {
  console.log(`  ${file}: ${why}; keeping the published copy`);
  try { fs.writeFileSync(path.join(out, file), await get(SITE + file)); return true; } catch { console.log(`  ${file}: no published copy either`); return false; }
}

async function chart(sym, query) {
  const r = JSON.parse(await get(`https://query1.finance.yahoo.com/v8/finance/chart/${encodeURIComponent(sym)}?${query}`)).chart?.result?.[0];
  if (typeof r?.meta?.regularMarketPrice !== 'number') throw new Error('no price');
  const close = r.indicators?.quote?.[0]?.close || [];
  return { m: r.meta, pts: (r.timestamp || []).map((t, i) => [t, close[i]]).filter(p => typeof p[1] === 'number') };
}
const thin = (l, n) => { const step = Math.max(1, Math.ceil(l.length / n)), o = l.filter((_, i) => i % step === 0); if (l.length && (l.length - 1) % step) o.push(l[l.length - 1]); return o; };

async function quote(sym, label) {
  let { m, pts } = await chart(sym, 'range=1d&interval=5m');
  const price = m.regularMarketPrice, at = m.regularMarketTime, now = Date.now() / 1000, hours = m.currentTradingPeriod?.regular;
  const always = m.instrumentType === 'CRYPTOCURRENCY' || m.instrumentType === 'FUTURE';   // (nearly) around the clock
  let prev = m.chartPreviousClose ?? m.previousClose;
  if (!always && (pts.length < 2 || prev === price)) {   // before the opening bell "today" can be empty: the last day that traded
    try {
      const day = (t) => Math.floor((t + (m.gmtoffset || 0)) / 86400);
      const week = await chart(sym, 'range=5d&interval=5m'), days = await chart(sym, 'range=5d&interval=1d');
      const p = week.pts.filter(x => day(x[0]) === day(at)), before = days.pts.filter(x => day(x[0]) < day(at)).pop();
      if (p.length > 1 && before) { pts = p; prev = before[1]; }
    } catch (e) { console.log(`  ${sym}: last trading day: ${e.message}`); }
  }
  if (typeof prev !== 'number') throw new Error('no close before');
  const open = always || !!(hours && now >= hours.start && now < hours.end && at >= hours.start);
  const part = always || !open ? 100 : Math.max(1, Math.min(100, Math.round((at - hours.start) / (hours.end - hours.start) * 100)));
  const v = pts.map(p => p[1]);
  const scaled = (l, top) => { const lo = Math.min(...l, prev), hi = Math.max(...l, prev); return (x) => hi > lo ? Math.round((x - lo) / (hi - lo) * top) : top >> 1; };
  const sm = thin(v, 32), spark = sm.map(scaled(sm, 15)).join(',');
  const fine = thin(v, 48), line = fine.length > 1 ? [prev, ...fine].map(scaled(fine, 63)).map(x => String.fromCharCode(48 + x)).join('') : '';
  const dec = price >= 1000 ? 0 : 2;
  return [sym, label, price.toFixed(dec), (price - prev).toFixed(dec), ((price - prev) / prev * 100).toFixed(2), spark, at || '', open ? 'o' : 'c', part, line].join('\t');
}

fs.mkdirSync(out, { recursive: true });
const index = { built: new Date().toISOString(), markets: [] };
const lines = [];
for (const [sym, label] of MARKETS) {
  try { lines.push(await quote(sym, label)); } catch (e) { console.log(`  ${sym}: ${e.message}`); }
}
if (lines.length >= MARKETS.length / 2) { fs.writeFileSync(path.join(out, 'markets.txt'), lines.join('\n') + '\n'); console.log(`  markets.txt: ${lines.length} symbols`); }
else await keepOld('markets.txt', `only ${lines.length} quotes`);
const have = fs.existsSync(path.join(out, 'markets.txt')) ? fs.readFileSync(path.join(out, 'markets.txt'), 'utf8') : '';
index.markets = MARKETS.filter(([s]) => have.split('\n').some(l => l.startsWith(s + '\t'))).map(([sym, label]) => ({ sym, label }));
fs.writeFileSync(path.join(out, 'index.json'), JSON.stringify(index, null, 1));
console.log(`feeds: ${index.markets.length} market symbols -> docs/feeds/`);
