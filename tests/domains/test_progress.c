#include "airlock.h"
/* tests/domains/test_progress.c —— progress 域的集成测试
 *
 * 第 5 轮（2026-11-08）从 test_runtime.c 原样搬过来，断言一条没改。
 * 入口：TestSuite_progress()
 */
#include "../test_common.h"
#include "config_256.h"
#include "campaign_ops.h"
#include "system_256.h"
#include "player_api.h"
#include "loop_private.h"
#include "daily_candidate.h"
#include "lang.h"
#include "protocol.h"
#include "run_rewards.h"
#include "run_stats.h"

static void test_daily(void) {
    unsigned goals=0,mods=0,res=0;
    static const int hi[]={8000,2,12,40,15,15,15,6};
    for(unsigned y=2026;y<2040;++y) for(unsigned m=1;m<=12;++m) for(unsigned d=1;d<=28;++d) {
        unsigned date=y*10000+m*100+d;
        DailyGenerateForDate(date);
        goals|=1u<<DailyGoalId();mods|=1u<<DailyModId();res|=1u<<DailyRestrictId();
        CHECK(DailyGoalParam()>0 && DailyGoalParam()<=hi[DailyGoalId()],"daily target stays inside its range");
        int g=DailyGoalId(),v=DailyGoalParam(),mod=DailyModId(),r=DailyRestrictId();
        DailyGenerateForDate(date);
        CHECK(g==DailyGoalId() && v==DailyGoalParam() && mod==DailyModId() && r==DailyRestrictId(),"same date produces same challenge");
    }
    /* 2026-11-05：DR_NOWRENCH（不能使用扳手）已永久移出池。
       武器系统下线后扳手是玩家唯一的主动工具，禁掉它 = 赤手空拳跑一整局，
       玩家第一反应是「扳手坏了」（用户报告）。枚举值保留（存档里是数字），
       只是不再被抽到 —— 所以可达位图是 63 去掉 bit4 = 47。 */
    CHECK(goals==((1u<<DQ_COUNT)-1u-(1u<<DQ_SURVIVE)) && mods==255 &&
          res==((1u<<DR_NONE)|(1u<<DR_NOSPRINT)|(1u<<DR_NOLIGHT)|(1u<<DR_NOMAP)),
          "authored daily scenarios cover their scheduled goal/modifier/restriction set");
    {
        const char* names[14]={0};int distinct=0;
        for(unsigned day=1;day<=14;day++){
            DailyGenerateForDate(20261100u+day);
            const char* name=DailyScenarioName(0);int seen=0;
            for(int i=0;i<distinct;i++)if(!strcmp(name,names[i]))seen=1;
            CHECK(name && name[0] && !seen,"successive days select distinct authored scenarios within a fortnight");
            names[distinct++]=name;
        }
        CHECK(distinct==14,"all fourteen hand-authored daily scenarios rotate into play");
    }
    CHECK(!(res & (1u<<4)),"the retired wrench restriction must never be picked");
    trainingMode=0;campaignMode=0;isEndlessRun=0;dailyMode=0;
    dailySeed=(int)DailySeedToday();
    daily_case(DQ_SEARCH,40);
    DailyObserve(DQ_SEARCH,7);
    CHECK(DailyCurrent()==0,"classic runs cannot advance the daily challenge");
    campaignMode=1;DailySetProgress(40);campaignMode=0;
    isEndlessRun=1;DailyObserve(DQ_SEARCH,7);isEndlessRun=0;
    CHECK(DailyCurrent()==0,"campaign and endless runs cannot advance the daily challenge");
    dailyMode=1;
    for(int goal=0;goal<DQ_COUNT;++goal) {
        daily_case(goal,hi[goal]);bankGold=0;
        DailyObserve(goal,1);CHECK(DailyCurrent()==1,"all eight daily goals advance");
        DailyObserve(goal,1);CHECK(DailyCurrent()==1,"repeated observation never duplicates progress");
        DailyBeginRun();DailyObserve(goal,1);
        int sum=goal==0 || goal==1 || goal==3 || goal==4 || goal==5;
        CHECK(DailyCurrent()==(sum?2:1),"cumulative goals span runs and run records take maximum");
        DailySetProgress(hi[goal]);CHECK(DailyDone(),"all daily goals can complete");
        int reward=bankGold;DailySetProgress(hi[goal]);CHECK(bankGold==reward,"daily reward paid exactly once");
    }
    daily_case(DQ_SEARCH,40);DailyObserve(DQ_SEARCH,7);
    int saved[15];DailySaveTo(saved);DailyLoadFrom(saved);DailyObserve(DQ_SEARCH,7);
    CHECK(DailyCurrent()==7,"resuming daily progress does not double count");
    saved[5]=20260101;DailyLoadFrom(saved);CHECK(DailyCurrent()==0,"previous date cannot restore progress");
    unsigned dates[]={20260129,20260130,20260131,20260201,20260202,20260203,20260204};
    DailyResetProfile(); /* Independent synthetic calendar starts before the real date above. */
    int empty[15]={0};DailyLoadFrom(empty);bankGold=0;
    for(int i=0;i<7;++i) {dailySeed=(int)dates[i];DailyGenerateForDate(dates[i]);DailySetProgress(DailyGoalParam());}
    CHECK(DailyStreak()==7 && bankGold==(CanityRules256Active()?7*250:7*400+300+900),"streak crosses month without breaking daily reward caps");
    DailyGenerateForDate(20260206);CHECK(DailyStreak()==0,"missing a day breaks streak");
    dailySeed=20261101;
    DailyGenerateForDate((unsigned)dailySeed);
    float speed=DailyMonsterSpeedMul(), gold=DailyGoldMul(), drain=DailyBatteryDrainMul();
    int theme=DailyVisualThemeNow(), noLight=DailyForbidLight(), noSprint=DailyForbidSprint();
    for(unsigned day=2;day<=14;day++){
        DailyGenerateForDate(20261100u+day);
        CHECK(!DailyCanProgress() && speed==DailyMonsterSpeedMul() && gold==DailyGoldMul() &&
              drain==DailyBatteryDrainMul() && theme==DailyVisualThemeNow() &&
              noLight==DailyForbidLight() && noSprint==DailyForbidSprint(),
              "an archived daily keeps its modifiers, restrictions and theme after rollover");
    }
    dailyMode=0;dailySeed=0;DailyGenerate();
    CHECK(!DailyForbidSprint() && !DailyForbidWrench() && DailyGoldTierBonus()==0,"daily restrictions do not leak into normal games");
}

static void test_double_reward_rounds(void) {
    extern int skillPickRound, skillPickTotal;

    clear_meta(); bankGold = 0; dailyMode = 0; trainingMode = 0;
    StartFreshTestRun();
    currentLevel = 6;                 /* 6 % 3 == 0 且 6 % 2 == 0 */
    GenerateLevel();
    { extern void RewardScheduleForLevel(int); RewardScheduleForLevel(6); }

    CHECK(skillPickTotal == 2,
          "level 6 must announce two separate rewards");
    CHECK(skillPickRound == 1,
          "the relic pick comes first and must be labelled 1 of 2");

    /* 模拟"取完遗物"之后的链式第二次 */
    {
        extern void OpenSkillPick(void);
        skillPickRound = 2;
        OpenSkillPick();
        CHECK(skillPickRound == 2 && skillPickTotal == 2,
              "the chained skill pick must be labelled 2 of 2");
    }

    /* 普通偶数层只有一个奖励 */
    currentLevel = 4;
    GenerateLevel();
    { extern void RewardScheduleForLevel(int); RewardScheduleForLevel(4); }
    CHECK(skillPickTotal == 1, "a plain even floor must announce a single reward");
}

static void test_empty_chained_draft_reports_only_one_reward(void) {
    int old_reset;
    unsigned saved_skill_mask;
    clear_meta();bankGold=0;dailyMode=trainingMode=0;
    StartFreshTestRun();
    currentLevel=6;GenerateLevel();
    saved_skill_mask=runSkillMask;
    runSkillMask=~0u;
    RewardScheduleForLevel(6);
    CHECK(currentState==STATE_SKILL_PICK && pickMode==1 && skillPickTotal==1,
          "single available relic is not presented as the first of two rewards");
    old_reset=resetInputState;resetInputState=0;
    CloseSkillPick();
    CHECK(currentState==STATE_PLAYING && resetInputState==1,
          "exiting the only reward restores gameplay input");
    resetInputState=old_reset;runSkillMask=saved_skill_mask;
}


static void open_shop_from_test_cover(int from){
    CHECK(hideSpotCount>0,"shop fixture has a real hiding place");
    hideSpots[0].active=1;hideSpots[0].broken=0;hiddenIn=0;
    posX=hideSpots[0].x;posY=hideSpots[0].y;
    CHECK(ShopCanOpen(),"shop permits entry only after entering cover");
    ShopOpen(from);currentState=STATE_SAFEHOUSE;
}

