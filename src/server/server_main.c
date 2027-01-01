/* CANITY 2.6.0 Connection (C6 Balance & Stability) -- Headless Authoritative Server
 * Pure C99 console entry sharing identical gameplay/map/AI/network/recovery rules:
 *   --online-server [--metrics-json PATH] : Regional Directory + Auth + Dedicated Room Pool
 *   --lan-host                            : Dedicated LAN Authoritative Room Host
 *   --c6-matrix-probe                     : Frozen C6 parameter & 48-cell matrix audit probe
 *   --c1-demo                             : Fixed C1 dual-player split-door baseline scenario */

#include "common.h"
#include "coop/coop_types.h"
#include "coop/coop_pressure.h"
#include "coop/coop_balance_lock.h"
#include "coop/coop_session.h"
#include "coop/coop_sim.h"
#include "network/net_lan.h"
#include "network/net_online_server.h"
#include "network/net_server_metrics.h"
#include "network/net_steam_adapter.h"
#include "save.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

#ifdef _WIN32
#define CANITY_WINDOWS_HEADERS_ONLY
#include "common.h"
#undef CANITY_WINDOWS_HEADERS_ONLY
#endif

/* Headless link-time wrappers (100% windowless & silent). */
/* PLATFORM_NOOP: Headless server has no window, cursor or audio. */
int  __wrap_PlatFocused(void) { return 1; }
/* PLATFORM_NOOP: Headless server has no window, cursor or audio. */
void __wrap_PlatShowCursor(int visible) { (void)visible; }
/* PLATFORM_NOOP: Headless server has no window, cursor or audio. */
void __wrap_PlatSetCapture(int captured) { (void)captured; }
/* PLATFORM_NOOP: Headless server has no window, cursor or audio. */
void __wrap_PlatSetCursorPos(int x, int y) { (void)x; (void)y; }
/* PLATFORM_NOOP: Headless server has no window, cursor or audio. */
void __wrap_PlaySfx(int id, float vol) { (void)id; (void)vol; }
/* PLATFORM_NOOP: Headless server has no window, cursor or audio. */
void __wrap_AudioPlayWorld(int id, float x, float y, float vol, float r, int p) {
    (void)id; (void)x; (void)y; (void)vol; (void)r; (void)p;
}

static void PrintUsage(void) {
    printf("CANITY %s Headless Server\n", CANITY_DISPLAY_VERSION);
    printf("Usage:\n");
    printf("  canity_connection_server.exe --online-server [--dir-port 26300] "
           "[--game-port-base 26310] [--region cn|ap|us|eu] [--data-dir PATH] "
           "[--metrics-json PATH] [--seconds N]\n");
    printf("  canity_connection_server.exe --lan-host [--port 26261] [--mode normal|endless] "
           "[--tier 1..4] [--max-players 2..4] [--name ROOM] [--pass PASS] [--seconds N]\n");
    printf("  canity_connection_server.exe --c6-matrix-probe\n");
    printf("  canity_connection_server.exe --c1-demo\n");
}

static NetOnlineRegion ParseRegionArg(const char *s) {
    if (!s) return NET_REGION_CN_EAST;
    if (!strcmp(s, "ap") || !strcmp(s, "AP-EAST")) return NET_REGION_AP_EAST;
    if (!strcmp(s, "us") || !strcmp(s, "US-WEST")) return NET_REGION_US_WEST;
    if (!strcmp(s, "eu") || !strcmp(s, "EU-CENT")) return NET_REGION_EU_CENT;
    return NET_REGION_CN_EAST;
}

