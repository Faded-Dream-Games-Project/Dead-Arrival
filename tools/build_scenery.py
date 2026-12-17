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
    if level == 'frozen_railroad':
        if z < -57: pipe(x,-3,z,y-.19,.06,iron)
        else:
            top=8 if z>9 else (4 if z>1 else (1.36 if -44<z<-18 else 2.5))
            pipe(x,y+.12,z,top,.032,iron)
        box(x,y+.19,z,1.48,.21,.56,iron)
        box(x,y,z,1.42,.19,.52,glass)
        return
    if level == 'theater' or (level == 'cemetery' and abs(z)<8 and abs(x)<5):
        ceiling = (5.6 if abs(z)<9 and abs(x)<13 else (4 if x<-13 and z<-6 else 3.2)) if level=='theater' else (5 if y>0 else -.35)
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
            pine(i*4.05-27 + U(-.91,.91),z if sign>0 else z-16,U(7,15))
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


def sign(text,x,y,z,w,ink=bulb,face=1):
    h=min(1.19,w*.17)
    box(x,y,z,w,h,.18,black)
    for s in sides:
        box(x,y+s*h*.49,z,w,.049,.21,brass)
        box(x+s*w*.49,y,z,.055,h,.23,ink)
    label(text,x,y,z+face*.12,w*.83,ink,face)


def clock(x,y,z,r):
    for radius,depth,c in [(1,.04,black),(.92,.12,brass),(.87,.15,(238,214,162))]:
        pole((x,y,z-.18),(x,y,z+depth),radius*r,c,n=40)
    for k in range(12):
        a=k*tau/12
        pole((x+.7*r*sin(a),y+.7*r*cos(a),z+.17),(x+.82*r*sin(a),y+.82*r*cos(a),z+.17),r*.022,iron)
    for dx,dy in [(.36,.34),(-.21,.69)]:
        pole((x,y,z+.2),(x+dx*r,y+dy*r,z+.2),.034*r,black)
    pole((x,y,z+.2),(x,y,z+.25),.068*r,wine,n=12)


def extensions(name):
    if name=='cemetery':
        for s in sides:
            for x in (6,10):
                box(s*x,1.67,-22.4,.74,3.34,.9,slate)
                box(s*x,3.36,-22.4,1,.21,1,snow)
            for i in range(9):
                a=i*pi/9
                pole((s*8+2*cos(a),3.12+1.12*sin(a),-22.4),
                     (s*8+2*cos(a+pi/9),3.12+1.12*sin(a+pi/9),-22.4),.23,ash,n=8)
            box(s*15,4.01,-34.5,13.4,.2,6.99,snow)
            sign('MEMORIA',s*15,3.1,-31.25,4.1)
            for z in range(-39,-21,3):
                pine(s*U(23,26),z,U(7,14))
            for x in range(1,23,4):
                pine(s*x,-40-U(0,4),U(8,16))
        box(0,5.21,-34.4,1.9,.26,1.9,brass)
        box(0,6.02,-34.4,.27,1.54,.27,ash)
        box(0,6.29,-34.4,1,.24,.25,ash)
        for k in range(19):
            x,z=U(-1.59,1.59),U(-33.42,-32.84)
            pipe(x,.4,z,.58,.051,oak)
            pipe(x,.58,z,.69,.038,bulb,.001)
    if name=='theater':
        sign('MIDNIGHT SALON',-23,2.77,-21.84,7.77)
        for x in [-27,-19]:
            for z in (-10,-18):
                for h in [.22,.42,3.25,3.42,3.78]:
                    box(x,h,z,.91,.095,.91,gold)
                for d in sides:
                    box(x+d*.29,1.9,z+.34,.049,3.16,.041,brass)
        box(-23,1.1,-13.9,7.44,.115,2.63,brass)
        box(-23,1.173,-13.9,7.35,.04,2.56,black)
        for k in range(18):
            x,z=U(-26,-20),U(-14.55,-13.25)
            pipe(x,1.19,z,1.42,.066,choice([teal,wine,oak]))
            pipe(x,1.42,z,1.54,.04,brass)
        for z in range(-21,-6,2):
            box(-23,3.91,z,18,.19,.3,oak)
            for x in [-31.88,-13.64]:
                box(x,1.99,z,.16,3.98,.25,oak)
                box(x,2.43,z,.33,.41,.191,bulb)
    if name=='trenches':
        sign('RELAY  07',25,-.56,2.28,3.74)
        sign('RELAY  07',25,-.56,-2.28,3.74,ice,-1)
        for x in [22,28]:
            for z in [-2,2]:
                pipe(x,-2.65,z,3,.105,oak)
                box(x,2.58,z,1.72,.16,.16,oak)
                for dx in [-.65,.65]:
                    pipe(x+dx,2.63,z,2.91,.068,teal)
            for dx in [-.65,.65]:
                cable((x+dx,2.95,-2),(x+dx,2.95,2),.42)
                cable((x+dx,2.95,2),(x+dx,1.44,11.86),.85)
        for z in [-10,10]:
            for x in (21,25,30):
                box(x,.09,z,4.1,.18,1.36,snow)
        for i in range(10): pine(U(35,42),i*3-14,U(8,16))


