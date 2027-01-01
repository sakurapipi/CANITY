#include "airlock.h"
#include "system_256.h"
#include "common.h"
#include "predatory_256.h"
#include "config_256.h"
#include "tactical_256.h"
#include "monster_evolution.h"
#include "tactical_tools.h"
#include "control_effect.h"
#include "world_api.h"
#include "player_api.h"
#include "entity.h"
#include "mimic.h"
#include "audio.h"
#include "lang.h"
#include "wallet.h"
#include "run_stats.h"

/* ================================================================== */
/* 7.1 Generic four-tier multipliers                                  */
/* ================================================================== */
static int ClampTier(int tier) { return tier < 0 ? 0 : tier > 3 ? 3 : tier; }

float Pred256TierSpeedMul(int tier) {
    static const float v[4] = { 1.00f, 1.02f, 1.05f, 1.08f };
    return CanityRules256Active() ? v[ClampTier(tier)] : 1.00f;
}
float Pred256TierSenseMul(int tier) {
    static const float v[4] = { 1.00f, 1.05f, 1.10f, 1.15f };
    return CanityRules256Active() ? v[ClampTier(tier)] : 1.00f;
}
float Pred256TierSearchMul(int tier) {
    static const float v[4] = { 1.00f, 1.15f, 1.30f, 1.50f };
    return CanityRules256Active() ? v[ClampTier(tier)] : 1.00f;
}
float Pred256TierDamageMul(int tier) {
    static const float v[4] = { 1.00f, 1.00f, 1.05f, 1.10f };
    return CanityRules256Active() ? v[ClampTier(tier)] : 1.00f;
}

/* ================================================================== */
/* Internal state (pure runtime; never alters SaveBlob ABI)           */
/* ================================================================== */
typedef struct {
    PredActionPhase phase;
    float elapsed;
    float duration;
} ActionSlot;

typedef struct {
    float x, y, ttl;
    unsigned eventId;
    int valid;
} HunterSoundMem;

typedef struct {
    float x, y, ttl;
    int count;
} HunterBaitMem;

typedef struct {
    float x, y, age;
    int valid;
} HunterStepSample;

typedef struct {
    HunterSoundMem mem[2];
    HunterBaitMem bait[4];
    HunterStepSample steps[2];
} HunterBrain256;

typedef struct {
    float resist[PRED_CC_COUNT];
    float decayWindow[PRED_CC_COUNT];
    int   decayHits[PRED_CC_COUNT];
} ControlTrack256;

typedef struct {
    ActionSlot actions[EVO_ACTORS];
    unsigned chaserMask;

    int   activeSpecOwner;
    unsigned activeSpecFlags;
    float activeSpecTtl;
    float specialGlobalCd;
    unsigned encounterLungeMask;
    int   wardenScanning;

    ControlTrack256 cc[EVO_ACTORS];

    HunterBrain256 hunters[MON_HUNTER_MAX];
    float sinceHunterSpawn;
    float catchSpawnHold;

    float lightDimT;
    float eclipseT;
    float eclipseFade;
    float eclipseAge, eclipseRestoreAge;
    float eclipseX, eclipseY;
    int   lightAuditEligible, lightAuditChance, lightAuditSpawned;

    PredWebPatch webs[PRED_WEB_MAX];
    float webSlowTimer;
    PredSpiderNest nest;
    PredSpiderCeiling ceiling;

    PredCollectorStash stash;
    float trailX[PRED_TRAIL_MAX], trailY[PRED_TRAIL_MAX];
    int   trailCount;

    float scavAlert;
    int   scavLastStage;
    float scavHideHoldT;
    float scavIdleHoldT;
    float scavIdleAnchorX, scavIdleAnchorY;
    int   scavIdleAnchorValid;
    int   scavLastSpot;
    float scavSameSpotTimer;
    float scavChaseGraceT;
    int   scavLastQuad;
    float coverTempBroken[HIDESPOT_MAX];

    PredMimicState mimics[MIM_MAX];
} Pred256Runtime;

static Pred256Runtime s_p;

void Pred256ResetFloor(void) {
    memset(&s_p, 0, sizeof s_p);
    s_p.activeSpecOwner = -1;
    s_p.scavLastSpot = -1;
    s_p.scavLastQuad = -1;
    s_p.sinceHunterSpawn = 99.0f;
}

void Pred256ResetRun(void) {
    Pred256ResetFloor();
}

/* ================================================================== */
/* 7.9 Action state machine                                           */
/* ================================================================== */
void Pred256SetAction(int evoId, PredActionPhase phase, float duration) {
    if (evoId < 0 || evoId >= EVO_ACTORS) return;
    ActionSlot* slot = &s_p.actions[evoId];
    /* Continuous locomotion presentations are sampled every actor tick.
       Do not continually rewind their pose; explicit wind-ups/attacks retain
       event semantics, including perfect-counter windows. */
    int looping=phase==PRED_ACT_IDLE || phase==PRED_ACT_BREATHE ||
        phase==PRED_ACT_PATROL || phase==PRED_ACT_CHASE;
    if(slot->phase==phase && looping && slot->duration>0.0f)return;
    if (slot->phase != phase || duration > 0.0f) {
        slot->phase = phase;
        slot->elapsed = 0.0f;
        slot->duration = duration > 0.01f ? duration : 0.5f;
    }
}

