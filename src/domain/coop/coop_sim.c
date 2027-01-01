#include "coop/coop_sim.h"
#include "core_rng.h"
#include "coop/coop_session.h"
#include "coop/coop_pressure.h"
#include "coop/coop_closure.h"
#include "coop/coop_immersion.h"
#include "airlock.h"
#include "environment_256.h"
#include "environment_facility_p1.h"
#include "airlock_p6.h"
#include "station_geometry_p6.h"
#include "sound_event.h"
#include "sound_propagation.h"
#include "world_api.h"
#include "player_api.h"
#include "loop_api.h"
#include "loop_private.h"
#include "state.h"
#include "entity.h"
#include "config_256.h"
#include "tactical_256.h"
#include "spatial_anchor.h"
#include "coop/coop_special.h"
#include "room_theme.h"
#include "env_shelf260.h"
#include "system_256.h"
#include "warden.h"
#include "spider.h"
#include "neutral.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

/* Authoritative 120Hz coop simulation core (C1).
 * Shared unchanged by both Windows client and headless server binary. */

static int s_lastFloorBaseGold = 80;

static void NormalizeDir(float *dx, float *dy) {
    float len = hypotf(*dx, *dy);
    if (len < 0.0001f) { *dx = 1.0f; *dy = 0.0f; return; }
    *dx /= len;
    *dy /= len;
}

static void RotatePlayerFacing(CoopPlayerState *p, float yawDelta, float pitchDelta) {
    if (yawDelta != 0.0f) {
        float c = cosf(yawDelta), s = sinf(yawDelta);
        float nx = p->dirX * c - p->dirY * s;
        float ny = p->dirX * s + p->dirY * c;
        p->dirX = nx; p->dirY = ny;
        NormalizeDir(&p->dirX, &p->dirY);
        float px = p->planeX * c - p->planeY * s;
        float py = p->planeX * s + p->planeY * c;
        p->planeX = px; p->planeY = py;
    }
    if (pitchDelta != 0.0f) {
        p->pitch += pitchDelta;
        if (p->pitch > 0.70f) p->pitch = 0.70f;
        if (p->pitch < -0.70f) p->pitch = -0.70f;
    }
}

int CoopCabinLegal(float x, float y) {
    return isfinite(x) && isfinite(y) &&
           x >= 1.19f && x <= 5.76f &&
           y >= AirP6CabinNorth(x) && y <= AirP6CabinSouth(x);
}

static int PlayerInsideWestDoorwayMaze(const CoopPlayerState *p, AirDoor d) {
    float depth = AirPortalDepth(d, p->posX, p->posY);
    return depth >= -0.015f && depth <= 0.42f &&
           fabsf(AirPortalSide(d, p->posX, p->posY)) <= 0.32f;
}

static void RecomputeFloorPressure(void) {
    CoopWorldState *w = CoopWorld();
    CoopLoadInput loads[COOP_MAX_PLAYERS];
    int n = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (!w->players[i].active || w->players[i].seat==COOP_SEAT_EXTRACTED || w->players[i].seat==COOP_SEAT_MIA) continue;
        loads[n].principalIndex = w->players[i].principalIndex;
        loads[n].gearScoreA = (float)w->gearRank[i]; /* C1: fresh base characters without single-player meta skills */
        n++;
    }
    CoopPressureResult pr = CoopComputePressure(w->roster.tier, loads, n);
    w->teamLoadFixed1000 = pr.teamLoadFixed1000;
    w->pressureFixed1000 = pr.pressureFixed1000;
}

int CoopObjectivesReady(void) {
    const CoopWorldState *w=CoopWorld();
    return w->sharedBreakerOpen && !WardenBlocking() && (w->floor!=8 || w->roster.mode!=COOP_MODE_NORMAL || Env256F8UsedController()!=F8_CTRL_NONE);
}

int CoopSimSetupFloor(int floor, unsigned int floorSeed) {
    SnapshotSingleGlobals();
    CoopWorldState *w = CoopWorld();
    if (floor < 1) floor = 1;
    if (w->floor != floor) w->txCount=0;
    memset(w->bags,0,sizeof w->bags);
    w->rewardMilliCarry=500; w->relayMask=0; w->unlockedMask=0;
    memset(w->lockBeginTick,0,sizeof(w->lockBeginTick));
    memset(w->stockSold,0,sizeof(w->stockSold));
    w->floor = floor;
    memset(w->wrench,0,sizeof w->wrench);
    w->doorOpen = 1.0f;
    w->doorTempLockT = 0.0f;
    w->doorSealHoldT = 0.0f;
    w->doorEmergencyHoldT = 0.0f;
    w->doorSealed = 0;
    w->floorClearDispatched = 0;
    w->sharedFusesHeld = 0;
    w->sharedGoldRawTotal = 0;
    w->sharedGoldPoolTotal = 0;
    w->sharedGoldRemainderCursor = (floor - 1) % (w->playerCount > 0 ? w->playerCount : 1);
    memset(w->fields,0,sizeof w->fields);memset(w->flareHealed,0,sizeof w->flareHealed);memset(w->lightFieldPlusOne,0,sizeof w->lightFieldPlusOne);
    w->soundCount = 0;
    w->floorEligibleMask = 0;

    for (int i = 0; i < MAX_CONTAINERS; i++) {
        w->crateClaims[i].claimedByPid = -1;
        w->crateClaims[i].priorityTimer = 0.0f;
        w->crateClaims[i].contentsTaken = 0;
    }

    currentState = STATE_PLAYING;
    currentLevel = floor;
    isEndlessRun = (w->roster.mode == COOP_MODE_ENDLESS) ? 1 : 0;
    dailyMode = 0;
    campaignMode = 0;
    trainingMode = 0;
    air.phase = AIR_OUT;
    air.time = 0.0f;
    breakerOpen = 0;
    hiddenIn = -1;

    unsigned int layoutSeed=floorSeed?floorSeed:(w->seed+(unsigned int)floor*7919u);
    Config256SetSeedOverride(1,layoutSeed);
    /* Single-player Endless intentionally continues its expedition stream. An
     * authoritative multiplayer floor must instead regenerate from the ticket
     * after other room ticks, reconnects or a fresh process. Both legacy rand
     * and the modern world stream are seeded by rng_world_seed. */
    if(w->roster.mode==COOP_MODE_ENDLESS){
        rng_set_version(2);rng_world_seed(layoutSeed);
        RunRngSeed(layoutSeed^0x454e444cu);
    }
    GenerateLevel();
    CoopSpecialsBeginFloor();
    WardenReset(); SpiderReset(); ScavengerReset(); /* Preserve legally generated light beasts and Collector. */
    for (int i = 0; i < LEECH_MAX; i++) leeches[i].active = 0;
    parasite.active = 0;

    w->sharedFusesNeeded = (w->roster.mode == COOP_MODE_ENDLESS)
                           ? CoopEndlessFuseCountEffective(floor) : fusesNeeded;
    if(grid257.count) w->sharedFusesNeeded=grid257.count;
    else {
        int physical=0;
        for(int i=0;i<containerCount && i<MAX_CONTAINERS;i++){
            const Container*c=&containers[i];const SpatialAnchor*a=SpatialAnchorFind(ANCHOR_CONTAINER,i);
            if(c->active && c->content==1 && !c->mimicHost && !c->mimicShell && c->lockCode!=CABINET_UPPER_ONLY && (!a||a->reachable) && !EnvP1CargoSlot(i)) ++physical;
        }
        /* Endless depth targets require actual obtainable loot, not a lower HUD number. */
        for(int i=0;physical<w->sharedFusesNeeded && i<containerCount && i<MAX_CONTAINERS;i++){
            Container*c=&containers[i];const SpatialAnchor*a=SpatialAnchorFind(ANCHOR_CONTAINER,i);
            if(!c->active || c->content==1 || c->mimicHost || c->mimicShell || c->lockCode==CABINET_UPPER_ONLY || !a||!a->reachable||EnvP1CargoSlot(i)||RoomThemeVaultChest(i))continue;
            c->content=1;physical++;
        }
        if(physical<w->sharedFusesNeeded) return 0; /* cannot certify this seed as a playable floor */
        fusesNeeded=w->sharedFusesNeeded;
    }
    w->sharedBreakerOpen = breakerOpen;
    w->finalControl = 0;

    /* Seat all active players at safe walkable coordinates around floor spawn without overlapping walls. */
    float baseX = posX, baseY = posY;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        CoopPlayerState *p = &w->players[i];
        if (!p->active || p->seat == COOP_SEAT_EXTRACTED || p->seat == COOP_SEAT_MIA) continue;
        p->region = COOP_REGION_MAZE;
        p->posX = baseX;
        p->posY = baseY;
        p->airX = 2.6f + 0.35f * (float)i;
        p->airY = 2.5f;
        p->hiddenIn = -1;
        p->cabinBoothSlot = -1;
        p->sharedGoldReceived = 0;
        p->participatedFloor = 1;
        p->tabOverlayOpen = 0;
        p->menuOpen = 0;
        p->decoysPlaced = 0;
        p->decoysArmed = 0;
        p->decoyTtl = 0.0f;
        w->floorEligibleMask |= (1 << i);
    }

    for (int i = 0; i < MON_HUNTER_MAX; i++) {
        memset(&w->hunters[i], 0, sizeof(w->hunters[i]));
        w->hunters[i].targetPlayerId = -1;
        w->hunters[i].targetOwnerPlayerId = -1;
    }

    RecomputeFloorPressure();
    s_lastFloorBaseGold = 80 + (floor - 1) * 15;
    CoopClosureResetFloor();
    CoopImmersionResetFloor();
    CoopSyncLocalViewToEngine();
    return 1;
}

