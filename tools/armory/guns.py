"""One authored profile per inventory ID. Run with ID(s) or 'all'."""
import sys
from mesh import *

def m1911():
    # Scalloped frame, arched mainspring, spur hammer and checkered rosewood.
    grip(1,-21,-119,27,blue,walnut,-16)
    panel(0,29,[(-39,-7),(120,-7),(121,-20),(100,-24),(19,-24),(8,-31),(-12,-34),(-23,-21),(-44,-19)],iron,2)
    guard(30,-21,48)
    panel(0,10,[(-41,1),(-32,-6),(-20,-8),(-23,9),(-43,14),(-47,11)],steel)
    pin(-29,4,6,3)
    pin(10,-30,16,4)
    for x in sides:
        box(x*15,-14,22,3,6,40,steel)
        box(x*15,-14,-13,4,4,15,blue)
    magazine([(0,-21,13),(-21,-120,14)],20,steel)
    part('action')
    beam([(-31,4,26,21,5),(-27,4,29,25,6),(117,4,29,25,6),(128,4,26,24,5),(157,4,26,23,5)],blue)
    ribs(14.55,-25,2,10,2.4,16,steel,4)
    for s in sides:
        box(s*14.5,2,55,1,1.3,96,steel)
        box(s*14.5,9,65,1,1.3,82,iron)
    for x in sides:
        box(x*14.5,5,39,1,4,36,iron)
        for i in range(8): box(x*15,5,25+i*4,.6,2,1.3,steel,.2)
    box(6,14,34,14,6,36,black)
    barrel(15,50,6,steel,11,6)
    sight(-15,148,26,15,15)
    part('barrel')
    bore(49,161,9,steel,y=5)
    barrel(111,157,6,iron,-9)
    barrel(155,158,4,bright,-9)
    export('m1911','slide',26,(-5,-33,14),37,(-1,-115,-21),scale=1.48)

def p08():
    grip(0,-37,-109,28,iron,oak,-14)
    panel(0,30,[(-51,-2),(78,-2),(70,-21),(22,-23),(-23,-20),(-48,-14)],blue)
    guard(28,-18,47,iron)
    pin(-10,-19,16,5)
    box(-16,-11,28,5,12,25,steel)
    magazine([(6,-15,13),(-38,-111,15)],21,steel)
    part('feed')
    rod((-16,-112,-38),(16,-112,-38),6,walnut)
    part('barrel')
    barrel(38,77,14,iron,6)
    bore(75,176,10,blue,y=6,end=7)
    barrel(72,79,14.4,steel,6)
    sight(-35,168,28,12,12,'blade',mint)
    part('action')
    beam([(-46,6,25,13,3),(-29,7,24,16,3),(-8,7,21,14,4)],iron)
    for x in sides:
        rod((x*10,8,-9),(x*19,8,-9),10,steel)
        for k in range(10):
            a=k*tau/10
            rod((x*13,8+9*sin(a),-9+9*cos(a)),(x*19,8+9*sin(a),-9+9*cos(a)),1.5,blue)
    pin(-10,8,19,4,iron)
    part('forward link')
    panel(0,20,[(-10,13),(36,13),(37,3),(-10,3)],steel)
    pin(30,8,11,3)
    export('p08','toggle',28,(-4,-31,10),14,(0,-110,-37),(0,7,-46),1.42)

def p38():
    grip(1,-11,-115,30,blue,leather,-20,False)
    panel(0,29,[(-39,-6),(80,-7),(84,-18),(72,-26),(15,-25),(-18,-31),(-38,-17)],iron)
    guard(30,-23,48,blue)
    pin(3,-18,15,4)
    pin(58,-16,15,3)
    line(-16,[(8,-14),(41,-14),(44,-18)],2,steel)
    panel(0,10,[(-41,-11),(-30,-9),(-36,8),(-48,15),(-51,10)],iron)
    magazine([(2,-21,14),(-12,-114,15)],22,iron)
    part('action')
    beam([(-34,4,29,25,5),(-19,5,30,29,6),(26,4,30,27,6),(42,3,28,21,6)],iron)
    for x in sides:
        panel(11*x,6,[(36,12),(90,6),(94,-10),(34,-9)],blue)
    barrel(87,97,13,iron,4)
    ribs(15,-27,4,8,2.7,19,black)
    pin(8,10,16,5,steel)
    line(-18,[(8,10),(-13,15)],2.3,steel)
    part('barrel')
    bore(37,161,9,steel,y=5,end=7.6)
    barrel(35,65,11,bright,5)
    barrel(142,154,8.5,iron,5)
    for i in range(5): barrel(69+i*3,70+i*3,9.3,iron,5)
    sight(-15,150,29,17,11,'blade',amber)
    export('p38','slide',29,(-5,-33,15),43,(0,-115,-12),scale=1.5)

