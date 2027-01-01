/*
 * CANITY 2.56 RC3 -- Tactical Evolution & Wrench Counter runtime core.
 *
 * Centralises Chapter 8 (14 tools, 7x14 counter matrix, surface acoustics,
 * per-monster glue slow multipliers, solvent 6s web-ban zones, 1.8-cell
 * reveal dust fields, trace eraser 8s new-trace reduction, decoy 4-phase
 * acoustics & tier inspection times, phase 0.8s cast & 15s cooldown,
 * echo 3-wave 0.8s scanner, generic tier CC multipliers 100/95/85/75%,
 * 5-category tactical wheel with 40% slow-mo <=2s) and Chapter 13.3
 * (4-tier wrench light/heavy/perfect-counter specs & 10 environmental
 * interactions).
 *
 * Legacy runs (CanityRules256Active() == 0) remain untouched.
 */
#ifndef CANITY_TACTICAL_256_H
#define CANITY_TACTICAL_256_H

#include "common.h"

/* ---- 8.3 Counter matrix rating ---- */
typedef enum {
    TACT_RATE_NONE = 0,     /* — no significant effect */
    TACT_RATE_ASSIST = 1,   /* 辅 conditional assist */
    TACT_RATE_PRIMARY = 2,  /* 主 primary counter */
    TACT_RATE_RISK = 3      /* 险 risky misuse */
} TactCounterRating;

/* ---- 8.1 Stone landing surface acoustics ---- */
typedef enum {
    SURF_WOOD = 0,   /* 8 cells */
    SURF_STONE = 1,  /* 12 cells (concrete/default) */
    SURF_METAL = 2,  /* 16 cells */
    SURF_PIPE = 3,   /* 18 cells */
    SURF_FLESH = 4   /* 5 cells */
} TactSurfaceKind;

/* ---- 13.3 Wrench three action branches ---- */
typedef enum {
    WRENCH_ACT_NONE = 0,
    WRENCH_ACT_LIGHT = 1,
    WRENCH_ACT_HEAVY = 2,
    WRENCH_ACT_PERFECT = 3
} WrenchActionKind;

typedef struct {
    WrenchActionKind kind;
    float range;
    float halfArcCos; /* cos(totalArc / 2) */
    float knockback;
    float stun;
    float cooldown;
    float staminaCost;
} WrenchActionSpec;

/* ---- 13.3 Ten environmental wrench interactions ---- */
typedef enum {
    ENV_WRENCH_PIPE_KNOCK = 0,   /* 敲管引声 */
    ENV_WRENCH_TEMP_POWER,       /* 临时修电 */
    ENV_WRENCH_PRY_SHELF,        /* 撬开货架 */
    ENV_WRENCH_BREAK_PLANK,      /* 破薄木 */
    ENV_WRENCH_TURN_VALVE,       /* 扳阀门 */
    ENV_WRENCH_FIX_LAMP,         /* 临时修灯 */
    ENV_WRENCH_CLEAR_WEB,        /* 清蛛网 */
    ENV_WRENCH_PROBE_CRATE,      /* 试探可疑箱 */
    ENV_WRENCH_REPAIR_COVER,     /* 修藏柜 */
    ENV_WRENCH_PRY_PANEL,        /* 撬暗板 */
    ENV_WRENCH_COUNT
} WrenchEnvKind;

typedef struct {
    WrenchEnvKind kind;
    const char *en;
    const char *zh;
    float duration;  /* seconds to complete (0 = instant) */
    float noise;     /* sound radius emitted */
} WrenchEnvSpec;

/* ---- 8.5 Five-category tactical wheel ---- */
enum {
    WHEEL_CAT_LURE = 0,     /* 诱导: Sling, Decoy */
    WHEEL_CAT_RECON = 1,    /* 照明侦察: Flare, Echo, Reveal Dust */
    WHEEL_CAT_CONTROL = 2,  /* 区域控制: Smoke, Glue, Dampener */
    WHEEL_CAT_COUNTER = 3,  /* 专项反制: Prism, Solvent, Tether, Trace, Jammer */
    WHEEL_CAT_ESCAPE = 4,   /* 紧急逃生: Phase Beacon */
    WHEEL_CAT_COUNT = 5
};

/* ---- Lifecycle ---- */
void Tact256ResetRun(void);
void Tact256ResetFloor(void);
void Tact256Tick(float dt);

/* ---- 8.1-8.4 Tool catalog, matrix & generic CC scaling ---- */
int  Tact256ToolPrice(int itemSlot); /* itemSlot 0..13 (7 base + 7 specialist) */
int  Tact256ToolCap(int itemSlot);
const char *Tact256ToolRoleShort(int itemSlot);
TactCounterRating Tact256MatrixRating(int itemSlot, int monsterFamily);
float Tact256GenericCcTierMul(int tier); /* 1.00 / 0.95 / 0.85 / 0.75 */

/* ---- 8.1 Base 7 rules ---- */
TactSurfaceKind Tact256SurfaceAt(float x, float y);
float Tact256StoneNoiseRadius(TactSurfaceKind surface);
float Tact256SmokeVisibilityMul(float x, float y); /* 0.65s spread / 8s full / 2s fade */
float Tact256GlueSpeedMulFor(int monsterFamily, float x, float y); /* 7-monster table; -1 = player (0.85) */
float Tact256FlareSanityBudgetLeft(void);
float Tact256ConsumeFlareSanityBudget(float wanted);

