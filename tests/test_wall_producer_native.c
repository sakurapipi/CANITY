/* Native renderer producer witness (CPU decoder, not a GPU performance test).
   Link ordinary game objects + this file, wrapping PlatShowCursor, PlatSetCapture,
   PlatSetCursorPos, PlatGpuWallWanted, PlatGpuWallSubmit, and PlatGpuWallFinish.
   Tests exercise original CPU pixels; these wrappers never apply a GPU result. */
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
static unsigned sumCols,archCols,fogCols,bloodCols,sameWords;
static unsigned seenGeneration,firstGeneration;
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
int __wrap_PlatGpuWallSubmit(const WallCombineColumn *c,const WallCombineAtlas *a,int w,int h) {
    FAIL(submitted==NULL&&c&&a&&w==renderW&&h==renderH&&a->generation);
    ++submits;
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
        if(!(q.flags&WALL_COMBINE_VALID))continue;
        FAIL(q.end>q.top&&q.end<=h&&q.texX<128&&q.k8<=1023&&q.mip<5&&q.mat<=7&&q.eventFog<=232);
        float depth,texPos,step;
        memcpy(&depth,&q.depthBits,4);memcpy(&texPos,&q.texPosBits,4);memcpy(&step,&q.stepBits,4);
        FAIL(isfinite(depth)&&depth==zBuffer[x]&&isfinite(texPos)&&isfinite(step));
        int room=(q.flags&WALL_COMBINE_ARCHITECTURE)!=0;
        FAIL(room==(q.mat>0));
        unsigned int filt=(q.flags&WALL_COMBINE_BLOOD)!=0;
        sumCols++;archCols+=room;bloodCols+=filt;fogCols+=q.eventFog!=0;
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
            if(rgb!=pix[(size_t)y*w+x]){
                fprintf(stderr,"wall x=%d y=%d mat=%u mip=%u expected %08x got %08x\n",x,y,q.mat,q.mip,rgb,pix[(size_t)y*w+x]);exit(3);
            }
            ++sameWords;
        }
    }
    /* QA intentionally NEVER mutates the CPU image, even for successful stub
       results: we test the descriptor bytes at the real phase boundary. */
    return !failFinish;
}
static void run(const char *label,int route) {
    const int s=submits,f=finishes;
    unsigned checked=sameWords,cols=sumCols;
    want=0;failSubmit=0;failFinish=0;Render3D();
    uint64_t before=hash(pixels,(size_t)renderW*renderH);
    FAIL(submitted==NULL&&submits==s&&finishes==f);
    want=1;failSubmit=route==1;failFinish=route==2;Render3D();
    FAIL(submitted==NULL&&submits==s+1&&finishes==f+!failSubmit);
    uint64_t after=hash(pixels,(size_t)renderW*renderH);
    FAIL(before==after);
    if(route!=1){FAIL(sumCols>cols&&sameWords>checked);}
    printf("%s: wall spectra cols=%u RGB words=%u gen=%u unchanged full CPU hash %016llx\n",
            label,sumCols-cols,sameWords-checked,seenGeneration,(unsigned long long)after);
}
int main(void) {
    const char *data=getenv("CANITY_DATA_DIR");
    FAIL(data&&strstr(data,"wall-producer-")&&!g_hwnd);
    isFullscreen=1;resIndex=6;winW=2560;winH=1440;renderScaleIndex=0;
    srand(252);rng_world_seed(252);RunRngSeed(252);
    InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();
    FAIL(!g_hwnd&&currentState==STATE_PLAYING&&renderW==2560&&renderH==1440);
    g_timeSec=7;flashlightOn=1;battery=75;vignetteOn=0;
    RenderSetLookMode(0);renderScaleIndex=0;
    run("legacy generated 2K",0);
    run("rejected Submit",1);
    run("rejected Finish",2);
    RenderSetLookMode(1);RenderAddPitchInput(0.85f);UpdatePitch();
    run("native pitched 2K",0);
    levelEvent=EV_BLOOD_MOON;run("pitched blood-moon color",0);FAIL(bloodCols>0);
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
    FAIL(found);run("pitched foggy hall",0);FAIL(fogCols>0);
    levelEvent=-1;
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)if(worldMap[y][x]>0){
        cellMeta[y][x].flags|=CELLFLAG_ROOMWALL;
        cellMeta[y][x].themeId=(x+y)%THEME_COUNT;
    }
    GenerateThemeTextures((themeId+1)%THEME_COUNT);
    run("pitched native multi-material architecture after atlas regeneration",0);
    RenderSetLookMode(0);
    run("legacy multi-material architecture",0);
    FAIL(archCols>0&&sawChangedAtlas);
    ShutdownWorkers();PlatShutdown();
    printf("Native wall producer PASS: %u RGB words, %u geometry/depth columns, %u architecture, %u fog, %u blood (CPU independent decode)\n",
        sameWords,sumCols,archCols,fogCols,bloodCols);
    return 0;
}
