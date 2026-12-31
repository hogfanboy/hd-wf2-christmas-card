// The weather buddy walks the 12 hours: the preview of the card's wxwalk.ino, step for step (see the notes there).
// Only in the website copy of the app (tools/build-web.mjs WEBSITE_ONLY). Pictures: web/budwalk.js (tools/make-buddy.py).
// What it walks through is wwF: the 13 hours, the same with the air of each (wwF.air, 9-air.js), the next 2 hours by
// quarters (wwF.soon, 9-rain.js), or a day or night from end to end (soon and sun, 9-sun.js). 9-wind.js only draws the buddy.
// Everything is drawn into one 128x64 buffer first (wwBuf), the numbers go on top with the app's own letters.
const WW_TOP = 12, WW_FLOOR = 54, WW_NIGHT = 16, WW_STEP = 0.72, WW_HSTEP = 0.5, WW_QSTEP = 1.24, WW_QX = 22.25;   // LEDs per step: the next 2 hours, the 12 hours, air and sun
const WW_KIND = ['sun', 'partly', 'cloud', 'fog', 'rain', 'snow', 'storm'], [K_SUN, K_PARTLY, K_CLOUD, K_FOG, K_RAIN, K_SNOW, K_STORM] = WW_KIND.keys();
const WC = ['shades', 'umb', 'hat', 'muffs', 'band', 'scarf', 'lamp', 'hol', 'mask', 'cap', 'phones'], [C_SHADES, C_UMB, C_HAT, C_MUFFS, C_BAND, C_SCARF, C_LAMP, C_HOL, C_MASK, C_CAP, C_PHONES] = WC.keys();
const wwRound = (v) => Math.sign(v) * Math.round(Math.abs(v)), wwClamp = (v, a = 0, b = 1) => Math.max(a, Math.min(b, v));
const wwSmooth = (v) => { v = wwClamp(v); return v * v * (3 - 2 * v); };
let wwF = null;                                   // { soon, n, t, pop, day, kind, bar, lvl: one each per hour or quarter }
const wwIsWet = (k) => k === K_RAIN || k === K_SNOW || k === K_STORM, wwLast = () => wwF.n - 1;
const wwX = (h) => { if (wwF.soon) return (h + 0.5) * W / wwF.n; const k = wwClamp(tr(h / 3), 0, 3); return wgX(k) + (wgX(k + 1) - wgX(k)) * (h / 3 - k); };
const wwEdge = (h) => h <= 0 ? 0 : h >= wwF.n ? W : wwF.soon ? tr(h * W / wwF.n) : wwRound((wwX(h - 1) + wwX(Math.min(h, 12))) / 2);
const wwLight = (sky) => sky >= WW_NIGHT ? 0.86 : [1, 0.97, 0.9, 0.86, 0.88, 0.94, 0.82][sky];
const wwBank = (k) => k >= K_CLOUD && k <= K_STORM;
const wwKindOf = (w, h) => WW_KIND.indexOf(wgKind(w.hr[h][1], w.hr[h][0], w.F, w.hr[h][2]));
function wwHours(w) {                             // the 12 hours from the forecast
  const hr = w.hr.slice(0, 13);
  return { soon: false, n: 13, t: hr.map(x => x[0]), pop: hr.map(x => x[2] || 0), day: hr.map(x => x[3]), kind: hr.map((_, h) => wwKindOf(w, h)), bar: hr.map(x => wwRound(tr(x[2] || 0) * 0.13)), lvl: hr.map(() => 0) };
}
function wwDress(w, h, was, s) {                       // which pieces hour h needs
  const t = wwF.t[h], day = wwF.day[h], k = wwF.kind[h], F = w.F;
  const cold = t <= (F ? 40 : 4) + (was?.[C_SCARF] ? (F ? 3 : 2) : 0), hot = t >= (F ? 85 : 29) - (was?.[C_BAND] ? (F ? 3 : 2) : 0);
  const wet = k === K_RAIN || k === K_STORM, r = [0, +wet, +(k === K_SNOW), +(cold && k !== K_SNOW), +(hot && !cold && !wet && k !== K_SNOW), +cold, +(!day && !wet), +(s.hol[h] >= 0), +(!!wwF.air && wwF.lvl[h] > 2), 0, 0];
  if (r[C_HOL]) r[C_HAT] = r[C_BAND] = 0;          // the day's hat instead
  if (!wwF.soon && !wwF.air) wmDress(s, h, r);    // nightcap, headphones (9-playmore.js)
  if (day && (k === K_SUN || k === K_PARTLY)) r[C_SHADES] = k === K_SUN ? 2 : r[C_HOL] ? 0 : r[C_MUFFS] || r[C_BAND] ? 2 : 1;
  return r;
}
function wwBest(w) {                              // the nicest hour to be outside, -1 = none
  let best = -1, top = -1;
  for (let h = 0; h < 13; h++) {
    const t0 = wwF.t[h], pop = wwF.pop[h], day = wwF.day[h], k = wwF.kind[h];
    if (!day || pop >= 30 || k > K_FOG) continue;
    const t = w.F ? t0 : t0 * 1.8 + 32, s = 3 - k - (pop || 0) / 40 - Math.abs(t - wwClamp(t, 55, 75)) / 12 + t / 500;
    if (best < 0 || s > top) { best = h; top = s; }
  }
  return best;
}
const WW_HATS = ['XMAS', 'BDAY', 'NEWYEAR', 'FLAG', 'HALLOWEEN', 'HEART', 'STPAT', 'EASTER', 'THANKS', 'FATHERS'];   // = wgHolidays' pictures
function wwPlan(s) {                              // which hours have something to do: sets of hours
  const w = s.w, dayH = (h) => !!wwF.day[h];
  s.whistle = new Set(); s.kick = new Set(); s.wave = new Set(); s.sleep = new Set(); s.nap = 0;
  if (wwF.sun) { zsPlan(s); return; }
  if (wwF.soon) { wsPlan(s); return; }
  const calm = (i) => { if (i > 12 || !dayH(i)) return false; const q = wwF.kind[i]; return q >= K_PARTLY && q <= K_FOG; };
  for (let h = 0; h < 13; h++) {
    const clock = (w.hr0 + h) % 24;
    if (!dayH(h) && wwF.kind[h] !== K_STORM && (clock >= 21 || clock < 6)) s.sleep.add(h);
    if (h && calm(h - 1)) continue;
    let n = 0; while (calm(h + n)) n++;
    const a = n < 4 ? n : tr((n + 2) / 3);
    if (n < 2) continue;
    for (let i = 0; i < n; i++) (i < a ? s.whistle : s.kick).add(h + i);
    if (n >= 4) s.wave.add(h + a);
  }
  if (wwF.air) xaPlan(s); else wpPlan(s);
}
const wwQuick = () => !!(wwF.soon || wwF.air), wwPace = () => wwF.sun || wwF.air ? WW_QSTEP : WW_HSTEP;   // rain on the way (7 s), air and sun (4 s): there from the first picture, at WW_QX
function wwStart(w, dog, f = wwHours(w)) {
  dog = dog && !noBud();
  wwF = f;
  const s = { w, f, dogOn: !!dog, hop: 0, hx: 0, dripped: false, caught: false, rainbow: false, phase: 'enter', i: 1, j: 0, n: 0, len: 0, off: false, on: false, met: false, lead: false, trot: false, best: dog ? wwBest(w) : -1, side: 1, face: 1,
    kind: [], snowy: [], x: -16, h: 0, age: 0, dog: 0, zap: 0, bolt: 0, kicked: 0, ball: null, cj: 0, wv: 0, cough: 0, sniff: 0, fly: 0, toy: [], toyOn: 0, toyV: 0, star: 0, starJ: 0, jump: new Set() };
  const pics = wgHolidays();
  s.hol = f.t.map((_, h) => pics[f.soon ? 0 : tr((w.hr0 + h) / 24)]); s.hat = Math.max(0, s.hol[0]);
  wwPlan(s);
  const h0 = +!!wwF.air;                          // air starts under hour 1
  let a = wwDress(w, h0, null, s), changes = 0;
  s.to = a.slice(); s.from = a.map(() => 0); s.val = a.slice();
  for (let h = h0 + 1; h < f.n; h++) { const b = wwDress(w, h, a, s); if (b.some((v, i) => v !== a[i])) changes++; a = b; }
  s.pace = Math.min(0.95, 6.5 / Math.max(1, changes));
  for (let h = 0; h < f.n; h++) {
    const k = f.kind[h];
    s.kind[h] = k + (!f.day[h] && k <= K_PARTLY ? WW_NIGHT : 0);
    s.snowy[h] = s.kind[h] === K_SNOW || !!(h && s.snowy[h - 1] && f.t[h] <= (w.F ? 34 : 1));
  }
  s.sky = s.kind[0]; s.light = wwLight(s.sky);
  if (wwQuick()) { s.phase = 'walk'; s.x = WW_QX; s.h = wwF.soon ? WW_QX * f.n / W - 0.5 : (WW_QX - 11) * 12 / 106; s.i = h0 + 1; }
  if (s.best >= 0) { s.dog = wwX(s.best); if (s.dog > 100) s.side = -1; }
  return s;
}
const wwHour = (s) => wwF.soon ? wwClamp(wwRound(s.h), 0, wwLast()) : Math.min(12, tr(s.h));
function wwBall(s) {                              // the leaf or snowball it kicks along
  const h = wwHour(s), walk = s.phase === 'walk' || s.phase === 'leave', play = s.kick.has(h) && s.phase !== 'leave' && (s.best < 0 || s.h > s.best + 1);
  if (s.kicked) s.kicked--;
  if (!s.ball) {
    if (play && s.phase === 'walk' && s.x <= W - 40 && s.kick.has(Math.min(wwLast(), h + 2))) s.ball = { snow: s.snowy[h], x: s.x + 25, y: s.snowy[h] ? 0 : 25, vx: 0, vy: 0, turn: 0 };
    return;
  }
  const b = s.ball;
  if (b.y > 0 || b.vy > 0) {
    if (b.vx === 0) { b.y -= 1.4; b.x += 0.6 * Math.sin(s.n * 0.35); } else { b.y += b.vy; b.vy -= 0.16; b.x += b.vx; }
    if (s.n % 3 === 0) b.turn++;
    if (b.y <= 0) { b.y = 0; b.vy = 0; if (b.vx < 3) b.vx = 0; }
  } else if (walk && b.x - s.x < 13) { b.vx = play ? 1.6 : 4; b.vy = play ? 1.3 : 1.5; b.y = 0.1; s.kicked = 6; }
  if (b.x > W + 4) s.ball = null;
}
const wwAsleep = (s) => s.sleep.has(Math.min(12, tr(s.h + 0.5)));                // sleepwalks through bedtime, without stopping
const wwRainWalk = () => wwF.soon && !wwF.sun;    // the next 2 hours
const wwParty = (s) => s.phase === (wwRainWalk() ? 'end' : 'leave') && s.val[C_HOL] > 0.9;   // confetti time
const wwGo = (s, p) => { s.phase = p; s.j = 0; };
function wwInto(s) {                              // into the next hour: its sky, and its clothes if they differ
  if (s.kind[s.i] !== s.sky) { s.sky = s.kind[s.i]; s.age = 0; if (s.sky === K_STORM) s.zap = -1; }
  if (s.hol[s.i] >= 0) s.hat = s.hol[s.i];
  const o = wwDress(s.w, s.i++, s.to, s);
  if (o.every((v, k) => v === s.to[k])) return;
  s.from = s.to; s.to = o; s.cj = 0;
  s.off = o.some((v, k) => v < s.from[k]); s.on = o.some((v, k) => v > s.from[k]); s.len = s.off && s.on ? 25 : 18;
  if (wwF.sun) return;                            // (has all the time)
  if (wwF.soon) { s.len = Math.max(6, tr(s.pace * s.len)); return; }
  let h = s.i; while (h < 13 && wwDress(s.w, h, o, s).every((v, k) => v === o[k])) h++;   // done before the next change
  if (h < 13) s.len = Math.min(s.len, tr(tr((h - s.i + 1) * 106 / 12) / wwPace() - 1));
}
function wwChange(s) {                            // one step of dressing: first off, then on
  if (!s.len) return;
  const q = ++s.cj / s.len;
  WC.forEach((_, k) => {
    const a = s.from[k], b = s.to[k];
    if (b < a) s.val[k] = a + (b - a) * wwSmooth((q - 0.12) / (s.on ? 0.4 : 0.75));
    if (b > a) s.val[k] = a + (b - a) * wwSmooth((q - (s.off ? 0.5 : 0.15)) / (s.off ? 0.42 : 0.65));
  });
  if (s.cj >= s.len) { s.val = s.to.slice(); s.len = 0; if (s.sky === K_STORM) s.zap = -1; }
}
function wwNext(s) {                              // one step of 40 ms
  const go = (p) => wwGo(s, p);
  wwF = s.f;
  s.n++; s.age += 0.04; s.j++;
  if (s.hop) s.hop--;
  if (++s.zap >= 37) { s.zap = 0; s.bolt++; }
  if (s.wv && ++s.wv >= 34) s.wv = 0;
  wwChange(s);
  if (s.phase === 'enter') { s.x += WW_HSTEP; if (s.x > 10.9) { s.x = 11; go('walk'); } }
  else if (s.phase === 'walk' && wwF.sun) zsWalk(s);
  else if (wwF.soon && s.phase !== 'leave') wsWalk(s);
  else if (s.phase === 'walk') {
    s.h = Math.min(12, s.h + wwPace() * 12 / 106); s.x = wwX(s.h);
    if (s.best >= 0 && !s.met && s.h >= Math.min(12, s.best + 0.1)) { s.met = true; if (!wwAsleep(s)) go('play'); }
    else {
      if (s.wave.delete(tr(s.h))) s.wv = 1;
      const soon = s.i < 13 && !s.len && wwIsWet(s.kind[s.i]) && !wwIsWet(s.sky);   // the umbrella opens before the rain
      if (s.i < 13 && s.h >= s.i - (soon ? 1.3 : 0.5)) wwInto(s);
      if (s.h >= 12) go('leave');
    }
  } else if (s.phase === 'play') { if (s.j >= 47) go('walk'); }
  else if (s.phase === 'leave') { s.x += wwPace(); if (s.x >= 146) go('done'); }
  s.nap = wwAsleep(s) ? s.nap + 1 : 0;
  if (wwF.air) xaNext(s);
  wpNext(s);
  wwBall(s);
  if (s.best >= 0) {                              // the dog follows
    s.lead = (Math.abs(s.dog - s.x) < 21.5 || s.lead) && s.h <= s.best + 0.45 && s.phase !== 'leave' && s.phase !== 'done';
    const to = s.lead ? wwClamp(s.x + 21 * s.side, 9, 118) : wwX(s.best), nx = s.dog + wwClamp(to - s.dog, -2.4, 2.4);
    s.trot = Math.abs(nx - s.dog) > 0.05;
    s.face = s.lead ? s.side : nx < s.dog - 0.05 || (!s.trot && s.x < nx) ? -1 : 1;
    s.dog = nx;
  }
  s.light += (wwLight(s.sky) - s.light) * 0.12;
}
function wwMs(it, w) {                            // whole walks, at least the item's seconds (kept until the forecast changes)
  const key = JSON.stringify([w.hr.slice(0, 13), w.F, !!it.dog && !noBud(), it.secs, w.hr0, wgHolidays()]);
  if (it.wwKey !== key) {
    const s = wwStart(w, it.dog); let n = 0;
    while (s.phase !== 'done' && n < 2000) { wwNext(s); n++; }
    it.wwSteps = n; it.wwKey = key; it.wwLen = Math.ceil((it.secs || 10) * 1000 / (n * 40)) * n * 40; it.ww = null;
  }
  return it.wwLen;
}
// The same for the screens with their own hours (9-air.js, 9-sun.js): slots(w) = what it walks through; kept in it.own[name].
const wwWalks = (secs, one) => Math.max(1, tr(((secs || 0) * 1000 + one / 2 - 1) / one));   // whole walks, as many as come closest, the shorter one if in doubt
function wwOwnMs(it, w, name, slots) {
  const f = slots(w), key = JSON.stringify([f, w.F, it.secs, wgHolidays()]), own = it.own ??= {};
  if (own[name]?.key !== key) {
    const s = wwStart(w, false, f); let n = 0;
    while (s.phase !== 'done' && n < 2000) { wwNext(s); n++; }
    own[name] = { key, len: wwWalks(it.secs, n * 40) * n * 40, s: null, done: 0 };
  }
  return own[name].len;
}
function wwOwnPlay(it, w, name, slots, ms) {      // plays up to this time of the screen; returns the state to draw
  wwOwnMs(it, w, name, slots);
  const o = it.own[name], k = tr(ms / 40);
  if (!o.s || k < o.done) { o.s = wwStart(w, false, slots(w)); o.done = 0; }
  for (; o.done < k; o.done++) { wwNext(o.s); if (o.s.phase === 'done') o.s = wwStart(w, false, slots(w)); }
  wwF = o.s.f;
  return o.s;
}
// ---------- Drawing ----------
const wwImg = new ImageData(W, H), wwBuf = wwImg.data, wwTopRow = new Uint8Array(W), wwCan = document.createElement('canvas');
wwCan.width = W; wwCan.height = H;
let wwPass = 0;
const wwPx = (x, y, c, a = 1) => {
  if (a <= 0.02 || x < 0 || x >= W || y < 0 || y >= H) return;
  const o = (y * W + x) * 4;
  for (let j = 0; j < 3; j++) { const v = c >> (16 - 8 * j) & 255; wwBuf[o + j] = a === 1 ? v : tr(wwBuf[o + j] * (1 - a) + v * a); }
};
let wwLean = 0, wwBlown = 0;                      // the wind screen (9-wind.js): LEDs its head is ahead of its feet; the scarf's end flies
const noBud = () => !!card.nobuddy;                // the buddy is turned off on this card (9-buddy.js): the same screens with nobody in them
let wwWhole = false;                              // the buddy may be anywhere on the panel (the big clock, 9-clock.js)
const wwFree = (x, y) => x >= 0 && x < W && (wwWhole ? y >= 0 && y < H : y >= (wwF.sun ? 20 : WW_TOP) && y < WW_FLOOR);
const wwDot = (x, y, c) => { if (wwFree(x, y)) wwPx(x, y, c); };
function wwPut(x, y, c, buddy, light) {           // pass 0: a black edge around everything, pass 1: the colors
  if (noBud()) return;
  if (buddy && wwLean) x += tr((WW_FLOOR - y) * wwLean / 16);
  if (!wwFree(x, y)) return;
  if (wwPass) { wwPx(x, y, mixC(0, c, light)); return; }
  for (let j = -1; j <= 1; j++) for (let i = -1; i <= 1; i++) wwDot(x + i, y + j, 0);
  if (buddy && y < wwTopRow[x]) wwTopRow[x] = y;
}
const wwArt = {};                                 // unpacked pieces: { w, h, ax, ay, c: a color or -1 per LED }
function wwPieceArt(id) {
  return bpArt?.spr[id] || (wwArt[id] ??= (([w, h, ax, ay, b]) => ({ w, h, ax, ay, c: [...atob(b)].map(ch => { const k = ch.charCodeAt(0); return k ? parseInt(BUDW.pal.substr(k * 6 - 6, 6), 16) : -1; }) }))(BUDW.spr[id]));   // (bpArt: another buddy, 9-buddy.js)
}
function wwPiece(s, id, x, y, cols = 99) {
  const a = wwPieceArt(id);
  for (let r = 0; r < a.h; r++) for (let c = 0; c < a.w && c < cols; c++) { const v = a.c[r * a.w + c]; if (v >= 0) wwPut(x - a.ax + c, y - a.ay + r, v, true, s.light); }
}
function wwToss(s, id, on, x, y) {                // on its way: over the shoulder and down behind the buddy
  if (on < 0.03) return;
  const q = 1 - on;
  wwPiece(s, id, x - wwRound(24 * q), y + wwRound(18 * q * q - 11 * Math.sin(Math.PI * Math.min(1, q * 1.15))));
}
const wwWhistles = (s) => !s.dripped && !s.sniff && !(wwF.air && wwF.lvl[wwHour(s)]) && s.phase === 'walk' && !s.len && !s.wv && !s.toyOn && s.whistle.has(wwHour(s)) && s.val[C_BAND] < 0.5;
const wwBoots = (s) => wmOn() && s.val[C_UMB] > 0.5;
const wwAir = (s) => s.sky === K_STORM && !s.len && s.zap >= 1 && s.zap <= 12;   // jumping at the lightning
function wwBuddyDraw(s, x, y) {
  const v = s.val, k = s.sky & 15, air = wwAir(s) || s.hop > 10, ride = wpRides(s) && s.toyV > 0.5, walk = !air && !ride && !['start', 'play'].includes(s.phase), cold = v[C_SCARF] > 0.5, hot = v[C_BAND] > 0.5;
  wpRide(s, x, WW_FLOOR - 21 - wpLift(s) - y);
  const step = walk ? tr((s.x + 16) / 4) & 1 : 0;
  for (let f = 0; f < 2; f++) for (let i = 0; i < 4; i++) {
    const kick = f && s.kicked && !air, fx = kick ? 15 : walk ? (f ? (step ? 13 : 10) : (step ? 3 : 6)) : (f ? 12 : 4), up = kick || (walk && (f === 0) === (step === 1));
    if (wwBoots(s)) { if (!i) wmBoot(s, x + fx, y + 17, up); continue; }
    for (let r = 0; r < (up ? 2 : 3); r++) wwPut(x + fx + i, y + 18 + r, r === (up ? 1 : 2) ? bpColor(1, 0xBE5A00) : bpColor(0, 0xFF9614), true, s.light);
  }
  if (walk && tr((s.x + 16) / 2) & 1) y--;
  const P = (id, dy = 0, cols) => wwPiece(s, id, x, y + dy, cols);
  P('BODY');
  if (v[C_HAT] < 0.4 && v[C_CAP] < 0.4 && (v[C_HOL] < 0.4 || WW_HATS[s.hat] === 'FATHERS')) P('TOP');   // what a hat would hide
  P(cold && k !== K_SNOW ? 'CHEEKS_COLD' : hot ? 'CHEEKS_HOT' : 'CHEEKS');
  let eyes = walk || ride ? 'EYES_RIGHT' : 'EYES', mouth = 'SMILE';
  if (wwAsleep(s)) { eyes = 'EYES_BLINK'; mouth = s.nap % 50 < 25 ? 'SMILE' : 'OH'; }
  else if (s.len && (wwF.soon || s.cj * 2 < s.len)) {
    const q = s.cj / s.len;
    eyes = q < 0.3 ? 'EYES_UP' : q > 0.85 ? 'EYES_HAPPY' : 'EYES'; mouth = q < 0.55 ? 'OH' : q > 0.85 ? 'GRIN' : 'SMILE';
  } else if ((s.phase === 'play' && s.j > 6) || (s.phase === 'end' && s.j > 7) || s.phase === 'leave') { eyes = 'EYES_HAPPY'; mouth = 'GRIN'; }
  else if (s.cough) { eyes = 'EYES_SHUT'; mouth = 'OH'; }
  else if (s.sniff) { eyes = 'EYES_BLINK'; mouth = s.sniff < 22 ? 'SMILE' : 'WHISTLE'; }
  else if (s.wv) { eyes = 'EYES_HAPPY'; mouth = 'GRIN'; }
  else if (s.phase === 'drip') { eyes = s.j < 9 ? 'EYES' : s.j < 12 ? 'EYES_SHUT' : 'EYES_UP'; mouth = s.j < 9 ? 'WHISTLE' : 'OH'; }
  else if (s.phase === 'catch') { eyes = s.j < 28 ? 'EYES_UP' : 'EYES_HAPPY'; mouth = s.j < 4 ? 'SMILE' : s.j < 28 ? 'PANT' : 'GRIN'; }
  else if (s.hop) { eyes = 'EYES_HAPPY'; mouth = 'GRIN'; }
  else if (air) { eyes = 'EYES_UP'; mouth = 'OH'; }
  else if (k === K_STORM && s.zap > 12 && s.zap < 22) { eyes = 'EYES_SHUT'; mouth = 'WAVY'; }
  else {
    if (s.n % 70 < 4) eyes = 'EYES_BLINK';
    mouth = hot ? 'PANT' : cold && k !== K_SNOW ? (s.n % 50 < 25 ? 'WAVY' : 'SMILE') : s.sky === K_SUN || k === K_SNOW ? 'GRIN' : 'SMILE';
    if (wwWhistles(s)) mouth = v[C_PHONES] > 0.5 ? 'GRIN' : 'WHISTLE';
    if (v[C_PHONES] > 0.9 && s.n % 40 < 20) eyes = 'EYES_HAPPY';
    [eyes, mouth] = wpFace(s, eyes, mouth);
  }
  if (v[C_SHADES] < 1.7 || eyes === 'EYES_BLINK') P(eyes);
  P(mouth);
  wwToss(s, 'MASK', v[C_MASK], x, y);
  if (v[C_SCARF] > 0.05) { P('SCARF', 0, wwRound(v[C_SCARF] * 20)); if (!wwBlown) P(walk && tr(s.n / 5) & 1 ? 'TAIL_UP' : 'TAIL'); }
  wwToss(s, 'BAND', v[C_BAND], x, y); wwToss(s, 'MUFFS', v[C_MUFFS], x, y); wwToss(s, 'HAT', v[C_HAT], x, y);
  wwToss(s, 'CAP', v[C_CAP], x, y); wwToss(s, 'PHONES', v[C_PHONES], x, y);
  if (WW_HATS[s.hat] !== 'FATHERS' || !v[C_SCARF]) wwToss(s, 'HOL_' + WW_HATS[s.hat], v[C_HOL], x, y);
  const g = v[C_SHADES], glass = g === 2 && s.n % 60 >= 20 && s.n % 60 < 27 ? 'SHADES_GLINT' : 'SHADES';
  if (g >= 1) P(glass, -wwRound(4 * (2 - g))); else wwToss(s, glass, g, x, y - 4);
  wwToss(s, 'LAMP', v[C_LAMP], x, y);
  wpHand(s, x, y);
  if (s.wv) wwPiece(s, 'HAND', x + (s.wv > 4 && s.wv < 30 && tr(s.wv / 5) & 1 ? 2 : 0), y + (s.wv < 3 || s.wv > 31 ? 4 : 0));
  const u = v[C_UMB];
  if (u > 0.12) P(u < 0.4 ? 'UMB_SHUT' : u < 0.8 ? 'UMB_HALF' : 'UMB');
}
const WW_DOG = '...........aaaa...a.........aaaaaa..a........ddaaaaa..aa.......ddakaaaa.aa.......ddaaaaakk.aa......ddaaaawww..aaaaaaaadrrrww....aaaaaaaaaawww.....aaaaaaaaaawww.....baaaaaaaaaww....';
const WW_LEGS = ['..aab.....aab.......aab.....aab.......www.....www.....', '..aa.bb...aa.bb......aa.bb...aabb......ww..ww...wwww..', '..bbaa....bbaa......bb.aa..bb..aa....ww...ww.ww...ww..'];
const WW_TAIL = '...a..aa..a..aa..aa.', WW_DOGC = { a: 0xF0A55A, d: 0x964B19, w: 0xFFF2DC, r: 0xFF2D2D, b: 0xB97337, k: 0 };
function wwDogDraw(s, hop) {
  const gx = wwRound(s.dog), k = s.trot || (s.lead && s.phase === 'walk') ? 1 + tr(s.n / 4) % 2 : 0, wag = (s.lead || s.n % 50 < 22) && tr(s.n / 3) & 1;
  for (let r = 0; r < 13; r++) for (let c = 0; c < 18; c++) {
    const ch = wag && c < 4 && r >= 1 && r <= 5 ? WW_TAIL[(r - 1) * 4 + c] : r < 10 ? WW_DOG[r * 18 + c] : WW_LEGS[k][(r - 10) * 18 + c];
    if (ch !== '.') wwPut(gx + (c - 9) * s.face, WW_FLOOR - 13 + r - hop, WW_DOGC[ch], false, 1);
  }
  if (wwPass && s.lead && Math.abs(s.dog - s.x - 21 * s.side) < 3) for (let d = 11; d <= 22; d++) { const u = (d - 11) / 11; wwDot(wwRound(s.x) + d * s.side, WW_FLOOR - 11 + wwRound(4 * u - 4 * u * (1 - u)), 0xC83C3C); }
}
function wwLabel(s) {                             // the best hour's time over the dog
  const t = wgHour(s.w, s.best), tw = [...t].reduce((n, ch) => n + wgChar(ch), 0) - 1, cx = wwClamp(wwRound(s.dog), tr(tw / 2), W - 1 - tr(tw / 2));
  if (!wwPass) { for (let y = 31; y < 40; y++) for (let x = cx - tr(tw / 2) - 1; x <= cx + tr(tw / 2) + 1; x++) wwDot(x, y, 0); return; }
  let x = cx - tr(tw / 2);
  for (const ch of t) {
    const k = WG_CHARS.indexOf(ch), col = [0, 1, 2, 3, 4].map(i => parseInt(WG_BITS.substr((k * 5 + i) * 2, 2), 16)), a = Math.max(0, col.findIndex(b => b)), n = wgChar(ch) - 1;
    for (let i = 0; i < n; i++) for (let y = 0; y < 8; y++) if (col[a + i] >> y & 1) wwPx(x + i, 32 + y, 0xFFE15A);
    x += n + 1;
  }
}
// ---------- Sky, bars and weather ----------
const WW_SHAPE = [[35, 14], [28, 12], [22, 11], [17, 9]];   // the clouds' width and height
const WW_TONE = [[0x5A6CA5, 0xFFFFFF], [0x5A6CA5, 0xFFFFFF], [0x4B5A8C, 0xF5F7FF], [0x505A6E, 0xBEC6D2], [0x32406E, 0xBEC8E1], [0x5A6CA5, 0xF0F5FF], [0x20244B, 0x9096BE]];
const wwTone = Array.from({ length: W }, () => [[0, 0, 0], [0, 0, 0]]), wwFade = new Float32Array(W);
let wwN = 0;                                      // the step being drawn (the clouds' billows)
let wwSteps = 1;                                  // steps in one walk
// The one sun or moon of the 12 hours: its middle; glow = how much it lights the clouds around it, dusk = the colors of
// sunrise and sunset on them. Both are 0 outside wwSky.
const wwOrb = { x: 0, y: 0, glow: 0, dusk: 0, day: true };
function wwCloudAt(cx, base, shape, size, tall, id, dim, lo = 0, hi = W - 1, kids) {   // as skBillows
  skBillows(cx, base, shape, size, tall, id, wwN * 0.04, Math.max(0, lo), Math.min(W - 1, hi), -0.25, (X, Y, v) => {
    const f = wwFade[X] * dim, [lo, hi] = wwTone[X], o = (Y * W + X) * 4; if (f <= 0.05) return;
    v = wwClamp(v * 1.3);
    let c = 0;
    for (let j = 0; j < 3; j++) c = c << 8 | tr((lo[j] + (hi[j] - lo[j]) * v) * f);
    if (wwOrb.glow > 0) {
      const g = wwOrb.glow * (1 - Math.hypot(X + 0.5 - wwOrb.x, Y + 0.5 - wwOrb.y) / 13);
      if (g > 0) c = mixC(c, !wwOrb.day ? 0xE1E6FF : v > 0.5 ? 0xFFE696 : 0xFFA046, g * (0.35 + 0.65 * f));
    }
    if (wwOrb.dusk > 0) {                         // the undersides glow orange, further away pink
      const d = Math.abs(X + 0.5 - wwOrb.x) / 34, g = wwOrb.dusk * (1 - d) * wwClamp(1.15 - v);
      if (g > 0) c = mixC(c, mixC(0xFF8C28, 0xFF4682, wwClamp(d * 1.8)), Math.min(0.85, g * 1.2));
    }
    for (let j = 0; j < 3; j++) wwBuf[o + j] = c >> (16 - 8 * j) & 255;
  }, H, kids);
}
function wwCloud(id, x0, y0, dim) {                // its top left at x0, y0
  const [w, h] = WW_SHAPE[id], size = (w + 1) / 40;
  if (x0 < W && x0 + w >= 0) wwCloudAt(x0 + w / 2, y0 + h, id, size, h / (19.5 * size), id + y0 * 5, dim, x0 - 2, x0 + w + 2);
}
// The cloudy hours in columns a to b - 1 of the 12 hours: one row of clouds that is tall and wide enough to hide the sun.
function wwOvercast(a, b) {
  const n = Math.max(1, tr((b - a + 5) / 15)), t = wwN * 0.04, step = (b - a) / n, w = Math.max(25, step + 13);
  for (let pass = 0; pass < 2; pass++) for (let i = 0; i < n; i++) {   // gray ones behind, white ones in front
    const cx = a + step * (i + 0.5) + (pass ? -1 : 2) + 1.3 * Math.sin(t * (pass ? 0.6 : 0.45) + i * 2.3 + a), size = w * (pass ? 1 : 1.12) / 40, h = pass ? 15 + (i * 2 + a) % 3 : 16.5;
    wwCloudAt(cx, 30, i + a + (pass ? 0 : 2), size, h / (19.5 * size), i * 3 + pass, pass ? 1 : 0.42, 0, W - 1, pass ? 5 : 0);
  }
}
function wwDisc(cx, cy) {                          // the moon
  for (let y = -5; y <= 5; y++) for (let x = -5; x <= 5; x++) if (x * x + y * y <= 29) {
    const spot = (x + 2) ** 2 + (y - 2) ** 2 < 3 || (x - 2) ** 2 + (y + 1) ** 2 < 2 || (x === -1 && y === -3), v = wwClamp(0.6 - 0.09 * (x + y));
    wwDot(cx + x, cy + y, mixC(0x96875F, 0xFFF8DC, spot ? v * 0.45 : v));
  }
}
const wwSun = (cx, cy = 21) => skSunCalm(cx + 0.5, cy + 1.5, 4.9, wwN * 0.04 + 40, 0.69, wwPx);   // the clear hour's sun: the small weather icon
const wwFlash = (s) => s.zap >= 0 && (s.zap < 3 || (s.zap > 5 && s.zap < 8));
function wwStars(s, a, b) {                       // in columns a to b - 1
  for (let i = 0; i < 18; i++) { const x = 3 + i * 7 + (i * 5) % 5, v = 70 + tr(sin8(s.n * 3 + i * 51) * 7 / 10); if (x >= a && x < b) wwDot(x, 13 + (i * 7) % 24, v << 16 | v << 8 | v); }
}
// The 12 hours have one sun and one moon: they cross the sky at a steady pace just ahead of the buddy, rise from the ground by
// its feet where the day or the night begins and sink back where it ends. The clouds are drawn over them.
function wwOrbDraw(s) {
  const x = 1 + 162 * s.n / wwSteps, at = (x) => { let h = 0; while (h < 12 && wwEdge(h + 1) <= x) h++; return h; };
  const cloudy = (h) => wwBank(s.kind[h]), wet = (h) => cloudy(h) && s.kind[h] !== K_CLOUD;   // fog, rain, snow, storm
  const h = at(x), day = !!wwF.day[h]; let p = h, q = h + 1;
  while (p > 0 && !!wwF.day[p - 1] === day) p--;
  while (q < 13 && !!wwF.day[q] === day) q++;
  const a = wwEdge(p), b = wwEdge(q);             // this day's (or night's) columns
  const rise = p && !wet(p), set = q < 13 && !wet(q - 1);   // nobody sees it come up or go down in the rain
  if ((p && !rise && x < a + 5) || (q < 13 && !set && x > b - 5)) return;
  const dry = (from, dir) => { let n = 9; while (n < 28 && !wet(at(from + dir * n))) n++; return Math.min(n, (b - a) / 2); };   // columns until it rains: it is up by then
  const up = Math.min(rise ? wwClamp((x - a) / dry(a, 1)) : 1, set ? wwClamp((b - x) / dry(b - 1, -1)) : 1);
  wwOrb.day = day; wwOrb.x = x; wwOrb.y = 61 - 39.5 * Math.sin(up * Math.PI / 2);
  let clear = 1;
  for (let i = -4; i <= 4; i++) clear -= wet(at(x + i)) / 9;
  wwOrb.glow = clear * 0.75 * wwClamp((40 - wwOrb.y) / 12);
  wwOrb.dusk = day && up < 1 ? clear * wwClamp(1.6 * Math.sin(up * Math.PI)) : 0;
  if (up === 1 && cloudy(at(x - 5)) && cloudy(h) && cloudy(at(x + 5))) return;   // right behind the clouds: no tips of rays looking out
  const cx = wwRound(x), cy = wwRound(wwOrb.y);
  if (day) skSunCalm(cx + 0.5, cy + 0.5, 4.9, s.n * 0.04 + 40, 0.69, (x, y, c, a) => { if (y < WW_FLOOR) wwPx(x, y, c, a); });
  else wwDisc(cx, cy);
}
function wwSky(s) {
  const hour = [], t = s.n * 0.04, lit = wwFlash(s);
  wwN = s.n;
  for (let h = 0; h < wwF.n; h++) for (let x = wwEdge(h); x < wwEdge(h + 1); x++) hour[x] = h;
  for (let x = 0; x < W; x++) {
    const c = [[0, 0, 0], [0, 0, 0]]; let n = 0;
    for (let i = Math.max(0, x - 5); i <= Math.min(W - 1, x + 5); i++) {
      const k = s.kind[hour[i]] & 15, b = wwF.day[hour[i]] ? 1 : 0.72;
      if (!wwBank(k) && wwBank(s.kind[hour[x]])) continue;
      WW_TONE[k === K_STORM && lit ? K_SNOW : k].forEach((v, q) => { for (let j = 0; j < 3; j++) c[q][j] += (v >> (16 - 8 * j) & 255) * b; });
      n++;
    }
    wwTone[x] = c.map(q => q.map(v => tr(v / n)));
  }
  const one = !wwF.soon;                          // the 12 hours: one sun or moon for the whole screen
  if (one) {
    for (let h = 0; h < wwF.n; h++) if (s.kind[h] >= WW_NIGHT) wwStars(s, wwEdge(h), wwEdge(h + 1));
    wwOrbDraw(s);
  }
  for (let pass = 0; pass < 2; pass++) for (let h = 0; h < wwF.n;) {
    const k = s.kind[h], bank = wwBank(k), from = h; let e = h + 1;
    while (e < wwF.n && (bank ? wwBank(s.kind[e]) : s.kind[e] === k)) e++;
    const a = wwEdge(h), b = wwEdge(e), mid = tr((a + b) / 2);
    h = e;
    if (bank !== !pass) continue;
    if (!one && k >= WW_NIGHT) wwStars(s, a, b);
    wwFade.fill(1);
    if (bank && one) wwOvercast(a, b);
    else if (bank && b - a < 26) wwCloud(b - a > 14 ? 2 : 3, wwClamp(mid - (b - a > 14 ? 11 : 8) + wwRound(1.5 * Math.sin(t * 0.6 + a)), 0, W - 22), 15, 1);   // a short cloudy spell: one cloud
    else if (bank) wsClouds(s, a, b);
    else if (one) {                               // partly: small clouds the sun goes behind; clear: nothing more
      if ((k & 15) !== K_PARTLY) continue;
      const n = Math.max(1, tr((b - a + 6) / 30));
      for (let i = 0; i < n; i++) {
        const id = b - a < 18 || i % 2 ? 3 : 2;
        wwCloud(id, a + tr((b - a) * (2 * i + 1) / (2 * n)) - tr(WW_SHAPE[id][0] / 2) + wwRound(1.6 * Math.sin(t * 0.7 + i * 2.1 + a)), id === 2 ? 18 : 20, 1);
      }
    } else if ((k & 15) === K_SUN) {
      const cx = wwClamp(from ? W : 0, Math.min(mid, a ? a + 11 : 8), Math.max(mid, b < W ? b - 12 : b - 9));   // (not touching the hours beside it)
      if (k === K_SUN) wwSun(cx); else wwDisc(cx, 20);
    } else {
      const n = Math.max(1, tr((b - a + 8) / 27)), moon = s.kind[from - 1] === K_SUN + WW_NIGHT || s.kind[e] === K_SUN + WW_NIGHT;
      for (let i = 0; i < n; i++) {
        const c = a + tr((b - a) * (2 * i + 1) / (2 * n)), id = n === 1 || i % 2 ? 3 : 2;
        if (k === K_PARTLY) skSunCalm(c - 3.5, 19.5 + i % 2, 4.2, t + i * 5, 0.55, wwPx); else if (!moon) wwDisc(c - 4, 18 + i % 2);
        wwCloud(id, c - (id === 2 ? 8 : 5) + wwRound(1.6 * Math.sin(t * 0.7 + i * 2.1 + a)), id === 2 ? 17 : 18 + i % 2, 1);
      }
    }
  }
  wwOrb.glow = wwOrb.dusk = 0;
}
const wwBar = (h) => wwF.bar[h], wwBarTop = (s, h) => WW_FLOOR - 1 - wwBar(h) - (s.snowy[h] ? 1 : 0);
// Fog: treetops along the way, then a rolling bank from there down to the bars.
function wwFogBank(s) {
  const f = s.n;
  for (let h = 0; h < wwF.n; h++) if (s.kind[h] === K_FOG) {
    const from = h; while (h + 1 < wwF.n && s.kind[h + 1] === K_FOG) h++;
    const a = wwEdge(from), b = wwEdge(h + 1);
    for (let x = a; x < b; x++) {
      const side = Math.min(6, a ? x - a + 1 : 6, b < W ? b - x : 6), top = 38 + tr((sin8(x * 9 + f * 2) - 128) / 45) + tr((sin8(x * 5 - f + 90) - 128) / 70);
      const n = tr((x + 7) / 17), tip = 27 + n * 5 % 4, dx = x - (n * 17 + 1), whole = n * 17 - 5 >= a && n * 17 + 7 < b;   // a fir every 17 LEDs
      for (let y = 27; y < WW_FLOOR; y++) {
        const d = y - tip, half = d < 2 ? 0 : Math.min(6, tr(d / 5) + tr((d % 5 + 1) / 2)), thick = y < top ? 0 : tr(Math.min(215, 70 + (y - top) * 22) * side / 6);
        const tree = whole && d >= 0 && Math.abs(dx) <= half ? (dx > 0 ? 0x1C6E40 : 0x2E9658) : 0;
        if (!tree && !thick) continue;
        const g = 135 + tr((sin8(x * 7 - f * 2 + y * 34) - 128) / 6);
        wwPx(x, y, mixC(tree, g << 16 | (g + 7) << 8 | (g + 20), thick / 255));
      }
    }
  }
}
function wwBars(s) {
  const side = wwF.soon ? 0 : 4;
  for (let h = 0; h < wwF.n; h++) for (let x = Math.max(side, wwEdge(h)); x < Math.min(W - side, wwEdge(h + 1) - 1); x++) {
    const b = wwBar(h), c = b && wwF.soon ? wsColor(h) : parseInt((b ? wgRain(tr(wwF.pop[h])) : WG_BASE).slice(1), 16);
    for (let y = WW_FLOOR - 1 - b; y < WW_FLOOR; y++) wwPx(x, y, c);
    if (s.snowy[h]) { wwPx(x, WW_FLOOR - 1 - b, 0xFFFFFF); wwPx(x, WW_FLOOR - 2 - b, x % 5 < 3 ? 0xE6F0FF : 0x8296BE); }
  }
}
function wwWeather(s) {                           // what falls: onto the bars, and on the buddy where it stands
  const t = s.n * 0.04;
  for (let h = 0; h < wwF.n; h++) {
    const k = s.kind[h], a = wwEdge(h), b = wwEdge(h + 1);
    for (let x = a; x < b; x++) {
      const top = Math.min(wwTopRow[x], wwBarTop(s, h)), seed = (x * x * 7 + x * 31 + 5) % 23;
      if ((k === K_RAIN && (wwF.lvl[h] ? x % 2 : x % 3 === 1)) || (k === K_STORM && x % 2)) for (let i = 0; i < 3; i++) {
        const y = 27 + tr((t * (26 + seed % 9) + seed * 3.7 + i * 9.3) % 28);
        if (y < top) { wwDot(x, y, 0x82C8FF); if (y > 27) wwDot(x, y - 1, 0x2A64D2); } else if (y - top < 2) { wwDot(x - 1, top - 1, 0xA0D2FF); wwDot(x + 1, top - 1, 0xA0D2FF); }
      }
      if (k === K_SNOW && x % 3 === 1) {
        const y = 27 + tr((t * (5 + seed % 4) + seed * 2.9) % 26), X = x + (tr(t * 1.4 + seed) & 1), y2 = 27 + (y - 14) % 26;
        if (y < top) wwDot(X, y, 0xFFFFFF);
        if (y2 < top) wwDot(X, y2, 0xB4C8F0);
      }
    }
    if (k === K_FOG) for (let x = a; x < b; x++) {   // wisps around its feet, in front of it
      const top = WW_FLOOR - 5 + tr((sin8(x * 11 + s.n * 3) - 128) / 50);
      for (let y = top; y < wwBarTop(s, h); y++) wwPx(x, y, 0xA0A8BA, Math.min(0.75, 0.3 + (y - top) * 0.15));
    }
    if (k === K_STORM && wwFlash(s) && s.kind[h - 1] !== K_STORM) {
      let e = h; while (e < wwLast() && s.kind[e + 1] === K_STORM) e++;
      const x = a + 4 + (s.bolt * 13) % Math.max(1, wwEdge(e + 1) - a - 4);
      [0, 0, -1, -1, -2, -2, -3, -1, 0, 0, -1, -1, -2, -2, -3, -3, -4, -4].forEach((dx, i) => { for (let d = 0; d < 2; d++) if (26 + i < Math.min(wwBarTop(s, h), wwTopRow[wwClamp(x + dx + d, 0, W - 1)])) wwDot(x + dx + d, 26 + i, d ? 0xFFC828 : 0xFFF7AA); });
    }
  }
}
const WW_LEAF = '...r....r.r.r..rrorr.rrrorrr.rrorr....b......b...', WW_BALL = '..www...wwwww.wwwwwwswwwwwwswwwwwss.wwsss...sss..', WW_NOTE = [6, 2, 2, 3, 3];
const WW_PARTY = [[0xFF2828, 0x28DC46, 0xFFFFFF], [0xFF3C64, 0xFFDC32, 0x3CC8FF], [0xFFDC32, 0xC864FF, 0xFFFFFF], [0xFF3C3C, 0xFFFFFF, 0x50A0FF], [0xFF8C00, 0xB464FF, 0x64F05A],
  [0xFF5078, 0xFF96B4, 0xFFFFFF], [0x28DC46, 0xFFDC32, 0x96FF64], [0xFF6EB4, 0xFFE15A, 0x6EC8FF], [0xFF8C1E, 0xFFDC32, 0xD25014], [0x50A0FF, 0xFFFFFF, 0xFFDC32]];
