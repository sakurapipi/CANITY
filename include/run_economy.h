#ifndef CANITY_RUN_ECONOMY_H
#define CANITY_RUN_ECONOMY_H
#include "entity.h"
void RunEconomyReset(void);
void RunEconomyTick(float dt);
int RunEconomyRhythmGold(int hits,int bestCombo);
int RunEconomyRhythmRemaining(void);
void RunEconomyCapture(int* floor,unsigned* mask,int* rhythmGold);
void RunEconomyRestore(int floor,unsigned mask,int rhythmGold);
float BenchCrateGoldMul(void);
float BenchExitGoldMul(void);
float BenchEscapeGoldMul(void);
typedef struct {float engaged,quiet;int armed;float contactCooldown;} PursuitCredit;
void RunEconomyCapturePursuit(PursuitCredit out[MON_HUNTER_MAX+LIGHTBEAST_MAX]);
void RunEconomyRestorePursuit(const PursuitCredit saved[MON_HUNTER_MAX+LIGHTBEAST_MAX]);
void RunEconomyFloorGold(void);
float BenchRestPriceMul(void);
float BenchRhythmHealBonus(void);
float BenchSearchTimeMul(void);
float BenchCrankTimeMul(void);
#endif
