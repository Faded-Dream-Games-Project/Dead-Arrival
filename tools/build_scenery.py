"""Blender architecture for Snow Drop. Coordinates below are game XYZ, in metres.
Run blender -b --factory-startup --python-exit-code 1 -P tools/build_scenery.py
"""
from pathlib import Path
from math import sin, cos, pi, tau
from random import seed, uniform as U, choice
import sys
import bpy
from mathutils import Vector as V

ROOT = Path(__file__).resolve().parents[1]
sys.path.append(str(ROOT / 'deps/blender-python'))
PROPS = ROOT / 'assets/models'
verts, faces, colors = [], [], []
snow = (199, 215, 224)
iron = (48, 57, 64)
black = (21, 24, 28)
oak = (89, 62, 46)
brass = (185, 124, 57)
gold = (226, 178, 94)
ash = (131, 134, 133)
slate = (72, 81, 92)
teal = (38, 94, 103)
bulb = (255, 192, 106)
ice = (127, 211, 255)
wine = (109, 21, 31)
sides = (-1, 1)


def flush():
    if not verts:
        return
    mesh = bpy.data.meshes.new('Architecture')
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    col = mesh.color_attributes.new(name='Tint', type='FLOAT_COLOR', domain='POINT')
    col.data.foreach_set('color', colors)
    obj = bpy.data.objects.new('Winter', mesh)
    bpy.context.collection.objects.link(obj)
    verts.clear()
    faces.clear()
    colors.clear()


def part(points, polys, color):
    # Allow for split normals at export. Raylib indexes vertices with uint16.
    if len(verts) + len(points) > 10200:
        flush()
    base = len(verts)
    verts.extend((x, -z, y) for x, y, z in points)
    colors.extend([*(v / 255 for v in color), 1] * len(points))
    faces.extend(tuple(i + base for i in f) for f in polys)


def box(x, y, z, w, h, d, color):
    part([(x + i*w/2, y + j*h/2, z + k*d/2) for k in sides for j in sides for i in sides],
         [(0,2,3,1), (4,5,7,6), (0,1,5,4), (2,6,7,3), (0,4,6,2), (1,3,7,5)], color)


def pole(a, b, r, color, end=None, n=7):
    a, b = V(a), V(b)
    axis = (b-a).normalized()
    u = axis.orthogonal().normalized()
    v = axis.cross(u)
    ring = [u*cos(i*tau/n) + v*sin(i*tau/n) for i in range(n)]
    part([pt + radial*radius for pt, radius in [(a,r), (b,r if end is None else end)]
          for radial in ring],
         [tuple(reversed(range(n))), tuple(range(n,2*n))] +
         [(i,(i+1)%n,n+(i+1)%n,n+i) for i in range(n)], color)


def pipe(x, y, z, top, radius, color, end=None, n=10):
    pole((x,y,z), (x,top,z), radius, color, end, n)


def cable(a, b, sag=.55, radius=.017, color=black, steps=14):
    prev = V(a)
    for i in range(1,steps+1):
        t = i/steps
        pt = V(a).lerp(V(b),t)-V((0,4*sag*t*(1-t),0))
        pole(prev,pt,radius,color,n=5)
        prev = pt


def label(text, x,y,z, width, color, facing=1):
    curve = bpy.data.curves.new('Sign', 'FONT')
    curve.body, curve.align_x, curve.align_y = text, 'CENTER','CENTER'
    curve.space_character = 1.16
    curve.resolution_u, curve.extrude = 4, .014
    ob = bpy.data.objects.new('Sign', curve)
    bpy.context.collection.objects.link(ob)
    bpy.context.view_layer.update()
    sc = width / ob.dimensions.x
    source = ob.evaluated_get(bpy.context.evaluated_depsgraph_get())
    mesh = source.to_mesh()
    part([(x + a.co.x*sc*facing,y + a.co.y*sc,z + a.co.z*sc*facing) for a in mesh.vertices],
         [tuple(f.vertices) for f in mesh.polygons],color)
    source.to_mesh_clear()
    bpy.data.objects.remove(ob, do_unlink=True)
    bpy.data.curves.remove(curve)


