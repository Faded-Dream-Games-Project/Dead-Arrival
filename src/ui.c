// ui.c - menus (title, map select, settings, extras), the in-game HUD and
// point popups. Menus are mouse+keyboard; HUD shows points, round, ammo,
// health vignette and interaction prompts.
#include "game.h"

static void menu_open(int idx);
static int  s_focus = 0;             // keyboard focus index for the current menu
static int  s_settings_from = 0;     // state to return to when leaving settings
static float s_splash_t = 0;
static bool modal_input;

// point popups ("+50")
#define MAX_POPUPS 12
typedef struct { Vector2 screen; float t; char text[16]; } Popup;
static Popup s_popups[MAX_POPUPS];

void ui_point_popup(Vector3 world_pos, int amount)
{
    Vector2 s = Vector2Scale(GetWorldToScreen(world_pos,g_camera),1/ui_scale());
    for (int i = 0; i < MAX_POPUPS; i++)
    {
        if (s_popups[i].t > 0) continue;
        s_popups[i].screen = s;
        s_popups[i].t = 1.0f;
        snprintf(s_popups[i].text, sizeof(s_popups[i].text), "+%d", amount);
        return;
    }
}

// ---------------------------------------------------------------------------
// Immediate-mode button helper (mouse + keyboard focus)
// ---------------------------------------------------------------------------
static void draw_button(const char *label, Rectangle r, int idx)
{
    Color base  = (Color){ 30, 30, 36, 220 };
    Color frame = (Color){ 180, 40, 40, 255 };
    Color textc = RAYWHITE;

    if (s_focus == idx)
    {
        base = (Color){ 56, 20, 20, 235 };
        frame = (Color){ 255, 90, 70, 255 };
    }
    DrawRectangleRec(r, base);
    DrawRectangleLinesEx(r, 2, frame);

    int fs = 22;
    int tw = MeasureText(label, fs);
    DrawText(label, (int)(r.x + (r.width - tw) / 2), (int)(r.y + r.height / 2 - fs / 2), fs, textc);
}

static bool ui_key_enter(void) { return IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER); }

static void menu_nav(int total)
{
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) s_focus = (s_focus + 1) % total;
    if (IsKeyPressed(KEY_UP)   || IsKeyPressed(KEY_W)) s_focus = (s_focus - 1 + total) % total;
}

// ---------------------------------------------------------------------------
// Pause input belongs to the update pass. Capturing the mouse on resume
// warps it over Settings, so drawing must never inspect that release again.
enum { PAUSE_RESUME, PAUSE_SETTINGS, PAUSE_MENU, PAUSE_EXIT, PAUSE_ROWS };
static int pause_pressed=-1;

static Rectangle pause_button(int row)
{
    return (Rectangle){ui_width()*.5f-140,ui_height()*.5f-70+56*row,280,46};
}

static void pause_open(void)
{
    g.state=GS_PAUSED;
    s_focus=PAUSE_RESUME;
    pause_pressed=-1;
    if (IsCursorHidden()) EnableCursor();
    Rectangle r=pause_button(PAUSE_RESUME);
    SetMousePosition((int)((r.x+r.width*.5f)*ui_scale()),(int)((r.y+r.height*.5f)*ui_scale()));
}

static int pause_pointer(Vector2 mouse,bool moved,bool press,bool release)
{
    int over=-1;
    for (int i=0;i<PAUSE_ROWS;i++)
        if (CheckCollisionPointRec(mouse,pause_button(i))) { over=i; break; }
    if ((moved || press) && over>=0) s_focus=over;
    if (press) pause_pressed=over;
    if (!release) return -1;
    int action=over==pause_pressed ? over : -1;
    pause_pressed=-1;
    return action;
}

static void pause_select(int action)
{
    pause_pressed=-1;
    switch (action)
    {
        case PAUSE_RESUME:
            g.state=GS_PLAYING;
            DisableCursor();
            break;
        case PAUSE_SETTINGS:
            g.state=GS_SETTINGS;
            s_settings_from=GS_PAUSED;
            s_focus=0;
            break;
        case PAUSE_MENU: game_end_to_menu(); break;
        case PAUSE_EXIT: g.want_quit=true; break;
    }
}

// Settings helpers
enum { SET_ROW_SENS, SET_ROW_FOV, SET_ROW_INVERT, SET_ROW_MASTER, SET_ROW_SFX,
       SET_ROW_SNOW, SET_ROW_MODE, SET_ROW_RESOLUTION, SET_ROW_VSYNC, SET_ROW_CAP,
       SET_ROW_FPS, SET_ROW_BODIES, SET_ROW_SIZE, SET_ROW_CONTROLS, SET_ROW_BACK, SET_ROWS };

static bool settings_enabled(int row);

static void settings_adjust(int row, int dir)
{
    if (!settings_enabled(row) || !dir || row>=SET_ROW_CONTROLS) return;
    switch (row)
    {
        case SET_ROW_SENS:
            g_settings.sensitivity = clampf(g_settings.sensitivity + 0.1f * dir, 0.2f, 6.0f);
            break;
        case SET_ROW_FOV:
            g_settings.fov = clampf(g_settings.fov + 5.0f * dir, 60.0f, 110.0f);
            break;
        case SET_ROW_MASTER:
            g_settings.volume_master = clampf(g_settings.volume_master + 0.05f * dir, 0.0f, 1.0f);
            if (IsAudioDeviceReady()) SetMasterVolume(g_settings.volume_master);
            break;
        case SET_ROW_SFX:
            g_settings.volume_sfx = clampf(g_settings.volume_sfx + 0.05f * dir, 0.0f, 1.0f);
            break;
        case SET_ROW_INVERT:     if (dir != 0) g_settings.invert_y = !g_settings.invert_y; break;
        case SET_ROW_FPS:        if (dir != 0) g_settings.show_fps = !g_settings.show_fps; break;
        case SET_ROW_BODIES:
            if (dir != 0)
            {
                int b = g_settings.bodies;
                if (b < 0) b = corpses_level();       // first touch: from default
                b = clampi(b + dir, 0, 6);
                g_settings.bodies = b;
                corpses_set_level(b);
            }
            break;
        case SET_ROW_SIZE:
            g_settings.interface_size=(g_settings.interface_size+dir+UI_SIZE_COUNT)%UI_SIZE_COUNT;
            break;
        case SET_ROW_RESOLUTION: display_adjust(DISPLAY_RESOLUTION,dir); break;
        case SET_ROW_MODE: display_adjust(DISPLAY_MODE,dir); break;
        case SET_ROW_VSYNC: display_adjust(DISPLAY_VSYNC,dir); break;
        case SET_ROW_CAP: display_adjust(DISPLAY_CAP,dir); break;
        case SET_ROW_SNOW:       if (dir != 0) g_settings.snow = !g_settings.snow; break;
        default: break;
    }
    if (!g.autotest) settings_save(&g_settings);
}

