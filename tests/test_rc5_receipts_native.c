/* Isolated real Win32 receipt persistence. Calendar inputs inject dated production
 * scenarios; no OS clock or actual user slot is altered. */
#include "game.h"
#include "save.h"
#include "daily.h"
#include "config_256.h"
#include "system_256.h"
#include "world_api.h"
#include "state.h"
#include "wallet.h"
#include "loop_api.h"
#include "protocol.h"
#include "plat.h"
#include "loop_private.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int checks,fail;
#define CK(c,msg) do{checks++;if(!(c)){fail++;printf("FAIL line %d: %s (bank=%d daily=%u)\n",__LINE__,msg,bankGold,(unsigned)dailySeed);}}while(0)
static void date(unsigned day){
 ResetRunModeFlags();
 currentState=STATE_GAMEOVER;dailyMode=1;dailySeed=(int)day;runInProgress=0;gameWon=1;
 DailyGenerateForDate(day);currentLevel=Sys256RunLastFloor();
}
static HANDLE lock(char *path){
 HANDLE h=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
 CK(h!=INVALID_HANDLE_VALUE,"hold real native save against replacement");return h;
}
static void fault_receipts(void){
 char path[MAX_PATH];SavePathForSlot(0,g_saveSlot,path,sizeof path);
 const unsigned today=20261228u,next=20261229u;
 bankGold=1234;bankHistMax=1234;SaveGame();CK(g_saveState==1,"establish profile");
 date(today);
 HANDLE h=lock(path);if(h==INVALID_HANDLE_VALUE)return;
 int before=bankGold,peak=bankHistMax;
 DailySetProgress(DailyGoalParam());
 CK(g_saveState==2 && bankGold==before && bankHistMax==peak && !DailyDone(),"failed primary write returns funds, peak and completion receipt");
 CloseHandle(h);
 DailyMarkDone();CK(g_saveState==1 && bankGold==before+250 && DailyDone(),"retry primary after lock; grant exactly 250");
 before=bankGold;peak=bankHistMax;
 h=lock(path);if(h==INVALID_HANDLE_VALUE)return;
 CK(SaveAwardDailyClear()==0 && g_saveState==2 && bankGold==before && bankHistMax==peak && !SaveHasDailyClear(today),"failed completion write restores wallet, peak and receipt");
 CloseHandle(h);
 CK(SaveAwardDailyClear()==250 && g_saveState==1 && bankGold==before+250 && SaveHasDailyClear(today),"successful clear retry grants 100+150 exactly");
 before=bankGold;CK(SaveAwardDailyClear()==0 && bankGold==before,"same clear denied");
 ResetRunModeFlags();currentState=STATE_MAIN_MENU;LoadSettings();
 CK(bankGold==before && SaveHasDailyClear(today),"cold file reopens both successful awards");
 date(today-1u);
 DailySetProgress(DailyGoalParam());
 CK(SaveAwardDailyClear()==0 && bankGold==before,"paid newer day blocks both paths after clock rollback");
 date(next);
 CK(SaveAwardDailyClear()==100 && bankGold==before+100,"next day allows new receipt");
 before=bankGold;
 DailySetProgress(DailyGoalParam());
 CK(DailyDone() && bankGold==before+400,"clear-first same date awards remaining 250+150");
 before=bankGold;
 date(today);
 DailySetProgress(DailyGoalParam());
 CK(SaveAwardDailyClear()==0 && bankGold==before,"prior paid day remains closed after next date");
}
/* A clear-only newer date and a primary-only newer date need cross-receipt protection,
   not merely a monotonic counter inside each reward item. */
static void cross_receipts(void){
 const unsigned d=20270102u;
 date(d);int before=bankGold;
 DailySetProgress(DailyGoalParam());CK(bankGold==before+250,"newer day primary-only");
 before=bankGold;ResetRunModeFlags();currentState=STATE_MAIN_MENU;LoadSettings();
 CK(bankGold==before,"primary-only newer date remains committed after restart");
 date(d-1u);DailySetProgress(DailyGoalParam());
 CK(SaveAwardDailyClear()==0 && bankGold==before,"clock rollback must not open older unpaid clear and false 150 bonus");
 date(20270105u);before=bankGold;
 CK(SaveAwardDailyClear()==100 && bankGold==before+100,"newer clear-only");
 before=bankGold;ResetRunModeFlags();currentState=STATE_MAIN_MENU;LoadSettings();
 CK(bankGold==before,"clear-only newer date remains committed after restart");
 date(20270104u);DailySetProgress(DailyGoalParam());
 CK(bankGold==before && SaveAwardDailyClear()==0,"clock rollback must not open older unpaid primary");
}
int main(void){
 LoadSettings();CanitySetRuleVersion(CANITY_RULES_256_RC1);
 fault_receipts();cross_receipts();
 printf("daily receipt actual file fault/rollback: %d checks, %d failures\n",checks,fail);
 return !!fail;
}
