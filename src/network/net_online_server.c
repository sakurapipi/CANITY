#include "connection_policy.h"
#include "network/net_public_layout.h"
#include "network/net_action_stream.h"
#include "network/net_visible_actors.h"
/* CANITY 2.6.0 Connection (C3 Online)
 * Headless Regional Directory + Dedicated Authoritative Server Pool. */

#include "network/net_room_image.h"
#include "network/net_online_server.h"
#include "network/net_transport_adapter.h"
#include "network/net_tx_recovery.h"
#include "network/net_server_metrics.h"
#ifdef _WIN32
#define CANITY_WINDOWS_HEADERS_ONLY
#include "common.h"
#undef CANITY_WINDOWS_HEADERS_ONLY
static double ServerClockMs(void){
    LARGE_INTEGER n,hz;QueryPerformanceFrequency(&hz);QueryPerformanceCounter(&n);
    return 1000.*(double)n.QuadPart/(double)hz.QuadPart;
}
#else
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
static double ServerClockMs(void){return 1000.*clock()/CLOCKS_PER_SEC;}
#endif
#include "network/net_interp_opt.h"
#include "coop/coop_pressure.h"
#include "coop/coop_session.h"
#include "coop/coop_sim.h"
#include "coop/coop_immersion.h"
#include "common.h"
#include "entity.h"

#define ONLINE_PEER_TIMEOUT_MS    8000u
#define ONLINE_VERIFY_TIMEOUT_S   5.0f
#define ONLINE_EMPTY_REAP_S       60.0f
#define ONLINE_SNAPSHOT_HZ        25.0f
#define ONLINE_NORMAL_FLOORS      8

typedef struct {
    int                      occupied;
    uint32_t                 accountId;
    NetEndpoint              ep;
    uint64_t                 sessionKey;
    uint32_t                 tokenLo;
    uint32_t                 tokenHi;
    uint32_t                 lastRecvMs;
    uint32_t                 lastInputSeq;
    uint32_t lastInputMs;
    int awaitingResumeMap,layoutSent;
    NetActionRx actions;
    NetSnapHunter lastVisible[MON_HUNTER_MAX];
    NetRecvWindow            recvWin;
    CoopInputFrame           latestInput;
    NetPlayerValidationStats valStats;
    int                      mapVerified;
    int                      mapVerifyOk;
} DedPeer;

typedef struct {
    int              active;
    uint32_t         roomId;
    NetOnlineRegion  region;
    int              isPublic;
    uint32_t creatorId, lastSettleAttempt;
    int pendingSettlement, pendingSurvival;
    int              managerPid;
    int              voiceAttractsMonsters;
    char             roomCode[NET_ONLINE_CODE_BUF];
    char             roomName[NET_NAME_MAX];
    char             password[NET_PASS_MAX];

    NetUdpSocket     sock;
    NetReliableQueue reliable;
    DedPeer          peers[COOP_MAX_PLAYERS];

    int              phase; /* 0=lobby, 1=verifying, 2=in_match */
    float            emptyTimer;
    float            verifyTimer;
    float            simAccum;
    float            snapAccum;
    float            rosterAccum;
    uint32_t         snapSeq;
    uint32_t         matchId;
    NetFloorSync     pendingFloorSync;
    NetPublicLayout publicLayout;

    /* Isolated authoritative world snapshot per dedicated room instance. */
    CoopWorldState   world;
} OnlineDedicatedRoom;

typedef struct {
    int                 running;
    OnlineServerConfig  cfg;
    NetUdpSocket        dirSock;
    OnlineServerLedger  ledger;
    NetRateLimiter      perAccount,creates,refresh,failures;
    uint32_t directoryWindow,directoryTotal;
    uint32_t            nextRoomId;
    OnlineDedicatedRoom rooms[NET_ONLINE_MAX_INSTANCES];
} OnlineServerHub;

static OnlineServerHub g_srv;
/* Floor geometry, AI and spatial caches are legacy process globals outside
 * CoopWorldState. Pin them for the entire room visit (including IO, map
 * replies and visible snapshot emission), never just the physics substep. */
static RoomImage g_roomImages[NET_ONLINE_MAX_INSTANCES],g_processImage,g_initialImage;
static OnlineDedicatedRoom *g_pinned;
static int PinRoom(OnlineDedicatedRoom *rm,int fresh) {
    size_t slot=(size_t)(rm-g_srv.rooms);
    if(slot>=NET_ONLINE_MAX_INSTANCES || (g_pinned&&g_pinned!=rm))return 0;
    if(!g_pinned) {
        if(!RoomImageCapture(&g_processImage))return 0;
        if(!g_initialImage.bytes && !RoomImageCapture(&g_initialImage))return 0;
        /* Reserve destination before altering process state. */
        int existed=g_roomImages[slot].bytes!=NULL;
        if(!existed && !RoomImageCapture(&g_roomImages[slot]))return 0;
        if(!RoomImageRestore(existed&&!fresh?&g_roomImages[slot]:&g_initialImage))return 0;
        g_pinned=rm;
    } else if(fresh && !RoomImageRestore(&g_initialImage))return 0;
    return 1;
}
static void UnpinRoom(OnlineDedicatedRoom *rm){
    if(g_pinned!=rm)return;
    size_t slot=(size_t)(rm-g_srv.rooms);
    (void)RoomImageCapture(&g_roomImages[slot]); /* reserved in PinRoom */
    (void)RoomImageRestore(&g_processImage);
    g_pinned=NULL;
}


static uint32_t HashMix32(uint32_t x) {
    x ^= x >> 16; x *= 0x7FEB352Du;
    x ^= x >> 15; x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}

static uint64_t ComputeChallengeCookie(const NetEndpoint *ep, uint32_t clientNonce, uint32_t serverNonce) {
    uint32_t raw[4];
    raw[0] = ep->ipv4HostOrder;
    raw[1] = (uint32_t)ep->port;
    raw[2] = clientNonce;
    raw[3] = serverNonce;
    return NetSipHash24(g_srv.cfg.clusterSecret, g_srv.cfg.clusterSecret ^ 0xC00B1E2603ull, raw, sizeof(raw));
}

static void GenSessionKeyAndToken(uint32_t accountId, uint32_t roomId,
                                  uint64_t *keyOut, uint32_t *tLo, uint32_t *tHi) {
    static uint32_t s_salt = 0x517CC1B7u;
    s_salt += 0x9E3779B9u;
    uint32_t raw[4] = { accountId, roomId, NetNowMs(), s_salt };
    uint64_t k = NetSipHash24(g_srv.cfg.clusterSecret, 0x2603CAFEBABE0001ull, raw, sizeof(raw));
    if (!k) k = 1ull;
    *keyOut = k;
    *tLo = HashMix32(raw[2] ^ raw[3] ^ accountId);
    *tHi = HashMix32((raw[3] * 33u) ^ roomId);
    if (*tLo == 0u && *tHi == 0u) *tLo = 1u;
}

/* Swap room's isolated CoopWorldState into the C1 simulation global for authoritative ops. */
static void SwapRoomWorld(OnlineDedicatedRoom *rm, CoopWorldState *saved) {
    CoopWorldState *globalW = CoopWorld();
    *saved = *globalW;
    *globalW = rm->world;
}
static void RestoreRoomWorld(OnlineDedicatedRoom *rm, const CoopWorldState *saved) {
    CoopWorldState *globalW = CoopWorld();
    rm->world = *globalW;
    *globalW = *saved;
}

/* Participation in the simulation ends on extraction; the authenticated transport
 * remains connected for receipts, spectator frames and returning to the lobby. */
static int RoomPeerListening(const OnlineDedicatedRoom *rm, int pid, uint32_t nowMs) {
    if(pid<0 || pid>=COOP_MAX_PLAYERS || !rm->peers[pid].occupied)return 0;
    const int seat=rm->world.players[pid].seat;
    return seat==COOP_SEAT_CONNECTED || (seat==COOP_SEAT_EXTRACTED &&
        (uint32_t)(nowMs-rm->peers[pid].lastRecvMs)<=ONLINE_PEER_TIMEOUT_MS);
}

static void RoomSendReliable(OnlineDedicatedRoom *rm, int pid, uint8_t msgType,
                             const void *payload, size_t len, uint32_t nowMs) {
    if (!RoomPeerListening(rm,pid,nowMs)) return;

    /* Seal packet with per-session SipHash MAC when sessionKey is active. */
    NetPacketHeader hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.magic = CANITY_NET_MAGIC;
    hdr.protoVer = (uint16_t)CANITY_ONLINE_PROTO_VER;
    hdr.type = msgType;
    hdr.flags = NET_FLAG_RELIABLE;
    hdr.seq = rm->reliable.nextSeq++;
    if (hdr.seq == 0u) hdr.seq = rm->reliable.nextSeq++;

    uint8_t pkt[NET_MAX_PACKET_SIZE];
    size_t n = NetOnlineSealPacket(pkt, sizeof(pkt), rm->peers[pid].sessionKey, &hdr, payload, len);
    if (n == 0) return;

    /* Insert directly into reliable retransmit queue */
    int slot = -1;
    for (int i = 0; i < NET_RELIABLE_SLOTS; i++) {
        if (!rm->reliable.entries[i].used) { slot = i; break; }
    }
    if (slot < 0) slot = 0;
    NetReliableEntry *e = &rm->reliable.entries[slot];
    e->used = 1;
    e->to = rm->peers[pid].ep;
    e->seq = hdr.seq;
    e->lastSendMs = nowMs;
    e->retries = 0;
    e->len = n;
    memcpy(e->packet, pkt, n);
    if(NetTransportActiveAdapter()->sendDatagram(&rm->sock, &e->to, e->packet, e->len))
        NetMetricsRecordTx(e->len, 0);
    else NetDrop();
}

static void RoomBroadcastReliable(OnlineDedicatedRoom *rm, uint8_t msgType,
                                  const void *payload, size_t len, uint32_t nowMs) {
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (RoomPeerListening(rm,i,nowMs)) {
            RoomSendReliable(rm, i, msgType, payload, len, nowMs);
        }
    }
}

