/* Non-interactive Windows acceptance: production RenderFrame/InitWorkers using Win32 DIB.
 * Separate main; does NOT create/activate a window or time presentation/scanout. */
#include "common.h"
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
#include <inttypes.h>

static uint64_t hash(const void *data,size_t bytes) {
    const unsigned char* p=(const unsigned char*)data;
    uint64_t h=UINT64_C(14695981039346656037);
    while(bytes--) h=(h^*p++)*UINT64_C(1099511628211);
    return h;
}
static void screenshot(const char *path) {
    FILE *f=fopen(path,"wb"); if(!f) exit(30);
    fprintf(f,"P6\n%d %d\n255\n",renderW,renderH);
    for(int y=0;y<renderH;y++) for(int x=0;x<renderW;x++) {
        unsigned c=pixels[y*renderW+x];
        fputc((int)((c>>16)&255),f);fputc((int)((c>>8)&255),f);fputc((int)(c&255),f);
    }
    if(fclose(f)) exit(31);
}
/* Optional staged scene, NOT a natural player encounter. Place the three
 * production Hunter variants on walkable cells in an unchanged generated room. */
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
        return 1;
    }
    return 0;
}
int main(int argc,char **argv) {
    LARGE_INTEGER hz,a,b;
    if(argc!=6 && argc!=7) return 2;
    int res=atoi(argv[1]),tier=atoi(argv[2]),stress=atoi(argv[3]);
    int warm=atoi(argv[4]),frames=atoi(argv[5]);
    if(res<5 || res>6 || tier<0 || tier>3 || stress<0 || stress>3 || warm<2 || frames<2 || frames>4096) return 3;
    if(!getenv("CANITY_DATA_DIR") || !QueryPerformanceFrequency(&hz)) return 4;
    static double ms[4096];
    int key=-1;
    for(int i=0;i<SETTING_COUNT;i++) if(settings[i].value==&renderScaleIndex)key=i;
    if(key<0 || g_hwnd) return 5;
    int fi=-1;for(int i=0;i<5;i++) if(fpsCaps[i]==0)fi=i;
    if(fi<0)return 6;
    fpsCapIndex=fi;
    resIndex=res;winW=resolutions[res][0];winH=resolutions[res][1];
    renderScaleIndex=tier;
    rng_world_seed(252); RunRngSeed(252);
    InitPixels();SpritesInit();GenerateThemeTextures(0);BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();
    if((stress&2) && !encounter())return 8;
    sanity=(stress&1) ? 3.0f : SanityMax();vignetteOn=1;showFps=0;
    ApplySetting(key,tier);
    g_timeSec=4;RenderFrame();g_timeSec=5;RenderFrame();
    if (currentState!=STATE_PLAYING || renderW!=resolutions[res][0] ||
        renderH!=resolutions[res][1] || !pixels || g_hwnd) return 7;
    for(int n=0;n<warm;n++) RenderFrame();
    for(int n=0;n<frames;n++) {
        QueryPerformanceCounter(&a);RenderFrame();QueryPerformanceCounter(&b);
        ms[n]=1000.0*(double)(b.QuadPart-a.QuadPart)/(double)hz.QuadPart;
    }
    GdiFlush();
    uint64_t full=hash(pixels,(size_t)renderW*renderH*sizeof(*pixels));
    if(argc==7)screenshot(argv[6]);
    Render3D(); GdiFlush();
    uint64_t world=hash(pixels,(size_t)renderW*renderH*sizeof(*pixels));
    printf("SCENE %d %d %d %d %d %016" PRIx64 " %016" PRIx64 " %016" PRIx64 " %.6f %.6f %d %.6f\n",
        renderW,renderH,tier,stress,roomSeedUsed,hash(worldMap,sizeof(worldMap)),full,world,
        (double)posX,(double)posY,ArtStyleDoll(),(double)perception.stress);
    for(int n=0;n<frames;n++)printf("%.6f\n",ms[n]);
    ShutdownWorkers();return 0;
}
