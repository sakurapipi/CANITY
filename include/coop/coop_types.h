#ifndef CANITY_COOP_TYPES_H
#define CANITY_COOP_TYPES_H

#include "common.h"

/* CANITY 2.6.0 Connection (C1 Foundation)
 * Authoritative multi-player data structures separated from global singleton
 * player/view state. Pure C99, zero platform/UI/render dependencies. */

#define COOP_MAX_PLAYERS        4
#define COOP_TICK_HZ            120
#define COOP_TICK_DT            (1.0f / 120.0f)
#define COOP_MAX_SOUNDS         32
#define COOP_MAX_TX_LOG         256
#define COOP_DISCONNECT_GRACE_S 120.0f
#define COOP_LOOT_PRIORITY_S    8.0f
#define COOP_DOOR_SHORT_LOCK_S  8.0f
#define COOP_DOOR_SEAL_HOLD_S   1.0f
#define COOP_DOOR_EMERG_HOLD_S  5.0f
#define COOP_DOOR_DUO_GRACE_S   30.0f
#define COOP_STAGING_TIMEOUT_S  30.0f
#define COOP_RECALL_TIMEOUT_S   25.0f
#define COOP_REVIVE_BASE_S      5.0f
#define COOP_REVIVE_WARD_S      3.75f
#define COOP_REVIVE_PROTECT_S   3.0f
#define COOP_HUNTER_LOCK_MIN_S  1.5f
#define COOP_HUNTER_SWITCH_MUL  1.30f
#define COOP_START_BANK_GOLD    1500
#define COOP_MAX_LOCKS          32
#define COOP_DRAWER_MAX         16
#define COOP_CART_SLOTS         4
#define COOP_LIGHTBEAST_SLOTS   2

typedef enum {
    COOP_MODE_NORMAL  = 0,
    COOP_MODE_ENDLESS = 1
} CoopMode;

typedef enum {
    COOP_TIER_1 = 0,
    COOP_TIER_2 = 1,
    COOP_TIER_3 = 2,
    COOP_TIER_4 = 3,
    COOP_TIER_COUNT = 4
} CoopTier;

typedef enum {
    COOP_REGION_MAZE         = 0,
    COOP_REGION_AIRLOCK_WEST = 1,
    COOP_REGION_AIRLOCK_EAST = 2
} CoopRegion;
#define COOP_FIELD_SLOTS 9
typedef struct { int owner; CoopRegion region; float x,y,ttl; } CoopField;

typedef enum {
    COOP_SEAT_EMPTY        = 0,
    COOP_SEAT_CONNECTED    = 1,
    COOP_SEAT_DISCONNECTED = 2,
    COOP_SEAT_EXTRACTED    = 3,
    COOP_SEAT_MIA          = 4
} CoopSeatState;

typedef enum {
    COOP_LIFE_ALIVE  = 0,
    COOP_LIFE_DOWNED = 1,
    COOP_LIFE_DEAD   = 2
} CoopLifeState;

/* Pure input frame buttons (no raw VK / mouse hardware state enters rules). */
enum {
    COOP_BTN_SPRINT     = 1u << 0,
    COOP_BTN_FLASH      = 1u << 1,
    COOP_BTN_INTERACT   = 1u << 2,
    COOP_BTN_THROW      = 1u << 3,
    COOP_BTN_WRENCH     = 1u << 4,
    COOP_BTN_ABILITY    = 1u << 5,
    COOP_BTN_ARM_DECOY  = 1u << 6,
    COOP_BTN_TAB        = 1u << 7,
    COOP_BTN_HIDE       = 1u << 8,
    COOP_BTN_REVIVE     = 1u << 9,
    COOP_BTN_DRAG       = 1u << 10,
    COOP_BTN_SEAL_SHORT = 1u << 11,
    COOP_BTN_SEAL_LONG  = 1u << 12,
    COOP_BTN_EXTRACT    = 1u << 13,
    COOP_BTN_MENU_OPEN  = 1u << 14,
    COOP_BTN_CONFIRM_ADVANCE = 1u << 15,
    COOP_BTN_RECALL_ACTION   = 1u << 16,
    COOP_BTN_SPECTATE_NEXT   = 1u << 17,
    COOP_BTN_EMERG_AGREE     = 1u << 18,
    COOP_BTN_ALT_ABILITY     = 1u << 19,
    COOP_BTN_ECHO_OPT_IN     = 1u << 20
};