static void RoomSendUnreliableSealed(OnlineDedicatedRoom *rm, int pid, uint8_t msgType,
                                     uint32_t seq, uint32_t ack, const void *payload, size_t len) {
    if (pid < 0 || pid >= COOP_MAX_PLAYERS || !rm->peers[pid].occupied) return;
    NetPacketHeader hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.magic = CANITY_NET_MAGIC;
    hdr.protoVer = (uint16_t)CANITY_ONLINE_PROTO_VER;
    hdr.type = msgType;
    hdr.flags = NET_FLAG_UNRELIABLE;
    hdr.seq = seq;
    hdr.ack = ack;
    uint8_t pkt[NET_MAX_PACKET_SIZE];
    size_t n = NetOnlineSealPacket(pkt, sizeof(pkt), rm->peers[pid].sessionKey, &hdr, payload, len);
    if (n > 0) {
        if(NetTransportActiveAdapter()->sendDatagram(&rm->sock, &rm->peers[pid].ep, pkt, n))NetMetricsRecordTx(n, 0);
        else NetDrop();
    }
}

static void SendPlainPacket(const NetUdpSocket *sock, const NetEndpoint *to,
                            uint8_t msgType, const void *payload, size_t len) {
    NetPacketHeader hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.magic = CANITY_NET_MAGIC;
    hdr.protoVer = (uint16_t)CANITY_ONLINE_PROTO_VER;
    hdr.type = msgType;
    hdr.flags = NET_FLAG_UNRELIABLE;
    uint8_t pkt[NET_MAX_PACKET_SIZE];
    size_t n = NetEncodePacket(pkt, sizeof(pkt), &hdr, payload, len);
    if(n && NetTransportActiveAdapter()->sendDatagram(sock,to,pkt,n)){
        if(sock==&g_srv.dirSock)NetDirectoryBytes(0,n);else NetMetricsRecordTx(n,0);
    }else NetDrop();
}

static int RoomConnectedCount(const OnlineDedicatedRoom *rm) {
    int n = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (rm->peers[i].occupied && rm->world.players[i].seat == COOP_SEAT_CONNECTED) n++;
    }
    return n;
}

static int RoomAllConnectedReady(const OnlineDedicatedRoom *rm) {
    unsigned occupied=0;
    for(int i=0;i<COOP_MAX_PLAYERS;i++)if(rm->peers[i].occupied)occupied|=1u<<i;
    return HostRosterReady(&rm->world,occupied);
}

/* Section 09.1 & 10: Creator leaving NEVER closes an online dedicated room;
 * management smoothly migrates to the next connected squad member. */
static void RoomEnsureManager(OnlineDedicatedRoom *rm) {
    if (rm->managerPid >= 0 && rm->managerPid < COOP_MAX_PLAYERS &&
        rm->peers[rm->managerPid].occupied &&
        rm->world.players[rm->managerPid].seat == COOP_SEAT_CONNECTED) {
        rm->world.roster.hostPlayerId = rm->managerPid;
        return;
    }
    rm->managerPid = -1;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (rm->peers[i].occupied && rm->world.players[i].seat == COOP_SEAT_CONNECTED) {
            rm->managerPid = i;
            rm->world.roster.hostPlayerId = i;
            break;
        }
    }
}

static void RoomBuildAndBroadcastRoster(OnlineDedicatedRoom *rm, uint32_t nowMs) {
    RoomEnsureManager(rm);
    CoopWorldState *w = &rm->world;
    NetOnlineRoster out;
    memset(&out, 0, sizeof(out));
    out.roomId = rm->roomId;
    out.region = (uint8_t)rm->region;
    out.isPublic = (uint8_t)(rm->isPublic ? 1 : 0);
    out.managerPid = rm->managerPid;
    snprintf(out.roomCode, sizeof(out.roomCode), "%s", rm->roomCode);

    NetRosterSync *r = &out.base;
    r->configVersion = w->roster.configVersion;
    r->matchId = rm->matchId;
    r->hostPid = rm->managerPid;
    r->mode = (uint8_t)w->roster.mode;
    r->tier = (uint8_t)w->roster.tier;
    r->maxPlayers = (uint8_t)w->roster.maxPlayers;
    r->inMatch = (uint8_t)(rm->phase == 2 ? 1 : 0);
    r->countdownActive = (uint8_t)(w->roster.countdownActive ? 1 : 0);
    r->hasPassword = (uint8_t)(rm->password[0] != '\0' ? 1 : 0);
    r->countdownSec = w->roster.countdownSec;
    snprintf(r->roomName, sizeof(r->roomName), "%s", rm->roomName);

    CoopLoadInput loads[COOP_MAX_PLAYERS];
    int loadCount = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        CoopPlayerState *p = &w->players[i];
        /* Always reflect authoritative ledger balance for connected online players. */
        if (rm->peers[i].occupied) {
            OnlineAccountRecord *acc = OnlineLedgerFindById(&g_srv.ledger, rm->peers[i].accountId);
            if (acc) p->bankGold = acc->bankGold;
        }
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
            loads[loadCount].principalIndex = p->principalIndex;
            loads[loadCount].gearScoreA = 0.0f;
            loadCount++;
        }
    }
    CoopPressureResult pr = CoopComputePressure(w->roster.tier, loads, loadCount);
    if(!(rm->phase==2)) {
        w->pressureFixed1000=pr.pressureFixed1000; w->teamLoadFixed1000=pr.teamLoadFixed1000;
    }
    r->pressureFixed1000=w->pressureFixed1000; r->teamLoadFixed1000=w->teamLoadFixed1000;

    uint8_t payload[NET_MAX_PACKET_SIZE];
    size_t n = NetEncodeOnlineRoster(payload, sizeof(payload), &out);
    if (n > 0) RoomBroadcastReliable(rm, NET_OMSG_ROSTER_SYNC, payload, n, nowMs);
}

static void RoomSendReceipt(OnlineDedicatedRoom *rm, int pid, int32_t deltaGold,
                            int settled, int survived, uint32_t nowMs) {
    if (pid < 0 || pid >= COOP_MAX_PLAYERS || !rm->peers[pid].occupied) return;
    OnlineAccountRecord *acc = OnlineLedgerFindById(&g_srv.ledger, rm->peers[pid].accountId);
    if (!acc) return;
    NetOnlineReceipt rec;
    memset(&rec, 0, sizeof(rec));
    rec.accountId = acc->accountId;
    rec.serverBankGold = acc->bankGold;
    rec.lastTxSeq = acc->lastTxSeq;
    rec.matchId = rm->matchId;
    rec.deltaGold = deltaGold;
    rec.settled = (uint8_t)(settled ? 1 : 0);
    rec.survived = (uint8_t)(survived ? 1 : 0);
    uint8_t payload[64];
    size_t n = NetEncodeOnlineReceipt(payload, sizeof(payload), &rec);
    if (n > 0) RoomSendReliable(rm, pid, NET_OMSG_RECEIPT_SYNC, payload, n, nowMs);
}

static void RoomBeginFloorSync(OnlineDedicatedRoom *rm, int floor, unsigned int seed,
                               int isAdvance, uint32_t nowMs) {
    if(!PinRoom(rm,!isAdvance)) {
        rm->world.roster.countdownActive=0;
        rm->world.roster.countdownSec=0.f;
        return; /* No simulation or debit on allocation failure. */
    }
    CoopWorldState saved;
    SwapRoomWorld(rm, &saved);

    if (!isAdvance) {
        rm->matchId = OnlineLedgerNextMatchId(&g_srv.ledger);
        if (!CoopSimStartPreparedMatch(rm->matchId, seed)) {
            RestoreRoomWorld(rm, &saved);
            rm->phase = 0;
            return;
        }
        for (int i = 0; i < COOP_MAX_PLAYERS; ++i) {
            int connected = rm->peers[i].occupied && CoopWorld()->players[i].active;
            rm->peers[i].mapVerified = rm->peers[i].mapVerifyOk = !connected;
            rm->peers[i].lastInputSeq = 0;
            rm->peers[i].awaitingResumeMap = 0;
            memset(rm->peers[i].lastVisible, 0, sizeof(rm->peers[i].lastVisible));
            CoopInputClear(&rm->peers[i].latestInput);
        }
    } else {
        CoopSimSetupFloor(floor, seed);
    }

    NetFloorSync fs;
    memset(&fs, 0, sizeof(fs));
    fs.matchId = rm->matchId;
    fs.seed = seed; fs.expeditionSeed=CoopWorld()->seed;
    fs.ruleVersion = CoopWorld()->roster.configVersion;
    fs.contentVer = NetContentVersionHash();
    fs.floor = floor;
    fs.mode = (uint8_t)CoopWorld()->roster.mode;
    fs.tier = (uint8_t)CoopWorld()->roster.tier;
    fs.isEndlessNode = (uint8_t)((CoopWorld()->roster.mode == COOP_MODE_ENDLESS && floor > 0 && (floor % 5) == 0) ? 1 : 0);
    NetComputeCurrentFloorDigest(&fs.digest);
    NetCapturePublicLayout(&rm->publicLayout,&fs);
    for(int i=0;i<COOP_MAX_PLAYERS;i++){rm->peers[i].layoutSent=0;
        if(isAdvance && rm->peers[i].occupied)rm->peers[i].awaitingResumeMap=1;
    }

    RestoreRoomWorld(rm, &saved);

    rm->pendingFloorSync = fs;
    rm->verifyTimer = ONLINE_VERIFY_TIMEOUT_S;
    rm->phase = isAdvance ? 2 : 1;

    uint8_t payload[NET_MAX_PACKET_SIZE];
    size_t n = NetEncodeFloorSync(payload, sizeof(payload), &fs);
    if (n > 0) {
        RoomBroadcastReliable(rm, isAdvance ? NET_OMSG_FLOOR_ADVANCE : NET_OMSG_FLOOR_SYNC,
                              payload, n, nowMs);
    }
}

