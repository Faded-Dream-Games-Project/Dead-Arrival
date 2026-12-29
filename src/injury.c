// Locomotion and hit volumes share the interpolated Yard 17 skeleton.
#include "physics.h"

float zombie_speed(const Zombie *z)
{
    int legs=z->skin.missing & BOTH_LEGS, arms=z->skin.missing & BOTH_ARMS;
    if (legs==BOTH_LEGS)
    {
        // A runner can still pull itself along as fast as this round's walker.
        if (z->runner) return fminf(1.9f+hard_zombie_speed_cap_add(),.9f+.06f*g.round);
        return z->speed*(arms==BOTH_ARMS ? .28f : arms ? .37f : .45f);
    }
    return z->speed*(legs ? .65f : 1)*(arms==BOTH_ARMS ? .84f : arms ? .92f : 1);
}

static void turn(Transform *t, Vector3 pivot, Quaternion q)
{
    t->translation=Vector3Add(pivot,Vector3RotateByQuaternion(Vector3Subtract(t->translation,pivot),q));
    t->rotation=QuaternionMultiply(q,t->rotation);
}

static void aim_bone(Transform *t, Vector3 old, Vector3 target)
{
    Quaternion q=QuaternionFromVector3ToVector3(Vector3Normalize(old),Vector3Normalize(target));
    t->rotation=QuaternionMultiply(q,t->rotation);
}

// Two-link arm solve. Keep the elbow out to the side and the wrist near
// the floor on the loaded stroke. Raise the hand on the return stroke.
static void pull_arm(Transform *p, int arm, float phase, float reach)
{
    float side=arm==ARM_R ? -1 : 1;
    Vector3 shoulder=p[arm].translation;
    Vector3 upper=Vector3Subtract(p[arm+1].translation,shoulder);
    Vector3 lower=Vector3Subtract(p[arm+2].translation,p[arm+1].translation);
    float a=Vector3Length(upper), b=Vector3Length(lower);
    float lift=fmaxf(0,cosf(phase));
    Vector3 goal={side*(.29f+.07f*lift),.086f+.125f*lift,
                  shoulder.z+.14f+.285f*sinf(phase)+reach};
    Vector3 axis=Vector3Normalize(Vector3Subtract(goal,shoulder));
    float d=clampf(Vector3Distance(goal,shoulder),fabsf(a-b)+.005f,a+b-.005f);
    float along=(d*d+a*a-b*b)/(2*d);
    Vector3 pole={side,-.28f,-.5f};
    pole=Vector3Normalize(Vector3Subtract(pole,Vector3Scale(axis,Vector3DotProduct(axis,pole))));
    Vector3 bent=Vector3Add(Vector3Scale(axis,along),Vector3Scale(pole,sqrtf(fmaxf(0,a*a-along*along))));
    Vector3 forearm=Vector3Subtract(Vector3Scale(axis,d),bent);
    aim_bone(&p[arm],upper,bent);
    aim_bone(&p[arm+1],lower,forearm);
    aim_bone(&p[arm+2],lower,forearm);
    p[arm+1].translation=Vector3Add(shoulder,bent);
    p[arm+2].translation=Vector3Add(p[arm+1].translation,forearm);
}

