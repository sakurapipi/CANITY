/* Internal orchestration contract for loop modules, not domain state access. */
#ifndef CANITY_LOOP_PRIVATE_H
#define CANITY_LOOP_PRIVATE_H
#include "common.h"

enum { START_NORMAL = 0, START_ENDLESS, START_DAILY, START_CAMPAIGN, START_TRAINING,
       START_GUIDE, START_STORY };

void LoopQueueStart(int mode, int stage);
void LoopResetDecoyCooldown(void);
void LoopResetMapHold(void);
void LoopClearInputEdges(void);
void LoopCancelTransientInput(void);
void LoopFenceStoryInput(void);
int LoopStoryInputBlocked(int vk);
int LoopStoryFreshPress(int action);
void LoopReleaseStoryInput(int vk);
void LoopConsumeKeyUntilUp(int vk);
void LoopClearPurchaseConfirmations(void);
int LoopGameplayKeyBound(int vk);
void LoopBeginBankEdit(void);
void LoopPrepareBankStart(int mode,int stage);
void LoopBankRestoreReference(int carry,int risk);
int LoopBankWarn(void);
int LoopBankWarnChoice(void);
int LoopBankQuoteRefund(void);
int LoopBankOpeningTier(void);
int LoopBankOpeningBand(void);
int LoopBankOpeningMatches(int tier);
unsigned LoopBankRunSeed(unsigned fallback);
void LoopBankAbort(void);
int LoopBankAuthorized(void);
int LoopBankAcceptRun(int mode,int stage);
void LoopBankFinishRun(int success);
void LoopConfirmBankEdit(void);
int LoopBankEditDirty(void);
void LoopBankSavedPreferences(int *carry,int *risk);
void LoopCheckAchievements(void);
void LoopResetHuntAchievements(void);
int LoopIsMouseButton(int vk);
void LoopSelectVisibleSlot(int n);

/* Game-owned orchestration state used by these loop stages. */
extern float walkTimer;
extern float walkStepTimer;
extern int exitGoDeeper;
extern float lastExtractDepthMul;
extern float slashMaxDist;
extern int ultKind;
extern int safehouseHoverRow;
extern int safehouseHoverTab;
extern float floorStartTime;
extern int g_throwOk;

void EnsureThrowSelectedValid(void);

void UpdateExplored(void);

void BankSettle(int survived);
void BankSettleWithBonus(int survived, int endingBonus);

float GoldSearchAt(int level);

void MouseToLogical(int* mx, int* my);

void HitTestMenu(int mx, int my);

#endif
