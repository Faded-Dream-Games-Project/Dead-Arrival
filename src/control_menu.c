// The Controls page owns its focus while Settings remembers its return target.
#include "game.h"

enum { LOOK, ZOOM, CROUCH_MODE, PRONE_MODE, AIM_MODE, FIRST_BIND,
       RESET=FIRST_BIND+ACTION_COUNT, BACK, ROWS };
static int focus, capture, conflict, down, down_dir;
static const Color ink={12,25,34,244}, frosted={186,217,225,255}, accent={249,143,72,255};

void control_menu_open(void)
{
    g.state=GS_CONTROLS;
    focus=LOOK;
    capture=conflict=down=-1;
}

static Rectangle row(int i)
{
    int x=(ui_width()-1112)/2, y=(ui_height()-720)/2;
    if (i<=ZOOM) return (Rectangle){x+i*246,y+131,236,56};
    if (i<FIRST_BIND) return (Rectangle){x+492+(i-CROUCH_MODE)*210,y+131,200,56};
    if (i==BACK) return (Rectangle){x,y+606,160,50};
    if (i==RESET) return (Rectangle){x+876,y+606,236,50};
    int a=i-FIRST_BIND;
    return (Rectangle){x+376*(a/8),y+243+43*(a%8),360,39};
}

static Rectangle swap_button(bool yes)
{
    return (Rectangle){ui_width()/2+(yes ? 10 : -192),ui_height()/2+27,182,46};
}

static void save_controls(void)
{
    if (!g.autotest) settings_save(&g_settings);
}

static void capture_key(int code)
{
    for (int i=0;i<ACTION_COUNT;i++)
    {
        if (i!=capture && g_settings.binding[i]==code)
        {
            conflict=i;
            return;
        }
    }
    g_settings.binding[capture]=code;
    save_controls();
    capture=-1;
}

static void resolve_conflict(bool swap)
{
    if (swap && g_settings.binding[capture]!=KEY_ESCAPE)
    {
        int old=g_settings.binding[capture];
        g_settings.binding[capture]=g_settings.binding[conflict];
        g_settings.binding[conflict]=old;
        save_controls();
    }
    conflict=capture=-1;
}

static void move_focus(int x,int y)
{
    if (focus<FIRST_BIND)
    {
        if (x) focus=(focus+x+FIRST_BIND)%FIRST_BIND;
        else if (y<0) focus=focus<2 ? BACK : RESET;
        else if (y>0) focus=FIRST_BIND+8*(focus/2);
    }
    else if (focus>=RESET)
    {
        if (x) focus=focus==RESET ? BACK : RESET;
        else if (y) focus=y>0 ? LOOK : FIRST_BIND+(focus==BACK ? 7 : 23);
    }
    else
    {
        int a=focus-FIRST_BIND, col=a/8;
        if (x) focus=FIRST_BIND+(a+x*8+ACTION_COUNT)%ACTION_COUNT;
        else if (y<0 && a%8==0) focus=col*2;
        else if (y>0 && a%8==7) focus=col==2 ? RESET : BACK;
        else focus+=y;
    }
}

static bool activate(int i,int dir)
{
    switch (i)
    {
        case LOOK: case ZOOM:
        {
            float *v=i==LOOK ? &g_settings.sensitivity : &g_settings.aim_sensitivity;
            *v=clampf(*v+.1f*dir,.2f,6);
        } break;
        case CROUCH_MODE: g_settings.toggle_crouch=!g_settings.toggle_crouch; break;
        case PRONE_MODE: g_settings.toggle_prone=!g_settings.toggle_prone; break;
        case AIM_MODE: g_settings.toggle_aim=!g_settings.toggle_aim; break;
        case RESET: controls_defaults(&g_settings); g_player.aim_latched=false; break;
        case BACK: return true;
        default:
            capture=i-FIRST_BIND;
            while (GetKeyPressed()) {} // discard the Enter that opened capture
            return false;
    }
    save_controls();
    return false;
}

bool control_menu_update(void)
{
    Vector2 mouse=ui_mouse();
    bool press=IsMouseButtonPressed(MOUSE_BUTTON_LEFT), release=IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
    bool enter=IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    bool esc=IsKeyPressed(KEY_ESCAPE);
    if (conflict>=0)
    {
        if (esc || (press && CheckCollisionPointRec(mouse,swap_button(false)))) resolve_conflict(false);
        else if (enter || (press && CheckCollisionPointRec(mouse,swap_button(true)))) resolve_conflict(true);
        return false;
    }
    if (capture>=0)
    {
        if (esc) { capture=-1; return false; }
        int key=GetKeyPressed();
        if (key>=KEY_SPACE && key<=KEY_KB_MENU) capture_key(key);
        else for (int i=0;i<=MOUSE_BUTTON_BACK;i++)
            if (IsMouseButtonPressed(i)) { capture_key(MOUSE_BIND+i); break; }
        return false;
    }
    if (esc || IsKeyPressed(KEY_BACKSPACE)) return true;
    int x=(IsKeyPressed(KEY_RIGHT)||IsKeyPressed(KEY_D))-(IsKeyPressed(KEY_LEFT)||IsKeyPressed(KEY_A));
    int y=(IsKeyPressed(KEY_DOWN)||IsKeyPressed(KEY_S))-(IsKeyPressed(KEY_UP)||IsKeyPressed(KEY_W));
    move_focus(x,y);
    if (enter || IsKeyPressed(KEY_SPACE)) return activate(focus,1);
    if (IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_EQUAL))
        if (focus<=ZOOM) return activate(focus,IsKeyPressed(KEY_MINUS) ? -1 : 1);
    if (press) down=-1;
    for (int i=0;i<ROWS;i++)
    {
        Rectangle r=row(i);
        if (!CheckCollisionPointRec(mouse,r)) continue;
        if (press || Vector2LengthSqr(GetMouseDelta())>0) focus=i;
        int dir=i<=ZOOM && mouse.x<r.x+r.width-75 ? -1 : 1;
        if (press) { down=i; down_dir=dir; }
        if (release && down==i && down_dir==dir)
        {
            down=-1;
            return activate(i,dir);
        }
    }
    if (release) down=-1;
    return false;
}

