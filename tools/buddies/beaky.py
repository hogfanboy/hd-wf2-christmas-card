# Beaky: a round blue bird that is mostly beak, with a red crest and red wing tips. An original drawing, no team's logo or
# mascot. Only what differs from the golden buddy (tools/make-buddy.py, here m); the rest stays the same.
def setup(m):
    m.MAT.update({
        'Y': ((30, 95, 255), (6, 18, 120), (190, 225, 255), 0.7),       # feathers
        'H': ((60, 130, 255), (10, 30, 140), (200, 230, 255), 0.6),     # wing that holds things
        'F': ((250, 36, 48), (120, 0, 30), (255, 200, 190), 0.7),       # red feathers
        'U': ((255, 205, 30), (215, 95, 0), (255, 255, 225), 0.9),      # beak
        'A': ((245, 140, 5), (150, 55, 0), (255, 210, 120), 0.4),       # lower beak
    })
    P = m.piece
    WING = ["..HH", ".HHH", "HHHH", "HHHH", "FFF.", "FF.."]
    PATCH = [".CCCC.", "CCCCCC", "CCCCCC", "CCCCCC", ".CCCC."]
    # the beak points where he walks and sticks out past the body; everything held or worn on that side makes room for it
    UP = ["..UUUUUU..........", ".UUUUUUUUUUU......", "UUUUUUUUUUUUUUU...", "UUUUUUUUUUUUUUUUU.", "UUUUUUUUUUUUUUUUUU", "UUUUUUUUUUUUUUUUUU", "..............UUUU", "...............UU."]
    LOW = ["AAAAAAAAAAAAA", ".AAAAAAAAAAA.", "...AAAAAAA..."]
    flip = lambda art: [r[::-1] for r in art]
    def bird():
        return P((m.WALK_BODY, 0, 0, 'sphere'),
                 (m.rows([12, 12, 10, 8], 'C'), 0, 14, 'sphere', (3, -6, 17, 5)),
                 (PATCH, 4, 4, 'sphere'), (PATCH, 11, 4, 'sphere'),
                 (WING, -2, 9, 'inflate'))
    m.CHEEK = [(1, 9), (2, 9), (1, 10), (2, 10)]
    def cheeks(col, a):
        p = bird()
        for x, y in m.CHEEK: p.tint(m.WX0 + x, m.WY0 + y, 1, 1, col, a)
        for y in range(p.h):
            for x in range(p.w):
                if (x - m.WX0, y - m.WY0) not in m.CHEEK: p.c[y][x] = None
        return p
    eyes = lambda a, y, dx=2, b=None: (lambda: m.eyes2(a, b or a, 4 + dx, 11 + dx, y))
    # the beak belongs to the mouth, so it opens: lower half, mouth, upper half on top
    def beak(gap, tongue=False):
        def draw():
            mouth = ['m' * 13] * gap
            if tongue: mouth[-1] = 'mmmtttttttmmm'
            return P((LOW, 8, 12 + gap, 'cylh'), *([(mouth, 8, 13)] if gap else []), (UP, 7, 7, 'sphere', (0, 0, 18, 9)))
        return draw
    W_HAND = (["FFF.", "FFFF", ".FFF"], -2, 9, 'sphere')
    walk = {
        'BODY': bird, 'CHEEKS': lambda: cheeks((255, 70, 100), .5), 'CHEEKS_COLD': lambda: cheeks((120, 190, 255), .6), 'CHEEKS_HOT': lambda: cheeks((255, 50, 50), .75),
        'TOP': lambda: P((["....FFF...", "...FFFF...", "F..FFF.FFF", "FFFFFFFFF.", "FFFFFFFF..", ".FFFFFFF..", "..FFFFF..."], 5, -5, 'inflate')),
        'EYES': eyes(["kkk", "kwk", "kkk"], 5), 'EYES_RIGHT': eyes(["kkk", "kwk", "kkk"], 5, 3), 'EYES_UP': eyes(["kwk", "kkk", "kkk"], 4),
        'EYES_BLINK': eyes(["kkkk"], 6, 1), 'EYES_HAPPY': eyes([".kk.", "kkkk", "k..k"], 4, 1),
        'EYES_SHUT': eyes(["kk..", "..kk", "kk.."], 4, 1, ["..kk", "kk..", "..kk"]),
        'SMILE': beak(0), 'WAVY': beak(0), 'GRIN': beak(2, True), 'OH': beak(2), 'PANT': beak(2, True), 'WHISTLE': beak(1),
        'HAND': lambda: P((["...FFF", "..FFFF", ".HHHHH", ".HHHH.", "HHHH.."], 17, 3, 'inflate')),
        'BAND': lambda: P((m.rows([14, 16], 'R'), 0, 1, 'cylh')),
        'MUFFS': lambda: P((m.earmuff_band(), -2, -2, 'sphere', (0, -4, 24, 20)), ([".CCC", "CCCC", "CCCC", "CCCC", ".CCC"], -3, 4, 'sphere'), (["CCC.", "CCCC", "CCCC", "CCCC", "CCC."], 19, 3, 'sphere')),
        'UMB_SHUT': lambda: P((flip(["..g", ".TT", "TTC", "TTC", "TTC", "TTC", "TTC", "TTC", "TT.", ".C."]), -1, -2, 'cylh'), W_HAND),
        'UMB_HALF': lambda: P((flip(["........g......", ".....TTCCTT....", "...TTTCCCTTT...", "..CTTTCCCTTTC..", ".CCTTTCCCTTTCC."]), -6, -6, 'dome', (0, 0, 15, 9)), (["g"] * 11, 0, -1, 'cylh'), W_HAND),
        'UMB': lambda: P((m.umbrella(), -5, -6, 'dome', (0, -1, 30, 16)), (["g"] * 10, 0, 1, 'cylh'), W_HAND),
        'SHADES': lambda: P((m.SHADES, 1, 3)), 'SHADES_GLINT': lambda: P((m.SHADES[:1] + ["fvccvvvffffvccvvvf", "fvcuuuvf..fvcuuuvf"] + m.SHADES[3:], 1, 3)),
    }
    m.POSES = [(n, walk.get(n[5:], f) if n.startswith('WALK_') else f) for n, f in m.POSES]
    m.COLORS = [(255, 180, 20), (200, 95, 0), (60, 130, 255), (10, 40, 150)]
