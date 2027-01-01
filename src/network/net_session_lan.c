#include "network/peer_bridge.h"
#include "connection_policy.h"
#include "network/net_public_layout.h"
#include "network/coop_lan_floor_save.h"
#include "network/net_action_stream.h"
#include "network/net_visible_actors.h"
/* CANITY 2.6.0 Connection (C2 LAN)
 * Authoritative LAN Listen Server + Headless Server + LAN Client state machine.
 *
 * Implements:
 *   - UDP broadcast discovery & IP:Port direct connect
 *   - Protocol & content version verification (explicit mismatch rejection)
 *   - Optional room password
 *   - configVersion invalidation on public rule edits vs personal role/principal edits
 *   - 2-4 player all-ready check & 5s countdown (aborted on leave/unready)
 *   - Floor seed + FNV-1a map/props/interactables digest verification before debiting principal
 *   - 60Hz client input batching & 25Hz authoritative world snapshots over 120Hz CoopSimStep
 *   - Normal (8 floors) & Endless (every 5 floors node) synchronized floor transitions
 *   - 120s disconnect seat reservation & reconnectToken recovery
 *   - Isolated LAN coop profile (1,500G) and host exit checkpoint save */

#include "network/net_resume_clock.h"
#include "network/net_lan.h"
#include "coop/coop_pressure.h"
#include "coop/coop_session.h"
#include "coop/coop_sim.h"
#include "coop/coop_immersion.h"
#include "network/net_interp_opt.h"
#include "common.h"
#include "state.h"
#include "entity.h"
#include "loop_api.h"
#include "loop_private.h"
#include "present_api.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

#define NET_LAN_PEER_TIMEOUT_MS    6000u
#define NET_LAN_HEARTBEAT_MS       1000u
#define NET_LAN_VERIFY_TIMEOUT_S   4.5f
#define NET_LAN_ROOM_TTL_MS        6500u
#define NET_LAN_INPUT_HZ           60.0f
#define NET_LAN_SNAPSHOT_HZ        25.0f
#define NET_LAN_NORMAL_FLOORS      8

typedef struct {
    int            occupied;
    int            isLocal;
    NetEndpoint    ep;
    uint32_t       tokenLo;
    uint32_t       tokenHi;
    uint32_t       lastRecvMs;
    uint32_t       lastInputSeq;
    uint32_t lastInputMs;
    int awaitingResumeMap,layoutSent;
    NetActionRx actions;
    NetSnapHunter lastVisible[MON_HUNTER_MAX];
    NetRecvWindow  recvWin;
    CoopInputFrame latestInput;
    int            mapVerified;
    int            mapVerifyOk;
} HostPeerSlot;

typedef struct {
    int               initialized;
    NetLanRole        role;
    NetLanPhase       phase;
    int               headlessDedicated;
    int               localPid;

    NetUdpSocket      gameSock;
    NetUdpSocket      discoverSock;
    NetReliableQueue  reliable;

    /* Discovery state */
    int                  discoverOpen;
    uint32_t             probeNonce;
    uint32_t             lastProbeMs;
    NetLanDiscoveredRoom rooms[NET_LAN_MAX_ROOMS];
    int                  roomCount;

    /* Room & roster snapshot */
    char              roomName[NET_NAME_MAX];
    char              password[NET_PASS_MAX];
    NetRosterSync     roster;
    CoopLanProfile    profile;

    /* Host state */
    HostPeerSlot      peers[COOP_MAX_PLAYERS];
    CoopLanFloorSave entry;
    int hasEntry, hasSavedEntry, restoredRosterOnly;
    unsigned paidNotified;
    NetFloorSync      pendingFloorSync;
    NetPublicLayout publicLayout;
    float             verifyTimer;
    float             simAccum;
    float             snapAccum;
    float             rosterAccum;
    uint32_t          snapSeq;
    uint32_t          nextMatchId;

    /* Client state */
    NetEndpoint       hostEp;
    uint32_t          hostLastRecvMs;
    uint32_t          lastPingSendMs;
    int               lastRttMs;
    NetRecvWindow     hostRecvWin;
    uint32_t          inputSeq;
    CoopInputFrame    inputHist[NET_INPUT_REDUNDANCY];
    int               inputHistCount;
    float             inputAccum;
    uint32_t          lastSnapTick, lastVisibleTick, lastRosterSeq;
    NetFloorSync clientLayout;int needLayout;
    NetActionTx actionTx;
    float             connectTimer;
    NetInterpBuffer   interpBuf;
    NetFieldCursor fieldCursor;

    /* Status banner */
    char              statusEn[NET_LAN_STATUS_TEXT_MAX];
    char              statusZh[NET_LAN_STATUS_TEXT_MAX];
    int               statusErr;
} NetLanState;

static void LanSendVoiceHook(uint8_t rmsLevel, const uint8_t *ulaw160, size_t len);
static void LanSendPingHook(CoopPingKind kind, CoopRegion region, float x, float y);
static NetLanState g_lan;

static void SetStatus(int isErr, const char *en, const char *zh) {
    g_lan.statusErr = isErr;
    snprintf(g_lan.statusEn, sizeof(g_lan.statusEn), "%s", en ? en : "");
    snprintf(g_lan.statusZh, sizeof(g_lan.statusZh), "%s", zh ? zh : "");
    uiDirty = 1;
}

static uint32_t MixHash32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}

static void GenToken64(uint32_t *lo, uint32_t *hi) {
    static uint32_t s_counter = 0x260C02u;
    uint32_t t = NetNowMs() ^ (uint32_t)time(NULL);
    s_counter += 0x9E3779B9u;
    *lo = MixHash32(t ^ s_counter);
    *hi = MixHash32((t * 33u) ^ (s_counter + 0x517CC1B7u));
    if (*lo == 0u && *hi == 0u) *lo = 1u;
}

static void ClampPrincipalForBank(int bankGold, int *principalIdx) {
    int idx = *principalIdx;
    if (idx < 0) idx = 0;
    if (idx > 5) idx = 5;
    while (idx > 0 && CoopPrincipalForIndex(idx) > bankGold) idx--;
    *principalIdx = idx;
}

static void BuildRosterFromWorld(void) {
    CoopWorldState *w = CoopWorld();
    NetRosterSync *r = &g_lan.roster;
    memset(r, 0, sizeof(*r));
    r->configVersion = w->roster.configVersion;
    r->matchId = w->matchId;
    r->hostPid = w->roster.hostPlayerId;
    r->mode = (uint8_t)w->roster.mode;
    r->tier = (uint8_t)w->roster.tier;
    r->maxPlayers = (uint8_t)w->roster.maxPlayers;
    r->inMatch = (uint8_t)(g_lan.phase == NET_PHASE_IN_MATCH ? 1 : 0);
    r->countdownActive = (uint8_t)(w->roster.countdownActive ? 1 : 0);
    r->hasPassword = (uint8_t)(g_lan.password[0] != '\0' ? 1 : 0);
    r->countdownSec = w->roster.countdownSec;
    snprintf(r->roomName, sizeof(r->roomName), "%s", g_lan.roomName);

    CoopLoadInput loadIn[COOP_MAX_PLAYERS];
    int loadCount = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        const CoopPlayerState *p = &w->players[i];
        NetRosterSeat *s = &r->seats[i];
        s->active = (uint8_t)(p->active ? 1 : 0);
        s->seat = (uint8_t)p->seat;
        s->role = (uint8_t)p->role;
        s->principalIndex = (uint8_t)p->principalIndex;
        s->ready = (uint8_t)(p->ready ? 1 : 0);
        s->life = (uint8_t)p->life;
        s->bankGold = p->bankGold;
        s->principalGold = p->principalGold;
        s->disconnectRemainS = p->disconnectTimer;
        snprintf(s->name, sizeof(s->name), "%s", p->name);
        if (p->active && (p->seat == COOP_SEAT_CONNECTED || p->seat == COOP_SEAT_DISCONNECTED)) {
            loadIn[loadCount].principalIndex = p->principalIndex;
            loadIn[loadCount].gearScoreA = 0.0f;
            loadCount++;
        }
    }
    CoopPressureResult pr = CoopComputePressure(w->roster.tier, loadIn, loadCount);
    if(!(g_lan.phase==NET_PHASE_IN_MATCH)) {
        w->pressureFixed1000=pr.pressureFixed1000; w->teamLoadFixed1000=pr.teamLoadFixed1000;
    }
    r->pressureFixed1000=w->pressureFixed1000; r->teamLoadFixed1000=w->teamLoadFixed1000;
}

/* The seat can finish a run while its owner remains connected as a spectator. */
static int HostPeerListening(int pid,uint32_t now) {
    if(pid<0 || pid>=COOP_MAX_PLAYERS || !g_lan.peers[pid].occupied)return 0;
    CoopSeatState seat=CoopWorld()->players[pid].seat;
    return seat==COOP_SEAT_CONNECTED || (seat==COOP_SEAT_EXTRACTED &&
       (g_lan.peers[pid].isLocal || (uint32_t)(now-g_lan.peers[pid].lastRecvMs)<=NET_LAN_PEER_TIMEOUT_MS));
}

static void HostBroadcastReliable(uint8_t msgType, const void *payload, size_t payloadLen, int skipPid) {
    uint32_t now = NetNowMs();
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (i == skipPid) continue;
        if (!g_lan.peers[i].occupied || g_lan.peers[i].isLocal) continue;
        if(!HostPeerListening(i,now)) continue;
        NetReliableSend(&g_lan.reliable, &g_lan.gameSock, &g_lan.peers[i].ep,
                        msgType, payload, payloadLen, now);
    }
}

static void HostBroadcastRoster(void) {
    BuildRosterFromWorld();
    uint8_t payload[NET_MAX_PACKET_SIZE];
    size_t n = NetEncodeRosterSync(payload, sizeof(payload), &g_lan.roster);
    if (n > 0) HostBroadcastReliable(NET_MSG_ROSTER_SYNC, payload, n, -1);
    uiDirty = 1;
}

static int HostConnectedCount(void) {
    CoopWorldState *w = CoopWorld();
    int n = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (w->players[i].active && w->players[i].seat == COOP_SEAT_CONNECTED) n++;
    }
    return n;
}

static int HostAllConnectedReady(void) {
    unsigned occupied=0;
    for(int i=0;i<COOP_MAX_PLAYERS;i++)if(g_lan.peers[i].occupied)occupied|=1u<<i;
    return HostRosterReady(CoopWorld(),occupied);
}

static void HostAbortCountdown(const char *en, const char *zh) {
    CoopWorldState *w = CoopWorld();
    if (w->roster.countdownActive) {
        w->roster.countdownActive = 0;
        w->roster.countdownSec = 0.0f;
        if (en && zh) SetStatus(0, en, zh);
    }
}

#include "host_recovery.inc"

static void HostBeginFloorSync(int floor, unsigned int seed, int isAdvance) {
    CoopWorldState *w = CoopWorld();
    if (!isAdvance) {
        w->matchId = ++g_lan.nextMatchId;
        if (!CoopSimStartPreparedMatch(w->matchId, seed)) {
            SetStatus(1, "Failed to initialize match floor.", "初始化联机楼层失败。");
            g_lan.phase = NET_PHASE_LOBBY;
            return;
        }
        for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
            g_lan.peers[i].lastInputSeq = 0;
            g_lan.peers[i].awaitingResumeMap = 0;
            memset(g_lan.peers[i].lastVisible, 0, sizeof(g_lan.peers[i].lastVisible));
            CoopInputClear(&g_lan.peers[i].latestInput);
            g_lan.peers[i].mapVerified = g_lan.peers[i].isLocal ? 1 : 0;
            g_lan.peers[i].mapVerifyOk = g_lan.peers[i].isLocal ? 1 : 0;
        }
    } else {
        CoopSimSetupFloor(floor, seed);
        for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
            g_lan.peers[i].mapVerified = g_lan.peers[i].isLocal ? 1 : 0;
            g_lan.peers[i].mapVerifyOk = g_lan.peers[i].isLocal ? 1 : 0;
        }
    }

    NetFloorSync fs;
    memset(&fs, 0, sizeof(fs));
    fs.matchId = w->matchId;
    fs.seed = seed; fs.expeditionSeed=CoopWorld()->seed;
    fs.ruleVersion = w->roster.configVersion;
    fs.contentVer = NetContentVersionHash();
    fs.floor = floor;
    fs.mode = (uint8_t)w->roster.mode;
    fs.tier = (uint8_t)w->roster.tier;
    fs.isEndlessNode = (uint8_t)((w->roster.mode == COOP_MODE_ENDLESS && floor > 0 && (floor % 5) == 0) ? 1 : 0);
    NetComputeCurrentFloorDigest(&fs.digest);
    NetCapturePublicLayout(&g_lan.publicLayout,&fs);
    for(int i=0;i<COOP_MAX_PLAYERS;i++){g_lan.peers[i].layoutSent=0;
        if(isAdvance && g_lan.peers[i].occupied && !g_lan.peers[i].isLocal)g_lan.peers[i].awaitingResumeMap=1;
    }

    g_lan.pendingFloorSync = fs;
    g_lan.verifyTimer = NET_LAN_VERIFY_TIMEOUT_S;
    g_lan.phase = isAdvance ? NET_PHASE_IN_MATCH : NET_PHASE_VERIFYING;

    uint8_t payload[NET_MAX_PACKET_SIZE];
    size_t n = NetEncodeFloorSync(payload, sizeof(payload), &fs);
    if (n > 0) {
        HostBroadcastReliable(isAdvance ? NET_MSG_FLOOR_ADVANCE : NET_MSG_FLOOR_SYNC,
                              payload, n, -1);
    }

    if (isAdvance) HostRememberFloorEntry();
    if (!isAdvance) {
        SetStatus(0, "Verifying floor digest with squad...", "正在校验全队地图摘要与版本...");
    }
}

