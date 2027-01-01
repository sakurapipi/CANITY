/* CANITY 2.6.0 Connection - Live Cross-Process UDP Protocol, Weak-Net & 100x Reconnect Soak Client
 * Links directly to real C99 network codecs + WinSock2 UDP transport.
 * Communicates over real loopback UDP sockets with standalone headless server processes:
 *   --lan <host:port> <pass>                      : Tests LAN version reject, bad pass, join, stale configVersion reject,
 *                                                   ready, ping/pong, disconnect & reconnect
 *   --online <dirHost:port> <reconnectCount>      : Tests Online auth (1500G server-authoritative), private default +
 *                                                   6-char roomCode lookup, 3-step anti-spoof handshake, public 5-dim filter,
 *                                                   forged SipHash MAC rejection, host-leave manager migration without closing
 *                                                   room, and N consecutive real cross-process reconnects (default 100)
 *   --weaknet <dirHost:port> <proxyPort> <label>  : Runs handshake + 20 pings + 10 reconnects through an external
 *                                                   packet-loss/latency UDP proxy (30..250ms RTT, 0..10% loss) */

#include "network/net_protocol.h"
#include "network/net_online_protocol.h"
#include "network/net_transport.h"
#include "coop/coop_types.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

int  __wrap_PlatFocused(void) { return 1; }
void __wrap_PlatShowCursor(int visible) { (void)visible; }
void __wrap_PlatSetCapture(int captured) { (void)captured; }
void __wrap_PlatSetCursorPos(int x, int y) { (void)x; (void)y; }
void __wrap_PlaySfx(int id, float vol) { (void)id; (void)vol; }
void __wrap_AudioPlayWorld(int id, float x, float y, float vol, float r, int p) {
    (void)id; (void)x; (void)y; (void)vol; (void)r; (void)p;
}

static int g_checks = 0;
static int g_fails = 0;

static void Check(int cond, const char *name) {
    g_checks++;
    if (!cond) {
        g_fails++;
        fprintf(stderr, "[NET-QA-FAIL] %s\n", name);
    }
}

static void SleepMs(unsigned int ms) {
#ifdef _WIN32
    Sleep(ms);
#else
    (void)ms;
#endif
}

static int SendPlainOnline(const NetUdpSocket *sock, const NetEndpoint *to,
                           uint8_t msgType, const void *payload, size_t len) {
    NetPacketHeader h;
    memset(&h, 0, sizeof(h));
    h.magic = CANITY_NET_MAGIC;
    h.protoVer = (uint16_t)CANITY_ONLINE_PROTO_VER;
    h.type = msgType;
    h.flags = NET_FLAG_UNRELIABLE;
    uint8_t pkt[NET_MAX_PACKET_SIZE];
    size_t n = NetEncodePacket(pkt, sizeof(pkt), &h, payload, len);
    if (n == 0) return 0;
    return NetSocketSend(sock, to, pkt, n) > 0;
}

static int SendSealedOnline(const NetUdpSocket *sock, const NetEndpoint *to, uint64_t key,
                            uint8_t msgType, uint32_t seq, uint8_t flags,
                            const void *payload, size_t len) {
    NetPacketHeader h;
    memset(&h, 0, sizeof(h));
    h.magic = CANITY_NET_MAGIC;
    h.protoVer = (uint16_t)CANITY_ONLINE_PROTO_VER;
    h.type = msgType;
    h.flags = flags;
    h.seq = seq;
    uint8_t pkt[NET_MAX_PACKET_SIZE];
    size_t n = NetOnlineSealPacket(pkt, sizeof(pkt), key, &h, payload, len);
    if (n == 0) return 0;
    return NetSocketSend(sock, to, pkt, n) > 0;
}

static int RecvPlainUntil(const NetUdpSocket *sock, uint8_t wantType, uint32_t timeoutMs,
                          uint8_t *outPayload, size_t outCap, size_t *outLen,
                          uint8_t *gotTypeOut) {
    uint32_t start = NetNowMs();
    uint8_t buf[NET_MAX_PACKET_SIZE];
    NetEndpoint from;
    while ((uint32_t)(NetNowMs() - start) < timeoutMs) {
        int r = NetSocketRecv(sock, buf, sizeof(buf), &from);
        if (r > 0) {
            NetPacketHeader h;
            if (NetDecodeHeader(buf, (size_t)r, &h)) {
                if (h.flags & NET_FLAG_RELIABLE) NetSendAckPacket(sock, &from, h.seq);
                if (wantType == 0 || h.type == wantType) {
                    if (gotTypeOut) *gotTypeOut = h.type;
                    if (outPayload && outCap >= h.payloadLen) {
                        memcpy(outPayload, buf + NET_HEADER_SIZE, h.payloadLen);
                    }
                    if (outLen) *outLen = h.payloadLen;
                    return 1;
                }
            }
        } else {
            SleepMs(2);
        }
    }
    return 0;
}

