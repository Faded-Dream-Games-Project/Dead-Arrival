// North Junction character, gallery and first-person art. The same GLBs
// are used in the inventory preview and the world.
#include "game.h"
#include "rlgl.h"

// GLB mesh order is explicit in tools/armory/mesh.py. Rig positions are
// authored relative to the grip, in lateral, height, forward coordinates.
enum { FRAME, FEED, ACTION, TRIGGER, BARREL, EXTRA };
typedef struct {
    char kind[20];
    float sight,scale,travel;
    Vector3 support,feed,pivot;
} Rig;
static Rig rigs[MAX_WEAPONS];

static Vector3 local_point(Vector3 v) { return (Vector3){v.x*.001f,v.y*.001f,-v.z*.001f}; }
static void load_rigs(void)
{
    FILE *f=fopen(ASSETS_DIR "/models/crew/rigs.cfg","r");
    if (!f) return;
    char line[256],id[64];
    while (fgets(line,sizeof line,f))
    {
        Rig r={0};
        if (sscanf(line,"%63s %19s %f %f %f %f %f %f %f %f %f %f %f %f",id,r.kind,
            &r.sight,&r.scale,&r.support.x,&r.support.y,&r.support.z,&r.travel,
            &r.feed.x,&r.feed.y,&r.feed.z,&r.pivot.x,&r.pivot.y,&r.pivot.z)!=14) continue;
        int i=weapons_find(id);
        if (i<0) continue;
        r.feed=local_point(r.feed);
        r.support=local_point(r.support);
        r.pivot=local_point(r.pivot);
        r.travel*=.001f;
        r.sight*=.001f;
        rigs[i]=r;
    }
    fclose(f);
}

typedef struct {
    Model body, hem, glove[2], leg[2];
} Outfit;

typedef struct {
    Model car, leaf, can, blade, field[2];
    Model pickups[PU_COUNT];
    Outfit outfits[SURVIVOR_COUNT];
    Model props[MAX_WEAPONS];
    BoundingBox bounds[MAX_WEAPONS];
    int part[MAX_WEAPONS];
    Vector3 pivot[MAX_WEAPONS];
    Shader shader;
    int hand, eye, exposure, enamel, fade, sleeve, count;
} Crew;
static Crew kit;
static Outfit *worn(void) { return &kit.outfits[g_settings.survivor]; }
static float blend;
static int selected;
static float spin;
static bool rotating = true;

static Model load_piece(const char *id)
{
    char path[256];
    snprintf(path,sizeof(path),ASSETS_DIR "/models/crew/%s.glb",id);
    if (!FileExists(path)) return (Model){0};
    Model m=LoadModel(path);
    if (m.meshCount && kit.shader.id && kit.shader.id!=rlGetShaderIdDefault())
        for (int i=0;i<m.materialCount;i++) m.materials[i].shader=kit.shader;
    return m;
}

static Model outfit_piece(int i, const char *part)
{
    char id[64];
    if (i == WARDEN) return load_piece(part);
    snprintf(id, sizeof id, "%s_%s", survivor_id(i), part);
    return load_piece(id);
}

void crew_load(void)
{
    load_rigs();
    kit.shader=LoadShader(ASSETS_DIR "/shaders/crew.vs",ASSETS_DIR "/shaders/crew.fs");
    kit.hand=GetShaderLocation(kit.shader,"handPass");
    kit.sleeve=GetShaderLocation(kit.shader,"sleeve");
    kit.fade=GetShaderLocation(kit.shader,"fade");
    kit.enamel=GetShaderLocation(kit.shader,"enamel");
    kit.eye=GetShaderLocation(kit.shader,"eye");
    kit.exposure=GetShaderLocation(kit.shader,"exposure");
    kit.car=load_piece("metro_car");
    kit.leaf=load_piece("metro_leaf");
    kit.can=load_piece("soda");
    kit.blade=load_piece("winter_knife");
    kit.field[0]=load_piece("field_left");
    kit.field[1]=load_piece("field_right");
    kit.pickups[PU_INSTAKILL]=load_piece("drop_instakill");
    kit.pickups[PU_MAXAMMO]=load_piece("drop_maxammo");
    kit.pickups[PU_FIRE_SALE]=load_piece("drop_firesale");
    for (int i=0; i<SURVIVOR_COUNT; ++i)
    {
        Outfit *o = &kit.outfits[i];
        o->body = load_piece(survivor_id(i));
        o->hem = outfit_piece(i,"hem");
        o->glove[0] = outfit_piece(i,"glove_l");
        o->glove[1] = outfit_piece(i,"glove_r");
        o->leg[0] = outfit_piece(i,"leg_l");
        o->leg[1] = outfit_piece(i,"leg_r");
    }
    int loaded=0;
    for (int i=0;i<MAX_WEAPONS;i++)
    {
        const WeaponDef *d=weapons_get(i);
        if (!d) break;
        kit.props[i]=load_piece(d->id);
        kit.part[i]=-1;
        // Mesh order varies between exporters. Both pieces share one
        // origin, with the smaller Z span reserved for the movable art.
        if (rigs[i].scale && kit.props[i].meshCount>=EXTRA)
        {
            kit.part[i]=FEED;
            BoundingBox mag=GetMeshBoundingBox(kit.props[i].meshes[FEED]);
            kit.pivot[i]=Vector3Scale(Vector3Add(mag.min,mag.max),.5f);
        }
        else if (kit.props[i].meshCount==2)
        {
            BoundingBox a=GetMeshBoundingBox(kit.props[i].meshes[0]);
            BoundingBox b=GetMeshBoundingBox(kit.props[i].meshes[1]);
            int part=kit.part[i]=(a.max.z-a.min.z < b.max.z-b.min.z) ? 0 : 1;
            BoundingBox bb=part ? b : a;
            kit.pivot[i]=Vector3Scale(Vector3Add(bb.max,bb.min),.5f);
        }
        if (kit.props[i].meshCount)
        {
            kit.bounds[i]=GetModelBoundingBox(kit.props[i]);
            loaded++;
        }
        kit.count++;
    }
    TraceLog(LOG_INFO,"CREW: %d/%d inventory models, %d survivors",loaded,kit.count,SURVIVOR_COUNT);
}

static void release(Model m) { if (m.meshes) UnloadModel(m); }
void crew_unload(void)
{
    release(kit.field[0]); release(kit.field[1]);
    release(kit.car); release(kit.leaf); release(kit.can); release(kit.blade);
    for (int i=0;i<PU_COUNT;i++) release(kit.pickups[i]);
    for (int i=0; i<SURVIVOR_COUNT; ++i)
    {
        Outfit *o = &kit.outfits[i];
        release(o->body);
        release(o->hem);
        for (int j=0; j<2; ++j) { release(o->leg[j]); release(o->glove[j]); }
    }
    for (int i=0;i<kit.count;i++) release(kit.props[i]);
    if (kit.shader.locs) UnloadShader(kit.shader);
    kit=(Crew){0};
}

int crew_count(void) { return kit.count; }

static bool painted(Model m)
{
    if (!m.meshCount) return false;
    for (int i=0; i<m.meshCount; ++i)
        if (!m.meshes[i].colors || !m.meshes[i].vertexCount) return false;
    return true;
}

bool crew_ready(void)
{
    if (!painted(kit.field[0]) || !painted(kit.field[1])) return false;
    if (!painted(kit.car) || !painted(kit.leaf) || !painted(kit.can) || !painted(kit.blade)) return false;
    if (!kit.count || kit.eye < 0 || kit.exposure < 0) return false;
    for (int i=0;i<PU_COUNT;i++) if (!painted(kit.pickups[i])) return false;
    for (int i=0; i<SURVIVOR_COUNT; ++i)
    {
        Outfit *o = &kit.outfits[i];
        if (!painted(o->body) || !painted(o->hem)) return false;
        for (int j=0; j<2; ++j)
            if (!painted(o->leg[j]) || !painted(o->glove[j])) return false;
    }
    for (int i=0; i<kit.count; ++i)
        if (!painted(kit.props[i]) || kit.part[i]<0 || kit.fade<0 || kit.sleeve<0) return false;
    return true;
}