def python():
    grip(1,-23,-134,34,walnut,cherry,-32)
    panel(0,29,[(-39,-28),(-30,4),(1,20),(76,20),(83,8),(80,-27),(66,-34),(66,16),(8,16),(8,-31),(56,-33),(30,-45),(-25,-39)],steel,3)
    box(0,19,40,23,6,78,iron)
    guard(22,-40,48,iron)
    pin(-12,-19,16,5,blue)
    panel(-16,4,[(-17,-9),(-18,1),(-7,1),(-4,-7)],iron)
    part('action')
    panel(0,12,[(-31,-22),(-19,2),(-38,17),(-53,16),(-51,11),(-36,8)],iron)
    part('barrel')
    bore(70,235,12,steel,y=5)
    barrel(70,232,9,iron,-11)
    for i in range(7): box(0,18,81+24*i,12,9,10,steel)
    box(0,22,150,14,4,166,iron)
    sight(-9,224,35,18,23,'blade',red)
    part('feed')
    barrel(9,65,23,steel,-7)
    barrel(8,12,23.5,iron,-7)
    for i in range(6):
        a=tau*i/6
        barrel(15,54,4,iron,-7+20*cos(a+.52),20*sin(a+.52))
        x,y=14*sin(a),14*cos(a)-7
        barrel(7,8,5.4,black,y,x)
        part('chamber '+str(i))
        barrel(6,33,4.6,brass,y,x)
        barrel(5,7,5.1,oak,y,x)
        barrel(4,5,2,bright,y,x)
        part('feed')
    part('crane')
    panel(-12,10,[(5,-27),(74,-27),(75,-19),(8,-12)],iron)
    export('python','cylinder',35,(-6,-46,16),15,(0,-7,14),(-14,-29,41),1.31)

def mp40():
    grip(4,-17,-138,33,blue,leather,-33,False)
    guard(30,-34,58,iron)
    panel(0,39,[(-64,-14),(202,-13),(202,-37),(80,-39),(-52,-42)],leather,3)
    barrel(-73,221,22,blue)
    box(-21,6,64,3,9,119,black)
    barrel(-77,-74,15,iron)
    barrel(-78,-77,11,black)
    for f in [-64,-51,148,185,215]: barrel(f-3,f+4,23.4,iron)
    for x in sides:
        line(x*24,[(-29,-25),(-259,-66),(-301,-70),(-304,-141),(-281,-146),(-30,-31)],5,iron)
    pin(-30,-31,30,13,iron)
    box(0,-134,-301,52,22,16,blue)
    ribs(20,87,-27,9,7,17,iron)
    box(0,-42,175,40,70,50,iron,4)
    magazine([(175,-45,21),(175,-213,21)],31,blue,2)
    sight(4,431,43,20,10,'hood')
    part('action')
    rod((-14,6,104),(-43,6,104),6,steel)
    rod((-36,6,104),(-44,6,104),10,iron)
    part('barrel')
    bore(224,456,13,iron,end=10)
    barrel(217,243,20,steel)
    barrel(244,251,17,blue)
    barrel(418,436,15,blue)
    box(0,-15,369,10,9,128,steel)
    export('mp40','bolt',43,(-4,-12,134),87,(0,-178,175),(-42,6,104),1.09)

def thompson():
    stock([(-320,-115,42,114,11),(-287,-107,46,117,15),(-113,-58,42,70,10),(-61,-55,36,47,10),(-26,-46,36,29,6)],walnut)
    grip(-1,-33,-151,37,walnut,oak,-40)
    guard(28,-41,58,blue)
    panel(0,39,[(-109,-14),(129,-14),(120,-37),(-22,-45),(-49,-42),(-69,-31),(-109,-30)],blue)
    beam([(-114,2,44,41,4),(118,2,44,41,4),(200,2,40,41,4)],iron)
    for x in sides:
        box(x*22,5,85,2,17,50,black)
        box(x*23,5,80,2,13,35,blue)
        box(x*23,-12,-29,2,2,134,steel)
    box(0,22,-4,9,2,172,black)
    for i in [-68,108,187]: pin(i,-6,22,2,steel)
    for f in [229,365]: band(f,-31,48,42,leather,4)
    pin(-12,-27,22,5)
    pin(54,-27,22,4)
    magazine([(160,-8,26),(160,-212,26)],34,iron,3)
    stock([(213,-32,45,43,9),(247,-34,50,48,11),(365,-32,47,44,12),(390,-28,36,31,9)],oak)
    sight(-89,462,50,21,12,'peep')
    part('action')
    rod((0,21,65),(0,36,65),5,steel)
    rod((0,34,65),(0,39,65),10,blue)
    part('barrel')
    bore(192,516,14,blue,end=11)
    for i in range(25): barrel(204+i*4.6,206+i*4.6,17,iron)
    barrel(446,513,16,iron)
    for f in range(474,511,8): barrel(f,f+3,16.3,black)
    export('thompson','bolt',50,(0,-22,307),92,(0,-161,160),(0,36,65),1.04)

