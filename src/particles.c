// particles.c - blood, sparks, tracers, muzzle flashes and wood debris
#include "game.h"
#include "rlgl.h"

#define MARK_LIMIT 256
typedef struct {
    int solid;
    Vector3 pos, normal;
    float age;
} BulletMark;
static BulletMark marks[MARK_LIMIT];
static int next_mark, mark_count;

void bullet_mark(RayCollision hit, int solid)
{
    if (!hit.hit || solid<0 || Vector3LengthSqr(hit.normal)<.5f) return;
    marks[next_mark]=(BulletMark){solid,Vector3Add(hit.point,Vector3Scale(hit.normal,.004f)),hit.normal,0};
    next_mark=(next_mark+1)%MARK_LIMIT;
    if (mark_count<MARK_LIMIT) ++mark_count;
}

// Irregular chipped rim and dark core, aligned with the actual hit plane.
// Batch all impacts and avoid consuming gameplay RNG for cosmetic detail.
static void draw_marks(void)
{
    rlBegin(RL_TRIANGLES);
    for (int i=0;i<mark_count;++i)
    {
        const BulletMark *m=&marks[i];
        if (m->solid<0 || Vector3DistanceSqr(g_camera.position,m->pos)>36*36) continue;
        Vector3 u=Vector3Normalize(Vector3Perpendicular(m->normal));
        Vector3 v=Vector3CrossProduct(m->normal,u);
        unsigned char alpha=(unsigned char)(255*clampf(24-m->age,0,1));
        Vector3 outer={0},inner={0};
        for (int j=0;j<=9;j++)
        {
            float a=2*PI*j/9+.37f*i;
            Vector3 radial=Vector3Add(Vector3Scale(u,cosf(a)),Vector3Scale(v,sinf(a)));
            Vector3 next=Vector3Add(m->pos,Vector3Scale(radial,.044f+.011f*sinf(31*i+4*a)));
            Vector3 core=Vector3Add(m->pos,Vector3Scale(radial,.023f+.003f*cosf(3*a)));
            if (j)
            {
                rlColor4ub(16,12,11,alpha);
                rlVertex3f(m->pos.x,m->pos.y,m->pos.z);
                rlVertex3f(inner.x,inner.y,inner.z);
                rlVertex3f(core.x,core.y,core.z);
                rlColor4ub(60,48,41,alpha);
                rlVertex3f(inner.x,inner.y,inner.z);
                rlColor4ub(175,151,121,alpha/2);
                rlVertex3f(outer.x,outer.y,outer.z);
                rlVertex3f(next.x,next.y,next.z);
                rlVertex3f(next.x,next.y,next.z);
                rlColor4ub(60,48,41,alpha);
                rlVertex3f(core.x,core.y,core.z);
                rlVertex3f(inner.x,inner.y,inner.z);
            }
            inner=core; outer=next;
        }
    }
    rlEnd();
}

static Particle g_particles[MAX_PARTICLES];

void particles_reset(void)
{
    memset(g_particles, 0, sizeof(g_particles));
    next_mark=mark_count=0;
}

static void spawn(ParticleKind kind, Vector3 pos, Vector3 vel,
                  float life, float size, Color color)
{
    for (int i = 0; i < MAX_PARTICLES; i++)
    {
        Particle *p = &g_particles[i];
        if (p->active) continue;
        p->active = true;
        p->kind = kind;
        p->pos = p->prev = pos;
        p->vel = vel;
        p->life = p->max_life = life;
        p->size = size;
        p->color = color;
        return;
    }
}

void particles_spawn_blood(Vector3 at, int n)
{
    for (int i = 0; i < n; i++)
    {
        Vector3 vel = { frand_range(-2.2f, 2.2f), frand_range(0.5f, 3.4f), frand_range(-2.2f, 2.2f) };
        Color c = (GetRandomValue(0, 1) == 0) ?
            (Color){ 130, 15, 15, 255 } : (Color){ 90, 10, 10, 255 };
        spawn(P_BLOOD, at, vel, frand_range(0.3f, 0.7f), frand_range(0.03f, 0.08f), c);
    }
}

void particles_head_burst(Vector3 center, Vector3 direction)
{
    // Distribute fragments over a sphere and bias the spray along the shot.
    // The short cloud fills the silhouette while the faster pieces scatter.
    for (int i=0;i<38;i++)
    {
        float y=1-(2*i+1)/38.f, r=sqrtf(1-y*y), a=i*2.399963f;
        Vector3 n={r*cosf(a),y,r*sinf(a)};
        Vector3 pos=Vector3Add(center,Vector3Scale(n,.058f));
        Vector3 v=Vector3Add(Vector3Scale(n,2.4f+.56f*(i%6)),Vector3Scale(direction,1.9f));
        v.y+=1.36f;
        Color c=i%7==0 ? (Color){202,163,126,255} :
                i%3==0 ? (Color){92,15,12,255} : (Color){165,21,17,255};
        spawn(P_SHARD,pos,v,.31f+.049f*(i%7),.018f+.008f*(i%5),c);
        if (i%3==0)
            spawn(P_MIST,pos,Vector3Scale(v,.38f),.18f+.017f*(i%5),.18f,(Color){128,8,7,164});
    }
}

