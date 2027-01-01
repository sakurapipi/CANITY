#ifndef CANITY_COOP_CLOSURE_H
#define CANITY_COOP_CLOSURE_H

#include "coop/coop_types.h"

/* CANITY 2.6.0 Connection (C4 Cooperative Closure)
 * Authoritative rules for:
 *   1. Interaction locks, concurrent crate contention, layered drawers & rail-cart cargo
 *   2. 4-role cooperative active abilities & shared stacking caps
 *   3. Downed bleedout tiers (45/30/15s), crawl (20%), drag (65%), single-rescuer revive,
 *      3s rescue protection, dead spectator cycling & multi-payer recall pod (120/240/400/600G)
 *   4. Door threshold pinch protection, 1s normal seal & 5s emergency seal (duo 30s grace)
 *   5. Multi-target AI director (party budget 1-4, chaser cap 2-5, zero speed/hearing mul)
 *   6. Normal 8F personal extraction, Endless 5F node cashout/continue, last-survivor continuation */

/* Floor reset hook for C4 state. */
void CoopClosureResetFloor(void);
void CoopReleaseSeatActions(int pid);
void CoopResetDoorHolds(void);
float CoopBarrierPace(int actor, float x,float y);
void CoopCollectorTick(int target,float dt);
int CoopPlaceFloorHunter(int index);
int CoopFinalContainmentInteract(int pid,int justPressed);
int CoopHideUsesInteract(int pid);

/* 1. Interaction locks, crates, layered drawers, cart cargo & independent cabin shop. */
int  CoopLockAcquire(int pid, CoopLockKind kind, int objectId, int subSlot);
void CoopLockRelease(int pid, CoopLockKind kind, int objectId, int subSlot);
void CoopLockReleaseAllForPlayer(int pid);
void CoopLocksTick(float dt);

void CoopDropDeadPlayersItems(void);
int CoopDropStolenAt(float x,float y,int amount);
void CoopCollectorWrench(float hx,float hy,float push,float stun,int heavy);
void CoopTickWrench(int pid,const CoopInputFrame *in,float dt);
int  CoopTryWorldInteract(int pid, int pressed);
int  CoopInteractPrompt(int pid,int english,char *out,int cap);
int  CoopTryLayeredDrawer(int pid, int drawerId, int subSlot, int interactHeld);
int  CoopTryCartCargoSlot(int pid, int cartSlotId, int *outGoldReward);
int  CoopTryBreakerRelay(int pid, int relayIndex);
int  CoopStationShopBuy(int pid, int itemId, int cost);
int  CoopStationShopRefresh(int pid, int cost);

/* 2. Four-role cooperative abilities (section 07). */
int  CoopTryRoleAbility(int pid, int altCoopBranch);

/* 3. Downed / Drag / Revive / Damage / Spectate / Recall Pod (section 07 & 08). */
void CoopApplyPlayerDamage(int pid, float sanityDamage, int canDown);
void CoopTickRescueAndDrag(int pid, const CoopInputFrame *in, float dt);
void CoopCycleSpectateTarget(int pid);
int  CoopSquadHasNoRescuePath(void);

int  CoopRecallStartOrContribute(int pid, int targetPid, int pledgeGold);
int  CoopRecallConfirm(int pid);
void CoopRecallCancelAndRefund(void);
void CoopRecallTick(float dt);

/* 4. Door threshold safety + Normal 1s seal + Emergency 5s seal (section 07). */
int  CoopDoorThresholdClear(void);
void CoopDoorClearThresholdGently(void);
int CoopCabinLegal(float x,float y);
void CoopTickStationDoorClosure(int pid, const CoopInputFrame *in, float dt);
void CoopTickEmergencyTimers(float dt);

/* 5. Multi-target AI director (Hunters, LightBeasts, Scavengers) & Endless depth scaling. */
void CoopAiDirectorResetFloor(void);
void CoopAiDirectorTick(float dt);
int  CoopAiSelectLightTarget(int beastIdx, float bx, float by);
int  CoopAiSelectScavengerTarget(float sx, float sy);
float CoopEndlessSanityDrainEffective(int floor);
float CoopEndlessBatteryMulEffective(int floor);
int   CoopEndlessFuseCountEffective(int floor);

/* 6. Floor transition staging: Normal 8F personal extraction & Endless 5F nodes (section 03). */
void CoopEnterSealedStaging(void);
int  CoopSubmitFloorVote(int pid, int voteContinueOrExtract);
void CoopTickFloorTransition(float dt);
int  CoopCountRemainingSquad(void);

/* 7. Minimal cooperative HUD overlay (called from ui_hud.c only when CoopIsActive()). */
void CoopDrawClosureHud(void);

#endif /* CANITY_COOP_CLOSURE_H */
