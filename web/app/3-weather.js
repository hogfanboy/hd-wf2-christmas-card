// Weather + forecast and stocks previews, and the animation loop for thumbnails and the big preview.
// Part of the card app: tools/build-web.mjs joins web/app/*.js in name order into one <script> in web/index.html.
// ---------- Weather (same look as the card; the preview fetches the real weather too) ----------
const wxKind = (c) => c <= 1 ? 'sun' : c === 2 ? 'partly' : c === 3 ? 'cloud' : c === 45 || c === 48 ? 'fog'
  : (c >= 71 && c <= 77) || c === 85 || c === 86 ? 'snow' : c >= 95 ? 'storm' : 'rain';
const wxWord = (c, day) => day && c <= 1 ? (c ? 'MOSTLY SUNNY' : 'SUNNY') : c === 0 ? 'CLEAR' : c === 1 ? 'MOSTLY CLEAR' : c === 2 ? 'PARTLY CLOUDY' : c === 3 ? 'CLOUDY' : c === 45 || c === 48 ? 'FOG'
  : c >= 51 && c <= 57 ? 'DRIZZLE' : c >= 61 && c <= 67 ? 'RAIN' : c >= 71 && c <= 77 ? 'SNOW' : c >= 80 && c <= 82 ? 'SHOWERS'
  : c === 85 || c === 86 ? 'SNOW SHOWERS' : c >= 95 ? 'THUNDERSTORM' : '';
