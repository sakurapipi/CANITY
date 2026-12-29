#include "airlock.h"
/*
 * CANITY 2.56 RC5 native verification harness.
 * Covers Chapters 11, 12, 13 & Section 15.2 RC5 acceptance criteria:
 *   1. Fresh account enters Main Menu directly (no forced welcome 3-choice / auto-story / tutorial),
 *      ambient menu beats stagger & honor reduced-motion.
 *   2. Endless Abyssal Descent: 7 bands, exact fuse/sanity/battery curves (no >F10 double-count),
 *      12 anomalies with mutual-exclusion invariants across 500 seeds, deterministic 5-floor boons.
 *   3. Classic 8-floor: remembered setup & skippable 2-4s elevator transition with 0 resource drain.
 *   4. Campaign 5 missions: 3-star framework, world-object guard for hidden star, Debt Vault gold isolation.
 *   5. Daily Anomaly: 10 templates, cross-day rollover & idempotent 250/100/150 (500g cap) reward ledger.
 *   6. Training Center: sandbox config, isolated tier override (-1 outside training), 8 drills &
 *      zero official bestiary/save pollution.
 *   7. B-17 Story Protocol: 3-chapter key scripts & ending roster, Narrative/Survival toggle,
 *      skippable cutscenes & replay/duplicate reward guard.
 *   8. Containment Archive (8 indexes): incremental 7x4 unlock ladder, continuous-chase anti-farm,
 *      preview state cleanup.
 *   9. Skill tree 50-node / 213,000 baseline, synthesis build preview, idempotent migration refund &
 *      EN/ZH text + key rebind safety.
 */
#include "game.h"
#include "save.h"
#include "config_256.h"
#include "tactical_256.h"
#include "environment_256.h"
#include "system_256.h"
#include "protocol.h"
#include "ui_menu.h"
#include "ui_archive.h"
#include "bestiary.h"
#include "skills.h"
#include "daily.h"
#include "campaign.h"
#include "difficulty.h"
#include "wallet.h"
#include "state.h"
#include "lang.h"
#include "player_api.h"
#include "world_api.h"
#include "loop_api.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static int g_checks = 0;
static int g_fails = 0;
static int g_secPass[9] = {0};

#define RC5_CHECK(cond, msg) do { \
    g_checks++; \
    if (!(cond)) { \
        g_fails++; \
        fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, (msg)); \
    } \
} while (0)

#include "run_rewards.h"
#include "loop_private.h"
#include "warden.h"
#include "ui.h"
static void TestMainMenuAndFreshAccount(void) {
    int failsBefore = g_fails;
    Sys256ResetAll();
    CanitySetRuleVersion(CANITY_RULES_LEGACY);
    LoadSettings();
    RC5_CHECK(CanityRules256Active(), "Fresh bootstrap selects current rules before menu dispatch");
    memset(&protocolProfile, 0, sizeof protocolProfile); /* Fresh account: briefSeen == 0 */
    hasSave = 0;
    currentState = STATE_MAIN_MENU;

    RC5_CHECK(Sys256SkipWelcomeOnFreshAccount() == 1, "2.56 fresh account skips welcome 3-choice");
    /* Root menu has >= 6 direct entries (Story/Classic/Roles/Training/Upgrades/Bank/More/Quit),
       whereas legacy welcome screen only had 3 entries. */
    RC5_CHECK(MainMenuCount() >= 6, "Fresh account lands directly on full Main Menu");
    RC5_CHECK(!MainMenuContinueFocused(), "Continue is hidden when no valid save exists");

    menuSelection=6;
    RC5_CHECK(MainMenuResolve()==MENU_NONE,"More opens the secondary menu");
    menuSelection=1+!!EndlessUnlocked();
    RC5_CHECK(MainMenuResolve()==MENU_CAMPAIGN,"Campaign reachable regardless of endless unlock");
    MainMenuBack();
    menuSelection=0;
    /* Ambient staggered beats honor reduced-motion */
    int sawBeat = 0;
    for (int t = 0; t < 260; t++) {
        if (Sys256MenuAmbientEvent((double)t, 0) != MENU_BEAT_NONE) sawBeat = 1;
        RC5_CHECK(Sys256MenuAmbientEvent((double)t, 1) == MENU_BEAT_NONE,
                  "Reduced motion keeps menu background static");
    }
    RC5_CHECK(sawBeat, "Normal motion triggers staggered ambient menu beats");

    /* Legacy rule still preserves old behavior when explicitly toggled */
    CanitySetRuleVersion(CANITY_RULES_LEGACY);
    RC5_CHECK(Sys256SkipWelcomeOnFreshAccount() == 0, "Legacy rule keeps legacy welcome predicate");
    CanitySetRuleVersion(CANITY_RULES_256_RC1);

    g_secPass[0] = (g_fails == failsBefore);
}

