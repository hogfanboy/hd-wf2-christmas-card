# Weather buddy sprites: renders each pose of the modern buddy (shaded, anti-aliased, 8x supersampled) and writes
# firmware/pocket_jumbotron/bud_sprites.h (one shared 255-colour RGBA palette, run-length coded poses).
# The firmware (buddy.ino) scales, squashes and moves these poses and draws the small live bits (rain, flakes,
# breath, sweat, sparkles) itself. Usage: python3 tools/make-buddy.py [preview.png]
import math, os, sys, numpy as np
from PIL import Image

SS = 8; RW, RH = 48, 64
ys, xs = np.mgrid[0:RH * SS, 0:RW * SS].astype(np.float32)
X = (xs + 0.5) / SS; Y = (ys + 0.5) / SS
Lv = np.array([-0.5, -0.72, 0.48]); Lv /= np.linalg.norm(Lv)
Hv = Lv + np.array([0, 0, 1.]); Hv /= np.linalg.norm(Hv)
# golden body: bright on LEDs and never red (the panel turns dark orange shading red); amber shadow, warm white shine
ORANGE = np.array([1.0, 0.80, 0.22]); SHADOW = np.array([0.72, 0.44, 0.10]); HI = np.array([1.0, 0.97, 0.82])
Z = 0.625   # poses are drawn at this size (48 x 64 box -> 30 x 40), supersampled, for crisp small sprites
TEAL = np.array([0.05, 0.78, 0.72]); TEALD = np.array([0.0, 0.30, 0.38]); CREAM = np.array([1.0, 0.95, 0.85])
EYE = np.array([0.07, 0.05, 0.16]); MOUTH_IN = np.array([0.45, 0.06, 0.12]); TONGUE = np.array([1.0, 0.42, 0.52])
BX, BOT, RX, RY = 24.0, 50.5, 12.6, 13.4
CY = BOT - RY

def clamp(x, a=0., b=1.): return np.clip(x, a, b)
def gauss(cx, cy, s): return np.exp(-((X - cx) ** 2 + (Y - cy) ** 2) / (2 * s * s))

class Layer:
    def __init__(s): s.c = np.zeros((RH * SS, RW * SS, 3), np.float32); s.a = np.zeros((RH * SS, RW * SS), np.float32)
    def over(s, c, al):
        al = np.clip(np.asarray(al, np.float32), 0, 1)
        if al.ndim == 0: al = np.full(s.a.shape, float(al), np.float32)
        c = np.asarray(c, np.float32)
        s.c = s.c * (1 - al[..., None]) + (c * al[..., None] if c.ndim == 3 else c[None, None, :] * al[..., None])
        s.a = s.a + (1 - s.a) * al

def shade(u, v, base, dark, spec=0.55, rimc=(0.45, 0.7, 1.0), rim=0.7):
    nz = np.sqrt(np.clip(1 - u * u - v * v, 0, 1)); n = np.stack([u, v, nz], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True) + 1e-6
    dif = np.clip(n @ Lv, 0, 1)[..., None]
    c = dark + (base - dark) * (0.4 + 0.6 * dif)
    c = c + (HI - c) * np.clip(n @ Hv, 0, 1)[..., None] ** 14 * spec
    rl = ((1 - nz) ** 2.2 * np.clip(0.3 + 0.8 * u + 0.3 * v, 0, 1))[..., None]
    return c + np.asarray(rimc) * rl * rim

U = (X - BX) / RX; V = (Y - CY) / RY
PW = np.where(V > 0, 2.35, 2.0)
R = (np.abs(U) ** PW + np.abs(V) ** PW) ** (1 / PW)
INB = (R < 1).astype(np.float32)

def body(L, cheek=(1.0, 0.45, 0.5), cheek_a=0.55):
    L.over(shade(U * 0.95, V * 0.95, ORANGE, SHADOW), INB)
    for sgn in (-1, 1):
        L.over(np.array(cheek), gauss(BX + sgn * 0.62 * RX, CY + 0.12 * RY, 1.5) * cheek_a * INB)

def eye_pos(sgn, lx=0., ly=0.): return BX + sgn * 0.37 * RX + lx, CY - 0.14 * RY + ly

