// The map owns gameplay geometry. Its optional Blender companion contains
// batched ornamental meshes with linear vertex colours and no collision.
#include "game.h"
#include "rlgl.h"

typedef struct {
    Shader shader;
    Model props;
    Texture2D contacts;
    int mode, eye, frost;
    float elapsed;
} Landscape;
static Landscape scene;

void winter_reset(void) { scene.elapsed = 0; }
void winter_update(float dt) { scene.elapsed += dt; }

// Floor contact field at 8 texels/m. The red and green channels keep the
// surface and the lower platform independent even when their XZ overlap.
#define CONTACT_SIZE 1280
static void shade_box(Color *pixels, Vector3 pos, Vector3 size)
{
    if (size.y < .23f || pos.y > .18f || pos.y < -3.2f) return;
    if (pos.y < -.35f && pos.y > -2.35f) return;
    if (pos.y + size.y < -2.5f && pos.y < -2.9f) return;
    float w = size.x * .5f, d = size.z * .5f;
    float radius = fminf(1.35f, .22f + size.y * .53f);
    int left = clampi((int)((pos.x-w-radius+80)*8), 0, CONTACT_SIZE);
    int right = clampi((int)((pos.x+w+radius+80)*8)+1, 0, CONTACT_SIZE);
    int bottom = clampi((int)((pos.z-d-radius+80)*8), 0, CONTACT_SIZE);
    int top = clampi((int)((pos.z+d+radius+80)*8)+1, 0, CONTACT_SIZE);
    for (int j = bottom; j < top; j++)
        for (int i = left; i < right; i++)
        {
            float x = fmaxf(0, fabsf((i+.5f)*.125f-80-pos.x)-w);
            float z = fmaxf(0, fabsf((j+.5f)*.125f-80-pos.z)-d);
            float a = fmaxf(0, 1-sqrtf(x*x+z*z)/radius);
            Color *p = &pixels[j*CONTACT_SIZE+i];
            unsigned char *ch = pos.y < -2 ? &p->g : &p->r;
            *ch = (unsigned char)fmaxf(*ch, a*a*255);
        }
}

static Texture2D bake_contacts(const GameMap *m)
{
    Image img = GenImageColor(CONTACT_SIZE, CONTACT_SIZE, BLACK);
    for (int i = 0; i < m->box_count; ++i)
    {
        const MapBox *b = &m->boxes[i];
        if (!strcmp(b->tex,"platform_guard")) continue;
        if (b->pos.y + b->size.y <= .1f && b->pos.y >= -.5f) continue;
        shade_box(img.data, b->pos, b->size);
    }
    for (int i = 0; i < m->perk_count; ++i)
        shade_box(img.data, m->perks[i].pos, (Vector3){.9f,2,.6f});
    if (m->has_pap) shade_box(img.data, m->pap_pos, (Vector3){1.3f,2.2f,.8f});
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(tex, TEXTURE_WRAP_CLAMP);
    return tex;
}

void scenery_load(const GameMap *m)
{
    Shader sh = LoadShader(ASSETS_DIR "/shaders/winter.vs", ASSETS_DIR "/shaders/winter.fs");
    if (!IsShaderValid(sh) || sh.id == rlGetShaderIdDefault()) return;
    sh.locs[SHADER_LOC_MAP_OCCLUSION] = GetShaderLocation(sh, "contacts");
    scene.shader = sh;
    scene.contacts = bake_contacts(m);
    float lower=m->junction ? -3.f : -2.61f;
    SetShaderValue(sh,GetShaderLocation(sh,"lowerFloor"),&lower,SHADER_UNIFORM_FLOAT);
    scene.mode  = GetShaderLocation(sh, "mode");
    scene.eye   = GetShaderLocation(sh, "eye");
    scene.frost = GetShaderLocation(sh, "frost");
    SetShaderValue(sh, GetShaderLocation(sh, "count"), &m->lamp_count, SHADER_UNIFORM_INT);
    if (m->lamp_count)
    {
        SetShaderValueV(sh, GetShaderLocation(sh, "light[0]"), m->lamps,
                        SHADER_UNIFORM_VEC4, m->lamp_count);
        SetShaderValueV(sh, GetShaderLocation(sh, "hue[0]"), m->lamp_rgb,
                        SHADER_UNIFORM_VEC4, m->lamp_count);
    }
    Vector4 sky = ColorNormalize(m->sky), ambient = ColorNormalize(m->ambient);
    SetShaderValue(sh, GetShaderLocation(sh, "horizon"), &sky, SHADER_UNIFORM_VEC4);
    SetShaderValue(sh, GetShaderLocation(sh, "ambient"), &ambient, SHADER_UNIFORM_VEC4);

    char name[256];
    snprintf(name, sizeof(name), ASSETS_DIR "/models/%s.glb", GetFileNameWithoutExt(m->file));
    if (FileExists(name)) scene.props = LoadModel(name);
}

void scenery_unload(void)
{
    if (scene.contacts.id) UnloadTexture(scene.contacts);
    if (scene.props.meshes) UnloadModel(scene.props);
    if (scene.shader.id) UnloadShader(scene.shader);
    scene = (Landscape){0};
}

void scenery_draw(const GameMap *m, Material surface, Mesh cube)
{
    Shader sh = scene.shader;
    if (sh.id)
    {
        surface.shader = sh;
        surface.maps[MATERIAL_MAP_OCCLUSION].texture = scene.contacts;
        float snow = (m->snow && g_settings.snow && !m->junction) ? clampf(scene.elapsed / 240.f, 0, 1) : 0;
        SetShaderValue(sh, scene.eye, &g_camera.position, SHADER_UNIFORM_VEC3);
        SetShaderValue(sh, scene.frost, &snow, SHADER_UNIFORM_FLOAT);
        int mode = 0;
        SetShaderValue(sh, scene.mode, &mode, SHADER_UNIFORM_INT);
    }
    surface.maps[MATERIAL_MAP_DIFFUSE].color = sh.id ? WHITE : m->ambient;
    for (int i = 0; i < m->box_count; i++)
    {
        const MapBox *b = &m->boxes[i];
        if (!strcmp(b->tex,"platform_guard")) continue;
        surface.maps[MATERIAL_MAP_DIFFUSE].texture = *assets_tex(b->tex);
        Matrix mat = MatrixTranslate(b->pos.x, b->pos.y + b->size.y * .5f, b->pos.z);
        DrawMesh(m->meshes[i], surface, mat);
    }
    if (!sh.id) return;
    int mode = 1;
    SetShaderValue(sh, scene.mode, &mode, SHADER_UNIFORM_INT);
    for (int i = 0; i < scene.props.meshCount; ++i)
        DrawMesh(scene.props.meshes[i], surface, scene.props.transform);

    // Behind opaque scenery so obscured sky pixels are discarded early.
    mode = 2;
    SetShaderValue(sh, scene.mode, &mode, SHADER_UNIFORM_INT);
    Vector3 p = g_camera.position;
    rlDisableBackfaceCulling();
    DrawMesh(cube, surface, MatrixMultiply(MatrixScale(240,240,240), MatrixTranslate(p.x,p.y,p.z)));
    rlEnableBackfaceCulling();
    surface.maps[MATERIAL_MAP_OCCLUSION].texture = (Texture2D){0};
}
