#ifndef COMBAT_P6_WIRE_H
#define COMBAT_P6_WIRE_H
#include "common.h"
/* Versioned independent chunk; SaveBlob and original TacticalWire are frozen. */
#define COMBAT_DUST_LIMIT 64
typedef struct { uint32_t x,y,ttl; } CombatDustWire;
typedef struct { uint32_t version,seed; int32_t floor; uint32_t scavSeconds; CombatDustWire dust[COMBAT_DUST_LIMIT]; } CombatP6Wire;
void CombatP6Capture(CombatP6Wire*);
int CombatP6Validate(const CombatP6Wire*);
void CombatP6Restore(const CombatP6Wire*);
void CombatDustReset(void);
void CombatDustTick(float dt);
void CombatDustMark(float x,float y,float seconds);
float CombatDustRemaining(float x,float y);
void CombatDustRelocate(float oldX,float oldY,float x,float y);
#endif
