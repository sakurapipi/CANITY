#ifndef CANITY_NET_RESUME_CLOCK_H
#define CANITY_NET_RESUME_CLOCK_H
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#include "coop/coop_types.h"
/* The stored value is the last live seat contact, or the observed loss time.
 * A client hint cannot guarantee admission: the authority checks its actual lease. */
static inline int NetResumeNeedsStamp(uint32_t stamp,uint32_t now) {
    return now && (!stamp || stamp>now || now-stamp>=10u);
}
static inline int NetResumeIsRecent(uint32_t stamp,uint32_t now) {
    return stamp && stamp<=now && now-stamp<=(uint32_t)COOP_DISCONNECT_GRACE_S;
}
#endif
