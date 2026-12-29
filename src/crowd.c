// Planar character contacts. Static geometry is authoritative, so every
// correction is checked against the walls before it can move an actor.
#include "game.h"

#define CELL_SIZE  1.0f
#define GRID_SIDE  32
#define SOLVER_PASSES  5
#define CONTACT_SLOP .001f

static bool solid(const Zombie *z)
{
    return z->active && z->state!=ZSTATE_DYING &&
           !(z->state==ZSTATE_RISING && z->pos.y<z->grave_y-.8f);
}

static bool player_contact(const Zombie *z)
{
    return solid(z) && !g_player.riding &&
           z->pos.y < g_player.pos.y+player_height()-.12f &&
           g_player.pos.y < z->pos.y+zombie_height(z)-.12f;
}

static Vector3 penetration(Vector3 a, Vector3 b, float radius)
{
    Vector3 n={a.x-b.x,0,a.z-b.z};
    float d2=n.x*n.x+n.z*n.z;
    if (d2>=radius*radius) return Vector3Zero();
    if (d2<.0000001f) return (Vector3){radius,0,0};
    float d=sqrtf(d2);
    return Vector3Scale(n,(radius-d+CONTACT_SLOP)/d);
}

static bool move_contact(Vector3 *pos, Vector3 offset, float r, float h)
{
    Vector3 next=Vector3Add(*pos,offset);
    if (!map_body_fits(&g.map,next,r,h)) return false;
    *pos=next;
    return true;
}

// The one moving player checks at most 48 slots. Remove only inward
// velocity so strafing can round a stationary or frozen zombie.
void crowd_block_player(const Zombie *actors, Vector3 before)
{
    for (int pass=0; pass<3; ++pass)
    {
        bool moved=false;
        for (int i=0; i<MAX_ZOMBIES; ++i)
        {
            const Zombie *z=&actors[i];
            if (!player_contact(z)) continue;
            Vector3 offset=penetration(g_player.pos,z->pos,player_radius()+ZOMBIE_RADIUS);
            if (!offset.x && !offset.z) continue;
            Vector3 n=Vector3Normalize(offset);
            float into=Vector3DotProduct(n,g_player.vel);
            if (into<0) g_player.vel=Vector3Subtract(g_player.vel,Vector3Scale(n,into));
            Vector3 p=Vector3Add(g_player.pos,offset);
            bool clear=map_body_fits(&g.map,p,player_radius(),player_height());
            for (int j=0; clear && j<g.map.barrier_count; ++j)
            {
                BoundingBox bb=barrier_bb(&g.map.barriers[j]);
                if (p.y<bb.max.y && p.y+player_height()>bb.min.y &&
                    p.x>bb.min.x-player_radius() && p.x<bb.max.x+player_radius() &&
                    p.z>bb.min.z-player_radius() && p.z<bb.max.z+player_radius()) clear=false;
            }
            if (!clear)
            {
                g_player.pos.x=before.x;
                g_player.pos.z=before.z;
                return;
            }
            g_player.pos=p;
            moved=true;
        }
        if (!moved) break;
    }
}

static int bucket(int x, int z)
{
    return (x & (GRID_SIDE-1)) + GRID_SIDE*(z & (GRID_SIDE-1));
}

static bool shift(Zombie *z, Vector3 delta)
{
    if (z->state==ZSTATE_RISING || z->state==ZSTATE_AT_BARRIER || z->frozen_t>0) return false;
    return move_contact(&z->pos,delta,ZOMBIE_RADIUS,zombie_height(z));
}

void crowd_resolve(Zombie *actors)
{
    int head[GRID_SIDE*GRID_SIDE], next[MAX_ZOMBIES];
    for (int pass=0; pass<SOLVER_PASSES; ++pass)
    {
        memset(head,-1,sizeof(head));
        bool moved=false;
        for (int i=0; i<MAX_ZOMBIES; ++i)
        {
            Zombie *a=&actors[i];
            if (!solid(a)) continue;
            int x=(int)floorf(a->pos.x/CELL_SIZE), z=(int)floorf(a->pos.z/CELL_SIZE);
            for (int dz=-1; dz<=1; ++dz)
            for (int dx=-1; dx<=1; ++dx)
            for (int j=head[bucket(x+dx,z+dz)]; j>=0; j=next[j])
            {
                Zombie *b=&actors[j];
                if (a->pos.y>=b->pos.y+zombie_height(b)-.15f ||
                    b->pos.y>=a->pos.y+zombie_height(a)-.15f) continue;
                Vector3 off=penetration(a->pos,b->pos,2*ZOMBIE_RADIUS);
                if (!off.x && !off.z) continue;
                bool first=shift(a,Vector3Scale(off,.5f));
                bool second=shift(b,Vector3Scale(off,first ? -.5f : -1));
                if (first && !second) shift(a,Vector3Scale(off,.5f));
                moved|=first || second;
            }
            int key=bucket(x,z);
            next[i]=head[key];
            head[key]=i;
        }
        // Never allow the horde behind an attacker to push it through the
        // player. Give the player priority when wedged against a wall.
        for (int i=0; i<MAX_ZOMBIES; ++i)
        {
            Zombie *a=&actors[i];
            if (!player_contact(a)) continue;
            Vector3 off=penetration(a->pos,g_player.pos,player_radius()+ZOMBIE_RADIUS);
            if (!off.x && !off.z) continue;
            if (move_contact(&a->pos,off,ZOMBIE_RADIUS,zombie_height(a))) moved=true;
            else crowd_block_player(actors,g_player.pos);
        }
        if (!moved) break;
    }
}
