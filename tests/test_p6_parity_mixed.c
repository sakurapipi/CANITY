/* Controlled cross-system witness using real PollInput, CanityKeyDown/Up,
   ordinary Update, movement/portal, inventory consumers, SaveGame and fresh
   processes. Only preconditions (stock, unlocked role, powered floor and
   absence of unrelated threats) are staged; no effect/receipt is fabricated. */
#include "game.h"
#include "common.h"
#include "airlock.h"
#include "station_combat_p6.h"
#include "airlock_effects_p6.h"
#include "protocol.h"
#include "world_api.h"
#include "loop_api.h"
#include "loop_private.h"
#include "config_256.h"
#include "tactical_tools.h"
#include "save.h"
#include "state.h"
#include "present_api.h"
#include "render.h"
#include "warden.h"
#include "plat.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
static int physical[256],checks;
int __wrap_PlatFocused(void){return 1;}
int __wrap_PlatMinimized(void){return 0;}
int __wrap_PlatKeyDown(int k){return k>0&&k<256?physical[k]:0;}
void __wrap_PlatShowCursor(int v){(void)v;}
void __wrap_PlatSetCapture(int v){(void)v;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
#define REQ(expr) do{if(!(expr)){fprintf(stderr,"QA parity line%d %s phase%d state%d xy%.3f %.3f local%.3f %.3f battery%.3f smoke%d cool%.3f\n",__LINE__,#expr,air.phase,currentState,posX,posY,air.x,air.y,battery,InventoryCount(2),protocolRun.cooldown);return 1;}checks++;}while(0)
static void press(int key){physical[key]=1;CanityKeyDown(key,0);}
static void lift(int key){physical[key]=0;CanityKeyUp(key);}
static void frames(int n){while(n-->0){PollInput();Update(.02f);}}
static void aim(float dx,float dy){dirX=dx;dirY=dy;ApplyFov();}
static int smokeAt(float*ttl){for(int i=0;i<AIR_P6_EFFECT_LIMIT;i++){int item;if(AirP6EffectAt(i,&item,NULL,NULL,NULL,ttl)&&item==2)return 1;}return 0;}
static int noWorldMarker(void){float x=0,y=0;return !ProtocolAbilityMarker(&x,&y);}
typedef struct {float rt,st,battery,x,y,cool;int smoke;} Expected;
static int localRole(float*ttl){int role=0;return AirP6RoleAt(&role,NULL,NULL,NULL,NULL,ttl)&&role==1;}
static void clearThreats(void){for(int i=0;i<MON_HUNTER_MAX;i++)monHunters[i].active=0;for(int i=0;i<LIGHTBEAST_MAX;i++)lightBeasts[i].active=0;WardenReset();ScavengerReset();}
static void enter(void){int key=g_bindings[ACT_MOVE_FWD];aim(1,0);press(key);for(int i=0;i<80&&air.phase==AIR_OUT;i++)frames(1);lift(key);frames(1);}
static void retreat(void){int key=g_bindings[ACT_MOVE_FWD];aim(-1,0);press(key);for(int i=0;i<90&&air.phase==AIR_ENTRY;i++)frames(1);frames(9);lift(key);frames(1);}
static void walkEast(float x){int key=g_bindings[ACT_MOVE_FWD];aim(1,0);press(key);for(int i=0;i<80&&air.x<x&&air.phase==AIR_ENTRY;i++)frames(1);lift(key);frames(1);}
int main(int argc,char**argv){if(!getenv("CANITY_DATA_DIR")||argc!=2)return 2;int step=atoi(argv[1]);float rt=0,st=0;AirDoor d;
 if(step==0){protocolProfile.unlocked|=2u;REQ(ProtocolSelectRole(1));Config256SetSeedOverride(1,290019);LoopQueueStart(START_NORMAL,0);StartGame();REQ(runInProgress&&protocolRun.role==1&&AirP6External());clearThreats();breakerOpen=1;for(int i=0;i<70;i++)AirSyncGate(.02f);REQ(AirGetDoor(0,&d));posX=d.x-.65f;posY=d.y;enter();REQ(air.phase==AIR_ENTRY&&air.x>=1.f);walkEast(2.05f);REQ(air.x>=2.f&&air.x<=2.2f);
 battery=BatteryMax();flashlightOn=0;float before=battery;int ability=g_bindings[ACT_DECOY];press(ability);frames(1);lift(ability);frames(1);REQ(localRole(&rt)&&fabsf(before-battery-15.f)<.03f&&protocolRun.cooldown>0);REQ(noWorldMarker());
 smokeBombs=3;throwSelected=2;int th=g_bindings[ACT_THROW];press(th);frames(12);lift(th);for(int t=0;t<100&&!smokeAt(&st);t++){frames(1);if(t%10==0){AirP6FlightWire f;int on=AirP6FlightCapture(&f);fprintf(stderr,"smoke t%d active%d u%.3f v%.3f z%.3f life%.3f age%.3f\n",t,on,on?f.flight[0].x:0,on?f.flight[0].y:0,on?f.flight[0].z:0,on?f.flight[0].life:0,on?f.flight[0].age:0);}}REQ(InventoryCount(2)==2&&smokeAt(&st));REQ(localRole(&rt));retreat();REQ(air.phase==AIR_OUT&&!Blocked(posX,posY));REQ(smokeAt(&st)&&localRole(&rt)&&noWorldMarker());REQ(InventoryCount(2)==2);SaveGame();REQ(g_saveState==1);Expected exp={rt,st,battery,posX,posY,protocolRun.cooldown,InventoryCount(2)};FILE *fp=fopen("qa_expected.dat","wb");REQ(fp!=NULL);REQ(fwrite(&exp,sizeof exp,1,fp)==1);fclose(fp);printf("WRITE roleTTL=%.4f smokeTTL=%.4f battery=%.3f pose=%.4f,%.4f saved assertions=%d\n",rt,st,battery,posX,posY,checks);return 0;
 }
 hasSave=LoadSettings();REQ(hasSave);ContinueRun();REQ(currentState==STATE_PLAYING&&currentLevel==1&&AirP6External()&&protocolRun.role==1);
 if(step==1){REQ(air.phase==AIR_OUT&&!Blocked(posX,posY));REQ(InventoryCount(2)==2&&localRole(&rt)&&smokeAt(&st));REQ(noWorldMarker());Expected exp;FILE *fp=fopen("qa_expected.dat","rb");REQ(fp!=NULL);REQ(fread(&exp,sizeof exp,1,fp)==1);fclose(fp);REQ(fabsf(rt-exp.rt)<.03f&&fabsf(st-exp.st)<.03f&&fabsf(battery-exp.battery)<.03f&&fabsf(posX-exp.x)<.03f&&fabsf(posY-exp.y)<.03f&&fabsf(protocolRun.cooldown-exp.cool)<.03f&&InventoryCount(2)==exp.smoke);float prevR=rt,prevS=st,prevB=battery;clearThreats();enter();REQ(air.phase==AIR_ENTRY&&localRole(&rt)&&smokeAt(&st));REQ(rt<prevR&&st<prevS&&InventoryCount(2)==2&&fabsf(battery-prevB)<.03f);/* controlled lever-facing setup after proving swept re-entry */air.x=1.35f;air.y=2.5f;aim(0,1);frames(2);int use=g_bindings[ACT_INTERACT];press(use);frames(1);lift(use);frames(130);REQ(air.phase==AIR_READY&&!localRole(NULL)&&!smokeAt(NULL)&&InventoryCount(2)==2);SaveGame();REQ(g_saveState==1);printf("READ reentry, seal clears local region and preserves debit assertions=%d\n",checks);return 0;}
 REQ(step==2&&air.phase==AIR_READY&&InventoryCount(2)==2&&!localRole(NULL)&&!smokeAt(NULL));printf("THIRD independent read no duplicate/refill, checks=%d\n",checks);return 0;}
