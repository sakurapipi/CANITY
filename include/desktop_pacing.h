#ifndef CANITY_DESKTOP_PACING_H
#define CANITY_DESKTOP_PACING_H

#include "common.h"

/* Cap < 0: menu/inactive; 0: unlimited; > 0: optional foreground limit.
   Deadlines use QPC wall seconds. The idle path still wakes for window input. */
typedef struct {
    int cap;
    double due;
} DesktopFramePacer;

static inline int DesktopFrameReady(DesktopFramePacer *p, int active, int cap,
                                    double now, int dirty) {
    if (!active) { p->cap = -1; return dirty != 0; }
    if (p->cap != cap) { p->cap = cap; p->due = now; }
    if (cap <= 0) return 1;
    if (now < p->due) return 0;
    double interval = 1.0 / (double)cap;
    p->due += interval;
    if (p->due <= now) p->due = now + interval; /* Don't burst after a stall. */
    return 1;
}

static inline unsigned DesktopFrameWaitMs(const DesktopFramePacer *p,
                                          double nextLogic, double now) {
    if (p->cap < 0) return 4; /* Dirty menus and input wake separately. */
    if (p->cap == 0) return 0; /* No wait API (including Sleep(0)). */
    double remaining = (p->due < nextLogic ? p->due : nextLogic) - now;
    if (remaining <= 0.0) return 0;
    if (remaining > 0.100) return 100;
    return (unsigned)ceil(remaining * 1000.0);
}

/* Key-down edges from the message pump must survive render-only iterations and
   be released after ONE logic update, not replayed during catch-up updates. */
static inline void DesktopAdvanceLogic(double *accum, double dt, double step,
                                       void (*tick)(void), void (*clearEdges)(void)) {
    *accum += dt;
    int steps = 0;
    while (*accum >= step && steps < 16) {
        tick();
        clearEdges();
        *accum -= step;
        ++steps;
    }
    if (steps >= 16) *accum = 0.0;
}

#endif
