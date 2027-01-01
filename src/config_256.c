#include "common.h"
#include "config_256.h"

static int s_ruleVersion = CANITY_RULES_LEGACY;
static int s_seedOverrideOn = 0;
static unsigned int s_seedOverrideVal = 0u;
Canity256Runtime g_c256 = {0};

void Config256SetSeedOverride(int enabled, unsigned int seed) {
    s_seedOverrideOn = enabled ? 1 : 0;
    s_seedOverrideVal = seed;
}

int Config256GetSeedOverride(unsigned int* outSeed) {
    if (!s_seedOverrideOn) return 0;
    if (outSeed) *outSeed = s_seedOverrideVal;
    return 1;
}

int  CanityRuleVersion(void) { return s_ruleVersion; }
void CanitySetRuleVersion(int version) {
    s_ruleVersion = version >= CANITY_RULES_256_RC1 ? CANITY_RULES_256_RC1 : CANITY_RULES_LEGACY;
}
int  CanityRules256Active(void) { return s_ruleVersion >= CANITY_RULES_256_RC1; }

static int Clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

/* ------------------------------------------------------------------ */
/* 4.1 quota                                                           */
/* ------------------------------------------------------------------ */
static const FloorQuota256 kQuota[8] = {
    /* fuses box   hide  lock  fuseLock mimic shell */
    { 2, 7, 8,  5, 6,  1, 1,  1,  0,   0 },
    { 2, 8, 10, 5, 6,  1, 2,  1, 30, 180 },
    { 3, 8, 9,  5, 6,  2, 3,  2, 45, 210 },
    { 3, 8, 9,  5, 6,  2, 3,  2, 55, 240 },
    { 3, 8, 9,  5, 6,  3, 4,  2, 65, 270 },
    { 4, 9, 10, 5, 5,  3, 4,  3, 70, 300 },
    { 4, 9, 10, 4, 5,  4, 5,  3, 75, 330 },
    { 4, 9, 10, 4, 5,  4, 5,  3, 80, 360 },
};

const FloorQuota256* Config256FloorQuota(int level) {
    return &kQuota[Clamp(level, 1, 8) - 1];
}

int Config256RollOrdinaryLoot(int roll) {
    /* 32 gold, 16 battery, 13 medicine, 6 sling, 7 flare,
       6 smoke, 6 glue, 5 echo, 4 decoy, 5 empty = 100 */
    roll = Clamp(roll, 0, 99);
    if (roll < 32) return 10;
    if (roll < 48) return 2;
    if (roll < 61) return 3;
    if (roll < 67) return 5;
    if (roll < 74) return 4;
    if (roll < 80) return 6;
    if (roll < 86) return 7;
    if (roll < 91) return 8;
    if (roll < 95) return 9;
    return 0;
}

/* ------------------------------------------------------------------ */
/* 5 survival                                                          */
/* ------------------------------------------------------------------ */
float Config256ClassicSanityDrain(int level) {
    static const float v[8] = { .460f, .490f, .530f, .570f, .610f, .640f, .680f, .720f };
    return v[Clamp(level, 1, 8) - 1];
}

float Config256SecondHunterDelay(int level) {
    static const float v[8] = { 0.f, 70.f, 64.f, 58.f, 54.f, 50.f, 46.f, 42.f };
    return v[Clamp(level, 1, 8) - 1];
}

float Config256HunterPursuitExtra(int pursuers) {
    static const float v[4] = { 0.f, .75f, .95f, 1.10f };
    return v[Clamp(pursuers, 0, 3)];
}

float Config256FlashlightDrainBase(void) { /* FIXED_RESULT: 2.56 normalised flashlight base drain rate. */ return 1.05f; }

