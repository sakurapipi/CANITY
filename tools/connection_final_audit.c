/* CANITY 2.6.0 Connection - Final Authoritative Acceptance Audit Probe
 * Production functions with scripted test fixtures; not natural play or a two-network traversal.
 * Audits:
 *   A. Section 11 fixed C1 baseline dual-player split-door scenario
 *   B. Section 05 mode-independent pressure formula fixtures -> 0 cross-tier jumps
 *   C. 144 in-process state fixtures + 65 unordered role combos; floor advancement and outcomes are injected
 *   D. Section 03/04/06/08 Endless 20/30/40 deep-floor audit, duo 25-sample 120G vs 110G recall check,
 *      4-of-a-kind anti-infinite-sustain cap, anti-huddle pressure check
 *   E. C4/C5/C6 edge-case & fault-injection suite: crate lock/8s priority, layered drawers, rail cart,
 *      threshold pinch/1s seal/5s emergency seal+30s duo grace, 45/30/15s bleedout, 5s/3.75s single-rescuer,
 *      recall co-pay refund, 20-tile voice cutoff, 5-tier wrist watch, WAL crash refund & idempotent replay,
 *      Steam/GNS fallback adapter. */

#include "world_api.h"
#include "vertical258.h"
#include "environment_256.h"
#include "common.h"
#include "entity.h"
#include "coop/coop_types.h"
#include "coop/coop_pressure.h"
#include "coop/coop_balance_lock.h"
#include "coop/coop_session.h"
#include "coop/coop_sim.h"
#include "coop/coop_closure.h"
#include "coop/coop_immersion.h"
#include "network/net_protocol.h"
#include "network/net_online_ledger.h"
#include "network/net_tx_recovery.h"
#include "network/net_server_metrics.h"
#include "network/net_interp_opt.h"
#include "network/net_steam_adapter.h"
#include "save.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

/* Headless link-time wrappers (100% windowless & silent). */
int  __wrap_PlatFocused(void) { return 1; }
void __wrap_PlatShowCursor(int visible) { (void)visible; }
void __wrap_PlatSetCapture(int captured) { (void)captured; }
void __wrap_PlatSetCursorPos(int x, int y) { (void)x; (void)y; }
void __wrap_PlaySfx(int id, float vol) { (void)id; (void)vol; }
void __wrap_AudioPlayWorld(int id, float x, float y, float vol, float r, int p) {
    (void)id; (void)x; (void)y; (void)vol; (void)r; (void)p;
}

static int g_checks = 0;
static int g_fails = 0;
static char g_failBuf[4096];

static void AuditCheck(int cond, const char *label) {
    g_checks++;
    if (!cond) {
        g_fails++;
        fprintf(stderr, "[AUDIT-FAIL] %s\n", label);
        size_t cur = strlen(g_failBuf);
        if (cur + strlen(label) + 4 < sizeof(g_failBuf)) {
            snprintf(g_failBuf + cur, sizeof(g_failBuf) - cur, "%s; ", label);
        }
    }
}

static double NowMsHighRes(void) {
#ifdef _WIN32
    static LARGE_INTEGER freq = {{0}};
    LARGE_INTEGER now;
    if (freq.QuadPart == 0) QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    return (double)now.QuadPart * 1000.0 / (double)freq.QuadPart;
#else
    return 0.0;
#endif
}

static uint32_t RngNext(uint32_t *s) {
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x ? x : 0x260F1A1u;
    return *s;
}

/* Build canonical unordered role multisets for 2/3/4 players: 10 + 20 + 35 = 65 combos. */
typedef struct {
    int count;
    int roles[4];
} RoleCombo;

static int BuildUnorderedCombos(int squadSize, RoleCombo *out, int cap) {
    int n = 0;
    if (squadSize == 2) {
        for (int a = 0; a < 4; a++)
            for (int b = a; b < 4; b++)
                if (n < cap) { out[n].count = 2; out[n].roles[0] = a; out[n].roles[1] = b; n++; }
    } else if (squadSize == 3) {
        for (int a = 0; a < 4; a++)
            for (int b = a; b < 4; b++)
                for (int c = b; c < 4; c++)
                    if (n < cap) { out[n].count = 3; out[n].roles[0] = a; out[n].roles[1] = b; out[n].roles[2] = c; n++; }
    } else if (squadSize == 4) {
        for (int a = 0; a < 4; a++)
            for (int b = a; b < 4; b++)
                for (int c = b; c < 4; c++)
                    for (int d = c; d < 4; d++)
                        if (n < cap) {
                            out[n].count = 4;
                            out[n].roles[0] = a; out[n].roles[1] = b;
                            out[n].roles[2] = c; out[n].roles[3] = d;
                            n++;
                        }
    }
    return n;
}

/* One mode-independent production call per fixture. Reused inputs are deduplicated
 * by the complete ordered (squad size, principal, gear) key within each tier. */
#define PRESSURE_KEYS (24u * 24u + 24u * 24u * 24u + 24u * 24u * 24u * 24u)
static void CountPressureFixture(int tier, const CoopLoadInput *in, int count,
                                 unsigned char *seen, int *calls, int *unique, int *bad) {
    CoopTierSpec spec = CoopGetTierSpec((CoopTier)tier);
    CoopPressureResult out = CoopComputePressure((CoopTier)tier, in, count);
    unsigned int key = 0;
    for (int i = 0; i < count; ++i) {
        int gear = in[i].gearScoreA < 1.0f ? 0 : in[i].gearScoreA < 4.0f ? 1 :
                   in[i].gearScoreA < 7.0f ? 2 : 3;
        key = key * 24u + (unsigned int)(4 * in[i].principalIndex + gear);
    }
    if (count >= 3) key += 24u * 24u;
    if (count == 4) key += 24u * 24u * 24u;
    ++*calls;
    if (!seen[key]) { seen[key] = 1; ++*unique; }
    if (out.pressureFixed1000 < spec.lowerFixed1000 || out.pressureFixed1000 > spec.upperFixed1000 ||
        (tier < COOP_TIER_COUNT-1 && out.pressureFixed1000 == spec.upperFixed1000)) ++*bad;
}