static void lighting(Vector3 eye,float value)
{
    if (kit.eye >= 0) SetShaderValue(kit.shader,kit.eye,&eye,SHADER_UNIFORM_VEC3);
    if (kit.exposure >= 0) SetShaderValue(kit.shader,kit.exposure,&value,SHADER_UNIFORM_FLOAT);
}

static void piece(Model model,Matrix pose)
{
    for (int i=0;i<model.meshCount;i++)
        DrawMesh(model.meshes[i],model.materials[model.meshMaterial[i]],pose);
}

static Matrix at(Matrix m, Vector3 p)
{
    return MatrixMultiply(m,MatrixTranslate(p.x,p.y,p.z));
}

static void inventory_model(int i,Matrix pose)
{
    Model m=kit.props[i];
    for (int j=0;j<m.meshCount;j++)
    {
        if (j==EXTRA && weapons_get(i)->dual) continue;
        if (j==EXTRA+7 && !strcmp(rigs[i].kind,"cylinder")) continue;
        if (j==FEED && (!strcmp(rigs[i].kind,"pump") || !strcmp(rigs[i].kind,"long_recoil"))) continue;
        DrawMesh(m.meshes[j],m.materials[m.meshMaterial[j]],pose);
    }
}

static void display_item(int i, Vector3 center, float yaw,float width)
{
    if (i<0 || i>=kit.count || !kit.props[i].meshCount) return;
    BoundingBox bb=kit.bounds[i];
    Vector3 pivot=Vector3Scale(Vector3Add(bb.max,bb.min),-.5f);
    float sc=width/fmaxf(.01f,bb.max.z-bb.min.z);
    Matrix pose=MatrixMultiply(MatrixTranslate(pivot.x,pivot.y,pivot.z),MatrixScale(sc,sc,sc));
    pose=MatrixMultiply(pose,MatrixRotateY(yaw));
    if (weapons_get(i)->dual)
    {
        for (int side=-1; side<=1; side+=2)
        {
            Vector3 offset={side*width*.235f,side*width*.108f,side*width*.065f};
            Matrix small=MatrixMultiply(MatrixScale(.62f,.62f,.62f),pose);
            inventory_model(i,at(small,Vector3Add(center,offset)));
        }
    }
    else inventory_model(i,at(pose,center));
}

void crew_offer(int i,Vector3 position,float width)
{
    lighting(g_camera.position,1.08f);
    display_item(i,position,-PI*.5f+.33f*sinf(g.time*1.7f),width);
}

void crew_pickup(PowerupKind kind,Vector3 pos,float age,float alpha)
{
    Vector3 to_eye=Vector3Subtract(g_camera.position,pos);
    float yaw=atan2f(to_eye.x,to_eye.z)+.34f*sinf(age*1.83f);
    float tilt=clampf(atan2f(to_eye.y,hypotf(to_eye.x,to_eye.z)),0,.72f);
    Matrix pose=MatrixMultiply(MatrixRotateX(-tilt),MatrixRotateY(yaw));
    if (kind==PU_FIRE_SALE) pose=MatrixMultiply(MatrixRotateZ(.16f),pose);
    lighting(g_camera.position,1.22f);
    float fade=1-alpha;
    SetShaderValue(kit.shader,kit.fade,&fade,SHADER_UNIFORM_FLOAT);
    piece(kit.pickups[kind],at(pose,pos));
    fade=0;
    SetShaderValue(kit.shader,kit.fade,&fade,SHADER_UNIFORM_FLOAT);
}

void crew_train(Vector3 pos,float yaw,float opened)
{
    Matrix pose=at(MatrixRotateY(yaw),pos);
    lighting(g_camera.position,1);
    piece(kit.car,pose);
    for (int s=-1;s<=1;s+=2)
        for (int leaf=-1;leaf<=1;leaf+=2)
        {
            Matrix slide=MatrixTranslate(s*1.35f,0,leaf*(.488f+.96f*opened));
            piece(kit.leaf,MatrixMultiply(slide,pose));
        }
}

void crew_draw_body(void)
{
    float angle=atan2f(-cosf(g_player.yaw),-sinf(g_player.yaw));
    Matrix orient=at(MatrixRotateY(angle),g_player.pos);
    lighting(g_camera.position,.91f);
    if (g.state==GS_DEAD)
    {
        Matrix fall=MatrixMultiply(MatrixRotateX(-PI*.5f),MatrixTranslate(0,.229f,.56f));
        piece(worn()->body,MatrixMultiply(fall,orient));
        return;
    }
    if (g_player.stance!=STANDING || g_player.pitch>-.41f || player_is_down() || g_player.collapsed) return;
    // A downward glance leans the head forward relative to the hips.
    float lean=.334f*clampf((-g_player.pitch-.41f)*1.6f,0,1);
    piece(worn()->hem,MatrixMultiply(MatrixTranslate(0,0,-lean),orient));
    float motion=clampf(Vector2Length((Vector2){g_player.vel.x,g_player.vel.z})*.26f,0,1);
    for (int i=0;i<2;i++)
    {
        float swing=(i?1:-1)*sinf(g_player.bob_t)*motion;
        Matrix stance=MatrixMultiply(MatrixTranslate(0,-.965f,0),MatrixRotateX(.285f*swing));
        stance=MatrixMultiply(stance,MatrixTranslate((i?1:-1)*.025f,.965f,-lean));
        piece(worn()->leg[i],MatrixMultiply(stance,orient));
    }
}

static float ramp(float a, float b, float t)
{
    float f=clampf((t-a)/(b-a),0,1);
    return f*f*(3-2*f);
}

static void soda(Matrix pose)
{
    const PerkDef *p=perks_get(g_player.drink_type);
    if (!p) return;
    Vector3 tint={p->glow.r/255.f,p->glow.g/255.f,p->glow.b/255.f};
    SetShaderValue(kit.shader,kit.enamel,&tint,SHADER_UNIFORM_VEC3);
    piece(kit.can,pose);
}

static Vector3 dispenser_pos(void)
{
    Vector3 p=g.map.perks[g_player.drink_machine].pos;
    float side=g_player.pos.z>=p.z ? 1 : -1;
    float t=DRINK_TIME-g_player.drink_t;
    p.y+=.97f-.29f*ramp(.04f,.26f,t);
    p.z+=side*(.35f+.105f*ramp(.18f,.33f,t));
    return p;
}

void crew_dispense(void)
{
    if (g_player.drink_t<=0 || DRINK_TIME-g_player.drink_t>=.34f) return;
    lighting(g_camera.position,1);
    Vector3 p=dispenser_pos();
    soda(at(MatrixIdentity(),p));
}

