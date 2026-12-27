/* Deterministic interaction approach fixtures, not a manual spawn-to-room walk. */
#include "rc4_room_walk_helpers.h"
static void hold(int ix) {
    int before=ix<0?0:roomProps[ix].searched;
    keys[g_bindings[ACT_INTERACT]]=1;keyPressed[g_bindings[ACT_INTERACT]]=1;
    for(int n=0;n<180;n++){Update(.04f);keyPressed[g_bindings[ACT_INTERACT]]=0;
        if(ix<0?roomTheme.spent:before!=roomProps[ix].searched)break;
    }
    keys[g_bindings[ACT_INTERACT]]=0;Update(.016f);
}
int main(int argc,char **argv){
    if(argc!=2)return 2;
    const int selected=atoi(argv[1]);if(selected<1||selected>8)return 2;
    if(!getenv("CANITY_DATA_DIR")||g_hwnd)return 2;
    rng_world_seed(31);RunRngSeed(31);resIndex=2;winW=1280;winH=720;
    PlatPresentLoadPreference();InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    int fails=0;
    {
        int f=selected;
        LoopQueueStart(START_NORMAL,0);StartGame();
        if(currentState!=STATE_PLAYING||LoopRunReplacementPending())return 7;
        CanitySetRuleVersion(CANITY_RULES_256_RC1);Config256SetSeedOverride(1,31);currentLevel=f;GenerateLevel();
        g_lang=0;carryGold=500;stamina=100;battery=40;sanity=74;throwSelected=0;flares=3;
        int needed=f==1||f==7||f==5?3:(f==2?1:0),chosen=0;
        for(int i=0;i<roomPropCount;i++){if(!RoomPropIsControl(roomProps[i].kind))continue;
            int side=(roomProps[i].kind-ROOMPROP_CONTROL_FIRST)%2;
            if(!(needed&(1<<side)))continue;
            if(!aim(roomProps[i].x,roomProps[i].y,3,i)){printf("F%d side%d cannot focus (%.1f,%.1f)\n",f,side,roomProps[i].x,roomProps[i].y);continue;}
            hold(i);if(roomProps[i].searched)chosen|=1<<side;
            printf("  side%d prep=%d choice=%d\n",side,roomTheme.prepared,roomTheme.choice);
        }
        int focus=aim(hatches[0].x,hatches[0].y,4,0);
        char why[128]={0};int ready=RoomThemeCanActivate(0,why,sizeof why);
        if(focus){char fn[32];snprintf(fn,sizeof fn,"floor%d.ppm",f);capture(fn);}if(focus&&ready)hold(-1);
        printf("F%d focus=%d chosen=%d ready=%d receipt=%s spent=%d state=%d why=%s\n",f,focus,chosen,ready,RoomThemeNotification(),roomTheme.spent,currentState,why);
        if(!roomTheme.spent){ShutdownWorkers();return 1;}
        if(f==5){
            const EnvSpatialGate *gate=Env256SpatialGateState();
            for(int k=0;k<330;k++)Update(.04f);
            printf("gate B after normal unlock distance=%.3f left=%d cd=%.2f\n",hypotf(posX-gate->bx,posY-gate->by),gate->usesLeft,gate->cooldown);
            if(hypotf(posX-gate->bx,posY-gate->by)>.05f||gate->usesLeft!=1)++fails;
            int found=0;
            for(int k=0;k<16&&!found;k++){
                dirX=cosf(k*3.14159265f/8);dirY=sinf(k*3.14159265f/8);planeX=-dirY*.66f;planeY=dirX*.66f;
                InteractionRefreshTargets();if(hoverKind==0&&hideSpotNear<0){found=1;break;}
            }
            if(found){keys[g_bindings[ACT_INTERACT]]=keyPressed[g_bindings[ACT_INTERACT]]=1;Update(.04f);
                keys[g_bindings[ACT_INTERACT]]=keyPressed[g_bindings[ACT_INTERACT]]=0;for(int k=0;k<40;k++)Update(.04f);}
            printf("gate return focus=%d distance A=%.3f left=%d\n",found,hypotf(posX-gate->ax,posY-gate->ay),gate->usesLeft);
            if(!found||hypotf(posX-gate->ax,posY-gate->ay)>.05f||gate->usesLeft)++fails;
        }
        SaveGame();LoadSettings();ContinueRun();
        printf("F%d disk continue floor=%d spent=%d\n",f,currentLevel,roomTheme.spent);
        if(currentLevel!=f||!roomTheme.spent)++fails;
    }
    ShutdownWorkers();return fails;
}
