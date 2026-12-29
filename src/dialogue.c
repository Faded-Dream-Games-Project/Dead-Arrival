#include "game.h"

// Two transmissions per run, with captions even when audio is unavailable.
typedef struct {
    const char *map, *clip[2], *caption[2];
} Contact;
static const Contact contacts[] = {
    {"cemetery.map", {"radio_cemetery_0", "radio_cemetery_1"},
     {"Silas Bell   /   I took the rope off that bell last winter. Tell me you heard it too.",
      "Silas Bell   /   The crypt gate's shaking. Keep an eye on those stairs."}},
    {"theater.map", {"radio_theater_0", "radio_theater_1"},
     {"Nell Ward   /   I'm up in the booth. Every seat was empty when I started the reel.",
      "Nell Ward   /   I killed the projector. Those shadows are still moving."}},
    {"trenches.map", {"radio_trenches_0", "radio_trenches_1"},
     {"Otis Reed   /   Relay seven here. Someone's tapping out my name on a dead wire.",
      "Otis Reed   /   Three short taps. That's our signal. How do they know it?"}},
    {"frozen_railroad.map", {"radio_frozen_railroad_0", "radio_frozen_railroad_1"},
     {"Vera Pike   /   North Junction dispatch. I sent that train out empty. Stand clear.",
      "Vera Pike   /   I just got a call from the cab. That train has no driver."}},
};

// The four featured pickups each alternate between two readings.
enum {
    DECIMATOR1, DECIMATOR2, PISTOL1, PISTOL2, DUAL1, DUAL2, PPSH1, PPSH2,
    PYTHON, SMG, RIFLE, SHOTGUN, SNIPER, LMG, SPECIAL, AR, TAKE_COUNT
};
static const char *suffix[TAKE_COUNT] = {
    "decimator1", "decimator2", "pistol1", "pistol2", "dual1", "dual2", "ppsh1", "ppsh2",
    "python", "smg", "rifle", "shotgun", "sniper", "lmg", "special", "ar"
};

typedef struct {
    const char *id, *name, *role, *line[TAKE_COUNT];
} Survivor;

