// ============================================================================
//  Dead Arrival - a round-based survival FPS inspired by classic Nazi Zombies
//  Central header: shared types, constants and module interfaces.
//
//  Everything data-driven: maps, weapons, textures and sounds are loaded at
//  runtime from ./assets (see docs/MAP_FORMAT.md and docs/MODDING.md).
//
//  Engine: raylib 6.2 (https://www.raylib.com)
// ============================================================================
#ifndef GAME_H
#define GAME_H

#include "raylib.h"
#include "raymath.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

// ---------------------------------------------------------------------------
// Tiny INI reader (config.c) - shared by weapons.cfg and map loader
// ---------------------------------------------------------------------------
int  cfg_read(FILE *f, char *section, size_t sec_size,
              char *key, size_t key_size, char *value, size_t val_size);
int  cfg_floats(const char *v, float *out, int max);
bool cfg_bool(const char *v);

// ---------------------------------------------------------------------------
// Constants
// ---------------------------------------------------------------------------
#define APP_NAME             "Dead Arrival"
// no version numbers in development builds: only GitHub Releases carry versions
#define APP_VERSION          "dev"
#define APP_TAGLINE          "A round-based survival FPS"
#define ASSETS_DIR           "assets"

#define MAX_MAP_BOXES        512
#define MAX_BARRIERS         32
#define MAX_ROOMS            16
#define MAX_DOORS            8
#define MAX_PERKS            16
#define MAX_GRENADES         8
#define MAX_SPAWN_POINTS     64
#define MAX_WALLBUYS         32
#define MAX_MYSTERY_BOXES    8
#define MAX_ZOMBIES          48
#define MAX_PARTICLES        640
#define MAX_WEAPONS          40
#define MAX_NAME             64
#define MAX_TEXNAME          32
#define MAX_MAPS             32
#define MAX_SOUNDS           96

#define PLAYER_RADIUS        0.32f
#define PLAYER_HEIGHT        1.75f
#define PLAYER_EYE           1.62f
#define PLAYER_WALK_SPEED    3.6f
#define PLAYER_SPRINT_MULT   1.55f
#define STAMS_BONUS_PER_LEVEL 0.40f  // metres/sec before sprint and aim scaling
#define RUNNER_SPEED          4.60f  // beats even a double Stams walk
#define MIN_SPRINT_SPEED      5.10f  // keep an escape margin with heavy items
#define PLAYER_JUMP_SPEED    5.2f
#define PLAYER_GRAVITY       14.0f
#define PLAYER_STEP_HEIGHT   0.55f     // auto step-up (curbs, duckboards, mounds)
// Hit-based health: the player goes down after N zombie hits (see
// assets/game.cfg [health]); base count PLAYER_BASE_HITS is raised by the
// Bulwark Brew perk. No regen at all without Mend Tonic.
#define PLAYER_BASE_HITS     2

#define ZOMBIE_RADIUS        0.31f
#define ZOMBIE_HEIGHT        1.92f
#define ZOMBIE_JAW_HEIGHT    1.56f
#define RISE_SECONDS         1.8f
#define GRAVE_DEPTH          2.12f
#define ZOMBIE_STEP_HEIGHT   0.62f
#define ZOMBIE_GRAVITY       14.0f
#define ZOMBIE_ATTACK_RANGE  1.35f
#define ZOMBIE_ATTACK_CD     0.85f     // attack cooldown kept from the old model
#define ZOMBIE_TEARS_PER_S   0.75f     // boards torn per second at a barrier
#define BARRIER_MAX_BOARDS   6
// Height of each grip, matched to the blended TearLow and TearHigh poses.
static inline float board_height(int k) { return .29f + .283f*k; }
#define BARRIER_REPAIR_CD    0.55f
#define BARRIER_REPAIR_PTS   10

// Mystery box / Hexforge prices now live in assets/game.cfg (g_tun).
// Perk data lives in assets/perks.cfg (see perks.c).

// ---- grenades ----
#define GRENADE_START        2
#define GRENADE_MAX          4
#define GRENADE_COST         450       // wall-buy refill
#define GRENADE_FUSE         2.2f
#define GRENADE_RADIUS       5.0f
#define GRENADE_DAMAGE       1200.0f   // at the center, falls off to the edge
#define GRENADE_THROW_CD     0.6f

// economy values come from g_tun (points_per_hit()/points_per_kill())

#define KNIFE_RANGE          1.9f
#define KNIFE_DAMAGE         60
#define DRINK_TIME           1.65f
#define KNIFE_CD             0.6f

#define ROUND_BREAK_TIME     8.0f
#define ROUND_SPAWN_BASE     6
#define ROUND_SPAWN_PER_RND  3
#define ROUND_MAX_ACTIVE     24
#define ROUND_MAX_TO_SPAWN   60

#define HIT_HEAD_MULT_FALLBACK 2.5f

#define CAMERA_MIN_PITCH     (-1.45f)
#define CAMERA_MAX_PITCH     ( 1.45f)

#define WALLBUY_ICON_SIZE    0.9f

// ---------------------------------------------------------------------------
// Utility helpers
// ---------------------------------------------------------------------------
float clampf(float v, float lo, float hi);
float lerpf(float a, float b, float t);
float frand_range(float lo, float hi);        // random float in [lo,hi]
float v3_dist_xz(Vector3 a, Vector3 b);       // horizontal distance
float angle_lerp(float a, float b, float t);  // shortest-path yaw lerp

