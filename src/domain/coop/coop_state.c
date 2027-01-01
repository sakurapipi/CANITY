#include "coop/coop_session.h"
#include "coop/coop_pressure.h"
#include "state.h"
#include "config_256.h"
#include "world_api.h"
#include "loop_api.h"
#include "render.h"
#include "entity.h"
#include "airlock.h"
#include "protocol.h"
#include "tactical_tools.h"
#include "wallet.h"
#include "player_api.h"
#include "present_api.h"
#include "phase.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

static CoopWorldState s_coop;
static int s_boundPid = -1;

/* Saved single-player global snapshot when entering CoopBindPlayerContext,
 * ensuring single-player state can never be contaminated by coop ticks. */
typedef struct {
    int valid, fixedSeed, carryAtRunStart,runInProgress,hasSave,currentLevel,isEndlessRun,dailyMode,campaignMode,trainingMode,breakerOpen;
    unsigned seed;
    float posX, posY, dirX, dirY, planeX, planeY;
    float sanity, battery, stamina, staminaIdle;
    int flashlightOn, sprinting, hiddenIn;
    int flares, bottles, smokeBombs, gluePots, echoBolts, decoys, phaseBeacons;
    int tacticalInv[TOOL_COUNT];
    int throwSelected, isCharging;
    float mouseCharge, throwCd, wrenchCd;
    int carryGold;
    int role;
    float roleCooldown;
    Airlock257 airSnap;
} SingleGlobalGuard;

static SingleGlobalGuard s_singleGuard;

CoopWorldState *CoopWorld(void) { return &s_coop; }
int CoopIsActive(void) { return s_coop.active; }

static void InitPlayerRoleDefaults(CoopPlayerState *p, int role) {
    if (role < 0 || role > 3) role = 0;
    p->role = role;
    p->sanityMax  = (float)ProtocolRoleBase(role, 0);
    p->batteryMax = (float)ProtocolRoleBase(role, 1);
    p->staminaMax = (float)ProtocolRoleBase(role, 2);
    if (p->sanityMax <= 0.0f)  p->sanityMax = 100.0f;
    if (p->batteryMax <= 0.0f) p->batteryMax = 150.0f;
    if (p->staminaMax <= 0.0f) p->staminaMax = 100.0f;
    p->sanity  = p->sanityMax;
    p->battery = p->batteryMax;
    p->stamina = p->staminaMax;
}

static void ClearAllReadyFlags(void) {
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        s_coop.players[i].ready = 0;
    }
    s_coop.roster.countdownActive = 0;
    s_coop.roster.countdownSec = 0.0f;
}