// A short sequence of poses in the foreground camera coordinates. Match the
// dispenser position on screen for the hand-off, even at a custom world FOV.
static void drink_pose(void)
{
    float t=DRINK_TIME-g_player.drink_t;
    Vector3 origin=dispenser_pos();
    Vector2 screen=GetWorldToScreen(origin,g_camera);
    float pixels=2*.66f*tanf(57*DEG2RAD*.5f)/GetScreenHeight();
    Vector3 start={clampf((screen.x-GetScreenWidth()*.5f)*pixels,-.4f,.42f),
                   clampf((GetScreenHeight()*.5f-screen.y)*pixels,-.305f,.16f),-.66f};
    float reach=ramp(.05f,.34f,t);
    float pull=ramp(.34f,.78f,t);
    float sip=ramp(.78f,1.12f,t)-ramp(1.25f,1.53f,t);
    float lower=ramp(1.39f,DRINK_TIME,t);
    Vector3 p=Vector3Lerp((Vector3){.32f,-.46f,-.4f},start,reach);
    p=Vector3Lerp(p,(Vector3){.147f,-.075f,-.46f},pull);
    p=Vector3Lerp(p,(Vector3){.043f,-.037f,-.241f},sip);
    p.y-=.43f*lower;
    float tilt=sip*(1.12f+.037f*sinf(t*30));
    Matrix pose=at(MatrixMultiply(MatrixRotateX(tilt),MatrixRotateZ(.16f*pull+.44f*sip)),p);
    piece(worn()->glove[1],MatrixMultiply(MatrixTranslate(.012f,.081f,0),pose));
    if (t>=.34f)
    {
        float depth=fmaxf(.48f,Vector3DotProduct(Vector3Subtract(origin,g_camera.position),
                           Vector3Normalize(Vector3Subtract(g_camera.target,g_camera.position))));
        float scale=lerpf(clampf(.66f*tanf(57*DEG2RAD*.5f)/(depth*tanf(g_camera.fovy*DEG2RAD*.5f)),.26f,1),
                          1,ramp(.34f,.65f,t));
        soda(MatrixMultiply(MatrixScale(scale,scale,scale),pose));
    }
}

static void slash_pose(void)
{
    float t=1-g_player.knife_t/KNIFE_CD;
    float rise=ramp(.02f,.26f,t), arc=ramp(.21f,.65f,t), fall=ramp(.63f,.99f,t);
    Vector3 p={.36f-.51f*arc+.4f*fall,-.5f+.408f*rise-.38f*fall,-.50f-.12f*sinf(arc*PI)};
    Matrix pose=MatrixMultiply(MatrixRotateX(-.49f),MatrixRotateZ(-.25f+1.66f*arc-.47f*fall));
    pose=at(MatrixMultiply(pose,MatrixRotateY(.22f-.56f*arc)),p);
    piece(kit.blade,pose);
    // Keep the cuff leading back towards the lower edge of the frame.
    Matrix hand=MatrixMultiply(MatrixTranslate(0,.035f,.002f),MatrixRotateZ(.51f*arc));
    piece(worn()->glove[1],at(hand,p));
}


#define FOREGROUND_FOV 57.f

static Matrix item_pose(const WeaponSlot *s,ReloadPose cycle,float conceal)
{
    const WeaponDef *def=weapons_get(s->def);
    bool compact=def->cls==WCLASS_PISTOL;
    float dip=clampf(s->switch_t/.35f,0,1);
    float kick=clampf(g_player.recoil,0,.115f);
    const Rig *r=&rigs[s->def];
    if (r->scale)
    {
        // The local line (0, sight, z) projects exactly onto the hitscan
        // centre. ADS suppresses sway and model kick, the camera already kicks.
        float rest=1-blend;
        float weight=cycle.weight;
        float gait=clampf(hypotf(g_player.vel.x,g_player.vel.z)/4,0,1)*rest;
        float x=(compact?.154f:.182f)*rest+.011f*gait*sinf(g_player.bob_t);
        float y=lerpf(compact?-.108f:-.134f,-r->sight*r->scale,blend);
        y+=.008f*gait*cosf(2*g_player.bob_t)-dip*.16f-.59f*conceal;
        float z=lerpf(compact?-.388f:-.427f,compact?-.306f:-.345f,blend);
        float pitch=rest*(.143f+kick*1.1f)+cycle.pitch*.65f;
        float yaw=rest*(compact?.29f:.235f)+cycle.yaw*.82f+.18f*weight;
        float roll=cycle.roll*1.14f-.35f*dip+rest*g_player.lean;
        if (!strcmp(r->kind,"side")) roll*=.44f;
        if (!strcmp(r->kind,"capacitor")) roll=.09f*weight;
        if (!strcmp(r->kind,"rail")) roll=.09f*weight;
        if (!strcmp(r->kind,"pump")) roll=.96f*weight;
        if (!strcmp(r->kind,"long_recoil")) roll=.82f*weight;
        x+=cycle.shift.x*.54f-.026f*weight;
        y+=cycle.shift.y*.45f+weight*(compact?.106f:.042f);
        z+=cycle.shift.z*.92f+rest*kick*.47f;
        if (!strcmp(r->kind,"cylinder"))
        {
            yaw-=.52f*weight;
            roll-=.44f*weight;
            x+=.037f*weight;
        }
        if (!strcmp(r->kind,"break") && s->reload_t>0)
        {
            float t=reload_progress(s);
            float flick=ramp(0,.145f,t)-ramp(.82f,.978f,t);
            pitch=lerpf(pitch,.087f,flick)+.27f*(ramp(.03f,.084f,t)-ramp(.086f,.21f,t))
                  +.22f*(ramp(.823f,.91f,t)-ramp(.91f,1,t));
            yaw=lerpf(yaw,.52f,flick);
            roll=lerpf(roll,-.29f,flick);
            x=lerpf(x,.115f,flick);
            y=lerpf(y,-.098f,flick);
            z=lerpf(z,-.53f,flick);
        }
        Matrix m=MatrixMultiply(MatrixScale(r->scale,r->scale,r->scale),MatrixRotateX(pitch));
        m=MatrixMultiply(m,MatrixRotateZ(roll));
        return at(MatrixMultiply(m,MatrixRotateY(yaw)),(Vector3){x,y,z});
    }
    if (def->dual) kick=0; // the firing hand kicks independently
    float walk=clampf(Vector2Length((Vector2){g_player.vel.x,g_player.vel.z})/4,0,1);
    float sway=walk*(1-.83f*blend);
    float x=lerpf(compact?.18f:.226f,def->dual?.113f:.016f,blend)+sinf(g_player.bob_t)*.011f*sway;
    float y=lerpf(compact?-.097f:-.15f,def->cls==WCLASS_SNIPER?-.204f:-.143f,blend)-dip*.136f+.012f*sway*cosf(g_player.bob_t*2)
            +.003f*sinf(g.time*1.75f)-.59f*conceal;
    float z=lerpf(compact?-.557f:-.642f,-.617f,blend)+kick*.62f;
    float yaw=lerpf(.183f,0,blend)+.31f*dip+cycle.yaw;
    Matrix pose=MatrixMultiply(MatrixRotateX(.093f+kick*.92f+cycle.pitch),MatrixRotateZ(-.32f*dip+cycle.roll+g_player.lean*(1-blend)));
    pose=at(MatrixMultiply(pose,MatrixRotateY(yaw)),Vector3Add((Vector3){x,y,z},cycle.shift));
    return pose;
}

// World effects have to land at the projected joint in the foreground
// camera even when the player's world field of view is changing.
static Vector3 world_from_view(Vector3 local)
{
    Vector3 look=Vector3Normalize(Vector3Subtract(g_camera.target,g_camera.position));
    Vector3 side=Vector3Normalize(Vector3CrossProduct(look,g_camera.up));
    Vector3 up=Vector3CrossProduct(side,look);
    float depth=-local.z*tanf(FOREGROUND_FOV*.5f*DEG2RAD)/tanf(fmaxf(g_camera.fovy,1)*.5f*DEG2RAD);
    Vector3 delta=Vector3Add(Vector3Scale(side,local.x),Vector3Scale(up,local.y));
    return Vector3Add(g_camera.position,Vector3Add(delta,Vector3Scale(look,depth)));
}

Vector3 crew_part_origin(const WeaponSlot *s, bool left)
{
    if (s->def<0 || s->def>=kit.count) return g_camera.position;
    Vector3 local=Vector3Transform(kit.pivot[s->def],item_pose(s,reload_pose(s),0));
    if (left) local.x=-local.x;
    return world_from_view(local);
}

static void moving_piece(int idx,Matrix rotation,Vector3 position)
{
    Model model=kit.props[idx];
    Vector3 p=kit.pivot[idx];
    int i=kit.part[idx];
    Matrix centered=MatrixMultiply(MatrixTranslate(-p.x,-p.y,-p.z),rotation);
    DrawMesh(model.meshes[i],model.materials[model.meshMaterial[i]],at(centered,position));
}

