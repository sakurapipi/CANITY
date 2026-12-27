/*
 * CANITY 2.56 RC3 native verification harness.
 * Covers:
 *   1. All 14 tools x 7 monsters counter matrix (98 cells), prices, caps & roles.
 *   2. Base 7 tools (surface acoustics, flare budget, smoke 3-phase, 7-monster glue,
 *      echo 3-wave, decoy 2-hit/4-stage/tier inspect/weak lamp, phase 0.8s/15s/2-use).
 *   3. Specialist 7 tools (dampener -90/-75, prism tier blind, solvent 6s web-ban &
 *      0.6s emergency floor, tether 50% split + fake-coin disrupt, dust 1.8m/15s,
 *      trace -25 alert & -60% 8s suppress, jammer 3m/2.5s/18s resist + loud burst).
 *   4. All 7 tactical combination scenarios (Chapter 8.4) & generic CC tier curve.
 *   5. Four-tier wrench (Lv0..3 costs 100/220/400, Light/Heavy/Perfect branches,
 *      Easy/Normal/Hard counter window boundaries, multi-target priority, low-stamina
 *      weak push, wall-clamped knockback, whiff & 10 environmental interactions).
 *   6. Four-character Chapter 5.3 tuning & invalid-cast no-deduction safety.
 *   7. Five-category tactical wheel (40% slow-mo <=2s real time, Hardcore disabled).
 */
#include "game.h"
#include "config_256.h"
#include "predatory_256.h"
#include "tactical_256.h"
#include "tactical_tools.h"
#include "monster_evolution.h"
#include "progression.h"
#include "upgrade_run.h"
#include "wrench.h"
#include "protocol.h"
#include "difficulty.h"
#include "threat_tier.h"
#include "control_effect.h"
#include "item_effects.h"
#include "decoy_runtime.h"
#include "phase.h"
#include "spider.h"
#include "warden.h"
#include "mimic.h"
#include "wallet.h"
#include "lockbox.h"
#include "suspicion.h"
#include "entity.h"
#include "player_api.h"
#include "world_api.h"
#include "loop_api.h"
#include "state.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

extern void SpiderDebugPlace(float x, float y);
extern void CollectorDebugPlace(float x, float y, int bounty, float flee);
extern void ScavengerForcePlace(float x, float y);
extern int  MoneyBagNearestToPlayer(void);

static int g_checks = 0;
static int g_fails = 0;
static int g_comboPass[7] = {0};
static int g_envPass[ENV_WRENCH_COUNT] = {0};

#define RC3_CHECK(cond, msg) do { \
    g_checks++; \
    if (!(cond)) { \
        g_fails++; \
        fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, (msg)); \
    } \
} while (0)

static void SetupArena(int level, int tier, int diff) {
    ResetRunModeFlags();
    trainingMode = dailyMode = campaignMode = isEndlessRun = 0;
    protocolRun.story = 0;
    CanitySetRuleVersion(CANITY_RULES_256_RC1);
    currentLevel = level;
    difficulty = diff;
    ThreatTierRestore(level, tier, 1);

    memset(worldMap, 0, sizeof worldMap);
    for (int y = 0; y < MAP_HEIGHT; y++)
        for (int x = 0; x < MAP_WIDTH; x++)
            if (x == 0 || y == 0 || x == MAP_WIDTH - 1 || y == MAP_HEIGHT - 1)
                worldMap[y][x] = 1;

    posX = 12.5f; posY = 12.5f;
    dirX = 1.0f;  dirY = 0.0f;
    exitX = 22.5f; exitY = 12.5f;
    breaker.active = 1; breaker.x = 6.5f; breaker.y = 6.5f;
    breakerOpen = 0;
    hiddenIn = -1;
    sanity = 100.0f; battery = 100.0f; stamina = 100.0f;
    flashlightOn = 1;
    playerMoveSpeedNow = 0.0f;
    lockActive = 0; isMapOpen = 0; mapFullScreen = 0;
    wrenchCd = 0.0f; wrenchSwingT = 0.0f;
    currentState = STATE_PLAYING;

    containerCount = 0;
    hideSpotCount = 3;
    for (int i = 0; i < 3; i++) {
        hideSpots[i].active = 1; hideSpots[i].broken = 0;
        hideSpots[i].x = 4.5f + i * 4.0f; hideSpots[i].y = 4.5f;
    }
    for (int i = 0; i < MON_HUNTER_MAX; i++) monHunters[i].active = 0;
    for (int i = 0; i < LIGHTBEAST_MAX; i++) lightBeasts[i].active = 0;
    for (int i = 0; i < MAX_THROWN; i++) thrown[i].active = 0;
    for (int i = 0; i < MAX_SMOKE; i++) smokes[i].active = 0;
    for (int i = 0; i < MAX_GLUE; i++) glues[i].active = 0;
    DecoyResetFloor();
    SuspicionReset();
    ControlReset();
    SpiderReset();
    CollectorReset();
    ScavengerReset();
    WardenReset();
    MimicReset();
    PhaseReset();
    RunUpgReset();
    EvolutionResetFloor();
    TacticalResetRun();
    TacticalResetFloor();
}