static void RestoreSolo(void) {
    if (!s_singleGuard.valid) return;
    posX = s_singleGuard.posX;
    posY = s_singleGuard.posY;
    dirX = s_singleGuard.dirX;
    dirY = s_singleGuard.dirY;
    planeX = s_singleGuard.planeX;
    planeY = s_singleGuard.planeY;
    sanity = s_singleGuard.sanity;
    battery = s_singleGuard.battery;
    stamina = s_singleGuard.stamina;
    staminaIdle = s_singleGuard.staminaIdle;
    flashlightOn = s_singleGuard.flashlightOn;
    sprinting = s_singleGuard.sprinting;
    hiddenIn = s_singleGuard.hiddenIn;
    flares = s_singleGuard.flares;
    bottles = s_singleGuard.bottles;
    smokeBombs = s_singleGuard.smokeBombs;
    gluePots = s_singleGuard.gluePots;
    echoBolts = s_singleGuard.echoBolts;
    decoys = s_singleGuard.decoys;
    phaseBeacons = s_singleGuard.phaseBeacons;
    throwSelected = s_singleGuard.throwSelected;
    isCharging = s_singleGuard.isCharging;
    mouseCharge = s_singleGuard.mouseCharge;
    throwCd = s_singleGuard.throwCd;
    wrenchCd = s_singleGuard.wrenchCd;
    carryGold = s_singleGuard.carryGold;
    protocolRun.role = s_singleGuard.role;
    protocolRun.cooldown = s_singleGuard.roleCooldown;
    air = s_singleGuard.airSnap;
    carryAtRunStart = s_singleGuard.carryAtRunStart;
    runInProgress = s_singleGuard.runInProgress;
    hasSave = s_singleGuard.hasSave;
    currentLevel = s_singleGuard.currentLevel;
    isEndlessRun = s_singleGuard.isEndlessRun;
    dailyMode = s_singleGuard.dailyMode;
    campaignMode = s_singleGuard.campaignMode;
    trainingMode = s_singleGuard.trainingMode;
    breakerOpen = s_singleGuard.breakerOpen;
    memcpy(tactical.inventory,s_singleGuard.tacticalInv,sizeof(s_singleGuard.tacticalInv));
    Config256SetSeedOverride(s_singleGuard.fixedSeed,s_singleGuard.seed);
    s_singleGuard.valid=0;
}
void CoopSessionReset(void) {
    RestoreSolo();
    memset(&s_coop, 0, sizeof(s_coop));
    s_boundPid = -1;
    s_singleGuard.valid = 0;
    s_coop.roster.hostPlayerId = 0;
    s_coop.roster.configVersion = 1u;
    s_coop.roster.mode = COOP_MODE_NORMAL;
    s_coop.roster.tier = COOP_TIER_2;
    s_coop.roster.maxPlayers = 4;
    s_coop.localView.localPlayerId = 0;
    s_coop.localView.spectatePlayerId = -1;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        CoopPlayerState *p = &s_coop.players[i];
        p->id = i;
        p->hiddenIn = -1;
        p->cabinBoothSlot = -1;
        p->dragTargetId = -1;
        p->dirX = 1.0f; p->dirY = 0.0f;
        p->planeX = 0.0f; p->planeY = 0.66f;
        p->bankGold = COOP_START_BANK_GOLD;
        InitPlayerRoleDefaults(p, i % 4);
    }
    for (int i = 0; i < MON_HUNTER_MAX; i++) {
        s_coop.hunters[i].targetPlayerId = -1;
        s_coop.hunters[i].targetOwnerPlayerId = -1;
    }
    for (int i = 0; i < MAX_CONTAINERS; i++) {
        s_coop.crateClaims[i].claimedByPid = -1;
    }
}

int CoopSessionCreate(CoopMode mode, CoopTier tier, int maxPlayers, unsigned int seed) {
    CoopSessionReset();
    if (maxPlayers < 2) maxPlayers = 2;
    if (maxPlayers > COOP_MAX_PLAYERS) maxPlayers = COOP_MAX_PLAYERS;
    s_coop.roster.mode = mode;
    s_coop.roster.tier = tier;
    s_coop.roster.maxPlayers = maxPlayers;
    s_coop.roster.configVersion = 1u;
    s_coop.seed = seed ? seed : 0x260C01u;
    s_coop.matchId = s_coop.seed ^ 0xC1260001u;
    s_coop.ruleVersion = 2601u;
    return 1;
}