def pine(x, z, h, ground=0):
    pipe(x,ground,z,ground+h,.03*h,oak,.016)
    for layer in range(6):
        y = ground+h*(.23+layer*.115)
        r = h*(.185-layer*.021)
        # Scalloped, overlapping skirts with broken snow ridges.
        for j in range(9):
            a = j*tau/9+layer*2.7
            outer = V((x+cos(a)*r*U(.88,1.22),y+h*U(-.042,.042),z+sin(a)*r*U(.88,1.22)))
            inner = V((x,y+.128*h,z))
            pole(inner,outer,.315*r,choice([(27,48,48),(36,60,55),(45,64,69)]),.01,5)
            if j%4 or layer>3:
                pole(inner+V((0,.121*r,0)),outer+V((0,.019*r,0)),.266*r,snow,.012,5)
    pipe(x,ground+.838*h,z,ground+1.04*h,.061*h,snow,.01,8)


def lamp(x,y,z,r,red,green,blue):
    glass = bulb if red > blue else ice
    if level == 'theater' or (level == 'cemetery' and abs(z)<8 and abs(x)<5) or y<0 and level=='frozen_railroad':
        ceiling = (5.6 if abs(z)<9 and abs(x)<13 else 3.2) if level=='theater' else (5 if y>0 else -.35)
        pipe(x,y+.14,z,ceiling,.022,iron)
        if y>3:
            for i in range(10):
                a = i*tau/10
                X,Z = x+cos(a)*1.1,z+sin(a)*1.1
                pole((x,y,z),(X,y-.14,Z),.032,brass)
                pipe(X,y-.13,Z,y+.12,.072,glass)
                pipe(X,y-.18,Z,y-.13,.11,gold)
                pole((x,y+.9,z),(X,y-.14,Z),.012,brass)
    elif level=='trenches':
        if y<0 and abs(x)>12:
            pipe(x,y+.16,z,-.34,.04,iron)
        elif y<0:
            pipe(x,y-.22,z,.44,.038,iron)
            pole((x,.36,z),(x,.36,9.85*(1 if z>0 else -1) if abs(z)>5 else 3.8*(1 if z>0 else -1)),.06,oak)
        else:
            x += .39
    elif level=='frozen_railroad':
        if x==-6:
            pipe(x,y+.16,z,3.2,.03,iron)
        else:
            pole((x,y+.24,z),(x,y+.24,z-2.1),.065,iron)
            pipe(x,y+.21,z,y+.37,.32,teal,.15)
    else:
        pipe(x,0,z,y-.19,.063,iron,.043)
        pipe(x,0,z,.35,.17,iron,.115)
        pipe(x,.32,z,.4,.14,brass)
    pipe(x,y-.23,z,y+.19,.149,glass,.17,8)
    pipe(x,y-.26,z,y-.19,.209,iron,.169)
    pipe(x,y+.17,z,y+.33,.258,iron,.078)
    pipe(x,y+.32,z,y+.38,.061,brass)
    for a in range(4):
        pipe(x+.155*cos(a*pi/2),y-.2,z+.155*sin(a*pi/2),y+.2,.014,iron)


