#ifndef CANITY_NET_ONLINE_PROTOCOL_H
#define CANITY_NET_ONLINE_PROTOCOL_H

#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#include "network/net_protocol.h"

/* CANITY 2.6.0 Connection (C3 Online)
 * Wire protocol for regional directory, session auth, short-lived join tickets,
 * 6-char room codes, public/private room filtering, cross-network challenge
 * handshake, authenticated MAC tags, host-authority migration, and dedicated
 * authoritative servers. Pure C99, zero Winsock leakage. */

#define CANITY_ONLINE_PROTO_VER      2603u
#define NET_ONLINE_DIR_PORT          26300
#define NET_ONLINE_GAME_PORT_BASE    26310
#define NET_ONLINE_MAX_INSTANCES     16
#define NET_ONLINE_ROOM_CODE_LEN     6
#define NET_ONLINE_CODE_BUF          8
#define NET_ONLINE_MAX_LIST_ROOMS    24
#define NET_ONLINE_TICKET_TTL_S      300u
#define NET_ONLINE_RATE_WINDOW_MS    10000u
#define NET_ONLINE_CODE_TRIES_MAX    12

typedef enum {
    NET_REGION_ALL     = 0,
    NET_REGION_CN_EAST = 1,
    NET_REGION_AP_EAST = 2,
    NET_REGION_US_WEST = 3,
    NET_REGION_EU_CENT = 4,
    NET_REGION_COUNT   = 5
} NetOnlineRegion;

/* Online wire message types (distinct range 100..191 to coexist cleanly with C2 LAN). */
typedef enum {
    NET_OMSG_AUTH_REQ          = 100, /* Independent account / guest login -> sessionToken + authoritative balance */
    NET_OMSG_AUTH_RESP         = 101,
    NET_OMSG_DIR_LIST_REQ      = 102, /* Filtered public room directory query */
    NET_OMSG_DIR_LIST_RESP     = 103,
    NET_OMSG_DIR_CREATE_REQ    = 104, /* Allocate dedicated room instance (default private) */
    NET_OMSG_DIR_CREATE_RESP   = 105,
    NET_OMSG_DIR_LOOKUP_REQ    = 106, /* Room code + optional password -> short-lived joinTicket + game port */
    NET_OMSG_DIR_LOOKUP_RESP   = 107,
    NET_OMSG_DIR_HEARTBEAT     = 108, /* Dedicated server -> directory liveness & player count sync */
    NET_OMSG_DIR_ERROR         = 109,

    NET_OMSG_HELLO_REQ         = 120, /* Cross-network handshake step 1: client nonce + account */
    NET_OMSG_HELLO_CHALLENGE   = 121, /* Step 2: server anti-spoof challenge cookie */
    NET_OMSG_HELLO_JOIN        = 122, /* Step 3: cookie proof + short-lived signed joinTicket */
    NET_OMSG_JOIN_OK           = 123, /* Confirmed seat + session MAC key + reconnect token */
    NET_OMSG_JOIN_DENY         = 124,
    NET_OMSG_RECONNECT_REQ     = 125, /* 120s seat recovery with account + reconnectToken */
    NET_OMSG_LEAVE             = 126,

    NET_OMSG_ROSTER_SYNC       = 130, /* Includes roomCode, isPublic, region, managerPid (host migration) */
    NET_OMSG_SET_PUBLIC        = 131, /* Manager toggles room visibility (private default / public) */
    NET_OMSG_SET_RULES         = 132, /* Manager updates mode/tier/maxPlayers/name/password */
    NET_OMSG_SET_PLAYER_CFG    = 133, /* Player updates role / principalIndex (checked against server ledger) */
    NET_OMSG_SET_READY         = 134, /* Ready with expectedConfigVersion */
    NET_OMSG_START_REQ         = 135, /* Manager starts/cancels 5s countdown */
    NET_OMSG_TRANSFER_MGR      = 136, /* Manager voluntarily hands off room management */

    NET_OMSG_FLOOR_SYNC        = 140,
    NET_OMSG_MAP_VERIFY        = 141,
    NET_OMSG_MATCH_BEGIN       = 142,
    NET_OMSG_MATCH_ABORT       = 143,
    NET_OMSG_FLOOR_ADVANCE     = 144,

    NET_OMSG_INPUT_BATCH       = 150, /* Authenticated 60Hz client intent (validated server-side) */
    NET_OMSG_WORLD_SNAPSHOT    = 151, /* 25Hz authoritative server snapshot */
    NET_OMSG_RECEIPT_SYNC      = 152, /* Server-authoritative balance & tx receipt confirmation */
    NET_OMSG_PING              = 153,
    NET_OMSG_PONG              = 154,
    NET_OMSG_COOP_PING         = 155,
    NET_OMSG_VOICE_FRAME       = 156,
    NET_OMSG_FIELD_STATE       = 160,
    NET_OMSG_VOICE_RULE        = 161 /* manager-only in-match rule; one byte */
} NetOnlineMsgType;

