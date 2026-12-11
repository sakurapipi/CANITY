/* Native CPU frame-tail witness on an isolated desktop. Never uses WinMain or
 * the user's desktop/save; never opens a visible window on that desktop. */
#include "common.h"
#include "desktop_pacing.h"
#include "loop_api.h"
#include "loop_private.h"
#include "render.h"
#include "state.h"
#include "sprites.h"
#include "perception.h"
#include "art.h"
#include "game.h"
#include "world_api.h"
#include "ui.h"
#include "present_api.h"
#include "core_rng.h"
#include "map_rooms.h"
#include "plat.h"
#include <inttypes.h>

static LARGE_INTEGER frequency;
static int64_t raster_ticks, present_ticks, hand_ticks, eye_ticks;
static int raster_calls, present_calls, hand_calls, eye_calls;
static int64_t counter(void) { LARGE_INTEGER v;QueryPerformanceCounter(&v);return (int64_t)v.QuadPart; }
static double ms(int64_t a) { return 1000.0*(double)a/(double)frequency.QuadPart; }

void __real_Render3D(void);
void __wrap_Render3D(void) {
    const int64_t t=counter();__real_Render3D();raster_ticks+=counter()-t;++raster_calls;
}
void __real_DrawViewModel(void);
void __wrap_DrawViewModel(void) {
    const int64_t t=counter();__real_DrawViewModel();hand_ticks+=counter()-t;++hand_calls;
}
void __real_UiDreamFrame(void);
void __wrap_UiDreamFrame(void) {
    const int64_t t=counter();__real_UiDreamFrame();eye_ticks+=counter()-t;++eye_calls;
}
void __real_PlatPresentFrame(const PlatPresentRect*,const unsigned int*,int,int);
void __wrap_PlatPresentFrame(const PlatPresentRect* r,const unsigned int* src,int sw,int sh) {
    const int64_t t=counter();__real_PlatPresentFrame(r,src,sw,sh);present_ticks+=counter()-t;++present_calls;
}

