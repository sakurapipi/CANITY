#include "system_256.h"
#include "skills.h"
#include "present_api.h"
#include "common.h"
#include "monster_evolution.h"
#include "threat_tier.h"
#include "entity.h"
#include "player_api.h"
#include "world_api.h"
#include "audio.h"
#include "config_256.h"
#include "predatory_256.h"
/* Bit in the already-persisted light-actor flags. The original memory timer
   stays meaningful for older snapshots, and no save wire layout changes. */
enum { LIGHT_LOCAL_SWEEP = 1u << 6 };
static void LightSweepWaypoint(const EvoActor *a, int index, float *x, float *y) {
    static const float offset[4][2]={{1.35f,0},{0,1.35f},{-1.35f,0},{0,-1.35f}};
    int start = index + (a->timer > 1.25f ? 0 : 2);
    for (int j=0;j<4;j++) {
        int n=(start+j)&3;
        float wx=a->x+offset[n][0], wy=a->y+offset[n][1];
        if(wx>1 && wy>1 && wx<MAP_WIDTH-1 && wy<MAP_HEIGHT-1 &&
           !Blocked(wx,wy) && HasLOS(a->x,a->y,wx,wy)){*x=wx;*y=wy;return;}
    }
    *x=a->x;*y=a->y;
}
int EvolutionLightUpdate(Monster *actor, int *has, int source, float *tx, float *ty, float dt) {
    int index = (int)(actor - lightBeasts);
    if (index < 0 || index >= LIGHTBEAST_MAX)
        return 0;
    EvoActor *a = &evolution.actors[EVO_LIGHT + index];
    if (!actor->active || actor->stun > 0) {
        a->phase = 0;
        a->aux = 0;
        EvolutionRelease(EVO_LIGHT + index);
        return 0;
    }
    if (a->signal > 0 && (a->flags & 8u)) {
        a->flags &= ~LIGHT_LOCAL_SWEEP;
        *has = 0;
        actor->state = 0;
        actor->pathLen = 0;
        if (CanityRules256Active()) {
            Pred256CancelLightDim();
            Pred256SetAction(EVO_LIGHT + index, PRED_ACT_STAGGER, a->signal);
        }
        return 1;
    }
    a->flags &= ~8u;
    if (a->flags & 16u) {
        a->flags = (a->flags & ~16u) | 32u;
        a->timer = .6f * SkillClampRank(SK_BREAKER, skillRank[SK_BREAKER]);
    }
    if (a->flags & 32u) {
        if (hiddenIn >= 0 || playerInSafe || a->timer <= 0 || Blocked(a->x, a->y)) {
            a->flags &= ~32u;
            a->timer = 0;
        } else {
            a->timer = fmaxf(0, a->timer - dt);
            *has = 1;
            *tx = a->x;
            *ty = a->y;
            return 0;
        }
    }

    if ((hiddenIn >= 0 || playerInSafe) && source<2) {
        a->phase = 0;
        a->aux = 0;
        a->timer = 0;
        a->flags &= ~LIGHT_LOCAL_SWEEP;
        *has = 0;
        actor->pathLen = 0;
        EvolutionRelease(EVO_LIGHT + index);
        return 0;
    }
    int real = *has;
    if (real && source != a->count) {
        a->count = source;
        if (a->phase == 1) {
            a->phase = 0;
            a->cooldown = 14;
            EvolutionRelease(EVO_LIGHT + index);
        }
        if (a->phase < 2)
            a->aux = 0;
        a->flags &= ~1u;
    }
    if (real) {
        a->flags &= ~LIGHT_LOCAL_SWEEP;
        a->x = *tx;
        a->y = *ty;
        /* 7.3 II-tier Afterglow: 1.8s last-light memory in 2.56 (0.9s legacy). */
        a->timer = CanityRules256Active() ? 1.8f : .9f;
        /* 7.3 IV-tier Eclipse: swallowing a thrown orb holds the beast in place for 3.0s. */
        if (CanityRules256Active() && MonsterTierAtLeast(3) && source >= 2 &&
            Dist2(actor->x, actor->y, *tx, *ty) <= 1.0f && a->phase == 0) {
            int ti = source - 2;
            if (ti >= 0 && ti < MAX_THROWN && thrown[ti].active && (thrown[ti].type == 0 || thrown[ti].type == 9)) {
                Sys256DossierCounterActor(EVO_LIGHT+index,BST_COUNTER_FLARE);
                thrown[ti].active = 0;
                a->phase = 6;
                a->aux = 3.0f;
                a->signal = 1.0f;
                Pred256SetAction(EVO_LIGHT + index, PRED_ACT_SEARCH, 3.0f);
                AudioPlayWorld(SFX_HUM, actor->x, actor->y, 0.55f, 12.0f, 2);
                return 1;
            }
        }
    } else {
        if (CanityRules256Active() && !flashlightOn) Pred256CancelLightDim();
        float previous=a->timer;
        a->timer = fmaxf(0, previous - dt);
        if (CanityRules256Active() && MonsterTierAtLeast(1) && previous>0 &&
            a->timer<=0 && !(a->flags & LIGHT_LOCAL_SWEEP)) {
            a->flags |= LIGHT_LOCAL_SWEEP;
            a->timer = fmaxf(0, 2.5f - (dt - previous));
        }
        if (a->timer<=0) a->flags &= ~LIGHT_LOCAL_SWEEP;
        if (a->phase < 2)
            a->aux = 0;
        a->flags &= ~1u;
        if (MonsterTierAtLeast(1) && a->timer > 0) {
            *has = 1;
            *tx = a->x;
            *ty = a->y;
            if (CanityRules256Active() && (a->flags & LIGHT_LOCAL_SWEEP))
                LightSweepWaypoint(a,index,tx,ty);
        }
    }
    /* 2.56 phase 6: orb-swallow 3.0s pause. */
    if (CanityRules256Active() && a->phase == 6) {
        a->aux -= dt;
        if (a->aux <= 0.0f) a->phase = 0;
        return 1;
    }
    /* 7.3 III-tier Light-Eater: 4-cell flashlight exposure 2s -> 1s warn -> -35% dim 2.5s (18s cd). */
    if (CanityRules256Active() && MonsterTierAtLeast(2) && !MonsterTierAtLeast(3)) {
        if (a->phase == 4) {
            if (!real || source != 1 || !flashlightOn || Dist2(actor->x, actor->y, posX, posY) > 16.0f) {
                a->phase = 0; a->aux = 0;
                Pred256SetAction(EVO_LIGHT + index, PRED_ACT_CHASE, 0.5f);
                return 0;
            }
            a->aux -= dt;
            a->signal = fmaxf(0.15f, a->aux);
            if (a->aux <= 0.0f) {
                Pred256TriggerLightDim(2.5f);
                a->phase = 0;
                a->cooldown = 18.0f;
                Pred256SetAction(EVO_LIGHT + index, PRED_ACT_ATTACK, 0.6f);
                AudioPlayWorld(SFX_HUM, actor->x, actor->y, 0.7f, 12.0f, 3);
            }
            return 1;
        }
        if (real && source == 1 && flashlightOn && a->cooldown <= 0.0f &&
            Dist2(actor->x, actor->y, posX, posY) <= 16.0f) {
            a->aux += dt;
            if (a->aux >= 2.0f) {
                a->phase = 4;
                a->aux = 1.0f;
                a->signal = 1.0f;
                Pred256SetAction(EVO_LIGHT + index, PRED_ACT_WINDUP, 1.0f);
                AudioPlayWorld(SFX_GLASS, actor->x, actor->y, 0.55f, 12.0f, 2);
                return 1;
            }
        } else {
            a->aux = 0.0f;
        }
        return 0;
    }
    if (!MonsterTierAtLeast(3))
        return 0;
    /* 7.3 IV-tier Eclipse (2.56): 5-cell radius, 2s warn -> 6s local dark (35s cd); retains dim cancel & orb swallow. */
    if (CanityRules256Active()) {
        if (a->phase == 5) {
            if(!real || Pred256EclipseActive()) {
                a->phase=0; a->aux=0; a->signal=0;
                EvolutionRelease(EVO_LIGHT+index);
                return 0;
            }
            if (!EvolutionPermit(EVO_LIGHT + index, actor->x, actor->y, 2.2f)) {
                a->phase = 0; a->aux = 0;
                return 0;
            }
            a->aux -= dt;
            a->signal = fmaxf(0.2f, a->aux * 0.5f);
            if (a->aux <= 0.0f) {
                Pred256TriggerEclipse(actor->x, actor->y, 6.0f);
                a->phase = 0;
                a->cooldown = 35.0f;
                EvolutionRelease(EVO_LIGHT + index);
                Pred256SetAction(EVO_LIGHT + index, PRED_ACT_ATTACK, 0.8f);
                AudioPlayWorld(SFX_WARDEN, actor->x, actor->y, 0.75f, 16.0f, 3);
            }
            return 1;
        }
        if (real && !Pred256EclipseActive() && a->cooldown <= 0.0f && Dist2(actor->x, actor->y, *tx, *ty) <= 25.0f &&
            EvolutionPermit(EVO_LIGHT + index, actor->x, actor->y, 2.2f)) {
            a->phase = 5;
            a->aux = 2.0f;
            a->signal = 1.0f;
            Pred256SetAction(EVO_LIGHT + index, PRED_ACT_TIER4_SPECIAL, 2.0f);
            AudioPlayWorld(SFX_HUM, actor->x, actor->y, 0.65f, 14.0f, 3);
            return 1;
        }
        return 0;
    }
    if (a->phase && !EvolutionPermit(EVO_LIGHT + index, actor->x, actor->y, 2.7f)) {
        a->phase = 0;
        a->aux = 0;
        a->cooldown = 14;
        return 0;
    }
    if (a->phase == 1) {
        if (!real) {
            a->phase = 0;
            a->aux = 0;
            a->cooldown = 14;
            EvolutionRelease(EVO_LIGHT + index);
            return 0;
        }
        a->aimX = *tx;
        a->aimY = *ty;
        a->signal = fmaxf(a->signal, .12f);
        a->aux -= dt;
        if (a->aux > 0)
            return 1;
        float dx = a->aimX - actor->x, dy = a->aimY - actor->y, len = sqrtf(dx * dx + dy * dy);
        a->aimX = len > .01f ? dx / len : 0;
        a->aimY = len > .01f ? dy / len : 0;
        a->aux = 1.8f;
        a->phase = 2;
    }
    if (a->phase == 2) {
        float step = fminf(a->aux, 4 * dt), x = actor->x + a->aimX * step,
              y = actor->y + a->aimY * step;
        if (Blocked(x, y) || !HasLOS(actor->x, actor->y, x, y))
            a->aux = 0;
        else {
            actor->x = x;
            actor->y = y;
            a->aux -= step;
        }
        if (a->aux <= 0) {
            a->phase = 3;
            a->aux = .8f;
            a->cooldown = 14;
        }
        return 2;
    }
    if (a->phase == 3) {
        a->aux -= dt;
        if (a->aux <= 0) {
            a->phase = 0;
            EvolutionRelease(EVO_LIGHT + index);
        }
        return 1;
    }
    if (real && !(a->flags & 1u) && a->cooldown <= 0) {
        a->aux += dt;
        if (a->aux >= 1.8f && Dist2(actor->x, actor->y, *tx, *ty) <= 36 &&
            EvolutionPermit(EVO_LIGHT + index, actor->x, actor->y, 2.7f)) {
            a->flags |= 1u;
            a->phase = 1;
            a->aux = .6f;
            a->signal = a->aux;
            AudioPlayWorld(SFX_GLASS, actor->x, actor->y, .7f, 14, 3);
            return 1;
        }
    }
    return 0;
}
