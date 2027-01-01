#ifndef CANITY_PRACTICE_DRILLS_256_H
#define CANITY_PRACTICE_DRILLS_256_H
int PracticeDrillActive256(void);
int UiTrainingControlsActive(void);
int UiTrainingControlsKey(int vk,int repeat);
int UiTrainingControlsClick(int x,int y);
int PracticeDrillInput256(int vk,int repeat);
const char *PracticeDrillPrompt256(void);
void PracticeDrillStart256(int index);
int PracticeAtrium259(void);
void PracticeStoneLaunch259(int index,float x,float y);
void PracticeStoneImpact259(int index,float x,float y,int landed);
void PracticeFieldTick259(void);
void PracticeSealComplete259(void);
#endif
