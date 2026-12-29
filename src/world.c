// world.c - static world rendering: textured map boxes, boarded barriers,
// wall-buy chalk outlines, mystery boxes with their roll animation.
#include "game.h"
#include "rlgl.h"

MysteryBoxState g_mbox[MAX_MYSTERY_BOXES];

static Material s_mat = { 0 };
static bool s_mat_ready = false;
static Mesh s_unit_quad = { 0 };
static bool s_quad_ready = false;
static Mesh s_unit_cube = { 0 };
static bool s_cube_ready = false;

void world_init(void)
{
    memset(g_mbox, 0, sizeof(g_mbox));
    scenery_load(&g.map);
}

void world_unload(void)
{
    scenery_unload();
    // Only the maps array belongs to us. Textures are borrowed from assets.
    if (s_mat_ready) { MemFree(s_mat.maps); s_mat_ready = false; }
    if (s_quad_ready) { UnloadMesh(s_unit_quad); s_quad_ready = false; }
    if (s_cube_ready) { UnloadMesh(s_unit_cube); s_cube_ready = false; }
}

static void ensure_material(void)
{
    if (!s_mat_ready)
    {
        s_mat = LoadMaterialDefault();
        s_mat_ready = true;
    }
}

// textured axis-aligned box via a shared unit cube mesh
// (raylib 6.x removed DrawCubeTexture, this is the replacement)
static void ensure_cube(void)
{
    if (s_cube_ready) return;
    static Vector3 verts[24], norms[24];
    static Vector2 uvs[24];
    static unsigned short idx[36];
    struct { Vector3 n; Vector3 a, b, c, d; } faces[6] = {
        { {0,0, 1}, {-0.5f,-0.5f, 0.5f}, { 0.5f,-0.5f, 0.5f}, { 0.5f, 0.5f, 0.5f}, {-0.5f, 0.5f, 0.5f} },
        { {0,0,-1}, { 0.5f,-0.5f,-0.5f}, {-0.5f,-0.5f,-0.5f}, {-0.5f, 0.5f,-0.5f}, { 0.5f, 0.5f,-0.5f} },
        { { 1,0,0}, { 0.5f,-0.5f, 0.5f}, { 0.5f,-0.5f,-0.5f}, { 0.5f, 0.5f,-0.5f}, { 0.5f, 0.5f, 0.5f} },
        { {-1,0,0}, {-0.5f,-0.5f,-0.5f}, {-0.5f,-0.5f, 0.5f}, {-0.5f, 0.5f, 0.5f}, {-0.5f, 0.5f,-0.5f} },
        { {0, 1,0}, {-0.5f, 0.5f, 0.5f}, { 0.5f, 0.5f, 0.5f}, { 0.5f, 0.5f,-0.5f}, {-0.5f, 0.5f,-0.5f} },
        { {0,-1,0}, {-0.5f,-0.5f,-0.5f}, { 0.5f,-0.5f,-0.5f}, { 0.5f,-0.5f, 0.5f}, {-0.5f,-0.5f, 0.5f} },
    };
    for (int i = 0; i < 6; i++)
    {
        Vector3 *v = &verts[i * 4];
        v[0] = faces[i].a; v[1] = faces[i].b; v[2] = faces[i].c; v[3] = faces[i].d;
        for (int j = 0; j < 4; j++)
        {
            norms[i * 4 + j] = faces[i].n;
            uvs[i * 4 + j] = (Vector2){ (j == 1 || j == 2) ? 1.0f : 0.0f,
                                        (j >= 2) ? 0.0f : 1.0f };
        }
        unsigned short *ix = &idx[i * 6];
        ix[0] = i * 4 + 0; ix[1] = i * 4 + 1; ix[2] = i * 4 + 2;
        ix[3] = i * 4 + 0; ix[4] = i * 4 + 2; ix[5] = i * 4 + 3;
    }
    Mesh m = { 0 };
    m.vertexCount = 24;
    m.triangleCount = 12;
    m.vertices = RL_MALLOC(24 * sizeof(Vector3));
    m.normals = RL_MALLOC(24 * sizeof(Vector3));
    m.texcoords = RL_MALLOC(24 * sizeof(Vector2));
    m.indices = RL_MALLOC(36 * sizeof(unsigned short));
    memcpy(m.vertices, verts, sizeof(verts));
    memcpy(m.normals, norms, sizeof(norms));
    memcpy(m.texcoords, uvs, sizeof(uvs));
    memcpy(m.indices, idx, sizeof(idx));
    UploadMesh(&m, false);
    s_unit_cube = m;
    s_cube_ready = true;
}