const disc = (x, y, r) => { tctx.beginPath(); tctx.arc(x + 0.5, y + 0.5, r + 0.5, 0, 6.2832); tctx.fill(); };
function wxSpr(name, x, y) {            // x, y = sprite center, like the card's wxSprite
  const r = WXI.spr[name]; if (!r || !WXI.img.complete) return;
  tctx.drawImage(WXI.img, r[0], r[1], r[2], r[3], x + r[4], y + r[5], r[2], r[3]);
}
function wxFall(snow, x0, w, y0, h, n, f) {
  for (let i = 0; i < n; i++) {
    const x = x0 + (i * 37) % w, y = tr((f * (snow ? 1 : 5) / (snow ? 3 : 2)) + i * 11) % h;
    if (snow) { const sx = x + tr((sin8(f * 3 + i * 50) - 128) / 64); tctx.fillStyle = '#fff'; tctx.fillRect(sx - 1, y0 + y, 3, 1); tctx.fillRect(sx, y0 + y - 1, 1, 3); }
    else { const sx = x - tr(y / 4); tctx.fillStyle = '#46aaff'; tctx.fillRect(sx, y0 + y - 1, 1, 2); }
  }
}
function wxStars(cx, cy, f) {
  [[-17, -12], [13, -16], [18, 4], [-19, 9], [4, 17]].forEach(([dx, dy], i) => { const v = sin8(f * 3 + i * 51); tctx.fillStyle = `rgb(${v},${v},${v})`; tctx.fillRect(cx + dx, cy + dy, 1, 1); });
}
// Moon phase from the date, like the card's moonPhase(): 0 new .. 4 full .. 7 waning crescent; mirrored south of the equator.
const MOON_NAME = ['NEW MOON', 'WAXING CRESCENT', 'FIRST QUARTER', 'WAXING GIBBOUS', 'FULL MOON', 'WANING GIBBOUS', 'LAST QUARTER', 'WANING CRESCENT'];
function moonPhase() { const SYN = 29.530588853, age = (((Date.now() / 1000 - 947182440) / 86400) % SYN + SYN) % SYN; return Math.floor(age / SYN * 8 + 0.5) % 8; }
// The big fog, rain, storm and snow of the "now" screen, LED by LED: copies of the card's wxFog, wxRainBig, wxSnowBig.
const wxWave = (a) => sin8(a) - 128, wxI = (v) => Math.floor(v + 0.5);   // (wxI: like the card's lroundf)
function wxFir(dx, d, lit, dark) {                // d rows under the tip, dx from the trunk; 0 = no tree here
  if (d < 0) return 0;
  const n = d % 7, w = d < 2 ? 0 : tr(d / 7) * 2 + tr((n * 5 + 3) / 7);
  if (Math.abs(dx) > w || (n === 6 && (dx + w) & 1 && w > 2)) return 0;
  return dx > 0 || n > 4 ? dark : lit;
}
function wxFog(cx, cy, f) {
  const x0 = cx - 20, y0 = Math.max(0, cy - 20), img = tctx.getImageData(x0, y0, 41, cy + 22 - y0);
  for (let x = -20; x <= 20; x++) {
    const far = cy + tr(wxWave(x * 6 - f * 2) / 45) + tr(wxWave(x * 13 + f) / 80);
    const near = cy + 9 + tr(wxWave(x * 10 - f * 2 + 120) / 45) + tr(wxWave(x * 11 + f + 180) / 80);
    const side = Math.min(8, 21 - Math.abs(x));
    for (let y = y0; y < cy + 22; y++) {
      let c = 0, t;
      const veil = (a, g) => {
        a = tr(a * side / 8);
        c = [g, g + 7, Math.min(255, g + 20)].reduce((o, v, i) => o << 8 | tr(((c >> (16 - 8 * i) & 255) * (255 - a) + v * a) / 255), 0);
      };
      if (t = wxFir(x + 12, y - cy + 11, 0x1E5A40, 0x143E2C)) c = t;
      if (t = wxFir(x - 13, y - cy + 8, 0x1E5A40, 0x143E2C)) c = t;
      if (y >= far) veil(Math.min(150, 60 + (y - far) * 30), 120 + tr(wxWave(x * 7 - f * 2 + y * 32) / 7));
      if (t = wxFir(x + 1, y - cy + 20, 0x37B468, 0x1E7D46)) c = t;
      if (y >= near) veil(Math.min(255, 60 + (y - near) * 30), 175 + tr(wxWave(x * 7 + f * 2 + y * 32) / 7));
      if (c) img.data.set([c >> 16, c >> 8 & 255, c & 255, 255], ((y - y0) * 41 + x + 20) * 4);
    }
  }
  tctx.putImageData(img, x0, y0);
}
const WX_BOLT = [5, 4, 4, 3, 2, 2, 1, 0, 0, -1, 3, 3, 2, 1, 1, 0, -1, -1, -2, -3, -3, -4];
function wxRainBig(cx, cy, f, storm) {
  const top = cy + 4, rows = 20, q = f % 50, bolt = storm && (q < 4 || (q > 5 && q < 18));
  for (let i = 0; i < 15; i++) {
    const lane = i * 7 % 15, near = i % 3, y = (tr(f * (near ? 5 : 3) / 4) + lane * 13) % (rows + 4), x = cx - 10 + i * 2;
    for (let k = 0; k < (near ? 4 : 2); k++) if (y >= k && y - k < rows) P(x - tr((y - k) / 4), top + y - k, !near ? '#24589a' : k === 0 ? '#bee6ff' : k < 3 ? '#46aaff' : '#2a6eb4');
    if (near && y >= rows) { const s = y - rows + 1; for (const e of [-1, 1]) P(x - 5 + e * s, top + rows - (s === 2), '#82c8ff'); }
  }
  if (bolt) {
    const m = tr(f / 50) % 2 ? -1 : 1;
    WX_BOLT.forEach((b, y) => { const x = cx + m * b; P(x - 1, top - 2 + y, '#ffc828'); P(x, top - 2 + y, '#ffffdc'); if (y < 17) P(x + 1, top - 2 + y, '#ffe650'); });
    for (let x = -1; x < 4; x++) P(cx + m * x, top + 7, '#fff096');
    for (let k = 0; k < 6; k++) P(cx + m * (3 + k), top + 9 + k, k < 4 ? '#ffe650' : '#ffc828');
  }
  skCloud(cx + 1, cy + 5, storm ? 1 : 0, 1.05, storm ? 4 : 2, f * 0.04, bolt && q < 8 ? 'flash' : storm ? 'storm' : 'rain', 0, 47);
}
function wxSnowBig(cx, cy, f) {
  const top = cy + 3, bot = cy + 24;
  for (let x = -18; x <= 18; x++) {
    const h = Math.max(1, wxI((4.6 + 1.2 * Math.sin(x * 0.33 + 1)) * (1 - x * x / 380)));
    for (let j = 0; j < h; j++) P(cx + x, bot - j, j === h - 1 ? '#ffffff' : j === h - 2 ? '#c8dcff' : '#8caadc');
  }
  for (let i = 0; i < 11; i++) {
    const big = i % 4 === 0, y = top + (tr(f / (big ? 3 : 4)) + i * (big ? 6 : 5) + tr(i / 4)) % 20, x = cx - 13 + i * 10 % 29 + tr(wxWave(f * 2 + i * 50) / 60);
    if (!big) { P(x, y, '#ffffff'); if (i & 1) P(x + 1, y, '#96b4e6'); continue; }
    [0x15, 0x0E, 0x1B, 0x0E, 0x15].forEach((r, j) => { for (let k = 0; k < 5; k++) if (r >> k & 1) P(x + k - 2, y + j - 2, (j === 2) !== (k === 2) ? '#ffffff' : '#aad2ff'); });
  }
  skCloud(cx + 1, cy + 4, 2, 1.05, 3, f * 0.04, 'white', 0, 47);
}
function wxIcon(kind, day, f) {
  const cx = 23, cy = 21, t = f * 0.04, sway = 1.5 * Math.sin(t * 0.5);
  if (kind === 'sun') { if (day) skSun(cx, cy, 10.5, t + 40); else { wxStars(cx, cy, f); wxSpr('MOON4', cx, cy); } }   // clear night: full moon
  else if (kind === 'partly') {
    const at = [cx - 7, cy - 6, 8.5];
    if (day) skSun(...at, t + 40); else { wxStars(cx, cy, f); wxSpr('MOONS4', cx - 7, cy - 7); }
    skCloud(cx + 3 + sway, cy + 19, 3, 1.05, 1, t, 'white', 0, 47, day && at);
  }
  else if (kind === 'cloud') { skCloud(cx - 4 - sway, cy + 6, 2, 0.85, 5, t + 9, 'gray', 0, 47); skCloud(cx + 2 + sway, cy + 21, 3, 1.05, 1, t, 'white', 0, 47); }
  else if (kind === 'fog') wxFog(cx, cy + 2, f);
  else if (kind === 'snow') wxSnowBig(cx, cy, f);
  else wxRainBig(cx, cy, f, kind === 'storm');
}
const SAMPLE_WX = (() => {
  const off = -new Date().getTimezoneOffset() * 60, now = Math.floor(((Date.now() / 1000 + off) / 60) % 1440), h0 = Math.trunc(now / 60);
  const days = [[2, 75, 58, 10], [61, 68, 55, 80], [3, 64, 50, 20], [0, 70, 49, 0], [71, 38, 29, 60, 6], [0, 45, 30, 0], [2, 52, 36, 10], [3, 58, 44, 20],
    [61, 61, 50, 70], [80, 63, 52, 50], [2, 66, 51, 10], [0, 71, 54, 0], [0, 74, 57, 0], [2, 72, 58, 20], [95, 69, 57, 60], [3, 65, 53, 30]];
  const hr = Array.from({ length: 25 }, (_, i) => { const h = (h0 + i) % 24, day = h >= 7 && h < 18;
    return [Math.round(66 + 8 * Math.sin((h - 9) / 24 * 6.2832)), i >= 2 && i <= 6 ? 61 : day ? 2 : 0, i >= 1 && i <= 7 ? [20, 60, 80, 70, 50, 30, 15][i - 1] : 5, day]; });
  return { temp: 72, feels: 70, hi: 75, lo: 58, code: 2, day: true, F: true, off, hum: 64, wind: 9, gust: 18, windDir: 225, uv: 4, dew: 58, aqi: 42, aqHr0: h0, aqH: [42, 40, 38, 41, 47, 54, 63, 71, 66, 58, 49, 44, 41, 39, 38],
    sunrise: 409, sunset: 1013, sunrise2: 410, fc: days, hr, hr0: h0, mn0: Math.trunc(now / 15) * 15, mn: [0, 0, 0, 0.1, 0.4, 1.2, 2.5, 0.8, 0.2].map(r => [r, 0]) };
})();
const WX_DROP = '#46aaff', WX_PCT = '#c8e6ff';
// The PJ label font leaves 2 px between letters; the chance is drawn with 1 px so the drop and "40%" fit 25 px (like the card).
const tightW = (s) => curLabels ? [...s].reduce((w, ch) => w + LW(ch), 0) - 1 : LW(s);
function tightL(s, x, top, c) { if (!curLabels) { L(s, x, top, c); return; } for (const ch of s) { L(ch, x, top, c); x += LW(ch); } }
function wxRainPct(pct, cx, top) {          // a drop and the chance, like the card's wxRainPct
  const p = Math.round(pct), s = tightW(p + '%') > 25 ? String(p) : p + '%', w = tightW(s), drop = w + 6 <= 25 ? 6 : 0, x = cx - Math.trunc((w + drop) / 2);
  if (drop) { tctx.fillStyle = WX_DROP; [[2, 0, 1], [1, 1, 3], [0, 2, 5], [0, 3, 5], [1, 4, 3]].forEach(([dx, dy, n]) => tctx.fillRect(x + dx, top + (curLabels ? 3 : 1) + dy, n, 1)); }
  tightL(s, x + drop, top, WX_PCT);
}
// 5-day forecast screen (copy of playForecast/wxMini in show.ino).
const MINI_IX = { fog: 3, rain: 4, snow: 5, storm: 6 };
function wxMini(kind, cx, cy, f) {
  if (kind === 'rain' || kind === 'storm' || kind === 'snow') wxFall(kind === 'snow', cx - 6, 13, cy + 2, 8, 3, f);
  if (kind === 'storm' && tctx.globalAlpha === 1 && tr(f / 4) % 12 < 2) { tctx.strokeStyle = '#fff07a'; tctx.lineWidth = 1; tctx.beginPath(); tctx.moveTo(cx + 1.5, cy + 2.5); tctx.lineTo(cx - 1.5, cy + 6.5); tctx.lineTo(cx + 1.5, cy + 6.5); tctx.lineTo(cx - 1.5, cy + 10.5); tctx.stroke(); }
  const t = f * 0.04, sway = 0.8 * Math.sin(t * 0.5), sky = (x, base, size, id, tone, shape = 3, sun) => skCloud(cx + x, cy + base, shape, size, id, t, tone, 0, W - 1, sun);
  if (kind === 'sun') skSunCalm(cx + 0.5, cy + 1.5, 4.9, t + 40, 0.69);
  else if (kind === 'cloud') { sky(-3 - sway, 2, 0.4, 5, 'gray', 2); sky(1 + sway, 7, 0.52, 1, 'white'); }
  else if (kind === 'partly') { const at = [cx - 2.5, cy - 0.5, 4.2]; skSunCalm(...at, t + 40, 0.55); sky(1.5 + sway, 7, 0.5, 1, 'white', 3, at); }
  else sky(1.5, 3, 0.52, MINI_IX[kind], kind === 'snow' ? 'white' : kind !== 'storm' ? 'rain' : tctx.globalAlpha === 1 && tr(f / 4) % 12 < 2 ? 'flash' : 'storm', MINI_IX[kind] & 3);
}
function wxMiniNight(kind, cx, cy, f) {             // a clear or partly cloudy hour of the night: the moon
  if (kind === 'sun') { wxSpr('MINI7', cx, cy + 1); return; }
  wxSpr('MINI7', cx - 3, cy - 1); skCloud(cx + 1.5, cy + 7, 3, 0.5, 1, f * 0.04, 'white', 0, W - 1);
}
// Hourly and daily strips (copies of the card's stripMs/stripOff): hold 3 s, slide left at 25 px/s, hold 2 s.
const stripMs = (w) => { const m = Math.max(0, w - W); return m ? 3000 + m * 40 + 2000 : 0; };
const stripOff = (ms, w) => ms < 3000 ? 0 : Math.min(Math.max(0, w - W), Math.trunc((ms - 3000) / 40));
const dayN = (it, w) => Math.min(5, w.fc.length);
function drawForecast(it, w, t, ms = 0) {   // screens before fw 1.2.0: 25-px day columns
  const f = Math.floor(t / 40), dow = ['SUN', 'MON', 'TUE', 'WED', 'THU', 'FRI', 'SAT'], today = new Date().getDay(), n = dayN(it, w), off = stripOff(ms, 3 + n * 25);
  smallF(); tctx.textBaseline = 'top';
  w.fc.slice(0, n).forEach(([code, hi, lo, rain], i) => {
    const cx = 2 + i * 25 + 12 - off;
    if (hi == null || lo == null || cx - 12 >= W || cx + 13 <= 0) return;
    const d = dow[(today + i) % 7], h = String(Math.round(hi)), l = String(Math.round(lo));
    smallF(); tctx.textBaseline = 'top';
    tctx.fillStyle = TH().acc; T(d, cx - M(d) / 2, 1);
    wxMini(wxKind(code), cx, 18, f + i * 7);
    tctx.fillStyle = it.rainbow ? hue(t / 8 + i * 300) : it.fg;
    if (curLabels) { setF(9); T(h, cx - Math.trunc(M(h) / 2), 29); smallF(); } else T(h, cx - M(h) / 2, 31);
    tctx.fillStyle = WX_LO; T(l, cx - M(l) / 2, 42);
    if (rain != null && rain >= 10) wxRainPct(rain, cx, 54);
  });
}
// ---------- More weather screens (copies of the card's drawRainSoon, drawHourly, ... in weather.ino) ----------
// [show.txt option, item key, checkbox text], in the order the card plays them after "now". Always 12 hours and 5 days;
// they stand still on screens that report wxgraph (older ones slide the hours).
const WX_PAGES = [
  ['rainsoon', 'rainsoon', 'Rain on the way: only when rain or snow is coming in the next 2 hours'],
  ['radar', 'radar', 'Rain radar map, the last hour: only when rain or snow is on the way RZOOM <span class="muted">(radar <a href="https://www.rainviewer.com" target="_blank" rel="noopener">RainViewer</a>, map <a href="https://www.naturalearthdata.com" target="_blank" rel="noopener">Natural Earth</a>)</span>'],
  ['hourly', 'hourly', 'The next 12 hours'],
  ['forecast', 'fc', 'The next 5 days'],
  ['details', 'details', 'Wind, and "Open the windows?" with dew point and humidity'],
  ['air', 'air', 'Air quality'],
  ['sun', 'sun', 'Sunrise, sunset and the moon'],
];
// Under the hourly forecast, on screens where the weather buddy walks the 12 hours (info budwalk; show.txt option dog).
const DOG_BOX = '<label style="padding-left:26px"><input type="checkbox" data-k="dog"> Best time to walk the dog: a dog waits at the best of the next 12 hours</label>';
// Under "Rain on the way", on screens that can (info nudge). On unless unticked (show.txt option nonudge).
const NUDGE_BOX = '<label style="padding-left:26px"><input type="checkbox" data-k="nudge"> Tell me when it gets close: this screen comes up by itself, once, about 30 minutes before the rain or snow (not at night)</label>';
const hexC = (n) => '#' + n.toString(16).padStart(6, '0');
const P = (x, y, c) => { tctx.fillStyle = c; tctx.fillRect(x, y, 1, 1); };
const LW = (s) => { smallF(); return M(s); };
const L = (s, x, y, c) => { smallF(); tctx.textBaseline = 'top'; tctx.fillStyle = c; T(s, x, y); };
const LC = (s, cx, y, c) => L(s, cx - Math.trunc(LW(s) / 2), y, c);
function line(x0, y0, x1, y1, c) {               // Bresenham, like the card's drawLine
  const dx = Math.abs(x1 - x0), dy = -Math.abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
  let e = dx + dy;
  for (;;) { P(x0, y0, c); if (x0 === x1 && y0 === y1) break; const e2 = 2 * e; if (e2 >= dy) { e += dy; x0 += sx; } if (e2 <= dx) { e += dx; y0 += sy; } }
}
const hhmm = (mins, F) => { const h = Math.trunc(mins / 60) % 24, m = mins % 60, mm = (m < 10 ? ':0' : ':') + m; return F ? `${h % 12 || 12}${mm} ${h < 12 ? 'AM' : 'PM'}` : h + mm; };
const wxHourName = (h, F) => { h %= 24; return F ? `${h % 12 || 12}${h < 12 ? 'AM' : 'PM'}` : h + 'H'; };
function mixC(a, b, f) { let r = 0; for (let s = 0; s < 24; s += 8) r |= Math.trunc(((a >> s) & 255) * (1 - f) + ((b >> s) & 255) * f + 0.5) << s; return r; }
function tempColor(t, F) {
  const c = F ? (t - 32) / 1.8 : t, TT = [-10, 0, 10, 18, 25, 32, 40], K = [0xC8A0FF, 0x5096FF, 0x3CDCC8, 0x8CF050, 0xFFD23C, 0xFF7832, 0xFF2828];
  if (c <= TT[0]) return hexC(K[0]);
  for (let i = 1; i < 7; i++) if (c < TT[i]) return hexC(mixC(K[i - 1], K[i], (c - TT[i - 1]) / (TT[i] - TT[i - 1])));
  return hexC(K[6]);
}
const uvWord = (u) => u < 3 ? 'LOW' : u < 6 ? 'MODERATE' : u < 8 ? 'HIGH' : u < 11 ? 'VERY HIGH' : 'EXTREME';
const uvColor = (u) => u < 3 ? '#00e400' : u < 6 ? '#ffe600' : u < 8 ? '#ff7e00' : u < 11 ? '#ff1e1e' : '#b040ff';
const AQI_COLOR = ['#00e400', '#ffe600', '#ff7e00', '#ff1e1e', '#b040ff', '#c00040'];
const AQI_WORD = ['GOOD', 'MODERATE', 'BAD FOR SENSITIVE', 'UNHEALTHY', 'VERY UNHEALTHY', 'HAZARDOUS'];
const aqiCat = (a) => a <= 50 ? 0 : a <= 100 ? 1 : a <= 150 ? 2 : a <= 200 ? 3 : a <= 300 ? 4 : 5;
const townMin = (w) => Math.floor(((Date.now() / 1000 + w.off) / 60) % 1440 + 1440) % 1440;   // the time at the town
function rainSoon(w) {                            // { m: minutes until it starts (0 = now, -1 = none), snow, ends }
  const r = { m: -1, snow: false, ends: -1 };
  if (!w.mn?.length || w.mn0 == null) return r;
  const now = townMin(w);
  for (let i = 0; i < w.mn.length; i++) {
    let end = w.mn0 + 15 * i - now;
    if (end < -720) end += 1440; else if (end > 720) end -= 1440;
    if (end <= 0) continue;
    const wet = w.mn[i][0] >= 0.1;
    if (r.m < 0) { if (wet) { r.m = Math.max(0, end - 15); r.snow = w.mn[i][1] > 0; } }
    else if (!wet) { r.ends = Math.max(0, end - 15); break; }
  }
  if (r.m > 0 && w.wetNow) r.m = 0;              // it already does
  return r;
}
function rainSoonText({ m, snow, ends }) {
  const w = snow ? 'SNOW' : 'RAIN', r5 = (v) => Math.max(5, Math.trunc((v + 2) / 5) * 5);
  return m > 0 ? `${w} IN ${r5(m)} MIN` : ends > 0 ? `${w} STOPS IN ${r5(ends)} MIN` : snow ? 'SNOWING NOW' : 'RAINING NOW';
}
function drawRainSoon(it, w, ms) {
  const rs = rainSoon(w); LC(rainSoonText(rs), W / 2, 1, rs.snow ? '#ffffff' : WX_PCT);
  const base = 51, grow = Math.min(1, ms / 600);
  w.mn.forEach(([mm, sn], i) => {
    const rate = mm * 4;
    let h = mm >= 0.05 ? Math.max(3, Math.min(36, Math.round(18 * (Math.log10(rate) + 1)))) : 0;
    h = Math.trunc(h * grow);
    tctx.fillStyle = sn > 0 ? '#dcf0ff' : rate < 2.5 ? '#32d250' : rate < 7.6 ? '#ffd200' : rate < 25 ? '#ff8c00' : '#ff1e1e';
    tctx.fillRect(1 + i * 14, base - h, 12, h);
  });
  tctx.fillStyle = '#505a6e'; tctx.fillRect(1, base, W - 2, 1);
  L('NOW', 1, 55, TH().acc); LC('1H', 70, 55, TH().dim); L('2H', W - 1 - LW('2H'), 55, TH().dim);
}
const hourN = (it, w) => Math.min(13, w.hr.length);
function drawHourStrip(it, w, ms, f, t) {   // screens before fw 1.2.0: one 32-px column per hour, sliding
  const n = hourN(it, w), off = stripOff(ms, n * 32), dow = ['SUN', 'MON', 'TUE', 'WED', 'THU', 'FRI', 'SAT'], today = new Date().getDay();
  for (let c = 0; c < n; c++) {
    const x0 = c * 32 - off, cx = x0 + 16, hr = w.hr0 + c, [temp, code, pop, day] = w.hr[c], k = wxKind(code);
    if (x0 >= W || x0 + 32 <= 0) continue;
    const mid = c && hr % 24 === 0;
    if (mid) for (let y = 0; y < H; y += 2) P(x0, y, '#404040');
    LC(c === 0 ? 'NOW' : mid ? dow[(today + Math.trunc(hr / 24)) % 7] : wxHourName(hr, w.F), cx, 3, mid ? '#ffffff' : TH().acc);
    if (!day && (k === 'sun' || k === 'partly')) wxMiniNight(k, cx, 21, f + c * 7); else wxMini(k, cx, 21, f + c * 7);
    const s = String(Math.round(temp)); tctx.fillStyle = it.rainbow ? hue(t / 8 + c * 300) : tempColor(temp, w.F);
    if (curLabels) { setF(9); tctx.textBaseline = 'top'; T(s, cx - Math.trunc(M(s) / 2), 35); } else LC(s, cx, 35, tctx.fillStyle);
    if (pop >= 10) { smallF(); tctx.textBaseline = 'top'; wxRainPct(pop, cx, 49); }
  }
}
// The next 12 hours and the next 5 days as still graphs (copy of the card's wxgraph.ino): numbers on top, a shape in the
// temperature colors, bars for the chance of rain or snow, hours or weekdays below. For screens that have it.
const wxGraph = () => card.wxgraph || card.fw === '?';   // '?' = no screen connected: show the newest look
const hoursGraph = (it, w) => wxGraph() && w.hr?.length >= 13;
const daysGraph = (it, w) => wxGraph() && w.fc?.length >= 5 && w.fc.slice(0, 5).every(d => d[1] != null && d[2] != null);
const WG_LABEL = '#f0e4cc', WG_BASE = '#28323c';
const wgRain = (pop) => pop < 50 ? '#34485e' : pop < 70 ? '#2878d2' : pop < 90 ? '#46aaff' : '#96e1ff';   // a low chance stays dim
// The card's built-in 5x7 letters, 5 bytes (columns, lowest bit on top) for each letter the graphs use.
const WG_CHARS = '"%-0123456789<ACDEFHIMNOPRSTUWY:BGJKLQVXZ+.,&\'/$', WG_BITS = '0007000700231308646208080808083e5149453e00427f400072494949462141494d331814127f1027454545393c4a49493141211109073649494936464949291e00081422417c1211127c3e414141227f4141413e7f494949417f090909017f0808087f00417f41007f021c027f7f0408107f3e4141413e7f090909067f09192946264949493203017f01033f4040403f3f4038403f030478040300001400007f494949363e414151732040413f017f081422417f404040403e4151215e1f2040201f63140814636159494d4308083e080800006060000080703000364956205000080703002010080402242a7f2a12';
function wgChar(ch, x, top, c) {                  // as wide as its ink; returns that + 1; no color = only measure
  const k = WG_CHARS.indexOf(ch), col = [0, 1, 2, 3, 4].map(i => k < 0 ? 0 : parseInt(WG_BITS.substr((k * 5 + i) * 2, 2), 16));
  let a = 0, b = 4;
  while (a < 4 && !col[a]) a++;
  while (b > a && !col[b]) b--;
  if (c) for (let i = a; i <= b; i++) for (let y = 0; y < 8; y++) if (col[i] >> y & 1) P(x + i - a, top + y, c);
  return b - a + 2;
}
function wgSmall(s, cx, top, c) {
  let x = cx - tr(([...s].reduce((w, ch) => w + wgChar(ch), 0) - 1) / 2);
  for (const ch of s) x += wgChar(ch, x, top, c);
}
function wgBig(t, cx, c) {
  const s = String(Math.round(t)); setF(9); tctx.textBaseline = 'top'; tctx.fillStyle = c;
  const w = M(s); T(s, Math.max(0, Math.min(W - w, cx - tr(w / 2))), 1);
}
const wgX = (k) => 11 + k * 26 + (k === 4 ? 2 : 0);
const dimC = (hex) => hexC(mixC(0, parseInt(hex.slice(1), 16), 0.28));
function wgKind(code, t, F, pop) {                // rain, snow or a storm only from a 50% chance, and then always
  const kind = wxKind(code), wet = ['rain', 'snow', 'storm'].includes(kind);
  if (!(pop >= 50)) return wet ? 'cloud' : kind;
  return wet ? kind : t <= (F ? 32 : 0) ? 'snow' : 'rain';
}
// Snow (or about 1 inch / 24 mm of rain or more) expected on day k: { v: '3' or '<1', snow }, null when it isn't likely or too little.
function wgAmount(w, k) {
  const [, , , rain, cm, mm] = w.fc?.[k] || [];
  if (!(rain >= 50)) return null;
  const v = (cm || 0) / (w.F ? 2.54 : 1);
  if (v >= 0.1) return { v: v < 1 ? '<1' : String(Math.round(v)), snow: true };
  return mm >= 24 ? { v: String(Math.round(mm / (w.F ? 25.4 : 1))), snow: false } : null;
}
// The little pictures (9 or 11 LEDs wide, 11 high) for holidays, birthdays and countdown days, as in the card's HOL_ART:
// letters are colors, 1-3 the tree's lights.
const HOL_ART = [
  '....Y........G.......GGG.....GG1GG.....GGG.....G2GGG...GGGGG3G...GGGGG...GG1GGGG.GGGGGG2GG....N....',   // Christmas tree
  '....Y........O........B........B......WWWWW...WPWPWPW..PPPPPPP..PYPYPYP..PPPPPPP..PPPPPPP.WWWWWWWWW',   // birthday cake
  '',   // fireworks (holBurst)
  'S........SBWBRRRRRSWBWWWWWWSBWBRRRRRSWWWWWWWWSRRRRRRRRSWWWWWWWWSRRRRRRRRS........S........S........',   // flag
  '.....GG.........G.......OOoOoOO...OOoOOOoOO.OOKOOOOOKOOOKKKOOOKKKOOOOOOKOOOOOOKOOOOOOOKOOKKOKKKOKKO.OKKKKKKKO...OOOOOOO..',   // jack-o'-lantern
  '..........RR...RR.RRRR.RRRRRWWRRRRRRRWRRRRRRRRRRRRRRRR.RRRRRRR...RRRRR.....RRR.......R.............',   // heart
  '..lG.lG....GGGGG.....GGG...lG..G..lGGGGgGgGGG.GGGgGGG.GGG.g.GGG.G..g..G.....g.......gg.......g.....',   // shamrock
  '...PPP.....PPPPP....YYYYY...PYPYPYP..BBBBBBB.BWBBWBBWBBBBBBBBBBPYPYPYPYPPPPPPPPPP.PPPPPPP...PPPPP..',   // egg
  '..RRR.......ROOORR....ROYYYOOR.TTROYNNYYORTKROYNNNNYTTY.ROYNNNNTR...RNNNNNNR....NNNTNN.....NNNNNN.......Y.Y.......YY.YY..',   // turkey, from the side: fan, neck, red wattle
  'WW.....WWWWW...WWW.WWBBBWW...WBBBW.....BBB......YBB.....BYYBB....BBYYB....YBBYB.....YBB.......B....',   // collar and tie
];
const HOL_COLOR = { G: '#1ec846', R: '#ff2828', Y: '#ffd23c', B: '#3c78ff', O: '#ff7814', W: '#ffffff', P: '#ff6eb4', N: '#96501e', S: '#a0a0aa', T: '#dc965a', K: '#140500', o: '#c84600', l: '#78f082', g: '#0a7828' };
const holW = (h) => HOL_ART[h] ? HOL_ART[h].length / 11 : 11;
function holBurst(x, y, fr) {                     // fireworks: a rocket climbs, bursts into eight rays and fades
  const C = ['#ff2828', '#ffd23c', '#3c78ff', '#1ec846', '#ff6eb4'], t = fr % 50, n = tr(fr / 50), cx = x + 5, cy = y + 4;
  if (t < 9) { P(cx, y + 10 - tr(t * 2 / 3), '#fff0c0'); if (t) P(cx, y + 11 - tr(t * 2 / 3), '#ff7814'); return; }
  const r = Math.min(5, 1 + tr((t - 9) / 2)), from = t < 34 ? 1 : 1 + tr((t - 34) / 3);
  if (t < 32) P(cx, cy, '#ffffff');
  [[0, -1], [1, -1], [1, 0], [1, 1], [0, 1], [-1, 1], [-1, 0], [-1, -1]].forEach(([dx, dy], i) => {
    for (let k = from; k <= (i & 1 ? tr(r * 4 / 5) : r); k++) P(cx + dx * k, cy + dy * k, k === r && t < 24 ? '#ffffff' : C[(n + (i & 1)) % 5]);
  });
  if (r === 5 && t < 42 && tr(t / 3) % 2) for (const [dx, dy] of [[2, -4], [4, -2], [4, 2], [2, 4], [-2, 4], [-4, 2], [-4, -2], [-2, -4]]) P(cx + dx, cy + dy, '#fff0c0');
}
function holDraw(h, x, y, fr) {
  const w = holW(h); if (!HOL_ART[h]) { holBurst(x, y, fr); return; }
  [...HOL_ART[h]].forEach((ch, i) => { if (ch !== '.') P(x + i % w, y + tr(i / w), HOL_COLOR['123'.includes(ch) ? 'RYB'[(+ch - 1 + tr(fr / 15)) % 3] : ch]); });
}
const HOL_PIC = { christmas: 0, newyear: 2, halloween: 4, valentine: 5, mothers: 5, stpatrick: 6, easter: 7, thanksgiving: 8, fathers: 9 };   // the others: the flag (3)
function wgHolidays() {                           // the picture for each of the 5 days (-1 = none), like the card's wgFindHolidays
  const pic = [-1, -1, -1, -1, -1], put = (n, p) => { if (n >= 0 && n < 5) pic[n] = p; };
  for (const i of items) if (i.kind === 'countdown') put(countdownDays(i.date).n, isBaby(i.date) ? 5 : 1);
  for (const h of HOLIDAYS) put(countdownDays(h[0]).n, HOL_PIC[h[0]] ?? 3);
  for (const i of items) if (i.kind === 'dates') for (const e of datesSorted(i.dates)) put(e.n, e.kind === 'a' ? 5 : 1);
  return pic;
}
// The sky over the 12 hours: one picture glides across, over each hour that hour's sky, like the card's wgSky.
const WG_PASS = W + 26, wgSkyMs = (it) => Math.ceil((it.secs || 10) * 1000 / (WG_PASS * 40)) * WG_PASS * 40;   // whole passes only
function wgSky(w, f, ms) {
  const x = tr(ms / 40) % WG_PASS - 13, h = Math.max(0, Math.min(12, (x - 4) / 119 * 12)), i = Math.min(11, tr(h)), u = h - i;
  const sky = (n) => { const [t, code, pop, day] = w.hr[n], k = wgKind(code, t, w.F, pop); return !day && (k === 'sun' || k === 'partly') ? '!' + k : k; };
  const draw = (s, alpha) => { tctx.globalAlpha = Math.min(1, alpha); if (s[0] === '!') wxMiniNight(s.slice(1), x, 21, f); else wxMini(s, x, 21, f); tctx.globalAlpha = 1; };
  const a = sky(i), b = sky(i + 1);
  draw(a, a === b ? 1 : 2 * (1 - u));
  if (a !== b) draw(b, 2 * u);
}
const wgHour = (w, k) => k ? wxHourName(w.hr0 + k, w.F).replace(/M$/, '') : 'NOW';
// The sunny hours stand still above the rain bars: a small sun and "2P", "3-6P" or "TO 4P", like the card's wgSuns.
const wgSunny = (w, k) => w.hr[k][3] && wgKind(w.hr[k][1], w.hr[k][0], w.F, w.hr[k][2]) === 'sun';
function wgSuns(w) {
  let right = -4;                                 // where the last one ends: a sun or a time without room is left out
  for (let k = 0; k < 13; k++) {
    if (!wgSunny(w, k)) continue;
    const a = k;
    while (k < 12 && wgSunny(w, k + 1)) k++;
    let s = wgHour(w, a);
    if (k > a) { const end = wgHour(w, Math.min(12, k + 1)); s = a ? (w.F ? s.slice(0, -1) : s) + '-' + end : 'TO  ' + end; }
    let sw = [...s].reduce((n, ch) => n + wgChar(ch), 0) - 1;
    const mid = 4 + tr((a + k) * 119 / 24); let cx = Math.max(tr(sw / 2), Math.min(W - 1 - tr(sw / 2), mid));
    const text = cx - tr(sw / 2) >= right + 3;
    if (!text) { cx = mid; sw = 7; if (cx - 3 < right + 3) continue; }
    [0x08, 0x22, 0x1C, 0x5D, 0x1C, 0x22, 0x08].forEach((r, y) => { for (let x = 0; x < 7; x++) if (r >> x & 1) P(cx - 3 + x, 37 + y, '#ffc81e'); });
    if (text) wgSmall(s, cx, 44, '#ffc81e');
    right = cx + tr(sw / 2);
  }
}
function drawHoursGraph(w, f = 0, ms = f * 40) {
  const T13 = w.hr.slice(0, 13).map(h => h[0]), min = Math.min(...T13), max = Math.max(...T13);
  const span = Math.max(max - min, w.F ? 8 : 4.5), lo = (min + max) / 2 - span / 2;   // a steady day stays a nearly flat line
  wgSky(w, f, ms);
  for (let x = 4; x < 124; x++) {
    const h = (x - 4) / 119 * 12, i = Math.min(11, tr(h)), t = T13[i] * (1 - h + i) + T13[i + 1] * (h - i);
    const top = 34 - Math.round((t - lo) / span * 4), c = tempColor(t, w.F), fill = dimC(c);
    for (let y = top; y < 36; y++) P(x, y, y < top + 2 ? c : fill);
    const pop = w.hr[Math.min(12, tr(h + 0.5))][2] || 0, b = Math.round(pop * 0.14);
    if ((x - 4) % 10 < 9) for (let y = 52 - b; y < 53; y++) P(x, y, b ? wgRain(pop) : WG_BASE);
  }
  for (let k = 0; k < 5; k++) {
    wgBig(T13[k * 3], wgX(k), tempColor(T13[k * 3], w.F));
    wgSmall(wgHour(w, k * 3), wgX(k), 56, WG_LABEL);
  }
  wgSuns(w);
}
// No bars for the days: the chance of rain or snow is a number, from 30% on, gray under 50% (like the card's wgChance).
const wgChance = (pop) => pop < 30 ? '' : pop < 100 ? pop + '%' : '100', wgChanceColor = (pop) => pop < 50 ? '#788caa' : pop < 90 ? '#46aaff' : '#96e1ff';
// How cloudy a day is, 0 sunny ... 4 gray, and the day's code put right (copy of the card's wxSky).
function wxSky(code, sun, light, cover) {
  if (sun == null || light == null || cover == null || light < 1800) return [code, 255];
  const x = (2 * Math.max(0, 1 - sun / light / 0.93) * 100 + cover) / 3, sky = [12.5, 37.5, 62.5, 87.5].filter(v => x >= v).length;
  return [code <= 3 || ((code === 45 || code === 48) && sky < 3) ? Math.min(sky, 3) : code, sky];
}
// An hour that counts as cloudy but has sun for a third of the time or more (copy of the card's hrSunny).
const hrSunny = (sun, i) => sun?.[i] != null && (sun[i] + (sun[i + 1] ?? sun[i])) / 2 >= 1200;
// "Feels like" as the US weather service works it out (copy of the card's feelsUS).
function feelsUS(t, mph, hum) {
  if (t <= 50 && mph >= 3) { const v = mph ** 0.16; return Math.min(t, 35.74 + 0.6215 * t - 35.75 * v + 0.4275 * t * v); }
  if (t < 80 || hum == null) return t;
  const easy = 0.5 * (t + 61 + (t - 68) * 1.2 + hum * 0.094);
  if ((easy + t) / 2 < 80) return easy;
  let h = -42.379 + 2.04901523 * t + 10.14333127 * hum - 0.22475541 * t * hum - 0.00683783 * t * t - 0.05481717 * hum * hum
    + 0.00122874 * t * t * hum + 0.00085282 * t * hum * hum - 0.00000199 * t * t * hum * hum;
  if (hum < 13 && t <= 112) h -= (13 - hum) / 4 * Math.sqrt((17 - Math.abs(t - 95)) / 17);
  else if (hum > 85 && t <= 87) h += (hum - 85) / 10 * (87 - t) / 5;
  return h;
}
// The nearest airport's report on the sky and what falls from it (copy of the card's wx_report.h and reportGet).
function obsRead(raw) {
  const r = { wet: 0, fog: false, cover: -1, base: 0 }, KNOWN = 'TS SN SG PL GS RA UP GR DZ FZ FG MI BC PR BL DR SH BR HZ FU'.split(' ');
  for (const t of raw.split(' RMK')[0].trim().split(/ +/).slice(2)) {
    if (t.length > 9) continue;
    if (t === 'CLR') { if (r.cover < 0) r.cover = 9; continue; }
    if (t === 'SKC') { r.cover = 0; continue; }
    const vv = /^VV...$/.test(t), c = vv || /^(BKN|OVC)/.test(t) ? 3 : t.startsWith('SCT') ? 2 : t.startsWith('FEW') ? 1 : 0;
    if (c && t.length >= 5) { if (r.cover === 9 || c > r.cover) { r.cover = c; r.base = parseInt(t.slice(vv ? 2 : 3), 10) || 0; } continue; }
    const how = /^[-+]/.test(t) ? t[0] : '', p = how ? t.slice(1) : t, w = p.match(/../g) || [];
    if (p.length < 2 || p.length % 2 || p.length > 8 || p.startsWith('VC') || !w.every(x => KNOWN.includes(x))) continue;
    const is = (...a) => w.some(x => a.includes(x)), sn = is('SN', 'SG', 'PL', 'GS'), fg = is('FG');
    if (is('MI', 'BC', 'PR', 'BL', 'DR') && (fg || sn)) continue;
    if (fg) r.fog = true;
    r.wet = Math.max(r.wet, is('TS') ? 95 : sn ? (how === '-' ? 71 : how ? 75 : 73) : is('RA', 'UP', 'GR') ? (is('FZ') ? 66 : how === '-' ? 61 : how ? 65 : 63) : is('DZ') ? (is('FZ') ? 56 : 51) : 0);
  }
  return r;
}
function obsCode(r, code, chance, noFog) {
  if (r.wet && (chance >= 20 || code > 48)) return r.wet;
  if (code > 48) return code;
  if (r.fog && !noFog) return 45;
  if (r.fog || (r.cover === 3 && r.base < 5)) return code;
  return r.cover === 3 ? (r.base < 80 ? 3 : r.base < 180 ? (code < 3 ? 2 : 3) : 2) : r.cover === 9 ? (code > 3 ? 2 : code) : r.cover < 0 ? code : r.cover;
}
async function obsGet(lat, lon) {
  let best = null, far = 40;                       // km
  for (const s of WX_STATIONS.split(',')) {
    const [id, st, a, o] = s.split(' '), d = Math.hypot((a / 100 - lat) * 111.2, (o / 100 - lon) * 111.2 * Math.cos(lat * 0.01745));
    if (d < far) { far = d; best = [id, st]; }
  }
  if (!best) return null;
  try {
    const t = await (await fetch(`https://mesonet.agron.iastate.edu/cgi-bin/request/asos.py?station=${best[0]}&data=metar&hours=2&format=onlycomma&report_type=3&report_type=4`, { signal: AbortSignal.timeout(4000) })).text();
    const [, at, raw] = t.trim().split('\n').slice(1).map(l => l.split(',')).sort((a, b) => a[1] < b[1] ? 1 : -1)[0] || [], age = Date.now() - Date.parse((at || '').replace(' ', 'T') + 'Z');
    if (!raw || !(age < 80 * 60e3 && age > -20 * 60e3)) return null;
    const r = obsRead(raw);
    return r.wet || r.fog || r.cover >= 0 ? r : null;
  } catch { return null; }
}
// Rain or snow within 3 miles on the newest radar picture: 1, 0, -1 = can't say (copy of the card's rdNear).
async function radarNear(lat, lon) {
  try {
    const opt = () => ({ signal: AbortSignal.timeout(5000) });
    const p = (await (await fetch('https://api.rainviewer.com/public/weather-maps.json', opt())).json()).radar.past.at(-1);
    if (Math.abs(Date.now() / 1000 - p.time) > 25 * 60) return -1;
    const r = await fetch(`https://tilecache.rainviewer.com${p.path}/256/7/${lat.toFixed(4)}/${lon.toFixed(4)}/2/0_1.png`, opt());
    if (!r.ok) return -1;
    const c = document.createElement('canvas'), g = c.getContext('2d'), n = Math.round(5 / (40075 * Math.cos(lat * 0.01745) / 32768));
    c.width = c.height = 256; g.drawImage(await createImageBitmap(await r.blob()), 0, 0);
    const d = g.getImageData(0, 0, 256, 256).data;
    for (let y = -n; y <= n; y++) for (let x = -n; x <= n; x++) if (x * x + y * y <= n * n && d[((128 + y) * 256 + 128 + x) * 4 + 3] >= 96) return 1;
    return 0;
  } catch { return -1; }
}
// What the card makes of the numbers after a download (forecastGet): the hours' sky, today's chance of rain from the hours that
// are left, gusts, and the airport's report and the radar for now and the first hour.
async function wxPutRight(w, j, rep, lat, lon, sky, vis, near = radarNear) {
  const sun = j.hourly?.sunshine_duration;
  if (w.code === 3 && w.day && hrSunny(sun, 0)) w.code = 2;
  w.hr.forEach((x, i) => { if (x[1] === 3 && x[3] && hrSunny(sun, i)) x[1] = 2; });
  sky?.forEach((c, i) => {
    const noFog = vis?.[i] > 1000, fog = (k) => k === 45 || k === 48;   // fog only where both forecasts see it
    if (c == null || !w.hr[i] || (w.hr[i][1] > 3 && !(fog(w.hr[i][1]) && noFog))) return;
    w.hr[i][1] = (c >= 20) + (c >= 50) + (c >= 70);
    if (!i && (w.code <= 3 || (fog(w.code) && noFog))) w.code = w.hr[0][1];             // now goes with its hour
  });
  if (w.hr.length && w.fc[0]?.[3] != null) w.fc[0][3] = Math.min(w.fc[0][3], Math.max(0, ...w.hr.slice(0, 24 - w.hr0).map(x => x[2])));
  if (lat > 24 && lat < 50 && lon > -125 && lon < -66 && w.wind != null && w.gust != null) w.gust = Math.max(w.wind, Math.min(w.gust, 1.8 * w.wind));
  if (w.F && w.wind != null) w.feels = feelsUS(w.temp, w.wind, w.hum);
  const h0 = w.hr[0];
  const fcWet = w.code > 48, main = lat > 24 && lat < 50 && lon > -125 && lon < -66;
  const radar = (fcWet || rep?.wet) && main ? await near(lat, lon) : -1, wet = radar >= 0 && !!rep?.wet + fcWet + radar >= 2;   // two of three
  if (radar >= 0 && !wet) {
    if (rep) rep = { ...rep, wet: 0 };
    if (fcWet) w.code = 3;
    w.mn?.slice(0, 3).forEach(x => { x[0] = x[1] = 0; });
  }
  if (rep) w.code = obsCode(rep, w.code, wet ? 100 : w.hr.length > 1 ? Math.max(w.hr[0][2], w.hr[1][2]) : 100, vis?.[0] > 1000);
  w.wetNow = w.code > 48 && (!!rep?.wet || wet);
  if (h0 && w.wetNow) { h0[1] = w.code; h0[2] = Math.max(h0[2], 60); } else if (h0 && w.code <= 48 && h0[2] < 50) h0[1] = w.code;
  return w;
}
function wgSky5(w, k) {                           // the card's wgSky
  const [code, , , rain, , , s] = w.fc[k], kind = wxKind(code), sky = s < 5 ? s : kind === 'sun' ? code : kind === 'partly' ? 2 : 4;
  return rain >= 30 ? Math.max(sky, 2) : sky;
}
// The sky of day k in motion, rows 13-35 (copy of the card's wgDaySky): every day has its own clouds, new each time.
let wgSeed = 0;
const wgSway = (amp, id, ms) => { const a = sin8(wgSeed * 3 + id * 40 + tr(ms / (30 + (id * 7 + wgSeed) % 5 * 4))) - 128, b = sin8(wgSeed + id * 77 + tr(ms / 19)) - 128; return tr((a * 3 + b) * amp / 508); };
const wgRise = (ms, k, depth) => { const q = 900 + k * 120 - tr(ms); return q <= 0 ? 0 : q >= 900 ? depth : tr(tr(depth * q / 900) * q / 900); };
function wgFall(snow, cx, k, ms) {
  const f = tr(ms / 40) + k * 7;
  [0, 7, 3, 10, 5, 1, 8].forEach((at, i) => {
    const y = (tr(f / (snow ? 4 : 1)) + at) % 12, x = cx - 7 + tr(i * 5 / 2);
    if (!snow) { for (let j = 0; j < 3; j++) if (y >= j) P(x - tr((y - j) / 4), 24 + y - j, j < 2 ? '#46aaff' : '#2a6eb4'); return; }
    const sx = x - 1 + tr((sin8(f * 3 + i * 50) - 128) / 64);
    P(sx, 24 + y, '#fff');
    if (i % 3 === 0) { P(sx - 1, 24 + y, '#fff'); P(sx + 1, 24 + y, '#fff'); P(sx, 23 + y, '#fff'); if (y < 11) P(sx, 25 + y, '#fff'); }
  });
}
function wgFog(cx, f) {                           // two fir trees, their feet lost in a rolling gray bank
  const HALF = [0, 0, 1, 1, 2, 1, 2, 2, 3, 3, 2, 3, 3, 4, 4, 3, 4, 4, 5, 5, 5, 5, 5];
  for (let x = -11; x <= 11; x++) {
    const top = 25 + tr((sin8(x * 18 + f * 2) - 128) / 50) + tr((sin8(x * 11 - f + 90) - 128) / 90);
    for (let y = 13; y < 36; y++) {
      const left = y >= 15 && Math.abs(x + 5) <= HALF[y - 15], right = Math.abs(x - 5) <= HALF[y - 13];
      const tree = right ? [46, 150, 88] : left ? [31, 110, 64] : null;
      if (y < top) { if (tree) P(cx + x, y, `rgb(${tree})`); continue; }
      let a = Math.min(255, 90 + (y - top) * 40);
      if (Math.abs(x) > 7) a = tr(a * (12 - Math.abs(x)) / 5);
      const g = 140 + tr((sin8(x * 9 - f * 2 + y * 40) - 128) / 5);
      P(cx + x, y, `rgb(${[g, g + 8, g + 22].map((v, i) => tr(((tree ? tree[i] : 0) * (255 - a) + v * a) / 255))})`);
    }
  }
}
function wgDaySky(kind, sky, cx, k, ms) {
  const f = tr(ms / 40) + k * 7, one = (wgSeed + k * 3) & 7, two = (tr(wgSeed / 8) + k * 5 + 2) & 7, side = (tr(wgSeed / 3) + k) & 1 ? 1 : -1, t = ms / 1000 + k * 5;
  if (kind === 'fog') { wgFog(cx, f); return; }
  const at = [cx + 0.5 - (sky === 3 ? side * 3 : sky === 2 ? side * 2 : 0), (sky ? 22.5 : 24.5) + wgRise(ms, k, 22), sky ? 5.3 : 5.5];
  const cloud = (dx, base, shape, size, amp, id, tone, lit) => skCloud(cx + 0.5 + dx + wgSway(amp, k * 3 + id, ms) / 8, base, shape, size, k * 3 + id + wgSeed, t, tone, cx - 12, Math.min(W - 1, cx + 12), lit && at, skP, 36);
  if (['rain', 'storm', 'snow'].includes(kind)) {
    const storm = kind === 'storm', snow = kind === 'snow', flash = storm && tr(f / 4) % 12 < 2;
    if (snow) for (let x = -9; x <= 9; x++) for (let j = 0; j < Math.min(tr((90 - x * x) / 28), tr(ms / 1200)); j++) P(cx + x, 35 - j, j ? '#ffffff' : '#a0bee6');
    wgFall(snow, cx, k, ms);
    if (flash) for (let d = 0; d < 2; d++) { line(cx + 2 + d, 24, cx - 2 + d, 29, '#fff07a'); line(cx - 2 + d, 29, cx + 2 + d, 29, '#fff07a'); line(cx + 2 + d, 29, cx - 2 + d, 35, '#fff07a'); }
    cloud(0, 25, one, 0.62, 12, 0, flash ? 'flash' : snow ? 'white' : storm ? 'storm' : 'rain'); return;
  }
  if (sky < 4) skSunCalm(...at, t + 40, 0.69, skP, 36);
  if (sky === 1) cloud(side * 2, 36, one, 0.4, 44, 0, 'white', true);
  else if (sky === 2) cloud(side * 2, 36, one, 0.58, 20, 0, 'white', true);
  else if (sky === 3) { cloud(side * 4, 29, two, 0.42, 20, 1, 'gray'); cloud(0, 36, one, 0.62, 12, 0, 'white', true); }
  else if (sky > 3) { cloud(-side * 3, 29, two, 0.55, 20, 1, 'gray'); cloud(0, 36, one, 0.62, 12, 0, 'rain'); }
}
let wgLast = 0;                                   // when the days were last drawn: a new round of them gets new clouds
function drawDaysGraph(w, fr = 0, ms = fr * 40) {
  if (ms < wgLast && ms < 1000) wgSeed = tr(Math.random() * 256);
  wgLast = ms;
  const d = w.fc.slice(0, 5), dow = ['SUN', 'MON', 'TUE', 'WED', 'THU', 'FRI', 'SAT'], today = new Date().getDay();
  const hol = wgHolidays();
  d.forEach(([code, high, low, rain], k) => {
    const cx = wgX(k), pop = tr(rain || 0), kind = wgKind(code, high, w.F, pop);
    wgDaySky(kind, wgSky5(w, k), cx, k, ms);
    wgBig(high, cx, tempColor(high, w.F));
    wgSmall(String(Math.round(low)), cx, 37, WX_LO);
    // a snow day or a very wet one: how much, instead of the chance; a holiday's picture is centered when it is alone
    const amt = wgAmount(w, k), pic = hol[k] >= 0;
    let s = amt ? amt.v + (w.F ? '"' : amt.snow ? 'CM' : '') : wgChance(pop);
    if (pic) {
      const pw = holW(hol[k]);
      holDraw(hol[k], s ? Math.max(0, cx - 3 - pw - (k === 4 ? 4 : 0)) : cx - tr(pw / 2), 45, fr);
    }
    if (s) {
      const icon = !pic && s.length < 4 && (w.F || !amt || !amt.snow), left = Math.max(0, cx - (amt ? 10 : 12));
      if (icon && !(amt ? amt.snow : kind === 'snow')) { tctx.fillStyle = WX_DROP; [[2, 0, 1], [1, 1, 3], [0, 2, 5], [0, 3, 5], [1, 4, 3]].forEach(([dx, dy, n]) => tctx.fillRect(left + dx, 48 + dy, n, 1)); }
      else if (icon) [0x15, 0x0E, 0x1F, 0x0E, 0x15].forEach((r, j) => { for (let i = 0; i < 5; i++) if (r >> i & 1) P(left + i, 48 + j, '#96e1ff'); });
      if (pic) s = s.replace('%', '');            // beside a picture there is room for the number only
      wgSmall(s, cx + (pic ? (k === 4 ? 4 : 6) : icon ? (amt ? 4 : 3) : 0), 47, amt ? (amt.snow ? '#ffffff' : WX_PCT) : wgChanceColor(pop));
    }
    else if (kind === 'fog' && !pic) wgSmall('FOG', cx, 47, '#a0a8b8');
    wgSmall(dow[(today + k) % 7], cx, 57, WG_LABEL);
  });
}
function drawDetails(it, w) {
  const DIR = ['N', 'NE', 'E', 'SE', 'S', 'SW', 'W', 'NW'], unit = w.F ? ' MPH' : ' KM/H', num = (v) => v == null ? '-' : String(Math.round(v));
  const rows = [['WIND', (w.windDir != null ? DIR[Math.trunc((w.windDir + 22) / 45) % 8] + ' ' : '') + num(w.wind) + unit], ['GUSTS', num(w.gust) + unit],
    ['HUMIDITY', num(w.hum) + '%'], ['UV INDEX', num(w.uv) + (w.uv == null ? '' : ' ' + uvWord(w.uv))], ['DEW POINT', num(w.dew) + (curLabels ? '\x7f' : '')]];
  rows.forEach(([k, v], r) => { L(k, 2, 2 + r * 12, TH().acc); L(v, W - 2 - LW(v), 2 + r * 12, r === 3 && w.uv != null ? uvColor(w.uv) : TH().main); });
}
function drawAir(it, w) {
  const a = w.aqi, c = aqiCat(a), s = String(a);
  LC('AIR QUALITY', W / 2, 1, TH().acc);
  fitBig(Math.min(it.font, it.font >= 8 ? 11 : 3), s, 90); tctx.textBaseline = 'alphabetic'; tctx.fillStyle = AQI_COLOR[c]; T(s, Math.trunc((W - M(s)) / 2), Math.round(11 + (28 + capOf()) / 2));
  LC(AQI_WORD[c], W / 2, 42, AQI_COLOR[c]);
  const B = [0, 50, 100, 150, 200, 300, 500];
  AQI_COLOR.forEach((col, k) => { tctx.fillStyle = col; tctx.fillRect(4 + k * 20, 58, 19, 3); });
  const p = 4 + c * 20 + Math.max(0, Math.min(18, Math.trunc((a - B[c]) * 19 / (B[c + 1] - B[c]))));
  tctx.fillStyle = '#fff'; for (let r = 0; r < 3; r++) tctx.fillRect(p - 2 + r, 53 + r, 5 - 2 * r, 1);
}
function sunGlyph(x, y, rise) {
  tctx.fillStyle = rise ? '#ffc83c' : '#ff8c32';
  for (let r = 0; r < 3; r++) { const h = rise ? r : 2 - r; tctx.fillRect(x + 5 - h, y + r, 2 * h + 1, 1); }
  for (let j = 0; j < 4; j++) { const dy = 4 - j; for (let i = -4; i <= 4; i++) if (i * i + dy * dy <= 20) tctx.fillRect(x + 5 + i, y + 4 + j, 1, 1); }
  tctx.fillRect(x, y + 8, 11, 1);
}
function drawSun(it, w, ms, f) {
  const phase = moonPhase();
  wxStars(23, 24, f); wxSpr('MOON' + (+it.lat < 0 ? (8 - phase) % 8 : phase), 23, 24);
  if (w.sunrise != null) { sunGlyph(52, 4, true); L(hhmm(w.sunrise, w.F), 67, 5, TH().main); }
  if (w.sunset != null) { sunGlyph(52, 20, false); L(hhmm(w.sunset, w.F), 67, 21, TH().main); }
  if (w.sunrise != null && w.sunset > w.sunrise) { const d = w.sunset - w.sunrise; L(`DAY ${Math.trunc(d / 60)}H ${d % 60}M`, 52, 37, TH().dim); }
  LC(MOON_NAME[phase], W / 2, 55, TH().acc);
}
// ---------- Radar (the card's radar.ino screen) ----------
// The card fetches the RainViewer radar itself. The map under it is made here when the show is sent, and uploaded as
// radar.map, radar2.map ... (one per town and range, up to 12): "PJRM", float32 lat, lon (little endian), uint8 zoom, uint8
// home column, 2 spare bytes, then one class per LED row by row (RD_* below). Range = the LED's map zoom (rzoom): 7 close,
// 6 normal, 5 wide, 4 regional, or auto: the card picks the closest one that still shows where the rain starts and stops,
// so it gets all four maps. Home sits at column RD_HX (right of the middle: weather mostly comes from the west).
// Shores, borders and cities come from Natural Earth (public domain), cut into 10-degree squares: docs/map, tools/make-mapdata.py.
const RD_HX = 85, RD_ZOOMS = [7, 6, 5, 4];
const radarNew = () => !!card.radarmap || card.fw === '?';   // screens with Auto and with names on the map
const rdAuto = (it) => it.rzoom === 'auto' && radarNew();
const rdZoom = (it) => RD_ZOOMS.includes(+it.rzoom) ? +it.rzoom : 6;
const RD_AUTO = '<option value="auto">Auto (as close as still shows where the rain is)</option>';
const RD_SELECT = () => `<select data-k="rzoom">${radarNew() ? RD_AUTO : ''}<option value="7">Close (about 75 miles across)</option><option value="6">Normal (150 miles)</option><option value="5">Wide (300 miles)</option><option value="4">Regional (600 miles)</option></select>`;
const radarMaps = {};                             // key + names -> Promise of the file (Uint8Array) or null
const radarKey = (lat, lon, z = 6) => (+lat).toFixed(4) + ',' + (+lon).toFixed(4) + ',' + z;
function radarMap(lat, lon, z = 6) {
  const w = card.wall, small = w && typeof WALL_KIND !== 'undefined' && WALL_KIND[w.kind]?.w * w.cols < W;   // one or two P5: no room for names
  const names = radarNew() && !small, key = radarKey(lat, lon, z) + names + radarNew();
  return radarMaps[key] ??= buildRadarMap(+lat, +lon, z, names).catch(e => { console.warn('radar map:', e); delete radarMaps[key]; return null; });
}
// The maps a show needs: [lat, lon, zoom] each once. Older screens: one per town, up to 3.
function radarNeeds(list) {
  const all = new Map();
  for (const i of list) if (i.kind === 'weather' && i.radar && i.lat && i.lat !== 'auto' && !isNaN(+i.lat))
    for (const z of rdAuto(i) ? RD_ZOOMS : [rdZoom(i)]) all.set(radarKey(i.lat, i.lon, z), [i.lat, i.lon, z]);
  return [...all.values()].slice(0, radarNew() ? 12 : 3);
}
// Web-mercator pixel of a place at LED zoom z, and the view's top-left pixel (home at RD_HX, H / 2).
const mercPx = (lat, lon, z) => { const n = 256 * 2 ** z; return [(lon + 180) / 360 * n, (1 - Math.asinh(Math.tan(lat * Math.PI / 180)) / Math.PI) / 2 * n]; };
const radarView = (lat, lon, z) => { const [x, y] = mercPx(lat, lon, z); return [x - RD_HX, y - H / 2]; };
const mapSquares = {};
const mapSquare = (name) => mapSquares[name] ??= fetch(SITE + 'map/' + name + '.json').then(r => { if (!r.ok) throw new Error('map ' + r.status); return r.json(); }).catch(e => { delete mapSquares[name]; throw e; });
const RD_LAND = 0, RD_WATER = 1, RD_SHORE = 2, RD_STATE = 4, RD_COUNTRY = 6, RD_CITY = 7, RD_NAME = 8, RD_EDGE = 9;
async function buildRadarMap(lat, lon, z, names) {
  const SS = 4, [vx, vy] = radarView(lat, lon, z), n = 256 * 2 ** z;
  const lonAt = (x) => (vx + x) / n * 360 - 180, latAt = (y) => Math.atan(Math.sinh(Math.PI * (1 - 2 * (vy + y) / n))) * 180 / Math.PI;
  const have = new Set(await mapSquare('index')), sq = [];
  for (let gx = Math.floor(lonAt(0) / 10) * 10; gx <= lonAt(W); gx += 10)
    for (let gy = Math.floor(latAt(H) / 10) * 10; gy <= latAt(0); gy += 10) {
      const wx = ((gx + 180) % 360 + 360) % 360 - 180, name = wx + '_' + gy;
      if (have.has(name)) sq.push(mapSquare(name).then(d => ({ d, gx, gy, wx })));
    }
  const squares = await Promise.all(sq);
  const xy = (s, x, y) => { const [mx, my] = mercPx(s.gy + y / 200, s.gx + x / 200, z); return [mx - vx, my - vy]; };
  const path = (g, s, r) => { let x = r[0], y = r[1]; g.moveTo(...xy(s, x, y).map(v => v * SS)); for (let i = 2; i < r.length; i += 2) { x += r[i]; y += r[i + 1]; g.lineTo(...xy(s, x, y).map(v => v * SS)); } };
  const cv = document.createElement('canvas'); cv.width = W * SS; cv.height = H * SS;
  const g = cv.getContext('2d', { willReadFrequently: true });
  g.fillStyle = '#000'; g.fillRect(0, 0, cv.width, cv.height);          // sea = black, land = white, lakes = black
  for (const [k, c] of [['land', '#fff'], ['lakes', '#000']]) for (const s of squares) {
    g.beginPath(); for (const r of s.d[k]) path(g, s, r); g.fillStyle = c; g.fill('evenodd');
    if (k === 'land') { g.lineWidth = 0.6; g.strokeStyle = c; g.stroke(); }   // closes the hairline between two squares
  }
  const d = g.getImageData(0, 0, cv.width, cv.height).data, cls = new Uint8Array(W * H);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    let wet = 0;
    for (let j = 0; j < SS; j++) for (let i = 0; i < SS; i++) wet += d[((y * SS + j) * cv.width + x * SS + i) * 4] < 128;
    cls[y * W + x] = wet >= SS * SS / 2 ? RD_WATER : RD_LAND;
  }
  const at = (x, y) => x < 0 || y < 0 || x >= W || y >= H ? -1 : cls[y * W + x];
  // specks: ponds and islets of 1-3 LEDs only look like stray LEDs
  const seen = new Uint8Array(W * H);
  for (let i = 0; i < W * H; i++) if (!seen[i]) {
    const v = cls[i], blob = [i]; seen[i] = 1; let edge = false;
    for (let q = 0; q < blob.length; q++) { const x = blob[q] % W, y = (blob[q] - x) / W;
      if (!x || !y || x === W - 1 || y === H - 1) edge = true;
      for (const [a, b] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) if (at(x + a, y + b) === v && !seen[(y + b) * W + x + a]) { seen[(y + b) * W + x + a] = 1; blob.push((y + b) * W + x + a); } }
    if (blob.length < (v === RD_WATER ? 14 : 4) && !edge) for (const j of blob) cls[j] = 1 - v;
  }
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) if (at(x, y) === RD_WATER && [[1, 0], [-1, 0], [0, 1], [0, -1]].some(([a, b]) => at(x + a, y + b) === RD_LAND)) cls[y * W + x] = RD_SHORE;
  // borders: thin, on land only
  for (const [k, v] of [['state', RD_STATE], ['country', RD_COUNTRY]]) for (const s of squares) for (const r of s.d[k]) {
    let x = r[0], y = r[1], p = xy(s, x, y).map(Math.floor);
    for (let i = 2; i < r.length; i += 2) {
      x += r[i]; y += r[i + 1]; const q = xy(s, x, y).map(Math.floor);
      if (!(Math.max(p[0], q[0]) < 0 || Math.min(p[0], q[0]) >= W || Math.max(p[1], q[1]) < 0 || Math.min(p[1], q[1]) >= H)) {
        let [x0, y0] = p; const dx = Math.abs(q[0] - x0), dy = -Math.abs(q[1] - y0), sx = x0 < q[0] ? 1 : -1, sy = y0 < q[1] ? 1 : -1; let e = dx + dy;
        for (;;) { const c = at(x0, y0); if (c === RD_LAND || c === RD_STATE) cls[y0 * W + x0] = v; if (x0 === q[0] && y0 === q[1]) break; const e2 = 2 * e; if (e2 >= dy) { e += dy; x0 += sx; } if (e2 <= dx) { e += dx; y0 += sy; } }
      }
      p = q;
    }
  }
  if (names) placeNames(cls, squares, vx, vy, z);
  else if (!radarNew()) for (let i = 0; i < W * H; i++) if (cls[i] === RD_COUNTRY) cls[i] = RD_STATE;   // older screens don't know country lines
  const out = new Uint8Array(16 + W * H), dv = new DataView(out.buffer);
  out.set([80, 74, 82, 77]); dv.setFloat32(4, lat, true); dv.setFloat32(8, lon, true); out[12] = z; out[13] = RD_HX;
  out.set(cls, 16);
  return out;
}
// City names: a dot and the name for the biggest cities that fit, clear of home, the clock and each other. A city
// right at home gets its name beside the pin instead. M, N and W are wider than the clock's 3x5 letters, to be readable.
const RD_WIDE = { M: [17, 27, 21, 17, 17], W: [17, 17, 21, 27, 17], N: [9, 13, 11, 9, 9] };
function nameInk(s) {
  const ink = []; let x = 0;
  for (const ch of s) {
    const big = RD_WIDE[ch], w = big ? (ch === 'N' ? 4 : 5) : ch === ' ' || ch === '.' ? 2 : 3, k = RD_CHARS.indexOf(ch), gl = k < 0 ? 0 : RD_BITS[k];
    for (let j = 0; j < 5; j++) for (let i = 0; i < w; i++) if (big ? big[j] >> (w - 1 - i) & 1 : ch !== ' ' && gl & (0x4000 >> (j * 3 + (ch === '.' ? 1 : i)))) ink.push([x + i, j]);
    x += w + 1;
  }
  return { ink, w: x - 1 };
}
function placeNames(cls, squares, vx, vy, z) {
  const hx = RD_HX, hy = H / 2, taken = [[hx - 4, hy - 8, hx + 5, hy + 3], [W - 46, H - 9, W, H], [0, H - 9, 46, H]];
  const hit = (a) => a[0] < 1 || a[1] < 1 || a[2] >= W - 1 || a[3] >= H - 3 || taken.some(b => a[0] < b[2] && a[2] > b[0] && a[1] < b[3] && a[3] > b[1]);
  const list = squares.flatMap(s => s.d.city.map(([name, la, lo, pop]) => { const [x, y] = mercPx(la, lo + s.gx - s.wx, z); return { name: name.toUpperCase().replace(/[^A-Z0-9 .-]/g, ''), x: Math.floor(x - vx), y: Math.floor(y - vy), pop }; }))
    .filter(c => c.x > 1 && c.y > 1 && c.x < W - 2 && c.y < H - 4 && c.name && c.name.length <= 13).sort((a, b) => b.pop - a.pop);
  const near = list.find(c => Math.hypot(c.x - hx, c.y - hy) < (c.pop >= 1000 ? 6 : 3));
  if (near) { list.splice(list.indexOf(near), 1); list.unshift(near); }
  let n = 0; const dots = [[hx, hy]];
  const shown = new Set();
  for (const [apart, most] of [[24, 4], [12, 2]]) for (const c of list) {   // spread out; closer together only when there would be just one
    if (n >= most) break;
    if (shown.has(c) || (c !== near && c.pop < 1000 && dots.some(([x, y]) => Math.hypot(c.x - x, c.y - y) < apart))) continue;   // millions-cities always
    const { ink, w } = nameInk(c.name), home = c === near, dot = home ? [] : [[c.x, c.y], [c.x + 1, c.y], [c.x, c.y + 1], [c.x + 1, c.y + 1]];
    const spots = home ? [[hx - 5 - w, hy - 5], [hx + 6, hy - 5], [hx - (w >> 1), hy + 4]] : [[c.x + 4, c.y - 2], [c.x - 2 - w, c.y - 2], [c.x - (w >> 1), c.y - 7], [c.x - (w >> 1), c.y + 4]];
    if (!home && hit([c.x - 1, c.y - 1, c.x + 3, c.y + 3])) continue;
    // over land if it can, so the shore stays in one piece
    const wet = ([x, y]) => { let v = 0; for (let j = 0; j < 5; j++) for (let i = 0; i < w; i++) { const k = cls[(y + j) * W + x + i]; v += k === RD_SHORE ? 6 : k ? 1 : 0; } return v; };
    const s = spots.filter(([x, y]) => !hit([x - 1, y - 1, x + w + 1, y + 6])).sort((a, b) => wet(a) - wet(b))[0]; if (!s) continue;
    const put = (x, y, v) => { if (x >= 0 && y >= 0 && x < W && y < H && (v !== RD_EDGE || cls[y * W + x] < RD_CITY)) cls[y * W + x] = v; };
    const abs = ink.map(([x, y]) => [x + s[0], y + s[1]]);
    for (const [x, y] of [...abs, ...dot]) for (let j = -1; j <= 1; j++) for (let i = -1; i <= 1; i++) put(x + i, y + j, RD_EDGE);
    for (let y = 0; y < 5; y++) for (let x = 0; x < w; x++) put(s[0] + x, s[1] + y, RD_EDGE);   // no rain inside the letters
    for (const [x, y] of abs) put(x, y, RD_NAME);
    for (const [x, y] of dot) put(x, y, RD_CITY);
    taken.push([s[0] - 2, s[1] - 2, s[0] + w + 2, s[1] + 7], [c.x - 1, c.y - 1, c.x + 3, c.y + 3]); dots.push([c.x, c.y]); shown.add(c); n++;
  }
}
// 3x5 letters for the radar labels (the card's rdGlyph).
const RD_CHARS = '0123456789:- .ABCDEFGHIJKLMNOPQRSTUVWXYZ', RD_BITS = [
  0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7292, 0x7BEF, 0x7BCF, 0x0410, 0x01C0, 0x0000, 0x0002,
  0x2BED, 0x6BAE, 0x3923, 0x6B6E, 0x79A7, 0x79A4, 0x396B, 0x5BED, 0x7497, 0x126A, 0x5BAD, 0x4927, 0x5FED, 0x6B6D, 0x2B6A,
  0x6BA4, 0x2B73, 0x6BAD, 0x388E, 0x7492, 0x5B6F, 0x5B6A, 0x5BFD, 0x5AAD, 0x5A92, 0x72A7];