def ppsh():
    stock([(-363,-98,43,123,14),(-318,-88,49,121,15),(-190,-60,44,74,14),(-121,-76,39,50,12),(-80,-79,38,53,11),(0,-37,41,46,9),(148,-31,52,43,12)],oak)
    guard(22,-44,73,iron)
    barrel(-104,176,25,blue)
    barrel(-107,-102,23,iron)
    barrel(-108,-107,17,blue)
    barrel(-109,-108,5,steel)
    ribs(25,-34,-2,7,9,13,iron,1)
    box(0,-15,49,47,19,255,iron)
    pin(118,-8,26,6)
    pin(-71,2,25,3)
    sight(8,472,45,21,21,'hood',mint)
    part('feed')
    barrel(103,179,73,iron,-89)
    for f in [99,177]:
        barrel(f,f+6,76,blue,-89)
        barrel(f-1,f+7,53,steel,-89)
        barrel(f-2,f+9,48,iron,-89)
        barrel(f-3,f+11,16,blue,-89)
    for i in range(24):
        a=i*tau/24
        barrel(103,178,2.4,blue,-89+72*cos(a),72*sin(a))
    part('action')
    rod((22,3,85),(49,3,85),6,steel)
    rod((40,3,85),(50,3,85),10,blue)
    part('barrel')
    bore(165,512,11,black)
    for i in range(13):
        f=174+24*i
        barrel(f,f+8,23,iron)
    for a in range(8):
        barrel(172,492,5,iron,18*cos(a*tau/8),18*sin(a*tau/8))
    barrel(469,506,23,iron)
    panel(0,39,[(482,-17),(502,-13),(523,15),(512,24),(487,17)],blue)
    export('ppsh','drum',45,(-22,-117,143),101,(-24,-130,141),(48,4,85),1.02)

def sten():
    barrel(-118,208,21,iron)
    for f in [-118,98,149,201]: barrel(f,f+8,23,blue)
    panel(0,32,[(-81,-13),(66,-15),(59,-30),(12,-37),(-12,-44),(-83,-34)],iron)
    guard(21,-31,57)
    line(0,[(-111,0),(-335,-48),(-337,-150),(-286,-118),(-326,-93)],10,blue)
    line(0,[(-55,-35),(-99,-119),(-69,-123),(3,-38)],7,iron)
    pin(-65,-25,17,6)
    box(20,5,13,4,8,105,black)
    barrel(-123,-116,23,blue)
    pin(77,0,21,3,steel)
    box(-35,0,131,69,38,51,blue)
    sight(-71,288,39,20,13,'peep',bone)
    part('feed')
    box(-150,0,131,176,29,44,iron,3)
    for x in [-95,-151,-217]:
        rod((x,0,108),(x,0,106),3.7,black)
    box(-237,0,131,8,33,48,blue)
    for y in [-9,9]: box(-151,y,109,154,3,3,steel)
    part('action')
    rod((8,13,53),(41,35,53),6,blue)
    part('barrel')
    bore(185,348,10,iron)
    barrel(217,306,17,blue)
    for j in range(8):
        a=tau*j/8
        for f in range(232,299,14):
            rod((15*cos(a),15*sin(a),f),(17.2*cos(a),17.2*sin(a),f),4.6,black)
    export('sten','side',39,(-26,12,120),91,(-191,0,131),(36,32,53),1.08)

def type100():
    stock([(-327,-91,42,110,12),(-265,-88,46,112,14),(-139,-52,42,76,15),(-85,-64,40,52,10),(-27,-58,42,54,10),(26,-31,47,45,11),(197,-21,50,45,9)],cherry)
    barrel(-43,201,23,blue,3)
    barrel(-49,-42,24,iron,3)
    barrel(-50,-49,17,blue,3)
    pin(37,6,24,3)
    band(12,-16,48,36,blue,6)
    guard(31,-48,66,iron)
    band(180,-10,54,55)
    box(-30,0,132,55,33,49,iron)
    pin(13,-26,24,3)
    for x in sides: box(x*24,-22,82,3,6,100,leather)
    sight(31,424,45,24,17,'blade',bone)
    part('feed')
    path=[(110,-41),(110,-93),(118,-149),(142,-212),(184,-269),(216,-239),(182,-190),(163,-143),(155,-92),(155,-41)]
    panel(0,30,path,iron,2)
    for k in [0,1]:
        line(15,[(123+k*13,-56),(125+k*13,-106),(138+k*13,-164),(154+k*13,-194),(181+k*13,-235)],1.8,blue)
    # Rotate the curved magazine out of the side port.
    for i,(pts,n,c) in enumerate(groups['feed']):
        groups['feed'][i]=([(y,-x,z) for x,y,z in pts],(n[1],-n[0],n[2]),c)
    part('action')
    rod((12,9,65),(44,19,65),5,steel)
    rod((39,17,65),(51,21,65),9,iron)
    part('barrel')
    bore(178,479,12,steel,y=3)
    barrel(197,455,19,iron,3)
    for i in range(13):
        for j in range(10):
            a=tau*j/10
            f=214+i*18+(j%2)*8
            rod((16*cos(a),3+16*sin(a),f),(19.2*cos(a),3+19.2*sin(a),f),5.5,black)
    barrel(412,438,21,blue,3)
    box(0,-24,404,17,22,82,blue)
    export('type100','side',45,(-7,-12,193),109,(-190,0,170),(48,20,65),1.03)