static void RoomAbortVerify(OnlineDedicatedRoom *rm, NetOnlineError err, uint32_t nowMs) {
    NetMatchControl ctrl;
    memset(&ctrl, 0, sizeof(ctrl));
    ctrl.matchId = rm->matchId;
    ctrl.floor = rm->world.floor;
    ctrl.reason = (uint8_t)err;
    uint8_t payload[NET_MAX_PACKET_SIZE];
    size_t n = NetEncodeMatchControl(payload, sizeof(payload), &ctrl);
    if (n > 0) RoomBroadcastReliable(rm, NET_OMSG_MATCH_ABORT, payload, n, nowMs);

    rm->world.active = 0;
    rm->world.roster.countdownActive = 0;
    rm->world.roster.countdownSec = 0.0f;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) rm->world.players[i].ready = 0;
    rm->phase = 0;
    RoomBuildAndBroadcastRoster(rm, nowMs);
}

static void RoomCommitMatchBegin(OnlineDedicatedRoom *rm, uint32_t nowMs) {
    NetMatchControl ctrl;
    memset(&ctrl, 0, sizeof(ctrl));
    ctrl.matchId = rm->matchId;
    ctrl.floor = rm->world.floor;
    ctrl.reason = NET_OERR_NONE;

    uint32_t accounts[4]={0}; int costs[4]={0};
    for(int i=0; i<COOP_MAX_PLAYERS; ++i) {
        if(!rm->peers[i].occupied || rm->world.players[i].seat!=COOP_SEAT_CONNECTED) continue;
        accounts[i]=rm->peers[i].accountId;
        OnlineAccountRecord *acc=OnlineLedgerFindById(&g_srv.ledger,accounts[i]);
        costs[i]=CoopPrincipalForIndex(rm->world.players[i].principalIndex);
        if(!acc || costs[i]>acc->bankGold) { RoomAbortVerify(rm,NET_OERR_FUNDS_LOW,nowMs); return; }
    }
    if(rm->world.floor==1) {
        /* WAL first. Recovery checks the ledger so failed batches cannot create free refunds. */
        for(int i=0;i<4;++i) if(accounts[i] && !NetRecoveryAppendDebit(rm->matchId,1,accounts[i],costs[i])) {
            RoomAbortVerify(rm,NET_OERR_FUNDS_LOW,nowMs); return;
        }
        if(!OnlineLedgerStartParty(&g_srv.ledger,rm->matchId,accounts,costs)) { RoomAbortVerify(rm,NET_OERR_FUNDS_LOW,nowMs); return; }
        for(int i=0;i<4;++i) if(accounts[i]) {
            CoopPlayerState *p=&rm->world.players[i];
            p->bankGold=OnlineLedgerFindById(&g_srv.ledger,accounts[i])->bankGold;
            p->principalGold=costs[i]; p->carryGold=costs[i]; ctrl.principalDebited[i]=costs[i];
            RoomSendReceipt(rm,i,-costs[i],0,0,nowMs);
        }
    }

    uint8_t payload[NET_MAX_PACKET_SIZE];
    size_t n = NetEncodeMatchControl(payload, sizeof(payload), &ctrl);
    if (n > 0) RoomBroadcastReliable(rm, NET_OMSG_MATCH_BEGIN, payload, n, nowMs);

    rm->phase = 2;
    rm->world.active = 1;
    rm->simAccum = 0.0f;
    rm->snapAccum = 0.0f;
    RoomBuildAndBroadcastRoster(rm, nowMs);
}

static void RoomCheckVerifyComplete(OnlineDedicatedRoom *rm, uint32_t nowMs) {
    if (rm->phase != 1) return;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (!rm->peers[i].occupied || rm->world.players[i].seat != COOP_SEAT_CONNECTED) continue;
        if (!rm->peers[i].mapVerified) return;
        if (!rm->peers[i].mapVerifyOk) {
            RoomAbortVerify(rm, NET_OERR_MAP_MISMATCH, nowMs);
            return;
        }
    }
    RoomCommitMatchBegin(rm, nowMs);
}

static void RoomSettleMatch(OnlineDedicatedRoom *rm, int survived, uint32_t nowMs) {
    int pending=0;
    CoopWorldState *w = &rm->world;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (!rm->peers[i].occupied) continue;
        CoopPlayerState *p = &w->players[i];
        uint32_t aid=rm->peers[i].accountId;
        if(OnlineLedgerHasCommittedTx(&g_srv.ledger,rm->matchId,w->floor,COOP_TX_SETTLEMENT,aid)) {
            p->ready=0; continue; /* preserve the actual earlier extraction's receipt */
        }
        int payout=p->personalSettled?p->personalExtractedPayout:CoopComputeSettlementPayout(w->roster.mode,w->roster.tier,w->floor,
                                      p->principalGold,p->carryGold,survived && p->life!=COOP_LIFE_DEAD);
        int32_t balAfter=p->bankGold;
        if(!NetRecoveryAppendSettlement(rm->matchId,w->floor,aid,payout) ||
           !OnlineLedgerCommitTx(&g_srv.ledger,rm->matchId,w->floor,COOP_TX_SETTLEMENT,aid,1u,payout,&balAfter)) {pending=1;continue;}
        p->bankGold = balAfter;
        p->carryGold = 0;
        p->principalGold = 0;
        p->ready = 0;
        RoomSendReceipt(rm, i, payout, 1, survived && p->life != COOP_LIFE_DEAD, nowMs);
    }

    rm->pendingSettlement=pending;
    rm->pendingSurvival=survived;
    rm->lastSettleAttempt=nowMs;
    if(pending)return;
    NetMatchControl ctrl;
    memset(&ctrl, 0, sizeof(ctrl));
    ctrl.matchId = rm->matchId;
    ctrl.floor = w->floor;
    ctrl.reason = NET_OERR_NONE;
    uint8_t payload[NET_MAX_PACKET_SIZE];
    size_t n = NetEncodeMatchControl(payload, sizeof(payload), &ctrl);
    if (n > 0) RoomBroadcastReliable(rm, NET_OMSG_MATCH_ABORT, payload, n, nowMs);

    w->active = 0;
    rm->phase = 0;
    for (int i=0;i<COOP_MAX_PLAYERS;i++) {
        /* The previous match remains immutable in the ledger. Only a live endpoint
         * gets its seat back for the next lobby: never resurrect a stale peer. */
        if(w->players[i].seat==COOP_SEAT_EXTRACTED && RoomPeerListening(rm,i,nowMs))
            w->players[i].seat=COOP_SEAT_CONNECTED;
    }
    RoomBuildAndBroadcastRoster(rm, nowMs);
}

static void RoomSendSnapshots(OnlineDedicatedRoom *rm) {
    CoopWorldState *w = &rm->world;
    NetWorldSnapshot snap;
    memset(&snap, 0, sizeof(snap));
    snap.matchId = rm->matchId;
    snap.voiceAttractsMonsters = (uint8_t)rm->voiceAttractsMonsters;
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
        const CoopInputFrame *in = &rm->peers[i].latestInput;
        float speed = (in->focusLost || p->menuOpen) ? 0.f : fabsf(in->moveForward)+fabsf(in->moveStrafe);
        snap.visualPose[i] = p->active ? (uint8_t)(1+CoopEvalAvatarPose(p,speed)) : 0;
        NetSnapPlayer *sp = &snap.players[i];
        snap.lastInputSeq[i] = rm->peers[i].lastInputSeq;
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
    size_t n = NetEncodeWorldSnapshot(payload, sizeof(payload), &snap);
    if (n == 0) return;
    rm->snapSeq++;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (RoomPeerListening(rm,i,NetNowMs())) {
            /* Relevance tiering: distant/cross-region hunters update at 6-12Hz to cut bandwidth. */
            NetWorldSnapshot filtered = snap;
            NetFilterVisibleHunters(&filtered, rm->peers[i].lastVisible, &w->players[i], rm->snapSeq);
            if(!(rm->snapSeq&1u)){
                size_t fl=NetWriteFieldState(payload,sizeof payload,w,rm->matchId,i);
                if(fl)RoomSendUnreliableSealed(rm,i,NET_OMSG_FIELD_STATE,rm->snapSeq,0,payload,fl);
            }
            size_t fn = NetEncodeWorldSnapshot(payload, sizeof(payload), &filtered);
            if (fn > 0) {
                RoomSendUnreliableSealed(rm, i, NET_OMSG_WORLD_SNAPSHOT,
                                         rm->snapSeq, rm->peers[i].lastInputSeq, payload, fn);
            }
            uint8_t ack[16];
            size_t ak = NetActionOffer(&rm->peers[i].actions,w->matchId,(uint32_t)w->floor,NetNowMs(),ack,sizeof(ack));
            if (ak) RoomSendUnreliableSealed(rm,i,NET_OMSG_ACTION_ACK,rm->snapSeq,0,ack,ak);
            uint8_t actors[NET_AUX_MAX_BYTES];
            size_t an = NetWriteVisibleActors(actors, sizeof(actors), w, i);
            if (an) RoomSendUnreliableSealed(rm, i, NET_OMSG_VISIBLE_ACTORS, rm->snapSeq, 0, actors, an);
        }
    }
}

static int RoomFindPeerByEp(const OnlineDedicatedRoom *rm, const NetEndpoint *ep) {
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (rm->peers[i].occupied && NetEndpointEqual(&rm->peers[i].ep, ep)) return i;
    }
    return -1;
}

static void RoomSendDeny(const OnlineDedicatedRoom *rm, const NetEndpoint *to, NetOnlineError err) {
    NetJoinReject rej;
    rej.reason = (uint8_t)err;
    rej.serverProtoVer = (uint16_t)CANITY_ONLINE_PROTO_VER;
    rej.serverContentVer = NetContentVersionHash();
    uint8_t payload[32];
    size_t n = NetEncodeJoinReject(payload, sizeof(payload), &rej);
    if (n > 0) SendPlainPacket(&rm->sock, to, NET_OMSG_JOIN_DENY, payload, n);
}

