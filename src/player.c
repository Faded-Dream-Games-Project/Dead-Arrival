// player.c - first person controller: movement, camera, weapons handling,
// economy (points), interaction (wall buys, mystery box, barrier repair)
// and the procedurally drawn viewmodel.
#include "game.h"

Player g_player;
Camera3D g_camera;

static bool fire_pressed_edge = false;   // consumed by semi-auto weapons

// ---------------------------------------------------------------------------
// Reset / spawn
// ---------------------------------------------------------------------------
void player_reset(Vector3 spawn, float yaw)
{
    memset(&g_player, 0, sizeof(g_player));
    g_player.pos = spawn;
    g_player.yaw = yaw * DEG2RAD;
    g_player.pitch = 0;
    g_player.hp = 100;                 // display value; hits_taken is the truth
    g_player.cur_slot = 0;
    g_player.slot_count = 2;            // Hoarder's Hooch raises to 3/4
    g_player.grenades = GRENADE_START;
    player_reset_grenades();
    reload_drops_reset();

    for (int i = 0; i < MAX_WEAPON_SLOTS; i++) g_player.slots[i].def = -1;

    // starting weapon from weapons.cfg (start = 1)
    for (int i = 0; ; i++)
    {
        const WeaponDef *d = weapons_get(i);
        if (!d) break;
        if (d->start_weapon) { player_give_weapon(i, false); break; }
    }
    // no start weapon defined -> first weapon in cfg
    if (g_player.slots[0].def < 0 && weapons_get(0))
        player_give_weapon(0, false);
}

// ---------------------------------------------------------------------------
// A prone player reserves enough floor space to turn in place. The same
// bounds are used during the transition, movement and crowd resolution.
static float stance_radius(Stance stance) { return stance==PRONE ? .80f : PLAYER_RADIUS; }
static float stance_height(Stance stance)
{
    return stance==PRONE ? .48f : stance==CROUCHED ? 1.17f : PLAYER_HEIGHT;
}

float player_radius(void) { return stance_radius(g_player.stance); }
float player_eye(void)
{
    float target=g_player.stance==PRONE ? .34f : g_player.stance==CROUCHED ? 1.04f : PLAYER_EYE;
    if (g_player.stance_time<=0) return target;
    float f=g_player.stance_time/g_player.stance_duration;
    return lerpf(target,g_player.eye_from,f*f*(3-2*f));
}

float player_height(void)
{
    // Reserve room above the moving eye while dropping. On the way up,
    // take the full cleared height before the player can walk under a beam.
    return fmaxf(stance_height(g_player.stance),player_eye()+.13f);
}

static void animate_stance(float dt)
{
    g_player.stance_time=fmaxf(0,g_player.stance_time-dt);
    float t=g_player.stance_time>0 ? g_player.stance_time/g_player.stance_duration : 0;
    float low=clampf((PLAYER_EYE-player_eye())/(PLAYER_EYE-.34f),0,1);
    float stride=clampf(hypotf(g_player.vel.x,g_player.vel.z),0,1);
    g_player.lean=low*stride*sinf(g_player.bob_t)*.065f+
                   sinf(t*PI)*(g_player.eye_from>player_eye() ? -.12f : .08f);
}

static bool fits_stance(Stance stance)
{
    Vector3 pos=g_player.pos;
    float r=stance_radius(stance), h=stance_height(stance);
    if (stance==PRONE && (!g_player.on_ground || g_player.riding)) return false;
    if (stance==PRONE) h=fmaxf(h,player_eye()+.13f);
    if (!map_body_fits(&g.map,pos,r,h)) return false;
    for (int i=0;i<g.map.barrier_count;i++)
    {
        BoundingBox b=barrier_bb(&g.map.barriers[i]);
        if (pos.y+h>b.min.y && pos.y<b.max.y && pos.x+r>b.min.x && pos.x-r<b.max.x &&
            pos.z+r>b.min.z && pos.z-r<b.max.z) return false;
    }
    for (int i=0;i<MAX_ZOMBIES;i++)
    {
        Vector3 p;
        if (zombies_slot_pos(i,&p) && p.y<pos.y+h && p.y+ZOMBIE_HEIGHT>pos.y &&
            v3_dist_xz(pos,p)<r+ZOMBIE_RADIUS-.002f) return false;
    }
    return true;
}

bool player_set_stance(Stance stance)
{
    if (stance==g_player.stance) return true;
    if (!fits_stance(stance))
    {
        g_player.blocked_t=.65f;
        return false;
    }
    g_player.blocked_t=0;
    g_player.eye_from=player_eye();
    g_player.stance_duration=stance==PRONE || g_player.stance==PRONE ? .41f : .235f;
    g_player.stance_time=g_player.stance_duration;
    g_player.stance=stance;
    if (stance!=STANDING) g_player.sprinting=false;
    return true;
}

static void update_stance(void)
{
    Stance now=g_player.stance;
    if (game_pressed(ACT_PRONE))
        player_set_stance(now==PRONE && g_settings.toggle_prone ? STANDING : PRONE);
    else if (game_pressed(ACT_CROUCH))
        player_set_stance(now==CROUCHED && g_settings.toggle_crouch ? STANDING : CROUCHED);
    else if (now==PRONE && !g_settings.toggle_prone && !controls.prone)
        player_set_stance(controls.crouch ? CROUCHED : STANDING);
    else if (now==CROUCHED && !g_settings.toggle_crouch && !controls.crouch)
        player_set_stance(STANDING);
    else if (now==STANDING && !g_settings.toggle_prone && controls.prone)
        player_set_stance(PRONE);
    else if (now==STANDING && !g_settings.toggle_crouch && controls.crouch)
        player_set_stance(CROUCHED);
}

// Camera
static void aim_camera(void)
{
    float yaw=g_player.yaw+g_player.kick.x*DEG2RAD;
    float pitch=clampf(g_player.pitch+g_player.kick.y*DEG2RAD,CAMERA_MIN_PITCH,CAMERA_MAX_PITCH);
    Vector3 dir={-cosf(yaw)*cosf(pitch),sinf(pitch),-sinf(yaw)*cosf(pitch)};
    g_camera.target=Vector3Add(g_camera.position,dir);
}
// ---------------------------------------------------------------------------
static void player_update_camera(float dt)
{
    const WeaponDef *def = weapons_get(g_player.slots[g_player.cur_slot].def);

    float bob = 0.0f, sway = 0.0f;
    float speed_x = fabsf(g_player.vel.x) + fabsf(g_player.vel.z);
    if (g_player.on_ground && speed_x > 0.5f)
    {
        g_player.bob_t += dt * (g_player.stance==PRONE ? 4.0f : g_player.stance==CROUCHED ? 6.0f : speed_x>5 ? 11.0f : 8.0f);
        bob = sinf(g_player.bob_t) * 0.035f * (g_player.ads ? 0.3f : 1.0f);
        sway = cosf(g_player.bob_t * 0.5f) * 0.02f;
    }

    g_camera.position=g_player.pos;
    g_camera.position.y+=player_eye()+bob*(g_player.stance==PRONE ? .23f : g_player.stance==CROUCHED ? .56f : 1);
    aim_camera();

    g_camera.up = (Vector3){ 0, 1, 0 };

    // One transition clock drives zoom, sights and reticle.
    WeaponSlot *weapon=&g_player.slots[g_player.cur_slot];
    bool align=g_player.ads && weapon->reload_t<=0 && weapon->switch_t<=0 &&
               g_player.knife_t<=0 && g_player.drink_t<=0;
    g_player.aim_blend=clampf(g_player.aim_blend+(align ? 6.f : -8.f)*dt,0,1);
    float t=g_player.aim_blend;
    t=t*t*(3-2*t);
    // FOV: sprint/ads zoom
    float target_fov = g_settings.fov;
    if (def && def->ads_zoom>0) target_fov=lerpf(target_fov,def->ads_zoom,t);
    g_camera.fovy=target_fov;
    (void)sway;

}

