// North Junction character, gallery and first-person art. The same GLBs
// are used in the inventory preview and the world.
#include "game.h"
#include "rlgl.h"

typedef struct {
    Model body, hem, glove[2], leg[2], props[MAX_WEAPONS];
    BoundingBox bounds[MAX_WEAPONS];
    Shader shader;
    int eye, exposure, count;
} Crew;
static Crew kit;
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

void crew_load(void)
{
    kit.shader=LoadShader(ASSETS_DIR "/shaders/crew.vs",ASSETS_DIR "/shaders/crew.fs");
    kit.eye=GetShaderLocation(kit.shader,"eye");
    kit.exposure=GetShaderLocation(kit.shader,"exposure");
    kit.body=load_piece("warden");
    kit.hem=load_piece("hem");
    kit.glove[0]=load_piece("glove_l");
    kit.glove[1]=load_piece("glove_r");
    kit.leg[0]=load_piece("leg_l");
    kit.leg[1]=load_piece("leg_r");
    int loaded=0;
    for (int i=0;i<MAX_WEAPONS;i++)
    {
        const WeaponDef *d=weapons_get(i);
        if (!d) break;
        kit.props[i]=load_piece(d->id);
        if (kit.props[i].meshCount)
        {
            kit.bounds[i]=GetModelBoundingBox(kit.props[i]);
            loaded++;
        }
        kit.count++;
    }
    TraceLog(LOG_INFO,"CREW: %d/%d inventory models, character=%d",loaded,kit.count,kit.body.meshCount);
}

