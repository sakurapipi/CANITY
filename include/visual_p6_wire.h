#ifndef CANITY_VISUAL_P6_WIRE_H
#define CANITY_VISUAL_P6_WIRE_H
#include "common.h"
/* Coordinates are unsigned cell IDs, latest first in each deck. No pointers
   or render objects in the save format. Explicit padding; no native longs. */
typedef struct {
    int32_t level, seed;
    uint8_t count[3], reserved;
    uint8_t xy[3][18][2];
} VisualP6Wire;
void VisualP6Capture(VisualP6Wire *out);
int VisualP6Validate(const VisualP6Wire *in);
void VisualP6Restore(const VisualP6Wire *in);
void VisualP6TrackPosition(void);
int VisualP6TrailCell(int deck,int x,int y);
#endif
