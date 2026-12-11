#include "game.h"
#include "world_api.h"
#include "loop_api.h"
#include "render.h"
#include "run_stats.h"
#include "daily.h"
#include "achievements.h"
#include "wallet.h"
#include "state.h"
#include "loop_private.h"
#include "run_rewards.h"
#include "ui.h"
#include "save.h"
#include "skills.h"
#include "lang.h"
#include <stdio.h>
#include <string.h>

static int checks, failures, expired_msg, estimate_msg;
#define CHECK(x) do { ++checks; if(!(x)){++failures;fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);} } while(0)
void __real_DrawTextSmallLiteralWin(int x,int y,const char *msg,unsigned color);
void __wrap_DrawTextSmallLiteralWin(int x,int y,const char *msg,unsigned color){
    expired_msg|=msg && strstr(msg,"DAILY REWARD EXPIRED")!=NULL;
    estimate_msg|=msg && strstr(msg,"EST.")!=NULL;
    __real_DrawTextSmallLiteralWin(x,y,msg,color);
}

static void fixture(int goal,int target){
    ResetRunModeFlags();
    DailyResetProfile();
    int a[7+DQ_COUNT]={0};
    a[0]=goal;a[1]=target;a[5]=(int)DailySeedToday();
    DailyLoadFrom(a);
    dailyMode=1;
    dailySeed=a[5];
    currentState=STATE_PLAYING;
    currentLevel=2;
    runInProgress=1;
    bankGold=850;bankHistMax=1000;carryAtRunStart=150;carryGold=3150;
}

static void check_extract(int damaged){
    fixture(DQ_NOHIT,2);
    DailyObserve(DQ_NOHIT,1);
    floorsNoSanityLoss=1;
    floorTookDamage=tookDamage=damaged;
    RunExitChoiceOpen();exitChoiceT=.26f;RunExitChoiceKey('2');
    CHECK(exitChoiceConfirm && currentState==STATE_PLAYING && DailyCurrent()==1);
    int quote=BankPreviewGain(1);
    exitChoiceT=.60f;RunExitChoiceKey('2');
    CHECK(currentState==STATE_GAMEOVER && !runInProgress && !SaveHasPendingRun());
    CHECK(DailyCurrent()==(damaged?1:2) && DailyDone()==!damaged);
    CHECK(WalletBank()==850+quote+(damaged?0:400));
    int balance=WalletBank();
    RunExitChoiceKey('2');
    CHECK(WalletBank()==balance);
    DailyResetProfile();
    (void)LoadSettings();
    CHECK(DailyGoalId()==DQ_NOHIT && DailyCurrent()==(damaged?1:2) && DailyDone()==!damaged);
    CHECK(WalletBank()==balance);
}

static void check_expired(void){
    fixture(DQ_ESCAPE,1);
    RunExitChoiceOpen();exitChoiceT=.26f;RunExitChoiceKey('2');
    CHECK(exitChoiceConfirm && DailyCanProgress());
    expired_msg=estimate_msg=0;RenderFrame();
    CHECK(!expired_msg && estimate_msg);
    /* Use the production date-change generator without changing Windows time.
       The old in-flight run remains latched to its previous date. */
    DailyGenerateForDate((unsigned)dailySeed==20261216u?20261217u:20261216u);
    CHECK(!DailyCanProgress());
    expired_msg=estimate_msg=0;RenderFrame();
    CHECK(expired_msg && estimate_msg);
    exitChoiceT=.60f;RunExitChoiceKey(VK_SPACE);
    CHECK(exitChoiceOpen && !exitChoiceConfirm && runInProgress);
}

static void check_replay_tip(void){
    fixture(DQ_ESCAPE,1);
    int completed[7+DQ_COUNT];
    DailySaveTo(completed);
    completed[2]=completed[1];completed[3]=1;completed[6]=dailySeed;
    /* Model a legitimately completed day restored from its regular profile. */
    DailyLoadFrom(completed);
    CHECK(DailyDone());
    g_lang=LANG_EN;
    runInProgress=0;currentState=STATE_MAIN_MENU;
    LoopQueueStart(START_DAILY,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    CHECK(dailyMode && DailyDone());
    CHECK(pickupMsg && pickupMsgTimer>0 && strstr(pickupMsg,"COMPLETE / REPLAY") &&
          strstr(pickupMsg,DailyModTextEn()) && strstr(pickupMsg,DailyRestrictTextEn()));
}
int main(void){
    if(!getenv("CANITY_DATA_DIR"))return 2;
    srand(1234);InitPixels();InitAchievements();
    for(int i=0;i<ACH_COUNT;i++)g_achievements[i].unlocked=1;
    check_extract(1);
    check_extract(0);
    check_expired();
    check_replay_tip();
    g_lang=LANG_EN;
    CHECK(strstr(SkillDisplayDescription(SK_DECOY),"Not available in Daily or B-17."));
    CHECK(strstr(SkillDisplayDescription(SK_METAB),"passive loss is 2.5x."));
    g_lang=LANG_ZH;
    CHECK(strstr(SkillDisplayDescription(SK_DECOY),"每日挑战和 B-17 不可用"));
    CHECK(strstr(SkillDisplayDescription(SK_METAB),"理智损失变为2.5倍"));
    printf("Daily extraction regression: %d/%d passed\n",checks-failures,checks);
    return failures?1:0;
}