const RD_LED = ['', '#003c00', '#006400', '#009600', '#00dc00', '#ffdc00', '#ff8c00', '#ff1e00', '#b40000', '#ff00c8', '#ffffff'];
const RD_MAPC = ['', '#001440', '#0050b4', '', '#3a3a3a', '', '#6a6a6a', '#ffffff', '#a8a8a8', ''], RD_PIN = ['..###..', '.#####.', '.##o##.', '.#####.', '..###..', '...#...', '...#...'];
function rdText(s, x, y, c) { const { ink, w } = nameInk(s); if (c) for (const [i, j] of ink) P(x + i, y + j, c); return w; }
// Preview: the town's map (made the first time the screen shows) and a made-up storm line heading for home, the same one
// the card's /buddy page plays (radar.ino rdFake and rdCompose: change them together).
function rdFake(i, x, y) {
  const X = x - 8 * i, Y = y - i, n = Math.sin(X * 0.55 + Y * 0.31) + Math.sin(X * 0.23 - Y * 0.47 + 2) + Math.sin(Y * 0.8 + X * 0.12);
  const d = X - 22 - 6 * Math.sin(Y * 0.09) - 3 * Math.sin(Y * 0.23 + 1);
  const l = d > 0 ? 7.6 - d * 1.1 + n * 0.7 : Math.max(7.6 + d * 0.6, 3.2 + (d < -24 ? (d + 24) * 0.3 : 0)) + n * 0.5;
  return Math.max(0, Math.min(9, Math.trunc(l)));
}
const rdFakes = [];                               // the 7 pictures, made once
function drawRadar(it, w, ms) {
  tctx.fillStyle = '#000'; tctx.fillRect(0, 0, W, H);
  if (!rdFakes.length) for (let i = 0; i < 7; i++) rdFakes.push(Uint8Array.from({ length: W * H }, (_, k) => rdFake(i, k % W, Math.trunc(k / W))));
  const lat = +it.lat, lon = +it.lon, real = it.lat && it.lat !== 'auto' && !isNaN(lat), z = rdZoom(it), key = radarKey(lat, lon, z);
  if (real && it.rmapKey !== key) { it.rmapKey = key; it.rmap = null; radarMap(lat, lon, z).then(m => { if (it.rmapKey === key) it.rmap = m; }); }
  const map = real ? it.rmap : null, run = 6 * 850, at = Math.min(ms % (run + 2500), run), k = Math.min(5, Math.trunc(at / 850)), t = Math.trunc((at - k * 850) * 256 / 850);
  const near = (v) => Math.sign(v) * Math.round(Math.abs(v)), ax = near(8 * t / 256), ay = near(t / 256), bx = -near(8 * (256 - t) / 256), by = -near((256 - t) / 256);
  const get = (f, x, y) => x >= 0 && x < W && y >= 0 && y < H ? f[y * W + x] : -1;
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    let p = get(rdFakes[k], x - ax, y - ay), q = get(rdFakes[k + 1], x - bx, y - by);
    if (p < 0) p = q; else if (q < 0) q = p;
    const lv = (p * (256 - t) + q * t + 128) >> 8, m = map ? map[16 + y * W + x] : 0, c = !lv || m >= 7 ? RD_MAPC[m] : m === 2 ? '#3c8cff' : RD_LED[lv];
    if (c) P(x, y, c);
  }
  const hx = RD_HX, hy = H / 2;
  for (const pass of [0, 1]) RD_PIN.forEach((r, j) => [...r].forEach((c, i) => {
    if (c === '.') return;
    const x = hx - 3 + i, y = hy - 6 + j;
    if (pass) P(x, y, c === 'o' ? '#ff1e00' : '#ffffff'); else { tctx.fillStyle = '#000'; tctx.fillRect(x - 1, y - 1, 3, 3); }
  }));
  const ago = Math.trunc((3600 - k * 600 - Math.trunc(600 * t / 256) + 150) / 300) * 5, s = ago ? ago + ' MIN AGO' : 'NOW', tw = rdText(s, 0, 0);
  tctx.fillStyle = '#000'; tctx.fillRect(W - tw - 3, H - 9, tw + 3, 7); rdText(s, W - tw - 1, H - 8, ago ? '#a8a8a8' : '#ffc83c');
  const mi = w.F !== false, d = mi ? (z >= 6 ? 10 : 50) : z >= 6 ? 20 : 100, len = Math.min(40, Math.round((mi ? d : d / 1.609) / (156543.03 / 2 ** z * Math.cos((real ? lat : 40) * Math.PI / 180) / 1609.34)));
  const u = d + (mi ? ' MI' : ' KM'), uw = rdText(u, 0, 0);
  tctx.fillStyle = '#000'; tctx.fillRect(0, H - 9, len + uw + 6, 7); tctx.fillStyle = '#a8a8a8'; tctx.fillRect(1, H - 5, len, 1); tctx.fillRect(1, H - 7, 1, 5); tctx.fillRect(len, H - 7, 1, 5);
  rdText(u, len + 4, H - 8, '#a8a8a8');
  tctx.fillStyle = '#000'; tctx.fillRect(0, H - 2, W, 2); tctx.fillStyle = '#282828'; tctx.fillRect(0, H - 1, W, 1); tctx.fillStyle = '#ffc83c'; tctx.fillRect(0, H - 1, Math.trunc(at * W / run), 1);
}
// The line under the temperature takes turns, like the card: the sky, then only what matters today (rain or snow
// on the way, else today's chance when 10% or more; strong gusts; high UV in the daytime; unhealthy air), then feels like.
function wxSay(w, pj) {
  const say = [[wxWord(w.code, w.day), TH().acc]], rs = rainSoon(w);
  if (rs.m >= 0) say.push([rainSoonText(rs), rs.snow ? '#ffffff' : WX_PCT]);
  else if (!w.wetNow && w.fc?.[0]?.[3] >= 10) say.push([(wxKind(w.fc[0][0]) === 'snow' ? 'SNOW ' : 'RAIN ') + Math.round(w.fc[0][3]) + '%', TH().acc]);
  const amt = wxGraph() && wgAmount(w, 0);
  if (amt) say.push([`${amt.snow ? 'SNOW' : 'RAIN'} TODAY ${amt.v} ${w.F ? 'IN' : amt.snow ? 'CM' : 'MM'}`, amt.snow ? '#ffffff' : WX_PCT]);
  if (w.gust >= (w.F ? 30 : 50)) say.push(['GUSTS ' + Math.round(w.gust) + (w.F ? ' MPH' : ' KM/H'), TH().acc]);
  if (w.day && w.uv >= 6) say.push([`UV ${Math.round(w.uv)} ${uvWord(w.uv)}`, uvColor(w.uv)]);
  if (w.aqi > 100) say.push([`AIR ${w.aqi} ${aqiCat(w.aqi) === 2 ? 'POOR' : AQI_WORD[aqiCat(w.aqi)]}`, AQI_COLOR[aqiCat(w.aqi)]]);
  say.push(['FEELS ' + Math.round(w.feels ?? w.temp) + (pj ? '\x7f' : ''), TH().acc]);
  return say;
}
// Which screens have something to show (the card skips the others), and how to draw each.
const WX_HAS = { rainsoon: (w) => rainSoon(w).m >= 0, radar: (w) => rainSoon(w).m >= 0, hourly: (w) => w.hr?.length, fc: (w) => w.fc?.length,
  details: () => true, wind: () => true, humidity: () => true, air: (w) => w.aqi >= 0, sun: () => true };
