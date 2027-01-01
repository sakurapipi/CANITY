/* Narrow contract: owned by the corresponding loop module. */
#ifndef CANITY_WRENCH_H
#define CANITY_WRENCH_H

#include "common.h"

extern float wrenchSwingT, wrenchCharge;
extern float wrenchHitFlashT, wrenchSwingFxT;
void WrenchStartSwing(float charge);
void WrenchSwingStartForTest(float charge);
void WrenchTick(float dt);
void WrenchFenceSpace(void);
void WrenchKnockUpdate(float dt);
void WrenchCancelThrowP6(void);
void WrenchCancelEdgeP6(int vk,int pressed);
void WrenchConsumeCancelPress(void);


/* Per-floor wrench usage state. */

#endif
