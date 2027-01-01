/* Three-path meta constellation (bank gold), separate run drafts, and stable skill IDs.
 * 40 player nodes include ORIGIN; SELFTEST is metadata only. Three archetypes point
 * north / southwest / southeast; shared nodes bridge the interior. Existing ranks
 * survive topology changes. Owned keystones remain compatible with old saves.
 */
#ifndef CANITY_SKILLS_H
#define CANITY_SKILLS_H

#include "common.h"

/* ------------------------------------------------------------------ */
/* 局外技能树                                                          */
/* ------------------------------------------------------------------ */
typedef struct {
    const char* name;      /* 显示名（英文，和游戏其它 UI 一致） */
    const char* desc;      /* 一行说明 */
    int branch;            /* 0=A 潜行 1=B 续航 2=C 反击 3=跨支 */
    int maxRank;           /* 3 = 普通节点，1 = keystone */
    int cost[3];           /* 每级花费金币；keystone 只用 cost[0] */
    int coreCost;          /* 购买需要多少核心（0 = 不需要） */
    int prereq;            /* 前置技能 id，-1 = 无 */
    int isKeystone;        /* 1 = keystone（全局只能持有 1 个） */
} SkillDef;

extern const SkillDef skillDefs[];
extern int skillRank[SKILL_COUNT];
extern int cores;              /* 核心货币 */
extern int activeKeystone;     /* 当前持有的 keystone id，-1 = 无 */

/* 技能树网格坐标（v2 节点式 UI 用）
 *   3 列 × 5 行：行 0..3 = 分支内层（第 4 行是分支 keystone），行 4 = 跨支 keystone
 *   这是一个**填满的矩形**，所以四向导航永远不会落到空位。
 */
#define SKILL_GRID_COLS 4   /* v2.0：3→4 列 */
#define SKILL_GRID_ROWS 5
int SkillNodeCol(int id);                    /* -1 = 非法 id */
int SkillNodeRow(int id);
int SkillNodeIdAt(int col, int row);         /* 越界返回 -1 */
/* v6 网状：边查询（UI 画连线用） */
int SkillEdgeCount(int id);
int SkillEdgeNeighbor(int id, int i);
/* 2026-11-08（审计 P1-3）：SkillIsCrossNode 无定义，已删。
 * 跨支节点由 isKeystone + SkillEdgeCount 表达。 */
/* v6 辐射布局：按方向找最近的节点（0上 1下 2左 3右） */
int SkillNavNearest(int from, int dir);
/* v6：节点里显示用的短名（详情条仍用全名） */
const char* SkillShortName(int id);
int SkillNodesLit(void);
int SkillIsPlayerFacing(int id);
const char* SkillDisplayName(int id);
const char* SkillDisplayDescription(int id);
int SkillFindByName(const char* query);
int SkillPremonition(void);
int SkillInnerEye(void);
float SkillCounterCooldownRate(void);
float SkillDecoyHoldSeconds(void);
int SkillClampRank(int id, int rank);
void SkillInitOnce(void);
float SkillGoldMul(void);
float SkillCrateGoldMul(void);
float SkillExtractMul(void);
/* 2026-11-09（第 4 轮）：把全部技能登记进内容中枢（幂等） */
void SkillRegister(void);

/* Returns the refunded amount, zero when empty, or -1 on save failure. */
int SkillResetAll(void);

/* 查询 */
int SkillCanEquipInProfile(int id);
int SkillRankPercent(int id,int rank);
int SkillRankPrice(int id,int zeroBasedRank);
void SkillRestoreLegacyCredit(int encoded);
int SkillCaptureLegacyCredit(void);
int SkillMetabolismEnabled(void);
int SkillMetabolismToggle(void);
void SkillRestoreMetabolism(int enabled);
float SkillMetabolismLoss(float loss);
int SkillCost(int id);                       /* 下一级花费，-1 = 已满 */
int SkillArchetype(int id); /* 0 ghost, 1 raider, 2 counter, -1 shared */
const char* SkillArchetypeName(int branch, int chinese);
int SkillBranchPoints(int branch);           /* 该分支已投入点数 */
int SkillKeystoneUnlocked(int id);           /* 分支点数是否够 */
int SkillCanBuy(int id);                     /* 是否可以买（点数/前置/核心/keystone 上限） */
int SkillBuy(int id);                        /* 执行购买，返回 1 = 成功 */
/* ==================================================================
 * 2026-11-08（第 6 轮）：**换王冠要花钱**
 * ------------------------------------------------------------------
 * 之前 SkillSwitchKeystone() 不扣任何东西 —— 买下 8 个王冠后切换全免费，
 * 所有人都拥有全部玩法，分支变成装饰。
 * 头注释还写着"花 3 核心"，但核心货币在 v3.4 已废弃（cores 恒为 0）。
 *
 * 定价 2,000 金 ≈ 单局收入（2,433）的 82%：肉痛但不锁死。
 * ================================================================ */
#define SKILL_SWITCH_COST 2000
int SkillSwitchKeystone(int id);             /* 换 keystone：花 SKILL_SWITCH_COST 金 */
int SkillSwitchable(int id);                 /* 是否处于"可以花钱换过去"的状态 */
int SkillOwned(int id);                      /* 是否已拥有（>=1 级） */
const char* SkillName(int id);

