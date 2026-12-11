/* Offline CPU benchmark. See ArtSource/README.md for the native link flags. */
#define main testVolumeMain
#include "test_volume_native.c"
#undef main
static int compareTime(const void *a,const void *b){
    double d=*(const double *)a-*(const double *)b;
    return (d>0)-(d<0);
}
static void measure(const char *label){
    enum { N=60 };
    double times[N],sum=0;
    unsigned hash=2166136261u;
    for(int i=-6;i<N;i++){
        g_timeSec=7+i*.016;
        pitchRatio=.19f*sinf(.075f*i);
        UpdatePitch();
        double start=PlatNow();
        Render3D();
        if(i<0)continue;
        times[i]=(PlatNow()-start)*1000;
        sum+=times[i];
        for(int j=0;j<renderW*renderH;j+=31)hash=(hash^pixels[j])*16777619u;
    }
    qsort(times,N,sizeof *times,compareTime);
    printf("%s mean %.3f median %.3f p95 %.3f ms hash %08x\n",label,sum/N,times[N/2],times[56],hash);
}
int main(void){
    CHECK(getenv("CANITY_DATA_DIR")&&strstr(getenv("CANITY_DATA_DIR"),"depth-test"));
    isFullscreen=1;resIndex=2;winW=1280;winH=720;renderScaleIndex=0;
    srand(253);rng_world_seed(253);RunRngSeed(253);
    PlatPresentLoadPreference();
    CHECK(PlatPresentMode()==PRESENT_CPU_ONLY);
    InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();
    CHECK(currentState==STATE_PLAYING);
    flashlightOn=1;battery=75;vignetteOn=1;
    RenderSetLookMode(1);
    printf("CPU %dx%d 60 frames per scene\n",renderW,renderH);
    measure("maze");
    for(int j=-3;j<=3;j++)for(int i=-2;i<=9;i++)worldMap[17+j][17+i]=abs(j)==3||i==-2||i==9;
    posX=17.5f;posY=17.5f;dirX=1;dirY=0;ApplyFov();
    containerCount=roomPropCount=hideSpotCount=mimicCount=0;
    breaker.active=safeRoom.active=0;
    ThreatTierRestore(1,3,0);
    for(int i=0;i<3;i++){
        Monster *m=&monHunters[i];m->active=1;
        m->x=posX+1.45f+i*.62f;m->y=posY+(i==1?-.97f:i==2?1.23f:0);
        m->facing=3.14159265f;
    }
    measure("three");
    flashlightOn=0;
    measure("dark");
    CHECK(VolumeActive()&&PlatGpuWallRoute()==PLAT_GPU_WALL_OFF);
    ShutdownWorkers();PlatGpuWallShutdown();
    return 0;
}