static int pressed_row=-1, pressed_dir;

static void settings_leave(void)
{
    if (!g.autotest) settings_save(&g_settings);
    // return to wherever settings was opened from (main menu or pause menu)
    pressed_row=-1;
    if (s_settings_from==GS_PAUSED) { pause_open(); s_focus=PAUSE_SETTINGS; }
    else { g.state=GS_MENU; s_focus=1; }
}

// ---------------------------------------------------------------------------
static bool settings_enabled(int row)
{
    if (row==SET_ROW_CAP) return !g_settings.vsync;
    if (row==SET_ROW_RESOLUTION) return g_settings.window_mode!=BORDERLESS;
    return row>=0 && row<SET_ROWS;
}

static Rectangle settings_row(int row)
{
    const int x=(ui_width()-1112)/2, y=(ui_height()-720)/2;
    if (row==SET_ROW_CONTROLS) return (Rectangle){x+173,y+552,365,48};
    if (row==SET_ROW_BACK) return (Rectangle){x,y+552,158,48};
    if (row==SET_ROW_SIZE) return (Rectangle){x+574,y+549,538,54};
    return (Rectangle){x+(row/6)*574,y+183+(row%6)*61,538,54};
}

static Rectangle settings_arrow(int row,int dir)
{
    Rectangle r=settings_row(row);
    if (row>=SET_ROW_CONTROLS) return r;
    return (Rectangle){r.x+(dir<0 ? 278 : 484),r.y+5,44,44};
}

// Mouse and keyboard dispatch through the same adjustment function.
// Keep the original hit target while dragging, and cancel a release outside.
static void settings_pointer(Vector2 mouse,bool moved,bool press,bool release)
{
    if (press) pressed_row=-1;
    for (int i=0;i<SET_ROWS;i++)
    {
        if (!CheckCollisionPointRec(mouse,settings_row(i))) continue;
        if (moved || press) s_focus=i;
        if (!settings_enabled(i)) break;
        int dir=CheckCollisionPointRec(mouse,settings_arrow(i,-1)) ? -1 :
                CheckCollisionPointRec(mouse,settings_arrow(i,1)) ? 1 : 0;
        if (!dir) break;
        if (press) { pressed_row=i; pressed_dir=dir; }
        if (release && pressed_row==i && pressed_dir==dir)
        {
            if (i==SET_ROW_BACK) settings_leave();
            else if (i==SET_ROW_CONTROLS) control_menu_open();
            else settings_adjust(i,dir);
        }
        break;
    }
    if (release) pressed_row=-1;
}

// In the hidden rules test, exercise the same press/release routing as
// the pause menu and replay a release at the cursor capture position.
bool ui_pause_test(void)
{
    int previous=s_settings_from;
    bool ok=true;
    pause_open();
    Vector2 center={ui_width()*.5f,ui_height()*.5f};
    Vector2 resume={center.x,center.y-47};
    if (pause_pointer(center,true,true,false)!=-1) ok=false;
    pause_select(pause_pointer(center,false,false,true));
    if (g.state!=GS_SETTINGS || IsCursorHidden()) ok=false;
    DisableCursor();
    settings_leave();
    if (g.state!=GS_PAUSED || IsCursorHidden()) ok=false;
    if (pause_pointer(resume,false,false,true)!=-1) ok=false;
    pause_pointer(center,true,true,false);
    if (pause_pointer(resume,true,false,true)!=-1) ok=false;
    pause_pointer(resume,true,true,false);
    pause_select(pause_pointer(resume,false,false,true));
    if (g.state!=GS_PLAYING || !IsCursorHidden()) ok=false;
    if (pause_pointer(center,false,false,true)!=-1) ok=false;
    s_settings_from=previous;
    return ok;
}

// Exercise the actual press and release hitboxes, including the boundary
// between adjacent settings. Hidden test windows never change the desktop.
int ui_settings_test(void)
{
    Settings old=g_settings;
    int previous=corpses_level(), failures=0;
    for (int i=0;i<SET_ROW_CONTROLS;++i)
    {
        Settings base=old;
        base.sensitivity=1.5f;
        base.fov=75;
        base.volume_master=base.volume_sfx=.5f;
        base.bodies=3;
        base.vsync=false;
        base.window_mode=WINDOWED;
        base.fps_cap=144;
        for (int dir=-1;dir<=1;dir+=2)
        {
            g_settings=base;
            settings_adjust(i,dir);
            Settings keyboard=g_settings;
            g_settings=base;
            Rectangle r=settings_arrow(i,dir);
            Vector2 point={r.x+r.width*.5f,r.y+r.height*.5f};
            if (CheckCollisionRecs(r,settings_arrow(i,-dir))) failures++;
            settings_pointer(point,true,true,false);
            if (pressed_row!=i || pressed_dir!=dir) failures++;
            settings_pointer(point,false,false,true);
            if (memcmp(&g_settings,&keyboard,sizeof(Settings))) failures++;
            if (i!=SET_ROW_RESOLUTION && !memcmp(&g_settings,&base,sizeof(Settings))) failures++;
            if (i==SET_ROW_MASTER && (g_settings.volume_master-.5f)*dir<=0) failures++;
            if (i==SET_ROW_SFX && (g_settings.volume_sfx-.5f)*dir<=0) failures++;
        }
    }
    g_settings.vsync=true;
    int cap=g_settings.fps_cap;
    settings_adjust(SET_ROW_CAP,-1);
    if (g_settings.fps_cap!=cap) failures++;
    g_settings.window_mode=BORDERLESS;
    if (settings_enabled(SET_ROW_RESOLUTION)) failures++;
    const int screens[][2]={{1280,720},{1600,900},{1920,1080},{2560,1440},{3840,2160},{3440,1440}};
    for (unsigned j=0;j<sizeof(screens)/sizeof(*screens);++j)
    {
        int w=screens[j][0],h=screens[j][1];
        float automatic=ui_scale_for(w,h,UI_AUTO);
        float classic=ui_scale_for(w,h,UI_CLASSIC);
        if (automatic>classic || (h>720 && automatic>=classic) ||
            ui_scale_for(w,h,UI_COMPACT)>=automatic) failures++;
    }
    g_settings=old;
    corpses_set_level(previous);
    if (IsAudioDeviceReady()) SetMasterVolume(old.volume_master);
    s_focus=0;
    return failures;
}

void ui_survivors(int index)
{
    g.state = GS_SURVIVOR;
    s_focus = clampi(index,0,SURVIVOR_COUNT-1);
}