void crew_draw_drop(int idx,Vector3 position,float spin,float alpha)
{
    if (idx<0 || idx>=kit.count || kit.part[idx]<0) return;
    lighting(g_camera.position,hard_mode()?(.61f*hardflash_brightness()):1);
    float fade=1-alpha;
    SetShaderValue(kit.shader,kit.fade,&fade,SHADER_UNIFORM_FLOAT);
    moving_piece(idx,MatrixRotateXYZ((Vector3){spin*.8f,spin*.46f,spin}),position);
    fade=0;
    SetShaderValue(kit.shader,kit.fade,&fade,SHADER_UNIFORM_FLOAT);
}

// A wide foreground pose can expose the end of a sleeve, especially
// on ultrawide displays. Keep the elbow below the edge of the frame.
static Matrix hinge(Vector3 pivot, Matrix turn);
static void joint(Model model,int j,Matrix local,Matrix root);
static void field_hand(int side,Matrix pose,float weight,float tension)
{
    Vector3 elbow=side ? (Vector3){.228f,-.314f,.348f} : (Vector3){-.418f,-.287f,.429f};
    Vector3 end=Vector3Transform(elbow,pose);
    Vector3 offset={0,fminf(0,end.z*.544f-.125f-end.y)*weight,0};
    if (offset.y<0)
    {
        Matrix inv=MatrixInvert(pose);
        inv.m12=inv.m13=inv.m14=0;
        Vector3 local=Vector3Transform(offset,inv);
        Vector4 pull={local.x,local.y,local.z,side ? 1 : -1};
        SetShaderValue(kit.shader,kit.sleeve,&pull,SHADER_UNIFORM_VEC4);
    }
    int hand=g_settings.survivor+1;
    SetShaderValue(kit.shader,kit.hand,&hand,SHADER_UNIFORM_INT);
    Model glove=kit.field[side];
    if (glove.meshCount==3)
    {
        joint(glove,0,MatrixIdentity(),pose);
        joint(glove,1,MatrixIdentity(),pose);
        Matrix curl=side ? hinge((Vector3){.054f,-.062f,0},MatrixRotateY(tension*.135f)) :
                         hinge((Vector3){-.060f,-.064f,0},MatrixRotateZ(-.22f*tension));
        joint(glove,2,curl,pose);
    }
    else piece(worn()->glove[side],pose);
    hand=0;
    SetShaderValue(kit.shader,kit.hand,&hand,SHADER_UNIFORM_INT);
    if (offset.y<0)
    {
        Vector4 reset={0};
        SetShaderValue(kit.shader,kit.sleeve,&reset,SHADER_UNIFORM_VEC4);
    }
}

static void draw_glove(int side,Matrix pose,float weight)
{
    field_hand(side,pose,weight,0);
}

static Matrix hinge(Vector3 pivot, Matrix turn)
{
    return at(MatrixMultiply(MatrixTranslate(-pivot.x,-pivot.y,-pivot.z),turn),pivot);
}

static void joint(Model model,int j,Matrix local,Matrix root)
{
    if (j>=model.meshCount) return;
    DrawMesh(model.meshes[j],model.materials[model.meshMaterial[j]],MatrixMultiply(local,root));
}

static Matrix hand_pose(Matrix root,Vector3 handle,float scale)
{
    Matrix size=MatrixScale(scale,scale,scale);
    return MatrixMultiply(at(size,handle),root);
}

static Matrix paired_pose(const WeaponSlot *s,int hand,float present,float lower,float conceal,float cycle)
{
    const Rig *r=&rigs[s->def];
    float side=hand ? -1 : 1;
    float ads=hand ? 0 : blend;
    Vector3 p={side*(.205f-.023f*lower)*(1-ads),
        lerpf(-.104f,-r->sight*r->scale,ads)-lower*.106f-.58f*conceal,
        lerpf(-.423f,-.328f,ads)-.108f*lower};
    p.y-=.16f*clampf(s->switch_t/.3f,0,1);
    if (hand) p.y-=.042f*blend;
    p.y+=present*(.159f-.04f*lower);
    p.z-=present*.078f;
    Matrix root=MatrixScale(side*r->scale,r->scale,r->scale);
    root=MatrixMultiply(root,MatrixRotateX((.12f+.107f*cycle)*(1-ads)*(1-lower)));
    root=MatrixMultiply(root,MatrixRotateY(side*(.347f+.47f*present)*(1-ads)*(1-lower)));
    root=at(MatrixMultiply(root,MatrixRotateZ(side*(-.081f+lower*.081f)*(1-ads))),p);
    return root;
}

Vector3 crew_muzzle(const WeaponSlot *s,bool left)
{
    int i=s->def;
    if (i<0 || i>=kit.count || !rigs[i].scale)
        return world_from_view((Vector3){left?-.16f:.16f,-.12f,-.85f});
    blend=ramp(0,1,g_player.aim_blend);
    Matrix pose=weapons_get(i)->dual ? paired_pose(s,left,0,0,0,0) :
                                      item_pose(s,(ReloadPose){0},0);
    Vector3 muzzle={0,0,kit.bounds[i].min.z-.009f};
    if (!strcmp(rigs[i].kind,"break")) muzzle.x=s->ammo%2 ? -.015f : .015f;
    if (!strcmp(rigs[i].kind,"rotary")) muzzle.y=.039f;
    if (!strcmp(rigs[i].kind,"slide") || weapons_get(i)->dual) muzzle.y=.005f;
    return world_from_view(Vector3Transform(muzzle,pose));
}

// One hand always covers the other. Each grip meets its own upright spare
// in the belt carrier, so neither magazine has to hover in mid-air.
static void paired_pistols(const WeaponSlot *s,float conceal)
{
    const Rig *r=&rigs[s->def];
    Model m=kit.props[s->def];
    float t=reload_progress(s);
    float elapsed=weapon_cooldown_time(s)-s->cooldown;
    for (int hand=0; hand<2; hand++)
    {
        float side=hand ? -1 : 1;
        float seat=hand ? .805f : .415f;
        bool exchange=s->reload_count>hand;
        float lower=exchange ? ramp(seat-.286f,seat,t)-ramp(seat,seat+.152f,t) : 0;
        float toss=exchange ? ramp(seat-.343f,seat-.188f,t) : 0;
        float cycle=hand!=(s->ammo%2) && s->cooldown>0 && !s->switch_t ?
                    ramp(0,.026f,elapsed)-ramp(.027f,.12f,elapsed) : 0;
        bool empty=(s->reload_t>0 ? s->reload_start : s->ammo)<(hand ? 1 : 2);
        float lock=empty ? 1-ramp(seat+.017f,seat+.091f,t) : 0;
        float present=exchange ? ramp(fmaxf(0,seat-.444f),seat-.31f,t)-ramp(seat+.054f,seat+.186f,t) : 0;
        Matrix root=paired_pose(s,hand,present,lower,conceal,cycle);
        if (hand) rlSetCullFace(RL_CULL_FACE_FRONT);
        joint(m,FRAME,MatrixIdentity(),root);
        joint(m,ACTION,MatrixTranslate(0,0,r->travel*fmaxf(cycle,lock)),root);
        joint(m,BARREL,MatrixTranslate(0,0,.005f*cycle),root);
        joint(m,TRIGGER,hinge((Vector3){0,-.02f,-.03f},MatrixRotateX(-cycle*.29f)),root);
        if (!exchange || t>=seat) joint(m,FEED,MatrixIdentity(),root);
        else if (toss<1) joint(m,FEED,MatrixTranslate(0,-.51f*toss,.13f*toss),root);
        if (exchange && lower>0)
        {
            Matrix belt=at(MatrixScale(side*r->scale,r->scale,r->scale),
                           (Vector3){side*.182f,-.091f-.30f*(1-ramp(.07f,.88f,lower)),-.609f});
            if (t<seat) joint(m,FEED,MatrixIdentity(),belt);
            joint(m,EXTRA,MatrixIdentity(),belt);
        }
        field_hand(1,hand_pose(root,(Vector3){0,-.008f,0},.69f),1,cycle);
        if (hand) rlSetCullFace(RL_CULL_FACE_BACK);
    }
}