static int RunC6MatrixProbe(void) {
    NetSteamAdapterStatus st;
    NetSteamAdapterInit();
    NetSteamAdapterGetStatus(&st);

    /* Validate 0 cross-tier jumps across all 4 tiers x 3 squad sizes (2-4) x extreme stakes. */
    int cellsChecked = 0;
    int crossTierViolations = 0;
    for (int t = 0; t < COOP_TIER_COUNT; t++) {
        CoopTierSpec spec = CoopGetTierSpec((CoopTier)t);
        for (int p = 2; p <= 4; p++) {
            for (int k = 0; k < 6; k++) {
                CoopLoadInput in[COOP_MAX_PLAYERS];
                for (int i = 0; i < p; i++) {
                    in[i].principalIndex = (i == 0) ? k : 0;
                    in[i].gearScoreA = (k == 5) ? 8.6f : 0.0f;
                }
                CoopPressureResult res = CoopComputePressure((CoopTier)t, in, p);
                if (res.pressureFixed1000 < spec.lowerFixed1000 ||
                    res.pressureFixed1000 > spec.upperFixed1000) {
                    crossTierViolations++;
                }
                cellsChecked++;
            }
        }
    }

    printf("C6_MATRIX_PROBE lockVer=%u paramChecksum=0x%08X contentVer=0x%08X "
           "cells=%d crossTierViolations=%d transport=%s\n",
           (unsigned int)COOP_RULESET_LOCK_VER,
           (unsigned int)CoopBalanceParamChecksum(),
           (unsigned int)NetContentVersionHash(),
           cellsChecked, crossTierViolations, st.backendLabel);
    NetSteamAdapterShutdown();
    return crossTierViolations == 0 ? 0 : 1;
}

static int RunOnlineServerLoop(const OnlineServerConfig *cfg, const char *metricsJsonPath, int maxSeconds) {
    if (!OnlineServerStart(cfg)) {
        fprintf(stderr, "ERROR: OnlineServerStart failed on directory port %u\n",
                (unsigned int)cfg->dirPort);
        return 1;
    }

    char ipBuf[32];
    NetGetLocalIpv4String(ipBuf, sizeof(ipBuf));
    printf("CANITY_ONLINE_SERVER_READY ip=%s dirPort=%u gameBase=%u region=%s "
           "proto=%u lockVer=%u content=0x%08X\n",
           ipBuf, (unsigned int)OnlineServerDirPort(), (unsigned int)cfg->gamePortBase,
           NetOnlineRegionCode(cfg->defaultRegion),
           (unsigned int)CANITY_ONLINE_PROTO_VER,
           (unsigned int)COOP_RULESET_LOCK_VER,
           (unsigned int)NetContentVersionHash());
    fflush(stdout);

    uint32_t startMs = NetNowMs();
    uint32_t lastMs = startMs;
    uint32_t lastLogMs = startMs;
    for (;;) {
        uint32_t nowMs = NetNowMs();
        float dt = (float)(nowMs - lastMs) / 1000.0f;
        lastMs = nowMs;
        if (dt > 0.05f) dt = 0.05f;
        if (dt < 0.001f) dt = 0.001f;

        OnlineServerTick(dt);

        if ((uint32_t)(nowMs - lastLogMs) >= 5000u) {
            lastLogMs = nowMs;
            NetServerMetricsSnapshot ms;
            NetMetricsGetSnapshot(&ms);
            printf("ONLINE_HUB_TICK rooms=%d/%d players=%d simAvg=%.3fms simP99=%.3fms "
                   "txBps=%u rxBps=%u corr=%u mem=%.1fMB\n",
                   ms.activeRooms, NET_ONLINE_MAX_INSTANCES, ms.activePlayers,
                   ms.simMsAvg, ms.simMsP99, ms.bytesTxPerSec, ms.bytesRxPerSec,
                   ms.correctionsTotal, ms.memoryMb);
            fflush(stdout);
            if (metricsJsonPath && metricsJsonPath[0]) {
                NetMetricsWriteJsonFile(metricsJsonPath);
            }
        }

        if (maxSeconds > 0 && (uint32_t)(nowMs - startMs) >= (uint32_t)maxSeconds * 1000u) {
            break;
        }
#ifdef _WIN32
        Sleep(4);
#endif
    }

    if (metricsJsonPath && metricsJsonPath[0]) NetMetricsWriteJsonFile(metricsJsonPath);
    OnlineServerShutdown();
    return 0;
}

