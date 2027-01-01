#include "network/net_public_layout.h"
#include "network/net_action_stream.h"
#include "network/net_visible_actors.h"
/* CANITY 2.6.0 Connection (C3 Online)
 * Client state machine for directory auth, cross-network handshake, dedicated
 * room lobby/match sync, manager migration awareness, and 120s reconnect. */

#include "network/net_resume_clock.h"
#include "network/net_online.h"
#include "network/net_transport_adapter.h"
#include "network/net_interp_opt.h"
#include "network/net_steam_adapter.h"
#include "coop/coop_pressure.h"
#include "coop/coop_session.h"
#include "coop/coop_sim.h"
#include "coop/coop_immersion.h"
#include "common.h"
#include "state.h"
#include "entity.h"
#include "loop_api.h"
#include "loop_private.h"
#include "present_api.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

#define ONLINE_CLI_AUTH_TIMEOUT_S    4.0f
#define ONLINE_CLI_CONN_TIMEOUT_S    5.5f
#define ONLINE_CLI_HEARTBEAT_MS      1000u
#define ONLINE_CLI_PEER_TIMEOUT_MS   9000u
#define ONLINE_CLI_INPUT_HZ          60.0f

typedef struct {
    int                  initialized;
    NetOnlineState       state;
    OnlineClientIdentity id;

    /* Directory connection */
    NetUdpSocket         dirSock;
    NetEndpoint          dirEp;
    uint64_t             sessionToken;
    int32_t              serverBankGold;
    int                  authenticated;
    float                authTimer;
    int                  listMaxPingFilter;
    NetOnlineListedRoom  listRooms[NET_ONLINE_MAX_LIST_ROOMS];
    int                  listCount;

    /* Dedicated room connection */
    NetUdpSocket         gameSock;
    NetEndpoint          gameEp;
    NetReliableQueue     reliable;
    NetRecvWindow        recvWin;
    uint64_t             sessionKey;
    int                  localPid;
    uint32_t             roomId;
    NetJoinTicket        pendingTicket;
    uint32_t             clientNonce;
    int                  handshakeStage; /* 0=none, 1=hello_sent, 2=join_sent */
    float                connTimer;
    uint32_t             lastRecvMs;
    uint32_t             lastPingSendMs;
    int                  lastRttMs;

    /* Roster & gameplay sync */
    NetOnlineRoster      roster;
    int                  lastManagerPid;
    uint32_t             inputSeq;
    CoopInputFrame       inputHist[NET_INPUT_REDUNDANCY];
    int                  inputHistCount;
    float                inputAccum;
    uint32_t             lastSnapTick, lastVisibleTick;
    NetFloorSync clientLayout;int needLayout;
    NetActionTx actionTx;
    NetInterpBuffer      interpBuf;
    NetFieldCursor fieldCursor;

    /* Status banner */
    char                 statusEn[160];
    char                 statusZh[160];
    int                  statusErr;
} OnlineClientState;

static OnlineClientState g_on;

static void SetOnlineStatus(int isErr, const char *en, const char *zh) {
    g_on.statusErr = isErr;
    snprintf(g_on.statusEn, sizeof(g_on.statusEn), "%s", en ? en : "");
    snprintf(g_on.statusZh, sizeof(g_on.statusZh), "%s", zh ? zh : "");
    uiDirty = 1;
}

static void SetOnlineErrorMsg(NetOnlineError err) {
    switch (err) {
    case NET_OERR_VERSION:
        SetOnlineStatus(1, "Version mismatch with online server.", "与公网服务器协议或内容版本不一致。");
        break;
    case NET_OERR_AUTH_INVALID:
        SetOnlineStatus(1, "Online session expired. Re-authenticating...", "公网会话已失效，请重新连接目录服务。");
        break;
    case NET_OERR_RATE_LIMITED:
        SetOnlineStatus(1, "Too many requests. Please wait a moment.", "请求过于频繁（含房间码限流），请稍后再试。");
        break;
    case NET_OERR_ROOM_NOT_FOUND:
        SetOnlineStatus(1, "Room code not found or already closed.", "未找到该房间码，或房间已结束。");
        break;
    case NET_OERR_PASSWORD:
        SetOnlineStatus(1, "Wrong room password.", "私密房间密码错误。");
        break;
    case NET_OERR_ROOM_FULL:
        SetOnlineStatus(1, "Online room is full.", "该公网房间人数已满。");
        break;
    case NET_OERR_IN_PROGRESS:
        SetOnlineStatus(1, "Match already started (mid-run join disabled).", "对局已开始（首版不开放局中陌生人补位）。");
        break;
    case NET_OERR_TICKET_EXPIRED:
    case NET_OERR_TICKET_BAD_SIG:
        SetOnlineStatus(1, "Join ticket expired or invalid. Try again.", "入房凭证已过期或校验失败，请重试。");
        break;
    case NET_OERR_NO_INSTANCE:
        SetOnlineStatus(1, "No dedicated server instance available in this region.", "该地区暂无空闲专服实例，请切换地区或稍后重试。");
        break;
    case NET_OERR_NO_SEAT:
        OnlineIdentityClearResume(&g_on.id);
        SetOnlineStatus(1, "Reconnect seat expired (120s) or room closed.", "公网重连席位已超 120 秒或房间已关闭。");
        break;
    case NET_OERR_FUNDS_LOW:
    case NET_OERR_OFFLINE_ASSET:
        SetOnlineStatus(1, "Server rejected principal exceeding online ledger balance.", "服务端校验拒绝：携带本金不得超过公网账本余额（禁止离线资产带入）。");
        break;
    case NET_OERR_MAP_MISMATCH:
        SetOnlineStatus(1, "Map digest verification failed; returned to lobby without charging.", "地图摘要校验失败：已退回准备室，未扣除本金。");
        break;
    default:
        SetOnlineStatus(1, "Online request rejected by server.", "公网服务端拒绝了请求。");
        break;
    }
}

static void SendDirPlain(uint8_t type, const void *payload, size_t len) {
    if (!g_on.dirSock.valid) return;
    NetPacketHeader hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.magic = CANITY_NET_MAGIC;
    hdr.protoVer = (uint16_t)CANITY_ONLINE_PROTO_VER;
    hdr.type = type;
    hdr.flags = NET_FLAG_UNRELIABLE;
    uint8_t pkt[NET_MAX_PACKET_SIZE];
    size_t n = NetEncodePacket(pkt, sizeof(pkt), &hdr, payload, len);
    if (n > 0) NetTransportActiveAdapter()->sendDatagram(&g_on.dirSock, &g_on.dirEp, pkt, n);
}

