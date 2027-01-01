#ifndef CANITY_COOP_BALANCE_LOCK_H
#define CANITY_COOP_BALANCE_LOCK_H

#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#include "coop/coop_types.h"

/* CANITY 2.6.0 Connection (C6 Balance & Stability Lock)
 * Frozen first-release balance parameters (sections 04, 05, 06, 07, 08, 10):
 *   - Parameter checksum folded into NetContentVersionHash()
 *   - 4-of-a-kind duplicate role shared sustainability caps (anti infinite sustain)
 *   - Deep Endless tier differentiation via patrol entry, search duration & formation
 *   - Recall first-tier floor cost config (120G default; 110G fallback tuned constant) */

#define COOP_RULESET_LOCK_VER        2606u
#define COOP_RECALL_FIRST_COST_LOCK  120
#define COOP_RECALL_FIRST_COST_ALT   110

typedef struct {
    int   maxConcurrentSpeedAuras;   /* Role 00 Survivor: max 1 active aura per ally, shared cap 2 */
    int   maxPowerTransfersPerMin;   /* Role 01 Cheng Mo: prevents 4x Cheng Mo infinite battery loop */
    int   maxActiveMemoryDecoys;     /* Role 02 Lin Cen: max 2 simultaneous echo decoys squad-wide */
    int   maxActiveAllyShields;      /* Role 03 Shen Yan: max 2 simultaneous ally guards squad-wide */
    float duplicateAbilityCdMul;     /* Mild shared cooldown tax when 3-4 identical roles stack */
} CoopDuplicateRoleCaps;

typedef struct {
    int   patrolEntryPoints;         /* Scales with tier in deep Endless floors */
    float searchDurationSec;         /* Longer investigation at higher tiers */
    int   reinforceWaveSize;         /* Coordinated wave count without breaking base speed */
    float minHunterDelaySec;         /* Preserves >= 16s floor minimum delay (section 04) */
    float huddlePenaltyMul;          /* Prevents zero-pressure 4-player clumping */
} CoopDeepEndlessProfile;

/* Returns deterministic checksum over all frozen C6 balance tables. */
uint32_t CoopBalanceParamChecksum(void);

/* Returns frozen anti-stacking caps for 2/3/4 identical roles. */
CoopDuplicateRoleCaps CoopGetDuplicateRoleCaps(int identicalRoleCount);

/* Checks whether a role-01 power transfer is allowed within the squad 60s window. */
int  CoopBalanceCanTransferPower(double simTimeSec);
void CoopBalanceRecordPowerTransfer(double simTimeSec);
void CoopBalanceResetMatchCaps(void);

/* Computes deep Endless tier differentiation without adding speed multipliers. */
CoopDeepEndlessProfile CoopGetDeepEndlessProfile(CoopTier tier, int floor, int presentPlayers);

/* Evaluates squad clumping factor [1.0, 1.45] to prevent zero-pressure huddling. */
float CoopEvalSquadHuddleFactor(void);

#endif /* CANITY_COOP_BALANCE_LOCK_H */
