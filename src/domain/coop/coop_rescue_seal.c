/* CANITY 2.6.0 Connection (C4 Cooperative Closure)
 * Four-role cooperative abilities, downed/drag/revive lifecycle, dead spectator cycling,
 * multi-payer recall pod (120/240/400/600G), door threshold pinch protection,
 * normal 1s seal and emergency 5s seal with duo 30s rescue grace timer. */

#include "coop/coop_closure.h"
#include "coop/coop_session.h"
#include "coop/coop_pressure.h"
#include "coop/coop_balance_lock.h"
#include "coop/coop_sim.h"
#include "common.h"
#include "entity.h"
#include "world_api.h"
#include "vertical258.h"
#include "environment_256.h"
#include "airlock.h"
#include "airlock_p6.h"
#include "sound_event.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY


static float PlayerDist2(const CoopPlayerState *a, const CoopPlayerState *b) {
    if (a->region != b->region) return 1e9f;
    float ax = (a->region == COOP_REGION_MAZE) ? a->posX : a->airX;
    float ay = (a->region == COOP_REGION_MAZE) ? a->posY : a->airY;
    float bx = (b->region == COOP_REGION_MAZE) ? b->posX : b->airX;
    float by = (b->region == COOP_REGION_MAZE) ? b->posY : b->airY;
    float dx = ax - bx, dy = ay - by;
    return dx * dx + dy * dy;
}

static int FieldSight(int region,float x,float y,float tx,float ty){
    if(region==COOP_REGION_MAZE)return HasLOS(x,y,tx,ty);
    if(region!=COOP_REGION_AIRLOCK_EAST)return 0;
    for(int i=0;i<=12;++i)
        if(!CoopCabinLegal(x+(tx-x)*i/12.f,y+(ty-y)*i/12.f))return 0;
    return 1;
}

float CoopBarrierPace(int actor,float x,float y){
    CoopWorldState *w=CoopWorld();
    if(actor<0 || actor>=MON_HUNTER_MAX+COOP_LIGHTBEAST_SLOTS)return 1;
    for(int i=0;i<COOP_MAX_PLAYERS;i++){
        CoopPlayerState *p=&w->players[i];
        if(!p->active||p->abilityActiveT<=0||p->role!=1||w->castRegion[i]!=((actor<MON_HUNTER_MAX && (w->hunterCabinMask&(1u<<actor)))?COOP_REGION_AIRLOCK_EAST:COOP_REGION_MAZE) ||
           (w->barrierHitMask[i] & (1u<<actor)))continue;
        float dx=x-w->castX[i],dy=y-w->castY[i];
        if(fabsf(dx*w->castDX[i]+dy*w->castDY[i])<=.5f &&
           fabsf(dx*w->castDY[i]-dy*w->castDX[i])<=1.25f && FieldSight(w->castRegion[i],w->castX[i],w->castY[i],x,y)){
            w->baseBarrierSlow[actor]=2; w->barrierHitMask[i]|=1u<<actor;
        }
    }
    return w->baseBarrierSlow[actor]>0?.6f:1.f;
}

static int RescueReachable(const CoopPlayerState *a,const CoopPlayerState *b){
    if(a->region!=b->region)return 0;
    if(a->region!=COOP_REGION_MAZE)return 1;
    return VerticalContact(a->posX,a->posY,b->posX,b->posY) &&
           HasLOS(a->posX,a->posY,b->posX,b->posY) &&
           !Env256MovementSegmentBlocked(a->posX,a->posY,b->posX,b->posY);
}
static float BleedoutForDownCount(int downCount) {
    if (downCount <= 1) return 45.0f;
    if (downCount == 2) return 30.0f;
    return 15.0f;
}

