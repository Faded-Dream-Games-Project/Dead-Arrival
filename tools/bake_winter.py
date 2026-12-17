"""Generate all Snow Drop materials inside Blender with seamless height fields.
Run from the root with blender -b --factory-startup --python-exit-code 1 -P tools/bake_winter.py
"""
from pathlib import Path
import sys
import bpy
ROOT = Path(__file__).resolve().parents[1]
sys.path.append(str(ROOT / 'deps/blender-python'))
import numpy as np


SIZE = 512
Y,X = np.mgrid[0:SIZE,0:SIZE].astype('f') / SIZE
TAU = np.pi * 2
rng = np.random.default_rng(907)
directory = ROOT / 'assets/textures'
written = set()


def fade(v):
    x = np.clip(v, 0, 1)
    return x*x*(3-2*x)


def noise(w, h=None):
    """Bicubic, periodic value noise, in the UV space of a single tile."""
    h = h or w
    v = rng.uniform(-1,1,(h,w)).astype('f')
    u = X*w
    t = Y*h
    x,y = u.astype('i'),t.astype('i')
    a,b = fade(u-x),fade(t-y)
    return (((1-a)*v[y,x]+a*v[y,(x+1)%w])*(1-b) +
            ((1-a)*v[(y+1)%h,x]+a*v[(y+1)%h,(x+1)%w])*b).astype('f')


def col(hexcode):
    return np.array(list(bytes.fromhex(hexcode)),dtype='f')


def tint(color, light):
    return col(color)*np.asarray(light)[...,None]


def mix(a, b, weight):
    if isinstance(b,str):
        b=col(b)
    return a+(b-a)*np.clip(weight,0,1)[...,None]


def relief(z):
    x,y = np.roll(z,1,1)-np.roll(z,-1,1),np.roll(z,1,0)-np.roll(z,-1,0)
    return np.clip(.99+.58*x+.83*y-.17*(abs(x)+abs(y)),.45,1.45)


def write(name, rgb, depth=None, alpha=None):
    """Write from Blender's linear pixel buffer. No monitor transform in albedo."""
    if depth is not None:
        rgb=rgb*relief(depth)[...,None]
    rgba=np.ones((SIZE,SIZE,4),'f')
    v=np.clip(rgb/255,0,1)
    rgba[:,:,:3]=np.where(v<=.04045,v/12.92,((v+.055)/1.055)**2.4)
    if alpha is not None:
        rgba[:,:,3]=alpha
    img=bpy.data.images.new(name,SIZE,SIZE,alpha=alpha is not None,float_buffer=True)
    img.pixels.foreach_set(np.ascontiguousarray(rgba[::-1]).ravel())
    img.file_format='PNG'
    img.filepath_raw=str(directory/(name+'.png'))
    scene=bpy.context.scene
    scene.view_settings.view_transform='Standard'
    fmt=scene.render.image_settings
    fmt.file_format='PNG'
    fmt.color_mode='RGB' if alpha is None else 'RGBA'
    fmt.color_depth='8'
    img.save_render(img.filepath_raw,scene=scene)
    bpy.data.images.remove(img)
    written.add(name)
    print('Baked',name,flush=True)


def field():
    broad=noise(4)*.64+noise(9)*.35+noise(19)*.28
    mid=noise(36)*.55+noise(73)*.35+noise(136)*.32
    grain=noise(251)*.56+rng.normal(0,.42,X.shape).astype('f')
    return broad,mid,grain


def seams(x,y,nx,ny,stagger):
    v=y*ny
    u=x*nx+np.floor(v)*stagger
    cell=rng.uniform(-1,1,(ny,nx)).astype('f')
    tile=cell[np.floor(v).astype('i')%ny,np.floor(u).astype('i')%nx]
    dist=np.minimum((.5-abs(u%1-.5))/nx,(.5-abs(v%1-.5))/ny)*SIZE
    return tile,dist


