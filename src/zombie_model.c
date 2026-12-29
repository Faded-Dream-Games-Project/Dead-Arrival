// One animated rail worker shared by the horde. The smaller mesh borrows
// the same texture and clips, so changing detail never resets the gait.
#include "physics.h"
#include "rlgl.h"

#define YARD ASSETS_DIR "/models/yard17"
#define MAX_JOINTS 32   // matches the vertex shader

enum Clip { WALK, RUN, REACH, IDLE, FALL, EMERGE, TEAR_HIGH, TEAR_LOW, CLIP_COUNT };
static struct {
    Model near, far;
    ModelAnimation *animations;
    int count, outfit_loc, ice_loc, sever_loc, wound_loc, points_loc, direction_loc;
    ModelAnimation clips[CLIP_COUNT];
    Shader shader;
    Texture2D atlas;
    bool ready;
} crew;

static bool skinned(Model m)
{
    return m.meshCount == 1 && IsModelValid(m) && m.skeleton.boneCount > 0 &&
           m.skeleton.boneCount <= MAX_JOINTS && m.boneMatrices &&
           m.meshes[0].boneWeights && m.meshes[0].boneIndices &&
           m.meshes[0].texcoords && m.meshes[0].normals;
}

static bool same_rig(Model a, Model b)
{
    if (!skinned(b) || a.skeleton.boneCount != b.skeleton.boneCount) return false;
    for (unsigned i = 0; i < a.skeleton.boneCount; i++)
    {
        BoneInfo x = a.skeleton.bones[i], y = b.skeleton.bones[i];
        if (x.parent != y.parent || strcmp(x.name, y.name)) return false;
    }
    return true;
}

static Material *surface(Model m) { return &m.materials[m.meshMaterial[0]]; }

void zombie_model_unload(void)
{
    // UnloadModel frees material map arrays but leaves shared textures
    // and shaders to the caller.
    if (crew.animations) UnloadModelAnimations(crew.animations, crew.count);
    if (crew.near.materials) UnloadModel(crew.near);
    if (crew.far.materials) UnloadModel(crew.far);
    if (crew.atlas.width > 1) UnloadTexture(crew.atlas);
    if (crew.shader.locs) UnloadShader(crew.shader);
    memset(&crew, 0, sizeof(crew));
}

void zombie_model_load(void)
{
    static const char *names[] = { "Stagger", "Sprint", "Lunge", "Idle", "Collapse", "Unearth", "TearHigh", "TearLow" };
    if (!FileExists(YARD ".glb")) goto fallback;
    // A failed embedded texture decode can leave an otherwise valid rig
    // with raylib's 1x1 white texture. Retry once before using the fallback.
    for (int attempt=0;attempt<2;attempt++)
    {
        crew.near = LoadModel(YARD ".glb");
        if (!skinned(crew.near) || surface(crew.near)->maps[MATERIAL_MAP_DIFFUSE].texture.width>1 ||
            attempt==1) break;
        UnloadModel(crew.near);
    }
    if (!skinned(crew.near) || crew.near.skeleton.boneCount!=JOINT_COUNT) goto fallback;
    static const char *joints[]={"Hips","Spine","Chest","Neck","Head",
        "Upper.R","Elbow.R","Wrist.R","Upper.L","Elbow.L","Wrist.L",
        "Thigh.R","Shin.R","Boot.R","Thigh.L","Shin.L","Boot.L"};
    for (int i=0;i<JOINT_COUNT;i++)
        if (strcmp(crew.near.skeleton.bones[i].name,joints[i])) goto fallback;
    crew.atlas = surface(crew.near)->maps[MATERIAL_MAP_DIFFUSE].texture;
    if (crew.atlas.width <= 1) goto fallback;
    GenTextureMipmaps(&crew.atlas);
    SetTextureFilter(crew.atlas, TEXTURE_FILTER_TRILINEAR);
    SetMaterialTexture(surface(crew.near), MATERIAL_MAP_DIFFUSE, crew.atlas);

    crew.animations = LoadModelAnimations(YARD ".glb", &crew.count);
    if (!crew.animations) goto fallback;
    for (int c = 0; c < CLIP_COUNT; c++)
    {
        for (int i = 0; i < crew.count; i++)
        {
            ModelAnimation clip = crew.animations[i];
            if (!strcmp(clip.name, names[c]) && IsModelAnimationValid(crew.near, clip))
                crew.clips[c] = clip;
        }
        if (crew.clips[c].keyframeCount < 2) goto fallback;
    }

    crew.sever_loc = -1;
    crew.ice_loc = -1;
    crew.outfit_loc = -1;
    crew.shader = LoadShader(YARD ".vs", YARD ".fs");
    if (IsShaderValid(crew.shader) && crew.shader.locs[SHADER_LOC_MATRIX_BONETRANSFORMS] >= 0)
    {
        surface(crew.near)->shader = crew.shader;
        crew.sever_loc = GetShaderLocation(crew.shader,"sever");
        crew.wound_loc = GetShaderLocation(crew.shader,"woundCount");
        crew.points_loc = GetShaderLocation(crew.shader,"impact[0]");
        crew.direction_loc = GetShaderLocation(crew.shader,"trajectory[0]");
        crew.ice_loc = GetShaderLocation(crew.shader, "ice");
        crew.outfit_loc = GetShaderLocation(crew.shader, "workwear");
    }
    // With no skinning shader raylib animates the mesh on the CPU.
    if (FileExists(YARD "_far.glb"))
    {
        crew.far = LoadModel(YARD "_far.glb");
        if (same_rig(crew.near, crew.far))
        {
            surface(crew.far)->shader = surface(crew.near)->shader;
            SetMaterialTexture(surface(crew.far), MATERIAL_MAP_DIFFUSE, crew.atlas);
        }
        else
        {
            UnloadModel(crew.far);
            crew.far = (Model){ 0 };
        }
    }
    crew.ready = true;
    TraceLog(LOG_INFO, "YARD 17: %d clips, %d triangles (distant %d)", crew.count,
             crew.near.meshes[0].triangleCount, crew.far.meshCount ? crew.far.meshes[0].triangleCount : 0);
    return;
fallback:
    TraceLog(LOG_WARNING, "YARD 17: missing or incomplete character, using original zombies");
    zombie_model_unload();
}