void particles_frost(Vector3 center, int count)
{
    for (int i=0; i<count; ++i)
    {
        float a = frand_range(0,2*PI), speed = frand_range(.7f,3.8f);
        Vector3 v = {cosf(a)*speed,frand_range(-1,4),sinf(a)*speed};
        spawn(P_SPARK,center,v,frand_range(.16f,.48f),.034f,(Color){146,226,255,255});
        if ((i%3)==0) spawn(P_DEBRIS,center,v,.39f,.033f,(Color){191,239,254,255});
    }
}

void particles_spawn_sparks(Vector3 at, int n)
{
    for (int i = 0; i < n; i++)
    {
        Vector3 vel = { frand_range(-3.5f, 3.5f), frand_range(0.5f, 3.0f), frand_range(-3.5f, 3.5f) };
        spawn(P_SPARK, at, vel, frand_range(0.1f, 0.3f), 0.02f, (Color){ 255, 220, 140, 255 });
    }
}

void particles_spawn_tracer(Vector3 from, Vector3 to)
{
    Particle *p = NULL;
    for (int i = 0; i < MAX_PARTICLES; i++)
        if (!g_particles[i].active) { p = &g_particles[i]; break; }
    if (!p) return;
    p->active = true;
    p->kind = P_TRACER;
    p->prev = from;
    p->pos = to;
    p->life = p->max_life = 0.06f;
    p->size = 0.015f;
    p->color = (Color){ 255, 230, 160, 255 };
}

void particles_spawn_muzzle(Vector3 at)
{
    Vector3 vel = { 0, 0, 0 };
    spawn(P_MUZZLE, at, vel, 0.05f, 0.16f, (Color){ 255, 235, 170, 255 });
}

void particles_spawn_debris(Vector3 at, int n)
{
    for (int i = 0; i < n; i++)
    {
        Vector3 vel = { frand_range(-2.0f, 2.0f), frand_range(1.0f, 3.0f), frand_range(-2.0f, 2.0f) };
        spawn(P_DEBRIS, at, vel, frand_range(0.4f, 0.9f), frand_range(0.03f, 0.07f),
              (Color){ 120, 85, 50, 255 });
    }
}

void particles_update(float dt)
{
    for (int i=0;i<mark_count;i++)
    {
        BulletMark *m=&marks[i];
        if (m->solid<0) continue;
        m->age+=dt;
        BoundingBox box;
        if (m->age>=24 || (m->solid>=g.map.box_count && !map_solid(&g.map,m->solid,&box)))
            m->solid=-1; // opening doors and relocating chests take their marks
    }
    for (int i = 0; i < MAX_PARTICLES; i++)
    {
        Particle *p = &g_particles[i];
        if (!p->active) continue;
        p->life -= dt;
        if (p->life <= 0) { p->active = false; continue; }
        if (p->kind == P_TRACER || p->kind == P_MUZZLE) continue;

        p->prev = p->pos;
        p->vel.y -= 12.0f * dt;
        p->pos = Vector3Add(p->pos, Vector3Scale(p->vel, dt));
    }
}

void particles_draw(void)
{
    draw_marks();
    for (int i = 0; i < MAX_PARTICLES; i++)
    {
        Particle *p = &g_particles[i];
        if (!p->active) continue;
        float t = p->life / p->max_life;
        Color c = p->color;
        c.a = (unsigned char)(c.a * clampf(t, 0, 1));

        switch (p->kind)
        {
            case P_MIST:
                c.a=(unsigned char)(c.a*t);
                DrawSphereEx(p->pos,p->size*(1.55f-t),4,7,c);
                break;
            case P_SHARD:
            {
                float r=p->size*(.6f+.4f*t);
                rlPushMatrix();
                rlTranslatef(p->pos.x,p->pos.y,p->pos.z);
                rlRotatef(960*p->life+i*43,1,1,.4f);
                DrawCylinderEx((Vector3){0,-r,0},(Vector3){.5f*r,r,0},r*.84f,r*.22f,4,c);
                rlPopMatrix();
            } break;
            case P_TRACER:
            {
                Vector3 dir = Vector3Subtract(p->pos, p->prev);
                float len = Vector3Length(dir);
                if (len < 0.01f) break;
                DrawLine3D(p->prev, p->pos, c);
            } break;
            case P_MUZZLE:
            {
                DrawSphere(p->pos, p->size * (0.6f + 0.4f * t), c);
            } break;
            case P_SPARK:
            {
                DrawLine3D(p->pos, Vector3Add(p->pos, Vector3Scale(p->vel, 0.02f)), c);
            } break;
            default:
            {
                DrawCube(p->pos, p->size, p->size, p->size, c);
            } break;
        }
    }
}
