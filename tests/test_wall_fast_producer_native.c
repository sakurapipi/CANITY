/* Native proof of omitted walls, real CPU fallback and fast wall-worker timing.
   Link ordinary game objects + this file, wrapping PlatShowCursor, PlatSetCapture,
   PlatSetCursorPos, PlatGpuWallWanted, PlatGpuWallCanSkip, PlatGpuWallSubmit,
   PlatGpuWallFinish and PlatGpuWallReportReplay. This fixture never uses the
   GPU: an independent software decoder simulates same-frame acceptance. */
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

#define FAIL(e) do{if(!(e)){fprintf(stderr,"wall producer line %d: %s\n",__LINE__,#e);exit(2);}}while(0)
void __wrap_PlatShowCursor(int visible){(void)visible;}
void __wrap_PlatSetCapture(int on){(void)on;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}

static WallCombineAtlas atlas;
static const WallCombineColumn *submitted;
static int want,failSubmit,failFinish,submits,finishes;
static unsigned sumCols,archCols,fogCols,sameWords;
static unsigned seenGeneration,firstGeneration,allowGeneration;
static int allowFast,reports,bench,benchN[2];
static unsigned reported,reportedExpected,omitted,retained,poisonCount;
static const unsigned poison=0xF13579BDu;
static LARGE_INTEGER qpcFreq,qpcStart;
enum { SAMPLES=12 };
static double samples[2][SAMPLES];
static int cmp(const void*a,const void*b){double x=*(const double*)a,y=*(const double*)b;return (x>y)-(x<y);}
static void poisonCPU(void){
    for(size_t i=0;i<(size_t)renderW*renderH;i++)pixels[i]=poison;
}
static int sawChangedAtlas;

