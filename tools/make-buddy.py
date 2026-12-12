# Weather buddy sprites: hand-placed pixel art, 1 character = 1 LED (no scaling or smoothing, so it stays sharp on
# the panel). Each pose = the round golden body + a face + the mood's props, written below as text grids.
# Writes firmware/pocket_jumbotron/bud_sprites.h (palette + run-length coded poses); buddy.ino moves the poses by
# whole LEDs and draws the small live bits (rain, flakes, breath, sweat, sparkles) itself.
# Usage: python3 tools/make-buddy.py [preview.png]
import os, sys
PAL = {
 'o': (110, 50, 0), 'Y': (255, 204, 36), 'y': (255, 238, 150), 's': (240, 148, 14),
 'k': (0, 0, 0), 'w': (255, 255, 255), 'p': (255, 96, 120), 'm': (150, 16, 40), 't': (255, 110, 140),
 'g': (30, 18, 70), 'G': (170, 60, 230), 'V': (70, 50, 210), 'c': (100, 235, 255),
 'W': (215, 225, 245), 'l': (140, 152, 185), 'd': (90, 100, 135),
 'B': (30, 140, 255), 'b': (12, 60, 175), 'C': (130, 215, 255), 'h': (150, 150, 165),
 'R': (240, 30, 40), 'r': (140, 8, 24), 'T': (20, 170, 235), 'n': (0, 80, 160), 'f': (225, 240, 255),
 'P': (255, 70, 170), 'S': (215, 160, 90), 'O': (255, 140, 0), 'L': (190, 255, 60),
}
BODY = [
 ".....oooooo.....",
 "...ooyyyYYYoo...",
 "..oyyYYYYYYYYo..",
 ".oyYYYYYYYYYYYo.",
 ".oYYYYYYYYYYYYo.",
 "oYYYYYYYYYYYYYYo",
 "oYYYYYYYYYYYYYYo",
 "oYYYYYYYYYYYYYYo",
 "oYYYYYYYYYYYYYYo",
 "oYYYYYYYYYYYYYso",
 ".oYYYYYYYYYYYso.",
 ".osYYYYYYYYYsso.",
 "..osYYYYYYssso..",
 "...osssssssso...",
 ".....oooooo.....",
]
CW, CH = 32, 36          # work canvas; body's top-left at (BX, BY)
BX, BY = 12, 18

class Pose:
    def __init__(s): s.g = [['.'] * CW for _ in range(CH)]; s.shift = 0
    def put(s, art, x, y, body=False):      # '.' = leave as is; body=True: x, y are body coords
        if body: x += BX; y += BY
        for j, row in enumerate(art):
            for i, ch in enumerate(row):
                if ch != '.' and 0 <= x + i < CW and 0 <= y + j < CH: s.g[y + j][x + i] = ch
        return s
    def body(s): return s.put(BODY, 0, 0, True)

EYES = {   # (left eye art, right eye art, dx of left eye, dx of right eye, row)
 'dot':   (["wk", "kk", "kk"], ["wk", "kk", "kk"], 4, 10, 6),
 'blink': (["kk"], ["kk"], 4, 10, 8),
 'happy': ([".k.", "k.k"], [".k.", "k.k"], 3, 10, 7),
 'shut':  (["k..", ".kk", "k.."], ["..k", "kk.", "..k"], 3, 10, 6),
 'wink':  (["wk", "kk", "kk"], [".k.", "k.k"], 4, 10, 6),
 'up':    (["wkw", "wkw", "www"], ["wkw", "wkw", "www"], 3, 10, 5),
 'left':  (["kww", "kww", "www"], ["kww", "kww", "www"], 3, 10, 5),
 'right': (["wwk", "wwk", "www"], ["wwk", "wwk", "www"], 3, 10, 5),
}
MOUTHS = {  # (art, dx, row)
 'smile': (["m..m", ".mm."], 6, 10),
 'grin':  (["mmmm", ".tt."], 6, 10),
 'o':     ([".mm.", ".mm."], 6, 10),
 'wavy':  ([".m.m.", "m.m.m"], 5, 10),
 'pant':  (["mmmm", "mttm", ".tt."], 6, 10),
 'tongue':(["mmmm", ".tt.", ".t.."], 6, 10),
 'flat':  ([".mm."], 6, 11),
}
def face(p, eyes='dot', mouth='smile', blush=True):
    l, r, lx, rx, ey = EYES[eyes]
    p.put(l, lx, ey, True); p.put(r, rx, ey, True)
    if blush: p.put(["pp"], 2, 9, True); p.put(["pp"], 12, 9, True)
    a, mx, my = MOUTHS[mouth]; p.put(a, mx, my, True)
    return p

