// Display modes and presentation. The packaged raylib build already
// contains GLFW. Only query its monitor list, raylib owns all window state.
#include "game.h"
#ifdef DA_GLFW_MODES
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#endif

typedef struct Resolution { int w,h; } Resolution;
static const Resolution common[]={
    {1280,720},{1366,768},{1440,900},{1600,900},{1680,1050},
    {1920,1080},{1920,1200},{2560,1440},{2560,1600},{3440,1440},{3840,2160}
};
#define COMMON_COUNT (int)(sizeof(common)/sizeof(common[0]))
static Resolution choices[COMMON_COUNT+1], desktop;
static int count, monitor=-1;
static bool hidden;
static const int caps[]={60,120,144,200,260,320,0};
#define CAP_COUNT (int)(sizeof(caps)/sizeof(caps[0]))

int display_cap_index(int cap)
{
    for (int i=0;i<CAP_COUNT;i++) if (caps[i]==cap) return i;
    return -1;
}

void display_defaults(Settings *s)
{
    s->width=1280;
    s->height=720;
    s->window_mode=WINDOWED;
    s->vsync=true;
    s->fps_cap=60;
}

static bool supported(Resolution r)
{
#ifdef DA_GLFW_MODES
    int n=0;
    GLFWmonitor **list=glfwGetMonitors(&n);
    if (monitor<0 || monitor>=n) return false;
    const GLFWvidmode *modes=glfwGetVideoModes(list[monitor],&n);
    for (int i=0;i<n;++i)
        if (modes[i].width==r.w && modes[i].height==r.h) return true;
#else
    // A shared raylib may hide its backend. Window sizes that fit on
    // the desktop are safe, exclusive modes require a verified match.
    if (g_settings.window_mode==WINDOWED) return r.w<=desktop.w && r.h<=desktop.h;
#endif
    return false;
}

static int selected(void)
{
    for (int i=0;i<count;i++)
        if (choices[i].w==g_settings.width && choices[i].h==g_settings.height) return i;
    return -1;
}

static void refresh(void)
{
    int current=GetCurrentMonitor();
    if (current!=monitor)
    {
        monitor=current;
        desktop=(Resolution){GetMonitorWidth(monitor),GetMonitorHeight(monitor)};
        if (desktop.w<=0 || desktop.h<=0) desktop=(Resolution){1280,720};
    }
    count=0;
    for (int i=0;i<COMMON_COUNT;i++)
    {
        Resolution r=common[i];
        if (r.w==desktop.w && r.h==desktop.h) continue;
        if (supported(r)) choices[count++]=r;
    }
    int at=count++;
    while (at && (choices[at-1].w>desktop.w ||
          (choices[at-1].w==desktop.w && choices[at-1].h>desktop.h)))
    {
        choices[at]=choices[at-1];
        at--;
    }
    choices[at]=desktop;
}

static void timing(void)
{
    if (hidden) { SetTargetFPS(0); return; }
    // Both desktop GLFW paths implement this flag via swap interval.
    if (g_settings.vsync) SetWindowState(FLAG_VSYNC_HINT);
    else ClearWindowState(FLAG_VSYNC_HINT);
    SetTargetFPS(g_settings.vsync ? 0 : g_settings.fps_cap);
}

static void apply(void)
{
    if (hidden) return;
    if (IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)) ToggleBorderlessWindowed();
    if (IsWindowFullscreen()) ToggleFullscreen();
    int w=g_settings.width,h=g_settings.height;
    if (g_settings.window_mode==BORDERLESS) ToggleBorderlessWindowed();
    else if (g_settings.window_mode==FULLSCREEN)
    {
        ToggleFullscreen();
        SetWindowSize(w,h);
    }
    else
    {
        SetWindowSize(w,h);
        Vector2 origin=GetMonitorPosition(monitor);
        SetWindowPosition((int)origin.x+(desktop.w-w)/2,(int)origin.y+(desktop.h-h)/2);
    }
    timing();
}

void display_init(bool test)
{
    hidden=test;
    refresh();
    if (selected()<0)
    {
        display_defaults(&g_settings);
        if (selected()<0 && (desktop.w<1280 || desktop.h<720))
        {
            g_settings.width=desktop.w;
            g_settings.height=desktop.h;
        }
    }
    if (!hidden && !IsWindowState(FLAG_VSYNC_HINT) && g_settings.vsync)
        SetWindowState(FLAG_VSYNC_HINT);
    if (!hidden) apply();
    else timing();
}

void display_adjust(DisplayOption option,int dir)
{
    if (!dir) return;
    Settings *s=&g_settings;
    switch (option)
    {
        case DISPLAY_CAP:
            if (s->vsync) return;
            s->fps_cap=caps[(display_cap_index(s->fps_cap)+dir+CAP_COUNT)%CAP_COUNT];
            timing();
            break;
        case DISPLAY_VSYNC:
            s->vsync=!s->vsync;
            timing();
            break;
        case DISPLAY_MODE:
            s->window_mode=(s->window_mode+dir+3)%3;
            refresh();
            if (selected()<0) { s->width=desktop.w; s->height=desktop.h; }
            apply();
            break;
        case DISPLAY_RESOLUTION:
        {
            if (s->window_mode==BORDERLESS) return;
            refresh();
            int idx=selected();
            Resolution r=choices[(idx+dir+count)%count];
            s->width=r.w;
            s->height=r.h;
            apply();
        } break;
    }
}

const char *display_value(DisplayOption option)
{
    static const char *names[]={"Windowed","Borderless","Fullscreen"};
    switch (option)
    {
        case DISPLAY_MODE: return names[g_settings.window_mode];
        case DISPLAY_RESOLUTION:
            if (g_settings.window_mode==BORDERLESS) return TextFormat("%d x %d",desktop.w,desktop.h);
            return TextFormat("%d x %d",g_settings.width,g_settings.height);
        case DISPLAY_CAP: return g_settings.fps_cap ? TextFormat("%d",g_settings.fps_cap) : "Unlimited";
        case DISPLAY_VSYNC: return g_settings.vsync ? "On" : "Off";
    }
    return "";
}

// Scale geometry and hit testing together. Draw straight to the display
// framebuffer so text is never resampled from a low-resolution UI texture.
float ui_scale_for(int width,int height,int size)
{
    float fit=fmaxf(.1f,fminf(width/1280.f,height/720.f));
    if (size==UI_CLASSIC || fit<1) return fit;
    // Keep the 720p layout readable. Above that resolution only part of
    // the extra pixel budget goes into text, the rest becomes play space.
    float scale=1+.35f*(fit-1);
    return size==UI_COMPACT ? scale*.85f : scale;
}

float ui_scale(void)
{
    bool game=g.state==GS_PLAYING || g.state==GS_PAUSED ||
              g.state==GS_DEAD || g.state==GS_SETTINGS || g.state==GS_CONTROLS;
    return ui_scale_for(GetScreenWidth(),GetScreenHeight(),
                        game ? g_settings.interface_size : UI_CLASSIC);
}
int ui_width(void) { return (int)ceilf(GetScreenWidth()/ui_scale()); }
int ui_height(void) { return (int)ceilf(GetScreenHeight()/ui_scale()); }
Vector2 ui_mouse(void) { return Vector2Scale(GetMousePosition(),1/ui_scale()); }
void ui_begin(void) { BeginMode2D((Camera2D){.zoom=ui_scale()}); }
