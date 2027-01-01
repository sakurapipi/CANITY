/*
 * Canity — 存档层：SaveBlob 布局 + 读写 / 迁移 / 继续游戏
 *
 * 存档格式版本与结构定义集中在这里。
 */
#ifndef CANITY_SAVE_H
#define CANITY_SAVE_H

#include "airlock.h"
#include "protocol.h"
#include "common.h"
#include "cell_meta.h"
#include "map_rooms.h"
#include "hatch.h"
#include "relics.h"
#include "role_runtime_save.h"
#include "daily_candidate.h"
#include "balance_prototype_save.h"
#include "plan20_ledger.h"
#include "config_256.h"

#define SAVE_MAGIC 0x43414E32u   /* "CAN2" */
/* 存档**格式**版本。v5 在末尾追加了 HUD 详细度 / QTE 提示两个字段。
   v6 又在末尾追加：键位绑定表（ACT_COUNT 个 int）+ ECO/REST 两个新升级。
   读档时会按文件的**实际长度**判断是老版本还是新版本：
   老存档照样能读（新增字段取默认值），不用丢玩家进度。
   —— 参见 LoadSettings 里的迁移逻辑。 */
/* v28: 末尾追加 Dynamic Res + 通关记录；v25/v26/v27 都按前缀迁移。
   v27 及更早的存档没有这两个字段，读档时按文件长度取默认值。 */
/* v38 appends isolated mimic knowledge; all v37 field offsets stay unchanged. */
#include "vertical258.h"
#define SAVE_VERSION 50   /* v48: 2.56 RC1 append-only tail (rule/map version, staged bonus, segmented timers, anonymous run UID).
                           *   （0 = 老档 → 按标准难度；1/2/3 = 轻松/标准/硬核）
                           * v35：末尾追加 rngVersion（v34 及更早按旧 rand 序列重放）
                           * v34：末尾追加投掷物/信标/爆脸怪计数（v33 短档仍然可读） */
#define SAVE_CAND_COUNT 8 /* Shared candidate count for save and cloud backends. */
#define SAVE_SLOTS   3   /* v2.0：3 个存档槽 */
/* 测试时可以把存档路径换掉，避免覆盖玩家真正的存档 */
#ifndef SAVE_FILE
#define SAVE_FILE "canity.sav"
int SaveAwardTrainingGraduation(void);

int SaveAwardDailyClear(void);
int SaveHasDailyClear(unsigned date);
unsigned int SaveLastDailyClearReceipt(void);
int SaveCommitSettlement(int dailyClear);
/* Commit only a completed-run bank achievement; negative means no committed award. */
int SaveAwardSettlementBankAchievement(int idx);
#endif

/* 存档结果（UI 要显示）：0 = 还没试过，1 = 写成功，2 = 一个位置都写不进去。
   失败时 g_saveError 是 exe 目录那次的 Win32 错误码。 */
int SaveUsesPreviewProfile(void);
extern int  g_saveState;
extern int  g_saveError;
extern int  g_saveSlot;      /* v2.0：当前存档槽 0..2 */
extern char g_savePath[MAX_PATH];

/* ==================================================================
 * 2026-11-06（v2.4-alpha R9）：**存档序列化错误码**
 * 负数，和 SaveBackendWrite 返回的 Win32 正数错误码区分开。
 * ================================================================ */
#include "save_status.h"



/* ---- 存档分区后端（src/save/save_backend.c）----
   全工程**唯一**允许碰 canity*.sav 的地方。 */
int   SaveBackendWrite(const char* path, const void* data, size_t n); /* 0 = 成功 */
int SaveBackendPreserveRetiredStory(const char *path, char *archive, size_t capacity);
int SaveBackendPreserveVersion(const char* path,int version); /* 0 only after a recoverable original exists */
long  SaveBackendRead(const char* path, void* buf, size_t cap);       /* 字节数 / -1 */
void  SaveBackendUpload(const char* path);                            /* 交给 Steam 专区 */
void  SaveBackendSyncAll(void);                                       /* 云 <-> 本地 */
/* Shared structural validation; raw legacy blobs remain supported. */
int SaveValidateBytes(const void* data, size_t length);
int SaveValidateStatus(const void* data, size_t length);
int SaveStatusProtected(int status);
int SaveChunkSchemaSupported(unsigned short id,unsigned short schema);
/* Immutable, verified snapshots. Existing different bytes are never replaced. */
int SaveBackendKeepSnapshot(const char* base, const char* kind, const void* data,
                             size_t length, char* savedPath, size_t pathCapacity);