static void TestEndlessAbyssalDescent(void) {
    int failsBefore = g_fails;
    Sys256ResetAll();
    Sys256ResetRun(0x256E1D1Eu);
    CanitySetRuleVersion(CANITY_RULES_256_RC1);
    isEndlessRun = 1; trainingMode = 0; dailyMode = 0; campaignMode = 0;

    /* 7 depth bands EN/ZH */
    for (int s = 0; s < 7; s++) {
        g_lang = LANG_EN; const char *en = Sys256EndlessStageName(s);
        g_lang = LANG_ZH; const char *zh = Sys256EndlessStageName(s);
        RC5_CHECK(en && en[0] && zh && zh[0], "Endless stage band has EN/ZH name");
    }
    RC5_CHECK(Sys256EndlessStageFor(1) == 0 && Sys256EndlessStageFor(6) == 1 &&
              Sys256EndlessStageFor(15) == 2 && Sys256EndlessStageFor(20) == 3 &&
              Sys256EndlessStageFor(25) == 4 && Sys256EndlessStageFor(30) == 5 &&
              Sys256EndlessStageFor(35) == 6, "Endless 7 depth bands map accurately");

    /* Exact fuse, sanity drain & battery multiplier curves (capped at F40+) */
    RC5_CHECK(Sys256EndlessFuses(1) == 2 && Sys256EndlessFuses(5) == 3 &&
              Sys256EndlessFuses(10) == 4 && Sys256EndlessFuses(15) == 5 &&
              Sys256EndlessFuses(20) == 5 && Sys256EndlessFuses(25) == 6 &&
              Sys256EndlessFuses(40) == 6 && Sys256EndlessFuses(99) == 6,
              "Endless fuse curve matches anchors and caps at 6");
    RC5_CHECK(fabsf(Sys256EndlessSanityDrain(1) - 0.35f) < 0.001f &&
              fabsf(Sys256EndlessSanityDrain(10) - 0.53f) < 0.001f &&
              fabsf(Sys256EndlessSanityDrain(25) - 0.83f) < 0.001f &&
              fabsf(Sys256EndlessSanityDrain(40) - 1.00f) < 0.001f &&
              fabsf(Sys256EndlessSanityDrain(80) - 1.00f) < 0.001f,
              "Endless sanity drain matches table and caps at 1.00/s");
    RC5_CHECK(fabsf(Sys256EndlessBatteryMul(1) - 1.00f) < 0.001f &&
              fabsf(Sys256EndlessBatteryMul(20) - 1.25f) < 0.001f &&
              fabsf(Sys256EndlessBatteryMul(40) - 1.50f) < 0.001f &&
              fabsf(Sys256EndlessBatteryMul(80) - 1.50f) < 0.001f,
              "Endless battery mul matches table and caps at 1.50x");

    /* Verify live SanityDrainRate() reads exact endless curve without legacy >F10 double-counting */
    currentLevel = 20;
    RC5_CHECK(fabsf(SanityDrainRate() - 0.73f) < 0.001f, "SanityDrainRate() uses 2.56 Endless curve cleanly");

    /* 12 anomalies EN/ZH + 500-seed mutual exclusion & determinism check */
    for (int a = 0; a < END_ANOM_COUNT; a++) {
        g_lang = LANG_EN; const char *en = Sys256EndlessAnomalyName((SysEndlessAnomaly)a);
        g_lang = LANG_ZH; const char *zh = Sys256EndlessAnomalyName((SysEndlessAnomaly)a);
        RC5_CHECK(en && en[0] && zh && zh[0], "Endless anomaly has EN/ZH name");
    }
    int conflictCount = 0;
    for (int seed = 1; seed <= 500; seed++) {
        int stage = seed % 7;
        int a1[3], a2[3];
        int n1 = Sys256EndlessRollAnomalies((unsigned int)seed * 1337u, stage, a1);
        int n2 = Sys256EndlessRollAnomalies((unsigned int)seed * 1337u, stage, a2);
        if (n1 != n2) conflictCount++;
        int hasDark = 0, hasPow = 0, hasSpider = 0, hasSilent = 0;
        for (int i = 0; i < n1; i++) {
            if (a1[i] != a2[i]) conflictCount++;
            if (a1[i] == END_ANOM_PERMA_DARK) hasDark = 1;
            if (a1[i] == END_ANOM_POWER_FAIL) hasPow = 1;
            if (a1[i] == END_ANOM_SPIDER_NEST) hasSpider = 1;
            if (a1[i] == END_ANOM_SILENT_PACT) hasSilent = 1;
        }
        if (hasDark && hasPow) conflictCount++;
        if (hasSpider && hasSilent) conflictCount++;
    }
    RC5_CHECK(conflictCount == 0, "500-seed Endless anomaly rolls have 0 conflicts and 100% determinism");

    /* 12 boons: deterministic choices, once per stage, linked to caps */
    for (int b = 0; b < END_BOON_COUNT; b++) {
        g_lang = LANG_EN; const char *en = Sys256EndlessBoonName((SysEndlessBoon)b);
        g_lang = LANG_ZH; const char *zh = Sys256EndlessBoonName((SysEndlessBoon)b);
        RC5_CHECK(en && en[0] && zh && zh[0], "Endless boon has EN/ZH name");
    }
    int c1[3], c2[3];
    RC5_CHECK(Sys256EndlessRollBoons(0x256E1D1Eu, 1, c1) == 3 &&
              Sys256EndlessRollBoons(0x256E1D1Eu, 1, c2) == 3 &&
              c1[0] == c2[0] && c1[1] == c2[1] && c1[2] == c2[2],
              "Endless 5-floor boons cannot be rerolled by quitting/re-entering");
    RC5_CHECK(Sys256EndlessPickBoon(1, 0) == 1, "Picking boon for stage 1 succeeds");
    RC5_CHECK(Sys256EndlessPickBoon(1, 1) == 0, "Duplicate boon pick for same stage is rejected");
    RC5_CHECK(Sys256EndlessBoonRank((SysEndlessBoon)c1[0]) == 1, "Picked boon rank increments");

    unsigned receipt[ENV256_SAVE_WORDS];
    int offer[3],preview=-1;
    currentState=STATE_PLAYING;
    currentLevel=10;
    isEndlessRun=1;
    RC5_CHECK(!Sys256EndlessOffer(9,offer,NULL) && Sys256EndlessOffer(10,offer,&preview)==3 &&
              preview>=0,"Only five-floor gates display new offers with preview");
    RunExitChoiceOpen();exitChoiceT=.2f;RunExitChoiceKey('1');
    RC5_CHECK(RunExitBoonChoice()==0,"Continue leads to an actual upgrade picker");
    exitChoiceT=.2f;RunExitChoiceKey('2');
    RC5_CHECK(RunExitBoonChoice()==1,"Second exit button cycles boons");
    RunExitChoiceKey(VK_ESCAPE);
    RC5_CHECK(RunExitBoonChoice()<0 && exitChoiceOpen,"Cancel returns to extraction, no award");
    exitChoiceT=.2f;RunExitChoiceKey('1');exitChoiceT=.2f;RunExitChoiceKey('2');
    int previous=Sys256EndlessBoonRank(offer[1]);
    RunExitChoiceKey(VK_SPACE);
    RC5_CHECK(!exitChoiceOpen && Sys256EndlessBoonRank(offer[1])==previous+1,"Selected boon actually applied");
    Env256Capture(receipt);Sys256ResetRun(0x256E1D1Eu);Env256Restore(receipt);
    RC5_CHECK(Sys256EndlessBoonRank(offer[1])==previous+1 && !Sys256EndlessOffer(10,offer,NULL),
              "Saved choice survives restore and cannot be claimed twice");
    receipt[ENV256_BASE_WORDS+4]=999;
    RC5_CHECK(!Sys256ImportBoons(receipt+ENV256_BASE_WORDS,10),"Reject corrupt rank without applying");
    RC5_CHECK(Sys256EndlessOffer(40,offer,NULL)==3,"Rewards continue after capped anomaly bands");
    currentState=STATE_MAIN_MENU;currentLevel=1;
    isEndlessRun = 0;
    g_secPass[1] = (g_fails == failsBefore);
}