def yard(rows):
    # Pitched nave, stone quoins and twin rose windows.
    for sign in sides:
        for i in range(28):
            x = sign*(i+.5)*.198
            top = 8.6-.61*abs(x)
            box(x,(5.32+top)/2,0,.199,top-5.31,16.58,slate)
            box(x,top+.036,0,.204,.12,16.84,snow)
        z = sign*8.34
        for x in (-4.86,-1.34,1.34,4.86):
            box(x,2.52,z,.38,5.04,.36,ash)
            for y in (.22,2.3,4.85):
                box(x,y,z,.55,.18,.51,slate)
            pipe(x,5,z,6.32,.37,ash,.016,4)
        pole((-1.37,2.29,z),(0,3.32,z),.14,ash)
        pole((1.37,2.29,z),(0,3.32,z),.14,ash)
        p = V((0,4.76,z))
        pole(p,p+V((0,0,.072*sign)),1.19,black,n=32)
        pole(p,p+V((0,0,.09*sign)),1.04,ice,n=32)
        for i in range(14):
            a = i*tau/14
            pole((0,4.76,z+.12*sign),(cos(a)*1.12,4.76+sin(a)*1.12,z+.12*sign),.056,iron)
        pole(p,p+V((0,0,.21*sign)),.26,brass,n=16)
        for zz in [-5.8,-1.94,1.94,5.8]:
            for face in [-1,1]:
                x = sign*(5+.26*face)
                box(x,2.9,zz,.05,2.65,1.34,black)
                for j in range(-2,3):
                    box(x+.041*face*sign,2.79,zz+j*.249,.042,2.32-abs(j)*.25,.192,
                        (228,127,59) if j%2==0 else (46,126,150))
            box(sign*5.25,2.5,zz-1.76,.46,5.01,.36,ash)
            box(sign*5.25,4.99,zz-1.76,.57,.17,.48,snow)
        for i in range(-7,8):
            for xx,zz in ((i*3,sign*22.38),(sign*22.38,i*3)):
                box(xx,1.54,zz,1,3.08,1,slate)
                box(xx,3.14,zz,1.14,.16,1.14,snow)
        for i in range(14):
            z = U(24,30)*sign
            pine(i*4.05-27 + U(-.91,.91),z,U(7,15))
            pine(z,i*4.05-27+U(-1,1),U(7,15))
        for zz in (-16,16):
            pine(18.9*sign,zz,10.45)
    # Belfry with an open lantern and flared bell.
    for x in sides:
        for z in sides:
            box(x*1.14,9.17,5+z*1.14,.3,3.39,.3,ash)
    for y in [8.52,10.89]:
        box(0,y,5,2.98,.3,2.98,slate)
        box(0,y+.19,5,3.06,.1,3.06,snow)
    pipe(0,9.02,5,9.42,.84,brass,.55,16)
    pipe(0,9.41,5,10.32,.55,brass,.36,16)
    pipe(0,10.32,5,10.94,.08,black)
    pipe(0,11.02,5,15.46,2.1,slate,.028,8)
    pipe(0,14.8,5,16.68,.068,brass)
    box(0,16.16,5,1.06,.108,.12,brass)
    for x,z,d in [(-16,-14,1),(16,10,-1)]:
        for i in range(3):
            box(x,3.44+i*.24,z,9.72-1.34*i,.25,8.7-i*1.3,slate)
            box(x,3.59+i*.24,z,9.75-1.34*i,.083,8.74-i*1.3,snow)
        for off in (-4,-1.62,1.62,4):
            pipe(x+off,0,z+4.14*d,3.35,.27,ash)
        label('REQUIEM',x,2.62,z+4.21*d,2.42,gold,d)
    for i,(x,y,z) in enumerate(rows['grave']):
        z-=1.07
        box(x,.74,z,.79,.11,.305,ash)
        box(x,.813,z,.8,.063,.323,snow)
        if i%3:
            box(x,1.084,z,.107,.628,.117,slate)
            box(x,1.175,z,.441,.104,.119,slate)
            box(x,1.239,z,.445,.038,.13,snow)
        else:
            pole((x,.74,z-.131),(x,.74,z+.131),.344,slate,n=14)
        box(x,.38,z+.129,.04,.32,.022,brass)
        box(x,.465,z+.13,.228,.045,.02,brass)
        for j in range(15):
            xx = choice(sides)*U(.54,.91)
            pipe(x+xx,.017,z+U(0,2.1),U(.089,.236),U(.056,.178),choice([oak,iron,snow]),.043,5)


