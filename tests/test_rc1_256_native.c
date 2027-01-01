/*
 * CANITY 2.56 RC1 native verification harness.
 * Covers:
 *   1. 1600-seed paired comparison (2.55 legacy vs 2.56 RC1), writing
 *      work/rc1_1600_seed_comparison.md.
 *   2. Exact same-seed reproducibility (including sample 2 F4, 8 F6/F7, 9 F8).
 *   3. Chapter 5 survival formulas & Chapter 6 economy / settlement boundaries.
 *   4. Save migration skeleton (v46/v47 -> v48, pre-migration backup preservation,
 *      legacy rule continuity, unknown future version rejection, v48 roundtrip).
 *   5. Anonymous local per-floor statistics output & zero PII check.
 */
#include "game.h"
#include "config_256.h"
#include "tactical_256.h"
#include "phase.h"
#include "item_effects.h"
#include "spatial_anchor.h"
#include "map_validator.h"
#include "room_theme.h"
#include "mimic.h"
#include "save.h"
#include "vertical258.h"
#include "economy.h"
#include "threat_tier.h"
#include "difficulty.h"
#include "monster_rules.h"
#include "shop.h"
#include "wallet.h"
#include "telemetry.h"
#include "core_rng.h"
#include "plat.h"
#include "run_stats.h"
#include "player_api.h"
#include "player_tick.h"
#include "evolution_save.h"
#include "entity.h"
#include "loop_private.h"
#include "world_api.h"
#include "loop_api.h"
#include "state.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

extern void BankSettle(int survived);

static int g_checks = 0;
static int g_fails = 0;

#define RC1_CHECK(cond, msg) do { \
    g_checks++; \
    if (!(cond)) { \
        g_fails++; \
        fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, (msg)); \
    } \
} while (0)

typedef struct {
    int runs;
    int missingFuse;
    int noUnlockedFuse;
    int routeFail;
    int anchorFail;
    int f13NoDirect;
    int f48ConsecNoDirect;
    int mimicSpawned;
    long long sumBoxes;
    long long sumVaultBoxes;
    long long sumLocks;
    long long sumHides;
    long long sumDirect;
    long long sumSteps;
    int stepCount;
    int steps[200];
} FloorStats;

static int CmpInt(const void* a, const void* b) {
    int x = *(const int*)a, y = *(const int*)b;
    return (x > y) - (x < y);
}

