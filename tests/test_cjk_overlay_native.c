/* Real canvas rendering of six lock overlays and all tactical item groups.
   Link against production objects. No visible window or player profile. */
#include "rc4_room_walk_helpers.h"
#include "lockbox.h"
#include "tactical_256.h"
#include "tactical_tools.h"
#include "ui_text.h"
static int failures=0,missingFrames=0,lookups=0;
const unsigned long long* __real_CjkRows(unsigned cp,int scale);
const unsigned long long* __wrap_CjkRows(unsigned cp,int scale) {
    ++lookups;
    const unsigned long long *rows=__real_CjkRows(cp,scale);
    if(!rows){fprintf(stderr,"render missing U+%04X scale=%d\n",cp,scale);++missingFrames;}
    return rows;
}
static void check_frame(const char *name){
    int n0=missingFrames;capture(name);printf("%s missing=%d\n",name,missingFrames-n0);
}
int main(int argc,char **argv){
    if(argc!=3||!getenv("CANITY_DATA_DIR")||g_hwnd)return 2;
    (void)aim;
    const int zh=atoi(argv[1]),g=atoi(argv[2]);
    resIndex=2;winW=1280;winH=720;renderScaleIndex=0;g_lang=zh?LANG_ZH:LANG_EN;
    rng_world_seed(31);RunRngSeed(31);PlatPresentLoadPreference();InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();
    if(currentState!=STATE_PLAYING||LoopRunReplacementPending())return 3;
    CanitySetRuleVersion(CANITY_RULES_256_RC1);Config256SetSeedOverride(1,31);currentLevel=2;GenerateLevel();
    g_lang=zh?LANG_ZH:LANG_EN;
    for(int i=0;i<80;i++){Render3D();if(!g||UiFieldCombine())break;Sleep(8);}
    printf("lang=%d askedGPU=%d effectiveCombine=%d route=%d\n",g_lang,g,UiFieldCombine(),PlatGpuWallRoute());
    if(UiFieldCombine()!=g)++failures;
    /* Generate deterministic containers and use the real lock renderer. */
    containerCount=1;containers[0].active=1;containers[0].searched=0;
    containers[0].x=posX+.8f;containers[0].y=posY;
    for(int type=0;type<LOCK_TYPE_COUNT;type++){
        containers[0].locked=1;containers[0].lockType=type;containers[0].lockCode=7310;
        LockOpenFor(0,type);if(!lockActive){++failures;continue;}
        char name[32];snprintf(name,sizeof name,"lock-%d.ppm",type);check_frame(name);CloseLockOverlay();
    }
    /* Each item category is rendered with inventory and status counts, not isolated labels. */
    flares=bottles=smokeBombs=gluePots=echoBolts=decoys=phaseBeacons=2;
    for(int i=0;i<TOOL_COUNT;i++)tactical.inventory[i]=2;
    for(int cat=0;cat<5;cat++){
        Tact256WheelSetOpen(1);Tact256WheelSetCategory(cat);
        int item=Tact256WheelItemAt(cat,0);if(item<0){++failures;continue;}
        throwSelected=item;char name[32];snprintf(name,sizeof name,"items-%d.ppm",cat);check_frame(name);
    }
    /* Earlier smoke and the wheel are both tested explicitly, with real count. */
    Tact256WheelSetOpen(0);throwSelected=2;check_frame("hud-smoke.ppm");
    printf("rendered lookups=%d missing=%d other failures=%d\n",lookups,missingFrames,failures);
    ShutdownWorkers();return failures||missingFrames;
}