static void select_survivor(int index)
{
    dialogue_end();
    if (index == SURVIVOR_COUNT)
    {
        g.state = GS_DIFFICULTY;
        s_focus = g_settings.difficulty;
        return;
    }
    g_settings.survivor = index;
    settings_save(&g_settings);
    g.state = GS_MAPSELECT;
    s_focus = g.map_selected;
}

// Keep the modal independent of the menu selection underneath it.
static int quit_choice, quit_pressed;
static void ask_quit(void)
{
    g.state=GS_QUIT;
    quit_choice=0;
    quit_pressed=-1;
}

static Rectangle quit_button(int yes)
{
    return (Rectangle){ui_width()/2+(yes ? 10 : -184),ui_height()/2+12,174,48};
}

static void quit_update(bool back)
{
    if (back) { g.state=GS_MENU; return; }
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_TAB) ||
        IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_DOWN)) quit_choice=1-quit_choice;
    bool select=ui_key_enter();
    for (int i=0;i<2;i++)
    {
        if (!CheckCollisionPointRec(ui_mouse(),quit_button(i))) continue;
        if (Vector2LengthSqr(GetMouseDelta())>0) quit_choice=i;
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) quit_pressed=i;
        if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && quit_pressed==i)
        {
            quit_choice=i;
            select=true;
        }
    }
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) quit_pressed=-1;
    if (select)
    {
        if (quit_choice) g.want_quit=true;
        else g.state=GS_MENU;
    }
}

// Update
// ---------------------------------------------------------------------------
void ui_update(void)
{
    modal_input=g.state==GS_QUIT;
    // Recover if the window lost cursor ownership during a mode change.
    if ((g.state==GS_PAUSED || g.state==GS_SETTINGS || g.state==GS_CONTROLS) && IsCursorHidden())
        EnableCursor();

    // menu music lifecycle (not while playing, dead or paused)
    bool in_menu = (g.state != GS_PLAYING && g.state != GS_DEAD && g.state != GS_PAUSED);
    assets_menu_music(in_menu);
    assets_wind(g.state == GS_PLAYING && g.map_loaded &&
                (nightmare_mode() ? blizzard_outside() :
                 g.map.snow && !(g.map.has_train && g_player.pos.y < -1)));
    if (in_menu) assets_menu_music_update();

    bool back=IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE);
    switch (g.state)
    {
        case GS_SPLASH:
        {
            s_splash_t += g.frame_time;
            if (s_splash_t > 1.6f || IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER))
            {
                g.state = GS_MENU;
                s_focus = 0;
            }
        } break;

        case GS_QUIT: quit_update(back); break;
        case GS_MENU:
        {
            if (s_focus < 0 || s_focus >= 4) s_focus = 0;
            menu_nav(4);
            if (back) ask_quit();
            else if (ui_key_enter()) menu_open(s_focus);
        } break;

        case GS_SURVIVOR:
        {
            menu_nav(SURVIVOR_COUNT+1);
            if (back) select_survivor(SURVIVOR_COUNT);
            else if (ui_key_enter()) select_survivor(s_focus);
            else if (IsKeyPressed(KEY_V)) dialogue_preview(s_focus);
        } break;

        case GS_MAPSELECT:
        {
            if (g.map_count == 0) { if (back) ui_survivors(g_settings.survivor); break; }
            menu_nav(g.map_count + 1);
            if (back) { ui_survivors(g_settings.survivor); break; }
            if (ui_key_enter())
            {
                if (s_focus < g.map_count)
                {
                    game_start_map(g.map_entries[s_focus].file);
                }
                else { ui_survivors(g_settings.survivor); }
            }
        } break;

        case GS_DIFFICULTY:
        {
            menu_nav(DIFFICULTY_COUNT+1);
            if (back) { g.state = GS_MENU; s_focus = 0; break; }
            if (ui_key_enter())
            {
                if (s_focus < DIFFICULTY_COUNT)
                {
                    g_settings.difficulty = s_focus;
                    ui_survivors(g_settings.survivor);
                }
                else { g.state = GS_MENU; s_focus = 0; }
            }
        } break;

        case GS_SETTINGS:
        {
            menu_nav(SET_ROWS);
            settings_pointer(ui_mouse(),Vector2LengthSqr(GetMouseDelta())>0,
                             IsMouseButtonPressed(MOUSE_BUTTON_LEFT),IsMouseButtonReleased(MOUSE_BUTTON_LEFT));
            if (g.state!=GS_SETTINGS) break;
            int dir=IsKeyPressed(KEY_RIGHT)-IsKeyPressed(KEY_LEFT);
            if (dir && g.state==GS_SETTINGS) settings_adjust(s_focus,dir);
            if (back || (ui_key_enter() && s_focus == SET_ROW_BACK))
                settings_leave();
            else if (ui_key_enter() && s_focus==SET_ROW_CONTROLS) control_menu_open();
        } break;

        case GS_CONTROLS:
            if (control_menu_update()) { g.state=GS_SETTINGS; s_focus=SET_ROW_CONTROLS; }
            break;

        case GS_EXTRAS:
        {
            crew_gallery_update();
            if (back || ui_key_enter()) { g.state=GS_MENU; s_focus=2; }
        } break;

        case GS_PLAYING:
        {
            // gameplay input lives in player.c; ESC opens the pause menu
            if (IsKeyPressed(KEY_ESCAPE) || binding_pressed(ACT_PAUSE)) pause_open();
        } break;

        case GS_PAUSED:
        {
            menu_nav(PAUSE_ROWS);
            int action=pause_pointer(ui_mouse(),Vector2LengthSqr(GetMouseDelta())>0,
                                     IsMouseButtonPressed(MOUSE_BUTTON_LEFT),
                                     IsMouseButtonReleased(MOUSE_BUTTON_LEFT));
            if (back) action=PAUSE_RESUME;
            else if (ui_key_enter()) action=s_focus;
            if (action>=0) pause_select(action);
        } break;

        case GS_DEAD:
        {
            // run-end stats camera: orbit the battlefield for a while so
            // the player can read the stats over the scene, then the
            // classic full-screen panel takes over
            g.stats_t += g.frame_time;
            if (g.restart_available)
            {
                if (IsKeyPressed(KEY_R) && (IsKeyDown(KEY_LEFT_CONTROL) ||
                                            IsKeyDown(KEY_RIGHT_CONTROL)))
                {
                    g.restart_available = false;
                    if (game_restart_map()) return;   // back to GS_PLAYING
                }
                if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_ESCAPE))
                    game_end_to_menu();
                // after the full camera tour the run restarts on its own
                if (g.stats_t >= RUNEND_CAM_TIME)
                {
                    g.restart_available = false;
                    game_restart_map();
                }
            }
            else if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                     IsKeyPressed(KEY_ESCAPE))
                game_end_to_menu();
        } break;
    }
}