void zombie_pose_injury(const Zombie *z, Transform *pose)
{
    if (!z->skin.missing) return;
    float phase=z->anim_t;
    int arms=z->skin.missing&BOTH_ARMS, legs=z->skin.missing&BOTH_LEGS;
    float lean=arms==LOST_ARM_L ? .12f : arms==LOST_ARM_R ? -.12f : 0;
    float lunge=z->state==ZSTATE_ATTACK ? .5f+.5f*cosf(z->attack_cd*2*PI/ZOMBIE_ATTACK_CD) : 0;
    if (legs && legs!=BOTH_LEGS)
    {
        float side=legs==LOST_LEG_L ? 1 : -1;
        float hop=.5f+.5f*sinf(phase);
        lean+=side*(.08f+.16f*hop);
        int boot=side>0 ? BOOT_R : BOOT_L;
        float lift=.11f-pose[boot].translation.y+.085f*hop*hop;
        for (int j=0;j<JOINT_COUNT;j++) pose[j].translation.y+=lift;
    }
    if (arms || legs)
    {
        Quaternion sway=QuaternionFromEuler(arms==BOTH_ARMS ? .13f+.45f*lunge : 0,
                                            lean*sinf(phase),lean);
        for (int j=SPINE;j<THIGH_R;j++) turn(&pose[j],pose[HIPS].translation,sway);
    }
    // A hit kicks the shoulder back on the damaged side.
    float recoil=sinf(z->flinch*PI)*z->flinch_side;
    if (recoil!=0)
    {
        Quaternion kick=QuaternionFromEuler(-.15f*fabsf(recoil),.29f*recoil,-.14f*recoil);
        for (int j=CHEST;j<THIGH_R;j++) turn(&pose[j],pose[SPINE].translation,kick);
    }
    if (z->collapse<=0) return;
    // Rotate the spine around the hips, leaving the chin above the ground.
    // Remaining arms alternate. Without arms, the torso heaves forward.
    Transform p[JOINT_COUNT];
    memcpy(p,pose,sizeof p);
    float pulse=sinf(phase*(arms ? 1 : 2));
    float heave=arms==BOTH_ARMS ? .09f : .04f;
    Vector3 hip={.04f*cosf(phase),.175f,-.35f+heave*pulse+.12f*lunge};
    Vector3 base=p[HIPS].translation;
    Vector3 spine=Vector3Subtract(p[NECK].translation,base);
    Vector3 axis={.09f*sinf(phase),.33f+.09f*pulse+.19f*lunge,1};
    Quaternion q=QuaternionFromVector3ToVector3(Vector3Normalize(spine),Vector3Normalize(axis));
    for (int j=0;j<JOINT_COUNT;j++)
    {
        turn(&p[j],base,q);
        p[j].translation=Vector3Add(hip,Vector3Subtract(p[j].translation,base));
    }
    Quaternion chin=QuaternionFromEuler(-1.03f-.09f*pulse,0,0);
    turn(&p[HEAD],p[NECK].translation,chin);
    p[NECK].rotation=QuaternionMultiply(chin,p[NECK].rotation);
    if (!(arms&LOST_ARM_R)) pull_arm(p,ARM_R,phase,.16f*lunge);
    if (!(arms&LOST_ARM_L)) pull_arm(p,ARM_L,phase+PI,.16f*lunge);
    float t=z->collapse*z->collapse*(3-2*z->collapse);
    for (int j=0;j<JOINT_COUNT;j++)
    {
        pose[j].translation=Vector3Lerp(pose[j].translation,p[j].translation,t);
        pose[j].rotation=QuaternionSlerp(pose[j].rotation,p[j].rotation,t);
    }
}

// First intersection with a segment swept by a sphere. Test the rounded
// ends separately so nearly parallel rays and short bones remain hittable.
static float capsule(Ray ray, Vector3 a, Vector3 b, float r, float best)
{
    Vector3 v=Vector3Subtract(b,a), w=Vector3Subtract(ray.position,a);
    float length=Vector3Length(v);
    if (length>.0001f)
    {
        v=Vector3Scale(v,1/length);
        float u=Vector3DotProduct(v,ray.direction), h=Vector3DotProduct(v,w);
        float A=1-u*u, B=Vector3DotProduct(w,ray.direction)-h*u;
        float C=Vector3LengthSqr(w)-h*h-r*r, disc=B*B-A*C;
        if (A>.000001f && disc>=0)
        {
            float t=(-B-sqrtf(disc))/A;
            if (t>=0 && t<best && h+t*u>=0 && h+t*u<=length) best=t;
        }
    }
    for (int i=0;i<2;i++)
    {
        RayCollision c=GetRayCollisionSphere(ray,i ? b : a,r);
        if (c.hit && c.distance>=0 && c.distance<best) best=c.distance;
    }
    return best;
}

bool zombie_trace(const Zombie *z, Ray ray, float limit, ZombieHit *hit)
{
    // Reject distant misses before sampling the clip for each pellet.
    Vector3 c=Vector3Add(z->pos,(Vector3){0,.95f,0});
    Vector3 v=Vector3Subtract(c,ray.position);
    float t=clampf(Vector3DotProduct(v,ray.direction),0,limit);
    if (Vector3LengthSqr(Vector3Subtract(v,Vector3Scale(ray.direction,t)))>2.56f) return false;
    Transform p[JOINT_COUNT];
    zombie_capture(z,p);
    static const int tip[]={SPINE,CHEST,NECK,HEAD,HEAD,
        ELBOW_R,WRIST_R,WRIST_R,ELBOW_L,WRIST_L,WRIST_L,
        KNEE_R,BOOT_R,BOOT_R,KNEE_L,BOOT_L,BOOT_L};
    static const float radius[]={.168f,.17f,.169f,.087f,.151f,
        .092f,.079f,.088f,.092f,.079f,.088f,
        .103f,.087f,.101f,.103f,.087f,.101f};
    int bone=-1;
    for (int j=0;j<JOINT_COUNT;j++)
    {
        if (z->skin.missing & joint_group(j)) continue;
        Vector3 a=p[j].translation,b=p[tip[j]].translation;
        if (j==WRIST_R || j==WRIST_L)
            b=Vector3Add(a,Vector3Scale(Vector3Normalize(Vector3Subtract(a,p[j-1].translation)),.13f));
        if (j==BOOT_R || j==BOOT_L)
            b=Vector3Add(a,(Vector3){.13f*sinf(z->yaw),-.04f,.13f*cosf(z->yaw)});
        float dist=capsule(ray,a,b,radius[j],limit);
        if (dist<limit) { limit=dist; bone=j; }
    }
    if (bone<0) return false;
    *hit=(ZombieHit){.dist=limit,.head=bone==HEAD,.joint=bone};
    return true;
}