int CoopSessionJoinSeat(int preferredSlot, const char *name, int role, int principalIndex) {
    int slot = -1;
    if (preferredSlot >= 0 && preferredSlot < s_coop.roster.maxPlayers &&
        s_coop.players[preferredSlot].seat == COOP_SEAT_EMPTY) {
        slot = preferredSlot;
    } else {
        for (int i = 0; i < s_coop.roster.maxPlayers; i++) {
            if (s_coop.players[i].seat == COOP_SEAT_EMPTY) {
                slot = i;
                break;
            }
        }
    }
    if (slot < 0) return -1;

    CoopPlayerState *p = &s_coop.players[slot];
    memset(p, 0, sizeof(*p));
    p->id = slot;
    p->active = 1;
    p->seat = COOP_SEAT_CONNECTED;
    p->life = COOP_LIFE_ALIVE;
    p->hiddenIn = -1;
    p->cabinBoothSlot = -1;
    p->dragTargetId = -1;
    p->draggedByPid = -1;
    p->revivingTargetPid = -1;
    p->revivedByPid = -1;
    p->dirX = 1.0f; p->dirY = 0.0f;
    p->planeX = 0.0f; p->planeY = 0.66f;
    p->bankGold = COOP_START_BANK_GOLD;
    if (principalIndex < 0) principalIndex = 0;
    if (principalIndex > 5) principalIndex = 5;
    if (CoopPrincipalForIndex(principalIndex) > p->bankGold) principalIndex = 0;
    p->principalIndex = principalIndex;
    p->principalGold = CoopPrincipalForIndex(principalIndex);
    p->items[0] = 1; /* 1 glow stick */
    p->items[1] = 2; /* 2 stones */
    p->selectedItem = 1;
    InitPlayerRoleDefaults(p, role);
    if (name && name[0]) {
        snprintf(p->name, sizeof(p->name), "%s", name);
    } else {
        snprintf(p->name, sizeof(p->name), "P%d", slot + 1);
    }

    int count = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (s_coop.players[i].seat != COOP_SEAT_EMPTY) count++;
    }
    s_coop.playerCount = count;
    return slot;
}

int CoopSessionLeaveSeat(int pid) {
    if (pid < 0 || pid >= COOP_MAX_PLAYERS) return 0;
    CoopPlayerState *p = &s_coop.players[pid];
    if (p->seat == COOP_SEAT_EMPTY) return 0;
    p->active = 0;
    p->ready = 0;
    p->seat = COOP_SEAT_EMPTY;
    s_coop.roster.countdownActive = 0;
    s_coop.roster.countdownSec = 0.0f;
    int count = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (s_coop.players[i].seat != COOP_SEAT_EMPTY) count++;
    }
    s_coop.playerCount = count;
    return 1;
}

int CoopSessionSetPublicRules(int actorPid, CoopMode mode, CoopTier tier, int maxPlayers) {
    if (actorPid != s_coop.roster.hostPlayerId) return 0;
    if (maxPlayers < 2) maxPlayers = 2;
    if (maxPlayers > COOP_MAX_PLAYERS) maxPlayers = COOP_MAX_PLAYERS;
    /* Existing and reserved seats keep stable IDs across capacity changes. */
    for (int i = maxPlayers; i < COOP_MAX_PLAYERS; ++i)
        if (s_coop.players[i].seat != COOP_SEAT_EMPTY) return 0;
    if (s_coop.roster.mode != mode || s_coop.roster.tier != tier || s_coop.roster.maxPlayers != maxPlayers) {
        s_coop.roster.mode = mode;
        s_coop.roster.tier = tier;
        s_coop.roster.maxPlayers = maxPlayers;
        s_coop.roster.configVersion++;
        ClearAllReadyFlags();
    }
    return 1;
}

int CoopSessionSetPlayerConfig(int pid, int role, int principalIndex) {
    if (pid < 0 || pid >= COOP_MAX_PLAYERS) return 0;
    CoopPlayerState *p = &s_coop.players[pid];
    if (p->seat != COOP_SEAT_CONNECTED) return 0;
    if (role < 0 || role > 3) return 0;
    if (principalIndex < 0 || principalIndex > 5) return 0;
    if (CoopPrincipalForIndex(principalIndex) > p->bankGold) return 0;
    if (p->role != role || p->principalIndex != principalIndex) {
        InitPlayerRoleDefaults(p, role);
        p->principalIndex = principalIndex;
        p->principalGold = CoopPrincipalForIndex(principalIndex);
        p->ready = 0; /* Personal change clears only this player's ready state. */
        s_coop.roster.countdownActive = 0;
        s_coop.roster.countdownSec = 0.0f;
    }
    return 1;
}

