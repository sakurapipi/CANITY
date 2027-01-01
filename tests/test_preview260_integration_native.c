/* Preview 1-4. Production generation and disk resume, staged positions,
   gate time and interaction edges. Isolated profiles only. */
#include "environment_facility_p1.h"

#include "common.h"
#include "airlock.h"
#include "present_api.h"
#include "world_api.h"
#include "player_api.h"
#include "loop_api.h"
#include "loop_private.h"
#include "config_256.h"
#include "state.h"
#include "save.h"
#include "system_256.h"
#include "entity.h"
#include "environment_256.h"
#include "map_validator.h"
#include "room_theme.h"
#include "event_runtime.h"
#include "field_p4.h"
#include "vertical258.h"
#include "environment_p1_wire.h"
#include <stdio.h>
static int checks,failures,seed;
#define EXPECT(x) do{++checks;if(!(x)){++failures;printf("FAIL seed=%d F%d line %d %s\n",seed,currentLevel,__LINE__,#x);}}while(0)
int __wrap_PlatFocused(void){return 1;}
void __wrap_PlatShowCursor(int v){(void)v;}
void __wrap_PlatSetCapture(int v){(void)v;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
static void latch(int i,int buffer){
    EXPECT(CircuitPanelReady(i));EXPECT(!CircuitPull(i));
    CircuitDrive(i,0,0,.02f);
    int stages=CircuitStep7(i)>=0?4:1;
    for(int k=0;k<stages;k++){
        if(stages==4)EXPECT(CircuitStep7(i)==k);
        if(k==2){
            EXPECT(CircuitCool7(i)>14.9f);
            EXPECT(!CircuitDrive(i,1,buffer,.02f));EXPECT(CircuitPressure(i)==0);
            CircuitDrive(i,0,buffer,.02f);
            for(int z=0;z<752;z++)CircuitTick(.02f);
            EXPECT(CircuitCool7(i)<=0);
        }
        for(int j=0;j<220&&CircuitPressure(i)<.5f*(CircuitLow(i)+CircuitHigh(i));j++)CircuitDrive(i,1,buffer,.02f);
        if(k+1<stages){EXPECT(!CircuitDrive(i,0,0,.02f));EXPECT(!CircuitPull(i));}
    }
    EXPECT(CircuitDrive(i,0,0,.02f));EXPECT(CircuitPull(i));EXPECT(!CircuitPull(i));
}
static void relays(void){
    int i=seed%3;
    EXPECT(CircuitIsolated());if(!CircuitIsolated())return;
    EXPECT(!CircuitPanelReady(CIRCUIT_MASTER));
    CircuitDrive(i,1,0,.08f);EXPECT(!CircuitDrive(i,0,0,.02f));EXPECT(!CircuitPull(i));
    CircuitTick(2.f);
    for(int t=0;t<105;t++)CircuitDrive(i,1,0,.02f);
    EXPECT(CircuitSurge()>0&&CircuitNeedsRelease());EXPECT(!CircuitPull(i));CircuitDrive(i,0,0,.02f);
    latch(i,0);EXPECT(CircuitPanelDone(i));
    Circuit257 save=CircuitCapture();EXPECT(CircuitRestore(save));EXPECT(CircuitPanelDone(i));
    latch((i+1)%3,0);latch((i+2)%3,0);EXPECT(CircuitMasterReady());
    fusesHeld=2;latch(CIRCUIT_MASTER,seed%2);EXPECT(fusesHeld==2-seed%2);
}
static void station(void){
    int a,b;AirDockOrigin(&a,&b);
    EXPECT(AirHasAnnex());EXPECT(worldMap[b+2][a]!=0);
    breakerOpen=1;CircuitTick(1.2f);AirSyncGate(1.2f);
    EXPECT(!worldMap[b+2][a]);EXPECT(!AirAnnexBlocked(a+.5f,b+2.5f));
    posX=a+1.65f;posY=b+2.6f;dirX=0;dirY=1;hiddenIn=-1;
    EXPECT(AirOpenMarket());
    int booth=0;for(int j=0;j<hideSpotCount;j++)if(AirBooth(j)&&hideSpots[j].active)booth++;
    EXPECT(booth==1);
    monHunters[0].active=1;monHunters[0].x=a+3.5f;monHunters[0].y=b+2.5f;monHunters[0].stun=0;
    monHunters[1].active=1;monHunters[1].x=a-1.5f;monHunters[1].y=b+2.5f;monHunters[1].stun=0;
    EXPECT(AirThreatCount()>=1);
    resetInputState=0;keys[g_bindings[ACT_INTERACT]]=0;AirFreeInput(.02f);
    keys[g_bindings[ACT_INTERACT]]=1;AirFreeInput(.02f);keys[g_bindings[ACT_INTERACT]]=0;
    EXPECT(air.phase==AIR_SEAL);if(air.phase!=AIR_SEAL)return;
    air.time=.31f;AirTickSeal(.02f);EXPECT(worldMap[b+2][a]!=0);
    air.time=.86f;AirTickSeal(.02f);EXPECT(air.phase==AIR_PRESSURE);
    air.time=1.21f;AirTickSeal(.02f);
    EXPECT(monHunters[0].stun>=5.99f&&monHunters[1].stun==0.f);
    air.time=7.19f;AirTickSeal(.02f);EXPECT(monHunters[0].active&&air.phase==AIR_PRESSURE);
    air.time=7.21f;AirTickSeal(.02f);EXPECT(!monHunters[0].active&&monHunters[1].active&&air.phase==AIR_READY);
    if(g_saveState!=1)printf("save error %d\n",g_saveError);
    EXPECT(g_saveState==1);
    if(g_saveState==1){
        runInProgress=0;currentState=STATE_MAIN_MENU;
        int loaded=LoadSettings();EXPECT(loaded);if(loaded)ContinueRun();
        EXPECT(runInProgress);EXPECT(air.phase==AIR_READY);EXPECT(AirNative());
    }
}
static int finishFixture(void){
    unsigned char buf[FIELD_P4_BYTES];char text[240];EXPECT(FieldP4Save(buf));
    EXPECT(FieldP4Caption(text,sizeof text,1));EXPECT(P1Get(buf+36)>0);
    int i;for(i=0;i<Env256WorldObjectCount();i++)if(FieldP4Target(i))break;
    if(i==Env256WorldObjectCount())return 0;
    const EnvWorldObject *o=Env256WorldObjectAt(i);int k=o->kind;
    if(k==ENV_OBJ_MINE_CART||k==ENV_OBJ_MOVABLE_SHELF)return 0;
    float x=posX,y=posY;int ok=0;
    for(int a=0;a<24&&!ok;a++){
        posX=o->x+cosf(a*.2618f)*1.3f;posY=o->y+sinf(a*.2618f)*1.3f;
        if(Blocked(posX,posY))continue;
        dirX=(o->x-posX)/1.3f;dirY=(o->y-posY)/1.3f;
        ok=Env256InteractObject(i,posX,posY,text,sizeof text);
    }
    if(ok&&k==ENV_OBJ_DISTRIBUTION_BOX){
        EXPECT(!FieldP4Resolved());Env256Tick(.15f);EnvP1FacilityChoice(i,1);
        ok=Env256InteractObject(i,posX,posY,text,sizeof text);
    }
    posX=x;posY=y;
    if(!ok){printf("NO ACTION kind=%d seed=%d level=%d\n",k,seed,currentLevel);return 0;}
    /* A wound clock only earns the inspection on its actual pulse. */
    if(k==ENV_OBJ_MECH_CLOCK)EXPECT(FieldP4Target(i));
    /* Current P6 runtime deliberately arms chains for 3.5s on both
       current and retained layouts; keep the original actual-order check. */
    if(k==ENV_OBJ_IRON_CHAIN){EXPECT(fabsf(o->timer-3.5f)<.12f);EXPECT(FieldP4Target(i));}
    for(int z=0;z<(k==ENV_OBJ_MECH_CLOCK||k==ENV_OBJ_IRON_CHAIN?210:165);z++)Env256Tick(.02f);
    EXPECT(!FieldP4Target(i));EXPECT(FieldP4Save(buf));
    FieldP4Load(buf,sizeof buf);EXPECT(FieldP4Caption(text,sizeof text,1));
    printf("ACTIVE kind=%d F%d seed=%d\n",k,currentLevel,seed);
    return 1;
}
int main(void){
    if(!getenv("CANITY_DATA_DIR")||!getenv("CANITY_DATA_DIR")[0])return 2;
    LoadSettings();CanitySetRuleVersion(CANITY_RULES_256_RC1);
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
    Config256SetSeedOverride(1,183);LoopQueueStart(START_NORMAL,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    int maps=0,orders=0;
    for(seed=1;seed<=6;seed++)for(int f=1;f<=8;f++){
        currentState=STATE_PLAYING;currentLevel=f;air.phase=AIR_OUT;air.time=0;air.span=36;
        /* This fixture asserts the historical embedded chamber and P4 order
           geometry. Pin its active layout marker; P6 exterior geometry is
           independently exercised by test_p6_station and departure matrix. */
        VerticalRestore((StorySave258){3,1,0,0});
        breakerOpen=0;hiddenIn=-1;Config256SetSeedOverride(1,seed*711+f);GenerateLevel();
        maps++;EXPECT(EnvP1FloorActive());EXPECT(Env256WorldObjectCount()>0);
        MapCheck mc;MapValidateRequiredRoute256(&mc);EXPECT(mc.spawnOpen);EXPECT(mc.breakerReachable);EXPECT(mc.exitReachable);
        int done=0;
        battery=20;sanity=40;
        if(seed%2 || (f!=2&&f!=6))done=finishFixture();
        if(f==2||f==6)relays();
        if(!(seed%2)&&(f==2||f==6))done=finishFixture();
        if(done){orders++;EXPECT(FieldP4Resolved());}
        battery=25;sanity=50;
        if(f<8)station();else EXPECT(!AirHasAnnex());
        if(f<8&&done){
            EXPECT(battery==35&&sanity>50);float b=battery,s=sanity;
            FieldP4Seal();EXPECT(battery==b&&sanity==s);
            unsigned char wire[FIELD_P4_BYTES];EXPECT(FieldP4Save(wire));FieldP4Load(wire,sizeof wire);FieldP4Seal();EXPECT(battery==b&&sanity==s);
            char caption[200];EXPECT(FieldP4Receipt(caption,sizeof caption));
        }
        if(f<8&&!done)EXPECT(battery==25&&sanity==50);
        FieldP4Finish(1);FieldP4Finish(1);
    }
    EXPECT(maps==48);EXPECT(orders>0);
    printf("Preview integration maps=%d orders=%d checks=%d failures=%d\n",maps,orders,checks,failures);
    return failures!=0;
}