typedef enum {
    NET_OERR_NONE          = 0,
    NET_OERR_VERSION       = 1,
    NET_OERR_AUTH_INVALID  = 2,
    NET_OERR_RATE_LIMITED  = 3,
    NET_OERR_ROOM_NOT_FOUND = 4,
    NET_OERR_PASSWORD      = 5,
    NET_OERR_ROOM_FULL     = 6,
    NET_OERR_IN_PROGRESS   = 7,
    NET_OERR_TICKET_EXPIRED = 8,
    NET_OERR_TICKET_BAD_SIG = 9,
    NET_OERR_NO_INSTANCE   = 10,
    NET_OERR_NO_SEAT       = 11,
    NET_OERR_NOT_MANAGER   = 12,
    NET_OERR_FUNDS_LOW     = 13,
    NET_OERR_MAP_MISMATCH  = 14,
    NET_OERR_OFFLINE_ASSET = 15  /* Attempt to inject unauthorized offline/LAN gold */
} NetOnlineError;

/* Short-lived signed join ticket issued by Directory, verified by Dedicated Server. */
typedef struct {
    uint32_t roomId;
    uint32_t accountId;
    uint32_t issuedUnixSec;
    uint32_t expireUnixSec;
    uint8_t  canManage;
    uint8_t  isReconnect;
    uint16_t reserved;
    uint64_t macTag; /* SipHash-2-4 signature using directory-server shared secret */
} NetJoinTicket;

typedef struct {
    uint16_t protoVer;
    uint32_t contentVer;
    uint32_t accountId;       /* 0 = register new independent online account */
    uint64_t accountSecret;   /* Client-persisted secret for existing account */
    char     displayName[NET_NAME_MAX];
} NetOnlineAuthReq;

typedef struct {
    uint8_t  ok;
    uint8_t  errCode;
    uint32_t accountId;
    uint64_t accountSecret;
    uint64_t sessionToken;
    int32_t  serverBankGold;  /* Authoritative online bank balance (1,500G fresh) */
    uint32_t serverUnixSec;
    char     displayName[NET_NAME_MAX];
} NetOnlineAuthResp;

typedef struct {
    uint8_t  regionFilter;    /* NET_REGION_ALL = any */
    uint8_t  modeFilter;      /* 0 = all, 1 = normal, 2 = endless */
    uint8_t  tierFilter;      /* 0 = all, 1..4 = tier I..IV */
    uint8_t  onlyHasSlot;     /* 1 = exclude full rooms */
    uint16_t maxPingMs;       /* 0 = unlimited */
    uint32_t clientTimeMs;
    uint32_t contentVer;
} NetOnlineListReq;

typedef struct {
    uint32_t roomId;
    uint16_t gamePort;
    uint32_t contentVer;
    uint8_t  region;
    uint8_t  mode;
    uint8_t  tier;
    uint8_t  playerCount;
    uint8_t  maxPlayers;
    uint8_t  hasPassword;
    uint8_t  inMatch;
    char     roomCode[NET_ONLINE_CODE_BUF];
    char     roomName[NET_NAME_MAX];
    char     managerName[NET_NAME_MAX];
} NetOnlineRoomEntry;

typedef struct {
    uint32_t echoTimeMs;
    uint8_t  count;
    NetOnlineRoomEntry entries[NET_ONLINE_MAX_LIST_ROOMS];
} NetOnlineListResp;

