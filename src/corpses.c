// The same Yard 17 skeleton drives both the walking mesh and the solver.
// No per-death allocation or copy of the mesh.
#include "physics.h"

#define SOLVER_ITERATIONS 6
typedef struct Ragdoll {
    bool active, asleep, skinned;
    int outfit;
    DamageSkin skin;
    float age;
    Color tint;
    Transform rest[JOINT_COUNT];
    Point joint[JOINT_COUNT];
    float length[JOINT_COUNT];
    float brace[12];
} Ragdoll;

// Detached pieces keep their original textured mesh and joint angles.
// A short constrained chain tumbles independently of the living actor.
#define PART_LIMIT 24
typedef struct LoosePart {
    Transform pose[JOINT_COUNT];
    Point points[3];
    int group, outfit, root;
    float age;
} LoosePart;
static LoosePart parts[PART_LIMIT];
static int next_part;
static Ragdoll bodies[MAX_RAGDOLLS];
static int next_body, level=-1;
static double accumulator;
static const int parent[]={HIPS,HIPS,SPINE,CHEST,NECK,
    CHEST,ARM_R,ELBOW_R,CHEST,ARM_L,ELBOW_L,
    HIPS,THIGH_R,KNEE_R,HIPS,THIGH_L,KNEE_L};
static const float radii[]={.159f,.159f,.171f,.095f,.15f,
    .096f,.078f,.072f,.096f,.078f,.072f,
    .11f,.093f,.092f,.11f,.093f,.092f};
// Triangles hold the ribcage and pelvis together without making the
// shoulders, hips, elbows or knees rigid.
static const int braces[][2]={
    {HIPS,CHEST},{SPINE,NECK},{ARM_R,ARM_L},{THIGH_R,THIGH_L},
    {ARM_L,SPINE},{ARM_R,SPINE},{ARM_L,NECK},{ARM_R,NECK},
    {THIGH_R,CHEST},{THIGH_L,CHEST},{THIGH_R,ARM_L},{THIGH_L,ARM_R}
};

int corpses_level(void) { return level<0 ? g_tun.bodies_default_level : level; }
void corpses_set_level(int value) { level=clampi(value,0,6); }
int corpses_count(void)
{
    int n=0;
    for (int i=0;i<MAX_RAGDOLLS;i++) n+=bodies[i].active;
    return n;
}

void corpses_reset(void)
{
    memset(bodies,0,sizeof(bodies));
    memset(parts,0,sizeof parts);
    next_part=0;
    next_body=0;
    accumulator=0;
}

void corpse_impact(const Zombie *z, Vector3 at, Vector3 impulse, bool head)
{
    Ragdoll *body=&bodies[next_body];
    next_body=(next_body+1)%MAX_RAGDOLLS;
    *body=(Ragdoll){.active=true,.outfit=z->outfit,.tint=WHITE};
    if (z->runner) body->tint=(Color){255,184,167,255};
    if (z->frozen_t>0 || z->slow_t>0) body->tint=(Color){124,202,255,255};
    body->skinned=zombie_capture(z,body->rest);
    body->skin=z->skin;
    for (int i=0;i<JOINT_COUNT;i++)
    {
        Point *p=&body->joint[i];
        p->pos=body->rest[i].translation;
        body->length[i]=Vector3Distance(p->pos,body->rest[parent[i]].translation);
        float dist=Vector3DistanceSqr(p->pos,at);
        float gain=.26f+1.35f/(1+dist*14);
        if (head && i==HEAD) gain+=1.75f;
        Vector3 velocity=Vector3Scale(impulse,gain*IMPULSE_SCALE);
        velocity.x+=.22f*z->vel.x;
        velocity.z+=.22f*z->vel.z;
        p->prev=Vector3Subtract(p->pos,Vector3Scale(velocity,PHYSICS_STEP));
    }
    for (int i=0;i<12;i++)
        body->brace[i]=Vector3Distance(body->joint[braces[i][0]].pos,body->joint[braces[i][1]].pos);
}

