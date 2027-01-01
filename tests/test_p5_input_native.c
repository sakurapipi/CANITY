/* Native production dispatch/Update test. Only hardware keys, focus and cursor are controlled.
 * Run through tools/run_facilities260_target.py --lane p5input (temporary save directory). */
#include "game.h"
#include "world_api.h"
#include "loop_api.h"
#include "present_api.h"
#include "loop_private.h"
#include "config_256.h"
#include "tactical_256.h"
#include "tactical_tools.h"
#include "control_effect.h"
#include "environment_256.h"
#include "environment_facility_p1.h"
#include "system_256.h"
#include "vertical258.h"
#include "tutorial.h"
#include "player_api.h"
#include "state.h"
#include "entity.h"
#include "plat.h"
#include "difficulty.h"
#include "core_tick.h"
#include "lockbox.h"
#include "ui.h"
#include "ui_theme.h"
#include "skills.h"
#include "throwing.h"
#include "save.h"
#include <stdio.h>
#include <string.h>
extern int EnvP1PracticeFixture(int kind,float x,float y,float ax,float ay);
static int physical[256],focus=1,checks,failed;
int __wrap_PlatFocused(void){return focus;}
int __wrap_PlatMinimized(void){return 0;}
int __wrap_PlatKeyDown(int k){return k>0&&k<256?physical[k]:0;}
void __wrap_PlatShowCursor(int v){(void)v;}
#define C(e) do{checks++;if(!(e)){failed++;fprintf(stderr,"FAIL %d: %s\n",__LINE__,#e);}}while(0)
static void press(int k){physical[k]=1;CanityKeyDown(k,0);}
static void lift(int k){physical[k]=0;CanityKeyUp(k);}
static void tick(float s){PollInput();Update(s);}
static void normal(float s){for(int i=0;i<(int)(s*100.f+.5f);i++)tick(.01f);}
static void stocked(void){
 flares=bottles=smokeBombs=gluePots=echoBolts=decoys=phaseBeacons=4;
 for(int i=0;i<TOOL_COUNT;i++)tactical.inventory[i]=4;
}
static void openWheel(void){press(g_bindings[ACT_WHEEL]);C(Tact256WheelOpen());}
static void fresh(void){
 lift('H');lift('Y');memset(physical,0,sizeof physical);focus=1;
 Tact256ResetRun();ControlReset();LoopClearInputEdges();LoopCancelTransientInput();currentState=STATE_PLAYING;
 wheelFlatLayout=wheelToggleMode=0;g_bindings[ACT_WHEEL]='H';g_bindings[ACT_BACKPACK]='J';g_bindings[ACT_THROW]=VK_RBUTTON;
 hiddenIn=-1;guideMode=0;lockActive=0;exitChoiceOpen=0;isMapOpen=0;stocked();tick(.01f);
}
static void combos(void){
 int mask=0,count=0;fresh();
 for(int c=0;c<5;c++)for(int r=0;r<Tact256WheelRowCount(c);r++){
    count++;for(int side=0;side<2;side++){int id=Tact256WheelCell(c,r,side);if(id>=0){C(!(mask&(1<<id)));mask|=1<<id;}}
 }
 C(count==11&&mask==0x3fff);wheelFlatLayout=1;count=0;
 for(int c=0;c<5;c++)count+=Tact256WheelRowCount(c);
 C(count==14);wheelFlatLayout=0;
 throwSelected=1;openWheel();press(VK_RIGHT);lift(VK_RIGHT);press('2');lift('2');
 C(Tact256WheelPending()==4&&throwSelected==1);press('2');lift('2');C(Tact256WheelPending()==11);
 lift('H');C(throwSelected==11&&!Tact256WheelOpen()&&InventoryCount(11)==4);
 normal(.4f);openWheel();Tact256WheelSetCategory(1);echoBolts=0;press('2');lift('2');C(Tact256WheelPending()==11);
 press(VK_ESCAPE);lift(VK_ESCAPE);C(currentState==STATE_PLAYING&&!Tact256WheelOpen());lift('H');
 normal(.4f);openWheel();throwSelected=4;lift('H');C(throwSelected==4);
 normal(.4f);openWheel();Tact256WheelSetCategory(2);
 CanityMouseWheel(120,0,0);C(Tact256WheelPending()>=0);lift('H');
}
static void cancelAndTime(void){
 fresh();openWheel();Tact256WheelSetCategory(2);press('2');lift('2');int old=throwSelected;
 normal(.65f);float v=Tact256WheelSlowLeft();C(v<1.4f&&v>1.25f);
 press('J');lift('J');C(TacticalPanelOpen()&&!Tact256WheelOpen()&&throwSelected==old);lift('H');
 normal(.5f);C(fabsf(v-Tact256WheelSlowLeft())<.001f);
 press('J');lift('J');normal(.36f);C(Tact256WheelSlowLeft()<v+.20f);openWheel();
 Tact256WheelSetCategory(3);press('1');lift('1');normal(2.02f);
 C(!Tact256WheelOpen()&&throwSelected==old);CanityKeyDown('H',1);C(!Tact256WheelOpen());lift('H');
 float after=Tact256WheelSlowLeft();Tact256ResetFloor();C(fabsf(after-Tact256WheelSlowLeft())<1e-4f);
 fresh();openWheel();press('1');lift('1');focus=0;LoopCancelTransientInput();lift('H');
 C(!Tact256WheelOpen()&&!isCharging&&throwSelected==old);focus=1;
 fresh();openWheel();float s=Tact256WheelSlowLeft();tick(.1f);C(Tact256WheelSlowLeft()<s);C(TickFrameComplete());lift('H');
 press('H');C(!Tact256WheelOpen());lift('H');
 normal(.36f);openWheel();lift('H');normal(.36f);
 wheelToggleMode=1;openWheel();lift('H');C(Tact256WheelOpen());press('H');lift('H');C(!Tact256WheelOpen());
 normal(.36f);g_bindings[ACT_WHEEL]='Y';press('H');C(!Tact256WheelOpen());lift('H');openWheel();lift('Y');C(Tact256WheelOpen());press(VK_ESCAPE);lift(VK_ESCAPE);
}
static void pointerSaveAndClock(void){
 fresh();throwSelected=1;openWheel();Tact256WheelSetCategory(1);
 int h=UIS(286);if(h>winH*3/4)h=winH*3/4;if(h>winW*5/11)h=winW*5/11;
 int base=(winW-2*h)/2+h+h/22,rw=h-2*(h/22),top=(winH-h)/2+2*(h/7)+3;
 CanityMouseMove(base+rw/4,top);C(Tact256WheelPending()==4);
 CanityMouseMove(base+3*rw/4,top);C(Tact256WheelPending()==11);
 float dx=dirX,dy=dirY;CanityMouseLook(2,0);C(dirX==dx&&dirY==dy);
 normal(.24f);lift('H');C(throwSelected==11);
 /* The synthetic all-stock fixture can exceed individual gameplay caps. Save a genuinely fresh legal run. */
 LoopQueueStart(START_NORMAL,0);StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
 tick(.01f);openWheel();normal(.24f);lift('H');
 float saved=Tact256WheelSlowLeft();wheelFlatLayout=wheelToggleMode=1;
 SaveGame();C(g_saveState==1);currentState=STATE_SETTINGS;
 int loaded=LoadSettings();if(!loaded)fprintf(stderr,"load error %d, saved status %d\n",g_saveError,g_saveState);
 C(loaded);ContinueRun();C(wheelFlatLayout&&wheelToggleMode);
 C(fabsf(saved-Tact256WheelSlowLeft())<.003f);
 /* Leave a legitimate hold-mode fixture for offline Web replay in this isolated profile. */
 wheelFlatLayout=wheelToggleMode=0;SaveGame();C(g_saveState==1);fresh();openWheel();Tact256WheelSetCategory(1);press('2');lift('2');
 int old=throwSelected;PlatSleepMs(2040);lift('H');C(!Tact256WheelOpen()&&throwSelected==old);C(Tact256WheelSlowLeft()<.001f);
}
static void priorities(void){
 fresh();throwSelected=2;int stock=smokeBombs;openWheel();press(VK_RBUTTON);tick(.02f);
 C(!Tact256WheelOpen()&&isCharging&&smokeBombs==stock);normal(.12f);lift(VK_RBUTTON);tick(.01f);C(!isCharging&&smokeBombs==stock-1);lift('H');
 fresh();throwSelected=2;stock=smokeBombs;openWheel();press(VK_LBUTTON);tick(.02f);lift(VK_LBUTTON);tick(.02f);
 C(!isCharging&&!Tact256WheelOpen()&&smokeBombs==stock);lift('H');
 fresh();throwSelected=TOOL_FIRST_ITEM+TOOL_SOLVENT;stock=InventoryCount(throwSelected);openWheel();
 C(ControlBeginTimed(CTRL_SPIDER_WEB,5.f,.5f,1.f));press(VK_RBUTTON);tick(.01f);
 C(InventoryCount(throwSelected)==stock-1&&!isCharging&&!Tact256WheelOpen());normal(.04f);C(InventoryCount(throwSelected)==stock-1);
 lift(VK_RBUTTON);lift('H');
 fresh();hiddenIn=0;press('H');lift('H');C(!Tact256WheelOpen());press('J');lift('J');C(TacticalPanelOpen());press('J');lift('J');hiddenIn=-1;
}
static void magnet(void){
 fresh();LoopQueueStart(START_TRAINING,0);StartGame();C(trainingMode);Env256ResetFloor();VerticalNewRun(0);TrainingBuildArena();
 posX=20.5f;posY=18.5f;dirX=1;dirY=0;Tact256ResetFloor();
 int a=EnvP1PracticeFixture(ENV_OBJ_MECH_CLOCK,22.5f,18.5f,1.f,0.f);
 int item=TOOL_FIRST_ITEM+TOOL_TETHER;int n=InventoryCount(item);C(a>=0);
 dirX=-1;C(TacticalTetherTarget()==-1&&!TacticalTryUse(item,1)&&InventoryCount(item)==n);
 dirX=1;worldMap[18][21]=1;C(TacticalTetherTarget()==-1&&!TacticalTryUse(item,1)&&InventoryCount(item)==n);
 worldMap[18][21]=0;
 EnvWorldObject *obj=EnvP1WorldObjectMutable(a);C(obj!=NULL);if(!obj)return;
 obj->x=25.51f;C(TacticalTetherTarget()==-1&&!TacticalTryUse(item,1)&&InventoryCount(item)==n);
 for(int xx=21;xx<=25;xx++)worldMap[18][xx]=0;
 obj->x=25.5f;C(TacticalTetherTarget()==a);
 VerticalNewRun(1);VerticalSector(3,1);obj->x=18.5f;obj->y=17.94f;
 posX=18.5f;posY=18.1f;dirX=0;dirY=-1;worldMap[17][18]=worldMap[18][18]=0;
 C(!VerticalContact(posX,posY,obj->x,obj->y));C(TacticalTetherTarget()==-1&&!TacticalTryUse(item,1)&&InventoryCount(item)==n);
 VerticalNewRun(0);posX=20.5f;posY=18.5f;dirX=1;dirY=0;obj->x=22.5f;obj->y=18.5f;
 C(TacticalTetherTarget()==a);C(TacticalTryUse(item,1)&&InventoryCount(item)==n-1);
 C(!TacticalTryUse(item,1)&&InventoryCount(item)==n-1);
 VerticalNewRun(1);currentLevel=7;throwSelected=6;int before=phaseBeacons;
 C(PhaseBeaconRegionBlocked());ThrowItem(6,.8f);C(!g_throwOk&&phaseBeacons==before);
 currentLevel=1;VerticalNewRun(0);
}
int main(void){
 LoopQueueStart(START_NORMAL,0);StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
 C(CanityRules256Active());combos();cancelAndTime();pointerSaveAndClock();priorities();magnet();
 printf("P5 input: %d/%d checks passed; actual CanityKeyDown/Up, PollInput/Update, no player save.\n",checks-failed,checks);
 return failed?1:0;
}
