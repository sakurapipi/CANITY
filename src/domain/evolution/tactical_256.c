#include "airlock.h"
#include "system_256.h"
#include "interaction.h"
#include "spatial_anchor.h"
#include "daily.h"
#include "wallet.h"
#include "present_api.h"
#include "environment_256.h"
#include "state.h"
#include "common.h"
#include "tactical_256.h"
#include "env_shelf260.h"
#include "environment_effects_p1.h"
#include "config_256.h"
#include "predatory_256.h"
#include "monster_evolution.h"
#include "tactical_tools.h"
#include "item_effects.h"
#include "control_effect.h"
#include "room_material.h"
#include "map_rooms.h"
#include "cell_meta.h"
#include "player_api.h"
#include "world_api.h"
#include "entity.h"
#include "spider.h"
#include "warden.h"
#include "mimic.h"
#include "audio.h"
#include "lang.h"
#include "difficulty.h"
#include "phase.h"
#include "vertical258.h"
#include "plat.h"

/* ================================================================== */
/* 8.1-8.3 Static tables: prices, caps, short roles, 14x7 matrix      */
/* ================================================================== */
static const int kPrice256[ITEM_SLOT_COUNT] = {
    45,  /* 0 Flare */
    25,  /* 1 Sling */
    60,  /* 2 Smoke */
    65,  /* 3 Glue */
    80,  /* 4 Echo */
    95,  /* 5 Decoy */
    0,   /* 6 Phase Beacon (percentage priced) */
    50,  /* 7 Dampener */
    75,  /* 8 Prism */
    55,  /* 9 Solvent */
    70,  /* 10 Tether */
    45,  /* 11 Reveal Dust */
    55,  /* 12 Trace Eraser */
    100  /* 13 Circuit Jammer */
};

static const int kCap256[ITEM_SLOT_COUNT] = {
    4, 5, 3, 3, 3, 2, 1,
    2, 2, 2, 2, 3, 2, 2
};

/* Columns: 0 Hunter, 1 Light, 2 Spider, 3 Collector, 4 Scavenger, 5 Warden, 6 Mimic */
static const unsigned char kMatrix[ITEM_SLOT_COUNT][7] = {
    /* 0 Flare     */ { TACT_RATE_RISK,    TACT_RATE_PRIMARY, TACT_RATE_ASSIST,  TACT_RATE_ASSIST,  TACT_RATE_NONE,    TACT_RATE_ASSIST,  TACT_RATE_ASSIST  },
    /* 1 Sling     */ { TACT_RATE_PRIMARY, TACT_RATE_NONE,    TACT_RATE_ASSIST,  TACT_RATE_ASSIST,  TACT_RATE_ASSIST,  TACT_RATE_ASSIST,  TACT_RATE_ASSIST  },
    /* 2 Smoke     */ { TACT_RATE_NONE,    TACT_RATE_PRIMARY, TACT_RATE_ASSIST,  TACT_RATE_ASSIST,  TACT_RATE_ASSIST,  TACT_RATE_PRIMARY, TACT_RATE_ASSIST  },
    /* 3 Glue      */ { TACT_RATE_ASSIST,  TACT_RATE_ASSIST,  TACT_RATE_ASSIST,  TACT_RATE_PRIMARY, TACT_RATE_ASSIST,  TACT_RATE_ASSIST,  TACT_RATE_PRIMARY },
    /* 4 Echo      */ { TACT_RATE_ASSIST,  TACT_RATE_ASSIST,  TACT_RATE_PRIMARY, TACT_RATE_ASSIST,  TACT_RATE_ASSIST,  TACT_RATE_ASSIST,  TACT_RATE_PRIMARY },
    /* 5 Decoy     */ { TACT_RATE_PRIMARY, TACT_RATE_ASSIST,  TACT_RATE_ASSIST,  TACT_RATE_ASSIST,  TACT_RATE_PRIMARY, TACT_RATE_ASSIST,  TACT_RATE_NONE    },
    /* 6 Beacon    */ { TACT_RATE_PRIMARY, TACT_RATE_PRIMARY, TACT_RATE_ASSIST,  TACT_RATE_NONE,    TACT_RATE_PRIMARY, TACT_RATE_ASSIST,  TACT_RATE_PRIMARY },
    /* 7 Dampener  */ { TACT_RATE_PRIMARY, TACT_RATE_NONE,    TACT_RATE_ASSIST,  TACT_RATE_NONE,    TACT_RATE_ASSIST,  TACT_RATE_ASSIST,  TACT_RATE_NONE    },
    /* 8 Prism     */ { TACT_RATE_NONE,    TACT_RATE_PRIMARY, TACT_RATE_ASSIST,  TACT_RATE_NONE,    TACT_RATE_NONE,    TACT_RATE_ASSIST,  TACT_RATE_NONE    },
    /* 9 Solvent   */ { TACT_RATE_NONE,    TACT_RATE_NONE,    TACT_RATE_PRIMARY, TACT_RATE_NONE,    TACT_RATE_NONE,    TACT_RATE_NONE,    TACT_RATE_NONE    },
    /* 10 Tether   */ { TACT_RATE_NONE,    TACT_RATE_NONE,    TACT_RATE_NONE,    TACT_RATE_PRIMARY, TACT_RATE_NONE,    TACT_RATE_NONE,    TACT_RATE_NONE    },
    /* 11 Dust     */ { TACT_RATE_NONE,    TACT_RATE_NONE,    TACT_RATE_ASSIST,  TACT_RATE_ASSIST,  TACT_RATE_NONE,    TACT_RATE_NONE,    TACT_RATE_PRIMARY },
    /* 12 Trace    */ { TACT_RATE_ASSIST,  TACT_RATE_NONE,    TACT_RATE_NONE,    TACT_RATE_NONE,    TACT_RATE_PRIMARY, TACT_RATE_NONE,    TACT_RATE_NONE    },
    /* 13 Jammer   */ { TACT_RATE_RISK,    TACT_RATE_ASSIST,  TACT_RATE_NONE,    TACT_RATE_NONE,    TACT_RATE_NONE,    TACT_RATE_PRIMARY, TACT_RATE_NONE    }
};

