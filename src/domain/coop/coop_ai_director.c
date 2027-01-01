/* CANITY 2.6.0 Connection (C4 Cooperative Closure)
 * Multi-target AI Director (Hunters/LightBeasts/Scavengers with 1-4 player budget,
 * chaser caps 2-5, zero extra speed/hearing multiplier, 1.5s lock & +30% switch),
 * Endless depth scaling & 5-floor settlement nodes, Normal 8-floor personal extraction,
 * last-survivor continuation, and concise in-match cooperative HUD overlay. */

#include "coop/coop_closure.h"
#include "coop/coop_session.h"
#include "coop/coop_special.h"
#include "coop/coop_sim.h"
#include "coop/coop_pressure.h"
#include "coop/coop_balance_lock.h"
#include "common.h"
#include "entity.h"
#include "ai_steering.h"
#include "airlock.h"
#include "state.h"
#include "predatory_256.h"
#include "threat_tier.h"
#include "world_api.h"
#include "loop_api.h"
#include "present_api.h"
#include "system_256.h"
#include "ui.h"
#include "ui_theme.h"
#include "lang.h"
#include "protocol.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

#define COOP_NORMAL_FINAL_FLOOR 8

void CoopClosureResetFloor(void) {
    CoopResetDoorHolds();
    CoopInputConsumeLook(NULL);
    CoopWorldState *w = CoopWorld();
    for (int i = 0; i < COOP_MAX_LOCKS; i++) {
        memset(&w->locks[i], 0, sizeof(w->locks[i]));
        w->locks[i].holderPid = -1;
    }
    memset(w->drawers, 0, sizeof(w->drawers));
    for (int i = 0; i < COOP_CART_SLOTS; i++) {
        w->cartSlots[i].onRail = 1;
        w->cartSlots[i].dockedAtStation = 0;
        w->cartSlots[i].cargoLoaded = (i < 2) ? 1 : 0;
        w->cartSlots[i].cargoClaimed = 0;
    }
    if(w->recall.active) CoopRecallCancelAndRefund();
    memset(&w->recall, 0, sizeof(w->recall));
    w->recall.targetPid = -1;
    w->recall.initiatorPid = -1;
    memset(&w->emergency, 0, sizeof(w->emergency));
    w->floorPhase = COOP_TRANS_EXPLORE;
    w->stagingTimer = 0.0f;
    w->activeLumenDecoys = 0;
    w->activeWardShields = 0;

    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        CoopPlayerState *p = &w->players[i];
        p->dragTargetId = -1;
        p->draggedByPid = -1;
        p->revivingTargetPid = -1;
        p->revivedByPid = -1;
        p->reviveProgress = 0.0f;
        p->interactReleaseGuard = 0;
        p->floorVote = 0;
        p->markedByLumenT = 0.0f;
        p->shopStockSeed = w->seed ^ ((unsigned int)(i + 1) * 2654435761u) ^ (unsigned int)w->floor;
    }

    if (w->floor <= 1) CoopBalanceResetMatchCaps();
    CoopAiDirectorResetFloor();
}

/* ==================== Endless Depth Curves (Section 03 & 05) ==================== */
/* The ordinary generator and the cooperative requirement must agree on every
 * floor, not just at the F40 release anchor. */
float CoopEndlessSanityDrainEffective(int floor){return Sys256EndlessSanityDrain(floor);}
float CoopEndlessBatteryMulEffective(int floor){return Sys256EndlessBatteryMul(floor);}
int CoopEndlessFuseCountEffective(int floor){return Sys256EndlessFuses(floor);}

/* ==================== Multi-Target AI Director (Section 06) ==================== */
int CoopCountRemainingSquad(void) {
    const CoopWorldState *w = CoopWorld();
    int n = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        const CoopPlayerState *p = &w->players[i];
        if (!p->active || p->seat == COOP_SEAT_EXTRACTED || p->seat == COOP_SEAT_MIA) continue;
        n++;
    }
    return n > 0 ? n : 1;
}