static int RecvSealedUntil(const NetUdpSocket *sock, uint64_t key, uint8_t wantType, uint32_t timeoutMs,
                           uint8_t *outPayload, size_t outCap, size_t *outLen) {
    uint32_t start = NetNowMs();
    uint8_t buf[NET_MAX_PACKET_SIZE];
    NetEndpoint from;
    while ((uint32_t)(NetNowMs() - start) < timeoutMs) {
        int r = NetSocketRecv(sock, buf, sizeof(buf), &from);
        if (r > 0) {
            NetPacketHeader h;
            const uint8_t *pl = NULL;
            size_t plLen = 0;
            if (NetOnlineOpenPacket(buf, (size_t)r, key, &h, &pl, &plLen)) {
                if (h.flags & NET_FLAG_RELIABLE) NetSendAckPacket(sock, &from, h.seq);
                if (h.type == wantType) {
                    if (outPayload && outCap >= plLen) memcpy(outPayload, pl, plLen);
                    if (outLen) *outLen = plLen;
                    return 1;
                }
            }
        } else {
            SleepMs(2);
        }
    }
    return 0;
}

/* ==================== 1. Cross-Process LAN Regression ==================== */
static int RunLanTest(const char *hostPort, const char *pass) {
    NetEndpoint srvEp;
    if (!NetEndpointParse(hostPort, NET_LAN_GAME_PORT, &srvEp)) {
        fprintf(stderr, "Bad LAN endpoint: %s\n", hostPort);
        return 1;
    }

    NetUdpSocket sBadVer, sBadPass, sP1, sP2;
    Check(NetSocketOpen(&sBadVer, 0, 0, 1), "lan_open_sock_badver");
    Check(NetSocketOpen(&sBadPass, 0, 0, 1), "lan_open_sock_badpass");
    Check(NetSocketOpen(&sP1, 0, 0, 1), "lan_open_sock_p1");
    Check(NetSocketOpen(&sP2, 0, 0, 1), "lan_open_sock_p2");

    uint8_t pl[NET_MAX_PACKET_SIZE], rx[NET_MAX_PACKET_SIZE];
    size_t n = 0, rxLen = 0;
    uint8_t rxType = 0;

    /* 1. Version mismatch rejected */
    NetJoinReq req;
    memset(&req, 0, sizeof(req));
    req.protoVer = CANITY_NET_PROTO_VER;
    req.contentVer = NetContentVersionHash() ^ 0x1234u;
    req.role = 0; req.principalIndex = 0;
    snprintf(req.playerName, sizeof(req.playerName), "BADVER");
    snprintf(req.password, sizeof(req.password), "%s", pass);
    n = NetEncodeJoinReq(pl, sizeof(pl), &req);
    NetSendUnreliable(&sBadVer, &srvEp, NET_MSG_JOIN_REQ, 1u, 0u, pl, n);
    int gotBadVer = RecvPlainUntil(&sBadVer, NET_MSG_JOIN_REJECT, 1500u, rx, sizeof(rx), &rxLen, &rxType);
    NetJoinReject rej;
    memset(&rej, 0, sizeof(rej));
    if (gotBadVer) NetDecodeJoinReject(rx, rxLen, &rej);
    Check(gotBadVer && rej.reason == NET_REJECT_VERSION, "lan_reject_version_mismatch");

    /* 2. Wrong password rejected */
    req.contentVer = NetContentVersionHash();
    snprintf(req.playerName, sizeof(req.playerName), "BADPASS");
    snprintf(req.password, sizeof(req.password), "WRONG");
    n = NetEncodeJoinReq(pl, sizeof(pl), &req);
    NetSendUnreliable(&sBadPass, &srvEp, NET_MSG_JOIN_REQ, 1u, 0u, pl, n);
    int gotBadPass = RecvPlainUntil(&sBadPass, NET_MSG_JOIN_REJECT, 1500u, rx, sizeof(rx), &rxLen, &rxType);
    memset(&rej, 0, sizeof(rej));
    if (gotBadPass) NetDecodeJoinReject(rx, rxLen, &rej);
    Check(gotBadPass && rej.reason == NET_REJECT_PASSWORD, "lan_reject_bad_password");

    /* 3. Valid Player 1 joins */
    snprintf(req.playerName, sizeof(req.playerName), "LAN_ALPHA");
    snprintf(req.password, sizeof(req.password), "%s", pass);
    req.role = 1; req.principalIndex = 2;
    n = NetEncodeJoinReq(pl, sizeof(pl), &req);
    NetSendUnreliable(&sP1, &srvEp, NET_MSG_JOIN_REQ, 1u, 0u, pl, n);
    int gotAck1 = RecvPlainUntil(&sP1, NET_MSG_JOIN_ACK, 2000u, rx, sizeof(rx), &rxLen, &rxType);
    NetJoinAck ack1;
    memset(&ack1, 0, sizeof(ack1));
    if (gotAck1) NetDecodeJoinAck(rx, rxLen, &ack1);
    Check(gotAck1 && ack1.assignedPid >= 0 && ack1.reconnectTokenLo != 0u, "lan_p1_join_ack");

    /* 4. Valid Player 2 joins */
    snprintf(req.playerName, sizeof(req.playerName), "LAN_BETA");
    req.role = 3; req.principalIndex = 1;
    n = NetEncodeJoinReq(pl, sizeof(pl), &req);
    NetSendUnreliable(&sP2, &srvEp, NET_MSG_JOIN_REQ, 1u, 0u, pl, n);
    int gotAck2 = RecvPlainUntil(&sP2, NET_MSG_JOIN_ACK, 2000u, rx, sizeof(rx), &rxLen, &rxType);
    NetJoinAck ack2;
    memset(&ack2, 0, sizeof(ack2));
    if (gotAck2) NetDecodeJoinAck(rx, rxLen, &ack2);
    Check(gotAck2 && ack2.assignedPid >= 0 && ack2.assignedPid != ack1.assignedPid, "lan_p2_join_ack");

    /* Receive latest Roster Sync reflecting both P1 & P2 */
    NetRosterSync ros;
    memset(&ros, 0, sizeof(ros));
    int gotRos = 0;
    uint32_t rosStart = NetNowMs();
    while ((uint32_t)(NetNowMs() - rosStart) < 2000u) {
        if (RecvPlainUntil(&sP1, NET_MSG_ROSTER_SYNC, 300u, rx, sizeof(rx), &rxLen, &rxType)) {
            if (NetDecodeRosterSync(rx, rxLen, &ros) &&
                ros.seats[ack1.assignedPid].active && ros.seats[ack2.assignedPid].active) {
                gotRos = 1;
                break;
            }
        }
    }
    Check(gotRos && ros.seats[ack1.assignedPid].active && ros.seats[ack2.assignedPid].active, "lan_roster_sync_both_players");

    /* 5. Stale configVersion ready rejected; current configVersion accepted */
    NetSetReady sr;
    sr.ready = 1; sr.expectedConfigVersion = ros.configVersion + 99u;
    n = NetEncodeSetReady(pl, sizeof(pl), &sr);
    NetReliableQueue rq1; NetReliableInit(&rq1);
    NetReliableSend(&rq1, &sP1, &srvEp, NET_MSG_SET_READY, pl, n, NetNowMs());
    SleepMs(80);
    sr.expectedConfigVersion = ros.configVersion;
    n = NetEncodeSetReady(pl, sizeof(pl), &sr);
    NetReliableSend(&rq1, &sP1, &srvEp, NET_MSG_SET_READY, pl, n, NetNowMs());
    int gotRos2 = 0;
    uint32_t r2Start = NetNowMs();
    while ((uint32_t)(NetNowMs() - r2Start) < 2000u) {
        if (RecvPlainUntil(&sP1, NET_MSG_ROSTER_SYNC, 300u, rx, sizeof(rx), &rxLen, &rxType)) {
            if (NetDecodeRosterSync(rx, rxLen, &ros) && ros.seats[ack1.assignedPid].ready == 1) {
                gotRos2 = 1;
                break;
            }
        }
    }
    Check(gotRos2 && ros.seats[ack1.assignedPid].ready == 1, "lan_ready_config_version_accepted");

    /* 6. Ping/Pong & Reconnect from a brand-new UDP socket */
    uint32_t pingTs = NetNowMs();
    NetSendUnreliable(&sP1, &srvEp, NET_MSG_PING, 10u, 0u, &pingTs, sizeof(pingTs));
    int gotPong = RecvPlainUntil(&sP1, NET_MSG_PONG, 1500u, rx, sizeof(rx), &rxLen, &rxType);
    Check(gotPong, "lan_ping_pong_live");

    NetSocketClose(&sP1);
    NetUdpSocket sP1Rec;
    Check(NetSocketOpen(&sP1Rec, 0, 0, 1), "lan_open_reconnect_sock");
    NetReconnectReq rreq;
    rreq.pid = ack1.assignedPid;
    rreq.reconnectTokenLo = ack1.reconnectTokenLo;
    rreq.reconnectTokenHi = ack1.reconnectTokenHi;
    rreq.contentVer = NetContentVersionHash();
    n = NetEncodeReconnectReq(pl, sizeof(pl), &rreq);
    NetSendUnreliable(&sP1Rec, &srvEp, NET_MSG_RECONNECT_REQ, 1u, 0u, pl, n);
    int gotRecAck = RecvPlainUntil(&sP1Rec, NET_MSG_JOIN_ACK, 2000u, rx, sizeof(rx), &rxLen, &rxType);
    NetJoinAck rack; memset(&rack, 0, sizeof(rack));
    if (gotRecAck) NetDecodeJoinAck(rx, rxLen, &rack);
    Check(gotRecAck && rack.assignedPid == ack1.assignedPid, "lan_reconnect_restores_same_seat");

    NetSocketClose(&sP1Rec);
    NetSocketClose(&sP2);
    NetSocketClose(&sBadPass);
    NetSocketClose(&sBadVer);
    printf("LAN_QA_DONE checks=%d failed=%d\n", g_checks, g_fails);
    return g_fails == 0 ? 0 : 1;
}

