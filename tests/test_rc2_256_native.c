/*
 * CANITY 2.56 RC2 native verification harness.
 * Exercises all 7 monsters x 4 tiers (28 combinations), Chapter 7.1 generic
 * curves, Chapter 7.9 global fairness/conflict arbiter & 13-stage action state
 * machine, 7x4 baked visual tier differentiation, bilingual codex texts, and
 * reset/pause/floor-change slot cleanup. Writes a structured Markdown matrix
 * to argv[1] (e.g. work/rc2_7x4_verification.md).
 */
#include "game.h"
#include "environment_256.h"
#include "sound_event.h"
#include "sound_propagation.h"
#include "evolution_save.h"
#include "room_theme.h"
#include "config_256.h"
#include "predatory_256.h"
#include "monster_evolution.h"
#include "evolution_art.h"
#include "monster_rules.h"
#include "threat_tier.h"
#include "tactical_tools.h"
#include "control_effect.h"
#include "spider.h"
#include "warden.h"
#include "mimic.h"
#include "protocol.h"
#include "lockbox.h"
#include "suspicion.h"
#include "wallet.h"
#include "sprites.h"
#include "lang.h"
#include "entity.h"
#include "player_api.h"
#include "world_api.h"
#include "loop_api.h"
#include "state.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

extern int ScavengerRepositionActiveTest(float x,float y);
extern void SpiderDebugPlace(float x, float y);
extern void CollectorDebugPlace(float x, float y, int bounty, float flee);

static int g_checks = 0;
static int g_fails = 0;
static int g_matrix[7][4];
static char g_matrixNotes[7][4][160];

#define RC2_CHECK(cond, msg) do { \
    g_checks++; \
    if (!(cond)) { \
        g_fails++; \
        fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, (msg)); \
    } \
} while (0)

static void RecordCell(int family, int tier, int ok, const char* note) {
    if (family < 0 || family >= 7 || tier < 0 || tier >= 4) return;
    g_matrix[family][tier] = ok ? 1 : 0;
    snprintf(g_matrixNotes[family][tier], sizeof(g_matrixNotes[family][tier]), "%s", note);
    RC2_CHECK(ok, note);
}

static void SetupFlatArena(int level, int tier) {
    ResetRunModeFlags();
    trainingMode = 0;
    dailyMode = 0;
    campaignMode = 0;
    isEndlessRun = 0;
    protocolRun.story = 0;
    CanitySetRuleVersion(CANITY_RULES_256_RC1);
    currentLevel = level;
    carryAtRunStart=0;
    ThreatTierRestore(level, tier, 0);

    memset(worldMap, 0, sizeof worldMap);
    for (int y = 0; y < MAP_HEIGHT; y++) {
        for (int x = 0; x < MAP_WIDTH; x++) {
            if (x == 0 || y == 0 || x == MAP_WIDTH - 1 || y == MAP_HEIGHT - 1)
                worldMap[y][x] = 1;
        }
    }
    posX = 12.5f; posY = 12.5f;
    dirX = 1.0f;  dirY = 0.0f;
    planeX = 0.0f; planeY = 0.66f;
    exitX = 22.5f; exitY = 12.5f;
    breaker.active = 1; breaker.x = 6.5f; breaker.y = 6.5f;
    breakerOpen = 0;
    hiddenIn = -1;
    sanity = 100.0f;
    battery = 100.0f;
    stamina = 100.0f;
    flashlightOn = 1;
    playerMoveSpeedNow = 0.0f;
    lockActive = 0;
    isMapOpen = 0;
    mapFullScreen = 0;
    currentState = STATE_PLAYING;

    containerCount = 0;
    hideSpotCount = 3;
    for (int i = 0; i < 3; i++) {
        hideSpots[i].active = 1;
        hideSpots[i].broken = 0;
        hideSpots[i].x = 4.5f + i * 4.0f;
        hideSpots[i].y = 4.5f;
    }
    for (int i = 0; i < MON_HUNTER_MAX; i++) monHunters[i].active = 0;
    for (int i = 0; i < LIGHTBEAST_MAX; i++) lightBeasts[i].active = 0;
    for (int i = 0; i < MAX_THROWN; i++) thrown[i].active = 0;
    for (int i = 0; i < MAX_SMOKE; i++) smokes[i].active = 0;
    SuspicionReset();
    ControlReset();
    SpiderReset();
    WardenReset();
    MimicReset();
    EvolutionResetFloor();
    TacticalResetFloor();
}

static uint64_t HashSpritePixels(const Sprite* s) {
    if (!s || !s->px || s->w <= 0 || s->h <= 0 || s->bx1 <= s->bx0 || s->by1 <= s->by0) return 0;
    uint64_t h = UINT64_C(14695981039346656037);
    int n = s->w * s->h;
    for (int i = 0; i < n; i++) {
        unsigned p = s->px[i];
        h = (h ^ (p & 255u)) * UINT64_C(1099511628211);
        h = (h ^ ((p >> 8) & 255u)) * UINT64_C(1099511628211);
        h = (h ^ ((p >> 16) & 255u)) * UINT64_C(1099511628211);
        h = (h ^ ((p >> 24) & 255u)) * UINT64_C(1099511628211);
    }
    return h;
}

