#ifndef CANITY_NET_ONLINE_H
#define CANITY_NET_ONLINE_H

#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#include "coop/coop_types.h"
#include "network/net_online_protocol.h"
#include "network/net_online_ledger.h"

/* CANITY 2.6.0 Connection (C3 Online)
 * Client-side online session controller:
 *   - Independent account auth (never imports offline SP or LAN bank/skills)
 *   - Regional public directory with 5-way filtering (region/ping/mode/tier/slots)
 *   - 6-char room code lookup & private/public dedicated room creation
 *   - 3-step anti-spoof cross-network handshake + SipHash authenticated transport
 *   - Seamless manager authority migration when creator leaves (room stays alive)
 *   - 120s reconnect seat recovery & server-authoritative receipt sync */

typedef enum {
    ONLINE_STATE_OFFLINE    = 0,
    ONLINE_STATE_AUTHING    = 1,
    ONLINE_STATE_READY      = 2, /* Authenticated with directory, browsing */
    ONLINE_STATE_HANDSHAKE  = 3, /* Connecting to dedicated room instance */
    ONLINE_STATE_LOBBY      = 4,
    ONLINE_STATE_VERIFYING  = 5,
    ONLINE_STATE_IN_MATCH   = 6
} NetOnlineState;

typedef struct {
    NetOnlineRoomEntry info;
    int                pingMs;
    int                versionMatch;
} NetOnlineListedRoom;

void NetOnlineInit(void);
void NetOnlineShutdown(void);
/* Returns 1 when an Online dedicated match owns the current simulation frame. */
int  NetOnlineTick(float dt);

/* Directory & Auth */
int  NetOnlineConnectDirectory(const char *dirAddr);
int  NetOnlineIsAuthenticated(void);
int  NetOnlineRefreshPublicList(NetOnlineRegion regionFilter, int modeFilter,
                                int tierFilter, int maxPingMs, int onlyHasSlot);
int  NetOnlineListCount(void);
const NetOnlineListedRoom *NetOnlineListAt(int index);

/* Room Creation / Joining / Reconnect */
int  NetOnlineCreateRoom(const char *roomName, const char *password,
                         NetOnlineRegion region, CoopMode mode, CoopTier tier,
                         int maxPlayers, int isPublic);
int  NetOnlineJoinByCode(const char *roomCode, const char *password);
int  NetOnlineJoinPublicIndex(int listIndex, const char *password);
int  NetOnlineCanReconnect(void);
int  NetOnlineReconnect(void);
void NetOnlineLeaveRoom(void);

/* Lobby & Manager Operations (creator/manager can edit rules/visibility/start, never settlement) */
int  NetOnlineIsManager(void);
int  NetOnlineSetVoiceRule(int enabled);
int  NetOnlineTogglePublic(void);
int  NetOnlineUpdateRules(CoopMode mode, CoopTier tier, int maxPlayers,
                          const char *roomName, const char *password);
int  NetOnlineSetLocalRole(int role);
int  NetOnlineSetLocalPrincipal(int principalIndex);
int  NetOnlineToggleReady(void);
int  NetOnlineStartCountdown(int start);

/* Queries for shared Lobby / Hub UI */
NetOnlineState           NetOnlineGetState(void);
int                      NetOnlineInRoom(void);
int                      NetOnlineGetLocalPid(void);
int                      NetOnlineServerBankGold(void);
uint32_t                 NetOnlineAccountId(void);
const NetOnlineRoster   *NetOnlineGetRoster(void);
const OnlineClientIdentity *NetOnlineGetIdentity(void);
OnlineClientIdentity       *NetOnlineGetIdentityMut(void);
void                        NetOnlineSaveIdentityNow(void);
int                      NetOnlineLastRttMs(void);
const char              *NetOnlineStatusText(int zh);
int                      NetOnlineStatusIsError(void);
void                     NetOnlineClearStatus(void);

#endif /* CANITY_NET_ONLINE_H */