static void SendGamePlain(uint8_t type, const void *payload, size_t len) {
    if (!g_on.gameSock.valid) return;
    NetPacketHeader hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.magic = CANITY_NET_MAGIC;
    hdr.protoVer = (uint16_t)CANITY_ONLINE_PROTO_VER;
    hdr.type = type;
    hdr.flags = NET_FLAG_UNRELIABLE;
    uint8_t pkt[NET_MAX_PACKET_SIZE];
    size_t n = NetEncodePacket(pkt, sizeof(pkt), &hdr, payload, len);
    if (n > 0) NetTransportActiveAdapter()->sendDatagram(&g_on.gameSock, &g_on.gameEp, pkt, n);
}

static void SendGameReliableSealed(uint8_t type, const void *payload, size_t len, uint32_t nowMs) {
    if (!g_on.gameSock.valid || g_on.sessionKey == 0ull) return;
    NetPacketHeader hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.magic = CANITY_NET_MAGIC;
    hdr.protoVer = (uint16_t)CANITY_ONLINE_PROTO_VER;
    hdr.type = type;
    hdr.flags = NET_FLAG_RELIABLE;
    hdr.seq = g_on.reliable.nextSeq++;
    if (hdr.seq == 0u) hdr.seq = g_on.reliable.nextSeq++;

    uint8_t pkt[NET_MAX_PACKET_SIZE];
    size_t n = NetOnlineSealPacket(pkt, sizeof(pkt), g_on.sessionKey, &hdr, payload, len);
    if (n == 0) return;

    int slot = -1;
    for (int i = 0; i < NET_RELIABLE_SLOTS; i++) {
        if (!g_on.reliable.entries[i].used) { slot = i; break; }
    }
    if (slot < 0) slot = 0;
    NetReliableEntry *e = &g_on.reliable.entries[slot];
    e->used = 1;
    e->to = g_on.gameEp;
    e->seq = hdr.seq;
    e->lastSendMs = nowMs;
    e->retries = 0;
    e->len = n;
    memcpy(e->packet, pkt, n);
    NetTransportActiveAdapter()->sendDatagram(&g_on.gameSock, &e->to, e->packet, e->len);
}

static void SendGameUnreliableSealed(uint8_t type, uint32_t seq, uint32_t ack,
                                     const void *payload, size_t len) {
    if (!g_on.gameSock.valid || g_on.sessionKey == 0ull) return;
    NetPacketHeader hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.magic = CANITY_NET_MAGIC;
    hdr.protoVer = (uint16_t)CANITY_ONLINE_PROTO_VER;
    hdr.type = type;
    hdr.flags = NET_FLAG_UNRELIABLE;
    hdr.seq = seq;
    hdr.ack = ack;
    uint8_t pkt[NET_MAX_PACKET_SIZE];
    size_t n = NetOnlineSealPacket(pkt, sizeof(pkt), g_on.sessionKey, &hdr, payload, len);
    if (n > 0) NetTransportActiveAdapter()->sendDatagram(&g_on.gameSock, &g_on.gameEp, pkt, n);
}

static void OnlineSendPingHook(CoopPingKind kind, CoopRegion region, float x, float y) {
    if (!NetOnlineInRoom() || g_on.sessionKey == 0ull) return;
    NetCoopPingPacket pg;
    pg.senderPid = (int8_t)g_on.localPid;
    pg.kind = (uint8_t)kind;
    pg.region = (uint8_t)region;
    pg.x = x; pg.y = y;
    uint8_t out[64];
    size_t n = NetEncodeCoopPing(out, sizeof(out), &pg);
    if (n > 0) SendGameReliableSealed(NET_OMSG_COOP_PING, out, n, NetNowMs());
}

static void OnlineSendVoiceHook(uint8_t rmsLevel, const uint8_t *ulaw160, size_t len) {
    if (!NetOnlineInRoom() || g_on.sessionKey == 0ull || !ulaw160 || len == 0) return;
    NetVoiceFramePacket vf;
    vf.senderPid = (int8_t)g_on.localPid;
    vf.rmsLevel = rmsLevel;
    vf.len = (uint16_t)(len > 160u ? 160u : len);
    memcpy(vf.data, ulaw160, vf.len);
    uint8_t out[256];
    size_t n = NetEncodeVoiceFrame(out, sizeof(out), &vf);
    if (n > 0) SendGameUnreliableSealed(NET_OMSG_VOICE_FRAME, 0u, 0u, out, n);
}

static void BeginDedicatedHandshake(uint32_t roomId, uint16_t gamePort, const NetJoinTicket *ticket) {
    if (g_on.gameSock.valid) NetTransportActiveAdapter()->closeSocket(&g_on.gameSock);
    if (!NetTransportActiveAdapter()->openSocket(&g_on.gameSock, 0, 0, 0)) {
        SetOnlineStatus(1, "Failed to open local UDP socket for dedicated server.", "无法打开本地公网连接端口。");
        return;
    }
    NetReliableInit(&g_on.reliable);
    NetRecvWindowInit(&g_on.recvWin);

    g_on.gameEp.ipv4HostOrder = g_on.dirEp.ipv4HostOrder;
    g_on.gameEp.port = gamePort;
    g_on.roomId = roomId;
    g_on.pendingTicket = *ticket;
    g_on.sessionKey = 0ull;
    g_on.localPid = -1;
    g_on.lastManagerPid = -1;
    g_on.clientNonce = NetNowMs() ^ (roomId * 2654435761u) ^ 0x2603u;
    if (!g_on.clientNonce) g_on.clientNonce = 1u;
    g_on.handshakeStage = 1;
    g_on.state = ONLINE_STATE_HANDSHAKE;
    g_on.connTimer = ONLINE_CLI_CONN_TIMEOUT_S;
    g_on.lastRecvMs = NetNowMs();

    NetOnlineHelloReq req;
    req.clientNonce = g_on.clientNonce;
    req.accountId = g_on.id.accountId;
    req.roomId = roomId;
    req.contentVer = NetContentVersionHash();
    uint8_t out[64];
    size_t n = NetEncodeOnlineHelloReq(out, sizeof(out), &req);
    if (n > 0) SendGamePlain(NET_OMSG_HELLO_REQ, out, n);
    SetOnlineStatus(0, "Performing cross-network handshake with dedicated server...", "正在与公网专服执行跨网安全握手...");
}