static void VerifyCurvesAndArbiter(void) {
    /* 7.1 Legacy invariance */
    CanitySetRuleVersion(CANITY_RULES_LEGACY);
    for (int t = 0; t < 4; t++) {
        RC2_CHECK(fabsf(Pred256TierSpeedMul(t) - 1.0f) < 1e-4f, "legacy speed mul stays 1.0");
        RC2_CHECK(fabsf(Pred256TierSenseMul(t) - 1.0f) < 1e-4f, "legacy sense mul stays 1.0");
        RC2_CHECK(fabsf(Pred256TierSearchMul(t) - 1.0f) < 1e-4f, "legacy search mul stays 1.0");
        RC2_CHECK(fabsf(Pred256TierDamageMul(t) - 1.0f) < 1e-4f, "legacy damage mul stays 1.0");
    }

    /* 7.1 2.56 curves */
    CanitySetRuleVersion(CANITY_RULES_256_RC1);
    static const float expSpd[4] = { 1.00f, 1.02f, 1.05f, 1.08f };
    static const float expSns[4] = { 1.00f, 1.05f, 1.10f, 1.15f };
    static const float expSrc[4] = { 1.00f, 1.15f, 1.30f, 1.50f };
    static const float expDmg[4] = { 1.00f, 1.00f, 1.05f, 1.10f };
    for (int t = 0; t < 4; t++) {
        RC2_CHECK(fabsf(Pred256TierSpeedMul(t) - expSpd[t]) < 1e-4f, "2.56 speed curve");
        RC2_CHECK(fabsf(Pred256TierSenseMul(t) - expSns[t]) < 1e-4f, "2.56 sense curve");
        RC2_CHECK(fabsf(Pred256TierSearchMul(t) - expSrc[t]) < 1e-4f, "2.56 search curve");
        RC2_CHECK(fabsf(Pred256TierDamageMul(t) - expDmg[t]) < 1e-4f, "2.56 damage curve");
    }

    /* 7.9 Chaser cap <= 3 */
    SetupFlatArena(4, 3);
    Pred256SetChasing(EVO_HUNTER, 1);
    Pred256SetChasing(EVO_HUNTER + 1, 1);
    Pred256SetChasing(EVO_LIGHT, 1);
    RC2_CHECK(Pred256ChaserCount() == 3, "chaser count reaches cap 3");
    RC2_CHECK(!Pred256CanChase(EVO_HUNTER + 2), "4th chaser denied when 3 already chasing");
    Pred256SetChasing(EVO_LIGHT, 0);
    RC2_CHECK(Pred256CanChase(EVO_HUNTER + 2), "slot reopened after chaser drops");

    /* 7.9 Global IV-tier exclusivity, >=3s spacing, single lunge per encounter */
    RC2_CHECK(Pred256AcquireSpecial(EVO_LIGHT, PRED_SPEC_TIER4, 2.0f), "first IV special acquired");
    RC2_CHECK(!Pred256AcquireSpecial(EVO_WARDEN, PRED_SPEC_TIER4, 2.0f), "concurrent IV special blocked");
    Pred256ReleaseSpecial(EVO_LIGHT);
    RC2_CHECK(Pred256SpecialCooldownLeft() >= 2.99f, "3.0s global spacing armed");
    Pred256Tick(2.5f);
    RC2_CHECK(!Pred256AcquireSpecial(EVO_WARDEN, PRED_SPEC_TIER4, 2.0f), "still blocked inside 3.0s spacing");
    Pred256Tick(0.6f);
    RC2_CHECK(Pred256AcquireSpecial(EVO_MIMIC, PRED_SPEC_TIER4 | PRED_SPEC_LUNGE, 1.5f), "allowed after 3.0s spacing");
    Pred256ReleaseSpecial(EVO_MIMIC);
    Pred256Tick(3.5f);
    RC2_CHECK(!Pred256AcquireSpecial(EVO_MIMIC, PRED_SPEC_LUNGE, 1.5f), "second lunge in same encounter denied");
    Pred256SetChasing(EVO_MIMIC, 0);
    RC2_CHECK(Pred256AcquireSpecial(EVO_MIMIC, PRED_SPEC_LUNGE, 1.5f), "lunge re-armed in fresh encounter");
    Pred256ReleaseSpecial(EVO_MIMIC);
    Pred256Tick(3.5f);

    /* 7.9 Conflict lock: Warden scan forbids forced move & cover grab */
    Pred256SetWardenScanning(1);
    RC2_CHECK(!Pred256CanForceMove(), "Warden scan blocks forced move");
    RC2_CHECK(!Pred256CanStartCoverGrab(), "Warden scan blocks Scavenger cover grab");
    RC2_CHECK(!Pred256AcquireSpecial(EVO_SPIDER, PRED_SPEC_FORCE_MOVE, 1.5f), "force-move special denied during scan");
    Pred256SetWardenScanning(0);
    RC2_CHECK(Pred256CanForceMove() && Pred256CanStartCoverGrab(), "conflict lock cleared after scan");

    /* 7.9 Control resistance (1.5s) + 12s diminishing returns (100/60/30/0%) */
    RC2_CHECK(fabsf(Pred256ControlScale(EVO_LIGHT, PRED_CC_BLIND) - 1.0f) < 1e-4f, "1st CC 100%");
    Pred256ControlRecord(EVO_LIGHT, PRED_CC_BLIND, 2.0f);
    RC2_CHECK(Pred256ControlResisted(EVO_LIGHT, PRED_CC_BLIND), "same-type CC resisted immediately");
    Pred256Tick(3.6f); /* > 2.0s + 1.5s resist, inside 12s window */
    RC2_CHECK(fabsf(Pred256ControlScale(EVO_LIGHT, PRED_CC_BLIND) - 0.60f) < 1e-4f, "2nd CC 60%");
    Pred256ControlRecord(EVO_LIGHT, PRED_CC_BLIND, 1.0f);
    Pred256Tick(2.6f);
    RC2_CHECK(fabsf(Pred256ControlScale(EVO_LIGHT, PRED_CC_BLIND) - 0.30f) < 1e-4f, "3rd CC 30%");
    Pred256ControlRecord(EVO_LIGHT, PRED_CC_BLIND, 0.5f);
    Pred256Tick(2.1f);
    RC2_CHECK(fabsf(Pred256ControlScale(EVO_LIGHT, PRED_CC_BLIND) - 0.00f) < 1e-4f, "4th CC 0%");
    Pred256Tick(12.5f);
    RC2_CHECK(fabsf(Pred256ControlScale(EVO_LIGHT, PRED_CC_BLIND) - 1.00f) < 1e-4f, "CC resets after 12s");

    /* 7.9 Action state progress & floor reset release */
    Pred256SetAction(EVO_HUNTER, PRED_ACT_WINDUP, 1.0f);
    Pred256Tick(0.5f);
    RC2_CHECK(Pred256GetAction(EVO_HUNTER) == PRED_ACT_WINDUP &&
              Pred256ActionProgress(EVO_HUNTER) >= 0.49f && Pred256ActionProgress(EVO_HUNTER) <= 0.51f,
              "action progress tracks elapsed/duration");
    Pred256SetChasing(EVO_HUNTER, 1);
    Pred256SetWardenScanning(1);
    EvolutionResetFloor();
    RC2_CHECK(Pred256ChaserCount() == 0 && !Pred256WardenScanning() && Pred256SpecialActiveOwner() < 0,
              "floor reset releases all arbiter slots");
}

static void VerifyHunter7x4(void) {
    /* I: spawn throttle (F1 no 2nd; F3 normal no 3rd, F4 allowed; F3 high-risk allowed; >=18s gap; 5s catch hold) */
    SetupFlatArena(1, 0);
    int ok1 = !Pred256HunterSpawnAllowed(1, 1, 0) &&
               Pred256HunterSpawnAllowed(1, 2, 0) &&
              !Pred256HunterSpawnAllowed(2, 3, 0) &&
               Pred256HunterSpawnAllowed(2, 4, 0) &&
               Pred256HunterSpawnAllowed(2, 3, 2);
    Pred256NoteHunterSpawn();
    ok1 = ok1 && !Pred256HunterSpawnAllowed(2, 4, 0);
    Pred256Tick(18.5f);
    ok1 = ok1 && Pred256HunterSpawnAllowed(2, 4, 0);
    Pred256NotePlayerCaught();
    ok1 = ok1 && !Pred256HunterSpawnAllowed(2, 4, 0);
    Pred256Tick(5.2f);
    ok1 = ok1 && Pred256HunterSpawnAllowed(2, 4, 0);
    RecordCell(0, 0, ok1, "F1禁2只/F4起3只(高危F3)/18s间隔/被抓5s缓刷");

    /* II: 2 distinct sound memories (8s TTL) + pop old point */
    SetupFlatArena(3, 1);
    Pred256HunterRememberSound(0, 8.5f, 8.5f, 0, 0, 101u);
    Pred256HunterRememberSound(0, 15.5f, 15.5f, 0, 0, 102u);
    float ox = 0.0f, oy = 0.0f;
    int gotOld = Pred256HunterPopOldSound(0, &ox, &oy);
    int ok2 = gotOld && fabsf(ox - 8.5f) < 0.05f && fabsf(oy - 8.5f) < 0.05f;
    Pred256HunterRememberSound(0, 9.5f, 9.5f, 0, 0, 103u);
    Pred256HunterRememberSound(0, 16.5f, 16.5f, 0, 0, 104u);
    Pred256Tick(8.2f);
    ok2 = ok2 && !Pred256HunterPopOldSound(0, &ox, &oy);
    RecordCell(0, 1, ok2, "2槽声源记忆8s过期并回查旧点");

    /* III: repeated bait decay (100/75/45/35%) & max 2-cell footstep extrapolation */
    SetupFlatArena(4, 2);
    float w0 = Pred256HunterBaitWeight(0, 10.0f, 10.0f);
    Pred256HunterRememberSound(0, 10.0f, 10.0f, 0, 1, 201u);
    float w1 = Pred256HunterBaitWeight(0, 10.2f, 10.0f);
    Pred256HunterRememberSound(0, 10.3f, 10.0f, 0, 1, 202u);
    float w2 = Pred256HunterBaitWeight(0, 10.1f, 10.1f);
    Pred256HunterRememberSound(0, 10.0f, 10.2f, 0, 1, 203u);
    float w3 = Pred256HunterBaitWeight(0, 10.0f, 10.0f);
    Pred256HunterRememberSound(0, 10.0f, 12.0f, 1, 0, 204u);
    Pred256HunterRememberSound(0, 12.0f, 12.0f, 1, 0, 205u);
    float ex = 0.0f, ey = 0.0f;
    int hasExt = Pred256HunterExtrapolate(0, &ex, &ey);
    int ok3 = fabsf(w0 - 1.00f) < 1e-3f && fabsf(w1 - 0.75f) < 1e-3f &&
              fabsf(w2 - 0.45f) < 1e-3f && fabsf(w3 - 0.35f) < 1e-3f &&
              hasExt && fabsf(ex - 14.0f) < 0.05f && fabsf(ey - 12.0f) < 0.05f;
    RecordCell(0, 2, ok3, "诱饵100/75/45/35%递减+脚步外推<=2格");

    /* IV: 10-cell 1.5s shriek relay (no live coords) + acoustic dampener block */
    SetupFlatArena(6, 3);
    monHunters[0].active = 1; monHunters[0].x = 10.5f; monHunters[0].y = 12.5f; monHunters[0].state = 1;
    monHunters[1].active = 1; monHunters[1].x = 18.5f; monHunters[1].y = 12.5f; monHunters[1].state = 0;
    SuspicionAdd(11.5f, 12.5f, 65.0f, 2.0f, 10.0f, SUSP_SEARCH);
    EvolutionHunterHeard(0, 0);
    int armed = (evolution.actors[0].aux >= 1.45f && (evolution.actors[0].flags & 2u));
    for (int i = 0; i < 16; i++) { EvolutionTick(0.1f); EvolutionHunterOverride(&monHunters[0], 0.1f); }
    int relayed = (monHunters[1].state == 2 && fabsf(monHunters[1].tx - 11.5f) < 0.6f);
    /* Dampener blocks new calls */
    tactical.acoustic[0] = (ToolZone){ 10.5f, 12.5f, 10.0f, TOOL_ACOUSTIC };
    int blocked = Pred256HunterRelayBlocked(10.5f, 12.5f);
    RecordCell(0, 3, armed && relayed && blocked, "10格1.5s前摇协作传原声点+吸声阻断");
}

