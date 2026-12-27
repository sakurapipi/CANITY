/* Narrow contract: owned by the corresponding loop module. */
#ifndef CANITY_INTERACTION_H
#define CANITY_INTERACTION_H

#include "common.h"

enum { INTERACT_STORY_DEVICE = 5 };
void InteractionRefreshTargets(void);
/* Same range, sight and facing for prompts and operation. Supply the actual
   object coordinates (not the stand-off location) and current slot identity. */
int InteractionCanFocus(int anchorKind,int slot,float x,float y,float maxRange,float minFacing);
float HeldInteractionSeconds(int kind);

#endif