static void articulated(const WeaponSlot *s,Matrix root,ReloadPose cycle)
{
    int idx=s->def;
    const Rig *r=&rigs[idx];
    Model model=kit.props[idx];
    const WeaponDef *d=weapons_get(idx);
    float t=reload_progress(s);
    float dt=weapon_cooldown_time(s)-s->cooldown;
    float shot=s->cooldown>0 && s->switch_t<=0 ? ramp(0,.026f,dt)*(1-ramp(.028f,.105f,dt)) : 0;
    float seat=s->reload_count ? reload_seat(s,0) : .7f;
    float reach=ramp(.02f,.15f,t)-ramp(seat+.035f,.97f,t);
    float open=shot;
    Matrix still=MatrixIdentity(),action=still,feed=still,tube=still;
    bool empty=s->reload_t>0 ? !s->reload_start : !s->ammo;
    bool pistol=d->cls==WCLASS_PISTOL;
    bool cylinder=!strcmp(r->kind,"cylinder");
    bool drop=pistol && empty && !cylinder;
    bool show=true;
    Vector3 aim=r->feed;
    // Magazine clears the well along its local axis before the wrist turns.
    float out=ramp(.155f,.385f,t)-ramp(.41f,seat,t);
    float turn=ramp(.27f,.41f,t)-ramp(.45f,seat-.085f,t);
    Vector3 away={-.06f*turn,-(.145f+.058f*turn)*out,pistol?.047f*out:0};
    away=Vector3Add(away,Vector3Scale(cycle.offset,.23f*turn));
    // When empty the spent magazine stays against the catch until the
    // release event. The hand can already be reaching down for the spare.
    Vector3 spare=away;
    if (drop && t>0 && t<.41f)
    {
        show=!cycle.detached;
        spare=(Vector3){-.095f*ramp(.04f,.35f,t),-.28f*ramp(.03f,.39f,t),.045f*ramp(.08f,.36f,t)};
        away=Vector3Zero();
    }
    if (empty && pistol) open=fmaxf(open,1-ramp(seat+.04f,seat+.135f,t));
    if (empty && !pistol) open=fmaxf(open,ramp(seat,seat+.095f,t)-ramp(seat+.095f,.965f,t));
    action=MatrixTranslate(0,0,r->travel*open);
    if (!strcmp(r->kind,"toggle"))
    {
        action=hinge(r->pivot,MatrixRotateX(.75f*open));
        Vector3 knuckle={0,.008f,.009f};
        Vector3 delta=Vector3Subtract(Vector3Transform(knuckle,action),knuckle);
        joint(model,EXTRA,at(hinge(knuckle,MatrixRotateX(-.58f*open)),delta),root);
        if (!drop || t>=.41f) away.z+=out*.02f;
    }
    if (!strcmp(r->kind,"slide")) tube=MatrixTranslate(0,-.002f*open,.005f*open);
    feed=at(hinge(r->feed,MatrixRotateZ(cycle.twist*.35f*turn)),away);
    if (cylinder)
    {
        float swing=ramp(.1f,.26f,t)-ramp(.8f,.94f,t);
        Matrix crane=hinge(r->pivot,MatrixRotateZ(1.7f*swing));
        float angle=s->reload_t>0 ? s->reload_start : s->ammo-shot;
        Matrix spin=hinge((Vector3){0,-.007f,0},MatrixRotateZ(angle*PI/3));
        feed=MatrixMultiply(spin,crane);
        action=hinge((Vector3){0,-.018f,.03f},MatrixRotateX(-.45f*shot));
        joint(model,EXTRA+6,crane,root);
        float release=ramp(.27f,.43f,t);
        float load=1-ramp(.515f,seat,t);
        Vector3 path={-.14f*load,-.162f*load,.085f*sinf(PI*load)+.081f*load};
        for (int j=0;j<6;j++)
        {
            bool old=t<.44f;
            int count=old ? s->reload_start : s->reload_count;
            if (t>0 && !old && j>=count+s->reload_start) continue;
            Vector3 offset=j<s->reload_start ? Vector3Zero() :
                old ? (Vector3){0,-.3f*release*release,.137f*release} : path;
            joint(model,EXTRA+j,at(feed,offset),root);
        }
        aim=Vector3Transform(r->feed,crane);
        if (t>.44f)
        {
            float withdraw=ramp(seat,seat+.082f,t);
            Vector3 offset=Vector3Add(path,(Vector3){-.087f*withdraw,-.074f*withdraw,.12f*withdraw});
            if (t<seat+.082f)
                joint(model,EXTRA+7,at(feed,offset),root);
            aim=Vector3Add(aim,offset);
        }
        else aim=Vector3Add(aim,(Vector3){-.14f*release,-.162f*release,.081f*release});
        aim.y+=.007f;
        aim.z+=.02f;
        reach=ramp(.04f,.25f,t)-ramp(.79f,.97f,t);
    }
    if (!pistol)
    {
        float length=fmaxf(.16f,-r->feed.y+.05f);
        away.y=-length*out;
        away.x-=.054f*turn;
        if (!strcmp(r->kind,"side"))
            away=(Vector3){-.205f*out,-.178f*turn,.058f*turn};
        away.y-=.50f*(ramp(.327f,.425f,t)-ramp(.435f,.55f,t));
        feed=at(hinge(r->feed,MatrixRotateZ(cycle.twist*.27f*turn)),away);
    }
    bool clip=!strcmp(r->kind,"clip");
    if (clip)
    {
        open=fmaxf(shot,(empty ? 1 : ramp(.02f,.14f,t))*(1-ramp(seat+.035f,seat+.16f,t)));
        action=MatrixTranslate(0,0,r->travel*open);
        float eject=ramp(.12f,.29f,t);
        float insert=1-ramp(.39f,seat,t);
        float arc=1-ramp(.42f,seat-.11f,t);
        show=s->ammo>0 || t>=.38f;
        Vector3 lift=t<.38f ? (Vector3){-.24f*eject*eject,.41f*eject,0} :
            (Vector3){-.16f*arc,.122f*insert+.05f*arc,.08f*arc};
        feed=at(hinge(r->feed,MatrixRotateZ(.35f*arc*insert*(t>.38f))),lift);
        if (t<.38f && (empty || t>.29f)) feed=MatrixTranslate(-.16f,.17f,.08f);
        if (t==0) feed=still;
        if (t>.29f && t<.38f) show=false;
        reach=ramp(.14f,.38f,t)-ramp(seat+.02f,.93f,t);
    }
    bool manual=!strcmp(r->kind,"manual");
    float handle=0;
    if (manual)
    {
        float motion=s->cooldown>0 && s->switch_t<=0 ? clampf(dt/weapon_cooldown_time(s),0,1) : 1;
        float lift=ramp(.07f,.25f,motion)-ramp(.68f,.83f,motion);
        float slide=ramp(.25f,.42f,motion)-ramp(.51f,.68f,motion);
        handle=ramp(.01f,.11f,motion)-ramp(.79f,.99f,motion);
        if (s->reload_t>0)
        {
            lift=ramp(.035f,.12f,t)-ramp(.9f,.97f,t);
            slide=ramp(.12f,.225f,t)-ramp(.798f,.9f,t);
            handle=ramp(0,.065f,t)-ramp(.94f,1,t);
        }
        action=at(MatrixRotateZ(lift*(r->pivot.y>0 ? .98f : 1.14f)),(Vector3){0,0,r->travel*slide});
    }
    if (reload_individual(s) && !d->dual && strcmp(d->id,"double_barrel"))
    {
        // One smooth hand excursion per round, ending at its seat marker.
        show=t>.235f && t<.785f;
        float phase=clampf((t-.235f)/.55f,0,1)*s->reload_count;
        float stroke=phase-floorf(phase);
        float insert=ramp(0,.35f,stroke)-ramp(.38f,1,stroke);
        show=show && stroke>.32f;
        float lift=ramp(.35f,1,insert);
        Vector3 offset={-.144f*lift,-.183f*lift,0};
        if (manual) offset.y=.102f*insert-.175f*lift;
        else offset.z=.085f*insert;
        feed=at(hinge(r->feed,MatrixRotateZ(-.32f*lift)),offset);
        reach=ramp(.105f,.235f,t)-ramp(.785f,.94f,t);
    }
    bool pump=!strcmp(r->kind,"pump");
    bool auto5=!strcmp(r->kind,"long_recoil");
    if (pump)
    {
        float motion=s->cooldown>0 && s->switch_t<=0 ? dt/weapon_cooldown_time(s) : 1;
        open=ramp(.22f,.49f,motion)-ramp(.56f,.85f,motion);
        if (s->reload_t>0) open=empty ? ramp(.79f,.89f,t)-ramp(.895f,.992f,t) : 0;
        action=MatrixTranslate(0,0,r->travel*open);
        joint(model,EXTRA,action,root);
        float cock=s->reload_t>0 ? ramp(.79f,.89f,t) : ramp(.14f,.46f,motion);
        joint(model,EXTRA+1,hinge((Vector3){0,-.013f,.04f},MatrixRotateX(-.56f*cock)),root);
    }
    if (auto5)
    {
        tube=MatrixTranslate(0,0,r->travel*shot);
        action=MatrixTranslate(0,0,r->travel*(empty ? 1-ramp(seat,seat+.074f,t) : shot));
    }
    bool hinged=!strcmp(r->kind,"break");
    if (hinged)
    {
        float swing=ramp(.055f,.205f,t)-ramp(.794f,.91f,t);
        tube=hinge(r->pivot,MatrixRotateX(-1.025f*swing));
        float unlock=ramp(0,.067f,t)-ramp(.83f,.92f,t);
        action=hinge((Vector3){0,.019f,-.046f},MatrixRotateY(.57f*unlock));
        show=false;
        int missing=weapon_mag_size(s)-s->reload_start;
        float extract=ramp(.221f,.321f,t);
        float stow=ramp(.302f,.452f,t);
        float fetch=ramp(.452f,.566f,t);
        float aside=stow-fetch;
        Vector3 lift=Vector3Transform((Vector3){0,0,.088f*extract},MatrixRotateX(-1.025f*swing));
        Vector3 pocket={-.31f*aside,-.33f*aside,.038f*aside};
        aim=Vector3Zero();
        int held=0;
        for (int j=0;j<2;j++)
        {
            // The first discharge leaves the right chamber live. Start on
            // the right when both need filling, including a one-round reserve.
            int order=missing>=2 ? 1-j : 0;
            bool spent=t>0 && (missing>=2 || (!j && missing==1));
            Vector3 offset=Vector3Zero();
            if (spent)
            {
                if (order>=s->reload_count && t>.452f) continue;
                float seatAt=reload_seat(s,order);
                float slide=1-ramp(seatAt-.096f,seatAt,t);
                offset=Vector3Add(pocket,Vector3Scale(lift,slide));
                Vector3 rim=r->feed;
                rim.x=j ? .015f : -.015f;
                aim=Vector3Add(aim,Vector3Add(Vector3Transform(rim,tube),offset));
                held++;
            }
            joint(model,j ? EXTRA : FEED,at(tube,offset),root);
        }
        if (held) aim=Vector3Scale(aim,1.f/held);
        reach=ramp(.112f,.222f,t)-ramp(.771f,.854f,t);
    }
    bool belt=!strcmp(r->kind,"belt");
    if (belt)
    {
        float cover=ramp(.055f,.19f,t)-ramp(.797f,.881f,t);
        Matrix lid=hinge((Vector3){0,.045f,-.377f},MatrixRotateX(-1.32f*cover));
        joint(model,EXTRA,lid,root);
        float change=ramp(.24f,.43f,t)-ramp(.445f,.636f,t);
        feed=MatrixTranslate(-.078f*change,-.472f*change,.039f*change);
        float lay=ramp(.615f,seat,t);
        float fold=ramp(.186f,.246f,t)-lay;
        Matrix links=hinge((Vector3){-.115f,-.051f,-.273f},MatrixRotateZ(1.16f*fold));
        links=MatrixMultiply(links,feed);
        if (!empty || t>.41f) joint(model,EXTRA+1,links,root);
        Vector3 latch=Vector3Transform((Vector3){0,.09f,-.126f},lid);
        Vector3 strip=Vector3Transform((Vector3){0,.066f,-.281f},links);
        Vector3 box=Vector3Transform(r->feed,feed);
        aim=Vector3Lerp(latch,box,ramp(.155f,.29f,t));
        aim=Vector3Lerp(aim,strip,ramp(.59f,.69f,t));
        aim=Vector3Lerp(aim,latch,ramp(.778f,.833f,t));
        reach=ramp(0,.073f,t)-ramp(.89f,.99f,t);
        if (empty) action=MatrixTranslate(0,0,r->travel*(ramp(.875f,.938f,t)-ramp(.938f,.986f,t)));
    }
    bool special=d->cls==WCLASS_SPECIAL;
    if (special)
    {
        float charge=ramp(seat,.94f,t);
        float spin=2*PI*(charge+shot*.14f);
        action=MatrixMultiply(MatrixRotateZ(spin),MatrixTranslate(0,0,open*r->travel));
        float unlock=ramp(.12f,.18f,t)-ramp(seat-.06f,seat,t);
        feed=MatrixMultiply(hinge(r->feed,MatrixRotateY(unlock*1.35f)),feed);
        if (!strcmp(r->kind,"coolant"))
        {
            float slip=ramp(.175f,.31f,t)-ramp(seat-.105f,seat,t);
            feed=at(hinge(r->pivot,MatrixRotateZ(2.1f*unlock)),
                     (Vector3){away.x,away.y-.036f*slip,-.096f*slip});
            action=MatrixTranslate(0,0,-.038f*(slip+shot));
        }
        if (!strcmp(r->kind,"rotary"))
        {
            float index=s->cooldown>0 ? 1-ramp(0,weapon_cooldown_time(s),dt) : 0;
            float rotation=(s->ammo+index)*PI/3;
            action=MatrixRotateZ(rotation);
            feed=at(hinge(r->pivot,MatrixRotateZ(-.64f*unlock)),away);
        }
        if (!strcmp(r->kind,"rail"))
        {
            float tilt=ramp(.23f,.4f,t)-ramp(.44f,seat-.105f,t);
            feed=at(hinge(r->feed,MatrixRotateX(-.67f*tilt)),away);
            action=MatrixTranslate(0,0,-.029f*(out+shot));
        }
        if (!strcmp(r->kind,"capacitor"))
        {
            float carry=ramp(.31f,.41f,t)-ramp(.44f,seat-.10f,t);
            feed=at(hinge(r->feed,MatrixRotateX(unlock*1.97f)),
                    (Vector3){-.204f*out,-.46f*carry,.046f*carry});
        }
    }
    if (show) joint(model,FEED,feed,root);
    joint(model,FRAME,still,root);
    joint(model,ACTION,action,root);
    joint(model,BARREL,tube,root);
    joint(model,TRIGGER,hinge((Vector3){0,-.023f,-.03f},MatrixRotateX(-shot*.28f)),root);
    Vector3 grip={.002f,-.007f,0};
    if (clip || !strcmp(d->id,"g43") || !strcmp(d->id,"carbine")) grip=(Vector3){0,.004f,.041f};
    if (!strcmp(d->id,"bar")) grip=(Vector3){0,.006f,.065f};
    if (!strcmp(d->id,"fg42")) grip.z=.028f;
    if (!strcmp(d->id,"sten")) grip.z=.036f;
    if (!strcmp(r->kind,"drum") || !strcmp(d->id,"type100")) grip=(Vector3){0,.008f,.041f};
    if (hinged) grip=(Vector3){0,.007f,.049f};
    if (pump || auto5) grip=(Vector3){0,.012f,.043f};
    if (manual)
    {
        Vector3 bolt=Vector3Transform(r->pivot,action);
        bolt.y+=.057f;
        bolt.x+=.014f;
        grip=Vector3Lerp((Vector3){0,.01f,.042f},bolt,handle);
    }
    field_hand(1,hand_pose(root,grip,pistol?.69f:.81f),1,shot);
    Vector3 palm=(cylinder || hinged || belt) ? aim : Vector3Transform(aim,feed);
    if (drop && t<.41f) palm=Vector3Add(aim,spare);
    palm.y+=clip ? .061f : pistol ? .031f : .013f;
    if (clip) palm.x-=.036f;
    if (manual)
    {
        palm.x-=.022f;
        palm.y+=.019f;
    }
    Vector3 support=r->support;
    if (!strcmp(r->kind,"capacitor")) palm.y-=.034f;
    if (hinged)
    {
        support=Vector3Transform(support,tube);
        palm=Vector3Add(palm,(Vector3){-.04f,.014f,.017f});
    }
    if (pump)
    {
        support=Vector3Transform(support,action);
        if (t>.785f) reach=1-ramp(.785f,.854f,t);
    }
    if (pump || auto5)
    {
        palm.y-=.009f;
        palm.x-=.024f;
    }
    Vector3 left=Vector3Lerp(support,palm,reach);
    if (pistol) left.y-=.019f*(1-reach);
    left.x-=.024f*sinf(PI*reach);
    if (!pistol && !clip && !special && !reload_individual(s) && empty && t>seat)
    {
        Vector3 bolt=Vector3Transform(r->pivot,action);
        bolt.y+=.032f;
        float pull=belt ? ramp(.85f,.912f,t)-ramp(.96f,1,t) : ramp(seat,seat+.068f,t)-ramp(.918f,1,t);
        left=Vector3Lerp(left,bolt,pull);
    }
    if (hinged || pump || auto5 || manual || clip || belt || cylinder)
    {
        left.x-=(hinged ? .113f : .042f)*sinf(PI*reach);
        float turnPalm=hinged ? -.83f : cylinder ? -.43f : -.68f;
        Matrix wrist=MatrixMultiply(MatrixScale(.55f,.55f,.55f),MatrixRotateY(turnPalm*reach));
        field_hand(0,MatrixMultiply(at(wrist,left),root),1,reach);
    }
    else field_hand(0,hand_pose(root,left,pistol?.56f:.67f),1,reach);
}