static void BootMatchEnvironment(CoopMode mode, unsigned int seed) {
    SnapshotSingleGlobals();
    ResetRunModeFlags();
    currentState = STATE_MAIN_MENU;
    runInProgress = 0;
    Config256SetSeedOverride(1, seed);
    LoopQueueStart(mode == COOP_MODE_ENDLESS ? START_ENDLESS : START_NORMAL, 0);
    LoopStartNetworkWorld(seed);

}

/* Lobby selections have already passed validation. Never provision phantom players,
 * reset a trusted bank to the onboarding grant, or debit before map verification. */
int CoopSimStartPreparedMatch(unsigned int matchId, unsigned int seed) {
    CoopWorldState *w = CoopWorld();
    CoopSessionRoster roster = w->roster;
    CoopPlayerState prev[COOP_MAX_PLAYERS];
    int local = w->localView.localPlayerId, count = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; ++i) {
        prev[i] = w->players[i];
        if (prev[i].active && prev[i].seat == COOP_SEAT_CONNECTED) count++;
    }
    if (!matchId || count < 2 || count > roster.maxPlayers) return 0;
    CoopSessionCreate(roster.mode, roster.tier, roster.maxPlayers, seed);
    w->roster = roster;
    w->roster.countdownActive = 0;
    w->roster.countdownSec = 0.0f;
    w->matchId = matchId;
    w->localView.localPlayerId = local;
    BootMatchEnvironment(roster.mode, w->seed);
    for (int i = 0; i < COOP_MAX_PLAYERS; ++i) {
        const CoopPlayerState *old = &prev[i];
        if (!old->active || old->seat != COOP_SEAT_CONNECTED) continue;
        if (CoopSessionJoinSeat(i, old->name, old->role, 0) != i) return 0;
        CoopPlayerState *player = &w->players[i];
        player->bankGold = old->bankGold;
        player->principalIndex = old->principalIndex;
        player->principalGold = CoopPrincipalForIndex(old->principalIndex);
        player->ready = old->ready;
    }
    w->active = 1;
    return CoopSimSetupFloor(1, w->seed ^ 0x101u);
}

int CoopSimStartMatch(CoopMode mode, CoopTier tier, int playerCount, unsigned int seed) {
    if (playerCount < 2) playerCount = 2;
    if (playerCount > COOP_MAX_PLAYERS) playerCount = COOP_MAX_PLAYERS;
    CoopSessionCreate(mode, tier, playerCount, seed);
    CoopWorldState *w = CoopWorld();

    BootMatchEnvironment(mode, w->seed);

    for (int i = 0; i < playerCount; i++) {
        char nm[16];
        snprintf(nm, sizeof(nm), "P%d", i + 1);
        int pid = CoopSessionJoinSeat(i, nm, i % 4, 0);
        if (pid >= 0) {
            CoopPlayerState *p = &w->players[pid];
            /* Deduct principal once with idempotent match-start receipt. */
            if (p->principalGold > 0 &&
                CoopTxCommit(1, COOP_TX_MATCH_START, 0, pid, 1u, pid, p->principalGold)) {
                p->bankGold -= p->principalGold;
                p->carryGold = p->principalGold;
            }
            CoopSessionSetReady(pid, 1, w->roster.configVersion);
        }
    }

    w->active = 1;
    w->tickCount = 0;
    w->simTime = 0.0;
    return CoopSimSetupFloor(1, w->seed ^ 0x101u);
}

void CoopSimShutdown(void) {
    CoopWorldState *w = CoopWorld();
    w->active = 0;
    CoopSessionReset();
}

void CoopSimEmitSound(int sourcePid, CoopRegion region, float x, float y,
                      float strength, float maxRadius, float ttl, int kind) {
    CoopWorldState *w = CoopWorld();
    if (!isfinite(x) || !isfinite(y) || strength <= 0.0f || maxRadius <= 0.0f) return;

    int slot = -1;
    if (w->soundCount < COOP_MAX_SOUNDS) {
        slot = w->soundCount++;
    } else {
        /* Evict oldest / weakest entry */
        float lowest = 1e9f;
        for (int i = 0; i < COOP_MAX_SOUNDS; i++) {
            if (w->sounds[i].ttl < lowest) {
                lowest = w->sounds[i].ttl;
                slot = i;
            }
        }
    }
    if (slot < 0) return;

    CoopSoundSample *s = &w->sounds[slot];
    s->seq = ++w->nextSoundSeq;
    s->sourcePlayerId = sourcePid;
    s->region = region;
    s->x = x;
    s->y = y;
    s->strength = strength;
    s->maxRadius = maxRadius;
    s->ttl = ttl > 0.0f ? ttl : 4.0f;
    s->kind = kind;

    /* Also feed maze suspicion system when sound lies in maze or passes open door. */
    if (region == COOP_REGION_MAZE) {
        SoundEvent ev;
        memset(&ev, 0, sizeof(ev));
        ev.kind = (SoundKind)kind;
        ev.x = x; ev.y = y;
        ev.strength = strength;
        ev.maxRadius = maxRadius;
        ev.ttl = s->ttl;
        ev.sourceEntityId = sourcePid;
        SoundEmit(&ev);
    } else if (AirEntryOpening()>.05f) {
        AirDoor d0;
        if (AirGetDoor(0, &d0)) {
            float wx = d0.x - 0.28f * d0.nx;
            float wy = d0.y - 0.28f * d0.ny;
            if (!Blocked(wx, wy)) {
                float atten = w->doorOpen * 0.65f / (1.0f + 0.22f * hypotf(x - 1.0f, y - 2.5f));
                SoundEvent ev;
                memset(&ev, 0, sizeof(ev));
                ev.kind = (SoundKind)kind;
                ev.x = wx; ev.y = wy;
                ev.strength = strength * atten;
                ev.maxRadius = maxRadius * atten;
                ev.ttl = s->ttl;
                ev.sourceEntityId = sourcePid;
                SoundEmit(&ev);
            }
        }
    }
}