static void HostAbortMatchVerify(NetRejectReason,const char*,const char*);
static void HostCommitMatchBegin(void) {
    CoopWorldState *w = CoopWorld();
    NetMatchControl ctrl;
    memset(&ctrl, 0, sizeof(ctrl));
    ctrl.matchId = w->matchId;
    ctrl.floor = w->floor;
    ctrl.reason = NET_REJECT_NONE;

    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        CoopPlayerState *p = &w->players[i];
        if (!p->active || p->seat != COOP_SEAT_CONNECTED) continue;
        int want = CoopPrincipalForIndex(p->principalIndex);
        if (want > p->bankGold) want = p->bankGold;
        if (want < 0) want = 0;
        /* Idempotent match-start debit via C1 transaction ledger. */
        if (CoopTxCommit(w->floor, COOP_TX_MATCH_START, (int)w->matchId, i, 1u, i, want)) {
            p->bankGold -= want;
            p->principalGold = want;
            p->carryGold = want;
            ctrl.principalDebited[i] = want;
        }
    }
    if(g_lan.localPid>=0){
        CoopLanProfile next=g_lan.profile;
        next.bankGold=w->players[g_lan.localPid].bankGold;
        int ok=CoopSaveBalanceIntent(w->matchId,next.bankGold,g_lan.profile.bankGold,1);
        if(ok)HostRememberFloorEntry();
        if(!ok || !g_lan.hasSavedEntry || !CoopLanSaveWriteProfile(&next)){
            for(int i=0;i<COOP_MAX_PLAYERS;i++){
                w->players[i].bankGold+=ctrl.principalDebited[i];
                w->players[i].principalGold=w->players[i].carryGold=0;
            }
            storageBlocked=!CoopLanFloorConsume()||!CoopClearIntent();
            g_lan.hasSavedEntry=g_lan.hasEntry=0;
            HostAbortMatchVerify(NET_REJECT_MAP_MISMATCH,"Cannot save. No stake charged.","无法保存开局安全点，本金未扣。");return;
        }
        g_lan.profile=next;
    }
    uint8_t payload[NET_MAX_PACKET_SIZE];
    size_t n = NetEncodeMatchControl(payload, sizeof(payload), &ctrl);
    if (n > 0) HostBroadcastReliable(NET_MSG_MATCH_BEGIN, payload, n, -1);

    g_lan.phase = NET_PHASE_IN_MATCH;
    g_lan.simAccum = 0.0f;
    g_lan.snapAccum = 0.0f;
    HostBroadcastRoster();
    if (!g_lan.headlessDedicated) {
        CoopSyncLocalViewToEngine();
        currentState = STATE_PLAYING;
        ForceCursor(0);
        firstMouseMove = 1;
        uiDirty = 1;
    }
    SetStatus(0, "Match started (LAN authoritative).", "局域网对局已开始（房主权威同步）。");
}

static void HostAbortMatchVerify(NetRejectReason reason, const char *en, const char *zh) {
    CoopWorldState *w = CoopWorld();
    NetMatchControl ctrl;
    memset(&ctrl, 0, sizeof(ctrl));
    ctrl.matchId = w->matchId;
    ctrl.floor = w->floor;
    ctrl.reason = (uint8_t)reason;
    uint8_t payload[NET_MAX_PACKET_SIZE];
    size_t n = NetEncodeMatchControl(payload, sizeof(payload), &ctrl);
    if (n > 0) HostBroadcastReliable(NET_MSG_MATCH_ABORT, payload, n, -1);

    w->active = 0;
    w->roster.countdownActive = 0;
    w->roster.countdownSec = 0.0f;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) w->players[i].ready = 0;
    g_lan.phase = NET_PHASE_LOBBY;
    SetStatus(1, en, zh);
    HostBroadcastRoster();
}

static void HostCheckVerifyComplete(void) {
    if (g_lan.phase != NET_PHASE_VERIFYING) return;
    CoopWorldState *w = CoopWorld();
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (!g_lan.peers[i].occupied || g_lan.peers[i].isLocal) continue;
        if (w->players[i].seat != COOP_SEAT_CONNECTED) continue;
        if (!g_lan.peers[i].mapVerified) return;
        if (!g_lan.peers[i].mapVerifyOk) {
            HostAbortMatchVerify(NET_REJECT_MAP_MISMATCH,
                                 "Map digest mismatch: returned to lobby, no gold charged.",
                                 "地图摘要校验不一致：已退回准备室，未扣除本金。");
            return;
        }
    }
    if(!g_lan.headlessDedicated && (storageBlocked||g_lan.hasSavedEntry)){
        if(storageBlocked||!CoopLanFloorConsume()||!CoopClearIntent()){
            HostAbortMatchVerify(NET_REJECT_MAP_MISMATCH,"Could not retire the previous host checkpoint; no gold was charged.","旧的房主存档未能关闭，未扣除本金。");
            return;
        }
        g_lan.hasSavedEntry=0;
    }
    g_lan.paidNotified=0;
    HostCommitMatchBegin();
}

static void HostFinishMatchSettlement(int survived) {
    CoopWorldState *w = CoopWorld();
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        CoopPlayerState *p = &w->players[i];
        if (!p->active || p->personalSettled) continue;
        int payout = CoopComputeSettlementPayout(w->roster.mode, w->roster.tier, w->floor,
                                                 p->principalGold, p->carryGold,
                                                 survived && p->life != COOP_LIFE_DEAD);
        if (CoopTxCommit(w->floor, COOP_TX_SETTLEMENT, (int)w->matchId, i, 1u, i, payout)) {
            p->bankGold += payout;
            p->personalSettled=1;
            p->carryGold = 0;
            p->principalGold = 0;
        }
        p->ready = 0;
    }
    for(int i=0;i<COOP_MAX_PLAYERS;i++)if(w->players[i].active&&!w->players[i].personalSettled){
        PendingBalance();return;
    }
    if(!CloseHostWallet(w))return;
    CoopLanSaveClearCheckpoint();

    NetMatchControl ctrl;
    memset(&ctrl, 0, sizeof(ctrl));
    ctrl.matchId = w->matchId;
    ctrl.floor = w->floor;
    ctrl.reason = NET_REJECT_NONE;
    uint8_t payload[NET_MAX_PACKET_SIZE];
    size_t n = NetEncodeMatchControl(payload, sizeof(payload), &ctrl);
    if (n > 0) HostBroadcastReliable(NET_MSG_MATCH_ABORT, payload, n, -1);

    w->active = 0;
    g_lan.phase = NET_PHASE_LOBBY;
    g_lan.restoredRosterOnly=0;
    for(int i=0;i<COOP_MAX_PLAYERS;i++){
        w->players[i].ready=0;
        if(w->players[i].seat==COOP_SEAT_EXTRACTED && HostPeerListening(i,NetNowMs()))
            w->players[i].seat=COOP_SEAT_CONNECTED;
    }
    HostBroadcastRoster();
    if (!g_lan.headlessDedicated) {
        currentState = STATE_MULTIPLAYER;
        ForceCursor(1);
        uiDirty = 1;
    }
    SetStatus(0,
              survived ? "Extraction settled! Returned to lobby." : "Squad defeated. Refund settled.",
              survived ? "全队撤离结算完成，已返回准备室。" : "小队全灭，死亡返还已结算并返回准备室。");
}

static void HostSendSnapshot(void) {
    CoopWorldState *w = CoopWorld();
    NetWorldSnapshot snap;
    memset(&snap, 0, sizeof(snap));
    snap.matchId = w->matchId;
    snap.voiceAttractsMonsters = (uint8_t)CoopVoiceGetState()->voiceAttractsMonsters;
    snap.tickCount = w->tickCount;
    snap.floor = w->floor;
    snap.mode = (uint8_t)w->roster.mode;
    snap.tier = (uint8_t)w->roster.tier;
    snap.pressureFixed1000 = w->pressureFixed1000;
    snap.teamLoadFixed1000 = w->teamLoadFixed1000;
    snap.doorOpen = w->doorOpen;
    snap.doorTempLockT = w->doorTempLockT;
    snap.doorSealHoldT = w->doorSealHoldT;
    snap.doorSealed = (uint8_t)(w->doorSealed ? 1 : 0);
    snap.sharedFusesHeld = (uint8_t)w->sharedFusesHeld;
    snap.sharedFusesNeeded = (uint8_t)w->sharedFusesNeeded;
    snap.sharedBreakerOpen = (uint8_t)(w->sharedBreakerOpen ? 1 : 0);
    snap.sharedGoldPoolTotal = w->sharedGoldPoolTotal;
    snap.floorPhase = (uint8_t)w->floorPhase;
    snap.emergencyAlarm = (uint8_t)(w->emergency.alarmActive ? 1 : 0);
    snap.recallTargetPid = (int8_t)(w->recall.active ? w->recall.targetPid : -1);
    snap.duoGraceTimer = w->emergency.duoGraceTimer;
    snap.stagingTimer = w->stagingTimer;
    snap.recallTotalCost = w->recall.active ? w->recall.totalCost : 0;
    {
        int funded = 0;
        for (int k = 0; k < COOP_MAX_PLAYERS; k++) funded += w->recall.pledge[k];
        snap.recallFunded = funded;
    }

    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        const CoopPlayerState *p = &w->players[i];
        const CoopInputFrame *in = &g_lan.peers[i].latestInput;
        float speed = (in->focusLost || p->menuOpen) ? 0.f : fabsf(in->moveForward)+fabsf(in->moveStrafe);
        snap.visualPose[i] = p->active ? (uint8_t)(1+CoopEvalAvatarPose(p,speed)) : 0;
        NetSnapPlayer *sp = &snap.players[i];
        snap.lastInputSeq[i] = g_lan.peers[i].lastInputSeq;
        sp->active = (uint8_t)(p->active ? 1 : 0);
        sp->seat = (uint8_t)p->seat;
        sp->life = (uint8_t)p->life;
        sp->region = (uint8_t)p->region;
        sp->role = (uint8_t)p->role;
        sp->flashlightOn = (uint8_t)(p->flashlightOn ? 1 : 0);
        sp->hiddenIn = (int8_t)p->hiddenIn;
        sp->cabinBoothSlot = (int8_t)p->cabinBoothSlot;
        sp->posX = p->posX; sp->posY = p->posY;
        sp->airX = p->airX; sp->airY = p->airY;
        sp->dirX = p->dirX; sp->dirY = p->dirY;
        sp->pitch = p->pitch;
        sp->sanity = p->sanity; sp->battery = p->battery; sp->stamina = p->stamina;
        sp->carryGold = p->carryGold; sp->bankGold = p->bankGold;
        sp->selectedItem = p->selectedItem;
        sp->disconnectTimer = p->disconnectTimer;
        sp->downCount = (uint8_t)p->downCount;
        sp->floorVote = (uint8_t)p->floorVote;
        sp->dragTargetId = (int8_t)p->dragTargetId;
        sp->bleedoutTimer = p->bleedoutTimer;
        sp->reviveProgress = p->reviveProgress;
    }
    for (int i = 0; i < MON_HUNTER_MAX; i++) {
        NetSnapHunter *sh = &snap.hunters[i];
        sh->active = (uint8_t)(monHunters[i].active ? 1 : 0);
        sh->chasing = (uint8_t)(w->hunters[i].chasing ? 1 : 0);
        sh->targetPid = (int8_t)w->hunters[i].targetPlayerId;
        sh->lastRegion = (uint8_t)((unsigned)w->hunters[i].lastRegion | ((w->hunterCabinMask & (1u<<i))?0x80u:0u));
        sh->x = monHunters[i].x;
        sh->y = monHunters[i].y;
    }

    uint8_t payload[NET_MAX_PACKET_SIZE];
    g_lan.snapSeq++;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (!g_lan.peers[i].occupied || g_lan.peers[i].isLocal) continue;
        if(!HostPeerListening(i,NetNowMs())) continue;
        NetWorldSnapshot filtered = snap;
        NetFilterVisibleHunters(&filtered, g_lan.peers[i].lastVisible, &w->players[i], g_lan.snapSeq);
        size_t n = NetEncodeWorldSnapshot(payload, sizeof(payload), &filtered);
        if (!n) continue;
        if(!(g_lan.snapSeq&1u)){
            uint8_t field[NET_MAX_PACKET_SIZE];size_t fl=NetWriteFieldState(field,sizeof field,w,w->matchId,i);
            if(fl)NetSendUnreliable(&g_lan.gameSock,&g_lan.peers[i].ep,NET_MSG_FIELD_STATE,g_lan.snapSeq,0,field,fl);
        }
        NetSendUnreliable(&g_lan.gameSock, &g_lan.peers[i].ep,
                          NET_MSG_WORLD_SNAPSHOT, g_lan.snapSeq,
                          g_lan.peers[i].lastInputSeq, payload, n);
        uint8_t ack[16];
        size_t ak = NetActionOffer(&g_lan.peers[i].actions,w->matchId,(uint32_t)w->floor,NetNowMs(),ack,sizeof(ack));
        if (ak) NetSendUnreliable(&g_lan.gameSock,&g_lan.peers[i].ep,NET_MSG_ACTION_ACK,g_lan.snapSeq,0,ack,ak);
        uint8_t actors[NET_AUX_MAX_BYTES];
        size_t an = NetWriteVisibleActors(actors, sizeof(actors), w, i);
        if (an) NetSendUnreliable(&g_lan.gameSock, &g_lan.peers[i].ep,
                        NET_MSG_VISIBLE_ACTORS, g_lan.snapSeq, 0, actors, an);
    }
}

static int HostFindPeerByEp(const NetEndpoint *ep) {
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (g_lan.peers[i].occupied && !g_lan.peers[i].isLocal &&
            NetEndpointEqual(&g_lan.peers[i].ep, ep)) {
            return i;
        }
    }
    return -1;
}

static void HostSendReject(const NetEndpoint *to, NetRejectReason reason) {
    NetJoinReject rej;
    rej.reason = (uint8_t)reason;
    rej.serverProtoVer = (uint16_t)CANITY_NET_PROTO_VER;
    rej.serverContentVer = NetContentVersionHash();
    uint8_t payload[64];
    size_t n = NetEncodeJoinReject(payload, sizeof(payload), &rej);
    if (n > 0) NetSendUnreliable(&g_lan.gameSock, to, NET_MSG_JOIN_REJECT, 0u, 0u, payload, n);
}

