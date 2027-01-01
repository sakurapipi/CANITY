/* Actual production generation: same-seed accepted local damp+flight,
   rejected canonical maze phase anchor/cast, rejected local phase/damp/
   flight. A fault injects only MapValidate rejection, never generation. */
#include "rc4_room_walk_helpers.h"
#include "airlock.h"
#include "airlock_effects_p6.h"
#include "station_combat_p6.h"
#include "phase.h"
#include "tactical_256.h"
#include "collapse.h"
#include "map_validator.h"
#include "warden.h"
#include "spider.h"
#include "entity.h"
#include "neutral.h"
#include "wallet.h"
#include "field_p4.h"
static int fault,errors,checks;
#define R(c) do{checks++;if(!(c)){errors++;fprintf(stderr,"L%d %s phase%d seed%d accepted%d\n",__LINE__,#c,air.phase,roomSeedUsed,collapsedLevel);}}while(0)
void __real_MapValidate(MapCheck *m);
void __wrap_MapValidate(MapCheck *m){__real_MapValidate(m);if(fault)m->ok=0;}
static void calm(void){memset(monHunters,0,sizeof monHunters);memset(lightBeasts,0,sizeof lightBeasts);WardenReset();SpiderReset();ScavengerReset();CollectorReset();NeutralReset();}
int main(int argc,char **argv){
    (void)capture;(void)aim;
    if(argc!=2||!getenv("CANITY_DATA_DIR"))return 2;
    int mode=atoi(argv[1]);
    Config256SetSeedOverride(1,314200);rng_world_seed(314200);RunRngSeed(314200);LoopQueueStart(START_NORMAL,0);StartGame();
    calm();R(AirP6External());int oldRoom=roomSeedUsed,oldFloor=g_c256.floorSeed256;
    if(mode!=1){
        AirDoor d;R(AirGetDoor(0,&d));breakerOpen=1;for(int i=0;i<70;i++)AirSyncGate(.02f);
        posX=d.x-.24f;posY=d.y;dirX=1;dirY=0;ApplyFov();
        keys[g_bindings[ACT_MOVE_FWD]]=1;for(int i=0;i<80&&air.phase==AIR_OUT;i++)Update(.02f);keys[g_bindings[ACT_MOVE_FWD]]=0;
        R(air.phase==AIR_ENTRY);
        if(mode==2){phaseBeacons=1;PhaseReset();AirP6EffectImpact(6,4.f,2.5f,.5f,0);R(AirP6PhaseAt(NULL,NULL));}
        AirP6EffectImpact(7,3.5f,2.5f,.5f,0);
        air.x=1.35f;air.y=2.5f;dirX=-1;dirY=0;ApplyFov();keys[g_bindings[ACT_MOVE_FWD]]=1;
        for(int i=0;i<80&&air.phase==AIR_ENTRY;i++){Update(.02f);}keys[g_bindings[ACT_MOVE_FWD]]=0;R(air.phase==AIR_OUT);
        AirP6EffectWire before,after;R(AirP6EffectCapture(&before));
        AirP6FlightWire f={.version=1,.floor=(unsigned)currentLevel,.roomSeed=roomSeedUsed,.region=AIR_P6_EAST,
            .flight={{.active=1,.item=1,.x=2.5f,.y=2.5f,.z=.7f,.vx=7,.life=1,.charge=.5f}}};
        R(AirP6FlightValidate(&f)&&AirP6FlightRestore(&f));AirP6FlightWire f0,f1;R(AirP6FlightCapture(&f0));
        int oldMap[MAP_HEIGHT][MAP_WIDTH];memcpy(oldMap,worldMap,sizeof oldMap);AirDoor oldDoor=d;
        int charge=phaseCharges;WalletAddRun(123);int gold=WalletRun();
        unsigned char record0[FIELD_P4_BYTES],record1[FIELD_P4_BYTES];int have=FieldP4Save(record0);R(have&&gold>=123);
        Config256SetSeedOverride(1,mode==2?314401u:(unsigned)oldFloor);fault=mode==2;
        CollapseBegin();CollapseTick(.85f);fault=0;
        int active=AirP6EffectCapture(&after);
        printf("proposal actual floor %d->%d room %d->%d accepted=%d local effect=%d oldbyteequal=%d\n",oldFloor,g_c256.floorSeed256,oldRoom,roomSeedUsed,collapsedLevel,active,active&&!memcmp(&before,&after,sizeof before));
        int diff=0;for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)diff+=oldMap[y][x]!=worldMap[y][x];
        AirGetDoor(0,&d);int flight=AirP6FlightCapture(&f1);
        printf("physical topology differing cells %d, socket %.3f,%.3f -> %.3f,%.3f; flight %d samebyte %d\n",diff,oldDoor.x,oldDoor.y,d.x,d.y,flight,flight&&!memcmp(&f0,&f1,sizeof f0));
        if(mode==2){
            R(!collapsedLevel&&g_c256.floorSeed256==oldFloor&&roomSeedUsed==oldRoom&&diff==0);
            R(d.x==oldDoor.x&&d.y==oldDoor.y&&active&&flight);
            R(!memcmp(&before,&after,sizeof before)&&!memcmp(&f0,&f1,sizeof f0)&&AirP6PhaseAt(NULL,NULL));
            R(FieldP4Save(record1)&&!memcmp(record0,record1,sizeof record0));
        }else{
            R(collapsedLevel&&g_c256.floorSeed256==oldFloor&&roomSeedUsed==oldRoom&&diff>0);
            R(d.x!=oldDoor.x||d.y!=oldDoor.y);R(!active&&!flight);
        }
        R(phaseCharges==charge&&WalletRun()==gold);
    }else{
        PhaseGive();
        int placed=0;
        for(int y=2;y<MAP_HEIGHT-2&&!placed;y++)for(int x=2;x<MAP_WIDTH-2&&!placed;x++){
            if(Blocked(x+.5f,y+.5f))continue;
            posX=x+.5f;posY=y+.5f;placed=PhaseTryPlace();
        }
        R(placed&&phaseOwned&&phasePlaced);float x=phaseX,y=phaseY;int charge=phaseCharges;
        R(Tact256PhaseStartCast());float cast=Tact256PhaseCastRemaining();R(cast>0.f);
        WalletAddRun(123);int gold=WalletRun();unsigned char record0[FIELD_P4_BYTES],record1[FIELD_P4_BYTES];R(FieldP4Save(record0)&&gold>=123);
        Config256SetSeedOverride(1,314401);fault=1;CollapseBegin();CollapseTick(.85f);fault=0;
        printf("rejected maze phase old placed=1 xy%.2f %.2f charges%d, now placed%d xy%.2f %.2f charges%d accepted%d seeds%d/%d\n",x,y,charge,phasePlaced,phaseX,phaseY,phaseCharges,collapsedLevel,oldRoom,roomSeedUsed);
        R(!collapsedLevel&&oldRoom==roomSeedUsed);R(phaseOwned&&phasePlaced&&phaseX==x&&phaseY==y&&phaseCharges==charge);
        R(Tact256PhaseCasting()&&Tact256PhaseCastRemaining()==cast);
        R(WalletRun()==gold&&FieldP4Save(record1)&&!memcmp(record0,record1,sizeof record0));
    }
    printf("collapse owned effect boundary %d checks %d failures\n",checks,errors);return !!errors;
}