static const WrenchEnvSpec kEnvSpecs[ENV_WRENCH_COUNT] = {
    { ENV_WRENCH_PIPE_KNOCK,   "KNOCK PIPE",    "敲管引声", 0.0f, 18.0f },
    { ENV_WRENCH_TEMP_POWER,   "PATCH POWER",   "临时修电", 2.2f, 10.0f },
    { ENV_WRENCH_PRY_SHELF,    "PRY SHELF",     "撬开货架", 1.8f, 14.0f },
    { ENV_WRENCH_BREAK_PLANK,  "BREAK PLANK",   "破薄木板", 1.2f, 14.0f },
    { ENV_WRENCH_TURN_VALVE,   "TURN VALVE",    "扳动阀门", 2.0f, 12.0f },
    { ENV_WRENCH_FIX_LAMP,     "PATCH LAMP",    "临时修灯", 1.6f,  8.0f },
    { ENV_WRENCH_CLEAR_WEB,    "SCRAPE WEB",    "清除蛛网", 0.8f,  6.0f },
    { ENV_WRENCH_PROBE_CRATE,  "PROBE CRATE",   "试探箱体", 0.5f,  7.0f },
    { ENV_WRENCH_REPAIR_COVER, "PATCH LOCKER",  "修补藏柜", 2.5f, 12.0f },
    { ENV_WRENCH_PRY_PANEL,    "PRY PANEL",     "撬开暗板", 2.0f, 13.0f }
};

/* ================================================================== */
/* Runtime state                                                      */
/* ================================================================== */
#define TACT_BAN_MAX 4
#define TACT_DUST_MAX 4

typedef struct { float x, y, radius, ttl; } TactZone256;

typedef struct {
    float flareSanityLeft;

    /* Echo 3-wave 0.8s scanner */
    int   echoActive;
    float echoX, echoY, echoElapsed, echoTtl;

    /* Phase 0.8s cast & 15s cooldown, max 2 teleports per device */
    int   phaseCasting;
    float phaseCastTimer;
    float phaseCooldown;


    /* Solvent 6s web-ban zones & Reveal Dust 1.8-cell 15s fields */
    TactZone256 webBans[TACT_BAN_MAX];
    TactZone256 dustFields[TACT_DUST_MAX];

    /* Trace eraser 8s new-trace suppression */
    float traceSuppressT;

    /* Wrench feedback & ready cue edge detector */
    WrenchActionKind lastWrenchAct;
    float lastWrenchFeedback;
    int   wrenchWasCooling;

    /* 10 environmental interactions progress */
    int   envActive, fixtureSlot, coverSlot, targetSlot;
    WrenchEnvKind envKind;
    float envX, envY, envElapsed, envDuration;
    float shelfEndX,shelfEndY;

    /* 5-category tactical wheel */
    int   wheelOpen, pending;
    float wheelAge, wheelSimElapsed;
    double wheelStart;
    int   wheelCat;
    float wheelSlowRemaining;
    float wheelReopenCd;
} Tact256State;

static Tact256State s_t={.wheelSlowRemaining=2.f,.pending=-1};

void Tact256ResetFloor(void) {
    float remainingCd=s_t.phaseCooldown, slow=s_t.wheelSlowRemaining, cd=s_t.wheelOpen?.35f:s_t.wheelReopenCd;
    memset(&s_t, 0, sizeof s_t);
    s_t.flareSanityLeft = 24.0f; /* 8.1: max 24 sanity heal budget per floor from flares */
    s_t.phaseCooldown=remainingCd;
    s_t.wheelSlowRemaining=slow; s_t.wheelReopenCd=cd; s_t.pending=-1;
}

void Tact256ResetRun(void) {
    memset(&s_t, 0, sizeof s_t);
    s_t.flareSanityLeft = 24.0f;

    s_t.wheelSlowRemaining = 2.0f; s_t.pending=-1;
}

/* ================================================================== */
/* 8.1-8.4 Catalog, matrix & curves                                   */
/* ================================================================== */
int Tact256ToolPrice(int itemSlot) {
    if (itemSlot < 0 || itemSlot >= ITEM_SLOT_COUNT) return 0;
    return kPrice256[itemSlot];
}

int Tact256ToolCap(int itemSlot) {
    if (itemSlot < 0 || itemSlot >= ITEM_SLOT_COUNT) return 0;
    return kCap256[itemSlot];
}

const char *Tact256ToolRoleShort(int itemSlot) {
    static const char *en[ITEM_SLOT_COUNT] = {
        "Lure light", "Distract sound", "Block sight", "Slow chase",
        "Silent sonar", "Decoy lure", "Phase warp",
        "Mute zone", "Blind light", "Dissolve web", "Split loot",
        "Reveal mimic", "Erase trace", "Jam lantern"
    };
    static const char *zh[ITEM_SLOT_COUNT] = {
        "引光照明", "声源诱导", "遮蔽视线", "减速封路",
        "静音扫描", "发声诱饵", "相位撤离",
        "吸声隔噪", "致盲追光", "清丝解缚", "分离赃款",
        "显形辨伪", "抹迹降警", "脉冲断扫"
    };
    if (itemSlot < 0 || itemSlot >= ITEM_SLOT_COUNT) return "";
    return Tr(en[itemSlot], zh[itemSlot]);
}

TactCounterRating Tact256MatrixRating(int itemSlot, int monsterFamily) {
    if (itemSlot < 0 || itemSlot >= ITEM_SLOT_COUNT || monsterFamily < 0 || monsterFamily >= 7)
        return TACT_RATE_NONE;
    return (TactCounterRating)kMatrix[itemSlot][monsterFamily];
}

float Tact256GenericCcTierMul(int tier) {
    static const float v[4] = { 1.00f, 0.95f, 0.85f, 0.75f };
    if (tier < 0) tier = 0;
    if (tier > 3) tier = 3;
    return CanityRules256Active() ? v[tier] : 1.00f;
}

/* ================================================================== */
/* 8.1 Base 7 mechanics                                               */
/* ================================================================== */
TactSurfaceKind Tact256SurfaceAt(float x, float y) {
    int cx = (int)floorf(x), cy = (int)floorf(y);
    if (cx < 0 || cy < 0 || cx >= MAP_WIDTH || cy >= MAP_HEIGHT) return SURF_STONE;
    int mat = cellMeta[cy][cx].themeId;
    /* Map facility room themes cleanly to the 5 acoustic surfaces:
     * 0 boiler/pipe, 1 storage/wood, 2 coil/metal, 3 ward/stone,
     * 4 fortress/stone, 5 madness/metal, 6 flesh/flesh. */
    switch (mat) {
    case 0: return SURF_PIPE;
    case 1: return SURF_WOOD;
    case 2:
    case 5: return SURF_METAL;
    case 6: return SURF_FLESH;
    default: return SURF_STONE;
    }
}

