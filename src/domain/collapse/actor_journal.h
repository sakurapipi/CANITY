#pragma once
void CollapseSpiderState(int restore);
void CollapseNeutralState(int restore);
void CollapseCollectorState(int restore);
void CollapseScavengerState(int restore);
void CollapseWardenState(int restore);
void CollapseHunterState(int restore);
void CollapseSuspicionState(int restore);
void CollapseRoomState(int restore);
int CollapseCandidatePosition(float *x,float *y);
int CollapseSpiderRelocate(void);
int CollapseCollectorRelocate(void);
int CollapseScavengerRelocate(void);
int CollapseWardenRelocate(void);
int CollapseNeutralRelocate(void);
static inline void CollapseActorJournal(int restore){
    CollapseSpiderState(restore);
    CollapseNeutralState(restore);
    CollapseCollectorState(restore);
    CollapseScavengerState(restore);
    CollapseWardenState(restore);
    CollapseHunterState(restore);
    CollapseSuspicionState(restore);
    CollapseRoomState(restore);
}
