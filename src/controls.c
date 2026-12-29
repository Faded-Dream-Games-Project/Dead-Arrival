// One set of bindings for every difficulty. Mouse codes are kept separate
// from keyboard key codes so either device can drive any action.
#include "game.h"

static const struct { const char *id,*label; int key; } actions[ACTION_COUNT]={
    [ACT_FORWARD]={"forward","Forward",KEY_W}, [ACT_BACK]={"backward","Backward",KEY_S},
    [ACT_LEFT]={"left","Strafe left",KEY_A}, [ACT_RIGHT]={"right","Strafe right",KEY_D},
    [ACT_SPRINT]={"sprint","Sprint",KEY_LEFT_SHIFT}, [ACT_JUMP]={"jump","Jump",KEY_SPACE},
    [ACT_CROUCH]={"crouch","Crouch",KEY_C}, [ACT_PRONE]={"prone","Prone",KEY_Z},
    [ACT_FIRE]={"fire","Fire",MOUSE_BIND+MOUSE_BUTTON_LEFT},
    [ACT_AIM]={"aim","Aim",MOUSE_BIND+MOUSE_BUTTON_RIGHT},
    [ACT_RELOAD]={"reload","Reload",KEY_R}, [ACT_KNIFE]={"knife","Knife",KEY_V},
    [ACT_KNIFE_ALT]={"knife_alt","Knife (alt)",KEY_F3}, [ACT_GRENADE]={"grenade","Grenade",KEY_G},
    [ACT_USE]={"use","Interact",KEY_F}, [ACT_USE_ALT]={"use_alt","Interact (alt)",KEY_E},
    [ACT_CYCLE]={"cycle","Next weapon",KEY_Q}, [ACT_SLOT1]={"slot1","Weapon 1",KEY_ONE},
    [ACT_SLOT2]={"slot2","Weapon 2",KEY_TWO}, [ACT_SLOT3]={"slot3","Weapon 3",KEY_THREE},
    [ACT_SLOT4]={"slot4","Weapon 4",KEY_FOUR}, [ACT_LIGHT]={"light","Flashlight",KEY_L},
    [ACT_SHAKE]={"shake","Charge light",KEY_T}, [ACT_PAUSE]={"pause","Pause",KEY_ESCAPE}
};

const char *action_label(Action a) { return actions[a].label; }

void controls_defaults(Settings *s)
{
    s->sensitivity=s->aim_sensitivity=1.6f;
    s->invert_y=false;
    s->toggle_crouch=false;
    s->toggle_aim=true;
    s->toggle_prone=true;
    for (int i=0;i<ACTION_COUNT;i++) s->binding[i]=actions[i].key;
}

bool controls_read(Settings *s,const char *key,const char *value)
{
    if (!strcmp(key,"toggle_crouch")) s->toggle_crouch=cfg_bool(value);
    else if (!strcmp(key,"toggle_prone")) s->toggle_prone=cfg_bool(value);
    else if (!strcmp(key,"toggle_aim")) s->toggle_aim=cfg_bool(value);
    else if (!strncmp(key,"key_",4))
    {
        int code=atoi(value);
        if (!((code>=KEY_SPACE && code<=KEY_KB_MENU) ||
              (code>=MOUSE_BIND && code<=MOUSE_BIND+MOUSE_BUTTON_BACK))) return false;
        for (int i=0;i<ACTION_COUNT;i++)
            if (!strcmp(key+4,actions[i].id) && (code!=KEY_ESCAPE || i==ACT_PAUSE))
            {
                s->binding[i]=code;
                return true;
            }
        return false;
    }
    else return false;
    return true;
}

void controls_write(const Settings *s,FILE *f)
{
    fprintf(f,"controls_version = 3\naim_sensitivity = %.3f\ntoggle_crouch = %d\ntoggle_prone = %d\ntoggle_aim = %d\n",
            s->aim_sensitivity,s->toggle_crouch,s->toggle_prone,s->toggle_aim);
    for (int i=0;i<ACTION_COUNT;i++) fprintf(f,"key_%s = %d\n",actions[i].id,s->binding[i]);
}

bool binding_pressed(Action a)
{
    int k=g_settings.binding[a];
    return k>=MOUSE_BIND ? IsMouseButtonPressed(k-MOUSE_BIND) : IsKeyPressed(k);
}

bool binding_down(Action a)
{
    int k=g_settings.binding[a];
    return k>=MOUSE_BIND ? IsMouseButtonDown(k-MOUSE_BIND) : IsKeyDown(k);
}

const char *binding_label(Action a)
{
    static const char *mouse[]={"LMB","RMB","Middle","Side","Extra","Mouse Fwd","Mouse Back"};
    int k=g_settings.binding[a];
    if (k>=MOUSE_BIND && k<=MOUSE_BIND+MOUSE_BUTTON_BACK) return mouse[k-MOUSE_BIND];
    if (k>=KEY_F1 && k<=KEY_F12) return TextFormat("F%d",1+k-KEY_F1);
    if (k>=KEY_KP_0 && k<=KEY_KP_9) return TextFormat("Num %d",k-KEY_KP_0);
    switch (k)
    {
        case KEY_LEFT_SHIFT: return "L Shift"; case KEY_RIGHT_SHIFT: return "R Shift";
        case KEY_LEFT_CONTROL: return "L Ctrl"; case KEY_RIGHT_CONTROL: return "R Ctrl";
        case KEY_LEFT_ALT: return "L Alt"; case KEY_RIGHT_ALT: return "R Alt";
        case KEY_ESCAPE: return "Esc"; case KEY_SPACE: return "Space";
        case KEY_ENTER: return "Enter"; case KEY_KP_ENTER: return "Num Enter";
        case KEY_TAB: return "Tab"; case KEY_BACKSPACE: return "Backspace";
        case KEY_LEFT: return "Left"; case KEY_RIGHT: return "Right";
        case KEY_UP: return "Up"; case KEY_DOWN: return "Down";
        case KEY_HOME: return "Home"; case KEY_END: return "End";
        case KEY_INSERT: return "Insert"; case KEY_DELETE: return "Delete";
        case KEY_CAPS_LOCK: return "Caps Lock";
        case KEY_PAGE_UP: return "Page Up"; case KEY_PAGE_DOWN: return "Page Down";
        default: return k>=33 && k<=126 ? TextFormat("%c",k) : TextFormat("Key %d",k);
    }
}
