// zombies.c - round flow, spawning (barriers / graves / drop-from-above),
// zombie AI (steering + step-up + gravity), attack and death handling.
#include "game.h"

static Zombie g_zombies[MAX_ZOMBIES];
static int  s_to_spawn = 0;        // zombies left to spawn this round
static int  s_total_this_round = 0;
static int  s_spawned_total = 0;   // all-time this session (autotest stat)
static float s_spawn_timer = 0;

// one unit cube mesh shared by all body parts (scaled per part at draw time)
static Mesh s_zcube = { 0 };
static bool s_zcube_ready = false;
static Material s_zmat = { 0 };
static bool s_zmat_ready = false;

// ---------------------------------------------------------------------------
// Round tuning
// ---------------------------------------------------------------------------
int round_zombie_count(int round)
{
    int n = ROUND_SPAWN_BASE + (round - 1) * ROUND_SPAWN_PER_RND;
    if (round > 10) n += (round - 10) * 2;
    return (n > ROUND_MAX_TO_SPAWN) ? ROUND_MAX_TO_SPAWN : n;
}

float round_zombie_hp(int round)
{
    return (80.0f + 40.0f * round) * hard_zombie_hp_mult();
}

float round_zombie_speed(int round, bool *runner)
{
    // Runners (Snow Drop): red-skinned sprinters that join the horde from
    // g_tun.runner_start_round on. They are FASTER than a normal sprint
    // (3.6 * 1.55 = 5.58) but SLOWER than a single-buy Stams sprint (6.2),
    // so only a Stams player can outrun them.
    float runner_chance = 0.0f;
    if (round >= hard_runner_start_round())
        runner_chance = fminf(g_tun.runner_chance_max,
            g_tun.runner_chance_base +
            g_tun.runner_chance_per_round * (round - g_tun.runner_start_round));
    *runner = (frand_range(0.0f, 1.0f) < runner_chance);
    if (*runner) return RUNNER_SPEED;
    return fminf(1.9f + hard_zombie_speed_cap_add(), 0.9f + 0.06f * round);
}

float round_spawn_interval(int round)
{
    return fmaxf(0.45f, 2.3f - round * 0.12f);
}

// ---------------------------------------------------------------------------
// Reset / counts
// ---------------------------------------------------------------------------
void zombies_reset(void)
{
    memset(g_zombies, 0, sizeof(g_zombies));
    s_to_spawn = 0;
    s_total_this_round = 0;
    s_spawned_total = 0;
    s_spawn_timer = 1.5f;
}

int zombies_total_spawned(void) { return s_spawned_total; }

bool zombies_nearest(Vector3 to, Vector3 *out)
{
    float best = 1e9f;
    bool found = false;
    for (int i = 0; i < MAX_ZOMBIES; i++)
    {
        Zombie *z = &g_zombies[i];
        if (!z->active || z->state == ZSTATE_DYING) continue;
        Vector3 c = { z->pos.x, z->pos.y + 1.1f, z->pos.z };
        float d = Vector3Distance(c, to);
        if (d < best) { best = d; *out = c; found = true; }
    }
    return found;
}

int zombies_alive_count(void)
{
    int n = 0;
    for (int i = 0; i < MAX_ZOMBIES; i++)
        if (g_zombies[i].active && g_zombies[i].state != ZSTATE_DYING) n++;
    return n;
}

int zombies_pending_count(void) { return s_to_spawn; }

// pathtest support: position of the zombie in a given slot (false if gone)
bool zombies_slot_pos(int slot, Vector3 *out)
{
    if (slot < 0 || slot >= MAX_ZOMBIES) return false;
    Zombie *z = &g_zombies[slot];
    if (!z->active || z->state == ZSTATE_DYING) return false;
    *out = z->pos;
    return true;
}

// pathtest support: full state of a slot for debugging stalls
bool zombies_slot_debug(int slot, Vector3 *out, int *state, float *stuck_t,
                        float *detour_t)
{
    if (slot < 0 || slot >= MAX_ZOMBIES) return false;
    Zombie *z = &g_zombies[slot];
    if (!z->active) return false;
    *out = z->pos;
    *state = (int)z->state;
    *stuck_t = z->stuck_t;
    *detour_t = z->detour_t;
    return true;
}

// ---------------------------------------------------------------------------
// Spawning
// ---------------------------------------------------------------------------
int nightmare_runners(int round)
{
    if (round < 1) return 0;
    int count = NIGHT_FIRST_RUNNERS + (round-1)*NIGHT_RUNNERS_PER_ROUND;
    return clampi(count,1,round_zombie_count(round));
}

// Test the whole emergence column against the horizontal view cone. This
// stays conservative even when looking down or zooming out during a spawn.
bool nightmare_spawn_clear(Vector3 p)
{
    Vector3 d=Vector3Subtract(p,g_player.pos);
    float dist=v3_dist_xz(p,g_player.pos);
    if (dist<NIGHT_SPAWN_CLEARANCE) return false;
    float forward=-cosf(g_player.yaw)*d.x-sinf(g_player.yaw)*d.z;
    float across=fabsf(sinf(g_player.yaw)*d.x-cosf(g_player.yaw)*d.z);
    float aspect=(float)GetScreenWidth()/fmaxf(GetScreenHeight(),1);
    float slope=tanf(fmaxf(g_camera.fovy,g_settings.fov)*DEG2RAD*.5f)*aspect;
    float depth=forward*cosf(g_player.pitch)+d.y*sinf(g_player.pitch);
    depth+=fabsf(sinf(g_player.pitch))*2.2f+.5f;
    return depth<0 || across>depth*slope+.65f;
}

static bool runner_due(void)
{
    if (!nightmare_mode() || !s_total_this_round || !s_to_spawn) return false;
    // Spread a guaranteed quota across the wave, starting with a runner.
    int n=nightmare_runners(g.round);
    return s_to_spawn*n/s_total_this_round != (s_to_spawn-1)*n/s_total_this_round;
}

