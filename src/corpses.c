// corpses.c - Snow Drop persistent corpses + the "Bodies" setting.
// Dead zombies hold the final collapse pose, with the original box
// puppet as a fallback. The Bodies setting caps how many stay:
//   0 = none (they vanish with the death animation, classic behaviour)
//   1 = few (8)   2 = normal (24)   3 = many (64)   4+ = horde (96)
// Caps are data in game.cfg ([bodies] default_level / levels list).
#include "game.h"

#define CORPSE_MAX      500         // absolute cap (level 5 = 500; level 6
                                    // "Your High" is uncapped by design)

typedef struct Corpse {
    bool    active;
    Vector3 pos;
    float   yaw;
    int     outfit;
    Color   tint;                   // runner red / walker white / frozen blue
    float   t;                      // age, for the settle animation
} Corpse;

static Corpse s_corpses[CORPSE_MAX];
static int s_count = 0;             // active corpses (for the HUD warning)
static int s_level = -1;            // bodies level cached from settings

int corpses_count(void) { return s_count; }

// capacity for the current Bodies level (data-driven)
static int capacity_for(int level)
{
    // 7 levels per the Snow Drop spec: none, tiny, small, medium, high,
    // insane, "Your High" (uncapped)
    static const int caps[7] = { 0, 25, 60, 120, 250, 500, -1 };
    if (level < 0) return 0;
    if (level > 6) level = 6;
    return caps[level];      // -1 = unlimited
}

void corpses_set_level(int level)
{
    s_level = clampi(level, 0, 6);
    // lowering the cap culls the oldest corpses immediately
    int cap = capacity_for(s_level);
    if (cap == 0) { corpses_reset(); return; }
    while (s_count > cap)
    {
        // find the oldest
        int oldest = -1; float best = -1.0f;
        for (int i = 0; i < CORPSE_MAX; i++)
        {
            if (!s_corpses[i].active) continue;
            if (s_corpses[i].t > best) { best = s_corpses[i].t; oldest = i; }
        }
        if (oldest < 0) break;
        s_corpses[oldest].active = false;
        s_count--;
    }
}

int corpses_level(void) { return s_level < 0 ? g_tun.bodies_default_level : s_level; }

void corpses_reset(void)
{
    memset(s_corpses, 0, sizeof(s_corpses));
    s_count = 0;
}

void corpses_add(const Zombie *z)
{
    if (!z || s_level < 0) return;           // setting not loaded yet
    int cap = capacity_for(s_level);
    if (cap == 0) return;
    // unlimited: grow the pool up to CORPSE_MAX, then recycle oldest
    if (cap < 0) cap = CORPSE_MAX;

    // reuse the oldest slot when full
    int slot = -1;
    if (s_count < cap && s_count < CORPSE_MAX)
    {
        for (int i = 0; i < CORPSE_MAX; i++)
            if (!s_corpses[i].active) { slot = i; break; }
    }
    else
    {
        float best = -1.0f;
        for (int i = 0; i < CORPSE_MAX; i++)
        {
            if (!s_corpses[i].active) continue;
            if (s_corpses[i].t > best) { best = s_corpses[i].t; slot = i; }
        }
        if (slot < 0) return;
        s_corpses[slot].active = false;
        s_count--;
    }

    s_corpses[slot].active = true;
    s_corpses[slot].pos = z->pos;
    s_corpses[slot].yaw = z->yaw;
    s_corpses[slot].t = 0.0f;
    s_corpses[slot].outfit = z->outfit;
    // keep the body tint: red runners, ice-blue frozen, white walkers
    s_corpses[slot].tint = (Color){ 215, 215, 215, 255 };
    if (z->runner) s_corpses[slot].tint = (Color){ 200, 100, 95, 255 };
    if (z->frozen_t > 0 || z->slow_t > 0)
        s_corpses[slot].tint = (Color){ 170, 205, 235, 255 };
    s_count++;
}

void corpses_update(float dt)
{
    for (int i = 0; i < CORPSE_MAX; i++)
    {
        if (!s_corpses[i].active) continue;
        s_corpses[i].t += dt;
    }
}

void corpses_draw(void)
{
    if (s_level <= 0) return;
    for (int i = 0; i < CORPSE_MAX; i++)
    {
        Corpse *c = &s_corpses[i];
        if (!c->active) continue;

        if (!zombie_model_corpse(c->pos, c->yaw, c->tint, c->t, c->outfit))
        {
            // settle: sink + spread flat over the first second
            float settle = fminf(1.0f, c->t * 1.4f);
            float sink = (1.0f - settle) * 0.35f;
            float sy = 0.42f * settle + 0.12f;

            // lying "puppet": torso + head + legs, oriented by the death yaw
            float s = sinf(c->yaw), cs = cosf(c->yaw);
            Vector3 fwd = { s, 0, cs };
            Color tint = c->tint;

            // torso (biggest block)
            Vector3 torso = { c->pos.x, c->pos.y + sink + sy * 0.5f, c->pos.z };
            DrawCube(torso, 0.50f * settle + 0.06f, sy, 0.30f, tint);
            // head beyond the torso along the facing
            Vector3 head = { c->pos.x + fwd.x * (0.42f * settle),
                             c->pos.y + sink + 0.16f,
                             c->pos.z + fwd.z * (0.42f * settle) };
            DrawCube(head, 0.30f, 0.26f, 0.30f, tint);
            // legs opposite the head
            Vector3 legs = { c->pos.x - fwd.x * (0.50f * settle),
                             c->pos.y + sink + 0.10f,
                             c->pos.z - fwd.z * (0.50f * settle) };
            DrawCube(legs, 0.24f, 0.16f, 0.55f, tint);
            // arms splayed sideways
            Vector3 arm1 = { c->pos.x - fwd.z * 0.35f, c->pos.y + sink + 0.10f,
                              c->pos.z + fwd.x * 0.35f };
            Vector3 arm2 = { c->pos.x + fwd.z * 0.35f, c->pos.y + sink + 0.10f,
                              c->pos.z - fwd.x * 0.35f };
            DrawCube(arm1, 0.42f, 0.10f, 0.14f, tint);
            DrawCube(arm2, 0.42f, 0.10f, 0.14f, tint);
        }

        // hard night: faint ember ring under each body so the pile of
        // the fallen stays findable in the dark
        if (hard_mode())
        {
            float g = hard_glow();
            DrawCube((Vector3){ c->pos.x, c->pos.y + 0.02f, c->pos.z },
                     0.8f, 0.02f, 0.8f,
                     (Color){ 120, 90, 60, (unsigned char)(90 * g) });
        }
    }
}
