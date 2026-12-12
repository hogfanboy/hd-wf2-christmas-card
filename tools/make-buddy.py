# Weather buddy sprites: hand-placed silhouettes and faces, one character = one LED, each LED shaded like a lit 3D
# shape (light from the top left, a shine, a darker underside, a cool rim) but with hard edges and no scaling, so the
# buddies look round and still stay sharp on the panel. Writes firmware/pocket_jumbotron/bud_sprites.h (palette +
# run-length coded poses); buddy.ino moves the poses by whole LEDs and draws the live bits (rain, flakes, breath,
# sweat, sparkles). Usage: python3 tools/make-buddy.py [preview.png]
import os, sys
import numpy as np

# materials: base, dark (away from the light), shine colour, shine strength
MAT = {
 'Y': ((255, 204, 40), (215, 122, 8), (255, 252, 225), 0.75),     # body gold
 'H': ((255, 204, 40), (215, 122, 8), (255, 252, 225), 0.75),     # hand (same gold, its own shape)
 'T': ((20, 200, 185), (0, 70, 95), (210, 255, 250), 0.6),        # teal
 'C': ((255, 246, 226), (120, 128, 170), (255, 255, 255), 0.4),   # cream / fluff
 'W': ((246, 248, 255), (96, 106, 150), (255, 255, 255), 0.3),    # cloud
 'R': ((245, 40, 50), (110, 0, 25), (255, 200, 200), 0.6),        # red
 'B': ((45, 130, 255), (10, 30, 120), (200, 230, 255), 0.6),      # blue
 'P': ((255, 80, 180), (120, 10, 80), (255, 220, 240), 0.8),      # ice pop pink
 'Q': ((70, 200, 255), (10, 60, 150), (230, 250, 255), 0.8),      # ice pop blue
 'S': ((225, 170, 100), (120, 70, 30), (255, 240, 200), 0.3),     # stick
 'O': ((255, 150, 10), (170, 60, 0), (255, 240, 180), 0.9),       # juice
 'G': ((150, 220, 255), (40, 90, 160), (255, 255, 255), 0.9),     # glass
 'g': ((60, 60, 75), (20, 20, 30), (200, 200, 220), 0.5),         # umbrella shaft
}
FLAT = {   # hand-placed details, not shaded
 'k': (0, 0, 0), 'w': (255, 255, 255), 'p': (255, 100, 120), 'm': (130, 10, 35), 't': (255, 110, 140),
 'f': (20, 10, 50), 'v': (120, 40, 200), 'u': (200, 70, 220), 'c': (120, 240, 255), 'b': (150, 200, 255),
 'r': (255, 40, 40), 'l': (190, 255, 60), 'y': (255, 236, 120), 'e': (200, 104, 8),
}
RIM = {'Y': 0.45, 'H': 0.3, 'T': 0.3, 'R': 0.3, 'B': 0.3, 'W': 0.2}
LV = np.array([-0.55, -0.7, 0.6]); LV /= np.linalg.norm(LV)
HV = LV + np.array([0, 0, 1.0]); HV /= np.linalg.norm(HV)