static const Survivor cast[SURVIVOR_COUNT] = {
    { "mack", "Mack Doyle", "Demolition foreman", {
        [DECIMATOR1] = "Decimator three thousand? What kind of name for a gun is that?",
        [DECIMATOR2] = "Decimator, huh? Let's see what you do to a wall.",
        [PISTOL1] = "I swear this box hates me.",
        [PISTOL2] = "Useless garbage!",
        [DUAL1] = "At least it's something.",
        [DUAL2] = "Two of 'em? Now you're apologizing.",
        [PPSH1] = "Oh, hell yeah! Zombies, time to die!",
        [PPSH2] = "Look at that drum! Who wants the first dance?",
        [PYTHON] = "Now that's a proper hand cannon.",
        [SMG] = "Let's make some noise!",
        [RIFLE] = "Guess I'm aiming today.",
        [SHOTGUN] = "A shotgun! Knock knock, deadheads!",
        [SNIPER] = "A scope? They're six feet away!",
        [LMG] = "Oh, I'm gonna need a stronger shoulder!",
        [SPECIAL] = "Why's the damn thing humming?",
        [AR] = "Full auto. Just how I like it.",
    } },
    { "ravi", "Ravi Sen", "Tram mechanic", {
        [DECIMATOR1] = "Decimator three thousand. Was there a two thousand nine hundred and ninety-nine?",
        [DECIMATOR2] = "Where do you even put the bullets in this thing?",
        [PISTOL1] = "I could build a better pistol out of spare parts.",
        [PISTOL2] = "All those points for this?",
        [DUAL1] = "Better than nothing.",
        [DUAL2] = "Twice the pistols. Twice the maintenance.",
        [PPSH1] = "Firepower and a huge magazine? It's a dream!",
        [PPSH2] = "A drum that big? I might actually get a lunch break!",
        [PYTHON] = "Six chambers. Beautiful little machine.",
        [SMG] = "Small, fast, and easy to fix.",
        [RIFLE] = "Straight barrel. Clean sights. That'll do.",
        [SHOTGUN] = "Ah, the old door opener!",
        [SNIPER] = "I can count their teeth from here.",
        [LMG] = "This thing weighs more than my toolbox!",
        [SPECIAL] = "Oh, I am taking this apart later.",
        [AR] = "Listen to that action. Smooth as silk.",
    } },
    { "knox", "Elias Knox", "Mountain guide", {
        [DECIMATOR1] = "Decimator three thousand. Somebody got paid to name that.",
        [DECIMATOR2] = "Big name. You'd better earn it.",
        [PISTOL1] = "I've got a knife I trust more.",
        [PISTOL2] = "A pistol. Of course.",
        [DUAL1] = "Whatever fits in the holsters.",
        [DUAL2] = "One for each bad decision.",
        [PPSH1] = "Old friend. Been a long time.",
        [PPSH2] = "That drum'll keep 'em off the ridge.",
        [PYTHON] = "Six shots. Make 'em count.",
        [SMG] = "Good for tight corners.",
        [RIFLE] = "Just like the one back home.",
        [SHOTGUN] = "Let 'em come a little closer.",
        [SNIPER] = "Finally. A little distance.",
        [LMG] = "I'll hold the line.",
        [SPECIAL] = "That glow can't be good for you.",
        [AR] = "Short bursts. Keep it steady.",
    } },
    { "ada", "Ada Cole", "Night courier", {
        [DECIMATOR1] = "The Decimator three thousand? Did a twelve-year-old name this?",
        [DECIMATOR2] = "Three thousand, huh? I'll start counting.",
        [PISTOL1] = "Can I get my points back?",
        [PISTOL2] = "Lovely. A paperweight.",
        [DUAL1] = "One for me, one for me.",
        [DUAL2] = "Okay. Two I can work with.",
        [PPSH1] = "Hell yes! Let's wake up the whole town!",
        [PPSH2] = "Try outrunning this, you rotten bastards!",
        [PYTHON] = "This one's got a kick. So do I.",
        [SMG] = "Fits right under my jacket.",
        [RIFLE] = "One shot per customer.",
        [SHOTGUN] = "Special delivery! Open wide!",
        [SNIPER] = "Great view. Hate the company.",
        [LMG] = "Who ordered the heavy stuff?",
        [SPECIAL] = "Is it supposed to pulse like that?",
        [AR] = "Fast hands, fast gun. Perfect.",
    } },
    [WARDEN] = { "warden", "The Warden", "Original survivor  /  No pickup lines", {0} }
};

const char *survivor_name(int i) { return cast[i].name; }
const char *survivor_role(int i) { return cast[i].role; }
const char *survivor_id(int i) { return cast[i].id; }

// One dialogue channel. Hold the most recent pickup while a radio call plays.
static struct {
    const Contact *contact;
    const Survivor *actor;
    Sound takes[TAKE_COUNT];
    Sound *playing;
    char caption[160];
    int next_call, pending;
    float remaining, delay;
    bool paused;
} speech;

void dialogue_end(void)
{
    if (speech.playing) StopSound(*speech.playing);
    for (int i=0; i<TAKE_COUNT; ++i)
        if (IsSoundValid(speech.takes[i])) UnloadSound(speech.takes[i]);
    memset(&speech, 0, sizeof speech);
}

static Sound load_take(const Survivor *actor, int line)
{
    char file[128];
    snprintf(file, sizeof file, ASSETS_DIR "/voices/%s_%s.ogg", actor->id, suffix[line]);
    return LoadSound(file);
}

// Preview uses the same channel, without changing the next in-game line.
void dialogue_preview(int index)
{
    static int next[SURVIVOR_COUNT];
    static const int samples[] = { PPSH1, PISTOL1, DUAL1, DECIMATOR1 };
    dialogue_end();
    if (index < 0 || index >= WARDEN || !IsAudioDeviceReady()) return;
    int line = samples[next[index]];
    next[index] = (next[index]+1) % (sizeof samples / sizeof *samples);
    speech.takes[line] = load_take(&cast[index], line);
    if (!IsSoundValid(speech.takes[line])) return;
    speech.playing = &speech.takes[line];
    SetSoundVolume(*speech.playing, g_settings.volume_sfx);
    PlaySound(*speech.playing);
}