static void centered(const char *s,Rectangle r,int size,Color c)
{
    DrawText(s,r.x+(r.width-MeasureText(s,size))/2,r.y+(r.height-size)/2,size,c);
}

void control_menu_draw(void)
{
    int x=(ui_width()-1112)/2, y=(ui_height()-720)/2;
    DrawText("SETTINGS   /   INPUT",x,y+43,16,accent);
    DrawText("CONTROLS",x,y+70,40,RAYWHITE);
    const char *notes="Arrows   Move      Enter   Select      - / +   Sensitivity";
    DrawText(notes,x+1112-MeasureText(notes,16),y+91,16,frosted);
    const char *headings[]={"MOVEMENT","COMBAT","EQUIPMENT"};
    for (int i=0;i<3;i++)
    {
        DrawRectangle(x+376*i,y+211,4,18,accent);
        DrawText(headings[i],x+376*i+14,y+212,17,frosted);
    }
    const char *labels[]={"LOOK","AIM LOOK","CROUCH","PRONE","AIM"};
    bool modes[]={g_settings.toggle_crouch,g_settings.toggle_prone,g_settings.toggle_aim};
    for (int i=0;i<ROWS;i++)
    {
        Rectangle r=row(i);
        bool active=focus==i;
        DrawRectangleRec(r,active ? (Color){42,68,80,252} : ink);
        if (active) DrawRectangle(r.x,r.y,4,r.height,accent);
        if (i<FIRST_BIND)
        {
            DrawText(labels[i],r.x+14,r.y+20,16,frosted);
            if (i<=ZOOM)
            {
                float v=i==LOOK ? g_settings.sensitivity : g_settings.aim_sensitivity;
                centered(TextFormat("%.1f",v),(Rectangle){r.x+133,r.y,56,56},20,WHITE);
                for (int j=0;j<2;j++)
                {
                    Rectangle b={r.x+99+j*92,r.y+10,36,36};
                    DrawRectangleRec(b,Fade(frosted,CheckCollisionPointRec(ui_mouse(),b) ? .36f : .12f));
                    centered(j ? "+" : "-",b,22,accent);
                }
            }
            else DrawText(modes[i-CROUCH_MODE] ? "Toggle" : "Hold",r.x+108,r.y+19,18,WHITE);
        }
        else if (i>=RESET)
            centered(i==BACK ? "Esc    Back" : "Reset to defaults",r,18,active ? accent : WHITE);
        else
        {
            int a=i-FIRST_BIND;
            DrawText(action_label(a),r.x+16,r.y+11,17,active ? WHITE : frosted);
            Rectangle b={r.x+211,r.y+5,141,29};
            DrawRectangleRec(b,capture==a ? accent : (Color){5,14,22,210});
            centered(capture==a ? "Press a key" : binding_label(a),b,16,capture==a ? BLACK : WHITE);
        }
    }
    const char *hint=capture<0 ? "Select an action to rebind it. Esc always goes back." :
                                "Press a key or mouse button. Esc cancels.";
    DrawText(hint,x+182,y+623,16,frosted);
    if (conflict>=0)
    {
        int cx=ui_width()/2, cy=ui_height()/2;
        DrawRectangle(0,0,ui_width(),ui_height(),Fade(BLACK,.74f));
        DrawRectangle(cx-316,cy-99,632,198,ink);
        DrawRectangle(cx-316,cy-99,632,4,accent);
        centered("Binding already used",(Rectangle){cx-316,cy-76,632,35},26,WHITE);
        bool reserved=g_settings.binding[capture]==KEY_ESCAPE;
        const char *s=reserved ? "Esc stays available for Back. Choose an unused pause key." :
                        TextFormat("%s is bound to %s. Swap with %s?",binding_label(conflict),
                                   action_label(conflict),action_label(capture));
        centered(s,(Rectangle){cx-316,cy-32,632,40},17,frosted);
        DrawRectangleRec(swap_button(true),accent);
        DrawRectangleLinesEx(swap_button(false),1,frosted);
        centered("Esc   Cancel",swap_button(false),17,WHITE);
        centered(reserved ? "Enter   OK" : "Enter   Swap",swap_button(true),17,BLACK);
    }
}