# ---- props ----
SHADES = [
 "gggggggggggggg",
 "gGcGGG..GcGGGg",
 ".gVVVg..gVVVg.",
 "..ggg....ggg..",
]
DRINK = [
 "....R.",
 "...R..",
 "LL.R..",
 "LwCRCw",
 ".COOOC",
 ".COOOC",
 ".COOOC",
 ".COOOC",
 "..CCC.",
]
HAND_L = ["oYo", "oso"]
CLOUD = [
 "......wwww..........",
 "....wwWWWWww..www...",
 "...wWWWWWWWWwwWWWw..",
 ".wwWWWWWWWWWWWWWWWw.",
 "wWWWWWWWWWWWWWWWWWWw",
 "wWWWWWWWWWWWWWWWWWWw",
 ".lWWWlWWWWWlWWWWWll.",
 "..llldlllllldllll...",
]
UMBRELLA = [
 ".........hh.........",
 ".......BBCCBB.......",
 ".....BBCBCCBCBB.....",
 "...BBBCBBCCBBCBBB...",
 "..BBBCBBBCCBBBCBBB..",
 ".BBBCBBBBCCBBBBCBBB.",
 "BBBCBBBBBCCBBBBBCBBB",
 "bbbbbbbbbbbbbbbbbbbb",
 "b.bbb.bbbbbbbb.bbb.b",
]
BEANIE = [
 "......ww......",
 ".....wffw.....",
 "......ww......",
 "....RRRRRR....",
 "..RRRRRRRRRR..",
 ".RRRRRRRRRRRR.",
 "rRRRRRRRRRRRRr",
 "wwwwwwwwwwwwww",
 "ffffffffffffff",
]
SCARF = [
 "bBBBBBBBBBBBBBBb",
 ".bBBBBBBBBBBBBb.",
]
SCARF_TAIL = ["BB", "Bb", "BB", "b."]
FLAKE = [
 "..w..",
 "w.w.w",
 ".wCw.",
 "w.w.w",
 "..w..",
]
HAND_R = ["oYo", "oso"]
PARKA = [   # whole hooded body, 18 wide; face window filled in by cold()
 "......nnnnnn......",
 "....nnTTTTTTnn....",
 "...nTTTTTTTTTTn...",
 "..nTTffffffffTTn..",
 ".nTTf........fTTn.",
 ".nTf..........fTn.",
 "nTTf..........fTTn",
 "nTf............fTn",
 "nTf............fTn",
 "nTf............fTn",
 "nTTf..........fTTn",
 "nTTf..........fTTn",
 "nTTTf........fTTTn",
 "nTTTTffffffffTTTTn",
 "nTTTTTTTnTTTTTTTTn",
 ".nTTTTTTnTTTTTTTn.",
 "..nnnnnnnnnnnnnn..",
]
POP = [
 ".PPP.",
 "PPPPP",
 "PPwPP",
 "BBBBB",
 "BBBBB",
 ".BBB.",
 "..S..",
 "..S..",
]
CAP = [
 ".RRRRRRRRRRRRRR.",
 "rrrrrrrrrrrrrrrr",
]

