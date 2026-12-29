// Snow Drop first-person animation. All keyframes use a fraction of the
// current cycle, including perk bonuses. The model and inventory share insertion times.
#include "physics.h"

#define DROP_LIMIT 12
#define DROP_LIFE 3.2f

typedef struct Drop {
    Point body;
    float age, spin;
    int model;
    bool active;
} Drop;

static Drop drops[DROP_LIMIT];
static int next_drop;
static double elapsed;

typedef enum { SWEEP, HOOK, RISE, SWAY, DIP, ORBIT } Arc;
typedef struct Cycle {
    const char *id;
    float release, gather, merge, settle;
    float slide, lift, roll, yaw, pitch;
    Arc arc;
    float width, height, twist;
    Color glow;
} Cycle;

// Key the art to the config ID. Changing the shop or config order shouldn't
// move an animation to a different item. The last three values shape the
// passing pose of the moving piece in foreground camera space.
static const Cycle cycles[]={
    // id           beats                  body pose                        hand path
    {"m1911",       .19,.35,.70,.82,   -.075,.114,-.40,.64, .18, SWEEP,-.08,.17, .76,{0}},
    {"dual_1911",   .23,.42,.71,.86,    .031,.094,-.31,.45,-.08, DIP,   .02,.07, .19,{0}},
    {"p08",         .22,.31,.73,.85,   -.046,.092, .51,.76, .07, RISE, -.10,.14,-.98,{0}},
    {"p38",         .16,.32,.66,.80,   -.101,.124,-.23,.46, .22, HOOK, -.03,.13, .52,{0}},
    {"python",      .27,.41,.76,.88,   -.063,.076, .38,.86,-.18, ORBIT,-.04,.22,2.50,{0}},
    {"mp40",        .17,.33,.72,.83,   -.095,.169,-.45,.41, .06, RISE, -.05,.15,-.52,{0}},
    {"thompson",    .21,.37,.69,.87,   -.060,.141, .56,.52,-.08, HOOK, -.06,.19,1.12,{0}},
    {"ppsh",        .25,.39,.78,.90,   -.044,.165, .16,.25, .16, SWAY, -.14,.13,-1.7,{0}},
    {"sten",        .16,.29,.67,.79,   -.035,.145,-.31,.27, .12, SWEEP,-.16,.22, .58,{0}},
    {"type100",     .20,.36,.71,.83,   -.115,.178,-.61,.62, .01, DIP,  -.06,.19, .45,{0}},
    {"stg44",       .23,.35,.76,.86,   -.072,.162, .46,.32, .19, SWEEP,-.12,.16,-.76,{0}},
    {"garand",      .24,.42,.68,.85,   -.044,.121, .38,.56, .13, DIP,  -.08,.21,-.44,{0}},
    {"g43",         .19,.32,.74,.88,   -.106,.155,-.18,.37,-.13, SWAY, -.12,.15, .81,{0}},
    {"carbine",     .16,.30,.64,.78,   -.055,.138, .66,.49,-.06, RISE, -.07,.19, .62,{0}},
    {"kar98k",      .25,.38,.72,.89,   -.109,.115,-.34,.57, .15, HOOK, -.11,.17,-.83,{0}},
    {"mosin",       .28,.43,.78,.91,   -.080,.130, .25,.68,-.11, SWEEP,-.15,.22,1.22,{0}},
    {"trench_gun",  .18,.33,.73,.87,   -.064,.163,-.54,.36, .12, SWAY, -.08,.18,-.78,{0}},
    {"double_barrel",.27,.39,.75,.86,  -.127,.143, .19,.48,-.17, DIP,  -.11,.16,1.45,{0}},
    {"auto5",       .21,.31,.69,.84,   -.085,.122, .59,.39, .03, SWEEP,-.05,.17,-.85,{0}},
    {"bar",         .22,.40,.77,.89,   -.041,.172, .29,.28, .09, RISE, -.15,.18,-.48,{0}},
    {"fg42",        .18,.34,.72,.82,   -.027,.138,-.38,.42,-.07, HOOK, -.16,.22,-.32,{0}},
    {"m1919",       .29,.44,.79,.92,   -.082,.191,-.22,.46, .15, DIP,  -.13,.12, .53,{0}},
    {"ray_gun",     .18,.33,.71,.82,   -.072,.141, .58,.53, .13, ORBIT,-.06,.22,3.8,{255,110,73,255}},
    {"arc_cannon",  .24,.39,.68,.84,   -.112,.164,-.41,.46, .06, HOOK, -.12,.21,-2.8,{131,207,255,255}},
    {"railgun",     .16,.28,.76,.89,   -.043,.156, .77,.32,-.13, SWAY, -.09,.17,2.5,{139,255,184,255}},
    {"decimator",   .27,.43,.74,.85,   -.104,.175,-.51,.64, .14, DIP,  -.14,.15,3.2,{204,158,246,255}},
    {"coldner",     .21,.31,.78,.87,   -.061,.155, .66,.44, .07, ORBIT,-.12,.19,-4.7,{86,219,255,255}}
};