void CoopAiDirectorResetFloor(void) {
    CoopWorldState *w = CoopWorld();
    CoopAiDirectorState *ai = &w->aiDirector;
    int present = CoopCountRemainingSquad();
    CoopPartyBudget bud = CoopGetPartyBudget(present);

    memset(w->threatMarkedT,0,sizeof(w->threatMarkedT));
    memset(w->baseBarrierSlow,0,sizeof(w->baseBarrierSlow));
    w->reinforcementDelay=0;
    w->hunterCabinMask=0;
    for(int i=0;i<MON_HUNTER_MAX;i++){w->hunterWindup[i]=0;w->hunterWindupPid[i]=-1;}
    ai->activeChasers = 0;
    ai->activeChaserCap = bud.activeChaserCap; /* 2 / 3 / 4 / 5 for 1-4 players */
    /* Accumulate fractional reinforcement budget across floors (never double-multiply bosses). */
    float mul = (float)bud.reinforceMulFixed1000 / 1000.0f;
    ai->reinforceCarry += (mul - 1.0f);
    ai->goldCurseSearchBoost = 1.0f;
    if (w->roster.mode == COOP_MODE_ENDLESS) {
        CoopDeepEndlessProfile dp = CoopGetDeepEndlessProfile(w->roster.tier, w->floor, present);
        ai->goldCurseSearchBoost = (w->floor >= 31 ? 1.25f : 1.0f) * dp.huddlePenaltyMul;
    } else {
        ai->goldCurseSearchBoost = CoopEvalSquadHuddleFactor();
    }

    for (int i = 0; i < LIGHTBEAST_MAX; i++) {
        ai->lightTargetPid[i] = -1;
        ai->lightLockT[i] = 0.0f;
    }
    ai->scavengerTargetPid = -1;
    ai->scavengerLockT = 0.0f;
}

static int PlayerIsLegalAiTarget(const CoopPlayerState *p) {
    if (!p->active) return 0;
    if (p->seat == COOP_SEAT_EXTRACTED || p->seat == COOP_SEAT_MIA) return 0;
    if (p->life != COOP_LIFE_ALIVE) return 0;
    if (p->reviveProtectT > 0.0f) return 0;       /* Switch away during 3s rescue protection */
    if (p->hiddenIn >= 0 || p->cabinBoothSlot >= 0) return 0; /* Never read hidden booth coords */
    return 1;
}

/* Project a real source THROUGH the physical west opening into maze coordinates.
 * The pursuer gets a cue at the lip, never a target at the cabin owner's stale
 * maze position. The returning ray must intersect the actual aperture. */