void corpses_add(const Zombie *z)
{
    corpse_impact(z,Vector3Add(z->pos,(Vector3){0,1.2f,0}),(Vector3){0,0,.8f},false);
}

static void link_points(Point *a, Point *b, float target)
{
    Vector3 diff=Vector3Subtract(a->pos,b->pos);
    float d=Vector3Length(diff);
    if (d<.00001f) return;
    Vector3 delta=Vector3Scale(diff,(d-target)*.5f*JOINT_STIFFNESS/d);
    a->pos=Vector3Subtract(a->pos,delta);
    b->pos=Vector3Add(b->pos,delta);
}

// The cosine law bounds flexion by the shortest permitted end-to-end
// distance. Keep knees on the front and elbows on the back of their hinge.
static void limit_bend(Ragdoll *body,int tip,float cosine,Vector3 forward,float sign)
{
    int mid=parent[tip],root=parent[mid];
    Point *p=body->joint;
    float a=body->length[mid],b=body->length[tip];
    float min2=a*a+b*b+2*a*b*cosine;
    if (Vector3DistanceSqr(p[root].pos,p[tip].pos)<min2)
        link_points(&p[root],&p[tip],sqrtf(min2));
    if (sign==0) return;
    Vector3 line=Vector3Normalize(Vector3Subtract(p[tip].pos,p[root].pos));
    Vector3 axis=Vector3Subtract(forward,Vector3Scale(line,Vector3DotProduct(line,forward)));
    if (Vector3LengthSqr(axis)<.03f) return;
    axis=Vector3Scale(Vector3Normalize(axis),sign);
    float bend=Vector3DotProduct(axis,Vector3Subtract(p[mid].pos,p[root].pos));
    if (bend<0)
    {
        Vector3 fix=Vector3Scale(axis,-bend*.5f);
        p[mid].pos=Vector3Add(p[mid].pos,fix);
        p[tip].pos=Vector3Subtract(p[tip].pos,fix);
    }
}

static void simulate(Ragdoll *body)
{
    Point *p=body->joint;
    Surroundings walls;
    physics_nearby(&walls,p[HIPS].pos,2.1f);
    for (int i=0;i<JOINT_COUNT;i++) physics_advance(&p[i]);
    for (int pass=0;pass<SOLVER_ITERATIONS;pass++)
    {
        for (int i=1;i<JOINT_COUNT;i++) link_points(&p[i],&p[parent[i]],body->length[i]);
        for (int i=0;i<12;i++) link_points(&p[braces[i][0]],&p[braces[i][1]],body->brace[i]);
        Vector3 right=Vector3Subtract(p[THIGH_L].pos,p[THIGH_R].pos);
        Vector3 up=Vector3Subtract(p[NECK].pos,p[HIPS].pos);
        Vector3 front=Vector3Normalize(Vector3CrossProduct(right,up));
        limit_bend(body,HEAD,.5f,front,0);
        limit_bend(body,NECK,.77f,front,0);
        for (int side=0;side<=3;side+=3)
        {
            limit_bend(body,WRIST_R+side,-.77f,front,-1);
            limit_bend(body,BOOT_R+side,-.707f,front,1);
        }
        // Keep shoulder and hip anchors for the solver. Invisible extremities
        // must never prop up the visible remains.
        for (int i=0;i<JOINT_COUNT;i++)
            if (!(body->skin.missing & joint_group(i)))
                physics_contact(&p[i],&walls,radii[i]);
    }
    if (body->age>=SLEEP_TIME)
    {
        body->asleep=true;
        for (int i=0;i<JOINT_COUNT && body->age<SLEEP_TIME+1.5f;i++)
            if (Vector3DistanceSqr(p[i].pos,p[i].prev)>.00001f) body->asleep=false;
    }
}

