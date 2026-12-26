from buddykit import *
def setup(m):
    m.MAT.update({'Y': ((165, 185, 225), (45, 55, 105), (255, 255, 255), .7), 'H': ((180, 195, 230), (60, 70, 120), (255, 255, 255), .6), 'E': ((255, 90, 30), (150, 20, 0), (255, 220, 180), .8),
                  'X': ((14, 26, 74), (4, 8, 34), (60, 110, 200), .5)})
    body = [(["EE", "EE", "EE", "EE", "EE"], -2, 6, 'cylh'), (["EE", "EE", "EE", "EE", "EE"], 20, 6, 'cylh'),
            (m.rows([18] + [20] * 12 + [18, 16, 16, 16, 14], 'Y'), 0, 0, 'inflate'), (["XXXXXXXXXXXXXX"] + ["XXXXXXXXXXXXXXXX"] * 7 + ["XXXXXXXXXXXXXX"][0:1], 2, 3, 'cylh'),
            (["r..y..l"], 7, 15)]
    body[3] = ([".XXXXXXXXXXXXXX."] + ["XXXXXXXXXXXXXXXX"] * 8 + [".XXXXXXXXXXXXXX."], 2, 3, 'cylh')
    c = lambda *a: list(a)
    def recol(a): return [r.replace('m', 'c').replace('t', 'z') for r in a]
    P = m.piece
    kit(m, body, {'EYES': ["cccc", "cccc", "cccc"], 'EYES_RIGHT': (["cccc", "cccc", "cccc"],) * 2 + (1, 0), 'EYES_UP': (["cccc", "cccc", "cccc"],) * 2 + (0, -1), 'EYES_BLINK': (["cccc"],) * 2 + (0, 1),
                  'EYES_HAPPY': [".cc.", "cccc", "c..c"], 'EYES_SHUT': (["cc..", "..cc", "cc.."], ["..cc", "cc..", "..cc"], 0, 0)},
        {k: recol(v) for k, v in {'SMILE': ["m......m", ".mmmmmm."], 'GRIN': ["mmmmmmmm", ".mmmmmm.", "..mmmm.."], 'OH': [".mm.", "mmmm", ".mm."], 'WAVY': ["mm..mm..", "..mm..mm"], 'PANT': ["mmmmmmmm", "m.m.m.mm", "mmmmmmmm"], 'WHISTLE': [".mm.", ".mm."]}.items()},
        9, cheek=[(3, 9), (4, 9), (15, 9), (16, 9)], ey=5, extra={'TOP': lambda: P(([".r.", "rwr", "rrr"], 8, -7), (["g", "g", "g"], 9, -4, 'cylh'), (["YYYYY"], 7, -1, 'cylh'))})
    m.COLORS = [(110, 120, 160), (60, 65, 100), (180, 195, 230), (90, 100, 150)]

    # ---------- the one that pops in (16 x 15) ----------
    m.BODY = [".YYYYYYYYYYYYYY."] + ["YYYYYYYYYYYYYYYY"] * 11 + [".YYYYYYYYYYYYYY."] + ["..YYYYYYYYYYYY.."] * 2
    cc = lambda a, x, y: (recol(a), x, y); e3 = ["ccc", "ccc"]
    pop(m, [(["E"] * 4, -1, 5, 'cylh'), (["E"] * 4, 16, 5, 'cylh'), (m.BODY, 0, 0, 'inflate'), ([".XXXXXXXXXXXX."] + ["XXXXXXXXXXXXXX"] * 7 + [".XXXXXXXXXXXX."], 1, 2, 'cylh'), (["r..y..l"], 5, 12)],
        {'dot': (e3, None, 3, 10, 5), 'left': (e3, None, 2, 9, 5), 'right': (e3, None, 4, 11, 5), 'blink': (["ccc"], None, 3, 10, 6), 'happy': ([".c.", "c.c"], None, 3, 10, 5), 'shut': (["c..", ".cc", "c.."], ["..c", "cc.", "..c"], 3, 10, 5)},
        {'smile': cc(["m....m", ".mmmm."], 5, 8), 'grin': cc(["mmmmmm", ".mmmm."], 5, 8), 'o': cc(["mm", "mm"], 7, 8), 'wavy': cc(["mm..mm", "..mm.."], 5, 8), 'pant': cc(["mmmmmm", "m.mm.m"], 5, 8), 'tongue': cc(["mmmmmm", "..mm.."], 5, 8), 'flat': cc(["mmmm"], 6, 9)},
        top=[([".r.", "rwr", ".r."], 7, -5), (["g", "g"], 8, -2, 'cylh')], cheek=((2, 8), (3, 8), (12, 8), (13, 8)))
    # ---------- one P5 (11 x 10, one letter per LED) ----------
    small(m, {'1': (225, 235, 255), '2': (150, 168, 210), '3': (85, 98, 150), 'H': (190, 205, 240), 'D': (110, 120, 160), 'd': (60, 65, 100), 'p': (120, 50, 110), 'c': (120, 240, 255), 'x': (12, 22, 70), 'E': (255, 90, 30)}, {
        'BODY': (-1, 0, [".11111222223.", ".1xxxxxxxxx3.", "E1xxxxxxxxx3E", "E1xxxxxxxxx3E", "E1xxxxxxxxx3E", ".1xxxxxxxxx3.", ".1xxxxxxxxx3.", ".12xxxxxxx23.", ".22R.y.G2233.".replace('.y.', '2y2'), "..222222333.."]),
        'TOP': (5, -4, ["R", "w", "g", "g"]), 'EYES': (0, 0, ["ccx.ccx", "ccx.ccx"]), 'EYES_UP': (0, 0, ["ccx.ccx", "ccx.ccx"]), 'BLINK': (0, 0, ["ccx.ccx"]), 'HAPPY': (0, 0, [".c.....c.", "c.c...c.c"]), 'SHUT': (0, 1, [".ccc.ccc."]),
        'SMILE': (0, -1, ["c...c", ".ccc."]), 'GRIN': (0, -1, ["ccccc", ".ccc."]), 'OH': (0, -1, [".c.", ".c."]), 'WAVY': (0, -1, ["c.c.c", ".c.c."]), 'WHISTLE': (-1, -1, ["c", "c"])})
