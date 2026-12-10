#ifndef CANITY_ROLE_RUNTIME_SAVE_H
#define CANITY_ROLE_RUNTIME_SAVE_H
#include "common.h"
#include "entity.h"
#define ROLE_ACTOR_COUNT (MON_HUNTER_MAX+LIGHTBEAST_MAX)
/* v47 is for the Windows candidate ABI. Fixed families/slots refer to the saved
   actor population, not newly generated monsters or process addresses. */
typedef struct {
    int32_t present, role, floor, roomSeed;
    float timers[16], slowUntil[ROLE_ACTOR_COUNT], lostSight[MON_HUNTER_MAX];
    int32_t bits[7], affected[ROLE_ACTOR_COUNT];
    uint32_t redirected;
    Monster actors[ROLE_ACTOR_COUNT]; /* v47 frozen layout, path caches cleared */
    int32_t spawnCount;
    float spawnTime, breathTime;
} RoleRuntimeWire;
typedef char CandidateMonsterLayoutFrozenAtV47[(sizeof(Monster)==908)?1:-1];
void RoleRuntimeCapture(RoleRuntimeWire *w);
int RoleRuntimeValid(const RoleRuntimeWire *w,int role,int floor,int roomSeed);
void RoleRuntimeApply(const RoleRuntimeWire *w);
void RoleHunterClockCapture(int32_t *count,float *elapsed,float *breath);
void RoleHunterClockApply(int32_t count,float elapsed,float breath);
#endif