Zombie *zombies_spawn(int idx, bool at_barrier)
{
    for (int i = 0; i < MAX_ZOMBIES; i++)
    {
        Zombie *z = &g_zombies[i];
        if (z->active) continue;

        memset(z, 0, sizeof(*z));
        z->active = true;
        z->outfit = s_spawned_total++ % 4;
        bool runner = false;
        if (nightmare_mode() && g.round_active)
        {
            runner = runner_due();
            z->speed = runner ? RUNNER_SPEED : fminf(1.9f+hard_zombie_speed_cap_add(), .9f+.06f*g.round);
        }
        else z->speed = round_zombie_speed(g.round, &runner);
        z->runner = runner;
        z->maxhp = round_zombie_hp(g.round);
        z->hp = z->maxhp;
        z->attack_cd = 0.5f;
        z->at_barrier = -1;
        z->anim_t = frand_range(0, 6.0f);

        if (at_barrier && g.map.spawn_mode == SPAWN_BARRIERS)
        {
            // idx is the direct barrier index (picked in zombies_update_round)
            int bi = idx % g.map.barrier_count;
            Barrier *b = &g.map.barriers[bi];
            Vector3 out = barrier_outward(b);
            z->pos = (Vector3){ b->pos.x + out.x * 0.75f, b->pos.y, b->pos.z + out.z * 0.75f };
            z->state = ZSTATE_AT_BARRIER;
            z->at_barrier = bi;
        }
        else if (g.map.spawn_mode == SPAWN_GRAVES)
        {
            SpawnPoint *p = &g.map.spawns[idx % g.map.spawn_count];
            z->pos = p->pos;
            z->grave_y = z->pos.y;
            z->pos.y -= GRAVE_DEPTH;
            z->state = ZSTATE_RISING;
            z->state_t = 0;
            sfx_play_at("zombie_rise", p->pos, 0.9f);
        }
        else // SPAWN_DROP
        {
            SpawnPoint *p = &g.map.spawns[idx % g.map.spawn_count];
            z->pos = p->pos;
            z->pos.y += 1.8f;                    // up in the air, falls in
            z->state = ZSTATE_FALLING;
            z->state_t = 0;
        }
        sfx_play_at("zombie_groan", z->pos, 0.7f);
        return z;
    }
    return NULL;
}

void zombies_update_round(float dt)
{
    // round in progress?
    if (g.round_active)
    {
        if (s_to_spawn > 0)
        {
            s_spawn_timer -= dt;
            if (s_spawn_timer <= 0 && zombies_alive_count() < ROUND_MAX_ACTIVE)
            {
                bool fair = runner_due();
                if (g_player.riding && fair) { s_spawn_timer=.25f; return; }
                int pick = GetRandomValue(0, 0x7fffffff);
                if (g.map.spawn_mode == SPAWN_BARRIERS)
                {
                    // room-based spawning: strongly prefer barriers in the
                    // room the player is in; otherwise any visited (opened)
                    // room. Barriers outside all rooms are always eligible.
                    int cand[MAX_BARRIERS * 3];
                    int n = 0;
                    int proom = map_room_of(&g.map, g_player.pos);
                    if (proom >= 0) g.map.rooms[proom].visited = true;
                    for (int i = 0; i < g.map.barrier_count; i++)
                    {
                        int br = g.map.barriers[i].room;
                        if (br < 0) { cand[n++] = i; continue; }
                        if (br == proom) { cand[n++] = i; cand[n++] = i; cand[n++] = i; }
                        else if (g.map.rooms[br].visited) cand[n++] = i;
                    }
                    if (n == 0)
                        for (int i = 0; i < g.map.barrier_count; i++) cand[n++] = i;
                    // One actor can grip a window at a time. Leave the spawn
                    // pending while both entrances to a room are occupied.
                    int free_count = 0;
                    for (int i = 0; i < n; ++i)
                    {
                        const Barrier *b=&g.map.barriers[cand[i]];
                        Vector3 entry=Vector3Add(b->pos,Vector3Scale(barrier_outward(b),.75f));
                        if (fair && (!nightmare_spawn_clear(entry) || !nightmare_spawn_clear(b->pos))) continue;
                        bool occupied = false;
                        for (int j = 0; j < MAX_ZOMBIES; ++j)
                        {
                            const Zombie *other = &g_zombies[j];
                            if (other->active && other->state == ZSTATE_AT_BARRIER &&
                                other->at_barrier == cand[i]) { occupied = true; break; }
                        }
                        if (!occupied) cand[free_count++] = cand[i];
                    }
                    if (!free_count) { s_spawn_timer = .14f; return; }
                    zombies_spawn(cand[pick % free_count], true);
                }
                else if (fair || g.map.junction || g.map.spawn_mode==SPAWN_GRAVES)
                {
                    // Choose local entrances on long maps. A distant grave
                    // beyond two walls can otherwise stall the first wave.
                    int local[MAX_SPAWN_POINTS], n=0, safe[MAX_SPAWN_POINTS], count=0;
                    float radius=g.map.junction ? 32 : 20;
                    for (int i=0; i<g.map.spawn_count; ++i)
                    {
                        Vector3 p=g.map.spawns[i].pos;
                        if (fair && !nightmare_spawn_clear(p)) continue;
                        safe[count++]=i;
                        float distance=v3_dist_xz(p,g_player.pos);
                        if (distance>5 && distance<radius && fabsf(p.y-g_player.pos.y)<2.1f)
                            local[n++]=i;
                    }
                    if (g_player.riding) { s_spawn_timer=.3f; return; }
                    // On the west edge of the trenches every authored entry
                    // can be ahead. Only allow a fallback entirely beyond the
                    // shader's absolute blackout, with room for a full body.
                    if (!count && fair)
                        for (int i=0; i<g.map.spawn_count; ++i)
                            if (v3_dist_xz(g.map.spawns[i].pos,g_player.pos)>NIGHT_VISIBILITY+4)
                                safe[count++]=i;
                    if (!count) { s_spawn_timer=.2f; return; }
                    zombies_spawn(n ? local[pick%n] : safe[pick%count],false);
                }
                else
                    zombies_spawn(pick, false);
                s_to_spawn--;
                s_spawn_timer = round_spawn_interval(g.round);
            }
        }
        else if (zombies_alive_count() == 0)
        {
            // round cleared
            g.round_active = false;
            g.round_break_t = ROUND_BREAK_TIME;
            sfx_play("round_end", 0.8f, 1.0f);
        }
    }
    else
    {
        g.round_break_t -= dt;
        if (g.round_break_t <= 0)
        {
            g.round++;
            g.round_active = true;
            s_total_this_round = round_zombie_count(g.round);
            s_to_spawn = s_total_this_round;
            s_spawn_timer = 1.0f;
            sfx_play("round_start", 0.9f, 1.0f);
            TraceLog(LOG_INFO, "ROUND %d begins: %d zombies, %.0f hp",
                     g.round, s_total_this_round, round_zombie_hp(g.round));
        }
    }
}