static void HandleDirPacket(const uint8_t *buf, size_t len, uint32_t nowMs) {
    NetPacketHeader hdr;
    if (!NetDecodeHeader(buf, len, &hdr)) return;
    const uint8_t *payload = buf + NET_HEADER_SIZE;
    size_t payloadLen = hdr.payloadLen;

    switch (hdr.type) {
    case NET_OMSG_DIR_ERROR:
        if (payloadLen >= 1) SetOnlineErrorMsg((NetOnlineError)payload[0]);
        break;

    case NET_OMSG_AUTH_RESP: {
        NetOnlineAuthResp resp;
        if (!NetDecodeOnlineAuthResp(payload, payloadLen, &resp)) return;
        if (!resp.ok) {
            g_on.authenticated = 0;
            g_on.state = ONLINE_STATE_OFFLINE;
            SetOnlineErrorMsg((NetOnlineError)resp.errCode);
            return;
        }
        g_on.id.accountId = resp.accountId;
        g_on.id.accountSecret = resp.accountSecret;
        if (resp.displayName[0]) snprintf(g_on.id.displayName, sizeof(g_on.id.displayName), "%s", resp.displayName);
        OnlineIdentitySave(&g_on.id);

        g_on.sessionToken = resp.sessionToken;
        g_on.serverBankGold = resp.serverBankGold;
        g_on.authenticated = 1;
        if (g_on.state == ONLINE_STATE_AUTHING || g_on.state == ONLINE_STATE_OFFLINE) {
            g_on.state = ONLINE_STATE_READY;
        }
        char en[128], zh[128];
        snprintf(en, sizeof(en), "Online Ready | Account #%u | Server Balance: %dG",
                 (unsigned int)resp.accountId, resp.serverBankGold);
        snprintf(zh, sizeof(zh), "公网已认证 | 账号 #%u | 公网权威余额：%dG",
                 (unsigned int)resp.accountId, resp.serverBankGold);
        SetOnlineStatus(0, en, zh);
        break;
    }

    case NET_OMSG_DIR_LIST_RESP: {
        NetOnlineListResp resp;
        if (!NetDecodeOnlineListResp(payload, payloadLen, &resp)) return;
        uint32_t rtt = nowMs - resp.echoTimeMs;
        int ping = (rtt < 5000u) ? (int)rtt : 1;
        if (ping < 1) ping = 1;
        g_on.listCount = 0;
        uint32_t localVer = NetContentVersionHash();
        for (uint8_t i = 0; i < resp.count && g_on.listCount < NET_ONLINE_MAX_LIST_ROOMS; i++) {
            if (g_on.listMaxPingFilter > 0 && ping > g_on.listMaxPingFilter) continue;
            NetOnlineListedRoom *dst = &g_on.listRooms[g_on.listCount++];
            dst->info = resp.entries[i];
            dst->pingMs = ping;
            dst->versionMatch = (resp.entries[i].contentVer == localVer);
        }
        uiDirty = 1;
        break;
    }

    case NET_OMSG_DIR_CREATE_RESP: {
        NetOnlineCreateResp resp;
        if (!NetDecodeOnlineCreateResp(payload, payloadLen, &resp)) return;
        if (!resp.ok) {
            SetOnlineErrorMsg((NetOnlineError)resp.errCode);
            return;
        }
        BeginDedicatedHandshake(resp.roomId, resp.gamePort, &resp.ticket);
        break;
    }

    case NET_OMSG_DIR_LOOKUP_RESP: {
        NetOnlineLookupResp resp;
        if (!NetDecodeOnlineLookupResp(payload, payloadLen, &resp)) return;
        if (!resp.ok) {
            SetOnlineErrorMsg((NetOnlineError)resp.errCode);
            return;
        }
        BeginDedicatedHandshake(resp.roomId, resp.gamePort, &resp.ticket);
        break;
    }
    default: break;
    }
}

static void OnlineApplySnapshot(const NetWorldSnapshot *snap) {
    if ((int32_t)(snap->tickCount - g_on.lastSnapTick) <= 0 && g_on.lastSnapTick != 0u) return;
    g_on.lastSnapTick = snap->tickCount;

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
        NetApplySeatPose(p,sp,i==g_on.localPid);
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
        p->sanity = sp->sanity; p->battery = sp->battery; p->stamina = sp->stamina;
        p->carryGold = sp->carryGold; p->bankGold = sp->bankGold;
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
    w->localView.localPlayerId = g_on.localPid;
    CoopSyncLocalViewToEngine();
}

static void OnlineHandleFloorSync(const NetFloorSync *fs, int isAdvance, uint32_t nowMs) {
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
                                   g_on.roster.base.maxPlayers, fs->expeditionSeed);
            if (ok && fs->floor != 1) ok = CoopSimSetupFloor(fs->floor, fs->seed);
        } else {
            ok = CoopSimSetupFloor(fs->floor, fs->floor == 1 ? fs->seed ^ 0x101u : fs->seed);
        }
        if (ok) {
            w->matchId = fs->matchId;
            w->localView.localPlayerId = g_on.localPid;
        }
    }
    if (ok) {
        NetComputeCurrentFloorDigest(&mv.digest);
        ok = NetFloorDigestEqual(&mv.digest, &fs->digest);
    }
    if (ok) {
        g_on.lastVisibleTick = g_on.lastSnapTick = 0;
        NetInterpInit(&g_on.interpBuf);
    }
    g_on.clientLayout=*fs;g_on.needLayout=!ok && fs->contentVer==mv.contentVer;
    mv.ok = (uint8_t)(ok ? 1 : 0);

    uint8_t out[128];
    size_t n = NetEncodeMapVerify(out, sizeof(out), &mv);
    if (n > 0) SendGameReliableSealed(NET_OMSG_MAP_VERIFY, out, n, nowMs);

    if (!isAdvance) {
        g_on.state = ONLINE_STATE_VERIFYING;
        SetOnlineStatus(!ok,
                        ok ? "Dedicated map digest verified; awaiting squad..." : "Map digest mismatch with server!",
                        ok ? "专服地图摘要校验通过，等待全队确认..." : "本地地图摘要与公网专服不一致！");
    }
}