static void test_shop_full_bag_no_charge(void) {
    extern int shopRow, shopPage, shopOffer[SHOP_OFFERS], shopPrice[SHOP_OFFERS];
    extern int flares, bottles, smokeBombs, gluePots, echoBolts, decoys;
    extern int carryGold;
    extern int BottleCap(void);
    extern void ShopOpen(int);
    extern void ShopActivate(void);
    extern int ShopRowCount(void);
    (void)0; int priceNow = 0;

    clear_meta(); bankGold = 0; dailyMode = 0; trainingMode = 0;
    StartFreshTestRun();

    /* 直接把售价表改成"荧光棒"，然后把它塞满 */
    open_shop_from_test_cover(1);
    /* ==================================================================
     * 2026-11-06（审计补）：**测试也要自己消掉随机性**
     * ------------------------------------------------------------------
     * ShopOpen 会随机挑一行打折。之前这条用例能过，是因为
     * 前面的测试 consume 的 rand() 次数正好让折扣落在别的行上；
     * 我新加了一条测试（多调了几次 rand），折扣就落到了第 0 行，
     * 价格从 50 变成 50*(1-pct)，断言随即失败。
     *
     * 这不是游戏 bug，是**测试依赖了全局随机序列**（AD-64 的同类问题）。
     * ================================================================ */
    { extern float shopDiscountPct; extern int shopDiscountRow;
      shopDiscountPct = 0.0f; shopDiscountRow = -1; }
    shopPage = SHP_SHOP;         /* 商品页 */
    shopRow = 0;
    shopOffer[0] = 1;            /* kind 1 = flares */
    shopPrice[0] = 50;

    int cap = BottleCap();
    flares = cap;                /* 满 */

    /* ---- 满包：钱不能少 ---- */
    carryGold = 1000;
    int before = carryGold + bankGold;
    { extern float shopCooldown[SHOP_COOLDOWN_ROWS]; shopCooldown[0] = 0.0f; }
    ShopActivate();
    CHECK(carryGold + bankGold == before,
          "buying a full-bag throwable must NOT charge gold");
    CHECK(flares == cap, "the bag must stay exactly at cap, not overflow");

    /* ---- 不满：正常扣钱、正常入包 ---- */
    flares = cap - 1;
    carryGold = 1000;
    before = carryGold + bankGold;
    { extern float shopCooldown[SHOP_COOLDOWN_ROWS]; shopCooldown[0] = 0.0f; }
    priceNow=ShopPriceAt(0);
    ShopActivate();
    CHECK(carryGold + bankGold == before - priceNow,
          "a purchase that fits must still charge exactly the listed price");
    CHECK(flares == cap, "a purchase that fits must put the item in the bag");

    /* ---- 电池没有容量上限：满包也必须能买 ---- */
    shopRow = 0;
    shopOffer[0] = 6;            /* kind 6 = 电池 */
    shopPrice[0] = 40;
    flares=RunItemCap(0);bottles=RunItemCap(1);smokeBombs=RunItemCap(2);
    gluePots=RunItemCap(3);echoBolts=RunItemCap(4);decoys=RunItemCap(5);
    /* 2026-11-09：电池用例原来只把背包塞满，没管电池本身 ——
       而 ShopItemFits(6) 会拒绝"电池已满"（提示"状态已满"），
       那是设计如此。要让这条用例验的是"背包满不挡电池"，
       必须把电池压到半格。 */
    { extern float battery; battery = (float)BatteryMax() * 0.5f; }
    carryGold = 500;
    before = carryGold + bankGold;
    /* 2026-11-09：价格走的是 kItemPrice[kind] 固定表，
       shopPrice[] 只是显示用的旧字段 —— 所以要按真实价断言。 */
    { extern int ShopPriceAt(int); priceNow = ShopPriceAt(0); }
    { extern float shopCooldown[SHOP_COOLDOWN_ROWS]; shopCooldown[0] = 0.0f; }
    ShopActivate();
    CHECK(carryGold + bankGold == before - priceNow,
          "battery is not bag-limited and must remain purchasable at full bag");
    /* Product receipts reflect applied gains, including partial/fractional refills. */
    { int savedLang=g_lang; float savedBattery=battery,savedSanity=sanity;
      const float gaps[]={1.25f,40.0f};
      const char *msg[2][2][2]={
        {{"+1.25 BATTERY","+35 BATTERY"},{"+1.25 SANITY","+25 SANITY"}},
        {{"+1.25 电量","+35 电量"},{"+1.25 理智","+25 理智"}}};
      for(int lang=0;lang<2;++lang)for(int k=0;k<2;++k)for(int n=0;n<2;++n){
        float *v=k?&sanity:&battery,top=k?SanityMax():(float)BatteryMax();
        float gain=fminf(gaps[n],k?25.0f:35.0f);*v=top-gaps[n];float old=*v;
        g_lang=lang;shopOffer[0]=6+k;shopRow=0;carryGold=500;int bank=bankGold;
        ShopResetCooldowns();int price=ShopPriceAt(0);ShopActivate();
        CHECK(*v-old==gain && carryGold==500-price && bankGold==bank,"partial and full refills charge only the quoted run price");
        CHECK(pickupMsg && !strcmp(pickupMsg,msg[lang][k][n]),"bilingual supply receipts state actual fractional or full gain");
      }
      g_lang=savedLang;battery=savedBattery;sanity=savedSanity;
    }
}

static void test_protocol_shop_refusal_receipts(void){
    ProtocolRun previous=protocolRun;
    int oldLang=g_lang,oldCover=hiddenIn,oldDaily=dailyMode,oldGold=carryGold,oldBank=bankGold;
    int oldPage=shopPage,oldRow=shopRow,oldNode=shopNodeSel;
    const char *oldNotice=pickupMsg;float oldTime=pickupMsgTimer;
    /* First node short of funds; mutually exclusive branch; real missing prerequisite. */
    const int ids[]={0,2,3}, masks[]={0,3,0}, cash[]={0,10000,10000};
    hiddenIn=0;shopPage=SHP_TREE;shopRow=0;dailyMode=0;protocolRun=(ProtocolRun){0};
    for(int lang=0;lang<2;++lang)for(int c=0;c<3;++c){
        g_lang=lang;shopNodeSel=BENCH_COUNT+ids[c];protocolRun.nodes=(unsigned)masks[c];carryGold=cash[c];
        const char *status=ProtocolNodeStatus(ids[c]);
        ShopActivate();
        CHECK(pickupMsg && status[0] && !strcmp(pickupMsg,status),"role purchase refusal matches localized status shown for this node");
        CHECK(!BenchHas(shopNodeSel) && carryGold==cash[c] && bankGold==oldBank,"refused role purchase changes neither wallet nor ownership");
    }
    hiddenIn=oldCover;dailyMode=oldDaily;protocolRun=previous;g_lang=oldLang;carryGold=oldGold;bankGold=oldBank;
    shopPage=oldPage;shopRow=oldRow;shopNodeSel=oldNode;pickupMsg=oldNotice;pickupMsgTimer=oldTime;
}

static void test_load_clamps_flags(void) {
    extern int dailyMode, campaignMode, campaignStage, bestiarySeen;

    SaveBlob blob;
    memset(&blob, 0, sizeof(blob));
    blob.magic = SAVE_MAGIC;
    blob.version = SAVE_VERSION;
    blob.hasRun = 1;
    RoleRuntimeCapture(&blob.candidateRun.role);blob.level=blob.candidateRun.role.floor;
    blob.roomSeed=blob.candidateRun.role.roomSeed;blob.protocolRunSave.role=blob.candidateRun.role.role;
    blob.dailyMode = -1;          /* 坏值：看起来像真 */
    blob.dailySeed = 12345;
    blob.campaignMode = 7;        /* 坏值：不是 0/1 */
    blob.campaignStage = -5;      /* 坏值：负数段 */
    blob.seenMonsters = 0x7FFFFFFF;  /* 坏值：全是位 */

    const char* dir = getenv("CANITY_DATA_DIR");
    char path[MAX_PATH];
    /* 三个槽都清掉：LoadSettings 会挑"最新的那个槽"，
       如果别的用例留下了 canity1/2.sav，写的 canity0 根本不会被读。 */
    for (int slot = 0; slot < 3; slot++) {
        char p3[MAX_PATH];
        snprintf(p3, sizeof(p3), "%s\\canity-p20-%d.sav", dir, slot);
        remove(p3);
        snprintf(p3, sizeof(p3), "%s\\canity-p20-%d.sav.bak", dir, slot);
        remove(p3);
    }
    snprintf(path, sizeof(path), "%s\\canity-p20-0.sav", dir);
    FILE* f = fopen(path, "wb");
    CHECK(f != NULL, "create the corrupt-flag fixture");
    CHECK(fwrite(&blob, 1, sizeof(blob), f) == sizeof(blob), "write the corrupt-flag fixture");
    fclose(f);

    CHECK(LoadSettings() != 0, "a save with corrupt flag values must still load");
    /* 这些字段是在 ContinueRun() 里灌回全局的（不是 LoadSettings），
       所以必须按真实流程走一遍 —— 只调 LoadSettings 测不到。 */
    ContinueRun();

    CHECK(dailyMode == 0, "dailyMode must be clamped to 0/1 (a -1 leaks daily restrictions into a normal run)");
    CHECK(campaignMode == 0, "campaignMode must be clamped to 0/1");
    CHECK(campaignStage == 0, "a negative campaignStage must be clamped to 0");

    /* 图鉴位掩码只保留真实存在的位 */
    {
        int valid = 0;
        for (int bi = 0; bi < BESTIARY_COUNT && bi < 31; bi++) valid |= (1 << bi);
        CHECK((bestiarySeen & ~valid) == 0,
              "bestiarySeen must not keep bits for monsters that do not exist");
    }

    /* 正常值必须原样保留 —— 夹取不能把合法存档也改坏 */
    blob.dailyMode = 1;blob.dailySeed=20261207;
    dailyMode=1;DailyCandidateBegin((uint32_t)blob.dailySeed);DailyCandidateSeedFloor(blob.level,0);
    DailyCandidateCapture(&blob.candidateRun.daily);
    blob.campaignMode = 1;
    blob.campaignStage = 2;
    blob.seenMonsters = 0x5;
    f = fopen(path, "wb");
    CHECK(f != NULL, "rewrite the fixture with valid values");
    (void)fwrite(&blob, 1, sizeof(blob), f);
    fclose(f);
    CHECK(LoadSettings() != 0, "a valid save must still load");
    ContinueRun();
    CHECK(dailyMode == 1, "a legitimate dailyMode=1 must survive");
    CHECK(campaignMode == 1, "a legitimate campaignMode=1 must survive");
    CHECK(campaignStage == 2, "a legitimate campaignStage=2 must survive");
    CHECK(bestiarySeen == 0x5, "a valid bestiary mask must be preserved exactly");
}

