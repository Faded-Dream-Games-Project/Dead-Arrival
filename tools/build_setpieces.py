"""Blender 4.3. Static meshes with local origins for the runtime animations."""
import sys
from pathlib import Path
import bpy
from math import sin,cos,tau

sys.path.insert(0,str(Path(__file__).resolve().parent))
from build_scenery import box, pole, pipe, part, flush, label, ROOT, PROPS, sides
from build_scenery import iron, black, oak, brass, gold, ash, teal, bulb, ice, wine

cream=(202,190,154)
blue=(45,106,131)
steel=(170,188,198)
red=(182,49,28)
def save(name):
    flush()
    bpy.ops.export_scene.gltf(filepath=str(PROPS/'crew'/(name+'.glb')),export_materials='NONE',
            export_vertex_color='ACTIVE',export_all_vertex_colors=True,
            export_format='GLB',export_yup=True,export_animations=False)
    bpy.ops.wm.read_factory_settings(use_empty=True)

def carriage():
    # A two-ended electric car. Real gaps at all the windows for the ride.
    box(0,-.045,0,2.95,.19,9.52,iron)
    box(0,.068,0,2.86,.044,9.44,(75,80,74))
    box(0,2.59,0,3.04,.21,9.59,black)
    box(0,2.73,0,2.71,.12,9.48,slate)
    for k in [-3,0,3]:
        box(0,2.88,k,1.44,.17,1.58,iron)
        for i in range(-4,5):box(0,2.98,k+i*.14,1.24,.04,.055,ash)
    for side in sides:
        x=1.42*side
        box(x,2.34,0,.136,.37,9.41,cream)
        box(x*1.04,2.4,0,.068,.1,9.4,teal)
        box(.45*side,2.46,0,.17,.052,8.94,bulb)
        box(1.02*side,2.23,0,.039,.037,8.77,brass)
        for k in sides:
            for y,h,c in [(.48,.81,teal),(.22,.17,iron),(.38,.063,gold),(.827,.074,cream),(.954,.16,cream)]:
                box(x,y,2.825*k,.138,h,3.72,c)
            box(1.02*side,.32,2.4*k,.53,.45,2.58,iron)
            box(1.02*side,.561,2.4*k,.62,.14,2.61,wine)
            box(1.26*side,.852,2.4*k,.13,.52,2.61,wine)
            for z in [1.01,2.141,3.33,4.59]:
                box(x,1.58,z*k,.149,1.19,.131,cream)
                box(x,1.58,(z-.084)*k,.155,1.17,.026,black)
            for z in [1.16,3.67]:
                pipe(.893*side,.1,k*z,2.47,.026,brass)
                for j in range(3):
                    a=(z-j*.3)*k
                    pipe(1.02*side,2.07,a,2.26,.012,oak)
                    box(1.02*side,2.035,a,.042,.062,.141,brass)
            for j in range(5):box(x*1.06,.525+j*.038,3.99*k,.024,.016,.69,iron)
        box(1.425*side,.01,0,.44,.07,1.95,gold)
        # Driver windows, pilasters, destination blinds and headlamps.
        z=4.68*side
        box(0,.512,z,2.96,.98,.18,teal)
        box(0,.79,z*1.022,2.96,.12,.064,gold)
        box(0,2.275,z,2.96,.47,.18,cream)
        for x in [-1.34,0,1.34]:box(x,1.52,z,.17,1.06,.18,cream)
        box(0,2.275,z*1.023,1.96,.39,.066,black)
        label('NORTH  /  07',0,2.276,z*1.032,1.69,bulb,side)
        for x in [-1.12,1.12]:
            pole((x,.55,z),(x,.55,z*1.043),.19,black,n=16)
            pole((x,.55,z*1.043),(x,.55,z*1.047),.129,ice,n=16)
        box(0,.149,z*1.036,2.86,.23,.26,black)
        for i in range(-4,5):box(.226*i,.175,z*1.066,.15,.13,.043,brass)
    save('metro_car')
    # One sliding leaf, instanced in pairs.
    box(0,.579,0,.127,1.12,.96,teal)
    box(0,2.008,0,.127,.319,.96,cream)
    for side in sides:box(0,1.45,.421*side,.122,1,.118,cream)
    box(0,.88,0,.147,.13,.966,cream)
    box(0,.37,0,.143,.067,.96,gold)
    for x in sides:
        box(.078*x,.69,0,.058,.24,.055,brass)
        box(.078*x,.12,0,.045,.09,.91,iron)
    save('metro_leaf')

def handheld():
    # A painted aluminium can. The runtime shader colours its enamel stripe.
    for a,b,r,c in [(-.096,-.091,.045,steel),(-.091,-.083,.049,ash),(-.083,.082,.051,cream),
                    (.082,.092,.047,ash),(.092,.098,.045,steel),(.098,.099,.04,iron)]:
        pipe(0,a,0,b,r,c,n=32)
    for y in [-.062,.062]:pipe(0,y-.006,0,y+.006,.0516,brass,n=32)
    pipe(0,-.046,0,.046,.052,(9,245,16),n=32)
    box(.006,.102,.008,.021,.005,.041,steel)
    box(.006,.105,.017,.013,.005,.012,iron)
    for i in range(12):
        a=tau*i/12
        pipe(.052*sin(a),-.021,.052*cos(a),.021,.003,cream,n=6)
    for f in sides:
        pole((0,0,.05*f),(0,0,.054*f),.034,black,n=18)
        pole((0,0,.054*f),(0,0,.055*f),.031,gold,n=18)
        label('07',0,.001,.056*f,.048,black,f)
    save('soda')
    # Solid stylised prop, with a bright edge that reads during the quick animation.
    pole((0,-.153,0),(0,.015,0),.024,black,n=12)
    for j in range(6):pipe(0,-.144+j*.023,0,-.136+j*.023,.025,oak)
    box(0,.018,0,.116,.017,.047,brass)
    outline=[(-.036,.022),(.031,.022),(.032,.21),(.007,.322),(-.034,.216)]
    pts=[(x,y,z) for z in [-.009,.009] for x,y in outline]
    part(pts,[(4,3,2,1,0),(5,6,7,8,9)]+[(j,(j+1)%5,(j+1)%5+5,j+5) for j in range(5)],steel)
    for z in [-.0091,.0091]:
        part([(x,y,z) for x,y in [(-.02,.024),(.03,.024),(.031,.209),(.007,.308),(-.019,.201)]],
             [(0,1,2,3,4),(4,3,2,1,0)],slate)
        box(.001,.12,z,.007,.13,.002,brass)
    save('winter_knife')

slate=(57,75,90)
bpy.ops.wm.read_factory_settings(use_empty=True)
carriage()
handheld()