/* ==================== 1. Four-Role Cooperative Active Abilities (Section 07) ==================== */
int CoopTryRoleAbility(int pid, int altCoopBranch) {
    CoopWorldState *w = CoopWorld();
    if (pid < 0 || pid >= COOP_MAX_PLAYERS || !w->players[pid].active) return 0;
    CoopPlayerState *p = &w->players[pid];
    if (p->life != COOP_LIFE_ALIVE || p->abilityCd > 0.0f) return 0;

    int sameRoleCount = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (w->players[i].active && (w->players[i].role & 3) == (p->role & 3)) sameRoleCount++;
    }
    CoopDuplicateRoleCaps caps = CoopGetDuplicateRoleCaps(sameRoleCount);

    if(p->seat!=COOP_SEAT_CONNECTED)return 0;
    switch (p->role & 3) {
    case 0: {
        /* 00 Unnamed Survivor — Survival Instinct: 5s/42s, 4 sanity.
         * Coop: Allies within 8 tiles get 4s of -15% sprint stamina drain (non-stacking duration). */
        int activeAuras=0;
        for(int j=0;j<COOP_MAX_PLAYERS;j++)if(w->players[j].active && w->players[j].role==0 && w->players[j].abilityActiveT>0)activeAuras++;
        if (p->sanity <= 4.0f || activeAuras>=caps.maxConcurrentSpeedAuras) return 0;
        p->sanity -= 4.0f;
        p->abilityActiveT = 5.0f;
        p->abilityCd = 42.0f * caps.duplicateAbilityCdMul;
        p->abilityBuffSprintDrainT = fmaxf(p->abilityBuffSprintDrainT, 4.0f);

        for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
            CoopPlayerState *ally = &w->players[i];
            if (i == pid || !ally->active || ally->life != COOP_LIFE_ALIVE) continue;
            if(ally->seat!=COOP_SEAT_CONNECTED)continue;
            if (PlayerDist2(p, ally) <= 8.0f * 8.0f) {
                /* Same buff takes max value; duration does NOT accumulate. */
                if (ally->abilityBuffSprintDrainT < 4.0f) ally->abilityBuffSprintDrainT = 4.0f;

            }
        }
        p->participatedFloor = 1;
        return 1;
    }
    case 1: {
        /* 01 Cheng Mo (Mason) — Overload Barrier: 5s/38s, 15 battery.
         * Coop alt: Power transfer (-30 own battery -> +25 ally battery, shared 38s CD,
         * capped per minute across duplicate Cheng Mos to prevent infinite battery loop). */
        if (altCoopBranch) {
            if (p->battery < 30.0f || !CoopBalanceCanTransferPower(w->simTime)) return 0;
            int bestAlly = -1;
            float bestD2 = 6.0f * 6.0f;
            for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
                CoopPlayerState *ally = &w->players[i];
                if (i == pid || !ally->active || ally->life != COOP_LIFE_ALIVE) continue;
                float missing = ally->batteryMax - ally->battery;
                if (missing < 25.0f) continue;
                float d2 = PlayerDist2(p, ally);
                if (d2 <= bestD2) { bestD2 = d2; bestAlly = i; }
            }
            if (bestAlly < 0) return 0;
            p->battery -= 30.0f;
            w->players[bestAlly].battery = fminf(w->players[bestAlly].batteryMax,
                                                 w->players[bestAlly].battery + 25.0f);
            p->abilityCd = 38.0f * caps.duplicateAbilityCdMul;
            CoopBalanceRecordPowerTransfer(w->simTime);
            p->participatedFloor = 1;
            return 1;
        }
        if (p->battery < 15.0f) return 0;
        float x=p->region==COOP_REGION_MAZE?p->posX:p->airX;
        float y=p->region==COOP_REGION_MAZE?p->posY:p->airY;
        float reach=1.25f;
        while(reach>=.5f && !FieldSight(p->region,x,y,x+p->dirX*reach,y+p->dirY*reach))reach-=.125f;
        if(reach<.5f)return 0;
        w->castX[pid]=x+p->dirX*reach; w->castY[pid]=y+p->dirY*reach;
        w->castDX[pid]=p->dirX;w->castDY[pid]=p->dirY;w->castRegion[pid]=p->region;w->barrierHitMask[pid]=0;
        p->battery -= 15.0f;
        p->abilityActiveT = 5.0f;
        p->abilityCd = 38.0f * caps.duplicateAbilityCdMul;
        p->participatedFloor = 1;
        return 1;
    }
    case 2: {
        /* 02 Lin Cen (Lumen) — Memory Echo: 7s/42s, 5 sanity.
         * Coop: Echoes consenting ally footsteps & marks confirmed threats for 3s (shared cap 2). */
        if (p->sanity <= 5.0f || w->activeLumenDecoys >= caps.maxActiveMemoryDecoys) return 0;
        p->sanity -= 5.0f;
        p->abilityActiveT = 7.0f;
        p->abilityCd = 42.0f * caps.duplicateAbilityCdMul;
        w->activeLumenDecoys++;
        float sx = (p->region == COOP_REGION_MAZE) ? p->posX : p->airX;
        float sy = (p->region == COOP_REGION_MAZE) ? p->posY : p->airY;
        CoopSimEmitSound(pid, p->region, sx + p->dirX * 1.2f, sy + p->dirY * 1.2f,
                         66.0f, 16.0f, 7.0f, SK_VOICE);
        unsigned bestSeq=0; CoopSoundSample remembered={0};
        for(int i=0;i<w->soundCount;i++){
            const CoopSoundSample *s=&w->sounds[i];
            int owner=s->sourcePlayerId;
            if(s->kind!=SK_WALK || owner<0 || owner>=COOP_MAX_PLAYERS || owner==pid ||
               !(w->echoConsentMask & (1u<<owner)) || s->region!=p->region || s->seq<=bestSeq)continue;
            if(Dist2(sx,sy,s->x,s->y)>64.f)continue;
            bestSeq=s->seq;remembered=*s;
        }
        if(bestSeq)CoopSimEmitSound(pid,remembered.region,remembered.x,remembered.y,
                                   remembered.strength,remembered.maxRadius,2,SK_LURE);
        if(p->region==COOP_REGION_MAZE)for(int i=0;i<MON_HUNTER_MAX;i++)if(monHunters[i].active && !(w->hunterCabinMask & (1u<<i)) &&
           Dist2(sx,sy,monHunters[i].x,monHunters[i].y)<=64 &&
           HasLOS(sx,sy,monHunters[i].x,monHunters[i].y))w->threatMarkedT[i]=3;
        p->participatedFloor = 1;
        return 1;
    }
    case 3: {
        /* 03 Shen Yan (Ward) — Tactical Guard: 4s/35s, 12 stamina.
         * Coop: Protects 1 ally within 2 tiles behind Ward against 1 lethal hit (shared cap 2). */
        if (p->stamina < 12.0f || w->activeWardShields >= caps.maxActiveAllyShields) return 0;
        p->stamina -= 12.0f;
        p->abilityActiveT = 4.0f;
        p->abilityCd = 35.0f * caps.duplicateAbilityCdMul;
        w->activeWardShields++;
        int protectedAlly = -1;
        float bestD2 = 2.0f * 2.0f;
        for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
            CoopPlayerState *ally = &w->players[i];
            if (i == pid || !ally->active || ally->life != COOP_LIFE_ALIVE) continue;
            float d2 = PlayerDist2(p, ally);
            float dx=p->region==COOP_REGION_MAZE?ally->posX-p->posX:ally->airX-p->airX;
            float dy=p->region==COOP_REGION_MAZE?ally->posY-p->posY:ally->airY-p->airY;
            int who=w->wardOwner[i];
            if(ally->wardShieldProtected && (who<0 || who>=COOP_MAX_PLAYERS || !w->players[who].active || w->players[who].abilityActiveT<=0))
                ally->wardShieldProtected=0;
            if (d2 <= bestD2 && dx*p->dirX+dy*p->dirY<0 && ally->seat==COOP_SEAT_CONNECTED && !ally->wardShieldProtected) { bestD2 = d2; protectedAlly = i; }
        }
        if (protectedAlly >= 0) { w->players[protectedAlly].wardShieldProtected = 1; CoopWorld()->wardOwner[protectedAlly]=pid; }
        p->participatedFloor = 1;
        return 1;
    }
    default:
        return 0;
    }
}