static uint64_t hash(const void *data,size_t bytes) {
    const unsigned char *p=(const unsigned char*)data;
    uint64_t h=UINT64_C(14695981039346656037);
    while(bytes--)h=(h^*p++)*UINT64_C(1099511628211);
    return h;
}
static int encounter(void) {
    for(int y=2;y<MAP_HEIGHT-2;y++) for(int x=1;x<MAP_WIDTH-6;x++) {
        int clear=1;
        for(int j=-1;j<=1;j++)for(int i=0;i<3;i++)
            if(worldMap[y+j][x+i]!=0)clear=0;
        if(!clear)continue;
        posX=x+.25f;posY=y+.5f;dirX=1;dirY=0;ApplyFov();
        for(int j=0;j<MON_HUNTER_MAX;j++) {
            Monster* m=&monHunters[j];
            m->active=1;m->x=posX+(j==1?2.44f:1.95f);m->y=posY+(j-1)*.81f;
            m->facing=3.14159265f+(j-1)*.4f;m->walkPhase=.4f+j*.32f;
        }
        /* Staged production search props placed on walkable, unobstructed tiles. */
        containers[0]=(Container){.active=1,.x=posX+1.32f,.y=posY+.64f};
        containers[1]=(Container){.active=1,.x=posX+1.53f,.y=posY-.58f,.searched=1};
        if(containerCount<2)containerCount=2;
        return 1;
    }
    return 0;
}
static void script(int scene,int frame,int cycle) {
    /* Drive a reproducible presentation sequence, NOT the real-time simulation.
     * Cycle positions mimic turning, hunting poses, held-light and wrench motion. */
    int q=frame%cycle;
    float time=(float)q/60.0f;
    g_timeSec=5.0+(scene?6.0*(double)q/(double)(cycle-1):time);
    bobPhase=time*9.5f;
    if(!scene)return; /* Normal room, no combat animation. */
    float yaw=.135f*sinf(time*5.2f);
    dirX=cosf(yaw);dirY=sinf(yaw);ApplyFov();
    sanity=3.0f+7.0f*(1+sinf(time*3.0f));
    for(int j=0;j<MON_HUNTER_MAX;j++) {
        monHunters[j].walkPhase=.4f+j*.32f+time*(6.5f+j);
        monHunters[j].facing=3.14159265f+(j-1)*.4f+.45f*cosf(time*4.0f+j*.4f);
    }
    /* Sweep all 12 real animation poses plus idle in the same fixed cycle. */
    int swingFrame=q%24;
    wrenchSwingFxT=swingFrame<12?(1-(swingFrame+.45f)/12)*WRENCH_SWING_TIME*1.9f:0.0f;
}
int main(int argc,char **argv) {
    HDESK original=NULL,privateDesk=NULL;
    if(argc!=6 || !getenv("CANITY_DATA_DIR") || !QueryPerformanceFrequency(&frequency))return 2;
    int scene=atoi(argv[1]), hwnd=atoi(argv[2]),cycle=atoi(argv[3]),gap=atoi(argv[4]),frames=atoi(argv[5]);
    if(scene<0||scene>1||hwnd<0||hwnd>2||cycle<12||gap<0||frames<2||cycle+gap+frames>4096)return 3;
    if(hwnd) {
        /* Never call SwitchDesktop, SetFocus or SetForegroundWindow. A client on
         * this private desktop exercises the native presentation APIs, not DWM
         * compositor/vblank/scanout. The HWND is never visible to the user. */
        char dn[100];snprintf(dn,sizeof dn,"CANITY-Frame-QA-%lu",(unsigned long)GetCurrentProcessId());
        original=GetThreadDesktop(GetCurrentThreadId());
        privateDesk=CreateDesktopA(dn,NULL,NULL,0,DESKTOP_CREATEWINDOW|DESKTOP_READOBJECTS|DESKTOP_WRITEOBJECTS,NULL);
        if(!privateDesk||!SetThreadDesktop(privateDesk))return 4;
        SetProcessDPIAware();
        WNDCLASSA wc={0};wc.lpfnWndProc=DefWindowProcA;wc.hInstance=GetModuleHandleA(NULL);wc.lpszClassName="CANITYFrameQA";
        if(!RegisterClassA(&wc))return 5;
        g_hwnd=CreateWindowExA(WS_EX_NOACTIVATE,wc.lpszClassName,"CANITY frame QA (private desktop)",
            WS_POPUP|WS_VISIBLE,0,0,2560,hwnd==1?1440:1800,NULL,NULL,wc.hInstance,NULL);
        if(!g_hwnd||GetForegroundWindow()==g_hwnd)return 6;
    }
    int key=-1;
    for(int i=0;i<SETTING_COUNT;i++)if(settings[i].value==&renderScaleIndex)key=i;
    if(key<0)return 7;
    int fi=-1;for(int i=0;i<5;i++)if(fpsCaps[i]==0)fi=i;
    if(fi<0)return 8;
    fpsCapIndex=fi;resIndex=6;winW=2560;winH=1440;renderScaleIndex=0;
    rng_world_seed(252);RunRngSeed(252);
    const int64_t boot=counter();
    InitPixels();const int64_t surface=counter();
    SpritesInit();GenerateThemeTextures(0);BuildShadeTables();const int64_t assets=counter();
    InitWorkers();LoopQueueStart(START_NORMAL,0);StartGame();const int64_t level=counter();
    sanity=scene?3.0f:SanityMax();vignetteOn=1;showFps=0;
    if(scene&&!encounter())return 9;
    ApplySetting(key,0);
    int cw,ch;PlatWindowSize(&cw,&ch);
    if(currentState!=STATE_PLAYING||renderW!=2560||renderH!=1440||!pixels||cw!=2560||ch!=(hwnd==2?1800:1440))return 10;
    PlatPresentRect pr=PresentRectForClient(cw,ch);
    const int64_t prepared=counter();
    printf("SCENE %d %d %d %d %d %d %d %d %016" PRIx64 " %.6f %.6f %d\n",scene,hwnd,renderW,renderH,cw,ch,pr.fullBleed,
        roomSeedUsed,hash(worldMap,sizeof(worldMap)),(double)posX,(double)posY,fpsCaps[fpsCapIndex]);
    typedef struct{double elapsed,world,hand,eye,gdi,flush,between;int stage,swing;} Record;
    static Record rec[4096];
    DesktopFramePacer pacer={-1,0.0};
    int64_t last=0;
    for(int n=0;n<cycle+gap+frames;n++) {
        const double now=(double)counter()/(double)frequency.QuadPart;
        if(!DesktopFrameReady(&pacer,1,fpsCaps[fpsCapIndex],now,0)||DesktopFrameWaitMs(&pacer,now+.008,now))return 11;
        int scriptFrame=n<cycle?n:n<cycle+gap?n-cycle:n-cycle-gap;
        script(scene,scriptFrame,cycle);
        raster_ticks=present_ticks=hand_ticks=eye_ticks=0;raster_calls=present_calls=hand_calls=eye_calls=0;
        const int64_t t0=counter();RenderFrame();const int64_t t1=counter();
        GdiFlush();const int64_t t2=counter();
        if(raster_calls!=1||present_calls!=1||hand_calls!=1||eye_calls!=1)return 13;
        rec[n]=(Record){ms(t1-t0),ms(raster_ticks),ms(hand_ticks),ms(eye_ticks),ms(present_ticks),ms(t2-t1),last?ms(t2-last):0.0,
            n<cycle?0:n<cycle+gap?1:2,scene&&scriptFrame%cycle%24<12};
        last=t2;
    }
    for(int n=0;n<cycle+gap+frames;n++)
        printf("%d,%d,%d,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",n,rec[n].stage,rec[n].swing,rec[n].elapsed,rec[n].world,
            rec[n].hand,rec[n].eye,rec[n].gdi,rec[n].flush,rec[n].between);
    printf("BOOT %.6f %.6f %.6f %.6f %.6f\n",
        ms(surface-boot),ms(assets-surface),ms(level-assets),ms(prepared-level),ms(prepared-boot));
    printf("HASH %016" PRIx64 "\n",hash(pixels,(size_t)renderW*renderH*sizeof(*pixels)));
    ShutdownWorkers();
    if(g_hwnd){DestroyWindow(g_hwnd);g_hwnd=NULL;}
    PlatShutdown();if(privateDesk){SetThreadDesktop(original);CloseDesktop(privateDesk);}
    return 0;
}