const WX_DRAW = { rainsoon: (it, w, ms) => rainWalkOn() ? drawRainWalk(it, w, ms) : drawRainSoon(it, w, ms), radar: drawRadar, hourly: (it, w, ms, f, t) => hoursGraph(it, w) ? (walkOn() ? drawHoursWalk(it, w, ms) : drawHoursGraph(w, f, ms)) : drawHourStrip(it, w, ms, f, t),
  fc: (it, w, ms, f, t) => daysGraph(it, w) ? drawDaysGraph(w, f, ms) : drawForecast(it, w, t, ms),
  details: (it, w, ms) => buddyOn() ? drawWindHumidity(it, w, ms) : drawDetails(it, w), wind: (it, w, ms) => wnShow(it, w, ms, 0), humidity: (it, w, ms) => wnShow(it, w, ms, 1), air: (it, w, ms) => airWalkOn(w) ? drawAirWalk(it, w, ms) : drawAir(it, w),
  sun: (it, w, ms, f) => sunWalkOn(w) ? drawSunWalk(it, w, ms) : drawSun(it, w, ms, f) };
// Screens where the weather buddy walks the 12 hours (8-walk.js: not in the card's built-in copy of the app).
const walkOn = () => typeof drawHoursWalk === 'function' && (card.budwalk || card.fw === '?');
const rainWalkOn = () => typeof drawRainWalk === 'function' && (card.rainwalk || card.fw === '?');   // the next 2 hours too (9-rain.js)
// The same screens play wind and humidity, air quality and the sun with the buddy (9-wind.js, 9-window.js, 9-air.js, 9-sun.js).
const buddyOn = () => rainWalkOn() && typeof drawWindHumidity === 'function', airWalkOn = (w) => buddyOn() && xaOn(w), sunWalkOn = (w) => buddyOn() && zsOk(w);
const wnShow = (it, w, ms, hum) => { if (!buddyOn()) return drawDetails(it, w); wwClear(); (hum ? drawWindow : drawWind)(it, w, ms); };
// Screens with their own rain and snow: "match the weather" stays off there, like on the card.
const WX_OWN = { rainsoon: () => rainWalkOn(), hourly: (it, w) => hoursGraph(it, w), fc: (it, w) => daysGraph(it, w), details: () => buddyOn(), wind: () => buddyOn(), humidity: () => buddyOn(), air: (it, w) => airWalkOn(w), sun: (it, w) => sunWalkOn(w) };
const WX_MINMS = { rainsoon: (it, w) => rainWalkOn() ? wsMs(it, w) : 0, hourly: (it, w) => hoursGraph(it, w) ? (walkOn() ? wwMs(it, w) : wgSkyMs(it)) : stripMs(hourN(it, w) * 32), fc: (it, w) => daysGraph(it, w) ? 0 : stripMs(3 + dayN(it, w) * 25),
  details: (it) => buddyOn() ? 2 * wnMs(it) : 0, air: (it, w) => airWalkOn(w) ? xaMs(it, w) : 0, sun: (it, w) => sunWalkOn(w) ? zsMs(it, w) : 0 };   // strips last at least this long
