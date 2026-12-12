# Living window, step 2 of 2: pack scene.npz (scene_bake.py) into window.pjw, the file the card relights each frame
# (firmware window.ino). Everything that is slow to compute (the physical sky for each time of day, exposure, sun
# shadows) is baked here; the card only interpolates and lights.
# Usage: PJW_SCENE=<dir>/scene.npz python3 window_pack.py <out.pjw>
import os, sys, math, struct
import numpy as np
import relight_ref as R

OUT = sys.argv[1] if len(sys.argv) > 1 else 'window.pjw'
Z = R.Z
H, W = R.H, R.W
NT = 144                               # time samples over 24 h (every 10 min)
GA, GE = 17, 9                         # sky grid: azimuth x elevation
AZMAX = math.radians(40.0)             # grid covers -40..40 deg azimuth
ELMAX = math.radians(24.0)             # and 0..24 deg elevation, rows spaced el = ELMAX*(k/(GE-1))^2
SKYMAX = 8.0                           # sky values stored as sqrt(v/SKYMAX)*255

def grid_dirs():
    d = np.zeros((GE, GA, 3))
    for k in range(GE):
        el = ELMAX * (k / (GE - 1)) ** 2
        for a in range(GA):
            az = -AZMAX + 2 * AZMAX * a / (GA - 1)
            d[k, a] = [math.sin(az) * math.cos(el), math.sin(el), math.cos(az) * math.cos(el)]
    return d

GD = grid_dirs()
AIRGLOW = np.array([0.0006, 0.0009, 0.0016])

def time_sample(h):
    sun = R.sundir(h); moon = R.moondir(h)
    moonI = 2.2e-5 if moon[1] > 0 else 0.0
    ctx = dict(sun=sun, moon=moon, moonI=moonI)
    sky = R.atmosphere(GD, sun)
    if moon[1] > -0.05: sky = sky + R.atmosphere(GD, moon, I=22 * moonI) * 0.9
    sky = sky + AIRGLOW + R.twilight(GD, sun)
    night = float(R.ss(0.0, -0.15, sun[1]))
    expo = R.ref_expo(ctx, night)
    sunT = R.sun_trans(sun); clT = R.sun_trans(sun, alt=1500.)
    zen = R.atmosphere(np.array([[0, 1, 0.], [0.5, 0.7, 0.5], [-0.5, 0.7, 0.5], [0, 0.6, -0.8]]), sun).mean(0)
    if moon[1] > 0: zen = zen + R.atmosphere(np.array([[0, 1, 0.]]), moon, I=22 * moonI)[0]
    zen = zen + AIRGLOW + R.twilight(np.array([[0, 0.7, 0.7]]), sun)[0]
    hzd = np.array([[0.0, 0.02, 1.0]]); hzd /= np.linalg.norm(hzd)
    hz = R.atmosphere(hzd, sun)[0]
    if moon[1] > -0.05: hz = hz + R.atmosphere(hzd, moon, I=22 * moonI)[0] * 0.9
    hz = (hz + AIRGLOW + R.twilight(hzd, sun)[0]) * 0.9
    sunc = sunT * 22 * 0.06
    disc = sunT * 60 * (1.0 if sun[1] > -0.03 else 0.0)
    clsun = clT * 22 * 0.055
    moonc = moonI * 22 * 0.06 * np.array([0.8, 0.85, 1.0]) * 60
    f = [*sun, *moon, expo, night, 1.0 if moon[1] > -0.04 else 0.0]
    for v in (sunc, disc, clsun, zen, hz, moonc): f += list(v * expo)
    q = np.clip(np.sqrt(np.clip(sky * expo, 0, None) / SKYMAX) * 255 + 0.5, 0, 255).astype(np.uint8)
    return struct.pack('<27f', *f) + q.tobytes()

def octa(n):
    n = n / (abs(n[0]) + abs(n[1]) + abs(n[2]) + 1e-9)
    x, y = n[0], n[2]                            # octahedral around the up axis (+y)
    if n[1] < 0: x, y = (1 - abs(n[2])) * math.copysign(1, n[0]), (1 - abs(n[0])) * math.copysign(1, n[2])
    return int(round((x * 0.5 + 0.5) * 255)), int(round((y * 0.5 + 0.5) * 255))

def dist_q(t): return int(np.clip(round(math.log1p(max(t, 0)) / math.log1p(600) * 255), 0, 255))