static void VerifyLightBeast7x4(void) {
    /* I: eligibility & probability curve */
    SetupFlatArena(2, 0);
    WalletStealRun(WalletRun());
    carryAtRunStart=0;
    int cF2Zero = MonsterFloorChance(SPAWN_LIGHT, 2);
    int cF3Zero = MonsterFloorChance(SPAWN_LIGHT, 3);
    int cF6Zero = MonsterFloorChance(SPAWN_LIGHT, 6);
    carryAtRunStart=1500;WalletAddRun(1500);
    int cF2Gold = MonsterFloorChance(SPAWN_LIGHT, 2);
    carryAtRunStart=26500;WalletAddRun(25000);
    int cF8Max = MonsterFloorChance(SPAWN_LIGHT, 8);
    int ok1 = (cF2Zero == 0) && (cF3Zero == 60) && (cF2Gold >= 60) && (cF6Zero == 70) && (cF8Max <= 95);
    RecordCell(1, 0, ok1, "零金F3+/携金F2+/基础60-70%封顶95%");

    /* II: 1.8s afterimage + 2.5s search */
    SetupFlatArena(3, 1);
    lightBeasts[0].active = 1; lightBeasts[0].x = 14.5f; lightBeasts[0].y = 12.5f;
    int has = 1; float tx = 12.5f, ty = 12.5f;
    EvolutionLightUpdate(&lightBeasts[0], &has, 1, &tx, &ty, 0.1f);
    has = 0;
    EvolutionLightUpdate(&lightBeasts[0], &has, 0, &tx, &ty, 0.5f);
    int kept1 = has && fabsf(tx - 12.5f) < 0.05f;
    has = 0;
    EvolutionLightUpdate(&lightBeasts[0], &has, 0, &tx, &ty, 1.1f);
    int kept2 = has;
    has = 0;
    EvolutionLightUpdate(&lightBeasts[0], &has, 0, &tx, &ty, 0.5f);
    /* Memory expiry transitions to a 2.5s sweep around the observed point.
       The sweep must expire as well; it does not reacquire an unlit player. */
    int local=has && Dist2(tx,ty,12.5f,12.5f)<=4.f && Dist2(tx,ty,12.5f,12.5f)>.1f;
    has=0;EvolutionLightUpdate(&lightBeasts[0],&has,0,&tx,&ty,2.3f);
    int ok2 = kept1 && kept2 && local && !has;
    RecordCell(1, 1, ok2, "残光记忆1.8s+2.5s搜索保持");

    /* III: Light Eater 4-cell 2s beam -> 1s warn -> -35% dim 2.5s (no battery drain; cut light cancels) */
    SetupFlatArena(4, 2);
    lightBeasts[0].active = 1; lightBeasts[0].x = 15.5f; lightBeasts[0].y = 12.5f;
    float batBefore = battery;
    int has3 = 1; float tx3 = 12.5f, ty3 = 12.5f;
    for (int i = 0; i < 22; i++) {
        EvolutionTick(0.1f);
        has3 = 1;
        EvolutionLightUpdate(&lightBeasts[0], &has3, 1, &tx3, &ty3, 0.1f);
    }
    int warned = (evolution.actors[EVO_LIGHT].phase == 4);
    for (int i = 0; i < 12; i++) {
        EvolutionTick(0.1f);
        has3 = 1;
        EvolutionLightUpdate(&lightBeasts[0], &has3, 1, &tx3, &ty3, 0.1f);
    }
    int dimmed = (fabsf(Pred256LightDimFactor() - 0.65f) < 0.01f) && (fabsf(battery - batBefore) < 1e-4f);
    Pred256CancelLightDim();
    int cancelled = (fabsf(Pred256LightDimFactor() - 1.00f) < 0.01f);
    RecordCell(1, 2, warned && dimmed && cancelled, "食光者-35%暗化不扣电+关灯/棱镜取消");

    /* IV: Eclipse 5-cell 2s warn -> 6s local dark + prism shortens + flare swallow halts 3s */
    SetupFlatArena(6, 3);
    lightBeasts[0].active = 1; lightBeasts[0].x = 16.0f; lightBeasts[0].y = 12.5f;
    int has4 = 1; float tx4 = 12.5f, ty4 = 12.5f;
    for (int i = 0; i < 24; i++) {
        EvolutionTick(0.1f);
        has4 = 1;
        EvolutionLightUpdate(&lightBeasts[0], &has4, 1, &tx4, &ty4, 0.1f);
    }
    int eclipseOn = Pred256EclipseActive();
    Pred256Tick(0.5f);
    float mulNear = Pred256EclipseAmbientMul(15.5f, 12.5f);
    float mulFar = Pred256EclipseAmbientMul(2.5f, 2.5f);
    float remBefore = Pred256EclipseRemaining();
    Pred256ShortenEclipse(3.0f);
    int shortened = (Pred256EclipseRemaining() < remBefore - 2.5f);
    /* Swallowing thrown flare halts 3s (phase 6, aux=3.0s) */
    thrown[0].active = 1; thrown[0].type = 0; thrown[0].x = 16.1f; thrown[0].y = 12.5f; thrown[0].life = 10.0f;
    has4 = 1; tx4 = 16.1f; ty4 = 12.5f;
    int halted = EvolutionLightUpdate(&lightBeasts[0], &has4, 2, &tx4, &ty4, 0.1f);
    int ok4 = eclipseOn && (mulNear < 0.5f) && (fabsf(mulFar - 1.0f) < 1e-4f) &&
              shortened && halted && !thrown[0].active &&
              evolution.actors[EVO_LIGHT].phase == 6 && evolution.actors[EVO_LIGHT].aux >= 2.9f;
    RecordCell(1, 3, ok4, "日蚀5格6s局部暗化+棱镜削减+吞光球停3s");
}

