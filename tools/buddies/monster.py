from buddykit import *
def setup(m):
    m.MAT.update({'Y': ((160, 60, 255), (50, 0, 120), (240, 200, 255), .6), 'H': ((175, 75, 255), (60, 5, 130), (240, 200, 255), .6), 'E': ((255, 225, 110), (190, 110, 20), (255, 255, 230), .7),
                  'T': ((120, 235, 40), (10, 110, 20), (240, 255, 200), .6)})
    fur = ["......Y..Y..Y.Y.......", "...Y.YYYYYYYYYYY.Y....", "....YYYYYYYYYYYYYY....", "..YYYYYYYYYYYYYYYYYY..", "...YYYYYYYYYYYYYYYY...", ".YYYYYYYYYYYYYYYYYYYY.", "..YYYYYYYYYYYYYYYYYY..", "YYYYYYYYYYYYYYYYYYYYYY", ".YYYYYYYYYYYYYYYYYYYY.", ".YYYYYYYYYYYYYYYYYYYY.", "YYYYYYYYYYYYYYYYYYYYYY", ".YYYYYYYYYYYYYYYYYYYY.", "YYYYYYYYYYYYYYYYYYYYYY", "..YYYYYYYYYYYYYYYYYY..", ".YYYYYYYYYYYYYYYYYYYY.", "...YYYYYYYYYYYYYYYY...", "..YY.YYYYYYYYYYYY.YY..", "......YY.YYYY.YY......"]
    horn = ["E...", "EE..", "EEE.", "EEEE", ".EEE"]
    body = [(fur, -1, 0, 'sphere'), (horn, 1, -3, 'sphere'), (flip(horn), 15, -3, 'sphere'), (["u.", ".u"], 3, 14), (["u"], 15, 15), (["u"], 1, 8), (["u"], 18, 7), (["u"], 6, 16)]
    big = [".www.", "wwwww", "wwkkw", "wwkkw", ".www."]; sm = [".ww.", "wkkw", "wkkw", ".ww."]
    kit(m, body, {'EYES': (big, sm), 'EYES_RIGHT': ([".www.", "wwwkk", "wwwkk", "wwwww", ".www."], [".ww.", "wwkk", "wwkk", ".ww."]), 'EYES_UP': (["wkkww", "wkkww", "wwwww", "wwwww", ".www."], [".kk.", "wkkw", "wwww", ".ww."], 0, 0),
                  'EYES_BLINK': (["wwwww"], ["wwww"], 0, 2), 'EYES_HAPPY': ([".www.", "w...w", "w...w"], [".ww.", "w..w", "w..w"]), 'EYES_SHUT': (["kk...", "..kkk", "kk..."], ["..kk", "kk..", "..kk"])},
        {'SMILE': ["m........m", ".mmmmmmmm.", "..w....w.."], 'GRIN': ["mmmmmmmmmm", "mwmmwmmwmm", ".mttttttm.", "..mmmmmm.."], 'OH': [".mmmm.", "mwmmwm", "mmmmmm", ".mmmm."], 'WAVY': ["mm..mm..mm", "..mm..mm.."], 'PANT': ["mmmmmmmmmm", "mwmttttmwm", "...tttt...", "...tttt..."], 'WHISTLE': [".mm.", "m..m", ".mm."]},
        11, cheek_y=(10,), ey=5, el=4, er=12)
    m.COLORS = [(255, 225, 110), (190, 110, 20), (175, 75, 255), (80, 10, 150)]

    # ---------- the one that pops in (16 x 15) ----------
    m.BODY = ["......Y..Y..Y.....", "...Y.YYYYYYYY.Y...", "....YYYYYYYYYY....", "..YYYYYYYYYYYYYY..", "..YYYYYYYYYYYYYY..", "YYYYYYYYYYYYYYYYYY", ".YYYYYYYYYYYYYYYY.", ".YYYYYYYYYYYYYYYY.", "YYYYYYYYYYYYYYYYYY", ".YYYYYYYYYYYYYYYY.", "YYYYYYYYYYYYYYYYYY", "..YYYYYYYYYYYYYY..", ".YYYYYYYYYYYYYYYY.", "...YYYYYYYYYYYY...", ".....Y.YYYY.Y....."]
    h5 = ["E..", "EE.", "EE.", ".EE"]; B = ["wwww", "wwkk", "wwkk", "wwww"]; S = ["www", "wkk", "wkk"]
    pop(m, [(m.BODY, -1, 0, 'sphere'), (h5, 1, -2, 'sphere'), (flip(h5), 12, -2, 'sphere'), (["u..........u"], 2, 13)],
        {'dot': (B, S, 3, 10, 5), 'left': (["wwww", "kkww", "kkww", "wwww"], ["www", "kkw", "kkw"], 3, 10, 5), 'right': (B, S, 4, 11, 5), 'blink': (["wwww"], ["www"], 3, 10, 7), 'happy': ([".ww.", "w..w", "w..w"], [".w.", "w.w"], 3, 10, 5), 'shut': (["w...", ".www", "w..."], ["..w", "ww.", "..w"], 3, 10, 6)},
        {'smile': (["m......m", ".mmmmmm.", "..w..w.."], 4, 10), 'grin': (["mmmmmmmm", "mwmwwmwm", ".mttttm."], 4, 10), 'o': ([".mmmm.", "mwmmwm", ".mmmm."], 5, 10), 'wavy': (["mm..mm..", "..mm..mm"], 4, 10), 'pant': (["mmmmmmmm", "mwttttwm", "..tttt.."], 4, 10), 'tongue': (["mmmmmmmm", "mwttttwm", "..ttt..."], 4, 10), 'flat': (["mmmmmm"], 5, 11)})
    # ---------- one P5 (11 x 10, one letter per LED) ----------
    small(m, {'1': (205, 140, 255), '2': (155, 55, 250), '3': (80, 10, 160), 'H': (185, 90, 255), 'D': (255, 225, 110), 'd': (190, 110, 20), 'p': (225, 60, 190), 'E': (255, 225, 110), 'e': (200, 130, 30), 'T': (120, 235, 40)}, {
        'BODY': (-1, -2, ["..E.......e..", "..EE.....Ee..", "....1.2.2....", "...1122222.2.", "2.112222222..", "..1122222222.", ".112222222232", "..222222222 3.".replace(' 3', '3'), "2222222222233", ".2222222233..", "2.22222333.3.", "....3.33.3..."]),
        'EYES': (-1, 0, ["www..www", "wkk..wkk", "wkk....."]), 'EYES_UP': (-1, 0, ["wkk..wkk", "wkk..www", "www....."]), 'BLINK': (-1, 0, ["www..www"]), 'HAPPY': (0, 0, [".w.....w.", "w.w...w.w"]), 'SHUT': (0, 1, ["www...www"]),
        'SMILE': (-1, 0, ["m.....m", ".mmmmm.", "..w.w.."]), 'GRIN': (-1, 0, ["mmmmmmm", "mwtttwm", ".mmmmm."]), 'WAVY': (-1, 0, ["mm.mm.m", "..m..m."])})