def stg44():
    stock([(-313,-56,46,105,14),(-276,-52,49,102,12),(-230,-43,46,95,13),(-156,-12,39,57,9),(-66,-6,39,50,8)],walnut)
    grip(-4,-38,-154,33,iron,walnut,-44)
    guard(22,-42,65,iron)
    barrel(-86,34,22,blue,11)
    barrel(34,112,20,black,11)
    barrel(112,221,22,blue,11)
    box(-22,12,65,3,7,128,black)
    box(0,32,1,16,5,50,iron)
    barrel(-93,-78,23,iron,11)
    panel(0,43,[(-86,8),(204,5),(199,-52),(93,-62),(54,-42),(-60,-43),(-84,-29)],iron,3)
    ribs(22,102,-29,6,14,42,blue,-5,2)
    for x in sides:
        for y in [-12,-29]: box(x*22,y,6,3,7,143,blue)
    pin(-34,-26,24,6)
    pin(66,-16,24,4)
    line(-25,[(-34,-26),(-6,-18)],3,steel)
    magazine([(146,-33,34),(148,-112,34),(158,-169,34),(179,-216,34),(212,-257,32)],30,iron,3)
    sight(132,536,58,27,9,'hood')
    part('action')
    rod((-14,12,116),(-56,12,116),7,iron)
    barrel(33,113,21,iron,11)
    part('barrel')
    bore(194,584,13,iron)
    barrel(198,466,12,blue,21)
    box(0,-5,320,48,49,205,iron,8)
    for x in sides:
        for f in range(237,404,17): box(x*24,3,f,3,13,8,black)
        box(x*24,-14,321,4,5,157,blue)
    band(433,11,34,52,blue,18)
    export('stg44','bolt',58,(-1,-1,326),111,(0,-201,172),(-55,12,116),1.03)

def garand():
    stock([(-352,-91,45,119,14),(-300,-85,49,121,13),(-173,-53,47,83,14),(-119,-61,42,66,14),(-68,-69,41,53,14),(12,-38,46,57,12),(160,-34,53,62,12),(395,-20,45,40,9),(591,-16,41,29,9)],walnut)
    guard(22,-62,68,blue)
    box(0,-60,92,42,10,117,iron)
    for x in sides:
        box(x*22,0,66,7,33,185,blue,3)
        rod((x*12,22,12),(x*32,22,12),11,iron,n=24)
    box(0,-1,8,50,31,76,iron,4)
    pin(10,22,32,8)
    for i in range(7): box(0,14,-19+i*3,26,2,1.3,steel)
    box(21,-7,287,8,11,308,blue)
    band(401,-3,49,60,iron,20)
    band(583,-3,44,55,blue,19)
    sight(4,704,46,14,9,'peep',amber)
    part('feed')
    box(0,-19,94,34,32,51,iron,2)
    for i in range(8):
        x=7 if i%2 else -7
        y=-47+6*i
        barrel(50,121,6.1,brass,y,x)
        barrel(115,136,5,cherry,y,x,1)
    part('action')
    box(0,7,93,37,18,89,steel,4)
    line(0,[(131,4),(136,15)],4,iron)
    rod((15,5,121),(44,12,119),7,iron)
    part('barrel')
    bore(130,759,14,iron,end=9)
    barrel(155,577,19,walnut,6)
    barrel(598,718,10,blue,-17)
    band(703,-6,32,50,blue,23)
    export('garand','clip',46,(-6,-19,304),92,(0,3,95),(42,11,119),.98)

if __name__=='__main__':
    for key in sys.argv[1:]:
        if key=='all':
            keys=[s.split('.')[1].split(']')[0] for s in Path('assets/weapons.cfg').read_text().splitlines() if s.startswith('[weapon.')]
        else: keys=[key]
        for name in keys:
            start()
            globals()[name]()
