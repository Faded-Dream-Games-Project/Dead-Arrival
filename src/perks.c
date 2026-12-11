// perks.c - config-driven perk definitions (assets/perks.cfg) and the
// player's perk ownership. Every stat and price lives in the config.
#include "game.h"

static PerkDef g_perks[MAX_PERK_TYPES];
static int g_perk_count = 0;

int PK_MEND = -1, PK_TWIN = -1, PK_QUICKS = -1, PK_BULWARK = -1,
    PK_STAMS = -1, PK_CRATER = -1, PK_LUCKY = -1, PK_WIND = -1,
    PK_HOARDER = -1, PK_HAWKEYE = -1;

int perks_count(void) { return g_perk_count; }

int perks_load(const char *path)
{
    g_perk_count = 0;
    FILE *f = fopen(path, "rb");
    if (!f)
    {
        TraceLog(LOG_WARNING, "PERKS: cannot open %s (no perks will spawn)", path);
        return 0;
    }

    static PerkDef cur;
    bool have = false;
    char section[64] = "", key[64], value[192];
    int r;
    while ((r = cfg_read(f, section, sizeof(section), key, sizeof(key),
                         value, sizeof(value))) != 0)
    {
        if (r < 0)
        {
            if (have && g_perk_count < MAX_PERK_TYPES)
                g_perks[g_perk_count++] = cur;
            have = false;
            if (strncmp(section, "perk.", 5) == 0)
            {
                memset(&cur, 0, sizeof(cur));
                str_copy(cur.id, sizeof(cur.id), section + 5);
                cur.price = 1000;
                cur.glow = (Color){ 255, 200, 80, 255 };
                have = true;
            }
            continue;
        }
        if (!have) continue;

        if      (strcmp(key, "name") == 0)         str_copy(cur.name, sizeof(cur.name), value);
        else if (strcmp(key, "price") == 0)        cur.price = atoi(value);
        else if (strcmp(key, "desc_single") == 0)  str_copy(cur.desc_single, sizeof(cur.desc_single), value);
        else if (strcmp(key, "desc_double") == 0)   str_copy(cur.desc_double, sizeof(cur.desc_double), value);
        else if (strcmp(key, "tex") == 0)           str_copy(cur.tex, sizeof(cur.tex), value);
        else if (strcmp(key, "glow") == 0)
        {
            float c[3];
            if (cfg_floats(value, c, 3) == 3)
                cur.glow = (Color){ (unsigned char)c[0], (unsigned char)c[1],
                                    (unsigned char)c[2], 255 };
        }
    }
    fclose(f);
    if (have && g_perk_count < MAX_PERK_TYPES)
        g_perks[g_perk_count++] = cur;

    // resolve well-known ids used by code effects (missing perks simply
    // never apply their effect)
    PK_MEND    = perks_find("mend");
    PK_TWIN    = perks_find("twin");
    PK_QUICKS  = perks_find("quicks");
    PK_BULWARK = perks_find("bulwark");
    PK_STAMS   = perks_find("stams");
    PK_CRATER  = perks_find("crater");
    PK_LUCKY   = perks_find("lucky");
    PK_WIND    = perks_find("wind");
    PK_HOARDER = perks_find("hoarder");
    PK_HAWKEYE = perks_find("hawkeye");

    TraceLog(LOG_INFO, "PERKS: %d perks from %s", g_perk_count, path);
    return g_perk_count;
}

int perks_find(const char *id)
{
    for (int i = 0; i < g_perk_count; i++)
        if (strcmp(g_perks[i].id, id) == 0) return i;
    return -1;
}

const PerkDef *perks_get(int idx)
{
    if (idx < 0 || idx >= g_perk_count) return NULL;
    return &g_perks[idx];
}

// upgrade price = single price rounded up to a whole 10, then x2.
// Prices are data, so a modded odd price (e.g. 1505) still lands on
// a clean number (3020 -> x2 of 1510).
int perk_upgrade_cost(const PerkDef *p)
{
    if (!p) return 0;
    int rounded = ((p->price + 9) / 10) * 10;
    return rounded * 2;
}

bool perk_owned(int idx)
{
    if (idx < 0 || idx >= MAX_PERK_TYPES) return false;
    return g_player.perk_level[idx] >= 1;
}

bool perk_owned_double(int idx)
{
    if (idx < 0 || idx >= MAX_PERK_TYPES) return false;
    return g_player.perk_level[idx] >= 2;
}

int player_perk_level(int idx)
{
    if (idx < 0 || idx >= MAX_PERK_TYPES) return 0;
    return g_player.perk_level[idx];
}

void player_perk_grant(int idx)
{
    if (idx < 0 || idx >= MAX_PERK_TYPES) return;
    if (g_player.perk_level[idx] < 2) g_player.perk_level[idx]++;
}

void player_perks_clear(void)
{
    memset(g_player.perk_level, 0, sizeof(g_player.perk_level));
}
