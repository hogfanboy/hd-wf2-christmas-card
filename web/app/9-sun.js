// Sunrise and sunset: the buddy walks through the day, or the night. The preview of the card's xsun.ino, step for step
// (see the notes there), on the same walk as the 12 hours (8-walk.js). Only in the website copy of the app.
const ZS_UP = 0xFFDC46, ZS_DOWN = 0xFF8232, ZS_A = 16, ZS_B = 112;   // the columns of sunrise and sunset
const zsOk = (w) => w.sunrise != null && w.sunset > w.sunrise + 30 && w.sunset - w.sunrise < 1410;   // (not near the poles)
function zsSlots(w) {
  const now = townMin(w), night = now < w.sunrise || now >= w.sunset, bank = WW_KIND.indexOf(wxKind(w.code)) > K_PARTLY;
  const day = Array.from({ length: 8 }, (_, h) => night === (!h || h === 7)), none = day.map(() => 0);
  return { soon: true, sun: true, night, from: night ? w.sunset : w.sunrise, to: !night ? w.sunset : 1440 + (now >= w.sunset && w.sunrise2 != null ? w.sunrise2 : w.sunrise),
    n: 8, day, t: day.map(() => w.temp), kind: day.map(d => d && bank ? K_CLOUD : K_SUN), pop: none, bar: none, lvl: none };
}
function zsPlan(s) {
  const m = townMin(s.w);
  if (wwF.night && (m >= 21 * 60 || m < 6 * 60)) s.sleep = new Set([1, 2, 3, 4, 5]);   // (wakes up as the sun rises)
  if (!wwF.night) s.whistle = new Set([1, 2, 3, 4, 5, 6]);
}
const zsNow = (w) => { const m = townMin(w); return wwF.night && m < wwF.from ? m + 1440 : m; };
const zsAt = (w) => wwClamp((zsNow(w) - wwF.from) / (wwF.to - wwF.from));   // how much of it is over
const zsX = (w) => ZS_A + wwRound(zsAt(w) * (ZS_B - ZS_A)), zsHigh = (u) => 3 + wwRound(16 * Math.sin(Math.PI * wwClamp(u)));
function zsWalk(s) {                              // one step of 'walk'
  s.h += WW_HSTEP / 16; s.x = wwX(s.h);
  if (s.i < 8 && s.h >= s.i - 0.5 - (s.i === 7 ? 0.9 : 0)) { wwInto(s); return; }
  if (!wwF.night && !s.waved && s.x >= zsX(s.w) - 14 && s.h > 1) { s.waved = true; s.wv = 1; }
  if (s.x >= (wwF.night ? 100 : 116)) wwGo(s, wwF.night ? 'end' : 'leave');
}
function zsMoon(it, cx, cy, r) {                  // as it looks tonight: the lit part's edge is half an ellipse
  const p = moonPhase(), a = (+it.lat < 0 ? (8 - p) % 8 : p) / 8, k = Math.cos(2 * Math.PI * a);
  for (let y = -7; y <= 7; y++) for (let x = -7; x <= 7; x++) if (x * x + y * y <= r * r) {
    const w = Math.sqrt(r * r - y * y), lit = a < 0.5 ? x > k * w : x < -k * w, spot = (x + 2) ** 2 + (y - 2) ** 2 < 4 || (x - 2) ** 2 + (y + 2) ** 2 < 2;
    wwDot(cx + x, cy + y, !lit ? 0x2A2A46 : spot ? 0xC8B98C : 0xFFF8DC);
  }
}
function zsScene(it, s) {
  const { night, from, to } = wwF, n = Math.max(1, tr((to - from + 30) / 60)), now = zsX(s.w);
  for (let i = 0; i < 18; i++) {                  // stars where it is dark
    const x = 2 + i * 7 + i * 5 % 5, y = 21 + i * 11 % 24, v = 70 + tr(sin8(s.n * 3 + i * 51) * 7 / 10);
    if (night ? x < ZS_B : x < ZS_A - 2 || x > ZS_B + 2) wwDot(x, y, v << 16 | v << 8 | v);
  }
  for (let i = 0; i < n; i++) {                   // one bar per hour of light (or of the night)
    const a = ZS_A + tr(i * (ZS_B - ZS_A + 1) / n), b = ZS_A + tr((i + 1) * (ZS_B - ZS_A + 1) / n) - 1, u = (i + 0.5) / n, q = Math.sin(Math.PI * u);
    const c = night ? mixC(0x4628B4, 0x7D5FE6, q) : mixC(0xFF6E1E, 0xFFC828, q * q);
    for (let x = a; x < b; x++) for (let y = WW_FLOOR - zsHigh(u); y < WW_FLOOR; y++) wwDot(x, y, x >= now ? c : night ? 0x231946 : 0x50320F);
  }
  const y = WW_FLOOR - zsHigh(zsAt(s.w)) - 7;
  for (let j = -8; j <= 8; j++) for (let i = -8; i <= 8; i++) if (i * i + j * j < 66) wwDot(now + i, y + j, 0);
  if (night) zsMoon(it, now, y, 6.4); else { wwSun(now, y); zsMoon(it, 120, 26, 5.4); }
  if (night && (s.phase === 'end' || s.phase === 'leave')) wwSun(119, 46 - (s.phase === 'leave' ? 18 : Math.min(18, tr(s.j * 2 / 3))));   // the sun comes up for the buddy
}
function zsArrow(x, up) {                         // 7 LEDs wide, in the big numbers' height
  tctx.fillStyle = hexC(up ? ZS_UP : ZS_DOWN);
  for (let r = 0; r < 4; r++) tctx.fillRect(x + 3 - r, up ? 1 + r : 9 - r, 2 * r + 1, 1);
  tctx.fillRect(x + 2, up ? 5 : 1, 3, 5);
}
const zsMs = (it, w) => wwOwnMs(it, w, 'sun', zsSlots);
function drawSunWalk(it, w, ms) {
  const s = wwOwnPlay(it, w, 'sun', zsSlots, ms), { night, from, to } = wwF, clock = (m) => hhmm(m % 1440, w.F).split(' ')[0], long = (m) => m < 60 ? m + ' MIN' : `${tr(m / 60)}H ${m % 60}M`;
  wwClear(); zsScene(it, s); wwScene(s); wwShow();
  const [ca, cb] = night ? [ZS_DOWN, ZS_UP] : [ZS_UP, ZS_DOWN], b = clock(to);
  zsArrow(0, !night); setF(9); tctx.textBaseline = 'alphabetic';
  tctx.fillStyle = hexC(ca); T(clock(from), 9, capOf());
  const x = W - M(b); tctx.fillStyle = hexC(cb); T(b, x, capOf()); zsArrow(x - 9, night);
  const d = w.sunset - w.sunrise;
  wgSmall(night ? MOON_NAME[moonPhase()] : `${tr(d / 60)}H ${d % 60}M OF DAYLIGHT`, 64, 12, night ? '#fff8dc' : '#9aa4b4');
  const l = night ? 'SUNRISE IN ' : 'SUNSET IN ', t = long(Math.max(1, to - zsNow(w))), all = wsW(l + t), lw = wsW(l);
  wgSmall(l, 64 - tr(all / 2) + tr(lw / 2), 56, WG_LABEL); wgSmall(t, 64 - tr(all / 2) + lw + 1 + tr(wsW(t) / 2), 56, hexC(cb));
}