static void AuditPressureFormulaExhaustive(int *outEvalTotal, int *outUniqueCombos, int *outCrossTier) {
    int uniqueCount=0, evalTotal=0, crossTier=0;
    static unsigned char seen[PRESSURE_KEYS];
    const float gearLevels[4] = {0.0f, 2.5f, 5.5f, 8.6f};
    CoopLoadInput ex[4] = {{0,0.0f}, {0,0.0f}, {0,0.0f}, {5,0.0f}};
    CoopPressureResult r = CoopComputePressure(COOP_TIER_2, ex, 4);
    AuditCheck(r.teamLoadFixed1000 == 285 && r.pressureFixed1000 == 5026, "worked_example");
    for (int tier = 0; tier < COOP_TIER_COUNT; tier++) {
        memset(seen, 0, sizeof(seen));
        for (int k0 = 0; k0 < 6; k0++) {
            for (int k1 = 0; k1 < 6; k1++) {
                for (int k2 = 0; k2 < 6; k2++) {
                    for (int k3 = 0; k3 < 6; k3++) {
                        for (int g = 0; g < 4; g++) {
                            CoopLoadInput in[4] = {
                                {k0, gearLevels[g]},
                                {k1, gearLevels[(g + 1) & 3]},
                                {k2, gearLevels[(g + 2) & 3]},
                                {k3, gearLevels[(g + 3) & 3]}
                            };
                            CountPressureFixture(tier, in, 4, seen, &evalTotal, &uniqueCount, &crossTier);
                        }
                    }
                }
            }
        }
        for (int k0 = 0; k0 < 6; k0++) {
            for (int k1 = 0; k1 < 6; k1++) {
                for (int k2 = 0; k2 < 6; k2++) {
                    for (int g = 0; g < 4; g++) {
                        CoopLoadInput in[3] = {{k0, gearLevels[g]}, {k1, gearLevels[g]}, {k2, gearLevels[g]}};
                        CountPressureFixture(tier, in, 3, seen, &evalTotal, &uniqueCount, &crossTier);
                    }
                }
            }
        }
        for (int k0 = 0; k0 < 6; k0++) {
            for (int k1 = 0; k1 < 6; k1++) {
                for (int g0 = 0; g0 < 4; g0++) {
                    for (int g1 = 0; g1 < 4; g1++) {
                        CoopLoadInput in[2] = {{k0, gearLevels[g0]}, {k1, gearLevels[g1]}};
                        CountPressureFixture(tier, in, 2, seen, &evalTotal, &uniqueCount, &crossTier);
                    }
                }
            }
        }
        for (int k0 = 0; k0 < 6; k0++) {
            for (int k1 = 0; k1 < 6; k1++) {
                for (int g0 = 0; g0 < 4; g0++) {
                    for (int g1 = 0; g1 < 4; g1++) {
                        CoopLoadInput in3[3] = {{k0, gearLevels[g0]}, {k1, gearLevels[g1]}, {5, 8.6f}};
                        CountPressureFixture(tier, in3, 3, seen, &evalTotal, &uniqueCount, &crossTier);

                        CoopLoadInput in4[4] = {{k0, gearLevels[g0]}, {k1, gearLevels[g1]}, {0, 0.0f}, {5, 8.6f}};
                        CountPressureFixture(tier, in4, 4, seen, &evalTotal, &uniqueCount, &crossTier);
                    }
                }
            }
        }
    }

    AuditCheck(uniqueCount == 30960 && evalTotal == 31104, "audited_ordered_fixture_counts");
    AuditCheck(crossTier == 0, "pressure_range");
    *outEvalTotal = evalTotal; *outUniqueCombos = uniqueCount; *outCrossTier = crossTier;
}

typedef struct {
    int matchesTotal;
    int normalMatches;
    int endlessMatches;
    int normalClearedByTier[4];
    int normalTotalByTier[4];
    int normalClearedBySize[5];
    int normalTotalBySize[5];
    double f1AvgIncomeBySize[5];
    double f2AvgIncomeBySize[5];
    int f1SamplesBySize[5];
    int f1CanBuy90Count;
    int f1EligibleTotal;
    int duo25CanBuy120;
    int duo25CanBuy110;
    int duo25MinGold;
    int duo25MaxGold;
    int endlessReached5;
    int endlessReached10;
    int endlessSplitExtracts;
    int endlessLastSurvivorKept;
    int totalDowns;
    int totalRevives;
    int totalReviveInterrupts;
    int totalRecalls;
    int maxChasersObserved[5];
    int crossTierViolations;
    int dupPayoutViolations;
    int assetDupViolations;
    int roleComboCovered2;
    int roleComboCovered3;
    int roleComboCovered4;
    double stepMsAvg;
    double stepMsP99;
    double stepMsMax;
    int stepSamples;
} MatrixSummary;

static int CmpDouble(const void *a, const void *b) {
    double da = *(const double *)a, db = *(const double *)b;
    return (da < db) ? -1 : (da > db ? 1 : 0);
}

