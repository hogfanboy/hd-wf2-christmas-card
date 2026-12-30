# Panel probe: the 12-hour screen from noon to night with three ways for the sky to go through sunset, numbered.
# python sky-evenings.py <out folder>   (needs Pillow) writes eve1.gif .. eve3.gif, 128x64.
import base64, sys, zlib
from PIL import Image
D = 'c-rlpdrTBp6o>hvwvAeC6PrduZE9O9v8~25m`ZI_YBf!?MWeR1DoW!cRjNh_t@v0KbWuPg1yMm+M3f@b2OyL;q96;1y9f&?3%D$AmS<6kr{_9!y4}YxJ3CM;_vRNeGk5pw?03#R=iHqH8yh-?#F&>`g5sDm&|q5o@}kZ_98>zUCdXGNdkw^AihHaI0t0c({tx)GkVWCoa^{$_lt0UvW6C08;;trZmZ~|(Jo%e+how_|++lodd}<Pl0U|5;TW`%G{+3#MUikA*7ouCE{H@9V)?4E)!2*)cV3uHu`18TSpTAhv`17|Y<|%(+<-mIWLoomFXJRQaajls|Ev)l-Uib^k*dki%x5>9M`3!~r-y&kx>;(p{_zuD3-|znShuAtQDk`esAaJJ{??2^#Y6JvO7Yris-T%;rG&@LnAL8DkSO$;3Y&0ZKhFp7cT<i#nxgh_9Vi`RCnIC}C5j<ab;${O!UxI*95I>1r!RzRn-82`84ZL0n+5)J}={rT#$45cXD-b;aLSKb5uR+-|Xp)la$&>jQ>}k?<Xd9cVG?Z;W<Qvt{PzLo1(B{`gdSjl4nnb9+2340JcnsmMS_;|I;o93!^f@H;B_%F{ZC%jb&G1h<orG7^_f%y?N=04)rEQ@0drD}m{Ifj2E-nJJa?oVM!!)S54%JtBRpC$>0flow7Xo(|z{NKpYCQOl<Tlu<szLsp)s4!lc})D*R;U^N@~qtan>my@2~k};=-QyQ30i7ZCr*|hmh{#Xb{8kNrib?^V;TNX^;>78Gdx%gx>F#ZMdJU&nC{Isq#UQ&85(SDB?j9%psh1EFh29h<t}ZrM)9C1F|RDIn2rAsFByf;@bA$yRK{mOi?%#0OcNJfds(K5^zW3%G<dIjtcqpw&m*}%s3UrEq@a$1Q)3~<7EX>Oy%4sexFgWpl!30br?%mKLN4+z2uo2V6c)wgW}i(}-BesUc(GKjVE89r{^MqP=B0D7iPz$XIsZIwS&O1nla{GXO)lH-QMqrMX17bDn-gd<;bC%1#CF~JA3J^KcEoP%_I2pa_5taOaN{G0d>tE6QX~Go9Yg-NkAycDKd8zmQfDYrB~b|;7h<=C1%2bk<ezB2=!hec{yT$0eZu#<`kf28Fl^!9Pm))q7b;}&6<5>qH|{9$^{;T-s^03{Tb<Wioei}&8ZRB}lsI-AnB9@$*%rCBBXL*PVF&OULE0guqp?Bt^|b1=+X`7idEBiyXYX77SFUdj4PSY@MXjx`s6ze;r{n#c{dO(&x)Odh*z2q;FmlVcdxvxUXKnFKcahwd{95SlS?an?wRuBjSdb<*<e^Nejqq%cuI!LFw)ib+KQyb|+rHCxcE_Pl$rj*Q|8LUZZCB4Um;Kq2GwE)pk~RcHeeZuOBqcBEM#_nV#NhaIyJUWAd{6H=yJN`#*RS_s{BK&eXPB3O)V2GvTz2KI-+5=_Pk36j-KA>pCe2>w=ARd}dMxbgjt)7rdE2*1XOaw)YfpB>veD)YrmU4*U*mOkwKR5>51vM^4f=g&c+~c@$5!}AmmgtX^UDgatxNW;U+h6kFt0L!c^*rxUbjPczJtm?zy|vq%E20OKLDk_{0{<o$e&77FpY>gekS@fd7$AV@TUbcpWdAZ$^}ro82{oiUg`72of&vcT`+*~k$mY&sMr7xHWT3io}w>`91uQH!L;66v#1LO0zTnfz7DEAKqG~^<K%CRgm^*E1y6IPp&)xcb%BWdF}IV*FJD7|*9Agz1W{8M@dCO7S3!vrlZX)hqm1b&#s!p~D8WB&<O~54+#^vL1V6%bpORxBebgprA!i~ZV#IwMYWIgPQx{mnKj(`IMty{_1gPE2&i>7x=ox=T)CCqN|ALvwlf{c7c(E3!-AF|)aWbB5i?*vcI+BHtk<TsxW))Dj{P~l{=I%U$+)m0aR^$?=C;9Vxvh4L|TOuZ-x}ra0GY?CiT>_M?1^kbF*C*U_l{i7^a-wJCd*yQweou;BSNvpM%*2+9Z+5#cX4HOu4#S@%Px%Yr|0w-kB-zKm$N?7uGT%S)9Rnf!rt=f(L&vlHdtw&#?H%-zKP|xm`cHHL>hX=KjIg~&;NW_c6`nHiwZRi=11Hu6+BKiH*Y7#?BcH;z)CCyZT?vyIbtaNjgVGQFMwu-GUlU-9{Og0JF~M*0CsT@4z!Jd3j$Y6gUO}<s8Tcp+em3(^dLp_2Ib)JxgxHPAYy971BcH+_2p1sghEQ8ZOsYpQ<T32AOjG!S@cgAdcnS)EqcGsH)FO74JcU1$pFdKGup<i`XHt~EDEfHeY7QCjPhDxl3WvFOnKR4raRR2qwKfn_1}_uF-+;OPp!|jLr~i164m!wB4G-nU$9TYq<2C)7)tA8)!M7@wHRCU6r8RSw`-NuAmd_Odw<n4b?ywOYa#mX74pifh;C{R4w<j*Kp~m0bTX<U5e;GG_Za?yIuHZFp{9dv0k677^BeU`0ug^+E{(Kgo^$}}*`LoiRN!sS>py2#((XEP0Y=HQ4a1)U~&-mx)f2>J9B7R4)teN|E;&x@CR2Di0X#54+s;%7'
F = zlib.decompress(base64.b85decode(D))                     # the scene; exactly SKY = let the new sky through
SKY = (100, 175, 232)
SUNSET = 56                                                  # its column (about 5:30 PM); 10 columns = 1 hour
AT = (-22, -12, -4, 1, 8, 15, 25)                            # columns from sunset of the stops: top, middle, horizon
DAY = ((80, 160, 233), (125, 198, 250), (190, 233, 255))
NIGHT = (0, 0, 0)
V = {
 1: (((80, 150, 235), (170, 195, 250), (250, 230, 220)), ((110, 130, 220), (220, 165, 220), (255, 200, 150)),
     ((100, 90, 190), (200, 120, 180), (255, 150, 120)), ((60, 50, 140), (110, 70, 160), (170, 90, 140)), ((15, 20, 75), (25, 30, 100), (50, 40, 115))),
 2: (((80, 150, 230), (170, 200, 240), (255, 230, 170)), ((100, 130, 210), (250, 190, 130), (255, 175, 40)),
     ((80, 70, 160), (235, 120, 100), (255, 120, 20)), ((50, 35, 120), (120, 55, 130), (190, 70, 80)), ((15, 20, 75), (25, 30, 100), (50, 35, 105))),
 3: (((60, 140, 230), (110, 170, 245), (190, 215, 250)), ((55, 110, 210), (130, 130, 225), (255, 190, 130)),
     ((40, 75, 170), (100, 80, 180), (230, 120, 90)), ((30, 40, 125), (55, 45, 140), (100, 60, 140)), ((10, 20, 75), (18, 25, 95), (30, 30, 105))),
}
NUM = {1: "..#.. .##.. ..#.. ..#.. .###.", 2: ".###. ....# ..##. .#... #####", 3: "####. ....# .###. ....# ####."}
def mix(a, b, t): return tuple(i + (j - i) * t for i, j in zip(a, b))
def column(stops, x):                                        # the three colors of column x
    s = min(AT[-1], max(AT[0], x + 0.5 - SUNSET))
    k = max(i for i in range(len(AT) - 1) if AT[i] <= s)
    t = (s - AT[k]) / (AT[k + 1] - AT[k])
    return [mix(stops[k][q], stops[k + 1][q], t) for q in range(3)]
for n, mid in V.items():
    stops = (DAY,) + mid + ((NIGHT,) * 3,)
    im = Image.new("RGB", (128, 64))
    for x in range(128):
        c = column(stops, x)
        for y in range(64):
            v = min(2, max(0, (y - 12) * 2 / 41)); q = 0 if v < 1 else 1
            p = tuple(F[(y * 128 + x) * 3:(y * 128 + x) * 3 + 3])
            im.putpixel((x, y), tuple(round(i) for i in mix(c[q], c[q + 1], v - q)) if p == SKY else p)
    for i in range(14):                                      # stars where it is night
        x, y = 72 + i * 37 % 54, 14 + i * 17 % 30
        if sum(im.getpixel((x, y))) < 120: im.putpixel((x, y), (170, 170, 190))
    for y in range(12, 23):
        for x in range(119, 128): im.putpixel((x, y), (0, 0, 0))
    for r, row in enumerate(NUM[n].split()):
        for c, ch in enumerate(row):
            if ch == "#": im.putpixel((121 + c, 15 + r), (255, 60, 60))
    im.save(f"{sys.argv[1]}/eve{n}.gif")
