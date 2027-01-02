// The big clocks: the preview of the card's xlive.ino, step for step (see the notes there): the buddy runs the clock,
// the sky shows through the digits, or slim digits and the weather (clean). Only in the website copy of the app.
// Two things differ from the card: another look every 20 seconds (the card: each time the clock comes on), and each one
// starts a minute behind and changes it after 3 seconds, so that the change can be seen.
const HL_TOP = 30, HL_CAP = 34, HL_X = [9, 35, 72, 98], [HM_NONE, HM_STAMP, HM_DROP, HM_RUN, HM_QUIET] = [0, 1, 2, 3, 4];
const HL_MS = 20000, HL_MON = ['JAN', 'FEB', 'MAR', 'APR', 'MAY', 'JUN', 'JUL', 'AUG', 'SEP', 'OCT', 'NOV', 'DEC'], HL_DAY = ['SUNDAY', 'MONDAY', 'TUESDAY', 'WEDNESDAY', 'THURSDAY', 'FRIDAY', 'SATURDAY'];
const hlInt = (hex) => parseInt(hex.slice(1), 16);
const hlSpringUp = (t) => t <= 0 ? 0 : 1 - Math.exp(-6.72 * t) * (Math.cos(14.52 * t) + 0.4628 * Math.sin(14.52 * t));
const hlSpring = (q) => Math.max(-2, wwRound(HL_CAP * (1 - hlSpringUp(q))));
const hlGlyphs = {};                              // the buddy clock's digits: the lit LEDs of a 22 x 34 cell
function hlLit(ch, x, y) {
  if (!(ch >= '0' && ch <= '9')) return false;
  const g = hlGlyphs[ch] ??= (() => { const a = new Uint8Array(24 * HL_CAP); PJFont.draw(12, ch, 0, HL_CAP, (px, py) => { if (px >= 0 && px < 24 && py >= 0 && py < HL_CAP) a[py * 24 + px] = 1; }); return a; })();
  return x >= 0 && x < 24 && y >= 0 && y < HL_CAP && !!g[y * 24 + x];
}
const hlCell = (F, ch, x, y) => {                 // the same for the digits of web/livefont.js
  const [at, w, dx] = F.g[ch], bits = F.bits ??= Uint8Array.from(atob(F.b), c => c.charCodeAt(0)); x -= dx;
  if (x < 0 || x >= w || y < 0 || y >= F.cap) return false;
  const i = y * w + x; return !!(bits[at + (i >> 3)] << (i & 7) & 128);
};
function hlDigit(ch, x, y, c, x0 = 0, x1 = W) {
  for (let r = Math.max(0, -y); r < HL_CAP && y + r < H; r++) for (let i = 0; i < 22; i++) if (x + i >= x0 && x + i < x1 && hlLit(ch, i, r)) wwPx(x + i, y + r, c);
}
const hlLineW = (s) => [...s].reduce((n, ch) => n + (ch === ' ' ? 3 : wgChar(ch)), -1);
function hlLine(s, x, top, c) { for (const ch of s) x += ch === ' ' ? 3 : wgChar(ch, x, top, c); }
// ---------- What it shows ----------
// What matters next, the most urgent first, each at most room LEDs wide. Rain within the hour is the only one.
function hlLines(w, room, dated) {
  const out = [], now = new Date(), hr = now.getHours(), add = (forms, c) => { const f = forms.find(x => hlLineW(x) <= room); if (f) out.push([f, c]); return !!f; };
  const when = (n, short) => n === 0 ? 'TODAY' : n === 1 ? (short ? 'TOMOR.' : 'TOMORROW') : day(n), day = (n) => HL_DAY[(now.getDay() + n) % 7].slice(0, 3);
  const { m, snow, ends } = rainSoon(w), word = snow ? 'SNOW' : 'RAIN', c = snow ? 0xDCEBFF : 0x5AB4FF;
  let close = false;
  if (m > 0) close = add([`${word} IN ${Math.max(5, tr((m + 2) / 5) * 5)} MIN`], c) && m <= 60;
  else if (m === 0) {
    let at = hhmm(tr((townMin(w) + ends + 7) / 15) * 15 % 1440, w.F).split(' ')[0]; if (w.F) at = at.replace(/:00$/, '');
    close = ends > 0 ? add([`${word} UNTIL ${at}`, (snow ? 'ENDS AT ' : 'DRY AT ') + at], c) && ends <= 60 : add([snow ? 'SNOWING NOW' : 'RAINING NOW'], c) && false;
  }
  if (close) return out;
  if (m < 0 && !wwIsWet(hlKind(w))) for (let h = 1; h < 13 && h < (w.hr?.length || 0); h++) {   // rain later today
    const k = WW_KIND.indexOf(wgKind(w.hr[h][1], w.hr[h][0], w.F, w.hr[h][2])); if (!wwIsWet(k) || !(w.hr[h][2] >= 50)) continue;
    add([`${k === K_SNOW ? 'SNOW' : 'RAIN'} AT ${wxHourName(w.hr0 + h, w.F)}`], k === K_SNOW ? 0xDCEBFF : 0x5AB4FF); break;
  }
  const cm = w.fc?.[0]?.[4] || 0;
  if (cm >= 1.3 && !(w.fc[0][3] < 30) && hr < 18) { const n = wwRound(w.F ? cm / 2.54 : cm), u = w.F ? 'IN' : 'CM'; add([`SNOW ${n} ${u} TODAY`, `SNOW ${n} ${u}`], 0xDCEBFF); }
  for (const i of items) if (i.kind === 'dates') for (const e of datesSorted(i.dates || []).filter(e => e.n <= 3).slice(0, 2)) if (e.kind !== 'o' || e.n) { const n = e.name.toUpperCase(); add([`${n} ${when(e.n)}`, `${n} ${when(e.n, true)}`, `${n} ${day(e.n)}`, n], 0xFF6EC8); }
  for (const h of HOLIDAYS) { const { n } = countdownDays(h[0]); if (n >= 0 && n < 4) { add([n ? `${h[2]} ${when(n)}` : h[2] + '!', n ? `${h[2]} ${day(n)}` : h[2], h[2]], 0xFF5046); break; } }
  if (w.fc?.length > 1) { if (hr >= 18) add([`TOMORROW ${wwRound(w.fc[1][1])}`], 0x96AAE6); else add([`HIGH ${wwRound(w.fc[0][1])} TODAY`], 0xFFBE3C); }
  if (!dated) add([`${HL_DAY[now.getDay()].slice(0, 3)} ${HL_MON[now.getMonth()]} ${now.getDate()}`], 0xB49C78);
  return out;
}
const hlKind = (w) => WW_KIND.indexOf(wgKind(w.code, w.temp, w.F, w.code > 48 ? 100 : 0));
function hlRead(it, w, look) {                    // the weather as it is now, the clothes for it, the day
  const d = new Date(), m = townMin(w), up = w.sunrise ?? 420, down = w.sunset > up ? w.sunset : 1140, day = m >= up && m < down;
  const s = { w, day, sun: day ? (m - up) / (down - up) : -1, kind: hlKind(w), temp: wwRound(w.temp), dow: HL_DAY[d.getDay()].slice(0, 3), date: d.getDate(), mon: HL_MON[d.getMonth()], sec: d.getSeconds() };
  s.sleep = look === 'buddy' && !day && (d.getHours() >= 22 || d.getHours() < 6);
  s.ink = s.sleep ? 0x5A6EB4 : hlInt(it.fg); s.outfit = -1; s.on = {};
  if (look !== 'buddy') return s;
  s.outfit = wgHolidays()[0]; s.party = s.outfit >= 0 && !s.sleep;
  if (s.sleep) return s;
  const v = wnDress({ ...w, day }, 0, 0, 'start').val, bow = WW_HATS[s.outfit] === 'FATHERS';
  s.on = { shades: v[C_SHADES] > 0, umb: v[C_UMB] > 0, hat: v[C_HAT] > 0, muffs: v[C_MUFFS] > 0, scarf: v[C_SCARF] > 0, band: v[C_BAND] > 0 };
  if (bow) { if (s.on.scarf) s.outfit = -1; } else if (s.outfit >= 0) s.on.hat = s.on.muffs = s.on.band = false;
  return s;
}
const hlMini = (s, x, y, n) => !s.day && s.kind <= K_PARTLY ? wxMiniNight(WW_KIND[s.kind], x, y, n) : wxMini(WW_KIND[s.kind], x, y, n);
const hlFont = (f, s, x, base, c) => { setF(f); tctx.textBaseline = 'alphabetic'; tctx.fillStyle = c; T(s, x, base); };
// ---------- The buddy runs the clock ----------
function hlGo(o, nx, mv) {                        // starts the change; more than the last digit: always the stamp
  o.nxt = nx; o.j = 0; o.ch = [0, 1, 2, 3].map(i => o.cur[i] !== nx[i]);
  o.mv = o.ch.slice(0, 3).some(Boolean) && (mv === HM_DROP || mv === HM_RUN) ? HM_STAMP : mv;
}
const hlDone = (o) => { o.cur = o.nxt; o.mv = HM_NONE; };
function hlShatter(o, k, snow) {
  for (let r = 0; r < HL_CAP; r += 2) for (let i = 0; i < 22; i += 2) if (hlLit(o.cur[k], i, r) || hlLit(o.cur[k], i + 1, r + 1))
    o.bits.push({ x: (HL_X[k] + i) * 8, y: (HL_TOP + r) * 8, vx: tr((i - 10) * 6 / 5) + tr(Math.random() * 9) - 4, vy: -tr(Math.random() * 14) - tr((HL_CAP - r) / 5), white: snow && r < 4 });
  for (let x = HL_X[k] - 1; x < HL_X[k] + 22; x++) o.snow[x] = 0;
}
function hlTopAt(o, x) {                          // the row weather lands on in column x
  for (let k = 0; k < 4; k++) if (!(o.mv && o.ch[k]) && x >= HL_X[k] && x < HL_X[k] + 22) for (let r = 0; r < HL_CAP; r++) if (hlLit(o.cur[k], x - HL_X[k], r)) return HL_TOP + r;
  return x >= 61 && x < 67 ? HL_TOP + 8 : H;
}
function hlWeather(o, s, bx, by) {
  const t = o.n * 0.04, wet = s.kind === K_RAIN || s.kind === K_STORM, top = [];
  if (!s.day && s.kind <= K_PARTLY) for (let i = 0; i < 22; i++) { const x = 4 + i * 29 % 121, y = 1 + i * 17 % 27, v = 50 + tr(sin8(o.n * 2 + i * 51) * 5 / 10); if (x > 66 || y > 27) wwPx(x, y, v << 16 | v << 8 | v); }
  if (!wwIsWet(s.kind)) return;
  for (let x = 0; x < W; x++) {
    top[x] = hlTopAt(o, x) - (o.snow[x] >> 5);
    if (s.on.umb && x >= bx - 3 && x < bx + 23) top[x] = Math.min(top[x], by - 6 + tr(Math.abs(x - bx - 10) / 3)); else if (x >= bx && x < bx + 20) top[x] = Math.min(top[x], by + 1);
  }
  if (wet) for (let two = 0; two < 2; two++) for (let x = two; x < W; x += 2) {
    const seed = (x * x * 7 + x * 31 + 5) % 23, y = tr((t * (44 + seed % 9 * 2) + seed * 7.7) % 78) - 4, words = x < 72 && y < 28;
    if (y < top[x]) { wwPx(x, y, words ? 0x142C5A : 0x82C8FF); wwPx(x, y - 1, words ? 0x0C1C3C : 0x2A64D2); if (!words) wwPx(x, y - 2, 0x183C82); }
    else if (y - top[x] < 4 && top[x] < H) { const q = tr((y - top[x]) / 2); wwPx(x - 1 - q, top[x] - 1 - q, 0xB4DCFF); wwPx(x + 1 + q, top[x] - 1 - q, 0xB4DCFF); }
  } else for (let x = 1; x < W; x += 3) for (let two = 0; two < 2; two++) {
    const seed = (x * x * 7 + x * 31 + two * 11) % 23, y = tr((t * (8 + seed % 5) + seed * 5.3 + two * 31) % 66), X = x + (tr(t * 1.4 + seed) & 1);
    if (X < W && y < top[X]) wwPx(X, y, X < 72 && y < 28 ? 0x28323C : two ? 0xA0B4E6 : 0xFFFFFF);
  }
}
function hlSnow(o, s) {                           // what has fallen lies on the digits and on the floor
  for (let x = 0; x < W; x++) {
    if (s.kind === K_SNOW && !o.mv && o.snow[x] < 96 + tr(sin8(x * 23) / 5)) o.snow[x] += +((o.n + x * 7) % 3 === 0);
    const d = o.snow[x] >> 5; if (!d || (o.mv && o.ch.some((c, k) => c && x >= HL_X[k] - 1 && x < HL_X[k] + 22))) continue;
    const top = hlTopAt(o, x);
    for (let k = 1; k <= d; k++) wwPx(x, top - k, k === d ? 0xFFFFFF : 0xC8D7FF);
  }
}
function hlBuddy(o, s, x, y, eyes, mouth, walk, air) {
  const b = { light: s.sleep ? s.awake ?? 0.6 : s.day ? 1 : 0.9 }, step = (o.n >> 2) & 1, by = y + (s.sleep ? 3 : 0) - (walk && o.n >> 1 & 1 ? 1 : 0), on = s.on, bow = WW_HATS[s.outfit] === 'FATHERS', P = (id) => wwPiece(b, id, x, by);
  wwLean = 0; wwWhole = true;
  for (wwPass = 0; wwPass < 2; wwPass++) {
    if (!s.sleep) for (let f = 0; f < 2; f++) for (let i = 0; i < 4; i++) {
      const fx = walk ? (f ? (step ? 13 : 10) : (step ? 3 : 6)) : (f ? 12 : 4), up = walk && (f === 0) === (step === 1);
      if (on.umb && wmOn()) { if (!i) wmBoot(b, x + fx, y + 17, up); continue; }   // rubber boots
      for (let r = 0; r < (up ? 2 : 3); r++) wwPut(x + fx + i, y + 18 + r, r === (up ? 1 : 2) ? bpColor(1, 0xBE5A00) : bpColor(0, 0xFF9614), true, b.light);
    }
    P('BODY');
    const bare = !on.hat && (s.outfit < 0 || bow);
    if (bare) P(s.sleep ? 'CAP' : 'TOP');
    P(on.scarf ? 'CHEEKS_COLD' : on.band ? 'CHEEKS_HOT' : 'CHEEKS');
    if (!on.shades || eyes === 'EYES_BLINK') P(eyes);
    P(mouth);
    if (on.scarf) { P('SCARF'); P(air || (walk && tr(o.n / 5) & 1) ? 'TAIL_UP' : 'TAIL'); }
    if (on.band) P('BAND');
    if (on.muffs) P('MUFFS');
    if (on.hat) P('HAT');
    if (s.outfit >= 0) P('HOL_' + WW_HATS[s.outfit]);
    if (on.shades) P(o.n % 70 < 7 ? 'SHADES_GLINT' : 'SHADES');
    if (on.umb) P('UMB');
    if (s.sleep) for (let i = 0; i < 3; i++) {
      const q = (o.n + i * 20) % 60, zx = x - 6 - tr(q * 3 / 10), zy = y + 5 - tr(q / 5), n = 4 + tr(q / 24);
      for (let r = 0; r < n; r++) for (let c = 0; c < n; c++) if (!r || r === n - 1 || c === n - 1 - r) wwPut(zx + c, zy + r, 0xB4C8FF, false, 1);
    }
  }
  wwWhole = false;
}
function hlFrameA(o, s) {
  const ink = s.ink, j = o.j, home = HL_X[3], gy = HL_TOP - 21, hour = o.ch[0] || o.ch[1], dy = [0, 0, 0, 0], nd = [99, 99, 99, 99], sin = Math.sin, PI = Math.PI;
  let eyes = 'EYES', mouth = s.kind <= K_SUN || s.kind === K_SNOW ? 'GRIN' : 'SMILE', air = false, walk = false, by = gy, runX = -1;
  if (o.shake) o.shake--;
  if (o.mv === HM_STAMP) {
    const hit = 19;
    if (j <= 8) { eyes = 'EYES_HAPPY'; if (j > 3) by -= 5 * sin(PI * (j - 3) / 5); }
    else if (j <= hit) { by -= 9 * sin(PI * (j - 8) / 11); air = true; eyes = 'EYES_UP'; mouth = 'GRIN'; }
    if (j === hit) { o.ch.forEach((c, k) => { if (c) hlShatter(o, k, o.snow[HL_X[k] + 4] > 31); }); o.shake = 5; }
    if (j >= hit) for (let i = 0; i < 4; i++) if (o.ch[i]) { dy[i] = 99; const from = hit + 13 + (hour ? i * 5 : 0); if (j > from) nd[i] = hlSpring((j - from) * 0.03); }
    if (j > hit) {
      const fall = Math.min(34, 0.55 * (j - hit) ** 2), back = nd[3] < 99;
      by = gy + (back ? Math.min(34, nd[3]) : fall); air = fall < 34; eyes = back ? 'EYES_HAPPY' : 'EYES_SHUT'; mouth = back ? 'GRIN' : 'OH';
    }
    if (j > hit + (hour ? 58 : 42)) hlDone(o);
  } else if (o.mv === HM_DROP) {                  // out of the way, the new digit falls on the old one
    if (j < 22) { o.bx = Math.max(HL_X[2], o.bx - 1.3); walk = o.bx > HL_X[2]; }
    else if (j < 47) { eyes = j < 40 ? 'EYES_UP' : 'EYES_HAPPY'; mouth = j < 40 ? 'OH' : 'GRIN'; }
    else { o.bx = Math.min(home, o.bx + 1.3); walk = o.bx < home; eyes = 'EYES_RIGHT'; }
    const f = j - 24, q = Math.min(0, -64 + 0.62 * f * f);
    if (f > 0) {
      nd[3] = tr(q); dy[3] = Math.max(0, tr(q) + 34);
      if (dy[3] > 0 && !o.shake && q < 0) { o.shake = 6; for (let i = 0; i < 14; i++) o.bits.push({ x: (home + tr(Math.random() * 22)) * 8, y: HL_TOP * 8, vx: tr(Math.random() * 41) - 20, vy: -tr(Math.random() * 20) - 6 }); for (let x = home - 2; x < W; x++) o.snow[x] = 0; }
      if (q >= 0) dy[3] = 99;
    }
    if (f >= 10 && f < 17) by -= 5 * sin(PI * (f - 10) / 7);
    if (o.bx >= home && j > 50) hlDone(o);
  } else if (o.mv === HM_RUN) {                   // runs on the spot, the next digit comes in under its feet
    walk = j < 40; eyes = 'EYES_RIGHT'; runX = wwRound(32 * wwSmooth(j / 38)); if (j > 40) { eyes = 'EYES_HAPPY'; mouth = 'GRIN'; }
    for (let x = home - 2; x < W; x++) o.snow[x] = 0;
    if (j > 55) { hlDone(o); runX = -1; }
  } else if (o.mv === HM_QUIET) { if (j > 34) hlDone(o); }
  else {
    const q = o.n % 150, look = q > 120 && q < 138;
    if (q % 70 < 4) eyes = 'EYES_BLINK'; else if (q > 90 && q < 112) { eyes = 'EYES_RIGHT'; if (s.kind > K_SUN && s.kind < K_RAIN) mouth = 'WHISTLE'; } else if (look && s.kind === K_SNOW) eyes = 'EYES_UP';
    if (s.kind === K_SNOW && look) mouth = 'PANT';
    if (s.party) { eyes = 'EYES_HAPPY'; mouth = 'GRIN'; by -= 4 * Math.abs(sin(o.n * 0.16)); }
  }
  if (s.sleep) { eyes = 'EYES_BLINK'; mouth = o.n % 50 < 25 ? 'SMILE' : 'OH'; walk = false; }
  if (!o.mv) o.bx = home;
  const bx = wwRound(o.bx), sh = o.shake & 1;
  hlWeather(o, s, bx, wwRound(by));
  for (let i = 0; i < 4; i++) {
    const a = o.cur[i], b = o.nxt[i], x = HL_X[i];
    if (!o.mv || !o.ch[i]) hlDigit(a, x, HL_TOP + sh, ink);
    else if (runX >= 0) { const l = x - 2, r = i === 3 ? W : x + 24; hlDigit(a, x - runX, HL_TOP, ink, l, r); hlDigit(b, x + 32 - runX, HL_TOP, ink, l, r); }
    else if (o.mv === HM_QUIET) { hlDigit(a, x, HL_TOP, mixC(ink, 0, wwClamp(j / 16))); if (j > 16) hlDigit(b, x, HL_TOP, mixC(0, ink, wwClamp((j - 16) / 16))); }
    else { if (dy[i] < 99) hlDigit(a, x, HL_TOP + dy[i], ink); if (nd[i] < 99) hlDigit(b, x, HL_TOP + nd[i], ink); }
  }
  for (let k = 0; k < 2; k++) for (let y = 0; y < 6; y++) for (let x = 0; x < 6; x++) if ((x && x < 5) || (y && y < 5)) wwPx(61 + x, HL_TOP + 8 + k * 13 + y + sh, ink);
  hlSnow(o, s);
  o.bits = o.bits.filter(b => {
    b.x += b.vx; b.y += b.vy; b.vy = Math.min(120, b.vy + 5);
    if (b.y >= (H - 2) * 8 && b.vy > 30 && Math.random() > 0.33) { b.y = (H - 2) * 8; b.vy = -tr(b.vy / 4); }
    if (b.y >= H * 8 || o.j >= 50 + (hour ? 16 : 0)) return false;
    const c = b.white ? 0xFFFFFF : o.j > 34 ? mixC(ink, 0, wwClamp((o.j - 34) / 14)) : ink;
    for (let k = 0; k < 4; k++) wwPx((b.x >> 3) + (k & 1), (b.y >> 3) + (k >> 1), c);
    return true;
  });
  if (s.party) for (let i = 0; i < 34; i++) {
    const q = o.n + i * 23, x = i * 37 % W + ((tr(q / 6) + i) & 1), y = tr(q * (5 + i % 3) / 8) % 74 - 6, c = WW_PARTY[Math.max(0, s.outfit)][i % 3];
    if (x > 70 || y > 28) { wwPx(x, y, c); if ((tr(q / 4) + i) & 1) wwPx(x + 1, y, c); else wwPx(x, y + 1, c); }
  }
  hlBuddy(o, s, bx, wwRound(by), eyes, mouth, walk, air);
  wwShow();
  const c = hexC(s.sleep ? 0x46558C : 0xB49C78);
  if (o.cur[0] === ' ' && o.nxt[0] === ' ') { wgSmall(s.dow, 15, 41, c); setF(9); const d = String(s.date); hlFont(9, d, 15 - tr(M(d) / 2), 61, c); }   // one-digit hours: the date in the free corner
  hlMini(s, 9, 8, o.n);
  hlFont(10, s.temp + '\x7f', 23, 17, s.sleep ? '#6e82be' : tempColor(s.temp, s.w.F));
  hlLine(o.line[0], 1, 20, hexC(s.sleep ? mixC(0x3C4678, o.line[1], 0.35) : o.line[1]));
}
// ---------- The sky shows through the digits ----------
const HB_CLOUD = [[0, 17, 13], [34, 28, 10], [62, 15, 12], [92, 25, 14], [124, 17, 10], [150, 32, 12]];   // middle, bottom, how big
function hbSky(o, s) {                            // the whole sky: a color for every LED
  const t = o.n * 0.04, wet = s.kind === K_RAIN || s.kind === K_STORM, low = s.sun >= 0 && (s.sun < 0.12 || s.sun > 0.88), sky = [], put = (x, y, c) => { if (x >= 0 && x < W && y >= 0 && y < LIVE.cap) sky[y * W + x] = c; };
  const [a, b] = s.sun < 0 ? [0x1E2D9B, 0x5A5AE6] : wet ? [0x32508C, 0x5A8CC8] : s.kind === K_SNOW ? [0x46649B, 0x82AAE1] : s.kind === K_CLOUD || s.kind === K_FOG ? [0x3C64B4, 0x82B4F0] : [0x0064FF, 0x50D2FF];
  for (let y = 0; y < LIVE.cap; y++) {
    const v = y / (LIVE.cap - 1), c = low && s.kind <= K_PARTLY ? v > 0.45 ? mixC(0xFF3C64, 0xFF8C1E, (v - 0.45) / 0.55) : mixC(0x7828C8, 0xFF3C64, v / 0.45) : mixC(a, b, v);
    for (let x = 0; x < W; x++) put(x, y, !s.day && (x * 73 + y * 151) % 97 === 5 ? mixC(c, 0xFFFFFF, 0.4 + 0.6 * sin8(o.n * 3 + x * 9) / 255) : c);
  }
  const at = [s.sun < 0 ? 100 : 8 + s.sun * 112, s.sun < 0 ? 13 : 40 - 32 * Math.sin(Math.PI * wwClamp(s.sun)), 9.5];
  if (s.kind <= K_PARTLY) { if (s.sun < 0) hbMoon(put); else skSun(...at, t + 40, 1, put, LIVE.cap); }
  if (s.kind >= K_PARTLY && s.kind !== K_FOG) for (let i = +(s.kind === K_PARTLY); i < 6; i += s.kind === K_PARTLY ? 2 : 1) {
    const [cx, base, r] = HB_CLOUD[i];
    skCloud((cx + t * 5) % 176 - 24, base, i & 3, r / 13, i, t, !s.day ? 'night' : wet ? 'skyrain' : 'sky', 0, W - 1, s.day && s.kind === K_PARTLY && at, put, LIVE.cap);
  }
  return sky;
}
let hbMoonPix = null;
function hbMoon(put) {                            // the full moon of the weather screens
  const r = WXI.spr.MOON4; if (!r || !WXI.img.complete) return;
  if (!hbMoonPix) { const c = document.createElement('canvas'); c.width = r[2]; c.height = r[3]; const g = c.getContext('2d'); g.drawImage(WXI.img, r[0], r[1], r[2], r[3], 0, 0, r[2], r[3]); hbMoonPix = g.getImageData(0, 0, r[2], r[3]).data; }
  for (let i = 0; i < r[2] * r[3]; i++) if (hbMoonPix[i * 4 + 3]) put(100 + r[4] + i % r[2], 13 + r[5] + tr(i / r[2]), hbMoonPix[i * 4] << 16 | hbMoonPix[i * 4 + 1] << 8 | hbMoonPix[i * 4 + 2]);
}
function hbAt(o, s, sky, x, y) {                  // LED x, y of a digit: rain and snow over the sky there
  const t = o.n * 0.04; let c = sky[y * W + x];
  if ((s.kind === K_RAIN || s.kind === K_STORM) && x % 2) { const seed = (x * x * 7 + x * 31 + 5) % 23, d = tr((t * (50 + seed) + seed * 7.7) % 60); if (y <= d && y > d - 6) c = mixC(c, 0xE6F5FF, 0.35 + 0.65 * (1 - (d - y) / 6)); }
  if (s.kind === K_SNOW) {
    const X = x + (tr(t * 1.4) & 1);
    if (X % 4 < 2) for (let k = 0; k < 2; k++) { const seed = (tr(X / 4) * 37 + k * 11) % 23, f = tr((t * (9 + seed % 5) + seed * 5.3 + k * 27) % 54); if (y === f || y === f + 1) c = 0xFFFFFF; }
    if (y > LIVE.cap - 1 - tr(o.snow[0] / 8) - tr(sin8(x * 5) / 90)) c = 0xFFFFFF;   // it lies at the bottom
  }
  return c;
}
function hlRoll(o, s, k, F, cell, x0, y0, color) {   // the old digit goes up, the next one follows
  const ch = o.mv && o.ch[k], a = o.cur[k], b = o.nxt[k], e = ch ? wwRound((F.cap + 4) * wwSmooth(o.j / 26)) : 0;
  for (let y = 0; y < F.cap; y++) for (let x = 0; x < cell; x++)
    if ((a >= '0' && hlCell(F, a, x, y + e)) || (ch && b >= '0' && hlCell(F, b, x, y - F.cap - 4 + e))) wwPx(x0 + x, y0 + y, color(wwClamp(x0 + x, 0, W - 1), y));
}
function hlFrameB(o, s) {
  if (s.kind === K_SNOW && o.n % 4 === 0 && o.snow[0] < 110) o.snow[0]++;
  const off = o.cur[0] === ' ' ? -14 : 0, all = hbSky(o, s), sky = (x, y) => hbAt(o, s, all, x, y);
  [0, 29, 70, 99].forEach((x, k) => hlRoll(o, s, k, LIVE, 28, x + off, 0, sky));
  for (let k = 0; k < 2; k++) for (let y = 13 + k * 18; y < 20 + k * 18; y++) for (let x = 61 + off; x < 67 + off; x++) wwPx(x, y, sky(x, y));
  if (o.mv && o.j > 27) hlDone(o);
  wwShow();
  const t = s.temp + '\x7f'; hlFont(9, t, 1, 64, tempColor(s.temp, s.w.F));
  hlLine(o.line[0], Math.max(1 + M(t) + 3, W - 1 - hlLineW(o.line[0])), 55, hexC(o.line[1]));
}
// ---------- Clean ----------
const wwLit = (x, y) => { const o = (y * W + x) * 4; return wwBuf[o] | wwBuf[o + 1] | wwBuf[o + 2]; };
function hlFrameC(o, s) {
  const off = o.cur[0] === ' ' ? -11 : 0, top = 2, lit = nowLook(), low = digitLow(s.ink), side = digitSide(s.ink);
  const ink = (x, y) => lit ? digitFront(s.ink, low, y / (SLIM.cap - 1)) : s.ink;   // lit from above
  [0, 22, 52, 74].forEach((x, k) => hlRoll(o, s, k, SLIM, 19, x + off, top, ink));
  for (let k = 0; k < 2; k++) for (let y = 0; y < 5; y++) for (let x = 0; x < 5; x++) wwPx(44 + off + x, top + 9 + k * 13 + y, ink(0, 9 + k * 13 + y));
  if (lit) for (let y = 42; y > 0; y--) for (let x = W - 1; x > 0; x--) if (!wwLit(x, y) && wwLit(x - 1, y - 1)) wwPx(x, y, side);   // and a side one LED deep
  if (o.mv && o.j > 27) hlDone(o);
  const full = tr((s.sec + 1) * W / 60), acc = hlInt(TH().acc);   // fills up with the seconds
  for (let x = 0; x < W; x++) wwPx(x, 44, x < full ? acc : 0x282C38);
  wwShow();
  hlMini(s, 111, 11, o.n);
  setF(9); const t = s.temp + '\x7f', w = M(t); hlFont(9, t, Math.min(113 - tr(w / 2), W - w), top + SLIM.cap - 1, tempColor(s.temp, s.w.F));
  const x = W - 1 - hlLineW(o.line[0]); let d = `${s.dow} ${s.mon} ${s.date}`;
  if (hlLineW(d) > x - 6) d = `${s.dow} ${s.date}`;
  hlLine(d, 0, 53, TH().dim); hlLine(o.line[0], x, 53, hexC(o.line[1]));
}
// ---------- The clock item ----------
function hlLookNow(it, t) {                       // which one this item shows at this time of its preview
  const off = !!card.nobuddy;
  if (it.look !== 'mix') return it.look === 'buddy' && off ? 'clean' : it.look;
  return tr(Math.max(0, t) / HL_MS) & 1 ? 'sky' : off ? 'clean' : 'buddy';
}
const hlShown = (it) => !!it.look && card.looks !== false;   // (false: a wall or one P5, which keep the plain clock)
function drawBigClock(it, t) {
  const w = items.find(i => i.kind === 'weather' && i.wx)?.wx || SAMPLE_WX, look = hlLookNow(it, t), turn = it.look === 'mix' ? tr(Math.max(0, t) / HL_MS) : 0;
  const into = t - turn * HL_MS, late = into < 3000 ? 60000 : 0, d = new Date(Date.now() + 1000 - late), h = d.getHours();
  const time = (it.h24 ? String(h).padStart(2, '0') : String(h % 12 || 12).padStart(2)) + String(d.getMinutes()).padStart(2, '0');
  let o = it.hl; const key = look + turn + it.h24;
  if (!o || o.key !== key) o = it.hl = { key, cur: time, nxt: time, mv: HM_NONE, ch: [], j: 0, n: 0, bx: HL_X[3], shake: 0, bits: [], next: turn >> 1, snow: Array.from({ length: W }, (_, x) => hlKind(w) === K_SNOW ? 60 + tr(sin8(x * 23) / 8) : 0) };
  const s = hlRead(it, w, look), dated = look === 'clean' || (look === 'buddy' && time[0] === ' ');
  const say = hlLines(w, look === 'buddy' ? 71 : look === 'sky' ? 92 : 120 - hlLineW('WED 24'), dated);
  o.line = say[tr(Math.max(0, into) / 5000) % (say.length || 1)] || ['', 0];
  if (it.rainbow) { const [r, g, b] = hsvRGB(tr(t / 8)); s.ink = r << 16 | g << 8 | b; }
  o.n++; if (o.mv) o.j++; else if (time !== o.cur) hlGo(o, time, s.sleep ? HM_QUIET : HM_STAMP + o.next++ % 3);
  wwClear();
  (look === 'buddy' ? hlFrameA : look === 'sky' ? hlFrameB : hlFrameC)(o, s);
}
