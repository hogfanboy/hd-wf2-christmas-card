# Weather buddy sprites: hand-placed silhouettes and faces, one character = one LED, each LED shaded like a lit 3D
# shape (light from the top left, a shine, a darker underside, a cool rim) but with hard edges and no scaling, so the
# buddies look round and still stay sharp on the panel. Writes firmware/pocket_jumbotron/bud_sprites.h (palette +
# run-length coded poses); buddy.ino moves the poses by whole LEDs and draws the live bits (rain, flakes, breath,
# sweat, sparkles). Usage: python3 tools/make-buddy.py [preview.png]
# This file is the golden buddy, which is part of the firmware. Every other buddy is a file in tools/buddies/ that changes
# only what is different about it; it becomes docs/buddies/<name>.bud (bud_pack.h), which the app sends to a card.
import base64, glob, importlib.util, os, struct, sys, zlib
import numpy as np
sys.dont_write_bytecode = True   # (buddies/*.py)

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
 'N': ((40, 200, 70), (0, 80, 30), (220, 255, 220), 0.6),         # green
 'V': ((150, 60, 230), (45, 10, 100), (235, 210, 255), 0.6),      # purple
 'K': ((105, 105, 130), (25, 25, 40), (230, 230, 250), 0.6),         # black hat
 'D': ((190, 110, 50), (90, 40, 10), (255, 220, 170), 0.6),       # roast brown
 'L': ((255, 225, 90), (190, 120, 10), (255, 255, 230), 0.9),     # gold buckle / bell
}
FLAT = {   # hand-placed details, not shaded
 'n': (30, 150, 50), 'o': (255, 140, 0), 'z': (60, 120, 255), 's': (255, 160, 220),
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
        pad = np.pad(big, 2); near = np.zeros(pad.shape, bool)
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1): near |= np.roll(pad, (dy, dx), (0, 1))
        out = np.argwhere((near & ~pad)[1:-1, 1:-1])  # outside samples along the outline (padded): the nearest is always one of them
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

# ---------- holiday buddies: the same body dressed up for the day ----------
SANTA = [   # floppy red hat leaning right, its tip hangs down on the right
 ".......RRRR.......",
 ".....RRRRRRRR.....",
 "....RRRRRRRRRRR...",
 "...RRRRRRRRRRRRR..",
 "..RRRRRRRRRRR.RRR.",
 ".RRRRRRRRRRRR..RR.",
]
def xmas(eyes='dot', mouth='smile'):
    p = body(Pose()); face(p, eyes, mouth)
    p.shape(SANTA, BX - 1, BY - 5, 'inflate')
    p.shape(BRIM, BX, BY + 1, 'cylh')
    p.shape(["CCC", "CCC", "CCC"], BX + 15, BY - 1, 'sphere')
    p.shape(["NNNNNNN"] * 6, BX - 8, BY + 4, 'sphere')         # a present: green box, red ribbon and bow
    p.flat(["...r...", "...r...", "rrrrrrr", "...r...", "...r...", "...r..."], BX - 8, BY + 4)
    p.flat(["r.r", ".r."], BX - 6, BY + 2)
    p.shape(HAND, BX - 2, BY + 8, 'sphere')
    return p

PARTY = ["...PP...", "...BB...", "..PPPP..", "..BBBB..", ".PPPPPP.", ".BBBBBB.", "PPPPPPPP"]
def party_hat(p, a='P', b='B', top=(255, 236, 120)):
    art = [r.replace('P', '1').replace('B', '2').replace('1', a).replace('2', b) for r in PARTY]
    p.shape(art, BX + 4, BY - 6, 'cylh')
    for x, y in ((7, -7), (8, -7), (7, -8), (8, -8)): p.c[BY + y][BX + x] = top
    return p
def birthday(eyes='dot', mouth='smile', flame=0):
    p = body(Pose()); face(p, eyes, mouth)
    party_hat(p)
    p.shape([".PPPPP.", "PPPPPPP", "BBBBBBB", ".BBBBB.", ".BBBBB."], BX - 8, BY + 6, 'cylh')   # cupcake
    p.flat(["w.w.w.w"], BX - 8, BY + 8)
    p.flat(["c", "c"], BX - 5, BY + 4)                                                       # candle
    p.flat(["y", "o"] if flame == 0 else ["o", "y"], BX - 5, BY + 2)
    p.shape(HAND, BX - 2, BY + 10, 'sphere')
    return p

def newyear(eyes='dot', mouth='smile', horn=0):
    p = body(Pose()); face(p, eyes, mouth if horn == 0 else 'o')
    party_hat(p, 'V', 'L', (255, 255, 255))
    if horn:   # a party horn blown out to the left of the mouth
        p.shape(["LVLVLVLVLV", "LVLVLVLVLV"], BX - 4, BY + 10, "cylh")
        p.flat([".u", "u.", "u."], BX - 6, BY + 9)
    return p