// (a screen just ticked shows even when it has nothing to say right now, so its box can be tried)
const wxScreens = (it, w, focus = it.focusPage) => WX_PAGES.filter(p => it[p[1]] && (WX_HAS[p[1]](w) || focus === p[1] || (p[1] === 'radar' && it.radarAlways))).map(p => p[1]);
// ---------- One round: the item once through its screens (the card's playWeather: change them together) ----------
// Screens that report wxturns play "now" for 6 s (WX_LOOK), the 5 days for 8 (WX_DAYS_LOOK) and one of wind, humidity, air and sun a round;
// strong wind and bad air play every round, before the one whose turn it is. Older screens play everything, 10 s each.
const WX_LOOK = 6, WX_DAYS_LOOK = 8, wxTurns = () => !!card.wxturns || card.fw === '?';
const wxBuddyTimes = () => typeof drawWindHumidity === 'function' && (wxTurns() ? !!card.budwalk || card.fw === '?' : buddyOn());   // one P5 has the walks too, but no preview of them
const RD_LOOP = 6 * 850 + 2500;
function wxLen(it, w, s) {                         // how long a screen lasts (ms)
  const per = (it.secs || 10) * 1000, short = wxTurns() ? (it.secs || WX_LOOK) * 1000 : per, bud = wxBuddyTimes();
  const w5 = card.wall, small = w5 && typeof WALL_KIND !== 'undefined' && WALL_KIND[w5.kind]?.w * w5.cols < W, tall = small && WALL_KIND[w5.kind].h * w5.rows === H;
  if (tall && (s === 'hourly' || s === 'fc')) return Math.max(per, s === 'hourly' ? 16000 : 0);   // two P5: a few hours or days at a time
  if (s === 'now') {                               // long enough for every line; small walls have more of them
    return Math.max(short, (wxSay(w, curLabels).length + (small && !tall ? 1 : 0) + ((small || w5?.fine) && items.filter(i => i.kind === 'weather').length > 1 ? 1 : 0)) * 2500);
  }
  if (s === 'fc' && daysGraph(it, w)) return wxTurns() ? (it.secs || WX_DAYS_LOOK) * 1000 : per;
  if (s === 'radar' && radarNew()) return Math.max(1, Math.floor((per + RD_LOOP / 2) / RD_LOOP)) * RD_LOOP;
  if (bud && (s === 'wind' || s === 'humidity')) return wnMs(it);
  if (bud && s === 'details') return 2 * wnMs(it);
  if (bud && s === 'rainsoon') return wsMs(it, w);
  if (bud && s === 'air' && xaOn(w)) return xaMs(it, w);
  if (bud && s === 'sun' && zsOk(w)) return zsMs(it, w);
  return Math.max(per, WX_MINMS[s]?.(it, w) || 0);
}
// { every: the screens of every round, turns: those that take turns, one a round }
function wxRound(it, w, focus = it.focusPage) {
  const all = ['now', ...wxScreens(it, w, focus)];
  if (!wxTurns()) return { every: all, turns: [] };
  const windy = w.gust >= (w.F ? 30 : 50), every = [], turns = [];
  for (const s of all) {
    if (s === 'details' && wxBuddyTimes()) { (windy ? every : turns).push('wind'); turns.push('humidity'); }
    else if (s === 'details') (windy ? every : turns).push(s);
    else if (s === 'air') (w.aqi > 100 ? every : turns).push(s);
    else (s === 'sun' ? turns : every).push(s);
  }
  return { every, turns };
}
// "About 31 seconds a round", on a dry day (rain and radar come on top when something is on the way).
function wxRoundNote(it) {
  const p = it.el?.querySelector('.wround'); if (!p) return;
  const w = it.wx || { ...SAMPLE_WX, fc: SAMPLE_WX.fc.map((d, i) => i ? d : [2, 75, 58, 0]) };
  const wet = ['rainsoon', 'radar'], keep = (s) => !wet.includes(s) || (s === 'radar' && it.radarAlways);
  const { every, turns } = wxRound(it, w, null), len = (l) => l.reduce((a, s) => a + wxLen(it, w, s), 0);
  const s = Math.round((len(every.filter(keep)) + (turns.length ? len(turns) / turns.length : 0)) / 1000);
  p.textContent = `About ${s} seconds a round${it.rainsoon || it.radar ? ', longer when rain or snow is on the way' : ''}.`;
}
// Every item key the checkboxes use (for loading a show from the card).
const WX_KEYS = WX_PAGES.map(p => p[1]);
// ---------- Stocks: the screen reads the same small files from the website (tools/build-feeds.mjs) ----------
const FEEDS = SITE + 'feeds/';
const feedCache = {};
const feedText = (name) => feedCache[name] ??= fetch(FEEDS + name, { cache: 'no-cache' }).then(r => r.ok ? r.text() : '').catch(() => '');
const tsv = (txt) => txt.split('\n').filter(l => l && l[0] !== '#').map(l => l.split('\t'));
const SAMPLE_MKT = [['^GSPC', 'S&P 500', '6910', '38', '0.55', '1,0,2,3,3,5,7,6,8,8,10,9,11,13,12,15', String(Math.round(Date.now() / 1000) - 300), 'o', '100', ':<52=BGFKQPTVSXZ^\\aehgkmo']];
const MKT_LABEL = { '^GSPC': 'S&P 500', '^DJI': 'DOW', '^IXIC': 'NASDAQ' };
let MARKETS = null;
const loadMarkets = () => MARKETS ??= fetch(FEEDS + 'index.json', { cache: 'no-cache' }).then(r => r.json()).then(j => j.markets)
  .catch(() => Object.entries(MKT_LABEL).map(([sym, label]) => ({ sym, label })))
  .then(l => { l.forEach(m => MKT_LABEL[m.sym] = m.label); return l; });
