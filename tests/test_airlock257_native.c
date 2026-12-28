/* Production Update and actual saves. Only focus, player poses and world
   threats are staged. No UI state assignments during a transition. */
#include "common.h"
#include "airlock.h"
#include "present_api.h"
#include "world_api.h"
#include "player_api.h"
#include "loop_api.h"
#include "loop_private.h"
#include "config_256.h"
#include "run_rewards.h"
#include "state.h"
#include "save.h"
#include "wallet.h"
#include "warden.h"
#include "system_256.h"
#include "shop.h"
#include "entity.h"
#include "render.h"
#include "map_validator.h"
#include "spatial_anchor.h"
#include <stdio.h>
#include <stdlib.h>
static int n;
#define CHECK(expr) do{++n;if(!(expr)){fprintf(stderr,"FAIL %d %s level=%d phase=%d state=%d step=%d/%d save=%d\n",__LINE__,#expr,currentLevel,air.phase,currentState,grid257.done,grid257.count,g_saveState);exit(1);}}while(0)
int __wrap_PlatFocused(void){return 1;}
static void tick(int use,int count){
    keys[g_bindings[ACT_INTERACT]]=use;
    while(count-->0)Update(.02f);
}
static void pose(float x,float y,float dx,float dy){
    air.x=x;air.y=y;dirX=dx;dirY=dy;tick(0,1);
}
static void fresh(int mode){
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
    LoopQueueStart(mode,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    CHECK(air.enabled && currentLevel==1 && !air.phase);
}
static void resume(void){
    SaveGame();CHECK(g_saveState==1);
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;
    CHECK(LoadSettings());ContinueRun();CHECK(air.enabled);
}
static void quiet(void){
    WardenReset();flashTime=0;
    for(int i=0;i<MON_HUNTER_MAX;i++)monHunters[i].active=0;
    for(int i=0;i<LIGHTBEAST_MAX;i++)lightBeasts[i].active=0;
    LoopClearInputEdges();
}
static void services(void){
    WalletAddRun(1000);battery=10;
    pose(1.55f,2.8f,0,1);CHECK(CounterRow()==4);
    keys[VK_RIGHT]=1;tick(0,1);keys[VK_RIGHT]=0;
    int before=WalletRun();tick(1,1);
    CHECK(WalletRun()==before-25 && battery>10 && (airServices&AIR_CHARGED));
    tick(0,1);tick(1,1);CHECK(WalletRun()==before-25);
    pose(3.2f,2.8f,0,1);
    CHECK(CounterMenu() && !shopRefreshUsed);
    keys[VK_F5]=1;tick(0,1);keys[VK_F5]=0;
    CHECK(shopRefreshUsed);
    int stock[4],chosen=-1;
    for(int i=0;i<4;i++){stock[i]=shopOffer[i];if(ShopCanBuyProduct(i))chosen=i;}
    CHECK(chosen>=0);
    pose(2.375f+.75f*chosen,2.8f,0,1);
    before=WalletRun();int price=ShopPriceAt(chosen);tick(1,1);
    CHECK(WalletRun()==before-price && ShopCooldownOf(chosen)>0);
    pose(5.45f,2.8f,0,1);
    before=WalletRun();int bank=WalletBank(),gross=before/5;
    tick(1,30);tick(0,1);CHECK(WalletRun()==before && WalletBank()==bank);
    tick(1,64);tick(0,1);
    CHECK(WalletRun()==before-gross && WalletBank()==bank+gross-(gross*3+19)/20);
    resume();CHECK(air.phase==AIR_READY && airServices==3 && shopRefreshUsed);
    CHECK(WalletRun()==before-gross && WalletBank()==bank+gross-(gross*3+19)/20);
    for(int i=0;i<4;i++)CHECK(shopOffer[i]==stock[i]);
    pose(5.45f,2.8f,0,1);tick(1,61);CHECK(WalletRun()==before-gross);
}
static void grid(int total){
    CHECK(grid257.count==total && grid257.done==0 && !breakerOpen);
    CHECK(total==3 && CircuitIndependent());
    CHECK(!CircuitPull(3) && !CircuitPull(-1));
    const int sequence[]={2,0,1}; /* no prerequisite, no final central pull */
    for(int step=0;step<total;step++){
        int i=sequence[step];
        quiet();Relay257 p=grid257.panel[i];
        float a=p.face*1.57079633f;
        dirX=-cosf(a);dirY=-sinf(a);
        posX=(int)p.x+.5f-(p.recess?dirX:0);
        posY=(int)p.y+.5f-(p.recess?dirY:0);
        fusesHeld=step?0:1;
        CHECK(CircuitPanelReady(i) && !CircuitPanelDone(i));
        tick(0,1);tick(1,12);tick(0,2);
        CHECK(grid257.done==step);
        tick(1,119);tick(0,1);
        CHECK(grid257.done==step+1 && !fusesHeld && !!breakerOpen==(step+1==total));
        CHECK(CircuitPanelDone(i) && !CircuitPull(i));
        if(!step){resume();CHECK(CircuitIndependent() && grid257.done==1 && CircuitPanelDone(2) && !CircuitPanelDone(0));}
    }
}
static void route(int mode,int last){
    fresh(mode);
    for(int level=1;level<=last;level++){
        CHECK(currentState==STATE_PLAYING && currentLevel==level && !air.phase);
        if(CircuitPlan(level))grid(CircuitPlan(level));
        quiet();breakerOpen=1;posX=exitX;posY=exitY;tick(0,1);
        if(level==8 && mode==START_NORMAL){CHECK(currentState==STATE_GAMEOVER && gameWon);return;}
        CHECK(air.phase==AIR_ENTRY && !exitChoiceOpen);
        tick(0,1);tick(1,1);CHECK(air.phase==AIR_ENTRY);
        pose(1.55f,3.05f,-.45f,.893f);tick(1,1);CHECK(air.phase==AIR_SEAL);
        tick(0,110);CHECK(air.phase==AIR_READY && !airServices);
        if(level==1 && mode==START_NORMAL)services();
        if(mode==START_ENDLESS && !(level%5)){
            int ids[3];CHECK(Sys256EndlessOffer(level,ids,NULL)==3);
            int rank=Sys256EndlessBoonRank(ids[1]);
            pose(3.5f,2,0,-1);tick(1,1);
            CHECK(Sys256EndlessBoonRank(ids[1])==rank+1);
        }
        pose(5.1f,2.5f,1,0);tick(1,1);
        CHECK(currentLevel==level+1 && !airServices);
        if(level==1){CHECK(AirDraft());resume();CHECK(AirDraft());}
        for(int k=0;k<6 && AirDraft();k++){
            int t=0;while(t<3 && skillPickOptions[t]<0)t++;
            CHECK(t<3);pose(2.5f+t,2,0,-1);CHECK(AirTarget()==t);tick(1,1);
        }
        CHECK(air.phase==AIR_OPEN);
        tick(0,50);CHECK(air.phase==AIR_LEAVE);
        pose(5.6f,2.5f,1,0);keys[g_bindings[ACT_MOVE_FWD]]=1;
        for(int k=0;k<35 && air.phase;k++)tick(0,1);
        keys[g_bindings[ACT_MOVE_FWD]]=0;
        CHECK(!air.phase && !Blocked(posX,posY));
        AirDoor prev;CHECK(AirGetDoor(1,&prev));
        CHECK((posX-prev.x)*dirX+(posY-prev.y)*dirY>.45f);
        CHECK((int)(prev.x+.06f*prev.nx)>=0 && worldMap[(int)(prev.y+.06f*prev.ny)][(int)(prev.x+.06f*prev.nx)]);
        if(level==1){resume();CHECK(!air.phase && AirGetDoor(1,&prev));}
    }
}

static void wallAndPursuit(void){
    fresh(START_NORMAL);
    quiet();
    AirDoor d;
    CHECK(AirGetDoor(0,&d) && !AirGetDoor(1,NULL));
    CHECK(worldMap[(int)(d.y+.06f*d.ny)][(int)(d.x+.06f*d.nx)]);
    CHECK(!Blocked(exitX,exitY));
    breakerOpen=1;
    /* The centre of the exit tile is not a tripwire anymore. */
    posX=d.x-.56f*d.nx;posY=d.y-.56f*d.ny;
    dirX=(float)d.nx;dirY=(float)d.ny;ApplyFov();
    tick(0,2);CHECK(!air.phase);
    keys[g_bindings[ACT_MOVE_FWD]]=1;
    for(int i=0;i<30 && !air.phase;i++)tick(0,1);
    keys[g_bindings[ACT_MOVE_FWD]]=0;
    CHECK(air.phase==AIR_ENTRY);
    /* Enemy follows from the true map tile; no phantom damage from the
       world position. Stay open while the player moves to the far wall. */
    Monster *m=&monHunters[0];m->active=1;m->x=exitX;m->y=exitY;m->state=1;m->stun=0;m->speed=2;
    pose(4.3f,2.5f,-1,0);tick(0,3);
    float fx,fy;CHECK(AirFollowerAt(0,&fx,&fy) && fx<1.7f);
    float hp=sanity;tick(0,17);CHECK(sanity==hp);
    tick(0,95);CHECK(sanity<hp);
    CHECK(AirFollowerAt(0,&fx,&fy) && fx>3);
    resume();CHECK(air.phase==AIR_ENTRY);
    CHECK(AirFollowerAt(0,&fx,&fy) && fx>3);
    pose(1.55f,3.05f,-.45f,.893f);tick(1,1);CHECK(air.phase==AIR_SEAL);
    tick(0,35);
    m=&monHunters[1];m->active=1;m->stun=0;m->x=exitX;m->y=exitY;
    tick(0,93);CHECK(air.phase==AIR_READY && !AirFollowerAt(1,NULL,NULL));
    CHECK(AirFollowerAt(0,&fx,&fy));
    hp=sanity;tick(0,125);CHECK(sanity<hp);
    resume();CHECK(air.phase==AIR_READY && AirFollowerAt(0,NULL,NULL));
}


/* Cheap topology pass on the playable side of both wall faces; the route
   validator also checks the run's required production objectives. */
static void portalSeeds(void){
    fresh(START_NORMAL);
    for(unsigned seed=901;seed<917;seed++)for(int floor=1;floor<=8;floor++){
        Config256SetSeedOverride(1,seed);
        currentLevel=floor;GenerateLevel();
        AirDoor d;MapCheck chk;
        CHECK(AirGetDoor(0,&d) && !Blocked(exitX,exitY));
        CHECK(!Blocked(d.x-.26f*d.nx,d.y-.26f*d.ny));
        CHECK(worldMap[(int)(d.y+.06f*d.ny)][(int)(d.x+.06f*d.nx)]);
        CHECK(MapValidateRequiredRoute256(&chk));
        if(floor>1){CHECK(AirGetDoor(1,&d) && !Blocked(d.x-.51f*d.nx,d.y-.51f*d.ny));}
    }
    /* 2.5.7 stored its freestanding gate at tile centre, with no new
       follower chunk. Continue preserves sector state and resolves one wall. */
    exitX=(int)exitX+.5f;exitY=(int)exitY+.5f;
    int floor=currentLevel;resume();AirDoor d;CHECK(currentLevel==floor && AirGetDoor(0,&d) && !Blocked(exitX,exitY));
}
int main(void){
    LoadSettings();CanitySetRuleVersion(CANITY_RULES_256_RC1);
    Config256SetSeedOverride(1,257071u);
    wallAndPursuit();
    route(START_NORMAL,8);route(START_ENDLESS,6);
    portalSeeds();
    printf("Airlock 257 PASS checks=%d\n",n);return 0;
}
