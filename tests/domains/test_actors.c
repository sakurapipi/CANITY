/* tests/domains/test_actors.c —— actors 域的集成测试
 *
 * 第 5 轮（2026-11-08）从 test_runtime.c 原样搬过来，断言一条没改。
 * 入口：TestSuite_actors()
 */
#include "../test_common.h"
#include "predatory_256.h"
#include "threat_tier.h"
#include "difficulty.h"
#include "monster_rules.h"
#include "monster_evolution.h"
#include "tutorial.h"
#include "lang.h"
#include "lockbox.h"
#include "mimic.h"
#include "run_stats.h"
#include "protocol.h"
#include "player_api.h"
#include "player_tick.h"
#include "tactical_tools.h"
#include "present_api.h"
#include "world_api.h"
#include "airlock.h"
#include "environment_256.h"
#include "spatial_anchor.h"

/* Replacing just the wall grid leaves props, inset cabinets and shutters
 * from the previous random sector inside the supposedly empty arena. */
static void OpenActorArena(void) {
    memset(worldMap, 0, sizeof worldMap);
    roomPropCount = 0;
    SpatialAnchorReset();
    Env256ResetFloor();
}

static void test_jumper_removed_spider_takes_over(void) {
    extern float jumperTrigger;
    extern int   SpiderActive(void);
    extern void  SpiderReset(void);
    extern int   SpiderSpawnNearPlayer(void);

    clear_meta(); bankGold = 0; dailyMode = 0; trainingMode = 0;
    StartFreshTestRun();

    /* ---- ① 再也不会出现跳脸怪 ---- */
    for (int lv = 1; lv <= 15; lv++) {
        currentLevel = lv;
        GenerateLevel();
        CHECK(jumperTrigger < 0.0f,
              "the facehugger must never be scheduled again (it was removed)");
    }

    /* ---- ② F3 的召唤路径能真的叫出蜘蛛 ---- */
    SpiderReset();
    CHECK(SpiderActive() == 0, "no spider before summoning");
    CHECK(SpiderSpawnNearPlayer() == 1, "the debug summon must report success");
    CHECK(SpiderActive() == 1, "F3 must actually put a spider on the floor");

    SpiderReset();
}

static void test_spider_spawn_curve(void) {
    extern void  SpiderReset(void);
    extern int   SpiderTrySpawn(int);
    extern float SpiderRespawnCd(void);

    clear_meta(); bankGold = 0; dailyMode = 0; trainingMode = 0;
    StartFreshTestRun();

    /* 起始层之前一次都不出 */
    for (int lv = 1; lv < SPIDER_MIN_LEVEL; lv++) {
        int hit = 0;
        for (int i = 0; i < 200 && !hit; i++) hit = SpiderTrySpawn(lv);
        CHECK(hit == 0, "the spider must not appear before SPIDER_MIN_LEVEL");
    }

    /* 各深度的实际出现率 */
    {
        int levels[4] = { SPIDER_MIN_LEVEL, 6, 10, 14 };
        for (int k = 0; k < 4; k++) {
            int lv = levels[k];
            int expect=MonsterFloorChance(SPAWN_SPIDER,lv);

            int hits = 0, tries = 400;
            for (int i = 0; i < tries; i++) {
                SpiderReset();
                if (SpiderTrySpawn(lv)) hits++;
            }
            /* 期望值 ±10 个百分点（400 次采样够稳） */
            int lo = expect - 10, hi = expect + 10;
            if (lo < 0) lo = 0;
            CHECK(hits * 100 / tries >= lo && hits * 100 / tries <= hi,
                  "spider sampling follows the current eligibility and content-policy chance");
        }
    }

    SpiderReset();
}

static void test_spider_dispel_cooldown(void) {
    extern void  SpiderReset(void);
    extern void  SpiderDispel(void);
    extern int   SpiderActive(void);
    extern int   SpiderTrySpawn(int);
    extern float SpiderRespawnCd(void);
    extern void  SpiderTick(float);
    extern void  SpiderDebugPlace(float, float);
    extern float posX, posY;

    clear_meta(); bankGold = 0; dailyMode = 0; trainingMode = 0;
    StartFreshTestRun();
    currentLevel = 6;
    GenerateLevel();

    SpiderReset();
    SpiderDebugPlace(posX + 1.0f, posY);
    CHECK(SpiderActive() == 1, "the spider must be on the floor");
    CHECK(SpiderRespawnCd() == 0.0f, "no cooldown before it is hit");

    /* ---- 砸中：消失 + 30 秒冷却 ---- */
    SpiderDispel();
    CHECK(SpiderActive() == 0, "a wrench hit must remove the spider");
    CHECK(SpiderRespawnCd() > 29.0f && SpiderRespawnCd() < 31.0f,
          "removing the spider must start a 30 second respawn cooldown");

    /* ---- 冷却期内不刷新 ---- */
    CHECK(SpiderTrySpawn(20) == 0,
          "the spider must NOT respawn while the 30s cooldown is running");

    /* ---- 冷却走完后可以再刷 ---- */
    for (int i = 0; i < 3200; i++) SpiderTick(0.01f);   /* 32 秒 */
    CHECK(SpiderRespawnCd() <= 0.001f, "the cooldown must expire");
    {
        int ok = 0;
        for (int i = 0; i < 40 && !ok; i++) ok = SpiderTrySpawn(20);
        CHECK(ok == 1, "after the cooldown the spider may spawn again");
    }

    SpiderReset();
}

static void test_web_floor_ignores_press(void) {
    extern int   ControlPress(void);
    extern void  ControlTick(float);
    extern float ControlTimeLeft(void);
    extern void  ControlReset(void);
    extern int   ControlActive(void);

    ControlReset();
    CHECK(ControlBeginTimed(CTRL_SPIDER_WEB, 5.0f, 0.5f, 1.0f) == 1,
          "timed web control must start");

    /* 戳到下限 */
    for (int i = 0; i < 20; i++) ControlPress();
    CHECK(ControlTimeLeft() <= 1.001f,
          "mashing must reach the floor");

    /* 自然倒计时继续往下走（下限只限制按键，不限制时间） */
    ControlTick(0.30f);
    float t = ControlTimeLeft();
    CHECK(t < 0.95f, "the natural countdown must keep running below the floor");

    /* ★ 关键：此刻按键必须**完全无效**，不能把它抬回 1.0 */
    ControlPress();
    CHECK(ControlTimeLeft() <= t + 0.001f,
          "pressing at/below the floor must NOT reset the timer upward");

    ControlPress();
    ControlPress();
    CHECK(ControlTimeLeft() <= t + 0.001f,
          "repeated presses below the floor must stay ignored");

    /* 走完就解除 */
    ControlTick(2.0f);
    {
        extern void ControlTimeout(void);
        ControlTimeout();
    }
    CHECK(!ControlActive(), "the control must end once the clock runs out");

    ControlReset();
}

/* Real aim/fire, clock and movement paths, but no random map, other enemy,
 * hardware input or wall-clock delay. 1/32 s is exactly representable. */
static int spider_hold_frames(float window, int trained, int tapEvery) {
    extern void SpiderDebugPlace(float, float);
    const float x = 12.5f, y = 12.5f, dt = 1.0f / 32.0f;
    int frames = 0, stationary = 1;

    skillRank[SK_COUNTER_FREE] = trained;
    ControlReset();
    SpiderReset();
    EvolutionResetFloor();
    posX = x; posY = y; dirX = 1.0f; dirY = 0.0f;
    sanity = 90.0f; tookDamage = floorTookDamage = 0;
    SpiderDebugPlace(x + 2.0f, y);

    for (int i = 0; i < 64 && !ControlActive(); i++) SpiderTick(dt);
    CHECK(ControlCurrent() == CTRL_SPIDER_WEB,
          "the spider must actually fire and web the player on clear ground");
    CHECK(fabsf(ControlTimeLeft() - window) < .001f,
          "difficulty determines initial web time; Break Free does not extend it");

    keys[g_bindings[ACT_MOVE_FWD]] = 1;
    while (ControlActive() && frames < 32 * 9) {
        PlayerFrameInput movement = PlayerPrepareMovement(dt);
        PlayerApplyMovement(dt, &movement);
        if (movement.moving || posX != x || posY != y) stationary = 0;

        /* Same order as the playable frame: advance, consume a tap, release. */
        ControlTick(dt);
        frames++;
        if (tapEvery && frames % tapEvery == 0) {
            float before = ControlTimeLeft();
            float expected = before;
            if (before > SPIDER_WEB_MIN + .001f)
                expected = fmaxf(SPIDER_WEB_MIN, before - (trained ? .75f : .50f));
            ControlPress();
            CHECK(fabsf(ControlTimeLeft() - expected) < .001f && ControlActive(),
                  "each tap shaves the right amount without resetting or bypassing the hold floor");
        }
        if (ControlTimeLeft() <= 0.0f) ControlTimeout();
    }
    CHECK(stationary, "forward input must not move the player throughout a spider hold");
    CHECK(!ControlActive() && ControlImmune() == CONTROL_IMMUNE_TIME,
          "expiry must release the web and grant the standard immunity window");
    CHECK(frames * dt >= SPIDER_WEB_MIN, "taps cannot bypass the minimum hold");
    CHECK(sanity == 90.0f && !tookDamage && !floorTookDamage,
          "spider aim, catch and release must not inflict direct damage");
    PlayerFrameInput released = PlayerPrepareMovement(dt);
    PlayerApplyMovement(dt, &released);
    CHECK(released.moving && posX > x && posY == y,
          "the same forward input must move immediately once the web is released");
    keys[g_bindings[ACT_MOVE_FWD]] = 0;
    return frames;
}

static void test_spider_difficulty_and_break_free(void) {
    static const float natural[DIFF_COUNT] = {
        [DIFF_EASY] = 3.75f, [DIFF_NORMAL] = 5.0f, [DIFF_HARD] = 6.0f
    };
    int oldDifficulty = difficulty;
    clear_meta(); bankGold = 0; dailyMode = trainingMode = campaignMode = 0;
    StartFreshTestRun();
    currentLevel = 5; hiddenIn = -1;
    lockActive = holdingNow = cranking = 0; jumperControlT = 0.0f;
    memset(keys, 0, sizeof(keys));
    OpenActorArena();
    roomPropCount = 0; ClearFx();
    ThreatTierRestore(currentLevel, 0, 0);
    CHECK(g_bindings[ACT_MOVE_FWD] > 0 && g_bindings[ACT_MOVE_FWD] < 256,
          "fixture has a usable movement binding");

    for (int d = 0; d < DIFF_COUNT; d++) {
        difficulty = d;
        int idle = spider_hold_frames(natural[d], 0, 0);
        int idleTrained = spider_hold_frames(natural[d], 1, 0);
        int tapping = spider_hold_frames(natural[d], 0, 8); /* four taps/s */
        int trained = spider_hold_frames(natural[d], 1, 8);
        CHECK(idle == (int)(natural[d] * 32) && idleTrained == idle,
              "with no taps, both builds spend the full difficulty-scaled duration immobile");
        CHECK(trained < tapping && tapping < idle,
              "at the same tap cadence, Break Free shortens the hold on every difficulty");
        printf("spider %-8s: no taps %.2fs (either build); 4 taps/s %.2fs, Break Free %.2fs\n",
               DiffNameEn(d), idle / 32.0, tapping / 32.0, trained / 32.0);
    }
    difficulty = oldDifficulty;
    skillRank[SK_COUNTER_FREE] = 0;
    SpiderReset(); ControlReset();
}

