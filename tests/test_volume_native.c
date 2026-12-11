/* Native, offscreen Render3D probe. Run only with an isolated data root. */
#include "common.h"
#include "cell_meta.h"
#include "core_rng.h"
#include "game.h"
#include "map_rooms.h"
#include "mimic.h"
#include "state.h"
#include "threat_tier.h"
#include "monster_rules.h"
#include "loop_api.h"
#include "loop_private.h"
#include "player_api.h"
#include "render.h"
#include "sprites.h"
#include "wall_combine.h"
#include "plat.h"
#include "present_api.h"
#define CHECK(x) do{if(!(x)){printf("failed: %s line %d\n",#x,__LINE__);return 2;}}while(0)
void __wrap_PlatShowCursor(int visible){(void)visible;}
void __wrap_PlatSetCapture(int on){(void)on;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
static unsigned capture(const char *path){
    FILE *fp=fopen(path,"wb");
    unsigned hash=2166136261;
    if(!fp)exit(8);
    fprintf(fp,"P6\n%d %d\n255\n",renderW,renderH);
    for(int i=0;i<renderW*renderH;i++){
        unsigned c=pixels[i];
        hash=(hash^c)*16777619u;
        fputc(c>>16,fp);fputc(c>>8,fp);fputc(c,fp);
    }
    fclose(fp);return hash;
}
static int checkTiers(const char *name){
    unsigned hashes[4];float last=0;
    for(int t=0;t<4;t++){
        char file[48];snprintf(file,sizeof file,"%s-%d.ppm",name,t+1);
        ThreatTierRestore(1,t,0);
        CHECK(CurrentRunThreatTier()==t);
        Render3D();CHECK(VolumeActive());
        hashes[t]=capture(file);
        for(int j=0;j<t;j++)CHECK(hashes[j]!=hashes[t]);
        float speed=HunterMoveSpeed(0,1,1,0);
        CHECK(speed>last&&HunterMoveSpeed(2,20,3,18)<=MonsterMovementCap());
        printf("%s tier %d %.3f hash %08x\n",name,t+1,speed,hashes[t]);
        last=speed;
    }
    return 0;
}
int main(void){
    CHECK(getenv("CANITY_DATA_DIR")&&strstr(getenv("CANITY_DATA_DIR"),"depth-test"));
    setvbuf(stdout,0,_IONBF,0);
    isFullscreen=1;resIndex=2;winW=1280;winH=720;renderScaleIndex=0;
    srand(253);rng_world_seed(253);RunRngSeed(253);
    PlatPresentLoadPreference();
    InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();
    CHECK(currentState==STATE_PLAYING);
    g_timeSec=7;flashlightOn=1;battery=75;vignetteOn=0;
    RenderSetLookMode(1);UpdatePitch();
    for(int i=0;i<60&&PlatGpuWallDisposition()!=PLAT_GPU_WALL_DISP_VOLUME;i++){
        Render3D();Sleep(8);
        if(PlatGpuWallRoute()==PLAT_GPU_WALL_FALLBACK)break;
    }
    printf("size %d %d mode %d route %d pass %d active %d\n",renderW,renderH,PlatPresentMode(),PlatGpuWallRoute(),PlatGpuWallDisposition(),VolumeActive());
    CHECK(VolumeActive());
    CHECK(PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME);
    capture("maze.ppm");
    int x=17,y=17;
    for(int j=-3;j<=3;j++)for(int i=-2;i<=9;i++)worldMap[y+j][x+i]=abs(j)==3||i==-2||i==9;
    posX=x+.5f;posY=y+.5f;dirX=1;dirY=0;ApplyFov();
    containerCount=roomPropCount=hideSpotCount=mimicCount=0;
    breaker.active=safeRoom.active=0;
    for(int i=0;i<3;i++)monHunters[i].active=0;
    Monster *m=Hunter0();
    m->active=1;m->x=posX+1.45f;m->y=posY;m->facing=3.14159265f;
    g_timeSec+=1;Render3D();unsigned front=capture("front.ppm");
    m->facing=1.570796f;g_timeSec+=1;Render3D();CHECK(front!=capture("side.ppm"));
    worldMap[y][x+1]=1;
    Render3D();unsigned closed=capture("wall.ppm");
    m->active=0;Render3D();CHECK(closed==capture("behind.ppm"));
    posX=x+.94f;
    CanityMouseLook(0,-1500);UpdatePitch();Render3D();CHECK(pitchRatio>.999f);
    unsigned up=capture("up.ppm");
    CanityMouseLook(0,2500);UpdatePitch();Render3D();CHECK(pitchRatio<-.999f);
    CHECK(up!=capture("down.ppm"));
    RenderSetLookMode(0);Render3D();CHECK(pitchRatio==0);
    worldMap[y][x+1]=0;posX=x+.5f;m->active=1;
    m->facing=3.14159265f;g_timeSec+=1;
    CHECK(!checkTiers("gpu"));
    double t=PlatNow();
    for(int i=0;i<24;i++)Render3D();
    printf("GPU frame mean %.2f ms\n",(PlatNow()-t)*1000/24);
    CHECK(PlatPresentSetMode(PRESENT_CPU_ONLY));
    RenderSetLookMode(1);RenderAddPitchInput(.13f);UpdatePitch();Render3D();
    CHECK(VolumeActive()&&PlatGpuWallRoute()==PLAT_GPU_WALL_OFF);
    capture("cpu.ppm");
    RenderSetLookMode(1);UpdatePitch();
    CHECK(!checkTiers("cpu"));
    t=PlatNow();
    for(int i=0;i<12;i++)Render3D();
    printf("CPU frame mean %.2f ms\n",(PlatNow()-t)*1000/12);
    worldMap[y][x+1]=1;Render3D();
    closed=capture("cpu-wall.ppm");m->active=0;Render3D();
    CHECK(closed==capture("cpu-behind.ppm"));
    CanityMouseLook(0,-1500);UpdatePitch();Render3D();CHECK(pitchRatio>.999f);
    up=capture("cpu-up.ppm");
    CanityMouseLook(0,2500);UpdatePitch();Render3D();CHECK(pitchRatio<-.999f);
    CHECK(up!=capture("cpu-down.ppm"));
    ShutdownWorkers();PlatGpuWallShutdown();
    puts("PASS volume + pitch + wall occlusion + CPU");return 0;
}