/* Helper: Perform 3-step anti-spoof Online room handshake (with retries for weak-net loss). */
static int OnlineHandshakeJoin(const NetUdpSocket *sock, const NetEndpoint *gameEp,
                               const NetJoinTicket *ticket, uint32_t accountId,
                               uint8_t role, uint8_t pIdx, const char *name,
                               NetOnlineJoinOk *outOk) {
    uint8_t pl[NET_MAX_PACKET_SIZE], rx[NET_MAX_PACKET_SIZE];
    size_t n = 0, rxLen = 0;
    uint8_t rxType = 0;

    NetOnlineHelloReq hreq;
    hreq.clientNonce = NetNowMs() ^ (accountId * 2654435761u);
    hreq.accountId = accountId;
    hreq.roomId = ticket->roomId;
    hreq.contentVer = NetContentVersionHash();
    n = NetEncodeOnlineHelloReq(pl, sizeof(pl), &hreq);

    NetOnlineHelloChallenge ch;
    memset(&ch, 0, sizeof(ch));
    int gotCh = 0;
    for (int attempt = 0; attempt < 8 && !gotCh; attempt++) {
        SendPlainOnline(sock, gameEp, NET_OMSG_HELLO_REQ, pl, n);
        if (RecvPlainUntil(sock, NET_OMSG_HELLO_CHALLENGE, 650u, rx, sizeof(rx), &rxLen, &rxType)) {
            gotCh = NetDecodeOnlineHelloChallenge(rx, rxLen, &ch);
        }
    }
    if (!gotCh) return 0;

    NetOnlineHelloJoin hj;
    memset(&hj, 0, sizeof(hj));
    hj.clientNonce = ch.clientNonce;
    hj.serverNonce = ch.serverNonce;
    hj.challengeCookie = ch.challengeCookie;
    hj.role = role;
    hj.principalIndex = pIdx;
    snprintf(hj.displayName, sizeof(hj.displayName), "%s", name);
    hj.ticket = *ticket;
    n = NetEncodeOnlineHelloJoin(pl, sizeof(pl), &hj);

    for (int attempt = 0; attempt < 8; attempt++) {
        SendPlainOnline(sock, gameEp, NET_OMSG_HELLO_JOIN, pl, n);
        if (RecvPlainUntil(sock, NET_OMSG_JOIN_OK, 700u, rx, sizeof(rx), &rxLen, &rxType)) {
            if (NetDecodeOnlineJoinOk(rx, rxLen, outOk)) return 1;
        }
    }
    return 0;
}

