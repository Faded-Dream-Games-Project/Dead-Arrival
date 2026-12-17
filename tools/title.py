"""Snow Drop title lettering, drawn and weathered in Blender's image buffer."""
from pathlib import Path
import bpy
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.append(str(ROOT / 'deps/blender-python'))
import numpy as np

# Outer contours and counters for tall, stencilled letterforms.
glyphs = {
    'D': [[(0,0),(68,0),(94,26),(94,150),(68,176),(0,176)],
          [(31,29),(53,29),(61,37),(61,138),(53,147),(31,147)]],
    'E': [[(0,0),(81,0),(81,29),(32,29),(32,70),(70,70),(70,98),
           (32,98),(32,147),(81,147),(81,176),(0,176)]],
    'A': [[(0,176),(23,0),(80,0),(104,176),(70,176),(65,140),(37,140),(33,176)],
          [(40,111),(51,25),(62,111)]],
    'R': [[(0,0),(72,0),(93,23),(93,87),(75,106),(99,176),(64,176),(45,111),
           (32,111),(32,176),(0,176)],[(32,28),(53,28),(61,35),(61,76),(54,82),(32,82)]],
    'I': [[(0,0),(33,0),(33,176),(0,176)]],
    'V': [[(0,0),(35,0),(52,135),(70,0),(103,0),(77,176),(25,176)]],
    'L': [[(0,0),(32,0),(32,147),(79,147),(79,176),(0,176)]]
}
h,w=176,1168
Y,X=np.mgrid[0:h,0:w]
mask=np.zeros((h,w),bool)
cursor=0
for char in 'DEAD ARRIVAL':
    if char==' ':
        cursor+=29
        continue
    for polygon in glyphs[char]:
        for (x,y),(xx,yy) in zip(polygon,polygon[1:]+polygon[:1]):
            if y!=yy:
                mask ^= ((y>Y)!=(yy>Y))&(X<cursor+x+(Y-y)*(xx-x)/(yy-y))
    cursor+=max(x for x,y in glyphs[char][0])+12
rng=np.random.default_rng(42)
wear=rng.random((h,w))+.58*rng.random((h//4,w//4))[Y//4,X//4]+.025*Y/h
for _ in range(307):
    x,y=rng.uniform(0,w),rng.uniform(0,h)
    length=rng.uniform(4,51)
    wear+=np.maximum(0,1.8-abs(Y-y+.36*(X-x)+rng.random((h,1))*.31))*np.maximum(0,1-abs(X-x)/length)
rgb=np.array([.88,.89,.83])[None,None,:]*(1-.25*wear[...,None])
rgba=np.ones((h,w,4),'f')
rgba[:,:,:3]=np.maximum(0,rgb)
rgba[:,:,3]=mask & (wear<1.53)
rgba[:,:,:3]*=rgba[:,:,3:]
img=bpy.data.images.new('Snow Drop',w,h,alpha=True,float_buffer=True)
img.pixels.foreach_set(np.ascontiguousarray(rgba[::-1]).ravel())
sc=bpy.context.scene
sc.view_settings.view_transform='Standard'
sc.render.image_settings.file_format='PNG'
sc.render.image_settings.color_mode='RGBA'
img.save_render(str(ROOT / 'assets/ui/wordmark.png'), scene=sc)
print(cursor-12,w)
