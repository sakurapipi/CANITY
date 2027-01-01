/*
 * CANITY 2.56 RC2 -- Predatory Evolution runtime core.
 *
 * Centralises the 2.56 chapter 7 curves, global combat/control arbiter,
 * event-driven sensory memories (no wallhack / no hidden player coordinate
 * sharing), Scavenger 0-100 alert model, Spider webs/ceiling/nest, Collector
 * stash ledger, Light Beast dim/eclipse visual feeds, Mimic lawful migration,
 * and unified 13-stage action state machine for skeletal animation sync.
 *
 * Legacy runs (CanityRules256Active() == 0) remain untouched.
 */
#ifndef CANITY_PREDATORY_256_H
#define CANITY_PREDATORY_256_H

#include "common.h"

/* ---- 7.9 unified 13-stage action state machine ---- */
typedef enum {
    PRED_ACT_IDLE = 0,
    PRED_ACT_BREATHE,
    PRED_ACT_PATROL,
    PRED_ACT_SENSE,
    PRED_ACT_ALERT,
    PRED_ACT_CHASE,
    PRED_ACT_WINDUP,
    PRED_ACT_ATTACK,
    PRED_ACT_WHIFF,
    PRED_ACT_STAGGER,
    PRED_ACT_SEARCH,
    PRED_ACT_DISENGAGE,
    PRED_ACT_TIER4_SPECIAL
} PredActionPhase;

/* Special ability classes for global arbitration. */
enum {
    PRED_SPEC_NONE = 0,
    PRED_SPEC_TIER4 = 1,   /* IV-tier exclusive ability (max 1 active globally) */
    PRED_SPEC_LUNGE = 2,   /* Close-range burst / ambush (max 1 per encounter) */
    PRED_SPEC_FORCE_MOVE = 4 /* Requires player relocation (blocked during Warden scan / web) */
};

/* Control classes for 12s diminishing returns and 1.5s same-type resistance. */
enum {
    PRED_CC_WEB = 0,
    PRED_CC_BLIND = 1,
    PRED_CC_JAM = 2,
    PRED_CC_STUN = 3,
    PRED_CC_COUNT = 4
};

/* ---- 7.1 generic tier curves (no double stacking) ---- */
float Pred256TierSpeedMul(int tier);   /* 1.00 / 1.02 / 1.05 / 1.08 */
float Pred256TierSenseMul(int tier);   /* 1.00 / 1.05 / 1.10 / 1.15 */
float Pred256TierSearchMul(int tier);  /* 1.00 / 1.15 / 1.30 / 1.50 */
float Pred256TierDamageMul(int tier);  /* 1.00 / 1.00 / 1.05 / 1.10 */

/* ---- lifecycle ---- */
void Pred256ResetRun(void);
void Pred256ResetFloor(void);
void Pred256Tick(float dt);

/* ---- 7.9 unified action state (read by skeletal relief/pose renderer) ---- */
void Pred256SetAction(int evoId, PredActionPhase phase, float duration);
PredActionPhase Pred256GetAction(int evoId);
float Pred256ActionRemaining(int evoId);
float Pred256ActionProgress(int evoId); /* 0..1 */
float Pred256ActionSignal(int evoId);   /* visual cue intensity 0..1 */

/* ---- 7.9 global fairness & conflict arbiter ---- */
int  Pred256ChaserCount(void);
int  Pred256CanChase(int evoId);
void Pred256SetChasing(int evoId, int chasing);

int  Pred256AcquireSpecial(int evoId, unsigned kindFlags, float duration);
void Pred256ReleaseSpecial(int evoId);
void Pred256ReleaseOwner(int evoId);
int  Pred256SpecialActiveOwner(void);
float Pred256SpecialCooldownLeft(void);

void Pred256SetWardenScanning(int active);
int  Pred256WardenScanning(void);
int  Pred256CanForceMove(void);
int  Pred256CanStartCoverGrab(void);

/* Same-type control resistance (1.5s) + 12s diminishing returns (100/60/30/0%). */
float Pred256ControlScale(int evoId, int ccKind);
void  Pred256ControlRecord(int evoId, int ccKind, float duration);
int   Pred256ControlResisted(int evoId, int ccKind);

