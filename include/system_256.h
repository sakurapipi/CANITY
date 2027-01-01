/*
 * CANITY 2.56 RC5 -- System Evolution core (Chapters 11, 12 & 13).
 *
 * Covers:
 *   - 11.1 Fresh-account direct main menu & staggered ambient menu beats
 *   - 11.2 Endless Abyssal Descent (7 depth bands, exact interpolated fuse/sanity/battery
 *          curves, 12 mutually-exclusive anomalies, deterministic 5-floor boons)
 *   - 11.3 Classic 8-floor exploration (2-4s skippable elevator transitions, no resource drain)
 *   - 11.4 Campaign 5-mission 3-star framework & Debt Vault task-gold isolation
 *   - 11.5 Daily Anomaly (10 templates, idempotent 250/100/150 = 500 gold daily cap)
 *   - 11.6 Training Center (sandbox config, isolated tier override, 8 drills, zero save pollution)
 *   - 12   B-17 Protocol script beats, Narrative/Survival toggle & replay reward guard
 *   - 13.1 8-index Containment Archive, 7x4 per-tier discovery, anti-farm chase dedup & preview
 *   - 13.2 Skill tree 50-node / 213,000 baseline build preview & idempotent migration refund
 */
#ifndef CANITY_SYSTEM_256_H
#define CANITY_SYSTEM_256_H

#include "common.h"

/* ---- 11.1 Main menu ambient beats ---- */
typedef enum {
    MENU_BEAT_NONE = 0,
    MENU_BEAT_FLICKER_LAMP,   /* 30-60s */
    MENU_BEAT_METAL_CLANG,    /* 60-120s */
    MENU_BEAT_WINDOW_SHADOW,  /* 90-180s */
    MENU_BEAT_HALL_HUNTER,    /* 120-240s */
    MENU_BEAT_PORTRAIT_SHIFT  /* 180-300s */
} SysMenuAmbientBeat;

/* ---- 11.2 Endless Abyssal Descent (12 anomalies & 12 5-floor boons) ---- */
typedef enum {
    END_ANOM_PERMA_DARK = 0,  /* 永夜：大部分灯关闭；本层基础金+20% (互斥电力衰竭) */
    END_ANOM_METAL_ECHO,      /* 金属共鸣：脚步传播+25%；箱金+20% */
    END_ANOM_POWER_FAIL,      /* 电力衰竭：手电耗电+25%；电池权重增 (互斥永夜) */
    END_ANOM_HYPOTHERMIA,     /* 失温：体力恢复-15%；藏身恢复增 */
    END_ANOM_MUTE_ZONE,       /* 失声区域：部分环境静音(保留预警)；脚步-20% */
    END_ANOM_SPIDER_NEST,     /* 蜘蛛巢穴：蛛丝增多；溶剂增多 (互斥无脱困沉默契约) */
    END_ANOM_GOLD_CURSE,      /* 黄金诅咒：携金压力+2档；普通金+30% */
    END_ANOM_RUST_FACILITY,   /* 锈蚀设施：部分机关先修；作用更久 */
    END_ANOM_LIVING_WALLS,    /* 活体墙壁：通道异常；增可选物资点 */
    END_ANOM_HUNT_NIGHT,      /* 追猎之夜：追兵阈值提前15%；脱险奖提高 */
    END_ANOM_FRACTURE_SPACE,  /* 破碎空间：额外回廊；捷径增加 */
    END_ANOM_SILENT_PACT,     /* 沉默契约：主动噪声工具减少；静音工具增多 */
    END_ANOM_COUNT = 12
} SysEndlessAnomaly;

typedef enum {
    END_BOON_EMERG_POWER = 0, /* 应急电源：+20电量上限 */
    END_BOON_CALM_WILL,       /* 冷静意志：+10理智上限 */
    END_BOON_MECH_WRIST,      /* 机械手腕：蓄力时间-15% */
    END_BOON_LIGHT_PACK,      /* 轻量背包：普通容量+1 */
    END_BOON_DARK_ADAPT,      /* 黑暗适应：低光辨识提升 */
    END_BOON_SILENT_STEP,     /* 无声步伐：步行噪声-15% */
    END_BOON_FAST_REPAIR,     /* 快速检修：交互速度+15% */
    END_BOON_DEEP_SEARCH,     /* 深层搜查：额外物资概率提升 */
    END_BOON_EMERG_BREATH,    /* 紧急呼吸：每层一次低理智回8 */
    END_BOON_MECH_INSTINCT,   /* 机械直觉：腕表响应加快 */
    END_BOON_TACT_SALVAGE,    /* 战术回收：限定工具回收 */
    END_BOON_DESP_COUNTER,    /* 绝境反击：低理智增强击退 */
    END_BOON_COUNT = 12
} SysEndlessBoon;