static void VerifyCatalogAndMatrix(void) {
    /* Plan 8.3, in inventory order (flare precedes stone). Columns:
       hunter, light, spider, collector, scavenger, warden, mimic. */
    static const char *const expected[14]={
        "3211011","2011111","0211121","1112112","1121112","2111210","2210212",
        "2010110","0210010","0020000","0002000","0011002","1000200","3100020"
    };
    SetupArena(4, 1, DIFF_NORMAL);
    static const int expPrice[ITEM_SLOT_COUNT] = {45,25,60,65,80,95,0, 50,75,55,70,45,55,100};
    static const int expCap[ITEM_SLOT_COUNT]   = {4,5,3,3,3,2,1, 2,2,2,2,3,2,2};
    for (int i = 0; i < ITEM_SLOT_COUNT; i++) {
        RC3_CHECK(Tact256ToolPrice(i) == expPrice[i], "2.56 tool price matches Ch.8");
        RC3_CHECK(Tact256ToolCap(i) == expCap[i], "2.56 tool cap matches Ch.8");
        const char *role = Tact256ToolRoleShort(i);
        RC3_CHECK(role && role[0], "tool short role text non-empty");
        int primaryCount = 0;
        for (int m = 0; m < 7; m++) {
            TactCounterRating r = Tact256MatrixRating(i, m);
            RC3_CHECK(r >= TACT_RATE_NONE && r <= TACT_RATE_RISK, "valid matrix cell");
            RC3_CHECK((int)r==expected[i][m]-'0',"counter rating matches the signed-off 14 x 7 design");
            if (r == TACT_RATE_PRIMARY) primaryCount++;
        }
        RC3_CHECK(primaryCount >= 1, "every tool has at least one primary counter");
    }
    /* Specific high-signal matrix cells */
    RC3_CHECK(Tact256MatrixRating(0, 0) == TACT_RATE_RISK, "Flare is risky vs Hunter");
    RC3_CHECK(Tact256MatrixRating(13, 0) == TACT_RATE_RISK, "Jammer is risky vs Hunter");
    RC3_CHECK(Tact256MatrixRating(13, 5) == TACT_RATE_PRIMARY, "Jammer is primary vs Warden");
    RC3_CHECK(Tact256MatrixRating(9, 2) == TACT_RATE_PRIMARY, "Solvent is primary vs Spider");
    /* Generic CC tier scaling: 100/95/85/75% */
    RC3_CHECK(fabsf(Tact256GenericCcTierMul(0) - 1.00f) < 1e-4f, "Tier I CC 100%");
    RC3_CHECK(fabsf(Tact256GenericCcTierMul(1) - 0.95f) < 1e-4f, "Tier II CC 95%");
    RC3_CHECK(fabsf(Tact256GenericCcTierMul(2) - 0.85f) < 1e-4f, "Tier III CC 85%");
    RC3_CHECK(fabsf(Tact256GenericCcTierMul(3) - 0.75f) < 1e-4f, "Tier IV CC 75%");
}

