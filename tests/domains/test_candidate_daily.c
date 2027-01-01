/* Native gameplay tests; called from normal world suite. No account required. */
#include "../test_common.h"
#include "daily_candidate.h"
#include "plan20_ledger.h"
#include "run_rewards.h"
#include "run_stats.h"
#include "player_api.h"
#include "relics.h"
#include "protocol.h"
#include "loop_private.h"
#include "player_tick.h"
#include "lang.h"
#include <limits.h>

static void TestDailySprintRestriction(void) {
    const int seeds[]={20261209,20261201,20261206,20261209};
    const int oldForward=g_bindings[ACT_MOVE_FWD],oldSprint=g_bindings[ACT_SPRINT];
    g_bindings[ACT_MOVE_FWD]='W';g_bindings[ACT_SPRINT]=VK_LSHIFT;
    for(int i=0;i<4;i++){
        LoopQueueStart(i==3?START_NORMAL:START_DAILY,0);StartFreshTestRun();
        dailySeed=seeds[i]; /* Silent Departure, Vault Runner, Archive Courier, and Classic */
        const int restricted=i<2;
        CHECK(DailyForbidSprint()==restricted,"Sprint test uses the intended latched daily rule");
        keys['W']=keys[VK_LSHIFT]=1;
        const float before=stamina=StaminaMax();
        PlayerFrameInput frame=PlayerPrepareMovement(.10f);
        CHECK(frame.moving && frame.forward==1,"no-sprint rule still permits walking");
        CHECK(sprinting==!restricted,"sprint depends on the active rule, not the calendar alone");
        CHECK(restricted?stamina==before:stamina<before,"daily sprint restriction also prevents sprint resource effects");
    }
    LoopClearInputEdges();
    g_bindings[ACT_MOVE_FWD]=oldForward;g_bindings[ACT_SPRINT]=oldSprint;
}

static void TestDailyNoHitExtraction(void) {
    int savedDaily[7+DQ_COUNT],oldBank=bankGold,oldPeak=bankHistMax;
    Achievement oldAchievements[ACH_COUNT];
    DailySaveTo(savedDaily);
    memcpy(oldAchievements,g_achievements,sizeof oldAchievements);

    daily_case(DQ_NOHIT,2);
    LoopQueueStart(START_DAILY,0);StartFreshTestRun();
    for(int i=0;i<ACH_COUNT;i++)g_achievements[i].unlocked=1;
    flashTime=0;breakerOpen=1;posX=exitX;posY=exitY;WardenReset();
    for(int i=0;i<MON_HUNTER_MAX;i++)monHunters[i].active=0;
    for(int i=0;i<LIGHTBEAST_MAX;i++)lightBeasts[i].active=0;
    LoopClearInputEdges();Update(.008f);
    CHECK(exitChoiceOpen && DailyCurrent()==0,"ready F1 exit grants no premature daily credit");
    exitChoiceT=.25f;RunExitChoiceKey('2');exitChoiceT=.60f;RunExitChoiceKey('2');
    CHECK(currentState==STATE_GAMEOVER && DailyCurrent()==1 && !DailyDone(),
          "confirmed clean F1 extraction records partial daily progress without reward");
    DailyResetProfile();
    (void)LoadSettings();
    CHECK(g_saveError==0 && !SaveHasPendingRun() && DailyGoalId()==DQ_NOHIT &&
          DailyCurrent()==1 && !DailyDone(),
          "cold profile retains partial daily progress and the run stays ended");

    for(int damaged=0;damaged<2;damaged++){
        daily_case(DQ_NOHIT,2);
        LoopQueueStart(START_DAILY,0);StartFreshTestRun();
        for(int i=0;i<ACH_COUNT;i++)g_achievements[i].unlocked=1;
        bankGold=850;bankHistMax=1000;carryAtRunStart=150;carryGold=3150;
        CHECK(DailyCanProgress() && DailyGoalId()==DQ_NOHIT && DailyGoalParam()==2,
              "fixture starts the selected two-floor daily");
        finish_floor();
        CHECK(currentLevel==2 && DailyCurrent()==1 && !DailyDone(),
              "advancing through clean F1 records first consecutive no-hit floor");
        if(currentState==STATE_SKILL_PICK)CloseSkillPick();
        currentState=STATE_PLAYING;flashTime=0;exitChoiceOpen=exitGoDeeper=0;breakerOpen=1;
        posX=exitX;posY=exitY;sanity=SanityMax();WardenReset();
        for(int i=0;i<MON_HUNTER_MAX;i++)monHunters[i].active=0;
        for(int i=0;i<LIGHTBEAST_MAX;i++)lightBeasts[i].active=0;
        LoopClearInputEdges();Update(.008f);
        CHECK(exitChoiceOpen,"F2 opens the normal extraction menu");
        tookDamage=floorTookDamage=damaged;
        int bankBefore=WalletBank(),quote=BankPreviewGain(1),peak=bankHistMax;
        bankHistMax=bankBefore+400;
        CHECK(BankPreviewGain(1)<quote,"bank fixture detects settlement being affected by a premature daily award");
        bankHistMax=peak;
        exitChoiceT=.25f;RunExitChoiceKey('2');
        CHECK(exitChoiceConfirm && DailyCurrent()==1 && WalletBank()==bankBefore,"merely opening the confirmation grants no daily credit");
        exitChoiceT=.25f;RunExitChoiceKey(VK_SPACE);
        CHECK(exitChoiceOpen && !exitChoiceConfirm && DailyCurrent()==1 && WalletBank()==bankBefore,"canceling the confirmation grants no daily credit");
        exitChoiceT=.25f;RunExitChoiceKey('2');exitChoiceT=.60f;RunExitChoiceKey('2');
        CHECK(currentState==STATE_GAMEOVER && !exitChoiceOpen && DailyCurrent()==(damaged?1:2) &&
              DailyDone()==!damaged,"confirmed extraction counts only a clean floor");
        CHECK(lastRunKept==quote && WalletBank()==bankBefore+quote+(damaged?0:CanityRules256Active()?250:400),
              "no-hit daily award lands once after the existing extraction payout");
        int settled=WalletBank();RunExitChoiceKey('2');
        CHECK(WalletBank()==settled,"another confirm cannot pay again");
    }
    DailyLoadFrom(savedDaily);bankGold=oldBank;bankHistMax=oldPeak;
    memcpy(g_achievements,oldAchievements,sizeof oldAchievements);
}

