/* Production Update and actual saves. Only focus, player poses and world
   threats are staged. No UI state assignments during a transition. */
#include "common.h"
#include "airlock.h"
#include "vertical258.h"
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
#include "environment_256.h"
#include "barrier_geometry.h"
#include "map_rooms.h"
#include "hatch.h"
#include "room_theme.h"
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
    /* Legacy threshold, pursuit and disk resume. The walk-in dock
       uses its own current-generation regression. */
    VerticalNewRun(0);GenerateLevel();CHECK(!AirNative());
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
    for(int row=0;row<4;row++){
        float displayX=4.625f-.75f*row;
        pose(displayX,2.8f,0,1);
        CHECK(CounterSlotX(row)==displayX && CounterRow()==row);
    }
    pose(CounterSlotX(chosen),2.8f,0,1);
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
static void drivePanel(int i,int step){
        int stages=CircuitStep7(i)>=0?4:1;
        for(int k=0;k<stages;k++){
            if(stages==4)CHECK(CircuitStep7(i)==k);
            if(k==2){
                CHECK(CircuitCool7(i)>14.9f);
                tick(1,10);CHECK(CircuitPressure(i)==0 && grid257.done==step);
                tick(0,745);CHECK(CircuitCool7(i)<=0);
            }
            /* The mandatory 15 s overload can let a roaming threat interrupt
               the next grip. Simulate release and re-grip; never skip a stage
               or grant the latch while input is interrupted. */
            int releases=0;
            for(int t=0;t<260&&CircuitPressure(i)<.5f*(CircuitLow(i)+CircuitHigh(i));t++){
                tick(1,1);
                if(CircuitNeedsRelease()){
                    CHECK(++releases<=3 && grid257.done==step && !breakerOpen);
                    if(stages==4)CHECK(CircuitStep7(i)==k);
                    tick(0,2);CHECK(!CircuitNeedsRelease());
                }
            }
            if(CircuitPressure(i)<CircuitLow(i))fprintf(stderr,"relay %d stage %d hover %d/%d holding=%d heat=%.2f pos=%.2f %.2f dir=%.2f %.2f target=%.2f %.2f\n",i,k,hoverKind,hoverIndex,holdingNow,CircuitWarmup(),posX,posY,dirX,dirY,breaker.x,breaker.y);
            CHECK(CircuitPressure(i)>=CircuitLow(i)&&CircuitPressure(i)<=CircuitHigh(i));
            tick(0,1);
            if(k+1<stages)CHECK(grid257.done==step && (i==CIRCUIT_MASTER?!breakerOpen:!CircuitPanelDone(i)));
        }
}
static void grid(int total){
    CHECK(grid257.count==total && grid257.done==0 && !breakerOpen);
    CHECK(total==3 && CircuitIndependent());
    CHECK(!CircuitPull(3) && !CircuitPull(-1));
    const int sequence[]={2,0,1}; /* any order, then the master */
    for(int step=0;step<total;step++){
        int i=sequence[step];
        quiet();Relay257 p=grid257.panel[i];
        float a=p.face*1.57079633f;
        dirX=-cosf(a);dirY=-sinf(a);
        posX=(int)p.x+.5f-(p.recess?dirX:0);
        posY=(int)p.y+.5f-(p.recess?dirY:0);
        fusesHeld=1;
        CHECK(CircuitPanelReady(i) && !CircuitPanelDone(i));
        tick(0,1);tick(1,12);tick(0,2);
        CHECK(grid257.done==step);
        drivePanel(i,step);
        CHECK(grid257.done==step+1 && fusesHeld==1 && !breakerOpen);
        CHECK(CircuitPanelDone(i) && !CircuitPull(i));
        if(!step){resume();CHECK(CircuitIndependent() && grid257.done==1 && CircuitPanelDone(2) && !CircuitPanelDone(0));}
    }
    CHECK(CircuitMasterReady());
    quiet();
    const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_BREAKER,0);
    float angle=a?a->yawDeg*.01745329252f:0;
    dirX=-cosf(angle);dirY=-sinf(angle);
    posX=(int)breaker.x+.5f-(a&&a->recess?dirX:0);
    posY=(int)breaker.y+.5f-(a&&a->recess?dirY:0);
    tick(0,1);keys[g_bindings[ACT_SPRINT]]=1;
    drivePanel(CIRCUIT_MASTER,grid257.done);
    keys[g_bindings[ACT_SPRINT]]=0;
    CHECK(breakerOpen && CircuitBuffered() && !fusesHeld);
    tick(0,60);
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
            int ids[3];CHECK(!Sys256EndlessOffer(level,ids,NULL));
        }
        pose(5.1f,2.5f,1,0);tick(1,1);
        CHECK(currentLevel==level+1 && !airServices);
        CHECK(!AirDraft());
        if(level==1){resume();CHECK(!AirDraft());}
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
    CHECK(AirFollowerAt(0,&fx,&fy) && fx>3 && hypotf(fx-4.3f,fy-2.5f)>=.54f);
    resume();CHECK(air.phase==AIR_ENTRY);
    CHECK(AirFollowerAt(0,&fx,&fy) && fx>3);
    pose(1.55f,3.05f,-.45f,.893f);tick(1,1);CHECK(air.phase==AIR_SEAL);
    tick(0,35);
    m=&monHunters[1];m->active=1;m->stun=0;m->x=exitX;m->y=exitY;
    tick(0,93);CHECK(air.phase==AIR_READY && !AirFollowerAt(1,NULL,NULL));
    CHECK(AirFollowerAt(0,&fx,&fy));
    CHECK(AirFollowerStunned(0));
    hp=sanity;tick(0,50);CHECK(sanity==hp);
    AirFollowWire saved;
    CHECK(AirFollowSave(&saved) && saved.stun[0]>4 && saved.stun[0]<5);
    resume();CHECK(air.phase==AIR_READY && AirFollowerAt(0,NULL,NULL));
    AirFollowWire loaded;
    CHECK(AirFollowSave(&loaded) && fabsf(loaded.stun[0]-saved.stun[0])<.001f);
    tick(0,90);CHECK(AirFollowerStunned(0));tick(0,150);CHECK(!AirFollowerStunned(0));
    tick(0,130);CHECK(sanity<hp);
    pose(5.1f,2.5f,1,0);tick(1,1);
    CHECK(air.phase==AIR_OPEN && !AirFollowerAt(0,NULL,NULL));
    saved.floor=currentLevel;saved.seed=roomSeedUsed;
    AirFollowLoad(&saved);
    CHECK(!AirFollowerAt(0,NULL,NULL) && !AirFollowSave(&loaded));
    hp=sanity;tick(0,170);CHECK(sanity==hp);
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

