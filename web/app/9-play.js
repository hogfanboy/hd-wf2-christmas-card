// Things for the walking buddy to play with: the preview of the card's xplay.ino, step for step (see the notes there).
// Only for screens that report info play; website copy only, like 8-walk.js.
const [WT_NONE, WT_COFFEE, WT_KITE, WT_BOARD, WT_BUBBLES, WT_ICE, WT_SLED, WT_BALL, WT_BALLOON, WT_ROLL, WT_DUCK, WT_SPARK] = Array(12).keys();   // from WT_BALL: 9-playmore.js
let wpTurn = 0;                                   // which sunny toy is next
const wpOn = () => !!card.play || card.fw === '?';
const wpRides = (s) => s.toyOn === WT_BOARD || s.toyOn === WT_SLED, wpHas = (s, toy) => s.toyOn === toy && s.toyV > 0.95;
const wpLift = (s) => wpRides(s) ? wwRound(s.toyV * (s.toyOn === WT_BOARD ? 4 : 3)) : 0;
const wpNow = (s) => Math.min(12, tr(s.h + 0.5));
function wpPlan(s) {
  const w = s.w, toy = s.toy = Array(13).fill(0), dog = s.dogOn, k = wwF.kind, day = wwF.day;
  s.jump = new Set(); s.star = 0;
  if (!wpOn()) return;
  wmPlan(s);
  const hot = (h) => wwF.t[h] >= (w.F ? 85 : 29), dry = (h) => !(h < 12 && wwIsWet(k[h + 1]));   // (the umbrella needs the hand)
  const fair = (h) => h < 13 && day[h] && k[h] <= K_PARTLY && !toy[h] && dry(h);
  const runs = (len, f) => { for (let h = 0; h < 13;) { const n = len(h); f(h, n); h += Math.max(1, n); } };
  for (let h = 0; h < 13; h++) {
    const clock = (w.hr0 + h) % 24;
    if (!dog && clock >= 6 && clock < 9 && day[h] && !wwIsWet(k[h]) && dry(h)) toy[h] = WT_COFFEE;
    if (k[h] === K_SNOW) toy[h] = wmOn() && wpTurn % 2 ? WT_ROLL : WT_SLED;
  }
  runs((h) => { let n = 0; while (fair(h + n) && hot(h + n) === hot(h)) n++; return n; }, (h, n) => {   // sunny stretches
    if (n < 3 || dog || (!k.slice(h, h + n).includes(K_SUN) && wpTurn % 2)) return;
    toy.fill(hot(h) ? WT_ICE : wmSunny(), h, h + n);
  });
  runs((h) => { let n = 0; while (h + n < 13 && k[h + n] === K_RAIN) n++; return n; }, (h, n) => {      // puddles
    if (n === 1) s.jump.add(h);
    for (let i = 1; i < n; i += 3) s.jump.add(h + i);
  });
  wmPlan2(s, runs);
  runs((h) => { let n = 1; while (h + n < 13 && toy[h + n] === toy[h]) n++; return n; }, (h, n) => {    // a trick in the middle of every ride
    if ((toy[h] === WT_BOARD || toy[h] === WT_SLED) && n > 2) s.jump.add(h + tr(n / 2));
  });
  runs((h) => { let n = 0; while (h + n < 13 && !day[h + n] && k[h + n] <= K_PARTLY && !s.sleep.has(h + n)) n++; return n; }, (h, n) => {
    if (!s.star && n >= 2) s.star = Math.max(1, h + tr((n - 1) / 2));
  });
  toy.forEach((t, h) => { if (t) { s.whistle.delete(h); s.kick.delete(h); s.wave.delete(h); } });
  s.toyOn = toy[0]; s.toyV = 1;
}
function wpNext(s) {                              // one step of 40 ms
  if (wwF.soon || wwF.air) return;
  const want = s.phase === 'leave' || s.phase === 'done' ? s.toy[12] : s.toy[wpNow(s)], now = Math.min(12, tr(s.h));
  if (want === s.toyOn) s.toyV = Math.min(1, s.toyV + 0.07);
  else if ((s.toyV -= 0.09) <= 0) { s.toyV = 0; s.toyOn = want; }
  if (s.phase === 'walk' && s.jump.has(now) && !s.len && !s.hop && (s.sky === K_RAIN || (wpRides(s) && s.toyV === 1))) { s.jump.delete(now); s.hop = 24; }
  if (s.hop === 11) s.hx = s.x;
  if (s.star && !s.starJ && s.phase === 'walk' && s.h >= s.star) s.starJ = 1;
  if (s.starJ && s.starJ < 60) s.starJ++;
}
function wpGone(s) {                              // how much of the ice cream is gone
  let a = wpNow(s), b = a;
  if (s.toy[a] !== WT_ICE) return 1;
  while (a && s.toy[a - 1] === WT_ICE) a--;
  while (b < 12 && s.toy[b + 1] === WT_ICE) b++;
  return wwClamp((s.h - a + 0.5) / (b - a + 1));
}
const wpSips = (s) => wpHas(s, WT_COFFEE) && s.n % 44 >= 26, wpLicks = (s) => wpHas(s, WT_ICE) && s.n % 30 >= 18 && wpGone(s) < 0.85;
function wpFace(s, eyes, mouth) {
  if (s.starJ > 1 && s.starJ < 50) return s.starJ < 28 ? ['EYES_UP', 'OH'] : ['EYES_HAPPY', 'GRIN'];
  if (wpSips(s)) return ['EYES_BLINK', 'SMILE'];
  if (wpHas(s, WT_COFFEE)) return [eyes, 'SMILE'];
  if (wpLicks(s)) return ['EYES_HAPPY', 'PANT'];
  if (wpHas(s, WT_ICE)) return [eyes, 'GRIN'];
  if (wpHas(s, WT_KITE)) return [s.n % 70 < 40 ? 'EYES_UP' : eyes, mouth];
  if (wpHas(s, WT_BUBBLES)) return [eyes, s.n % 48 < 24 ? 'WHISTLE' : 'GRIN'];
  return [eyes, wpRides(s) || (s.toyV > 0.95 && s.toyOn >= WT_BALL && s.toyOn !== WT_DUCK) ? 'GRIN' : mouth];
}
const WP_C = { r: 0xFF2828, R: 0xAA0F14, y: 0xFFDC32, o: 0xFF9614, w: 0xFFFFFF, g: 0xAAB4C8, b: 0x28A0FF, B: 0x1450C8, h: 0xFFC81E, H: 0xDC8C0A, n: 0xC87832, N: 0x7D411E, p: 0xFF6EAA, P: 0xD23C78, t: 0x28DCBE, k: 0x32281E, q: 0xFF7814, Q: 0x7D2D08, W: 0xC8DCFF, s: 0xFFB48C };
const WP_MUG = 'wwwwww..wNNNNwg.rrrrrr.grrrrrr.gwwwwwgg.hhwwwg..Hhh.....', WP_WAND = '..ttt..t...t.t...t.t...t..ttt....g.....g...hhg...Hhh....Hg..', WP_KITE = '....r.......rry.....rrryy...rrrryyy.rrrrryyyy.yyyyrrr...yyyrr.....yyr.......y....';
const WP_ICE = '...ppp.....pwppp....ppppP....ppppP...wwwwwwg..wwwwwwg..wwwwwgg...nNnNn....NnNnN.....nNn....hhNnN....Hhhn......HHn....';
const WP_SLED = '....................rr..rrrrrrrrrrrrrrrrrrrr..r.nnnnnnnnnnnnnnnnnnnnn.r...g....g.....g....g..g..ggggggggggggggggggggg...';
const WP_BOARD = ['t..................tbttttttttttttttttttb.BBBBBBBBBBBBBBBBBB....ywy........ywy......yyy........yyy...', 't..................tbttttttttttttttttttb.BBBBBBBBBBBBBBBBBB....yyy........yyy......yyw........yyw...'];
function wpArt(s, art, w, x, y, from = 0) {
  for (let i = from * w; i < art.length; i++) if (art[i] !== '.') wwPut(x + i % w, y + tr(i / w), art[i] === 'h' ? bpColor(2, WP_C.h) : art[i] === 'H' ? bpColor(3, WP_C.H) : WP_C[art[i]], true, s.light);
}
function wpHand(s, x, y) {                        // in its hand
  if (s.toyV < 0.03) return;
  const q = 1 - s.toyV, dx = bpReach() - wwRound(24 * q), dy = wwRound(18 * q * q - 11 * Math.sin(Math.PI * Math.min(1, q * 1.15)));
  if (s.toyOn === WT_COFFEE) wpArt(s, WP_MUG, 8, x + 19 + dx - (wpSips(s) ? Math.min(5, s.n % 44 - 25, 44 - s.n % 44) : 0), y + 9 + dy);
  else if (s.toyOn === WT_ICE) wpArt(s, WP_ICE, 9, x + 19 + dx - (wpLicks(s) ? 3 : 0), y + 1 + dy, wwRound(wpGone(s) * 7));
  else if (s.toyOn === WT_BUBBLES) wpArt(s, WP_WAND, 6, x + 18 + dx, y + 4 + dy);
  else if (s.toyOn >= WT_BALL) wmHand(s, x, y, dx, dy);
  else if (s.toyOn === WT_KITE) wwPiece(s, 'HAND', x, y + (s.toyV < 0.4 ? 4 : 0));
}
function wpRide(s, x, up) {                       // under its feet
  if (!wpRides(s)) return;
  const back = -wwRound((1 - s.toyV) * 44);
  if (s.toyOn === WT_BOARD) wpArt(s, WP_BOARD[tr(s.n / 3) & 1], 20, x + back, WW_FLOOR - 5 - up);
  else wpArt(s, WP_SLED, 24, x - 1 + back, WW_FLOOR - 5 - up);
}
function wpBehind(s, x, y) {                      // the shooting star, the kite on its string
  const bx = x + 10, t = s.n * 0.04;
  if (!wwPass && s.starJ > 1 && s.starJ < 28) for (let i = 14; i >= 0; i--) {
    const q = s.starJ * 2.6 - i * 1.3, X = wwRound(bx + (bx > 74 ? -1 : 1) * (q - 14)), Y = wwRound(13 + q * 0.28), v = i ? 200 - i * 13 : 255;
    if (q < 0) continue;
    wwDot(X, Y, v << 16 | v << 8 | (i ? tr(v * 3 / 4) : 255));
    if (i < 2) for (const e of [-1, 1]) { wwDot(X + e, Y, 0xFFF0A0); wwDot(X, Y + e, 0xFFF0A0); }
  }
  wmBehind(s, x, y);
  if (s.toyOn !== WT_KITE || s.toyV < 0.1) return;
  const v = wwSmooth(s.toyV), hx = x + 20, hy = y + 3, kx = hx + wwRound(v * (17 + 3 * Math.sin(t * 1.6))), ky = hy + wwRound(v * (17 + 2.5 * Math.sin(t * 2.7) - hy));
  if (wwPass) for (let i = 0; i <= 20; i++) { const u = i / 20; wwDot(wwRound(hx + (kx - hx) * u), wwRound(hy + (ky - hy) * u + 5 * u * (1 - u)), 0xA0AABE); }
  for (let i = 1; i <= 9; i++) {
    const X = kx + 1 + i, Y = ky + 4 + tr(i / 2) + wwRound(1.4 * Math.sin(t * 6 - i * 0.8)), bow = i % 3 === 0;
    wwPut(X, Y, bow ? 0x3CC8FF : 0xFFFFFF, false, 1);
    if (bow) { wwPut(X, Y - 1, 0x3CC8FF, false, 1); wwPut(X, Y + 1, 0x3CC8FF, false, 1); }
  }
  wpArt(s, WP_KITE, 9, kx - 4, ky - 4);
}
function wpExtras(s, bx, y) {                     // steam, bubbles, a drip, snow from the sled, splashes
  const n = s.n;
  if (wpHas(s, WT_COFFEE) && !wpSips(s)) for (let i = 0; i < 2; i++) for (let r = 0; r < 5; r++) if ((tr(n / 3) + r) % 7 < 5) wwDot(bx + 11 + bpReach() + i * 3 + (tr((r + tr(n / 6) + i) / 2) & 1), y + 7 - r, r > 2 ? 0x6E7896 : 0xC8D2E6);
  if (s.toyOn === WT_BUBBLES && s.toyV > 0.9) for (let i = 0; i < 5; i++) {
    const q = (n + i * 24) % 120, r = 1 + (i * 2 + tr(n / 120)) % 3; if (n < q || q > 70) continue;
    const X = bx + 13 + bpReach() + q * 0.75 + 2 * Math.sin(q * 0.12 + i), Y = y + 6 - q * 0.17 + 2 * Math.sin(q * 0.17 + i * 2);
    if (q > 66) { for (let k = 0; k < 6; k++) wwDot(wwRound(X + (r + 2) * Math.cos(k * Math.PI / 3)), wwRound(Y + (r + 2) * Math.sin(k * Math.PI / 3)), 0xBEF0FF); continue; }
    for (let b = -r - 1; b <= r + 1; b++) for (let a = -r - 1; a <= r + 1; a++) {
      const d = a * a + b * b;
      if (d <= r * r + r && d > r * r - r) wwDot(wwRound(X) + a, wwRound(Y) + b, a < 0 && b < 0 ? 0xFFFFFF : [0x5AC8FF, 0xFF8CDC, 0x8CFFC8, 0xFFE678][(a > 0) + 2 * (b > 0)]);
    }
  }
  if (wpHas(s, WT_ICE) && wpGone(s) < 0.8) { const q = n % 40; if (q < 14) wwDot(bx + 15 + bpReach(), y + 9 + tr(q * q / 16), 0xFF6EAA); }
  if (wpHas(s, WT_SLED) && s.hop < 11) for (let i = 0; i < 7; i++) { const q = (n * 2 + i * 5) % 16; wwDot(bx - 12 - q, WW_FLOOR - 1 - tr(q * (0.3 + i * 0.09) * (1 - q / 22)), i & 1 ? 0xFFFFFF : 0xB4C8F0); }
  wmExtras(s, bx, y);
  if (s.sky === K_RAIN) wsSplash(s);
}
