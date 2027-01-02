# The buddies with a shape of their own (razorback, puppy, dino): worked out LED by LED from egg shapes, cones and tails that
# overlap with a depth, lit from the top left. Each color has six clean tones (no gray, no blur), and where one part lies in
# front of another the one behind gets a dark line, so the parts stay readable at 20 LEDs. Eyes, noses and mouths are placed by
# hand. The same shapes drawn twice as large are the close-up that looks in on the weather screen (BIG, close.ino): body and face
# again by hand, the clothes are the walking ones enlarged along their outlines.
# Coordinates: the walking buddy's, LEDs from the body's top left (20 wide, feet in rows 18-20).
import numpy as np
L = np.array([-.45, -.72, .55]); L /= np.linalg.norm(L)
hx = lambda s: [tuple(int(c[i:i + 2], 16) for i in (0, 2, 4)) for c in s.split()]
RAMP = {   # from the shade to the light
 'red': hx('4a0016 84001e b80a24 e4202c ff4a3c ff8c6c'), 'inear': hx('5a1030 8a2444 b84058 d85c6c f07c80 ff9c98'),
 'pink': hx('7a2040 b04058 dc6a78 f89498 ffb8b0 ffdcd0'), 'flame': hx('b81400 e03400 ff5c00 ff8c08 ffbc20 ffec70'),
 'hoof': hx('281c28 403040 58465a 74607a 9884a0 c0b0c8'), 'brown': hx('4c1c08 783008 a44a10 cc681c ea8a34 ffb464'),
 'ear': hx('3c1206 5e2208 863408 ac4a10 cc6820 ea9044'), 'cream': hx('8c6c70 b89890 dcc0a8 f8e4c8 fff6e4 ffffff'),
 'blue': hx('08205c 0c3c98 1460dc 2c8cff 64b4ff b0dcff'), 'teal': hx('003c50 006470 009088 00bc9c 24e0b0 90ffd0'),
 'spot': hx('002c40 00485a 006c70 009084 08b094 40d0a8'), 'belly': hx('a07830 c89c48 e8c464 ffe48c fff4b4 ffffe0'),
 'spike': hx('a82800 d84800 ff7400 ff9c14 ffc440 ffec90'),
}
INK = {'k': (0, 0, 0), 'w': (255, 255, 255), 'm': (110, 6, 30), 't': (255, 104, 132), 'T': (214, 58, 92), 'B': (140, 66, 20), 'd': (40, 10, 24), 'D': (60, 0, 16), 'y': (255, 224, 96), 'Y': (255, 176, 24),
       'c': (255, 246, 214), 'g': (0, 60, 66), 'G': (0, 92, 92), 'e': (70, 160, 255), 'E': (20, 70, 190), 'n': (54, 26, 26), 'N': (120, 76, 72), 's': (255, 232, 180), 'q': (28, 16, 28), 'z': (255, 166, 160), 'Z': (255, 200, 190)}

def ball(r, x, y, z, rx, ry, rz=None, rot=0, tag=None): return [dict(r=r, c=(x, y, z), q=(rx, ry, rz or min(rx, ry)), a=np.radians(rot), tag=tag)]
def tri(r, pts, z, bulge=1.0, tag=None): return [dict(r=r, pts=np.array(pts, float), z=z, b=bulge, tag=tag)]
def chain(r, pts, z, r0, r1, n, tag='tail'):     # a tail: balls along a line, from thick to thin
    P = np.array(pts, float); o = []
    for k in np.linspace(0, len(P) - 1, n):
        i = min(int(k), len(P) - 2); f = k - i; x, y = P[i] * (1 - f) + P[i + 1] * f; q = r0 + (r1 - r0) * k / (len(P) - 1)
        o += ball(r, x, y, z, q, q, tag=tag)
    return o