static void TestDailyClaimBoundaries(void) {
    DailyResetProfile();ResetRunModeFlags();dailyMode=1;
    currentState=STATE_MAIN_MENU;runInProgress=0;SaveTestClearReadOnly();
    bankGold=bankHistMax=0;
    const unsigned dates[]={20261205,20261206,20261205,20261206,20261207};
    const int legacy[]={400,800,800,800,1500},current[]={250,500,500,500,750};
    const int *balances=CanityRules256Active()?current:legacy;
    const int streaks[]={1,2,2,2,3};
    for (unsigned i=0;i<sizeof dates/sizeof dates[0];i++) {
        dailySeed=(int)dates[i];DailyGenerateForDate(dates[i]);DailySetProgress(DailyGoalParam());
        int wire[7+DQ_COUNT];DailySaveTo(wire);
        CHECK(DailyDone() && WalletBank()==balances[i] && DailyStreak()==streaks[i] &&
              (unsigned)wire[6]==(i==2?dates[1]:dates[i]),
              "calendar rollback and return cannot repay a day or corrupt the real streak");
    }
    DailyResetProfile();dailySeed=(int)DailySeedToday();DailyGenerateForDate((unsigned)dailySeed);
    bankGold=bankHistMax=INT_MAX-10;EconomyLedgerBegin(bankGold);
    static SaveBlob future,ignored;
    future.magic=SAVE_MAGIC;future.version=SAVE_VERSION+1;
    CHECK(!SaveTestDeserialize(&future,sizeof future,&ignored),"newer profile triggers real write protection");
    DailySetProgress(DailyGoalParam());
    P20LedgerState counters;EconomyStateExport(&counters);
    CHECK(g_saveState==2 && WalletBank()==INT_MAX-10 && bankHistMax==INT_MAX-10 &&
          counters.bankSpent==0,"rejected capped payout restores exact bank, peak and spend ledger");
    SaveTestClearReadOnly();DailyResetProfile();DailyGenerateForDate((unsigned)dailySeed);
    g_lang=LANG_EN;DailySetProgress(DailyGoalParam());
    CHECK(g_saveState==1 && WalletBank()==INT_MAX && pickupMsg && strstr(pickupMsg,"+10 GOLD"),
          "successful capped payout displays the actual credit");
    bankGold=bankHistMax=0;DailyResetProfile();ResetRunModeFlags();EconomyLedgerBegin(0);
}