static int CoopLightSourceAt(int key,float bx,float by,float *gx,float *gy,float *length,float *score){
    const CoopWorldState *w=CoopWorld();
    const CoopPlayerState *p=NULL;CoopRegion zone;
    float x,y,range,mul=1.f;
    if(key<0 || key>=COOP_MAX_PLAYERS+4)return 0;
    if(key<COOP_MAX_PLAYERS){
        p=&w->players[key];if(!PlayerIsLegalAiTarget(p) || !p->flashlightOn || p->battery<=0)return 0;
        zone=p->region;range=14;
        x=zone==COOP_REGION_MAZE?p->posX:p->airX;y=zone==COOP_REGION_MAZE?p->posY:p->airY;
    }else{
        const CoopField *f=&w->fields[key-COOP_MAX_PLAYERS];if(f->ttl<=0)return 0;
        zone=f->region;x=f->x;y=f->y;range=16;mul=w->roster.tier>=COOP_TIER_2?1.5f:1.f;
    }
    float d;
    if(zone==COOP_REGION_AIRLOCK_EAST){
        AirDoor gate;float open=AirEntryOpening();
        if(open<=.05f || !AirGetDoor(0,&gate))return 0;
        float depth=AirPortalDepth(gate,bx,by);
        if(depth<-.01f || x<1.19f)return 0;
        float targetX=1.19f-depth,targetY=2.5f+AirPortalSide(gate,bx,by);
        float dx=targetX-x,dy=targetY-y;
        if(dx>=-.001f)return 0;
        float seamY=y+dy*((1.19f-x)/dx),offset=seamY-2.5f;
        if(fabsf(offset)>.32f*open || CoopFieldBlocksSight(zone,x,y,1.19f,seamY))return 0;
        /* A torch faces outward; a landed flare is omnidirectional. */
        d=hypotf(dx,dy);
        if(p && (p->dirX*dx+p->dirY*dy)<.65f*d)return 0;
        x=gate.x-.28f*gate.nx-offset*gate.ny;y=gate.y-.28f*gate.ny+offset*gate.nx;
        mul*=open;
    }else if(zone==COOP_REGION_MAZE)d=hypotf(bx-x,by-y);
    else return 0;
    if(d>range || !AiVisualLOS(bx,by,x,y) || CoopFieldBlocksSight(COOP_REGION_MAZE,bx,by,x,y))return 0;
    *gx=x;*gy=y;*length=d;*score=mul/(.5f+d);return 1;
}
/* LightBeast favors active flashlight bearers with valid LOS (1.5s lock, +30% switch). */
int CoopAiSelectLightTarget(int beastIdx, float bx, float by) {
    CoopWorldState *w = CoopWorld();
    if (beastIdx < 0 || beastIdx >= LIGHTBEAST_MAX) return -1;
    CoopAiDirectorState *ai = &w->aiDirector;

    int cur = w->lightFieldPlusOne[beastIdx]?COOP_MAX_PLAYERS+w->lightFieldPlusOne[beastIdx]-1:ai->lightTargetPid[beastIdx];
    int best=-1;float bestScore=0,curScore=0;
    for(int i=0;i<COOP_MAX_PLAYERS+4;i++){
        float x,y,d,score;if(!CoopLightSourceAt(i,bx,by,&x,&y,&d,&score))continue;
        if(i==cur)curScore=score;
        if(score>bestScore){best=i;bestScore=score;}
    }
    if(curScore>0 && (ai->lightLockT[beastIdx]>0 || bestScore<curScore*COOP_HUNTER_SWITCH_MUL))best=cur;
    if(best!=cur && best>=0)ai->lightLockT[beastIdx]=COOP_HUNTER_LOCK_MIN_S;
    w->lightFieldPlusOne[beastIdx]=best>=COOP_MAX_PLAYERS?best-COOP_MAX_PLAYERS+1:0;
    ai->lightTargetPid[beastIdx]=best>=0 && best<COOP_MAX_PLAYERS?best:-1;
    return ai->lightTargetPid[beastIdx];
}

/* Scavenger compares carried gold ONLY among validly sensed targets (never global wallhack). */
int CoopAiSelectScavengerTarget(float sx, float sy) {
    CoopWorldState *w = CoopWorld();
    CoopAiDirectorState *ai = &w->aiDirector;
    int cur = ai->scavengerTargetPid;
    float curScore = 0.0f;
    int best = -1;
    float bestScore = 0.0f;

    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        const CoopPlayerState *p = &w->players[i];
        if (!PlayerIsLegalAiTarget(p) || p->region != COOP_REGION_MAZE) continue;
        float dist = hypotf(p->posX - sx, p->posY - sy);
        if (dist > 11.0f || CoopFieldBlocksSight(COOP_REGION_MAZE,sx,sy,p->posX,p->posY) || !HasLOS(sx, sy, p->posX, p->posY)) continue;
        float score = (float)(p->carryGold + 25) / (1.0f + dist * 0.25f);
        if (i == cur) curScore = score;
        if (score > bestScore) { bestScore = score; best = i; }
    }

    if (cur >= 0 && curScore > 0.0f) {
        if (ai->scavengerLockT > 0.0f) return cur;
        if (best >= 0 && best != cur && bestScore >= curScore * COOP_HUNTER_SWITCH_MUL) {
            ai->scavengerTargetPid = best;
            ai->scavengerLockT = COOP_HUNTER_LOCK_MIN_S;
            return best;
        }
        return cur;
    }

    if (best >= 0) {
        ai->scavengerTargetPid = best;
        ai->scavengerLockT = COOP_HUNTER_LOCK_MIN_S;
    } else {
        ai->scavengerTargetPid = -1;
    }
    return best;
}