/* ---- 11.5 Daily Anomaly (10 templates & idempotent 500g cap) ---- */
typedef enum {
    DAILY_TPL_NO_LIGHT = 0,       /* 无灯之夜 */
    DAILY_TPL_SILENT_OPS,         /* 静默行动 */
    DAILY_TPL_MECH_FAULT,         /* 机械故障（禁扳手，移除强制扳手交互） */
    DAILY_TPL_SPIDER_WEEK,        /* 蜘蛛星期 */
    DAILY_TPL_GOLD_HUNT,          /* 黄金猎场 */
    DAILY_TPL_LONE_CORRIDOR,      /* 孤独回廊 */
    DAILY_TPL_SUPPLY_CRISIS,      /* 补给危机 */
    DAILY_TPL_REVERSE_RUN,        /* 反向探索 */
    DAILY_TPL_DEEP_DARK,          /* 深层黑暗 */
    DAILY_TPL_EXTREME_ESCAPE,     /* 极限逃亡 */
    DAILY_TPL_COUNT = 10
} SysDailyTemplate;

#define SYS_DAILY_BIT_PRIMARY 1u  /* 250g */
#define SYS_DAILY_BIT_BONUS   2u  /* 100g */
#define SYS_DAILY_BIT_ALL     4u  /* 150g -> total 500g cap */
#define SYS_DAILY_BASE_CAP    500

/* ---- 11.6 Training Center Sandbox & 8 Drills ---- */
typedef enum {
    TRAIN_LIGHT_NORMAL = 0,
    TRAIN_LIGHT_BLACKOUT = 1,
    TRAIN_LIGHT_FLICKER = 2
} SysTrainLightMode;

typedef enum {
    TRAIN_DRILL_LURE_SOUND = 0,   /* 诱声 */
    TRAIN_DRILL_DIVERT_LIGHT,     /* 转光 */
    TRAIN_DRILL_CLEAR_WEB,        /* 解网 */
    TRAIN_DRILL_RECOVER_GOLD,     /* 追钱 */
    TRAIN_DRILL_CLEAR_TRACE,      /* 清痕 */
    TRAIN_DRILL_SCAN_FREEZE,      /* 扫描静止 */
    TRAIN_DRILL_MIMIC_DETECT,     /* 拟态识破 */
    TRAIN_DRILL_MULTI_ESCAPE,     /* 多怪脱险 */
    TRAIN_DRILL_SEAL,
    TRAIN_DRILL_ATRIUM,
    TRAIN_DRILL_SOUND_FIELD,
    TRAIN_DRILL_CART, TRAIN_DRILL_SHELF, TRAIN_DRILL_FAN,
    TRAIN_DRILL_COUNT
} SysTrainDrill;

typedef struct {
    int monsterId;        /* 0..6 */
    int tierOverride;     /* 0..3 (strictly isolated from live runs!) */
    int monsterCount;     /* 1..3 */
    int themeId;          /* 0..6 */
    int lightMode;        /* SysTrainLightMode */
    int toolSlot;         /* 0..13 */
    int roleId;           /* 0..3 */
    int wrenchLevel;      /* 0..3 */
    int lockResources;    /* 0/1 */
    int aiPaused;         /* 0/1 */
    int activeDrill;      /* -1 or a SysTrainDrill */
} SysTrainingConfig;

/* ---- 13.1 Monster Archive Incremental Progress ---- */
typedef struct {
    unsigned int seenTierMask;   /* bits 0..3 for Tiers I..IV */
    int effectiveEncounters;     /* 1 per continuous pursuit; anti-farm */
    int escapes;                 /* >=1 unlocks sense & danger range */
    unsigned int counterMask;    /* matched counter methods immediately lit */
    int trainingOnlyCount;       /* tracked separately; never pollutes live dossier */
} SysMonsterDossier;

