#ifndef CANITY_STATION_COMBAT_P6_H
#define CANITY_STATION_COMBAT_P6_H
#include "airlock.h"

/* Door normal points from atlas into cabin. Local +X is always east,
   +Y points south, and east exit/old floor crosses u=1; west arrival u=6. */
int AirP6PortalToLocal(AirDoor door,float atlasX,float atlasY,float *u,float *v);
int AirP6PortalToMaze(AirDoor door,float u,float v,float *atlasX,float *atlasY);
int AirP6LocalClear(float x,float y,float tx,float ty);
int AirP6LocalPosition(float x,float y);
int AirP6LocalActor(int id,float *x,float *y);
void AirP6InterruptLocal(int id,float stun);
void AirP6PushLocal(int id,float dx,float dy);

/* Flight wire is independent of the player's region. EAST local flights may
   exist while player is in MAZE/OUT, ENTRY or closing SEAL, never WEST. */
#define AIR_P6_FLIGHT_COUNT 4
#define AIR_P6_FLIGHT_WIRE_VERSION 1u
typedef struct {
    uint32_t active,item,hitMask;
    float x,y,z,vx,vy,vz,life,age,charge;
} AirP6FlightRecord;
typedef struct {
    uint32_t version,floor;
    int32_t roomSeed;
    uint32_t region;
    AirP6FlightRecord flight[AIR_P6_FLIGHT_COUNT];
} AirP6FlightWire;
typedef char AirP6FlightWireFixed[(sizeof(AirP6FlightWire)==208 && sizeof(AirP6FlightRecord)==48 && MAX_SHOTS==AIR_P6_FLIGHT_COUNT)?1:-1];
int AirP6FlightCapture(AirP6FlightWire *wire);
int AirP6FlightValidate(const AirP6FlightWire *wire);
int AirP6FlightRestore(const AirP6FlightWire *wire);
int AirP6ProjectileAt(int slot,float *x,float *y,float *z,int *item,int *active);
void AirP6FlightCollapseJournal(int restore);
void AirP6FlightCollapseAccepted(void);

/* Shared projectile import: called before the world flight collision check,
   returns 1 only after same projectile committed into a valid cabin slot. */
int AirP6ImportShot(int worldSlot,float nextX,float nextY,float nextZ);
void AirP6MazeFlightTick(float dt);
int AirP6ImportFlare(int worldSlot,float nextX,float nextY,float nextZ);
int AirP6PhaseTransit(float x,float y,float z,float nx,float ny,float nz);
int AirP6ProjectileTransit(float x,float y,float z,float nx,float ny,float nz,float radius);

/* Combat effects: canonical inventory ID, validated region-local effects. */
int AirP6EffectCanUse(int item);
void AirP6EffectImpact(int item,float u,float v,float charge,unsigned hitMask);
void AirP6EffectTick(float dt);
float AirP6EffectSpeed(int id,float x,float y);
int AirP6EffectTarget(int id,float x,float y,float *tx,float *ty);
void AirP6EffectsReset(void);
#endif