void CoopAiDirectorTick(float dt) {
    CoopWorldState *w = CoopWorld();
    CoopAiDirectorState *ai = &w->aiDirector;

    for (int i = 0; i < LIGHTBEAST_MAX; i++) {
        if (ai->lightLockT[i] > 0.0f) ai->lightLockT[i] = fmaxf(0.0f, ai->lightLockT[i] - dt);
    }
    if (ai->scavengerLockT > 0.0f) ai->scavengerLockT = fmaxf(0.0f, ai->scavengerLockT - dt);

    /* Enforce active chaser cap (2 / 3 / 4 / 5); excess hunters wait/patrol without despawning. */
    ai->activeChaserCap = CoopGetPartyBudget(CoopCountRemainingSquad()).activeChaserCap;
    int chasing = (w->special.actor[0].active && (w->special.actor[0].phase==1 || w->special.actor[0].phase==2))
                + (w->special.actor[2].active!=0); /* reserve ongoing pursuits; cap only new starts */
    for (int i = 0; i < MON_HUNTER_MAX; i++) {
        if (!monHunters[i].active) continue;
        if (w->hunters[i].chasing) {
            if (chasing >= ai->activeChaserCap) {
                w->hunters[i].chasing = 0; /* Excess monster switches to wait/search */
            } else {
                /* Verify target did not enter rescue protection or hide booth */
                int tid = w->hunters[i].targetPlayerId;
                if (tid >= 0 && tid < COOP_MAX_PLAYERS && !PlayerIsLegalAiTarget(&w->players[tid])) {
                    /* Follow only the already remembered cue; do not read a hiding
                     * player's new position or hold a private target lock. */
                    w->hunters[i].targetPlayerId = w->hunters[i].targetOwnerPlayerId = -1;
                    w->hunters[i].lockTimer=0; w->hunters[i].targetScore=0;chasing++;
                } else {
                    chasing++;
                }
            }
        }
    }
    /* Real generated actors use the same living, sensed, non-hidden targets as
     * hunters. Keep the original floor's speed, rarity and unique counts. */
    for(int i=0;i<LIGHTBEAST_MAX;i++) {
        Monster *m=&lightBeasts[i]; if(!m->active)continue;
        int id=CoopAiSelectLightTarget(i,m->x,m->y);
        m->hitCooldown=fmaxf(0,m->hitCooldown-dt);
        m->stun=fmaxf(0,m->stun-dt);
        if(chasing>=ai->activeChaserCap){m->state=0;continue;}
        if(id<0 && !w->lightFieldPlusOne[i]){
            /* A broken line of sight does not reveal the owner's destination. */
            if((m->state==1 || m->state==2) && (m->memAge+=dt)<3.5f &&
               hypotf(m->tx-m->x,m->ty-m->y)>.30f && m->stun<=0){
                m->state=2;CoopMonsterFollowCue(m,LightBeastSpeedNow()*CoopFieldPace(COOP_REGION_MAZE,1,m->x,m->y)*dt,dt);
            }else m->state=0;
            continue;
        }
        chasing++; if(m->stun>0)continue;
        const CoopPlayerState *p=id>=0?&w->players[id]:NULL;
        int key=id>=0?id:COOP_MAX_PLAYERS+w->lightFieldPlusOne[i]-1;
        float length,score;
        if(!CoopLightSourceAt(key,m->x,m->y,&m->tx,&m->ty,&length,&score))continue;
        if(p && p->region!=COOP_REGION_MAZE)p=NULL; /* light seen, no cross-region contact */
        m->memAge=0;
        float dx=m->tx-m->x,dy=m->ty-m->y,dist=hypotf(dx,dy);
        if(m->state==0)m->stateTimer=.35f; /* visible wind-up; contact may be evaded */
        m->state=1; m->stateTimer=fmaxf(0,m->stateTimer-dt);
        m->facing=atan2f(dy,dx);
        if(dist>.30f){
            float step=fminf(dist-.28f,LightBeastSpeedNow()*CoopBarrierPace(MON_HUNTER_MAX+i,m->x,m->y)*CoopFieldPace(COOP_REGION_MAZE,1,m->x,m->y)*dt);
            CoopMonsterFollowCue(m,step,dt);
        }
        if(p && dist<MONSTER_CATCH_R && m->hitCooldown<=0 && m->stateTimer<=0 && HasLOS(m->x,m->y,p->posX,p->posY)){
            CoopApplyPlayerDamage(id,14,1);m->hitCooldown=1.2f;
        }
    }
#ifndef CANITY_WEB
    if(CollectorActive()){
        int id=CoopAiSelectScavengerTarget(CollectorX(),CollectorY());
        if(chasing>=ai->activeChaserCap)id=-1;
        if(id>=0)chasing++;
        CoopCollectorTick(id,dt);
    }
#endif
    w->reinforcementDelay+=dt;
    if(ai->reinforceCarry>=1 && w->floor>=2 && w->reinforcementDelay>=16.0f){
        int n=0; for(int i=0;i<MON_HUNTER_MAX;i++)if(monHunters[i].active)n++;
        if(n>0 && n<MON_HUNTER_MAX && Pred256HunterSpawnAllowed(n,w->floor,(int)w->roster.tier)){
            for(int i=0;i<MON_HUNTER_MAX;i++)if(!monHunters[i].active){
                if(CoopPlaceFloorHunter(i)){ai->reinforceCarry-=1;break;}
            }
        }
        w->reinforcementDelay=0;
    }
    ai->activeChasers = chasing;

    /* Decrement shared Lumen/Ward caps cleanly when buffs expire. */
    int lumenActive = 0, wardActive = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        const CoopPlayerState *p = &w->players[i];
        if (!p->active) continue;
        if (p->role == 2 && p->abilityActiveT > 0.0f) lumenActive++;
        if (p->role == 3 && p->abilityActiveT > 0.0f) wardActive++;
        /* Count shield providers once, not both the caster and recipient. */
    }
    w->activeLumenDecoys = lumenActive;
    w->activeWardShields = wardActive;

    CoopSpecialsTick(dt);
    /* Check squad wipe with no legal rescue path. */
    if (w->floorPhase == COOP_TRANS_EXPLORE && CoopSquadHasNoRescuePath()) {
        w->floorPhase = COOP_TRANS_MATCH_FAILED;
    }
}