PredActionPhase Pred256GetAction(int evoId) {
    if (evoId < 0 || evoId >= EVO_ACTORS) return PRED_ACT_IDLE;
    return s_p.actions[evoId].phase;
}

float Pred256ActionRemaining(int evoId){
    if((unsigned)evoId>=EVO_ACTORS)return 0;
    const ActionSlot *slot=&s_p.actions[evoId];
    return fmaxf(0,slot->duration-slot->elapsed);
}
float Pred256ActionProgress(int evoId) {
    if (evoId < 0 || evoId >= EVO_ACTORS) return 0.0f;
    const ActionSlot* slot = &s_p.actions[evoId];
    if (slot->duration <= 0.001f) return 0.0f;
    float p = slot->elapsed / slot->duration;
    return p < 0.0f ? 0.0f : (p > 1.0f ? 1.0f : p);
}

float Pred256ActionSignal(int evoId) {
    if (evoId < 0 || evoId >= EVO_ACTORS) return 0.0f;
    PredActionPhase ph = s_p.actions[evoId].phase;
    switch (ph) {
    case PRED_ACT_TIER4_SPECIAL: return 1.00f;
    case PRED_ACT_WINDUP:        return 0.85f;
    case PRED_ACT_ATTACK:        return 0.95f;
    case PRED_ACT_STAGGER:       return 0.70f;
    case PRED_ACT_WHIFF:         return 0.50f;
    case PRED_ACT_SENSE:         return 0.45f;
    case PRED_ACT_ALERT:         return 0.55f;
    default:                     return 0.0f;
    }
}

/* ================================================================== */
/* 7.9 Global fairness & conflict arbiter                             */
/* ================================================================== */
static int BitCount(unsigned m) {
    int c = 0;
    while (m) { c += (int)(m & 1u); m >>= 1; }
    return c;
}

int Pred256ChaserCount(void) {
    return BitCount(s_p.chaserMask);
}

int Pred256CanChase(int evoId) {
    if (evoId < 0 || evoId >= EVO_ACTORS) return 0;
    unsigned bit = 1u << evoId;
    if (s_p.chaserMask & bit) return 1;
    return BitCount(s_p.chaserMask) < 3;
}

void Pred256SetChasing(int evoId, int chasing) {
    if (evoId < 0 || evoId >= EVO_ACTORS) return;
    unsigned bit = 1u << evoId;
    if (chasing) {
        if ((s_p.chaserMask & bit) || BitCount(s_p.chaserMask) < 3)
            s_p.chaserMask |= bit;
    } else {
        s_p.chaserMask &= ~bit;
        s_p.encounterLungeMask &= ~bit;
    }
}

int Pred256WardenScanning(void) { return s_p.wardenScanning; }
void Pred256SetWardenScanning(int active) { s_p.wardenScanning = active ? 1 : 0; }

int Pred256CanForceMove(void) {
    if (!CanityRules256Active()) return 1;
    if (s_p.wardenScanning) return 0;
    if (ControlActive()) return 0;
    return 1;
}

int Pred256CanStartCoverGrab(void) {
    if (!CanityRules256Active()) return 1;
    if (s_p.wardenScanning) return 0;
    return 1;
}

int Pred256AcquireSpecial(int evoId, unsigned kindFlags, float duration) {
    if (evoId < 0 || evoId >= EVO_ACTORS) return 0;
    if (s_p.activeSpecOwner == evoId && s_p.activeSpecTtl > 0.0f) return 1;
    /* Conflict checks: never force relocation while Warden scans or web binds. */
    if ((kindFlags & PRED_SPEC_FORCE_MOVE) && !Pred256CanForceMove()) return 0;
    /* An eclipse remains an active IV special even after its casting actor
       can move again; another tier-IV ability must not overwrite its lamps. */
    if ((kindFlags & PRED_SPEC_TIER4) && s_p.eclipseT>0.0f) return 0;
    /* Global IV-tier exclusivity & 3.0s minimum spacing between specials. */
    if (s_p.activeSpecOwner >= 0 && s_p.activeSpecTtl > 0.0f) return 0;
    if (s_p.specialGlobalCd > 0.0f) return 0;
    /* At most one lunge/ambush burst per actor per encounter. */
    if ((kindFlags & PRED_SPEC_LUNGE) && (s_p.encounterLungeMask & (1u << evoId))) return 0;

    s_p.activeSpecOwner = evoId;
    s_p.activeSpecFlags = kindFlags;
    s_p.activeSpecTtl = fmaxf(0.1f, fminf(8.0f, duration));
    if (kindFlags & PRED_SPEC_LUNGE) s_p.encounterLungeMask |= (1u << evoId);
    return 1;
}

void Pred256ReleaseSpecial(int evoId) {
    if (s_p.activeSpecOwner == evoId) {
        s_p.activeSpecOwner = -1;
        s_p.activeSpecFlags = 0u;
        s_p.activeSpecTtl = 0.0f;
        if (s_p.specialGlobalCd < 3.0f) s_p.specialGlobalCd = 3.0f;
    }
}

void Pred256ReleaseOwner(int evoId) {
    if (evoId < 0 || evoId >= EVO_ACTORS) return;
    Pred256ReleaseSpecial(evoId);
    s_p.chaserMask &= ~(1u << evoId);
    if (evoId == EVO_WARDEN) s_p.wardenScanning = 0;
}