typedef struct {
    unsigned int seq;
    float moveForward;   /* [-1, 1] */
    float moveStrafe;    /* [-1, 1] */
    float turnYawDelta;  /* radians for this step */
    float turnPitchDelta;/* radians for this step */
    unsigned int buttons;
    int selectedItem;    /* -1 = keep current, else 0..ITEM_SLOT_COUNT-1 */
    float throwCharge;   /* [0, 1] explicit charge when simulating release */
    int focusLost;       /* 1 = client lost focus; clears continuous holds */
} CoopInputFrame;

typedef struct {
    int id;
    int active;
    char name[32];
    int role;                  /* 0..3: Survivor, Mason, Lumen, Ward */
    int principalIndex;        /* 0..5 -> {0,150,350,650,1000,1500} */
    int ready;
    CoopSeatState seat;
    CoopLifeState life;

    /* Independent spatial ownership (maze atlas vs station cabin). */
    CoopRegion region;
    float posX, posY;          /* Authoritative maze coordinates */
    float airX, airY;          /* Station cabin coordinates [1..6] x [1.2..3.4] */
    float dirX, dirY;
    float planeX, planeY;
    float pitch;

    /* Independent survival resources & cover state. */
    float sanity, sanityMax;
    float battery, batteryMax;
    float stamina, staminaMax;
    int flashlightOn;
    int sprinting;
    float staminaIdle;
    int hiddenIn;              /* Maze hideSpot index, or -1 */
    int cabinBoothSlot;        /* 0/1 embedded cabin hide booth, or -1 */

    /* Downed / revive / drag state (section 07). */
    int downCount;
    float bleedoutTimer;
    float reviveProgress;
    float reviveProtectT;
    int dragTargetId;          /* -1 = none */
    int draggedByPid;          /* -1 = none */
    int revivingTargetPid;     /* -1 = none */
    int revivedByPid;          /* -1 = none (prevents multi-revive stacking) */

    /* Independent inventory & throw runtime. */
    int items[ITEM_SLOT_COUNT];
    int selectedItem;
    int isCharging;
    float chargeT;
    float throwCd;
    float wrenchCd;
    float wrenchFxT; /* authoritative swing animation only, not cooldown */
    int decoysPlaced;
    int decoysArmed;
    float decoyX, decoyY;
    CoopRegion decoyRegion;
    float decoyTtl;
    float decoyShoutT;

    /* Role active ability runtime. */
    float abilityCd;
    float abilityActiveT;
    float abilityBuffSprintDrainT; /* Survivor coop buff */
    int wardShieldProtected;       /* Ward coop ally guard */

    /* Independent economy & transaction state. */
    int bankGold;
    int principalGold;
    int carryGold;
    int sharedGoldReceived;
    int floorGoldPaidLevel;
    int recallCount;
    int pendingFloorGold;      /* Held while dead until recalled */
    int participatedFloor;     /* Eligible for floor split */

    /* Input edges & UI isolation flags (Tab release, menu state). */
    unsigned int prevButtons;
    int tabOverlayOpen;
    int menuOpen;
    float disconnectTimer;
    float idleTimer;

    /* C4 closure fields: layered drawer guard, votes, coop buffs, independent shop. */
    int interactReleaseGuard;  /* 1 = must release interact before next drawer tier */
    int floorVote;             /* 0=undecided, 1=continue deeper, 2=personal extract/cashout */
    int personalExtractedPayout;
    int personalSettled;
    float markedByLumenT;
    unsigned int shopStockSeed;
} CoopPlayerState;

typedef struct {
    int localPlayerId;
    int spectatePlayerId;
    int splitPreviewMode;      /* C1 dual local simulation view toggle */
} CoopLocalView;

typedef struct {
    int hostPlayerId;
    unsigned int configVersion;
    CoopMode mode;
    CoopTier tier;
    int maxPlayers;            /* 2..4 */
    int countdownActive;
    float countdownSec;
} CoopSessionRoster;

typedef struct {
    unsigned int seq;
    int sourcePlayerId;        /* -1 = environment/world */
    CoopRegion region;
    float x, y;
    float strength;
    float maxRadius;
    float ttl;
    int kind;                  /* SoundKind */
} CoopSoundSample;

typedef struct {
    int targetPlayerId;        /* -1 = none/sound-only */
    int targetIsDecoy;
    int targetOwnerPlayerId;
    float targetScore;
    float lockTimer;
    float lastX, lastY;
    CoopRegion lastRegion;
    int chasing;
} CoopHunterBrain;