// Mirror the entire right-hand grip, including the magazine path. Mirroring
// reverses triangle winding, so switch the culled face for the left draw.
static void twins(const WeaponSlot *s, Matrix base, ReloadPose cycle)
{
    int idx=s->def;
    Model model=kit.props[idx];
    for (int hand=0; hand<2; ++hand)
    {
        Matrix pose=base;
        if (hand==s->ammo%2 && s->switch_t<=0 && s->reload_t<=0)
        {
            float kick=.135f*ramp(0,weapon_cooldown_time(s),s->cooldown);
            pose=MatrixMultiply(MatrixRotateX(kick),pose);
            pose.m14+=kick*.32f;
        }
        if (!hand)
        {
            pose=MatrixMultiply(pose,MatrixScale(-1,1,1));
            rlSetCullFace(RL_CULL_FACE_FRONT);
        }
        if (cycle.detached && kit.part[idx]>=0)
        {
            int body=1-kit.part[idx];
            DrawMesh(model.meshes[body],model.materials[model.meshMaterial[body]],pose);
            if (cycle.carry)
            {
                Matrix slide=MatrixMultiply(MatrixTranslate(0,-.34f*cycle.away,0),pose);
                int mag=kit.part[idx];
                DrawMesh(model.meshes[mag],model.materials[model.meshMaterial[mag]],slide);
            }
        }
        else piece(model,pose);
        draw_glove(1,pose,cycle.weight);
        if (!hand) rlSetCullFace(RL_CULL_FACE_BACK);
    }
}