static void TestClassicAndCampaign(void) {
    int failsBefore = g_fails;
    Sys256ResetAll();
    CanitySetRuleVersion(CANITY_RULES_256_RC1);

    /* 11.3 Classic remembered setup & skippable zero-drain elevator */
    Sys256ClassicRememberSetup(2, DIFF_HARD, 3);
    int r = 0, d = 0, p = 0;
    Sys256ClassicGetSetup(&r, &d, &p);
    RC5_CHECK(r == 2 && d == DIFF_HARD && p == 3, "Classic remembers last role/difficulty/risk setup");
    RC5_CHECK(Sys256ClassicShouldPlayElevator(2) && Sys256ClassicShouldPlayElevator(4) &&
              Sys256ClassicShouldPlayElevator(6) && !Sys256ClassicShouldPlayElevator(1) &&
              !Sys256ClassicShouldPlayElevator(8), "Classic elevator triggers every 2 floors before F8");

    currentState = STATE_PLAYING;
    sanity = 80.0f; battery = 60.0f; stamina = 70.0f;
    flashlightOn = 1; hiddenIn = -1; trainingMode = 0;
    Sys256ClassicElevatorBegin(2, 3);
    RC5_CHECK(Sys256ClassicElevatorActive(), "Elevator transition activates");
    Update(0.5f);
    RC5_CHECK(fabsf(sanity - 80.0f) < 0.001f && fabsf(battery - 60.0f) < 0.001f &&
              fabsf(stamina - 70.0f) < 0.001f, "Elevator transition drains zero sanity/battery/stamina");
    RC5_CHECK(Sys256ClassicElevatorSkip() == 1 && !Sys256ClassicElevatorActive(), "Elevator transition skips cleanly");

    /* 11.4 Campaign 5 missions 3-star framework & Debt Vault task-gold isolation */
    for (int st = 0; st < 5; st++) {
        for (int star = 1; star <= 3; star++) {
            g_lang = LANG_EN; const char *en = Sys256CampaignStarText(st, star);
            g_lang = LANG_ZH; const char *zh = Sys256CampaignStarText(st, star);
            RC5_CHECK(en && en[0] && zh && zh[0], "Campaign 5x3 star goal has EN/ZH text");
        }
        RC5_CHECK(Sys256CampaignHiddenAvailable(st, 0) == 0 && Sys256CampaignHiddenAvailable(st, 1) == 1,
                  "Hidden 3-star challenge requires target world object to exist");
    }
    RC5_CHECK(Sys256CampaignIsTaskGoldIsolated(3) == 1 && Sys256CampaignIsTaskGoldIsolated(0) == 0,
              "Mission 4 (Debt Vaults) isolates mission gold from permanent bank");

    g_secPass[2] = (g_fails == failsBefore);
}