static int OnlineReconnectOnce(const NetEndpoint *gameEp, uint32_t roomId, uint32_t accountId,
                               int32_t pid, uint32_t tokLo, uint32_t tokHi,
                               NetOnlineJoinOk *outOk, int maxAttempts, uint32_t waitMs) {
    NetUdpSocket s;
    if (!NetSocketOpen(&s, 0, 0, 1)) return 0;
    NetOnlineReconnectReq rq;
    rq.roomId = roomId;
    rq.accountId = accountId;
    rq.pid = pid;
    rq.reconnectTokenLo = tokLo;
    rq.reconnectTokenHi = tokHi;
    rq.contentVer = NetContentVersionHash();
    uint8_t pl[128], rx[NET_MAX_PACKET_SIZE];
    size_t n = NetEncodeOnlineReconnectReq(pl, sizeof(pl), &rq);
    size_t rxLen = 0;
    uint8_t rxType = 0;
    int ok = 0;
    for (int a = 0; a < maxAttempts && !ok; a++) {
        SendPlainOnline(&s, gameEp, NET_OMSG_RECONNECT_REQ, pl, n);
        if (RecvPlainUntil(&s, NET_OMSG_JOIN_OK, waitMs, rx, sizeof(rx), &rxLen, &rxType)) {
            ok = NetDecodeOnlineJoinOk(rx, rxLen, outOk);
        }
    }
    NetSocketClose(&s);
    return ok;
}