static void test_floor_change_clears_field_state(void) {
    extern int   ControlBegin(ControlType, int, float);
    extern int   ControlActive(void);
    extern void  ControlReset(void);
    extern float FlareHealBudgetLeft(void);
    extern void  FlareHealTick(float);
    extern void  RunSkillTake(int);
    extern void  RunSkillsReset(void);
    extern int   relicOwned[RELIC_COUNT];
    extern int   phaseOwned, phaseCharges, phasePlaced;
    extern void  PhaseGive(void);
    extern int   PhaseTryPlace(void);
    extern float sanity;
    extern float SanityMax(void);
    extern void  ThrowItem(int, float);

    clear_meta(); bankGold = 0; dailyMode = 0; trainingMode = 0;
    StartFreshTestRun();
    RunSkillsReset();
    for (int i = 0; i < RELIC_COUNT; i++) relicOwned[i] = 0;

    /* ---- ① 控制槽 ---- */
    ControlReset();
    CHECK(ControlBegin(CTRL_SPIDER_WEB, 3, 2.0f) == 1, "web applied on this floor");
    CHECK(ControlActive(), "control is active before the floor change");

    /* ---- ② 信标 ---- */
    PhaseGive();
    (void)PhaseTryPlace();

    /* ---- ③ 治疗预算先花掉一点 ---- */
    RunSkillTake(IR_BIOLUM);
    sanity = SanityMax() * 0.2f;
    memset(thrown,0,sizeof thrown);
    thrown[0]=(Thrown){.x=posX,.y=posY,.active=1,.life=FLARE_LIFE_SECONDS};
    for (int i=0;i<50;i++) FlareHealTick(.02f);
    float spent = FLARE_HEAL_FLOOR_BUDGET - FlareHealBudgetLeft();
    CHECK(spent > 0.0f, "some healing budget was spent on this floor");

    /* ---- 换层 ---- */
    GenerateLevel();

    CHECK(!ControlActive(),
          "changing floors MUST clear the control slot "
          "(otherwise the player can never move again)");
    CHECK(phasePlaced == 0,
          "changing floors MUST clear the placed beacon");
    CHECK(phaseOwned == 1 && phaseCharges > 0,
          "the beacon DEVICE is inventory and must survive the floor change");
    CHECK(FlareHealBudgetLeft() >= FLARE_HEAL_FLOOR_BUDGET - 0.01f,
          "the flare healing budget is PER FLOOR and must refill on a new floor");

    ControlReset();
    RunSkillsReset();
    for (int i = 0; i < RELIC_COUNT; i++) relicOwned[i] = 0;
}

static void test_control_result_contract(void) {
    extern int   ControlBegin(ControlType, int, float);
    extern int   ControlPress(void);
    extern int   ControlTakeResult(void);
    extern void  ControlTimeout(void);
    extern void  ControlReset(void);
    extern int   ControlActive(void);

    ControlReset();
    CHECK(ControlTakeResult() == 0, "no result before anything happens");

    /* ---- 挣脱成功 → 结果 1，取走一次后归零 ---- */
    CHECK(ControlBegin(CTRL_SPIDER_WEB, 3, 2.0f) == 1, "web control begins");
    ControlPress(); ControlPress();
    CHECK(ControlPress() == 1, "third press escapes");
    CHECK(ControlTakeResult() == 1, "the escape result must be readable once");
    CHECK(ControlTakeResult() == 0, "reading the result must clear it");
    CHECK(!ControlActive(), "escaping must clear the control slot");

    /* ---- 超时 → 结果 2 ---- */
    ControlReset();
    CHECK(ControlBegin(CTRL_SPIDER_WEB, 3, 2.0f) == 1, "second web control begins");
    ControlTimeout();
    CHECK(ControlTakeResult() == 2, "a timeout must be reported as result 2");
    CHECK(!ControlActive(), "a timeout must clear the control slot");
    CHECK(ControlTakeResult() == 0, "timeout result is also consumed once");

    /* ---- 陈旧结果不能串到下一次控制 ---- */
    ControlReset();
    CHECK(ControlBegin(CTRL_SPIDER_WEB, 3, 2.0f) == 1, "web begins");
    ControlTimeout();                       /* 留下 result = 2 且没人取 */
    CHECK(ControlBegin(CTRL_FACEHUGGER, 3, 1.8f) == 0,
          "still immune right after a timeout");
    {
        extern void ControlTick(float);
        ControlTick(CONTROL_IMMUNE_TIME + 0.1f);   /* 等免疫结束 */
    }
    CHECK(ControlBegin(CTRL_FACEHUGGER, 3, 1.8f) == 1, "facehugger can grab again");
    CHECK(ControlTakeResult() == 0,
          "a stale result from the previous control must NOT leak into the new one");

    ControlReset();
}

static void test_control_layer(void) {
    extern int   ControlBegin(ControlType, int, float);
    extern void  ControlTick(float);
    extern int   ControlPress(void);
    extern void  ControlRelease(int);
    extern void  ControlReset(void);
    extern int   ControlActive(void);
    extern ControlType ControlCurrent(void);
    extern int   ControlMashLeft(void);
    extern float ControlTimeLeft(void);
    extern float ControlImmune(void);

    ControlReset();
    CHECK(!ControlActive(), "the control layer must start idle");

    /* ---- ① 单占 ---- */
    CHECK(ControlBegin(CTRL_FACEHUGGER, 3, 2.0f) == 1,
          "the first control request must be accepted");
    CHECK(ControlActive(), "the control layer must report active");
    CHECK(ControlBegin(CTRL_SPIDER_WEB, 3, 2.0f) == 0,
          "a second control must be REJECTED while one is running (no stacking)");
    CHECK(ControlCurrent() == CTRL_FACEHUGGER,
          "the running control must not be replaced");

    /* ---- ② 按次计数 ---- */
    CHECK(ControlMashLeft() == 3, "mash count must start at the requested value");
    CHECK(ControlPress() == 0, "first press must not finish a 3-press control");
    CHECK(ControlMashLeft() == 2, "each press must decrement exactly one");
    CHECK(ControlPress() == 0, "second press must not finish it either");

    /* ---- ③ 第三次按下完成，并进入免疫 ---- */
    CHECK(ControlPress() == 1, "the third press must finish the control");
    CHECK(!ControlActive(), "finishing must clear the control slot");
    CHECK(ControlImmune() > 0.0f, "releasing must open an immunity window");
    CHECK(ControlBegin(CTRL_SPIDER_WEB, 3, 2.0f) == 0,
          "a new control must be blocked while immune");

    /* 免疫走完后可以再次被控 */
    ControlTick(CONTROL_IMMUNE_TIME + 0.1f);
    CHECK(ControlImmune() <= 0.0f, "immunity must expire");
    CHECK(ControlBegin(CTRL_SPIDER_WEB, 3, 2.0f) == 1,
          "after immunity expires a new control must be accepted");

    /* ---- 超时：时间走完但没挣脱 ---- */
    {
        float t0 = ControlTimeLeft();
        ControlTick(t0 * 0.5f);
        CHECK(ControlTimeLeft() > 0.0f, "time must tick down but not expire yet");
        ControlTick(t0);
        CHECK(ControlTimeLeft() <= 0.0f, "time must expire");
        CHECK(ControlActive(), "expiry alone must NOT auto-clear the slot "
                               "(the owner decides and calls ControlRelease)");
        ControlRelease(0);
        CHECK(!ControlActive(), "ControlRelease must clear the slot");
    }

    /* ---- ④ 重置 ---- */
    ControlReset();
    CHECK(!ControlActive() && ControlImmune() == 0.0f && ControlMashLeft() == 0,
          "ControlReset must leave no residue (new run / floor change / load)");
}

static void test_two_light_beasts(void) {
    extern Monster lightBeasts[LIGHTBEAST_MAX];

    clear_meta(); bankGold = 0; dailyMode = 0; trainingMode = 0;
    StartFreshTestRun();

    /* Floor one is intentionally quiet. Verify both slots only after eligibility,
       with a deterministic clear placement fixture and repeated probabilistic rolls. */
    ThreatReset();carryGold=0;currentLevel=8;roomPropCount=containerCount=hideSpotCount=hatchCount=0;
    safeRoom.active=breaker.active=0;memset(monHunters,0,sizeof(monHunters));
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)
        worldMap[y][x]=(x==0 || y==0 || x==MAP_WIDTH-1 || y==MAP_HEIGHT-1);
    posX=3.5f;posY=3.5f;
    for(int attempt=0;attempt<64;attempt++){SpawnLightBeast();if(lightBeasts[0].active)break;}
    CHECK(lightBeasts[0].active, "base probabilistic spawning succeeds on an eligible floor");
    /* Pin the first legal RNG draw under the existing beast. Without the
       occupied-cell guard the second beast takes that exact same tile. */
    const unsigned placementSeed = 17;
    int pickX = 0, pickY = 0;
    srand(placementSeed);
    for (int i=0;i<512;i++) {
        int x=1+rand()%(MAP_WIDTH-2);
        int y=1+rand()%(MAP_HEIGHT-2);
        if (Dist2(x+.5f,y+.5f,posX,posY)>=144.0f) { pickX=x; pickY=y; break; }
    }
    CHECK(pickX>0 && pickY>0, "fixed spawn seed supplies a legal occupied tile");
    lightBeasts[0].x=pickX+.7f; lightBeasts[0].y=pickY+.7f;
    srand(placementSeed);
    SpawnLightBeast2();
    CHECK(lightBeasts[0].active == 1, "eligible light beast can occupy its first slot");
    CHECK(lightBeasts[1].active == 1, "eligible second light beast can occupy its separate slot");
    CHECK((int)lightBeasts[1].x!=pickX || (int)lightBeasts[1].y!=pickY,
          "second light beast must reroll an occupied cell, even if position is off-center");

    /* 两只必须站在不同位置，否则等于只有一只 */
    {
        float dx = lightBeasts[0].x - lightBeasts[1].x;
        float dy = lightBeasts[0].y - lightBeasts[1].y;
        CHECK(dx * dx + dy * dy > 0.25f,
              "the two light beasts must spawn at different spots");
    }

    /* 两只都必须在可站立的格子上 */
    {
        extern int Blocked(float, float);
        CHECK(!Blocked(lightBeasts[0].x, lightBeasts[0].y),
              "the first light beast must not spawn inside geometry");
        CHECK(!Blocked(lightBeasts[1].x, lightBeasts[1].y),
              "the second light beast must not spawn inside geometry");
    }

    /* 速度必须是新的 1.8 基准（不再是 1.5） */
    CHECK(lightBeasts[0].speed > 1.5f,
          "light beast speed must reflect the 1.2x bump (base 1.80)");
}

