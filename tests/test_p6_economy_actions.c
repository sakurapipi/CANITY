/* §10.2 directed economic actions. Exact preregistered request seeds.
   Uses genuine PlayerApplyMovement + bound search input and production
   transaction functions; removes enemy pressure to isolate the economy.
   Never represents directed fixtures as a whole natural playthrough. */
#define main previous_shelf
#include <test_p1_shelf.c>
#undef main
#include "wallet.h"
#include "lockbox.h"
#include "bench.h"
#include "run_economy.h"
#include "environment_p1_state.h"
#include "environment_facility_p1.h"
#include "environment_effects_p1.h"
#include "spider.h"
#include "warden.h"
#include "mimic.h"
#include "relics.h"
#include "skills.h"
#include "threat.h"
#include "upgrade_run.h"
#include "item_effects.h"
#ifdef ECON_P6
#include "airlock_p6.h"
#endif
static int box(int ix){
    Container *c=&containers[ix];float x=c->x,y=c->y;int key=g_bindings[ACT_INTERACT];
    for(int k=0;k<8;k++){
        int a=(int)x+dir[k][0],b=(int)y+dir[k][1],j=b*MAP_WIDTH+a;
        if(a<1||a>=MAP_WIDTH-1||b<1||b>=MAP_HEIGHT-1||Dist2(a+.5f,b+.5f,x,y)>1.45f*1.45f)continue;
        flood();if(pre[j]<0||!walkTo(j))continue;
        float d=hypotf(x-posX,y-posY);if(d<.001f)continue;
        dirX=(x-posX)/d;dirY=(y-posY)/d;ApplyFov();InteractionRefreshTargets();
        if(hoverKind!=1||hoverIndex!=ix)continue;
        keys[key]=keyPressed[key]=0;Update(.02f);keys[key]=keyPressed[key]=1;Update(.02f);keyPressed[key]=0;
        for(int n=0;n<310&&currentState==STATE_PLAYING&&!c->searched;n++)Update(.02f);
        keys[key]=0;Update(.02f);if(c->searched)return 1;
    }return 0;
}
static int stance(int ix){
    const EnvWorldObject *o=Env256WorldObjectAt(ix);float x=o->x,y=o->y;
    for(int k=0;k<8;k++){
        int a=(int)x+dir[k][0],b=(int)y+dir[k][1],j=b*MAP_WIDTH+a;
        if(a<1||a>=MAP_WIDTH-1||b<1||b>=MAP_HEIGHT-1||Dist2(a+.5f,b+.5f,x,y)>1.65f*1.65f)continue;
        flood();if(pre[j]<0||!walkTo(j))continue;
        float d=hypotf(x-posX,y-posY);if(d<.001f)continue;dirX=(x-posX)/d;dirY=(y-posY)/d;ApplyFov();
        if(Env256FindNearestObject(posX,posY,1.8f)==ix)return 1;
    }return 0;
}
static void quiet(void){
    memset(monHunters,0,sizeof monHunters);memset(lightBeasts,0,sizeof lightBeasts);
    WardenReset();ScavengerReset();SpiderReset();CollectorReset();MimicReset();ControlReset();
    memset(leeches,0,sizeof leeches);parasite.active=0;hiddenIn=-1;playerInSafe=0;lockActive=0;
    stamina=StaminaMax();sanity=SanityMax();battery=BatteryMax();flashlightOn=1;
    currentState=STATE_PLAYING;keys[g_bindings[ACT_INTERACT]]=keyPressed[g_bindings[ACT_INTERACT]]=0;
}
static unsigned hashMap(void){unsigned h=2166136261u;for(unsigned i=0;i<sizeof worldMap;i++)h=(h^((unsigned char*)worldMap)[i])*16777619u;return h;}
static int nextFixture(int i){const EnvWorldObject *o=Env256WorldObjectAt(i);return o&&o->active&&(o->p1.flags&P5_STOCK)&&o->p1.auxTime>0&&(o->kind==ENV_OBJ_BROKEN_GLASS||o->kind==ENV_OBJ_EMERGENCY_LOCKER||o->kind==ENV_OBJ_ACCESS_DOOR);}
static void fixture(int s,int f,int actual){
    for(int i=0;i<Env256WorldObjectCount();i++){
        if(!nextFixture(i)||!stance(i))continue;
        const EnvWorldObject *o=Env256WorldObjectAt(i);char msg[160];int cap=RunItemCap(1),b0=bottles;float oldB=battery;
        int gold0=WalletRun();float stock0=o->p1.auxTime;
        bottles=cap;battery=BatteryMax();
        int opened=Env256InteractObject(i,posX,posY,msg,sizeof msg);
        if(o->kind!=ENV_OBJ_BROKEN_GLASS)Env256InteractObject(i,posX,posY,msg,sizeof msg);
        int gfull=WalletRun()-gold0;float stockFull=o->p1.auxTime;
        bottles=cap-1;battery=BatteryMax()-3;
        int took=Env256InteractObject(i,posX,posY,msg,sizeof msg);
        float stockEnd=o->p1.auxTime;int gain=bottles-(cap-1);float gainB=battery-(BatteryMax()-3);
        if(stockEnd>0&&o->p1.flags&P5_BATTERY){battery=BatteryMax()-20;Env256InteractObject(i,posX,posY,msg,sizeof msg);}
        float finalStock=o->p1.auxTime,finalB=battery;int finalItems=bottles,finalGold=WalletRun();
        int again=Env256InteractObject(i,posX,posY,msg,sizeof msg);
        int duplicate=(WalletRun()!=finalGold||bottles!=finalItems||battery!=finalB||o->p1.auxTime!=finalStock);
        printf("FIX,%d,%d,%d,%u,%d,%.3f,%.3f,%.3f,%d,%d,%.3f,%d,%d,%.3f,%.3f,%d,%d\n",s,f,actual,o->p1.stableId,o->kind,o->x,o->y,stock0,opened,gfull,stockFull,took,gain,gainB,finalStock,again,duplicate);
        bottles=b0;battery=oldB;return;
    }
    printf("NOFIX,%d,%d,%d\n",s,f,actual);
}
static int rest(int *seal,int *dup,float *gain,int *cost){
    *seal=*dup=*cost=0;*gain=0;
#ifdef ECON_P6
    if(!AirP6External())return -1;
    AirDoor d;if(!AirGetDoor(0,&d))return -2;
    /* Directed seal/pressure receipt: prerequisites arranged, real threshold,
       lever, pressure state machine, reward, rest and persistence executed. */
    breakerOpen=1;grid257.done=grid257.count;for(int j=0;j<100;j++){CircuitTick(.02f);AirSyncGate(.02f);}
    posX=d.x-.14f*d.nx;posY=d.y-.14f*d.ny;dirX=d.nx;dirY=d.ny;ApplyFov();
    if(!AirAtThreshold())return -3;
    int before=WalletRun();AirEnter();if(air.phase!=AIR_ENTRY)return -4;
    dirX=0;dirY=1;ApplyFov();keys[g_bindings[ACT_INTERACT]]=0;AirTick(.02f);
    keys[g_bindings[ACT_INTERACT]]=1;AirTick(.02f);keys[g_bindings[ACT_INTERACT]]=0;
    for(int j=0;j<500&&air.phase!=AIR_READY;j++)AirTick(.02f);
    if(air.phase!=AIR_READY)return -5;
    *seal=WalletRun()-before;sanity=SanityMax()-20;
    int g=WalletRun();float a=sanity;int ok=AirP6Rest();
    *gain=sanity-a;*cost=g-WalletRun();float old=sanity;int oldg=WalletRun();
    *dup=AirP6Rest()||sanity!=old||WalletRun()!=oldg;
    return ok;
#else
    return -6; /* historical prior has no free-rest service */
#endif
}
int main(int argc,char **argv){
    if(argc!=2||!getenv("CANITY_DATA_DIR")||g_hwnd)return 2;
    int s=atoi(argv[1]);if(s<0||s>=25)return 2;int initial=291000+59*s;
    CanitySetRuleVersion(CANITY_RULES_256_RC1);Config256SetSeedOverride(1,initial);
    rng_world_seed((unsigned)initial);RunRngSeed((unsigned)initial);LoopQueueStart(START_NORMAL,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    if(currentState!=STATE_PLAYING)return 3;
    int startActual=roomSeedUsed;WalletRunSnapshot baseline=WalletCaptureRun();float threat=ThreatRaw();
    for(int f=1;f<=8;f++){
        int requested=initial+11*f;WalletRestoreRun(baseline);ThreatSet(threat);BenchResetRun();RelicResetRun();RunSkillsReset();RunUpgReset();
        currentState=STATE_PLAYING;currentLevel=f;air.phase=AIR_OUT;Config256SetSeedOverride(1,requested);GenerateLevel();quiet();
        int actual=roomSeedUsed,g0=WalletRun(),total=containerCount,eligible=0,tries=0,opened=0,dupes=0;
        for(int i=0;i<containerCount;i++)eligible+=containers[i].active&&!containers[i].locked&&!containers[i].searched&&containers[i].content!=1&&!RoomThemeVaultChest(i)&&!containers[i].mimicHost;
        unsigned map=hashMap();
        for(int i=0;i<containerCount&&tries<3&&currentState==STATE_PLAYING;i++){
            Container *c=&containers[i];if(!c->active||c->locked||c->searched||c->content==1||RoomThemeVaultChest(i)||c->mimicHost)continue;
            tries++;int code=c->content,before=WalletRun();float x=c->x,y=c->y;int ok=box(i),credit=WalletRun()-before;opened+=ok;
            InteractionRefreshTargets();int again=hoverKind==1&&hoverIndex==i&&c->searched;
            if(again){int g=WalletRun(),key=g_bindings[ACT_INTERACT];keys[key]=keyPressed[key]=1;for(int j=0;j<80;j++)Update(.02f);keys[key]=keyPressed[key]=0;dupes+=WalletRun()!=g;}
            printf("BOX,%d,%d,%d,%d,%.4f,%.4f,%d,%d,%d,%d\n",s,f,actual,i,x,y,code,ok,credit,again);
        }
        int ordinary=WalletRun()-g0;
        fixture(s,f,actual);int afterFix=WalletRun();
        int seal,restDup,restCost;float restGain;int before=WalletRun(),restOK=rest(&seal,&restDup,&restGain,&restCost);
        int floorGold;
        if(restOK>=0 && seal>0)floorGold=seal;else {RunEconomyFloorGold();floorGold=WalletRun()-before;}
        int duplicateBefore=WalletRun();RunEconomyFloorGold();int duplicateFloor=WalletRun()-duplicateBefore;
        int beforeBuy=WalletRun(),buy=0,buyAgain=0,cost=0,duplicateCost=0;
        if(WalletRun()>=BenchNodeCost(BENCH_ENDURANCE)){
            buy=BenchTryBuy(BENCH_ENDURANCE);cost=beforeBuy-WalletRun();
            int after=WalletRun();buyAgain=BenchTryBuy(BENCH_ENDURANCE);duplicateCost=after-WalletRun();
        }
        printf("FLOOR,%d,%d,%d,%d,%d,%d,%u,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.3f,%d,%d,%d,%d,%d,%d,%d\n",s,f,initial,startActual,requested,actual,map,total,eligible,tries,opened,ordinary,dupes,afterFix-g0-ordinary,floorGold,duplicateFloor,restOK,restGain,restCost,restDup,buy,cost,buyAgain,duplicateCost,steps);
        fflush(stdout);
    }return 0;
}