int Pred256SpecialActiveOwner(void) { return s_p.activeSpecTtl > 0.0f ? s_p.activeSpecOwner : -1; }
float Pred256SpecialCooldownLeft(void) { return s_p.specialGlobalCd; }

float Pred256ControlScale(int evoId, int ccKind) {
    if (evoId < 0 || evoId >= EVO_ACTORS || ccKind < 0 || ccKind >= PRED_CC_COUNT) return 1.0f;
    const ControlTrack256* ct = &s_p.cc[evoId];
    if (ct->resist[ccKind] > 0.0f) return 0.0f;
    static const float scale[4] = { 1.00f, 0.60f, 0.30f, 0.00f };
    int h = ct->decayHits[ccKind];
    if (h < 0) h = 0;
    if (h > 3) h = 3;
    return scale[h];
}

void Pred256ControlRecord(int evoId, int ccKind, float duration) {
    if (evoId < 0 || evoId >= EVO_ACTORS || ccKind < 0 || ccKind >= PRED_CC_COUNT) return;
    ControlTrack256* ct = &s_p.cc[evoId];
    if (ct->decayHits[ccKind] < 3) ct->decayHits[ccKind]++;
    ct->decayWindow[ccKind] = 12.0f;
    ct->resist[ccKind] = fmaxf(ct->resist[ccKind], (duration > 0.0f ? duration : 0.0f) + 1.5f);
}

int Pred256ControlResisted(int evoId, int ccKind) {
    if (evoId < 0 || evoId >= EVO_ACTORS || ccKind < 0 || ccKind >= PRED_CC_COUNT) return 0;
    return s_p.cc[evoId].resist[ccKind] > 0.0f || s_p.cc[evoId].decayHits[ccKind] >= 3;
}

/* ================================================================== */
/* 7.2 Hunter memory, bait decay & reinforcement throttle             */
/* ================================================================== */
void Pred256HunterForgetSound(int index) {
    if ((unsigned)index < MON_HUNTER_MAX) memset(&s_p.hunters[index],0,sizeof s_p.hunters[index]);
}
void Pred256HunterRememberSound(int hunterIdx, float x, float y, int isFootstep, int isBait, unsigned eventId) {
    if (hunterIdx < 0 || hunterIdx >= MON_HUNTER_MAX) return;
    HunterBrain256* hb = &s_p.hunters[hunterIdx];

    /* Keep 2 distinct sound locations (distance >= 2 cells), TTL 8s. */
    if (!hb->mem[0].valid || Dist2(hb->mem[0].x, hb->mem[0].y, x, y) >= 4.0f) {
        hb->mem[1] = hb->mem[0];
    }
    hb->mem[0] = (HunterSoundMem){ x, y, 8.0f, eventId, 1 };

    /* III-tier repeated bait tracking within 2-cell radius over 15s. */
    if (isBait) {
        int slot = -1, empty = -1;
        for (int i = 0; i < 4; i++) {
            if (hb->bait[i].ttl > 0.0f && Dist2(hb->bait[i].x, hb->bait[i].y, x, y) <= 4.0f) {
                slot = i;
                break;
            }
            if (hb->bait[i].ttl <= 0.0f && empty < 0) empty = i;
        }
        if (slot < 0) slot = empty >= 0 ? empty : 0;
        if (hb->bait[slot].ttl <= 0.0f) {
            hb->bait[slot] = (HunterBaitMem){ x, y, 15.0f, 1 };
        } else {
            hb->bait[slot].x = x;
            hb->bait[slot].y = y;
            hb->bait[slot].ttl = 15.0f;
            if (hb->bait[slot].count < 8) hb->bait[slot].count++;
        }
    }

    /* III-tier sequential footstep samples (for max 2-cell linear extrapolation). */
    if (isFootstep) {
        hb->steps[1] = hb->steps[0];
        hb->steps[0] = (HunterStepSample){ x, y, 0.0f, 1 };
    }
}

int Pred256HunterPopOldSound(int hunterIdx, float* outX, float* outY) {
    if (hunterIdx < 0 || hunterIdx >= MON_HUNTER_MAX) return 0;
    HunterBrain256* hb = &s_p.hunters[hunterIdx];
    if (!hb->mem[1].valid || hb->mem[1].ttl <= 0.0f) return 0;
    if (outX) *outX = hb->mem[1].x;
    if (outY) *outY = hb->mem[1].y;
    hb->mem[1].valid = 0;
    hb->mem[1].ttl = 0.0f;
    return 1;
}

float Pred256HunterBaitWeight(int hunterIdx, float x, float y) {
    if (hunterIdx < 0 || hunterIdx >= MON_HUNTER_MAX) return 1.0f;
    const HunterBrain256* hb = &s_p.hunters[hunterIdx];
    static const float weights[4] = { 1.00f, 0.75f, 0.45f, 0.35f };
    for (int i = 0; i < 4; i++) {
        if (hb->bait[i].ttl > 0.0f && Dist2(hb->bait[i].x, hb->bait[i].y, x, y) <= 4.0f) {
            int c = hb->bait[i].count;
            if (c < 0) c = 0;
            if (c > 3) c = 3;
            return weights[c];
        }
    }
    return 1.0f;
}