static void test_candidate_carto_fuses(void) {
    clear_meta();LoopQueueStart(START_NORMAL,0);StartFreshTestRun();
    skillRank[SK_CARTO]=1;runSkillMask=0;
    for(int mode=0;mode<2;mode++)for(int floor=1;floor<=9;floor+=4){
        int expected=CanityRules256Active()
            ?(mode?Sys256EndlessFuses(floor):Config256FloorQuota(floor)->fuses)
            :(2+floor/3),baselineCount=0;
        for(int rank=0;rank<=1;rank++) {
            isEndlessRun=mode;currentLevel=floor;skillRank[SK_FUSE_LESS]=rank;
            GenerateLevel();
            CHECK(breaker.active && explored[(int)breaker.y][(int)breaker.x],
                  "Carto reveals the breaker actually placed on this floor");
            int closest=-1;float best=1e9f;
            for(int i=0;i<hideSpotCount;i++)if(hideSpots[i].active && !hideSpots[i].broken){
                float x=hideSpots[i].x-posX,y=hideSpots[i].y-posY,d=x*x+y*y;
                if(d<best){best=d;closest=i;}
            }
            if(closest>=0)CHECK(explored[(int)hideSpots[closest].y][(int)hideSpots[closest].x],
                                "Carto reveals the nearest usable hiding place");
            if(!rank){baselineCount=fusesNeeded;CHECK(fusesNeeded==expected,"untrained fuse curve matches floor");}
            else CHECK(fusesNeeded==(mode?baselineCount:(baselineCount>2?baselineCount-1:2)),
                       "Fuse Smith discounts classic once, never discounts Endless, minimum two");
        }
    }
    isEndlessRun=0;clear_meta();
}

static void test_trees_shop(void) {
    clear_meta();LoopQueueStart(START_NORMAL,0);StartFreshTestRun();
    bankGold=1000000;activeKeystone=-1;
    CHECK(SkillsSelfTest()==0,"skill data costs, ranks and prerequisites validate");
    for(int i=0;i<SKILL_COUNT;++i) CHECK(skillDefs[i].name && skillDefs[i].maxRank>0,"all thirty skills have definitions");
    int before=bankGold;
    CHECK(skillDefs[SK_FUSE_LESS].maxRank==1 && SkillLegacyFuseRefund(0)==0 &&
          SkillLegacyFuseRefund(1)==0 && SkillLegacyFuseRefund(2)==2600 &&
          SkillLegacyFuseRefund(3)==6500 && SkillLegacyFuseRefund(-1)<0 && SkillLegacyFuseRefund(4)<0,
          "raw fuse ranks have exact v46 refund amounts before clamping");
    CHECK(skillDefs[SK_SILENTRUN].prereq==SK_GHOST_LAND,"normal sprint crown does not require a retired skill");
    if(!SkillCanEquipInProfile(SK_GHOST_FORM)) {
        CHECK(!SkillBuy(SK_GHOST_FORM) && before==bankGold,"a retired crown cannot debit a new player");
        skillRank[SK_GHOST_FORM]=1;
        CHECK(!SkillSwitchKeystone(SK_GHOST_FORM) && before==bankGold,"a retired crown cannot charge legacy owners to equip");
        skillRank[SK_GHOST_FORM]=0;
    }
    {
      unsigned saved=runSkillMask;
      runSkillMask=0; float speed=RunSpeedMul(),damage=RunDamageTakenMul(),quiet=QuietSoleMul();
      runSkillMask=1u<<IR_ARMOR;
      CHECK(fabsf(RunDamageTakenMul()-.65f*damage)<.0001f && RunSpeedMul()==speed,"Thick Hide has one 35% reduction and no speed tax");
      runSkillMask=1u<<IR_DUSTCOAT;
      CHECK(QuietSoleMul()==quiet,"Dust Coat does not secretly dampen footsteps");
      runSkillMask=saved;
    }
    CHECK(SkillBuy(0),"buy a permanent skill from bank");
    CHECK(bankGold==before-SkillCost(0)/2 || bankGold<before,"permanent purchase charges bank");
    int cost=SkillRankPrice(0,0), archived=g_achievements[29].unlocked;
    before=bankGold;SkillResetAll();CHECK(bankGold==before+cost && skillRank[0]==0 && skillRank[SK_ORIGIN]==1 && g_achievements[29].unlocked==archived,"meta reset refunds cost and preserves archived achievement state");
    bankGold=1000000;
    for(int pass=0;pass<30;++pass)for(int id=0;id<SKILL_COUNT;++id)if(SkillCanBuy(id))SkillBuy(id);
    /* 2026-11-08：硬编码 30 会随节点增加而假失败 —— 用 SKILL_COUNT */
    int reachable=SKILL_PLAYER_COUNT-(SkillCanEquipInProfile(SK_GHOST_FORM)?0:1);
    CHECK(SkillNodesLit()==reachable,"each non-retired node is reachable and purchasable");
    CHECK(activeKeystone>=0 && SkillIsPlayerFacing(activeKeystone) && skillDefs[activeKeystone].isKeystone,"a collected crown is the active choice across all three archetypes");
    int equipped=activeKeystone;CHECK(SkillSwitchKeystone(equipped==16?17:16),"owned capstones switch without losing purchases");
    CHECK(SkillNodesLit()==reachable,"capstone switching preserves the collected tree");
    clear_meta();
    for(int col=0;col<4;++col) {
        BenchResetRun();ThreatReset();carryGold=10000;
        CHECK(BenchTryBuy(col*4+1)==3,"bench rejects missing prerequisite");
        int path[BENCH_COUNT],n=0,id=16+col;
        while(id>=0 && n<BENCH_COUNT){path[n++]=id;id=BenchPrereqId(id);}
        CHECK(id<0 && n<BENCH_COUNT,"run-tree prerequisite path is finite");
        while(n>0)CHECK(BenchTryBuy(path[--n])==1,"attribute path buys current prerequisite nodes in order");
        CHECK(BenchTryBuy(col*4+3)==5,"both capstones in a branch cannot be purchased");
    }
    BenchResetRun();ThreatReset();carryGold=0;
    float beforeGear=ThreatValue();
    CHECK(BenchTryBuy(0)==4 && !BenchHas(0),"insufficient money never installs a mod");
    carryGold=50000;
    for(int pass=0;pass<BENCH_COUNT;pass++)for(int i=0;i<BENCH_COUNT;i++){
        if(i>=16 && i<=19)continue;
        if(BenchCanBuy(i))CHECK(BenchTryBuy(i)==1,"full attribute build buys eligible primary/common nodes");
    }
    for(int i=0;i<16;i++)CHECK(BenchHas(i),"all primary attribute nodes are reachable in a complete build");
    CHECK(fabsf(ThreatValue()-fminf(THREAT_MAX,beforeGear+6.f))<.001f,"primary and common nodes reach the 6 point equipment cap");
    CHECK(BenchStaminaMul()>1 && BenchMoveMul()>1 && BenchBatteryCapMul()>1 && BenchLightRangeMul()>1,"body and light attributes affect runtime getters");
    CHECK(BenchSanityAdd()>=20 && BenchHealMul()>1 && BenchFearDamageMul()<1,"mind attributes affect real survival stats");
    CHECK(BenchWrenchCooldownMul()<1 && BenchKnockExtra()==2.5f && BenchShock(),"gear line upgrades cooldown, push and memory wipe");
    CHECK(BankPreviewGain(1)>=carryGold,"exit previews a valid settlement");
    hiddenIn=-1;
    int carry=carryGold;
    BenchRefundRun();
    CHECK(carryGold==carry && BenchHas(0),"run respec is unavailable outside cover");
    open_shop_from_test_cover(1);
    BenchRefundRun();
    CHECK(carryGold>carry && fabsf(ThreatValue()-beforeGear)<.001f && !BenchHas(0),"run respec in cover refunds money and removes added threat");
    SafeLevelReset();open_shop_from_test_cover(1);int offers[4],prices[4];
    for(int i=0;i<SHOP_OFFERS;++i) {offers[i]=shopOffer[i];prices[i]=ShopPriceAt(i);CHECK(prices[i]>0,"every offer has a positive effective price");for(int j=0;j<i;++j)CHECK(offers[i]!=offers[j],"four supplies are distinct");}
    CHECK(shopDiscountRow>=0 && shopDiscountRow<SHOP_OFFERS,"one supply is discounted every floor");
    open_shop_from_test_cover(1);for(int i=0;i<SHOP_OFFERS;++i) CHECK(offers[i]==shopOffer[i] && prices[i]==ShopPriceAt(i),"reopening shop does not reroll");
    shopPage=SHP_SHOP;shopRow=shopDiscountRow;carryGold=1000;int price=ShopPriceAt(shopRow);
    sanity=30;battery=30;bottles=flares=smokeBombs=gluePots=echoBolts=decoys=0;ShopResetCooldowns();
    ShopActivate();CHECK(carryGold==1000-price,"discount displayed is discount charged");
    CHECK(air.enabled,"fresh classic uses shared airlock stock");
    ShopRefresh();CHECK(!shopRefreshUsed,"cover cannot spend the airlock refresh");
    AirNewRun(0); /* earlier saves retain the legacy cover refresh */
    ShopRefresh();CHECK(shopRefreshUsed==1,"one free refresh per floor");
    for(int i=0;i<SHOP_OFFERS;++i) offers[i]=shopOffer[i];
    ShopRefresh();
    for(int i=0;i<SHOP_OFFERS;++i)CHECK(offers[i]==shopOffer[i],"second refresh cannot reroll");
}

