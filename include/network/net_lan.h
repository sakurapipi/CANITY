#ifndef CANITY_NET_LAN_H
#define CANITY_NET_LAN_H

#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#include "coop/coop_types.h"
#include "network/net_protocol.h"
#include "network/net_transport.h"

/* CANITY 2.6.0 Connection (C2 LAN)
 * High-level LAN session coordinator (Listen Host, Headless Host, Client),
 * LAN broadcast discovery list, 120s reconnect recovery, and isolated LAN save. */

#define NET_LAN_MAX_ROOMS        16
#define NET_LAN_STATUS_TEXT_MAX  160

typedef enum {
    NET_ROLE_NONE   = 0,
    NET_ROLE_HOST   = 1,
    NET_ROLE_CLIENT = 2
} NetLanRole;

typedef enum {
    NET_PHASE_IDLE      = 0,
    NET_PHASE_CONNECTING = 1,
    NET_PHASE_LOBBY     = 2,
    NET_PHASE_VERIFYING = 3,
    NET_PHASE_IN_MATCH  = 4
} NetLanPhase;

typedef struct {
    int         valid;
    NetEndpoint endpoint;
    char        addrText[32];
    char        roomName[NET_NAME_MAX];
    char        hostName[NET_NAME_MAX];
    uint16_t    protoVer;
    uint32_t    contentVer;
    int         versionMatch;
    CoopMode    mode;
    CoopTier    tier;
    int         playerCount;
    int         maxPlayers;
    int         hasPassword;
    int         inMatch;
    int         pingMs;
    uint32_t    lastSeenMs;
} NetLanDiscoveredRoom;

typedef struct {
    int      hasResume;
    char     hostAddr[32];
    char     roomName[NET_NAME_MAX];
    int      pid;
    uint32_t matchId;
    uint32_t tokenLo;
    uint32_t tokenHi;
    uint32_t savedUnixSec;
} NetLanResumeTicket;

typedef struct {
    uint32_t magic;
    uint32_t version;
    int32_t  bankGold;          /* Isolated LAN bank; starts at 1500G */
    int32_t  preferredRole;     /* 0..3 */
    int32_t  preferredPrincipal;/* 0..5 */
    int32_t  endlessWarned;     /* 1 after first Endless warning shown */
    char     playerName[NET_NAME_MAX];
    NetLanResumeTicket resume;
} CoopLanProfile;

typedef struct {
    uint32_t magic;
    uint32_t version;
    int32_t  valid;
    uint32_t matchId;
    uint32_t seed;
    int32_t  mode;
    int32_t  tier;
    int32_t  floor;
    int32_t  playerCount;
    char     roomName[NET_NAME_MAX];
    int32_t  seatRole[COOP_MAX_PLAYERS];
    int32_t  seatPrincipal[COOP_MAX_PLAYERS];
    int32_t  seatCarryGold[COOP_MAX_PLAYERS];
} CoopLanCheckpoint;

/* Isolated LAN save API (coop_lan_save.c) — zero sharing with single-player bank/saves. */
void CoopLanSaveLoadProfile(CoopLanProfile *out);
int  CoopLanSaveWriteProfile(const CoopLanProfile *p);
void CoopLanSaveClearResume(CoopLanProfile *p);
void CoopLanSaveLoadCheckpoint(CoopLanCheckpoint *out);
int  CoopLanSaveWriteCheckpoint(const CoopLanCheckpoint *cp);
void CoopLanSaveClearCheckpoint(void);

/* Lifecycle & main-loop tick. */
void NetLanInit(void);
void NetLanShutdown(void);
/* Returns 1 if LAN coop owns the current gameplay frame simulation. */
int  NetLanTick(float dt);

/* LAN discovery (broadcast + localhost probe). */
void NetLanDiscoverStart(void);
void NetLanDiscoverStop(void);
void NetLanDiscoverRefresh(void);
int  NetLanRoomCount(void);
const NetLanDiscoveredRoom *NetLanRoomAt(int index);

/* Hosting & joining. */
int  NetLanHostStart(const char *roomName, const char *password,
                     CoopMode mode, CoopTier tier, int maxPlayers,
                     uint16_t preferredPort, int headlessDedicated);
int  NetLanJoin(const char *ipPortText, const char *password);
int  NetLanCanRestoreHostFloor(void);
int  NetLanRestoreHostFloor(void);
int  NetLanCanReconnect(void);
int  NetLanReconnect(void);
void NetLanLeaveRoom(int saveCheckpointIfHost);

/* Lobby actions (host public rules vs personal config vs ready vs 5s countdown). */
int  NetLanHostUpdateRules(CoopMode mode, CoopTier tier, int maxPlayers,
                           const char *roomName, const char *password);
int  NetLanSetLocalRole(int role);
int  NetLanSetLocalPrincipal(int principalIndex);
int  NetLanToggleReady(void);
int  NetLanHostStartCountdown(int start);

/* Queries for UI and gameplay integration. */
NetLanRole  NetLanGetRole(void);
NetLanPhase NetLanGetPhase(void);
int         NetLanGetLocalPid(void);
uint16_t    NetLanGetHostPort(void);
const NetRosterSync *NetLanGetRoster(void);
const CoopLanProfile *NetLanGetProfile(void);
CoopLanProfile       *NetLanGetProfileMut(void);
void                  NetLanSaveProfileNow(void);
int                   NetLanHasCheckpoint(CoopLanCheckpoint *outOpt);

/* Localized status / rejection feedback banner. */
const char *NetLanStatusText(int zh);
int         NetLanStatusIsError(void);
void        NetLanClearStatus(void);
int         NetLanLastRttMs(void);

#endif /* CANITY_NET_LAN_H */
