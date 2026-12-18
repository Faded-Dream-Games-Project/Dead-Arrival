// Display frames can contain zero, one or several gameplay ticks. Keep
// edges and mouse motion until consumed, while held inputs repeat.
#include "game.h"

#define TICK_SECONDS (1.0/120.0)
static double pending;
GameInput controls;

void simulation_reset(void)
{
    pending=0;
    controls=(GameInput){0};
}

bool game_pressed(int key)
{
    return key>=0 && key<INPUT_KEYS && controls.pressed[key];
}

void simulation_sample(void)
{
    int keys[]={KEY_SPACE,KEY_ONE,KEY_TWO,KEY_THREE,KEY_FOUR,KEY_V,KEY_F3,
                KEY_F,KEY_E,KEY_G,KEY_R,KEY_Q,hardflash_key(),g_settings.key_shake};
    for (unsigned i=0;i<sizeof(keys)/sizeof(*keys);i++)
    {
        int key=keys[i];
        if (key>0 && key<INPUT_KEYS && IsKeyPressed(key)) controls.pressed[key]=true;
    }
    controls.forward=IsKeyDown(KEY_W)-IsKeyDown(KEY_S);
    controls.strafe=IsKeyDown(KEY_D)-IsKeyDown(KEY_A);
    controls.sprint=IsKeyDown(KEY_LEFT_SHIFT);
    controls.aim=IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
    controls.fire=IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    controls.clicked|=IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    controls.look=Vector2Add(controls.look,GetMouseDelta());
}

void simulation_advance(double dt)
{
    pending+=dt;
    while (pending+1e-10>=TICK_SECONDS && g.state==GS_PLAYING)
    {
        g.time+=(float)TICK_SECONDS;
        game_update_playing((float)TICK_SECONDS);
        pending-=TICK_SECONDS;
        memset(controls.pressed,0,sizeof(controls.pressed));
        controls.look=Vector2Zero();
        controls.clicked=false;
    }
}
