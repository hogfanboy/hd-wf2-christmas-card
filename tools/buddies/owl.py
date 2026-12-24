from buddykit import *
def setup(m):
    m.MAT.update({'Y': ((214, 122, 56), (96, 34, 30), (255, 225, 170), .5), 'H': ((190, 110, 55), (80, 30, 30), (255, 215, 160), .5), 'Z': ((255, 226, 170), (170, 110, 70), (255, 255, 235), .4), 'U': ((255, 165, 10), (210, 80, 0), (255, 245, 190), .8),
                  'E': ((150, 74, 44), (60, 16, 28), (240, 180, 130), .4)})
    tuft = ["Y.....", "YY....", "YYYY..", "YYYYY.", ".YYYYY"]
    disc = ["..LLLL..", ".LLLLLL.", "LLLLLLLL", "LLLLLLLL", "LLLLLLLL", ".LLLLLL.", "..LLLL.."]
    wing = ["..EE", ".EEE", "EEEE", "EEEE", "EEEE", ".EEE", ".EEE", "..EE"]
    body = [(tuft, 1, -3, 'inflate'), (flip(tuft), 13, -3, 'inflate'), (m.WALK_BODY, 0, 0, 'sphere'), (m.rows([10, 12, 12, 10, 8], 'Z', 14), 3, 12, 'sphere', (0, -3, 14, 6)),
            (["e..e..e", ".e..e..", "e..e..e"], 7, 13), (disc, 2, 4, 'sphere'), (disc, 10, 4, 'sphere'), (wing, -2, 7, 'inflate'), (flip(wing), 18, 7, 'inflate')]
    P = m.piece
    def beak(gap):
        parts = [(["UUUU", "UUUU"], 8, 9, 'sphere', (0, -1, 4, 4))] + ([(["mmmm"] * gap, 8, 11)] if gap else []) + [([".UU."], 8, 11 + gap, 'cylh')]
        return lambda: P(*parts)
    big = ["wkkk", "kkkk", "kkkk", ".kk."]
    kit(m, body, {'EYES': big, 'EYES_RIGHT': (big,) * 2 + (1, 0), 'EYES_UP': (big,) * 2 + (0, -1), 'EYES_BLINK': (["eeeeee", "eeeeee", "kkkkkk"],) * 2 + (-1, 0), 'EYES_HAPPY': (["..kk..", ".k..k.", "k....k"],) * 2 + (-1, 0), 'EYES_SHUT': (["kk..", "..kk", "kk.."], ["..kk", "kk..", "..kk"], 0, 0)},
        {}, 10, cheek=[(3, 12), (4, 12), (15, 12), (16, 12)], ey=6, el=4, er=12, extra={'SMILE': beak(0), 'GRIN': beak(2), 'OH': beak(1), 'WAVY': beak(0), 'PANT': beak(2), 'WHISTLE': beak(1)})
    m.COLORS = [(255, 165, 10), (190, 80, 0), (190, 110, 55), (100, 45, 30)]

    # ---------- the one that pops in (16 x 15) ----------
    t3 = ["Y...", "YY..", "YYY.", ".YYY"]; d6 = [".LLLL.", "LLLLLL", "LLLLLL", "LLLLLL", "LLLLLL", ".LLLL."]; w3 = [".EE", "EEE", "EEE", "EEE", ".EE"]
    bill = lambda gap: [(["UU", "UU"], 7, 8, 'cylh')] + ([(["mm"] * gap, 7, 10)] if gap else []) + [(["UU"], 7, 10 + gap, 'cylh')]
    K3 = ["wkk", "kkk", "kkk"]
    pop(m, [(t3, 1, -2, 'inflate'), (flip(t3), 11, -2, 'inflate'), (m.BODY, 0, 0, 'sphere'), (["ZZZZZZZZZZ", "ZZZZZZZZZZ", ".ZZZZZZZZ.", "..ZZZZZZ.."], 3, 11, 'sphere', (0, -3, 10, 5)), (["e..e..e", ".e..e.."], 4, 12), (d6, 1, 4, 'sphere'), (d6, 9, 4, 'sphere'), (w3, -1, 8, 'inflate'), (flip(w3), 14, 8, 'inflate')],
        {'dot': (K3, None, 3, 10, 5), 'left': (K3, None, 2, 9, 5), 'right': (K3, None, 4, 11, 5), 'blink': (["eeee", "eeee", "kkkk"], None, 2, 10, 5), 'happy': ([".kk.", "k..k"], None, 2, 10, 6), 'shut': (["k..", ".kk", "k.."], ["..k", "kk.", "..k"], 3, 10, 5)},
        {'smile': bill(0), 'grin': bill(1), 'o': bill(1), 'wavy': bill(0), 'pant': bill(2), 'tongue': bill(2), 'flat': bill(0)}, cheek=((2, 11), (13, 11)))
    # ---------- one P5 (11 x 10, one letter per LED) ----------
    small(m, {'1': (255, 180, 100), '2': (214, 122, 56), '3': (130, 60, 36), 'H': (235, 150, 80), 'D': (255, 165, 10), 'd': (190, 80, 0), 'p': (214, 122, 56), 'C': (255, 226, 170), 'E': (150, 74, 44), 'l': (255, 222, 90), 'i': (255, 165, 10), 'q': (220, 95, 0)}, {
        'BODY': (-1, -1, ["..1.......2..", "..11.222.22..", "..112222222..", "..2lll2lll2..", ".1lllllllll3.", ".1lllllllll3.", "E22lll2lll23E", "EE2222222233E", "EE2CCCCCCC3EE", ".E.CC2C2CC.E.", "....CCCCC...."]),
        'EYES': (0, 0, ["wk...wk", "kk...kk", "kk...kk"]), 'SMILE': (0, -1, ["..i..", "..q.."]), 'WAVY': (0, -1, ["..i..", "..q.."]), 'GRIN': (0, -1, [".iii.", ".mmm.", "..q.."]), 'OH': (0, -1, [".i.", ".m.", ".q."]), 'WHISTLE': (-1, -1, ["i", "q"])})
