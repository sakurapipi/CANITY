#ifndef CANITY_AIRLOCK_EFFECTS_P6_H
#define CANITY_AIRLOCK_EFFECTS_P6_H
#include "common.h"
#define AIR_P6_EFFECT_LIMIT 16
#define AIR_P6_EFFECT_ACTORS 10
#define AIR_P6_EFFECT_WIRE_VERSION 1u
/* itemCode=inventory ID+1; 15=spider web, 16=actual stolen-money bag.
   None=0 requires zero rest. All coordinates belong to EAST local cabin. */
typedef struct {uint32_t itemCode,flags;float x,y,ttl,radius,aux;} AirP6EffectRecord;
typedef struct {uint32_t role,seen,redirected,flags;float x,y,dx,dy,ttl,tail,travel,beat;float slow[AIR_P6_EFFECT_ACTORS],lost[AIR_P6_EFFECT_ACTORS];} AirP6RoleRecord;
typedef struct {uint32_t version,floor,seed,region;AirP6EffectRecord zones[AIR_P6_EFFECT_LIMIT];AirP6RoleRecord role;uint32_t phasePlaced;float phaseX,phaseY,phaseCast;float contact[AIR_P6_EFFECT_ACTORS];} AirP6EffectWire;
typedef char AirP6EffectWireFixed[(sizeof(AirP6EffectRecord)==28&&sizeof(AirP6RoleRecord)==128&&sizeof(AirP6EffectWire)==648)?1:-1];
int AirP6EffectCapture(AirP6EffectWire *wire);
int AirP6EffectValidate(const AirP6EffectWire *wire);
int AirP6EffectRestore(const AirP6EffectWire *wire); /* NULL clears */
/* Actual read-only render views; item 14 local web, 15 money bag. */
int AirP6EffectAt(int slot,int *item,float *x,float *y,float *radius,float *ttl);
int AirP6RoleAt(int *role,float*x,float*y,float*dx,float*dy,float*ttl);
int AirP6PhaseAt(float*x,float*y);
void AirP6EffectClearPhasePlacement(void);
void AirP6EffectCollapseJournal(int restore);
int AirP6EffectRevealAt(float x,float y,int item);
int AirP6EchoActor(int id);
int AirP6RoleActivate(int role,float duration,float *tx,float *ty);
int AirP6RoleLocalActive(void);
float AirP6RoleRemaining(void);
int AirP6EffectDirect(int item,float charge); /* -1 flight, 0 refuse, 1 committed (caller consumes) */
int AirP6EffectInteract(void); /* collect real local money bag */
int AirP6EffectAbilityEdge(void); /* arm local folded decoy before same role key */
int AirP6EffectPhaseEdge(void); /* Q/cast request; no spend on invalid anchor */
int AirP6EffectWebAt(float x,float y);
void AirP6EffectSpawnWeb(float x,float y,float ttl);
float AirP6EffectNoise(float x,float y,int footstep);
float AirP6EffectSmoke(float x,float y,float tx,float ty);
#endif