// ---------------------------------------------------------------------------
// AI update
// ---------------------------------------------------------------------------
static void zombie_face(Zombie *z, Vector3 target)
{
    float dx = target.x - z->pos.x, dz = target.z - z->pos.z;
    z->yaw = atan2f(dx, dz);
}

void zombies_update(float dt, bool player_alive)
{
    // refresh the shared nav flow field from the player's position
    nav_update(&g.map, g_player.pos, dt);

    for (int i = 0; i < MAX_ZOMBIES; i++)
    {
        Zombie *z = &g_zombies[i];
        if (!z->active) continue;
        z->hit_flash = fmaxf(0, z->hit_flash - dt * 3.0f);

        // ---- Coldner: freeze then slow (thaw timers) ----
        if (z->frozen_t > 0) z->frozen_t -= dt;
        if (z->slow_t > 0) z->slow_t -= dt;

        // ---- Fire Breather burn (Hexforge) ----
        if (z->burn_t > 0 && z->state != ZSTATE_DYING)
        {
            z->burn_t -= dt;
            z->burn_tick += dt;
            while (z->burn_tick >= 0.25f)
            {
                z->burn_tick -= 0.25f;
                int killed = 0;
                Vector3 kpos = { 0 };
                zombies_damage(i, g_tun.fire_burn_dps * 0.25f,
                               z->pos, false, &killed, &kpos);
            }
            if (((int)(g.time * 15.0f) + i) % 3 == 0)
                particles_spawn_sparks((Vector3){ z->pos.x, z->pos.y + 1.0f, z->pos.z }, 1);
        }

        // ---- dying ----
        if (z->state == ZSTATE_DYING)
        {
            z->state_t += dt;
            if (z->state_t > 0.9f) z->active = false;
            continue;
        }

        // Suspend the entire living actor (including attacks, vaulting and
        // tearing). Burn and death continue on their independent timers.
        if (z->frozen_t > 0) continue;

        // random groans
        if (frand_range(0, 1) < dt * 0.12f)
            sfx_play_at("zombie_groan", z->pos, 0.55f);

        // A runner that repeatedly crosses the edge of melee range must
        // still finish its cooldown while pursuing a moving player.
        if (z->runner && z->state == ZSTATE_CHASE)
            z->attack_cd = fmaxf(0, z->attack_cd - dt);
        switch (z->state)
        {
            case ZSTATE_AT_BARRIER:
            {
                Barrier *b = &g.map.barriers[z->at_barrier];
                if (b->boards > 0)
                {
                    // stand outside the window and tear boards off
                    zombie_face(z, b->pos);
                    z->anim_t += dt * 2.2f;
                    b->tear_accum += ZOMBIE_TEARS_PER_S * dt;
                    if (b->tear_accum >= 1.0f)
                    {
                        b->tear_accum -= 1.0f;
                        b->boards--;
                        sfx_play_at("board_break", b->pos, 0.8f);
                        b->split_time = 0.48f;
                        b->split_y = board_height(b->boards);
                        Vector3 split = b->pos;
                        split.y += b->split_y;
                        particles_spawn_debris(split, 12);
                    }
                }
                else
                {
                    // opening clear: climb through (scripted, avoids pathing
                    // around the outside of the wall)
                    zombie_face(z, g_player.pos);
                    Vector3 out = barrier_outward(b);
                    Vector3 inside = { b->pos.x - out.x * 0.95f, b->pos.y, b->pos.z - out.z * 0.95f };
                    Vector3 d = Vector3Subtract(inside, z->pos);
                    float len = Vector3Length(d);
                    if (len < 0.3f)
                    {
                        z->state = ZSTATE_CHASE;
                        z->state_t = 0;
                    }
                    else
                    {
                        z->pos.x += (d.x / len) * z->speed * dt;
                        z->pos.z += (d.z / len) * z->speed * dt;
                        z->pos.y = b->pos.y;
                        z->anim_t += dt * 4.5f;
                    }
                }
            } break;

            case ZSTATE_RISING:
            {
                z->state_t += dt;
                // Hand first, a brief brace on the mound, then straighten.
                float p = fminf(z->state_t/RISE_SECONDS, 1.0f);
                float lift = p < 0.25f ? 1.8f*p : 0.45f + (p - 0.25f)*(0.55f/0.75f);
                z->pos.y = z->grave_y - GRAVE_DEPTH*(1.0f - lift);
                if ((z->state_t >= 0.14f && z->state_t - dt < 0.14f) ||
                    (z->state_t >= 0.78f && z->state_t - dt < 0.78f))
                    particles_spawn_debris((Vector3){ z->pos.x, z->grave_y + 0.05f, z->pos.z }, 9);
                zombie_face(z, g_player.pos);
                if (p >= 1.0f)
                {
                    z->state = ZSTATE_CHASE;
                    z->state_t = 0;
                }
            } break;

            case ZSTATE_FALLING:
            {
                z->vel.y -= ZOMBIE_GRAVITY * dt;
                z->pos.y += z->vel.y * dt;
                bool og = false;
                // simple landing probe (reuse full move for XZ too)
                map_move_aabb(&g.map, &z->pos, &z->vel, dt, ZOMBIE_RADIUS,
                              ZOMBIE_HEIGHT, ZOMBIE_STEP_HEIGHT, &og);
                if (og)
                {
                    z->state = ZSTATE_CHASE;
                    z->state_t = 0;
                    sfx_play_at("zombie_land", z->pos, 0.8f);
                    particles_spawn_debris(z->pos, 4);
                }
            } break;

            case ZSTATE_CHASE:
            {
                if (!player_alive) break;
                z->anim_t += dt * (z->runner ? 9.0f : 4.5f) * (z->slow_t>0 ? .6f : 1);

                // the train is leaving: chase it flat-out (still slower
                // than the train itself - they can never catch it)
                if (player_riding_train())
                {
                    Vector3 tgt = (Vector3){ g_player.pos.x, z->pos.y, g_player.pos.z };
                    Vector3 dir = { tgt.x - z->pos.x, 0, tgt.z - z->pos.z };
                    float len = sqrtf(dir.x * dir.x + dir.z * dir.z);
                    if (len > 0.001f) { dir.x /= len; dir.z /= len; }
                    float spd = fmaxf(z->speed, ride_speed_now());
                    z->vel.x = dir.x * spd;
                    z->vel.z = dir.z * spd;
                    bool og = false;
                    z->vel.y -= ZOMBIE_GRAVITY * dt;
                    map_move_aabb(&g.map, &z->pos, &z->vel, dt, ZOMBIE_RADIUS,
                                  ZOMBIE_HEIGHT, ZOMBIE_STEP_HEIGHT, &og);
                    // never attack the rider: out of melee range by design
                    break;
                }

                float dist = v3_dist_xz(z->pos, g_player.pos);

                // Second Wind: while the player is collapsed, zombies lose
                // interest and shamble away from them until they stand up
                if (g_player.collapsed)
                {
                    z->vel.x = (z->pos.x - g_player.pos.x);
                    z->vel.z = (z->pos.z - g_player.pos.z);
                    float vl = sqrtf(z->vel.x * z->vel.x + z->vel.z * z->vel.z);
                    if (vl > 0.001f)
                    {
                        z->vel.x = z->vel.x / vl * z->speed * 0.7f;
                        z->vel.z = z->vel.z / vl * z->speed * 0.7f;
                    }
                    bool og = false;
                    z->vel.y -= ZOMBIE_GRAVITY * dt;
                    map_move_aabb(&g.map, &z->pos, &z->vel, dt, ZOMBIE_RADIUS,
                                  ZOMBIE_HEIGHT, ZOMBIE_STEP_HEIGHT, &og);
                    break;
                }

                // attack range is 3D: a zombie standing on a berm 2.6 m
                // above your head is NOT in melee range - keep walking
                float dy = fabsf(z->pos.y - g_player.pos.y);
                if (dist < ZOMBIE_ATTACK_RANGE && dy <= 1.2f)
                {
                    z->state = ZSTATE_ATTACK;
                    z->state_t = 0;
                    break;
                }

                // ---- steering target ----
                // Straight at the player when close or with a clear line of
                // sight; otherwise follow the nav flow field, which routes
                // around walls, down trenches and through doorways instead
                // of grinding into the first obstacle.
                Vector3 tgt = g_player.pos;
                bool guided = false;
                // Direct beeline is only valid when the height difference is
                // crossable (ZOMBIE_STEP ladders/berm edges). Standing on a
                // bunker roof directly above the player, the straight line
                // goes through solid ground: consult nav even up close.
                float dy_total = fabsf(z->pos.y - g_player.pos.y);
                if (dist > 3.0f || dy_total > 1.2f)
                {
                    // "can I WALK straight to the player?" - cast the ray at
                    // step height, not eye height: zombies can see over an
                    // altar or crate they can never climb and would then
                    // beeline straight into it forever
                    Vector3 eye = { z->pos.x, z->pos.y + 0.55f, z->pos.z };
                    Vector3 chest = { g_player.pos.x, g_player.pos.y + 0.55f, g_player.pos.z };
                    Vector3 dv = Vector3Subtract(chest, eye);
                    float dl = Vector3Length(dv);
                    bool visible = (dl <= 0.01f);
                    if (!visible)
                    {
                        Ray ray = { eye, { dv.x / dl, dv.y / dl, dv.z / dl } };
                        RayCollision rc = map_raycast(&g.map, ray, dl);
                        visible = !rc.hit && dy_total < 1.2f;
                    }
                    if (!visible)
                    {
                        guided = nav_steer(&g.map, z->pos, &tgt);

                        // Ledge hysteresis: at the seam between two ground
                        // levels the zombie's nav cell flips every frame, and
                        // the flow field answers with opposite directions -
                        // net movement zero, zombie pinned at the edge. When
                        // the new direction is a >135 degree reversal of the
                        // last committed one, keep the old direction for a
                        // moment instead of flip-flopping.
                        if (guided)
                        {
                            float ndx = tgt.x - z->pos.x, ndz = tgt.z - z->pos.z;
                            float nlen = sqrtf(ndx * ndx + ndz * ndz);
                            if (nlen > 0.001f)
                            {
                                ndx /= nlen; ndz /= nlen;
                                if (z->nav_have && (ndx * z->nav_dx + ndz * z->nav_dz) < -0.7f)
                                {
                                    z->nav_have = false;
                                    // reversal: re-project the old direction
                                    // one metre out and stick to it
                                    tgt = (Vector3){ z->pos.x + z->nav_dx,
                                                     z->pos.y,
                                                     z->pos.z + z->nav_dz };
                                }
                                else
                                {
                                    z->nav_dx = ndx; z->nav_dz = ndz;
                                    z->nav_have = true;
                                }
                            }
                        }
                    }
                }

                Vector3 dir = { tgt.x - z->pos.x, 0, tgt.z - z->pos.z };
                float len = sqrtf(dir.x * dir.x + dir.z * dir.z);
                if (len > 0.001f) { dir.x /= len; dir.z /= len; }

                // ---- anti-stuck ----
                // barely moved since last frame while chasing: after a
                // second of that, lunge in a random direction for a moment
                // (unsticks doorway / corner pile-ups)
                float moved = v3_dist_xz(z->pos, z->last_pos);
                z->last_pos = z->pos;
                if (moved < z->speed * dt * 0.3f)
                    z->stuck_t += dt;
                else
                    z->stuck_t = fmaxf(0.0f, z->stuck_t - dt * 2.0f);
                if (z->stuck_t > 1.0f)
                {
                    z->stuck_t = 0.0f;
                    z->detour_t = 0.9f;
                    z->detour_slide = false;
                    float a = frand_range(0.0f, 2.0f * PI);
                    z->detour_x = cosf(a);
                    z->detour_z = sinf(a);
                }
                if (z->detour_t > 0.0f)
                {
                    z->detour_t -= dt;
                    if (z->detour_slide)
                    {
                        // wall slide: go full speed along the wall toward
                        // the target instead of grinding into the face
                        dir.x = z->detour_x;
                        dir.z = z->detour_z;
                    }
                    else
                    {
                        dir.x += z->detour_x * 1.2f;
                        dir.z += z->detour_z * 1.2f;
                        len = sqrtf(dir.x * dir.x + dir.z * dir.z);
                        if (len > 0.001f) { dir.x /= len; dir.z /= len; }
                    }
                }

                // separation from other zombies: strong up close so the horde
                // fans out into an attack arc, weak at range so zombies
                // funnel through doorways as a column instead of jamming
                // shoulder-first into the walls beside the opening
                float sep_w = 0.8f * clampf(4.0f / fmaxf(dist, 0.5f), 0.25f, 1.0f);
                for (int j = 0; j < MAX_ZOMBIES; j++)
                {
                    if (j == i) continue;
                    Zombie *o = &g_zombies[j];
                    if (!o->active || o->state == ZSTATE_DYING) continue;
                    // XZ-only separation would shove zombies standing on a
                    // berm/roof by crowds below them (they are not actually
                    // touching) - only separate within a plausible body band
                    if (fabsf(z->pos.y - o->pos.y) > 1.2f) continue;
                    float dx = z->pos.x - o->pos.x, dz = z->pos.z - o->pos.z;
                    float d2 = dx * dx + dz * dz;
                    float spacing = dist < 3.0f ? .535f : .65f;
                    if (d2 > 0.0001f && d2 < spacing * spacing)
                    {
                        float d = sqrtf(d2);
                        dir.x += dx / d * sep_w;
                        dir.z += dz / d * sep_w;
                    }
                }
                // When a crowd pushes the front approach shut, peel around
                // the flank until a space opens.
                if (dist<3.2f && dy<1.2f && dist>.1f)
                {
                    float x=(g_player.pos.x-z->pos.x)/dist;
                    float zdir=(g_player.pos.z-z->pos.z)/dist;
                    float forward=dir.x*x+dir.z*zdir;
                    if (forward<.45f)
                    {
                        float side=(i%2 ? 1.f : -1.f);
                        dir.x=.3f*x+side*zdir;
                        dir.z=.3f*zdir-side*x;
                    }
                }
                len = sqrtf(dir.x * dir.x + dir.z * dir.z);
                if (len > 0.001f) { dir.x /= len; dir.z /= len; }

                // remember the direction we WANT to travel (for the
                // wall-contact check after the move)
                float want_x = dir.x, want_z = dir.z;

                float spd = z->speed;
                if (z->slow_t > 0) spd *= 0.6f;      // below walker speed
                z->vel.x = dir.x * spd;
                z->vel.z = dir.z * spd;
                z->vel.y -= ZOMBIE_GRAVITY * dt;
                bool og = false;
                map_move_aabb(&g.map, &z->pos, &z->vel, dt, ZOMBIE_RADIUS,
                              ZOMBIE_HEIGHT, ZOMBIE_STEP_HEIGHT, &og);

                // bumped a wall this frame? (map_move_aabb zeroes the
                // blocked axis) - start a short slide along the wall so the
                // zombie rounds corners and unwedges from door jambs at
                // full speed instead of grinding. The slide direction is
                // PROBED: nudge half a metre to either side and keep the
                // side from which the blocked axis is actually clear (a
                // corner-clipped body often only escapes one way).
                if (z->detour_t <= 0.0f)
                {
                    bool wall_x = (fabsf(z->vel.x) < 0.001f && fabsf(want_x) > 0.15f);
                    bool wall_z = (fabsf(z->vel.z) < 0.001f && fabsf(want_z) > 0.15f);
                    if (wall_x && !wall_z)
                    {
                        float step = (want_x > 0) ? 0.06f : -0.06f;
                        Vector3 pn = { z->pos.x + step, z->pos.y, z->pos.z + 0.50f };
                        Vector3 pp = { z->pos.x + step, z->pos.y, z->pos.z - 0.50f };
                        bool n_ok = map_body_fits(&g.map, pn, ZOMBIE_RADIUS, ZOMBIE_HEIGHT);
                        bool p_ok = map_body_fits(&g.map, pp, ZOMBIE_RADIUS, ZOMBIE_HEIGHT);
                        if (n_ok || p_ok)
                        {
                            z->detour_t = 0.45f;
                            z->detour_slide = true;
                            z->detour_x = 0.0f;
                            // prefer the side the target is on when both work
                            if (n_ok && p_ok)
                                z->detour_z = (tgt.z >= z->pos.z) ? 1.0f : -1.0f;
                            else z->detour_z = n_ok ? 1.0f : -1.0f;
                        }
                    }
                    else if (wall_z && !wall_x)
                    {
                        float step = (want_z > 0) ? 0.06f : -0.06f;
                        Vector3 pn = { z->pos.x + 0.50f, z->pos.y, z->pos.z + step };
                        Vector3 pp = { z->pos.x - 0.50f, z->pos.y, z->pos.z + step };
                        bool n_ok = map_body_fits(&g.map, pn, ZOMBIE_RADIUS, ZOMBIE_HEIGHT);
                        bool p_ok = map_body_fits(&g.map, pp, ZOMBIE_RADIUS, ZOMBIE_HEIGHT);
                        if (n_ok || p_ok)
                        {
                            z->detour_t = 0.45f;
                            z->detour_slide = true;
                            z->detour_z = 0.0f;
                            if (n_ok && p_ok)
                                z->detour_x = (tgt.x >= z->pos.x) ? 1.0f : -1.0f;
                            else z->detour_x = n_ok ? 1.0f : -1.0f;
                        }
                    }
                }

                // look where you are going; face the player up close
                if (dist < 4.0f || !guided) zombie_face(z, g_player.pos);
                else zombie_face(z, tgt);
            } break;

            case ZSTATE_ATTACK:
            {
                if (!player_alive || g_player.collapsed || g_player.riding) { z->state = ZSTATE_CHASE; break; }
                zombie_face(z, g_player.pos);
                z->anim_t += dt * 5.0f;
                z->attack_cd -= dt;
                float dist = v3_dist_xz(z->pos, g_player.pos);
                // 3D range (see CHASE): too far above/below -> resume chase
                float dy = fabsf(z->pos.y - g_player.pos.y);
                if (dist > ZOMBIE_ATTACK_RANGE * 1.25f || dy > 1.2f)
                {
                    z->state = ZSTATE_CHASE;
                    break;
                }
                if (z->attack_cd <= 0)
                {
                    z->attack_cd = ZOMBIE_ATTACK_CD;
                    sfx_play_at("zombie_attack", z->pos, 0.8f);
                    if (dist <= ZOMBIE_ATTACK_RANGE + 0.2f)
                        player_damage_hit();
                }
            } break;

            default: break;
        }
    }
}