int Pred256HunterExtrapolate(int hunterIdx, float* outX, float* outY) {
    if (hunterIdx < 0 || hunterIdx >= MON_HUNTER_MAX) return 0;
    const HunterBrain256* hb = &s_p.hunters[hunterIdx];
    if (!hb->steps[0].valid || !hb->steps[1].valid) return 0;
    if (hb->steps[0].age > 3.0f || hb->steps[1].age > 4.5f ||
        hb->steps[1].age-hb->steps[0].age>2.0f) return 0;
    float dx = hb->steps[0].x - hb->steps[1].x;
    float dy = hb->steps[0].y - hb->steps[1].y;
    float len = hypotf(dx, dy);
    if (len < 0.25f || len > 5.0f) return 0;
    dx /= len; dy /= len;
    /* Extrapolate up to 2.0 cells along the last heard footstep vector without cutting walls. */
    float bestX = hb->steps[0].x, bestY = hb->steps[0].y;
    int ok = 0;
    for (int step = 4; step >= 1; step--) {
        float dist = 0.5f * (float)step; /* 2.0, 1.5, 1.0, 0.5 */
        float nx = hb->steps[0].x + dx * dist;
        float ny = hb->steps[0].y + dy * dist;
        if (nx > 1.0f && ny > 1.0f && nx < MAP_WIDTH - 1.0f && ny < MAP_HEIGHT - 1.0f &&
            !Blocked(nx, ny) && HasLOS(hb->steps[0].x, hb->steps[0].y, nx, ny)) {
            bestX = nx; bestY = ny; ok = 1; break;
        }
    }
    if (!ok) return 0;
    if (outX) *outX = bestX;
    if (outY) *outY = bestY;
    return 1;
}

void Pred256NoteHunterSpawn(void) { s_p.sinceHunterSpawn = 0.0f; }
void Pred256NotePlayerCaught(void) { s_p.catchSpawnHold = 5.0f; }

int Pred256HunterSpawnAllowed(int currentSpawned, int floor, int tier) {
    if (!CanityRules256Active()) return 1;
    if (floor <= 1) return 0;
    if (s_p.catchSpawnHold > 0.0f) return 0;
    if (currentSpawned == 2) {
        /* Third hunter: F4 minimum at normal risk, F3 earliest at high risk (tier >= 2). */
        int minFloor = (tier >= 2) ? 3 : 4;
        if (floor < minFloor) return 0;
        if (s_p.sinceHunterSpawn < 18.0f) return 0;
    }
    return 1;
}

int Pred256HunterRelayBlocked(float x, float y) {
    return TacticalNoiseMul(x, y) < 0.99f;
}

/* ================================================================== */
/* 7.3 Light Beast dim (-35% flashlight) & eclipse (6s local dark)    */
/* ================================================================== */
void Pred256TriggerLightDim(float duration) {
    if (duration > s_p.lightDimT) s_p.lightDimT = duration;
}
void Pred256CancelLightDim(void) { s_p.lightDimT = 0.0f; }
float Pred256LightDimFactor(void) {
    return (CanityRules256Active() && s_p.lightDimT > 0.0f) ? 0.65f : 1.00f;
}

void Pred256TriggerEclipse(float x, float y, float duration) {
    if(!(duration>0.0f) || s_p.eclipseT>0.0f)return;
    s_p.eclipseX = x;
    s_p.eclipseY = y;
    s_p.eclipseT = duration;
    s_p.eclipseAge=0;
    s_p.eclipseRestoreAge=0;
    s_p.eclipseFade=0;
}
int Pred256EclipseActive(void) { return s_p.eclipseT > 0.0f; }
float Pred256EclipseRemaining(void) { return s_p.eclipseT; }
void Pred256ShortenEclipse(float seconds) {
    if (seconds > 0.0f && s_p.eclipseT > 0.0f) {
        s_p.eclipseT = fmaxf(0.0f, s_p.eclipseT - seconds);
        if(s_p.eclipseT<=0)s_p.specialGlobalCd=fmaxf(3,s_p.specialGlobalCd);
    }
}
/* Stable near-to-far extinction: fixture identity breaks equal-distance
       ties without gameplay RNG. Restoration is the same staggered sequence,
       leaving player light, flares, switches and naturally failed fittings
       unchanged. A shortened effect only relights lamps already darkened. */
float Pred256EclipseLampMul(float x,float y,unsigned stableId) {
    if(!CanityRules256Active() || (s_p.eclipseT<=0 && s_p.eclipseRestoreAge>=1.6f))return 1;
    float d2=Dist2(x,y,s_p.eclipseX,s_p.eclipseY);
    if(d2>25 || s_p.eclipseAge<=0)return 1;
    float rank=fminf(1.0f,sqrtf(d2)/5.0f);
    float start=rank*1.05f + (float)(stableId&255u)*(.23f/255.0f);
    float blackout=fminf(1,fmaxf(0,(s_p.eclipseAge-start)/.18f));
    float restored=s_p.eclipseT>0 ? 0 :
        fminf(1,fmaxf(0,(s_p.eclipseRestoreAge-start)/.18f));
    return 1-blackout*(1-restored);
}
float Pred256EclipseAmbientMul(float x, float y) {
    if (!CanityRules256Active() || s_p.eclipseFade <= 0.001f) return 1.0f;
    float d2 = Dist2(x, y, s_p.eclipseX, s_p.eclipseY);
    if (d2 > 25.0f) return 1.0f; /* 5-cell local radius */
    float falloff = 1.0f - sqrtf(d2) / 5.0f;
    float dark = 1.0f - 0.80f * s_p.eclipseFade * (0.4f + 0.6f * falloff);
    return dark < 0.18f ? 0.18f : dark;
}
void Pred256LightRecordSpawnAudit(int eligible, int chancePct, int spawned) {
    s_p.lightAuditEligible = eligible;
    s_p.lightAuditChance = chancePct;
    s_p.lightAuditSpawned = spawned;
}