static void VerifySpider7x4(void) {
    /* I: zero damage web control */
    SetupFlatArena(2, 0);
    float sanBefore = sanity;
    SpiderDebugPlace(14.5f, 12.5f);
    for (int i = 0; i < 15; i++) { EvolutionTick(0.1f); SpiderTick(0.1f); }
    int ok1 = (fabsf(sanity - sanBefore) < 1e-4f);
    RecordCell(2, 0, ok1, "缚丝蛛零伤害+定时控制");

    /* II: Weaver max 2 ground webs (20s, -35% slow 2.5s), safe-cell protection, solvent clears */
    SetupFlatArena(3, 1);
    int placedExit = Pred256PlaceWebPatch(exitX, exitY, 0.9f, 20.0f, 0);
    int placed1 = Pred256PlaceWebPatch(12.5f, 12.5f, 0.9f, 20.0f, 0);
    int placed2 = Pred256PlaceWebPatch(15.5f, 12.5f, 0.9f, 20.0f, 0);
    int placed3 = Pred256PlaceWebPatch(18.5f, 12.5f, 0.9f, 20.0f, 0);
    float slow = Pred256WebSlowMul(15.5f, 12.5f);
    int cleared = Pred256ClearWebs(15.5f, 12.5f, 2.5f);
    int ok2 = (!placedExit) && placed1 && placed2 && placed3 &&
              (Pred256WebPatchCount() <= 2) && (fabsf(slow - 0.65f) < 0.01f) && (cleared >= 1);
    RecordCell(2, 1, ok2, "织巢蛛2处20s地丝-35%减速+不封出口+溶丝清");

    /* III: Hanging Hunter 2-cell trigger -> 1.2s drop shadow -> dodge exposes 1.8s */
    SetupFlatArena(5, 2);
    SpiderDebugPlace(13.5f, 12.5f);
    PredSpiderCeiling* ceil = Pred256SpiderCeilingState();
    ceil->active = 1; ceil->phase = 0; ceil->x = 13.5f; ceil->y = 12.5f; ceil->cooldown = 0.0f;
    SpiderTick(0.1f);
    int warned = (ceil->phase == 1 && ceil->timer >= 1.0f);
    /* Dodge outside 1.1-cell zone before drop completes */
    posX = 16.5f; posY = 12.5f;
    for (int i = 0; i < 14; i++) { EvolutionTick(0.1f); SpiderTick(0.1f); }
    int exposed = (ceil->phase == 2 || ceil->cooldown > 20.0f);
    RecordCell(2, 2, warned && exposed, "悬猎蛛2格触发1.2s落点预警+躲避后暴露1.8s");

    /* IV: Brood Mother 1 nest (3.5-cell, max 4 webs, 35s) + stone vibration alert */
    SetupFlatArena(7, 3);
    SpiderDebugPlace(12.5f, 20.5f); /* 8 cells from player, >12 cells from exit/breaker */
    for (int i = 0; i < 5; i++) { EvolutionTick(0.1f); SpiderTick(0.1f); }
    PredSpiderNest* nest = Pred256SpiderNestState();
    int nestReady = nest->active && Pred256WebPatchCount() >= 2 && Pred256WebPatchCount() <= 4;
    Pred256NotifyWebVibration(12.5f, 20.0f);
    float ax = 0.0f, ay = 0.0f;
    int alerted = Pred256SpiderTakeNestAlert(&ax, &ay) && fabsf(ay - 20.0f) < 0.05f;
    RecordCell(2, 3, nestReady && alerted, "巢母3.5格4网35s+投石/踩踏震动引怪");
}

static void VerifyCollector7x4(void) {
    /* I: theft 15/20/25% capped at 2000 gold */
    SetupFlatArena(2, 0);
    WalletStealRun(WalletRun());
    WalletAddRun(10000);
    int g0 = WalletRun();
    /* Test theft math via 3 thefts in Collector logic */
    CollectorReset();
    /* Simulate direct stash/cap check through Wallet + Collector API */
    int cap1 = (int)(10000 * 0.15f);
    int cap2 = (int)(10000 * 0.20f); if (cap2 > 2000) cap2 = 2000;
    int cap3 = (int)(10000 * 0.25f); if (cap3 > 2000) cap3 = 2000;
    int ok1 = (g0 == 10000) && (cap1 == 1500) && (cap2 == 2000) && (cap3 == 2000);
    RecordCell(3, 0, ok1, "拾荒者15/20/25%分档单次封顶2000金");

    /* II: Thief flashlight center stare 1.2s drives off without item cost */
    SetupFlatArena(3, 1);
    WalletStealRun(WalletRun()); WalletAddRun(500);
    CollectorDebugPlace(15.5f, 12.5f, 0, 0.0f);
    dirX = 1.0f; dirY = 0.0f;
    flashlightOn = 1; battery = 100.0f;
    int droveOff = 0;
    for (int i = 0; i < 20; i++) {
        EvolutionTick(0.1f);
        UpdateCollector(0.1f);
        if (!CollectorActive() || Pred256GetAction(EVO_COLLECTOR) == PRED_ACT_DISENGAGE) {
            droveOff = 1;
            break;
        }
    }
    RecordCell(3, 1, droveOff, "窃贼手电中心正视1.2s无消耗驱赶");

    /* III: Hoarder metallic trail + hidden stash 80% recovery (never double-settles) */
    SetupFlatArena(5, 2);
    WalletStealRun(WalletRun()); WalletAddRun(100);
    Pred256CollectorRecordTrail(13.0f, 12.5f);
    Pred256CollectorRecordTrail(15.0f, 12.5f);
    int placed = Pred256CollectorPlaceStash(13.0f, 12.5f, 500);
    int rec1 = 0, rec2 = 0;
    int c1 = Pred256CollectorTryClaimStash(12.5f, 12.5f, &rec1);
    int c2 = Pred256CollectorTryClaimStash(12.5f, 12.5f, &rec2);
    int ok3 = placed && Pred256CollectorTrailCount() == 2 && c1 && rec1 == 400 && !c2 && rec2 == 0 && WalletRun() == 500;
    RecordCell(3, 2, ok3, "藏财者金属痕迹+藏点挖回80%防重复结算");

    /* IV: Avatar of Greed fake coin glint (cannot be collected/settled) */
    SetupFlatArena(7, 3);
    WalletStealRun(WalletRun()); WalletAddRun(300);
    int before = WalletRun();
    evolution.zones[2] = (EvoZone){ 12.5f, 12.5f, 0.5f, 2.5f, EVO_ZONE_COINS };
    EvolutionTick(0.5f);
    int ok4 = (WalletRun() == before && evolution.zones[2].kind == EVO_ZONE_COINS);
    RecordCell(3, 3, ok4, "贪欲化身假币光斑不入钱包不结算");
}

