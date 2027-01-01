/* Preview 1: simulation-owned, per-birth facility state. IDs are local to the
   (run UID, floor seed, floor, generator) key. Never put counters in the
   renderer or key instances by kind, array index or current coordinates. */
#ifndef CANITY_ENVIRONMENT_P1_STATE_H
#define CANITY_ENVIRONMENT_P1_STATE_H
enum { P5_EPOCH=0x00100000u,P5_BATTERY=0x00200000u,P5_STONE=0x00400000u,
       P5_STOCK=P5_BATTERY|P5_STONE };
typedef struct {
    unsigned stableId; /* 1-based birth ordinal, independent of array order */
    int variant, reward, choice;
    int containerRef; /* 0 = none; otherwise stable container slot + 1 */
    float originX, originY, pairX, pairY;
    float hold, auxTime;
    unsigned flags;
} EnvP1State;
#endif