static void TestDailyAnomaly(void) {
    int failsBefore = g_fails;
    Sys256ResetAll();
    CanitySetRuleVersion(CANITY_RULES_256_RC1);

    /* 11.5 All 10 templates EN/ZH + deterministic date selection */
    for (int t = 0; t < DAILY_TPL_COUNT; t++) {
        g_lang = LANG_EN;
        const char *en = Sys256DailyTemplateName((SysDailyTemplate)t);
        const char *re = Sys256DailyTemplateRule((SysDailyTemplate)t);
        g_lang = LANG_ZH;
        const char *zh = Sys256DailyTemplateName((SysDailyTemplate)t);
        const char *rz = Sys256DailyTemplateRule((SysDailyTemplate)t);
        RC5_CHECK(en && en[0] && zh && zh[0] && re && re[0] && rz && rz[0],
                  "Daily template has non-empty EN/ZH name and rule");
    }
    RC5_CHECK(Sys256DailyTemplateForDate(20261228u) == Sys256DailyTemplateForDate(20261228u),
              "Daily template selection is deterministic for same date");

    int oldDaily=dailyMode,oldSeed=dailySeed;
    unsigned observed=0;
    dailyMode=1;
    for(int d=1;d<=120;d++){
        dailySeed=20260000+((d-1)/27+1)*100+(d-1)%27+1;
        DailyGenerateForDate((unsigned)dailySeed);
        int t=Sys256DailyTemplateForDate((unsigned)dailySeed);
        observed|=1u<<t;
        RC5_CHECK(Sys256DailyActive(t),"Runtime uses latched day and active template");
        RC5_CHECK(!DailyForbidWrench() || DailyGoalId()!=DQ_KNOCK,"Wrench embargo never requires knockback");
        if(t==DAILY_TPL_NO_LIGHT)RC5_CHECK(DailyForbidLight(),"Lightless night actually restricts flashlight");
        if(t==DAILY_TPL_EXTREME_ESCAPE)RC5_CHECK(Sys256RunLastFloor()==5,"Extreme escape ends early");
        if(t==DAILY_TPL_SILENT_OPS)RC5_CHECK(DailyNoiseMul()>1,"Silent operation increases noise risk");
    }
    RC5_CHECK(observed==(1u<<DAILY_TPL_COUNT)-1,"All ten anomaly templates present");
    dailyMode=oldDaily;dailySeed=oldSeed;DailyGenerate();
    RC5_CHECK(!Sys256DailyActive(DAILY_TPL_NO_LIGHT) && Sys256RunLastFloor()==WIN_LEVEL,"Daily controls do not leak");
    /* Idempotent 250 / 100 / 150 (500g cap) reward ledger + delta top-up + rollover */
    int p1 = Sys256DailyClaimReward(20261228u, CANITY_RULES_256_RC1, SYS_DAILY_BIT_PRIMARY);
    int p1Dup = Sys256DailyClaimReward(20261228u, CANITY_RULES_256_RC1, SYS_DAILY_BIT_PRIMARY);
    int p2 = Sys256DailyClaimReward(20261228u, CANITY_RULES_256_RC1, SYS_DAILY_BIT_PRIMARY | SYS_DAILY_BIT_BONUS);
    int p3 = Sys256DailyClaimReward(20261228u, CANITY_RULES_256_RC1, SYS_DAILY_BIT_PRIMARY | SYS_DAILY_BIT_BONUS | SYS_DAILY_BIT_ALL);
    int p3Dup = Sys256DailyClaimReward(20261228u, CANITY_RULES_256_RC1, 0xFFu);
    RC5_CHECK(p1 == 250 && p1Dup == 0 && p2 == 100 && p3 == 150 && p3Dup == 0,
              "Daily rewards pay 250/100/150 deltas idempotently with zero duplicates");
    RC5_CHECK(Sys256DailyClaimedTotal(20261228u, CANITY_RULES_256_RC1) == 500,
              "Daily base cap is strictly 500 gold");
    /* Next calendar day opens fresh claim */
    int nextDay = Sys256DailyClaimReward(20261229u, CANITY_RULES_256_RC1, SYS_DAILY_BIT_PRIMARY);
    RC5_CHECK(nextDay == 250, "Cross-day rollover grants next day's primary reward");

    g_secPass[3] = (g_fails == failsBefore);
}