static void draw_textured_box(Vector3 center, Vector3 size, Texture2D *tex, Color tint)
{
    ensure_material();
    ensure_cube();
    s_mat.maps[MATERIAL_MAP_DIFFUSE].texture = *tex;
    s_mat.maps[MATERIAL_MAP_DIFFUSE].color = tint;
    Matrix mat = MatrixMultiply(MatrixScale(size.x, size.y, size.z),
                                MatrixTranslate(center.x, center.y, center.z));
    DrawMesh(s_unit_cube, s_mat, mat);
}

// flat quad helper: lies in the wall plane, facing along the given yaw
// (wall buys must NOT rotate with the camera - a billboard spins through
// walls at grazing angles; this quad is fixed to the wall)
static void ensure_quad(void)
{
    if (s_quad_ready) return;
    static Vector3 verts[4] = {
        { -0.5f, -0.5f, 0 }, { 0.5f, -0.5f, 0 }, { 0.5f, 0.5f, 0 }, { -0.5f, 0.5f, 0 }
    };
    static Vector3 norms[4] = { {0,0,1},{0,0,1},{0,0,1},{0,0,1} };
    static Vector2 uvs[4] = { {0,1},{1,1},{1,0},{0,0} };
    static unsigned short idx[6] = { 0,1,2, 0,2,3 };

    Mesh m = { 0 };
    m.vertexCount = 4;
    m.triangleCount = 2;
    m.vertices = RL_MALLOC(4 * sizeof(Vector3));
    m.normals = RL_MALLOC(4 * sizeof(Vector3));
    m.texcoords = RL_MALLOC(4 * sizeof(Vector2));
    m.indices = RL_MALLOC(6 * sizeof(unsigned short));
    memcpy(m.vertices, verts, sizeof(verts));
    memcpy(m.normals, norms, sizeof(norms));
    memcpy(m.texcoords, uvs, sizeof(uvs));
    memcpy(m.indices, idx, sizeof(idx));
    UploadMesh(&m, false);
    s_unit_quad = m;
    s_quad_ready = true;
}

// draw a quad pinned to a wall: face 0=+Z 1=-Z 2=+X 3=-X (wall normal),
// pushed `off` metres along that normal so it floats just in front of
// the surface and can never clip into the wall or z-fight with it
static void draw_wall_quad(Vector3 center, int face, float off,
                           float size, Texture2D *tex, Color tint)
{
    ensure_quad();
    s_mat.maps[MATERIAL_MAP_DIFFUSE].texture = *tex;
    s_mat.maps[MATERIAL_MAP_DIFFUSE].color = tint;

    // yaw that points the quad's +Z normal along the wall normal
    float yaw = 0.0f;
    Vector3 push = { 0 };
    switch (face)
    {
        case 0:  yaw = 0.0f;           push = (Vector3){ 0, 0,  off }; break; // +Z
        case 1:  yaw = PI;             push = (Vector3){ 0, 0, -off }; break; // -Z
        case 2:  yaw = PI * 0.5f;      push = (Vector3){  off, 0, 0 }; break; // +X
        default: yaw = -PI * 0.5f;     push = (Vector3){ -off, 0, 0 }; break; // -X
    }
    Vector3 c = Vector3Add(center, push);
    Matrix mat = MatrixMultiply(
        MatrixScale(size, size, 1.0f),
        MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(c.x, c.y, c.z)));
    DrawMesh(s_unit_quad, s_mat, mat);
}

static void flower_update(float dt);   // quiet grave detail (bottom)
static void flower_draw(void);

// Only relocate once the paid offer is resolved and the lid has shut.
static void box_closed(int idx)
{
    MysteryBoxState *st=&g_mbox[idx];
    if (!st->active) return;
    if (st->uses >= st->move_after && g.map.mbox_count > 1)
    {
        st->roll_t = 0;
        st->offer_t = 0;
        st->offer_weapon = -1;
        st->active = false;
        int next;
        do { next = GetRandomValue(0, g.map.mbox_count - 1); }
        while (next == idx);
        g_mbox[next].active = true;
        g_mbox[next].uses = 0;
        g_mbox[next].move_after = GetRandomValue(g_tun.box_move_uses_min,
                                                  g_tun.box_move_uses_max);
    }
}

void world_update(float dt)
{
    flower_update(dt);
    for (int i = 0; i < g.map.barrier_count; i++)
    {
        Barrier *b = &g.map.barriers[i];
        b->split_time = fmaxf(0, b->split_time - dt);
    }
    for (int i = 0; i < g.map.mbox_count; i++)
    {
        MysteryBoxState *st = &g_mbox[i];
        if (st->roll_t > 0)
        {
            st->roll_t -= dt;
            if (st->roll_t <= 0)
            {
                st->offer_t = g_tun.box_offer_time;
                sfx_play("box_open", 0.9f, 1.0f);
            }
        }
        else if (st->offer_t > 0)
        {
            st->offer_t -= dt;
            if (st->offer_t <= 0)
            {
                st->offer_weapon = -1;   // offer expired, box closed
                TraceLog(LOG_INFO, "BOX: offer expired");
            }
        }
        float before=st->lid_angle;
        bool opening=st->roll_t>0 || st->offer_t>0;
        st->lid_angle=clampf(before+dt*(opening?1.95f:-2.7f),0,1);
        if (before>0 && st->lid_angle<=0)
        {
            sfx_play_at("box_latch",g.map.mboxes[i].pos,.72f);
            box_closed(i);
        }
    }
}

