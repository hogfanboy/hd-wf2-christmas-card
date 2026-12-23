# The razorback: a red wild hog with white bristles, tusks and a curly tail. An original drawing, no team's logo or mascot.
# Only what differs from the golden buddy (tools/make-buddy.py, here m); all clothes and toys not named here stay the same.
def setup(m):
    m.MAT.update({
        'Y': ((232, 30, 44), (96, 0, 26), (255, 190, 180), 0.6),        # coat
        'H': ((240, 40, 50), (110, 0, 28), (255, 190, 180), 0.6),       # hand
        'Z': ((255, 170, 170), (165, 60, 85), (255, 215, 210), 0.7),    # snout
    })
    recolor = lambda art, **to: [''.join(to.get(ch, ch) for ch in r) for r in art]

    # ---------- the one that pops in (16 x 15) ----------
    m.EYES = {
        'dot':   (["www", "wkk", "wkk"], ["www", "wkk", "wkk"], 3, 10, 5),
        'left':  (["www", "kkw", "kkw"], ["www", "kkw", "kkw"], 3, 10, 5),
        'right': (["www", "wkk", "wkk"], ["www", "wkk", "wkk"], 4, 11, 5),
        'blink': (["kkk"], ["kkk"], 3, 10, 7),
        'happy': (["www", "w.w"], ["www", "w.w"], 3, 10, 5),
        'shut':  (["w..", ".ww", "w.."], ["..w", "ww.", "..w"], 3, 10, 5),
    }
    m.MOUTHS = {k: (a, x, 12) for k, (a, x, y) in m.MOUTHS.items()}
    ear = ["Y...", "YY..", "YYY.", "YYYY", ".YYY"]
    head = {'bare': True}
    def body(p):
        X, Y = m.BX, m.BY
        p.shape(ear, X, Y - 3, 'sphere'); p.shape([r[::-1] for r in ear], X + 12, Y - 3, 'sphere')
        p.shape(m.BODY, X, Y, 'sphere')
        if head['bare']: p.shape(["..C...", "..CC.C", "C.CCC.", ".CCCC.", ".CCCC.", "..CC..", "..C..."], X + 5, Y - 4, 'inflate')
        return p
    def face(p, eyes='dot', mouth='smile', blush=None, blush_a=0.5, eyes_only=False):
        X, Y = m.BX, m.BY
        l, r, lx, rx, ey = m.EYES[eyes]
        p.flat(l, X + lx, Y + ey); p.flat(r, X + rx, Y + ey)
        p.shape([".ZZZZZZ.", "ZZZZZZZZ", "ZZZZZZZZ", ".ZZZZZZ."], X + 4, Y + 8, 'sphere')
        p.flat(["m..m"], X + 6, Y + 9); p.flat(["w.", "ww"], X + 2, Y + 10); p.flat([".w", "ww"], X + 12, Y + 10)
        if not eyes_only:
            a, mx, my = m.MOUTHS[mouth]; p.flat(a, X + mx, Y + my)
        return p
    m.body, m.face = body, face
    m.BEANIE = recolor(m.BEANIE, R='B'); m.SANTA = recolor(m.SANTA, R='N')
    m.HEART = recolor(m.HEART, R='P')
    def pose(name, fn):                          # bristles only without a hat; a white sweatband
        def draw():
            head['bare'] = name.startswith(('SUN', 'CLOUD', 'RAIN', 'COLD', 'HOT', 'HOL_FATHERS'))
            red = m.MAT['R']
            if name.startswith('HOT'): m.MAT['R'] = m.MAT['C']
            try: return fn()
            finally: m.MAT['R'] = red
        return draw

    # ---------- the walking one (20 x 18, loose pieces) ----------
    X_EAR = ["YY....", "YYY...", "YYYY..", "YYYYY.", ".YYYYY", ".YYYY."]
    def hog():
        return m.piece((["C..", "CC.", ".CC", "CCC", ".CC", "CCC", ".CC", "CC."], -2, 4, 'cylh'),   # bristles down its back
                       ([".Y..", "Y..Y.", "Y.YYY", ".Y..."], -5, 10, 'cylh'),                      # curly tail
                       (X_EAR, -1, -4, 'sphere'), ([r[::-1] for r in X_EAR], 15, -4, 'sphere'), (["p.", "pp", ".p"], 1, -2), ([".p", "pp", "p."], 17, -2),
                       (m.rows([12, 16, 18, 18] + [20] * 9 + [18, 18, 16, 14, 10], 'Y'), 0, 0, 'sphere'),
                       ([".ZZZZZZZZ.", "ZZZZZZZZZZ", "ZZZZZZZZZZ", ".ZZZZZZZZ."], 6, 9, 'sphere'),
                       (["m..m", "m..m"], 9, 10), (["w.", "w.", "ww"], 4, 11), ([".w", ".w", "ww"], 16, 11))
    m.CHEEK = [(x, y) for y in (10, 11) for x in (1, 2, 17, 18)]
    def cheeks(col, a):
        p = hog()
        for x, y in m.CHEEK: p.tint(m.WX0 + x, m.WY0 + y, 1, 1, col, a)
        for y in range(p.h):
            for x in range(p.w):
                if (x - m.WX0, y - m.WY0) not in m.CHEEK: p.c[y][x] = None
        return p
    P, eyes = m.piece, lambda a, y, lx=4, rx=12: (lambda: m.eyes2(a, a, lx, rx, y))
    glint = ["fvccvvvffffvccvvvf", "fvcuuuvf..fvcuuuvf"]
    walk = {
        'BODY': hog, 'CHEEKS': lambda: cheeks((255, 90, 100), .35), 'CHEEKS_COLD': lambda: cheeks((120, 190, 255), .5), 'CHEEKS_HOT': lambda: cheeks((255, 120, 60), .6),
        'TOP': lambda: P((["...C....", "...CC.C.", ".C.CCCC.", ".CCCCCC.", "CCCCCCC.", ".CCCCCC.", "..CCCC..", "...CC...", "...C...."], 6, -6, 'inflate')),
        'EYES': eyes([".ww.", "wkkw", "wkkw", ".ww."], 5), 'EYES_RIGHT': eyes([".ww.", "wwkk", "wwkk", ".ww."], 5, 5, 13), 'EYES_UP': eyes([".kk.", "wkkw", "wwww", ".ww."], 4),
        'EYES_BLINK': eyes(["kkk"], 7, 5, 13), 'EYES_HAPPY': eyes([".kk.", "k..k", "k..k"], 5),
        'EYES_SHUT': lambda: m.eyes2(["kk..", "..kk", "kk.."], ["..kk", "kk..", "..kk"], 4, 12, 5),
        'SMILE': lambda: P((["m....m", ".mmmm."], 8, 13)), 'GRIN': lambda: P((["mmmmmm", ".tttt."], 8, 13)), 'OH': lambda: P((["mmmm", ".mm."], 9, 13)),
        'WAVY': lambda: P((["mm..mm", "..mm.."], 8, 13)), 'PANT': lambda: P((["mmmmmm", ".tttt.", ".tttt."], 8, 13)), 'WHISTLE': lambda: P(([".mm.", ".mm."], 9, 13)),
        'SHADES': lambda: P((m.SHADES, 1, 4)), 'SHADES_GLINT': lambda: P((m.SHADES[:1] + glint + m.SHADES[3:], 1, 4)),
        'HAT': lambda: P((m.rows([10, 14, 16, 18, 18], 'B'), 0, -2, 'dome', (0, 0, 20, 8)), (m.rows([20, 20], 'C'), 0, 3, 'cylh'), ([".CCC.", "CCCCC", "CCCCC", ".CCC."], 7, -6, 'sphere')),
        'BAND': lambda: P((m.rows([18, 18], 'C'), 0, 2, 'cylh')), 'SCARF': lambda: P((m.rows([18, 16, 14], 'T'), 0, 15, 'cylh')),
        'HOL_XMAS': lambda: P((recolor(m.WALK_SANTA, R='N'), 0, -6, 'dome', (0, 0, 20, 12)), (m.rows([20, 20], 'C'), 0, 3, 'cylh'), ([".CC.", "CCCC", "CCCC", ".CC."], 18, 0, 'sphere')),
        'HOL_HEART': lambda: P((recolor(m.WALK_HEART, R='P'), 3, -5, 'inflate'), (recolor(m.WALK_HEART, R='P'), 12, -5, 'inflate'), (["l........l", "l........l"], 5, 0), (m.rows([14, 16], 'P'), 0, 2, 'cylh')),
    }
    m.POSES = [(n, walk.get(n[5:], f) if n.startswith('WALK_') else pose(n, f)) for n, f in m.POSES]
    m.COLORS = [(200, 30, 45), (160, 140, 130), (230, 30, 45), (150, 15, 30)]

    # ---------- one P5 (11 x 10, one letter per LED) ----------
    m.INKS = {'1': (255, 110, 100), '2': (230, 30, 44), '3': (150, 10, 34), 'H': (255, 60, 60), 'p': (205, 25, 40), 'D': (200, 30, 45), 'd': (160, 140, 130),
              'n': (255, 170, 165), 'N': (130, 10, 45), 'C': (255, 246, 226)}
    m.SMALL = {
        'BODY': (-1, -2, [".2.........2.",
                          ".12.......23.",
                          ".112.222.233.",
                          "C.111222223..",
                          "..112222223..",
                          "C11222222223.",
                          "C12222222223.",
                          ".222nnnnn223.",
                          "322wnNnNnw23.",
                          "..222222333..",
                          "..222233333..",
                          "....33333...."]),
        'TOP': (3, -3, ["..C..", ".CC.C", ".CCC.", "..CC.", "..C.."]),
        'EYES': (0, 0, ["ww...ww", "wk...wk", "wk...wk"]), 'EYES_UP': (0, 0, ["wk...wk", "ww...ww"]),
        'SMILE': (0, 1, ["m...m", ".mmm."]), 'GRIN': (0, 1, ["mmmmm", ".ttt."]), 'OH': (0, 1, ["mmm", "mmm"]), 'WAVY': (0, 1, ["m.m.m", ".m.m."]), 'WHISTLE': (0, 1, ["mm", "mm"]),
        'HAT': (0, 0, ["....www....", "...BBBBB...", ".BBBBBBBBB.", ".BBBBBBBBB.", "wwwwwwwwwww"]), 'BAND': (0, 0, ["wwwwwwwww", "sssssssss"]),
        'XMAS': (0, 0, ["....GGGG.....", "..GGGGGGGG...", ".GGGGGGGGGGG.", ".GGGGGGGGGGww", "wwwwwwwwwwwww", "wwwwwwwwwww.."]),
        'HEART': (0, 0, ["P.P...P.P", "PPP...PPP", ".P.....P.", ".y.....y.", "PPPPPPPPP"]),
    }
