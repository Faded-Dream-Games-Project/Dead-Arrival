// --armory <id> <sheet.png> [rounds still loaded]
// Exercise the game's reload clock, then photograph the actual foreground
// renderer against a fixed target, without modifying a player's settings.
#include "game.h"

enum { WIDTH=768, HEIGHT=432 };

static bool check_insertions(WeaponSlot *s,int capacity)
{
    // Test a limited reserve, partial magazines, and a completely empty gun.
    // Re-enter after an interruption both before and after the first seat.
    for (int missing=1; ; missing=missing<8 ? missing+1 : capacity)
    {
        for (int limit=0;limit<2;limit++)
        for (int stop=0;stop<3;stop++)
        {
            s->ammo=capacity-missing;
            s->reserve=limit ? 1 : capacity;
            int total=s->ammo+s->reserve;
            player_reload_current();
            float duration=s->reload_duration;
            if (duration<=0) return false;
            float target=stop==0 ? 1.01f : reload_seat(s,0)+(stop==1 ? -.002f : .002f);
            int expected=s->ammo;
            for (int j=0;j<s->reload_count;j++)
                if (reload_seat(s,j)<=target) expected++;
            reload_update(s,duration*target);
            if (s->ammo!=expected || s->ammo+s->reserve!=total || s->reserve<0) return false;
            if (stop)
            {
                reload_cancel(s);
                reload_update(s,duration);
                if (s->ammo!=expected || s->reserve+expected!=total) return false;
                player_reload_current();
                reload_update(s,duration*1.1f);
            }
            if (s->ammo!=clampi(total,0,capacity) || s->ammo+s->reserve!=total) return false;
        }
        if (missing==capacity) break;
    }
    s->ammo=capacity;
    return true;
}

static void stage(bool side)
{
    ClearBackground(BLACK);
    DrawRectangleGradientV(0,0,WIDTH,HEIGHT,(Color){94,123,136,255},(Color){19,34,47,255});
    for (int x=0;x<WIDTH;x+=48) DrawLine(x,0,x,HEIGHT,Fade(WHITE,.045f));
    for (int y=24;y<HEIGHT;y+=48) DrawLine(0,y,WIDTH,y,Fade(WHITE,.045f));
    if (!side)
    {
        for (int r=52;r>0;r-=13)
            DrawCircleLines(WIDTH/2,HEIGHT/2,r,Fade(WHITE,.45f));
        DrawCircle(WIDTH/2,HEIGHT/2,5,(Color){248,134,82,255});
    }
}

// The review tool pipes raw RGBA frames to FFmpeg. No video library is
// required for regular gameplay. Keep stdout exclusively for pixels here.
static int capture_motion(int index,WeaponSlot *s,int loaded,RenderTexture frame)
{
    const WeaponDef *d=weapons_get(index);
    s->ammo=clampi(loaded,0,d->mag-1);
    s->reserve=d->mag;
    player_reload_current();
    const float fps=30;
    int frames=(int)ceilf((s->reload_duration+.64f)*fps);
    for (int k=0;k<frames;k++)
    {
        if (k>9) reload_update(s,1/fps);
        BeginTextureMode(frame);
        stage(false);
        if (!crew_hands(index,1/fps)) return 1;
        DrawRectangle(0,0,WIDTH,34,(Color){10,20,29,235});
        DrawText(d->name,14,9,18,RAYWHITE);
        DrawText(TextFormat("%d   /   %d",s->ammo,s->reserve),WIDTH-124,9,18,RAYWHITE);
        DrawRectangle(0,HEIGHT-4,(int)(WIDTH*clampf((k-9.f)/(frames-19),0,1)),4,ORANGE);
        EndTextureMode();
        Image snap=LoadImageFromTexture(frame.texture);
        ImageFlipVertical(&snap);
        size_t bytes=fwrite(snap.data,4,WIDTH*HEIGHT,stdout);
        UnloadImage(snap);
        if (bytes!=WIDTH*HEIGHT) return 1;
    }
    return s->ammo==d->mag && !s->reload_t ? 0 : 1;
}

// One compact side-by-side review of the profile and a reload beat for
// each weapon. Uses the same 3D draw path as the detail sheets.
static bool capture_catalog(const char *path)
{
    const int w=284,h=160,pad=10,head=32,columns=3;
    int count=crew_count();
    int width=columns*(2*w+pad)+pad;
    int height=pad+(count+columns-1)/columns*(h+pad+head);
    Color base={9,17,23,255};
    Image page=GenImageColor(width,height,base);
    RenderTexture frame=LoadRenderTexture(WIDTH,HEIGHT);
    for (int i=0;i<count;i++)
    {
        const WeaponDef *d=weapons_get(i);
        int x=pad+(i%columns)*(w*2+pad),y=pad+(i/columns)*(h+head+pad);
        ImageDrawText(&page,TextFormat("%02d",i+1),x+6,y+5,20,ORANGE);
        ImageDrawText(&page,d->name,x+48,y+5,20,RAYWHITE);
        player_reset(Vector3Zero(),0);
        WeaponSlot *s=&g_player.slots[player_give_weapon(i,false)];
        s->switch_t=s->cooldown=0;
        s->ammo=0;
        s->reserve=d->mag;
        player_reload_current();
        float t=d->cls==WCLASS_PISTOL ? .57f : .612f;
        if (!strcmp(d->id,"python")) t=.69f;
        if (!strcmp(d->id,"double_barrel")) t=.329f;
        if (!strcmp(d->id,"garand")) t=.544f;
        if (!strcmp(d->id,"m1919")) t=.671f;
        if (!strcmp(d->id,"auto5")) t=.42f;
        if (!strcmp(d->id,"trench_gun")) t=.488f;
        if (d->dual) t=.156f;
        reload_update(s,s->reload_duration*t);
        for (int pose=0;pose<2;pose++)
        {
            BeginTextureMode(frame);
            stage(true);
            if (pose) crew_hands(i,0);
            else crew_profile(i);
            EndTextureMode();
            Image shot=LoadImageFromTexture(frame.texture);
            ImageFlipVertical(&shot);
            ImageResize(&shot,w,h);
            ImageDrawImage(&page,shot,x+w*pose,y+head,WHITE);
            UnloadImage(shot);
        }
    }
    bool ok=ExportImage(page,path);
    UnloadImage(page);
    UnloadRenderTexture(frame);
    return ok;
}

