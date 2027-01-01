#ifndef CANITY_NET_PROTOCOL_H
#define CANITY_NET_PROTOCOL_H

#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#include "coop/coop_types.h"

/* CANITY 2.6.0 Connection (C2 LAN)
 * Fixed-layout wire protocol for LAN discovery, lobby sync, map digest
 * verification, 60Hz input frames, 25Hz authoritative world snapshots,
 * and 120s reconnect recovery. Pure C99, zero Winsock header leakage. */

#define CANITY_NET_MAGIC           0x434E5459u /* "CNTY" */
/* Native cooperative rule/wire compatibility only; never a single-player save version.
 * Bump when a peer from an earlier release cannot execute the same actions or outcomes. */
#define CANITY_CONNECTION_CONTENT_REV 1u
#define CANITY_NET_PROTO_VER       2602u       /* C2 LAN protocol version */
#define NET_LAN_DISCOVER_PORT      26260
#define NET_LAN_GAME_PORT          26261
#define NET_MAX_PACKET_SIZE        1400
#define NET_HEADER_SIZE            20
#define NET_LAN_MAX_OPENING_BANK 100000000 /* sanity bound; never a public account claim */
#define NET_NAME_MAX               32
#define NET_PASS_MAX               24
#define NET_INPUT_REDUNDANCY       3

#define NET_FLAG_UNRELIABLE        0x00u
#define NET_FLAG_RELIABLE          0x01u

typedef enum {
    NET_MSG_ACK            = 1,
    NET_MSG_PING           = 2,
    NET_MSG_PONG           = 3,

    NET_MSG_DISCOVER_REQ   = 10,
    NET_MSG_DISCOVER_RESP  = 11,

    NET_MSG_JOIN_REQ       = 20,
    NET_MSG_JOIN_ACK       = 21,
    NET_MSG_JOIN_REJECT    = 22,
    NET_MSG_RECONNECT_REQ  = 23,
    NET_MSG_LEAVE          = 24,

    NET_MSG_ROSTER_SYNC    = 30,
    NET_MSG_SET_RULES      = 31,
    NET_MSG_SET_PLAYER_CFG = 32,
    NET_MSG_SET_READY      = 33,
    NET_MSG_START_REQ      = 34,

    NET_MSG_FLOOR_SYNC     = 40,
    NET_MSG_MAP_VERIFY     = 41,
    NET_MSG_MATCH_BEGIN    = 42,
    NET_MSG_MATCH_ABORT    = 43,
    NET_MSG_FLOOR_ADVANCE  = 44,

    NET_MSG_INPUT_BATCH    = 50,
    NET_MSG_WORLD_SNAPSHOT = 51,
    NET_MSG_COOP_PING      = 52,
    NET_MSG_VOICE_FRAME    = 53,
    NET_MSG_FIELD_STATE    = 58
} NetMsgType;

typedef enum {
    NET_REJECT_NONE        = 0,
    NET_REJECT_VERSION     = 1,
    NET_REJECT_PASSWORD    = 2,
    NET_REJECT_FULL        = 3,
    NET_REJECT_IN_PROGRESS = 4,
    NET_REJECT_NO_SEAT     = 5,
    NET_REJECT_MAP_MISMATCH = 6,
    NET_REJECT_CONFIG_STALE = 7
} NetRejectReason;

typedef struct {
    uint32_t magic;
    uint16_t protoVer;
    uint8_t  type;
    uint8_t  flags;
    uint32_t seq;
    uint32_t ack;
    uint16_t payloadLen;
    uint16_t reserved;
} NetPacketHeader;

typedef struct {
    uint32_t probeNonce;
    uint32_t clientTimeMs;
    uint32_t contentVer;
} NetDiscoverReq;

typedef struct {
    uint32_t probeNonce;
    uint32_t echoTimeMs;
    uint16_t protoVer;
    uint16_t gamePort;
    uint32_t contentVer;
    uint8_t  mode;
    uint8_t  tier;
    uint8_t  playerCount;
    uint8_t  maxPlayers;
    uint8_t  hasPassword;
    uint8_t  inMatch;
    char     roomName[NET_NAME_MAX];
    char     hostName[NET_NAME_MAX];
} NetDiscoverResp;

typedef struct {
    uint16_t protoVer;
    uint32_t contentVer;
    uint8_t  role;
    uint8_t  principalIndex;
    uint32_t reconnectTokenLo;
    uint32_t reconnectTokenHi;
    char     playerName[NET_NAME_MAX];
    char     password[NET_PASS_MAX];
    uint8_t hasLanBank;int32_t lanBank; /* first LAN join only; never reconnect/online */
} NetJoinReq;

typedef struct {
    int32_t  assignedPid;
    uint32_t reconnectTokenLo;
    uint32_t reconnectTokenHi;
    uint32_t configVersion;
    uint32_t matchId;
    uint8_t  resumedMatch;
} NetJoinAck;

typedef struct {
    uint8_t  reason;
    uint16_t serverProtoVer;
    uint32_t serverContentVer;
} NetJoinReject;