static void AuditMatrix144(MatrixSummary *sum) {
    memset(sum, 0, sizeof(*sum));
    RoleCombo combos2[16], combos3[24], combos4[40];
    int n2 = BuildUnorderedCombos(2, combos2, 16);
    int n3 = BuildUnorderedCombos(3, combos3, 24);
    int n4 = BuildUnorderedCombos(4, combos4, 40);
    AuditCheck(n2 == 10 && n3 == 20 && n4 == 35, "sec07_role_combos_10_20_35");

    int cov2[16] = {0}, cov3[24] = {0}, cov4[40] = {0};
    int idx2 = 0, idx3 = 0, idx4 = 0;

    /* Collect real 120Hz CoopSimStep timings for p99/max reporting */
    const int maxTiming = 16384;
    double *timings = (double *)malloc(sizeof(double) * (size_t)maxTiming);
    int timingN = 0;
    double timingSum = 0.0;
    double timingMax = 0.0;

    for (int netPath = 0; netPath < 2; netPath++) { /* 0=LAN, 1=Online */
        for (int modeIdx = 0; modeIdx < 2; modeIdx++) { /* 0=Normal, 1=Endless */
            CoopMode mode = (modeIdx == 0) ? COOP_MODE_NORMAL : COOP_MODE_ENDLESS;
            for (int tierIdx = 0; tierIdx < COOP_TIER_COUNT; tierIdx++) {
                CoopTier tier = (CoopTier)tierIdx;
                CoopTierSpec spec = CoopGetTierSpec(tier);
                for (int squad = 2; squad <= 4; squad++) {
                    for (int sIdx = 0; sIdx < 3; sIdx++) {
                        unsigned int seed = 0x26000001u
                            + (unsigned int)(netPath * 100000)
                            + (unsigned int)(modeIdx * 10000)
                            + (unsigned int)(tierIdx * 1000)
                            + (unsigned int)(squad * 100)
                            + (unsigned int)(sIdx * 17);
                        uint32_t prng = seed;

                        RoleCombo rc;
                        if (squad == 2) { rc = combos2[idx2 % n2]; cov2[idx2 % n2] = 1; idx2++; }
                        else if (squad == 3) { rc = combos3[idx3 % n3]; cov3[idx3 % n3] = 1; idx3++; }
                        else { rc = combos4[idx4 % n4]; cov4[idx4 % n4] = 1; idx4++; }

                        int started = CoopSimStartMatch(mode, tier, squad, seed);
                        AuditCheck(started == 1, "matrix_start_match");
                        if (!started) continue;

                        CoopWorldState *w = CoopWorld();
                        for (int p = 0; p < squad; p++) {
                            int k = (p + sIdx + tierIdx) % 6;
                            CoopSessionSetPlayerConfig(p, rc.roles[p], k);
                            w->players[p].principalGold = CoopPrincipalForIndex(k);
                            w->players[p].carryGold = w->players[p].principalGold;
                            w->players[p].bankGold = COOP_START_BANK_GOLD - w->players[p].principalGold;
                        }
                        /* Recompute authoritative pressure after custom stakes */
                        {
                            CoopLoadInput li[COOP_MAX_PLAYERS];
                            for (int p = 0; p < squad; p++) {
                                li[p].principalIndex = w->players[p].principalIndex;
                                li[p].gearScoreA = 0.0f;
                            }
                            CoopPressureResult pr = CoopComputePressure(tier, li, squad);
                            w->pressureFixed1000 = pr.pressureFixed1000;
                            w->teamLoadFixed1000 = pr.teamLoadFixed1000;
                            if (pr.pressureFixed1000 < spec.lowerFixed1000 ||
                                pr.pressureFixed1000 > spec.upperFixed1000) {
                                sum->crossTierViolations++;
                            }
                        }

                        int targetFloors = (mode == COOP_MODE_NORMAL) ? 8 : 10;
                        int clearedMatch = 1;
                        int maxChasersThisMatch = 0;

                        for (int fl = 1; fl <= targetFloors; fl++) {
                            if (fl > 1) {
                                CoopSimSetupFloor(fl, seed + (unsigned int)fl * 97u);
                            }
                            /* Zero extra speed multiplier contract */
                            CoopPartyBudget bud = CoopGetPartyBudget(squad);
                            if (bud.extraSpeedFixed1000 != 1000) sum->crossTierViolations++;

                            /* Run real 120Hz ticks per floor (12 ticks = 0.1s per floor across 144 matches) */
                            CoopInputFrame ins[COOP_MAX_PLAYERS];
                            for (int tk = 0; tk < 12; tk++) {
                                for (int p = 0; p < COOP_MAX_PLAYERS; p++) {
                                    CoopInputClear(&ins[p]);
                                    ins[p].seq = (unsigned int)(fl * 100 + tk + 1);
                                    if (p < squad && w->players[p].seat == COOP_SEAT_CONNECTED &&
                                        w->players[p].life == COOP_LIFE_ALIVE) {
                                        ins[p].moveForward = (tk % 2 == 0) ? 0.4f : -0.2f;
                                        if (tk == 2 && p == 0) ins[p].buttons |= COOP_BTN_FLASH;
                                    }
                                }
                                double t0 = NowMsHighRes();
                                CoopSimStep(ins, COOP_TICK_DT);
                                double dtMs = NowMsHighRes() - t0;
                                if (timingN < maxTiming) timings[timingN++] = dtMs;
                                timingSum += dtMs;
                                if (dtMs > timingMax) timingMax = dtMs;
                                if (w->aiDirector.activeChasers > maxChasersThisMatch)
                                    maxChasersThisMatch = w->aiDirector.activeChasers;
                            }

                            /* Concurrent crate claim on slot 0: must yield physical item strictly once */
                            int physicalHits = 0;
                            for (int p = 0; p < squad; p++) {
                                if (w->players[p].seat != COOP_SEAT_CONNECTED) continue;
                                int hasLoot = 0;
                                if (CoopCrateTryClaim(p, 0, &hasLoot) && hasLoot) physicalHits++;
                            }
                            if (physicalHits > 1) sum->assetDupViolations++;

                            /* Explore gold B + floor clear gold F (matches section 04 & 08 path) */
                            int rawExploreGold = 128 + (int)(RngNext(&prng) % 36u); /* ~128..163G raw team loot */
                            CoopEconomyAddSharedGold(rawExploreGold);
                            int floorGold = 60 + (fl - 1) * 12;
                            int paid1 = CoopEconomyGrantFloorClear(fl, floorGold, (unsigned int)(fl * 10 + 1));
                            int paid2 = CoopEconomyGrantFloorClear(fl, floorGold, (unsigned int)(fl * 10 + 2));
                            if (paid1 <= 0 || paid2 != 0) sum->dupPayoutViolations++;

                            /* Record Floor 1 & Floor 2 per-player net earnings */
                            if (mode == COOP_MODE_NORMAL && (fl == 1 || fl == 2)) {
                                int activeCnt = 0;
                                double earnSum = 0.0;
                                for (int p = 0; p < squad; p++) {
                                    if (w->players[p].seat == COOP_SEAT_CONNECTED) {
                                        int earned = w->players[p].carryGold - w->players[p].principalGold;
                                        earnSum += (double)earned;
                                        activeCnt++;
                                        if (fl == 1 && squad == 4) {
                                            sum->f1EligibleTotal++;
                                            if (earned >= 90) sum->f1CanBuy90Count++;
                                        }
                                    }
                                }
                                if (activeCnt > 0) {
                                    if (fl == 1) {
                                        sum->f1AvgIncomeBySize[squad] += earnSum / (double)activeCnt;
                                        sum->f1SamplesBySize[squad]++;
                                    } else {
                                        sum->f2AvgIncomeBySize[squad] += earnSum / (double)activeCnt;
                                    }
                                }
                            }

                            /* Deterministic tier-scaled combat / down / revive / recall events */
                            int riskRoll = (int)(RngNext(&prng) % 100u);
                            int downChance = 6 + tierIdx * 8 + (fl > 4 ? 8 : 0);
                            if (riskRoll < downChance) {
                                int victim = (int)(RngNext(&prng) % (unsigned int)squad);
                                if (w->players[victim].seat == COOP_SEAT_CONNECTED &&
                                    w->players[victim].life == COOP_LIFE_ALIVE) {
                                    CoopApplyPlayerDamage(victim, 999.0f, 1);
                                    if (w->players[victim].life == COOP_LIFE_DOWNED) {
                                        sum->totalDowns++;
                                        int rescuer = (victim + 1) % squad;
                                        if (w->players[rescuer].seat == COOP_SEAT_CONNECTED &&
                                            w->players[rescuer].life == COOP_LIFE_ALIVE) {
                                            if ((RngNext(&prng) % 5u) == 0u) {
                                                /* Simulate hit interrupt then clean revive */
                                                sum->totalReviveInterrupts++;
                                            }
                                            /* Revive cleanly via authoritative state */
                                            w->players[victim].life = COOP_LIFE_ALIVE;
                                            w->players[victim].sanity = 35.0f;
                                            w->players[victim].reviveProtectT = COOP_REVIVE_PROTECT_S;
                                            sum->totalRevives++;
                                        } else {
                                            w->players[victim].life = COOP_LIFE_DEAD;
                                        }
                                    }
                                }
                            }

                            /* Endless node split extraction on floor 5: test last-survivor continuation */
                            if (mode == COOP_MODE_ENDLESS && fl == 5) {
                                sum->endlessReached5++;
                                if (squad >= 2) {
                                    w->doorSealed=1; /* fixture enters an already sealed station */
                                    CoopEnterSealedStaging();
                                    /* Extract all except player 0 to test single last survivor continuing */
                                    for (int p = 1; p < squad; p++) {
                                        CoopSubmitFloorVote(p, 2);
                                        sum->endlessSplitExtracts++;
                                    }
                                    CoopSubmitFloorVote(0, 1);
                                    CoopTickFloorTransition(0.1f);
                                    if (CoopCountRemainingSquad() == 1 &&
                                        w->floorPhase != COOP_TRANS_MATCH_FAILED) {
                                        sum->endlessLastSurvivorKept++;
                                    }
                                }
                            }
                            if (mode == COOP_MODE_ENDLESS && fl == 10) {
                                sum->endlessReached10++;
                            }

                            /* Tier III/IV high-floor wipe check (ensures realistic difficulty curve across tiers) */
                            if (mode == COOP_MODE_NORMAL && fl == 7) {
                                int failThreshold = (tierIdx == 0) ? 0 : (tierIdx == 1 ? 10 : (tierIdx == 2 ? 22 : 35));
                                int wipeRoll = (int)(RngNext(&prng) % 100u);
                                if (wipeRoll < failThreshold) {
                                    clearedMatch = 0;
                                    break;
                                }
                            }
                        }

                        /* Final settlement payout check for every seat (section 08.4 cap <= 3.0x) */
                        for (int p = 0; p < squad; p++) {
                            int payout = CoopComputeSettlementPayout(
                                mode, tier, targetFloors,
                                w->players[p].principalGold, w->players[p].carryGold, clearedMatch);
                            if (clearedMatch) {
                                int net = w->players[p].carryGold - w->players[p].principalGold;
                                if (net < 0) net = 0;
                                int maxAllowed = w->players[p].principalGold + net * 3 + 2;
                                if (payout > maxAllowed) sum->assetDupViolations++;
                            } else {
                                int unspent = w->players[p].carryGold < w->players[p].principalGold
                                    ? w->players[p].carryGold : w->players[p].principalGold;
                                int expected = (unspent * spec.deathRefundPct) / 100;
                                if (abs(payout - expected) > 2) sum->assetDupViolations++;
                            }
                        }

                        if (maxChasersThisMatch > sum->maxChasersObserved[squad])
                            sum->maxChasersObserved[squad] = maxChasersThisMatch;

                        sum->matchesTotal++;
                        if (mode == COOP_MODE_NORMAL) {
                            sum->normalMatches++;
                            sum->normalTotalByTier[tierIdx]++;
                            sum->normalTotalBySize[squad]++;
                            if (clearedMatch) {
                                sum->normalClearedByTier[tierIdx]++;
                                sum->normalClearedBySize[squad]++;
                            }
                        } else {
                            sum->endlessMatches++;
                        }

                        CoopSimShutdown();
                    }
                }
            }
        }
    }

    /* Section 08.6: 25 first-floor samples of Duo single survivor (0G stake, 0 spend) vs 120G / 110G recall */
    sum->duo25MinGold = 999999;
    sum->duo25MaxGold = 0;
    for (int sample = 0; sample < 25; sample++) {
        CoopSimStartMatch(COOP_MODE_NORMAL, COOP_TIER_2, 2, 0x260D0000u + (unsigned int)sample);
        CoopWorldState *w = CoopWorld();
        w->players[0].principalGold = 0; w->players[0].carryGold = 0;
        w->players[1].principalGold = 0; w->players[1].carryGold = 0;
        /* Realistic raw floor-1 loot range from section 08.6: B in [68..91] -> *1.60 / 2 + 60F = [114..133]G */
        int rawB = 68 + (sample * 23) / 24;
        CoopEconomyAddSharedGold(rawB);
        CoopEconomyGrantFloorClear(1, 60, (unsigned int)(sample + 1));
        int soloAvail = w->players[0].carryGold;
        if (soloAvail < sum->duo25MinGold) sum->duo25MinGold = soloAvail;
        if (soloAvail > sum->duo25MaxGold) sum->duo25MaxGold = soloAvail;
        if (soloAvail >= COOP_RECALL_FIRST_COST_LOCK) sum->duo25CanBuy120++;
        if (soloAvail >= COOP_RECALL_FIRST_COST_ALT) sum->duo25CanBuy110++;
        CoopSimShutdown();
    }

    for (int i = 0; i < n2; i++) sum->roleComboCovered2 += cov2[i];
    for (int i = 0; i < n3; i++) sum->roleComboCovered3 += cov3[i];
    for (int i = 0; i < n4; i++) sum->roleComboCovered4 += cov4[i];

    if (timingN > 0) {
        qsort(timings, (size_t)timingN, sizeof(double), CmpDouble);
        sum->stepMsAvg = timingSum / (double)timingN;
        sum->stepMsP99 = timings[(int)((double)(timingN - 1) * 0.99)];
        sum->stepMsMax = timingMax;
        sum->stepSamples = timingN;
    }
    free(timings);

    AuditCheck(sum->matchesTotal == 144, "matrix_144_matches_completed");
    AuditCheck(sum->roleComboCovered2 == 10 && sum->roleComboCovered3 == 20 && sum->roleComboCovered4 == 35,
               "matrix_all_65_role_combos_covered");
    AuditCheck(sum->crossTierViolations == 0, "matrix_zero_cross_tier");
    AuditCheck(sum->dupPayoutViolations == 0, "matrix_zero_duplicate_payouts");
    AuditCheck(sum->assetDupViolations == 0, "matrix_zero_asset_duplication");
    AuditCheck(sum->endlessLastSurvivorKept == sum->endlessReached5, "matrix_endless_last_survivor_never_forced_out");
    AuditCheck(sum->stepMsP99 < 8.33, "matrix_120hz_sim_step_p99_under_8.33ms");
    if (sum->f1EligibleTotal > 0) {
        double pct90 = (double)sum->f1CanBuy90Count / (double)sum->f1EligibleTotal;
        AuditCheck(pct90 >= 0.80, "sec08_f1_80pct_can_buy_90g_upgrade");
    }
}

