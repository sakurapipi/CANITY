#ifndef CANITY_DAILY_CANDIDATE_H
#define CANITY_DAILY_CANDIDATE_H
#include "common.h"
/* Wire contract v1. All values are fixed-width; no pointers or CRT state. */
#define DAILY_CANDIDATE_RULES 1
#define DAILY_DOMAIN_MAP   UINT32_C(0x4d415020)
#define DAILY_DOMAIN_DRAFT UINT32_C(0x43415244)
#define DAILY_DOMAIN_LOOT  UINT32_C(0x4c4f4f54)
#define DAILY_DOMAIN_SIM   UINT32_C(0x53494d20)
typedef struct DailyCandidateWire {
    uint32_t rules, day, map, draft, loot, sim, run, floor, rebuild;
    int32_t open, kind, round, total, chained, selection, options[3];
} DailyCandidateWire;
uint32_t DailyCandidateKey(uint32_t day, uint32_t domain, uint32_t floor, uint32_t rebuild);
void DailyCandidateBegin(uint32_t day);
void DailyCandidateSeedFloor(int floor,int rebuild);
int DailyCandidateMapRandom(void);
int DailyCandidateLootRandom(void);
int DailyCandidateSimRandom(void);
unsigned DailyCandidateDraftNext(void);
void DailyCandidateCapture(DailyCandidateWire *out);
int DailyCandidateValidate(const DailyCandidateWire *in);
void DailyCandidateRestore(const DailyCandidateWire *in);
void RewardWireCapture(DailyCandidateWire *out);
int RewardWireValidate(const DailyCandidateWire *in);
void RewardWireRestore(const DailyCandidateWire *in);
int RewardCandidateUsable(int id);
#endif