static void HandlePortalCross(CoopPlayerState *p, float nx, float ny) {
    CoopWorldState *w = CoopWorld();
    if (w->doorSealed || w->doorOpen < 0.85f || w->doorTempLockT > 0.0f) return;
    AirDoor d0;
    if (!AirGetDoor(0, &d0)) return;

    if (p->region == COOP_REGION_MAZE) {
        /* Maze -> East external station cabin across west door plane (no state wipe!). */
        if (CoopObjectivesReady() && PlayerInsideWestDoorwayMaze(p, d0) &&
            (nx-p->posX)*d0.nx + (ny-p->posY)*d0.ny > 0.0f) {
            p->region = COOP_REGION_AIRLOCK_EAST;
            p->airX = 1.32f;
            p->airY = 2.5f + fmaxf(-0.28f, fminf(0.28f, AirPortalSide(d0, nx, ny)));
            RotatePlayerFacing(p, -atan2f((float)d0.ny, (float)d0.nx), 0);
            p->hiddenIn = -1;
        }
    } else if (p->region == COOP_REGION_AIRLOCK_EAST) {
        /* Cross before collision clamps the proposed step at the cabin's inner lip. */
        if (nx < 1.195f && nx < p->airX && fabsf(ny - 2.5f) <= 0.32f) {
            float side = ny - 2.5f;
            float wx = d0.x - d0.nx * 0.46f - d0.ny * side;
            float wy = d0.y - d0.ny * 0.46f + d0.nx * side;
            if (!Blocked(wx, wy)) {
                p->region = COOP_REGION_MAZE;
                p->posX = wx; p->posY = wy;
                RotatePlayerFacing(p, atan2f((float)d0.ny, (float)d0.nx), 0);
                p->cabinBoothSlot = -1;
            }
        }
    }
}

/* Interactions are evaluated against the actor's own region, position and facing;
 * legacy room globals are never used to infer which player is operating the desk. */
int CoopFinalContainmentInteract(int pid,int pressed) {
    CoopWorldState *w=CoopWorld();
    if (pid<0 || pid>=COOP_MAX_PLAYERS || w->roster.mode!=COOP_MODE_NORMAL ||
        w->floor!=8 || Env256F8UsedController()!=F8_CTRL_NONE) return 0;
    const CoopPlayerState *p=&w->players[pid];
    if(p->region!=COOP_REGION_MAZE || p->life!=COOP_LIFE_ALIVE) return 0;
    int best=0; float error=.34f;
    for(int k=F8_CTRL_POWER;k<=F8_CTRL_LOCKDOWN;k++) {
        float x,y; if(!EnvP5F8ControlPoint(k,&x,&y))continue;
        float dx=x-p->posX,dy=y-p->posY,along=dx*p->dirX+dy*p->dirY;
        float side=fabsf(dx*p->dirY-dy*p->dirX);
        if(along>.01f && along<=2.6f && side<error && HasLOS(p->posX,p->posY,x,y)){best=k;error=side;}
    }
    if(!best)return 0;
    if(pressed) {
        float ox=posX,oy=posY;
        posX=p->posX; posY=p->posY;
        if(Env256F8TriggerController((EnvF8ControlKind)best,NULL,0))w->finalControl=best;
        posX=ox; posY=oy;
    }
    return 1;
}
static int BoothNear(const CoopPlayerState *p) {
    const float x=5.50f;
    for(int i=0;i<2;i++) {
        float y=i?3.34f:1.60f;
        if(Dist2(p->airX,p->airY,x,y)<=.85f*.85f)return i;
    }
    return -1;
}
/* Commit only after a free hiding spot was found. Denied attempts preserve both seats. */
static int ReleaseForHide(int pid){
    CoopWorldState *w=CoopWorld();
    CoopPlayerState *p=&w->players[pid];
    if(p->dragTargetId>=0){
        if(p->dragTargetId>=COOP_MAX_PLAYERS)return 0;
        CoopPlayerState *t=&w->players[p->dragTargetId];
        if(t->draggedByPid!=pid || (t->region==COOP_REGION_AIRLOCK_EAST ?
           !CoopCabinLegal(t->airX,t->airY) : Blocked(t->posX,t->posY)))return 0;
    }
    if(p->dragTargetId>=0 || p->revivingTargetPid>=0)CoopReleaseSeatActions(pid);
    return 1;
}

int CoopHideUsesInteract(int pid) {
    if(pid<0 || pid>=COOP_MAX_PLAYERS)return 0;
    CoopPlayerState *p=&CoopWorld()->players[pid];
    if(p->hiddenIn>=0 || p->cabinBoothSlot>=0)return 1;
    if(p->region!=COOP_REGION_MAZE)return BoothNear(p)>=0;
    for(int h=0;h<hideSpotCount;h++)if(hideSpots[h].active && !hideSpots[h].broken &&
       Dist2(p->posX,p->posY,hideSpots[h].x,hideSpots[h].y)<=1.35f*1.35f &&
       HasLOS(p->posX,p->posY,hideSpots[h].x,hideSpots[h].y))return 1;
    return 0;
}

static int AllLivingPlayersInCabin(void) {
    const CoopWorldState *w = CoopWorld();
    int aliveCount = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        const CoopPlayerState *p = &w->players[i];
        if (!p->active || p->seat == COOP_SEAT_EXTRACTED || p->seat == COOP_SEAT_MIA) continue;
        if (p->life == COOP_LIFE_DEAD) continue;
        aliveCount++;
        if (p->region != COOP_REGION_AIRLOCK_EAST) return 0;
    }
    return aliveCount > 0;
}

void CoopSimTryDoorInteraction(int pid, const CoopInputFrame *in, float dt) {
    (void)AllLivingPlayersInCabin;
    CoopTickStationDoorClosure(pid, in, dt);
}

/* Shared local kinematics. Inventory, health, locks, doors and money are never
 * predicted on a client: a server decision may be delayed or rejected. */