static void RoomHandlePacket(OnlineDedicatedRoom *rm, const NetEndpoint *from,
                             const uint8_t *buf, size_t len, uint32_t nowMs) {
    NetPacketHeader rawHdr;
    if (!NetDecodeHeader(buf, len, &rawHdr)){NetDrop();return;}
    NetMetricsRecordRx(len);
    const uint8_t *rawPayload = buf + NET_HEADER_SIZE;
    size_t rawLen = rawHdr.payloadLen;

    /* Pre-session unauthenticated handshake / reconnect packets */
    if (rawHdr.type == NET_OMSG_HELLO_REQ) {
        NetOnlineHelloReq req;
        if (!NetDecodeOnlineHelloReq(rawPayload, rawLen, &req)) return;
        if (req.contentVer != NetContentVersionHash()) {
            RoomSendDeny(rm, from, NET_OERR_VERSION);
            return;
        }
        NetOnlineHelloChallenge ch;
        ch.clientNonce = req.clientNonce;
        ch.serverNonce = HashMix32(nowMs ^ req.clientNonce ^ rm->roomId);
        ch.challengeCookie = ComputeChallengeCookie(from, ch.clientNonce, ch.serverNonce);
        uint8_t out[64];
        size_t n = NetEncodeOnlineHelloChallenge(out, sizeof(out), &ch);
        if (n > 0) SendPlainPacket(&rm->sock, from, NET_OMSG_HELLO_CHALLENGE, out, n);
        return;
    }

    if (rawHdr.type == NET_OMSG_HELLO_JOIN) {
        NetOnlineHelloJoin hj;
        if (!NetDecodeOnlineHelloJoin(rawPayload, rawLen, &hj)) return;
        uint64_t expectCookie = ComputeChallengeCookie(from, hj.clientNonce, hj.serverNonce);
        if (expectCookie != hj.challengeCookie) {
            RoomSendDeny(rm, from, NET_OERR_AUTH_INVALID);
            return;
        }
        uint32_t nowSec = (uint32_t)time(NULL);
        if (hj.ticket.roomId != rm->roomId ||
            !NetOnlineVerifyTicket(&hj.ticket, g_srv.cfg.clusterSecret, nowSec)) {
            RoomSendDeny(rm, from, NET_OERR_TICKET_BAD_SIG);
            return;
        }
        OnlineAccountRecord *acc = OnlineLedgerFindById(&g_srv.ledger, hj.ticket.accountId);
        if (!acc) {
            RoomSendDeny(rm, from, NET_OERR_AUTH_INVALID);
            return;
        }
        if(!CanJoinLobby(rm->phase)){
            RoomSendDeny(rm,from,NET_OERR_IN_PROGRESS);
            return;
        }
        int pIdx = (int)(hj.principalIndex % 6u);
        if (CoopPrincipalForIndex(pIdx) > acc->bankGold) {
            /* Strictly refuse offline/LAN asset injection attempts. */
            pIdx = 0;
        }

        int pid = RoomFindPeerByEp(rm, from);
        if(pid>=0 && rm->peers[pid].accountId!=acc->accountId){
            RoomSendDeny(rm,from,NET_OERR_NO_SEAT);return;
        }
        if (pid < 0) {
            /* Check if same account already occupies a seat. */
            for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
                if (rm->peers[i].occupied && rm->peers[i].accountId == acc->accountId) {
                    pid = i;
                    rm->peers[i].ep = *from;
                    break;
                }
            }
        }
        if (pid < 0) {
            if (rm->phase != 0) {
                RoomSendDeny(rm, from, NET_OERR_IN_PROGRESS);
                return;
            }
            if (RoomConnectedCount(rm) >= rm->world.roster.maxPlayers) {
                RoomSendDeny(rm, from, NET_OERR_ROOM_FULL);
                return;
            }
            CoopWorldState saved;
            SwapRoomWorld(rm, &saved);
            pid = CoopSessionJoinSeat(-1, hj.displayName[0] ? hj.displayName : acc->displayName,
                                      (int)(hj.role & 3u), pIdx);
            if (pid >= 0) CoopWorld()->players[pid].bankGold = acc->bankGold;
            RestoreRoomWorld(rm, &saved);
            if (pid < 0) {
                RoomSendDeny(rm, from, NET_OERR_ROOM_FULL);
                return;
            }
            memset(&rm->peers[pid], 0, sizeof(rm->peers[pid]));
            rm->peers[pid].occupied = 1;
            rm->peers[pid].accountId = acc->accountId;
            rm->peers[pid].ep = *from;
            rm->peers[pid].lastRecvMs = nowMs;
            GenSessionKeyAndToken(acc->accountId, rm->roomId,
                                  &rm->peers[pid].sessionKey,
                                  &rm->peers[pid].tokenLo,
                                  &rm->peers[pid].tokenHi);
            NetRecvWindowInit(&rm->peers[pid].recvWin);
            if (hj.ticket.canManage && rm->managerPid < 0) rm->managerPid = pid;
            rm->world.roster.countdownActive = 0;
            rm->world.roster.countdownSec = 0.0f;
        } else {
            rm->peers[pid].lastRecvMs = nowMs;
            rm->world.players[pid].seat = COOP_SEAT_CONNECTED;
            rm->world.players[pid].disconnectTimer = 0.0f;
        }

        RoomEnsureManager(rm);
        NetOnlineJoinOk ok;
        memset(&ok, 0, sizeof(ok));
        ok.assignedPid = pid;
        ok.roomId = rm->roomId;
        ok.matchId = rm->matchId;
        ok.configVersion = rm->world.roster.configVersion;
        ok.reconnectTokenLo = rm->peers[pid].tokenLo;
        ok.reconnectTokenHi = rm->peers[pid].tokenHi;
        ok.sessionKey = rm->peers[pid].sessionKey;
        ok.serverBankGold = acc->bankGold;
        ok.resumedMatch = (uint8_t)(rm->phase == 2 ? 1 : 0);
        ok.region = (uint8_t)rm->region;
        ok.isPublic = (uint8_t)(rm->isPublic ? 1 : 0);
        snprintf(ok.roomCode, sizeof(ok.roomCode), "%s", rm->roomCode);

        uint8_t out[128];
        size_t n = NetEncodeOnlineJoinOk(out, sizeof(out), &ok);
        if (n > 0) SendPlainPacket(&rm->sock, from, NET_OMSG_JOIN_OK, out, n);
        RoomBuildAndBroadcastRoster(rm, nowMs);
        return;
    }

    if (rawHdr.type == NET_OMSG_RECONNECT_REQ) {
        NetOnlineReconnectReq rq;
        if (!NetDecodeOnlineReconnectReq(rawPayload, rawLen, &rq)) return;
        if (rq.contentVer != NetContentVersionHash()) {
            RoomSendDeny(rm, from, NET_OERR_VERSION);
            return;
        }
        int pid = rq.pid;
        if (rq.roomId != rm->roomId || pid < 0 || pid >= COOP_MAX_PLAYERS ||
            !rm->peers[pid].occupied ||
            rm->peers[pid].accountId != rq.accountId ||
            rm->peers[pid].tokenLo != rq.reconnectTokenLo ||
            rm->peers[pid].tokenHi != rq.reconnectTokenHi ||
            !ResumeEligible(&rm->world.players[pid])) {
            RoomSendDeny(rm, from, NET_OERR_NO_SEAT);
            return;
        }
        OnlineAccountRecord *acc = OnlineLedgerFindById(&g_srv.ledger, rq.accountId);
        rm->peers[pid].ep = *from;
        rm->peers[pid].lastRecvMs = nowMs;
        NetRecvWindowInit(&rm->peers[pid].recvWin);
        rm->peers[pid].lastInputSeq = 0;
        NetActionResetRx(&rm->peers[pid].actions,rm->world.matchId,(uint32_t)rm->world.floor);
        rm->peers[pid].layoutSent=0;
        rm->peers[pid].awaitingResumeMap = (rm->phase == 2);
        rm->peers[pid].lastInputMs = 0;
        CoopInputClear(&rm->peers[pid].latestInput);
        rm->world.players[pid].seat = COOP_SEAT_CONNECTED;
        rm->world.players[pid].disconnectTimer = 0.0f;

        NetOnlineJoinOk ok;
        memset(&ok, 0, sizeof(ok));
        ok.assignedPid = pid;
        ok.roomId = rm->roomId;
        ok.matchId = rm->matchId;
        ok.configVersion = rm->world.roster.configVersion;
        ok.reconnectTokenLo = rm->peers[pid].tokenLo;
        ok.reconnectTokenHi = rm->peers[pid].tokenHi;
        ok.sessionKey = rm->peers[pid].sessionKey;
        ok.serverBankGold = acc ? acc->bankGold : rm->world.players[pid].bankGold;
        ok.resumedMatch = (uint8_t)(rm->phase == 2 ? 1 : 0);
        ok.region = (uint8_t)rm->region;
        ok.isPublic = (uint8_t)(rm->isPublic ? 1 : 0);
        snprintf(ok.roomCode, sizeof(ok.roomCode), "%s", rm->roomCode);

        uint8_t out[NET_MAX_PACKET_SIZE];
        size_t n = NetEncodeOnlineJoinOk(out, sizeof(out), &ok);
        if (n > 0) SendPlainPacket(&rm->sock, from, NET_OMSG_JOIN_OK, out, n);
        RoomBuildAndBroadcastRoster(rm, nowMs);
        NetMetricsRecordReconnect(1);
        {
            NetOnlineReceipt prevRec;
            /* Resend only committed ledger entries; a WAL intent may not have committed. */
            for(int j=g_srv.ledger.receiptCount-1;acc && j>=0;--j){
                const OnlineTxReceiptRecord *r=&g_srv.ledger.receipts[j];
                if(r->matchId!=rm->matchId || r->accountId!=rq.accountId)continue;
                memset(&prevRec,0,sizeof prevRec); prevRec.accountId=rq.accountId;prevRec.matchId=r->matchId;
                prevRec.deltaGold=r->deltaGold;prevRec.serverBankGold=acc->bankGold;prevRec.lastTxSeq=acc->lastTxSeq;
                prevRec.settled=(r->kind==COOP_TX_SETTLEMENT||r->kind==COOP_TX_REFUND);
                prevRec.survived=(r->kind==COOP_TX_SETTLEMENT && r->deltaGold>0);
                size_t rn=NetEncodeOnlineReceipt(out,sizeof out,&prevRec);
                if(rn)RoomSendReliable(rm,pid,NET_OMSG_RECEIPT_SYNC,out,rn,nowMs);
                break;
            }
        }

        if (rm->phase == 2) {
            size_t fn = NetEncodeFloorSync(out, sizeof(out), &rm->pendingFloorSync);
            if (fn > 0) RoomSendReliable(rm, pid, NET_OMSG_FLOOR_SYNC, out, fn, nowMs);
        }
        return;
    }

    /* Authenticated in-room packets */
    int pid = RoomFindPeerByEp(rm, from);
    if (pid < 0) return;

    NetPacketHeader hdr;
    const uint8_t *payload = NULL;
    size_t payloadLen = 0;
    if (!NetOnlineOpenPacket(buf, len, rm->peers[pid].sessionKey, &hdr, &payload, &payloadLen)) {
        rm->peers[pid].valStats.rejectedPackets++;
        NetMetricsRecordMacReject();
        return; /* Bad MAC tag -> silently drop forged packet */
    }
    rm->peers[pid].lastRecvMs = nowMs;

    if (hdr.flags & NET_FLAG_RELIABLE) {
        NetSendAckPacket(&rm->sock, from, hdr.seq);
    }
    if (hdr.type == NET_MSG_ACK) {
        NetReliableAck(&rm->reliable, from, hdr.ack);
        return;
    }
    if (hdr.type == NET_OMSG_PING) {
        RoomSendUnreliableSealed(rm, pid, NET_OMSG_PONG, hdr.seq, hdr.seq, payload, payloadLen);
        return;
    }

    if ((hdr.flags & NET_FLAG_RELIABLE) && !NetRecvWindowAccept(&rm->peers[pid].recvWin, hdr.seq)) {
        return;
    }

    switch (hdr.type) {
    case NET_OMSG_LEAVE:
        NetReliableClearFor(&rm->reliable, from);
        if (rm->phase==2 && rm->world.players[pid].seat==COOP_SEAT_EXTRACTED) {
            memset(&rm->peers[pid].ep,0,sizeof(rm->peers[pid].ep));
            rm->peers[pid].lastRecvMs=nowMs-ONLINE_PEER_TIMEOUT_MS-1u;
        } else if (rm->phase == 2) {
            rm->world.players[pid].seat = COOP_SEAT_DISCONNECTED;
            rm->world.players[pid].disconnectTimer = COOP_DISCONNECT_GRACE_S;
        } else {
            CoopWorldState saved;
            SwapRoomWorld(rm, &saved);
            CoopSessionLeaveSeat(pid);
            RestoreRoomWorld(rm, &saved);
            rm->peers[pid].occupied = 0;
            rm->world.roster.countdownActive = 0;
            rm->world.roster.countdownSec = 0.0f;
        }
        /* Creator leaving NEVER closes the dedicated room; transfer management immediately. */
        RoomEnsureManager(rm);
        RoomBuildAndBroadcastRoster(rm, nowMs);
        break;

    case NET_OMSG_SET_PUBLIC:
        if (pid == rm->managerPid && rm->phase == 0 && payloadLen >= 1) {
            rm->isPublic = payload[0] ? 1 : 0;
            RoomBuildAndBroadcastRoster(rm, nowMs);
        }
        break;

    case NET_OMSG_SET_RULES: {
        NetSetRules sr;
        if (pid == rm->managerPid && rm->phase == 0 && NetDecodeSetRules(payload, payloadLen, &sr)) {
            CoopWorldState saved;
            SwapRoomWorld(rm, &saved);
            CoopWorld()->roster.hostPlayerId = rm->managerPid;
            int accepted=CoopSessionSetPublicRules(rm->managerPid,(CoopMode)sr.mode,(CoopTier)sr.tier,(int)sr.maxPlayers);
            RestoreRoomWorld(rm, &saved);
            if (accepted) {
                if (sr.roomName[0]) snprintf(rm->roomName,sizeof(rm->roomName),"%s",sr.roomName);
                /* A manager may not know the old password. Blank edit means KEEP. */
                if (sr.password[0]) snprintf(rm->password,sizeof(rm->password),"%s",sr.password);
            }
            RoomBuildAndBroadcastRoster(rm, nowMs);
        }
        break;
    }

    case NET_OMSG_SET_PLAYER_CFG: {
        NetSetPlayerCfg cfg;
        if (rm->phase == 0 && NetDecodeSetPlayerCfg(payload, payloadLen, &cfg)) {
            OnlineAccountRecord *acc = OnlineLedgerFindById(&g_srv.ledger, rm->peers[pid].accountId);
            int pIdx = (int)(cfg.principalIndex % 6u);
            while (pIdx > 0 && (!acc || CoopPrincipalForIndex(pIdx) > acc->bankGold)) pIdx--;
            CoopWorldState saved;
            SwapRoomWorld(rm, &saved);
            CoopSessionSetPlayerConfig(pid, (int)(cfg.role & 3u), pIdx);
            RestoreRoomWorld(rm, &saved);
            rm->world.roster.countdownActive = 0;
            rm->world.roster.countdownSec = 0.0f;
            RoomBuildAndBroadcastRoster(rm, nowMs);
        }
        break;
    }

    case NET_OMSG_SET_READY: {
        NetSetReady sr;
        if (rm->phase == 0 && NetDecodeSetReady(payload, payloadLen, &sr)) {
            CoopWorldState saved;
            SwapRoomWorld(rm, &saved);
            int ok = CoopSessionSetReady(pid, sr.ready ? 1 : 0, sr.expectedConfigVersion);
            RestoreRoomWorld(rm, &saved);
            if (ok && !sr.ready) {
                rm->world.roster.countdownActive = 0;
                rm->world.roster.countdownSec = 0.0f;
            }
            RoomBuildAndBroadcastRoster(rm, nowMs);
        }
        break;
    }

    case NET_OMSG_START_REQ: {
        NetStartReq req;
        if (pid == rm->managerPid && rm->phase == 0 && NetDecodeStartReq(payload, payloadLen, &req)) {
            if (!req.start) {
                rm->world.roster.countdownActive = 0;
                rm->world.roster.countdownSec = 0.0f;
            } else if (RoomAllConnectedReady(rm)) {
                rm->world.roster.countdownActive = 1;
                rm->world.roster.countdownSec = HOST_COUNTDOWN_SECONDS;
            }
            RoomBuildAndBroadcastRoster(rm, nowMs);
        }
        break;
    }

    case NET_OMSG_TRANSFER_MGR:
        if (pid == rm->managerPid && payloadLen >= 1) {
            int target = (int)payload[0];
            if (target >= 0 && target < COOP_MAX_PLAYERS &&
                rm->peers[target].occupied && rm->world.players[target].seat == COOP_SEAT_CONNECTED) {
                rm->managerPid = target;
                rm->world.roster.hostPlayerId = target;
                RoomBuildAndBroadcastRoster(rm, nowMs);
            }
        }
        break;

    case NET_OMSG_MAP_VERIFY: {
        NetMapVerify mv;
        if (NetDecodeMapVerify(payload, payloadLen, &mv) &&
            mv.matchId == rm->matchId && mv.floor == rm->pendingFloorSync.floor) {
            HostMapReply decision=HostCheckMap(&mv,&rm->pendingFloorSync,
                rm->publicLayout.len,rm->peers[pid].layoutSent);
            int match=decision==HOST_ACCEPT;
            if(decision==HOST_SEND_LAYOUT){
                rm->peers[pid].layoutSent=1;
                RoomSendReliable(rm,pid,NET_OMSG_PUBLIC_LAYOUT,rm->publicLayout.bytes,rm->publicLayout.len,nowMs);
                break;
            }
            rm->peers[pid].mapVerified = 1;
            rm->peers[pid].mapVerifyOk = match;
            if (rm->peers[pid].awaitingResumeMap) {
                rm->peers[pid].awaitingResumeMap = 0;
                NetMatchControl ctrl = {0};
                ctrl.matchId = mv.matchId; ctrl.floor = mv.floor;
                ctrl.reason = match ? 0 : NET_OERR_MAP_MISMATCH;
                uint8_t bytes[64];
                size_t n = NetEncodeMatchControl(bytes, sizeof(bytes), &ctrl);
                if (n) RoomSendReliable(rm, pid, match ? NET_OMSG_MATCH_BEGIN : NET_OMSG_MATCH_ABORT, bytes, n, nowMs);
                if (!match) {
                    rm->world.players[pid].seat = COOP_SEAT_DISCONNECTED;
                    rm->world.players[pid].disconnectTimer = COOP_DISCONNECT_GRACE_S;
                }
            } else RoomCheckVerifyComplete(rm, nowMs);
        }
        break;
    }

    case NET_OMSG_ACTION_BATCH:
        if (rm->phase == 2 &&
            !rm->peers[pid].awaitingResumeMap && rm->world.players[pid].seat == COOP_SEAT_CONNECTED)
            NetActionReceive(&rm->peers[pid].actions,payload,payloadLen);
        break;
    case NET_OMSG_INPUT_BATCH: {
        NetInputBatch batch;
        if (rm->phase == 2 && rm->world.players[pid].seat==COOP_SEAT_CONNECTED && !rm->peers[pid].awaitingResumeMap && NetDecodeInputBatch(payload, payloadLen, &batch)) {
            for (uint8_t i = 0; i < batch.count; i++) {
                if ((int32_t)(batch.frames[i].seq - rm->peers[pid].lastInputSeq) > 0) {
                    CoopInputFrame f = batch.frames[i];
                    if(!NetServerValidateInput(&f, &rm->peers[pid].valStats))NetMetricsRecordSanitized(1);
                    rm->peers[pid].lastInputSeq = f.seq;
                    rm->peers[pid].lastInputMs = nowMs;
                    rm->peers[pid].latestInput = f;
                }
            }
        }
        break;
    }

    case NET_OMSG_COOP_PING: {
        NetCoopPingPacket pg;
        if (rm->phase==2 && rm->world.players[pid].seat==COOP_SEAT_CONNECTED &&
            NetDecodeCoopPing(payload, payloadLen, &pg) && pg.region==rm->world.players[pid].region) {
            pg.senderPid = (int8_t)pid;
            uint8_t out[64];
            size_t n = NetEncodeCoopPing(out, sizeof(out), &pg);
            if (n > 0) {
                for (int j = 0; j < COOP_MAX_PLAYERS; j++) {
                    if (j != pid && rm->peers[j].occupied && rm->world.players[j].seat == COOP_SEAT_CONNECTED) {
                        RoomSendReliable(rm, j, NET_OMSG_COOP_PING, out, n, nowMs);
                    }
                }
            }
        }
        break;
    }

    case NET_OMSG_VOICE_RULE:
        if (rm->phase==2 && pid==rm->managerPid && payloadLen==1 && payload[0]<=1)
            rm->voiceAttractsMonsters=payload[0];
        break;

    case NET_OMSG_VOICE_FRAME: {
        NetVoiceFramePacket vf;
        if (NetDecodeVoiceFrame(payload, payloadLen, &vf)) {
            vf.senderPid = (int8_t)pid;
            if (rm->phase != 2 || !vf.len) break;
            if (rm->voiceAttractsMonsters) {
                CoopWorldState saved;
                SwapRoomWorld(rm,&saved);
                CoopVoiceAuthoritativeEvent(pid,vf.rmsLevel,1);
                RestoreRoomWorld(rm,&saved);
            }
            uint8_t out[256];
            size_t n = NetEncodeVoiceFrame(out, sizeof(out), &vf);
            unsigned audience=CoopVoiceAudience(&rm->world,pid);
            if (n > 0) {
                for (int j = 0; j < COOP_MAX_PLAYERS; j++) {
                    if ((audience&(1u<<j)) && j != pid && rm->peers[j].occupied && rm->world.players[j].seat == COOP_SEAT_CONNECTED) {
                        RoomSendUnreliableSealed(rm, j, NET_OMSG_VOICE_FRAME, 0u, 0u, out, n);
                    }
                }
            }
        }
        break;
    }
    default: break;
    }
}