def sun(eyes='dot', mouth='smile', glint=1):
    p = Pose().body(); face(p, eyes, mouth)
    sh = [r for r in SHADES]
    if glint == 0: sh = [r.replace('c', 'G') for r in sh]
    if glint == 2: sh = [sh[0], "gGGcGG..GGcGGg", sh[2], sh[3]]
    p.put(sh, 1, 5, True)
    p.put(DRINK, BX - 7, BY + 3); p.put(HAND_L, BX - 2, BY + 9)
    return p
def cloud(eyes='up', mouth='smile'):
    p = Pose().body(); face(p, eyes, mouth)
    p.put(CLOUD, BX - 2, BY - 5)
    return p
def rain(eyes='dot', mouth='smile'):
    p = Pose().body(); face(p, eyes, mouth)
    p.put(UMBRELLA, BX - 1, BY - 10)
    for y in range(BY - 2, BY + 11): p.put(["h"], BX + 14, y)
    p.put(["hh"], BX + 14, BY + 11)   # hook
    p.put(HAND_R, BX + 13, BY + 9)
    return p
def snow(eyes='dot', mouth='smile', flake=True):
    p = Pose().body(); face(p, eyes, mouth)
    p.put(BEANIE, 1, -5, True)
    p.put(SCARF, 0, 11, True); p.put(SCARF_TAIL, 3, 13, True)
    if flake: p.put(FLAKE, BX + 16, BY + 1)
    p.put(["oYo", "oYo", "oso"], BX + 16, BY + 7)
    p.shift = 3
    return p
def cold(eyes='dot', mouth='wavy'):
    p = Pose(); p.put(PARKA, BX - 1, BY - 2)
    # face window: yellow, inner rows 4..12 of the parka
    win = [
     "....yyyyyy....",
     "...yYYYYYYY...",
     "..YYYYYYYYYY..",
     "..YYYYYYYYYY..",
     ".YYYYYYYYYYYY.",
     ".YYYYYYYYYYYY.",
     ".YYYYYYYYYYYY.",
     "..YYYYYYYYYs..",
     "...sYYYYYss...",
    ]
    p.put(win, BX + 1, BY + 2)
    fx, fy = BX + 1, BY + 2       # face-window coords
    E = {'dot': ["wk", "kk"], 'blink': ["..", "kk"], 'happy': [".k", "k."]}
    p.put(E[eyes], fx + 3, fy + 3); p.put(E[eyes] if eyes != 'happy' else ["k.", ".k"], fx + 9, fy + 3)
    p.put(["CC"], fx + 1, fy + 5); p.put(["CC"], fx + 11, fy + 5)    # icy cheeks
    M = {'wavy': [".m.m", "m.m."], 'o': [".mm", ".mm"], 'smile': ["m..m", ".mm."], 'up': [".mm."]}
    p.put(M[mouth], fx + 5, fy + 6)
    return p
def hot(eyes='shut', mouth='pant'):
    p = Pose().body(); face(p, eyes, mouth)
    p.put(CAP, 0, 3, True)
    p.put(POP, BX - 6, BY + 3); p.put(HAND_L, BX - 3, BY + 9)
    return p

POSES = [
 ('SUN_SHADES', lambda: sun(mouth='smile', glint=0)),
 ('SUN_GLINT',  lambda: sun(mouth='smile', glint=1)),
 ('SUN_GRIN',   lambda: sun(mouth='grin', glint=2)),
 ('CLOUD_UP',   lambda: cloud('up')),
 ('CLOUD_LEFT', lambda: cloud('left', 'flat')),
 ('CLOUD_RIGHT',lambda: cloud('right', 'flat')),
 ('CLOUD_BLINK',lambda: cloud('blink')),
 ('RAIN_UP',    lambda: rain('dot', 'smile')),
 ('RAIN_HAPPY', lambda: rain('happy', 'grin')),
 ('RAIN_BLINK', lambda: rain('blink', 'smile')),
 ('SNOW_UP',    lambda: snow('dot', 'smile')),
 ('SNOW_TONGUE',lambda: snow('dot', 'tongue', False)),
 ('SNOW_HAPPY', lambda: snow('happy', 'grin')),
 ('COLD_WAVY',  lambda: cold('dot', 'wavy')),
 ('COLD_O',     lambda: cold('dot', 'o')),
 ('COLD_BLINK', lambda: cold('blink', 'wavy')),
 ('COLD_SMILE', lambda: cold('happy', 'smile')),
 ('HOT_PANT',   lambda: hot('shut', 'pant')),
 ('HOT_SHUT',   lambda: hot('shut', 'flat')),
 ('HOT_LICK',   lambda: hot('dot', 'tongue')),
]
ANCHOR = (BX + 8, BY + 15)   # body's bottom centre on the work canvas

