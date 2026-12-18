// Additional hidden-window regression scenarios for --nighttest.
#include "physics.h"

static int failures;
static void check(bool passed,const char *label)
{
    printf("NIGHT %s %s\n",passed ? "ok" : "FAIL",label);
    if (!passed) ++failures;
}

static void test_waves(void)
{
    g_settings.difficulty=NIGHTMARE;
    g_settings.snow=false;
    for (int level=0;level<g.map_count;level++)
    {
        game_start_map(g.map_entries[level].file);
        check(g.map_loaded && player_perk_level(PK_STAMS)==1,g.map.name);
        if (!g.map_loaded) continue;
        Vector3 start=g_player.pos;
        g_player.yaw=0;
        check(!nightmare_spawn_clear(Vector3Add(start,(Vector3){-8,0,0})) &&
              !nightmare_spawn_clear(Vector3Add(start,(Vector3){2,0,0})) &&
              nightmare_spawn_clear(Vector3Add(start,(Vector3){8,0,0})),"view and near exclusion");
        g_player.yaw=g.map.player_yaw*DEG2RAD;
        g.round_break_t=0;
        zombies_update_round(.01f);
        zombies_update_round(1.1f);
        Vector3 p;
        check(g.round==1 && zombies_runner_count()==1 && zombies_slot_pos(0,&p) &&
              v3_dist_xz(start,p)>=NIGHT_SPAWN_CLEARANCE &&
              (nightmare_spawn_clear(p) || v3_dist_xz(start,p)>NIGHT_VISIBILITY+4),
              "safe round one runner");
        for (int d=0;d<g.map.door_count;d++) g.map.doors[d].open=true;
        for (int i=0;i<g.map.perk_count;i++)
        {
            PerkMachine m=g.map.perks[i];
            if (m.type!=PK_STAMS) continue;
            g_player.pos=Vector3Add(m.pos,(Vector3){0,0,m.pos.z<0 ? 1.05f : -1.05f});
            g_player.points=perk_upgrade_cost(perks_get(PK_STAMS));
            player_try_interact();
            check(!g_player.points && player_perk_level(PK_STAMS)==2,"regular Stams upgrade");
        }
        if (g.map.junction)
        {
            g_player.pos=start;
            check(!blizzard_outside(),"subway shelter");
            g_player.pos.z=-61;
        }
        else g_player.pos=start;
        check(blizzard_outside()==g.map.outdoor,"outdoor weather overrides snow preference");
        player_update(1.f/60,false);
        BeginDrawing(); game_draw_playing(); EndDrawing();
    }
    game_start_map("frozen_railroad.map");
    for (int round=1;round<=5;round++)
    {
        zombies_reset();
        g.round_active=false;
        g.round=round-1;
        g.round_break_t=0;
        zombies_update_round(.01f);
        // Keep the entry pool available while checking quota arithmetic.
        int n=round_zombie_count(round);
        for (int i=0;i<n;i++)
        {
            g_player.yaw=i*2.39f;
            zombies_update_round(3);
        }
        check(zombies_runner_count()==nightmare_runners(round),"round runner quota");
    }
    g_settings.difficulty=NORMAL;
    game_start_map("frozen_railroad.map");
    check(!hard_mode() && !player_perk_level(PK_STAMS),"normal starts without Stams or darkness");
}

static void test_contacts(void)
{
    g_settings.difficulty=NORMAL;
    game_start_map("frozen_railroad.map");
    g.round_break_t=999;
    Vector3 m=g.map.perks[0].pos;
    g_player.pos=Vector3Add(m,(Vector3){0,0,2.7f});
    check(strstr(player_interact_prompt(),"Mend")!=NULL,"purchase distance still 2.8 metres");
    Vector3 p=g_player.pos;
    bool ground;
    for (int i=0;i<100;i++)
    {
        Vector3 vel={0,-1,-6};
        map_move_aabb(&g.map,&p,&vel,1.f/120,PLAYER_RADIUS,PLAYER_HEIGHT,PLAYER_STEP_HEIGHT,&ground);
    }
    check(fabsf(p.z-m.z-.325f-PLAYER_RADIUS)<.005f,"player blocked by cabinet");
    Vector3 vel={2,-1,-6};
    map_move_aabb(&g.map,&p,&vel,1.f/60,PLAYER_RADIUS,PLAYER_HEIGHT,PLAYER_STEP_HEIGHT,&ground);
    check(p.x>m.x && p.z>m.z+.64f,"tangential slide");

    g_player.pos=(Vector3){0,0,42};
    for (int i=0;i<2;i++)
    {
        Zombie *z=zombies_spawn(i,false);
        z->pos=(Vector3){0,0,40};
        z->state=ZSTATE_CHASE;
        z->runner=i!=0;
        z->speed=i ? RUNNER_SPEED : 1;
    }
    for (int i=0;i<4;i++) zombies_update(.008f,true);
    Vector3 a,b;
    zombies_slot_pos(0,&a);
    zombies_slot_pos(1,&b);
    check(v3_dist_xz(a,b)>=2*ZOMBIE_RADIUS-.002f,"overlapping walker and runner separate");
    zombies_reset();
    Zombie *z=zombies_spawn(0,false);
    z->pos=(Vector3){0,0,40};
    z->state=ZSTATE_CHASE;
    z->frozen_t=3;
    g.autotest=false;
    g_player.yaw=PI*.5f;
    controls.forward=1;
    controls.sprint=true;
    simulation_advance(.8);
    check(g_player.pos.z-z->pos.z>=PLAYER_RADIUS+ZOMBIE_RADIUS-.002f,"sprint blocked by frozen zombie");
    controls.forward=-1;
    simulation_advance(.4);
    check(g_player.pos.z-z->pos.z>1.5f,"can retreat from contact");

    g.autotest=true;
}