/* ==================== 2. Damage, Downed, Drag, Revive & Spectate ==================== */
static void ClearPlayerRescueLinks(int pid) {
    CoopWorldState *w = CoopWorld();
    CoopPlayerState *p = &w->players[pid];
    if (p->dragTargetId >= 0 && p->dragTargetId < COOP_MAX_PLAYERS) {
        w->players[p->dragTargetId].draggedByPid = -1;
    }
    p->dragTargetId = -1;
    if (p->draggedByPid >= 0 && p->draggedByPid < COOP_MAX_PLAYERS) {
        w->players[p->draggedByPid].dragTargetId = -1;
    }
    p->draggedByPid = -1;
    if (p->revivingTargetPid >= 0 && p->revivingTargetPid < COOP_MAX_PLAYERS) {
        w->players[p->revivingTargetPid].revivedByPid = -1;
        w->players[p->revivingTargetPid].reviveProgress = 0.0f;
    }
    p->revivingTargetPid = -1;
    if (p->revivedByPid >= 0 && p->revivedByPid < COOP_MAX_PLAYERS) {
        w->players[p->revivedByPid].revivingTargetPid = -1;
    }
    p->revivedByPid = -1;
    p->reviveProgress = 0.0f;
}

/* Authoritative, independent continuous holds. Two people holding for 0.5s
 * must never count as one person having held for 1s. */

void CoopResetDoorHolds(void) {
    for(int i=0;i<COOP_MAX_PLAYERS;i++){CoopWorld()->wardOwner[i]=-1;CoopWorld()->players[i].wardShieldProtected=0;}
    memset(CoopWorld()->sealHeld, 0, sizeof(CoopWorld()->sealHeld));
    memset(CoopWorld()->emergencyHeld, 0, sizeof(CoopWorld()->emergencyHeld));
}
void CoopReleaseSeatActions(int pid) {
    if (pid < 0 || pid >= COOP_MAX_PLAYERS) return;
    CoopWorld()->sealHeld[pid] = CoopWorld()->emergencyHeld[pid] = 0;
    CoopWorldState *w = CoopWorld();
    memset(&w->wrench[pid],0,sizeof w->wrench[pid]);
    if (w->players[pid].dragTargetId >= 0 || w->players[pid].revivingTargetPid >= 0 || w->players[pid].life==COOP_LIFE_DEAD)
        ClearPlayerRescueLinks(pid);
    w->emergency.confirmMask &= ~(1u << pid);
}
static float LongestHold(const float *holds) {
    float longest = 0;
    for (int i=0;i<COOP_MAX_PLAYERS;i++) longest = fmaxf(longest, holds[i]);
    return longest;
}

void CoopApplyPlayerDamage(int pid, float sanityDamage, int canDown) {
    CoopWorldState *w = CoopWorld();
    if (pid < 0 || pid >= COOP_MAX_PLAYERS || sanityDamage <= 0.0f) return;
    CoopPlayerState *p = &w->players[pid];
    if (!p->active || p->life == COOP_LIFE_DEAD) return;
    if (p->seat == COOP_SEAT_EXTRACTED || p->seat == COOP_SEAT_MIA) return;
    if (p->reviveProtectT > 0.0f) return; /* 3s post-revive protection */

    /* Ward cooperative ally guard absorbs one hit completely. */
    if (p->wardShieldProtected && (CoopWorld()->wardOwner[pid]<0 || w->players[CoopWorld()->wardOwner[pid]].abilityActiveT<=0 ||
        w->players[CoopWorld()->wardOwner[pid]].life!=COOP_LIFE_ALIVE)) p->wardShieldProtected=0;
    if (p->wardShieldProtected) {
        p->wardShieldProtected = 0;
        if (w->activeWardShields > 0) w->activeWardShields--;
        return;
    }
    /* Ward's own active Tactical Guard reduces damage & stays upright. */
    if (p->role == 3 && p->abilityActiveT > 0.0f) {
        sanityDamage *= 0.25f;
    }

    /* Taking a hit interrupts ongoing revive immediately (section 07). */
    if (p->revivingTargetPid >= 0 && p->revivingTargetPid < COOP_MAX_PLAYERS) {
        w->players[p->revivingTargetPid].revivedByPid = -1;
        w->players[p->revivingTargetPid].reviveProgress = 0.0f;
        p->revivingTargetPid = -1;
    }

    if (p->life == COOP_LIFE_DOWNED) {
        p->bleedoutTimer = fmaxf(0.0f, p->bleedoutTimer - sanityDamage * 0.25f);
        if (p->bleedoutTimer <= 0.0f) {
            p->hiddenIn=p->cabinBoothSlot=-1;
            p->life = COOP_LIFE_DEAD;
            p->flashlightOn = 0;
            ClearPlayerRescueLinks(pid);
            CoopLockReleaseAllForPlayer(pid);
        }
        return;
    }

    p->sanity -= sanityDamage;
    if (p->sanity <= 0.0f) {
        p->sanity = 0.0f;
        if (canDown) {
            p->life = COOP_LIFE_DOWNED;
            p->downCount++;
            p->bleedoutTimer = BleedoutForDownCount(p->downCount);
            p->sprinting = 0;
            p->hiddenIn = -1;
            p->cabinBoothSlot = -1;
            ClearPlayerRescueLinks(pid);
            CoopLockReleaseAllForPlayer(pid);
        } else {
            p->hiddenIn=p->cabinBoothSlot=-1;
            p->life = COOP_LIFE_DEAD;
            p->flashlightOn = 0;
            ClearPlayerRescueLinks(pid);
            CoopLockReleaseAllForPlayer(pid);
        }
    }
}

