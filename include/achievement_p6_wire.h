#ifndef CANITY_ACHIEVEMENT_P6_WIRE_H
#define CANITY_ACHIEVEMENT_P6_WIRE_H
#include "common.h"
#define ACHIEVEMENT_P6_READY 1
/* Independent sidecar: no legacy IDs or fixed save layout changes. */
typedef struct {
    uint32_t schema, cleanCandidate, witnessArmed, finished;
    int32_t witnessFloor, witnessSeed;
} AchievementP6Wire;
void AchievementP6BeginRun(void);
void AchievementP6OrdinarySearch(void);
void AchievementP6ContainerSearch(int requiredObjectiveFuse);
void AchievementP6SealRequested(void);
void AchievementP6CancelSeal(void);
void AchievementP6Finish(int survived);
int AchievementP6EmptyHanded(void);
int AchievementP6UnderWarden(void);
void AchievementP6Capture(AchievementP6Wire *out);
int AchievementP6Validate(const AchievementP6Wire *in);
void AchievementP6Restore(const AchievementP6Wire *in);
#endif
