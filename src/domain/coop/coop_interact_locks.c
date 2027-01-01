/* CANITY 2.6.0 Connection (C4 Cooperative Closure)
 * Concurrent interaction mutex locks, layered drawers (upper/lower sub-slots with
 * release-to-repress guard), rail-cart cargo validation, shared relay/breaker progression,
 * and per-player independent station shop purchases/refreshes. */

#include "coop/coop_closure.h"
#include "coop/coop_session.h"
#include "common.h"
#include "world_api.h"
#include "airlock.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

#define COOP_LOCK_LEASE_S 2.5f

int CoopLockAcquire(int pid, CoopLockKind kind, int objectId, int subSlot) {
    CoopWorldState *w = CoopWorld();
    if (pid < 0 || pid >= COOP_MAX_PLAYERS || !w->players[pid].active) return 0;
    if (w->players[pid].life != COOP_LIFE_ALIVE) return 0;

    int freeSlot = -1;
    for (int i = 0; i < COOP_MAX_LOCKS; i++) {
        CoopInteractLock *lk = &w->locks[i];
        if (lk->kind == (int)kind && lk->objectId == objectId && lk->subSlot == subSlot) {
            if (lk->holderPid == pid) {
                lk->holdTimer = COOP_LOCK_LEASE_S;
                return 1;
            }
            return 0; /* Mutually exclusive: already held by another teammate */
        }
        if (lk->kind == COOP_LOCK_NONE && freeSlot < 0) freeSlot = i;
    }
    if (freeSlot < 0) return 0;

    CoopInteractLock *lk = &w->locks[freeSlot];
    lk->kind = (int)kind;
    lk->objectId = objectId;
    lk->subSlot = subSlot;
    lk->holderPid = pid;
    lk->holdTimer = COOP_LOCK_LEASE_S;
    return 1;
}

void CoopLockRelease(int pid, CoopLockKind kind, int objectId, int subSlot) {
    CoopWorldState *w = CoopWorld();
    for (int i = 0; i < COOP_MAX_LOCKS; i++) {
        CoopInteractLock *lk = &w->locks[i];
        if (lk->kind == (int)kind && lk->objectId == objectId &&
            lk->subSlot == subSlot && lk->holderPid == pid) {
            memset(lk, 0, sizeof(*lk));
            lk->holderPid = -1;
            return;
        }
    }
}

void CoopLockReleaseAllForPlayer(int pid) {
    CoopWorldState *w = CoopWorld();
    for (int i = 0; i < COOP_MAX_LOCKS; i++) {
        if (w->locks[i].kind != COOP_LOCK_NONE && w->locks[i].holderPid == pid) {
            memset(&w->locks[i], 0, sizeof(w->locks[i]));
            w->locks[i].holderPid = -1;
        }
    }
}

void CoopLocksTick(float dt) {
    CoopWorldState *w = CoopWorld();
    if (dt <= 0.0f) return;
    for (int i = 0; i < COOP_MAX_LOCKS; i++) {
        CoopInteractLock *lk = &w->locks[i];
        if (lk->kind == COOP_LOCK_NONE) continue;
        if (lk->holderPid < 0 || lk->holderPid >= COOP_MAX_PLAYERS ||
            !w->players[lk->holderPid].active ||
            w->players[lk->holderPid].life != COOP_LIFE_ALIVE ||
            w->players[lk->holderPid].seat != COOP_SEAT_CONNECTED) {
            memset(lk, 0, sizeof(*lk));
            lk->holderPid = -1;
            continue;
        }
        lk->holdTimer -= dt;
        if (lk->holdTimer <= 0.0f) {
            memset(lk, 0, sizeof(*lk));
            lk->holderPid = -1;
        }
    }
}

/* Section 08.1: Layered drawer upper (subSlot=0) & lower (subSlot=1) are independently
 * indexed and strictly require releasing interact before opening the next slot. */
int CoopTryLayeredDrawer(int pid, int drawerId, int subSlot, int interactHeld) {
    CoopWorldState *w = CoopWorld();
    if (pid < 0 || pid >= COOP_MAX_PLAYERS || !w->players[pid].active) return 0;
    CoopPlayerState *p = &w->players[pid];
    if (!interactHeld) {
        p->interactReleaseGuard = 0;
        return 0;
    }
    if (p->interactReleaseGuard) return 0; /* Must release and press again */
    if (drawerId < 0 || drawerId >= COOP_DRAWER_MAX || (subSlot != 0 && subSlot != 1)) return 0;

    CoopDrawerState *d = &w->drawers[drawerId];
    if (subSlot == 0 && d->upperTaken) return 0;
    if (subSlot == 1 && (!d->upperTaken || d->lowerTaken)) return 0;

    if (!CoopLockAcquire(pid, COOP_LOCK_DRAWER, drawerId, subSlot)) return 0;

    /* Unique idempotent object+subSlot lock prevents duplicate physical drops. */
    int txObj = 1000 + drawerId;
    if (!CoopTxCommit(w->floor, COOP_TX_LOOT_CRATE, txObj, subSlot, w->tickCount, pid, 1)) {
        CoopLockRelease(pid, COOP_LOCK_DRAWER, drawerId, subSlot);
        return 0;
    }

    if (subSlot == 0) d->upperTaken = 1;
    else d->lowerTaken = 1;

    p->interactReleaseGuard = 1;
    p->participatedFloor = 1;
    CoopEconomyAddSharedGold(18 + w->floor * 4);
    CoopLockRelease(pid, COOP_LOCK_DRAWER, drawerId, subSlot);
    return 1;
}