static void HandleGamePacket(const NetEndpoint *from, const uint8_t *buf, size_t len, uint32_t nowMs) {
    if (!NetEndpointEqual(from, &g_on.gameEp)) return;
    g_on.lastRecvMs = nowMs;

    NetPacketHeader rawHdr;
    if (!NetDecodeHeader(buf, len, &rawHdr)) return;
    const uint8_t *rawPayload = buf + NET_HEADER_SIZE;
    size_t rawLen = rawHdr.payloadLen;

    /* Pre-session handshake replies */
    if (rawHdr.type == NET_OMSG_HELLO_CHALLENGE && g_on.state == ONLINE_STATE_HANDSHAKE) {
        NetOnlineHelloChallenge ch;
        if (!NetDecodeOnlineHelloChallenge(rawPayload, rawLen, &ch)) return;
        if (ch.clientNonce != g_on.clientNonce) return;

        int pIdx = g_on.id.preferredPrincipal;
        while (pIdx > 0 && CoopPrincipalForIndex(pIdx) > g_on.serverBankGold) pIdx--;

        NetOnlineHelloJoin hj;
        memset(&hj, 0, sizeof(hj));
        hj.clientNonce = ch.clientNonce;
        hj.serverNonce = ch.serverNonce;
        hj.challengeCookie = ch.challengeCookie;
        hj.role = (uint8_t)(g_on.id.preferredRole & 3);
        hj.principalIndex = (uint8_t)pIdx;
        snprintf(hj.displayName, sizeof(hj.displayName), "%s", g_on.id.displayName);
        hj.ticket = g_on.pendingTicket;

        uint8_t out[256];
        size_t n = NetEncodeOnlineHelloJoin(out, sizeof(out), &hj);
        if (n > 0) SendGamePlain(NET_OMSG_HELLO_JOIN, out, n);
        g_on.handshakeStage = 2;
        return;
    }

    if (rawHdr.type == NET_OMSG_JOIN_DENY) {
        NetJoinReject rej;
        if (NetDecodeJoinReject(rawPayload, rawLen, &rej)) {
            SetOnlineErrorMsg((NetOnlineError)rej.reason);
        }
        NetTransportActiveAdapter()->closeSocket(&g_on.gameSock);
        g_on.state = g_on.authenticated ? ONLINE_STATE_READY : ONLINE_STATE_OFFLINE;
        g_on.sessionKey = 0ull;
        return;
    }

    if (rawHdr.type == NET_OMSG_JOIN_OK) {
        NetOnlineJoinOk ok;
        if (!NetDecodeOnlineJoinOk(rawPayload, rawLen, &ok)) return;
        g_on.localPid = ok.assignedPid;
        g_on.roomId = ok.roomId;
        g_on.sessionKey = ok.sessionKey;
        g_on.serverBankGold = ok.serverBankGold;
        g_on.state = ok.resumedMatch ? ONLINE_STATE_VERIFYING : ONLINE_STATE_LOBBY;
        g_on.handshakeStage = 0;
        NetInterpInit(&g_on.interpBuf);
        memset(&g_on.fieldCursor,0,sizeof g_on.fieldCursor);
        CoopWorld()->localView.localPlayerId = g_on.localPid;
        CoopImmersionSetTxHooks(OnlineSendPingHook, OnlineSendVoiceHook);
        NetSteamAdapterBindRoomCode(ok.roomCode, ok.isPublic, COOP_MAX_PLAYERS);

        g_on.id.resume.hasResume = 1;
        g_on.id.resume.roomId = ok.roomId;
        snprintf(g_on.id.resume.roomCode, sizeof(g_on.id.resume.roomCode), "%s", ok.roomCode);
        NetEndpointFormat(&g_on.gameEp, g_on.id.resume.gameAddr, sizeof(g_on.id.resume.gameAddr));
        g_on.id.resume.pid = ok.assignedPid;
        g_on.id.resume.tokenLo = ok.reconnectTokenLo;
        g_on.id.resume.tokenHi = ok.reconnectTokenHi;
        g_on.id.resume.savedUnixSec = (uint32_t)time(NULL);
        OnlineIdentitySave(&g_on.id);

        char en[128], zh[128];
        snprintf(en, sizeof(en), "Connected to Dedicated Room [%s] (%s).",
                 ok.roomCode, ok.isPublic ? "Public" : "Private");
        snprintf(zh, sizeof(zh), "已进入公网专服房间【%s】（%s）。",
                 ok.roomCode, ok.isPublic ? "公开" : "默认私密");
        SetOnlineStatus(0, en, zh);
        return;
    }

    if (g_on.sessionKey == 0ull) return;

    NetPacketHeader hdr;
    const uint8_t *payload = NULL;
    size_t payloadLen = 0;
    if (!NetOnlineOpenPacket(buf, len, g_on.sessionKey, &hdr, &payload, &payloadLen)) {
        return;
    }

    if (hdr.flags & NET_FLAG_RELIABLE) {
        NetSendAckPacket(&g_on.gameSock, from, hdr.seq);
    }
    if (hdr.type == NET_MSG_ACK) {
        NetReliableAck(&g_on.reliable, from, hdr.ack);
        return;
    }
    if (hdr.type == NET_OMSG_PONG && payloadLen >= 4) {
        uint32_t sentMs = (uint32_t)payload[0] | ((uint32_t)payload[1] << 8)
                        | ((uint32_t)payload[2] << 16) | ((uint32_t)payload[3] << 24);
        uint32_t rtt = nowMs - sentMs;
        if (rtt < 5000u) g_on.lastRttMs = (int)rtt;
        return;
    }

    if ((hdr.flags & NET_FLAG_RELIABLE) && !NetRecvWindowAccept(&g_on.recvWin, hdr.seq)) {
        return;
    }

    switch (hdr.type) {
    case NET_OMSG_ROSTER_SYNC: {
        NetOnlineRoster rs;
        if (!NetDecodeOnlineRoster(payload, payloadLen, &rs)) return;
        if (g_on.lastManagerPid >= 0 && rs.managerPid != g_on.lastManagerPid &&
            rs.managerPid >= 0 && rs.managerPid < COOP_MAX_PLAYERS) {
            char en[128], zh[128];
            snprintf(en, sizeof(en), "Manager migrated to %s (dedicated room stays online).",
                     rs.base.seats[rs.managerPid].name);
            snprintf(zh, sizeof(zh), "房主管理权已移交给 %s（公网专服保持运行）。",
                     rs.base.seats[rs.managerPid].name);
            SetOnlineStatus(0, en, zh);
        }
        g_on.lastManagerPid = rs.managerPid;
        g_on.roster = rs;
        if (g_on.id.resume.hasResume) {
            snprintf(g_on.id.resume.roomName, sizeof(g_on.id.resume.roomName), "%s", rs.base.roomName);
        }
        if (g_on.localPid >= 0 && g_on.localPid < COOP_MAX_PLAYERS) {
            g_on.serverBankGold = rs.base.seats[g_on.localPid].bankGold;
        }
        uiDirty = 1;
        break;
    }

    case NET_OMSG_RECEIPT_SYNC: {
        NetOnlineReceipt rec;
        if (!NetDecodeOnlineReceipt(payload, payloadLen, &rec)) return;
        if (rec.accountId == g_on.id.accountId) {
            g_on.serverBankGold = rec.serverBankGold;
            if (rec.settled) {
                char en[128], zh[128];
                snprintf(en, sizeof(en), "Server Receipt #%u: %+dG | Balance: %dG",
                         (unsigned int)rec.lastTxSeq, rec.deltaGold, rec.serverBankGold);
                snprintf(zh, sizeof(zh), "服务端结算回执 #%u：%+-dG | 当前公网余额：%dG",
                         (unsigned int)rec.lastTxSeq, rec.deltaGold, rec.serverBankGold);
                SetOnlineStatus(0, en, zh);
            }
            uiDirty = 1;
        }
        break;
    }

    case NET_OMSG_FLOOR_SYNC: {
        NetFloorSync fs;
        if (NetDecodeFloorSync(payload, payloadLen, &fs)) OnlineHandleFloorSync(&fs, 0, nowMs);
        break;
    }

    case NET_OMSG_FLOOR_ADVANCE: {
        NetFloorSync fs;
        if (NetDecodeFloorSync(payload, payloadLen, &fs)) OnlineHandleFloorSync(&fs, 1, nowMs);
        break;
    }

    case NET_OMSG_MATCH_BEGIN: {
        NetMatchControl mc;
        if (!NetDecodeMatchControl(payload, payloadLen, &mc)) return;
        g_on.state = ONLINE_STATE_IN_MATCH;
        g_on.lastSnapTick = 0u;
        g_on.inputSeq = 0u;
        g_on.inputHistCount = 0;
        CoopWorld()->active = 1;
        CoopWorld()->localView.localPlayerId = g_on.localPid;
        CoopSyncLocalViewToEngine();
        currentState = STATE_PLAYING;
        ForceCursor(0);
        firstMouseMove = 1;
        uiDirty = 1;
        SetOnlineStatus(0, "Dedicated server match started.", "公网专服对局已开始。");
        break;
    }

    case NET_OMSG_MATCH_ABORT: {
        NetMatchControl mc;
        if (!NetDecodeMatchControl(payload, payloadLen, &mc)) return;
        CoopWorld()->active = 0;
        g_on.state = ONLINE_STATE_LOBBY;
        currentState = STATE_MULTIPLAYER;
        ForceCursor(1);
        uiDirty = 1;
        if (mc.reason != NET_OERR_NONE) SetOnlineErrorMsg((NetOnlineError)mc.reason);
        break;
    }

    case NET_OMSG_ACTION_ACK:
        if (g_on.state == ONLINE_STATE_IN_MATCH)
            NetActionAck(&g_on.actionTx,CoopWorld()->matchId,(uint32_t)CoopWorld()->floor,payload,payloadLen);
        break;
    case NET_OMSG_PUBLIC_LAYOUT: {
        if(!g_on.needLayout)break;
        NetMapVerify result;int accepted=NetApplyPublicLayout(payload,payloadLen,&g_on.clientLayout,&result);
        if(!accepted)break; /* delayed other floor/room: no disruption */
        g_on.needLayout=0;
        if(accepted>0){g_on.lastVisibleTick=g_on.lastSnapTick=0;NetInterpInit(&g_on.interpBuf);}
        uint8_t bytes[48];size_t n=NetEncodeMapVerify(bytes,sizeof bytes,&result);
        if(n)SendGameReliableSealed(NET_OMSG_MAP_VERIFY,bytes,n,nowMs);
        break;
    }
    case NET_OMSG_VISIBLE_ACTORS:
        if (g_on.state == ONLINE_STATE_IN_MATCH)
            NetReadVisibleActors(payload, payloadLen, CoopWorld(), &g_on.lastVisibleTick);
        break;
    case NET_OMSG_FIELD_STATE:
        if(g_on.state==ONLINE_STATE_IN_MATCH) NetReceiveFieldState(payload,payloadLen,g_on.localPid,&g_on.fieldCursor);
        break;

    case NET_OMSG_WORLD_SNAPSHOT: {
        NetWorldSnapshot snap;
        if (g_on.state == ONLINE_STATE_IN_MATCH && NetDecodeWorldSnapshot(payload, payloadLen, &snap)) {
            if (snap.matchId != CoopWorld()->matchId || snap.floor != CoopWorld()->floor ||
                (g_on.lastSnapTick && (int32_t)(snap.tickCount - g_on.lastSnapTick) <= 0)) break;
            OnlineApplySnapshot(&snap);
            NetInterpPush(&g_on.interpBuf, (double)nowMs / 1000.0, &snap, g_on.lastRttMs);
        }
        break;
    }

    case NET_OMSG_COOP_PING: {
        NetCoopPingPacket pg;
        if (NetDecodeCoopPing(payload, payloadLen, &pg)) {
            CoopPingReceive(pg.senderPid, (CoopPingKind)pg.kind, (CoopRegion)pg.region, pg.x, pg.y);
        }
        break;
    }

    case NET_OMSG_VOICE_FRAME: {
        NetVoiceFramePacket vf;
        if (NetDecodeVoiceFrame(payload, payloadLen, &vf)) {
            CoopVoiceReceiveFrame(vf.senderPid, vf.rmsLevel, vf.data, vf.len);
        }
        break;
    }
    default: break;
    }
}