void CoopTickRescueAndDrag(int pid, const CoopInputFrame *in, float dt) {
    CoopWorldState *w = CoopWorld();
    if (pid < 0 || pid >= COOP_MAX_PLAYERS || !in) return;
    CoopPlayerState *p = &w->players[pid];
    if (!p->active || p->life != COOP_LIFE_ALIVE) return;

    unsigned int btns = in->buttons;
    unsigned int rising = btns & ~p->prevButtons;

    /* Explicit opt-in only: replay recent game footsteps, never microphone audio. */
    if(rising & COOP_BTN_ECHO_OPT_IN)
        w->echoConsentMask^=(1u << pid);

    /* The default ability binding is G. During an active alarm, its agreement
     * edge belongs to the door, not a second resource-spending ability. */
    if ((rising & COOP_BTN_ABILITY) && !(btns & COOP_BTN_ECHO_OPT_IN) &&
        !(w->emergency.alarmActive && (btns & COOP_BTN_EMERG_AGREE))) {
        CoopTryRoleAbility(pid, (btns & COOP_BTN_ALT_ABILITY) ? 1 : 0);
    }

    /* A contextual rescue V must not also spend a swing or cancel protection. */

    /* ---- Drag downed teammate (65% speed, follows across west door cleanly) ---- */
    if ((rising & COOP_BTN_DRAG) && p->hiddenIn<0 && p->cabinBoothSlot<0 && !p->menuOpen) {
        if (p->dragTargetId >= 0) {
            w->players[p->dragTargetId].draggedByPid = -1;
            p->dragTargetId = -1;
        } else {
            int best = -1;
            float bestD2 = 1.85f * 1.85f;
            for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
                CoopPlayerState *t = &w->players[i];
                if (i == pid || !t->active || t->life != COOP_LIFE_DOWNED) continue;
                if (t->draggedByPid >= 0 || t->revivedByPid >= 0) continue;
                float d2 = PlayerDist2(p, t);
                if (d2 <= bestD2 && RescueReachable(p,t)) { bestD2 = d2; best = i; }
            }
            if (best >= 0) {
                p->dragTargetId = best;
                w->players[best].draggedByPid = pid;
                p->participatedFloor = 1;
            }
        }
    }
    if (p->dragTargetId >= 0) {
        CoopPlayerState *t = &w->players[p->dragTargetId];
        if (!t->active || t->life != COOP_LIFE_DOWNED || t->draggedByPid != pid) {
            p->dragTargetId = -1;
        } else {
            /* Pull downed teammate gently behind dragger, sharing region transitions. */
            t->region = p->region;
            if (p->region == COOP_REGION_MAZE) {
                float tx = p->posX - p->dirX * 0.55f;
                float ty = p->posY - p->dirY * 0.55f;
                if (!Blocked(tx, ty)) { t->posX = tx; t->posY = ty; }
                else { t->posX = p->posX; t->posY = p->posY; }
            } else {
                float ax = p->airX - p->dirX * 0.45f;
                float ay = p->airY - p->dirY * 0.45f;
                if (ax < 1.25f) ax = 1.25f;
                if (ax > 5.70f) ax = 5.70f;
                if (ay < 1.35f) ay = 1.35f;
                if (ay > 3.30f) ay = 3.30f;
                t->airX = ax; t->airY = ay;
            }
        }
    }

    /* ---- Hold Revive (5.0s normal, 3.75s Ward; strictly single rescuer, no stacking) ---- */
    int holdRevive = (btns & COOP_BTN_REVIVE) != 0u && p->seat==COOP_SEAT_CONNECTED && p->hiddenIn<0 && p->cabinBoothSlot<0 && !p->menuOpen;
    if (!holdRevive) {
        if (p->revivingTargetPid >= 0) {
            w->players[p->revivingTargetPid].revivedByPid = -1;
            w->players[p->revivingTargetPid].reviveProgress = 0.0f;
            p->revivingTargetPid = -1;
        }
        return;
    }

    int target = p->revivingTargetPid;
    if (target < 0) {
        float bestD2 = 1.9f * 1.9f;
        for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
            CoopPlayerState *t = &w->players[i];
            if (i == pid || !t->active || t->life != COOP_LIFE_DOWNED) continue;
            if (t->revivedByPid >= 0 && t->revivedByPid != pid) continue; /* No multi-revive stacking */
            float d2 = PlayerDist2(p, t);
            if (d2 <= bestD2 && RescueReachable(p,t)) { bestD2 = d2; target = i; }
        }
        if (target >= 0) {
            p->revivingTargetPid = target;
            w->players[target].revivedByPid = pid;
        }
    }
    if (target >= 0) {
        CoopPlayerState *t = &w->players[target];
        if (!t->active || t->life != COOP_LIFE_DOWNED ||
            t->revivedByPid != pid || PlayerDist2(p, t) > 2.25f * 2.25f || !RescueReachable(p,t)) {
            if (t->revivedByPid == pid) { t->revivedByPid = -1; t->reviveProgress = 0.0f; }
            p->revivingTargetPid = -1;
            return;
        }
        float reqTime = (p->role == 3) ? COOP_REVIVE_WARD_S : COOP_REVIVE_BASE_S;
        t->reviveProgress += dt / reqTime;
        p->participatedFloor = 1;
        if (t->reviveProgress >= 1.0f) {
            t->life = COOP_LIFE_ALIVE;
            t->sanity = 35.0f;
            t->reviveProtectT = COOP_REVIVE_PROTECT_S;
            t->reviveProgress = 0.0f;
            t->revivedByPid = -1;
            t->draggedByPid = -1;
            p->revivingTargetPid = -1;
            if (p->dragTargetId == target) p->dragTargetId = -1;
        }
    }
}