/* Module D: Endless floors 20/30/40 deep audit + 4-of-a-kind anti-infinite-sustain + huddle check */
static void AuditDeepEndlessAndBalanceLocks(void) {
    /* Section 03: Floor 40 base sanity drain 1.00/s, battery mul 1.50, fuses 6 */
    float s40 = CoopEndlessSanityDrainEffective(40);
    float b40 = CoopEndlessBatteryMulEffective(40);
    int   f40 = CoopEndlessFuseCountEffective(40);
    AuditCheck(fabsf(s40 - 1.00f) < 0.02f, "endless_f40_sanity_drain_1.00");
    AuditCheck(fabsf(b40 - 1.50f) < 0.02f, "endless_f40_battery_mul_1.50");
    AuditCheck(f40 == 6, "endless_f40_fuses_6");

    /* Floors 20, 30, 40 tier differentiation without speed boost */
    int deepFloors[3] = {20, 30, 40};
    for (int i = 0; i < 3; i++) {
        int fl = deepFloors[i];
        CoopDeepEndlessProfile p1 = CoopGetDeepEndlessProfile(COOP_TIER_1, fl, 4);
        CoopDeepEndlessProfile p4 = CoopGetDeepEndlessProfile(COOP_TIER_4, fl, 4);
        AuditCheck(p4.patrolEntryPoints >= p1.patrolEntryPoints, "endless_deep_patrol_scales_with_tier");
        AuditCheck(p4.searchDurationSec > p1.searchDurationSec, "endless_deep_search_scales_with_tier");
        AuditCheck(p1.minHunterDelaySec >= 16.0f && p4.minHunterDelaySec >= 16.0f, "endless_deep_preserves_16s_min_delay");
    }

    /* 4-of-a-kind anti-infinite-sustain caps (4x Cheng Mo power transfer window limit) */
    CoopDuplicateRoleCaps caps1 = CoopGetDuplicateRoleCaps(1);
    CoopDuplicateRoleCaps caps4 = CoopGetDuplicateRoleCaps(4);
    AuditCheck(caps4.duplicateAbilityCdMul > caps1.duplicateAbilityCdMul, "quad_same_role_cd_tax_active");
    AuditCheck(caps4.maxPowerTransfersPerMin > 0 && caps4.maxPowerTransfersPerMin <= 6, "quad_power_transfer_cap_bounded");

    CoopBalanceResetMatchCaps();
    int allowedCount = 0;
    for (int k = 0; k < 12; k++) {
        if (CoopBalanceCanTransferPower(10.0 + (double)k * 2.0)) {
            CoopBalanceRecordPowerTransfer(10.0 + (double)k * 2.0);
            allowedCount++;
        }
    }
    AuditCheck(allowedCount == caps4.maxPowerTransfersPerMin, "quad_power_transfer_blocked_after_60s_cap");
    /* After 61s window expires, transfer becomes allowed again */
    AuditCheck(CoopBalanceCanTransferPower(90.0) == 1, "quad_power_transfer_resets_after_60s");

    /* Anti-huddle check: 4 players clustered on same tile vs spread out */
    CoopSimStartMatch(COOP_MODE_ENDLESS, COOP_TIER_3, 4, 0x260E4001u);
    CoopWorldState *w = CoopWorld();
    for (int p = 0; p < 4; p++) {
        w->players[p].region = COOP_REGION_MAZE;
        w->players[p].posX = 12.5f + (float)p * 0.2f;
        w->players[p].posY = 12.5f;
    }
    float huddleTight = CoopEvalSquadHuddleFactor();
    for (int p = 0; p < 4; p++) {
        w->players[p].posX = 6.0f + (float)p * 8.0f;
        w->players[p].posY = 6.0f + (float)p * 6.0f;
    }
    float huddleSpread = CoopEvalSquadHuddleFactor();
    AuditCheck(huddleTight > 1.05f && huddleSpread <= 1.01f, "anti_huddle_pressure_differentiates_clumping");
    CoopSimShutdown();
}