/* ==================== Public Client API ==================== */
void NetOnlineInit(void) {
    if (g_on.initialized) return;
    memset(&g_on, 0, sizeof(g_on));
    NetTransportActiveAdapter()->init();
    OnlineIdentityLoad(&g_on.id);
    g_on.localPid = -1;
    g_on.lastManagerPid = -1;
    g_on.serverBankGold = COOP_START_BANK_GOLD;
    g_on.initialized = 1;
}

void NetOnlineShutdown(void) {
    if (!g_on.initialized) return;
    NetOnlineLeaveRoom();
    if (g_on.dirSock.valid) NetTransportActiveAdapter()->closeSocket(&g_on.dirSock);
    NetTransportActiveAdapter()->shutdown();
    g_on.initialized = 0;
}

int NetOnlineConnectDirectory(const char *dirAddr) {
    if (!g_on.initialized) NetOnlineInit();
    const char *addr = (dirAddr && dirAddr[0]) ? dirAddr : g_on.id.directoryAddr;
    NetEndpoint ep;
    if (!NetEndpointParse(addr, NET_ONLINE_DIR_PORT, &ep)) {
        SetOnlineStatus(1, "Invalid online directory address.", "无效的公网目录服务器地址。");
        return 0;
    }
    /* The browser routinely passes the existing identity field itself. */
    if (addr != g_on.id.directoryAddr)
        snprintf(g_on.id.directoryAddr, sizeof(g_on.id.directoryAddr), "%s", addr);
    OnlineIdentitySave(&g_on.id);

    if (!g_on.dirSock.valid) {
        if (!NetTransportActiveAdapter()->openSocket(&g_on.dirSock, 0, 0, 0)) {
            SetOnlineStatus(1, "Failed to open local UDP socket.", "无法打开本地网络端口。");
            return 0;
        }
    }
    g_on.dirEp = ep;
    g_on.authenticated = 0;
    g_on.state = ONLINE_STATE_AUTHING;
    g_on.authTimer = ONLINE_CLI_AUTH_TIMEOUT_S;

    NetOnlineAuthReq req;
    memset(&req, 0, sizeof(req));
    req.protoVer = (uint16_t)CANITY_ONLINE_PROTO_VER;
    req.contentVer = NetContentVersionHash();
    req.accountId = g_on.id.accountId;
    req.accountSecret = g_on.id.accountSecret;
    snprintf(req.displayName, sizeof(req.displayName), "%s", g_on.id.displayName);

    uint8_t out[128];
    size_t n = NetEncodeOnlineAuthReq(out, sizeof(out), &req);
    if (n > 0) SendDirPlain(NET_OMSG_AUTH_REQ, out, n);
    SetOnlineStatus(0, "Authenticating with Online Directory...", "正在连接公网区域目录并验证独立会话...");
    return 1;
}