int armory_capture(const char *id,const char *path,int loaded)
{
    bool movie=!strcmp(path,"-");
    if (movie) SetTraceLogLevel(LOG_NONE);
    g.autotest=true;
    controls_defaults(&g_settings);
    tunables_load(ASSETS_DIR "/game.cfg");
    perks_load(ASSETS_DIR "/perks.cfg");
    weapons_load(ASSETS_DIR "/weapons.cfg");
    int i=weapons_find(id);
    bool catalog=!strcmp(id,"catalog");
    if (i<0 && !catalog) return 2;
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(WIDTH,HEIGHT,"Dead Arrival / armory");
    crew_load();
    player_reset(Vector3Zero(),0);
    g_camera=(Camera3D){{0,1,0},{0,1,-1},{0,1,0},75,CAMERA_PERSPECTIVE};
    const WeaponDef *d=weapons_get(i);
    if (catalog)
    {
        bool ok=crew_ready() && capture_catalog(path);
        crew_unload();
        CloseWindow();
        printf("ARMORY catalog %s\n",ok?"PASS":"FAIL");
        return ok ? 0 : 1;
    }
    WeaponSlot *s=&g_player.slots[player_give_weapon(i,false)];
    s->switch_t=s->cooldown=0;
    bool ok=crew_ready() && check_insertions(s,d->mag) && crew_sight_test(s);
    RenderTexture frame=LoadRenderTexture(WIDTH,HEIGHT);
    if (movie)
    {
        int result=ok ? capture_motion(i,s,loaded,frame) : 1;
        UnloadRenderTexture(frame);
        crew_unload();
        CloseWindow();
        return result;
    }
    Image sheet=GenImageColor(WIDTH*3,HEIGHT*3,BLACK);
    float samples[]={.20f,.34f,.49f,.60f,.70f,.84f};
    if (d->cls==WCLASS_SNIPER || (d->cls==WCLASS_SHOTGUN && d->mag>2))
    {
        int count=d->mag-clampi(loaded,0,d->mag-1);
        float spacing=.55f/count;
        if (count>=4)
        {
            samples[1]=.235f+.73f*spacing;
            samples[2]=.235f+(count/2-.32f)*spacing;
            samples[3]=.785f-1.19f*spacing;
            samples[4]=.785f-.31f*spacing;
        }
    }
    if (!strcmp(id,"double_barrel")) { samples[2]=.544f; samples[3]=.631f; samples[4]=.715f; samples[5]=.832f; }
    if (d->dual) { samples[0]=.11f; samples[1]=.29f; samples[2]=.411f; samples[3]=.50f; samples[4]=.72f; samples[5]=.806f; }
    if (d->cls==WCLASS_PISTOL && !d->dual && strcmp(id,"python"))
    {
        samples[0]=.105f; samples[1]=.215f; samples[2]=.524f;
        samples[3]=.59f; samples[4]=.73f; samples[5]=.91f;
    }
    if (!strcmp(id,"python")) { samples[2]=.615f; samples[3]=.663f; samples[4]=.748f; }
    int parts=0;
    for (int k=0;k<9;k++)
    {
        g_player.aim_blend=k==2;
        g_player.ads=k==2;
        if (k==3)
        {
            s->reserve=d->mag;
            s->ammo=clampi(loaded,0,d->mag-1);
            player_reload_current();
        }
        if (k>=3) reload_update(s,(samples[k-3]-reload_progress(s))*s->reload_duration);
        BeginTextureMode(frame);
        stage(k==0);
        if (!k) parts=crew_profile(i);
        else if (!crew_hands(i,0)) ok=false;
        const char *label=k==0 ? d->name : k==1 ? "HIP" : k==2 ? "SIGHTS" :
            TextFormat("RELOAD   %02d%%     /     %d + %d",(int)roundf(samples[k-3]*100),s->ammo,s->reserve);
        DrawRectangle(0,0,WIDTH,37,(Color){10,20,29,235});
        DrawText(TextFormat("%02d",i+1),16,10,18,ORANGE);
        DrawText(label,56,10,18,RAYWHITE);
        DrawRectangleLinesEx((Rectangle){0,0,WIDTH,HEIGHT},2,(Color){10,20,29,255});
        EndTextureMode();
        Image snap=LoadImageFromTexture(frame.texture);
        ImageFlipVertical(&snap);
        ImageDrawImage(&sheet,snap,k%3*WIDTH,k/3*HEIGHT,WHITE);
        UnloadImage(snap);
    }
    if (!ExportImage(sheet,path)) ok=false;
    ImageResize(&sheet,960,540);
    if (!ExportImage(sheet,TextFormat("%s.preview.png",path))) ok=false;
    UnloadImage(sheet);
    UnloadRenderTexture(frame);
    crew_unload();
    CloseWindow();
    printf("ARMORY %s %d mesh groups, sights, inventory and interruption %s\n",id,parts,ok?"PASS":"FAIL");
    return ok ? 0 : 1;
}
