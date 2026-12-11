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

static bool s_hard = false;        // current run is hard
static float s_charge = 100.0f;    // flashlight battery %
static float s_flicker = 0.0f;    // seconds of flicker left
static int s_shakes = 0;          // total shake presses (stats)

bool hard_mode(void) { return s_hard; }
float hard_glow(void) { return s_hard ? g_tun.hard_glow_strength : 0.0f; }
float hardflash_charge(void) { return s_charge; }
int  hardflash_shakes(void) { return s_shakes; }
bool hardflash_flickering(void) { return s_flicker > 0.0f; }

void hard_reset(bool hard)
{
    s_hard = hard;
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
    sfx_play("dry_fire", 0.35f, 0.7f);
}

// test hook: --hardtest injects presses without a real keyboard
void hard_test_press_shake(void) { if (s_hard) shake_press(); }

void hard_update(float dt)
{
    if (!s_hard) return;

    // battery drains, brightness floor keeps a dying ember of visibility
    s_charge = fmaxf(0.0f, s_charge - g_tun.flash_drain * dt);
    if (s_flicker > 0) s_flicker -= dt;

    // shake to recharge (rebindable, default T from settings.ini)
    if (IsKeyPressed((KeyboardKey)g_settings.key_shake) && !player_is_down())
        shake_press();
}

// current cone brightness 0..1 (flicker multiplies briefly)
float hardflash_brightness(void)
{
    if (!s_hard) return 1.0f;
    float b = clampf(s_charge / 100.0f, 0.0f, 1.0f);
    // ease: light fades progressively, but never below the configured floor
    b = g_tun.flash_min_bright + b * (1.0f - g_tun.flash_min_bright);
    if (s_flicker > 0)
        b *= 0.55f + 0.45f * sinf(s_flicker * 60.0f);   // rapid flicker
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

// ---------------------------------------------------------------------------
// Night rendering (called after EndMode3D): a radial darkness over the
// whole screen with a soft cone of light cut out in front of the camera.
// 2D-blended quads only - no shaders, friendly to weak GPUs.
// ---------------------------------------------------------------------------
static Vector2 world_to_screen(Vector3 p)
{
    Vector2 s = GetWorldToScreen(p, g_camera);
    return s;
}

void hard_draw_night(void)
{
    float dark = hard_darkness();
    if (dark <= 0.01f) return;

    int W = GetScreenWidth(), H = GetScreenHeight();

    // flashlight cone: from the screen centre (camera) toward the horizon
    float bright = hardflash_brightness();

    // 1) full-screen darkness ring: strongest at the screen edges,
    //    weaker near the centre (where the flashlight reaches)
    // Draw as a stack of expanding rectangles with additive alpha -
    // simple and cheap.
    unsigned char edge_a = (unsigned char)(255 * dark);
    Color night = { 8, 8, 14, edge_a };
    DrawRectangle(0, 0, W, H, night);

    // 2) carve the cone: a bright quad over the view direction, whose
    //    alpha is INVERSE of the light (drawn as a "hole" by blending a
    //    lighter overlay where the flashlight hits)
    // cone geometry: centre of the screen, widening downward-ish toward
    // where the camera looks
    Vector2 c = { (float)W / 2, (float)H / 2 };

    // Cone axis: straight down the view. GetWorldToScreen of a point
    // ahead lands at the screen centre, so build the axis from the
    // camera PITCH: looking down tilts the cone down, looking up tilts
    // it up. A point 10m ahead offset by the pitch angle gives the tip.
    Vector3 fwd3 = Vector3Normalize(Vector3Subtract(g_camera.target,
                                                     g_camera.position));
    Vector3 ahead = Vector3Add(g_camera.position,
                                Vector3Scale(fwd3, 10.0f));
    Vector2 tip = world_to_screen(ahead);
    // degenerate guard: the projection may collapse to the centre when
    // looking straight at the horizon - then simply aim the cone at the
    // horizon band below the crosshair
    if (fabsf(tip.x - c.x) < 1.0f && fabsf(tip.y - c.y) < 1.0f)
        tip = (Vector2){ c.x, c.y + H * 0.16f };
    // clamp the axis length: extreme pitches would stretch the cone
    // across the whole screen
    Vector2 axis = { tip.x - c.x, tip.y - c.y };
    float alen = sqrtf(axis.x * axis.x + axis.y * axis.y);
    if (alen > H * 0.6f)
    {
        axis.x *= (H * 0.6f) / alen;
        axis.y *= (H * 0.6f) / alen;
    }
    // perpendicular of the axis (cone widens sideways relative to it)
    Vector2 perp = { -axis.y, axis.x };
    float plen = sqrtf(perp.x * perp.x + perp.y * perp.y);
    if (plen < 0.001f) perp = (Vector2){ 1, 0 };
    else { perp.x /= plen; perp.y /= plen; }

    // triangle-fan cone: narrow at the muzzle, wide and dim far away
    int slices = 6;
    for (int i = 0; i < slices; i++)
    {
        float t0 = (float)i / slices, t1 = (float)(i + 1) / slices;
        float slice_bright = bright * (1.0f - t0) * (1.0f - 0.35f * dark);
        if (slice_bright < 0.01f) continue;

        float w0 = (0.05f + 0.42f * t0) * W;    // half-width at t0
        float w1 = (0.05f + 0.42f * t1) * W;    // half-width at t1
        Vector2 a0 = { c.x + axis.x * t0, c.y + axis.y * t0 };
        Vector2 a1 = { c.x + axis.x * t1, c.y + axis.y * t1 };
        Vector2 p0 = { a0.x - perp.x * w0, a0.y - perp.y * w0 };
        Vector2 p1 = { a0.x + perp.x * w0, a0.y + perp.y * w0 };
        Vector2 p2 = { a1.x + perp.x * w1, a1.y + perp.y * w1 };
        Vector2 p3 = { a1.x - perp.x * w1, a1.y - perp.y * w1 };

        // flashlight beam: warm light OVER the darkness, alpha falls off
        // with distance from the muzzle
        float a = clampf(slice_bright * 0.95f, 0.0f, 0.95f);
        Color lc = (Color){ (unsigned char)(255 * a),
                            (unsigned char)(240 * a),
                            (unsigned char)(205 * a),
                            (unsigned char)(255 * a) };
        DrawTriangle(p0, p1, p2, lc);
        DrawTriangle(p0, p2, p3, lc);
    }
}