int NetOnlineIsAuthenticated(void) { return g_on.authenticated; }

int NetOnlineRefreshPublicList(NetOnlineRegion regionFilter, int modeFilter,
                               int tierFilter, int maxPingMs, int onlyHasSlot) {
    if (!g_on.initialized) NetOnlineInit();
    if (!g_on.dirSock.valid) {
        if (!NetOnlineConnectDirectory(g_on.id.directoryAddr)) return 0;
    }
    g_on.listMaxPingFilter = maxPingMs;
    NetOnlineListReq req;
    memset(&req, 0, sizeof(req));
    req.regionFilter = (uint8_t)regionFilter;
    req.modeFilter = (uint8_t)modeFilter;
    req.tierFilter = (uint8_t)tierFilter;
    req.onlyHasSlot = (uint8_t)(onlyHasSlot ? 1 : 0);
    req.maxPingMs = (uint16_t)(maxPingMs > 0 ? maxPingMs : 0);
    req.clientTimeMs = NetNowMs();
    req.contentVer = NetContentVersionHash();

    uint8_t out[64];
    size_t n = NetEncodeOnlineListReq(out, sizeof(out), &req);
    if (n > 0) SendDirPlain(NET_OMSG_DIR_LIST_REQ, out, n);
    return 1;
}

int NetOnlineListCount(void) { return g_on.listCount; }
const NetOnlineListedRoom *NetOnlineListAt(int index) {
    if (index < 0 || index >= g_on.listCount) return NULL;
    return &g_on.listRooms[index];
}

int NetOnlineCreateRoom(const char *roomName, const char *password,
                        NetOnlineRegion region, CoopMode mode, CoopTier tier,
                        int maxPlayers, int isPublic) {
    if (!g_on.authenticated) {
        SetOnlineStatus(1, "Connect to Online Directory first (Single-player & LAN work offline).",
                        "请先连接公网目录服务（公网不可用时单机与 LAN 仍可直接游玩）。");
        return 0;
    }
    NetOnlineCreateReq req;
    memset(&req, 0, sizeof(req));
    req.accountId = g_on.id.accountId;
    req.sessionToken = g_on.sessionToken;
    req.contentVer = NetContentVersionHash();
    req.region = (uint8_t)region;
    req.mode = (uint8_t)mode;
    req.tier = (uint8_t)tier;
    req.maxPlayers = (uint8_t)(maxPlayers < 2 ? 2 : (maxPlayers > 4 ? 4 : maxPlayers));
    req.isPublic = (uint8_t)(isPublic ? 1 : 0);
    snprintf(req.roomName, sizeof(req.roomName), "%s", (roomName && roomName[0]) ? roomName : "CANITY ONLINE");
    snprintf(req.password, sizeof(req.password), "%s", password ? password : "");

    uint8_t out[160];
    size_t n = NetEncodeOnlineCreateReq(out, sizeof(out), &req);
    if (n > 0) SendDirPlain(NET_OMSG_DIR_CREATE_REQ, out, n);
    SetOnlineStatus(0, "Allocating dedicated server instance...", "正在向区域目录申请独立无渲染专服实例...");
    return 1;
}

int NetOnlineJoinByCode(const char *roomCode, const char *password) {
    if (!g_on.authenticated) {
        SetOnlineStatus(1, "Not connected to Online Directory.", "尚未连接公网目录服务。");
        return 0;
    }
    char norm[NET_ONLINE_CODE_BUF];
    NetOnlineNormalizeRoomCode(roomCode, norm);
    if (!norm[0]) {
        SetOnlineStatus(1, "Enter a 6-character room code.", "请输入 6 位房间码。");
        return 0;
    }
    NetOnlineLookupReq req;
    memset(&req, 0, sizeof(req));
    req.accountId = g_on.id.accountId;
    req.sessionToken = g_on.sessionToken;
    req.contentVer = NetContentVersionHash();
    snprintf(req.roomCode, sizeof(req.roomCode), "%s", norm);
    snprintf(req.password, sizeof(req.password), "%s", password ? password : "");

    uint8_t out[128];
    size_t n = NetEncodeOnlineLookupReq(out, sizeof(out), &req);
    if (n > 0) SendDirPlain(NET_OMSG_DIR_LOOKUP_REQ, out, n);
    SetOnlineStatus(0, "Looking up room code...", "正在通过房间码查找专服房间...");
    return 1;
}

int NetOnlineJoinPublicIndex(int listIndex, const char *password) {
    const NetOnlineListedRoom *rm = NetOnlineListAt(listIndex);
    if (!rm) return 0;
    return NetOnlineJoinByCode(rm->info.roomCode, password);
}

int NetOnlineCanReconnect(void) {
    if (!g_on.initialized) NetOnlineInit();
    if (NetOnlineInRoom()) return 0;
    if (!g_on.id.resume.hasResume || !g_on.id.resume.gameAddr[0] || g_on.id.accountId == 0u) return 0;
    return NetResumeIsRecent(g_on.id.resume.savedUnixSec,(uint32_t)time(NULL));
}

int NetOnlineReconnect(void) {
    if (!NetOnlineCanReconnect()) {
        SetOnlineStatus(1, "No recoverable online seat.", "没有可恢复的公网席位。");
        return 0;
    }
    NetEndpoint ep;
    if (!NetEndpointParse(g_on.id.resume.gameAddr, NET_ONLINE_GAME_PORT_BASE, &ep)) {
        OnlineIdentityClearResume(&g_on.id);
        return 0;
    }
    if (g_on.gameSock.valid) NetTransportActiveAdapter()->closeSocket(&g_on.gameSock);
    if (!NetTransportActiveAdapter()->openSocket(&g_on.gameSock, 0, 0, 0)) return 0;

    NetReliableInit(&g_on.reliable);
    NetRecvWindowInit(&g_on.recvWin);
    g_on.gameEp = ep;
    g_on.roomId = g_on.id.resume.roomId;
    g_on.sessionKey = 0ull;
    g_on.state = ONLINE_STATE_HANDSHAKE;
    g_on.connTimer = ONLINE_CLI_CONN_TIMEOUT_S;
    g_on.lastRecvMs = NetNowMs();

    NetOnlineReconnectReq rq;
    rq.roomId = g_on.id.resume.roomId;
    rq.accountId = g_on.id.accountId;
    rq.pid = g_on.id.resume.pid;
    rq.reconnectTokenLo = g_on.id.resume.tokenLo;
    rq.reconnectTokenHi = g_on.id.resume.tokenHi;
    rq.contentVer = NetContentVersionHash();

    uint8_t out[64];
    size_t n = NetEncodeOnlineReconnectReq(out, sizeof(out), &rq);
    if (n > 0) SendGamePlain(NET_OMSG_RECONNECT_REQ, out, n);
    SetOnlineStatus(0, "Reconnecting to Online dedicated room...", "正在重连回公网专服保留席位...");
    return 1;
}