static void HostHandleDiscoverReq(const NetEndpoint *from, const uint8_t *payload, size_t len) {
    NetDiscoverReq req;
    if (!NetDecodeDiscoverReq(payload, len, &req)) return;
    CoopWorldState *w = CoopWorld();
    NetDiscoverResp resp;
    memset(&resp, 0, sizeof(resp));
    resp.probeNonce = req.probeNonce;
    resp.echoTimeMs = req.clientTimeMs;
    resp.protoVer = (uint16_t)CANITY_NET_PROTO_VER;
    resp.gamePort = g_lan.gameSock.boundPort;
    resp.contentVer = NetContentVersionHash();
    resp.mode = (uint8_t)w->roster.mode;
    resp.tier = (uint8_t)w->roster.tier;
    resp.playerCount = (uint8_t)HostConnectedCount();
    resp.maxPlayers = (uint8_t)w->roster.maxPlayers;
    resp.hasPassword = (uint8_t)(g_lan.password[0] != '\0' ? 1 : 0);
    resp.inMatch = (uint8_t)(g_lan.phase == NET_PHASE_IN_MATCH ? 1 : 0);
    snprintf(resp.roomName, sizeof(resp.roomName), "%s", g_lan.roomName);
    snprintf(resp.hostName, sizeof(resp.hostName), "%s",
             g_lan.headlessDedicated ? "DEDICATED" : g_lan.profile.playerName);
    uint8_t out[NET_MAX_PACKET_SIZE];
    size_t n = NetEncodeDiscoverResp(out, sizeof(out), &resp);
    if (n > 0) {
        NetSendUnreliable(&g_lan.discoverSock, from, NET_MSG_DISCOVER_RESP, 0u, 0u, out, n);
    }
}

static void AdmitGuest(const NetEndpoint *from,const uint8_t *payload,size_t payloadLen,uint32_t nowMs){
    CoopWorldState *w=CoopWorld();

        NetJoinReq req;
        if (!NetDecodeJoinReq(payload, payloadLen, &req)) return;
        if (req.protoVer != CANITY_NET_PROTO_VER || req.contentVer != NetContentVersionHash()) {
            HostSendReject(from, NET_REJECT_VERSION);
            return;
        }
        if (g_lan.password[0] && strcmp(g_lan.password, req.password) != 0) {
            HostSendReject(from, NET_REJECT_PASSWORD);
            return;
        }

        /* Duplicate join from already connected endpoint -> resend ACK + roster. */
        int pid = HostFindPeerByEp(from);
        if(pid>=0 && (w->players[pid].seat!=COOP_SEAT_CONNECTED || g_lan.phase!=NET_PHASE_LOBBY)){
            HostSendReject(from,NET_REJECT_IN_PROGRESS);return;
        }
        if (pid < 0) {
            if (g_lan.phase != NET_PHASE_LOBBY || g_lan.restoredRosterOnly) {
                HostSendReject(from, NET_REJECT_IN_PROGRESS);
                return;
            }
            if (HostConnectedCount() >= w->roster.maxPlayers) {
                HostSendReject(from, NET_REJECT_FULL);
                return;
            }
            pid = CoopSessionJoinSeat(-1, req.playerName[0] ? req.playerName : "GUEST",
                                      (int)(req.role & 3u), (int)(req.principalIndex % 6u));
            if (pid < 0) {
                HostSendReject(from, NET_REJECT_FULL);
                return;
            }
            /* An independent LAN guest may bring only their LAN profile opening balance.
               Existing seats/reconnect never take a new opening claim. */
            if(req.hasLanBank)w->players[pid].bankGold=req.lanBank;
            ClampPrincipalForBank(w->players[pid].bankGold,&w->players[pid].principalIndex);
            memset(&g_lan.peers[pid], 0, sizeof(g_lan.peers[pid]));
            g_lan.peers[pid].occupied = 1;
            g_lan.peers[pid].isLocal = 0;
            g_lan.peers[pid].ep = *from;
            g_lan.peers[pid].lastRecvMs = nowMs;
            GenToken64(&g_lan.peers[pid].tokenLo, &g_lan.peers[pid].tokenHi);
            NetRecvWindowInit(&g_lan.peers[pid].recvWin);
            HostAbortCountdown("Player joined: countdown canceled.", "新玩家加入，倒计时已中止。");
        }

        NetJoinAck ack;
        memset(&ack, 0, sizeof(ack));
        ack.assignedPid = pid;
        ack.reconnectTokenLo = g_lan.peers[pid].tokenLo;
        ack.reconnectTokenHi = g_lan.peers[pid].tokenHi;
        ack.configVersion = w->roster.configVersion;
        ack.matchId = w->matchId;
        ack.resumedMatch = (uint8_t)(g_lan.phase == NET_PHASE_IN_MATCH ? 1 : 0);
        uint8_t out[128];
        size_t n = NetEncodeJoinAck(out, sizeof(out), &ack);
        if (n > 0) NetReliableSend(&g_lan.reliable, &g_lan.gameSock, from, NET_MSG_JOIN_ACK, out, n, nowMs);
        HostBroadcastRoster();
        return;
    }

static void ResumeGuest(const NetEndpoint *from,const uint8_t *payload,size_t payloadLen,uint32_t nowMs){
    CoopWorldState *w=CoopWorld();

        NetReconnectReq req;
        if (!NetDecodeReconnectReq(payload, payloadLen, &req)) return;
        if (req.contentVer != NetContentVersionHash()) {
            HostSendReject(from, NET_REJECT_VERSION);
            return;
        }
        int pid = req.pid;
        if(FriendMode() && (unsigned)pid<COOP_MAX_PLAYERS){
            uint64_t expected=PeerTicket(g_lan.peers[pid].tokenLo,g_lan.peers[pid].tokenHi,from->port);
            if(!expected || (uint32_t)expected!=req.reconnectTokenLo ||
               (uint32_t)(expected>>32)!=req.reconnectTokenHi){
                HostSendReject(from,NET_REJECT_NO_SEAT);return;
            }
            req.reconnectTokenLo=g_lan.peers[pid].tokenLo;
            req.reconnectTokenHi=g_lan.peers[pid].tokenHi;
        }
        if (pid < 0 || pid >= COOP_MAX_PLAYERS || !g_lan.peers[pid].occupied ||
            g_lan.peers[pid].isLocal ||
            g_lan.peers[pid].tokenLo != req.reconnectTokenLo ||
            g_lan.peers[pid].tokenHi != req.reconnectTokenHi ||
            !ResumeEligible(&w->players[pid])) {
            HostSendReject(from, NET_REJECT_NO_SEAT);
            return;
        }
        /* Restore seat within 120s grace window. */
        NetReliableClearFor(&g_lan.reliable,&g_lan.peers[pid].ep);
        g_lan.peers[pid].ep = *from;
        g_lan.peers[pid].lastRecvMs = nowMs;
        NetRecvWindowInit(&g_lan.peers[pid].recvWin);
        g_lan.peers[pid].lastInputSeq = 0;
        NetActionResetRx(&g_lan.peers[pid].actions,w->matchId,(uint32_t)w->floor);
        g_lan.peers[pid].layoutSent=0;
        g_lan.peers[pid].awaitingResumeMap = (g_lan.phase == NET_PHASE_IN_MATCH);
        g_lan.peers[pid].lastInputMs = 0;
        CoopInputClear(&g_lan.peers[pid].latestInput);
        w->players[pid].seat = COOP_SEAT_CONNECTED;
        w->players[pid].disconnectTimer = 0.0f;

        NetJoinAck ack;
        memset(&ack, 0, sizeof(ack));
        ack.assignedPid = pid;
        ack.reconnectTokenLo = g_lan.peers[pid].tokenLo;
        ack.reconnectTokenHi = g_lan.peers[pid].tokenHi;
        ack.configVersion = w->roster.configVersion;
        ack.matchId = w->matchId;
        ack.resumedMatch = (uint8_t)(g_lan.phase == NET_PHASE_IN_MATCH ? 1 : 0);
        uint8_t out[NET_MAX_PACKET_SIZE];
        size_t n = NetEncodeJoinAck(out, sizeof(out), &ack);
        if (n > 0) NetReliableSend(&g_lan.reliable, &g_lan.gameSock, from, NET_MSG_JOIN_ACK, out, n, nowMs);

        HostBroadcastRoster();
        if (g_lan.phase == NET_PHASE_IN_MATCH) {
            size_t fn = NetEncodeFloorSync(out, sizeof(out), &g_lan.pendingFloorSync);
            if (fn > 0) NetReliableSend(&g_lan.reliable, &g_lan.gameSock, from, NET_MSG_FLOOR_SYNC, out, fn, nowMs);
        }
        SetStatus(0, "Teammate reconnected to reserved seat.", "掉线队友已重连回原席位。");
        return;
    }

static void HostHandlePacket(const NetEndpoint *from, const NetPacketHeader *hdr,
                             const uint8_t *payload, size_t payloadLen, uint32_t nowMs) {
    CoopWorldState *w = CoopWorld();
    if (hdr->flags & NET_FLAG_RELIABLE) {
        NetSendAckPacket(&g_lan.gameSock, from, hdr->seq);
    }
    if (hdr->type == NET_MSG_ACK) {
        NetReliableAck(&g_lan.reliable, from, hdr->ack);
        return;
    }
    if (hdr->type == NET_MSG_PING) {
        int pid = HostFindPeerByEp(from);
        if (pid >= 0) g_lan.peers[pid].lastRecvMs = nowMs;
        NetSendUnreliable(&g_lan.gameSock, from, NET_MSG_PONG, hdr->seq, hdr->seq, payload, payloadLen);
        return;
    }
    if (hdr->type == NET_MSG_DISCOVER_REQ) {
        HostHandleDiscoverReq(from, payload, payloadLen);
        return;
    }

    if(hdr->type==NET_MSG_JOIN_REQ){AdmitGuest(from,payload,payloadLen,nowMs);return;}
    if(hdr->type==NET_MSG_RECONNECT_REQ){ResumeGuest(from,payload,payloadLen,nowMs);return;}

    int pid = HostFindPeerByEp(from);
    if (pid < 0) return;
    if(w->players[pid].seat==COOP_SEAT_MIA||w->players[pid].seat==COOP_SEAT_DISCONNECTED)return;
    g_lan.peers[pid].lastRecvMs = nowMs;

    if ((hdr->flags & NET_FLAG_RELIABLE) && !NetRecvWindowAccept(&g_lan.peers[pid].recvWin, hdr->seq)) {
        return; /* Duplicate reliable packet already processed (ACK was resent above). */
    }

    switch (hdr->type) {
    case NET_MSG_LEAVE:
        NetReliableClearFor(&g_lan.reliable, from);
        if (g_lan.phase==NET_PHASE_IN_MATCH && w->players[pid].seat==COOP_SEAT_EXTRACTED) {
            /* Leaving spectate ends this connection, not the completed extraction. */
            memset(&g_lan.peers[pid].ep,0,sizeof(g_lan.peers[pid].ep));
            g_lan.peers[pid].lastRecvMs=nowMs-NET_LAN_PEER_TIMEOUT_MS-1u;
        } else if (g_lan.phase == NET_PHASE_IN_MATCH) {
            w->players[pid].seat = COOP_SEAT_DISCONNECTED;
            w->players[pid].disconnectTimer = COOP_DISCONNECT_GRACE_S;
        } else {
            CoopSessionLeaveSeat(pid);
            g_lan.peers[pid].occupied = 0;
            HostAbortCountdown("Player left: countdown canceled.", "有队友离开，倒计时已中止。");
        }
        HostBroadcastRoster();
        break;

    case NET_MSG_SET_PLAYER_CFG: {
        NetSetPlayerCfg cfg;
        if (g_lan.phase == NET_PHASE_LOBBY && NetDecodeSetPlayerCfg(payload, payloadLen, &cfg)) {
            int pIdx = (int)cfg.principalIndex;
            ClampPrincipalForBank(w->players[pid].bankGold, &pIdx);
            CoopSessionSetPlayerConfig(pid, (int)(cfg.role & 3u), pIdx);
            HostAbortCountdown("Teammate changed loadout: countdown canceled.",
                               "队友修改了角色或本金，倒计时已中止。");
            HostBroadcastRoster();
        }
        break;
    }

    case NET_MSG_SET_READY: {
        NetSetReady sr;
        if (g_lan.phase == NET_PHASE_LOBBY && NetDecodeSetReady(payload, payloadLen, &sr)) {
            if (!CoopSessionSetReady(pid, sr.ready ? 1 : 0, sr.expectedConfigVersion)) {
                /* Stale configVersion rejected; push fresh roster so client sees new rules. */
                HostBroadcastRoster();
            } else {
                if (!sr.ready) {
                    HostAbortCountdown("Teammate unreadied: countdown canceled.",
                                       "队友取消准备，倒计时已中止。");
                }
                HostBroadcastRoster();
            }
        }
        break;
    }

    case NET_MSG_MAP_VERIFY: {
        NetMapVerify mv;
        if (NetDecodeMapVerify(payload, payloadLen, &mv) &&
            mv.matchId == w->matchId && mv.floor == g_lan.pendingFloorSync.floor) {
            HostMapReply decision=HostCheckMap(&mv,&g_lan.pendingFloorSync,
                g_lan.publicLayout.len,g_lan.peers[pid].layoutSent);
            int match=decision==HOST_ACCEPT;
            if(decision==HOST_SEND_LAYOUT){
                g_lan.peers[pid].layoutSent=1;
                NetReliableSend(&g_lan.reliable,&g_lan.gameSock,from,NET_MSG_PUBLIC_LAYOUT,g_lan.publicLayout.bytes,g_lan.publicLayout.len,nowMs);
                break;
            }
            g_lan.peers[pid].mapVerified = 1;
            g_lan.peers[pid].mapVerifyOk = match;
            if (g_lan.peers[pid].awaitingResumeMap) {
                g_lan.peers[pid].awaitingResumeMap = 0;
                NetMatchControl ctrl = {0};
                ctrl.matchId = mv.matchId; ctrl.floor = mv.floor;
                ctrl.reason = match ? 0 : NET_REJECT_MAP_MISMATCH;
                uint8_t bytes[64];
                size_t n = NetEncodeMatchControl(bytes, sizeof(bytes), &ctrl);
                if (n) NetReliableSend(&g_lan.reliable, &g_lan.gameSock, from, match ? NET_MSG_MATCH_BEGIN : NET_MSG_MATCH_ABORT, bytes, n, nowMs);
                if (!match) {
                    w->players[pid].seat = COOP_SEAT_DISCONNECTED;
                    w->players[pid].disconnectTimer = COOP_DISCONNECT_GRACE_S;
                }
            } else HostCheckVerifyComplete();
        }
        break;
    }

    case NET_MSG_ACTION_BATCH:
        if (g_lan.phase == NET_PHASE_IN_MATCH &&
            !g_lan.peers[pid].awaitingResumeMap && w->players[pid].seat == COOP_SEAT_CONNECTED)
            NetActionReceive(&g_lan.peers[pid].actions,payload,payloadLen);
        break;
    case NET_MSG_INPUT_BATCH: {
        NetInputBatch batch;
        if (g_lan.phase == NET_PHASE_IN_MATCH && w->players[pid].seat==COOP_SEAT_CONNECTED && !g_lan.peers[pid].awaitingResumeMap && NetDecodeInputBatch(payload, payloadLen, &batch)) {
            for (uint8_t i = 0; i < batch.count; i++) {
                if ((int32_t)(batch.frames[i].seq - g_lan.peers[pid].lastInputSeq) > 0) {
                    g_lan.peers[pid].lastInputSeq = batch.frames[i].seq;
                    g_lan.peers[pid].lastInputMs = nowMs;
                    g_lan.peers[pid].latestInput = batch.frames[i];
                }
            }
        }
        break;
    }

    case NET_MSG_COOP_PING: {
        NetCoopPingPacket pg;
        if (g_lan.phase == NET_PHASE_IN_MATCH && NetDecodeCoopPing(payload, payloadLen, &pg)) {
            if (CoopWorld()->players[pid].seat!=COOP_SEAT_CONNECTED || pg.region!=CoopWorld()->players[pid].region) break;
            pg.senderPid = (int8_t)pid;
            CoopPingReceive(pid, (CoopPingKind)pg.kind, (CoopRegion)pg.region, pg.x, pg.y);
            uint8_t out[64];
            size_t n = NetEncodeCoopPing(out, sizeof(out), &pg);
            if (n > 0) HostBroadcastReliable(NET_MSG_COOP_PING, out, n, pid);
        }
        break;
    }

    case NET_MSG_VOICE_FRAME: {
        NetVoiceFramePacket vf;
        if (NetDecodeVoiceFrame(payload, payloadLen, &vf)) {
            vf.senderPid = (int8_t)pid;
            if (g_lan.phase!=NET_PHASE_IN_MATCH || !vf.len) break;
            CoopVoiceAuthoritativeEvent(pid,vf.rmsLevel,CoopVoiceGetState()->voiceAttractsMonsters);
            if (!g_lan.headlessDedicated) {
                CoopVoiceReceiveFrame(pid, vf.rmsLevel, vf.data, vf.len);
            }
            uint8_t out[256];
            size_t n = NetEncodeVoiceFrame(out, sizeof(out), &vf);
            unsigned audience=CoopVoiceAudience(CoopWorld(),pid);
            if (n > 0) {
                for (int j = 0; j < COOP_MAX_PLAYERS; j++) {
                    if (!(audience&(1u<<j))||j == pid || !g_lan.peers[j].occupied || g_lan.peers[j].isLocal) continue;
                    if (w->players[j].seat == COOP_SEAT_CONNECTED) {
                        NetSendUnreliable(&g_lan.gameSock, &g_lan.peers[j].ep, NET_MSG_VOICE_FRAME, 0u, 0u, out, n);
                    }
                }
            }
        }
        break;
    }
    default: break;
    }
}