def masonry(name,color,nx,ny,offset,width,rough):
    a,b,c=field()
    edge=rough*(.0058*a+.0033*b+.0016*c)
    val,d=seams(X+edge,Y+edge*.88,nx,ny,offset)
    z=fade((d-width)/3.8)
    base=tint(color,.98+.21*val+.25*a+.19*b+.09*c)
    base=mix(base,'c5b9a2',fade((a+b*.44+c*.13-.38)*2.6)*.43)
    base=mix(base,'302b27',fade((-a-b*.5-.38)*3)*.51)
    base=mix(tint('4b4842',.83+.39*b+.34*c),base,fade((d-width+1.35)/2.54))
    write(name,base,z*.92+.33*b+.086*c+.09*val)


for spec in [
 ('wall_brick','a35b44',5,12,.5,1.85,1.14),
 ('wall_stone','8c8a83',4,7,.5,2.1,1.9),
 ('roof_stone','535f68',8,12,.5,1.25,.84),
 ('floor_stone','888784',4,4,0,1.55,1.05),
 ('floor_concrete','85827a',2,2,0,.94,.77),
 ('tile_subway','adb6b1',9,9,0,1.07,.2),
 ('sandbag','897857',4,9,.5,1.7,1.68),
 ('headstone','9e9a8b',1,1,0,1.25,1.45)]:
    masonry(*spec)


def wood(name,color,planks,split=2,turned=False):
    a,b,c=field()
    s,e=seams(X,Y,split,planks,.5 if split>1 else 0)
    burr=noise(9,86)
    wave=Y+.028*noise(4,8)+.004*noise(13,25)+.002*burr
    growth=np.sin(TAU*(wave*96+.34*noise(5,57)))
    fibres=noise(6,185)
    streak=noise(6,42)
    knots=fade((-streak-.47)*4)*fade((burr-.1)*3)
    h=fade((e-1.42)/3)
    wood=tint(color,1+.2*a+.11*b+.19*s+.064*c+.132*growth+.17*fibres+.18*streak)
    wood=mix(wood,'312522',knots*.71)
    wood=mix(wood,'201a18',1-fade((e-.56)/2.1))
    paint=fade((a+.5*b+.19*c-.32)*3)
    wood=mix(wood,tint('baad8d',.94+.28*b),paint*.34)
    if name in ['crate_wood','trench_wall','duckboard','barrier_board']:
        bands=2 if name=='trench_wall' else 1
        dx=abs((X*bands)%1-.5)
        brace=dx>.445
        if name in ['crate_wood','trench_wall']:
            brace=brace|(abs(Y-X)<.059) if name=='crate_wood' else brace
            wood=mix(wood,tint('655344',.84+.22*noise(170,5)+.28*b),brace.astype('f'))
            h+=brace*.65
        bolt=((dx-.474)/(.009*bands))**2+(((Y*planks)%1-.5)/(.009*planks))**2
        wood=mix(wood,'282625',fade(1.7-bolt))
        h+=fade(1-bolt)
    z=h+.12*fibres+.071*growth+.13*b+.07*c
    write(name,wood.transpose(1,0,2) if turned else wood,z.T if turned else z)


for spec in [
 ('floor_wood','946342',10),('roof_wood','574134',7),('pew_wood','743f28',5),
 ('stage_wood','9f6340',9),('cross_wood','695041',4,1,True),
 ('bark_dark','483831',21,1,True),('crate_wood','866043',5,1),
 ('duckboard','826a50',8,1,True),('barrier_board','b08a5d',1,1),
 ('trench_wall','73543b',7,1)]:
    wood(*spec)