/* ================================================================== */
/* 7.4 Spider webs (2x20s / 35% slow 2.5s), ceiling ambush & nest     */
/* ================================================================== */
int Pred256CellSafeForHazard(float x, float y) {
    int cx = (int)x, cy = (int)y;
    if (cx < 1 || cy < 1 || cx >= MAP_WIDTH - 1 || cy >= MAP_HEIGHT - 1) return 0;
    if (worldMap[cy][cx] || Blocked(x, y)) return 0;
    for(int i=0;i<grid257.count;i++)
        if(Dist2(x,y,grid257.panel[i].x,grid257.panel[i].y)<2.25f)return 0;
    /* Never permanently seal exit, breaker or required fuse crates. */
    if (Dist2(x, y, exitX, exitY) < 2.25f) return 0;
    if (breaker.active && Dist2(x, y, breaker.x, breaker.y) < 2.25f) return 0;
    for (int i = 0; i < containerCount; i++) {
        if (containers[i].active && !containers[i].searched && containers[i].content == 1 &&
            Dist2(x, y, containers[i].x, containers[i].y) < 1.5f)
            return 0;
    }
    /* Avoid blocking single-cell 1-way choke bottlenecks (require >=2 open orthogonal exits). */
    int openN = 0;
    if (!worldMap[cy][cx + 1]) openN++;
    if (!worldMap[cy][cx - 1]) openN++;
    if (!worldMap[cy + 1][cx]) openN++;
    if (!worldMap[cy - 1][cx]) openN++;
    return openN >= 2;
}

int Pred256PlaceWebPatch(float x, float y, float radius, float ttl, int fromNest) {
    if (!Pred256CellSafeForHazard(x, y)) return 0;
    if (Tact256WebForbiddenAt(x, y)) return 0; /* 8.2 Solvent 6s local web-ban */
    int maxAllowed = fromNest ? 4 : 2;
    int current = 0, oldest = -1;
    for (int i = 0; i < PRED_WEB_MAX; i++) {
        if (s_p.webs[i].ttl > 0.0f && s_p.webs[i].fromNest == fromNest) {
            current++;
            if (oldest < 0 || s_p.webs[i].ttl < s_p.webs[oldest].ttl) oldest = i;
        }
    }
    int slot = -1;
    if (current >= maxAllowed) {
        slot = oldest;
    } else {
        for (int i = 0; i < PRED_WEB_MAX; i++)
            if (s_p.webs[i].ttl <= 0.0f) { slot = i; break; }
        if (slot < 0) slot = oldest >= 0 ? oldest : 0;
    }
    s_p.webs[slot] = (PredWebPatch){ x, y, radius, ttl, fromNest };
    return 1;
}

float Pred256WebSlowMul(float x, float y) {
    if (!CanityRules256Active()) return 1.0f;
    for (int i = 0; i < PRED_WEB_MAX; i++) {
        const PredWebPatch* w = &s_p.webs[i];
        if (w->ttl > 0.0f && Dist2(x, y, w->x, w->y) <= w->radius * w->radius) {
            s_p.webSlowTimer = 2.5f;
            if (w->fromNest && s_p.nest.active) {
                s_p.nest.alerted = 1;
                s_p.nest.alertX = x;
                s_p.nest.alertY = y;
            }
            return 0.65f; /* -35% movement speed */
        }
    }
    return s_p.webSlowTimer > 0.0f ? 0.65f : 1.0f;
}

int Pred256ClearWebs(float x, float y, float radius) {
    int cleared = 0;
    float r2 = radius * radius;
    for (int i = 0; i < PRED_WEB_MAX; i++) {
        if (s_p.webs[i].ttl > 0.0f && Dist2(x, y, s_p.webs[i].x, s_p.webs[i].y) <= r2 &&
            HasLOS(x, y, s_p.webs[i].x, s_p.webs[i].y)) {
            s_p.webs[i].ttl = 0.0f;
            cleared++;
        }
    }
    if (s_p.ceiling.active && Dist2(x,y,s_p.ceiling.x,s_p.ceiling.y)<=r2 &&
        HasLOS(x,y,s_p.ceiling.x,s_p.ceiling.y)) {
        s_p.ceiling.active = 0;
        s_p.ceiling.phase = 0;
        s_p.ceiling.cooldown=fmaxf(25,s_p.ceiling.cooldown);
        Pred256ReleaseSpecial(EVO_SPIDER);
        Pred256SetAction(EVO_SPIDER,PRED_ACT_STAGGER,.6f);
        cleared++;
    }
    return cleared;
}

int Pred256WebPatchCount(void) {
    int n = 0;
    for (int i = 0; i < PRED_WEB_MAX; i++) if (s_p.webs[i].ttl > 0.0f) n++;
    return n;
}
const PredWebPatch* Pred256WebPatchAt(int idx) {
    return (idx >= 0 && idx < PRED_WEB_MAX) ? &s_p.webs[idx] : NULL;
}

