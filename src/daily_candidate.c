/* Daily ruleset 1. Unsigned xorshift32 (13,17,5), independent starts derived
 * from date, domain and (for the map) floor/rebuild index. No wall clock below
 * StartGame's date key. Non-daily play retains old RNG routing. Daily's roaming
 * event set is deliberately EMPTY in this ruleset (EventPlanFloor). */
#include "daily_candidate.h"
#include "loop_api.h"
#include "world_api.h"
#include "core_rng.h"
static DailyCandidateWire streams;
static uint32_t mix(uint32_t x) {
    x ^= x >> 16; x *= UINT32_C(0x7feb352d);
    x ^= x >> 15; x *= UINT32_C(0x846ca68b);
    return x ^ (x >> 16);
}
uint32_t DailyCandidateKey(uint32_t day,uint32_t domain,uint32_t floor,uint32_t rebuild) {
    uint32_t x=mix(day ^ UINT32_C(0xc4717a01));
    x=mix(x ^ domain); x=mix(x ^ floor); x=mix(x ^ rebuild);
    return x ? x : UINT32_C(0x9e3779b9);
}
static uint32_t next(uint32_t *s) {
    uint32_t x=*s; x^=x<<13; x^=x>>17; x^=x<<5; return *s=x;
}
void DailyCandidateBegin(uint32_t day) {
    memset(&streams,0,sizeof streams);
    if (!day) return;
    streams.rules=DAILY_CANDIDATE_RULES; streams.day=day;
    streams.map=DailyCandidateKey(day,DAILY_DOMAIN_MAP,0,0);
    streams.draft=DailyCandidateKey(day,DAILY_DOMAIN_DRAFT,0,0);
    streams.loot=DailyCandidateKey(day,DAILY_DOMAIN_LOOT,0,0);
    streams.sim=DailyCandidateKey(day,DAILY_DOMAIN_SIM,0,0);
    RunRngSeed(DailyCandidateKey(day,UINT32_C(0x52554e20),0,0));
}
void DailyCandidateSeedFloor(int floor,int rebuild) {
    if (!dailyMode || !streams.day) return;
    if (rebuild && streams.floor==(uint32_t)floor) ++streams.rebuild;
    else streams.rebuild=0;
    streams.floor=(uint32_t)floor;
    streams.map=DailyCandidateKey(streams.day,DAILY_DOMAIN_MAP,streams.floor,streams.rebuild);
    rng_set_version(2);
    rng_world_seed(streams.map);
}
int DailyCandidateMapRandom(void) {
    return dailyMode && streams.day ? (int)(next(&streams.map)>>17) : rand();
}
int DailyCandidateLootRandom(void) {
    return dailyMode && streams.day ? (int)(next(&streams.loot)>>17) : rand();
}
int DailyCandidateSimRandom(void) {
    return dailyMode && streams.day ? (int)(next(&streams.sim)>>17) : rand();
}
unsigned DailyCandidateDraftNext(void) {
    return dailyMode && streams.day ? next(&streams.draft) : RunRngNext();
}
void DailyCandidateCapture(DailyCandidateWire *out) {
    if(!out)return;
    memset(out,0,sizeof *out);
    if(dailyMode && streams.day)*out=streams;
    out->run=RunRngState();
    RewardWireCapture(out);
}
int DailyCandidateValidate(const DailyCandidateWire *in) {
    if (!in || (in->rules!=0 && in->rules!=DAILY_CANDIDATE_RULES))return 0;
    if(in->rules) {
        const uint32_t y=in->day/10000,m=(in->day/100)%100,d=in->day%100;
        static const int month[] = {0,31,28,31,30,31,30,31,31,30,31,30,31};
        if(y<1900 || y>9999 || m<1 || m>12 || d<1 ||
           d>(uint32_t)(month[m]+(m==2 && y%4==0 && (y%100!=0 || y%400==0))) ||
           !in->map || !in->draft || !in->loot || !in->sim || !in->run)return 0;
    }
    if(!in->rules && (in->day || in->map || in->draft || in->loot || in->sim || in->floor || in->rebuild))return 0;
    return RewardWireValidate(in);
}
void DailyCandidateRestore(const DailyCandidateWire *in) {
    if(!DailyCandidateValidate(in))return;
    streams=*in;
    if(in->rules && dailyMode)dailySeed=(int)in->day;
    RunRngSetState(in->run);
    RewardWireRestore(in);
}
