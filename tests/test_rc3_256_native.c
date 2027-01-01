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
#include "combat_p6_wire.h"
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
#include "shop.h"
#include "lockbox.h"
#include "suspicion.h"
#include "entity.h"
#include "player_api.h"
#include "world_api.h"
#include "loop_api.h"
#include "state.h"
#include "render.h"
#include "hatch.h"
#include "run_stats.h"
#include "throwing.h"
#include "environment_256.h"
#include "present_api.h"
#include "system_256.h"
#include "room_theme.h"
#include "monster_rules.h"
#include "sound_event.h"
#include "sound_propagation.h"
#include "event_runtime.h"
#include "map_rooms.h"
#include "save.h"
#include "skills.h"
#include "volume.h"
#include "wrist_target.h"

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
        if (i < 7) RC3_CHECK(RunItemCap(i) == expCap[i], "live bag matches catalog");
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
    RC3_CHECK(!PointInSmoke(12.5f,12.5f) && SmokeCloudRadius(&smokes[0])<.01f,
              "freshly released cloud does not instantly block visual sensors");
    UpdateSmokes(0.32f);
    float visSpread = Tact256SmokeVisibilityMul(12.5f, 12.5f);
    UpdateSmokes(1.0f);
    float visFull = Tact256SmokeVisibilityMul(12.5f, 12.5f);
    RC3_CHECK(PointInSmoke(12.5f,12.5f) && PointInSmoke(15.1f,12.5f) &&
              !PointInSmoke(15.51f,12.5f) && SegmentInSmoke(8.f,12.5f,17.f,12.5f),
              "actual sight path uses 3-cell field and not the old 3.6 radius");
    worldMap[12][14]=1;
    RC3_CHECK(SmokeDensityAt(15.1f,12.5f)<.001f,"solid wall stops cloud density spreading to its other side");
    worldMap[12][14]=0;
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
    UpdateSmokes(.66f);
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
    int bothDusted = (CombatDustRemaining(containers[0].x,containers[0].y) >= 14.5f && CombatDustRemaining(containers[1].x,containers[1].y) >= 14.5f && Tact256DustRevealsAt(13.8f, 12.5f));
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
    carryAtRunStart=3000;WalletAddRun(3000);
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

    RC3_CHECK(fabsf(ProtocolSprintDrain()-.8f)<.001f,"successful brace grants escape window");
    /* Sanity cost cannot kill player (no deduction if sanity <= cost) */
    protocolRun.role = 2; protocolRun.cooldown = 0.0f; sanity = 5.0f;
    ProtocolActivate();
    RC3_CHECK(fabsf(sanity - 5.0f) < 0.01f && protocolRun.cooldown == 0.0f, "sanity skill never kills or deducts");

    sanity=8.f;ProtocolActivate();
    RC3_CHECK(fabsf(sanity-3.f)<.01f && protocolRun.cooldown>0,"Lumen costs five sanity above threshold");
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

static void TestActionLanes(void) {
    const float l[] = {6,5.5f,5,5}, h[] = {8,7,6,5};
    for(int lv=0;lv<4;lv++)for(int mode=0;mode<3;mode++){
        SetupArena(4,2,DIFF_NORMAL);
        RunUpgSetLevel(4,lv);
        memset(&monHunters[0],0,sizeof monHunters[0]);
        if(mode==2){
            monHunters[0].active=1;monHunters[0].x=13.5f;monHunters[0].y=posY;
            Pred256SetAction(EVO_HUNTER,PRED_ACT_WINDUP,.10f);
        }
        WrenchStartSwing(mode==1?1.f:(.449f/.45f));
        for(int f=0;f<20;f++)WrenchTick(.02f);
        float paid=100-stamina, cd=wrenchCd;
        RC3_CHECK(Tact256LastWrenchAction()==(WrenchActionKind)(mode+1) &&
            fabsf(cd-(mode==0?l[lv]:mode==1?h[lv]:5))<.01f &&
            fabsf(paid-(mode==0?6:mode==1?12:0))<.01f,
            "four tiers: 449ms release / full charge / actual parry and resource changes");
        WrenchStartSwing(1.f);
        RC3_CHECK(fabsf(stamina-(100-paid))<.001f && wrenchCd==cd,"repeat inside cooldown cannot double-spend");
    }
    SetupArena(4,2,DIFF_NORMAL);
    memset(shot,0,sizeof shot);
    tactical.inventory[TOOL_REVEAL]=2;
    for(int i=0;i<MAX_SHOTS;i++)shot[i].active=1;
    RC3_CHECK(!TacticalTryUse(TOOL_FIRST_ITEM+TOOL_REVEAL,1) && tactical.inventory[TOOL_REVEAL]==2,"full pool: no dust charged");
    shot[0].active=0;
    RC3_CHECK(TacticalTryUse(TOOL_FIRST_ITEM+TOOL_REVEAL,.1f) && tactical.inventory[TOOL_REVEAL]==1 &&
        !TacticalTryUse(TOOL_FIRST_ITEM+TOOL_REVEAL,.1f) && tactical.inventory[TOOL_REVEAL]==1,"last slot succeeds once; immediate repeated throw refused");
    for(int i=1;i<MAX_SHOTS;i++)shot[i].active=0;
    for(int i=0;i<240;i++)UpdateShots(1.f/120.f);
    RC3_CHECK(!shot[0].active && Tact256DustRevealsAt(shot[0].x,shot[0].y),"projectile lands and reveals actual touchdown region");
    Tact256AddDustField(posX,posY,1.8f,1.0f); Tact256StartEchoScan(posX,posY);
    TacticalResetFloor();
    RC3_CHECK(!Tact256DustRevealsAt(posX,posY) && !Tact256EchoWaveActive() && tactical.inventory[TOOL_REVEAL]==1,"floor transition clears fields, not remaining supplies");
}
static void TestCoverEntry(void){
    SetupArena(1,0,DIFF_NORMAL);
    hideSpotCount=1;hideSpots[0].active=1;hideSpots[0].broken=1;
    hideSpots[0].x=posX+.8f;hideSpots[0].y=posY;
    hideRepairCount=0;carryGold=550;
    g_bindings[ACT_INTERACT]='E';CanityKeyUp('E');Update(.016f);CanityKeyDown('E',0);Update(.016f);
    printf("locker: state=%d hover=%d near=%d active=%d broken=%d balance=%d count=%d\n",currentState,hoverKind,hideSpotNear,Tact256EnvActive(),hideSpots[0].broken,carryGold,hideRepairCount);
    RC3_CHECK(Tact256EnvActive() && hideSpots[0].broken && carryGold==550 && hideRepairCount==0,"pressing repair starts a cancellable hold, not instant payment");
    CanityKeyUp('E');Update(.016f);
    RC3_CHECK(!Tact256EnvActive() && hideSpots[0].broken && carryGold==550,"release before completion costs nothing");
    CanityKeyDown('E',0);Update(.01f);posY+=3;Update(.01f);
    RC3_CHECK(!Tact256EnvActive() && carryGold==550 && hideRepairCount==0,"leaving a locker cancels before payment");
    CanityKeyUp('E');posY-=3;Update(.02f);CanityKeyDown('E',0);Update(.01f);
    float before=sanity; mimicCount=1; memset(&mimics[0],0,sizeof mimics[0]);
    mimics[0].containerIdx=-1;mimics[0].state=MIM_ANGRY;mimics[0].x=posX+.1f;mimics[0].y=posY;
    for(int f=0;f<4 && Tact256EnvActive();f++)Update(.02f);
    RC3_CHECK(!Tact256EnvActive() && sanity<before-1 && carryGold==550 && hideSpots[0].broken && !hideRepairCount,"real mimic contact cancels repair without spending or protecting player");
    MimicReset();CanityKeyUp('E');Update(.02f);CanityKeyDown('E',0);Update(.01f);
    for(int i=0;i<170;i++)Update(.02f);
    RC3_CHECK(!Tact256EnvActive() && !hideSpots[0].broken && hideRepairCount==1 &&
        carryGold==550-Config256HideRepairPrice(0),"hold repairs and charges precisely once, even if still held");
    CanityKeyUp('E');Update(.02f);
}