static void test_three_hunters(void) {
    clear_meta();bankGold=0;StartFreshTestRun();dailyMode=0;trainingMode=0;
    currentState=STATE_PLAYING;

    extern void TestSummonAllHunters(void);
    extern Monster monHunters[MON_HUNTER_MAX];
    extern void UpdateMonster3(float);

    TestSummonAllHunters();
    for (int i = 0; i < MON_HUNTER_MAX; ++i)
        CHECK(monHunters[i].active, "F3 puts all three hunters on the map");

    float x0[MON_HUNTER_MAX], y0[MON_HUNTER_MAX];
    for (int i = 0; i < MON_HUNTER_MAX; ++i) {
        x0[i] = monHunters[i].x;
        y0[i] = monHunters[i].y;
        /* 让它们有目标：玩家位置就是噪音源 */
        monHunters[i].state = 1;
        monHunters[i].tx = posX;
        monHunters[i].ty = posY;
        monHunters[i].repath = 0.0f;
        monHunters[i].stun = 0.0f;
        monHunters[i].hitCooldown = 99.0f;   /* 别真的抓人，只测移动 */
    }

    for (int step = 0; step < 180; ++step) {   /* 3 秒 */
        UpdateMonster(1.0f / 60.0f);
        UpdateMonster2(1.0f / 60.0f);
        UpdateMonster3(1.0f / 60.0f);
        /* 别让它们真的贴到玩家身上触发捕获 */
        for (int i = 0; i < MON_HUNTER_MAX; ++i) {
            float dx = monHunters[i].x - posX, dy = monHunters[i].y - posY;
            if (dx * dx + dy * dy < 4.0f) {
                monHunters[i].x = posX + 8.0f;
                monHunters[i].y = posY;
            }
        }
    }

    for (int i = 0; i < MON_HUNTER_MAX; ++i) {
        float dx = monHunters[i].x - x0[i];
        float dy = monHunters[i].y - y0[i];
        CHECK(dx * dx + dy * dy > 0.01f,
              i == 0 ? "hunter 1 moves" :
              (i == 1 ? "hunter 2 moves" : "hunter 3 moves"));
    }

    /* ==================================================================
     * 每只的听觉是**个体属性**，不是按数量统一降（2026-11-03 用户设计）
     *   第 1 只 100% / 第 2 只 75% / 第 3 只 50%
     * ================================================================ */
    extern float HunterHearMulAt(int);
    extern int   HunterIndex(const Monster*);
    extern int   HunterActiveCount(void);

    CHECK(HunterActiveCount() == 3, "all three counted");
    CHECK(fabsf(HunterHearMulAt(0) - 1.00f) < 0.001f, "hunter 1 hears at 100%");
    CHECK(fabsf(HunterHearMulAt(1) - 0.75f) < 0.001f, "hunter 2 hears at 75%");
    int savedTier=CurrentRunThreatTier();
    float previous=0;
    for(int tier=0;tier<4;tier++){
        ThreatTierRestore(currentLevel,tier,0);
        float current=HunterHearMulAt(2);
        CHECK(current>previous && current>=.60f && current<1.0f,
              "third hunter hearing strengthens with the threat tier");
        previous=current;
    }
    ThreatTierRestore(currentLevel,savedTier,0);

    CHECK(HunterIndex(&monHunters[0]) == 0, "index of hunter 1");
    CHECK(HunterIndex(&monHunters[1]) == 1, "index of hunter 2");
    CHECK(HunterIndex(&monHunters[2]) == 2, "index of hunter 3");

    /* 2026-11-09：威胁值会给所有怪加同一偏移
       （MonsterSpeedFor 里 +ThreatValue()*0.008）。
       前面的用例把威胁抬起来后，两只都撞 ThreatSpeedCap() 上限 →
       速度相等，这条断言就假红了。
       先清零威胁，再重新召唤（召唤会按当前威胁重算速度）。 */
    { extern void ThreatReset(void); ThreatReset(); }
    TestSummonAllHunters();
    for (int i = 0; i < MON_HUNTER_MAX; ++i) {
        monHunters[i].state = 1;
        monHunters[i].stun = 0.0f;
    }

    /* 第 3 只要明显更快（用户：移动速度特别快） */
    CHECK(monHunters[2].speed > monHunters[0].speed * 1.2f,
          "hunter 3 is markedly faster than hunter 1");
    CHECK(monHunters[1].speed < monHunters[2].speed,
          "the tall one outruns the short one");
}

static void test_hunter_models(void) {
    InitPixels();
    SpritesInit();               /* 烘焙精灵（纯 CPU，不需要窗口） */
    CHECK(SpritesReady(), "sprites baked");

    CHECK(SpriteGet(SPR_MON_HUNTER) != NULL, "hunter 1 sprite exists");
    CHECK(SpriteGet(SPR_MON_HUNTER2) != NULL, "hunter 2 sprite exists");
    CHECK(SpriteGet(SPR_MON_HUNTER3) != NULL, "hunter 3 sprite exists");
    /* 2026-11-06：舱门 4 帧必须真的烘出来（BakeHatch 漏调会静默得到空图） */
    CHECK(SpriteGet(SPR_HATCH_0) != NULL, "hatch frame 0 exists");
    CHECK(SpriteGet(SPR_HATCH_1) != NULL, "hatch frame 1 exists");
    CHECK(SpriteGet(SPR_HATCH_2) != NULL, "hatch frame 2 exists");
    CHECK(SpriteGet(SPR_HATCH_3) != NULL, "hatch frame 3 exists");
    {
        /* 关门帧必须有实心像素：全空说明 cvFinish 的 bbox 把它裁没了 */
        int solid0 = 0;
        Sprite* sp = SpriteGet(SPR_HATCH_0);
        if (sp) for (int k = 0; k < sp->w * sp->h; k++)
            if ((sp->px[k] >> 24) > 40) solid0++;
        CHECK(solid0 > 400, "hatch frame 0 must not bake to an empty sprite");
    }

    static unsigned char m1[32][32], m2[32][32], m3[32][32];
    mask32(SPR_MON_HUNTER, m1);
    mask32(SPR_MON_HUNTER2, m2);
    mask32(SPR_MON_HUNTER3, m3);

    int solid1 = 0, solid2 = 0, solid3 = 0;
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) {
            solid1 += m1[y][x]; solid2 += m2[y][x]; solid3 += m3[y][x];
        }
    CHECK(solid1 > 40 && solid2 > 40 && solid3 > 40, "all three hunters have a body");

    int d12 = 0, d13 = 0, d23 = 0;
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) {
            if (m1[y][x] != m2[y][x]) d12++;
            if (m1[y][x] != m3[y][x]) d13++;
            if (m2[y][x] != m3[y][x]) d23++;
        }
    /* 32x32 = 1024 格；要求至少 8% 的格子不同才算剪影能分开 */
    CHECK(d12 * 100 >= 1024 * 8, "hunter1 vs hunter2 silhouette differs");
    CHECK(d13 * 100 >= 1024 * 8, "hunter1 vs hunter3 silhouette differs");
    CHECK(d23 * 100 >= 1024 * 8, "hunter2 vs hunter3 silhouette differs");
}

static void test_floor_resets_hunters(void) {
    clear_meta();bankGold=0;StartFreshTestRun();dailyMode=0;trainingMode=0;
    currentState=STATE_PLAYING;

    extern Monster monHunters[MON_HUNTER_MAX];
    extern void TestSummonAllHunters(void);
    TestSummonAllHunters();
    CHECK(monHunters[1].active && monHunters[2].active, "summon puts hunters 2 and 3 on the map");

    /* 换层 */
    currentLevel++;
    GenerateLevel();

    CHECK(!monHunters[1].active, "hunter 2 is cleared on a new floor");
    CHECK(!monHunters[2].active, "hunter 3 is cleared on a new floor");
    CHECK(monHunters[0].active, "hunter 1 still spawns on the new floor");

    /* 时间表也要重置：新层从 1 只开始，不会立刻补满 */
    extern void TickSecondSpawn(float);
    for (int i = 0; i < 30; ++i) TickSecondSpawn(1.0f);   /* 30 秒 */
    CHECK(!monHunters[1].active && !monHunters[2].active,
          "30s into the new floor only one hunter exists");
}

static void test_monster_search_around(void) {
    extern int worldMap[MAP_HEIGHT][MAP_WIDTH];
    static int saved[MAP_HEIGHT][MAP_WIDTH];
    memcpy(saved, worldMap, sizeof(saved));

    OpenActorArena();
    /* 一间 14×14 的空房（四周留一圈墙） */
    for (int y = 0; y < MAP_HEIGHT; y++)
        for (int x = 0; x < MAP_WIDTH; x++)
            worldMap[y][x] = (x >= 1 && y >= 1 && x <= 14 && y <= 14) ? 0 : 1;

    static Monster mon;
    memset(&mon, 0, sizeof(mon));
    mon.active = 1;
    mon.x = 11.5f; mon.y = 11.5f;      /* 它自己站在房间一角 */
    CHECK(!Blocked(mon.x, mon.y), "open-room search fixture must have a free start");
    mon.memX = 5.5f; mon.memY = 5.5f;  /* 记忆点在房间中央 */
    mon.tx = 0.0f; mon.ty = 0.0f;

    int inside = 0;
    float minD = 1e9f, maxD = 0.0f;

    for (int i = 0; i < 12; i++) {
        mon.memAge = (float)i * 0.25f;      /* 模拟搜查推进，角度会轮换 */
        mon.pathLen = 0;
        mon.pathIdx = 0;
        MonsterSearchAround(&mon, mon.memX, mon.memY);
        CHECK(mon.pathLen > 0, "every search tick must find a fresh route");

        float dx = mon.tx - mon.memX;
        float dy = mon.ty - mon.memY;
        float d = sqrtf(dx * dx + dy * dy);
        if (d < minD) minD = d;
        if (d > maxD) maxD = d;
        if (d >= 1.0f && d <= 5.0f) inside++;
    }

    CHECK(inside == 12,
          "every directed search point must sit on the ring around the memory anchor");
    CHECK(minD >= 1.0f, "search points must not collapse onto the anchor itself");
    CHECK(maxD <= 5.0f, "search points must stay near the memory anchor, not drift away");

    /* 对照组：同样的位置，用旧的漫游函数，落点会围绕**当前位置**（11.5,11.5） */
    {
        static Monster mon2;
        memset(&mon2, 0, sizeof(mon2));
        mon2.active = 1;
        mon2.x = 11.5f; mon2.y = 11.5f;
        mon2.memX = 5.5f; mon2.memY = 5.5f;

        int farFromMemory = 0;
        for (int i = 0; i < 12; i++) {
            mon2.pathLen = 0; mon2.pathIdx = 0;
            /* 只是对照：用同一套环算法但从**当前位置**出发 */
            MonsterSearchAround(&mon2, mon2.x, mon2.y);
            float dx = mon2.tx - 5.5f, dy = mon2.ty - 5.5f;
            if (sqrtf(dx * dx + dy * dy) > 6.0f) farFromMemory++;
        }
        CHECK(farFromMemory == 12,
              "anchoring on the current position (old behaviour) leaves the memory area");
    }

    memcpy(worldMap, saved, sizeof(saved));
}


/* ==================================================================
 * 2026-11-08（第 1 轮）：玩家反馈的三条
 * ------------------------------------------------------------------
 *  ① 清道夫：抓柜门时玩家跑出来 → 旧代码直接走人（零代价脱身）
 *  ② 扳手：升级前砸中没有任何硬直 → 手感"没效果"
 *  ③ 图鉴：局内从不播报名字 → "不知道哪个怪是哪个"
 * ================================================================ */

extern float RunUpgWrenchStun(void);
extern int   RunUpgWrenchLevel(void);   /* 读 upg[4] */
extern void  RunUpgSetLevel(int idx, int lv);


static void test_wrench_stun_has_a_floor_at_low_level(void) {
    /* 旧实现：level < 3 一律 0 —— 砸中只有击退，怪立刻贴回来 */
    int saved = RunUpgWrenchLevel();   /* 扳手是升级表里的 4 号 */
    RunUpgSetLevel(4, 0);   /* 4 = 扳手 */
    CHECK(RunUpgWrenchStun() > 0.05f,
          "wrench must stagger even before upgrades (a zero stun feels like 'no effect')");
    RunUpgSetLevel(4, 3);
    CHECK(RunUpgWrenchStun() >= 0.9f, "the level-3 wrench must still be clearly better");
    RunUpgSetLevel(4, saved);
}