static void snow_update_draw(float dt);   // defined at the bottom of world.c

static void chest_lid(Matrix hinge,float x,float y,float z,float w,float h,float d,Texture2D *tex,Color tint)
{
    Matrix piece=MatrixMultiply(MatrixScale(w,h,d),MatrixTranslate(x,y,z));
    s_mat.maps[MATERIAL_MAP_DIFFUSE].texture=*tex;
    s_mat.maps[MATERIAL_MAP_DIFFUSE].color=tint;
    DrawMesh(s_unit_cube,s_mat,MatrixMultiply(piece,hinge));
}

void world_draw(const GameMap *m)
{
    ensure_material();
    ensure_cube();
    scenery_draw(m, s_mat, s_unit_cube);

    // Open slits show the hands and face. Orient planks in local space so
    // grain, pitching motion and debris agree for all four wall normals.
    s_mat.maps[MATERIAL_MAP_DIFFUSE].texture = *assets_tex("barrier_board");
    s_mat.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
    for (int i = 0; i < m->barrier_count; i++)
    {
        const Barrier *b = &m->barriers[i];
        Vector3 out = barrier_outward(b);
        Matrix wall = MatrixMultiply(MatrixRotateY(atan2f(out.x, out.z)),
                                    MatrixTranslate(b->pos.x, b->pos.y, b->pos.z));
        for (int k = 0; k < b->boards; k++)
        {
            s_mat.maps[MATERIAL_MAP_DIFFUSE].color = (k % 2) ?
                (Color){183,158,132,255} : (Color){195,178,151,255};
            float y = board_height(k);
            float pull = k == b->boards - 1 ? clampf((b->tear_accum - 0.69f)*3.3f, 0, 1) : 0;
            Matrix plank = MatrixScale(b->size.x + 0.15f, 0.174f, 0.074f);
            plank = MatrixMultiply(plank, MatrixRotateZ((k%2 ? 0.039f : -0.029f) + 0.09f*pull));
            plank = MatrixMultiply(plank, MatrixRotateY(-0.15f*pull));
            plank = MatrixMultiply(plank, MatrixTranslate(0, y - 0.055f*pull, 0.025f + 0.101f*pull));
            DrawMesh(s_unit_cube, s_mat, MatrixMultiply(plank, wall));
        }
        if (b->split_time > 0)
        {
            float t = 0.48f - b->split_time;
            for (int side = -1; side <= 1; side += 2)
            {
                float y = b->split_y + 0.37f*t - 8.2f*t*t;
                Matrix chunk = MatrixScale(b->size.x*0.49f, 0.174f, 0.071f);
                chunk = MatrixMultiply(chunk, MatrixRotateZ(side*4.3f*t));
                chunk = MatrixMultiply(chunk, MatrixRotateX(5.2f*t));
                chunk = MatrixMultiply(chunk, MatrixTranslate(side*b->size.x*0.25f, y, 0.13f + t));
                DrawMesh(s_unit_cube, s_mat, MatrixMultiply(chunk, wall));
            }
        }
    }

    s_mat.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;

    // ---- buyable doors (drawn only while closed) ----
    Texture2D *door_tex = assets_tex("door");
    for (int i = 0; i < m->door_count; i++)
    {
        const Door *d = &m->doors[i];
        if (d->open) continue;
        Vector3 at = { d->pos.x, d->pos.y + 1.15f, d->pos.z };
        if (d->face <= 1)
        {
            draw_textured_box(at, (Vector3){ d->width, 2.3f, 0.14f }, door_tex, WHITE);
            DrawCubeWires(at, d->width, 2.32f, 0.18f, (Color){ 120, 90, 60, 255 });
        }
        else
        {
            draw_textured_box(at, (Vector3){ 0.14f, 2.3f, d->width }, door_tex, WHITE);
            DrawCubeWires(at, 0.18f, 2.32f, d->width, (Color){ 120, 90, 60, 255 });
        }
    }

    // ---- perk machines (config-driven: perks.cfg texture + glow) ----
    for (int i = 0; i < m->perk_count; i++)
    {
        const PerkMachine *p = &m->perks[i];
        const PerkDef *pd = perks_get(p->type);
        if (!pd) continue;
        Vector3 at = { p->pos.x, p->pos.y + 1.0f, p->pos.z };
        draw_textured_box(at, (Vector3){ 0.9f, 2.0f, 0.6f },
                          assets_tex(pd->tex), WHITE);
        float pulse = 0.5f + 0.5f * sinf(g.time * 2.4f + i);
        Color glow = pd->glow;
        // fully doubled machines go dim; upgradeable ones pulse brighter
        if (perk_owned_double(p->type)) pulse *= 0.25f;
        // hard mode: machines keep a faint glow so objectives are findable
        if (hard_mode()) pulse = fmaxf(pulse, hard_glow());
        glow.a = (unsigned char)(90 + 120 * pulse);
        DrawCube(Vector3Add(at, (Vector3){0,-0.945f,0}), 0.94f, .12f, 0.65f, (Color){31,36,39,255});
        DrawCube(Vector3Add(at, (Vector3){0,0.945f,0}), 0.94f, .12f, 0.65f, (Color){46,45,43,255});
        DrawCube(Vector3Add(at, (Vector3){0,0.895f,0}), 0.96f, .04f, 0.67f, glow);

        Texture2D *badge=perk_badge(p->type);
        if (badge)
        {
            // Cover the old monogram without obscuring the lower nameplate.
            Vector3 sign=Vector3Add(at,(Vector3){0,.438f,0});
            DrawCube(sign,.924f,.75f,.624f,(Color){157,118,69,255});
            DrawCube(sign,.93f,.718f,.63f,ColorLerp((Color){10,15,20,255},pd->glow,.13f));
            for (int j=-1;j<=1;j++)
                DrawCube(Vector3Add(sign,(Vector3){0,j*.043f,0}),.86f-.06f*abs(j),.012f,.632f,
                         (Color){202,166,98,255});
            // Finish the backing before the transparent parts of the cap write depth.
            rlDrawRenderBatchActive();
            for (int face=0;face<4;face++)
                draw_wall_quad(sign,face,face<2 ? .319f : .468f,face<2 ? .69f : .56f,badge,WHITE);
        }

        // An open soda bay, visible from both faces.
        for (int side=-1;side<=1;side+=2)
        {
            Vector3 tray=Vector3Add(at,(Vector3){0,-.37f,side*.319f});
            DrawCube(tray,.57f,.37f,.062f,(Color){18,25,30,255});
            DrawCube(Vector3Add(tray,(Vector3){0,-.15f,side*.065f}),.61f,.06f,.23f,(Color){97,93,76,255});
            DrawCube(Vector3Add(tray,(Vector3){0,.18f,side*.034f}),.53f,.036f,.06f,pd->glow);
            DrawCube(Vector3Add(tray,(Vector3){side*.36f,.07f,0}),.088f,.1f,.064f,pd->glow);
        }
    }
    crew_dispense();

    // ---- Hexforge machine (replaces Pack-a-Punch) ----
    if (m->has_pap)
    {
        Vector3 at = { m->pap_pos.x, m->pap_pos.y + 1.1f, m->pap_pos.z };
        draw_textured_box(at, (Vector3){ 1.3f, 2.2f, 0.8f }, assets_tex("hexforge"), WHITE);
        float pulse = 0.5f + 0.5f * sinf(g.time * 3.2f);
        if (hard_mode()) pulse = fmaxf(pulse, hard_glow());
        Color glow = { 255, 150, 40, (unsigned char)(100 + 120 * pulse) };
        DrawCube(Vector3Add(at, (Vector3){0,-1.045f,0}), 1.36f, .12f, 0.86f, (Color){31,36,39,255});
        DrawCube(Vector3Add(at, (Vector3){0,1.045f,0}), 1.36f, .12f, 0.86f, (Color){46,45,43,255});
        DrawCube(Vector3Add(at, (Vector3){0,0.995f,0}), 1.38f, .04f, 0.88f, glow);
    }

    // ---- wall buys: glowing chalk icons, flat on the wall ----
    Texture2D *chalk = assets_tex("wallbuy_chalk");
    for (int i = 0; i < m->wallbuy_count; i++)
    {
        const WallBuy *w = &m->wallbuys[i];
        const WeaponDef *def = weapons_get(w->weapon);
        if (!def) continue;

        // flat chalk quad pinned to the wall plane, floating a little off
        // the surface (draw_wall_quad pushes along the wall normal), so it
        // can never clip through the wall or z-fight with it
        Vector3 c = w->pos;
        c.y += 0.15f;   // chalk art is drawn bottom-heavy; lift slightly
        draw_wall_quad(c, w->face, 0.06f, WALLBUY_ICON_SIZE, chalk,
                       (Color){ 235, 230, 210, 200 });

        // soft glow pulse (plate oriented to the wall, not sticking out)
        float pulse = 0.5f + 0.5f * sinf(g.time * 2.0f + i);
        Vector3 glow = c;
        float geps = 0.09f;
        if (w->face == 0) glow.z += geps;
        else if (w->face == 1) glow.z -= geps;
        else if (w->face == 2) glow.x += geps;
        else glow.x -= geps;
        Color glow_col = { 120 + (int)(60 * pulse), 100, 40, 60 };
        if (w->face == 0 || w->face == 1)
            DrawCube(glow, 1.0f, 0.7f, 0.02f, glow_col);
        else
            DrawCube(glow, 0.02f, 0.7f, 1.0f, glow_col);
    }

    // Long travel chest. Both end caps, the bands and the clasp follow
    // the same rear hinge as the lid. Mark the seam only during a roll.
    Texture2D *box_tex = assets_tex("mystery_box");
    for (int i=0;i<m->mbox_count;++i)
    {
        const MysteryBoxLoc *loc=&m->mboxes[i];
        MysteryBoxState *st=&g_mbox[i];
        if (!st->active && !firesale_active() && st->roll_t<=0 && st->offer_t<=0 && !st->lid_angle) continue;
        Vector3 p=loc->pos;
        Color bronze={149,103,54,255}, iron={42,42,45,255};
        Color glow=firesale_active() ? (Color){255,137,38,255} : (Color){86,204,236,255};
        draw_textured_box(p,(Vector3){2.18f,.64f,.83f},box_tex,WHITE);
        DrawCube(Vector3Add(p,(Vector3){0,-.31f,0}),2.25f,.081f,.87f,iron);
        DrawCube(Vector3Add(p,(Vector3){0,.32f,0}),2.1f,.041f,.79f,iron);
        if (st->lid_angle>.015f)
        {
            DrawCube(Vector3Add(p,(Vector3){0,.345f,0}),1.99f,.018f,.67f,glow);
            DrawCube(Vector3Add(p,(Vector3){0,.36f,0}),1.91f,.02f,.59f,iron);
        }
        float open=st->lid_angle;
        float angle=-1.85f*open*open*(3-2*open);
        Matrix hinge=MatrixMultiply(MatrixRotateX(angle),MatrixTranslate(p.x,p.y+.335f,p.z-.41f));
        chest_lid(hinge,0,.066f,.41f,2.24f,.15f,.89f,box_tex,(Color){186,144,105,255});
        for (int sign=-1;sign<=1;sign+=2)
        {
            for (int k=0;k<2;k++)
            {
                float x=(k?.76f:1.074f)*sign;
                DrawCube(Vector3Add(p,(Vector3){x,0,0}),.08f,.65f,.87f,bronze);
                chest_lid(hinge,x,.065f,.41f,.085f,.188f,.93f,box_tex,bronze);
                for (int side=-1;side<=1;side+=2)
                    DrawCube(Vector3Add(p,(Vector3){x,.19f,side*.44f}),.04f,.04f,.022f,iron);
            }
            DrawCube(Vector3Add(p,(Vector3){0,.157f,sign*.434f}),.245f,.269f,.055f,bronze);
            DrawCube(Vector3Add(p,(Vector3){0,.157f,sign*.467f}),.082f,.11f,.028f,iron);
        }
        chest_lid(hinge,0,-.028f,.887f,.149f,.26f,.052f,box_tex,bronze);
        if ((st->offer_t>0 || st->roll_t>0) && open>.63f)
        {
            float t=clampf((open-.63f)/.37f,0,1);
            int count=crew_count();
            int idx=st->offer_t>0 ? st->offer_weapon : (int)(st->roll_t*8)% (count ? count : 1);
            float rise=st->offer_t>0 ? clampf((g_tun.box_offer_time-st->offer_t)*2.8f,0,1) : 0;
            Vector3 at=Vector3Add(p,(Vector3){0,.35f+t*(.4f+.32f*rise+.037f*sinf(g.time*4)),.1f});
            crew_offer(idx,at,t*(.79f+.37f*rise));
        }
    }

    flower_draw();
    // light snowfall pass (camera-relative, settings-togglable)
    snow_update_draw(g.frame_time);
}

