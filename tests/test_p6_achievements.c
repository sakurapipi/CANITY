/* Directed production interactions, not natural whole-run play.
 * Each invocation is a fresh process in a synthetic profile. */
#include "rc4_room_walk_helpers.h"
#include "achievement_p6_wire.h"
#include "achievements.h"
#include "airlock.h"
#include "airlock_p6.h"
#include "warden.h"
#include "vertical258.h"
#include "run_rewards.h"
#define CK(e) do{if(!(e)){fprintf(stderr,"FAIL line=%d case=%s F=%d seed=%d phase=%d: %s\n",__LINE__,argv[1],currentLevel,roomSeedUsed,air.phase,#e);return 1;}}while(0)
static void quiet(void){
    WardenReset();
    for(int i=0;i<MON_HUNTER_MAX;i++)monHunters[i].active=0;
    for(int i=0;i<LIGHTBEAST_MAX;i++)lightBeasts[i].active=0;
    LoopClearInputEdges();
}
static int start(void){
    InitAchievements();Config256SetSeedOverride(1,297113);
    LoopQueueStart(START_NORMAL,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    quiet();return runInProgress&&!trainingMode&&air.enabled;
}
static int search(int content){
    for(int i=0;i<containerCount;i++){
        Container*c=containers+i;
        if(!c->active||c->searched||c->locked||c->mimicShell||c->mimicHost||
            (content==1?c->content!=1:c->content==1))continue;
        if(!aim(c->x,c->y,1,i))continue;
        for(int rounds=0;rounds<2&&!c->searched;rounds++){
            keys[g_bindings[ACT_INTERACT]]=0;Update(.01f);
            keys[g_bindings[ACT_INTERACT]]=1;
            for(int z=0;z<500&&!c->searched;z++)Update(.01f);
            keys[g_bindings[ACT_INTERACT]]=0;Update(.01f);
        }
        if(c->searched)return 1;
    }return 0;
}
static int acceptedSeal(int witnessed){
    quiet();
    if(AirP6External()){
        AirDoor d;if(!AirGetDoor(0,&d))return 0;
        breakerOpen=1;for(int i=0;i<100;i++){CircuitTick(.02f);AirSyncGate(.02f);}
        posX=d.x-.14f*d.nx;posY=d.y-.14f*d.ny;dirX=(float)d.nx;dirY=(float)d.ny;hiddenIn=-1;
        if(!AirAtThreshold())return 0;AirEnter();
        if(air.phase!=AIR_ENTRY)return 0;dirX=0;dirY=1;
        if(witnessed){
            WardenSnapshot w={.active=1,.state=4,.x=d.x-.85f*d.nx,.y=d.y-.85f*d.ny,.tx=posX,.ty=posY};
            if(!WardenRestore(&w)||!AirP6WardenWitness())return 0;
        }
        resetInputState=0;keys[g_bindings[ACT_INTERACT]]=0;AirTick(.02f);
        keys[g_bindings[ACT_INTERACT]]=1;AirTick(.02f);keys[g_bindings[ACT_INTERACT]]=0;
        return air.phase==AIR_SEAL;
    }
    int a,b;AirDockOrigin(&a,&b);if(!AirHasAnnex())return 0;
    breakerOpen=1;CircuitTick(1.2f);AirSyncGate(1.2f);
    posX=a+1.65f;posY=b+2.6f;dirX=0;dirY=1;hiddenIn=-1;
    if(!AirOpenMarket())return 0;
    if(witnessed){
        WardenSnapshot w={.active=1,.state=4,.x=a+2.5f,.y=b+2.6f,.tx=posX,.ty=posY};
        if(!WardenRestore(&w)||!WardenWatching()||!VerticalContact(w.x,w.y,posX,posY))return 0;
    }
    resetInputState=0;keys[g_bindings[ACT_INTERACT]]=0;AirFreeInput(.02f);
    keys[g_bindings[ACT_INTERACT]]=1;AirFreeInput(.02f);keys[g_bindings[ACT_INTERACT]]=0;
    return air.phase==AIR_SEAL;
}
static int sealedReady(void){
    if(air.phase==AIR_READY)return 1;
    if(air.phase!=AIR_SEAL)return 0;
    if(AirP6External()){
        for(int i=0;i<500&&air.phase!=AIR_READY;i++)AirTick(.02f);
    }else{
        air.time=.86f;AirTickSeal(.02f);
        if(air.phase!=AIR_PRESSURE)return 0;
        air.time=1.21f;AirTickSeal(.02f);
        air.time=7.21f;AirTickSeal(.02f);
    }
    return air.phase==AIR_READY;
}
static int settle(void){
    if(air.phase==AIR_OUT&&!acceptedSeal(0))return 0;
    if(!sealedReady())return 0;
    air.x=1.65f;air.y=2.5f;dirX=-1;dirY=0;
    keys[g_bindings[ACT_INTERACT]]=0;AirTick(.02f);
    keys[g_bindings[ACT_INTERACT]]=1;
    for(int i=0;i<80&&runInProgress;i++)AirTick(.02f);
    keys[g_bindings[ACT_INTERACT]]=0;
    return gameWon&&!runInProgress&&currentState==STATE_GAMEOVER;
}
int main(int argc,char**argv){
    (void)capture;
    if(argc!=2||!getenv("CANITY_DATA_DIR"))return 2;
    int n=atoi(argv[1]);AchievementP6Wire w={0};
    if(n==7||n==9){
        CK(LoadSettings());ContinueRun();CK(runInProgress);
        AchievementP6Capture(&w);CK(w.schema==1&&w.witnessArmed==(n==7)&&w.cleanCandidate==(n==7));
        CK(settle());CK(g_achievements[19].unlocked==(n==7));CK(g_achievements[26].unlocked==(n==7));
        printf("cold restore %d verified actual settlement\n",n);return 0;
    }
    CK(start());AchievementP6Capture(&w);CK(w.schema==1&&w.cleanCandidate&&!w.witnessArmed);
    if(n==0 || n==6){CK(search(1));CK(fusesHeld>0);}
    if(n==1 || n==8){CK(search(0));AchievementP6Capture(&w);CK(!w.cleanCandidate);}
    if(n==2){fusesHeld=fusesNeeded;CK(search(1));AchievementP6Capture(&w);CK(!w.cleanCandidate);}
    if(n==3||n==4||n==5||n==6){
        CK(acceptedSeal(1));AchievementP6Capture(&w);
        CK(w.witnessArmed&&w.witnessFloor==currentLevel&&w.witnessSeed==roomSeedUsed);
        CK(!g_achievements[19].unlocked&&!g_achievements[26].unlocked);
        if(n==3)AchievementP6CancelSeal();
        if(n==4){
            CK(sealedReady());
            currentLevel++;GenerateLevel();AirAfterSwap();
            AchievementP6Capture(&w);
            CK(!w.witnessArmed&&!AchievementP6UnderWarden()&&!g_achievements[26].unlocked);
            return 0;
        }
        if(n==5){gameWon=0;AchievementP6Finish(0);CK(!AchievementP6EmptyHanded()&&!AchievementP6UnderWarden());return 0;}
    }
    if(n==6||n==8){
        if(n==6){
            /* Advance to a legal seal/pressure checkpoint before cold save. */
            CK(sealedReady());
        }
        SaveGame();CK(g_saveState==1);return 0;
    }
    if(n==10){AchievementP6Restore(NULL);CK(settle());CK(!g_achievements[19].unlocked&&!g_achievements[26].unlocked);return 0;}
    CK(settle());
    CK(g_achievements[19].unlocked==(n==0||n==3||n==4));
    CK(!g_achievements[26].unlocked);
    printf("case=%d receipt: empty=%d witnessed=%d\n",n,g_achievements[19].unlocked,g_achievements[26].unlocked);
    return 0;
}
