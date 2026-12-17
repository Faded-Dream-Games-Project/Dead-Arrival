"""Reassemble the game meshes as an editable Blender 4.3 transit study."""
from pathlib import Path
from math import atan2,pi
import sys
import bpy
from mathutils import Vector

ROOT=Path(__file__).resolve().parents[1]
sys.path.append(str(ROOT/'deps/blender-python'))
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene
sc.render.fps=24
sc.frame_start=1
sc.frame_end=62*24
sc.render.engine='BLENDER_WORKBENCH'
sc.display.shading.color_type='VERTEX'
sc.display.shading.show_cavity=True
sc.display.shading.background_type='WORLD'
bpy.context.preferences.filepaths.save_version=0

def group(name):
    value=bpy.data.collections.new(name)
    sc.collection.children.link(value)
    return value

def place(obj,folder):
    for col in list(obj.users_collection):
        col.objects.unlink(obj)
    folder.objects.link(obj)
    return obj

def load(name,folder):
    bpy.ops.object.select_all(action='DESELECT')
    bpy.ops.import_scene.gltf(filepath=str(ROOT/'assets/models'/(name+'.glb')))
    objects=list(bpy.context.selected_objects)
    for obj in objects:place(obj,folder)
    return objects[0]

architecture=group('01   /   Station fixtures')
floors=group('02   /   Station structure')
roofs=group('03   /   Roofs   •   reveal for interiors')
vehicles=group('04   /   Line 07   •   animated')
load('frozen_railroad',architecture)
# One object per collision volume. Palette colours stand in for the tiled
# textures, contact shading and snow that the game applies at runtime.
palette={'wall_brick':(100,62,47),'tile_subway':(134,157,161),'wall_stone':(97,100,103),
         'floor_stone':(144,136,121),'snow':(186,197,208),'pew_wood':(88,53,35),
         'crate_wood':(125,82,52),'track_bed':(43,48,53),'roof_stone':(60,70,72)}
def structure(name,x,y,z,w,h,d,rgb):
    bpy.ops.mesh.primitive_cube_add(size=1,location=(x,-z,y+h/2))
    b=place(bpy.context.object,roofs if name=='roof_stone' else floors)
    b.name=name.replace('_',' ').title()
    b.scale=w,d,h
    col=b.data.color_attributes.new(name='Tint',type='FLOAT_COLOR',domain='POINT')
    for v in col.data:v.color=(*[x/255 for x in rgb],1)
for row in (ROOT/'assets/maps/frozen_railroad.map').read_text().splitlines():
    if row.startswith('box = '):
        *dims,name=row.split()[2:]
        if name!='platform_guard':
            structure(name,*map(float,dims),palette.get(name,(90,94,96)))
    if row.startswith('perk = '):
        x,y,z,name=row.split()[2:]
        structure(name+' soda',float(x),float(y),float(z),.9,2,.6,(71,150,146))
roofs.hide_viewport=True

car=load('crew/metro_car',vehicles)
car.name='North Junction   /   service 07'
leaf=load('crew/metro_leaf',vehicles)
doors=[]
for side in [-1,1]:
    for k in [-1,1]:
        ob=leaf if not doors else leaf.copy()
        if doors:vehicles.objects.link(ob)
        ob.parent=car
        ob.name='Platform doors'
        ob.location.x=1.35*side
        doors.append((ob,k))
def smooth(t):
    t=min(1,max(0,t))
    return t*t*(3-2*t)
def turnout(t):
    return smooth((t-.21)/.58)
route=[0,-19,0,19,0]
for leg in range(4):
    start=1+372*leg
    sc.timeline_markers.new(['Central • A','Foundry','Central • B','Rime Basin'][leg],frame=start)
    for offset in range(0,373,3):
        frame=start+offset
        t=smooth((offset-192)/180)
        a,b=route[leg:leg+2]
        x=a+(b-a)*turnout(t)
        y=11+40*(t if a==0 else 1-t)
        dx=(b-a)*(turnout(t+.001)-turnout(t-.001))
        car.location=x,y,-3
        car.rotation_euler.z=atan2(-dx if a==0 else dx,.08)
        car.keyframe_insert(data_path='location',frame=frame)
        car.keyframe_insert(data_path='rotation_euler',frame=frame)
    for offset,f in [(0,0),(15,1),(177,1),(192,0),(372,0)]:
        for ob,k in doors:
            ob.location.y=k*(.488+.96*f)
            ob.keyframe_insert(data_path='location',frame=start+offset)
sc.frame_set(53)
bpy.ops.object.select_all(action='DESELECT')
bpy.context.view_layer.objects.active=car
car.select_set(True)
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        view=area.spaces.active
        view.overlay.show_overlays=False
        view.region_3d.view_distance=14.1
        view.region_3d.view_location=(0,11,-1.7)
        view.region_3d.view_rotation=Vector((.79,-.56,.37)).to_track_quat('Z','Y')
        view.shading.color_type='VERTEX'
        view.shading.show_cavity=True
bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'art/Last_Transfer.blend'),compress=True)
