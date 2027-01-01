/* CANITY 2.6.0 Connection - Offscreen Desktop Performance & UI Smoke Benchmark
 * Measures real RenderFrame() wall time on both CPU and D3D11 GPU Combine backends
 * at identical 1280x720 quality across three matched arms:
 *   Arm 0: Single-player baseline (Coop inactive)
 *   Arm 1: Coop active 1-player overhead (target <= 5% avg FPS regression)
 *   Arm 2: Coop 4-player full-screen (3 articulated 3D teammates + dynamic flashlights
 *          + tactical ping + 5-tier wrist watch HUD; target <= 20% avg FPS regression)
 * Also draws the lobby hub with six selection positions in ZH and EN; no submenu is entered. */

#include "rc4_room_walk_helpers.h"
#include "volume.h"
#include "coop/coop_types.h"
#include "coop/coop_session.h"
#include "coop/coop_sim.h"
#include "coop/coop_immersion.h"
#include "domain/ui/ui_multiplayer.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    double avgMs;
    double p95Ms;
    double p99Ms;
    double onePctLowMs;
    double avgFps;
    double onePctLowFps;
} ArmPerf;

static int CmpDbl(const void *a, const void *b) {
    double da = *(const double *)a, db = *(const double *)b;
    return (da < db) ? -1 : (da > db ? 1 : 0);
}

static void ComputePerf(double *samples, int n, ArmPerf *out) {
    qsort(samples, (size_t)n, sizeof(double), CmpDbl);
    double sum = 0.0;
    for (int i = 0; i < n; i++) sum += samples[i];
    int worstN = (n + 99) / 100;
    if (worstN < 1) worstN = 1;
    double worstSum = 0.0;
    for (int i = n - worstN; i < n; i++) worstSum += samples[i];
    out->avgMs = sum / (double)n;
    out->p95Ms = samples[(int)((double)(n - 1) * 0.95)];
    out->p99Ms = samples[(int)((double)(n - 1) * 0.99)];
    out->onePctLowMs = worstSum / (double)worstN;
    out->avgFps = out->avgMs > 0.0001 ? (1000.0 / out->avgMs) : 0.0;
    out->onePctLowFps = out->onePctLowMs > 0.0001 ? (1000.0 / out->onePctLowMs) : 0.0;
}

static void SetupMatchedArena(void) {
    /* Clear a deterministic open 18x18 corridor/hall so all 3 teammates stay in full LOS */
    memset(worldMap, 0, sizeof(worldMap));
    for (int i = 0; i < MAP_WIDTH; i++) {
        worldMap[0][i] = 1;
        worldMap[MAP_HEIGHT - 1][i] = 1;
        worldMap[i][0] = 1;
        worldMap[i][MAP_WIDTH - 1] = 1;
    }
    /* Add a few interior pillars so depth clipping & shading work naturally */
    worldMap[10][14] = 1; worldMap[14][14] = 1;
    worldMap[8][18] = 1;  worldMap[16][18] = 1;

    for (int i = 0; i < MON_HUNTER_MAX; i++) monHunters[i].active = 0;
    for (int i = 0; i < LIGHTBEAST_MAX; i++) lightBeasts[i].active = 0;
    posX = 8.5f; posY = 12.5f;
    dirX = 1.0f; dirY = 0.0f;
    ApplyFov();
    sanity = 82.0f; battery = 120.0f; flashlightOn = 1;
    currentState = STATE_PLAYING;
}

