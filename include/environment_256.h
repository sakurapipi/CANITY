/*
 * CANITY 2.56 RC4 -- Environment Evolution runtime core.
 *
 * Implements Chapters 9 & 10:
 *   - Unified 5-stage facility lifecycle (Dormant/Prepared/Starting/Running/Exhausted)
 *   - F1..F7 2.56 facility upgrades (F1 15bat, F3 40s/65bat B-option, F4 3-way
 *     Emergency Stabilize 30s -20% drain, F5 fixed two-way 16..40m spatial gate
 *     25sta/1.2s/2-use/12s-cd, F6 3-way Madness Covenant Greed/Dark/Prey,
 *     F7 10/15/20s Heart & no-Beacon sacrifice & 36/54/72/100 BPM)
 *   - F8 Final Containment Sector (replaces F1 wrap; 3-way controller:
 *     Emergency Power 30s / Emergency Lure 25s / Containment Lockdown 12s)
 *   - 8 Hide Spot archetypes (55% wall-inset / 30% furniture / 15% standalone,
 *     safe back-wall clearance, 0.63s entry / 0.15s peek / 0.30s emergency exit,
 *     safe exit spot fallback)
 *   - 12 Container archetypes & 6 height tiers with movable-support sync
 *   - 18 Interactive Environment Props (including the 5 priority ★ fixtures:
 *     Light Switch, Steam Valve, Metal Pipe, Movable Shelf, Isolation Curtain)
 *   - Structured 194-asset registry & honest reuse/new-procedural manifest
 */
#ifndef CANITY_ENVIRONMENT_256_H
#define CANITY_ENVIRONMENT_256_H

#include "common.h"
#include "environment_p1_state.h"
#include "cart260_state.h"

/* ---- 9.1 Five-stage facility lifecycle ---- */
typedef enum {
    ENV_STAGE_DORMANT = 0,
    ENV_STAGE_PREPARED,
    ENV_STAGE_STARTING,
    ENV_STAGE_RUNNING,
    ENV_STAGE_EXHAUSTED
} EnvFacilityStage;

/* ---- 9.7 F6 Three-way Madness Covenant ---- */
typedef enum {
    COV_NONE = 0,
    COV_GREED = 1,  /* Cost: 25% gold +30% noise -> Reward: +40% ordinary crate gold */
    COV_DARK  = 2,  /* Cost: +30% flashlight drain -> Reward: -25% natural sanity drain */
    COV_PREY  = 3   /* Cost: +20% monster search -> Reward: +35% escape & ordinary lock reward */
} EnvMadnessCovenant;

/* ---- 9.9 F8 Three-way Final Containment Controller ---- */
typedef enum {
    F8_CTRL_NONE = 0,
    F8_CTRL_POWER = 1,    /* 30s partial light & map assist */
    F8_CTRL_LURE = 2,     /* 25s distant strong sound lure */
    F8_CTRL_LOCKDOWN = 3  /* 12s close one bypassable side lane */
} EnvF8ControlKind;

/* ---- 10.1 Eight hide spot archetypes ---- */
typedef enum {
    HIDE_ARCH_MINE_CABINET = 0,     /* 矿道嵌墙维修柜 */
    HIDE_ARCH_STORAGE_LOCKER = 1,   /* 仓储双开储物柜 */
    HIDE_ARCH_POWER_BAY = 2,        /* 供电配电维护间 */
    HIDE_ARCH_MED_ISO = 3,          /* 医疗隔离柜 */
    HIDE_ARCH_MED_BED = 4,          /* 医疗病床下 */
    HIDE_ARCH_STONE_ALCOVE = 5,     /* 堡垒石墙暗室 */
    HIDE_ARCH_MURAL_NICHE = 6,      /* 疯癫壁画暗格 */
    HIDE_ARCH_FLESH_CAVITY = 7,     /* 血肉生物空腔 */
    HIDE_ARCH_COUNT = 8
} EnvHideArchetype;

typedef enum {
    HIDE_VIS_NORMAL = 0,
    HIDE_VIS_INSPECTED,
    HIDE_VIS_BREACHING,
    HIDE_VIS_BROKEN,
    HIDE_VIS_PATCHED
} EnvHideVisualState;

/* ---- 10.2 Twelve container archetypes ---- */
typedef enum {
    CONT_ARCH_WOOD_CRATE = 0,
    CONT_ARCH_METAL_TOOLBOX,
    CONT_ARCH_IND_SUPPLY,
    CONT_ARCH_MED_KIT,
    CONT_ARCH_DESK_DRAWER,
    CONT_ARCH_WALL_SAFE,
    CONT_ARCH_POWER_BOX,
    CONT_ARCH_BACKPACK,
    CONT_ARCH_PARTS_CABINET,
    CONT_ARCH_STONE_COFFER,
    CONT_ARCH_SUITCASE,
    CONT_ARCH_BIO_POD,
    CONT_ARCH_COUNT = 12
} EnvContainerArchetype;