/* Echo 3-wave 0.8s silent scanner */
void  Tact256StartEchoScan(float x, float y);
int   Tact256EchoWaveActive(void);
int   Tact256EchoCurrentWave(void); /* 0..3 */
float Tact256EchoRemaining(void);
float Tact256EchoRadiusNow(void);
int   Tact256EchoOrigin(float *outX, float *outY);

/* Decoy 4-phase acoustics & tier inspection delay */
int   Tact256DecoyStage(float elapsedSeconds); /* 0..3 */
float Tact256DecoyInspectFloor(int tier);     /* 999 / 8 / 5 / 3s */

/* Phase beacon 0.8s cast & 15s cooldown (max 2 successful teleports per beacon) */
int   Tact256PhaseCanStartCast(void);
int   Tact256PhaseStartCast(void);
int   Tact256PhaseCasting(void);
float Tact256PhaseCastProgress(void);
float Tact256PhaseCooldownLeft(void);
void  Tact256PhaseCancelCast(void);
int   Tact256PhaseRecordTeleport(void);
int   Tact256PhaseTeleportsRemaining(void);
void Tact256RestorePhaseCooldown(unsigned ms);
int Tact256RestorePhaseCast(float seconds);
float Tact256PhaseCastRemaining(void);

/* ---- 8.2 Specialist 7 rules ---- */
void  Tact256AddWebBanZone(float x, float y, float radius, float seconds); /* 6.0s */
int   Tact256WebForbiddenAt(float x, float y);
float Tact256PrismBlindSeconds(int tier); /* 3.5 / 3.5 / 3.0 / 2.5s */
void  Tact256AddDustField(float x, float y, float radius, float seconds); /* 1.8 cells, 15s */
int   Tact256DustRevealsAt(float x, float y);
void  Tact256TriggerTraceSuppress(float seconds); /* 8.0s -> -60% new hide traces */
float Tact256TraceSuppressRemaining(void);
int   Tact256TetherDisruptFakeCoins(float x, float y, float radius);

/* ---- 13.3 Four-tier wrench 3-branch & 10 environmental interactions ---- */
int  Tact256WrenchUpgradeCost(int currentLevel); /* 100 / 220 / 400 (sum 720) */
void Tact256WrenchBaseSpec(WrenchActionKind kind,int level,WrenchActionSpec *out);
void Tact256WrenchSpec(WrenchActionKind kind, int level, WrenchActionSpec *out);
float Tact256PerfectCounterWindow(int difficulty); /* 0.35 / 0.22 / 0.15s */
int  Tact256ActorTelegraphTimeLeft(int evoId, float *outTimeLeft);
WrenchActionKind Tact256LastWrenchAction(void);
void Tact256SetLastWrenchAction(WrenchActionKind kind, float feedbackSeconds);
float Tact256LastWrenchFeedback(void);
int  Tact256WrenchReadyCueCheck(float currentCooldown);

const WrenchEnvSpec *Tact256EnvSpec(WrenchEnvKind kind);
const WrenchEnvSpec *Tact256FixtureSpec(int index);
int  Tact256FixtureStart(int index);
int  Tact256CoverRepairStart(int index);
int  Tact256FindScrapeWeb(void);
int  Tact256ServiceTargetStart(WrenchEnvKind kind,int index);
int  Tact256EnvStart(WrenchEnvKind kind, float x, float y);
int  Tact256EnvActive(void);
WrenchEnvKind Tact256EnvCurrentKind(void);
int Tact256ActiveFixture(void);
float Tact256EnvSeconds(void);
float Tact256EnvProgress(void);
void Tact256EnvInterruptByHit(void); /* interrupted on damage; no invulnerability */
int  Tact256EnvTick(float dt); /* returns 1 on completion frame */

/* ---- 8.5 Tactical wheel (5 categories, 40% slow-mo <= 2.0s real time) ---- */
int TacticalTetherTarget(void); /* -3 collector, -2 false gold, -1 none, nonnegative fixture index */
int Tact256TetherDetectFakeCoins(float x,float y,float radius);
extern int wheelToggleMode,wheelFlatLayout;
int Tact256WheelExpired(void);
void Tact256WheelConfirm(void);
void Tact256WheelRestore(int budgetMs);
void Tact256WheelPick(int row,int side);
void Tact256WheelCycle(int steps);
int Tact256WheelPending(void);
int Tact256WheelRowCount(int category);
int Tact256WheelCell(int category,int row,int side);
void TacticalWheelCursor(int *x,int *y);
void TacticalWheelRelease(int vk);
void TacticalWheelPointer(int x,int y,int relative);
int Tact256WheelOpen(void);
void  Tact256WheelSetOpen(int open);
int   Tact256WheelCategory(void);
void  Tact256WheelSetCategory(int cat);
int   Tact256WheelItemCount(int cat);
int   Tact256WheelItemAt(int cat, int index);
float Tact256WheelTimeScale(int difficulty); /* 0.40 while open & within 2s (1.0 in Hardcore) */
void  Tact256WheelTickReal(float realDt);
float Tact256WheelSlowLeft(void);
float Tact256WheelReadyIn(void);

#endif /* CANITY_TACTICAL_256_H */
