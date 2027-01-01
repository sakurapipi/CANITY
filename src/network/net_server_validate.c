/* CANITY 2.6.0 Connection (C3 Online)
 * Authoritative input sanitization, per-IP rate limiting, and transport adapter wiring. */

#include "network/net_server_validate.h"
#include "network/net_transport_adapter.h"
#include "network/net_online_protocol.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

/* Default transport backend adapter (isolates C99 engine from Winsock/GNS). */
static const NetTransportAdapter kNativeUdpAdapter = {
    NET_BACKEND_NATIVE_UDP,
    "NativeWinSock2-UDP-SipHash",
    NetTransportInit,
    NetTransportShutdown,
    NetSocketOpen,
    NetSocketClose,
    NetSocketSend,
    NetSocketRecv
};

const NetTransportAdapter *NetTransportActiveAdapter(void) {
    return &kNativeUdpAdapter;
}

void NetRateLimiterInit(NetRateLimiter *rl) {
    if (!rl) return;
    memset(rl, 0, sizeof(*rl));
}

int NetRateLimiterAllow(NetRateLimiter *rl, uint32_t ipv4, uint32_t nowMs, int isRoomCodeLookup) {
    if (!rl) return 1;
    int slot = -1;
    int oldest = 0;
    for (int i = 0; i < NET_RATE_TABLE_SLOTS; i++) {
        if (rl->slots[i].ipv4 == ipv4) { slot = i; break; }
        if (rl->slots[i].ipv4 == 0u && slot < 0) slot = i;
        if ((int32_t)(rl->slots[i].windowStartMs - rl->slots[oldest].windowStartMs) < 0) oldest = i;
    }
    if (slot < 0) slot = oldest;

    NetIpRateEntry *e = &rl->slots[slot];
    if (e->ipv4 != ipv4) {
        memset(e, 0, sizeof(*e));
        e->ipv4 = ipv4;
        e->windowStartMs = nowMs;
    }
    if (e->blockedUntilMs != 0u && (int32_t)(nowMs - e->blockedUntilMs) < 0) {
        return 0;
    }
    if ((uint32_t)(nowMs - e->windowStartMs) >= NET_ONLINE_RATE_WINDOW_MS) {
        e->windowStartMs = nowMs;
        e->reqCount = 0u;
        e->codeAttemptCount = 0u;
        e->blockedUntilMs = 0u;
    }
    e->reqCount++;
    if (isRoomCodeLookup) {
        e->codeAttemptCount++;
        if (e->codeAttemptCount > NET_ONLINE_CODE_TRIES_MAX) {
            e->blockedUntilMs = nowMs + 15000u; /* 15s cooldown against brute-force room code guessing */
            return 0;
        }
    }
    if (e->reqCount > 120u) {
        e->blockedUntilMs = nowMs + 5000u;
        return 0;
    }
    return 1;
}

int NetServerValidateInput(CoopInputFrame *in, NetPlayerValidationStats *stats) {
    if (!in) return 0;
    int clean = 1;
    if (stats) stats->totalFrames++;

    if (!isfinite(in->moveForward)) { in->moveForward = 0.0f; clean = 0; }
    if (!isfinite(in->moveStrafe))  { in->moveStrafe = 0.0f;  clean = 0; }
    if (!isfinite(in->turnYawDelta))   { in->turnYawDelta = 0.0f;   clean = 0; }
    if (!isfinite(in->turnPitchDelta)) { in->turnPitchDelta = 0.0f; clean = 0; }
    if (!isfinite(in->throwCharge))    { in->throwCharge = 0.0f;    clean = 0; }

    /* Clamp normalized movement intent (prevents speed-hack vector amplification). */
    if (in->moveForward > 1.0f)  { in->moveForward = 1.0f;  clean = 0; }
    if (in->moveForward < -1.0f) { in->moveForward = -1.0f; clean = 0; }
    if (in->moveStrafe > 1.0f)   { in->moveStrafe = 1.0f;   clean = 0; }
    if (in->moveStrafe < -1.0f)  { in->moveStrafe = -1.0f;  clean = 0; }
    float mag2 = in->moveForward * in->moveForward + in->moveStrafe * in->moveStrafe;
    if (mag2 > 1.05f) {
        float inv = 1.0f / sqrtf(mag2);
        in->moveForward *= inv;
        in->moveStrafe *= inv;
        clean = 0;
    }

    /* Limit single-frame angular turn delta (0.65 rad/step max). */
    if (in->turnYawDelta > 0.65f)    { in->turnYawDelta = 0.65f;    clean = 0; }
    if (in->turnYawDelta < -0.65f)   { in->turnYawDelta = -0.65f;   clean = 0; }
    if (in->turnPitchDelta > 0.45f)  { in->turnPitchDelta = 0.45f;  clean = 0; }
    if (in->turnPitchDelta < -0.45f) { in->turnPitchDelta = -0.45f; clean = 0; }

    if (in->throwCharge < 0.0f) { in->throwCharge = 0.0f; clean = 0; }
    if (in->throwCharge > 1.0f) { in->throwCharge = 1.0f; clean = 0; }

    if (in->selectedItem < -1 || in->selectedItem >= ITEM_SLOT_COUNT) {
        in->selectedItem = -1;
        clean = 0;
    }

    /* Strip unknown button bits (bits 0..19 include C4 coop closure actions). */
    const unsigned int validMask = (1u << 20) - 1u;
    if (in->buttons & ~validMask) {
        in->buttons &= validMask;
        clean = 0;
    }

    if (!clean && stats) stats->sanitizedFrames++;
    return clean;
}

int NetServerCheckStepBounds(float prevX, float prevY, float nextX, float nextY,
                             float dt, NetPlayerValidationStats *stats) {
    if (!isfinite(nextX) || !isfinite(nextY)) {
        if (stats) stats->positionCorrections++;
        return 0;
    }
    /* Maximum legal sprint speed with role bonus is ~4.5 tiles/sec; allow 6.5x margin for doors. */
    float maxDist = 6.5f * (dt > 0.001f ? dt : 0.016f) + 0.35f;
    float dx = nextX - prevX;
    float dy = nextY - prevY;
    if (dx * dx + dy * dy > maxDist * maxDist) {
        if (stats) stats->positionCorrections++;
        return 0;
    }
    return 1;
}
