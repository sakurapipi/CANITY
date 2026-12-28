#include "rc4_room_walk_helpers.h"
int main(int argc,char **argv){
    int gpu=atoi(argv[1]),zh=atoi(argv[2]);(void)argc;
    if(!getenv("CANITY_DATA_DIR")||g_hwnd)return 3;
    resIndex=2;winW=1280;winH=720;renderScaleIndex=0;g_lang=zh;
    rng_world_seed(31);RunRngSeed(31);PlatPresentLoadPreference();InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();if(currentState!=STATE_PLAYING||LoopRunReplacementPending())return 4;
    CanitySetRuleVersion(CANITY_RULES_256_RC1);Config256SetSeedOverride(1,31);currentLevel=8;GenerateLevel();
    for(int i=0;i<80;i++){Render3D();if(!gpu||UiFieldCombine())break;Sleep(8);}
    printf("route=%d chosen=%d hardware=%d f8=%d\n",PlatGpuWallRoute(),gpu,UiFieldCombine(),Env256IsFinalContainmentFloor(currentLevel));
    if(UiFieldCombine()!=gpu)return 5;
    if(!aim(hatches[0].x,hatches[0].y,4,0)){printf("no live hatch focus\n");return 1;}
    g_lang=zh;roomTheme.guideExpanded=1;
    printf("pos=%.2f,%.2f interaction=%d/%d condition=%s\n",posX,posY,hoverKind,hoverIndex,RoomThemeEffectLine(0));
    capture("f8-focus.ppm");
    SaveGame();printf("wrote dedicated preinteraction fixture, hasRun=%d\n",SaveHasPendingRun());
    keys[g_bindings[ACT_INTERACT]]=1;keyPressed[g_bindings[ACT_INTERACT]]=1;
    for(int t=0;t<145&&!roomTheme.spent;t++){Update(.05f);keyPressed[g_bindings[ACT_INTERACT]]=0;}
    keys[g_bindings[ACT_INTERACT]]=0;Update(.016f);
    printf("after hold state=%d spent=%d used=%d remaining=%.2f receipt=%s\n",currentState,roomTheme.spent,(int)Env256F8UsedController(),Env256F8Remaining(),RoomThemeNotification());
    capture("f8-activated.ppm");int ok=roomTheme.spent && Env256F8UsedController()==F8_CTRL_POWER;
    if(ok){SaveGame();LoadSettings();ContinueRun();printf("reload floor=%d spent=%d used=%d remaining=%.2f\n",currentLevel,roomTheme.spent,Env256F8UsedController(),Env256F8Remaining()); ok=roomTheme.spent&&Env256F8UsedController()==F8_CTRL_POWER;}
    ShutdownWorkers();return ok?0:8;
}