float Tact256StoneNoiseRadius(TactSurfaceKind surface) {
    static const float r[5] = { 8.0f, 12.0f, 16.0f, 18.0f, 5.0f };
    int idx = (int)surface;
    if (idx < 0 || idx > 4) idx = 1;
    return r[idx];
}

float Tact256SmokeVisibilityMul(float x, float y) {
    if(CanityRules256Active())return 1.f-SmokeDensityAt(x,y);
    /* Preserve the legacy auxiliary query; actual old visibility is binary. */
    float densest=0.f;
    for(int i=0;i<MAX_SMOKE;i++){
        if(!smokes[i].active || Dist2(x,y,smokes[i].x,smokes[i].y)>9.f)continue;
        float age=SMOKE_LIFE-smokes[i].life, density=1.f;
        if(age<.65f)density=fmaxf(0.f,age/.65f);
        else if(smokes[i].life<2.f)density=fmaxf(0.f,smokes[i].life/2.f);
        densest=fmaxf(densest,density);
    }
    return 1.f-densest;
}

static float GlueScale(int monsterFamily, float x, float y) {
    if (!MonsterInGlue(x, y)) return 1.0f;
    if (!CanityRules256Active()) return monsterFamily < 0 ? 1.0f : GLUE_MONSTER_MUL;
    if (monsterFamily < 0) return 0.85f; /* Player self-slow 15% */
    /* 8.1 Per-monster slow ratios:
     * Hunter 40%, Light 45%, Spider 25%, Collector 60%,
     * Scavenger 30%, Warden 20%, Mimic 55% */
    static const float keep[7] = { 0.60f, 0.55f, 0.75f, 0.40f, 0.70f, 0.80f, 0.45f };
    if (monsterFamily >= 7) return 0.60f;
    return keep[monsterFamily];
}

float Tact256GlueSpeedMulFor(int family,float x,float y){
    return fminf(GlueScale(family,x,y),EnvP1MoveScale(family,x,y));
}

float Tact256FlareSanityBudgetLeft(void) { return s_t.flareSanityLeft; }
float Tact256ConsumeFlareSanityBudget(float wanted) {
    if (wanted <= 0.0f || s_t.flareSanityLeft <= 0.0f) return 0.0f;
    float grant = fminf(wanted, s_t.flareSanityLeft);
    s_t.flareSanityLeft -= grant;
    return grant;
}

void Tact256StartEchoScan(float x, float y) {
    s_t.echoActive = 1;
    s_t.echoX = x;
    s_t.echoY = y;
    s_t.echoElapsed = 0.0f;
    s_t.echoTtl = 5.0f;
}
int Tact256EchoWaveActive(void) { return s_t.echoActive && s_t.echoTtl > 0.0f; }
int Tact256EchoCurrentWave(void) {
    if (!Tact256EchoWaveActive()) return 0;
    int w = (int)(s_t.echoElapsed / 0.8f) + 1;
    return w > 3 ? 3 : w;
}
float Tact256EchoRemaining(void) { return s_t.echoTtl; }
float Tact256EchoRadiusNow(void) {
    if (!Tact256EchoWaveActive()) return 0.0f;
    int w = Tact256EchoCurrentWave();
    return 7.0f * ((float)w / 3.0f);
}
int Tact256EchoOrigin(float *outX, float *outY) {
    if (!Tact256EchoWaveActive()) return 0;
    if (outX) *outX = s_t.echoX;
    if (outY) *outY = s_t.echoY;
    return 1;
}

int Tact256DecoyStage(float elapsedSeconds) {
    if (elapsedSeconds < 3.0f) return 0;  /* 0-3s footsteps */
    if (elapsedSeconds < 6.0f) return 1;  /* 3-6s breathing/rustle */
    if (elapsedSeconds < 10.0f) return 2; /* 6-10s sprint */
    return 3;                             /* 10-14s knock/gasp */
}

float Tact256DecoyInspectFloor(int tier) {
    static const float minObs[4] = { 999.0f, 8.0f, 5.0f, 3.0f };
    if (tier < 0) tier = 0;
    if (tier > 3) tier = 3;
    return minObs[tier];
}

int Tact256PhaseCanStartCast(void) {
    if (ControlActive()) return 0;       /* Forbidden while fully bound */
    if (hiddenIn >= 0) return 0;
    if (s_t.phaseCooldown > 0.0f) return 0;
    if (s_t.phaseCasting) return 0;
    return 1;
}
int Tact256PhaseStartCast(void) {
    if (!Tact256PhaseCanStartCast()) return 0;
    s_t.phaseCasting = 1;
    s_t.phaseCastTimer = 0.8f;
    return 1;
}
int Tact256PhaseCasting(void) { return s_t.phaseCasting; }
float Tact256PhaseCastProgress(void) {
    if (!s_t.phaseCasting) return 0.0f;
    float p = 1.0f - s_t.phaseCastTimer / 0.8f;
    return p < 0.0f ? 0.0f : (p > 1.0f ? 1.0f : p);
}
float Tact256PhaseCooldownLeft(void) { return s_t.phaseCooldown; }
void Tact256PhaseCancelCast(void) { s_t.phaseCasting = 0; s_t.phaseCastTimer = 0.0f; }
int Tact256PhaseRecordTeleport(void) {
    if(phaseCharges<=0 || s_t.phaseCooldown>0)return 0;
    s_t.phaseCooldown = 15.0f;
    s_t.phaseCasting = 0;
    s_t.phaseCastTimer = 0.0f;
    return 1;
}
int Tact256PhaseTeleportsRemaining(void) { return phaseOwned?phaseCharges:0; }
float Tact256PhaseCastRemaining(void){return s_t.phaseCasting?s_t.phaseCastTimer:0.f;}
int Tact256RestorePhaseCast(float seconds){
    if(!isfinite(seconds)||seconds<=0||seconds>.8f||s_t.phaseCooldown>0)return 0;
    s_t.phaseCasting=1;s_t.phaseCastTimer=seconds;return 1;
}
void Tact256RestorePhaseCooldown(unsigned ms){
    s_t.phaseCooldown=ms<=15000?ms*.001f:0.f;
}