static float StepMotion(CoopPlayerState *p,const CoopInputFrame *in,float dt,float specialMove) {
    /* Facing rotation (independent per player) */
    RotatePlayerFacing(p, in->turnYawDelta, in->turnPitchDelta);

    /* Movement (players never block or collide with teammates per section 06) */
    int hiding = (p->hiddenIn >= 0 || p->cabinBoothSlot >= 0);
    float fwd = hiding ? 0.0f : fmaxf(-1.0f, fminf(1.0f, in->moveForward));
    float str = hiding ? 0.0f : fmaxf(-1.0f, fminf(1.0f, in->moveStrafe));
    /* Being cocooned still allows turning, but never synthesizes running, steps or stamina drain. */
    if(specialMove<=0.f)fwd=str=0.f;
    float mag = hypotf(fwd, str);
    if (mag > 1.0f) { fwd /= mag; str /= mag; }

    int wantSprint = (!hiding && p->life == COOP_LIFE_ALIVE && (in->buttons & COOP_BTN_SPRINT) &&
                      mag > 0.05f && p->stamina > 1.0f);
    p->sprinting = wantSprint;

    float speed = MOVE_SPEED;
    if (p->life == COOP_LIFE_DOWNED) speed *= 0.20f;
    else if (p->dragTargetId >= 0) speed *= 0.65f;
    else if (wantSprint) speed *= SPRINT_MULT * (p->role==0 && p->abilityActiveT>0 ? 1.15f : 1.f);

    speed*=specialMove;
    float dx = (p->dirX * fwd - p->dirY * str) * speed * dt;
    float dy = (p->dirY * fwd + p->dirX * str) * speed * dt;

    if (mag > 0.01f) {
        if (p->region == COOP_REGION_MAZE) {
            float nx = p->posX + dx;
            float ny = p->posY + dy;
            HandlePortalCross(p, nx, ny);
            if (p->region == COOP_REGION_MAZE) {
                if (!Blocked(nx, p->posY)) p->posX = nx;
                if (!Blocked(p->posX, ny)) p->posY = ny;
            }
        } else if (p->region == COOP_REGION_AIRLOCK_EAST) {
            float nx = p->airX + dx;
            float ny = p->airY + dy;
            HandlePortalCross(p, nx, ny);
            if (p->region == COOP_REGION_AIRLOCK_EAST) {
                if (CoopCabinLegal(nx, p->airY)) p->airX = nx;
                if (CoopCabinLegal(p->airX, ny)) p->airY = ny;
            }
        }
    }
    return mag;
}