def eyes(L, kind='open', lx=0., ly=0., which=(-1, 1)):
    for sgn in which:
        ex, ey = eye_pos(sgn, lx, ly)
        k = kind if isinstance(kind, str) else kind[0 if sgn < 0 else 1]
        if k in ('open', 'droopy', 'wide'):
            erx, ery = (2.25, 3.2) if k != 'wide' else (2.5, 3.5)
            e = (((X - ex) / erx) ** 2 + ((Y - ey) / ery) ** 2) < 1
            if k == 'droopy': e = e & (Y > ey - 0.15 * ery)
            ec = EYE + np.array([0.10, 0.12, 0.30]) * np.clip((Y - ey) / ery, 0, 1)[..., None]
            L.over(ec, e.astype(np.float32))
            for ox, oy, rr in ((-0.8, -1.2 if k != 'droopy' else -0.2, 1.05), (0.8, 1.2, 0.55)):
                cl = ((X - (ex + ox)) ** 2 + (Y - (ey + oy)) ** 2) < rr ** 2
                L.over(np.array([1, 1, 1.]), (cl & e).astype(np.float32))
            if k == 'droopy':   # heavy lid line
                lid = (np.abs(Y - (ey - 0.15 * ery)) < 0.7) & (np.abs(X - ex) < erx * 1.05)
                L.over(SHADOW * 0.8, lid.astype(np.float32))
        elif k == 'blink':
            m = (np.abs(Y - (ey + 0.6 + 0.35 * ((X - ex) / 2.2) ** 2 * -1)) < 0.8) & (np.abs(X - ex) < 2.3)
            L.over(EYE, m.astype(np.float32))
        elif k == 'happy':      # ^ shapes
            dd = np.hypot(X - ex, Y - (ey + 1.4)); m = (np.abs(dd - 2.1) < 0.8) & (Y < ey + 1.1)
            L.over(EYE, m.astype(np.float32))

def mouth(L, kind='smile'):
    mx, my = BX, CY + 0.24 * RY
    if kind == 'smile':
        dd = np.hypot(X - mx, Y - (my - 2.0)); m = (np.abs(dd - 2.1) < 0.8) & (Y > my - 0.6)
        L.over(EYE, m.astype(np.float32) * INB)
    elif kind == 'wavy':
        m = (np.abs(Y - (my + 0.5 * np.sin((X - mx) * 2.4))) < 0.8) & (np.abs(X - mx) < 2.5)
        L.over(EYE, m.astype(np.float32) * INB)
    elif kind == 'o':
        m = ((X - mx) / 1.15) ** 2 + ((Y - my) / 1.4) ** 2 < 1
        L.over(EYE, m.astype(np.float32) * INB)
    elif kind in ('grin', 'tongue', 'pant'):
        w, h = (3.2, 2.6) if kind == 'grin' else (2.4, 2.2)
        top = my - 0.8
        m = (Y > top) & (((X - mx) / w) ** 2 + ((Y - top) / h) ** 2 < 1)
        L.over(MOUTH_IN, m.astype(np.float32))
        tg = m & (((X - mx) / (w * 0.7)) ** 2 + ((Y - (top + h)) / (h * 0.6)) ** 2 < 1)
        L.over(TONGUE, tg.astype(np.float32))
        if kind in ('tongue', 'pant'):   # tongue sticks out below the mouth
            tc = (((X - mx) / 1.5) ** 2 + ((Y - (top + h + 0.6)) / 1.7) ** 2 < 1) & (Y > top + h * 0.6)
            L.over(shade((X - mx) / 1.6, (Y - top - h - 0.6) / 2, TONGUE, np.array([0.6, 0.1, 0.2]), spec=0.5), tc.astype(np.float32))
            ln = (np.abs(X - mx) < 0.3) & (Y > top + h) & (Y < top + h + 1.6)
            L.over(np.array([0.7, 0.15, 0.25]), ln.astype(np.float32) * 0.7)

def earmuffs(L, behind):
    if behind:
        hb = (np.abs(R - 1.0) < 0.085) & (V < -0.05)
        L.over(shade(U, V, TEAL, TEALD, spec=0.4), hb.astype(np.float32))
    else:
        for sgn in (-1, 1):
            ox, oy = BX + sgn * 0.98 * RX, CY - 0.12 * RY; pr = 3.4
            pm = ((X - ox) / (pr * 0.85)) ** 2 + ((Y - oy) / pr) ** 2 < 1
            L.over(shade((X - ox) / pr * 0.9, (Y - oy) / pr * 0.9, CREAM, np.array([0.45, 0.5, 0.7]), spec=0.25), pm.astype(np.float32))