static void VerifyBase7Tools(void) {
    SetupArena(4, 2, DIFF_NORMAL);

    /* 01 Sling surface acoustics */
    RC3_CHECK(fabsf(Tact256StoneNoiseRadius(SURF_WOOD)  - 8.0f)  < 1e-4f, "wood 8m");
    RC3_CHECK(fabsf(Tact256StoneNoiseRadius(SURF_STONE) - 12.0f) < 1e-4f, "stone 12m");
    RC3_CHECK(fabsf(Tact256StoneNoiseRadius(SURF_METAL) - 16.0f) < 1e-4f, "metal 16m");
    RC3_CHECK(fabsf(Tact256StoneNoiseRadius(SURF_PIPE)  - 18.0f) < 1e-4f, "pipe 18m");
    RC3_CHECK(fabsf(Tact256StoneNoiseRadius(SURF_FLESH) - 5.0f)  < 1e-4f, "flesh 5m");

    /* 02 Flare budget */
    RC3_CHECK(fabsf(Tact256FlareSanityBudgetLeft() - 24.0f) < 1e-4f, "flare floor budget 24");
    RC3_CHECK(fabsf(Tact256ConsumeFlareSanityBudget(12.0f) - 12.0f) < 1e-4f, "first flare 12");
    RC3_CHECK(fabsf(Tact256ConsumeFlareSanityBudget(20.0f) - 12.0f) < 1e-4f, "clamped at 24 total");

    /* 03 Smoke 3-phase timing */
    SpawnSmoke(12.5f, 12.5f);
    RC3_CHECK(fabsf(smokes[0].life - 10.65f) < 0.05f, "smoke 0.65+8+2s total");
    UpdateSmokes(0.32f);
    float visSpread = Tact256SmokeVisibilityMul(12.5f, 12.5f);
    UpdateSmokes(1.0f);
    float visFull = Tact256SmokeVisibilityMul(12.5f, 12.5f);
    UpdateSmokes(8.5f);
    float visFade = Tact256SmokeVisibilityMul(12.5f, 12.5f);
    RC3_CHECK(visSpread > 0.2f && visSpread < 0.8f && visFull < 0.05f && visFade > 0.2f,
              "smoke spreads, peaks, and fades");

    /* 04 Glue 2-zone cap, 12s life, player -15% & 7-monster exact ratios */
    SpawnGlue(12.5f, 12.5f);
    SpawnGlue(16.5f, 12.5f);
    SpawnGlue(20.5f, 12.5f);
    int activeGlue = 0;
    for (int i = 0; i < MAX_GLUE; i++) if (glues[i].active) activeGlue++;
    RC3_CHECK(activeGlue == 2, "glue capped at 2 active zones");
    RC3_CHECK(fabsf(Tact256GlueSpeedMulFor(-1, 20.5f, 12.5f) - 0.85f) < 1e-4f, "player glue -15%");
    static const float expKeep[7] = {0.60f, 0.55f, 0.75f, 0.40f, 0.70f, 0.80f, 0.45f};
    for (int m = 0; m < 7; m++)
        RC3_CHECK(fabsf(Tact256GlueSpeedMulFor(m, 20.5f, 12.5f) - expKeep[m]) < 1e-4f, "per-monster glue slow");

    /* 05 Echo 3-wave 0.8s silent scanner */
    Tact256StartEchoScan(12.5f, 12.5f);
    RC3_CHECK(Tact256EchoWaveActive() && Tact256EchoCurrentWave() == 1, "echo wave 1");
    Tact256Tick(0.85f);
    RC3_CHECK(Tact256EchoCurrentWave() == 2, "echo wave 2");
    Tact256Tick(0.85f);
    RC3_CHECK(Tact256EchoCurrentWave() == 3 && fabsf(Tact256EchoRadiusNow() - 7.0f) < 0.05f, "echo wave 3 reaches 7m");

    /* 06 Decoy 14s, 2 hits, 4 stages, tier inspect floor */
    PlaceDecoy(14.5f, 12.5f);
    RC3_CHECK(fabsf(decoysArr[0].life - 14.0f) < 0.05f && decoysArr[0].hp == 2, "decoy 14s and 2 HP");
    ArmDecoy();
    DecoyHitNear(14.5f, 12.5f);
    RC3_CHECK(decoysArr[0].active && decoysArr[0].hp == 1, "decoy survives 1st hit");
    DecoyHitNear(14.5f, 12.5f);
    RC3_CHECK(!decoysArr[0].active, "decoy destroyed on 2nd hit");
    RC3_CHECK(Tact256DecoyStage(1.0f) == 0 && Tact256DecoyStage(4.5f) == 1 &&
              Tact256DecoyStage(8.0f) == 2 && Tact256DecoyStage(12.0f) == 3, "decoy 4 stages");
    RC3_CHECK(Tact256DecoyInspectFloor(0) > 100.0f && fabsf(Tact256DecoyInspectFloor(1) - 8.0f) < 1e-3f &&
              fabsf(Tact256DecoyInspectFloor(2) - 5.0f) < 1e-3f && fabsf(Tact256DecoyInspectFloor(3) - 3.0f) < 1e-3f,
              "decoy inspect times by tier");

    /* 07 Phase beacon 2 uses, 0.8s cast, 15s cooldown, blocked while webbed */
    PhaseGive();
    PhaseOnThrowLanded(12, 16.5f, 12.5f);
    RC3_CHECK(phaseCharges == 2 && phasePlaced == 1, "phase beacon starts with 2 uses");
    ControlBegin(CTRL_SPIDER_WEB, 0, 3.0f);
    RC3_CHECK(!Tact256PhaseCanStartCast() && !PhaseTryTeleport(), "phase blocked while webbed");
    ControlReset();
    RC3_CHECK(Tact256PhaseStartCast(), "phase 0.8s cast begins");
    Tact256Tick(0.85f);
    RC3_CHECK(Tact256PhaseCastProgress() >= 0.99f && PhaseTryTeleport(), "1st warp succeeds");
    RC3_CHECK(phaseCharges == 1 && Tact256PhaseCooldownLeft() >= 14.9f, "15s cd armed, 1 charge left");
    PhaseOnThrowLanded(12, 14.5f, 12.5f); /* re-placing does not consume charge */
    RC3_CHECK(phaseCharges == 1 && !PhaseTryTeleport(), "blocked during 15s cooldown");
    Tact256Tick(15.2f);
    RC3_CHECK(PhaseTryTeleport() && phaseCharges == 0 && !phaseOwned, "2nd warp consumes device");
}