static void ClientApplySnapshot(const NetWorldSnapshot *snap) {
    if ((int32_t)(snap->tickCount - g_lan.lastSnapTick) <= 0 && g_lan.lastSnapTick != 0u) return;
    g_lan.lastSnapTick = snap->tickCount;

    CoopWorldState *w = CoopWorld();
    w->matchId = snap->matchId;
    w->tickCount = snap->tickCount;
    CoopVoiceSetRuleAttractsMonsters(snap->voiceAttractsMonsters);
    for (int i=0;i<COOP_MAX_PLAYERS;i++)
        CoopRememberPose(i,snap->visualPose[i],snap->matchId,snap->floor,snap->tickCount);
    w->floor = snap->floor;
    w->roster.mode = (CoopMode)snap->mode;
    w->roster.tier = (CoopTier)snap->tier;
    w->pressureFixed1000 = snap->pressureFixed1000;
    w->teamLoadFixed1000 = snap->teamLoadFixed1000;
    w->doorOpen = snap->doorOpen;
    w->doorTempLockT = snap->doorTempLockT;
    w->doorSealHoldT = snap->doorSealHoldT;
    w->doorSealed = snap->doorSealed;
    w->sharedFusesHeld = snap->sharedFusesHeld;
    w->sharedFusesNeeded = snap->sharedFusesNeeded;
    w->sharedBreakerOpen = snap->sharedBreakerOpen;
    w->sharedGoldPoolTotal = snap->sharedGoldPoolTotal;
    w->floorPhase = (CoopFloorTransitionPhase)snap->floorPhase;
    w->emergency.alarmActive = snap->emergencyAlarm;
    w->emergency.duoGraceTimer = snap->duoGraceTimer;
    w->stagingTimer = snap->stagingTimer;
    w->recall.active = (snap->recallTargetPid >= 0);
    w->recall.targetPid = snap->recallTargetPid;
    w->recall.totalCost = snap->recallTotalCost;
    w->recall.pledge[0] = snap->recallFunded;
    for (int k = 1; k < COOP_MAX_PLAYERS; k++) w->recall.pledge[k] = 0;

    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        CoopPlayerState *p = &w->players[i];
        const NetSnapPlayer *sp = &snap->players[i];
        NetApplySeatPose(p,sp,i==g_lan.localPid);
        p->active = sp->active;
        p->seat = (CoopSeatState)sp->seat;
        p->life = (CoopLifeState)sp->life;
        p->region = (CoopRegion)sp->region;
        p->role = sp->role;
        p->flashlightOn = sp->flashlightOn;
        p->hiddenIn = sp->hiddenIn;
        p->cabinBoothSlot = sp->cabinBoothSlot;
        p->downCount = sp->downCount;
        p->floorVote = sp->floorVote;
        p->dragTargetId = sp->dragTargetId;
        p->bleedoutTimer = sp->bleedoutTimer;
        p->reviveProgress = sp->reviveProgress;
        /* Smooth reconciliation for local player, direct interpolation for remote peers. */
        p->sanity = sp->sanity;
        p->battery = sp->battery;
        p->stamina = sp->stamina;
        p->carryGold = sp->carryGold;
        p->bankGold = sp->bankGold;
        p->selectedItem = sp->selectedItem;
        p->disconnectTimer = sp->disconnectTimer;
    }
    for (int i = 0; i < MON_HUNTER_MAX; i++) {
        const NetSnapHunter *sh = &snap->hunters[i];
        monHunters[i].active = sh->active;
        monHunters[i].x = sh->x;
        monHunters[i].y = sh->y;
        w->hunters[i].chasing = sh->chasing;
        w->hunters[i].targetPlayerId = sh->targetPid;
        w->hunters[i].lastRegion=(CoopRegion)(sh->lastRegion&0x7fu);
        if(sh->active && (sh->lastRegion&0x80u))w->hunterCabinMask|=1u<<i;
        else w->hunterCabinMask&=~(1u<<i);
    }
    w->localView.localPlayerId = g_lan.localPid;
    CoopSyncLocalViewToEngine();
}

static void ClientHandleFloorSync(const NetFloorSync *fs, int isAdvance, uint32_t nowMs) {
    CoopWorldState *w = CoopWorld();
    NetMapVerify mv;
    memset(&mv, 0, sizeof(mv));
    mv.matchId = fs->matchId;
    mv.floor = fs->floor;
    mv.contentVer = NetContentVersionHash();

    int ok = (fs->contentVer == mv.contentVer);
    if (ok) {
        /* Fresh/reconnecting clients may join an already advanced floor.
         * Boot the renderer from a real run, then generate the described floor. */
        if (!w->active || w->matchId != fs->matchId) {
            ok = CoopSimStartMatch((CoopMode)fs->mode, (CoopTier)fs->tier,
                                   g_lan.roster.maxPlayers, fs->expeditionSeed);
            if (ok && fs->floor != 1) ok = CoopSimSetupFloor(fs->floor, fs->seed);
        } else {
            ok = CoopSimSetupFloor(fs->floor, fs->floor == 1 ? fs->seed ^ 0x101u : fs->seed);
        }
        if (ok) {
            w->matchId = fs->matchId;
            w->localView.localPlayerId = g_lan.localPid;
        }
    }
    if (ok) {
        NetComputeCurrentFloorDigest(&mv.digest);
        ok = NetFloorDigestEqual(&mv.digest, &fs->digest);
    }
    if (ok) {
        g_lan.lastVisibleTick = g_lan.lastSnapTick = 0;
        NetInterpInit(&g_lan.interpBuf);
    }
    g_lan.clientLayout=*fs;g_lan.needLayout=!ok && fs->contentVer==mv.contentVer;
    mv.ok = (uint8_t)(ok ? 1 : 0);

    uint8_t out[128];
    size_t n = NetEncodeMapVerify(out, sizeof(out), &mv);
    if (n > 0) {
        NetReliableSend(&g_lan.reliable, &g_lan.gameSock, &g_lan.hostEp,
                        NET_MSG_MAP_VERIFY, out, n, nowMs);
    }

    if (!isAdvance) {
        g_lan.phase = NET_PHASE_VERIFYING;
        SetStatus(!ok,
                  ok ? "Map digest verified, waiting for squad..." : "Map digest mismatch with host!",
                  ok ? "本地地图校验一致，等待全队确认..." : "本地地图摘要与房主不一致！");
    } else if (ok) {
        SetStatus(0,
                  fs->isEndlessNode ? "Entered Endless 5-floor node." : "Advanced to next floor.",
                  fs->isEndlessNode ? "已同步进入无尽 5 层节点。" : "已同步切入下一层。");
    }
}

static int pendingGuestWallet;
static CoopLanProfile guestBalance;
static void FlushGuestWallet(void){
    if(!pendingGuestWallet)return;
    if(!CoopLanSaveWriteProfile(&guestBalance)){PendingBalance();return;}
    g_lan.profile=guestBalance;
    pendingGuestWallet=0;
    if(strstr(NetLanStatusText(0),"pending"))NetLanClearStatus();
}
static void ApplyGuestRoster(const NetPacketHeader *hdr,const uint8_t *payload,size_t payloadLen){
        NetRosterSync rs;
        if (!NetDecodeRosterSync(payload, payloadLen, &rs)) return;
        if(g_lan.lastRosterSeq && (int32_t)(hdr->seq-g_lan.lastRosterSeq)<=0)return;
        g_lan.lastRosterSeq=hdr->seq;
        g_lan.roster = rs;
        snprintf(g_lan.roomName, sizeof(g_lan.roomName), "%s", rs.roomName);
        if (g_lan.profile.resume.hasResume) {
            snprintf(g_lan.profile.resume.roomName, sizeof(g_lan.profile.resume.roomName), "%s", rs.roomName);
        }
        CoopWorldState *w = CoopWorld();
        w->roster.configVersion = rs.configVersion;
        w->roster.hostPlayerId = rs.hostPid;
        w->roster.mode = (CoopMode)rs.mode;
        w->roster.tier = (CoopTier)rs.tier;
        w->roster.maxPlayers = rs.maxPlayers;
        w->roster.countdownActive = rs.countdownActive;
        w->roster.countdownSec = rs.countdownSec;
        w->pressureFixed1000 = rs.pressureFixed1000;
        w->teamLoadFixed1000 = rs.teamLoadFixed1000;
        for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
            CoopPlayerState *p = &w->players[i];
            const NetRosterSeat *s = &rs.seats[i];
            p->active = s->active;
            p->seat = (CoopSeatState)s->seat;
            p->role = s->role;
            p->principalIndex = s->principalIndex;
            p->ready = s->ready;
            p->life = (CoopLifeState)s->life;
            p->bankGold = s->bankGold;
            p->principalGold = s->principalGold;
            p->disconnectTimer = s->disconnectRemainS;
            snprintf(p->name, sizeof(p->name), "%s", s->name);
        }
        if (g_lan.localPid >= 0 && g_lan.localPid < COOP_MAX_PLAYERS) {
            if(rs.seats[g_lan.localPid].active && (pendingGuestWallet || g_lan.profile.bankGold!=rs.seats[g_lan.localPid].bankGold)){
                guestBalance=g_lan.profile;
                guestBalance.bankGold=rs.seats[g_lan.localPid].bankGold;
                pendingGuestWallet=1;FlushGuestWallet();
            }
        }
        uiDirty = 1;
        
}

