/* CANITY 2.6.0 Connection (C6 Balance & Stability)
 * Server & client stability metrics collector with zero extra link dependencies. */

#include "network/net_server_metrics.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

#ifdef _WIN32
#define CANITY_WINDOWS_HEADERS_ONLY
#include "common.h"
#undef CANITY_WINDOWS_HEADERS_ONLY
typedef struct {
    DWORD  cb;
    DWORD  PageFaultCount;
    SIZE_T PeakWorkingSetSize;
    SIZE_T WorkingSetSize;
    SIZE_T QuotaPeakPagedPoolUsage;
    SIZE_T QuotaPagedPoolUsage;
    SIZE_T QuotaPeakNonPagedPoolUsage;
    SIZE_T QuotaNonPagedPoolUsage;
    SIZE_T PagefileUsage;
    SIZE_T PeakPagefileUsage;
} CanityProcMemCounters;
typedef BOOL (WINAPI *CanityGetProcMemFn)(HANDLE, CanityProcMemCounters *, DWORD);
#endif

typedef struct {
    NetServerMetricsSnapshot snap;
    double  simSamples[NET_METRICS_RING];
    int     simCursor;
    int     simCount;
    double  clientFrameMs[NET_METRICS_RING];
    int     cliCursor;
    int     cliCount;
    double  rateWindowSec;
    uint64_t rateBytesTx;
    uint64_t rateBytesRx;
} MetricsRuntime;

static MetricsRuntime g_met;