/* ---- 10.3 Eighteen interactive environment objects ---- */
typedef enum {
    ENV_OBJ_LIGHT_SWITCH = 0,   /* ★ 电灯开关 */
    ENV_OBJ_BREAKER_SUB,        /* 断路器 */
    ENV_OBJ_STEAM_VALVE,        /* ★ 蒸汽阀 */
    ENV_OBJ_METAL_PIPE,         /* ★ 金属管道 */
    ENV_OBJ_MINE_CART,          /* 运输矿车 */
    ENV_OBJ_MOVABLE_SHELF,      /* ★ 移动货架 */
    ENV_OBJ_ROLL_SHUTTER,       /* 卷帘门 */
    ENV_OBJ_ISO_CURTAIN,        /* ★ 隔离帘 */
    ENV_OBJ_FIRE_ALARM,         /* 消防报警器 */
    ENV_OBJ_EMERG_GEN,          /* 应急发电机 */
    ENV_OBJ_SERVICE_CAB,        /* 维修电柜 */
    ENV_OBJ_VENT_FAN,           /* 通风扇 */
    ENV_OBJ_IRON_CHAIN,         /* 铁链 */
    ENV_OBJ_BROKEN_GLASS,       /* 碎玻璃 */
    ENV_OBJ_PUDDLE,             /* 水洼 */
    ENV_OBJ_BIO_MEMBRANE,       /* 生物薄膜 */
    ENV_OBJ_ACCESS_DOOR,        /* 检修门 */
    ENV_OBJ_MECH_CLOCK,         /* 机械钟 */
    ENV_OBJ_LEAK_PIPE = 18, ENV_OBJ_HANGING_CARGO, ENV_OBJ_BROADCAST,
    ENV_OBJ_DISTRIBUTION_BOX, ENV_OBJ_EMERGENCY_LOCKER, ENV_OBJ_DECAYED_PLANK,
    ENV_OBJ_COUNT = 24
} EnvObjectKind;

#define ENV_WORLD_OBJ_MAX 24

typedef struct {
    int active;
    EnvObjectKind kind;
    float x, y;
    float dirX, dirY;
    int state;        /* 0 idle/off/closed, 1 active/on/open/moved */
    float timer;      /* active effect duration (e.g. 8s steam/shutter, delay clock) */
    float cooldown;
    int usesLeft;     /* limited uses for alarm/generator/etc. */
    float sway;       /* soft visual sway (curtain/chain) */
    EnvP1State p1;
    EnvCart260State cart;
} EnvWorldObject;

int EnvP1FloorActive(void);
void EnvP5RestoreOldGeneration(void);
int EnvP5Generation(void);
/* Independent preview namespace: explicit bytes, never host runtime structs. */
int EnvP1CaptureInstances(unsigned char *out,int capacity);
int EnvP1RestoreInstances(const void *data,size_t size);
void EnvP1RestoreLegacyHeader(const unsigned *words);
int EnvP1PracticeFixture(int kind,float x,float y,float axisX,float axisY); /* Initial build/verified P1 restore; old floor remains legacy. */
EnvWorldObject *EnvP1WorldObjectMutable(int index);

/* ---- 9.6 F5 Fixed two-way spatial corridor gate ---- */
typedef struct {
    int active;
    float ax, ay;     /* Terminal A */
    float bx, by;     /* Terminal B (16..40 cells Manhattan/path distance) */
    int gridDist;
    int unlocked;     /* Paid 25 stamina once */
    int usesLeft;     /* Starts at 2 successful teleports total */
    float castT;      /* 1.2s activation windup */
    int castFromB;
    float cooldown;   /* 12s cooldown between uses */
} EnvSpatialGate;

/* ---- 10.4 194-Asset budget group ---- */
#define ENV_ASSET_GROUP_COUNT 12
typedef struct {
    const char *en;
    const char *zh;
    int targetCount;
    int reusedCount;
    int proceduralNewCount;
} EnvAssetGroup;

/* ---- Lifecycle ---- */
/* Fixed schema: 16 header words and 6 words per original fixture kind.
   Do not grow with ENV_OBJ_COUNT. */
#define ENV256_BASE_WORDS 124
#define ENV256_SAVE_WORDS (ENV256_BASE_WORDS + 16)
void Env256Capture(unsigned int *words);
void Env256Restore(const unsigned int *words);
void Env256ResetRun(void);
void Env256ResetFloor(void);
void Env256TakeCollapseSnapshot(void);
void Env256RestoreCollapseSnapshot(void);
void Env256BuildFloor(int level, int roomThemeId); /* restore: never excavates terrain */
void Env256BuildGeneratedFloor(int level, int roomThemeId); /* generation only */
void Env256Tick(float dt);

