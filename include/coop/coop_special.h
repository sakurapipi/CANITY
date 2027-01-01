#ifndef CANITY_COOP_SPECIAL_H
#define CANITY_COOP_SPECIAL_H
#include "coop/coop_session.h"
void CoopSpecialsBeginFloor(void);
int CoopSpecialCounterReady(int index,int pid,float window);
void CoopSpecialWrench(int index,int kind,float push,float stun,float dx,float dy);
void CoopSpecialsTick(float dt);
float CoopSpecialMoveFactor(int pid,unsigned edge);
int SpiderCoopSeedPose(float*x,float*y);
#ifdef CANITY_WEB
/* Offline Web deliberately omits the multiplayer simulation. Keep the existing
 * single-player monster getters rather than linking a network-world singleton. */
static inline const CoopSpecialActor *CoopSpecialView(int id) { (void)id; return 0; }
#else
const CoopSpecialActor *CoopSpecialView(int id); /* NULL in single player */
#endif
float CoopWardenWarnWindow(void);
#endif