int CoopSessionSetReady(int pid, int ready, unsigned int expectedConfigVersion) {
    if (pid < 0 || pid >= COOP_MAX_PLAYERS) return 0;
    if (expectedConfigVersion != s_coop.roster.configVersion) return 0; /* Stale config rejected */
    CoopPlayerState *p = &s_coop.players[pid];
    if (p->seat != COOP_SEAT_CONNECTED) return 0;
    p->ready = ready ? 1 : 0;
    if (!p->ready) {
        s_coop.roster.countdownActive = 0;
        s_coop.roster.countdownSec = 0.0f;
    }
    return 1;
}

int CoopSessionAllReady(void) {
    int connected = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        const CoopPlayerState *p = &s_coop.players[i];
        if (p->seat == COOP_SEAT_CONNECTED) {
            if (!p->ready) return 0;
            connected++;
        }
    }
    return connected >= 2;
}

void SnapshotSingleGlobals(void) {
    if (s_singleGuard.valid) return;
    s_singleGuard.valid = 1;
    s_singleGuard.fixedSeed=Config256GetSeedOverride(&s_singleGuard.seed);
    s_singleGuard.carryAtRunStart = carryAtRunStart;
    s_singleGuard.runInProgress = runInProgress;
    s_singleGuard.hasSave = hasSave;
    s_singleGuard.currentLevel = currentLevel;
    s_singleGuard.isEndlessRun = isEndlessRun;
    s_singleGuard.dailyMode = dailyMode;
    s_singleGuard.campaignMode = campaignMode;
    s_singleGuard.trainingMode = trainingMode;
    s_singleGuard.breakerOpen = breakerOpen;
    s_singleGuard.posX = posX; s_singleGuard.posY = posY;
    s_singleGuard.dirX = dirX; s_singleGuard.dirY = dirY;
    s_singleGuard.planeX = planeX; s_singleGuard.planeY = planeY;
    s_singleGuard.sanity = sanity; s_singleGuard.battery = battery;
    s_singleGuard.stamina = stamina; s_singleGuard.staminaIdle = staminaIdle;
    s_singleGuard.flashlightOn = flashlightOn; s_singleGuard.sprinting = sprinting;
    s_singleGuard.hiddenIn = hiddenIn;
    s_singleGuard.flares = flares; s_singleGuard.bottles = bottles;
    s_singleGuard.smokeBombs = smokeBombs; s_singleGuard.gluePots = gluePots;
    s_singleGuard.echoBolts = echoBolts; s_singleGuard.decoys = decoys;
    s_singleGuard.phaseBeacons = phaseBeacons;
    memcpy(s_singleGuard.tacticalInv, tactical.inventory, sizeof(s_singleGuard.tacticalInv));
    s_singleGuard.throwSelected = throwSelected;
    s_singleGuard.isCharging = isCharging;
    s_singleGuard.mouseCharge = mouseCharge;
    s_singleGuard.throwCd = throwCd;
    s_singleGuard.wrenchCd = wrenchCd;
    s_singleGuard.carryGold = carryGold;
    s_singleGuard.role = protocolRun.role;
    s_singleGuard.roleCooldown = protocolRun.cooldown;
    s_singleGuard.airSnap = air;
}