// ---------------------------------------------------------------------------
// Mystery box location logic (Snow Drop): the box starts at one random
// location per map, moves after a random number of uses (config range),
// and Fire Sale makes every location active and the box dirt cheap.
// ---------------------------------------------------------------------------
static bool s_firesale = false;
static float s_firesale_t = 0.0f;

bool firesale_active(void) { return s_firesale; }
float firesale_time_left(void) { return s_firesale_t; }
void firesale_start(void)
{
    s_firesale = true;
    s_firesale_t = g_tun.firesale_time;
    sfx_play("box_jingle", 1.0f, 1.3f);
}

void firesale_update(float dt)
{
    if (!s_firesale) return;
    s_firesale_t -= dt;
    if (s_firesale_t <= 0.0f) s_firesale = false;
}

void world_reset_boxes(void)
{
    s_firesale = false;
    s_firesale_t = 0.0f;
    for (int i = 0; i < g.map.mbox_count; i++)
    {
        g_mbox[i].lid_angle = 0;
        g_mbox[i].active = false;
        g_mbox[i].roll_t = g_mbox[i].offer_t = 0.0f;
        g_mbox[i].offer_weapon = -1;
        g_mbox[i].uses = 0;
        g_mbox[i].move_after = GetRandomValue(g_tun.box_move_uses_min,
                                              g_tun.box_move_uses_max);
    }
    if (g.map.mbox_count > 0)
        g_mbox[GetRandomValue(0, g.map.mbox_count - 1)].active = true;
}

