# Panel probe: the 12-hour screen at a sunny noon on four sky blues, numbered, to pick the day color by eye.
# python sky-blues.py <out folder>   (needs Pillow) writes blue1.gif .. blue4.gif, 128x64.
import base64, sys, zlib
from PIL import Image
D = 'c-rlmdrVVT9LLF$CC0=o3x7<*NSvFI7{lh2EzU*VG})4wELmK#N2W{0{+PODL}l>>W|KffK|lm~C`Clr#21PvuR?)>ZLPeD$h*7?rL?>*2>$lF9CoekZ7H|6g)Haf8*=YG_x|Yl{C?+q&TTzBXj>Gms%3|@Y<0~UO<%v&T61>UYM|I`E#6*7Mk;PJv0~1P|C}js8-F{ac26`{#Iz6D!6{&!3-eRK^OSdV*2fDHO{|#q2@B(I>r~k2cuxiM7b}`rG2Ou5ar1Fxbizzq^k|~Q<TW1wOE9nb2=jkiQ+v*Z&z;f4iYX#|N8CmLe+MVKo1=*p(-wbWc1`)uE2bUu5e#1}{=Ab{FfnnXi4~I<wSfJ<9kzn~pZAjsc5HE@i4}7}_&YN?>j5rEG{G_bZ}d`8QBhGrprs$eQR<Lx<bQb?TwgwWoU;-#Jt6)Tip72WEB&BqE7X1pHJ^a$Barz*wl~G%Lf}U|u)+~C$TzU3am%3HA9?~n7Yr@Cp>8|5PUXTBpvhpJBkI#jpg#mAD_}eqCW>J!2lQtspLz2HnBV>A^Jq1RuR-~HpxO*|JE8Y5H0*+heqfSA<{PXj;kpn=7h;Ft+iLcnLbq3MgNpYdXBGRm`ZK8507FtRmBX+SMyg?~0mfTlq6;SbVaiB3+k)S#Gc~sj6qGh{*arqj`uc~NiD#AScAF34f{XnBUJf_B;mKE^_z(>FqrLftj>4we2QXSg_!|eB^}6<nu|ZW;Bc;t-_Tll;lTmrko=pu7jj`$IH_bT(aKp*&c`m)qD$5HD1+0do%A{km3&GPy)#!j4#-18<^)S&5lLIhif@y{_=Y-|0H;fX(S8u7+wOtP%YYWR7Z$GGuN|p_eFgOMJ^&?f9?x-YbOIz3Uq|y9^i}m(OzrL?MAoSJI-lB0`AsA&~EUU{1>uxS;Zz!&>E>=`XZ(K|nGinX`PW?b%ZM`-!sid*Be|q{k<&O}$dyNP@Gy8FUQ(s(adCaBK&~pXf?Z1K<!PI2u)t#4=9X)jq6Vcexl_!0~8^`ps$8%%la8F5_=3Z@PxURjVOcGIeDf(7?%;{rcX#PgMwy;>4BDsGeJR3tbH0v-j<uAFWJQY`jWiORCU%jbD?5N4fDTI$xqfF5n7;@*wfQ-cSisRwA>e}{yu1R@ZNWKBLpo*(!rHP?kO~p-h1<K6W#1kiCga4WuX#%EWP}ib<Tpb#gzVDzUIlUZ1scJeeXDKQFKhNgHUzVRsDGiCv-+LqrujCdzk*nI!aB>Rke>(U#rsG1I{My~>wCk$K1nK@i(s=meE11kT`}~=b)R>}_sJn3ylCV&`{zxIy)GC{v)|8ej4j)O{8<2D{t(b(0NGQhOls}5pJQ2AP9#`~R&`mtu6Oci!eE(~@`3;u*@huo%#Bx@~1f4`h9S?~-9!k2>FI+wql62r;-0y+Oj)bBT_C>^;--S|9Eq>Ymg_QDf18}BdEvrgjR^)g_G#xJD@40ln08#!T@;|gjW+8LbyuFma==^0nG(?0j(;UP+`NdW*<u4Y0^mgRQ;YG3VyOSAh1k-ew(fIT9O1E?T>7wA|;>#%3GwPk@hQsKxm>vnEjV4oosorJYJ9x*(ba&%ROZFj8BANmL#m^`=Az|j}0k+_~li7=;;VJUh_+#(5YTJlxBiCiPzK)T3&uWJJk#$RG3WW2o`jV}4q^*sfEop46A#76We!$r=D&Jztf0yfeiT_LrIQ}FBl&$0Z$16WT!YpT`-5m77Rap3YFf}6;+f9Xjrd%Jct3Sg>6SkDVNAeb;{O4EyiuGtOvnkN{zu=FjX7CNSR&!mwlGTQckIkK**1vH6r@x&QrT~oy*8<cGdDeFRgRjf<?!EHn(4n0~1F2ig7hmfC!uXr=-bRwM{FR$<A|UhNrK>E2@Vir2bR;b2_?t4np!*+D_Meyn)Ns*SB3x$?II}N|6P^<I?XfG`qP?}zK0Wb%9BR7%cQOT7+lJe35#in*tp;UY{9PBl2>jMaFXZ15<4cO4(i3Y6ps`~X%!OA_9C-pCg~iV~52Yt!3Xn6J3=v|tCf|DI9j@{zd{?9ZQFkVI5fQ6L5%O5}xJ*;{ZulXlBX$i6fupeCaj8Y@=DQur%FRDJ(qF#Z@gf%O$;pDS{az}fji2wfBRe+`!uP*<A#CPP@$wh;kHmV!&0Q9^xq`n%v*2%$9m-#rZ_`HG|FR8rDy@(4fXL200>aKKf^|TPk7RL0Kq&5UXQDaz39Ugna>bEPVtvdTP*^qvl!Tr8or&h;C$z3}Q3h*kS~)pPvG_Yb!A0cH``3|Pck&m}e|U$#;QnK7hOXl;Y^3%bLlpj^FQbA%EyDU2m%sDtkxThoPbC2{t+y6V^0(fxIEl-a|1YYTw7IDL3v1w}l>'
F = zlib.decompress(base64.b85decode(D))                     # the scene; exactly SKY = let the new sky through
SKY = (100, 175, 232)
MIDS = [(85, 160, 215), (100, 175, 232), (115, 190, 245), (135, 205, 255)]
NUM = {1: "..#.. .##.. ..#.. ..#.. .###.", 2: ".###. ....# ..##. .#... #####", 3: "####. ....# .###. ....# ####.", 4: "#..#. #..#. ##### ...#. ...#."}
for n, m in enumerate(MIDS, 1):
    top = (m[0] - 35, m[1] - 30, m[2] - 12)
    low = (min(255, m[0] + 55), min(255, m[1] + 28), min(255, m[2] + 8))
    im = Image.new("RGB", (128, 64))
    for y in range(64):
        v = min(2, max(0, (y - 12) * 2 / 41)); q = 0 if v < 1 else 1
        a, b = (top, m, low)[q], (top, m, low)[q + 1]
        for x in range(128):
            p = tuple(F[(y * 128 + x) * 3:(y * 128 + x) * 3 + 3])
            im.putpixel((x, y), tuple(round(i + (j - i) * (v - q)) for i, j in zip(a, b)) if p == SKY else p)
    for y in range(12, 23):
        for x in range(119, 128): im.putpixel((x, y), (0, 0, 0))
    for r, row in enumerate(NUM[n].split()):
        for c, ch in enumerate(row):
            if ch == "#": im.putpixel((121 + c, 15 + r), (255, 60, 60))
    im.save(f"{sys.argv[1]}/blue{n}.gif")
