// world.c - static world rendering: textured map boxes, boarded barriers,
// wall-buy chalk outlines, mystery boxes with their roll animation.
#include "game.h"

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
        st->lid_angle = lerpf(st->lid_angle, (st->roll_t > 0 || st->offer_t > 0) ? 1.0f : 0.0f,
                              clampf(dt * 6.0f, 0, 1));
    }
}

static void snow_update_draw(float dt);   // defined at the bottom of world.c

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
            draw_textured_box(at, (Vector3){ d->width * 0.98f, 2.3f, 0.14f }, door_tex, WHITE);
            DrawCubeWires(at, d->width, 2.32f, 0.18f, (Color){ 120, 90, 60, 255 });
        }
        else
        {
            draw_textured_box(at, (Vector3){ 0.14f, 2.3f, d->width * 0.98f }, door_tex, WHITE);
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
    }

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

    // ---- mystery boxes (only the location that currently holds the box;
    //      during a Fire Sale every location shows one) ----
    Texture2D *box_tex = assets_tex("mystery_box");
    for (int i = 0; i < m->mbox_count; i++)
    {
        const MysteryBoxLoc *loc = &m->mboxes[i];
        MysteryBoxState *st = &g_mbox[i];
        bool show = st->active || firesale_active();
        if (!show) continue;

        // box body
        draw_textured_box(loc->pos, (Vector3){ 1.1f, 0.7f, 0.75f }, box_tex, WHITE);

        // beacon: bobbing glowing shard in a wire cage above the box, so the
        // box reads as special/interactable from anywhere on the map.
        // Fire Sale beacons burn orange so every box is easy to spot.
        Color beacon_wire = firesale_active()
            ? (Color){ 255, 160, 60, 255 } : (Color){ 90, 200, 255, 255 };
        Color beacon_core = firesale_active()
            ? (Color){ 255, 200, 120, 255 } : (Color){ 150, 220, 255, 255 };
        {
            float bob = 0.10f * sinf(g.time * 2.2f + i * 1.3f);
            Vector3 at = { loc->pos.x, loc->pos.y + 1.15f + bob, loc->pos.z };
            DrawCubeWires(at, 0.55f, 1.1f, 0.55f, beacon_wire);
            float core = hard_mode() ? 0.16f + hard_glow() * 0.2f : 0.16f;
            DrawCube(at, core, 0.30f, core, beacon_core);
        }

        // glowing seam when active
        if (st->roll_t > 0 || st->offer_t > 0)
        {
            float pulse = 0.6f + 0.4f * sinf(g.time * 8.0f);
            Color glow = (Color){ 120, 200, 255, (unsigned char)(120 * pulse) };
            DrawCubeWires((Vector3){ loc->pos.x, loc->pos.y + 0.4f, loc->pos.z },
                          1.15f, 0.85f, 0.8f, glow);
        }

        // the weapon on offer rises out of the box
        if (st->offer_t > 0)
        {
            const WeaponDef *def = weapons_get(st->offer_weapon);
            if (def)
            {
                float rise = clampf(1.0f - st->offer_t / g_tun.box_offer_time + 0.2f, 0.15f, 1.0f);
                float bob = 0.06f * sinf(g.time * 3.0f);
                Vector3 at = { loc->pos.x, loc->pos.y + 0.45f + rise * 0.55f + bob, loc->pos.z };
                float size = 0.5f + 0.2f * def->vm_len;
                DrawCube(at, 0.10f, 0.10f, size, def->tint);
                DrawCubeWires(at, 0.12f, 0.12f, size + 0.02f, (Color){ 140, 210, 255, 160 });
            }
        }
        else if (st->roll_t > 0)
        {
            // cycling: rapidly flipping weapon shapes
            int idx = (int)(st->roll_t * 12.0f) % 40;
            const WeaponDef *def = weapons_get(idx);
            if (def)
            {
                Vector3 at = { loc->pos.x, loc->pos.y + 0.6f, loc->pos.z };
                DrawCube(at, 0.10f, 0.10f, 0.4f + 0.4f * def->vm_len, def->tint);
            }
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
    // time to move? shut this one and pick a different location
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
    for (int car = 0; car < 2; car++)
    {
        float x = s_strike_x - car * 14.0f;
        DrawCube((Vector3){ x, 1.8f, z }, 13.0f, 3.0f, 2.8f, (Color){ 70, 82, 92, 255 });
        DrawCube((Vector3){ x, 2.4f, z + 1.42f }, 11.0f, 0.9f, 0.06f, (Color){ 160, 175, 190, 255 });
        DrawCube((Vector3){ x, 2.4f, z - 1.42f }, 11.0f, 0.9f, 0.06f, (Color){ 160, 175, 190, 255 });
        DrawCube((Vector3){ x, 0.7f, z }, 13.0f, 0.4f, 2.9f, (Color){ 150, 40, 40, 255 });
    }
    // bright headlight so the player SEES it hit them
    DrawCube((Vector3){ s_strike_x + 6.8f, 2.2f, z }, 0.8f, 1.2f, 2.2f,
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
        if (at.y < g.map.out_min.y && g.map.has_train) continue;
        if (fabsf(at.x) < 5.3f && fabsf(at.z) < 8.3f && at.y < 5.4f &&
            g.map.spawn_mode == SPAWN_GRAVES) continue;
        float size = 0.011f + 0.004f * (i % 5);
        DrawCube(at, size, size * 1.37f, size,
                 (Color){ 227, 239, 250, (unsigned char)(96 + (i % 6) * 20) });
    }
}

// ---------------------------------------------------------------------------
// Boarding ride: a train stops at station A, waits for the player to
// board, then rides to station B. Zombies from the current zone chase
// the train at a speed between runner (6.1) and the train (22) - they
// can never catch it. Non-boarders are simply left behind.
// ---------------------------------------------------------------------------
typedef enum { RIDE_APPROACH, RIDE_WAITING, RIDE_RIDING } RideState;
static int   s_ride_state = -1;     // -1 off (no train), else RideState
static float s_ride_t = 0.0f;       // state timer
static Vector3 s_ride_pos;

bool ride_train_at_station(void)
{
    return g.map.has_ride && s_ride_state == RIDE_WAITING;
}

Vector3 ride_board_pos(void) { return g.map.ride_a; }

float ride_speed_now(void)
{
    // the "train speed" zombies chase: faster than any runner (6.1),
    // slower than the actual train (22) - they never catch it
    return 12.0f;
}

bool player_try_board(void)
{
    if (!ride_train_at_station()) return false;
    float d = Vector3Distance((Vector3){ g.map.ride_a.x, 0, g.map.ride_a.z },
                              g_player.pos);
    if (d > 3.2f) return false;
    if (player_is_down() || player_on_rails()) return false;
    g_player.riding = true;
    s_ride_state = RIDE_RIDING;
    s_ride_t = 0.0f;
    s_ride_pos = g.map.ride_a;
    sfx_play("door_open", 1.0f, 0.8f);
    return true;
}

void ride_reset(void)
{
    s_ride_state = g.map.has_ride ? RIDE_APPROACH : -1;   // index into a countdown below
    s_ride_t = 6.0f;                       // short first wait at the south platform
    s_ride_pos = g.map.ride_a;
}

void ride_update(float dt)
{
    if (!g.map.has_ride) return;

    // off-state countdown -> the train arrives at station A
    if (s_ride_state == RIDE_APPROACH)
    {
        s_ride_t -= dt;
        if (s_ride_t <= 0.0f)
        {
            s_ride_state = RIDE_WAITING;
            s_ride_t = g.map.ride_wait;
            sfx_play_at("box_jingle", g.map.ride_a, 1.0f);   // arrival
        }
        return;
    }

    if (s_ride_state == RIDE_WAITING)
    {
        s_ride_t -= dt;
        if (s_ride_t <= 0.0f)
        {
            // leaves without the player - they are not harmed
            s_ride_state = RIDE_APPROACH;
            s_ride_t = g.map.ride_period;
        }
        return;
    }

    if (s_ride_state == RIDE_RIDING)
    {
        s_ride_t += dt;
        float t = clampf(s_ride_t / 6.0f, 0.0f, 1.0f);
        s_ride_pos = Vector3Lerp(g.map.ride_a, g.map.ride_b, t * t * (3 - 2 * t));
        g_player.pos = s_ride_pos;
        g_player.pos.y += 0.55f;
        g_player.vel = (Vector3){ 0, 0, 0 };

        if (t >= 1.0f)
        {
            // arrive: step off, the destination is now home
            s_ride_state = RIDE_APPROACH;
            s_ride_t = g.map.ride_period;
            g_player.riding = false;
            g_player.pos = (Vector3){ g.map.ride_b.x, 0.0f, g.map.ride_b.z };
            sfx_play("door_open", 1.0f, 1.1f);
        }
    }
}

void ride_draw(void)
{
    if (!g.map.has_ride) return;
    if (s_ride_state == RIDE_APPROACH || s_ride_state < 0) return;
    Vector3 pos = (s_ride_state == RIDE_WAITING) ? g.map.ride_a : s_ride_pos;
    Vector3 axis = Vector3Subtract(g.map.ride_b, g.map.ride_a);
    Matrix train = MatrixMultiply(MatrixRotateY(atan2f(axis.x, axis.z)),
                                   MatrixTranslate(pos.x, pos.y, pos.z));
    ensure_cube();
    ensure_material();
    s_mat.maps[MATERIAL_MAP_DIFFUSE].texture = *assets_tex("train_side");
    // Open-sided electric shuttle. The rider stands on the deck between posts.
    for (int i = 0; i < 2; i++)
    {
        s_mat.maps[MATERIAL_MAP_DIFFUSE].color = i ? LIGHTGRAY : WHITE;
        Matrix part = MatrixMultiply(MatrixScale(2.75f, i ? .24f : .52f, 7.4f),
                                     MatrixTranslate(0, i ? 3.1f : .29f, 0));
        DrawMesh(s_unit_cube, s_mat, MatrixMultiply(part, train));
    }
    for (int side = -1; side <= 1; side += 2)
        for (int end = -1; end <= 1; end += 2)
        {
            Vector3 p = { side * 1.26f, 1.75f, end * 3.5f };
            DrawCube(Vector3Transform(p, train), .14f, 2.6f, .14f, (Color){115,60,44,255});
            p.y = 2.84f;
            DrawCube(Vector3Transform(p, train), .19f, .21f, .19f, (Color){255,207,110,255});
        }
}

bool player_riding_train(void) { return g_player.riding; }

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
        if (IsKeyDown(KEY_F))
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