int box_cost_now(void)
{
    return s_firesale ? g_tun.firesale_cost : g_tun.box_cost;
}

bool box_nearest(float max_dist, int *out_idx, Vector3 *out_pos)
{
    int best = -1;
    float bd = max_dist;
    for (int i = 0; i < g.map.mbox_count; i++)
    {
        if (!g_mbox[i].active && !s_firesale) continue;
        float d = Vector3Distance(g.map.mboxes[i].pos, g_player.pos);
        if (d < bd) { bd = d; best = i; }
    }
    if (best < 0) return false;
    if (out_idx) *out_idx = best;
    if (out_pos) *out_pos = g.map.mboxes[best].pos;
    return true;
}

void box_start_roll(int idx)
{
    if (idx < 0 || idx >= g.map.mbox_count) return;
    MysteryBoxState *st = &g_mbox[idx];
    st->roll_t = g_tun.box_roll_time;
    st->offer_weapon = weapons_random_box_pick();
    st->uses++;
    sfx_play_at("box_latch",g.map.mboxes[idx].pos,.81f);
}

// ---------------------------------------------------------------------------
// Frozen Railroad: the train event. A subway train sweeps the track lane
// every m->train_period seconds, killing every zombie standing on the
// tracks (and the player, if they do not step off in time).
// ---------------------------------------------------------------------------
static float s_train_t = 0.0f;     // countdown to the next pass
static float s_train_x = 0.0f;     // current nose position (sweeps z)
static bool s_train_live = false;

