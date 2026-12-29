"""North Junction art kit. Blender 4.3, game Y up, paired vertex-colour meshes for inventory props.
These are fictional, solid exterior models for display in a videogame.
Run blender -b --factory-startup --python-exit-code 1 -P tools/build_crew.py
"""
from pathlib import Path
import math
from math import sin, cos, pi, tau
import sys
import random
import bpy
import bmesh
from mathutils import Vector as V

ROOT = Path(__file__).resolve().parents[1]
sys.path.append(str(ROOT/'deps/blender-python'))
DEST=ROOT/'assets/models/crew'
DEST.mkdir(exist_ok=True,parents=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
rng=random.Random(75)

def rgb(h):
    return tuple(int(h[i:i+2],16)/255 for i in (0,2,4))

coal,iron,zinc,silver,brass,cream,leather,oak,red,orange,ice,light,teal,navy,black = map(rgb,
    '272d34 485560 83919a b5c1c6 c98b44 d8c9a5 694434 a46639 a73729 e36b29 5df5ff fff2b6 317375 293e50 13191d'.split())
rubber=rgb('202426')
cloth=rgb('344e5b')
bone=rgb('d8d0b4')
amber=rgb('ff9637')
olive=rgb('667054')
signs=(-1,1)

def shade(c,f):
    return tuple(min(.97,v*f) for v in c)

# Colour is authored in display space. Decode it for the Blender viewport.
material=bpy.data.materials.new('Frostline / painted finish')
material.use_nodes=True
nodes,links=material.node_tree.nodes,material.node_tree.links
vc=nodes.new('ShaderNodeVertexColor')
vc.layer_name='Paint'
gamma=nodes.new('ShaderNodeGamma')
gamma.inputs[1].default_value=2.2
vc.location=(-520,130)
gamma.location=(-300,130)
links.new(vc.outputs[0],gamma.inputs[0])
links.new(gamma.outputs[0],nodes.get('Principled BSDF').inputs['Base Color'])
sc=bpy.context.scene
sc.view_settings.view_transform='Standard'
sc.display.shading.color_type='VERTEX'
sc.display.shading.light='STUDIO'
sc.display.shading.show_cavity=True
sc.display.shading.cavity_type='BOTH'
sc.display.shading.show_shadows=True
sc.world=bpy.data.worlds.new('Overcast')
sc.world.color=(.055,.084,.11)
points,polys,colors,smooth=[],[],[],[]
offset=V((0,0,0))
group=None

def collection(name):
    global group
    group=bpy.data.collections.new(name)
    sc.collection.children.link(group)

def add(v,fs,c,soft=False):
    first=len(points)
    for pt in v:
        x,y,z=V(pt)+offset
        points.append((x,-z,y))
        colors.extend([*c,1])
    for f in fs:
        polys.append(tuple(first+i for i in f))
        smooth.append(soft)

def build(name,bevel=0,write=True):
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(points,[],polys)
    mesh.update()
    attr=mesh.color_attributes.new(name='Paint',type='FLOAT_COLOR',domain='POINT')
    attr.data.foreach_set('color',colors)
    mesh.polygons.foreach_set('use_smooth',smooth)
    bm=bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    if bevel:
        # Keep hard-surface edge highlights without rounding textile seams.
        ed=[e for e in bm.edges if e.is_manifold and e.calc_face_angle() > .83 and
            not any(f.smooth for f in e.link_faces) and e.calc_length()>bevel*2]
        if ed:
            bmesh.ops.bevel(bm,geom=ed,offset=bevel,segments=1,affect='EDGES',clamp_overlap=True)
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    mesh.materials.append(material)
    obj=bpy.data.objects.new(name,mesh)
    group.objects.link(obj)
    points.clear(); polys.clear(); colors.clear(); smooth.clear()
    if write: export(obj,name)
    return obj

def export(obj,name,extra=None):
    bpy.ops.object.select_all(action='DESELECT')
    bpy.context.view_layer.objects.active=obj
    obj.select_set(True)
    if extra: extra.select_set(True)
    bpy.ops.export_scene.gltf(filepath=str(DEST/(name+'.glb')),use_selection=True,
        export_format='GLB',export_materials='NONE',export_vertex_color='ACTIVE',
        export_all_vertex_colors=True,export_yup=True,export_animations=False)

def rings(loop,n,c,soft=True):
    k=len(loop)//n
    faces=[tuple(range(n-1,-1,-1)),tuple(range(n*(k-1),n*k))]
    for j in range(k-1):
        for i in range(n):
            a=j*n+i
            b=j*n+(i+1)%n
            faces.append((a,b,b+n,a+n))
    add(loop,faces,c,soft)

def box(x,y,z,w,h,d,c):
    rings([(x+i*w/2,y+j*h/2,z+k*d/2) for k in signs
           for i,j in [(-1,-1),(1,-1),(1,1),(-1,1)]],4,c,False)

def panel(x,w,path,c):
    # Side silhouettes use forward screen distance, vertical height.
    rings([(x+side*w/2,y,-d) for side in signs for d,y in path],len(path),c,False)

def sweep(a,b,sections,c,n=12,soft=True):
    a,b=V(a),V(b)
    axis=(b-a).normalized()
    u=V((1,0,0)) if abs(axis.x)<.92 else V((0,0,1))
    v=axis.cross(u).normalized()
    u=v.cross(axis)
    rr=[]
    for t,r,*other in sections:
        p=a.lerp(b,t)
        rr.extend(p+u*(r*cos(i*tau/n))+v*((other[0] if other else r)*sin(i*tau/n)) for i in range(n))
    rings(rr,n,c,soft)

def rod(a,b,r,c,tip=None,n=10):
    sweep(a,b,[(0,r),(1,r if tip is None else tip)],c,n,n>7)

def ell(x,y,z,w,h,d,c,n=14,steps=9):
    vs=[]
    for j in range(steps+1):
        a=-1.567+3.134*j/steps
        vs.extend((x+w*cos(a)*sin(i*tau/n),y+h*sin(a),z+d*cos(a)*cos(i*tau/n)) for i in range(n))
    rings(vs,n,c)

def loft(rows,c,n=20):
    rings([(x+w*sin(i*tau/n),y,z+d*cos(i*tau/n))
          for x,y,z,w,d in rows for i in range(n)],n,c)

def edge(a,b,r,c):
    rod(a,b,r,c,n=7)

def line(path,r,c):
    for a,b in zip(path,path[1:]): edge(a,b,r,c)

def band(a,b,t,r,width,c,n=16):
    sweep(a,b,[(t-width*.5,r*.95),(t-width*.33,r),(t+width*.33,r),(t+width*.5,.96*r)],c,n)

def leg(s):
    # Canvas trouser folds and boots. Separate meshes share the hip pivot.
    x=s*.112
    loft([(x,1.005,0,.083,.087),(x,.94,0,.107,.116),(x,.83,0,.105,.116),
          (x,.74,.013,.092,.103),(x,.62,.021,.086,.084),(x,.58,.025,.092,.098),
          (x,.54,.028,.084,.092),(x,.5,.033,.091,.092),(x,.45,.024,.077,.081),
          (x,.414,.02,.083,.08),(x,.38,.01,.068,.071),(x,.33,.004,.079,.084),
          (x,.29,0,.083,.081),(x,.262,0,.067,.067)],navy)
    for k in signs:
        box(x+k*.077,.73,.02,.025,.176,.133,cloth)
        box(x+k*.087,.798,.02,.03,.046,.144,coal)
    for h in (.444,.566):
        sweep((x,h-.019,.028),(x,h+.019,.028),[(0,.089),(.1,.092),(.9,.092),(1,.089)],coal,18)
    ell(x,.507,.104,.074,.097,.028,iron)
    ell(x,.513,.121,.06,.076,.02,coal)
    for j in range(4):box(x,.478+j*.021,.142,.082,.009,.008,iron)
    box(x,.049,.048,.155,.076,.278,rubber)
    loft([(x,.055,.048,.095,.152),(x,.091,.048,.093,.162),
          (x,.119,.043,.09,.151),(x,.14,.012,.08,.113),(x,.185,-.003,.078,.09),
          (x,.28,0,.086,.088),(x,.306,0,.079,.086)],leather)
    ell(x,.094,.146,.086,.05,.077,coal)
    for h in (.163,.206,.258,.293):
        edge((x-.055,h,.068),(x+.055,h+.021,.074),.005,ash)
        edge((x+.055,h,.068),(x-.055,h+.021,.074),.005,black)
    rod((x,.28,0),(x,.328,0),.087,coal,n=20)
    rod((x,.291,0),(x,.305,0),.089,orange,n=20)
    for j in range(7):
        box(x,.017,-.071+j*.039,.162,.024,.024,black)

def sleeve(a,b,outer):
    sweep(a,b,[(0,.072),(.13,.091),(.25,.098),(.36,.09),(.44,.087),(.51,.095),(.57,.085),
               (.67,.084),(.73,.09),(.79,.079),(.84,.087),(.93,.078),(1,.07)],outer,18)
    band(a,b,.38,.097,.123,orange)
    band(a,b,.38,.098,.049,cream)
    band(a,b,.93,.079,.09,coal)
    band(a,b,.926,.08,.014,iron)

def glove(x,y,z,s):
    ell(x,y,z,.05,.074,.047,leather)
    for i in range(4):
        h=.076+(.012 if i in (1,2) else -.003)
        k=z+.031-i*.021
        rod((x,y-.031,k),(x-.015*s,y-h-.015,k-.013),.014,coal,.01)
    rod((x-.03*s,y+.011,z+.018),(x-.061*s,y-.04,z+.039),.021,leather,.016)

ash=rgb('93765c')

def belt():
    loft([(0,.963,0,.214,.149),(0,1.047,0,.209,.148)],leather)
    box(0,1.005,.153,.102,.069,.023,brass)
    box(0,1.005,.169,.074,.046,.011,coal)
    for i in range(3): box(.021*(i-1),1.005,.177,.008,.03,.004,cream)

def hem(prefix=''):
    # The full face and hood would block the first-person camera.
    loft([(0,.85,0,.219,.119),(0,.882,0,.231,.142),(0,.955,0,.222,.143),
          (0,1.015,0,.196,.134),(0,1.064,0,.218,.14),(0,1.17,0,.22,.141),
          (0,1.23,0,.222,.15)],cloth,28)
    belt()
    for s in signs:
        box(s*.186,1.003,.061,.084,.127,.106,leather)
        box(s*.19,1.04,.086,.083,.05,.062,ash)
        box(s*.19,1.029,.122,.019,.032,.011,coal)
        box(s*.102,1.104,.137,.119,.081,.052,navy)
        box(s*.102,1.126,.165,.112,.033,.014,iron)
        box(s*.102,1.101,.177,.019,.06,.014,leather)
        for j in range(2): box(s*(.19+j*.01),.9,.072,.012,.05,.03,orange)
    for i in range(8): box(0,1.052+.02*i,.141,.017,.012,.007,brass)
    obj=build(prefix+'hem',.002)
    obj.hide_set(True)
    obj.hide_render=True

def survivor():
    collection('01   /   North Junction  •  winter uniform')
    for s in signs:
        leg(s)
        obj=build('leg_l' if s<0 else 'leg_r')
        obj.hide_set(True);obj.hide_render=True
    for s in signs: leg(s)
    loft([(0,.847,0,.194,.113),(0,.88,0,.221,.137),(0,.937,0,.215,.141),(0,.994,0,.184,.131),
        (0,1.09,0,.186,.126),(0,1.126,0,.2,.129),(0,1.164,0,.19,.132),
        (0,1.235,.004,.21,.157),(0,1.34,.005,.234,.163),(0,1.391,.005,.231,.161),
        (0,1.451,0,.215,.137),(0,1.475,0,.14,.112)],cloth,28)
    # Quilted hood frames the enamel face and padded scarf.
    ell(0,1.56,-.041,.167,.216,.151,navy,24,16)
    ell(0,1.586,.043,.137,.175,.125,coal,26,16)
    for i in range(37):
        a=tau*i/37
        r=rng.uniform(.028,.039)
        ell(.148*sin(a),1.57+.181*cos(a),.063-.026*cos(a),r,r*1.29,r*1.2,
            shade(bone,rng.uniform(.62,1.04)),9,6)
    for i in range(3):
        ell(0,1.414+i*.034,.054,.17-i*.009,.062,.157-i*.012,shade(red,1-i*.11))
    # Snow goggles, scarf and respirator.
    box(0,1.603,.151,.208,.056,.031,rubber)
    for s in signs:
        for i,(r,c) in enumerate(((.068,rubber),(.061,brass),(.057,iron),(.05,black),(.045,teal))):
            ell(s*.063,1.609,.143+i*.007,r,r*.767,.022,c,18,10)
        edge((s*.063-.029,1.624,.19),(s*.063+.008,1.635,.19),.004,ice)
        ell(s*.038,1.523,.156,.051,.056,.042,rubber)
        rod((s*.061,1.515,.153),(s*.099,1.505,.201),.035,iron,n=16)
        rod((s*.086,1.508,.19),(s*.103,1.504,.207),.036,brass,n=16)
        for j in range(3): box(s*.105,1.495+j*.009,.218,.035,.004,.007,black)
    ell(0,1.536,.167,.04,.055,.04,coal)
    for i in range(4):box(0,1.516+.01*i,.207,.039,.004,.005,iron)
    # Head torch and canvas crown.
    ell(0,1.694,.043,.139,.064,.125,navy)
    box(0,1.692,.161,.093,.049,.022,iron)
    for r,z,c in [(.031,.181,coal),(.026,.193,brass),(.021,.2,light)]:
        rod((0,1.692,z-.016),(0,1.692,z),r,c,n=18)
    for s in signs:
        shoulder=(s*.218,1.379,0)
        elbow=(s*.286,1.137,-.006)
        wrist=(s*.298,.947,.117)
        ell(*shoulder,.094,.091,.11,cloth)
        sleeve(shoulder,elbow,cloth)
        ell(*elbow,.084,.082,.084,navy)
        sleeve(elbow,wrist,navy)
        glove(s*.296,.899,.138,s)
        # Webbing, warm piping, buckles and twin utility pockets.
        strap=[(s*.157,1.455,.08),(s*.155,1.348,.137),
               (s*.119,1.232,.149),(s*.097,1.059,.118)]
        for i in range(-2,3):
            line([(x+i*.009,y,z) for x,y,z in strap],.006,leather if abs(i)<2 else ash)
        box(s*.123,1.262,.157,.056,.043,.016,brass)
        box(s*.123,1.262,.168,.036,.023,.009,black)
        box(s*.104,1.129,.134,.116,.135,.065,navy)
        box(s*.104,1.173,.166,.119,.049,.019,iron)
        box(s*.104,1.122,.179,.023,.087,.015,leather)
        ell(s*.104,1.102,.19,.008,.008,.005,brass,8,4)
        box(s*.184,1.003,.051,.083,.13,.118,leather)
        box(s*.19,1.04,.086,.083,.05,.062,ash)
    for i in range(17):
        box(0,1.052+.02*i,.137+.034*sin(i*.157),.017,.012,.007,brass)
    belt()
    # Haversack, rolled blanket and rescue beacon.
    box(0,1.215,-.171,.349,.39,.158,navy)
    box(0,1.268,-.24,.311,.216,.11,cloth)
    rod((-.223,1.414,-.207),(.223,1.414,-.207),.067,olive,n=18)
    for x in (-.127,.127):
        box(x,1.205,-.297,.036,.322,.016,leather)
        rod((x-.022,1.414,-.207),(x+.022,1.414,-.207),.071,leather,n=18)
    box(0,1.267,-.299,.174,.098,.011,orange)
    box(0,1.267,-.309,.076,.024,.009,cream)
    box(0,1.267,-.309,.024,.076,.009,cream)
    for i in range(5): box(-.112,1.326+i*.008,.168,.069,.005,.016,coal)
    rod((-.112,1.354,.17),(-.145,1.501,.142),.005,iron)
    obj=build('warden',.003)
    obj.location=(0,0,0)

# Distinct external silhouettes and colourways for each inventory ID.
# name, profile, finish, accent, length, width, outline, detail pattern
designs = [
('m1911','compact',iron,leather,.21,.066,0,3),
('p08','compact',coal,brass,.29,.061,1,2),
('p38','compact',zinc,navy,.252,.069,2,6),
('python','wheel',zinc,oak,.334,.082,3,6),
('mp40','short',coal,iron,.46,.082,1,4),
('thompson','short',iron,oak,.473,.091,0,8),
('ppsh','drum',zinc,oak,.555,.102,2,7),
('sten','short',olive,coal,.402,.076,3,4),
('type100','short',navy,leather,.506,.082,2,9),
('stg44','long',iron,leather,.595,.094,1,5),
('garand','long',coal,oak,.736,.077,0,3),
('g43','long',zinc,leather,.671,.082,2,6),
('carbine','long',iron,olive,.541,.073,3,5),
('kar98k','scout',iron,oak,.751,.079,0,4),
('mosin','scout',coal,leather,.833,.081,2,3),
('trench_gun','pump',coal,oak,.652,.083,2,9),
('double_barrel','twin',zinc,leather,.642,.099,1,3),
('auto5','pump',iron,leather,.723,.089,0,6),
('bar','heavy',coal,oak,.716,.11,1,6),
('fg42','heavy',iron,olive,.659,.105,3,5),
('m1919','heavy',olive,iron,.783,.133,0,10),
('ray_gun','pulse',red,cream,.365,.105,3,3),
('arc_cannon','pulse',navy,brass,.552,.128,2,5),
('railgun','pulse',silver,teal,.692,.113,1,4),
('decimator','pulse',coal,orange,.616,.145,0,8),
('coldner','pulse',teal,cream,.477,.12,2,6)]

# Separate solid silhouettes for the animation. All pieces are cosmetic.
# The same vertices are used for the gallery, hand and loose world prop.
def loose_art(data,index,lit):
    name,profile,paint,accent,L,w,k,count=data
    trim=[brass,silver,cream,orange][k]
    shell=shade(iron,.74) if paint==coal else shade(paint,.79)
    if profile=='pulse':
        # The five invented instruments have different fluted glass and
        # enamel housings. Only these pieces have a luminous core.
        token=index-21
        r=[.046,.058,.045,.066,.052][token]
        n=[6,8,5,12,10][token]
        a=(0,-.045,-.132)
        b=(0,-.166-.009*token,-.132)
        sweep(a,b,[(0,r),(.12,r*1.12),(.18,r*.82),(.78,r*.82),(.9,r),(1,r*.83)],lit,n,False)
        for t in (.08,.86): band(a,b,t,r*1.08,.14,paint,n)
        for i in range(n):
            angle=tau*i/n
            x,z=.91*r*sin(angle),-.132+.91*r*cos(angle)
            rod((x,-.06,z),(x,b[1]+.027,z),.005,accent,n=6)
        for j in range(1+token%3):
            band(a,b,.36+.14*j,r*.96,.05,accent,n)
        rod(b,(0,b[1]-.009,b[2]),r*.74,accent,n=n)
        rod((0,b[1]-.01,b[2]),(0,b[1]-.013,b[2]),r*.45,lit,n=n)
    elif profile=='drum':
        a=(0,-.114,-.065)
        b=(0,-.114,-.176)
        sweep(a,b,[(0,.092),(.07,.111),(.94,.111),(1,.092)],shell,24)
        for t in (.1,.9): band(a,b,t,.116,.085,iron,24)
        rod((0,-.114,-.063),(0,-.114,-.059),.085,coal,n=24)
        for i in range(12):
            ang=tau*i/12
            x,y=sin(ang),cos(ang)
            edge((x*.043,-.114+y*.043,-.057),(x*.075,-.114+y*.075,-.057),.004,iron)
        rod((0,-.114,-.057),(0,-.114,-.054),.038,brass,n=16)
        rod((0,-.114,-.054),(0,-.114,-.049),.026,accent,n=8)
    elif profile=='wheel':
        # A faceted brass medallion on the outside of the painted shell.
        for x,r,colour in [(-.058,.056,coal),(-.066,.05,silver),(-.073,.04,iron),(-.077,.018,brass)]:
            rod((x+.005,-.015,-.051),(x-.006,-.015,-.051),r,colour,n=14)
        for i in range(8):
            ang=tau*i/8
            y,z=-.015+.033*sin(ang),-.051+.033*cos(ang)
            rod((-.082,y,z),(-.077,y,z),.005,brass,n=6)
    elif profile in ('short','heavy') and k==3:
        # Broad horizontal silhouette with contrasting tip and raised bands.
        depth=.092 if profile=='heavy' else .073
        for x,width,col in [(-.109,.158,shell),(-.188,.02,coal),(-.174,.008,trim)]:
            box(x,-.037,-.115,width,.075,depth,col)
        for j in range(4):
            box(-.079-j*.024,-.037,-.115,.006,.08,depth+.008,shade(iron,1.25))
        box(-.199,-.037,-.115,.006,.05,depth*.72,accent)
    elif profile=='heavy':
        box(0,-.111,-.133,.15,.145,.128,shell)
        for yy in (-.051,-.169): box(0,yy,-.133,.166,.017,.142,iron)
        for side in signs:
            box(.076*side,-.11,-.133,.006,.085,.097,accent)
            for j in range(count//2+1):
                box(.081*side,-.11,-.094-.078*j/(count//2),.005,.074,.006,coal)
        box(0,-.106,-.065,.102,.049,.008,coal)
        for j in range(1+k): box(-.029+.014*j,-.106,-.06,.008,.036,.004,trim)
    elif profile in ('pump','twin','scout'):
        # Low, wide painted tile motifs along the existing underside.
        d=.144 if profile!='twin' else .172
        length=.112+.008*count
        bottom=-.111 if profile=='scout' else -.13
        path=[(d-length*.5,-.032),(d+length*.5,-.032),(d+length*.5-.013,bottom+.016),
              (d+length*.5-.034,bottom),(d-length*.5+.023,bottom)]
        panel(0,w*.95,path,shell)
        for side in signs:
            x=w*.48*side
            box(x,bottom+.031,-d,.008,.043,length*.62,accent)
            for j in range(count):
                box(x*1.09,bottom+.031,-d+length*.54*(.5-(j+.5)/count),.006,.036,.005,iron)
        box(0,bottom,-d,w,.01,length*.62,coal)
        box(0,bottom-.005,-d,w*.38,.006,length*.35,trim)
    else:
        # Each item's art direction controls the taper, silhouette and paint.
        small=profile=='compact'
        centre=.088 if small else .109
        width=w*(.62 if small else .73)
        span=.05 if small else .077
        far=.135+.009*k if small else [.18,.214,.196,.146][k]
        bend=[.013,.044,.026,-.015][k]
        if small: bend*=.32
        if index in (10,12): far-=.042
        top=-.026
        def xy(u,v):
            return centre+u*span+bend*(.68*v+.32*v*v), top-(far+top)*v
        def strip(v0,v1,extent,thickness,c):
            panel(0,thickness,[xy(-extent,v0),xy(extent,v0),xy(extent,v1),xy(-extent,v1)],c)
        path=[xy(-.5,0),xy(.5,0),xy(.5,.53),xy(.48,1),xy(-.48,1),xy(-.5,.53)]
        panel(0,width,path,shell)
        strip(.86,1.04,.55,width+.009,coal)
        strip(.86,.91,.56,width+.011,trim)
        strip(.09,.17,.51,width+.004,iron)
        for side in signs:
            x=side*width*.5
            for j in range(2+k):
                u=(j+1)/(3+k)-.5
                d1,y1=xy(u,.22)
                d2,y2=xy(u,.78)
                edge((x,y1,-d1),(x,y2,-d2),.0029,shade(iron,1.35))
            for j in range(1+count%3):
                d,y=xy(-.34,.3+j*.128)
                rod((x,y,-d),(x*1.19,y,-d),.0032,brass,n=7)
        # Enamel inlay catches the light on the rear-facing bevel.
        d,y=xy(-.5,.39)
        box(0,y,-d+.002,width*.56,.009,.006,accent)
    return build(name+('.Cell' if profile=='pulse' else '.Magazine'),.0013,False)


def prop(data,index):
    name,profile,paint,accent,L,w,k,count=data
    small=profile in ('compact','wheel')
    energy=profile=='pulse'
    h=.05 if small else .062 if profile!='heavy' else .073
    rear=-.074 if small else -.147
    lit=[amber,light,ice,light][k]
    if energy: lit=[rgb('8dff8d'),rgb('c289ff'),ice,amber,ice][index-21]
    cut=L*(.74 if small else .56)
    # Layered cast shells, bevelled shoulder, worn side panels and inlaid trim.
    roof=h*(1.16 if energy else 1)
    panel(0,w,[(rear,-h*.46),(rear+.01,-h*.75),(cut-.021,-h*.77),(cut,-h*.26),
                (cut,roof*.61),(cut-.021,roof),(rear+.018,roof),(rear,roof-.014)],paint)
    panel(0,w*.84,[(-.036,-h*.58),(.04,-h*.52),(.008,-.171),(-.066,-.166)],accent)
    panel(0,w*.9,[(-.069,-.161),(.012,-.166),(.011,-.18),(-.073,-.175)],coal)
    for side in signs:
        x=side*w/2
        panel(x,.007,[(rear+.017,-.015),(cut-.021,-.015),(cut-.01,.021),
                       (rear+.036,.025)],shade(paint,.62))
        for d in (rear+.038,cut-.032):
            rod((x,0,-d),(x+side*.007,0,-d),.007,silver,n=8)
            box(x+side*.007,0,-d,.002,.003,.008,black)
        box(x,.033,-(rear+cut)/2,.008,.004,cut-rear-.045,accent)
        for i in range(5+k):
            box(x+side*.003,.019,-rear-.018-.01*i,.007,.039,.004,coal)
        for j in range(5):
            box(x*.84,-.082-.015*j,.008+.005*j,.004,.006,.052,shade(accent,.68))
    # Characteristic top contour and luminous maker mark visible in first person.
    box(0,roof+.002,-(cut+rear)/2,w*.51,.012,cut-rear-.038,shade(paint,.69))
    for j in range(count):
        d=rear+.029+(cut-rear-.076)*(j+.5)/count
        box(0,roof+.01,-d,w*.42,.007,min(.009,(cut-rear)/count*.43),shade(paint,1.39))
    for side in signs:
        box(side*w*.35,roof+.013,-rear-.039,.014,.028,.028,coal)
        box(side*w*.35,roof+.019,-rear-.024,.008,.007,.003,lit)
    box(0,.007,-rear+.001,w*.49,.032,.006,coal)
    for j in range(3):
        box((j-1)*.008,.011,-rear+.005,.004,.014,.003,lit if j<=k else iron)
    # Broad graphic motifs for the four contour groups.
    if k==1:
        rod((0,h+.006,-.007),(0,h+.006,-.119),w*.27,shade(paint,1.24))
        for side in signs:
            rod((.013*side,h+.014,-.056),(.045*side,h+.014,-.056),.018,coal)
    if k==2:
        for side in signs:
            box(side*w*.47,.029,-cut+.062,.018,.062,.083,accent)
            for i in range(3): box(side*w*.53,.041,-cut+.04+i*.017,.011,.029,.006,iron)
    if k==3:
        for side in signs:
            panel(side*w*.51,.011,[(.003,-.014),(.074,-.014),(.1,.045),(.032,.045)],accent)
    if profile=='wheel':
        rod((0,-.013,.002),(0,-.013,-.092),.062,iron,n=16)
        for i in range(10):
            a=i*tau/10
            rod((.06*sin(a),-.013+.06*cos(a),-.009),(.06*sin(a),-.013+.06*cos(a),-.088),
                .007,silver,n=7)
    if not small and not energy:
        panel(0,w*.79,[(rear-.178,-.151),(rear-.116,-.151),(rear-.012,-.061),(.07,-.04),
                       (.018,.019),(rear-.162,.013)],accent)
        panel(0,w*.84,[(rear-.192,-.158),(rear-.171,-.158),(rear-.155,.016),(rear-.178,.016)],coal)
        for i in range(3):
            box(0,.011,-rear+.089+i*.013,w*.818,.014,.007,shade(accent,.74))
    if not energy:
        dist=L-cut
        if profile=='twin':
            for side in signs:
                rod((side*.024,.017,-cut+.01),(side*.024,.017,-L),.024,iron,n=16)
        else:
            rod((0,.016,-cut+.018),(0,.016,-L),w*.299,shade(paint,.85),w*.237,n=16)
        if profile not in ('compact','wheel'):
            c=accent if profile in ('scout','long','twin','pump') else paint
            top=.014 if k<2 else .033
            panel(0,w*.97,[(cut-.085,-.051),(L-.116,-.043),(L-.079,-.022),
                            (L-.073,top),(cut-.085,top)],c)
            if profile=='pump':
                rod((0,-.031,-cut),(0,-.031,-L+.015),.018,iron,n=12)
            for j in range(count):
                d=cut-.032+(dist-.074)*j/count
                box(0,-.008,-d,w*1.04,.082,.009,shade(c,.62))
            if profile in ('short','heavy','drum'):
                rod((0,.019,-cut+.023),(0,.019,-L+.059),w*.44,iron,n=14)
                for j in range(count):
                    d=cut+(dist-.072)*j/count
                    for side in signs:
                        rod((side*w*.33,.017,-d),(side*w*.46,.017,-d),.009,black,n=9)
        rod((0,.016,-L+.027),(0,.016,-L-.004),w*.296,coal,n=14)
        box(0,.056,-L+.036,.009,.029,.024,iron)
        box(0,.066,-L+.022,.006,.009,.004,lit)
        if profile=='scout':
            for d in (-.045,.111): box(0,.091,-d,.038,.045,.03,iron)
            rod((0,.112,.129),(0,.112,-.212),.029,coal,n=16)
            for d in (-.121,.02,.155):
                rod((0,.112,-d),(0,.112,-d-.054),.043,iron,n=18)
            rod((0,.112,.129),(0,.112,.134),.043,black,n=22)
            rod((0,.112,.134),(0,.112,.136),.036,teal,n=22)
            ell(-.01,.128,.137,.014,.005,.002,ice,12,5)
    else:
        # Chunky survey apparatus, frosted glass channels and ceramic fins.
        rod((0,.01,-cut+.047),(0,.01,-L),w*.58,black,n=20)
        for i in range(count):
            d=cut-.019+(L-cut-.008)*i/count
            rr=w*(.71+.121*sin(i*pi/3))
            rod((0,.01,-d),(0,.01,-d-.012),rr,accent,n=16)
            rod((0,.01,-d-.012),(0,.01,-d-.019),rr*.91,lit,n=16)
        for side in signs:
            x=side*w*.648
            rod((x,.023,.021),(x,.023,-cut+.018),.019,lit,n=12)
            for d in (0,cut*.49,cut-.041):
                box(x,.023,-d,.055,.068,.018,accent)
            if index in (22,23,25):
                panel(x,.034,[(cut-.042,-.059),(L+.033,-.011),(L+.046,.062),(L-.094,.115),
                               (cut+.007,.067)],paint)
                edge((x,.076,-cut-.018),(x,.119,-L+.104),.006,lit)
        box(0,.095,-.027,.073,.06,.113,accent)
        box(0,.106,.031,.061,.032,.004,black)
        for j in range(5): box(-.022+.011*j,.106,.034,.007,.023,.002,lit if j<4 else teal)
        for i in range(2+index%3):
            box(0,.128,-.003-i*.017,.043,.005,.008,lit)
        if index==25:
            # Coldner coolant ampoules with frozen meniscus.
            for x in (-.036,.036):
                rod((x,.096,-.085),(x,.096,-.215),.024,teal,n=12)
                for z in (-.088,-.13,-.184,-.213):
                    rod((x,.096,z),(x,.096,z+.01),.026,ice,n=16)
    obj=build(name,.0019,False)
    loose=loose_art(data,index,lit)
    # Both meshes share one local frame in the GLB. Keep the assembly
    # parented when moving it onto the Blender display wall.
    # Keep the original display wall inside North Junction. Current inventory
    # GLBs are authored independently with an explicit joint order.
    if not (DEST/'rigs.cfg').exists():
        export(obj,name,loose)
    loose.parent=obj
    obj.location=(1.34+.61*(index%7),2.34-(index//7)*1.5,1.02)
    obj.rotation_euler.x=.25

def hands(prefix=''):
    collection('02   /   Winter gloves')
    # Right hand and sleeve, viewed from the back in first person.
    sleeve((.228,-.314,.348),(.038,-.135,.091),navy)
    sweep((.04,-.136,.09),(.022,-.115,.037),[(0,.066),(.2,.07),(.8,.066),(1,.054)],rubber,16)
    ell(.026,-.103,.029,.057,.068,.061,leather)
    ell(.035,-.106,.054,.045,.051,.041,coal)
    for i in range(4):
        y=-.066-i*.023
        rod((.057,y,.009),(.021,y,-.052),.016,leather,.014)
        rod((.021,y,-.052),(-.022,y,-.045),.014,coal,.011)
        edge((.057,y,.049),(.067,y,.008),.004,ash)
    rod((-.009,-.092,.056),(-.047,-.053,.038),.019,leather)
    rod((-.047,-.053,.038),(-.051,-.052,-.015),.017,coal)
    for j in range(3):box(.021,-.091-j*.014,.094,.043,.005,.005,ash)
    band((.228,-.314,.348),(.038,-.135,.091),.82,.089,.092,leather)
    ob=build(prefix+'glove_r',.001)
    ob.location=(-1,0,1.2)
    # Left palm and folded fingers are attached as one object.
    sleeve((-.418,-.287,.429),(-.108,-.092,.029),cloth)
    a=(-.114,-.093,.036)
    b=(-.021,-.072,-.003)
    sweep(a,b,[(0,.065),(.31,.065),(.8,.048),(1,.045)],leather,18)
    ell(-.008,-.079,-.008,.069,.043,.062,leather)
    for i in range(4):
        z=.032-i*.024
        rod((-.029,-.076,z),(.062,-.06,z),.015,leather,.013)
        rod((.06,-.061,z),(.064,-.021,z-.007),.013,coal,.01)
        rod((-.085,-.03,z-.02),(-.075,.003,z-.028),.013,leather,.009)
    rod((-.078,-.069,.018),(-.069,-.019,.025),.022,leather)
    rod((-.069,-.019,.025),(-.062,.018,-.019),.017,ash,.013)
    # Brushed cuff clock.
    rod((-.136,-.064,.075),(-.168,-.013,.088),.043,black,n=22)
    rod((-.168,-.013,.088),(-.174,-.005,.09),.041,brass,n=22)
    rod((-.174,-.005,.09),(-.177,0,.091),.035,teal,n=22)
    edge((-.177,.002,.091),(-.193,-.006,.11),.0025,light)
    edge((-.177,.002,.091),(-.185,-.001,.069),.0025,light)
    ob=build(prefix+'glove_l',.001)
    ob.location=(-1.34,.3,1.2)


if __name__ == '__main__':
    survivor()
    hem()
    hands()
    collection('03   /   Signal Works   •   26 props')
    for index,data in enumerate(designs):
        prop(data,index)
    bpy.ops.object.select_all(action='DESELECT')
    main=bpy.data.objects['warden']
    bpy.context.view_layer.objects.active=main
    main.select_set(True)
    for area in bpy.context.screen.areas:
        if area.type=='VIEW_3D':
            view=area.spaces.active
            view.overlay.show_overlays=False
            view.region_3d.view_distance=3.12
            view.region_3d.view_location=(0,0,.9)
            view.region_3d.view_rotation=V((.28,-1,.12)).to_track_quat('Z','Y')
            view.shading.color_type='VERTEX'
            view.shading.show_cavity=True
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'art/North_Junction.blend'),compress=True)