FLAG = ["zwzwrrrr", "wzwzwwww", "zwzwrrrr", "wwwwwwww", "rrrrrrrr"]
def patriot(eyes='dot', mouth='smile', wave=0):
    p = body(Pose()); face(p, eyes, mouth)
    f = [r[:-1] + ('.' if wave and i in (0, 4) else r[-1]) for i, r in enumerate(FLAG)] if wave else FLAG
    p.flat(f, BX - 10, BY - 3 + (1 if wave else 0))
    for y in range(BY - 3, BY + 11): p.c[y][BX - 2] = (225, 170, 100)
    p.shape(HAND, BX - 3, BY + 8, 'sphere')
    p.shape([".RRRRRRRRRRRRRR.", "BBBBBBBBBBBBBBBB"], BX, BY + 2, 'cylh')   # red/blue headband
    p.flat(["w", ".", ".", "w"], BX + 4, BY + 2)
    return p

WITCH = [
 "...........VV...",
 ".........VVV....",
 "........VVVV....",
 ".......VVVVV....",
 "......VVVVVVV...",
 ".....VVVVVVVVV..",
 "....VVVVVVVVVVV.",
]
def halloween(eyes='dot', mouth='grin'):
    p = body(Pose()); face(p, eyes, mouth)
    p.shape(WITCH, BX, BY - 8, 'inflate')
    p.shape(["NNNNNNNNNNN"], BX + 4, BY - 2, 'cylh')
    p.shape(["..VVVVVVVVVVVVVVVV..", "VVVVVVVVVVVVVVVVVVVV"], BX - 2, BY - 1, 'cylh')
    p.shape(["...N...", ".OOOOO.", "OOOOOOO", "OOOOOOO", "OOOOOOO", ".OOOOO."], BX - 9, BY + 4, 'sphere')   # pumpkin
    p.flat(["kk.kk", ".....", "k.k.k", ".k.k."], BX - 8, BY + 6)
    p.shape(HAND, BX - 2, BY + 9, 'sphere')
    return p

HEART = [".RRR.RRR.", "RRRRRRRRR", "RRRRRRRRR", "RRRRRRRRR", ".RRRRRRR.", "..RRRRR..", "...RRR...", "....R...."]
def heart(eyes='happy', mouth='smile'):
    p = body(Pose()); face(p, eyes, mouth, blush_a=0.8)
    p.shape(HEART, BX - 9, BY + 2, 'inflate')
    p.shape(HAND, BX - 2, BY + 8, 'sphere')
    return p

TOPHAT = ["..NNNNNNNNNN..", "..NNNNNNNNNN..", "..NNNNNNNNNN..", "..NNNNNNNNNN..", "..NNNNNNNNNN..", "..NNNNNNNNNN..", "NNNNNNNNNNNNNN"]
def stpat(eyes='dot', mouth='grin'):
    p = body(Pose()); face(p, eyes, mouth)
    p.shape(TOPHAT, BX + 1, BY - 6, 'cylh')
    p.flat(["..nnnnnnnnnn.."], BX + 1, BY - 2)
    p.flat(["yyy", "y.y"], BX + 6, BY - 3)
    p.flat([".n.n.", "nnnnn", ".nnn.", "..n.."], BX - 8, BY + 3)   # shamrock on a stalk
    p.flat(["n", "n", "n"], BX - 6, BY + 7)
    p.shape(HAND, BX - 3, BY + 9, 'sphere')
    return p

def easter(eyes='dot', mouth='smile'):
    p = body(Pose()); face(p, eyes, mouth)
    for ex in (3, 10):
        p.shape([".CC.", "CCCC", "CCCC", "CCCC", "CCCC", "CCCC", "CCCC"], BX + ex - (1 if ex == 3 else 0), BY - 6, 'sphere')
        p.flat(["s", "s", "s", "s"], BX + ex + (0 if ex == 3 else 1), BY - 4); p.flat(["s", "s", "s", "s"], BX + ex + (1 if ex == 3 else 2), BY - 4)
    p.shape([".QQQ.", "QQQQQ", "PPPPP", "PPPPP", "QQQQQ", ".QQQ."], BX - 7, BY + 5, 'sphere')   # egg
    p.flat([".y.y.", "....."], BX - 7, BY + 7)
    p.shape(HAND, BX - 3, BY + 9, 'sphere')
    return p

def thanks(eyes='dot', mouth='grin'):
    p = body(Pose()); face(p, eyes, mouth)
    p.shape(["...KKKKKKKK...", "...KKKKKKKK...", "...KKKKKKKK...", "...KKKKKKKK...", "KKKKKKKKKKKKKK"], BX + 1, BY - 4, 'cylh')
    p.flat(["yyyy", "y..y"], BX + 6, BY - 2)
    p.shape(["..DDD.", ".DDDDD", "DDDDDD", "DDDDDD", ".DDDD.", "..DD.."], BX - 10, BY + 2, 'sphere')   # drumstick
    p.flat(["w", "w", "ww"], BX - 7, BY + 8)
    p.shape(HAND, BX - 6, BY + 9, 'sphere')
    return p