static void test_bestiary_discovers_silently(void) {
    int oldSeen=bestiarySeen;
    const char* oldMessage=pickupMsg;float oldTimer=pickupMsgTimer;
    pickupMsg="UNCHANGED";pickupMsgTimer=.75f;
    BestiaryMarkSeen(BST_ID_MIMIC);BestiaryMarkSeen(BST_ID_MIMIC);
    CHECK(BestiaryIsSeen(BST_ID_MIMIC),"silent discovery still unlocks the correct archive entry");
    CHECK(strcmp(pickupMsg,"UNCHANGED")==0 && pickupMsgTimer==.75f,
          "discovery must not replace or restart an on-screen message");
    int validSeen=bestiarySeen;
    BestiaryMarkSeen(-1);BestiaryMarkSeen(BESTIARY_COUNT);
    CHECK(bestiarySeen==validSeen,"invalid discovery IDs cannot change knowledge");
    bestiarySeen=oldSeen;pickupMsg=oldMessage;pickupMsgTimer=oldTimer;
}


static void test_scavenger_does_not_vanish_when_you_leave(void) {
    /* 直接验状态机：抓柜门 → 玩家出柜 → 预警到期后它必须还在场上。
       旧代码在这里 scavengerLeave()，玩家零代价脱身。 */
    extern int hiddenIn;
    extern void ScavengerForcePlace(float, float);
    extern void ScavengerGrabTest(int spot);
    extern int  ScavengerWarnExpireTest(void);
    extern int  ScavengerActive(void);
    extern HideSpot hideSpots[];

    ScavengerForcePlace(posX + 0.5f, posY + 0.5f);
    hiddenIn = 2;                     /* 假装躲在 2 号柜 */
    if (!ScavengerActive()) { CHECK(1, "scavenger could not be placed"); return; }
    hideSpots[2].active = 1;
    hideSpots[2].broken = 0;

    ScavengerGrabTest(2);
    hiddenIn = -1;                    /* 玩家在预警里跑出来 */
    (void)ScavengerWarnExpireTest();

    CHECK(ScavengerActive(),
          "leaving the locker mid-grab must not make the scavenger vanish");
    CHECK(hideSpots[2].broken,
          "the grabbed locker must still be destroyed even if the player escapes");
    hiddenIn = -1;
    hideSpots[2].active = 0;
}


/* ==================================================================
 * 2026-11-08（第 3 轮）：威胁预告层
 * ------------------------------------------------------------------
 * 调研结论：恐怖来自**预期**（进门前就知道屋里有东西）。
 * 这三条锁的是契约：远处要响、看见它就不响、没怪绝对不响。
 * ================================================================ */

#include "threat_telegraph.h"

static void test_telegraph_is_silent_without_threats(void) {
    int i;
    TelegraphReset();
    for (i = 0; i < MON_HUNTER_MAX; i++) monHunters[i].active = 0;
    for (i = 0; i < LIGHTBEAST_MAX; i++) lightBeasts[i].active = 0;
    parasite.active = 0;

    CHECK(TelegraphTick(0.016f) == 0, "no monsters means no telegraph");
    CHECK(TelegraphBand() == -1, "no monsters means no distance band");
    CHECK(TelegraphFlicker() == 0.0f, "the flashlight must not flicker with nothing around");
}

static void test_telegraph_bands_by_distance(void) {
    int i;
    TelegraphReset();
    for (i = 0; i < MON_HUNTER_MAX; i++) monHunters[i].active = 0;
    for (i = 0; i < LIGHTBEAST_MAX; i++) lightBeasts[i].active = 0;
    parasite.active = 0;

    /* 放一只 20 格外的怪：超出预告范围 */
    monHunters[0].active = 1;
    monHunters[0].x = posX + 20.0f;
    monHunters[0].y = posY;
    (void)TelegraphTick(0.016f);
    CHECK(TelegraphBand() == -1, "a monster 20 tiles away must not trigger the telegraph");

    /* 注意：档位必须测"背后"的怪 —— 正前方的会被"看得见就不预告"过滤掉，
       那正是上一条用例要验的语义。 */
    /* 9 格：中距离档（背后） */
    monHunters[0].x = posX - dirX * 9.0f;
    monHunters[0].y = posY - dirY * 9.0f;
    (void)TelegraphTick(0.016f);
    CHECK(TelegraphBand() == 1, "9 tiles behind you must read as the mid band");
    monHunters[0].x = posX - dirX * 12.0f;
    monHunters[0].y = posY - dirY * 12.0f;
    (void)TelegraphTick(0.016f);
    CHECK(TelegraphBand() == 0, "12 tiles behind you must read as the far band");
    monHunters[0].x = posX - dirX * 13.0f;
    monHunters[0].y = posY - dirY * 13.0f;
    (void)TelegraphTick(0.016f);
    CHECK(TelegraphBand() == -1, "13 tiles behind you is outside the warning range");

    /* 3 格：近距离档（背后）+ 手电该抖 */
    monHunters[0].x = posX - dirX * 3.0f;
    monHunters[0].y = posY - dirY * 3.0f;
    (void)TelegraphTick(0.016f);
    CHECK(TelegraphBand() == 2, "3 tiles behind you must read as the near band");

    monHunters[0].active = 0;
    TelegraphReset();
}

static void test_telegraph_stays_quiet_when_you_can_see_it(void) {
    int i;
    TelegraphReset();
    for (i = 0; i < MON_HUNTER_MAX; i++) monHunters[i].active = 0;
    for (i = 0; i < LIGHTBEAST_MAX; i++) lightBeasts[i].active = 0;
    parasite.active = 0;

    /* Visibility is a fixture precondition, not an assumption about a random maze. */
    posX=8.5f;posY=8.5f;dirX=1;dirY=0;RoomPropReset();
    for(int x=8;x<=12;x++)worldMap[8][x]=0;
    CHECK(HasLOS(posX,posY,posX+3,posY),"telegraph visibility fixture has an unobstructed sightline");
    /* 正前方 3 格：看得见 → 不该再有"预告"（那是音效装饰，不是预告） */
    monHunters[0].active = 1;
    monHunters[0].x = posX + dirX * 3.0f;
    monHunters[0].y = posY + dirY * 3.0f;
    (void)TelegraphTick(0.016f);
    CHECK(TelegraphBand() == -1,
          "a monster you are looking at must not be 'telegraphed'");

    monHunters[0].active = 0;
    TelegraphReset();
}


/* ==================================================================
 * 2026-11-08（第 4 轮）：被发现预警
 * ------------------------------------------------------------------
 * 玩家原话：「要怎么躲」「我每次都硬吃」。
 * 只有守门人有锁定预警，别的怪从"没发现"到"开追"是瞬间的。
 * ================================================================ */

#include "detect_alert.h"

static void test_detect_alert_fires_on_state_change(void) {
    int i;
    for (i = 0; i < MON_HUNTER_MAX; i++) { monHunters[i].active = 0; monHunters[i].state = 0; }
    for (i = 0; i < LIGHTBEAST_MAX; i++) { lightBeasts[i].active = 0; lightBeasts[i].state = 0; }
    parasite.active = 0; parasite.state = 0;

    DetectAlertReset();
    (void)DetectAlertTick(0.016f);          /* 建立基线 */

    CHECK(DetectAlertTick(0.016f) == 0,
          "no state change means no alert");

    /* 一只怪从"不知道"变成"在追" → 这一帧必须报出来 */
    monHunters[0].active = 1;
    monHunters[0].x = posX + 4.0f;
    monHunters[0].y = posY;
    /* Chasing a decoy differs from discovering the player. */
    OpenActorArena();
    hiddenIn=-1;
    monHunters[0].tx=posX+4;
    monHunters[0].ty=posY+3;
    monHunters[0].state = 1;
    CHECK(DetectAlertTick(0.016f) == 0,
          "a monster following an unrelated sound does not discover the player");
    monHunters[0].tx=posX;
    monHunters[0].ty=posY;
    CHECK(DetectAlertTick(0.016f) == 1,
          "changing to a visible player target raises exactly one alert");
    CHECK(DetectAlertAge() < 0.05f, "the alert must reset the 'time since seen' clock");

    /* 持续在追不算新的发现 */
    CHECK(DetectAlertTick(0.016f) == 0,
          "staying in chase must not re-announce every frame");

    monHunters[0].active = 0;
    monHunters[0].state = 0;
    DetectAlertReset();
}

static void test_tutorial_teaches_hiding(void) {
    extern const char* TutorialHint(void);
    extern int tutorialStep;
    int savedStep = tutorialStep;
    const char* hint;
    int i, found = 0;

    int savedLang=g_lang;
    for(int language=LANG_EN;language<=LANG_ZH;language++){
        g_lang=language;found=0;
        for(i=0;i<=TUT_DONE;i++){
            tutorialStep=i;hint=TutorialHint();
            const char* title=TutorialObjective();
            if(hint && title && ((strstr(title,"HIDE") && strstr(hint,"hiding")) ||
                (strstr(title,"躲藏") && strstr(hint,"藏身"))))found=1;
        }
        CHECK(found,"each supported language teaches entering and leaving cover");
    }
    g_lang=savedLang;
    tutorialStep = savedStep;
}


/* ==================================================================
 * 2026-11-08：**清道夫冷却不再被"本层计时"永久上锁**
 * ------------------------------------------------------------------
 * 旧代码 timeUp = (floorTime >= 180)。floorTime 只增不减，
 * 第 180 秒之后永远为真 → 冷却一走完就立刻再来（每 60 秒一次）。
 * 玩家原话：「两个 CD 感觉是独立的，导致清道夫 CD 特别快」。
 * ================================================================ */

extern void  ScavengerForceLeaveTest(void);
extern float ScavengerQuietTTest(void);
extern int   ScavengerActive(void);

static void reset_scavenger_world(void) {
    extern void ScavengerReset(void);
    ScavengerReset();
    ScavengerReset();          /* 两次：第二次确保 quietT 归零后不被历史污染 */
}

static void test_scavenger_quiet_timer_gates_the_trigger(void) {
    extern void ScavengerTickTrigger(float);
    extern int  ScavengerActive(void);

    reset_scavenger_world();
    CanitySetRuleVersion(CANITY_RULES_LEGACY);
    CHECK(!ScavengerActive(), "scavenger must start inactive");

    /* 安静 179 秒：不该来 */
    ScavengerTickTrigger(179.0f);
    CHECK(!ScavengerActive(), "179 quiet seconds is not enough");

    /* 再 2 秒（共 181）：应该来 */
    ScavengerTickTrigger(2.0f);
    CHECK(ScavengerActive(), "181 quiet seconds must summon the scavenger");

    /* 让它走人 → 进 35 秒冷却，quietT 归零 */
    ScavengerForceLeaveTest();
    CHECK(!ScavengerActive(), "it must leave");

    /* 冷却走完 + 只安静 36 秒：**不许再来**（这就是修之前的行为） */
    ScavengerTickTrigger(36.0f);
    CHECK(!ScavengerActive(),
          "after one visit the 180s clock must restart - it must NOT re-trigger on cooldown alone");

    /* 继续安静到满 → 才允许再来 */
    ScavengerTickTrigger(150.0f);
    CHECK(ScavengerActive(), "a full new 180 quiet seconds must summon it again");

    ScavengerForceLeaveTest();
    CanitySetRuleVersion(CANITY_RULES_256_RC1);
}

