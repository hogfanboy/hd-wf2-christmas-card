// Rain or snow on the way: the buddy walks the next 2 hours. The preview of the card's xrain.ino, step for step (see the
// notes there), on the same walk as the 12 hours (8-walk.js). Only in the website copy of the app.
const WS_RAIN = '#5ab4ff', WS_SNOW = '#e6f0ff', WS_GOLD = '#ffdc46';
// With nothing on the way the preview shows an example: rain, or snow when it is freezing (= the card's wsDemoPlay).
const WS_EXAMPLE = [[0, 0, 0, 0.4, 2.2, 0.8, 0, 0, 0].map(r => [r, 0]), [0, 0, 0, 0.2, 0.3, 0.5, 0.6, 0.6, 0.5].map(r => [r, r * 0.7])];
function wsForecast(w) {
  if (rainSoon(w).m >= 0) return w;
  const now = townMin(w);
  return { ...w, mn: WS_EXAMPLE[+(w.temp <= (w.F ? 32 : 0))], mn0: now - now % 15 };
}
function wsSlots(w) {                             // the quarters that aren't over yet; from, to: the first wet one, the first dry one after it
  const now = townMin(w), f = { soon: true, n: 0, t: [], pop: [], day: [], kind: [], bar: [], lvl: [], from: -1, to: -1, t0: now }, hrN = w.hr?.length || 0;
  for (let i = 0; i < w.mn.length && f.n < 8; i++) {
    let end = w.mn0 + 15 * i - now;
    if (end < -720) end += 1440; else if (end > 720) end -= 1440;
    if (end <= 0) continue;
    if (!f.n) f.t0 = (now + end + 1425) % 1440;
    const [mm, sn] = w.mn[i], n = f.n++, wet = mm >= 0.1, rate = mm * 4;
    const h = wwClamp(tr((f.t0 + 15 * n + 7 - (w.hr0 || 0) * 60 + 2880) % 1440 / 60), 0, Math.max(0, hrN - 1)), hr = hrN ? w.hr[h] : [w.temp, 3, 0, w.day];   // its hour
    const sky = hrN ? wwKindOf(w, h) : K_CLOUD;
    f.t.push(hr[0]); f.day.push(hr[3]); f.pop.push(wet ? 90 : 0); f.lvl.push(rate < 2.5 ? 0 : rate < 7.6 ? 1 : 2);
    f.bar.push(wet ? Math.max(4, wwClamp(wwRound(7 * (Math.log10(rate) + 1)), 3, 15)) : 0);
    f.kind.push(!wet ? (wwIsWet(sky) ? K_CLOUD : sky) : sn > 0 ? K_SNOW : hr[1] >= 95 ? K_STORM : K_RAIN);
    if (wet && f.from < 0) f.from = n;
    if (!wet && f.from >= 0 && f.to < 0) f.to = n;
  }
  return f;
}
function wsPlan(s) {                              // whistles while it is dry, jumps into puddles (wave), kicks a snowball
  for (let h = 0; h < wwF.n; h++) {
    const k = wwF.kind[h];
    if (!wwIsWet(k) && (wwF.from < 0 || h < wwF.from) && wwF.day[h]) s.whistle.add(h);
    if (k === K_RAIN && ((h - wwF.from) % 2 === 1 || wwF.to === wwF.from + 1)) s.wave.add(h);
    if (k === K_SNOW && h > wwF.from) s.kick.add(h);
  }
}
const wsColor = (h) => wwF.kind[h] === K_SNOW ? 0xAAC8F0 : [0x2878D2, 0x46AAFF, 0x96E1FF][wwF.lvl[h]];
function wsClouds(s, a, b) {                      // the clouds stay over their own quarters
  const n = Math.max(1, tr((b - a + 6) / 21)), t = s.n * 0.04, step = (b - a) / n;
  wwFade.fill(1);
  const one = (id, mid, y, sway, dim) => {
    const w = WW_SHAPE[id][0]; let x = wwRound(mid - w / 2 + sway);
    if (a > 0) x = Math.max(x, a - 3);
    if (b < W) x = Math.min(x, b + 3 - w);
    wwCloud(id, x, y, dim);
  };
  for (let i = 0; i + 1 < n || !i; i++) one(i % 2 ? 1 : 0, a + step * (i + 1), 12, 2 * Math.sin(t * 0.4 + i * 2 + 1), 0.42);
  for (let i = 0; i < n; i++) one([1, 2, 0, 2, 1, 3][(i + a) % 6], a + step * (i + 0.5), 15 + i % 2, 1.6 * Math.sin(t * 0.6 + i * 1.7), 1);
}
const wsDryEnd = () => wwF.to >= 0 && !wwIsWet(wwF.kind[wwLast()]);
const wsEndX = () => wsDryEnd() ? wwClamp((wwEdge(wwF.to) + W) / 2 + 4, 40, 115) : 110;   // the middle of the rainbow
function wsWalk(s) {                              // one step
  const per = W / wwF.n, h = wwHour(s);
  s.h += WW_STEP / per; s.x = wwX(s.h);
  if (s.x >= 146) { wwGo(s, 'done'); return; }
  if (s.hop === 11) s.hx = s.x;
  if (s.phase === 'drip') { if (s.j >= 17) { wwGo(s, 'walk'); wwInto(s); } return; }
  if (s.phase === 'catch' && s.j >= 40) wwGo(s, 'walk');
  if (s.i < wwF.n) {
    const was = wwIsWet(s.kind[s.i - 1]), wet = wwIsWet(s.kind[s.i]);
    if (s.h >= s.i - 0.5 + (wet && !was ? -10 / per : was && !wet ? Math.min(12, 111 - wwEdge(s.i)) / per : 0)) {
      if (wet && !was && !s.dripped) { s.dripped = true; wwGo(s, 'drip'); } else wwInto(s);
      return;
    }
  }
  if (s.wave.has(h) && s.h > h - 0.25 && s.sky === K_RAIN && !s.hop) { s.wave.delete(h); s.hop = 24; }
  if (s.phase === 'walk' && s.sky === K_SNOW && !s.caught && s.h > s.i - 1 + 0.2) { s.caught = true; wwGo(s, 'catch'); return; }
  if (s.phase !== 'end' && !s.hop && s.x >= wsEndX() - 10) { s.rainbow = wsDryEnd() && wwF.kind[wwF.from] !== K_SNOW && !!wwF.day[wwLast()]; wwGo(s, 'end'); }
}
function wsRainbow(s) {
  if (!s.rainbow) return;
  const to = s.phase === 'end' ? s.j / 22 : 1, cx = wwRound(wsEndX()), sun = s.kind[wwLast()] === K_SUN, dry = wwEdge(wwF.to), sx = Math.max(tr((dry + W) / 2), W - 9);
  for (let y = WW_TOP; y < WW_FLOOR - 1; y++) for (let x = Math.max(0, cx - 36); x <= Math.min(W - 1, cx + 36); x++) {
    const dx = x - cx, dy = WW_FLOOR - 1 - y, r = Math.sqrt(dx * dx + dy * dy);
    if (sun && x > sx && cx > W - 34) continue;    // no sliver of it beyond the sun
    if ((x < dry && y > WW_FLOOR - 17) || (sun && (x - sx) ** 2 + (y - 21) ** 2 < 115)) continue;
    const k = Math.floor((34.5 - r) / 1.6);
    if (k >= 0 && k < 6 && Math.atan2(dy, -dx) / Math.PI <= to) wwDot(x, y, [0xFF1E28, 0xFF8200, 0xFFE100, 0x1EDC3C, 0x1E8CFF, 0xA03CFF][k]);
  }
}
function wsSplash(s) {
  if (s.hop && s.hop <= 11) for (let i = 0; i < 12; i++) {   // out of the puddle to both sides
    const I = tr(i / 2), q = 11.5 - s.hop, d = 8 + I + q * (0.5 + I * 0.2), up = q * (3.6 - I * 0.3) - q * q * 0.33;
    const x = wwRound(s.hx + (i & 1 ? d : -d)), y = WW_FLOOR - 1 - wwRound(up);
    if (up >= 0) for (let k = 0; k < 4; k++) wwDot(x + (k & 1), y + tr(k / 2), k ? 0xBEE6FF : 0xFFFFFF);
  }
}
function wsExtras(s, bx) {                        // the first drop or flake, the one it catches, splashes
  if (noBud()) return;
  const snow = wwF.from >= 0 && wwF.kind[wwF.from] === K_SNOW, j = s.j, top = WW_FLOOR - 21;
  const flake = (x, y) => [0x15, 0x0E, 0x1F, 0x0E, 0x15].forEach((f, r) => { for (let c = 0; c < 5; c++) if (f >> c & 1) wwDot(x + c - 2, y + r - 2, 0xFFFFFF); });
  if (s.phase === 'drip') {
    if (j < 9) {
      const y = top - 10 + j;
      if (snow) flake(bx + 2, y);
      else for (let r = 0; r < 5; r++) for (let c = -(r > 1); c <= +(r > 1); c++) wwDot(bx + 2 + c, y - 4 + r, r === 2 && c < 0 ? 0xFFFFFF : 0x50AAFF);
    } else if (j < 17) for (let i = -3; i <= 3; i++) if (i) {
      const q = j - 8; wwDot(bx + 2 + wwRound(i * q * 0.6), top - 1 - wwRound(q * (1.6 - Math.abs(i) * 0.25) - q * q * 0.17), snow ? 0xFFFFFF : 0x8CD2FF);
    }
    if (j > 9) for (let r = 0; r < 9; r++) for (let c = 0; c < 2; c++) if (r !== 6) wwDot(bx + 14 + c, top - 1 + r - (j < 12), 0xFFDC46);
  }
  if (s.phase === 'catch' && j < 25) flake(bx + wwRound(3 * Math.sin(j * 0.35) * (1 - j / 25)), top - 6 + tr(j * 19 / 25));
  wsSplash(s);
}
const wsClock = (w, slot) => hhmm((wwF.t0 + 15 * slot) % 1440, w.F).split(' ')[0];   // "3:15" (no AM or PM: it is within 2 hours) or "15:15"
function wsTop(w) {
  const { m, snow, ends } = rainSoon(w), r5 = (v) => String(Math.max(5, tr((v + 2) / 5) * 5)), c = snow ? WS_SNOW : WS_RAIN;
  let a, b = '';
  if (m > 0) { a = snow ? 'SNOW IN ' : 'RAIN IN '; b = r5(m); }
  else if (m === 0 && ends > 0 && snow && wwF.to > 0) { a = 'SNOW ENDS '; b = wsClock(w, wwF.to); }
  else if (m === 0 && ends > 0) { a = 'DRY IN '; b = r5(ends); }
  else a = snow ? 'SNOWING NOW' : 'RAINING NOW';
  setF(9); tctx.textBaseline = 'alphabetic';
  const e = b && !b.includes(':') ? ' MIN' : ''; let x = tr((W - M(a + b + e)) / 2);
  for (const [s, col] of [[a, c], [b, WS_GOLD], [e, c]]) if (s) { tctx.fillStyle = col; T(s, x, capOf()); x += M(s + 'I') - M('I'); }   // (M leaves out the last gap)
}
function wsTimes(w) {
  const wide = wsW, from = Math.max(0, wwF.from), snow = wwF.from >= 0 && wwF.kind[wwF.from] === K_SNOW;
  const a = from ? wsClock(w, from) : 'NOW', b = wwF.to > 0 ? (snow ? (from ? 'ENDS ' : '') : 'DRY ') + wsClock(w, wwF.to) : '';
  const wa = wide(a), ha = tr(wa / 2);
  let ca = wwClamp(wwEdge(from), ha, W - 1 - ha);
  if (b) {
    const wb = wide(b), hb = tr(wb / 2); let cb = wwClamp(wwEdge(wwF.to), hb, W - 1 - hb);
    ca = Math.min(ca, Math.max(ha, cb - hb - 5 - (wa - ha)));
    cb = Math.max(cb, ca + ha + 5 + hb);
    wgSmall(b, cb, 56, WS_GOLD);
  } else if (from < wwF.n - 2) { const z = wsClock(w, wwF.n); wgSmall(z, W - 1 - tr(wide(z) / 2), 56, WG_LABEL); }
  wgSmall(a, ca, 56, snow ? WS_SNOW : WS_RAIN);
  if (from && ca - ha > 22) wgSmall('NOW', 8, 56, WG_LABEL);
}
function wsMs(it, w) {                            // whole walks (kept until the forecast changes)
  w = wsForecast(w);
  const f = wsSlots(w), key = JSON.stringify([f, w.F, it.secs, wgHolidays()[0]]);
  if (it.wsKey !== key) {
    const s = wwStart(w, false, f); let n = 0;
    while (s.phase !== 'done' && n < 2000) { wwNext(s); n++; }
    it.wsKey = key; it.wsLen = wwWalks(it.secs, n * 40) * n * 40; it.ws = null;
  }
  return it.wsLen;
}
function drawRainWalk(it, w, ms) {
  wsMs(it, w); w = wsForecast(w);
  const k = tr(ms / 40);
  if (!it.ws || k < it.wsDone) { it.ws = wwStart(w, false, wsSlots(w)); it.wsDone = 0; }
  for (; it.wsDone < k; it.wsDone++) { wwNext(it.ws); if (it.ws.phase === 'done') it.ws = wwStart(w, false, wsSlots(w)); }
  const s = it.ws;
  wwF = s.f;
  wwClear(); wsRainbow(s); wwSky(s); wwFogBank(s); wwBars(s); wwScene(s); wwWeather(s); wsExtras(s, wwRound(s.x));
  wwShow();
  wsTop(w); wsTimes(w);
}