function wwBallDraw(s) {
  const b = s.ball; if (!b) return;
  const warm = wwF.t[wwHour(s)] >= (s.w.F ? 65 : 18), x = wwRound(b.x) - 3, y = WW_FLOOR - 7 - wwRound(b.y), t = b.turn & 3;
  for (let r = 0; r < 7; r++) for (let c = 0; c < 7; c++) {
    const ch = b.snow ? WW_BALL[r * 7 + c] : WW_LEAF[[r * 7 + c, (6 - c) * 7 + r, 48 - r * 7 - c, c * 7 + 6 - r][t]];
    if (ch !== '.') wwPut(x + c, y + r, { w: 0xFFFFFF, s: 0x96B4F0, b: 0x96501E, r: warm ? 0x28BE3C : 0xFF6414, o: warm ? 0xA0F050 : 0xFFC832 }[ch], false, 1);
  }
}
function wwZs(s, bx) {                            // asleep: Z's float up behind it
  for (let i = 0; i < 3; i++) if (s.nap > i * 20) {
    const q = (s.nap - i * 20) % 60, n = 4 + tr(q / 24), x = Math.max(1, bx - 6 - tr(q * 3 / 10)), y = WW_FLOOR - 24 - tr(q * 4 / 15);
    if (wwF.air && q >= 9) continue;              // (the air's numbers are right above)
    for (let r = 0; r < n; r++) for (let c = 0; c < n; c++) if (!r || r === n - 1 || c === n - 1 - r) wwPut(x + c, y + r, 0xB4C8FF, false, 1);
  }
}
function wwExtras(s, bx) {                        // notes, confetti
  if (wwWhistles(s) && s.val[C_PHONES] < 0.5) for (let i = 0; i < 2; i++) {
    const q = (s.n + i * 13) % 26, x = bx + 13 + i * 2 + (tr(q / 6) & 1), y = WW_FLOOR - 13 - tr(q * 3 / 5), c = [0xFFDC32, 0x3CDCFF, 0xFF6EC8][tr((s.n + i * 13) / 26) % 3];
    if (q < 24) WW_NOTE.forEach((bits, r) => { for (let k = 0; k < 3; k++) if (bits >> k & 1) wwDot(x + k, y + r, c); });
  }
  if (wwParty(s)) for (let i = 0; i < 16; i++) {
    const q = s.j - 3 - i % 4 * 3, x = Math.min(bx, 117) - 21 + i * 17 % 43 + ((tr(q / 4) + i) & 1), y = WW_TOP + tr(q * (4 + i % 3) / 3), c = WW_PARTY[s.hat][i % 3];
    if (q >= 0) { wwDot(x, y, c); if ((tr(q / 3) + i) & 1) wwDot(x + 1, y, c); else wwDot(x, y + 1, c); }
  }
}
function wwScene(s) {
  wwTopRow.fill(99);
  if (noBud()) return;                            // (the walk still sets the time: skies, clouds and the rainbow go by it)
  const bx = wwRound(s.x), k = s.sky, light = s.light, t = s.n * 0.04;
  const hop = (shift) => (s.phase === 'play' || (wwParty(s) && !wwAsleep(s))) && s.j > 6 && s.j < 40 ? wwRound(2 * Math.abs(Math.sin(Math.PI * s.j * 0.1 + shift))) : 0;
  const x = bx - 10, y = WW_FLOOR - 21 - hop(0) - wpLift(s) - (wwAir(s) ? wwRound(6 * Math.sin(Math.PI * s.zap / 13)) : 0) - (s.hop > 10 ? wwRound(8 * Math.sin(Math.PI * (s.hop - 10) / 14)) : 0);
  if (k === K_STORM && wwFlash(s)) s.light = 1;
  if (s.best >= 0) for (wwPass = 0; wwPass < 2; wwPass++) { wwLabel(s); wwDogDraw(s, hop(1.2)); }
  for (wwPass = 0; wwPass < 2; wwPass++) wwBallDraw(s);
  for (wwPass = 0; wwPass < 2; wwPass++) wwZs(s, bx);
  for (wwPass = 0; wwPass < 2; wwPass++) wpBehind(s, x, y);
  for (wwPass = 0; wwPass < 2; wwPass++) wwBuddyDraw(s, x, y);
  wwExtras(s, bx);
  if (!wwQuick()) wpExtras(s, bx, y);
  s.light = light;
  if (k === K_SNOW && (s.val[C_HAT] > 0.9 || s.val[C_HOL] > 0.9)) {       // snow piles up on the hat
    const deep = s.age < 1.6 ? 0 : s.age < 3 ? 1 : 2;
    for (let i = 0; i < deep; i++) for (let X = bx - 8 + i * 2; X <= bx + 7 - i * 2; X++) if (X >= 0 && X < W && wwTopRow[X] < 99) wwDot(X, wwTopRow[X] - 1 - i, 0xFFFFFF);
  }
  if (s.len) {
    if (s.from[C_HAT] && !s.to[C_HAT] && s.age < 0.7) for (let i = 0; i < 8; i++) { const an = Math.PI + i * Math.PI / 7, r = 9 + s.age * 20; wwDot(bx + wwRound(r * Math.cos(an)), y + 2 + wwRound(r * Math.sin(an) + s.age * s.age * 24), 0xFFFFFF); }
    return;
  }
  if (s.val[C_SCARF] > 0.9 && k !== K_SNOW) {     // breath in the cold
    const q = t * 0.8 % 1, X = bx + 11 + bpReach() + tr(6 * q), Y = WW_FLOOR - 9 - tr(4 * q);
    if (q < 0.6) { wwDot(X, Y, 0xD2E6FF); wwDot(X + 1, Y, 0x8296BE); wwDot(X, Y - 1, 0x8296BE); }
  }
  if (s.val[C_BAND] > 0.9) { const q = t * 0.9 % 1, Y = WW_FLOOR - 16 + tr(11 * q * q); wwDot(bx - 12, Y, 0x3C96FF); wwDot(bx - 12, Y - 1, 0x8CD2FF); }   // sweat
}
const wwClear = () => { for (let i = 0; i < wwBuf.length; i += 4) { wwBuf[i] = wwBuf[i + 1] = wwBuf[i + 2] = 0; wwBuf[i + 3] = 255; } };
const wwShow = () => { wwCan.getContext('2d').putImageData(wwImg, 0, 0); tctx.drawImage(wwCan, 0, 0); };   // the buffer onto the screen, before its letters
const wsW = (s) => [...s].reduce((n, ch) => n + wgChar(ch), 0) - 1;   // how wide small letters are
function drawHoursWalk(it, w, ms) {
  wwMs(it, w);                                    // (a new forecast or setting starts over)
  const k = tr(ms / 40);
  if (!it.ww || k < it.wwDone) { wpTurn++; it.ww = wwStart(w, it.dog); it.wwDone = 0; }
  for (; it.wwDone < k; it.wwDone++) { wwNext(it.ww); if (it.ww.phase === 'done') it.ww = wwStart(w, it.dog); }
  const s = it.ww;
  wwF = s.f; wwSteps = it.wwSteps;
  wwClear(); wwSky(s); wwFogBank(s); wwBars(s); wwScene(s); wwWeather(s);
  wwShow();
  for (let i = 0; i < 5; i++) {
    const t = w.hr[i * 3][0];
    wgBig(t, wgX(i), tempColor(t, w.F));
    wgSmall(wgHour(w, i * 3), wgX(i), 56, WG_LABEL);
  }
}