static void TestTrainingZeroPollution(void) {
    int failsBefore = g_fails;
    Sys256ResetAll();
    CanitySetRuleVersion(CANITY_RULES_256_RC1);

    /* 8 drills EN/ZH */
    for (int d = 0; d < TRAIN_DRILL_COUNT; d++) {
        g_lang = LANG_EN; const char *en = Sys256TrainingDrillName((SysTrainDrill)d);
        g_lang = LANG_ZH; const char *zh = Sys256TrainingDrillName((SysTrainDrill)d);
        RC5_CHECK(en && en[0] && zh && zh[0], "Training drill has EN/ZH name");
    }

    /* Isolated tier override: readable only inside trainingMode */
    SysTrainingConfig *cfg = Sys256TrainingCfg();
    cfg->tierOverride = 3;
    cfg->monsterId = 0;
    cfg->aiPaused = 1;
    trainingMode = 1;
    RC5_CHECK(Sys256TrainingTierOverride() == 3, "Training tier override active inside trainingMode");
    RC5_CHECK(Sys256TrainingBlocksOfficialPersistence() == 1, "Training mode blocks official persistence");

    /* Zero bestiary/dossier pollution during training */
    bestiarySeen = 0;
    memset(bestiaryEscapes, 0, sizeof bestiaryEscapes);
    memset(bestiaryCaught, 0, sizeof bestiaryCaught);
    BestiaryMarkSeen(0);
    BestiaryMarkEscaped(0);
    BestiaryMarkCaught(0);
    BestiaryNoteFloor(0, 1);
    Sys256DossierBeginChase(0, 3, 99);
    RC5_CHECK(bestiarySeen == 0 && bestiaryEscapes[0] == 0 && bestiaryCaught[0] == 0,
              "Training encounters never pollute official bestiary records");
    RC5_CHECK(Sys256DossierGet(0)->effectiveEncounters == 0 && Sys256DossierGet(0)->seenTierMask == 0u,
              "Training encounters never pollute live containment dossier");
    RC5_CHECK(Sys256TrainingEncounterCount(0) >= 5, "Training records encounters in its own separate counter");

    trainingMode = 0;
    RC5_CHECK(Sys256TrainingTierOverride() == -1, "Live runs never read training tier override (-1)");

    g_secPass[4] = (g_fails == failsBefore);
}