/* ================================================================== */
/* 8.2 Specialist 7 rules                                             */
/* ================================================================== */
void Tact256AddWebBanZone(float x, float y, float radius, float seconds) {
    int slot = 0;
    for (int i = 0; i < TACT_BAN_MAX; i++) {
        if (s_t.webBans[i].ttl <= 0.0f) { slot = i; break; }
        if (s_t.webBans[i].ttl < s_t.webBans[slot].ttl) slot = i;
    }
    s_t.webBans[slot] = (TactZone256){ x, y, radius, seconds };
}

int Tact256WebForbiddenAt(float x, float y) {
    for (int i = 0; i < TACT_BAN_MAX; i++) {
        if (s_t.webBans[i].ttl > 0.0f &&
            Dist2(x, y, s_t.webBans[i].x, s_t.webBans[i].y) <= s_t.webBans[i].radius * s_t.webBans[i].radius)
            return 1;
    }
    return 0;
}

float Tact256PrismBlindSeconds(int tier) {
    static const float v[4] = { 3.5f, 3.5f, 3.0f, 2.5f };
    if (tier < 0) tier = 0;
    if (tier > 3) tier = 3;
    return v[tier];
}

void Tact256AddDustField(float x, float y, float radius, float seconds) {
    int slot = 0;
    for (int i = 0; i < TACT_DUST_MAX; i++) {
        if (s_t.dustFields[i].ttl <= 0.0f) { slot = i; break; }
        if (s_t.dustFields[i].ttl < s_t.dustFields[slot].ttl) slot = i;
    }
    s_t.dustFields[slot] = (TactZone256){ x, y, radius, seconds };
}

int Tact256DustRevealsAt(float x, float y) {
    for (int i = 0; i < TACT_DUST_MAX; i++) {
        if (s_t.dustFields[i].ttl > 0.0f &&
            Dist2(x, y, s_t.dustFields[i].x, s_t.dustFields[i].y) <= s_t.dustFields[i].radius * s_t.dustFields[i].radius &&
            HasLOS(x, y, s_t.dustFields[i].x, s_t.dustFields[i].y))
            return 1;
    }
    return 0;
}

void Tact256TriggerTraceSuppress(float seconds) {
    if (seconds > s_t.traceSuppressT) s_t.traceSuppressT = seconds;
}
float Tact256TraceSuppressRemaining(void) { return s_t.traceSuppressT; }

static int TetherCoins(float x,float y,float radius,int apply) {
    int cleared = 0;
    float r2 = radius * radius;
    for (int i = 0; i < EVO_ZONES; i++) {
        if (evolution.zones[i].ttl > 0.0f && evolution.zones[i].kind == EVO_ZONE_COINS &&
            Dist2(x, y, evolution.zones[i].x, evolution.zones[i].y) <= r2 &&
            VerticalContact(x,y,evolution.zones[i].x,evolution.zones[i].y) &&
            HasLOS(x, y, evolution.zones[i].x, evolution.zones[i].y)) {
            if(apply)evolution.zones[i].ttl = 0.0f;
            cleared++;
        }
    }
    return cleared;
}
int Tact256TetherDisruptFakeCoins(float x,float y,float radius){return TetherCoins(x,y,radius,1);}
int Tact256TetherDetectFakeCoins(float x,float y,float radius){return TetherCoins(x,y,radius,0);}

/* ================================================================== */
/* 13.3 Four-tier wrench 3-branch & 10 environmental interactions     */
/* ================================================================== */
int Tact256WrenchUpgradeCost(int currentLevel) {
    static const int cost[3] = { 100, 220, 400 };
    if (currentLevel < 0 || currentLevel >= 3) return -1;
    return cost[currentLevel];
}

#include "station7.h"
void Tact256WrenchBaseSpec(WrenchActionKind kind, int level, WrenchActionSpec *out) {
    if (!out) return;
    if (level < 0) level = 0;
    if (level > 3) level = 3;
    static const float lightCd[4]    = { 6.0f, 5.5f, 5.0f, 5.0f };
    static const float heavyCd[4]    = { 8.0f, 7.0f, 6.0f, 5.0f };
    static const float heavyRange[4] = { 1.75f, 1.80f, 1.85f, 1.90f };
    static const float heavyKnock[4] = { 2.80f, 3.00f, 3.20f, 3.50f };
    if (kind == WRENCH_ACT_PERFECT) {
        *out = (WrenchActionSpec){
            WRENCH_ACT_PERFECT, 1.65f, 0.67559f /* cos(47.5 deg) */, 3.20f, 2.50f, 5.0f, 0.0f
        };
    } else if (kind == WRENCH_ACT_HEAVY) {
        *out = (WrenchActionSpec){
            WRENCH_ACT_HEAVY, heavyRange[level], 0.60876f /* cos(52.5 deg) */,
            heavyKnock[level], 2.00f, heavyCd[level], 12.0f
        };
    } else {
        *out = (WrenchActionSpec){
            WRENCH_ACT_LIGHT, 1.45f, 0.76604f /* cos(40 deg) */, 1.60f, 1.00f, lightCd[level], 6.0f
        };
    }
}
void Tact256WrenchSpec(WrenchActionKind kind,int level,WrenchActionSpec *out){
    if(!out)return;
    Tact256WrenchBaseSpec(kind,level,out);
    if(StationPart7(P7_WRENCH)==1)out->range+=.35f;
    if(StationPart7(P7_WRENCH)==2){
        out->stun*=1.35f;
        if(kind!=WRENCH_ACT_PERFECT)out->cooldown+=.5f;
    }
}

float Tact256PerfectCounterWindow(int difficulty) {
    /* 13.3: Easy 0.35s, Normal 0.22s, Hard 0.15s; never compressed by tier. */
    static const float win[3] = { 0.35f, 0.22f, 0.15f };
    if (difficulty < 0) difficulty = 0;
    if (difficulty > 2) difficulty = 2;
    return win[difficulty];
}

