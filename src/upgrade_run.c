/*
 * Canity — 局内强化实现（v3.0）
 */
#include "common.h"
#include "tutorial.h"
#include "wallet.h"
#include "save.h"
#include "upgrade_run.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "lang.h"
#include "config_256.h"
#include "tactical_256.h"
#include "audio.h"
#include "bench.h"
#include "skills.h"

#include "station7.h"
#include "shop.h"
static int upg[RUN_UPG_COUNT];

void RunUpgReset(void) {
    StationNewRun7();
    for (int i = 0; i < RUN_UPG_COUNT; i++) upg[i] = 0;
}

int RunUpgLevel(int kind) {
    if (kind < 0 || kind >= RUN_UPG_COUNT) return 0;
    return upg[kind];
}

int RunUpgCost(int kind) {
    if (kind < 0 || kind >= RUN_UPG_COUNT) return -1;
    if (upg[kind] >= RUN_UPG_MAX) return -1;
    if(ShopStationActive()){
        if(StationOld7(kind) || kind==P7_BADGE)return -1;
        if(kind<4)return upg[kind]==0?60:upg[kind]==1?140:-1;
    }
    /* 60 / 130 / 220 —— 一局大约能满 1~2 条线 */
    static const int costs[RUN_UPG_MAX]  = { 60, 130, 220 };
    /* v7：扳手是「拿到就能用」的能力升级，2.56 价格为 100/220/400 (累计720) */
    static const int wrench[RUN_UPG_MAX] = { 300, 800, 1800 };
    static const int role[RUN_UPG_MAX]={180,390,720};
    if (kind==RUN_UPG_ROLE) return role[upg[kind]];
    if (kind == 4) return CanityRules256Active() ? Tact256WrenchUpgradeCost(upg[kind]) : wrench[upg[kind]];
    return costs[upg[kind]];
}

/* 2026-11-08（第 1 轮）：测试钩子 —— 直接把某条升级设到指定等级。
   生产路径不调用；测试要验"低级扳手也该有硬直"必须有它。 */
void RunUpgSetLevel(int kind, int lv) {
    if (kind < 0 || kind >= RUN_UPG_COUNT) return;
    if (lv < 0) lv = 0;
    if (lv > RUN_UPG_MAX) lv = RUN_UPG_MAX;
    upg[kind] = lv;
}

int RunUpgTryBuy(int kind) {
    if (kind < 0 || kind >= RUN_UPG_COUNT) return 1;
    if (upg[kind] >= RUN_UPG_MAX) return 2;
    int cost = RunUpgCost(kind);
    if (cost < 0) return 2;
    WalletRunSnapshot wallet=WalletCaptureRun();
    if(!WalletSpendRun(cost))return 4;
    upg[kind]++;
    if(!trainingMode) {
        SaveGame();
        if(g_saveState!=1){
            upg[kind]--;
            WalletRestoreRun(wallet);
            return 5;
        }
    }
    TutorialRecordAction(TUTOR_UPGRADE);
    PlaySfx(SFX_POWER, 0.9f);
    return 0;
}

const char* RunUpgName(int kind) {
    switch (kind) {
    case 0: return "CARRY";
    case 1: return "RESISTANCE";
    case 2: return "STAMINA";
    case 3: return "FLASHLIGHT";
    case 4: return "WRENCH KNOCK";
    case RUN_UPG_ROLE: return "ABILITY TUNING";
    default: return "ROUTE MEMORY";
    }
}

const char* RunUpgNameZh(int kind) {
    switch (kind) {
    case 0: return "携带量";
    case 1: return "角色抗性";
    case 2: return "体能";
    case 3: return "手电效率";
    case 4: return "扳手击退";
    case RUN_UPG_ROLE: return "角色能力强化";
    default: return "路线记忆";
    }
}

const char* RunUpgDesc(int kind) {
    switch (kind) {
    case 0: return "Standard throwable capacity +2 per rank";
    case 1: return "Lose 10% less sanity when grabbed";
    case 2: return "Sprint stamina -15% / lv";
    case 3: return "Flashlight drain -15% / lv";
    case 4: return CanityRules256Active()
        ? "Light 6/5.5/5/5s, Heavy 8/7/6/5s (1.75-1.90m, 2.8-3.5m push), Perfect Counter 5s."
        : "Cooldown 8/7/6/5s; knockback and stagger improve.";
    case RUN_UPG_ROLE: return "Ability cooldown -3s and duration +0.5s per rank.";
    default: return "Show the last 6 different walked cells per rank on each floor";
    }
}

const char* RunUpgDescZh(int kind) {
    switch (kind) {
    case 0: return "常规投掷物携带上限每级 +2";
    case 1: return "被抓时少掉 10% 理智 / 级";
    case 2: return "冲刺体力消耗 -15% / 级";
    case 3: return "手电耗电 -15% / 级";
    case 4: return CanityRules256Active()
        ? "轻击6/5.5/5/5秒、重击8/7/6/5秒(1.75-1.90格/2.8-3.5击退)、精准反制5秒。"
        : "冷却8/7/6/5秒；逐级提升击退与硬直。";
    case RUN_UPG_ROLE: return "每级冷却-3秒，持续+0.5秒。";
    default: return "每级记录本层最近走过的六个不同格子";
    }
}

/* ---- 效果 ---- */
/* v3.0：武器取消 → 这一条改成携带量
   v3.3：**真正接到全部投掷物上**，不再只作用于瓶子。
   审计报告：「CARRY 只进 BottleCap（只管瓶子），文案写投掷物上限」。 */