void CoopSimPredictLocal(int pid,const CoopInputFrame *f,float dt){
    CoopWorldState*w=CoopWorld();if(!f||!w->active||(unsigned)pid>=COOP_MAX_PLAYERS||dt<=0)return;
    CoopPlayerState*p=&w->players[pid];if(!p->active)return;
    unsigned buttons=f->focusLost?0:f->buttons;
    if(p->life==COOP_LIFE_DEAD||p->seat==COOP_SEAT_EXTRACTED||p->seat==COOP_SEAT_MIA){
        if((buttons&COOP_BTN_SPECTATE_NEXT)&&!(p->prevButtons&COOP_BTN_SPECTATE_NEXT))CoopCycleSpectateTarget(pid);
    }else if(!f->focusLost&&p->seat==COOP_SEAT_CONNECTED){
        p->tabOverlayOpen=!!(buttons&COOP_BTN_TAB);p->menuOpen=!!(buttons&COOP_BTN_MENU_OPEN);
        if(f->selectedItem>=0&&f->selectedItem<ITEM_SLOT_COUNT)p->selectedItem=f->selectedItem;
        StepMotion(p,f,dt,CoopSpecialMoveFactor(pid,0));
    }else{p->sprinting=0;p->tabOverlayOpen=0;p->menuOpen=0;}
    p->prevButtons=buttons;
}
void CoopSimStepPlayer(int pid, const CoopInputFrame *in, float dt) {
    CoopWorldState *w = CoopWorld();
    if (pid < 0 || pid >= COOP_MAX_PLAYERS || !in || dt <= 0.0f) return;
    CoopPlayerState *p = &w->players[pid];
    if (!p->active) return;
    if (p->seat == COOP_SEAT_EXTRACTED || p->seat == COOP_SEAT_MIA) {
        unsigned int rising = in->buttons & ~p->prevButtons;
        if (rising & COOP_BTN_SPECTATE_NEXT) CoopCycleSpectateTarget(pid);
        p->prevButtons = in->buttons;
        return;
    }

    CoopInputFrame idle;
    /* The network authority owns remaining grace. No simulation-side countdown:
     * disconnected seats get neutral input but their bleedout/cooldowns still advance. */
    /* Focus loss clears continuous holds and Tab overlay cleanly for this player only. */
    if (in->focusLost || p->seat == COOP_SEAT_DISCONNECTED) {
        p->sprinting = 0;
        p->isCharging = 0;
        p->chargeT = 0.0f;
        p->tabOverlayOpen = 0;
        p->prevButtons = 0u;
        CoopReleaseSeatActions(pid);
        CoopInputClear(&idle);
        in = &idle; /* Stop input, not simulation clocks. */
    }

    unsigned int btns = in->buttons, sampledButtons=btns;
    unsigned int rising = btns & ~p->prevButtons;
    int webbed=w->special.webRemain[pid]>0;
    float specialMove=CoopSpecialMoveFactor(pid,rising);
    CoopInputFrame caughtInput;
    if(webbed){ /* One physical E is either a web struggle or an interaction, never both. */
        caughtInput=*in; caughtInput.buttons &= ~(COOP_BTN_INTERACT|COOP_BTN_SEAL_LONG|COOP_BTN_HIDE);
        in=&caughtInput; btns=in->buttons; rising&=btns;
    }

    /* Per-player Tab state: released key guarantees immediate clean close without affecting others. */
    p->tabOverlayOpen = (btns & COOP_BTN_TAB) ? 1 : 0;
    p->menuOpen = (btns & COOP_BTN_MENU_OPEN) ? 1 : 0;

    if (in->selectedItem >= 0 && in->selectedItem < ITEM_SLOT_COUNT) {
        p->selectedItem = in->selectedItem;
    }

    /* Idle tracking for reward eligibility (section 08.3). */
    if (btns != 0u || fabsf(in->moveForward) > 0.01f || fabsf(in->moveStrafe) > 0.01f ||
        fabsf(in->turnYawDelta) > 0.0001f) {
        p->idleTimer = 0.0f;
    } else {
        p->idleTimer += dt;
    }

    /* Cooldowns & buffs */
    if (p->throwCd > 0.0f) p->throwCd = fmaxf(0.0f, p->throwCd - dt);
    p->wrenchFxT=fmaxf(0,p->wrenchFxT-dt);
    if (p->wrenchCd > 0.0f) p->wrenchCd = fmaxf(0.0f, p->wrenchCd - dt);
    if (p->abilityCd > 0.0f) p->abilityCd = fmaxf(0.0f, p->abilityCd - dt);
    if (p->abilityActiveT > 0.0f) p->abilityActiveT = fmaxf(0.0f, p->abilityActiveT - dt);
    if (p->abilityBuffSprintDrainT > 0.0f) p->abilityBuffSprintDrainT = fmaxf(0.0f, p->abilityBuffSprintDrainT - dt);
    if (p->reviveProtectT > 0.0f) p->reviveProtectT = fmaxf(0.0f, p->reviveProtectT - dt);
    if (p->markedByLumenT > 0.0f) p->markedByLumenT = fmaxf(0.0f, p->markedByLumenT - dt);
    if (!(btns & COOP_BTN_INTERACT)) p->interactReleaseGuard = 0;

    /* Downed bleedout timer */
    if (p->life == COOP_LIFE_DOWNED) {
        p->bleedoutTimer -= dt;
        if (p->bleedoutTimer <= 0.0f) {
            p->life = COOP_LIFE_DEAD;
            p->hiddenIn=p->cabinBoothSlot=-1;
            p->bleedoutTimer = 0.0f;
            p->flashlightOn = 0;
            CoopReleaseSeatActions(pid);
            CoopLockReleaseAllForPlayer(pid);
            return;
        }
    }
    if (p->life == COOP_LIFE_DEAD) {
        if (rising & COOP_BTN_SPECTATE_NEXT) CoopCycleSpectateTarget(pid);
        p->prevButtons = btns;
        return;
    }

    /* Flashlight toggle: purely per-player */
    if (p->life==COOP_LIFE_ALIVE && (rising & COOP_BTN_FLASH)) {
        if (p->flashlightOn) p->flashlightOn = 0;
        else if (p->battery > 0.5f) p->flashlightOn = 1;
    }

    /* Hide toggle: independent maze hideSpot or cabin embedded booth (2 booths, 1 player per booth) */
    unsigned int rawButtons=sampledButtons;
    int use=(btns & COOP_BTN_INTERACT)!=0;
    int desk=use && CoopFinalContainmentInteract(pid,(rising & COOP_BTN_INTERACT)!=0);
    int cover=use && !desk && CoopHideUsesInteract(pid);
    if ((rising & COOP_BTN_HIDE) || (cover && (rising & COOP_BTN_INTERACT))) {
        if (p->region == COOP_REGION_AIRLOCK_EAST) {
            if (p->cabinBoothSlot >= 0) {
                p->cabinBoothSlot = -1;
            } else {
                int occupied[2] = { 0, 0 };
                for (int j = 0; j < COOP_MAX_PLAYERS; j++) {
                    if (w->players[j].active && w->players[j].cabinBoothSlot >= 0 &&
                        w->players[j].cabinBoothSlot < 2) {
                        occupied[w->players[j].cabinBoothSlot] = 1;
                    }
                }
                for (int b = 0; b < 2; b++) {
                    if (!occupied[b] && BoothNear(p)==b) {
                        if(!ReleaseForHide(pid))break;
                        p->cabinBoothSlot = b;
                        p->flashlightOn = 0;
                        p->sprinting = 0;
                        break;
                    }
                }
            }
        } else {
            if (p->hiddenIn >= 0) {
                p->hiddenIn = -1;
            } else {
                for (int h = 0; h < hideSpotCount; h++) {
                    if (!hideSpots[h].active || hideSpots[h].broken) continue;
                    int used = 0;
                    for (int j = 0; j < COOP_MAX_PLAYERS; j++) {
                        if (w->players[j].active && w->players[j].hiddenIn == h) used = 1;
                    }
                    if (!used && Dist2(p->posX, p->posY, hideSpots[h].x, hideSpots[h].y) <= 1.35f * 1.35f && HasLOS(p->posX,p->posY,hideSpots[h].x,hideSpots[h].y)) {
                        if(!ReleaseForHide(pid))break;
                        p->hiddenIn = h;
                        p->flashlightOn = 0;
                        p->sprinting = 0;
                        break;
                    }
                }
            }
        }
    }

    /* Preserve original edge history; the same physical E cannot also buy/seal. */
    CoopInputFrame masked;
    if(desk || cover) {
        masked=*in; masked.buttons &= ~(COOP_BTN_INTERACT|COOP_BTN_SEAL_LONG); in=&masked;
        rising &= ~(COOP_BTN_INTERACT|COOP_BTN_SEAL_LONG);
        btns &= ~(COOP_BTN_INTERACT|COOP_BTN_SEAL_LONG);
    }
    float mag=StepMotion(p,in,dt,specialMove);
    int hiding=p->hiddenIn>=0||p->cabinBoothSlot>=0, wantSprint=p->sprinting;
    if (mag > .01f) {
        /* Footstep noise emitted with explicit sourcePlayerId & region */
        unsigned cadence=wantSprint?36u:62u;
        if (p->life==COOP_LIFE_ALIVE && ((w->tickCount + (unsigned int)pid * 11u) % cadence) == 0u) {
            float sx = p->region == COOP_REGION_MAZE ? p->posX : p->airX;
            float sy = p->region == COOP_REGION_MAZE ? p->posY : p->airY;
            CoopSimEmitSound(pid,p->region,sx,sy,wantSprint?44.0f:16.0f,wantSprint?12.0f:6.0f,.85f,SK_WALK);
        }
    }

    /* Per-player battery & stamina & sanity ticks */
    if (w->doorSealed && !w->hunterCabinMask && p->region == COOP_REGION_AIRLOCK_EAST) {
        /* Section 07: Sealed + equalized station restores 10/s sanity & battery (no auto-revive). */
        if (p->life == COOP_LIFE_ALIVE) {
            p->sanity = fminf(p->sanityMax, p->sanity + 10.0f * dt);
            p->battery = fminf(p->batteryMax, p->battery + 10.0f * dt);
        }
    } else {
        if (p->flashlightOn) {
            float drain = BATTERY_DRAIN * dt;
            if (w->roster.mode == COOP_MODE_ENDLESS) {
                drain *= CoopEndlessBatteryMulEffective(w->floor)*Sys256EndlessBatteryAnomalyMul();
            }
            p->battery = fmaxf(0.0f, p->battery - drain);
            if (p->battery <= 0.0f) p->flashlightOn = 0;
        }
        /* Natural dark sanity drain only outside sealed cabin and when alive, unlit & not hidden */
        if (p->life == COOP_LIFE_ALIVE && !p->flashlightOn && !hiding && p->region == COOP_REGION_MAZE) {
            float sDrain = (w->roster.mode == COOP_MODE_ENDLESS)
                ? CoopEndlessSanityDrainEffective(w->floor) : 0.35f;
            p->sanity = fmaxf(0.0f, p->sanity - sDrain * dt);
        }
    }

    if (wantSprint) {
        float drainMul = (p->abilityBuffSprintDrainT > 0.0f) ? 0.85f : 1.0f;
        if (p->role==0 && p->abilityActiveT>0)drainMul=fminf(drainMul,.80f);
        p->stamina = fmaxf(0.0f, p->stamina - STAMINA_DRAIN * drainMul * dt);
        p->staminaIdle = 0.0f;
    } else {
        p->staminaIdle += dt;
        if (p->staminaIdle >= 0.35f) {
            float regenMul = hiding ? 1.35f : 1.0f;
            p->stamina = fminf(p->staminaMax, p->stamina + STAMINA_REGEN * regenMul * dt);
        }
    }

    /* Per-player throw & decoy placement (strictly uses p->items[], never touches other players) */
    if (!hiding && p->life == COOP_LIFE_ALIVE) {
        int downThrow = (btns & COOP_BTN_THROW) != 0u;
        int prevThrow = (p->prevButtons & COOP_BTN_THROW) != 0u;
        if (downThrow && !prevThrow && p->throwCd <= 0.0f &&
            p->selectedItem >= 0 && p->selectedItem < ITEM_SLOT_COUNT &&
            p->items[p->selectedItem] > 0) {
            p->isCharging = 1;
            p->chargeT = in->throwCharge > 0.0f ? in->throwCharge : 0.0f;
        } else if (p->isCharging && downThrow) {
            p->chargeT = fminf(1.0f, p->chargeT + dt / TUNE_CHARGE_FULL_SECONDS);
        } else if (p->isCharging && !downThrow) {
            int item = p->selectedItem;
            p->isCharging = 0;
            if (item >= 0 && item < ITEM_SLOT_COUNT && p->items[item] > 0) {
                p->items[item]--;
                p->throwCd = 0.45f;
                p->participatedFloor = 1;
                if (p->reviveProtectT > 0.0f) p->reviveProtectT = 0.0f;
                float dist = 1.6f + 2.4f * p->chargeT;
                float bx = p->region == COOP_REGION_MAZE ? p->posX : p->airX;
                float by = p->region == COOP_REGION_MAZE ? p->posY : p->airY;
                float lx = bx, ly = by;
                /* Sweep forward; a valid endpoint beyond a wall is not a legal impact. */
                for(float advance=.14f;advance<dist+.14f;advance+=.14f){
                    float d=fminf(dist,advance),tx=bx+p->dirX*d,ty=by+p->dirY*d;
                    if(p->region==COOP_REGION_MAZE){
                        if(Blocked(tx,ty)||Env256MovementSegmentBlocked(lx,ly,tx,ty))break;
                    }else if(p->region!=COOP_REGION_AIRLOCK_EAST || !CoopCabinLegal(tx,ty))break;
                    lx=tx;ly=ty;
                }
                if(item==0 || item==2 || item==3) {
                    CoopFieldLand(pid,item,p->region,lx,ly);
                    CoopSimEmitSound(pid,p->region,lx,ly,24,8,1,SK_IMPACT);
                } else if (item == 5) {
                    /* Decoy doll placed folded; must be armed via COOP_BTN_ARM_DECOY */
                    p->decoysPlaced = 1;
                    p->decoysArmed = 0;
                    p->decoyX = lx; p->decoyY = ly;
                    p->decoyRegion = p->region;
                    p->decoyTtl = DECOY_LIFE;
                    p->decoyShoutT = 0.0f;
                } else if (item == 1) {
                    /* Stone impact sound */
                    CoopSimEmitSound(pid, p->region, lx, ly, 58.0f, 16.0f, 5.0f, SK_LURE);
                } else {
                    CoopSimEmitSound(pid, p->region, lx, ly, 36.0f, 10.0f, 3.0f, SK_IMPACT);
                }
            }
            p->chargeT = 0.0f;
        }

        /* Explicit arm-decoy button (separate from role ability!) */
        if ((rising & COOP_BTN_ARM_DECOY) && p->decoysPlaced && !p->decoysArmed) {
            p->decoysArmed = 1;
            p->decoyShoutT = 0.0f;
            CoopSimEmitSound(pid, p->decoyRegion, p->decoyX, p->decoyY, 92.0f, DECOY_SHOUT_R, 8.0f, SK_VOICE);
        }
    }

    /* Active decoy periodic voice pulses */
    if (p->decoysPlaced && p->decoyTtl > 0.0f) {
        p->decoyTtl -= dt;
        if (p->decoysArmed) {
            p->decoyShoutT -= dt;
            if (p->decoyShoutT <= 0.0f) {
                CoopSimEmitSound(pid, p->decoyRegion, p->decoyX, p->decoyY, 92.0f, DECOY_SHOUT_R, 6.0f, SK_VOICE);
                p->decoyShoutT = DECOY_SHOUT_EVERY;
            }
        }
        if (p->decoyTtl <= 0.0f) {
            p->decoysPlaced = 0;
            p->decoysArmed = 0;
        }
    }

    /* C4 cooperative abilities, drag, revive, recall co-pay & staging/node votes */
    CoopTickRescueAndDrag(pid, in, dt);
    CoopTickWrench(pid,in,dt);
    if ((rising & COOP_BTN_RECALL_ACTION) && p->region == COOP_REGION_AIRLOCK_EAST) {
        CoopRecallStartOrContribute(pid, -1, 0);
    }
    if (w->floorPhase == COOP_TRANS_SEALED_STAGE || w->floorPhase == COOP_TRANS_ENDLESS_NODE) {
        if (rising & COOP_BTN_CONFIRM_ADVANCE) CoopSubmitFloorVote(pid, 1);
        else if (rising & COOP_BTN_EXTRACT) CoopSubmitFloorVote(pid, 2);
    }

    /* Station door & sealing interactions */
    if (!(btns & COOP_BTN_INTERACT) || hiding || p->menuOpen ||
        !CoopTryWorldInteract(pid, (rising & COOP_BTN_INTERACT)!=0))
        CoopSimTryDoorInteraction(pid, in, dt);

    p->prevButtons = rawButtons;
}