void CoopCycleSpectateTarget(int pid) {
    CoopWorldState *w = CoopWorld();
    if (pid != w->localView.localPlayerId) return;
    int start = w->localView.spectatePlayerId;
    if (start < 0 || start >= COOP_MAX_PLAYERS) start = pid;
    for (int step = 1; step <= COOP_MAX_PLAYERS; step++) {
        int cand = (start + step) % COOP_MAX_PLAYERS;
        const CoopPlayerState *p = &w->players[cand];
        if (p->active && p->life != COOP_LIFE_DEAD &&
            p->seat != COOP_SEAT_EXTRACTED && p->seat != COOP_SEAT_MIA) {
            w->localView.spectatePlayerId = cand;
            return;
        }
    }
}

int CoopSquadHasNoRescuePath(void) {
    const CoopWorldState *w = CoopWorld();
    int anyActive = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        const CoopPlayerState *p = &w->players[i];
        if (!p->active || p->seat == COOP_SEAT_EXTRACTED) continue;
        anyActive = 1;
        if (p->seat == COOP_SEAT_MIA) continue;
        /* Anyone still standing & connected has a legal rescue/play path. */
        if (p->life == COOP_LIFE_ALIVE && (p->seat == COOP_SEAT_CONNECTED ||
            (p->seat == COOP_SEAT_DISCONNECTED && p->disconnectTimer > 0.0f))) return 0;
    }
    return anyActive ? 1 : 0;
}

/* ==================== 3. Recall Pod Co-Pay Protocol (Section 07 & 08) ==================== */
void CoopRecallCancelAndRefund(void) {
    CoopWorldState *w = CoopWorld();
    if (!w->recall.active) return;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (w->recall.frozen[i] > 0 && w->players[i].active) {
            w->players[i].carryGold += w->recall.frozen[i];
        }
    }
    memset(&w->recall, 0, sizeof(w->recall));
    w->recall.targetPid = -1;
    w->recall.initiatorPid = -1;
}

static int RecallFundedTotal(const CoopRecallProposal *rc) {
    int sum = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) sum += rc->pledge[i];
    return sum;
}

int CoopRecallStartOrContribute(int pid, int targetPid, int pledgeGold) {
    CoopWorldState *w = CoopWorld();
    if (pid < 0 || pid >= COOP_MAX_PLAYERS || !w->players[pid].active) return 0;
    CoopPlayerState *payer = &w->players[pid];
    if (payer->life != COOP_LIFE_ALIVE || payer->region != COOP_REGION_AIRLOCK_EAST) return 0;

    if (payer->seat!=COOP_SEAT_CONNECTED) return 0;
    if (!w->recall.active) {
        if(payer->carryGold<=0)return 0;
        /* Find first dead or MIA teammate if targetPid < 0 */
        if (targetPid < 0 || targetPid >= COOP_MAX_PLAYERS) {
            targetPid = -1;
            for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
                if (w->players[i].active &&
                    (w->players[i].life == COOP_LIFE_DEAD && w->players[i].seat == COOP_SEAT_CONNECTED)) {
                    targetPid = i; break;
                }
            }
        }
        if (targetPid < 0 || targetPid == pid) return 0;
        const CoopPlayerState *t = &w->players[targetPid];
        if (!t->active || (t->life != COOP_LIFE_DEAD || t->seat != COOP_SEAT_CONNECTED)) return 0;

        memset(&w->recall, 0, sizeof(w->recall));
        w->recall.active = 1;
        w->recall.targetPid = targetPid;
        w->recall.initiatorPid = pid;
        w->recall.totalCost = CoopRecallCostForCount(t->recallCount);
        w->recall.timer = COOP_RECALL_TIMEOUT_S;
    }

    int remain = w->recall.totalCost - RecallFundedTotal(&w->recall);
    if (remain <= 0) return CoopRecallConfirm(pid);

    int offer = (pledgeGold > 0) ? pledgeGold : remain;
    if (offer > remain) offer = remain;
    if (offer > payer->carryGold) offer = payer->carryGold;
    if (offer <= 0) return 0;

    /* Freeze contributor's gold; refunded in full if canceled/timed out. */
    payer->carryGold -= offer;
    w->recall.pledge[pid] += offer;
    w->recall.frozen[pid] += offer;
    w->recall.confirmMask = 0; /* pledge and later personal confirmation are distinct presses */
    payer->participatedFloor = 1;

    return 1;
}