for name,color,scale in [
 ('snow','cfdee7',.36),('grave_dirt','654334',1.22),('floor_mud','645346',1.04),
 ('floor_grass','595a45',.98),('leaves_dark','294032',1.04),('track_bed','615951',1.13),
 ('zombie_skin','938f7c',.86),('zombie_cloth','355554',.7)]:
    a,b,c=field()
    base=tint(color,1+scale*(.32*a+.36*b+.23*c))
    z=scale*(a+.59*b+.18*c)
    if name in ['floor_mud','grave_dirt','track_bed','floor_grass']:
        pebbles=fade((noise(74)+.44*c-.56)*5)
        base=mix(base,tint('9d8c72',1+.36*b),.65*pebbles)
        z+=pebbles*.7
        if name=='floor_grass':
            blades=fade((noise(172,33)-.28)*3)
            base=mix(base,tint('80825b',1+.45*a),blades*.52)
            z+=blades*.12
        if name in ['floor_grass','floor_mud']:
            ice=fade((a+.25*b+.13*c-.21)*3.54)
            base=mix(base,tint('c6d6d9',.91+.1*b+.06*c),ice)
            z=z*(1-ice*.81)+.62*ice
    if name.startswith('zombie_'):
        base=mix(base,tint('601e17',1+.5*b),fade((a+.56*b+.21*c-.28)*4))
    write(name,base,z)


a,b,c=field()
fold=X*9+.14*noise(7,2)
z=np.sin(TAU*fold)*.5+.22*np.cos(TAU*fold*2)
write('curtain_red',tint('8f1b28',1+.6*z+.19*a+.085*c),3*z+.03*c)
d=np.minimum(abs((X+Y)*5%1-.5),abs((X-Y)*5%1-.5))
z=fade(d*4)
write('seat_red',tint('912c32',.54+.54*z+.21*a+.14*b+.084*c),z*1.6+.056*c)


# Hand-drawn five-column display lettering, top pixel in the low bit.
GLYPHS = dict(zip("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789? ", """
7e0909097e 7f49494936 3e41414122 7f4141221c 7f49494941 7f09090901
3e4141497a 7f0808087f 00417f4100 2040413f01 7f08142241 7f40404040
7f020c027f 7f0408107f 3e4141413e 7f09090906 3e4151215e 7f09192946
2649494932 01017f0101 3f4040403f 1f2040201f 7f2018207f 6314081463
0304780403 6151494543 3e4549513e 00427f4000 6251494946 2241494936
1814127f10 2745454539 3c4a494930 0171090503 3649494936 064949291e
0201590906 0000000000
""".split()))