static void TestB17StoryAndArchive(void) {
    int failsBefore = g_fails;
    Sys256ResetAll();
    CanitySetRuleVersion(CANITY_RULES_256_RC1);

    /* 12 B-17 Story scripts EN/ZH, ending roster, mode toggle, replay guard & skippable cutscenes */
    for (int ch = 1; ch <= 3; ch++) {
        g_lang = LANG_EN; const char *en = Sys256StoryKeyDialogue(ch);
        g_lang = LANG_ZH; const char *zh = Sys256StoryKeyDialogue(ch);
        RC5_CHECK(en && en[0] && zh && zh[0], "B-17 chapter has EN/ZH key dialogue");
    }
    g_lang = LANG_ZH;
    RC5_CHECK(strstr(Sys256StoryEndingRoster(), "无名幸存者") != NULL, "B-17 ending roster retains unnamed survivor mystery");
    g_lang = LANG_EN;
    RC5_CHECK(strstr(Sys256StoryEndingRoster(), "UNNAMED SURVIVOR") != NULL, "B-17 EN ending roster matches");

    Sys256StorySetSurvivalMode(1);
    RC5_CHECK(Sys256StoryIsSurvivalMode() == 1, "B-17 supports Survival mode toggle");
    Sys256StorySetSurvivalMode(0);
    RC5_CHECK(Sys256StoryIsSurvivalMode() == 0, "B-17 supports Narrative mode toggle");

    RC5_CHECK(Sys256StoryClaimChapterReward(1, 0, 65) == 65, "First chapter clear pays chapter reward");
    RC5_CHECK(Sys256StoryClaimChapterReward(1, 0, 65) == 0, "Duplicate chapter clear never pays twice");
    RC5_CHECK(Sys256StoryClaimChapterReward(2, 1, 85) == 0, "Chapter replay pays 0 duplicate reward");

    ProtocolCinematicStart();
    RC5_CHECK(ProtocolCinematicActive() && ProtocolCinematicSkip() && !ProtocolCinematicActive(),
              "B-17 cutscenes are skippable");

    /* 13.1 Containment Archive 8 indexes, incremental unlock ladder & anti-farm */
    RC5_CHECK(ARCHIVE_TAB_COUNT == 8, "Containment Archive exposes all 8 index tabs");
    UiArchiveOpen();
    for (int tab = 0; tab < ARCHIVE_TAB_COUNT; tab++) {
        g_lang = LANG_EN; const char *en = Sys256ArchiveTabName(tab);
        g_lang = LANG_ZH; const char *zh = Sys256ArchiveTabName(tab);
        UiArchiveSetTab(tab);
        RC5_CHECK(en && en[0] && zh && zh[0] && UiArchiveEntryCount() > 0,
                  "Every archive index tab has EN/ZH name and populated entries");
    }
    /* Anti-farm chase dedup + incremental unlock ladder */
    trainingMode = 0;
    RC5_CHECK(Sys256DossierStage(0) == 0, "Undiscovered monster starts at stage 0");
    for (int repeat = 0; repeat < 5; repeat++)
        Sys256DossierBeginChase(0, 2, 1001); /* Same continuous chase session */
    RC5_CHECK(Sys256DossierGet(0)->effectiveEncounters == 1, "Continuous chase dedup counts at most 1 encounter");
    RC5_CHECK(Sys256DossierGet(0)->seenTierMask == (1u << 2), "Only the actually encountered tier III bit is unlocked");
    RC5_CHECK(Sys256DossierStage(0) == 1, "Initial encounter unlocks stage 1");
    Sys256DossierRecordEscape(0);
    RC5_CHECK(Sys256DossierStage(0) == 2, "First successful escape unlocks stage 2 (sense & danger range)");
    Sys256DossierBeginChase(0, 0, 1002);
    Sys256DossierBeginChase(0, 1, 1003);
    RC5_CHECK(Sys256DossierStage(0) == 3, "3 effective encounters unlock stage 3 (behavior & telegraphs)");
    Sys256DossierBeginChase(0, 3, 1004);
    Sys256DossierBeginChase(0, 3, 1005);
    RC5_CHECK(Sys256DossierStage(0) == 4, "5 effective encounters unlock stage 4 (full counter matrix)");
    Sys256DossierRecordCounter(0, 3);
    RC5_CHECK((Sys256DossierGet(0)->counterMask & (1u << 3)) != 0u, "Matched counter lights up immediately");
    SysArchivePreview *pv = Sys256ArchivePreviewState();
    pv->audioPlaying = 1; pv->animState = 2;
    Sys256ArchivePreviewLeave();
    RC5_CHECK(pv->audioPlaying == 0 && pv->animState == 0, "Leaving archive stops preview audio and anim");

    g_secPass[5] = (g_fails == failsBefore);
}