void NetOnlineLeaveRoom(void) {
    if (g_on.gameSock.valid) CoopImmersionSetTxHooks(NULL,NULL);
    if (g_on.gameSock.valid && g_on.sessionKey != 0ull) {
        SendGameUnreliableSealed(NET_OMSG_LEAVE, 0u, 0u, NULL, 0u);
    }
    if (g_on.state != ONLINE_STATE_IN_MATCH || (g_on.localPid>=0 && CoopWorld()->players[g_on.localPid].seat==COOP_SEAT_EXTRACTED)) {
        OnlineIdentityClearResume(&g_on.id);
    }
    if (g_on.gameSock.valid) NetTransportActiveAdapter()->closeSocket(&g_on.gameSock);
    NetSteamAdapterClearLobby();
    CoopSimShutdown();
    CoopSessionReset();
    g_on.sessionKey = 0ull;
    g_on.localPid = -1;
    g_on.lastManagerPid = -1;
    g_on.roomId = 0u;
    memset(&g_on.roster, 0, sizeof(g_on.roster));
    g_on.state = g_on.authenticated ? ONLINE_STATE_READY : ONLINE_STATE_OFFLINE;
    uiDirty = 1;
}

int NetOnlineSetVoiceRule(int enabled) {
    if (!NetOnlineIsManager() || g_on.state!=ONLINE_STATE_IN_MATCH) return 0;
    uint8_t value=enabled?1:0;
    SendGameReliableSealed(NET_OMSG_VOICE_RULE,&value,1,NetNowMs());
    return 1; /* state is confirmed by subsequent authoritative snapshot */
}

int NetOnlineIsManager(void) {
    return NetOnlineInRoom() && g_on.localPid >= 0 && g_on.localPid == g_on.roster.managerPid;
}

int NetOnlineTogglePublic(void) {
    if (!NetOnlineIsManager() || g_on.state != ONLINE_STATE_LOBBY) return 0;
    uint8_t val = g_on.roster.isPublic ? 0u : 1u;
    SendGameReliableSealed(NET_OMSG_SET_PUBLIC, &val, 1, NetNowMs());
    return 1;
}

int NetOnlineUpdateRules(CoopMode mode, CoopTier tier, int maxPlayers,
                         const char *roomName, const char *password) {
    if (!NetOnlineIsManager() || g_on.state != ONLINE_STATE_LOBBY) return 0;
    NetSetRules sr;
    memset(&sr, 0, sizeof(sr));
    sr.mode = (uint8_t)mode;
    sr.tier = (uint8_t)tier;
    sr.maxPlayers = (uint8_t)(maxPlayers < 2 ? 2 : (maxPlayers > 4 ? 4 : maxPlayers));
    snprintf(sr.roomName, sizeof(sr.roomName), "%s", roomName ? roomName : g_on.roster.base.roomName);
    snprintf(sr.password, sizeof(sr.password), "%s", password ? password : "");
    uint8_t out[128];
    size_t n = NetEncodeSetRules(out, sizeof(out), &sr);
    if (n > 0) SendGameReliableSealed(NET_OMSG_SET_RULES, out, n, NetNowMs());
    return 1;
}

int NetOnlineSetLocalRole(int role) {
    if (role < 0 || role > 3) return 0;
    g_on.id.preferredRole = role;
    OnlineIdentitySave(&g_on.id);
    if (g_on.state == ONLINE_STATE_LOBBY) {
        NetSetPlayerCfg cfg;
        cfg.role = (uint8_t)role;
        cfg.principalIndex = (uint8_t)g_on.id.preferredPrincipal;
        uint8_t out[16];
        size_t n = NetEncodeSetPlayerCfg(out, sizeof(out), &cfg);
        if (n > 0) SendGameReliableSealed(NET_OMSG_SET_PLAYER_CFG, out, n, NetNowMs());
    }
    return 1;
}

int NetOnlineSetLocalPrincipal(int principalIndex) {
    if (principalIndex < 0) principalIndex = 0;
    if (principalIndex > 5) principalIndex = 5;
    while (principalIndex > 0 && CoopPrincipalForIndex(principalIndex) > g_on.serverBankGold) {
        principalIndex--;
    }
    g_on.id.preferredPrincipal = principalIndex;
    OnlineIdentitySave(&g_on.id);
    if (g_on.state == ONLINE_STATE_LOBBY) {
        NetSetPlayerCfg cfg;
        cfg.role = (uint8_t)g_on.id.preferredRole;
        cfg.principalIndex = (uint8_t)principalIndex;
        uint8_t out[16];
        size_t n = NetEncodeSetPlayerCfg(out, sizeof(out), &cfg);
        if (n > 0) SendGameReliableSealed(NET_OMSG_SET_PLAYER_CFG, out, n, NetNowMs());
    }
    return 1;
}

int NetOnlineToggleReady(void) {
    if (g_on.state != ONLINE_STATE_LOBBY || g_on.localPid < 0) return 0;
    int cur = g_on.roster.base.seats[g_on.localPid].ready ? 1 : 0;
    NetSetReady sr;
    sr.ready = (uint8_t)(cur ? 0 : 1);
    sr.expectedConfigVersion = g_on.roster.base.configVersion;
    uint8_t out[16];
    size_t n = NetEncodeSetReady(out, sizeof(out), &sr);
    if (n > 0) SendGameReliableSealed(NET_OMSG_SET_READY, out, n, NetNowMs());
    return 1;
}

int NetOnlineStartCountdown(int start) {
    if (!NetOnlineIsManager() || g_on.state != ONLINE_STATE_LOBBY) return 0;
    NetStartReq req;
    req.start = (uint8_t)(start ? 1 : 0);
    uint8_t out[8];
    size_t n = NetEncodeStartReq(out, sizeof(out), &req);
    if (n > 0) SendGameReliableSealed(NET_OMSG_START_REQ, out, n, NetNowMs());
    return 1;
}

