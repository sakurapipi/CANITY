/* CANITY 2.6.0 Connection (C6 Balance & Stability Lock)
 * Frozen cooperative balance parameters, duplicate-role anti-sustain caps,
 * and deep Endless tier differentiation profiles. */

#include "coop/coop_balance_lock.h"
#include "coop/coop_pressure.h"
#include "coop/coop_session.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

#define POWER_TRANSFER_HISTORY_MAX 8

static double s_powerTransferTimes[POWER_TRANSFER_HISTORY_MAX];
static int    s_powerTransferCount = 0;

static uint32_t FnvU32(uint32_t h, uint32_t v) {
    for (int i = 0; i < 4; i++) {
        h ^= (v >> (i * 8)) & 0xFFu;
        h *= 16777619u;
    }
    return h;
}

uint32_t CoopBalanceParamChecksum(void) {
    uint32_t h = 2166136261u;
    h = FnvU32(h, COOP_RULESET_LOCK_VER);
    h = FnvU32(h, (uint32_t)COOP_START_BANK_GOLD);
    h = FnvU32(h, (uint32_t)COOP_RECALL_FIRST_COST_LOCK);
    for (int k = 0; k < 6; k++) {
        h = FnvU32(h, (uint32_t)CoopPrincipalForIndex(k));
    }
    for (int t = 0; t < COOP_TIER_COUNT; t++) {
        CoopTierSpec ts = CoopGetTierSpec((CoopTier)t);
        h = FnvU32(h, (uint32_t)ts.lowerFixed1000);
        h = FnvU32(h, (uint32_t)ts.upperFixed1000);
        h = FnvU32(h, (uint32_t)ts.extractMulFixed1000);
        h = FnvU32(h, (uint32_t)ts.deathRefundPct);
    }
    for (int p = 1; p <= COOP_MAX_PLAYERS; p++) {
        CoopPartyBudget pb = CoopGetPartyBudget(p);
        h = FnvU32(h, (uint32_t)pb.reinforceMulFixed1000);
        h = FnvU32(h, (uint32_t)pb.activeChaserCap);
        h = FnvU32(h, (uint32_t)pb.extraSpeedFixed1000);
        h = FnvU32(h, (uint32_t)pb.goldPoolMulFixed1000);
        h = FnvU32(h, (uint32_t)pb.supplyMulFixed1000);
    }
    for (int r = 0; r < 5; r++) {
        h = FnvU32(h, (uint32_t)CoopRecallCostForCount(r));
    }
    return h ? h : 1u;
}

CoopDuplicateRoleCaps CoopGetDuplicateRoleCaps(int identicalRoleCount) {
    CoopDuplicateRoleCaps c;
    c.maxConcurrentSpeedAuras = 2;
    c.maxPowerTransfersPerMin = 2; /* Blocks 4x Cheng Mo endless battery ping-pong */
    c.maxActiveMemoryDecoys   = 2;
    c.maxActiveAllyShields    = 2;
    if (identicalRoleCount >= 4) c.duplicateAbilityCdMul = 1.25f;
    else if (identicalRoleCount == 3) c.duplicateAbilityCdMul = 1.15f;
    else c.duplicateAbilityCdMul = 1.00f;
    return c;
}

void CoopBalanceResetMatchCaps(void) {
    memset(s_powerTransferTimes, 0, sizeof(s_powerTransferTimes));
    s_powerTransferCount = 0;
}

int CoopBalanceCanTransferPower(double simTimeSec) {
    int recent = 0;
    for (int i = 0; i < s_powerTransferCount; i++) {
        if (simTimeSec - s_powerTransferTimes[i] <= 60.0) recent++;
    }
    CoopDuplicateRoleCaps caps = CoopGetDuplicateRoleCaps(4);
    return recent < caps.maxPowerTransfersPerMin;
}

void CoopBalanceRecordPowerTransfer(double simTimeSec) {
    /* Compact expired entries older than 60s */
    int out = 0;
    for (int i = 0; i < s_powerTransferCount; i++) {
        if (simTimeSec - s_powerTransferTimes[i] <= 60.0) {
            s_powerTransferTimes[out++] = s_powerTransferTimes[i];
        }
    }
    s_powerTransferCount = out;
    if (s_powerTransferCount < POWER_TRANSFER_HISTORY_MAX) {
        s_powerTransferTimes[s_powerTransferCount++] = simTimeSec;
    }
}

/* Section 04 & 06: Deep Endless differentiates tiers through patrol entries, search persistence,
 * and reinforcement wave formation while strictly retaining >= 16s hunter spawn delay and 1.00x speed. */
CoopDeepEndlessProfile CoopGetDeepEndlessProfile(CoopTier tier, int floor, int presentPlayers) {
    CoopDeepEndlessProfile p;
    int t = (int)tier;
    if (t < 0) t = 0;
    if (t >= COOP_TIER_COUNT) t = COOP_TIER_COUNT - 1;
    int deepFactor = (floor >= 31) ? 2 : ((floor >= 15) ? 1 : 0);

    p.patrolEntryPoints = 2 + t + deepFactor;
    p.searchDurationSec = 7.5f + (float)t * 2.5f + (float)deepFactor * 2.0f;
    p.reinforceWaveSize = 1 + (presentPlayers >= 3 ? 1 : 0) + (t >= 2 && deepFactor >= 1 ? 1 : 0);
    p.minHunterDelaySec = 16.0f; /* Never breaks section 04 16s minimum delay floor */
    p.huddlePenaltyMul  = CoopEvalSquadHuddleFactor();
    return p;
}

/* Detects 3-4 players tightly clumped in the maze to prevent zero-pressure stacking. */
float CoopEvalSquadHuddleFactor(void) {
    const CoopWorldState *w = CoopWorld();
    float cx = 0.0f, cy = 0.0f;
    int count = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        const CoopPlayerState *p = &w->players[i];
        if (!p->active || p->life != COOP_LIFE_ALIVE || p->region != COOP_REGION_MAZE) continue;
        cx += p->posX; cy += p->posY; count++;
    }
    if (count < 3) return 1.0f;
    cx /= (float)count;
    cy /= (float)count;
    float avgDist = 0.0f;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        const CoopPlayerState *p = &w->players[i];
        if (!p->active || p->life != COOP_LIFE_ALIVE || p->region != COOP_REGION_MAZE) continue;
        avgDist += hypotf(p->posX - cx, p->posY - cy);
    }
    avgDist /= (float)count;
    if (avgDist >= 3.2f) return 1.0f;
    /* Clumped tightly (< 3.2 tiles avg radius): escalates monster investigation radius/rate up to 1.40x. */
    float tightness = (3.2f - avgDist) / 3.2f;
    return 1.0f + 0.40f * tightness;
}
