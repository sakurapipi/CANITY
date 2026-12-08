/* Ordered observation points in src/loop_frame.c:Update.
 * A normal play frame crosses every mark. Modals and other early exits may
 * stop after any prefix (including the empty prefix). Diagnostics never
 * drive gameplay. Keep markers immediately beside the corresponding call.
 */
#ifndef CANITY_CORE_TICK_H
#define CANITY_CORE_TICK_H

typedef enum {
    TICK_HATCH = 0,      /* Advance hatch animation / effects. */
    TICK_COLLAPSE,       /* Collapse gate may stop the frame here. */
    TICK_THROWING,       /* Advance shots before smoke effects. */
    TICK_SMOKES,
    TICK_ECONOMY,        /* Observe run economy after world updates. */
    TICK_EXIT,           /* Only then evaluate exit progression. */
    TICK_COUNT
} TickId;

const char* TickName(TickId id);
void TickFrameBegin(void);      /* Call for every Update, even modal frames. */
void TickMark(TickId id);
int TickOrderViolations(void);
const char* TickLastViolation(void);
int TickFrameComplete(void);    /* All marks observed in order this frame. */

#endif /* CANITY_CORE_TICK_H */
