/* Offscreen stills from actual fixtures and actual cabin. Fails a claimed
    Combine capture if the renderer fell back to the software path. */
#include "rc4_room_walk_helpers.h"
#include "spatial_anchor.h"
#include "airlock.h"
int main(int argc,char **argv){
    if(argc!=2||!getenv("CANITY_DATA_DIR")||g_hwnd)return 2;
    (void)aim;int gpu=atoi(argv[1]),dual=0,bank=0;
    resIndex=2;winW=1280;winH=720;renderScaleIndex=0;g_lang=LANG_EN;
    rng_world_seed(31);RunRngSeed(31);PlatPresentLoadPreference();
    InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();
    if(currentState!=STATE_PLAYING||LoopRunReplacementPending())return 3;
    for(int t=0;t<80;t++){Render3D();if(!gpu||UiFieldCombine())break;Sleep(8);}
    if(UiFieldCombine()!=gpu)return 4;
    for(unsigned n=0;n<84&&(!dual||!bank);n++){
        currentLevel=1+(int)(n%7);Config256SetSeedOverride(1,8039+n);GenerateLevel();
        for(int j=0;j<containerCount;j++){
            const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_CONTAINER,j);
            if(!a||(!a->flushVault&&!SpatialCabinetTiers(&containers[j])))continue;
            if(a->flushVault?bank:dual)continue;
            float xx=a->approachX,yy=a->approachY;
            float range=hypotf(a->x-xx,a->y-yy);if(range<.01f||Blocked(xx,yy))continue;
            posX=xx;posY=yy;dirX=(a->x-xx)/range;dirY=(a->y-yy)/range;ApplyFov();
            if(a->flushVault){capture("bank.ppm");bank=1;}
            else {capture("drawers.ppm");dual=1;}
        }
    }
    AirEnter();air.x=3.2f;air.y=2.3f;dirX=.99f;dirY=.1411f;ApplyFov();capture("cabin.ppm");
    printf("boot CPU=%d trueCombine=%d bank=%d drawers=%d cabin=%d\n",!gpu,UiFieldCombine(),bank,dual,air.phase!=0);
    return !(bank&&dual&&air.phase&&UiFieldCombine()==gpu);
}
