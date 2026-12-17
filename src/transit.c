// North Junction service. A single physical car follows a repeating timetable.
// Stops 0→1→0→2 correspond to Central, Foundry, Central and Rime Basin.
#include "game.h"

typedef struct {
    int leg;                    // last stop in the service cycle
    bool moving, leaving_car;
    float elapsed, slide;
    Vector3 entry;
    float boarding;
    int side;
    Vector3 car;
    float yaw;
} Service;
static Service line;
static const int stops[] = {0,1,0,2};
static const char *names[] = {"Central","Foundry","Rime Basin"};
static const float door_time = .62f;

static int cycle(void) { return g.map.junction ? 4 : 2; }
static int stop(int ahead) { return stops[(line.leg+ahead)%cycle()]; }
static float travel(void) { return g.map.junction ? fmaxf(3,g.map.ride_period) : 6; }
static float dwell(void) { return fmaxf(3,g.map.ride_wait); }
static Vector3 platform(int id)
{
    return id==0 ? g.map.ride_a : id==1 ? g.map.ride_b : g.map.ride_c;
}

static Vector3 center(int id)
{
    Vector3 at = platform(id);
    if (g.map.junction) at.x -= 3.4f;
    return at;
}

static float ease(float t)
{
    t = clampf(t,0,1);
    return t*t*(3-2*t);
}

// Same turnout curve as the sleepers and rails built in Blender.
static Vector3 route(int from, int to, float t)
{
    Vector3 a=center(from), b=center(to);
    Vector3 p=Vector3Lerp(a,b,t);
    if (g.map.junction) p.x=lerpf(a.x,b.x,ease((t-.21f)/.58f));
    return p;
}

const char *ride_destination(void) { return names[stop(1)]; }
bool player_riding_train(void) { return g_player.riding; }
float ride_speed_now(void) { return 7; }
bool ride_train_at_station(void)
{
    return g.map.has_ride && !line.moving && line.slide>.94f && dwell()-line.elapsed>1;
}

Vector3 ride_board_pos(void)
{
    Vector3 p=platform(stop(0));
    if (g.map.junction && g_player.pos.x<line.car.x) p.x-=6.8f;
    return p;
}

bool player_try_board(void)
{
    if (!ride_train_at_station() || g_player.riding || player_is_down() ||
        player_on_rails() || g_player.collapsed) return false;
    Vector3 p=ride_board_pos();
    if (Vector3Distance(p,g_player.pos)>2.65f || fabsf(g_player.pos.y-p.y)>1.1f) return false;
    line.side=p.x>=line.car.x ? 1 : -1;
    g_player.riding=true;
    line.entry=g_player.pos;
    line.boarding=0;
    g_player.vel=(Vector3){0};
    g_player.ads=false;
    sfx_play("step_concrete_0",.56f,.92f);
    return true;
}

void ride_reset(void)
{
    line=(Service){.moving=true,.leg=cycle()-1,.side=1};
    line.car=center(stop(0));
    g_player.riding=false;
}

static void passenger(Vector3 p)
{
    Vector3 delta=Vector3Subtract(p,g_player.pos);
    g_player.pos=p;
    g_camera.position=Vector3Add(g_camera.position,delta);
    g_camera.target=Vector3Add(g_camera.target,delta);
}

void ride_update(float dt)
{
    if (!g.map.has_ride) return;
    line.elapsed+=dt;
    if (line.moving)
    {
        float t=ease(line.elapsed/travel());
        int from=stop(0),to=stop(1);
        line.car=route(from,to,t);
        Vector3 tangent=Vector3Subtract(route(from,to,t+.001f),route(from,to,t-.001f));
        line.yaw=atan2f(tangent.x,tangent.z);
        if (from==0) line.yaw+=PI;
        if (g_player.riding)
        {
            Vector3 p=line.car;
            p.y+=.10f+.012f*sinf(t*132)*sinf(t*PI);
            passenger(p);
        }
        if (line.elapsed>=travel())
        {
            line.leaving_car=g_player.riding;
            line.leg=(line.leg+1)%cycle();
            line.elapsed=0;
            line.moving=false;
            line.yaw=0;
            line.car=center(stop(0));
            sfx_play_at("station_bell",line.car,.84f);
            sfx_play_at("door_open",line.car,.57f);
        }
        return;
    }
    float left=dwell()-line.elapsed;
    line.slide=ease(fminf(left,line.elapsed)/door_time);
    if (g_player.riding)
    {
        if (line.leaving_car)
        {
            Vector3 p=line.car;
            p.y+=.1f;
            Vector3 landing=platform(stop(0));
            if (g.map.junction && line.side<0) landing.x-=6.8f;
            float t=ease((line.elapsed-.45f)/.61f);
            passenger(Vector3Lerp(p,landing,t));
            if (t>=1)
            {
                line.leaving_car=false;
                g_player.riding=false;
                g_player.on_ground=true;
                g_player.vel=(Vector3){0};
                sfx_play("step_concrete_2",.58f,.96f);
            }
        }
        else
        {
            line.boarding=fminf(1,line.boarding+dt/.48f);
            Vector3 p=line.car;
            p.y+=.1f;
            passenger(Vector3Lerp(line.entry,p,ease(line.boarding)));
        }
    }
    if (left<=1 && left+dt>1) sfx_play_at("station_bell",line.car,.63f);
    if (left<=0)
    {
        line.slide=0;
        line.moving=true;
        line.elapsed=0;
        sfx_play_at("rail_motor",line.car,.92f);
    }
}

void ride_draw(void)
{
    if (g.map.has_ride) crew_train(line.car,line.yaw,line.slide);
}

void ride_hud(void)
{
    if (!g.map.has_ride) return;
    int near=-1;
    float best=15;
    for (int i=0;i<(g.map.junction?3:2);i++)
    {
        Vector3 p=center(i);
        float d=v3_dist_xz(g_player.pos,p);
        if (fabsf(g_player.pos.y-p.y)<1.9f && d<best) { best=d; near=i; }
    }
    if (near<0 && !g_player.riding) return;
    int next=stop(1);
    float remaining=(line.moving ? travel() : dwell())-line.elapsed;
    char label[144];
    if (g_player.riding)
    {
        if (line.leaving_car)
            snprintf(label,sizeof(label),"Arriving at %s",names[stop(0)]);
        else snprintf(label,sizeof(label),"%s    /    %s in %ds",names[next],
                      line.moving ? "Arrival" : "Departure",(int)ceilf(remaining));
    }
    else if (!line.moving && stop(0)==near)
        snprintf(label,sizeof(label),"%s   >   %s     %s   %ds",names[near],names[next],
                 remaining<1 ? "Closing" : "Departs in",(int)ceilf(remaining));
    else
    {
        float eta=remaining+(line.moving?0:travel());
        int ahead=1;
        while (ahead<cycle() && stop(ahead)!=near) { eta+=travel()+dwell(); ahead++; }
        next=stop(ahead+1);
        snprintf(label,sizeof(label),"%s    /    Next service to %s in %ds",names[near],names[next],(int)ceilf(eta));
    }
    Color tone=(next==1 || (!next && stop(0)==1)) ? (Color){255,178,78,255} : (Color){116,222,247,255};
    int width=MeasureText(label,18)+42, x=(GetScreenWidth()-width)/2, y=GetScreenHeight()-191;
    DrawRectangle(x,y,width,34,(Color){5,14,20,225});
    DrawRectangle(x,y,5,34,tone);
    DrawText(label,x+21,y+8,18,tone);
}