static void SetupCoopPeers(int totalPlayers) {
    /* Overlay Coop state cleanly onto the EXACT same generated level geometry & props
       as solo_baseline so the A/B comparison isolates pure multiplayer runtime cost. */
    CoopWorldState *w = CoopWorld();
    memset(w, 0, sizeof(*w));
    w->active = 1;
    w->floor = currentLevel;
    w->playerCount = totalPlayers;
    w->localView.localPlayerId = 0;
    for (int i = 0; i < totalPlayers; i++) {
        CoopPlayerState *p = &w->players[i];
        p->id = i;
        p->active = 1;
        snprintf(p->name, sizeof(p->name), "OP-%d", i + 1);
        p->seat = COOP_SEAT_CONNECTED;
        p->life = COOP_LIFE_ALIVE;
        p->region = COOP_REGION_MAZE;
        p->hiddenIn = p->cabinBoothSlot = -1;
        p->revivingTargetPid = p->dragTargetId = -1;
        p->role = i & 3;
        p->flashlightOn = 1;
        p->sanity = 82.0f; p->sanityMax = 100.0f;
        p->battery = 120.0f; p->batteryMax = 150.0f;
        p->stamina = 100.0f; p->staminaMax = 100.0f;
    }
    w->players[0].posX = posX; w->players[0].posY = posY;
    w->players[0].dirX = dirX; w->players[0].dirY = dirY;
    if (totalPlayers >= 2) {
        w->players[1].posX = 11.2f; w->players[1].posY = 11.6f;
        w->players[1].dirX = 0.7f;  w->players[1].dirY = 0.7f;
    }
    if (totalPlayers >= 3) {
        w->players[2].posX = 12.6f; w->players[2].posY = 12.5f;
        w->players[2].dirX = -0.8f; w->players[2].dirY = 0.5f;
    }
    if (totalPlayers >= 4) {
        w->players[3].posX = 11.8f; w->players[3].posY = 13.5f;
        w->players[3].dirX = 0.9f;  w->players[3].dirY = -0.4f;
        CoopImmersionInit();
        CoopPingReceive(2, COOP_PING_DANGER, COOP_REGION_MAZE, 13.5f, 12.5f);
    }
}