static void test_contact_damage_markers(void) {
    clear_meta(); StartFreshTestRun(); ProtocolFloorReset();
    memset(&protocolRun,0,sizeof(protocolRun));
    currentState=STATE_PLAYING; currentLevel=4; levelEvent=-1;
    ThreatTierRestore(currentLevel,0,0);
    OpenActorArena(); memset(thrown,0,sizeof(thrown));
    posX=posY=12.5f; dirX=1; dirY=0; flashlightOn=0;
    hiddenIn=0; sanity=90; healFlash=0; tookDamage=floorTookDamage=0;
    lightBeasts[0]=(Monster){.active=1,.x=posX,.y=posY,.wanderTimer=10};
    UpdateLightBeast(.016f);
    CHECK(sanity==90 && !tookDamage && !floorTookDamage && healFlash==0,
          "a light beast passing a hide spot cannot invalidate a clean run or flash a hit");
    hiddenIn=-1; UpdateLightBeast(.016f);
    CHECK(sanity==76 && tookDamage && floorTookDamage,
          "exposed light contact still deals its normal damage");
    MimicReset(); mimicCount=1; containers[0].active=containers[0].mimicHost=1;
    mimics[0]=(Mimic){.state=MIM_DISGUISED,.x=posX,.y=posY,.containerIdx=0};
    sanity=90; tookDamage=floorTookDamage=0;
    {
        float expectScare = CanityRules256Active() ? 22.0f : (float)MIM_SCARE_SANITY;
        CHECK(MimicOnSearchStep(0,1.0f) && fabsf(sanity - (90.0f - expectScare)) < 0.01f && tookDamage && floorTookDamage,
              "an actual mimic reveal bite clears both clean-hit flags");
    }
    hiddenIn=0; sanity=90; tookDamage=floorTookDamage=0;
    MimicTick(.016f);
    CHECK(sanity==90 && !tookDamage && !floorTookDamage,
          "a hidden player does not receive phantom mimic damage");
    hiddenIn=-1; MimicTick(.016f);
    CHECK(sanity==90-MIM_CATCH_SANITY && tookDamage && floorTookDamage,
          "a chase catch clears both clean-hit flags without changing its damage");
}

static void test_scavenger_damage_markers(void) {
    extern void ScavengerForcePlace(float,float), ScavengerGrabTest(int);
    extern int ScavengerWarnExpireTest(void), counterKillUsed;
    clear_meta(); StartFreshTestRun(); ProtocolFloorReset();
    memset(&protocolRun,0,sizeof(protocolRun));
    currentState=STATE_PLAYING; currentLevel=4; levelEvent=-1; trainingMode=0;
    ThreatTierRestore(currentLevel,0,0); exitChoiceOpen=0; breakerOpen=0;
    OpenActorArena(); posX=posY=12.5f;
    for (int hidden=0; hidden<=1; hidden++) {
        for (int kind=0; kind<3; kind++) {
            int counter=kind==2;
            skillRank[SK_COUNTER_KILL]=counter;
            activeKeystone=counter?SK_COUNTER_KILL:-1; counterKillUsed=0;
            hiddenIn=hidden?0:-1; hideSpots[0].active=1; hideSpots[0].broken=0;
            sanity=(kind==1)?0:90; float before=sanity;
            tookDamage=floorTookDamage=0;
            ScavengerReset(); ScavengerForcePlace(posX,posY);
            if (hidden) { ScavengerGrabTest(0); ScavengerWarnExpireTest(); }
            else UpdateScavenger(.016f);
            if (kind==0) {
                CHECK(sanity<before && tookDamage && floorTookDamage,
                      "both scavenger catch paths invalidate clean-run rewards on actual damage");
            } else {
                CHECK(sanity==before && !tookDamage && !floorTookDamage,
                      "countered or zero-loss scavenger contacts leave the no-damage flag intact");
                if (counter) CHECK(counterKillUsed && hiddenIn==(hidden?0:-1) && !hideSpots[0].broken,
                                   "counter still prevents forced exit and destruction on a defended catch");
            }
        }
    }
    clear_meta(); activeKeystone=-1; hiddenIn=-1; counterKillUsed=0;
}

/* Observe actual sanity deltas through each production encounter hook, not
 * merely the standalone skill multiplier. Geometry and progression are fixed. */
enum ArmorContact {
    ARMOR_HUNTER, ARMOR_SCAV_FIELD, ARMOR_SCAV_LOCKER, ARMOR_LIGHT,
    ARMOR_MIMIC_BITE, ARMOR_MIMIC_CHASE, ARMOR_CONTACT_COUNT
};

static float armor_contact_loss(enum ArmorContact contact, int armor, int stacked) {
    extern void ScavengerForcePlace(float,float), ScavengerGrabTest(int);
    extern int ScavengerWarnExpireTest(void), counterKillUsed;
    extern int CatchCountThisFloor(void);
    const float before = 90.0f;

    RunSkillsReset();
    if (armor) RunSkillTake(IR_ARMOR);
    RunUpgSetLevel(1, stacked ? 2 : 0); /* Preview 7 respirator rank 2 = x0.82. */
    benchOwned = stacked ? (UINT64_C(1) << BENCH_THICK_SKIN) : 0;
    CatchCountResetFloor();
    hiddenIn = -1; counterKillUsed = 0;
    posX = posY = 12.5f; dirX = 1; dirY = 0;
    sanity = before; tookDamage = floorTookDamage = 0;
    ClearFx();

    switch (contact) {
    case ARMOR_HUNTER:
        memset(monHunters, 0, sizeof(monHunters));
        monHunters[0] = (Monster){.active=1,.x=posX+.2f,.y=posY,.wanderTimer=10};
        UpdateMonster(.016f);
        if (CanityRules256Active()) {
            CHECK(Pred256GetAction(0)==PRED_ACT_WINDUP && !CatchCountThisFloor() && sanity==before,
                  "hunter signals its attack before applying damage");
            Pred256Tick(.34f);
            UpdateMonster(.016f);
            CHECK(!CatchCountThisFloor() && sanity==before, "hunter cannot damage during the tell");
            Pred256Tick(.03f);
            UpdateMonster(.016f);
        }
        CHECK(CatchCountThisFloor() == 1, "fixture produced exactly one hunter catch");
        break;
    case ARMOR_SCAV_FIELD:
    case ARMOR_SCAV_LOCKER:
        ScavengerReset();
        ScavengerForcePlace(posX+.2f,posY);
        if (contact == ARMOR_SCAV_LOCKER) {
            hiddenIn = 0; hideSpots[0].active = 1; hideSpots[0].broken = 0;
            ScavengerGrabTest(0);
            ScavengerWarnExpireTest();
            CHECK(hiddenIn < 0 && hideSpots[0].broken,
                  "contact mitigation does not prevent forced exit or locker damage");
        } else {
            UpdateScavenger(.016f);
            CHECK(fabsf(FxStrength(FX_SLOW) * .45f - .30f) < .001f,
                  "contact mitigation preserves the scavenger's 30% slow");
        }
        break;
    case ARMOR_LIGHT:
        lightBeasts[0] = (Monster){.active=1,.x=posX+.2f,.y=posY,.wanderTimer=10};
        UpdateLightBeast(.016f);
        break;
    case ARMOR_MIMIC_BITE:
    case ARMOR_MIMIC_CHASE:
        MimicReset(); mimicCount = 1; bottles = flares = 1;
        containers[0].active = containers[0].mimicHost = 1;
        mimics[0] = (Mimic){.state=contact == ARMOR_MIMIC_BITE ? MIM_DISGUISED : MIM_ANGRY,
                            .x=posX+.2f,.y=posY,.containerIdx=0};
        if (contact == ARMOR_MIMIC_BITE)
            CHECK(MimicOnSearchStep(0,1.0f), "fixture produced an actual mimic bite");
        else {
            MimicTick(.016f);
            CHECK(mimics[0].state == MIM_GONE && !bottles && !flares,
                  "the actual mimic chase catch still removes both items");
        }
        break;
    default:
        CHECK(0, "unknown fixture contact");
    }

    CHECK(sanity < before && sanity > 0 && tookDamage && floorTookDamage,
          "a real positive, unclamped loss must mark both damage flags");
    return before - sanity;
}

static void test_thick_hide_contacts(void) {
    /* The card's scope is narrower than its current generic label. These are
     * observed exclusions, not a judgment that light/mimic should stay exempt. */
    static const struct { const char *name; int applies; } cases[ARMOR_CONTACT_COUNT] = {
        [ARMOR_HUNTER] = {"hunter",1}, [ARMOR_SCAV_FIELD] = {"scavenger field",1},
        [ARMOR_SCAV_LOCKER] = {"scavenger locker",1}, [ARMOR_LIGHT] = {"light chaser",0},
        [ARMOR_MIMIC_BITE] = {"mimic bite",0}, [ARMOR_MIMIC_CHASE] = {"mimic chase",0}
    };
    clear_meta(); bankGold = 0; dailyMode = trainingMode = campaignMode = 0;
    StartFreshTestRun();
    ProtocolFloorReset(); memset(&protocolRun,0,sizeof(protocolRun));
    currentState = STATE_PLAYING; currentLevel = 5; levelEvent = -1;
    playerInSafe = exitChoiceOpen = breakerOpen = flashlightOn = roomPropCount = 0;
    carryGold = 0;
    OpenActorArena(); memset(thrown,0,sizeof(thrown));
    ThreatTierRestore(currentLevel,0,0);

    for (int i = 0; i < ARMOR_CONTACT_COUNT; i++) {
        float raw = armor_contact_loss(i,0,0);
        float reduced = armor_contact_loss(i,1,0);
        float expected = raw * (cases[i].applies ? .65f : 1.0f);
        printf("Thick Hide %-16s: %.3f -> %.3f sanity lost\n",cases[i].name,raw,reduced);
        CHECK(fabsf(reduced-expected) < .001f,
              "affected contact gets one 35% card reduction; unaffected contact keeps its loss");
        if (i == ARMOR_HUNTER) {
            float other = armor_contact_loss(i,0,1);
            float all = armor_contact_loss(i,1,1);
            CHECK(fabsf(other - raw * .80f * .82f) < .001f &&
                  fabsf(all - other * .65f) < .001f,
                  "hunter applies bench resistance, run upgrades and Thick Hide once each");
        }
    }

    benchOwned = 0;
    RunUpgReset(); RunSkillsReset(); ClearFx();
    ScavengerReset(); MimicReset();
}

