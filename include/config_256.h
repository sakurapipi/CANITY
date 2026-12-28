/*
 * CANITY 2.56 RC1 -- single normalised configuration centre.
 *
 * Every 2.56 number lives here. Runs started under the legacy rules
 * (anything resumed from a pre-v48 save) keep the 2.55 values, so an old
 * run is never silently rebalanced.
 */
#ifndef CANITY_CONFIG_256_H
#define CANITY_CONFIG_256_H

#include "common.h"

enum { CANITY_RULES_LEGACY = 0, CANITY_RULES_256_RC1 = 256 };
/* Internal version of map/object placement. Keep gameplay rules and the
 * save envelope unchanged; a restored older run retains its own layout. */
enum { CANITY_MAPGEN_256_ALCOVE = 257, CANITY_MAPGEN_256_DENSE = 258 };
/* Treat only known versions as compatible. Never accept a future marker
 * just because its numeric value is higher. */
static inline int CanityMapGenUsesAlcoves(int version) {
    return version==CANITY_MAPGEN_256_ALCOVE || version==CANITY_MAPGEN_256_DENSE;
}
static inline int CanityMapGenSupported(int version) {
    return version==0 || version==CANITY_RULES_256_RC1 || CanityMapGenUsesAlcoves(version);
}

int  CanityRuleVersion(void);
void CanitySetRuleVersion(int version);
int  CanityRules256Active(void);

/* ---- section 4.1: classic eight-floor quota ---- */
typedef struct {
    int fuses;
    int minBox, maxBox;
    int minHide, maxHide;
    int minLock, maxLock;
    int minFuseLock;
    int mimicBasePct;
    int mimicShellBaseGold;
} FloorQuota256;

const FloorQuota256* Config256FloorQuota(int level);

/* ---- section 4.2: ordinary non-fuse crate drop table ----
   Returns a Container.content id: 10 gold, 2 battery, 3 medicine,
   5 sling, 4 flare, 6 smoke, 7 glue, 8 echo, 9 decoy, 0 empty. */
int Config256RollOrdinaryLoot(int roll0to99);

/* ---- section 5: survival and difficulty ---- */
float Config256ClassicSanityDrain(int level);
float Config256SecondHunterDelay(int level);   /* 0 = forbidden */
float Config256HunterPursuitExtra(int pursuers);
float Config256FlashlightDrainBase(void);

float Config256DiffThreatInterval(int difficulty, float legacy);
float Config256DiffSanityDrain(int difficulty, float legacy);
float Config256DiffQteWindow(int difficulty, float legacy);
float Config256DiffWrenchWindow(int difficulty, float legacy);
float Config256DiffBreathWindow(int difficulty, float legacy);

/* Segmented minimap drain. 0-1 s: 2/s, 1-3 s: 5/s, afterwards 8/s.
   Closing for more than 4 s resets the ramp. Returns the battery to charge. */
float Config256MapDrainStep(float* elapsed, float* cool, int mapOpen, float dt,
                            float freeRemaining, float upgradeScale);

/* Segmented hiding recovery. Leaving cover keeps the ramp for 10 s. */
void  Config256HideRegenStep(float* hideTime, float* outsideTime, int hiding,
                             int flashlightOn, float dt,
                             float* sanityGain, float* batteryGain);
int   Config256HideRepairPrice(int uses);      /* -1 once the run limit is hit */

/* ---- section 6: economy ---- */
#define CONFIG256_PERF_NO_DAMAGE 1.35f
#define CONFIG256_PERF_UNSEEN    1.25f
#define CONFIG256_PERF_NO_LIGHT  1.15f
int   Config256RefundPercent(int tier);
int   Config256FloorStagedBonus(int level, int noDamage, int noSpotted, int noLight);
float Config256GoldTierMul(int tier);
int   Config256ShopFixedBase(int kind);        /* kinds 0..7 */
int   Config256ShopQuote(int kind, int level, float runSeconds);
int   Config256ServicePrice(int row, int uses, float priceMul);
int   Config256VaultStake(int carriedGold);
int   Config256VaultReturn(int stake, int roll);
int   Config256VaultChestCount(unsigned roll);
int   Config256MimicShellGold(int level);

/* Legacy 2.55 constants stay available for old runs and for paired tests. */
int   Config256LegacyVaultReturn(int stake, int roll);

/* ---- per-run runtime state that rides in the v48 save tail ---- */
typedef struct {
    int mapGenVersion, floorSeed256, noDirectSupplyStreak, stagedFloorBonus;
    unsigned stagedFloorMask;
    float hideSegmentTime, hideOutsideTime, mapDrainElapsed, mapDrainCool;
    int floorLightUsed, settleCommitted;
    unsigned runUidLo, runUidHi;
} Canity256Runtime;
extern Canity256Runtime g_c256;
void Config256ResetRun(unsigned uidLo, unsigned uidHi);
void Config256ResetFloor(void);
/* Floor bonus is staged exactly once per floor; never carried gold. */
int  Config256AccrueFloor(int level, int noDamage, int noSpotted, int noLight);
int  Config256StagedPreview(int level, int noDamage, int noSpotted, int noLight);
/* Optional deterministic floor seed override for reproducible verification. */
void Config256SetSeedOverride(int enabled, unsigned int seed);
int  Config256GetSeedOverride(unsigned int* outSeed);

#endif