// ---------------------------------------------------------------------------
// Combat
// ---------------------------------------------------------------------------
static BoundingBox zombie_body_bb(const Zombie *z)
{
    return (BoundingBox){
        (Vector3){ z->pos.x - ZOMBIE_RADIUS * 0.9f, z->pos.y + 0.05f, z->pos.z - ZOMBIE_RADIUS * 0.9f },
        (Vector3){ z->pos.x + ZOMBIE_RADIUS * 0.9f, z->pos.y + ZOMBIE_JAW_HEIGHT, z->pos.z + ZOMBIE_RADIUS * 0.9f }
    };
}

static BoundingBox zombie_head_bb(const Zombie *z)
{
    return (BoundingBox){
        (Vector3){ z->pos.x - 0.17f, z->pos.y + ZOMBIE_JAW_HEIGHT, z->pos.z - 0.17f },
        (Vector3){ z->pos.x + 0.17f, z->pos.y + ZOMBIE_HEIGHT, z->pos.z + 0.17f }
    };
}

// grenade / explosion damage: falloff from the center, kills award points
void zombies_apply_explosion(Vector3 pos, float radius, float max_damage)
{
    for (int i = 0; i < MAX_ZOMBIES; i++)
    {
        Zombie *z = &g_zombies[i];
        if (!z->active || z->state == ZSTATE_DYING) continue;
        float d = Vector3Distance(z->pos, pos);
        if (d > radius) continue;
        float dmg = max_damage * (1.0f - d / radius);
        int killed = 0;
        Vector3 kpos = { 0 };
        zombies_damage(i, dmg, z->pos, false, &killed, &kpos);
    }
}