static const Cycle *track(const WeaponSlot *s)
{
    const WeaponDef *d=weapons_get(s->def);
    if (d)
        for (size_t i=0;i<sizeof(cycles)/sizeof(*cycles);++i)
            if (!strcmp(cycles[i].id,d->id)) return &cycles[i];
    return &cycles[0]; // neutral fallback for custom items
}

void reload_drops_reset(void)
{
    memset(drops,0,sizeof(drops));
    next_drop=0;
    elapsed=0;
}

static void drop_part(const WeaponSlot *s, bool left)
{
    Vector3 p=crew_part_origin(s,left);
    Vector3 offset=Vector3Subtract(p,g_camera.position);
    Vector3 dir=Vector3Normalize(offset);
    Vector3 side=Vector3Normalize(Vector3CrossProduct(dir,g_camera.up));
    float drift=weapons_get(s->def)->dual && !left ? 1.23f : -1.23f;
    Vector3 v=Vector3Add(Vector3Scale(side,drift),Vector3Scale(dir,.9f));
    v.y+=.36f;
    // Keep an effect born against a wall on the camera side of it.
    RayCollision wall=map_raycast(&g.map,(Ray){g_camera.position,dir},Vector3Length(offset)+.09f);
    if (wall.hit) p=Vector3Add(g_camera.position,Vector3Scale(dir,fmaxf(.03f,wall.distance-.1f)));
    drops[next_drop]=(Drop){.body={p,Vector3Subtract(p,Vector3Scale(v,PHYSICS_STEP))},
                            .model=s->def,.active=true};
    next_drop=(next_drop+1)%DROP_LIMIT;
}

void reload_drops_update(float dt)
{
    elapsed+=dt;
    while (elapsed>=PHYSICS_STEP)
    {
        elapsed-=PHYSICS_STEP;
        for (int i=0;i<DROP_LIMIT;i++)
        {
            Drop *c=&drops[i];
            if (!c->active) continue;
            c->age+=PHYSICS_STEP;
            if (c->age>=DROP_LIFE) { c->active=false; continue; }
            Surroundings walls;
            physics_nearby(&walls,c->body.pos,.35f);
            physics_advance(&c->body);
            physics_contact(&c->body,&walls,.056f);
            c->spin+=Vector3Distance(c->body.pos,c->body.prev)*7;
        }
    }
}

void reload_drops_draw(void)
{
    for (int i=0;i<DROP_LIMIT;i++)
    {
        Drop *c=&drops[i];
        if (c->active) crew_draw_drop(c->model,c->body.pos,c->spin,clampf((DROP_LIFE-c->age)*1.8f,0,1));
    }
}

void reload_cancel(WeaponSlot *s)
{
    s->reload_t=s->reload_duration=0;
    s->reload_count=s->reload_start=0;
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
    s->reload_start=s->ammo;
    s->reload_count=clampi(weapon_mag_size(s)-s->ammo,0,s->reserve);
    s->reload_t=s->reload_duration=fmaxf(.01f,weapon_reload_time(s));
    sfx_play("reload",.62f,1);
}

bool reload_individual(const WeaponSlot *s)
{
    const WeaponDef *d=weapons_get(s->def);
    return d && (d->cls==WCLASS_SHOTGUN || d->cls==WCLASS_SNIPER || d->dual);
}

// Fractions of the actual perk-adjusted animation, shared with the hands.
// A short reserve or partial reload simply has fewer insertions.
float reload_seat(const WeaponSlot *s,int index)
{
    const WeaponDef *d=weapons_get(s->def);
    if (!s->reload_count || !reload_individual(s)) return track(s)->merge;
    if (d->dual) return index<(s->reload_count+1)/2 ? .415f : .805f;
    if (!strcmp(d->id,"double_barrel"))
        // Bonus capacity from upgrades rides on the second physical shell.
        return s->reload_count==1 ? .685f : index==0 ? .62f : .77f;
    return .235f+.55f*(index+1)/s->reload_count;
}

