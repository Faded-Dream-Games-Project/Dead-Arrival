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

if __name__=='__main__':
    for key in sys.argv[1:]:
        if key=='all':
            keys=[s.split('.')[1].split(']')[0] for s in Path('assets/weapons.cfg').read_text().splitlines() if s.startswith('[weapon.')]
        else: keys=[key]
        for name in keys:
            start()
            globals()[name]()