static void RunPaired1600(const char* reportPath) {
    FloorStats oldSt[8], newSt[8];
    memset(oldSt, 0, sizeof oldSt);
    memset(newSt, 0, sizeof newSt);

    static const int goldModes[2] = { 0, 1500 };

    for (int mode = 0; mode < 2; mode++) {
        int is256 = (mode == 1);
        FloorStats* st = is256 ? newSt : oldSt;
        for (int gm = 0; gm < 2; gm++) {
            for (int sample = 1; sample <= 100; sample++) {
                ResetRunModeFlags();
                trainingMode = 0; dailyMode = 0; campaignMode = 0; isEndlessRun = 0;
                protocolRun.story = 0;
                carryGold = goldModes[gm];
                carryAtRunStart = goldModes[gm];
                CanitySetRuleVersion(is256 ? CANITY_RULES_256_RC1 : CANITY_RULES_LEGACY);
                Config256ResetRun(0x1111u, (unsigned)sample);
                int prevNoDirect = 0;
                for (int floor = 1; floor <= 8; floor++) {
                    unsigned int seed = (unsigned int)(sample * 7919 + floor * 311);
                    currentLevel = floor;
                    Config256ResetFloor();
                    if (is256) {
                        Config256SetSeedOverride(1, seed);
                    } else {
                        Config256SetSeedOverride(0, 0);
                        srand(seed);
                        rng_set_version(2);
                        rng_world_seed(seed);
                    }
                    GenerateLevel();

                    MapCheck mc;
                    int routeOk = MapValidateRequiredRoute256(&mc);
                    int anchorOk = SpatialAnchorAllRequiredReachable();
                    FloorStats* fs = &st[floor - 1];
                    fs->runs++;
                    if (mc.ordinaryFuseCount < fusesNeeded) fs->missingFuse++;
                    if (mc.unlockedFuseCount < 1) fs->noUnlockedFuse++;
                    if (!routeOk) fs->routeFail++;
                    if (!anchorOk) fs->anchorFail++;
                    if (floor <= 3 && mc.directSupplyCount < 1) fs->f13NoDirect++;
                    if (floor >= 4) {
                        if (mc.directSupplyCount < 1) {
                            if (prevNoDirect) fs->f48ConsecNoDirect++;
                            prevNoDirect = 1;
                        } else {
                            prevNoDirect = 0;
                        }
                    } else {
                        prevNoDirect = 0;
                    }

                    int boxes = 0, vaultBoxes = 0, locks = 0;
                    for (int i = 0; i < containerCount; i++) {
                        if (!containers[i].active) continue;
                        boxes++;
                        if (containers[i].content == 11) vaultBoxes++;
                        else if (containers[i].locked && !containers[i].mimicHost) locks++;
                    }
                    fs->sumBoxes += boxes;
                    fs->sumVaultBoxes += vaultBoxes;
                    fs->sumLocks += locks;
                    fs->sumHides += hideSpotCount;
                    fs->sumDirect += mc.directSupplyCount;
                    if (mimicCount > 0) fs->mimicSpawned++;
                    if (mc.minRouteSteps >= 0) {
                        fs->sumSteps += mc.minRouteSteps;
                        if (fs->stepCount < 200) fs->steps[fs->stepCount++] = mc.minRouteSteps;
                    }
                }
            }
        }
    }
    Config256SetSeedOverride(0, 0);

    int totOldMissing = 0, totOldNoUnlock = 0, totOldRoute = 0, totOldF13 = 0, totOldF48 = 0;
    int totNewMissing = 0, totNewNoUnlock = 0, totNewRoute = 0, totNewAnchor = 0, totNewF13 = 0, totNewF48 = 0;
    for (int f = 0; f < 8; f++) {
        totOldMissing += oldSt[f].missingFuse;
        totOldNoUnlock += oldSt[f].noUnlockedFuse;
        totOldRoute += oldSt[f].routeFail;
        totOldF13 += oldSt[f].f13NoDirect;
        totOldF48 += oldSt[f].f48ConsecNoDirect;
        totNewMissing += newSt[f].missingFuse;
        totNewNoUnlock += newSt[f].noUnlockedFuse;
        totNewRoute += newSt[f].routeFail;
        totNewAnchor += newSt[f].anchorFail;
        totNewF13 += newSt[f].f13NoDirect;
        totNewF48 += newSt[f].f48ConsecNoDirect;
    }

    FILE* fp = fopen(reportPath, "wb");
    if (fp) {
        fprintf(fp, "# CANITY 2.56 RC1 — 1600 种子新旧配对地图验收报告\n\n");
        fprintf(fp, "- 采样规则：`seed = sample * 7919 + floor * 311`，`sample = 1..100`，`floor = 1..8`，携金档位 `0` 与 `1500`（旧规则 1600 场 vs 2.56 RC1 1600 场，总计 3200 场配对运行）。\n");
        fprintf(fp, "- 汇总对比：\n");
        fprintf(fp, "  - 缺普通保险丝：旧 **%d/1600** → 新 **%d/1600**\n", totOldMissing, totNewMissing);
        fprintf(fp, "  - 无免锁保险丝：旧 **%d/1600** → 新 **%d/1600**\n", totOldNoUnlock, totNewNoUnlock);
        fprintf(fp, "  - 必需路线/几何失败：旧 **%d/1600** → 新 **%d/1600**\n", totOldRoute, totNewRoute);
        fprintf(fp, "  - 空间锚点必需对象不可达：新 **%d/1600**\n", totNewAnchor);
        fprintf(fp, "  - F1–F3 无直补（电池/药）：旧 **%d/600** → 新 **%d/600**\n", totOldF13, totNewF13);
        fprintf(fp, "  - F4–F8 连续两层无直补：旧 **%d/1000** → 新 **%d/1000**\n\n", totOldF48, totNewF48);
        fprintf(fp, "| 层 | 旧缺丝 | 新缺丝 | 旧无免锁丝 | 新无免锁丝 | 旧均箱/新均箱(密库) | 旧均锁/新均锁 | 旧均藏身/新均藏身 | 旧直补均/新直补均 | 旧均步/新均步(P95) | 新宝箱怪率 |\n");
        fprintf(fp, "|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|\n");
        for (int f = 0; f < 8; f++) {
            FloorStats* o = &oldSt[f];
            FloorStats* n = &newSt[f];
            if (n->stepCount > 0) qsort(n->steps, (size_t)n->stepCount, sizeof(int), CmpInt);
            int p95 = n->stepCount > 0 ? n->steps[(n->stepCount * 95) / 100 >= n->stepCount ? n->stepCount - 1 : (n->stepCount * 95) / 100] : -1;
            double oSteps = o->stepCount ? (double)o->sumSteps / o->stepCount : -1.0;
            double nSteps = n->stepCount ? (double)n->sumSteps / n->stepCount : -1.0;
            fprintf(fp, "| F%d | %d | %d | %d | %d | %.2f / %.2f (%.2f) | %.2f / %.2f | %.2f / %.2f | %.2f / %.2f | %.1f / %.1f (%d) | %.1f%% |\n",
                    f + 1, o->missingFuse, n->missingFuse, o->noUnlockedFuse, n->noUnlockedFuse,
                    (double)o->sumBoxes / o->runs, (double)n->sumBoxes / n->runs, (double)n->sumVaultBoxes / n->runs,
                    (double)o->sumLocks / o->runs, (double)n->sumLocks / n->runs,
                    (double)o->sumHides / o->runs, (double)n->sumHides / n->runs,
                    (double)o->sumDirect / o->runs, (double)n->sumDirect / n->runs,
                    oSteps, nSteps, p95, 100.0 * n->mimicSpawned / n->runs);
        }
        fclose(fp);
    }

    printf("1600-seed paired: old(missing=%d noUnlock=%d routeFail=%d f13NoDir=%d f48Consec=%d) -> "
           "new(missing=%d noUnlock=%d routeFail=%d anchorFail=%d f13NoDir=%d f48Consec=%d)\n",
           totOldMissing, totOldNoUnlock, totOldRoute, totOldF13, totOldF48,
           totNewMissing, totNewNoUnlock, totNewRoute, totNewAnchor, totNewF13, totNewF48);

    RC1_CHECK(totNewMissing == 0, "2.56 RC1 must have 0 missing ordinary fuses across 1600 seeds");
    RC1_CHECK(totNewNoUnlock == 0, "2.56 RC1 must have 0 floors without unlocked ordinary fuse across 1600 seeds");
    RC1_CHECK(totNewRoute == 0, "2.56 RC1 must have 0 required route / topology failures across 1600 seeds");
    RC1_CHECK(totNewAnchor == 0, "2.56 RC1 must have 0 unreachable required spatial anchors across 1600 seeds");
    RC1_CHECK(totNewF13 == 0, "2.56 RC1 F1-F3 must always provide >=1 direct supply");
    RC1_CHECK(totNewF48 == 0, "2.56 RC1 F4-F8 must never have two consecutive floors without direct supply");
    RC1_CHECK(newSt[0].mimicSpawned == 0, "2.56 RC1 F1 mimic spawn rate must be 0%");
}

