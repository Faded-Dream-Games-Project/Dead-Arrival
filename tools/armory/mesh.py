"""Parametric game art. Coordinates are lateral, height and forward in artist units.
Emit named, independently animated GLB meshes in the same space as the gloves.
Run from the repo root, e.g. python3 tools/armory/guns.py m1911
"""
import json
import struct
from math import sin, cos, tau, sqrt, pi
from pathlib import Path

OUT = Path("assets/models/crew")
# cold steel, phosphate, edges, oxidized cavities, oiled furniture, highlights
iron, blue, steel, bright, black = 0x394550, 0x233141, 0x62717e, 0xa2adb0, 0x10171c
walnut, cherry, oak, leather, brass = 0x73402b, 0x974930, 0xad6939, 0x43281f, 0xd3994b
mint, amber, bone, red = 0x70ffdb, 0xff9f37, 0xede0b7, 0xb22724
sides = (-1, 1)
groups = {}
def part(name):
    global current
    current=groups.setdefault(name, [])

def add(a,b): return tuple(x+y for x,y in zip(a,b))
def sub(a,b): return tuple(x-y for x,y in zip(a,b))
def mul(a,f): return tuple(x*f for x in a)
def dot(a,b): return sum(x*y for x,y in zip(a,b))
def cross(a,b):
    x,y,z=a; u,v,w=b
    return (y*w-z*v,z*u-x*w,x*v-y*u)
def unit(v): return mul(v,1/max(1e-10,sqrt(dot(v,v))))
def mix(a,b,f): return add(a,mul(sub(b,a),f))
def mean(v): return tuple(sum(axis)/len(v) for axis in zip(*v))
def shade(c,f):
    return sum(int(min(255,((c>>k)&255)*f))<<k for k in (0,8,16))
def face(points,c,center):
    # Winding flips on conversion from positive forward to GL -Z.
    p,q,r=points[:3]
    n=unit(cross(sub(q,p),sub(r,p)))
    if dot(n,sub(p,center))<0:
        n=mul(n,-1)
    else:
        points=points[::-1]
    if dot(n,n)>.99:
        current.append((points,n,c))

def loft(loops,c,caps=True):
    for a,b in zip(loops,loops[1:]):
        center=mean(a+b)
        for i in range(len(a)):
            face([a[i-1],a[i],b[i],b[i-1]],c,center)
    if caps:
        for i,j in [(0,1),(-1,-2)]: face(loops[i],c,mean(loops[j]))

def beam(stations,c,x=0):
    """Octagonal sections (forward, height, full width, full depth, chamfer)."""
    rings=[]
    for f,y,w,h,r in stations:
        a,b=w/2,h/2
        r=min(r,a*.92,b*.92)
        rings.append([(x+u,y+v,f) for u,v in
            [(-a+r,b),(a-r,b),(a,b-r),(a,-b+r),(a-r,-b),(-a+r,-b),(-a,-b+r),(-a,b-r)]])
    loft(rings,c)

def box(x,y,f,w,h,d,c,r=1):
    r=min(r,d*.24,h*.32,w*.32)
    beam([(f+t,y,w-k,h-k,r) for t,k in
          [(-d/2,r),(-d/2+r,0),(d/2-r,0),(d/2,r)]],c,x)

def panel(x,w,path,c,b=.8):
    """Extrude a side outline with a narrow polished shoulder."""
    mid=mean(path)
    a=min(b,w*.29)
    rings=[]
    for X,inset in [(-w/2,a),(-w/2+a,0),(w/2-a,0),(w/2,a)]:
        rings.append([(x+X,y,f) for f,y in [add(p,mul(unit(sub(mid,p)),inset)) for p in path]])
    loft(rings,c,False)
    # Ear clipping keeps the silhouette intact along concave wrist cutouts.
    def turn(a,b,p): return (b[0]-a[0])*(p[1]-a[1])-(p[0]-a[0])*(b[1]-a[1])
    order=list(range(len(path)))
    if sum(turn((0,0),path[i-1],path[i]) for i in order)<0: order.reverse()
    while len(order)>2:
        for j,k in enumerate(order):
            take=[order[j-1],k,order[(j+1)%len(order)]]
            p,q,r=[path[i] for i in take]
            if turn(p,q,r)<=1e-6: continue
            if any(min(turn(p,q,u),turn(q,r,u),turn(r,p,u))>=0
                   for i,u in enumerate(path) if i in order and i not in take): continue
            for side in [0,-1]:
                face([rings[side][i] for i in take],c,(x,0,0))
            order.pop(j)
            break
        else: raise ValueError(path)