static void TickDedicatedRoom(OnlineDedicatedRoom *rm, float dt, uint32_t nowMs) {
    uint8_t buf[NET_MAX_PACKET_SIZE];
    NetEndpoint from;
    for (int iter = 0; iter < 64; iter++) {
        int n = NetTransportActiveAdapter()->recvDatagram(&rm->sock, buf, sizeof(buf), &from);
        if (n <= 0) break;
        RoomHandlePacket(rm, &from, buf, (size_t)n, nowMs);
    }
    NetReliableTickCounted(&rm->reliable,&rm->sock,nowMs,NetMetricsRecordTx);
    /* Freeze the terminal world, not the other rooms. Retry only missing receipts. */
    if(rm->pendingSettlement){
        if((uint32_t)(nowMs-rm->lastSettleAttempt)>=1000u)
            RoomSettleMatch(rm,rm->pendingSurvival,nowMs);
        return;
    }

    int rosterDirty = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (!rm->peers[i].occupied) continue;
        CoopPlayerState *p = &rm->world.players[i];
        if (p->seat == COOP_SEAT_CONNECTED &&
            (uint32_t)(nowMs - rm->peers[i].lastRecvMs) > ONLINE_PEER_TIMEOUT_MS) {
            if (rm->phase == 2) {
                p->seat = COOP_SEAT_DISCONNECTED;
                p->disconnectTimer = COOP_DISCONNECT_GRACE_S;
            } else {
                CoopWorldState saved;
                SwapRoomWorld(rm, &saved);
                CoopSessionLeaveSeat(i);
                RestoreRoomWorld(rm, &saved);
                rm->peers[i].occupied = 0;
                rm->world.roster.countdownActive = 0;
                rm->world.roster.countdownSec = 0.0f;
            }
            RoomEnsureManager(rm);
            rosterDirty = 1;
        }
    }

    /* Empty dedicated room stays alive for grace window (never killed instantly on creator exit). */
    int anySeated = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (rm->peers[i].occupied &&
            (rm->world.players[i].seat == COOP_SEAT_CONNECTED ||
             rm->world.players[i].seat == COOP_SEAT_DISCONNECTED)) {
            anySeated = 1;
            break;
        }
    }
    if (!anySeated) {
        rm->emptyTimer += dt;
        if (rm->emptyTimer >= (rm->phase==0?15.0f:ONLINE_EMPTY_REAP_S)) {
            NetTransportActiveAdapter()->closeSocket(&rm->sock);
            memset(rm, 0, sizeof(*rm));
            return;
        }
    } else {
        rm->emptyTimer = 0.0f;
    }

    if (rm->phase == 0) {
        if (rm->world.roster.countdownActive) {
            if (!RoomAllConnectedReady(rm)) {
                rm->world.roster.countdownActive = 0;
                rm->world.roster.countdownSec = 0.0f;
                rosterDirty = 1;
            } else {
                rm->world.roster.countdownSec -= dt;
                rm->rosterAccum += dt;
                if (rm->world.roster.countdownSec <= 0.0f) {
                    rm->world.roster.countdownActive = 0;
                    rm->world.roster.countdownSec = 0.0f;
                    unsigned int seed = (unsigned int)time(NULL) ^ (nowMs * 2246822519u) ^ rm->roomId;
                    if (!seed) seed = 1u;
                    RoomBeginFloorSync(rm, 1, seed, 0, nowMs);
                    return;
                }
                if (rm->rosterAccum >= 0.25f) {
                    rm->rosterAccum = 0.0f;
                    rosterDirty = 1;
                }
            }
        }
        if (rosterDirty) RoomBuildAndBroadcastRoster(rm, nowMs);
        return;
    }

    if (rm->phase == 1) {
        rm->verifyTimer -= dt;
        RoomCheckVerifyComplete(rm, nowMs);
        if (rm->phase == 1 && rm->verifyTimer <= 0.0f) {
            RoomAbortVerify(rm, NET_OERR_MAP_MISMATCH, nowMs);
        }
        return;
    }

    if (rm->phase == 2) {
        if (rosterDirty) RoomBuildAndBroadcastRoster(rm, nowMs);
        rm->simAccum += dt;
        if (rm->simAccum > 0.1f) rm->simAccum = 0.1f;

        CoopWorldState saved;
        SwapRoomWorld(rm, &saved);
        int floorTransition = 0;
        int matchSurvived = 0;
        int matchEnded = 0;

        while (rm->simAccum >= COOP_TICK_DT) {
            rm->simAccum -= COOP_TICK_DT;
            if(CoopTickReservations())RoomBuildAndBroadcastRoster(rm,nowMs);
            CoopInputFrame inputs[COOP_MAX_PLAYERS];
            float prevX[COOP_MAX_PLAYERS], prevY[COOP_MAX_PLAYERS];
            for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
                CoopInputClear(&inputs[i]);
                prevX[i] = CoopWorld()->players[i].posX;
                prevY[i] = CoopWorld()->players[i].posY;
                if (rm->peers[i].occupied && CoopWorld()->players[i].seat == COOP_SEAT_CONNECTED) {
                    if (!rm->peers[i].awaitingResumeMap && (uint32_t)(nowMs - rm->peers[i].lastInputMs) <= 180u)
                        inputs[i] = rm->peers[i].latestInput;
                    else
                        inputs[i].focusLost = 1;
                    rm->peers[i].latestInput.turnYawDelta = 0.0f;
                    rm->peers[i].latestInput.turnPitchDelta = 0.0f;
                    NetActionStep(&rm->peers[i].actions,&inputs[i]);
                }
            }
            double before=ServerClockMs();
            CoopSimStep(inputs, COOP_TICK_DT);
            NetMetricsRecordSimTickMs(ServerClockMs()-before);

            /* Post-step bounds verification (section 09.3). */
            for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
                if (!rm->peers[i].occupied || CoopWorld()->players[i].seat != COOP_SEAT_CONNECTED) continue;
                if (CoopWorld()->special.relocatedAt[i]!=CoopWorld()->tickCount && !NetServerCheckStepBounds(prevX[i], prevY[i],
                                              CoopWorld()->players[i].posX,
                                              CoopWorld()->players[i].posY,
                                              COOP_TICK_DT, &rm->peers[i].valStats)) {
                    CoopWorld()->players[i].posX = prevX[i];
                    CoopWorld()->players[i].posY = prevY[i];
                    NetMetricsRecordCorrection(1);
                }
            }

            /* Personal early extraction / Endless 5-floor node cashout ledger sync. */
            for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
                CoopPlayerState *p = &CoopWorld()->players[i];
                if (rm->peers[i].occupied && p->personalSettled && p->personalExtractedPayout >= 0 &&
                    !OnlineLedgerHasCommittedTx(&g_srv.ledger,rm->matchId,CoopWorld()->floor,COOP_TX_SETTLEMENT,rm->peers[i].accountId)) {
                    int32_t balAfter = p->bankGold;
                    if (NetRecoveryAppendSettlement(rm->matchId,CoopWorld()->floor,rm->peers[i].accountId,p->personalExtractedPayout) &&
                        OnlineLedgerCommitTx(&g_srv.ledger, rm->matchId, CoopWorld()->floor,
                                             COOP_TX_SETTLEMENT, rm->peers[i].accountId, 2u,
                                             p->personalExtractedPayout, &balAfter)) {
                        p->bankGold = balAfter;
                        RoomSendReceipt(rm,i,p->personalExtractedPayout,1,1,nowMs);
                    }
                }
            }

            if (CoopWorld()->floorPhase == COOP_TRANS_MATCH_WON || CoopWorld()->floorPhase == COOP_TRANS_ALL_EXTRACTED) {
                matchEnded = 1;
                matchSurvived = 1;
                break;
            }
            if (CoopWorld()->floorPhase == COOP_TRANS_MATCH_FAILED) {
                matchEnded = 1;
                matchSurvived = 0;
                break;
            }
            if (CoopWorld()->floorPhase == COOP_TRANS_READY_NEXT) {
                floorTransition = 1;
                break;
            }
        }
        RestoreRoomWorld(rm, &saved);

        if (matchEnded) {
            RoomSettleMatch(rm, matchSurvived, nowMs);
            return;
        }
        if (floorTransition) {
            int nextFloor = rm->world.floor + 1;
            unsigned int nextSeed = HashMix32(rm->world.seed ^ ((uint32_t)nextFloor * 0x9E3779B9u));
            if (!nextSeed) nextSeed = (uint32_t)nextFloor;
            NetRecoveryAppendCheckpoint(rm->matchId, nextFloor, nextSeed,
                                        (uint8_t)rm->world.roster.mode, (uint8_t)rm->world.roster.tier);
            RoomBeginFloorSync(rm, nextFloor, nextSeed, 1, nowMs);
        }

        rm->snapAccum += dt;
        if (rm->snapAccum >= (1.0f / ONLINE_SNAPSHOT_HZ)) {
            rm->snapAccum = 0.0f;
            RoomSendSnapshots(rm);
        }
    }
}

