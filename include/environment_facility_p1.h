/* Preview 1: shared authoritative facility actions for generation, render, and interaction. */
#ifndef CANITY_ENV_FACILITY_P1_H
#define CANITY_ENV_FACILITY_P1_H
#include "environment_256.h"
unsigned EnvP5CandidateMask(void);
unsigned EnvP5AttemptMask(void);
unsigned EnvP5LegalMask(void);
int EnvP5MagneticTrigger(int index,int commit);
int EnvP5F8ControlPoint(int mode,float *x,float *y);
int EnvP5F8Focused(void);
const char *EnvP5GateStatus(void);
int EnvP5GateReady(float x,float y,char *reason,int cap);
float EnvP5GateBlockedPulse(void);
int EnvP5BlockedGateEnd(void);
int EnvP5PuddleRipple(int index,float *dx,float *dy,float *alpha);
int EnvP1FacilitySpawnPlan(EnvWorldObject *o,unsigned seed);
int EnvP1FixtureLocalReach(float ax,float ay,float bx,float by,int budget);
int EnvP1JetAt(const EnvWorldObject *o,float x,float y);
int EnvP1FanArea(float x,float y,float radius);
int EnvP1BroadcastStart(int index);
const char *EnvP1FacilityHint(int index);
float EnvP1ServiceLamp(float x,float y);
int EnvP1FacilityChoice(int index,int delta);
void EnvP1CancelFacilityChoices(void);
#endif
