// hard.c - Snow Drop hard mode. When the run is HARD:
//   - zombies hit harder (hp mult) and walk a little faster (speed cap add)
//   - runners spawn from ROUND 1 (overrides the round-10 rule)
//   - it is night: heavy darkening + vignette; the flashlight cone in
//     front of the camera is the ONLY light
//   - the flashlight battery drains; SHAKING it (press the rebindable key,
//     default T) recharges it with a short flicker
//   - objectives (machines, box, drops, corpses) keep a faint glow
// The 30s run-end stats camera stays readable: the orbit view lifts the
// darkness a little so the battlefield and the card both read well.
#include "game.h"
#include "rlgl.h"

static bool s_on = true;
bool hardflash_on(void) { return s_on; }

static bool s_hard = false;        // current run is hard
static float s_charge = 100.0f;    // flashlight battery %
static float s_flicker = 0.0f;    // seconds of flicker left
static int s_shakes = 0;          // total shake presses (stats)

bool nightmare_mode(void) { return s_hard && g_settings.difficulty == NIGHTMARE; }

bool blizzard_outside(void)
{
    if (!nightmare_mode() || !g.map.outdoor || g_player.riding) return false;
    Vector3 p = g_player.pos;
    if (g.map.spawn_mode==SPAWN_GRAVES && fabsf(p.x)<5.3f && fabsf(p.z)<8.3f) return false;
    return p.x>=g.map.out_min.x && p.x<=g.map.out_max.x &&
           p.z>=g.map.out_min.z && p.z<=g.map.out_max.z;
}

bool hard_mode(void) { return s_hard; }
float hard_glow(void) { return s_hard ? g_tun.hard_glow_strength : 0.0f; }
float hardflash_charge(void) { return s_charge; }
int  hardflash_shakes(void) { return s_shakes; }
bool hardflash_flickering(void) { return s_flicker > 0.0f; }

void hard_reset(bool hard)
{
    s_hard = hard;
    s_on = true;
    s_charge = 100.0f;
    s_flicker = 0.0f;
    s_shakes = 0;
}

// zombies: harder in hard mode
float hard_zombie_hp_mult(void)
{
    return s_hard ? g_tun.hard_hp_mult : 1.0f;
}

float hard_zombie_speed_cap_add(void)
{
    return s_hard ? g_tun.hard_speed_cap_add : 0.0f;
}

// runners from round 1 in hard mode
int hard_runner_start_round(void)
{
    return s_hard ? 1 : g_tun.runner_start_round;
}

// one shake press (shared by the key handler and the self-test)
static void shake_press(void)
{
    s_charge = fminf(100.0f, s_charge + g_tun.flash_charge);
    s_flicker = g_tun.flash_flicker;
    s_shakes++;
    s_on = true;
    sfx_play("lamp_charge", .48f, 1);
}

// test hook: --hardtest injects presses without a real keyboard
void hard_test_press_shake(void) { if (s_hard) shake_press(); }

KeyboardKey hardflash_key(void)
{
    return g_settings.key_shake == KEY_L ? KEY_T : KEY_L;
}

void hardflash_toggle(void)
{
    if (!s_hard) return;
    s_on = !s_on;
    sfx_play("lamp_click",.55f,s_on ? 1.07f : .91f);
}

void hard_update(float dt)
{
    if (!s_hard) return;

    // battery drains, brightness floor keeps a dying ember of visibility
    if (game_pressed(hardflash_key()) && !player_is_down())
        hardflash_toggle();
    if (s_on) s_charge = fmaxf(0.0f, s_charge - g_tun.flash_drain * dt);
    if (s_flicker > 0) s_flicker -= dt;

    // shake to recharge (rebindable, default T from settings.ini)
    if (game_pressed((KeyboardKey)g_settings.key_shake) && !player_is_down())
        shake_press();
}

// current cone brightness 0..1 (flicker multiplies briefly)
float hardflash_brightness(void)
{
    if (!s_hard) return 1.0f;
    if (!s_on) return 0;
    float b = sqrtf(clampf(s_charge / 100.0f, 0.0f, 1.0f));
    // ease: light fades progressively, but never below the configured floor
    b = g_tun.flash_min_bright + b * (1.0f - g_tun.flash_min_bright);
    if (s_flicker > 0)
        b *= .87f + .13f * sinf(s_flicker * 38.0f);   // rapid flicker
    return clampf(b, g_tun.flash_min_bright, 1.0f);
}