static int RunLanHostLoop(const char *roomName, const char *password,
                          CoopMode mode, CoopTier tier, int maxPlayers,
                          uint16_t port, int maxSeconds) {
    NetLanInit();
    if (!NetLanHostStart(roomName, password, mode, tier, maxPlayers, port, 1)) {
        fprintf(stderr, "ERROR: NetLanHostStart failed: %s\n", NetLanStatusText(0));
        NetLanShutdown();
        return 1;
    }

    char ipBuf[32];
    NetGetLocalIpv4String(ipBuf, sizeof(ipBuf));
    printf("CANITY_LAN_HOST_READY ip=%s port=%u mode=%s tier=%d maxPlayers=%d proto=%u content=0x%08X\n",
           ipBuf, (unsigned int)NetLanGetHostPort(),
           mode == COOP_MODE_ENDLESS ? "endless" : "normal",
           (int)tier + 1, maxPlayers,
           (unsigned int)CANITY_NET_PROTO_VER,
           (unsigned int)NetContentVersionHash());
    fflush(stdout);

    uint32_t startMs = NetNowMs();
    uint32_t lastMs = startMs;
    uint32_t lastPrintMs = startMs;
    for (;;) {
        uint32_t nowMs = NetNowMs();
        float dt = (float)(nowMs - lastMs) / 1000.0f;
        lastMs = nowMs;
        if (dt > 0.05f) dt = 0.05f;
        if (dt < 0.001f) dt = 0.001f;

        NetLanTick(dt);

        if ((uint32_t)(nowMs - lastPrintMs) >= 5000u) {
            lastPrintMs = nowMs;
            const NetRosterSync *rs = NetLanGetRoster();
            int connected = 0;
            for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
                if (rs->seats[i].active && rs->seats[i].seat == COOP_SEAT_CONNECTED) connected++;
            }
            printf("LAN_HOST_TICK phase=%d connected=%d/%d floor=%d pressure=%.2f\n",
                   (int)NetLanGetPhase(), connected, (int)rs->maxPlayers,
                   CoopWorld()->floor, (double)rs->pressureFixed1000 / 1000.0);
            fflush(stdout);
        }

        if (maxSeconds > 0 && (uint32_t)(nowMs - startMs) >= (uint32_t)maxSeconds * 1000u) {
            break;
        }
#ifdef _WIN32
        Sleep(4);
#endif
    }

    NetLanShutdown();
    return 0;
}

static int RunCustomLoop(CoopMode mode, CoopTier tier, int players, int ticks, unsigned int seed) {
    if (!CoopSimStartMatch(mode, tier, players, seed)) {
        fprintf(stderr, "ERROR: CoopSimStartMatch failed.\n");
        return 1;
    }
    CoopWorldState *w = CoopWorld();
    CoopInputFrame inputs[COOP_MAX_PLAYERS];
    for (int t = 0; t < ticks; t++) {
        for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
            CoopInputClear(&inputs[i]);
            inputs[i].seq = (unsigned int)(t + 1);
            if (i < players) {
                inputs[i].moveForward = (i % 2 == 0) ? 0.5f : -0.25f;
                if (t == 0 && i == 1) inputs[i].buttons |= COOP_BTN_FLASH;
            }
        }
        CoopSimStep(inputs, COOP_TICK_DT);
    }
    printf("SERVER_RUN_OK mode=%s tier=%d players=%d ticks=%u pressure=%.3f teamLoad=%.3f\n",
           mode == COOP_MODE_ENDLESS ? "endless" : "normal",
           (int)tier + 1, players, w->tickCount,
           (double)w->pressureFixed1000 / 1000.0,
           (double)w->teamLoadFixed1000 / 1000.0);
    CoopSimShutdown();
    return 0;
}