def railway(a,b,base,shade):
    x,z=a
    dx,dz=b[0]-x,b[1]-z
    length=(dx*dx+dz*dz)**.5
    rx,rz=-dz/length,dx/length
    pole((x-rx*1.25,base+.038,z-rz*1.25),(x+rx*1.25,base+.038,z+rz*1.25),.095,oak,n=5)
    for s in sides:
        xx,zz=rx*s*.83,rz*s*.83
        pole((x+xx,base+.153,z+zz),(b[0]+xx,base+.153,b[1]+zz),.083,shade,n=6)


def station(rows):
    mint=(70,170,165)
    brick=(160,55,34)
    # Travertine hall, raised copper cornices, coffered ribs and a suspended clock.
    for s in sides:
        for h,hh,c in [(.25,.5,iron),(.62,.096,brass),(2.93,.33,teal),(3.16,.046,gold),(6.5,.57,black)]:
            box(s*27.93,h,31,.18,hh,44,c)
            box(s*16.5,h,9.12,23,hh,.24,c)
        for z in [15,25,37,47]:
            for x in (9,20):
                xx=s*x
                for h,w,d,c in [(.41,1.48,.81,teal),(.84,1.57,.087,brass),(1.,1.26,.19,iron),
                                (2.68,1.24,.23,teal),(2.87,1.23,.044,gold),(5.9,1.4,.29,brass),
                                (6.14,1.7,.26,teal),(6.58,2.15,.62,iron)]:
                    box(xx,h,z,w,d,w,c)
                for side in sides:
                    for side2 in sides:
                        box(xx+side*.54,3.43,z+side2*.53,.083,5,.084,brass)
                    box(xx,2.09,z+side*.564,.38,.72,.081,black)
                    box(xx,2.09,z+side*.62,.18,.61,.077,bulb)
                for off in (-1,1):
                    pole((xx,5.72,z),(xx+4*off,7.74,z),.18,teal)
            box(0,7.49,z,56,.57,.65,iron)
            box(0,7.18,z,56,.054,.73,brass)
        for x in [9,20,26]:
            box(x*s,7.49,31,.36,1.04,44,teal)
        for z in (21,40):
            # Service counters, grilles and lit signs on the inner face.
            x=22.79*s
            box(x,1.58,z,.18,1.19,5.44,black)
            for j in range(4):
                zz=z-1.98+1.32*j
                box(x-s*.11,1.58,zz,.07,1.02,1.22,teal)
                box(x-s*.19,2,zz,.08,.08,1.2,bulb)
            box(x-s*.17,1.01,z,.56,.14,5.85,brass)
            sign('TICKETS',s*24.75,2.22,z+3.06,3.45)
            for dx in [-2,0,2]:
                box(s*14+dx,1.05,z,.088,.16,1.44,brass)
        for x in [3.6,6]:
            box(x*s,1.12,29,.97,.15,3.41,iron)
            box(x*s,1.22,30.39,.59,.08,.28,mint)
            box(x*s,1.22,27.61,.59,.08,.28,bulb)
        for x in (2,7.53,12,23):
            box(s*x,.011,31,.055,.018,43,brass)
        for z in [14,23,35,43,51]:
            box(s*14,.011,z,27.9,.018,.048,brass)
        for x in [2.4,4.7]:
            pole((s*x,7.96,24),(s*x,4.84,24),.036,brass)
        for z in [15,24,34,44,50]:
            for x in [5,14.4,22]:
                box(x*s,7.33,z,.48,.16,5.7,black)
                box(x*s,7.21,z,.28,.1,5.57,bulb if x==5 else ice)
    sign('CENTRAL   /   SUBWAY',0,4.39,24,10.48)
    sign('NORTH JUNCTION',0,4.42,9.21,10.2,ice)
    clock(0,6.34,24,1.25)
    sign('TICKET EXCHANGE',0,4.44,52.8,12,bulb,-1)
    for x in [-19,-10,10,19]:
        box(x,3.31,52.91,7,4.44,.21,iron)
        for j in range(8):
            box(x-3+j*.86,3.5,52.71,.69,3.16,.21,choice([teal,slate,(126,103,71)]))
    for j in range(8):
        box(0,-3+(j+1)*.375+.014,1.1+j,9.99,.023,.16,gold)
    for x in [-4.78,4.78]:
        pole((x,-1.7,1),(x,1.26,9),.064,brass)
        for j in range(8):pipe(x,-3+(j+1)*.375,1.5+j,-1.51+j*.375,.027,iron)
    # Rolling branch split. Rail centrelines match the spline in transit.c.
    for s in sides:
        def point(u):
            f=max(0,min(1,(u-.21)/.58))
            return (s*19*f*f*(3-2*f),-11-40*u)
        for i in range(-7,60):
            if s==1 and i<11:continue
            railway(point(i/53),point((i+1)/53),-3,ash)
        for k in range(7):
            x,z=point(.235+k*.086)
            box(x,1.92,z,7,.35,.29,iron)
            box(x,1.71,z,2,.07,.29,bulb if s<0 else ice)
        for z in [-5,-16,-23,-29,-35,-42,-49,-56]:
            x=s*28
            box(x,1.12,z,7.96,.28,.37,iron)
            box(x,.96,z,3.34,.061,.32,ice if s>0 else bulb)
            for off in (-3.81,3.81):
                box(x+off,-1,z,.23,4.03,.39,iron)
        for x in (9,18,23):
            xx=s*x
            box(xx,-1,-12,1,1,1,teal)
            box(xx,-2.73,-12,1.23,.56,1.23,iron)
        sign('A  /  FOUNDRY' if s<0 else 'B  /  RIME BASIN',s*13, .33,-17.6,7.2,bulb if s<0 else ice)
        sign('FOUNDRY' if s<0 else 'RIME BASIN',s*28,.26,-18.46,6.1,bulb if s<0 else ice)
        sign('CENTRAL',s*28,.16,-43.75,5,ice,-1)
        sign('FOUNDRY' if s<0 else 'RIME BASIN',s*10,.46,-44.45,8.35,bulb if s<0 else ice,-1)
        for z in [-17.62,-44.49]:
            for x in [9,14]:
                box(s*x,-1.61,z,5,.32,.11,brick if s<0 else teal)
        for x in (5,13,25,34):
            box(s*x,-.5,-55,1.08,.72,1.08,brick if s<0 else teal)
            box(s*x,-2.72,-55,1.2,.56,1.2,iron)
            box(s*x,1.84,-55,1.3,1.34,1.3,iron)
        for z in [-53,-46,-15,-7]:
            for x in [5,16,24]:
                box(x*s,2.31,z,.44,.28,4,iron)
                box(x*s,2.09,z,.27,.11,3.8,ice if s>0 else bulb)
    # Platform fences, line colours, boarding strips and buffer stops.
    for x,z,d,c in [(0,-11,1,bulb),(-19,-51,-1,bulb),(19,-51,-1,ice)]:
        for side in sides:
            xx=x+2.06*side
            box(xx+side*.31,-2.981,z,.38,.024,12,c)
            for i in range(25):
                box(xx+side*.29,-2.963,z-6+i*.5,.34,.018,.106,iron)
            for k in [-1,1]:
                for i in range(5):pipe(xx,-3,z+k*(1+i*1.21),-1.97,.048,iron)
                for h in [-2.64,-2.34,-1.97]:
                    box(xx,h,z+k*3.43,.082,.083,4.91,brass if h>-2 else iron)
        box(x,-2.43,z+d*5.92,4.25,1.11,.22,iron)
        for i in range(12):box(x-1.87+i*.34,-2.25,z+d*6.05,.17,.48,.07,gold)
        sign('01    CENTRAL' if x==0 else ('02    FOUNDRY' if x<0 else '03    RIME BASIN'),
             x,.93,z+d*6.19,5.64,c,d)
        for i in [-2,2]:
            pipe(x+i,1.32,z+d*6.19,2.5,.048,iron)
    # Freight promenade: steel gantries, snow and lit depot windows.
    for i in range(94):
        x=-37.6+.8*i
        railway((x,-71.55),(x+.8,-71.55),-3.6,ash)
    for x in range(-36,37,9):
        box(x,-1,-74.03,8.93,2.7,.21,iron)
        for k in range(-4,5):
            box(x+k*.93,-.62,-73.87,.81,1.34,.097,choice([teal,slate,black,(158,93,37)]))
        pine(x,-78,U(9,17),-3)
        pipe(x,-3,-68,3.47,.108,slate)
        if x<36:cable((x,3.28,-68),(x+9,3.28,-68),1.1,.033)
        box(x,3.56,-68,1.47,.12,.51,snow)
        box(x,3.38,-68,1.19,.18,.32,bulb)
    for i in range(4):
        x=-34+i*6
        pipe(x,-2.85,-77,9+i*2,.87,brick)
        for h in range(2,8+i*2,2):pipe(x,h,-77,h+.34,.89,ash)
    for i in range(14):pine(U(39,46),-54-i*1.69,U(6,14),-3)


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
    extensions(name)
    for row in rows['lamp']:
        lamp(*row)
    flush()
    bpy.ops.export_scene.gltf(filepath=str(PROPS/(name+'.glb')), export_materials='NONE',
          export_vertex_color='ACTIVE', export_all_vertex_colors=True,
          export_format='GLB', export_yup=True, export_animations=False)


if __name__ == '__main__':
    for name, fn in [('cemetery',yard),('theater',orpheum),('trenches',trenches),('frozen_railroad',station)]:
        build(name,fn)
