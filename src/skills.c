/*
 * Canity — 技能系统实现（数据表 + 纯逻辑）
 *
 * 数值来源：docs/终极方案_v2.md（冻结版）
 *   普通节点 100 / 500 金币（两级）
 *   分支 keystone 2000 金币 + 1 核心
 *   跨支 keystone 1400 金币 + 2 核心
 *   9×600 + 3×2000 + 3×1400 = 15600 金币，9 核心 —— 约 34 局主线
 */
#include "common.h"
#include "protocol.h"
#include "lang.h"
#include "achievements.h"
#include "bench.h"
#include "entity.h"
#include "run_stats.h"
#include "state.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "skills.h"
#include "content_db.h"
#include "upgrade_run.h"
#include "save.h"
#include "wallet.h"
#include "plan20_prototypes.h"
#include "daily_candidate.h"
#include "system_256.h"
#include "airlock.h"
#include "environment_256.h"

/* ------------------------------------------------------------------ */
/* 局外表                                                            */
/* ------------------------------------------------------------------ */
/* 分支顺序必须与 SK_* 枚举一致（common.h）
 * v2：前置改成**同列链式** —— 上一行没点亮就买不了下一行。
 *     这样技能树里画出来的竖线才有真实含义（不是你随便点，是真的有路）。 */
const SkillDef skillDefs[] = {
    /* ---- 列 0：静（噪声的时与地） ---- */
    {"LINKED SILENCE", "Link two dampeners with a quiet corridor; maximum span 6/8/10 cells",                          0, 3, {400,2600,3900},       0, 25, 0},
    {"QUIET LID",    "Searching makes NO noise at max rank", 0, 3, {1300,2600,3900}, 0, 0, 0},
    {"GHOST STEP",   "In darkness, rank I reduces step noise 35%, rank II 70%, and rank III silences it.", 0, 3, {1300,2600,3900}, 0, 1, 0},
    {"EMERGENCY SUPPLY", "After escaping a pursuit, hide for one stone per floor. Not available in Daily or B-17.", 0, 1, {4500,0,0},  1, 2, 0},
    /* ---- 列 1：筹（风险与经济） ---- */
    {"SIPHON",       "Light off: refill to 25% at 2/3/4 per second, with 20% extra sanity drain and +25 maximum battery per rank",                          1, 3, {400,2600,3900},       0, 25, 0},
    {"CRANK WALK",   "Crank while walking; movement penalty drops to 20/12/6%", 1, 3, {1300,2600,3900}, 0, 4, 0},
    {"CATCH YOUR BREATH", "After 3s in cover recover 6/9/12 sanity once per floor; passive drain falls 10% per rank",                          1, 3, {1300,2600,3900},       0, 5, 0},
    {"METABOLISM",   "Backpack toggle: enable above 30% charge. Spend 3 battery per sanity, covering half of passive drain; stops at 20%.",    1, 1, {4500,0,0}, 0, 6, 0},
    /* ---- 列 2：隐（藏匿与脱身） ----
       v3.0：整列重做。原来 4 个节点全是伤害（HEAVY HAND / STAGGER /
       TYPE WORK / RELOAD RHYTHM），无战斗后完全无效。
       换成逃生玩法的核心：怎么躲、怎么脱身。 */
    {"COVER SCOUT", "Mark hiding spots within 4/6/8 cells on the minimap", 2, 3, {400,2600,3900}, 0, 25, 0},
    {"SIGNAL BREAK", "Wrench hits cancel hunter evolution signals for 4/6/8 seconds",                          2, 3, {1300,2600,3900},       0, 8, 0},
    {"SALVAGE POCKETS", "Find an extra throwable in eligible supply cases; crate gold x0.75/0.90/1.00", 2, 3, {1300,2600,3900}, 0, 9, 0},
    {"PLAY DEAD",    "Once per run: escape a grab",        2, 1, {4500,0,0},  1, 10, 0},
    /* ---- 列 3：途（整局形状） ---- */
    {"CARTO", "Reveal the breaker and nearest hiding spot; rank 2 senses hunter direction while hidden", 3, 2, {2000,3900,0}, 0, 0, 0},
    {"POLARIZED GUIDE", "After prism blindness, a light beast investigates the hit point for 0.6s per rank",                        3, 3, {1300,2600,3900},       0, 12, 0},
    {"FUSE SMITH",   "Fuse floors: need -1 (min 2); circuit: master warm-up 0.65s; eligible timed controls 15% faster when no count discount.", 3, 1, {1300,0,0}, 0, 13, 0},
    {"SHORTCUT",     "Skip one non-boss level per run",    3, 1, {4500,0,0}, 0, 14, 0},
    /* ---- 第 5 行：跨支 keystone（全局只持有一个） ---- */
    {"SILENT RUN",   "Sprinting makes no noise; maximum stamina is 30% lower", 0, 1, {3900,0,0},  2, 32, 1},
    {"GREED",   "Gold x1.5, gold threat tier +2", 1, 1, {3900,0,0},       0, 36, 1},
    {"SECOND WIND",  "After recovering from empty stamina to 20%, sprint free for 3s. Passive recovery near powered exits -50%.", 2, 1, {3900,0,0},       0, 39, 1},
    {"LIGHTLESS",      "Start with light off; movement noise -25%", 3, 1, {3900,0,0},       0, 31, 1},

    /* ==================================================================
     * v7 第 58 轮：**补回被 git checkout 冲掉的 6 个节点**
     * ==================================================================
     * common.h 的枚举一直有 26 个（含 SK_ORIGIN），SKILL_COUNT = 26，
     * 但 git 回滚把表恢复成只剩 20 条 —— 后 6 条全是零初始化：
     *     skillDefs[20..25].name == NULL
     * 节点循环里 sprintf(nm, "%s", SkillShortName(id)) 会拿到 NULL，
     * 直接访问 0 地址 -> **切到 Hub 必崩**。
     *
     * 这 6 个函数我是按枚举名和分支表重建的，数值取和同层节点一致。
     * ================================================================ */
    {"SILENT DEAL",   "Crates are silent; crate gold +50%",        5, 1, {2500,0,0},    0, 26,    0},
    {"GOLDEN ESCAPE", "Escape bonus +50%",                        5, 1, {2500,0,0},    0, 20,    0},
    {"APPRENTICE",    "Cranking noise -50%, walking penalty halved",    5, 1, {2500,0,0},    0, 9,    0},
    {"GRID RECLAIMER", "Activating a power tower returns one prism, subject to inventory capacity",5, 1, {2500,0,0},    0, 22,     0},
    {"POCKET SOLVENT", "Use emergency web solvent from inventory without equipping or binding it",               5, 1, {2500,0,0},    0, 2, 0},
    {"ORIGIN",        "The center. Light this to unlock the net.",5, 1, {0,0,0},       0, -1,           0},
    {"GREEDY HAND", "Gold +20% per rank, THREAT +1 per rank", 4, 3, {1300,2000,2250},0, 5,0},
    {"RETRIEVAL LINE", "Magnetic split bags land 1/3, 2/3, then all the way back to you", 4, 3, {1300,2000,2250},0, 26,0},
    {"GAMBLER", "10% per rank chance for double crate gold", 4, 3, {1300,2000,2250},0, 27,0},
    {"DESPERATE", "Below 30 sanity: move +4% per rank", 4, 3, {1300,2000,2250},0, 28,0},
    /* ---- 2026-11-08（第 7 轮）：幽灵流派 GHOST ---- */
    {"BREATH SYNC", "After 2s still, halves passive sanity drain for 12/20s", 0, 2,
     {2600,3900,0}, 0, 3, 0},
    {"SHADOW STEP", "Sprinting inside smoke makes no sound", 0, 1,
     {3200,0,0}, 0, 30, 0},
    {"SILENT LAND", "After standing 3s, your next 3s of steps are silent", 0, 1,
     {3900,0,0}, 0, 31, 0},
    {"FORMLESS", "Retired outside the isolated Silent Shift trial. No purchase needed for Silent Run. Respec refunds legacy owners.", 0, 1,
     {4500,0,0}, 0, 32, 1},
    /* ---- 2026-11-08（第 8 轮）：掠夺者流派 RAIDER ---- */
    {"PAWN", "Below 30 sanity: hold Pawn for 0.6s or double-tap F8. Once per floor spend 75 carried gold to recover up to 20 sanity.", 1, 1,
     {2600,0,0}, 0, 29, 0},
    {"GAMBLER II", "Crate gold is 50% doubled, 50% nothing", 1, 1,
     {3200,0,0}, 0, 34, 0},
    {"GOLD POWER", "Each gold tier gives +1.5% move speed (cap +20%)", 1, 1,
     {4500,0,0}, 0, 35, 1},
    /* ---- 2026-11-08（第 9 轮）：反击者流派 COUNTER ---- */
    {"BREAK FREE", "Each valid web struggle removes 0.75s instead of 0.5s; natural release unchanged", 2, 1,
     {2600,0,0}, 0, SK_SLIP, 0},
    {"RETALIATE", "After taking a hit: +30% move speed for 3s", 2, 1,
     {3200,0,0}, 0, 37, 0},
    {"COUNTERKILL", "Once per run: repel the scavenger when it grabs you", 2, 1,
     {4500,0,0}, 0, 38, 1},

    {"SELFTEST", "自检节点", 4, 1, {1000,0,0}, 0, -1, 0},
    {"COMPOSURE WINDOW", "After a hit, retaliation briefly suspends passive sanity drain", 2,1,{2600,0,0},0, 37,0},
    {"CLEAN BREAK", "A successful wrench knockback grants a one-second speed burst", 2,1,{2600,0,0},0, 38,0},
    {"READ THE OPENING", "Wrench cooldown recovers 50% faster near a stunned hunter", 2,1,{3200,0,0},0, 42,0},
    {"FALSE OPENING", "A shattered decoy distracts its hunter for four extra seconds", 2,1,{3900,0,0},0, 43,0},

    {"LIGHT RESERVE","Emergency supply also recovers a Glow Stick",3,1,{1800,0,0},0, 3,0},
    {"BACKUP SPARK","Once per floor, an empty battery gains twelve charge",3,1,{1600,0,0},0, 4,0},
    {"EXIT MEMORY","Powering the breaker reveals the exit sector",3,1,{1900,0,0},0, 15,0},
    {"HIDDEN RECOVERY","Once per floor, hide still for three seconds to recover twenty stamina",3,1,{1800,0,0},0, 8,0},
    {"CELL RESERVE","Emergency supply also restores up to 8 battery",3,1,{2100,0,0},0, 45,0},
    {"SILENT CRANK","Cranking below 25% battery makes no sound",3,1,{2000,0,0},0, 7,0},
};