static void TestWorldFixtureInput(void){
    const int floors[]={1,3,2,5,1,1,4};
    const EnvObjectKind kinds[]={ENV_OBJ_METAL_PIPE,ENV_OBJ_BREAKER_SUB,ENV_OBJ_MOVABLE_SHELF,ENV_OBJ_ACCESS_DOOR,ENV_OBJ_STEAM_VALVE,ENV_OBJ_LIGHT_SWITCH,ENV_OBJ_SERVICE_CAB};
    for(int j=0;j<7;j++){
        SetupArena(floors[j],0,DIFF_NORMAL);hideSpotCount=0;
        CanityKeyUp('E');Update(.01f);g_bindings[ACT_INTERACT]='E';
        Env256BuildFloor(floors[j],floors[j]-1);
        int idx=-1;
        for(int i=0;i<Env256WorldObjectCount();i++)if(Env256WorldObjectAt(i)->kind==kinds[j])idx=i;
        RC3_CHECK(idx>=0,"concrete fixture in generated floor");
        if(idx<0)continue;
        const EnvWorldObject *o=Env256WorldObjectAt(idx);
        posX=o->x-.67f;posY=o->y;dirX=1;dirY=0;
        if(posX<1.2f){posX=o->x+.67f;dirX=-1;}
        if(kinds[j]==ENV_OBJ_LIGHT_SWITCH && o->state){
            CanityKeyDown('E',0);Update(.02f);CanityKeyUp('E');Update(.02f);Env256Tick(.6f);
        }
        int oldState=o->state;float oldX=o->x,oldY=o->y;
        CanityKeyDown('E',0);Update(.01f);
        if(j==0){
            RC3_CHECK(o->cooldown>1.6f && noiseDisplayTimer>0,"pipe press emits a real noise and enters its cooldown");continue;
        }
        RC3_CHECK(Tact256EnvActive(),"E key starts bound fixture, not generic helper");
        if(!Tact256EnvActive()){printf("fixture %d: did not start hover=%d near=%d state=%d\n",j,hoverKind,hideSpotNear,currentState);continue;}
        float d=Tact256EnvSpec(Tact256EnvCurrentKind())->duration;
        Update(.04f);CanityKeyUp('E');Update(.02f);
        RC3_CHECK(!Tact256EnvActive() && oldState==o->state && oldX==o->x && oldY==o->y,"release cancels; world state unchanged");
        CanityKeyDown('E',0);Update(.01f);dirX=-dirX;Update(.02f);
        RC3_CHECK(!Tact256EnvActive() && oldState==o->state,"turning away cancels");
        CanityKeyUp('E');Update(.02f);dirX=-dirX;CanityKeyDown('E',0);Update(.02f);
        for(int f=0;f<(int)(d/.02f)+3;f++)Update(.02f);
        RC3_CHECK(!Tact256EnvActive() && o->state!=oldState,"continuous E completes this exact fixture");
        if(j==2)RC3_CHECK(fabsf(o->x-oldX)+fabsf(o->y-oldY)>.9f && stamina<92.f,"shelf moved and stamina spent");
        CanityKeyUp('E');Update(.02f);
    }
}
static int CountPixels(void){int n=0;for(int i=0;i<renderW*renderH;i++)n+=pixels[i]!=0;return n;}
static void TestDustRendering(void){
    SetupArena(4,2,DIFF_NORMAL);Env256ResetFloor();planeX=0;planeY=.66f;
    unsigned *old=pixels;int oldW=renderW,oldH=renderH; renderW=640;renderH=360;
    size_t bytes=sizeof(*pixels)*renderW*renderH;
    pixels=calloc(1,bytes); RC3_CHECK(pixels!=NULL,"offscreen software pixel buffer"); if(!pixels){pixels=old;renderW=oldW;renderH=oldH;return;}
    for(int i=0;i<renderW;i++)zBuffer[i]=100;
    RC3_CHECK(Pred256PlaceWebPatch(posX+3,posY,.65f,40.f,0),"live spider web placed");
    EvolutionDrawWorld();unsigned *snap=malloc(bytes);if(!snap){g_fails++;free(pixels);pixels=old;renderW=oldW;renderH=oldH;return;}
    memcpy(snap,pixels,bytes);int normalWeb=CountPixels();
    containerCount=1;memset(&containers[0],0,sizeof containers[0]);containers[0].active=1;containers[0].x=posX+3;containers[0].y=posY;
    TacticalImpact(TOOL_SHOT_FIRST+TOOL_REVEAL,posX+3,posY);memset(pixels,0,bytes);EvolutionDrawWorld();
    int diff=0;for(int i=0;i<renderW*renderH;i++)diff+=snap[i]!=pixels[i];
    RC3_CHECK(normalWeb>0 && diff>0 && CountPixels()>normalWeb,"dust changes actual world pixels: broken web becomes bright solid ring");
    memset(pixels,0,bytes);TacticalDrawWorld();memcpy(snap,pixels,bytes);int crate=CountPixels();
    containers[0].mimicHost=1;memset(pixels,0,bytes);TacticalDrawWorld();
    diff=0;for(int i=0;i<renderW*renderH;i++)diff+=snap[i]!=pixels[i];
    RC3_CHECK(crate>0 && CountPixels()>crate && diff>0,"dusted mimic draws a visible extra mark compared to a real chest");
    printf("software overlay pixels: web=%d; mimic marker changed=%d; real chest=%d\n",normalWeb,diff,crate);
    free(snap);free(pixels);pixels=old;renderW=oldW;renderH=oldH;
}

