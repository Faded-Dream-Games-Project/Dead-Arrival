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

bool game_pressed(Action action)
{
    return controls.pressed[action];
}

void simulation_sample(void)
{
    for (int i=0;i<ACTION_COUNT;i++) controls.pressed[i]|=binding_pressed(i);
    controls.forward=binding_down(ACT_FORWARD)-binding_down(ACT_BACK);
    controls.strafe=binding_down(ACT_RIGHT)-binding_down(ACT_LEFT);
    controls.sprint=binding_down(ACT_SPRINT);
    controls.crouch=binding_down(ACT_CROUCH);
    controls.prone=binding_down(ACT_PRONE);
    controls.aim=binding_down(ACT_AIM);
    controls.fire=binding_down(ACT_FIRE);
    controls.clicked=game_pressed(ACT_FIRE);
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