def orpheum(rows):
    for sign in sides:
        for i in range(-4,5):
            x = i*2.88
            box(x,4.14,8.885*sign,.38,2.52,.23,oak)
            box(x,4.2,8.74*sign,.061,2.5,.1,gold)
            for dx in sides:
                pole((x,4.45,8.72*sign),(x+dx*.38,5.42,8.72*sign),.038,gold)
        for z in range(-8,9,2):
            box(12.86*sign,4.05,z,.25,2.96,.29,oak)
            box(12.72*sign,4.12,z,.071,2.96,.076,brass)
        for y in (3.08,3.21,5.38):
            box(sign*12.77,y,0,.24,.086,17.92,brass)
            box(0,y,8.72*sign,25.58,.086,.2,brass)
        for i in range(9):
            x = sign*(6.55+i*.21)
            z = -8.18+.1*sin(i*3.5)
            pipe(x,.55,z,4.83,.201,choice([wine,(139,25,36),(73,21,30)]))
            pipe(x,2.08,z,2.26,.205,brass)
        for i in range(8):
            x = sign*(2.25+i*.6)
            y = 4.2+.041*(i-4)**2
            box(x,y,-7.12,.61,1.31,.23,wine)
            box(x,y-.682,-7.12,.612,.07,.29,gold)
        for i in range(9):
            box(sign*(1+i*.943),.618,-4.094,.157,.129,.117,bulb)
        box(sign*1.14,.012,2.53,.042,.022,12.41,gold)
    box(0,.006,2.53,2.35,.012,12.4,wine)
    for z in (-6.22,-3,0,3,6.22):
        box(0,5.36,z,26,.42,.29,oak)
        box(0,5.14,z,26,.053,.18,brass)
    for x,y,z,w,h,d in rows.get('seat_red',[]):
        if y>0:
            continue
        for i in range(7):
            xx = x-w*.5+i*w/6
            box(xx,.59,z,.066,.26,.471,oak)
            box(xx,.736,z,.078,.04,.5,brass)
            box(xx,.726,z+.259,.041,.49,.17,oak)
    for x,y,z,direction,w in rows['barrier']:
        # Face into the room. Keep planks, vault height and entry clear.
        along = direction < 2
        sign = 1 if direction in (0,2) else -1
        def trim(u,v,k,a,b,c,color):
            if along:
                box(x+u,y+v,z+sign*k,a,b,c,color)
            else:
                box(x+sign*k,y+v,z+u,c,b,a,color)
        for side in sides:
            for j in range(3):
                trim(side*(w*.5+.047+j*.087),1.25,-.284,.088,2.5,.17,brass if j==1 else oak)
            trim(side*(w*.5+.125),.16,-.285,.36,.32,.27,oak)
        trim(0,2.29,-.28,w+.64,.38,.28,oak)
        trim(0,2.5,-.28,w+.83,.086,.35,brass)
        trim(0,2.076,-.26,w+.81,.045,.36,brass)
        for i in range(-4,5):
            trim(i*w*.117,2.29,-.437,.067,.067,.058,bulb)
        trim(0,.018,.89,w,.045,1.35,snow)
        # A cold service alley recedes behind each breakable opening.
        trim(0,1.72,3.12,w+3,4,.17,(61,81,98))
        trim(0,-.065,2.2,w+2,.13,1.81,snow)
        for u in (-1.78,-.93,.74,1.61):
            trim(u,1.71,2.96,.64,1.65,.12,black)
            for dx in (-.13,.13):
                for v in (1.29,1.97):
                    trim(u+dx,v,2.88,.21,.56,.05,choice([(62,104,121),(146,96,59),(27,42,63)]))
            trim(u,.87,2.86,.8,.091,.34,snow)
        for j in range(6):
            trim(U(-1.9,1.9),U(.3,2.8),U(1.6,2.7),.018,.024,.016,ice)
    # Backstage lightbox and pilasters, with matching lobby panels.
    for x,z,d,w,text in [(1,-15.86,1,6.9,'ORPHEUM'),(0,8.68,-1,6.2,'GRAND CIRCLE'),
                         (10.4,-9.6,-1,3.65,'STAGE'),(0,15.78,-1,3.75,'WARDROBE')]:
        y = 4.06 if z==8.68 else 2.44
        box(x,y,z,w,.96,.19,black)
        label(text,x,y,z+.114*d,w*.71,bulb,d)
        for side in sides:
            box(x,y+.502*side,z,w+.16,.073,.25,gold)
            box(x+w*.5*side,y,z,.082,.95,.25,brass)
            for j in range(3):
                box(x+(w*.5+.18)*side,y-.27+.26*j,z,.37,.056,.21,gold)
    for x in range(-6,13,3):
        box(x,2.98,-12.86,.18,.27,6.26,oak)
        for z in (-15.905,-9.614):
            if z<-14 and x==9:
                continue
            if z>-14 and x in (9,12):
                continue
            box(x,1.49,z,.222,2.98,.17,oak)
            box(x,.87,z,.234,.112,.21,brass)
    for x,z,w in ((-16.24,0,5.28),(-22,0,5.8),(0,12.78,15.9)):
        for s in sides:
            box(x,2.95,z+s*2.84,w,.21,.18,oak)
            box(x,2.81,z+s*2.84,w,.042,.18,gold)
        for i in range(-1,2):
            box(x+w*.38*i,3.07,z,.18,.27,6.4,oak)