int zombies_raycast(Ray ray, float max_dist, ZombieHit *out, int max_out)
{
    int n = 0;
    for (int i = 0; i < MAX_ZOMBIES && n < max_out; i++)
    {
        Zombie *z = &g_zombies[i];
        if (!z->active || z->state == ZSTATE_DYING) continue;

        RayCollision h = GetRayCollisionBox(ray, zombie_head_bb(z));
        if (h.hit && h.distance < max_dist)
        {
            out[n].index = i; out[n].dist = h.distance; out[n].head = true; n++;
            continue;   // head supersedes body
        }
        h = GetRayCollisionBox(ray, zombie_body_bb(z));
        if (h.hit && h.distance < max_dist)
        {
            out[n].index = i; out[n].dist = h.distance; out[n].head = false; n++;
        }
    }

    // sort by distance (insertion sort, tiny n)
    for (int i = 1; i < n; i++)
    {
        ZombieHit key = out[i];
        int j = i - 1;
        while (j >= 0 && out[j].dist > key.dist) { out[j + 1] = out[j]; j--; }
        out[j + 1] = key;
    }
    return n;
}

void zombies_damage(int index, float dmg, Vector3 at, bool headshot,
                    int *killed_out, Vector3 *kill_pos)
{
    if (killed_out) *killed_out = 0;
    if (index < 0 || index >= MAX_ZOMBIES) return;
    Zombie *z = &g_zombies[index];
    if (!z->active || z->state == ZSTATE_DYING) return;

    // Instakill power-up: any damage kills
    if (instakill_active()) dmg = z->hp + 1.0f;
    z->hp -= dmg;
    z->hit_flash = 1.0f;
    particles_spawn_blood(at, headshot ? 10 : 6);
    sfx_play_at("zombie_hit", at, 0.6f);

    if (z->hp <= 0)
    {
        if (z->state == ZSTATE_RISING) z->pos.y = z->grave_y;
        z->state = ZSTATE_DYING;
        z->state_t = 0;
        g_player.points += points_per_kill();
        g_player.kills++;
        if (killed_out) *killed_out = 1;
        if (kill_pos) *kill_pos = z->pos;
        particles_spawn_blood((Vector3){ z->pos.x, z->pos.y + 1.0f, z->pos.z }, 14);
        sfx_play_at("zombie_death", z->pos, 0.8f);
        if (headshot) sfx_play_at("headshot", at, 0.7f);

        // Snow Drop: chance to drop a power-up at the corpse
        powerups_maybe_drop(z->pos);

        // remember the corpse for the Bodies setting
        corpses_add(z);
    }
}