// ---------------------------------------------------------------------------
// Movement
// ---------------------------------------------------------------------------
static void player_move(float dt)
{
    Vector3 before = g_player.pos;
    float radius=player_radius(), height=player_height();
    // input direction
    float fwd = 0, strafe = 0;
    bool sprint = false;
    if (g.autotest && !g.pathtest)
    {
        fwd = 1;   // scripted headless walk (yaw is overridden by the caller)
    }
    else
    {
        fwd=controls.forward;
        strafe=controls.strafe;
        sprint=g_player.stance==STANDING && controls.sprint && fwd>0 && !g_player.ads;
    }
    g_player.sprinting=sprint;
    float speed = player_move_speed(sprint);
    // on the rails: barely any movement
    if (player_on_rails()) speed = 0.35f;

    // basis vectors (yaw)
    float sy = sinf(g_player.yaw), cy = cosf(g_player.yaw);
    Vector3 wish = { 0, 0, 0 };
    wish.x = (-cy * fwd + sy * strafe);
    wish.z = (-sy * fwd - cy * strafe);
    float len = sqrtf(wish.x * wish.x + wish.z * wish.z);
    if (len > 0.001f) { wish.x /= len; wish.z /= len; }

    float accel = g_player.on_ground ? 40.0f : 8.0f;
    g_player.vel.x = lerpf(g_player.vel.x, wish.x * speed, clampf(accel * dt, 0, 1));
    g_player.vel.z = lerpf(g_player.vel.z, wish.z * speed, clampf(accel * dt, 0, 1));
    // Drop any residual sprint momentum before moving the lower hitbox.
    float horizontal=hypotf(g_player.vel.x,g_player.vel.z);
    if (g_player.stance!=STANDING && horizontal>speed)
    {
        g_player.vel.x*=speed/horizontal;
        g_player.vel.z*=speed/horizontal;
    }

    if (g_player.stance!=PRONE && game_pressed(ACT_JUMP) && g_player.on_ground)
        g_player.vel.y = PLAYER_JUMP_SPEED;
    g_player.vel.y -= PLAYER_GRAVITY * dt;

    map_move_aabb(&g.map, &g_player.pos, &g_player.vel, dt,
                  radius, height, g_player.stance==PRONE ? .15f : PLAYER_STEP_HEIGHT, &g_player.on_ground);

    // barriers always block the player (even with all boards torn).
    // Clamp to whichever side of the wall the player is already on - a
    // naive smallest-axis pushout can slide the player through the opening
    // when approaching diagonally.
    for (int i = 0; i < g.map.barrier_count; i++)
    {
        const Barrier *b = &g.map.barriers[i];
        BoundingBox bb = barrier_bb(b);
        BoundingBox e = {
            (Vector3){ g_player.pos.x - radius, g_player.pos.y, g_player.pos.z - radius },
            (Vector3){ g_player.pos.x + radius, g_player.pos.y + height, g_player.pos.z + radius }
        };
        if (e.min.x < bb.max.x && e.max.x > bb.min.x &&
            e.min.y < bb.max.y && e.max.y > bb.min.y &&
            e.min.z < bb.max.z && e.max.z > bb.min.z)
        {
            if (b->face <= 1)   // wall runs along X -> clamp along Z
            {
                if (g_player.pos.z < b->pos.z)
                    g_player.pos.z = fminf(g_player.pos.z, bb.min.z - radius);
                else
                    g_player.pos.z = fmaxf(g_player.pos.z, bb.max.z + radius);
            }
            else                // wall runs along Z -> clamp along X
            {
                if (g_player.pos.x < b->pos.x)
                    g_player.pos.x = fminf(g_player.pos.x, bb.min.x - radius);
                else
                    g_player.pos.x = fmaxf(g_player.pos.x, bb.max.x + radius);
            }
        }
    }

    zombies_block_player(before);
    if (g_player.on_ground)
    {
        g_player.step_distance += v3_dist_xz(before,g_player.pos);
        if (g_player.step_distance >= (sprint ? 1.77f : 1.42f))
        {
            g_player.step_distance = 0;
            const char *ground = "concrete";
            float floor = -1000;
            for (int i=0; i<g.map.box_count; i++)
            {
                const MapBox *b = &g.map.boxes[i];
                float top = b->pos.y + b->size.y;
                if (top < floor || fabsf(top-g_player.pos.y) > .08f ||
                    fabsf(b->pos.x-g_player.pos.x) > b->size.x*.5f ||
                    fabsf(b->pos.z-g_player.pos.z) > b->size.z*.5f) continue;
                floor = top;
                if (strstr(b->tex,"wood") || strstr(b->tex,"duckboard")) ground = "wood";
                else if (strstr(b->tex,"snow") || (g.map.has_train && top >= 0)) ground = "snow";
                else if (strstr(b->tex,"grass") || strstr(b->tex,"dirt") || strstr(b->tex,"mud")) ground = "grass";
                else ground = "concrete";
            }
            int step = g_player.footstep;
            g_player.footstep = (step+1)%3;
            sfx_play(TextFormat("step_%s_%d",ground,step),sprint?.63f:.44f,.98f+step*.025f);
        }
    }

}

// ---------------------------------------------------------------------------
// Weapons
// ---------------------------------------------------------------------------
int player_give_weapon(int def_idx, bool from_box)
{
    const WeaponDef *def = weapons_get(def_idx);
    if (!def) return -1;

    // first empty slot up to the Hoarder-granted count, else replace held
    int slot = -1;
    for (int i = 0; i < g_player.slot_count; i++)
    {
        if (g_player.slots[i].def < 0) { slot = i; break; }
    }
    if (slot < 0) slot = g_player.cur_slot;

    reload_cancel(&g_player.slots[g_player.cur_slot]);
    g_player.slots[slot].bloom=g_player.slots[slot].settle=0;
    g_player.slots[slot].def = def_idx;
    g_player.slots[slot].ammo = def->mag;
    g_player.slots[slot].reserve = def->reserve;
    g_player.slots[slot].cooldown = 0.3f;
    reload_cancel(&g_player.slots[slot]);
    g_player.slots[slot].switch_t = 0.3f;
    g_player.slots[slot].upgraded = false;
    g_player.slots[slot].variant = HEXVAR_NONE;
    g_player.cur_slot = slot;
    if (from_box) dialogue_pickup(def_idx, true);
    return slot;
}

int player_ammo_refill(int def_idx)
{
    const WeaponDef *def = weapons_get(def_idx);
    if (!def) return 0;
    for (int i = 0; i < g_player.slot_count; i++)
    {
        if (g_player.slots[i].def == def_idx)
        {
            g_player.slots[i].reserve = def->reserve;
            return 1;
        }
    }
    return 0;
}

bool player_try_spend(int amount)
{
    if (g_player.points >= amount)
    {
        g_player.points -= amount;
        return true;
    }
    sfx_play("deny", 0.8f, 1.0f);
    return false;
}

// ---------------------------------------------------------------------------
// Hit-based health + perk-aware weapon/economy helpers
// ---------------------------------------------------------------------------
int player_hits_to_down(void)
{
    if (PK_BULWARK >= 0 && perk_owned_double(PK_BULWARK))
        return g_tun.bulwark_hits[1];
    if (PK_BULWARK >= 0 && perk_owned(PK_BULWARK))
        return g_tun.bulwark_hits[0];
    return g_tun.hits_to_down;
}

int player_max_hp(void)
{
    // HUD ratio helper: hits_to_down mapped to the old 0..100 scale
    return 100;
}

static void sync_health(void)
{
    int limit = player_hits_to_down();
    g_player.hp = 100 - 100 * clampi(g_player.hits_taken, 0, limit) / limit;
}

