// Fixed-step Verlet motion shared by joint particles and loose props.
#include "physics.h"

void physics_nearby(Surroundings *walls, Vector3 center, float extent)
{
    Vector3 r={extent,extent,extent};
    BoundingBox bounds={Vector3Subtract(center,r),Vector3Add(center,r)};
    walls->count=0;
    for (int i=0; i<map_solid_count(&g.map); ++i)
    {
        BoundingBox box;
        if (map_solid(&g.map,i,&box) && CheckCollisionBoxes(bounds,box))
            walls->boxes[walls->count++]=box;
    }
}

void physics_advance(Point *p)
{
    Vector3 v=Vector3Scale(Vector3Subtract(p->pos,p->prev),.996f);
    p->prev=p->pos;
    p->pos=Vector3Add(p->pos,v);
    p->pos.y-=PHYSICS_GRAVITY*PHYSICS_STEP*PHYSICS_STEP;
}

static Vector3 inside_normal(Vector3 x, BoundingBox b, float *distance)
{
    float gap[]={x.x-b.min.x,b.max.x-x.x,x.y-b.min.y,b.max.y-x.y,x.z-b.min.z,b.max.z-x.z};
    static const Vector3 normals[]={{-1,0,0},{1,0,0},{0,-1,0},{0,1,0},{0,0,-1},{0,0,1}};
    int side=0;
    for (int i=1;i<6;i++) if (gap[i]<gap[side]) side=i;
    *distance=-gap[side];
    return normals[side];
}

void physics_contact(Point *p, const Surroundings *walls, float radius)
{
    for (int i=0; i<walls->count; ++i)
    {
        BoundingBox b=walls->boxes[i];
        Vector3 delta=Vector3Subtract(p->pos,Vector3Clamp(p->pos,b.min,b.max));
        float d2=Vector3LengthSqr(delta);
        if (d2>=radius*radius) continue;
        float d=sqrtf(d2);
        Vector3 n=d>.00001f ? Vector3Scale(delta,1/d) : inside_normal(p->pos,b,&d);
        Vector3 v=Vector3Subtract(p->pos,p->prev);
        p->pos=Vector3Add(p->pos,Vector3Scale(n,radius-d));
        float vn=Vector3DotProduct(n,v);
        Vector3 tangent=Vector3Subtract(v,Vector3Scale(n,vn));
        float rebound=vn<-.006f ? -.23f*vn : fmaxf(vn,0);
        v=Vector3Add(Vector3Scale(tangent,n.y>.6f ? .82f : .96f),Vector3Scale(n,rebound));
        p->prev=Vector3Subtract(p->pos,v);
    }
}
