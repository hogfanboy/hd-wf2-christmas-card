// More for the walking buddy to wear, play with and do: the preview of the card's xplaymore.ino, step for step (see the
// notes there). Only for cards that report info play 2 or more; website copy only, like 9-play.js.
const wmOn = () => card.play >= 2 || card.fw === '?';
const wmNow = (hours, s) => !!hours && hours.has(wpNow(s));
function wmPlan(s) {                              // before the toys: which evening is it?
  s.lights = new Set(); s.flies = new Set(); s.eve = false; s.lit = s.fire = 0;
  if (!wmOn()) return;
  const now = new Date(Date.now());
  for (let h = 0; h < 13; h++) {
    const d = new Date(now.getFullYear(), now.getMonth(), now.getDate(), s.w.hr0 + h), mon = d.getMonth() + 1, day = d.getDate(), clock = d.getHours(), k = wwF.kind[h];
    if (wwF.day[h]) continue;
    const dry = !wwIsWet(k), party = () => ['NEWYEAR', 'FLAG'].includes(WW_HATS[s.hol[h]]);
    if ((mon === 12 && day === 31 && clock >= 17) || (mon === 1 && day === 1 && !clock)) { s.hol[h] = WW_HATS.indexOf('NEWYEAR'); s.sleep.delete(h); }
    if (dry && !s.dogOn && !s.sleep.has(h) && party()) s.toy[h] = WT_SPARK;
    if (dry && mon === 12 && day < 27) { s.lights.add(h); if (day === 24) s.eve = true; }
    if (k <= K_PARTLY && wwF.t[h] >= (s.w.F ? 62 : 17)) s.flies.add(h);
  }
  s.hat = Math.max(0, s.hol[0]);
}
const wmSunny = () => wmOn() ? [WT_KITE, WT_BALL, WT_BOARD, WT_BALLOON, WT_BUBBLES][wpTurn % 5] : WT_KITE + wpTurn % 3;
function wmPlan2(s, runs) {                       // after them: the duck, on a long rain
  if (!wmOn() || s.dogOn || !(wpTurn % 2)) return;
  runs((h) => { let n = 0; while (h + n < 13 && wwF.kind[h + n] === K_RAIN) n++; return n; }, (h, n) => { if (n >= 3) s.toy.fill(WT_DUCK, h, h + n); });
}
function wmDress(s, h, r) {
  if (!wmOn()) return;
  const head = r[C_HOL] || r[C_HAT];
  r[C_CAP] = +(!head && s.sleep.has(h));
  if (r[C_CAP]) r[C_MUFFS] = 0;
  r[C_PHONES] = +(!head && !r[C_MUFFS] && !r[C_BAND] && !!(wpTurn % 2) && (s.whistle.has(h) || s.kick.has(h)) && !s.toy[h]);
  if (s.toy[h] === WT_SPARK) r[C_LAMP] = 0;
}
const wmBoot = (s, x, y, up) => wpArt(s, 'rrrr.rrrr.rrrrrRRRRR', 5, x, y - up);
function wmPart(s) {                              // how far it is through this toy's hours: 0..1
  let a = wpNow(s), b = a; const t = s.toyOn;
  if (s.toy[a] !== t) return 1;
  while (a && s.toy[a - 1] === t) a--;
  while (b < 12 && s.toy[b + 1] === t) b++;
  return wwClamp((s.h - a + 0.5) / (b - a + 1));
}
const WM_BALL = ['..qqq...qqQqq.qqqQqqqQQQQQQQqqqQqqq.qqQqq...qqq..', '..qqQ...Qqqqq.qqQqqQQqqqQQqqqQQqQqq.qqqqQ...Qqq..'], WM_PALM = 'hhh.hhhhHhh.', WM_STICK = '.....g....g....g..hhg...hhh...Hhh...';
const WM_SLEIGH = '..........rrr...........................rrrrrr.........................rrrrrrrr......................wwwwwwwwww..............n.n.NNN.ww..sssks...............nnnNnnnN...wwsssss.............nknrNnnnnN..wwwwwww..y..........nnn.NnnnnnNrrwwwwwr..yggg..nnnnnn...NnnnnnNrrrwwwrrssy....nnnnnnn...yyyyyyyyyyyyyyyyyy...n.nnnnnn...RrrrrrrrrrrrrrrrR......n.n.n.n...RRRRRRRRRRRRRRR.......n.n.n.n.....g.....g....g..g..............gggggggggggggggggg..............';
const WM_BALLOON = '..rrrrr...rrwwrrr.rrwwrrrrrrrwrrrrrrrrrrrrrrRrrrrrrrrRrrrrrrrRR.rrrrrRR...rrrRR.....rRR.......R....';
const WM_DUCK = '......yyy.......yyyyy......yykyqqy....yyyyq.yy..yyyyy..yyyyyyyyyy.yyyoooyyyy..yyyyyyyy..';
const WM_BULBS = [0xFF1E1E, 0x1EE63C, 0xFFC814, 0x2878FF, 0xFF46C8], WM_NOTES = [0xFFDC32, 0x3CDCFF, 0xFF6EC8, 0x78FF64], WM_TWO = [31, 17, 17, 27, 27];
function wmHand(s, x, y, dx, dy) {
  const r0 = bpReach(), n = s.n;
  if (s.toyOn === WT_BALL) {                      // dribbles it along; it bounces in from ahead and away again
    const u = (n % 15) / 15, up = 1 - (2 * u - 1) ** 2, far = wwRound((1 - s.toyV) * 70), by = WW_FLOOR - 7 - wwRound(10 * up);
    wpArt(s, WM_BALL[tr(n / 4) & 1], 7, x + 21 + r0 + far, by);
    if (!far) wpArt(s, WM_PALM, 4, x + 19 + r0, Math.max(y + 6, by - 3 > y + 12 ? y + 10 : by - 3));
  } else if (s.toyOn === WT_ROLL) {               // pushes it, bigger and bigger
    const rr = (3 + 6.5 * wmPart(s)) * wwSmooth(s.toyV), an = s.x / Math.max(1, rr), cx = x + 21 + r0 + wwRound(rr), cy = WW_FLOOR - 1 - wwRound(rr), R = Math.ceil(rr), C = Math.cos(an), S = Math.sin(an), f = Math.abs;
    for (let b = -R; b <= R; b++) for (let a = -R; a <= R; a++) {
      if (a * a + b * b > rr * rr + rr * 0.6) continue;
      const ca = a * C + b * S, cb = b * C - a * S;
      const mark = rr > 3.5 && ((f(ca - rr * 0.4) < 1.1 && f(cb) < 0.8) || (f(ca + rr * 0.45) < 0.8 && f(cb - rr * 0.35) < 1.1) || (f(ca) < 0.8 && f(cb + rr * 0.55) < 0.8));   // dents that turn with it
      wwPut(cx + a, cy + b, mark ? 0x7896DC : mixC(0x6482C8, 0xFFFFFF, wwClamp(0.85 - (a + b) / (rr * 3.2))), false, 1);
    }
    wpArt(s, WM_PALM, 4, x + 18 + r0, y + 9);
  } else if (s.toyOn === WT_BALLOON) wwPiece(s, 'HAND', x, y + (s.toyV < 0.4 ? 4 : 0));
  else if (s.toyOn === WT_SPARK) {
    const X = x + 18 + dx, Y = y + 5 + dy, tx = X + 5, ty = Y - 1;
    wpArt(s, WM_STICK, 6, X, Y);
    if (!wwPass) return;
    for (let i = 0; i < 16; i++) {                // sparks fly off in all directions, new ones all the time
      const a = i * 0.393 + tr(n / 4) * 1.9, l = 1 + (n * 2 + i * 5) % 9;
      wwDot(tx + wwRound(l * Math.cos(a)), ty + wwRound(l * Math.sin(a)), l < 3 ? 0xFFFFFF : l < 6 ? 0xFFE66E : 0xFF9628);
      if (l > 2) wwDot(tx + wwRound((l - 1) * Math.cos(a)), ty + wwRound((l - 1) * Math.sin(a)), 0xFFC83C);
    }
    for (let i = -1; i < 2; i++) for (let j = -1; j < 2; j++) if (!i || !j) wwDot(tx + i, ty + j, 0xFFFFFF);
  }
}
function wmBehind(s, x, y) {                      // behind the buddy
  const n = s.n;
  if (!wwPass && s.glow !== n) {                  // (once a step: how bright the Christmas lights and the fireflies are)
    s.glow = n;
    s.lit = wwClamp(s.lit + (wmNow(s.lights, s) && s.phase !== 'enter' ? 0.03 : -0.06));
    s.fire = wwClamp(s.fire + (wmNow(s.flies, s) ? 0.03 : -0.05));
  }
  if (s.lit > 0.02) for (let i = 0; i < tr(46 * s.lit); i++) {   // a wire in arcs, a bulb every 5 LEDs
    const X = x + 2 - i, Y = y + 9 + wwRound(3.2 * Math.abs(Math.sin(i * Math.PI / 15)) + 1.5 * Math.sin(n * 0.12 - i * 0.12) * i / 46);
    if (i % 5 !== 3) { if (wwPass) wwDot(X, Y, 0x1E9641); continue; }
    const k = tr(i / 5), on = (k + tr(n / 9)) % 3 !== 0, c = mixC(0, WM_BULBS[k % 5], on ? 1 : 0.4);
    for (let b = 0; b < 3; b++) for (let a = 0; a < 2; a++) wwPut(X + a, Y + b, c, false, 1);
    if (on && wwPass) wwDot(X, Y + 1, 0xFFFFFF);
  }
  if (s.eve && !wwPass && n > 60 && n < 230) {    // the sleigh, one pass over the evening
    const X = wwRound(-33 + (n - 60) * 0.95), Y = 14 + wwRound(1.6 * Math.sin(n * 0.09));
    [...WM_SLEIGH].forEach((c, i) => { if (c !== '.') wwDot(X + i % 32, Y + tr(i / 32), WP_C[c]); });
    for (let i = 0; i < 12; i++) if ((i * 7 + tr(n / 2)) % 4) wwDot(X - 2 - i * 2, Y + 11 + (i * 5 + tr(n / 3)) % 4 - 1, i < 5 ? 0xFFF0A0 : 0x967832);
  }
  if (s.toyOn === WT_BALLOON && s.toyV > 0.05) {
    const t = n * 0.05, v = wwSmooth(s.toyV), hx = x + 20, hy = y + 3, bx = hx + 5 + wwRound(1.5 * Math.sin(t * 1.3)), by = hy - 6 + wwRound(1.3 * Math.sin(t * 2.1)) - wwRound((1 - v) * 34);
    if (wwPass) for (let i = 0; i < 6 + tr((1 - v) * 20); i++) wwDot(hx + tr((bx - hx) * i / 6), hy - i, 0xC8D2E6);
    wpArt(s, WM_BALLOON, 9, bx - 4, by - 11);
  }
  if (s.toyOn === WT_DUCK && s.toyV > 0.02) {
    const w = tr(n / 6) % 4, X = x - 17 - wwRound((1 - s.toyV) * 44), Y = WW_FLOOR - 9 - (w === 1) + (w === 3);
    if (wwPass) for (let i = 0; i <= 10; i++) wwDot(X + 9 + tr((x + 2 - X - 9) * i / 10), Y + 5 + wwRound((y + 13 - Y - 5) * i / 10 + 3 * (i / 10) * (1 - i / 10)), 0xF0F0FF);
    wpArt(s, WM_DUCK, 11, X, Y);
    if (wwPass) for (let i = -1; i < 13; i++) if ((i + tr(n / 5)) % 4) wwDot(X + i, WW_FLOOR - 1, 0xDCF5FF);
  }
}
function wmExtras(s, bx, y) {                     // around it
  const n = s.n;
  if (s.val[C_PHONES] > 0.9) for (let i = 0; i < 4; i++) {   // the music comes out of both ears
    const q = (n + i * 11) % 44, right = i & 1, X = bx + (right ? 14 + tr(q / 5) : -18 - tr(q / 5)) + (tr(q / 7) & 1), Y = y + 7 - tr(q * 2 / 5);
    if (q > 2 && q < 38) (i & 2 ? WM_TWO : WW_NOTE).forEach((bits, r) => { for (let c = 0; c < 5; c++) if (bits >> c & 1) wwDot(X + c, Y + r, WM_NOTES[tr((n + i * 11) / 44) % 2 * 2 + right]); });
  }
  if (s.fire > 0.05) for (let i = 0; i < 14; i++) {   // fireflies, each blinking in its own time
    const t = n * 0.03 + i * 2.4, p = wwClamp(0.35 + 1.5 * Math.sin(t * 1.7 + i)) * s.fire;
    const X = bx - 45 + i * 7 + wwRound(6 * Math.sin(t * 0.9 + i)), Y = 37 + wwRound(13 * Math.sin(t * 0.63 + i * 1.9));
    if (p < 0.08 || (X >= 0 && X < W && wwTopRow[X] <= Y + 1)) continue;   // (not in front of the buddy)
    if (p > 0.5) for (const e of [-1, 1]) { wwDot(X + e, Y, mixC(0, 0x78BE14, p)); wwDot(X, Y + e, mixC(0, 0x78BE14, p)); }
    wwDot(X, Y, mixC(0, 0xE6FF50, p));
  }
}