// ---------------------------------------------------------------------------
// Rendering and original box fallback for missing character assets
// ---------------------------------------------------------------------------
static void ensure_zombie_materials(void)
{
    if (!s_zcube_ready)
    {
        // unit cube with 0..1 UVs per face
        Mesh m = { 0 };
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
                                            (j >= 2) ? 1.0f : 0.0f };
            }
            unsigned short *ix = &idx[i * 6];
            ix[0] = i * 4 + 0; ix[1] = i * 4 + 1; ix[2] = i * 4 + 2;
            ix[3] = i * 4 + 0; ix[4] = i * 4 + 2; ix[5] = i * 4 + 3;
        }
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
        s_zcube = m;
        s_zcube_ready = true;
    }
    if (!s_zmat_ready)
    {
        s_zmat = LoadMaterialDefault();
        s_zmat.maps[MATERIAL_MAP_DIFFUSE].texture = *assets_tex("zombie_skin");
        s_zmat_ready = true;
    }
}

// draw one body part: cube scaled, positioned, rotated around the zombie
// body tint: WHITE walkers, red-tinted runners, ice-blue frozen (Coldner)
static Color zombie_body_tint(const Zombie *z)
{
    if (z->frozen_t > 0)
    {
        // thawing: the ice blue stays but fades lighter over time
        float f = fminf(1.0f, z->frozen_t / .27f);
        return (Color){ (unsigned char)lerpf(200, 150, f),
                        (unsigned char)lerpf(225, 235, f), 255, 255 };
    }
    if (z->slow_t > 0) return ColorLerp(WHITE,(Color){104,189,255,255},clampf(z->slow_t/.45f,0,1));
    if (z->runner) return (Color){ 215, 105, 95, 255 };   // clearly red skin
    return WHITE;
}