static void release(Model m) { if (m.meshes) UnloadModel(m); }
void crew_unload(void)
{
    release(kit.body);
    release(kit.hem);
    for (int i=0;i<2;i++) { release(kit.leg[i]); release(kit.glove[i]); }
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
    if (!kit.count || !painted(kit.body) || !painted(kit.hem) || kit.eye < 0 || kit.exposure < 0) return false;
    for (int i=0; i<2; ++i)
        if (!painted(kit.leg[i]) || !painted(kit.glove[i])) return false;
    for (int i=0; i<kit.count; ++i)
        if (!painted(kit.props[i])) return false;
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

static void display_item(int i, Vector3 center, float yaw,float width)
{
    if (i<0 || i>=kit.count || !kit.props[i].meshCount) return;
    BoundingBox bb=kit.bounds[i];
    Vector3 pivot=Vector3Scale(Vector3Add(bb.max,bb.min),-.5f);
    float sc=width/fmaxf(.01f,bb.max.z-bb.min.z);
    Matrix pose=MatrixMultiply(MatrixTranslate(pivot.x,pivot.y,pivot.z),MatrixScale(sc,sc,sc));
    pose=MatrixMultiply(pose,MatrixRotateY(yaw));
    piece(kit.props[i],at(pose,center));
}

void crew_offer(int i,Vector3 position,float width)
{
    lighting(g_camera.position,1.08f);
    display_item(i,position,g.time*1.4f,width);
}

void crew_draw_body(void)
{
    float angle=atan2f(-cosf(g_player.yaw),-sinf(g_player.yaw));
    Matrix orient=at(MatrixRotateY(angle),g_player.pos);
    lighting(g_camera.position,.91f);
    if (g.state==GS_DEAD)
    {
        Matrix fall=MatrixMultiply(MatrixRotateX(-PI*.5f),MatrixTranslate(0,.229f,.56f));
        piece(kit.body,MatrixMultiply(fall,orient));
        return;
    }
    if (g_player.pitch>-.41f || player_is_down() || g_player.collapsed) return;
    // A downward glance leans the head forward relative to the hips.
    float lean=.334f*clampf((-g_player.pitch-.41f)*1.6f,0,1);
    piece(kit.hem,MatrixMultiply(MatrixTranslate(0,0,-lean),orient));
    float motion=clampf(Vector2Length((Vector2){g_player.vel.x,g_player.vel.z})*.26f,0,1);
    for (int i=0;i<2;i++)
    {
        float swing=(i?1:-1)*sinf(g_player.bob_t)*motion;
        Matrix stance=MatrixMultiply(MatrixTranslate(0,-.965f,0),MatrixRotateX(.285f*swing));
        stance=MatrixMultiply(stance,MatrixTranslate((i?1:-1)*.025f,.965f,-lean));
        piece(kit.leg[i],MatrixMultiply(stance,orient));
    }
}

// Foreground camera has its own field of view to keep the hands in frame
// independently of the player's preferred world FOV.
bool crew_hands(int idx,float dt)
{
    if (idx<0 || idx>=kit.count || !kit.props[idx].meshCount || !kit.glove[1].meshCount) return false;
    const WeaponSlot *s=&g_player.slots[g_player.cur_slot];
    const WeaponDef *def=weapons_get(idx);
    bool compact=def->cls==WCLASS_PISTOL;
    blend=lerpf(blend,g_player.ads ? 1:0,clampf(dt*14,0,1));
    float dip=clampf(s->switch_t/.35f,0,1);
    if (s->reload_t>0) dip+=sinf(PI*clampf(s->reload_t/fmaxf(.01f,def->reload_time),0,1));
    float swing=g_player.knife_t>0 ? sinf(PI*clampf(g_player.knife_t/KNIFE_CD,0,1)) : 0;
    float kick=clampf(g_player.recoil,0,.115f);
    float walk=clampf(Vector2Length((Vector2){g_player.vel.x,g_player.vel.z})/4,0,1);
    float sway=walk*(1-.83f*blend);
    float x=lerpf(compact?.18f:.226f,.016f,blend)+sinf(g_player.bob_t)*.011f*sway-.17f*swing;
    float y=lerpf(compact?-.097f:-.15f,def->cls==WCLASS_SNIPER?-.204f:-.143f,blend)-dip*.136f+.012f*sway*cosf(g_player.bob_t*2)
            +.003f*sinf(g.time*1.75f)+swing*.08f;
    float z=lerpf(compact?-.557f:-.642f,-.617f,blend)+kick*.62f-swing*.15f;
    float yaw=lerpf(.183f,0,blend)+.31f*dip;
    Matrix pose=MatrixMultiply(MatrixRotateX(.093f+kick*.92f),MatrixRotateZ(-.32f*dip-.15f*swing));
    pose=at(MatrixMultiply(pose,MatrixRotateY(yaw)),(Vector3){x,y,z});
    Camera3D cam={{0,0,0},{0,0,-1},{0,1,0},57,CAMERA_PERSPECTIVE};
    BeginMode3D(cam);
    lighting(cam.position,hard_mode()?(.38f+.39f*hardflash_brightness()):1);
    piece(kit.props[idx],pose);
    piece(kit.glove[1],pose);
    float reach=compact?.049f:.244f;
    if (def->cls==WCLASS_LMG) reach=.278f;
    if (def->cls==WCLASS_SPECIAL) reach=.158f;
    Matrix support=MatrixTranslate(compact?.012f:-.002f,compact?-.043f:-.014f,-reach);
    piece(kit.glove[0],MatrixMultiply(support,pose));
    EndMode3D();
    return true;
}

void crew_gallery_select(int index)
{
    selected=clampi(index,0,kit.count);
    spin=selected ? -1.32f : -.39f;
    rotating=true;
}

// Navigation and labels use the same rectangles for drawing and hit testing.
static Rectangle gallery_button(int which)
{
    float w=GetScreenWidth(), h=GetScreenHeight(), margin=(int)w/16;
    if (!which) return (Rectangle){w-margin-121,h-76,121,48};
    return (Rectangle){which<0 ? margin : w-margin-54,h*.47f-27,54,54};
}

static bool hovered(int which)
{
    return CheckCollisionPointRec(GetMousePosition(),gallery_button(which));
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
    if (step) crew_gallery_select((selected+step+kit.count+1)%(kit.count+1));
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
    int w=GetScreenWidth(),h=GetScreenHeight();
    DrawRectangleGradientV(0,0,w,h,(Color){23,36,45,255},(Color){5,11,16,255});
    int x=w/16;
    Color rust={245,139,77,255}, white={221,229,226,255}, dim={144,165,176,255};
    DrawText("N O R T H    J U N C T I O N",x,54,18,rust);
    DrawText(TextFormat("%02d   /   %02d",selected+1,kit.count+1),w-x-128,54,20,dim);
    DrawLine(x,90,w-x,90,(Color){81,96,98,160});
    Camera3D camera={{0,1.24f,3.8f},{0,.872f,0},{0,1,0},37,CAMERA_PERSPECTIVE};
    BeginMode3D(camera);
    lighting(camera.position,1.09f);
    if (!selected)
    {
        DrawCylinder((Vector3){0,-.084f,0},.538f,.57f,.079f,52,(Color){40,52,61,255});
        DrawCylinder((Vector3){0,-.025f,0},.55f,.55f,.012f,52,rust);
        DrawCylinder((Vector3){0,-.018f,0},.55f,.55f,.016f,52,(Color){30,40,47,255});
        piece(kit.body,MatrixRotateY(spin));
    }
    else
    {
        BoundingBox bounds=kit.bounds[selected-1];
        float ratio=(bounds.max.y-bounds.min.y)/fmaxf(.001f,bounds.max.z-bounds.min.z);
        display_item(selected-1,(Vector3){0,.922f,0},spin,fminf(2.42f,1.44f/fmaxf(.1f,ratio)));
    }
    EndMode3D();
    DrawText(selected ? "EQUIPMENT" : "SURVIVOR",x,h-156,16,rust);
    DrawText(selected ? weapons_get(selected-1)->name : "The Warden",x,h-127,32,white);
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