void Pred256NotifyWebVibration(float x, float y) {
    if (!s_p.nest.active) return;
    if (Dist2(x, y, s_p.nest.x, s_p.nest.y) <= 3.5f * 3.5f) {
        s_p.nest.alerted = 1;
        s_p.nest.alertX = x;
        s_p.nest.alertY = y;
        return;
    }
    for (int i = 0; i < PRED_WEB_MAX; i++) {
        if (s_p.webs[i].ttl > 0.0f && s_p.webs[i].fromNest &&
            Dist2(x, y, s_p.webs[i].x, s_p.webs[i].y) <= (s_p.webs[i].radius + 0.8f) * (s_p.webs[i].radius + 0.8f)) {
            s_p.nest.alerted = 1;
            s_p.nest.alertX = x;
            s_p.nest.alertY = y;
            return;
        }
    }
}

int Pred256SpiderTakeNestAlert(float* outX, float* outY) {
    if (!s_p.nest.active || !s_p.nest.alerted) return 0;
    if (outX) *outX = s_p.nest.alertX;
    if (outY) *outY = s_p.nest.alertY;
    s_p.nest.alerted = 0;
    return 1;
}

PredSpiderNest* Pred256SpiderNestState(void) { return &s_p.nest; }
PredSpiderCeiling* Pred256SpiderCeilingState(void) { return &s_p.ceiling; }

/* ================================================================== */
/* 7.5 Collector stash (80% recovery) & metallic trail                */
/* ================================================================== */
void Pred256CollectorRecordTrail(float x, float y) {
    if (s_p.trailCount > 0 && Dist2(s_p.trailX[s_p.trailCount - 1], s_p.trailY[s_p.trailCount - 1], x, y) < 1.5f)
        return;
    if (s_p.trailCount < PRED_TRAIL_MAX) {
        s_p.trailX[s_p.trailCount] = x;
        s_p.trailY[s_p.trailCount] = y;
        s_p.trailCount++;
    }
}
int Pred256CollectorTrailCount(void) { return s_p.trailCount; }
void Pred256CollectorTrailAt(int idx, float* x, float* y) {
    if (idx < 0 || idx >= s_p.trailCount) return;
    if (x) *x = s_p.trailX[idx];
    if (y) *y = s_p.trailY[idx];
}

int Pred256CollectorPlaceStash(float x, float y, int amount) {
    if (amount <= 0) return 0;
    s_p.stash = (PredCollectorStash){ 1, x, y, amount, 0 };
    return 1;
}

int Pred256CollectorTryClaimStash(float px, float py, int* outRecovered) {
    if (outRecovered) *outRecovered = 0;
    if (!s_p.stash.active || s_p.stash.collected || s_p.stash.amount <= 0) return 0;
    if (Dist2(px, py, s_p.stash.x, s_p.stash.y) > 1.44f || !HasLOS(px, py, s_p.stash.x, s_p.stash.y))
        return 0;
    /* Stash recovers 80% of remaining stolen gold exactly once; never double-settles. */
    int rec = (int)(((long long)s_p.stash.amount * 80 + 50) / 100);
    if (rec < 1) rec = 1;
    s_p.stash.collected = 1;
    s_p.stash.active = 0;
    s_p.stash.amount = 0;
    WalletAddRun(rec);
    if (outRecovered) *outRecovered = rec;
    PlaySfx(SFX_PICKUP, 0.85f);
    return 1;
}

const PredCollectorStash* Pred256CollectorStashState(void) { return &s_p.stash; }

/* ================================================================== */
/* 7.6 Scavenger 0-100 alert & 60s temporary cover break              */
/* ================================================================== */
static void ClampAlert(void) {
    if (s_p.scavAlert < 0.0f) s_p.scavAlert = 0.0f;
    if (s_p.scavAlert > 100.0f) s_p.scavAlert = 100.0f;
}

float Pred256ScavAlert(void) { return s_p.scavAlert; }

int Pred256ScavAlertStage(void) {
    float scale=Sys256EndlessHasAnomaly(END_ANOM_HUNT_NIGHT)?.85f:1.f;
    if (s_p.scavAlert >= 100.0f*scale) return 3;
    if (s_p.scavAlert >= 80.0f*scale)  return 2;
    if (s_p.scavAlert >= 60.0f*scale)  return 1;
    return 0;
}

void Pred256ScavNotifyHideEnter(int hideSpot) {
    if (!CanityRules256Active() || hideSpot < 0) return;
    if (s_p.scavChaseGraceT > 0.0f) {
        /* Entering cover immediately after escaping a real chase gets grace. */
        s_p.scavLastSpot = hideSpot;
        s_p.scavSameSpotTimer = 15.0f;
        return;
    }
    if (hideSpot == s_p.scavLastSpot && s_p.scavSameSpotTimer > 0.0f) {
        float add = Tact256TraceSuppressRemaining() > 0.0f ? 6.0f : 15.0f; /* 8.2: -60% new traces */
        s_p.scavAlert += add;
        ClampAlert();
    }
    s_p.scavLastSpot = hideSpot;
    s_p.scavSameSpotTimer = 15.0f;
    s_p.scavHideHoldT = 0.0f;
}