void reload_update(WeaponSlot *s,float dt)
{
    if (s->reload_t<=0) return;
    if (g_player.sprinting || g_player.riding || s!=&g_player.slots[g_player.cur_slot])
    {
        reload_cancel(s);
        return;
    }
    const Cycle *c=track(s);
    float start=reload_progress(s);
    s->reload_t=fmaxf(0,s->reload_t-dt);
    float t=reload_progress(s);
    if (start<c->release && t>=c->release)
    {
        // Long magazines are retained in the support hand. Never spawn
        // a second copy of a carried part or a whole cylinder as debris.
        const WeaponDef *d=weapons_get(s->def);
        if (d->cls==WCLASS_PISTOL && strcmp(d->id,"python") && !d->dual && !s->reload_start)
            drop_part(s,false);
        sfx_play("box_latch",.48f,1.31f);
    }
    if (start<c->gather && t>=c->gather) sfx_play("weapon_switch",.42f,1.12f);
    int due=0;
    for (int i=0;i<s->reload_count;i++)
    {
        float seat=reload_seat(s,i);
        if (start<seat && t>=seat) due++;
    }
    int add=clampi(due,0,clampi(weapon_mag_size(s)-s->ammo,0,s->reserve));
    if (add>0)
    {
        s->ammo+=add;
        s->reserve-=add;
        sfx_play("reload_end",.65f,1);
    }
    if (start<c->settle && t>=c->settle)
    {
        if (c->glow.a) sfx_play("lamp_charge",.4f,1.44f);
        else sfx_play("box_latch",.24f,.86f);
    }
    if (s->reload_t<=0) reload_cancel(s);
}

static float ease(float a,float b,float t)
{
    float f=clampf((t-a)/(b-a),0,1);
    return f*f*(3-2*f);
}

ReloadPose reload_pose(const WeaponSlot *s)
{
    const Cycle *c=track(s);
    float t=reload_progress(s);
    float present=ease(0,c->release,t)-ease(c->settle,1,t);
    float pull=ease(c->release,c->gather,t);
    float arc=ease(c->gather,c->merge,t);
    float wave=sinf(arc*PI);
    float echo=ease(c->merge,c->settle,t)-ease(c->settle,1,t);
    ReloadPose pose={0};
    pose.weight=ease(0,c->release,t)-ease(c->merge,.99f,t);
    pose.roll=c->roll*(present-.47f*echo);
    pose.yaw=c->yaw*present;
    pose.pitch=c->pitch*present-.11f*echo;
    pose.shift=(Vector3){c->slide*present,c->lift*present-.036f*echo,-.087f*present};
    pose.detached=t>=c->release && t<c->merge;
    pose.carry=t>=c->gather && t<c->merge;
    // The local path starts and ends at the painted piece's pivot.
    pose.away=pull-arc;
    pose.offset=(Vector3){c->width*wave,c->height*wave,.075f*wave};
    pose.twist=c->twist*wave;
    pose.glow=c->glow;
    pose.pulse=c->glow.a ? echo : 0;
    float sway=sinf(arc*2*PI);
    switch (c->arc)
    {
        case SWEEP:
            pose.yaw+=.17f*wave;
            pose.offset.x+=.052f*sway;
            break;
        case HOOK:
            pose.roll-=.31f*wave;
            pose.offset.y-=.074f*sway;
            pose.offset.x-=.082f*wave*wave;
            break;
        case RISE:
            pose.pitch+=.17f*wave;
            pose.offset.y+=.078f*sway;
            pose.offset.x-=.077f*sway;
            break;
        case SWAY:
            pose.yaw+=.19f*sway;
            pose.offset.z-=.18f*wave;
            pose.twist+=.41f*sway;
            break;
        case DIP:
            pose.shift.y-=.074f*wave;
            pose.roll+=.15f*sway;
            pose.offset.z+=.082f*wave;
            pose.offset.x-=.047f*sway;
            break;
        case ORBIT:
            pose.offset.x+=.084f*sway;
            pose.offset.y-=.068f*sinf(arc*3*PI);
            pose.roll+=.24f*wave;
            break;
    }
    return pose;
}