/* ==================== Regional Directory Handler ==================== */
static OnlineDedicatedRoom *FindRoomByCodeOrId(uint32_t roomId, const char *roomCode) {
    char norm[NET_ONLINE_CODE_BUF];
    NetOnlineNormalizeRoomCode(roomCode, norm);
    for (int i = 0; i < NET_ONLINE_MAX_INSTANCES; i++) {
        if (!g_srv.rooms[i].active) continue;
        if (roomId != 0u && g_srv.rooms[i].roomId == roomId) return &g_srv.rooms[i];
        if (norm[0] && strcmp(g_srv.rooms[i].roomCode, norm) == 0) return &g_srv.rooms[i];
    }
    return NULL;
}

static void FillCreateResponse(NetOnlineCreateResp *reply, OnlineDedicatedRoom *rm,
                               uint32_t accountId, uint32_t nowSec) {
    reply->ok = 1;
    reply->errCode = NET_OERR_NONE;
    reply->roomId = rm->roomId;
    reply->gamePort = rm->sock.boundPort;
    reply->region = (uint8_t)rm->region;
    reply->isPublic = (uint8_t)rm->isPublic;
    snprintf(reply->roomCode, sizeof(reply->roomCode), "%s", rm->roomCode);

    reply->ticket.roomId = rm->roomId;
    reply->ticket.accountId = accountId;
    reply->ticket.issuedUnixSec = nowSec;
    reply->ticket.expireUnixSec = nowSec + NET_ONLINE_TICKET_TTL_S;
    reply->ticket.canManage = 1;
    reply->ticket.isReconnect = 0;
    reply->ticket.macTag = NetOnlineSignTicket(&reply->ticket, g_srv.cfg.clusterSecret);
}

