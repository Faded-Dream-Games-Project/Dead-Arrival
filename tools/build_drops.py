"""Build the three floating pickup meshes and an editable Blender scene.
Run blender -b --factory-startup --python-exit-code 1 -P tools/build_drops.py
"""
from pathlib import Path
import math
import sys
import bpy
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
import build_crew as kit
from build_crew import (rgb, shade, collection, build, rod, box, ell, loft, rings,
                        sweep, line, coal, black, zinc, navy, silver, iron, signs)

brass, gold, ivory, shaded, rust, orange, hot, red, wine, spark = map(rgb,
    'b57232 e9b754 e9d4aa b59669 723316 ff811b ffee76 ac2423 540f1c ff2922'.split())
blue, azure, ice, shell = map(rgb, '214678 337ecc 69dfff 193243'.split())

def plaque(xy, z, depth, color):
    rings([(x,y,z+s*depth/2) for s in signs for x,y in xy],len(xy),color,False)

def inset(x,y,z,rx,ry,r,color,n=24):
    # Tubular annulus on the XY face.
    v=[]
    for j in range(n):
        a=j*math.tau/n
        for k in range(8):
            b=k*math.tau/8
            v.append((x+(rx+r*math.cos(b))*math.cos(a),
                      y+(ry+r*math.cos(b))*math.sin(a),z+r*math.sin(b)))
    faces=[]
    for j in range(n):
        for k in range(8):
            a=j*8+k
            b=j*8+(k+1)%8
            faces.append((a,b,(b+8)%len(v),(a+8)%len(v)))
    kit.add(v,faces,color,True)

def skull():
    collection('01   /   Instakill   •   Splintered ivory')
    # Cranial vault, jaw hinges and an inset row of individual teeth.
    loft([(0,-.132,.014,.106,.112),(0,-.076,-.023,.166,.152),
          (0,.021,-.021,.199,.204),(0,.118,-.025,.221,.214),
          (0,.20,-.041,.202,.187),(0,.262,-.043,.161,.148),
          (0,.303,-.048,.09,.093),(0,.313,-.05,.024,.027)],ivory,28)
    loft([(0,-.204,.095,.105,.081),(0,-.14,.097,.113,.105),
          (0,-.084,.089,.147,.106),(0,-.043,.065,.146,.1)],shaded)
    loft([(0,-.258,.093,.074,.077),(0,-.237,.103,.119,.09),
          (0,-.202,.114,.125,.086),(0,-.188,.108,.103,.08)],ivory,18)
    ell(0,-.172,.163,.126,.055,.047,black)
    for s in signs:
        x=.105*s
        # The curved temple reaches behind the cheek.
        sweep((s*.139,-.04,-.045),(s*.102,-.225,.13),
              [(0,.037),(.62,.021),(1,.034)],shaded)
        ell(.154*s,-.045,.108,.066,.049,.067,ivory)
        ell(s*.09,-.101,.154,.047,.05,.05,ivory)
        ell(x,.035,.157,.088,.071,.047,rgb('2f181b'),20)
        ell(x,.036,.171,.075,.061,.041,black,20)
        ell(x,.026,.211,.029,.023,.009,spark)
        ell(x,.027,.221,.010,.015,.003,hot)
        # Angled brows, shaded lower orbital ridge and cheekbone.
        line([(s*.029,.024,.199),(s*.058,-.017,.19),(s*.11,-.03,.187),
              (s*.16,-.018,.17),(s*.187,.026,.136)],.012,shaded)
        sweep((s*.009,.078,.199),(s*.195,.13,.115),
              [(0,.02),(.24,.032),(.75,.027),(1,.014)],ivory)
        rod((s*.184,.115,.119),(s*.197,.033,.096),.018,ivory)
        for i in range(4):
            h=.045 if i!=2 else .057
            z=.216-.004*i*i
            box(s*(.015+.028*i),-.14-.002*i,z,.023,h,.039,ivory)
            box(s*(.014+.027*i),-.192-.002*i,z-.006,.022,.038,.036,shaded)
        plaque([(s*.004,-.002),(s*.014,.003),(s*.045,-.075),
                (s*.032,-.088),(s*.005,-.078)],.209,.011,black)
    # A forked, ember-lit fracture in the forehead.
    crack=[(-.069,.277,.074),(-.012,.224,.141),(-.046,.186,.166),(.003,.149,.185),(-.01,.094,.2)]
    line(crack,.009,wine)
    line([(-.046,.186,.166),(-.09,.176,.152),(-.127,.132,.149)],.005,rust)
    line([(x,y,z+.006) for x,y,z in crack],.004,spark)
    return build('drop_instakill',.002)