typedef char skillDefs_count_check[(sizeof(skillDefs)/sizeof(skillDefs[0]) == SKILL_COUNT) ? 1 : -1];

/* ==================================================================
 * v7 第 67 轮：编译期断言，防止技能表再次少一半
 * ==================================================================
 * 上一轮表里只有 20 条而 SKILL_COUNT = 26，后 6 条零初始化、
 * name == NULL，sprintf("%s", NULL) 在运行时崩。
 * C 不会为此报错 —— 但这一行会。
 * ================================================================== */
typedef char SKILL_DEF_COUNT_CHECK[(
    sizeof(skillDefs) / sizeof(skillDefs[0]) == (unsigned)SKILL_COUNT) ? 1 : -1];



/* ---- 技能树网格：4 列 × 5 行 ----
   id 规则：列 c 行 r（r<4）→ c*4 + r；第 5 行 → 16 + c */
/* v6：**和新布局 kSkillPos 严格对齐**
     id 0..15 → 列 c 第 r 行（c = id/4, r = id%4）
     id 16    → SILENT RUN，横跨四列（用列 4 表示，不占网格格）
     id 17    → WEATHERMAN，列 0 第 5 行
     id 18    → LAST RES，  列 1 第 5 行
     id 19    → SALVAGE，   列 2 第 5 行
   原来 16..19 一律当成「第 5 行列 0..3」，导致方向键导航跳错节点。 */
static const unsigned char kNodeCol[] = {
    0,0,0,0,  1,1,1,1,  2,2,2,2,  3,3,3,3,  4, 0,1,2,  4,4,4,4,4,  4, 4,4,4,4,
 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    6,6,6,6,
};
static const unsigned char kNodeRow[] = {
    0,1,2,3,  0,1,2,3,  0,1,2,3,  0,1,2,3,  0, 4,4,4,  1,2,3,4,0,  4, 0,1,2,3,
 0, 1, 2, 3, 0, 1, 3, 0, 1, 2,
    0,1,2,3,
};

int SkillNodeCol(int id) {
    if ((unsigned)id >= sizeof(kNodeCol)/sizeof(kNodeCol[0])) return -1;
    return (int)kNodeCol[id];
}

int SkillNodeRow(int id) {
    if ((unsigned)id >= sizeof(kNodeRow)/sizeof(kNodeRow[0])) return -1;
    return (int)kNodeRow[id];
}

int SkillNodeIdAt(int col, int row) {
    if (col < 0 || col >= SKILL_GRID_COLS) return -1;
    if (row < 0 || row >= SKILL_GRID_ROWS) return -1;
    /* v6：第 5 行（row 4）只有列 0/1/2 有节点 → 17 / 18 / 19；列 3 空 */
    if (row == 4) {
        if (col == 0) return 17;        /* WEATHERMAN */
        if (col == 1) return 18;        /* LAST RES   */
        if (col == 2) return 19;        /* SALVAGE    */
        return -1;                      /* 列 3 第 5 行没有节点 */
    }
    return col * 4 + row;               /* 列内：0..15 */
}


int skillRank[SKILL_COUNT] = {0};
int cores = 0;   /* v3.4：**已废弃** —— 货币合并成一个「金币」。
                    变量保留只为存档兼容（永远 0），实际花费走 bankGold。 */
int activeKeystone = -1;

/* ------------------------------------------------------------------ */
/* 查询                                                               */
/* ------------------------------------------------------------------ */
typedef char player_skill_range_check[(SK_GEN_SELFTEST == 40 && SKILL_PLAYER_COUNT == SKILL_COUNT-1) ? 1 : -1];

int SkillIsPlayerFacing(int id) { return id>=0 && id<SKILL_COUNT && id!=SK_GEN_SELFTEST && SkillCanEquipInProfile(id); }


int SkillClampRank(int id, int rank) {
    if (id<0 || id>=SKILL_COUNT || id==SK_GEN_SELFTEST || rank < 0) return 0;
    return rank > skillDefs[id].maxRank ? skillDefs[id].maxRank : rank;
}

/* v46 rank must be read before SkillClampRank: this function never mutates a wallet. */
int SkillLegacyFuseRefund(int rawRank) {
    static const int refund[] = {0, 0, 2600, 6500};
    return rawRank >= 0 && rawRank <= 3 ? refund[rawRank] : -1;
}

int SkillCanEquipInProfile(int id) {
    return id!=SK_GHOST_FORM || Plan20TrialProfile(P20_GHOST_STEP);
}
/* Never rewrite old prices: they are the basis for verified pre-preview entitlements. */
static int legacyRefundDelta;
int SkillRankPercent(int id,int rank){
    if(id<0||id>=SKILL_COUNT||rank<0||rank>=skillDefs[id].maxRank)return 0;
    int base=skillDefs[id].cost[rank];
    return (base>=3900||skillDefs[id].isKeystone)?90:
           (base>=2400 || (rank>0 && base>=1600))?75:60;
}
int SkillRankPrice(int id,int rank){
    int percent=SkillRankPercent(id,rank);if(!percent)return 0;
    return ((skillDefs[id].cost[rank]*percent+2500)/5000)*50;
}
static int maximumLegacyDelta(void){
    int n=0;
    for(int id=0;id<SKILL_COUNT;++id)for(int r=0;r<SkillClampRank(id,skillRank[id]);++r)
        n+=skillDefs[id].cost[r]-SkillRankPrice(id,r);
    return n;
}
/* Reserved archetypeRanks[11] is outside the stable ID map. One aggregate is sufficient:
   the only refund operation resets every rank in a single wallet/save transaction. */
void SkillRestoreLegacyCredit(int encoded){
    int limit=maximumLegacyDelta();
    legacyRefundDelta=encoded==0?limit:encoded>0&&encoded-1<=limit?encoded-1:0;
}
int SkillCaptureLegacyCredit(void){return 1+legacyRefundDelta;}
int SkillCost(int id) {
    if (!SkillIsPlayerFacing(id) || !SkillCanEquipInProfile(id)) return -1;
    const SkillDef* d = &skillDefs[id];
    int r = SkillClampRank(id, skillRank[id]);
    if (r >= d->maxRank) return -1;
    int c = SkillRankPrice(id,r);
    return c > 0 ? c : -1;
}