/* ---- 7.2 Hunter memory, bait decay & spawn throttling ---- */
void Pred256HunterForgetSound(int hunterIdx);
void  Pred256HunterRememberSound(int hunterIdx, float x, float y, int isFootstep, int isBait, unsigned eventId);
int   Pred256HunterPopOldSound(int hunterIdx, float* outX, float* outY);
float Pred256HunterBaitWeight(int hunterIdx, float x, float y); /* 1.0 / 0.75 / 0.45 / 0.35 */
int   Pred256HunterExtrapolate(int hunterIdx, float* outX, float* outY);
void  Pred256NoteHunterSpawn(void);
void  Pred256NotePlayerCaught(void);
int   Pred256HunterSpawnAllowed(int currentSpawned, int floor, int tier);
int   Pred256HunterRelayBlocked(float x, float y);

/* ---- 7.3 Light Beast dim, eclipse & eligibility stats ---- */
void  Pred256TriggerLightDim(float duration);
void  Pred256CancelLightDim(void);
float Pred256LightDimFactor(void);       /* 1.0 normal, 0.65 during -35% dim */
void  Pred256TriggerEclipse(float x, float y, float duration);
float Pred256EclipseLampMul(float x,float y,unsigned stableId); /* local fixture output only */
float Pred256EclipseAmbientMul(float x, float y); /* 1.0 outside/inactive, darkened in 5-cell radius */
int   Pred256EclipseActive(void);
float Pred256EclipseRemaining(void);
void  Pred256ShortenEclipse(float seconds);
void  Pred256LightRecordSpawnAudit(int eligible, int chancePct, int spawned);

/* ---- 7.4 Spider ground webs (2x20s), ceiling ambush & brood nest (4 webs, 35s) ---- */
#define PRED_WEB_MAX 6
typedef struct {
    float x, y, radius, ttl;
    int fromNest;
} PredWebPatch;

typedef struct {
    int active;
    float x, y, ttl, cooldown;
    int alerted;
    float alertX, alertY;
} PredSpiderNest;

typedef struct {
    int active;
    int phase; /* 0 anchored, 1 telegraph 1.2s, 2 dropped/exposed */
    float x, y, targetX, targetY, timer, cooldown;
} PredSpiderCeiling;

int  Pred256PlaceWebPatch(float x, float y, float radius, float ttl, int fromNest);
float Pred256WebSlowMul(float x, float y);
int  Pred256ClearWebs(float x, float y, float radius);
int  Pred256WebPatchCount(void);
const PredWebPatch* Pred256WebPatchAt(int idx);
void Pred256NotifyWebVibration(float x, float y);
int  Pred256SpiderTakeNestAlert(float* outX, float* outY);
PredSpiderNest* Pred256SpiderNestState(void);
PredSpiderCeiling* Pred256SpiderCeilingState(void);
int  Pred256CellSafeForHazard(float x, float y);

/* ---- 7.5 Collector stash & trail ---- */
#define PRED_TRAIL_MAX 12
typedef struct {
    int active;
    float x, y;
    int amount;      /* remaining stolen gold hidden at stash */
    int collected;
} PredCollectorStash;

void Pred256CollectorRecordTrail(float x, float y);
int  Pred256CollectorTrailCount(void);
void Pred256CollectorTrailAt(int idx, float* x, float* y);
int  Pred256CollectorPlaceStash(float x, float y, int amount);
int  Pred256CollectorTryClaimStash(float px, float py, int* outRecovered);
const PredCollectorStash* Pred256CollectorStashState(void);

/* ---- 7.6 Scavenger 0-100 alert & temporary cover break (60s) ---- */
float Pred256ScavAlert(void);
int   Pred256ScavAlertStage(void); /* 0 calm, 1 (>=60 drag), 2 (>=80 steps), 3 (>=100 hunt) */
void  Pred256ScavTickAlert(float dt, int inHide, int hideSpot, float px, float py, int pausedOrLocked, int chased);
void  Pred256ScavNotifyHideEnter(int hideSpot);
void  Pred256ScavNotifyCrate(void);
void  Pred256ScavNotifyFuse(void);
void  Pred256ScavNotifyEscape(void);
void  Pred256ScavResetAlertAfterHunt(void);
void  Pred256ScavSetAlertForTest(float value);
void  Pred256CoverSetTempBroken(int spot, float seconds);
float Pred256CoverTempBrokenLeft(int spot);
int   Pred256CanBreakCover(int spot);

/* ---- 7.7 Warden 2.56 block window & scan state ---- */
int   Pred256WardenInPassWindow(float blockRemaining, float blockTotal);

/* ---- 7.8 Mimic IV lawful migration ---- */
typedef struct {
    int migratedThisFloor;
    int moving;
    float unseenTime;
    float moveTimer;
    float targetX, targetY;
    int lungeUsed;
} PredMimicState;

PredMimicState* Pred256MimicState(int idx);

#endif /* CANITY_PREDATORY_256_H */