typedef struct {
    float yawDeg;
    float zoom;
    int   animState;     /* 0=idle, 1=move, 2=telegraph, 3=special */
    int   audioPlaying;
} SysArchivePreview;

/* ---- 13.2 Build Synthesis Preview ---- */
typedef struct {
    float moveSpeed;
    float noiseMul;
    float flashDrainMul;
    float sanityDrainPerSec;
    float wrenchLightCd;
    float wrenchHeavyCd;
    float wrenchPerfectCd;
    float perfectWindowSec;
    float sanityCap, batteryCap, staminaCap;
} SysBuildPreview;

/* ---- Lifecycle ---- */
void Sys256ResetAll(void);
void Sys256ResetRun(unsigned int runSeed);

/* ---- 11.1 Main Menu ---- */
int  Sys256SkipWelcomeOnFreshAccount(void);
SysMenuAmbientBeat Sys256MenuAmbientEvent(double tSec, int reducedMotion);
/* Presentation-only clock: advance once from the host frame, never from drawing. */
SysMenuAmbientBeat Sys256MenuAmbientAdvance(float dt,int enabled);
SysMenuAmbientBeat Sys256MenuAmbientCurrent(void);
float Sys256MenuAmbientStrength(void);

/* ---- 11.2 Endless Abyssal Descent ---- */
int  Sys256EndlessStageFor(int depth);
const char *Sys256EndlessStageName(int stage);
int  Sys256EndlessFuses(int depth);
float Sys256EndlessSanityDrain(int depth);
float Sys256EndlessBatteryMul(int depth);
int  Sys256EndlessAnomalyCountForStage(int stage);
int  Sys256EndlessRollAnomalies(unsigned int runSeed, int stage, int outAnoms[3]);
const char *Sys256EndlessAnomalyName(SysEndlessAnomaly a);
void Sys256EndlessBeginFloor(int depth);
int Sys256EndlessOffer(int depth, int *ids, int *preview);
void Sys256ExportBoons(unsigned *words);
int Sys256ImportBoons(const unsigned *words,int depth);
float Sys256BoonScale(SysEndlessBoon boon,float delta);
int Sys256EmergencyBreath(int depth,float value);
int Sys256Salvage(int depth);
int  Sys256EndlessHasAnomaly(SysEndlessAnomaly a);
/* Extra effects only in newly versioned expeditions; old in-progress rules stay stable. */
int Sys256ExpandedAnomaly(SysEndlessAnomaly a);
float Sys256EndlessNoiseMul(void); /* legacy RC global curve / 258 footprint anomaly factor */
float Sys256EndlessFootstepMul(int walking); /* silent-stride rank affects walking only */
float Sys256EndlessBatteryAnomalyMul(void);
float Sys256EndlessCrateGoldMul(void);
float Sys256EndlessBaseGoldMul(void);
float Sys256EndlessStaminaRegenMul(void);
int  Sys256EndlessGoldTierBonus(void);

int  Sys256EndlessRollBoons(unsigned int runSeed, int stage, int outChoices[3]);
int  Sys256EndlessPickBoon(int stage, int choiceIndex);
int  Sys256EndlessBoonRank(SysEndlessBoon b);
int  Sys256EndlessBoonMaxRank(SysEndlessBoon b);
const char *Sys256EndlessBoonName(SysEndlessBoon b);
void Sys256EndlessBoonDesc(SysEndlessBoon b,char *out,int cap);

/* ---- 11.3 Classic 8-floor elevator transition & remembered setup ---- */
void Sys256ClassicRememberSetup(int role, int difficultyVal, int riskPlan);
void Sys256ClassicGetSetup(int *role, int *difficultyVal, int *riskPlan);
int  Sys256ClassicShouldPlayElevator(int completedFloor);
void Sys256ClassicElevatorBegin(int fromFloor, int toFloor);
void Sys256ClassicElevatorTick(float dt);
int  Sys256ClassicElevatorActive(void);
int  Sys256ClassicElevatorSkip(void);

/* ---- 11.4 Campaign 5-mission 3-star framework ---- */
const char *Sys256CampaignStarText(int stage, int star /* 1..3 */);
int  Sys256CampaignHiddenAvailable(int stage, int hasRequiredWorldObject);
int  Sys256CampaignIsTaskGoldIsolated(int stage);