static void VerifySpecialist7AndCombos(void) {
    /* Combo 1: Silent Escape (Dampener -90/-75 + Smoke) */
    SetupArena(4, 2, DIFF_NORMAL);
    TacticalImpact(TOOL_SHOT_FIRST + TOOL_ACOUSTIC, 12.5f, 12.5f);
    SpawnSmoke(12.5f, 12.5f);
    int c1 = fabsf(TacticalFootstepMul(12.5f, 12.5f, 1.0f) - 0.10f) < 0.01f &&
             fabsf(TacticalNoiseMul(12.5f, 12.5f) - 0.25f) < 0.01f &&
             PlayerInSmoke() &&
             fabsf(TacticalNoiseMul(18.5f, 12.5f) - 1.00f) < 0.01f; /* outside returns to 1.0 */
    /* Wall blocks dampener */
    worldMap[12][13] = 1;
    c1 = c1 && fabsf(TacticalNoiseMul(14.5f, 12.5f) - 1.00f) < 0.01f;
    g_comboPass[0] = c1;
    RC3_CHECK(c1, "Combo 1: Silent Escape (dampener -90/-75 + wall block + smoke)");

    /* Combo 2: False Prey (Decoy weak lamp + Flare vs Light Beast) */
    SetupArena(4, 2, DIFF_NORMAL);
    lightBeasts[0].active = 1; lightBeasts[0].x = 16.5f; lightBeasts[0].y = 12.5f;
    flashlightOn = 0;
    PlaceDecoy(14.5f, 12.5f); ArmDecoy();
    UpdateLightBeast(0.1f);
    int c2 = (lightBeasts[0].state == 1 && fabsf(lightBeasts[0].tx - 14.5f) < 0.6f);
    /* Prism tier blind durations & dim cancel */
    Pred256TriggerLightDim(2.5f);
    TacticalImpact(TOOL_SHOT_FIRST + TOOL_PRISM, 16.0f, 12.5f);
    c2 = c2 && fabsf(Pred256LightDimFactor() - 1.00f) < 0.01f &&
         fabsf(Tact256PrismBlindSeconds(0) - 3.5f) < 0.01f &&
         fabsf(Tact256PrismBlindSeconds(2) - 3.0f) < 0.01f &&
         fabsf(Tact256PrismBlindSeconds(3) - 2.5f) < 0.01f;
    g_comboPass[1] = c2;
    RC3_CHECK(c2, "Combo 2: False Prey + Prism tier blind/cancel");

    /* Combo 3: Web Nest Breach (Echo + Solvent 6s web-ban + 0.6s emergency floor) */
    SetupArena(5, 3, DIFF_NORMAL);
    Pred256PlaceWebPatch(14.5f, 12.5f, 0.9f, 20.0f, 0);
    Tact256StartEchoScan(12.5f, 12.5f);
    TacticalImpact(TOOL_SHOT_FIRST + TOOL_SOLVENT, 14.5f, 12.5f);
    int banned = !Pred256PlaceWebPatch(14.5f, 12.5f, 0.9f, 20.0f, 0);
    Tact256Tick(6.2f);
    int reopened = Pred256PlaceWebPatch(14.5f, 12.5f, 0.9f, 20.0f, 0);
    /* Emergency solvent: -2.0s floor 0.6s, never extends shorter remaining */
    ControlBegin(CTRL_SPIDER_WEB, 0, 2.2f);
    int cut1 = ControlUseSolvent(2.0f);
    float left1 = ControlTimeLeft();
    ControlReset();
    ControlBegin(CTRL_SPIDER_WEB, 0, 0.4f);
    int cutShort = ControlUseSolvent(2.0f);
    float leftShort = ControlTimeLeft();
    int c3 = banned && reopened && cut1 && fabsf(left1 - 0.6f) < 0.05f && !cutShort && fabsf(leftShort - 0.4f) < 0.05f;
    g_comboPass[2] = c3;
    RC3_CHECK(c3, "Combo 3: Solvent 6s web-ban + 0.6s floor never extends short time");

    /* Combo 4: Loot Recovery (Glue 60% slow + Tether 50% split + Wrench remainder, no duplication) */
    SetupArena(4, 2, DIFF_NORMAL);
    WalletStealRun(WalletRun());
    CollectorDebugPlace(15.5f, 12.5f, 1000, 10.0f);
    SpawnGlue(15.5f, 12.5f);
    float colSlow = Tact256GlueSpeedMulFor(3, 15.5f, 12.5f);
    int pulled = CollectorMagneticPull(1);
    int remAfterTether = CollectorBounty(); /* 500 split -> 500 remains */
    /* Fake coin disruption */
    evolution.zones[2] = (EvoZone){ 14.0f, 12.5f, 0.5f, 3.0f, EVO_ZONE_COINS };
    int clearedFake = Tact256TetherDisruptFakeCoins(12.5f, 12.5f, 5.0f);
    int c4 = fabsf(colSlow - 0.40f) < 0.01f && pulled && remAfterTether == 500 && clearedFake == 1;
    g_comboPass[3] = c4;
    RC3_CHECK(c4, "Combo 4: Glue -60% + Tether 50% split (no dupe) + fake coin disrupt");

    /* Combo 5: Active Mimic Hunt (Reveal Dust 1.8m/15s + Glue -55% + Wrench safe reveal) */
    SetupArena(5, 2, DIFF_NORMAL);
    containerCount = 2;
    containers[0].active = 1; containers[0].x = 13.8f; containers[0].y = 12.5f; containers[0].mimicHost = 1;
    containers[1].active = 1; containers[1].x = 13.5f; containers[1].y = 13.2f; containers[1].mimicHost = 0;
    mimicCount = 1;
    mimics[0].state = MIM_DISGUISED; mimics[0].x = 13.8f; mimics[0].y = 12.5f; mimics[0].containerIdx = 0;
    TacticalImpact(TOOL_SHOT_FIRST + TOOL_REVEAL, 13.5f, 12.5f);
    int bothDusted = (tactical.dust[0] >= 14.5f && tactical.dust[1] >= 14.5f && Tact256DustRevealsAt(13.8f, 12.5f));
    float san0 = sanity;
    WrenchStartSwing(0.2f);
    for (int i = 0; i < 20; i++) WrenchTick(0.02f);
    int safeReveal = (mimics[0].state == MIM_ANGRY && fabsf(sanity - san0) < 1e-4f);
    g_comboPass[4] = bothDusted && safeReveal;
    RC3_CHECK(bothDusted && safeReveal, "Combo 5: Reveal Dust 1.8m/15s field + safe Wrench reveal");

    /* Combo 6: Counter-Purge (Trace Eraser -25 alert & -60% new traces for 8s + Decoy) */
    SetupArena(5, 3, DIFF_NORMAL);
    Pred256ScavSetAlertForTest(70.0f);
    tactical.inventory[TOOL_TRACE] = 1;
    int usedTrace = TacticalTryUse(TOOL_FIRST_ITEM + TOOL_TRACE, 0.5f);
    float alertAfter = Pred256ScavAlert(); /* 70 - 25 = 45 */
    Pred256ScavNotifyHideEnter(0);
    Pred256ScavNotifyHideEnter(0); /* repeat within 15s: suppressed -60% -> +6 instead of +15 */
    float alertRepeat = Pred256ScavAlert(); /* 45 + 6 = 51 */
    int c6 = usedTrace && fabsf(alertAfter - 45.0f) < 0.2f && fabsf(alertRepeat - 51.0f) < 0.2f;
    g_comboPass[5] = c6;
    RC3_CHECK(c6, "Combo 6: Trace Eraser -25 alert + 8s -60% new trace suppression");

    /* Combo 7: Final Extraction (Dampener masks Jammer burst + cancels Warden scan without removing blockade) */
    SetupArena(7, 3, DIFF_NORMAL);
    WalletAddRun(3000);
    breakerOpen = 1;
    WardenSpawnIfPowered();
    WardenSnapshot ws;
    WardenCapture(&ws);
    ws.x = 14.8f; ws.y = 12.5f; ws.state = 2; ws.blockT = 10.0f;
    WardenRestore(&ws);
    evolution.actors[EVO_WARDEN].phase = 2;
    evolution.actors[EVO_WARDEN].timer = 1.0f;
    Pred256SetWardenScanning(1);
    TacticalImpact(TOOL_SHOT_FIRST + TOOL_ACOUSTIC, 14.5f, 12.5f);
    float dampMul = TacticalNoiseMul(14.5f, 12.5f);
    TacticalImpact(TOOL_SHOT_FIRST + TOOL_JAMMER, 14.5f, 12.5f);
    int c7 = (dampMul < 0.3f) && !Pred256WardenScanning() && WardenBlocking() &&
             (evolution.actors[EVO_WARDEN].resist >= 17.5f);
    g_comboPass[6] = c7;
    RC3_CHECK(c7, "Combo 7: Dampener + Jammer cancels Warden scan (18s resist) & keeps blockade");
}