/* Section 08.1: Rail-cart cargo slots require valid rail + dock + loaded cargo conditions;
 * never resolved through generic crate payout paths. */
int CoopTryCartCargoSlot(int pid, int cartSlotId, int *outGoldReward) {
    CoopWorldState *w = CoopWorld();
    if (outGoldReward) *outGoldReward = 0;
    if (pid < 0 || pid >= COOP_MAX_PLAYERS || !w->players[pid].active) return 0;
    if (cartSlotId < 0 || cartSlotId >= COOP_CART_SLOTS) return 0;

    CoopCartSlotState *cs = &w->cartSlots[cartSlotId];
    if (!cs->onRail || !cs->dockedAtStation || !cs->cargoLoaded || cs->cargoClaimed) {
        return 0;
    }
    if (!CoopLockAcquire(pid, COOP_LOCK_CART, cartSlotId, 0)) return 0;

    int txObj = 2000 + cartSlotId;
    int reward = 45 + w->floor * 10;
    if (!CoopTxCommit(w->floor, COOP_TX_LOOT_CRATE, txObj, 0, w->tickCount, pid, reward)) {
        CoopLockRelease(pid, COOP_LOCK_CART, cartSlotId, 0);
        return 0;
    }

    cs->cargoClaimed = 1;
    cs->cargoLoaded = 0;
    w->players[pid].participatedFloor = 1;
    CoopEconomyAddSharedGold(reward);
    if (outGoldReward) *outGoldReward = reward;
    CoopLockRelease(pid, COOP_LOCK_CART, cartSlotId, 0);
    return 1;
}

/* Shared floor circuit relay / breaker mutex progression (section 08.1). */
int CoopTryBreakerRelay(int pid, int relayIndex) {
    CoopWorldState *w = CoopWorld();
    if (pid < 0 || pid >= COOP_MAX_PLAYERS || !w->players[pid].active) return 0;
    if (w->players[pid].life != COOP_LIFE_ALIVE) return 0;

    if (relayIndex < 0) {
        /* Master breaker activation */
        if (w->sharedBreakerOpen) return 0;
        if (w->sharedFusesHeld < w->sharedFusesNeeded) return 0;
        if (!CoopLockAcquire(pid, COOP_LOCK_BREAKER, 0, 0)) return 0;
        w->sharedBreakerOpen = 1;
        breakerOpen = 1;
        w->players[pid].participatedFloor = 1;
        CoopEconomyAddSharedGold(25 + w->floor * 5);
        CoopLockRelease(pid, COOP_LOCK_BREAKER, 0, 0);
        return 1;
    }

    if (relayIndex >= 4 || (w->relayMask & (1u << relayIndex)) || w->sharedFusesHeld>=w->sharedFusesNeeded) return 0;
    if (!CoopLockAcquire(pid, COOP_LOCK_RELAY, relayIndex, 0)) return 0;
    if (w->sharedFusesHeld < w->sharedFusesNeeded) {
        w->relayMask|=1u << relayIndex;
        w->sharedFusesHeld++;
        fusesHeld = w->sharedFusesHeld;
        w->players[pid].participatedFloor = 1;
        CoopEconomyAddSharedGold(12);
    }
    CoopLockRelease(pid, COOP_LOCK_RELAY, relayIndex, 0);
    return 1;
}

/* Section 07: Per-player independent station shop purchase (never pauses global clock). */
int CoopStationShopBuy(int pid, int itemId, int cost) {
    CoopWorldState *w = CoopWorld();
    if (pid < 0 || pid >= COOP_MAX_PLAYERS || !w->players[pid].active) return 0;
    CoopPlayerState *p = &w->players[pid];
    if (p->life != COOP_LIFE_ALIVE || p->region != COOP_REGION_AIRLOCK_EAST) return 0;
    if ((unsigned)itemId>=ITEM_SLOT_COUNT || cost<=0 || p->carryGold<cost) return 0;

    unsigned int opSeq = w->tickCount + 1u;
    if (!CoopTxCommit(w->floor, COOP_TX_SHOP_BUY, itemId, (int)(opSeq & 0xFFFFu), opSeq, pid, cost)) {
        return 0;
    }
    p->carryGold -= cost;
    if (itemId >= 0 && itemId < ITEM_SLOT_COUNT) {
        p->items[itemId]++;
    }
    p->participatedFloor = 1;
    return 1;
}

int CoopStationShopRefresh(int pid, int cost) {
    CoopWorldState *w = CoopWorld();
    if (pid < 0 || pid >= COOP_MAX_PLAYERS || !w->players[pid].active) return 0;
    CoopPlayerState *p = &w->players[pid];
    if (p->life != COOP_LIFE_ALIVE || p->region != COOP_REGION_AIRLOCK_EAST) return 0;
    if (cost<=0 || p->carryGold<cost ||
        !CoopTxCommit(w->floor,COOP_TX_SHOP_BUY,100,(int)w->tickCount,w->tickCount,pid,cost)) return 0;
    w->stockSold[pid]=0; p->carryGold -= cost;
    p->shopStockSeed = (p->shopStockSeed * 1664525u + 1013904223u) ^ w->tickCount ^ (unsigned int)pid;
    return 1;
}
