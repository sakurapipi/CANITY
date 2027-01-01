#ifndef CANITY_COOP_PRESSURE_H
#define CANITY_COOP_PRESSURE_H

#include "coop/coop_types.h"

/* Section 05/06/08 deterministic, server-authoritative fixed-point math.
 * Room tier is locked by the room; carried gold and gear only adjust intra-tier
 * pressure P within [L, L + 0.90*(H - L)], guaranteeing zero cross-tier jumps. */

typedef struct {
    int lowerFixed1000;        /* L * 1000 */
    int upperFixed1000;        /* H * 1000 */
    int extractMulFixed1000;   /* 1000 / 1120 / 1300 / 1500 */
    int deathRefundPct;        /* 40 / 32 / 24 / 15 */
} CoopTierSpec;

typedef struct {
    int reinforceMulFixed1000; /* 1000 / 1450 / 1850 / 2250 */
    int activeChaserCap;       /* 2 / 3 / 4 / 5 */
    int extraSpeedFixed1000;   /* Always 1000 (1.00x) per section 04/06 */
    int goldPoolMulFixed1000;  /* 1000 / 1600 / 2100 / 2500 */
    int supplyMulFixed1000;    /* 1000 / 1550 / 2050 / 2500 */
} CoopPartyBudget;

typedef struct {
    int principalIndex;        /* 0..5 */
    float gearScoreA;          /* Passive (0 in coop) + gear score, clamped [0, 8.6] */
} CoopLoadInput;

typedef struct {
    CoopTier tier;
    int teamLoadFixed1000;     /* T * 1000 */
    int pressureFixed1000;     /* P * 1000 */
    int perPlayerUFixed1000[COOP_MAX_PLAYERS];
} CoopPressureResult;

int CoopPrincipalForIndex(int index);
CoopTierSpec CoopGetTierSpec(CoopTier tier);
CoopPartyBudget CoopGetPartyBudget(int presentPlayers);
int CoopRecallCostForCount(int priorRecalls);

/* Computes fixed-point intra-tier pressure P = L + 0.90 * (H - L) * T. */
CoopPressureResult CoopComputePressure(CoopTier lockedTier,
                                       const CoopLoadInput *inputs,
                                       int count);

/* Computes personal settlement return (section 08.4).
 * Survived: principal returned + net profit scaled by tier * depth * principal premium (cap 3.0x).
 * Failed: unspent principal * tier death refund pct; loot is not refunded. */
int CoopComputeSettlementPayout(CoopMode mode, CoopTier tier, int floor,
                                int principalGold, int finalCarryGold, int survived);

#endif /* CANITY_COOP_PRESSURE_H */