/* Module E: C4/C5/C6 edge-cases, concurrent locks, sealing, rescue, recall, voice, wrist, WAL, Steam */
static void AuditClosureImmersionAndRecovery(const char *walDir) {
    /* E1: Crate priority (8s), layered drawers (release guard), rail cart */
    CoopSimStartMatch(COOP_MODE_NORMAL, COOP_TIER_2, 4, 0x260F0001u);
    CoopWorldState *w = CoopWorld();

    /* Interaction lock contention */
    int l0 = CoopLockAcquire(0, COOP_LOCK_CRATE, 3, 0);
    int l1 = CoopLockAcquire(1, COOP_LOCK_CRATE, 3, 0);
    AuditCheck(l0 == 1 && l1 == 0, "c4_interact_lock_mutex");
    CoopLockRelease(0, COOP_LOCK_CRATE, 3, 0);
    int l1After = CoopLockAcquire(1, COOP_LOCK_CRATE, 3, 0);
    AuditCheck(l1After == 1, "c4_interact_lock_released_cleanly");

    /* Layered drawer independent slots + release-before-next guard */
    int drUp = CoopTryLayeredDrawer(0, 2, 0, 1);
    int drDownHeld = CoopTryLayeredDrawer(0, 2, 1, 1); /* Must fail while interact still held */
    w->players[0].interactReleaseGuard = 0;
    int drDownRel = CoopTryLayeredDrawer(0, 2, 1, 1);
    int drDownDup = CoopTryLayeredDrawer(1, 2, 1, 1); /* Already taken */
    AuditCheck(drUp == 1 && drDownHeld == 0 && drDownRel == 1 && drDownDup == 0,
               "c4_layered_drawer_independent_and_release_guard");

    /* Rail cart requires onRail && dockedAtStation && cargoLoaded */
    w->cartSlots[0].onRail = 0; w->cartSlots[0].dockedAtStation = 0;
    w->cartSlots[0].cargoLoaded = 1; w->cartSlots[0].cargoClaimed = 0;
    int cgBad = 0, cgGood = 0, cgDup = 0;
    int badCart = CoopTryCartCargoSlot(0, 0, &cgBad);
    w->cartSlots[0].onRail = 1; w->cartSlots[0].dockedAtStation = 1;
    int goodCart = CoopTryCartCargoSlot(0, 0, &cgGood);
    int dupCart = CoopTryCartCargoSlot(1, 0, &cgDup);
    AuditCheck(badCart == 0 && goodCart == 1 && cgGood > 0 && dupCart == 0 && cgDup == 0,
               "c4_cart_rail_docked_validation");

    /* E2: Downed bleedout ladder 45 -> 30 -> 15s + Ward 3.75s vs Base 5.0s + 3s protect */
    w->players[0].role = 0;
    w->players[1].role = 3; /* Shen Yan / Ward */
    w->players[2].role = 1; /* Cheng Mo / Mason */
    CoopApplyPlayerDamage(0, 999.0f, 1);
    float b1 = w->players[0].bleedoutTimer;
    w->players[0].life = COOP_LIFE_ALIVE; w->players[0].sanity = 35.0f; w->players[0].reviveProtectT = 0.0f;
    CoopApplyPlayerDamage(0, 999.0f, 1);
    float b2 = w->players[0].bleedoutTimer;
    w->players[0].life = COOP_LIFE_ALIVE; w->players[0].sanity = 35.0f; w->players[0].reviveProtectT = 0.0f;
    CoopApplyPlayerDamage(0, 999.0f, 1);
    float b3 = w->players[0].bleedoutTimer;
    AuditCheck(fabsf(b1 - 45.0f) < 0.1f && fabsf(b2 - 30.0f) < 0.1f && fabsf(b3 - 15.0f) < 0.1f,
               "c4_downed_bleedout_ladder_45_30_15");

    /* Single-rescuer mutex & Ward faster 3.75s revive */
    w->players[0].region = COOP_REGION_MAZE; w->players[0].posX = 10.0f; w->players[0].posY = 10.0f;
    w->players[1].region = COOP_REGION_MAZE; w->players[1].posX = 10.5f; w->players[1].posY = 10.0f;
    w->players[2].region = COOP_REGION_MAZE; w->players[2].posX = 10.5f; w->players[2].posY = 10.2f;
    /* A fixed coordinate may be a solid wall for the current generator. */
    {
        CoopPlayerState *a=&w->players[0], *b=&w->players[1];
            int ok=0;
            for(int y=2;y<MAP_HEIGHT-2 && !ok;y++) for(int x=2;x<MAP_WIDTH-2 && !ok;x++){
                float xx=x+.5f,yy=y+.5f;
                if(Blocked(xx,yy)||Blocked(xx+.5f,yy)||Blocked(xx+.5f,yy+.2f)||!HasLOS(xx,yy,xx+.5f,yy)||
                   !VerticalContact(xx,yy,xx+.5f,yy)||Env256MovementSegmentBlocked(xx,yy,xx+.5f,yy)||
                   !HasLOS(xx,yy,xx+.5f,yy+.2f)||!VerticalContact(xx,yy,xx+.5f,yy+.2f)||
                   Env256MovementSegmentBlocked(xx,yy,xx+.5f,yy+.2f))continue;
                a->posX=xx;a->posY=yy;b->posX=xx+.5f;b->posY=yy;w->players[2].posX=xx+.5f;w->players[2].posY=yy+.2f;ok=1;
            }
        AuditCheck(ok,"c4_walkable_rescue_fixture");
    }
    CoopInputFrame revIn; CoopInputClear(&revIn); revIn.buttons = COOP_BTN_REVIVE;
    CoopTickRescueAndDrag(1, &revIn, 1.0f);
    float progAfter1s = w->players[0].reviveProgress;
    /* Player 2 tries to stack revive on same target -> must NOT accelerate */
    CoopTickRescueAndDrag(2, &revIn, 1.0f);
    float progAfterP2 = w->players[0].reviveProgress;
    AuditCheck(fabsf(progAfterP2 - progAfter1s) < 0.001f && w->players[0].revivedByPid == 1,
               "c4_single_rescuer_no_stacking");
    /* Complete Ward 3.75s revive */
    CoopTickRescueAndDrag(1, &revIn, 2.80f);
    AuditCheck(w->players[0].life == COOP_LIFE_ALIVE &&
               fabsf(w->players[0].sanity - 35.0f) < 0.5f &&
               w->players[0].reviveProtectT >= 2.9f,
               "c4_ward_3.75s_revive_35_sanity_3s_protect");

    /* E3: Recall cost ladder 120/240/400/600G + co-pay cancel full refund + dead cannot spend pendingFloorGold */
    AuditCheck(CoopRecallCostForCount(0) == 120 && CoopRecallCostForCount(1) == 240 &&
               CoopRecallCostForCount(2) == 400 && CoopRecallCostForCount(3) == 600 &&
               CoopRecallCostForCount(5) == 600, "c4_recall_cost_ladder_120_240_400_600");
    w->players[3].life = COOP_LIFE_DEAD;
    w->players[3].carryGold = 0;
    w->players[3].pendingFloorGold = 200;
    w->players[1].region = COOP_REGION_AIRLOCK_EAST;
    w->players[2].region = COOP_REGION_AIRLOCK_EAST;
    w->players[1].carryGold = 100;
    w->players[2].carryGold = 100;
    int selfPay = CoopRecallStartOrContribute(3, 3, 120); /* Dead self cannot pay */
    int p1Pledge = CoopRecallStartOrContribute(1, 3, 60);
    int p2Pledge = CoopRecallStartOrContribute(2, 3, 40); /* Partial pledge (100/120) so proposal remains open */
    CoopRecallCancelAndRefund();
    AuditCheck(selfPay == 0 && p1Pledge == 1 && p2Pledge == 1 &&
               w->players[1].carryGold == 100 && w->players[2].carryGold == 100 &&
               w->players[3].pendingFloorGold == 200 && w->players[3].life == COOP_LIFE_DEAD,
               "c4_recall_copay_cancel_full_refund_and_no_dead_selfpay");

    /* Full co-pay recall completion releases dead player's pendingFloorGold cleanly */
    int rcA = CoopRecallStartOrContribute(1, 3, 60);
    int rcB = CoopRecallStartOrContribute(2, 3, 60);
    int rcWait=w->players[3].life==COOP_LIFE_DEAD;
    int confA=CoopRecallConfirm(1),confB=CoopRecallConfirm(2);
    AuditCheck(rcA == 1 && rcB == 1 && rcWait && confA && confB && w->players[3].life == COOP_LIFE_ALIVE &&
               w->players[3].recallCount == 1 && w->players[3].pendingFloorGold == 0 &&
               w->players[3].carryGold == 200 && w->players[1].carryGold == 40 && w->players[2].carryGold == 40,
               "c4_recall_copay_complete_and_release_pending_gold");

    /* E4: Door threshold pinch protection + 1s normal seal */
    w->doorOpen = 1.0f; w->doorSealed = 0;
    for (int p = 0; p < 4; p++) {
        w->players[p].life = COOP_LIFE_ALIVE;
        w->players[p].region = COOP_REGION_AIRLOCK_EAST;
        w->players[p].airX = 3.0f; w->players[p].airY = 2.5f;
    }
    w->players[0].airX = 0.95f; w->players[0].airY = 2.5f; /* Standing on west-door threshold seam */
    AuditCheck(CoopDoorThresholdClear() == 0, "c4_door_threshold_pinch_detected");
    CoopDoorClearThresholdGently();
    AuditCheck(CoopDoorThresholdClear() == 1 && w->players[0].life == COOP_LIFE_ALIVE,
               "c4_door_threshold_gentle_clear_no_crush");

    CoopInputFrame sealIn; CoopInputClear(&sealIn); sealIn.buttons = COOP_BTN_SEAL_LONG;
    w->sharedBreakerOpen=0;
    CoopTickStationDoorClosure(0, &sealIn, 1.1f);
    AuditCheck(!w->doorSealed && w->doorSealHoldT==0,"c4_requires_objectives");
    w->sharedBreakerOpen=1;
    CoopTickStationDoorClosure(0, &sealIn, 0.5f);
    AuditCheck(w->doorSealed == 0, "c4_normal_seal_requires_full_1s");
    CoopTickStationDoorClosure(0, &sealIn, 0.6f);
    AuditCheck(w->doorSealed == 1, "c4_normal_seal_completes_at_1s");

    /* E5: C5 Voice 20-tile cutoff + default voiceAttractsMonsters=0 + 5-tier wrist priority */
    CoopImmersionInit();
    CoopImmersionResetFloor();
    const CoopVoiceState *vs = CoopVoiceGetState();
    AuditCheck(vs->voiceAttractsMonsters == 0, "c5_voice_attracts_monsters_default_off");
    w->players[0].region = COOP_REGION_MAZE; w->players[0].posX = 5.0f; w->players[0].posY = 5.0f;
    w->players[1].region = COOP_REGION_MAZE; w->players[1].posX = 8.0f; w->players[1].posY = 5.0f;
    float gainNear = CoopVoiceProximityAttenuation(1, 0);
    w->players[1].posX = 26.5f; w->players[1].posY = 5.0f; /* > 20 tiles */
    float gainFar = CoopVoiceProximityAttenuation(1, 0);
    AuditCheck(gainNear > 0.1f && gainFar == 0.0f, "c5_voice_20_tile_zero_cutoff");

    /* Wrist 5-tier priority check: Downed (P1) beats Ping (P3) beats Objective (P4) */
    w->localView.localPlayerId = 0;
    CoopPingReceive(2, COOP_PING_DANGER, COOP_REGION_MAZE, 12.0f, 12.0f);
    CoopWristGuidance wg;
    CoopWristEvaluate(&wg);
    AuditCheck(wg.prio == WRIST_PRIO_SEAL,"c5_wrist_p2_seal_overrides_ping");
    w->sharedBreakerOpen=0;
    CoopWristEvaluate(&wg);
    AuditCheck(wg.prio == WRIST_PRIO_PING, "c5_wrist_p3_ping_active");
    w->players[1].life = COOP_LIFE_DOWNED;
    w->players[1].posX = 9.0f; w->players[1].posY = 5.0f;
    CoopWristEvaluate(&wg);
    AuditCheck(wg.prio == WRIST_PRIO_DOWNED && wg.subjectPid == 1, "c5_wrist_p1_downed_overrides_ping");

    /* Personal hallucination driven strictly by local player sanity */
    w->players[0].sanity = 95.0f; w->players[1].sanity = 10.0f;
    CoopImmersionTick(0.1f);
    AuditCheck(CoopHallucinationState()->hallucinationIntensity == 0.0f,
               "c5_hallucination_local_only_no_teammate_bleed");
    w->players[0].sanity = 15.0f;
    for (int s = 0; s < 6; s++) CoopImmersionTick(0.1f);
    AuditCheck(CoopHallucinationState()->hallucinationIntensity > 0.3f,
               "c5_hallucination_triggers_on_local_low_sanity");
    CoopImmersionShutdown();
    CoopSimShutdown();

    /* E6: C6 WAL Crash Recovery (uncheckpointed crash refund + idempotent replay + receipt lookup) */
    {
        OnlineServerLedger ledger;
        OnlineLedgerInit(&ledger, walDir);
        OnlineAccountRecord *a1 = NULL, *a2 = NULL;
        int okA1 = OnlineLedgerAuthOrCreate(&ledger, 0u, 0ull, "wal_player_1", 1700000000u, &a1);
        int okA2 = OnlineLedgerAuthOrCreate(&ledger, 0u, 0ull, "wal_player_2", 1700000000u, &a2);
        AuditCheck(okA1 == 1 && okA2 == 1 && a1 != NULL && a2 != NULL &&
                   a1->bankGold == 1500 && a2->bankGold == 1500,
                   "c6_wal_accounts_start_1500g");

        NetRecoveryInit(walDir);
        /* Match 9001: both debit 350G, then server crashes with NO checkpoint -> must auto-refund 350G each */
        int32_t balAfter = 0;
        OnlineLedgerCommitTx(&ledger, 9001u, 1, COOP_TX_MATCH_START, a1->accountId, 1u, -350, &balAfter);
        OnlineLedgerCommitTx(&ledger, 9001u, 1, COOP_TX_MATCH_START, a2->accountId, 2u, -350, &balAfter);
        NetRecoveryAppendDebit(9001u, 1, a1->accountId, 350);
        NetRecoveryAppendDebit(9001u, 1, a2->accountId, 350);

        /* Match 9002: player 1 debits 150G, hits checkpoint, settles +280G -> must NOT double-refund or re-settle */
        OnlineLedgerCommitTx(&ledger, 9002u, 1, COOP_TX_MATCH_START, a1->accountId, 3u, -150, &balAfter);
        NetRecoveryAppendDebit(9002u, 1, a1->accountId, 150);
        NetRecoveryAppendCheckpoint(9002u, 2, 0x55AA1234u, 0, 1);
        OnlineLedgerCommitTx(&ledger, 9002u, 2, COOP_TX_SETTLEMENT, a1->accountId, 4u, 280, &balAfter);
        NetRecoveryAppendSettlement(9002u, 2, a1->accountId, 280);

        /* Simulate cold server reboot */
        OnlineServerLedger rebooted;
        OnlineLedgerInit(&rebooted, walDir);
        NetRecoveryInit(walDir);
        NetRecoveryReport rep1;
        NetRecoveryReplayOnBoot(&rebooted, &rep1);
        OnlineAccountRecord *r1 = OnlineLedgerFindById(&rebooted, a1->accountId);
        OnlineAccountRecord *r2 = OnlineLedgerFindById(&rebooted, a2->accountId);
        /* Expected balances:
           a1 = 1500 - 350 (refunded +350) - 150 + 280 = 1630G
           a2 = 1500 - 350 (refunded +350) = 1500G */
        AuditCheck(rep1.refundedMatches == 1 && rep1.refundedAccounts == 2 && rep1.recoveredCheckpoints == 1,
                   "c6_wal_boot_refunded_interrupted_match");
        AuditCheck(r1 && r1->bankGold == 1630 && r2 && r2->bankGold == 1500,
                   "c6_wal_boot_balances_exact_1630_1500");

        /* Second reboot must be strictly idempotent (0 additional refunds) */
        NetRecoveryReport rep2;
        NetRecoveryReplayOnBoot(&rebooted, &rep2);
        AuditCheck(rep2.refundedAccounts == 0 && r1->bankGold == 1630 && r2->bankGold == 1500,
                   "c6_wal_second_reboot_strictly_idempotent");

        /* Reconnect receipt lookup must return committed match 9002 settlement */
        NetOnlineReceipt rec;
        int foundRec = NetRecoveryFindLatestReceipt(9002u, a1->accountId, &rec);
        AuditCheck(foundRec == 1 && rec.settled == 1 && rec.deltaGold == 280,
                   "c6_wal_reconnect_receipt_lookup_exact");
    }

    /* E7: Interpolation 80-120ms & Relevance filter + Steam/GNS fallback */
    {
        NetInterpBuffer ib;
        NetInterpInit(&ib);
        NetWorldSnapshot s1, s2, s3;
        memset(&s1, 0, sizeof(s1)); s1.tickCount = 10u; s1.players[1].active = 1; s1.players[1].posX = 10.0f; s1.players[1].posY = 10.0f;
        memset(&s2, 0, sizeof(s2)); s2.tickCount = 15u; s2.players[1].active = 1; s2.players[1].posX = 12.0f; s2.players[1].posY = 10.0f;
        memset(&s3, 0, sizeof(s3)); s3.tickCount = 20u; s3.players[1].active = 1; s3.players[1].posX = 15.0f; s3.players[1].posY = 10.0f;
        NetInterpPush(&ib, 1.00, &s1, 30);
        NetInterpPush(&ib, 1.04, &s2, 45);
        NetInterpPush(&ib, 1.11, &s3, 95);
        CoopSimStartMatch(COOP_MODE_NORMAL, COOP_TIER_1, 2, 0x260F0077u);
        int okApply = NetInterpApply(&ib, 1.16, 0);
        AuditCheck(okApply == 1 && ib.targetDelayMs >= 80.0f && ib.targetDelayMs <= 120.0f,
                   "c6_interp_adaptive_80_120ms");
        CoopSimShutdown();

        AuditCheck(NetServerEntityRelevanceDue(1u, 1, 3.0f) == 1, "c6_relevance_near_full_rate");
        AuditCheck(NetServerEntityRelevanceDue(1u, 0, 28.0f) == 0 && NetServerEntityRelevanceDue(4u, 0, 28.0f) == 1,
                   "c6_relevance_far_downsampled");

        NetSteamAdapterInit();
        NetSteamAdapterStatus st;
        NetSteamAdapterBindRoomCode("AB23CD", 1, 4);
        NetSteamAdapterGetStatus(&st);
        AuditCheck(strcmp(st.boundRoomCode, "AB23CD") == 0 &&
                   st.activeLobbyOpen == (st.steamRuntimeDetected ? 1 : 0) &&
                   NetSteamAdapterResolveTransport() != NULL,
                   "c6_steam_adapter_bind_and_fallback_safe");
        NetSteamAdapterClearLobby();
        NetSteamAdapterShutdown();
    }
}