// A small contact shadow helps the boots read against flat, unlit floors.
static void contact_shadow(Vector3 pos, float yaw, float fall)
{
    float radius = 0.41f + 0.09f*fall;
    float length = 0.45f + 0.59f*fall;
    float offset = -0.07f - 0.33f*fall;
    rlPushMatrix();
    rlTranslatef(pos.x, pos.y + 0.008f, pos.z);
    rlRotatef(yaw*RAD2DEG, 0, 1, 0);
    rlBegin(RL_TRIANGLES);
    for (int i = 0; i < 16; i++)
    {
        float a = i*PI/8.0f, b = (i + 1)*PI/8.0f;
        rlColor4ub(8, 6, 8, 158);
        rlVertex3f(0, 0, offset);
        rlColor4ub(8, 6, 8, 0);
        rlVertex3f(radius*sinf(a), 0, offset + length*cosf(a));
        rlVertex3f(radius*sinf(b), 0, offset + length*cosf(b));
    }
    rlEnd();
    rlPopMatrix();
}

static enum Clip live_clip(const Zombie *z,float *progress,float *blend,Vector3 *origin)
{
    enum Clip clip = z->runner ? RUN : WALK;
    float crouch = 0;
    float phase = fmodf(z->anim_t/(2.0f*PI), 1.0f);
    if (z->state == ZSTATE_ATTACK)
    {
        clip = REACH;
        phase = fmodf(1.5f - z->attack_cd/ZOMBIE_ATTACK_CD, 1.0f);
    }
    else if (z->state == ZSTATE_RISING)
    {
        clip = EMERGE;
        phase = fminf(z->state_t/RISE_SECONDS, 1.0f);
    }
    else if (z->state == ZSTATE_AT_BARRIER && z->at_barrier >= 0)
    {
        const Barrier *b = &g.map.barriers[z->at_barrier];
        if (b->boards > 0)
        {
            clip = TEAR_HIGH;
            phase = b->tear_accum;
            crouch = (float)(BARRIER_MAX_BOARDS - b->boards)/(BARRIER_MAX_BOARDS - 1);
        }
    }
    else if (z->state == ZSTATE_FALLING)
        clip = IDLE;

    Vector3 pos = z->pos;
    if (clip == TEAR_HIGH)
    {
        // The hands meet the board at frame 33. Play recovery during
        // the start of the next cycle, gradually lowering the stance.
        crouch = fmaxf(0, crouch - .2f*clampf(1-phase*5,0,1));
        phase = fmodf(.82f + phase, 1);
        pos = Vector3Subtract(pos, Vector3Scale(barrier_outward(&g.map.barriers[z->at_barrier]),
                                               .14f*crouch));
    }
    // Use a stable base for the procedural pull cycle instead of the
    // running clip's alternating shoulders and bouncing pelvis.
    if (z->collapse>=1) { clip=IDLE; phase=0; }
    *progress=phase;
    *blend=crouch;
    *origin=pos;
    return clip;
}