static double QueryProcessMemoryMb(void) {
#ifdef _WIN32
    static int s_loaded = 0;
    static CanityGetProcMemFn s_fn = NULL;
    if (!s_loaded) {
        s_loaded = 1;
        HMODULE mod = LoadLibraryExA("psapi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!mod) mod = LoadLibraryExA("kernel32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (mod) {
            s_fn = (CanityGetProcMemFn)(void *)GetProcAddress(mod, "GetProcessMemoryInfo");
            if (!s_fn) s_fn = (CanityGetProcMemFn)(void *)GetProcAddress(mod, "K32GetProcessMemoryInfo");
        }
    }
    if (s_fn) {
        CanityProcMemCounters pmc;
        memset(&pmc, 0, sizeof(pmc));
        pmc.cb = sizeof(pmc);
        if (s_fn(GetCurrentProcess(), &pmc, sizeof(pmc))) {
            return (double)pmc.WorkingSetSize / (1024.0 * 1024.0);
        }
    }
#endif
    return 0.0;
}

static int CmpDoubleAsc(const void *a, const void *b) {
    double da = *(const double *)a, db = *(const double *)b;
    return (da > db) - (da < db);
}

void NetDirectoryBytes(size_t rx,size_t tx){g_met.snap.dirTx+=tx;g_met.snap.dirRx+=rx;}
void NetDrop(void){g_met.snap.dropped++;}
void NetFrameSample(double frame,double idle){g_met.snap.frameMs=frame;g_met.snap.idleMs=idle;}
void NetMetricsInit(void) {
    memset(&g_met, 0, sizeof(g_met));
}

void NetMetricsRecordSimTickMs(double tickMs) {
    if (tickMs < 0.0) tickMs = 0.0;
    g_met.snap.ticksTotal++;
    if (tickMs > g_met.snap.simMsMax) g_met.snap.simMsMax = tickMs;
    g_met.simSamples[g_met.simCursor] = tickMs;
    g_met.simCursor = (g_met.simCursor + 1) % NET_METRICS_RING;
    if (g_met.simCount < NET_METRICS_RING) g_met.simCount++;
}

void NetMetricsRecordTx(size_t bytes, int isRetransmit) {
    g_met.snap.bytesTxTotal += (uint64_t)bytes;
    g_met.snap.packetsTxTotal++;
    if (isRetransmit) g_met.snap.retransmitsTotal++;
    g_met.rateBytesTx += (uint64_t)bytes;
}

void NetMetricsRecordRx(size_t bytes) {
    g_met.snap.bytesRxTotal += (uint64_t)bytes;
    g_met.snap.packetsRxTotal++;
    g_met.rateBytesRx += (uint64_t)bytes;
}

void NetMetricsRecordCorrection(int count) { g_met.snap.correctionsTotal += (uint32_t)(count > 0 ? count : 1); }
void NetMetricsRecordSanitized(int count)  { g_met.snap.sanitizedInputsTotal += (uint32_t)(count > 0 ? count : 1); }
void NetMetricsRecordMacReject(void)       { g_met.snap.macRejectsTotal++; }
void NetMetricsRecordRateLimit(void)       { g_met.snap.rateLimitHitsTotal++; }
void NetMetricsRecordReconnect(int success) {
    g_met.snap.reconnectAttempts++;
    if (success) g_met.snap.reconnectSuccesses++;
}

void NetMetricsRecordClientFrameMs(double frameMs) {
    if (frameMs <= 0.05) return;
    g_met.clientFrameMs[g_met.cliCursor] = frameMs;
    g_met.cliCursor = (g_met.cliCursor + 1) % NET_METRICS_RING;
    if (g_met.cliCount < NET_METRICS_RING) g_met.cliCount++;
}

void NetMetricsUpdateGauges(int activeRooms, int activePlayers, int eventBacklog, double dtSec) {
    g_met.snap.activeRooms = activeRooms;
    g_met.snap.activePlayers = activePlayers;
    g_met.snap.eventBacklog = eventBacklog;
    if (dtSec > 0.0) {
        g_met.snap.uptimeSec += dtSec;
        g_met.rateWindowSec += dtSec;
        if (g_met.rateWindowSec >= 1.0) {
            g_met.snap.bytesTxPerSec = (uint32_t)((double)g_met.rateBytesTx / g_met.rateWindowSec);
            g_met.snap.bytesRxPerSec = (uint32_t)((double)g_met.rateBytesRx / g_met.rateWindowSec);
            g_met.rateBytesTx = 0u;
            g_met.rateBytesRx = 0u;
            g_met.rateWindowSec = 0.0;
            g_met.snap.memoryMb = QueryProcessMemoryMb();
        }
    }
}

void NetMetricsGetSnapshot(NetServerMetricsSnapshot *out) {
    if (!out) return;
    NetServerMetricsSnapshot s = g_met.snap;

    if (g_met.simCount > 0) {
        double sorted[NET_METRICS_RING];
        double sum = 0.0;
        for (int i = 0; i < g_met.simCount; i++) {
            sorted[i] = g_met.simSamples[i];
            sum += sorted[i];
        }
        qsort(sorted, (size_t)g_met.simCount, sizeof(double), CmpDoubleAsc);
        s.simMsAvg = sum / (double)g_met.simCount;
        int p99Idx = (g_met.simCount * 99) / 100;
        if (p99Idx >= g_met.simCount) p99Idx = g_met.simCount - 1;
        s.simMsP99 = sorted[p99Idx];
    }

    if (g_met.cliCount > 0) {
        double sorted[NET_METRICS_RING];
        double sum = 0.0;
        for (int i = 0; i < g_met.cliCount; i++) {
            sorted[i] = g_met.clientFrameMs[i];
            sum += sorted[i];
        }
        qsort(sorted, (size_t)g_met.cliCount, sizeof(double), CmpDoubleAsc);
        double avgMs = sum / (double)g_met.cliCount;
        int lowIdx = (g_met.cliCount * 99) / 100;
        if (lowIdx >= g_met.cliCount) lowIdx = g_met.cliCount - 1;
        s.clientFpsAvg = (avgMs > 0.05) ? (1000.0 / avgMs) : 0.0;
        s.clientFps1PctLow = (sorted[lowIdx] > 0.05) ? (1000.0 / sorted[lowIdx]) : 0.0;
    }

    s.memoryMb = QueryProcessMemoryMb();
    *out = s;
}

int NetMetricsWriteJsonFile(const char *path) {
    if (!path || !path[0]) return 0;
    NetServerMetricsSnapshot s;
    NetMetricsGetSnapshot(&s);
    char tmp[532];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return 0;
    fprintf(f,
            "{\n"
            "  \"uptime_sec\": %.2f,\n"
            "  \"frame_ms\": %.4f, \"idle_ms\": %.4f,\n"
            "  \"directory_rx_bytes\": %llu, \"directory_tx_bytes\": %llu,\n"
            "  \"game_rx_bytes\": %llu, \"game_tx_bytes\": %llu, \"packet_drops_observed\": %llu,\n"
            "  \"ticks_total\": %llu,\n"
            "  \"sim_ms_avg\": %.4f,\n"
            "  \"sim_ms_p99\": %.4f,\n"
            "  \"sim_ms_max\": %.4f,\n"
            "  \"sim_budget_ms\": 8.3333,\n"
            "  \"bytes_tx_per_sec\": %u,\n"
            "  \"bytes_rx_per_sec\": %u,\n"
            "  \"retransmits_total\": %llu,\n"
            "  \"corrections_total\": %u,\n"
            "  \"sanitized_inputs\": %u,\n"
            "  \"mac_rejects\": %u,\n"
            "  \"rate_limit_hits\": %u,\n"
            "  \"reconnect_attempts\": %u,\n"
            "  \"reconnect_successes\": %u,\n"
            "  \"active_rooms\": %d,\n"
            "  \"active_players\": %d,\n"
            "  \"event_backlog\": %d,\n"
            "  \"memory_mb\": %.2f,\n"
            "  \"client_fps_avg\": %.2f,\n"
            "  \"client_fps_1pct_low\": %.2f\n"
            "}\n",
            s.uptimeSec,s.frameMs,s.idleMs,
            (unsigned long long)s.dirRx,(unsigned long long)s.dirTx,
            (unsigned long long)s.bytesRxTotal,(unsigned long long)s.bytesTxTotal,(unsigned long long)s.dropped,
            (unsigned long long)s.ticksTotal,
            s.simMsAvg, s.simMsP99, s.simMsMax,
            s.bytesTxPerSec, s.bytesRxPerSec,
            (unsigned long long)s.retransmitsTotal,
            s.correctionsTotal, s.sanitizedInputsTotal,
            s.macRejectsTotal, s.rateLimitHitsTotal,
            s.reconnectAttempts, s.reconnectSuccesses,
            s.activeRooms, s.activePlayers, s.eventBacklog,
            s.memoryMb, s.clientFpsAvg, s.clientFps1PctLow);
    fclose(f);
    remove(path);
    return rename(tmp, path) == 0;
}