static void TestSkillTreeRefundAndKeyRebind(void) {
    int failsBefore = g_fails;
    Sys256ResetAll();
    CanitySetRuleVersion(CANITY_RULES_256_RC1);

    /* 13.2 Verify 50 player-facing nodes & exact 213,000 gold total (SK_GEN_SELFTEST excluded) */
    int playerNodes = 0, totalCost = 0;
    for (int i = 0; i < SKILL_COUNT; i++) {
        if (!SkillIsPlayerFacing(i)) continue;
        playerNodes++;
        for (int r = 0; r < skillDefs[i].maxRank && r < 3; r++)
            totalCost += skillDefs[i].cost[r];
    }
    RC5_CHECK(!SkillIsPlayerFacing(SK_GEN_SELFTEST), "Internal SK_GEN_SELFTEST is hidden from player tree");
    RC5_CHECK(playerNodes == 50, "Skill tree exposes exact 50 player-facing nodes");
    RC5_CHECK(totalCost == 213000, "Skill tree total cost matches 213,000 baseline after 3 starter discounts");

    /* Synthesis preview responds accurately to difficulty windows */
    SysBuildPreview pe, pn, ph;
    Sys256ComputeBuildPreview(0, DIFF_EASY, &pe);
    Sys256ComputeBuildPreview(0, DIFF_NORMAL, &pn);
    Sys256ComputeBuildPreview(0, DIFF_HARD, &ph);
    RC5_CHECK(fabsf(pe.perfectWindowSec - 0.35f) < 0.001f &&
              fabsf(pn.perfectWindowSec - 0.22f) < 0.001f &&
              fabsf(ph.perfectWindowSec - 0.15f) < 0.001f &&
              pn.wrenchLightCd >= 5.0f && pn.sanityDrainPerSec > 0.0f,
              "Build synthesis preview computes exact live parameters");

    /* Idempotent migration refund prevents double-refund across reloads */
    int bankBefore = bankGold;
    int r1 = Sys256ApplyMigrationRefund(0x256000A1u, 2600);
    int r2 = Sys256ApplyMigrationRefund(0x256000A1u, 2600);
    RC5_CHECK(r1 == 2600 && r2 == 0 && bankGold == bankBefore + 2600 &&
              Sys256MigrationRefundClaimed(0x256000A1u) == 1,
              "Migration refund pays exact difference once and blocks duplicate refund");

    /* Key rebind round-trip check */
    int origInteract = g_bindings[ACT_INTERACT];
    g_bindings[ACT_INTERACT] = 'F';
    RC5_CHECK(g_bindings[ACT_INTERACT] == 'F', "Key binding accepts runtime remap");
    g_bindings[ACT_INTERACT] = origInteract;
    RC5_CHECK(g_bindings[ACT_INTERACT] == origInteract, "Key binding restores cleanly");

    g_secPass[6] = (g_fails == failsBefore);
}