def trenches(rows):
    for x,y,z,w,h,d in rows['trench_wall']:
        if h<2:
            continue
        steps=max(1,int(w/1.53))
        for side in sides:
            zz = z+side*d*.5
            if w > 2:
                for i in range(steps+1):
                    xx = x - w*.5 + i*(w/steps)
                    box(xx,y+h*.51,zz,.128,h*1.04,.148,oak)
                    for v in [.22,.81]:
                        box(xx,y+h*v,zz,.143,.11,.182,iron)
                for v in [.1,.89]:
                    box(x,y+h*v,zz,w,.14,.132,oak)
            elif d>2:
                for i in range(int(d/1.52)+1):
                    box(x+side*w*.5,y+h*.51,z-d/2+i*1.52,.13,h*1.02,.16,oak)
    # Signal lines running down the length of the trench.
    for side in sides:
        for x in [-12,0,12]:
            z=side*5.25
            pipe(x,0,z,3.68,.112,oak,.077)
            for y in (2.79,3.44):
                box(x,y,z,.104,.119,2.14,oak)
                for dz in (-.81,.81):
                    pipe(x,y,z+dz,y+.19,.058,ash)
                    if x<12:
                        cable((x,y+.19,z+dz),(x+12,y+.19,z+dz),U(.57,1.06))
        for x in [-16,16]:
            for i in range(6):
                box(x,-.48,i*1.75-4.45,2.8,.162,.148,oak)
        for j in range(-6,7):
            x = j*2.7
            pole((x,0,side*11.83),(x+.52,1.98,side*11.83),.105,oak,.071)
            for k in range(2):
                if j<6:
                    cable((x+.41,1.36+k*.45,side*11.82),
                            (x+3.11,1.36+k*.45,side*11.82),.14,.018,iron,5)
        for i in range(17):
            x,z = U(-27,27),U(14,26)*side
            if i%2:
                pine(x,z,U(5,13))
            else:
                h = U(3.43,9.12)
                lean = U(-1.65,1.65)
                pole((x,0,z),(x+lean,h,z),.31,iron,.043)
                for j in range(7):
                    f=U(.3,.84)
                    pole((x+lean*f,h*f,z),(x+lean*f+U(-1.65,1.65),h*f+1.39,z+U(-1.48,1.48)),.107,iron,.02)
        x = side*16
        box(x,1.67,16*side,6.42,4.11,5.4,slate)
        box(x,3.92,16*side,6.74,.34,5.68,snow)
        box(x+2,5.53,16*side,.704,4.15,.84,iron)
        for j in range(4):
            box(x-1.9+1.19*j,2.34,13.245*side,.607,.86,.14,bulb if j==2 else black)
    for z in sides:
        box(.08,1.26,.23*z,2.19,.57,.119,teal)
        label('POST  09',.08,1.26,.31*z,1.75,snow,z)
    for y in [1.73,2.05]:
        box(.08,y,.04,2.57,.14,.132,oak)
    for d in sides:
        cable((0,2.1,0),(d*12,2.89,5.25*d),.52)