static void ClientHandlePacket(const NetEndpoint *from, const NetPacketHeader *hdr,
                               const uint8_t *payload, size_t payloadLen, uint32_t nowMs) {
    if (!NetEndpointEqual(from, &g_lan.hostEp)) return;
    g_lan.hostLastRecvMs = nowMs;
    if(g_lan.profile.resume.hasResume==1){
        uint32_t now=(uint32_t)time(NULL),last=g_lan.profile.resume.savedUnixSec;
        if(now>last && now-last>=20u){
            g_lan.profile.resume.savedUnixSec=now;CoopLanSaveWriteProfile(&g_lan.profile);
        }
    }

    if (hdr->flags & NET_FLAG_RELIABLE) {
        NetSendAckPacket(&g_lan.gameSock, from, hdr->seq);
    }
    if (hdr->type == NET_MSG_ACK) {
        NetReliableAck(&g_lan.reliable, from, hdr->ack);
        return;
    }
    if (hdr->type == NET_MSG_PONG && payloadLen >= 4) {
        uint32_t sentMs = (uint32_t)payload[0] | ((uint32_t)payload[1] << 8)
                        | ((uint32_t)payload[2] << 16) | ((uint32_t)payload[3] << 24);
        uint32_t rtt = nowMs - sentMs;
        if (rtt < 5000u) g_lan.lastRttMs = (int)rtt;
        return;
    }

    if ((hdr->flags & NET_FLAG_RELIABLE) && !NetRecvWindowAccept(&g_lan.hostRecvWin, hdr->seq)) {
        return;
    }

    switch (hdr->type) {
    case NET_MSG_JOIN_ACK: {
        NetJoinAck ack;
        if (!NetDecodeJoinAck(payload, payloadLen, &ack)) return;
        g_lan.localPid = ack.assignedPid;
        g_lan.phase = ack.resumedMatch ? NET_PHASE_VERIFYING : NET_PHASE_LOBBY;
        NetInterpInit(&g_lan.interpBuf);
        memset(&g_lan.fieldCursor,0,sizeof g_lan.fieldCursor);
        CoopWorld()->localView.localPlayerId = g_lan.localPid;
        /* Persist reconnect ticket for 120s seat recovery. */
        g_lan.profile.resume.hasResume = 1;
        NetEndpointFormat(&g_lan.hostEp, g_lan.profile.resume.hostAddr,
                          sizeof(g_lan.profile.resume.hostAddr));
        g_lan.profile.resume.pid = ack.assignedPid;
        g_lan.profile.resume.matchId = ack.matchId;
        g_lan.profile.resume.tokenLo = ack.reconnectTokenLo;
        g_lan.profile.resume.tokenHi = ack.reconnectTokenHi;
        g_lan.profile.resume.savedUnixSec = (uint32_t)time(NULL);
        CoopLanSaveWriteProfile(&g_lan.profile);
        SetStatus(0,
                  ack.resumedMatch ? "Reconnected to LAN match." : "Joined LAN lobby.",
                  ack.resumedMatch ? "已成功重连回局域网对局。" : "已加入局域网准备室。");
        break;
    }

    case NET_MSG_JOIN_REJECT: {
        NetJoinReject rej;
        if (!NetDecodeJoinReject(payload, payloadLen, &rej)) return;
        NetSocketClose(&g_lan.gameSock);
        CoopImmersionSetTxHooks(NULL,NULL);
        g_lan.role = NET_ROLE_NONE;
        g_lan.phase = NET_PHASE_IDLE;
        switch ((NetRejectReason)rej.reason) {
        case NET_REJECT_VERSION:
            SetStatus(1, "Version mismatch: cannot join this host.", "游戏协议或内容版本不一致，已拒绝加入。");
            break;
        case NET_REJECT_PASSWORD:
            SetStatus(1, "Wrong room password.", "房间密码错误。");
            break;
        case NET_REJECT_FULL:
            SetStatus(1, "Room is full.", "房间人数已满。");
            break;
        case NET_REJECT_IN_PROGRESS:
            SetStatus(1, "Match already in progress.", "该房间对局已开始。");
            break;
        case NET_REJECT_NO_SEAT:
            CoopLanSaveClearResume(&g_lan.profile);
            SetStatus(1, "Reconnect seat expired (120s) or closed.", "重连席位已过期（超过120秒）或房间已关闭。");
            break;
        default:
            SetStatus(1, "Connection rejected by host.", "房主拒绝了连接请求。");
            break;
        }
        break;
    }

    case NET_MSG_ROSTER_SYNC:ApplyGuestRoster(hdr,payload,payloadLen);break;
    case NET_MSG_FLOOR_SYNC: {
        NetFloorSync fs;
        if (NetDecodeFloorSync(payload, payloadLen, &fs)) {
            ClientHandleFloorSync(&fs, 0, nowMs);
        }
        break;
    }

    case NET_MSG_FLOOR_ADVANCE: {
        NetFloorSync fs;
        if (NetDecodeFloorSync(payload, payloadLen, &fs)) {
            ClientHandleFloorSync(&fs, 1, nowMs);
        }
        break;
    }

    case NET_MSG_MATCH_BEGIN: {
        NetMatchControl mc;
        if (!NetDecodeMatchControl(payload, payloadLen, &mc)) return;
        g_lan.phase = NET_PHASE_IN_MATCH;
        memset(&g_lan.actionTx,0,sizeof g_lan.actionTx);
        CoopImmersionSetTxHooks(LanSendPingHook,LanSendVoiceHook);
        g_lan.lastSnapTick = 0u;
        g_lan.inputSeq = 0u;
        g_lan.inputHistCount = 0;
        /* Wallet updates come only from the authoritative roster, never a duplicate debit. */
        CoopWorld()->active = 1;
        CoopWorld()->localView.localPlayerId = g_lan.localPid;
        CoopSyncLocalViewToEngine();
        currentState = STATE_PLAYING;
        ForceCursor(0);
        firstMouseMove = 1;
        uiDirty = 1;
        SetStatus(0, "Match started.", "对局开始。");
        break;
    }

    case NET_MSG_MATCH_ABORT: {
        NetMatchControl mc;
        if (!NetDecodeMatchControl(payload, payloadLen, &mc)) return;
        CoopWorld()->active = 0;
        g_lan.phase = NET_PHASE_LOBBY;
        currentState = STATE_MULTIPLAYER;
        ForceCursor(1);
        uiDirty = 1;
        if (mc.reason == NET_REJECT_MAP_MISMATCH) {
            SetStatus(1, "Map digest verification failed: returned to lobby.",
                      "地图校验失败：已退回准备室且未扣款。");
        } else {
            SetStatus(0, "Returned to LAN lobby.", "已返回局域网准备室。");
        }
        break;
    }

    case NET_MSG_ACTION_ACK:
        if (g_lan.phase == NET_PHASE_IN_MATCH)
            NetActionAck(&g_lan.actionTx,CoopWorld()->matchId,(uint32_t)CoopWorld()->floor,payload,payloadLen);
        break;
    case NET_MSG_PUBLIC_LAYOUT: {
        if(!g_lan.needLayout)break;
        NetMapVerify result;int accepted=NetApplyPublicLayout(payload,payloadLen,&g_lan.clientLayout,&result);
        if(!accepted)break; /* delayed other floor/room: no disruption */
        g_lan.needLayout=0;
        if(accepted>0){g_lan.lastVisibleTick=g_lan.lastSnapTick=0;NetInterpInit(&g_lan.interpBuf);}
        uint8_t bytes[48];size_t n=NetEncodeMapVerify(bytes,sizeof bytes,&result);
        if(n)NetReliableSend(&g_lan.reliable,&g_lan.gameSock,&g_lan.hostEp,NET_MSG_MAP_VERIFY,bytes,n,nowMs);
        break;
    }
    case NET_MSG_VISIBLE_ACTORS:
        if (g_lan.phase == NET_PHASE_IN_MATCH)
            NetReadVisibleActors(payload, payloadLen, CoopWorld(), &g_lan.lastVisibleTick);
        break;
    case NET_MSG_FIELD_STATE:
        if(g_lan.phase==NET_PHASE_IN_MATCH) NetReceiveFieldState(payload,payloadLen,g_lan.localPid,&g_lan.fieldCursor);
        break;

    case NET_MSG_WORLD_SNAPSHOT: {
        NetWorldSnapshot snap;
        if (g_lan.phase == NET_PHASE_IN_MATCH && NetDecodeWorldSnapshot(payload, payloadLen, &snap)) {
            if (snap.matchId != CoopWorld()->matchId || snap.floor != CoopWorld()->floor ||
                (g_lan.lastSnapTick && (int32_t)(snap.tickCount - g_lan.lastSnapTick) <= 0)) break;
            ClientApplySnapshot(&snap);
            NetInterpPush(&g_lan.interpBuf, (double)nowMs / 1000.0, &snap, g_lan.lastRttMs);
        }
        break;
    }

    case NET_MSG_COOP_PING: {
        NetCoopPingPacket pg;
        if (g_lan.phase == NET_PHASE_IN_MATCH && NetDecodeCoopPing(payload, payloadLen, &pg)) {
            CoopPingReceive(pg.senderPid, (CoopPingKind)pg.kind, (CoopRegion)pg.region, pg.x, pg.y);
        }
        break;
    }

    case NET_MSG_VOICE_FRAME: {
        NetVoiceFramePacket vf;
        if (NetDecodeVoiceFrame(payload, payloadLen, &vf)) {
            CoopVoiceReceiveFrame(vf.senderPid, vf.rmsLevel, vf.data, vf.len);
        }
        break;
    }

    case NET_MSG_LEAVE:
        if(payloadLen==1 && payload[0]==1 && g_lan.profile.resume.hasResume){
            g_lan.profile.resume.hasResume=2; /* Explicit durable invitation from original host. */
            CoopLanSaveWriteProfile(&g_lan.profile);
        }else CoopLanSaveClearResume(&g_lan.profile);
        NetSocketClose(&g_lan.gameSock);
        CoopWorld()->active = 0;
        CoopImmersionSetTxHooks(NULL,NULL);
        g_lan.role = NET_ROLE_NONE;
        g_lan.phase = NET_PHASE_IDLE;
        currentState = STATE_MULTIPLAYER;
        ForceCursor(1);
        SetStatus(1, "Host closed the room. A saved host campaign can be resumed by its original host.",
                  "房主已关闭房间。如有保存的房主存档，可由原房主续开。");
        break;

    default: break;
    }
}

static void RecordDiscoveredRoom(const NetEndpoint *from, const NetDiscoverResp *resp, uint32_t nowMs) {
    NetEndpoint gameEp = *from;
    gameEp.port = resp->gamePort ? resp->gamePort : (uint16_t)NET_LAN_GAME_PORT;

    int slot = -1;
    for (int i = 0; i < g_lan.roomCount; i++) {
        if (NetEndpointEqual(&g_lan.rooms[i].endpoint, &gameEp)) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        if (g_lan.roomCount >= NET_LAN_MAX_ROOMS) return;
        slot = g_lan.roomCount++;
    }
    NetLanDiscoveredRoom *r = &g_lan.rooms[slot];
    memset(r, 0, sizeof(*r));
    r->valid = 1;
    r->endpoint = gameEp;
    NetEndpointFormat(&gameEp, r->addrText, sizeof(r->addrText));
    snprintf(r->roomName, sizeof(r->roomName), "%s", resp->roomName[0] ? resp->roomName : "LAN ROOM");
    snprintf(r->hostName, sizeof(r->hostName), "%s", resp->hostName[0] ? resp->hostName : "HOST");
    r->protoVer = resp->protoVer;
    r->contentVer = resp->contentVer;
    r->versionMatch = (resp->protoVer == CANITY_NET_PROTO_VER && resp->contentVer == NetContentVersionHash());
    r->mode = (resp->mode == COOP_MODE_ENDLESS) ? COOP_MODE_ENDLESS : COOP_MODE_NORMAL;
    r->tier = (resp->tier < COOP_TIER_COUNT) ? (CoopTier)resp->tier : COOP_TIER_1;
    r->playerCount = resp->playerCount;
    r->maxPlayers = resp->maxPlayers ? resp->maxPlayers : 4;
    r->hasPassword = resp->hasPassword ? 1 : 0;
    r->inMatch = resp->inMatch ? 1 : 0;
    uint32_t rtt = nowMs - resp->echoTimeMs;
    r->pingMs = (rtt < 5000u) ? (int)rtt : 1;
    if (r->pingMs < 1) r->pingMs = 1;
    r->lastSeenMs = nowMs;
    uiDirty = 1;
}

static void PollDiscoverSocket(uint32_t nowMs) {
    if (!g_lan.discoverSock.valid) return;
    uint8_t buf[NET_MAX_PACKET_SIZE];
    NetEndpoint from;
    for (int iter = 0; iter < 32; iter++) {
        int n = NetSocketRecv(&g_lan.discoverSock, buf, sizeof(buf), &from);
        if (n <= 0) break;
        NetPacketHeader hdr;
        if (!NetDecodeHeader(buf, (size_t)n, &hdr)) continue;
        const uint8_t *payload = buf + NET_HEADER_SIZE;
        if (hdr.type == NET_MSG_DISCOVER_REQ && g_lan.role == NET_ROLE_HOST) {
            HostHandleDiscoverReq(&from, payload, hdr.payloadLen);
        } else if (hdr.type == NET_MSG_DISCOVER_RESP && g_lan.role == NET_ROLE_NONE) {
            NetDiscoverResp resp;
            if (NetDecodeDiscoverResp(payload, hdr.payloadLen, &resp)) {
                RecordDiscoveredRoom(&from, &resp, nowMs);
            }
        }
    }
    /* Expire stale rooms. */
    if (g_lan.role == NET_ROLE_NONE) {
        int write = 0;
        for (int i = 0; i < g_lan.roomCount; i++) {
            if ((uint32_t)(nowMs - g_lan.rooms[i].lastSeenMs) <= NET_LAN_ROOM_TTL_MS) {
                if (write != i) g_lan.rooms[write] = g_lan.rooms[i];
                write++;
            }
        }
        if (write != g_lan.roomCount) {
            g_lan.roomCount = write;
            uiDirty = 1;
        }
    }
}

static int friendMode;
int FriendMode(void){return friendMode;}
void FriendProfile(int on){
    if(friendMode==on || g_lan.role!=NET_ROLE_NONE)return;
    FlushGuestWallet();
    if(pendingGuestWallet)return;
    char name[sizeof g_lan.profile.playerName];
    memcpy(name,g_lan.profile.playerName,sizeof name);
    friendMode=on;
    g_lan.hasEntry=0;
    CoopLanSaveLoadProfile(&g_lan.profile);
    LoadHostRecovery();
    if(on){
        memcpy(g_lan.profile.playerName,name,sizeof name);
        /* Preserve the original seat ticket across a host restart. */
    }
}
static int OpenPeer(void){
    memset(&g_lan.gameSock,0,sizeof g_lan.gameSock);
    g_lan.gameSock.handle=PEER_SOCKET;g_lan.gameSock.valid=1;
    return 1;
}