static float ComputeSoundAttraction(const Monster *m, const CoopSoundSample *s, const CoopWorldState *w) {
    float mx = m->x, my = m->y;
    float tx = s->x, ty = s->y;
    float atten = 1.0f;

    if (s->region != COOP_REGION_MAZE) {
        /* Sound inside station cabin passes only through open west doorway. */
        if (AirEntryOpening() <= 0.05f) return 0.0f;
        AirDoor d0;
        if (!AirGetDoor(0, &d0)) return 0.0f;
        tx = d0.x - 0.28f * d0.nx;
        ty = d0.y - 0.28f * d0.ny;
        atten = w->doorOpen * 0.65f / (1.0f + 0.22f * hypotf(s->x - 1.0f, s->y - 2.5f));
    }

    float reach = SoundReach(tx, ty, mx, my, s->maxRadius);
    if (reach <= 0.0f) return 0.0f;
    float voiceBonus = (s->kind == SK_VOICE) ? 1.35f : 1.0f;
    return s->strength * reach * atten * voiceBonus;
}

/* An open hatch links two coordinate spaces. A hunter only crosses on
 * actually perceived sound/light, never by reading a hidden occupant. */
static void CoopCabinHunterTick(int h, Monster *m, CoopHunterBrain *br,float dt){
    CoopWorldState *w=CoopWorld();
    int best=-1;float score=0,tx=1.19f,ty=2.5f;
    for(int i=0;i<COOP_MAX_PLAYERS;i++){
        const CoopPlayerState *p=&w->players[i];
        if(!p->active || p->life!=COOP_LIFE_ALIVE || p->region!=COOP_REGION_AIRLOCK_EAST ||
           p->seat==COOP_SEAT_EXTRACTED || p->seat==COOP_SEAT_MIA ||
           p->cabinBoothSlot>=0 || p->reviveProtectT>0)continue;
        if(CoopFieldBlocksSight(COOP_REGION_AIRLOCK_EAST,m->x,m->y,p->airX,p->airY))continue;
        float d=hypotf(p->airX-m->x,p->airY-m->y);
        float val=(p->flashlightOn?65.f:48.f)/(1.f+.12f*d);
        if(i!=br->targetPlayerId && br->targetPlayerId>=0){
            const CoopPlayerState *old=&w->players[br->targetPlayerId];
            int track=old->active && old->region==COOP_REGION_AIRLOCK_EAST && old->cabinBoothSlot<0 &&
                old->life==COOP_LIFE_ALIVE && old->reviveProtectT<=0 && old->seat==COOP_SEAT_CONNECTED;
            if(track && (br->lockTimer>0 || val<br->targetScore*COOP_HUNTER_SWITCH_MUL))continue;
        }
        if(val>score){score=val;best=i;tx=p->airX;ty=p->airY;}
    }
    if(best!=br->targetPlayerId){br->lockTimer=COOP_HUNTER_LOCK_MIN_S;w->hunterWindupPid[h]=-1;}
    br->targetPlayerId=br->targetOwnerPlayerId=best; br->targetIsDecoy=0; br->targetScore=score; br->chasing=best>=0;
    m->state=best>=0?1:0; m->tx=tx; m->ty=ty;
    if(m->stun>0)return;
    float dx=tx-m->x,dy=ty-m->y,d=hypotf(dx,dy);
    if(best>=0 && d<=.50f){
        if(w->hunterWindupPid[h]!=best){w->hunterWindupPid[h]=best;w->hunterWindup[h]=.28f;}
        else if((w->hunterWindup[h]-=dt)<=0){CoopApplyPlayerDamage(best,34.f,1);m->stun=1.2f;w->hunterWindupPid[h]=-1;}
        return;
    }
    w->hunterWindupPid[h]=-1;
    if(best<0 && d<=.09f && !w->doorSealed && w->doorTempLockT<=0 && w->doorOpen>=.85f){
        AirDoor hatch;
        if(AirGetDoor(0,&hatch)){
            float x=hatch.x-hatch.nx*.49f,y=hatch.y-hatch.ny*.49f;
            if(!Blocked(x,y)){m->x=x;m->y=y;m->tx=x;m->ty=y;w->hunterCabinMask &= ~(1u<<h);}
        }
        return;
    }
    if(d>.01f){
        float step=fminf(d,(m->speed>0?m->speed:1.65f)*CoopFieldPace(COOP_REGION_AIRLOCK_EAST,0,m->x,m->y)*CoopBarrierPace(h,m->x,m->y)*dt);
        float x=m->x+dx/d*step,y=m->y+dy/d*step;
        if(CoopCabinLegal(x,m->y))m->x=x;
        if(CoopCabinLegal(m->x,y))m->y=y;
        m->facing=atan2f(dy,dx);
    }
}