int CoopRecallConfirm(int pid) {
    CoopWorldState *w = CoopWorld();
    if (!w->recall.active || pid < 0 || pid >= COOP_MAX_PLAYERS) return 0;
    const CoopPlayerState *payer=&w->players[pid];
    if (w->recall.pledge[pid]<=0 || payer->seat!=COOP_SEAT_CONNECTED || payer->life!=COOP_LIFE_ALIVE || payer->region!=COOP_REGION_AIRLOCK_EAST)return 0;
    w->recall.confirmMask |= (1u << pid);

    /* Require full funding AND explicit confirmation from every contributor. */
    if (RecallFundedTotal(&w->recall) < w->recall.totalCost) return 1;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (w->recall.pledge[i] > 0 && !(w->recall.confirmMask & (1u << i))) return 1;
    }

    int tid = w->recall.targetPid;
    if (tid<0||tid>=COOP_MAX_PLAYERS) { CoopRecallCancelAndRefund(); return 0; }
    CoopPlayerState *t = &w->players[tid];
    /* Commit all payer rows or none; release every hold if this proposal cannot settle. */
    if(!t->active || (t->life!=COOP_LIFE_DEAD || t->seat!=COOP_SEAT_CONNECTED)){
        CoopRecallCancelAndRefund(); return 0;
    }
    int txBefore=w->txCount;
    for (int i=0;i<COOP_MAX_PLAYERS;i++) if(w->recall.frozen[i]>0 &&
        !CoopTxCommit(w->floor,COOP_TX_RECALL_PAY,tid,t->recallCount,w->tickCount,i,w->recall.frozen[i])){
        w->txCount=txBefore; CoopRecallCancelAndRefund(); return 0;
    }

    /* Flush a same-tick death before recall can make the body live again. */
    CoopDropDeadPlayersItems();
    /* Revive inside station cabin; release held pendingFloorGold; do NOT duplicate dropped items. */
    t->recallCount++;
    t->life = COOP_LIFE_ALIVE;
    t->hiddenIn=t->cabinBoothSlot=-1;
    t->region = COOP_REGION_AIRLOCK_EAST;
    t->airX = 3.2f;
    t->airY = 2.4f;
    t->sanity = 60.0f;
    t->battery = fmaxf(t->battery, 40.0f);
    t->stamina = t->staminaMax;
    t->downCount = 0;
    t->bleedoutTimer = 0.0f;
    t->reviveProtectT = COOP_REVIVE_PROTECT_S;
    if (t->pendingFloorGold > 0) {
        t->carryGold += t->pendingFloorGold;
        t->pendingFloorGold = 0;
    }

    memset(&w->recall, 0, sizeof(w->recall));
    w->recall.targetPid = -1;
    w->recall.initiatorPid = -1;
    return 1;
}

void CoopRecallTick(float dt) {
    CoopWorldState *w = CoopWorld();
    if (!w->recall.active) return;
    for(int i=0;i<COOP_MAX_PLAYERS;i++) if(w->recall.frozen[i]>0 &&
         (w->players[i].life!=COOP_LIFE_ALIVE || w->players[i].seat!=COOP_SEAT_CONNECTED ||
          w->players[i].region!=COOP_REGION_AIRLOCK_EAST)){CoopRecallCancelAndRefund(); return;}
    int target=w->recall.targetPid;
    if((unsigned)target>=COOP_MAX_PLAYERS || w->players[target].seat!=COOP_SEAT_CONNECTED ||
       w->players[target].life!=COOP_LIFE_DEAD){CoopRecallCancelAndRefund();return;}
    w->recall.timer -= dt;
    /* Cancel & refund if timer expires or target disconnected permanently. */
    if (w->recall.timer <= 0.0f || w->recall.targetPid < 0 ||
        !w->players[w->recall.targetPid].active) {
        CoopRecallCancelAndRefund();
    }
}

/* ==================== 4. Door Threshold Safety + Normal/Emergency Seal (Section 07) ==================== */
int CoopDoorThresholdClear(void) {
    const CoopWorldState *w = CoopWorld();
    AirDoor d0;
    if (!AirGetDoor(0, &d0)) return 1;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        const CoopPlayerState *p = &w->players[i];
        if (!p->active || p->life == COOP_LIFE_DEAD) continue;
        if (p->region == COOP_REGION_MAZE) {
            if (fabsf(p->posX - d0.x) < 0.40f && fabsf(p->posY - d0.y) < 0.40f) return 0;
        } else if (p->region == COOP_REGION_AIRLOCK_EAST) {
            if (p->airX < 1.24f && fabsf(p->airY - 2.5f) < 0.35f) return 0;
        }
    }
    for (int i = 0; i < MON_HUNTER_MAX; i++) {
        if (!monHunters[i].active) continue;
        if(w->hunterCabinMask & (1u<<i)){if(monHunters[i].x<1.36f && fabsf(monHunters[i].y-2.5f)<.35f)return 0; continue;}
        if (fabsf(monHunters[i].x - d0.x) < 0.45f && fabsf(monHunters[i].y - d0.y) < 0.45f) return 0;
    }
    return 1;
}