void NetLanInit(void) {
    if (g_lan.initialized) return;
    memset(&g_lan, 0, sizeof(g_lan));
    NetTransportInit();
    CoopLanSaveLoadProfile(&g_lan.profile);
    LoadHostRecovery();
    g_lan.localPid = -1;
    g_lan.nextMatchId = 100u;
    g_lan.initialized = 1;
}

void NetLanShutdown(void) {
    if (!g_lan.initialized) return;
    NetLanLeaveRoom(1);
    NetLanDiscoverStop();
    NetTransportShutdown();
    g_lan.initialized = 0;
}

void NetLanDiscoverStart(void) {
    if (!g_lan.initialized) NetLanInit();
    if (g_lan.role != NET_ROLE_NONE) return;
    if (!g_lan.discoverSock.valid) {
        NetSocketOpen(&g_lan.discoverSock, 0, 1, 1);
    }
    g_lan.discoverOpen = 1;
    NetLanDiscoverRefresh();
}

void NetLanDiscoverStop(void) {
    if (g_lan.role == NET_ROLE_NONE && g_lan.discoverSock.valid) {
        NetSocketClose(&g_lan.discoverSock);
    }
    g_lan.discoverOpen = 0;
}

void NetLanDiscoverRefresh(void) {
    if (!g_lan.initialized) NetLanInit();
    if (g_lan.role != NET_ROLE_NONE) return;
    if (!g_lan.discoverSock.valid) {
        if (!NetSocketOpen(&g_lan.discoverSock, 0, 1, 1)) return;
    }
    g_lan.roomCount = 0;
    g_lan.probeNonce++;
    uint32_t now = NetNowMs();
    g_lan.lastProbeMs = now;

    NetDiscoverReq req;
    req.probeNonce = g_lan.probeNonce;
    req.clientTimeMs = now;
    req.contentVer = NetContentVersionHash();
    uint8_t payload[32];
    size_t n = NetEncodeDiscoverReq(payload, sizeof(payload), &req);
    if (n == 0) return;

    NetEndpoint bcast = NetEndpointBroadcast(NET_LAN_DISCOVER_PORT);
    NetSendUnreliable(&g_lan.discoverSock, &bcast, NET_MSG_DISCOVER_REQ, g_lan.probeNonce, 0u, payload, n);

    NetEndpoint local = { 0x7F000001u, (uint16_t)NET_LAN_DISCOVER_PORT };
    NetSendUnreliable(&g_lan.discoverSock, &local, NET_MSG_DISCOVER_REQ, g_lan.probeNonce, 0u, payload, n);

    /* Also probe default game port directly on localhost for same-machine testing. */
    NetEndpoint localGame = { 0x7F000001u, (uint16_t)NET_LAN_GAME_PORT };
    NetSendUnreliable(&g_lan.discoverSock, &localGame, NET_MSG_DISCOVER_REQ, g_lan.probeNonce, 0u, payload, n);
    uiDirty = 1;
}

int NetLanRoomCount(void) { return g_lan.roomCount; }

const NetLanDiscoveredRoom *NetLanRoomAt(int index) {
    if (index < 0 || index >= g_lan.roomCount) return NULL;
    return &g_lan.rooms[index];
}

static void LanSendPingHook(CoopPingKind kind, CoopRegion region, float x, float y) {
    if (g_lan.role == NET_ROLE_NONE || !g_lan.gameSock.valid) return;
    NetCoopPingPacket pg;
    pg.senderPid = (int8_t)g_lan.localPid;
    pg.kind = (uint8_t)kind;
    pg.region = (uint8_t)region;
    pg.x = x; pg.y = y;
    uint8_t out[64];
    size_t n = NetEncodeCoopPing(out, sizeof(out), &pg);
    if (n == 0) return;
    if (g_lan.role == NET_ROLE_HOST) HostBroadcastReliable(NET_MSG_COOP_PING, out, n, g_lan.localPid);
    else NetReliableSend(&g_lan.reliable, &g_lan.gameSock, &g_lan.hostEp, NET_MSG_COOP_PING, out, n, NetNowMs());
}

static void LanSendVoiceHook(uint8_t rmsLevel, const uint8_t *ulaw160, size_t len) {
    if (g_lan.role == NET_ROLE_NONE || !g_lan.gameSock.valid || !ulaw160 || len == 0) return;
    NetVoiceFramePacket vf;
    vf.senderPid = (int8_t)g_lan.localPid;
    vf.rmsLevel = rmsLevel;
    vf.len = (uint16_t)(len > 160u ? 160u : len);
    memcpy(vf.data, ulaw160, vf.len);
    uint8_t out[256];
    size_t n = NetEncodeVoiceFrame(out, sizeof(out), &vf);
    if (n == 0) return;
    if (g_lan.role == NET_ROLE_HOST) {
        CoopVoiceAuthoritativeEvent(g_lan.localPid,rmsLevel,CoopVoiceGetState()->voiceAttractsMonsters);
        unsigned audience=CoopVoiceAudience(CoopWorld(),g_lan.localPid);
        for (int j = 0; j < COOP_MAX_PLAYERS; j++) {
            if (!(audience&(1u<<j))||!g_lan.peers[j].occupied || g_lan.peers[j].isLocal) continue;
            if (CoopWorld()->players[j].seat == COOP_SEAT_CONNECTED) {
                NetSendUnreliable(&g_lan.gameSock, &g_lan.peers[j].ep, NET_MSG_VOICE_FRAME, 0u, 0u, out, n);
            }
        }
    } else {
        NetSendUnreliable(&g_lan.gameSock, &g_lan.hostEp, NET_MSG_VOICE_FRAME, 0u, 0u, out, n);
    }
}

int NetLanHostStart(const char *roomName, const char *password,
                    CoopMode mode, CoopTier tier, int maxPlayers,
                    uint16_t preferredPort, int headlessDedicated) {
    if (!g_lan.initialized) NetLanInit();
    if(pendingGuestWallet||storageBlocked)return PendingBalance();
    NetLanLeaveRoom(0);
    NetLanDiscoverStop();

    if (maxPlayers < 2) maxPlayers = 2;
    if (maxPlayers > COOP_MAX_PLAYERS) maxPlayers = COOP_MAX_PLAYERS;
    if (tier < COOP_TIER_1 || tier >= COOP_TIER_COUNT) tier = COOP_TIER_1;

    uint16_t port = preferredPort ? preferredPort : (uint16_t)NET_LAN_GAME_PORT;
    int opened = friendMode && OpenPeer();
    for (uint16_t attempt = 0; !opened &&  attempt < 16 && (unsigned)port+attempt<=65535; attempt++) {
        if (NetSocketOpen(&g_lan.gameSock, (uint16_t)(port + attempt), 1, 0)) {
            opened = 1;
            break;
        }
    }
    if (!opened) {
        SetStatus(1, "Failed to bind LAN UDP game port.", "无法绑定局域网游戏端口。");
        return 0;
    }
    g_lan.hasEntry=0;g_lan.restoredRosterOnly=0;
    /* Best-effort broadcast listener on 26260 (SO_REUSEADDR allows multi-instance on same LAN). */
    if(!friendMode)NetSocketOpen(&g_lan.discoverSock, NET_LAN_DISCOVER_PORT, 1, 1);

    NetReliableInit(&g_lan.reliable);
    memset(g_lan.peers, 0, sizeof(g_lan.peers));
    snprintf(g_lan.roomName, sizeof(g_lan.roomName), "%s",
             (roomName && roomName[0]) ? roomName : "CANITY LAN");
    snprintf(g_lan.password, sizeof(g_lan.password), "%s", password ? password : "");

    unsigned int seed = (unsigned int)time(NULL) ^ (NetNowMs() * 2654435761u);
    if (!seed) seed = 0x260C02u;
    CoopSessionCreate(mode, tier, maxPlayers, seed);

    g_lan.role = NET_ROLE_HOST;
    g_lan.phase = NET_PHASE_LOBBY;
    g_lan.headlessDedicated = headlessDedicated ? 1 : 0;

    if (!headlessDedicated) {
        int pIdx = g_lan.profile.preferredPrincipal;
        ClampPrincipalForBank(g_lan.profile.bankGold, &pIdx);
        int pid = CoopSessionJoinSeat(0, g_lan.profile.playerName,
                                      g_lan.profile.preferredRole, pIdx);
        g_lan.localPid = pid;
        if (pid >= 0) {
            CoopWorld()->players[pid].bankGold = g_lan.profile.bankGold;
            CoopWorld()->localView.localPlayerId = pid;
            g_lan.peers[pid].occupied = 1;
            g_lan.peers[pid].isLocal = 1;
        }
    } else {
        g_lan.localPid = -1;
    }

    BuildRosterFromWorld();
    if (!headlessDedicated) CoopImmersionSetTxHooks(LanSendPingHook, LanSendVoiceHook);
    char ipBuf[32];
    if(friendMode){NetLanClearStatus();return 1;}
    NetGetLocalIpv4String(ipBuf, sizeof(ipBuf));
    char msgEn[128], msgZh[128];
    snprintf(msgEn, sizeof(msgEn), "Hosting LAN on %s:%u", ipBuf, (unsigned int)g_lan.gameSock.boundPort);
    snprintf(msgZh, sizeof(msgZh), "已建立局域网主机：%s:%u", ipBuf, (unsigned int)g_lan.gameSock.boundPort);
    SetStatus(0, msgEn, msgZh);
    return 1;
}

int NetLanJoin(const char *ipPortText, const char *password) {
    if (!g_lan.initialized) NetLanInit();
    NetEndpoint ep;
    if(pendingGuestWallet||storageBlocked)return PendingBalance();
    if(ipPortText && !strncmp(ipPortText,"CANITY-LAN/1/",13))ipPortText+=13;
    if (!ipPortText || !NetEndpointParse(ipPortText, NET_LAN_GAME_PORT, &ep)) {
        SetStatus(1, "Paste a LAN invite or enter an IPv4 address.", "请粘贴局域网邀请或填写 IPv4 地址。");
        return 0;
    }

    if(!strchr(ipPortText,':')){
        int found=-1;
        for(int i=0;i<g_lan.roomCount;i++){
            const NetLanDiscoveredRoom *room=&g_lan.rooms[i];
            if(!room->valid || room->endpoint.ipv4HostOrder!=ep.ipv4HostOrder)continue;
            if(found>=0){
                SetStatus(1,"Several rooms found. Pick one above.","同一地址有多个房间，请点选列表。");
                return 0;
            }
            found=i;
        }
        if(found>=0)ep=g_lan.rooms[found].endpoint;
    }
    NetLanLeaveRoom(0);
    NetLanDiscoverStop();

    if (!(friendMode?OpenPeer():NetSocketOpen(&g_lan.gameSock, 0, 0, 0))) {
        SetStatus(1, "Failed to open local UDP socket.", "无法打开本地网络端口。");
        return 0;
    }
    NetReliableInit(&g_lan.reliable);
    NetRecvWindowInit(&g_lan.hostRecvWin);g_lan.lastRosterSeq=0;

    g_lan.role = NET_ROLE_CLIENT;
    g_lan.phase = NET_PHASE_CONNECTING;
    g_lan.hostEp = ep;
    g_lan.hostLastRecvMs = NetNowMs();
    g_lan.connectTimer = 5.0f;
    g_lan.localPid = -1;
    g_lan.lastRttMs = 0;

    int pIdx = g_lan.profile.preferredPrincipal;
    ClampPrincipalForBank(g_lan.profile.bankGold, &pIdx);

    NetJoinReq req;
    memset(&req, 0, sizeof(req));
    req.protoVer = (uint16_t)CANITY_NET_PROTO_VER;
    req.contentVer = NetContentVersionHash();
    req.role = (uint8_t)g_lan.profile.preferredRole;
    req.principalIndex = (uint8_t)pIdx;
    req.hasLanBank=1;req.lanBank=g_lan.profile.bankGold;
    if(req.lanBank>NET_LAN_MAX_OPENING_BANK || req.lanBank<0){NetLanLeaveRoom(0);SetStatus(1,"LAN wallet outside supported range.","局域网账户余额超出支持的范围。");return 0;}
    snprintf(req.playerName, sizeof(req.playerName), "%s", g_lan.profile.playerName);
    snprintf(req.password, sizeof(req.password), "%s", password ? password : "");

    uint8_t payload[NET_MAX_PACKET_SIZE];
    size_t n = NetEncodeJoinReq(payload, sizeof(payload), &req);
    if (n > 0) {
        NetReliableSend(&g_lan.reliable, &g_lan.gameSock, &ep, NET_MSG_JOIN_REQ, payload, n, NetNowMs());
    }
    CoopImmersionSetTxHooks(LanSendPingHook, LanSendVoiceHook);
    SetStatus(0, "Connecting to LAN host...", "正在连接局域网房主...");
    return 1;
}

