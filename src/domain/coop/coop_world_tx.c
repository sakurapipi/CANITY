#include "coop/coop_session.h"
#include "coop/coop_pressure.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

/* Section 08: Idempotent transaction ledger, physical crate ownership (8s priority),
 * cumulative shared exploration gold split, and strictly-once floor-clear payouts. */

int CoopTxExists(int floor, CoopTxKind kind, int objectId, int subSlot, int beneficiaryPid) {
    const CoopWorldState *w = CoopWorld();
    for (int i = 0; i < w->txCount; i++) {
        const CoopTxRecord *r = &w->txLog[i];
        if (r->matchId == w->matchId &&
            r->floor == floor &&
            r->kind == (int)kind &&
            r->objectId == objectId &&
            r->subSlot == subSlot &&
            r->beneficiaryPid == beneficiaryPid) {
            return 1;
        }
    }
    return 0;
}

int CoopTxCommit(int floor, CoopTxKind kind, int objectId, int subSlot,
                 unsigned int opSeq, int beneficiaryPid, int amount) {
    CoopWorldState *w = CoopWorld();
    if (CoopTxExists(floor, kind, objectId, subSlot, beneficiaryPid)) {
        return 0; /* Idempotent reject: already committed */
    }
    /* Do not let optional purchases/loot consume the per-seat clear and settlement slots. */
    int reserved=(kind==COOP_TX_FLOOR_CLEAR||kind==COOP_TX_SETTLEMENT)?0:2*COOP_MAX_PLAYERS;
    if (w->txCount >= COOP_MAX_TX_LOG-reserved) {
        return 0;
    }
    CoopTxRecord *r = &w->txLog[w->txCount++];
    r->matchId = w->matchId;
    r->floor = floor;
    r->kind = (int)kind;
    r->objectId = objectId;
    r->subSlot = subSlot;
    r->opSeq = opSeq;
    r->beneficiaryPid = beneficiaryPid;
    r->amount = amount;
    return 1;
}

/* disconnectTimer is remaining grace, NOT elapsed absence. */
static int RewardEligible(const CoopWorldState*w,int i){
    const CoopPlayerState*p=&w->players[i];
    return p->active && (w->floorEligibleMask&(1<<i)) && p->idleTimer<=COOP_DISCONNECT_GRACE_S &&
      (p->seat==COOP_SEAT_CONNECTED||(p->seat==COOP_SEAT_DISCONNECTED&&p->disconnectTimer>0));
}
/* A fractional remainder is carried between newly earned tranches, never old balances. */
void CoopEconomyAddSharedGold(int rawGold) {
    CoopWorldState *w = CoopWorld();
    if (rawGold <= 0) return;

    int eligibleIds[COOP_MAX_PLAYERS];
    int eligibleCount = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (!RewardEligible(w,i)) continue;
        eligibleIds[eligibleCount++] = i;
    }
    if (eligibleCount <= 0) return;

    CoopPartyBudget b = CoopGetPartyBudget(eligibleCount);
    /* Add only this earning: a departed seat keeps all previous credits. */
    long long scaled=(long long)rawGold*b.goldPoolMulFixed1000+w->rewardMilliCarry;
    int delta=(int)(scaled/1000);
    w->rewardMilliCarry=(int)(scaled%1000);
    w->sharedGoldRawTotal+=rawGold;
    w->sharedGoldPoolTotal+=delta;
    int start=0;
    while(start<eligibleCount && eligibleIds[start]<w->sharedGoldRemainderCursor) ++start;
    start%=eligibleCount;
    int remainder=delta%eligibleCount;
    for(int k=0;k<eligibleCount;k++) {
        CoopPlayerState *p=&w->players[eligibleIds[(start+k)%eligibleCount]];
        int give=delta/eligibleCount+(k<remainder);
        p->sharedGoldReceived+=give;
        if(p->life==COOP_LIFE_DEAD) p->pendingFloorGold+=give; else p->carryGold+=give;
    }
    if(remainder) w->sharedGoldRemainderCursor=eligibleIds[(start+remainder)%eligibleCount];
}

/* Section 08.2 & 08.5: Floor-clear reward F is paid strictly once per eligible player per floor. */
int CoopEconomyGrantFloorClear(int floor, int baseFloorGold, unsigned int opSeq) {
    CoopWorldState *w = CoopWorld();
    if (baseFloorGold <= 0 || w->floor!=floor || w->floorClearDispatched) return 0;
    int grantedPlayers = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        CoopPlayerState *p = &w->players[i];
        if (!RewardEligible(w,i)) continue;
        if (!CoopTxCommit(floor, COOP_TX_FLOOR_CLEAR, floor, 0, opSeq, i, baseFloorGold)) {
            continue; /* Already paid on this floor */
        }
        p->floorGoldPaidLevel = floor;
        if (p->life == COOP_LIFE_DEAD) {
            /* Held until recalled; cannot pay own recall fee before revival. */
            p->pendingFloorGold += baseFloorGold;
        } else {
            p->carryGold += baseFloorGold;
        }
        grantedPlayers++;
    }
    w->floorClearDispatched = 1;
    return grantedPlayers;
}

/* Section 08.1: Physical item generated once; first interactor gets 8s pickup priority. */
int CoopCrateTryClaim(int pid, int crateIdx, int *outHasPhysicalLoot) {
    CoopWorldState *w = CoopWorld();
    if (outHasPhysicalLoot) *outHasPhysicalLoot = 0;
    if (pid < 0 || pid >= COOP_MAX_PLAYERS || !w->players[pid].active) return 0;
    if (crateIdx < 0 || crateIdx >= MAX_CONTAINERS) return 0;

    CoopCrateClaim *c = &w->crateClaims[crateIdx];
    if (c->contentsTaken) return 0;

    if (c->claimedByPid < 0) {
        c->claimedByPid = pid;
        c->priorityTimer = COOP_LOOT_PRIORITY_S;
    } else if (c->claimedByPid != pid && c->priorityTimer > 0.0f) {
        return 0; /* Locked by another player's 8-second priority window */
    }

    if (!CoopTxCommit(w->floor, COOP_TX_LOOT_CRATE, crateIdx, 0, w->tickCount, pid, 1)) {
        return 0;
    }
    c->contentsTaken = 1;
    c->priorityTimer = 0.0f;
    w->players[pid].participatedFloor = 1;
    if (outHasPhysicalLoot) *outHasPhysicalLoot = 1;
    return 1;
}

void CoopCrateTickClaims(float dt) {
    CoopWorldState *w = CoopWorld();
    if (dt <= 0.0f) return;
    for (int i = 0; i < MAX_CONTAINERS; i++) {
        CoopCrateClaim *c = &w->crateClaims[i];
        if (c->claimedByPid >= 0 && !c->contentsTaken && c->priorityTimer > 0.0f) {
            c->priorityTimer -= dt;
            if (c->priorityTimer < 0.0f) c->priorityTimer = 0.0f;
        }
    }
}