int Tact256ActorTelegraphTimeLeft(int evoId, float *outTimeLeft) {
    if (evoId < 0 || evoId >= EVO_ACTORS) return 0;
    const EvoActor *a = &evolution.actors[evoId];
    /* Explicit attack windup phase in Evolution or Pred256 action state. */
    /* Hunter phase 1 is listening, not a strike. Light charges use aux. */
    if(evoId>=EVO_LIGHT && evoId<EVO_LIGHT+2 && (a->phase==4||a->phase==5) && a->aux>0){
        if(outTimeLeft)*outTimeLeft=a->aux;
        return 1;
    }
    if (evoId>=EVO_LIGHT && a->phase == 1 && a->timer > 0.0f) {
        if (outTimeLeft) *outTimeLeft = a->timer;
        return 1;
    }
    if (evoId == EVO_WARDEN && a->phase == 2 && a->timer > 0.0f) {
        if (outTimeLeft) *outTimeLeft = a->timer;
        return 1;
    }
    if (evoId == EVO_SPIDER) {
        const PredSpiderCeiling *ceil = Pred256SpiderCeilingState();
        if (ceil && ceil->active && ceil->phase == 1 && ceil->timer > 0.0f) {
            if (outTimeLeft) *outTimeLeft = ceil->timer;
            return 1;
        }
    }
    if (Pred256GetAction(evoId) == PRED_ACT_WINDUP) {
        float remaining=Pred256ActionRemaining(evoId);
        if(remaining<=0)return 0;
        if(outTimeLeft)*outTimeLeft=remaining;
        return 1;
    }
    return 0;
}

WrenchActionKind Tact256LastWrenchAction(void) { return s_t.lastWrenchAct; }
void Tact256SetLastWrenchAction(WrenchActionKind kind, float feedbackSeconds) {
    s_t.lastWrenchAct = kind;
    s_t.lastWrenchFeedback = feedbackSeconds;
}
float Tact256LastWrenchFeedback(void) { return s_t.lastWrenchFeedback; }

int Tact256WrenchReadyCueCheck(float currentCooldown) {
    if (currentCooldown > 0.0f) {
        s_t.wrenchWasCooling = 1;
        return 0;
    }
    if (s_t.wrenchWasCooling) {
        s_t.wrenchWasCooling = 0;
        return 1; /* Single mechanical click on cooldown completion */
    }
    return 0;
}

const WrenchEnvSpec *Tact256EnvSpec(WrenchEnvKind kind) {
    if ((unsigned)kind >= ENV_WRENCH_COUNT) return NULL;
    return &kEnvSpecs[kind];
}

int Tact256EnvStart(WrenchEnvKind kind, float x, float y) {
    const WrenchEnvSpec *sp = Tact256EnvSpec(kind);
    if (!sp || ControlActive() || s_t.envActive) return 0;
    s_t.fixtureSlot=0;
    s_t.coverSlot=0;
    s_t.targetSlot=0;
    s_t.envActive = 1;
    s_t.envKind = kind;
    s_t.envX = x;
    s_t.envY = y;
    s_t.envElapsed = 0.0f;
    s_t.envDuration = sp->duration * (Sys256EndlessHasAnomaly(END_ANOM_RUST_FACILITY)?1.25f:1.f);
    if (sp->duration <= 0.0f) {
        /* Instant interaction (e.g. pipe knock) */
        MakeNoise(x, y, sp->noise);
        AudioPlayWorld(SFX_METAL_SCRAPE, x, y, 0.72f, sp->noise, 2);
        s_t.envActive = 0;
        return 2; /* Completed immediately */
    }
    return 1;
}

const WrenchEnvSpec *Tact256FixtureSpec(int index){
    const EnvWorldObject *o=Env256WorldObjectAt(index);
    if(!o || !o->active)return NULL;
    if(EnvP1FloorActive()){
        if(o->kind==ENV_OBJ_MOVABLE_SHELF&&(o->p1.flags&P5_EPOCH)&&o->state)return NULL;
        static const WrenchEnvSpec specs[]={
          {ENV_WRENCH_BREAK_PLANK,"SWEEP GLASS","清理碎玻璃",1.5f,4},
          {ENV_WRENCH_BREAK_PLANK,"TEAR MEMBRANE","撕开薄膜",1.3f,12},
          {ENV_WRENCH_BREAK_PLANK,"BREAK PLANKS","拆除木板",2.f,16},
          {ENV_WRENCH_BREAK_PLANK,"RUPTURE JOINT","破坏接头",1.2f,18},
          {ENV_WRENCH_BREAK_PLANK,"RELEASE CARGO","释放挂钩",1.2f,22},
          {ENV_WRENCH_PRY_PANEL,"SERVICE CABINET","检修电柜",2.f,15},
          {ENV_WRENCH_BREAK_PLANK,"PRY DOOR","撬开检修门",1.2f,12}
        };
        const int kinds[]={ENV_OBJ_BROKEN_GLASS,ENV_OBJ_BIO_MEMBRANE,ENV_OBJ_DECAYED_PLANK,ENV_OBJ_LEAK_PIPE,ENV_OBJ_HANGING_CARGO,ENV_OBJ_SERVICE_CAB,ENV_OBJ_ACCESS_DOOR};
        for(unsigned k=0;k<sizeof kinds/sizeof *kinds;k++)if((int)o->kind==kinds[k])return o->state?NULL:&specs[k];
        if(o->kind==ENV_OBJ_ACCESS_DOOR&&o->state)return NULL;
        if(o->kind==ENV_OBJ_LIGHT_SWITCH)return NULL;
    }
    switch(o->kind){
    case ENV_OBJ_BREAKER_SUB:return Tact256EnvSpec(ENV_WRENCH_TEMP_POWER);
    case ENV_OBJ_MOVABLE_SHELF:return Tact256EnvSpec(ENV_WRENCH_PRY_SHELF);
    case ENV_OBJ_STEAM_VALVE:return Tact256EnvSpec(ENV_WRENCH_TURN_VALVE);
    case ENV_OBJ_SERVICE_CAB:return Tact256EnvSpec(ENV_WRENCH_PRY_PANEL);
    case ENV_OBJ_ACCESS_DOOR:return Tact256EnvSpec(ENV_WRENCH_BREAK_PLANK);
    case ENV_OBJ_LIGHT_SWITCH:return !o->state ? Tact256EnvSpec(ENV_WRENCH_FIX_LAMP) : NULL;
    default:return NULL;
    }
}
static int FixtureReady(int index){
    const EnvWorldObject *o=Env256WorldObjectAt(index);
    if(!o || !o->active || o->cooldown>0 || o->usesLeft<=0 ||
       ((s_t.envActive&&EnvP1FloorActive()&&s_t.fixtureSlot==index+1)?
        !EnvP1FixtureStillFocused(index,posX,posY):Env256FindNearestObject(posX,posY,1.8f)!=index))return 0;
    if(o->kind==ENV_OBJ_MOVABLE_SHELF && (stamina<15 || o->state))return 0;
    return !((o->kind==ENV_OBJ_ACCESS_DOOR || o->kind==ENV_OBJ_SERVICE_CAB) && o->state);
}
int Tact256FixtureStart(int index){
    const WrenchEnvSpec *sp=Tact256FixtureSpec(index);
    const EnvWorldObject *o=Env256WorldObjectAt(index);
    float tx=0,ty=0;
    if(o&&o->kind==ENV_OBJ_MOVABLE_SHELF&&EnvP1FloorActive()){
        const char *why=NULL;if(!EnvP1ShelfPreview(index,posX,posY,&tx,&ty,&why)){
            if(why){pickupMsg=why;pickupMsgTimer=1.2f;}return 0;
        }
    }
    if(!sp || !FixtureReady(index))return 0;
    if(Tact256EnvStart(sp->kind,o->x,o->y)!=1)return 0;
    if(EnvP1FloorActive()){
        s_t.envDuration=sp->duration*(Sys256EndlessHasAnomaly(END_ANOM_RUST_FACILITY)?1.25f:1.f);
    }
    s_t.fixtureSlot=index+1;
    if(o->kind==ENV_OBJ_MOVABLE_SHELF&&EnvP1FloorActive()){
        s_t.shelfEndX=tx;s_t.shelfEndY=ty;s_t.envDuration=1.8f;
    }
    return 1;
}
/* A broken locker is not a generated world fixture. Bind the hold to its real
   identity and charge exactly once, only after a still-valid completed hold. */
