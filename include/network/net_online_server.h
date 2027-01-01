#ifndef CANITY_NET_ONLINE_SERVER_H
#define CANITY_NET_ONLINE_SERVER_H

#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#include "network/net_online_protocol.h"
#include "network/net_online_ledger.h"
#include "network/net_server_validate.h"
#include "network/net_transport.h"

/* CANITY 2.6.0 Connection (C3 Online)
 * Headless Online Regional Directory + Dedicated Authoritative Room Pool.
 *
 * Guarantees (sections 09.1, 09.3, 10):
 *   - Independent session auth & short-lived signed join tickets (no Steam required)
 *   - Default-private rooms with 6-char room code + optional password + public browsing
 *   - Creator/manager departure migrates management to next member; room never closes
 *   - Server-authoritative online ledger (1,500G fresh; blocks offline/LAN asset injection)
 *   - Challenge-response handshake, SipHash MAC packets, rate-limiting & input validation */

typedef struct {
    uint16_t        dirPort;
    uint16_t        gamePortBase;
    NetOnlineRegion defaultRegion;
    uint64_t        clusterSecret;
    char            dataDir[260];
} OnlineServerConfig;

int  OnlineServerStart(const OnlineServerConfig *cfg);
void OnlineServerTick(float dt);
void OnlineServerShutdown(void);
int  OnlineServerActiveRoomCount(void);
int  OnlineServerConnectedPlayerCount(void);
uint16_t OnlineServerDirPort(void);

#endif /* CANITY_NET_ONLINE_SERVER_H */
