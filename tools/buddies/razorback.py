# The razorback: a red wild hog with a flaming crest, tusks and a curly tail. An original drawing, no team's logo or mascot.
# Only what differs from the golden buddy (tools/make-buddy.py, here m); all clothes and toys not named here stay the same.
from buddyart import *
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
    P = m.piece
    glint = ["fvccvvvffffvccvvvf", "fvcuuuvf..fvcuuuvf"]
    walk = {
        'SHADES': lambda: P((m.SHADES, 1, 4)), 'SHADES_GLINT': lambda: P((m.SHADES[:1] + glint + m.SHADES[3:], 1, 4)),
        'HAT': lambda: P((m.rows([10, 14, 16, 18, 18], 'B'), 0, -2, 'dome', (0, 0, 20, 8)), (m.rows([20, 20], 'C'), 0, 3, 'cylh'), ([".CCC.", "CCCCC", "CCCCC", ".CCC."], 7, -6, 'sphere')),
        'BAND': lambda: P((m.rows([18, 18], 'C'), 0, 2, 'cylh')), 'SCARF': lambda: P((m.rows([18, 16, 14], 'T'), 0, 15, 'cylh')),
        'HOL_XMAS': lambda: P((recolor(m.WALK_SANTA, R='N'), 0, -6, 'dome', (0, 0, 20, 12)), (m.rows([20, 20], 'C'), 0, 3, 'cylh'), ([".CC.", "CCCC", "CCCC", ".CC."], 18, 0, 'sphere')),
        'HOL_HEART': lambda: P((recolor(m.WALK_HEART, R='P'), 3, -5, 'inflate'), (recolor(m.WALK_HEART, R='P'), 12, -5, 'inflate'), (["l........l", "l........l"], 5, 0), (m.rows([14, 16], 'P'), 0, 2, 'cylh')),
    }
    m.POSES = [(n, walk.get(n[5:], f) if n.startswith('WALK_') else pose(n, f)) for n, f in m.POSES]
    other = lambda p: [(20 - x, y) for x, y in p]
    ears = [q for r, p, z, d in (('red', [(-2.4, -4.2), (6.5, -.8), (-.4, 5.5)], -1, .9), ('inear', [(-1.2, -2.4), (3.8, .3), (.2, 3.4)], 0, .4)) for w in (p, other(p)) for q in tri(r, w, z, d)]
    parts = (ball('red', 10, 14.4, -5, 8, 4.4) + chain('red', [(17.5, 14), (21, 13), (22.8, 11.4), (21.6, 9.6), (20.2, 11)], -6, 1, .8, 14) + ears +
             ball('red', 10, 7, 0, 9.6, 7.2, 6, tag='head') + ball('red', 3.8, 10.6, 0, 4.2, 3.8, 5, tag='head') + ball('red', 16.2, 10.6, 0, 4.2, 3.8, 5, tag='head') +
             ball('red', 10, 12.4, 1.5, 6.4, 2.9, 3, tag='head') + ball('pink', 10, 10.6, 4.5, 5.2, 2.7, 3))
    crest = [q for z, p in enumerate(([(5, -2.6), (3.4, 2.4), (8, 2.4)], [(16.8, -3), (10, 2.4), (15.2, 2.4)], [(8.2, -4.8), (4.6, 2.4), (10.6, 2.4)], [(14.8, -5), (8.6, 2.4), (13.8, 2.4)],
             [(11.8, -6.8), (6.4, 2.4), (12.4, 2.4)], [(10.4, 4.4), (7, 2.3), (13, 2.3)], [(6, 3.6), (4, 2.3), (8, 2.3)], [(14.4, 3.6), (12, 2.3), (15.6, 2.3)])) for q in tri('flame', p, z, .6, tag='top')]
    def soft(c, ox, oy, s):                      # the snout: no white shine, it would run into the eyes and tusks
        for r in c:
            for i, v in enumerate(r):
                if v and v in RAMP['pink'][4 if s == 1 else 5:]: r[i] = INK['z' if s == 1 else 'Z']
    hoof = lambda x: ball('red', x, 17.6, -2.5, 2.3, 3.2, 2.2, tag=x) + ball('hoof', x + .2, 19.8, -1.3, 2.5, 1.3, 2, tag=x)
    eye = ["DDD........", "DDDDDD.....", ".DDDDDDDD..", "wwwwDDDDDDD", "wwwwkkkDDDD", "wwwkwwkkwD.", "wwwkwwkkw..", ".wwkkkkkw..", ".wwwkkkww..", "...wwww...."]
    tusk = ["cc....", "cwc...", "cwcc..", "cwwcc.", ".cwwcc", ".cwwwc", "..ccc."]
    art(m, parts, [(["DD..DD", "DD..DD"], 7, 10), (["c..", "cc.", ".cc"], 2, 11), (["..c", ".cc", "cc."], 15, 11)],
        {'EYES': pair(["DDD..", "wwDDD", "wkkwD", "wkkw.", ".ww.."], 4, 11, 3), 'EYES_RIGHT': pair(["DDD..", "wwDDD", "wwkkD", "wwkk.", ".ww.."], 4, 11, 3, ["..DDD", "DDDww", "Dwwkk", ".wwkk", "..ww."]),
         'EYES_UP': pair(["DDDD.", "wkkw.", "wkkw.", "wwww.", ".ww.."], 4, 11, 2), 'EYES_BLINK': pair(["DDD..", "..DDD", ".....", "DDDD."], 4, 11, 3),
         'EYES_HAPPY': pair([".DD..", "D..D.", "D..D."], 4, 11, 4), 'EYES_SHUT': pair(["DD...", "..DD.", "DD..."], 4, 11, 4)},
        {'SMILE': [(["D..........D", ".DDDDDDDDDD."], 4, 13)], 'GRIN': [(["D..........D", "..DwwwwwwD..", "..DDDDDDDD.."], 4, 13)], 'OH': [([".DDDD.", "DDTTDD", ".DDDD."], 7, 13)],
         'WAVY': [(["DD..DD..DD", "..DD..DD.."], 5, 13)], 'PANT': [([".DDDDDDDD.", "..DttttD..", "...tttt..."], 5, 13)], 'WHISTLE': [([".DD.", ".DD."], 8, 13)]},
        [(2, 9), (3, 9), (16, 9), (17, 9)], hoof(5) + hoof(15),
        {'BODY': [(["DDD....DDD", "DDDD..DDDD", "DDDD..DDDD", ".DD....DD."], 15, 20), (tusk, 5, 21), (flip(tusk), 29, 21)], 'EYES': pair(eye, 7, 22, 5),
         **{n: [(["DD....................DD", ".DDD................DDD.", "..DDDDDDDDDDDDDDDDDDDD..", "....DDDDDDDDDDDDDDDD...."], 8, 25)] for n in ('SMILE', 'GRIN')}},
        top=crest, up=1, bias=.06, fix=soft, paint=lambda x, y, p: ('flame', (1.6 - y) * .62) if p['tag'] == 'top' else None)
    m.COLORS = [(190, 14, 38), (84, 66, 86), (228, 32, 44), (144, 6, 30)]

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