static void TestServiceTargets(void){
    SetupArena(1,0,DIFF_NORMAL);Env256ResetRun();hideSpotCount=0;containerCount=0;
    CanityKeyUp('E');Update(.01f);
    RC3_CHECK(Pred256PlaceWebPatch(posX+.95f,posY,.7f,10,0),"test web in front");
    CanityKeyDown('E',0);Update(.01f);
    RC3_CHECK(Tact256EnvActive() && Tact256EnvCurrentKind()==ENV_WRENCH_CLEAR_WEB,"E on real web starts scrape hold");
    CanityKeyUp('E');Update(.01f);
    RC3_CHECK(!Tact256EnvActive() && Pred256WebPatchCount()>0,"cancel scrape leaves real web");
    CanityKeyDown('E',0);Update(.01f);for(int i=0;i<45;i++)Update(.02f);
    RC3_CHECK(!Tact256EnvActive() && Pred256WebPatchCount()==0 && wrenchCd==0,"completed scrape clears actual web without combat");
    CanityKeyUp('E');Update(.01f);
    for(int mimic=0;mimic<=1;mimic++){
        SetupArena(1,0,DIFF_NORMAL);Env256ResetRun();hideSpotCount=0;containerCount=1;
        memset(&containers[0],0,sizeof containers[0]);containers[0].active=1;containers[0].locked=1;containers[0].x=posX+.9f;containers[0].y=posY;
        containers[0].mimicHost=mimic;mimicCount=mimic;
        if(mimic){memset(&mimics[0],0,sizeof mimics[0]);mimics[0].state=MIM_DISGUISED;mimics[0].x=containers[0].x;mimics[0].y=posY;mimics[0].containerIdx=0;}
        g_bindings[ACT_CANCEL_CHARGE]='V';
        CanityKeyUp('E');CanityKeyUp('V');Update(.01f);
        CanityKeyDown('V',0);CanityKeyDown('E',0);Update(.01f);
        RC3_CHECK(Tact256EnvActive() && Tact256EnvCurrentKind()==ENV_WRENCH_PROBE_CRATE && !lockActive,"rebound wrench+E probes not opens a locked chest");
        if(lockActive){CanityKeyUp('V');CanityKeyUp('E');lockActive=0;continue;}
        CanityKeyUp('V');Update(.01f);CanityKeyUp('E');Update(.01f);
        RC3_CHECK(!Tact256EnvActive() && !containers[0].searched && (mimic==0 || mimics[0].state==MIM_DISGUISED),"cancel by releasing modifier: no loot/reveal");
        CanityKeyDown('V',0);CanityKeyDown('E',0);Update(.01f);
        for(int f=0;f<29 && Tact256EnvActive();f++)Update(.02f);
        printf("probe fake=%d active=%d lock=%d locked=%d searched=%d cd=%.3f state=%d msg=%s\n",mimic,Tact256EnvActive(),lockActive,containers[0].locked,containers[0].searched,wrenchCd,mimics[0].state,pickupMsg?pickupMsg:"");
        RC3_CHECK(!Tact256EnvActive() && !lockActive && containers[0].locked && !containers[0].searched && wrenchCd==0
            && (!mimic || mimics[0].state==MIM_ANGRY),"finished probe: no opening, no loot, no attack; reveals only the affected mimic");
        CanityKeyUp('V');CanityKeyUp('E');Update(.01f);
        if(!mimic){CanityKeyDown('E',0);Update(.01f);RC3_CHECK(lockActive,"unmodified E still opens lock puzzle");CanityKeyUp('E');lockActive=0;}
    }
}

