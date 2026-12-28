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
/* Only an existing, explored, ordinary last fuse may receive a map hint.
   No unknown cells are revealed and no loot/lock state is modified. */
int InteractionKnownFinalFuse(void);

#endif