def fathers(eyes='dot', mouth='grin'):
    p = body(Pose()); face(p, eyes, mouth)
    p.shape(["BB.BB", "BBBBB", "BB.BB"], BX + 6, BY + 12, 'sphere')   # bow tie
    p.flat(["z"], BX + 8, BY + 13)
    p.shape(["BBBBB", "BBBBB", "BBBBB", "BBBBB", ".BBB."], BX - 8, BY + 5, 'cylh')   # coffee mug
    p.flat(["ww", "w.", "ww"], BX - 10, BY + 6); p.flat([".w..w", "w..w.", ".w..w"], BX - 8, BY + 1)
    p.shape(HAND, BX - 3, BY + 8, 'sphere')
    return p


# ---------- kitchen timer done (Waveshare): chef's hat ----------
TOQUE = [
 "....CCC..CCC....",
 "..CCCCCCCCCCCC..",
 ".CCCCCCCCCCCCCC.",
 "CCCCCCCCCCCCCCCC",
 "CCCCCCCCCCCCCCCC",
 ".CCCCCCCCCCCCCC.",
]
def chef(eyes='dot', mouth='smile', cheer=False):
    p = body(Pose()); face(p, eyes, mouth)
    p.shape(TOQUE, BX, BY - 8, 'inflate')
    p.shape(["CCCCCCCCCCCC"] * 2, BX + 2, BY - 2, 'cylh')
    if cheer:                                   # both hands up
        p.shape(HAND, BX - 4, BY + 2, 'sphere'); p.shape(HAND, BX + 17, BY + 2, 'sphere')
    else:                                       # holds a wooden spoon
        p.shape(["SS", "SS", "SS"], BX - 5, BY + 1, 'sphere')
        p.flat(["e", "e", "e", "e"], BX - 4, BY + 4)
        p.shape(HAND, BX - 5, BY + 8, 'sphere')
    return p

HOLIDAY_POSES = [
 ('XMAS',      lambda: xmas('dot', 'smile')),
 ('XMAS_HAPPY',lambda: xmas('happy', 'grin')),
 ('BDAY',      lambda: birthday('dot', 'smile', 0)),
 ('BDAY_HAPPY',lambda: birthday('happy', 'grin', 1)),
 ('NEWYEAR',   lambda: newyear('dot', 'o', 1)),
 ('NEWYEAR_GRIN', lambda: newyear('happy', 'grin', 0)),
 ('FLAG',      lambda: patriot('dot', 'smile', 0)),
 ('FLAG_WAVE', lambda: patriot('happy', 'grin', 1)),
 ('HALLOWEEN', lambda: halloween('dot', 'grin')),
 ('HALLOWEEN_BOO', lambda: halloween('shut', 'o')),
 ('HEART',     lambda: heart('happy', 'smile')),
 ('HEART_BLINK', lambda: heart('blink', 'grin')),
 ('STPAT',     lambda: stpat('dot', 'grin')),
 ('STPAT_HAPPY', lambda: stpat('happy', 'grin')),
 ('EASTER',    lambda: easter('dot', 'smile')),
 ('EASTER_HAPPY', lambda: easter('happy', 'grin')),
 ('THANKS',    lambda: thanks('dot', 'grin')),
 ('THANKS_HAPPY', lambda: thanks('happy', 'tongue')),
 ('FATHERS',   lambda: fathers('dot', 'grin')),
 ('FATHERS_HAPPY', lambda: fathers('happy', 'smile')),
]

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
] + [('HOL_' + n, f) for n, f in HOLIDAY_POSES]
# Added later: drawn with the nearest colours already in the palette (keeps every older pose exactly as it was).
EXTRA_POSES = [
 ('CHEF',       lambda: chef('dot', 'smile')),
 ('CHEF_CHEER', lambda: chef('happy', 'grin', True)),
]
POSES += EXTRA_POSES

# ---------- the walking buddy (wxwalk.ino): a bigger body and loose pieces ----------
# Every piece is drawn on its own, placed from the body's top-left LED, so any mix of clothes works.
WX0, WY0 = 10, 8              # the body's top-left on the pose canvas
BODY_AT = None                # set by buddyart.py: where its body really is on that canvas
def rows(widths, ch, w=20):   # a shape centered in w columns, one width per row
    return [(ch * n).center(w, '.') for n in widths]
WALK_BODY = rows([8, 12, 14, 16, 18, 18, 20, 20, 20, 20, 20, 20, 18, 18, 16, 14, 12, 8], 'Y')
def piece(*parts):            # parts: (art, x, y) = flat details, (art, x, y, mode[, box]) = shaded shape
    p = Pose(42, 38)
    for a in parts:
        if len(a) == 3: p.flat(a[0], WX0 + a[1], WY0 + a[2])
        else: p.shape(a[0], WX0 + a[1], WY0 + a[2], *a[3:])
    return p
CHEEK = [(x, y) for y in (10, 11) for x in (1, 2, 3, 16, 17, 18)]
def cheeks(col, a):           # only the cheeks' LEDs, tinted
    p = piece((WALK_BODY, 0, 0, 'sphere'))
    for x, y in CHEEK: p.tint(WX0 + x, WY0 + y, 1, 1, col, a if x not in (1, 18) or y == 10 else a * .6)
    for y in range(p.h):
        for x in range(p.w):
            if (x - WX0, y - WY0) not in CHEEK: p.c[y][x] = None
    return p