static void VerifyWrenchAndEnv(void) {
    SetupArena(4, 2, DIFF_NORMAL);

    /* Four-tier upgrade costs 100 / 220 / 400 (total 720) */
    int sum = 0;
    static const int expCost[3] = {100, 220, 400};
    for (int lv = 0; lv < 3; lv++) {
        RunUpgSetLevel(4, lv);
        int c = RunUpgCost(4);
        RC3_CHECK(c == expCost[lv], "wrench tier upgrade cost");
        sum += c;
    }
    RC3_CHECK(sum == 720, "wrench max upgrade total 720");

    /* Light / Heavy / Perfect specs across Lv0..3 */
    WrenchActionSpec sp;
    Tact256WrenchSpec(WRENCH_ACT_LIGHT, 0, &sp);
    RC3_CHECK(fabsf(sp.range - 1.45f) < 1e-3f && fabsf(sp.knockback - 1.6f) < 1e-3f &&
              fabsf(sp.cooldown - 6.0f) < 1e-3f && fabsf(sp.staminaCost - 6.0f) < 1e-3f, "Lv0 Light spec");
    Tact256WrenchSpec(WRENCH_ACT_HEAVY, 3, &sp);
    RC3_CHECK(fabsf(sp.range - 1.90f) < 1e-3f && fabsf(sp.knockback - 3.5f) < 1e-3f &&
              fabsf(sp.cooldown - 5.0f) < 1e-3f && fabsf(sp.staminaCost - 12.0f) < 1e-3f, "Lv3 Heavy spec");
    Tact256WrenchSpec(WRENCH_ACT_PERFECT, 0, &sp);
    RC3_CHECK(fabsf(sp.range - 1.65f) < 1e-3f && fabsf(sp.knockback - 3.2f) < 1e-3f &&
              fabsf(sp.stun - 2.5f) < 1e-3f && fabsf(sp.cooldown - 5.0f) < 1e-3f && sp.staminaCost == 0.0f,
              "Perfect Counter spec");

    /* Perfect Counter difficulty window boundaries: Easy 0.35 / Normal 0.22 / Hard 0.15 */
    RC3_CHECK(fabsf(Tact256PerfectCounterWindow(DIFF_EASY) - 0.35f) < 1e-4f &&
              fabsf(Tact256PerfectCounterWindow(DIFF_NORMAL) - 0.22f) < 1e-4f &&
              fabsf(Tact256PerfectCounterWindow(DIFF_HARD) - 0.15f) < 1e-4f,
              "Perfect Counter window per difficulty");

    /* Window boundary test: outside 0.22s -> Light; inside 0.22s -> Perfect (0 stamina, 5s cd) */
    SetupArena(5, 3, DIFF_NORMAL);
    monHunters[0].active = 1; monHunters[0].x = 13.8f; monHunters[0].y = 12.5f;
    evolution.actors[0].phase=1; evolution.actors[0].timer=.10f;
    Pred256SetAction(EVO_HUNTER,PRED_ACT_SENSE,.10f);
    float remaining=0;
    RC3_CHECK(!Tact256ActorTelegraphTimeLeft(EVO_HUNTER,&remaining),"listening never grants a free counter");
    Pred256SetAction(EVO_HUNTER,PRED_ACT_WINDUP,.30f);
    RC3_CHECK(Tact256ActorTelegraphTimeLeft(EVO_HUNTER,&remaining) && fabsf(remaining-.30f)<.001f,
              "windup measured in seconds, not normalized progress");
    WrenchStartSwing(0.2f);
    RC3_CHECK(Tact256LastWrenchAction() == WRENCH_ACT_LIGHT && fabsf(stamina - 94.0f) < 0.1f,
              "outside counter window falls back to Light");
    wrenchCd = 0.0f; wrenchSwingT = 0.0f;
    Pred256Tick(.12f); /* 0.18s remaining in the same 0.30s windup */
    float stamBefore = stamina;
    WrenchStartSwing(0.2f);
    float firstX=monHunters[0].x;
    RC3_CHECK(monHunters[0].stun>0 && firstX>15.f,"parry interrupts on release before damage");
    for (int i = 0; i < 20; i++) WrenchTick(0.02f);
    RC3_CHECK(Tact256LastWrenchAction() == WRENCH_ACT_PERFECT &&
              fabsf(stamina - stamBefore) < 0.01f && fabsf(wrenchCd - 5.0f) < 0.05f &&
              monHunters[0].x > 15.0f && monHunters[0].x==firstX && monHunters[0].stun > 1.5f,
              "inside counter window executes Perfect Counter with 0 stamina & 5s cd");

    /* Wall-blocked target cannot be counter-hit; knockback never passes through wall */
    SetupArena(5, 3, DIFF_NORMAL);
    worldMap[12][13] = 1;
    monHunters[0].active = 1; monHunters[0].x = 13.8f; monHunters[0].y = 12.5f;
    Pred256SetAction(EVO_HUNTER,PRED_ACT_WINDUP,.15f);
    WrenchStartSwing(0.2f);
    RC3_CHECK(Tact256LastWrenchAction() != WRENCH_ACT_PERFECT, "wall blocks Perfect Counter");

    /* Low stamina still performs weak defensive push and enters cooldown */
    SetupArena(4, 1, DIFF_NORMAL);
    stamina = 2.0f;
    monHunters[0].active = 1; monHunters[0].x = 13.6f; monHunters[0].y = 12.5f;
    WrenchStartSwing(1.0f);
    for (int i = 0; i < 20; i++) WrenchTick(0.02f);
    RC3_CHECK(wrenchCd > 4.0f && monHunters[0].x > 14.2f && stamina <= 0.01f,
              "low stamina grants weak push & enters cooldown");

    /* Wall-clamped knockback never puts monster inside solid cell */
    SetupArena(4, 1, DIFF_NORMAL);
    worldMap[12][15] = 1;
    monHunters[0].active = 1; monHunters[0].x = 13.8f; monHunters[0].y = 12.5f;
    WrenchStartSwing(1.0f);
    for (int i = 0; i < 20; i++) WrenchTick(0.02f);
    RC3_CHECK(!Blocked(monHunters[0].x, monHunters[0].y) && monHunters[0].x < 15.0f,
              "knockback stops safely before solid wall");

    /* Ten environmental interactions: all specs, completion & damage interruption */
    for (int k = 0; k < ENV_WRENCH_COUNT; k++) {
        const WrenchEnvSpec *es = Tact256EnvSpec((WrenchEnvKind)k);
        int ok = (es != NULL && es->en && es->en[0] && es->zh && es->zh[0] && es->noise > 0.0f);
        int started = Tact256EnvStart((WrenchEnvKind)k, 13.5f, 12.5f);
        if (es->duration <= 0.0f) {
            ok = ok && (started == 2 && !Tact256EnvActive());
        } else {
            ok = ok && (started == 1 && Tact256EnvActive());
            Tact256EnvInterruptByHit();
            ok = ok && !Tact256EnvActive();
            Tact256EnvStart((WrenchEnvKind)k, 13.5f, 12.5f);
            int done = Tact256EnvTick(es->duration + 0.1f);
            ok = ok && (done == 1 && !Tact256EnvActive());
        }
        g_envPass[k] = ok;
        RC3_CHECK(ok, "environmental wrench interaction");
    }
}