typedef struct {
    uint32_t accountId;
    uint64_t sessionToken;
    uint32_t contentVer;
    uint8_t  region;
    uint8_t  mode;
    uint8_t  tier;
    uint8_t  maxPlayers;
    uint8_t  isPublic;        /* Default 0 (private) per section 02 */
    char     roomName[NET_NAME_MAX];
    char     password[NET_PASS_MAX];
} NetOnlineCreateReq;

typedef struct {
    uint8_t  ok;
    uint8_t  errCode;
    uint32_t roomId;
    uint16_t gamePort;
    uint8_t  region;
    uint8_t  isPublic;
    char     roomCode[NET_ONLINE_CODE_BUF];
    NetJoinTicket ticket;
} NetOnlineCreateResp;

typedef struct {
    uint32_t accountId;
    uint64_t sessionToken;
    uint32_t contentVer;
    uint32_t roomId;          /* Optional: lookup by roomId when browsing public list */
    char     roomCode[NET_ONLINE_CODE_BUF];
    char     password[NET_PASS_MAX];
} NetOnlineLookupReq;

typedef struct {
    uint8_t  ok;
    uint8_t  errCode;
    uint32_t roomId;
    uint16_t gamePort;
    uint8_t  region;
    uint8_t  isPublic;
    char     roomCode[NET_ONLINE_CODE_BUF];
    char     roomName[NET_NAME_MAX];
    NetJoinTicket ticket;
} NetOnlineLookupResp;

typedef struct {
    uint32_t clientNonce;
    uint32_t accountId;
    uint32_t roomId;
    uint32_t contentVer;
} NetOnlineHelloReq;

typedef struct {
    uint32_t clientNonce;
    uint32_t serverNonce;
    uint64_t challengeCookie;
} NetOnlineHelloChallenge;

typedef struct {
    uint32_t      clientNonce;
    uint32_t      serverNonce;
    uint64_t      challengeCookie;
    uint8_t       role;
    uint8_t       principalIndex;
    char          displayName[NET_NAME_MAX];
    NetJoinTicket ticket;
} NetOnlineHelloJoin;

typedef struct {
    int32_t  assignedPid;
    uint32_t roomId;
    uint32_t matchId;
    uint32_t configVersion;
    uint32_t reconnectTokenLo;
    uint32_t reconnectTokenHi;
    uint64_t sessionKey;
    int32_t  serverBankGold;
    uint8_t  resumedMatch;
    uint8_t  region;
    uint8_t  isPublic;
    char     roomCode[NET_ONLINE_CODE_BUF];
} NetOnlineJoinOk;

typedef struct {
    uint32_t roomId;
    uint32_t accountId;
    int32_t  pid;
    uint32_t reconnectTokenLo;
    uint32_t reconnectTokenHi;
    uint32_t contentVer;
} NetOnlineReconnectReq;

typedef struct {
    uint32_t      roomId;
    uint8_t       region;
    uint8_t       isPublic;
    int32_t       managerPid;      /* Migrates cleanly when creator leaves */
    char          roomCode[NET_ONLINE_CODE_BUF];
    NetRosterSync base;
} NetOnlineRoster;

typedef struct {
    uint32_t accountId;
    int32_t  serverBankGold;
    uint32_t lastTxSeq;
    uint32_t matchId;
    int32_t  deltaGold;
    uint8_t  settled;
    uint8_t  survived;
} NetOnlineReceipt;

/* Region labels */
const char *NetOnlineRegionCode(NetOnlineRegion r);
const char *NetOnlineRegionLabel(NetOnlineRegion r, int zh);

/* 6-char unambiguous room code helpers (A-Z / 2-9 excluding 0/O/1/I). */
void NetOnlineGenerateRoomCode(uint32_t seed, char out[NET_ONLINE_CODE_BUF]);
void NetOnlineNormalizeRoomCode(const char *in, char out[NET_ONLINE_CODE_BUF]);

/* SipHash-2-4 message authentication & ticket signing (pure C99). */
uint64_t NetSipHash24(uint64_t k0, uint64_t k1, const void *data, size_t len);
uint64_t NetOnlineSignTicket(const NetJoinTicket *t, uint64_t clusterSecret);
int      NetOnlineVerifyTicket(const NetJoinTicket *t, uint64_t clusterSecret, uint32_t nowUnixSec);

