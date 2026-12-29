// powerups.c - Snow Drop power-up drops. Zombies have a small chance
// (game.cfg [powerups]) to drop a glowing pickup on death: Instakill,
// Max Ammo or Fire Sale. The player walks over one to collect it.
#include "game.h"
#include "rlgl.h"

#define MAX_POWERUPS        8
#define POWERUP_RADIUS      1.1f        // pickup distance
#define POWERUP_BOB_H       0.59f       // hover height over the ground
#define POWERUP_LIFETIME    30.0f       // uncollected drops fade away

typedef struct Powerup {
    bool  active;
    PowerupKind kind;
    Vector3 pos;
    float t;          // age, drives bob + lifetime
} Powerup;

static Powerup s_pu[MAX_POWERUPS];
static float s_instakill_t = 0.0f;

bool instakill_active(void) { return s_instakill_t > 0.0f; }

void powerups_reset(void)
{
    memset(s_pu, 0, sizeof(s_pu));
    s_instakill_t = 0.0f;
}

const char *powerup_name(int kind)
{
    switch (kind)
    {
        case PU_INSTAKILL: return "INSTAKILL";
        case PU_MAXAMMO:   return "MAX AMMO";
        case PU_FIRE_SALE: return "FIRE SALE";
        default: return "?";
    }
}

Color powerup_color(int kind)
{
    switch (kind)
    {
        case PU_INSTAKILL: return (Color){ 255, 70, 60, 255 };   // red
        case PU_MAXAMMO:   return (Color){ 90, 160, 255, 255 };  // blue
        case PU_FIRE_SALE: return (Color){ 255, 180, 40, 255 };  // orange
        default: return WHITE;
    }
}

// weighted roll over the kinds (weights in game.cfg [powerups])
static PowerupKind roll_kind(void)
{
    int w[PU_COUNT];
    w[PU_INSTAKILL] = g_tun.powerup_weight_instakill;
    w[PU_MAXAMMO]   = g_tun.powerup_weight_maxammo;
    w[PU_FIRE_SALE] = g_tun.powerup_weight_firesale;
    int total = 0;
    for (int i = 0; i < PU_COUNT; i++) total += w[i];
    if (total <= 0) return PU_INSTAKILL;
    int r = GetRandomValue(1, total);
    for (int i = 0; i < PU_COUNT; i++)
    {
        r -= w[i];
        if (r <= 0) return i;
    }
    return PU_COUNT - 1;
}

void powerups_maybe_drop(Vector3 at)
{
    if (frand_range(0.0f, 1.0f) >= g_tun.powerup_drop_chance) return;

    // find a free slot
    for (int i = 0; i < MAX_POWERUPS; i++)
    {
        if (s_pu[i].active) continue;
        s_pu[i].active = true;
        s_pu[i].kind = roll_kind();
        s_pu[i].pos = at;
        s_pu[i].t = 0.0f;
        sfx_play("perk_buy", 0.6f, 1.4f);
        return;
    }
}

static void collect(Powerup *p)
{
    switch (p->kind)
    {
        case PU_INSTAKILL:
            s_instakill_t = g_tun.instakill_time;
            sfx_play("perk_buy", 0.9f, 1.2f);
            break;
        case PU_MAXAMMO:
            for (int i = 0; i < g_player.slot_count; i++)
            {
                WeaponSlot *s = &g_player.slots[i];
                const WeaponDef *d = weapons_get(s->def);
                if (!d) continue;
                if (s->upgraded)
                    s->reserve = (int)(d->reserve * g_tun.hex_reserve_mult);
                else
                    s->reserve = d->reserve;
            }
            g_player.grenades = GRENADE_MAX;
            sfx_play("perk_buy", 0.9f, 1.0f);
            break;
        case PU_FIRE_SALE:
            firesale_start();
            break;
        case PU_COUNT: break;
    }
    p->active = false;
}

void powerups_update(float dt)
{
    if (s_instakill_t > 0) s_instakill_t -= dt;
    firesale_update(dt);

    for (int i = 0; i < MAX_POWERUPS; i++)
    {
        Powerup *p = &s_pu[i];
        if (!p->active) continue;
        p->t += dt;
        if (p->t > POWERUP_LIFETIME) { p->active = false; continue; }
        if (player_is_down()) continue;

        float d = Vector3Distance((Vector3){ p->pos.x, p->pos.y + 0.8f, p->pos.z },
                                  g_player.pos);
        if (d < POWERUP_RADIUS + 0.4f) collect(p);
    }
}

void powerups_draw(void)
{
    for (int i = 0; i < MAX_POWERUPS; i++)
    {
        Powerup *p = &s_pu[i];
        if (!p->active) continue;

        float bob = sinf(p->t * 2.5f) * 0.12f;
        float fade = p->t > POWERUP_LIFETIME - 5.0f
                     ? (POWERUP_LIFETIME - p->t) / 5.0f : 1.0f;
        Color c = powerup_color(p->kind);
        c.a = (unsigned char)(255 * clampf(fade, 0.0f, 1.0f));

        Vector3 at = { p->pos.x, p->pos.y + POWERUP_BOB_H + bob, p->pos.z };

        crew_pickup(p->kind,at,p->t,fade);

        // A category-coloured pool of light anchors the hovering prop.
        float radius=.56f+.045f*sinf(4*p->t);
        Vector3 floor=Vector3Add(p->pos,(Vector3){0,.012f,0});
        rlBegin(RL_TRIANGLES);
        for (int j=0;j<32;j++)
        {
            float a=j*PI/16, b=(j+1)*PI/16;
            rlColor4ub(c.r,c.g,c.b,c.a*3/4);
            rlVertex3f(floor.x,floor.y,floor.z);
            rlColor4ub(c.r,c.g,c.b,0);
            rlVertex3f(floor.x+radius*sinf(a),floor.y,floor.z+radius*cosf(a));
            rlVertex3f(floor.x+radius*sinf(b),floor.y,floor.z+radius*cosf(b));
        }
        rlEnd();
        for (int j=0;j<10;j++)
        {
            float a=j*2.4f+p->t, t=fmodf(.48f*p->t+.1f*j,1);
            Vector3 spark=Vector3Add(floor,(Vector3){.39f*sinf(a),t*.97f,.39f*cosf(a)});
            DrawSphereEx(spark,.012f*sinf(t*PI),3,5,c);
        }
    }
}