// bounded string copy (always NUL-terminated, no format-truncation noise)
// note: src must be a regular NUL-terminated C string (all callers pass one)
static inline void str_copy(char *dst, size_t dstlen, const char *src)
{
    if (dstlen == 0) return;
    size_t n = strlen(src);
    if (n >= dstlen) n = dstlen - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

// ---------------------------------------------------------------------------
// Settings (settings.ini, portable next to the game)
// ---------------------------------------------------------------------------
enum Difficulty { NORMAL, HARD, NIGHTMARE, DIFFICULTY_COUNT };
#define BLIZZARD_DENSITY  7200
#define NIGHT_VISIBILITY  9.0f
#define NIGHT_FIRST_RUNNERS  2
#define NIGHT_RUNNERS_PER_ROUND  2
#define NIGHT_SPAWN_CLEARANCE  6.0f

bool nightmare_mode(void);
bool blizzard_outside(void);
int nightmare_runners(int round);
bool nightmare_spawn_clear(Vector3 p);

enum InterfaceSize { UI_AUTO, UI_COMPACT, UI_CLASSIC, UI_SIZE_COUNT };

enum { SURVIVOR_COUNT = 5, WARDEN = SURVIVOR_COUNT - 1 };
const char *survivor_name(int index);
const char *survivor_role(int index);
const char *survivor_id(int index);

typedef enum {
    ACT_FORWARD, ACT_BACK, ACT_LEFT, ACT_RIGHT, ACT_SPRINT, ACT_JUMP, ACT_CROUCH, ACT_PRONE,
    ACT_FIRE, ACT_AIM, ACT_RELOAD, ACT_KNIFE, ACT_KNIFE_ALT, ACT_GRENADE, ACT_USE, ACT_USE_ALT,
    ACT_CYCLE, ACT_SLOT1, ACT_SLOT2, ACT_SLOT3, ACT_SLOT4, ACT_LIGHT, ACT_SHAKE, ACT_PAUSE,
    ACTION_COUNT
} Action;

typedef enum { STANDING, CROUCHED, PRONE } Stance;

typedef struct Settings {
    int   survivor;
    float sensitivity, aim_sensitivity;
    int binding[ACTION_COUNT];
    bool toggle_crouch, toggle_prone, toggle_aim;
    float fov;              // 60 .. 100
    bool  invert_y;
    float volume_master;    // 0..1
    float volume_sfx;       // 0..1
    int   width, height, window_mode, fps_cap;
    bool  vsync;
    int   interface_size;
    bool  show_fps;
    int   bodies;           // 0 none .. 6 Your High (persistent corpses)
    int   difficulty;       // enum Difficulty
    bool  snow;             // light snowfall on snow maps
} Settings;

#define MOUSE_BIND 512
void controls_defaults(Settings *s);
bool controls_read(Settings *s,const char *key,const char *value);
void controls_write(const Settings *s,FILE *f);
const char *action_label(Action action);
const char *binding_label(Action action);
bool binding_pressed(Action action);
bool binding_down(Action action);
void control_menu_open(void);
bool control_menu_update(void);
void control_menu_draw(void);

enum WindowMode { WINDOWED, BORDERLESS, FULLSCREEN };
typedef enum DisplayOption {
    DISPLAY_RESOLUTION, DISPLAY_MODE, DISPLAY_VSYNC, DISPLAY_CAP
} DisplayOption;
void display_defaults(Settings *s);
int display_cap_index(int cap);
void display_init(bool hidden);
void display_adjust(DisplayOption option,int dir);
const char *display_value(DisplayOption option);
float ui_scale_for(int width,int height,int size);
float ui_scale(void);
int ui_width(void);
int ui_height(void);
Vector2 ui_mouse(void);
void ui_begin(void);
void settings_load(Settings *s);
void settings_save(const Settings *s);

// ---------------------------------------------------------------------------
// Weapons (assets/weapons.cfg)
// ---------------------------------------------------------------------------
typedef enum {
    WCLASS_PISTOL = 0,
    WCLASS_SMG,
    WCLASS_RIFLE,
    WCLASS_AR,
    WCLASS_SHOTGUN,
    WCLASS_SNIPER,
    WCLASS_LMG,
    WCLASS_SPECIAL,
    WCLASS_COUNT
} WeaponClass;

typedef struct Handling {
    float up, side, growth, limit, recovery; // degrees, recovery in degrees/sec
} Handling;

typedef struct WeaponDef {
    char  id[MAX_NAME];
    char  name[48];
    char  sound[32];
    WeaponClass cls;
    float damage;           // per bullet / per pellet
    float head_mult;        // headshot multiplier
    int   mag;              // magazine size
    int   reserve;          // spare ammo on buy
    int   rpm;              // rounds per minute
    float reload_time;      // seconds
    float spread;           // base cone radians
    float ads_spread_mult;  // spread multiplier while aiming
    float recoil;           // legacy model animation strength
    Handling kick;
    float ads_zoom;         // fov while aiming (0 = no ads zoom)
    int   pellets;          // bullets per shot (shotguns)
    int   penetrate;        // zombies a bullet can pass through (1 = one body)
    int   is_auto;          // hold to fire
    float range;            // bullet max travel
    int   wallbuyable;      // can appear as a wall buy
    int   price;            // default wall price / ammo refill is half
    int   box_weight;       // mystery box weight (0 = never from box)
    int   start_weapon;     // player starts with this
    Color tint;             // viewmodel tint
    float vm_len;           // viewmodel length (m)
    float vm_barrel;        // barrel thickness
    bool dual;              // two mirrored pistols, alternating fire
    bool freeze;            // Coldner: bullets freeze zombies solid
    float move_mult;        // move speed while held (1 = no penalty)
} WeaponDef;

// Hexforge variants: rolled when packing a weapon; a repack rerolls
typedef enum {
    HEXVAR_NONE = -1,
    HEXVAR_FIRE = 0,      // Fire Breather: auto weapons only, flame cone + burn
    HEXVAR_WIRE,          // Dead Wire: shares damage through a horde cluster
    HEXVAR_GREED,         // Greedy Devil: points per shot, hit or miss
    HEXVAR_COUNT
} HexVariant;

const char *hexforge_variant_name(int variant);   // "" when none
Color hexforge_variant_color(int variant);        // HUD glow colour

typedef struct WeaponSlot {
    int   def;              // index into weapon defs, -1 = empty
    int   ammo;             // in magazine
    int   reserve;          // spare
    float cooldown;         // time until next shot
    float bloom, settle;    // accumulated extra cone angle, seconds before recovery
    int reload_start, reload_count; // plan at the start of this animation
    float reload_duration;
    float reload_t;         // >0 while reloading
    float switch_t;         // raise/lower animation timer
    bool  upgraded;         // Hexforged
    int   variant;          // HexVariant (-1 = none)
} WeaponSlot;

int  weapons_load(const char *path);                  // returns count
int  weapons_find(const char *id);                    // index or -1
const WeaponDef *weapons_get(int idx);
int  weapons_random_box_pick(void);                   // weighted mystery box roll
void weapons_log_summary(void);

// ---------------------------------------------------------------------------
// Core gameplay tunables (assets/game.cfg, loaded by tunables_load)
// ---------------------------------------------------------------------------
typedef struct GameTunables {
    // [economy]
    int   pts_per_hit;
    int   pts_per_kill;
    // [health]
    int   hits_to_down;
    float hurt_flash_time;
    // [mystery_box]
    int   box_cost;
    float box_roll_time;
    float box_offer_time;
    int   box_move_uses_min;
    int   box_move_uses_max;
    int   firesale_cost;
    float firesale_time;
    float lucky_shift;           // Lucky Time single weight shift
    float lucky_shift_double;    // Lucky Time double weight shift
    // [hexforge]
    int   hexforge_cost;
    float hex_damage_mult;
    int   hex_mag_bonus_div;
    float hex_reserve_mult;
    float hex_rpm_mult;
    float hex_reload_mult;
    float fire_burn_dps;
    float fire_burn_time;
    float fire_cone_range;
    float fire_cone_angle;
    float deadwire_radius;
    float deadwire_share;
    int   greedy_pts_per_shot;
    // [runners]
    int   runner_start_round;
    float runner_chance_base;
    float runner_chance_per_round;
    float runner_chance_max;
    // [perks] single/double values (index 0 = single, 1 = double)
    int   bulwark_hits[2];
    float quickfizz_reload[2];
    float twintrigger_rpm[2];
    float mend_delay[2];
    float mend_regen_time;
    int   pointcrater_hit_single;
    int   pointcrater_kill_single;
    float secondwind_collapse_time;
    int   hoarder_slots[2];
    float hawkeye_head[2];
    float hawkeye_spread[2];
    // [powerups]
    float powerup_drop_chance;
    float instakill_time;
    int   powerup_weight_instakill;
    int   powerup_weight_maxammo;
    int   powerup_weight_firesale;
    // [bodies]
    int   bodies_default_level;
    // [hard]
    float hard_hp_mult;
    float hard_speed_cap_add;
    float hard_darkness;
    float flash_drain;
    float flash_charge;
    float flash_flicker;
    float flash_min_bright;
    float hard_glow_strength;
} GameTunables;

bool hard_mode(void);               // current run uses hard mode
float hard_glow(void);              // objective glow strength multiplier
void hard_reset(bool hard);         // start of run
void hard_update(float dt);
float hard_zombie_hp_mult(void);
float hard_zombie_speed_cap_add(void);
int   hard_runner_start_round(void);
float hardflash_charge(void);       // 0..100 battery
float hardflash_brightness(void);   // cone brightness incl. floor/flicker
bool  hardflash_flickering(void);
int   hardflash_shakes(void);
float hard_darkness(void);          // night overlay strength
bool hardflash_on(void);
void hardflash_toggle(void);
bool scene_target_begin(void);
void scene_target_end(void);
void scene_target_free(void);
void hard_test_press_shake(void);   // --hardtest shake injection

extern GameTunables g_tun;
void tunables_load(const char *path);

// ---------------------------------------------------------------------------
// Perks (config-driven, assets/perks.cfg; see perks.c)
// ---------------------------------------------------------------------------
#define MAX_PERK_TYPES       16

typedef struct PerkDef {
    char  id[MAX_NAME];       // machine id used by maps ("bulwark", ...)
    char  name[48];           // display name
    char  desc_single[96];
    char  desc_double[96];
    char  tex[MAX_TEXNAME];   // texture in assets/textures (no extension)
    Color glow;               // machine wire glow colour
    int   price;              // single price (upgrade price = x2, see perks.c)
} PerkDef;

int  perks_load(const char *path);                     // returns count
int  perks_find(const char *id);                       // index or -1
const PerkDef *perks_get(int idx);
Texture2D *perk_badge(int idx);
int  perk_upgrade_cost(const PerkDef *p);               // double-buy price
bool perk_owned(int idx);                              // owns at least single
bool perk_owned_double(int idx);                        // owns the upgrade
int  player_perk_level(int idx);                       // 0 / 1 / 2
void player_perk_grant(int idx);                       // buy -> upgrade
void player_perks_clear(void);

// well-known perk ids (resolved by perks_load; -1 if absent from the cfg)
extern int PK_MEND, PK_TWIN, PK_QUICKS, PK_BULWARK, PK_STAMS,
           PK_CRATER, PK_LUCKY, PK_WIND, PK_HOARDER, PK_HAWKEYE;

// ---------------------------------------------------------------------------
// Map (assets/maps/*.map)
// ---------------------------------------------------------------------------
typedef enum {
    SPAWN_BARRIERS = 0,    // classic boarded windows (theater)
    SPAWN_GRAVES,          // rise from grave mounds (cemetery)
    SPAWN_DROP             // fall in from above (trenches)
} SpawnMode;

typedef struct MapBox {
    Vector3 pos;           // center of the box
    Vector3 size;          // full size (w, h, d)
    char    tex[MAX_TEXNAME];
} MapBox;

typedef struct Barrier {
    Vector3 pos;           // center of the opening
    Vector2 size;          // opening size (w, d) - height is fixed ~2.1
    int     face;          // 0=+Z 1=-Z 2=+X 3=-X (side zombies come from)
    int     boards;        // 0..BARRIER_MAX_BOARDS
    float   tear_accum;    // accumulated tear progress
    float   repair_cd;
    float   split_time;    // remaining flight time for a broken plank
    float   split_y;
    int     used;          // spawn bookkeeping
    int     room;          // room index this barrier belongs to (-1 = any)
} Barrier;

typedef struct SpawnPoint { Vector3 pos; int used; } SpawnPoint;

typedef struct WallBuy {
    Vector3 pos;           // where the chalk outline is drawn
    int     face;          // 0=+Z 1=-Z 2=+X 3=-X (normal of the wall)
    int     weapon;        // weapon def index
    int     price;         // overrides weapon default if > 0
} WallBuy;

typedef struct MysteryBoxLoc { Vector3 pos; } MysteryBoxLoc;

// named rectangular area of the map (rooms drive zombie spawning: barriers
// in the room the player currently stands in are preferred spawn points)
typedef struct Room {
    char    name[24];
    Vector3 min, max;
    bool    visited;          // set once the player has been inside
} Room;

// buyable door: blocks the opening until bought with F
typedef struct Door {
    Vector3 pos;             // center of the opening
    int     face;            // 0=+Z 1=-Z 2=+X 3=-X (outward normal)
    float   width;           // opening width along the wall
    int     cost;
    bool    open;
} Door;

// perk vending machines (type = perk def index from perks.cfg)
typedef struct PerkMachine { Vector3 pos; int type; } PerkMachine;

typedef struct Grenade {
    bool    active;
    Vector3 pos, vel;
    float   fuse;            // seconds until detonation
    bool    on_ground;
} Grenade;

#define WALLBUY_GRENADES   (-2)  // special wallbuy: grenade refill

#define MAX_LAMPS 32
typedef struct GameMap {
    char  file[MAX_NAME];
    char  name[48];
    char  desc[128];
    char  author[32];
    SpawnMode spawn_mode;
    Color ambient;         // texture tint (scene lighting mood)
    Color sky;             // clear color
    Vector3 player_spawn;
    float player_yaw;      // degrees

    MapBox boxes[MAX_MAP_BOXES];        int box_count;
    Barrier barriers[MAX_BARRIERS];     int barrier_count;
    SpawnPoint spawns[MAX_SPAWN_POINTS]; int spawn_count;
    WallBuy wallbuys[MAX_WALLBUYS];     int wallbuy_count;
    MysteryBoxLoc mboxes[MAX_MYSTERY_BOXES]; int mbox_count;
    Room rooms[MAX_ROOMS];              int room_count;
    Door doors[MAX_DOORS];              int door_count;
    PerkMachine perks[MAX_PERKS];       int perk_count;
    bool has_pap;                       // Hexforge machine present
    Vector3 pap_pos;

    bool  snow;                         // light snowfall on this map

    Vector4 lamps[MAX_LAMPS];           // center, falloff radius
    Vector4 lamp_rgb[MAX_LAMPS];
    int lamp_count;
    bool  outdoor;                      // map has an open sky area
    Vector3 out_min, out_max;           // the outdoor bounds (sky band)

    // Frozen Railroad train event: a subway train periodically thunders
    // along the tracks, killing every zombie on them (and the player!)
    bool  has_train;
    float train_z0, train_z1;           // track lane the train sweeps
    float train_period;                // seconds between passes
    float train_speed;                 // m/s

    // boarding ride: "ride_train = ax az bx bz period wait" - a train
    // that stops at station A (a), waits, then rides to station B (b)
    bool  has_ride;
    Vector3 ride_a, ride_b, ride_c;             // station stop points (x, 0, z)
    bool junction;                     // split service to two terminal lines
    float ride_period;                  // seconds between arrivals
    float ride_wait;                    // boarding window at the station
    int   ride_zone_a, ride_zone_b;     // room indices of each station

    // track capture lanes: "track = x0 z0 x1 z1" areas. Standing on one
    // starts the on-the-rails capture (frozen, HUD hidden, train hit)
    float tracks[4][4];                 // x0 z0 x1 z1 per lane
    int   track_count;
    float track_ceiling[4];  // highest foot position affected by each lane

    // runtime mesh cache (one mesh per box, tiled UVs)
    Mesh  meshes[MAX_MAP_BOXES];
    bool  mesh_built;
} GameMap;

bool map_load(GameMap *m, const char *path);
void map_unload(GameMap *m);
void map_build_meshes(GameMap *m);
int  map_list_dir(char out[][MAX_NAME], int max);     // scans assets/maps/*.map
void map_peek(const char *file, char *name, int name_len, char *desc, int desc_len);
int  map_room_of(const GameMap *m, Vector3 p);        // room index or -1

// collision helpers
int map_solid_count(const GameMap *m);
bool map_solid(const GameMap *m, int index, BoundingBox *out);
bool map_move_aabb(GameMap *m, Vector3 *pos, Vector3 *vel, float dt,
                   float radius, float height, float step_height, bool *on_ground);
bool map_body_fits(GameMap *m, Vector3 pos, float radius, float height);
RayCollision map_raycast_solid(GameMap *m, Ray ray, float max_dist, int *solid);
RayCollision map_raycast(GameMap *m, Ray ray, float max_dist);
Vector3 map_box_center(const MapBox *b);
BoundingBox barrier_bb(const Barrier *b);
BoundingBox door_bb(const Door *d);
Vector3 barrier_outward(const Barrier *b);

// ---------------------------------------------------------------------------
// Assets: textures & sounds loaded by name from ./assets
// ---------------------------------------------------------------------------
typedef struct AssetBank {
    Texture2D textures[MAX_SOUNDS];
    char      tex_names[MAX_SOUNDS][MAX_TEXNAME];
    int       tex_count;
    Sound     sounds[MAX_SOUNDS];
    char      snd_names[MAX_SOUNDS][MAX_TEXNAME];
    int       snd_count;
    Music     menu_music;
    bool      has_menu_music;
    // fallbacks
    Texture2D tex_fallback;
} AssetBank;

void assets_load_all(void);          // scans assets/textures + assets/sounds
void assets_unload_all(void);
Texture2D *assets_tex(const char *name);   // never NULL (fallback texture)
Sound *assets_sound(const char *name);
void dialogue_preview(int index);
void dialogue_start(void);
void dialogue_end(void);
void dialogue_pickup(int def_idx, bool from_box);
void dialogue_update(float dt);
const char *dialogue_caption(void);
void sfx_play(const char *name, float volume, float pitch);
void sfx_play_at(const char *name, Vector3 at, float base_vol);
void assets_wind(bool outside);
void assets_menu_music(bool play);
void assets_menu_music_update(void);

// ---------------------------------------------------------------------------
// Zombies
// ---------------------------------------------------------------------------
typedef enum {
    ZSTATE_INACTIVE = 0,
    ZSTATE_AT_BARRIER,    // tearing boards (theater)
    ZSTATE_RISING,        // climbing out of a grave (cemetery)
    ZSTATE_FALLING,       // dropping in from above (trenches)
    ZSTATE_CHASE,
    ZSTATE_ATTACK,
    ZSTATE_DYING
} ZombieState;

// These bit values also identify the five removable groups in yard17.vs.
enum {
    LOST_ARM_R=1, LOST_ARM_L=2, LOST_LEG_R=4, LOST_LEG_L=8, LOST_HEAD=16,
    BOTH_ARMS=LOST_ARM_R|LOST_ARM_L, BOTH_LEGS=LOST_LEG_R|LOST_LEG_L
};
#define MAX_WOUNDS 6
typedef struct DamageSkin {
    int missing, count, next;
    Vector3 impact[MAX_WOUNDS], direction[MAX_WOUNDS]; // bind space
} DamageSkin;

typedef struct Zombie {
    bool   active;
    ZombieState state;
    Vector3 pos;           // feet position
    Vector3 vel;
    float  yaw;            // facing
    float  hp, maxhp;
    float  speed;          // uninjured stride speed
    DamageSkin skin;
    float  limb_damage[4];
    float  flinch, flinch_side;
    float  collapse;       // blend from upright to prone
    float  state_t;        // time in current state
    float  anim_t;
    float  grave_y;        // target foot height during emergence
    float  attack_cd;
    float  hit_flash;
    int    at_barrier;     // barrier index or -1
    bool   runner;
    int    outfit;      // shared rig, four workwear variants
    // Hexforge Fire Breather: burning damage over time
    float  burn_t;         // >0 while burning
    float  burn_tick;      // DoT accumulator

    // Coldner: frozen then slowed; tint fades as it thaws
    float  frozen_t;       // >0 while frozen solid
    float  slow_t;         // >0 while slowed below walker speed

    // steering / anti-stuck (nav-guided chase)
    Vector3 last_pos;      // where we were last frame (stuck detection)
    float  isolated_t;
    float  stuck_t;        // seconds without making progress
    float  detour_t;       // >0 while taking a detour
    float  detour_x, detour_z;
    bool   detour_slide;   // detour is a wall-slide (full override), not a
                           // random unstick lunge
    bool   nav_have;       // last nav steering direction is valid
    float  nav_dx, nav_dz; // last nav steering direction (hysteresis: a
                           // reversing flow field at a ledge edge would
                           // otherwise pin the zombie in place)
} Zombie;

static inline bool zombie_crawls(const Zombie *z)
{
    return (z->skin.missing & BOTH_LEGS)==BOTH_LEGS;
}

static inline float zombie_height(const Zombie *z)
{
    return lerpf(ZOMBIE_HEIGHT,.72f,z->collapse);
}

float zombie_speed(const Zombie *z);
void crowd_block_player(const Zombie *actors, Vector3 before);
void crowd_resolve(Zombie *actors);
void zombies_block_player(Vector3 before);
void zombies_reset(void);
void zombies_update_round(float dt);            // spawning + round flow
void zombies_update(float dt, bool player_alive);
void zombies_draw(void);
void zombie_model_load(void);
void zombie_model_unload(void);
bool zombie_model_draw(const Zombie *z, Color tint);
Zombie *zombies_spawn(int barrier_or_spawn_idx, bool at_barrier);
int  zombies_alive_count(void);
int zombies_runner_count(void);
bool corpses_test(void);
int regression_night(void);
int  zombies_pending_count(void);
int  zombies_total_spawned(void);
bool zombies_slot_pos(int slot, Vector3 *out);  // pathtest per-slot query
bool zombies_slot_debug(int slot, Vector3 *out, int *state, float *stuck_t,
                        float *detour_t);
bool zombies_nearest(Vector3 to, Vector3 *out);   // nearest live zombie center
// hitscan query: returns zombie hit info, fills hit_zombie + headshot flag
typedef struct ZombieHit { int index; float dist; bool head; int joint; } ZombieHit;
bool zombie_trace(const Zombie *z, Ray ray, float limit, ZombieHit *hit);
void zombies_shot(ZombieHit hit, float damage, Ray ray, bool shotgun, int *killed);
int  zombies_raycast(Ray ray, float max_dist, ZombieHit *out, int max_out);
void zombies_damage(int index, float dmg, Vector3 at, bool headshot,
                    int *killed_out, Vector3 *kill_pos);

// ---------------------------------------------------------------------------
// Navigation (nav.c): walkability grid + BFS flow field for zombie AI
// ---------------------------------------------------------------------------
bool body_line_clear(const GameMap *m, Vector3 from, Vector3 to);
void nav_build(const GameMap *m);                 // after map_load
void nav_unload(void);
void nav_update(const GameMap *m, Vector3 player_pos, float dt);  // 1x/frame
bool nav_field_ready(void);
bool nav_connected(Vector3 feet);
bool nav_entry(Vector3 feet, bool drop);
bool nav_steer(const GameMap *m, Vector3 pos, Vector3 *out_target);
bool nav_reachable(const GameMap *m, Vector3 from, Vector3 to);  // reachability
void nav_debug_dump(void);                        // --navdump (ASCII field)
void nav_debug_cell(float x, float z);                 // --navcell (levels+dist)

// ---------------------------------------------------------------------------
// Player
// ---------------------------------------------------------------------------
#define MAX_WEAPON_SLOTS     4

typedef struct Player {
    Stance stance;
    bool aim_latched;
    float aim_blend;
    float eye_from, stance_time, stance_duration, lean;
    float blocked_t;
    Vector3 pos;           // feet position
    Vector3 vel;
    float   yaw, pitch;    // radians
    bool    on_ground;
    // hit-based health: hits_taken counts toward player_hits_to_down();
    // hp stays as a 0..100 style value ONLY for the HUD blood vignette
    int     hits_taken;
    int     hp;            // derived display value (100 = untouched)
    float   hurt_t;        // >0 while screen blood visible
    float   regen_t;       // seconds since last hit (Mend Tonic countdown)
    bool    regen_active;   // Mend Tonic regen in progress
    int     points;
    int     kills, hits, headshots;
    int     max_points;    // highest points held this run
    WeaponSlot slots[MAX_WEAPON_SLOTS];
    int     cur_slot;
    int     slot_count;    // 2 base; 3/4 with Hoarder's Hooch
    float   step_distance;
    int     footstep;
    float   bob_t;
    float   recoil;        // viewmodel pushback
    Vector2 kick;          // horizontal and vertical aim deflection in degrees
    float   kick_recovery, kick_delay;
    float   drink_t;
    int     drink_type, drink_machine;
    float   knife_t;
    float   interact_cd;
    bool   sprinting;
    bool    ads;           // aiming down sights
    float   dead_t;
    int     perk_level[MAX_PERK_TYPES];   // 0 none / 1 single / 2 double
    int     grenades;      // throwable grenades left
    float   grenade_cd;
    // Second Wind: collapse instead of going down
    float   collapse_t;    // >0 while collapsed
    bool    collapsed;

    // on-the-rails capture (Frozen Railroad): standing on a track lane
    float   rails_t;       // >0 while captured (grows to RAILS_TIME)

    // boarding ride: riding the train between stations
    bool    riding;        // on the train (zombies chase it, never catch it)
} Player;

// boarding ride (world.c)
bool ride_train_at_station(void);        // train waiting at station A
Vector3 ride_board_pos(void);           // where to stand to board
bool player_try_board(void);            // [F] while the train waits
float ride_speed_now(void);             // for zombie chase targeting
bool player_riding_train(void);
void ride_reset(void);
void ride_update(float dt);
void ride_draw(void);
void ride_hud(void);
const char *ride_destination(void);
void winter_reset(void);             // Snow Drop winter theme state
void winter_update(float dt);


#define RAILS_TIME        10.0f    // seconds until the express hits
float player_rails_capture(void);   // >0 while on the rails (1..0)
void player_rails_force_end(void);  // the train hit: end the run
bool player_on_rails(void);

// hit-based health helpers (player.c)
void player_go_down(void);             // down or Second Wind collapse
int  player_hits_to_down(void);       // base 2, Bulwark Brew raises to 4/6
void player_damage_hit(void);         // one zombie hit (attack cooldown is in zombies.c)
bool player_is_down(void);
int  points_per_hit(void);            // Point Crater aware
int  points_per_kill(void);
float player_move_speed(bool sprint);
float player_height(void);
float player_radius(void);
float player_eye(void);
bool player_set_stance(Stance stance);
float player_sprint_speed(void);     // Stams aware (walk * mult, or Stams value)
void player_secondwind_update(float dt);  // collapse countdown + revive

void player_reset(Vector3 spawn, float yaw);
void player_update(float dt, bool input_enabled);
void player_draw_viewmodel(float dt);
int  player_give_weapon(int def_idx, bool from_box);
int  player_ammo_refill(int def_idx);
bool player_try_spend(int amount);
void player_fire_current(void);
typedef struct ReloadPose {
    Vector3 shift, offset;
    float weight, roll, yaw, pitch, twist, away, pulse;
    bool detached, carry;
    Color glow;
} ReloadPose;
ReloadPose reload_pose(const WeaponSlot *s);
float reload_progress(const WeaponSlot *s);
float reload_seat(const WeaponSlot *s,int index);
bool reload_individual(const WeaponSlot *s);
void reload_cancel(WeaponSlot *s);
void reload_update(WeaponSlot *s, float dt);
void reload_drops_reset(void);
void reload_drops_update(float dt);
void reload_drops_draw(void);
void player_reload_current(void);
void player_switch_slot(int slot);
void player_knife(void);
const char *player_interact_prompt(void);       // "" if nothing in range
void player_try_interact(void);
void player_throw_grenade(void);
void player_update_grenades(float dt);
void player_draw_grenades(void);
void player_reset_grenades(void);
int  player_max_hp(void);             // hits_to_down, for the HUD ratio
int  weapon_mag_size(const WeaponSlot *s);
float weapon_damage(const WeaponSlot *s);
float weapon_head_damage(const WeaponSlot *s);   // headshot damage (Hawkeye)
float weapon_reload_time(const WeaponSlot *s);
float weapon_cooldown_time(const WeaponSlot *s);
float weapon_spread(const WeaponSlot *s);        // Hawkeye tightens
const char *weapon_display_name(const WeaponSlot *s, char *buf, int buflen);
void game_explode_at(Vector3 pos);              // grenade detonation (AoE)
void zombies_apply_explosion(Vector3 pos, float radius, float max_damage);
void zombies_apply_deadwire(Vector3 at, float hit_dmg);   // Hexforge: Dead Wire
void zombies_apply_firecone(Vector3 from, Vector3 dir);   // Hexforge: Fire Breather
#define COLDNER_RADIUS 1.65f
void particles_frost(Vector3 center, int count);
void zombies_apply_freeze(int idx);                        // Coldner
int  zombies_train_sweep(float z0, float z1, float nose_x, float tail_x);

// ---------------------------------------------------------------------------
// Particles
// ---------------------------------------------------------------------------
typedef enum {
    P_BLOOD = 0,
    P_SHARD,
    P_MIST,
    P_SPARK,
    P_TRACER,
    P_MUZZLE,
    P_DEBRIS
} ParticleKind;

typedef struct Particle {
    bool  active;
    ParticleKind kind;
    Vector3 pos, vel, prev;
    float  life, max_life;
    float  size;
    Color  color;
} Particle;

void particles_reset(void);
void particles_update(float dt);
void particles_draw(void);
void particles_spawn_blood(Vector3 at, int n);
void particles_head_burst(Vector3 center, Vector3 direction);
void bullet_mark(RayCollision hit, int solid);
void particles_spawn_sparks(Vector3 at, int n);
void particles_spawn_tracer(Vector3 from, Vector3 to);
void particles_spawn_muzzle(Vector3 at);
void particles_spawn_debris(Vector3 at, int n);

// ---------------------------------------------------------------------------
// World rendering (boxes, barriers, buys, mystery boxes, sky)
// ---------------------------------------------------------------------------
void scenery_load(const GameMap *m);
void scenery_unload(void);
void scenery_draw(const GameMap *m, Material surface, Mesh cube);
void world_init(void);
void world_reset_boxes(void);       // random mystery box start location
void train_reset(void);             // Frozen Railroad event state
void train_update(float dt, const GameMap *m);
void train_draw(const GameMap *m);
void rails_train_strike(void);          // launch the on-the-rails express
void rails_strike_update(float dt, const GameMap *m);
void rails_strike_draw(const GameMap *m);
int  hexforge_roll_variant(bool is_auto);   // Hexforge variant roll

// corpses (corpses.c) - "Bodies" setting: persistent dead zombies
void corpses_reset(void);
void corpses_add(const Zombie *z);
void corpses_update(float dt);
void corpses_draw(void);
int  corpses_count(void);
void corpses_set_level(int level);   // 0 fall only .. 6 longest retention
int  corpses_level(void);

// power-up drops (powerups.c)
typedef enum { PU_INSTAKILL, PU_MAXAMMO, PU_FIRE_SALE, PU_COUNT } PowerupKind;
void powerups_reset(void);
void powerups_maybe_drop(Vector3 at);   // called on zombie death
void powerups_update(float dt);
void powerups_draw(void);
const char *powerup_name(int kind);
Color powerup_color(int kind);
bool instakill_active(void);   // Hexforge variant roll
void world_unload(void);
void world_draw(const GameMap *m);
void world_update(float dt);

// mystery box state machine
typedef struct MysteryBoxState {
    float roll_t;          // >0 while rolling
    float offer_t;         // >0 while weapon on offer
    int   offer_weapon;
    float lid_angle;
    bool  active;           // box currently at this location
    int   uses;             // rolls since it arrived here
    int   move_after;       // rolls before it moves (random, from g_tun)
} MysteryBoxState;

extern MysteryBoxState g_mbox[MAX_MYSTERY_BOXES];
int  box_cost_now(void);
void box_start_roll(int idx);
bool box_nearest(float max_dist, int *out_idx, Vector3 *out_pos);
bool firesale_active(void);
float firesale_time_left(void);
void firesale_start(void);
void firesale_update(float dt);

// ---------------------------------------------------------------------------
// UI & game flow
// ---------------------------------------------------------------------------
typedef enum {
    GS_SPLASH = 0,
    GS_MENU,
    GS_MAPSELECT,
    GS_SURVIVOR,
    GS_DIFFICULTY,      // Snow Drop: Normal / Hard before a run
    GS_SETTINGS,
    GS_CONTROLS,
    GS_EXTRAS,
    GS_PLAYING,
    GS_PAUSED,
    GS_DEAD
} GameState;

typedef struct MapEntry {
    char file[MAX_NAME], name[48], desc[128];
    int best[DIFFICULTY_COUNT];
    Texture2D preview;
} MapEntry;

typedef struct Game {
    GameState state;
    GameMap   map;
    bool      map_loaded;
    char      cur_map_file[MAX_NAME];

    int   round;
    float round_break_t;   // >0 during the pause between rounds
    bool  round_active;

    MapEntry map_entries[MAX_MAPS];
    int      map_count;
    int      map_selected;

    int   best_round;      // overall, across all maps and modes
    bool  new_best;
    float frame_time;
    float time;            // total elapsed
    bool  autotest;
    bool  nav_probe;       // measure AI travel without ending the simulation
    bool  pathtest;        // --pathtest: stationary player, reachability run
    bool  want_quit;

    // run-end stats camera: after death the camera orbits the battlefield
    // for RUNEND_CAM_TIME seconds while the stats stay readable
    float stats_t;         // time since the run ended
    bool  restart_available;
} Game;

#define RUNEND_CAM_TIME   30.0f
bool game_restart_map(void);            // Ctrl+R during the run-end camera

extern Game g;
extern Player g_player;
extern Settings g_settings;
extern Camera3D g_camera;

int ui_settings_test(void);
bool regression_handling(void);
bool ui_pause_test(void);
void ui_update(void);
void ui_survivors(int index);
void crew_load(void);
void crew_unload(void);
int crew_count(void);
int crew_profile(int index);
bool crew_sight_test(const WeaponSlot *slot);
int armory_capture(const char *id,const char *path,int loaded);
bool crew_ready(void);
void crew_train(Vector3 pos,float yaw,float opened);
void crew_dispense(void);
void crew_draw_body(void);
Vector3 crew_muzzle(const WeaponSlot *s,bool left);
Vector3 crew_part_origin(const WeaponSlot *s, bool left);
void crew_draw_drop(int idx,Vector3 position,float spin,float alpha);
bool crew_hands(int idx, float dt);
void crew_offer(int idx,Vector3 position,float width);
void crew_pickup(PowerupKind kind,Vector3 pos,float age,float alpha);
void crew_gallery_select(int index);
void crew_gallery_update(void);
void crew_gallery_draw(void);
void crew_preview(int survivor, float yaw);
void ui_load(void);
void ui_unload(void);
void ui_draw(void);
void ui_draw_hud(void);
void ui_point_popup(Vector3 world_pos, int amount);

// game flow helpers (main.c)
void game_start_map(const char *file);
void game_end_to_menu(void);
typedef struct GameInput {
    bool pressed[ACTION_COUNT];
    bool sprint, aim, fire, clicked, crouch, prone;
    float forward, strafe;
    Vector2 look;
} GameInput;
extern GameInput controls;
bool game_pressed(Action action);
void simulation_reset(void);
void simulation_sample(void);
void simulation_advance(double dt);
void game_update_playing(float dt);
void game_draw_playing(void);
const char *game_asset_path(char *out, int outlen, const char *fmt, ...);

// zombie economy tuning (zombies.c)
int  round_zombie_count(int round);
float round_zombie_hp(int round);
float round_zombie_speed(int round, bool *runner);
float round_spawn_interval(int round);

#endif // GAME_H

// util.c extras
int clampi(int v, int lo, int hi);
