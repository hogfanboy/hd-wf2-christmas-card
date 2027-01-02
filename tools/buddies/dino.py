from buddykit import *
from buddyart import *
def setup(m):
    m.MAT.update({'Y': ((0, 205, 175), (0, 70, 90), (210, 255, 245), .6), 'H': ((20, 215, 185), (0, 80, 95), (210, 255, 245), .6), 'Z': ((255, 240, 150), (170, 130, 50), (255, 255, 230), .4),
                  'E': ((255, 120, 20), (170, 40, 0), (255, 230, 170), .6), 'T': ((255, 120, 20), (170, 40, 0), (255, 230, 170), .6)})
    spikes = lambda z, *p: [q for v in p for q in tri('spike', v, z)]
    parts = (chain('teal', [(5, 16), (0, 18), (-5, 17.5), (-8, 14)], -6, 3.6, .7, 16) +
             spikes(-3, [(-3.6, -.5), (4, -.8), (1, 4)], [(-4.6, 4.4), (2, 2.4), (1.4, 7.6)], [(-4, 9.4), (2, 7), (2.4, 11.8)], [(-3.4, 13.6), (2, 11), (1.5, 16)]) +
             ball('teal', 8.4, 14.4, -4, 7, 5) + ball('belly', 11, 14.8, -1.6, 4.4, 4.3, 3.4) + ball('teal', 8.6, 5.8, 0, 8.4, 7, 6) + ball('teal', 13, 11.6, 1, 6.6, 2.6, 3) +
             ball('teal', 15.4, 8.4, 3.4, 7.4, 3.6, 4) + ball('teal', 16.6, 14.6, 1, 2.4, 1.2, 1.5, rot=20))
    def marks(c, ox, oy, s):                     # the belly's bands; large: spots on its skin, claws
        for y in ((14, 16, 18) if s == 1 else (27, 30, 33, 36, 39)):
            for i, v in enumerate(c[oy + y]):
                if v in RAMP['belly']: c[oy + y][i] = RAMP['belly'][1]
        if s == 1: return
        for x, y in ((6, 8), (4, 12), (7, 13), (2, 31), (5, 34), (-3, 35), (0, 33), (8, 33)):
            for i in (ox + x, ox + x + 1):
                if c[oy + y][i] in RAMP['teal']: c[oy + y][i] = RAMP['spot'][2]
        for x in (4, 6, 8, 12, 14, 16):
            if c[oy + 40][ox + x]: c[oy + 40][ox + x] = c[oy + 41][ox + x] = INK['s']
    foot = lambda x: ball('teal', x, 17.6, -.5, 2.3, 3.2, 2.2, tag=x) + ball('teal', x + .2, 19.8, .7, 2.5, 1.3, 2, tag=x)
    band = lambda ch: [''.join(ch if ((x + .5 - 10.6) / 10.4) ** 2 + ((y + .5 - 10) / 9.9) ** 2 <= 1 < ((x + .5 - 10.6) / 9) ** 2 + ((y + .5 - 10) / 8.4) ** 2 and x < 19 else '.' for x in range(22)) for y in range(8)]
    P = m.piece; shades = lambda a: (lambda: P((a, 2, 1)))
    art(m, parts, [(["g"], 20, 7), (["g"], 17, 7)],
        {'EYES': pair([".ww.", "wwqq", "wwqq", "wqqq", ".qq."], 5, 12, 2, [".ww", "wwq", "wwq", "wqq", ".qq"]), 'EYES_RIGHT': pair([".ww.", "wwww", "wwqq", "wwqq", ".wqq"], 5, 12, 2, [".ww", "www", "wqq", "wqq", ".qq"]),
         'EYES_UP': pair([".qq.", "wqqw", "wwww", "wwww", ".ww."], 5, 12, 1, [".qq", "wqq", "www", "www", ".ww"]), 'EYES_BLINK': pair(["qqqq"], 5, 12, 5, ["qqq"]),
         'EYES_HAPPY': pair([".qq.", "q..q", "q..q"], 5, 12, 3, [".q.", "q.q", "q.q"]), 'EYES_SHUT': pair(["qq..", "..qq", "qq.."], 5, 12, 3, [".qq", "q..", ".qq"])},
        {'SMILE': [(["m............", ".mmmmmmmmmmmm", "...w..w..w..."], 9, 10)], 'GRIN': [(["m............", "mmmmmmmmmmmmm", ".mwmmwmmwmm..", ".mttttttmm..."], 9, 10)],
         'OH': [([".mmmmmmmm.", ".mmTTTTmm.", "..mmmmmm.."], 12, 11)], 'WAVY': [(["mm..mm..mm..", "..mm..mm..mm"], 9, 11)],
         'PANT': [(["mmmmmmmmmmmmm", ".mttttttmm...", "...tttt......", "...tttt......"], 9, 11)], 'WHISTLE': [([".mm", "m..", ".mm"], 19, 10)]},
        [(3, 8), (4, 8), (5, 8), (4, 9)], foot(5) + foot(13),
        {'BODY': [(["GG", "GG"], 41, 14), (["GG"], 35, 13)],
         'EYES': pair(["..wwww..", ".wwwqqq.", "wwqwwqqq", "wwqwwqqq", "wwqqqqqq", "wwqqqqqq", "wwqqEeqq", ".wwqqqq.", "..wwww.."], 9, 25, 3, ["..www.", ".wwqqq", "wwwwqq", "wwwwqq", "wwqqqq", "wwqqqq", "wwqEeq", ".wwqq.", "..ww.."]),
         'GRIN': [(["mm........................", "mmmmmmmmmmmmmmmmmmmmmmmmm.", ".mmwwmmwwmmmwwmmmwwmmwwm..", ".mmmwmmwwmmmwwmmmwwmmw....", "..mmmmmmmmmmmmmmmmmmmm....", "...mmtttttttttttmmm.....", "....mmmttttttttmmm......."], 18, 20)]},
        top=spikes(0, [(-.6, -3.4), (1.6, 2.4), (6, .6)], [(5, -5.6), (5, .6), (10, .6)], [(11.4, -4), (9.6, .6), (13.6, 1.2)]), up=3, gap=.9, fix=marks, blush=.55,
        clothes={**{n: lambda a=a, c=c: P((band(a), -2, -3, 'sphere', (0, 0, 22, 22)), (['.' + 3 * c, *[4 * c] * 4, '.' + 3 * c], -3, 4, 'sphere')) for n, a, c in (('MUFFS', 'T', 'C'), ('PHONES', 'K', 'R'))},   # one ear: it looks to the side
                 'SHADES': shades(m.SHADES), 'SHADES_GLINT': shades(m.SHADES[:1] + ["fvccvvvffffvccvvvf", "fvcuuuvf..fvcuuuvf"] + m.SHADES[3:])})
    m.COLORS = [(0, 188, 156), (255, 228, 140), (36, 224, 176), (0, 100, 112)]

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