void player_damage_hit(void)
{
    if (player_is_down() || g_player.collapsed || (g.autotest && g.nav_probe)) return;
    g_player.hits_taken++;
    sync_health();
    g_player.regen_t = 0.0f;          // Mend Tonic countdown restarts on hit
    g_player.regen_active = false;
    g_player.hurt_t = fmaxf(g_player.hurt_t, g_tun.hurt_flash_time);
    sfx_play("player_hurt", 0.9f, 1.0f);
    if (g_player.hits_taken >= player_hits_to_down())
        player_go_down();
}

bool player_is_down(void)
{
    return g_player.hits_taken >= player_hits_to_down();
}

// ---------------------------------------------------------------------------
// On-the-rails capture (Frozen Railroad): jumping down onto the track
// bed freezes you in place - HUD and weapon hidden, only a slow shuffle.
// After RAILS_TIME seconds the express hits and the run ends.
// ---------------------------------------------------------------------------
float player_rails_capture(void)
{
    if (g_player.rails_t <= 0.0f) return 0.0f;
    return clampf(g_player.rails_t / RAILS_TIME, 0.0f, 1.0f);
}

bool player_on_rails(void)
{
    return g_player.rails_t > 0.0f;
}

void player_rails_force_end(void)
{
    // the train hit: not a "down" - the run ends outright
    g_player.hits_taken = player_hits_to_down();
    g_player.hp = 0;
    g_player.dead_t = 0.001f;
    g_player.rails_t = 0.0f;
    sfx_play("player_death", 0.9f, 1.0f);
}

int points_per_hit(void)
{
    if (PK_CRATER >= 0 && perk_owned_double(PK_CRATER))
        return g_tun.pointcrater_hit_single * 2;      // straight x2 on top
    if (PK_CRATER >= 0 && perk_owned(PK_CRATER))
        return g_tun.pointcrater_hit_single;
    return g_tun.pts_per_hit;
}

int points_per_kill(void)
{
    if (PK_CRATER >= 0 && perk_owned_double(PK_CRATER))
        return g_tun.pointcrater_kill_single * 2;
    if (PK_CRATER >= 0 && perk_owned(PK_CRATER))
        return g_tun.pointcrater_kill_single;
    return g_tun.pts_per_kill;
}

static float walk_speed(void)
{
    return PLAYER_WALK_SPEED + STAMS_BONUS_PER_LEVEL * player_perk_level(PK_STAMS);
}

float player_sprint_speed(void)
{
    return walk_speed() * PLAYER_SPRINT_MULT;
}

float player_move_speed(bool sprint)
{
    const WeaponDef *d = weapons_get(g_player.slots[g_player.cur_slot].def);
    float weight = d ? d->move_mult : 1;
    // Even the heaviest item leaves an escape route. Stams still removes
    // the sprint penalty entirely. Walking and aiming keep the full weight.
    if (sprint && !g_player.ads && g_player.stance==STANDING)
    {
        float speed = player_sprint_speed();
        return perk_owned(PK_STAMS) ? speed : fmaxf(MIN_SPRINT_SPEED,speed*weight);
    }
    float pace=g_player.stance==PRONE ? .24f : g_player.stance==CROUCHED ? .56f : 1;
    return walk_speed() * weight * pace * (g_player.ads ? .6f : 1);
}

// Second Wind: when the player would go down, they collapse for a while
// (zombies lose interest and shamble away), then get back up.
void player_go_down(void)
{
    // Second Wind consumes itself on the revive; single clears ALL perks.
    if (PK_WIND >= 0 && perk_owned(PK_WIND) && !g_player.collapsed)
    {
        g_player.collapsed = true;
        g_player.collapse_t = g_tun.secondwind_collapse_time;
        g_player.hits_taken = player_hits_to_down() - 1;
        sync_health();
        sfx_play("perk_buy", 0.8f, 0.7f);
        return;
    }
    g_player.hits_taken = player_hits_to_down();
    sync_health();
    sfx_play("player_death", .88f, 1);
    g_player.dead_t = 0.001f;                    // trigger the death flow
}

void player_secondwind_update(float dt)
{
    if (!g_player.collapsed) return;
    g_player.collapse_t -= dt;
    if (g_player.collapse_t <= 0.0f)
    {
        g_player.collapsed = false;
        g_player.hits_taken = 0;
        sync_health();
        bool keep = perk_owned_double(PK_WIND);
        if (!keep) player_perks_clear();
        else
        {
            // double keeps the others, Second Wind itself is consumed
            if (PK_WIND >= 0) g_player.perk_level[PK_WIND] = 0;
        }
        g_player.hurt_t = 0.4f;
    }
}

int weapon_mag_size(const WeaponSlot *s)
{
    const WeaponDef *d = weapons_get(s->def);
    if (!d) return 0;
    return s->upgraded ? d->mag + d->mag / g_tun.hex_mag_bonus_div : d->mag;
}

float weapon_damage(const WeaponSlot *s)
{
    const WeaponDef *d = weapons_get(s->def);
    if (!d) return 0.0f;
    return s->upgraded ? d->damage * g_tun.hex_damage_mult : d->damage;
}

float weapon_head_damage(const WeaponSlot *s)
{
    const WeaponDef *d = weapons_get(s->def);
    if (!d) return 0.0f;
    float dmg = weapon_damage(s) * d->head_mult;
    if (PK_HAWKEYE >= 0 && perk_owned_double(PK_HAWKEYE))
        dmg *= 1.0f + g_tun.hawkeye_head[1];
    else if (PK_HAWKEYE >= 0 && perk_owned(PK_HAWKEYE))
        dmg *= 1.0f + g_tun.hawkeye_head[0];
    return dmg;
}

float weapon_reload_time(const WeaponSlot *s)
{
    const WeaponDef *d = weapons_get(s->def);
    if (!d) return 1.0f;
    float t = d->reload_time;
    if (s->upgraded) t *= g_tun.hex_reload_mult;
    if (PK_QUICKS >= 0 && perk_owned_double(PK_QUICKS))
        t *= g_tun.quickfizz_reload[1];
    else if (PK_QUICKS >= 0 && perk_owned(PK_QUICKS))
        t *= g_tun.quickfizz_reload[0];
    return t;
}

float weapon_cooldown_time(const WeaponSlot *s)
{
    const WeaponDef *d = weapons_get(s->def);
    if (!d) return 0.5f;
    float t = 60.0f / (float)d->rpm;
    if (s->upgraded) t /= g_tun.hex_rpm_mult;
    if (PK_TWIN >= 0 && perk_owned_double(PK_TWIN))
        t /= g_tun.twintrigger_rpm[1];
    else if (PK_TWIN >= 0 && perk_owned(PK_TWIN))
        t /= g_tun.twintrigger_rpm[0];
    return t;
}

float weapon_spread(const WeaponSlot *s)
{
    const WeaponDef *d = weapons_get(s->def);
    if (!d) return 0.01f;
    float sp = (d->spread+s->bloom*DEG2RAD) * (g_player.ads ? d->ads_spread_mult : 1.0f);
    sp*=g_player.stance==PRONE ? .52f : g_player.stance==CROUCHED ? .76f : 1;
    if (PK_HAWKEYE >= 0 && perk_owned_double(PK_HAWKEYE))
        sp *= g_tun.hawkeye_spread[1];
    else if (PK_HAWKEYE >= 0 && perk_owned(PK_HAWKEYE))
        sp *= g_tun.hawkeye_spread[0];
    return sp;
}

const char *weapon_display_name(const WeaponSlot *s, char *buf, int buflen)
{
    const WeaponDef *d = weapons_get(s->def);
    if (!d) return "";
    if (s->upgraded && s->variant >= 0)
        snprintf(buf, buflen, "%s [%s]", d->name, hexforge_variant_name(s->variant));
    else if (s->upgraded)
        snprintf(buf, buflen, "%s [Hexforged]", d->name);
    else
        snprintf(buf, buflen, "%s", d->name);
    return buf;
}