typedef struct {
    int32_t  pid;
    uint32_t reconnectTokenLo;
    uint32_t reconnectTokenHi;
    uint32_t contentVer;
} NetReconnectReq;

typedef struct {
    uint8_t  active;
    uint8_t  seat;
    uint8_t  role;
    uint8_t  principalIndex;
    uint8_t  ready;
    uint8_t  life;
    int32_t  bankGold;
    int32_t  principalGold;
    float    disconnectRemainS;
    char     name[NET_NAME_MAX];
} NetRosterSeat;

typedef struct {
    uint32_t configVersion;
    uint32_t matchId;
    int32_t  hostPid;
    uint8_t  mode;
    uint8_t  tier;
    uint8_t  maxPlayers;
    uint8_t  inMatch;
    uint8_t  countdownActive;
    uint8_t  hasPassword;
    float    countdownSec;
    int32_t  pressureFixed1000;
    int32_t  teamLoadFixed1000;
    char     roomName[NET_NAME_MAX];
    NetRosterSeat seats[COOP_MAX_PLAYERS];
} NetRosterSync;

typedef struct {
    uint8_t  mode;
    uint8_t  tier;
    uint8_t  maxPlayers;
    char     roomName[NET_NAME_MAX];
    char     password[NET_PASS_MAX];
} NetSetRules;

typedef struct {
    uint8_t  role;
    uint8_t  principalIndex;
} NetSetPlayerCfg;

typedef struct {
    uint8_t  ready;
    uint32_t expectedConfigVersion;
} NetSetReady;

typedef struct {
    uint8_t  start; /* 1 = start 5s countdown, 0 = cancel countdown */
} NetStartReq;

typedef struct {
    uint32_t mapDigest;
    uint32_t propsDigest;
    uint32_t interactDigest;
} NetFloorDigest;

typedef struct {
    uint32_t matchId;
    uint32_t seed;
    uint32_t ruleVersion;
    uint32_t contentVer;
    int32_t  floor;
    uint8_t  mode;
    uint8_t  tier;
    uint8_t  isEndlessNode;
    NetFloorDigest digest;
    uint32_t expeditionSeed; /* distinct from the current floor seed after a transition */
} NetFloorSync;

typedef struct {
    uint32_t matchId;
    int32_t  floor;
    uint32_t contentVer;
    NetFloorDigest digest;
    uint8_t  ok;
} NetMapVerify;

typedef struct {
    uint32_t matchId;
    int32_t  floor;
    uint8_t  reason; /* NetRejectReason when aborting */
    int32_t  principalDebited[COOP_MAX_PLAYERS];
} NetMatchControl;

typedef struct {
    uint8_t        count;
    CoopInputFrame frames[NET_INPUT_REDUNDANCY];
} NetInputBatch;

typedef struct {
    uint8_t  active;
    uint8_t  seat;
    uint8_t  life;
    uint8_t  region;
    uint8_t  role;
    uint8_t  flashlightOn;
    int8_t   hiddenIn;
    int8_t   cabinBoothSlot;
    float    posX, posY;
    float    airX, airY;
    float    dirX, dirY;
    float    pitch;
    float    sanity, battery, stamina;
    int32_t  carryGold;
    int32_t  bankGold;
    int32_t  selectedItem;
    float    disconnectTimer;
    uint8_t  downCount;
    uint8_t  floorVote;
    int8_t   dragTargetId;
    float    bleedoutTimer;
    float    reviveProgress;
} NetSnapPlayer;

typedef struct {
    uint8_t  active;
    uint8_t  chasing;
    int8_t   targetPid;
    uint8_t  lastRegion;
    float    x, y;
} NetSnapHunter;

typedef struct {
    uint32_t matchId;
    uint32_t tickCount;
    uint32_t lastInputSeq[COOP_MAX_PLAYERS];
    int32_t  floor;
    uint8_t  mode;
    uint8_t  tier;
    int32_t  pressureFixed1000;
    int32_t  teamLoadFixed1000;
    float    doorOpen;
    float    doorTempLockT;
    float    doorSealHoldT;
    uint8_t  doorSealed;
    uint8_t  sharedFusesHeld;
    uint8_t  sharedFusesNeeded;
    uint8_t  sharedBreakerOpen;
    int32_t  sharedGoldPoolTotal;
    uint8_t  floorPhase;
    uint8_t  emergencyAlarm;
    int8_t   recallTargetPid;
    float    duoGraceTimer;
    float    stagingTimer;
    int32_t  recallTotalCost;
    int32_t  recallFunded;
    NetSnapPlayer players[COOP_MAX_PLAYERS];
    NetSnapHunter hunters[MON_HUNTER_MAX];
    uint8_t voiceAttractsMonsters;
    uint8_t visualPose[COOP_MAX_PLAYERS]; /* Optional trailing cosmetic Q1 data, absent on older packets */
} NetWorldSnapshot;

typedef struct {
    int8_t  senderPid;
    uint8_t kind;
    uint8_t region;
    float   x, y;
} NetCoopPingPacket;