static Transform sample(ModelAnimation anim, int j, float phase)
{
    float f=clampf(phase,0,1)*(anim.keyframeCount-1);
    int k=(int)f;
    Transform a=anim.keyframePoses[k][j];
    if (k+1>=anim.keyframeCount) return a;
    Transform b=anim.keyframePoses[k+1][j];
    a.translation=Vector3Lerp(a.translation,b.translation,f-k);
    a.rotation=QuaternionSlerp(a.rotation,b.rotation,f-k);
    a.scale=Vector3Lerp(a.scale,b.scale,f-k);
    return a;
}

// This is the single source of joint positions for aiming, drawing, loose
// parts and ragdolls. Sampling a ray must never upload a mesh to the GPU.
bool zombie_capture(const Zombie *z, Transform *pose)
{
    static const Vector3 sizes[]={{1,1,1},{.93f,1,.96f},{1.09f,1,1.08f},{1.02f,1,.96f}};
    float phase,crouch;
    Vector3 origin;
    enum Clip clip=live_clip(z,&phase,&crouch,&origin);
    if (crew.ready)
    {
        for (int i=0;i<JOINT_COUNT;i++)
        {
            pose[i]=sample(crew.clips[clip],i,phase);
            if (clip==TEAR_HIGH)
            {
                Transform low=sample(crew.clips[TEAR_LOW],i,phase);
                pose[i].translation=Vector3Lerp(pose[i].translation,low.translation,crouch);
                pose[i].rotation=QuaternionSlerp(pose[i].rotation,low.rotation,crouch);
            }
        }
    }
    else
    {
        static const Vector3 rest[]={
            {0,.97f,0},{0,1.14f,0},{0,1.38f,0},{0,1.54f,0},{0,1.71f,0},
            {-.2f,1.49f,0},{-.31f,1.18f,.15f},{-.32f,1.14f,.4f},
            {.2f,1.49f,0},{.31f,1.18f,.15f},{.32f,1.14f,.4f},
            {-.1f,.96f,0},{-.12f,.51f,.04f},{-.13f,.1f,0},
            {.1f,.96f,0},{.12f,.51f,.04f},{.13f,.1f,0}
        };
        for (int i=0;i<JOINT_COUNT;i++) pose[i]=(Transform){rest[i],QuaternionIdentity(),Vector3One()};
        pose[BOOT_R].translation.z+=.24f*sinf(z->anim_t);
        pose[BOOT_L].translation.z-=.24f*sinf(z->anim_t);
    }
    zombie_pose_injury(z,pose);
    Quaternion yaw=QuaternionFromAxisAngle((Vector3){0,1,0},z->yaw);
    for (int i=0;i<JOINT_COUNT;i++)
    {
        Vector3 p=Vector3Multiply(pose[i].translation,sizes[z->outfit]);
        pose[i].translation=Vector3Add(origin,Vector3RotateByQuaternion(p,yaw));
        pose[i].rotation=QuaternionMultiply(yaw,pose[i].rotation);
    }
    return crew.ready;
}

void zombie_mark(Zombie *z, const Transform *pose, int j, Vector3 hit, Vector3 direction)
{
    if (!crew.ready) return;
    Transform rest=crew.near.skeleton.bindPose[j];
    Quaternion q=QuaternionMultiply(rest.rotation,QuaternionInvert(pose[j].rotation));
    Vector3 v=Vector3Subtract(hit,pose[j].translation);
    int i=z->skin.next;
    z->skin.impact[i]=Vector3Add(rest.translation,Vector3RotateByQuaternion(v,q));
    z->skin.direction[i]=Vector3RotateByQuaternion(direction,q);
    z->skin.next=(i+1)%MAX_WOUNDS;
    if (z->skin.count<MAX_WOUNDS) z->skin.count++;
}