def render(parts, w, h, ox, oy, s=1, paint=None, gap=1.1, bias=0.0):
    """h x w colors or None; the body's top left is LED ox, oy; s = LEDs per unit. paint(x, y, part) = another color name there, or (name, tone)."""
    SS = 3; out = [[None] * w for _ in range(h)]   # SS x SS samples per LED: it belongs to the part that most of them see in front
    x = ((np.arange(w * SS) + .5) / SS - ox)[None, :] / s; y = ((np.arange(h * SS) + .5) / SS - oy)[:, None] / s
    top = np.full((h * SS, w * SS), -1e9); who = np.full(top.shape, -1); nrm = np.zeros(top.shape + (3,))
    for k, p in enumerate(parts):                # depth and slope of part k at each sample
        if 'pts' in p:
            A, B, C = p['pts']; d = (B[0] - A[0]) * (C[1] - A[1]) - (C[0] - A[0]) * (B[1] - A[1])
            u = ((x - A[0]) * (C[1] - A[1]) - (C[0] - A[0]) * (y - A[1])) / d; v = ((B[0] - A[0]) * (y - A[1]) - (x - A[0]) * (B[1] - A[1])) / d
            g = p['pts'].mean(0); r = np.abs(p['pts'] - g).max(0) + .01; on = (u >= 0) & (v >= 0) & (u + v <= 1); z = np.full(top.shape, float(p['z']))
            n = ((x - g[0]) / r[0] * p['b'], (y - g[1]) / r[1] * p['b'], .8)
        else:
            cx, cy, cz = p['c']; rx, ry, rz = p['q']; c, t = np.cos(p['a']), np.sin(p['a']); dx, dy = x - cx, y - cy
            u = (dx * c + dy * t) / rx; v = (-dx * t + dy * c) / ry; q = 1 - u * u - v * v; on = q >= 0; m = np.sqrt(np.maximum(q, 0)); z = cz + rz * m
            n = (u / rx * c - v / ry * t, u / rx * t + v / ry * c, m / rz)
        on = on & (z > top); n = np.stack([np.broadcast_to(e, top.shape) for e in n], -1); n = n / np.linalg.norm(n, axis=-1, keepdims=True)
        top[on] = z[on]; who[on] = k; nrm[on] = n[on]
    led = lambda a: a.reshape((h, SS, w, SS) + a.shape[2:]).sum((1, 3))
    seen = np.stack([led(who == k) for k in range(len(parts))]); own = np.where(led(who >= 0) * 2 >= SS * SS, seen.argmax(0), -1)
    mine = who == np.repeat(np.repeat(own, SS, 0), SS, 1); N = led(nrm * mine[..., None]); Z = led(np.where(mine, top, 0)) / np.maximum(led(mine), 1)
    N = N / np.maximum(np.linalg.norm(N, axis=-1, keepdims=True), 1e-9)
    tag = lambda k: parts[k]['tag'] or k
    for j in range(h):
        for i in range(w):
            k = own[j, i]
            if k < 0: continue
            lam = float(N[j, i] @ L); t = int(np.clip(np.floor(((lam + .42) / 1.38 + bias) * 6), 1, 5))
            if t == 5 and lam <= .965: t = 4
            for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                y, x = j + b, i + a
                if 0 <= y < h and 0 <= x < w and own[y, x] >= 0 and tag(own[y, x]) != tag(k) and Z[y, x] - Z[j, i] > gap: t = max(0, min(t, 3) - 2); break
            r = parts[k]['r']; q = paint and paint((i + .5 - ox) / s, (j + .5 - oy) / s, parts[k])
            if isinstance(q, tuple): r, t = q[0], int(np.clip(q[1] + (t - 3) * .5, 0, 5))
            out[j][i] = RAMP[q if isinstance(q, str) else r][t]
    return out
flip = lambda a: [r[::-1] for r in a]
def pair(left, lx, rx, y, right=None): return [(left, lx, y), (right or flip(left), rx, y)]   # two eyes; right: else the left one mirrored
def ink(c, arts, ox, oy):
    for a, x, y in arts:
        for j, r in enumerate(a):
            for i, ch in enumerate(r):
                if ch != '.' and 0 <= oy + y + j < len(c) and 0 <= ox + x + i < len(c[0]): c[oy + y + j][ox + x + i] = INK[ch]
def twice(art):                                  # a drawing twice as large, its steps rounded off (Scale2x)
    w = max(len(r) for r in art); g = [r.ljust(w, '.') for r in art]; h = len(g); at = lambda y, x: g[y][x] if 0 <= y < h and 0 <= x < w else '.'
    o = []
    for y in range(h):
        p = ['', '']
        for x in range(w):
            e, b, d, f, n = at(y, x), at(y - 1, x), at(y, x - 1), at(y, x + 1), at(y + 1, x); k = b != n and d != f
            p[0] += (d if k and d == b else e) + (f if k and b == f else e); p[1] += (d if k and d == n else e) + (f if k and n == f else e)
        o += p
    return o

# What the close-up is made of: the walking pieces with these names.
CLOSE = ('BODY TOP EYES EYES_BLINK EYES_HAPPY EYES_SHUT SMILE GRIN OH WAVY PANT SHADES SHADES_GLINT UMB HAT MUFFS BAND SCARF TAIL '
         'HOL_XMAS HOL_BDAY HOL_NEWYEAR HOL_FLAG HOL_HALLOWEEN HOL_HEART HOL_STPAT HOL_EASTER HOL_THANKS HOL_FATHERS').split()