static void TestAllItemInput(void){
    for(int id=0;id<14;id++){
        SetupArena(1,0,DIFF_NORMAL); Env256ResetFloor();hideSpotCount=0;memset(shot,0,sizeof shot);
        g_bindings[ACT_THROW]='N';g_bindings[ACT_CANCEL_CHARGE]='V';
        CanityKeyUp('V');CanityKeyUp('N');Update(.02f);
        int *base[]={&flares,&bottles,&smokeBombs,&gluePots,&echoBolts,&decoys};
        if(id<6)*base[id]=2;else if(id==6){PhaseGive();phaseBeacons=1;}
        else tactical.inventory[id-7]=2;
        if(id==TOOL_FIRST_ITEM+TOOL_TETHER)CollectorDebugPlace(posX+2.1f,posY,800,9);
        if(id==TOOL_FIRST_ITEM+TOOL_SOLVENT)Pred256PlaceWebPatch(posX+1.5f,posY,.6f,20,0);
        if(id==TOOL_FIRST_ITEM+TOOL_TRACE)Pred256ScavSetAlertForTest(60);
        throwSelected=id;throwCd=0;int before=InventoryCount(id);int oldThrown=totalThrown;
        CanityKeyDown('N',0);for(int i=0;i<8;i++)Update(.02f);CanityKeyUp('N');Update(.02f);
        int ok=id==6?phaseCharges==2 && before==InventoryCount(id) && totalThrown==oldThrown+1:
            InventoryCount(id)==before-1;
        if(!ok)printf("use item %d before=%d after=%d charge=%.3f state=%d shot=%d\n",id,before,InventoryCount(id),mouseCharge,currentState,totalThrown-oldThrown);
        RC3_CHECK(ok,"real bind/charge/release dispatch uses selected tool once (beacon charges on teleport)");
    }
}
static void TestShopStock256(void){
    SetupArena(2,1,DIFF_NORMAL);
    hiddenIn=0;carryGold=1000;sanity=SanityMax()-12.f;battery=(float)BatteryMax()-12.f;
    flares=bottles=smokeBombs=gluePots=echoBolts=decoys=phaseBeacons=0;
    SafeLevelReset();ShopOpen(currentLevel);
    int useful=0;
    for(int i=0;i<SHOP_OFFERS;i++){
        int kind=shopOffer[i];
        RC3_CHECK(kind!=8 && ((kind>=0 && kind<SHOP_ITEM_KINDS) ||
            ToolDefinition(kind-TOOL_SHOP_FIRST)!=NULL),"early RC shop contains only legal nonrare offers");
        for(int j=0;j<i;j++)RC3_CHECK(kind!=shopOffer[j],"weighted draws never duplicate an offer");
        useful+=ShopCanBuyProduct(i);
    }
    RC3_CHECK(useful>0,"at least one actually buyable stocked item if a legal affordable candidate exists");
    /* Full-state draws must still have real distinct IDs, but cannot sell
       beyond current capacity or take money for a no-op resource fill. */
    flares=RunItemCap(0);bottles=RunItemCap(1);smokeBombs=RunItemCap(2);
    gluePots=RunItemCap(3);echoBolts=RunItemCap(4);decoys=RunItemCap(5);
    for(int i=0;i<TOOL_COUNT;i++)tactical.inventory[i]=ToolCapacity(i);
    battery=(float)BatteryMax();sanity=SanityMax();
    SafeLevelReset();ShopOpen(currentLevel);
    int gold=WalletRun();
    for(int i=0;i<SHOP_OFFERS;i++){
        RC3_CHECK(!ShopCanBuyProduct(i),"full inventory/state disables purchase");
        shopPage=SHP_SHOP;shopRow=i;ShopActivate();
        RC3_CHECK(WalletRun()==gold,"unusable stocked item does not charge");
    }
    hiddenIn=-1;
}

static void TestSmokeAudibleWarden(void){
    SetupArena(7,3,DIFF_NORMAL);
    carryAtRunStart=3000;WalletAddRun(3000);breakerOpen=1;WardenSpawnIfPowered();
    WardenSnapshot w;WardenCapture(&w);
    w.active=1;w.state=4;w.x=posX+2.f;w.y=posY;
    w.tx=w.x;w.ty=w.y;w.stateT=0;w.coolT=0;
    RC3_CHECK(WardenRestore(&w),"warden acoustic regression owns a real chase snapshot");
    SpawnSmoke(posX+1.f,posY);UpdateSmokes(.66f);
    RC3_CHECK(SegmentInSmoke(w.x,w.y,posX-1.f,posY),"smoke lies across the real footstep path");
    WardenHearFootstep(posX-1.f,posY,8.f,1);UpdateWarden(.02f);WardenCapture(&w);
    RC3_CHECK(w.state==4 && fabsf(w.tx-(posX-1.f))<.01f && fabsf(w.ty-posY)<.01f,
              "Warden hears the valid step through smoke; no false optical-only escape");
}