void CoopSimTickSoundsAndHunters(float dt) {
    CoopWorldState *w = CoopWorld();
    if (dt <= 0.0f) return;

    /* Age & compact active sound samples */
    int outCount = 0;
    for (int i = 0; i < w->soundCount; i++) {
        w->sounds[i].ttl -= dt;
        if (w->sounds[i].ttl > 0.0f) {
            if (outCount != i) w->sounds[outCount] = w->sounds[i];
            outCount++;
        }
    }
    w->soundCount = outCount;

    /* Shared door temporary lock countdown */
    if (w->doorTempLockT > 0.0f) {
        w->doorTempLockT = fmaxf(0.0f, w->doorTempLockT - dt);
        if (w->doorTempLockT <= 0.0f && !w->doorSealed) {
            w->doorOpen = 1.0f;
        }
    }

    /* Multi-target hunter arbitration (section 06):
     * - Never reads hidden players' positions from hide cabinets/booths.
     * - Evaluates real sound propagation + LOS sightings.
     * - Enforces >= 1.5s lock timer and >= 30% higher attraction before switching. */
    CoopPartyBudget budget = CoopGetPartyBudget(CoopCountRemainingSquad());
    int activeChasers = 0;
    for (int h = 0; h < MON_HUNTER_MAX; h++) {
        if (monHunters[h].active && w->hunters[h].chasing) activeChasers++;
    }

    for (int h = 0; h < MON_HUNTER_MAX; h++) {
        Monster *m = &monHunters[h];
        CoopHunterBrain *br = &w->hunters[h];
        if (!m->active) continue;
        m->stun = fmaxf(0, m->stun - dt);
        br->targetScore = fmaxf(0, br->targetScore - 9.0f * dt);
        if (br->lockTimer > 0.0f) br->lockTimer = fmaxf(0.0f, br->lockTimer - dt);

        if(w->hunterCabinMask & (1u<<h)){CoopCabinHunterTick(h,m,br,dt);continue;}
        int bestPid = -1, bestIsDecoy = 0;
        float bestScore = 0.0f, bestX = m->x, bestY = m->y;
        CoopRegion bestRegion = COOP_REGION_MAZE;

        /* 1. Evaluate visible non-hidden maze players (respects revive protection & cover) */
        for (int pid = 0; pid < COOP_MAX_PLAYERS; pid++) {
            const CoopPlayerState *p = &w->players[pid];
            if (!p->active || p->life != COOP_LIFE_ALIVE) continue;
            if (p->seat == COOP_SEAT_MIA || p->seat == COOP_SEAT_EXTRACTED || p->region != COOP_REGION_MAZE) continue;
            if (p->hiddenIn >= 0 || p->cabinBoothSlot >= 0) continue; /* Never read from hide spot! */
            if (p->reviveProtectT > 0.0f) continue;

            float d = hypotf(p->posX - m->x, p->posY - m->y);
            float sightRange = p->flashlightOn ? 11.0f : 6.5f;
            if (d <= sightRange && !CoopFieldBlocksSight(COOP_REGION_MAZE,m->x,m->y,p->posX,p->posY) && HasLOS(m->x, m->y, p->posX, p->posY)) {
                float score = (p->flashlightOn ? 65.0f : 48.0f) * (1.0f - d / (sightRange + 2.0f));
                if (score > bestScore) {
                    bestScore = score;
                    bestPid = pid;
                    bestIsDecoy = 0;
                    bestX = p->posX; bestY = p->posY;
                    bestRegion = COOP_REGION_MAZE;
                }
            }
        }

        /* 2. Evaluate all active multi-player sound samples */
        for (int s = 0; s < w->soundCount; s++) {
            const CoopSoundSample *snd = &w->sounds[s];
            float score = ComputeSoundAttraction(m, snd, w);
            if (score > bestScore) {
                bestScore = score;
                bestPid = snd->sourcePlayerId;
                bestIsDecoy = snd->kind==SK_VOICE || snd->kind==SK_LURE;
                bestX = snd->x; bestY = snd->y;
                bestRegion = snd->region;
                if (snd->region != COOP_REGION_MAZE) {
                    AirDoor hatch;
                    if (AirGetDoor(0, &hatch)) {
                        bestX = hatch.x - 0.28f*hatch.nx;
                        bestY = hatch.y - 0.28f*hatch.ny;
                    }
                }
            }
        }

        /* 3. Target switch arbitration: hold >= 1.5s unless new target beats current by >= 30% */
        int shouldSwitch = 0;
        if (bestScore > 0.01f) {
            if (!br->chasing && activeChasers < budget.activeChaserCap) {
                shouldSwitch = 1;
                activeChasers++;
            } else if (br->chasing) {
                int sameSource = (bestPid == br->targetOwnerPlayerId && bestIsDecoy == br->targetIsDecoy);
                if (sameSource) {
                    br->lastX = bestX; br->lastY = bestY; br->lastRegion = bestRegion;
                    br->targetScore = bestScore;
                    m->tx = bestX; m->ty = bestY;
                } else if (br->lockTimer <= 0.0f && bestScore >= br->targetScore * COOP_HUNTER_SWITCH_MUL) {
                    shouldSwitch = 1;
                }
            }
        }

        if(br->chasing){
            if(bestScore>.01f && bestPid==br->targetOwnerPlayerId && bestIsDecoy==br->targetIsDecoy)m->memAge=0;
            else if((m->memAge+=dt)>12.f && !shouldSwitch){
                br->chasing=0;m->state=0;m->pathIdx=m->pathLen=0;activeChasers--;continue;
            }
        }
        if (shouldSwitch) {
            m->memAge=0;
            br->chasing = 1;
            br->targetPlayerId = bestIsDecoy ? -1 : bestPid;
            br->targetOwnerPlayerId = bestPid;
            br->targetIsDecoy = bestIsDecoy;
            br->targetScore = bestScore;
            br->lockTimer = COOP_HUNTER_LOCK_MIN_S;
            br->lastX = bestX; br->lastY = bestY;
            br->lastRegion = bestRegion;
            m->state = 1;
            m->tx = bestX; m->ty = bestY;
        }

        /* 4. Move hunter toward authoritative target in maze (1.00x base speed, no party speed bonus) */
        if (br->chasing && m->stun <= 0.0f) {
            float dx = m->tx - m->x;
            float dy = m->ty - m->y;
            float dist = hypotf(dx, dy);
            if (dist > 0.25f) {
                w->hunterWindupPid[h]=-1;
                float step = fminf(dist,(m->speed>0?m->speed:1.65f)*CoopBarrierPace(h,m->x,m->y)*CoopFieldPace(COOP_REGION_MAZE,0,m->x,m->y)*dt);
                CoopMonsterFollowCue(m,step,dt);
            } else {
                if(br->lastRegion==COOP_REGION_AIRLOCK_EAST && w->sharedBreakerOpen && w->doorOpen>=.85f &&
                   !w->doorSealed && w->doorTempLockT<=0 && (w->floor!=8 || w->roster.mode!=COOP_MODE_NORMAL || Env256F8UsedController()!=F8_CTRL_NONE)){
                    AirDoor hatch;
                    if(AirGetDoor(0,&hatch) && hypotf(m->x-(hatch.x-.28f*hatch.nx),m->y-(hatch.y-.28f*hatch.ny))<.35f){
                        w->hunterCabinMask|=1u<<h; m->x=1.32f;m->y=2.5f; m->tx=m->x;m->ty=m->y;
                        w->hunterWindupPid[h]=-1;continue;
                    }
                }
                /* Contact strike on legal maze target (respects 3s revive protection & Ward guard). */
                if (!br->targetIsDecoy && br->targetPlayerId >= 0 && br->targetPlayerId < COOP_MAX_PLAYERS) {
                    const CoopPlayerState *tp = &w->players[br->targetPlayerId];
                    if (tp->active && tp->region == COOP_REGION_MAZE &&
                        tp->life == COOP_LIFE_ALIVE && tp->hiddenIn < 0 &&
                        hypotf(tp->posX - m->x, tp->posY - m->y) <= 0.65f) {
                        if(w->hunterWindupPid[h]!=br->targetPlayerId){
                            w->hunterWindupPid[h]=br->targetPlayerId;w->hunterWindup[h]=.28f;
                        } else if((w->hunterWindup[h]-=dt)<=0) {
                            CoopApplyPlayerDamage(br->targetPlayerId,34.0f,1); m->stun=1.2f;
                            w->hunterWindupPid[h]=-1;
                        } /* Attack cooldown preserves dodge/escape rhythm */
                    }
                }
                br->targetScore *= 0.85f;
                if (br->targetScore < 5.0f) {
                    br->chasing = 0;
                    m->state = 0;
                }
            }
        }
    }
}