def eyes2(l, r, lx, rx, y): return piece((l, lx, y), (r, rx, y))
def umbrella():               # 30 x 7, seven panels that meet at the top
    art = []
    for hw in (3, 7, 10, 12, 13.5, 14.5, 15):
        art.append(''.join('.' if abs(x - 14.5) > hw else 'TC'[int((x - 14.5) / hw * 3.49 + 3.5) % 2] for x in range(30)))
    return art
def earmuff_band():           # an arc over the head, 24 columns from x = -2, y = -2
    return [''.join('T' if ((x + .5 - 12) / 11.4) ** 2 + ((y + .5 - 11) / 11.2) ** 2 <= 1 < ((x + .5 - 12) / 10) ** 2 + ((y + .5 - 11) / 9.7) ** 2 else '.' for x in range(24)) for y in range(8)]
SHADES = ["ffffffffffffffffff", "fvvvvvvffffvvvvvvf", "fvvuuuvf..fvvuuuvf", ".fuuuuf....fuuuuf.", "..ffff......ffff.."]
W_HAND = (["HHH", "HHHH", "HHH"], 18, 10, 'sphere')
# Holiday headgear for the walking buddy, one per outfit in the order of HOLIDAY_POSES. The top rows stay inside the
# umbrella's outline (row -6: columns 7-12, row -5: 3-16), so nothing pokes through it in the rain.
def stripes(widths, a, b):    # rows of the shapes above, two colors taking turns
    return [r.replace('1', a if i % 2 else b) for i, r in enumerate(rows(widths, '1'))]