typedef struct {
    int8_t   senderPid;
    uint8_t  rmsLevel;
    uint16_t len;
    uint8_t  data[160];
} NetVoiceFramePacket;

/* Private field-state, sent only to its owner; other peers' inventories and
 * generated loot are deliberately not part of the wire representation. */
typedef struct { uint32_t match, tick; int floor, valid; } NetFieldCursor;
size_t NetWriteFieldState(uint8_t *out,size_t cap,const CoopWorldState *world,
                          uint32_t match,int owner);
int NetReceiveFieldState(const uint8_t *in,size_t len,int owner,NetFieldCursor *cursor);
/* Deterministic content version hash (rejects mismatched game rules/maps). */
uint32_t NetContentVersionHash(void);

/* Computes authoritative FNV-1a digests for map grid, props, and interactables. */
void NetComputeCurrentFloorDigest(NetFloorDigest *out);
int  NetFloorDigestEqual(const NetFloorDigest *a, const NetFloorDigest *b);

/* Packet wire codec (little-endian, bounds-checked). Returns encoded bytes or 0. */
size_t NetEncodePacket(uint8_t *buf, size_t cap, const NetPacketHeader *hdr,
                       const void *payload, size_t payloadLen);
int    NetDecodeHeader(const uint8_t *buf, size_t len, NetPacketHeader *out);

size_t NetEncodeDiscoverReq(uint8_t *out, size_t cap, const NetDiscoverReq *m);
int    NetDecodeDiscoverReq(const uint8_t *in, size_t len, NetDiscoverReq *m);

size_t NetEncodeDiscoverResp(uint8_t *out, size_t cap, const NetDiscoverResp *m);
int    NetDecodeDiscoverResp(const uint8_t *in, size_t len, NetDiscoverResp *m);

size_t NetEncodeJoinReq(uint8_t *out, size_t cap, const NetJoinReq *m);
int    NetDecodeJoinReq(const uint8_t *in, size_t len, NetJoinReq *m);

size_t NetEncodeJoinAck(uint8_t *out, size_t cap, const NetJoinAck *m);
int    NetDecodeJoinAck(const uint8_t *in, size_t len, NetJoinAck *m);

size_t NetEncodeJoinReject(uint8_t *out, size_t cap, const NetJoinReject *m);
int    NetDecodeJoinReject(const uint8_t *in, size_t len, NetJoinReject *m);

size_t NetEncodeReconnectReq(uint8_t *out, size_t cap, const NetReconnectReq *m);
int    NetDecodeReconnectReq(const uint8_t *in, size_t len, NetReconnectReq *m);

size_t NetEncodeRosterSync(uint8_t *out, size_t cap, const NetRosterSync *m);
int    NetDecodeRosterSync(const uint8_t *in, size_t len, NetRosterSync *m);

size_t NetEncodeSetRules(uint8_t *out, size_t cap, const NetSetRules *m);
int    NetDecodeSetRules(const uint8_t *in, size_t len, NetSetRules *m);

size_t NetEncodeSetPlayerCfg(uint8_t *out, size_t cap, const NetSetPlayerCfg *m);
int    NetDecodeSetPlayerCfg(const uint8_t *in, size_t len, NetSetPlayerCfg *m);

size_t NetEncodeSetReady(uint8_t *out, size_t cap, const NetSetReady *m);
int    NetDecodeSetReady(const uint8_t *in, size_t len, NetSetReady *m);

size_t NetEncodeStartReq(uint8_t *out, size_t cap, const NetStartReq *m);
int    NetDecodeStartReq(const uint8_t *in, size_t len, NetStartReq *m);

size_t NetEncodeFloorSync(uint8_t *out, size_t cap, const NetFloorSync *m);
int    NetDecodeFloorSync(const uint8_t *in, size_t len, NetFloorSync *m);

size_t NetEncodeMapVerify(uint8_t *out, size_t cap, const NetMapVerify *m);
int    NetDecodeMapVerify(const uint8_t *in, size_t len, NetMapVerify *m);

size_t NetEncodeMatchControl(uint8_t *out, size_t cap, const NetMatchControl *m);
int    NetDecodeMatchControl(const uint8_t *in, size_t len, NetMatchControl *m);

size_t NetEncodeInputBatch(uint8_t *out, size_t cap, const NetInputBatch *m);
int    NetDecodeInputBatch(const uint8_t *in, size_t len, NetInputBatch *m);

size_t NetEncodeWorldSnapshot(uint8_t *out, size_t cap, const NetWorldSnapshot *m);
int    NetDecodeWorldSnapshot(const uint8_t *in, size_t len, NetWorldSnapshot *m);

size_t NetEncodeCoopPing(uint8_t *out, size_t cap, const NetCoopPingPacket *m);
int    NetDecodeCoopPing(const uint8_t *in, size_t len, NetCoopPingPacket *m);

size_t NetEncodeVoiceFrame(uint8_t *out, size_t cap, const NetVoiceFramePacket *m);
int    NetDecodeVoiceFrame(const uint8_t *in, size_t len, NetVoiceFramePacket *m);

#endif /* CANITY_NET_PROTOCOL_H */
