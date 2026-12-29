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
        if (s->ammo+s->reserve!=5 || s->ammo<0) continue;
        g_player.sprinting=true;
        reload_update(s,duration*.4f);
        g_player.sprinting=false;
        if (s->reload_t || s->ammo+s->reserve!=5) continue;
        s->ammo=0; s->reserve=5;
        player_reload_current();
        reload_update(s,duration*.5f);
        player_switch_slot(1-slot);
        if (s->reload_t || s->ammo+s->reserve!=5) continue;
        s->ammo=0; s->reserve=5;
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

static void test_survivors(void)
{
    int saved=g_settings.survivor;
    int twin=weapons_find("dual_1911");
    const WeaponDef *d=weapons_get(twin);
    check(d && d->dual && d->box_weight>0 && !d->start_weapon,"Twin 1911s in box pool");
    game_start_map("theater.map");
    if (!g.map_loaded || !g.map.mbox_count || !d)
    {
        check(false,"survivor test needs theater box and twin pistols");
        return;
    }
    g_player.pos=g.map.mboxes[0].pos;
    for (int i=0;i<SURVIVOR_COUNT;i++)
    {
        g_settings.survivor=i;
        dialogue_start();
        g_mbox[0].offer_t=6;
        g_mbox[0].offer_weapon=twin;
        dialogue_update(.01f);
        check(!dialogue_caption(),"box offer waits for collection");
        player_try_interact();
        dialogue_update(.01f);
        const char *line=dialogue_caption();
        check(g_player.slots[g_player.cur_slot].def==twin &&
              (i==WARDEN ? !line : line && strstr(line,survivor_name(i))),survivor_name(i));
    }
    dialogue_end();
    g_settings.survivor=saved;
}

// Verify the actual floor colliders. The half-cell nav expansion can hide
// a missing strip of floor when testing only grid connectivity.
static bool supported_strip(Vector3 center,Vector3 normal,float width)
{
    Vector3 side={normal.z,0,-normal.x};
    for (int i=-10;i<=10;i++)
    for (int j=-10;j<=10;j++)
    {
        Vector3 p=Vector3Add(center,Vector3Add(Vector3Scale(normal,i*.1f),
                                              Vector3Scale(side,width*.045f*j)));
        p.y+=.08f;
        RayCollision h=map_raycast(&g.map,(Ray){p,{0,-1,0}},.16f);
        if (!h.hit || h.normal.y<.5f || fabsf(h.point.y-center.y)>.001f)
        {
            printf("NIGHT unsupported at %.3f %.3f (height %.3f, normal %.3f)\n",p.x,p.z,h.point.y,h.normal.y);
            return false;
        }
    }
    return true;
}

static void test_theater_geometry(void)
{
    bool floor=true, sealed=true, paid=true;
    for (int i=0;i<g.map.door_count;i++)
    {
        Door *d=&g.map.doors[i];
        Vector3 normal=d->face<2 ? (Vector3){0,0,1} : (Vector3){1,0,0};
        Vector3 side={normal.z,0,-normal.x};
        for (int j=-90;j<=90;j++)
        {
            Vector3 p=Vector3Add(d->pos,Vector3Scale(side,j*.025f));
            if (map_body_fits(&g.map,p,PLAYER_RADIUS,PLAYER_HEIGHT)) sealed=false;
        }
        d->open=true;
        if (!supported_strip(d->pos,normal,d->width)) floor=false;
        if (!map_body_fits(&g.map,d->pos,PLAYER_RADIUS,PLAYER_HEIGHT)) paid=false;
        d->open=false;
    }
    for (int i=0;i<g.map.barrier_count;i++)
    {
        Barrier *b=&g.map.barriers[i];
        if (!supported_strip(b->pos,barrier_outward(b),b->size.x)) floor=false;
    }
    check(sealed && paid,"all Theater door jambs sealed and paid openings clear");
    check(floor && supported_strip((Vector3){-16.36f,0,-6.25f},(Vector3){0,0,1},2.8f) &&
          supported_strip((Vector3){-21.65f,0,-4.95f},(Vector3){0,0,1},2.5f),
          "continuous Theater floors at doors, windows and both salon routes");
    bool icons=true;
    for (int i=0;perks_get(i);i++)
        if (!perk_badge(i) || perk_badge(i)->width!=perk_badge(i)->height) icons=false;
    check(icons,"all configured perks have machine and HUD badges");
}