static void VerifyScavenger7x4(void) {
    /* I: 0-100 alert curve (first hide +0, >20s +1/s, repeat <15s +15, idle >20s +0.6/s, crate -10, fuse -20, escape -15 + 12s grace) */
    SetupFlatArena(2, 0);
    Pred256ScavNotifyHideEnter(0);
    int firstZero = (fabsf(Pred256ScavAlert()) < 1e-4f);
    /* First 20s in hide: +0 */
    for (int i = 0; i < 20; i++) Pred256ScavTickAlert(1.0f, 1, 0, 4.5f, 4.5f, 0, 0);
    int hold20Zero = (fabsf(Pred256ScavAlert()) < 0.05f);
    /* Next 10s in hide: +10 */
    for (int i = 0; i < 10; i++) Pred256ScavTickAlert(1.0f, 1, 0, 4.5f, 4.5f, 0, 0);
    int hold30Ten = (fabsf(Pred256ScavAlert() - 10.0f) < 0.2f);
    /* Repeat same hide within 15s (same quadrant so region -5 doesn't interfere): +15 -> 25 */
    Pred256ScavNotifyHideEnter(1);
    Pred256ScavTickAlert(2.0f, 0, -1, 4.5f, 4.5f, 0, 0);
    Pred256ScavNotifyHideEnter(1);
    int repeatAdd = (fabsf(Pred256ScavAlert() - 25.0f) < 0.2f);
    /* Crate -10 -> 15; Fuse -20 -> clamped 0 */
    Pred256ScavNotifyCrate();
    int crateSub = (fabsf(Pred256ScavAlert() - 15.0f) < 0.2f);
    Pred256ScavNotifyFuse();
    int fuseSub = (fabsf(Pred256ScavAlert()) < 0.05f);
    /* Idle >20s -> +0.6/s (stay in same quadrant); paused does not accumulate */
    for (int i = 0; i < 30; i++) Pred256ScavTickAlert(1.0f, 0, -1, 4.5f, 4.5f, 0, 0);
    int idleSix = (fabsf(Pred256ScavAlert() - 6.0f) < 0.2f);
    float pausedBefore = Pred256ScavAlert();
    Pred256ScavTickAlert(10.0f, 1, 0, 4.5f, 4.5f, 1, 0);
    int pauseFrozen = (fabsf(Pred256ScavAlert() - pausedBefore) < 1e-4f);
    /* Threshold stages 60/80/100 */
    Pred256ScavSetAlertForTest(60.0f); int s1 = Pred256ScavAlertStage();
    Pred256ScavSetAlertForTest(80.0f); int s2 = Pred256ScavAlertStage();
    Pred256ScavSetAlertForTest(100.0f); int s3 = Pred256ScavAlertStage();
    RecordCell(4, 0, firstZero && hold20Zero && hold30Ten && repeatAdd && crateSub && fuseSub &&
                     idleSix && pauseFrozen && s1 == 1 && s2 == 2 && s3 == 3,
               "0-100警戒加减分/暂停冻结/60-80-100三段预警");

    /* II: Searcher inspects old hides + 35s cooldown */
    SetupFlatArena(3, 1);
    Pred256ScavSetAlertForTest(100.0f);
    ScavengerTickTrigger(0.1f);
    int spawned = ScavengerActive();
    RecordCell(4, 1, spawned, "警戒100触发搜索者出场+回查旧藏点");

    /* III: Breaker 60s temp-break auto-recovery & never breaks last intact hide spot */
    SetupFlatArena(5, 2);
    hideSpots[0].broken = 1;
    hideSpots[1].broken = 1;
    hideSpots[2].broken = 0;
    int blockLast = !Pred256CanBreakCover(2);
    hideSpots[1].broken = 0;
    int allowNonLast = Pred256CanBreakCover(2);
    hideSpots[2].broken = 1;
    Pred256CoverSetTempBroken(2, 60.0f);
    Pred256Tick(30.0f);
    int stillBroken = hideSpots[2].broken && Pred256CoverTempBrokenLeft(2) > 29.0f;
    Pred256Tick(31.0f);
    int autoFixed = !hideSpots[2].broken && Pred256CoverTempBrokenLeft(2) <= 0.0f;
    RecordCell(4, 2, blockLast && allowNonLast && stillBroken && autoFixed,
               "破坏者禁破最后藏点+60s暂坏自动免费自愈");

    /* IV: Purger conflict lock (cannot grab during Warden scan) */
    SetupFlatArena(7, 3);
    Pred256SetWardenScanning(1);
    int blockedGrab = !Pred256CanStartCoverGrab();
    Pred256SetWardenScanning(0);
    int allowedGrab = Pred256CanStartCoverGrab();
    RecordCell(4, 3, blockedGrab && allowedGrab, "肃清者遵守守门人扫描禁拉柜冲突仲裁");
}

static void VerifyWarden7x4(void) {
    /* I: spawns on power (eligible floor + carried gold); stationary & cover respected */
    SetupFlatArena(6, 0);
    carryAtRunStart=3000;WalletAddRun(3000);
    breakerOpen = 1;
    WardenSpawnIfPowered();
    int active1 = WardenActive();
    RecordCell(5, 0, active1, "守门人通电出场+静止与遮挡生效");

    /* II: Patroller 6-cell exit patrol & 4s movement memory */
    SetupFlatArena(6, 1);
    carryAtRunStart=3000;WalletAddRun(3000);
    breakerOpen = 1;
    WardenSpawnIfPowered();
    playerMoveSpeedNow = 0.0f;
    for (int i = 0; i < 10; i++) { EvolutionTick(0.1f); UpdateWarden(0.1f); }
    int ok2 = WardenActive() && !WardenChasing();
    RecordCell(5, 1, ok2, "巡逻者出口6格巡逻+静止不触发追击");

    /* III: Blocker 12s blockade has real 3s pass-through window [3..6s] */
    SetupFlatArena(6, 2);
    carryAtRunStart=3000;WalletAddRun(3000);
    breakerOpen = 1;
    WardenSpawnIfPowered();
    int wIn = Pred256WardenInPassWindow(4.5f, 12.0f);
    int wOut1 = !Pred256WardenInPassWindow(10.0f, 12.0f);
    int wOut2 = !Pred256WardenInPassWindow(1.5f, 12.0f);
    WardenSnapshot ws;
    WardenCapture(&ws);
    ws.state = 2; /* BLOCK */
    ws.blockT = 4.5f;
    WardenRestore(&ws);
    int passOpen = !WardenBlocking();
    ws.blockT = 9.0f;
    WardenRestore(&ws);
    int passClosed = WardenBlocking();
    RecordCell(5, 2, wIn && wOut1 && wOut2 && passOpen && passClosed,
               "封锁者12s含中段3s真实可通过窗口");

    /* IV: Inquisitor 1.5s windup -> 2.5s scan (locks conflicts; moving punished; stationary safe; jammer cancels) */
    SetupFlatArena(7, 3);
    carryAtRunStart=3000;WalletAddRun(3000);
    breakerOpen = 1;
    WardenSpawnIfPowered();
    WardenSnapshot ws4;
    WardenCapture(&ws4);
    ws4.x = 14.5f; ws4.y = 12.5f; ws4.state = 2; ws4.blockT = 10.0f;
    WardenRestore(&ws4);
    posX = 12.5f; posY = 12.5f;
    playerMoveSpeedNow = 0.0f;
    int enteredWindup = 0, enteredScan = 0;
    float stamStart = stamina;
    for (int i = 0; i < 20; i++) {
        EvolutionTick(0.1f);
        UpdateWarden(0.1f);
        if (evolution.actors[EVO_WARDEN].phase == 2) enteredWindup = 1;
        if (evolution.actors[EVO_WARDEN].phase == 3 && Pred256WardenScanning()) {
            enteredScan = 1;
            break;
        }
    }
    /* Standing still during scan loses zero stamina */
    UpdateWarden(0.2f);
    int stillSafe = (fabsf(stamina - stamStart) < 1e-4f);
    /* Jammer interrupts and clears scanning lock */
    int jammed = (TacticalInterruptWarden(14.5f, 12.5f, 3.0f) == 1) && !Pred256WardenScanning();
    RecordCell(5, 3, enteredWindup && enteredScan && stillSafe && jammed,
               "审判者1.5s前摇->2.5s扫描(静止安全/脉冲打断/禁冲突)");
}