// ---------------------------------------------------------------------------
// Draw helpers
// ---------------------------------------------------------------------------
static void draw_centered_text(const char *txt, int y, int size, Color c)
{
    int tw = MeasureText(txt, size);
    DrawText(txt, ui_width() / 2 - tw / 2, y, size, c);
}

static Texture2D portrait, title;
static Color ember = { 245, 139, 77, 255 };
static Color frost = { 185, 210, 218, 255 };

static Texture2D menu_texture(const char *file)
{
    Texture2D t = {0};
    if (FileExists(file))
    {
        t = LoadTexture(file);
        if (t.id)
        {
            GenTextureMipmaps(&t);
            SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
        }
    }
    return t;
}

void ui_load(void)
{
    title = menu_texture(ASSETS_DIR "/ui/wordmark.png");
    portrait = menu_texture(ASSETS_DIR "/ui/silas.png");
    for (int i = 0; i < g.map_count; ++i)
    {
        MapEntry *entry = &g.map_entries[i];
        char path[256];
        snprintf(path, sizeof(path), ASSETS_DIR "/ui/%s.png", GetFileNameWithoutExt(entry->file));
        entry->preview = menu_texture(path);
    }
}

void ui_unload(void)
{
    if (title.id) UnloadTexture(title);
    if (portrait.id) UnloadTexture(portrait);
    for (int i = 0; i < g.map_count; ++i)
        if (g.map_entries[i].preview.id) UnloadTexture(g.map_entries[i].preview);
}

static void menu_scene(Texture2D photo, bool home)
{
    int w = ui_width(), h = ui_height();
    Color ink = { 7, 13, 17, 255 };
    DrawRectangle(0,0,w,h,ink);
    if (photo.id)
    {
        float s = fmaxf(h/(float)photo.height, (home ? .64f : 1)*w/photo.width);
        float dw = photo.width*s, dh = photo.height*s;
        DrawTexturePro(photo, (Rectangle){0,0,photo.width,photo.height},
                       (Rectangle){w-dw,(h-dh)*.5f,dw,dh}, (Vector2){0},0,WHITE);
        int x = home ? w-dw : 0;
        DrawRectangleGradientH(x,0,dw*(home ? .46f : .91f),h,ink,Fade(ink,0));
    }
    if (!home)
        DrawRectangleGradientH(0,0,w*.51f,h,ink,Fade(ink,0));
    DrawRectangleGradientV(0,h*.53f,w,h*.47f,Fade(ink,0),ink);
    if (g_settings.snow)
        for (int i = 0; i < 104; i++)
        {
            float t = g.time;
            float x = fmodf(127.1f*i + 8*sinf(t+i) + w, w);
            float y = fmodf(31.73f*i + t*(9+i%31), h);
            DrawCircleV((Vector2){x,y}, .7f+.28f*(i%6), Fade(frost,.16f+.065f*(i%5)));
        }
}

static void draw_menu_background(void)
{
    menu_scene(portrait,true);
    DrawRectangle(0,0,ui_width(),ui_height(),(Color){5,11,15,194});
}

static bool menu_row(const char *label, int idx, int x, int y, int w)
{
    Rectangle r = {x,y,w,46};
    bool over = !modal_input && g.state!=GS_QUIT && CheckCollisionPointRec(ui_mouse(),r);
    if (over && Vector2LengthSqr(GetMouseDelta()) > 0) s_focus = idx;
    bool chosen = s_focus == idx;
    if (chosen)
    {
        DrawRectangleGradientH(x,y,w,46,(Color){114,53,30,225},(Color){47,23,17,0});
        DrawRectangle(x,y,4,46,ember);
    }
    DrawText(label, x+19,y+13,20,chosen ? RAYWHITE : frost);
    return over && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
}

static void winter_tag(int x,int y,const char *label)
{
    DrawRectangle(x,y+7,36,3,ember);
    DrawTextEx(GetFontDefault(),label,(Vector2){x+50,y},18,4,ember);
}

static const char *setting_value(int row)
{
    switch (row)
    {
        case SET_ROW_SENS: return TextFormat("%.1f",g_settings.sensitivity);
        case SET_ROW_FOV: return TextFormat("%.0f",g_settings.fov);
        case SET_ROW_MASTER: return TextFormat("%.0f%%",100*g_settings.volume_master);
        case SET_ROW_SFX: return TextFormat("%.0f%%",100*g_settings.volume_sfx);
        case SET_ROW_INVERT: return g_settings.invert_y ? "On" : "Off";
        case SET_ROW_SNOW: return g_settings.snow ? "On" : "Off";
        case SET_ROW_FPS: return g_settings.show_fps ? "On" : "Off";
        case SET_ROW_BODIES:
        {
            int value=g_settings.bodies<0 ? corpses_level() : g_settings.bodies;
            return value ? TextFormat("%d seconds",6+2*value) : "Fall only";
        }
        case SET_ROW_SIZE:
        {
            static const char *sizes[]={"Auto","Compact","Classic"};
            return sizes[g_settings.interface_size];
        }
        case SET_ROW_RESOLUTION: return display_value(DISPLAY_RESOLUTION);
        case SET_ROW_MODE: return display_value(DISPLAY_MODE);
        case SET_ROW_CAP: return g_settings.vsync ? "VSync" : display_value(DISPLAY_CAP);
        case SET_ROW_VSYNC: return display_value(DISPLAY_VSYNC);
        default: return "";
    }
}