/* ---- 9.1-9.9 Facility rules ---- */
EnvFacilityStage Env256FacilityStage(void);
int  Env256IsFinalContainmentFloor(int level);
int  Env256F3ChooseCrankOption(void); /* Option B: 4s crank -> up to +65 battery, 0 if full */
int  Env256F4EmergencyStabilize(void); /* Option 3: +45 sanity & 30s -20% natural drain */
float Env256F4SanityDrainMul(void);
float Env256F4StabilizeRemaining(void);

const EnvSpatialGate *Env256SpatialGateState(void);
int  Env256SpatialGateTrigger(float px, float py, char *reason, int cap);
int  Env256SpatialGateDestinationSafe(float x, float y);

void Env256SetCovenant(EnvMadnessCovenant cov);
EnvMadnessCovenant Env256Covenant(void);
float Env256CovenantNoiseMul(void);
float Env256CovenantCrateGoldMul(void);
float Env256CovenantFlashDrainMul(void);
float Env256CovenantSanityDrainMul(void);
float Env256CovenantMonsterSearchMul(void);
float Env256CovenantRewardMul(void);

int  Env256F7ItemStallSeconds(int itemSlot); /* 10 / 15 / 20s; 0 = forbidden (Phase Beacon) */
int  Env256F7HeartBpm(void);                 /* 36 / 54 / 72 / 100 BPM */

int  Env256F8TriggerController(EnvF8ControlKind kind, char *reason, int cap);
EnvF8ControlKind Env256F8UsedController(void);
float Env256F8Remaining(void);
int Env256F8Advance(float dt, float *soundX, float *soundY);
int Env256SealPosition(float *x,float *y);
int  Env256F8SideLaneBlockedAt(float x, float y);

/* ---- 10.1 Hide spots (8 archetypes, 55/30/15 wall-inset safety, animations) ---- */
EnvHideArchetype Env256HideArchetypeFor(int themeId, int spotIndex);
const char *Env256HideArchetypeName(EnvHideArchetype arch);
int  Env256WallInsetBackClear(int cx, int cy, int wallDx, int wallDy);
/* A wall cabinet's interaction model stays in its recess; bodies use its
 * corridor mouth. Standalone/furniture hiding places retain unrestricted yaw. */
int  Env256HideMouth(int spot,float *mx,float *my,float *fx,float *fy);
float Env256HideYawDelta(int spot,float current,float delta);
int  Env256FindEmergencyExitSpot(int spotIndex,float *outX,float *outY);
int  Env256FindSafeExitSpot(int spotIndex, float *outX, float *outY);
void Env256HideBeginEnter(int spotIndex);  /* 0.63s visual animation; immediate protection */
void Env256HideBeginExit(int emergency);   /* 0.30s emergency exit */
float Env256HideAnimProgress(void);
EnvHideVisualState Env256HideVisualStateAt(int spotIndex);

/* ---- 10.2 Twelve containers & movable support sync ---- */
EnvContainerArchetype Env256ContainerArchetypeFor(int themeId, int content, int slot);
const char *Env256ContainerArchetypeName(EnvContainerArchetype arch);
float Env256ContainerHeightM(EnvContainerArchetype arch, int mountLayer);
void Env256SyncMovedSupport(float oldX, float oldY, float newX, float newY);

/* ---- 10.3 Eighteen interactive environment objects ---- */
const char *Env256ObjectName(EnvObjectKind kind);
int  Env256WorldObjectCount(void);
/* Optional rusted fixtures require a completed tool hold before activation. */
int Env256FixtureNeedsRepair(int index);
int Env256FinishFixtureRepair(int index);
const EnvWorldObject *Env256WorldObjectAt(int index);
int  Env256FindNearestObject(float px, float py, float maxDist);
int  Env256InteractObject(int index, float px, float py, char *feedback, int cap);
int  Env256CellBlockedByShutterOrShelf(float x, float y);
int  Env256FlightBlocked(float x,float y,float height);
/* Swept movement and hard sight share the live shutter's actual panel.
 * Older layout versions retain their original collision/LOS semantics. */
int  Env256MovementSegmentBlocked(float x0,float y0,float x1,float y1);
int  Env256HardSightBlocked(float x0,float y0,float x1,float y1);
int  Env256SightBlockedBySteamOrCurtain(float x0, float y0, float x1, float y1);
float EnvLampFeed7(float x,float y);
float Env256LightSwitchAmbientMul(float x, float y);
/* Actual decorative lamp state under new perpetual-night generation. */
float Env256PermanentNightLampMul(float x,float y,unsigned stableId);
int  Env256SteamRevealsWebAt(float x, float y);
void Env256OnActorMoveThrough(float x, float y, int isPlayer); /* curtain sway / glass / puddle / bio */
int  Env256StoneHitObject(float x, float y); /* pipe 18m echo / fault cabinet arc */

/* ---- 10.4 194-asset registry ---- */
const EnvAssetGroup *Env256AssetGroupAt(int idx);
int  Env256AssetTotalTarget(void);
int  Env256AssetTotalCovered(void);

#endif /* CANITY_ENVIRONMENT_256_H */