void sever_part(const Zombie *z, const Transform *pose, int group, Vector3 direction)
{
    int root=ARM_R;
    while (root<JOINT_COUNT && joint_group(root)!=group) root+=3;
    if (root==JOINT_COUNT) return;
    LoosePart *part=&parts[next_part];
    next_part=(next_part+1)%PART_LIMIT;
    *part=(LoosePart){.group=group,.root=root,.outfit=z->outfit};
    memcpy(part->pose,pose,sizeof part->pose);
    for (int i=0;i<3;i++)
    {
        Point *p=&part->points[i];
        p->pos=pose[part->root+i].translation;
        Vector3 velocity=Vector3Scale(direction,1.9f+.77f*i);
        velocity.y+=2.4f-.55f*i;
        velocity.x+=sinf(z->anim_t+i)*.76f;
        p->prev=Vector3Subtract(p->pos,Vector3Scale(velocity,PHYSICS_STEP));
    }
}

static void simulate_part(LoosePart *part)
{
    if (!part->group) return;
    part->age+=PHYSICS_STEP;
    if (part->age>=(corpses_level() ? 5.f : 2.f)) { part->group=0; return; }
    if (part->age>2.5f) return;
    Point *p=part->points;
    Surroundings walls;
    physics_nearby(&walls,p[0].pos,1.35f);
    for (int i=0;i<3;i++) physics_advance(&p[i]);
    for (int pass=0;pass<4;pass++)
    {
        for (int i=0;i<3;i++)
        {
            int j=part->root+i;
            if (i) link_points(&p[i-1],&p[i],Vector3Distance(part->pose[j-1].translation,part->pose[j].translation));
            physics_contact(&p[i],&walls,radii[j]);
        }
    }
}

static float lifetime(void)
{
    // At retention zero show only the physical fall. Longer retention
    // increases time on the ground, never the active solver budget.
    return corpses_level()==0 ? SLEEP_TIME : CLEANUP_TIME+2*(corpses_level()-2);
}

void corpses_update(float dt)
{
    accumulator+=dt;
    while (accumulator>=PHYSICS_STEP)
    {
        accumulator-=PHYSICS_STEP;
        for (int i=0;i<PART_LIMIT;i++) simulate_part(&parts[i]);
        for (int i=0;i<MAX_RAGDOLLS;i++)
        {
            Ragdoll *b=&bodies[i];
            if (!b->active) continue;
            b->age+=PHYSICS_STEP;
            if (b->age>=lifetime()) { b->active=false; continue; }
            if (!b->asleep) simulate(b);
        }
    }
}

static Quaternion align_axis(Vector3 a,Vector3 b)
{
    a=Vector3Normalize(a);
    b=Vector3Normalize(b);
    if (Vector3DotProduct(a,b)<-.9999f)
        return QuaternionFromAxisAngle(Vector3Normalize(Vector3Perpendicular(a)),PI);
    return QuaternionFromVector3ToVector3(a,b);
}

static void draw_body(const Ragdoll *b)
{
    const Point *p=b->joint;
    Color tint=Fade(b->tint,clampf((lifetime()-b->age)/.7f,0,1));
    // Rotate each bone from its death-frame axis to the solved axis.
    // Terminal bones inherit the rotation of the preceding segment.
    Transform frame[JOINT_COUNT];
    static const int end[]={SPINE,CHEST,NECK,HEAD,HEAD,
        ELBOW_R,WRIST_R,WRIST_R,ELBOW_L,WRIST_L,WRIST_L,
        KNEE_R,BOOT_R,BOOT_R,KNEE_L,BOOT_L,BOOT_L};
    for (int i=0;i<JOINT_COUNT;i++)
    {
        int tip=end[i], root=parent[tip];
        Vector3 src=Vector3Subtract(b->rest[tip].translation,b->rest[root].translation);
        Vector3 dst=Vector3Subtract(p[tip].pos,p[root].pos);
        Quaternion q=align_axis(src,dst);
        if (i<=CHEST)
        {
            // Recover roll from the shoulders, projected perpendicular
            // to the spine, so a sideways fall does not twist the shirt.
            Vector3 axis=Vector3Normalize(dst);
            int l=i==HIPS ? THIGH_L : ARM_L;
            int r=l-3;
            Vector3 a=Vector3Subtract(b->rest[l].translation,b->rest[r].translation);
            a=Vector3RotateByQuaternion(a,q);
            Vector3 c=Vector3Subtract(p[l].pos,p[r].pos);
            a=Vector3Subtract(a,Vector3Scale(axis,Vector3DotProduct(a,axis)));
            c=Vector3Subtract(c,Vector3Scale(axis,Vector3DotProduct(c,axis)));
            q=QuaternionMultiply(align_axis(a,c),q);
        }
        frame[i]=b->rest[i];
        frame[i].translation=p[i].pos;
        frame[i].rotation=QuaternionMultiply(q,frame[i].rotation);
    }
    zombie_draw_ragdoll(frame,b->outfit,tint,&b->skin);
}