static void test_locked_spawns(void)
{
    g_settings.difficulty=NORMAL;
    game_start_map("theater.map");
    test_theater_geometry();
    if (g.map.barrier_count!=8 || g.map.door_count<2)
    {
        check(false,"theater entrances loaded");
        return;
    }
    // Before buying the stage door, only backstage can reach the player.
    // Even deliberately stale room visit flags must not override geometry.
    for (int i=0;i<g.map.room_count;i++) g.map.rooms[i].visited=true;
    nav_update(&g.map,g_player.pos,0);
    int open=0;
    for (int i=0;i<g.map.barrier_count;i++)
    {
        Barrier *b=&g.map.barriers[i];
        Vector3 inside=Vector3Subtract(b->pos,Vector3Scale(barrier_outward(b),.95f));
        if (nav_entry(inside,false)) open|=1<<i;
    }
    check(open==((1<<2)|(1<<3)),"only backstage windows reachable before payment");
    g.round_break_t=0;
    zombies_update_round(.1f);
    int pending=zombies_pending_count();
    for (int i=0;i<4;i++) zombies_update_round(3);
    check(zombies_alive_count()==2 && zombies_pending_count()==pending-2,
          "busy windows leave the rest of the wave pending");
    Vector3 hall={12.3f,0,-3};
    check(!nav_entry(hall,true) && !nav_entry(hall,false),"locked drop and grave rejected");
    g.map.doors[1].open=true;
    zombies_update_round(.3f);
    check(nav_entry(hall,true) && nav_entry(hall,false) && zombies_alive_count()==3,
          "door purchase enables reachable spawns immediately");
    // Simulate a custom map whose only authored spawn is in a locked room.
    g.map.doors[1].open=false;
    g.map.spawn_mode=SPAWN_GRAVES;
    g.map.spawn_count=1;
    g.map.spawns[0].pos=hall;
    zombies_reset();
    g.round_active=false;
    g.round_break_t=0;
    g_player.on_ground=true;
    for (int frame=0;frame<330;frame++) zombies_update_round(1.f/60);
    Vector3 at;
    bool spawned=zombies_slot_pos(0,&at);
    at.y=0;
    check(spawned && nav_connected(at) && at.z<-9.5f,"isolated room gets a reachable emergency rise");
}

static void test_trench_ledges(void)
{
    game_start_map("trenches.map");
    // The second route must leave the roof and turn back under it.
    const Vector3 ledge[]={{-5.25f,0,-9.52f},{-14.79f,0,.08f},{-12.25f,0,-2.25f}};
    for (int i=0;i<3;i++)
    {
        zombies_reset();
        Zombie *z=zombies_spawn(0,false);
        if (!z) { check(false,"trench drop actor"); return; }
        z->pos=ledge[i];
        z->state=ZSTATE_CHASE;
        z->runner=i!=0;
        z->speed=z->runner ? RUNNER_SPEED : 1.5f;
        for (int frame=0;frame<360 && z->pos.y>-2;frame++) zombies_update(1.f/30,true);
        check(z->active && z->pos.y<-2,"pursuit clears trench edge without stepping back up");
    }
}

static bool shoot_joint(Zombie *z,int joint,bool shotgun)
{
    Transform frame[JOINT_COUNT];
    if (!zombie_capture(z,frame)) return false;
    Ray r={Vector3Add(frame[joint].translation,(Vector3){0,0,3}),{0,0,-1}};
    ZombieHit hit;
    if (!zombies_raycast(r,5,&hit,1) || joint_group(hit.joint)!=joint_group(joint)) return false;
    int killed;
    bool lethal=z->hp<=25;
    zombies_shot(hit,25,r,shotgun,&killed);
    return killed==lethal;
}