static uint64_t hash(const unsigned int *img,size_t n){
    uint64_t v=UINT64_C(1469598103934665603);
    for(size_t i=0;i<n;i++)v=(v^img[i])*UINT64_C(1099511628211);
    return v;
}
static unsigned int blend(unsigned int c,unsigned int t,unsigned a){
    unsigned rr=(((c>>16)&255)*(256-a)+((t>>16)&255)*a)>>8;
    unsigned gg=(((c>>8)&255)*(256-a)+((t>>8)&255)*a)>>8;
    unsigned bb=((c&255)*(256-a)+(t&255)*a)>>8;
    return (rr<<16)|(gg<<8)|bb;
}
static unsigned int light(unsigned int c,int factor) {
    unsigned rr=(((c>>16)&255u)*(unsigned)factor)>>8;
    unsigned gg=(((c>>8)&255u)*(unsigned)factor)>>8;
    unsigned bb=((c&255u)*(unsigned)factor)>>8;
    return (rr<<16)|(gg<<8)|bb;
}
static int lo(int a,int b){return a<b?a:b;}
static int hi(int a,int b){return a>b?a:b;}
int __wrap_PlatGpuWallWanted(void){return want;}
int __wrap_PlatGpuWallCanSkip(uint32_t generation,int width,int height){
    FAIL(width==renderW&&height==renderH);
    if(bench)QueryPerformanceCounter(&qpcStart);
    return allowFast&&(allowGeneration==0||allowGeneration==generation);
}
void __wrap_PlatGpuWallReportReplay(unsigned columns,double ms){
    FAIL(ms>=0.0&&columns>0&&columns==reportedExpected);
    ++reports;reported+=columns;
}
int __wrap_PlatGpuWallSubmit(const WallCombineColumn *c,const WallCombineAtlas *a,int w,int h) {
    FAIL(submitted==NULL&&c&&a&&w==renderW&&h==renderH&&a->generation);
    ++submits;
    reportedExpected=0;
    if(bench){
        LARGE_INTEGER end;QueryPerformanceCounter(&end);
        const int arm=allowFast!=0;
        FAIL(benchN[arm]<SAMPLES);
        samples[arm][benchN[arm]++]=1000.0*(end.QuadPart-qpcStart.QuadPart)/qpcFreq.QuadPart;
        for(int x=0;x<w;x++)reportedExpected+=(c[x].flags&WALL_COMBINE_DEFERRED)!=0;
        return 0;
    }
    FAIL(c[w/2].flags&WALL_COMBINE_VALID);
    FAIL(!(c[w/2].flags&WALL_COMBINE_DEFERRED));
    for(int x=0;x<w;x++){
        if(!(c[x].flags&WALL_COMBINE_VALID))continue;
        const int deferred=(c[x].flags&WALL_COMBINE_DEFERRED)!=0;
        if(deferred){
            FAIL(allowFast&&(c[x].end-c[x].top)>=WALL_COMBINE_MIN_DEFERRED);
            ++reportedExpected;
            for(int y=c[x].top;y<c[x].end;y++){
                unsigned expected=y<=h/2?0:poison;
                FAIL(pixels[(size_t)y*w+x]==expected);
                ++poisonCount;
            }
            omitted+=c[x].end-c[x].top;
        } else retained+=c[x].end-c[x].top;
    }
    if(firstGeneration==0)firstGeneration=a->generation;
    if(a->generation!=firstGeneration)sawChangedAtlas=1;
    seenGeneration=a->generation;atlas=*a;
    if(failSubmit)return 0;
    submitted=c;return 1;
}
int __wrap_PlatGpuWallFinish(const WallCombineColumn *c,unsigned int *pix,int w,int h) {
    FAIL(c==submitted&&pix==pixels&&w==renderW&&h==renderH&&atlas.generation==seenGeneration);
    submitted=NULL;++finishes;
    for(int x=0;x<w;x++){
        WallCombineColumn q=c[x];
        int deferred=(q.flags&WALL_COMBINE_DEFERRED)!=0;
        if(!(q.flags&WALL_COMBINE_VALID))continue;
        FAIL(q.end>q.top&&q.end<=h&&q.texX<128&&q.k8<=1023&&q.mip<5&&q.mat<=7&&q.eventFog<=232);
        float depth,texPos,step;
        memcpy(&depth,&q.depthBits,4);memcpy(&texPos,&q.texPosBits,4);memcpy(&step,&q.stepBits,4);
        FAIL(isfinite(depth)&&depth==zBuffer[x]&&isfinite(texPos)&&isfinite(step));
        int room=(q.flags&WALL_COMBINE_ARCHITECTURE)!=0;
        FAIL(room==(q.mat>0));
        unsigned int filt=(q.flags&WALL_COMBINE_BLOOD)!=0;
        sumCols++;archCols+=room;fogCols+=q.eventFog!=0;
        for(int y=q.top;y<q.end;y++){
            int ty=(int)texPos&127;texPos+=step;
            int tx=q.texX,mip=q.mip,edge=128>>mip;
            unsigned src=room?atlas.arch[q.mat-1][(ty&~1)*128+(tx&~1)]
                :atlas.mip[mip][(ty>>mip)*edge+(tx>>mip)];
            int vy=room?ty/2:lo(63,(int)(((float)(y-q.top)*64.0f)/(float)(q.end-q.top+1)));
            int k=lo(1023,hi(0,((q.k8*atlas.vertical[vy])>>8)+atlas.bump[ty*128+tx]));
            int r=lo(255,(int)((((src>>16)&255)*(unsigned)k)>>8)+q.addR);
            int g=lo(255,(int)((((src>>8)&255)*(unsigned)k)>>8)+q.addG);
            int b=lo(255,(int)(((src&255)*(unsigned)k)>>8)+q.addB);
            unsigned rgb=(unsigned)((r<<16)|(g<<8)|b);
            if(filt)rgb=blend(rgb,0x3d2429u,40);
            if(q.eventFog)rgb=blend(rgb,0x27363fu,q.eventFog);
            if(y>=q.aoBot)rgb=light(rgb,hi(116,256-(y-q.aoBot)*13));
            if(y<q.aoTop)rgb=light(rgb,hi(140,256-(q.aoTop-y)*11));
            if(deferred){
                /* The plane pass must still respect the original opaque range.
                   Only the committed synthetic GPU result may fill the span. */
                FAIL(pix[(size_t)y*w+x]==(y<=h/2?0:poison));
                if(!failFinish)pix[(size_t)y*w+x]=rgb;
            } else if(rgb!=pix[(size_t)y*w+x]){
                fprintf(stderr,"wall x=%d y=%d mat=%u mip=%u expected %08x got %08x\n",x,y,q.mat,q.mip,rgb,pix[(size_t)y*w+x]);exit(3);
            }
            ++sameWords;
        }
    }
    /* Failing Finish must be transactional and leave all pixels untouched. */
    return !failFinish;
}
static void run(const char *label,int route,int eligible) {
    const int s=submits,f=finishes,r=reports;
    unsigned checked=sameWords,cols=sumCols,skip0=omitted,keep0=retained,r0=reported;
    want=0;failSubmit=0;failFinish=0;poisonCPU();Render3D();
    uint64_t before=hash(pixels,(size_t)renderW*renderH);
    FAIL(submitted==NULL&&submits==s&&finishes==f);
    want=1;failSubmit=route==1;failFinish=route==2;poisonCPU();Render3D();
    FAIL(submitted==NULL&&submits==s+1&&finishes==f+!failSubmit);
    uint64_t after=hash(pixels,(size_t)renderW*renderH);
    FAIL(before==after);
    if(route!=1){FAIL(sumCols>cols&&sameWords>checked);}
    if(eligible)FAIL(omitted>skip0&&retained>keep0);
    else FAIL(omitted==skip0);
    const int didReplay=eligible&&route!=0;
    FAIL(reports==r+didReplay&&((reported>r0)==didReplay));
    printf("%s: RGB words=%u deferred=%u CPU-original=%u CPU-replayed-cols=%u gen=%u frame %016llx\n",
            label,sameWords-checked,omitted-skip0,retained-keep0,reported-r0,seenGeneration,(unsigned long long)after);
}
static void benchmark(void){
    bench=1;want=1;
    for(int i=0;i<SAMPLES*2;i++){
        allowFast=(i%4==1||i%4==2);
        poisonCPU();Render3D();
    }
    bench=0;
    FAIL(benchN[0]==SAMPLES&&benchN[1]==SAMPLES);
    for(int i=0;i<2;i++)qsort(samples[i],SAMPLES,sizeof(double),cmp);
    printf("wall workers only ABBA p50 full CPU %.3f ms, with true deferred work %.3f ms (no GPU or game FPS)\n",
        samples[0][SAMPLES/2],samples[1][SAMPLES/2]);
}
int main(void) {
    const char *data=getenv("CANITY_DATA_DIR");
    FAIL(data&&strstr(data,"wall-fast-producer-")&&!g_hwnd);
    QueryPerformanceFrequency(&qpcFreq);
    isFullscreen=1;resIndex=6;winW=2560;winH=1440;renderScaleIndex=0;
    srand(252);rng_world_seed(252);RunRngSeed(252);
    InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();
    FAIL(!g_hwnd&&currentState==STATE_PLAYING&&renderW==2560&&renderH==1440);
    g_timeSec=7;flashlightOn=1;battery=75;vignetteOn=0;
    RenderSetLookMode(0);renderScaleIndex=0;
    allowFast=0;run("cold verified original CPU",0,0);
    allowFast=1;
    run("legacy deferred and accepted",0,1);
    run("legacy rejected Submit",1,1);
    run("legacy rejected Finish",2,1);
    benchmark();allowFast=1;
    RenderSetLookMode(1);RenderAddPitchInput(0.85f);UpdatePitch();
    run("native pitched deferred and accepted",0,1);
    levelEvent=EV_BLOOD_MOON;run("pitched blood-moon Submit refusal and CPU replay",1,1);
    levelEvent=EV_FOG;
    /* Search the generated floor for a genuine open run with visible fog. */
    int found=0;
    for(int y=1;y<MAP_HEIGHT-1&&!found;y++)
        for(int x=1;x<MAP_WIDTH-7&&!found;x++){
            int clear=1;
            for(int k=0;k<=6;k++)if(worldMap[y][x+k]>0)clear=0;
            if(!clear)continue;
            posX=x+0.5f;posY=y+0.5f;dirX=1;dirY=0;ApplyFov();found=1;
        }
    FAIL(found);run("pitched foggy hall Finish refusal and CPU replay",2,1);FAIL(fogCols>0);
    levelEvent=EV_MIRROR;run("untested Mirror effect stays original",0,0);
    levelEvent=-1;
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)if(worldMap[y][x]>0){
        cellMeta[y][x].flags|=CELLFLAG_ROOMWALL;
        cellMeta[y][x].themeId=(x+y)%THEME_COUNT;
    }
    allowGeneration=seenGeneration;
    GenerateThemeTextures((themeId+1)%THEME_COUNT);
    run("unknown atlas cannot defer",0,0);
    allowGeneration=seenGeneration;
    run("regenerated architecture allowed after mock reproof",2,1);
    RenderSetLookMode(0);
    run("legacy multi-material architecture Submit refusal",1,1);
    FAIL(archCols>0&&sawChangedAtlas);
    ShutdownWorkers();PlatShutdown();
    FAIL(poisonCount==omitted&&reported>0);
    printf("Native fast producer PASS: %u reference RGB words, %u valid depth columns, %u proven omitted pixel writes, %u replayed columns (successful and forced-failure routes)\n",
        sameWords,sumCols,omitted,reported);
    return 0;
}