int NetLanCanRestoreHostFloor(void) {
    if(!g_lan.initialized)NetLanInit();
    return g_lan.role==NET_ROLE_NONE && g_lan.hasSavedEntry;
}
int NetLanRestoreHostFloor(void) {
    if(!NetLanCanRestoreHostFloor())return 0;
    CoopLanFloorSave cp;
    if(!CoopLanFloorRead(&cp)){
        g_lan.hasSavedEntry=0;
        SetStatus(1,"Cannot restore this host checkpoint with this build.","该存档与当前版本不匹配或已损坏。");return 0;
    }
    if(cp.world.players[0].bankGold!=g_lan.profile.bankGold){
        SetStatus(1,"Bank has changed since this floor; refusing an unsafe rollback.","银行余额已改变，不能安全回滚。");return 0;
    }
    if(!NetLanHostStart(cp.roomName,"",cp.world.roster.mode,cp.world.roster.tier,cp.world.roster.maxPlayers,cp.port,0))return 0;
    int ok=g_lan.gameSock.boundPort==cp.port && CoopSimStartMatch(cp.world.roster.mode,cp.world.roster.tier,
                                                                 cp.world.roster.maxPlayers,cp.world.seed);
    if(ok && cp.world.floor!=1)ok=CoopSimSetupFloor(cp.world.floor,cp.descriptor.seed);
    NetFloorDigest digest;
    if(ok){NetComputeCurrentFloorDigest(&digest);ok=NetFloorDigestEqual(&digest,&cp.descriptor.digest);}
    if(!ok){
        NetLanLeaveRoom(0);SetStatus(1,"Restore failed (port, map, or checkpoint); no new charge.","恢复失败：端口、地图或存档不匹配，未扣费。");return 0;
    }
    g_lan.restoredRosterOnly=1;g_lan.hasSavedEntry=1;g_lan.hasEntry=1;g_lan.paidNotified=0;g_lan.entry=cp;
    *CoopWorld()=cp.world;g_lan.pendingFloorSync=cp.descriptor;NetCapturePublicLayout(&g_lan.publicLayout,&cp.descriptor);g_lan.phase=NET_PHASE_IN_MATCH;
    g_lan.nextMatchId=cp.world.matchId;g_lan.snapAccum=g_lan.simAccum=0;
    for(int i=1;i<COOP_MAX_PLAYERS;i++){
        CoopPlayerState *p=&CoopWorld()->players[i];
        if(!p->active || (p->seat!=COOP_SEAT_CONNECTED && p->seat!=COOP_SEAT_DISCONNECTED))continue;
        g_lan.peers[i].occupied=1;
        g_lan.peers[i].tokenLo=cp.tokenLo[i];g_lan.peers[i].tokenHi=cp.tokenHi[i];
        if(p->seat==COOP_SEAT_CONNECTED)p->disconnectTimer=COOP_DISCONNECT_GRACE_S;
        p->seat=COOP_SEAT_DISCONNECTED;
    }
    BuildRosterFromWorld();CoopSyncLocalViewToEngine();
    currentState=STATE_PLAYING;ForceCursor(0);firstMouseMove=1;uiDirty=1;
    SetStatus(0,"Host floor restored. Original teammates can reconnect; no second debit.","已恢复楼层安全点。原队友可重连，不会重复扣款。");
    return 1;
}

int NetLanCanReconnect(void) {
    if (!g_lan.initialized) NetLanInit();
    if (g_lan.role != NET_ROLE_NONE) return 0;
    if (!g_lan.profile.resume.hasResume || !g_lan.profile.resume.hostAddr[0]) return 0;
    if(friendMode||g_lan.profile.resume.hasResume==2)return 1;
    uint32_t now=(uint32_t)time(NULL),last=g_lan.profile.resume.savedUnixSec;
    return last && now>=last && now-last<(uint32_t)COOP_DISCONNECT_GRACE_S;
}

int NetLanReconnect(void) {
    if (!NetLanCanReconnect()) {
        SetStatus(1, "No recoverable LAN seat.", "当前没有可恢复的局域网席位。");
        return 0;
    }
    NetEndpoint ep;
    if (!NetEndpointParse(g_lan.profile.resume.hostAddr, NET_LAN_GAME_PORT, &ep)) {
        CoopLanSaveClearResume(&g_lan.profile);
        SetStatus(1, "Saved reconnect address is invalid.", "已保存的重连地址无效。");
        return 0;
    }
    NetLanDiscoverStop();
    if (!(friendMode?OpenPeer():NetSocketOpen(&g_lan.gameSock, 0, 0, 0))) {
        SetStatus(1, "Failed to open local UDP socket.", "无法打开本地网络端口。");
        return 0;
    }
    NetReliableInit(&g_lan.reliable);
    NetRecvWindowInit(&g_lan.hostRecvWin);g_lan.lastRosterSeq=0;

    g_lan.role = NET_ROLE_CLIENT;
    g_lan.phase = NET_PHASE_CONNECTING;
    g_lan.hostEp = ep;
    g_lan.hostLastRecvMs = NetNowMs();
    g_lan.connectTimer = 5.0f;
    g_lan.localPid = g_lan.profile.resume.pid;

    NetReconnectReq req;
    req.pid = g_lan.profile.resume.pid;
    req.reconnectTokenLo = g_lan.profile.resume.tokenLo;
    req.reconnectTokenHi = g_lan.profile.resume.tokenHi;
    if(friendMode){
        uint64_t ticket=PeerTicket(req.reconnectTokenLo,req.reconnectTokenHi,0);
        req.reconnectTokenLo=(uint32_t)ticket;req.reconnectTokenHi=(uint32_t)(ticket>>32);
    }
    req.contentVer = NetContentVersionHash();

    uint8_t payload[64];
    size_t n = NetEncodeReconnectReq(payload, sizeof(payload), &req);
    if (n > 0) {
        NetReliableSend(&g_lan.reliable, &g_lan.gameSock, &ep, NET_MSG_RECONNECT_REQ, payload, n, NetNowMs());
    }
    SetStatus(0, "Reconnecting to reserved seat...", "正在重连回保留席位...");
    return 1;
}

void NetLanLeaveRoom(int saveCheckpointIfHost) {
    if (g_lan.role != NET_ROLE_NONE) CoopImmersionSetTxHooks(NULL,NULL);
    if (g_lan.role == NET_ROLE_HOST) {
        if (saveCheckpointIfHost && g_lan.phase == NET_PHASE_IN_MATCH) {
            HostSaveCheckpoint();
        }
        const uint8_t resumable=(uint8_t)(saveCheckpointIfHost && g_lan.phase==NET_PHASE_IN_MATCH && g_lan.hasSavedEntry);
        HostBroadcastReliable(NET_MSG_LEAVE, &resumable, 1, -1);
    } else if (g_lan.role == NET_ROLE_CLIENT && g_lan.gameSock.valid) {
        NetSendUnreliable(&g_lan.gameSock, &g_lan.hostEp, NET_MSG_LEAVE, 0u, 0u, NULL, 0u);
        if (g_lan.phase != NET_PHASE_IN_MATCH || (g_lan.localPid>=0 && CoopWorld()->players[g_lan.localPid].seat==COOP_SEAT_EXTRACTED)) {
            CoopLanSaveClearResume(&g_lan.profile);
        }
    }
    NetSocketClose(&g_lan.gameSock);
    if (g_lan.role == NET_ROLE_HOST && g_lan.discoverSock.valid) {
        NetSocketClose(&g_lan.discoverSock);
    }
    CoopSimShutdown();
    CoopSessionReset();
    g_lan.role = NET_ROLE_NONE;
    g_lan.phase = NET_PHASE_IDLE;
    g_lan.localPid = -1;
    memset(&g_lan.roster, 0, sizeof(g_lan.roster));
    uiDirty = 1;
}

int NetLanHostUpdateRules(CoopMode mode, CoopTier tier, int maxPlayers,
                          const char *roomName, const char *password) {
    if (g_lan.role != NET_ROLE_HOST || g_lan.phase != NET_PHASE_LOBBY) return 0;
    CoopWorldState *w = CoopWorld();
    int actorPid = g_lan.headlessDedicated ? w->roster.hostPlayerId : g_lan.localPid;
    if (!CoopSessionSetPublicRules(actorPid, mode, tier, maxPlayers)) return 0;
    if (roomName && roomName[0]) snprintf(g_lan.roomName, sizeof(g_lan.roomName), "%s", roomName);
    if (password) snprintf(g_lan.password, sizeof(g_lan.password), "%s", password);
    HostBroadcastRoster();
    SetStatus(0, "Public rules updated: all ready flags cleared.",
              "公共规则已修改：已清空全队准备状态。");
    return 1;
}

int NetLanSetLocalRole(int role) {
    if (role < 0 || role > 3) return 0;
    g_lan.profile.preferredRole = role;
    CoopLanSaveWriteProfile(&g_lan.profile);
    if (g_lan.role == NET_ROLE_HOST && g_lan.phase == NET_PHASE_LOBBY && g_lan.localPid >= 0) {
        CoopWorldState *w = CoopWorld();
        CoopSessionSetPlayerConfig(g_lan.localPid, role, w->players[g_lan.localPid].principalIndex);
        HostAbortCountdown("Host changed role: countdown canceled.", "房主切换角色，倒计时已中止。");
        HostBroadcastRoster();
        return 1;
    }
    if (g_lan.role == NET_ROLE_CLIENT && g_lan.phase == NET_PHASE_LOBBY) {
        NetSetPlayerCfg cfg;
        cfg.role = (uint8_t)role;
        cfg.principalIndex = (uint8_t)g_lan.profile.preferredPrincipal;
        uint8_t out[16];
        size_t n = NetEncodeSetPlayerCfg(out, sizeof(out), &cfg);
        if (n > 0) NetReliableSend(&g_lan.reliable, &g_lan.gameSock, &g_lan.hostEp,
                                   NET_MSG_SET_PLAYER_CFG, out, n, NetNowMs());
        return 1;
    }
    return 1;
}

int NetLanSetLocalPrincipal(int principalIndex) {
    ClampPrincipalForBank(g_lan.profile.bankGold, &principalIndex);
    g_lan.profile.preferredPrincipal = principalIndex;
    CoopLanSaveWriteProfile(&g_lan.profile);
    if (g_lan.role == NET_ROLE_HOST && g_lan.phase == NET_PHASE_LOBBY && g_lan.localPid >= 0) {
        CoopWorldState *w = CoopWorld();
        CoopSessionSetPlayerConfig(g_lan.localPid, w->players[g_lan.localPid].role, principalIndex);
        HostAbortCountdown("Host changed stake: countdown canceled.", "房主调整本金，倒计时已中止。");
        HostBroadcastRoster();
        return 1;
    }
    if (g_lan.role == NET_ROLE_CLIENT && g_lan.phase == NET_PHASE_LOBBY) {
        NetSetPlayerCfg cfg;
        cfg.role = (uint8_t)g_lan.profile.preferredRole;
        cfg.principalIndex = (uint8_t)principalIndex;
        uint8_t out[16];
        size_t n = NetEncodeSetPlayerCfg(out, sizeof(out), &cfg);
        if (n > 0) NetReliableSend(&g_lan.reliable, &g_lan.gameSock, &g_lan.hostEp,
                                   NET_MSG_SET_PLAYER_CFG, out, n, NetNowMs());
        return 1;
    }
    return 1;
}

int NetLanToggleReady(void) {
    if (g_lan.phase != NET_PHASE_LOBBY || g_lan.localPid < 0) return 0;
    CoopWorldState *w = CoopWorld();
    int nextReady = !w->players[g_lan.localPid].ready;
    if (g_lan.role == NET_ROLE_HOST) {
        CoopSessionSetReady(g_lan.localPid, nextReady, w->roster.configVersion);
        if (!nextReady) HostAbortCountdown("Host unreadied: countdown canceled.", "房主取消准备，倒计时已中止。");
        HostBroadcastRoster();
        return 1;
    }
    if (g_lan.role == NET_ROLE_CLIENT) {
        NetSetReady sr;
        sr.ready = (uint8_t)nextReady;
        sr.expectedConfigVersion = g_lan.roster.configVersion;
        uint8_t out[16];
        size_t n = NetEncodeSetReady(out, sizeof(out), &sr);
        if (n > 0) NetReliableSend(&g_lan.reliable, &g_lan.gameSock, &g_lan.hostEp,
                                   NET_MSG_SET_READY, out, n, NetNowMs());
        return 1;
    }
    return 0;
}

int NetLanHostStartCountdown(int start) {
    if (g_lan.role != NET_ROLE_HOST || g_lan.phase != NET_PHASE_LOBBY) return 0;
    CoopWorldState *w = CoopWorld();
    if (!start) {
        HostAbortCountdown("Countdown canceled by host.", "房主已取消开局倒计时。");
        HostBroadcastRoster();
        return 1;
    }
    if (!HostAllConnectedReady()) {
        SetStatus(1, "Need 2-4 connected players and all ready to start.",
                  "需要 2-4 名玩家连接且全员已准备后才能开始。");
        return 0;
    }
    w->roster.countdownActive = 1;
    w->roster.countdownSec = HOST_COUNTDOWN_SECONDS;
    HostBroadcastRoster();
    SetStatus(0, "Starting in 5 seconds...", "全员已准备，5 秒后进入设施...");
    return 1;
}