async function stocksFetch(it) { const l = tsv(await feedText('markets.txt')); it.quotes = l.length ? l : null; }
const commas = (n) => { const [a, b] = String(n).replace('-', '').split('.'); return a.replace(/\B(?=(\d{3})+(?!\d))/g, ',') + (b ? '.' + b : ''); };
function drawStocks(it, t) {        // one symbol at a time, as screens up to 1.6.0 play it
  const all = it.quotes || SAMPLE_MKT;
  const pick = it.syms.split(',').filter(Boolean).map(s => all.find(q => q[0] === s)).filter(Boolean);
  const list = pick.length ? pick : SAMPLE_MKT;
  if (typeof stkShown === 'function' && stkShown()) { drawStocksNew(it, list, t); return; }   // the board and the buddy on the day's line (9-stocks.js, website copy only)
  const per = it.secs ? Math.max(3000, it.secs * 1000 / list.length) : 5000;
  const q = list[Math.floor(t / per) % list.length];
  const up = q[3][0] !== '-', col = up ? '#30dc6e' : '#ff4650';
  const price = commas(q[2]), pct = (up ? '+' : '-') + q[4].replace('-', '') + '%', chg = commas(q[3]);
  smallF(); tctx.textBaseline = 'top';
  tctx.fillStyle = TH().acc; T(q[1], 2, 1);
  tctx.fillStyle = col; T(pct, W - 1 - M(pct), 1);
  tctx.textBaseline = 'alphabetic';
  fitBig(Math.min(it.font, it.font >= 8 ? 11 : 3), price, W - 2);
  drawStr(it, price, (W - M(price)) / 2, Math.round(9 + (30 + capOf()) / 2), t);
  smallF(); tctx.textBaseline = 'top';
  const cx = (W - M(chg) - 9) / 2;
  tctx.fillStyle = col; tctx.beginPath();
  if (up) { tctx.moveTo(cx, 47); tctx.lineTo(cx + 6, 47); tctx.lineTo(cx + 3, 41); } else { tctx.moveTo(cx, 41); tctx.lineTo(cx + 6, 41); tctx.lineTo(cx + 3, 47); }
  tctx.fill(); T(chg, cx + 9, curLabels ? 40 : 41);
  const v = (q[5] || '').split(',').map(Number);
  tctx.strokeStyle = col; tctx.lineWidth = 1; tctx.beginPath();
  v.forEach((y, i) => { const x = 2 + i * (W - 4) / Math.max(1, v.length - 1) + 0.5, yy = 63 - Math.trunc(y * 14 / 15) + 0.5; i ? tctx.lineTo(x, yy) : tctx.moveTo(x, yy); });
  tctx.stroke();
}
async function wxFetch(it) {
  if (!it.lat || it.lat === 'auto') { it.wx = null; return; }
  const F = it.unit === 'F' || (it.unit === 'A' && usesF());
  try {
    const ask = (sky) => fetch(`https://api.open-meteo.com/v1/forecast?latitude=${it.lat}&longitude=${it.lon}&current=temperature_2m,apparent_temperature,weather_code,is_day,relative_humidity_2m,wind_speed_10m,wind_gusts_10m,wind_direction_10m,uv_index,dew_point_2m&minutely_15=precipitation,snowfall&forecast_minutely_15=9&hourly=temperature_2m,weather_code,precipitation_probability,is_day${sky ? ',sunshine_duration' : ''}&forecast_hours=25&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,snowfall_sum,precipitation_sum,sunrise,sunset${sky}&timezone=auto&forecast_days=14${F ? '&temperature_unit=fahrenheit&wind_speed_unit=mph' : ''}`);
    const rep = obsGet(+it.lat, +it.lon);
    let r = await ask(',sunshine_duration,daylight_duration,cloud_cover_mean');
    if (r.status === 400) r = await ask('');       // the service dropped one of these: go without (like the card)
    const j = await r.json(), c = j.current, d = j.daily, h = j.hourly, m = j.minutely_15, rain = d.precipitation_probability_max || [];
    const hm = (iso) => iso ? +iso.slice(11, 13) * 60 + +iso.slice(14, 16) : null;
    const wx = { temp: c.temperature_2m, feels: c.apparent_temperature ?? c.temperature_2m, code: c.weather_code, day: !!c.is_day, F, off: j.utc_offset_seconds || 0,
      hum: c.relative_humidity_2m, wind: c.wind_speed_10m, gust: c.wind_gusts_10m, windDir: c.wind_direction_10m, uv: c.uv_index, dew: c.dew_point_2m,
      hi: d.temperature_2m_max[0], lo: d.temperature_2m_min[0], sunrise: hm(d.sunrise?.[0]), sunset: hm(d.sunset?.[0]), sunrise2: hm(d.sunrise?.[1]),
      fc: d.weather_code.map((code, i) => { const [c, sky] = wxSky(code, d.sunshine_duration?.[i], d.daylight_duration?.[i], d.cloud_cover_mean?.[i]); return [c, d.temperature_2m_max[i], d.temperature_2m_min[i], rain[i], d.snowfall_sum?.[i], d.precipitation_sum?.[i], sky]; }),
      hr: h ? h.time.map((_, i) => [h.temperature_2m[i], h.weather_code[i], h.precipitation_probability[i] ?? 0, !!h.is_day[i]]) : [], hr0: h ? +h.time[0].slice(11, 13) : 0,
      mn: m ? m.time.map((_, i) => [m.precipitation[i] ?? 0, m.snowfall?.[i] ?? 0]) : [], mn0: m ? hm(m.time[0]) : null, aqi: -1 };
    let sky = null, vis = null;
    try {                                          // the US: the sky of the dry hours from the weather service's blend (the card's skyGet)
      const q = await fetch(`https://api.open-meteo.com/v1/forecast?latitude=${it.lat}&longitude=${it.lon}&hourly=cloud_cover,visibility&forecast_hours=25&timezone=auto&models=ncep_nbm_conus`);
      const n = q.ok ? (await q.json()).hourly : null;
      if (n?.cloud_cover && n.time?.[0] === h?.time[0]) { sky = n.cloud_cover; vis = n.visibility; }
    } catch { /* the usual forecast is fine */ }
    it.wx = await wxPutRight(wx, j, await rep, +it.lat, +it.lon, sky, vis);
    fetch(`https://air-quality-api.open-meteo.com/v1/air-quality?latitude=${it.lat}&longitude=${it.lon}&current=us_aqi&hourly=us_aqi&timezone=auto&forecast_hours=15`).then(r => r.json())
      .then(a => { if (it.wx && a.current?.us_aqi != null) {
        const h = a.hourly?.us_aqi || [], end = h.findIndex(v => v == null);
        Object.assign(it.wx, { aqi: tr(a.current.us_aqi), aqH: h.slice(0, end < 0 ? h.length : end).map(v => Math.max(0, Math.min(500, tr(v)))), aqHr0: +(a.hourly?.time?.[0] || '').slice(11, 13) || 0 });
        wxRoundNote(it);
      } }).catch(() => {});
  } catch { it.wx = null; }
  wxRoundNote(it);
  alertsFetch(it);
}
// ---------- Weather alerts (US, weather.gov), like the card's alertsFetch / playAlert ----------
const ALERT_COLOR = ['', '#ffd200', '#ff8c00', '#ff1e1e'], ALERT_WORD = ['', 'ADVISORY', 'WATCH', 'WARNING'];
const alertLevel = (ev) => { const l = ev.split(' ').pop(); return l === 'Warning' || l === 'Emergency' ? 3 : l === 'Watch' ? 2 : l === 'Advisory' || l === 'Alert' ? 1 : 0; };
function alertList(features) {
  const out = [];
  for (const { properties: p } of features) {
    const level = alertLevel(p.event || ''), until = Date.parse(p.ends || p.expires || '') || 0;
    if (!level || p.messageType === 'Cancel' || (until && until < Date.now())) continue;
    const title = (p.event.includes(' ') ? p.event.slice(0, p.event.lastIndexOf(' ')) : p.event).toUpperCase().slice(0, 31);
    const same = out.find(a => a.level === level && a.title === title);
    if (same) same.until = Math.max(same.until, until); else out.push({ title, level, until });
  }
  return out.sort((a, b) => b.level - a.level).slice(0, 3);
}
async function alertsFetch(it) {
  if (!it.alerts || !it.lat || it.lat === 'auto') { it.alertList = []; return; }
  try {
    const r = await fetch(`https://api.weather.gov/alerts/active?status=actual&point=${(+it.lat).toFixed(4)},${(+it.lon).toFixed(4)}`, { headers: { Accept: 'application/geo+json' } });
    it.alertList = r.ok ? alertList((await r.json()).features || []) : [];
  } catch { it.alertList = []; }
}
const SAMPLE_ALERTS = () => [{ title: 'WINTER STORM', level: 3, until: Date.now() + 5 * 3600e3 }, { title: 'WIND CHILL', level: 2, until: Date.now() + 30 * 3600e3 }];
function alertUntil(u) {
  if (!u) return 'IN EFFECT';
  const d = new Date(u), h = d.getHours() % 12 || 12, m = d.getMinutes();
  let s = `UNTIL ${h}${m ? (m < 10 ? ':0' : ':') + m : ''} ${d.getHours() < 12 ? 'AM' : 'PM'}`;
  if (d.toDateString() !== new Date().toDateString()) s += ' ' + ['SUN', 'MON', 'TUE', 'WED', 'THU', 'FRI', 'SAT'][d.getDay()];
  return s;
}
function alertTriangle(cx, top, c, mark) {
  tctx.fillStyle = c; for (let r = 0; r < 10; r++) { const half = Math.trunc(r * 5 / 9); tctx.fillRect(cx - half, top + r, half * 2 + 1, 1); }
  tctx.fillStyle = mark; tctx.fillRect(cx, top + 3, 1, 4); tctx.fillRect(cx, top + 8, 1, 1);
}
function drawAlert(a, t) {
  const col = ALERT_COLOR[a.level], lit = a.level < 3 || Math.floor(t / 400) % 2 === 0, bar = lit ? col : '#000', ink = lit ? '#000' : col;
  tctx.fillStyle = '#000'; tctx.fillRect(0, 0, W, H);
  tctx.fillStyle = bar; tctx.fillRect(0, 0, W, 13);
  if (!lit) { tctx.fillStyle = col; tctx.fillRect(0, 0, W, 1); tctx.fillRect(0, 12, W, 1); }
  tctx.textBaseline = 'alphabetic';
  setF(9); tctx.fillStyle = ink; T(ALERT_WORD[a.level], Math.trunc((W - M(ALERT_WORD[a.level])) / 2), 1 + capOf());
  alertTriangle(7, 2, ink, bar); alertTriangle(W - 8, 2, ink, bar);
  let lines = [], font = 8;
  for (const f of [11, 10, 9, 8]) {
    setF(f); const l = []; let cur = '', fits = true;
    for (const w of a.title.split(' ').filter(Boolean)) { const tr = cur ? cur + ' ' + w : w; if (M(tr) <= 124) cur = tr; else { if (cur) l.push(cur); cur = w; if (M(w) > 124) fits = false; } }
    if (cur) l.push(cur);
    lines = l; font = f;
    if (fits && l.length <= (f === 11 ? 1 : f === 8 ? 3 : 2) && l.length * capOf() + (l.length - 1) * 4 <= 38) break;
  }
  setF(font); const lh = capOf(); let y = 15 + Math.trunc((38 - (lines.length * lh + (lines.length - 1) * 4)) / 2);
  tctx.fillStyle = '#fff'; for (const l of lines) { T(l, Math.trunc((W - M(l)) / 2), y + lh); y += lh + 4; }
  setF(8); const u = alertUntil(a.until); tctx.fillStyle = col; T(u, Math.trunc((W - M(u)) / 2), 54 + capOf());
}
function drawStr(it, s, x, y, t) {
  if (!it.rainbow) { tctx.fillStyle = it.fg; T(s, x, y); return; }
  const gap = curPJ ? PJFont.font(curPJ).gap : 0;
  for (let i = 0; i < s.length; i++) { tctx.fillStyle = hue(t / 4 + i * 120); T(s[i], x, y); x += M(s[i]) + gap; }
}
// US holidays: the same list and rules as the card (screens.ino HOLIDAYS). [key, menu name, screen name, month, day,
// wd, n, effect]: wd -1 = fixed date, 7 = Easter, else the n-th weekday (0 = Sunday) of the month, n -1 = the last.
const HOLIDAYS = [
  ['newyear', "New Year's Day", 'NEW YEAR', 1, 1, -1, 0, 'fireworks'], ['mlk', 'Martin Luther King Jr. Day', 'MLK DAY', 1, 0, 1, 3, 'stars'],
  ['valentine', "Valentine's Day", 'VALENTINES DAY', 2, 14, -1, 0, 'hearts'], ['presidents', "Presidents' Day", 'PRESIDENTS DAY', 2, 0, 1, 3, 'flag'],
  ['stpatrick', "St. Patrick's Day", 'ST PATRICKS DAY', 3, 17, -1, 0, 'shamrocks'], ['easter', 'Easter', 'EASTER', 0, 0, 7, 0, 'bunny'],
  ['mothers', "Mother's Day", 'MOTHERS DAY', 5, 0, 0, 2, 'hearts'], ['memorial', 'Memorial Day', 'MEMORIAL DAY', 5, 0, 1, -1, 'flag'],
  ['fathers', "Father's Day", 'FATHERS DAY', 6, 0, 0, 3, 'balloons'], ['july4', 'Fourth of July', 'JULY 4TH', 7, 4, -1, 0, 'fireworks'],
  ['labor', 'Labor Day', 'LABOR DAY', 9, 0, 1, 1, 'flag'], ['halloween', 'Halloween', 'HALLOWEEN', 10, 31, -1, 0, 'bats'],
  ['veterans', 'Veterans Day', 'VETERANS DAY', 11, 11, -1, 0, 'flag'], ['thanksgiving', 'Thanksgiving', 'THANKSGIVING', 11, 0, 4, 4, 'turkey'],
  ['christmas', 'Christmas', 'CHRISTMAS', 12, 25, -1, 0, 'sleigh']];
