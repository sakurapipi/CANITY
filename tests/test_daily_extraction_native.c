#include "config_256.h"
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
#include "run_economy.h"
#include "event_runtime.h"
#include "skills.h"
#include "player_tick.h"
#include "lockbox.h"
#include "control_effect.h"
#include "lang.h"
#include "economy.h"
#include "present_api.h"
#include "shop.h"
#include "item_effects.h"
#include "tactical_tools.h"
#include "upgrade_run.h"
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
    CHECK(WalletBank()==850+quote+(damaged?0:CanityRules256Active()?250:400));
    int balance=WalletBank();
    RunExitChoiceKey('2');
    CHECK(WalletBank()==balance);
    DailyResetProfile();
    (void)LoadSettings();
    CHECK(DailyGoalId()==DQ_NOHIT && DailyCurrent()==(damaged?1:2) && DailyDone()==!damaged);
    CHECK(WalletBank()==balance);
}

static void check_expired(void){
    /* The receipt below intentionally asserts English labels after a cold reload. */
    LangSetPreference(LANG_EN);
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
static void check_daily_gold_scope(void){
    const int days[]={20261216,20261201,20261210};
    const int rules[]={DM_NORMAL,DM_RICH,DM_GREED};
    int reward[3];
    currentLevel=2;containerCount=0;
    EventClearFloor();
    for(int i=0;i<3;i++){
        dailyMode=1;dailySeed=days[i];DailyGenerateForDate((unsigned)dailySeed);
        CHECK(DailyModId()==rules[i]);
        carryGold=0;modShardMul=DailyGoldMul();
        RunEconomyRestore(currentLevel,0,0);
        RunEconomyFloorGold();
        reward[i]=WalletRun();
    }
    CHECK(reward[0]>0 && reward[0]==reward[1]);
    CHECK(reward[2]>reward[0]);
}
static void move_for(int frames){
    for(int i=0;i<frames;i++){
        const float dt=.052f;
        PlayerFrameInput in=PlayerPrepareMovement(dt);
        PlayerApplyMovement(dt,&in);
    }
}

static void check_silent_land_wall(void){
    dailyMode=0;currentState=STATE_PLAYING;trainingMode=0;hiddenIn=-1;
    lockActive=holdingNow=cranking=0;jumperControlT=0;ControlReset();
    for(int y=8;y<=12;y++)for(int x=8;x<=12;x++)worldMap[y][x]=0;
    roomPropCount=0;worldMap[10][11]=1;posX=10.75f;posY=10.5f;dirX=1;dirY=0;
    g_bindings[ACT_MOVE_FWD]='W';g_bindings[ACT_SPRINT]=VK_LSHIFT;
    memset(keys,0,sizeof keys);PlayerResetSprintGrace();ghostStillT=0;
    skillRank[SK_GHOST_LAND]=1;stamina=100;
    move_for(60);
    CHECK(ghostStillT>=3);
    keys['W']=keys[VK_LSHIFT]=1;
    float x=posX;
    move_for(60);
    CHECK(posX==x && ghostStillT>=3 && PlayerQuietStepTime()==0);
    dirX=-1;stamina=StaminaMax();
    move_for(1);
    CHECK(posX<x && ghostStillT==0 && PlayerQuietStepTime()>=2.99f);
    memset(keys,0,sizeof keys);
}

static void check_training_recovery(void){
    LoopQueueStart(START_TRAINING,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    CHECK(trainingMode && !guideMode && hideSpotCount>=2);
    posX=hideSpots[1].x-.65f;posY=hideSpots[1].y;
    dirX=1;dirY=0;hiddenIn=-1;flashTime=0;
    flashlightOn=1;battery=55;
    g_bindings[ACT_INTERACT]='E';
    LoopClearInputEdges();keyPressed['E']=1;
    Update(1.f/120);
    CHECK(hiddenIn==1);
    keyPressed['E']=0;
    float before=battery;
    for(int i=0;i<361;i++)Update(1.f/120);
    CHECK(hiddenIn==1 && battery>before+5.9f);
    printf("Training recovery: %.3f -> %.3f\n",(double)before,(double)battery);
}
static void check_bank_consent_and_bar_gain(void){
    ResetRunModeFlags();
    currentState=STATE_MAIN_MENU;bankGold=5700;LoopBankRestoreReference(10,0);
    SaveGame();CHECK(g_saveState==1);
    LoopBeginBankEdit();CHECK(bankCarryPct==0 && bankRiskPlan==0);
    CanityKeyDown('R',0);CanityKeyUp('R');CHECK(bankCarryPct==10 && bankRiskPlan==0);
    CanityKeyDown(VK_RIGHT,0);CanityKeyUp(VK_RIGHT);int draft=bankCarryPct;
    CHECK(draft>10 && currentState==STATE_BANK);
    CanityKeyDown(VK_ESCAPE,0);CanityKeyUp(VK_ESCAPE);
    CHECK(currentState==STATE_MAIN_MENU && !bankCarryPct && bankRiskPlan==0);
    LoadSettings();CHECK(!bankCarryPct && bankRiskPlan==0);
    LoopBeginBankEdit();CanityKeyDown('R',0);CanityKeyUp('R');
    CanityKeyDown(VK_RIGHT,0);CanityKeyUp(VK_RIGHT);LoopConfirmBankEdit();
    CHECK(LoopBankWarn() && currentState==STATE_BANK && bankCarryPct==draft && WalletBank()==5700);
    for(int i=0;i<2;i++){CanityKeyDown(VK_ESCAPE,0);CanityKeyUp(VK_ESCAPE);}
    LoadSettings();int saved,policy;LoopBankSavedPreferences(&saved,&policy);
    CHECK(currentState==STATE_MAIN_MENU && !bankCarryPct && saved==10 && policy==0 && WalletBank()==5700);

    CHECK(strstr(RunUpgDesc(RUN_UPG_MINIMAP),"6 different walked cells"));
    RunUpgSetLevel(RUN_UPG_MINIMAP,0);
    CHECK(RunUpgMapDrainPct()==0);
    RunUpgSetLevel(RUN_UPG_MINIMAP,1);
    CHECK(RunUpgMapDrainPct()==0);
    RunUpgSetLevel(RUN_UPG_MINIMAP,0);
}
static void check_beacon_shop_discount(void){
    /* A training session intentionally grants 99 of each item. Merely
       clearing mode flags is not a normal start and leaves the bag full.
       Enter an actual new classic run before sampling RC stock. */
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;
    LoopQueueStart(START_NORMAL,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    CHECK(currentState==STATE_PLAYING && !trainingMode && !dailyMode && CanityRules256Active());
    CHECK(phaseBeacons==0 && hideSpotCount>0 && hideSpots[0].active && !hideSpots[0].broken);
    if(currentState!=STATE_PLAYING || !hideSpotCount)return;
    /* Controlled stance at a real generated hide spot; all stock rolls
       and debits below use the game's normal shop API, not injected rows. */
    posX=hideSpots[0].x;posY=hideSpots[0].y;hiddenIn=0;playerInSafe=1;
    CHECK(ShopCanOpen());
    int beacons=0,rows[SHOP_OFFERS]={0},paid=0;
    unsigned seed=0x8b9a23c1u;
    for(int draw=0;draw<379;draw++){
        int floor=draw<32?2:3+(draw-32)%6;
        currentLevel=floor;seed=seed*1664525u+1013904223u;srand(seed);
        carryGold=1200;phaseBeacons=0;
        flares=bottles=smokeBombs=gluePots=echoBolts=decoys=0;
        memset(tactical.inventory,0,sizeof tactical.inventory);
        battery=(float)BatteryMax()-10;sanity=SanityMax()-10;
        SafeLevelReset();ShopOpen(floor);
        ShopStockSnapshot stock;ShopCaptureStock(&stock);
        CHECK(stock.floor==floor);
        int rare=0;
        for(int row=0;row<SHOP_OFFERS;row++){
            if(stock.offers[row]!=8)continue;
            rare++;beacons++;rows[row]++;
            CHECK(floor>=3 && stock.discountRow>=0 && stock.discountRow<SHOP_OFFERS &&
                  stock.discountRow!=row && stock.discount>0 && !ShopIsDiscounted(row));
            int gold=WalletRun(),percent=ShopBeaconPercentAt(row),quote=ShopPriceAt(row);
            CHECK(percent==5+floor-1 && quote==(gold*percent+99)/100 &&
                  quote==ShopBasePriceAt(row) && ShopCanBuyProduct(row));
            if(!paid){
                shopPage=SHP_SHOP;shopRow=row;ShopActivate();
                CHECK(phaseBeacons==1 && WalletRun()==gold-quote);
                /* Complete restocking naturally, then demonstrate full
                   one-beacon capacity refuses a second debit/grant. */
                ShopTickCooldown(60.f);int balance=WalletRun();
                CHECK(!ShopCanBuyProduct(row));ShopActivate();
                CHECK(phaseBeacons==1 && WalletRun()==balance);paid=1;
            }
        }
        CHECK(floor>=3?rare<=1:rare==0);
    }
    CHECK(beacons>0);
    for(int row=0;row<SHOP_OFFERS;row++)CHECK(rows[row]>0);
    CHECK(paid);
    printf("Legal beacon stock: F2 negative (32 draws), F3-8 (%d draws), %d rare offers by row %d/%d/%d/%d; real debit/cap verified=%d\n",
           347,beacons,rows[0],rows[1],rows[2],rows[3],paid);
}

static void check_classic_result_click(void){
    ResetRunModeFlags();
    currentState=STATE_PLAYING;runInProgress=1;
    currentLevel=3;bankGold=100;carryAtRunStart=0;carryGold=500;
    RunExitChoiceOpen();exitChoiceT=.26f;RunExitChoiceKey('2');
    CHECK(exitChoiceConfirm);
    exitChoiceT=.60f;RunExitChoiceKey('2');
    CHECK(currentState==STATE_GAMEOVER && !BankSettlementPending());
    const int balance=WalletBank();
    CanityMouseClick(10,40);
    CHECK(currentState==STATE_GAMEOVER && WalletBank()==balance);
    MenuGeo menu=GetMenuGeo();
    RECT button=RowRect(menu,0);
    CanityMouseClick((button.left+button.right)/2,(button.top+button.bottom)/2);
    CHECK(currentState==STATE_MAIN_MENU && WalletBank()==balance);
}

int main(void){
    if(!getenv("CANITY_DATA_DIR"))return 2;
    srand(1234);InitPixels();InitAchievements();
    for(int i=0;i<ACH_COUNT;i++)g_achievements[i].unlocked=1;
    check_extract(1);
    check_extract(0);
    check_expired();
    check_replay_tip();
    check_daily_gold_scope();
    check_silent_land_wall();
    check_training_recovery();
    check_bank_consent_and_bar_gain();
    check_beacon_shop_discount();
    check_classic_result_click();
    g_lang=LANG_EN;
    CHECK(strstr(SkillDisplayDescription(SK_DECOY),"Not available in Daily or B-17."));
    CHECK(strstr(SkillDisplayDescription(SK_METAB),"stops at 20%."));
    g_lang=LANG_ZH;
    CHECK(strstr(SkillDisplayDescription(SK_DECOY),"每日挑战和 B-17 不可用"));
    CHECK(strstr(SkillDisplayDescription(SK_METAB),"电量到20%时自动关闭"));
    printf("Daily extraction regression: %d/%d passed\n",checks-failures,checks);
    return failures?1:0;
}
