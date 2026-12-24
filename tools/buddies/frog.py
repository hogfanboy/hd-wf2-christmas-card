from buddykit import *
def setup(m):
    m.MAT.update({'Y': ((110, 220, 30), (10, 90, 20), (240, 255, 190), .7), 'H': ((120, 230, 40), (10, 100, 20), (240, 255, 200), .7),
                  'Z': ((250, 245, 150), (150, 150, 40), (255, 255, 230), .4), 'T': ((255, 200, 30), (190, 90, 0), (255, 255, 220), .7)})
    bump = [".YYYYY.", "YYYYYYY", "YYYYYYY", "YYYYYYY", "YYYYYYY", "YYYYYYY", ".YYYYY."]
    ball = [".CCC.", "CCCCC", "CCCCC", "CCCCC", ".CCC."]
    body = [(m.rows([16, 18, 20, 20, 22, 22, 22, 22, 22, 22, 20, 20, 18, 16, 12], 'Y', 22), -1, 3, 'sphere', (0, -5, 22, 16)), (bump, 1, -2, 'sphere'), (bump, 12, -2, 'sphere'),
            (ball, 2, -1, 'sphere'), (ball, 13, -1, 'sphere'), (m.rows([10, 12, 10, 8], 'Z', 14), 3, 14, 'sphere', (0, -4, 14, 5)), (["n", ".", "."], 9, 7), (["n"], 11, 7)]
    leaf = [".....NNNNNNNNNNNN.....", "...NNNNNNNNNNNNNNNN...", ".NNNNNNNNNNNNNNNNNNNN.", "NNNNNNNNNNNNNNNNNNNNNN", "NNN.NNNNNNNNNNNNNN.NNN"]
    def lily():
        p = m.piece((m.rows([10, 18, 24, 28, 30, 30], 'N', 30), -5, -8, 'dome', (0, -1, 30, 14)), (["g"] * 13, 19, -2, 'cylh'), m.W_HAND)
        for x, y in [(3, -6), (2, -5), (0, -4), (-1, -3), (9, -7), (9, -6), (10, -5), (10, -4), (16, -6), (18, -5), (20, -4), (21, -3)]: p.tint(m.WX0 + x, m.WY0 + y, 1, 1, (190, 255, 60), .6)
        return m.piece() if False else flower(p)
    def flower(p):
        p.flat(["s.s.s", ".sys.", "sssss"], m.WX0 + 7, m.WY0 - 10); return p
    kit(m, body, {'EYES': ["kk", "kk", "kk"], 'EYES_RIGHT': (["kk", "kk", "kk"],) * 2 + (1, 0), 'EYES_UP': (["kk", "kk"],) * 2 + (0, -1), 'EYES_BLINK': ([".lll.", "lllll", "lllll", "kkkkk", ".lll."],) * 2 + (-2, -1),
                  'EYES_HAPPY': ([".lll.", "lkkkl", "klllk", "lllll", ".lll."],) * 2 + (-2, -1), 'EYES_SHUT': ([".lll.", "lllll", "kkkkk", "lllll", ".lll."],) * 2 + (-2, -1)},
        {'SMILE': ["m............m", ".mm........mm.", "...mmmmmmmm..."], 'GRIN': ["mmmmmmmmmmmmmm", ".mmmttttttmmm.", "...mmttttmm..."], 'OH': ["..mmmm..", ".mmmmmm.", "..mmmm.."],
         'WAVY': ["mm..mm..mm..", "..mm..mm..mm"], 'PANT': ["mmmmmmmmmmmm", ".mmmttttmmm.", "....tttt....", "....tttt...."], 'WHISTLE': [".mm.", "m..m", ".mm."]},
        my=9, ey=0, el=4, er=15, up=4, extra={'UMB': lily, 'SHADES': lambda: m.piece((m.SHADES, 1, -2)), 'SHADES_GLINT': lambda: m.piece((m.SHADES[:1] + ["fvccvvvffffvccvvvf", "fvcuuuvf..fvcuuuvf"] + m.SHADES[3:], 1, -2))})
    m.COLORS = [(255, 150, 20), (190, 90, 0), (120, 230, 40), (30, 130, 20)]

    # ---------- the one that pops in (16 x 15) ----------
    bulge = [".YYYY.", "YYYYYY", "YYYYYY", "YYYYYY", "YYYYYY", ".YYYY."]; b4 = [".CC.", "CCCC", "CCCC", ".CC."]
    m.BODY = ["..YYYYYYYYYYYY.."] + [".YYYYYYYYYYYYYY."] + ["YYYYYYYYYYYYYYYY"] * 4 + [".YYYYYYYYYYYYYY."] * 2 + ["...YYYYYYYYYY..."]
    lid = lambda a, b: ([".ll.", a, b, ".ll."], None, 1, 11, 3)
    m.UMB = [r.replace('C', 'N').replace('T', 'N').replace('g', 'P') for r in m.UMB]; m.UMB[-1] = "NNN.NNNNNNNNNNNNNNNN.NNN"   # a lily pad
    pop(m, [(bulge, 0, 2, 'sphere'), (bulge, 10, 2, 'sphere'), (m.BODY, 0, 6, 'sphere', (0, -4, 16, 10)), (["ZZZZZZZZ", ".ZZZZZZ."], 4, 13, 'cylh'), (b4, 1, 3, 'sphere'), (b4, 11, 3, 'sphere'), (["n.n"], 7, 7)],
        {'dot': (["kk", "kk"], None, 2, 12, 4), 'left': (["kk", "kk"], None, 1, 11, 4), 'right': (["kk", "kk"], None, 3, 13, 4), 'blink': lid("llll", "kkkk"), 'happy': lid("lkkl", "kllk"), 'shut': lid("kkkk", "llll")},
        {'smile': (["m..........m", ".mmmmmmmmmm."], 2, 10), 'grin': (["mmmmmmmmmm", ".mttttttm."], 3, 10), 'o': (["mmmm", "mmmm"], 6, 10), 'wavy': (["mm..mm..mm", "..mm..mm.."], 3, 10),
         'pant': (["mmmmmmmmmm", ".mttttttm.", "...tttt..."], 3, 10), 'tongue': (["mmmmmmmmmm", "...tttt...", "...ttt...."], 3, 10), 'flat': (["mmmmmmmmmm"], 3, 11)}, cheek=((1, 9), (2, 9), (13, 9), (14, 9)), under=[(["YYYYYY"] * 4, 5, 2, 'cylh')])
    # ---------- one P5 (11 x 10, one letter per LED) ----------
    small(m, {'1': (170, 255, 70), '2': (100, 215, 25), '3': (25, 125, 25), 'H': (140, 240, 50), 'D': (255, 150, 20), 'd': (190, 90, 0), 'p': (190, 150, 40), 'C': (250, 245, 150), 'T': (255, 200, 30)}, {
        'BODY': (0, -1, [".122...223.", "12222.22223", "12222.22223", "12222222223", "12222222223", "12222222223", "22222222223", "22222222233", ".222222233.", ".22CCCCC33.", "...CCCCC..."]),
        'EYES': (-1, -2, ["www...www", "wkk...wkk", "wkk...wkk"]), 'EYES_UP': (-1, -2, ["wkk...wkk", "wkk...wkk", "www...www"]), 'BLINK': (-1, -3, ["222...222", "kkk...kkk", "222...222"]),
        'HAPPY': (0, -2, ["2k2...2k2", "k2k...k2k"]), 'SHUT': (0, -1, ["kkk...kkk"]),
        'SMILE': (-2, -1, ["m.......m", ".mmmmmmm."]), 'GRIN': (-2, -1, ["mmmmmmmmm", ".mtttttm."]), 'OH': (-1, -1, [".mmm.", ".mmm."]), 'WAVY': (-2, -1, ["mm.mm.mm.", "..m..m..m"]), 'WHISTLE': (-1, -1, ["mm", "mm"]),
        'SHADES': (0, -2, ["fffffffffff", "fuVVf.fuVVf", ".fff...fff."]),
        'UMB': (0, 0, ["......PyP......", "...GGGGGGGGG...", ".GGG1GGGGG1GGG.", "GGGG.GGGGGGGGGG"] + [".............g."] * 4 + ["............HH."] * 2)})