static void draw_part(const LoosePart *part)
{
    Transform frame[JOINT_COUNT];
    int root=part->root;
    Vector3 pos=part->points[0].pos;
    Vector3 src=Vector3Subtract(part->pose[root+1].translation,part->pose[root].translation);
    Quaternion spin=align_axis(src,Vector3Subtract(part->points[1].pos,pos));
    // Move the entire frame so vertices with shared weights at the cut
    // are not stretched back to the original impact location.
    for (int i=0;i<JOINT_COUNT;i++)
    {
        frame[i]=part->pose[i];
        Vector3 delta=Vector3Subtract(frame[i].translation,part->pose[root].translation);
        frame[i].translation=Vector3Add(pos,Vector3RotateByQuaternion(delta,spin));
        frame[i].rotation=QuaternionMultiply(spin,frame[i].rotation);
    }
    Quaternion bend=align_axis(Vector3Subtract(part->pose[root+2].translation,part->pose[root+1].translation),
                               Vector3Subtract(part->points[2].pos,part->points[1].pos));
    for (int i=1;i<=2;i++)
    {
        frame[root+i].translation=part->points[i].pos;
        frame[root+i].rotation=QuaternionMultiply(bend,part->pose[root+i].rotation);
    }
    float fade=((corpses_level() ? 5.f : 2.f)-part->age)*2;
    zombie_draw_part(frame,part->outfit,part->group,Fade(WHITE,clampf(fade,0,1)));
}

void corpses_draw(void)
{
    Vector3 look=Vector3Normalize(Vector3Subtract(g_camera.target,g_camera.position));
    for (int i=0;i<PART_LIMIT;i++)
        if (parts[i].group && Vector3DotProduct(look,Vector3Subtract(parts[i].points[0].pos,g_camera.position))>-.9f)
            draw_part(&parts[i]);
    for (int i=0;i<MAX_RAGDOLLS;i++)
    {
        Ragdoll *b=&bodies[i];
        if (!b->active) continue;
        Vector3 relative=Vector3Subtract(b->joint[HIPS].pos,g_camera.position);
        if (Vector3DotProduct(look,relative)>-1.6f) draw_body(b);
    }
}

bool corpses_test(void)
{
    corpses_reset();
    corpses_set_level(2);
    Zombie sample={.pos={0,0,40},.state=ZSTATE_CHASE,.anim_t=1};
    corpse_impact(&sample,(Vector3){0,1.66f,40},(Vector3){0,0,-1},true);
    Ragdoll *b=&bodies[0];
    if (!b->skinned || b->joint[HEAD].prev.z<=b->joint[HEAD].pos.z) return false;
    for (int i=0;i<480;i++) corpses_update(PHYSICS_STEP);
    if (!b->asleep || b->joint[HIPS].pos.y>.35f) return false;
    for (int i=0;i<JOINT_COUNT;i++)
    {
        Vector3 p=b->joint[i].pos;
        if (!isfinite(Vector3Length(p)) || p.y<radii[i]-.002f) return false;
        if (fabsf(Vector3Distance(p,b->joint[parent[i]].pos)-b->length[i])>.05f) return false;
    }
    corpses_update(CLEANUP_TIME);
    return !corpses_count();
}