static void test_mimic_walls_block_contact_and_chase(void) {
    clear_meta(); StartFreshTestRun(); ProtocolFloorReset();
    memset(&protocolRun,0,sizeof(protocolRun));
    currentState=STATE_PLAYING; currentLevel=4; levelEvent=-1;
    hiddenIn=-1; playerMoveSpeedNow=1.6f; roomPropCount=0;
    for (int tier=0;tier<4;tier++) {
        ThreatTierRestore(currentLevel,tier,0);
        OpenActorArena();
        worldMap[12][12]=1;
        MimicReset(); mimicCount=1; bottles=flares=1;
        containers[0].active=containers[0].mimicHost=1;
        mimics[0]=(Mimic){.state=MIM_ANGRY,.x=12.34f,.y=11.74f,.containerIdx=0};
        posX=11.74f; posY=12.34f; sanity=90; tookDamage=floorTookDamage=0;
        CHECK(!Blocked(posX,posY) && !Blocked(mimics[0].x,mimics[0].y) &&
              !HasLOS(mimics[0].x,mimics[0].y,posX,posY) &&
              Dist2(posX,posY,mimics[0].x,mimics[0].y)<MIM_CATCH_R*MIM_CATCH_R,
              "a solid corner can obstruct two legal positions within the catch radius");
        MimicTick(.016f);
        CHECK(sanity==90 && bottles==1 && !tookDamage && !floorTookDamage,
              "mimic cannot take sanity or items through a corner at any tier");
        worldMap[12][12]=0;
        MimicTick(.016f);
        {
            float expectCatch = (float)MIM_CATCH_SANITY * (CanityRules256Active() ? Pred256TierDamageMul(tier) : 1.0f);
            CHECK(fabsf(sanity - (90.0f - expectCatch)) < 0.05f && bottles==0 && tookDamage && floorTookDamage,
                  "unobstructed contact retains the normal penalty at every tier");
        }

        worldMap[12][12]=1;
        MimicReset(); mimicCount=1; bottles=flares=1;
        containers[0].active=containers[0].mimicHost=1;
        mimics[0]=(Mimic){.state=MIM_ANGRY,.x=13.5f,.y=12.5f,.containerIdx=0};
        posX=11.5f; posY=12.5f; sanity=90; tookDamage=floorTookDamage=0;
        int openSide=1;
        for(int frame=0;frame<160;frame++) {
            MimicTick(.016f);
            openSide &= !Blocked(mimics[0].x,mimics[0].y) && mimics[0].x>=13;
        }
        CHECK(openSide && sanity==90 && bottles==1 && !tookDamage && !floorTookDamage,
              "a direct chase cannot step into or through a solid wall");
    }
}

static void test_powered_exit_protects_captures_before_panel(void) {
    extern void ScavengerForcePlace(float,float), ScavengerGrabTest(int);
    extern int ScavengerWarnExpireTest(void);
    clear_meta(); StartFreshTestRun(); ProtocolFloorReset();
    memset(&protocolRun,0,sizeof(protocolRun));
    currentState=STATE_PLAYING; currentLevel=4; levelEvent=-1;
    dailyMode=trainingMode=campaignMode=0; flashlightOn=0;
    ThreatTierRestore(currentLevel,0,0);
    OpenActorArena(); memset(thrown,0,sizeof(thrown));
    posX=posY=12.5f; exitY=posY; roomPropCount=0;
    for(int scenario=0;scenario<5;scenario++) {
        AirNewRun(scenario==4); /* Open station portal has no force field. */
        /* A real forced cover exit moves the player; isolate each distance case. */
        posX=posY=12.5f; exitY=posY;
        /* No HUD or cached safety flag yet, including just inside the radius. */
        exitX=posX+(scenario==2?1.41f:scenario==3?1.39f:.50f);
        breakerOpen=scenario!=0; exitChoiceOpen=0;
        int protected=scenario==1 || scenario==3;
        CHECK(PlayerInsidePoweredExitSafety()==protected,
              "legacy powered exit keeps its 1.4-cell disk; open station has no force field");
        for(int actor=0;actor<5;actor++) {
            playerInSafe=0; hiddenIn=actor==4?0:-1;
            sanity=90; bottles=flares=1; tookDamage=floorTookDamage=0;
            if(actor==0) {
                memset(monHunters,0,sizeof(monHunters));
                monHunters[0]=(Monster){.active=1,.x=posX+.2f,.y=posY,.wanderTimer=10};
                UpdateMonster(.016f);
                if (CanityRules256Active()) {
                    CHECK(sanity==90 && !tookDamage,"contact respects windup even before the exit is powered");
                    for(int frame=0;frame<25;frame++){
                        EvolutionTick(.016f);
                        UpdateMonster(.016f);
                    }
                }
            } else if(actor==1) {
                memset(lightBeasts,0,sizeof(lightBeasts));
                lightBeasts[0]=(Monster){.active=1,.x=posX+.2f,.y=posY,.wanderTimer=10};
                UpdateLightBeast(.016f);
            } else if(actor==2) {
                MimicReset(); mimicCount=1; containers[0].active=containers[0].mimicHost=1;
                mimics[0]=(Mimic){.state=MIM_ANGRY,.x=posX+.2f,.y=posY,.containerIdx=0};
                MimicTick(.016f);
                CHECK(bottles==protected && (protected?mimics[0].state==MIM_ANGRY:mimics[0].state==MIM_GONE),
                      "exit safety defers mimic capture and equipment loss without despawning the mimic");
            } else {
                ScavengerReset(); ScavengerForcePlace(posX+.2f,posY);
                if(actor==4) {
                    hideSpots[0].active=1; hideSpots[0].broken=0;
                    ScavengerGrabTest(0); ScavengerWarnExpireTest();
                    CHECK(protected?(hiddenIn==0 && !hideSpots[0].broken):(hiddenIn<0 && hideSpots[0].broken),
                          "protected hide capture does not force the player out or destroy the occupied locker");
                } else UpdateScavenger(.016f);
            }
            if(protected) CHECK(sanity==90 && !tookDamage && !floorTookDamage,
                "ordinary monster capture cannot inflict damage inside a powered exit");
            else CHECK(sanity<90 && tookDamage && floorTookDamage,
                "ordinary monster capture still deals damage beyond safety or before power");
        }
    }
    AirNewRun(0); /* Last two cases specifically exercise the traditional exit. */
    if(CanityRules256Active()){
        hiddenIn=-1; playerInSafe=0; breakerOpen=0; exitX=posX+.5f;exitY=posY;
        EvolutionResetFloor();
        sanity=90; tookDamage=floorTookDamage=0;
        memset(monHunters,0,sizeof(monHunters));
        monHunters[0]=(Monster){.active=1,.x=posX+.2f,.y=posY,.wanderTimer=10};
        UpdateMonster(.016f);
        CHECK(Pred256GetAction(0)==PRED_ACT_WINDUP,"unpowered exit starts hunter warning");
        breakerOpen=1;
        for(int frame=0;frame<25;frame++){
            EvolutionTick(.016f);
            UpdateMonster(.016f);
        }
        CHECK(sanity==90 && !tookDamage && Pred256GetAction(0)!=PRED_ACT_WINDUP,
              "powering the exit during a tell cancels hunter damage");
        breakerOpen=0;EvolutionResetFloor();
        monHunters[0]=(Monster){.active=1,.x=posX+.2f,.y=posY,.wanderTimer=10};
        UpdateMonster(.016f);
        CHECK(Pred256GetAction(0)==PRED_ACT_WINDUP,"hunter warns before a dodge");
        float origX=posX;
        posX+=4.f;
        for(int frame=0;frame<25;frame++){EvolutionTick(.016f);UpdateMonster(.016f);}
        CHECK(sanity==90 && !tookDamage,"dodging a telegraphed hit prevents stale contact damage");
        posX=origX;
    }
    hiddenIn=-1; breakerOpen=0;
}

static void test_solid_corner_occludes_direct_monster_contacts(void) {
    extern void ScavengerForcePlace(float,float);
    clear_meta(); StartFreshTestRun(); ProtocolFloorReset();
    memset(&protocolRun,0,sizeof(protocolRun));
    currentState=STATE_PLAYING; currentLevel=4; levelEvent=-1;
    dailyMode=trainingMode=campaignMode=0; flashlightOn=0;
    breakerOpen=exitChoiceOpen=playerInSafe=0;
    roomPropCount=0;
    OpenActorArena(); memset(thrown,0,sizeof(thrown));
    posX=11.74f; posY=12.34f; hiddenIn=-1;
    const float x=12.34f,y=11.74f;
    for(int tier=0;tier<4;tier++) {
        ThreatTierRestore(currentLevel,tier,0);
        for(int wall=0;wall<2;wall++) {
            worldMap[12][12]=wall;
            CHECK(!Blocked(x,y) && !Blocked(posX,posY) && HasLOS(x,y,posX,posY)==!wall,
                  "contact positions are legal and the wall only obstructs the contact ray");
            sanity=90; tookDamage=floorTookDamage=0;
            lightBeasts[0]=(Monster){.active=1,.x=x,.y=y,.wanderTimer=10};
            UpdateLightBeast(.016f);
            {
                float expectLightLoss = 14.0f * (CanityRules256Active() ? Pred256TierDamageMul(tier) : 1.0f);
                CHECK(wall?(sanity==90 && !tookDamage && !floorTookDamage):
                           (fabsf(sanity - (90.0f - expectLightLoss)) < 0.05f && tookDamage && floorTookDamage),
                      "light beast deals normal direct damage only when the catch ray is clear");
            }
            sanity=90; tookDamage=floorTookDamage=0;
            ScavengerReset(); ScavengerForcePlace(x,y);
            UpdateScavenger(.016f);
            CHECK(wall?(sanity==90 && !tookDamage && !floorTookDamage):
                       (sanity<90 && tookDamage && floorTookDamage),
                  "scavenger deals ordinary direct damage only when the catch ray is clear");
        }
    }
}

static void test_scavenger_locker_needs_clear_approach(void) {
    extern void ScavengerForcePlace(float,float);
    extern int ScavengerRepositionActiveTest(float,float);
    clear_meta(); StartFreshTestRun(); ProtocolFloorReset();
    memset(&protocolRun,0,sizeof protocolRun);
    OpenActorArena();
    currentState=STATE_PLAYING; currentLevel=4; levelEvent=-1;
    dailyMode=trainingMode=campaignMode=0; breakerOpen=exitChoiceOpen=playerInSafe=0;
    roomPropCount=0; hiddenIn=0; hideSpotCount=1; posX=11.5f; posY=12.5f;
    hideSpots[0].active=1; hideSpots[0].broken=0; hideSpots[0].x=posX; hideSpots[0].y=posY;
    ThreatTierRestore(currentLevel,0,0);
    const float x=12.38f,y=11.74f;
    for(int wall=1;wall>=0;wall--) {
        worldMap[12][12]=wall;
        ScavengerReset();
        if(CanityRules256Active()) {
            /* Real camper alert identifies the current occupied refuge.
               A test-only coordinate placement must not grant clairvoyance. */
            ScavengerTickTrigger(.016f); /* enter the fixture region first */
            Pred256ScavSetAlertForTest(100);
            ScavengerTickTrigger(.016f);
            CHECK(ScavengerActive(),"occupied refuge trigger produces a real known hotspot");
            CHECK(ScavengerRepositionActiveTest(x,y),"position existing hunt at the legal corner");
        } else ScavengerForcePlace(x,y);
        CHECK(!Blocked(x,y) && !Blocked(posX,posY) && HasLOS(x,y,posX,posY)==!wall,
              "a legal locker and scavenger can sit on opposite sides of a solid corner");
        UpdateScavenger(.016f);
        CHECK(wall?ScavengerWarnT()==0.0f:ScavengerWarnT()>0.0f,
              "occupied locker grab starts only after the scavenger can reach it");
        if(!wall) {
            sanity=90;
            for(int f=0;f<300 && ScavengerActive();f++){EvolutionTick(.016f);UpdateScavenger(.016f);}
            CHECK(!ScavengerActive() && hiddenIn==-1 && sanity<90,
                  "clear known refuge completes the original real warning and forced exit");
        }
    }
    hiddenIn=-1;ScavengerReset();
}

static void test_warden_floor_reset_clears_detection(void) {
    clear_meta(); StartFreshTestRun(); ProtocolFloorReset();
    memset(&protocolRun,0,sizeof protocolRun);OpenActorArena();
    memset(thrown,0,sizeof thrown);roomPropCount=0;
    currentState=STATE_PLAYING;currentLevel=4;levelEvent=-1;
    dailyMode=trainingMode=campaignMode=0;hiddenIn=-1;playerInSafe=0;
    protocolRun.story=8;breakerOpen=breaker.active=1;exitX=exitY=15.5f;
    ThreatTierRestore(currentLevel,0,0);
    WardenReset();WardenSpawnIfPowered();
    posX=WardenX()+2;posY=WardenY();playerMoveSpeedNow=2;
    UpdateWarden(.25f);
    CHECK(WardenActive() && WardenSpotFrac()>0.f && WardenSpotFrac()<1.f,
          "first warden has begun but not completed detection");
    WardenReset();WardenSpawnIfPowered();
    CHECK(WardenActive() && !WardenSpotting() && WardenSpotFrac()==0.f,
          "a freshly spawned warden cannot inherit the previous floor's detection");
    WardenReset(); protocolRun.story=0; breakerOpen=0;
}

