# The bluebird: a round blue bird with a red crest and wings, a cream tummy and a big yellow beak. An original drawing,
# no team's logo or mascot. Only what differs from the golden buddy (tools/make-buddy.py, here m); the rest stays the same.
def setup(m):
    m.MAT.update({
        'Y': ((30, 95, 255), (6, 18, 120), (190, 225, 255), 0.7),       # feathers
        'H': ((245, 40, 50), (120, 0, 28), (255, 200, 190), 0.6),       # wing tip that holds things
        'F': ((250, 36, 48), (120, 0, 30), (255, 200, 190), 0.7),       # red feathers
        'U': ((255, 205, 30), (215, 105, 0), (255, 255, 225), 0.9),     # beak
        'A': ((235, 130, 5), (150, 60, 0), (255, 210, 120), 0.4),       # lower beak
    })
    P = m.piece
    WING = ["..FF", ".FFF", "FFFF", "FFFF", "FFF.", "FF.."]
    BEAK = [".UUUU.", "UUUUUU", "UUUUUU", "UUUUUU", ".UUUU.", "..UU.."]
    PATCH = [".CCCC.", "CCCCCC", "CCCCCC", "CCCCCC", "CCCCCC", ".CCCC."]
    def bird():
        return P((m.WALK_BODY, 0, 0, 'sphere'),
                 (m.rows([8, 10, 10, 10, 8], 'C'), 0, 13, 'sphere', (3, -6, 17, 5)),                       # tummy
                 (PATCH, 3, 4, 'sphere'), (PATCH, 11, 4, 'sphere'),                                        # round the eyes
                 (WING, -2, 9, 'inflate'), ([r[::-1] for r in WING], 18, 9, 'inflate'),
                 (BEAK, 7, 8, 'sphere'))
    m.CHEEK = [(x, y) for y in (10, 11) for x in (3, 4, 15, 16)]
    def cheeks(col, a):
        p = bird()
        for x, y in m.CHEEK: p.tint(m.WX0 + x, m.WY0 + y, 1, 1, col, a)
        for y in range(p.h):
            for x in range(p.w):
                if (x - m.WX0, y - m.WY0) not in m.CHEEK: p.c[y][x] = None
        return p
    eyes = lambda a, y, lx=5, rx=12, b=None: (lambda: m.eyes2(a, b or a, lx, rx, y))
    def beak(mouth):              # open: the mouth under the upper half, then the lower half
        return lambda: P((mouth, 7, 13), ([".AAAA.", "..AA.."], 7, 13 + len(mouth), 'sphere'))
    walk = {
        'BODY': bird, 'CHEEKS': lambda: cheeks((255, 70, 100), .5), 'CHEEKS_COLD': lambda: cheeks((120, 190, 255), .6), 'CHEEKS_HOT': lambda: cheeks((255, 50, 50), .75),
        'TOP': lambda: P((["....FFF...", "...FFFF...", "F..FFF.FFF", "FFFFFFFFF.", "FFFFFFFF..", ".FFFFFFF..", "..FFFFF..."], 5, -5, 'inflate')),
        'EYES': eyes(["kkk", "kwk", "kkk", "kkk"], 5), 'EYES_RIGHT': eyes(["kkk", "kwk", "kkk", "kkk"], 5, 6, 13), 'EYES_UP': eyes(["kwk", "kkk", "kkk"], 4),
        'EYES_BLINK': eyes(["kkkk"], 7, 4, 12), 'EYES_HAPPY': eyes([".kk.", "kkkk", "k..k"], 5, 4, 12),
        'EYES_SHUT': eyes(["kk..", "..kk", "kk.."], 5, 4, 12, ["..kk", "kk..", "..kk"]),
        'SMILE': lambda: P((["m....m", ".mmmm."], 7, 11)), 'GRIN': beak([".mmmm.", ".mttm."]), 'OH': beak([".mmmm.", ".mmmm."]), 'WAVY': lambda: P((["mm..mm", "..mm.."], 7, 11)),
        'PANT': beak([".mmmm.", ".mttm."]), 'WHISTLE': beak([".mmmm."]),
        'HAND': lambda: P((["...HHH", "..HHHH", ".HHHHH", ".HHHH.", "HHHHH.", "HHHH..", "HHH...", "HH...."], 17, 3, 'inflate')),
        'SHADES': lambda: P((m.SHADES, 1, 4)), 'SHADES_GLINT': lambda: P((m.SHADES[:1] + ["fvccvvvffffvccvvvf", "fvcuuuvf..fvcuuuvf"] + m.SHADES[3:], 1, 4)),
    }
    m.POSES = [(n, walk.get(n[5:], f) if n.startswith('WALK_') else f) for n, f in m.POSES]
    m.COLORS = [(255, 180, 20), (200, 95, 0), (245, 40, 50), (150, 0, 35)]