def rod(a,b,r,c,end=None,n=16):
    v=unit(sub(b,a))
    u=unit(cross(v,(0,1,0) if abs(v[1])<.9 else (1,0,0)))
    w=cross(v,u)
    rings=[]
    for p,radius in [(a,r),(b,r if end is None else end)]:
        rings.append([add(p,add(mul(u,radius*cos(tau*i/n)),mul(w,radius*sin(tau*i/n)))) for i in range(n)])
    loft(rings,c)
def barrel(f,g,r,c=iron,y=0,x=0,end=None):
    rod((x,y,f),(x,y,g),r,c,end,28)
def bore(f,g,r,c=iron,x=0,y=0,end=None):
    k=end or r
    barrel(f,g,r,c,y,x,k)
    barrel(g-4,g+.4,k+.55,steel,y,x)
    barrel(g+.4,g+.65,k*.72,black,y,x)
def line(x,path,r,c):
    for (f,y),(g,h) in zip(path,path[1:]): rod((x,y,f),(x,h,g),r,c,n=8)
def pin(f,y,w,r=3,c=steel):
    for s in sides:
        rod((s*(w-1),y,f),(s*(w+1),y,f),r,c,n=16)
        rod((s*(w+1),y+r*.4,f-r*.61),(s*(w+1),y-r*.4,f+r*.61),r*.13,black,n=6)
def band(f,y,w,h,c=blue,d=9):
    box(0,y,f,w,h,d,c,2)
    pin(f,y-h*.23,w/2,1.9)
def ribs(x,f,y,num,gap,h,c=steel,slant=0,r=.75):
    for s in sides:
        for i in range(num):
            line(s*x,[(f+i*gap,y-h/2),(f+i*gap+slant,y+h/2)],r,c)
def ring(f,y,r,thick,c,x=0,n=28):
    for i in range(n):
        def at(j): return (x+cos(tau*j/n)*r,y+sin(tau*j/n)*r,f)
        rod(at(i-.1),at(i+1.1),thick,c,n=8)
def grip(t,b,h,w,c,trim,top=-20,check=True):
    panel(0,w,[(t-21,top),(t+20,top),(t+14,top-29),(b+19,h+4),(b-16,h),(b-21,h+8),(t-14,top-30)],c,3)
    for s in sides:
        x=s*w/2
        panel(x,4,[(t-11,top-13),(t+12,top-11),(b+13,h+8),(b-14,h+7)],trim,1)
    for a in [.25,.82]:
        pin(t+(b-t)*a,top+(h-top)*a,w/2+2,3.2,brass if check else steel)
    for i in range(13):
        a=.33+i*.033
        f=t+(b-t)*a
        y=top+(h-top)*a
        for s in sides:
            for dy in ([-3,3] if check else [1]):
                line(s*(w/2+2),[(f-10,y-dy),(f+10,y+dy)],.44,shade(trim,.54))
def guard(t=30,y=-24,width=38,c=blue):
    line(0,[(t-15,y),(t-13,y-25),(t-7,y-29),(t+width-21,y-28),(t+width-14,y-20),(t+width-13,y)],2.9,c)
    part('trigger')
    panel(0,7,[(t-6,y+3),(t+4,y+2),(t-1,y-9),(t+1,y-15),(t+6,y-19),(t+1,y-19),(t-7,y-12)],steel)
    part('frame')