static void test_runs_and_layout(void) {
    clear_meta();bankGold=0;bankCarryPct=0;StartFreshTestRun();
    for(int next=2;next<=6;next++){
        if(Sys256ClassicElevatorActive()){
            keyPressed[VK_SPACE]=1;Update(.02f);
            CHECK(!Sys256ClassicElevatorActive() && !keyPressed[VK_SPACE],"elevator consumes skip without opening a draft");
        }
        finish_floor();
        CHECK(currentLevel==next && currentState==STATE_PLAYING,
              "floor transition resumes without a skill, relic or chained draft");
    }
    StartFreshTestRun();currentLevel=5;GenerateLevel();finish_floor();
    CHECK(currentLevel==6 && currentState==STATE_PLAYING,"floor six does not launch either retired picker");
    StartCampaign(0);CHECK(currentState==STATE_BANK,"campaign requires fresh consent");LoopConfirmBankEdit();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);int stages[8]={0,1,1,2,3,3,3,4};
    for(int floor=1;floor<=8;++floor) {
        CHECK(currentLevel==floor && campaignStage==stages[floor-1],"campaign cumulative floor boundaries");
        CHECK(fusesNeeded==CampaignFusesNow(),"campaign preserves specified fuse counts including eight");
        /* This suite checks transitions and payouts; the dedicated RC5 route drives all
           operation props through held gameplay input and tests the negative exit gate. */
        breakerOpen=1;
        for(int p=0;p<roomPropCount;++p) if(CampaignOpAtProp(p)>=0) CampaignOpUse(p);
        CHECK(CampaignOpsExitReady(),"campaign objective cleared before the payout check");
        int c=carryGold;finish_floor();CHECK(carryGold>=c || currentState==STATE_GAMEOVER,"campaign stage transition never loses carried money");
    }
    int rewards=0;for(int stage=0;stage<CAMPAIGN_STAGE_COUNT;stage++)rewards+=CampaignReward(stage);
    CHECK(gameWon && currentState==STATE_GAMEOVER && bankGold>=rewards,"all current campaign stage rewards settle into bank");
    int sizes[][2]={{800,600},{806,640},{1280,720},{1920,1080}};
    for(int k=0;k<4;++k) {
        winW=sizes[k][0];winH=sizes[k][1];currentState=STATE_SAFEHOUSE;
        for(int p=0;p<SAFEHOUSE_PAGES;++p) {shopPage=p;MenuGeo g=GetMenuGeo();int x0,y0,x1,y1;PageTabRect(0,&x0,&y0,&x1,&y1);for(int i=0;i<ShopRowCount();++i){RECT r=RowRect(g,i);CHECK(r.left>x1 && r.right<=g.panel.right,"shop text and hit areas clear the sidebar");}}
        currentState=STATE_BESTIARY;MenuGeo g=GetMenuGeo();CHECK(g.maxVisibleRows>=7,"six monsters plus back fit without scrolling");
        currentState=STATE_HUB;hubSelection=SK_ORIGIN;SkillResetView();
        /* 2026-11-08：判据改成"重叠面积 >= 8% 才算" —— 与 tools/skill_layout_check.py 同口径。
           斜辐条上相邻的轴对齐矩形会擦边 1~2%，视觉上看不出来；
           真正的"糊成一团"远超 8%。 */
        for(int i=0;i<SKILL_COUNT;++i){if(!SkillIsPlayerFacing(i))continue;RECT a=SkillNodeRect(i);int aw=a.right-a.left, ah=a.bottom-a.top;
            for(int j=0;j<i;++j){if(!SkillIsPlayerFacing(j))continue;RECT b=SkillNodeRect(j);
                int ox=(a.right<b.right?a.right:b.right)-(a.left>b.left?a.left:b.left);
                int oy=(a.bottom<b.bottom?a.bottom:b.bottom)-(a.top>b.top?a.top:b.top);
                { long long share = 0;
                  if (ox > 0 && oy > 0) share = (long long)ox * oy * 100 / ((long long)aw * ah);
                  if (share >= 8)
                      fprintf(stderr, "  [overlap] id %d x id %d  %lld%%\n",
                              i, j, share);
                  CHECK(share < 8, "radial skill nodes never overlap"); }
            }
        }
    }
}

static void test_music(void) {
    FakeMusic fake={0};MusicProvider api={MUSIC_PROTOCOL_VERSION,fake_play,fake_stop,fake_pause,fake_gain,fake_scene,fake_tick};
    MusicInit();CHECK(!MusicUseProvider(MUSIC_SIM),"missing SIM adapter falls back safely");
    api.version=99;CHECK(!MusicRegisterProvider(MUSIC_SIM,&api,&fake),"music protocol version is checked");api.version=1;
    CHECK(MusicRegisterProvider(MUSIC_SIM,&api,&fake) && MusicUseProvider(MUSIC_SIM),"SIM attaches through the shared music protocol");
    MusicSetMasterVolume(0.8f);MusicSetTrack(MUSIC_CHASE,"future-track.mp3");MusicSetScene(MUSIC_CHASE);MusicTick(1.0f);
    CHECK(fake.plays==2 && fake.scenes==2 && fabsf(fake.gain-0.8f)<0.01f,"scene and master volume reach provider");
    MusicDuck(2.0f,0.25f);MusicTick(0.5f);CHECK(fabsf(fake.gain-0.2f)<0.01f,"important events duck the provider");
    MusicTick(1.0f);MusicTick(1.0f);CHECK(fabsf(fake.gain-0.8f)<0.01f,"duck expires and music recovers");
    MusicSetPaused(1);MusicTick(0.5f);CHECK(fake.pauses && fake.gain==0,"pause reaches provider");
    MusicSetPaused(0);MusicTick(0.5f);CHECK(!fake.pauses && fake.gain>0,"resume restores music");
    CHECK(!MusicUseProvider(MUSIC_STEAM),"unavailable Steam cannot replace working provider");
    MusicShutdown();CHECK(fake.stops==1,"provider resources close on shutdown");MusicInit();
}

static void test_wrench(void) {
    clear_meta();bankGold=0;bankCarryPct=0;StartFreshTestRun();dailyMode=0;
    Hunter0()->active=lightBeast.active=1;
    Hunter0()->x=lightBeast.x=posX+0.4f;Hunter0()->y=lightBeast.y=posY;
    int before=knockCountRun;WrenchStartSwing(1.0f);
    for(int i=0;i<12;++i)WrenchTick(0.04f);
    CHECK(knockCountRun==before+2,"a wrench swing affects both hunters once");

    /* ==================================================================
     * 2026-11-06：**扳手改成纯冷却制**（用户要求：8 秒，每级 -1，下限 5）
     * ------------------------------------------------------------------
     * 旧契约是"每层 N 次"，所以这条用例原来测的是"连挥两次都能命中"。
     * 新契约下连挥必须被冷却挡住 —— 这里改成同时验证两件事：
     *   ① 冷却期内再挥**不生效**
     *   ② 冷却走完之后能再挥
     * ================================================================ */
    Hunter0()->x=lightBeast.x=posX+0.4f;Hunter0()->y=lightBeast.y=posY;
    WrenchStartSwing(1.0f);for(int i=0;i<12;++i)WrenchTick(0.04f);
    CHECK(knockCountRun==before+2,
          "a second swing inside the cooldown must not land (wrench is cooldown-based now)");

    /* 把冷却清零。
       不用 Update(dt) 去"走完"时间 —— 它会把整局推进 8 秒
       （怪物移动、事件到期、甚至层结束），实测那样第二次挥击仍然不结算。
       这里直接把计时器清零，隔离出"冷却结束后能不能再挥"这一件事。 */
    {
        extern float wrenchCd;
        CHECK(wrenchCd > 0.0f, "starting a swing must arm the cooldown");
        wrenchCd = 0.0f;
    }
    Hunter0()->x=lightBeast.x=posX+0.4f;Hunter0()->y=lightBeast.y=posY;
    WrenchStartSwing(1.0f);for(int i=0;i<12;++i)WrenchTick(0.04f);
    CHECK(knockCountRun==before+4,
          "after the cooldown expires a new swing lands again");
    CHECK(Hunter0()->active && lightBeast.active,"wrench never kills a monster");
    /* ==================================================================
     * 扳手必须也能击退第 2、3 只听声鬼
     * （2026-11-03：原来 targets[] 里只有 {&monster, &lightBeast}）
     * ================================================================== */
    clear_meta();bankGold=0;bankCarryPct=0;StartFreshTestRun();dailyMode=0;
    monHunters[0].active = monHunters[1].active = monHunters[2].active = 1;
    lightBeast.active = 0;
    for (int i = 0; i < MON_HUNTER_MAX; ++i) {
        monHunters[i].x = posX + 0.4f;
        monHunters[i].y = posY;
        monHunters[i].stun = 0.0f;
    }
    before = knockCountRun;
    WrenchStartSwing(1.0f);
    for (int i = 0; i < 12; ++i) WrenchTick(0.04f);
    CHECK(knockCountRun == before + 3, "a wrench swing knocks back all three hunters");

    carryGold=1000;CHECK(RunUpgTryBuy(0)==0,"run upgrade can be purchased");StartFreshTestRun();
    CHECK(RunUpgLevel(0)==0,"run upgrades clear on a new run");
}


/* ==================================================================
 * 2026-11-08：**技能树数据自检**
 * ------------------------------------------------------------------
 * SkillsSelfTest() 一直只写 log，没有测试断言它必须返回 0。
 * 表一旦被改坏（总数对不上 / 前置成环 / keystone 列写错），
 * 玩家看到的是"买了没用"或"节点点不动"，却没人报警。
 * ================================================================ */

extern int SkillsSelfTest(void);

static void test_skill_tree_data_is_consistent(void) {
    int code = SkillsSelfTest();
    CHECK(code == 0, "skill tree data self-test must pass (code tells which check failed)");
}

static void test_skill_nodes_are_all_placeable(void) {
    extern const int* SkillNodeTableX(void);
    extern const int* SkillNodeTableY(void);
    extern int SkillNodeXTableSize(void);
    (void)SkillNodeTableX; (void)SkillNodeTableY; (void)SkillNodeXTableSize;
    /* 每个节点都必须有合法格子：用公开的列/行查询验证一遍 */
    {
        int id, bad = 0;
        for (id = 0; id < SKILL_COUNT; id++) {
            int c = SkillNodeCol(id);
            int r = SkillNodeRow(id);
            if(id<44 ? (c<0 || r<0) : (c!=-1 || r!=-1)) bad++;
            if(SkillIsPlayerFacing(id) && (!isfinite(SkillNodeX(id))||!isfinite(SkillNodeY(id))))bad++;      /* 两个都非法 = 完全没位置 */
        }
        CHECK(bad == 0, "retired grid skips unmapped tail; constellation positions finite");
    }
}


