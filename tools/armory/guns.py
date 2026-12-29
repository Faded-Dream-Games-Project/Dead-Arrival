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

if __name__=='__main__':
    for key in sys.argv[1:]:
        if key=='all':
            keys=[s.split('.')[1].split(']')[0] for s in Path('assets/weapons.cfg').read_text().splitlines() if s.startswith('[weapon.')]
        else: keys=[key]
        for name in keys:
            start()
            globals()[name]()
