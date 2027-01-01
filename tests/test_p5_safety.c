/* Test the shipping event dispatch and checkpoint on a disposable slot. Link wraps isolate
   hardware (not scoring), and inject negative cases at generation/persistence boundaries. */
#include "game.h"
#include "state.h"
#include "present_api.h"
#include "world_api.h"
#include "loop_private.h"
#include "loop_api.h"
#include "ui_menu.h"
#include "ui.h"
#include "render.h"
#include "map_rooms.h"
#include "hatch.h"
#include "save.h"
#include "wallet.h"
#include "economy.h"
#include "protocol.h"
#include "config_256.h"
#include "threat_tier.h"
#include "music.h"
#include "calibration.h"
#include "lockbox.h"
#include "campaign.h"
#include "system_256.h"
#include "room_theme.h"
#include "lang.h"
#include "audio.h"
#include "entity.h"
#include "plat.h"
#include <limits.h>
#include <stdio.h>
static int failures,checks,breakMap,breakSave,prepCount,musicEnds;
static MusicScene scene=MUSIC_EXPLORE;
#define CK(x) do{checks++;if(!(x)){failures++;printf("FAIL L%d %s (state=%d err=%d save=%d)\n",__LINE__,#x,currentState,g_saveError,g_saveState);}}while(0)
int __wrap_PlatFocused(void){return 1;} int __wrap_PlatMinimized(void){return 0;}
void __wrap_PlatShowCursor(int v){(void)v;} void __wrap_PlatSetCapture(int v){(void)v;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
void __real_GenerateLevel(void); void __wrap_GenerateLevel(void){__real_GenerateLevel();if(breakMap)worldMap[(int)posY][(int)posX]=1;}
void __real_SaveGame(void); void __wrap_SaveGame(void){if(breakSave){g_saveState=2;return;}__real_SaveGame();}
int __wrap_MusicPrepareForCalibration(void){prepCount++;return 1;}
void __wrap_MusicEndCalibration(void){musicEnds++;}
MusicScene __wrap_MusicCurrentScene(void){return scene;}void __wrap_MusicSetScene(MusicScene s){scene=s;}
static void press(int key){CanityKeyDown(key,0);CanityKeyUp(key);}
static void reset(void){
 if(!getenv("CANITY_DATA_DIR"))exit(90);
 DeleteSave();ResetRunModeFlags();currentState=STATE_MAIN_MENU;hasSave=0;
 bankGold=bankHistMax=50000;LoopBankRestoreReference(10,3);LangSetPreference(LANG_EN);
 g_bindings[ACT_INTERACT]='E';protocolProfile.briefSeen=1;protocolRun.story=0;
}
static void rectClick(RECT r,int pointer){
    int x=(r.left+r.right)/2,y=(r.top+r.bottom)/2;
    if(pointer){CanityPointerDown(x,y);CanityPointerUp(x,y);}
    else{WindowProc(NULL,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));WindowProc(NULL,WM_LBUTTONUP,0,MAKELPARAM(x,y));}
}
static void menuBank(int which){
    currentState=STATE_MAIN_MENU;MainMenuRefocus((MainMenuAction)which);CK(MainMenuResolve()==(MainMenuAction)which);
    press(VK_RETURN);CK(currentState==STATE_BANK);
}
static void physicalBank(void){
    winW=800;winH=600;InitPixels();
    for(int backend=0;backend<2;backend++){
        reset();menuBank(MENU_CLASSIC);RECT reuse,depart,back,chip;BankReuseRect(&reuse);BankSaveRect(&depart);BankBackRect(&back);
        rectClick(reuse,backend);CK(bankCarryPct==10 && bankRiskPlan==3);
        UiLayoutBegin();UiDrawMenuPages();
        for(int tier=0;tier<4;tier++){
            BankTierRect(tier,&chip);int y=(chip.top+chip.bottom)/2;
            CK(BankTierAt(chip.left,y)==tier&&BankTierAt(chip.right,y)==-1);
            rectClick(chip,backend);CK(bankRiskPlan==tier&&BankSelectedControl()==1);
        }
        rectClick(depart,backend);CK(LoopBankWarn()&&WalletBank()==50000);
        rectClick(back,backend);CK(!LoopBankWarn()&&currentState==STATE_BANK);
        rectClick(depart,backend);rectClick(depart,backend);
        CK(currentState==STATE_PLAYING&&carryGold==25000&&WalletBank()==25000);
    }
    reset();menuBank(MENU_BANK);press('R');press(VK_ESCAPE);menuBank(MENU_BANK);
    CK(bankCarryPct==0&&bankRiskPlan==3);
}
static void bank(void){
 reset();
 /* Put a prior 50% preference through the real serializer/deserializer. */
 SaveGame();CK(g_saveState==1);LoadSettings();int c,r;LoopBankSavedPreferences(&c,&r);CK(c==10 && r==3);
 LoopPrepareBankStart(START_NORMAL,0);CK(bankCarryPct==0 && bankRiskPlan==3);press(VK_RETURN);
 CK(currentState==STATE_PLAYING && WalletBank()==50000 && carryAtRunStart==0);
 reset();LoopBeginBankEdit();press('R');CK(BankCarryAmount()==25000);CK(LoopBankQuoteRefund()==3750);
 press(VK_RETURN);CK(LoopBankWarn()&&!LoopBankWarnChoice());CanityKeyDown(VK_RETURN,1);CK(LoopBankWarn());
 press(VK_RETURN);CK(!LoopBankWarn()&&currentState==STATE_BANK&&WalletBank()==50000);
 press(VK_RETURN);press(VK_RIGHT);press(VK_RETURN);
 CK(currentState==STATE_PLAYING);CK(WalletBank()==25000 && WalletRun()==25000 && carryAtRunStart==25000);
 CK(CurrentRunThreatTier()==3 && WalletPreviewSettle(0,0)==3750);
 CK(g_saveState==1 && SaveTestBlob()->bankGoldSave==25000 && SaveTestBlob()->runPrincipalSave==25000);
 int tier=CurrentRunThreatTier();ResetRunModeFlags();currentState=STATE_MAIN_MENU;LoadSettings();ContinueRun();
 CK(WalletBank()==25000 && carryAtRunStart==25000 && WalletRun()==25000 && CurrentRunThreatTier()==tier);
 /* Refuse replacement: no second withdrawal and the old run is intact. */
 LoopBeginBankEdit();press('R');press(VK_RETURN);press(VK_RIGHT);press(VK_RETURN);
 CK(LoopRunReplacementPending()&&WalletBank()==25000);press(VK_ESCAPE);CK(!LoopRunReplacementPending()&&WalletBank()==25000);
 reset();LoopBeginBankEdit();BankAdjustSlider(0,1);CK(BankCarryAmount()==2500);press(VK_RETURN);
 CK(LoopBankWarn());bankGold=1000;CK(!LoopBankWarn());press(VK_ESCAPE);CK(WalletBank()==1000);
 reset();LoopPrepareBankStart(START_ENDLESS,0);press('R');LoopPrepareBankStart(START_CAMPAIGN,0);
 CK(bankCarryPct==0 && bankRiskPlan==3);LoopPrepareBankStart(START_NORMAL,0);bankGold=100;BankAdjustSlider(0,5);
 press(VK_RETURN);CK(LoopBankWarn()&&WalletBank()==100);press(VK_ESCAPE);press(VK_ESCAPE);
 for(int failure=0;failure<2;failure++){
  reset();LoopBeginBankEdit();press('R');press(VK_RETURN);press(VK_RIGHT);
  breakMap=failure==0;breakSave=failure==1;press(VK_RETURN);breakMap=breakSave=0;
  CK(currentState==STATE_BANK&&WalletBank()==50000&&carryAtRunStart==0&&!runInProgress);
  CK(bankCarryPct==0&&!LoopBankWarn());
 }
 reset();LoopQueueStart(START_TRAINING,0);StartGame();CK(WalletBank()==50000 && carryAtRunStart==0);
 reset();LoopQueueStart(START_DAILY,0);StartGame();CK(WalletBank()==50000 && carryAtRunStart==0);
 reset();LoopBeginBankEdit();bankGold=INT_MAX;bankCarryPct=BANK_CARRY_STEPS-1;CK(BankCarryAmount()==INT_MAX);
 printf("bank: current funds, prior reference, fresh 0G, threshold OR, generation/save rollback, continue, replacement, training/daily checked\n");
}
static void modeQuotes(void){
 for(int stage=0;stage<CAMPAIGN_STAGE_COUNT+8;stage++){
  int mode=stage<CAMPAIGN_STAGE_COUNT ? START_CAMPAIGN : START_ENDLESS;
  reset();bankGold=bankHistMax=3000;LoopPrepareBankStart(mode,mode==START_CAMPAIGN?stage:0);
  BankAdjustSlider(0,10);int quote=LoopBankQuoteRefund(),tier=LoopBankOpeningTier();
  CK(BankCarryAmount()==1500 && quote>0);
  press(VK_RETURN);CK(LoopBankWarn());press(VK_RIGHT);press(VK_RETURN);
  CK(currentState==STATE_PLAYING && WalletRun()==1500 && WalletBank()==1500);
  CK(CurrentRunThreatTier()==tier && WalletPreviewSettle(0,0)==quote);
 }
 reset();menuBank(MENU_CLASSIC);BankAdjustSlider(0,1);
 press(VK_RETURN);CK(LoopBankWarn());bankGold=100;CK(!LoopBankWarn());
 press(VK_RETURN);CK(currentState==STATE_BANK&&WalletBank()==100);
 press(VK_RETURN);CK(currentState==STATE_PLAYING&&WalletBank()==95);
}
static void calibration(void){
 reset();CalibResetRun();currentState=STATE_PLAYING;hiddenIn=0;currentLevel=1;guideMode=0;
 scene=MUSIC_EXPLORE;CalibStart();int notes=CalibNoteCount(),gold=WalletRun();
 CK(calibActive && CalibReadyState()==1 && notes>0);press(VK_ESCAPE);CK(!calibActive && calibCooldown==0 && WalletRun()==gold);
 scene=MUSIC_CHASE;CalibStart();CK(calibActive && scene==MUSIC_EXPLORE && CalibNoteCount()==notes);
 press('Q');CK(CalibReadyState()==2);press(VK_ESCAPE);CK(!calibActive && calibCooldown==30);
 CalibResetRun();guideMode=1;CalibStart();press('E');press(VK_ESCAPE);CK(calibCooldown==3);
 CalibResetRun();guideMode=0;hiddenIn=-1;currentState=STATE_SAFEHOUSE;
 CalibStartAtStation();CalibTick(.01f);CK(calibActive);press(VK_ESCAPE);CK(!calibActive && calibCooldown==0);
 CalibStartAtStation();press('W');CalibTick(.8f);CalibTick(2);press(VK_ESCAPE);CK(!calibActive && calibCooldown==30);
 CK(prepCount>=5 && musicEnds>=5);
}
static void box(int code){
 containerCount=1;memset(&containers[0],0,sizeof containers[0]);containers[0].active=1;
 containers[0].locked=1;containers[0].lockType=LOCK_TYPE_TUNE;containers[0].lockCode=code;
 LockOpenFor(0,LOCK_TYPE_TUNE);
}
static void locks(void){
 reset();currentState=STATE_PLAYING;trainingMode=0;roomTheme.active=0;currentLevel=1;
 g_bindings[ACT_INTERACT]='F';lockActive=1;int priorLevel=currentLevel;press('B');
 CK(lockActive && !guideMode && currentLevel==priorLevel);lockActive=0;
 box(1);press('B');CK(lockActive&&containers[0].locked&&currentLevel==priorLevel);CanityKeyDown('F',1);CK(lockActive);
 CanityKeyUp('F');press('F');CK(!lockActive&&containers[0].locked);
 box(1);press('M');CK(!lockActive);box(1);press(VK_ESCAPE);CK(!lockActive);
 carryGold=INT_MAX-2;int opened=locksOpened;
 box(1+2*8+64);press('W');press('D');CanityMouseWheel(120,0,0);press(VK_UP);press(VK_RIGHT);
 CanityMouseWheel(-120,0,0);press('W');press('W');
 CK(!lockActive && locksOpened==opened+1 && !containers[0].locked && carryGold==INT_MAX);
 CK(pickupMsg && strstr(pickupMsg,"+2")!=NULL);press('W');CK(locksOpened==opened+1);
 roomTheme.active=1;roomTheme.spent=0;roomTheme.theme=HATCH_STORAGE;
 roomPropCount=1;memset(&roomProps[0],0,sizeof roomProps[0]);
 roomProps[0].active=1;roomProps[0].kind=ROOMPROP_LANDMARK_FIRST+HATCH_STORAGE;
 carryGold=32;box(1);containers[0].content=11;CK(RoomThemeVaultChest(0));
 press('W');CK(!lockActive&&!containers[0].locked&&WalletRun()==32&&pickupMsg&&!strcmp(pickupMsg,"UNLOCKED"));
 CK(!containers[0].searched);
 printf("lock: rebound open/close, legacy M, Escape, two keyboard routes, wheel & exact saturated wallet credit\n");
}
int main(void){setvbuf(stdout,NULL,_IONBF,0);bank();physicalBank();modeQuotes();calibration();locks();printf("P5 SAFETY %d checks %d failures\n",checks,failures);return failures?1:0;}
