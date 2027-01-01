#include "daily.h"
#include "world_api.h"
#include "common.h"
#include "system_256.h"
#include "config_256.h"
#include "tactical_256.h"
#include "protocol.h"
#include "skills.h"
#include "upgrade_run.h"
#include "difficulty.h"
#include "state.h"
#include "loop_api.h"
#include "lang.h"
#include "wallet.h"
#include "ui_archive.h"

/* ================================================================== */
/* Runtime state (pure runtime; never breaks SaveBlob ABI)            */
/* ================================================================== */
#define MIGRATION_RECEIPT_MAX 16

typedef struct {
    unsigned int runSeed;

    /* 11.2 Endless */
    int activeAnomCount;
    int activeAnoms[3];
    int boonRanks[END_BOON_COUNT];
    int lastBoonStagePicked,breathDepth,salvageDepth;

    /* 11.3 Classic */
    int rememberedRole;
    int rememberedDiff;
    int rememberedRisk;
    float elevatorT;
    int elevatorFrom;
    int elevatorTo;

    /* 11.5 Daily idempotent reward ledger (date + ruleVer + bitmask) */
    unsigned int dailyLedgerDate;
    int dailyLedgerRuleVer;
    unsigned int dailyClaimedMask;

    /* 11.6 Training sandbox */
    SysTrainingConfig train;
    int trainEncounters[7];

    /* 12 Story */
    int storySurvivalMode;
    unsigned int storyChapterPaidMask;

    /* 13.1 Containment Archive 7-monster incremental dossier & anti-farm */
    SysArchivePreview preview;

    /* 13.2 Migration refund receipts (idempotent) */
    unsigned int refundReceipts[MIGRATION_RECEIPT_MAX];
    int refundReceiptCount;
} Sys256State;

static Sys256State s_sys;