void player_switch_slot(int slot)
{
    if (slot == g_player.cur_slot) return;
    if (slot < 0 || slot >= g_player.slot_count) return;
    if (g_player.slots[slot].def < 0) return;
    reload_cancel(&g_player.slots[g_player.cur_slot]);
    g_player.cur_slot = slot;
    g_player.slots[slot].switch_t = 0.35f;
    reload_cancel(&g_player.slots[slot]);
    sfx_play("weapon_switch", 0.5f, 1.0f);
}

// get world-space muzzle position
static Vector3 muzzle_world_pos(bool left)
{
    Vector3 f = g_camera.target;
    f.x -= g_camera.position.x; f.y -= g_camera.position.y; f.z -= g_camera.position.z;
    f = Vector3Normalize(f);
    Vector3 r = Vector3Normalize(Vector3CrossProduct(f, (Vector3){ 0, 1, 0 }));
    Vector3 u = Vector3CrossProduct(r, f);
    Vector3 p = g_camera.position;
    p = Vector3Add(p, Vector3Scale(f, 0.85f));
    p = Vector3Add(p, Vector3Scale(r, left ? -0.16f : 0.16f));
    p = Vector3Add(p, Vector3Scale(u, -0.12f));
    return p;
}

// Apply the impulse once per round, after all pellets have left the muzzle.
// Angular displacement is independent of mouse look, so players can counter it.
static void kick_weapon(WeaponSlot *s,const WeaponDef *def)
{
    Handling k=def->kick;
    float factor=g_player.stance==PRONE ? .42f : g_player.stance==CROUCHED ? .70f : 1;
    if (g_player.ads) factor*=.8f;
    g_player.kick.x=clampf(g_player.kick.x+frand_range(-k.side,k.side)*factor,-5,5);
    float headroom=fmaxf(0,(CAMERA_MAX_PITCH-g_player.pitch)*RAD2DEG);
    g_player.kick.y=fminf(fminf(13,headroom),g_player.kick.y+k.up*factor);
    s->bloom=fminf(k.limit,s->bloom+k.growth);
    // Keep an automatic burst together and let a single tap settle promptly.
    s->settle=clampf(s->cooldown,.105f,.16f);
    g_player.kick_delay=s->settle;
    g_player.kick_recovery=k.recovery;
    aim_camera();
}

static void recover_aim(float dt)
{
    g_player.kick_delay=fmaxf(0,g_player.kick_delay-dt);
    if (!g_player.kick_delay)
        g_player.kick=Vector2MoveTowards(g_player.kick,Vector2Zero(),dt*g_player.kick_recovery);
    for (int i=0;i<g_player.slot_count;i++)
    {
        WeaponSlot *s=&g_player.slots[i];
        const WeaponDef *d=weapons_get(s->def);
        s->settle=fmaxf(0,s->settle-dt);
        if (d && !s->settle) s->bloom=fmaxf(0,s->bloom-dt*d->kick.recovery);
    }
}

void player_fire_current(void)
{
    WeaponSlot *s = &g_player.slots[g_player.cur_slot];
    const WeaponDef *def = weapons_get(s->def);
    if (!def || s->cooldown > 0 || s->reload_t > 0 || s->switch_t > 0) return;
    if (s->ammo <= 0)
    {
        sfx_play("dry_fire", 0.6f, 1.0f);
        s->cooldown = 0.25f;
        return;
    }

    s->ammo--;
    s->cooldown = weapon_cooldown_time(s);
    g_player.recoil += def->recoil * 0.02f;
    g_player.hits += 0; // hit points awarded per landed bullet below

    // sound & flash
    sfx_play(def->sound, 0.9f, frand_range(0.96f, 1.04f));
    Vector3 muzzle = muzzle_world_pos(def->dual && s->ammo % 2 == 0);
    particles_spawn_muzzle(muzzle);

    // direction with spread
    Vector3 dir = Vector3Normalize(Vector3Subtract(g_camera.target, g_camera.position));
    float spread = tanf(weapon_spread(s));

    // Greedy Devil (Hexforge): every shot earns points, hit or not
    if (s->upgraded && s->variant == HEXVAR_GREED)
        g_player.points += g_tun.greedy_pts_per_shot;

    for (int p = 0; p < def->pellets; p++)
    {
        Vector3 d = dir;
        if (spread > 0)
        {
            Vector3 r = Vector3Normalize(Vector3CrossProduct(d, (Vector3){ 0, 1, 0 }));
            Vector3 u = Vector3CrossProduct(r, d);
            float a=frand_range(0,2*PI), radius=spread*sqrtf(frand_range(0,1));
            d = Vector3Add(d, Vector3Scale(r, radius*cosf(a)));
            d = Vector3Add(d, Vector3Scale(u, radius*sinf(a)));
            d = Vector3Normalize(d);
        }
        Ray ray = { g_camera.position, d };

        int solid;
        RayCollision rc = map_raycast_solid(&g.map,ray,def->range,&solid);
        float wall_dist = rc.hit ? rc.distance : def->range;
        ZombieHit hits[8];
        int nh = zombies_raycast(ray,wall_dist,hits,8);

        int remaining = def->penetrate;
        float dmg = weapon_damage(s);
        Vector3 end = Vector3Add(ray.position, Vector3Scale(d, wall_dist));
        bool any_hit = false;

        for (int h = 0; h < nh && remaining > 0; h++)
        {
            int killed = 0;
            float final = hits[h].head ? weapon_head_damage(s) : dmg;
            zombies_shot(hits[h],final,ray,def->cls==WCLASS_SHOTGUN,&killed);
            // A lethal impact still delivers the surrounding frost pulse.
            if (def->freeze)
                zombies_apply_freeze(hits[h].index);
            remaining--;
            dmg *= 0.7f;    // falloff through each body
            any_hit = true;
            g_player.hits++;
            if (hits[h].head) g_player.headshots++;
            if (killed || !remaining)
            {
                remaining=0;
                end=Vector3Add(ray.position,Vector3Scale(d,hits[h].dist));
                break;
            }
        }

        // Dead Wire (Hexforge): the hit damage spreads through a packed
        // cluster - find the most damaged zombie near the impact and share
        // that damage with the whole group inside the radius
        if (any_hit && s->upgraded && s->variant == HEXVAR_WIRE)
            zombies_apply_deadwire(Vector3Add(ray.position,
                                Vector3Scale(d, hits[0].dist < wall_dist
                                    ? hits[0].dist : wall_dist)),
                        weapon_damage(s));

        // Fire Breather (Hexforge): auto weapons spray a flame cone with
        // burning damage on top of the bullets
        if (s->upgraded && s->variant == HEXVAR_FIRE && def->is_auto)
            zombies_apply_firecone(g_camera.position, dir);

        if (any_hit)
        {
            g_player.points += points_per_hit();
            sfx_play("hitmarker", 0.35f, 1.0f);
        }
        if (rc.hit && remaining>0)
        {
            bullet_mark(rc,solid);
            particles_spawn_sparks(rc.point, 4);
        }
        particles_spawn_tracer(muzzle, end);
    }
    kick_weapon(s,def);
}

void player_knife(void)
{
    if (g_player.knife_t > 0) return;
    reload_cancel(&g_player.slots[g_player.cur_slot]);
    g_player.knife_t = KNIFE_CD;
    sfx_play("knife", 0.8f, frand_range(0.9f, 1.1f));

    Vector3 dir = Vector3Normalize(Vector3Subtract(g_camera.target, g_camera.position));
    Ray ray = { g_camera.position, dir };
    ZombieHit hits[2];
    int nh = zombies_raycast(ray, KNIFE_RANGE, hits, 2);
    if (nh > 0)
    {
        int killed = 0;
        Vector3 kpos = { 0 };
        // scales a little with the round so it stays a one-hit kill early on
        float dmg = 130.0f + g.round * 20.0f;
        zombies_damage(hits[0].index, dmg,
                       Vector3Add(ray.position, Vector3Scale(dir, hits[0].dist)),
                       false, &killed, &kpos);
        g_player.points += points_per_hit();
        sfx_play("knife_hit", 0.8f, frand_range(0.9f, 1.1f));
    }
}