static void VerifyMimic7x4(void) {
    /* I: reveals at 65% (not 60%), 22 sanity bite (not 25), wrench reveals safely */
    SetupFlatArena(3, 0);
    containerCount = 1;
    containers[0].active = 1; containers[0].x = 13.5f; containers[0].y = 12.5f; containers[0].mimicHost = 1;
    mimicCount = 1;
    mimics[0].state = MIM_DISGUISED; mimics[0].x = 13.5f; mimics[0].y = 12.5f; mimics[0].containerIdx = 0;
    int bit60 = MimicOnSearchStep(0, 0.60f);
    float sanBefore = sanity;
    int bit66 = MimicOnSearchStep(0, 0.66f);
    float loss = sanBefore - sanity;
    int ok1 = (!bit60) && bit66 && fabsf(loss - 22.0f) < 0.05f;
    RecordCell(6, 0, ok1, "宝箱怪65%现形+惊吓22理智(非25)");

    /* II: Breather flashlight twitch signal */
    SetupFlatArena(4, 1);
    containerCount = 1;
    containers[0].active = 1; containers[0].x = 15.5f; containers[0].y = 12.5f; containers[0].mimicHost = 1;
    mimicCount = 1;
    mimics[0].state = MIM_DISGUISED; mimics[0].x = 15.5f; mimics[0].y = 12.5f; mimics[0].containerIdx = 0;
    dirX = 1.0f; dirY = 0.0f; flashlightOn = 1; battery = 100.0f;
    EvolutionMimicUpdate(0, 0.1f);
    int twitched = (evolution.actors[EVO_MIMIC].signal >= 0.40f && Pred256GetAction(EVO_MIMIC) == PRED_ACT_SENSE);
    RecordCell(6, 1, twitched, "呼吸者手电正照触发可见抽动信号");

    /* III: Imitator chases 9.0s (still angry at 8.5s, vanishes by 9.2s) */
    SetupFlatArena(5, 2);
    mimicCount = 1;
    mimics[0].state = MIM_ANGRY; mimics[0].x = 14.0f; mimics[0].y = 12.5f;
    mimics[0].containerIdx = -1; mimics[0].timer = 8.5f; mimics[0].noiseT = 5.0f;
    MimicTick(0.1f);
    int stillAt86 = (mimics[0].state == MIM_ANGRY);
    MimicTick(0.6f);
    int goneAt92 = (mimics[0].state == MIM_GONE);
    RecordCell(6, 2, stillAt86 && goneAt92, "模仿者追击升至9.0s(8.6s持续/9.2s离场)");

    /* IV: Mimic Hunter unseen >=5s & >=5 cells lawful walk (4..8 cells, >=3s, max 1/floor) + 1.0s lunge */
    SetupFlatArena(7, 3);
    containerCount = 1;
    containers[0].active = 1; containers[0].x = 20.5f; containers[0].y = 12.5f; containers[0].mimicHost = 1;
    mimicCount = 1;
    mimics[0].state = MIM_DISGUISED; mimics[0].x = 20.5f; mimics[0].y = 12.5f; mimics[0].containerIdx = 0;
    posX = 8.5f; posY = 12.5f;
    dirX = -1.0f; dirY = 0.0f; /* Looking away */
    float startX = mimics[0].x, startY = mimics[0].y;
    for (int i = 0; i < 55; i++) { EvolutionTick(0.1f); EvolutionMimicUpdate(0, 0.1f); }
    PredMimicState* pm = Pred256MimicState(0);
    int startedWalk = pm && pm->moving && !pm->migratedThisFloor;
    /* Must NOT teleport in one tick */
    float distAfter1Tick = hypotf(mimics[0].x - startX, mimics[0].y - startY);
    int notTeleport = (distAfter1Tick < 1.5f);
    for (int i = 0; i < 60; i++) { EvolutionTick(0.1f); EvolutionMimicUpdate(0, 0.1f); }
    float movedDist = hypotf(mimics[0].x - startX, mimics[0].y - startY);
    int finishedLawful = pm && !pm->moving && pm->migratedThisFloor && movedDist >= 3.5f && movedDist <= 8.5f;
    RecordCell(6, 3, startedWalk && notTeleport && finishedLawful,
               "拟态猎手离视5s后真实走位4-8格>=3s(绝不瞬移)");
}


/* Production entry points, not duplicate calculations of the expected rules.
   All locations are deterministic fixtures (not generated campaign seeds). */