WALK_SANTA = [
 ".......RRRRRR.......",
 ".....RRRRRRRRRR.....",
 "....RRRRRRRRRRRRR...",
 "...RRRRRRRRRRRRRRRR.",
 "..RRRRRRRRRRRRRRRRRR",
 "..RRRRRRRRRRRRRRRRRR",
 ".RRRRRRRRRRRRRRRRRRR",
 ".RRRRRRRRRRRRRRRRRR.",
 "RRRRRRRRRRRRRRRRRRR.",
]
WALK_WITCH = [
 ".........VVV........",
 ".........VVVVV......",
 "........VVVVV.......",
 ".......VVVVVV.......",
 "......VVVVVVVV......",
 ".....VVVVVVVVVV.....",
 "....VVVVVVVVVVVV....",
]
NIGHTCAP = [                  # striped, its end hangs down behind
 "...........BBBBBBB........",
 "........BBBBBBBBBBBB......",
 ".....BBBBBBBBBBBBBBBB.....",
 "...CCCCCCCCCCCCCCCCCCC....",
 "..CCCC.CCCCCCCCCCCCCCCC...",
 "..BBB...BBBBBBBBBBBBBBBB..",
 ".BBB....BBBBBBBBBBBBBBBB..",
 ".CCC...CCCCCCCCCCCCCCCCCC.",
 ".CC.......................",
 ".BB.......................",
]
WALK_HEART = ["RR.RR", "RRRRR", "RRRRR", ".RRR.", "..R.."]
def party(a, b, top): return piece((stripes([4, 4, 6, 6, 8, 8, 10, 12], a, b), 0, -4, 'cylh'), ([top * 2] * 2, 9, -6))
WALK_HOLIDAY = [
 ('XMAS',      lambda: piece((WALK_SANTA, 0, -6, 'dome', (0, 0, 20, 12)), (rows([20, 20], 'C'), 0, 3, 'cylh'), ([".CC.", "CCCC", "CCCC", ".CC."], 18, 0, 'sphere'))),
 ('BDAY',      lambda: party('P', 'B', 'y')),
 ('NEWYEAR',   lambda: party('V', 'L', 'w')),
 ('FLAG',      lambda: piece((["CCRRCCRRCCRRCC"] * 5, 3, -5, 'cylh'), (["BBBBBBBBBBBBBB"] * 3, 3, 0, 'cylh'), (["w..w..w..w", ".w..w..w.."], 5, 0), (rows([20, 20], 'C'), 0, 3, 'cylh'))),
 ('HALLOWEEN', lambda: piece((WALK_WITCH, 0, -6, 'inflate'), (["NNNNNNNNNNNN"] * 2, 4, 1, 'cylh'), (["yyy", "y.y"], 9, 1), (["..VVVVVVVVVVVVVVVVVVVV..", "VVVVVVVVVVVVVVVVVVVVVVVV"], -2, 3, 'cylh'))),
 ('HEART',     lambda: piece((WALK_HEART, 3, -5, 'inflate'), (WALK_HEART, 12, -5, 'inflate'), (["l........l", "l........l"], 5, 0), (rows([12, 14, 16], 'R')[1:], 0, 1, 'cylh'))),
 ('STPAT',     lambda: piece((["NNNNNNNNNNNNNN"] * 6, 3, -5, 'cylh'), (["nnnnnnnnnnnnnn"] * 2, 3, 1), (["yyyy", "y..y", "yyyy"], 8, 0), (rows([20, 20], 'N'), 0, 3, 'cylh'))),
 ('EASTER',    lambda: piece(*[a for x in (3, 13) for a in (([".CC.", "CCCC", "CCCC", "CCCC", "CCCC", "CCCC", "CCCC", ".CC."], x, -5, 'sphere'), (["s", "s", "s", "s", "s"], x + 1, -3), (["s", "s", "s", "s", "s"], x + 2, -3))])),
 ('THANKS',    lambda: piece((rows([10, 10, 12, 12, 12, 12, 12], 'K'), 0, -4, 'cylh'), (["wwwwwwwwwwww"], 4, 2), (["yyyy", "y..y", "yyyy"], 8, 0), (rows([20, 20], 'K'), 0, 3, 'cylh'))),
 ('FATHERS',   lambda: piece((["BB......BB", "BBBB..BBBB", "BBBBBBBBBB", "BBBB..BBBB", "BB......BB"], 5, 14, 'cylh'), (["zz", "zz", "zz"], 9, 15))),
]
WALK_POSES = [
 ('BODY',      lambda: piece((WALK_BODY, 0, 0, 'sphere'))),
 ('CHEEKS',    lambda: cheeks((255, 90, 120), .55)),
 ('CHEEKS_COLD', lambda: cheeks((120, 190, 255), .6)),
 ('CHEEKS_HOT', lambda: cheeks((255, 60, 60), .75)),
 ('EYES',      lambda: eyes2(["wkk", "kkk", "kkk", "kkk"], ["wkk", "kkk", "kkk", "kkk"], 4, 13, 6)),
 ('EYES_RIGHT', lambda: eyes2(["kww", "kkw", "kkk", "kkk"], ["kww", "kkw", "kkk", "kkk"], 6, 15, 6)),
 ('EYES_UP',   lambda: eyes2(["wwk", "kkk", "kkk"], ["wwk", "kkk", "kkk"], 4, 13, 5)),
 ('EYES_BLINK', lambda: eyes2(["kkk"], ["kkk"], 5, 14, 9)),
 ('EYES_HAPPY', lambda: eyes2([".kk.", "k..k", "k..k"], [".kk.", "k..k", "k..k"], 3, 13, 6)),
 ('EYES_SHUT', lambda: eyes2(["kk..", "..kk", "kk.."], ["..kk", "kk..", "..kk"], 3, 13, 7)),
 ('SMILE',     lambda: piece((["m....m", ".mmmm."], 7, 11))),
 ('GRIN',      lambda: piece((["mmmmmm", "mttttm", ".mmmm."], 7, 11))),
 ('OH',        lambda: piece(([".mm.", "mmmm", ".mm."], 8, 11))),
 ('WAVY',      lambda: piece((["mm..mm..", "..mm..mm"], 6, 11))),
 ('PANT',      lambda: piece((["mmmmmm", "mttttm", ".tttt."], 7, 11))),
 ('SHADES',    lambda: piece((SHADES, 1, 5))),
 ('SHADES_GLINT', lambda: piece((SHADES[:1] + ["fvccvvvffffvccvvvf"[:18], "fvcuuuvf..fvcuuuvf"] + SHADES[3:], 1, 5))),
 ('UMB_SHUT',  lambda: piece((["..g", ".TT", "TTC", "TTC", "TTC", "TTC", "TTC", "TTC", "TT.", ".C."], 18, -2, 'cylh'), W_HAND)),
 ('UMB_HALF',  lambda: piece((["........g......", ".....TTCCTT....", "...TTTCCCTTT...", "..CTTTCCCTTTC..", ".CCTTTCCCTTTCC."], 11, -6, 'dome', (0, 0, 15, 9)), (["g"] * 11, 19, -1, 'cylh'), W_HAND)),
 ('UMB',       lambda: piece((umbrella(), -5, -6, 'dome', (0, -1, 30, 16)), (["g"] * 10, 19, 1, 'cylh'), W_HAND)),
 ('HAT',       lambda: piece((rows([10, 14, 16, 18, 18], 'R'), 0, -2, 'dome', (0, 0, 20, 8)), (rows([20, 20], 'C'), 0, 3, 'cylh'),
                             ([".CCC.", "CCCCC", "CCCCC", ".CCC."], 7, -6, 'sphere'))),
 ('MUFFS',     lambda: piece((earmuff_band(), -2, -2, 'sphere', (0, -4, 24, 20)),
                             ([".CCC", "CCCC", "CCCC", "CCCC", "CCCC", ".CCC"], -3, 6, 'sphere'), (["CCC.", "CCCC", "CCCC", "CCCC", "CCCC", "CCC."], 19, 6, 'sphere'))),
 ('BAND',      lambda: piece((rows([16, 18, 18], 'R'), 0, 3, 'cylh'))),
 ('SCARF',     lambda: piece((rows([18, 18, 16], 'T'), 0, 14, 'cylh'))),
 ('TAIL',      lambda: piece((["TTT", "TTT", "TTT", "C.C"], -2, 15, 'cylh'))),
 ('TAIL_UP',   lambda: piece(([".TTT", "TTTT", "CTT.", "C..."], -3, 13, 'cylh'))),
 ('HAND',      lambda: piece((["..HHH", ".HHHH", "HHHH.", "HHH..", "H...."], 17, 2, 'inflate'))),
 ('WHISTLE',   lambda: piece(([".mm.", "m..m", ".mm."], 9, 11))),
 ('MASK',      lambda: piece((["bb................bb", "..bb............bb.."], 0, 9), ([".WWWWWWWWWWWW.", "WWWWWWWWWWWWWW", "WWWWWWWWWWWWWW", "WWWWWWWWWWWWWW", ".WWWWWWWWWWWW.", "..WWWWWWWWWW.."], 3, 10, 'sphere', (1, 6, 19, 18)),
                             (["bbbbbbbb", "........", "bbbbbbbb"], 6, 12))),
 ('LAMP',      lambda: piece((["....k", "...k.", "..k..", ".k...", "k....", "k....", "k....", "k....", "k...."], 18, 11), (["..R..", ".RRR.", "RRRRR", "RRRRR", "RRRRR", "RRRRR", "RRRRR", "RRRRR"], 19, 12, 'cylh'),
                             (["ywy", "www", "wow", "yoy"], 20, 15), W_HAND)),
] + [('HOL_' + n, f) for n, f in WALK_HOLIDAY] + [
 ('TOP',       lambda: piece()),   # what a hat would hide (ears, hair...): nothing on the golden buddy
 ('CAP',       lambda: piece((NIGHTCAP, -6, -5, 'dome', (5, 0, 26, 12)), (["LLL", "LLL", "LLL"], -7, 5, 'sphere'), (rows([20, 20], 'C'), 0, 3, 'cylh'))),
 ('PHONES',    lambda: piece(([r.replace('T', 'K') for r in earmuff_band()], -2, -2, 'sphere', (0, -4, 24, 20)),
                             ([".RR", "RRR", "RRR", "RRR", "RRR", ".RR"], -2, 6, 'sphere'), (["RR.", "RRR", "RRR", "RRR", "RRR", "RR."], 19, 6, 'sphere'))),
]
for _n, _f in WALK_POSES:
    _p = _f; POSES.append(('WALK_' + _n, _p)); EXTRA_POSES.append(('WALK_' + _n, _p))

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