void TestCandidateDaily(void) {
    const unsigned fixture=20261206u;
    DailyCandidateWire a,b,want; unsigned next; int ma,lo,si;
    CHECK(sizeof(DailyCandidateWire)==72,"daily wire has fixed 72-byte ABI");
    CHECK(DailyCandidateKey(fixture,DAILY_DOMAIN_MAP,1,0)==0x4a93e5f5u,"map key golden");
    CHECK(DailyCandidateKey(fixture,DAILY_DOMAIN_DRAFT,0,0)==0x76ed060fu,"draft key golden");
    dailyMode=1; dailySeed=(int)fixture; currentState=STATE_PLAYING; DailyCandidateBegin(fixture);
    CHECK(DailyCandidateDraftNext()==0x13bd2e39u,"xorshift golden first deal");
    DailyCandidateSeedFloor(1,0);DailyCandidateCapture(&a);
    CHECK(DailyCandidateValidate(&a),"fresh seeded state validates");
    DailyCandidateMapRandom();DailyCandidateSimRandom();DailyCandidateLootRandom();
    DailyCandidateCapture(&b);CHECK(a.draft==b.draft && a.map!=b.map && a.sim!=b.sim && a.loot!=b.loot,"independent streams");
    DailyCandidateSeedFloor(1,1);DailyCandidateCapture(&b);
    CHECK(b.map!=a.map && b.rebuild==1 && b.draft==a.draft,"rebuild salt, unchanged draft");
    DailyCandidateRestore(&a);
    ma=DailyCandidateMapRandom();lo=DailyCandidateLootRandom();si=DailyCandidateSimRandom();next=DailyCandidateDraftNext();
    DailyCandidateRestore(&a);
    for(int i=0;i<299;i++)(void)rand();
    CHECK(ma==DailyCandidateMapRandom() && lo==DailyCandidateLootRandom() && si==DailyCandidateSimRandom() && next==DailyCandidateDraftNext(),"restored streams ignore cosmetic CRT draws");
    b=a;b.day=20260230;CHECK(!DailyCandidateValidate(&b),"invalid day rejected");
    b=a;b.draft=0;CHECK(!DailyCandidateValidate(&b),"zero daily stream rejected");
    b=a;b.rules=99;CHECK(!DailyCandidateValidate(&b),"unknown ruleset rejected");

    /* Real GenerateLevel/StartGame/RewardSchedule, not copied formulas. */
    unsigned mapHash[2]={0},boxHash[2]={0};int cards[2][3];
    for (int pass=0;pass<2;pass++){
        srand(pass?923:11); RunRngSeed(pass?98765:2);
        LoopQueueStart(START_DAILY,0); StartFreshTestRun();
        CHECK(dailyMode && dailySeed==(int)DailySeedToday(),"new daily latches date");
        currentLevel=6;
        /* Poison reused slots on one pass, including days without a mimic. */
        if(pass)for(int i=0;i<MAX_CONTAINERS;i++){
            containers[i].mimicHost=i%2;
            containers[i].mimicShell=1-i%2;
        }
        for(int i=0;i<(pass?59:3);i++)(void)rand();
        GenerateLevel();
        unsigned h=2166136261u;
        for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++) h=(h^(unsigned)worldMap[y][x])*16777619u;
        mapHash[pass]=h;h=2166136261u;
        for(int i=0;i<containerCount;i++) {
            const Container *c=&containers[i];
            CHECK(!c->mimicShell,"new floor cannot inherit a mimic loot shell");
            h=(h^(unsigned)c->mimicHost)*16777619u;
            h=(h^(unsigned)(c->x*2))*16777619u;h=(h^(unsigned)(c->y*2))*16777619u;
            h=(h^(unsigned)(c->content+1))*16777619u;h=(h^(unsigned)c->lockCode)*16777619u;
        }
        boxHash[pass]=h;
        for(int i=0;i<(pass?81:2);i++)(void)DailyCandidateLootRandom();
        RewardScheduleForLevel(6); DailyCandidateCapture(&a);
        memcpy(cards[pass],a.options,sizeof cards[pass]);
        CHECK(a.open && a.kind==1 && a.round==1 && a.total==2 && a.chained && DailyCandidateValidate(&a),"real F6 relic-then-card modal");
    }
    CHECK(mapHash[0]==mapHash[1],"same-day map after unrelated prior state");
    CHECK(boxHash[0]==boxHash[1],"same-day generated box positions, contents and lock codes");
    CHECK(!memcmp(cards[0],cards[1],sizeof cards[0]),"same offers despite different cosmetic and loot histories");
    want=a; currentState=STATE_PLAYING;RewardResetPending();DailyCandidateRestore(&want); DailyCandidateCapture(&b);
    CHECK(!memcmp(&want,&b,sizeof b),"wire resumes exact in-progress draft including selection");
    /* Full v47 disk round-trip, not just the struct copy above. */
    SaveGame();CHECK(g_saveState==1,"native F6 pending saved to isolated profile");
    currentState=STATE_MAIN_MENU;runInProgress=0;DailyCandidateBegin(20261204u);RewardResetPending();
    CHECK(LoadSettings(),"v47 pending-reward file accepted");ContinueRun();DailyCandidateCapture(&b);
    CHECK(!b.open && b.draft==want.draft && b.sim==want.sim && b.run==want.run && b.loot==want.loot &&
          currentState==STATE_PLAYING,"retired disk draft resumes without a modal or reroll");
    /* Exercise the legacy decoder independently of the retired play route. */
    DailyCandidateRestore(&want);DailyCandidateCapture(&b);
    CHECK(!memcmp(&want,&b,sizeof b) && currentState==STATE_SKILL_PICK,"legacy wire preserves original selection");
    b=a; b.options[1]=b.options[0];CHECK(!DailyCandidateValidate(&b),"duplicate pending ID rejected");
    b=a;b.round=2;CHECK(!DailyCandidateValidate(&b),"impossible chained state rejected");
    b=a;b.selection=4;CHECK(!DailyCandidateValidate(&b),"invalid selected slot rejected");

    int t=relicTotal;CloseSkillPick();DailyCandidateCapture(&b);
    CHECK(relicTotal==t+1 && b.open && !b.kind && b.round==2 && b.total==2 && !b.chained,"restored first choice grants once and opens second");
    currentState=STATE_MAIN_MENU;runInProgress=0;RewardResetPending();
    CHECK(LoadSettings(),"first choice saved together with second pending offer");ContinueRun();
    DailyCandidateCapture(&a); CHECK(!a.open && a.draft==b.draft && relicTotal==t+1,"reload retires second offer but keeps relic");
    DailyCandidateRestore(&b);
    CloseSkillPick();int count=runSkillCount;
    currentState=STATE_MAIN_MENU;runInProgress=0;CHECK(LoadSettings(),"completed draft persisted");ContinueRun();
    CloseSkillPick();runInProgress=0;
    CHECK(currentState==STATE_PLAYING && relicTotal==t+1 && runSkillCount==count,"redundant confirm cannot grant twice");
    battery=(float)BatteryMax();sanity=SanityMax();stamina=StaminaMax();bottles=RunItemCap(1);carryGold=0;
    DailyCandidateCapture(&a);
    CHECK(!RewardCandidateUsable(IR_BATTERYPACK) && !RewardCandidateUsable(IR_FIELDREPAIR) && !RewardCandidateUsable(IR_NERVESHOT) && !RewardCandidateUsable(IR_OILCAN),"capped recovery and penalty-only cards excluded");
    breakerOpen=0;fusesNeeded=3;
    CHECK(RewardCandidateUsable(IR_PACKRAT) && RewardCandidateUsable(IR_LIGHTFUSE),"mixed rewards and relevant fuse discounts remain eligible");
    carryGold=INT_MAX; CHECK(!RewardCandidateUsable(IR_PACKRAT) && !RewardCandidateUsable(IR_SHARDBAG),"both mixed components saturated");
    stamina-=1; CHECK(RewardCandidateUsable(IR_OILCAN),"remaining mixed benefit eligible");
    battery-=1; sanity-=1;
    CHECK(RewardCandidateUsable(IR_FIELDREPAIR) && RewardCandidateUsable(IR_NERVESHOT),"uncapped positive tradeoff eligible");
    memset(monHunters,0,sizeof monHunters);memset(lightBeasts,0,sizeof lightBeasts);
    memset(leeches,0,sizeof leeches);
    CHECK(RewardCandidateUsable(IR_TIMESTOP) && RewardCandidateUsable(IR_STATICFIELD) && RewardCandidateUsable(IR_MISDIRECT),
          "chargeable ultimates can be acquired before targets appear");
    DailyCandidateCapture(&b);CHECK(a.draft==b.draft && a.sim==b.sim && a.loot==b.loot && a.run==b.run,"previews consume no RNG");
    RunSkillsReset();ultUsed=0;sanity=25;
    skillPickOptions[0]=IR_STATICFIELD;skillPickOptions[1]=skillPickOptions[2]=-1;
    currentLevel=6;skillPickSel=0;pickMode=0;prevState=STATE_PLAYING;currentState=STATE_SKILL_PICK;
    CloseSkillPick();
    CHECK(runUltimate==IR_STATICFIELD && !ultUsed && sanity==25,"picking the card arms rather than activates the ultimate");
    CHECK(!RewardTriggerUltimate() && !ultUsed && sanity==25,"no target cannot consume the ultimate");
    Hunter0()->active=1;Hunter0()->stun=10;
    lightBeasts[1].active=1;lightBeasts[1].stun=0;
    leeches[0].active=leeches[1].active=1;leeches[0].repelTimer=12;leeches[1].repelTimer=0;
    CHECK(RewardTriggerUltimate() && ultUsed,"one explicit activation applies the armed ultimate");
    CHECK(Hunter0()->stun==10 && lightBeasts[1].stun==6 && leeches[0].repelTimer==12 && leeches[1].repelTimer==6,
          "mixed-length control never shortens existing stun or repel");
    CHECK(!RewardTriggerUltimate(),"a spent ultimate cannot activate twice");
    breakerOpen=0;fusesHeld=fusesNeeded=3;
    CHECK(!RewardCandidateUsable(IR_LUCKYFUSE),"extra floor-only fuse without demand excluded");
    fusesHeld=2;CHECK(RewardCandidateUsable(IR_LUCKYFUSE),"needed fuse eligible");
    runSkillMask=0xffffffffu; currentState=STATE_PLAYING;OpenSkillPick();DailyCandidateCapture(&b);
    CHECK(!b.open && b.draft==a.draft,"empty deck skips without reroll or charge");
    DailyCandidateBegin(0);dailyMode=0;
    int oldLang=g_lang;int savedDaily[7+DQ_COUNT];
    DailySaveTo(savedDaily);daily_case(DQ_NOHIT,3);
    for(int lang=LANG_EN;lang<=LANG_ZH;lang++){
        g_lang=lang;LoopQueueStart(START_DAILY,0);StartFreshTestRun();
        const char* goal=lang==LANG_ZH?DailyGoalTextZh():DailyGoalTextEn();
        const char* mod=lang==LANG_ZH?DailyModTextZh():DailyModTextEn();
        const char* res=lang==LANG_ZH?DailyRestrictTextZh():DailyRestrictTextEn();
        CHECK(pickupMsg && pickupMsgTimer>0 && strstr(pickupMsg,goal) &&
              strstr(pickupMsg,mod) && strstr(pickupMsg,res),"daily opening explains this locale's goal, modifier and restriction");
        /* Declining replacement must preserve this run's HUD. */
        const char* previous=pickupMsg;float timer=pickupMsgTimer;
        LoopQueueStart(START_NORMAL,0);StartGame();
        CHECK(LoopRunReplacementPending(),"active daily requires confirmation");
        LoopResolveRunReplacement(0);
        CHECK(pickupMsg==previous && pickupMsgTimer==timer,"cancel retains current daily toast");
        LoopQueueStart(START_NORMAL,0);StartFreshTestRun();
        CHECK(!dailyMode && !pickupMsg && pickupMsgTimer==0,"accepted classic does not inherit daily instructions");
    }
    pickupMsg="PREVIOUS PICKUP";pickupMsgTimer=1.5f;
    LoopQueueStart(START_TRAINING,0);StartFreshTestRun();
    CHECK(trainingMode && !pickupMsg && pickupMsgTimer==0,"training does not inherit another run's pickup");
    TestDailySprintRestriction();
    TestDailyNoHitExtraction();
    TestDailyClaimBoundaries();
    DailyLoadFrom(savedDaily);g_lang=oldLang;
    LoopQueueStart(START_NORMAL,0);StartFreshTestRun();
}
