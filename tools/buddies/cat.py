from buddykit import *
def setup(m):
    m.MAT.update({'Y': ((255, 128, 14), (150, 40, 0), (255, 235, 170), .6), 'H': ((255, 135, 20), (160, 50, 0), (255, 235, 180), .6), 'E': ((190, 70, 0), (100, 20, 0), (255, 180, 90), .4)})
    ear = ["Y......", "YY.....", "YYYY...", "YYYYY..", "YYYYYY.", "YYYYYYY"]; pink = ["p...", "pp..", "ppp.", "ppp."]
    tail = [".EE.", "EEYY", "..YY", "..YY", "..EE", "..EE", "..YY", ".YYY", "YYY."]
    body = [([r[::-1] for r in tail][:], -4, 5, 'inflate'), (ear, 0, -4, 'sphere', (0, 0, 9, 9)), (flip(ear), 13, -4, 'sphere', (-2, 0, 7, 9)), (pink, 1, -2), (flip(pink), 15, -2),
            (m.rows([12, 16, 18, 18] + [20] * 8 + [18, 18, 16, 16, 14, 10], 'Y'), 0, 0, 'sphere'),
            (["E..EE..E", "E..EE..E", ".E.EE.E."], 6, 0, 'cylh'), (["EEE", "...", "EE."], 0, 11, 'cylh'), ([".EE", "...", ".EE"][0:0] or ["EEE", "...", ".EE"], 17, 11, 'cylh'),
            ([".CCCCCCCC.", "CCCCCCCCCC", "CCCCCCCCCC", ".CCCCCCCC."], 5, 10, 'sphere'), (["pppp", ".pp."], 8, 9)]
    ge = {k: v for k, v in WHITE.items()}
    f = lambda a: [r.replace('w', 'l') for r in a]
    for k in ('EYES', 'EYES_RIGHT', 'EYES_UP'):
        v = ge[k]; ge[k] = f(v) if isinstance(v, list) else (f(v[0]), f(v[1])) + v[2:]
    kit(m, body, ge, {'SMILE': ["m..mm..m", ".mm..mm."], 'GRIN': ["mmmmmmmm", ".mttttm.", "..mttm.."], 'OH': [".mm.", "mmmm", ".mm."], 'WAVY': ["mm..mm..", "..mm..mm"], 'PANT': ["mmmmmmmm", "..tttt..", "..tttt.."], 'WHISTLE': [".mm.", ".mm."]},
        11, cheek=[(x, y) for y in (10,) for x in (2, 3, 16, 17)], extra={})
    m.COLORS = [(255, 246, 226), (150, 130, 120), (255, 135, 20), (170, 70, 0)]

    # ---------- the one that pops in (16 x 15) ----------
    e4 = ["Y....", "YY...", "YYY..", "YYYY.", "YYYYY"]
    g = lambda d: {k: ([r.replace('w', 'l') for r in v[0]], v[1]) + v[2:] for k, v in d.items()}
    smile = lips(8, 10, True); smile['smile'] = (["m....m", ".mmmm."], 5, 10); smile['grin'] = (["mmmmmm", "mttttm"], 5, 10)
    pop(m, [(["EEE.", "E.YY", "..YY", ".YYY"], -3, 8, 'inflate'), (e4, 0, -3, 'sphere'), (flip(e4), 11, -3, 'sphere'), (["p.", "pp"], 1, -1), ([".p", "pp"], 13, -1), (m.BODY, 0, 0, 'sphere'), (["E.EE.E", ".E..E."], 5, 0, 'cylh')],
        g(dots(3, 5, 7, True)), smile, front=[([".CCCCCC.", "CCCCCCCC", ".CCCCCC."], 4, 9, 'sphere'), (["pp"], 7, 9)], cheek=((1, 9), (2, 9), (13, 9), (14, 9)))
    # ---------- one P5 (11 x 10, one letter per LED) ----------
    small(m, {'1': (255, 185, 80), '2': (255, 120, 10), '3': (185, 60, 0), 'H': (255, 150, 40), 'D': (255, 246, 226), 'd': (150, 130, 120), 'p': (255, 100, 70), 'C': (255, 246, 226), 'n': (255, 110, 140), 'e': (170, 255, 50)}, {
        'BODY': (-2, -2, ["..1.........3", "..21.......23", "..2n1.....n23", "..22123232223", "33.1222322223", "3..1222222223", "2..1222222223", "22.2222222223", ".222CCnnCC233", "...2CCCCCC33.", "...222223333.", ".....33333..."]),
        'EYES': (0, 0, ["ee...ee", "ek...ek", "ek...ek"]), 'EYES_UP': (0, 0, ["ek...ek", "ee...ee"]), 'SMILE': (-1, 1, ["m.m.m", ".m.m."]), 'GRIN': (-1, 1, ["mmmmm", ".ttt."]), 'OH': (-1, 1, ["mmm", "mmm"]), 'WAVY': (-1, 1, ["m.m.m", ".m.m."]), 'WHISTLE': (-1, 1, ["mm", "mm"])})