static void TestComboVariations(void){
    for(int rev=0;rev<2;rev++){
        SetupArena(4,2,DIFF_NORMAL);Env256ResetFloor();
        if(rev){SpawnSmoke(posX,posY);TacticalImpact(TOOL_SHOT_FIRST+TOOL_ACOUSTIC,posX,posY);}
        else{TacticalImpact(TOOL_SHOT_FIRST+TOOL_ACOUSTIC,posX,posY);SpawnSmoke(posX,posY);}
        UpdateSmokes(.66f);
        RC3_CHECK(PlayerInSmoke() && TacticalFootstepMul(posX,posY,1)<.11f,"silent escape: both orders");
        SetupArena(4,2,DIFF_NORMAL);Env256ResetFloor();flashlightOn=0;
        memset(&lightBeasts[0],0,sizeof lightBeasts[0]);
        lightBeasts[0].active=1;lightBeasts[0].x=posX+3.f;lightBeasts[0].y=posY;
        if(!rev)ThrowItem(0,.2f);
        PlaceDecoy(posX+.4f,posY);ArmDecoy();DecoyTick(.01f);
        if(rev)ThrowItem(0,.2f);
        float baseReach=0,wallReach=0;
        int audible=SuspicionBestReach(lightBeasts[0].x,posY,0,14,&baseReach);
        UpdateLightBeast(.01f);
        RC3_CHECK(thrown[0].active && decoysArr[0].armed && audible>=0 && baseReach>0 && lightBeasts[0].state==1,
            "false prey: real flare, decoy sound source and visual hunter acquisition in both orders");
        for(int yy=1;yy<MAP_HEIGHT-1;yy++)worldMap[(int)yy][14]=1;
        /* Fresh observer: a tier-II+ hunter is supposed to remember a previously seen lure. */
        memset(&evolution.actors[EVO_LIGHT],0,sizeof evolution.actors[EVO_LIGHT]);
        lightBeasts[0].x=posX+3.f;lightBeasts[0].state=0;lightBeasts[0].tx=lightBeasts[0].x;lightBeasts[0].ty=posY;
        int through=SuspicionBestReach(lightBeasts[0].x,posY,0,14,&wallReach);
        UpdateLightBeast(.01f);
        printf("false prey rev=%d light=%d reach open %.2f blocked %.2f\n",rev,lightBeasts[0].state,baseReach,wallReach);
        RC3_CHECK(lightBeasts[0].state!=1 && (through<0 || wallReach<baseReach),
            "solid partition blocks lure light and attenuates the same sound source; no free through-wall acquisition");
        SetupArena(5,3,DIFF_NORMAL);
        Pred256PlaceWebPatch(posX+1,posY,.6f,20,0);Pred256PlaceWebPatch(posX+6,posY,.6f,20,0);
        if(rev)TacticalImpact(TOOL_SHOT_FIRST+TOOL_SOLVENT,posX+1,posY);
        Tact256StartEchoScan(posX,posY);
        if(!rev)TacticalImpact(TOOL_SHOT_FIRST+TOOL_SOLVENT,posX+1,posY);
        RC3_CHECK(Pred256WebPatchCount()==1 && Tact256EchoWaveActive(),"web breach: either order clears local patch only");
        SetupArena(4,2,DIFF_NORMAL);WalletAddRun(500);CollectorDebugPlace(posX+1.2f,posY,800,12);
        tactical.inventory[TOOL_TETHER]=1;
        if(!rev)SpawnGlue(posX+1.2f,posY);
        int got=TacticalTryUse(TOOL_FIRST_ITEM+TOOL_TETHER,.4f);
        if(rev)SpawnGlue(posX+1.2f,posY);
        int left=CollectorBounty(),again=TacticalTryUse(TOOL_FIRST_ITEM+TOOL_TETHER,.4f);
        WrenchStartSwing(1);for(int f=0;f<20;f++)WrenchTick(.02f);
        RC3_CHECK(got && !again && left==400 && !CollectorBounty() && tactical.inventory[TOOL_TETHER]==0,"loot recovery: glue before/after 50% pull then heavy hit, no second item");
        SetupArena(5,2,DIFF_NORMAL);containerCount=1;
        containers[0].active=1;containers[0].searched=0;containers[0].x=posX+1.1f;containers[0].y=posY;containers[0].mimicHost=1;
        mimicCount=1;mimics[0].state=MIM_DISGUISED;mimics[0].containerIdx=0;mimics[0].x=containers[0].x;mimics[0].y=posY;
        if(!rev)SpawnGlue(posX+1.1f,posY);
        TacticalImpact(TOOL_SHOT_FIRST+TOOL_REVEAL,posX+1.1f,posY);
        if(rev)SpawnGlue(posX+1.1f,posY);
        float before=sanity;
        WrenchStartSwing(.15f);for(int f=0;f<20;f++)WrenchTick(.02f);
        RC3_CHECK(Tact256DustRevealsAt(posX+1.1f,posY) && mimics[0].state==MIM_ANGRY && sanity==before,"active hunt: glue/dust reversed, wrench safely unmasks");
        SetupArena(5,3,DIFF_NORMAL);Pred256ScavSetAlertForTest(60);tactical.inventory[TOOL_TRACE]=1;
        if(!rev){PlaceDecoy(posX+3,posY);ArmDecoy();}
        int used=TacticalTryUse(TOOL_FIRST_ITEM+TOOL_TRACE,.3f);
        if(rev){PlaceDecoy(posX+3,posY);ArmDecoy();}
        RC3_CHECK(used && !TacticalTryUse(TOOL_FIRST_ITEM+TOOL_TRACE,.3f) && decoysArr[0].active && fabsf(Pred256ScavAlert()-35)<.01f,"counter purge: no second deduction in both orders");
        SetupArena(7,3,DIFF_NORMAL);carryAtRunStart=3000;WalletAddRun(3000);breakerOpen=1;WardenSpawnIfPowered();
        WardenSnapshot w;WardenCapture(&w);w.x=posX+2;w.y=posY;w.state=2;w.blockT=10;WardenRestore(&w);
        evolution.actors[EVO_WARDEN].phase=2;evolution.actors[EVO_WARDEN].timer=1;Pred256SetWardenScanning(1);
        if(!rev)TacticalImpact(TOOL_SHOT_FIRST+TOOL_ACOUSTIC,w.x,w.y);
        noiseDisplay=0;MakeNoise(w.x,w.y,16.f);float reference=noiseDisplay;
        noiseDisplay=0;TacticalImpact(TOOL_SHOT_FIRST+TOOL_JAMMER,w.x,w.y);
        float burst=noiseDisplay;
        printf("jammer order=%s noise meter %.5f (single-pass reference %.5f)\n",rev?"jam first":"dampener first",burst,reference);
        RC3_CHECK(fabsf(burst-reference)<.001f,"jammer applies dampener once, not twice");
        if(rev)TacticalImpact(TOOL_SHOT_FIRST+TOOL_ACOUSTIC,w.x,w.y);
        RC3_CHECK(!Pred256WardenScanning() && evolution.actors[EVO_WARDEN].resist>17 &&
            (rev?burst>.65f:burst<.65f),"final exit: covering before jammer reduces burst; after cannot retroactively hide it");
    }
    for(int k=0;k<2;k++){
        SetupArena(1,0,DIFF_NORMAL);hideSpotCount=0;Env256BuildFloor(1,0);int idx=-1;
        for(int i=0;i<Env256WorldObjectCount();i++)if(Env256WorldObjectAt(i)->kind==(k?ENV_OBJ_STEAM_VALVE:ENV_OBJ_METAL_PIPE))idx=i;
        RC3_CHECK(idx>=0,"generated pipe/valve exists");if(idx<0)continue;
        const EnvWorldObject *o=Env256WorldObjectAt(idx);posX=o->x-.65f;posY=o->y;dirX=1;dirY=0;
        if(posX<1.2f){posX=o->x+.65f;dirX=-1;}
        TacticalImpact(TOOL_SHOT_FIRST+TOOL_ACOUSTIC,o->x,o->y);
        noiseDisplay=0;MakeNoise(o->x,o->y,k?12.f:18.f);float reference=noiseDisplay;
        float referenceStrength=SoundEventLastStrength();
        /* Both use the ordinary operation attenuation pipeline. A pipe
           publishes a distinct resonant cue rather than a second generic
           cue, preserving its stronger advertised far echo. */
        float expectedStrength=k?referenceStrength:
           referenceStrength*SoundKindDefaultStrength(SK_PIPE)/(18.f*2.6f);
        CanityKeyUp('E');Update(.01f);noiseDisplay=0;
        CanityKeyDown('E',0);Update(.01f);
        for(int i=0;i<140 && Tact256EnvActive();i++){noiseDisplay=0;Update(.02f);}
        printf("fixture %s with dampener: noise %.5f (single-pass reference %.5f)\n",k?"valve":"pipe",noiseDisplay,reference);
        RC3_CHECK(fabsf(noiseDisplay-reference)<.015f,"E on pipe/valve: own operation noise dampened once");
        RC3_CHECK(SoundEventLastKind()==(k?SK_SEARCH:SK_PIPE) &&
              fabsf(SoundEventLastStrength()-expectedStrength)<.02f,
              "actual dampened valve/pipe sound strength and cue type preserve exactly one multiplier");
        CanityKeyUp('E');Update(.01f);
    }
    SetupArena(4,2,DIFF_NORMAL);TacticalImpact(TOOL_SHOT_FIRST+TOOL_REVEAL,posX,posY);
    Tact256TriggerTraceSuppress(15);TacticalTick(15.01f);
    RC3_CHECK(!Tact256DustRevealsAt(posX,posY) && Tact256TraceSuppressRemaining()<=0,"same-frame dust and trace expiration");
}