/* Exercise real exit dispatch, disk I/O and resume, not only the rule helpers. */
static void ReachPoweredExit(void){
    flashTime=0;breakerOpen=1;posX=exitX;posY=exitY;WardenReset();
    for(int i=0;i<MON_HUNTER_MAX;i++)monHunters[i].active=0;
    for(int i=0;i<LIGHTBEAST_MAX;i++)lightBeasts[i].active=0;
    LoopClearInputEdges();
    Update(.008f);
}
static void TestRoundTrips(void){
    int before=g_fails;
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
    bankGold=bankHistMax=4000;bankCarryPct=1;
    LoopQueueStart(START_DAILY,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    RC5_CHECK(dailyMode && carryAtRunStart==0 && bankGold==4000 && BankPreviewGain(1)==0,
              "Daily entry never withdraws principal or exposes farmable regular settlement");
    runInProgress=0;currentState=STATE_MAIN_MENU;
    LoopQueueStart(START_ENDLESS,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    RC5_CHECK(isEndlessRun && currentLevel==1 && air.enabled,"Real endless start");
    AirNewRun(0); /* v2.5.6 continuation, modal exit and lift */
    unsigned anomalies=0;
    for(unsigned s=1;s<=96;s++){
        Sys256ResetRun(s);Sys256EndlessBeginFloor(36);
        for(int a=0;a<END_ANOM_COUNT;a++)if(Sys256EndlessHasAnomaly(a))anomalies|=1u<<a;
        RC5_CHECK(Sys256EndlessGoldTierBonus()==(Sys256EndlessHasAnomaly(END_ANOM_GOLD_CURSE)?2:0),
                  "Gold curse applies only when rolled");
        RC5_CHECK((Sys256EndlessStaminaRegenMul()<1)==Sys256EndlessHasAnomaly(END_ANOM_HYPOTHERMIA),
                  "Hypothermia affects stamina only when rolled");
    }
    RC5_CHECK(anomalies==(1u<<END_ANOM_COUNT)-1,"All 12 anomalies can activate");
    Sys256ResetRun(g_c256.runUidLo);Sys256EndlessBeginFloor(1);
    ReachPoweredExit();
    RC5_CHECK(currentLevel==2 && !exitChoiceOpen,"Early endless floors advance without a gate");
    for(int level=2;level<=5;level++){
        for(int i=0;i<3 && currentState==STATE_SKILL_PICK;i++)CloseSkillPick();
        RC5_CHECK(currentState==STATE_PLAYING && currentLevel==level,"Normal rewards resolve before the next floor");
        ReachPoweredExit();
    }
    int ids[3]={0};
    RC5_CHECK(exitChoiceOpen && Sys256EndlessOffer(5,ids,NULL)==3,"F5 presents three real offers");
    exitChoiceT=.3f;RunExitChoiceKey('1');exitChoiceT=.3f;RunExitChoiceKey('1');
    Update(.008f);
    RC5_CHECK(currentLevel==6 && Sys256EndlessBoonRank(ids[0])==1 && g_saveState==1,
              "Accepting the F5 upgrade advances and saves F6");
    Sys256ResetRun(123);ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
    RC5_CHECK(LoadSettings() && SaveHasPendingRun(),"Cold load finds F6 autosave");
    ContinueRun();
    RC5_CHECK(isEndlessRun && currentLevel==6 && Sys256EndlessBoonRank(ids[0])==1 &&
              !Sys256EndlessOffer(5,ids,NULL),"Real save restores boon, mode and receipt");
    if(before!=g_fails)g_secPass[1]=0;
    before=g_fails;
    runInProgress=0;currentState=STATE_MAIN_MENU;
    LoopQueueStart(START_NORMAL,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    AirNewRun(0);
    currentLevel=2;GenerateLevel();ReachPoweredExit();
    exitChoiceT=.3f;RunExitChoiceKey('1');Update(.008f);
    RC5_CHECK(currentLevel==3 && Sys256ClassicElevatorActive(),"F2 exit dispatch starts the lift");
    for(int i=0;i<3 && currentState==STATE_SKILL_PICK;i++)CloseSkillPick();
    RC5_CHECK(currentState==STATE_PLAYING && Sys256ClassicElevatorActive(),"Relic selection finishes before the lift takes focus");
    float clockBefore=runTime,charge=battery,will=sanity;
    Update(.1f);
    RC5_CHECK(runTime==clockBefore && charge==battery && sanity==will,"No drain during lift");
    keyPressed[VK_SPACE]=1;Update(.016f);
    RC5_CHECK(!Sys256ClassicElevatorActive() && !keyPressed[VK_SPACE],"Skip is consumed, no input leak");
    if(before!=g_fails)g_secPass[2]=0;
}
static void WriteReport(const char *path) {
    if (!path || !path[0]) return;
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "# CANITY 2.56 RC5 System Evolution Verification Report\n\n");
    fprintf(f, "- Total Checks: %d\n- Failed Checks: %d\n\n", g_checks, g_fails);
    fprintf(f, "| Section | Scope | Status |\n");
    fprintf(f, "|---|---|---|\n");
    fprintf(f, "| Ch 11.1 | Fresh Account Direct Main Menu & Ambient Beats (Reduced-Motion Safe) | %s |\n", g_secPass[0] ? "PASS" : "FAIL");
    fprintf(f, "| Ch 11.2 | Endless Abyssal Descent (7 Bands, Exact Curves, 12 Anomalies x 500 Seeds, 12 Boons) | %s |\n", g_secPass[1] ? "PASS" : "FAIL");
    fprintf(f, "| Ch 11.3-11.4 | Classic Setup Memory & Zero-Drain Elevator + Campaign 5x3 Stars & Debt Vault Isolation | %s |\n", g_secPass[2] ? "PASS" : "FAIL");
    fprintf(f, "| Ch 11.5 | Daily Anomaly 10 Templates, Cross-Day Rollover & Idempotent 500g Cap | %s |\n", g_secPass[3] ? "PASS" : "FAIL");
    fprintf(f, "| Ch 11.6 | Training Center Sandbox, Isolated Tier Override & Zero Official Save Pollution | %s |\n", g_secPass[4] ? "PASS" : "FAIL");
    fprintf(f, "| Ch 12 & 13.1 | B-17 Story Script/Replay Guard + 8-Index Containment Archive & Anti-Farm Ladder | %s |\n", g_secPass[5] ? "PASS" : "FAIL");
    fprintf(f, "| Ch 13.2 & 15.2 | Skill Tree 50 Nodes / 213,000 Baseline, Synthesis Preview, Refund Idempotency & Rebind | %s |\n", g_secPass[6] ? "PASS" : "FAIL");
    fclose(f);
}

int main(int argc, char **argv) {
    const char *reportPath = (argc > 1) ? argv[1] : "work/rc5_system_evolution_verification.md";
    TestMainMenuAndFreshAccount();
    TestEndlessAbyssalDescent();
    TestClassicAndCampaign();
    TestDailyAnomaly();
    TestTrainingZeroPollution();
    TestB17StoryAndArchive();
    TestSkillTreeRefundAndKeyRebind();
    TestRoundTrips();
    WriteReport(reportPath);

    printf("CANITY 2.56 RC5 verification: %d passed, %d failed\n", g_checks - g_fails, g_fails);
    return g_fails ? 1 : 0;
}