def label(text,cx,cy,w,h):
    bits = b"".join(bytes.fromhex(GLYPHS[ch])+b"\0" for ch in text)[:-1]
    columns = np.frombuffer(bits,dtype=np.uint8)
    stamp=(columns[np.arange(w)*len(columns)//w] >> (np.arange(h)[:,None]*7//h))&1
    mask=np.zeros_like(X)
    x,y=cx-w//2,cy-h//2
    mask[y:y+h,x:x+w]=stamp
    return mask


def plate(name,title,color):
    a,b,c=field()
    height=.076*b+.036*c
    base=tint(color,.8+.24*a+.14*b+.08*c)
    def layer(mask,paint,z=.16):
        nonlocal base,height
        base=mix(base,paint,mask.astype('f'))
        height+=mask*z
    def box(x,y,w,h,paint,depth=.24):
        layer((abs(X-x)<w/2)&(abs(Y-y)<h/2),paint,depth)
    def ring(x,y,r,paint):
        layer(((X-x)*.68)**2+(Y-y)**2<r*r,paint,.19)
    border=np.minimum(np.minimum(X,Y),np.minimum(1-X,1-Y))
    cream='e2d3ab'
    iron='272c30'
    gold='bc8b50'
    layer(border<.044,iron)
    layer((border>.013)&(border<.027),gold)
    if name.startswith('perk_') or name in ('hexforge','pap'):
        box(.5,.53,.832,.828,iron)
        box(.5,.53,.79,.799,tint(color,.79+.15*a+.13*b))
        for x in [.158,.842]:
            box(x,.57,.028,.65,gold)
            box(x,.57,.009,.65,cream)
        for radius,paint in [(.173,iron),(.16,gold),(.148,cream),(.133,color),(.114,iron)]:
            ring(.5,.278,radius,paint)
        layer(label(title[:1],256,142,88,74),cream)
        box(.5,.524,.88,.121,iron)
        box(.5,.524,.836,.094,cream)
        layer(label(title,256,268,min(385,len(title)*39),30),iron)
        box(.5,.725,.51,.187,iron)
        box(.5,.725,.469,.154,gold)
        box(.5,.725,.442,.132,iron)
        for j in range(5):
            box(.5,.68+j*.021,.375,.006,'82745e')
        for x in [.272,.728]:
            ring(x,.863,.025,iron)
            ring(x,.863,.014,cream)
        box(.5,.862,.22,.038,iron)
        box(.5,.86,.158,.008,gold)
    elif name=='mystery_box':
        for y in [.24,.76]:
            box(.5,y,.936,.049,iron)
            box(.5,y,.936,.009,gold)
        for x in [.14,.86]:
            box(x,.5,.104,.934,iron)
            box(x,.5,.062,.934,'6c6252')
        ring(.5,.5,.207,iron)
        ring(.5,.5,.191,gold)
        ring(.5,.5,.178,'1d3940')
        layer(label('?',256,256,109,137),'c3f6eb')
    elif name=='train_side':
        for y in [.078,.19,.56,.63,.88]:
            box(.5,y,1,.025,cream if y==.63 else iron)
        for x in [.255,.745]:
            box(x,.36,.404,.324,iron)
            box(x,.36,.362,.28,'72989e')
            box(x,.36,.334,.25,tint('263f4a',.91+.47*a+.18*b))
            box(x,.36,.024,.31,iron)
        layer(label('17',349,387,76,58),cream)
    else:
        for x in [.268,.732]:
            for y in [.294,.704]:
                box(x,y,.397,.376,iron)
                box(x,y,.359,.344,gold)
                box(x,y,.345,.328,tint('623d2b',1+.17*a+.23*noise(121,8)))
        box(.5,.49,.965,.126,iron)
        layer(label('SEALED',256,250,242,36),cream)
        box(.5,.5,.012,.936,iron)
    for x in [.052,.948]:
        for y in [.056,.944]:
            ring(x,y,.016,iron)
            ring(x,y,.009,cream)
    wear=fade((.54*b+.37*c+a*.51-.48)*6)
    base=mix(base,tint('785234',1+.19*c),wear*.78)
    base*=np.clip(1+.115*a+.066*c-.33*fade((.1-border)*10),.3,1.36)[...,None]
    write(name,base,height)


for name,title,color in [
 ('mend','MEND TONIC','397483'),('bulwark','BULWARK','a22a23'),
 ('quicks','QUICK FIZZ','457f45'),('stams','STAMS 2000','745589'),
 ('crater','CRATER','b1822f'),('twin','TWIN TRIGGER','c76428'),
 ('lucky','LUCKY TIME','257863'),('wind','SECOND WIND','486b9c'),
 ('hawkeye','HAWKEYE','993c64'),('hoarder','HOARDER','967040'),
 ('double','DOUBLE','d47431'),('speed','SPEED','479665'),
 ('jugg','JUGG','b84a3b'),('quick','QUICK','39809c')]:
    plate('perk_'+name,title,color)
for name,title,color in [('pap','REPACK','3b707e'),('hexforge','HEXFORGE','b94a20'),
                        ('mystery_box','?','784b31'),('door','SEALED','42291d'),
                        ('train_side','17','823932')]:
    plate(name,title,color)
a,b,c=field()
d=np.maximum(abs(X-.5),abs(Y-.5))
icon=label('SUPPLY',256,256,376,78)+((d>.425)&(d<.446))+((abs(X-.5)<.136)&(abs(abs(Y-.5)-.21)<.012))
write('wallbuy_chalk',tint('eee5c6',1+.11*c),alpha=np.clip(icon*(.91+.18*b+.12*c),0,1))
print('Snow Drop textures',len(written))