// ON-THE-RAILS strike train: launched when the capture completes. It
// crosses the whole map along the track lane at high speed and hits
// the player hard enough to end the run.
static float s_strike_x = -999.0f;
static bool  s_strike_live = false;
static float s_strike_speed = 60.0f;    // m/s - visibly VERY fast

void train_reset(void) { s_train_t = 6.0f; s_train_live = false;
    s_strike_x = -999.0f; s_strike_live = false; }

void rails_train_strike(void)
{
    if (s_strike_live) return;
    s_strike_live = true;
    s_strike_x = -80.0f;
    // arrival roar: the only warning
    sfx_play_at("zombie_land", g_player.pos, 1.0f);
}

void rails_strike_update(float dt, const GameMap *m)
{
    if (!s_strike_live) return;
    s_strike_x += s_strike_speed * dt;

    // hits the captured player wherever they stand on the lane
    if (player_on_rails() &&
        g_player.pos.x > s_strike_x - 1.5f && g_player.pos.x < s_strike_x + 2.0f)
    {
        s_strike_live = false;          // the run ends - the train moves on
        player_rails_force_end();
    }
    // also flattens zombies on the way through (it IS a train)
    zombies_train_sweep(m->train_z0, m->train_z1, s_strike_x - 1.0f, s_strike_x + 20.0f);

    if (s_strike_x > 90.0f)
        s_strike_live = false;
}

void rails_strike_draw(const GameMap *m)
{
    if (!s_strike_live) return;
    float z = (m->train_z0 + m->train_z1) * 0.5f;
    float y = m->junction ? -3.6f : 0;
    for (int car = 0; car < 2; car++)
    {
        float x = s_strike_x - car * 14.0f;
        DrawCube((Vector3){ x, y+1.8f, z }, 13.0f, 3.0f, 2.8f, (Color){ 70, 82, 92, 255 });
        DrawCube((Vector3){ x, y+2.4f, z + 1.42f }, 11.0f, 0.9f, 0.06f, (Color){ 160, 175, 190, 255 });
        DrawCube((Vector3){ x, y+2.4f, z - 1.42f }, 11.0f, 0.9f, 0.06f, (Color){ 160, 175, 190, 255 });
        DrawCube((Vector3){ x, y+0.7f, z }, 13.0f, 0.4f, 2.9f, (Color){ 150, 40, 40, 255 });
    }
    // bright headlight so the player SEES it hit them
    DrawCube((Vector3){ s_strike_x + 6.8f, y+2.2f, z }, 0.8f, 1.2f, 2.2f,
             (Color){ 255, 255, 220, 255 });
}