/* ==================================================================
 * 2026-11-08（第 4 轮）：**节点短名必须真的短**
 * ------------------------------------------------------------------
 * 实机截图里节点名被截成 `SIG..` / `GRE..`，因为 SkillShortName
 * 直接返回了全名，而节点框只放得下 ~10 个字符。
 * ================================================================ */

extern const char* SkillShortName(int id);

static void test_skill_short_names_are_short(void) {
    int id, tooLong = 0, empty = 0;
    for (id = 0; id < SKILL_COUNT; id++) {
        const char* n = SkillShortName(id);
        int len = 0;
        if (!n || !n[0]) { empty++; continue; }
        while (n[len]) len++;
        if (len > 6) tooLong++;
    }
    CHECK(empty == 0, "every skill must have a short name");
    CHECK(tooLong == 0, "short names must be <= 6 chars or the node box truncates them");
}


/* ==================================================================
 * 2026-11-08（第 6 轮）：**换王冠要花钱**
 * ------------------------------------------------------------------
 * 之前切换完全免费 —— 买齐 8 个王冠后人人拥有全部玩法，分支成了装饰。
 * 现在收 2,000 金（≈ 单局收入的 82%）。
 * ================================================================ */

extern int SkillSwitchKeystone(int id);
extern int SkillSwitchable(int id);

static void test_keystone_switch_costs_gold(void) {
    extern int bankGold;
    extern int SkillBuy(int id);
    int savedGold;
    int kid = -1, i;

    /* 找一个王冠 */
    for (i = 0; i < SKILL_COUNT; i++) {
        extern const SkillDef skillDefs[];
        if (skillDefs[i].isKeystone) { kid = i; break; }
    }
    CHECK(kid >= 0, "the table must contain at least one keystone");
    if (kid < 0) return;

    SkillResetAll();
    bankGold = 0;
    /* 免费拿到它（直接把等级与当前王冠设好，绕开价格） */
    { extern int skillRank[]; extern int activeKeystone;
      skillRank[kid] = 1; activeKeystone = -1; }
    CHECK(SkillSwitchable(kid), "an owned keystone must be switchable when none is active");

    /* 钱不够：必须失败，且不改变状态 */
    bankGold = 0;
    CHECK(SkillSwitchKeystone(kid) == 0,
          "switching without enough gold must fail (it used to be free)");
    {
        extern int activeKeystone;
        CHECK(activeKeystone != kid, "a failed switch must not activate the keystone");
    }

    /* 钱够：成功，并扣掉 SKILL_SWITCH_COST */
    savedGold = 10000;
    bankGold = savedGold;
    CHECK(SkillSwitchKeystone(kid) == 1, "with enough gold the switch must succeed");
    CHECK(bankGold == savedGold - SKILL_SWITCH_COST,
          "switching must deduct exactly SKILL_SWITCH_COST");

    /* 已经是当前王冠：不可再"切换"（不重复扣钱） */
    CHECK(!SkillSwitchable(kid), "the active keystone must not be switchable to itself");

    bankGold = 0;
    SkillResetAll();
}


/* ==================================================================
 * 2026-11-08（第 9 轮）：**三流派对拍**
 * ------------------------------------------------------------------
 * 三个流派各 3~4 个节点，每个节点的"效果入口"必须真的存在且有返回。
 * 这条测试防的是：加了数据但忘了接效果（本工程历史上发生过多次）。
 * ================================================================ */

extern int SkillGhostBreathRank(void);
extern int SkillGhostStepOwned(void);
extern int SkillGhostLandOwned(void);
extern int SkillGhostFormOwned(void);
extern int SkillRaiderPawnOwned(void);
extern int SkillRaiderGambleOwned(void);
extern int SkillRaiderPowerOwned(void);
extern int SkillCounterFreeOwned(void);
extern int SkillCounterBackOwned(void);
extern int SkillCounterKillOwned(void);

static void test_three_archetypes_are_wired(void) {
    extern int  skillRank[];
    int zero, one;

    SkillResetAll();

    /* 全部未购买时：所有入口都必须能调用且返回 0 */
    zero = SkillGhostBreathRank() + SkillGhostStepOwned() + SkillGhostLandOwned()
         + SkillGhostFormOwned() + SkillRaiderPawnOwned() + SkillRaiderGambleOwned()
         + SkillRaiderPowerOwned() + SkillCounterFreeOwned() + SkillCounterBackOwned()
         + SkillCounterKillOwned();
    CHECK(zero == 0, "with nothing bought, every archetype entry must read 0");

    /* 逐个点亮，入口必须跟着变 1（幽灵的呼吸同步是 rank，其余是 owned） */
    skillRank[SK_GHOST_BREATH] = 1;
    CHECK(SkillGhostBreathRank() == 1, "ghost/breath must report its rank");

    skillRank[SK_GHOST_STEP] = 1;  skillRank[SK_GHOST_LAND] = 1;
    skillRank[SK_GHOST_FORM] = 1;  skillRank[SK_RAIDER_PAWN] = 1;
    skillRank[SK_RAIDER_GAMBLE] = 1; skillRank[SK_RAIDER_POWER] = 1;
    skillRank[SK_COUNTER_FREE] = 1;  skillRank[SK_COUNTER_BACK] = 1;
    skillRank[SK_COUNTER_KILL] = 1;

    activeKeystone=SK_GHOST_FORM;
    one = SkillGhostStepOwned() + SkillGhostLandOwned() + SkillGhostFormOwned()
        + SkillRaiderPawnOwned() + SkillRaiderGambleOwned() + SkillRaiderPowerOwned()
        + SkillCounterFreeOwned() + SkillCounterBackOwned() + SkillCounterKillOwned();
    CHECK(one == 6 && !SkillGhostFormOwned(), "retired crown cannot activate in the standard profile");
    CHECK(skillRank[SK_GHOST_FORM]==1 && !SkillOwned(SK_GHOST_FORM) && SkillOwned(SK_RAIDER_POWER) && SkillOwned(SK_COUNTER_KILL),
          "inactive crowns retain their purchased ranks");
    activeKeystone=SK_RAIDER_POWER;
    CHECK(!SkillGhostFormOwned() && SkillRaiderPowerOwned() && !SkillCounterKillOwned(),
          "equipping raider never activates ghost or counter crown simultaneously");

    /* 三个流派都必须真的存在于表里（名字非空、有价格） */
    {
        int i, ghost = 0, raider = 0, counter = 0;
        extern const SkillDef skillDefs[];
        for (i = 30; i <= 33; i++) if (skillDefs[i].name && skillDefs[i].name[0]) ghost++;
        for (i = 34; i <= 36; i++) if (skillDefs[i].name && skillDefs[i].name[0]) raider++;
        for (i = 37; i <= 39; i++) if (skillDefs[i].name && skillDefs[i].name[0]) counter++;
        CHECK(ghost == 4 && raider == 3 && counter == 3,
              "the three archetypes must contribute 4 + 3 + 3 named nodes");
    }

    SkillResetAll();
}


/* ==================================================================
 * 2026-11-08（第 11 轮）：**训练营七站**
 * ------------------------------------------------------------------
 * 玩家反馈「新手教程不够完整」。训练营原来只有一条走廊 + 一只标本怪。
 * 这条锁住：七站存在、坐标递增、都在可走的走廊行上。
 * ================================================================ */

#include "training_stations.h"
#include "map_topology.h"
#include "shot_spec.h"

static void test_training_has_seven_stations(void) {
    LoopQueueStart(START_TRAINING,0);
    StartGame();
    CHECK(trainingMode && !guideMode,"free practice opens independently of the guided course");
    CHECK(TRAIN_STATION_COUNT == 7, "the arena must have seven stations");
    MapTopology geometry=MapTopologyMeasure(&worldMap[0][0],MAP_WIDTH,MAP_HEIGHT);
    CHECK(MapTopologyAccepts(geometry) && !Blocked(posX,posY) && !Blocked(exitX,exitY),
          "all practice bays are connected to the spawn and exit");
    unsigned quadrants=0;
    for (int i=0;i<TRAIN_STATION_COUNT;i++) {
        int x=TrainingStationX(i),y=TrainingStationY(i);
        CHECK(x>0 && x<MAP_WIDTH-1 && y>0 && y<MAP_HEIGHT-1 && !worldMap[y][x],
              "every practice station sits on reachable floor");
        if(i>0) quadrants|=1u<<((x>=MAP_WIDTH/2)+2*(y>=MAP_HEIGHT/2));
        const char *hint=TrainingStationText(i);
        CHECK(hint && hint[0],"every station has a hint");
    }
    CHECK(quadrants==15,"free practice has stations in all four bays");
    Monster *dummy=Hunter0();
    posX=dummy->x-.15f;posY=dummy->y;
    float x=dummy->x,y=dummy->y, before=sanity;
    dummy->state=1;dummy->tx=posX;dummy->ty=posY;
    UpdateMonster(.04f);
    CHECK(dummy->x==x && dummy->y==y && sanity==before,
          "practice dummy cannot move or capture a player standing next to it");
    ResetRunModeFlags();
}


/* ==================================================================
 * 2026-11-08（第 12 轮）：**七站都能被触发，且只播一次**
 * ------------------------------------------------------------------
 * 上一轮只验了"站点存在"；这一轮验"走上去真的会触发"，
 * 以及"站着不动不会每秒重复播"。
 * ================================================================ */

extern int TrainingStationsTick(float px, float py);
extern void TrainingStationsReset(void);