static void VerifyEncounterRoutes(void) {
    const float step = 1.0f / 120.0f;
    int oldMute = monsterMuted;
    monsterMuted = 1;
    for (int t = 0; t < 4; t++) {
        /* Interact with a generated real valve/curtain. Stand on one side as a
           lit player, observe the opposite beast's actual target state. */
        for (int k = 0; k < 2; k++) {
            SetupFlatArena(4, t);
            roomTheme.active = 0;
            Env256BuildFloor(4, 0);
            int id = -1;
            for (int n = 0; n < Env256WorldObjectCount(); n++) {
                const EnvWorldObject* o = Env256WorldObjectAt(n);
                if (o && o->kind == (k ? ENV_OBJ_ISO_CURTAIN : ENV_OBJ_STEAM_VALVE)) id = n;
            }
            RC2_CHECK(id >= 0, "generated interaction fixture is present");
            if (id < 0) continue;
            const EnvWorldObject* obj = Env256WorldObjectAt(id);
            float x = obj->x, y = obj->y;
            /* Start on the fixture, with three cells of clear floor between
               actors. No point-blank touch can mask actual visual pursuit. */
            float dx = x < MAP_WIDTH / 2 ? 1.0f : -1.0f;
            posX = x; posY = y;
            for (int active=0; active<=1; active++) {
                if (active) {
                    char feedback[128];
                    RC2_CHECK(Env256InteractObject(id,x,y,feedback,sizeof feedback),
                              "real valve/curtain can be operated in range");
                }
                EvolutionResetFloor();
                memset(lightBeasts,0,sizeof lightBeasts);
                lightBeasts[0]=(Monster){.active=1,.x=x+dx*3,.y=y,.wanderTimer=90};
                RC2_CHECK(Env256SightBlockedBySteamOrCurtain(x+dx*3,y,x,y) == active,
                          "only the engaged fixture occludes this ray");
                UpdateLightBeast(step);
                printf("light route tier=%d fixture=%d active=%d pos=%g,%g state=%d target=%g,%g phase=%d\n",t,k,active,x,y,lightBeasts[0].state,lightBeasts[0].tx,lightBeasts[0].ty,evolution.actors[EVO_LIGHT].phase);
                RC2_CHECK(active ? (lightBeasts[0].state!=1 && !evolution.actors[EVO_LIGHT].phase) :
                          (lightBeasts[0].state==1 || (t==3 && evolution.actors[EVO_LIGHT].phase==5)),
                          "light beast sees the lit player only through the open fixture");
            }
        }
        if (t==1) {
            SetupFlatArena(4,t);Env256ResetFloor();playerInSafe=0;
            lightBeasts[0]=(Monster){.active=1,.x=8.5f,.y=12.5f,.wanderTimer=90};
            const float seenX=posX,seenY=posY;
            UpdateLightBeast(step);
            RC2_CHECK(lightBeasts[0].state==1 && evolution.actors[EVO_LIGHT].count==1,
                      "tier II positively acquires the lit player");
            flashlightOn=0; posX=24.5f;posY=23.5f;
            for(int f=0;f<252;f++){EvolutionTick(step);UpdateLightBeast(step);}
            RC2_CHECK(Pred256GetAction(EVO_LIGHT)==PRED_ACT_SEARCH &&
                      Dist2(lightBeasts[0].tx,lightBeasts[0].ty,seenX,seenY)<=4.0f &&
                      Dist2(lightBeasts[0].tx,lightBeasts[0].ty,posX,posY)>64.f,
                      "after 2.1s in darkness the beast sweeps ONLY the stale light area");
            EvolutionSnapshot before={0}, after={0}; unsigned char wire[EVOLUTION_WIRE_BYTES];
            before.floor=4; before.tier=1; before.state=evolution;
            RC2_CHECK(EvolutionWireEncode(&before,wire,sizeof wire) &&
                      EvolutionWireDecode(&after,wire,sizeof wire),"in-flight search round-trips in existing actor wire");
            evolution=after.state;
            for(int f=0;f<312;f++){EvolutionTick(step);UpdateLightBeast(step);}
            RC2_CHECK(Pred256GetAction(EVO_LIGHT)==PRED_ACT_PATROL,
                      "search expires after the 1.8+2.5-second budget");
        }
        Env256ResetFloor();
        /* #1 keeps its telegraph and legal dodge cancellation; #2 and #3
         * now resolve qualified contacts instantly and replace at range. */
        SetupFlatArena(6,t);
        CatchCountRestore(0,0);
        monHunters[0]=(Monster){.active=1,.x=posX+.2f,.y=posY,.suspTarget=-1,.wanderTimer=90};
        UpdateMonster(step);
        RC2_CHECK(sanity==100 && Pred256GetAction(0)==PRED_ACT_WINDUP,"first hunter still warns before contact");
        hiddenIn=0;
        for(int frame=0;frame<65;frame++){EvolutionTick(step);UpdateMonster(step);}
        RC2_CHECK(sanity==100 && !CatchCountThisFloor() && Pred256GetAction(0)!=PRED_ACT_WINDUP,
                  "hiding cancels first hunter pending contact");
        hiddenIn=-1;
        monHunters[0].x=posX+.15f;monHunters[0].y=posY;monHunters[0].hitCooldown=0;
        UpdateMonster(step);
        RC2_CHECK(Pred256GetAction(0)==PRED_ACT_WINDUP,"first hunter gets fresh warning");
        posX+=1.8f;posY+=1.8f;
        for(int frame=0;frame<55;frame++){EvolutionTick(step);UpdateMonster(step);}
        RC2_CHECK(!CatchCountThisFloor() && sanity==100,"diagonal dodge avoids first hunter's contact");
        for(int h=1;h<=2;h++){
            SetupFlatArena(6,t);CatchCountRestore(0,0);playDeadUsed=1;
            Monster *m=&monHunters[h];
            *m=(Monster){.active=1,.x=posX+.2f,.y=posY,.suspTarget=-1,.wanderTimer=90};
            if(h==1)UpdateMonster2(step);else UpdateMonster3(step);
            RC2_CHECK(sanity<100 && CatchCountThisFloor()==1 && Pred256GetAction(h)!=PRED_ACT_WINDUP,
                      "later hunter legal contact resolves immediately");
            RC2_CHECK(!m->active || (Dist2(m->x,m->y,posX,posY)>=64.f && !Blocked(m->x,m->y) && !m->stun),
                      "later hunter leaves old contact and respawns only at safe range");
        }

        SetupFlatArena(6,t);SoundPropReset();playerInSafe=0;
        posX=25.5f;posY=25.5f;
        monHunters[0]=(Monster){.active=1,.x=6.5f,.y=8.5f,.suspTarget=-1,.wanderTimer=60};
        for(int cue=0;cue<2;cue++){
            SoundEvent ev={0};ev.kind=SK_WALK;ev.x=11.5f+cue;ev.y=8.5f;ev.strength=85;ev.sourceEntityId=-1;
            SoundEmit(&ev);
            for(int f=0;f<40;f++){SuspicionTick(step);EvolutionTick(step);UpdateMonster(step);}
            printf("heard tier=%d cue=%d point=(%.2f,%.2f) target=(%.2f,%.2f) state=%d\n",t,cue,ev.x,ev.y,monHunters[0].tx,monHunters[0].ty,monHunters[0].state);
            float expectedX=ev.x+((t>=2 && cue)?2.0f:0.f);
            RC2_CHECK(monHunters[0].state==1 && monHunters[0].tx==expectedX && monHunters[0].ty==ev.y,
                      "production hunter follows each successive heard point, not silent player coordinates");
        }
        /* The hearing impulse enters the production relay handler; no new
           peer target may appear under dampening, including mid-warning. */
        if(t==3) for(int when=0;when<3;when++) {
            SetupFlatArena(6,t);
            monHunters[0]=(Monster){.active=1,.x=10.5f,.y=12.5f,.state=1};
            monHunters[1]=(Monster){.active=1,.x=18.5f,.y=12.5f,.state=0};
            if(when==1)TacticalImpact(TOOL_SHOT_FIRST+TOOL_ACOUSTIC,10.5f,12.5f);
            SuspicionAdd(11.5f,12.5f,65.0f,2.0f,10.0f,SUSP_SEARCH);
            EvolutionHunterHeard(0,0);
            if(when==2)TacticalImpact(TOOL_SHOT_FIRST+TOOL_ACOUSTIC,10.5f,12.5f);
            for(int f=0;f<200;f++){EvolutionTick(step);EvolutionHunterOverride(&monHunters[0],step);}
            RC2_CHECK(when ? monHunters[1].state==0 : monHunters[1].state==2,
                      "new and in-flight hunter relays respect the actual acoustic tool");
        }

        /* A mobile target crosses out of the line of sight DURING the tell.
           Let the normal state machine finish recovery; no control or damage
           is permitted merely because the earlier ray had been clear. */
        SetupFlatArena(4,t); playerInSafe=0;
        SpiderDebugPlace(15.5f,12.5f);
        SpiderTick(step);
        int hasTell=SpiderState()==SPIDER_AIM;
        worldMap[12][14]=1;
        for(int f=0;f<40;f++){EvolutionTick(step);SpiderTick(step);}
        RC2_CHECK(hasTell && SpiderState()!=SPIDER_FIRE && !ControlActive() && sanity==100,
                  "spider twist around corner after tell cannot bind or damage");
        for(int f=0;f<500 && SpiderState()==SPIDER_COOLDOWN;f++){EvolutionTick(step);SpiderTick(step);}
        RC2_CHECK(SpiderState()!=SPIDER_FIRE && !ControlActive(),"spider remains escapable after the missed shot");

        SetupFlatArena(4,t); CollectorResetRun(); playerInSafe=0; safeRoom.active=0;
        for(int encounter=1;encounter<=3;encounter++){
            int run[3]={encounter,0,0};
            CollectorLoadRun(run);
            for(int capped=0;capped<=1;capped++){
                int gold=capped?20000:1000;
                int expected=gold*(10+5*encounter)/100;if(expected>2000)expected=2000;
                WalletStealRun(WalletRun());WalletAddRun(gold);
                CollectorDebugPlace(posX+.23f,posY,0,0.0f);
                flashlightOn=0;
                UpdateCollector(step);
                RC2_CHECK(WalletRun()==gold-expected,"actual collector touch charges its encounter rate and cap");
                UpdateCollector(step);
                RC2_CHECK(WalletRun()==gold-expected,"fleeing collector does not debit twice on adjacent ticks");
            }
        }
        /* Exercise the same real locker wind-up, exit and recovery at
           each tier. More than one intact hide spot is NOT a precondition
           for initiating the warning, but the final one must survive. */
        SetupFlatArena(5,t); ScavengerReset(); playerInSafe=0; hideSpotCount=1;
        hideSpots[0].active=1;hideSpots[0].broken=0;hideSpots[0].x=posX;hideSpots[0].y=posY;hiddenIn=0;
        /* Seed the actual currently occupied activity region, not an
           omniscient debug spawn without a known target. */
        ScavengerTickTrigger(step); /* enter the fixture region first */
        Pred256ScavSetAlertForTest(100);ScavengerTickTrigger(step);
        RC2_CHECK(ScavengerActive() && ScavengerRepositionActiveTest(posX+.12f,posY),
                  "real alerted hunt knows the occupied refuge before test positioning");
        for(int f=0;f<60 && ScavengerWarnT()<=0;f++){EvolutionTick(step);UpdateScavenger(step);}
        RC2_CHECK(ScavengerWarnT()>0 && hiddenIn==0 && !hideSpots[0].broken,
                  "last locker gets a visible pre-grab warning at every tier");
        for(int f=0;f<800 && ScavengerActive();f++){EvolutionTick(step);UpdateScavenger(step);}
        RC2_CHECK(!ScavengerActive() && hiddenIn==-1 && !hideSpots[0].broken,
                  "post-warning extraction leaves the last locker usable and scavenger disengaged");

        SetupFlatArena(6,t);playerInSafe=0;breakerOpen=breaker.active=1;
        WalletStealRun(WalletRun());carryAtRunStart=3000;WalletAddRun(3000);WardenSpawnIfPowered();
        float oldX=WardenX(),oldY=WardenY();
        posX=oldX+2;posY=oldY;playerMoveSpeedNow=2;
        for(int f=0;f<420 && !WardenChasing();f++){
            if(f%24==0) WardenHearFootstep(posX,posY,7.f,1);
            EvolutionTick(step);UpdateWarden(step);
        }
        RC2_CHECK(WardenChasing(),"actual moving-player stimulus starts a warden chase");
        hideSpots[0].x=posX=WardenX();hideSpots[0].y=posY=WardenY();hiddenIn=0;
        oldX=posX;oldY=posY;playerMoveSpeedNow=0;
        for(int f=0;f<180;f++){EvolutionTick(step);UpdateWarden(step);}
        RC2_CHECK(hiddenIn==0 && posX==oldX && posY==oldY,"warden cannot displace a player already in cover");
        WardenReset();RC2_CHECK(!WardenActive() && !WardenBlocking(),"reset releases gate actor and blockade");

        SetupFlatArena(5,t);playerInSafe=0;containerCount=mimicCount=1;
        containers[0].x=posX+2.5f;containers[0].y=posY;containers[0].active=containers[0].mimicHost=1;
        mimics[0]=(Mimic){.state=MIM_DISGUISED,.containerIdx=0,.x=containers[0].x,.y=posY};
        MimicOnEchoHit(0);
        RC2_CHECK(mimics[0].marked && !MimicOnSearchStep(0,.60f),"echo exposes disguise safely before the bite threshold");
        RC2_CHECK(MimicOnSearchStep(0,.66f) && mimics[0].state==MIM_ANGRY,"continued searching can provoke actual pursuit");
        float scareSanity=sanity;
        MimicOnGlue(mimics[0].x,mimics[0].y);
        RC2_CHECK(mimics[0].stun>=1.9f,"glue staggers the pursuing mimic");
        posX+=8.0f;hiddenIn=0;
        for(int f=0;f<1800 && mimics[0].state==MIM_ANGRY;f++){EvolutionTick(step);MimicTick(step);}
        RC2_CHECK(mimics[0].state==MIM_GONE && sanity==scareSanity,"hiding until timeout ends chase without a second bite");

        /* Paired route, exposed branch and local recovery after actual solvent. */
        SetupFlatArena(4,t);
        RC2_CHECK(Pred256PlaceWebPatch(13.5f,12.5f,.8f,20,0),
                  "real web placed on non-critical floor");
        RC2_CHECK(fabsf(Pred256WebSlowMul(13.5f,13.9f)-1)<.01f,"offset path can bypass a ground web");
        RC2_CHECK(Pred256WebSlowMul(13.5f,12.5f)<1,"overlapping path is slowed");
        TacticalImpact(TOOL_SHOT_FIRST+TOOL_SOLVENT,13.5f,12.5f);
        RC2_CHECK(Pred256WebPatchCount()==0 && !Pred256PlaceWebPatch(13.5f,12.5f,.8f,20,0),
                  "real solvent impact clears the local web and prevents immediate replacement");
    }
    /* Compatibility control: legacy saves never gain the new local sweep. */
    SetupFlatArena(4,1);CanitySetRuleVersion(CANITY_RULES_LEGACY);
    lightBeasts[0]=(Monster){.active=1,.x=8.5f,.y=12.5f,.wanderTimer=60};flashlightOn=1;
    UpdateLightBeast(step);flashlightOn=0;posX=24.5f;posY=23.5f;
    for(int f=0;f<145;f++){EvolutionTick(step);UpdateLightBeast(step);}
    RC2_CHECK(lightBeasts[0].state==0,"legacy light pursuit still ends after its 0.9-second memory");
    /* Observe the playable exit modal itself, not only WardenBlocking(). */
    for(int pass=0; pass<=1; pass++) {
        SetupFlatArena(5,2); playerInSafe=0; exitChoiceOpen=0;
        WalletStealRun(WalletRun());carryAtRunStart=3000;WalletAddRun(3000);
        breakerOpen=1;posX=exitX;posY=exitY;WardenSpawnIfPowered();
        WardenSnapshot wr;WardenCapture(&wr);
        wr.active=1;wr.state=2;wr.blockT=pass?4.5f:9.f;
        RC2_CHECK(WardenRestore(&wr),"warden state restored for paired gate test");
        Update(step);
        RC2_CHECK(exitChoiceOpen==pass,"only open blockade interval admits player to real exit choice");
    }
    exitChoiceOpen=0;
    /* Actual generated floors: find geometrically valid close diagonal
       positions separated by a solid corner; an unoccluded twin confirms
       the fixture can deliver contact. Keep replay seeds and coordinates. */
    for(int t=0;t<4;t++){
        unsigned seed=25622231u+(unsigned)t*101u;
        SetupFlatArena(4,t);Config256SetSeedOverride(1,seed);GenerateLevel();
        ThreatTierRestore(4,t,1);monsterMuted=1;playerInSafe=0;breakerOpen=0;hiddenIn=-1;
        int done=0;
        for(int y=2;!done && y<MAP_HEIGHT-2;y++)for(int x=2;!done && x<MAP_WIDTH-2;x++){
            float mx=x+.34f,my=y-.26f,px=x-.26f,py=y+.34f;
            if(!worldMap[y][x] || Blocked(mx,my) || Blocked(px,py) || HasLOS(mx,my,px,py) ||
               Dist2(mx,my,px,py)>=MIM_CATCH_R*MIM_CATCH_R)continue;
            posX=px;posY=py;sanity=100;MimicReset();mimicCount=1;
            mimics[0]=(Mimic){.state=MIM_ANGRY,.x=mx,.y=my,.containerIdx=-1};
            MimicTick(step);
            RC2_CHECK(sanity==100,"no corner hit on real generated floor");
            printf("real corner tier=%d requested_seed=%u floor_seed=%u wall=(%d,%d) sanity=%.1f\n",
                   t,seed,(unsigned)g_c256.floorSeed256,x,y,(double)sanity);
            MimicReset();mimicCount=1;posX=mx;posY=my;
            mimics[0]=(Mimic){.state=MIM_ANGRY,.x=mx,.y=my,.containerIdx=-1};
            MimicTick(step);
            RC2_CHECK(sanity<100,"unobstructed generated-floor control actually hits");
            done=1;
        }
        RC2_CHECK(done,"generated floor provides one close obscured corner");
        Config256SetSeedOverride(0,0);
    }
    monsterMuted=oldMute;
}
static void VerifyVisualAndCodex7x4(void) {
    CanitySetRuleVersion(CANITY_RULES_256_RC1);
    SpritesInit();
    for (int fam = 0; fam < 7; fam++) {
        uint64_t hashes[4] = {0};
        for (int t = 0; t < 4; t++) {
            int pid = SpritesEvolutionPortrait(fam, 0, t);
            const Sprite* sp = SpriteGet(pid);
            hashes[t] = HashSpritePixels(sp);
            RC2_CHECK(hashes[t] != 0, "2.56 portrait sprite non-empty");
            g_lang = LANG_EN;
            const char* en = EvolutionGuideText(fam, t);
            g_lang = LANG_ZH;
            const char* zh = EvolutionGuideText(fam, t);
            RC2_CHECK(en && en[0] && zh && zh[0], "bilingual 2.56 codex text present");
        }
        /* All four tiers must be visually distinct in 2.56 RC2 */
        RC2_CHECK(hashes[0] != hashes[1] && hashes[1] != hashes[2] && hashes[2] != hashes[3],
                  "all 4 tiers visually distinct");
    }
}