void Pred256ScavNotifyCrate(void)  { s_p.scavAlert -= 10.0f; ClampAlert(); s_p.scavIdleHoldT = 0.0f; }
void Pred256ScavNotifyFuse(void)   { s_p.scavAlert -= 20.0f; ClampAlert(); s_p.scavIdleHoldT = 0.0f; }
void Pred256ScavNotifyEscape(void) { s_p.scavAlert -= 15.0f; ClampAlert(); s_p.scavChaseGraceT = 12.0f; }
void Pred256ScavResetAlertAfterHunt(void) {
    s_p.scavAlert = 0.0f;
    s_p.scavLastStage = 0;
    s_p.scavHideHoldT = 0.0f;
    s_p.scavIdleHoldT = 0.0f;
}
void Pred256ScavSetAlertForTest(float value) { s_p.scavAlert = value; ClampAlert(); }

void Pred256ScavTickAlert(float dt, int inHide, int hideSpot, float px, float py,
                          int pausedOrLocked, int chased) {
    if (!CanityRules256Active() || !(dt > 0.0f) || !isfinite(dt)) return;
    if (pausedOrLocked) return;

    if (chased) s_p.scavChaseGraceT = 12.0f;
    else if (s_p.scavChaseGraceT > 0.0f) s_p.scavChaseGraceT = fmaxf(0.0f, s_p.scavChaseGraceT - dt);

    if (s_p.scavSameSpotTimer > 0.0f)
        s_p.scavSameSpotTimer = fmaxf(0.0f, s_p.scavSameSpotTimer - dt);

    /* Entering a new map region reduces alert by 5 once per quadrant/region change. */
    int qx = (int)(px / 9.0f), qy = (int)(py / 9.0f);
    int quad = qy * 8 + qx;
    if (s_p.scavLastQuad >= 0 && quad != s_p.scavLastQuad) {
        s_p.scavAlert -= 5.0f;
        ClampAlert();
        s_p.scavIdleHoldT = 0.0f;
    }
    s_p.scavLastQuad = quad;

    if (inHide) {
        /* Mutually exclusive with idle-in-place: never double count. */
        s_p.scavIdleHoldT = 0.0f;
        if (s_p.scavChaseGraceT <= 0.0f) {
            s_p.scavHideHoldT += dt;
            if (s_p.scavHideHoldT > 20.0f) {
                float over = fminf(dt, s_p.scavHideHoldT - 20.0f);
                s_p.scavAlert += 1.0f * over;
                ClampAlert();
            }
        }
        (void)hideSpot;
    } else {
        s_p.scavHideHoldT = 0.0f;
        if (!s_p.scavIdleAnchorValid || Dist2(px, py, s_p.scavIdleAnchorX, s_p.scavIdleAnchorY) > 6.25f) {
            s_p.scavIdleAnchorX = px;
            s_p.scavIdleAnchorY = py;
            s_p.scavIdleAnchorValid = 1;
            s_p.scavIdleHoldT = 0.0f;
        } else if (s_p.scavChaseGraceT <= 0.0f) {
            s_p.scavIdleHoldT += dt;
            if (s_p.scavIdleHoldT > 20.0f) {
                float over = fminf(dt, s_p.scavIdleHoldT - 20.0f);
                s_p.scavAlert += 0.6f * over;
                ClampAlert();
            }
        }
    }

    int stage = Pred256ScavAlertStage();
    if (stage > s_p.scavLastStage) {
        if (stage == 1) AudioPlayWorld(SFX_METAL_SCRAPE, px, py, 0.35f, 16.0f, 1);
        else if (stage == 2) AudioPlayWorld(SFX_SCAV_STEP, px, py, 0.55f, 16.0f, 2);
    }
    s_p.scavLastStage = stage;
}

void Pred256CoverSetTempBroken(int spot, float seconds) {
    if (spot < 0 || spot >= HIDESPOT_MAX) return;
    s_p.coverTempBroken[spot] = seconds > 0.0f ? seconds : 0.0f;
}

float Pred256CoverTempBrokenLeft(int spot) {
    if (spot < 0 || spot >= HIDESPOT_MAX) return 0.0f;
    return s_p.coverTempBroken[spot];
}

int Pred256CanBreakCover(int spot) {
    if (spot < 0 || spot >= hideSpotCount || !hideSpots[spot].active) return 0;
    /* Never break the last intact legal hide spot on the floor. */
    int intact = 0;
    for (int i = 0; i < hideSpotCount; i++)
        if (hideSpots[i].active && !hideSpots[i].broken) intact++;
    return intact > 1;
}

/* ================================================================== */
/* 7.7 Warden 12s block with guaranteed 3s real pass window           */
/* ================================================================== */
int Pred256WardenInPassWindow(float blockRemaining, float blockTotal) {
    if (!CanityRules256Active()) return 0;
    if (blockTotal <= 0.0f || blockRemaining <= 0.0f) return 0;
    /* Within a 12s blockade, [3.0s .. 6.0s] remaining is the guaranteed 3s opening. */
    return blockRemaining >= 3.0f && blockRemaining <= 6.0f;
}

/* ================================================================== */
/* 7.8 Mimic IV migration state                                       */
/* ================================================================== */
PredMimicState* Pred256MimicState(int idx) {
    if (idx < 0 || idx >= MIM_MAX) return NULL;
    return &s_p.mimics[idx];
}