def scarf(L, col=TEAL, dark=TEALD, tail=True):
    vc = 0.60 - 0.12 * U * U
    band = (np.abs(V - vc) < 0.16) & (R < 1.08)
    knit = 0.86 + 0.14 * np.cos(2 * np.pi * ((X - BX) + (Y - CY) * 0.6) / 1.7)[..., None]
    L.over(shade(U, (V - 0.25), col, dark, spec=0.3) * knit, band.astype(np.float32))
    if tail:
        tx0, ty0 = BX - 0.45 * RX, CY + 0.62 * RY; ang = 0.12
        lx = X - tx0; ly = Y - ty0; ca, sa = math.cos(ang), math.sin(ang)
        qx = ca * lx + sa * ly; qy = -sa * lx + ca * ly
        tl = min(5.2, BOT + 1.5 - ty0)
        t = (qy > 0) & (qy < tl) & (np.abs(qx + 0.2 * qy) < 1.6)
        L.over(shade(np.clip(qx / 3, -1, 1), np.zeros_like(qx), col, dark, spec=0.2) * 0.9, t.astype(np.float32))
        L.over(CREAM * 0.9, ((qy >= tl - 1.0) & t).astype(np.float32))

def beanie(L):
    PINK = np.array([0.95, 0.25, 0.45]); PINKD = np.array([0.35, 0.03, 0.18])
    cap = (R < 1.05) & (V < -0.44 + 0.06 * U * U)
    knit = 0.88 + 0.12 * np.cos(2 * np.pi * (X - BX) / 1.6)[..., None]
    L.over(shade(U, V, PINK, PINKD, spec=0.3) * knit, cap.astype(np.float32))
    band = (R < 1.09) & (np.abs(V - (-0.47 + 0.06 * U * U)) < 0.11)
    L.over(shade(U, V, CREAM, np.array([0.5, 0.45, 0.6]), spec=0.25), band.astype(np.float32))
    px, py, pr = BX + 1.0, CY - RY - 1.2, 3.0
    pm = ((X - px) ** 2 + (Y - py) ** 2) < pr ** 2
    fuzz = 0.9 + 0.1 * np.sin(X * 7.1) * np.sin(Y * 6.3)
    L.over(shade((X - px) / pr, (Y - py) / pr, CREAM, np.array([0.5, 0.5, 0.7]), spec=0.2) * fuzz[..., None], pm.astype(np.float32))

def sunglasses(L, dy=0.):
    FR = np.array([0.06, 0.04, 0.10])
    for sgn in (-1, 1):
        ex, ey = eye_pos(sgn); ey += dy + 0.3
        w, h = 3.1, 2.5
        d = np.maximum(np.abs(X - ex) / w, np.abs(Y - ey) / h)
        rr = (np.abs((X - ex) / w) ** 3 + np.abs((Y - ey) / h) ** 3) ** (1 / 3)
        fr = rr < 1.18
        L.over(FR, fr.astype(np.float32))
        lens = rr < 1.0
        g = np.clip((Y - (ey - h)) / (2 * h), 0, 1)[..., None]
        lc = np.array([0.10, 0.06, 0.25]) * (1 - g) + np.array([0.55, 0.15, 0.55]) * g
        L.over(lc, lens.astype(np.float32))
        st = lens & (np.abs((X - ex) + (Y - ey) * 0.9 + 0.8) < 0.55)
        L.over(np.array([1, 1, 1.]), st.astype(np.float32) * 0.75)
        st2 = lens & (np.abs((X - ex) + (Y - ey) * 0.9 + 2.2) < 0.3)
        L.over(np.array([1, 1, 1.]), st2.astype(np.float32) * 0.5)
        arm = (np.abs(Y - (ey - 1.2)) < 0.7) & (sgn * (X - ex) > w) & (R < 0.99)
        L.over(FR, arm.astype(np.float32))
    ey = eye_pos(1)[1] + dy + 0.3
    br = (np.abs(X - BX) < 1.6) & (np.abs(Y - (ey - 0.9)) < 0.7)
    L.over(FR, br.astype(np.float32))

