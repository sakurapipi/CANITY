#ifndef CANITY_COOP_SIM_H
#define CANITY_COOP_SIM_H

#include "coop/coop_types.h"

/* Authoritative 120Hz multi-player simulation core (shared by client & headless server). */

/* Begin from the committed lobby, without applying an economic receipt. */
int  CoopSimStartPreparedMatch(unsigned int matchId, unsigned int seed);
int  CoopSimStartMatch(CoopMode mode, CoopTier tier, int playerCount, unsigned int seed);
int  CoopSimSetupFloor(int floor, unsigned int floorSeed);
void CoopSimShutdown(void);

/* Step authoritative world by dt (typically COOP_TICK_DT = 1/120s). */
int CoopTickReservations(void);
void CoopSimStep(const CoopInputFrame inputs[COOP_MAX_PLAYERS], float dt);

/* Explicit player-ID rule operations (section 09.2). */
void CoopSimPredictLocal(int pid,const CoopInputFrame *in,float dt);
void CoopSimStepPlayer(int pid, const CoopInputFrame *in, float dt);
void CoopSimEmitSound(int sourcePid, CoopRegion region, float x, float y,
                      float strength, float maxRadius, float ttl, int kind);
int CoopFieldLand(int pid, int item, CoopRegion region, float x,float y);
void CoopFieldsTick(float dt);
void CoopFieldsProjectNative(void);
int CoopFieldView(int slot,CoopRegion region,int *item,float *x,float *y,float *r,float *ttl);
int CoopFieldBlocksSight(CoopRegion region,float x,float y,float tx,float ty);
float CoopFieldPace(CoopRegion region,int family,float x,float y);
void CoopSimTickSoundsAndHunters(float dt);
void CoopSimTryDoorInteraction(int pid, const CoopInputFrame *in, float dt);

/* Client frame hook called from loop_frame.c (zero-cost no-op in single-player). */
int  CoopClientFrameHook(float dt);

/* Section 11 fixed C1 baseline dual-player regression scenario:
 * A inside west-open station (light off, hiding in booth), B in maze throwing decoy.
 * Hunter switches to B's decoy sound; A stays unpolluted; rendezvous + seal pays
 * floor-clear gold strictly once per player. */
typedef struct {
    int ok;
    int hunterSwitchedToB;
    int playerAUnpolluted;
    int playerBDecoyEmitted;
    int doorSealedCleanly;
    int floorClearPaidOnceA;
    int floorClearPaidOnceB;
    int duplicateClearBlocked;
    int tabReleasedCleanly;
    float playerASanity, playerABattery;
    float playerBSanity, playerBBattery;
    int playerAGold, playerBGold;
    int hunterTargetPlayerId;
    int pressureFixed1000;
} CoopC1ScenarioReport;

int CoopSimRunC1BaselineScenario(CoopC1ScenarioReport *out);

#endif /* CANITY_COOP_SIM_H */