// Foreground camera has its own field of view to keep the hands in frame
// independently of the player's preferred world FOV.
bool crew_hands(int idx,float dt)
{
    if (idx<0 || idx>=kit.count || !kit.props[idx].meshCount || !worn()->glove[1].meshCount) return false;
    const WeaponSlot *s=&g_player.slots[g_player.cur_slot];
    const WeaponDef *def=weapons_get(idx);
    bool compact=def->cls==WCLASS_PISTOL;
    (void)dt;
    blend=ramp(0,1,g_player.aim_blend);
    ReloadPose cycle=s->reload_t>0 ? reload_pose(s) : (ReloadPose){0};
    float conceal=0;
    bool drinking=g_player.drink_t>0, slash=g_player.knife_t>0;
    if (drinking) conceal=ramp(0,.14f,DRINK_TIME-g_player.drink_t)*ramp(0,.14f,g_player.drink_t);
    if (slash) conceal=ramp(0,.09f,KNIFE_CD-g_player.knife_t)*ramp(0,.09f,g_player.knife_t);
    Matrix pose=item_pose(s,cycle,conceal);
    Camera3D cam={{0,0,0},{0,0,-1},{0,1,0},FOREGROUND_FOV,CAMERA_PERSPECTIVE};
    BeginMode3D(cam);
    lighting(cam.position,hard_mode()?(.61f*hardflash_brightness()):1);
    if (slash) slash_pose();
    else if (drinking) drink_pose();
    if (conceal>=.99f) { EndMode3D(); return true; }
    if (rigs[idx].scale && kit.props[idx].meshCount>=EXTRA)
    {
        if (def->dual) paired_pistols(s,conceal);
        else articulated(s,pose,cycle);
        EndMode3D();
        return true;
    }
    if (def->dual)
    {
        twins(s,pose,cycle);
        EndMode3D();
        return true;
    }
    Model model=kit.props[idx];
    if (cycle.detached && kit.part[idx]>=0)
    {
        int body=1-kit.part[idx];
        DrawMesh(model.meshes[body],model.materials[model.meshMaterial[body]],pose);
    }
    else piece(model,pose);
    draw_glove(1,pose,cycle.weight);
    float reach=compact?.049f:.244f;
    if (def->cls==WCLASS_LMG) reach=.278f;
    if (def->cls==WCLASS_SPECIAL) reach=.158f;
    Matrix support=MatrixTranslate(compact?.012f:-.002f,compact?-.043f:-.014f,-reach);
    Matrix left=MatrixMultiply(support,pose);
    if (cycle.weight>0)
    {
        Vector3 anchor=Vector3Transform(kit.pivot[idx],pose);
        Vector3 center=Vector3Lerp(anchor,(Vector3){-.241f,-.488f,-.552f},cycle.away);
        center=Vector3Add(center,cycle.offset);
        if (cycle.carry && kit.part[idx]>=0)
        {
            Matrix rotation=QuaternionToMatrix(QuaternionFromMatrix(pose));
            rotation=MatrixMultiply(rotation,MatrixRotateZ(cycle.twist));
            moving_piece(idx,rotation,center);
        }
        if (cycle.pulse>.01f)
            DrawCircle3D(anchor,.04f+.064f*cycle.pulse,(Vector3){0,1,0},24,Fade(cycle.glow,cycle.pulse));

        Vector3 palm=Vector3Add(center,(Vector3){-.021f,-.015f,-.012f});
        Vector3 position=Vector3Lerp((Vector3){left.m12,left.m13,left.m14},palm,cycle.weight);
        Quaternion rotation=QuaternionSlerp(QuaternionFromMatrix(left),
            QuaternionFromAxisAngle((Vector3){0,0,1},-.46f+.19f*cycle.twist),cycle.weight);
        left=at(QuaternionToMatrix(rotation),position);
    }
    draw_glove(0,left,cycle.weight);
    EndMode3D();
    return true;
}