def umbrella(L):
    cx, cy, rx, ry = 26.0, 21.5, 21.0, 13.5
    YEL = np.array([1.0, 0.82, 0.12]); YELD = np.array([0.62, 0.25, 0.02]); RED = np.array([1.0, 0.33, 0.22]); REDD = np.array([0.5, 0.05, 0.08])
    # shaft from the canopy down to the hand on the right side of the body
    sx = 34.6
    sh = (np.abs(X - sx) < 0.8) & (Y > cy - 2) & (Y < CY + 0.45 * RY)
    L.over(np.array([0.35, 0.3, 0.4]), sh.astype(np.float32))
    hk = np.hypot(X - (sx - 1.6), Y - (CY + 0.45 * RY)); hook = (np.abs(hk - 1.6) < 0.5) & (Y > CY + 0.45 * RY)
    L.over(np.array([0.55, 0.2, 0.1]), hook.astype(np.float32))
    u = (X - cx) / rx; v = (Y - cy) / ry
    seg = np.floor((X - (cx - rx)) / (2 * rx / 6))
    edge = cy - 1.3 * np.abs(np.sin(np.pi * (X - (cx - rx)) / (2 * rx / 6)))
    can = (u * u + v * v < 1) & (Y < edge + 0.01)
    stripe = (seg % 2 == 0)[..., None]
    c = np.where(stripe, shade(u, v * 1.4 - 0.2, TEAL, TEALD, spec=0.6), shade(u, v * 1.4 - 0.2, CREAM, np.array([0.45, 0.5, 0.7]), spec=0.5))
    L.over(c, can.astype(np.float32))
    tip = (np.abs(X - cx) < 0.5) & (Y > cy - ry - 2) & (Y < cy - ry + 0.5)
    L.over(np.array([0.35, 0.3, 0.4]), tip.astype(np.float32))
    # little hand holding the shaft
    hm = ((X - (sx - 0.2)) ** 2 / 2.0 ** 2 + (Y - (CY + 0.28 * RY)) ** 2 / 1.7 ** 2) < 1
    L.over(shade((X - sx) / 2, (Y - CY - 0.28 * RY) / 1.7, ORANGE, SHADOW), hm.astype(np.float32))

def popsicle(L):
    px, py, w, h = 41.0, 30.5, 3.4, 6.4
    stick = (np.abs(X - px) < 0.75) & (Y > py + h - 1) & (Y < py + h + 4.5)
    L.over(shade((X - px) / 1.0, np.zeros_like(X), np.array([0.95, 0.78, 0.5]), np.array([0.5, 0.3, 0.15]), spec=0.2), stick.astype(np.float32))
    bar = (np.abs(X - px) < w) & (Y < py + h) & (((Y > py - h + w)) | (((X - px) ** 2 + (Y - (py - h + w)) ** 2) < w * w))
    bite = ((X - (px + 2.6)) ** 2 + (Y - (py - h + 1.2)) ** 2) < 2.0 ** 2
    bar = bar & ~bite
    g = np.clip((Y - (py - h)) / (2 * h), 0, 1)[..., None]
    base = np.array([0.35, 0.85, 1.0]) * (1 - g) + np.array([0.95, 0.35, 0.85]) * g
    L.over(shade((X - px) / (w * 1.1), np.zeros_like(X) - 0.2, base, base * 0.35, spec=0.8), bar.astype(np.float32))
    hm = ((X - (px - 0.8)) ** 2 / 2.1 ** 2 + (Y - (py + h + 1.5)) ** 2 / 1.7 ** 2) < 1
    L.over(shade((X - px) / 2, (Y - py - h - 1.5) / 1.7, ORANGE, SHADOW), hm.astype(np.float32))

def cloud(L):
    puffs = ((9, 49.5, 6.0), (18, 45.5, 8.0), (28.5, 46.0, 7.5), (37.5, 49.0, 6.0))
    m = np.zeros_like(X, bool)
    c = np.zeros(X.shape + (3,), np.float32)
    for (px, py, pr) in puffs:
        pm = ((X - px) ** 2 + (Y - py) ** 2) < pr ** 2
        sh = shade((X - px) / pr, (Y - py) / pr, np.array([0.95, 0.96, 1.0]), np.array([0.38, 0.42, 0.62]), spec=0.25, rim=0.3)
        c = np.where((pm & ~m)[..., None], sh, c); m |= pm
    m &= Y < 54
    L.over(c, m.astype(np.float32))