void train_update(float dt, const GameMap *m)
{
    if (!m->has_train) return;

    if (!s_train_live)
    {
        s_train_t -= dt;
        if (s_train_t <= 0.0f)
        {
            s_train_live = true;
            s_train_x = -60.0f;            // enters from beyond the west portal
            sfx_play("box_jingle", 1.0f, 0.4f);   // rumble stand-in
        }
        return;
    }

    s_train_x += m->train_speed * dt;

    // sweep the track lane: everything between train_z0..train_z1 at the
    // train's z position dies. The train runs along X; the lane spans Z.
    // (The map's track lane is z in [train_z0, train_z1].)
    float half_len = 30.0f;                // cars behind the nose
    float zc = m->train_z0;               // the track centre line
    (void)zc;

    // kill zombies on the tracks while the train passes over their x
    zombies_train_sweep(m->train_z0, m->train_z1,
                        s_train_x - 2.0f, s_train_x + half_len);

    // the player too - the tracks are lethal when the train is coming
    // (a player riding the boarding train is aboard, not on the rails)
    if (!player_is_down() && !player_riding_train() &&
        g_player.pos.z >= m->train_z0 && g_player.pos.z <= m->train_z1 &&
        g_player.pos.x >= s_train_x - 2.0f && g_player.pos.x <= s_train_x + half_len)
    {
        player_damage_hit();
        player_damage_hit();
    }

    if (s_train_x > 60.0f)
    {
        s_train_live = false;
        s_train_t = m->train_period;
    }
}

void train_draw(const GameMap *m)
{
    if (!m->has_train || !s_train_live) return;

    // lead car + three cars behind, all moving along +X
    float z = m->train_z0;                 // track centre
    for (int car = 0; car < 4; car++)
    {
        float x = s_train_x - car * 14.0f;
        if (x < -70.0f) continue;
        // body
        DrawCube((Vector3){ x, 1.8f, z }, 13.0f, 3.0f, 2.8f,
                 (Color){ 70, 82, 92, 255 });
        // frosty window band
        DrawCube((Vector3){ x, 2.4f, z + 1.42f }, 11.0f, 0.9f, 0.06f,
                 (Color){ 160, 175, 190, 255 });
        DrawCube((Vector3){ x, 2.4f, z - 1.42f }, 11.0f, 0.9f, 0.06f,
                 (Color){ 160, 175, 190, 255 });
        // red band
        DrawCube((Vector3){ x, 0.7f, z }, 13.0f, 0.4f, 2.9f,
                 (Color){ 150, 40, 40, 255 });
    }
    // headlight cone on the lead car (bright - the only light in hard!)
    DrawCube((Vector3){ s_train_x + 6.8f, 2.2f, z }, 0.8f, 1.2f, 2.2f,
             (Color){ 255, 255, 220, 255 });
}

// ---------------------------------------------------------------------------
// Light snowfall (maps with snow = 1, toggleable in settings).
// Camera-relative flakes that wrap around the player - no per-flake
// collision, cheap enough for any GPU.
// ---------------------------------------------------------------------------
#define SNOW_FLAKES 730

typedef struct Flake { float ox, oy, oz; float fall; float sway; } Flake;
static Flake s_flakes[SNOW_FLAKES];
static bool s_flakes_init = false;

static void snow_init(void)
{
    for (int i = 0; i < SNOW_FLAKES; i++)
    {
        s_flakes[i].ox = frand_range(-14.0f, 14.0f);
        s_flakes[i].oy = frand_range(0.0f, 12.0f);
        s_flakes[i].oz = frand_range(-14.0f, 14.0f);
        s_flakes[i].fall = frand_range(0.9f, 1.6f);
        s_flakes[i].sway = frand_range(0.0f, 6.28f);
    }
    s_flakes_init = true;
}