/* ==================== Floor Staging, Personal Extract & Endless 5F Nodes ==================== */
#include "environment_256.h"
static void SettleSinglePlayerExtraction(int pid) {
    CoopWorldState *w = CoopWorld();
    CoopPlayerState *p = &w->players[pid];
    if (!p->active || p->personalSettled) return;
    if(w->recall.active && w->recall.frozen[pid]>0) CoopRecallCancelAndRefund();
    int payout = CoopComputeSettlementPayout(w->roster.mode, w->roster.tier, w->floor,
                                             p->principalGold, p->carryGold, 1);
    if (CoopTxCommit(w->floor, COOP_TX_SETTLEMENT, (int)w->matchId, pid, w->tickCount, pid, payout)) {
        p->bankGold += payout;
        p->personalExtractedPayout = payout;
        p->personalSettled = 1;
        p->carryGold = 0;
        p->principalGold = 0;
    } else return;
    p->hiddenIn=p->cabinBoothSlot=-1;
    p->seat = COOP_SEAT_EXTRACTED;
    p->floorVote = 2;
}

void CoopEnterSealedStaging(void) {
    CoopWorldState *w = CoopWorld();
    if (w->floorPhase != COOP_TRANS_EXPLORE || !w->doorSealed) return;
    if(w->roster.mode==COOP_MODE_NORMAL && w->floor==8 && (!w->sharedBreakerOpen || Env256F8UsedController()==F8_CTRL_NONE))return;

    /* Normal Floor 8 final containment extraction completes the run. */
    if (w->roster.mode == COOP_MODE_NORMAL && w->floor >= COOP_NORMAL_FINAL_FLOOR) {
        for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
            if (w->players[i].active && w->players[i].life != COOP_LIFE_DEAD &&
                w->players[i].seat != COOP_SEAT_EXTRACTED && w->players[i].seat != COOP_SEAT_MIA) {
                SettleSinglePlayerExtraction(i);
            }
        }
        w->floorPhase = COOP_TRANS_MATCH_WON;
        return;
    }

    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        w->players[i].floorVote = 0;
    }

    if (w->roster.mode == COOP_MODE_ENDLESS && (w->floor % 5) == 0) {
        w->floorPhase = COOP_TRANS_ENDLESS_NODE;
    } else {
        w->floorPhase = COOP_TRANS_SEALED_STAGE;
    }
    w->stagingTimer = COOP_STAGING_TIMEOUT_S;
}

