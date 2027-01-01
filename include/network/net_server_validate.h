#ifndef CANITY_NET_SERVER_VALIDATE_H
#define CANITY_NET_SERVER_VALIDATE_H

#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#include "coop/coop_types.h"
#include "network/net_transport.h"

/* CANITY 2.6.0 Connection (C3 Online)
 * Basic authoritative server validation & anti-abuse rate limiting (section 09.3):
 *   - Per-IP request rate limiter & room-code brute-force throttling
 *   - Input frame sanity validation (finite floats, speed/turn clamps, item bounds)
 *   - Correction telemetry (network jitter triggers correction, never blind bans) */

#define NET_RATE_TABLE_SLOTS 64

typedef struct {
    uint32_t ipv4;
    uint32_t windowStartMs;
    uint32_t reqCount;
    uint32_t codeAttemptCount;
    uint32_t blockedUntilMs;
} NetIpRateEntry;

typedef struct {
    NetIpRateEntry slots[NET_RATE_TABLE_SLOTS];
} NetRateLimiter;

typedef struct {
    uint32_t totalFrames;
    uint32_t sanitizedFrames;
    uint32_t positionCorrections;
    uint32_t rejectedPackets;
} NetPlayerValidationStats;

void NetRateLimiterInit(NetRateLimiter *rl);
/* Returns 1 if allowed, 0 if rate-limited. */
int  NetRateLimiterAllow(NetRateLimiter *rl, uint32_t ipv4, uint32_t nowMs, int isRoomCodeLookup);

/* Sanitizes a client input frame before feeding into authoritative CoopSimStep.
 * Returns 1 if frame was clean, 0 if anomalous values were clamped/corrected. */
int  NetServerValidateInput(CoopInputFrame *in, NetPlayerValidationStats *stats);

/* Validates an authoritative post-step displacement against max legal tick distance. */
int  NetServerCheckStepBounds(float prevX, float prevY, float nextX, float nextY,
                              float dt, NetPlayerValidationStats *stats);

#endif /* CANITY_NET_SERVER_VALIDATE_H */