static void test_injuries(void)
{
    game_start_map("frozen_railroad.map");
    g.round=10;
    Zombie *z=zombies_spawn(0,false);
    if (!z) { check(false,"damage test actor"); return; }
    z->state=ZSTATE_CHASE;
    z->pos=(Vector3){0,.01f,40};
    z->anim_t=.4f;
    z->runner=false;
    z->speed=1.5f;
    g_player.pos=(Vector3){0,.01f,45};
    check(shoot_joint(z,ELBOW_R,false) && !z->skin.missing && z->skin.count==1,
          "light hits leave marks before severance");
    check(shoot_joint(z,ELBOW_R,false) && shoot_joint(z,ELBOW_R,false) &&
          z->skin.missing==LOST_ARM_R,"repeated hits remove only the targeted arm");
    check(shoot_joint(z,KNEE_L,true) && z->skin.missing==(LOST_ARM_R|LOST_LEG_L) &&
          zombie_speed(z)<z->speed,"one shotgun leg hit causes a limp");
    check(shoot_joint(z,KNEE_R,true) && zombie_crawls(z),"second leg triggers crawling");
    for (int i=0;i<30;i++) zombies_update(1.f/60,true);
    Transform p[JOINT_COUNT],q[JOINT_COUNT];
    zombie_capture(z,p);
    float start=z->pos.z;
    for (int i=0;i<18;i++) zombies_update(1.f/60,true);
    zombie_capture(z,q);
    check(z->collapse==1 && q[HEAD].translation.y<.85f && z->pos.z>start &&
          Vector3Distance(p[WRIST_L].translation,q[WRIST_L].translation)>.06f,
          "surviving arm animates during ground pursuit");
    ZombieHit h;
    check(!zombies_raycast((Ray){{0,1.3f,44},{0,0,-1}},6,&h,1),
          "standing-height bullet passes over crawler");
    check(shoot_joint(z,ELBOW_L,true) && z->skin.missing==(BOTH_LEGS|BOTH_ARMS),
          "last arm can be hit during crawl");
    check(zombie_speed(z)<.5f*z->speed,"limbless walker slowed");
    z->runner=true;
    z->speed=RUNNER_SPEED;
    check(fabsf(zombie_speed(z)-1.5f)<.001f,"limbless runner matches round 10 walker");
    int kills=g_player.kills;
    z->hp=50;
    check(shoot_joint(z,HEAD,true) && !(z->skin.missing&LOST_HEAD) && z->hp==25,
          "nonlethal head hit leaves the head intact");
    check(shoot_joint(z,HEAD,false) && (z->skin.missing&LOST_HEAD) &&
          zombies_alive_count()==0 && g_player.kills==kills+1,"lethal head burst awards one kill");
    corpses_update(.24f);
    BeginDrawing();
    ClearBackground(BLACK);
    BeginMode3D(g_camera);
    corpses_draw();
    EndMode3D();
    EndDrawing();

    // Sample all combinations on a fixed spot so movement of the actor
    // itself cannot make a frozen animation appear to pass.
    zombies_reset();
    z=zombies_spawn(0,false);
    if (!z) { check(false,"shotgun test actor"); return; }
    z->state=ZSTATE_CHASE;
    z->pos=(Vector3){0,.01f,40};
    bool animated=true;
    for (int mask=0;mask<= (BOTH_ARMS|BOTH_LEGS);mask++)
    {
        z->skin.missing=mask;
        z->collapse=zombie_crawls(z) ? 1 : 0;
        z->anim_t=.4f;
        zombie_capture(z,p);
        z->anim_t=1.6f;
        zombie_capture(z,q);
        float motion=0;
        for (int j=0;j<JOINT_COUNT;j++)
            if (!(mask&joint_group(j)))
                motion+=Vector3Distance(p[j].translation,q[j].translation);
        if (!isfinite(motion) || motion<.01f) animated=false;
    }
    check(animated,"all 16 limb combinations have moving poses");
    z->skin.missing=0;
    z->collapse=0;
    int slot=player_give_weapon(weapons_find("trench_gun"),false);
    if (slot<0) { check(false,"trench gun available"); return; }
    g_player.slots[slot].switch_t=g_player.slots[slot].cooldown=0;
    zombie_capture(z,p);
    g_camera.target=p[KNEE_R].translation;
    g_camera.position=Vector3Add(g_camera.target,(Vector3){0,0,1.05f});
    player_fire_current();
    check((z->skin.missing&LOST_LEG_R)!=0,"trench gun pellets detach the targeted leg");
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
    // The ragdoll test uses the flat platform on the reload test map.
    check(corpses_test(),"live rig, collision, sleep and removal");
    test_survivors();
    test_locked_spawns();
    test_trench_ledges();
    test_injuries();
    printf("NIGHT RESULT: %s (%d failures)\n",failures ? "FAIL" : "PASS",failures);
    return failures ? 1 : 0;
}

// Last scenario of --rulestest. Use the same clear platform for every gun.
bool regression_handling(void)
{
    game_start_map("frozen_railroad.map");
    if (!g.map_loaded || g.map.box_count>=MAX_MAP_BOXES) return false;
    g.pathtest=true;
    Vector3 feet={0,0,40};
    player_reset(feet,90);
    g_player.on_ground=true;
    int index=g.map.box_count++;
    MapBox *block=&g.map.boxes[index];
    *block=(MapBox){.pos={.68f,0,40},.size={.1f,2,2}};
    bool clear=!player_set_stance(PRONE);
    block->pos.x=2;
    clear=clear && player_set_stance(PRONE);
    *block=(MapBox){.pos={0,.7f,40},.size={3,.2f,3}};
    clear=clear && !player_set_stance(STANDING) && !player_set_stance(CROUCHED);
    block->pos.y=1.3f;
    clear=clear && player_set_stance(CROUCHED) && !player_set_stance(STANDING);
    g.map.box_count=index;
    if (!clear || !player_set_stance(STANDING)) return false;

    for (int i=0;weapons_get(i);i++)
    {
        float last_spread=10,last_kick=100;
        for (int stance=STANDING;stance<=PRONE;stance++)
        {
            player_reset(feet,90);
            g_player.on_ground=true;
            if (!player_set_stance(stance)) return false;
            int slot=player_give_weapon(i,false);
            if (slot<0) return false;
            WeaponSlot *w=&g_player.slots[slot];
            w->cooldown=w->switch_t=0;
            player_update(1.f/120,false);
            float base=weapon_spread(w);
            float y=g_camera.target.y;
            player_fire_current();
            if (base>=last_spread || weapon_spread(w)<=base || g_camera.target.y<=y ||
                g_player.kick.y>=last_kick || g_player.kick.y<=0) return false;
            last_spread=base;
            last_kick=g_player.kick.y;
            float first=w->bloom;
            w->cooldown=0;
            w->ammo=1;
            player_fire_current();
            if (w->bloom<=first || w->bloom>weapons_get(i)->kick.limit) return false;
            for (int tick=0;tick<360;tick++) player_update(1.f/120,false);
            if (Vector2Length(g_player.kick)>.001f || w->bloom>.001f) return false;
        }
    }
    return true;
}