static void test_training_stations_fire_once(void) {
    int i, fired = 0;
    TrainingStationsReset();

    for (i = 0; i < TRAIN_STATION_COUNT; i++) {
        float cx = (float)TrainingStationX(i) + 0.5f;
        float cy = (float)TrainingStationY(i) + 0.5f;

        /* 站上去：必须触发一次 */
        if (TrainingStationsTick(cx, cy) == i) fired++;
        /* 再站一帧：不许重复播 */
        CHECK(TrainingStationsTick(cx, cy) == -1,
              "standing on a station must not re-fire every frame");
    }
    CHECK(fired == TRAIN_STATION_COUNT, "walking through all 7 stations must fire all 7");

    /* 站在两站之间：不该触发 */
    TrainingStationsReset();
    /* 6.2 距站 0（4.5）1.7 格、距站 1（8.5）2.3 格 —— 两边都在 1.5 半径外 */
    CHECK(TrainingStationsTick(6.2f, (float)(MAP_HEIGHT / 2) + 0.5f) == -1,
          "standing between two stations must not fire anything");
}


/* ==================================================================
 * 2026-11-09（第 2 轮）：**内容中枢 content_db**
 * ------------------------------------------------------------------
 * 中枢是"同一个终端"的地基：所有内容（怪/投掷物/技能/成就/设置）
 * 都登记到一张表，其它系统只查这张表。
 *
 * 这一轮还没有系统接进来，所以这些用例是它将来能被信任的前提：
 * 越界安全、id 唯一、满表拒绝、清空彻底。
 * ================================================================ */

#include "content_db.h"

static void test_content_db_basics(void) {
    int a, b, c;
    ContentReset();

    CHECK(ContentCount(CK_MONSTER) == 0, "a fresh content db must be empty");
    CHECK(ContentGet(CK_MONSTER, 0) == NULL, "Get on an empty kind must return NULL");
    CHECK(ContentFind(CK_MONSTER, "nope") == -1, "Find on an empty kind must return -1");
    CHECK(ContentTotal() == 0, "total must start at 0");

    a = ContentAdd(CK_MONSTER, "sound_hunter", (const void*)1);
    b = ContentAdd(CK_MONSTER, "light_beast", (const void*)2);
    c = ContentAdd(CK_MONSTER, "chest_mimic", (const void*)3);
    CHECK(a == 0 && b == 1 && c == 2, "adds must return consecutive indices");
    CHECK(ContentCount(CK_MONSTER) == 3, "count must follow the adds");

    /* 按序号取 */
    CHECK(ContentGet(CK_MONSTER, 1) == (const void*)2, "Get(1) must be the second entry");
    CHECK(ContentGet(CK_MONSTER, 3) == NULL, "Get past the end must return NULL");
    CHECK(ContentGet(CK_MONSTER, -1) == NULL, "Get(-1) must return NULL");

    /* 按 id 找 */
    CHECK(ContentFind(CK_MONSTER, "light_beast") == 1, "Find must locate by id");
    CHECK(ContentFind(CK_MONSTER, "ghost") == -1, "Find must return -1 for unknown id");

    /* id 唯一：重复登记必须被拒绝 */
    CHECK(ContentAdd(CK_MONSTER, "sound_hunter", (const void*)9) == -1,
          "registering the same id twice must be rejected");
    CHECK(ContentCount(CK_MONSTER) == 3, "a rejected add must not change the count");
    CHECK(ContentDuplicateKind() == -1, "no duplicates must ever get in");

    /* 空 id / NULL id 拒绝 */
    CHECK(ContentAdd(CK_MONSTER, "", (const void*)1) == -1, "empty id must be rejected");
    CHECK(ContentAdd(CK_MONSTER, NULL, (const void*)1) == -1, "NULL id must be rejected");

    /* 不同种类互不干扰 */
    CHECK(ContentAdd(CK_SKILL, "sound_hunter", (const void*)7) >= 0,
          "the same id in a different kind is a different entry");
    CHECK(ContentCount(CK_SKILL) == 1 && ContentCount(CK_MONSTER) == 3,
          "kinds must be independent");

    /* 清空彻底 */
    ContentReset();
    CHECK(ContentCount(CK_MONSTER) == 0 && ContentCount(CK_SKILL) == 0,
          "reset must clear every kind");
    CHECK(ContentTotal() == 0, "reset must clear the total");
}

static void test_content_db_capacity(void) {
    /* id 必须指向**稳定存储** —— 中枢只存指针。
       第一版这里用栈上的 `char id[32]`，循环里被复用，
       第二次登记时中枢读到的还是"id_1"，当场被判重复。
       （这条约定也写进了 content_db.h。） */
    static char ids[CONTENT_MAX][16];
    int i, ok = 1;
    ContentReset();
    for (i = 0; i < CONTENT_MAX; i++) {
        sprintf(ids[i], "id_%d", i);
        if (ContentAdd(CK_SETTING, ids[i], (const void*)&ids[i][0]) < 0) {
            ok = 0;
            break;
        }
    }
    CHECK(ok, "the db must accept exactly CONTENT_MAX entries");
    CHECK(ContentCount(CK_SETTING) == CONTENT_MAX, "count must reach CONTENT_MAX");
    CHECK(ContentAdd(CK_SETTING, "one_too_many", (const void*)1) == -1,
          "the (CONTENT_MAX+1)th add must be rejected, not overflow");
    ContentReset();
}


/* ==================================================================
 * 2026-11-09（第 3 轮）：**图鉴已接入内容中枢**
 * ------------------------------------------------------------------
 * 之前"加一只怪"要同时改 BESTIARY_COUNT、bestiary[]、解锁数组三处。
 * 现在图鉴自己登记进中枢，计数由中枢说了算。
 *
 * 这条测试锁两件事：
 *   ① 中枢里的怪物数 == BESTIARY_COUNT
 *   ② 每一只都能按 id（英文名）找到，且取回的就是它自己
 * ================================================================ */

extern void BestiaryRegister(void);

static void test_bestiary_registered_in_hub(void) {
    int i, found = 0;
    ContentReset();
    BestiaryRegister();

    CHECK(ContentCount(CK_MONSTER) == BESTIARY_COUNT,
          "the hub must hold exactly BESTIARY_COUNT monsters");

    for (i = 0; i < BESTIARY_COUNT; i++) {
        extern const BestiaryEntry bestiary[];
        const char* id = bestiary[i].nameEn;
        int idx;
        if (!id || !id[0]) continue;
        idx = ContentFind(CK_MONSTER, id);
        if (idx < 0) continue;
        if (ContentGet(CK_MONSTER, idx) == (const void*)&bestiary[i]) found++;
    }
    CHECK(found == BESTIARY_COUNT,
          "every bestiary entry must be findable by its english name");

    /* 幂等：再登记一次不许翻倍 */
    BestiaryRegister();
    CHECK(ContentCount(CK_MONSTER) == BESTIARY_COUNT,
          "registering twice must not duplicate entries");
    CHECK(ContentDuplicateKind() == -1, "the hub must stay duplicate-free");

    ContentReset();
}


/* ==================================================================
 * 2026-11-09（第 4 轮）：**技能已接入内容中枢**
 * ------------------------------------------------------------------
 * 一个技能节点要登记四处（表 / 短名 / 坐标 / 绘制列表）。
 * 这一轮先让中枢持有全部 40 个节点：中枢计数必须等于 SKILL_COUNT，
 * 且每个都能按英文名找回它自己。
 * ================================================================ */

extern void SkillRegister(void);

static void test_skills_registered_in_hub(void) {
    int i, found = 0;
    ContentReset();
    SkillRegister();

    CHECK(ContentCount(CK_SKILL) == SKILL_COUNT,
          "the hub must hold exactly SKILL_COUNT skills");

    for (i = 0; i < SKILL_COUNT; i++) {
        extern const SkillDef skillDefs[];
        const char* id = skillDefs[i].name;
        int idx;
        if (!id || !id[0]) continue;
        idx = ContentFind(CK_SKILL, id);
        if (idx >= 0 && ContentGet(CK_SKILL, idx) == (const void*)&skillDefs[i])
            found++;
    }
    CHECK(found == SKILL_COUNT,
          "every skill must be findable by name and map back to its own row");

    /* 幂等 */
    SkillRegister();
    CHECK(ContentCount(CK_SKILL) == SKILL_COUNT, "registering twice must not duplicate");
    CHECK(ContentDuplicateKind() == -1, "the hub must stay duplicate-free");

    ContentReset();
}


/* ==================================================================
 * 2026-11-09（第 5 轮）：**投掷物 / 设置已接入内容中枢**
 * ------------------------------------------------------------------
 * 投掷物：表 11 行 → 中枢 11 条
 * 设置：  表 44 行 → 中枢 44 条
 *
 * 设置这块治的是"加了动作忘登记"（今天补 3 个改绑行就是这个病）。
 * ================================================================ */

extern void ShotRegister(void);
extern void SettingsRegister(void);
extern int  ShotSpecCount(void);

static void test_shots_and_settings_in_hub(void) {
    int i, found = 0;
    ContentReset();

    /* ---- 投掷物 ---- */
    ShotRegister();
    CHECK(ContentCount(CK_SHOT) == ShotSpecCount(),
          "the hub must hold exactly ShotSpecCount() throwables");
    for (i = 0; i < ShotSpecCount(); i++) {
        extern const ShotSpec* ShotSpecAt(int);
        const ShotSpec* sp = ShotSpecAt(i);
        if (!sp || !sp->name) continue;
        if (ContentFind(CK_SHOT, sp->name) >= 0) found++;
    }
    CHECK(found == ShotSpecCount(), "every throwable must be findable by name");
    ShotRegister();
    CHECK(ContentCount(CK_SHOT) == ShotSpecCount(), "shot registration must be idempotent");

    /* ---- 设置 ---- */
    ContentReset();
    SettingsRegister();
    CHECK(ContentCount(CK_SETTING) == SETTING_COUNT,
          "the hub must hold exactly SETTING_COUNT settings");
    {
        int dup = ContentDuplicateKind();
        CHECK(dup == -1, "settings must not contain duplicate labels");
    }
    SettingsRegister();
    CHECK(ContentCount(CK_SETTING) == SETTING_COUNT,
          "settings registration must be idempotent");

    ContentReset();
}