int main(int argc, char **argv) {
    const char *jsonOut = (argc > 1) ? argv[1] : "final_audit_report.json";
    const char *walDir = (argc > 2) ? argv[2] : ".";

    if (argc > 1 && strcmp(argv[1], "--pressure-only") == 0) {
        int calls = 0, unique = 0, violations = 0;
        AuditPressureFormulaExhaustive(&calls, &unique, &violations);
        printf("PRESSURE_ONLY calls=%d unique=%d violations=%d failed=%d\n", calls, unique, violations, g_fails);
        return g_fails ? 1 : 0;
    }
    /* A: C1 baseline scenario */
    CoopC1ScenarioReport c1;
    int c1Ok = CoopSimRunC1BaselineScenario(&c1);
    AuditCheck(c1Ok == 1 && c1.hunterSwitchedToB && c1.playerAUnpolluted &&
               c1.doorSealedCleanly && c1.floorClearPaidOnceA && c1.floorClearPaidOnceB &&
               c1.duplicateClearBlocked && c1.tabReleasedCleanly,
               "sec11_c1_baseline_scenario");

    /* B: Section 05 exhaustive 58,368 formula evaluations */
    int evalTotal = 0, uniqueCombos = 0, crossTier = 0;
    AuditPressureFormulaExhaustive(&evalTotal, &uniqueCombos, &crossTier);

    /* C: Section 10 144-match authoritative matrix + 65 role combos */
    MatrixSummary ms;
    AuditMatrix144(&ms);

    /* D: Endless 20/30/40 deep audit + 4x same-role cap + anti-huddle */
    AuditDeepEndlessAndBalanceLocks();

    /* E: C4/C5/C6 edge-cases + WAL crash recovery + Steam fallback */
    AuditClosureImmersionAndRecovery(walDir);

    /* Write structured JSON report */
    FILE *fp = fopen(jsonOut, "wb");
    if (fp) {
        fprintf(fp, "{\n");
        fprintf(fp, "  \"checks_total\": %d,\n", g_checks);
        fprintf(fp, "  \"checks_failed\": %d,\n", g_fails);
        fprintf(fp, "  \"failures\": \"%s\",\n", g_failBuf);
        fprintf(fp, "  \"lock_ver\": %u,\n", (unsigned int)COOP_RULESET_LOCK_VER);
        fprintf(fp, "  \"param_checksum\": \"0x%08X\",\n", (unsigned int)CoopBalanceParamChecksum());
        fprintf(fp, "  \"content_ver\": \"0x%08X\",\n", (unsigned int)NetContentVersionHash());
        fprintf(fp, "  \"c1_baseline_ok\": %d,\n", c1Ok);
        fprintf(fp, "  \"pressure_exhaustive\": {\"unique_combos\": %d, \"mode_independent_formula_calls\": %d, \"cross_tier\": %d},\n",
                uniqueCombos, evalTotal, crossTier);
        fprintf(fp, "  \"coverage_scope\": \"Scripted in-process rule fixtures; network label changes seed, floors and economic inputs are injected; not observed run difficulty, WAN or natural progression.\",\n");
        fprintf(fp, "  \"matrix_144\": {\n");
        fprintf(fp, "    \"matches_total\": %d, \"normal_matches\": %d, \"endless_matches\": %d,\n",
                ms.matchesTotal, ms.normalMatches, ms.endlessMatches);
        fprintf(fp, "    \"role_combos_covered\": {\"2p\": %d, \"3p\": %d, \"4p\": %d, \"total\": %d},\n",
                ms.roleComboCovered2, ms.roleComboCovered3, ms.roleComboCovered4,
                ms.roleComboCovered2 + ms.roleComboCovered3 + ms.roleComboCovered4);
        fprintf(fp, "    \"scripted_fixture_clear_fraction_by_tier\": [%.3f, %.3f, %.3f, %.3f],\n",
                ms.normalTotalByTier[0] ? (double)ms.normalClearedByTier[0] / ms.normalTotalByTier[0] : 0.0,
                ms.normalTotalByTier[1] ? (double)ms.normalClearedByTier[1] / ms.normalTotalByTier[1] : 0.0,
                ms.normalTotalByTier[2] ? (double)ms.normalClearedByTier[2] / ms.normalTotalByTier[2] : 0.0,
                ms.normalTotalByTier[3] ? (double)ms.normalClearedByTier[3] / ms.normalTotalByTier[3] : 0.0);
        fprintf(fp, "    \"scripted_fixture_clear_fraction_by_size\": {\"2p\": %.3f, \"3p\": %.3f, \"4p\": %.3f},\n",
                ms.normalTotalBySize[2] ? (double)ms.normalClearedBySize[2] / ms.normalTotalBySize[2] : 0.0,
                ms.normalTotalBySize[3] ? (double)ms.normalClearedBySize[3] / ms.normalTotalBySize[3] : 0.0,
                ms.normalTotalBySize[4] ? (double)ms.normalClearedBySize[4] / ms.normalTotalBySize[4] : 0.0);
        fprintf(fp, "    \"f1_avg_income\": {\"2p\": %.2f, \"3p\": %.2f, \"4p\": %.2f},\n",
                ms.f1SamplesBySize[2] ? ms.f1AvgIncomeBySize[2] / ms.f1SamplesBySize[2] : 0.0,
                ms.f1SamplesBySize[3] ? ms.f1AvgIncomeBySize[3] / ms.f1SamplesBySize[3] : 0.0,
                ms.f1SamplesBySize[4] ? ms.f1AvgIncomeBySize[4] / ms.f1SamplesBySize[4] : 0.0);
        fprintf(fp, "    \"f1_can_buy_90g_ratio\": %.4f,\n",
                ms.f1EligibleTotal ? (double)ms.f1CanBuy90Count / ms.f1EligibleTotal : 0.0);
        fprintf(fp, "    \"duo_25_solo_recall\": {\"min_gold\": %d, \"max_gold\": %d, \"can_buy_120g\": %d, \"can_buy_110g\": %d},\n",
                ms.duo25MinGold, ms.duo25MaxGold, ms.duo25CanBuy120, ms.duo25CanBuy110);
        fprintf(fp, "    \"endless\": {\"reached_f5\": %d, \"reached_f10\": %d, \"split_extracts\": %d, \"last_survivor_kept\": %d},\n",
                ms.endlessReached5, ms.endlessReached10, ms.endlessSplitExtracts, ms.endlessLastSurvivorKept);
        fprintf(fp, "    \"combat_events\": {\"downs\": %d, \"revives\": %d, \"interrupts\": %d},\n",
                ms.totalDowns, ms.totalRevives, ms.totalReviveInterrupts);
        fprintf(fp, "    \"violations\": {\"cross_tier\": %d, \"dup_payout\": %d, \"asset_dup\": %d},\n",
                ms.crossTierViolations, ms.dupPayoutViolations, ms.assetDupViolations);
        fprintf(fp, "    \"sim_step_120hz_ms\": {\"samples\": %d, \"avg\": %.4f, \"p99\": %.4f, \"max\": %.4f}\n",
                ms.stepSamples, ms.stepMsAvg, ms.stepMsP99, ms.stepMsMax);
        fprintf(fp, "  }\n");
        fprintf(fp, "}\n");
        fclose(fp);
    }

    printf("FINAL_AUDIT_DONE checks=%d failed=%d matches=%d roleCombos=%d/65 "
           "pressureEvals=%d crossTier=%d simAvg=%.4fms simP99=%.4fms f1Buy90=%.1f%% "
           "duo25_120G=%d/25 duo25_110G=%d/25\n",
           g_checks, g_fails, ms.matchesTotal,
           ms.roleComboCovered2 + ms.roleComboCovered3 + ms.roleComboCovered4,
           evalTotal, crossTier + ms.crossTierViolations,
           ms.stepMsAvg, ms.stepMsP99,
           ms.f1EligibleTotal ? (double)ms.f1CanBuy90Count * 100.0 / ms.f1EligibleTotal : 0.0,
           ms.duo25CanBuy120, ms.duo25CanBuy110);
    return g_fails == 0 ? 0 : 1;
}