# What another buddy can change besides the poses (tools/buddies/*.py):
COLORS = [(255, 150, 20), (190, 90, 0), (255, 200, 30), (220, 140, 10)]   # foot, its sole, hand, its shade (for the toys, xplay.ino)
REACH = (0, 0)                # LEDs further out that it holds its toys (a beak in the way): walking, walking on one P5
INKS = {}                     # one P5: letters of the small pictures with another color than swInk's (xsmallwalk.ino)
BIG_AT = (0, 0)               # where the close-up's body starts on its canvas
BIG = {}                      # the close-up (close.ino): its pieces by name, twice as large; packed in strips (buddyart.py)
SMALL = {}                    # one P5: small pictures by name (swKey), each (dx, dy, rows) from where the golden one goes
SMALL_NAMES = ('BODY TOP EYES EYES_UP BLINK HAPPY SHUT SMILE GRIN OH WAVY WHISTLE SHADES BAND HAT MUFFS SCARF TAIL TAIL_UP UMB UMB_HALF UMB_SHUT '
               'MASK LAMP HAND CAP PHONES XMAS BDAY NEWYEAR FLAG HALLOWEEN HEART STPAT EASTER THANKS FATHERS').split()

def key(name):                # = bpKey() in bud_pack.h
    h = 2166136261
    for ch in name.encode(): h = (h ^ ch) * 16777619 & 0xffffffff
    return (h ^ h >> 16) & 0xffff
def bounds(p):                # the lit part of a pose: x0, y0, x1, y1
    ys = [y for y in range(p.h) if any(p.c[y])]; xs = [x for x in range(p.w) if any(p.c[y][x] for y in range(p.h))]
    return (xs[0], ys[0], xs[-1] + 1, ys[-1] + 1) if ys else (0, 0, 0, 0)
def anchor(name, p): return (WX0, WY0) if name.startswith('WALK_') else (ANCHOR[0] + p.shift, ANCHOR[1])
def runs(flat):               # run-length coded: byte n < 128 = n+1 palette indices follow, n >= 128 = n-127 see-through pixels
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
    return bs

def strips(p):                 # a large piece in strips that keep the limits of a pose read from flash: (x0, y0, x1, y1)
    x0, y0, x1, y1 = bounds(p); out = []; y = y0
    size = lambda a, b: len(runs([1 if p.c[r][x] else 0 for r in range(a, b) for x in range(x0, x1)]))
    while y < y1:
        e = y + 1
        while e < y1 and (x1 - x0) * (e + 1 - y) <= 1600 and size(y, e + 1) <= 900: e += 1
        out.append((x0, y, x1, e)); y = e
    return out