static void draw_settings(void)
{
    static const char *labels[]={
        "Mouse sensitivity","Field of view","Invert mouse Y","Master volume",
        "Effects volume","Snowfall","Display mode","Resolution","VSync","FPS cap",
        "FPS counter","Body retention","Interface size"
    };
    static const char *help[]={
        "Adjust how quickly the camera turns.",
        "Widen or narrow the vertical view.",
        "Reverse vertical mouse movement.",
        "Adjust the entire sound mix.",
        "Adjust environmental and action sounds.",
        "Nightmare blizzards always stay on.",
        "Borderless uses the current desktop size.",
        "Borderless uses the current desktop size.",
        "VSync follows the display refresh rate.",
        "Turn off VSync to set a frame limit.",
        "Show frame rate in the upper left.",
        "Keep up to 16 fallen zombies on the ground.",
        "Auto adapts the HUD and settings. Compact is smaller. Classic restores the original scale."
    };
    int x=(ui_width()-1112)/2,y=(ui_height()-720)/2;
    Vector2 mouse=ui_mouse();
    draw_menu_background();
    winter_tag(x,y+48,"SNOW DROP");
    DrawText("SETTINGS",x,y+78,42,RAYWHITE);
    DrawText("UP / DOWN    Select      LEFT / RIGHT    Adjust",x+1112-MeasureText(
             "UP / DOWN    Select      LEFT / RIGHT    Adjust",16),y+98,16,frost);
    for (int i=0;i<2;i++)
    {
        int col=x+574*i;
        DrawRectangle(col,y+150,4,19,ember);
        DrawText(i ? "DISPLAY" : "GAME & AUDIO",col+15,y+151,18,frost);
    }
    for (int i=0;i<SET_ROW_CONTROLS;i++)
    {
        Rectangle r=settings_row(i);
        bool enabled=settings_enabled(i), selected=i==s_focus;
        Color ink=enabled ? RAYWHITE : (Color){116,135,143,255};
        Color bg=selected ? (Color){35,55,64,245} : (Color){10,22,30,228};
        DrawRectangleRec(r,bg);
        if (selected) DrawRectangle(r.x,r.y,4,r.height,ember);
        DrawText(labels[i],r.x+19,r.y+17,19,enabled ? frost : ink);
        const char *value=setting_value(i);
        DrawText(value,r.x+403-MeasureText(value,18)/2,r.y+18,18,ink);
        for (int dir=-1;dir<=1;dir+=2)
        {
            Rectangle a=settings_arrow(i,dir);
            bool hover=enabled && CheckCollisionPointRec(mouse,a);
            bool down=hover && pressed_row==i && pressed_dir==dir;
            Color button=down ? ember : hover ? (Color){125,68,35,255} : Fade(frost,enabled ? .09f : .03f);
            DrawRectangleRec(a,button);
            Color line=down ? bg : hover || (enabled && selected) ? ember : ink;
            if (hover && !down) line=RAYWHITE;
            Vector2 point={a.x+22+dir*4,a.y+22+(down ? 2 : 0)};
            for (int k=-1;k<=1;k+=2)
                DrawLineEx(point,(Vector2){point.x-dir*8,point.y+8*k},2.4f,line);
        }
    }
    Rectangle controls_row=settings_row(SET_ROW_CONTROLS);
    bool focused=s_focus==SET_ROW_CONTROLS || CheckCollisionPointRec(mouse,controls_row);
    DrawRectangleRec(controls_row,focused ? ember : (Color){29,47,57,245});
    DrawText("CONTROLS",controls_row.x+22,controls_row.y+15,19,focused ? BLACK : RAYWHITE);
    DrawText(">",controls_row.x+325,controls_row.y+14,21,focused ? BLACK : ember);
    Rectangle back=settings_row(SET_ROW_BACK);
    bool focus=s_focus==SET_ROW_BACK || CheckCollisionPointRec(mouse,back);
    DrawRectangleRec(back,focus ? ember : (Color){29,47,57,245});
    DrawText("ESC    Back",back.x+24,back.y+15,19,focus ? BLACK : RAYWHITE);
    const char *note="Changes save automatically.";
    if (s_focus>=0 && s_focus<SET_ROW_CONTROLS) note=help[s_focus];
    if (s_focus==SET_ROW_CONTROLS) note="Rebind keys and mouse buttons, adjust sensitivity and change hold or toggle behaviour.";
    if (s_focus==SET_ROW_CAP && !g_settings.vsync) note="Unlimited removes the frame limit.";
    if (s_focus==SET_ROW_RESOLUTION && settings_enabled(s_focus)) note="Choose a size supported by this display.";
    DrawText(note,x,y+628,17,frost);
}

static void menu_open(int idx)
{
    switch (idx)
    {
        case 0: g.state = GS_DIFFICULTY; s_focus = g_settings.difficulty; break;
        case 1: g.state = GS_SETTINGS; s_settings_from = GS_MENU; s_focus = 0; break;
        case 2: g.state = GS_EXTRAS; crew_gallery_select(0); s_focus = 0; break;
        case 3: ask_quit(); break;
    }
}

// ---------------------------------------------------------------------------
// Draw
// ---------------------------------------------------------------------------
static void draw_overlay(void);
void ui_draw(void)
{
    ui_begin();
    draw_overlay();
    EndMode2D();
}