// Start from rest with a runner two metres behind in a clear stretch of
// the concourse. Compare actual separation after acceleration and attacks.
static void test_pursuit(void)
{
    for (int difficulty=NORMAL;difficulty<=NIGHTMARE;difficulty++)
    {
        g_settings.difficulty=difficulty;
        game_start_map("frozen_railroad.map");
        g.round_break_t=999;
        for (int trial=0;trial<4;trial++)
        {
            simulation_reset();
            zombies_reset();
            player_reset((Vector3){0,0,48},90);
            g_player.on_ground=true;
            if (trial==1)
            {
                for (int i=0;weapons_get(i);i++)
                    if (weapons_get(i)->move_mult<1) player_give_weapon(i,false);
            }
            if (trial==2) player_perk_grant(PK_STAMS);
            Zombie *z=zombies_spawn(0,false);
            if (!z) { check(false,"runner pursuit spawn"); continue; }
            z->runner=true;
            z->state=ZSTATE_CHASE;
            z->speed=RUNNER_SPEED;
            z->pos=(Vector3){0,0,50};
            controls.forward=1;
            controls.sprint=trial!=3;
            g.autotest=false;
            simulation_advance(3.2);
            g.autotest=true;
            float gap=z->pos.z-g_player.pos.z;
            printf("NIGHT pursuit difficulty=%d trial=%d gap=%.3f hits=%d\n",
                   difficulty,trial,gap,g_player.hits_taken);
            if (trial==3) check(player_is_down(),"walking fails to escape repeated attacks");
            else check(!g_player.hits_taken && gap>3,"sprint opens a gap from rest");
        }
    }
    g_settings.difficulty=NORMAL;
}

static void test_cycles(void)
{
    game_start_map("frozen_railroad.map");
    int n=0,passed=0;
    ReloadPose poses[MAX_WEAPONS]={0};
    bool distinct=true, effects=true, staged=true;
    for (int i=0;weapons_get(i);i++)
    {
        n++;
        int slot=player_give_weapon(i,false);
        WeaponSlot *s=&g_player.slots[slot];
        s->ammo=0;
        s->reserve=5;
        player_reload_current();
        float duration=s->reload_duration;
        reload_update(s,duration*.49f);
        poses[i]=reload_pose(s);
        if (!poses[i].carry || !poses[i].detached) staged=false;
        if ((poses[i].glow.a>0)!=(weapons_get(i)->cls==WCLASS_SPECIAL)) effects=false;
        for (int j=0;j<i;j++)
            if (Vector3Distance(poses[i].shift,poses[j].shift)<.001f &&
                fabsf(poses[i].roll-poses[j].roll)<.001f &&
                Vector3Distance(poses[i].offset,poses[j].offset)<.001f) distinct=false;
        if (s->ammo || s->reserve!=5) continue;
        g_player.sprinting=true;
        reload_update(s,duration*.4f);
        g_player.sprinting=false;
        if (s->reload_t || s->ammo || s->reserve!=5) continue;
        player_reload_current();
        reload_update(s,duration*.5f);
        player_switch_slot(1-slot);
        if (s->reload_t || s->ammo || s->reserve!=5) continue;
        player_switch_slot(slot);
        player_reload_current();
        reload_update(s,duration*.81f);
        ReloadPose settled=reload_pose(s);
        if (settled.carry || settled.detached || (settled.pulse>0)!=(settled.glow.a>0)) staged=false;
        if (!s->ammo || s->ammo+s->reserve!=5 || s->reload_t<=0) continue;
        reload_update(s,duration*.21f);
        if (!s->reload_t && s->ammo+s->reserve==5) passed++;
    }
    printf("NIGHT cycles %d/%d\n",passed,n);
    check(passed==n && n>0,"timelines, interruptions and conservation");
    check(staged,"movable art follows the inventory transfer");
    check(effects,"energy effects restricted to fictional specials");
    check(distinct,"individual first-person poses across inventory IDs");
}

int regression_night(void)
{
    g.autotest=g.pathtest=true;
    SetRandomSeed(7);
    if (IsAudioDeviceReady()) SetMasterVolume(0);
    test_waves();
    test_contacts();
    test_pursuit();
    test_cycles();
    check(corpses_test(),"live rig, collision, sleep and removal");
    printf("NIGHT RESULT: %s (%d failures)\n",failures ? "FAIL" : "PASS",failures);
    return failures ? 1 : 0;
}