BW, BH, BX, BY = 84, 76, 24, 24                  # the close-up's canvas and its body's top left

def art(m, parts, face, eyes, mouths, cheek, legs, close, top=(), up=0, paint=None, gap=1.1, bias=0.0, fix=None, blush=.35, clothes={}):
    """m = the copy of make-buddy.py. parts, top (hidden by a hat) = shapes; face, eyes[name], mouths[name] = (art, x, y) lists in INK letters;
    cheek = LEDs that blush; up = how many rows higher everything on the head sits; fix(c, ox, oy, s) = last touches on the body;
    legs = more shapes and close = {name: list} the hand-drawn face pieces (positions in LEDs) of the close-up; clothes = pieces that sit elsewhere."""
    m.WY0 = 8 + up; m.BODY_AT = OX, OY = m.WX0, m.WY0; memo = {}
    def shapes(k, ps, s, w, h, ox, oy):
        if (k, s) not in memo:
            memo[k, s] = c = render(list(ps), w, h, ox, oy, s, paint, gap, bias)
            if fix and k == 'BODY': fix(c, ox, oy, s)
        return [r[:] for r in memo[k, s]]
    def pose(c=None, arts=()):
        p = m.Pose(42, 38); p.c = c or p.c; ink(p.c, arts, OX, OY); return p
    body = lambda: shapes('BODY', parts, 1, 42, 38, OX, OY)
    def blushing(col, a):
        b = body(); p = m.Pose(42, 38)
        for x, y in cheek:
            c = b[OY + y][OX + x]
            if c: p.c[OY + y][OX + x] = tuple(int(c[i] * (1 - a) + col[i] * a) for i in range(3))
        return p
    P = {'BODY': lambda: pose(body(), face), 'TOP': lambda: pose(shapes('TOP', top, 1, 42, 38, OX, OY)) if top else pose(),
         'CHEEKS': lambda: blushing((255, 110, 130), blush), 'CHEEKS_COLD': lambda: blushing((120, 190, 255), .6), 'CHEEKS_HOT': lambda: blushing((255, 70, 50), .7)}
    for n, a in list(eyes.items()) + list(mouths.items()): P[n] = lambda a=a: pose(None, a)
    P.update(clothes)
    def higher(f):
        def g():
            p = f(); u = up * p.s if hasattr(p, 's') else up; p.c = p.c[u:] + [[None] * p.w for _ in range(u)]; return p
        return g
    HEAD = ('UMB', 'HAT', 'MUFFS', 'BAND', 'SHADES', 'HOL_', 'CAP', 'PHONES')
    m.POSES = [(n, f if not n.startswith('WALK_') else P[n[5:]] if n[5:] in P else higher(f) if n[5:].startswith(HEAD) and n != 'WALK_HOL_FATHERS' else f) for n, f in m.POSES]
    walking = dict(m.POSES)
    Small = m.Pose
    class Big(Small):                            # takes the clothes' drawings and draws them twice as large
        s = 2
        def __init__(p, w=0, h=0): Small.__init__(p, BW, BH)
    flat, shape = Small.flat, Small.shape
    Big.flat = lambda p, a, x, y: flat(p, twice(a), (x - OX) * 2 + BX, (y - OY) * 2 + BY)
    Big.shape = lambda p, a, x, y, mode='sphere', box=None: shape(p, twice(a), (x - OX) * 2 + BX, (y - OY) * 2 + BY, mode, box and tuple(2 * v for v in box))
    def enlarged(n):
        keep = m.Pose; m.Pose = Big
        try: p = walking['WALK_' + n]()
        finally: m.Pose = keep
        own = set(m.FLAT.values())               # fewer, clearer tones: all the colors of a file share 255 places
        p.c = [[c if not c or c in own else tuple(min(255, (v + 10) // 20 * 20) for v in c) for c in r] for r in p.c]
        return p
    def large(n):
        if n == 'TOP' and not top: return None
        p = m.Pose(BW, BH)
        if n in ('BODY', 'TOP'): p.c = shapes(n, list(parts) + list(legs) if n == 'BODY' else top, 2, BW, BH, BX, BY)
        elif n not in close:
            if n not in eyes and n not in mouths: return enlarged(n)
            ink(p.c, [(twice(a), 2 * x, 2 * y) for a, x, y in (eyes.get(n) or mouths[n])], BX, BY)
        ink(p.c, close.get(n, ()), BX, BY)
        return p
    m.BIG_AT = (BX, BY); m.BIG = {n: lambda n=n: large(n) for n in CLOSE}