/* Additional completion-round assertions. These use the game's native
 * shop, throw, sound, warden/Photophage, and renderer entrypoints, not a
 * replacement implementation of the logic under test. */
static void CompletionQuietArena(int level,int tier){
    SetupArena(level,tier,DIFF_NORMAL);Env256ResetFloor();EventClearFloor();
    roomTheme.active=0;BalanceGhostReset();SoundPropReset();SoundEventResetStats();
    modNoiseMul=1.f;g_c256.mapGenVersion=CANITY_MAPGEN_256_DENSE;
}
static void TestCompletionSmoke(void){
    CompletionQuietArena(5,1);hideSpotCount=0;memset(shot,0,sizeof shot);
    g_bindings[ACT_THROW]='N';g_bindings[ACT_CANCEL_CHARGE]='V';
    CanityKeyUp('V');CanityKeyUp('N');Update(.02f);
    smokeBombs=1;throwSelected=2;throwCd=0;
    CanityKeyDown('N',0);for(int i=0;i<8;i++)Update(.02f);CanityKeyUp('N');
    int slot=-1;
    for(int i=0;i<400 && slot<0;i++){
        Update(.01f);
        for(int j=0;j<MAX_SMOKE;j++)if(smokes[j].active){slot=j;break;}
    }
    RC3_CHECK(smokeBombs==0 && slot>=0,"smoke deploys through real charge/release/landing and consumes one item");
    if(slot<0)return;
    SmokeCloud *cloud=&smokes[slot];float x=cloud->x,y=cloud->y;
    RC3_CHECK(cloud->life>10.60f && !PointInSmoke(x,y),"real landed smoke begins near zero density");
    UpdateSmokes(.30f);
    RC3_CHECK(SmokeCloudDensity(cloud)>.40f && SmokeCloudDensity(cloud)<.50f &&
              SmokeCloudRadius(cloud)>1.9f && SmokeCloudRadius(cloud)<2.2f && !PointInSmoke(x,y),
              "physical cloud expands before optical lock is removed");
    UpdateSmokes(.37f);
    RC3_CHECK(fabsf(SmokeCloudRadius(cloud)-3.f)<.001f && fabsf(SmokeCloudDensity(cloud)-1.f)<.001f,
              "0.65s spread reaches exact three-cell full density");
    /* The same landed cloud retains its radius during fade; it expires
       rather than freezing a residual invisible optical hitbox. */
    UpdateSmokes(7.90f);
    RC3_CHECK(PointInSmoke(x,y) && fabsf(SmokeCloudDensity(cloud)-1.f)<.001f,"eight-second hold still full density");
    UpdateSmokes(1.15f);
    RC3_CHECK(cloud->active && SmokeCloudDensity(cloud)>0 && SmokeCloudDensity(cloud)<.5f &&
              !PointInSmoke(x,y) && fabsf(SmokeCloudRadius(cloud)-3.f)<.001f,
              "fade changes optical density, not volume radius");
    UpdateSmokes(1.10f);
    RC3_CHECK(!cloud->active && SmokeCloudDensity(cloud)==0 && !PointInSmoke(x,y),"10.65s total and no residual obstruction");

    /* Positive clean sight -> smoke alone -> reacquisition on expiry.
       A listener's last-known target is intentionally not asserted as
       instantaneous invisibility: only current direct optical chase. */
    CompletionQuietArena(5,1);flashlightOn=1;battery=100;
    Monster *b=&lightBeasts[0];memset(b,0,sizeof *b);
    b->active=1;b->x=posX+4.f;b->y=posY;b->prevX=b->x;b->prevY=b->y;
    UpdateLightBeast(.01f);
    RC3_CHECK(Pred256GetAction(EVO_LIGHT)==PRED_ACT_CHASE,"clean Photophage visual acquisition");
    SpawnSmoke(posX+2.f,posY);UpdateSmokes(.66f);UpdateLightBeast(.01f);
    RC3_CHECK(Pred256GetAction(EVO_LIGHT)!=PRED_ACT_CHASE && Pred256ChaserCount()==0,
              "opaque smoke blocks live light-beast visual chase (memory may remain)");
    UpdateSmokes(10.65f);UpdateLightBeast(.01f);
    RC3_CHECK(Pred256GetAction(EVO_LIGHT)==PRED_ACT_CHASE,"visual reacquisition after cloud expiration");

    for(int audible=0;audible<2;audible++){
        CompletionQuietArena(7,3);carryAtRunStart=3000;WalletAddRun(3000);breakerOpen=1;WardenSpawnIfPowered();
        WardenSnapshot w;WardenCapture(&w);
        w.active=1;w.state=4;w.x=posX+3.f;w.y=posY;w.tx=w.x;w.ty=w.y;
        w.stateT=w.coolT=0;w.facing=3.14159265f;
        RC3_CHECK(WardenRestore(&w),"deterministic legal Warden chase setup");
        SpawnSmoke(posX+1.5f,posY);UpdateSmokes(.66f);
        if(audible){
            MakeActionNoise(posX-1.f,posY,10.f,NOISE_SPRINT);
            RC3_CHECK(SoundEventTotalEmitted()==1 && SoundEventLastKind()==SK_WALK,
                      "audible retention follows actual typed sound event dispatch");
        }
        UpdateWarden(.01f);WardenCapture(&w);
        RC3_CHECK(audible?(WardenChasing() && fabsf(w.tx-(posX-1.f))<.02f):!WardenChasing(),
                  "same smoke: no optical cue loses Warden; real audible step retains chase");
    }
}
static int completionCategory(int kind,int level){
    static const int family[TOOL_COUNT]={SPAWN_HUNTER,SPAWN_LIGHT,SPAWN_SPIDER,
        SPAWN_COLLECTOR,SPAWN_MIMIC,SPAWN_SCAVENGER,SPAWN_WARDEN};
    if(kind==6 || kind==7)return 0;
    if(kind>=0 && kind<6)return 1;
    if(kind==8)return level>=3?3:-1;
    int tool=kind-TOOL_SHOP_FIRST;
    if((unsigned)tool>=TOOL_COUNT || !SaveEvolutionCanPersist())return -1;
    if(tool==TOOL_TRACE && !MonsterTierAtLeast(1))return -1;
    return MonsterEligible(family[tool],level) && MonsterFloorChance(family[tool],level)>0?2:-1;
}
static int completionSurvival(int kind){return kind==1||kind==2||kind==3||kind==6||kind==7;}
static int completionSlot(int kind){
    static const int item[SHOP_ITEM_KINDS]={1,0,2,3,4,5,-1,-1,6};
    if(kind>=0 && kind<SHOP_ITEM_KINDS)return item[kind];
    return kind>=TOOL_SHOP_FIRST && kind<TOOL_SHOP_FIRST+TOOL_COUNT?kind-TOOL_SHOP_FIRST+TOOL_FIRST_ITEM:-1;
}
static void completionStockReset(int fullBasic,int fullNormal,int gold){
    hiddenIn=0;carryGold=gold;
    battery=(float)BatteryMax()-(fullBasic?0:12);sanity=SanityMax()-(fullBasic?0:12);
    if(fullNormal){
        flares=RunItemCap(0);bottles=RunItemCap(1);smokeBombs=RunItemCap(2);
        gluePots=RunItemCap(3);echoBolts=RunItemCap(4);decoys=RunItemCap(5);
    }else flares=bottles=smokeBombs=gluePots=echoBolts=decoys=0;
    phaseBeacons=0;memset(tactical.inventory,0,sizeof tactical.inventory);
    SafeLevelReset();ShopOpen(currentLevel);
}
static void TestCompletionStock(void){
    CompletionQuietArena(7,3);
    enum { SEEDS=2048 };unsigned seed=0x4ab5e123u;
    int counts[4]={0},legal=1,distinct=1,survival=1,price=1,discount=1,paid[4]={0};
    for(int i=0;i<SEEDS;i++){
        seed=seed*1664525u+1013904223u;srand(seed);completionStockReset(0,0,1800);
        int cat=completionCategory(shopOffer[0],currentLevel),usable=0;
        if(cat>=0)counts[cat]++;else legal=0;
        for(int row=0;row<SHOP_OFFERS;row++){
            int k=shopOffer[row],c=completionCategory(k,currentLevel),quote=ShopPriceAt(row);
            legal &= c>=0;price &= quote>0;
            for(int j=0;j<row;j++)distinct &= k!=shopOffer[j];
            usable |= completionSurvival(k) && ShopCanBuyProduct(row);
            if(k==8)discount &= !ShopIsDiscounted(row) && ShopBeaconPercentAt(row)>0;
        }
        survival &= usable;
        /* All stock rows above are evaluated before any purchase mutates
           wallet or capacity. Buy only one row from this fixed draw. */
        for(int row=0;row<SHOP_OFFERS;row++){
            int k=shopOffer[row],c=completionCategory(k,currentLevel),quote=ShopPriceAt(row);
            if(c>=0 && !paid[c] && ShopCanBuyProduct(row)){
                int slot=completionSlot(k),before=slot>=0?InventoryCount(slot):0,gold=WalletRun();
                float resource=k==6?battery:sanity;
                shopPage=SHP_SHOP;shopRow=row;ShopActivate();
                int got=slot>=0?InventoryCount(slot)==before+1:(k==6?battery:sanity)>resource;
                RC3_CHECK(got && WalletRun()==gold-quote,"actual stock category purchase delivers exactly once for quoted gold");
                paid[c]=1;break;
            }
        }
    }
    RC3_CHECK(legal && distinct && price && discount,"all sampled RC stocks are legal, distinct and correctly quoted");
    RC3_CHECK(survival,"survival candidate retained when legal fitting options exist");
    RC3_CHECK(paid[0]&&paid[1]&&paid[2]&&paid[3],"all four categories converge to real paid purchase");
    static const float target[4]={.30f,.30f,.30f,.10f};
    for(int c=0;c<4;c++)RC3_CHECK(fabsf((float)counts[c]/SEEDS-target[c])<.045f,
        "first unconditioned row samples configured 30/30/30/10 category weighting (4.5pp tolerance)");
    printf("stock first row %d seeds basic=%d ordinary=%d counter=%d rare=%d\n",SEEDS,counts[0],counts[1],counts[2],counts[3]);
    /* Remove two whole categories: remaining category weights renormalize
       without selecting full resources, rather than revealing an empty category. */
    int conditional[4]={0};
    for(int i=0;i<1024;i++){
        seed=seed*1664525u+1013904223u;srand(seed);completionStockReset(1,1,1800);
        int c=completionCategory(shopOffer[0],currentLevel);
        if(c>=0)conditional[c]++;
    }
    RC3_CHECK(!conditional[0] && !conditional[1] && conditional[2]+conditional[3]==1024 &&
        fabsf(conditional[2]/1024.f-.75f)<.055f,"nonempty counter/rare categories renormalize 30:10 => 75:25");
    printf("stock filtered 1024 seeds counter=%d rare=%d\n",conditional[2],conditional[3]);
    /* Sling is affordable at 35 regardless of which row owns the discount.
       This tests actual stock fallback instead of manufacturing a row. */
    int affordable=1;
    for(int i=0;i<256;i++){
        seed=seed*1664525u+1013904223u;srand(seed);completionStockReset(0,0,35);
        int n=0;for(int row=0;row<SHOP_OFFERS;row++)n+=ShopCanBuyProduct(row);
        affordable &= n>0;
    }
    RC3_CHECK(affordable,"affordable-item safeguard holds for all 256 low-purse draws");
    hiddenIn=-1;
}
static int completionBoon(int silent,int instinct){
    unsigned words[4+END_BOON_COUNT]={0};
    words[0]=0x42554e31u;words[1]=(unsigned)(1+silent+instinct);
    words[4+END_BOON_SILENT_STEP]=(unsigned)silent;
    words[4+END_BOON_MECH_INSTINCT]=(unsigned)instinct;
    return Sys256ImportBoons(words,currentLevel);
}
/* Compile the actual production wrist geometry routine into this offscreen
 * consumer, replacing only the final triangle-emission primitive to sample
 * the needle endpoint. No pixels or GPU are needed for this temporal test. */
