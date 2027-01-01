from buddykit import *
from buddyart import *
def setup(m):
    m.MAT.update({'Y': ((255, 240, 215), (150, 110, 100), (255, 255, 255), .4), 'H': ((255, 240, 215), (150, 110, 100), (255, 255, 255), .4), 'E': ((170, 84, 28), (70, 24, 5), (255, 200, 140), .5)})
    parts = (ball('cream', 10, 14.6, -5, 7, 4.4) + ball('brown', 15.3, 14.6, -5.5, 3.5, 3.6, 3) + chain('brown', [(15, 17), (19.5, 17.4), (22.4, 15.8), (23, 13.4)], -6, 1.8, 1.2, 14) +
             ball('brown', 10, 7, 0, 9.4, 7.6, 6, tag='head') + ball('ear', -.6, 7.2, 2.5, 3.2, 6.3, 2.5, rot=12) + ball('ear', 20.6, 7.2, 2.5, 3.2, 6.3, 2.5, rot=-12) +
             ball('blue', 10, 13.4, -1, 7, 3, 4) + ball('cream', 7.4, 10.8, 3, 3.7, 2.9, 3.5, tag='muzzle') + ball('cream', 12.6, 10.8, 3, 3.7, 2.9, 3.5, tag='muzzle'))
    def white(x, y, p):                          # the blaze down its face, the tip of its tail
        if (p['tag'] == 'head' and abs(x - 10) < 1.1 + max(0, y - 4) * .28) or (p['tag'] == 'tail' and y < 14.6): return 'cream'
    paw = lambda x: ball('cream', x, 17.6, -2.5, 2.3, 3.2, 2.2, tag=x) + ball('cream', x + .2, 19.8, -1.3, 2.5, 1.3, 2, tag=x)
    same = lambda a, y: pair(a, 4, 12, y, a)     # (the light comes from one side: not mirrored)
    eye, grin = ["..qqqq..", ".qwwqqq.", "qwwwwqqq", "qwwwwqqq", "qqwwqqqq", "qqqqqqqq", "qqBBBwqq", ".qBBBBq.", "..qqqq.."], ["m..nn..m", ".mmmmmm.", ".mttttm.", "..tttt..", "...tt..."]
    art(m, parts, [(["nNnn", "nnnn", ".nn."], 8, 8), (["yY", "YY"], 9, 16)],
        {'EYES': same([".kk.", "wwkk", "wwkk", "kkkk", ".kk."], 3), 'EYES_RIGHT': same([".kk.", "kkww", "kkww", "kkkk", ".kk."], 3), 'EYES_UP': same([".ww.", "kwwk", "kkkk", "kkkk", ".kk."], 2),
         'EYES_BLINK': same(["kkkk"], 5), 'EYES_HAPPY': same([".kk.", "k..k", "k..k"], 4), 'EYES_SHUT': pair(["qq..", "..qq", "qq.."], 4, 12, 4)},
        {'SMILE': [(["m..nn..m", ".mm..mm."], 6, 11)], 'GRIN': [(grin, 6, 11)], 'OH': [(["..nn..", ".mmmm.", ".mTTm.", "..mm.."], 7, 11)], 'WAVY': [(["...nn...", "mm..mm..", "..mm..mm"], 6, 11)],
         'PANT': [(grin[:2] + ["..tttt.."] * 3 + grin[4:], 6, 11)], 'WHISTLE': [(["nn", "mm", "mm"], 9, 11)]},
        [(2, 10), (3, 10), (16, 10), (17, 10)], paw(5.4) + paw(14.6),
        {'BODY': [(["nnNNNnnn", "nNNnnnnn", "nnnnnnnn", ".nnnnnn.", "...nn..."], 16, 16), ([".yy.", "ywYY", "yYYY", ".YY."], 18, 32)], 'EYES': pair(eye, 7, 25, 8, eye),
         'GRIN': [(["m........nn........m", "mm......mnnm......mm", ".mmmmmmmmmmmmmmmmmm.", "..mmTttttttttttTmm..", "...mmttttTTttttmm...", "....mttttTTttttm....", "......tttTTttt......", ".......tttttt......."], 10, 21)]},
        up=1, paint=white)
    m.COLORS = [(248, 228, 200), (184, 152, 144), (255, 246, 228), (184, 152, 144)]

    # ---------- the one that pops in (16 x 15) ----------
    e6 = [".EEE", "EEEE", "EEE.", "EEE.", "EEE.", "EEE.", "EEE.", ".E.."]
    pop(m, [(m.BODY, 0, 0, 'sphere'), (["EEEE.", "EEEEE", "EEEEE", ".EEE."], 9, 4, 'sphere'), (e6, -3, 1, 'inflate'), (flip(e6), 15, 1, 'inflate')], dots(4, 5), lips(8, 10, True),
        front=[(["kwkk", ".kk."], 6, 8)], cheek=((1, 9), (2, 9), (13, 9), (14, 9)))
    # ---------- one P5 (11 x 10, one letter per LED) ----------
    small(m, {'1': (255, 255, 245), '2': (255, 236, 208), '3': (190, 155, 140), 'H': (255, 240, 215), 'D': (255, 246, 226), 'd': (150, 130, 120), 'p': (255, 150, 150), 'E': (175, 84, 28), 'e': (115, 48, 12)}, {
        'BODY': (-2, 0, ["....111222.....", ".E1111122222Ee.", "EE111112EEE2EEe", "EE11112EEEE2EEe", "EE22222EEEE2EEe", "EE22222EEE22EEe", "EE22222222223Ee", ".E2222222233.e.", "...22222333....", ".....33333....."]),
        'EYES': (0, 0, ["wk...wk", "kk.k.kk", "kk.k.kk"]), 'SMILE': (-1, 0, [".k.k.", "m.m.m", ".m.m."]), 'GRIN': (-1, 0, [".kkk.", "mmmmm", ".ttt."]), 'OH': (-1, 0, ["kkk", "mmm", "mmm"]), 'WAVY': (-1, 0, [".k.k.", "m.m.m", ".m.m."]), 'WHISTLE': (-1, 1, ["mm", "mm"])})