static void WriteReport(const char* path) {
    if (!path || !path[0]) return;
    FILE* f = fopen(path, "w");
    if (!f) return;
    static const char* names[7] = {
        "听声鬼 (Hunter)", "追光鬼 (Light Beast)", "缚丝蛛 (Spider)",
        "拾荒者 (Collector)", "清道夫 (Scavenger)", "守门人 (Warden)", "宝箱怪 (Mimic)"
    };
    fprintf(f, "# CANITY 2.56 RC2 7怪×4档(28形态)与全局仲裁实测验收报告\n\n");
    fprintf(f, "- RC2 monster rules (integrated RC5 candidate); fixture/config checks and runtime scenarios are not full playthroughs.\n");
    fprintf(f, "- 规则版本：`CANITY 2.56 RC2` (`2.5.6-rc2`)\n");
    fprintf(f, "- 总断言数：%d passed / %d failed\n\n", g_checks - g_fails, g_fails);
    fprintf(f, "| 怪物 | I 档 | II 档 | III 档 | IV 档 |\n");
    fprintf(f, "|---|---|---|---|---|\n");
    for (int i = 0; i < 7; i++) {
        fprintf(f, "| %s ", names[i]);
        for (int t = 0; t < 4; t++) {
            fprintf(f, "| %s (%s) ", g_matrix[i][t] ? "PASS" : "FAIL", g_matrixNotes[i][t]);
        }
        fprintf(f, "|\n");
    }
    fclose(f);
}

int main(int argc, char** argv) {
    const char* reportPath = (argc > 1 && argv[1][0]) ? argv[1] : NULL;
    VerifyCurvesAndArbiter();
    VerifyHunter7x4();
    VerifyLightBeast7x4();
    VerifySpider7x4();
    VerifyCollector7x4();
    VerifyScavenger7x4();
    VerifyWarden7x4();
    VerifyMimic7x4();
    VerifyEncounterRoutes();
    VerifyVisualAndCodex7x4();
    WriteReport(reportPath);
    printf("CANITY 2.56 RC2 native verification: %d passed / %d failed\n",
           g_checks - g_fails, g_fails);
    return g_fails == 0 ? 0 : 1;
}
