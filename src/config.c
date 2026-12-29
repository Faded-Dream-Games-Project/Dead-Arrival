// config.c - tiny INI-style reader/writer used by weapons.cfg and settings.ini
#include "game.h"

// ---------------------------------------------------------------------------
// Generic line reader for "key = value" files with "[section]" headers.
// Returns:  1 = pair read (key/value filled)
//           0 = end of file
//          -1 = section header consumed (section updated, call again)
// ---------------------------------------------------------------------------
int cfg_read(FILE *f, char *section, size_t sec_size,
             char *key, size_t key_size, char *value, size_t val_size)
{
    char line[512];
    while (fgets(line, sizeof(line), f))
    {
        // strip comments and whitespace
        char *hash = strchr(line, '#');
        if (hash) *hash = '\0';
        char *semi = strchr(line, ';');
        if (semi) *semi = '\0';

        char *s = line;
        while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
        if (*s == '\0') continue;

        if (*s == '[')
        {
            char *end = strchr(s, ']');
            if (!end) continue;
            *end = '\0';
            snprintf(section, sec_size, "%s", s + 1);
            return -1;
        }

        char *eq = strchr(s, '=');
        if (!eq) continue;
        *eq = '\0';

        char *k = s, *kend = eq - 1;
        while (kend > k && (*kend == ' ' || *kend == '\t')) *kend-- = '\0';
        char *v = eq + 1;
        while (*v == ' ' || *v == '\t') v++;
        char *vend = v + strlen(v) - 1;
        while (vend >= v && (*vend == ' ' || *vend == '\t' || *vend == '\r' || *vend == '\n'))
            *vend-- = '\0';

        snprintf(key, key_size, "%s", k);
        snprintf(value, val_size, "%s", v);
        return 1;
    }
    return 0;
}

// parse "a b c ..." into floats, returns count parsed
int cfg_floats(const char *v, float *out, int max)
{
    int n = 0;
    while (*v && n < max)
    {
        char *end = NULL;
        float f = strtof(v, &end);
        if (end == v) break;
        out[n++] = f;
        v = end;
        while (*v == ' ' || *v == '\t') v++;
    }
    return n;
}

bool cfg_bool(const char *v) { return (v[0] == '1' || v[0] == 'y' || v[0] == 'Y' ||
                                       v[0] == 't' || v[0] == 'T'); }

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------
Settings g_settings;

