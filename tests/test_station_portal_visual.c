/* Offscreen capture of the real CPU/D3D/portable ray paths. Separate profile
   from the user's game. The room seed and camera poses are staged; progression
   and saves are covered independently in test_airlock257_native. */
#include "rc4_room_walk_helpers.h"
#include "airlock.h"
static int faceDoor(AirDoor d){
    for(float depth=1.75f;depth>=.72f;depth-=.1f){
        float x=d.x-depth*d.nx,y=d.y-depth*d.ny;
        if(Blocked(x,y)||!HasLOS(x,y,d.x-.06f*d.nx,d.y-.06f*d.ny))continue;
        posX=x;posY=y;dirX=(float)d.nx;dirY=(float)d.ny;ApplyFov();return 1;
    }
    return 0;
}
int main(int argc,char **argv){
    if(argc!=2 || !getenv("CANITY_DATA_DIR") || g_hwnd)return 2;
    int gpu=atoi(argv[1]);(void)aim;
    resIndex=2;winW=1280;winH=720;renderScaleIndex=0;g_lang=LANG_EN;
    rng_world_seed(31);RunRngSeed(31);PlatPresentLoadPreference();InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    CanitySetRuleVersion(CANITY_RULES_256_RC1);Config256SetSeedOverride(1,257071u);
    LoopQueueStart(START_NORMAL,0);StartGame();
    if(currentState!=STATE_PLAYING || LoopRunReplacementPending())return 3;
    for(int t=0;t<80;t++){Render3D();if(!gpu || UiFieldCombine())break;Sleep(8);}
    if(UiFieldCombine()!=gpu)return 4;
    AirDoor d;
    currentLevel=2;GenerateLevel();
    if(!AirGetDoor(1,&d) || !faceDoor(d))return 5;
    capture("arrival-closed.ppm");
    if(!AirGetDoor(0,&d) || !faceDoor(d))return 6;
    breakerOpen=0;capture("exit-closed.ppm");breakerOpen=1;capture("exit-open.ppm");
    posX=exitX;posY=exitY;AirEnter();air.x=3.6f;dirX=-1;dirY=0;ApplyFov();
    monHunters[0].active=0;
    RenderFrame();
    size_t bytes=(size_t)renderW*renderH*sizeof *pixels;
    unsigned *empty=malloc(bytes);
    if(!empty)return 8;
    memcpy(empty,pixels,bytes);
    monHunters[0].active=1;monHunters[0].x=exitX;monHunters[0].y=exitY;monHunters[0].stun=0;
    for(int i=0;i<25;i++)AirTickAdmitted(.02f);
    if(!AirFollowerAt(0,NULL,NULL))return 7;
    capture("station-follower.ppm");
    /* Logical admission alone can pass while the cabin frustum hides the actor.
       Compare the central view, excluding HUD, held tools and the screen edges. */
    int changed=0;
    for(int y=renderH/3;y<renderH*2/3;y++)for(int x=renderW*2/5;x<renderW*3/5;x++){
        int idx=y*renderW+x;
        if(abs((int)(empty[idx]&255)-(int)(pixels[idx]&255))>16)changed++;
    }
    free(empty);
    printf("station follower changed %d centre pixels\n",changed);
    if(changed<renderW*renderH/1500)return 9;
    printf("station-viz GPU=%d active=%d snapshots=4\n",gpu,UiFieldCombine());ShutdownWorkers();return 0;
}