static void HandleDirectoryPacket(const NetEndpoint *from, const uint8_t *buf, size_t len, uint32_t nowMs) {
    NetPacketHeader hdr;
    if (!NetDecodeHeader(buf, len, &hdr)) return;
    if(nowMs-g_srv.directoryWindow>=1000u){
        g_srv.directoryWindow=nowMs;g_srv.directoryTotal=0;
    }
    uint32_t endpoint=from->ipv4HostOrder^(from->port*2654435761u);
    if (++g_srv.directoryTotal>1024u ||
        (hdr.type==NET_OMSG_DIR_LIST_REQ && !NetRateLimiterAllow(&g_srv.refresh,endpoint,nowMs,0))) {
        NetMetricsRecordRateLimit();
        uint8_t errBuf[8] = { (uint8_t)NET_OERR_RATE_LIMITED };
        SendPlainPacket(&g_srv.dirSock, from, NET_OMSG_DIR_ERROR, errBuf, 1);
        return;
    }

    const uint8_t *payload = buf + NET_HEADER_SIZE;
    size_t payloadLen = hdr.payloadLen;
    uint32_t nowSec = (uint32_t)time(NULL);
    uint8_t out[NET_MAX_PACKET_SIZE];

    switch (hdr.type) {
    case NET_OMSG_AUTH_REQ: {
        NetOnlineAuthReq req;
        if (!NetDecodeOnlineAuthReq(payload, payloadLen, &req)) return;
        NetOnlineAuthResp resp;
        memset(&resp, 0, sizeof(resp));
        if (req.protoVer != CANITY_ONLINE_PROTO_VER || req.contentVer != NetContentVersionHash()) {
            resp.ok = 0; resp.errCode = NET_OERR_VERSION;
        } else {
            OnlineAccountRecord *rec = NULL;
            if (OnlineLedgerAuthOrCreate(&g_srv.ledger, req.accountId, req.accountSecret,
                                         req.displayName, nowSec, &rec)) {
                resp.ok = 1;
                resp.errCode = NET_OERR_NONE;
                resp.accountId = rec->accountId;
                resp.accountSecret = rec->accountSecret;
                resp.sessionToken = rec->sessionToken;
                resp.serverBankGold = rec->bankGold;
                resp.serverUnixSec = nowSec;
                snprintf(resp.displayName, sizeof(resp.displayName), "%s", rec->displayName);
            } else {
                resp.ok = 0; resp.errCode = NET_OERR_AUTH_INVALID;
            if(!NetRateLimiterAllow(&g_srv.failures,endpoint,nowMs,1)){
                resp.errCode=NET_OERR_RATE_LIMITED;NetMetricsRecordRateLimit();
            }
            }
        }
        size_t n = NetEncodeOnlineAuthResp(out, sizeof(out), &resp);
        if (n > 0) SendPlainPacket(&g_srv.dirSock, from, NET_OMSG_AUTH_RESP, out, n);
        break;
    }

    case NET_OMSG_DIR_LIST_REQ: {
        NetOnlineListReq req;
        if (!NetDecodeOnlineListReq(payload, payloadLen, &req)) return;
        NetOnlineListResp resp;
        memset(&resp, 0, sizeof(resp));
        resp.echoTimeMs = req.clientTimeMs;
        for (int i = 0; i < NET_ONLINE_MAX_INSTANCES && resp.count < NET_ONLINE_MAX_LIST_ROOMS; i++) {
            const OnlineDedicatedRoom *rm = &g_srv.rooms[i];
            if (!rm->active || !rm->isPublic) continue;
            int pCount = RoomConnectedCount(rm);
            if (req.regionFilter != NET_REGION_ALL && (uint8_t)rm->region != req.regionFilter) continue;
            if (req.modeFilter == 1 && rm->world.roster.mode != COOP_MODE_NORMAL) continue;
            if (req.modeFilter == 2 && rm->world.roster.mode != COOP_MODE_ENDLESS) continue;
            if (req.tierFilter >= 1 && req.tierFilter <= 4 &&
                (int)rm->world.roster.tier != (int)(req.tierFilter - 1)) continue;
            if (req.onlyHasSlot && (pCount >= rm->world.roster.maxPlayers || rm->phase != 0)) continue;

            NetOnlineRoomEntry *e = &resp.entries[resp.count++];
            memset(e, 0, sizeof(*e));
            e->roomId = rm->roomId;
            e->gamePort = rm->sock.boundPort;
            e->contentVer = NetContentVersionHash();
            e->region = (uint8_t)rm->region;
            e->mode = (uint8_t)rm->world.roster.mode;
            e->tier = (uint8_t)rm->world.roster.tier;
            e->playerCount = (uint8_t)pCount;
            e->maxPlayers = (uint8_t)rm->world.roster.maxPlayers;
            e->hasPassword = (uint8_t)(rm->password[0] != '\0' ? 1 : 0);
            e->inMatch = (uint8_t)(rm->phase == 2 ? 1 : 0);
            snprintf(e->roomCode, sizeof(e->roomCode), "%s", rm->roomCode);
            snprintf(e->roomName, sizeof(e->roomName), "%s", rm->roomName);
            const char *mgr = (rm->managerPid >= 0 && rm->managerPid < COOP_MAX_PLAYERS)
                              ? rm->world.players[rm->managerPid].name : "DEDICATED";
            snprintf(e->managerName, sizeof(e->managerName), "%s", mgr[0] ? mgr : "DEDICATED");
        }
        size_t n = NetEncodeOnlineListResp(out, sizeof(out), &resp);
        if (n > 0) SendPlainPacket(&g_srv.dirSock, from, NET_OMSG_DIR_LIST_RESP, out, n);
        break;
    }

    case NET_OMSG_DIR_CREATE_REQ: {
        NetOnlineCreateReq req;
        if (!NetDecodeOnlineCreateReq(payload, payloadLen, &req)) return;
        NetOnlineCreateResp resp;
        memset(&resp, 0, sizeof(resp));
        if (req.contentVer != NetContentVersionHash()) {
            resp.ok = 0; resp.errCode = NET_OERR_VERSION;
        } else if (!OnlineLedgerFindSession(&g_srv.ledger, req.accountId, req.sessionToken, nowSec)) {
            resp.ok = 0; resp.errCode = NET_OERR_AUTH_INVALID;
            if(!NetRateLimiterAllow(&g_srv.failures,endpoint,nowMs,1)){
                resp.errCode=NET_OERR_RATE_LIMITED;NetMetricsRecordRateLimit();
            }
        } else if(!NetRateLimiterAllow(&g_srv.creates,req.accountId,nowMs,1)){
            resp.errCode=NET_OERR_RATE_LIMITED;NetMetricsRecordRateLimit();
        } else {
            for(int i=0;i<NET_ONLINE_MAX_INSTANCES;i++){
                OnlineDedicatedRoom *rm=&g_srv.rooms[i];
                if(OwnsActiveRoom(rm->active,rm->creatorId,req.accountId)){
                    FillCreateResponse(&resp,rm,req.accountId,nowSec);
                    goto send_create_result;
                }
            }
            int slot = -1;
            for (int i = 0; i < NET_ONLINE_MAX_INSTANCES; i++) {
                if (!g_srv.rooms[i].active) { slot = i; break; }
            }
            if (slot < 0) {
                resp.ok = 0; resp.errCode = NET_OERR_NO_INSTANCE;
            } else {
                OnlineDedicatedRoom *rm = &g_srv.rooms[slot];
                memset(rm, 0, sizeof(*rm));
                uint16_t port = (uint16_t)(g_srv.cfg.gamePortBase + slot);
                if (!NetTransportActiveAdapter()->openSocket(&rm->sock, port, 0, 0)) {
                    resp.ok = 0; resp.errCode = NET_OERR_NO_INSTANCE;
                } else {
                    rm->active = 1;
                    rm->roomId = ++g_srv.nextRoomId;
                    rm->region = (req.region >= NET_REGION_CN_EAST && req.region < NET_REGION_COUNT)
                                 ? (NetOnlineRegion)req.region : g_srv.cfg.defaultRegion;
                    rm->isPublic = req.isPublic ? 1 : 0; /* Private by default */
                    rm->managerPid = -1;
                    for (uint32_t tries = 0; tries < 16; tries++) {
                        NetOnlineGenerateRoomCode(nowMs ^ (rm->roomId * 2654435761u) ^ tries, rm->roomCode);
                        if (!FindRoomByCodeOrId(0u, rm->roomCode) ||
                            FindRoomByCodeOrId(0u, rm->roomCode) == rm) break;
                    }
                    snprintf(rm->roomName, sizeof(rm->roomName), "%s",
                             req.roomName[0] ? req.roomName : "CANITY ONLINE");
                    snprintf(rm->password, sizeof(rm->password), "%s", req.password);
                    NetReliableInit(&rm->reliable);

                    CoopWorldState saved;
                    SwapRoomWorld(rm, &saved);
                    CoopSessionCreate((CoopMode)(req.mode == COOP_MODE_ENDLESS ? COOP_MODE_ENDLESS : COOP_MODE_NORMAL),
                                      (CoopTier)(req.tier < COOP_TIER_COUNT ? req.tier : COOP_TIER_2),
                                      (req.maxPlayers >= 2 && req.maxPlayers <= 4) ? req.maxPlayers : 4,
                                      nowMs ^ rm->roomId);
                    RestoreRoomWorld(rm, &saved);

                    rm->creatorId=req.accountId;
                    FillCreateResponse(&resp,rm,req.accountId,nowSec);
                }
            }
        }
        send_create_result: ;
        size_t n = NetEncodeOnlineCreateResp(out, sizeof(out), &resp);
        if (n > 0) SendPlainPacket(&g_srv.dirSock, from, NET_OMSG_DIR_CREATE_RESP, out, n);
        break;
    }

    case NET_OMSG_DIR_LOOKUP_REQ: {
        NetOnlineLookupReq req;
        if (!NetDecodeOnlineLookupReq(payload, payloadLen, &req)) return;
        NetOnlineLookupResp resp;
        memset(&resp, 0, sizeof(resp));
        if (req.contentVer != NetContentVersionHash()) {
            resp.ok = 0; resp.errCode = NET_OERR_VERSION;
        } else if (!OnlineLedgerFindSession(&g_srv.ledger, req.accountId, req.sessionToken, nowSec)) {
            resp.ok = 0; resp.errCode = NET_OERR_AUTH_INVALID;
            if(!NetRateLimiterAllow(&g_srv.failures,endpoint,nowMs,1)){
                resp.errCode=NET_OERR_RATE_LIMITED;NetMetricsRecordRateLimit();
            }
        } else {
            if(!NetRateLimiterAllow(&g_srv.perAccount,req.accountId,nowMs,1)){
                NetMetricsRecordRateLimit();resp.errCode=NET_OERR_RATE_LIMITED;
                size_t written=NetEncodeOnlineLookupResp(out,sizeof out,&resp);
                if(written)SendPlainPacket(&g_srv.dirSock,from,NET_OMSG_DIR_LOOKUP_RESP,out,written);
                return;
            }
            OnlineDedicatedRoom *rm = FindRoomByCodeOrId(req.roomId, req.roomCode);
            if (!rm) {
                resp.ok = 0; resp.errCode = NET_OERR_ROOM_NOT_FOUND;
            } else if (rm->password[0] && strcmp(rm->password, req.password) != 0) {
                resp.ok = 0; resp.errCode = NET_OERR_PASSWORD;
            } else if (rm->phase != 0) {
                resp.ok = 0; resp.errCode = NET_OERR_IN_PROGRESS;
            } else if (RoomConnectedCount(rm) >= rm->world.roster.maxPlayers) {
                resp.ok = 0; resp.errCode = NET_OERR_ROOM_FULL;
            } else {
                resp.ok = 1;
                resp.errCode = NET_OERR_NONE;
                resp.roomId = rm->roomId;
                resp.gamePort = rm->sock.boundPort;
                resp.region = (uint8_t)rm->region;
                resp.isPublic = (uint8_t)rm->isPublic;
                snprintf(resp.roomCode, sizeof(resp.roomCode), "%s", rm->roomCode);
                snprintf(resp.roomName, sizeof(resp.roomName), "%s", rm->roomName);

                resp.ticket.roomId = rm->roomId;
                resp.ticket.accountId = req.accountId;
                resp.ticket.issuedUnixSec = nowSec;
                resp.ticket.expireUnixSec = nowSec + NET_ONLINE_TICKET_TTL_S;
                resp.ticket.canManage = 0;
                resp.ticket.isReconnect = 0;
                resp.ticket.macTag = NetOnlineSignTicket(&resp.ticket, g_srv.cfg.clusterSecret);
            }
        }
        size_t n = NetEncodeOnlineLookupResp(out, sizeof(out), &resp);
        if (n > 0) SendPlainPacket(&g_srv.dirSock, from, NET_OMSG_DIR_LOOKUP_RESP, out, n);
        break;
    }
    default: break;
    }
}

