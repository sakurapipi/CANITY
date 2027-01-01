#include "tutorial.h"
#include "system_256.h"
#include "protocol.h"
#include "loop_api.h"
/* A confirmed plan is frozen before wallet withdrawal; floor entry is the
 * only live difficulty commit. Preview is never an AI input. */
#include "common.h"
#include "threat_tier.h"
#include "economy.h"
#include "threat.h"
#include "player_api.h"
#include "lang.h"
#include "config_256.h"
static int activeTier = 0, activeFloor = 0;
static float confirmedPlan = 0;
int ThreatTierFromPressure(float p) {
    if (!isfinite(p) || p < 0)
        return 0;
    return p >= 13 ? 3 : p >= 8 ? 2 : p >= 4 ? 1 : 0;
}


int ThreatTierRefundPercent(int tier) {
    if (CanityRules256Active()) return Config256RefundPercent(tier);
    static const int percent[] = {35, 28, 21, 15};
    return percent[tier >= 0 && tier < 4 ? tier : 0];
}

static float PlannedPressure(void) {
    return PressurePreview7(BankPreviewTier(),bankRiskPlan);
}
int PreviewThreatTier(void) { return ThreatTierFromPressure(PlannedPressure()); }
#ifndef CANITY_WEB
#include "coop/coop_session.h"
#endif
int CurrentRunThreatTier(void) {
#ifndef CANITY_WEB
    /* Cooperative protocol locks tier at match start, including the generator's
     * first query, rather than inheriting single-player bank/save settings. */
    if(CoopIsActive())return (int)CoopWorld()->roster.tier;
#endif
    return !trainingMode ? activeTier : (!guideMode && CanityRules256Active() ? Sys256TrainingTierOverride() : 0); }
int MonsterTierAtLeast(int required) { return CurrentRunThreatTier() >= required; }
void ThreatTierConfirmPlan(void) {
    confirmedPlan = PlannedPressure();
    activeFloor = 0;
    activeTier = 0;
}
void CommitThreatTierForFloor(int floor) {
    activeFloor = floor;
    activeTier=trainingMode?0:ProtocolTier(ThreatTierFromPressure(ThreatValue()));
    if(Sys256DailyActive(DAILY_TPL_EXTREME_ESCAPE) && activeTier<2)activeTier=2;
}
void ThreatTierRestore(int floor, int tier, float plan) {
    activeFloor = floor > 0 ? floor : 0;
    activeTier = tier >= 0 && tier < 4 ? tier : 0;
    confirmedPlan = isfinite(plan) ? fmaxf(0, fminf(64, plan)) : 0;
}
int ThreatTierFloor(void) { return activeFloor; }
float ThreatTierCommittedPlan(void) { return confirmedPlan; }
const char *ThreatTierLabel(int tier) {
    static const char *en[] = {"I / BASE", "II / ALTERED", "III / ENHANCED", "IV / ULTIMATE"};
    static const char *zh[] = {"一档 / 基础", "二档 / 异化", "三档 / 强化", "四档 / 终极"};
    if (tier < 0 || tier > 3)
        tier = 0;
    return Tr(en[tier], zh[tier]);
}
unsigned ThreatTierColor(int tier) {
    static const unsigned col[] = {0x79CDF2, 0xA99AFF, 0xF0C45A, 0xF12B1C};
    return col[tier >= 0 && tier < 4 ? tier : 0];
}

#ifdef _WIN32
#include "network/net_room_image.h"
/* Mutable room-owned simulation state; do not include OS handles or profiles. */
void RoomFields_threat_tier(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(activeFloor); FIELD(activeTier); FIELD(confirmedPlan);
#undef FIELD
}
#endif