void CoopBindPlayerContext(int pid) {
    if (pid < 0 || pid >= COOP_MAX_PLAYERS) return;
    if (!s_singleGuard.valid) SnapshotSingleGlobals();
    const CoopPlayerState *p = &s_coop.players[pid];
    posX = p->posX; posY = p->posY;
    dirX = p->dirX; dirY = p->dirY;
    planeX = p->planeX; planeY = p->planeY;
    sanity = p->sanity; battery = p->battery;
    stamina = p->stamina; staminaIdle = p->staminaIdle;
    flashlightOn = p->flashlightOn; sprinting = p->sprinting;
    hiddenIn = p->hiddenIn;
    flares = p->items[0]; bottles = p->items[1]; smokeBombs = p->items[2];
    gluePots = p->items[3]; echoBolts = p->items[4]; decoys = p->items[5];
    phaseBeacons = p->items[6];
    for (int t = 0; t < TOOL_COUNT; t++) tactical.inventory[t] = p->items[7 + t];
    throwSelected = p->selectedItem;
    isCharging = p->isCharging;
    mouseCharge = p->chargeT;
    throwCd = p->throwCd;
    wrenchCd = p->wrenchCd;
    carryGold = p->carryGold;
    protocolRun.role = p->role;
    protocolRun.cooldown = p->abilityCd;
    air.x = p->airX;
    air.y = p->airY;
    if (p->region == COOP_REGION_MAZE) air.phase = AIR_OUT;
    else air.phase = s_coop.doorSealed ? AIR_READY : AIR_ENTRY;
    s_boundPid = pid;
}

void CoopCommitPlayerContext(int pid) {
    if (pid < 0 || pid >= COOP_MAX_PLAYERS) return;
    CoopPlayerState *p = &s_coop.players[pid];
    p->posX = posX; p->posY = posY;
    p->dirX = dirX; p->dirY = dirY;
    p->planeX = planeX; p->planeY = planeY;
    p->sanity = sanity; p->battery = battery;
    p->stamina = stamina; p->staminaIdle = staminaIdle;
    p->flashlightOn = flashlightOn; p->sprinting = sprinting;
    p->hiddenIn = hiddenIn;
    p->items[0] = flares; p->items[1] = bottles; p->items[2] = smokeBombs;
    p->items[3] = gluePots; p->items[4] = echoBolts; p->items[5] = decoys;
    p->items[6] = phaseBeacons;
    for (int t = 0; t < TOOL_COUNT; t++) p->items[7 + t] = tactical.inventory[t];
    p->selectedItem = throwSelected;
    p->isCharging = isCharging;
    p->chargeT = mouseCharge;
    p->throwCd = throwCd;
    p->wrenchCd = wrenchCd;
    p->carryGold = carryGold;
    p->abilityCd = protocolRun.cooldown;
    p->airX = air.x;
    p->airY = air.y;
    if (s_boundPid == pid) s_boundPid = -1;
}

void CoopSyncLocalViewToEngine(void) {
    if (!s_coop.active) return;
    int viewPid = s_coop.localView.localPlayerId;
    if (viewPid < 0 || viewPid >= COOP_MAX_PLAYERS || !s_coop.players[viewPid].active) viewPid = 0;
    CoopPlayerState *self=&s_coop.players[viewPid];
    if(self->life==COOP_LIFE_DEAD || self->seat==COOP_SEAT_EXTRACTED || self->seat==COOP_SEAT_MIA){
        int chosen=s_coop.localView.spectatePlayerId;
        for(int k=-1;k<COOP_MAX_PLAYERS;k++){
            int id=k<0?chosen:k;
            if(id<0 || id>=COOP_MAX_PLAYERS || id==viewPid)continue;
            const CoopPlayerState *q=&s_coop.players[id];
            if(q->active && q->life!=COOP_LIFE_DEAD && q->seat==COOP_SEAT_CONNECTED){
                viewPid=id;s_coop.localView.spectatePlayerId=id;break;
            }
        }
    }
    pitchRatio=pitchLookEnabled ? s_coop.players[viewPid].pitch : 0;UpdatePitch();
    CoopBindPlayerContext(viewPid);
}

#ifdef _WIN32
#include "network/net_room_image.h"
/* Mutable room-owned simulation state; do not include OS handles or profiles. */
void RoomFields_coop_state(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(s_boundPid); FIELD(s_singleGuard);
#undef FIELD
}
#endif