static unsigned int HashU32(unsigned int x) {
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

void Sys256ResetAll(void) {
    memset(&s_sys, 0, sizeof s_sys);
    s_sys.lastBoonStagePicked = -1;
    s_sys.rememberedDiff = DIFF_NORMAL;
    s_sys.train.monsterCount = 1;
    s_sys.train.activeDrill = -1;
    Sys256DossierResetAll();
    s_sys.preview.zoom = 1.0f;
}

void Sys256ResetRun(unsigned int runSeed) {
    s_sys.runSeed = runSeed ? runSeed : 0x25650001u;
    s_sys.activeAnomCount = 0;
    s_sys.activeAnoms[0] = s_sys.activeAnoms[1] = s_sys.activeAnoms[2] = -1;
    memset(s_sys.boonRanks, 0, sizeof s_sys.boonRanks);
    s_sys.lastBoonStagePicked = -1;
    s_sys.elevatorT = 0.0f;
    s_sys.breathDepth=s_sys.salvageDepth=0;
    Sys256DossierResetLive();
}

/* ================================================================== */
/* 11.1 Main menu direct arrival & ambient beats                      */
/* ================================================================== */
int Sys256SkipWelcomeOnFreshAccount(void) {
    return CanityRules256Active() ? 1 : 0;
}

SysMenuAmbientBeat Sys256MenuAmbientEvent(double tSec, int reducedMotion) {
    if (reducedMotion || !(tSec >= 0.0)) return MENU_BEAT_NONE;
    /* Staggered non-overlapping intervals within Plan Ch 11.1 windows:
     * Lamp 45s (30-60), Metal 90s (60-120), Window 135s (90-180),
     * Hunter 180s (120-240), Portrait 240s (180-300). */
    double f;
    f = fmod(tSec, 240.0); if (f >= 235.0 && f < 238.0) return MENU_BEAT_PORTRAIT_SHIFT;
    f = fmod(tSec, 180.0); if (f >= 170.0 && f < 174.0) return MENU_BEAT_HALL_HUNTER;
    f = fmod(tSec, 135.0); if (f >= 122.0 && f < 126.0) return MENU_BEAT_WINDOW_SHADOW;
    f = fmod(tSec,  90.0); if (f >=  78.0 && f <  80.5) return MENU_BEAT_METAL_CLANG;
    f = fmod(tSec,  45.0); if (f >=  38.0 && f <  40.0) return MENU_BEAT_FLICKER_LAMP;
    return MENU_BEAT_NONE;
}

/* Ambient clock runs only while the main menu actually presents the corridor.
 * Transient state deliberately excluded from saves, RNG and simulation. */
static double menuAmbientElapsed;
static float menuAmbientAge;
static SysMenuAmbientBeat menuAmbientBeat,menuAmbientLastWindow;
SysMenuAmbientBeat Sys256MenuAmbientAdvance(float dt,int enabled){
    if(!enabled){menuAmbientElapsed=0;menuAmbientAge=0;menuAmbientBeat=menuAmbientLastWindow=MENU_BEAT_NONE;return MENU_BEAT_NONE;}
    if(!(dt>0) || !isfinite(dt))return MENU_BEAT_NONE;
    dt=fminf(dt,.25f);menuAmbientElapsed+=dt;
    SysMenuAmbientBeat next=Sys256MenuAmbientEvent(menuAmbientElapsed,0);
    /* Finish one beat before allowing another to begin; priority overlap does
       not produce two sounds or interrupt an existing horror visual. */
    if(menuAmbientBeat!=MENU_BEAT_NONE){
        menuAmbientAge+=dt;
        float duration=menuAmbientBeat==MENU_BEAT_FLICKER_LAMP?2.f:
            menuAmbientBeat==MENU_BEAT_METAL_CLANG?2.5f:
            menuAmbientBeat==MENU_BEAT_PORTRAIT_SHIFT?3.f:4.f;
        if(menuAmbientAge<duration)return MENU_BEAT_NONE;
        menuAmbientBeat=MENU_BEAT_NONE;menuAmbientAge=0;
        /* If the previous beat ends during a different still-open window,
           that window has not played yet. Let it start below. The current
           scheduler value can never replay an expired window, and the
           remembered onset still prevents replaying the beat just finished. */
    }
    if(next==menuAmbientLastWindow)return MENU_BEAT_NONE;
    menuAmbientLastWindow=next;
    if(next==MENU_BEAT_NONE)return MENU_BEAT_NONE;
    menuAmbientBeat=next;menuAmbientAge=0;
    return next;
}
SysMenuAmbientBeat Sys256MenuAmbientCurrent(void){return menuAmbientBeat;}
float Sys256MenuAmbientStrength(void){
    if(menuAmbientBeat==MENU_BEAT_NONE)return 0;
    float duration=menuAmbientBeat==MENU_BEAT_FLICKER_LAMP?2.f:
        menuAmbientBeat==MENU_BEAT_METAL_CLANG?2.5f:
        menuAmbientBeat==MENU_BEAT_PORTRAIT_SHIFT?3.f:4.f;
    return fminf(1.f,fmaxf(0.f,fminf(menuAmbientAge/.50f,(duration-menuAmbientAge)/.65f)));
}

/* ================================================================== */
/* 11.2 Endless Abyssal Descent                                       */
/* ================================================================== */
int Sys256EndlessStageFor(int depth) {
    if (depth <= 5)  return 0;
    if (depth <= 10) return 1;
    if (depth <= 15) return 2;
    if (depth <= 20) return 3;
    if (depth <= 25) return 4;
    if (depth <= 30) return 5;
    return 6;
}

const char *Sys256EndlessStageName(int stage) {
    static const char *en[7] = {
        "Facility Perimeter (F1-5)", "Deep Lockdown (F6-10)", "Anomalous Contamination (F11-15)",
        "Containment Breach (F16-20)", "Abyssal Corridors (F21-25)", "Living Facility (F26-30)",
        "Infinite Anomaly (F31+)"
    };
    static const char *zh[7] = {
        "设施外围（1-5层）", "深层封锁（6-10层）", "异常污染（11-15层）",
        "失控收容（16-20层）", "深渊回廊（21-25层）", "活体设施（26-30层）",
        "无限异常（31层以后）"
    };
    if (stage < 0) stage = 0;
    if (stage > 6) stage = 6;
    return Tr(en[stage], zh[stage]);
}

static const int   kEndAnchorDepth[8]  = { 1, 5, 10, 15, 20, 25, 30, 40 };
static const int   kEndAnchorFuses[8]  = { 2, 3,  4,  5,  5,  6,  6,  6 };
static const float kEndAnchorSanity[8] = { 0.35f, 0.43f, 0.53f, 0.63f, 0.73f, 0.83f, 0.90f, 1.00f };
static const float kEndAnchorBat[8]    = { 1.00f, 1.05f, 1.10f, 1.18f, 1.25f, 1.32f, 1.40f, 1.50f };

int Sys256EndlessFuses(int depth) {
    if (depth < 1) depth = 1;
    int fuses = kEndAnchorFuses[0];
    for (int i = 0; i < 8; i++) {
        if (depth >= kEndAnchorDepth[i]) fuses = kEndAnchorFuses[i];
    }
    return fuses > 6 ? 6 : fuses;
}

static float InterpEndlessTable(int depth, const float tbl[8]) {
    if (depth <= kEndAnchorDepth[0]) return tbl[0];
    if (depth >= kEndAnchorDepth[7]) return tbl[7];
    for (int i = 0; i < 7; i++) {
        if (depth >= kEndAnchorDepth[i] && depth <= kEndAnchorDepth[i + 1]) {
            float t = (float)(depth - kEndAnchorDepth[i]) /
                      (float)(kEndAnchorDepth[i + 1] - kEndAnchorDepth[i]);
            return tbl[i] + (tbl[i + 1] - tbl[i]) * t;
        }
    }
    return tbl[7];
}

float Sys256EndlessSanityDrain(int depth) { return InterpEndlessTable(depth, kEndAnchorSanity); }
float Sys256EndlessBatteryMul(int depth)  { return InterpEndlessTable(depth, kEndAnchorBat); }

int Sys256EndlessAnomalyCountForStage(int stage) {
    if (stage <= 0) return 1; /* 0-1 */
    if (stage == 1) return 1;
    if (stage == 2 || stage == 3) return 2; /* 1-2 */
    if (stage == 4 || stage == 5) return 2;
    return 3; /* 2-3 */
}

static int AnomaliesConflict(int a, int b) {
    if (a == b) return 1;
    /* 11.2: Perma-Dark mutually exclusive with Power Fail. */
    if ((a == END_ANOM_PERMA_DARK && b == END_ANOM_POWER_FAIL) ||
        (a == END_ANOM_POWER_FAIL && b == END_ANOM_PERMA_DARK)) return 1;
    /* 11.2: Spider Nest cannot combine with Silent Pact removing counter tools. */
    if ((a == END_ANOM_SPIDER_NEST && b == END_ANOM_SILENT_PACT) ||
        (a == END_ANOM_SILENT_PACT && b == END_ANOM_SPIDER_NEST)) return 1;
    return 0;
}

int Sys256EndlessRollAnomalies(unsigned int runSeed, int stage, int outAnoms[3]) {
    if (outAnoms) outAnoms[0] = outAnoms[1] = outAnoms[2] = -1;
    unsigned int h = HashU32(runSeed ^ (unsigned int)(stage * 0x9E3779B9u) ^ 0xE1D1E55u);
    int want = 0;
    if (stage <= 0) want = (int)(h & 1u);                /* 0..1 */
    else if (stage == 1) want = 1;                       /* 1 */
    else if (stage <= 3) want = 1 + (int)(h & 1u);       /* 1..2 */
    else if (stage <= 5) want = 2;                       /* 2 */
    else want = 2 + (int)(h & 1u);                       /* 2..3 */

    int got = 0;
    for (int attempt = 0; attempt < 32 && got < want; attempt++) {
        h = HashU32(h + (unsigned int)attempt * 2654435761u + 17u);
        int cand = (int)(h % (unsigned int)END_ANOM_COUNT);
        int ok = 1;
        for (int j = 0; j < got; j++) {
            if (AnomaliesConflict(outAnoms[j], cand)) { ok = 0; break; }
        }
        if (ok) {
            if (outAnoms) outAnoms[got] = cand;
            got++;
        }
    }
    return got;
}

const char *Sys256EndlessAnomalyName(SysEndlessAnomaly a) {
    static const char *en[END_ANOM_COUNT] = {
        "Perpetual Night", "Metal Resonance", "Power Failure", "Hypothermia",
        "Dead Air Zone", "Spider Nest", "Curse of Gold", "Rusted Facilities",
        "Living Walls", "Night of the Hunt", "Fractured Space", "Silent Pact"
    };
    static const char *zh[END_ANOM_COUNT] = {
        "永夜", "金属共鸣", "电力衰竭", "失温",
        "失声区域", "蜘蛛巢穴", "黄金诅咒", "锈蚀设施",
        "活体墙壁", "追猎之夜", "破碎空间", "沉默契约"
    };
    if ((unsigned)a >= END_ANOM_COUNT) return "";
    return Tr(en[a], zh[a]);
}

void Sys256EndlessBeginFloor(int depth) {
    int stage = Sys256EndlessStageFor(depth);
    s_sys.activeAnomCount = Sys256EndlessRollAnomalies(s_sys.runSeed ? s_sys.runSeed : 0x2565u,
                                                       stage, s_sys.activeAnoms);
}

int Sys256EndlessHasAnomaly(SysEndlessAnomaly a) {
    if (!isEndlessRun || !CanityRules256Active()) return 0;
    for (int i = 0; i < s_sys.activeAnomCount; i++)
        if (s_sys.activeAnoms[i] == (int)a) return 1;
    return 0;
}

int Sys256ExpandedAnomaly(SysEndlessAnomaly a) {
    return g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE &&
           Sys256EndlessHasAnomaly(a);
}
float Sys256EndlessNoiseMul(void) {
    float m = 1.0f;
    if (Sys256EndlessHasAnomaly(END_ANOM_METAL_ECHO)) m *= 1.25f;
    if (Sys256EndlessHasAnomaly(END_ANOM_MUTE_ZONE))  m *= 0.80f;
    /* Previous RC endless runs retain their committed global noise curve
       until completion. New dense-layout runs use event-specific scaling. */
    if(g_c256.mapGenVersion!=CANITY_MAPGEN_256_DENSE)
        m*=1.0f-.15f*s_sys.boonRanks[END_BOON_SILENT_STEP];
    return fmaxf(.45f,m);
}
float Sys256EndlessFootstepMul(int walking){
    if(!CanityRules256Active() || !isEndlessRun || g_c256.mapGenVersion!=CANITY_MAPGEN_256_DENSE)
        return 1.f;
    float m=Sys256EndlessNoiseMul();
    if(walking)m*=1.f-.15f*s_sys.boonRanks[END_BOON_SILENT_STEP];
    return fmaxf(.45f,m);
}
float Sys256EndlessBatteryAnomalyMul(void) {
    return Sys256EndlessHasAnomaly(END_ANOM_POWER_FAIL) ? 1.25f : 1.00f;
}
float Sys256EndlessCrateGoldMul(void) {
    float m = 1.0f;
    if (Sys256EndlessHasAnomaly(END_ANOM_METAL_ECHO)) m *= 1.20f;
    if (Sys256EndlessHasAnomaly(END_ANOM_GOLD_CURSE)) m *= 1.30f;
    return m;
}
float Sys256EndlessBaseGoldMul(void) {
    return Sys256EndlessHasAnomaly(END_ANOM_PERMA_DARK) ? 1.20f : 1.00f;
}
float Sys256EndlessStaminaRegenMul(void) {
    return Sys256EndlessHasAnomaly(END_ANOM_HYPOTHERMIA) ? 0.85f : 1.00f;
}
int Sys256EndlessGoldTierBonus(void) {
    return Sys256EndlessHasAnomaly(END_ANOM_GOLD_CURSE) ? 2 : 0;
}

int Sys256EndlessBoonMaxRank(SysEndlessBoon b) {
    switch (b) {
    case END_BOON_LIGHT_PACK:
    case END_BOON_EMERG_BREATH:
    case END_BOON_TACT_SALVAGE:
        return 1; /* Prevent free items / infinite sustainability */
    case END_BOON_MECH_WRIST:
    case END_BOON_SILENT_STEP:
    case END_BOON_FAST_REPAIR:
    case END_BOON_DESP_COUNTER:
        return 2;
    default:
        return 3;
    }
}

int Sys256EndlessRollBoons(unsigned int runSeed, int stage, int outChoices[3]) {
    if (!outChoices) return 0;
    outChoices[0] = outChoices[1] = outChoices[2] = -1;
    unsigned int h = HashU32(runSeed ^ (unsigned int)(stage * 0x85EBCA6Bu) ^ 0xB0015u);
    int got = 0;
    for (int attempt = 0; attempt < 48 && got < 3; attempt++) {
        h = HashU32(h + (unsigned int)attempt * 2246822519u + 31u);
        int cand = (int)(h % (unsigned int)END_BOON_COUNT);
        if (s_sys.boonRanks[cand] >= Sys256EndlessBoonMaxRank((SysEndlessBoon)cand)) continue;
        int dup = 0;
        for (int j = 0; j < got; j++) if (outChoices[j] == cand) { dup = 1; break; }
        if (!dup) {
            if (outChoices) outChoices[got] = cand;
            got++;
        }
    }
    return got;
}

int Sys256EndlessPickBoon(int stage, int choiceIndex) {
    if (stage <= s_sys.lastBoonStagePicked || choiceIndex < 0 || choiceIndex >= 3) return 0;
    int choices[3];
    int n = Sys256EndlessRollBoons(s_sys.runSeed ? s_sys.runSeed : 0x2565u, stage, choices);
    if (choiceIndex >= n) return 0;
    int id = choices[choiceIndex];
    if (id < 0 || id >= END_BOON_COUNT) return 0;
    if (s_sys.boonRanks[id] >= Sys256EndlessBoonMaxRank((SysEndlessBoon)id)) return 0;
    s_sys.boonRanks[id]++;
    s_sys.lastBoonStagePicked = stage;
    return 1;
}

int Sys256EndlessBoonRank(SysEndlessBoon b) {
    return ((unsigned)b < END_BOON_COUNT) ? s_sys.boonRanks[b] : 0;
}

const char *Sys256EndlessBoonName(SysEndlessBoon b) {
    static const char *en[END_BOON_COUNT] = {
        "Emergency Power", "Calm Will", "Mechanical Wrist", "Light Pack",
        "Dark Adaptation", "Silent Stride", "Quick Service", "Deep Search",
        "Emergency Breath", "Mechanical Instinct", "Tactical Salvage", "Desperate Counter"
    };
    static const char *zh[END_BOON_COUNT] = {
        "应急电源", "冷静意志", "机械手腕", "轻量背包",
        "黑暗适应", "无声步伐", "快速检修", "深层搜查",
        "紧急呼吸", "机械直觉", "战术回收", "绝境反击"
    };
    if ((unsigned)b >= END_BOON_COUNT) return "";
    return Tr(en[b], zh[b]);
}

void Sys256EndlessBoonDesc(SysEndlessBoon b,char *out,int cap){
    if(!out || cap<=0)return;
    out[0]=0;
    if((unsigned)b>=END_BOON_COUNT)return;
    int r=Sys256EndlessBoonRank(b);
    int next=r<Sys256EndlessBoonMaxRank(b)?r+1:r;
    const char *text=NULL;
    int unit=0;
    switch(b){
    case END_BOON_EMERG_POWER:unit=20;text=Tr("Battery capacity","电量上限");break;
    case END_BOON_CALM_WILL:unit=10;text=Tr("Max sanity","理智上限");break;
    case END_BOON_MECH_WRIST:unit=-15;text=Tr("Wrench charge time","扳手蓄力时间");break;
    case END_BOON_LIGHT_PACK:unit=1;text=Tr("Standard item capacity","普通道具容量");break;
    case END_BOON_DARK_ADAPT:unit=10;text=Tr("Ambient light","环境亮度");break;
    case END_BOON_SILENT_STEP:unit=-15;text=Tr("Walking noise","步行噪声");break;
    case END_BOON_FAST_REPAIR:unit=15;text=Tr("Hold interaction speed","长按交互速度");break;
    case END_BOON_DEEP_SEARCH:unit=12;text=Tr("Search: chance of +12 battery","搜索普通容器时额外获得 12 电量的概率");break;
    case END_BOON_EMERG_BREATH:
        text=Tr("Once per sector: +8 sanity when above 0 and below 20","每区一次，理智大于 0 且低于 20 时恢复 8 点");break;
    case END_BOON_MECH_INSTINCT:unit=15;text=Tr("Wrist needle response","腕表指针响应速度");break;
    case END_BOON_TACT_SALVAGE:
        text=Tr("First stone or glue pot thrown each sector costs no stock","每区首次使用投石或胶水罐免消耗，二者共用一次");break;
    case END_BOON_DESP_COUNTER:unit=15;text=Tr("Wrench knockback below 30 sanity","理智低于 30 时的扳手击退");break;
    default:return;
    }
    if(!unit){snprintf(out,cap,"%s",text);return;}
    const char *suffix=b==END_BOON_EMERG_POWER || b==END_BOON_CALM_WILL || b==END_BOON_LIGHT_PACK?"":"%";
    snprintf(out,cap,"%s  %+d%s > %+d%s",text,r*unit,suffix,next*unit,suffix);
}

/* ================================================================== */
/* 11.3 Classic 8-floor elevator transition & remembered setup        */
/* ================================================================== */
void Sys256ClassicRememberSetup(int role, int difficultyVal, int riskPlan) {
    s_sys.rememberedRole = role;
    s_sys.rememberedDiff = difficultyVal;
    s_sys.rememberedRisk = riskPlan;
}
void Sys256ClassicGetSetup(int *role, int *difficultyVal, int *riskPlan) {
    if (role) *role = s_sys.rememberedRole;
    if (difficultyVal) *difficultyVal = s_sys.rememberedDiff;
    if (riskPlan) *riskPlan = s_sys.rememberedRisk;
}
int Sys256ClassicShouldPlayElevator(int completedFloor) {
    return CanityRules256Active() && completedFloor > 0 && completedFloor < 8 && (completedFloor % 2 == 0);
}
void Sys256ClassicElevatorBegin(int fromFloor, int toFloor) {
    s_sys.elevatorFrom = fromFloor;
    s_sys.elevatorTo = toFloor;
    s_sys.elevatorT = 3.0f; /* 2-4s skippable transition; never drains resources */
}
void Sys256ClassicElevatorTick(float dt) {
    if (s_sys.elevatorT > 0.0f && dt > 0.0f) {
        s_sys.elevatorT -= dt;
        if (s_sys.elevatorT < 0.0f) s_sys.elevatorT = 0.0f;
    }
}
int Sys256ClassicElevatorActive(void) { return s_sys.elevatorT > 0.0f; }
int Sys256ClassicElevatorSkip(void) {
    if (s_sys.elevatorT <= 0.0f) return 0;
    s_sys.elevatorT = 0.0f;
    return 1;
}

/* ================================================================== */
/* 11.4 Campaign 5-mission 3-star framework                           */
/* ================================================================== */
const char *Sys256CampaignStarText(int stage, int star) {
    static const char *en[5][3] = {
        { "Recover the Blackbox relay fuses & extract", "Divert Light Beast with a light lure", "Restore the backup maintenance circuit" },
        { "Collect and play all 3 archive reels", "Isolate one sound source with a dampener", "Discover the unnumbered side alcove" },
        { "Power grid, close 2 anomalous valves & extract", "Break Warden sightline using steam", "Locate the maintenance bypass corridor" },
        { "Extract target vault assets from 3 floors", "Identify counterfeit gold coins", "Recover a Collector hidden stash" },
        { "Cross all 6 train cars & survive final pursuit", "Restore a sealed side compartment door", "Recover the train blackbox log" }
    };
    static const char *zh[5][3] = {
        { "取回黑匣回路保险丝并撤离", "利用诱光成功转移追光鬼", "恢复隐藏的备用供电线路" },
        { "收集三段录音并在设备旁播放", "使用吸声装置隔离一处声源", "找出未编号的侧室" },
        { "接电唤醒守门人，关闭两处异常阀门并撤离", "利用蒸汽成功切断守门人视线", "找到隐藏检修旁路" },
        { "在三层金库带出指定资产（任务金不入银行）", "识破一次假金币陷阱", "找出一处拾荒者藏财点" },
        { "穿过六段车厢并在末段追逐中撤离", "恢复一处封闭侧门", "取回列车黑匣记录" }
    };
    if (stage < 0 || stage >= 5 || star < 1 || star > 3) return "";
    return Tr(en[stage][star - 1], zh[stage][star - 1]);
}

int Sys256CampaignHiddenAvailable(int stage, int hasRequiredWorldObject) {
    if (stage < 0 || stage >= 5) return 0;
    /* 11.4: only assign hidden star when the referenced world object actually exists. */
    return hasRequiredWorldObject ? 1 : 0;
}

int Sys256CampaignIsTaskGoldIsolated(int stage) {
    return stage == 3; /* Mission 4: Debt Vaults task funds never enter permanent bank */
}

/* ================================================================== */
/* 11.5 Daily Anomaly (10 templates & idempotent 500g cap)            */
/* ================================================================== */
SysDailyTemplate Sys256DailyTemplateForDate(unsigned int dateSeed) {
    return (SysDailyTemplate)(HashU32(dateSeed ^ 0x256DA11Eu) % (unsigned int)DAILY_TPL_COUNT);
}

int Sys256DailyActive(SysDailyTemplate tpl){
    return dailyMode && !trainingMode && !campaignMode && !isEndlessRun && CanityRules256Active() &&
           dailySeed>0 && Sys256DailyTemplateForDate((unsigned)dailySeed)==tpl;
}
int Sys256RunLastFloor(void){return Sys256DailyActive(DAILY_TPL_EXTREME_ESCAPE)?5:WIN_LEVEL;}
const char *Sys256DailyTemplateName(SysDailyTemplate tpl) {
    static const char *en[DAILY_TPL_COUNT] = {
        "Lightless Night", "Silent Operation", "Mechanical Failure", "Spider Week",
        "Gold Hunting Ground", "Solitary Corridor", "Supply Crisis", "Reverse Exploration",
        "Deep Darkness", "Extreme Escape"
    };
    static const char *zh[DAILY_TPL_COUNT] = {
        "无灯之夜", "静默行动", "机械故障", "蜘蛛星期",
        "黄金猎场", "孤独回廊", "补给危机", "反向探索",
        "深层黑暗", "极限逃亡"
    };
    if ((unsigned)tpl >= DAILY_TPL_COUNT) return "";
    return Tr(en[tpl], zh[tpl]);
}

const char *Sys256DailyTemplateRule(SysDailyTemplate tpl) {
    static const char *en[DAILY_TPL_COUNT] = {
        "Flashlight restricted; extra Glow Sticks supplied.",
        "Noise travels farther; Acoustic Dampeners supplied.",
        "Wrench disabled; extra tactical tools supplied; forced wrench locks removed.",
        "Increased spider webs; bypass lanes preserved.",
        "High mission carried gold & active Collectors.",
        "Fewer monsters with elevated individual threat.",
        "Reduced ordinary crates; heightened theme-room payouts.",
        "Inverted route topology & displaced exit sector.",
        "Localized sector blackouts across the floor.",
        "Compact floor count with high-tier pursuit pressure."
    };
    static const char *zh[DAILY_TPL_COUNT] = {
        "手电受限，荧光棒补给增多。",
        "噪声传播提高，提供吸声装置。",
        "禁用扳手，战术工具增多，并移除强制扳手交互。",
        "蛛网明显增多，但保留绕行通道。",
        "高额任务携金与活跃拾荒者。",
        "怪物数量减少，单体能力提升。",
        "普通补给减少，主题设施收益提高。",
        "特殊反向路线与出口布局。",
        "楼层局部断电，光照受限。",
        "较少楼层配合高阶追击压力。"
    };
    if ((unsigned)tpl >= DAILY_TPL_COUNT) return "";
    return Tr(en[tpl], zh[tpl]);
}

int Sys256DailyForbidsWrenchForDate(unsigned int dateSeed) {
    return Sys256DailyTemplateForDate(dateSeed) == DAILY_TPL_MECH_FAULT;
}

static int DailyMaskGold(unsigned int mask) {
    int total = 0;
    if (mask & SYS_DAILY_BIT_PRIMARY) total += 250;
    if (mask & SYS_DAILY_BIT_BONUS)   total += 100;
    if (mask & SYS_DAILY_BIT_ALL)     total += 150;
    return total > SYS_DAILY_BASE_CAP ? SYS_DAILY_BASE_CAP : total;
}

int Sys256DailyClaimReward(unsigned int dateSeed, int ruleVer, unsigned int achievedMask) {
    achievedMask &= (SYS_DAILY_BIT_PRIMARY | SYS_DAILY_BIT_BONUS | SYS_DAILY_BIT_ALL);
    if (s_sys.dailyLedgerDate != dateSeed || s_sys.dailyLedgerRuleVer != ruleVer) {
        s_sys.dailyLedgerDate = dateSeed;
        s_sys.dailyLedgerRuleVer = ruleVer;
        s_sys.dailyClaimedMask = 0u;
    }
    unsigned int newBits = achievedMask & ~s_sys.dailyClaimedMask;
    if (!newBits) return 0; /* Strictly idempotent: zero duplicate payout */
    int beforeTotal = DailyMaskGold(s_sys.dailyClaimedMask);
    unsigned int nextMask = s_sys.dailyClaimedMask | newBits;
    int afterTotal = DailyMaskGold(nextMask);
    int delta = afterTotal - beforeTotal;
    if (delta < 0) delta = 0;
    s_sys.dailyClaimedMask = nextMask;
    return delta;
}

int Sys256DailyClaimedTotal(unsigned int dateSeed, int ruleVer) {
    if (s_sys.dailyLedgerDate != dateSeed || s_sys.dailyLedgerRuleVer != ruleVer) return 0;
    return DailyMaskGold(s_sys.dailyClaimedMask);
}

/* ================================================================== */
/* 11.6 Training Center sandbox & zero-pollution isolation            */
/* ================================================================== */
SysTrainingConfig *Sys256TrainingCfg(void) { return &s_sys.train; }

void Sys256TrainingReset(void) {
    memset(&s_sys.train, 0, sizeof s_sys.train);
    s_sys.train.monsterCount = 1;
    s_sys.train.activeDrill = -1;
}

int Sys256TrainingTierOverride(void) {
    /* 11.6 hard boundary: live runs must NEVER read the training tier override! */
    if (!trainingMode) return -1;
    int t = s_sys.train.tierOverride;
    return (t >= 0 && t <= 3) ? t : 0;
}

const char *Sys256TrainingDrillName(SysTrainDrill drill) {
    static const char *en[TRAIN_DRILL_COUNT] = {
        "Sound Lure Drill", "Light Diversion Drill", "Web Clearance Drill", "Gold Recovery Drill",
        "Trace Erase Drill", "Scan Freeze Drill", "Mimic Detection Drill", "Multi-Threat Escape Drill",
        "Seal the Shutter", "Atrium Drop", "Lure and Dampen", "Minecart Rail", "Sliding Shelf", "Ventilation Fan"
    };
    static const char *zh[TRAIN_DRILL_COUNT] = {
        "诱声演练", "转光演练", "解网演练", "追钱演练",
        "清痕演练", "扫描静止演练", "拟态识破演练", "多怪脱险演练", "关门脱身", "跨层投掷", "诱声与隔噪", "矿车轨道", "移动货架", "通风扇"
    };
    if ((unsigned)drill >= TRAIN_DRILL_COUNT) return "";
    return Tr(en[drill], zh[drill]);
}

void Sys256TrainingRecordEncounter(int monsterId) {
    if (monsterId >= 0 && monsterId < 7) {
        s_sys.trainEncounters[monsterId]++;
        Sys256DossierTrainingEncounter(monsterId);
    }
}

int Sys256TrainingEncounterCount(int monsterId) {
    return (monsterId >= 0 && monsterId < 7) ? s_sys.trainEncounters[monsterId] : 0;
}

int Sys256TrainingBlocksOfficialPersistence(void) {
    return trainingMode ? 1 : 0;
}

/* ================================================================== */
/* 12 B-17 Story execution script & replay guards                     */
/* ================================================================== */
const char *Sys256StoryKeyDialogue(int chapter) {
    static const char *en[3] = {
        "MASON: Control, B-17 power is back. Respond.  BROADCAST: All personnel have safely evacuated.  MASON: Then who sent me down here to fix the line?",
        "LUMEN: There are four voices on this tape.  MASON: Only three people were on archive shift.  LUMEN: I know. The fourth one keeps repeating everything we say.",
        "WARD: Everyone else is across. Close the gate on the second alarm tone — check the final roster."
    };
    static const char *zh[3] = {
        "程默：“总控，B-17供电恢复。收到请回答。” 广播：“所有人员已经安全撤离。” 程默：“那刚才是谁让我下来修电的？”",
        "林岑：“这段录音里有四个人。” 程默：“档案室当晚只有三个人值班。” 林岑：“我知道。第四个人一直在重复我们说过的话。”",
        "沈砚：“其他人都过去了。第二声警报时手动解除并撤离——核验最后一份名单。”"
    };
    if (chapter < 1 || chapter > 3) return "";
    return Tr(en[chapter - 1], zh[chapter - 1]);
}

const char *Sys256StoryEndingRoster(void) {
    return Tr("MASON, LUMEN, WARD -- EVACUATED\n[SIGNAL GLITCH]\nUNNAMED SURVIVOR -- STILL INSIDE FACILITY",
              "程默、林岑、沈砚 —— 已撤离\n【信号短暂干扰】\n无名幸存者 —— 仍在设施内部");
}

void Sys256StorySetSurvivalMode(int survival) { s_sys.storySurvivalMode = survival ? 1 : 0; }
int  Sys256StoryIsSurvivalMode(void) { return s_sys.storySurvivalMode; }

int Sys256StoryClaimChapterReward(int chapter, int isReplay, int baseGold) {
    if (chapter < 1 || chapter > 3 || isReplay || baseGold <= 0) return 0;
    unsigned int bit = 1u << (unsigned)(chapter - 1);
    if (s_sys.storyChapterPaidMask & bit) return 0; /* Never pay duplicate chapter rewards */
    s_sys.storyChapterPaidMask |= bit;
    return baseGold;
}

/* ================================================================== */
/* 13.1 Containment Archive 8 indexes, incremental unlock & preview   */
/* ================================================================== */
const char *Sys256ArchiveTabName(int tab) {
    switch (tab) {
    case ARCHIVE_MONSTERS:     return Tr("MONSTERS", "怪物档案");
    case ARCHIVE_ROOMS:        return Tr("FACILITIES", "主题设施");
    case ARCHIVE_EVENTS:       return Tr("ANOMALIES", "异常事件");
    case ARCHIVE_TOOLS:        return Tr("TOOLS", "战术工具");
    case ARCHIVE_ROLES:        return Tr("SURVIVORS", "幸存者");
    case ARCHIVE_SUPPLIES:     return Tr("SUPPLIES", "物资");
    case ARCHIVE_STORY:        return Tr("EVIDENCE", "故事证据");
    case ARCHIVE_ACHIEVEMENTS: return Tr("ACHIEVEMENTS", "成就");
    default:                   return "";
    }
}

const char *Sys256DossierCode(int monsterId) {
    static const char *codes[7] = {
        "B17-001", "B17-002", "B17-003", "B17-004", "B17-005", "B17-006", "B17-007"
    };
    return (monsterId >= 0 && monsterId < 7) ? codes[monsterId] : "B17-000";
}

SysArchivePreview *Sys256ArchivePreviewState(void) { return &s_sys.preview; }

void Sys256ArchivePreviewLeave(void) {
    s_sys.preview.audioPlaying = 0;
    s_sys.preview.animState = 0;
}

/* ================================================================== */
/* 13.2 Skill tree synthesis preview & idempotent migration refund    */
/* ================================================================== */
void Sys256ComputeBuildPreview(int role, int difficultyVal, SysBuildPreview *out) {
    if (!out) return;
    /* Preview the next normal expedition at healthy, lit F1. The hub may
       still hold a prior run's relics, cooldowns or anomalies; never use them. */
    float baseMove = MOVE_SPEED;
    float noise = SkillNoiseMul()*QuietSoleMul();
    float flash = Config256FlashlightDrainBase();
    float san = Config256ClassicSanityDrain(1) * Config256DiffSanityDrain(difficultyVal, 1.0f) * SkillCalmMul();
    int wLv = 0;
    WrenchActionSpec sl, sh, sp;
    Tact256WrenchSpec(WRENCH_ACT_LIGHT, wLv, &sl);
    Tact256WrenchSpec(WRENCH_ACT_HEAVY, wLv, &sh);
    Tact256WrenchSpec(WRENCH_ACT_PERFECT, wLv, &sp);
    out->moveSpeed = baseMove;
    out->noiseMul = noise;
    out->flashDrainMul = flash;
    out->sanityDrainPerSec = san;
    out->wrenchLightCd = sl.cooldown;
    out->wrenchHeavyCd = sh.cooldown;
    out->wrenchPerfectCd = sp.cooldown;
    out->perfectWindowSec = Tact256PerfectCounterWindow(difficultyVal);
    out->sanityCap=(float)ProtocolRoleBase(role,0);
    out->batteryCap=(float)(ProtocolRoleBase(role,1)+SkillBatteryAdd());
    out->staminaCap=(float)ProtocolRoleBase(role,2)*(SilentRunOwned()?.70f:1.f);
}

int Sys256MigrationRefundClaimed(unsigned int receiptId) {
    if (!receiptId) return 0;
    for (int i = 0; i < s_sys.refundReceiptCount; i++)
        if (s_sys.refundReceipts[i] == receiptId) return 1;
    return 0;
}

int Sys256ApplyMigrationRefund(unsigned int receiptId, int refundGold) {
    if (!receiptId || refundGold <= 0) return 0;
    if (Sys256MigrationRefundClaimed(receiptId)) return 0; /* Idempotent: never double-refund */
    if (s_sys.refundReceiptCount >= MIGRATION_RECEIPT_MAX) return 0;
    s_sys.refundReceipts[s_sys.refundReceiptCount++] = receiptId;
    WalletAddBank(refundGold);
    return refundGold;
}

/* Use the unbounded five-floor ordinal for boon receipts. Anomaly bands cap at 6. */
int Sys256EndlessOffer(int depth,int *ids,int *preview){
    if(!DRAFT_ENABLED_P6)return 0;
    if(!CanityRules256Active() || !isEndlessRun || depth<=0 || depth%5 ||
       depth/5<=s_sys.lastBoonStagePicked)return 0;
    unsigned seed=s_sys.runSeed?s_sys.runSeed:0x2565u;
    int next[3];
    if(preview)*preview=Sys256EndlessRollAnomalies(seed,Sys256EndlessStageFor(depth+1),next)?next[0]:-1;
    return Sys256EndlessRollBoons(seed,depth/5,ids);
}
float Sys256BoonScale(SysEndlessBoon boon,float delta){
    return CanityRules256Active() && isEndlessRun ? 1.f+Sys256EndlessBoonRank(boon)*delta : 1.f;
}
int Sys256EmergencyBreath(int depth,float value){
    if(value<=0 || value>=20 || depth<=s_sys.breathDepth || Sys256BoonScale(END_BOON_EMERG_BREATH,1)==1)return 0;
    s_sys.breathDepth=depth;
    return 8;
}
int Sys256Salvage(int depth){
    if(depth<=s_sys.salvageDepth || Sys256BoonScale(END_BOON_TACT_SALVAGE,1)==1)return 0;
    s_sys.salvageDepth=depth;
    return 1;
}
void Sys256ExportBoons(unsigned *w){
    w[0]=0x42554e31u;
    w[1]=(unsigned)(s_sys.lastBoonStagePicked+1);
    w[2]=(unsigned)s_sys.breathDepth;
    w[3]=(unsigned)s_sys.salvageDepth;
    for(int i=0;i<END_BOON_COUNT;i++)w[4+i]=(unsigned)s_sys.boonRanks[i];
}
int Sys256ImportBoons(const unsigned *w,int depth){
    if(!isEndlessRun || depth<1 || w[0]!=0x42554e31u || w[1]>(unsigned)(depth/5+1) ||
       w[2]>(unsigned)depth || w[3]>(unsigned)depth)return 0;
    unsigned total=0;
    for(int i=0;i<END_BOON_COUNT;i++){
        if(w[4+i]>(unsigned)Sys256EndlessBoonMaxRank((SysEndlessBoon)i))return 0;
        total+=w[4+i];
    }
    if(total && total>=w[1])return 0;
    s_sys.lastBoonStagePicked=(int)w[1]-1;
    s_sys.breathDepth=(int)w[2]; s_sys.salvageDepth=(int)w[3];
    for(int i=0;i<END_BOON_COUNT;i++)s_sys.boonRanks[i]=(int)w[4+i];
    return 1;
}