static int Diff(int d) { return Clamp(d, 0, 2); }
float Config256DiffThreatInterval(int d, float legacy) {
    static const float v[3] = { 1.50f, 1.00f, .75f };
    return CanityRules256Active() ? v[Diff(d)] : legacy;
}
float Config256DiffSanityDrain(int d, float legacy) {
    static const float v[3] = { .70f, 1.00f, 1.30f };
    return CanityRules256Active() ? v[Diff(d)] : legacy;
}
float Config256DiffQteWindow(int d, float legacy) {
    static const float v[3] = { 1.50f, 1.00f, .80f };
    return CanityRules256Active() ? v[Diff(d)] : legacy;
}
float Config256DiffWrenchWindow(int d, float legacy) {
    static const float v[3] = { 1.40f, 1.00f, .90f };
    return CanityRules256Active() ? v[Diff(d)] : legacy;
}
float Config256DiffBreathWindow(int d, float legacy) {
    static const float v[3] = { 30.f, 18.f, 10.f };
    return CanityRules256Active() ? v[Diff(d)] : legacy;
}

float Config256MapDrainStep(float* elapsed, float* cool, int mapOpen, float dt,
                            float freeRemaining, float upgradeScale) {
    if (!elapsed || !cool || !(dt > 0.f) || !isfinite(dt)) return 0.f;
    if (!(upgradeScale > 0.f) || !isfinite(upgradeScale)) upgradeScale = 1.f;
    if (!mapOpen) {
        *cool += dt;
        if (*cool > 4.0f) { *elapsed = 0.f; }
        return 0.f;
    }
    *cool = 0.f;
    float billed = dt - (freeRemaining > 0.f ? freeRemaining : 0.f);
    if (billed <= 0.f) return 0.f;
    float charge = 0.f, t = *elapsed, left = billed;
    static const float edge[3] = { 1.f, 3.f, 1e9f };
    static const float rate[3] = { 2.f, 5.f, 8.f };
    for (int i = 0; i < 3 && left > 0.f; i++) {
        if (t >= edge[i]) continue;
        float span = edge[i] - t;
        if (span > left) span = left;
        charge += span * rate[i];
        t += span;
        left -= span;
    }
    *elapsed += billed;
    return charge * upgradeScale;
}

void Config256HideRegenStep(float* hideTime, float* outsideTime, int hiding,
                            int flashlightOn, float dt,
                            float* sanityGain, float* batteryGain) {
    if (sanityGain) *sanityGain = 0.f;
    if (batteryGain) *batteryGain = 0.f;
    if (!hideTime || !outsideTime || !(dt > 0.f) || !isfinite(dt)) return;
    if (!hiding) {
        *outsideTime += dt;
        if (*outsideTime >= 10.0f) { *hideTime = 0.f; *outsideTime = 0.f; }
        return;
    }
    *outsideTime = 0.f;
    static const float edge[3] = { 10.f, 25.f, 1e9f };
    static const float san[3] = { 2.5f, 1.8f, .8f };
    static const float bat[3] = { 4.0f, 3.5f, 1.5f };
    float t = *hideTime, left = dt, s = 0.f, b = 0.f;
    for (int i = 0; i < 3 && left > 0.f; i++) {
        if (t >= edge[i]) continue;
        float span = edge[i] - t;
        if (span > left) span = left;
        s += span * san[i];
        b += span * bat[i];
        t += span;
        left -= span;
    }
    *hideTime += dt;
    if (flashlightOn) b *= .5f;
    if (sanityGain) *sanityGain = s;
    if (batteryGain) *batteryGain = b;
}

int Config256HideRepairPrice(int uses) {
    if (uses < 0) uses = 0;
    if (uses >= 6) return -1;
    return (int)floor(85.0 * pow(1.45, (double)uses) + .5);
}

/* ------------------------------------------------------------------ */
/* 6 economy                                                           */
/* ------------------------------------------------------------------ */
int Config256RefundPercent(int tier) {
    static const int v[4] = { 40, 32, 24, 15 };
    return v[Clamp(tier, 0, 3)];
}

int Config256FloorStagedBonus(int level, int noDamage, int noSpotted, int noLight) {
    if (level < 1) level = 1;
    return (noDamage ? 25 + 3 * level : 0) +
           (noSpotted ? 20 + 2 * level : 0) +
           (noLight ? 15 + 2 * level : 0);
}

float Config256GoldTierMul(int tier) {
    static const float v[16] = { 1.00f, 1.03f, 1.06f, 1.10f, 1.15f, 1.20f, 1.25f, 1.30f,
                                 1.36f, 1.42f, 1.48f, 1.54f, 1.60f, 1.65f, 1.70f, 1.75f };
    return v[Clamp(tier, 0, 15)];
}

