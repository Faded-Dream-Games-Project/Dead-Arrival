// Snow Drop's fictional energy cells. A single clock drives the foreground
// pose, loose cell, sound cues, HUD and the inventory transaction.
#include "physics.h"
#include "rlgl.h"

#define CELL_LIMIT 12
#define CELL_LIFE 3.2f

typedef struct Cell {
    Point body;
    float age, spin;
    Color light;
    bool active;
} Cell;

static Cell cells[CELL_LIMIT];
static int next_cell;
static double elapsed;

typedef struct Cycle {
    float release, gather, merge, pulse;
    float tilt, lift, swing;
    Color color;
} Cycle;

static const Cycle cycles[]={
    {.18f,.33f,.71f,.82f, .58f,.065f,.12f,{255,174,74,255}},
    {.24f,.39f,.68f,.84f,-.41f,.099f,.15f,{132,240,188,255}},
    {.16f,.28f,.76f,.89f, .77f,.072f,.18f,{255,113,80,255}},
    {.27f,.43f,.74f,.85f,-.51f,.11f,.06f,{204,158,246,255}},
    {.21f,.31f,.78f,.87f, .66f,.094f,.11f,{86,219,255,255}}
};

static int style(const WeaponSlot *s)
{
    const WeaponDef *d=weapons_get(s->def);
    if (!d) return 0;
    if (d->freeze) return 4;
    if (d->cls==WCLASS_SPECIAL) return 3;
    return (s->def+(int)d->cls)%3;
}

void cells_reset(void)
{
    memset(cells,0,sizeof(cells));
    next_cell=0;
    elapsed=0;
}

static void drop_cell(Color color)
{
    Vector3 look=Vector3Normalize(Vector3Subtract(g_camera.target,g_camera.position));
    Vector3 side=Vector3Normalize(Vector3CrossProduct(look,g_camera.up));
    Vector3 up=Vector3CrossProduct(side,look);
    Vector3 p=Vector3Add(g_camera.position,Vector3Scale(look,.54f));
    p=Vector3Subtract(p,Vector3Scale(up,.1f));
    Vector3 v=Vector3Add(Vector3Scale(side,-1.23f),Vector3Scale(look,.9f));
    v.y+=.36f;
    // Keep an effect born against a wall on the camera side of it.
    RayCollision wall=map_raycast(&g.map,(Ray){g_camera.position,look},.64f);
    if (wall.hit) p=Vector3Add(g_camera.position,Vector3Scale(look,fmaxf(.03f,wall.distance-.1f)));
    cells[next_cell]=(Cell){.body={p,Vector3Subtract(p,Vector3Scale(v,PHYSICS_STEP))},
                            .light=color,.active=true};
    next_cell=(next_cell+1)%CELL_LIMIT;
}

void cells_update(float dt)
{
    elapsed+=dt;
    while (elapsed>=PHYSICS_STEP)
    {
        elapsed-=PHYSICS_STEP;
        for (int i=0;i<CELL_LIMIT;i++)
        {
            Cell *c=&cells[i];
            if (!c->active) continue;
            c->age+=PHYSICS_STEP;
            if (c->age>=CELL_LIFE) { c->active=false; continue; }
            Surroundings walls;
            physics_nearby(&walls,c->body.pos,.35f);
            physics_advance(&c->body);
            physics_contact(&c->body,&walls,.056f);
            c->spin+=Vector3Distance(c->body.pos,c->body.prev)*7;
        }
    }
}

static void prism(Vector3 p,float angle,float scale,Color color,float alpha)
{
    rlPushMatrix();
    rlTranslatef(p.x,p.y,p.z);
    rlRotatef(angle*RAD2DEG,0,0,1);
    rlScalef(scale,scale,scale);
    DrawCube(Vector3Zero(),.061f,.123f,.045f,Fade((Color){33,46,53,255},alpha));
    for (int i=-1;i<=1;i++)
    {
        DrawCube((Vector3){0,.032f*i,0},.065f,.016f,.049f,Fade(color,alpha));
        if (i) DrawCube((Vector3){0,.059f*i,0},.068f,.011f,.052f,Fade(LIGHTGRAY,alpha));
    }
    rlPopMatrix();
}

void cells_draw(void)
{
    for (int i=0;i<CELL_LIMIT;i++)
    {
        Cell *c=&cells[i];
        if (c->active) prism(c->body.pos,c->spin,1,c->light,clampf((CELL_LIFE-c->age)*1.8f,0,1));
    }
}