static void zpart(Vector3 center, Vector3 size, float yaw, float tint_flash,
                  Color body, Texture2D *tex)
{
    ensure_zombie_materials();
    s_zmat.maps[MATERIAL_MAP_DIFFUSE].texture = *tex;
    Color flash = (Color){ 255, 120, 110, 255 };
    s_zmat.maps[MATERIAL_MAP_DIFFUSE].color = (Color){
        (unsigned char)lerpf(body.r, flash.r, tint_flash),
        (unsigned char)lerpf(body.g, flash.g, tint_flash),
        (unsigned char)lerpf(body.b, flash.b, tint_flash), 255 };

    Matrix mat = MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(center.x, center.y, center.z));
    // scale: build as scale * rotate * translate
    Matrix scl = MatrixScale(size.x, size.y, size.z);
    mat = MatrixMultiply(scl, mat);
    DrawMesh(s_zcube, s_zmat, mat);
}

void zombies_draw(void)
{
    Texture2D *skin = assets_tex("zombie_skin");
    Texture2D *cloth = assets_tex("zombie_cloth");

    for (int i = 0; i < MAX_ZOMBIES; i++)
    {
        Zombie *z = &g_zombies[i];
        if (!z->active) continue;

        if (zombie_model_draw(z, zombie_body_tint(z))) continue;

        float flash = z->hit_flash * 0.7f;
        float yaw = z->yaw;

        // dying: fall forward
        float fall = 0.0f;
        float sink = 0.0f;
        if (z->state == ZSTATE_DYING)
        {
            fall = fminf(1.0f, z->state_t / 0.9f);
            sink = fall * 0.4f;
        }
        float y0 = z->pos.y - sink;

        Color tint = zombie_body_tint(z);

        float swing = sinf(z->anim_t);
        float swing2 = sinf(z->anim_t + PI);

        // torso
        zpart((Vector3){ z->pos.x, y0 + 1.02f, z->pos.z },
              (Vector3){ 0.56f, 0.72f, 0.32f }, yaw, flash, tint, cloth);

        // head (tilts when falling)
        float heady = y0 + 1.56f - fall * 0.5f;
        zpart((Vector3){ z->pos.x, heady, z->pos.z + fall * 0.45f },
              (Vector3){ 0.34f, 0.34f, 0.34f }, yaw, flash, tint, skin);

        // arms: classic forward reach; swing while walking
        float fw = z->runner ? 0.55f : 0.30f + 0.08f * swing;
        if (z->state == ZSTATE_ATTACK) fw = 0.55f + 0.18f * sinf(z->anim_t * 3.0f);
        float sy = sinf(yaw), cy = cosf(yaw);
        // forward / right vectors in world space for arm placement
        Vector3 fwd = { sy, 0, cy };
        Vector3 rgt = { cy, 0, -sy };
        float arm_len = 0.62f;
        float arm_fwd = 0.10f + arm_len * 0.5f + fw;

        Vector3 armc = {
            z->pos.x + fwd.x * arm_fwd + rgt.x * 0.36f,
            y0 + 1.22f - fall * 0.6f,
            z->pos.z + fwd.z * arm_fwd + rgt.z * 0.36f };
        // arms oriented along the facing direction
        Matrix arm_rot = MatrixMultiply(
            MatrixScale(0.16f, 0.16f, arm_len),
            MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(armc.x, armc.y, armc.z)));
        s_zmat.maps[MATERIAL_MAP_DIFFUSE].texture = *skin;
        s_zmat.maps[MATERIAL_MAP_DIFFUSE].color = (Color){
            (unsigned char)lerpf(255, 255, flash),
            (unsigned char)lerpf(255, 120, flash),
            (unsigned char)lerpf(255, 110, flash), 255 };
        DrawMesh(s_zcube, s_zmat, arm_rot);

        Matrix arm_rot2 = MatrixMultiply(
            MatrixScale(0.16f, 0.16f, arm_len),
            MatrixMultiply(MatrixRotateY(yaw),
                MatrixTranslate(z->pos.x + fwd.x * arm_fwd - rgt.x * 0.36f,
                                y0 + 1.22f - fall * 0.6f,
                                z->pos.z + fwd.z * arm_fwd - rgt.z * 0.36f)));
        DrawMesh(s_zcube, s_zmat, arm_rot2);

        // legs (only above ground when rising/falling)
        float legy = y0 + 0.33f;
        zpart((Vector3){ z->pos.x + rgt.x * 0.14f + swing * 0.10f * fwd.x,
                         legy, z->pos.z + rgt.z * 0.14f + swing * 0.10f * fwd.z },
              (Vector3){ 0.20f, 0.66f, 0.22f }, yaw, flash, tint, cloth);
        zpart((Vector3){ z->pos.x - rgt.x * 0.14f + swing2 * 0.10f * fwd.x,
                         legy, z->pos.z - rgt.z * 0.14f + swing2 * 0.10f * fwd.z },
              (Vector3){ 0.20f, 0.66f, 0.22f }, yaw, flash, tint, cloth);
    }
}