/* Gently nudges actors off the west-door seam so closing never crushes or teleports. */
static void EaseAwayFromDoor(const AirDoor *door,float *x,float *y,float clearance){
    float normal=(*x-door->x)*door->nx+(*y-door->y)*door->ny;
    float travel=normal+clearance;
    if(travel<=0 || travel>clearance+.04f)return;
    for(int i=1;i<=6;i++){
        float d=travel*i/6;
        if(Blocked(*x-door->nx*d,*y-door->ny*d))return;
    }
    *x-=door->nx*travel;
    *y-=door->ny*travel;
}
void CoopDoorClearThresholdGently(void) {
    CoopWorldState *w = CoopWorld();
    AirDoor d0;
    if (!AirGetDoor(0, &d0)) return;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        CoopPlayerState *p = &w->players[i];
        if (!p->active || p->life == COOP_LIFE_DEAD) continue;
        if (p->region == COOP_REGION_AIRLOCK_EAST && p->airX < 1.30f && fabsf(p->airY-2.5f)<.35f && CoopCabinLegal(1.34f,p->airY)) {
            p->airX = 1.34f;
        } else if (p->region == COOP_REGION_MAZE &&
                   fabsf(p->posX - d0.x) < 0.42f && fabsf(p->posY - d0.y) < 0.42f) {
            EaseAwayFromDoor(&d0,&p->posX,&p->posY,.43f);
        }
    }
    for (int i = 0; i < MON_HUNTER_MAX; i++) {
        if (!monHunters[i].active) continue;
        if(w->hunterCabinMask & (1u<<i)){
            if(monHunters[i].x<1.36f && fabsf(monHunters[i].y-2.5f)<.35f &&
               CoopCabinLegal(1.40f,monHunters[i].y))monHunters[i].x=1.40f;
            continue;
        }
        if (fabsf(monHunters[i].x - d0.x) < 0.48f && fabsf(monHunters[i].y - d0.y) < 0.48f) {
            EaseAwayFromDoor(&d0,&monHunters[i].x,&monHunters[i].y,.49f);
        }
    }
}

static int CountBitsU32(unsigned int m) {
    int c = 0;
    while (m) { c += (int)(m & 1u); m >>= 1; }
    return c;
}

static int SquadActiveChaseExists(void) {
    const CoopWorldState *w = CoopWorld();
    for (int i = 0; i < MON_HUNTER_MAX; i++) {
        if (monHunters[i].active && w->hunters[i].chasing) return 1;
    }
    return w->aiDirector.activeChasers > 0;
}

static void CommitSeal(CoopWorldState *w, int emergency) {
    if(w->doorSealed || w->floorPhase!=COOP_TRANS_EXPLORE ||
       !CoopObjectivesReady() || w->hunterCabinMask || !CoopDoorThresholdClear())return;
    if(emergency){
        for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
            CoopPlayerState *q = &w->players[i];
            if (!q->active || q->seat == COOP_SEAT_EXTRACTED) continue;
            if (q->region != COOP_REGION_AIRLOCK_EAST && q->life != COOP_LIFE_DEAD) {
                /* Stranding kills the body without changing transport ownership. */
                q->hiddenIn=q->cabinBoothSlot=-1;
                q->life = COOP_LIFE_DEAD;
                ClearPlayerRescueLinks(i);
            }
        }
    }
    w->doorSealed=1;
    w->doorOpen=w->doorTempLockT=w->doorSealHoldT=w->doorEmergencyHoldT=0;
    memset(&w->emergency,0,sizeof w->emergency);
    memset(w->sealHeld,0,sizeof w->sealHeld);
    memset(w->emergencyHeld,0,sizeof w->emergencyHeld);
    CoopEconomyGrantFloorClear(w->floor,80+(w->floor-1)*15,w->tickCount);
    CoopEnterSealedStaging();
}