int NetOnlineTick(float dt) {
    if (!g_on.initialized) return 0;
    uint32_t nowMs = NetNowMs();
    uint8_t buf[NET_MAX_PACKET_SIZE];
    NetEndpoint from;

    /* 1. Poll directory responses */
    if (g_on.dirSock.valid) {
        for (int i = 0; i < 32; i++) {
            int n = NetTransportActiveAdapter()->recvDatagram(&g_on.dirSock, buf, sizeof(buf), &from);
            if (n <= 0) break;
            HandleDirPacket(buf, (size_t)n, nowMs);
        }
        if (g_on.state == ONLINE_STATE_AUTHING) {
            g_on.authTimer -= dt;
            if (g_on.authTimer <= 0.0f) {
                g_on.state = ONLINE_STATE_OFFLINE;
                g_on.authenticated = 0;
                SetOnlineStatus(1,
                                "Online directory unreachable. Single-player and LAN remain available.",
                                "公网目录服务暂不可达（单机与局域网可正常游玩）。");
            }
        }
    }

    /* 2. Poll dedicated room socket */
    if (!g_on.gameSock.valid) return 0;
    for (int i = 0; i < 64; i++) {
        int n = NetTransportActiveAdapter()->recvDatagram(&g_on.gameSock, buf, sizeof(buf), &from);
        if (n <= 0) break;
        HandleGamePacket(&from, buf, (size_t)n, nowMs);
    }
    NetReliableTick(&g_on.reliable, &g_on.gameSock, nowMs);

    if (g_on.state == ONLINE_STATE_HANDSHAKE) {
        g_on.connTimer -= dt;
        if (g_on.connTimer <= 0.0f) {
            NetTransportActiveAdapter()->closeSocket(&g_on.gameSock);
            g_on.state = g_on.authenticated ? ONLINE_STATE_READY : ONLINE_STATE_OFFLINE;
            SetOnlineStatus(1, "Dedicated server handshake timed out.", "与公网专服握手超时。");
        }
        return 0;
    }

    if (NetOnlineInRoom()) {
        if ((uint32_t)(nowMs - g_on.lastPingSendMs) >= ONLINE_CLI_HEARTBEAT_MS) {
            g_on.lastPingSendMs = nowMs;
            uint32_t sec=(uint32_t)time(NULL);
            if (g_on.id.resume.hasResume && nowMs-g_on.lastRecvMs<3000u &&
                NetResumeNeedsStamp(g_on.id.resume.savedUnixSec,sec)) {
                g_on.id.resume.savedUnixSec=sec;
                OnlineIdentitySave(&g_on.id);
            }
            uint8_t ts[4] = {
                (uint8_t)(nowMs & 0xFFu), (uint8_t)((nowMs >> 8) & 0xFFu),
                (uint8_t)((nowMs >> 16) & 0xFFu), (uint8_t)((nowMs >> 24) & 0xFFu)
            };
            SendGameUnreliableSealed(NET_OMSG_PING, nowMs, 0u, ts, 4);
        }
        if ((uint32_t)(nowMs - g_on.lastRecvMs) > ONLINE_CLI_PEER_TIMEOUT_MS) {
            if (g_on.id.resume.hasResume) { g_on.id.resume.savedUnixSec=(uint32_t)time(NULL); OnlineIdentitySave(&g_on.id); }
            NetTransportActiveAdapter()->closeSocket(&g_on.gameSock);
            CoopWorld()->active = 0;
            g_on.sessionKey = 0ull;
            g_on.state = g_on.authenticated ? ONLINE_STATE_READY : ONLINE_STATE_OFFLINE;
            currentState = STATE_MULTIPLAYER;
            ForceCursor(1);
            SetOnlineStatus(1, "Lost connection to Online server. Seat reserved 120s for reconnect.",
                            "与公网专服断开连接，120 秒内可从多人首页重新连接。");
            return 0;
        }
    }

    if (g_on.state == ONLINE_STATE_IN_MATCH) {
        NetInterpApply(&g_on.interpBuf, (double)nowMs / 1000.0, g_on.localPid);
        g_on.inputAccum += dt;
        const float step = 1.0f / ONLINE_CLI_INPUT_HZ;
        if (g_on.inputAccum >= step) {
            g_on.inputAccum -= step;
            CoopInputFrame f;
            CoopInputSampleDesktop(&f, ++g_on.inputSeq, step);
            CoopInputFrame wireFrame = f;
            uint8_t command[NET_ACTION_MAX_BYTES];
            size_t cn = NetActionSample(&g_on.actionTx, &wireFrame, CoopWorld()->matchId,
                                        (uint32_t)CoopWorld()->floor, nowMs, command, sizeof(command));
            if (cn) SendGameUnreliableSealed(NET_OMSG_ACTION_BATCH,g_on.inputSeq,0,command,cn);

            if (g_on.inputHistCount < NET_INPUT_REDUNDANCY) {
                g_on.inputHist[g_on.inputHistCount++] = wireFrame;
            } else {
                for (int i = 1; i < NET_INPUT_REDUNDANCY; i++) g_on.inputHist[i - 1] = g_on.inputHist[i];
                g_on.inputHist[NET_INPUT_REDUNDANCY - 1] = wireFrame;
            }

            NetInputBatch batch;
            batch.count = (uint8_t)g_on.inputHistCount;
            for (int i = 0; i < g_on.inputHistCount; i++) batch.frames[i] = g_on.inputHist[i];

            uint8_t out[NET_MAX_PACKET_SIZE];
            size_t n = NetEncodeInputBatch(out, sizeof(out), &batch);
            if (n > 0) {
                SendGameUnreliableSealed(NET_OMSG_INPUT_BATCH, g_on.inputSeq, g_on.lastSnapTick, out, n);
            }

            if (g_on.localPid >= 0 && g_on.localPid < COOP_MAX_PLAYERS) {
                CoopSimPredictLocal(g_on.localPid, &f, step);
                CoopSyncLocalViewToEngine();
            }
        }
        return 1;
    }

    return 0;
}

NetOnlineState NetOnlineGetState(void) { return g_on.state; }
int NetOnlineInRoom(void) {
    return g_on.state == ONLINE_STATE_LOBBY ||
           g_on.state == ONLINE_STATE_VERIFYING ||
           g_on.state == ONLINE_STATE_IN_MATCH;
}
int NetOnlineGetLocalPid(void) { return g_on.localPid; }
int NetOnlineServerBankGold(void) { return g_on.serverBankGold; }
uint32_t NetOnlineAccountId(void) { return g_on.id.accountId; }
const NetOnlineRoster *NetOnlineGetRoster(void) { return &g_on.roster; }
const OnlineClientIdentity *NetOnlineGetIdentity(void) { return &g_on.id; }
OnlineClientIdentity *NetOnlineGetIdentityMut(void) { return &g_on.id; }
void NetOnlineSaveIdentityNow(void) { OnlineIdentitySave(&g_on.id); }
int NetOnlineLastRttMs(void) { return g_on.lastRttMs; }
const char *NetOnlineStatusText(int zh) { return zh ? g_on.statusZh : g_on.statusEn; }
int NetOnlineStatusIsError(void) { return g_on.statusErr; }
void NetOnlineClearStatus(void) { g_on.statusEn[0] = '\0'; g_on.statusZh[0] = '\0'; g_on.statusErr = 0; }
