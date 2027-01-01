/* The historical raw ledger is read only for save compatibility.
   All gameplay reads derive from stake and currently active attributes. */
#include "common.h"
#include "world_api.h"
#include "loop_api.h"
#include "skills.h"
#include "threat.h"
#include "protocol.h"
#include "economy.h"
#include "threat_tier.h"
#include "bench.h"
#include "upgrade_run.h"
#include "station7.h"
#include "system_256.h"

/* ---- 累积 ---- */

static float s_threat = 0.0f;

void ThreatReset(void) {
    s_threat = 0.0f;
}

/* FIXED_RESULT: Legacy ledger is read only. Pressure derives from equipment and stake. */
void ThreatAdd(float v){(void)v;}

void ThreatSet(float v) {
    if (!isfinite(v) || v < 0.0f) v = 0.0f;
    if (v > 1024.0f) v = 1024.0f;
    s_threat = v;
}

void ThreatRestoreTotal(float savedTotal) {
    float skill = (float)SkillClampRank(SK_GREEDHAND, skillRank[SK_GREEDHAND]);
    ThreatSet(savedTotal - skill);
}
float ThreatRaw(void) { return s_threat; }
/* Effective equipment, never historical money spent or a threat ledger. */
static float passive7(void){
    static const float w[]={.24f,.12f,.32f,.14f,.22f,.14f,.26f,.21f,.19f,.13f,.23f,.21f,.10f,.12f,.23f,.16f};
    float p=0;
    for(int i=0;i<16;i++)p+=w[i]*SkillClampRank(i,skillRank[i]);
    return fminf(2.6f,p);
}
static float benchWeight(int i){return i>=BENCH_COUNT?.30f:i<20?.32f:.19f;}
static float equipment7(void){
    static const float weights[]={.24f,.45f,.40f,.30f,.48f,.15f,.36f};
    float p=0;
    for(int i=0;i<RUN_UPG_COUNT;i++){
        p+=weights[i]*RunUpgLevel(i);
        if(i<5 && StationPart7(i))p+=.19f;
    }
    for(int i=0;i<BENCH_GRAPH_COUNT;i++)if(BenchHas(i))
        p+=benchWeight(i);
    return fminf(6.f,p);
}
float ThreatBenchDelta(int id){
    if(trainingMode || (unsigned)id>=BENCH_GRAPH_COUNT || BenchHas(id))return 0;
    return fmaxf(0,fminf(benchWeight(id),fminf(6.f-equipment7(),THREAT_MAX-ThreatValue())));
}
#include "pressure_math.inc"
float ThreatValue(void){
    if(trainingMode){
        static const float score[]={0,4,8,13};
        int t=CurrentRunThreatTier();return score[(unsigned)t<4?t:0];
    }
    int band=GoldTier()+(isEndlessRun?Sys256EndlessGoldTierBonus():0);
    float base=PressurePreview7(band,0);
    if(!protocolRun.story&&!dailyMode)base=fmaxf(base,ThreatTierCommittedPlan());
    if(Sys256DailyActive(DAILY_TPL_EXTREME_ESCAPE))base=fmaxf(8.f,base);
    return fminf(THREAT_MAX,base+equipment7());
}
float ThreatRatio(void) { return ThreatValue()/THREAT_MAX; }
float ThreatEffective(void) { return ProtocolMonsterThreat(ThreatValue()); }

/* ==================================================================
 * 速度上限 —— **随点技能变化**（这是本项目最关键的一条数值约束）
 * ==================================================================
 *   2.05 + T × THREAT_SPEED_PER_POINT，硬顶 2.20
 *   T=0   → 2.05（和原来一样）
 *   T=18  → 2.20（使用统一硬顶）
 */
float ThreatSpeedCap(void) {
    float cap = THREAT_SPEED_BASE + ThreatEffective() * THREAT_SPEED_PER_POINT;
    if (cap > THREAT_SPEED_HARD_CAP) cap = THREAT_SPEED_HARD_CAP;
    return cap;
}

/* ---- 其余四项效果（全部有上限）---- */

/* 抓捕冷却：越强越短（−0.03/点，最多 −0.54） */
float ThreatCooldownDelta(void) {
    float d = ThreatEffective() * THREAT_CD_PER_POINT;
    if (d > THREAT_CD_MAX) d = THREAT_CD_MAX;
    return -d;
}

/* 追逐时长：越强追得越久（+0.25/点，最多 +4.5 秒） */
float ThreatChaseBonus(void) {
    float d = ThreatEffective() * THREAT_CHASE_PER_POINT;
    if (d > THREAT_CHASE_MAX) d = THREAT_CHASE_MAX;
    return d;
}

/* 第二只出场提前（−0.4/点，最多 −7.2 秒） */
float ThreatSpawnAdvance(void) {
    float d = ThreatEffective() * THREAT_SPAWN_PER_POINT;
    if (d > THREAT_SPAWN_MAX) d = THREAT_SPAWN_MAX;
    return d;
}

/* 听觉半径倍率（+1.5%/点，最多 +27%） */
float ThreatHearMul(void) {return PressureHearing7(ThreatEffective());}

/* ---- 买节点时按层级加威胁 ---- */

float ThreatCostForTier(int tier, int isCapstone) {
    if (isCapstone) return THREAT_W_CAPSTONE;
    switch (tier) {
    case 1: return THREAT_W_L1;
    case 2: return THREAT_W_L2;
    case 3: return THREAT_W_L3;
    default: return 0.0f;
    }
}
void ThreatAddForTier(int tier, int isCapstone) {
    ThreatAdd(ThreatCostForTier(tier, isCapstone));
}

