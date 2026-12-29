/*
 * Canity — 成就系统（v6 重建）
 *
 * 32 个成就，一张表。加成就 = 加一行。
 */
#include "common.h"
#include "present_api.h"
#include "save.h"
#include "steam_zone.h"
#include "achievements.h"
#include "bestiary.h"
#include "content_db.h"
#include "wallet.h"
#include "audio.h"
#include "music.h"
#include "lang.h"

Achievement g_achievements[ACH_COUNT];
int achSelection = 0;
int achHovered = -1;

/* ==================================================================
 * v6 **成就墙分类筛选**
 * ==================================================================
 * 32 个成就平铺成一列，玩家找不到"我还能做什么"。
 * 按分类筛后每类只有 4~8 个，一屏能看完。
 *
 * achFilter: 0..4 = 只看该类，5 = 全部
 * ================================================================== */
int achFilter = 5;   /* 默认全部 */

const char* AchCatNameEn(int c) {
    switch (c) {
    case ACH_CAT_PROGRESS: return "PROGRESS";
    case ACH_CAT_ECONOMY:  return "ECONOMY";
    case ACH_CAT_SKILL:    return "SKILL";
    case ACH_CAT_COLLECT:  return "COLLECT";
    case ACH_CAT_SECRET:   return "SECRET";
    default:               return "ALL";
    }
}
const char* AchCatNameZh(int c) {
    switch (c) {
    case ACH_CAT_PROGRESS: return "进程";
    case ACH_CAT_ECONOMY:  return "经济";
    case ACH_CAT_SKILL:    return "技巧";
    case ACH_CAT_COLLECT:  return "收藏";
    case ACH_CAT_SECRET:   return "隐藏";
    default:               return "全部";
    }
}

/* Preserve archived IDs for saves and external achievement history. */
static int AchRetired(int id) {
    const AchDef *def = &kAchDefs[id];
    return def->kind == AK_FLAG && def->target == ACH_FLAG_META_RESET;
}
static int AchInFilter(int id) {
    return !AchRetired(id) &&
           (achFilter >= ACH_CAT_COUNT || kAchDefs[id].category == achFilter);
}

int AchVisibleCount(void) {
    int count = 0;
    for (int id = 0; id < ACH_COUNT; id++)
        if (AchInFilter(id)) count++;
    return count;
}

int AchIdAtRow(int row) {
    if (row < 0) return -1;
    for (int unlocked = 0; unlocked <= 1; unlocked++)
        for (int id = 0; id < ACH_COUNT; id++)
            if (AchInFilter(id) && !!g_achievements[id].unlocked == unlocked && row-- == 0)
                return id;
    return -1;
}

/* 切分类：TAB / Q / E */
void AchCycleFilter(int delta) {
    achFilter += delta;
    if (achFilter < 0) achFilter = ACH_CAT_COUNT;
    if (achFilter > ACH_CAT_COUNT) achFilter = 0;
    achSelection = 0;
}

/* 当前筛选下已解锁几个 */
int AchUnlockedInFilter(void) {
    int n = 0;
    for (int i = 0; i < ACH_COUNT; i++) {
        if (!AchInFilter(i)) continue;
        if (g_achievements[i].unlocked) n++;
    }
    return n;
}

/* ==================================================================
 * 32 个成就
 *   P 进程 8 / E 经济 6 / K 技巧 8 / C 收藏 4 / S 隐藏 6
 * ================================================================== */
#define ACH_DEF(en,zh,de,dz,cat,reward,hidden,kind,target,steam) {en,zh,de,dz,cat,reward,hidden,kind,target,steam},
/* ==================================================================
 * 2026-11-09（第 6 轮）：成就登记进内容中枢
 * ------------------------------------------------------------------
 * 32 个成就全部登记，id 用 nameEn（字符串常量，地址稳定）。
 *
 * 注意：**语义改造（AK_FLAG 裸索引 → 枚举+参数）不在这轮**，
 * 那会动存档语义，要单独一轮 + 5 个夹具。
 * ================================================================ */
void AchievementRegister(void) {
    int i;
    for (i = 0; i < ACH_COUNT; i++) {
        if (kAchDefs[i].nameEn && kAchDefs[i].nameEn[0])
            (void)ContentAdd(CK_ACHIEVEMENT, kAchDefs[i].nameEn, &kAchDefs[i]);
    }
}

const AchDef kAchDefs[] = {
#include "achievement_defs.inc"
};
#undef ACH_DEF

typedef char kAchDefs_count_check[(sizeof(kAchDefs)/sizeof(kAchDefs[0]) == ACH_COUNT) ? 1 : -1];

/* ==================================================================
 * 初始化 / 解锁 / 进度
 * ================================================================== */

void InitAchievements(void) {
    for (int i = 0; i < ACH_COUNT; i++) {
        g_achievements[i].id = i;
        snprintf(g_achievements[i].name, ACH_NAME_MAX, "%s", kAchDefs[i].nameEn);
        snprintf(g_achievements[i].desc, ACH_DESC_MAX, "%s", kAchDefs[i].descEn);
        g_achievements[i].target = kAchDefs[i].target;
    }
}