typedef struct {
    int map[MAP_HEIGHT][MAP_WIDTH];
    int cCount;
    Container c[MAX_CONTAINERS];
    int hCount;
    HideSpot h[HIDESPOT_MAX];
    Breaker b;
    float ex, ey;
    int mCount;
    int mIdx[MIM_MAX];
    int aCount;
    SpatialAnchor anchors[SPATIAL_ANCHOR_MAX];
} FloorSnap;

static void CaptureSnap(FloorSnap* s) {
    memset(s, 0, sizeof *s);
    memcpy(s->map, worldMap, sizeof worldMap);
    s->cCount = containerCount;
    memcpy(s->c, containers, sizeof containers);
    s->hCount = hideSpotCount;
    memcpy(s->h, hideSpots, sizeof hideSpots);
    s->b = breaker;
    s->ex = exitX; s->ey = exitY;
    s->mCount = mimicCount;
    for (int i = 0; i < MIM_MAX; i++) s->mIdx[i] = mimics[i].containerIdx;
    s->aCount = SpatialAnchorCount();
    for (int i = 0; i < s->aCount && i < SPATIAL_ANCHOR_MAX; i++)
        s->anchors[i] = *SpatialAnchorAt(i);
}

static void TestSameSeedRepro(void) {
    static const struct { int sample; int floor; } cases[] = {
        { 2, 4 }, { 8, 6 }, { 8, 7 }, { 9, 8 }, { 1, 2 }, { 17, 1 }
    };
    CanitySetRuleVersion(CANITY_RULES_256_RC1);
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        unsigned int seed = (unsigned int)(cases[i].sample * 7919 + cases[i].floor * 311);
        FloorSnap s1, s2;
        for (int pass = 0; pass < 2; pass++) {
            ResetRunModeFlags();
            trainingMode = 0; dailyMode = 0; campaignMode = 0; isEndlessRun = 0;
            protocolRun.story = 0;
            carryGold = 1500;
            Config256ResetRun(1u, 2u);
            currentLevel = cases[i].floor;
            Config256SetSeedOverride(1, seed);
            GenerateLevel();
            MapCheck mc;
            RC1_CHECK(MapValidateRequiredRoute256(&mc), "known bad seed validates under 2.56 RC1");
            RC1_CHECK(SpatialAnchorAllRequiredReachable(), "known bad seed spatial anchors reachable");
            if (pass == 0) CaptureSnap(&s1); else CaptureSnap(&s2);
        }
        RC1_CHECK(memcmp(&s1, &s2, sizeof s1) == 0, "same seed must reproduce geometry, loot, locks, mimic and anchors bit-for-bit");
    }
    Config256SetSeedOverride(0, 0);
}

static int Approx(float a, float b, float eps) { return fabsf(a - b) <= eps; }