void settings_load(Settings *s)
{
    // defaults
    controls_defaults(s);
    s->fov          = 75.0f;
    s->invert_y     = false;
    s->volume_master= 0.9f;
    s->volume_sfx   = 1.0f;
    display_defaults(s);
    s->interface_size=UI_AUTO;
    s->show_fps     = false;
    s->bodies       = -1;         // -> g_tun.bodies_default_level when applied
    s->survivor     = 0;
    s->difficulty   = 0;          // normal
    s->snow         = true;       // snowfall on winter maps

    char path[512];
    snprintf(path, sizeof(path), "%s/settings.ini", ASSETS_DIR);
    FILE *f = fopen(path, "rb");
    if (!f) return;

    bool has_aim=false, has_light=false, legacy=true;
    unsigned fields=0;
    bool valid=true;
    char section[64] = "", key[64], value[192];
    int r;
    while ((r = cfg_read(f, section, sizeof(section), key, sizeof(key),
                         value, sizeof(value))) != 0)
    {
        if (r != 1) continue;
        if      (strcmp(key, "sensitivity") == 0)   s->sensitivity  = clampf(strtof(value, NULL), 0.2f, 6.0f);
        else if (strcmp(key, "fov") == 0)           s->fov          = clampf(strtof(value, NULL), 60.0f, 110.0f);
        else if (strcmp(key, "invert_y") == 0)      s->invert_y     = cfg_bool(value);
        else if (strcmp(key, "volume_master") == 0) s->volume_master= clampf(strtof(value, NULL), 0.0f, 1.0f);
        else if (strcmp(key, "volume_sfx") == 0)    s->volume_sfx   = clampf(strtof(value, NULL), 0.0f, 1.0f);
        else if (!strcmp(key,"width") || !strcmp(key,"height") || !strcmp(key,"window_mode") ||
                 !strcmp(key,"fps_cap") || !strcmp(key,"vsync"))
        {
            char *end;
            long number=strtol(value,&end,10);
            if (end==value || *end || number<0 || number>65535) { valid=false; continue; }
            int v=(int)number;
            if (!strcmp(key,"width")) { s->width=v; fields|=1; }
            else if (!strcmp(key,"height")) { s->height=v; fields|=2; }
            else if (!strcmp(key,"window_mode")) { s->window_mode=v; fields|=4; }
            else if (!strcmp(key,"fps_cap")) { s->fps_cap=v; fields|=8; }
            else { s->vsync=(v==1); fields|=16; if (v>1) valid=false; }
        }
        else if (!strcmp(key,"fullscreen")) s->window_mode=cfg_bool(value) ? FULLSCREEN : WINDOWED;
        else if (!strcmp(key,"interface_size"))
        {
            int size=atoi(value);
            s->interface_size=(size>=0 && size<UI_SIZE_COUNT) ? size : UI_AUTO;
        }
        else if (strcmp(key, "show_fps") == 0)      s->show_fps     = cfg_bool(value);
        else if (strcmp(key, "bodies") == 0)        s->bodies       = clampi(atoi(value), -1, 6);
        else if (!strcmp(key, "survivor")) s->survivor = clampi(atoi(value), 0, SURVIVOR_COUNT-1);
        else if (strcmp(key, "difficulty") == 0)    s->difficulty   = clampi(atoi(value), NORMAL, NIGHTMARE);
        else if (!strcmp(key,"controls_version")) legacy=atoi(value)<2;
        else if (!strcmp(key,"aim_sensitivity"))
        {
            s->aim_sensitivity=clampf(strtof(value,NULL),.2f,6);
            has_aim=true;
        }
        else if (strcmp(key, "snow") == 0)           s->snow         = cfg_bool(value);
        else if (controls_read(s,key,value) && !strcmp(key,"key_light")) has_light=true;
    }
    fclose(f);
    // Migrate only the old stock pair. Explicitly saved hold mode and
    // custom bindings survive every subsequent launch, including swaps.
    if (legacy && s->binding[ACT_AIM]==MOUSE_BIND+MOUSE_BUTTON_RIGHT &&
        s->binding[ACT_FIRE]==MOUSE_BIND+MOUSE_BUTTON_LEFT && !s->toggle_aim)
    {
        s->binding[ACT_AIM]=MOUSE_BIND+MOUSE_BUTTON_LEFT;
        s->binding[ACT_FIRE]=MOUSE_BIND+MOUSE_BUTTON_RIGHT;
        s->toggle_aim=true;
    }
    if (!has_aim) s->aim_sensitivity=s->sensitivity;
    if (!has_light && s->binding[ACT_SHAKE]==KEY_L) s->binding[ACT_LIGHT]=KEY_T;
    // Accept the old fullscreen-only format. Reject a partial or malformed
    // display block as one unit without losing key bindings or audio.
    if (!valid || (fields && fields!=31) || s->width<320 || s->height<200 ||
        s->window_mode>FULLSCREEN || display_cap_index(s->fps_cap)<0)
        display_defaults(s);
}

void settings_save(const Settings *s)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/settings.ini", ASSETS_DIR);
    FILE *f = fopen(path, "wb");
    if (!f)
    {
        TraceLog(LOG_WARNING, "SETTINGS: cannot write %s", path);
        return;
    }
    fprintf(f, "# Dead Arrival settings (generated)\n");
    fprintf(f, "sensitivity = %.3f\n",  s->sensitivity);
    fprintf(f, "fov = %.1f\n",          s->fov);
    fprintf(f, "invert_y = %d\n",       s->invert_y ? 1 : 0);
    fprintf(f, "volume_master = %.2f\n", s->volume_master);
    fprintf(f, "volume_sfx = %.2f\n",    s->volume_sfx);
    fprintf(f, "width = %d\nheight = %d\n",s->width,s->height);
    fprintf(f, "window_mode = %d\nfps_cap = %d\nvsync = %d\n",
            s->window_mode,s->fps_cap,s->vsync);
    fprintf(f, "interface_size = %d\n",s->interface_size);
    fprintf(f, "show_fps = %d\n",        s->show_fps ? 1 : 0);
    fprintf(f, "bodies = %d\n",          s->bodies);
    fprintf(f, "survivor = %d\n", s->survivor);
    fprintf(f, "difficulty = %d\n",      s->difficulty);
    controls_write(s,f);
    fprintf(f, "snow = %d\n",             s->snow ? 1 : 0);
    fclose(f);
}

