# What most of the buddies in tools/buddies/ share: kit() puts the pieces of the walking one in place, pop() the one that
# pops in, small() the one on one P5. m = a fresh copy of make-buddy.py; whatever isn't named stays the golden buddy's.
def kit(m, body, eyes, mouth, my, mx=10, cheek=None, cheek_y=(10, 11), ey=5, el=4, er=12, up=0, extra=None):
    """body = parts of piece(); eyes = dict name -> art or (left, right); mouth = dict name -> art, centered on mx, top row my;
    el/er/ey = where the eyes go; up = how many rows higher everything on the head sits."""
    P = m.piece; m.WY0 = 8 + up
    mirror = lambda a: [r[::-1] for r in a]
    b = lambda: P(*body)
    ck = cheek or [(x, y) for y in cheek_y for x in (1, 2, 3, 16, 17, 18)]
    def cheeks(col, a):
        p = b()
        for x, y in ck: p.tint(m.WX0 + x, m.WY0 + y, 1, 1, col, a)
        for y in range(p.h):
            for x in range(p.w):
                if (x - m.WX0, y - m.WY0) not in ck: p.c[y][x] = None
        return p
    W = {'BODY': b, 'CHEEKS': lambda: cheeks((255, 80, 110), .5), 'CHEEKS_COLD': lambda: cheeks((120, 190, 255), .6), 'CHEEKS_HOT': lambda: cheeks((255, 50, 50), .7)}
    for n, a in eyes.items():
        l, r, dx, dy = (a + (0, 0))[:4] if isinstance(a, tuple) else (a, a, 0, 0)
        W[n] = lambda l=l, r=r, dx=dx, dy=dy: m.eyes2(l, r, el + dx, er + dx, ey + dy)
    for n, a in mouth.items():
        W[n] = lambda a=a: P((a, mx - len(a[0]) // 2, my))
    W.update(extra or {})
    def shifted(f):
        def g():
            p = f(); p.c = p.c[up:] + [[None] * p.w for _ in range(up)]; return p
        return g
    out = []
    for n, f in m.POSES:
        k = n[5:]
        if n.startswith('WALK_'):
            if k in W: f = W[k]
            elif up and (k.startswith(('UMB', 'HAT', 'MUFFS', 'BAND', 'SHADES', 'HOL_', 'CAP', 'PHONES')) and k != 'HOL_FATHERS'): f = shifted(f)
        out.append((n, f))
    m.POSES = out
def pop(m, parts, eyes, mouths, front=(), top=(), under=(), cheek=((2, 9), (3, 9), (12, 9), (13, 9)), blush=(255, 80, 110)):
    """16 x 15 LEDs, everything placed from the body's top left. parts = its body, top = what a hat would hide, under = only below a hat, front = snout
    and such, over the eyes; eyes = dot, left, right, blink, happy, shut: (left art, right art or None, left x, right x, y);
    mouths = smile, grin, o, wavy, pant, tongue, flat: (art, x, y) or a list of parts."""
    head = {'bare': True}; X, Y = m.BX, m.BY
    def put(p, a):
        if len(a) == 3: p.flat(a[0], X + a[1], Y + a[2])
        else: p.shape(a[0], X + a[1], Y + a[2], a[3], *a[4:])
    def body(p):
        for a in list(parts) + list(top if head['bare'] else under): put(p, a)
        return p
    def face(p, eyes_='dot', mouth='smile', blush=blush, blush_a=0.5, eyes_only=False, **k):
        l, r, lx, rx, ey = eyes[k.get('eyes', eyes_)]
        p.flat(l, X + lx, Y + ey); p.flat(r or l, X + rx, Y + ey)
        if blush: [p.tint(X + x, Y + y, 1, 1, blush, blush_a) for x, y in cheek]
        for a in front: put(p, a)
        if not eyes_only:
            a = mouths[mouth]
            for b in a if isinstance(a, list) else [a]: put(p, b)
        return p
    m.body, m.face = body, face
    def bare(name, fn):
        def draw():
            head['bare'] = name.startswith(('SUN', 'CLOUD', 'RAIN', 'COLD', 'HOT', 'HOL_FATHERS'))
            return fn()
        return draw
    m.POSES = [(n, f if n.startswith('WALK_') else bare(n, f)) for n, f in m.POSES]
def small(m, inks, pieces):
    m.INKS = inks; m.SMALL = pieces
flip = lambda art: [r[::-1] for r in art]
MOUTH = {'SMILE': ["m....m", ".mmmm."], 'GRIN': ["mmmmmm", "mttttm", ".mmmm."], 'OH': [".mm.", "mmmm", ".mm."], 'WAVY': ["mm..mm..", "..mm..mm"], 'PANT': ["mmmmmm", "mttttm", ".tttt."], 'WHISTLE': [".mm.", "m..m", ".mm."]}
SHORT = {'SMILE': ["m....m", ".mmmm."], 'GRIN': ["mmmmmm", ".tttt."], 'OH': ["mmmm", ".mm."], 'WAVY': ["mm..mm", "..mm.."], 'PANT': ["mmmmmm", ".tttt.", ".tttt."], 'WHISTLE': [".mm.", ".mm."]}
WHITE = {'EYES': [".ww.", "wkkw", "wkkw", ".ww."], 'EYES_RIGHT': ([".ww.", "wwkk", "wwkk", ".ww."],) * 2 + (1, 0), 'EYES_UP': ([".kk.", "wkkw", "wwww", ".ww."],) * 2 + (0, -1),
         'EYES_BLINK': (["kkkk"],) * 2 + (0, 2), 'EYES_HAPPY': [".kk.", "k..k", "k..k"], 'EYES_SHUT': (["kk..", "..kk", "kk.."], ["..kk", "kk..", "..kk"], 0, 0)}
DOT = {'EYES': ["wkk", "kkk", "kkk", "kkk"], 'EYES_RIGHT': (["kww", "kkw", "kkk", "kkk"],) * 2 + (2, 0), 'EYES_UP': (["wwk", "kkk", "kkk"],) * 2 + (0, -1),
       'EYES_BLINK': (["kkk"],) * 2 + (1, 3), 'EYES_HAPPY': [".kk.", "k..k", "k..k"], 'EYES_SHUT': (["kk..", "..kk", "kk.."], ["..kk", "kk..", "..kk"], 0, 1)}

# The same for the one that pops in: black dots, or white with a black middle. x, y = the left eye, gap = to the right one.
def dots(x, y, gap=6, white=False, closed='k'):
    c = lambda a: [r.replace('k', closed) for r in a]
    if white:
        a, l = ["www", "wkk", "wkk"], ["www", "kkw", "kkw"]
        return {'dot': (a, None, x, x + gap, y), 'left': (l, None, x, x + gap, y), 'right': (a, None, x + 1, x + gap + 1, y), 'blink': (c(["kkk"]), None, x, x + gap, y + 1),
                'happy': (c([".k.", "k.k"]), None, x, x + gap, y), 'shut': (c(["k..", ".kk", "k.."]), c(["..k", "kk.", "..k"]), x, x + gap, y)}
    return {'dot': (["wk", "kk", "kk"], None, x, x + gap, y), 'left': (["kw", "kk", "kk"], None, x - 1, x + gap - 1, y), 'right': (["wk", "kk", "kk"], None, x + 1, x + gap + 1, y), 'blink': (["kk"], None, x, x + gap, y + 2),
            'happy': ([".k.", "k.k"], None, x - 1, x + gap, y + 1), 'shut': (["k..", ".kk", "k.."], ["..k", "kk.", "..k"], x - 1, x + gap, y)}
def lips(x, y, cat=False):    # x = the middle
    s = ["m.mm.m", ".m..m."] if cat else ["m..m", ".mm."]
    return {'smile': (s, x - len(s[0]) // 2, y), 'grin': (["mmmmmm", ".mttm."] if cat else ["mmmm", ".tt."], x - (3 if cat else 2), y), 'o': ([".mm.", ".mm."], x - 2, y), 'wavy': ([".m.m.", "m.m.m"], x - 2, y),
            'pant': (["mmmmmm", ".tttt.", "..tt.."] if cat else ["mmmm", "mttm", ".tt."], x - (3 if cat else 2), y), 'tongue': (["mmmm", ".tt.", ".t.."], x - 2, y), 'flat': ([".mm."], x - 2, y + 1)}