/* A hunter already in the free sliver of a closed shutter cell must not be
   treated as standing at its physically blocked centre. Exercise both sides;
   the second must detour around the panel while it remains closed. */
static void shutterFollowers(void){
    fresh(START_NORMAL);currentLevel=2;quiet();
    g_c256.mapGenVersion=CANITY_MAPGEN_256_ALCOVE;roomTheme.active=0;
    SpatialAnchorReset();RoomPropReset();containerCount=hideSpotCount=0;
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)
        worldMap[y][x]=x==0||y==0||x==MAP_WIDTH-1||y==MAP_HEIGHT-1;
    worldMap[16][13]=1;exitX=14.5f;exitY=16.5f;
    posX=7.5f;posY=10.5f;
    Env256ResetRun();Env256BuildFloor(2,HATCH_STORAGE);
    unsigned save[ENV256_SAVE_WORDS];Env256Capture(save);
    int shutter=-1;
    for(int i=0;i<Env256WorldObjectCount();i++){
        const EnvWorldObject *o=Env256WorldObjectAt(i);
        unsigned *q=save+16+6*o->kind;int x=350+i*300,y=350;
        if(o->kind==ENV_OBJ_ROLL_SHUTTER){shutter=i;x=y=1650;}
        q[0]=(unsigned)x|((unsigned)y<<16);q[1]=q[2]=q[3]=0;q[5]=3;
    }
    Env256Restore(save);
    CHECK(shutter>=0 && shutter<Env256WorldObjectCount());
    const EnvWorldObject *o=Env256WorldObjectAt(shutter);
    CHECK(o!=NULL);
    EnvBarrierGeometry g;CHECK(Env256BarrierGeometry(o,&g)&&g.axisY==1);
    posX=15.5f;posY=16.5f;dirX=1;dirY=0;
    CHECK(Env256InteractObject(shutter,posX,posY,NULL,0));
    CHECK(o->state && Blocked(g.x,g.y));
    AirPlanDoors();CHECK(AirGetDoor(0,NULL));posX=exitX;posY=exitY;
    for(int side=-1;side<=1;side+=2){
        AirEnter();quiet();Monster*m=&monHunters[0];
        *m=(Monster){.active=1,.state=1,.speed=2,.x=g.x+side*.40f,.y=g.y};
        CHECK(!Blocked(m->x,m->y) && (int)m->x==(int)g.x);
        int collision=0;float lateral=0;
        for(int i=0;i<300 && !AirFollowerAt(0,NULL,NULL);i++){
            float ox=m->x,oy=m->y;AirTickAdmitted(.02f);
            collision|=Blocked(m->x,m->y)||Env256MovementSegmentBlocked(ox,oy,m->x,m->y);
            lateral=fmaxf(lateral,fabsf(m->y-g.y));
        }
        CHECK(!collision && o->state && AirFollowerAt(0,NULL,NULL));
        if(side>0)CHECK(lateral>.70f);
    }
}
static void transferFaces(void){
    fresh(START_NORMAL);
    quiet();
    SpatialAnchorReset();RoomPropReset();Env256ResetRun();
    containerCount=hideSpotCount=0;
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)
        worldMap[y][x]=!x||!y||x==MAP_WIDTH-1||y==MAP_HEIGHT-1;
    for(int side=0;side<4;side++){
        int nx=(side==0)-(side==2),ny=(side==1)-(side==3);
        worldMap[14+ny][14+nx]=1;
        exitX=exitY=14.5f;AirPlanDoors();
        AirDoor d;CHECK(AirGetDoor(0,&d)&&d.nx==nx&&d.ny==ny);
        posX=exitX-.25f*ny;posY=exitY+.25f*nx;
        dirX=.8f*nx-.6f*ny;dirY=.8f*ny+.6f*nx;
        CHECK(AirAtThreshold());
        AirEnter();
        CHECK(fabsf(air.y-2.75f)<.001f && fabsf(dirX-.8f)<.001f && fabsf(dirY-.6f)<.001f);
        quiet();
        air.x=5.f;
        monHunters[0]=(Monster){.active=1,.state=1,.speed=2,.x=posX,.y=posY};
        AirTickAdmitted(.01f);
        float x,y;
        CHECK(AirFollowerAt(0,&x,&y) && x>1 && fabsf(y-2.75f)<.01f);
        air.phase=AIR_SEAL;air.time=.4f;
        lightBeasts[0]=monHunters[0];AirTickAdmitted(.01f);
        CHECK(!AirFollowerAt(3,NULL,NULL));
        air.phase=AIR_ENTRY;air.time=0;
        AirTickAdmitted(.01f);CHECK(AirFollowerAt(3,NULL,NULL));
        worldMap[14+ny][14+nx]=0;
    }
}
int main(void){
    LoadSettings();CanitySetRuleVersion(CANITY_RULES_256_RC1);
    Config256SetSeedOverride(1,257071u);
    wallAndPursuit();
    route(START_NORMAL,8);route(START_ENDLESS,11);
    portalSeeds();
    shutterFollowers();
    transferFaces();
    printf("Airlock 257 PASS checks=%d\n",n);return 0;
}
