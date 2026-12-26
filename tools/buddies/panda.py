from buddykit import *
def setup(m):
    m.MAT.update({'Y': ((250, 250, 255), (120, 130, 175), (255, 255, 255), .4), 'E': ((66, 70, 105), (18, 18, 40), (170, 180, 230), .6), 'H': ((66, 70, 105), (18, 18, 40), (170, 180, 230), .6), 'T': ((80, 210, 60), (0, 90, 25), (225, 255, 210), .6)})
    ear = [".EEEE.", "EEEEEE", "EEEEEE", "EEEEEE", ".EEEE."]
    pl = ["..EEEE", ".EEEEE", "EEEEEE", "EEEEEE", "EEEEE.", ".EEE.."]
    arm = ["..EE", ".EEE", "EEEE", "EEE.", "EE.."]
    body = [(ear, -1, -3, 'sphere'), (ear, 15, -3, 'sphere'), (m.rows([12, 16, 18, 18] + [20] * 8 + [18, 18, 16, 16, 14, 10], 'Y'), 0, 0, 'sphere'), (pl, 2, 5, 'sphere'), (flip(pl), 12, 5, 'sphere'),
            (arm, -2, 12, 'inflate'), (flip(arm), 18, 12, 'inflate'), (["EEEE", ".EE."], 8, 9, 'cylh')]
    kit(m, body, {**WHITE, 'EYES_HAPPY': [".ww.", "w..w", "w..w"], 'EYES_BLINK': (["wwww"],) * 2 + (0, 2), 'EYES_SHUT': (["ww..", "..ww", "ww.."], ["..ww", "ww..", "..ww"], 0, 0)}, SHORT, 12, ey=6, cheek=[(1, 11), (2, 11), (3, 11), (16, 11), (17, 11), (18, 11)])
    m.COLORS = [(80, 85, 125), (40, 42, 70), (90, 95, 140), (40, 42, 70)]

    # ---------- the one that pops in (16 x 15) ----------
    e5 = [".EEE.", "EEEEE", "EEEEE", ".EEE."]; p5 = ["..EEE", ".EEEE", "EEEEE", "EEEEE", ".EEE."]; a5 = [".EE", "EEE", "EE."]
    pop(m, [(e5, -1, -2, 'sphere'), (e5, 12, -2, 'sphere'), (m.BODY, 0, 0, 'sphere'), (p5, 2, 4, 'sphere'), (flip(p5), 9, 4, 'sphere'), (a5, -2, 10, 'inflate'), (flip(a5), 15, 10, 'inflate')], dots(4, 5, 5, True, 'w'), lips(8, 11), front=[(["EEEE", ".EE."], 6, 9, 'cylh')], cheek=((1, 10), (2, 10), (13, 10), (14, 10)))
    # ---------- one P5 (11 x 10, one letter per LED) ----------
    small(m, {'1': (255, 255, 255), '2': (236, 238, 250), '3': (160, 170, 210), 'H': (100, 105, 150), 'D': (80, 85, 125), 'd': (40, 42, 70), 'p': (255, 160, 170), 'E': (74, 78, 120), 'e': (44, 46, 80), 'T': (80, 210, 60)}, {
        'BODY': (-1, -2, [".EE.......Ee.", "EEEE.....EEee", ".EE112222.ee.", "..111222222..", ".11EEE2EEE22.", ".1EEEE2EEEe2.", ".1EEEE2EEEe2.", ".222222222 3.".replace(' 3', '33'), "E22222e222233", "Ee2222222233e", "..222222333..", "....33333...."]),
        'EYES': (0, 1, ["wk...wk", "ww...ww"]), 'EYES_UP': (0, 1, ["wk...wk", "ww...ww"]), 'BLINK': (0, 0, ["ww...ww"]), 'HAPPY': (0, 0, [".w.....w.", "w.w...w.w"]), 'SHUT': (0, 1, ["www...www"]), 'SMILE': (0, 1, ["m...m", ".mmm."]), 'GRIN': (0, 1, ["mmmmm", ".ttt."])})
