/* Local-only archive witness: write representative states on the actual P4 checkout,
   import copies on P5, then verify cold continue/resave in distinct processes.
   Scene preconditions are arranged, NOT natural human runs or timing benchmarks. */
#include "game.h"
#include "state.h"
#include "render.h"
#include "save.h"
#include "map_rooms.h"
#include "world_api.h"
#include "airlock.h"
#include "environment_256.h"
#include "field_p4.h"
#include "vertical258.h"
#include "config_256.h"
#include "loop_api.h"
#include "loop_private.h"
#include "relics.h"
#include <stdio.h>
#include <string.h>
void __wrap_PlatShowCursor(int x){(void)x;}
void __wrap_PlatSetCapture(int x){(void)x;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
int __wrap_PlatFocused(void){return 1;}
#define CK(x) do{if(!(x)){fprintf(stderr,"FAIL fixture=%d line=%d %s\n",id,__LINE__,#x);return 1;}}while(0)
static const int levels[]={1,3,8,2,5,6,1,1,1,15};
static int topcell(int deck){for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++)if(VHDeck(x,y)==deck&&!Blocked(x+.5f,y+.5f)){posX=x+.5f;posY=y+.5f;return 1;}return 0;}
static int scene(int id){
 if(id==0){for(int i=0;i<hideSpotCount;i++)if(hideSpots[i].active){hiddenIn=i;return 1;}return 0;}
 if(id==1||id==2){return VHDeckCount()>1&&topcell(VHDeckCount()-1);}
 if(id==3){if(!CircuitPanelReady(0))return 0;CircuitDrive(0,0,0,.02f);for(int j=0;j<180&&CircuitPressure(0)<.80f;j++)CircuitDrive(0,1,0,.02f);if(!CircuitDrive(0,0,0,.02f))return 0;return CircuitPull(0);}
 if(id==4){const EnvSpatialGate*g=Env256SpatialGateState();if(!g->active)return 0;posX=g->ax;posY=g->ay;stamina=100;return Env256SpatialGateTrigger(posX,posY,NULL,0);}
 if(id==5){Env256SetCovenant(COV_DARK);return Env256Covenant()==COV_DARK;}
 if(id==6){for(int j=0;j<Env256WorldObjectCount();++j){EnvWorldObject*o=EnvP1WorldObjectMutable(j);if(o->kind==ENV_OBJ_MOVABLE_SHELF){/* staged partially used shelf */o->usesLeft=0;return 1;}}return 0;}
 if(id==7){
    if(!AirHasAnnex())return 0;
    int x,y;AirDockOrigin(&x,&y);breakerOpen=1;CircuitTick(1.2f);AirSyncGate(1.2f);
    posX=x+1.65f;posY=y+2.6f;dirX=0;dirY=1;
    if(!AirOpenMarket())return 0;
    resetInputState=0;keys[g_bindings[ACT_INTERACT]]=0;AirFreeInput(.02f);
    keys[g_bindings[ACT_INTERACT]]=1;AirFreeInput(.02f);keys[g_bindings[ACT_INTERACT]]=0;
    if(air.phase!=AIR_SEAL)return 0;
    air.time=.31f;AirTickSeal(.02f);air.time=.86f;AirTickSeal(.02f);
    air.time=1.21f;AirTickSeal(.02f);air.time=7.21f;AirTickSeal(.02f);
    airServices|=AIR_CHARGED;return air.phase==AIR_READY;
 }
 if(id==8){RelicTake(0);return relicOwned[0]>0;}
 return isEndlessRun&&currentLevel==15;
}
static int check(int id){
 if(id==0)return hiddenIn>=0&&hiddenIn<hideSpotCount&&hideSpots[hiddenIn].active;
 if(id==1||id==2)return VHDeckCount()>1&&VHDeck((int)posX,(int)posY)==VHDeckCount()-1;
 if(id==3)return CircuitPanelDone(0);
 if(id==4)return Env256SpatialGateState()->active&&Env256SpatialGateState()->unlocked;
 if(id==5)return Env256Covenant()==COV_DARK;
 if(id==6){unsigned char order[FIELD_P4_BYTES];if(!FieldP4Save(order))return 0;for(int j=0;j<Env256WorldObjectCount();++j){const EnvWorldObject*o=Env256WorldObjectAt(j);if(o->kind==ENV_OBJ_MOVABLE_SHELF&&!o->usesLeft)return 1;}return 0;}
 if(id==7)return air.phase==AIR_READY&&(airServices&AIR_CHARGED);
 if(id==8)return relicOwned[0]>0;
 return isEndlessRun&&currentLevel==15;
}
int main(int argc,char**argv){
 if(argc!=3||!getenv("CANITY_DATA_DIR")||!strstr(getenv("CANITY_DATA_DIR"),"p5-save-proof"))return 2;
 int id=atoi(argv[2]),ok=0;if(id<0||id>9)return 2;
 if(!strcmp(argv[1],"write")){
  InitPixels();CanitySetRuleVersion(CANITY_RULES_256_RC1);ResetRunModeFlags();currentState=STATE_MAIN_MENU;
  Config256SetSeedOverride(1,183);LoopQueueStart(id==9?START_ENDLESS:START_NORMAL,0);StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);CK(runInProgress);
  for(int s=1;s<=160&&!ok;s++){currentLevel=levels[id];currentState=STATE_PLAYING;air.phase=AIR_OUT;air.time=0;hiddenIn=-1;Config256SetSeedOverride(1,711*s+currentLevel);GenerateLevel();ok=scene(id)&&check(id);}
  CK(ok);carryGold=123+id;
 }else if(!strcmp(argv[1],"read")){CK(LoadSettings());ContinueRun();CK(runInProgress);CK(currentLevel==levels[id]);CK(carryGold==123+id);CK(check(id));}
 else return 2;
 SaveGame();CK(g_saveState==1);printf("PASS fixture=%d floor=%d gold=%d actual_seed=%d\n",id,currentLevel,carryGold,roomSeedUsed);return 0;
}