void dialogue_start(void)
{
    dialogue_end();
    speech.pending = -1;
    speech.delay = .8f;
    for (size_t i=0; i<sizeof contacts/sizeof *contacts; ++i)
        if (!strcmp(g.cur_map_file, contacts[i].map)) speech.contact = &contacts[i];
    speech.actor = &cast[g_settings.survivor];
    if (g_settings.survivor == WARDEN || !IsAudioDeviceReady()) return;
    for (int i=0; i<TAKE_COUNT; ++i)
        speech.takes[i] = load_take(speech.actor, i);
}

static int pickup_line(const WeaponDef *d, bool from_box)
{
    if (!strcmp(d->id,"decimator")) return DECIMATOR1;
    if (d->dual) return DUAL1;
    if (!strcmp(d->id,"ppsh")) return PPSH1;
    if (!strcmp(d->id,"python")) return PYTHON;
    switch (d->cls)
    {
        case WCLASS_PISTOL: return from_box ? PISTOL1 : -1;
        case WCLASS_SMG: return SMG;
        case WCLASS_RIFLE: return RIFLE;
        case WCLASS_AR: return AR;
        case WCLASS_SHOTGUN: return SHOTGUN;
        case WCLASS_SNIPER: return SNIPER;
        case WCLASS_LMG: return LMG;
        case WCLASS_SPECIAL: return SPECIAL;
        default: return -1;
    }
}

void dialogue_pickup(int def_idx, bool from_box)
{
    const WeaponDef *d = weapons_get(def_idx);
    if (!speech.actor || speech.actor == &cast[WARDEN] || !d) return;
    speech.pending = pickup_line(d, from_box);
}

const char *dialogue_caption(void)
{
    return speech.remaining > 0 ? speech.caption : NULL;
}

static void speak(Sound *clip, float minimum)
{
    speech.remaining = minimum;
    speech.playing = NULL;
    if (!clip || !IsSoundValid(*clip)) return;
    speech.playing = clip;
    speech.remaining = fmaxf(minimum, (float)clip->frameCount/clip->stream.sampleRate + .25f);
    SetSoundVolume(*clip, g_settings.volume_sfx);
    PlaySound(*clip);
}

void dialogue_update(float dt)
{
    static bool alternate[SURVIVOR_COUNT][TAKE_COUNT];
    if (!speech.actor) return;
    if (g.state == GS_PAUSED || g.state == GS_SETTINGS)
    {
        if (speech.playing && IsSoundPlaying(*speech.playing))
        {
            PauseSound(*speech.playing);
            speech.paused = true;
        }
        return;
    }
    if (g.state != GS_PLAYING || player_is_down())
    {
        dialogue_end();
        return;
    }
    if (speech.paused)
    {
        SetSoundVolume(*speech.playing, g_settings.volume_sfx);
        ResumeSound(*speech.playing);
        speech.paused = false;
    }
    speech.remaining = fmaxf(0, speech.remaining - dt);
    if (speech.remaining > 0 || (speech.playing && IsSoundPlaying(*speech.playing))) return;
    if (g_player.collapsed) return;
    if (speech.pending >= 0)
    {
        int i = speech.pending;
        speech.pending = -1;
        if (i <= PPSH1)
        {
            bool *second = &alternate[g_settings.survivor][i];
            if (*second) ++i;
            *second = !*second;
        }
        snprintf(speech.caption, sizeof speech.caption, "%s   /   %s",
                 speech.actor->name, speech.actor->line[i]);
        speak(&speech.takes[i], 2.2f);
        return;
    }
    if (!speech.contact || speech.next_call >= 2) return;
    if (speech.next_call && (g.round < 2 || (g.round == 2 && g.round_active))) return;
    speech.delay -= dt;
    if (speech.delay > 0) return;
    int i = speech.next_call++;
    str_copy(speech.caption, sizeof speech.caption, speech.contact->caption[i]);
    speak(assets_sound(speech.contact->clip[i]), 5);
    speech.delay = .8f;
}