static int CoverRepairReady(int index) {
    if(index<0 || index>=hideSpotCount || !hideSpots[index].active ||
       !hideSpots[index].broken || hiddenIn>=0 || DailyForbidHide() ||
       ControlActive() || Pred256CoverTempBrokenLeft(index)>0) return 0;
    int price=Config256HideRepairPrice(hideRepairCount);
    if(price<0 || WalletRun()<price)return 0;
    return InteractionCanFocus(ANCHOR_HIDESPOT,index,hideSpots[index].x,hideSpots[index].y,1.2f,.35f);
}
int Tact256CoverRepairStart(int index) {
    if(!CoverRepairReady(index) ||
       Tact256EnvStart(ENV_WRENCH_REPAIR_COVER,hideSpots[index].x,hideSpots[index].y)!=1)return 0;
    s_t.coverSlot=index+1;
    return 1;
}
static int AimServiceSpot(float x,float y){
    float dx=x-posX,dy=y-posY,d2=dx*dx+dy*dy;
    return d2 <= 1.45f*1.45f && dx*dirX+dy*dirY>=.65f*sqrtf(d2) && HasLOS(posX,posY,x,y);
}
static int ServiceSpot(WrenchEnvKind kind,int index,float *x,float *y){
    if(kind==ENV_WRENCH_PROBE_CRATE && index>=0 && index<containerCount){
        const Container *c=&containers[index];
        if(!c->active || c->searched)return 0;
        *x=c->x;*y=c->y;
        return InteractionCanFocus(ANCHOR_CONTAINER,index,*x,*y,1.45f,.65f);
    }else if(kind==ENV_WRENCH_CLEAR_WEB && index>=0 && index<PRED_WEB_MAX){
        const PredWebPatch *w=Pred256WebPatchAt(index);
        if(!w || !(w->ttl>0))return 0;
        *x=w->x;*y=w->y;
    }else if(kind==ENV_WRENCH_CLEAR_WEB && index>=PRED_WEB_MAX && index<PRED_WEB_MAX+2){
        const EvoZone *w=&evolution.zones[index-PRED_WEB_MAX];
        if(!(w->ttl>0) || w->kind!=EVO_ZONE_WEB)return 0;
        *x=w->x;*y=w->y;
    }else return 0;
    return AimServiceSpot(*x,*y);
}
int Tact256FindScrapeWeb(void){
    float best=1.45f*1.45f; int index=-1;
    for(int i=0;i<PRED_WEB_MAX+2;i++){
        float x,y;if(!ServiceSpot(ENV_WRENCH_CLEAR_WEB,i,&x,&y))continue;
        float d=Dist2(x,y,posX,posY);if(d<best){best=d;index=i;}
    }
    return index;
}
int Tact256ServiceTargetStart(WrenchEnvKind kind,int index){
    float x,y;
    if(hiddenIn>=0 || ControlActive() || DailyForbidWrench() || !ServiceSpot(kind,index,&x,&y) ||
        Tact256EnvStart(kind,x,y)!=1)return 0;
    s_t.targetSlot=index+1;
    return 1;
}
int EnvP1ShelfLatched(int index,float *x,float *y){
    if(!s_t.envActive||s_t.envKind!=ENV_WRENCH_PRY_SHELF||s_t.fixtureSlot!=index+1)return 0;
    if(x)*x=s_t.shelfEndX;
    if(y)*y=s_t.shelfEndY;
    return 1;
}
int Tact256EnvActive(void) { return s_t.envActive; }
WrenchEnvKind Tact256EnvCurrentKind(void) { return s_t.envKind; }
int Tact256ActiveFixture(void){return s_t.envActive?s_t.fixtureSlot-1:-1;}
float Tact256EnvSeconds(void){return s_t.envActive?s_t.envDuration:0.f;}
float Tact256EnvProgress(void) {
    if (!s_t.envActive || s_t.envDuration <= 0.001f) return 0.0f;
    float p = s_t.envElapsed / s_t.envDuration;
    return p > 1.0f ? 1.0f : p;
}
void Tact256EnvInterruptByHit(void) {
    s_t.envActive = 0;
    s_t.envElapsed = 0.0f;
}