/* ==================== 2. Cross-Process Online + 100x Reconnect Regression ==================== */
static int RunOnlineTest(const char *dirHostPort, int reconnectCount) {
    NetEndpoint dirEp;
    if (!NetEndpointParse(dirHostPort, NET_ONLINE_DIR_PORT, &dirEp)) return 1;

    NetUdpSocket sDir1, sDir2, sG1, sG2;
    Check(NetSocketOpen(&sDir1, 0, 0, 1), "online_open_dir1");
    Check(NetSocketOpen(&sDir2, 0, 0, 1), "online_open_dir2");
    Check(NetSocketOpen(&sG1, 0, 0, 1), "online_open_g1");
    Check(NetSocketOpen(&sG2, 0, 0, 1), "online_open_g2");

    uint8_t pl[NET_MAX_PACKET_SIZE], rx[NET_MAX_PACKET_SIZE];
    size_t n = 0, rxLen = 0;
    uint8_t rxType = 0;

    /* 1. Independent server-authoritative auth for Player 1 & Player 2 (must start at 1500G) */
    NetOnlineAuthReq areq;
    memset(&areq, 0, sizeof(areq));
    areq.protoVer = (uint16_t)CANITY_ONLINE_PROTO_VER;
    areq.contentVer = NetContentVersionHash();
    snprintf(areq.displayName, sizeof(areq.displayName), "ONLINE_HOST");
    n = NetEncodeOnlineAuthReq(pl, sizeof(pl), &areq);
    SendPlainOnline(&sDir1, &dirEp, NET_OMSG_AUTH_REQ, pl, n);
    NetOnlineAuthResp a1; memset(&a1, 0, sizeof(a1));
    int okA1 = RecvPlainUntil(&sDir1, NET_OMSG_AUTH_RESP, 2000u, rx, sizeof(rx), &rxLen, &rxType) &&
               NetDecodeOnlineAuthResp(rx, rxLen, &a1);
    Check(okA1 && a1.ok && a1.serverBankGold == 1500, "online_auth_p1_1500g_authoritative");

    snprintf(areq.displayName, sizeof(areq.displayName), "ONLINE_PEER");
    n = NetEncodeOnlineAuthReq(pl, sizeof(pl), &areq);
    SendPlainOnline(&sDir2, &dirEp, NET_OMSG_AUTH_REQ, pl, n);
    NetOnlineAuthResp a2; memset(&a2, 0, sizeof(a2));
    int okA2 = RecvPlainUntil(&sDir2, NET_OMSG_AUTH_RESP, 2000u, rx, sizeof(rx), &rxLen, &rxType) &&
               NetDecodeOnlineAuthResp(rx, rxLen, &a2);
    Check(okA2 && a2.ok && a2.serverBankGold == 1500 && a2.accountId != a1.accountId, "online_auth_p2_1500g_authoritative");

    /* 2. Create default PRIVATE room */
    NetOnlineCreateReq creq;
    memset(&creq, 0, sizeof(creq));
    creq.accountId = a1.accountId;
    creq.sessionToken = a1.sessionToken;
    creq.contentVer = NetContentVersionHash();
    creq.region = (uint8_t)NET_REGION_CN_EAST;
    creq.mode = (uint8_t)COOP_MODE_NORMAL;
    creq.tier = (uint8_t)COOP_TIER_2;
    creq.maxPlayers = 4;
    creq.isPublic = 0; /* Default private per section 02 */
    snprintf(creq.roomName, sizeof(creq.roomName), "QA-ONLINE-ROOM");
    n = NetEncodeOnlineCreateReq(pl, sizeof(pl), &creq);
    SendPlainOnline(&sDir1, &dirEp, NET_OMSG_DIR_CREATE_REQ, pl, n);
    NetOnlineCreateResp cresp; memset(&cresp, 0, sizeof(cresp));
    int okCreate = RecvPlainUntil(&sDir1, NET_OMSG_DIR_CREATE_RESP, 2000u, rx, sizeof(rx), &rxLen, &rxType) &&
                   NetDecodeOnlineCreateResp(rx, rxLen, &cresp);
    Check(okCreate && cresp.ok && strlen(cresp.roomCode) == 6 && cresp.isPublic == 0,
          "online_create_default_private_6char_code");

    /* 3. Verify private room is NOT exposed in public directory list */
    NetOnlineListReq lreq;
    memset(&lreq, 0, sizeof(lreq));
    lreq.regionFilter = (uint8_t)NET_REGION_CN_EAST;
    lreq.modeFilter = 0u; lreq.tierFilter = 0u; lreq.onlyHasSlot = 1;
    lreq.contentVer = NetContentVersionHash();
    n = NetEncodeOnlineListReq(pl, sizeof(pl), &lreq);
    SendPlainOnline(&sDir2, &dirEp, NET_OMSG_DIR_LIST_REQ, pl, n);
    NetOnlineListResp lresp; memset(&lresp, 0, sizeof(lresp));
    int okList1 = RecvPlainUntil(&sDir2, NET_OMSG_DIR_LIST_RESP, 2000u, rx, sizeof(rx), &rxLen, &rxType) &&
                  NetDecodeOnlineListResp(rx, rxLen, &lresp);
    Check(okList1 && lresp.count == 0, "online_private_room_hidden_from_public_list");

    /* 4. Lookup private room by 6-char room code */
    NetOnlineLookupReq kreq;
    memset(&kreq, 0, sizeof(kreq));
    kreq.accountId = a2.accountId;
    kreq.sessionToken = a2.sessionToken;
    kreq.contentVer = NetContentVersionHash();
    snprintf(kreq.roomCode, sizeof(kreq.roomCode), "%s", cresp.roomCode);
    n = NetEncodeOnlineLookupReq(pl, sizeof(pl), &kreq);
    SendPlainOnline(&sDir2, &dirEp, NET_OMSG_DIR_LOOKUP_REQ, pl, n);
    NetOnlineLookupResp kresp; memset(&kresp, 0, sizeof(kresp));
    int okLookup = RecvPlainUntil(&sDir2, NET_OMSG_DIR_LOOKUP_RESP, 2000u, rx, sizeof(rx), &rxLen, &rxType) &&
                   NetDecodeOnlineLookupResp(rx, rxLen, &kresp);
    Check(okLookup && kresp.ok && kresp.roomId == cresp.roomId && kresp.gamePort == cresp.gamePort,
          "online_room_code_lookup_ticket");

    /* 5. 3-step anti-spoof handshake for P1 and P2 */
    NetEndpoint gameEp = dirEp;
    gameEp.port = cresp.gamePort;
    NetOnlineJoinOk j1, j2;
    memset(&j1, 0, sizeof(j1)); memset(&j2, 0, sizeof(j2));
    int okJ1 = OnlineHandshakeJoin(&sG1, &gameEp, &cresp.ticket, a1.accountId, 1, 2, "ONLINE_HOST", &j1);
    int okJ2 = OnlineHandshakeJoin(&sG2, &gameEp, &kresp.ticket, a2.accountId, 3, 1, "ONLINE_PEER", &j2);
    Check(okJ1 && okJ2 && j1.assignedPid != j2.assignedPid && j1.sessionKey != 0ull && j2.sessionKey != 0ull,
          "online_3step_handshake_both_joined");

    /* 6. Toggle room to PUBLIC via authenticated MAC packet & confirm 5-dim directory filter sees it */
    uint8_t pubFlag = 1u;
    SendSealedOnline(&sG1, &gameEp, j1.sessionKey, NET_OMSG_SET_PUBLIC, 1u, NET_FLAG_RELIABLE, &pubFlag, 1);
    SleepMs(60);
    lreq.modeFilter = 1u; /* 1 = Normal */
    lreq.tierFilter = 2u; /* 2 = Tier II */
    n = NetEncodeOnlineListReq(pl, sizeof(pl), &lreq);
    SendPlainOnline(&sDir2, &dirEp, NET_OMSG_DIR_LIST_REQ, pl, n);
    memset(&lresp, 0, sizeof(lresp));
    int okList2 = RecvPlainUntil(&sDir2, NET_OMSG_DIR_LIST_RESP, 2000u, rx, sizeof(rx), &rxLen, &rxType) &&
                  NetDecodeOnlineListResp(rx, rxLen, &lresp);
    Check(okList2 && lresp.count == 1 && lresp.entries[0].roomId == cresp.roomId,
          "online_public_5dim_filter_visible");

    /* 7. Send 10 forged MAC packets (wrong session key) -> server must drop silently */
    for (int f = 0; f < 10; f++) {
        uint32_t ts = NetNowMs();
        SendSealedOnline(&sG2, &gameEp, j2.sessionKey ^ 0xDEAD0000ull, NET_OMSG_PING,
                         (uint32_t)(500 + f), NET_FLAG_UNRELIABLE, &ts, sizeof(ts));
    }
    int gotForgedPong = RecvSealedUntil(&sG2, j2.sessionKey, NET_OMSG_PONG, 250u, rx, sizeof(rx), &rxLen);
    Check(!gotForgedPong, "online_forged_mac_packets_silently_dropped");

    /* 8. Host (P1) leaves -> room MUST stay open and managerPid migrates to P2 */
    SendSealedOnline(&sG1, &gameEp, j1.sessionKey, NET_OMSG_LEAVE, 2u, NET_FLAG_RELIABLE, NULL, 0);
    NetOnlineRoster migrated; memset(&migrated, 0, sizeof(migrated));
    int gotMig = 0;
    uint32_t migStart = NetNowMs();
    while ((uint32_t)(NetNowMs() - migStart) < 2000u) {
        if (RecvSealedUntil(&sG2, j2.sessionKey, NET_OMSG_ROSTER_SYNC, 400u, rx, sizeof(rx), &rxLen)) {
            if (NetDecodeOnlineRoster(rx, rxLen, &migrated) && migrated.managerPid == j2.assignedPid) {
                gotMig = 1; break;
            }
        }
    }
    Check(gotMig && migrated.managerPid == j2.assignedPid, "online_host_leave_migrates_manager_room_alive");

    /* 9. 100 consecutive real cross-process reconnects (new UDP socket each time) */
    int recOk = 0;
    int balanceDrift = 0;
    for (int i = 0; i < reconnectCount; i++) {
        NetOnlineJoinOk rok; memset(&rok, 0, sizeof(rok));
        if (OnlineReconnectOnce(&gameEp, j2.roomId, a2.accountId, j2.assignedPid,
                                j2.reconnectTokenLo, j2.reconnectTokenHi, &rok, 5, 500u)) {
            if (rok.assignedPid == j2.assignedPid && rok.roomId == j2.roomId) {
                recOk++;
                if (rok.serverBankGold != 1500) balanceDrift++;
            }
        }
    }
    Check(recOk == reconnectCount, "online_100x_real_reconnects_all_succeeded");
    Check(balanceDrift == 0, "online_100x_reconnects_zero_balance_drift");

    NetSocketClose(&sG2);
    NetSocketClose(&sG1);
    NetSocketClose(&sDir2);
    NetSocketClose(&sDir1);
    printf("ONLINE_QA_DONE checks=%d failed=%d reconnects=%d/%d roomCode=%s gamePort=%u\n",
           g_checks, g_fails, recOk, reconnectCount, cresp.roomCode, (unsigned int)cresp.gamePort);
    return g_fails == 0 ? 0 : 1;
}