static void draw_overlay(void)
{
    int W = ui_width(), H = ui_height();
    char buf[128];

    switch (g.state)
    {
        case GS_SPLASH:
        {
            DrawRectangle(0, 0, W, H, BLACK);
            int a = (int)clampf(s_splash_t * 255, 0, 255);
            draw_centered_text("FADED DREAM GAMES PROJECT", H / 2 - 40, 26,
                               (Color){ a, a, a, 255 });
            draw_centered_text("presents", H / 2 + 4, 18, (Color){ a / 2, a / 2, a / 2, 255 });
        } break;

        case GS_QUIT:
        case GS_MENU:
        {
            menu_scene(portrait,true);
            int x = W/16;
            int y = H/5;
            winter_tag(x,y-38,"SNOW DROP");
            if (title.id)
                DrawTexturePro(title, (Rectangle){0,0,title.width,title.height},
                    (Rectangle){x,y,fminf(W*.492f,640),fminf(W*.492f,640)*title.height/title.width},
                    (Vector2){0},0,WHITE);
            else DrawText("DEAD ARRIVAL",x,y,58,RAYWHITE);
            const char *items[] = {"SINGLE PLAYER","SETTINGS","MODEL GALLERY","QUIT"};
            for (int i = 0; i < 4; i++)
                if (menu_row(items[i], i, x, H*.443f+i*53, W*.31f))
                    menu_open(i);
            snprintf(buf,sizeof(buf), "%02d MAPS     /     BEST ROUND  %02d",g.map_count,g.best_round);
            DrawText(buf,x,H-66,16,frost);
            if (g.state==GS_QUIT)
            {
                DrawRectangle(0,0,W,H,Fade(BLACK,.72f));
                DrawRectangle(W/2-216,H/2-94,432,188,(Color){11,24,32,255});
                DrawRectangle(W/2-216,H/2-94,432,4,ember);
                draw_centered_text("Quit game?",H/2-57,31,WHITE);
                for (int i=0;i<2;i++)
                {
                    Rectangle r=quit_button(i);
                    const char *label=i ? "Yes" : "No";
                    DrawRectangleRec(r,quit_choice==i ? ember : (Color){35,55,64,255});
                    DrawText(label,r.x+(r.width-MeasureText(label,21))/2,r.y+13,21,
                             quit_choice==i ? BLACK : RAYWHITE);
                }
            }
        } break;

        case GS_SURVIVOR:
        {
            int x=W/12, y=H/2-127, width=W*.38f;
            int actor=s_focus<SURVIVOR_COUNT ? s_focus : g_settings.survivor;
            ClearBackground(BLACK);
            menu_scene(g.map_count ? g.map_entries[g.map_selected].preview : portrait,false);
            DrawRectangleGradientH(0,0,W,H,(Color){7,13,17,172},(Color){10,24,33,185});
            DrawCircleGradient((Vector2){W*.695f,H*.43f},H*.61f,(Color){92,142,163,100},BLANK);
            crew_preview(actor,-.12f+.21f*sinf(g.time*.75f));
            winter_tag(x,y-121,"SINGLE PLAYER");
            DrawText("CHOOSE SURVIVOR",x,y-84,42,RAYWHITE);
            DrawLine(x,y-20,x+width,y-20,Fade(frost,.34f));
            for (int i=0;i<SURVIVOR_COUNT;i++)
            {
                int top=y+i*55;
                if (menu_row(survivor_name(i),i,x,top,width-116))
                {
                    select_survivor(i);
                    break;
                }
                if (i==WARDEN) continue;
                Rectangle listen={x+width-108,top+6,108,34};
                bool over=CheckCollisionPointRec(ui_mouse(),listen);
                if (over && Vector2LengthSqr(GetMouseDelta())>0) s_focus=i;
                Color ink=over || i==s_focus ? ember : frost;
                DrawRectangleLinesEx(listen,1,Fade(ink,over ? 1 : .45f));
                DrawText("LISTEN",listen.x+22,top+15,16,ink);
                if (over && IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
                {
                    s_focus=i;
                    dialogue_preview(i);
                }
            }
            const char *role=survivor_role(actor);
            DrawText(role,W*.695f-MeasureText(role,20)/2,H*.92f,20,RAYWHITE);
            DrawLine(x,y+283,x+width,y+283,Fade(frost,.34f));
            DrawText("W / S    Browse       V    Listen       Enter    Select",x,y+308,17,frost);
            if (menu_row("BACK",SURVIVOR_COUNT,x,H-77,180)) select_survivor(SURVIVOR_COUNT);
        } break;

        case GS_MAPSELECT:
        {
            int idx = g.map_count ? clampi(s_focus,0,g.map_count-1) : 0;
            MapEntry *e = g.map_count ? &g.map_entries[idx] : NULL;
            menu_scene(e ? e->preview : portrait,false);
            int x = W/16;
            winter_tag(x,H/9,g_settings.difficulty==NIGHTMARE ? "NIGHTMARE" : g_settings.difficulty ? "HARD" : "NORMAL");
            DrawText("SELECT MAP",x,H/9+36,41,RAYWHITE);
            if (!e) DrawText("No maps found in assets/maps/",x,H/2,21,frost);
            int shown = clampi((H-330)/54,1,g.map_count ? g.map_count : 1);
            int first = clampi(idx-shown+1,0,g.map_count);
            for (int i = first; i < first+shown && i<g.map_count; ++i)
            {
                MapEntry *item = &g.map_entries[i];
                if (menu_row(item->name,i,x, H/9+115+(i-first)*54,W*.37f))
                {
                    game_start_map(item->file);
                    break;
                }
            }
            if (e)
            {
                snprintf(buf,sizeof(buf),"BEST ROUND   %02d",e->best[g_settings.difficulty]);
                DrawText(buf,x,H-164,16,ember);
                DrawText(e->desc,x,H-130,20,RAYWHITE);
            }
            if (menu_row("BACK",g.map_count,x,H-77,180))
            {
                ui_survivors(g_settings.survivor);
            }
        } break;

        case GS_DIFFICULTY:
        {
            draw_menu_background();
            draw_centered_text("SELECT DIFFICULTY", 46, 36, RAYWHITE);
            draw_centered_text("the choice is saved for your next runs too",
                               92, 16, (Color){ 150, 150, 156, 255 });

            Rectangle r = { W / 2.0f - 160, H / 2 - 106.0f, 320, 46 };
            const char *items[] = { "NORMAL", "HARD", "NIGHTMARE", "BACK" };
            for (int i = 0; i <= DIFFICULTY_COUNT; i++)
            {
                bool hover=CheckCollisionPointRec(ui_mouse(),r);
                if (hover && Vector2LengthSqr(GetMouseDelta())>0) s_focus=i;
                draw_button(items[i],r,i);
                if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
                {
                    if (i < DIFFICULTY_COUNT)
                    {
                        g_settings.difficulty = i;
                        ui_survivors(g_settings.survivor);
                    }
                    else { g.state = GS_MENU; s_focus = 0; }
                }
                r.y += 56;
            }

            const char *notes[] = {
                "Classic rounds. Runners join from round 10.",
                "Tougher zombies and a battery-powered light in total darkness.",
                "Start with Stams I. Outrun the first wave in a blizzard."
            };
            if (s_focus >= 0 && s_focus < DIFFICULTY_COUNT)
                draw_centered_text(notes[s_focus],H/2+142,18,s_focus==NIGHTMARE ? frost : ember);
        } break;

        case GS_SETTINGS: draw_settings(); break;
        case GS_CONTROLS: draw_menu_background(); control_menu_draw(); break;

        case GS_EXTRAS:
        {
            crew_gallery_draw();
        } break;

        case GS_PAUSED:
        {
            DrawRectangle(0, 0, W, H, (Color){ 0, 0, 0, 160 });
            draw_centered_text("PAUSED", H / 2 - 170, 44, RAYWHITE);

            const char *items[PAUSE_ROWS]={"RESUME THE CARNAGE","SETTINGS","QUIT TO MENU","EXIT GAME"};
            for (int i=0;i<PAUSE_ROWS;i++) draw_button(items[i],pause_button(i),i);
        } break;

        case GS_DEAD:
        {
            bool orbit = g.stats_t < RUNEND_CAM_TIME;

            if (orbit)
            {
                // keep the world alive under the camera
                DrawRectangle(0, 0, W, H, (Color){ 20, 0, 0, 90 });
            }
            else
            {
                DrawRectangle(0, 0, W, H, (Color){ 20, 0, 0, 200 });
            }

            // stats card: readable in both phases, panel is fully readable
            // (dark card backing) even while the orbit camera runs
            int cw = 420;
            Rectangle card = { W / 2.0f - cw / 2.0f, H / 2.0f - 150, (float)cw, 240 };
            DrawRectangleRec(card, orbit ? (Color){ 12, 2, 2, 170 }
                                        : (Color){ 12, 2, 2, 220 });
            DrawRectangleLinesEx(card, 2, (Color){ 120, 20, 20, 255 });

            draw_centered_text("GAME OVER", H / 2 - 128, 46, (Color){ 220, 40, 40, 255 });
            snprintf(buf, sizeof(buf), "You survived to round %d", g.round);
            draw_centered_text(buf, H / 2 - 70, 26, RAYWHITE);
            snprintf(buf, sizeof(buf), "%d kills   -   %d points earned",
                     g_player.kills, g_player.points);
            draw_centered_text(buf, H / 2 - 36, 22, (Color){ 200, 200, 206, 255 });
            snprintf(buf, sizeof(buf), "%d headshots   -   most points held %d",
                     g_player.headshots, g_player.max_points);
            draw_centered_text(buf, H / 2 - 8, 18, (Color){ 170, 170, 176, 255 });
            if (g.new_best)
                draw_centered_text("NEW MAP RECORD!", H / 2 + 26, 22,
                                   (Color){ 255, 210, 90, 255 });

            if (orbit)
            {
                snprintf(buf, sizeof(buf), "[CTRL+R] restart   -   [ENTER] back to menu   -   camera %.0fs",
                         RUNEND_CAM_TIME - g.stats_t);
                draw_centered_text(buf, H - 120, 18, (Color){ 220, 200, 180, 255 });
            }
            else
            {
                draw_centered_text("[ENTER] back to menu", H - 120, 18,
                                   (Color){ 150, 150, 156, 255 });
            }
        } break;

        case GS_PLAYING: break;   // HUD drawn separately via ui_draw_hud()
        default: break;
    }
}

// ---------------------------------------------------------------------------
// HUD
// ---------------------------------------------------------------------------
static void draw_hud(void);
void ui_draw_hud(void)
{
    ui_begin();
    draw_hud();
    EndMode2D();
}

static void draw_hud(void)
{
    int W = ui_width(), H = ui_height();
    char buf[128];

    if (g_player.collapsed)
    {
        snprintf(buf,sizeof(buf),"SECOND WIND    %.1f", g_player.collapse_t);
        draw_centered_text(buf,H/2-72,24,frost);
        return;
    }

    ride_hud();
    const char *caption = dialogue_caption();
    if (caption && g.state == GS_PLAYING)
    {
        int size = 18;
        while (size > 10 && MeasureText(caption, size) > W - 40) --size;
        int width = MeasureText(caption, size);
        DrawRectangle((W-width)/2-10, H/5-6, width+20, size+12, Fade(BLACK, .82f));
        draw_centered_text(caption, H/5, size, frost);
    }
    // ---- crosshair ----
    int cx = W / 2, cy = H / 2;
    Color chc = (Color){ 230, 230, 230, 220 };
    float cone=weapon_spread(&g_player.slots[g_player.cur_slot]);
    int gap=clampi((int)roundf(.5f*H*tanf(cone)/tanf(.5f*g_camera.fovy*DEG2RAD)),2,H/2-12);
    for (int i=-1;i<=1;i+=2)
    {
        DrawLine(cx+i*gap,cy,cx+i*(gap+8),cy,chc);
        DrawLine(cx,cy+i*gap,cx,cy+i*(gap+8),chc);
    }
    if (g_player.stance!=STANDING || g_player.blocked_t>0)
    {
        const char *label=g_player.blocked_t>0 ? "NO ROOM" : g_player.stance==PRONE ? "PRONE" : "CROUCHED";
        DrawRectangle(24,H-146,MeasureText(label,16)+20,26,Fade(BLACK,.7f));
        DrawText(label,34,H-141,16,g_player.blocked_t>0 ? ember : frost);
    }

    // ---- points (bottom left) ----
    snprintf(buf, sizeof(buf), "%d", g_player.points);
    DrawText(buf, 24, H - 58, 40, (Color){ 240, 210, 90, 255 });
    DrawText("points", 26, H - 20, 16, (Color){ 160, 150, 90, 255 });

    // ---- round (left middle-bottom, classic red) ----
    float round_pulse = 1.0f;
    if (g.round_active) round_pulse = 1.0f + 0.25f * sinf(g.time * 3.0f);
    int rs = (int)(34 * round_pulse);
    snprintf(buf, sizeof(buf), "%d", g.round);
    DrawText(buf, 30, H / 2 - 20, rs, (Color){ 180, 20, 20, 255 });
    DrawText("round", 30, H / 2 + 22, 14, (Color){ 120, 30, 30, 255 });

    // zombies left (small, next to round)
    snprintf(buf, sizeof(buf), "%d left", zombies_alive_count() + zombies_pending_count());
    DrawText(buf, 30, H / 2 + 42, 14, (Color){ 150, 60, 60, 255 });

    // ---- perk icons (bottom left, above points; from perks.cfg) ----
    {
        int shown=0, columns=clampi((W-60)/80,4,MAX_PERK_TYPES);
        for (int i = 0; i < MAX_PERK_TYPES; i++)
        {
            int lvl = player_perk_level(i);
            if (lvl <= 0) continue;
            const PerkDef *pd = perks_get(i);
            if (!pd) continue;
            int x=42+(shown%columns)*40, y=H-90-(shown/columns)*42;
            shown++;
            Texture2D *badge=perk_badge(i);
            DrawCircle(x,y+2,18,Fade(BLACK,.7f));
            if (badge)
                DrawTexturePro(*badge,(Rectangle){0,0,badge->width,badge->height},
                               (Rectangle){x-18,y-18,36,36},Vector2Zero(),0,WHITE);
            else
            {
                // Custom perks can still be identified without a badge.
                char initial[]={pd->name[0],0};
                DrawCircle(x,y,15,pd->glow);
                DrawText(initial,x-MeasureText(initial,18)/2,y-9,18,BLACK);
            }
            if (lvl>=2)
            {
                DrawCircle(x+12,y+11,9,BLACK);
                DrawCircle(x+12,y+11,7,(Color){255,205,89,255});
                DrawRectangle(x+9,y+7,2,8,BLACK);
                DrawRectangle(x+13,y+7,2,8,BLACK);
            }
        }
    }

    // ---- flashlight battery (hard mode, always findable in the dark) ----
    if (hard_mode())
    {
        int bx = W / 2 - 90, by = H - 44;
        DrawRectangle(bx - 4, by - 4, 188, 18, (Color){ 10, 10, 14, 220 });
        // battery body: green -> orange -> red as it drains
        float ch = hardflash_charge() / 100.0f;
        Color bc = ch > 0.5f ? (Color){ 120, 220, 120, 255 }
                : ch > 0.2f ? (Color){ 255, 200, 80, 255 }
                            : (Color){ 255, 80, 60, 255 };
        DrawRectangle(bx, by, (int)(180 * ch), 10, bc);
        DrawRectangleLines(bx - 4, by - 4, 188, 18, (Color){ 60, 60, 66, 255 });
        snprintf(buf,sizeof(buf),"[%s] %s    %d%%    [%s] CHARGE",
                 binding_label(ACT_LIGHT), hardflash_on() ? "ON" : "OFF",
                 (int)roundf(ch*100),binding_label(ACT_SHAKE));
        draw_centered_text(buf, by+17, 14, ch<.25f ? ember : frost);
    }

    // ---- power-up banners (top center, under the round) ----
    {
        int by = 26;
        if (instakill_active())
        {
            const char *txt = "INSTAKILL";
            int tw = MeasureText(txt, 22);
            DrawText(txt, W / 2 - tw / 2, by, 22, (Color){ 255, 70, 60, 255 });
            by += 26;
        }
        if (firesale_active())
        {
            char fs[64];
            snprintf(fs, sizeof(fs), "FIRE SALE  [%d]", box_cost_now());
            int tw = MeasureText(fs, 22);
            DrawText(fs, W / 2 - tw / 2, by, 22, (Color){ 255, 180, 40, 255 });
            by += 26;
        }
    }

    // ---- grenades (next to ammo, bottom right) ----
    if (g_player.grenades > 0)
    {
        int gx = W - 190, gy = H - 52;
        DrawCircle(gx, gy, 9, (Color){ 40, 70, 40, 255 });
        DrawCircle(gx, gy, 6, (Color){ 70, 110, 65, 255 });
        snprintf(buf, sizeof(buf), "x%d", g_player.grenades);
        DrawText(buf, gx + 14, gy - 8, 18, (Color){ 120, 200, 110, 255 });
    }

    // ---- ammo / weapon (bottom right) ----
    const WeaponDef *def = weapons_get(g_player.slots[g_player.cur_slot].def);
    if (def)
    {
        WeaponSlot *s = &g_player.slots[g_player.cur_slot];
        snprintf(buf, sizeof(buf), "%d / %d", s->ammo, s->reserve);
        int aw = MeasureText(buf, 36);
        DrawText(buf, W - aw - 26, H - 60, 36,
                 s->ammo == 0 ? (Color){ 230, 60, 60, 255 } : RAYWHITE);
        char nbuf[80];
        weapon_display_name(s, nbuf, sizeof(nbuf));
        int nw = MeasureText(nbuf, 18);
        // Hexforged names glow in the variant's colour
        Color name_col = (Color){ 170, 170, 176, 255 };
        if (s->upgraded)
        {
            Color vc = hexforge_variant_color(s->variant);
            float pulse = 0.75f + 0.25f * sinf(g.time * 4.0f);
            name_col = (Color){ (unsigned char)(vc.r * pulse),
                                (unsigned char)(vc.g * pulse),
                                (unsigned char)(vc.b * pulse), 255 };
        }
        DrawText(nbuf, W - nw - 26, H - 20, 18, name_col);

        // other slots indicator (up to Hoarder's Hooch count)
        int line=0;
        for (int i = 0; i < g_player.slot_count; i++)
        {
            if (i == g_player.cur_slot) continue;
            if (g_player.slots[i].def < 0) continue;
            const WeaponDef *od = weapons_get(g_player.slots[i].def);
            if (!od) continue;
            snprintf(buf, sizeof(buf), "[%d] %s%s", i + 1,
                     g_player.slots[i].upgraded ? "* " : "", od->name);
            int ow = MeasureText(buf, 14);
            // stack the carried weapons above the ammo counter
            DrawText(buf, W - ow - 26, H - 84 - 16*line++, 14,
                     (Color){ 130, 130, 136, 255 });
        }

        // reload bar
        if (s->reload_t > 0)
        {
            float t = reload_progress(s);
            DrawRectangle(W / 2 - 80, H - 130, 160, 8, (Color){ 30, 30, 30, 200 });
            DrawRectangle(W / 2 - 80, H - 130, (int)(160 * t), 8, (Color){ 220, 180, 90, 255 });
            draw_centered_text("RELOADING", H - 150, 14, (Color){ 220, 180, 90, 255 });
        }
        else if (s->ammo == 0 && s->reserve > 0)
        {
            draw_centered_text(TextFormat("[%s] RELOAD",binding_label(ACT_RELOAD)), H - 150, 16, (Color){ 230, 80, 80, 255 });
        }
    }

    // ---- interact prompt ----
    const char *prompt = player_interact_prompt();
    if (prompt[0])
    {
        int pw = MeasureText(prompt, 20);
        DrawRectangle(W / 2 - pw / 2 - 12, H / 2 + 60, pw + 24, 30, (Color){ 0, 0, 0, 160 });
        DrawText(prompt, W / 2 - pw / 2, H / 2 + 66, 20, (Color){ 240, 230, 190, 255 });
    }

    // ---- health vignette ----
    float hp_frac = (float)g_player.hp / (float)player_max_hp();
    if (hp_frac < 0.45f)
    {
        float sev = 1.0f - hp_frac / 0.45f;
        // four edge gradients approximated with stacked rects
        for (int i = 0; i < 8; i++)
        {
            int a = (int)(40 * sev * (8 - i) / 8.0f);
            DrawRectangle(0, i * 14, W, 14, (Color){ 160, 0, 0, a });
            DrawRectangle(0, H - (i + 1) * 14, W, 14, (Color){ 160, 0, 0, a });
            DrawRectangle(i * 22, 0, 22, H, (Color){ 160, 0, 0, a / 2 });
            DrawRectangle(W - (i + 1) * 22, 0, 22, H, (Color){ 160, 0, 0, a / 2 });
        }
    }
    if (g_player.hurt_t > 0)
    {
        int a = (int)(110 * g_player.hurt_t);
        DrawRectangle(0, 0, W, H, (Color){ 190, 10, 10, a });
    }

    // ---- round break notice ----
    if (!g.round_active && g.round_break_t > 0 && g.state == GS_PLAYING)
    {
        snprintf(buf, sizeof(buf), "Round %d in %.0f s", g.round + 1, g.round_break_t);
        draw_centered_text(buf, H / 2 - 80, 24, (Color){ 200, 60, 60, 255 });
    }

    // ---- point popups ----
    for (int i = 0; i < MAX_POPUPS; i++)
    {
        if (s_popups[i].t <= 0) continue;
        s_popups[i].t -= g.frame_time;
        s_popups[i].screen.y -= 40 * g.frame_time;
        int a = (int)(255 * clampf(s_popups[i].t, 0, 1));
        DrawText(s_popups[i].text, (int)s_popups[i].screen.x, (int)s_popups[i].screen.y,
                 20, (Color){ 240, 210, 90, a });
    }

    if (g_settings.show_fps) DrawFPS(8, 8);
    if (g.autotest)
    {
        DrawText("AUTOTEST", 8, 30, 16, (Color){ 120, 220, 120, 255 });
    }
}
