#include "achievement_p6_wire.h"
#include "common.h"
#include "state.h"
#include "loop_api.h"
#include "map_rooms.h"
#include "world_api.h"
#include "warden.h"
#include "vertical258.h"
#include "protocol.h"
#include "airlock.h"
#include "airlock_p6.h"
static AchievementP6Wire proof={.schema=1};
static int classic(void){
    return !trainingMode&&!isEndlessRun&&!campaignMode&&!dailyMode&&!protocolRun.story;
}
void AchievementP6BeginRun(void){
    proof=(AchievementP6Wire){.schema=1,.cleanCandidate=(unsigned)classic()};
}
void AchievementP6OrdinarySearch(void){proof.cleanCandidate=0;}
void AchievementP6ContainerSearch(int needed){if(!needed)AchievementP6OrdinarySearch();}
void AchievementP6CancelSeal(void){
    proof.witnessArmed=0;
    proof.witnessFloor=0;
    proof.witnessSeed=0;
}
void AchievementP6SealRequested(void){
    AchievementP6CancelSeal();
    if(!runInProgress || trainingMode || protocolRun.story)return;
    int seen=AirP6External()?AirP6WardenWitness():
        WardenActive()&&WardenWatching()&&VerticalContact(WardenX(),WardenY(),posX,posY);
    if(!seen)return;
    proof.witnessArmed=1;
    proof.witnessFloor=currentLevel;
    proof.witnessSeed=roomSeedUsed;
}
void AchievementP6Finish(int survived){
    if(!survived || trainingMode || !gameWon){
        proof.cleanCandidate=0;proof.finished=0;AchievementP6CancelSeal();return;
    }
    if(!classic())proof.cleanCandidate=0;
    if(proof.witnessFloor!=currentLevel || proof.witnessSeed!=roomSeedUsed)
        AchievementP6CancelSeal();
    proof.finished=1;
}
int AchievementP6EmptyHanded(void){return proof.finished&&proof.cleanCandidate&&gameWon&&!trainingMode;}
int AchievementP6UnderWarden(void){
    return proof.finished&&proof.witnessArmed&&gameWon&&!trainingMode&&
           proof.witnessFloor==currentLevel&&proof.witnessSeed==roomSeedUsed;
}
void AchievementP6Capture(AchievementP6Wire *out){if(out)*out=proof;}

void AchievementP6Restore(const AchievementP6Wire *in){
    /* Historical runs have no complete search history and no causal
       seal witness. No retroactive award; future actual seals can qualify. */
    proof=(AchievementP6Wire){.schema=1};
    if(AchievementP6Validate(in)){
        proof=*in;proof.finished=0; /* only live settlement mints an award */
        if(proof.witnessArmed&&(proof.witnessFloor!=currentLevel||
           proof.witnessSeed!=roomSeedUsed))AchievementP6CancelSeal();
    }
}