def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out = os.path.join(here, '..', 'firmware', 'pocket_jumbotron', 'bud_sprites.h')
    keys = list(PAL.keys()); index = {k: i + 1 for i, k in enumerate(keys)}
    lines = ["// Weather buddy poses, made by tools/make-buddy.py (don't edit). Palette (index 0 = see-through); each pose",
             "// is run-length coded rows: byte n < 128 = n+1 palette indices follow, n >= 128 = n-127 see-through pixels.",
             "// ax/ay = the body's bottom centre in the pose.",
             'static const uint8_t BUD_PAL[%d][3] PROGMEM = {{0,0,0},' % (len(keys) + 1),
             '  ' + ','.join('{%d,%d,%d}' % PAL[k] for k in keys) + '};']
    spr = []; total = 3 * len(keys)
    for name, fn in POSES:
        p = fn(); g = p.g
        ys = [y for y in range(CH) if any(c != '.' for c in g[y])]
        xs = [x for x in range(CW) if any(g[y][x] != '.' for y in range(CH))]
        y0, y1, x0, x1 = ys[0], ys[-1] + 1, xs[0], xs[-1] + 1
        assert (x1 - x0) * (y1 - y0) <= 1600, name + ' is too big for budPix in buddy.ino'
        flat = [index.get(g[y][x], 0) for y in range(y0, y1) for x in range(x0, x1)]
        bs = []; i = 0; n = len(flat)
        while i < n:
            j = i
            if flat[i] == 0:
                while j < n and flat[j] == 0 and j - i < 128: j += 1
                bs.append(127 + (j - i))
            else:
                while j < n and flat[j] != 0 and j - i < 128: j += 1
                bs.append(j - i - 1); bs += flat[i:j]
            i = j
        total += len(bs) + 8
        lines.append('static const uint8_t BUD_%s_D[] PROGMEM = {%s};' % (name, ','.join(map(str, bs))))
        spr.append((name, x1 - x0, y1 - y0, ANCHOR[0] + p.shift - x0, ANCHOR[1] - y0, p, x0, y0))
    lines.append('struct BudSprite { uint8_t w, h; int8_t ax, ay; const uint8_t *d; };')
    lines.append('enum { %s };' % ', '.join('BS_' + s[0] for s in spr))
    lines.append('static const BudSprite BUD_SPR[] = {')
    for name, w, h, ax, ay, *_ in spr: lines.append('  {%d, %d, %d, %d, BUD_%s_D},' % (w, h, ax, ay, name))
    lines.append('};')
    open(out, 'w').write('\n'.join(lines) + '\n')
    print('wrote', out, 'about', total, 'bytes of flash for', len(spr), 'poses')
    if len(sys.argv) > 1:   # contact sheet, 8x, on black
        from PIL import Image
        S = 8; im = Image.new('RGB', (len(spr) * 34 * S, CH * S))
        for k, (name, w, h, ax, ay, p, x0, y0) in enumerate(spr):
            for y in range(CH):
                for x in range(CW):
                    c = p.g[y][x]
                    if c != '.': im.paste(PAL[c], (k * 34 * S + x * S, y * S, k * 34 * S + x * S + S - 1, y * S + S - 1))
        im.save(sys.argv[1])

main()