// ---------------------------------------------------------------------------
// Hexforge variant damage (Snow Drop)
// ---------------------------------------------------------------------------
// Dead Wire: for tightly packed hordes. The hit zombie's own damage is
// shared with the whole cluster inside deadwire_radius: the most damaged
// zombie in the cluster "discharges" into everyone nearby.
void zombies_apply_deadwire(Vector3 at, float hit_dmg)
{
    // find the most damaged zombie near the impact
    int weakest = -1;
    float best_frac = -1.0f;
    for (int i = 0; i < MAX_ZOMBIES; i++)
    {
        Zombie *z = &g_zombies[i];
        if (!z->active || z->state == ZSTATE_DYING) continue;
        if (Vector3Distance(z->pos, at) > g_tun.deadwire_radius) continue;
        float frac = 1.0f - z->hp / z->maxhp;
        if (frac > best_frac) { best_frac = frac; weakest = i; }
    }
    if (weakest < 0) return;

    // that zombie's damage (its missing hp) times the share fraction
    float share_dmg = (1.0f - g_zombies[weakest].hp / g_zombies[weakest].maxhp)
                      * hit_dmg * g_tun.deadwire_share;
    if (share_dmg <= 0) return;

    for (int i = 0; i < MAX_ZOMBIES; i++)
    {
        Zombie *z = &g_zombies[i];
        if (!z->active || z->state == ZSTATE_DYING) continue;
        if (Vector3Distance(z->pos, at) > g_tun.deadwire_radius) continue;
        int killed = 0;
        Vector3 kpos = { 0 };
        zombies_damage(i, share_dmg, z->pos, false, &killed, &kpos);
    }
    particles_spawn_sparks(at, 22);
}

// Fire Breather: flame cone in front of the muzzle plus burning DoT
void zombies_apply_firecone(Vector3 from, Vector3 dir)
{
    float range = g_tun.fire_cone_range;
    float cos_half = cosf(g_tun.fire_cone_angle * DEG2RAD);
    for (int i = 0; i < MAX_ZOMBIES; i++)
    {
        Zombie *z = &g_zombies[i];
        if (!z->active || z->state == ZSTATE_DYING) continue;
        Vector3 to = Vector3Subtract(z->pos, from);
        float d = Vector3Length(to);
        if (d > range || d < 0.01f) continue;
        to = Vector3Scale(to, 1.0f / d);
        if (Vector3DotProduct(to, dir) < cos_half) continue;

        // instant cone tick + burn over time
        int killed = 0;
        Vector3 kpos = { 0 };
        zombies_damage(i, g_tun.fire_burn_dps * 0.25f, z->pos, false, &killed, &kpos);
        z->burn_t = g_tun.fire_burn_time;
    }
    // a few embers along the cone
    Vector3 mid = Vector3Add(from, Vector3Scale(dir, range * 0.5f));
    for (int i = 0; i < 4; i++)
        particles_spawn_sparks(Vector3Add(mid, (Vector3){ frand_range(-0.3f, 0.3f),
            frand_range(0.2f, 1.4f), frand_range(-0.3f, 0.3f) }), 3);
}

// A single short pulse, centred on the struck enemy. Affected neighbours
// never propagate it. Check the torso-to-torso segment against solid cover.
void zombies_apply_freeze(int idx)
{
    if (idx < 0 || idx >= MAX_ZOMBIES || !g_zombies[idx].active) return;
    Vector3 center = Vector3Add(g_zombies[idx].pos, (Vector3){0,.95f,0});
    particles_frost(center, 30);
    sfx_play_at("ice_break", center, .91f);
    for (int i = 0; i < MAX_ZOMBIES; ++i)
    {
        Zombie *z = &g_zombies[i];
        if (!z->active || z->state == ZSTATE_DYING) continue;
        Vector3 at = Vector3Add(z->pos, (Vector3){0,.95f,0});
        Vector3 delta = Vector3Subtract(at, center);
        float distance = Vector3Length(delta);
        if (distance > COLDNER_RADIUS) continue;
        if (distance > .01f)
        {
            Ray segment = {center,Vector3Scale(delta,1/distance)};
            bool blocked = map_raycast(&g.map,segment,distance).hit;
            for (int j=0; j<g.map.door_count && !blocked; ++j)
            {
                Door *door=&g.map.doors[j];
                if (door->open) continue;
                RayCollision wall = GetRayCollisionBox(segment,door_bb(door));
                blocked = wall.hit && wall.distance < distance;
            }
            if (blocked) continue;
        }
        float hold = i == idx ? 1.6f : 1.05f;
        z->frozen_t = fmaxf(z->frozen_t, hold);
        z->slow_t = fmaxf(z->slow_t, hold + (i == idx ? 2.4f : 1.15f));
        z->hit_flash = 0;
        if (i != idx) particles_frost(at, 12);
    }
}

// Frozen Railroad train sweep: everything in the z-band [z0,z1] whose x
// falls behind the train nose dies instantly. Returns the kill count.
int zombies_train_sweep(float z0, float z1, float nose_x, float tail_x)
{
    int kills = 0;
    for (int i = 0; i < MAX_ZOMBIES; i++)
    {
        Zombie *z = &g_zombies[i];
        if (!z->active || z->state == ZSTATE_DYING) continue;
        if (z->pos.z < z0 || z->pos.z > z1) continue;
        if (z->pos.x < nose_x || z->pos.x > tail_x) continue;
        int killed = 0;
        Vector3 kpos = { 0 };
        zombies_damage(i, 100000.0f, z->pos, false, &killed, &kpos);
        kills++;
    }
    return kills;
}

bool zombie_on_tracks(int idx, float z0, float z1)
{
    if (idx < 0 || idx >= MAX_ZOMBIES) return false;
    Zombie *z = &g_zombies[idx];
    return z->active && z->pos.z >= z0 && z->pos.z <= z1;
}