def pack(buddy, name, own, path):
    """Writes another buddy's file (the layout is in bud_pack.h): the pieces that differ from the golden buddy's (own)."""
    poses = [(n, p) for n, p in ((n, fn()) for n, fn in buddy.POSES) if p.c != own[n].c or p.shift != own[n].shift]
    big = [(n, p) for n, p in ((n, f()) for n, f in buddy.BIG.items()) if p]; cut = [(n, i, p, s) for n, p in big for i, s in enumerate(strips(p))]
    count = {}
    for _, p in poses + big:
        for row in p.c:
            for c in row:
                if c: count[c] = count.get(c, 0) + 1
    cmap = merge_colours(count, 255, set(buddy.FLAT.values())); cols = sorted(set(cmap.values())); index = {c: i + 1 for i, c in enumerate(cols)}
    assert len({key(n) for n, _ in buddy.POSES}) == len(buddy.POSES) and len({key(n) for n in SMALL_NAMES}) == len(SMALL_NAMES)
    assert all(n in SMALL_NAMES for n in buddy.SMALL), 'unknown small picture'
    inks = [('*', c) for c in buddy.COLORS] + list(buddy.INKS.items())
    at = 40 + 4 * len(inks) + 3 * len(cols) + 10 * (len(poses) + len(cut)) + 8 * len(buddy.SMALL); core = b''; rest = b''; recs = []; small = []
    for n, p in poses:
        x0, y0, x1, y1 = bounds(p); a = buddy.BODY_AT or anchor(n, p) if n.startswith('WALK_') else anchor(n, p); assert (x1 - x0) * (y1 - y0) <= 1600, n
        d = bytes(runs([index[cmap[p.c[y][x]]] if p.c[y][x] else 0 for y in range(y0, y1) for x in range(x0, x1)]))
        walk = n.startswith('WALK_'); assert walk or len(d) <= 900, n
        recs.append((key(n), x1 - x0, y1 - y0, a[0] - x0, a[1] - y0, len(d), walk, len(core if walk else rest)))
        if walk: core += d
        else: rest += d
    keys = {key(n) for n, _ in buddy.POSES}
    for n, i, p, (x0, y0, x1, y1) in cut:          # strip i of a large piece: the walking piece's key + 4096 * (i + 1) (bpBig in bud_pack.h)
        d = bytes(runs([index[cmap[p.c[y][x]]] if p.c[y][x] else 0 for y in range(y0, y1) for x in range(x0, x1)])); k = key('WALK_' + n) + 4096 * (i + 1) & 0xffff
        assert len(d) <= 900 and k not in keys, n; keys.add(k)
        recs.append((k, x1 - x0, y1 - y0, buddy.BIG_AT[0] - x0, buddy.BIG_AT[1] - y0, len(d), False, len(rest))); rest += d
    assert len(recs) < 256
    for n, (dx, dy, art) in buddy.SMALL.items():
        assert len({len(row) for row in art}) == 1, 'small ' + n + ' has rows of different widths'
        small.append((key(n), len(art[0]), dx, dy, 0, at + len(core))); core += ''.join(art).encode() + b'\0'
    end = at + len(core); assert end <= 12000 and end + len(rest) <= 60000, name + ' is too big'
    body = b''.join(struct.pack('<c3B', ch.encode(), *c) for ch, c in inks) + b''.join(bytes(c) for c in cols)
    body += b''.join(struct.pack('<HBBbbHH', k, w, h, ax, ay, n, (at if walk else end) + o) for k, w, h, ax, ay, n, walk, o in recs)
    body += b''.join(struct.pack('<HBbbBH', *s) for s in small) + core + rest
    tail = name.encode().ljust(16, b'\0') + body; assert len(name) < 16
    data = struct.pack('<4s7BxIII', b'PJBD', 1, len(recs), len(small), len(inks), len(cols), *buddy.REACH, 24 + len(tail), end, zlib.crc32(tail)) + tail
    assert len(data) == end + len(rest)
    open(path, 'wb').write(data)
    print('wrote', path, len(data), 'bytes,', end, 'kept in memory;', len(poses), 'poses,', len(big), 'large ones,', len(small), 'small pictures,', len(cols), 'colours')

def buddies(own):             # every tools/buddies/*.py, each on a fresh copy of this file
    here = os.path.dirname(os.path.abspath(__file__))
    def load(path, name):
        s = importlib.util.spec_from_file_location(name, path); m = importlib.util.module_from_spec(s); s.loader.exec_module(m); return m
    for f in sorted(glob.glob(os.path.join(here, 'buddies', '*.py'))):
        name = os.path.basename(f)[:-3]; m = load(os.path.abspath(__file__), 'golden_for_' + name)
        load(f, 'buddy_' + name).setup(m)
        pack(m, name, own, os.path.join(here, '..', 'docs', 'buddies', name + '.bud'))