// ---------------------------------------------------------------------------
// Core gameplay tunables (assets/game.cfg). Every value has a sane fallback
// so a missing or partially-edited file never breaks the game.
// ---------------------------------------------------------------------------
GameTunables g_tun;

static void tun_defaults(void)
{
    memset(&g_tun, 0, sizeof(g_tun));
    g_tun.pts_per_hit = 10;
    g_tun.pts_per_kill = 60;
    g_tun.hits_to_down = 2;
    g_tun.hurt_flash_time = 1.0f;
    g_tun.box_cost = 950;
    g_tun.box_roll_time = 4.0f;
    g_tun.box_offer_time = 10.0f;
    g_tun.box_move_uses_min = 4;
    g_tun.box_move_uses_max = 8;
    g_tun.firesale_cost = 10;
    g_tun.firesale_time = 30.0f;
    g_tun.lucky_shift = 0.20f;
    g_tun.lucky_shift_double = 0.40f;
    g_tun.hexforge_cost = 5000;
    g_tun.hex_damage_mult = 2.5f;
    g_tun.hex_mag_bonus_div = 2;
    g_tun.hex_reserve_mult = 2.0f;
    g_tun.hex_rpm_mult = 1.2f;
    g_tun.hex_reload_mult = 0.85f;
    g_tun.fire_burn_dps = 40.0f;
    g_tun.fire_burn_time = 3.0f;
    g_tun.fire_cone_range = 4.0f;
    g_tun.fire_cone_angle = 30.0f;
    g_tun.deadwire_radius = 4.0f;
    g_tun.deadwire_share = 0.5f;
    g_tun.greedy_pts_per_shot = 10;
    g_tun.runner_start_round = 10;
    g_tun.runner_chance_base = 0.25f;
    g_tun.runner_chance_per_round = 0.05f;
    g_tun.runner_chance_max = 0.75f;
    g_tun.bulwark_hits[0] = 4;         g_tun.bulwark_hits[1] = 6;
    g_tun.quickfizz_reload[0] = 0.55f; g_tun.quickfizz_reload[1] = 0.35f;
    g_tun.twintrigger_rpm[0] = 1.3f;   g_tun.twintrigger_rpm[1] = 1.6f;
    g_tun.mend_delay[0] = 10.0f;       g_tun.mend_delay[1] = 5.0f;
    g_tun.mend_regen_time = 3.0f;
    g_tun.pointcrater_hit_single = 20;
    g_tun.pointcrater_kill_single = 120;
    g_tun.secondwind_collapse_time = 10.0f;
    g_tun.hoarder_slots[0] = 3;         g_tun.hoarder_slots[1] = 4;
    g_tun.hawkeye_head[0] = 0.25f;      g_tun.hawkeye_head[1] = 0.50f;
    g_tun.hawkeye_spread[0] = 0.75f;   g_tun.hawkeye_spread[1] = 0.55f;
    g_tun.powerup_drop_chance = 0.03f;
    g_tun.instakill_time = 30.0f;
    g_tun.powerup_weight_instakill = 4;
    g_tun.powerup_weight_maxammo = 3;
    g_tun.powerup_weight_firesale = 1;
    g_tun.bodies_default_level = 2;
    g_tun.hard_hp_mult = 1.5f;
    g_tun.hard_speed_cap_add = 0.25f;
    g_tun.hard_darkness = 1.0f;
    g_tun.flash_drain = 1.6f;
    g_tun.flash_charge = 7.0f;
    g_tun.flash_flicker = 0.35f;
    g_tun.flash_min_bright = 0.06f;
    g_tun.hard_glow_strength = 0.45f;
}