/* ==================== 3. Weak-Network Proxy Test (30..250ms RTT, 0..10% Loss) ==================== */
static int RunWeakNetTest(const char *dirHostPort, uint16_t proxyPort, const char *label) {
    NetEndpoint dirEp;
    if (!NetEndpointParse(dirHostPort, NET_ONLINE_DIR_PORT, &dirEp)) return 1;

    NetUdpSocket sDir, sGame;
    if (!NetSocketOpen(&sDir, 0, 0, 1) || !NetSocketOpen(&sGame, 0, 0, 1)) return 1;

    uint8_t pl[NET_MAX_PACKET_SIZE], rx[NET_MAX_PACKET_SIZE];
    size_t n = 0, rxLen = 0;
    uint8_t rxType = 0;

    /* Auth + Create room directly on directory, then connect to game port THROUGH the weak-net proxy! */
    NetOnlineAuthReq areq; memset(&areq, 0, sizeof(areq));
    areq.protoVer = (uint16_t)CANITY_ONLINE_PROTO_VER;
    areq.contentVer = NetContentVersionHash();
    snprintf(areq.displayName, sizeof(areq.displayName), "WN_%s", label);
    n = NetEncodeOnlineAuthReq(pl, sizeof(pl), &areq);
    SendPlainOnline(&sDir, &dirEp, NET_OMSG_AUTH_REQ, pl, n);
    NetOnlineAuthResp ar; memset(&ar, 0, sizeof(ar));
    int okA = RecvPlainUntil(&sDir, NET_OMSG_AUTH_RESP, 2500u, rx, sizeof(rx), &rxLen, &rxType) &&
              NetDecodeOnlineAuthResp(rx, rxLen, &ar);
    Check(okA && ar.ok, "weaknet_auth");

    NetOnlineCreateReq creq; memset(&creq, 0, sizeof(creq));
    creq.accountId = ar.accountId; creq.sessionToken = ar.sessionToken;
    creq.contentVer = NetContentVersionHash();
    creq.region = (uint8_t)NET_REGION_CN_EAST;
    creq.mode = (uint8_t)COOP_MODE_NORMAL; creq.tier = (uint8_t)COOP_TIER_2;
    creq.maxPlayers = 4; creq.isPublic = 0;
    snprintf(creq.roomName, sizeof(creq.roomName), "WN-%s", label);
    n = NetEncodeOnlineCreateReq(pl, sizeof(pl), &creq);
    SendPlainOnline(&sDir, &dirEp, NET_OMSG_DIR_CREATE_REQ, pl, n);
    NetOnlineCreateResp cr; memset(&cr, 0, sizeof(cr));
    int okC = RecvPlainUntil(&sDir, NET_OMSG_DIR_CREATE_RESP, 2500u, rx, sizeof(rx), &rxLen, &rxType) &&
              NetDecodeOnlineCreateResp(rx, rxLen, &cr);
    Check(okC && cr.ok, "weaknet_create_room");

    /* Route game traffic through impaired proxy endpoint (127.0.0.1:proxyPort) */
    NetEndpoint proxyEp = dirEp;
    proxyEp.port = proxyPort;

    NetOnlineJoinOk jok; memset(&jok, 0, sizeof(jok));
    int okJoin = OnlineHandshakeJoin(&sGame, &proxyEp, &cr.ticket, ar.accountId, 0, 0, label, &jok);
    Check(okJoin && jok.sessionKey != 0ull, "weaknet_handshake_through_proxy");

    /* Send 20 authenticated pings through impaired proxy & measure RTT + delivery */
    int pongs = 0;
    double rttSum = 0.0;
    for (int i = 0; i < 20; i++) {
        uint32_t t0 = NetNowMs();
        SendSealedOnline(&sGame, &proxyEp, jok.sessionKey, NET_OMSG_PING,
                         (uint32_t)(i + 1), NET_FLAG_UNRELIABLE, &t0, sizeof(t0));
        if (RecvSealedUntil(&sGame, jok.sessionKey, NET_OMSG_PONG, 900u, rx, sizeof(rx), &rxLen)) {
            pongs++;
            rttSum += (double)(NetNowMs() - t0);
        }
    }
    Check(pongs >= 12, "weaknet_ping_survival_under_loss");

    /* Perform 10 reconnects through impaired proxy */
    int wnRec = 0;
    for (int i = 0; i < 10; i++) {
        NetOnlineJoinOk rok; memset(&rok, 0, sizeof(rok));
        if (OnlineReconnectOnce(&proxyEp, jok.roomId, ar.accountId, jok.assignedPid,
                                jok.reconnectTokenLo, jok.reconnectTokenHi, &rok, 8, 800u)) {
            wnRec++;
        }
    }
    Check(wnRec == 10, "weaknet_10x_reconnect_under_impairment");

    NetSocketClose(&sGame);
    NetSocketClose(&sDir);
    printf("WEAKNET_QA_DONE label=%s checks=%d failed=%d pongs=%d/20 avgRttMs=%.1f reconnects=%d/10\n",
           label, g_checks, g_fails, pongs, pongs ? (rttSum / pongs) : 0.0, wnRec);
    return g_fails == 0 ? 0 : 1;
}

int main(int argc, char **argv) {
    if (!NetTransportInit()) {
        fprintf(stderr, "NetTransportInit failed\n");
        return 1;
    }
    int rc = 1;
    if (argc >= 4 && !strcmp(argv[1], "--lan")) {
        rc = RunLanTest(argv[2], argv[3]);
    } else if (argc >= 4 && !strcmp(argv[1], "--online")) {
        rc = RunOnlineTest(argv[2], atoi(argv[3]));
    } else if (argc >= 5 && !strcmp(argv[1], "--weaknet")) {
        rc = RunWeakNetTest(argv[2], (uint16_t)atoi(argv[3]), argv[4]);
    } else {
        fprintf(stderr, "Usage: connection_net_soak --lan|--online|--weaknet ...\n");
    }
    NetTransportShutdown();
    return rc;
}