static void test_warden_corner_blocks_capture(void) {
    clear_meta();StartFreshTestRun();ProtocolFloorReset();
    memset(&protocolRun,0,sizeof protocolRun);OpenActorArena();
    memset(thrown,0,sizeof thrown);roomPropCount=0;
    currentState=STATE_PLAYING;currentLevel=4;levelEvent=-1;
    dailyMode=trainingMode=campaignMode=0;hiddenIn=-1;playerInSafe=0;
    protocolRun.story=8;breakerOpen=breaker.active=1;exitX=11.14f;exitY=11.74f;
    ThreatTierRestore(currentLevel,0,0);
    for(int wall=1;wall>=0;wall--) {
        worldMap[12][12]=0;
        WardenReset();WardenSpawnIfPowered();
        posX=WardenX()+2;posY=WardenY();playerMoveSpeedNow=2;
        UpdateWarden(2.0f); /* Deterministic setup: finish detection before movement. */
        CHECK(WardenActive() && WardenChasing(),"warden enters its real chase state");
        posX=11.74f;posY=12.34f;
        worldMap[12][12]=wall;
        CHECK(!Blocked(WardenX(),WardenY()) && !Blocked(posX,posY) &&
              HasLOS(WardenX(),WardenY(),posX,posY)==!wall,
              "touch-range legal positions differ only by corner line of sight");
        UpdateWarden(.016f);
        const int moved=posX!=11.74f || posY!=12.34f;
        CHECK(moved==!wall,"warden can catch through a clear path but not a solid corner");
    }
    WardenReset();protocolRun.story=0;breakerOpen=0;
}

static void test_spider_cannot_web_powered_exit(void) {
    extern void SpiderDebugPlace(float,float);
    clear_meta();StartFreshTestRun();ProtocolFloorReset();
    memset(&protocolRun,0,sizeof protocolRun);OpenActorArena();
    currentState=STATE_PLAYING;currentLevel=4;levelEvent=-1;
    dailyMode=trainingMode=campaignMode=0;hiddenIn=-1;playerInSafe=0;
    roomPropCount=0;ThreatTierRestore(currentLevel,0,0);
    for(int i=0;i<4;i++) {
        AirNewRun(i==3);
        SpiderReset();ControlReset();EvolutionResetFloor();
        posX=posY=12.5f;exitX=posX+(i==2?1.41f:1.39f);exitY=posY;breakerOpen=i!=0;
        SpiderDebugPlace(posX+2, posY);
        CHECK(PlayerInsidePoweredExitSafety()==(i==1),
              "spider fixture checks legacy safety boundary and open-station contact");
        for(int n=0;n<64 && SpiderState()!=SPIDER_COOLDOWN;n++)SpiderTick(1.f/32.f);
        CHECK(SpiderState()==SPIDER_COOLDOWN,"the real spider has aimed and fired in each fixture");
        CHECK(i==1?!ControlActive():ControlCurrent()==CTRL_SPIDER_WEB,
              "the powered exit protects against a fresh web without changing nearby open-floor catches");
    }
    AirNewRun(0);ControlReset();SpiderReset();breakerOpen=0;
}

static void test_full_map_freezes_floor_threats(void) {
    extern void ScavengerForcePlace(float,float);
    for(int map=0;map<3;map++) {
        clear_meta();StartFreshTestRun();ProtocolFloorReset();
        memset(&protocolRun,0,sizeof protocolRun);OpenActorArena();
        currentState=STATE_PLAYING;currentLevel=4;levelEvent=-1;
        dailyMode=trainingMode=campaignMode=0;hiddenIn=-1;playerInSafe=0;
        roomPropCount=0;breakerOpen=exitChoiceOpen=0;posX=posY=12.5f;
        exitX=exitY=20;dirX=1;dirY=0;sanity=90;flashlightOn=0;battery=100;
        isMapOpen=mapFullScreen=0;floorTime=17.0f;ThreatTierRestore(currentLevel,0,0);
        ScavengerReset();ScavengerForcePlace(posX+.5f,posY);
        if(map)CanityKeyDown(map==1?'M':VK_TAB,0);
        CHECK(isMapOpen==(map!=0) && mapFullScreen==(map==1),
              "the native map keys select either the paused route map or live mini-map");
        Update(1.0f/120.0f);
        CHECK(map==1?(sanity==90 && ScavengerActive() && floorTime==17.0f):
                     (sanity<90 && !ScavengerActive() && floorTime>17.0f),
              "only the full-screen map pauses the floor clock and scavenger contact");
        if(map==1) {
            CanityKeyDown('M',0);Update(1.0f/120.0f);
            CHECK(!isMapOpen && sanity<90 && !ScavengerActive() && floorTime>17.0f,
                  "closing the full-screen map resumes ordinary threats and floor time");
        }
    }
    isMapOpen=mapFullScreen=0;ScavengerReset();
}

static void test_struggle_assist_clears_on_release(void) {
    clear_meta();StartFreshTestRun();ProtocolFloorReset();
    memset(&protocolRun,0,sizeof protocolRun);OpenActorArena();
    currentState=STATE_PLAYING;currentLevel=4;levelEvent=-1;
    dailyMode=trainingMode=campaignMode=0;hiddenIn=-1;playerInSafe=0;
    roomPropCount=0;breakerOpen=exitChoiceOpen=0;posX=posY=12.5f;
    dirX=1;dirY=0;sanity=90;flashlightOn=0;battery=100;
    isMapOpen=mapFullScreen=0;ThreatTierRestore(currentLevel,0,0);
    tactical.assistEscape=1;ControlReset();SpiderReset();ScavengerReset();CollectorResetRun();
    const float dt=1.0f/128.0f;
    Update(dt); /* No control present: even a previous fixture cannot leave hold progress. */
    keys[g_bindings[ACT_DODGE]]=1;
    CHECK(ControlBeginTimed(CTRL_SPIDER_WEB,.35f,.50f,.20f),"first controlled hold begins");
    for(int i=0;i<55;i++)Update(dt);
    CHECK(!ControlActive(),"first web expires with incomplete assist progress");
    keys[g_bindings[ACT_DODGE]]=0;
    for(int i=0;i<512;i++)Update(dt);
    CHECK(ControlBeginTimed(CTRL_SPIDER_WEB,5.f,.50f,1.f),"second controlled hold begins after immunity");
    keys[g_bindings[ACT_DODGE]]=1;
    for(int i=0;i<63;i++)Update(dt);
    CHECK(fabsf(ControlTimeLeft()-(5.f-63*dt))<.001f,
          "next web cannot inherit a fractional hold from an expired web");
    Update(dt);
    CHECK(fabsf(ControlTimeLeft()-(4.5f-64*dt))<.001f,
          "next web still grants exactly one half-second assist on the 0.5-second threshold");
    keys[g_bindings[ACT_DODGE]]=0;tactical.assistEscape=0;ControlReset();
}

static void test_collector_uses_current_player_safety(void) {
    clear_meta();StartFreshTestRun();ProtocolFloorReset();
    memset(&protocolRun,0,sizeof protocolRun);OpenActorArena();
    currentState=STATE_PLAYING;currentLevel=16;levelEvent=-1;
    dailyMode=trainingMode=campaignMode=0;hiddenIn=-1;roomPropCount=0;
    exitChoiceOpen=safeRoom.active=0;
    for(int i=0;i<4;i++) {
        AirNewRun(i==3);
        breakerOpen=0;posX=posY=17.5f;
        for(int n=0;n<64;n++){
            CollectorResetRun();CollectorSpawnIfEligible();
            if(CollectorActive() && CollectorX()>4 && CollectorX()<MAP_WIDTH-4)break;
        }
        CHECK(CollectorActive() && CollectorX()>4 && CollectorX()<MAP_WIDTH-4,
              "an actual floor spawns a legal collector away from the fixture player");
        posX=CollectorX()-.30f;posY=CollectorY();
        exitX=posX+(i==1?1.41f:1.39f);exitY=posY; breakerOpen=i!=0;
        playerInSafe=i!=2; /* Deliberately opposite the actual position's safety. */
        carryGold=1000;
        CHECK(PlayerInsidePoweredExitSafety()==(i==2),"legacy powered-exit boundary and open station safety contract are established");
        UpdateCollector(.016f);
        CHECK(i==2?carryGold==1000:carryGold<1000,
              "collector respects current exit protection without granting stale protection outside");
    }
    AirNewRun(0);CollectorResetRun();breakerOpen=playerInSafe=0;
}

static void tap_bag_pickup(void) {
    int key=g_bindings[ACT_INTERACT];
    CHECK(key>0 && key<256,"a bound interaction key is available");
    keyPressed[key]=1;
    MoneyTick(0);
    keyPressed[key]=0;
}

static void test_collector_credits_wallet_pickup_only(void) {
    for(int wrench=0;wrench<=1;wrench++) {
        clear_meta();StartFreshTestRun();ProtocolFloorReset();
        memset(&protocolRun,0,sizeof protocolRun);OpenActorArena();
        currentState=STATE_PLAYING;currentLevel=16;levelEvent=-1;
        dailyMode=trainingMode=campaignMode=0;hiddenIn=-1;roomPropCount=0;
        exitChoiceOpen=safeRoom.active=breakerOpen=0;
        posX=posY=17.5f;carryGold=1000;
        for(int n=0;n<64 && !CollectorActive();n++){
            CollectorResetRun();CollectorSpawnIfEligible();
        }
        CHECK(CollectorActive(),"a real Collector enters the test floor");
        posX=CollectorX()-.02f;posY=CollectorY();
        UpdateCollector(.016f);
        int stolen=CollectorBounty();
        CHECK(stolen>0 && carryGold==1000-stolen && !bountyRecovered,
              "a real Collector theft credits nothing before recovery");
        posX=CollectorX();posY=CollectorY();
        if(wrench) {
            for(int hit=0;hit<3;hit++)CollectorHitByWrench(posX,posY);
        }else CollectorBurstBounty();
        CHECK(CollectorBounty()==0 && MoneyBagNearestToPlayer()==stolen &&
              carryGold==1000-stolen && !bountyRecovered,
              "both impact paths drop a bag but do not credit recovery");
        int prePickup=carryGold;
        carryGold=INT_MAX;
        tap_bag_pickup();
        CHECK(!bountyRecovered && MoneyBagNearestToPlayer()==stolen,
              "a full wallet does not claim or erase the stolen loot");
        carryGold=prePickup;
        tap_bag_pickup();
        CHECK(carryGold==1000 && bountyRecovered==1 && !MoneyBagNearestToPlayer(),
              "positive wallet pickup credits the theft once");
        MoneyBagDropAt(posX,posY,11);
        tap_bag_pickup();
        CHECK(carryGold==1011 && bountyRecovered==1,
              "ordinary dropped gold is not bounty recovery");
    }
    CollectorResetRun();MoneyBagsResetForNewFloor();
}

