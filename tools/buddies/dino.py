from buddykit import *
def setup(m):
    m.MAT.update({'Y': ((0, 205, 175), (0, 70, 90), (210, 255, 245), .6), 'H': ((20, 215, 185), (0, 80, 95), (210, 255, 245), .6), 'Z': ((255, 240, 150), (170, 130, 50), (255, 255, 230), .4),
                  'E': ((255, 120, 20), (170, 40, 0), (255, 230, 170), .6), 'T': ((255, 120, 20), (170, 40, 0), (255, 230, 170), .6)})
    spikes = ["....EE", ".EEEEE", "..EEEE", "....EE", "EEEEEE", ".EEEEE", "...EEE", "EEEEEE", ".EEEEE", "...EEE"]
    tail = ["Y.......", "YY......", ".YYY....", ".YYYYYY.", "..YYYYYY", "...YYYYY", "....YYYY"]
    body = [(spikes, -4, 1, 'cylh', (0, -4, 6, 16)), (tail, -8, 10, 'sphere', (0, -3, 12, 8)), (m.rows([10, 14, 16, 18, 18] + [20] * 7 + [18, 18, 16, 16, 14, 10], 'Y'), 0, 0, 'sphere'),
            (["YYYYYYYYYYYY.", "YYYYYYYYYYYYY", "YYYYYYYYYYYYY", "YYYYYYYYYYYYY", ".YYYYYYYYYYY."], 9, 7, 'sphere', (-1, 0, 13, 6)), (["f", "."], 19, 8), (["f"], 17, 8),
            (m.rows([10, 10, 8, 8], 'Z', 12), 4, 14, 'cylh')]
    P = m.piece
    t = lambda a: (lambda: P((a, 9, 11)))
    kit(m, body, WHITE, {}, 11, cheek=[(x, y) for y in (10,) for x in (2, 3, 4)], ey=3, el=5, er=12, up=2, extra={
        'TOP': lambda: P((["....E....", "...EE..E.", "E..EEE.EE", "EEEEEEEEE"], 5, -3, 'inflate')),
        'SMILE': t(["m...........", ".mmmmmmmmmmm", "...w...w...."]), 'GRIN': t(["mmmmmmmmmmmm", ".mwmmwmmwmm.", ".mtttttttm..", "..mmmmmmm..."]), 'OH': t(["...mmmmmmm..", "...mmmmmmm..", "....mmmmm..."]),
        'WAVY': t(["mm..mm..mm..", "..mm..mm..mm"]), 'PANT': t(["mmmmmmmmmmmm", ".mttttttmm..", "...tttt.....", "...tttt....."]), 'WHISTLE': t([".........mm.", "........m..m", ".........mm."]),
        'SHADES': lambda: P((m.SHADES, 2, 2)), 'SHADES_GLINT': lambda: P((m.SHADES[:1] + ["fvccvvvffffvccvvvf", "fvcuuuvf..fvcuuuvf"] + m.SHADES[3:], 2, 2))})
    m.COLORS = [(0, 190, 165), (255, 240, 150), (20, 215, 185), (0, 110, 110)]

    # ---------- the one that pops in (16 x 15) ----------
    pop(m, [(["..EE", "EEEE", ".EEE", "..EE", "EEEE", ".EEE", "..EE"], -3, 2, 'cylh', (0, -3, 4, 12)), (m.BODY, 0, 0, 'sphere'), (["ZZZZZZZZ", ".ZZZZZZ."], 4, 13, 'cylh')], dots(4, 4, 6, True),
        {'smile': (["m........", ".mmmmmmmm", "..w...w.."], 8, 10), 'grin': (["mmmmmmmmm", "mwmmwmmwm", ".mttttmm."], 8, 10), 'o': (["mmmmm", "mmmmm"], 11, 10), 'wavy': (["mm..mm..m", "..mm..mm."], 8, 10),
         'pant': (["mmmmmmmmm", ".mttttmm.", "..tttt..."], 8, 10), 'tongue': (["mmmmmmmmm", "..tttt...", "..ttt...."], 8, 10), 'flat': (["mmmmmmm"], 9, 11)},
        front=[(["YYYYYYYYY.", "YYYYYYYYYY", "YYYYYYYYYY", "YYYYYYYYYY", ".YYYYYYYY."], 8, 8, 'sphere', (-2, 0, 10, 5)), (["f"], 16, 8), (["f"], 14, 8)], top=[(["...E...", ".E.EE.E", "EEEEEEE"], 4, -2, 'inflate')], cheek=((1, 9), (2, 9), (3, 9)))
    # ---------- one P5 (11 x 10, one letter per LED) ----------
    small(m, {'1': (120, 255, 225), '2': (0, 205, 175), '3': (0, 120, 130), 'H': (60, 230, 200), 'D': (0, 190, 165), 'd': (255, 240, 150), 'p': (90, 190, 160), 'C': (255, 240, 150), 'E': (255, 120, 20), 'T': (255, 120, 20)}, {
        'BODY': (-3, 0, ["......12222.....", "..E.111222222...", ".EE.112222222...", "..E1122222222...", ".EE12222222222..", "..E122222222f22.", "...2222222222222", "2..2222222222223", "22.2222222222233", ".222CCCCC2333..."]),
        'TOP': (3, -2, [".E..E..", "EEE.EEE"]), 'EYES': (0, 0, ["ww..ww.", "wk..wk.", "wk..wk."]), 'EYES_UP': (0, 0, ["wk..wk.", "ww..ww."]), 'BLINK': (0, -1, ["kk..kk."]), 'HAPPY': (0, 0, [".k...k..", "k.k.k.k."]), 'SHUT': (0, 1, ["kkk.kkk"]),
        'SMILE': (3, 1, ["mmmmmm"]), 'GRIN': (2, 1, ["mmmmmmmm", "mwmwmwm."]), 'OH': (4, 1, ["mmm", "mmm"]), 'WAVY': (2, 1, ["mm.mm.m", "..m..m."]), 'WHISTLE': (3, 1, ["mm", "mm"])})