typedef enum {
    COOP_TX_LOOT_CRATE   = 1,
    COOP_TX_FLOOR_CLEAR  = 2,
    COOP_TX_SHOP_BUY     = 3,
    COOP_TX_RECALL_PAY   = 4,
    COOP_TX_SETTLEMENT   = 5,
    COOP_TX_MATCH_START  = 6,
    COOP_TX_REFUND       = 7
} CoopTxKind;

typedef struct {
    unsigned int matchId;
    int floor;
    int kind;
    int objectId;
    int subSlot;
    unsigned int opSeq;
    int beneficiaryPid;
    int amount;
} CoopTxRecord;

typedef struct {
    int claimedByPid;          /* -1 = unclaimed */
    float priorityTimer;       /* 8.0s owner priority */
    int contentsTaken;         /* 1 = physical item already consumed */
} CoopCrateClaim;

typedef enum {
    COOP_LOCK_NONE    = 0,
    COOP_LOCK_CRATE   = 1,
    COOP_LOCK_DRAWER  = 2,
    COOP_LOCK_BREAKER = 3,
    COOP_LOCK_RELAY   = 4,
    COOP_LOCK_CART    = 5,
    COOP_LOCK_RECALL  = 6
} CoopLockKind;

typedef struct {
    int kind;
    int objectId;
    int subSlot;
    int holderPid;
    float holdTimer;
} CoopInteractLock;

typedef struct {
    int upperTaken;
    int lowerTaken;
} CoopDrawerState;

typedef struct {
    int onRail;
    int dockedAtStation;
    int cargoLoaded;
    int cargoClaimed;
} CoopCartSlotState;

typedef struct {
    int active;
    int targetPid;             /* Dead/MIA player being recalled */
    int initiatorPid;
    int totalCost;             /* 120 / 240 / 400 / 600G */
    int pledge[COOP_MAX_PLAYERS];
    int frozen[COOP_MAX_PLAYERS];
    unsigned int confirmMask;
    float timer;
} CoopRecallProposal;

typedef struct {
    int alarmActive;
    int initiatorPid;
    unsigned int confirmMask;  /* Distinct cabin players who confirmed */
    int outsideConsent; /* consenting exterior seats */
    unsigned participants; /* reset approval on membership changes */
    float duoGraceTimer;       /* 30s rescue countdown in duo mode */
} CoopEmergencySealState;

typedef enum {
    COOP_TRANS_EXPLORE       = 0,
    COOP_TRANS_SEALED_STAGE  = 1, /* Normal sealed: personal extract vs continue */
    COOP_TRANS_ENDLESS_NODE  = 2, /* Endless floor 5/10/15..: cashout vs push deeper */
    COOP_TRANS_READY_NEXT    = 3, /* All remaining survivors confirmed next floor */
    COOP_TRANS_MATCH_WON     = 4, /* Normal floor 8 completed or all extracted */
    COOP_TRANS_ALL_EXTRACTED = 6, /* safe early termination, not an F8 victory */
    COOP_TRANS_MATCH_FAILED  = 5  /* Squad wiped with no legal rescue path */
} CoopFloorTransitionPhase;

typedef struct {
    float reinforceCarry;      /* Deterministic fractional reinforcement accumulator */
    int activeChasers;
    int activeChaserCap;
    int lightTargetPid[COOP_LIGHTBEAST_SLOTS];
    float lightLockT[COOP_LIGHTBEAST_SLOTS];
    int scavengerTargetPid;
    float scavengerLockT;
    float goldCurseSearchBoost;/* Endless gold curse -> temp search intensity (never tier jump) */
} CoopAiDirectorState;

