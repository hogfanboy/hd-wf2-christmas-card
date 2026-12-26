from buddykit import *
def setup(m):
    m.MAT.update({'Y': ((48, 74, 190), (8, 12, 70), (170, 205, 255), .6), 'H': ((60, 90, 210), (10, 16, 80), (180, 210, 255), .5), 'U': ((255, 165, 10), (210, 80, 0), (255, 245, 190), .8),
                  'C': ((250, 250, 255), (110, 125, 185), (255, 255, 255), .4), 'T': ((255, 60, 60), (130, 0, 25), (255, 210, 200), .5)})
    face = ["..CCCC....CCCC..", ".CCCCCC..CCCCCC.", "CCCCCCCCCCCCCCCC", "CCCCCCCCCCCCCCCC", "CCCCCCCCCCCCCCCC", "CCCCCCCCCCCCCCCC", ".CCCCCCCCCCCCCC.", ".CCCCCCCCCCCCCC.", "CCCCCCCCCCCCCCCC", "CCCCCCCCCCCCCCCC", ".CCCCCCCCCCCCCC.", "..CCCCCCCCCCCC..", "...CCCCCCCCCC..."]
    fl = ["...YY", "..YYY", ".YYYY", "YYYY.", "YYY..", "YY..."]
    body = [(m.WALK_BODY, 0, 0, 'sphere'), (face, 2, 4, 'sphere'), (fl, -4, 9, 'inflate'), (flip(fl), 19, 9, 'inflate')]
    P = m.piece
    def beak(gap):
        parts = [(["UUUUUU", ".UUUU."], 7, 9, 'sphere', (0, -1, 6, 4))]
        if gap: parts.append((["mmmmmm", "mttttm"][:gap], 7, 11))
        parts.append(([".UUUU.", "..UU.."] if gap else ["..UU.."], 7, 11 + gap, 'cylh'))
        return lambda: P(*parts)
    kit(m, body, DOT, {}, 10, cheek=[(x, y) for y in (10, 11) for x in (3, 4, 15, 16)], extra={
        'TOP': lambda: P(([".Y..Y.", "..Y.Y.", ".YYYY."], 7, -3, 'inflate')), 'SMILE': beak(0), 'GRIN': beak(2), 'OH': beak(1), 'WAVY': beak(0), 'PANT': beak(2), 'WHISTLE': beak(1)}, ey=5)
    m.COLORS = [(255, 150, 20), (190, 90, 0), (60, 90, 210), (20, 30, 110)]

    # ---------- the one that pops in (16 x 15) ----------
    f16 = ["..CCC..CCC..", ".CCCCCCCCCC."] + ["CCCCCCCCCCCC"] * 4 + [".CCCCCCCCCC."] * 2 + ["..CCCCCCCC..", "...CCCCCC..."]
    f3 = ["..YY", ".YYY", "YYY.", "YY.."]
    bill = lambda gap, y=8: [(["UUUU"], 6, y, 'cylh')] + ([(["mmmm", ".tt."][:gap], 6, y + 1)] if gap else []) + [([".UU."], 6, y + 1 + gap, 'cylh')]
    pop(m, [(m.BODY, 0, 0, 'sphere'), (f16, 2, 4, 'sphere'), (f3, -3, 8, 'inflate'), (flip(f3), 15, 8, 'inflate')], dots(4, 5), {'smile': bill(0), 'grin': bill(2), 'o': bill(1), 'wavy': bill(0), 'pant': bill(2), 'tongue': bill(2), 'flat': bill(0)},
        top=[(["Y..Y", ".YY.", ".YY."], 6, -2, 'inflate')], cheek=((3, 9), (4, 9), (11, 9), (12, 9)))
    # ---------- one P5 (11 x 10, one letter per LED) ----------
    bill = lambda *a: list(a)
    small(m, {'1': (120, 160, 255), '2': (52, 84, 215), '3': (20, 34, 130), 'H': (90, 130, 245), 'D': (255, 150, 20), 'd': (190, 90, 0), 'p': (255, 150, 160), 'C': (250, 250, 255), 'i': (255, 190, 20), 'q': (240, 110, 0), 'T': (255, 60, 60)}, {
        'BODY': (-1, 0, ["....12222....", "..112222222..", "..1CCC2CCC2..", "..CCCCCCCCC2.", ".1CCCCCCCCC3.", "12CCCCCCCCC23", "12CCCCCCCCC23", "2.CCCCCCCCC.3", "..2CCCCCCC3..", "....33333...."]),
        'TOP': (4, -1, ["1.2", ".2."]), 'EYES': (0, 0, ["kk...kk", "wk...wk", "kk...kk"]),
        'SMILE': (0, -1, [".iii.", "..q.."]), 'WAVY': (0, -1, [".iii.", "..q.."]), 'GRIN': (0, -1, [".iii.", ".mmm.", "..q.."]), 'OH': (0, -1, ["iii", "mmm", ".q."]), 'WHISTLE': (-2, -1, ["iii", ".q."])})