# ---------- poses ----------
def pose(mood, eye='open', mth='smile', lx=0., ly=0.):
    L = Layer()
    if mood == 'cold': earmuffs(L, True)
    if mood == 'rain': umbrella(L)       # behind the body; the hand is drawn again on top below
    body(L, cheek=(1.0, 0.3, 0.3) if mood == 'hot' else (1.0, 0.45, 0.5), cheek_a=0.85 if mood == 'hot' else 0.55)
    if mood == 'sun' and isinstance(eye, str) and eye.startswith('shades'):
        if eye == 'shades_low': eyes(L, 'open', 0, -0.6); sunglasses(L, 2.2)
        else: sunglasses(L)
    else:
        eyes(L, eye, lx, ly)
    mouth(L, mth)
    if mood == 'cold': earmuffs(L, False); scarf(L)
    if mood == 'snow': beanie(L); scarf(L, np.array([0.25, 0.55, 1.0]), np.array([0.05, 0.12, 0.4]))
    if mood == 'hot': popsicle(L)
    if mood == 'rain':
        sx = 34.6
        hm = ((X - (sx - 0.2)) ** 2 / 2.0 ** 2 + (Y - (CY + 0.28 * RY)) ** 2 / 1.7 ** 2) < 1
        L.over(shade((X - sx) / 2, (Y - CY - 0.28 * RY) / 1.7, ORANGE, SHADOW), hm.astype(np.float32))
    return L

POSES = [  # name, builder
    ('COLD_WAVY', lambda: pose('cold', 'open', 'wavy')),
    ('COLD_UP', lambda: pose('cold', 'open', 'wavy', -0.4, -1.0)),
    ('COLD_O', lambda: pose('cold', 'open', 'o')),
    ('COLD_SMILE', lambda: pose('cold', 'open', 'smile')),
    ('COLD_BLINK', lambda: pose('cold', 'blink', 'smile')),
    ('RAIN_UP', lambda: pose('rain', 'open', 'smile', 0.3, -0.9)),
    ('RAIN_HAPPY', lambda: pose('rain', 'happy', 'grin')),
    ('RAIN_BLINK', lambda: pose('rain', 'blink', 'smile')),
    ('SUN_SHADES', lambda: pose('sun', 'shades', 'grin')),
    ('SUN_COOL', lambda: pose('sun', 'shades', 'smile')),
    ('SUN_WINK', lambda: pose('sun', ('happy', 'open'), 'grin')),
    ('CLOUD_LEFT', lambda: pose('cloud', 'open', 'o', -1.0, -0.3)),
    ('CLOUD_RIGHT', lambda: pose('cloud', 'open', 'o', 1.0, -0.3)),
    ('CLOUD_UP', lambda: pose('cloud', 'open', 'smile', 0, -1.0)),
    ('CLOUD_BLINK', lambda: pose('cloud', 'blink', 'smile')),
    ('CLOUD_FRONT', lambda: (lambda L: (cloud(L), L)[1])(Layer())),
    ('HOT_PANT', lambda: pose('hot', 'droopy', 'pant')),
    ('HOT_SHUT', lambda: pose('hot', 'droopy', 'wavy')),
    ('HOT_LICK', lambda: pose('hot', 'happy', 'tongue')),
    ('SNOW_UP', lambda: pose('snow', 'wide', 'o', 0, -1.1)),
    ('SNOW_TONGUE', lambda: pose('snow', 'open', 'tongue', 0, -1.0)),
    ('SNOW_HAPPY', lambda: pose('snow', 'happy', 'grin')),
]

def down(img):
    h, w = img.shape[0] // SS, img.shape[1] // SS
    return img.reshape(h, SS, w, SS, *img.shape[2:]).mean(axis=(1, 3))

def small(c, a):   # area-average the supersampled layer down to Z size
    w, h = round(RW * Z), round(RH * Z)
    def rs(ch): return np.asarray(Image.fromarray(ch.astype(np.float32), 'F').resize((w, h), Image.BOX))
    return np.stack([rs(c[..., i]) for i in range(3)], -1), rs(a)

def kmeans(data, k, iters=25, seed=1):
    rng = np.random.default_rng(seed)
    cent = data[rng.choice(len(data), k, replace=False)].copy()
    for _ in range(iters):
        lab = np.empty(len(data), np.int32)
        for i in range(0, len(data), 4096):
            d = ((data[i:i + 4096, None, :] - cent[None]) ** 2).sum(-1); lab[i:i + 4096] = d.argmin(1)
        for j in range(k):
            m = lab == j
            if m.any(): cent[j] = data[m].mean(0)
            else: cent[j] = data[rng.integers(len(data))]
    return cent, lab