int SkillArchetype(int id) {
    if (!SkillIsPlayerFacing(id) || id == SK_ORIGIN) return -1;
    if (id <= 3 || id == 16 || id == 19 || (id >= 30 && id <= 33)) return 0;
    if ((id >= 4 && id <= 7) || id == 17 || (id >= 26 && id <= 29) || (id >= 34 && id <= 36)) return 1;
    if ((id >= 8 && id <= 11) || id == 18 || (id >= 37 && id <= 39) || (id>=SK_COUNTER_COMPOSE && id<=SK_COUNTER_FEINT)) return 2;
    return -1;
}
const char* SkillArchetypeName(int branch, int chinese) {
    static const char* en[] = {"GHOST", "RAIDER", "COUNTER", "SHARED"};
    static const char* zh[] = {"幽灵", "掠夺者", "反击者", "通用"};
    if (branch < 0 || branch > 2) branch = 3;
    return chinese ? zh[branch] : en[branch];
}
int SkillBranchPoints(int branch) {
    int n = 0;
    for (int i = 0; i < SKILL_COUNT; i++) {
        if (!SkillIsPlayerFacing(i)) continue;
        const SkillDef* d = &skillDefs[i];
        if (SkillArchetype(i) != branch) continue;
        if (d->isKeystone) continue;      /* keystone 本身不计入 "投入点数" */
        n += SkillClampRank(i,skillRank[i]);
    }
    return n;
}

int SkillKeystoneUnlocked(int id) {
    if (!SkillIsPlayerFacing(id)) return 0;
    const SkillDef* d = &skillDefs[id];
    if (!d->isKeystone) return 1;
    int branch = SkillArchetype(id);
    return branch < 0 || SkillBranchPoints(branch) >= SKILL_POINTS_FOR_KEYSTONE;
}

int SkillOwned(int id) {
    if (!SkillIsPlayerFacing(id)) return 0;
    return skillRank[id] > 0;
}

const char* SkillName(int id) {
    if (id < 0 || id >= SKILL_COUNT) return "?";
    return skillDefs[id].name;
}

int SkillCanBuy(int id) {
    if (!SkillIsPlayerFacing(id)) return 0;
    const SkillDef* d = &skillDefs[id];
    int cost = SkillCost(id);
    if (cost < 0) return 0;                                  /* 已满 */
    /* v6 **价格要合起来校验** —— 原来「金币够」和「核心折金够」分别判，
       2500 金币买 DECOY(2000 + 1核×1000) 会扣成 -500，
       HUD 显示负数，之后所有购买被拒。 */
    int total = cost + (d->coreCost > 0 ? d->coreCost * GOLD_PER_CORE : 0);
    /* v6 **局外购买扣银行** —— 技能树只能从主菜单进，那时 bankGold 恒为 0
       （BankSettle 末尾清零、只有开局才填），所以原来 20 个节点全都
       NOT ENOUGH GOLD，整条局外成长线是装饰。用 bankGold 当钱包。 */
    {  if (bankGold < total) return 0; }
    /* One visible incoming edge is the sole prerequisite. */
    if (d->prereq >= 0 && skillRank[d->prereq] <= 0) return 0; /* 前置未点 */
    if (d->isKeystone) {
        if (!SkillKeystoneUnlocked(id)) return 0;            /* 分支点数不足 */

    }
    return 1;
}

int SkillBuy(int id) {
    if (!SkillCanBuy(id)) return 0;
    const SkillDef* d = &skillDefs[id];
    int cost = SkillCost(id);
    /* v6：一次性扣总价（从银行扣，见 SkillCanBuy） */
    { 
      { 
        if (!WalletSpendBank(cost + (d->coreCost > 0 ? d->coreCost * GOLD_PER_CORE : 0))) return 0; }   /* v7：走钱包，不许直扣 */
      if (bankGold < 0) bankGold = 0; }
    skillRank[id]++;
    if (d->isKeystone) activeKeystone = id;
    return 1;
}

/* 换 keystone：把当前那个卸下来（不退金币），花 3 核心，再照原价买新的。
 * 之前没有这条路 —— 玩家第一次选了 keystone 就永远换不掉，设计上是死的。 */
extern int bankGold;   /* v7：货币统一后技能树花银行金币 */

int SkillSwitchable(int id) {
    return id>=0 && id<SKILL_COUNT && skillDefs[id].isKeystone && SkillOwned(id) && SkillCanEquipInProfile(id) && activeKeystone!=id;
}
/* ==================================================================
 * 2026-11-08（第 7 轮）：幽灵流派的四个效果查询
 * ------------------------------------------------------------------
 * 共享"静止计时"（game.c 的 ghostStillT）。前三个是行为改变，
 * 第四个（无形）是王冠：隐身 + 移速 -25% 作为代价。
 * ================================================================ */
int SkillGhostBreathRank(void) { return skillRank[SK_GHOST_BREATH]; }
/* 第 8 轮：掠夺者三件 */
int SkillRaiderPawnOwned(void)   { return skillRank[SK_RAIDER_PAWN] > 0; }
int SkillRaiderGambleOwned(void) { return skillRank[SK_RAIDER_GAMBLE] > 0; }
int SkillRaiderPowerOwned(void) { return HasKeystone(SK_RAIDER_POWER); }

/* 第 9 轮：反击者三件 */
int SkillCounterFreeOwned(void) { return skillRank[SK_COUNTER_FREE] > 0; }
int SkillCounterBackOwned(void) { return skillRank[SK_COUNTER_BACK] > 0; }
int SkillCounterKillOwned(void) { return HasKeystone(SK_COUNTER_KILL); }

static int metabOn;
int SkillMetabolismEnabled(void){
    if(metabOn && (!SkillOwned(SK_METAB) || battery<=BatteryMax()*.20f))metabOn=0;
    return metabOn;
}
void SkillRestoreMetabolism(int enabled){metabOn=enabled && SkillOwned(SK_METAB);}
int SkillMetabolismToggle(void){
    if(metabOn){metabOn=0;return 0;}
    if(SkillOwned(SK_METAB) && battery>BatteryMax()*.30f)metabOn=1;
    return metabOn;
}
float SkillMetabolismLoss(float loss){
    float reserve=BatteryMax()*.20f;
    if(!SkillMetabolismEnabled() || battery<=reserve){metabOn=0;return loss;}
    float paid=fminf(fmaxf(0,loss)*.5f,(battery-reserve)/3.f);
    battery=fmaxf(reserve,battery-paid*3.f);
    if(battery<=reserve+.00001f)metabOn=0;
    return loss-paid;
}
int SkillGhostStepOwned(void)   { return skillRank[SK_GHOST_STEP] > 0; }
int SkillGhostLandOwned(void)   { return skillRank[SK_GHOST_LAND] > 0; }
int SkillGhostFormOwned(void) { return HasKeystone(SK_GHOST_FORM); }


int SkillSwitchKeystone(int id) {
    if (!SkillSwitchable(id)) return 0;
    /* ==================================================================
     * 2026-11-08（第 6 轮）：**换王冠要花钱**
     * ------------------------------------------------------------------
     * 原来这里只有两行、不扣任何东西 —— 买下 8 个王冠之后切换全免费，
     * 最终所有人都拥有全部玩法，5 条分支变成装饰。
     *
     * 定价 2,000 金 ≈ 单局收入（2,433）的 82%：肉痛但不至于锁死。
     * 资金检查与扣款都走 wallet（项目规定：花钱只走那一个入口）。
     * ================================================================ */
    {


        if (!WalletCanPayBank(SKILL_SWITCH_COST)) return 0;
        if (!WalletSpendBank(SKILL_SWITCH_COST)) return 0;
    }
    activeKeystone = id;
    return 1;
}

/* ------------------------------------------------------------------ */
/* 局外效果换算                                                        */
/* ------------------------------------------------------------------ */
/* ==================================================================
 * v7 第 53 轮：**HasKeystone 恒为 0 —— 8 个节点买了没效果**
 * ==================================================================
 * activeKeystone 只在 isKeystone == 1 时赋值，
 * 而取消「全局只能持有一个 keystone」后整张表 isKeystone 全是 0。
 * → SK_SILENTRUN / SK_SALVAGE / SK_SHORTCUT / SK_LASTRESORT
 *   SK_PLAYDEAD / SK_METAB / SK_DECOY / SK_FUSE_LESS 全部失效，
 *   按卡片价累加约 66,500 金。
 * 现在改成「买过就算」。
 * ================================================================ */
int HasKeystone(int id) { return SkillOwned(id) && (!skillDefs[id].isKeystone || activeKeystone==id); }

/* v3.4 **机制化** —— QUIET LID（静盖）：
   原来 3 级共 -75% 噪音，玩家感知不到。
   现在：1~2 级给 -40%/-70%，**满 3 级直接完全无声**（走路零噪音）。
   从「数值」变成「质变」—— 满级之后你可以贴着怪走。 */