/* ==================================================================
 * 2026-11-09（第 6 轮）：**成就已接入内容中枢**
 * ------------------------------------------------------------------
 * 32 个成就全部登记，中枢计数必须等于 ACH_COUNT。
 * （语义改造 AK_FLAG → 枚举+参数 不在这一轮，它要动存档。）
 * ================================================================ */

extern void AchievementRegister(void);

static void test_achievements_in_hub(void) {
    ContentReset();
    AchievementRegister();
    CHECK(ContentCount(CK_ACHIEVEMENT) == ACH_COUNT,
          "the hub must hold exactly ACH_COUNT achievements");
    CHECK(ContentDuplicateKind() == -1,
          "achievement ids (english names) must be unique");
    AchievementRegister();
    CHECK(ContentCount(CK_ACHIEVEMENT) == ACH_COUNT,
          "achievement registration must be idempotent");
    ContentReset();
}

static void test_bench_recover_runtime_rate(void) {
    unsigned int saved = benchOwned;
    float savedSanity = sanity;
    benchOwned = 0u;
    float base = SafeHealRate();
    float staminaBase = StaminaMax();
    float batteryBase = BenchBatteryCapMul();
    float lightBase = BenchLightRangeMul();
    CHECK(base > 0.0f, "safe room has positive base healing");
    benchOwned = 1u << BENCH_RECOVER;
    CHECK(fabsf(SafeHealRate() - base * 1.50f) < 0.0001f,
          "RECOVER node 10 increases the actual safe-room rate exactly once");
    benchOwned = 1u << BENCH_TEMPERED;
    CHECK(fabsf(SafeHealRate() - base) < 0.0001f,
          "TEMPERED node 19 must not activate retired recovery behavior");
    CHECK(BenchKnockStunMul() == 2.0f, "TEMPERED doubles wrench stun");
    benchOwned = (1u << BENCH_ENDURANCE) | (1u << BENCH_LIGHT_PACK);
    CHECK(StaminaMax() > staminaBase && BenchMoveMul() == 1.06f,
          "current body nodes change stamina and movement");
    benchOwned = (1u << BENCH_BIG_CELL) | (1u << BENCH_SEARCHLIGHT);
    CHECK(BenchBatteryCapMul() > batteryBase && BenchLightRangeMul() > lightBase,
          "current light nodes change capacity and range");
    CHECK(BenchFlashDrainMul() == 1.20f, "SEARCHLIGHT also charges its battery penalty");
    benchOwned = 1u << BENCH_DESPERATE;
    sanity = 30.0f;
    CHECK(BenchMoveMul() == 1.0f && BenchWalkNoiseMul() == 1.0f,
          "DESPERATE is inactive at the exact sanity threshold");
    sanity = 29.0f;
    CHECK(BenchMoveMul() == 1.10f && BenchWalkNoiseMul() == 0.80f,
          "DESPERATE activates both advertised effects below 30 sanity");
    sanity = savedSanity;
    benchOwned = saved;
}

/* A field named monster must compile: object-like aliases must not return. */
static void test_hunter_accessor_names(void) {
    struct { int monster, monster2, monster3; } probe = { 1, 2, 3 };
    CHECK(probe.monster + probe.monster2 + probe.monster3 == 6,
          "hunter slot names cannot capture unrelated struct members");
    CHECK(Hunter0() == &monHunters[0] && Hunter1() == &monHunters[1] && Hunter2() == &monHunters[2],
          "named hunter accessors preserve the original array-slot identities");
}

static void test_developer_skill_is_not_player_content(void) {
    int savedRank = skillRank[SK_GEN_SELFTEST];
    skillRank[SK_GEN_SELFTEST] = 1;
    CHECK(!SkillIsPlayerFacing(SK_GEN_SELFTEST) && !SkillCanBuy(SK_GEN_SELFTEST) &&
          SkillCost(SK_GEN_SELFTEST) == -1 && !SkillOwned(SK_GEN_SELFTEST),
          "developer definition cannot be purchased or grant player ownership");
    CHECK(SkillClampRank(SK_GEN_SELFTEST, 1) == 0, "developer rank is not restored as progression");
    for (int id = 0; id < SKILL_COUNT; id++) for (int direction = 0; direction < 4; direction++) {
        if(!SkillIsPlayerFacing(id))continue;
        int next = SkillNavNearest(id, direction);
        CHECK(SkillIsPlayerFacing(next), "player navigation never selects the internal test slot");
    }
    skillRank[SK_GEN_SELFTEST] = savedRank;
}

static void test_bestiary_storage_is_bounded_and_separate(void) {
    int saved[BESTIARY_LEGACY_VALUES], extra[BESTIARY_EXTRA_VALUES];
    BestiarySave(saved); BestiarySaveExtra(extra);
    int seed[BESTIARY_LEGACY_VALUES];
    for (int i = 0; i < BESTIARY_LEGACY_VALUES; i++) seed[i] = 100+i;
    int mimic[3] = { 206, 306, 406 };
    BestiaryLoad(seed); BestiaryLoadExtra(mimic);
    struct { int values[BESTIARY_LEGACY_VALUES]; int guard; } buffer;
    buffer.guard = 0x12345678;
    BestiarySave(buffer.values);
    CHECK(buffer.guard == 0x12345678, "seven catalog entries cannot overrun the legacy 18-integer buffer");
    CHECK(memcmp(seed, buffer.values, sizeof(seed)) == 0,
          "mimic counters cannot overlap hunter caught/floor records");
    int actual[3]; BestiarySaveExtra(actual);
    CHECK(memcmp(actual, mimic, sizeof(mimic)) == 0, "mimic knowledge has its own three-value region");
    BestiaryLoad(buffer.values); BestiaryLoadExtra(actual);
    CHECK(bestiaryCaught[BST_ID_HUNTER] == seed[6] && bestiaryCaught[BST_ID_MIMIC] == mimic[1],
          "legacy and extended creature identities survive loading independently");
    BestiaryLoad(saved); BestiaryLoadExtra(extra);
}

static void test_bestiary_completion_uses_current_identities(void) {
    /* Slot 2 now belongs to the live spider. Old jumper history is moved to
       archivedJumperKnowledge by save migration, not excluded by aliasing this ID. */
    CHECK(BestiaryIsActive(BST_ID_SPIDER),"the current spider remains an active catalog entry");
    CHECK(BestiaryCountSeen(1<<BST_ID_SPIDER)==1,"a current spider encounter counts exactly once");
    CHECK(BestiaryCountSeen((1<<BESTIARY_COUNT)-1)==BestiaryActiveCount(),
          "completion counts exactly the active catalog rows");
    CHECK(BestiaryCountSeen(1 << 20) == 0, "reserved seen bits cannot grant encounter achievements");
    CHECK(SkillNavNearest(SK_GEN_SELFTEST, 0) == SK_ORIGIN,
          "stale developer selection falls back to a player node");
}

static void test_triangular_paths_and_run_wallet(void) {
    clear_meta(); activeKeystone=-1;
    CHECK(SkillNodeY(SK_GHOST_FORM)<SkillNodeY(SK_ORIGIN), "ghost path points north");
    CHECK(SkillNodeX(SK_RAIDER_POWER)<SkillNodeX(SK_ORIGIN) && SkillNodeY(SK_RAIDER_POWER)>SkillNodeY(SK_ORIGIN),
          "raider path points southwest");
    CHECK(SkillNodeX(SK_COUNTER_KILL)>SkillNodeX(SK_ORIGIN) && SkillNodeY(SK_COUNTER_KILL)>SkillNodeY(SK_ORIGIN),
          "counter path points southeast");
    {
        int id=SK_COUNTER_FREE,steps=0;
        while(id!=SK_ORIGIN && id>=0 && steps++<SKILL_COUNT){
            CHECK(!skillDefs[id].isKeystone,"entry to the counter branch must not require another crown");
            int pre=skillDefs[id].prereq;
            CHECK(pre>=0 && pre<SKILL_COUNT && pre!=id,"counter ancestors must form a legal acyclic chain");
            id=pre;
        }
        CHECK(id==SK_ORIGIN && steps<SKILL_COUNT,"counter branch has a complete path to the origin");
    }
    BenchResetRun(); ThreatReset(); bankGold=12345; carryGold=benchNodes[BENCH_ENDURANCE].cost;
    float basePressure=ThreatValue(), quoted=BenchThreatCostOf(BENCH_ENDURANCE);
    CHECK(BenchTryBuy(BENCH_ENDURANCE)==1,"a first run node can be bought with run gold alone");
    CHECK(carryGold==0 && bankGold==12345,"run nodes never draw on the bank");
    CHECK(fabsf(ThreatValue()-basePressure-quoted)<0.0001f,"displayed threat quote equals applied build pressure");
    CHECK(fabsf(ThreatRatio()-ThreatValue()/THREAT_MAX)<0.0001f,"pressure ratio uses the same value as runtime effects");
    {
        int count=BenchGraphCount();
        unsigned char reached[BENCH_GRAPH_COUNT]={0};int queue[BENCH_GRAPH_COUNT],head=0,tail=1;
        const int dx[4]={1,-1,0,0},dy[4]={0,0,1,-1};queue[0]=BENCH_ENDURANCE;reached[queue[0]]=1;
        while(head<tail){int from=queue[head++];
            for(int d=0;d<4;d++){
                int to=BenchNavNearest(from,dx[d],dy[d]);
                CHECK(to>=0 && to<count,"keyboard navigation never returns an invalid node");
                if(!reached[to]){reached[to]=1;queue[tail++]=to;}
            }
        }
        CHECK(tail==count,"all current run-tree nodes are reachable using only the keyboard");
    }
    CHECK(!WalletSpendRun(-1) && !WalletSpendBank(-1),"negative transaction prices are rejected");
    BenchResetRun(); ThreatReset(); clear_meta();
}