/* One call per authoritative fixed tick. Seconds stay wire-compatible. */
int CoopTickReservations(void){
    CoopWorldState *w=CoopWorld();
    int changed=0;
    for(int i=0;i<COOP_MAX_PLAYERS;i++){
        CoopPlayerState *p=&w->players[i];
        if(!p->active || p->seat!=COOP_SEAT_DISCONNECTED)continue;
        int ticks=(int)lroundf(fminf(COOP_DISCONNECT_GRACE_S,fmaxf(0,p->disconnectTimer))*COOP_TICK_HZ);
        p->disconnectTimer=ticks>1?(float)(ticks-1)/COOP_TICK_HZ:0;
        if(ticks>1)continue;
        p->seat=COOP_SEAT_MIA;p->life=COOP_LIFE_DEAD;
        p->hiddenIn=p->cabinBoothSlot=-1;p->prevButtons=0;
        w->emergency.outsideConsent&=~(1<<i);
        CoopReleaseSeatActions(i);changed=1;
    }
    return changed;
}

void CoopSimStep(const CoopInputFrame inputs[COOP_MAX_PLAYERS], float dt) {
    CoopWorldState *w = CoopWorld();
    if (!w->active || dt <= 0.0f || !isfinite(dt)) return;

    for(int h=0;h<MON_HUNTER_MAX;h++)w->threatMarkedT[h]=fmaxf(0,w->threatMarkedT[h]-dt);
    for(int h=0;h<MON_HUNTER_MAX+COOP_LIGHTBEAST_SLOTS;h++)w->baseBarrierSlow[h]=fmaxf(0,w->baseBarrierSlow[h]-dt);
    if(w->floor==8 && w->roster.mode==COOP_MODE_NORMAL){
        float x,y; if(Env256F8Advance(dt,&x,&y))CoopSimEmitSound(-1,COOP_REGION_MAZE,x,y,62,22,1.4f,SK_REMOTE);
    }
    CoopFieldsTick(dt);
    SoundEventTick();
    CoopCrateTickClaims(dt);
    CoopLocksTick(dt);
    CoopRecallTick(dt);
    CoopTickEmergencyTimers(dt);

    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (!w->players[i].active) continue;
        CoopInputFrame blank;
        const CoopInputFrame *in = inputs ? &inputs[i] : NULL;
        if (!in) { CoopInputClear(&blank); in = &blank; }
        const CoopRegion beforeRegion = w->players[i].region;
        float bx = beforeRegion == COOP_REGION_MAZE ? w->players[i].posX : w->players[i].airX;
        float by = beforeRegion == COOP_REGION_MAZE ? w->players[i].posY : w->players[i].airY;
        CoopSimStepPlayer(i, in, dt);
        const CoopPlayerState *p = &w->players[i];
        float x = p->region == COOP_REGION_MAZE ? p->posX : p->airX;
        float y = p->region == COOP_REGION_MAZE ? p->posY : p->airY;
        float speed = beforeRegion == p->region ? hypotf(x-bx, y-by)/dt : 0.f;
        CoopRememberPose(i, (uint8_t)(1+CoopEvalAvatarPose(p,speed)), w->matchId, w->floor, w->tickCount+1);
    }

    CoopSimTickSoundsAndHunters(dt);
    CoopAiDirectorTick(dt);
    CoopDropDeadPlayersItems();
    CoopTickFloorTransition(dt);

    w->tickCount++;
    w->simTime += (double)dt;
    CoopSyncLocalViewToEngine();
}

int CoopClientFrameHook(float dt) {
    CoopWorldState *w = CoopWorld();
    if (!w->active) return 0; /* Single-player runs completely untouched */

    static unsigned int s_seq = 0u;
    CoopInputFrame frames[COOP_MAX_PLAYERS];
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) CoopInputClear(&frames[i]);
    int localPid = w->localView.localPlayerId;
    if (localPid < 0 || localPid >= COOP_MAX_PLAYERS) localPid = 0;
    CoopInputSampleDesktop(&frames[localPid], ++s_seq, dt);
    CoopSimStep(frames, dt);
    return 1;
}

#ifdef _WIN32
#include "network/net_room_image.h"
/* Mutable room-owned simulation state; do not include OS handles or profiles. */
void RoomFields_coop_sim(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(s_lastFloorBaseGold);
#undef FIELD
}
#endif
