#ifndef CANITY_AIRLOCK_P6_H
#define CANITY_AIRLOCK_P6_H
#include "common.h"
/* The saved avatar remains anchored in the maze; separate airlock coordinates
   never index the fixed atlas, including on vertically packed floors. */
enum { AIR_P6_MAZE=0, AIR_P6_WEST=1, AIR_P6_EAST=2 };
#define AIR_P6_SPECIAL_COUNT 5
typedef struct {uint32_t entered;float x,y,hit,stun,speed;} AirP6ActorWire;
typedef struct AirStationWireP6 {
    uint32_t version,layout,floor,region;
    int32_t westX,westY,eastX,eastY;
    float u,v;
    uint32_t restUsed,skipPending;
    AirP6ActorWire special[AIR_P6_SPECIAL_COUNT];
} AirStationWireP6;
int AirP6Capture(AirStationWireP6 *out);
int AirP6Validate(const AirStationWireP6 *in);
int AirP6Restore(const AirStationWireP6 *in);
int AirP6External(void);
int AirP6HasOutgoing(void);
int AirP6ChargeFocused(void);
int AirP6SpawnReserved(float x,float y);
int AirP6Rest(void);
int AirP6RestUsed(void);
int AirP6Terminal(void);
int AirStationFace(void);
void AirCollapseJournal(int restore);
int AirP6ThreatSlots(void);
int AirP6OpenBench(void);
int AirP6WardenWitness(void);
/* -1 normal world route; 0 closed/occluded; 1 projected through open throat. */
int AirP6Acoustic(float *x,float *y,float *gain);
int AirP6CombatInputAllowed(void);
int AirP6StoneAt(int slot,float *x,float *y,float *z);
#endif
