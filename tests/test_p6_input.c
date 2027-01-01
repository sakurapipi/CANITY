/* Isolated native production input path + versioned settings round-trip.
 * Only hardware/time are replaced; no player or installed profile touched. */
#include "game.h"
#include "loop_api.h"
#include "loop_private.h"
#include "present_api.h"
#include "world_api.h"
#include "save.h"
#include "state.h"
#include "tactical_256.h"
#include "tactical_tools.h"
#include "throwing.h"
#include "airlock.h"
#include "wrench.h"
#include "control_effect.h"
#include "lockbox.h"
#include "plat.h"
#include <string.h>
#include <stdio.h>
static int phys[256],focus=1,n,fail;
static unsigned ms=100000;
int __wrap_PlatFocused(void){return focus;}
int __wrap_PlatMinimized(void){return 0;}
int __wrap_PlatKeyDown(int i){return i>=0&&i<256?phys[i]:0;}
unsigned __wrap_PlatTicksMs(void){return ms;}
void __wrap_PlatShowCursor(int v){(void)v;}
#define C(x) do{++n;if(!(x)){++fail;fprintf(stderr,"FAIL %d [%s]\n",__LINE__,#x);}}while(0)
static void press(int k){phys[k]=1;CanityKeyDown(k,0);}
static void up(int k){phys[k]=0;CanityKeyUp(k);}
static void tick(unsigned m){ms+=m;PollInput();Update(m*.001f);}
static void waitms(unsigned m){while(m>=10u){tick(10);m-=10;}if(m)tick(m);}
static void fresh(void){
  memset(phys,0,sizeof phys);
  LoopClearInputEdges();LoopCancelTransientInput();
  Tact256ResetRun();ControlReset();focus=1;
  currentState=STATE_PLAYING;lockActive=exitChoiceOpen=isMapOpen=0;hiddenIn=-1;
  guideMode=0;wheelToggleMode=0;waitms(10);
}
static void input(void){
  LoopQueueStart(START_NORMAL,0);StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
  const int floor=currentLevel,seed=roomSeedUsed;
  C(g_bindings[ACT_WHEEL]=='Q'&&g_bindings[ACT_BACKPACK]=='B'&&g_bindings[ACT_WRIST]=='C'&&g_bindings[ACT_PHASE_TELE]=='Z');
  C(g_bindings[ACT_ARM_DECOY]=='4'&&g_bindings[ACT_DECOY]=='G'&&g_bindings[ACT_PAWN]=='5'&&g_bindings[ACT_DROP_GOLD]=='6');
  fresh();press('B');C(TacticalPanelOpen());up('B');tick(10);
  C(!trainingMode&&currentLevel==floor&&roomSeedUsed==seed);
  press('B');C(!TacticalPanelOpen());tick(50);up('B');tick(10);
  C(!TacticalPanelOpen()&&currentLevel==floor&&roomSeedUsed==seed);
  press('T');tick(10);up('T');C(currentState==STATE_PLAYING);
  waitms(400);press('Q');C(Tact256WheelOpen());tick(10);
  press('B');C(TacticalPanelOpen()&&!Tact256WheelOpen());up('Q');up('B');press('B');up('B');tick(10);
  C(!TacticalPanelOpen()&&!isCharging);
  waitms(400);press('Q');C(Tact256WheelOpen());focus=0;tick(10);C(!Tact256WheelOpen()&&!isCharging);
  focus=1;tick(50);C(!Tact256WheelOpen());up('Q');waitms(450);press('Q');C(Tact256WheelOpen());up('Q');C(!Tact256WheelOpen());
  /* Numeric wheel picks belong to the wheel, even when the pick closes it. */
  fresh();waitms(500);PlaceDecoy(posX,posY);C(decoysArr[0].active&&!decoysArr[0].armed);
  press('Q');tick(10);C(Tact256WheelOpen());
  press('4');tick(10);C(!decoysArr[0].armed);
  up('Q');tick(10);C(!decoysArr[0].armed);up('4');tick(20);
  press('4');tick(10);C(decoysArr[0].armed);up('4');tick(10);
  fresh();waitms(500);PlaceDecoy(posX,posY);C(decoysArr[1].active&&!decoysArr[1].armed);
  press('Q');tick(10);C(Tact256WheelOpen());
  press(VK_NUMPAD4);up('Q');tick(20);C(!decoysArr[1].armed);up(VK_NUMPAD4);tick(10);
  press(VK_NUMPAD4);tick(10);C(decoysArr[1].armed);up(VK_NUMPAD4);
  fresh();air.phase=AIR_PRESSURE;press('B');up('B');C(!TacticalPanelOpen());
  if(TacticalPanelOpen()){press('B');up('B');}
  press('Q');C(!Tact256WheelOpen());up('Q');
  air.phase=AIR_READY;press('B');up('B');C(TacticalPanelOpen());
  press('B');up('B');C(!TacticalPanelOpen());air.phase=AIR_OUT;
  fresh();throwSelected=1;bottles=3;waitms(500);press(VK_RBUTTON);tick(10);C(isCharging);waitms(100);
  press(VK_LBUTTON);tick(10);C(!isCharging&&wrenchCharge==0&&bottles==3);up(VK_RBUTTON);
  waitms(240);C(wrenchCharge==0);tick(20);C(wrenchCharge==0);
  up(VK_LBUTTON);tick(10);C(wrenchSwingT==0&&bottles==3);
  press(VK_LBUTTON);tick(10);C(wrenchCharge>0);up(VK_LBUTTON);tick(10);
  C(!isCharging&&bottles==3);
}
static void remapped_pointer_commands(void){
    fresh();int old=g_bindings[ACT_BACKPACK];g_bindings[ACT_BACKPACK]=0x2D;
    press(0x2D);up(0x2D);C(TacticalPanelOpen());
    /* Visible Change Key command must not become the remapped close key. */
    CanityMouseClick(winW*75/100,winH*62/100+2);C(TacticalPanelOpen());
    press('Y');up('Y');C(TacticalPanelOpen()&&tactical.key[0]=='Y');
    press(0x2D);up(0x2D);C(!TacticalPanelOpen());g_bindings[ACT_BACKPACK]=old;
}
static void boundary(void){
    const unsigned delays[]={0,240,250,260};
    for(int i=0;i<4;i++){
        fresh();isCharging=0;throwSelected=1;wrenchSwingT=0;bottles=3;waitms(500);
        press(VK_RBUTTON);tick(10);C(isCharging);waitms(100);
        press(VK_LBUTTON);C(!isCharging);up(VK_RBUTTON);up(VK_LBUTTON);
        /* No intervening frames: a physical edge at 240 ms must remain
           consumed even though the next simulation tick occurs after 250. */
        ms+=delays[i];press(VK_LBUTTON);tick(20);
        C((wrenchCharge>0)==(delays[i]>=250));
        up(VK_LBUTTON);tick(10);
        C(bottles==3&&!isCharging);
    }
}
static void write_profile(void){
  /* Explicit remaps including legacy-custom C character and ext changes. */
  g_bindings[ACT_DECOY]='C';g_bindings[ACT_WRIST]='L';g_bindings[ACT_ARM_DECOY]='4';g_bindings[ACT_BACKPACK]='Y';g_bindings[ACT_UPGRADE]='N';
  wheelToggleMode=1;wheelFlatLayout=1;SaveGame();C(g_saveState==1);
  const SaveBlob *b=SaveTestBlob();C(b->bindings[29]==3&&b->bindings[31]==4&&b->bindings[ACT_DECOY]=='C'&&b->bindings[ACT_WRIST]=='L');
}
static void read_profile(void){
  C(LoadSettings());C(g_bindings[ACT_DECOY]=='C'&&g_bindings[ACT_WRIST]=='L');
  C(g_bindings[ACT_BACKPACK]=='Y'&&g_bindings[ACT_UPGRADE]=='N'&&g_bindings[ACT_ARM_DECOY]=='4');
  C(wheelToggleMode&&wheelFlatLayout);ContinueRun();C(runInProgress&&!trainingMode);
  press('Y');up('Y');C(TacticalPanelOpen());press('Y');up('Y');C(!TacticalPanelOpen());
}
static void invalid_profile(void){
    C(!LoadSettings());C(g_saveState==2&&(g_saveError==SAVE_ERR_SCHEMA||g_saveError==SAVE_ERR_CANDIDATE));
    SaveGame();C(g_saveState==2);
}
static void legacy_profile(void){
  C(LoadSettings());const SaveBlob *b=SaveTestBlob();const int schema=b->bindings[31];C(schema==3||schema==4);
  for(int a=0;a<=ACT_PAWN;a++){
      if(schema<4 && (a==ACT_WHEEL || a==ACT_PAWN)){
          int expected=a==ACT_WHEEL?'H':'P';
          C(g_bindings[a]==expected || g_bindings[a]==0);
      }else C(g_bindings[a]==b->bindings[a]);
  }
  int floor=b->level,seed=b->roomSeed;C(b->hasRun);
  ContinueRun();C(runInProgress&&currentLevel==floor&&roomSeedUsed==seed);
  SaveGame();C(g_saveState==1);C(g_bindings[ACT_BACKPACK]=='J'||g_bindings[ACT_BACKPACK]=='B'||g_bindings[ACT_BACKPACK]==0);
  C(g_bindings[ACT_ARM_DECOY]=='C'||g_bindings[ACT_ARM_DECOY]=='4'||g_bindings[ACT_ARM_DECOY]==0);
}
int main(int argc,char **argv){
 if(argc==2 && !strcmp(argv[1],"invalid"))invalid_profile();
 else if(argc==2 && !strcmp(argv[1],"legacy"))legacy_profile();
 else if(argc==2 && !strcmp(argv[1],"read"))read_profile();
 else {input();remapped_pointer_commands();boundary();write_profile();}
 printf("P6 input %d/%d\n",n-fail,n);return !!fail;
}