const dowOf = (y, m, d) => new Date(y, m - 1, d).getDay();
function holidayDay(h, y) {                       // [month, day] of holiday h in year y
  let [, , , m, d, wd, n] = h;
  if (wd === 7) {                                 // Easter (anonymous Gregorian algorithm)
    const a = y % 19, b = tr(y / 100), c = y % 100, e = (19 * a + b - tr(b / 4) - tr((b - tr((b + 8) / 25) + 1) / 3) + 15) % 30;
    const l = (32 + 2 * (b % 4) + 2 * tr(c / 4) - e - c % 4) % 7, k = tr((a + 11 * e + 22 * l) / 451);
    return [tr((e + l - 7 * k + 114) / 31), (e + l - 7 * k + 114) % 31 + 1];
  }
  if (wd >= 0 && n > 0) d = 1 + (wd - dowOf(y, m, 1) + 7) % 7 + (n - 1) * 7;
  else if (wd >= 0) { const last = new Date(y, m, 0).getDate(); d = last - (dowOf(y, m, last) - wd + 7) % 7; }
  return [m, d];
}
// Days until a countdown's date (MM-DD, a holiday key, "next" or "baby:YYYY-MM-DD"; -1 = not a date) and which
// holiday it is (-1 = none). A baby's due date counts once: late = days to go, negative past it ("any day now" for
// 21 days, as the card's babyDue).
const isBaby = (when) => /^baby:\d{4}-\d\d-\d\d$/.test(when || '');
function countdownDays(when) {
  const now = new Date(), y = now.getFullYear(), today = new Date(y, now.getMonth(), now.getDate(), 12);
  const to = (yy, m, d) => Math.round((new Date(yy, m - 1, d, 12) - today) / 864e5);
  if (isBaby(when)) { const [yy, m, d] = when.slice(5).split('-').map(Number), late = to(yy, m, d); return { n: late >= 0 ? late : late >= -21 ? 0 : -1, hol: -1, late }; }
  let n = -1, hol = -1;
  HOLIDAYS.forEach((h, i) => {
    if (when !== 'next' && when !== h[0]) return;
    for (let yy = y; yy <= y + 1; yy++) { const [m, d] = holidayDay(h, yy), k = to(yy, m, d); if (k < 0) continue; if (n < 0 || k < n) { n = k; hol = i; } break; }
  });
  if (hol < 0 && /^\d\d-\d\d$/.test(when || '')) {
    const [m, d] = when.split('-').map(Number); let yy = y;
    n = to(y, m, d); if (n < 0) n = to(++yy, m, d);
    hol = HOLIDAYS.findIndex(h => { const [hm, hd] = holidayDay(h, yy); return hm === m && hd === d; });
  }
  return { n, hol };
}
const countdownName = (it) => { const h = countdownDays(it.date).hol; return it.date === 'next' && h >= 0 ? HOLIDAYS[h][2] : it.text ? it.text.toUpperCase() : h >= 0 ? HOLIDAYS[h][2] : isBaby(it.date) ? 'BABY' : ''; };
const wxPlace = (it) => it.place || (it.lat === 'auto' ? card.place || '' : '');
// A countdown's label line, as the card's labelSlide: centered if it fits, else start, slide to the end, start over.
function Tslide(s, y, t) {
  const w = M(s); if (w <= W - 2) return T(s, (W - w) / 2, y);
  const over = w - (W - 4), k = t % (2400 + over * 30);
  T(s, 2 - (k < 1200 ? 0 : Math.min(over, Math.trunc((k - 1200) / 30))), y);
}
function renderItem(it, t) {      // t = ms since the item started
  const big = it.kind === 'clock' && typeof hlShown === 'function' && hlShown(it);   // the big clocks (9-clock.js, website copy only)
  curLabels = big || it.font >= 8;
  if (it.useTheme && !it.rainbow) it.fg = TH().main;
  if (big) { drawBigClock(it, t); return tctx.getImageData(0, 0, W, H); }
  paintBg(it, t);
  tctx.textBaseline = 'alphabetic';
  if (it.kind === 'fx') return tctx.getImageData(0, 0, W, H);
  if (it.kind === 'stocks') { drawStocks(it, t); return tctx.getImageData(0, 0, W, H); }
  if (it.kind === 'dates') {                       // like the card's playDates: one screen per date coming up
    const e = datesShown(it, t);
    smallF(); tctx.textBaseline = 'top';
    if (!e) { tctx.fillStyle = TH().dim; T('ADD SOME DATES', (W - M('ADD SOME DATES')) / 2, 28); return tctx.getImageData(0, 0, W, H); }
    const [bigS, l1, l2] = datesLines(e, it.font);
    tctx.textBaseline = 'alphabetic';
    fitBig(it.font, bigS, W - 2, 0);
    drawStr(it, bigS, (W - M(bigS)) / 2, Math.round((40 + capOf()) / 2), t);
    smallF(); tctx.textBaseline = 'top';
    tctx.fillStyle = TH().main; T(l1, (W - M(l1)) / 2, 42); tctx.fillStyle = TH().acc; T(l2, (W - M(l2)) / 2, 53);
    return tctx.getImageData(0, 0, W, H);
  }
  if (it.kind === 'weather') {
    const w = it.wx || SAMPLE_WX, f = Math.floor(t / 40);
    // same order as the card: alerts (4.5 s each), the weather, then the other screens; as many rounds as there are turns
    const al = it.alerts ? (it.alertSample > performance.now() ? SAMPLE_ALERTS() : it.alertList || []) : [];
    const say = wxSay(w, curLabels), nowLen = wxLen(it, w, 'now');   // stays long enough for every line
    const { every, turns } = wxRound(it, w), lens = {}, seq = [];   // seq = [screen, starts at]
    let cyc = 0;
    for (let r = 0; r < Math.max(1, turns.length); r++) {
      for (const a of al) { seq.push([a, cyc]); cyc += 4500; }
      for (const s of turns.length ? [...every, turns[r]] : every) { seq.push([s, cyc]); cyc += lens[s] ??= wxLen(it, w, s); }
    }
    const focus = it.focusPage === 'details' && !lens.details ? 'wind' : it.focusPage, jump = (focus && seq.find(e => e[0] === focus)?.[1]) || 0;
    const tc = ((t + jump) % cyc + cyc) % cyc;     // t can be a little below 0 right after a change
    let q = 0; while (q + 1 < seq.length && tc >= seq[q + 1][1]) q++;
    const [scr, from] = seq[q], tw0 = tc - from;
    if (typeof scr !== 'string') { drawAlert(scr, tw0); return tctx.getImageData(0, 0, W, H); }
    if (scr !== 'now' && it.effect === 'auto' && WX_OWN[scr]?.(it, w)) { tctx.fillStyle = it.bg; tctx.fillRect(0, 0, W, H); }   // the graphs have their own rain and snow
    if (scr !== 'now') { WX_DRAW[scr](it, w, tw0, f, t); return tctx.getImageData(0, 0, W, H); }
    const kind = wxKind(w.code);
    const sign = () => { if (al.some(a => a.level === 3) && Math.floor(t / 400) % 2 === 0) alertTriangle(5, 0, ALERT_COLOR[3], '#000'); };
    if (typeof drawNow === 'function' && nowLook()) drawNow(it, w, kind, f, t, sign);   // 9-now.js, website copy only
    else {
      wxIcon(kind, w.day, f);
      sign();
      const temp = String(Math.round(w.temp)) + (curLabels ? '\x7f' : ''), deg = curLabels ? 0 : 8;   // Jumbo has a degree sign
      fitBig(it.font, temp, curLabels ? 78 : 70);
      const tw = M(temp), x = 48 + Math.floor((80 - tw - deg) / 2), base = Math.round(2 + (38 + capOf()) / 2);
      drawStr(it, temp, x, base, t);
      if (!curLabels) { tctx.strokeStyle = it.rainbow ? hue(t / 4) : it.fg; tctx.lineWidth = 1.5; tctx.beginPath(); tctx.arc(x + tw + 4.5, base - capOf() + 3.5, 2, 0, 6.2832); tctx.stroke(); }
    }
    smallF(); tctx.textBaseline = 'top';
    const [word, wordC] = say[Math.min(say.length - 1, Math.floor(tw0 / (nowLen / say.length)))], l2 =`H${Math.round(w.hi)} L${Math.round(w.lo)} ${wxPlace(it).toUpperCase()}`.slice(0, 21);
    tctx.fillStyle = wordC; T(word, Math.max(0, Math.min(Math.trunc(88 - M(word) / 2), W - 1 - M(word))), 44);
    // same as the card: "H" warm and "L" cool with 1 px after each, numbers in the main color, the town dim
    const lP = l2.indexOf(' L') + 1, tP = l2.indexOf(' ', lP) < 0 ? l2.length : l2.indexOf(' ', lP);
    const x2 = Math.trunc(W / 2 - Math.trunc((M(l2) + 2) / 2)), at = (k) => (k ? M(l2.slice(0, k) + '0') - M('0') : 0) + (k > 0) + (k > lP);
    [[0, 1, WX_HI], [1, lP, TH().main], [lP, lP + 1, WX_LO], [lP + 1, tP, TH().main], [tP, l2.length, TH().dim]].forEach(([a, b, c]) => {
      if (b > a) { tctx.fillStyle = c; T(l2.slice(a, b), x2 + at(a), 55); }
    });
    return tctx.getImageData(0, 0, W, H);
  }
  if (it.kind === 'text') {
    setF(it.font);
    const tw = M(it.text);
    const x = tw > W - 4 ? W - (Math.floor(t / 40) % (W + tw)) : (W - tw) / 2;
    drawStr(it, it.text, x, Math.round((H + capOf()) / 2), t);
  } else {
    let bigS, l1 = '', l2 = '';
    if (it.kind === 'clock') {
      const d = new Date(), h = it.h24 ? d.getHours() : (d.getHours() % 12 || 12);
      bigS = (it.h24 ? String(h).padStart(2, '0') : h) + ':' + String(d.getMinutes()).padStart(2, '0');
      l2 = d.toLocaleDateString('en-US', { weekday: 'short', month: 'short', day: 'numeric' }).replace(',', '').toUpperCase() ;
    } else {
      const { n, late } = countdownDays(it.date), name = countdownName(it);
      bigS = n ? String(n) : 'TODAY!'; l1 = n ? (n === 1 ? 'DAY UNTIL' : 'DAYS UNTIL') : name; l2 = n ? name : '';
      if (isBaby(it.date) && late <= 0) { l2 = late === 0 ? 'IS DUE' : 'ANY DAY NOW'; if (late < 0) bigS = 'SOON!'; }   // as the card
      if (isBaby(it.date) && n < 0) { bigS = '-'; l1 = 'BABY IS HERE?'; l2 = 'DUE DATE PASSED'; }
    }
    const pmW = it.kind === 'clock' && !it.h24 ? (curLabels ? PJFont.width(8, 'PM') + 2 : 13) : 0;      // 12-hour clock: small AM/PM beside the time
    fitBig(it.font, bigS, W - 2, pmW);
    const bw = M(bigS), bx = (W - bw - pmW) / 2, by = Math.round((40 + capOf()) / 2), top = by - Math.round(capOf());
    drawStr(it, bigS, bx, by, t);
    if (pmW) { smallF(); tctx.textBaseline = 'top'; tctx.fillStyle = it.rainbow ? '#fff' : it.fg; T(new Date().getHours() < 12 ? 'AM' : 'PM', bx + bw + 2, top); }
    smallF(); tctx.textBaseline = 'top';
    if (it.kind === 'clock') { tctx.fillStyle = TH().acc; T(l2, (W - M(l2)) / 2, 50); }
    else { tctx.fillStyle = TH().main; Tslide(l1, 42, t); tctx.fillStyle = TH().acc; Tslide(l2, 53, t); }
  }
  return tctx.getImageData(0, 0, W, H);
}