static void TestSurvivalAndEconomyCurves(void) {
    CanitySetRuleVersion(CANITY_RULES_256_RC1);

    /* Chapter 5.1 sanity drain and hunter schedules */
    static const float expSan[8] = { .460f, .490f, .530f, .570f, .610f, .640f, .680f, .720f };
    static const float expHunt[8] = { 0.f, 70.f, 64.f, 58.f, 54.f, 50.f, 46.f, 42.f };
    for (int f = 1; f <= 8; f++) {
        RC1_CHECK(Approx(Config256ClassicSanityDrain(f), expSan[f - 1], 1e-4f), "classic sanity drain matches chapter 5.1");
        RC1_CHECK(Approx(Config256SecondHunterDelay(f), expHunt[f - 1], 1e-4f), "second hunter delay matches chapter 5.1");
    }
    RC1_CHECK(Approx(Config256HunterPursuitExtra(1), .75f, 1e-4f) &&
              Approx(Config256HunterPursuitExtra(2), .95f, 1e-4f) &&
              Approx(Config256HunterPursuitExtra(3), 1.10f, 1e-4f), "multi-hunter pursuit cap matches 5.1");
    RC1_CHECK(Approx(Config256FlashlightDrainBase(), 1.05f, 1e-4f), "flashlight base drain is 1.05/s");

    /* Chapter 5.2 difficulty multipliers */
    difficulty = DIFF_EASY;
    RC1_CHECK(Approx(DiffThreatIntervalMul(), 1.50f, 1e-4f) && Approx(DiffSanityDrainMul(), .70f, 1e-4f) &&
              Approx(DiffQteWindowMul(), 1.50f, 1e-4f) && Approx(DiffWrenchWindowMul(), 1.40f, 1e-4f) &&
              Approx(DiffBreathWindow(), 30.f, 1e-4f), "easy difficulty matches chapter 5.2");
    difficulty = DIFF_HARD;
    RC1_CHECK(Approx(DiffThreatIntervalMul(), .75f, 1e-4f) && Approx(DiffSanityDrainMul(), 1.30f, 1e-4f) &&
              Approx(DiffQteWindowMul(), .80f, 1e-4f) && Approx(DiffWrenchWindowMul(), .90f, 1e-4f) &&
              Approx(DiffBreathWindow(), 10.f, 1e-4f), "hardcore difficulty matches chapter 5.2");
    difficulty = DIFF_NORMAL;

    /* Chapter 5.3 segmented minimap drain: 1s=2, 3s=12, 5s=28, 10s=68, >4s cool resets */
    {
        float el = 0.f, cool = 0.f, tot = 0.f;
        tot += Config256MapDrainStep(&el, &cool, 1, 1.f, 0.f, 1.f);
        RC1_CHECK(Approx(tot, 2.f, 1e-3f), "minimap 1s drain = 2");
        tot += Config256MapDrainStep(&el, &cool, 1, 2.f, 0.f, 1.f);
        RC1_CHECK(Approx(tot, 12.f, 1e-3f), "minimap 3s drain = 12");
        tot += Config256MapDrainStep(&el, &cool, 1, 2.f, 0.f, 1.f);
        RC1_CHECK(Approx(tot, 28.f, 1e-3f), "minimap 5s drain = 28");
        tot += Config256MapDrainStep(&el, &cool, 1, 5.f, 0.f, 1.f);
        RC1_CHECK(Approx(tot, 68.f, 1e-3f), "minimap 10s drain = 68");
        /* Closing for 3.5s does not reset ramp */
        (void)Config256MapDrainStep(&el, &cool, 0, 3.5f, 0.f, 1.f);
        RC1_CHECK(el > 9.9f, "minimap cool <= 4s keeps ramp");
        /* Closing for 4.1s resets ramp */
        (void)Config256MapDrainStep(&el, &cool, 0, 4.1f, 0.f, 1.f);
        RC1_CHECK(Approx(el, 0.f, 1e-4f), "minimap cool > 4s resets ramp");
    }

    /* Chapter 5.4 hide recovery: 10s=25, 20s=43, 30s=56, 60s=80; outside <10s keeps ramp, >=10s resets */
    {
        float ht = 0.f, ot = 0.f, s = 0.f, b = 0.f, sg = 0.f, bg = 0.f;
        Config256HideRegenStep(&ht, &ot, 1, 0, 10.f, &sg, &bg); s += sg; b += bg;
        RC1_CHECK(Approx(s, 25.f, 1e-3f) && Approx(b, 40.f, 1e-3f), "hide 10s = +25 san / +40 bat");
        Config256HideRegenStep(&ht, &ot, 1, 0, 10.f, &sg, &bg); s += sg; b += bg;
        RC1_CHECK(Approx(s, 43.f, 1e-3f) && Approx(b, 75.f, 1e-3f), "hide 20s = +43 san / +75 bat");
        Config256HideRegenStep(&ht, &ot, 1, 0, 10.f, &sg, &bg); s += sg; b += bg;
        RC1_CHECK(Approx(s, 56.f, 1e-3f) && Approx(b, 100.f, 1e-3f), "hide 30s = +56 san / +100 bat");
        Config256HideRegenStep(&ht, &ot, 1, 0, 30.f, &sg, &bg); s += sg; b += bg;
        RC1_CHECK(Approx(s, 80.f, 1e-3f) && Approx(b, 145.f, 1e-3f), "hide 60s = +80 san / +145 bat");
        Config256HideRegenStep(&ht, &ot, 0, 0, 9.5f, &sg, &bg);
        RC1_CHECK(ht > 59.f, "leaving cover < 10s preserves segment");
        Config256HideRegenStep(&ht, &ot, 0, 0, 0.6f, &sg, &bg);
        RC1_CHECK(Approx(ht, 0.f, 1e-4f), "leaving cover >= 10s resets segment");
    }

    /* Hide repair pricing: 85 * 1.45^n, max 6 uses */
    static const int expRep[6] = { 85, 123, 179, 259, 376, 545 };
    for (int u = 0; u < 6; u++)
        RC1_CHECK(Config256HideRepairPrice(u) == expRep[u], "hide repair price matches 85*1.45^n");
    RC1_CHECK(Config256HideRepairPrice(6) == -1, "hide repair stops after 6 uses");

    /* Chapter 6: refund, staged bonus, shop pricing, vault, idempotent settle */
    RC1_CHECK(ThreatTierRefundPercent(0) == 40 && ThreatTierRefundPercent(1) == 32 &&
              ThreatTierRefundPercent(2) == 24 && ThreatTierRefundPercent(3) == 15,
              "death refund percents match 40/32/24/15");
    RC1_CHECK(Config256VaultStake(0) == 40 && Config256VaultStake(100) == 40 &&
              Config256VaultStake(500) == 100, "vault stake is 20% min 40");
    RC1_CHECK(Config256VaultReturn(1000, 0) == 850 && Config256VaultReturn(1000, 1) == 950 &&
              Config256VaultReturn(1000, 2) == 1100 && Config256VaultReturn(1000, 3) == 1250 &&
              Config256VaultReturn(1000, 4) == 1350, "vault return tiers match 85/95/110/125/135%");
    RC1_CHECK(Config256ServicePrice(0, 0, 1.f) == 20 && Config256ServicePrice(1, 0, 1.f) == 18 &&
              Config256ServicePrice(2, 0, 1.f) == 10 && Config256ServicePrice(0, 1, 1.f) == 34,
              "safehouse service prices match 20/18/10 * 1.7^n");
    RC1_CHECK(Config256ShopQuote(0, 1, 0.f) == 25 && Config256ShopQuote(0, 1, 6000.f) == 33,
              "shop quote follows new base and 1.30 time cap");

    /* Unified settlement: staged bonus does NOT multiply and BankSettle is idempotent */
    ResetRunModeFlags();
    currentState = STATE_MAIN_MENU;
    bankGold = 500; bankHistMax = 500; bankCarryPct = 0; bankRiskPlan = 1;
    StartGame();
    if (LoopRunReplacementPending()) LoopResolveRunReplacement(1);
    currentLevel = 1;
    carryAtRunStart = 0; carryGold = 1000;
    tookDamage = 0; runSpotted = 0; runLightUse = 0;
    floorTookDamage = 0; floorSpotted = 0; g_c256.floorLightUsed = 0;
    /* F1 staged = (25+3) + (20+2) + (15+2) = 28 + 22 + 17 = 67 */
    RC1_CHECK(Config256FloorStagedBonus(1, 1, 1, 1) == 67, "F1 full staged floor bonus = 67");
    int preview = BankPreviewGain(1);
    /* Profit 1000 * 1.940625 = 1941 before standard 1.10x contract, 2135 + staged 67 = 2202 */
    RC1_CHECK(preview == 2202, "BankPreviewGain(1) combines 1.940625x profit + unmultiplied staged bonus");
    int bankBefore = WalletBank();
    BankSettle(1);
    int bankAfter1 = WalletBank();
    /* lastRunKept measures settlement credit excluding one-time achievement awards. */
    RC1_CHECK(lastRunKept == preview && bankAfter1 >= bankBefore + preview,
              "BankSettle(1) credits exact preview amount");
    BankSettle(1);
    RC1_CHECK(WalletBank() == bankAfter1, "second BankSettle(1) is strictly idempotent");

    /* Death settles without staged bonus */
    StartGame();
    if (LoopRunReplacementPending()) LoopResolveRunReplacement(1);
    currentLevel = 2;
    Config256AccrueFloor(1, 1, 1, 1);
    RC1_CHECK(g_c256.stagedFloorBonus == 67, "F1 bonus staged on progression");
    bankBefore = WalletBank();
    carryAtRunStart = 100; carryGold = 100;
    ThreatTierRestore(2, 0, 0.f);
    BankSettle(0);
    RC1_CHECK(WalletBank() - bankBefore == 40, "death refunds 40% principal at T0 and forfeits staged floor bonus");
}