def magazine(points,width,c=iron,grooves=2):
    """Follow a curved feed using paired edges, with pressed flutes."""
    part('feed')
    a=points[0]; b=points[-1]
    panel(0,width,[(f-d,y) for f,y,d in points]+[(f+d,y) for f,y,d in reversed(points)],c,2)
    for s in sides:
        for i in range(grooves):
            u=(i-(grooves-1)*.5)*.49
            path=[(f+d*u,y) for f,y,d in points]
            path[0]=mix(path[0],path[1],.21)
            path[-1]=mix(path[-1],path[-2],.18)
            line(s*width*.5,path,1.45,shade(c,.52))
            line(s*width*.5,[(z+1,h) for z,h in path],.72,shade(c,1.35))
    f,y,d=b
    box(0,y-1,f,width+3,6,d*2+3,blue)
    part('frame')
def stock(points,c=walnut):
    # Follow the cheek rest and wrist with tangent-continuous sections.
    # A rounded rectangular cross-section leaves flatter faces for hardware.
    def ring_at(point):
        f,y,w,h,r=point
        def step(u):
            return (1 if u>=0 else -1)*abs(u)**.55
        return [(w*.5*step(cos(tau*i/28)),y+h*.5*step(sin(tau*i/28)),f) for i in range(28)]
    rings=[ring_at(points[0])]
    for i,(a,b) in enumerate(zip(points,points[1:])):
        p=points[max(i-1,0)]
        q=points[min(i+2,len(points)-1)]
        for j in range(1,7):
            t=j/6
            def cubic(l,x,y,r):
                return x+(y-x)*t*t*(3-2*t)+.39*t*(1-t)*((y-l)*(1-t)-(r-x)*t)
            rings.append(ring_at([a[0]+t*(b[0]-a[0])]+[cubic(*v) for v in zip(p[1:],a[1:],b[1:],q[1:])]))
    loft(rings,c)
    f,y,w,h,r=points[0]
    loft([ring_at((f-7,y,w-.8,h-1,r)),ring_at((f-3,y,w+1,h+1,r)),ring_at((f+3,y,w,h,r))],blue)
    for dy in [-.28,.28]:
        barrel(f-8,f-6,2.7,steel,y+h*dy)
    pin(f+26,y-3,w/2,3)

def sight(back,front,top,base,foot,style='blade',color=amber,rear_part=None):
    mount=next(key for key,faces in groups.items() if current is faces)
    if rear_part: part(rear_part)
    # Both the front aiming edge and centre of the rear notch lie at (0,top).
    peep=style in ('peep','hood','optic')
    box(0,(base+top-6)/2,back,26,top-6-base,21,blue,1.8)
    if peep:
        ring(back,top,9 if style!='optic' else 16,2.4,iron)
        box(0,top-10,back,25,6,14,steel)
    else:
        for s in sides:
            box(s*9,top-2,back,8,11,12,iron)
            barrel(back-6,back-6.8,1.55,bone,top-1,s*8)
        box(0,top-7,back,26,4,13,iron)
    part(mount)
    box(0,(top+foot-7)/2,front,13,top-7-foot,16,blue)
    box(0,top-5,front,4.6,10,6,iron,.45)
    box(0,top-1.6,front-3.1,3.4,3.2,1,color,.2)
    if style=='hood': ring(front,top,13,1.6,steel)
    if style in ('peep','hood'):
        for x in sides:
            panel(x*12,3,[(back-8,top-12),(back-8,top+3),(back-4,top+8),
                         (back+5,top+8),(back+11,top-12)],blue)
        pin(back,top-9,14,2.4)
    if rear_part: part(rear_part)
    if style=='blade':
        for s in sides:
            for i in range(3): line(s*11,[(back-6,top-5+i*2),(back+4,top-5+i*2)],.45,black)
    if style=='peep':
        box(0,top-12,front,25,5,14,iron)
        for s in sides: box(s*10,top-2,front,2.8,22,12,iron)
    if style=='optic':
        for s in sides: box(s*8,top-1,front,13,1.7,2,color)
    for i in range(4): box(0,top-9,back+10+i*2,15,2,1,steel)
    part(mount)
