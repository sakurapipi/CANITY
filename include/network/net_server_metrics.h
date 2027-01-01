#ifndef CANITY_NET_SERVER_METRICS_H
#define CANITY_NET_SERVER_METRICS_H

#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

/* CANITY 2.6.0 Connection (C6 Balance & Stability)
 * Real-time server telemetry & client frame-pacing 1% low recorder (section 10):
 *   - 120Hz sim tick duration (avg / max / p99 vs 8.33ms budget)
 *   - Bandwidth bytes/sec (tx/rx), packet rates & reliable retransmit ratio
 *   - Server corrections, sanitized inputs, bad MAC drops, rate-limit hits
 *   - Process working-set memory (MB) & event backlog depth
 *   - Periodic JSON export for 12-hour soak and acceptance verification */

#define NET_METRICS_RING 256

typedef struct {
    double   uptimeSec, frameMs, idleMs;
    uint64_t dirTx,dirRx,dropped;

    uint64_t ticksTotal;
    double   simMsAvg;
    double   simMsMax;
    double   simMsP99;
    uint64_t bytesTxTotal;
    uint64_t bytesRxTotal;
    uint64_t packetsTxTotal;
    uint64_t packetsRxTotal;
    uint64_t retransmitsTotal;
    uint32_t bytesTxPerSec;
    uint32_t bytesRxPerSec;
    uint32_t correctionsTotal;
    uint32_t sanitizedInputsTotal;
    uint32_t macRejectsTotal;
    uint32_t rateLimitHitsTotal;
    uint32_t reconnectAttempts;
    uint32_t reconnectSuccesses;
    int      activeRooms;
    int      activePlayers;
    int      eventBacklog;
    double   memoryMb;
    /* Client frame-time 1% low snapshot */
    double   clientFpsAvg;
    double   clientFps1PctLow;
} NetServerMetricsSnapshot;

void NetMetricsInit(void);
void NetDirectoryBytes(size_t rx,size_t tx);
void NetDrop(void);
void NetFrameSample(double frame,double idle);
void NetMetricsRecordSimTickMs(double tickMs);
void NetMetricsRecordTx(size_t bytes, int isRetransmit);
void NetMetricsRecordRx(size_t bytes);
void NetMetricsRecordCorrection(int count);
void NetMetricsRecordSanitized(int count);
void NetMetricsRecordMacReject(void);
void NetMetricsRecordRateLimit(void);
void NetMetricsRecordReconnect(int success);
void NetMetricsUpdateGauges(int activeRooms, int activePlayers, int eventBacklog, double dtSec);
void NetMetricsRecordClientFrameMs(double frameMs);

void NetMetricsGetSnapshot(NetServerMetricsSnapshot *out);
int  NetMetricsWriteJsonFile(const char *path);

#endif /* CANITY_NET_SERVER_METRICS_H */