static void TickHost(float dt, uint32_t nowMs) {
    CoopWorldState *w = CoopWorld();
    NetReliableTick(&g_lan.reliable, &g_lan.gameSock, nowMs);

    /* Monitor remote peer liveness (6s timeout -> 120s reserved disconnect seat). */
    int rosterDirty = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (!g_lan.peers[i].occupied || g_lan.peers[i].isLocal) continue;
        CoopPlayerState *p = &w->players[i];
        if (p->seat == COOP_SEAT_CONNECTED &&
            (uint32_t)(nowMs - g_lan.peers[i].lastRecvMs) > NET_LAN_PEER_TIMEOUT_MS) {
            if (g_lan.phase == NET_PHASE_IN_MATCH) {
                p->seat = COOP_SEAT_DISCONNECTED;
                p->disconnectTimer = COOP_DISCONNECT_GRACE_S;
                SetStatus(1, "Teammate disconnected: seat reserved for 120s.",
                          "有队友掉线：席位将保留 120 秒等待重连。");
            } else {
                CoopSessionLeaveSeat(i);
                g_lan.peers[i].occupied = 0;
                HostAbortCountdown("Player timed out: countdown canceled.", "队友连接超时，倒计时已中止。");
            }
            rosterDirty = 1;
        }
    }

    if (g_lan.phase == NET_PHASE_LOBBY) {
        if (w->roster.countdownActive) {
            if (!HostAllConnectedReady()) {
                HostAbortCountdown("Countdown aborted: squad no longer ready.",
                                   "倒计时已中止：队员准备状态变化。");
                rosterDirty = 1;
            } else {
                w->roster.countdownSec -= dt;
                g_lan.rosterAccum += dt;
                if (w->roster.countdownSec <= 0.0f) {
                    w->roster.countdownActive = 0;
                    w->roster.countdownSec = 0.0f;
                    unsigned int matchSeed = (unsigned int)time(NULL) ^ (nowMs * 2246822519u);
                    if (!matchSeed) matchSeed = 1u;
                    HostBeginFloorSync(1, matchSeed, 0);
                    HostCheckVerifyComplete();
                    return;
                }
                if (g_lan.rosterAccum >= 0.25f) {
                    g_lan.rosterAccum = 0.0f;
                    rosterDirty = 1;
                }
            }
        }
        /* Headless server auto-starts countdown when >=2 players are all ready. */
        if (g_lan.headlessDedicated && !w->roster.countdownActive && HostAllConnectedReady()) {
            w->roster.countdownActive = 1;
            w->roster.countdownSec = HOST_COUNTDOWN_SECONDS;
            rosterDirty = 1;
        }
        if (rosterDirty) HostBroadcastRoster();
        return;
    }

    if (g_lan.phase == NET_PHASE_VERIFYING) {
        g_lan.verifyTimer -= dt;
        HostCheckVerifyComplete();
        if (g_lan.phase == NET_PHASE_VERIFYING && g_lan.verifyTimer <= 0.0f) {
            HostAbortMatchVerify(NET_REJECT_MAP_MISMATCH,
                                 "Map verify timed out: returned to lobby, no gold charged.",
                                 "地图校验超时：已退回准备室，未扣除本金。");
        }
        return;
    }

    if (g_lan.phase == NET_PHASE_IN_MATCH) {
        if (rosterDirty) HostBroadcastRoster();
        g_lan.simAccum += dt;
        if (g_lan.simAccum > 0.1f) g_lan.simAccum = 0.1f;
        while (g_lan.simAccum >= COOP_TICK_DT) {
            g_lan.simAccum -= COOP_TICK_DT;
            if(CoopTickReservations())HostBroadcastRoster();
            CoopInputFrame inputs[COOP_MAX_PLAYERS];
            for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
                CoopInputClear(&inputs[i]);
                if (!g_lan.peers[i].occupied) continue;
                if (g_lan.peers[i].isLocal) {
                    CoopInputSampleDesktop(&inputs[i], ++g_lan.inputSeq, COOP_TICK_DT);
                    g_lan.peers[i].latestInput = inputs[i];
                    g_lan.peers[i].lastInputSeq = g_lan.inputSeq;
                } else if (w->players[i].seat == COOP_SEAT_CONNECTED) {
                    if (!g_lan.peers[i].awaitingResumeMap && (uint32_t)(nowMs - g_lan.peers[i].lastInputMs) <= 180u)
                        inputs[i] = g_lan.peers[i].latestInput;
                    else
                        inputs[i].focusLost = 1;
                    /* Consume one-shot delta turn so stale frames never spin the player. */
                    g_lan.peers[i].latestInput.turnYawDelta = 0.0f;
                    g_lan.peers[i].latestInput.turnPitchDelta = 0.0f;
                    NetActionStep(&g_lan.peers[i].actions,&inputs[i]);
                }
            }
            if(w->floorPhase!=COOP_TRANS_MATCH_WON && w->floorPhase!=COOP_TRANS_MATCH_FAILED &&
               w->floorPhase!=COOP_TRANS_ALL_EXTRACTED)CoopSimStep(inputs, COOP_TICK_DT);
            for(int i=0;i<COOP_MAX_PLAYERS;i++) if(w->players[i].personalSettled && !(g_lan.paidNotified&(1u<<i))){
                if(!ProtectExtraction(w,i))return;
                g_lan.paidNotified|=1u<<i;
                if(i==g_lan.localPid && g_lan.profile.bankGold!=w->players[i].bankGold){
                    if(!CloseHostWallet(w)){g_lan.paidNotified&=~(1u<<i);return;}
                }
                HostBroadcastRoster();
            }

            /* C4 Floor transition & match closure (Normal 8F personal extract & Endless 5F nodes). */
            if (w->floorPhase == COOP_TRANS_MATCH_WON || w->floorPhase == COOP_TRANS_ALL_EXTRACTED) {
                HostFinishMatchSettlement(1);
                return;
            }
            if (w->floorPhase == COOP_TRANS_MATCH_FAILED) {
                HostFinishMatchSettlement(0);
                return;
            }
            if (w->floorPhase == COOP_TRANS_READY_NEXT) {
                int nextFloor = w->floor + 1;
                unsigned int nextSeed = MixHash32(w->seed ^ ((uint32_t)nextFloor * 0x9E3779B9u));
                if (!nextSeed) nextSeed = (uint32_t)nextFloor;
                HostBeginFloorSync(nextFloor, nextSeed, 1);
            }
        }

        if (!g_lan.headlessDedicated) {
            CoopSyncLocalViewToEngine();
        }

        g_lan.snapAccum += dt;
        if (g_lan.snapAccum >= (1.0f / NET_LAN_SNAPSHOT_HZ)) {
            g_lan.snapAccum = 0.0f;
            HostSendSnapshot();
        }
    }
}

static void TickClient(float dt, uint32_t nowMs) {
    NetReliableTick(&g_lan.reliable, &g_lan.gameSock, nowMs);

    if (g_lan.phase == NET_PHASE_CONNECTING) {
        g_lan.connectTimer -= dt;
        if (g_lan.connectTimer <= 0.0f) {
            NetSocketClose(&g_lan.gameSock);
            CoopImmersionSetTxHooks(NULL,NULL);
        g_lan.role = NET_ROLE_NONE;
            g_lan.phase = NET_PHASE_IDLE;
            SetStatus(1, "Connection timed out: host unreachable.", "连接超时：未找到该局域网主机。");
        }
        return;
    }

    if ((uint32_t)(nowMs - g_lan.lastPingSendMs) >= NET_LAN_HEARTBEAT_MS) {
        g_lan.lastPingSendMs = nowMs;
        uint32_t sec=(uint32_t)time(NULL);
        if (g_lan.profile.resume.hasResume && nowMs-g_lan.hostLastRecvMs<3000u &&
            NetResumeNeedsStamp(g_lan.profile.resume.savedUnixSec,sec)) {
            g_lan.profile.resume.savedUnixSec=sec;
            CoopLanSaveWriteProfile(&g_lan.profile);
        }
        uint8_t ts[4];
        ts[0] = (uint8_t)(nowMs & 0xFFu);
        ts[1] = (uint8_t)((nowMs >> 8) & 0xFFu);
        ts[2] = (uint8_t)((nowMs >> 16) & 0xFFu);
        ts[3] = (uint8_t)((nowMs >> 24) & 0xFFu);
        NetSendUnreliable(&g_lan.gameSock, &g_lan.hostEp, NET_MSG_PING, nowMs, 0u, ts, 4);
    }

    if ((uint32_t)(nowMs - g_lan.hostLastRecvMs) > NET_LAN_PEER_TIMEOUT_MS + 2000u) {
        if (g_lan.profile.resume.hasResume) {
            g_lan.profile.resume.savedUnixSec=(uint32_t)time(NULL);
            CoopLanSaveWriteProfile(&g_lan.profile);
        }
        NetSocketClose(&g_lan.gameSock);
        CoopWorld()->active = 0;
        CoopImmersionSetTxHooks(NULL,NULL);
        g_lan.role = NET_ROLE_NONE;
        g_lan.phase = NET_PHASE_IDLE;
        currentState = STATE_MULTIPLAYER;
        ForceCursor(1);
        SetStatus(1, "Lost connection to host. Seat reserved up to 120s for reconnect.",
                  "与房主断开连接。120 秒内可从多人首页重新连接。");
        return;
    }

    if (g_lan.phase == NET_PHASE_IN_MATCH) {
        NetInterpApply(&g_lan.interpBuf, (double)nowMs / 1000.0, g_lan.localPid);
        g_lan.inputAccum += dt;
        const float step = 1.0f / NET_LAN_INPUT_HZ;
        if (g_lan.inputAccum >= step) {
            g_lan.inputAccum -= step;
            CoopInputFrame f;
            CoopInputSampleDesktop(&f, ++g_lan.inputSeq, step);
            CoopInputFrame wireFrame = f;
            uint8_t command[NET_ACTION_MAX_BYTES];
            size_t cn = NetActionSample(&g_lan.actionTx, &wireFrame, CoopWorld()->matchId,
                                        (uint32_t)CoopWorld()->floor, nowMs, command, sizeof(command));
            if (cn) NetSendUnreliable(&g_lan.gameSock,&g_lan.hostEp,NET_MSG_ACTION_BATCH,g_lan.inputSeq,0,command,cn);

            /* Shift redundancy history (keep newest 3 frames). */
            if (g_lan.inputHistCount < NET_INPUT_REDUNDANCY) {
                g_lan.inputHist[g_lan.inputHistCount++] = wireFrame;
            } else {
                for (int i = 1; i < NET_INPUT_REDUNDANCY; i++) g_lan.inputHist[i - 1] = g_lan.inputHist[i];
                g_lan.inputHist[NET_INPUT_REDUNDANCY - 1] = wireFrame;
            }

            NetInputBatch batch;
            batch.count = (uint8_t)g_lan.inputHistCount;
            for (int i = 0; i < g_lan.inputHistCount; i++) batch.frames[i] = g_lan.inputHist[i];

            uint8_t payload[NET_MAX_PACKET_SIZE];
            size_t n = NetEncodeInputBatch(payload, sizeof(payload), &batch);
            if (n > 0) {
                NetSendUnreliable(&g_lan.gameSock, &g_lan.hostEp, NET_MSG_INPUT_BATCH,
                                  g_lan.inputSeq, g_lan.lastSnapTick, payload, n);
            }

            /* Local client-side movement prediction (reconciled on snapshot). */
            if (g_lan.localPid >= 0 && g_lan.localPid < COOP_MAX_PLAYERS) {
                CoopSimPredictLocal(g_lan.localPid, &f, step);
                CoopSyncLocalViewToEngine();
            }
        }
    }
}

int NetLanTick(float dt) {
    if (!g_lan.initialized) return 0;
    uint32_t nowMs = NetNowMs();

    if(pendingGuestWallet){
        static uint32_t retryAt;
        if((int32_t)(nowMs-retryAt)>=0){FlushGuestWallet();retryAt=nowMs+1500;}
    }
    if(friendMode && g_lan.role==NET_ROLE_HOST){
        CoopWorldState *room=CoopWorld();
        int locked=g_lan.phase!=NET_PHASE_LOBBY || room->roster.countdownActive;
        int decision=0;
        if(locked){
            for(int i=1;i<COOP_MAX_PLAYERS;i++){
                if(!g_lan.peers[i].occupied || room->players[i].seat!=COOP_SEAT_DISCONNECTED ||
                   !ResumeEligible(&room->players[i]))continue;
                decision=PeerReturning(g_lan.peers[i].tokenLo,g_lan.peers[i].tokenHi);
                if(decision>0)break;
            }
        }
        static int lastGranted;
        PeerControl(decision>0 && decision!=lastGranted?decision:0,decision>0,room->roster.maxPlayers,locked);
        lastGranted=decision;
    }
    PollDiscoverSocket(nowMs);

    if (g_lan.role == NET_ROLE_NONE) {
        if (g_lan.discoverOpen && (uint32_t)(nowMs - g_lan.lastProbeMs) >= 2500u) {
            NetLanDiscoverRefresh();
        }
        return 0;
    }

    /* Drain game UDP socket. */
    uint8_t buf[NET_MAX_PACKET_SIZE];
    NetEndpoint from;
    for (int iter = 0; iter < 64; iter++) {
        int n = NetSocketRecv(&g_lan.gameSock, buf, sizeof(buf), &from);
        if (n <= 0) break;
        NetPacketHeader hdr;
        if (!NetDecodeHeader(buf, (size_t)n, &hdr)) continue;
        const uint8_t *payload = buf + NET_HEADER_SIZE;
        if (g_lan.role == NET_ROLE_HOST) {
            HostHandlePacket(&from, &hdr, payload, hdr.payloadLen, nowMs);
        } else if (g_lan.role == NET_ROLE_CLIENT) {
            ClientHandlePacket(&from, &hdr, payload, hdr.payloadLen, nowMs);
        }
    }

    if (g_lan.role == NET_ROLE_HOST) {
        TickHost(dt, nowMs);
    } else if (g_lan.role == NET_ROLE_CLIENT) {
        TickClient(dt, nowMs);
    }

    return (g_lan.phase == NET_PHASE_IN_MATCH && !g_lan.headlessDedicated) ? 1 : 0;
}

NetLanRole NetLanGetRole(void) { return g_lan.role; }
NetLanPhase NetLanGetPhase(void) { return g_lan.phase; }
int NetLanGetLocalPid(void) { return g_lan.localPid; }
uint16_t NetLanGetHostPort(void) { return g_lan.gameSock.boundPort; }
const NetRosterSync *NetLanGetRoster(void) { return &g_lan.roster; }
const CoopLanProfile *NetLanGetProfile(void) { return &g_lan.profile; }
CoopLanProfile *NetLanGetProfileMut(void) { return &g_lan.profile; }
void NetLanSaveProfileNow(void) { CoopLanSaveWriteProfile(&g_lan.profile); }
int NetLanHasCheckpoint(CoopLanCheckpoint *outOpt) {
    CoopLanCheckpoint cp;
    CoopLanSaveLoadCheckpoint(&cp);
    if (outOpt) *outOpt = cp;
    return cp.valid ? 1 : 0;
}
const char *NetLanStatusText(int zh) { return zh ? g_lan.statusZh : g_lan.statusEn; }
int NetLanStatusIsError(void) { return g_lan.statusErr; }
void NetLanClearStatus(void) { g_lan.statusEn[0] = '\0'; g_lan.statusZh[0] = '\0'; g_lan.statusErr = 0; }
int NetLanLastRttMs(void) { return g_lan.lastRttMs; }