float SkillNoiseMul(void) {
    float m=1.0f;
    if(HasKeystone(SK_SALVAGE))m*=0.75f;
    return m;   /* 1 级 -40%，2 级 -80% */
}
/* v3.4 **机制化** —— GHOST STEP（鬼步）：
   原来 -30%/级，现在**满级完全无声**。
   「翻箱子不出声」是个真机制：可以从怪背后翻。 */
float SkillSearchNoiseMul(void) {
    int r = skillRank[SK_SEARCHNOISE];
    if (r >= 3) return 0.0f;          /* 满级：翻箱零噪音 */
    return SkillOwned(SK_SILENTDEAL) && !Plan20PrototypeEnabled(P20_SEALED) ? 0.0f : 1.0f - 0.30f*(float)r;
}


/* ---- v2.8：Hub 的 6 项基础升级折进技能树 ------------------------------
   每个普通节点 3 级，每级同时给「机制」和一项「基础属性」，
   这样属性上限和原来 3 级基础升级完全一致，而玩家只需要看一套界面。 */

/* ==================================================================
 * 2026-11-06（用户要求"技能树的数值也做点调整"）
 * ------------------------------------------------------------------
 * 前提下限从 100 提到 150，所以"每级 +20"的相对价值被稀释了
 * （3 级从 +60% 掉到 +40%）。
 * → 每级 +20 改成 +25：满级 +75/150 = +50%，和原来 +60/100 的
 *   手感接近，但不会让上限虚高。
 * ================================================================ */
int SkillBatteryAdd(void) {                 /* SIPHON    +25/级（原 +20） */
    return 25 * skillRank[SK_BATTERY];
}
float SkillSpeedAdd(void) {
    /* 2026-11-06（用户要求"技能树做点数值微调，机制不要改"）：
       QUITE STEP +2%/级 -> +3%/级；深层还 +4%（濒死加成保持不变）。
       地图变大之后移动距离变长，+2% 几乎感觉不到。 */

    return sanity<30.0f ? 0.04f*skillRank[SK_DESPERATE] : 0.0f;
}
/* ===== v3.4 新增的三个机制查询（方案 v5 §4.2 局外树）===== */

/* SPARE CELL 备用电池：满级时摇电一次 +55，且摇电时间 -30%
   原来只是「电量上限 +20」，玩家根本感觉不到。 */
int SkillSpareCellMaxed(void) {
    return (skillRank[SK_BATTERY] >= 3) ? 1 : 0;
}
float SkillCrankBonus(void) {
    /* 摇电一次给多少电量：基础 38（2026-11-06：32 -> 38，上限涨到 150 后
       32 只补 1/5，太抠），满级 62。 */
    return SkillSpareCellMaxed() ? 62.0f : 38.0f;
}
float SkillCrankTimeMul(void) {
    /* 摇电所需时间倍率：满级 -30% */
    return SkillSpareCellMaxed() ? 0.70f : 1.0f;
}

/* GHOST STEP 满级：关着手电时脚步声完全消失。
   原来 -12% 耗电，玩家感知不到。 */
int SkillGhostSilent(void) {
    return (skillRank[SK_GHOSTSTEP] >= 3) ? 1 : 0;
}

/* CARTO 制图：满级开局直接标出安全屋 + 配电箱 */
float SkillCalmMul(void) {                  /* REST       -10%/级 */
    return fmaxf(.50f,1.0f - 0.10f * (float)SkillClampRank(SK_REST,skillRank[SK_REST]));
}

/* 「全满级」成就：keystone 不参与（全局只能持有一个） */
int SkillsAllMaxed(void) {
    for (int i = 0; i < SKILL_COUNT; i++) {
        if (!SkillIsPlayerFacing(i)) continue;
        if (skillDefs[i].isKeystone) continue;
        if (skillRank[i] < skillDefs[i].maxRank) return 0;
    }
    return 1;
}

/* ---- 机制型技能（v2.5 起替换掉原来的纯数值节点） ---- */

/* POWER SIPHON：电量低于 25% 时自动涓流回电，代价是理智流失加快 */
int SkillPwrSiphonAdd(void) {
    if (skillRank[SK_BATTERY] <= 0) return 0;
    return 1 + SkillClampRank(SK_BATTERY,skillRank[SK_BATTERY]);          /* 2 / 3 点每秒 */
}
int SkillPwrSiphonActive(void) {
    return skillRank[SK_BATTERY] > 0;
}
float SkillPwrSiphonSanityMul(void) {
    return skillRank[SK_BATTERY] > 0 ? 1.20f : 1.0f;
}

/* CRANK WALK：边移动边摇电，移速惩罚随等级减轻 */
float SkillCrankWalkPenalty(void) {
    int r = skillRank[SK_CRANK];
    if (r <= 0) return 0.0f;                    /* 0 = 没这个技能，摇电时不能动 */
    if (r >= 3) return 0.06f;                   /* 3 级几乎不减速 */
    return (r >= 2) ? 0.12f : 0.20f;
}

/* GHOST STEP：关灯时脚步噪声减少 / 完全消失，代价是耗电更快 */
float SkillGhostStepNoiseMul(void) {
    int r = skillRank[SK_GHOSTSTEP];
    if (r <= 0) return 1.0f;
    return r>=3?0:r==2?.30f:.65f;              /* 1 级减半，2 级完全无声 */
}

/* HEAVY HAND：满蓄力（>=0.85）额外伤害，代价是蓄力更慢 */



/* SCAVENGER：翻箱额外掉一件投掷物，代价是金币收入变少 */
int SkillScavenger(void) {
    return skillRank[SK_SLIP] > 0 ? 1 : 0;
}
float SkillScavengerShardMul(void) {
    int r = skillRank[SK_SLIP];
    if (r <= 0) return 1.0f;
    if (r >= 3) return 1.0f;                    /* 满级没有金币惩罚了 */
    return (r >= 2) ? 0.90f : 0.75f;
}

/* ------------------------------------------------------------------ */
/* 局内技能                                                            */
/* ------------------------------------------------------------------ */
const InRunDef inRunDefs[INRUN_COUNT] = {
    /* 即时（5） */
    {"SPARE CELL", "+45 battery now", IRK_INSTANT, 0, "备用电池", "立即 +45 电量"},
    {"STONE SUPPLY", "+1 stone", IRK_INSTANT, 0, "投石补给", "立即 +1 投石"},
    {"GLOW STICK SUPPLY", "+1 glow stick", IRK_INSTANT, 0, "照明补给", "立即 +1 荧光棒"},
    {"MED KIT", "+25 sanity now", IRK_INSTANT, 0, "急救包", "立即 +25 理智"},
    {"GOLD BAG", "+40 carried gold", IRK_INSTANT, 0, "金币袋", "+40 携带金币"},
    /* 被动（7，均带轻代价） */
    {"LIGHT FOOT", "Noise -20%, speed -3%", IRK_PASSIVE, 0, "轻步", "噪声 -20%，移速 -3%"},
    {"FAST CRANK", "Crank -25% time, noise +15%", IRK_PASSIVE, 0, "快摇", "摇电时间 -25%，噪声 +15%"},
    {"FAST SEARCH", "Search -25% time, noise +10%", IRK_PASSIVE, 0, "快手", "翻找时间 -25%，噪声 +10%"},
    {"SAVER", "Drain -15%, cap -5", IRK_PASSIVE, 0, "节能", "耗电 -15%，电量上限 -5"},
    {"LONG WIND", "Stamina +25, heal -10%", IRK_PASSIVE, 0, "长气", "体力 +25，治疗 -10%"},
    {"THICK HIDE", "-35% sanity loss on Sound Hunter/Scavenger grabs", IRK_PASSIVE, 1, "厚皮", "被听声鬼或清道夫抓到时，理智损失 -35%"},
    /* 规则（3，稀有） */
    {"WIDE PULSE", "Jammer radius +0.5 cells", IRK_RULE, 1, "广域脉冲", "断路脉冲半径 +0.5格"},
    {"DARK WALK", "Off-light +12%, drain +10%", IRK_RULE, 1, "暗行", "关灯移速 +12%，流失 +10%"},
    {"LIGHT FUSES", "This and later non-grid floors: -1 fuse if above 2; crate gold -10% only on discounted floors.", IRK_RULE, 1, "省保险丝", "本层及后续非电网层需求大于2时减少1枚；仅实际减需层的箱内金币少10%。"},
    /* 大招（2，一局一个，第 5 层后进池） */
    {"SIGNAL JAM", "Stop hunters for 6 seconds; costs 8 sanity", IRK_ULTIMATE, 1, "讯号干扰", "追捕者停止6秒，消耗8理智"},
    {"RELOCATION", "Move the primary hunter to a distant free tile", IRK_ULTIMATE, 1, "空间挪移", "将首只听声鬼移至远处可通行位置"},

    /* ---- v2.0 新增 8 张（16 -> 24） ---- */
    {"FIELD REPAIR", "+35 battery, -5 sanity", IRK_INSTANT, 0, "现场维修", "+35 电量，-5 理智"},
    {"NERVE SHOT", "+15 sanity, -10 battery", IRK_INSTANT, 0, "镇定剂", "+15 理智，-10 电量"},
    {"PACK RAT", "+2 stones, +30 carried gold", IRK_INSTANT, 0, "囤积者", "+2 投石，+30 携带金币"},
    {"OIL CAN", "+25 battery, +20 stamina", IRK_INSTANT, 0, "油壶", "+25 电量，+20 体力"},
    {"LUCKY FUSE", "+1 fuse held", IRK_INSTANT, 0, "幸运保险丝", "+1 持有保险丝"},
    {"DUST COATING", "Reveal dust lasts 4 seconds longer", IRK_PASSIVE, 0, "长效显尘", "显形附尘持续时间 +4秒"},
    {"COOLING RIG", "Wrench cooldown -15%, minimum 5 seconds", IRK_PASSIVE, 0, "散热支架", "扳手冷却 -15%，最终不少于5秒"},
    {"STATIC SHOCK", "Stun hunters for 8 seconds", IRK_ULTIMATE, 1, "静电冲击", "追捕者硬直8秒"},
    /* v2.4.1 第 10 轮 */
    {"BIOLUMINESCENCE", "Landed glow sticks heal sanity nearby", IRK_PASSIVE, 0,
     "生物荧光", "落到地上的荧光棒会缓慢恢复附近理智"},
};