static char abuf[160];
int AchievementReceiptVisible(void){return pickupMsg==abuf && pickupMsgTimer>0;}
static void AnnounceAchievement(int idx,int credited) {
    MusicNotify(MUSIC_EVENT_ACHIEVEMENT);

    {
        /* Several achievements can unlock before the HUD draws. Fold only a
         * still-visible achievement receipt, never an unrelated pickup. */
        static int count,total;
        if(pickupMsg!=abuf || pickupMsgTimer<=0){count=0;total=0;}
        count++;total+=credited;
        if(count==1)
            snprintf(abuf,sizeof abuf,Tr("+%d BANK GOLD  %s","+%d 银行金币  %s"),
                     total,Tr(kAchDefs[idx].nameEn,kAchDefs[idx].nameZh));
        else
            snprintf(abuf,sizeof abuf,Tr("+%d BANK GOLD  %d ACHIEVEMENTS","+%d 银行金币  %d 项成就"),total,count);
        pickupMsg = abuf;
        pickupMsgTimer = 2.2f;
        PlaySfx(SFX_POWER, 0.9f);
        uiDirty = 1;
    }

    /* Steam 上报（没连接时是空操作） */
    if (kAchDefs[idx].steamId) {
        SteamZoneUnlockAchievement(kAchDefs[idx].steamId);
    }
}

void AchUnlock(int idx) {
    if (idx < 0 || idx >= ACH_COUNT || AchRetired(idx)) return;
    if (g_achievements[idx].unlocked) return;

    int priorProgress=g_achievements[idx].progress;
    g_achievements[idx].unlocked = 1;
    g_achievements[idx].progress = g_achievements[idx].target;

    /* 奖励进银行（成就属于"跨局"的东西） */
    WalletBankCredit credit=WalletGrantBankCredit(kAchDefs[idx].reward);
    if(BankSettlementStaging())return;
    SaveGame();
    if(g_saveState==1)AnnounceAchievement(idx,credit.added);
    else {
        WalletRollbackBankCredit(credit);
        g_achievements[idx].unlocked=0;
        g_achievements[idx].progress=priorProgress;
    }
}

void AchCheckBankAfterSettlement(void) {
    if (g_saveState!=1) return;
    for (int i=0;i<ACH_COUNT;i++) {
        const AchDef *d=&kAchDefs[i];
        if (d->kind!=AK_BANK || d->target>WalletBank() ||
            g_achievements[i].unlocked || AchRetired(i)) continue;
        int credited=SaveAwardSettlementBankAchievement(i);
        if (credited>=0) AnnounceAchievement(i,credited);
    }
}

void AchCheckSkillNodes(int count) {
    for(int i=0;i<ACH_COUNT;i++){
        if(kAchDefs[i].kind!=AK_SKILLNODES || g_achievements[i].unlocked || AchRetired(i))continue;
        g_achievements[i].progress=count;
        if(count>=kAchDefs[i].target)AchUnlock(i);
    }
}

void AchRecordFlag(AchFlag flag) {
    if (flag <= 0 || flag >= ACH_FLAG_COUNT) return;
    for (int i=0; i<ACH_COUNT; i++)
        if (kAchDefs[i].kind == AK_FLAG && kAchDefs[i].target == (int)flag) AchUnlock(i);
}
void AchAddProgress(int idx, int amount) {
    if (idx < 0 || idx >= ACH_COUNT) return;
    if (g_achievements[idx].unlocked) return;
    if (amount <= 0) return;
    g_achievements[idx].progress = amount > INT_MAX - g_achievements[idx].progress ? INT_MAX : g_achievements[idx].progress + amount;
    if (g_achievements[idx].progress >= g_achievements[idx].target) {
        AchUnlock(idx);
    }
}

/* ==================================================================
 * 每帧检查：按 kind 读快照里的值
 * ================================================================== */

/* 把某个计数值拿来比 target */
static void checkValue(int idx, int value, int target) {
    if (g_achievements[idx].unlocked) return;
    if (value > g_achievements[idx].progress) {
        g_achievements[idx].progress = value;
    }
    if (value >= target) AchUnlock(idx);
}

/* 位掩码里数 1 的个数 */


void AchCheck(const AchSnap* s) {
    if (!s) return;

    for (int i = 0; i < ACH_COUNT; i++) {
        if (g_achievements[i].unlocked || AchRetired(i)) continue;
        const AchDef* d = &kAchDefs[i];

        switch (d->kind) {
        case AK_FLAG:
            /* v6 第 40 轮：**target 直接当下标**
               原来分了两段（1~7 和 8~14 各减 8），结果两组撞在同一个槽。
               现在 flags[16]，target 1..14 一一对应。 */
            if (d->target >= 0 && d->target < ACH_FLAG_COUNT && s->flags[d->target]) AchUnlock(i);
            break;
        case AK_LEVEL:      checkValue(i, s->level,            d->target); break;
        case AK_TOTALGOLD:  checkValue(i, s->totalGoldEarned,  d->target); break;
        case AK_CARRY:      checkValue(i, s->carryGold,        d->target); break;
        case AK_BANK:       checkValue(i, s->bankGold,         d->target); break;
        case AK_THROWN:     checkValue(i, s->totalThrown,      d->target); break;
        case AK_HIDE:       checkValue(i, s->hideCount,        d->target); break;
        case AK_KNOCK:      checkValue(i, s->knockCount,       d->target); break;
        case AK_THROWHIT:   checkValue(i, s->throwHitCount,    d->target); break;
        case AK_BESTIARYMASTER: {
            int complete = 0;
            for (int id = 0; id < BESTIARY_COUNT; id++)
                if (BestiaryIsActive(id) && BestiaryStage(id) >= BST_COUNTER) complete++;
            g_achievements[i].progress = complete;
            checkValue(i, complete, BestiaryActiveCount()); break;
        }
        case AK_BESTIARY:   checkValue(i, BestiaryCountSeen(s->bestiarySeenMask), d->target>=6?BestiaryActiveCount():d->target); break;
        case AK_SKILLNODES: checkValue(i, s->skillNodesLit,    d->target); break;
        case AK_THREAT:     checkValue(i, s->maxThreatThisRun, d->target); break;
        case AK_ECHOCELLS:  checkValue(i, s->echoCellsTotal,   d->target); break;
        }
    }
}