// Animate the thumbnails and the selected item on the big preview: only what is on the phone's screen right now (drawing a
// whole show 25 times a second kept a phone's processor busy all the time).
const onView = new IntersectionObserver((l) => l.forEach(e => { e.target.offView = !e.isIntersecting; }), { rootMargin: '100px' });
onView.observe(big);
function animate(now) {
  requestAnimationFrame(animate);                 // first: an item that fails to draw must not stop the others
  for (const it of items) {
    if (it.thumb.offView && (it !== selected || big.offView)) continue;
    try { animateItem(it, now); } catch (err) { console.warn('preview:', err); it.next = now + 1000; }
  }
}
function animateItem(it, now) {
  if (it.kind !== 'pic') {
    if (now >= (it.next || 0)) {
      it.t0 ??= now;
      // back in view (or the page is): go on where it stopped, else an effect would rush to catch up
      const away = now - it.drawnAt;
      if (away > 500 && it.t0 <= it.drawnAt) { const go = it.fx?.t0 === it.t0; it.t0 += away - 40; if (go) it.fx.t0 = it.t0; }
      it.drawnAt = now;
      const img = renderItem(it, now - it.t0);
      it.thumb.getContext('2d').putImageData(img, 0, 0);
      if (it === selected) drawLED(img);
      it.next = now + 40;
    }
    return;
  }
  if (!it.frames.length) return;
  if (now >= (it.next || 0)) {
    it.fi = ((it.fi ?? -1) + 1) % it.frames.length;
    it.next = now + it.frames[it.fi].delay;
    drawThumb(it.thumb, it.frames[it.fi].img);
    if (it === selected) drawLED(it.frames[it.fi].img);
  }
}
requestAnimationFrame(animate);