static void TestSaveMigrationV48(const char* tempDir) {
    char savePath[MAX_PATH], bak47[MAX_PATH + 48], statsPath[MAX_PATH + 64];
    _putenv_s("CANITY_DATA_DIR", tempDir);
    SaveTestClearReadOnly();
    g_saveSlot = 0;
    SavePathForSlot(0, 0, savePath, sizeof savePath);

    /* 1. v47 active run upgrades to v48, keeps v47 pre-migration backup and legacy rules */
    ResetRunModeFlags(); currentState = STATE_MAIN_MENU;
    bankGold = 200; bankHistMax = 200; bankCarryPct = 0; bankRiskPlan = 1;
    StartGame();
    if (LoopRunReplacementPending()) LoopResolveRunReplacement(1);
    /* v47 had neither the P6 external chamber nor its mandatory sidecar. */
    VerticalRestore((StorySave258){0});GenerateLevel();
    RC1_CHECK(VerticalCapture(1,posX,posY).generation==0,"establish historical pre-vertical layout for v47");
    carryAtRunStart = 0; carryGold = 1000;
    tookDamage = 0; runSpotted = 0; runLightUse = 0;
    floorTookDamage = 0; floorSpotted = 0; g_c256.floorLightUsed = 0;
    SaveGame();
    SaveBlob blob = *SaveTestBlob();
    /* Actual published historical body prefix, not a v50 P6 body with a
     * changed version number and missing new station data. */
    SaveTestClearReadOnly();
    blob.version = 47;blob.protocolRunSave.used&=((1u<<10)-1u);
    unsigned char* raw = NULL;int n=(int)offsetof(SaveBlob,v48);
    RC1_CHECK(SaveValidateStatus(&blob,(size_t)n)==1 && SaveBackendWrite(savePath,&blob,(size_t)n)==0,
              "write synthetic v47 active save");

    ResetRunModeFlags(); currentState = STATE_MAIN_MENU;
    RC1_CHECK(LoadSettings() && SaveHasPendingRun(), "v47 save migrates cleanly into v48");
    snprintf(bak47, sizeof bak47, "%s.v47.bak", savePath);
    unsigned char checkBuf[128];
    RC1_CHECK(SaveBackendRead(bak47, checkBuf, sizeof checkBuf) > 0, "v47 pre-migration backup preserved for rollback");
    ContinueRun();
    RC1_CHECK(!CanityRules256Active() && BankPreviewGain(1) == 2340,
              "migrated v47 in-progress run preserves legacy 2.55 rules and 2340 payout");

    RC1_CHECK(RunItemCap(1)==BottleCap() && RunItemCap(5)==BottleCap(), "v47 keeps shared stock limit");
    /* 2. Fresh 2.56 RC1 run saves v48 tail and restores identically after cold reload */
    ResetRunModeFlags(); currentState = STATE_MAIN_MENU;
    StartGame();
    if (LoopRunReplacementPending()) LoopResolveRunReplacement(1);
    currentLevel = 3;
    GenerateLevel(); /* A level number alone leaves the single-deck spawn map in the save. */
    Config256AccrueFloor(1, 1, 1, 1);
    Config256AccrueFloor(2, 1, 0, 1);
    g_c256.hideSegmentTime = 14.5f;
    g_c256.mapDrainElapsed = 2.25f;
    g_c256.floorLightUsed = 1;
    unsigned lo = g_c256.runUidLo, hi = g_c256.runUidHi;
    int expectedBonus = g_c256.stagedFloorBonus;
    phaseBeacons = phaseOwned = phaseCharges = 1;
    bottles=RunItemCap(1); decoys=BottleCap();
    Tact256RestorePhaseCooldown(3250);
    SaveGame();
    RC1_CHECK(g_saveState == 1 && SaveTestBlob()->version == SAVE_VERSION, "v48 save committed");

    ResetRunModeFlags(); currentState = STATE_MAIN_MENU;
    Config256ResetRun(0, 0);
    phaseBeacons = phaseOwned = phaseCharges = 0;
    Tact256RestorePhaseCooldown(0);
    CanitySetRuleVersion(CANITY_RULES_LEGACY);
    RC1_CHECK(LoadSettings() && SaveHasPendingRun(), "v48 save loads cleanly");
    ContinueRun();
    RC1_CHECK(bottles==RunItemCap(1) && decoys==BottleCap() && decoys>RunItemCap(5), "v48 preserves new stone stack and pre-final decoys");
    RC1_CHECK(CanityRules256Active() && g_c256.stagedFloorBonus == expectedBonus &&
              Approx(g_c256.hideSegmentTime, 14.5f, 1e-3f) &&
              Approx(g_c256.mapDrainElapsed, 2.25f, 1e-3f) &&
              g_c256.floorLightUsed == 1 && g_c256.runUidLo == lo && g_c256.runUidHi == hi,
              "v48 Continue restores full 2.56 runtime state and rule version");

    RC1_CHECK(phaseOwned && phaseBeacons == 1 && phaseCharges == 1 &&
              Approx(Tact256PhaseCooldownLeft(),3.25f,1e-3f),
              "v48 disk roundtrip preserves last warp and cooldown without refilling");

    /* 3. Unknown future version rejected without overwriting disk file */
    SaveBlob future = *SaveTestBlob();
    future.version = 99;
    raw = NULL; n = SaveTestSerialize(&future, &raw);
    RC1_CHECK(n > 0 && SaveBackendWrite(savePath, raw, (size_t)n) == 0, "write future v99 save fixture");
    char bakPath[MAX_PATH + 16];
    snprintf(bakPath, sizeof bakPath, "%s.bak", savePath);
    remove(bakPath);
    ResetRunModeFlags(); currentState = STATE_MAIN_MENU;
    RC1_CHECK(!LoadSettings(), "unknown future save version is rejected");
    unsigned char* after = (unsigned char*)malloc((size_t)n + 16u);
    long afterN = after ? SaveBackendRead(savePath, after, (size_t)n + 16u) : -1;
    RC1_CHECK(afterN == n && memcmp(raw, after, (size_t)n) == 0, "future save bytes on disk remain untouched");
    free(after);
    free(raw);

    /* 4. Anonymous per-floor CSV written without PII */
    TelemetryFloorRecord256(0x12345678u, 0x9abcdef0u, 2, 17082, 1, 0, 420, 67, 2, 1, 2, 48, 95.5f, 82.f, 110.f, 1, 1, 0);
    snprintf(statsPath, sizeof statsPath, "%s/canity_256_floor_stats.csv", tempDir);
    FILE* sf = fopen(statsPath, "rb");
    RC1_CHECK(sf != NULL, "anonymous per-floor CSV created in CANITY_DATA_DIR");
    if (sf) {
        char buf[1024] = {0};
        size_t got = fread(buf, 1, sizeof buf - 1, sf);
        fclose(sf);
        RC1_CHECK(got > 0 && strstr(buf, "256rc1,9abcdef012345678,2,17082,") != NULL,
                  "anonymous per-floor CSV row matches expected schema");
        RC1_CHECK(strstr(buf, "Users") == NULL && strstr(buf, "C:\\") == NULL,
                  "anonymous per-floor CSV contains no host paths");
    }
}