void CoopTickStationDoorClosure(int pid, const CoopInputFrame *in, float dt) {
    CoopWorldState *w = CoopWorld();
    if (pid < 0 || pid >= COOP_MAX_PLAYERS || !in) return;
    CoopPlayerState *p = &w->players[pid];
    if (!p->active || p->life != COOP_LIFE_ALIVE || p->seat != COOP_SEAT_CONNECTED ||
        p->region != COOP_REGION_AIRLOCK_EAST || !(in->buttons & COOP_BTN_SEAL_LONG)) {
        CoopWorld()->sealHeld[pid] = CoopWorld()->emergencyHeld[pid] = 0;
        w->doorSealHoldT = LongestHold(CoopWorld()->sealHeld);
        w->doorEmergencyHoldT = LongestHold(CoopWorld()->emergencyHeld);
    }
    if (!p->active || p->life != COOP_LIFE_ALIVE || p->seat != COOP_SEAT_CONNECTED) return;
    if(p->hiddenIn>=0 || p->cabinBoothSlot>=0 || p->menuOpen){
        w->sealHeld[pid]=w->emergencyHeld[pid]=0;
        return;
    }
    unsigned int btns = in->buttons;
    unsigned int rising = btns & ~p->prevButtons;

    /* Outside teammate in duo can explicitly grant emergency seal consent. */
    if (p->region == COOP_REGION_MAZE && w->emergency.alarmActive && (rising & COOP_BTN_EMERG_AGREE)) {
        w->emergency.outsideConsent |= 1<<pid;
    }

    if (p->region != COOP_REGION_AIRLOCK_EAST || w->doorSealed) return;

    if(((rising & COOP_BTN_SEAL_SHORT) || (btns & COOP_BTN_SEAL_LONG)) &&
       !CoopDoorThresholdClear())CoopDoorClearThresholdGently();

    /* Short press 8s temporary lock (no heal, no settlement, clears seam gently). */
    if ((rising & COOP_BTN_SEAL_SHORT) && w->doorTempLockT <= 0.0f && CoopDoorThresholdClear()) {
        w->doorTempLockT = COOP_DOOR_SHORT_LOCK_S;
        w->doorOpen = 0.0f;
        p->participatedFloor = 1;
    }

    /* Count cabin vs outside active teammates (including downed inside cabin). */
    int outsideActionableOnline = 0;
    int outsideTotal = 0;
    int cabinActionable = 0, timedOut=0;
    unsigned int cabinMask=0, outsideMask=0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        const CoopPlayerState *q = &w->players[i];
        if (!q->active || q->seat == COOP_SEAT_EXTRACTED) continue;
        if(q->seat==COOP_SEAT_MIA && q->region!=COOP_REGION_AIRLOCK_EAST && (w->floorEligibleMask & (1<<i))){timedOut=1;outsideTotal++;continue;}
        if (q->life == COOP_LIFE_DEAD) continue;
        if (q->region == COOP_REGION_AIRLOCK_EAST) {
            if (q->life == COOP_LIFE_ALIVE && q->seat == COOP_SEAT_CONNECTED) {cabinActionable++;cabinMask|=1u<<i;}
        } else {
            outsideTotal++;
            if (q->life == COOP_LIFE_ALIVE && q->seat == COOP_SEAT_CONNECTED) {outsideActionableOnline++;outsideMask|=1u<<i;}
        }
    }

    unsigned signature=cabinMask|(outsideMask<<4)|((unsigned)outsideTotal<<8);
    if(w->emergency.alarmActive && (unsigned)w->emergency.participants != signature){
        memset(&w->emergency,0,sizeof w->emergency);
        memset(w->emergencyHeld,0,sizeof w->emergencyHeld);
        w->doorEmergencyHoldT=0;
    }
    if(w->floorPhase!=COOP_TRANS_EXPLORE || !CoopObjectivesReady()){
        w->sealHeld[pid]=w->emergencyHeld[pid]=0;
        w->doorEmergencyHoldT=w->doorSealHoldT=0;
        w->emergency.confirmMask=0;
        return;
    }
    if(w->hunterCabinMask) {w->sealHeld[pid]=w->emergencyHeld[pid]=0; return;}
    /* ---- Normal 1.0s full-team seal ---- */
    if (outsideTotal == 0 && (btns & COOP_BTN_SEAL_LONG)) {
        if (!CoopDoorThresholdClear()) { CoopWorld()->sealHeld[pid] = 0; w->doorSealHoldT = 0; return; }
        CoopWorld()->emergencyHeld[pid] = 0;
        CoopWorld()->sealHeld[pid] += dt;
        w->doorSealHoldT = LongestHold(CoopWorld()->sealHeld);
        if (w->doorSealHoldT >= COOP_DOOR_SEAL_HOLD_S) {
            CommitSeal(w,0);
        }
        return;
    }

    /* ---- Emergency 5.0s seal (outside members remain + chase or disconnect timeout) ---- */
    if (outsideTotal > 0 && ((btns & COOP_BTN_SEAL_LONG) || (rising & COOP_BTN_EMERG_AGREE))) {
        int canEmergency = SquadActiveChaseExists() || timedOut;
        if (!canEmergency) {
            memset(&w->emergency,0,sizeof w->emergency);memset(w->emergencyHeld,0,sizeof w->emergencyHeld);
            w->doorEmergencyHoldT=0;return;
        }

        if (!w->emergency.alarmActive) {
            if(!(btns & COOP_BTN_SEAL_LONG))return; /* consent cannot initiate a new alarm */
            w->emergency.alarmActive = 1;
            w->emergency.initiatorPid = pid;
            w->emergency.confirmMask = (1u << pid);
            w->emergency.participants=signature;
            w->emergency.duoGraceTimer = COOP_DOOR_DUO_GRACE_S;
        } else if (rising & COOP_BTN_EMERG_AGREE) {
            w->emergency.confirmMask |= (1u << pid);
        }

        if (btns & COOP_BTN_SEAL_LONG) {
            w->emergency.confirmMask |= (1u << pid);
            CoopWorld()->sealHeld[pid] = 0;
            CoopWorld()->emergencyHeld[pid] += dt;
            w->doorEmergencyHoldT = LongestHold(CoopWorld()->emergencyHeld);
        }

        int confirms = CountBitsU32(w->emergency.confirmMask & cabinMask);
        int duoOutsideAlive = (cabinActionable == 1 && outsideActionableOnline == 1 && outsideTotal == 1);
        int approvalsMet = 0;
        if (cabinActionable <= 1 && outsideActionableOnline == 0) {
            approvalsMet = timedOut || w->emergency.duoGraceTimer<=0;
        } else if (duoOutsideAlive) {
            /* Duo with live online teammate outside: need consent OR 30s rescue timer elapsed. */
            approvalsMet = (((unsigned)w->emergency.outsideConsent & outsideMask) || w->emergency.duoGraceTimer <= 0.0f);
        } else {
            /* 3-4 players: at least 2 distinct cabin players confirmed. */
            approvalsMet = confirms>=2 || (cabinActionable==1 && outsideMask && ((unsigned)w->emergency.outsideConsent & outsideMask)==outsideMask);
        }

        if (approvalsMet && w->doorEmergencyHoldT >= COOP_DOOR_EMERG_HOLD_S && CoopDoorThresholdClear()) {
            CommitSeal(w,1);
        }
    }
}

void CoopTickEmergencyTimers(float dt) {
    CoopWorldState *w = CoopWorld();
    if (!w->emergency.alarmActive || w->doorSealed) return;
    int outside=0,mia=0;
    for(int i=0;i<COOP_MAX_PLAYERS;i++){
        const CoopPlayerState *p=&w->players[i];
        if(!p->active || p->seat==COOP_SEAT_EXTRACTED || p->region==COOP_REGION_AIRLOCK_EAST)continue;
        if(p->seat==COOP_SEAT_MIA && (w->floorEligibleMask&(1<<i))){mia=1;outside=1;}
        else if(p->life!=COOP_LIFE_DEAD)outside=1;
    }
    if(!outside || (!mia && !SquadActiveChaseExists())){
        memset(&w->emergency,0,sizeof w->emergency);
        memset(w->emergencyHeld,0,sizeof w->emergencyHeld);w->doorEmergencyHoldT=0;return;
    }
    if (w->emergency.duoGraceTimer > 0.0f) {
        w->emergency.duoGraceTimer = fmaxf(0.0f, w->emergency.duoGraceTimer - dt);
    }
}
