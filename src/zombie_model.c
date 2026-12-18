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
    int count, outfit_loc, ice_loc;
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
    crew.near = LoadModel(YARD ".glb");
    if (!skinned(crew.near)) goto fallback;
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

    crew.ice_loc = -1;
    crew.outfit_loc = -1;
    crew.shader = LoadShader(YARD ".vs", YARD ".fs");
    if (IsShaderValid(crew.shader) && crew.shader.locs[SHADER_LOC_MATRIX_BONETRANSFORMS] >= 0)
    {
        surface(crew.near)->shader = crew.shader;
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

static void draw_pose(Vector3 pos, float yaw, Color tint, enum Clip clip, float progress, float crouch, int outfit, float ice)
{
    float distance2 = Vector3DistanceSqr(pos, g_camera.position);
    float cutoff = clip == FALL && progress >= 1.0f ? 3.5f : 8.0f;
    Model m = (crew.far.meshCount && distance2 > cutoff*cutoff) ? crew.far : crew.near;
    ModelAnimation anim = crew.clips[clip];
    float frame = progress*(anim.keyframeCount - 1);
    if (clip == TEAR_HIGH)
    {
        ModelAnimation low = crew.clips[TEAR_LOW];
        UpdateModelAnimationEx(m, anim, frame, low, progress*(low.keyframeCount - 1), crouch);
    }
    else UpdateModelAnimation(m, anim, frame);
    static const Vector3 sizes[] = {{1,1,1},{.93f,1,.96f},{1.09f,1,1.08f},{1.02f,1,.96f}};
    if (crew.ice_loc >= 0) SetShaderValue(crew.shader, crew.ice_loc, &ice, SHADER_UNIFORM_FLOAT);
    if (crew.outfit_loc >= 0) SetShaderValue(crew.shader, crew.outfit_loc, &outfit, SHADER_UNIFORM_INT);
    DrawModelEx(m, pos, (Vector3){ 0, 1, 0 }, yaw*RAD2DEG, sizes[outfit], tint);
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
    *progress=phase;
    *blend=crouch;
    *origin=pos;
    return clip;
}

bool zombie_model_draw(const Zombie *z, Color tint)
{
    if (!crew.ready) return false;
    float phase,crouch;
    Vector3 pos;
    enum Clip clip=live_clip(z,&phase,&crouch,&pos);
    if (z->state==ZSTATE_CHASE || z->state==ZSTATE_ATTACK) contact_shadow(pos,z->yaw,0);
    Color flash={255,120,110,255};
    draw_pose(pos, z->yaw, ColorLerp(tint, flash, z->hit_flash*0.7f), clip, phase, crouch, z->outfit,
              fmaxf(clampf(z->frozen_t/.21f,0,1), .48f*clampf(z->slow_t/.55f,0,1)));
    return true;
}

// Copy the interpolated live frame before the shared mesh is reused.
// Raylib stores model-space transforms for the entire hierarchy.
bool zombie_capture(const Zombie *z, Transform *pose)
{
    Model m=crew.near;
    if (!crew.ready || m.skeleton.boneCount!=JOINT_COUNT) return false;
    static const char *names[]={"Hips","Spine","Chest","Neck","Head",
        "Upper.R","Elbow.R","Wrist.R","Upper.L","Elbow.L","Wrist.L",
        "Thigh.R","Shin.R","Boot.R","Thigh.L","Shin.L","Boot.L"};
    for (int i=0;i<JOINT_COUNT;i++)
        if (strcmp(m.skeleton.bones[i].name,names[i])) return false;
    float phase,crouch;
    Vector3 origin;
    enum Clip clip=live_clip(z,&phase,&crouch,&origin);
    ModelAnimation anim=crew.clips[clip], low=crew.clips[TEAR_LOW];
    float frame=phase*(anim.keyframeCount-1);
    if (clip==TEAR_HIGH)
        UpdateModelAnimationEx(m,anim,frame,low,phase*(low.keyframeCount-1),crouch);
    else UpdateModelAnimation(m,anim,frame);

    Quaternion yaw=QuaternionFromAxisAngle((Vector3){0,1,0},z->yaw);
    for (int i=0;i<JOINT_COUNT;i++)
    {
        pose[i]=m.currentPose[i];
        pose[i].translation=Vector3Add(origin,Vector3RotateByQuaternion(pose[i].translation,yaw));
        pose[i].rotation=QuaternionMultiply(yaw,pose[i].rotation);
    }
    return true;
}

void zombie_draw_ragdoll(Transform *pose, int outfit, Color color)
{
    Model m=crew.far.meshCount ? crew.far : crew.near;
    ModelAnimation frame={.boneCount=JOINT_COUNT,.keyframeCount=1,.keyframePoses=&pose};
    UpdateModelAnimation(m,frame,0);
    float ice=0;
    if (crew.ice_loc>=0) SetShaderValue(crew.shader,crew.ice_loc,&ice,SHADER_UNIFORM_FLOAT);
    if (crew.outfit_loc>=0) SetShaderValue(crew.shader,crew.outfit_loc,&outfit,SHADER_UNIFORM_INT);
    DrawModel(m,Vector3Zero(),1,color);
}