int CoopSubmitFloorVote(int pid, int voteContinueOrExtract) {
    CoopWorldState *w = CoopWorld();
    if (w->floorPhase != COOP_TRANS_SEALED_STAGE && w->floorPhase != COOP_TRANS_ENDLESS_NODE) {
        return 0;
    }
    if (pid < 0 || pid >= COOP_MAX_PLAYERS || !w->players[pid].active) return 0;
    CoopPlayerState *p = &w->players[pid];
    if (p->seat == COOP_SEAT_EXTRACTED || p->seat == COOP_SEAT_MIA || p->life == COOP_LIFE_DEAD) return 0;

    if (p->seat != COOP_SEAT_CONNECTED || p->life != COOP_LIFE_ALIVE ||
        (voteContinueOrExtract != 1 && voteContinueOrExtract != 2)) return 0;
    if (voteContinueOrExtract == 2 && w->roster.mode == COOP_MODE_ENDLESS &&
        (w->floorPhase != COOP_TRANS_ENDLESS_NODE || w->floor % 5 != 0)) return 0;
    if (voteContinueOrExtract == 2) {
        /* Personal early extraction (Normal) or 5-floor node cashout (Endless).
         * Extracted member settles immediately and may spectate, never rejoin this run. */
        SettleSinglePlayerExtraction(pid);
        if(!p->personalSettled)return 0;
    } else {
        p->floorVote = 1;
    }
    return 1;
}

void CoopTickFloorTransition(float dt) {
    CoopWorldState *w = CoopWorld();
    if (w->floorPhase != COOP_TRANS_SEALED_STAGE && w->floorPhase != COOP_TRANS_ENDLESS_NODE) {
        return;
    }

    if (CoopSquadHasNoRescuePath()) {
        w->floorPhase=COOP_TRANS_MATCH_FAILED;
        return;
    }
    int undecided = 0;
    int continuing = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        const CoopPlayerState *p = &w->players[i];
        if (!p->active || p->seat == COOP_SEAT_EXTRACTED || p->seat == COOP_SEAT_MIA) continue;
        if (p->life == COOP_LIFE_DEAD) continue;
        if (p->seat == COOP_SEAT_DISCONNECTED) {
            /* Disconnected players keep their reserved seat into the next floor. */
            continuing++;
            continue;
        }
        if (p->floorVote == 0) undecided++;
        else if (p->floorVote == 1) continuing++;
    }

    w->stagingTimer -= dt;
    if (undecided > 0 && w->stagingTimer <= 0.0f) {
        /* Staging timeout defaults undecided survivors to continue together (no split maps). */
        for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
            CoopPlayerState *p = &w->players[i];
            if (p->active && p->seat == COOP_SEAT_CONNECTED &&
                p->life != COOP_LIFE_DEAD && p->floorVote == 0) {
                p->floorVote = 1;
                continuing++;
            }
        }
        undecided = 0;
    }

    if (undecided == 0) {
        /* Last remaining 1 survivor is allowed to continue deeper without forced settlement. */
        if (continuing > 0) {
            w->floorPhase = COOP_TRANS_READY_NEXT;
        } else {
            w->floorPhase = COOP_TRANS_ALL_EXTRACTED;
        }
    }
}