def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out = os.path.join(here, '..', 'firmware', 'pocket_jumbotron', 'bud_sprites.h')
    poses = [(name, fn()) for name, fn in POSES]
    count = {}
    for _, p in poses[:len(poses) - len(EXTRA_POSES)]:
        for row in p.c:
            for c in row:
                if c: count[c] = count.get(c, 0) + 1
    cmap = merge_colours(count, 255, set(FLAT.values()))
    cols = sorted(set(cmap.values()))
    pal = np.array(cols, float)
    for _, p in poses[len(poses) - len(EXTRA_POSES):]:
        for row in p.c:
            for c in row:
                if c and c not in cmap: cmap[c] = cols[int(((pal - np.array(c, float)) ** 2).sum(1).argmin())]
    index = {c: i + 1 for i, c in enumerate(cols)}
    lines = ["// Weather buddy poses, made by tools/make-buddy.py (don't edit). Palette (index 0 = see-through); each pose",
             "// is run-length coded rows: byte n < 128 = n+1 palette indices follow, n >= 128 = n-127 see-through pixels.",
             "// ax/ay = the body's bottom centre in the pose.",
             'static const uint8_t BUD_PAL[%d][3] PROGMEM = {{0,0,0},' % (len(cols) + 1)]
    lines += ['  ' + ','.join('{%d,%d,%d}' % c for c in cols[i:i + 10]) + ',' for i in range(0, len(cols), 10)]
    lines.append('};')
    spr = []; total = 3 * len(cols)
    walk = 0
    for name, p in poses:
        if name.startswith('WALK_') and not walk: walk = 1; before = total
        x0, y0, x1, y1 = bounds(p)
        assert (x1 - x0) * (y1 - y0) <= 1600, name + ' is too big for budPix in buddy.ino'
        flat = [index[cmap[p.c[y][x]]] if p.c[y][x] else 0 for y in range(y0, y1) for x in range(x0, x1)]
        bs = runs(flat) or [0]
        total += len(bs) + 8
        lines.append('static const uint8_t BUD_%s_D[] PROGMEM = {%s};' % (name, ','.join(map(str, bs))))
        a = anchor(name, p)
        spr.append((name, x1 - x0, y1 - y0, a[0] - x0, a[1] - y0))
    lines.append('struct BudSprite { uint8_t w, h; int8_t ax, ay; const uint8_t *d; };')
    names = ['BS_' + s[0] for s in spr]; n0 = next(i for i, s in enumerate(spr) if s[0].startswith('WALK_'))
    lines += ['enum { %s,' % ', '.join(names[:n0]), '  // the walking buddy: loose pieces, ax/ay = the body\'s top-left', '  %s' % ', '.join(names[n0:]), '};']
    lines.append('static const BudSprite BUD_SPR[] = {')
    for name, w, h, ax, ay in spr:
        lines.append('  {%d, %d, %d, %d, BUD_%s_D},' % (w, h, ax, ay, name))
    lines += ['};', '// Each name as a number: how another buddy\'s file names its pieces (bud_pack.h).', 'static const uint16_t BUD_KEY[] = {%s};' % ','.join(str(key(n)) for n in (s[0] for s in spr))]
    open(out, 'w').write('\n'.join(lines) + '\n')
    # the same pieces for the app's preview (web/app/8-walk.js; only in the website copy of the app)
    used = sorted({i for name, p in poses if name.startswith('WALK_') for row in p.c for c in row if c for i in [index[cmap[c]]]})
    js = []
    for name, w, h, ax, ay in spr[n0:]:
        p = dict(poses)[name]; x0, y0 = WX0 - ax, WY0 - ay
        flat = [used.index(index[cmap[p.c[y][x]]]) + 1 if p.c[y][x] else 0 for y in range(y0, y0 + h) for x in range(x0, x0 + w)]
        js.append("%s:[%d,%d,%d,%d,'%s']" % (name[5:], w, h, ax, ay, base64.b64encode(bytes(flat)).decode()))
    open(os.path.join(here, '..', 'web', 'budwalk.js'), 'w').write('// Generated by tools/make-buddy.py - do not edit. The walking weather buddy\'s pieces for the page preview (same as the card).\n'
        "window.BUDW = { pal: '%s', spr: {\n%s } };\n" % (''.join('%02x%02x%02x' % cols[i - 1] for i in used), ',\n'.join(js)))
    print('wrote', out, 'about', total, 'bytes of flash for', len(spr), 'poses,', len(cols), 'colours;', total - before, 'of it for the walking buddy')
    buddies(dict(poses))
    if len(sys.argv) > 1:   # contact sheet, 8x, on black
        from PIL import Image
        S = 8; im = Image.new('RGB', (len(poses) * 34 * S, 38 * S))
        for k, (name, p) in enumerate(poses):
            for y in range(p.h):
                for x in range(p.w):
                    if p.c[y][x]: im.paste(cmap[p.c[y][x]], (k * 34 * S + x * S, y * S, k * 34 * S + x * S + S, y * S + S))
        im.save(sys.argv[1])

if __name__ == '__main__': main()