#ifndef CANITY_WEB
typedef struct {
    int from, to, version, hasRun, level, gold, bank, backup;
    double stamp;
} LegacyLaunchSlot;
typedef int (*LegacyLaunchOffer)(const LegacyLaunchSlot *slot);
enum { LEGACY_IMPORT_FAILED=-1, LEGACY_IMPORT_NONE=0, LEGACY_IMPORT_SAVED=1,
       LEGACY_IMPORT_UNREADABLE=2, LEGACY_IMPORT_FULL=3, LEGACY_IMPORT_SKIPPED=4 };
int SaveBackendRecover253(int manual, LegacyLaunchOffer offer);
#endif
int SaveBackendReadSlotChoice(double *stamp);
int SaveBackendWriteSlotChoice(int slot);
int SaveBackendRecoverDelete(int slot);
int SaveBackendDeleteSlot(int slot);
int SaveBackendCloudBlocked(int slot);
enum { SAVE_CLOUD_USE_LOCAL = 1, SAVE_CLOUD_USE_REMOTE = 2 };
/* Explicit user-choice entry point; never called by routine SaveGame. */
int SaveBackendResolveCloud(int slot, int choice);


/* 按「候选路径 i + 存档槽 slot」算路径（save.c 实现） */
const char* SavePathForSlot(int i, int slot, char* buf, size_t n);

