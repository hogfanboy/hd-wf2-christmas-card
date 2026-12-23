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
    m.REACH = (5, 4)              # his toys go in front of the beak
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
        'BAND': lambda: P((m.rows([14, 16], 'C'), 0, 1, 'cylh')),
        'MUFFS': lambda: P((m.earmuff_band(), -2, -2, 'sphere', (0, -4, 24, 20)), ([".CCC", "CCCC", "CCCC", "CCCC", ".CCC"], -3, 4, 'sphere'), (["CCC.", "CCCC", "CCCC", "CCCC", "CCC."], 19, 3, 'sphere')),
        'UMB_SHUT': lambda: P((flip(["..g", ".TT", "TTC", "TTC", "TTC", "TTC", "TTC", "TTC", "TT.", ".C."]), -1, -2, 'cylh'), W_HAND),
        'UMB_HALF': lambda: P((flip(["........g......", ".....TTCCTT....", "...TTTCCCTTT...", "..CTTTCCCTTTC..", ".CCTTTCCCTTTCC."]), -6, -6, 'dome', (0, 0, 15, 9)), (["g"] * 11, 0, -1, 'cylh'), W_HAND),
        'UMB': lambda: P((m.umbrella(), -5, -6, 'dome', (0, -1, 30, 16)), (["g"] * 10, 0, 1, 'cylh'), W_HAND),
        'LAMP': lambda: P((flip(["....k", "...k.", "..k..", ".k...", "k....", "k....", "k....", "k....", "k...."]), -3, 11), (["..R..", ".RRR.", "RRRRR", "RRRRR", "RRRRR", "RRRRR", "RRRRR", "RRRRR"], -4, 12, 'cylh'),
                          (["ywy", "www", "wow", "yoy"], -3, 15), W_HAND),
        'MASK': lambda: P((["bbbbbb", "......", "bbbbbb"], 1, 9), ([r.replace('U', 'W') for r in UP[:6]] + ["WWWWWWWWWWWWWWWWWW", ".WWWWWWWWWWWWW.WW."], 7, 7, 'sphere', (0, 0, 18, 10)), (["bbbbbbbbbbb", "...........", "bbbbbbbbbbb"], 9, 10)),
        'HOL_FATHERS': lambda: P((["RR......RR", "RRRR..RRRR", "RRRRRRRRRR", "RRRR..RRRR", "RR......RR"], 5, 14, 'cylh'), (["yy", "yy", "yy"], 9, 15)),
        'SHADES': lambda: P((m.SHADES, 1, 3)), 'SHADES_GLINT': lambda: P((m.SHADES[:1] + ["fvccvvvffffvccvvvf", "fvcuuuvf..fvcuuuvf"] + m.SHADES[3:], 1, 3)),
    }

    # ---------- the one that pops in (16 x 15) ----------
    X, Y = m.BX, m.BY
    m.EYES = {
        'dot':   (["kkk", "kwk", "kkk"], None, 4, 10, 5), 'left':  (["kkk", "kwk", "kkk"], None, 3, 9, 5), 'right': (["kkk", "kwk", "kkk"], None, 5, 11, 5),
        'blink': (["kkkk"], None, 4, 10, 6), 'happy': ([".kk.", "k..k"], None, 4, 10, 5), 'shut':  (["kk..", "..kk", "kk.."], ["..kk", "kk..", "..kk"], 4, 10, 5),
    }
    m.HAND = ["HHF", "HFF"]                                # his things are in the wing on the left
    head = {'bare': True}
    patch = [".CCC.", "CCCCC", "CCCCC", "CCCCC", "CCCCC"]
    up = [".UUU..........", "..UUUUUU......", ".UUUUUUUUUUU..", "UUUUUUUUUUUUU.", "UUUUUUUUUUUUUU", "...........UUU", "............U."]
    def body(p):
        p.shape(m.BODY, X, Y, 'sphere')
        p.shape(["CCCCCCCC", ".CCCCCC."], X + 4, Y + 13, 'cylh')
        p.shape(patch, X + 3, Y + 4, 'sphere'); p.shape(patch, X + 9, Y + 4, 'sphere')
        if head['bare']: p.shape(["...FF..", "F.FFF.F", "FFFFFFF", "FFFFFF.", ".FFFF.."], X + 4, Y - 4, 'inflate')
        return p
    def face(p, eyes='dot', mouth='smile', blush=(255, 70, 100), blush_a=0.5, eyes_only=False):
        l, r, lx, rx, ey = m.EYES[eyes]
        p.flat(l, X + lx, Y + ey); p.flat(r or l, X + rx, Y + ey)
        if blush: p.tint(X + 1, Y + 9, 2, 1, blush, blush_a)
        gap = {'grin': 1, 'o': 1, 'pant': 1, 'tongue': 1}.get(mouth, 0)
        p.shape(["AAAAAAAAAA", ".AAAAAAAA."], X + 6, Y + 11 + gap, 'cylh')
        if gap: p.flat(["mmmmmmmmmm" if mouth == 'o' else "mmttttttmm"], X + 6, Y + 12)
        if mouth == 'tongue': p.flat(["tttt", ".tt."], X + 8, Y + 13)
        p.shape(up, X + 6, Y + 7, 'sphere', box=(0, 0, 14, 7))
        return p
    m.body, m.face = body, face
    def rain(eyes='dot', mouth='smile'):                   # the umbrella in the left wing
        p = face(body(m.Pose()), eyes, mouth)
        p.shape(m.UMB, X - 5, Y - 11, 'dome', box=(0, 1, 24, 18))
        for y in range(Y - 3, Y + 12): p.c[y][X - 1] = (70, 70, 85)
        p.shape(["HFF", "FFF"], X - 2, Y + 8, 'sphere'); p.shift = 2
        return p
    def snow(eyes='dot', mouth='smile', flake=True):       # a flake above the beak
        p = face(body(m.Pose()), eyes, mouth)
        p.shape(m.BEANIE, X + 1, Y - 3, 'dome', box=(0, 0, 14, 5)); p.shape(m.BRIM, X, Y + 1, 'cylh'); p.shape(["CCC", "CCC", "CCC"], X + 6, Y - 6, 'sphere')
        p.shape([".TTTTTTTTTTTTTT.", "..TTTTTTTTTTTT.."], X, Y + 13, 'cylh'); p.shape(["TT", "TT", "TT", "CC"], X, Y + 14, 'cylh')
        if flake: p.flat(["..w..", "w.w.w", ".wbw.", "w.w.w", "..w.."], X + 17, Y)
        p.shape(["HHF", "HFF"], X - 2, Y + 8, 'sphere'); p.shift = 3
        return p
    def newyear(eyes='dot', mouth='smile', horn=0):        # the horn in his beak
        p = m.party_hat(face(body(m.Pose()), eyes, 'smile' if horn else mouth), 'V', 'L', (255, 255, 255))
        if horn: p.shape(["LVLV.", "LVLVL", "LVLV."], X + 19, Y + 10, 'cylh'); p.flat([".u", "u."], X + 23, Y + 8)
        p.shift = 5
        return p
    m.rain, m.snow, m.newyear = rain, snow, newyear
    def pose(name, fn):                                    # the crest only without a hat; what's blue on others is red on him
        def draw():
            head['bare'] = name.startswith(('SUN', 'CLOUD', 'RAIN', 'COLD', 'HOT', 'HOL_FATHERS'))
            blue = m.MAT['B']
            red = m.MAT['R']
            if name.startswith('HOL_FATHERS'): m.MAT['B'] = red
            if name.startswith('HOT'): m.MAT['R'] = m.MAT['C']     # (a white sweatband under the red crest)
            try: return fn()
            finally: m.MAT['B'], m.MAT['R'] = blue, red
        return draw
    m.POSES = [(n, walk.get(n[5:], f) if n.startswith('WALK_') else pose(n, f)) for n, f in m.POSES]
    m.COLORS = [(255, 180, 20), (200, 95, 0), (60, 130, 255), (10, 40, 150)]

    # ---------- one P5 (11 x 10, one letter per LED) ----------
    m.INKS = {'1': (110, 175, 255), '2': (35, 100, 255), '3': (12, 45, 175), 'H': (90, 160, 255), 'D': (255, 170, 20), 'd': (200, 95, 0), 'p': (150, 90, 220),
              'C': (255, 246, 226), 'z': (255, 36, 48), 'i': (255, 236, 110), 'j': (255, 200, 25), 'q': (240, 125, 0)}
    m.SMALL = {
        'BODY': (-1, 0, ["....12222.......",
                         "..111222222.....",
                         "..112222222.....",
                         ".11222222223....",
                         ".12222222223....",
                         ".1222iiijjj.....",
                         "H222iiijjjjjj...",
                         "Hz22iijjjjjjjjq.",
                         ".z222qqqqqq3.qqq",
                         "....CCCCC.....q."]),
        'TOP': (3, -3, ["...zz..", "zzzzz.z", "zzzzzz.", ".zzzz.."]),
        'EYES': (0, 0, ["www.www", "wkk.wkk", "wkk.wkk"]), 'EYES_UP': (0, 0, ["wkk.wkk", "wkk.wkk", "www.www"]), 'BLINK': (0, -1, ["www.www", "kkk.kkk"]),
        'HAPPY': (2, 0, ["www.www", "wkw.wkw", "kwk.kwk"]), 'SHUT': (2, 0, ["kww.wwk", "wkk.kkw", "kww.wwk"]),
        'SMILE': (0, 2, ["."]), 'WAVY': (0, 2, ["."]), 'GRIN': (0, 2, ["mmtttttm", ".qqqqqq."]), 'OH': (-1, 2, ["mmmmmmmm", ".qqqqqq."]), 'WHISTLE': (-2, 2, ["mmmmmmmm", "..qqqq.."]),
        'HAND': (0, 0, [".zz", "HHz", "H.."]),
        'BAND': (0, 0, ["wwwwwwwww", "sssssssss"]),
        'MUFFS': (0, 0, ["....TTTTTTT....", "..TTT.....TTT..", ".TT.........TT.", "wwT.........Tww", "www.........www", "www............", ".ss............"]),
        'UMB': (0, 0, [".....TwwwT.....", "...TTwwwwwTT...", ".wTTTwwwwwTTTw.", "wwTTTwwwwwTTTww"] + [".g............."] * 4 + [".zz............"] * 2),
        'UMB_HALF': (-12, 0, ["...T...", ".TTwTT.", "TTTwTTT", "...g...", "...g...", "...g...", "..zz...", "..zz..."]), 'UMB_SHUT': (-11, 0, ["TT", "wT", "wT", "TT", "g.", "zz", "zz"]),
        'LAMP': (-13, 0, ["..zz", "RRR.", "ywy.", "yoy.", "RRR."]),
        'MASK': (3, 0, ["..wwwwww...", ".wwwwwwwww.", "wwwwwwwwwww", ".ssssss.sss"]),
        'FATHERS': (0, 0, ["RR...RR", "RRRyRRR", "RR...RR"]),
    }