int Tact256EnvTick(float dt) {
    if (!s_t.envActive || !(dt > 0.0f)) return 0;
    int index=s_t.fixtureSlot-1;
    int cover=s_t.coverSlot-1, target=s_t.targetSlot-1;
    if(target>=0){
        float x,y;
        if(hiddenIn>=0 || ControlActive() || (s_t.envKind==ENV_WRENCH_PROBE_CRATE && (hoverKind!=1 || hoverIndex!=target)) ||
           !ServiceSpot(s_t.envKind,target,&x,&y) ||
           Dist2(s_t.envX,s_t.envY,x,y)>.0001f){
            Tact256EnvInterruptByHit();return 0;
        }
    }
    if(cover>=0 && !CoverRepairReady(cover)){Tact256EnvInterruptByHit();return 0;}
    if(index>=0 && s_t.envKind==ENV_WRENCH_PRY_SHELF && EnvP1FloorActive()){
        const char *why=NULL;if(!EnvP1ShelfLandingValid(index,posX,posY,s_t.shelfEndX,s_t.shelfEndY,&why)){
            Tact256EnvInterruptByHit();if(why){pickupMsg=why;pickupMsgTimer=1.2f;}return 0;
        }
    }
    if(index>=0 && (!FixtureReady(index) || ControlActive() || hiddenIn>=0)){
        if(EnvP1FloorActive()){pickupMsg=Tr("TARGET LOST","目标已丢失");pickupMsgTimer=1.2f;}
        Tact256EnvInterruptByHit();
        return 0;
    }
    s_t.envElapsed += dt;
    if (s_t.envElapsed >= s_t.envDuration) {
        const WrenchEnvSpec *sp = Tact256EnvSpec(s_t.envKind);
        if(target>=0){
            Tact256EnvInterruptByHit();
            if(s_t.envKind==ENV_WRENCH_CLEAR_WEB){
                EvolutionClearWeb(s_t.envX,s_t.envY,.15f);
                pickupMsg=Tr("WEB CLEARED","蛛网已清除");
            }else{
                /* Probe exactly the selected box. Never unlock, search, award loot or strike another actor. */
                int found=0;
                for(int i=0;i<mimicCount;i++)if(mimics[i].containerIdx==target && mimics[i].state==MIM_DISGUISED){
                    found=MimicWrenchArc(posX,posY,atan2f(dirY,dirX),1.45f,.65f,i,0,0);break;
                }
                pickupMsg=found?Tr("MIMIC REVEALED","已识破宝箱怪"):Tr("NO REACTION","箱体无反应");
            }
            MakeNoise(s_t.envX,s_t.envY,sp->noise);
            pickupMsgTimer=1.2f;return 1;
        }
        if(cover>=0){
            int price=Config256HideRepairPrice(hideRepairCount);
            Tact256EnvInterruptByHit();
            if(price<0 || !WalletSpendRun(price)) return 0;
            hideSpots[cover].broken=0;
            Pred256CoverSetTempBroken(cover,0);
            hideRepairCount++;
            MakeNoise(s_t.envX,s_t.envY,sp->noise);
            PlaySfx(SFX_GLASS,.6f);
            pickupMsg=Tr("HIDE SPOT REPAIRED","藏点已修好");
            pickupMsgTimer=1.6f;
            return 1;
        }
        if(index>=0){
            static char message[128];
            Tact256EnvInterruptByHit();
            if(Env256FixtureNeedsRepair(index)){
                if(!Env256FinishFixtureRepair(index))return 0;
                if(sp)MakeNoise(s_t.envX,s_t.envY,sp->noise);
                PlaySfx(SFX_POWER,.45f);
                pickupMsg=Tr("DEVICE REPAIRED / ACTIVATE AGAIN","装置已修好，再按键启动");
                pickupMsgTimer=1.6f;return 1;
            }
            if(sp && sp->kind==ENV_WRENCH_PRY_SHELF && EnvP1FloorActive()){
                int ok=EnvP1ShelfCommit(index,posX,posY,s_t.shelfEndX,s_t.shelfEndY,message,sizeof message);
                if(message[0]){pickupMsg=message;pickupMsgTimer=1.5f;}return ok;
            }
            if(!Env256InteractObject(index,posX,posY,message,sizeof message)){
                if(EnvP1FloorActive()&&message[0]){pickupMsg=message;pickupMsgTimer=1.5f;}
                return 0;
            }
            if(sp && !EnvP1FloorActive() && sp->kind!=ENV_WRENCH_TURN_VALVE && sp->kind!=ENV_WRENCH_PRY_SHELF)
                MakeNoise(s_t.envX,s_t.envY,sp->noise);
            pickupMsg=message[0]?message:Tr("SERVICE COMPLETE","检修完成");
            pickupMsgTimer=1.5f;
            return 1;
        }
        if (sp) {
            MakeNoise(s_t.envX, s_t.envY, sp->noise);
            if (s_t.envKind == ENV_WRENCH_CLEAR_WEB)
                EvolutionClearWeb(s_t.envX, s_t.envY, 2.0f);
            AudioPlayWorld(SFX_POWER, s_t.envX, s_t.envY, 0.55f, sp->noise, 1);
        }
        s_t.envActive = 0;
        s_t.envElapsed = 0.0f;
        return 1;
    }
    return 0;
}

/* ================================================================== */
/* 8.5 Tactical wheel (5 categories, 40% slow-mo <= 2s real time)     */
/* ================================================================== */
static const int kWheelItems[WHEEL_CAT_COUNT][5] = {
    { 1, 5, -1, -1, -1 },      /* LURE: Sling, Decoy */
    { 0, 4, 11, -1, -1 },      /* RECON: Flare, Echo, Reveal Dust */
    { 2, 3, 7, -1, -1 },       /* CONTROL: Smoke, Glue, Dampener */
    { 8, 9, 10, 12, 13 },      /* COUNTER: Prism, Solvent, Tether, Trace, Jammer */
    { 6, -1, -1, -1, -1 }      /* ESCAPE: Phase Beacon */
};
static const int kWheelCounts[WHEEL_CAT_COUNT] = { 2, 3, 3, 5, 1 };

/* IDs remain independent in the backpack, wire format, workbench and actual consumption. */
static const signed char groups[5][3][2]={
 {{1,-1},{5,-1},{-1,-1}}, {{0,-1},{4,11},{-1,-1}},
 {{2,-1},{3,-1},{7,12}}, {{8,13},{9,-1},{10,-1}}, {{6,-1},{-1,-1},{-1,-1}}
};
static const int rows[5]={2,2,3,3,1};
int wheelToggleMode, wheelFlatLayout;
int Tact256WheelOpen(void){return s_t.wheelOpen;}
int Tact256WheelRowCount(int c){return c<0||c>=5?0:wheelFlatLayout?kWheelCounts[c]:rows[c];}
int Tact256WheelCell(int c,int row,int side){
    if(row<0||row>=Tact256WheelRowCount(c)||side<0||side>1)return -1;
    return wheelFlatLayout?(side?-1:kWheelItems[c][row]):groups[c][row][side];
}
int Tact256WheelPending(void){return s_t.wheelOpen?s_t.pending:-1;}
int Tact256WheelExpired(void){return s_t.wheelOpen && PlatNow()-s_t.wheelStart>=2.;}
/* Both clocks measure the same hold. Use the larger elapsed value, not their sum;
   a stalled drawing frame must neither unlock free slow time nor charge it twice. */