// Close the cut along the local shoulder, hip or neck axis. A short
// tapered rim follows the joint, including on the detached piece.
static void draw_cut(const Transform *pose, int i, bool loose, unsigned char alpha)
{
    static const int roots[]={ARM_R,ARM_L,THIGH_R,THIGH_L,NECK};
    int root=roots[i];
    Vector3 at=pose[root].translation;
    Vector3 axis=i<2 ? Vector3Subtract(at,pose[NECK].translation)
                     : Vector3Subtract(pose[root+1].translation,at);
    axis=Vector3Normalize(axis);
    // The leg mesh starts below the hip pivot, past the belt and trouser seam.
    float offset=i<2 ? (loose ? .008f : -.032f) : i==4 ? .048f : (loose ? .103f : .067f);
    at=Vector3Add(at,Vector3Scale(axis,offset));
    if (loose) axis=Vector3Negate(axis);
    Vector3 u=Vector3Normalize(Vector3Perpendicular(axis)),v=Vector3CrossProduct(axis,u);
    float radius=i<2 ? .083f : i==4 ? .065f : .092f;
    Vector3 mid=Vector3Add(at,Vector3Scale(axis,.019f)),prev={0},rim={0};
    rlBegin(RL_TRIANGLES);
    for (int j=0;j<=10;j++)
    {
        float a=j*PI/5;
        Vector3 r=Vector3Add(Vector3Scale(u,cosf(a)),Vector3Scale(v,sinf(a)));
        Vector3 edge=Vector3Add(at,Vector3Scale(r,radius));
        Vector3 lip=Vector3Add(mid,Vector3Scale(r,radius*(.73f+.12f*sinf(3*a))));
        if (j)
        {
            unsigned char red=(unsigned char)(86+27*r.y+14*cosf(4*a));
            rlColor4ub(41,10,9,alpha);
            rlVertex3f(mid.x,mid.y,mid.z);
            rlColor4ub(red,21,17,alpha);
            rlVertex3f(rim.x,rim.y,rim.z);
            rlVertex3f(lip.x,lip.y,lip.z);
            rlVertex3f(rim.x,rim.y,rim.z);
            rlColor4ub(red/2,13,11,alpha);
            rlVertex3f(prev.x,prev.y,prev.z);
            rlVertex3f(edge.x,edge.y,edge.z);
            rlVertex3f(edge.x,edge.y,edge.z);
            rlColor4ub(red,21,17,alpha);
            rlVertex3f(lip.x,lip.y,lip.z);
            rlVertex3f(rim.x,rim.y,rim.z);
        }
        prev=edge; rim=lip;
    }
    rlEnd();
}

static void draw_frame(Model m, Transform *pose, int outfit, Color color,
                       const DamageSkin *skin, float ice)
{
    if (!crew.ready || (skin->missing && crew.sever_loc<0))
    {
        static const int parent[]={HIPS,HIPS,SPINE,CHEST,NECK, CHEST,ARM_R,ELBOW_R,CHEST,ARM_L,ELBOW_L,
                                   HIPS,THIGH_R,KNEE_R,HIPS,THIGH_L,KNEE_L};
        for (int i=1;i<JOINT_COUNT;i++)
        {
            bool member=(abs(skin->missing)&joint_group(i))!=0;
            if (member!=(skin->missing<0)) continue;
            DrawCapsule(pose[parent[i]].translation,pose[i].translation,i<=HEAD?.14f:.08f,8,4,
                        ColorTint(color,(Color){107,117,107,255}));
        }
        return;
    }
    ModelAnimation frame={.boneCount=JOINT_COUNT,.keyframeCount=1,.keyframePoses=&pose};
    UpdateModelAnimation(m,frame,0);
    if (crew.ice_loc>=0) SetShaderValue(crew.shader,crew.ice_loc,&ice,SHADER_UNIFORM_FLOAT);
    if (crew.outfit_loc>=0) SetShaderValue(crew.shader,crew.outfit_loc,&outfit,SHADER_UNIFORM_INT);
    if (crew.sever_loc>=0)
    {
        SetShaderValue(crew.shader,crew.sever_loc,&skin->missing,SHADER_UNIFORM_INT);
        SetShaderValue(crew.shader,crew.wound_loc,&skin->count,SHADER_UNIFORM_INT);
        if (skin->count)
        {
            SetShaderValueV(crew.shader,crew.points_loc,skin->impact,SHADER_UNIFORM_VEC3,skin->count);
            SetShaderValueV(crew.shader,crew.direction_loc,skin->direction,SHADER_UNIFORM_VEC3,skin->count);
        }
    }
    DrawModel(m,Vector3Zero(),1,color);
    for (int i=0;i<5;i++)
        if (abs(skin->missing)&(1<<i)) draw_cut(pose,i,skin->missing<0,color.a);
}

bool zombie_model_draw(const Zombie *z, Color tint)
{
    Transform pose[JOINT_COUNT];
    zombie_capture(z,pose);
    if (z->state==ZSTATE_CHASE || z->state==ZSTATE_ATTACK)
        contact_shadow(z->pos,z->yaw,z->collapse*.48f);
    Model m=(crew.far.meshCount && Vector3DistanceSqr(z->pos,g_camera.position)>64) ? crew.far : crew.near;
    float ice=fmaxf(clampf(z->frozen_t/.21f,0,1),.48f*clampf(z->slow_t/.55f,0,1));
    draw_frame(m,pose,z->outfit,ColorLerp(tint,(Color){255,120,110,255},z->hit_flash*.7f),&z->skin,ice);
    return crew.ready;
}

void zombie_draw_ragdoll(Transform *pose, int outfit, Color color, const DamageSkin *skin)
{
    draw_frame(crew.far.meshCount ? crew.far : crew.near,pose,outfit,color,skin,0);
}

void zombie_draw_part(Transform *pose, int outfit, int group, Color color)
{
    DamageSkin skin={.missing=-group};
    draw_frame(crew.far.meshCount ? crew.far : crew.near,pose,outfit,color,&skin,0);
}
