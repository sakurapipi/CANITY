/* Hidden/headless actual Render3D. Link native game objects with the wrapper flags in the runner. */
#include "common.h"
#include "cell_meta.h"
#include "core_rng.h"
#include "game.h"
#include "state.h"
#include "loop_api.h"
#include "loop_private.h"
#include "player_api.h"
#include "render.h"
#include "sprites.h"
#include "wall_combine.h"
#include "plat.h"
#include "present_api.h"

#define MUST(p) do{if(!(p)){fprintf(stderr,"FAIL line %d: %s (route=%d)\n",__LINE__,#p,PlatGpuWallRoute());exit(2);}}while(0)
void __wrap_PlatShowCursor(int visible){(void)visible;}
void __wrap_PlatSetCapture(int on){(void)on;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
int __real_PlatGpuWallWanted(void);
int __real_PlatGpuWallSubmit(const WallCombineColumn*,const WallCombineAtlas*,int,int);
int __real_PlatGpuWallFinish(const WallCombineColumn*,unsigned*,int,int);

int __real_PlatGpuWallCanSkip(uint32_t,int,int);
static int enable,fastAllowed=1,accepted,rejected,started,fastAccepted,deferredCalls,notSubmitted;
static unsigned nativeAuditedPixels;
int __wrap_PlatGpuWallCanSkip(uint32_t gen,int w,int h){
    return enable&&fastAllowed&&__real_PlatGpuWallCanSkip(gen,w,h);
}
static unsigned long long sampledWords,architecture,fog,blood;
static int inject;
int __wrap_PlatGpuWallWanted(void){return enable&&__real_PlatGpuWallWanted();}
int __wrap_PlatGpuWallSubmit(const WallCombineColumn *columns,const WallCombineAtlas*a,int w,int h){
    int count=0;for(int x=0;x<w;++x)count+=(columns[x].flags&WALL_COMBINE_DEFERRED)!=0;
    deferredCalls+=count>0;
    int result=__real_PlatGpuWallSubmit(columns,a,w,h);
    if(!result&&count)++notSubmitted;
    started+=result;
    return result;
}
int __wrap_PlatGpuWallFinish(const WallCombineColumn *columns,unsigned*rgb,int w,int h){
    int result=__real_PlatGpuWallFinish(columns,rgb,w,h);
    if(!result){++rejected;return result;}
    ++accepted;
    int pass=PlatGpuWallDisposition();
    fastAccepted+=pass==PLAT_GPU_WALL_DISP_FAST;
    unsigned deferred=0;
    for(int x=0;x<w;++x){
        const WallCombineColumn *q=columns+x;
        if(!(q->flags&WALL_COMBINE_VALID))continue;
        float depth;memcpy(&depth,&q->depthBits,4);MUST(depth==zBuffer[x]);
        sampledWords+=q->end-q->top;
        if(pass==PLAT_GPU_WALL_DISP_FAST)nativeAuditedPixels+=q->end-q->top;
        deferred+=(q->flags&WALL_COMBINE_DEFERRED)!=0;
        architecture+=(q->flags&WALL_COMBINE_ARCHITECTURE)!=0;
        fog+=q->eventFog!=0;
        blood+=(q->flags&WALL_COMBINE_BLOOD)!=0;
    }
    MUST((pass==PLAT_GPU_WALL_DISP_FAST)==(deferred>0));
    return result;
}
static uint64_t hash(const unsigned *img,size_t n){
    uint64_t v=UINT64_C(1469598103934665603);
    for(size_t i=0;i<n;i++)v=(v^img[i])*UINT64_C(1099511628211);
    return v;
}
static void scene(const char *tag,int attempts) {
    int a=accepted,s=started,r=rejected;
    enable=0;Render3D();size_t words=(size_t)renderW*renderH;
    uint64_t before=hash(pixels,words);
    enable=1;
    for(int k=0;k<attempts&&a==accepted;++k){
        Render3D();
        MUST(hash(pixels,words)==before);
        if(PlatGpuWallRoute()==PLAT_GPU_WALL_FALLBACK&&!__real_PlatGpuWallWanted())break;
        if(a==accepted)Sleep(6);
    }
    printf("%s %dx%d commits=%d started=%d rejected=%d route=%d frame=%016llx\n",
      tag,renderW,renderH,accepted-a,started-s,rejected-r,PlatGpuWallRoute(),(unsigned long long)before);
    if(inject<=2&&inject){MUST(PlatGpuWallRoute()==PLAT_GPU_WALL_FALLBACK && a==accepted);}
    else {MUST(PlatGpuWallRoute()==PLAT_GPU_WALL_ACTIVE&&accepted>a);}
}
static double timestamp(void) {
    LARGE_INTEGER now,freq;
    QueryPerformanceCounter(&now);QueryPerformanceFrequency(&freq);
    return 1000.0*now.QuadPart/freq.QuadPart;
}
static int compareDouble(const void *a,const void *b) {
    double x=*(const double*)a,y=*(const double*)b;return (x>y)-(x<y);
}
static void timing(void) {
    const int n=24;
    double times[3][n];int good[3]={0},fast[3]={0},replayed[3]={0};
    enable=0;Render3D();size_t words=(size_t)renderW*renderH;
    uint64_t ref=hash(pixels,words);
    for(int i=0;i<n;++i){
         for(int j=0;j<3;++j){
             int mode=(i+j)%3,old=accepted,of=fastAccepted;
             enable=mode!=0;fastAllowed=mode==2;
             double enter=timestamp();Render3D();times[mode][i]=timestamp()-enter;
             good[mode]+=accepted-old;fast[mode]+=fastAccepted-of;
             replayed[mode]+=enable&&PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_REPLAY;
             MUST(ref==hash(pixels,words));
         }
    }
    const char *names[]={"CPU","GPU-verify","GPU-fast"};
    for(int i=0;i<3;++i){
        qsort(times[i],n,sizeof times[i][0],compareDouble);
        printf("same-scene Render3D %s n=%d p50=%.3f p95=%.3f GPU=%d fast=%d replay=%d (not FPS)\n",
           names[i],n,times[i][n/2],times[i][(n*95+99)/100-1],good[i],fast[i],replayed[i]);
    }
    MUST(good[0]==0&&fast[1]==0&&good[1]>0&&fast[2]>0);
    fastAllowed=1;
}
int main(void) {
    setvbuf(stdout,NULL,_IONBF,0);
    const char*dir=getenv("CANITY_DATA_DIR");
    const char*test=getenv("CANITY_GPU_WALL_TEST_FAIL");
    inject=test?atoi(test):0;
    MUST(dir&&strstr(dir,"gpu-wall-witness-")&&!g_hwnd);
    isFullscreen=1;resIndex=6;winW=2560;winH=1440;renderScaleIndex=0;
    if(getenv("CANITY_WALL_TEST_720")){resIndex=2;winW=1280;winH=720;}
    srand(252);rng_world_seed(252);RunRngSeed(252);
    PlatPresentLoadPreference();MUST(PlatPresentMode()==PRESENT_GPU_COMBINE);
    InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();
    MUST(!g_hwnd&&currentState==STATE_PLAYING&&renderW==winW&&renderH==winH);
    g_timeSec=7;flashlightOn=1;battery=75;vignetteOn=0;
    RenderSetLookMode(0);
    scene("legacy maze",36);
    if(inject){
        if(inject>=3){
            unsigned words=(unsigned)renderW*(unsigned)renderH;
            enable=0;Render3D();uint64_t ref=hash(pixels,words);
            enable=fastAllowed=1;int fail=0;
            for(int i=0;i<18&&!fail;++i){
                Render3D();MUST(hash(pixels,words)==ref);
                fail=PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_REPLAY;
                if(!fail)Sleep(3);
            }
            printf("deferred fault=%d replay=%d early=%d late_or_budget=%d full_cpu_frame=%016llx\n",
                inject,fail,notSubmitted,rejected,(unsigned long long)ref);
            MUST(fail&&deferredCalls&&((inject==3||inject==4)?notSubmitted>0:rejected>0));
            if(inject==6){
                int before=fastAccepted;
                for(int i=0;i<20&&before==fastAccepted;++i){ Render3D();MUST(hash(pixels,words)==ref);Sleep(3); }
                MUST(fastAccepted>before);
            }
        }
        goto done;
    }
    RenderSetLookMode(1);RenderAddPitchInput(.85f);UpdatePitch();
    scene("native pitched maze",5);
    levelEvent=EV_BLOOD_MOON;
    scene("native blood moon",5);
    levelEvent=EV_FOG;
    int found=0;
    for(int y=1;y<MAP_HEIGHT-1&&!found;y++)
        for(int x=1;x<MAP_WIDTH-7&&!found;x++){
            int clear=1;for(int k=0;k<=6;k++)if(worldMap[y][x+k]>0)clear=0;
            if(!clear)continue;
            posX=x+.5f;posY=y+.5f;dirX=1;dirY=0;ApplyFov();found=1;
        }
    MUST(found);scene("native fog hall",5);
    levelEvent=-1;
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)if(worldMap[y][x]>0){
        cellMeta[y][x].flags|=CELLFLAG_ROOMWALL;
        cellMeta[y][x].themeId=(x+y)%THEME_COUNT;
    }
    GenerateThemeTextures((themeId+1)%THEME_COUNT);
    scene("native architecture after atlas change",5);
    RenderSetLookMode(0);
    scene("legacy architecture",5);
    MUST(accepted>=6&&architecture>0&&fog>0&&blood>0);
    WallCombineColumn noColumns[MAX_SCREEN]={0};
    MUST(!__real_PlatGpuWallSubmit(noColumns,NULL,renderW,renderH));
    MUST(PlatGpuWallRoute()==PLAT_GPU_WALL_FALLBACK && __real_PlatGpuWallWanted());
    scene("valid scene recovers after an empty producer packet",5);
    timing();
    MUST(PlatPresentSetMode(PRESENT_CPU_ONLY));MUST(!__real_PlatGpuWallWanted()&&PlatGpuWallRoute()==PLAT_GPU_WALL_OFF);
    enable=1;int b=accepted;Render3D();MUST(b==accepted);
done:
    printf("real native wall witness: %d commits (%d fast with %u externally verified wall words), %llu total wall words, %llu architectural columns, %llu fog, %llu blood\n",
        accepted,fastAccepted,nativeAuditedPixels,sampledWords,architecture,fog,blood);
    ShutdownWorkers();PlatShutdown();return 0;
}