unsigned int runSkillMask = 0u;
int runSkillCount = 0;
int runUltimate = -1;

void RunSkillsReset(void) {
    runSkillMask = 0u;
    runSkillCount = 0;
    runUltimate = -1;
}

int RunSkillOwned(int id) {
    if (id < 0 || id >= INRUN_COUNT) return 0;
    return (runSkillMask >> id) & 1u;
}

int RunSkillPickable(int id, int level) {
    if (id < 0 || id >= INRUN_COUNT) return 0;
    if (RunSkillOwned(id)) return 0;                        /* 一局每个只能拿一次 */
    const InRunDef* d = &inRunDefs[id];
    if (d->rarity == 1 && level < 5) return 0;              /* 稀有第 5 层后才出 */
    if (d->kind == IRK_ULTIMATE) {
        if (level < 5) return 0;                            /* 大招第 5 层后 */
        if (runUltimate >= 0) return 0;                     /* 一局只能拿一个 */
    }
    return 1;
}

void RunSkillTake(int id) {
    if (id < 0 || id >= INRUN_COUNT) return;
    if (RunSkillOwned(id)) return;
    runSkillMask |= (1u << id);
    runSkillCount++;
    if (inRunDefs[id].kind == IRK_ULTIMATE) runUltimate = id;
}

/* ---- 效果倍率 ---- */
float RunNoiseMul(void) {
    return RunSkillOwned(IR_LIGHTFOOT) ? 0.80f : 1.0f;
}
float RunCrankTimeMul(void) {
    return RunSkillOwned(IR_FASTCRANK) ? 0.75f : 1.0f;
}
float RunSearchTimeMul(void) {
    return RunSkillOwned(IR_FASTSEARCH) ? 0.75f : 1.0f;
}
float RunBatteryDrainMul(void) {
    float m = 1.0f;
    if (RunSkillOwned(IR_SAVER)) m *= 0.85f;
    if (RunSkillOwned(IR_DARKWALK)) m *= 1.10f;
    return m;
}
/* v2.0：新被动 */

/* v2.2：局内技能的**代价**（描述里写了但从来没实现）。
   原来 LIGHT FOOT / IRON SKIN / FAST CRANK / FAST SEARCH / SAVER /
   SILENT BOTTLE 的负面效果全是废纸，等于纯白给。 */
float RunSpeedMul(void) {
    float m = 1.0f;
    if (RunSkillOwned(IR_LIGHTFOOT)) m *= 0.97f;   /* "speed -3%" */
    return m;
}
float RunCrankNoiseMul(void) {
    return RunSkillOwned(IR_FASTCRANK) ? 1.15f : 1.0f;   /* "noise +15%" */
}
float RunSearchNoiseMul2(void) {
    return RunSkillOwned(IR_FASTSEARCH) ? 1.10f : 1.0f;  /* "noise +10%" */
}
int RunBatteryCapDelta(void) {
    return RunSkillOwned(IR_SAVER) ? -5 : 0;             /* "cap -5" */
}



float RunWrenchCooldownMul(void) {
    return RunSkillOwned(IR_TOOLCOOLING) ? 0.85f : 1.0f;
}

int RunStaminaAdd(void) {
    return RunSkillOwned(IR_LONGWIND) ? 25 : 0;
}
float RunDamageTakenMul(void) {
    /* v3.0：再乘上局内「角色抗性」强化（每级 -10%） */
    return ThickHideMul() * RunUpgResistMul();
}
float RunSanityGainMul(void) {
    return RunSkillOwned(IR_LONGWIND) ? 0.90f : 1.0f;
}

float RunDarkSpeedAdd(void) {
    return RunSkillOwned(IR_DARKWALK) ? 0.12f : 0.0f;
}
static int fuseBenefits;
void GrowthRestoreFuseBenefits(int flags){fuseBenefits=flags&3;}
int GrowthFuseBenefits(void){return fuseBenefits;}
int GrowthFuseRequirement(int base,int smithMayReduce){
    fuseBenefits=0;
    if(smithMayReduce && SkillOwned(SK_FUSE_LESS) && base>2){--base;fuseBenefits|=1;}
    if(RunFuseLess() && base>2){--base;fuseBenefits|=2;}
    return base<2?2:base;
}
float GrowthFuseCrateScale(void){return !grid257.count && (fuseBenefits&2)?.9f:1.f;}
void GrowthClaimLightFuse(void){
    if(!grid257.count && !breakerOpen && fusesNeeded>2){--fusesNeeded;fuseBenefits|=2;}
}
const char *GrowthCardDescription(int id){
    if(id==IR_LUCKYFUSE && CircuitIsolated())
        return Tr("Spare fuse: Sprint + Interact at the master to damp noise; safe window 76-90% to 73-93%.",
                  "备用丝：总闸按冲刺键加交互装入，噪声降低，安全区间76–90%扩大到73–93%。");
    return id>=0 && id<INRUN_COUNT?Tr(inRunDefs[id].desc,inRunDefs[id].descZh):"";
}
int RunFuseLess(void) {
    return RunSkillOwned(IR_LIGHTFUSE) ? 1 : 0;
}

/* ------------------------------------------------------------------ */
/* 自检                                                                */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/* v2.0 新节点效果                                                     */
/* ------------------------------------------------------------------ */

/* EXECUTIONER：目标 <25% 血时伤害 +80% */


/* SALVAGE：死亡时保留 50% 待上缴金币 */
/* 2026-11-08（第 13 轮）：SkillSalvageKeep 是常量桩（全工程零调用），已删 */

/* CARTOGRAPHER：开局揭示安全屋 / 配电箱 */
int SkillCartoUnlock(void) {
    return skillRank[SK_CARTO] > 0 ? 1 : 0;
}

/* SHORTCUT：每局可以跳过一个非 Boss 层 */
int GrowthCanSkipFloor(int floor){
    if(!SkillShortcutAvailable()||shortcutUsed||campaignMode||!runInProgress||floor<1||floor>=INT_MAX-1)return 0;
    if(floor==currentLevel && bossLevel)return 0;
    if(!isEndlessRun && (floor>=Sys256RunLastFloor() || Env256IsFinalContainmentFloor(floor)))return 0;
    return !isEndlessRun || floor%5!=0;
}
int SkillShortcutAvailable(void) {
    return SkillOwned(SK_SHORTCUT) && !protocolRun.story && !dailyMode && !trainingMode;
}

/* LAST RESORT：理智归零时免死一次 */


/* TYPE WORK：武器伤害类型（0 = 不启用，1..3 = 砍/钝/金币） */


/* RELOAD RHYTHM：每第 3 次命中无视护甲 */