void reload_cancel(WeaponSlot *s)
{
    s->reload_t=s->reload_duration=0;
}

float reload_progress(const WeaponSlot *s)
{
    if (s->reload_duration<=0) return 0;
    return clampf(1-s->reload_t/s->reload_duration,0,1);
}

void player_reload_current(void)
{
    WeaponSlot *s=&g_player.slots[g_player.cur_slot];
    if (!weapons_get(s->def) || s->reload_t>0 || s->ammo>=weapon_mag_size(s) ||
        s->reserve<=0 || g_player.sprinting || g_player.drink_t>0 || g_player.knife_t>0) return;
    s->reload_t=s->reload_duration=fmaxf(.01f,weapon_reload_time(s));
    sfx_play("reload",.62f,1);
}

void reload_update(WeaponSlot *s,float dt)
{
    if (s->reload_t<=0) return;
    if (g_player.sprinting || g_player.riding || s!=&g_player.slots[g_player.cur_slot])
    {
        reload_cancel(s);
        return;
    }
    const Cycle *c=&cycles[style(s)];
    float start=reload_progress(s);
    s->reload_t=fmaxf(0,s->reload_t-dt);
    float t=reload_progress(s);
    if (start<c->release && t>=c->release)
    {
        drop_cell(c->color);
        sfx_play("box_latch",.48f,1.31f);
    }
    if (start<c->gather && t>=c->gather) sfx_play("weapon_switch",.42f,1.12f);
    if (start<c->merge && t>=c->merge)
    {
        int need=clampi(weapon_mag_size(s)-s->ammo,0,s->reserve);
        s->ammo+=need;
        s->reserve-=need;
        sfx_play("reload_end",.65f,1);
    }
    if (start<c->pulse && t>=c->pulse) sfx_play("lamp_charge",.4f,1.44f);
    if (s->reload_t<=0) reload_cancel(s);
}

static float ease(float a,float b,float t)
{
    float f=clampf((t-a)/(b-a),0,1);
    return f*f*(3-2*f);
}

ReloadPose reload_pose(const WeaponSlot *s)
{
    int id=style(s);
    const Cycle *c=&cycles[id];
    float t=reload_progress(s);
    float present=ease(0,c->release,t)-ease(c->pulse,1,t);
    float pull=ease(c->release,c->gather,t);
    float arc=ease(c->gather,c->merge,t);
    float wave=sinf(arc*PI);
    float pulse=ease(c->merge,c->pulse,t)-ease(c->pulse,.96f,t);
    ReloadPose pose={0};
    pose.weight=ease(0,c->release,t)-ease(c->merge,.99f,t);
    pose.roll=c->tilt*present+.21f*pulse;
    pose.yaw=c->swing*present+wave*.15f;
    pose.shift=(Vector3){-.093f*present,c->lift*present-.047f*pulse,-.078f*present};
    pose.hand=(Vector3){-.025f,-.102f,-.53f};
    pose.hand.y-=.31f*(pull-arc);
    pose.hand.x-=.217f*(pull-arc);
    pose.angle=arc*PI*2;
    switch (id)
    {
        case 0: pose.hand.x-=.09f*wave; pose.hand.y+=.12f*wave; break;
        case 1: pose.hand.x+=.12f*wave; pose.angle=-1.5f*wave; break;
        case 2: pose.hand.z-=.21f*wave; pose.hand.y+=.05f*sinf(arc*PI*4); break;
        case 3: pose.hand.x+=.085f*sinf(arc*PI*3); pose.hand.y+=.2f*wave; break;
        case 4: pose.hand.y+=.22f*wave; pose.hand.x-=.08f*wave; pose.angle*=-2; break;
    }
    pose.size=t<c->release ? present : ease(c->gather-.04f,c->gather+.08f,t)*(1-ease(c->merge-.04f,c->merge+.025f,t));
    pose.glow=c->color;
    pose.pulse=pulse;
    return pose;
}

void reload_draw_cell(ReloadPose pose)
{
    Vector3 at=Vector3Add(pose.hand,(Vector3){0,.055f,-.045f});
    if (pose.size>.01f) prism(at,pose.angle,pose.size,pose.glow,1);
    if (pose.pulse>.01f)
        DrawCircle3D(at,.04f+.064f*pose.pulse,(Vector3){0,1,0},24,Fade(pose.glow,pose.pulse));
}
