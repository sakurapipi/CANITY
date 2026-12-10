/* Observe frame order without making gameplay depend on the diagnostics. */
#include "common.h"
#include "core_tick.h"

static int s_highest = -1;
static int s_violations = 0;
static char s_lastMsg[96] = "";

const char* TickName(TickId id) {
    switch (id) {
    case TICK_HATCH:    return "hatch";
    case TICK_COLLAPSE: return "collapse";
    case TICK_THROWING: return "throwing";
    case TICK_SMOKES:   return "smokes";
    case TICK_ECONOMY:  return "economy";
    case TICK_EXIT:     return "exit";
    default:            return "?";
    }
}

void TickFrameBegin(void) {
    s_highest = -1;
    s_violations = 0;
    s_lastMsg[0] = '\0';
}

void TickMark(TickId id) {
    if ((unsigned)id >= (unsigned)TICK_COUNT) {
        ++s_violations;
        snprintf(s_lastMsg, sizeof s_lastMsg, "invalid tick id: %u", (unsigned)id);
        return;
    }
    if ((int)id != s_highest + 1) {
        ++s_violations;
        if ((int)id <= s_highest)
            snprintf(s_lastMsg, sizeof s_lastMsg, "%s repeated or late after %s",
                     TickName(id), TickName((TickId)s_highest));
        else
            snprintf(s_lastMsg, sizeof s_lastMsg, "expected %s before %s",
                     TickName((TickId)(s_highest + 1)), TickName(id));
    }
    if ((int)id > s_highest) s_highest = (int)id;
}

int TickOrderViolations(void) { return s_violations; }
const char* TickLastViolation(void) { return s_lastMsg; }
int TickFrameComplete(void) { return !s_violations && s_highest == TICK_COUNT - 1; }