int SkillsSelfTest(void) {
    int fail = 0;

    /* 1) 总成本必须等于 SKILL_TOTAL_COST（4 列 20 节点，方案冻结值） */
    int total = 0; int coreTotal = 0;
    for (int i = 0; i < SKILL_COUNT; i++) {
        if (!SkillIsPlayerFacing(i)) continue;
        coreTotal += skillDefs[i].coreCost;
        for (int r = 0; r < skillDefs[i].maxRank; r++) total += SkillRankPrice(i,r);
    }
    if (total != SKILL_TOTAL_COST + (SkillIsPlayerFacing(SK_GHOST_FORM)?SkillRankPrice(SK_GHOST_FORM,0):0)) fail |= 1;
    if (coreTotal != SKILL_TOTAL_CORES) fail |= 2;

    /* 2) 前置 id 必须合法且成环检测（简单：不能自己依赖自己） */
    for (int i = 0; i < SKILL_COUNT; i++) {
        if (!SkillIsPlayerFacing(i)) continue;
        int p = skillDefs[i].prereq;
        if (p >= SKILL_COUNT || p == i) fail |= 4;
    }

    /* 3) v6：**取消「全局只能持有一个 keystone」后，isKeystone 必须全为 0**。
       原来断言「数量 = 8」，而数据表把「上一节点 id」误写进这一列（值 1..14），
       累加出 81，一旦接线必然失败 —— 这也是它一直没被接线的原因之一。 */
    for (int i = 0; i < SKILL_COUNT; i++) {
        if (!SkillIsPlayerFacing(i)) continue;
        if (skillDefs[i].isKeystone != 0 && skillDefs[i].isKeystone != 1) fail |= 8;
    }

    /* 4) 局内技能：普通 >= 8、稀有 >= 4、大招 2 */
    int rare = 0, ult = 0;
    for (int i = 0; i < INRUN_COUNT; i++) {
        if (inRunDefs[i].rarity == 1) rare++;
        if (inRunDefs[i].kind == IRK_ULTIMATE) ult++;
    }
    if (rare < 4) fail |= 16;
    if (ult != 3) fail |= 32;

    return fail;
}

/* ==================== v3.0 逃生向效果（统一入口） ====================
 * 两个来源会叠加：
 *   ① HUB 技能树（skillRank[]，跨局持久）
 *   ② 局内三选一（runSkillMask，每局重置）
 * 这里把它们 OR 起来，调用方只问一次。
 * ================================================================== */

/* 屏息：藏身时被发现概率（越小越难被发现） */

/* 静面：追捕者在藏身点旁放弃速度（越大放弃越快） */


/* 脱身：脱离视线多久后隐身（技能树 SLIP AWAY 从 3 秒降到 2 秒） */

/* 假死：由局外技能树提供。 */
int PlayDeadAvailable(void) {
    if (SkillOwned(SK_PLAYDEAD)) return 1;
    return 0;
}

/* 静音冲刺（keystone SILENT RUN）：冲刺不再产生噪音 */
int SilentRunOwned(void) {
    return HasKeystone(SK_SILENTRUN);
}

/* 静底（局内 QUIET SOLE）：走路噪音 -25% */
float QuietSoleMul(void) {
    return 1.0f; /* FIXED_RESULT: retired hidden dust-footstep bonus; callers remain neutral. */
}

/* 冷血（局内 COLD BLOOD）：理智流失 -20% */


/* 厚皮（局内 THICK HIDE）：被抓扣理智 -35% */
float ThickHideMul(void) {
    return RunSkillOwned(IR_ARMOR) ? 0.65f : 1.0f;
}


/* ==================================================================
 * v7 第 53 轮：**补回 8 个技能树函数**
 * ==================================================================
 * 这几个函数在 git checkout 时被回滚掉了（教训：这个项目有大量
 * 未提交改动，绝对不能用 `git checkout -- <file>` 回滚）。
 *
 * 按调用点的语义重写：
 *   SkillNodeX/Y     归一化坐标（-1..1），UI 乘 SK_WX/SK_WY 得像素
 *   SkillEdgeCount   这个节点有几条出边
 *   SkillEdgeNeighbor 第 i 条出边连到谁
 *   SkillNavNearest  方向键导航（0=上 1=下 2=左 3=右）
 *   SkillShortName   小地图/HUD 用的缩写
 *   SkillNodesLit    已点亮的节点数
 *   SkillInitOnce    一次性初始化
 * ================================================================ */

/* --- 归一化坐标：按分支角度 + 行半径排成放射网 --- */
/* ==================================================================
 * v7 第 57 轮：**归一化坐标必须是 0..1，不是 -1..1**
 * ==================================================================
 * 契约在 ui.c 的 SkillWorldPos：
 *     *wx = SkillNodeX(id) * SK_WX * 6.0f;
 * 注释写明「把 0..1 映射到世界坐标」，而且给了间距要求：
 *     归一化间距 0.10 → 世界 0.60·SK_WX，而节点宽 0.55·SK_WX
 *     → 间距 0.10 才不重叠
 *
 * 我上一版返回 -1..1，半径也只有 0.19 递进，
 * 结果节点飞出画布 / 重叠 / 画线时坐标爆炸 → 切 Hub 直接崩。
 *
 * 这一版严格按契约：
 *   中心 (0.5, 0.5)，5 条枝按 72° 分布
 *   行半径 0.12 / 0.22 / 0.32 / 0.42 / 0.50（间距 0.10）
 *   联动节点（branch 4）半径 0.30，靠中
 * ================================================================ */
/* ==================================================================
 * 2026-11-08（第 5 轮）：**技能树半径表 —— 显式常量，代码与工具同源**
 * ------------------------------------------------------------------
 * 旧值 0.18 + 0.17*row（最大 0.86）在默认缩放 0.78 下有 7 个节点出界。
 * 新约束（节点 90x58px、窗口半高 356、标题+详情条占 30）：
 *     r × 561.6 + 29 ≤ 326   →   r ≤ 0.53
 * 所以辐条压到 0.50 以内；王冠/内环靠**角度错开 36°** 而不是靠更远半径。
 *
 * tools/skill_layout_check.py 直接读这三个数 —— 改布局必须两个一起改，
 * 否则自检会失真（已经踩过一次）。
 * ================================================================ */

/* ==================================================================
 * 2026-11-08（用户实机反馈）：**技能树布局改成显式坐标表**
 * ------------------------------------------------------------------
 * 之前用"椭圆 + 角度 + 半径"公式算位置：
 *   · 横向被 WX/WY 压扁，相邻簇必然贴住 → 玩家说"连在一起"
 *   · 后画的方框填色会盖掉邻居的文字 → 出现"空白方框"
 *   · 公式和自检工具各算一遍，永远对不上
 *
 * 现在是一张 40 项的常量表（8 列 × 5 行网格）：
 *   水平间距 ≈120px，垂直 ≈76px；方框 90×58 → 留 30 / 18px 空隙。
 * 工具直接读这张表，不可能再各算一遍。
 * ================================================================ */
/* Triangular constellation: north GHOST, southwest RAIDER, southeast COUNTER. */
static const float kNodeNX[SKILL_COUNT] = {
    0.50000f, 0.50000f, 0.50000f, 0.50000f, 0.36144f, 0.22287f, 0.04473f, -0.07305f,
    0.63856f, 0.77713f, 0.91569f, 1.05426f, 0.31000f, 0.31000f, 0.31000f, 0.31000f,
    0.50000f, -0.88564f, 1.60851f, 0.69000f, 0.09617f, -0.02161f, 0.95527f, 1.07305f,
    0.69000f, 0.50000f, 0.08431f, -0.05426f, -0.19282f, -0.33138f, 0.50000f, 0.50000f,
    0.50000f, 0.50000f, -0.46995f, -0.60851f, -0.74708f, 1.19282f, 1.33138f, 1.46995f,
    0.50000f, 1.18096f, 1.50952f, 1.62730f, 1.74508f, 0.69000f, 0.37330f, 0.31000f,
    0.62670f, 0.69000f, -0.19083f
};

/* Triangular constellation: north GHOST, southwest RAIDER, southeast COUNTER. */
static const float kNodeNY[SKILL_COUNT] = {
    0.34000f, 0.18000f, 0.02000f, -0.14000f, 0.58000f, 0.66000f, 0.54346f, 0.61146f,
    0.58000f, 0.66000f, 0.74000f, 0.82000f, 0.24400f, 0.10800f, -0.02800f, -0.16400f,
    -0.94000f, 1.30000f, 1.14000f, -0.55600f, 0.95254f, 1.02054f, 0.54346f, 0.61146f,
    -0.07600f, 0.50000f, 0.74000f, 0.82000f, 0.90000f, 0.98000f, -0.30000f, -0.46000f,
    -0.62000f, -0.78000f, 1.06000f, 1.14000f, 1.22000f, 0.90000f, 0.98000f, 1.06000f,
    0.50000f, 1.11254f, 0.86346f, 0.93146f, 0.99946f, -0.23600f, 0.79254f, -0.30000f,
    0.79254f, -0.37200f, 0.67946f
};