int main(int argc, char **argv) {
    (void)aim; (void)capture;
    if (argc < 2 || !getenv("CANITY_DATA_DIR")) return 2;
    int gpu = atoi(argv[1]);
    const char *jsonOut = (argc >= 3) ? argv[2] : "perf_smoke.json";

    winW = 1280; winH = 720; resIndex = RES_AUTO;
    for (int i = 0; i < RES_COUNT; i++) {
        if (resolutions[i][0] == winW && resolutions[i][1] == winH) resIndex = i;
    }
    renderScaleIndex = 0; g_lang = LANG_ZH;
    CanitySetRuleVersion(CANITY_RULES_256_RC1);
    rng_world_seed(53); RunRngSeed(53);
    PlatPresentLoadPreference();
    InitPixels(); SpritesInit(); BuildShadeTables(); InitWorkers();
    LoopQueueStart(START_NORMAL, 0); StartGame();
    if (currentState != STATE_PLAYING) return 3;
    if (!PlatPresentSetMode(gpu ? PRESENT_GPU_COMBINE : PRESENT_CPU_ONLY)) return 4;

    /* Warm up backend & verify combine activation when requested */
    for (int t = 0; t < 160; t++) {
        Render3D();
        if (!gpu || UiFieldCombine()) break;
        Sleep(10);
    }
    int actualCombine = UiFieldCombine();

    if ((gpu != 0) != (actualCombine != 0)) {
        fprintf(stderr,"PERF_UNMEASURED backend mismatch requested=%d actual=%d\n",gpu,actualCombine);
        ShutdownWorkers(); PlatGpuWallShutdown(); return 5;
    }
    /* Six hub selection draws, not six pages of navigation. */
    int hubDraws = 0;
    for (int lang = 0; lang < 2; lang++) {
        g_lang = (lang == 0) ? LANG_ZH : LANG_EN;
        UiMultiplayerOpen();
        for (int pg = 0; pg < 6; pg++) {
            UiMultiplayerDraw();
            hubDraws++;
            UiMultiplayerKeyDown(VK_DOWN, 0);
        }
        UiMultiplayerKeyDown(VK_ESCAPE, 0);
    }
    g_lang = LANG_ZH;

    /* Measure 3 matched arms across 2 alternating rounds x 60 frames = 120 frames/arm */
    const int framesPerRound = 60;
    const int rounds = 2;
    const int totalFrames = framesPerRound * rounds;
    double samples[3][120];
    LARGE_INTEGER freq, t0, t1;
    QueryPerformanceFrequency(&freq);

    for (int rd = 0; rd < rounds; rd++) {
        int order[3] = {0, 1, 2};
        if (rd == 1) { order[0] = 2; order[1] = 1; order[2] = 0; }
        for (int oi = 0; oi < 3; oi++) {
            int arm = order[oi];
            if (arm == 0) {
                CoopSimShutdown();
                SetupMatchedArena();
            } else if (arm == 1) {
                SetupCoopPeers(1);
            } else {
                SetupCoopPeers(4);
            }

            /* 15 warm-up frames */
            for (int w = 0; w < 15; w++) {
                g_timeSec = 10.0 + (double)w * 0.016;
                RenderFrame();
            }
            /* 60 measured frames */
            for (int f = 0; f < framesPerRound; f++) {
                g_timeSec = 12.0 + (double)(rd * framesPerRound + f) * 0.016;
                if (arm == 2) CoopWorld()->tickCount = (unsigned int)(g_timeSec*COOP_TICK_HZ);
                QueryPerformanceCounter(&t0);
                RenderFrame();
                QueryPerformanceCounter(&t1);
                samples[arm][rd * framesPerRound + f] =
                    (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)freq.QuadPart;
            }
            if (arm > 0) {
                CoopImmersionShutdown();
                CoopSimShutdown();
            }
        }
    }

    ArmPerf p0, p1, p2;
    ComputePerf(samples[0], totalFrames, &p0);
    ComputePerf(samples[1], totalFrames, &p1);
    ComputePerf(samples[2], totalFrames, &p2);

    double reg1pPct = p0.avgFps > 0.0 ? ((p0.avgFps - p1.avgFps) * 100.0 / p0.avgFps) : 0.0;
    double reg4pPct = p0.avgFps > 0.0 ? ((p0.avgFps - p2.avgFps) * 100.0 / p0.avgFps) : 0.0;
    int pass1p = (reg1pPct <= 5.0);
    int pass4p = (reg4pPct <= 20.0);

    FILE *fp = fopen(jsonOut, "wb");
    if (fp) {
        fprintf(fp, "{\n");
        fprintf(fp, "  \"backend_requested\": \"%s\",\n", gpu ? "combine" : "cpu");
        fprintf(fp, "  \"backend_actual_combine\": %d,\n", actualCombine);
        fprintf(fp, "  \"resolution\": \"%dx%d\",\n", winW, winH);
        fprintf(fp, "  \"frames_per_arm\": %d,\n", totalFrames);
        fprintf(fp, "  \"hub_selection_draws\": %d,\n", hubDraws);
        fprintf(fp, "  \"solo_baseline\": {\"avg_ms\": %.3f, \"p95_ms\": %.3f, \"one_pct_low_ms\": %.3f, \"avg_fps\": %.1f, \"one_pct_low_fps\": %.1f},\n",
                p0.avgMs, p0.p95Ms, p0.onePctLowMs, p0.avgFps, p0.onePctLowFps);
        fprintf(fp, "  \"coop_1p\": {\"avg_ms\": %.3f, \"p95_ms\": %.3f, \"one_pct_low_ms\": %.3f, \"avg_fps\": %.1f, \"one_pct_low_fps\": %.1f, \"regression_pct\": %.2f, \"pass_le_5pct\": %d},\n",
                p1.avgMs, p1.p95Ms, p1.onePctLowMs, p1.avgFps, p1.onePctLowFps, reg1pPct, pass1p);
        fprintf(fp, "  \"coop_4p\": {\"avg_ms\": %.3f, \"p95_ms\": %.3f, \"one_pct_low_ms\": %.3f, \"avg_fps\": %.1f, \"one_pct_low_fps\": %.1f, \"regression_pct\": %.2f, \"pass_le_20pct\": %d}\n",
                p2.avgMs, p2.p95Ms, p2.onePctLowMs, p2.avgFps, p2.onePctLowFps, reg4pPct, pass4p);
        fprintf(fp, "}\n");
        fclose(fp);
    }

    printf("PERF_SMOKE backend=%s(actualCombine=%d) hubDraws=%d "
           "solo=%.1fFPS(1%%low=%.1f) coop1p=%.1fFPS(1%%low=%.1f,reg=%.2f%%) "
           "coop4p=%.1fFPS(1%%low=%.1f,reg=%.2f%%) pass1p=%d pass4p=%d\n",
           gpu ? "combine" : "cpu", actualCombine, hubDraws,
           p0.avgFps, p0.onePctLowFps,
           p1.avgFps, p1.onePctLowFps, reg1pPct,
           p2.avgFps, p2.onePctLowFps, reg4pPct,
           pass1p, pass4p);

    ShutdownWorkers();
    PlatGpuWallShutdown();
    return (pass1p && pass4p) ? 0 : 1;
}