// Offset the model in world space to leave room for the roster.
void crew_preview(int survivor, float yaw)
{
    Camera3D cam={{0,1.22f,3.8f},{0,.91f,0},{0,1,0},34,CAMERA_PERSPECTIVE};
    float x=.45f*ui_width()/ui_height();
    EndMode2D();
    BeginMode3D(cam);
    lighting(cam.position,1.1f);
    DrawCylinder((Vector3){x,-.039f,0},.49f,.5f,.035f,48,(Color){37,48,57,255});
    DrawCylinder((Vector3){x,-.021f,0},.49f,.49f,.007f,48,(Color){241,136,68,255});
    DrawCylinder((Vector3){x,-.014f,0},.49f,.49f,.012f,48,(Color){22,32,41,255});
    piece(kit.outfits[survivor].body,at(MatrixRotateY(yaw),(Vector3){x,0,0}));
    EndMode3D();
    ui_begin();
}

void crew_gallery_select(int index)
{
    selected=clampi(index,0,kit.count+SURVIVOR_COUNT-1);
    spin=selected>=SURVIVOR_COUNT ? -1.32f : -.39f;
    rotating=true;
}

// Navigation and labels use the same rectangles for drawing and hit testing.
static Rectangle gallery_button(int which)
{
    float w=ui_width(), h=ui_height(), margin=(int)w/16;
    if (!which) return (Rectangle){w-margin-121,h-76,121,48};
    return (Rectangle){which<0 ? margin : w-margin-54,h*.47f-27,54,54};
}

static bool hovered(int which)
{
    return CheckCollisionPointRec(ui_mouse(),gallery_button(which));
}

void crew_gallery_update(void)
{
    int step=0;
    bool click=IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    if (click && hovered(0)) { g.state=GS_MENU; return; }
    if (click && hovered(-1)) step=-1;
    if (click && hovered(1)) step=1;
    if (IsKeyPressed(KEY_LEFT)||IsKeyPressed(KEY_A)||GetMouseWheelMove()>0) step=-1;
    if (IsKeyPressed(KEY_RIGHT)||IsKeyPressed(KEY_D)||GetMouseWheelMove()<0) step=1;
    if (step) crew_gallery_select((selected+step+kit.count+SURVIVOR_COUNT)%(kit.count+SURVIVOR_COUNT));
    if (IsKeyPressed(KEY_SPACE)) rotating=!rotating;
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !hovered(-1) && !hovered(0) && !hovered(1))
    {
        spin+=GetMouseDelta().x*.013f;
        rotating=false;
    }
    if (rotating) spin+=g.frame_time*.36f;
}

void crew_gallery_draw(void)
{
    ClearBackground(BLACK);
    int w=ui_width(),h=ui_height();
    DrawRectangleGradientV(0,0,w,h,(Color){23,36,45,255},(Color){5,11,16,255});
    int x=w/16;
    Color rust={245,139,77,255}, white={221,229,226,255}, dim={144,165,176,255};
    DrawText("N O R T H    J U N C T I O N",x,54,18,rust);
    DrawText(TextFormat("%02d   /   %02d",selected+1,kit.count+SURVIVOR_COUNT),w-x-128,54,20,dim);
    DrawLine(x,90,w-x,90,(Color){81,96,98,160});
    Camera3D camera={{0,1.24f,3.8f},{0,.872f,0},{0,1,0},37,CAMERA_PERSPECTIVE};
    EndMode2D();
    BeginMode3D(camera);
    lighting(camera.position,1.09f);
    int item=selected-SURVIVOR_COUNT;
    if (item<0)
    {
        DrawCylinder((Vector3){0,-.084f,0},.538f,.57f,.079f,52,(Color){40,52,61,255});
        DrawCylinder((Vector3){0,-.025f,0},.55f,.55f,.012f,52,rust);
        DrawCylinder((Vector3){0,-.018f,0},.55f,.55f,.016f,52,(Color){30,40,47,255});
        piece(kit.outfits[selected].body,MatrixRotateY(spin));
    }
    else
    {
        BoundingBox bounds=kit.bounds[item];
        float ratio=(bounds.max.y-bounds.min.y)/fmaxf(.001f,bounds.max.z-bounds.min.z);
        display_item(item,(Vector3){0,.922f,0},spin,fminf(2.42f,1.44f/fmaxf(.1f,ratio)));
    }
    EndMode3D();
    ui_begin();
    DrawText(item>=0 ? "EQUIPMENT" : "SURVIVOR",x,h-156,16,rust);
    DrawText(item>=0 ? weapons_get(item)->name : survivor_name(selected),x,h-127,32,white);
    for (int side=-1; side<=1; side+=2)
    {
        Rectangle r=gallery_button(side);
        Color ink=hovered(side) ? rust : dim;
        DrawRectangleLinesEx(r,1,Fade(ink,.55f));
        Vector2 tip={r.x+27+side*5,r.y+27};
        DrawLineEx(tip,(Vector2){tip.x-side*10,tip.y-10},2,ink);
        DrawLineEx(tip,(Vector2){tip.x-side*10,tip.y+10},2,ink);
    }
    DrawText("A / D   Browse      Drag   Rotate      Space   Auto-spin",x,h-61,17,dim);
    DrawText("Esc   Back",w-x-110,h-61,18,hovered(0) ? rust : white);
}

// Neutral orthographic inspection with the same meshes and materials as play.
int crew_profile(int i)
{
    Model m=kit.props[i];
    BoundingBox b=kit.bounds[i];
    float height=fmaxf((b.max.z-b.min.z)*.65f,(b.max.y-b.min.y)*1.32f);
    Camera3D cam={{-2,0,0},{0,0,0},{0,1,0},height,CAMERA_ORTHOGRAPHIC};
    BeginMode3D(cam);
    lighting(cam.position,1.14f);
    Vector3 pivot=Vector3Scale(Vector3Add(b.max,b.min),-.5f);
    inventory_model(i,MatrixTranslate(pivot.x,pivot.y,pivot.z));
    EndMode3D();
    return m.meshCount;
}

// Both ends of the sight line must be centred, not just the post. Also
// verify that the exported aiming edge actually reaches the rig datum.
bool crew_sight_test(const WeaponSlot *s)
{
    int i=s->def;
    const Rig *r=&rigs[i];
    Model m=kit.props[i];
    if (!r->scale || m.meshCount<EXTRA) return false;
    float previous=blend;
    blend=1;
    Matrix pose=weapons_get(i)->dual ? paired_pose(s,0,0,0,0,0) :
                                      item_pose(s,(ReloadPose){0},0);
    blend=previous;
    Vector3 a=Vector3Transform((Vector3){0,r->sight,0},pose);
    Vector3 b=Vector3Transform((Vector3){0,r->sight,-.5f},pose);
    if (fabsf(a.x)+fabsf(a.y)+fabsf(b.x)+fabsf(b.y)>.00001f || b.z>=a.z) return false;
    int ends=0;
    for (int j=0;j<m.meshCount;j++)
    {
        Mesh mesh=m.meshes[j];
        for (int k=0;k<mesh.vertexCount;k++)
        {
            const float *p=mesh.vertices+k*3;
            if (p[2]<-.09f && fabsf(p[1]-r->sight)<.00001f && fabsf(p[0])<.0026f)
                ends|=p[0]<0 ? 1 : 2;
        }
    }
    return ends==3;
}