// ---------------------------------------------------------------------------
// Damage / death
// ---------------------------------------------------------------------------
// zombies call player_damage_hit() (hit-based model); explosions only
// shake the screen. Kept as a shim for any leftover callers: flash only.
void player_damage(int amount)
{
    (void)amount;
    if (player_is_down()) return;
    g_player.hurt_t = fmaxf(g_player.hurt_t, 0.25f);
}

// ---------------------------------------------------------------------------
// Interaction: wall buys, mystery box, barrier repair
// ---------------------------------------------------------------------------
static int nearest_wallbuy(float max_dist)
{
    int best = -1;
    float bd = max_dist;
    for (int i = 0; i < g.map.wallbuy_count; i++)
    {
        float d = Vector3Distance(g.map.wallbuys[i].pos, g_player.pos);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

static int nearest_mbox(float max_dist)
{
    int best = -1;
    float bd = max_dist;
    for (int i = 0; i < g.map.mbox_count; i++)
    {
        if (!g_mbox[i].active && !firesale_active() && g_mbox[i].offer_t<=0) continue;
        float d = Vector3Distance(g.map.mboxes[i].pos, g_player.pos);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

static int nearest_barrier(float max_dist)
{
    int best = -1;
    float bd = max_dist;
    for (int i = 0; i < g.map.barrier_count; i++)
    {
        if (g.map.barriers[i].boards >= BARRIER_MAX_BOARDS) continue;
        float d = Vector3Distance(g.map.barriers[i].pos, g_player.pos);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

static int nearest_door(float max_dist)
{
    int best = -1;
    float bd = max_dist;
    for (int i = 0; i < g.map.door_count; i++)
    {
        if (g.map.doors[i].open) continue;
        float d = Vector3Distance(g.map.doors[i].pos, g_player.pos);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

static int nearest_perk(float max_dist)
{
    int best = -1;
    float bd = max_dist;
    for (int i = 0; i < g.map.perk_count; i++)
    {
        // fully doubled perks are done; single owners can still upgrade
        if (perk_owned_double(g.map.perks[i].type)) continue;
        float d = Vector3Distance(g.map.perks[i].pos, g_player.pos);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

static float pap_dist(void)
{
    if (!g.map.has_pap) return 1e9f;
    return Vector3Distance(g.map.pap_pos, g_player.pos);
}

// perk price right now: single for new owners, upgrade (x2) for owners
static int perk_price_now(const PerkMachine *m)
{
    const PerkDef *p = perks_get(m->type);
    if (!p) return 0;
    return perk_owned(m->type) ? perk_upgrade_cost(p) : p->price;
}

const char *player_interact_prompt(void)
{
    static char prompt[128];

    if (g_player.riding || g_player.drink_t>0) return "";
    // 1) mystery box on offer (taking it wins over everything)
    int mb = nearest_mbox(2.6f);
    if (mb >= 0)
    {
        MysteryBoxState *st = &g_mbox[mb];
        if (st->offer_t > 0)
        {
            const WeaponDef *def = weapons_get(st->offer_weapon);
            snprintf(prompt, sizeof(prompt), "[%s] Take %s", binding_label(ACT_USE), def ? def->name : "?");
            return prompt;
        }
    }

    // 1b) boarding train at the station (highest priority after box offers)
    if (ride_train_at_station())
    {
        Vector3 bp = ride_board_pos();
        if (Vector3Distance(bp,g_player.pos)<=2.65f && fabsf(bp.y-g_player.pos.y)<=1.1f)
        {
            snprintf(prompt, sizeof(prompt), "[%s] Board for %s", binding_label(ACT_USE), ride_destination());
            return prompt;
        }
    }

    // 2) buyable door
    int dr = nearest_door(2.8f);
    if (dr >= 0)
    {
        snprintf(prompt, sizeof(prompt), "[%s] Open Door  [%d]", binding_label(ACT_USE), g.map.doors[dr].cost);
        return prompt;
    }

    // 3) perk machine (buy vs upgrade)
    int pk = nearest_perk(2.8f);
    if (pk >= 0)
    {
        const PerkDef *pd = perks_get(g.map.perks[pk].type);
        if (pd)
        {
            snprintf(prompt, sizeof(prompt), "[%s] %s %s  [%d]", binding_label(ACT_USE),
                     perk_owned(g.map.perks[pk].type) ? "Upgrade" : "Buy",
                     pd->name, perk_price_now(&g.map.perks[pk]));
            return prompt;
        }
    }

    // 4) Hexforge (upgrades the held weapon and rolls a variant;
    //    repacking rerolls the variant, it does not stack power)
    if (pap_dist() < 2.8f)
    {
        WeaponSlot *s = &g_player.slots[g_player.cur_slot];
        if (s->def >= 0)
        {
            char nbuf[80];
            const WeaponDef *d = weapons_get(s->def);
            const char *verb = !s->upgraded ? "Hexforge" : "Reforge";
            snprintf(prompt, sizeof(prompt), "[%s] %s %s  [%d]", binding_label(ACT_USE),
                     verb, d ? d->name : "?", g_tun.hexforge_cost);
            (void)nbuf;
            return prompt;
        }
    }

    // 5) wall buy (weapons + grenade refills)
    int wb = nearest_wallbuy(2.4f);
    if (wb >= 0)
    {
        WallBuy *w = &g.map.wallbuys[wb];
        if (w->weapon == WALLBUY_GRENADES)
        {
            snprintf(prompt, sizeof(prompt), "[%s] Buy Grenades x%d  [%d]", binding_label(ACT_USE),
                     GRENADE_MAX, w->price > 0 ? w->price : GRENADE_COST);
            return prompt;
        }
        const WeaponDef *def = weapons_get(w->weapon);
        int price = (w->price > 0) ? w->price : def->price;
        bool owned = (g_player.slots[0].def == w->weapon || g_player.slots[1].def == w->weapon);
        if (owned)
            snprintf(prompt, sizeof(prompt), "[%s] Ammo %s  [%d]", binding_label(ACT_USE), def->name, price / 2);
        else
            snprintf(prompt, sizeof(prompt), "[%s] Buy %s  [%d]", binding_label(ACT_USE), def->name, price);
        return prompt;
    }

    // 6) mystery box roll
    if (mb >= 0 && g_mbox[mb].roll_t <= 0 && g_mbox[mb].lid_angle<=0)
    {
        snprintf(prompt, sizeof(prompt), "[%s] Open Mystery Box  [%d]", binding_label(ACT_USE), box_cost_now());
        return prompt;
    }

    // 7) barrier repair
    int br = nearest_barrier(2.6f);
    if (br >= 0)
        return TextFormat("[%s] Rebuild barrier",binding_label(ACT_USE));

    return "";
}

void player_try_interact(void)
{
    if (g_player.riding || g_player.drink_t>0) return;
    // 1) mystery box offer
    int mb = nearest_mbox(2.6f);
    if (mb >= 0 && g_mbox[mb].offer_t > 0)
    {
        player_give_weapon(g_mbox[mb].offer_weapon, true);
        g_mbox[mb].offer_t = 0;
        sfx_play("buy", 0.8f, 1.0f);
        return;
    }

    // 1b) board the waiting train
    if (ride_train_at_station() && player_try_board())
        return;

    // 2) door
    int dr = nearest_door(2.8f);
    if (dr >= 0)
    {
        Door *d = &g.map.doors[dr];
        if (player_try_spend(d->cost))
        {
            d->open = true;
            sfx_play("door_open", 0.9f, 1.0f);
            particles_spawn_debris(d->pos, 10);
        }
        return;
    }

    // 3) perk machine (buy or upgrade; price shown in the prompt)
    int pk = nearest_perk(2.8f);
    if (pk >= 0)
    {
        PerkMachine *p = &g.map.perks[pk];
        if (player_try_spend(perk_price_now(p)))
        {
            reload_cancel(&g_player.slots[g_player.cur_slot]);
            player_perk_grant(p->type);
            g_player.drink_t=DRINK_TIME;
            g_player.drink_type=p->type;
            g_player.drink_machine=pk;
            g_player.ads=false;
            g_player.knife_t=0;
            // Hoarder's Hooch raises the slot count right away
            if (p->type == PK_HOARDER)
            {
                int lvl = player_perk_level(PK_HOARDER);
                g_player.slot_count = (lvl >= 2) ? g_tun.hoarder_slots[1]
                                                 : g_tun.hoarder_slots[0];
            }
            sfx_play("perk_buy", 0.9f, 1.0f);
        }
        return;
    }

    // 4) Hexforge: first pack upgrades all-round and rolls a variant;
    //    repack rerolls the variant only
    if (pap_dist() < 2.8f)
    {
        WeaponSlot *s = &g_player.slots[g_player.cur_slot];
        const WeaponDef *d = weapons_get(s->def);
        if (s->def >= 0 && d && player_try_spend(g_tun.hexforge_cost))
        {
            if (!s->upgraded)
            {
                s->upgraded = true;
                int old_reserve = s->reserve;
                (void)old_reserve;
                s->reserve = (int)(d->reserve * g_tun.hex_reserve_mult);
                s->ammo = weapon_mag_size(s);       // free full mag on upgrade
            }
            // roll a variant: Fire Breather only for fully automatic weapons
            s->variant = hexforge_roll_variant(d->is_auto);
            sfx_play("pap_buy", 0.9f, 1.0f);
        }
        return;
    }

    // 5) wall buy
    int wb = nearest_wallbuy(2.4f);
    if (wb >= 0)
    {
        WallBuy *w = &g.map.wallbuys[wb];
        if (w->weapon == WALLBUY_GRENADES)
        {
            if (g_player.grenades < GRENADE_MAX &&
                player_try_spend(w->price > 0 ? w->price : GRENADE_COST))
            {
                g_player.grenades = GRENADE_MAX;
                sfx_play("buy", 0.8f, 1.0f);
            }
            return;
        }
        const WeaponDef *def = weapons_get(w->weapon);
        int price = (w->price > 0) ? w->price : def->price;
        bool owned = (g_player.slots[0].def == w->weapon || g_player.slots[1].def == w->weapon);
        if (owned)
        {
            if (player_try_spend(price / 2))
            {
                player_ammo_refill(w->weapon);
                sfx_play("buy", 0.8f, 1.0f);
            }
        }
        else if (player_try_spend(price))
        {
            if (player_give_weapon(w->weapon, false) >= 0) dialogue_pickup(w->weapon, false);
            sfx_play("buy", 0.8f, 1.0f);
        }
        return;
    }

    // 6) mystery box roll
    if (mb >= 0 && g_mbox[mb].roll_t <= 0 && g_mbox[mb].lid_angle<=0 &&
        player_try_spend(box_cost_now()))
    {
        box_start_roll(mb);
        sfx_play("box_jingle", 0.9f, 1.0f);
        return;
    }

    // 7) barrier repair
    int br = nearest_barrier(2.6f);
    if (br >= 0)
    {
        Barrier *b = &g.map.barriers[br];
        if (b->boards < BARRIER_MAX_BOARDS && b->repair_cd <= 0)
        {
            b->boards++;
            b->repair_cd = BARRIER_REPAIR_CD;
            g_player.points += BARRIER_REPAIR_PTS;
            sfx_play("board_repair", 0.8f, frand_range(0.9f, 1.1f));
        }
    }
}

// ---------------------------------------------------------------------------
// Grenades
// ---------------------------------------------------------------------------
static Grenade s_grenades[MAX_GRENADES];

void player_reset_grenades(void)
{
    memset(s_grenades, 0, sizeof(s_grenades));
}

void player_throw_grenade(void)
{
    if (g_player.grenades <= 0 || g_player.grenade_cd > 0 || player_is_down()) return;
    Grenade *g = NULL;
    for (int i = 0; i < MAX_GRENADES; i++)
        if (!s_grenades[i].active) { g = &s_grenades[i]; break; }
    if (!g) return;

    g_player.grenades--;
    g_player.grenade_cd = GRENADE_THROW_CD;

    Vector3 f = Vector3Normalize(Vector3Subtract(g_camera.target, g_camera.position));
    g->active = true;
    g->on_ground = false;
    g->fuse = GRENADE_FUSE;
    g->pos = Vector3Add(g_camera.position, Vector3Scale(f, 0.4f));
    g->vel = Vector3Add(Vector3Scale(f, 13.0f), (Vector3){ g_player.vel.x * 0.5f, 3.5f, g_player.vel.z * 0.5f });
    sfx_play("grenade_throw", 0.7f, 1.0f);
}

void player_update_grenades(float dt)
{
    for (int i = 0; i < MAX_GRENADES; i++)
    {
        Grenade *gr = &s_grenades[i];
        if (!gr->active) continue;

        gr->fuse -= dt;
        if (gr->fuse <= 0)
        {
            gr->active = false;
            game_explode_at(gr->pos);
            continue;
        }

        // integrate with map collision; bounce on landing / wall hits
        Vector3 pre = gr->pos;
        bool on_ground = false;
        gr->vel.y -= 20.0f * dt;
        map_move_aabb(&g.map, &gr->pos, &gr->vel, dt, 0.09f, 0.18f, 0.08f, &on_ground);

        if (on_ground && !gr->on_ground && gr->vel.y < -1.5f)
        {
            gr->vel.y = -gr->vel.y * 0.45f;
            gr->vel.x *= 0.65f;
            gr->vel.z *= 0.65f;
            sfx_play("grenade_bounce", 0.5f, frand_range(0.9f, 1.1f));
        }
        else if (on_ground)
        {
            gr->vel.x *= 1.0f - clampf(6.0f * dt, 0, 1);
            gr->vel.z *= 1.0f - clampf(6.0f * dt, 0, 1);
        }
        // stopped by a wall -> reflect roughly
        float moved = Vector3Distance(pre, gr->pos);
        if (moved < Vector3Length(gr->vel) * dt * 0.35f && !on_ground)
        {
            gr->vel.x = -gr->vel.x * 0.45f;
            gr->vel.z = -gr->vel.z * 0.45f;
            sfx_play("grenade_bounce", 0.4f, frand_range(0.9f, 1.1f));
        }
        gr->on_ground = on_ground;
    }
}

void player_draw_grenades(void)
{
    for (int i = 0; i < MAX_GRENADES; i++)
    {
        if (!s_grenades[i].active) continue;
        // blink faster the closer to detonation
        float blink = (sinf(g.time * (12.0f + 40.0f * (1.0f - s_grenades[i].fuse / GRENADE_FUSE))) > 0) ? 1.0f : 0.4f;
        DrawCube(s_grenades[i].pos, 0.14f, 0.16f, 0.14f,
                 (Color){ (unsigned char)(50 * blink), (unsigned char)(80 * blink), 50, 255 });
    }
}

// ---------------------------------------------------------------------------
// Per-frame update
// ---------------------------------------------------------------------------
void player_update(float dt, bool input_enabled)
{
    // hurt flash decays even when dead (otherwise the red overlay sticks)
    g_player.hurt_t = fmaxf(0, g_player.hurt_t - dt * 0.55f);

    if (player_is_down()) { player_update_camera(dt); return; }
    if (g_player.collapsed)
    {
        player_secondwind_update(dt);
        player_update_camera(dt);
        if (g_player.collapsed)
        {
            float sink = fminf((player_eye()-.15f)/.84f, fminf(1, g_player.collapse_t * 2));
            g_camera.position.y -= .84f*sink;
            g_camera.target.y -= .84f*sink;
            return;
        }
    }

    recover_aim(dt);
    g_player.blocked_t=fmaxf(0,g_player.blocked_t-dt);
    if (input_enabled && !g.autotest)
    {
        update_stance();
        if (!g_settings.toggle_aim) g_player.aim_latched=false;
        else if (game_pressed(ACT_AIM) && !g_player.drink_t) g_player.aim_latched=!g_player.aim_latched;
        g_player.ads=(g_settings.toggle_aim ? g_player.aim_latched : controls.aim) && !g_player.drink_t;
    }
    animate_stance(dt);
    // ---- look ----
    // Convention: forward = (-cos(yaw)cos(pitch), sin(pitch), -sin(yaw)cos(pitch)),
    // so INCREASING yaw turns the view to the right -> mouse right adds to yaw.
    // Mouse up (md.y < 0) increases pitch -> looks up (standard, non-inverted).
    if (input_enabled && !g.autotest)
    {
        Vector2 md = controls.look;
        float sens = 0.0022f * (g_player.ads ? g_settings.aim_sensitivity : g_settings.sensitivity);
        g_player.yaw   += md.x * sens;
        g_player.pitch -= md.y * sens * (g_settings.invert_y ? -1.0f : 1.0f);
        g_player.pitch = clampf(g_player.pitch, CAMERA_MIN_PITCH, CAMERA_MAX_PITCH);
    }
    else if (g.autotest)
    {
        // scripted headless input: slow pan, gentle pitch sway
        g_player.yaw = 1.5708f + sinf(g.time * 0.6f) * 1.6f;
        g_player.pitch = sinf(g.time * 0.27f) * 0.18f;
    }
    g_player.recoil = lerpf(g_player.recoil, 0, clampf(dt * 6.0f, 0, 1));

    // ---- move ----
    if (g_player.riding) g_player.vel = (Vector3){0};
    else if (g.autotest && !g.pathtest)
    {
        // walk forward slowly so the camera tours the map
        float save_yaw = g_player.yaw;
        g_player.yaw = 1.5708f + sinf(g.time * 0.25f) * 2.2f;
        player_move(dt);
        g_player.yaw = save_yaw;
    }
    else player_move(dt);

    // ---- timers ----
    if (g_player.drink_t>0)
    {
        float prev=DRINK_TIME-g_player.drink_t;
        g_player.drink_t=fmaxf(0,g_player.drink_t-dt);
        if (prev<.59f && prev+dt>=.59f) sfx_play("can_snap",.68f,1);
        if (prev<1.01f && prev+dt>=1.01f) sfx_play("soda_sip",.51f,1);
    }
    g_player.knife_t    = fmaxf(0, g_player.knife_t - dt);
    g_player.interact_cd= fmaxf(0, g_player.interact_cd - dt);
    g_player.grenade_cd = fmaxf(0, g_player.grenade_cd - dt);
    g_player.regen_t   += dt;
    for (int b = 0; b < g.map.barrier_count; b++)
        g.map.barriers[b].repair_cd = fmaxf(0, g.map.barriers[b].repair_cd - dt);

    // room tracking (drives room-based zombie spawning)
    int room = map_room_of(&g.map, g_player.pos);
    if (room >= 0) g.map.rooms[room].visited = true;

    // Mend Tonic: FULL regen (all hits back) after the delay; double halves
    // it. No Mend Tonic = NO regen at all. A hit restarts the countdown.
    if (PK_MEND >= 0 && perk_owned(PK_MEND) && g_player.hits_taken > 0)
    {
        float delay = perk_owned_double(PK_MEND) ? g_tun.mend_delay[1]
                                                 : g_tun.mend_delay[0];
        float t = clampf((g_player.regen_t-delay) / fmaxf(.01f, g_tun.mend_regen_time),0,1);
        g_player.regen_active = t > 0;
        sync_health();
        g_player.hp += (int)((100-g_player.hp)*t);
        if (t >= 1)
        {
            g_player.hits_taken = 0;
            g_player.regen_active = false;
            g_player.hurt_t = 0;
        }
    }
    else sync_health();

    // on-the-rails capture: standing inside a track lane starts the timer
    // (leaving the lane cancels it - but you can barely move)
    if (!player_is_down())
    {
        bool on_lane = false;
        for (int i = 0; i < g.map.track_count && !on_lane; i++)
        {
            float x0 = g.map.tracks[i][0], z0 = g.map.tracks[i][1];
            float x1 = g.map.tracks[i][2], z1 = g.map.tracks[i][3];
            // A platform and the upper yard share the track's XZ coordinates.
            on_lane = (!g_player.riding && g_player.pos.y <= g.map.track_ceiling[i] &&
                       g_player.pos.x >= fminf(x0, x1) && g_player.pos.x <= fmaxf(x0, x1) &&
                       g_player.pos.z >= fminf(z0, z1) && g_player.pos.z <= fmaxf(z0, z1));
        }
        if (on_lane)
        {
            float was = g_player.rails_t;
            g_player.rails_t += dt;
            if (was <= 0.0f)
                sfx_play_at("zombie_rise", g_player.pos, 1.0f);   // rumble underfoot
        }
        else if (g_player.rails_t > 0.0f)
            g_player.rails_t = 0.0f;
    }

    if (g_player.points > g_player.max_points) g_player.max_points = g_player.points;

    // Resolve a swap before advancing the old slot over a commit boundary.
    if (input_enabled && !g.autotest && !g_player.drink_t)
    {
        for (int i=0;i<g_player.slot_count;i++)
            if (game_pressed(ACT_SLOT1+i)) player_switch_slot(i);
        if (game_pressed(ACT_CYCLE))
            for (int i=1;i<g_player.slot_count;i++)
            {
                int next=(g_player.cur_slot+i)%g_player.slot_count;
                if (g_player.slots[next].def>=0) { player_switch_slot(next); break; }
            }
    }
    for (int i = 0; i < g_player.slot_count; i++)
    {
        WeaponSlot *s = &g_player.slots[i];
        const WeaponDef *def = weapons_get(s->def);
        if (!def) continue;
        s->cooldown = fmaxf(0, s->cooldown - dt);
        s->switch_t = fmaxf(0, s->switch_t - dt);
        reload_update(s,dt);
    }

    // Shoot from the current tick's eye position and recovered sight line.
    player_update_camera(dt);
    if (!input_enabled || g_player.drink_t>0) return;

    // ---- actions ----
    if (g.autotest && !g.pathtest)
    {
        // fire periodically; aim at the nearest zombie so the combat path
        // (hitscan -> damage -> points -> kills) is exercised on every map
        static float at_fire_t = 0;
        at_fire_t += dt;
        if (at_fire_t >= 0.3f)
        {
            at_fire_t = 0;
            g_player.ads = false;
            Vector3 zt;
            if (zombies_nearest(g_camera.position, &zt))
            {
                Vector3 d = Vector3Subtract(zt, g_camera.position);
                g_player.yaw = atan2f(-d.z, -d.x);
                g_player.pitch = asinf(clampf(d.y / fmaxf(Vector3Length(d), 0.01f), -1.0f, 1.0f));
                player_update_camera(dt);   // aim BEFORE firing this frame
            }
            player_fire_current();
            if (g_player.slots[g_player.cur_slot].ammo == 0)
                player_reload_current();
        }
        return;
    }

    const WeaponDef *def = weapons_get(g_player.slots[g_player.cur_slot].def);
    if (def)
    {
        if (def->is_auto && (controls.fire || controls.clicked)) player_fire_current();
        else
        {
            if (controls.clicked) fire_pressed_edge = true;
            if (fire_pressed_edge)
            {
                player_fire_current();
                fire_pressed_edge = false;
            }
        }
    }

    if (game_pressed(ACT_RELOAD)) player_reload_current();
    if (game_pressed(ACT_KNIFE) || game_pressed(ACT_KNIFE_ALT)) player_knife();
    if (game_pressed(ACT_USE) || game_pressed(ACT_USE_ALT)) player_try_interact();
    if (game_pressed(ACT_GRENADE)) player_throw_grenade();
}

// ---------------------------------------------------------------------------
// Viewmodel (procedural, box-built; silhouette varies by weapon class)
// Drawn in CAMERA space (rotates with the view) via a shared unit cube mesh,
// so the weapon stays locked to the screen like a proper FPS viewmodel.
// ---------------------------------------------------------------------------
static Mesh s_vm_cube = { 0 };
static bool s_vm_ready = false;
static Material s_vm_mat = { 0 };

static void vm_ensure(void)
{
    if (s_vm_ready) return;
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
    s_vm_cube = m;

    s_vm_mat = LoadMaterialDefault();   // diffuse = white texture -> tint shows as solid colour
    s_vm_ready = true;
}

// draw a box in camera space: `at` is right/down/forward from the eye,
// `size` its extents; the box orientation follows the camera basis
static void vm_box(Vector3 at, Vector3 size, Color tint)
{
    vm_ensure();

    Vector3 f = Vector3Normalize(Vector3Subtract(g_camera.target, g_camera.position));
    Vector3 r = Vector3Normalize(Vector3CrossProduct(f, (Vector3){ 0, 1, 0 }));
    Vector3 u = Vector3CrossProduct(r, f);

    // world-space center of the box: eye + right/down/forward offsets
    Vector3 c = Vector3Add(g_camera.position, (Vector3){
        r.x * at.x + u.x * at.y + f.x * at.z,
        r.y * at.x + u.y * at.y + f.y * at.z,
        r.z * at.x + u.z * at.y + f.z * at.z });

    // right-handed basis [r, u, -f]: det = +1. A [r, u, f] basis mirrors the
    // geometry (det -1), and with raylib's global backface culling on,
    // a mirrored box is culled away entirely - this is what made the
    // viewmodel invisible for so long.
    Matrix b;
    b.m0 = r.x;  b.m4 = u.x;  b.m8  = -f.x;  b.m12 = 0;
    b.m1 = r.y;  b.m5 = u.y;  b.m9  = -f.y;  b.m13 = 0;
    b.m2 = r.z;  b.m6 = u.z;  b.m10 = -f.z;  b.m14 = 0;
    b.m3 = 0;    b.m7 = 0;    b.m11 = 0;     b.m15 = 1;

    // NOTE: raymath's MatrixMultiply(A, B) applies A FIRST, then B (same
    // nesting as the zombie part drawing). So this reads: scale the unit
    // cube, rotate it into the camera frame, then move it to its world
    // position. Translating first (the old code) rotates the eye position
    // itself and throws the box into nonsense space.
    Matrix mat = MatrixMultiply(MatrixMultiply(MatrixScale(size.x, size.y, size.z), b),
                                MatrixTranslate(c.x, c.y, c.z));

    s_vm_mat.maps[MATERIAL_MAP_DIFFUSE].color = tint;
    DrawMesh(s_vm_cube, s_vm_mat, mat);
}

void player_draw_viewmodel(float dt)
{
    (void)dt;
    const WeaponDef *def = weapons_get(g_player.slots[g_player.cur_slot].def);
    if (!def) return;

    WeaponSlot *s = &g_player.slots[g_player.cur_slot];

    // hip vs ads position
    float ads_t = g_player.ads ? 1.0f : 0.0f;
    float right = lerpf(0.28f, 0.10f, ads_t);
    float down  = lerpf(-0.26f, -0.16f, ads_t);
    float fwd   = lerpf(0.55f, 0.62f, ads_t);

    // walk bob & recoil pushback
    float bobx = sinf(g_player.bob_t) * 0.012f;
    float boby = fabsf(cosf(g_player.bob_t)) * 0.010f;
    fwd -= g_player.recoil * 0.6f;
    down += boby;
    right += bobx;

    if (s->reload_t>0)
    {
        ReloadPose pose=reload_pose(s);
        right+=pose.shift.x;
        down+=pose.shift.y;
        fwd-=pose.shift.z;
    }
    if (s->switch_t > 0) down -= 0.20f * (s->switch_t / 0.35f);

    Color tint = def->tint;
    Color dark = (Color){ tint.r / 2, tint.g / 2, tint.b / 2, 255 };
    Color wood = (Color){ 110, 72, 44, 255 };

    // gun body
    vm_box((Vector3){ right, down, fwd }, (Vector3){ 0.09f, 0.12f, def->vm_len }, tint);
    // barrel
    vm_box((Vector3){ right, down + 0.02f, fwd + def->vm_len * 0.5f },
           (Vector3){ def->vm_barrel, def->vm_barrel, def->vm_len * 0.7f }, dark);

    // class-specific dressing
    switch (def->cls)
    {
        case WCLASS_PISTOL:
            vm_box((Vector3){ right, down - 0.09f, fwd - 0.12f }, (Vector3){ 0.05f, 0.14f, 0.06f }, dark);
            break;
        case WCLASS_SMG:
            vm_box((Vector3){ right, down - 0.10f, fwd - 0.02f }, (Vector3){ 0.05f, 0.18f, 0.06f }, dark);
            break;
        case WCLASS_RIFLE:
        case WCLASS_SNIPER:
            vm_box((Vector3){ right, down - 0.07f, fwd - 0.25f }, (Vector3){ 0.06f, 0.10f, 0.30f }, wood);
            if (def->cls == WCLASS_SNIPER)
                vm_box((Vector3){ right, down + 0.09f, fwd + 0.05f }, (Vector3){ 0.05f, 0.05f, 0.16f }, dark);
            break;
        case WCLASS_SHOTGUN:
            vm_box((Vector3){ right, down - 0.06f, fwd + def->vm_len * 0.4f },
                   (Vector3){ def->vm_barrel * 1.6f, def->vm_barrel * 1.6f, 0.3f }, dark);
            vm_box((Vector3){ right, down - 0.07f, fwd - 0.25f }, (Vector3){ 0.06f, 0.10f, 0.30f }, wood);
            break;
        case WCLASS_LMG:
            vm_box((Vector3){ right, down - 0.12f, fwd }, (Vector3){ 0.14f, 0.14f, 0.18f }, dark);
            break;
        case WCLASS_SPECIAL:
        {
            Color glow = (Color){ 90, 220, 130, 255 };
            vm_box((Vector3){ right, down + 0.03f, fwd + 0.1f }, (Vector3){ 0.12f, 0.06f, 0.25f }, glow);
        }
            break;
        default: break;
    }

    // hands (kept inside the vertical FOV - bottom of the screen)
    vm_box((Vector3){ right - 0.02f, down - 0.06f, fwd + 0.05f }, (Vector3){ 0.08f, 0.08f, 0.14f },
           (Color){ 205, 170, 140, 255 });

    // knife slash: blade sweeps in from the right when knifing
    if (g_player.knife_t > 0)
    {
        float prog = 1.0f - g_player.knife_t / KNIFE_CD;   // 0 -> 1 over the swing
        float sweep = sinf(prog * PI);                      // fast in the middle
        float kx = 0.30f - 0.42f * sweep;
        float ky = -0.20f + 0.06f * sinf(prog * PI * 2.0f);
        float kz = 0.50f + 0.10f * sweep;
        // blade + guard + handle
        vm_box((Vector3){ kx, ky + 0.02f, kz + 0.18f }, (Vector3){ 0.035f, 0.06f, 0.30f },
               (Color){ 205, 208, 215, 255 });              // blade
        vm_box((Vector3){ kx, ky - 0.02f, kz + 0.02f }, (Vector3){ 0.09f, 0.03f, 0.06f },
               (Color){ 70, 65, 60, 255 });                 // guard
        vm_box((Vector3){ kx, ky - 0.02f, kz - 0.08f }, (Vector3){ 0.05f, 0.07f, 0.16f },
               (Color){ 45, 30, 20, 255 });                 // grip
    }
}