/* ==================== Public Dedicated Hub API ==================== */
int OnlineServerStart(const OnlineServerConfig *cfg) {
    memset(&g_srv, 0, sizeof(g_srv));
    if (cfg) g_srv.cfg = *cfg;
    if (!g_srv.cfg.dirPort) g_srv.cfg.dirPort = NET_ONLINE_DIR_PORT;
    if (!g_srv.cfg.gamePortBase) g_srv.cfg.gamePortBase = NET_ONLINE_GAME_PORT_BASE;
    if (g_srv.cfg.defaultRegion < NET_REGION_CN_EAST || g_srv.cfg.defaultRegion >= NET_REGION_COUNT) {
        g_srv.cfg.defaultRegion = NET_REGION_CN_EAST;
    }
    if (!g_srv.cfg.clusterSecret) {
        g_srv.cfg.clusterSecret = 0x434E545932363033ull ^ ((uint64_t)time(NULL) << 16);
    }

    if (!NetTransportActiveAdapter()->init()) return 0;
    if (!NetTransportActiveAdapter()->openSocket(&g_srv.dirSock, g_srv.cfg.dirPort, 0, 1)) {
        return 0;
    }

    OnlineLedgerInit(&g_srv.ledger, g_srv.cfg.dataDir);
    NetRecoveryInit(g_srv.cfg.dataDir);
    NetRecoveryReplayOnBoot(&g_srv.ledger, NULL);
    NetMetricsInit();
    NetRateLimiterInit(&g_srv.refresh);
    NetRateLimiterInit(&g_srv.creates);
    NetRateLimiterInit(&g_srv.failures);
    NetRateLimiterInit(&g_srv.perAccount);
    g_srv.nextRoomId = 1000u;
    g_srv.running = 1;
    return 1;
}

void OnlineServerTick(float dt) {
    if (!g_srv.running) return;
    double frameStart=ServerClockMs();
    uint32_t nowMs = NetNowMs();

    uint8_t buf[NET_MAX_PACKET_SIZE];
    NetEndpoint from;
    for (int iter = 0; iter < 64; iter++) {
        int n = NetTransportActiveAdapter()->recvDatagram(&g_srv.dirSock, buf, sizeof(buf), &from);
        if (n <= 0) break;
        NetDirectoryBytes((size_t)n,0);
        HandleDirectoryPacket(&from, buf, (size_t)n, nowMs);
    }

    int activeRooms = 0, activePlayers = 0;
    for (int i = 0; i < NET_ONLINE_MAX_INSTANCES; i++) {
        if (g_srv.rooms[i].active) {
            OnlineDedicatedRoom *rm=&g_srv.rooms[i];
            if(rm->phase && !PinRoom(rm,0))continue;
            TickDedicatedRoom(rm,dt,nowMs);
            UnpinRoom(rm);
            if(!rm->active || !rm->phase)RoomImageRelease(&g_roomImages[i]);
            if (g_srv.rooms[i].active) {
                activeRooms++;
                activePlayers += RoomConnectedCount(&g_srv.rooms[i]);
            }
        }
    }
    double frame=ServerClockMs()-frameStart;
    NetFrameSample(frame,dt*1000>frame?dt*1000-frame:0);
    NetMetricsUpdateGauges(activeRooms, activePlayers, 0, (double)dt);
}

void OnlineServerShutdown(void) {
    if(g_pinned)UnpinRoom(g_pinned);
    for(int i=0;i<NET_ONLINE_MAX_INSTANCES;i++)RoomImageRelease(&g_roomImages[i]);
    RoomImageRelease(&g_processImage);RoomImageRelease(&g_initialImage);
    if (!g_srv.running) return;
    for (int i = 0; i < NET_ONLINE_MAX_INSTANCES; i++) {
        if (g_srv.rooms[i].active) {
            NetTransportActiveAdapter()->closeSocket(&g_srv.rooms[i].sock);
        }
    }
    NetTransportActiveAdapter()->closeSocket(&g_srv.dirSock);
    NetTransportActiveAdapter()->shutdown();
    memset(&g_srv, 0, sizeof(g_srv));
}

int OnlineServerActiveRoomCount(void) {
    int n = 0;
    for (int i = 0; i < NET_ONLINE_MAX_INSTANCES; i++) if (g_srv.rooms[i].active) n++;
    return n;
}

int OnlineServerConnectedPlayerCount(void) {
    int n = 0;
    for (int i = 0; i < NET_ONLINE_MAX_INSTANCES; i++) {
        if (g_srv.rooms[i].active) n += RoomConnectedCount(&g_srv.rooms[i]);
    }
    return n;
}

uint16_t OnlineServerDirPort(void) {
    return g_srv.dirSock.boundPort;
}