def normals(mask, mode, box=None):
    """Per-LED surface normals for a hand-drawn shape. mode: 'sphere' (ellipse fitted to the box), 'inflate'
    (rounded from the shape's own outline: good for lumpy clouds), 'cylh' (round top to bottom only)."""
    h, w = mask.shape
    ys, xs = np.nonzero(mask)
    if box is None: box = (xs.min(), ys.min(), xs.max() + 1, ys.max() + 1)
    x0, y0, x1, y1 = box
    X, Y = np.meshgrid(np.arange(w) + 0.5, np.arange(h) + 0.5)
    if mode in ('sphere', 'cylh', 'dome'):
        cx, cy, rx, ry = (x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2, (y1 - y0) / 2
        if mode == 'dome': cy, ry = y1, (y1 - y0)
        u = np.clip((X - cx) / rx, -1, 1); v = np.clip((Y - cy) / ry, -1, 1)
        if mode == 'cylh': u = u * 0.35
        nz = np.sqrt(np.clip(1 - u * u - v * v, 0.04, 1))
        n = np.stack([u, v, nz], -1)
    else:   # inflate: distance to the outline at 4x, height = round cap, normal from its slope
        S = 4
        big = np.repeat(np.repeat(mask, S, 0), S, 1)
        out = np.argwhere(~np.pad(big, 1))  # outside samples (padded)
        ins = np.argwhere(big)
        d = np.full(big.shape, 0.0)
        for i in range(0, len(ins), 2048):
            p = ins[i:i + 2048] + 1
            dd = np.sqrt(((p[:, None, :] - out[None, :, :]) ** 2).sum(-1)).min(1)
            d[ins[i:i + 2048, 0], ins[i:i + 2048, 1]] = dd / S
        R = max(d.max(), 1.0)
        hgt = np.sqrt(np.clip(2 * R * d - d * d, 0, None))
        gy, gx = np.gradient(hgt * S)
        gx = gx.reshape(h, S, w, S).mean((1, 3)); gy = gy.reshape(h, S, w, S).mean((1, 3))
        n = np.stack([-gx, -gy, np.ones_like(gx)], -1)
    n = n / np.linalg.norm(n, axis=-1, keepdims=True)
    return n

def shade(ch, n, xy=None):
    base, dark, hi = (np.array(c, float) for c in MAT[ch][:3]); sp = MAT[ch][3]
    lam = float(n @ LV)
    c = dark + (base - dark) * min(1.0, max(0.0, 0.2 + 1.0 * (lam + 0.25)))
    s = max(0.0, float(n @ HV)) ** 7 * sp
    c = c + (hi - c) * min(1.0, s)
    u, v, nz = n
    rim = (1 - nz) ** 2 * max(0.0, min(1.0, 0.2 + 0.9 * u + 0.5 * v)) * RIM.get(ch, 0)
    c = c + np.array([120, 190, 255.]) * rim
    return tuple(int(round(v)) for v in np.clip(c, 0, 255))

class Pose:
    def __init__(s, w=34, h=38):
        s.w, s.h = w, h; s.c = [[None] * w for _ in range(h)]; s.shift = 0
    def shape(s, art, x, y, mode='sphere', box=None):
        """A shaded shape: art rows of material letters ('.' = none), drawn with its top-left at (x, y)."""
        hh, ww = len(art), max(len(r) for r in art)
        m = np.zeros((hh, ww), bool)
        for j, r in enumerate(art):
            for i, ch in enumerate(r): m[j, i] = ch != '.'
        n = normals(m, mode, box)
        for j, r in enumerate(art):
            for i, ch in enumerate(r):
                if ch == '.' or not (0 <= x + i < s.w and 0 <= y + j < s.h): continue
                s.c[y + j][x + i] = shade(ch, n[j, i])
        return s
    def flat(s, art, x, y):
        for j, r in enumerate(art):
            for i, ch in enumerate(r):
                if ch != '.' and 0 <= x + i < s.w and 0 <= y + j < s.h: s.c[y + j][x + i] = FLAT[ch]
        return s
    def tint(s, x, y, w, h, col, a):   # soft blush etc: mixes into what's there (still one colour per LED)
        for j in range(y, y + h):
            for i in range(x, x + w):
                if s.c[j][i]: s.c[j][i] = tuple(int(round(s.c[j][i][k] * (1 - a) + col[k] * a)) for k in range(3))
        return s
    def cut(s, y):                      # drop everything from row y down (peeking poses)
        for j in range(y, s.h): s.c[j] = [None] * s.w
        return s

BODY = [
 ".....YYYYYY.....",
 "...YYYYYYYYYY...",
 "..YYYYYYYYYYYY..",
 ".YYYYYYYYYYYYYY.",
 ".YYYYYYYYYYYYYY.",
 "YYYYYYYYYYYYYYYY",
 "YYYYYYYYYYYYYYYY",
 "YYYYYYYYYYYYYYYY",
 "YYYYYYYYYYYYYYYY",
 "YYYYYYYYYYYYYYYY",
 ".YYYYYYYYYYYYYY.",
 ".YYYYYYYYYYYYYY.",
 "..YYYYYYYYYYYY..",
 "...YYYYYYYYYY...",
 ".....YYYYYY.....",
]
BX, BY = 9, 20                # body's top-left on the pose canvas
ANCHOR = (BX + 8, BY + 15)    # body's bottom centre

EYES = {   # left eye art, right eye art, left x, right x, row (body coords)
 'dot':   (["wk", "kk", "kk"], ["wk", "kk", "kk"], 4, 10, 6),
 'left':  (["kw", "kk", "kk"], ["kw", "kk", "kk"], 3, 9, 6),
 'right': (["wk", "kk", "kk"], ["wk", "kk", "kk"], 5, 11, 6),
 'blink': (["kk"], ["kk"], 4, 10, 8),
 'happy': ([".k.", "k.k"], [".k.", "k.k"], 3, 10, 7),
 'shut':  (["k..", ".kk", "k.."], ["..k", "kk.", "..k"], 3, 10, 6),
}
MOUTHS = {
 'smile': (["m..m", ".mm."], 6, 10),
 'grin':  (["mmmm", ".tt."], 6, 10),
 'o':     ([".mm.", ".mm."], 6, 10),
 'wavy':  ([".m.m.", "m.m.m"], 5, 10),
 'pant':  (["mmmm", "mttm", ".tt."], 6, 10),
 'tongue':(["mmmm", ".tt.", ".t.."], 6, 10),
 'flat':  ([".mm."], 6, 11),
}
def body(p): return p.shape(BODY, BX, BY, 'sphere')
def face(p, eyes='dot', mouth='smile', blush=(255, 90, 120), blush_a=0.55, eyes_only=False):
    l, r, lx, rx, ey = EYES[eyes]
    p.flat(l, BX + lx, BY + ey); p.flat(r, BX + rx, BY + ey)
    if eyes_only: return p
    if blush: p.tint(BX + 2, BY + 9, 2, 1, blush, blush_a); p.tint(BX + 12, BY + 9, 2, 1, blush, blush_a)
    a, mx, my = MOUTHS[mouth]; p.flat(a, BX + mx, BY + my)
    return p

HAND = ["HHH", "HHH"]

# ---------- sunny: shades + a juice ----------
def sun(mouth='smile', glint=0):
    p = body(Pose()); face(p, 'dot', mouth)
    sh = ["ffffffffffffff",
          "fvvvvvffvvvvvf",
          ".fuuuuf..fuuuu",
          "..fff.....fff."]
    if glint == 1: sh[1] = "fvcvvvffvcvvvf"
    if glint == 2: sh[1] = "fvvvcvffvvvcvf"
    p.flat(sh, BX + 1, BY + 5)
    p.shape([".GG.", "GOOG", "GOOG", "GOOG", "GOOG", ".GG."], BX - 6, BY + 5, 'cylh')
    p.flat(["r", "r", "r"], BX - 3, BY + 2); p.flat(["r"], BX - 2, BY + 1)
    p.flat(["ll", "l."], BX - 7, BY + 4)
    p.shape(HAND, BX - 3, BY + 8, 'sphere')
    return p

# ---------- cloudy: peeks up from behind a cloud ----------
CLOUD = [
 "..........WWWW..........",
 "...WWWW..WWWWWW.........",
 "..WWWWWWWWWWWWWWW.WWWW..",
 ".WWWWWWWWWWWWWWWWWWWWWW.",
 "WWWWWWWWWWWWWWWWWWWWWWWW",
 "WWWWWWWWWWWWWWWWWWWWWWWW",
 "WWWWWWWWWWWWWWWWWWWWWWWW",
 ".WWWWWWWWWWWWWWWWWWWWWW.",
 "...WWWWWWWWWWWWWWWWWW...",
]
CLOUD_Y = BY + 9              # cloud's top row on the pose canvas (body coords row 7)
def cloud_front():
    p = Pose(); p.shape(CLOUD, BX - 4, CLOUD_Y, 'inflate'); return p
def cloud(eyes='dot', mouth=None):
    p = body(Pose()); face(p, eyes, mouth or 'o', eyes_only=mouth is None); return p

# ---------- rain: wide teal and white umbrella ----------
UMB = [
 "...........gg...........",
 ".........TTCCTT.........",
 ".......CTTTCCTTTC.......",
 ".....CCTTTCCCCTTTCC.....",
 "...CCCTTTTCCCCTTTTCCC...",
 "..CCCCTTTTCCCCTTTTCCCC..",
 ".CCCCTTTTTCCCCTTTTTCCCC.",
 "CCCCCTTTTTCCCCTTTTTCCCCC",
 "CCC.TTTT..CCCC..TTTT.CCC",
]
def rain(eyes='dot', mouth='smile'):
    p = body(Pose()); face(p, eyes, mouth)
    p.shape(UMB, BX - 5, BY - 11, 'dome', box=(0, 1, 24, 18))
    for y in range(BY - 3, BY + 12): p.c[y][BX + 15] = (70, 70, 85)
    p.c[BY + 12][BX + 14] = p.c[BY + 12][BX + 13] = (70, 70, 85)
    p.shape(HAND, BX + 14, BY + 8, 'sphere')
    p.shift = 2
    return p

# ---------- snow: beanie, scarf, a snowflake ----------
BEANIE = [
 "....RRRRRR....",
 "..RRRRRRRRRR..",
 ".RRRRRRRRRRRR.",
 "RRRRRRRRRRRRRR",
]
BRIM = ["CCCCCCCCCCCCCCCC", "CCCCCCCCCCCCCCCC"]
SCARF = [".BBBBBBBBBBBBBB.", "..BBBBBBBBBBBB.."]
def snow(eyes='dot', mouth='smile', flake=True):
    p = body(Pose()); face(p, eyes, mouth)
    p.shape(BEANIE, BX + 1, BY - 3, 'dome', box=(0, 0, 14, 5))
    p.shape(BRIM, BX, BY + 1, 'cylh')
    p.shape(["CCC", "CCC", "CCC"], BX + 6, BY - 6, 'sphere')
    p.shape(SCARF, BX, BY + 12, 'cylh')
    p.shape(["BB", "BB", "BB", "CC"], BX + 3, BY + 13, 'cylh')
    if flake: p.flat(["..w..", "w.w.w", ".wbw.", "w.w.w", "..w.."], BX + 16, BY + 1)
    p.shape(["HHH", "HHH", "HHH"], BX + 16, BY + 7, 'sphere')
    p.shift = 3
    return p

# ---------- cold: earmuffs and a teal scarf ----------
def cold(eyes='dot', mouth='wavy'):
    p = body(Pose())
    for x, y in [(4, -1), (5, -2), (6, -2), (7, -2), (8, -2), (9, -2), (10, -2), (11, -1), (12, -1), (3, -1), (2, 0), (13, 0), (1, 1), (14, 1), (1, 2), (14, 2), (0, 3), (15, 3)]:
        p.c[BY + y][BX + x] = None
    band = [".....TTTTTT.....", "...TT......TT...", "..T..........T..", ".T............T.", ".T............T."]
    p.shape(band, BX, BY - 2, 'sphere', box=(0, -4, 16, 14))
    face(p, eyes, mouth, blush=(120, 190, 255), blush_a=0.6)
    for sx in (-2, 13):
        p.shape([".CCC.", "CCCCC", "CCCCC", "CCCCC", ".CCC."], BX + sx, BY + 3, 'sphere')
    p.shape([".TTTTTTTTTTTTTT.", "..TTTTTTTTTTTT.."], BX, BY + 12, 'cylh')
    p.shape(["TT", "TT", "TT", "CC"], BX + 11, BY + 13, 'cylh')
    return p

# ---------- hot: sweatband, ice pop ----------
def hot(eyes='shut', mouth='pant'):
    p = body(Pose()); face(p, eyes, mouth, blush=(255, 60, 60), blush_a=0.7)
    p.shape([".RRRRRRRRRRRRRR.", "RRRRRRRRRRRRRRRR"], BX, BY + 3, 'cylh')
    p.flat(["w"], BX + 3, BY + 3)
    p.shape([".PPP.", "PPPPP", "PPPPP", "QQQQQ", "QQQQQ", ".QQQ."], BX - 6, BY + 2, 'cylh')
    p.shape(["S", "S"], BX - 4, BY + 8, 'cylh')
    p.shape(HAND, BX - 3, BY + 9, 'sphere')
    return p

POSES = [
 ('SUN_SHADES', lambda: sun('smile', 0)),
 ('SUN_GLINT',  lambda: sun('smile', 1)),
 ('SUN_GRIN',   lambda: sun('grin', 2)),
 ('CLOUD_UP',   lambda: cloud('dot')),
 ('CLOUD_LEFT', lambda: cloud('left')),
 ('CLOUD_RIGHT',lambda: cloud('right')),
 ('CLOUD_BLINK',lambda: cloud('blink')),
 ('CLOUD_FRONT',cloud_front),
 ('RAIN_UP',    lambda: rain('dot', 'smile')),
 ('RAIN_HAPPY', lambda: rain('happy', 'grin')),
 ('RAIN_BLINK', lambda: rain('blink', 'smile')),
 ('SNOW_UP',    lambda: snow('dot', 'smile')),
 ('SNOW_TONGUE',lambda: snow('dot', 'tongue', False)),
 ('SNOW_HAPPY', lambda: snow('happy', 'grin')),
 ('COLD_WAVY',  lambda: cold('dot', 'wavy')),
 ('COLD_O',     lambda: cold('dot', 'o')),
 ('COLD_BLINK', lambda: cold('blink', 'wavy')),
 ('COLD_SMILE', lambda: cold('happy', 'smile')),
 ('HOT_PANT',   lambda: hot('shut', 'pant')),
 ('HOT_SHUT',   lambda: hot('shut', 'flat')),
 ('HOT_LICK',   lambda: hot('dot', 'tongue')),
]

def merge_colours(count, limit, keep):
    """Shares at most limit colours: merges the closest pair (by how often they're used) until few enough.
    Colours in keep (the hand-placed details) are never changed."""
    cs = list(count); w = np.array([count[c] for c in cs], float); v = np.array(cs, float)
    owner = {c: i for i, c in enumerate(cs)}; alive = np.ones(len(cs), bool)
    fixed = np.array([c in keep for c in cs])
    d = ((v[:, None, :] - v[None, :, :]) ** 2).sum(-1); np.fill_diagonal(d, np.inf)
    while alive.sum() > limit:
        cost = d * np.minimum(w[:, None], w[None, :])
        cost[fixed[:, None] & fixed[None, :]] = np.inf
        i, j = np.unravel_index(np.argmin(cost), cost.shape)
        if fixed[j]: i, j = j, i                   # keep i; j joins it
        if not fixed[i]: v[i] = (v[i] * w[i] + v[j] * w[j]) / (w[i] + w[j])
        w[i] += w[j]; alive[j] = False
        for c, o in owner.items():
            if o == j: owner[c] = i
        d[j, :] = d[:, j] = np.inf
        di = ((v - v[i]) ** 2).sum(-1); di[~alive] = np.inf; di[i] = np.inf; d[i, :] = d[:, i] = di
    return {c: tuple(int(round(x)) for x in v[owner[c]]) for c in cs}

def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out = os.path.join(here, '..', 'firmware', 'pocket_jumbotron', 'bud_sprites.h')
    poses = [(name, fn()) for name, fn in POSES]
    count = {}
    for _, p in poses:
        for row in p.c:
            for c in row:
                if c: count[c] = count.get(c, 0) + 1
    cmap = merge_colours(count, 255, set(FLAT.values()))
    cols = sorted(set(cmap.values()))
    index = {c: i + 1 for i, c in enumerate(cols)}
    lines = ["// Weather buddy poses, made by tools/make-buddy.py (don't edit). Palette (index 0 = see-through); each pose",
             "// is run-length coded rows: byte n < 128 = n+1 palette indices follow, n >= 128 = n-127 see-through pixels.",
             "// ax/ay = the body's bottom centre in the pose.",
             'static const uint8_t BUD_PAL[%d][3] PROGMEM = {{0,0,0},' % (len(cols) + 1)]
    lines += ['  ' + ','.join('{%d,%d,%d}' % c for c in cols[i:i + 10]) + ',' for i in range(0, len(cols), 10)]
    lines.append('};')
    spr = []; total = 3 * len(cols)
    for name, p in poses:
        ys = [y for y in range(p.h) if any(p.c[y])]
        xs = [x for x in range(p.w) if any(p.c[y][x] for y in range(p.h))]
        y0, y1, x0, x1 = ys[0], ys[-1] + 1, xs[0], xs[-1] + 1
        assert (x1 - x0) * (y1 - y0) <= 1600, name + ' is too big for budPix in buddy.ino'
        flat = [index[cmap[p.c[y][x]]] if p.c[y][x] else 0 for y in range(y0, y1) for x in range(x0, x1)]
        bs = []; i = 0; n = len(flat)
        while i < n:
            j = i
            if flat[i] == 0:
                while j < n and flat[j] == 0 and j - i < 128: j += 1
                bs.append(127 + (j - i))
            else:
                while j < n and flat[j] != 0 and j - i < 128: j += 1
                bs.append(j - i - 1); bs += flat[i:j]
            i = j
        total += len(bs) + 8
        lines.append('static const uint8_t BUD_%s_D[] PROGMEM = {%s};' % (name, ','.join(map(str, bs))))
        spr.append((name, x1 - x0, y1 - y0, ANCHOR[0] + p.shift - x0, ANCHOR[1] - y0))
    lines.append('struct BudSprite { uint8_t w, h; int8_t ax, ay; const uint8_t *d; };')
    lines.append('enum { %s };' % ', '.join('BS_' + s[0] for s in spr))
    lines.append('static const BudSprite BUD_SPR[] = {')
    for name, w, h, ax, ay in spr: lines.append('  {%d, %d, %d, %d, BUD_%s_D},' % (w, h, ax, ay, name))
    lines.append('};')
    open(out, 'w').write('\n'.join(lines) + '\n')
    print('wrote', out, 'about', total, 'bytes of flash for', len(spr), 'poses,', len(cols), 'colours')
    if len(sys.argv) > 1:   # contact sheet, 8x, on black
        from PIL import Image
        S = 8; im = Image.new('RGB', (len(poses) * 34 * S, 38 * S))
        for k, (name, p) in enumerate(poses):
            for y in range(p.h):
                for x in range(p.w):
                    if p.c[y][x]: im.paste(cmap[p.c[y][x]], (k * 34 * S + x * S, y * S, k * 34 * S + x * S + S, y * S + S))
        im.save(sys.argv[1])

main()
