#include "coop/coop_sim.h"
#include "coop/coop_session.h"
#include "airlock.h"
#include "entity.h"
#include "world_api.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

/* Section 11 fixed C1 baseline dual-player regression scenario:
 * Two players on the same floor, opposite sides of the same west station door:
 *   - Player A inside cabin: flashlight OFF, hidden in embedded booth, Tab pressed then released.
 *   - Player B in maze: flashlight ON, sprinting, throwing and arming a decoy.
 *   - Hunter starts locked near the doorway, then hears B's decoy and switches target to B's decoy.
 *   - Player A suffers zero battery drain, zero sanity/view/menu/Tab/wallet pollution from B.
 *   - Player B enters cabin, both rendezvous and hold long-seal (1.0s) -> door seals cleanly,
 *     floor-clear reward paid strictly once per player, duplicate trigger blocked idempotently. */

int CoopSimRunC1BaselineScenario(CoopC1ScenarioReport *out) {
    CoopC1ScenarioReport rep;
    memset(&rep, 0, sizeof(rep));
    rep.hunterTargetPlayerId = -1;

    if (!CoopSimStartMatch(COOP_MODE_NORMAL, COOP_TIER_2, 2, 0x260C01u)) {
        if (out) *out = rep;
        return 0;
    }

    CoopWorldState *w = CoopWorld();
    CoopPlayerState *pA = &w->players[0];
    CoopPlayerState *pB = &w->players[1];

    AirDoor d0;
    memset(&d0, 0, sizeof(d0));
    if (!AirGetDoor(0, &d0)) {
        CoopSimShutdown();
        if (out) *out = rep;
        return 0;
    }

    w->sharedBreakerOpen=1; /* Both actors start at an already powered doorway. */
    /* Place A inside external station cabin, light OFF, hidden in booth 0 */
    pA->region = COOP_REGION_AIRLOCK_EAST;
    pA->posX = floorf(d0.x) + 0.5f;
    pA->posY = floorf(d0.y) + 0.5f;
    pA->airX = 4.20f;
    pA->airY = 1.65f;
    pA->flashlightOn = 0;
    pA->cabinBoothSlot = 0;
    pA->sanity = pA->sanityMax;
    pA->battery = pA->batteryMax;
    pA->carryGold = 0;
    pA->items[5] = 0; /* A holds no decoys */

    /* Place B in maze outside the west door, light ON, equipped with decoy doll (slot 5) */
    float bx = d0.x - d0.nx * 1.6f;
    float by = d0.y - d0.ny * 1.6f;
    if (Blocked(bx, by)) { bx = d0.x - d0.nx * 0.6f; by = d0.y - d0.ny * .6f; }
    pB->region = COOP_REGION_MAZE;
    pB->posX = bx;
    pB->posY = by;
    pB->dirX = -d0.nx;
    pB->dirY = -d0.ny;
    pB->flashlightOn = 1;
    pB->items[5] = 2;
    pB->selectedItem = 5;
    pB->carryGold = 0;

    /* Spawn Hunter 0 in maze near doorway, initially drawn toward doorway noise */
    monHunters[0].active = 1;
    monHunters[0].x = d0.x - d0.nx * 2.5f;
    monHunters[0].y = d0.y-d0.ny*2.5f;
    if (Blocked(monHunters[0].x, monHunters[0].y)) {
        monHunters[0].x = pB->posX;
        monHunters[0].y = pB->posY;
    }
    monHunters[0].stun = 0.0f;
    w->hunters[0].chasing = 1;
    w->hunters[0].targetPlayerId = 0;
    w->hunters[0].targetOwnerPlayerId = 0;
    w->hunters[0].targetScore = 25.0f;
    w->hunters[0].lockTimer = 0.0f; /* Eligible to switch once B emits stronger decoy */

    float aSan0 = pA->sanity;
    float aBat0 = pA->battery;
    float aDirX0 = pA->dirX, aDirY0 = pA->dirY;

    CoopInputFrame in[COOP_MAX_PLAYERS];

    /* Phase 1 (2.0s @ 120Hz = 240 ticks):
     * A presses Tab for 10 ticks then releases (verifies clean Tab release); stays dark & hidden.
     * B sprints, charges + throws decoy, arms decoy, turns camera, opens menu briefly. */
    for (int t = 0; t < 240; t++) {
        for (int i = 0; i < COOP_MAX_PLAYERS; i++) CoopInputClear(&in[i]);
        in[0].seq = (unsigned int)(t + 1);
        if (t < 10) in[0].buttons |= COOP_BTN_TAB;

        in[1].seq = (unsigned int)(t + 1);
        in[1].selectedItem = 5;
        in[1].buttons |= COOP_BTN_SPRINT;
        in[1].turnYawDelta = 0.005f;
        if (t >= 5 && t < 35) {
            in[1].buttons |= COOP_BTN_THROW;
            in[1].throwCharge = 0.6f;
        }
        if (t == 42) in[1].buttons |= COOP_BTN_ARM_DECOY;
        if (t >= 80 && t < 110) in[1].buttons |= COOP_BTN_MENU_OPEN;

        CoopSimStep(in, COOP_TICK_DT);
    }

    rep.hunterTargetPlayerId = w->hunters[0].targetOwnerPlayerId;
    rep.hunterSwitchedToB = (w->hunters[0].targetOwnerPlayerId == 1 && w->hunters[0].targetIsDecoy == 1);
    rep.playerBDecoyEmitted = (pB->decoysPlaced && pB->decoysArmed && pB->items[5] == 1);
    rep.tabReleasedCleanly = (pA->tabOverlayOpen == 0);
    rep.playerAUnpolluted = (pA->flashlightOn == 0 &&
                             fabsf(pA->battery - aBat0) < 0.001f &&
                             fabsf(pA->sanity - aSan0) < 0.001f &&
                             fabsf(pA->dirX - aDirX0) < 0.001f &&
                             fabsf(pA->dirY - aDirY0) < 0.001f &&
                             pA->menuOpen == 0 &&
                             pA->items[5] == 0 &&
                             pB->battery < pB->batteryMax - 0.5f);

    /* Phase 2: B enters cabin to rendezvous with A, A exits booth, hold long-seal >= 1.0s */
    /* The objective is independently exercised by the economy lane; this fixture
     * starts with a powered door. Cross it using the same 120Hz input as players. */
    pB->dirX=d0.nx; pB->dirY=d0.ny;
    for(int t=0;t<220;t++){
        for(int i=0;i<COOP_MAX_PLAYERS;i++)CoopInputClear(&in[i]);
        if(!t)in[0].buttons=COOP_BTN_HIDE;
        in[1].moveForward=1;CoopSimStep(in,COOP_TICK_DT);
        if(pB->region==COOP_REGION_AIRLOCK_EAST && pB->airX>2.f)break;
    }

    for (int t = 0; t < 140; t++) {
        for (int i = 0; i < COOP_MAX_PLAYERS; i++) CoopInputClear(&in[i]);
        in[0].buttons |= COOP_BTN_SEAL_LONG;
        CoopSimStep(in, COOP_TICK_DT);
    }

    rep.doorSealedCleanly = (w->doorSealed == 1 && w->doorOpen == 0.0f);
    int goldAAfterSeal = pA->carryGold;
    int goldBAfterSeal = pB->carryGold;
    rep.floorClearPaidOnceA = (goldAAfterSeal > 0 && pA->floorGoldPaidLevel == 1);
    rep.floorClearPaidOnceB = (goldBAfterSeal > 0 && pB->floorGoldPaidLevel == 1);

    /* Attempt duplicate floor-clear grant -> must be blocked idempotently */
    int dupCount = CoopEconomyGrantFloorClear(1, 80, w->tickCount + 1u);
    rep.duplicateClearBlocked = (dupCount == 0 && pA->carryGold == goldAAfterSeal && pB->carryGold == goldBAfterSeal);

    rep.playerASanity = pA->sanity;
    rep.playerABattery = pA->battery;
    rep.playerBSanity = pB->sanity;
    rep.playerBBattery = pB->battery;
    rep.playerAGold = pA->carryGold;
    rep.playerBGold = pB->carryGold;
    rep.pressureFixed1000 = w->pressureFixed1000;

    rep.ok = (rep.hunterSwitchedToB && rep.playerAUnpolluted && rep.playerBDecoyEmitted &&
              rep.doorSealedCleanly && rep.floorClearPaidOnceA && rep.floorClearPaidOnceB &&
              rep.duplicateClearBlocked && rep.tabReleasedCleanly);

    CoopSimShutdown();
    if (out) *out = rep;
    return rep.ok;
}