typedef struct {
    unsigned int magic;
    int version;
    int gameVersion;      /* 写入时的 CANITY_VERSION_NUM，用来识别跨版本存档 */

    /* 设置 */
    int resIndex, fullscreen, fpsCap, scale, fov, vignette, showFps;
    float gamma, sens;

    /* 大厅进度 */
    int carryGold, upgBattery, upgSpeed, upgQuiet, upgSanity;
    int bestLevel;
    float volume;
    /* 进度 */
    int hasRun, level, fusesHeld, fusesNeeded, breakerOpen, breakerActive, searchedCount, nContainers;
    int flashlightOn;
    float sanity, battery, stamina, posX, posY, dirX, dirY, exitX, exitY, breakerX, breakerY, runTime;
    Container cont[MAX_CONTAINERS];
    int worldMap[MAP_HEIGHT][MAP_WIDTH];
    int explored[MAP_HEIGHT][MAP_WIDTH];

    /* v4 新增：以前这些状态没存，读档后会丢失 */
    int flares, bottles;                      /* 手上的投掷物数量 */
    int safeActive;                           /* 安全屋（花）是否存在 */
    float safeX, safeY;                       /* 安全屋位置 */
    int levelMod;                             /* 本层词条编号，-1 = 无 */
    float modSanityMul, modSpeedMul;          /* 词条修正系数 */
    int themeId;                              /* 关卡主题（墙/地贴图） */
    int nThrown;                              /* 场上投掷物个数 */
    Thrown thr[MAX_THROWN];                   /* 场上投掷物状态 */

    /* v5 新增：HUD 详细度与 QTE 提示档位。
       放在结构**末尾**是刻意的 —— 这样旧存档的字节完全对得上，
       读档时按文件长度就能判断是不是老版本（见 LoadSettings）。 */
    int hudDetail;
    int qteHint;

    /* v6 新增：键位绑定表 + 两个新升级（ECO/REST）。同样放末尾，
       v5 存档按文件长度识别后取默认键位与 0 级升级。 */
    int bindings[BINDING_SLOTS];   /* v8：固定 32 槽，加动作不再改布局 */
    int upgEco, upgRest;

    /* v7 新增：成就系统。放在结构末尾以保持兼容性。 */
    int achUnlocked[ACH_COUNT];
    int achProgress[ACH_COUNT];

    /* v8 新增：无尽模式进度。放在结构末尾以保持兼容性。 */
    int bestEndlessLevel;
    int bestEndlessScore;
    int isEndlessRunSaved;

    /* 应用 1.8.0 新增：技能树 / 核心 / keystone。
       测试版不做向后兼容：旧存档被 SAVE_VERSION 校验挡掉。 */
    int skillRank[26];
    int cores;
    int activeKeystone;
    int bestMainScore;
    int seenMonsters;      /* v1.8：怪物图鉴解锁位掩码 */
    /* ---- v9：以前没存的运行时进度 ---- */
    int bricks, acids, smokeBombs;
    unsigned int runSkillMask;
    int lang;              /* UI preference: 0 EN, 1 ZH, 2 follow system; unchanged layout. */
    int saveSlot;          /* v2.0：存档槽 0..2 */
    /* ---- v11：武器局外成长 ---- */
    int weaponRank[3];
    int weaponXp[3];
    /* ---- v13：v2.0 新系统 ---- */
    int   relicOwned[RELIC_COUNT];
    int   relicTotal;
    /* v8: bossLevel / bossMaxHp / bossDefeated 已从存档移除（BOSS 已删） */
    int   dailyMode, dailySeed;
    /* v7 第 ㊿ 轮：**每日任务的进度必须存盘**
       原来 s_daily 整个结构不进存档，开机首帧发现 !s_ready 就重新生成
       → 今天做了一半的进度、连击天数、完成标记全部归零
       → 「连续 7 天 +5,000」在正常开机关机的节奏下不可能达成。 */
    int   dailyGoalId, dailyGoalParam, dailyProgress, dailyDone, dailyStreak;
    int   campaignMode, campaignStage;
    int   firePots, gluePots, mirrors;
    int   bankStreak;
    float modBatteryMul, modShardMul, modNoiseMul;
    int weaponAttach[3][2];
    int attachOwned[10];
    int curWeapon;

    int runUltimate;

    /* ---- v2.3：武器能量（追加在末尾，老档读到 0，载入时补满） ---- */
    float energy;
    /* v3.0：局内改造树 / 强化必须存盘 ——
       原来重启后这两个全归零，但买它们的金币已经从 carryGold 扣掉了，
       等于每重启一次就吞掉玩家最多 5720 金币（数值审查 #4）。 */
    unsigned int benchOwnedSave;   /* 改造树位掩码 */
    int runUpgSave[5];   /* v7：4 -> 5（新增 WRENCH）。save.h 不包含 upgrade_run.h，这里写死 */             /* 强化 4 条线的等级 */
    /* v17：藏身点必须存盘 —— 否则读档后整层一个都没有（玩法审查 #3） */
    int hideSpotSaveCount;
    HideSpot hideSpotSave[6];
    int hiddenInSave;
    /* v18：安全屋每层限一次的三个标记必须存盘 ——
       原来它们是 shop.c 的文件级 static，读档后全回 -1，
       于是「在 6 层充过电 → 触发任一自动存档 → 退出重进」
       就能在同一层再免费充一次（审计报告商店 #5）。 */
    int safeHealLvSave;
    int safeChargeLvSave;
    int safeStaminaLvSave;
    /* v3.3：跨局累计的成就计数器必须存盘 ——
       原来 unlocked 是永久的，但这些计数器不进存档，
       关一次游戏进度就归零，成就永远解不开。 */
    int achFloorsNoLight, achFloorsFlawless, achFloorsPacifist, achFloorsFast;
    int achMapsExplored, achFusesRun, achLocksOpened;
    int achHideCount, achTotalThrown;
    float achCrankSecondsTotal, achLowSanitySeconds;
    /* v3.4 银行博弈：存款 / 历史最高 / 携带档位 必须存盘，
       否则关游戏就把银行存款丢了。 */
    int bankGoldSave;
    int bankHistMaxSave;
    int bankCarryPctSave;
    /* v6：**本局本金必须存盘** —— 它是 BankSettle 的利润基准：
         profit = carryGold - carryGold；死亡返还 35% 也按它算；
         金币招怪（GoldThreatMul）也读它。
       不存的话读档后 carryGold = 0 → 利润算成全额、死亡返还变 0、
       带钱招怪整条机制消失。 */
    int carryGoldSave;
    unsigned int dailyQuestDate, dailyLastCompletedDate;
    int dailySamples[8];
    int runPrincipalSave;
    int knockRunSave, throwHitRunSave, echoRunSave, dailyEscapeRunSave;
    int cleanFloorsSave, wardenFloorsSave;
    float doubleHuntSave;
    int fullHideSave;
    int lastRunGoldSave, lastRunKeptSave, lastRunCaughtSave;
    int extraSkillRanks[4];
    int shopRefreshFloorSave, shopRefreshUsedSave;
    int contractKindSave, contractLockedSave;
    float threatSave;
    int bestiaryKnowledge[18];
    /* v27：音乐音量独立于音效音量。追加在末尾，旧档读不到时回退到音效音量。 */
    float musicVolume;
    /* v28：这两个设置/进度原来根本没有进存档。
       · dynamicRes —— 历史字段，保留布局及旧值，不再驱动分辨率；
       · gameClearedSave —— 「通关过一局」的持久记录。无尽模式的解锁条件是
         `bestLevel >= 10 || gameWon`，而 main 模式在第 8 层就结束、
         bestLevel 永远到不了 10，所以唯一解锁途径 gameWon 只是运行时变量，
         重启后 Endless 从菜单里消失。 */
    int dynamicRes; /* LEGACY_RESERVED: v45 offset retained, no runtime setting. */
    int gameClearedSave;
    /* v29：局内强化第 6 条（小地图省电）。
       **不能直接放大 runUpgSave[5] → [6]** —— 它在结构体中间，
       一改就把后面所有字段整体挪 4 字节，v28 的旧档会全部错位。
       所以新字段只能追加在末尾，读档时单独调用 RunUpgLoadExtra()。 */
    int runUpgMinimapSave;
    /* ==================================================================
     * 2026-11-06（v2.4-rc）：**主题房间的重放种子**
     * ------------------------------------------------------------------
     * 房间是"刻进 worldMap"的，而 worldMap 本来就存在档里，
     * 所以房间的**墙**不需要额外保存。
     * 但 cellMeta（色调/声学）和 roomProps（家具 + 碰撞）是运行时数据 ——
     * 读档后必须重建，否则每一层重新载入都会变回"没有房间"。
     *
     * 做法：生成时把房间阶段的随机种子记下来，
     * 读档后用同一个种子在已恢复的 worldMap 上**重放一次**房间放置。
     * 房间放置是确定性纯函数（只吃 worldMap + 种子），所以结果一致。
     *
     * 老档（v29）里这两个字段读成 0 → 当作"无房间层"，不崩、不丢进度。
     * ================================================================== */
    int roomSeed;      /* 0=无房间；正数=旧布局；负数按范围区分紧凑v2/宽敞v3。 */
    int roomCount;     /* 本层房间数 */

    /* ==================================================================
     * 2026-11-06（v33）：**舱门是否已经用掉**
     * ------------------------------------------------------------------
     * 为什么只存一个位掩码而不是坐标：
     *   舱门的位置由 roomSeed 确定性重放得出，坐标不需要存；
     *   需要存的是"哪一扇已经触发过"。
     *   7 种舱门 → 7 位，一位一个种类。
     *
     * 为什么可以追加在**末尾**：
     *   它后面没有任何字段，所以老档（更短）读进来时这一位自然是 0，
     *   不需要再做一次布局重排 —— 这正是"新增字段永远追加在末尾"的用法。
     * ================================================================ */
    int hatchUsedMask;

    /* ==================================================================
     * 2026-11-06（v2.4.1 / v34）：**投掷物与爆脸怪计数**
     * ------------------------------------------------------------------
     * 用户实测 + 源码审计发现：这三类投掷物**从来没有进过存档** ——
     *   echoBolts / decoys / phaseBeacons
     * 于是「中途保存再继续」会静默丢光它们，而 flares/bottles/
     * smokeBombs/gluePots 是存着的，玩家看到的是「有的道具能留、
     * 有的道具消失」，很难判断是 bug。
     *
     * 为什么又是**追加在末尾**：
     *   它前面一个字段都不动 → v33 的短档读进来时这几项自然是 0
     *   （LoadSettings 里 g_save 先 memset 过），
     *   不需要任何迁移代码。这正是 AD-57 说的用法。
     *
     * jumperSpawnedRun：一局爆脸怪已经出过几只。
     *   不存的话读档会重置，玩家可以靠反复读档刷出超过 4 只。
     * ================================================================ */
    int echoBolts;          /* 回声弹 */
    int decoys;             /* 诱饵 */
    int phaseBeacons;       /* 相位信标（投掷物） */
    int jumperSpawnedRun;   /* 本局爆脸怪已生成次数（上限 JUMPER_MAX_PER_RUN） */

    /* ==================================================================
     * 2026-11-08（v35）：**随机数引擎版本**
     * ------------------------------------------------------------------
     * 关卡与房间布局是 (worldMap + roomSeed + RNG序列) 的函数，
     * 读档时会用同一个种子重放一遍。如果换了随机算法，老存档重放出来的
     * 房间就和玩家当年看到的**不一样** —— 门可能开在另一面墙上。
     *
     *   0 = 老档（本次之前），按 C 标准库 rand() 序列重放
     *   2 = 新档，按 xorshift32 重放（跨平台一致）
     *
     * 追加在末尾：v34 及更早的档读进来是 0，正是"旧序列"的语义，
     * 所以不需要额外的迁移分支。
     * ================================================================ */
    int rngVersion;

    /* 2026-11-08（v36）：难度档位（0/1/2）。追加在末尾，老档读成 0 = 轻松？
       不行 —— 0 是 EASY，老档会被判成"轻松"。
       所以这里存的是 **difficulty + 1**：0 = 老档（未设置 → 用标准），
       1/2/3 = 轻松/标准/硬核。 */
    int difficultyPlus1;

    /* ==================================================================
     * 2026-11-08（v37 / 第 7 轮）：**幽灵流派 4 个节点的等级**
     * ------------------------------------------------------------------
     * extraSkillRanks[4] 只装得下 26..29。新增 30..33 之后循环会写到
     * 数组外面（编译器直接报 UB）—— 这个字段必须追加在**末尾**，
     * 绝不能把中间那个数组改大（那会让后面所有字段偏移，老档全错位）。
     * ================================================================ */
    /* 2026-11-08（第 8 轮）：30..37 一共 8 个流派节点。
       这是 SaveBlob 的**最后一个字段**，加长不影响前面任何偏移。 */
    int archetypeRanks[12];   /* Stable v37 slots: player IDs 30..39; 40 internal, 41 reserved. */
    /* v38: entry 6 must not overlap the six-entry legacy knowledge array. */
    int bestiaryExtraKnowledge[3];
    int metaExpansionRanks[4]; /* v39: IDs 41..44, never overlays v37/v38 fields. */
    int bankRiskPlanPlus1; /* zero in old saves means STANDARD. */
    int commonSkillRanks[6]; /* v40: IDs 45..50, append-only. */
    int archivedJumperKnowledge[4]; /* old seen/escape/caught/floor history */
    int roomEventSpent;
    float restCooldownSave,refreshCooldownSave;
    unsigned commonRuntimeMask;
    int commonRuntimeFloor;
    int trainingGraduated; /* v41: profile reward, not run state. */
    int runMadness; /* v41: covenant persists only within this run. */
    int serviceUsesV42[3];
    int rewardFloorV42;unsigned escapeRewardMaskV42;int rhythmGoldV42;
    uint64_t benchOwnedV42;
    int decorV43;CellMeta cellsV43[MAP_HEIGHT][MAP_WIDTH];
    int propCountV43;RoomProp propsV43[MAX_ROOM_PROPS];
    int hatchCountV43;Hatch hatchesV43[MAX_HATCHES];
    int roomEventKindV43;float roomEventTimeV43;
    int collectorRunV44[3]; /* appearances, thefts, last attempted floor */
    /* v45 append-only: recoverable money and once-per-run counter, no prefix changes. */
    float moneyBagPositionsV45[MAX_MONEYBAG][3];
    int moneyBagAmountsV45[MAX_MONEYBAG];
    int collectorBountyV45;
    float collectorPositionV45[2];
    int counterKillUsedV45;
    /* v2.4.5-rc1 追加（仍然只在末尾，旧档按偏移判断是否存在）：
       Vertical Look 开关。审计发现它只活在进程内存里，重启就丢。 */
    int pitchLook;
    ProtocolRun protocolRunSave;
    ProtocolProfile protocolProfileSave;
    /* The aligned v47 trailer begins after the EXACT v46 struct, including padding. */
    uint64_t migratedFromV47;
    int fuseRefundV47;
    struct {
        RoleRuntimeWire role;
        DailyCandidateWire daily;
        PrototypeWire trial;
        P20LedgerState ledger;
        float ghost[4];
    } candidateRun;
    /* v48 append-only trailer: strictly after the exact v47 SaveBlob layout. */
    struct {
        unsigned int tailMagic;
        int ruleVersion;
        int mapGenVersion;
        int floorSeed256;
        int noDirectSupplyStreak;
        int repairUsesRun;
        int stagedFloorBonus;
        unsigned int stagedFloorMask;
        float hideSegmentTime;
        float hideOutsideTime;
        float mapDrainElapsed;
        float mapDrainCool;
        int floorLightUsed;
        unsigned int runUidLo;
        unsigned int runUidHi;
        int settleCommitted;
    } v48;
    Airlock257 v49; /* Independent chamber pose; world position remains on a legal tile. */
    unsigned serviceFlags257, serviceFloor257;
    Circuit257 circuit257;
    /* v50: 8-byte boundary preserves any trailing v49 struct padding. */
    union { StorySave258 spatial; uint64_t alignment; } v50;
} SaveBlob;
/* Preview 6 region/atlas consistency, validated before restore. */
int P6StationRequired(const SaveBlob *saved);
int AirP6CompatibleSave(const AirStationWireP6 *in,const SaveBlob *saved);
int P6StationLocalCompatible(const AirStationWireP6 *in,const SaveBlob *saved, uint32_t floor,uint32_t seed,uint32_t region);