int main(int argc, char **argv) {
    int runDemo = 1;
    int runLanHost = 0;
    int runOnlineServer = 0;
    int runMatrixProbe = 0;
    CoopMode mode = COOP_MODE_NORMAL;
    CoopTier tier = COOP_TIER_2;
    int players = 4;
    int ticks = 240;
    unsigned int seed = 0x260C06u;
    uint16_t port = NET_LAN_GAME_PORT;
    int maxSeconds = 0;
    const char *roomName = "CANITY-LAN-HOST";
    const char *password = "";
    const char *metricsJsonPath = "";

    OnlineServerConfig onCfg;
    memset(&onCfg, 0, sizeof(onCfg));
    onCfg.dirPort = NET_ONLINE_DIR_PORT;
    onCfg.gamePortBase = NET_ONLINE_GAME_PORT_BASE;
    onCfg.defaultRegion = NET_REGION_CN_EAST;

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) {
            PrintUsage();
            return 0;
        } else if (!strcmp(argv[i], "--c6-matrix-probe")) {
            runMatrixProbe = 1;
            runDemo = 0;
        } else if (!strcmp(argv[i], "--online-server")) {
            runOnlineServer = 1;
            runLanHost = 0;
            runDemo = 0;
        } else if (!strcmp(argv[i], "--metrics-json") && i + 1 < argc) {
            metricsJsonPath = argv[++i];
        } else if (!strcmp(argv[i], "--dir-port") && i + 1 < argc) {
            onCfg.dirPort = (uint16_t)atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--game-port-base") && i + 1 < argc) {
            onCfg.gamePortBase = (uint16_t)atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--region") && i + 1 < argc) {
            onCfg.defaultRegion = ParseRegionArg(argv[++i]);
        } else if (!strcmp(argv[i], "--data-dir") && i + 1 < argc) {
            snprintf(onCfg.dataDir, sizeof(onCfg.dataDir), "%s", argv[++i]);
        } else if (!strcmp(argv[i], "--secret") && i + 1 < argc) {
            onCfg.clusterSecret = (uint64_t)strtoull(argv[++i], NULL, 0);
        } else if (!strcmp(argv[i], "--lan-host")) {
            runLanHost = 1;
            runOnlineServer = 0;
            runDemo = 0;
        } else if (!strcmp(argv[i], "--c1-demo")) {
            runDemo = 1;
            runLanHost = 0;
            runOnlineServer = 0;
        } else if (!strcmp(argv[i], "--port") && i + 1 < argc) {
            port = (uint16_t)atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--name") && i + 1 < argc) {
            roomName = argv[++i];
        } else if (!strcmp(argv[i], "--pass") && i + 1 < argc) {
            password = argv[++i];
        } else if (!strcmp(argv[i], "--seconds") && i + 1 < argc) {
            maxSeconds = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--mode") && i + 1 < argc) {
            runDemo = 0;
            i++;
            mode = (!strcmp(argv[i], "endless")) ? COOP_MODE_ENDLESS : COOP_MODE_NORMAL;
        } else if (!strcmp(argv[i], "--tier") && i + 1 < argc) {
            runDemo = 0;
            int t = atoi(argv[++i]);
            if (t < 1) t = 1;
            if (t > 4) t = 4;
            tier = (CoopTier)(t - 1);
        } else if ((!strcmp(argv[i], "--players") || !strcmp(argv[i], "--max-players")) && i + 1 < argc) {
            runDemo = 0;
            players = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--ticks") && i + 1 < argc) {
            runDemo = 0;
            ticks = atoi(argv[++i]);
            if (ticks < 1) ticks = 1;
        } else if (!strcmp(argv[i], "--seed") && i + 1 < argc) {
            seed = (unsigned int)strtoul(argv[++i], NULL, 0);
        }
    }

    if (runMatrixProbe) return RunC6MatrixProbe();
    if (runOnlineServer) return RunOnlineServerLoop(&onCfg, metricsJsonPath, maxSeconds);
    if (runLanHost) return RunLanHostLoop(roomName, password, mode, tier, players, port, maxSeconds);
    if (runDemo) {
        CoopC1ScenarioReport rep;
        int ok = CoopSimRunC1BaselineScenario(&rep);
        printf("C1_BASELINE_SCENARIO ok=%d hunterSwitchedToB=%d playerAUnpolluted=%d "
               "decoyEmitted=%d doorSealed=%d paidOnceA=%d paidOnceB=%d dupBlocked=%d tabClean=%d "
               "goldA=%d goldB=%d batA=%.1f batB=%.1f pressure=%.3f\n",
               ok, rep.hunterSwitchedToB, rep.playerAUnpolluted,
               rep.playerBDecoyEmitted, rep.doorSealedCleanly,
               rep.floorClearPaidOnceA, rep.floorClearPaidOnceB,
               rep.duplicateClearBlocked, rep.tabReleasedCleanly,
               rep.playerAGold, rep.playerBGold,
               (double)rep.playerABattery, (double)rep.playerBBattery,
               (double)rep.pressureFixed1000 / 1000.0);
        return ok ? 0 : 1;
    }

    return RunCustomLoop(mode, tier, players, ticks, seed);
}