/* 2026-11-08（第 13 轮）：RunUpgDamageMul 是常量桩（全工程零调用），已删 */
int   RunUpgCarryBonus(void)  { return 2 * upg[0]; }
float RunUpgResistMul(void)   { if(StationModern7() && !StationOld7(1))return upg[1]>=2?.82f:upg[1]?.90f:1.f;
    return 1.0f - 0.10f * (float)upg[1]; }
float RunUpgStaminaMul(void)  { if(StationModern7() && !StationOld7(2))return (StationPart7(P7_BOOTS)==1?1.08f:1.f)*(upg[2]>=2?.78f:upg[2]?.88f:1.f);
    return 1.0f - 0.15f * (float)upg[2]; }
float RunUpgFlashMul(void)    { if(StationModern7() && !StationOld7(3))return upg[3]>=2?.78f:upg[3]?.88f:1.f;
    return 1.0f - 0.15f * (float)upg[3]; }

/* ===== 2026-11-05 用户要求：小地图省电 =====
   基准每秒 10%，每级 -2 个百分点，3 级封顶 → 10 / 8 / 6 / 4。
   **大地图不耗电**（见 game.c：全屏地图暂停且不扣电），
   所以这条只作用于小窗地图。 */
int RunUpgMapDrainLevel(void) {
    int lv = upg[RUN_UPG_MINIMAP];
    if (lv < 0) lv = 0;
    if (lv > RUN_UPG_MAX) lv = RUN_UPG_MAX;
    return lv;
}
/* FIXED_RESULT: P6 maps never charge battery; the persisted rank feeds six per-level route-memory cells instead. */
float RunUpgMapDrainPct(void) { return 0.0f; }

/* 存档只给 5 个 int（前缀兼容不能改结构），第 6 项单独读 */
void RunUpgLoadExtra(int minimapLevel) {
    int v = minimapLevel;
    if (v < 0) v = 0;
    if (v > RUN_UPG_MAX) v = RUN_UPG_MAX;
    upg[RUN_UPG_MINIMAP] = v;
}

/* ===== 扳手击退（2026-11-06 改为纯冷却）=====
   0 级（默认）  冷却 8 秒      推开 2 格    无硬直
   1 级          冷却 7 秒      推开 3 格    无硬直
   2 级          冷却 6 秒      推开 3 格    无硬直
   3 级          冷却 5 秒      推开 4 格    硬直 1 秒 */
int RunUpgWrenchLevel(void) {
    int lv = upg[4];
    if (lv < 0) lv = 0;
    if (lv > 3) lv = 3;
    return lv;
}
/* ==================================================================
 * 2026-11-06（用户要求）：**扳手取消次数限制，改成纯冷却**
 * ------------------------------------------------------------------
 * 用户原话：「扳手取消使用限制，改为 8 秒使用一次，
 *           升级的属性改为每升 1 级减 1 秒，冷却上限为 5 秒。」
 *
 * 旧行为：0~1 级是"每层 N 次"（次数制），2 级 6 秒、3 级 3 秒。
 * 新行为：**永远走冷却制**，不返回 -1（-1 会让调用方切到次数制）。
 *   0 级 8 秒 → 1 级 7 → 2 级 6 → 3 级 5
 *   **下限 5 秒**，再升也不会更短。
 *
 * 为什么这样更好：
 *   次数制让玩家"舍不得用"，攒到 Boss 层；
 *   冷却制鼓励把它当常规脱身手段，节奏更连续。
 * ================================================================ */
float RunUpgWrenchCooldown(void) {
    int lv = RunUpgWrenchLevel();
    float cd = 8.0f - (float)lv;    /* 每级 -1 秒 */
    if(CanityRules256Active()){
        WrenchActionSpec heavy;
        Tact256WrenchSpec(WRENCH_ACT_HEAVY,lv,&heavy);
        cd=heavy.cooldown;
    }
    if (cd < 5.0f) cd = 5.0f;       /* 冷却上限（最短）5 秒 */
    return fmaxf(5.0f,cd*BenchWrenchCooldownMul()*RunWrenchCooldownMul());
}

float RunUpgWrenchRange(void) {
    int lv = RunUpgWrenchLevel();
    if (CanityRules256Active()) {
        WrenchActionSpec sp;
        Tact256WrenchSpec(WRENCH_ACT_HEAVY, lv, &sp);
        return sp.range;
    }
    return (lv >= 3) ? 4.0f : (lv >= 1 ? 3.0f : 2.0f);
}
float RunUpgWrenchStun(void) {
    /* ==================================================================
     * 2026-11-08（第 1 轮）：**低级也要有硬直**
     * ------------------------------------------------------------------
     * 原来 level < 3 一律返回 0 —— 升级前砸中怪只有击退、零硬直，
     * 怪立刻又贴上来。玩家原话：「扳手没啥效果」。
     * 现在给一条下限曲线，升级仍然明显（0.25 → 1.0）。
     * ================================================================ */
    int lv = RunUpgWrenchLevel();
    if (lv <= 0) return 0.25f;
    if (lv == 1) return 0.45f;
    if (lv == 2) return 0.70f;
    return 1.0f;
}

void RunUpgLoadFromSave(const int* arr) {
    /* 存档里只有 5 个 int（runUpgSave[5]），第 6 项由 RunUpgLoadExtra 单独读，
       所以这里只回填前 5 条 —— 用 RUN_UPG_COUNT 会越界读。 */
    for (int i = 0; i < RUN_UPG_COUNT && i < 5; i++) {
        int v = arr ? arr[i] : 0;
        if (v < 0) v = 0;
        if (v > RUN_UPG_MAX) v = RUN_UPG_MAX;
        upg[i] = v;
    }
}