/* Wire codecs (bounds-checked little-endian). */
size_t NetEncodeOnlineAuthReq(uint8_t *out, size_t cap, const NetOnlineAuthReq *m);
int    NetDecodeOnlineAuthReq(const uint8_t *in, size_t len, NetOnlineAuthReq *m);

size_t NetEncodeOnlineAuthResp(uint8_t *out, size_t cap, const NetOnlineAuthResp *m);
int    NetDecodeOnlineAuthResp(const uint8_t *in, size_t len, NetOnlineAuthResp *m);

size_t NetEncodeOnlineListReq(uint8_t *out, size_t cap, const NetOnlineListReq *m);
int    NetDecodeOnlineListReq(const uint8_t *in, size_t len, NetOnlineListReq *m);

size_t NetEncodeOnlineListResp(uint8_t *out, size_t cap, const NetOnlineListResp *m);
int    NetDecodeOnlineListResp(const uint8_t *in, size_t len, NetOnlineListResp *m);

size_t NetEncodeOnlineCreateReq(uint8_t *out, size_t cap, const NetOnlineCreateReq *m);
int    NetDecodeOnlineCreateReq(const uint8_t *in, size_t len, NetOnlineCreateReq *m);

size_t NetEncodeOnlineCreateResp(uint8_t *out, size_t cap, const NetOnlineCreateResp *m);
int    NetDecodeOnlineCreateResp(const uint8_t *in, size_t len, NetOnlineCreateResp *m);

size_t NetEncodeOnlineLookupReq(uint8_t *out, size_t cap, const NetOnlineLookupReq *m);
int    NetDecodeOnlineLookupReq(const uint8_t *in, size_t len, NetOnlineLookupReq *m);

size_t NetEncodeOnlineLookupResp(uint8_t *out, size_t cap, const NetOnlineLookupResp *m);
int    NetDecodeOnlineLookupResp(const uint8_t *in, size_t len, NetOnlineLookupResp *m);

size_t NetEncodeOnlineHelloReq(uint8_t *out, size_t cap, const NetOnlineHelloReq *m);
int    NetDecodeOnlineHelloReq(const uint8_t *in, size_t len, NetOnlineHelloReq *m);

size_t NetEncodeOnlineHelloChallenge(uint8_t *out, size_t cap, const NetOnlineHelloChallenge *m);
int    NetDecodeOnlineHelloChallenge(const uint8_t *in, size_t len, NetOnlineHelloChallenge *m);

size_t NetEncodeOnlineHelloJoin(uint8_t *out, size_t cap, const NetOnlineHelloJoin *m);
int    NetDecodeOnlineHelloJoin(const uint8_t *in, size_t len, NetOnlineHelloJoin *m);

size_t NetEncodeOnlineJoinOk(uint8_t *out, size_t cap, const NetOnlineJoinOk *m);
int    NetDecodeOnlineJoinOk(const uint8_t *in, size_t len, NetOnlineJoinOk *m);

size_t NetEncodeOnlineReconnectReq(uint8_t *out, size_t cap, const NetOnlineReconnectReq *m);
int    NetDecodeOnlineReconnectReq(const uint8_t *in, size_t len, NetOnlineReconnectReq *m);

size_t NetEncodeOnlineRoster(uint8_t *out, size_t cap, const NetOnlineRoster *m);
int    NetDecodeOnlineRoster(const uint8_t *in, size_t len, NetOnlineRoster *m);

size_t NetEncodeOnlineReceipt(uint8_t *out, size_t cap, const NetOnlineReceipt *m);
int    NetDecodeOnlineReceipt(const uint8_t *in, size_t len, NetOnlineReceipt *m);

/* Authenticated packet envelope (appends 8-byte SipHash MAC to payload). */
size_t NetOnlineSealPacket(uint8_t *out, size_t cap, uint64_t sessionKey,
                           const NetPacketHeader *hdr, const void *payload, size_t payloadLen);
int    NetOnlineOpenPacket(const uint8_t *buf, size_t len, uint64_t sessionKey,
                           NetPacketHeader *hdrOut, const uint8_t **payloadOut, size_t *payloadLenOut);

#endif /* CANITY_NET_ONLINE_PROTOCOL_H */