static void WheelSpendElapsed(float dt){
    s_t.wheelSimElapsed+=dt;
    float elapsed=fminf(2.f,fmaxf(s_t.wheelSimElapsed,(float)(PlatNow()-s_t.wheelStart)));
    float delta=fmaxf(0,elapsed-s_t.wheelAge);
    s_t.wheelSlowRemaining=fmaxf(0,s_t.wheelSlowRemaining-delta);
    s_t.wheelAge=fmaxf(s_t.wheelAge,elapsed);
}
void Tact256WheelSetOpen(int open){
    if(open){
        if(s_t.wheelOpen || s_t.wheelReopenCd>0 || s_t.wheelSlowRemaining<=.001f)return;
        s_t.wheelOpen=1;s_t.pending=-1;s_t.wheelAge=s_t.wheelSimElapsed=0;s_t.wheelStart=PlatNow();
    }else if(s_t.wheelOpen){
        WheelSpendElapsed(0);s_t.wheelOpen=0;s_t.pending=-1;s_t.wheelReopenCd=.35f;
    }
}
void Tact256WheelConfirm(void){
    if(AirP6External()&&air.phase==AIR_READY){Tact256WheelSetOpen(0);return;}
    int id=Tact256WheelPending();
    if(!Tact256WheelExpired() && id>=0 && InventoryCount(id)>0)throwSelected=id;
    Tact256WheelSetOpen(0);
}
int Tact256WheelCategory(void){return s_t.wheelCat;}
void Tact256WheelSetCategory(int c){int n=((c%5)+5)%5;if(n!=s_t.wheelCat)s_t.pending=-1;s_t.wheelCat=n;}
void Tact256WheelPick(int row,int side){
    if(!s_t.wheelOpen)return;
    int a=Tact256WheelCell(s_t.wheelCat,row,0),b=Tact256WheelCell(s_t.wheelCat,row,1);
    int first=a>=0&&InventoryCount(a)>0,second=b>=0&&InventoryCount(b)>0;
    if(!first&&!second){s_t.pending=-1;return;}
    if(!first)s_t.pending=b;else if(!second)s_t.pending=a;
    else if(side>=0)s_t.pending=side?b:a;
    else s_t.pending=s_t.pending==a?b:a;
}
void Tact256WheelCycle(int steps){
    if(!s_t.wheelOpen || !steps)return;
    int ids[14],cats[14],n=0,at=-1;
    for(int c=0;c<5;c++)for(int r=0;r<Tact256WheelRowCount(c);r++)for(int k=0;k<2;k++){
        int id=Tact256WheelCell(c,r,k);
        if(id>=0 && InventoryCount(id)>0){ids[n]=id;cats[n]=c;if(id==(s_t.pending>=0?s_t.pending:throwSelected))at=n;n++;}
    }
    if(n){if(at<0)at=steps>0?-1:0;at=((at+steps)%n+n)%n;s_t.wheelCat=cats[at];s_t.pending=ids[at];}
}
int Tact256WheelItemCount(int c){return c>=0&&c<5?kWheelCounts[c]:0;}
int Tact256WheelItemAt(int c,int i){return i>=0 && i<Tact256WheelItemCount(c)?kWheelItems[c][i]:-1;}
float Tact256WheelTimeScale(int difficulty){
    if (!CanityRules256Active()||!s_t.wheelOpen||difficulty>=DIFF_HARD)return 1.f;
    return s_t.wheelSlowRemaining>0?.4f:1.f;
}
void Tact256WheelTickReal(float dt){
    if(!(dt>0)||!isfinite(dt))return;
    if(s_t.wheelOpen){
        WheelSpendElapsed(dt);
        if(s_t.wheelAge>=2.f || Tact256WheelExpired() || s_t.wheelSlowRemaining<=.0001f)Tact256WheelSetOpen(0);
    }else{
        s_t.wheelReopenCd=fmaxf(0,s_t.wheelReopenCd-dt);
        s_t.wheelSlowRemaining=fminf(2.f,s_t.wheelSlowRemaining+.5f*dt);
    }
}
float Tact256WheelSlowLeft(void){return s_t.wheelSlowRemaining;}
float Tact256WheelReadyIn(void){return fmaxf(s_t.wheelReopenCd,fmaxf(0,.0011f-s_t.wheelSlowRemaining)*2.f);}
void Tact256WheelRestore(int ms){Tact256WheelSetOpen(0);s_t.wheelSlowRemaining=fminf(2.f,fmaxf(0,ms*.001f));s_t.wheelReopenCd=.35f;}

/* ================================================================== */
/* Per-frame tick                                                     */
/* ================================================================== */
void Tact256Tick(float dt) {
    if (!(dt > 0.0f) || !isfinite(dt)) return;
    if (s_t.echoActive) {
        s_t.echoElapsed += dt;
        s_t.echoTtl -= dt;
        if (s_t.echoTtl <= 0.0f) { s_t.echoActive = 0; s_t.echoTtl = 0.0f; }
    }
    if (s_t.phaseCooldown > 0.0f)
        s_t.phaseCooldown = fmaxf(0.0f, s_t.phaseCooldown - dt);
    if (s_t.phaseCasting) {
        if (ControlActive() || hiddenIn >= 0) {
            Tact256PhaseCancelCast();
        } else {
            s_t.phaseCastTimer -= dt;
            if (s_t.phaseCastTimer <= 0.0f) {
                s_t.phaseCastTimer = 0.0f;
                /* Caller (loop_frame) checks completion and performs teleport. */
            }
        }
    }
    for (int i = 0; i < TACT_BAN_MAX; i++)
        if (s_t.webBans[i].ttl > 0.0f) s_t.webBans[i].ttl = fmaxf(0.0f, s_t.webBans[i].ttl - dt);
    for (int i = 0; i < TACT_DUST_MAX; i++)
        if (s_t.dustFields[i].ttl > 0.0f) s_t.dustFields[i].ttl = fmaxf(0.0f, s_t.dustFields[i].ttl - dt);
    if (s_t.traceSuppressT > 0.0f)
        s_t.traceSuppressT = fmaxf(0.0f, s_t.traceSuppressT - dt);
    if (s_t.lastWrenchFeedback > 0.0f)
        s_t.lastWrenchFeedback = fmaxf(0.0f, s_t.lastWrenchFeedback - dt);
}

#ifdef _WIN32
#include "network/net_room_image.h"
void RoomFields_tactical_256(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(s_t);
#undef FIELD
}
#endif