static void VerifyRolesAndWheel(void) {
    /* 5.3 Character bases & active skill tuning */
    SetupArena(3, 1, DIFF_NORMAL);
    RC3_CHECK(ProtocolRoleBase(0, 0) == 100 && ProtocolRoleBase(0, 1) == 150 && ProtocolRoleBase(0, 2) == 100, "Survivor 100/150/100");
    RC3_CHECK(ProtocolRoleBase(1, 0) == 100 && ProtocolRoleBase(1, 1) == 165 && ProtocolRoleBase(1, 2) == 95,  "Mason 100/165/95");
    RC3_CHECK(ProtocolRoleBase(2, 0) == 110 && ProtocolRoleBase(2, 1) == 145 && ProtocolRoleBase(2, 2) == 95,  "Lumen 110/145/95");
    RC3_CHECK(ProtocolRoleBase(3, 0) == 100 && ProtocolRoleBase(3, 1) == 140 && ProtocolRoleBase(3, 2) == 110, "Ward 100/140/110");

    /* Ward: 12 stamina, 4s window, 50% max mitigation, 35s cooldown */
    protocolRun.role = 3; protocolRun.cooldown = 0.0f; protocolRun.nodes = 0u;
    stamina = 50.0f;
    ProtocolActivate();
    RC3_CHECK(fabsf(stamina - 38.0f) < 0.05f && fabsf(protocolRun.cooldown - 35.0f) < 0.05f &&
              fabsf(ProtocolAbilityRemaining() - 4.0f) < 0.05f, "Ward 2.56 cost/duration/cd");
    float reduced = ProtocolContactLoss(30.0f, 30.0f);
    RC3_CHECK(fabsf(reduced - 15.0f) < 0.05f, "Ward 2.56 blocks up to 50%");

    /* Sanity cost cannot kill player (no deduction if sanity <= cost) */
    protocolRun.role = 2; protocolRun.cooldown = 0.0f; sanity = 8.0f;
    ProtocolActivate();
    RC3_CHECK(fabsf(sanity - 8.0f) < 0.01f && protocolRun.cooldown == 0.0f, "sanity skill never kills or deducts");

    /* 8.5 Tactical wheel: covers all 14 items, 40% slow <=2s real time, disabled in Hardcore */
    unsigned seenMask = 0u;
    for (int c = 0; c < WHEEL_CAT_COUNT; c++) {
        int n = Tact256WheelItemCount(c);
        for (int i = 0; i < n; i++) {
            int id = Tact256WheelItemAt(c, i);
            if (id >= 0 && id < ITEM_SLOT_COUNT) seenMask |= (1u << id);
        }
    }
    RC3_CHECK(seenMask == ((1u << ITEM_SLOT_COUNT) - 1u), "wheel categories cover all 14 tools");
    Tact256WheelSetOpen(1);
    RC3_CHECK(fabsf(Tact256WheelTimeScale(DIFF_NORMAL) - 0.40f) < 1e-4f, "wheel 40% slow in Normal");
    RC3_CHECK(fabsf(Tact256WheelTimeScale(DIFF_HARD) - 1.00f) < 1e-4f, "wheel slow disabled in Hardcore");
    Tact256WheelTickReal(2.1f);
    RC3_CHECK(fabsf(Tact256WheelTimeScale(DIFF_NORMAL) - 1.00f) < 1e-4f, "wheel slow capped at 2.0s real time");
    Tact256WheelSetOpen(0);
}

