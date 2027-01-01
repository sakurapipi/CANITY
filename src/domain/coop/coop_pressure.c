#include "coop/coop_pressure.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

static const int kPrincipals[6] = { 0, 150, 350, 650, 1000, 1500 };

static const CoopTierSpec kTierSpecs[COOP_TIER_COUNT] = {
    /* COOP_TIER_1 */ {     0,  4000, 1000, 40 },
    /* COOP_TIER_2 */ {  4000,  8000, 1120, 32 },
    /* COOP_TIER_3 */ {  8000, 13000, 1300, 24 },
    /* COOP_TIER_4 */ { 13000, 18000, 1500, 15 }
};

static const CoopPartyBudget kBudgets[COOP_MAX_PLAYERS] = {
    /* 1 player  */ { 1000, 2, 1000, 1000, 1000 },
    /* 2 players */ { 1450, 3, 1000, 1600, 1550 },
    /* 3 players */ { 1850, 4, 1000, 2100, 2050 },
    /* 4 players */ { 2250, 5, 1000, 2500, 2500 }
};

static const int kRecallCosts[4] = { 120, 240, 400, 600 };

int CoopPrincipalForIndex(int index) {
    if (index < 0) index = 0;
    if (index > 5) index = 5;
    return kPrincipals[index];
}

CoopTierSpec CoopGetTierSpec(CoopTier tier) {
    int idx = (int)tier;
    if (idx < 0) idx = 0;
    if (idx >= COOP_TIER_COUNT) idx = COOP_TIER_COUNT - 1;
    return kTierSpecs[idx];
}

CoopPartyBudget CoopGetPartyBudget(int presentPlayers) {
    if (presentPlayers < 1) presentPlayers = 1;
    if (presentPlayers > COOP_MAX_PLAYERS) presentPlayers = COOP_MAX_PLAYERS;
    return kBudgets[presentPlayers - 1];
}

int CoopRecallCostForCount(int priorRecalls) {
    if (priorRecalls < 0) priorRecalls = 0;
    if (priorRecalls >= 4) return kRecallCosts[3];
    return kRecallCosts[priorRecalls];
}

CoopPressureResult CoopComputePressure(CoopTier lockedTier,
                                       const CoopLoadInput *inputs,
                                       int count) {
    CoopPressureResult res;
    memset(&res, 0, sizeof(res));
    if ((int)lockedTier < 0 || (int)lockedTier >= COOP_TIER_COUNT) lockedTier = COOP_TIER_2;
    res.tier = lockedTier;
    CoopTierSpec spec = CoopGetTierSpec(lockedTier);

    if (!inputs || count <= 0) {
        res.teamLoadFixed1000 = 0;
        res.pressureFixed1000 = spec.lowerFixed1000;
        return res;
    }
    if (count > COOP_MAX_PLAYERS) count = COOP_MAX_PLAYERS;

    double sumU = 0.0;
    double maxU = 0.0;
    for (int i = 0; i < count; i++) {
        int k = inputs[i].principalIndex;
        if (k < 0) k = 0;
        if (k > 5) k = 5;
        double a = isfinite(inputs[i].gearScoreA) ? (double)inputs[i].gearScoreA : 0.0;
        if (a < 0.0) a = 0.0;
        if (a > 8.6) a = 8.6;
        double u = 0.60 * ((double)k / 5.0) + 0.40 * (a / 8.6);
        if (u < 0.0) u = 0.0;
        if (u > 1.0) u = 1.0;
        res.perPlayerUFixed1000[i] = (int)floor(u * 1000.0 + 0.5);
        sumU += u;
        if (u > maxU) maxU = u;
    }

    double meanU = sumU / (double)count;
    double teamT = 0.70 * meanU + 0.30 * maxU;
    if (teamT < 0.0) teamT = 0.0;
    if (teamT > 1.0) teamT = 1.0;

    int tFixed = (int)floor(teamT * 1000.0 + 0.5);
    int span = spec.upperFixed1000 - spec.lowerFixed1000;
    /* Authoritative fixed-point P = L + 0.90 * (H - L) * T, strictly within [L, H). */
    int delta = (int)(((long long)span * 900LL * (long long)tFixed + 500000LL) / 1000000LL);
    int pFixed = spec.lowerFixed1000 + delta;
    if (lockedTier < COOP_TIER_4 && pFixed >= spec.upperFixed1000) {
        pFixed = spec.upperFixed1000 - 1;
    } else if (pFixed > spec.upperFixed1000) {
        pFixed = spec.upperFixed1000;
    }

    res.teamLoadFixed1000 = tFixed;
    res.pressureFixed1000 = pFixed;
    return res;
}

int CoopComputeSettlementPayout(CoopMode mode, CoopTier tier, int depthFloor,
                                int principalGold, int finalCarryGold, int survived) {
    if (principalGold < 0) principalGold = 0;
    if (finalCarryGold < 0) finalCarryGold = 0;
    if (depthFloor < 1) depthFloor = 1;
    CoopTierSpec spec = CoopGetTierSpec(tier);

    if (!survived) {
        /* Failed run returns only tier percentage of unspent principal (no loot refund). */
        int unspent = finalCarryGold < principalGold ? finalCarryGold : principalGold;
        return (int)(((long long)unspent * (long long)spec.deathRefundPct) / 100LL);
    }

    /* Survived: return unspent principal at 1:1; scale net profit only. */
    int returnedPrincipal = finalCarryGold < principalGold ? finalCarryGold : principalGold;
    int netProfit = finalCarryGold > principalGold ? (finalCarryGold - principalGold) : 0;
    if (netProfit <= 0) return returnedPrincipal;

    /* Rounding is part of the receipt. Binary floating point used to pay 103G
     * instead of 104G for 100G at depth 2. All four tier factors are multiples
     * of 20, every depth step is a multiple of 5; cancel those factors first. */
    long long depth=1000LL+35LL*(depthFloor-1);
    long long limit=mode==COOP_MODE_ENDLESS?2000:3000;
    if(depth>limit)depth=limit;
    long long principal=principalGold<1500?principalGold:1500;
    const long long den=75000000LL;
    long long numerator=(spec.extractMulFixed1000/20)*(depth/5)*(7500+principal);
    if(numerator>3*den)numerator=3*den;
    long long total=(long long)returnedPrincipal+((long long)netProfit*numerator+den/2)/den;
    return total>INT_MAX?INT_MAX:(int)total;
}