def ammo():
    collection('02   /   Max Ammo   •   Supply case')
    # Folded metal case, inset panels, two retaining straps, carrying handles.
    box(0,-.07,0,.634,.307,.36,shell)
    box(0,-.068,0,.644,.226,.368,blue)
    for y in (-.226,.078):
        box(0,y,0,.682,.04,.405,iron)
        box(0,y+.004,0,.684,.012,.407,azure)
    box(0,.098,0,.604,.012,.328,black)
    for s in signs:
        for i in range(3):
            box(s*.329,-.089+i*.041,0,.014,.013,.224,navy)
        line([(s*.334,.026,-.092),(s*.366,-.018,-.092),
              (s*.366,-.018,.092),(s*.334,.026,.092)],.013,silver)
        for f in signs:
            x=s*.229
            box(x,-.073,f*.19,.053,.31,.024,iron)
            box(x,.034,f*.209,.071,.098,.023,brass)
            box(x,.028,f*.223,.05,.052,.009,black)
            box(x,.035,f*.23,.041,.018,.014,gold)
            for y in (-.175,-.123,.067):
                rod((x,y,f*.211),(x,y,f*.225),.008,silver,n=8)
            box(s*.295,-.076,f*.19,.016,.25,.012,azure)
        # Two raised chevrons on each long face.
        box(0,-.062,s*.19,.296,.211,.016,coal)
        for k in range(2):
            h=.031-k*.083
            plaque([(-.121,h-.062),(0,h),(.121,h-.062),(.121,h-.101),
                    (0,h-.039),(-.121,h-.101)],s*.204,.01,ice)
    # Oversized brass cartridges read clearly from above.
    for j in range(2):
        for i in range(6):
            x=(i-2.5)*.094
            z=(j-.5)*.157
            y=.223+.018*math.cos(1.05*i+j*3)-.033*j
            a=(x,.099,z)
            b=(x,y,z)
            sweep(a,b,[(0,.04),(.7,.04),(.82,.029),(1,.029)],gold,14)
            rod((x,y-.01,z),(x,y,z),.031,brass,n=14)
            sweep(b,(x,y+.082,z),[(0,.026),(.27,.026),(.72,.018),(1,.005)],
                  rgb('be5e31'),14)
    return build('drop_maxammo',.005)

def sale():
    collection('03   /   Fire Sale   •   The burning ticket')
    # Die-cut brass sale tag. Nested enamel flame silhouettes share a wide base.
    flame=[(-.208,.005),(-.252,.119),(-.237,.226),(-.171,.157),
           (-.123,.21),(-.139,.326),(-.056,.272),(.006,.392),(.078,.291),
           (.092,.204),(.145,.245),(.174,.309),(.213,.228),(.194,.134),(.261,.178),
           (.242,.069),(.179,-.026)]
    plaque(flame,-.043,.073,red)
    for s in signs:
        plaque([(x*.89,y*.9-.008) for x,y in flame],-.043+s*.041,.016,orange)
        plaque([(x*.63,y*.7-.015) for x,y in flame],-.043+s*.052,.011,hot)
    outline=[(-.373,-.078),(-.23,-.261),(.278,-.261),(.322,-.217),(.322,-.141),
             (.292,-.111),(.292,-.05),(.322,-.021),(.322,.06),(.279,.104),(-.23,.104)]
    for scale,z,d,c in [(1,0,.103,brass),(.975,0,.111,gold),(.925,0,.119,wine),(.873,0,.122,red)]:
        plaque([(x*scale,(y+.08)*scale-.08) for x,y in outline],z,d,c)
    for s in signs:
        z=s*.074
        rod((-.232,-.08,z),(-.232,-.08,z+s*.003),.038,black,n=20)
        inset(-.232,-.08,z,.047,.047,.012,gold)
        for i in range(5):box(.226,-.2+i*.057,z,.009,.029,.011,gold)
        for x,y in [(-.077,-.026),(.116,-.136)]:
            inset(x,y,z,.049,.049,.017,ivory)
        plaque([(-.091,-.193),(-.04,-.193),(.13,.036),(.077,.036)],z,.026,ivory)
    for j in range(3):
        inset(-.265-j*.052,-.084-j*.036,.093 if j%2==0 else .109,.042,.024,.009,brass)
    return build('drop_firesale',.003)

for i,make in enumerate((skull,ammo,sale)):
    obj=make()
    obj.location=((i-1)*.99,0,.26)
    print(obj.name,len(obj.data.polygons),'faces')
bpy.ops.object.select_all(action='DESELECT')
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        view=area.spaces.active
        view.overlay.show_overlays=False
        view.region_3d.view_distance=2.34
        view.region_3d.view_location=(0,0,.32)
        view.region_3d.view_rotation=Vector((.18,-1,.27)).to_track_quat('Z','Y')
        view.shading.color_type='VERTEX'
        view.shading.show_cavity=True
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(kit.ROOT/'art/Zombie_Drops.blend'),compress=True)