static void WriteReport(const char *path) {
    if (!path || !path[0]) return;
    FILE *f = fopen(path, "w");
    if (!f) return;
    static const char *comboNames[7] = {
        "1. 无声撤离 (吸声+烟雾)", "2. 虚假猎物 (人偶+光球+棱镜)",
        "3. 蛛巢突破 (回声+溶剂禁网/紧急底线)", "4. 财富追讨 (黏胶+磁索50%+不增殖)",
        "5. 主动猎箱 (粉尘1.8m/15s+扳手安全揭露)", "6. 反肃清 (抹迹-25警/-60%新痕)",
        "7. 最终撤离 (吸声掩护脉冲断扫描+保留封门)"
    };
    fprintf(f, "# CANITY 2.56 RC3 战术工具、扳手三分支与角色联动验收报告\n\n");
    fprintf(f, "- 规则版本：`CANITY 2.56 RC3` (`2.5.6-rc3`)\n");
    fprintf(f, "- 总断言数：%d passed / %d failed\n\n", g_checks - g_fails, g_fails);
    fprintf(f, "## 七套组合场景验收 (8.4)\n\n");
    for (int i = 0; i < 7; i++)
        fprintf(f, "- %s: **%s**\n", comboNames[i], g_comboPass[i] ? "PASS" : "FAIL");
    fprintf(f, "\n## 十项扳手环境交互验收 (13.3)\n\n");
    for (int k = 0; k < ENV_WRENCH_COUNT; k++) {
        const WrenchEnvSpec *es = Tact256EnvSpec((WrenchEnvKind)k);
        fprintf(f, "- %02d %s (%s, %.1fs, 噪声 %.0f格): **%s**\n",
                k + 1, es->zh, es->en, (double)es->duration, (double)es->noise,
                g_envPass[k] ? "PASS" : "FAIL");
    }
    fclose(f);
}

int main(int argc, char **argv) {
    const char *reportPath = (argc > 1 && argv[1][0]) ? argv[1] : NULL;
    VerifyCatalogAndMatrix();
    VerifyBase7Tools();
    VerifySpecialist7AndCombos();
    VerifyWrenchAndEnv();
    VerifyRolesAndWheel();
    WriteReport(reportPath);
    printf("CANITY 2.56 RC3 native verification: %d passed / %d failed\n",
           g_checks - g_fails, g_fails);
    return g_fails == 0 ? 0 : 1;
}