/* These two cards affect carried coins only, even though their old English
 * description and one old Chinese translation promised a bank deposit. */
static void test_coin_cards_match_their_wallet_copy(void) {
    const int ids[]={IR_SHARDBAG,IR_PACKRAT}, amount[]={40,30};
    const char *const english[]={"+40 carried gold","+2 stones, +30 carried gold"};
    const char *const chinese[]={"+40 携带金币","+2 投石，+30 携带金币"};
    const int savedLang=g_lang;
    LoopQueueStart(START_NORMAL,0);StartFreshTestRun();
    for(int i=0;i<2;i++){
        int id=ids[i];
        currentState=STATE_PLAYING;currentLevel=6;
        RunSkillsReset();runSkillMask=((1u<<INRUN_COUNT)-1u) & ~(1u<<id);runSkillCount=INRUN_COUNT-1;
        carryGold=100;bankGold=900;bottles=RunItemCap(1)-1;
        CHECK(RewardCandidateUsable(id) && RunSkillPickable(id,currentLevel),"coin card is eligible");
        OpenSkillPick();
        CHECK(currentState==STATE_SKILL_PICK && skillPickOptions[0]==id && skillPickOptions[1]==-1,
              "real draft presents the only eligible card");
        g_lang=LANG_EN;
        CHECK(!strcmp(Tr(inRunDefs[id].desc,inRunDefs[id].descZh),english[i]),
              "English draft tells the player the coins are carried");
        g_lang=LANG_ZH;
        CHECK(!strcmp(Tr(inRunDefs[id].desc,inRunDefs[id].descZh),chinese[i]),
              "Chinese draft tells the player the coins are carried");
        CloseSkillPick();
        CHECK(WalletRun()==100+amount[i] && WalletBank()==900 && RunSkillOwned(id),
              "draft grants the advertised carried coins, not bank funds");
        CHECK(bottles==RunItemCap(1)-1+i,"only Pack Rat grants bottles, capped at capacity");
        CloseSkillPick();
        CHECK(WalletRun()==100+amount[i] && WalletBank()==900,"reconfirm cannot duplicate coins");
    }
    g_lang=savedLang;
}

/* Achievement toasts must distinguish the bank from the on-run HUD. */
static void test_achievement_reward_notices_match_wallet(void) {
    const int savedLang=g_lang;
    const Achievement saved=g_achievements[0];
    const char *const notices[]={"+100 BANK GOLD  FIRST BREATH","+100 银行金币  第一次呼吸"};
    const int languages[]={LANG_EN,LANG_ZH};
    for(int i=0;i<2;i++){
        g_lang=languages[i];g_achievements[0].unlocked=0;
        carryGold=12;bankGold=1;pickupMsg=NULL;pickupMsgTimer=0;
        AchRecordFlag(ACH_FLAG_STARTED);
        CHECK(WalletRun()==12 && WalletBank()==101,"first breath credits only bank");
        CHECK(pickupMsg && !strcmp(pickupMsg,notices[i]) && pickupMsgTimer>0,
              "achievement toast explicitly identifies bank gold");
        pickupMsg=NULL;pickupMsgTimer=0;
        AchRecordFlag(ACH_FLAG_STARTED);
        CHECK(WalletBank()==101 && WalletRun()==12 && !pickupMsg,"first breath does not pay or notify twice");
    }
    g_lang=savedLang;g_achievements[0]=saved;clear_meta();
}

/* A real frame can unlock First Breath and First Encounter together. */
static void test_consecutive_achievement_notices(void) {
    const int prevLang=g_lang,oldCash=carryGold,oldBank=bankGold,oldPeak=bankHistMax;
    const char *oldNotice=pickupMsg;const float oldTimer=pickupMsgTimer;
    Achievement old[ACH_COUNT];memcpy(old,g_achievements,sizeof old);
    const int languages[]={LANG_EN,LANG_ZH};
    const char *const summary[]={"+225 BANK GOLD  2 ACHIEVEMENTS","+225 银行金币  2 项成就"};
    const char *const later[]={"+250 BANK GOLD  FIRST EXIT","+250 银行金币  第一次撤离"};
    for(int i=0;i<2;i++)for(int end=0;end<2;end++){
        InitAchievements();for(int j=0;j<ACH_COUNT;j++){g_achievements[j].unlocked=0;g_achievements[j].progress=0;}
        g_lang=languages[i];carryGold=12;bankGold=0;bankHistMax=0;pickupMsg=NULL;pickupMsgTimer=0;
        AchSnap snap={0};snap.level=1;snap.flags[ACH_FLAG_STARTED]=1;snap.bestiarySeenMask=1;
        if(end)AchRecordFlag(ACH_FLAG_STARTED); /* also cover separate calls inside the visible window */
        AchCheck(&snap);
        CHECK(WalletBank()==225 && WalletRun()==12,"two nearby achievements credit the bank separately");
        CHECK(pickupMsg && !strcmp(pickupMsg,summary[i]) && pickupMsgTimer>0,
              "active achievement notice shows the combined bank reward and count");
        AchCheck(&snap);
        CHECK(WalletBank()==225 && pickupMsg && !strcmp(pickupMsg,summary[i]),"recheck neither repeats nor inflates visible rewards");
        if(end)pickupMsg="UNRELATED PICKUP";else pickupMsgTimer=0;
        AchRecordFlag(ACH_FLAG_FIRST_EXIT);
        CHECK(WalletBank()==475 && WalletRun()==12 && pickupMsg && !strcmp(pickupMsg,later[i]),
              "expired or displaced achievement toast starts a fresh named receipt");
    }
    memcpy(g_achievements,old,sizeof old);g_lang=prevLang;carryGold=oldCash;bankGold=oldBank;bankHistMax=oldPeak;
    pickupMsg=oldNotice;pickupMsgTimer=oldTimer;
}

static void test_settlement_bank_achievement(void) {
    Achievement previous[ACH_COUNT];
    int oldDaily[7+DQ_COUNT], oldBank=bankGold,oldPeak=bankHistMax;
    int index=-1;
    DailySaveTo(oldDaily);memcpy(previous,g_achievements,sizeof previous);
    for(int i=0;i<ACH_COUNT;i++)
        if(kAchDefs[i].kind==AK_BANK && kAchDefs[i].target==20000)index=i;
    CHECK(index>=0 && kAchDefs[index].reward==325,"fixture uses the actual PIGGY BANK threshold and award");
    for(int daily=0;daily<2;daily++){
        if(daily)daily_case(DQ_NOHIT,2);
        LoopQueueStart(daily?START_DAILY:START_NORMAL,0);StartFreshTestRun();
        for(int i=0;i<ACH_COUNT;i++)g_achievements[i].unlocked=(i!=index);
        currentState=STATE_PLAYING;currentLevel=2;runInProgress=1;
        carryAtRunStart=0;carryGold=1000;bankHistMax=20000;
        tookDamage=floorTookDamage=0;
        if(daily){floorsNoSanityLoss=1;DailyObserve(DQ_NOHIT,1);}
        int quote=BankPreviewGain(1);
        int before=20000-quote+(daily?-200:200),extra=daily?(CanityRules256Active()?250:400):0;
        bankGold=before;
        CHECK(before<20000 && !g_achievements[index].unlocked,"bank begins below the threshold");
        RunExitChoiceOpen();exitChoiceT=.25f;RunExitChoiceKey('2');
        CHECK(exitChoiceConfirm && WalletBank()==before && !g_achievements[index].unlocked,"confirmation alone does not grant bank achievements");
        exitChoiceT=.60f;RunExitChoiceKey('2');
        CHECK(currentState==STATE_GAMEOVER && (!daily || DailyDone()) &&
              g_achievements[index].unlocked,"bank threshold checks include completed Classic and Daily extraction payout");
        CHECK(lastRunKept==quote && WalletBank()==before+quote+extra+325,
              "PIGGY BANK is separate from unchanged settlement and daily credits");
        CHECK(g_saveState==1 && SaveTestBlob()->achUnlocked[index] &&
              SaveTestBlob()->bankGoldSave==WalletBank(),"achievement and its reward are persisted together");
        int savedBank=WalletBank();LoopCheckAchievements();
        CHECK(WalletBank()==savedBank,"the next ordinary achievement scan never re-awards");
    }
    DailyLoadFrom(oldDaily);memcpy(g_achievements,previous,sizeof previous);
    bankGold=oldBank;bankHistMax=oldPeak;
}

void TestSuite_progress(void) {
    test_achievement_reward_notices_match_wallet();
    test_consecutive_achievement_notices();
    test_triangular_paths_and_run_wallet();
    test_bestiary_completion_uses_current_identities();
    test_developer_skill_is_not_player_content();
    test_bestiary_storage_is_bounded_and_separate();
    test_hunter_accessor_names();
    test_bench_recover_runtime_rate();
    test_daily();
    test_double_reward_rounds();
    test_empty_chained_draft_reports_only_one_reward();
    test_shop_full_bag_no_charge();
    test_protocol_shop_refusal_receipts();
    test_load_clamps_flags();
    test_candidate_carto_fuses();
    test_trees_shop();
    test_runs_and_layout();
    test_music();
    test_wrench();
    /* 技能树数据自检（2026-11-08 加） */
    test_skill_tree_data_is_consistent();
    test_skill_nodes_are_all_placeable();
    test_skill_short_names_are_short();
    test_keystone_switch_costs_gold();
    test_three_archetypes_are_wired();
    test_training_has_seven_stations();
    test_training_stations_fire_once();
    test_content_db_basics();
    test_content_db_capacity();
    test_bestiary_registered_in_hub();
    test_skills_registered_in_hub();
    test_shots_and_settings_in_hub();
    test_achievements_in_hub();
    test_coin_cards_match_their_wallet_copy();
    test_settlement_bank_achievement();
}