def station(rows):
    for x in [1.18,2.82]:
        box(x,.035,0,.114,.064,54,slate)
        box(x,.071,0,.06,.014,54,ash)
    for x in [8.14,9.86]:
        box(x,-3.48,0,.152,.23,54,ash)
    for i in range(-35,36):
        box(2,.012,i*.763,2.47,.024,.165,oak)
        box(9,-3.563,i*.763,2.96,.131,.207,oak)
        box(5.57,-2.588,i*.763,.155,.019,.576,gold)
    # Steel supports, roof trusses, paired catenaries.
    for z in (-24,-16,-7,4,12,20,25):
        for side in sides:
            x=side*12.42
            box(x,3.536,z,.344,7.07,.514,iron)
            box(x,2.72,z,.46,.39,.61,brass)
            pole((x,3.67,z),(x*.71,6.31,z),.14,iron)
        for y in (6.28,7.19):
            box(0,y,z,25,.16,.235,iron)
        for j in range(24):
            a=6.31+.8*(j%2)
            pole((j-12,a,z),(j-11,13.42-a,z),.079,iron,n=4)
        box(0,7.31,z,25.3,.102,.299,snow)
        box(2,5.84,z,2.98,.105,.157,slate)
    for x in (1,3):
        zs=(-24,-16,-7,4,12,20,25)
        for a,b in zip(zs,zs[1:]):
            cable((x,5.86,a),(x,5.86,b),.475)
            cable((x,6.28,a),(x,6.28,b),.182)
    for x,y,z,r,*color in rows['lamp']:
        if y>3:
            pipe(x,3.43,z-2.1,6.27,.063,iron)
            box(x,6.31,z-2.1,.14,.12,4.2,iron)
    for s in sides:
        for i in range(7):
            z=-24+i*8
            h = U(6.7,13.12)
            box(s*17.24,h/2,z,7.23,h,7.81,choice([slate,oak,iron]))
            box(s*17.24,h+.12,z,7.56,.37,7.98,snow)
            for j in (-2.4,-.79,.79,2.4):
                for k in range(int((h-3.74)/2.03)):
                    box(s*13.58,k*2+4.72,z+j,.145,1.18,.92,bulb if U(0,1)>.78 else black)
                    box(s*13.48,k*2+4.79,z+j,.068,.068,1.013,iron)
        box(0,3.51,s*27.3,26,.4,1.32,snow)
        for x in (-7.92,7.92):
            box(x,3.48,s*26.75,1,7,1,slate)
            box(x,7.09,s*26.75,1.26,.29,1.32,snow)
            for y,col in ((5.09,bulb),(5.89,(255,53,24))):
                pole((x,y,26.3*s),(x,y,26.09*s),.236,col,n=14)
        box(0,4.98,26.77*s,15.12,2.17,.54,iron)
        label('NORTH JUNCTION',0,4.98,26.46*s,11.44,bulb,-s)
        for k in (.019,1.01):
            box(-6,2.05+k,6.5+s*3.98,4.91,.083,.162,gold)
        box(-6,2.585,6.5+s*3.98,4.93,.974,.14,teal)
        label('PLATFORM  2',-6,2.6,6.5+s*4.076,3.64,snow,s)
        for x in (-8.13,-3.87):
            box(x,1.133,6.5,.39,.14,7.43,snow)
        for z in (-18,-9,2,12,19):
            box(s*4.48,-1.05,z,.7,.32,.66,teal)
            box(s*4.48,-1.247,z,.72,.084,.68,gold)
            box(s*3.29,-.41,z,1.9,.127,.493,iron)
            box(s*3.29,-.498,z,1.71,.046,.265,ice)
    for i in range(6):
        box(-6,-.397-i*.41,3.96+i,3.94,.022,.059,gold)
    pole((-6,4.41,9.72),(-6,4.41,10.36),1.091,iron,n=40)
    pole((-6,4.41,10.36),(-6,4.41,10.4),.938,bulb,n=40)
    for j in range(12):
        a=j*pi/6
        pole((-6+.75*sin(a),4.41+.75*cos(a),10.42),(-6+.89*sin(a),4.41+.89*cos(a),10.42),.037,black)
    for x,y in [(-6.19,5.02),(-5.38,4.14)]:
        pole((-6,4.41,10.44),(x,y,10.44),.042,black)


def build(name, fn):
    global level
    level = name
    seed(1421)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    rows = {}
    for line in (ROOT / 'assets/maps' / (level+'.map')).read_text().splitlines():
        key,_,args = line.partition('=')
        key=key.strip()
        fields = args.split()
        if key=='box':
            key=fields.pop()
        elif key not in ('barrier','grave','lamp'):
            continue
        rows.setdefault(key,[]).append(list(map(float,fields)))
    fn(rows)
    for row in rows['lamp']:
        lamp(*row)
    flush()
    bpy.ops.export_scene.gltf(filepath=str(PROPS/(name+'.glb')), export_materials='NONE',
          export_vertex_color='ACTIVE', export_all_vertex_colors=True,
          export_format='GLB', export_yup=True, export_animations=False)


for name, fn in [('cemetery',yard),('theater',orpheum),('trenches',trenches),('frozen_railroad',station)]:
    build(name,fn)