def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out = os.path.join(here, '..', 'firmware', 'pocket_jumbotron', 'bud_sprites.h')
    sprites = []
    for name, fn in POSES:
        L = fn()
        c, a = small(L.c, L.a)
        c = np.clip(c, 0, 1); a = np.clip(a, 0, 1)
        a[a < 1.5 / 255] = 0
        ys_, xs_ = np.nonzero(a)
        y0, y1, x0, x1 = ys_.min(), ys_.max() + 1, xs_.min(), xs_.max() + 1
        sprites.append((name, c[y0:y1, x0:x1], a[y0:y1, x0:x1], x0, y0))
    # shared palette over premultiplied RGBA (weight alpha so edges keep their own entries)
    pix = np.concatenate([np.concatenate([c.reshape(-1, 3), a.reshape(-1, 1)], 1)[a.reshape(-1) > 0] for _, c, a, _, _ in sprites])
    pix_w = pix * np.array([1, 1, 1, 1.6])
    cent, _ = kmeans(pix_w, 255)
    cent /= np.array([1, 1, 1, 1.6])
    pal = np.clip(np.round(cent * 255), 0, 255).astype(int)
    pal[:, :3] = np.minimum(pal[:, :3], pal[:, 3:4])           # premultiplied: rgb <= alpha
    lines = ['// Weather buddy poses, made by tools/make-buddy.py (don\'t edit). Premultiplied RGBA palette (index 0 =',
             '// see-through); each pose is run-length coded rows: byte n < 128 = n+1 palette indices follow, n >= 128 =',
             '// n-127 see-through pixels. ax4/ay4 = the body\'s bottom centre in the pose, in quarter pixels.',
             'static const uint8_t BUD_PAL[256][4] PROGMEM = {{0,0,0,0},']
    lines += ['  ' + ','.join('{%d,%d,%d,%d}' % tuple(p) for p in pal[i:i + 8]) + ',' for i in range(0, 255, 8)]
    lines.append('};')
    total = 1024; prev = []
    for name, c, a, x0, y0 in sprites:
        h, w = a.shape
        q = np.concatenate([c.reshape(-1, 3), a.reshape(-1, 1)], 1) * np.array([1, 1, 1, 1.6])
        d = ((q[:, None, :] - cent[None] * np.array([1, 1, 1, 1.6])) ** 2).sum(-1)
        idx = d.argmin(1) + 1
        idx[a.reshape(-1) == 0] = 0
        rec = pal[idx - 1].astype(float) / 255; rec[idx == 0] = 0
        prev.append((name, rec.reshape(h, w, 4), x0, y0))
        bs = []; i = 0; flat = idx.tolist(); n = len(flat)
        while i < n:
            if flat[i] == 0:
                j = i
                while j < n and flat[j] == 0 and j - i < 128: j += 1
                bs.append(127 + (j - i)); i = j
            else:
                j = i
                while j < n and flat[j] != 0 and j - i < 128: j += 1
                bs.append(j - i - 1); bs += flat[i:j]; i = j
        total += len(bs) + 8
        lines.append('static const uint8_t BUD_%s_D[] PROGMEM = {%s};' % (name, ','.join(map(str, bs))))
    lines.append('struct BudSprite { uint8_t w, h; int16_t ax4, ay4; const uint8_t *d; };')
    lines.append('enum { %s };' % ', '.join('BS_' + s[0] for s in sprites))
    lines.append('static const BudSprite BUD_SPR[] = {')
    for name, c, a, x0, y0 in sprites:
        lines.append('  {%d, %d, %d, %d, BUD_%s_D},' % (a.shape[1], a.shape[0], round((BX * Z - x0) * 4), round((BOT * Z - y0) * 4), name))
    lines.append('};')
    open(out, 'w').write('\n'.join(lines) + '\n')
    print('wrote', out, 'about', total, 'bytes of flash for', len(sprites), 'poses')
    if len(sys.argv) > 1:   # contact sheet at 6x on black
        S = 6; im = Image.new('RGB', (8 * 50 * S, 3 * 66 * S))
        for k, (name, rec, x0, y0) in enumerate(prev):
            col = rec[..., :3] + 0.0 * (1 - rec[..., 3:])
            tile = Image.fromarray((np.clip(col, 0, 1) * 255).astype(np.uint8)).resize((rec.shape[1] * S, rec.shape[0] * S), Image.NEAREST)
            im.paste(tile, ((k % 8) * 50 * S + x0 * S, (k // 8) * 66 * S + y0 * S))
        im.save(sys.argv[1])

main()