def rows():
    cov, wcov, alb, N, T = Z['cov'], Z['wcov'], Z['alb'], Z['N'], Z['T']
    fol, snow, e1, e2, mir = Z['fol'], Z['snow'], Z['e1'], Z['e2'], Z['mir']
    out = []
    for y in range(H):
        b = bytearray()
        for x in range(W):
            c = int(round(cov[y, x] * 15)); w = int(round(wcov[y, x] * 15))
            if c + w > 15: w = 15 - c
            b.append(c << 4 | w)
            if c:
                a = np.sqrt(np.clip(alb[y, x], 0, 1))   # RGB565 of sqrt(albedo)
                v = int(round(a[0] * 31)) << 11 | int(round(a[1] * 63)) << 5 | int(round(a[2] * 31))
                b += struct.pack('<H', v)
                b += bytes(octa(N[y, x]))
                b.append(dist_q(T[y, x]))
                em = 1 if e1[y, x] > 0.25 else 2 if e2[y, x] > 0.25 else 0
                b.append(int(round(min(fol[y, x], 1) * 7)) << 5 | int(round(min(snow[y, x], 1) * 7)) << 2 | em)
            if w:
                if mir[y, x, 2] > 0.5 or mir[y, x, 0] < 0: b += b'\xff\xff'
                else: b += bytes([int(np.clip(round(mir[y, x, 0] * 2), 0, 254)), int(np.clip(round(mir[y, x, 1] * 2), 0, 254))])
        out.append(bytes(b))
    return out

def lit_planes():
    lit, sm = Z['lit'], Z['sm']
    planes = []
    for i in range(lit.shape[0]):
        full = np.zeros((H, W), bool); full[sm] = lit[i] > 0.5
        planes.append(np.packbits(full.reshape(-1), bitorder='little').tobytes())
    return planes

def cloud_tex(n=64, octaves=4, seed=20):
    rng = np.random.RandomState(seed); acc = np.zeros((n, n)); amp = 0.5; tot = 0
    for o in range(octaves):
        L = 4 << o; g = rng.rand(L, L)
        c = np.arange(n) * L / n; i0 = np.floor(c).astype(int); f = c - i0; u = f * f * (3 - 2 * f); i1 = (i0 + 1) % L
        a = g[np.ix_(i0, i0)]; b = g[np.ix_(i0, i1)]; cc = g[np.ix_(i1, i0)]; d = g[np.ix_(i1, i1)]
        U = u[None, :]; V = u[:, None]
        acc += amp * (a + (b - a) * U + (cc - a) * V + (a - b - cc + d) * U * V); tot += amp; amp *= 0.5
    acc /= tot
    return np.clip(acc * 255 + 0.5, 0, 255).astype(np.uint8).tobytes()

def main():
    R.set_season('winter')
    times = [time_sample(24 * i / NT) for i in range(NT)]
    rr = rows(); lp = lit_planes(); ct = cloud_tex()
    vill = R.village()
    su, sv = R.project_pt(np.array([6.85, R.G0 + 0.85 + 0.85 * 0.6 + 0.5, 18.1]))
    S = Z['S']
    HDR = 96
    off_rowlen = HDR; off_rows = off_rowlen + 2 * H
    off_time = off_rows + sum(len(r) for r in rr)
    tsz = len(times[0]); off_lit = off_time + NT * tsz
    off_cloud = off_lit + len(lp) * len(lp[0]); off_vill = off_cloud + len(ct)
    se = R.SEASON
    hdr = struct.pack('<4sHHHHBBHHH', b'PJW2', W, H, NT, len(lp), GA, GE, int(math.isqrt(len(ct))), tsz, len(vill))
    hdr += struct.pack('<10f', AZMAX, ELMAX, SKYMAX, se['rise'], se['set'], float(S[0]), float(S[-1]), su, sv, 4 / 0.011 / int(math.isqrt(len(ct))))
    hdr += struct.pack('<6I', off_rowlen, off_rows, off_time, off_lit, off_cloud, off_vill)
    hdr = hdr.ljust(HDR, b'\0')
    body = b''.join(struct.pack('<H', len(r)) for r in rr) + b''.join(rr) + b''.join(times) + b''.join(lp) + ct
    body += b''.join(struct.pack('<5f', u, v, on, off, kind) for (u, v, on, off, kind) in vill)
    data = hdr + body
    open(OUT, 'wb').write(data)
    print(f'{OUT}: {len(data)} bytes; rows {sum(len(r) for r in rr)}, time {NT}x{tsz}, lit {len(lp)}x{len(lp[0])}, cloud {len(ct)}, village {len(vill)}')

if __name__ == '__main__': main()
