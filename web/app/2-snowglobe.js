// Snow globe: a JS copy of snowGlobe in effects.ino (the card draws the scene once, then moves ~200 flakes).
// On the Waveshare board a shake (QMI8658) stirs the snow up and it settles again; here a click on the preview shakes it.
const SGN = 200, SG_CY = 41, SG_RX = 61, SG_RY = 40.5;
const sgGround = (x) => tr(45 + 2.0 * Math.sin(x * 0.055 + 0.6) + 1.4 * Math.sin(x * 0.16 + 2.1));
const sgBack = (x) => tr(40 + 3 * Math.sin(x * 0.04 + 2.3) + 1.5 * Math.sin(x * 0.11));
function sgRows() {                      // glass dome: an ellipse on top, straight sides below y 41
  const L = [], R = [];
  for (let y = 0; y < H; y++) {
    let hw = -1;
    if (y <= SG_CY) { const dy = (y + 0.5 - SG_CY) / SG_RY; hw = SG_RX * Math.sqrt(1 - dy * dy); } else if (y <= 52) hw = SG_RX;
    L[y] = hw < 0 ? 1 : Math.ceil(64 - hw); R[y] = hw < 0 ? 0 : Math.floor(64 + hw) - 1;
  }
  const top = []; for (let x = 0; x < W; x++) { top[x] = 99; for (let y = 0; y <= 52; y++) if (x >= L[y] && x <= R[y]) { top[x] = y; break; } }
  return { L, R, top };
}
function sgScene() {
  const bg = new Uint8Array(W * H * 3), g = sgRows(), { L, R } = g;
  let seed = 12345; const lcg = (n) => { seed = (Math.imul(seed, 1103515245) + 12345) & 0x7fffffff; return (seed >> 8) % n; };
  const set = (x, y, r, gg, b) => { if (x < 0 || y < 0 || x >= W || y >= H) return; const i = (y * W + x) * 3; bg[i] = r; bg[i + 1] = gg; bg[i + 2] = b; };
  const add = (x, y, r, gg, b, v) => { if (x < 0 || y < 0 || x >= W || y >= H) return; const i = (y * W + x) * 3; bg[i] = Math.min(255, bg[i] + r * v / 255); bg[i + 1] = Math.min(255, bg[i + 1] + gg * v / 255); bg[i + 2] = Math.min(255, bg[i + 2] + b * v / 255); };
  const inside = (x, y) => y >= 0 && y < H && x >= L[y] && x <= R[y];
  const fill = (x0, x1, y, c) => { for (let x = x0; x <= x1; x++) if (inside(x, y)) set(x, y, c[0], c[1], c[2]); };
  for (let y = 0; y <= 52; y++) for (let x = L[y]; x <= R[y]; x++) {            // night sky
    const t = Math.pow(Math.min(1, y / 46), 1.4);
    set(x, y, 8 + 50 * t, 12 + 64 * t, 44 + 80 * t);
  }
  for (let i = 0; i < 38; i++) { const x = lcg(W), y = lcg(34), v = 110 + lcg(146); if (inside(x, y)) { add(x, y, 220, 230, 255, v); if (i < 4) { add(x - 1, y, 200, 220, 255, v / 3); add(x + 1, y, 200, 220, 255, v / 3); add(x, y - 1, 200, 220, 255, v / 3); add(x, y + 1, 200, 220, 255, v / 3); } } }
  for (let dy = -12; dy <= 12; dy++) for (let dx = -12; dx <= 12; dx++) {         // moon
    const d = Math.hypot(dx, dy), x = 92 + dx, y = 14 + dy; if (!inside(x, y)) continue;
    if (d <= 4.6) { let k = dx + dy > 3 ? 0.9 : 1; if (Math.hypot(dx + 1.4, dy + 1.2) < 1.2 || Math.hypot(dx - 1.6, dy - 1.4) < 1.0) k *= 0.88; set(x, y, 252 * k, 248 * k, 226 * k); }
    else if (d < 12) add(x, y, 90, 120, 190, 120 * Math.pow(1 - d / 12, 2));
  }
  for (let x = 0; x < W; x++) for (let y = sgBack(x); y <= 52; y++) if (inside(x, y)) { const t = Math.min(1, (y - sgBack(x)) / 8); set(x, y, 122 - 14 * t, 144 - 14 * t, 200 - 10 * t); }   // far hill
  for (let x = 0; x < W; x++) for (let y = sgGround(x); y <= 52; y++) if (inside(x, y)) {                    // snow in front
    const t = (y - sgGround(x)) / 9; set(x, y, 232 - 82 * t, 240 - 70 * t, 255 - 33 * t);
    if (lcg(22) === 0) set(x, y, 255, 255, 255);
  }
  const tree = (cx, by, h) => {
    set(cx, by, 84, 50, 30); set(cx + 1, by, 84, 50, 30); set(cx, by - 1, 84, 50, 30); set(cx + 1, by - 1, 84, 50, 30);
    for (let k = 0; k < 3; k++) {
      const yt = by - 1 - h + tr(k * h * 0.27), th = tr(h * 0.42), wk = h * 0.15 * (k + 1.5);
      for (let r = 0; r < th; r++) {
        const hw = tr((r + 1) / th * wk), y = yt + r;
        for (let x = cx - hw; x <= cx + 1 + hw; x++) { if (!inside(x, y)) continue; const lit = x > cx; set(x, y, lit ? 26 : 12, lit ? 104 : 60, lit ? 62 : 40); }
        if (r < 2) fill(cx - hw, cx + 1 + hw, y, [236, 245, 255]);
        else if (r === th - 1) for (let x = cx - hw; x <= cx + 1 + hw; x += 3) if (inside(x, y)) set(x, y, 236, 245, 255);
      }
    }
  };
  const house = (x0, by) => {
    for (let y = by - 10; y < by; y++) fill(x0, x0 + 23, y, y & 1 ? [150, 88, 52] : [128, 72, 42]);
    for (let r = 0; r < 9; r++) { const hw = 3 + tr(12 * (r + 1) / 9), y = by - 19 + r; fill(x0 + 12 - hw, x0 + 11 + hw, y, r === 8 ? [70, 44, 40] : [238, 245, 255]); if (r < 8) { fill(x0 + 12 - hw, x0 + 12 - hw + 1, y, [196, 212, 240]); } }
    for (let x = x0 - 2; x <= x0 + 25; x += 3) set(x, by - 10, 236, 245, 255);          // icicles under the eaves
    for (let y = by - 17; y < by - 11; y++) fill(x0 + 17, x0 + 19, y, [122, 62, 48]);   // chimney
    fill(x0 + 16, x0 + 20, by - 18, [240, 246, 255]);
    for (const wx of [x0 + 3, x0 + 16]) {                                                // windows, lit
      for (let y = 0; y < 4; y++) for (let x = 0; x < 4; x++) set(wx + x, by - 8 + y, x === 1 || y === 1 ? 120 : 255, x === 1 || y === 1 ? 70 : 208, x === 1 || y === 1 ? 30 : 100);
      for (let dy = -6; dy <= 6; dy++) for (let dx = -7; dx <= 7; dx++) { const d = Math.hypot(dx, dy); if (d < 7 && inside(wx + 2 + dx, by - 6 + dy)) add(wx + 2 + dx, by - 6 + dy, 255, 150, 40, 70 * Math.pow(1 - d / 7, 2)); }
      for (let dy = 0; dy < 5; dy++) for (let dx = -2; dx <= 5; dx++) add(wx + dx, by + dy, 255, 170, 60, Math.max(0, 55 - dy * 11 - Math.abs(dx - 1.5) * 6));   // light on the snow
    }
    for (let y = by - 6; y < by; y++) fill(x0 + 10, x0 + 12, y, [86, 48, 30]);        // door
    set(x0 + 12, by - 3, 230, 190, 80);
  };
  const snowman = (cx, by) => {
    const ball = (bx, byy, r) => { for (let dy = -tr(r) - 1; dy <= tr(r) + 1; dy++) for (let dx = -tr(r) - 1; dx <= tr(r) + 1; dx++) if (Math.hypot(dx, dy) <= r) { const s = dx < -r * 0.3 || dy > r * 0.5 ? 0.78 : 1; set(bx + dx, byy + dy, 246 * s, 250 * s, 255 * s); } };
    ball(cx, by - 4, 4.5); ball(cx, by - 10, 3.4); ball(cx, by - 15, 2.6);
    set(cx - 1, by - 16, 20, 20, 30); set(cx + 1, by - 16, 20, 20, 30); set(cx + 1, by - 15, 255, 130, 20); set(cx + 2, by - 15, 255, 130, 20);
    for (let x = cx - 3; x <= cx + 3; x++) set(x, by - 12, 220, 30, 40);               // scarf
    set(cx + 2, by - 11, 220, 30, 40); set(cx + 2, by - 10, 220, 30, 40);
    for (let x = cx - 2; x <= cx + 2; x++) set(x, by - 18, 24, 24, 32);                // hat
    for (let x = cx - 1; x <= cx + 1; x++) { set(x, by - 19, 24, 24, 32); set(x, by - 20, 24, 24, 32); }
    set(cx, by - 10, 20, 20, 30); set(cx, by - 8, 20, 20, 30);
    for (let i = 1; i <= 4; i++) { set(cx - 3 - i, by - 10 - i, 96, 60, 30); set(cx + 3 + i, by - 10 - i, 96, 60, 30); }
  };
  tree(10, sgGround(10) + 2, 11); house(22, sgGround(34) + 3); tree(56, sgGround(56) + 2, 9);
  snowman(70, sgGround(70) + 1); tree(88, sgGround(88) + 3, 22); tree(101, sgGround(101) + 3, 17); tree(112, sgGround(112) + 3, 12);
  for (let y = 0; y <= 52; y++) for (let x = L[y]; x <= R[y]; x++) {                  // glass: darker, bluer rim, shadow at the foot
    const xr = (x + 0.5 - 64) / SG_RX, yr = y <= SG_CY ? (y + 0.5 - SG_CY) / SG_RY : 0, r2 = xr * xr + yr * yr, i = (y * W + x) * 3;
    let k = r2 > 0.8 ? Math.min(1, (r2 - 0.8) / 0.2) * 0.6 : 0; if (y >= 50) k = Math.max(k, (y - 49) * 0.12);
    bg[i] += (16 - bg[i]) * k; bg[i + 1] += (30 - bg[i + 1]) * k; bg[i + 2] += (64 - bg[i + 2]) * k;
    if (r2 > 0.93 && y <= SG_CY || (x === L[y] || x === R[y]) && y > SG_CY) add(x, y, 60, 100, 170, 120);
  }
  for (let a = 195; a <= 258; a += 1.5) for (const f of [0.84, 0.865]) add(tr(64 + f * SG_RX * Math.cos(a * Math.PI / 180)), tr(SG_CY + f * SG_RY * Math.sin(a * Math.PI / 180)), 255, 255, 255, 75 - Math.abs(a - 226) * 0.9);
  for (let a = 20; a <= 48; a += 2) add(tr(64 + 0.86 * SG_RX * Math.cos(a * Math.PI / 180)), tr(SG_CY + 0.86 * SG_RY * Math.sin(a * Math.PI / 180)), 200, 225, 255, 45);
  for (let x = 2; x < 126; x++) { const hw = 62 + 0.04 * 0; if (Math.abs(x - 63.5) <= hw) set(x, 53, 205, 160, 66); }     // brass collar
  const wood = [[196, 128, 60], [150, 92, 44], [126, 76, 36], [120, 72, 34], [116, 68, 32], [112, 66, 30], [108, 62, 28], [96, 56, 26], [66, 38, 18], [40, 22, 10]];
  for (let y = 54; y < H; y++) for (let x = 0; x < W; x++) {
    const hw = 62 + (y - 54) * 0.2; if (Math.abs(x - 63.5) > hw) continue;
    const e = Math.pow(Math.abs(x - 63.5) / 64, 3), n = Math.sin(x * 0.9 + y * 3.1) * 6 + ((x * 7 + y * 13) & 7), c = wood[y - 54], k = 1 - 0.3 * e;
    set(x, y, (c[0] + n) * k, (c[1] + n * 0.7) * k, (c[2] + n * 0.4) * k);
  }
  for (let y = 57; y <= 60; y++) for (let x = 51; x <= 76; x++) set(x, y, y === 57 || y === 60 || x === 51 || x === 76 ? 150 : 214, y === 57 || y === 60 || x === 51 || x === 76 ? 106 : 170, y === 57 || y === 60 || x === 51 || x === 76 ? 34 : 74);
  for (let x = 53; x <= 74; x++) { if (lcg(3)) set(x, 58, 140, 98, 30); if (lcg(3)) set(x, 59, 140, 98, 30); }
  return { bg, L, R, top: g.top };
}
function sgNew() {
  const sc = sgScene(), fl = [], ph = new Uint8Array(W);
  for (let i = 0; i < SGN; i++) {
    let x = 0, y = 0;
    do { x = rand(W); y = sc.top[x] + rand(52); } while (y > 52 || x < sc.L[y] || x > sc.R[y]);
    const big = i % 7 === 0;
    fl.push({ x, y, vx: 0, vy: 0, fs: big ? 0.40 : 0.16 + rand(16) / 100, bri: big ? 255 : 130 + rand(110), big, rest: false });
  }
  const sg = { sc, fl, ph, turb: 0, agit: 0, t: 0, chime: 0 };
  for (const f of fl) { f.y = sgGround(tr(f.x)) - 1; f.rest = true; }        // starts settled; the intro stirs it up
  return sg;
}
function sgShake(sg, a) { sg.agit = Math.max(sg.agit, a); }
function sgStep(sg, d) {
  const { sc, fl, ph } = sg, f0 = sg.t++;
  if (f0 === 15 || (f0 > 15 && f0 % 420 === 0)) sgShake(sg, 2.2);              // preview: no IMU, so stir by itself now and then
  sg.agit *= 0.88;
  const a = sg.agit, s = Math.min(1, Math.max(0, (a - 0.3) / 2.5));
  if (a > 0.45) sg.turb = Math.max(sg.turb, Math.min(1.6, 0.35 + 0.6 * a));
  sg.turb *= 0.985;
  const tb = sg.turb, sway = Math.sin(f0 * 0.045);
  for (const f of fl) {
    if (f.rest) {
      if (s > 0 && Math.random() < s * 0.6) { f.rest = false; const x = tr(f.x); if (ph[x]) ph[x]--; f.vy = -(0.4 + 1.2 * s) * (0.3 + 0.7 * Math.random()); f.vx = (Math.random() - 0.5) * 1.6 * s; }
      continue;
    }
    if (s > 0) { f.vy -= s * 0.35 * Math.random(); f.vx += (Math.random() - 0.5) * s * 0.8; }
    f.vy += (f.fs - f.vy) * 0.05; f.vx -= f.vx * 0.05;
    if (tb > 0.02) { f.vx += tb * (Math.random() - 0.5) * 0.35; f.vy += tb * (Math.random() - 0.5) * 0.25; if (tb > 0.4) f.vy -= (tb - 0.4) * 0.05; }
    f.vx += sway * 0.012 * (f.fs + 0.5);
    f.x += f.vx; f.y += f.vy;
    let xi = Math.min(W - 1, Math.max(0, tr(f.x)));
    const yi = Math.min(52, Math.max(0, tr(f.y)));
    if (f.x < sc.L[yi]) { f.x = sc.L[yi]; f.vx = Math.abs(f.vx) * 0.5; } else if (f.x > sc.R[yi] + 0.99) { f.x = sc.R[yi] + 0.99; f.vx = -Math.abs(f.vx) * 0.5; }
    xi = Math.min(W - 1, Math.max(0, tr(f.x)));
    if (f.y < sc.top[xi]) { f.y = sc.top[xi]; f.vy = Math.abs(f.vy) * 0.4; }
    const gl = sgGround(xi) - 1 - tr(ph[xi] / 3);
    if (f.y >= gl) { f.y = gl; f.rest = true; f.vx = f.vy = 0; if (ph[xi] < 24) ph[xi]++; }
  }
  if (!d) return;
  for (let i = 0; i < W * H; i++) { d[i * 4] = sc.bg[i * 3]; d[i * 4 + 1] = sc.bg[i * 3 + 1]; d[i * 4 + 2] = sc.bg[i * 3 + 2]; }
  const add = (x, y, r, g, b, v) => { if (x < 0 || y < 0 || x >= W || y >= H) return; const i = (y * W + x) * 4; d[i] = Math.min(255, d[i] + r * v / 255); d[i + 1] = Math.min(255, d[i + 1] + g * v / 255); d[i + 2] = Math.min(255, d[i + 2] + b * v / 255); };
  const wv = 24 + 16 * Math.sin(f0 * 0.11) + 8 * Math.sin(f0 * 0.37);              // flickering window light, rising smoke
  for (const wx of [25, 38]) for (let y = 0; y < 4; y++) for (let x = 0; x < 4; x++) if (x !== 1 && y !== 1) add(wx + x, sgGround(34) + 3 - 8 + y, 255, 150, 40, wv);
  for (let k = 0; k < 4; k++) { const t = (f0 * 0.35 + k * 12) % 48, v = 70 * (1 - t / 48); add(tr(40 + Math.sin(t * 0.15 + k) * t * 0.1), tr(sgGround(34) + 3 - 19 - t * 0.35), 170, 180, 205, v); }
  for (const f of fl) {
    const x = tr(f.x), y = tr(f.y), v = f.bri;
    add(x, y, 235, 242, 255, v);
    if (f.big) { add(x + 1, y, 235, 242, 255, v * 0.35); add(x, y + 1, 235, 242, 255, v * 0.35); }
  }
}
let sgLive = null;                                   // the globe on the preview right now
$('big').addEventListener('click', () => { if (sgLive) sgShake(sgLive, 2.2); });
