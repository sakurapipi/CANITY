#ifndef CANITY_NET_INTERP_OPT_H
#define CANITY_NET_INTERP_OPT_H

#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#include "network/net_protocol.h"

/* CANITY 2.6.0 Connection (C6 Balance & Stability)
 * 80-120ms adaptive presentation interpolation jitter buffer (section 09.2)
 * and distant-entity frequency tiering (near 25Hz, distant/cross-region 5-15Hz). */

#define NET_INTERP_MIN_MS    80.0f
#define NET_INTERP_MAX_MS    120.0f
#define NET_INTERP_BUF_SLOTS 8

typedef struct {
    int              valid;
    double           recvTimeSec;
    NetWorldSnapshot snap;
} NetInterpSample;

typedef struct {
    NetInterpSample samples[NET_INTERP_BUF_SLOTS];
    int             count;
    float           targetDelayMs; /* Dynamically adapts within [80, 120] ms */
    float           jitterEwmaMs;
    double          lastRecvSec;
} NetInterpBuffer;

void NetInterpInit(NetInterpBuffer *buf);
void NetInterpPush(NetInterpBuffer *buf, double nowSec, const NetWorldSnapshot *snap, int rttMs);

/* Evaluates smoothed remote player & hunter poses at (nowSec - targetDelayMs/1000).
 * Returns 1 if an interpolated state was applied to CoopWorld(). */
void NetApplySeatPose(CoopPlayerState *p,const NetSnapPlayer *sp,int local);
int  NetInterpApply(const NetInterpBuffer *buf, double nowSec, int localPid);

/* Server-side distant-entity relevance filter (section 09.2: distant entities 5-15Hz).
 * Returns 1 if entity at (ex,ey) should be refreshed on this snapshot tick for observer pid. */
int  NetServerEntityRelevanceDue(uint32_t snapSeq, int sameRegion, float distTiles);

void NetFilterVisibleHunters(NetWorldSnapshot *out, NetSnapHunter history[MON_HUNTER_MAX],
                             const CoopPlayerState *observer, uint32_t seq);
#endif /* CANITY_NET_INTERP_OPT_H */
