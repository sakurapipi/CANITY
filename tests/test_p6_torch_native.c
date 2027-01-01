/* Native real rendering routes; fixture does not use real user saves. */
#include "game.h"
#include "mimic.h"
#include "entity.h"
#include "loop_private.h"
#include "plat.h"
#include "state.h"
#include "map_rooms.h"
#include "render.h"
#include "sprites.h"
#include "cell_meta.h"
#include "core_rng.h"
#include "loop_api.h"
#include "player_api.h"
#include "present_api.h"
#include "wall_combine.h"
#include "config_256.h"
#include "bench.h"
#include "wallet.h"
#include "environment_256.h"
#include "spatial_anchor.h"
#include "relics.h"
#include <stdio.h>
#define CHECK(x) do {if(!(x)){printf("FAIL torch %d: %s\n",__LINE__,#x);return 1;}}while(0)
static double sample(int x0,int y0,int x1,int y1){
    unsigned long long sum=0;int n=0;
    for(int y=renderH*y0/100;y<renderH*y1/100;y++)for(int x=renderW*x0/100;x<renderW*x1/100;x++){
        unsigned c=pixels[y*renderW+x];sum+=(c&255)+((c>>8)&255)+((c>>16)&255);n++;}
    return (double)sum/n;
}
static void ppm(const char *path){
    FILE *f=fopen(path,"wb");if(!f)return;fprintf(f,"P6\n%d %d\n255\n",renderW,renderH);
    for(int i=0;i<renderW*renderH;i++){unsigned c=pixels[i];fputc(c>>16,f);fputc(c>>8,f);fputc(c,f);}fclose(f);
}
static int pay(int id){if(BenchHas(id))return 1;int p=BenchPrereqId(id);if(p>=0&&!pay(p))return 0;int gold=WalletRun();return BenchTryBuy(id)==1&&WalletRun()==gold-BenchNodeCost(id);}
static void pose(int model){
    memset(worldMap,1,sizeof worldMap);CellMetaReset();Env256ResetFloor();SpatialAnchorReset();
    for(int y=13;y<=19;y++)for(int x=10;x<=19;x++)worldMap[y][x]=0;
    containerCount=roomPropCount=hideSpotCount=mimicCount=0;breaker.active=safeRoom.active=0;
    if(model){containerCount=1;containers[0]=(Container){.x=16.0f,.y=16.0f,.active=1};SpatialAnchorRebuildForFloor(53,1);}
    memset(monHunters,0,sizeof monHunters);memset(lightBeasts,0,sizeof lightBeasts);
    posX=11.5f;posY=16.0f;dirX=1;dirY=0;ApplyFov();sanity=100;battery=100;flashlightOn=1;g_timeSec=12;vignetteOn=0;
}
int main(int argc,char **argv){
    CHECK(argc==2&&getenv("CANITY_DATA_DIR")!=NULL);
    int mode=atoi(argv[1]);int gpu=mode==2;
    winW=1280;winH=720;resIndex=2;renderScaleIndex=0;CanitySetRuleVersion(CANITY_RULES_256_RC1);
    rng_world_seed(53);RunRngSeed(53);PlatPresentLoadPreference();InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();CHECK(currentState==STATE_PLAYING);
    CHECK(PlatPresentSetMode(gpu?PRESENT_GPU_COMBINE:PRESENT_CPU_ONLY));
    RenderSetLookMode(mode!=0);UpdatePitch();pose(0);
    for(int j=0;j<120;j++){Render3D();if(!gpu||PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME)break;Sleep(12);}
    CHECK((mode!=0)==!!VolumeActive());CHECK(!gpu||PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME);
    BenchResetRun();RelicResetRun();trainingMode=1;WalletAddRun(50000);
    CHECK(pay(BENCH_SAVER));double drain=BatteryDrainRate();
    double walls[3],floor[3],models[3],noTorch[3];
    for(int s=0;s<3;s++){
        if(s==1)CHECK(pay(BENCH_BRIGHT)&&fabsf(BenchLightRangeMul()-1.25f)<.001f);
        if(s==2)CHECK(pay(BENCH_SEARCHLIGHT)&&fabsf(BenchLightRangeMul()-1.75f)<.001f&&fabs(BatteryDrainRate()/drain-1.20f)<.001f);
        pose(0);Render3D();walls[s]=sample(47,47,53,51);floor[s]=sample(46,60,54,67);
        char name[64];snprintf(name,sizeof name,"torch-%d-wall-%d.ppm",mode,s);ppm(name);
        pose(1);Render3D();models[s]=sample(47,52,53,60);snprintf(name,sizeof name,"torch-%d-model-%d.ppm",mode,s);ppm(name);
        flashlightOn=0;Render3D();noTorch[s]=sample(47,52,53,60);
        printf("PATH=%d STAGE=%d wall=%.3f floor=%.3f model=%.3f off=%.3f drain=%.4f\n",mode,s,walls[s],floor[s],models[s],noTorch[s],BatteryDrainRate());
    }
    /* Compare measured pixels, not the multiplier definition. */
    CHECK(walls[1]>walls[0]&&walls[2]>walls[1]);
    CHECK(floor[1]>floor[0]&&floor[2]>floor[1]);
    CHECK(models[1]>models[0]&&models[2]>models[1]);
    CHECK(fabs(noTorch[2]-noTorch[0])<1.5);
    ShutdownWorkers();PlatGpuWallShutdown();return 0;
}
