"""Tailored sleeves, articulated leather gloves and field watch for gun grips."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).parent))
from mesh import *

hide, pad, welt, inner, thread=0x372b25,0x42362f,0x19191b,0x2a2926,0x615044
fabric, ridge, fold=0x4c4940,0x5b594d,0x3e403a

def section(p,tangent,w,h,n=14):
    u=unit(cross(tangent,(0,1,0) if abs(tangent[1])<.95 else (1,0,0)))
    v=unit(cross(tangent,u))
    return [add(p,add(mul(u,w*cos(tau*i/n)),mul(v,h*sin(tau*i/n)))) for i in range(n)]

def curve(path,c):
    rings=[]
    for i,(p,r) in enumerate(path):
        d=unit(sub(path[min(i+1,len(path)-1)][0],path[max(0,i-1)][0]))
        if i==0: u=unit(cross(d,(0,1,0) if abs(d[1])<.96 else (0,0,1)))
        v=unit(cross(d,u)); u=unit(cross(v,d))
        rings.append([add(p,add(mul(u,r*cos(tau*j/14)),mul(v,r*sin(tau*j/14)))) for j in range(14)])
    loft(rings,c)

def stitch(a,b,count,r=1,c=thread):
    for i in range(count):
        rod(mix(a,b,i/count),mix(a,b,(i+.62)/count),r,c,n=6)

def finger(joints,r):
    a,b,c,d=joints
    curve([(a,r*1.04),(mix(a,b,.72),r*.95),(b,r),(mix(b,c,.25),r*.89),
           (c,r*.91),(mix(c,d,.58),r*.86),(mix(c,d,.88),r*.69),(d,r*.22)],hide)
    for i,(p,q) in enumerate([(a,b),(b,c),(c,d)]):
        curve([(mix(p,q,.14),r*.92),(mix(p,q,.27),r*1.04),(mix(p,q,.66),r*.98),
               (mix(p,q,.83),r*(.78 if i<2 else .57))],pad if i<2 else inner)
        rod(mix(p,q,.055),mix(p,q,.106),r*.99,welt,n=12)
        if i==0:
            up=mul(unit(cross(sub(q,p),(0,1,0))),r)
            stitch(add(p,up),add(q,up),6,.7)

def coat(left):
    part('cuff')
    a=(-418,-287,-429) if left else (228,-314,-348)
    b=(-108,-92,-29) if left else (38,-135,-91)
    axis=unit(sub(b,a))
    loop=[]
    for j in range(24):
        t=j/23
        p=mix(a,b,t)
        size=(93-26*t)*(1+.045*cos(t*31)+.03*sin(t*53))
        points=section(p,axis,size,size*.94,24)
        loop.append([add(q,mul(axis,(2+5*t)*sin(k*.81+j*.37))) for k,q in enumerate(points)])
    loft(loop,fabric)
    for i in range(1,len(loop)):
        rod(loop[i-1][15],loop[i][15],1.6,fold,n=6)
        rod(loop[i-1][3],loop[i][3],1.3,thread,n=6)
    for t,r in [(.48,86),(.64,80),(.715,78)]:
        loft([section(mix(a,b,t+j),axis,r+k,r+k,24) for j,k in [(-.04,-9),(-.012,2),(.01,2),(.045,-9)]],ridge)
    for start,end,r,c in [(.72,.86,77,inner),(.745,.81,78,pad),(.82,.84,79,welt),(.84,1.04,65,welt),(.98,1.02,66,thread)]:
        rod(mix(a,b,start),mix(a,b,end),r,c,r-3,24)
    if left:
        # Watch dial on an inclined plane with individual indices and hands.
        center=(-143,-39,-84)
        normal=unit((-.44,.72,-.55))
        u=unit(cross(normal,(0,1,0))); v=cross(normal,u)
        def clock(angle,r,z):
            return add(add(center,mul(normal,z)),add(mul(u,cos(angle)*r),mul(v,sin(angle)*r)))
        for r,z,c in [(42,0,iron),(39,4,steel),(35,5,black),(32,6,0x16282a)]:
            rod(clock(0,0,z-9),clock(0,0,z),r,c,n=36)
        for i in range(12):
            a=tau*i/12
            rod(clock(a,23 if i%3==0 else 26,7),clock(a,30,7),1.35,bone,n=7)
        for a,r,c in [(1.2,21,bone),(3.8,14,bone),(5.5,26,red)]:
            rod(clock(a,0,8),clock(a,r,8),1.7,c,n=8)
        rod(clock(0,0,7),clock(0,0,10),3,brass)

def right():
    groups.clear()
    coat(False)
    part('palm')
    curve([((37,-139,-88),51),((37,-117,-66),54),((37,-94,-41),50),((43,-92,-11),37),((49,-90,8),19)],hide)
    for i in range(3):
        y=-87-23*i
        f=23-i*7
        finger([(62-i*3,y,-18),(57-i*3,y,f),(15-i*5,y,f+15),(-27,y,f+5)],12.8-i*.66)
        curve([((63,y,-41),10),((74,y,-23),12),((70,y,-2),9)],inner)
        stitch((77,y,-35),(77,y,-14),6)
    finger([(21,-109,-61),(-19,-91,-67),(-39,-69,-38),(-38,-60,11)],16)
    for j in range(3):
        stitch((17,-85-j*10,-88),(54,-85-j*10,-81),8)
    part('index')
    finger([(58,-74,-22),(60,-59,26),(38,-48,66),(2,-49,48)],12.9)
    glb('field_right')

def left():
    groups.clear()
    coat(True)
    part('palm')
    curve([((-112,-96,-36),54),((-78,-87,-17),50),((-27,-75,0),43),((17,-69,0),33)],hide)
    for j in range(4):
        z=-33+j*22
        finger([(-24,-75,z),(36-j*2,-66,z),(53-j*2,-35,z+1),(45-j*2,-2,z+2)],11.6+sin(j)*.8)
        stitch((-62,-111,z),(-20,-111,z),7,.83)
    for j in range(3):
        line(-77,[(-26+j*17,-91),(-16+j*17,-68)],3,inner)
    part('thumb')
    finger([(-65,-76,-26),(-68,-41,-13),(-57,-8,2),(-36,8,36)],15.8)
    glb('field_left')

right()
left()