enum { COOP_SPECIAL_WARDEN, COOP_SPECIAL_SPIDER, COOP_SPECIAL_SCAV, COOP_SPECIAL_COUNT };
typedef struct {
    int active,phase,target,spot,blockCount,used;
    float x,y,heading,timer,cooldown,lockT,score,lastX,lastY,life,navT,wayX,wayY,staggerT;
} CoopSpecialActor;
typedef struct {
    CoopSpecialActor actor[COOP_SPECIAL_COUNT];
    float webRemain[COOP_MAX_PLAYERS],webElapsed[COOP_MAX_PLAYERS],slow[COOP_MAX_PLAYERS],quiet;
    int hideVisits[COOP_MAX_PLAYERS],previousHide[COOP_MAX_PLAYERS];
    unsigned relocatedAt[COOP_MAX_PLAYERS];
} CoopSpecials;
#define COOP_BAG_SLOTS 8
typedef struct { int active,region;float x,y;int items[ITEM_SLOT_COUNT];int stolenGold; } CoopDroppedBag;
typedef struct {
    int active;
    unsigned int matchId;
    unsigned int seed;
    unsigned int ruleVersion;
    int floor;
    int pressureFixed1000;     /* Authoritative fixed-point P * 1000 */
    int teamLoadFixed1000;     /* Authoritative fixed-point T * 1000 */
    unsigned int tickCount;
    double simTime;

    /* Shared station door / sealing state across regions. */
    float doorOpen;            /* 0 = closed, 1 = fully open */
    float doorTempLockT;       /* 8s short press temporary lock */
    float doorSealHoldT;       /* 1s full-team hold to seal */
    float doorEmergencyHoldT;  /* 5s emergency seal hold */
    int doorSealed;            /* 1 = sealed and equalized */
    int floorClearDispatched;  /* Guards floor-clear reward batch */

    /* Shared floor objective & team economy split state. */
    int sharedFusesHeld;
    int sharedFusesNeeded;
    int sharedBreakerOpen;
    int finalControl; /* authority: selected F8 controller, 0 when none. */
    int sharedGoldRawTotal;    /* Sum of B before multiplier */
    int sharedGoldPoolTotal;   /* round(B * teamMul) */
    int sharedGoldRemainderCursor;
    int floorEligibleMask;     /* Bitmask of eligible players for current floor */

    int playerCount;
    CoopPlayerState players[COOP_MAX_PLAYERS];
    CoopSessionRoster roster;
    CoopLocalView localView;

    unsigned int nextSoundSeq;
    CoopSoundSample sounds[COOP_MAX_SOUNDS];
    int soundCount;

    CoopHunterBrain hunters[MON_HUNTER_MAX];

    CoopTxRecord txLog[COOP_MAX_TX_LOG];
    int txCount;
    CoopCrateClaim crateClaims[MAX_CONTAINERS];

    /* C4 Cooperative Closure Runtime */
    CoopInteractLock locks[COOP_MAX_LOCKS];
    CoopDrawerState drawers[COOP_DRAWER_MAX];
    CoopCartSlotState cartSlots[COOP_CART_SLOTS];
    CoopRecallProposal recall;
    CoopEmergencySealState emergency;
    CoopFloorTransitionPhase floorPhase;
    float stagingTimer;
    int activeLumenDecoys;
    int activeWardShields;
    CoopAiDirectorState aiDirector;
    float sealHeld[COOP_MAX_PLAYERS], emergencyHeld[COOP_MAX_PLAYERS];
    int wardOwner[COOP_MAX_PLAYERS];
    CoopField fields[COOP_FIELD_SLOTS];
    float flareHealed[COOP_MAX_PLAYERS];
    int lightFieldPlusOne[COOP_LIGHTBEAST_SLOTS];
    unsigned int hunterCabinMask; /* physical space, independent of last sensed region */
    float reinforcementDelay, hunterWindup[MON_HUNTER_MAX];
    int hunterWindupPid[MON_HUNTER_MAX];
    unsigned echoConsentMask;
    float threatMarkedT[MON_HUNTER_MAX], baseBarrierSlow[MON_HUNTER_MAX+COOP_LIGHTBEAST_SLOTS];
    float castX[COOP_MAX_PLAYERS], castY[COOP_MAX_PLAYERS], castDX[COOP_MAX_PLAYERS], castDY[COOP_MAX_PLAYERS];
    CoopRegion castRegion[COOP_MAX_PLAYERS];
    unsigned barrierHitMask[COOP_MAX_PLAYERS];
    int rewardMilliCarry, gearRank[COOP_MAX_PLAYERS];
    unsigned relayMask, unlockedMask;
    unsigned lockBeginTick[MAX_CONTAINERS];
    unsigned short stockSold[COOP_MAX_PLAYERS];
    CoopDroppedBag bags[COOP_BAG_SLOTS];
    struct {float charge,pending,scale;int kind,perfect;} wrench[COOP_MAX_PLAYERS];
    CoopSpecials special;
} CoopWorldState;

#endif /* CANITY_COOP_TYPES_H */