// darkness amount for the night overlay (0 none .. 1 pitch)
float hard_darkness(void)
{
    if (!s_hard) return 0.0f;
    float d = g_tun.hard_darkness;
    // lift the darkness while the run-end stats camera orbits so the
    // battlefield (and the stats) stay readable
    if (g.state == GS_DEAD && g.stats_t < RUNEND_CAM_TIME)
        d *= 0.45f;
    return d;
}

// Colour and sampled depth are shared by all scene geometry. Draw the
// foreground and UI after compositing so walls never clip the hands.
static RenderTexture2D view;
static Shader lantern;
static int u_lens, u_lamp, u_depth, u_storm;
static bool failed;

void scene_target_free(void)
{
    if (view.id) UnloadRenderTexture(view);
    if (lantern.locs) UnloadShader(lantern);
    view = (RenderTexture2D){0};
    lantern = (Shader){0};
    failed = false;
}

bool scene_target_begin(void)
{
    if (failed) return false;
    int w = GetRenderWidth(), h = GetRenderHeight();
    if (w < 1 || h < 1) return false;
    if (view.id && (view.texture.width != w || view.texture.height != h))
        scene_target_free();
    if (!view.id)
    {
        view.id = rlLoadFramebuffer();
        if (!view.id) { failed = true; return false; }
        rlEnableFramebuffer(view.id);
        int fmt = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
        view.texture = (Texture){rlLoadTexture(NULL,w,h,fmt,1),w,h,1,fmt};
        view.depth = (Texture){rlLoadTextureDepth(w,h,false),w,h,1,19};
        rlFramebufferAttach(view.id,view.texture.id,RL_ATTACHMENT_COLOR_CHANNEL0,RL_ATTACHMENT_TEXTURE2D,0);
        rlFramebufferAttach(view.id,view.depth.id,RL_ATTACHMENT_DEPTH,RL_ATTACHMENT_TEXTURE2D,0);
        bool ready = rlFramebufferComplete(view.id);
        rlDisableFramebuffer();
        if (!ready) { scene_target_free(); failed = true; return false; }
        lantern = LoadShader(NULL,ASSETS_DIR "/shaders/lantern.fs");
        u_storm = GetShaderLocation(lantern,"storm");
        u_lens = GetShaderLocation(lantern,"lens");
        u_lamp = GetShaderLocation(lantern,"lamp");
        u_depth = GetShaderLocation(lantern,"depthMap");
    }
    BeginTextureMode(view);
    return true;
}

void scene_target_end(void)
{
    EndTextureMode();
    int w=view.texture.width,h=view.texture.height;
    bool night = hard_mode() && u_depth >= 0 && u_lens >= 0 && u_lamp >= 0;
    if (night)
    {
        Vector4 lens = {(float)w/h,tanf(g_camera.fovy*DEG2RAD*.5f),
                        (float)rlGetCullDistanceNear(),(float)rlGetCullDistanceFar()};
        Vector3 info = {hard_darkness(),hardflash_brightness(),
                        s_flicker>0 ? .032f*sinf(s_flicker*29.f) : 0};
        Vector3 storm = {nightmare_mode() ? NIGHT_VISIBILITY : 0, blizzard_outside() ? 1 : 0, g.time};
        BeginShaderMode(lantern);
        SetShaderValue(lantern,u_storm,&storm,SHADER_UNIFORM_VEC3);
        SetShaderValue(lantern,u_lens,&lens,SHADER_UNIFORM_VEC4);
        SetShaderValue(lantern,u_lamp,&info,SHADER_UNIFORM_VEC3);
        SetShaderValueTexture(lantern,u_depth,view.depth);
    }
    DrawTexturePro(view.texture,(Rectangle){0,0,w,-h},
                   (Rectangle){0,0,GetScreenWidth(),GetScreenHeight()},(Vector2){0},0,WHITE);
    if (night) EndShaderMode();
}