/* ---- 11.5 Daily Anomaly 10 templates & idempotent 500g cap ---- */
int Sys256DailyActive(SysDailyTemplate tpl);
int Sys256RunLastFloor(void);
SysDailyTemplate Sys256DailyTemplateForDate(unsigned int dateSeed);
const char *Sys256DailyTemplateName(SysDailyTemplate tpl);
const char *Sys256DailyTemplateRule(SysDailyTemplate tpl);
int  Sys256DailyForbidsWrenchForDate(unsigned int dateSeed);
int  Sys256DailyClaimReward(unsigned int dateSeed, int ruleVer, unsigned int achievedMask);
int  Sys256DailyClaimedTotal(unsigned int dateSeed, int ruleVer);

/* ---- 11.6 Training Center sandbox & zero-pollution isolation ---- */
SysTrainingConfig *Sys256TrainingCfg(void);
void Sys256TrainingReset(void);
int  Sys256TrainingTierOverride(void); /* -1 outside trainingMode! */
const char *Sys256TrainingDrillName(SysTrainDrill drill);
void Sys256TrainingRecordEncounter(int monsterId);
int  Sys256TrainingEncounterCount(int monsterId);
int  Sys256TrainingBlocksOfficialPersistence(void);

/* ---- 12 B-17 Story execution script & mode/replay guards ---- */
const char *Sys256StoryKeyDialogue(int chapter /* 1..3 */);
const char *Sys256StoryEndingRoster(void);
void Sys256StorySetSurvivalMode(int survival);
int  Sys256StoryIsSurvivalMode(void);
int  Sys256StoryClaimChapterReward(int chapter, int isReplay, int baseGold);

/* ---- 13.1 Containment Archive 8 indexes, incremental unlock & preview ---- */
const char *Sys256ArchiveTabName(int tab);
void Sys256DossierBeginChase(int monsterId, int tier, int chaseSessionId);
void Sys256DossierRecordEscape(int monsterId);
void Sys256DossierRecordCounter(int monsterId, int methodBit);
typedef enum {
    BST_COUNTER_NATURAL=0, BST_COUNTER_WRENCH, BST_COUNTER_SLING,
    BST_COUNTER_FLARE, BST_COUNTER_SMOKE, BST_COUNTER_GLUE,
    BST_COUNTER_ECHO, BST_COUNTER_DECOY, BST_COUNTER_BEACON,
    BST_COUNTER_DAMPENER, BST_COUNTER_DUST, BST_COUNTER_ERASER,
    BST_COUNTER_PRISM, BST_COUNTER_SOLVENT, BST_COUNTER_MAGNET,
    BST_COUNTER_PULSE
} SysDossierCounter;
const SysMonsterDossier *Sys256DossierGet(int monsterId);
int Sys256DossierTierSeen(int monsterId,int tier);
int Sys256DossierRecorded(int monsterId);
void Sys256DossierResetAll(void);
void Sys256DossierResetLive(void);
void Sys256DossierApplyKnown(void);
void Sys256DossierTrainingEncounter(int monsterId);
void Sys256DossierObserveLive(float dt);
void Sys256DossierEncounterActor(int evoId);
void Sys256DossierCounterActor(int evoId,int method);
void Sys256DossierCounterType(int monsterId,int method);
void Sys256DossierCaughtActor(int evoId);
void Sys256DossierEscapeActor(int evoId);
int  Sys256DossierStage(int monsterId); /* 0=hidden, 1=seen, 2=escape(sense), 3=3+enc(behavior), 4=5+enc(full) */
const char *Sys256DossierCode(int monsterId);
SysArchivePreview *Sys256ArchivePreviewState(void);
void Sys256ArchivePreviewLeave(void);

/* ---- 13.2 Skill tree synthesis preview & idempotent migration refund ---- */
void Sys256ComputeBuildPreview(int role, int difficultyVal, SysBuildPreview *out);
int  Sys256ApplyMigrationRefund(unsigned int receiptId, int refundGold);
int  Sys256MigrationRefundClaimed(unsigned int receiptId);

#endif /* CANITY_SYSTEM_256_H */