/* ================================================================== */
/* Per-frame tick (called from EvolutionTick during active gameplay)  */
/* ================================================================== */
void Pred256Tick(float dt) {
    if (!(dt > 0.0f) || !isfinite(dt)) return;

    for (int i = 0; i < EVO_ACTORS; i++)
        s_p.actions[i].elapsed += dt;

    if (s_p.activeSpecTtl > 0.0f) {
        s_p.activeSpecTtl -= dt;
        if (s_p.activeSpecTtl <= 0.0f) {
            s_p.activeSpecOwner = -1;
            s_p.activeSpecFlags = 0u;
            s_p.activeSpecTtl = 0.0f;
            if (s_p.specialGlobalCd < 3.0f) s_p.specialGlobalCd = 3.0f;
        }
    }
    if (s_p.specialGlobalCd > 0.0f)
        s_p.specialGlobalCd = fmaxf(0.0f, s_p.specialGlobalCd - dt);

    for (int i = 0; i < EVO_ACTORS; i++) {
        for (int k = 0; k < PRED_CC_COUNT; k++) {
            if (s_p.cc[i].resist[k] > 0.0f)
                s_p.cc[i].resist[k] = fmaxf(0.0f, s_p.cc[i].resist[k] - dt);
            if (s_p.cc[i].decayWindow[k] > 0.0f) {
                s_p.cc[i].decayWindow[k] -= dt;
                if (s_p.cc[i].decayWindow[k] <= 0.0f) {
                    s_p.cc[i].decayWindow[k] = 0.0f;
                    s_p.cc[i].decayHits[k] = 0;
                }
            }
        }
    }

    s_p.sinceHunterSpawn += dt;
    if (s_p.catchSpawnHold > 0.0f) s_p.catchSpawnHold = fmaxf(0.0f, s_p.catchSpawnHold - dt);

    for (int h = 0; h < MON_HUNTER_MAX; h++) {
        HunterBrain256* hb = &s_p.hunters[h];
        for (int m = 0; m < 2; m++) {
            if (hb->mem[m].valid) {
                hb->mem[m].ttl -= dt;
                if (hb->mem[m].ttl <= 0.0f) { hb->mem[m].valid = 0; hb->mem[m].ttl = 0.0f; }
            }
            if (hb->steps[m].valid) {
                hb->steps[m].age += dt;
                if (hb->steps[m].age > 5.0f) hb->steps[m].valid = 0;
            }
        }
        for (int b = 0; b < 4; b++) {
            if (hb->bait[b].ttl > 0.0f) {
                hb->bait[b].ttl -= dt;
                if (hb->bait[b].ttl <= 0.0f) { hb->bait[b].ttl = 0.0f; hb->bait[b].count = 0; }
            }
        }
    }

    if (s_p.lightDimT > 0.0f) s_p.lightDimT = fmaxf(0.0f, s_p.lightDimT - dt);
    if (s_p.eclipseT > 0.0f) {
        s_p.eclipseAge+=fminf(dt,s_p.eclipseT);
        s_p.eclipseT=fmaxf(0,s_p.eclipseT-dt);
        s_p.eclipseFade=fminf(1,s_p.eclipseFade+dt*1.2f);
        if(s_p.eclipseT<=0)s_p.specialGlobalCd=fmaxf(3,s_p.specialGlobalCd);
    } else if (s_p.eclipseAge>0 && s_p.eclipseRestoreAge<1.6f) {
        s_p.eclipseRestoreAge=fminf(1.6f,s_p.eclipseRestoreAge+dt);
        s_p.eclipseFade=fmaxf(0,s_p.eclipseFade-dt*.75f);
        if(s_p.eclipseRestoreAge>=1.6f)s_p.eclipseFade=0;
    }

    for (int i = 0; i < PRED_WEB_MAX; i++) {
        if (s_p.webs[i].ttl > 0.0f) s_p.webs[i].ttl = fmaxf(0.0f, s_p.webs[i].ttl - dt);
    }
    if (s_p.webSlowTimer > 0.0f) s_p.webSlowTimer = fmaxf(0.0f, s_p.webSlowTimer - dt);
    if (s_p.nest.cooldown > 0.0f) s_p.nest.cooldown = fmaxf(0.0f, s_p.nest.cooldown - dt);
    if (s_p.nest.active) {
        s_p.nest.ttl -= dt;
        if (s_p.nest.ttl <= 0.0f) {
            s_p.nest.active = 0;
            s_p.nest.cooldown = 45.0f;
            for (int i = 0; i < PRED_WEB_MAX; i++)
                if (s_p.webs[i].fromNest) s_p.webs[i].ttl = 0.0f;
        }
    }
    if (s_p.ceiling.cooldown > 0.0f) s_p.ceiling.cooldown = fmaxf(0.0f, s_p.ceiling.cooldown - dt);

    /* Temporary Scavenger cover break (60s auto-recovery; never charges repair gold). */
    for (int i = 0; i < hideSpotCount && i < HIDESPOT_MAX; i++) {
        if (s_p.coverTempBroken[i] > 0.0f) {
            if (!hideSpots[i].broken) {
                s_p.coverTempBroken[i] = 0.0f; /* Already manually repaired */
            } else {
                s_p.coverTempBroken[i] -= dt;
                if (s_p.coverTempBroken[i] <= 0.0f) {
                    s_p.coverTempBroken[i] = 0.0f;
                    hideSpots[i].broken = 0;
                }
            }
        }
    }
}

#ifdef _WIN32
#include "network/net_room_image.h"
/* Mutable room-owned simulation state; do not include OS handles or profiles. */
void RoomFields_predatory_256(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(s_p);
#undef FIELD
}
#endif