void tunables_load(const char *path)
{
    tun_defaults();
    FILE *f = fopen(path, "rb");
    if (!f)
    {
        TraceLog(LOG_WARNING, "TUNABLES: cannot open %s (using defaults)", path);
        return;
    }
    char section[64] = "", key[64], value[192];
    int r;
    while ((r = cfg_read(f, section, sizeof(section), key, sizeof(key),
                         value, sizeof(value))) != 0)
    {
        if (r != 1) continue;
        float fv = strtof(value, NULL);
        int   iv = atoi(value);

        if (strcmp(section, "economy") == 0)
        {
            if      (strcmp(key, "points_per_hit") == 0)  g_tun.pts_per_hit = iv;
            else if (strcmp(key, "points_per_kill") == 0) g_tun.pts_per_kill = iv;
        }
        else if (strcmp(section, "health") == 0)
        {
            if      (strcmp(key, "hits_to_down") == 0)    g_tun.hits_to_down = clampi(iv, 1, 10);
            else if (strcmp(key, "hurt_flash_time") == 0) g_tun.hurt_flash_time = fv;
        }
        else if (strcmp(section, "mystery_box") == 0)
        {
            if      (strcmp(key, "cost") == 0)        g_tun.box_cost = iv;
            else if (strcmp(key, "roll_time") == 0)   g_tun.box_roll_time = fv;
            else if (strcmp(key, "offer_time") == 0)  g_tun.box_offer_time = fv;
            else if (strcmp(key, "move_uses_min") == 0) g_tun.box_move_uses_min = iv;
            else if (strcmp(key, "move_uses_max") == 0) g_tun.box_move_uses_max = iv;
            else if (strcmp(key, "firesale_cost") == 0) g_tun.firesale_cost = iv;
            else if (strcmp(key, "firesale_time") == 0) g_tun.firesale_time = fv;
            else if (strcmp(key, "lucky_shift") == 0)  g_tun.lucky_shift = fv;
            else if (strcmp(key, "lucky_shift_double") == 0) g_tun.lucky_shift_double = fv;
        }
        else if (strcmp(section, "hexforge") == 0)
        {
            if      (strcmp(key, "cost") == 0)             g_tun.hexforge_cost = iv;
            else if (strcmp(key, "damage_mult") == 0)      g_tun.hex_damage_mult = fv;
            else if (strcmp(key, "mag_bonus_div") == 0)    g_tun.hex_mag_bonus_div = clampi(iv, 1, 10);
            else if (strcmp(key, "reserve_mult") == 0)     g_tun.hex_reserve_mult = fv;
            else if (strcmp(key, "rpm_mult") == 0)         g_tun.hex_rpm_mult = fv;
            else if (strcmp(key, "reload_mult") == 0)      g_tun.hex_reload_mult = fv;
            else if (strcmp(key, "fire_burn_dps") == 0)    g_tun.fire_burn_dps = fv;
            else if (strcmp(key, "fire_burn_time") == 0)    g_tun.fire_burn_time = fv;
            else if (strcmp(key, "fire_cone_range") == 0)  g_tun.fire_cone_range = fv;
            else if (strcmp(key, "fire_cone_angle") == 0)  g_tun.fire_cone_angle = fv;
            else if (strcmp(key, "deadwire_radius") == 0)  g_tun.deadwire_radius = fv;
            else if (strcmp(key, "deadwire_share") == 0)   g_tun.deadwire_share = fv;
            else if (strcmp(key, "greedy_pts_per_shot") == 0) g_tun.greedy_pts_per_shot = iv;
        }
        else if (strcmp(section, "runners") == 0)
        {
            if      (strcmp(key, "start_round") == 0)        g_tun.runner_start_round = iv;
            else if (strcmp(key, "chance_base") == 0)        g_tun.runner_chance_base = fv;
            else if (strcmp(key, "chance_per_round") == 0)   g_tun.runner_chance_per_round = fv;
            else if (strcmp(key, "chance_max") == 0)         g_tun.runner_chance_max = fv;
        }
        else if (strcmp(section, "perks") == 0)
        {
            if      (strcmp(key, "bulwark_hits") == 0)         { g_tun.bulwark_hits[0] = iv; }
            else if (strcmp(key, "bulwark_hits_single") == 0) g_tun.bulwark_hits[0] = iv;
            else if (strcmp(key, "bulwark_hits_double") == 0) g_tun.bulwark_hits[1] = iv;
            else if (strcmp(key, "quickfizz_reload_single") == 0) g_tun.quickfizz_reload[0] = fv;
            else if (strcmp(key, "quickfizz_reload_double") == 0) g_tun.quickfizz_reload[1] = fv;
            else if (strcmp(key, "twintrigger_rpm_single") == 0)  g_tun.twintrigger_rpm[0] = fv;
            else if (strcmp(key, "twintrigger_rpm_double") == 0)  g_tun.twintrigger_rpm[1] = fv;
            else if (strcmp(key, "mend_delay_single") == 0)   g_tun.mend_delay[0] = fv;
            else if (strcmp(key, "mend_delay_double") == 0)   g_tun.mend_delay[1] = fv;
            else if (strcmp(key, "mend_regen_time") == 0)     g_tun.mend_regen_time = fv;
            else if (strcmp(key, "pointcrater_hit_single") == 0)  g_tun.pointcrater_hit_single = iv;
            else if (strcmp(key, "pointcrater_kill_single") == 0) g_tun.pointcrater_kill_single = iv;
            else if (strcmp(key, "secondwind_collapse_time") == 0) g_tun.secondwind_collapse_time = fv;
            else if (strcmp(key, "hoarder_slots_single") == 0) g_tun.hoarder_slots[0] = iv;
            else if (strcmp(key, "hoarder_slots_double") == 0) g_tun.hoarder_slots[1] = iv;
            else if (strcmp(key, "hawkeye_head_single") == 0)  g_tun.hawkeye_head[0] = fv;
            else if (strcmp(key, "hawkeye_head_double") == 0)  g_tun.hawkeye_head[1] = fv;
            else if (strcmp(key, "hawkeye_spread_single") == 0) g_tun.hawkeye_spread[0] = fv;
            else if (strcmp(key, "hawkeye_spread_double") == 0) g_tun.hawkeye_spread[1] = fv;
        }
        else if (strcmp(section, "powerups") == 0)
        {
            if      (strcmp(key, "drop_chance") == 0)          g_tun.powerup_drop_chance = fv;
            else if (strcmp(key, "instakill_time") == 0)       g_tun.instakill_time = fv;
            else if (strcmp(key, "weight_instakill") == 0)    g_tun.powerup_weight_instakill = iv;
            else if (strcmp(key, "weight_maxammo") == 0)       g_tun.powerup_weight_maxammo = iv;
            else if (strcmp(key, "weight_firesale") == 0)      g_tun.powerup_weight_firesale = iv;
        }
        else if (strcmp(section, "bodies") == 0)
        {
            if (strcmp(key, "default_level") == 0) g_tun.bodies_default_level = clampi(iv, 0, 6);
        }
        else if (strcmp(section, "hard") == 0)
        {
            if      (strcmp(key, "zombie_hp_mult") == 0)        g_tun.hard_hp_mult = fv;
            else if (strcmp(key, "zombie_speed_cap_add") == 0)  g_tun.hard_speed_cap_add = fv;
            else if (strcmp(key, "night_darkness") == 0)        g_tun.hard_darkness = fv;
            else if (strcmp(key, "flashlight_drain") == 0)      g_tun.flash_drain = fv;
            else if (strcmp(key, "flashlight_charge") == 0)     g_tun.flash_charge = fv;
            else if (strcmp(key, "flashlight_flicker") == 0)    g_tun.flash_flicker = fv;
            else if (strcmp(key, "flashlight_min_bright") == 0) g_tun.flash_min_bright = fv;
            else if (strcmp(key, "glow_strength") == 0)         g_tun.hard_glow_strength = fv;
        }
    }
    fclose(f);
    TraceLog(LOG_INFO, "TUNABLES: loaded %s", path);
}