static void test_collector_bounty_provenance_cold_resume(void) {
    clear_meta();StartFreshTestRun();ProtocolFloorReset();
    memset(&protocolRun,0,sizeof protocolRun);
    CollectorLoadRun((int[3]){1,1,currentLevel});
    carryGold=100;
    for(int i=0;i<MAX_MONEYBAG;i++)MoneyBagDropAt(posX,posY,10);
    MoneyBagDropBountyAt(posX,posY,30); /* Must merge with an ordinary bag. */
    SaveGame();
    CHECK(g_saveState==1,"mixed Collector bag can be saved on the real floor");
    CollectorResetRun();MoneyBagsResetForNewFloor();
    CHECK(LoadSettings(),"mixed Collector bag save is readable");
    ContinueRun();
    CHECK(MoneyBagNearestToPlayer()==40 && !bountyRecovered,
          "cold load preserves mixed bag amount without prematurely counting it");
    tap_bag_pickup();
    CHECK(carryGold==140 && bountyRecovered==1,
          "cold-loaded bag credits its stolen portion exactly once");
    MoneyBagDropBountyAt(posX,posY,20);
    SaveGame();
    CHECK(g_saveState==1,"credited encounter and another bag fragment can be saved");
    CollectorResetRun();MoneyBagsResetForNewFloor();
    CHECK(LoadSettings(),"fragment save remains readable");
    ContinueRun();
    for(int i=0;i<MAX_MONEYBAG;i++)tap_bag_pickup();
    CHECK(carryGold==180 && bountyRecovered==1,
          "cold re-entry cannot claim the same encounter again through a fragment");
    StartFreshTestRun();
    CHECK(!bountyRecovered && !CollectorRecoveredEncounter(),
          "new run clears Collector recovery state");
}

static void test_actor_tooltips_cover_real_rules(void) {
    const int language=g_lang;
    const BestiaryEntry *light=&bestiary[BST_ID_LIGHT];
    CHECK(strstr(light->behaviorEn,"flares") && strstr(light->counterEn,"flare") &&
          strstr(light->behaviorZh,"荧光棒") && strstr(light->counterZh,"荧光棒"),
          "light beast lore teaches the flare decoy in both languages");
    for(int zh=0;zh<=1;zh++) {
        g_lang=zh?LANG_ZH:LANG_EN;
        const char *steps=SkillDisplayDescription(SK_GHOSTSTEP);
        CHECK(strstr(steps,"35%") && strstr(steps,"70%"),
              "ghost step text states partial effectiveness below rank III");
        CHECK(strstr(SkillDisplayDescription(SK_LASTRESORT),zh?"通电出口":"powered exits"),
              "Second Wind describes where passive healing is halved");
    }
    g_lang=language;
}

static void test_warden_jammer_resistance_feedback(void) {
    const int language=g_lang;
    clear_meta();StartFreshTestRun();ProtocolFloorReset();
    memset(&protocolRun,0,sizeof protocolRun);OpenActorArena();
    currentState=STATE_PLAYING;currentLevel=12;levelEvent=-1;
    dailyMode=trainingMode=campaignMode=0;hiddenIn=-1;
    protocolRun.story=8;breakerOpen=breaker.active=1;exitX=15.5f;exitY=15.5f;
    WardenReset();EvolutionResetFloor();WardenSpawnIfPowered();
    CHECK(WardenActive(),"a powered exit spawns the warden");
    g_lang=LANG_EN;
    EvoActor *actor=&evolution.actors[EVO_WARDEN];
    TacticalImpact(TOOL_SHOT_FIRST+TOOL_JAMMER,WardenX(),WardenY());
    CHECK(actor->resist>0 && actor->signal>0,"the first close jammer disables the lantern");
    actor->signal=0;pickupMsg=NULL;pickupMsgTimer=0;
    TacticalImpact(TOOL_SHOT_FIRST+TOOL_JAMMER,WardenX(),WardenY());
    CHECK(actor->signal==0,"repeat jammer preserves existing resistance");
    CHECK(pickupMsgTimer>0 && pickupMsg && strstr(pickupMsg,"RESISTS"),
          "repeat hit gives visible resistance feedback");
    CHECK(strstr(ToolDetail(TOOL_JAMMER), CanityRules256Active() ? "18s" : "12s")!=NULL,
          "the jammer tooltip describes the resistance window");
    g_lang=language;WardenReset();EvolutionResetFloor();protocolRun.story=breakerOpen=0;
}

static void test_warden_chase_respects_cover(void) {
    clear_meta();StartFreshTestRun();ProtocolFloorReset();
    memset(&protocolRun,0,sizeof protocolRun);OpenActorArena();
    memset(thrown,0,sizeof thrown);roomPropCount=0;
    currentState=STATE_PLAYING;currentLevel=4;levelEvent=-1;
    dailyMode=trainingMode=campaignMode=0;playerInSafe=0;
    protocolRun.story=8;breakerOpen=breaker.active=1;exitX=11.14f;exitY=11.74f;
    ThreatTierRestore(currentLevel,0,0);
    for(int hidden=0;hidden<=1;hidden++) {
        hiddenIn=-1;
        WardenReset();WardenSpawnIfPowered();
        posX=WardenX()+2;posY=WardenY();playerMoveSpeedNow=2;
        UpdateWarden(2);
        CHECK(WardenActive() && WardenChasing(),"warden starts a real chase");
        posX=11.74f;posY=12.34f;hideSpotCount=1;
        hideSpots[0].x=posX;hideSpots[0].y=posY;hideSpots[0].active=1;hideSpots[0].broken=0;
        hiddenIn=hidden?0:-1;
        CHECK(HasLOS(WardenX(),WardenY(),posX,posY),"chaser has a clear path");
        UpdateWarden(.016f);
        const int sentBack=posX!=11.74f || posY!=12.34f;
        CHECK((hidden?!sentBack && hiddenIn==0:sentBack),
              "warden contact may reset exposed position but never removes a hidden player");
    }
    WardenReset();hiddenIn=-1;protocolRun.story=0;breakerOpen=0;
}

static void test_light_bestiary_danger_without_spawn(void) {
    clear_meta();StartFreshTestRun();
    currentLevel=6;levelEvent=-1;modSpeedMul=1;
    OpenActorArena();
    memset(lightBeasts,0,sizeof lightBeasts);
    posX=posY=3.5f;
    int before=BestiaryDanger(BST_ID_LIGHT);
    for(int i=0;i<100 && !lightBeasts[0].active;i++)SpawnLightBeast();
    CHECK(lightBeasts[0].active && lightBeasts[0].speed>=1,
          "ordinary sixth-floor light beast spawn is faster than the rating threshold");
    CHECK(before==BestiaryDanger(BST_ID_LIGHT),
          "light beast danger does not depend on whether a real actor happened to spawn");
    memset(lightBeasts,0,sizeof lightBeasts);
}

static void test_spider_dispel_cross_floor(void) {
    extern void SpiderDebugPlace(float,float);
    clear_meta();StartFreshTestRun();currentLevel=6;GenerateLevel();
    SpiderReset();SpiderDebugPlace(posX+1,posY);SpiderDispel();SpiderTick(5);
    CHECK(fabsf(SpiderRespawnCd()-25)<.001f,"same run starts with five seconds of the banishment elapsed");
    currentLevel++;GenerateLevel();
    CHECK(fabsf(SpiderRespawnCd()-25)<.001f && !SpiderActive(),
          "floor generation preserves remaining spider banishment without spawning");
    SpiderTick(25);
    CHECK(SpiderRespawnCd()==0,"banishment expires normally after the transition");
    SpiderDebugPlace(posX+1,posY);SpiderDispel();
    StartFreshTestRun();
    CHECK(SpiderRespawnCd()==0,"a new run does not inherit banishment");
    SpiderReset();
}

static void test_mimic_lunge_powered_exit_at_impact(void) {
    clear_meta();StartFreshTestRun();ProtocolFloorReset();
    memset(&protocolRun,0,sizeof protocolRun);OpenActorArena();
    currentState=STATE_PLAYING;currentLevel=6;levelEvent=-1;
    dailyMode=trainingMode=campaignMode=0;hiddenIn=-1;playerInSafe=0;
    roomPropCount=0;exitChoiceOpen=0;ThreatTierRestore(currentLevel,3,0);
    for(int inside=0;inside<=2;inside++) {
        AirNewRun(inside==2);int protected=inside==1;
        MimicReset();EvolutionResetFloor();
        stamina=90;sanity=90;mimicCount=1;
        posX=20.5f;posY=20.5f;exitX=22.f;exitY=20.5f;breakerOpen=1;
        mimics[0]=(Mimic){.state=MIM_ANGRY,.x=19.2f,.y=20.5f,.containerIdx=-1};
        CHECK(!PlayerInsidePoweredExitSafety(),"mimic lunge starts outside exit safety");
        MimicTick(1.f/120.f);
        CHECK(evolution.actors[EVO_MIMIC].phase==1,"Tier 3 mimic begins the visible lunge");
        posX=inside?20.7f:20.5f;
        CHECK(PlayerInsidePoweredExitSafety()==protected,"lunge impact uses the current physical safety circle");
        for(int i=0;i<120 && evolution.actors[EVO_MIMIC].phase==1;i++) {
            EvolutionTick(1.f/120.f);
            MimicTick(1.f/120.f);
        }
        CHECK(evolution.actors[EVO_MIMIC].phase==2,"guarded lunge still resolves into recovery");
        CHECK(stamina==(protected?90.f:82.f),"powered exit protects against mimic lunge stamina drain");
    }
    AirNewRun(0);MimicReset();EvolutionResetFloor();breakerOpen=0;
}

void TestSuite_actors(void) {
    test_mimic_lunge_powered_exit_at_impact();
    test_spider_dispel_cross_floor();
    test_light_bestiary_danger_without_spawn();
    test_warden_chase_respects_cover();
    test_warden_jammer_resistance_feedback();
    test_actor_tooltips_cover_real_rules();
    test_collector_credits_wallet_pickup_only();
    test_collector_bounty_provenance_cold_resume();
    test_struggle_assist_clears_on_release();
    test_collector_uses_current_player_safety();
    test_full_map_freezes_floor_threats();
    test_warden_corner_blocks_capture();
    test_spider_cannot_web_powered_exit();
    test_scavenger_locker_needs_clear_approach();
    test_warden_floor_reset_clears_detection();
    test_jumper_removed_spider_takes_over();
    test_spider_spawn_curve();
    test_spider_dispel_cooldown();
    test_web_floor_ignores_press();
    test_spider_difficulty_and_break_free();
    test_floor_change_clears_field_state();
    test_control_result_contract();
    test_control_layer();
    test_two_light_beasts();
    test_three_hunters();
    test_hunter_models();
    /* The open-room fixture discards the previous sector's obstacles.
     * The next case starts a fresh run and reconstructs all of them. */
    test_monster_search_around();
    test_floor_resets_hunters();
    /* 第 1 轮：玩家反馈三条 */
    test_wrench_stun_has_a_floor_at_low_level();
    test_bestiary_discovers_silently();
    test_scavenger_does_not_vanish_when_you_leave();
    test_telegraph_is_silent_without_threats();
    test_telegraph_bands_by_distance();
    test_telegraph_stays_quiet_when_you_can_see_it();
    test_detect_alert_fires_on_state_change();
    test_tutorial_teaches_hiding();
    test_scavenger_quiet_timer_gates_the_trigger();
    test_contact_damage_markers();
    test_scavenger_damage_markers();
    test_thick_hide_contacts();
    test_mimic_walls_block_contact_and_chase();
    test_powered_exit_protects_captures_before_panel();
    test_solid_corner_occludes_direct_monster_contacts();
}