void SkillNodeNorm(int id, float* nx, float* ny) {
    if (!nx || !ny) return;
    *nx = 0.5f; *ny = 0.5f;
    if (id < 0 || id >= SKILL_COUNT) return;
    *nx = kNodeNX[id];
    *ny = kNodeNY[id];
}

float SkillNodeX(int id) {
    float nx, ny;
    SkillNodeNorm(id, &nx, &ny);
    return nx;
}



float SkillNodeY(int id) { float nx,ny; SkillNodeNorm(id,&nx,&ny); return ny; }

/* --- 邻接：同枝上一行 → 本节点；本节点 → 同枝下一行 --- */
/* 连线：每个节点连自己的前置（没有前置就连中心） */
int SkillEdgeCount(int id) {
    if (!SkillIsPlayerFacing(id) || id==SK_ORIGIN) return 0;
    return 1;
}

int SkillEdgeNeighbor(int id,int edge) {
    if(!SkillIsPlayerFacing(id) || id==SK_ORIGIN || edge!=0)return SK_ORIGIN;
    int p=skillDefs[id].prereq;return p>=0?p:SK_ORIGIN;
}

/* --- 方向键导航：在候选里挑方向最接近、距离最近的 --- */
int SkillNavNearest(int from,int direction) {
    if(!SkillIsPlayerFacing(from) || direction<0 || direction>3)return SK_ORIGIN;
    float dx=direction==2?-1:direction==3?1:0,dy=direction==0?-1:direction==1?1:0;
    for(int pass=0;pass<2;pass++) {
        int best=from;float score=1e9f;
        for(int id=0;id<SKILL_COUNT;id++) {
            if(id==from || !SkillIsPlayerFacing(id))continue;
            if(pass==0 && skillDefs[id].prereq!=from && skillDefs[from].prereq!=id)continue;
            float vx=SkillNodeX(id)-SkillNodeX(from),vy=SkillNodeY(id)-SkillNodeY(from);
            float distance=sqrtf(vx*vx+vy*vy);if(distance<.001f)continue;
            float dot=(vx*dx+vy*dy)/distance;if(dot<.3f)continue;
            float cost=distance/(dot*dot);
            if(cost<score){score=cost;best=id;}
        }
        if(best!=from)return best;
    }
    return from;
}

/* ==================================================================
 * 2026-11-08（实机反馈）：**补一张真正的短名表**
 * ------------------------------------------------------------------
 * 原来这里直接 `return skillDefs[id].name;` —— "短名"是假的。
 * 节点框约 90px 宽、小号字 8px/字符，只能放 ~10 字符，
 * 于是 SECOND WIND / GREEDY HAND / GOLDEN ESCAPE 全被截成 `SEC..`/`GRE..`。
 *
 * 现在每个名字 ≤ 6 字符（"SILENT"/"START"/"SCENT" 是 6），
 * 详情条仍然显示全名 —— 全名没有丢。
 * ================================================================ */
static const char* kShortNames[SKILL_COUNT] = {
    "LINK", /*  0 */
    "QUIET", /*  1 */
    "GHOST", /*  2 */
    "HUSH", /*  3 */
    "SIPHON",/*  4 */
    "CRANK", /*  5 */
    "REST",  /*  6 */
    "METAB", /*  7 */
    "BREATH",/*  8 */
    "SIGNAL", /*  9 */
    "LOOT",  /* 10 */
    "DEAD",  /* 11 */
    "CARTO", /* 12 */
    "GUIDE", /* 13 */
    "FUSE",  /* 14 */
    "CUT",   /* 15 */
    "SILENT",/* 16 */
    "GREED", /* 17 */
    "WIND",  /* 18 */
    "DARK",  /* 19 */
    "DEAL",  /* 20 */
    "GOLD",  /* 21 */
    "APPR",  /* 22 */
    "GRID",  /* 23 */
    "POCKET",/* 24 */
    "START", /* 25 */
    "HAND",  /* 26 */
    "REEL",  /* 27 */
    "BET",   /* 28 */
    "DESP",  /* 29 */
    "BREATH", /* 30 */
    "SHADOW", /* 31 */
    "LAND",   /* 32 */
    "FORM",   /* 33 */
    "PAWN",   /* 34 */
    "GAMBLE", /* 35 */
    "POWER",  /* 36 */
    "FREE",   /* 37 */
    "BACK",   /* 38 */
    "KILL",   /* 39 */

    "SELFT",
    "CALM","BREAK","READ","FEINT",
    "LINGER","SPARK","EXIT","RECOV","ECHO","CRANK",
};

const char* SkillShortName(int id) {
    if (id < 0 || id >= SKILL_COUNT) return "?";
    if(g_lang==LANG_ZH){
        static const char* shortZh[SKILL_COUNT]={"连线","静盖","幽步","补给","蓄电","手摇","安神","代谢","找掩","断线","搜余","假死","制图","引导","保险","捷径","无声","贪约","阵风","暗行","交易","满载","学徒","电网","袖藏","起点","巧手","牵引","赌徒","绝境","同步","影步","静落","无形","典当","豪赌","金力","挣脱","反击","反制","内部","镇定","破局","识隙","佯攻","备光","火花","忆路","复苏","备电","静摇"};
        return shortZh[id];
    }
    if (kShortNames[id] && kShortNames[id][0]) return kShortNames[id];
    return skillDefs[id].name;
}

int SkillNodesLit(void) {
    int n = 0;
    for (int i = 0; i < SKILL_COUNT; i++) if (SkillIsPlayerFacing(i) && skillRank[i] > 0) n++;
    return n;
}

void SkillInitOnce(void) { skillRank[SK_ORIGIN]=1; skillRank[SK_GEN_SELFTEST]=0; }



/* ==================================================================
 * v7 第 63 轮：**SkillResetAll 只剩声明，实现被 git checkout 冲掉了**
 * ==================================================================
 * skills.h 里有原型，skills.c 里没有函数体 —— 谁调谁链接失败，
 * 所以「重置技能树」这件事根本不存在，META RESET 成就也永远拿不到。
 *
 * 语义：**全额退还**。玩家可以免费重洗，用它去试别的构筑。
 * 这是 Meta 系统的标准做法（重洗不该收费，收费只会让人不敢试）。
 * ================================================================ */
/* ==================================================================
 * 2026-11-09（第 4 轮）：**技能登记进内容中枢**
 * ------------------------------------------------------------------
 * 一个技能节点在这个项目里要登记四处（表 / 短名 / 坐标 / 绘制列表）。
 * 这四处目前仍由各自的常量表维护 —— 真正"一次生成"是第 7 轮生成器的事。
 *
 * 这一轮先让中枢持有全部节点：任何"表里有、中枢里没有"的情况，
 * 测试会当场发现。
 *
 * id 用英文名（字符串常量，地址稳定 —— 见 content_db.h 第 4 条规矩）。
 * ================================================================ */
void SkillRegister(void) {
    int i;
    for (i = 0; i < SKILL_COUNT; i++) {
        if (skillDefs[i].name && skillDefs[i].name[0])
            (void)ContentAdd(CK_SKILL, skillDefs[i].name, &skillDefs[i]);
    }
}

int SkillResetAll(void) {
    SkillRegister();  /* Keep the shared skill catalog populated. */
    int refund = 0;
    for (int i = 0; i < SKILL_COUNT; i++) {
        if(i==SK_GEN_SELFTEST || i==SK_ORIGIN)continue;
        for (int r = 0; r < skillRank[i] && r < 3; r++) refund += SkillRankPrice(i,r);
        if (skillRank[i] > 0) refund += skillDefs[i].coreCost * GOLD_PER_CORE * skillRank[i];
    }
    int oldDelta=legacyRefundDelta;
    refund+=oldDelta;
    if(refund<=0)return 0;
    legacyRefundDelta=0;
    int previousRanks[SKILL_COUNT];
    memcpy(previousRanks,skillRank,sizeof previousRanks);
    int previousKeystone=activeKeystone;
    memset(skillRank,0,sizeof previousRanks);
    skillRank[SK_ORIGIN]=1;
    activeKeystone=-1;
    WalletBankCredit credit=WalletGrantBankCredit(refund);
    SaveGame();
    if(g_saveState!=1 && g_saveError){
        WalletRollbackBankCredit(credit);
        legacyRefundDelta=oldDelta;
        memcpy(skillRank,previousRanks,sizeof previousRanks);
        activeKeystone=previousKeystone;
        return -1;
    }
    AchRecordFlag(ACH_FLAG_META_RESET);
    return credit.added;
}

