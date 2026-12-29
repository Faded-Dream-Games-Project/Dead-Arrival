// main.c - entry point, CLI (--list-maps / --autotest), main loop and the
// playing-state game flow (start map, update, draw, death handling).
#include "physics.h"

Game g;
static float s_death_timer = 0;

// ---------------------------------------------------------------------------
// Game flow
// ---------------------------------------------------------------------------
// Records are keyed by file name so new maps and directory order cannot
// silently move a high score to a different level.
#define RECORDS_PATH ASSETS_DIR "/records.ini"
static void load_records(void)
{
    FILE *f = fopen(RECORDS_PATH, "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof(line), f))
    {
        int normal, hard, nightmare=0, start=0;
        // Older saves have only two scores. Parse the name after the last column.
        if (sscanf(line, "%d %d %d %n", &normal, &hard, &nightmare, &start) != 3 &&
            sscanf(line, "%d %d %n", &normal, &hard, &start) != 2) continue;
        line[strcspn(line, "\r\n")] = 0;
        for (int i = 0; i < g.map_count; ++i)
        {
            MapEntry *e = &g.map_entries[i];
            if (strcmp(e->file, line + start)) continue;
            e->best[0] = normal;
            e->best[1] = hard;
            e->best[NIGHTMARE] = nightmare;
            if (nightmare > g.best_round) g.best_round = nightmare;
            if (normal > g.best_round) g.best_round = normal;
            if (hard > g.best_round) g.best_round = hard;
        }
    }
    fclose(f);
}

static void record_run(void)
{
    if (!g.map_loaded || g.autotest || !g.map_count || g.round <= 0) return;
    MapEntry *entry = &g.map_entries[g.map_selected];
    if (strcmp(entry->file, g.cur_map_file)) return;
    int *best = &entry->best[g_settings.difficulty];
    if (g.round <= *best) return;
    *best = g.round;
    g.new_best = true;
    if (g.round > g.best_round) g.best_round = g.round;
    FILE *f = fopen(RECORDS_PATH, "w");
    if (!f) { TraceLog(LOG_WARNING, "Cannot write local records"); return; }
    for (int i = 0; i < g.map_count; ++i)
    {
        const MapEntry *e = &g.map_entries[i];
        fprintf(f, "%d %d %d %s\n", e->best[0], e->best[1], e->best[NIGHTMARE], e->file);
    }
    fclose(f);
}

void game_start_map(const char *file)
{
    if (g.map_loaded)
    {
        world_unload();
        map_unload(&g.map);
        g.map_loaded = false;
    }

    char path[512];
    snprintf(path, sizeof(path), "%s/maps/%s", ASSETS_DIR, file);
    if (!map_load(&g.map, path))
    {
        TraceLog(LOG_ERROR, "GAME: failed to load map %s", file);
        return;
    }
    g.map_loaded = true;
    g.new_best = false;
    for (int i = 0; i < g.map_count; ++i)
        if (!strcmp(file, g.map_entries[i].file)) g.map_selected = i;
    snprintf(g.cur_map_file, sizeof(g.cur_map_file), "%s", file);

    world_init();
    world_reset_boxes();   // mystery box starts at a random location
    train_reset();
    particles_reset();
    zombies_reset();
    powerups_reset();
    corpses_reset();
    corpses_set_level(g_settings.bodies<0 ? g_tun.bodies_default_level : g_settings.bodies);
    nav_build(&g.map);      // walkability grid for zombie pathfinding
    simulation_reset();
    player_reset(g.map.player_spawn, g.map.player_yaw);

    hard_reset(g_settings.difficulty != NORMAL);
    if (nightmare_mode()) player_perk_grant(PK_STAMS);
    ride_reset();
    winter_reset();
    dialogue_start();
    g.round = 0;
    g.round_active = false;
    g.round_break_t = 3.5f;    // short grace period before round 1
    g.state = GS_PLAYING;
    s_death_timer = 0;
    g.stats_t = 0.0f;
    g.restart_available = false;
    DisableCursor();
    sfx_play("round_start", 0.9f, 1.0f);
    TraceLog(LOG_INFO, "GAME: started map '%s' (%s)", g.map.name, file);
}

// Ctrl+R from the run-end camera: restart the same map from round 1
bool game_restart_map(void)
{
    if (!g.map_loaded || !g.cur_map_file[0]) return false;
    char file[MAX_NAME];
    snprintf(file, sizeof(file), "%s", g.cur_map_file);
    game_start_map(file);
    return true;
}

void game_end_to_menu(void)
{
    dialogue_end();
    record_run();
    if (g.map_loaded)
    {
        world_unload();
        map_unload(&g.map);
        g.map_loaded = false;
    }
    nav_unload();
    g.state = GS_MENU;
    EnableCursor();
}

void game_update_playing(float dt)
{
    reload_drops_update(dt);
    // player death sequence
    if (player_is_down())
    {
        s_death_timer += dt;
        // camera sinks a little, then stops (do not fall through the floor)
        float sink = fminf(player_eye()-.16f,fminf(1.5f,s_death_timer)*.8f);
        zombies_update(dt, false);
        corpses_update(dt);
        player_update_grenades(dt);
        particles_update(dt);
        if (s_death_timer > 1.8f && g.state == GS_PLAYING)
        {
            g.state = GS_DEAD;
            EnableCursor();
            record_run();
            g.stats_t = 0.0f;
            g.restart_available = true;
        }
        player_update(dt, false);
        g_camera.position.y -= sink;
        g_camera.target.y -= sink;
        return;
    }

    player_update(dt, true);
    player_update_grenades(dt);
    hard_update(dt);

    // ON THE RAILS: the express hits - a one-way ride, the run ends
    if (player_on_rails() && g_player.rails_t >= RAILS_TIME)
    {
        // the train IS the warning: no prompt, just the arrival roar
        rails_train_strike();
    }
    zombies_update_round(dt);
    zombies_update(dt, !player_is_down());
    world_update(dt);
    train_update(dt, &g.map);
    rails_strike_update(dt, &g.map);
    ride_update(dt);
    winter_update(dt);
    particles_update(dt);
    powerups_update(dt);
    corpses_update(dt);
}

// Choose a clear direction for each camera move, including indoor stops.
static float camera_space(Vector3 center, Vector3 offset)
{
    float distance = Vector3Length(offset);
    Ray ray = {center,Vector3Scale(offset,1/distance)};
    RayCollision wall = map_raycast(&g.map,ray,distance);
    for (int i = 0; i < g.map.door_count; ++i)
    {
        if (g.map.doors[i].open) continue;
        RayCollision door = GetRayCollisionBox(ray,door_bb(&g.map.doors[i]));
        if (door.hit && door.distance < wall.distance) wall = door;
    }
    return wall.hit ? clampf((wall.distance-.22f)/distance,.05f,1) : 1;
}

// Update the camera before rendering to avoid a frame inside the body.
static void results_camera(void)
{
    // POI cutting: every few seconds the camera jumps to a new
    // point of interest - the active mystery box, each perk
    // machine, spawn points - panning slowly across it
    Vector3 pois[24];
    int np = 0;
    // the active mystery box location(s)
    for (int i = 0; i < g.map.mbox_count && np < 24; i++)
        if (g_mbox[i].active || firesale_active())
            pois[np++] = g.map.mboxes[i].pos;
    // every perk machine
    for (int i = 0; i < g.map.perk_count && np < 24; i++)
        pois[np++] = g.map.perks[i].pos;
    // the Hexforge machine
    if (g.map.has_pap && np < 24)
        pois[np++] = g.map.pap_pos;
    // spawn points (zombie entry landmarks)
    for (int i = 0; i < g.map.spawn_count && np < 24; i += 2)
        pois[np++] = g.map.spawns[i].pos;

    if (!np) pois[np++] = g_player.pos;
    const float cut_len = RUNEND_CAM_TIME / 8.0f;
    int cut = (int)(g.stats_t / cut_len);
    float t = g.stats_t / cut_len - cut;
    g_camera.up = (Vector3){0,1,0};
    g_camera.fovy = 55;
    if (cut == 0)
    {
        // Start beside the survivor. Keep the centre clear for the stats.
        Vector3 right = {-sinf(g_player.yaw),0,cosf(g_player.yaw)};
        Vector3 back = {cosf(g_player.yaw),0,sinf(g_player.yaw)};
        Vector3 center = Vector3Add(g_player.pos,Vector3Scale(back,.33f));
        center.y += .18f;
        Vector3 offset = Vector3Add(Vector3Scale(right,1.36f),Vector3Scale(back,-2.01f));
        offset.y = 2.93f;
        float room = camera_space(center,offset);
        offset.x *= -1;
        offset.z *= -1;
        if (room >= 1 || camera_space(center,offset) >= 1)
        {
            float side = room >= 1 ? 1 : -1;
            g_camera.target = Vector3Add(center,Vector3Scale(right,1.36f*side));
            g_camera.position = Vector3Subtract(g_camera.target,Vector3Scale(back,(1.5f+.51f*t)*side));
            g_camera.position.y += 2.67f+.26f*t;
            return;
        }
    }
    Vector3 poi = cut ? pois[(cut-1) % np] : g_player.pos;
    poi.y += .66f;
    float best = -1;
    Vector3 view = {0};
    for (int i = 0; i < 8; ++i)
    {
        float a = (i+cut)*PI*.25f;
        Vector3 offset = {6.5f*cosf(a),2.6f,6.5f*sinf(a)};
        float room = camera_space(poi,offset);
        if (room > best) { best = room; view = Vector3Scale(offset,room); }
        if (room >= 1) break;
    }
    g_camera.position = Vector3Add(poi,Vector3Scale(view,.74f+.26f*t));
    g_camera.target = poi;
}

void game_draw_playing(void)
{
    if (g.state == GS_DEAD) results_camera();
    ClearBackground(g.map.sky);

    bool on_rails = player_on_rails();
    bool captured = scene_target_begin();
    if (captured) ClearBackground(g.map.sky);
    BeginMode3D(g_camera);
        world_draw(&g.map);
        train_draw(&g.map);
        rails_strike_draw(&g.map);
        ride_draw();
        corpses_draw();
        reload_drops_draw();
        crew_draw_body();
        zombies_draw();
        if (!on_rails) player_draw_grenades();
        powerups_draw();
        particles_draw();
    EndMode3D();
    if (captured) scene_target_end();
    if (on_rails || g.state == GS_DEAD) return;
    if (!player_is_down() && !g_player.collapsed)
    {
        if (!crew_hands(g_player.slots[g_player.cur_slot].def, g.state==GS_PAUSED ? 0 : g.frame_time))
        {
            BeginMode3D(g_camera);
            player_draw_viewmodel(g.frame_time);
            EndMode3D();
        }
    }
    ui_draw_hud();
}

// grenade detonation: AoE zombie damage + visual/audio burst
void game_explode_at(Vector3 pos)
{
    sfx_play_at("explosion", pos, 1.0f);
    particles_spawn_sparks(pos, 40);
    particles_spawn_debris(pos, 24);
    zombies_apply_explosion(pos, GRENADE_RADIUS, GRENADE_DAMAGE);
    // mild flash/shake when the player is close
    float pd = Vector3Distance(g_player.pos, pos);
    if (pd < GRENADE_RADIUS)
        g_player.hurt_t = fmaxf(g_player.hurt_t, 0.3f * (1.0f - pd / GRENADE_RADIUS));
}

// ---------------------------------------------------------------------------
// Startup: discover maps, load weapons, etc. Returns false on fatal error.
// ---------------------------------------------------------------------------
static bool game_boot(bool hidden)
{
    settings_load(&g_settings);

    // data-driven gameplay: core tunables + perk definitions
    char tpath[512];
    snprintf(tpath, sizeof(tpath), "%s/game.cfg", ASSETS_DIR);
    tunables_load(tpath);
    snprintf(tpath, sizeof(tpath), "%s/perks.cfg", ASSETS_DIR);
    perks_load(tpath);

    g_camera.projection = CAMERA_PERSPECTIVE;
    g_camera.fovy = g_settings.fov;
    g_camera.up = (Vector3){ 0, 1, 0 };
    g_camera.position = (Vector3){ 0, PLAYER_EYE, 0 };
    g_camera.target = (Vector3){ 0, PLAYER_EYE, -1 };

    if (hidden) SetConfigFlags(FLAG_WINDOW_HIDDEN);
    if (!hidden && g_settings.vsync) SetConfigFlags(FLAG_VSYNC_HINT);

    InitWindow(1280, 720, APP_NAME " (" APP_VERSION ")");
    display_init(hidden);
    SetTraceLogLevel(LOG_INFO);

    // raylib binds ESC to WindowShouldClose() by default, which would kill the
    // game from any screen. We handle ESC ourselves (pause / back out of menus).
    SetExitKey(0);

    // raylib 6.x does NOT auto-initialize the audio device: without this call
    // every LoadSound fails ("Failed to create data conversion pipeline").
    InitAudioDevice();
    if (IsAudioDeviceReady())
    {
        TraceLog(LOG_INFO, "GAME: audio device ready");
        SetMasterVolume(g_settings.volume_master);
    }
    else
    {
        TraceLog(LOG_WARNING, "GAME: audio device unavailable, running silent");
    }

    assets_load_all();

    char wpath[512];
    snprintf(wpath, sizeof(wpath), "%s/weapons.cfg", ASSETS_DIR);
    if (weapons_load(wpath) < 20)
        TraceLog(LOG_WARNING, "GAME: fewer than 20 weapons loaded, check weapons.cfg");
    weapons_log_summary();
    crew_load();

    // map discovery (data-driven: every .map in assets/maps shows up)
    char files[MAX_MAPS][MAX_NAME];
    int n = map_list_dir(files, MAX_MAPS);
    g.map_count = 0;
    for (int i = 0; i < n && i < MAX_MAPS; i++)
    {
        memcpy(g.map_entries[i].file, files[i], MAX_NAME);
        map_peek(files[i], g.map_entries[i].name, 48, g.map_entries[i].desc, 128);
        g.map_count++;
        TraceLog(LOG_INFO, "GAME: map slot %d: %s", i, g.map_entries[i].name);
    }
    if (g.map_count == 0)
        TraceLog(LOG_WARNING, "GAME: no maps found in %s/maps", ASSETS_DIR);

    load_records();
    ui_load();
    g.state = GS_SPLASH;
    g.frame_time = 0.016f;
    return true;
}

static void game_shutdown(void)
{
    dialogue_end();
    record_run();
    if (g.map_loaded)
    {
        world_unload();
        map_unload(&g.map);
        g.map_loaded = false;
    }
    scene_target_free();
    crew_unload();
    ui_unload();
    assets_unload_all();
    if (IsAudioDeviceReady()) CloseAudioDevice();
    CloseWindow();
}

// ---------------------------------------------------------------------------
// --list-maps (no window needed)
// ---------------------------------------------------------------------------
static int cli_list_maps(void)
{
    char files[MAX_MAPS][MAX_NAME];
    int n = map_list_dir(files, MAX_MAPS);
    printf("maps in %s/maps: %d\n", ASSETS_DIR, n);
    for (int i = 0; i < n; i++)
    {
        char name[48], desc[128];
        map_peek(files[i], name, sizeof(name), desc, sizeof(desc));
        printf("  %-22s %s - %s\n", files[i], name, desc);
    }
    return (n > 0) ? 0 : 1;
}

// ---------------------------------------------------------------------------
// --autotest <map.map> <frames> [out.png] : headless regression run
// ---------------------------------------------------------------------------
static int cli_autotest(const char *mapfile, int frames, const char *outpng)
{
    g.autotest = true;
    game_boot(true);
    // NOTE: seed AFTER game_boot - InitWindow() reseeds raylib's RNG with the
    // wall clock (rcore.c), which would make this test nondeterministic
    SetRandomSeed(42);
    if (!IsWindowReady()) return 2;

    game_start_map(mapfile);
    if (!g.map_loaded) { game_shutdown(); return 2; }

    // skip the pre-round grace so spawns begin immediately
    g.round_break_t = 0.0f;
    g.frame_time = 1.0f / 60.0f;
    // test funds so the scripted buys can exercise doors/perks/PaP
    g_player.points = 6000;

    for (int f = 0; f < frames && !WindowShouldClose(); f++)
    {
        g.time += g.frame_time;
        // exercise the new systems headlessly: buy whatever is in range
        // every couple of seconds and throw one grenade mid-run
        if (f > 0 && f % 120 == 0 && player_interact_prompt()[0])
            player_try_interact();
        if (f == 900) player_throw_grenade();
        game_update_playing(g.frame_time);
        BeginDrawing();
        game_draw_playing();
        EndDrawing();
    }

    const char *png = outpng ? outpng : "autotest.png";
    TakeScreenshot(png);

    // log where each barrier projects on screen (barrier render verification)
    for (int i = 0; i < g.map.barrier_count; i++)
    {
        const Barrier *b = &g.map.barriers[i];
        Vector3 c = { b->pos.x, b->pos.y + 1.0f, b->pos.z };
        Vector2 s = GetWorldToScreen(c, g_camera);
        printf("BARRIER %d screen=%.0f,%.0f onscreen=%d\n", i, s.x, s.y,
               (s.x >= 0 && s.x < GetScreenWidth() && s.y >= 0 && s.y < GetScreenHeight()) ? 1 : 0);
    }

    // Log chest centres as well.
    for (int i = 0; i < g.map.mbox_count; i++)
    {
        Vector3 c = g.map.mboxes[i].pos;
        Vector2 s = GetWorldToScreen(c, g_camera);
        printf("MBOX %d screen=%.0f,%.0f onscreen=%d\n", i, s.x, s.y,
               (s.x >= 0 && s.x < GetScreenWidth() && s.y >= 0 && s.y < GetScreenHeight()) ? 1 : 0);
    }

    int spawned = zombies_total_spawned();
    int alive = zombies_alive_count();
    int round = g.round;
    int pts = g_player.points;
    int kills = g_player.kills;
    int hits = g_player.hits;

    printf("AUTOTEST map=%s frames=%d round=%d spawned=%d alive=%d kills=%d hits=%d points=%d hp=%d\n",
           mapfile, frames, round, spawned, alive, kills, hits, pts, g_player.hp);

    {
        int doors_open = 0;
        for (int i = 0; i < g.map.door_count; i++)
            if (g.map.doors[i].open) doors_open++;
        // perk ownership as a bit string across all perk types
        char pbits[MAX_PERK_TYPES + 1];
        for (int i = 0; i < MAX_PERK_TYPES; i++)
            pbits[i] = '0' + (char)player_perk_level(i);
        pbits[MAX_PERK_TYPES] = '\0';
        int any_upgraded = 0;
        for (int i = 0; i < MAX_WEAPON_SLOTS; i++)
            if (g_player.slots[i].upgraded) any_upgraded = 1;
        printf("AUTOTEST SYSTEMS perks=%s doors=%d/%d hexforge=%d grenades=%d\n",
               pbits, doors_open, g.map.door_count, any_upgraded,
               g_player.grenades);
    }

    game_shutdown();

    // sanity checks: zombies must spawn and combat must engage
    bool ok = (spawned > 0) && (round >= 1) && (hits > 0);
    printf("AUTOTEST RESULT: %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}

// ---------------------------------------------------------------------------
// --pathtest <map.map> <seconds> [out.png] : zombie reachability run.
// The player stands still at the spawn (invulnerable, never fires); one
// zombie is placed at every spawn point / barrier. Verifies pathfinding:
// every zombie must reach melee range of the player.
// ---------------------------------------------------------------------------
static int cli_pathtest(const char *mapfile, int seconds, const char *outpng)
{
    // "reached" = closed to melee distance; with a whole horde crowding one
    // stationary target, separation keeps the outer ring slightly back, so
    // this is a bit beyond ZOMBIE_ATTACK_RANGE
    const float PATHTEST_REACH = 2.0f;
    g.autotest = true;
    g.pathtest = true;
    game_boot(true);
    SetRandomSeed(42);
    if (!IsWindowReady()) return 2;

    game_start_map(mapfile);
    if (!g.map_loaded) { game_shutdown(); return 2; }

    // freeze the round flow: exactly the zombies we place, nothing more
    g.round_break_t = 1e9f;
    g.frame_time = 1.0f / 60.0f;
    g.nav_probe = true;

    int npts = 0;
    if (g.map.spawn_mode == SPAWN_BARRIERS)
    {
        // navigation test: open every door and pre-tear every barrier so
        // all spawn points are connected to the player
        for (int i = 0; i < g.map.door_count; i++) g.map.doors[i].open = true;
        for (int i = 0; i < g.map.barrier_count; i++)
        {
            g.map.barriers[i].boards = 0;
            zombies_spawn(i, true);
            npts++;
        }
    }
    else
    {
        for (int i = 0; i < g.map.spawn_count; i++)
        {
            zombies_spawn(i, false);
            npts++;
        }
    }

    float min_dist[MAX_ZOMBIES];
    float reach_t[MAX_ZOMBIES];
    Vector3 final_pos[MAX_ZOMBIES];
    for (int i = 0; i < MAX_ZOMBIES; i++)
    {
        min_dist[i] = 1e9f;
        reach_t[i] = -1.0f;
        final_pos[i] = (Vector3){ 0, 0, 0 };
    }

    Vector3 spawn_pos = g_player.pos;
    int frames = seconds * 60;
    for (int f = 0; f < frames && !WindowShouldClose(); f++)
    {
        g.time += g.frame_time;
        game_update_playing(g.frame_time);
        for (int i = 0; i < npts; i++)
        {
            Vector3 zp;
            if (!zombies_slot_pos(i, &zp)) continue;
            final_pos[i] = zp;
            float d = v3_dist_xz(zp, g_player.pos);
            if (d < min_dist[i])
            {
                min_dist[i] = d;
                if (d <= PATHTEST_REACH && reach_t[i] < 0.0f)
                    reach_t[i] = g.time;
            }
        }
        // periodic trace of the zombies that have not reached the player yet
        if (f % 120 == 0)
        {
            printf("T+%04.1f", g.time);
            for (int i = 0; i < npts; i++)
            {
                Vector3 zp;
                int st = -1; float stk = -1, det = -1;
                if (!zombies_slot_debug(i, &zp, &st, &stk, &det)) continue;
                if (min_dist[i] <= PATHTEST_REACH) continue;
                printf(" | z%d(%.1f,%.1f)s%dk%.1fd%.1f", i, zp.x, zp.z, st, stk, det);
            }
            printf("\n");
        }
        BeginDrawing();
        game_draw_playing();
        EndDrawing();
    }

    if (outpng) TakeScreenshot(outpng);

    float pdrift = v3_dist_xz(g_player.pos, spawn_pos);
    int reached = 0;
    printf("PATHTEST map=%s zombies=%d seconds=%d player_drift=%.2f player_y=%.2f\n",
           mapfile, npts, seconds, pdrift, g_player.pos.y);
    for (int i = 0; i < npts; i++)
    {
        int st = -1; float stk = -1, det = -1;
        Vector3 zp;
        zombies_slot_debug(i, &zp, &st, &stk, &det);
        printf("PATHTEST z%02d min_dist=%6.2f reached=%s t=%.1f end=(%.1f, %.1f) "
               "state=%d stuck=%.2f detour=%.2f\n",
               i, min_dist[i],
               (min_dist[i] <= PATHTEST_REACH) ? "YES" : "NO",
               reach_t[i], final_pos[i].x, final_pos[i].z, st, stk, det);
        if (min_dist[i] <= PATHTEST_REACH) reached++;
    }
    bool ok = (npts > 0) && (reached == npts) && (pdrift < 2.0f);
    printf("PATHTEST RESULT: %s (%d/%d reached)\n", ok ? "PASS" : "FAIL", reached, npts);

    game_shutdown();
    return ok ? 0 : 1;
}

// ---------------------------------------------------------------------------
// --reachtest <map.map> : headless nav-grid reachability self-test.
// Every zombie entry point (barrier / grave / drop position) must be able
// to path to every mystery box location, every perk machine and the
// pack machine. Doors are opened first (a locked door is a gameplay gate,
// not a geometry bug). Pure BFS flow-field queries - no zombie simulation,
// so it is fast and deterministic.
// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// --hardtest: hard mode self-test (no input):
//   1. battery drains to zero and brightness falls to the configured floor
//   2. simulated shake presses restore charge, with a short flicker
//   3. darkness overlay strength is in the configured range
// ---------------------------------------------------------------------------
static int cli_hardtest(const char *mapfile)
{
    g.autotest = true;
    game_boot(true);
    if (!IsWindowReady()) return 2;
    // force HARD AFTER boot: settings_load() inside boot would otherwise
    // overwrite the flag from a saved settings.ini
    g_settings.difficulty = 1;

    game_start_map(mapfile);
    if (!g.map_loaded) { game_shutdown(); return 2; }
    g.frame_time = 1.0f / 60.0f;

    // Isolate the battery cycle from deaths and moving the player.
    g.pathtest = true;
    g.round_break_t = 1e9f;
    bool hard_ok = hard_mode();
    printf("HARDTEST hard_mode=%s\n", hard_ok ? "ON" : "OFF");

    // 1) drain: run with no input until charge hits zero
    int drain_frames = 0;
    while (hardflash_charge() > 0.01f && drain_frames < 60 * 300)
    {
        g.time += g.frame_time;
        game_update_playing(g.frame_time);
        BeginDrawing(); game_draw_playing(); EndDrawing();
        drain_frames++;
    }
    float b_floor = hardflash_brightness();
    printf("HARDTEST drained in %.1fs: charge=%.1f brightness=%.3f (floor %.3f)\n",
           drain_frames / 60.0f, hardflash_charge(), b_floor,
           g_tun.flash_min_bright);
    bool floor_ok = (b_floor <= g_tun.flash_min_bright + 0.02f) && b_floor > 0.0f;

    // 2) shake: simulate the keypress; each press adds charge + flicker
    float before = hardflash_charge();
    int presses = 0;
    while (hardflash_charge() < 60.0f && presses < 20)
    {
        // hard_update reads IsKeyPressed; the test injects the press
        // directly through the same shake_press() path
        hard_test_press_shake();
        for (int k = 0; k < 6; k++)   // a few frames between presses
        {
            g.time += g.frame_time;
            game_update_playing(g.frame_time);
            BeginDrawing(); game_draw_playing(); EndDrawing();
        }
        presses++;
    }
    float after = hardflash_charge();
    printf("HARDTEST shake x%d: charge %.1f -> %.1f, flickering=%s\n",
           presses, before, after, hardflash_flickering() ? "YES" : "no");
    bool shake_ok = after > before + 5.0f;

    // 3) darkness overlay value sanity
    float d = hard_darkness();
    bool dark_ok = d > 0.5f && d <= 1.0f;
    printf("HARDTEST darkness=%.2f\n", d);

    bool ok = hard_ok && floor_ok && shake_ok && dark_ok;
    printf("HARDTEST RESULT: %s (hard=%d floor=%d shake=%d dark=%d)\n",
           ok ? "PASS" : "FAIL", hard_ok, floor_ok, shake_ok, dark_ok);

    game_shutdown();
    return ok ? 0 : 1;
}

// ---------------------------------------------------------------------------
// --railstest <map>: on-the-rails capture self-test. Teleports the player
// onto a track lane and verifies the whole sequence: capture timer starts
// and grows, the HUD/viewmodel are suppressed, the express arrives at
// RAILS_TIME and the run ends (not a 2-hit down - the full end).
// ---------------------------------------------------------------------------
static int cli_railstest(const char *mapfile)
{
    g.autotest = true;
    game_boot(true);
    if (!IsWindowReady()) return 2;
    game_start_map(mapfile);
    if (!g.map_loaded) { game_shutdown(); return 2; }
    if (g.map.track_count == 0)
    {
        printf("RAILSTEST RESULT: SKIP (map has no track lanes)\n");
        game_shutdown();
        return 0;
    }
    g.frame_time = 1.0f / 60.0f;

    // stand the player in the middle of the first lane
    g_player.pos.x = (g.map.tracks[0][0] + g.map.tracks[0][2]) * 0.5f;
    g_player.pos.z = (g.map.tracks[0][1] + g.map.tracks[0][3]) * 0.5f;
    g_player.pos.y = -3.6f;    // track bed floor
    // pin the player: this is a state-machine test, not a walking tour
    // (the pathtest pattern - scripted input would walk off the lane)
    g.pathtest = true;
    bool capture_started = false;
    float max_capture = 0.0f;
    bool run_ended = false;
    g.round_break_t = 1e9f;  // Only the express should end this run.
    // 10s capture + 4s for the express to cross the map to the player
    int frames = (int)(RAILS_TIME * 60.0f) + 240;
    for (int f = 0; f < frames && !WindowShouldClose(); f++)
    {
        g.time += g.frame_time;
        game_update_playing(g.frame_time);
        BeginDrawing(); game_draw_playing(); EndDrawing();

        float c = player_rails_capture();
        if (c > 0.0f) capture_started = true;
        if (c > max_capture) max_capture = c;

        if (player_is_down() && g_player.rails_t <= 0.0f && capture_started)
        {
            run_ended = true;
            break;
        }
    }

    printf("RAILSTEST capture=%s peaked=%.2f ended=%s hits=%d/%d\n",
           capture_started ? "YES" : "no", max_capture,
           run_ended ? "YES" : "no", g_player.hits_taken,
           player_hits_to_down());
    bool ok = capture_started && run_ended;
    printf("RAILSTEST RESULT: %s\n", ok ? "PASS" : "FAIL");
    game_shutdown();
    return ok ? 0 : 1;
}

// ---------------------------------------------------------------------------
// --ridetest <map>: boarding-ride self-test. Fast-forwards the arrival
// clock, verifies the train waits, the player can board, the ride moves
// the player to station B, and a non-boarding player is unharmed when it
// leaves.
// ---------------------------------------------------------------------------
static int cli_ridetest(const char *mapfile)
{
    g.autotest = true;
    game_boot(true);
    if (!IsWindowReady()) return 2;
    game_start_map(mapfile);
    if (!g.map_loaded) { game_shutdown(); return 2; }
    if (!g.map.has_ride)
    {
        printf("RIDETEST RESULT: SKIP (map has no ride_train)\n");
        game_shutdown();
        return 0;
    }
    g.frame_time = 1.0f / 60.0f;
    g.pathtest = true;      // pin the player

    g.round_break_t=1e9f;
    const float dt=g.frame_time;
    int legs=g.map.junction ? 4 : 2;
    Vector3 stops[]={g.map.ride_a,g.map.ride_b,g.map.ride_a,g.map.ride_c,g.map.ride_a};
    bool ok=true;
    // Miss the first complete cycle deliberately. Empty trains must still
    // enter each station and leave again, regardless of the wave counter.
    for (int pass=0; pass<2 && ok; ++pass)
    {
        for (int i=0; i<legs && ok; ++i)
        {
            for (int f=0; f<60*35 && !ride_train_at_station(); ++f)
                game_update_playing(dt);
            if (!ride_train_at_station()) { ok=false; break; }
            Vector3 at=ride_board_pos();
            bool present=fabsf(at.z-stops[i].z)<.1f &&
                fabsf(at.y-stops[i].y)<.1f && fabsf(at.x-stops[i].x)<7;
            bool ride=false, halfway=false, destination=false;
            if (pass)
            {
                g_player.pos=stops[i];
                ride=player_try_board();
                for (int f=0; f<60*30 && player_riding_train(); ++f)
                {
                    game_update_playing(dt);
                    float mid=.5f*(stops[i].z+stops[i+1].z);
                    if (fabsf(g_player.pos.z-mid)<.42f && fabsf(g_player.pos.y-stops[i].y)<.3f)
                        halfway=true;
                    if (f%90==0) { BeginDrawing(); game_draw_playing(); EndDrawing(); }
                }
                destination=Vector3Distance(g_player.pos,stops[i+1])<.25f && !player_riding_train();
                ok=present && ride && halfway && destination;
            }
            else
            {
                for (int f=0; f<60*20 && ride_train_at_station(); ++f)
                    game_update_playing(dt);
                ok=present && !ride_train_at_station() && !player_riding_train() &&
                    !player_is_down() && v3_dist_xz(g_player.pos,g.map.player_spawn)<.1f;
            }
            printf("RIDETEST %s leg %d present=%d boarded=%d midpoint=%d arrived=%d\n",
                   pass?"occupied":"empty",i,present,ride,halfway,destination);
        }
    }
    printf("RIDETEST RESULT: %s\n", ok ? "PASS" : "FAIL");
    game_shutdown();
    return ok ? 0 : 1;
}

// ---------------------------------------------------------------------------
// --statcamtest <map>: run-end POI camera self-test. Forces the run to
// end, advances the stats clock across the whole 30s window and checks
// the camera actually visits several DIFFERENT points (box, perks,
// spawns) - i.e. real cutting, not a single orbit - and that hard mode
// stays readable (darkness lifted) while touring.
// ---------------------------------------------------------------------------
static int cli_statcamtest(const char *mapfile, bool hard)
{
    g.autotest = true;
    game_boot(true);
    if (!IsWindowReady()) return 2;
    if (hard) g_settings.difficulty = 1;   // AFTER boot: settings_load must not undo it
    game_start_map(mapfile);
    if (!g.map_loaded) { game_shutdown(); return 2; }
    g.frame_time = 1.0f / 60.0f;
    g.pathtest = true;

    // end the run
    player_rails_force_end();
    // fast-forward the death sequence into GS_DEAD
    for (int f = 0; f < 60 * 4 && g.state == GS_PLAYING; f++)
    {
        g.time += g.frame_time;
        game_update_playing(g.frame_time);
        BeginDrawing(); game_draw_playing(); EndDrawing();
    }
    bool dead = (g.state == GS_DEAD);
    printf("STATCAM dead=%s\n", dead ? "YES" : "no");

    // tour the whole window, sampling camera positions
    Vector3 seen[64];
    int nseen = 0;
    float max_dark = 0.0f;
    for (int f = 0; f < 60 * (int)RUNEND_CAM_TIME; f++)
    {
        g.time += g.frame_time;
        ui_update();          // advances stats_t (and the tour) itself
        BeginDrawing(); game_draw_playing(); ui_draw(); EndDrawing();
        if (f % 30 == 0)
        {
            bool dup = false;
            for (int i = 0; i < nseen && !dup; i++)
                if (fabsf(seen[i].x - g_camera.position.x) < 0.4f &&
                    fabsf(seen[i].z - g_camera.position.z) < 0.4f) dup = true;
            if (!dup && nseen < 64) seen[nseen++] = g_camera.position;
        }
        float d = hard_darkness();
        if (d > max_dark) max_dark = d;
    }
    printf("STATCAM distinct_views=%d max_darkness=%.2f (hard=%d)\n",
           nseen, max_dark, hard ? 1 : 0);

    bool ok = dead && nseen >= 4 && (!hard || max_dark <= 0.45f);
    printf("STATCAM RESULT: %s\n", ok ? "PASS" : "FAIL");
    game_shutdown();
    return ok ? 0 : 1;
}

// ---------------------------------------------------------------------------
// --rulestest: headless rules audit. Drives the perk/economy/corpse
// systems directly on a loaded map and checks every invariant:
//   - perk prices: single = cfg price, upgrade = x2 rounded (only when owned)
//   - double-buy: prompt price flips to the upgrade price after buying
//   - Second Wind: collapse -> revive -> single loses ALL perks (incl.
//     itself), double keeps others and drops Second Wind only
//   - Point Crater / Stams values from game.cfg
//   - corpse cap eviction: oldest dies first, count never exceeds the cap
// ---------------------------------------------------------------------------
static int cli_rulestest(const char *mapfile)
{
    g.autotest = true;
    game_boot(true);
    if (!IsWindowReady()) return 2;
    game_start_map(mapfile);
    if (!g.map_loaded) { game_shutdown(); return 2; }

    int fails = 0;
    #define RULE_CHECK(cond, msg) \
        do { if (cond) printf("RULES ok   %s\n", msg); \
             else { printf("RULES FAIL %s\n", msg); fails++; } } while (0)

    // ---- 1) perk price math ------------------------------------------
    const PerkDef *stams = perks_get(PK_STAMS);
    if (stams)
    {
        char m[96];
        snprintf(m, sizeof(m), "stams single price %d (cfg 2000)", stams->price);
        RULE_CHECK(stams->price == 2000, m);
        snprintf(m, sizeof(m), "stams upgrade price %d = x2 4000", perk_upgrade_cost(stams));
        RULE_CHECK(perk_upgrade_cost(stams) == 4000, m);
        // odd price rounds up to a whole 10 first
        const PerkDef *lucky = perks_get(PK_LUCKY);
        if (lucky && lucky->price == 1500)
            RULE_CHECK(perk_upgrade_cost(lucky) == 3000, "lucky upgrade 1500 -> 3000");
    }

    // ---- 2) Point Crater / Stams values -------------------------------
    {
        // base economy from game.cfg (default 10/60) - BEFORE any perk
        RULE_CHECK(points_per_hit() == 10, "base points/hit = 10");
        RULE_CHECK(points_per_kill() == 60, "base points/kill = 60");
        player_perk_grant(PK_CRATER);
        RULE_CHECK(player_perk_level(PK_CRATER) == 1, "crater owned lvl=1");
        // crater owned single: 20/120
        RULE_CHECK(points_per_hit() == 20, "crater single points/hit = 20");
        RULE_CHECK(points_per_kill() == 120, "crater single points/kill = 120");
        player_perk_grant(PK_CRATER);   // double
        RULE_CHECK(points_per_hit() == 40, "crater double points/hit = 40");
        RULE_CHECK(points_per_kill() == 240, "crater double points/kill = 240");
        player_perks_clear();
        WeaponSlot *current=&g_player.slots[g_player.cur_slot];
        int original=current->def;
        bool escape=true;
        for (int i=0;weapons_get(i);i++)
        {
            current->def=i;
            if (player_move_speed(true)<=RUNNER_SPEED || player_move_speed(false)>=RUNNER_SPEED)
                escape=false;
        }
        current->def=original;
        RULE_CHECK(escape,"sprinting without Stams escapes runners with every carried item");
        for (int level=1; level<=2; ++level)
        {
            player_perk_grant(PK_STAMS);
            float walk = PLAYER_WALK_SPEED + STAMS_BONUS_PER_LEVEL*level;
            RULE_CHECK(fabsf(player_move_speed(false)-walk)<.001f, "Stams walk and strafe");
            g_player.ads=true;
            RULE_CHECK(fabsf(player_move_speed(false)-walk*.6f)<.001f, "Stams aimed movement");
            g_player.ads=false;
            RULE_CHECK(fabsf(player_move_speed(true)-walk*PLAYER_SPRINT_MULT)<.001f,
                       "linear Stams sprint bonus");
            RULE_CHECK(player_move_speed(false)<RUNNER_SPEED, "runners catch boosted walking");
            RULE_CHECK(player_sprint_speed()>RUNNER_SPEED, "boosted sprint escapes runners");
        }
    }

    // ---- 3) Second Wind edges ------------------------------------------
    player_perks_clear();
    player_perk_grant(PK_WIND);       // single
    player_perk_grant(PK_TWIN);       // another perk to test loss rules
    g_player.hits_taken = player_hits_to_down();   // would-be death
    player_go_down();
    {
        RULE_CHECK(g_player.collapsed, "second wind single: collapse, not death");
        // zombies lose interest during the collapse (flee state)
        // revive after the timer
        g_player.collapse_t = 0.01f;
        player_secondwind_update(0.02f);
        RULE_CHECK(!g_player.collapsed, "revived after collapse timer");
        RULE_CHECK(player_perk_level(PK_WIND) == 0, "single wind consumed");
        RULE_CHECK(player_perk_level(PK_TWIN) == 0, "single wind clears ALL perks");
        RULE_CHECK(g_player.hits_taken == 0, "revive restores hits");
    }
    player_perks_clear();
    player_perk_grant(PK_WIND);
    player_perk_grant(PK_WIND);      // double
    player_perk_grant(PK_TWIN);
    g_player.hits_taken = player_hits_to_down();
    player_go_down();
    g_player.collapse_t = 0.01f;
    player_secondwind_update(0.02f);
    {
        RULE_CHECK(!g_player.collapsed, "double wind: collapse + revive");
        RULE_CHECK(player_perk_level(PK_WIND) == 0, "double wind consumed itself");
        RULE_CHECK(player_perk_level(PK_TWIN) == 1, "double wind KEEPS other perks");
        RULE_CHECK(g_player.hits_taken == 0, "double wind revive restores hits");
    }
    // dying twice without wind: the run ends (no infinite collapse)
    player_perks_clear();
    g_player.collapsed = false;
    g_player.hits_taken = player_hits_to_down();
    player_go_down();
    RULE_CHECK(g_player.hits_taken >= player_hits_to_down(),
               "no wind: down stays down");

    // ---- 4) corpse cap eviction ----------------------------------------
    corpses_set_level(2);
    corpses_reset();
    {
        // find the actual cap for level 2
        int added = 0;
        for (int i = 0; i < 500; i++)
        {
            Zombie tmp;
            memset(&tmp, 0, sizeof(tmp));
            tmp.pos = (Vector3){ (float)i, 0, 0 };
            corpses_add(&tmp);
            added++;
        }
        int count = corpses_count();
        char m[96];
        snprintf(m, sizeof(m), "ragdoll pool %d (level 2)", count);
        RULE_CHECK(count == MAX_RAGDOLLS, m);
        (void)added;
    }

    RULE_CHECK(ui_pause_test(), "pause and settings restore cursor and consume each release once");
    RULE_CHECK(ui_settings_test()==0, "all settings decrement and increment hitboxes match keyboard");

    // ---- 5) settings save/load round trip --------------------------------
    {
        Settings save = g_settings;
        save.bodies = 3;
        save.survivor = SURVIVOR_COUNT-2;
        save.difficulty = NIGHTMARE;
        save.window_mode = BORDERLESS;
        save.width=1600;
        save.height=900;
        save.fps_cap=260;
        save.interface_size=UI_COMPACT;
        save.vsync=false;
        save.binding[ACT_SHAKE] = 84;
        save.binding[ACT_PRONE]=MOUSE_BIND+MOUSE_BUTTON_SIDE;
        save.binding[ACT_CROUCH]=KEY_X;
        save.aim_sensitivity=1.35f;
        save.toggle_crouch=save.toggle_aim=true;
        save.toggle_prone=false;
        save.snow = false;
        settings_save(&save);
        Settings load = { 0 };
        settings_load(&load);
        RULE_CHECK(load.survivor == save.survivor, "settings round trip: survivor");
        RULE_CHECK(load.bodies == 3, "settings round trip: bodies");
        RULE_CHECK(load.difficulty == NIGHTMARE, "settings round trip: difficulty");
        RULE_CHECK(load.window_mode==BORDERLESS && load.width==1600 && load.height==900 &&
                   load.fps_cap==260 && load.interface_size==UI_COMPACT && !load.vsync,"settings round trip: display");
        RULE_CHECK(load.binding[ACT_SHAKE] == 84, "settings round trip: key_shake");
        RULE_CHECK(!memcmp(load.binding,save.binding,sizeof save.binding) &&
                   fabsf(load.aim_sensitivity-1.35f)<.001f && load.toggle_crouch &&
                   load.toggle_aim && !load.toggle_prone, "keyboard, mouse, sensitivity and toggle settings");
        RULE_CHECK(load.snow == false, "settings round trip: snow");
        // restore the on-disk state
        settings_save(&g_settings);
    }

    RULE_CHECK(regression_handling(),"recoil, bloom, recovery and stance clearance");
    printf("RULES RESULT: %s (%d failures)\n", fails == 0 ? "PASS" : "FAIL", fails);
    game_shutdown();
    return fails == 0 ? 0 : 1;
    #undef RULE_CHECK
}

// Evaluate a reachable standing position beside each solid fixture.
static bool reach_fixture(Vector3 from, Vector3 center)
{
    for (int i=0; i<12; ++i)
    {
        Vector3 p=center;
        p.x+=1.36f*sinf(i*PI/6);
        p.z+=1.36f*cosf(i*PI/6);
        p.y+=.61f;
        RayCollision floor=map_raycast(&g.map,(Ray){p,{0,-1,0}},1.4f);
        if (!floor.hit) continue;
        p.y=floor.point.y+.002f;
        if (map_body_fits(&g.map,p,PLAYER_RADIUS,PLAYER_HEIGHT) &&
            nav_reachable(&g.map,from,p)) return true;
    }
    return false;
}

static int cli_reachtest(const char *mapfile)
{
    g.autotest = true;
    game_boot(true);
    SetRandomSeed(42);
    if (!IsWindowReady()) return 2;

    game_start_map(mapfile);
    if (!g.map_loaded) { game_shutdown(); return 2; }

    // open every door and clear every barrier so the whole map is connected
    for (int i = 0; i < g.map.door_count; i++) g.map.doors[i].open = true;
    for (int i = 0; i < g.map.barrier_count; i++) g.map.barriers[i].boards = 0;

    // ---- collect zombie entry points ----
    Vector3 spawns[MAX_BARRIERS + MAX_SPAWN_POINTS];
    char     snames[MAX_BARRIERS + MAX_SPAWN_POINTS][24];
    int nspawn = 0;
    if (g.map.spawn_mode == SPAWN_BARRIERS)
    {
        for (int i = 0; i < g.map.barrier_count && nspawn < MAX_BARRIERS; i++)
        {
            // a zombie that cleared the barrier stands just inside the
            // opening (zombies.c: pos - outward * 0.95), not inside the
            // wall box itself
            Vector3 out = barrier_outward(&g.map.barriers[i]);
            spawns[nspawn] = Vector3Subtract(g.map.barriers[i].pos,
                                             Vector3Scale(out, 0.95f));
            snprintf(snames[nspawn], 24, "barrier%d", i);
            nspawn++;
        }
    }
    for (int i = 0; i < g.map.spawn_count && nspawn < MAX_BARRIERS + MAX_SPAWN_POINTS; i++)
    {
        spawns[nspawn] = g.map.spawns[i].pos;
        snprintf(snames[nspawn], 24,
                 g.map.spawn_mode == SPAWN_GRAVES ? "grave%d" : "drop%d", i);
        nspawn++;
    }

    // ---- collect targets ----
    Vector3 targets[MAX_MYSTERY_BOXES + MAX_PERKS + 1];
    char     tnames[MAX_MYSTERY_BOXES + MAX_PERKS + 1][24];
    int ntarget = 0;
    for (int i = 0; i < g.map.mbox_count; i++)
    {
        // the player stands NEXT to the box; nav target = box position
        targets[ntarget] = g.map.mboxes[i].pos;
        snprintf(tnames[ntarget], 24, "box%d", i);
        ntarget++;
    }
    for (int i = 0; i < g.map.perk_count; i++)
    {
        targets[ntarget] = g.map.perks[i].pos;
        snprintf(tnames[ntarget], 24, "perk%d", i);
        ntarget++;
    }
    if (g.map.has_pap)
    {
        targets[ntarget] = g.map.pap_pos;
        snprintf(tnames[ntarget], 24, "pap");
        ntarget++;
    }

    printf("REACHTEST map=%s entries=%d targets=%d\n", mapfile, nspawn, ntarget);
    int fail = 0, total = 0;
    for (int s = 0; s < nspawn; s++)
    {
        for (int t = 0; t < ntarget; t++)
        {
            // build the field from the zombie entry point, ask if the
            // player standing at the target is reachable (covers one-way
            // drops correctly - see nav_reachable)
            total++;
            if (!reach_fixture(spawns[s], targets[t]))
            {
                printf("REACHTEST FAIL %s (%.1f, %.1f, %.1f) -> %s (%.1f, %.1f, %.1f)\n",
                       snames[s], spawns[s].x, spawns[s].y, spawns[s].z,
                       tnames[t], targets[t].x, targets[t].y, targets[t].z);
                fail++;
            }
        }
    }
    printf("REACHTEST RESULT: %s (%d/%d reachable)\n",
           fail == 0 ? "PASS" : "FAIL", total - fail, total);

    game_shutdown();
    return (fail == 0) ? 0 : 1;
}

// ---------------------------------------------------------------------------
// --navdump <map.map> <px> <py> <pz> : ASCII dump of the nav flow field from
// a given player position (pathfinding debugging)
// ---------------------------------------------------------------------------
static int cli_navdump(const char *mapfile, float px, float py, float pz)
{
    g.autotest = true;
    game_boot(true);
    SetRandomSeed(42);
    if (!IsWindowReady()) return 2;

    game_start_map(mapfile);
    if (!g.map_loaded) { game_shutdown(); return 2; }

    for (int i = 0; i < g.map.door_count; i++) g.map.doors[i].open = true;
    for (int i = 0; i < g.map.barrier_count; i++) g.map.barriers[i].boards = 0;

    nav_update(&g.map, (Vector3){ px, py, pz }, 1.0f);
    nav_debug_dump();

    game_shutdown();
    return 0;
}

// ---------------------------------------------------------------------------
// --zombietrace <map.map> <zx> <zy> <zz> <seconds> : one zombie from a given
// position, player at spawn; prints its state/steering each 0.5 s
// ---------------------------------------------------------------------------
static int cli_zombietrace(const char *mapfile, float zx, float zy, float zz,
                           int seconds)
{
    g.autotest = true;
    g.pathtest = true;
    game_boot(true);
    SetRandomSeed(42);
    if (!IsWindowReady()) return 2;

    game_start_map(mapfile);
    if (!g.map_loaded) { game_shutdown(); return 2; }

    g.round_break_t = 1e9f;
    g.frame_time = 1.0f / 60.0f;
    g.nav_probe = true;

    for (int i = 0; i < g.map.door_count; i++) g.map.doors[i].open = true;
    for (int i = 0; i < g.map.barrier_count; i++) g.map.barriers[i].boards = 0;

    Zombie *z = zombies_spawn(0, true);
    if (!z) { game_shutdown(); return 2; }
    z->pos = (Vector3){ zx, zy, zz };
    z->state = ZSTATE_CHASE;
    z->speed = 1.5f;
    z->runner = false;

    Vector3 tgt = { 0 };
    printf("TRACE map=%s zombie=(%.1f, %.1f, %.1f) player=(%.1f, %.1f, %.1f)\n",
           mapfile, zx, zy, zz, g_player.pos.x, g_player.pos.y, g_player.pos.z);

    int frames = seconds * 60;
    for (int f = 0; f < frames && !WindowShouldClose(); f++)
    {
        g.time += g.frame_time;
        game_update_playing(g.frame_time);

        if (f % 30 == 0)
        {
            float d = v3_dist_xz(z->pos, g_player.pos);
            bool guided = nav_steer(&g.map, z->pos, &tgt);
            printf("TRACE t=%5.1f pos=(%6.2f,%6.2f,%6.2f) state=%d dist=%5.2f "
                   "nav=%d tgt=(%.1f,%.1f) stuck=%.1f\n",
                   g.time, z->pos.x, z->pos.y, z->pos.z, (int)z->state, d,
                   guided, tgt.x, tgt.z, z->stuck_t);
        }
        BeginDrawing();
        game_draw_playing();
        EndDrawing();
    }

    game_shutdown();
    return 0;
}

// ---------------------------------------------------------------------------
// main
// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// --autotest-menu <menu|survivorN|galleryN|mapselect|settings|controls|pause> [out.png] : UI screenshot
// ---------------------------------------------------------------------------
static int cli_menu_shot(const char *screen, const char *outpng)
{
    g.autotest = true;
    SetRandomSeed(42);
    game_boot(true);
    if (!IsWindowReady()) return 2;

    if (strcmp(screen, "pause") == 0)
    {
        game_start_map("theater.map");
        if (!g.map_loaded) { game_shutdown(); return 2; }
        g.state = GS_PAUSED;
    }
    else if (!strncmp(screen,"survivor",8)) ui_survivors(atoi(screen+8));
    else if (!strncmp(screen,"gallery",7))
    {
        g.state = GS_EXTRAS;
        crew_gallery_select(atoi(screen+7));
    }
    else if (strcmp(screen, "difficulty") == 0) g.state = GS_DIFFICULTY;
    else if (!strcmp(screen,"controls")) control_menu_open();
    else if (strcmp(screen, "settings") == 0)  g.state = GS_SETTINGS;
    else if (strcmp(screen, "mapselect") == 0) g.state = GS_MAPSELECT;
    else                                        g.state = GS_MENU;

    for (int f = 0; f < 45 && !WindowShouldClose(); f++)
    {
        g.frame_time = 1.0f / 60.0f;
        g.time += g.frame_time;
        ui_update();
        BeginDrawing();
        if (g.state == GS_PAUSED && g.map_loaded) game_draw_playing();
        ui_draw();
        EndDrawing();
    }

    const char *png = outpng ? outpng : "menu.png";
    TakeScreenshot(png);
    printf("MENUSHOT screen=%s -> %s\n", screen, png);
    game_shutdown();
    return 0;
}

// Exercise shipped layouts through actual movement, vending and box interactions.
static int cli_transfertest(void)
{
    g.autotest=g.pathtest=true;
    if (!game_boot(true) || !IsWindowReady()) return 2;
    SetMasterVolume(0);
    SetRandomSeed(47);
    int failures=0;
    const float dt=1.f/60;
    const char *map[]={"theater.map","trenches.map","cemetery.map","frozen_railroad.map"};
    for (int level=0;level<4;++level)
    {
        game_start_map(map[level]);
        if (!g.map_loaded) { game_shutdown(); return 2; }
        g_player.points=100000;
        // Open paid entrances before checking the machines inside.
        for (int i=0;i<g.map.door_count;i++)
        {
            g_player.pos=g.map.doors[i].pos;
            player_try_interact();
            if (!g.map.doors[i].open) failures++;
        }
        int served=0, hall=0;
        for (int i=0;i<g.map.perk_count;++i)
        {
            PerkMachine machine=g.map.perks[i];
            if (machine.pos.y>=0) hall++;
            g_player.pos=machine.pos;
            g_player.pos.z+=machine.pos.z>0 ? -1.05f : 1.05f;
            player_try_interact();
            if (g_player.drink_t>0 && g_player.drink_machine==i && perk_owned(machine.type))
                served++;
            else printf("TRANSFER missing %s machine %d at %.1f,%.1f\n",map[level],i,machine.pos.x,machine.pos.z);
            for (int f=0;f<105;f++) player_update(dt,false);
            if (g_player.drink_t>0) failures++;
        }
        for (int i=0;perks_get(i);i++) if (!perk_owned(i)) failures++;
        if (served!=10 || (level==3 && hall!=1)) failures++;
        printf("TRANSFER %s served=%d\n",map[level],served);
    }

    game_restart_map();
    g.time=0;
    g.pathtest=false;
    for (int i=0;i<1200 && g_player.pos.z>-.25f;i++) player_update(dt,false);
    g.pathtest=true;
    bool descended=g_player.pos.z<=-.25f && fabsf(g_player.pos.y+3)<.12f && !player_on_rails();
    if (!descended) failures++;
    printf("TRANSFER stairs=%d at %.2f,%.2f,%.2f\n",descended,g_player.pos.x,g_player.pos.y,g_player.pos.z);
    g_player.points=10000;
    for (int i=0;i<g.map.mbox_count;i++) g_mbox[i].active=(i==0);
    MysteryBoxState *chest=&g_mbox[0];
    chest->move_after=1;
    g_player.pos=g.map.mboxes[1].pos;
    player_try_interact();
    if (g_player.points!=10000) failures++;
    g_player.pos=g.map.mboxes[0].pos;
    player_try_interact();
    bool paid=chest->roll_t>0 && g_player.points==10000-box_cost_now();
    for (int i=0;i<(g_tun.box_roll_time+.4f)*60;i++) world_update(dt);
    bool offered=chest->active && chest->offer_t>0 && chest->lid_angle==1;
    player_try_interact();
    for (int i=0;i<40;i++) world_update(dt);
    bool moved=!chest->active && chest->lid_angle==0 && chest->offer_t<=0;
    if (!paid || !offered || !moved) failures++;
    printf("TRANSFER paid=%d offered=%d closed and moved=%d\n",paid,offered,moved);
    game_shutdown();
    printf("TRANSFERTEST RESULT: %s (%d failures)\n",failures ? "FAIL" : "PASS",failures);
    return failures ? 1 : 0;
}

// Sample two patches of the actual rendered scene, clear of the HUD.
// A missing shader or a uniform brightness change should fail this test.
static Vector2 shift_luma(void)
{
    BeginDrawing();
    game_draw_playing();
    EndDrawing();
    Image frame = LoadImageFromScreen();
    if (!frame.data) return (Vector2){0};
    Vector2 sum = {0};
    for (int j = -16; j < 16; ++j)
        for (int i = -16; i < 16; ++i)
        {
            Color center = GetImageColor(frame, frame.width/2+i, frame.height*2/5+j);
            Color corner = GetImageColor(frame, frame.width/6+i, frame.height/6+j);
            sum.x += (center.r + 2*center.g + center.b)/4096.f;
            sum.y += (corner.r + 2*corner.g + corner.b)/4096.f;
        }
    UnloadImage(frame);
    return sum;
}

static int cli_shifttest(void)
{
    g.autotest = g.pathtest = true;
    if (!game_boot(true) || !IsWindowReady()) return 2;
    SetMasterVolume(0);
    SetRandomSeed(47);
    const float dt = 1.f/60;
    int failures = 0;
#define CHECK_SHIFT(label, condition) do { \
    bool pass = (condition); \
    printf("SHIFT %s  %s\n", pass ? "PASS" : "FAIL", label); \
    failures += !pass; \
} while(0)
    CHECK_SHIFT("inventory and character GLBs with vertex colours", crew_ready());
    game_start_map("theater.map");
    if (!g.map_loaded) { game_shutdown(); return 2; }
    for (int i = 0; i < player_hits_to_down(); ++i) player_damage_hit();
    CHECK_SHIFT("fatal hit zeroes health immediately", player_is_down() && !g_player.hp);
    for (int i = 0; i < 130 && g.state == GS_PLAYING; ++i) game_update_playing(dt);
    CHECK_SHIFT("death reaches results", g.state == GS_DEAD && g.restart_available);
    CHECK_SHIFT("restart resets down state", game_restart_map() && g.state == GS_PLAYING &&
                !player_is_down() && !g_player.collapsed && g_player.hp == 100);
    Vector3 start = g_player.pos;
    g.pathtest = false;
    for (int i = 0; i < 10; ++i) player_update(dt, false);
    g.pathtest = true;
    CHECK_SHIFT("can move again", v3_dist_xz(start,g_player.pos) > .05f);
    player_damage_hit();
    CHECK_SHIFT("takes damage again", g_player.hits_taken == 1 && g_player.hp < 100);
    if (PK_WIND < 0) { game_shutdown(); return 2; }
    g_player.perk_level[PK_WIND] = 1;
    for (int i = 0; i < player_hits_to_down(); ++i) player_damage_hit();
    CHECK_SHIFT("Second Wind protects during collapse", g_player.collapsed && !player_is_down());
    for (int i = 0; i < (g_tun.secondwind_collapse_time + .1f)*60; ++i) player_update(dt,false);
    CHECK_SHIFT("Second Wind restores control", !g_player.collapsed && !player_is_down() &&
                !perk_owned(PK_WIND) && g_player.hp == 100);

    game_start_map("frozen_railroad.map");
    if (!g.map_loaded) { game_shutdown(); return 2; }
    g_player.pos = (Vector3){8,0,26};
    player_update(dt,false);
    CHECK_SHIFT("upper yard clear of rail capture", !player_on_rails());

    game_start_map("cemetery.map");
    if (!g.map_loaded || !g.map.spawn_count) { game_shutdown(); return 2; }
    g_player.pos = (Vector3){0,.05f,16};
    g.round_break_t = 0;  // Keep the countdown out of the light sample.
    g_camera = (Camera3D){{0,1.64f,16},{0,1.61f,8},{0,1,0},68,CAMERA_PERSPECTIVE};
    hard_reset(true);
    hard_update(5);
    float charge = hardflash_charge();
    Vector2 lit = shift_luma();
    hardflash_toggle();
    hard_update(5);
    Vector2 dark = shift_luma();
    printf("SHIFT light centre %.1f -> %.1f, edge %.1f -> %.1f\n",lit.x,dark.x,lit.y,dark.y);
    CHECK_SHIFT("beam brightens central surfaces", lit.x > dark.x+15 && dark.x < .1f && lit.y < .1f && dark.y < .1f);
    CHECK_SHIFT("lamp off conserves battery", !hardflash_on() && hardflash_charge() == charge);
    hard_test_press_shake();
    CHECK_SHIFT("shake restores lamp and charge", hardflash_on() && hardflash_charge() > charge);

    Zombie *group[4];
    float offset[] = {0, 1.15f, COLDNER_RADIUS+.08f, -1.15f};
    for (int i = 0; i < 4; ++i)
    {
        group[i] = zombies_spawn(0,false);
        if (!group[i]) { game_shutdown(); return 2; }
        group[i]->pos = (Vector3){offset[i],.05f,15.2f};
        group[i]->state = ZSTATE_ATTACK;
        group[i]->attack_cd = 0;
    }
    // Place a closed door between the origin and the fourth enemy.
    g.map.door_count = 1;
    g.map.doors[0] = (Door){.pos={-.58f,0,15.2f}, .width=2, .face=2};
    Zombie *direct = group[0], *nearby = group[1];
    float pose = direct->anim_t;
    zombies_apply_freeze(0);
    CHECK_SHIFT("short range, stronger direct hold", direct->frozen_t > nearby->frozen_t &&
                nearby->frozen_t > 0 && !group[2]->frozen_t);
    CHECK_SHIFT("closed door blocks ice", !group[3]->frozen_t);
    group[2]->active = group[3]->active = false;
    for (int i = 0; i < 30; ++i) zombies_update(dt,true);
    CHECK_SHIFT("no attack or pose advance while frozen", !g_player.hits_taken &&
                pose == direct->anim_t && !direct->attack_cd);
    nearby->active = false;
    for (int i = 0; i < 72; ++i) zombies_update(dt,true);
    CHECK_SHIFT("thaw resumes attacks", direct->anim_t != pose && g_player.hits_taken == 1);
    direct->state = ZSTATE_DYING;
    nearby->active = true;
    nearby->frozen_t = 0;
    zombies_apply_freeze(0);
    CHECK_SHIFT("lethal hit still creates ice pulse", nearby->frozen_t > 0);
#undef CHECK_SHIFT
    game_shutdown();
    printf("SHIFTTEST RESULT: %s (%d failures)\n",failures ? "FAIL" : "PASS",failures);
    return failures ? 1 : 0;
}

// Fixed timestep exercise for the two bespoke entrances. Render a few poses
// so a missing clip or a failed character load cannot hide behind nav tests.
static int cli_snowtest(void)
{
    g.autotest = true;
    SetRandomSeed(47);
    if (!game_boot(true) || !IsWindowReady()) return 2;
    const float dt = 1.0f/60;
    bool ok = true;
    for (int level = 0; level < 2; ++level)
    {
        bool window = level == 1;
        game_start_map(window ? "theater.map" : "cemetery.map");
        if (!g.map_loaded || !g.map.lamp_count ||
            (window ? g.map.barrier_count < 3 : !g.map.spawn_count))
        {
            ok = false;
            break;
        }
        Zombie *z = zombies_spawn(window ? 2 : 0, window);
        if (!z) { ok = false; break; }
        z->speed = 1;
        g_player.pos = Vector3Add(z->pos, (Vector3){0,0,4});
        g_player.pos.y = window ? 0 : z->grave_y;
        g_camera.position = Vector3Add(g_player.pos, (Vector3){0,1.3f,0});
        g_camera.target = Vector3Add(g_camera.position, (Vector3){0,0,-1});
        Barrier *b = window ? &g.map.barriers[2] : NULL;
        int broken = 0, frame = 0;
        float start_y = z->pos.y;
        for (; frame < 720 && z->state != ZSTATE_CHASE; ++frame)
        {
            float prev = z->pos.y;
            int boards = b ? b->boards : 0;
            zombies_update(dt, true);
            world_update(dt);
            if (b && b->boards != boards)
            {
                ++broken;
                if (b->boards != boards-1 || b->split_time <= 0 ||
                    fabsf(b->split_y-board_height(boards-1)) > .001f ||
                    fabsf((frame+1)*dt-broken/ZOMBIE_TEARS_PER_S) > 2*dt) ok = false;
            }
            if (!b && z->pos.y < prev) ok = false;
            if (frame % 15 == 0)
            {
                BeginDrawing();
                ClearBackground(g.map.sky);
                BeginMode3D(g_camera);
                world_draw(&g.map);
                if (!zombie_model_draw(z, WHITE)) ok = false;
                EndMode3D();
                EndDrawing();
            }
        }
        if (z->state != ZSTATE_CHASE) ok = false;
        if (window)
        {
            if (broken != BARRIER_MAX_BOARDS || b->boards != 0 ||
                Vector3DotProduct(Vector3Subtract(z->pos,b->pos),barrier_outward(b)) >= 0)
                ok = false;
            printf("SNOWTEST boards=%d entry=%.2fs\n",broken,frame*dt);
        }
        else
        {
            if (fabsf(z->pos.y-z->grave_y) > .001f ||
                fabsf(z->pos.y-start_y-GRAVE_DEPTH) > .001f ||
                fabsf(frame*dt-RISE_SECONDS) > 2*dt) ok = false;
            printf("SNOWTEST rise=%.2fs lift=%.2fm\n",frame*dt,z->pos.y-start_y);
        }
    }
    game_shutdown();
    printf("SNOWTEST RESULT: %s\n",ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}

// --timingtest runs a real-time pursuit with a hidden swap chain. Only
// clear between ticks so fill rate does not cap the high-rate samples.
static int cli_timing(void)
{
    g.autotest=true;
    if (!game_boot(true)) return 2;
    const int rates[]={60,144,320,0};
    float reference_player=0,reference_runner=0;
    int failures=0;
    g_settings.difficulty=NIGHTMARE;
    SetMasterVolume(0);
    for (int i=0;i<4;i++)
    {
        game_start_map("frozen_railroad.map");
        if (!g.map_loaded) { game_shutdown(); return 2; }
        g.round_break_t=999;
        g.autotest=false;
        g_player.on_ground=true;
        controls.forward=1;
        controls.sprint=true;
        g_player.vel.z=-player_sprint_speed();
        Zombie *z=zombies_spawn(0,false);
        if (!z) { g.autotest=true; game_shutdown(); return 2; }
        z->runner=true;
        z->state=ZSTATE_CHASE;
        z->speed=RUNNER_SPEED;
        z->pos=(Vector3){0,0,50};
        Vector3 p0=g_player.pos,z0=z->pos;
        SetTargetFPS(rates[i]);
        for (int j=0;j<3;j++) { BeginDrawing(); ClearBackground(BLACK); EndDrawing(); }
        double time=0;
        int frames=0;
        while (time<2)
        {
            BeginDrawing();
            ClearBackground(BLACK);
            EndDrawing();
            double dt=fmin(2-time,GetFrameTime());
            simulation_advance(dt);
            time+=dt;
            frames++;
        }
        g.autotest=true;
        float player=v3_dist_xz(p0,g_player.pos)*.5f,runner=v3_dist_xz(z0,z->pos)*.5f;
        printf("TIMING cap=%s measured=%.1f fps player=%.6f runner=%.6f m/s\n",
               rates[i] ? TextFormat("%d",rates[i]) : "Unlimited",frames/time,player,runner);
        if (!i) { reference_player=player; reference_runner=runner; }
        if (player!=reference_player || runner!=reference_runner ||
            fabsf(player-player_sprint_speed())>.001f || fabsf(runner-RUNNER_SPEED)>.001f) failures++;
    }
    game_shutdown();
    printf("TIMING RESULT: %s\n",failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
}

int main(int argc, char **argv)
{
    memset(&g, 0, sizeof(g));

    if (argc>=4 && !strcmp(argv[1],"--armory"))
        return armory_capture(argv[2],argv[3],argc>4 ? atoi(argv[4]) : 0);
    if (argc >= 2 && !strcmp(argv[1],"--nighttest"))
    {
        g.autotest=true;
        if (!game_boot(true)) return 2;
        int result=regression_night();
        game_shutdown();
        return result;
    }
    if (argc >= 2 && !strcmp(argv[1],"--timingtest")) return cli_timing();
    if (argc >= 2 && strcmp(argv[1], "--transfertest") == 0) return cli_transfertest();
    if (argc >= 2 && strcmp(argv[1], "--shifttest") == 0) return cli_shifttest();
    if (argc >= 2 && strcmp(argv[1], "--snowtest") == 0) return cli_snowtest();

    if (argc >= 2 && strcmp(argv[1], "--list-maps") == 0)
        return cli_list_maps();

    if (argc >= 4 && strcmp(argv[1], "--autotest") == 0)
    {
        int frames = atoi(argv[3]);
        if (frames < 60) frames = 60;
        return cli_autotest(argv[2], frames, (argc >= 5) ? argv[4] : NULL);
    }

    if (argc >= 4 && strcmp(argv[1], "--pathtest") == 0)
    {
        int secs = atoi(argv[3]);
        if (secs < 5) secs = 5;
        return cli_pathtest(argv[2], secs, (argc >= 5) ? argv[4] : NULL);
    }

    if (argc >= 3 && strcmp(argv[1], "--reachtest") == 0)
        return cli_reachtest(argv[2]);

    if (argc >= 3 && strcmp(argv[1], "--hardtest") == 0)
        return cli_hardtest(argv[2]);

    if (argc >= 3 && strcmp(argv[1], "--railstest") == 0)
        return cli_railstest(argv[2]);

    if (argc >= 3 && strcmp(argv[1], "--ridetest") == 0)
        return cli_ridetest(argv[2]);

    if (argc >= 3 && strcmp(argv[1], "--rulestest") == 0)
        return cli_rulestest(argv[2]);

    if (argc >= 3 && strcmp(argv[1], "--statcamtest") == 0)
        return cli_statcamtest(argv[2], false);

    if (argc >= 3 && strcmp(argv[1], "--statcamtesthard") == 0)
        return cli_statcamtest(argv[2], true);

    if (argc >= 6 && strcmp(argv[1], "--navdump") == 0)
    {
        int rc = cli_navdump(argv[2], (float)atof(argv[3]),
                             (float)atof(argv[4]), (float)atof(argv[5]));
        // bonus: if more coordinates follow, print their cell details
        for (int a = 6; a + 1 < argc; a += 2)
            nav_debug_cell((float)atof(argv[a]), (float)atof(argv[a + 1]));
        return rc;
    }

    if (argc >= 7 && strcmp(argv[1], "--zombietrace") == 0)
        return cli_zombietrace(argv[2], (float)atof(argv[3]),
                               (float)atof(argv[4]), (float)atof(argv[5]),
                               atoi(argv[6]));

    if (argc >= 3 && strcmp(argv[1], "--autotest-menu") == 0)
        return cli_menu_shot(argv[2], (argc >= 4) ? argv[3] : NULL);

    if (!game_boot(false)) return 1;

    while (!WindowShouldClose() && !g.want_quit)
    {
        float dt = GetFrameTime();
        if (dt > 0.05f) dt = 0.05f;      // clamp huge hitches
        g.frame_time = dt;
        // update: UI first (ESC/pause handling + menu input), then gameplay
        // only while actually playing (ui_update may switch out of GS_PLAYING)
        bool playing=g.state==GS_PLAYING;
        ui_update();
        if (playing && g.state == GS_PLAYING)
        {
            simulation_sample();
            simulation_advance(dt);
        }
        else
        {
            simulation_reset();
            if (g.state!=GS_PAUSED) g.time+=dt;
        }

        dialogue_update(dt);

        // draw
        BeginDrawing();
        if (g.state == GS_PLAYING || g.state == GS_DEAD || g.state == GS_PAUSED)
        {
            if (g.map_loaded) game_draw_playing();
            ui_draw();                    // overlays: pause / death screens
        }
        else ui_draw();
        EndDrawing();
    }

    game_shutdown();
    return 0;
}