/* Exercise resource ownership through the same player ticks as a live run.
 * Formula-only tests cannot tell whether the caller gates on a zero radius. */
static void TestPlayerResourcesInRun(void) {
    static const int caps[4][3]={{100,150,100},{100,165,95},{110,145,95},{100,140,110}};
    static const float extras[4]={0.f,.75f,.95f,1.10f};
    const int oldForward=g_bindings[ACT_MOVE_FWD],oldSprint=g_bindings[ACT_SPRINT];
    g_bindings[ACT_MOVE_FWD]='W';g_bindings[ACT_SPRINT]=VK_LSHIFT;
    for (int d=0;d<DIFF_COUNT;d++) for(int role=0;role<4;role++) {
        LoopQueueStart(START_NORMAL,0);StartGame();
        if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
        protocolRun.role=role;difficulty=d;currentLevel=1;hiddenIn=-1;flashlightOn=0;
        RC1_CHECK(SanityMax()==caps[role][0] && BatteryMax()==caps[role][1] &&
                  StaminaMax()==caps[role][2],"in-run role-specific caps match the design at each difficulty");
        float base=0;
        for(int count=0;count<=3;count++) {
            memset(monHunters,0,sizeof monHunters);
            for(int i=0;i<count;i++) {
                Monster *h=&monHunters[i];
                h->active=1;h->state=1;h->x=posX+.5f;h->y=posY;
                h->tx=posX;h->ty=posY;
            }
            sanity=60;PlayerTickVitals(1.f,0);
            float loss=60-sanity;
            if(!count)base=loss;
            RC1_CHECK(Approx(loss,base+extras[count]*DiffSanityDrainMul(),1e-4f),
                      "in-run nearby Listener pursuit surcharge: one, two and three apply once to the base");
        }
        /* Non-pursuers: far monster, near monster after distant lure, stunned. */
        monHunters[0].x=posX+6.1f;monHunters[1].tx=posX+2.1f;monHunters[2].stun=1.f;
        sanity=60;PlayerTickVitals(1.f,0);
        RC1_CHECK(Approx(60-sanity,base,1e-4f),"no pursuit pressure for distance, decoy or stun");
        monHunters[0].x=posX+.5f;sanity=60;PlayerTickVitals(1.f,1);
        RC1_CHECK(sanity==60,"safe-area protection is not overridden by close pursuit");
        keys['W']=keys[VK_LSHIFT]=1;stamina=StaminaMax();PlayerPrepareMovement(.1f);
        RC1_CHECK(sprinting && stamina<StaminaMax(), "actual sprint input spends stamina across roles");
        keys['W']=keys[VK_LSHIFT]=0;hiddenIn=0;sanity=battery=30;PlayerTickVitals(1.f,0);
        RC1_CHECK(Approx(sanity,32.5f,1e-4f)&&Approx(battery,34.f,1e-4f),
                  "hidden player regenerates and takes no nearby pursuit pressure");
        hiddenIn=-1;flashlightOn=1;battery=50;PlayerTickBattery(1.f);
        RC1_CHECK(Approx(battery,48.95f,1e-4f),"active flashlight spends 1.05 battery per elapsed second");
    }
    g_bindings[ACT_MOVE_FWD]=oldForward;g_bindings[ACT_SPRINT]=oldSprint;
    LoopClearInputEdges();
}

