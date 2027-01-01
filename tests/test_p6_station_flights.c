/* Native real input, both directions across generated EAST portal, and cold
   save witnesses. No test profile may be a user's primary slot. */
#include "game.h"
#include "render.h"
#include "station_combat_p6.h"
#include "airlock_effects_p6.h"
#include "throwing.h"
#include "throwing_runtime.h"
#include "config_256.h"
#include "loop_api.h"
#include "loop_private.h"
#include "present_api.h"
#include "player_api.h"
#include "world_api.h"
#include "save.h"
#include "state.h"
#include "entity.h"
#include "warden.h"
#include "spider.h"
#include "plat.h"
#include "tactical_tools.h"
#include "run_stats.h"
#include "phase.h"
#include "control_effect.h"
static int physical[256],checks;
int __wrap_PlatFocused(void){return 1;}
int __wrap_PlatMinimized(void){return 0;}
int __wrap_PlatKeyDown(int k){return k>0&&k<256?physical[k]:0;}
void __wrap_PlatShowCursor(int v){(void)v;}
void __wrap_PlatSetCapture(int v){(void)v;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
#define REQ(expr) do{if(!(expr)){fprintf(stderr,"flight line%d %s F%d phase%d state%d local(%.3f,%.3f) atlas(%.3f,%.3f)\n",__LINE__,#expr,currentLevel,air.phase,currentState,air.x,air.y,posX,posY);return 1;}checks++;}while(0)
static void press(int k){physical[k]=1;CanityKeyDown(k,0);}
static void lift(int k){physical[k]=0;CanityKeyUp(k);}
static void frames(int n){while(n-->0){PollInput();Update(.02f);}}
static int pose(AirDoor *d){
    Config256SetSeedOverride(1,290019);LoopQueueStart(START_NORMAL,0);StartGame();
    if(!runInProgress||!AirP6External()||!AirGetDoor(0,d))return 0;
    for(int i=0;i<MON_HUNTER_MAX;i++)monHunters[i].active=0;
    for(int i=0;i<LIGHTBEAST_MAX;i++)lightBeasts[i].active=0;
    WardenReset();SpiderReset();ScavengerReset();
    breakerOpen=1;for(int i=0;i<75;i++)AirSyncGate(.02f);
    posX=d->x-.62f;posY=d->y;dirX=1;dirY=0;ApplyFov();return !Blocked(posX,posY)&&AirEntryOpening()>=1.f;
}
static int enter(AirDoor *d){
    posX=d->x-.62f;posY=d->y;dirX=1;dirY=0;ApplyFov();int walk=g_bindings[ACT_MOVE_FWD];press(walk);
    for(int i=0;i<80&&air.phase==AIR_OUT;i++)frames(1);
    lift(walk);frames(2);return air.phase==AIR_ENTRY;
}
static void stock(void){flares=2;bottles=3;smokeBombs=gluePots=echoBolts=decoys=phaseBeacons=1;for(int i=0;i<TOOL_COUNT;i++)tactical.inventory[i]=1;}
static void clean(void){AirP6FlightRestore(NULL);AirP6EffectsReset();memset(shot,0,sizeof(Shot)*MAX_SHOTS);memset(thrown,0,sizeof(Thrown)*MAX_THROWN);throwCd=0;}
static void throwCabin(int item,int hold){
    throwSelected=item;int key=g_bindings[ACT_THROW];press(key);frames(hold);lift(key);frames(1);
}
static int projectile(int item){for(int i=0;i<MAX_SHOTS;i++){int q=-1;if(AirP6ProjectileAt(i,NULL,NULL,NULL,&q,NULL)&&q==item)return 1;}return 0;}
static int worldKind(int item){for(int i=0;i<MAX_SHOTS;i++)if(shot[i].active&&ThrowFlightItem(shot[i].kind)==item)return 1;for(int i=0;i<MAX_THROWN;i++)if(item==0&&thrown[i].active&&thrown[i].type==0)return 1;return 0;}
typedef struct {AirP6FlightWire w;int phase,bottles,throws;} Receipt;
int main(int argc,char **argv){
    if(argc!=2||!getenv("CANITY_DATA_DIR"))return 2;
    const char*mode=argv[1];
    if(!strcmp(mode,"read")){
        Receipt r;FILE*f=fopen("flight.receipt","rb");REQ(f);REQ(fread(&r,sizeof r,1,f)==1);fclose(f);
        REQ(LoadSettings());ContinueRun();REQ(runInProgress&&AirP6External()&&air.phase==r.phase&&bottles==r.bottles);
        AirP6FlightWire w;REQ(AirP6FlightCapture(&w)&&AirP6FlightValidate(&w)&&!memcmp(&w,&r.w,sizeof w));
        if(r.phase==AIR_ENTRY||r.phase==AIR_SEAL)frames(160);else for(int i=0;i<90;i++)UpdateShots(.02f);
        fprintf(stderr,"after cold tick p=%d bottles=%d expected=%d\n",projectile(1),bottles,r.bottles);if(AirP6FlightCapture(&w))fprintf(stderr,"after local life %.3f age %.3f u %.3f\n",w.flight[0].life,w.flight[0].age,w.flight[0].x);REQ(!projectile(1)&&bottles==r.bottles);if(r.phase==AIR_SEAL)REQ(air.phase==AIR_READY);printf("cold profile phase%d exact flight coordinate/item/cost retain %d checks\n",r.phase,checks);return 0;
    }
    AirDoor d;REQ(pose(&d));bottles=3;
    if(!strcmp(mode,"maze-write")){
        int before=InventoryCount(1);ThrowItem(1,.52f);REQ(worldKind(1));REQ(InventoryConsume(1));totalThrown++;
        for(int i=0;i<18&&!projectile(1);i++)UpdateShots(.02f);
        REQ(projectile(1)&&!worldKind(1)&&air.phase==AIR_OUT&&InventoryCount(1)==before-1);
    }else if(!strcmp(mode,"entry-write")||!strcmp(mode,"seal-write")){
        REQ(enter(&d));air.x=2.5f;air.y=2.5f;dirX=1;dirY=0;ApplyFov();frames(2);
        int before=InventoryCount(1);throwCabin(1,12);REQ(projectile(1)&&InventoryCount(1)==before-1);
        if(!strcmp(mode,"seal-write")){air.x=1.35f;air.y=2.5f;dirX=0;dirY=1;ApplyFov();frames(2);int use=g_bindings[ACT_INTERACT];press(use);frames(1);lift(use);frames(1);REQ(air.phase==AIR_SEAL&&projectile(1));}
    }else if(!strcmp(mode,"wall")){
        REQ(enter(&d));for(int item=0;item<=2;item+=2){
            clean();stock();air.x=5.f;air.y=2.5f;dirX=1;dirY=0;ApplyFov();frames(2);
            int before=InventoryCount(item);throwCabin(item,12);frames(60);int found=0;
            for(int i=0;i<AIR_P6_EFFECT_LIMIT;i++){int id=-1;float x,y;if(AirP6EffectAt(i,&id,&x,&y,NULL,NULL)&&id==item&&AirP6LocalPosition(x,y))found++;}
            fprintf(stderr,"wall landing item%d effect count%d\n",item,found);
            REQ(!projectile(item)&&InventoryCount(item)==before-1&&found==1);
        }
        printf("actual wall impact local safe effect placement %d assertions\n",checks);return 0;
    }else if(!strcmp(mode,"matrix")){
        /* Existing production atlas launch and swept import. Each fixture uses
           the same generated east gate, not an invented map tile. */
        static int items[]={0,1,2,3,4,5,6,7,8,9,11,13};
        for(unsigned n=0;n<sizeof items/sizeof items[0];n++){
            int id=items[n];fprintf(stderr,"inbound item=%d\n",id);clean();Shot q;REQ(ThrowBuildFlight(id,.5f,d.x-.55f,d.y,1,0,&q));
            posX=d.x-.55f;posY=d.y;dirX=1;dirY=0;ApplyFov();if(id<7)ThrowItem(id,.5f);else shot[0]=q;for(int i=0;i<20&&!projectile(id);i++){if(id==0)frames(1);else UpdateShots(.02f);}
            REQ(projectile(id)&&!worldKind(id));AirP6FlightWire w;REQ(AirP6FlightCapture(&w)&&AirP6FlightValidate(&w));
        }
        clean();REQ(enter(&d));
        for(unsigned n=0;n<sizeof items/sizeof items[0];n++){
            int id=items[n];if(id==9)continue;fprintf(stderr,"outbound item=%d\n",id);clean();stock();air.x=1.78f;air.y=2.5f;dirX=-1;dirY=0;ApplyFov();frames(2);
            int before=InventoryCount(id);throwCabin(id,12);REQ(InventoryCount(id)==before-(id==6?0:1));
            for(int i=0;i<12&&!worldKind(id);i++)frames(1);
            REQ(worldKind(id)&&!projectile(id));
            if(id==6){frames(90);REQ(phasePlaced&&!Blocked(phaseX,phaseY)&&InventoryCount(6)==before);}
        }
        clean();stock();air.x=2.7f;air.y=2.5f;dirX=1;dirY=0;ApplyFov();frames(2);
        for(int id=9;id<=12;id++)if(id!=11){int before=InventoryCount(id);throwCabin(id,12);REQ(InventoryCount(id)==before&&!projectile(id));frames(25);}
        ControlReset();REQ(ControlBeginTimed(CTRL_SPIDER_WEB,5.f,.5f,2.f));throwSelected=9;throwCd=0;frames(2);int solvent=InventoryCount(9);float remaining=ControlTimeLeft();int throwKey=g_bindings[ACT_THROW];press(throwKey);frames(1);lift(throwKey);frames(1);REQ(InventoryCount(9)==solvent-1&&ControlTimeLeft()<remaining);ControlReset();
        /* Real accepted lever, then a valid near-mouth flight at the closing leaf:
           no projection through solid metal or phantom debit. */
        clean();air.x=1.35f;air.y=2.5f;dirX=0;dirY=1;ApplyFov();frames(2);int use=g_bindings[ACT_INTERACT];press(use);frames(1);lift(use);frames(36);REQ(air.phase==AIR_SEAL&&AirEntryOpening()<.2f);
        AirP6FlightWire blocked={AIR_P6_FLIGHT_WIRE_VERSION,(unsigned)currentLevel,roomSeedUsed,AIR_P6_EAST,{{.active=1,.item=1,.x=1.12f,.y=2.5f,.z=.7f,.vx=-7,.life=1,.charge=.5f}}};
        REQ(AirP6FlightValidate(&blocked)&&AirP6FlightRestore(&blocked));frames(2);REQ(!worldKind(1)&&!projectile(1));
        /* Controlled F7 generation; physical entry and real phase input must
           respect existing Heart region rule even in the external cabin. */
        clean();air.phase=AIR_OUT;air.span=36;currentLevel=7;Config256SetSeedOverride(1,290133);GenerateLevel();REQ(AirP6External()&&PhaseBeaconRegionBlocked()&&AirGetDoor(0,&d));
        for(int i=0;i<MON_HUNTER_MAX;i++)monHunters[i].active=0;
        for(int i=0;i<LIGHTBEAST_MAX;i++)lightBeasts[i].active=0;
        WardenReset();SpiderReset();ScavengerReset();breakerOpen=1;CircuitTick(1.2f);AirSyncGate(1.2f);REQ(AirEntryOpening()>=1.f&&enter(&d));
        stock();air.x=2.7f;air.y=2.5f;dirX=1;dirY=0;ApplyFov();frames(2);int beacon=InventoryCount(6);throwCabin(6,12);REQ(InventoryCount(6)==beacon&&!projectile(6));
        printf("matrix actual native input outbound and canonical atlas inbound fixture %d checks\n",checks);return 0;
    }else return 2;
    Receipt r;REQ(AirP6FlightCapture(&r.w)&&AirP6FlightValidate(&r.w));r.phase=air.phase;r.bottles=bottles;r.throws=totalThrown;
    SaveGame();if(g_saveState!=1)fprintf(stderr,"save status=%d err=%d\n",g_saveState,g_saveError);REQ(g_saveState==1);FILE *f=fopen("flight.receipt","wb");REQ(f);REQ(fwrite(&r,sizeof r,1,f)==1);fclose(f);
    printf("writer phase%d %d checks, local flight %.3f %.3f %.3f charge%.3f\n",air.phase,checks,r.w.flight[0].x,r.w.flight[0].y,r.w.flight[0].z,r.w.flight[0].charge);return 0;
}