/* ==================== Concise Cooperative In-Match HUD (Section 09.2) ==================== */
void CoopDrawClosureHud(void) {
    if (!CoopIsActive()) return;
    const CoopWorldState *w = CoopWorld();
    int m = winW-UIS(265);
    /* First row belongs to the run wallet, including six-digit balances. */
    int y = UIS(46);
    int cardW = UIS(248);
    int cardH = UIS(24);

    /* Compact squad status strip (ID, role code, critical state only — no stat clutter). */
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        const CoopPlayerState *p = &w->players[i];
        if (!p->active || i==w->localView.localPlayerId) continue;
        char line[96];
        unsigned int col = UI_INK;
        if (p->seat == COOP_SEAT_EXTRACTED) {
            snprintf(line, sizeof(line), "#%d %s  [%s]", i + 1, p->name, Tr("EXTRACTED", "已撤离"));
            col = UI_OK;
        } else if (p->seat == COOP_SEAT_MIA) {
            snprintf(line, sizeof(line), "#%d %s  [%s]", i + 1, p->name, Tr("MIA", "失联"));
            col = UI_DANGER;
        } else if (p->seat == COOP_SEAT_DISCONNECTED) {
            snprintf(line, sizeof(line), "#%d %s  [%s %.0fs]", i + 1, p->name,
                     Tr("OFF", "掉线"), (double)p->disconnectTimer);
            col = UI_WARN;
        } else if (p->life == COOP_LIFE_DEAD) {
            snprintf(line, sizeof(line), "#%d %s  [%s]", i + 1, p->name, Tr("DEAD", "阵亡"));
            col = UI_DANGER;
        } else if (p->life == COOP_LIFE_DOWNED) {
            snprintf(line, sizeof(line), "#%d %s  [%s %.0fs]", i + 1, p->name,
                     Tr("DOWN", "倒地"), (double)p->bleedoutTimer);
            col = UI_DANGER;
        } else {
            snprintf(line, sizeof(line), "#%d %s  [%s]", i + 1, p->name,
                     p->region == COOP_REGION_AIRLOCK_EAST ? Tr("CABIN", "舱内") : Tr("MAZE", "迷宫"));
            col = (i == w->localView.localPlayerId) ? UI_ACCENT : UI_INK;
        }
        RECT r = { m, y, m + cardW, y + cardH };
        BlendRectWin(r.left, r.top, r.right, r.bottom, 0x00120D1Eu, 0.80f);
        FrameRectWin(r.left, r.top, r.right, r.bottom, col, 0.85f, 1);
        r.left+=UIS(6);r.right-=UIS(6);UiFitSettingLine(r,line,col,-1);
        y += cardH + UIS(4);
    }

    int local=w->localView.localPlayerId;
    if(local>=0 && local<COOP_MAX_PLAYERS) {
        int echoes=0;
        for(int h=0;h<MON_HUNTER_MAX;h++)if(w->threatMarkedT[h]>0 && monHunters[h].active)echoes++;
        if(echoes) {
            char info[96]; snprintf(info,sizeof(info),Tr("ECHO: %d confirmed threats","回声：已确认威胁 %d"),echoes);
            DrawTextSmallLiteralWin(m,y,info,UI_WARN);
        }
    }
    if((unsigned)local<COOP_MAX_PLAYERS && w->players[local].dragTargetId>=0 &&
       CoopHideUsesInteract(local) && !w->emergency.alarmActive){
        UiFitSettingLine((RECT){winW/2-UIS(170),UIS(80),winW/2+UIS(170),UIS(106)},
            Tr("Hiding will set your teammate down","进入藏身点会先放下队友"),UI_GOLD,0);
    }
    /* Emergency seal alarm banner */
    if (w->emergency.alarmActive && !w->doorSealed) {
        char eMsg[140];
        snprintf(eMsg,sizeof eMsg,Tr("SEAL 5s   [%s] Agree   %.0fs","紧急封舱 5秒   [%s] 同意   %.0f秒"),
            CoopKeyLabel(CK_AGREE),(double)w->emergency.duoGraceTimer);
        RECT er={winW/2-UIS(182),UIS(16),winW/2+UIS(182),UIS(46)};
        BlendRectWin(er.left, er.top, er.right, er.bottom, 0x00320E14u, 0.92f);
        FrameRectWin(er.left, er.top, er.right, er.bottom, UI_DANGER, 0.98f, 2);
        UiFitSettingLine(er, eMsg, UI_DANGER, 0);
    }

    /* Recall Pod co-pay banner */
    if (!w->emergency.alarmActive && w->recall.active && w->recall.targetPid >= 0) {
        int funded = 0;
        for (int i = 0; i < COOP_MAX_PLAYERS; i++) funded += w->recall.pledge[i];
        char rMsg[140];
        snprintf(rMsg, sizeof(rMsg),
                 Tr("RECALL POD: #%d  %d/%dG  ([%s] Co-Pay & Confirm  %.0fs)",
                    "召回舱共付：#%d  %d/%dG  （按 [%s] 出资确认，剩余 %.0f 秒）"),
                 w->recall.targetPid + 1, funded, w->recall.totalCost, CoopKeyLabel(CK_RECALL), (double)w->recall.timer);
        RECT rr = { winW / 2 - UIS(240), UIS(50), winW / 2 + UIS(240), UIS(76) };
        BlendRectWin(rr.left, rr.top, rr.right, rr.bottom, 0x001B1430u, 0.92f);
        FrameRectWin(rr.left, rr.top, rr.right, rr.bottom, UI_GOLD, 0.95f, 1);
        UiFitSettingLine(rr, rMsg, UI_GOLD, 0);
    }

    /* Sealed Staging / Endless 5-Floor Node Vote Bar */
    if (w->floorPhase == COOP_TRANS_SEALED_STAGE || w->floorPhase == COOP_TRANS_ENDLESS_NODE) {
        char vMsg[224];
        const CoopPlayerState *voter=(unsigned)local<COOP_MAX_PLAYERS?&w->players[local]:NULL;
        if(!voter || voter->seat!=COOP_SEAT_CONNECTED || voter->life!=COOP_LIFE_ALIVE)
            snprintf(vMsg,sizeof vMsg,Tr("Squad deciding  %.0fs","等待队伍决定  %.0f秒"),(double)w->stagingTimer);
        else if(w->roster.mode==COOP_MODE_ENDLESS &&
                (w->floorPhase!=COOP_TRANS_ENDLESS_NODE || w->floor%5!=0))
            snprintf(vMsg,sizeof vMsg,Tr("[%s] Continue   Extraction on F%d   %.0fs","[%s] 继续   第%d层可撤离   %.0f秒"),
                CoopKeyLabel(CK_NEXT),(w->floor/5+1)*5,(double)w->stagingTimer);
        else {
            int gold=CoopComputeSettlementPayout(w->roster.mode,w->roster.tier,w->floor,
                                                 voter->principalGold,voter->carryGold,1);
            snprintf(vMsg,sizeof vMsg,Tr("[%s] Next  Hold [%s] Exit ~%dG / spectate only  %d%%  %.0fs",
                "[%s] 继续   长按 [%s] 撤离约%dG · 仅可观战   %d%%  %.0f秒"),CoopKeyLabel(CK_NEXT),
                CoopKeyLabel(CK_LEAVE),gold,(int)fminf(100,100*CoopLeaveProgress()),(double)w->stagingTimer);
        }
        RECT vr={winW/2-UIS(220),winH-UIS(88),winW/2+UIS(220),winH-UIS(54)};
        BlendRectWin(vr.left, vr.top, vr.right, vr.bottom, 0x001B1430u, 0.95f);
        FrameRectWin(vr.left, vr.top, vr.right, vr.bottom, UI_OK, 0.95f, 2);
        UiFitSettingLine(vr, vMsg, UI_OK, 0);
    }

    if((unsigned)local<COOP_MAX_PLAYERS && w->players[local].region==COOP_REGION_AIRLOCK_EAST &&
       !w->doorSealed && !w->emergency.alarmActive){
        char seal[120];
        snprintf(seal,sizeof seal,Tr("[%s] Lock 8s  /  Hold interact to seal","[%s] 临时关门 8秒   长按交互封舱"),CoopKeyLabel(CK_SEAL));
        UiFitSettingLine((RECT){winW/2-UIS(192),winH-UIS(85),winW/2+UIS(192),winH-UIS(56)},seal,UI_INK,0);
    }
    /* Dead / Extracted spectator notice */
    int lpid = w->localView.localPlayerId;
    if (lpid >= 0 && lpid < COOP_MAX_PLAYERS) {
        const CoopPlayerState *me = &w->players[lpid];
        if (me->life == COOP_LIFE_DEAD || me->seat == COOP_SEAT_EXTRACTED) {
            int sp = w->localView.spectatePlayerId;
            char sMsg[128];
            snprintf(sMsg, sizeof(sMsg),
                     Tr("SPECTATING #%d  ([SPACE] Switch Teammate)",
                        "观战视角：#%d 队友（按 [空格] 切换存活队友）"),
                     (sp >= 0 && sp < COOP_MAX_PLAYERS) ? sp + 1 : 1);
            RECT sr = { winW / 2 - UIS(200), winH - UIS(46), winW / 2 + UIS(200), winH - UIS(20) };
            BlendRectWin(sr.left, sr.top, sr.right, sr.bottom, 0x00120D1Eu, 0.88f);
            FrameRectWin(sr.left, sr.top, sr.right, sr.bottom, UI_INFO, 0.90f, 1);
            UiFitSettingLine(sr, sMsg, UI_INFO, 0);
        }
    }
}
