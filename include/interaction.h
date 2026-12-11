/* Narrow contract: owned by the corresponding loop module. */
#ifndef CANITY_INTERACTION_H
#define CANITY_INTERACTION_H

#include "common.h"

enum { INTERACT_STORY_DEVICE = 5 };
void InteractionRefreshTargets(void);
float HeldInteractionSeconds(int kind);

#endif