/* Exercise the actual IV interaction, disk write and Continue. Its harmless
 * remainder survives; no attack windup, future phase or invalid timer is legalized. */
static void test_light_swallow_save(void) {
    LoopQueueStart(START_NORMAL,0); StartGame();
    if (LoopRunReplacementPending()) LoopResolveRunReplacement(1);
     ThreatTierRestore(currentLevel,3,13.f); EvolutionResetFloor();
    hiddenIn=-1; playerInSafe=0;
    lightBeasts[0].active=1;lightBeasts[0].stun=0;
    lightBeasts[0].x=posX;lightBeasts[0].y=posY;
    thrown[0].active=1;thrown[0].type=0;
    float x=posX+.1f, y=posY;thrown[0].x=x;thrown[0].y=y;int has=1;
    RC1_CHECK(EvolutionLightUpdate(&lightBeasts[0],&has,2,&x,&y,.1f) &&
          !thrown[0].active && evolution.actors[EVO_LIGHT].phase==6,"IV light beast really swallowed a thrown orb");
    has=0; EvolutionLightUpdate(&lightBeasts[0],&has,0,&x,&y,.8f);
    float remaining=evolution.actors[EVO_LIGHT].aux;
    RC1_CHECK(fabsf(remaining-2.2f)<.001f, "save starts inside, not at the start of, the three-second pause");
    SaveGame(); RC1_CHECK(g_saveState==1 && !g_saveError,"saving mid-swallow succeeds");
    evolution.actors[EVO_LIGHT].phase=0;evolution.actors[EVO_LIGHT].aux=0;
    RC1_CHECK(LoadSettings() && SaveHasPendingRun(),"mid-swallow slot survives a fresh disk read");
    ContinueRun();
    RC1_CHECK(evolution.actors[EVO_LIGHT].phase==6 && fabsf(evolution.actors[EVO_LIGHT].aux-remaining)<.001f &&
          !thrown[0].active,"Continue preserves exactly the harmless remaining time without restoring the orb");
    EvolutionSnapshot snapshot={.floor=currentLevel,.tier=3,.plan=13.f,.state=evolution},out;
    unsigned char bytes[EVOLUTION_WIRE_BYTES];
    for(int c=0;c<4;c++) {
        EvolutionSnapshot bad=snapshot;
        if(c==0)bad.state.actors[EVO_LIGHT].phase=7;
        if(c==1)bad.state.actors[EVO_HUNTER]=bad.state.actors[EVO_LIGHT];
        if(c==2)bad.state.actors[EVO_LIGHT].aux=3.01f;
        if(c==3)bad.tier=2;
        int n=EvolutionWireEncode(&bad,bytes,sizeof bytes);
        RC1_CHECK(n==EVOLUTION_WIRE_BYTES&&!EvolutionWireDecode(&out,bytes,n),
              "future phase, wrong family, unbounded duration or wrong tier are rejected");
    }
    int n=EvolutionWireEncode(&snapshot,bytes,sizeof bytes);
    RC1_CHECK(!EvolutionWireDecode(&out,bytes,n-1),"partial evolution chunk remains rejected");
    has=0;EvolutionLightUpdate(&lightBeasts[0],&has,0,&x,&y,remaining+.01f);
    RC1_CHECK(evolution.actors[EVO_LIGHT].phase==0,"resumed orb duration expires once rather than restarting");
}

int main(int argc, char** argv) {
    const char* reportPath = argc > 1 ? argv[1] : "work/rc1_1600_seed_comparison.md";
    const char* tempDir = argc > 2 ? argv[2] : "work/rc1_test_profile";
    PlatMakeDir("work");
    PlatMakeDir(tempDir);
    _putenv_s("CANITY_DATA_DIR", tempDir);

    RunPaired1600(reportPath);
    TestSameSeedRepro();
    /* This live load/continue test owns an isolated nested slot, never a
     * hand-written migration fixture or the runtime domain suite's slot. */
    char swallowDir[1024];
    snprintf(swallowDir,sizeof swallowDir,"%s/orb-resume",tempDir);
    PlatMakeDir(swallowDir);_putenv_s("CANITY_DATA_DIR",swallowDir);
    test_light_swallow_save();
    ResetRunModeFlags(); currentState=STATE_MAIN_MENU;
    _putenv_s("CANITY_DATA_DIR",tempDir);

    TestSurvivalAndEconomyCurves();
    TestPlayerResourcesInRun();
    TestSaveMigrationV48(tempDir);

    printf("RC1 2.56 native verification: %d checks, %d failed\n", g_checks, g_fails);
    return g_fails == 0 ? 0 : 1;
}
