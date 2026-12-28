#include "system_256.h"
#include "common.h"
#include "monster_evolution.h"
#include "threat_tier.h"
#include "entity.h"
#include "world_api.h"
#include "player_api.h"
#include "audio.h"
#include "config_256.h"
#include "predatory_256.h"
#include "daily_candidate.h"
#include "sound_propagation.h"
static int RelayReachable(const Monster *from,const Monster *to) {
    if(!CanityRules256Active()) return 1;
    if(Pred256HunterRelayBlocked(to->x,to->y))return 0;
    SoundPropBuild(from->x,from->y);
    int cost=SoundPropCostAt(to->x,to->y);
    return cost!=PROP_UNREACHABLE && cost<=10;
}
static int Shared(unsigned event) {
    for (int i = 0; i < SUSP_MAX; i++)
        if (evolution.sharedEvents[i] == event)
            return 1;
    return 0;
}
void EvolutionHunterHeard(int index, int source) {
    if (index < 0 || index >= MON_HUNTER_MAX || source < 0 || source >= SUSP_MAX)
        return;
    EvoActor *a = &evolution.actors[index];
    unsigned event = evolution.soundIds[source];
    if (!event) {
        EvolutionSoundIssued(source);
        event = evolution.soundIds[source];
    }
    if (a->event == event)
        return;
    a->event = event;
    if(!MonsterTierAtLeast(1) || a->resist>0){
        /* Remember the event for baseline hearing, without enabling evolution. */
        a->x=susp[source].x; a->y=susp[source].y; a->flags|=1u;
        return;
    }
    a->flags &= ~3u;
    a->phase = 0;
    a->x = susp[source].x;
    a->y = susp[source].y;
    if (CanityRules256Active()) {
        int isFoot = (susp[source].source == SUSP_WALK);
        int isBait = (susp[source].source == SUSP_THROW || susp[source].source == SUSP_DECOY);
        Pred256HunterRememberSound(index, a->x, a->y, isFoot, isBait, event);
        Pred256SetAction(index, PRED_ACT_ALERT, 0.6f);
        /* Bait weighting now belongs to actual acoustic selection, before
           this accepted event enters the memory. */
        if (MonsterTierAtLeast(2) && isFoot) {
            float ex = a->x, ey = a->y;
            if (Pred256HunterExtrapolate(index, &ex, &ey)) {
                a->x = ex;
                a->y = ey;
                monHunters[index].tx = ex;
                monHunters[index].ty = ey;
                monHunters[index].repath = 0;
            }
        }
    }
    float relayRange2 = CanityRules256Active() ? 100.0f : 64.0f; /* 7.2 IV: 10 cells */
    float relayWindup = CanityRules256Active() ? 1.5f : 1.2f;    /* 7.2 IV: 1.5s windup */
    if (MonsterTierAtLeast(3) && a->cooldown <= 0 && susp[source].strength >= 40 &&
        !Shared(event) && (!CanityRules256Active() || !Pred256HunterRelayBlocked(monHunters[index].x, monHunters[index].y))) {
        int other = 0;
        for (int i = 0; i < MON_HUNTER_MAX; i++)
            if (i != index && monHunters[i].active && monHunters[i].state == 0 &&
                Dist2(monHunters[i].x, monHunters[i].y, monHunters[index].x, monHunters[index].y) <=
                    relayRange2 && RelayReachable(&monHunters[index],&monHunters[i]))
                other = 1;
        int pending = 0;
        for (int i = 0; i < MON_HUNTER_MAX; i++)
            pending |= evolution.actors[i].aux > 0;
        if (other && !pending && (!CanityRules256Active() || Pred256AcquireSpecial(index, PRED_SPEC_TIER4, relayWindup))) {
            /* The delayed relay must not become a different sound when this
               actor learns a newer footstep before broadcasting. Existing Evo
               wire fields retain the original position and ring slot. */
            a->aimX=CanityRules256Active()?susp[source].x:a->x;
            a->aimY=CanityRules256Active()?susp[source].y:a->y;
            a->count=evolution.sharedCursor+1;
            a->aux = relayWindup;
            a->signal = relayWindup;
            a->flags |= 2u;
            evolution.sharedEvents[evolution.sharedCursor] = event;
            evolution.sharedCursor = (evolution.sharedCursor + 1) % SUSP_MAX;
            if (CanityRules256Active()) {
                Pred256SetAction(index, PRED_ACT_TIER4_SPECIAL, relayWindup);
                AudioPlayWorld(SFX_WARDEN, monHunters[index].x, monHunters[index].y, 0.32f, 12.0f, 2);
            }
        }
    }
}
int EvolutionHunterOverride(Monster *actor, float dt) {
    int id = (int)(actor - monHunters);
    if (id < 0 || id >= MON_HUNTER_MAX || !actor->active || actor->stun > 0 ||
        !MonsterTierAtLeast(1))
        return 0;
    EvoActor *a = &evolution.actors[id];
    if(a->resist>0)return 0;
    float relayRange2 = CanityRules256Active() ? 100.0f : 64.0f;
    float relayCd     = CanityRules256Active() ? 35.0f : 12.0f;
    float relayDur    = CanityRules256Active() ? 8.0f : 2.0f;
    float sensePause  = CanityRules256Active() ? 1.5f : 0.9f;
    if (a->aux > 0) {
        if (CanityRules256Active() && Pred256HunterRelayBlocked(actor->x, actor->y)) {
            Sys256DossierCounterActor(id,BST_COUNTER_DAMPENER);
            a->aux = 0;
            a->flags &= ~2u;
            Pred256ReleaseSpecial(id);
            return 0;
        }
        a->aux = fmaxf(0, a->aux - dt);
        if (a->aux == 0) {
            Pred256ReleaseSpecial(id);
            for (int i = 0; i < MON_HUNTER_MAX; i++)
                if (i != id && monHunters[i].active && monHunters[i].state == 0 &&
                    Dist2(actor->x, actor->y, monHunters[i].x, monHunters[i].y) <= relayRange2 &&
                    (CanityRules256Active() ? RelayReachable(actor,&monHunters[i]) : HasLOS(actor->x, actor->y, monHunters[i].x, monHunters[i].y))) {
                    /* count==0 is an existing v2.5.3 in-flight relay. */
                    int slot=a->count-1;
                    int latched=(unsigned)slot<SUSP_MAX && evolution.sharedEvents[slot]!=0;
                    float x=floorf(latched?a->aimX:a->x)+.5f;
                    float y=floorf(latched?a->aimY:a->y)+.5f;
                    if (Blocked(x, y))
                        break;
                    Monster *peer = &monHunters[i];
                    peer->tx = x;
                    peer->ty = y;
                    peer->state = 2;
                    peer->stateTimer = relayDur;
                    peer->memX = x;
                    peer->memY = y;
                    peer->pathLen = peer->pathIdx = 0;
                    peer->repath = 0;
                    evolution.actors[i].event = latched?evolution.sharedEvents[slot]:a->event;
                    evolution.actors[i].flags |= 3u;
                    a->cooldown = relayCd;
                    if (CanityRules256Active()) {
                        Pred256SetAction(i, PRED_ACT_ALERT, 1.0f);
                        AudioPlayWorld(SFX_ECHO, peer->x, peer->y, 0.35f, 14.0f, 1);
                    }
                    break;
                }
        }
    }
    if (a->event && !(a->flags & 1u) && Dist2(actor->x, actor->y, a->x, a->y) < .64f) {
        a->flags |= 1u;
        a->phase = 1;
        a->timer = sensePause;
        a->signal = sensePause;
        if (CanityRules256Active()) Pred256SetAction(id, PRED_ACT_SENSE, sensePause);
        AudioPlayWorld(SFX_ECHO, actor->x, actor->y, .22f, 8, 1);
    }
    if (a->phase == 1) {
        int source = SuspicionFreshAudibleForHunter(id,actor->x,actor->y,EvolutionHearingRange(22),
                                           40.f,a->event,-1,0,1);
        if (source >= 0) {
            actor->state = 1;
            actor->tx = susp[source].x;
            actor->ty = susp[source].y;
            actor->suspTarget = source;
            actor->huntTimer = 0;
            actor->repath = 0;
            EvolutionHunterHeard(id, source);
            return 0;
        }
        a->timer -= dt;
        if (a->timer > 0)
            return 1;
        a->phase = 0;
        actor->state = 2;
        actor->memX = a->x;
        actor->memY = a->y;
        actor->stateTimer = fmaxf(actor->stateTimer, sensePause * Pred256TierSearchMul(CurrentRunThreatTier()));
        if (CanityRules256Active()) {
            Pred256SetAction(id, PRED_ACT_SEARCH, actor->stateTimer);
            /* 7.2 II-tier Listener: 40% chance to return to previous remembered sound within 8s. */
            float oldX = 0.f, oldY = 0.f;
            if ((DailyCandidateSimRandom() % 100) < 40 && Pred256HunterPopOldSound(id, &oldX, &oldY) && !Blocked(oldX, oldY)) {
                actor->tx = oldX;
                actor->ty = oldY;
                actor->memX = oldX;
                actor->memY = oldY;
                actor->repath = 0;
                actor->pathLen = actor->pathIdx = 0;
                return 0;
            }
        }
        static const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
        for (int k = 0; k < 4; k++) {
            float x = floorf(a->x) + .5f + dx[k], y = floorf(a->y) + .5f + dy[k];
            if (!Blocked(x, y)) {
                actor->tx = x;
                actor->ty = y;
                actor->repath = 0;
                actor->pathLen = actor->pathIdx = 0;
                break;
            }
        }
    }
    return 0;
}