typedef VolPoint V3;
static const float tau3=6.283185307f;
static V3 plus3(V3 a,V3 b){return (V3){a.x+b.x,a.y+b.y,a.z+b.z};}
static V3 minus3(V3 a,V3 b){return (V3){a.x-b.x,a.y-b.y,a.z-b.z};}
static V3 times3(V3 a,float q){return (V3){a.x*q,a.y*q,a.z*q};}
static float dot3(V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static V3 cross3(V3 a,V3 b){return (V3){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
static V3 unit3(V3 a){return times3(a,1.f/sqrtf(fmaxf(1e-12f,dot3(a,a))));}
static V3 wristVector;
static int wristFound;
static void bar3(V3 a,V3 b,float r,float end,unsigned rgb,int mat,int sides){
    (void)r;(void)end;(void)mat;(void)sides;
    if(rgb==0xef3924){wristVector=minus3(b,a);wristFound++;}
}
#include "../src/domain/render/volume_wrist.inc"
static float completionNeedle(void){
    V3 elbow={.3f,-.2f,.5f},grip={.3f,.15f,.5f};
    V3 up=unit3(minus3(grip,elbow)),right=unit3(cross3(up,plus3(elbow,times3(minus3(grip,elbow),.69f))));
    wristFound=0;wristMeter3(elbow,grip);
    RC3_CHECK(wristFound==1,"actual wrist geometry emits exactly one red needle");
    return atan2f(dot3(wristVector,right),dot3(wristVector,up));
}
static void TestCompletionWrist(void){
    CompletionQuietArena(20,3);isEndlessRun=1;Sys256ResetRun(91);
    containerCount=1;memset(containers,0,sizeof containers);
    containers[0]=(Container){.active=1,.locked=1,.x=posX+2.f,.y=posY};
    float early[2],late[2];
    for(int rank=0;rank<=1;rank++){
        RC3_CHECK(completionBoon(0,rank*2),"legal mechanical instinct rank import");
        roomSeedUsed=91+rank;dirX=1;dirY=0;floorTime=0;
        RC3_CHECK(fabsf(completionNeedle())<.001f,"needle aligned with centered target");
        dirX=0;dirY=-1;floorTime=.04f;
        early[rank]=completionNeedle();
        for(int i=2;i<=60;i++){floorTime=i*.04f;late[rank]=completionNeedle();}
    }
    RC3_CHECK(early[1]>early[0] && early[1]<.66f && early[0]>0,
              "real rendered needle approaches the same target faster at mechanical instinct rank 2");
    RC3_CHECK(fabsf(late[0]-.66f)<.002f && fabsf(late[1]-.66f)<.002f,
              "both rendered needles settle at same calibrated maximum, not multiplied angle");
    printf("wrist geometry early %.5f vs %.5f, late %.5f vs %.5f\n",early[0],early[1],late[0],late[1]);
    isEndlessRun=0;
}
static float completionNoise(NoiseKind kind){
    SoundEventResetStats();BalanceGhostReset();
    MakeActionNoise(posX,posY,5.f,kind);
    RC3_CHECK(SoundEventTotalEmitted()==1,"actual sound-event dispatch emits once");
    return SoundEventLastStrength();
}
static void TestCompletionFootstep(void){
    CompletionQuietArena(20,3);isEndlessRun=1;
    unsigned seed=1;int found=0;
    for(;seed<10000;seed++){
        Sys256ResetRun(seed);Sys256EndlessBeginFloor(currentLevel);
        if(Sys256EndlessHasAnomaly(END_ANOM_METAL_ECHO) && !Sys256EndlessHasAnomaly(END_ANOM_MUTE_ZONE)){found=1;break;}
    }
    RC3_CHECK(found,"fixed seed exercising metal echo alone exists");
    if(!found)return;
    RC3_CHECK(completionBoon(0,0),"initial zero-rank receipt is valid");
    float plain[3]={completionNoise(NOISE_WALK),completionNoise(NOISE_SPRINT),completionNoise(NOISE_SEARCH)};
    RC3_CHECK(completionBoon(1,0),"silent step rank one valid");
    float silent[3]={completionNoise(NOISE_WALK),completionNoise(NOISE_SPRINT),completionNoise(NOISE_SEARCH)};
    RC3_CHECK(plain[0]>0 && fabsf(silent[0]/plain[0]-.85f)<.01f &&
        fabsf(silent[1]-plain[1])<.01f && fabsf(silent[2]-plain[2])<.01f,
        "258 Silent Step applies to walking only, no sprint or search double multiplication");
    g_c256.mapGenVersion=CANITY_MAPGEN_256_ALCOVE;
    modNoiseMul=1.f;float oldBase[3]={completionNoise(NOISE_WALK),completionNoise(NOISE_SPRINT),completionNoise(NOISE_SEARCH)};
    modNoiseMul=Sys256EndlessNoiseMul();float old[3]={completionNoise(NOISE_WALK),completionNoise(NOISE_SPRINT),completionNoise(NOISE_SEARCH)};
    RC3_CHECK(fabsf(old[0]/oldBase[0]-1.25f*.85f)<.01f && fabsf(old[1]/oldBase[1]-1.25f*.85f)<.01f &&
              fabsf(old[2]/oldBase[2]-1.25f*.85f)<.01f,"257 uses saved global multiplier once, across legacy event classes");
    RC3_CHECK(fabsf(plain[0]/oldBase[0]-1.25f)<.01f && fabsf(plain[1]/oldBase[1]-1.25f)<.01f &&
              fabsf(plain[2]-oldBase[2])<.01f,"258 metal echo modifies steps only, not generic action sound");
    printf("typed noise 258 %.3f %.3f %.3f, silent %.3f %.3f %.3f, 257 global %.4f\n",
        plain[0],plain[1],plain[2],silent[0],silent[1],silent[2],modNoiseMul);
    isEndlessRun=0;modNoiseMul=1.f;
}

int main(int argc, char **argv) {
    const char *reportPath = (argc > 1 && argv[1][0]) ? argv[1] : NULL;
    VerifyCatalogAndMatrix();
    VerifyBase7Tools();
    VerifySpecialist7AndCombos();
    VerifyWrenchAndEnv();
    VerifyRolesAndWheel();
    TestActionLanes();
    TestCoverEntry();
    TestWorldFixtureInput();
    TestDustRendering();
    TestAllItemInput();
    TestShopStock256();
    TestSmokeAudibleWarden();
    TestComboVariations();
    TestServiceTargets();
    TestCompletionSmoke();
    TestCompletionStock();
    TestCompletionWrist();
    TestCompletionFootstep();
    WriteReport(reportPath);
    printf("CANITY 2.56 RC3 native verification: %d passed / %d failed\n",
           g_checks - g_fails, g_fails);
    return g_fails == 0 ? 0 : 1;
}