int Config256ShopFixedBase(int kind) {
    static const int v[8] = { 25, 45, 60, 65, 80, 95, 60, 70 };
    return kind >= 0 && kind < 8 ? v[kind] : 0;
}

int Config256ShopQuote(int kind, int level, float runSeconds) {
    int base = Config256ShopFixedBase(kind);
    if (base <= 0) return 0;
    double depth = level > 1 ? level - 1 : 0;
    double minutes = floor((double)(runSeconds > 0.f ? runSeconds : 0.f) / 120.0);
    double timePart = 1.0 + fmin(.30, .015 * minutes);
    double price = ceil((double)base * (1.0 + .06 * depth) * timePart - 1e-9);
    if (price < 1) price = 1;
    return price >= INT_MAX ? INT_MAX : (int)price;
}

int Config256ServicePrice(int row, int uses, float priceMul) {
    static const int base[3] = { 20, 18, 10 };
    if (row < 0 || row > 2) return 0;
    if (uses < 0) uses = 0;
    if (!(priceMul > 0.f) || !isfinite(priceMul)) priceMul = 1.f;
    double quote = floor((double)base[row] * (double)priceMul * pow(1.7, (double)uses) + .5);
    return quote >= INT_MAX ? INT_MAX : (int)quote;
}

int Config256VaultStake(int carriedGold) {
    if (carriedGold < 0) carriedGold = 0;
    int cost = (carriedGold / 100) * 20 + (((carriedGold % 100) * 20) + 99) / 100;
    return cost < 40 ? 40 : cost;
}

int Config256VaultReturn(int stake, int roll) {
    static const int pct[5] = { 85, 95, 110, 125, 135 };
    if (stake <= 0) return 0;
    long long v = ((long long)stake * pct[Clamp(roll, 0, 4)] + 50) / 100;
    return v > INT_MAX ? INT_MAX : (int)v;
}

int Config256LegacyVaultReturn(int stake, int roll) {
    if (stake <= 0) return 0;
    roll = Clamp(roll, 0, 4);
    long long v = (long long)stake + (long long)stake * (roll - 2) * 10 / 100;
    return v > INT_MAX ? INT_MAX : (int)v;
}

int Config256VaultChestCount(unsigned roll) { return 3 + (int)(roll % 3u); }

int Config256MimicShellGold(int level) {
    if (level < 1) level = 1;
    return 120 + 30 * level;
}

void Config256ResetRun(unsigned uidLo, unsigned uidHi) {
    memset(&g_c256, 0, sizeof g_c256);
    g_c256.runUidLo = uidLo;
    g_c256.runUidHi = uidHi;
}

void Config256ResetFloor(void) {
    g_c256.floorLightUsed = 0;
    g_c256.mapDrainElapsed = 0.f;
    g_c256.mapDrainCool = 0.f;
}

int Config256AccrueFloor(int level, int noDamage, int noSpotted, int noLight) {
    if (level < 1 || level > 31) return 0;
    unsigned bit = 1u << level;
    if (g_c256.stagedFloorMask & bit) return 0;
    int add = Config256FloorStagedBonus(level, noDamage, noSpotted, noLight);
    g_c256.stagedFloorMask |= bit;
    if (add > INT_MAX - g_c256.stagedFloorBonus) add = INT_MAX - g_c256.stagedFloorBonus;
    g_c256.stagedFloorBonus += add;
    return add;
}

int Config256StagedPreview(int level, int noDamage, int noSpotted, int noLight) {
    int total = g_c256.stagedFloorBonus;
    if (level >= 1 && level <= 31 && !(g_c256.stagedFloorMask & (1u << level))) {
        int add = Config256FloorStagedBonus(level, noDamage, noSpotted, noLight);
        total = add > INT_MAX - total ? INT_MAX : total + add;
    }
    return total;
}

#ifdef _WIN32
#include "network/net_room_image.h"
/* Mutable room-owned simulation state; do not include OS handles or profiles. */
void RoomFields_config_256(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(s_ruleVersion); FIELD(s_seedOverrideOn); FIELD(s_seedOverrideVal); FIELD(g_c256);
#undef FIELD
}
#endif