static void snow_update_draw(float dt)
{
    if (nightmare_mode())
    {
        if (!blizzard_outside()) return;
        // A periodic, wind-swept volume. Stable hashes keep weather out of
        // the encounter RNG. Depth testing hides streaks behind buildings.
        float time=g.time;
        float gust=9*time+1.6f*sinf(time*1.7f);
        Vector3 look=Vector3Normalize(Vector3Subtract(g_camera.target,g_camera.position));
        rlBegin(RL_TRIANGLES);
        for (unsigned i=1; i<=BLIZZARD_DENSITY; ++i)
        {
            unsigned seed=i*2654435761u;
            float x=fmodf((seed&1023)*.016f+gust,16)-8;
            float y=fmodf(((seed>>10)&1023)*.008f+time*(2.5f+.31f*(i%7)),8);
            float z=((seed>>20)&1023)*.015625f-8;
            Vector3 p=Vector3Add(g_player.pos,(Vector3){x,6-y,z+.4f*sinf(time+x)});
            if (p.y<g_player.pos.y-.2f) continue;
            Vector3 delta=Vector3Subtract(p,g_camera.position);
            float depth=Vector3DotProduct(look,delta);
            if (depth<.42f || depth>NIGHT_VISIBILITY) continue;
            // Each flake is a tapered ribbon aligned with its wind vector.
            // Limit its projected width when it passes close to the eye.
            float scale=clampf(depth*.46f,.16f,1);
            Vector3 drift={.063f+.015f*(i%7),-.026f-.004f*(i%5),.016f};
            Vector3 tail=Vector3Subtract(p,Vector3Scale(drift,scale));
            Vector3 side=Vector3Scale(Vector3Normalize(Vector3CrossProduct(drift,look)),
                                      scale*(.004f+.0026f*(i%5)));
            rlColor4ub(166,203,222,39);
            rlVertex3f(tail.x,tail.y,tail.z);
            rlColor4ub(218,234,255,(unsigned char)(143+i%109));
            rlVertex3f(p.x-side.x,p.y-side.y,p.z-side.z);
            rlVertex3f(p.x+side.x,p.y+side.y,p.z+side.z);
        }
        rlEnd();
        return;
    }
    if (!g.map.snow || !g_settings.snow) return;
    if (!s_flakes_init) snow_init();

    for (int i = 0; i < SNOW_FLAKES; i++)
    {
        Flake *f = &s_flakes[i];
        f->oy -= f->fall * dt;
        f->sway += dt * 0.8f;
        if (f->oy < -1.0f) f->oy = 12.0f;    // wrap to the top
        Vector3 at = { g_player.pos.x + f->ox + sinf(f->sway) * 0.4f,
                       g_player.pos.y + f->oy,
                       g_player.pos.z + f->oz };
        if (g.map.junction && (at.z>g.map.out_max.z || at.z<g.map.out_min.z || g_player.riding)) continue;
        if (at.y < g.map.out_min.y && g.map.has_train) continue;
        if (fabsf(at.x) < 5.3f && fabsf(at.z) < 8.3f && at.y < 5.4f &&
            g.map.spawn_mode == SPAWN_GRAVES) continue;
        float size = 0.011f + 0.004f * (i % 5);
        DrawCube(at, size, size * 1.37f, size,
                 (Color){ 227, 239, 250, (unsigned char)(96 + (i % 6) * 20) });
    }
}

// ---------------------------------------------------------------------------
// A quiet decoration in St. Aldric's Rest: one grave far off the main
// path carries a small white drooping flower. Nothing marks it; there
// is no prompt for it. Anyone who rests their hand on that grave long
// enough hears a soft chime and sees a brief snow sparkle.
// ---------------------------------------------------------------------------
static float s_flower_hold = 0.0f;
static bool  s_flower_done = false;
static float s_flower_fx = 0.0f;

static Vector3 flower_pos(void)
{
    return (Vector3){ -21.0f, 0.45f, -21.0f };
}

static void flower_update(float dt)
{
    if (!g.map_loaded || g.map.perk_count == 0) return;
    if (strcmp(g.map.file, "cemetery.map") != 0) return;

    Vector3 p = flower_pos();
    float d = Vector3Distance((Vector3){ g_player.pos.x, 0, g_player.pos.z },
                              (Vector3){ p.x, 0, p.z });

    if (d < 1.4f && !player_is_down() && !g_player.collapsed)
    {
        if (binding_down(ACT_USE) || binding_down(ACT_USE_ALT))
        {
            s_flower_hold += dt;
            if (s_flower_hold >= 3.0f && !s_flower_done)
            {
                s_flower_done = true;    // once per session
                s_flower_fx = 1.0f;
                sfx_play("headshot", 0.4f, 1.6f);
                // pause, then open the reference in the default browser
                g.state = GS_PAUSED;
                EnableCursor();
                OpenURL("https://mlpfanart.fandom.com/wiki/Snowdrop_(character)");
            }
        }
        else if (!s_flower_done)
            s_flower_hold = fmaxf(0.0f, s_flower_hold - dt * 2.0f);
    }
    if (s_flower_fx > 0.0f) s_flower_fx -= dt * 0.5f;
}

static void flower_draw(void)
{
    if (strcmp(g.map.file, "cemetery.map") != 0) return;
    Vector3 p = flower_pos();
    // stem + drooping head: two thin cubes bent sideways
    DrawCube((Vector3){ p.x, p.y + 0.16f, p.z }, 0.025f, 0.32f, 0.025f,
             (Color){ 90, 130, 80, 255 });
    DrawCube((Vector3){ p.x + 0.035f, p.y + 0.30f, p.z },
             0.075f, 0.075f, 0.075f, (Color){ 245, 248, 252, 255 });
    // a faint sparkle right after the chime
    if (s_flower_fx > 0.0f)
    {
        float s = 0.2f + 0.3f * s_flower_fx;
        DrawCubeWires((Vector3){ p.x, p.y + 0.5f, p.z }, s, s, s,
                      (Color){ 240, 245, 255, (unsigned char)(200 * s_flower_fx) });
    }
}