def marking(x,y,f,digits,size=4,c=steel):
    """Stamped inventory digits on a flat side surface."""
    segments=[(0,1),(1,3),(3,5),(5,4),(4,2),(2,0),(2,3)]
    def at(i,offset):
        return (f-size*(offset*.78+(i%2)*.49),y+size*(.5-(i//2)*.5))
    for j,d in enumerate(digits):
        bits=(63,6,91,79,102,109,125,7,127,111)[int(d)]
        for k,(a,b) in enumerate(segments):
            if bits&(1<<k): line(x,[at(a,j),at(b,j)],.072*size,c)

def pegs(f,y,x,r=4):
    # Recessed washer, domed retaining pin, and a narrow keyed slot.
    for sign in sides:
        rod((x*sign,y,f),((x+1)*sign,y,f),r*1.35,black)
        rod(((x+1)*sign,y,f),((x+2)*sign,y,f),r,iron,r*.85)
        line((x+2)*sign,[(f-r*.54,y-r*.31),(f+r*.54,y+r*.31)],.13*r,steel)

def start():
    groups.clear()
    for name in ['frame','feed','action','trigger','barrel']: part(name)
    part('frame')

def material(c):
    if c in (0x372b25,0x42362f,0x19191b,0x2a2926,0x615044): return 6
    if c in (0x4c4940,0x5b594d,0x3e403a): return 7
    if c in (walnut,cherry,oak,leather,shade(walnut,.78),shade(walnut,1.18)): return 2
    if c in (brass,): return 3
    if (c&255)==255 or c in (mint,amber,0x81ffba,0x81ffbe,0xff653b,0xff673a,0xff6937): return 4
    if c in (bone,0xb6b8ad,red): return 5
    return 1

def smooth(faces):
    # Share shading around turned surfaces, preserve shoulders and hard cuts.
    around={}
    for points,n,c in faces:
        for p in points: around.setdefault((p,c),set()).add(n)
    return {(p,c,n):unit(tuple(map(sum,zip(*(q for q in ns if dot(n,q)>.88)))))
            for (p,c),ns in around.items() for n in ns}

def occlusion():
    # Keep moving groups independent so a removed magazine cannot leave
    # a painted shadow in empty space. A short ray reach captures seams.
    try:
        from mathutils import Vector
        from mathutils.bvhtree import BVHTree
    except ImportError:
        return lambda p,n:1
    verts=[]; polygons=[]
    for group in groups.values():
        for pts,n,c in group:
            k=len(verts)
            verts.extend(pts)
            polygons.extend((k,k+j-1,k+j) for j in range(2,len(pts)))
    tree=BVHTree.FromPolygons(verts,polygons,all_triangles=True)
    count=20
    samples=[Vector((sqrt((j+.5)/count)*cos(j*2.39996),
                     sqrt((j+.5)/count)*sin(j*2.39996),
                     sqrt(1-(j+.5)/count))) for j in range(count)]
    cache={}
    def bake(p,n):
        key=(p,n)
        if key in cache: return cache[key]
        normal=Vector(n)
        origin=Vector(p)+normal*.24
        rot=Vector((0,0,1)).rotation_difference(normal)
        weight=0
        for direction in samples:
            dist=tree.ray_cast(origin,rot@direction,24)[3]
            if dist is not None: weight+=(1-dist/24)**2
        value=max(.35,1-weight/count*.81)
        cache[key]=value
        return value
    return bake

def glb(key):
    """Open in Blender or load directly. Order is the runtime joint contract."""
    blob=bytearray()
    data=dict(asset=dict(version='2.0',generator='Dead Arrival / armory'),scene=0,
              scenes=[dict(nodes=[])],nodes=[],meshes=[],accessors=[],bufferViews=[])
    def stream(items,form,code,kind):
        attr=dict(bufferView=len(data['bufferViews']),componentType=code,count=len(items),type=kind)
        if code==5121: attr['normalized']=True
        if code==5126:
            attr.update(min=list(map(min,zip(*items))),max=list(map(max,zip(*items))))
        pack=struct.Struct('<'+form).pack
        chunk=b''.join(pack(*item) for item in items)
        data['bufferViews'].append(dict(buffer=0,byteOffset=len(blob),byteLength=len(chunk)))
        blob.extend(chunk)
        blob.extend(b'\0'*(-len(blob)%4))
        data['accessors'].append(attr)
        return len(data['accessors'])-1
    bake=occlusion()
    for name,faces in groups.items():
        assert faces,name
        verts=[]; norms=[]; colors=[]; ids=[]; finish=[]
        normals=smooth(faces)
        for points,n,c in faces:
            first=len(verts)
            for x,y,f in points:
                verts.append((x*.001,y*.001,-f*.001))
                p=(x,y,f)
                nx,ny,nz=normals[p,c,n]
                norms.append((nx,ny,-nz))
                finish.append((bake(p,n),material(c)*.1))
                colors.append((c>>16,(c>>8)&255,c&255,254))
            for j in range(2,len(points)): ids.extend([(first,),(first+j-1,),(first+j,)])
        i=len(data['nodes'])
        data['nodes'].append(dict(mesh=i,name=name))
        data['scenes'][0]['nodes'].append(i)
        attrs=dict(POSITION=stream(verts,'3f',5126,'VEC3'),NORMAL=stream(norms,'3f',5126,'VEC3'),
                   TEXCOORD_0=stream(finish,'2f',5126,'VEC2'),COLOR_0=stream(colors,'4B',5121,'VEC4'))
        data['meshes'].append(dict(name=name,primitives=[dict(attributes=attrs,indices=stream(ids,'H',5123,'SCALAR'))]))
    data['buffers']=[dict(byteLength=len(blob))]
    desc=json.dumps(data,separators=(',',':')).encode()
    desc+=b' '*(-len(desc)%4)
    glb=struct.pack('<4s4I',b'glTF',2,28+len(desc)+len(blob),len(desc),0x4e4f534a)+desc+struct.pack('<I4s',len(blob),b'BIN\0')+blob
    (OUT/(key+'.glb')).write_bytes(glb)
def export(key,kind,top,support,travel,feed=(0,-110,0),pivot=(0,0,0),scale=1):
    glb(key)
    path=OUT/'rigs.cfg'
    rows=path.read_text().splitlines() if path.exists() else ['# ID action sight scale support(x,y,forward) travel feedGrip(x,y,forward) pivot(x,y,forward)']
    row=' '.join(map(str,[key,kind,top,scale,*support,travel,*feed,*pivot]))
    idx=next((i for i,line in enumerate(rows) if line.startswith(key+' ')),len(rows))
    rows[idx:idx+1]=[row]
    path.write_text('\n'.join(rows)+'\n')

def jacket(f,g,r,rows,columns,c,y=0,stagger=False):
    """Perforated sleeve. Join a grid on the cylinder to the bore of each port."""
    step=(g-f)/rows
    half=pi/columns
    radius=min(r*half,step*.5)*.76
    for j in range(columns):
        angle=j*half*2
        shift=step*.5*(j%2) if stagger else 0
        for i in range(rows):
            mid=f+shift+(i+.5)*step
            def polar(a,z,k):
                return (k*cos(angle+a),y+k*sin(angle+a),mid+z)
            def port(a,k):
                return polar(cos(a)*radius/r,sin(a)*radius,k)
            def border(a):
                m=max(abs(cos(a)),abs(sin(a)))
                return polar(cos(a)*half/m,sin(a)*step*.5/m,r)
            for k in range(12):
                a=tau*k/12; b=tau*(k+1)/12
                center=(0,y,mid)
                face([port(a,r),port(b,r),border(b),border(a)],c,center)
                face([port(a,r),port(b,r),port(b,r-3),port(a,r-3)],shade(c,.52),border(a))
