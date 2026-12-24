from buddykit import *
def setup(m):
    m.MAT.update({'Y': ((255, 240, 215), (150, 110, 100), (255, 255, 255), .4), 'H': ((255, 240, 215), (150, 110, 100), (255, 255, 255), .4), 'E': ((170, 84, 28), (70, 24, 5), (255, 200, 140), .5)})
    ear = ["..EEE", ".EEEEE", "EEEEEE", "EEEEE.", "EEEEE.", "EEEEE.", "EEEEE.", "EEEE..", "EEEE..", ".EE..."]
    ear = [r.ljust(6, '.') for r in ear]
    body = [(["E...", "EE..", ".EE.", ".EEY", "..YY"], -4, 8, 'inflate'), (m.rows([10, 14, 16] + [18, 18] + [20] * 7 + [18, 18, 16, 16, 14, 10], 'Y'), 0, 0, 'sphere'),
            ([".EEEEE.", "EEEEEEE", "EEEEEEE", "EEEEEEE", "EEEEEEE", ".EEEEE."], 11, 4, 'sphere'), (ear, -4, 1, 'inflate'), (flip(ear), 18, 1, 'inflate'),
            ([".CCCCCC.", "CCCCCCCC", "CCCCCCCC", ".CCCCCC."], 6, 9, 'sphere'), (["kwkk", "kkkk", ".kk."], 8, 8)]
    kit(m, body, DOT, {'SMILE': ["m..mm..m", ".mm..mm."], 'GRIN': ["mmmmmmmm", ".mttttm.", "..tttt..", "...tt..."], 'OH': [".mm.", "mmmm", ".mm."], 'WAVY': ["mm..mm..", "..mm..mm"], 'PANT': ["mmmmmmmm", "..tttt..", "..tttt..", "...tt..."], 'WHISTLE': [".mm.", ".mm."]},
        11, cheek=[(x, y) for y in (11,) for x in (2, 3, 16, 17)], ey=5)
    m.COLORS = [(255, 246, 226), (150, 130, 120), (255, 240, 215), (170, 140, 120)]

    # ---------- the one that pops in (16 x 15) ----------
    e6 = [".EEE", "EEEE", "EEE.", "EEE.", "EEE.", "EEE.", "EEE.", ".E.."]
    pop(m, [(m.BODY, 0, 0, 'sphere'), (["EEEE.", "EEEEE", "EEEEE", ".EEE."], 9, 4, 'sphere'), (e6, -3, 1, 'inflate'), (flip(e6), 15, 1, 'inflate')], dots(4, 5), lips(8, 10, True),
        front=[(["kwkk", ".kk."], 6, 8)], cheek=((1, 9), (2, 9), (13, 9), (14, 9)))
    # ---------- one P5 (11 x 10, one letter per LED) ----------
    small(m, {'1': (255, 255, 245), '2': (255, 236, 208), '3': (190, 155, 140), 'H': (255, 240, 215), 'D': (255, 246, 226), 'd': (150, 130, 120), 'p': (255, 150, 150), 'E': (175, 84, 28), 'e': (115, 48, 12)}, {
        'BODY': (-2, 0, ["....111222.....", ".E1111122222Ee.", "EE111112EEE2EEe", "EE11112EEEE2EEe", "EE22222EEEE2EEe", "EE22222EEE22EEe", "EE22222222223Ee", ".E2222222233.e.", "...22222333....", ".....33333....."]),
        'EYES': (0, 0, ["wk...wk", "kk.k.kk", "kk.k.kk"]), 'SMILE': (-1, 0, [".k.k.", "m.m.m", ".m.m."]), 'GRIN': (-1, 0, [".kkk.", "mmmmm", ".ttt."]), 'OH': (-1, 0, ["kkk", "mmm", "mmm"]), 'WAVY': (-1, 0, [".k.k.", "m.m.m", ".m.m."]), 'WHISTLE': (-1, 1, ["mm", "mm"])})