/* 局外效果查询：把 rank 换算成运行时倍率/加成 */
float SkillNoiseMul(void);        /* 冲刺脚步噪声倍率 */
float SkillSearchNoiseMul(void);  /* 翻箱噪声倍率 */
/* v2.8：原本 Hub 的 6 项基础升级折进技能树节点，每级给属性 */
int   SkillBatteryAdd(void);    /* SIPHON      +25 电量上限/级 */
float SkillSpeedAdd(void);      /* LIGHT STEP  +3%  移速/级 */
float SkillCalmMul(void);       /* REST        -10% 理智流失/级 */
int   SkillsAllMaxed(void);     /* 所有普通节点满级（成就用） */         /* 安全屋回智加成 */

/* ---- 机制型技能（v2.5：替换掉原来的纯数值样板节点） ---- */
int   SkillPwrSiphonAdd(void);        /* 低电涓流：每秒回电，0 = 没这技能 */
int   SkillPwrSiphonActive(void);
float SkillPwrSiphonSanityMul(void);  /* 低电期间理智流失倍率 */
float SkillCrankWalkPenalty(void);    /* 边摇边走时的移速惩罚，0 = 不能边摇边走 */
float SkillGhostStepNoiseMul(void);   /* 关灯时脚步噪声倍率（0 = 完全无声） */
int   SkillScavenger(void);           /* 翻箱额外掉投掷物 */
float SkillScavengerShardMul(void);   /* 金币收入倍率 */

int   HasKeystone(int id);

/* v2.0 新节点效果 */

int   SkillCartoUnlock(void);
int   SkillShortcutAvailable(void);
/* SECOND WIND grants sprint grace; the retired revival hook is removed. */

/* ------------------------------------------------------------------ */
/* 局内技能                                                            */
/* ------------------------------------------------------------------ */
enum {
    IRK_INSTANT = 0,   /* 即时补给 */
    IRK_PASSIVE,       /* 被动 */
    IRK_RULE,          /* 规则（稀有） */
    IRK_ULTIMATE       /* 大招（一局一个） */
};

typedef struct {
    const char* name;
    const char* desc;
    int kind;          /* IRK_* */
    int rarity;        /* 0=普通 1=稀有 */
    const char* nameZh;   /* v2.9：中文名（原来只有英文，三选一整页是英文） */
    const char* descZh;   /* v2.9：中文描述 */
} InRunDef;

extern const InRunDef inRunDefs[INRUN_COUNT];
extern unsigned int runSkillMask;   /* 已获得的局内技能位掩码 */
extern int runSkillCount;
extern int runUltimate;             /* 已拿的大招 id，-1 = 无 */

void RunSkillsReset(void);
int  RunSkillOwned(int id);
int  RunSkillPickable(int id, int level);   /* 该层是否允许出现在候选里 */
void RunSkillTake(int id);

/* 局内技能的效果倍率（没拿就是 1.0 / 0） */
float RunNoiseMul(void);
float RunSpeedMul(void);       /* v2.2 技能的移速代价 */
float RunCrankNoiseMul(void);
float RunSearchNoiseMul2(void);
int   RunBatteryCapDelta(void);
float RunWrenchCooldownMul(void); /* Cooling rig; final wrench floor remains 5s. */
float RunCrankTimeMul(void);
float RunSearchTimeMul(void);
float RunBatteryDrainMul(void);
int   RunStaminaAdd(void);
float RunDamageTakenMul(void);
float RunSanityGainMul(void);
float RunDarkSpeedAdd(void);
int   RunFuseLess(void);
int GrowthFuseRequirement(int base,int smithMayReduce);
int GrowthFuseBenefits(void);
void GrowthRestoreFuseBenefits(int flags);
float GrowthFuseCrateScale(void);
void GrowthClaimLightFuse(void);
const char *GrowthCardDescription(int id);
int GrowthCanSkipFloor(int floor);
int GrowthGeneratedLanding(void);

/* 自检：返回 0 = 通过 */
int SkillsSelfTest(void);

/* ===== v3.4 新增机制查询（方案 v5 §4.2）===== */
int   SkillSpareCellMaxed(void);   /* 备用电池：摇电 +55 且快 30% */
float SkillCrankBonus(void);       /* 摇电一次给多少电量 */
float SkillCrankTimeMul(void);     /* 摇电所需时间倍率 */
int   SkillGhostSilent(void);      /* 鬼步满级：关灯时脚步完全无声 */

/* ==================== v3.0 逃生向效果（统一入口） ==================== */
int   PlayDeadAvailable(void);   /* 假死可用（技能树或改造树） */
int   SilentRunOwned(void);      /* 静音冲刺 keystone */
float QuietSoleMul(void);        /* 静底：走路噪音 */
int SkillLegacyFuseRefund(int rawRank);
void BalanceGhostCapture(float out[4]);
int BalanceGhostRestore(const float in[4]);
void BalanceGhostReset(void);
void BalanceGhostTick(float dt,int moving);
int BalanceGhostSuppressFootstep(void);
float ThickHideMul(void);        /* 厚皮：被抓扣理智 */

/* Additional progression queries implemented by skills.c. */
int SkillRaiderGambleOwned(void);

int SkillGhostStepOwned(void);

int SkillGhostLandOwned(void);

int SkillRaiderPawnOwned(void);

int SkillGhostBreathRank(void);

int SkillRaiderPowerOwned(void);

int SkillGhostFormOwned(void);

int SkillCounterBackOwned(void);

int SkillCounterKillOwned(void);

int SkillCounterFreeOwned(void);

float SkillNodeX(int id);

float SkillNodeY(int id);

#endif /* CANITY_SKILLS_H */