#define CANITY_256_TAIL_MAGIC 0x32353631u

/* ==================================================================
 * 2026-11-06（v2.4-alpha R12）：**仅测试用的序列化钩子**
 * ------------------------------------------------------------------
 * ExtSaveFile / SaveFileBytes 在 save.c 里是 static。
 * 要验证「未知块经过真实读写流程仍然保留」，必须能针对内存字节
 * 走一遍真实的捕获 → 重建逻辑，而不是再造一套测试专用的序列化。
 * 所以只把这两个 static 原样导出，行为完全一致。
 *
 * 生产代码不应调用它们 —— 正式写盘走 SaveGame / SaveSettingsOnly。
 * ================================================================ */
int SaveTestSerialize(const SaveBlob* blob, unsigned char** out);   /* >0 长度，<0 SAVE_ERR_* */
int SaveTestDeserialize(const void* buf, long n, SaveBlob* out);
void SaveTestClearReadOnly(void);   /* 仅测试用：复位只读标志 */
const SaveBlob* SaveTestBlob(void);  /* 仅测试用：最近一次载入的 blob */    /* 1 成功，0 失败（看 g_saveError） */


/* 写当前进度（游戏中 / 退出时） */
void SaveGame(void);
int SaveInventoryOrder(void);
/* 启动时只读设置；返回是否还有可继续的进度 */
int LoadSettings(void);
int SaveSelectSlot(int slot);
int SaveEvolutionCanPersist(void);
/* 把存档里的进度灌回运行时 */
void RestoreUsableHideSpots(void);
void ContinueRun(void);
/* 存档里是否还有一局可继续（训练局退出后恢复菜单用） */
int SaveHasPendingRun(void);
int SaveRecoveredFromBackup(void);
int SavePendingFloor(void);
int SavePendingThreatTier(void);
int SavePendingStory(void);
int SavePendingStorySurvival(void);
int SaveRetiredStoryPending(void);
const char* SaveRetiredStoryArchiveName(void);
int SaveConfirmRetiredStory(void);
int SavePendingRole(void);
void SaveStoryEntry(void);
int SaveRetryStory(void);
void DeleteSave(void);

int SaveAwardTrainingGraduation(void);
int SaveUnlockRole(int role);
int SaveRiskPreference(void);
int SaveHubSkills(void);
/* 2026-11-16：存档诊断（只读记录，写入 canity_save.log）。 */
void SaveDiag(const char* fmt, ...);
/* Actual diagnostics destination, or empty when no writable sink was found. */
extern char g_saveLogPath[MAX_PATH + 32];

#endif /* CANITY_SAVE_H */