float SkillGoldMul(void) {
    float m=1.0f+0.20f*skillRank[SK_GREEDHAND];
    if(HasKeystone(SK_WEATHERMAN)) m*=1.50f;
    return m;
}
float SkillCrateGoldMul(void) {
    float m=SkillGoldMul();
    if (SkillOwned(SK_SILENTDEAL) && !Plan20PrototypeEnabled(P20_SEALED)) m*=1.5f;
    if((DailyCandidateLootRandom()%100)<10*skillRank[SK_GAMBLER]) m*=2.0f;
    return m;
}
float SkillExtractMul(void) { return SkillOwned(SK_GOLDENESC) ? 1.5f : 1.0f; }

static const char* kSkillNameZh[SKILL_COUNT]={
    "声障连线",
    "静盖",
    "鬼步",
    "应急补给",
    "备用电池",
    "移动摇电",
    "藏身安神",
    "能量代谢",
    "掩体侦察",
    "反制断线",
    "余料搜寻",
    "假死",
    "制图",
    "偏振引导",
    "保险丝匠",
    "捷径",
    "无声疾行",
    "贪婪契约",
    "第二阵风",
    "暗行",
    "静默交易",
    "满载撤离",
    "摇电学徒",
    "电网回收",
    "袖中解丝",
    "起点",
    "贪婪之手",
    "赃款牵引",
    "赌徒",
    "绝境疾行",
    "呼吸同步",
    "烟中影步",
    "静默起步",
    "无形",
    "以财换命",
    "豪赌",
    "财富之力",
    "挣脱",
    "反击疾行",
    "绝境反制",
    "内部自检",
    "镇定窗口",
    "利落脱身",
    "看准破绽",
    "佯攻诱敌",
    "照明预备","备用火花","出口记忆","藏身复苏","电量储备","静默手摇",
};
static const char* kSkillDescZh[SKILL_COUNT]={
    "两个吸声点之间形成一格宽静音走廊；两端须通视，跨度随等级为6/8/10格。",
    "搜箱噪音随等级降低，满级时搜箱无声。",
    "关灯时，一级脚步声降低35%，二级降低70%，三级完全无声。",
    "脱离追捕后藏身，每层可获得一颗石头。每日挑战和 B-17 不可用。",
    "每级增加25电量上限；低电时涓流回电，但增加理智消耗。",
    "允许边走边摇电，以移动和噪音代价换取续航。",
    "在藏身点停留3秒后恢复6/9/12点理智，每层限一次；同时降低被动理智流失。",
    "背包内开启（电量须高于30%），每3电抵消1点自然理智损失，最多抵消一半；电量到20%时自动关闭。",
    "在小地图上标出4/6/8格内的藏身点，即使还没有走到那里。",
    "扳手命中听声鬼后打断其新增复查和声源分享，抑制4/6/8秒；不取消原有感知。",
    "搜查带补给的箱子时多获得一件投掷物。箱子金币为原来的75%/90%/100%。",
    "每局一次，从抓捕中脱身。",
    "开层标出配电箱和最近的藏身点。二级时藏身可感知首位听声鬼的方向。",
    "棱镜致盲结束后，追光怪先调查命中点，每级0.6秒；不直接追踪你的新位置。",
    "普通层少需1枚，最低2枚；电路层总闸预热0.65秒；无减需时，适用的总闸操作加快15%。",
    "每局一次，跳过非首领层。",
    "冲刺无声，但降低体力上限。",
    "金币收入提高50%，金币压力增加两档。",
    "体力耗尽并恢复至20%后，冲刺3秒不消耗体力；通电出口附近的被动理智恢复减半。",
    "开局关灯，并降低移动噪音。",
    "搜箱无声并增加箱子收益。",
    "增加撤离收益。",
    "摇电更安静，移动摇电的惩罚降低。",
    "激活过载电塔后获得一枚断光棱镜，受携带上限限制，每座装置只结算一次。",
    "被蛛网束缚时可直接使用背包中的解丝溶剂，无需提前选中或绑定。",
    "技能网中心，免费保留。",
    "每级金币收入提高20%，额外增加1点构筑威胁。",
    "磁索分离的钱袋向你拉回三分之一、三分之二、全部距离，赃款总额不变。",
    "开箱时有一定概率获得双倍金币。",
    "低理智时增加移动速度。",
    "静止2秒后，被动理智消耗减半，持续12/20秒。",
    "在烟雾中冲刺不发出脚步声。",
    "静止蓄势后，接下来的短暂移动无声。",
    "仅无声换位隔离实验可购买。平常可直接从静默落地解锁无声冲刺；旧持有人可洗点退款。",
    "理智低于30，每层一次：按住典当键0.6秒或双击F8，以75携带金币恢复最多20点理智。",
    "箱子金币有一半概率翻倍，一半概率落空。",
    "金币档位提供移动加成，最高20%。",
    "每次有效蛛网挣脱额外减少0.25秒，未操作的束缚时长不变。",
    "受击后获得三秒移动加成。",
    "每局一次，在清道夫抓住你时反制。",
    "内部节点，不向玩家开放。",
    "反击疾行生效期间，暂停被动理智流失；直接受击仍正常扣除理智。",
    "扳手成功击退后，获得一秒反击疾行。",
    "附近存在被硬直的听声鬼时，扳手冷却恢复加快50%。",
    "玩偶被扑碎后，额外牵制该听声鬼四秒。",
    "应急补给额外恢复一根荧光棒，受携带上限限制。","每层一次，电量耗尽时自动恢复12电量。","配电箱通电后揭示出口附近区域。","每层一次，静止躲藏三秒后恢复20体力。","应急补给额外恢复至多8点电量。","电量低于25%时手摇发电不会制造噪声。",
};
const char* SkillDisplayName(int id) {
    if(id<0 || id>=SKILL_COUNT)return "?";
    if (id==SK_GHOST_FORM && Plan20TrialProfile(P20_GHOST_STEP)) return Tr("SILENT SHIFT","无声换位");
    if (id==SK_SILENTDEAL && Plan20TrialProfile(P20_SEALED)) return Tr("SEALED CONSIGNMENT","封签委托");
    return g_lang==LANG_ZH?kSkillNameZh[id]:skillDefs[id].name;
}
const char* SkillDisplayDescription(int id) {
    if(id<0 || id>=SKILL_COUNT)return "";
    if (id==SK_GHOST_FORM && Plan20TrialProfile(P20_GHOST_STEP)) return Tr("Stand still in darkness for 3s. When moving after Silent Land ends, suppress one audible step in 2s, even with light. Cooldown: 12s.","关灯静止3秒。起步后，静默落地结束时开启2秒窗口：消除一次有声脚步，开灯也有效。冷却12秒。");
    if (id==SK_RAIDER_PAWN && Plan20TrialProfile(P20_RESCUE)) return Tr("Below 30 sanity: F8 twice to spend 100 carried gold for up to 15 sanity, once per floor. Never debits bank.","理智低于30时连按两次F8，花100携带金币，最多恢复15理智；每层一次，不扣银行。");
    if (id==SK_SILENTDEAL && Plan20TrialProfile(P20_SEALED)) return Tr("Finish a normal search with Shift held to consign the variable coins, once/floor. Escape: +20% (max +35); death forfeits. No multipliers.","普通箱搜查完成时按住Shift可封签浮动金币，每层一次。撤离加20%（最高35）；死亡作废，不叠倍率。");
    return g_lang==LANG_ZH?kSkillDescZh[id]:skillDefs[id].desc;
}
float SkillCounterCooldownRate(void) {
    if(!SkillOwned(SK_COUNTER_OPENING))return 1.0f;
    for(int i=0;i<MON_HUNTER_MAX;i++) if(monHunters[i].active && monHunters[i].stun>0.0f) {
        float x=monHunters[i].x-posX,y=monHunters[i].y-posY;
        if(x*x+y*y<=16.0f)return 1.5f;
    }
    return 1.0f;
}
float SkillDecoyHoldSeconds(void) { return SkillOwned(SK_COUNTER_FEINT)?14.0f:10.0f;
     }

int SkillFindByName(const char* query) {
    if(!query || !query[0])return -1;
    for(int id=0;id<SKILL_COUNT;id++)if(SkillIsPlayerFacing(id)){
        if(strstr(skillDefs[id].name,query) || strstr(kSkillNameZh[id],query) || strstr(SkillDisplayName(id),query))return id;
    }
    return -1;
}
