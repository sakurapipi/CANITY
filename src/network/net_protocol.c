/* CANITY 2.6.0 Connection (C2 LAN)
 * Deterministic wire codec & authoritative floor digest computation. */

#include "network/net_protocol.h"
#include "coop/coop_immersion.h"
#include "common.h"
#include "world_api.h"
#include "entity.h"
#include "airlock.h"
#include "room_theme.h"
#include "coop/coop_pressure.h"
#include "coop/coop_balance_lock.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#include "spatial_anchor.h"
#include "coop/coop_session.h"

typedef struct {
    uint8_t *buf;
    size_t   cap;
    size_t   pos;
    int      overflow;
} NetWriter;

typedef struct {
    const uint8_t *buf;
    size_t         len;
    size_t         pos;
    int            underflow;
} NetReader;

static void WInit(NetWriter *w, uint8_t *buf, size_t cap) {
    w->buf = buf; w->cap = cap; w->pos = 0; w->overflow = 0;
}
static void RInit(NetReader *r, const uint8_t *buf, size_t len) {
    r->buf = buf; r->len = len; r->pos = 0; r->underflow = 0;
}

static void W8(NetWriter *w, uint8_t v) {
    if (w->pos + 1 > w->cap) { w->overflow = 1; return; }
    w->buf[w->pos++] = v;
}
static void W16(NetWriter *w, uint16_t v) {
    if (w->pos + 2 > w->cap) { w->overflow = 1; return; }
    w->buf[w->pos++] = (uint8_t)(v & 0xFFu);
    w->buf[w->pos++] = (uint8_t)((v >> 8) & 0xFFu);
}
static void W32(NetWriter *w, uint32_t v) {
    if (w->pos + 4 > w->cap) { w->overflow = 1; return; }
    w->buf[w->pos++] = (uint8_t)(v & 0xFFu);
    w->buf[w->pos++] = (uint8_t)((v >> 8) & 0xFFu);
    w->buf[w->pos++] = (uint8_t)((v >> 16) & 0xFFu);
    w->buf[w->pos++] = (uint8_t)((v >> 24) & 0xFFu);
}
static void WF32(NetWriter *w, float f) {
    uint32_t bits = 0;
    memcpy(&bits, &f, 4);
    W32(w, bits);
}
static void WStr(NetWriter *w, const char *s, size_t maxBytes) {
    if (w->pos + maxBytes > w->cap) { w->overflow = 1; return; }
    memset(w->buf + w->pos, 0, maxBytes);
    if (s && maxBytes > 1) {
        size_t n = strlen(s);
        if (n >= maxBytes) n = maxBytes - 1;
        memcpy(w->buf + w->pos, s, n);
    }
    w->pos += maxBytes;
}

static uint8_t R8(NetReader *r) {
    if (r->pos + 1 > r->len) { r->underflow = 1; return 0; }
    return r->buf[r->pos++];
}
static uint16_t R16(NetReader *r) {
    if (r->pos + 2 > r->len) { r->underflow = 1; return 0; }
    uint16_t v = (uint16_t)r->buf[r->pos] | ((uint16_t)r->buf[r->pos + 1] << 8);
    r->pos += 2;
    return v;
}
static uint32_t R32(NetReader *r) {
    if (r->pos + 4 > r->len) { r->underflow = 1; return 0; }
    uint32_t v = (uint32_t)r->buf[r->pos]
               | ((uint32_t)r->buf[r->pos + 1] << 8)
               | ((uint32_t)r->buf[r->pos + 2] << 16)
               | ((uint32_t)r->buf[r->pos + 3] << 24);
    r->pos += 4;
    return v;
}
static float RF32(NetReader *r) {
    uint32_t bits = R32(r);
    float f = 0.0f;
    memcpy(&f, &bits, 4);
    return f;
}
static void RStr(NetReader *r, char *out, size_t maxBytes) {
    if (r->pos + maxBytes > r->len) { r->underflow = 1; if (maxBytes) out[0] = '\0'; return; }
    memcpy(out, r->buf + r->pos, maxBytes);
    if (maxBytes > 0) out[maxBytes - 1] = '\0';
    r->pos += maxBytes;
}

static uint32_t Fnv1aUpdate(uint32_t h, const void *data, size_t n) {
    const uint8_t *p = (const uint8_t *)data;
    for (size_t i = 0; i < n; i++) {
        h ^= (uint32_t)p[i];
        h *= 16777619u;
    }
    return h;
}
static uint32_t Fnv1aU32(uint32_t h, uint32_t v) {
    uint8_t b[4];
    b[0] = (uint8_t)(v & 0xFFu);
    b[1] = (uint8_t)((v >> 8) & 0xFFu);
    b[2] = (uint8_t)((v >> 16) & 0xFFu);
    b[3] = (uint8_t)((v >> 24) & 0xFFu);
    return Fnv1aUpdate(h, b, 4);
}
static uint32_t QuantCoord(float v) {
    int32_t q = (int32_t)(v * 100.0f + (v >= 0.0f ? 0.5f : -0.5f));
    return (uint32_t)q;
}

uint32_t NetContentVersionHash(void) {
    uint32_t h = 2166136261u;
    const char *ver = CANITY_VERSION_STR;
    h = Fnv1aUpdate(h, ver, strlen(ver));
    h = Fnv1aU32(h, (uint32_t)CANITY_NET_PROTO_VER);
    h = Fnv1aU32(h, (uint32_t)CANITY_CONNECTION_CONTENT_REV);
    h = Fnv1aU32(h, (uint32_t)MAP_WIDTH);
    h = Fnv1aU32(h, (uint32_t)MAP_HEIGHT);
    h = Fnv1aU32(h, (uint32_t)COOP_MAX_PLAYERS);
    h = Fnv1aU32(h, (uint32_t)COOP_TICK_HZ);
    for (int t = 0; t < COOP_TIER_COUNT; t++) {
        CoopTierSpec s = CoopGetTierSpec((CoopTier)t);
        h = Fnv1aU32(h, (uint32_t)s.lowerFixed1000);
        h = Fnv1aU32(h, (uint32_t)s.upperFixed1000);
        h = Fnv1aU32(h, (uint32_t)s.extractMulFixed1000);
        h = Fnv1aU32(h, (uint32_t)s.deathRefundPct);
    }
    h = Fnv1aU32(h, CoopBalanceParamChecksum());
    return h ? h : 1u;
}

void NetComputeCurrentFloorDigest(NetFloorDigest *out) {
    if (!out) return;
    uint32_t hm = 2166136261u;
    uint32_t hp = 2166136261u;
    uint32_t hi = 2166136261u;

    /* 1. Map grid cells */
    for (int y = 0; y < MAP_HEIGHT; y++) {
        for (int x = 0; x < MAP_WIDTH; x++) {
            uint8_t cell = (uint8_t)(worldMap[y][x] & 0xFF);
            hm = Fnv1aUpdate(hm, &cell, 1);
        }
    }
    hm = Fnv1aU32(hm, (uint32_t)roomTheme.theme);

    /* 2. Props, containers & hiding spots */
    hp = Fnv1aU32(hp, (uint32_t)containerCount);
    for (int i = 0; i < containerCount && i < MAX_CONTAINERS; i++) {
        hp = Fnv1aU32(hp, (uint32_t)containers[i].active);
        hp = Fnv1aU32(hp, QuantCoord(containers[i].x));
        hp = Fnv1aU32(hp, QuantCoord(containers[i].y));
        hp = Fnv1aU32(hp, (uint32_t)containers[i].content);
        hp = Fnv1aU32(hp, (uint32_t)containers[i].locked);
    }
    for (int i = 0; i < HIDESPOT_MAX; i++) {
        hp = Fnv1aU32(hp, (uint32_t)hideSpots[i].active);
        hp = Fnv1aU32(hp, QuantCoord(hideSpots[i].x));
        hp = Fnv1aU32(hp, QuantCoord(hideSpots[i].y));
        hp = Fnv1aU32(hp, (uint32_t)hideSpots[i].kind);
    }

    /* 3. Interactables: fuses/circuit relays, breaker, exit & station dock */
    hi = Fnv1aU32(hi, (uint32_t)fusesNeeded);
    hi = Fnv1aU32(hi, (uint32_t)grid257.count);
    for (int i = 0; i < grid257.count && i < 4; i++) {
        hi = Fnv1aU32(hi, QuantCoord(grid257.panel[i].x));
        hi = Fnv1aU32(hi, QuantCoord(grid257.panel[i].y));
    }
    hi = Fnv1aU32(hi, (uint32_t)breaker.active);
    hi = Fnv1aU32(hi, QuantCoord(breaker.x));
    hi = Fnv1aU32(hi, QuantCoord(breaker.y));
    hi = Fnv1aU32(hi, QuantCoord(exitX));
    hi = Fnv1aU32(hi, QuantCoord(exitY));
    int dockX = 0, dockY = 0;
    AirDockOrigin(&dockX, &dockY);
    hi = Fnv1aU32(hi, (uint32_t)dockX);
    hi = Fnv1aU32(hi, (uint32_t)dockY);

    out->mapDigest = hm;
    out->propsDigest = hp;
    out->interactDigest = hi;
}

int NetFloorDigestEqual(const NetFloorDigest *a, const NetFloorDigest *b) {
    if (!a || !b) return 0;
    return a->mapDigest == b->mapDigest &&
           a->propsDigest == b->propsDigest &&
           a->interactDigest == b->interactDigest;
}

size_t NetEncodePacket(uint8_t *buf, size_t cap, const NetPacketHeader *hdr,
                       const void *payload, size_t payloadLen) {
    if (!buf || !hdr || cap < NET_HEADER_SIZE + payloadLen) return 0;
    if (payloadLen > NET_MAX_PACKET_SIZE - NET_HEADER_SIZE) return 0;
    NetWriter w;
    WInit(&w, buf, cap);
    W32(&w, CANITY_NET_MAGIC);
    W16(&w, hdr->protoVer ? hdr->protoVer : (uint16_t)CANITY_NET_PROTO_VER);
    W8(&w, hdr->type);
    W8(&w, hdr->flags);
    W32(&w, hdr->seq);
    W32(&w, hdr->ack);
    W16(&w, (uint16_t)payloadLen);
    W16(&w, hdr->reserved);
    if (payloadLen > 0 && payload) {
        memcpy(buf + NET_HEADER_SIZE, payload, payloadLen);
    }
    return w.overflow ? 0 : (NET_HEADER_SIZE + payloadLen);
}

int NetDecodeHeader(const uint8_t *buf, size_t len, NetPacketHeader *out) {
    if (!buf || !out || len < NET_HEADER_SIZE) return 0;
    NetReader r;
    RInit(&r, buf, len);
    out->magic      = R32(&r);
    out->protoVer   = R16(&r);
    out->type       = R8(&r);
    out->flags      = R8(&r);
    out->seq        = R32(&r);
    out->ack        = R32(&r);
    out->payloadLen = R16(&r);
    out->reserved   = R16(&r);
    if (r.underflow) return 0;
    if (out->magic != CANITY_NET_MAGIC) return 0;
    if ((size_t)out->payloadLen + NET_HEADER_SIZE > len) return 0;
    return 1;
}

size_t NetEncodeDiscoverReq(uint8_t *out, size_t cap, const NetDiscoverReq *m) {
    NetWriter w; WInit(&w, out, cap);
    W32(&w, m->probeNonce); W32(&w, m->clientTimeMs); W32(&w, m->contentVer);
    return w.overflow ? 0 : w.pos;
}
int NetDecodeDiscoverReq(const uint8_t *in, size_t len, NetDiscoverReq *m) {
    NetReader r; RInit(&r, in, len);
    m->probeNonce = R32(&r); m->clientTimeMs = R32(&r); m->contentVer = R32(&r);
    return !r.underflow;
}

size_t NetEncodeDiscoverResp(uint8_t *out, size_t cap, const NetDiscoverResp *m) {
    NetWriter w; WInit(&w, out, cap);
    W32(&w, m->probeNonce); W32(&w, m->echoTimeMs);
    W16(&w, m->protoVer); W16(&w, m->gamePort); W32(&w, m->contentVer);
    W8(&w, m->mode); W8(&w, m->tier); W8(&w, m->playerCount); W8(&w, m->maxPlayers);
    W8(&w, m->hasPassword); W8(&w, m->inMatch);
    WStr(&w, m->roomName, NET_NAME_MAX);
    WStr(&w, m->hostName, NET_NAME_MAX);
    return w.overflow ? 0 : w.pos;
}
int NetDecodeDiscoverResp(const uint8_t *in, size_t len, NetDiscoverResp *m) {
    NetReader r; RInit(&r, in, len);
    m->probeNonce = R32(&r); m->echoTimeMs = R32(&r);
    m->protoVer = R16(&r); m->gamePort = R16(&r); m->contentVer = R32(&r);
    m->mode = R8(&r); m->tier = R8(&r); m->playerCount = R8(&r); m->maxPlayers = R8(&r);
    m->hasPassword = R8(&r); m->inMatch = R8(&r);
    RStr(&r, m->roomName, NET_NAME_MAX);
    RStr(&r, m->hostName, NET_NAME_MAX);
    return !r.underflow;
}

size_t NetEncodeJoinReq(uint8_t *out, size_t cap, const NetJoinReq *m) {
    NetWriter w; WInit(&w, out, cap);
    W16(&w, m->protoVer); W32(&w, m->contentVer);
    W8(&w, m->role); W8(&w, m->principalIndex);
    W32(&w, m->reconnectTokenLo); W32(&w, m->reconnectTokenHi);
    WStr(&w, m->playerName, NET_NAME_MAX);
    WStr(&w, m->password, NET_PASS_MAX);
    if(m->hasLanBank){
        if(m->lanBank<0||m->lanBank>NET_LAN_MAX_OPENING_BANK)return 0;
        W8(&w,0xcc);W32(&w,(uint32_t)m->lanBank);
    }
    return w.overflow ? 0 : w.pos;
}
int NetDecodeJoinReq(const uint8_t *in, size_t len, NetJoinReq *m) {
    NetReader r; RInit(&r, in, len);
    m->protoVer = R16(&r); m->contentVer = R32(&r);
    m->role = R8(&r); m->principalIndex = R8(&r);
    m->reconnectTokenLo = R32(&r); m->reconnectTokenHi = R32(&r);
    RStr(&r, m->playerName, NET_NAME_MAX);
    RStr(&r, m->password, NET_PASS_MAX);
    m->hasLanBank=0;m->lanBank=COOP_START_BANK_GOLD;
    if(!r.underflow && r.pos<r.len){
        if(r.len-r.pos!=5||R8(&r)!=0xcc)return 0;
        uint32_t bank=R32(&r);if(bank>NET_LAN_MAX_OPENING_BANK)return 0;
        m->lanBank=(int32_t)bank;m->hasLanBank=1;
    }
    return !r.underflow;
}

size_t NetEncodeJoinAck(uint8_t *out, size_t cap, const NetJoinAck *m) {
    NetWriter w; WInit(&w, out, cap);
    W32(&w, (uint32_t)m->assignedPid);
    W32(&w, m->reconnectTokenLo); W32(&w, m->reconnectTokenHi);
    W32(&w, m->configVersion); W32(&w, m->matchId);
    W8(&w, m->resumedMatch);
    return w.overflow ? 0 : w.pos;
}
int NetDecodeJoinAck(const uint8_t *in, size_t len, NetJoinAck *m) {
    NetReader r; RInit(&r, in, len);
    m->assignedPid = (int32_t)R32(&r);
    m->reconnectTokenLo = R32(&r); m->reconnectTokenHi = R32(&r);
    m->configVersion = R32(&r); m->matchId = R32(&r);
    m->resumedMatch = R8(&r);
    return !r.underflow;
}

size_t NetEncodeJoinReject(uint8_t *out, size_t cap, const NetJoinReject *m) {
    NetWriter w; WInit(&w, out, cap);
    W8(&w, m->reason); W16(&w, m->serverProtoVer); W32(&w, m->serverContentVer);
    return w.overflow ? 0 : w.pos;
}
int NetDecodeJoinReject(const uint8_t *in, size_t len, NetJoinReject *m) {
    NetReader r; RInit(&r, in, len);
    m->reason = R8(&r); m->serverProtoVer = R16(&r); m->serverContentVer = R32(&r);
    return !r.underflow;
}

size_t NetEncodeReconnectReq(uint8_t *out, size_t cap, const NetReconnectReq *m) {
    NetWriter w; WInit(&w, out, cap);
    W32(&w, (uint32_t)m->pid);
    W32(&w, m->reconnectTokenLo); W32(&w, m->reconnectTokenHi);
    W32(&w, m->contentVer);
    return w.overflow ? 0 : w.pos;
}
int NetDecodeReconnectReq(const uint8_t *in, size_t len, NetReconnectReq *m) {
    NetReader r; RInit(&r, in, len);
    m->pid = (int32_t)R32(&r);
    m->reconnectTokenLo = R32(&r); m->reconnectTokenHi = R32(&r);
    m->contentVer = R32(&r);
    return !r.underflow;
}

size_t NetEncodeRosterSync(uint8_t *out, size_t cap, const NetRosterSync *m) {
    NetWriter w; WInit(&w, out, cap);
    W32(&w, m->configVersion); W32(&w, m->matchId); W32(&w, (uint32_t)m->hostPid);
    W8(&w, m->mode); W8(&w, m->tier); W8(&w, m->maxPlayers);
    W8(&w, m->inMatch); W8(&w, m->countdownActive); W8(&w, m->hasPassword);
    WF32(&w, m->countdownSec);
    W32(&w, (uint32_t)m->pressureFixed1000);
    W32(&w, (uint32_t)m->teamLoadFixed1000);
    WStr(&w, m->roomName, NET_NAME_MAX);
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        const NetRosterSeat *s = &m->seats[i];
        W8(&w, s->active); W8(&w, s->seat); W8(&w, s->role);
        W8(&w, s->principalIndex); W8(&w, s->ready); W8(&w, s->life);
        W32(&w, (uint32_t)s->bankGold); W32(&w, (uint32_t)s->principalGold);
        WF32(&w, s->disconnectRemainS);
        WStr(&w, s->name, NET_NAME_MAX);
    }
    return w.overflow ? 0 : w.pos;
}
int NetDecodeRosterSync(const uint8_t *in, size_t len, NetRosterSync *m) {
    NetReader r; RInit(&r, in, len);
    m->configVersion = R32(&r); m->matchId = R32(&r); m->hostPid = (int32_t)R32(&r);
    m->mode = R8(&r); m->tier = R8(&r); m->maxPlayers = R8(&r);
    m->inMatch = R8(&r); m->countdownActive = R8(&r); m->hasPassword = R8(&r);
    m->countdownSec = RF32(&r);
    m->pressureFixed1000 = (int32_t)R32(&r);
    m->teamLoadFixed1000 = (int32_t)R32(&r);
    RStr(&r, m->roomName, NET_NAME_MAX);
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        NetRosterSeat *s = &m->seats[i];
        s->active = R8(&r); s->seat = R8(&r); s->role = R8(&r);
        s->principalIndex = R8(&r); s->ready = R8(&r); s->life = R8(&r);
        s->bankGold = (int32_t)R32(&r); s->principalGold = (int32_t)R32(&r);
        s->disconnectRemainS = RF32(&r);
        RStr(&r, s->name, NET_NAME_MAX);
    }
    return !r.underflow;
}

size_t NetEncodeSetRules(uint8_t *out, size_t cap, const NetSetRules *m) {
    NetWriter w; WInit(&w, out, cap);
    W8(&w, m->mode); W8(&w, m->tier); W8(&w, m->maxPlayers);
    WStr(&w, m->roomName, NET_NAME_MAX);
    WStr(&w, m->password, NET_PASS_MAX);
    return w.overflow ? 0 : w.pos;
}
int NetDecodeSetRules(const uint8_t *in, size_t len, NetSetRules *m) {
    NetReader r; RInit(&r, in, len);
    m->mode = R8(&r); m->tier = R8(&r); m->maxPlayers = R8(&r);
    RStr(&r, m->roomName, NET_NAME_MAX);
    RStr(&r, m->password, NET_PASS_MAX);
    return !r.underflow;
}

size_t NetEncodeSetPlayerCfg(uint8_t *out, size_t cap, const NetSetPlayerCfg *m) {
    NetWriter w; WInit(&w, out, cap);
    W8(&w, m->role); W8(&w, m->principalIndex);
    return w.overflow ? 0 : w.pos;
}
int NetDecodeSetPlayerCfg(const uint8_t *in, size_t len, NetSetPlayerCfg *m) {
    NetReader r; RInit(&r, in, len);
    m->role = R8(&r); m->principalIndex = R8(&r);
    return !r.underflow;
}

size_t NetEncodeSetReady(uint8_t *out, size_t cap, const NetSetReady *m) {
    NetWriter w; WInit(&w, out, cap);
    W8(&w, m->ready); W32(&w, m->expectedConfigVersion);
    return w.overflow ? 0 : w.pos;
}
int NetDecodeSetReady(const uint8_t *in, size_t len, NetSetReady *m) {
    NetReader r; RInit(&r, in, len);
    m->ready = R8(&r); m->expectedConfigVersion = R32(&r);
    return !r.underflow;
}

size_t NetEncodeStartReq(uint8_t *out, size_t cap, const NetStartReq *m) {
    NetWriter w; WInit(&w, out, cap);
    W8(&w, m->start);
    return w.overflow ? 0 : w.pos;
}
int NetDecodeStartReq(const uint8_t *in, size_t len, NetStartReq *m) {
    NetReader r; RInit(&r, in, len);
    m->start = R8(&r);
    return !r.underflow;
}

size_t NetEncodeFloorSync(uint8_t *out, size_t cap, const NetFloorSync *m) {
    NetWriter w; WInit(&w, out, cap);
    W32(&w, m->matchId); W32(&w, m->seed); W32(&w, m->ruleVersion); W32(&w, m->contentVer);
    W32(&w, (uint32_t)m->floor);
    W8(&w, m->mode); W8(&w, m->tier); W8(&w, m->isEndlessNode);
    W32(&w, m->digest.mapDigest); W32(&w, m->digest.propsDigest); W32(&w, m->digest.interactDigest); W32(&w,m->expeditionSeed ? m->expeditionSeed : m->seed);
    return w.overflow ? 0 : w.pos;
}
int NetDecodeFloorSync(const uint8_t *in, size_t len, NetFloorSync *m) {
    NetReader r; RInit(&r, in, len);
    m->matchId = R32(&r); m->seed = R32(&r); m->ruleVersion = R32(&r); m->contentVer = R32(&r);
    m->floor = (int32_t)R32(&r);
    m->mode = R8(&r); m->tier = R8(&r); m->isEndlessNode = R8(&r);
    m->digest.mapDigest = R32(&r); m->digest.propsDigest = R32(&r); m->digest.interactDigest = R32(&r);
    m->expeditionSeed = (r.pos==len) ? m->seed : R32(&r);
    return !r.underflow && r.pos==len;
}

size_t NetEncodeMapVerify(uint8_t *out, size_t cap, const NetMapVerify *m) {
    NetWriter w; WInit(&w, out, cap);
    W32(&w, m->matchId); W32(&w, (uint32_t)m->floor); W32(&w, m->contentVer);
    W32(&w, m->digest.mapDigest); W32(&w, m->digest.propsDigest); W32(&w, m->digest.interactDigest);
    W8(&w, m->ok);
    return w.overflow ? 0 : w.pos;
}
int NetDecodeMapVerify(const uint8_t *in, size_t len, NetMapVerify *m) {
    NetReader r; RInit(&r, in, len);
    m->matchId = R32(&r); m->floor = (int32_t)R32(&r); m->contentVer = R32(&r);
    m->digest.mapDigest = R32(&r); m->digest.propsDigest = R32(&r); m->digest.interactDigest = R32(&r);
    m->ok = R8(&r);
    return !r.underflow;
}

size_t NetEncodeMatchControl(uint8_t *out, size_t cap, const NetMatchControl *m) {
    NetWriter w; WInit(&w, out, cap);
    W32(&w, m->matchId); W32(&w, (uint32_t)m->floor); W8(&w, m->reason);
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) W32(&w, (uint32_t)m->principalDebited[i]);
    return w.overflow ? 0 : w.pos;
}
int NetDecodeMatchControl(const uint8_t *in, size_t len, NetMatchControl *m) {
    NetReader r; RInit(&r, in, len);
    m->matchId = R32(&r); m->floor = (int32_t)R32(&r); m->reason = R8(&r);
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) m->principalDebited[i] = (int32_t)R32(&r);
    return !r.underflow;
}

size_t NetEncodeInputBatch(uint8_t *out, size_t cap, const NetInputBatch *m) {
    NetWriter w; WInit(&w, out, cap);
    uint8_t n = m->count > NET_INPUT_REDUNDANCY ? NET_INPUT_REDUNDANCY : m->count;
    W8(&w, n);
    for (uint8_t i = 0; i < n; i++) {
        const CoopInputFrame *f = &m->frames[i];
        W32(&w, f->seq);
        WF32(&w, f->moveForward); WF32(&w, f->moveStrafe);
        WF32(&w, f->turnYawDelta); WF32(&w, f->turnPitchDelta);
        W32(&w, f->buttons);
        W8(&w, (uint8_t)(int8_t)f->selectedItem);
        WF32(&w, f->throwCharge);
        W8(&w, (uint8_t)(f->focusLost ? 1 : 0));
    }
    return w.overflow ? 0 : w.pos;
}
int NetDecodeInputBatch(const uint8_t *in, size_t len, NetInputBatch *m) {
    NetReader r; RInit(&r, in, len);
    uint8_t n = R8(&r);
    if (n > NET_INPUT_REDUNDANCY) return 0;
    m->count = n;
    for (uint8_t i = 0; i < n; i++) {
        CoopInputFrame *f = &m->frames[i];
        memset(f, 0, sizeof(*f));
        f->seq = R32(&r);
        f->moveForward = RF32(&r); f->moveStrafe = RF32(&r);
        f->turnYawDelta = RF32(&r); f->turnPitchDelta = RF32(&r);
        f->buttons = R32(&r);
        f->selectedItem = (int)(int8_t)R8(&r);
        f->throwCharge = RF32(&r);
        f->focusLost = (int)R8(&r);
    }
    return !r.underflow;
}

size_t NetEncodeWorldSnapshot(uint8_t *out, size_t cap, const NetWorldSnapshot *m) {
    NetWriter w; WInit(&w, out, cap);
    W32(&w, m->matchId); W32(&w, m->tickCount);
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) W32(&w, m->lastInputSeq[i]);
    W32(&w, (uint32_t)m->floor);
    W8(&w, m->mode); W8(&w, m->tier);
    W32(&w, (uint32_t)m->pressureFixed1000);
    W32(&w, (uint32_t)m->teamLoadFixed1000);
    WF32(&w, m->doorOpen); WF32(&w, m->doorTempLockT); WF32(&w, m->doorSealHoldT);
    W8(&w, m->doorSealed);
    W8(&w, m->sharedFusesHeld); W8(&w, m->sharedFusesNeeded); W8(&w, m->sharedBreakerOpen);
    W32(&w, (uint32_t)m->sharedGoldPoolTotal);
    W8(&w, m->floorPhase); W8(&w, m->emergencyAlarm); W8(&w, (uint8_t)m->recallTargetPid);
    WF32(&w, m->duoGraceTimer); WF32(&w, m->stagingTimer);
    W32(&w, (uint32_t)m->recallTotalCost); W32(&w, (uint32_t)m->recallFunded);
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        const NetSnapPlayer *p = &m->players[i];
        W8(&w, p->active); W8(&w, p->seat); W8(&w, p->life); W8(&w, p->region);
        W8(&w, p->role); W8(&w, p->flashlightOn);
        W8(&w, (uint8_t)p->hiddenIn); W8(&w, (uint8_t)p->cabinBoothSlot);
        WF32(&w, p->posX); WF32(&w, p->posY);
        WF32(&w, p->airX); WF32(&w, p->airY);
        WF32(&w, p->dirX); WF32(&w, p->dirY); WF32(&w, p->pitch);
        WF32(&w, p->sanity); WF32(&w, p->battery); WF32(&w, p->stamina);
        W32(&w, (uint32_t)p->carryGold); W32(&w, (uint32_t)p->bankGold);
        W32(&w, (uint32_t)p->selectedItem);
        WF32(&w, p->disconnectTimer);
        W8(&w, p->downCount); W8(&w, p->floorVote); W8(&w, (uint8_t)p->dragTargetId);
        WF32(&w, p->bleedoutTimer); WF32(&w, p->reviveProgress);
    }
    for (int i = 0; i < MON_HUNTER_MAX; i++) {
        const NetSnapHunter *h = &m->hunters[i];
        W8(&w, h->active); W8(&w, h->chasing);
        W8(&w, (uint8_t)h->targetPid); W8(&w, h->lastRegion);
        WF32(&w, h->x); WF32(&w, h->y);
    }
    W8(&w, m->voiceAttractsMonsters ? 0xA6 : 0xA5);
    for (int i=0;i<COOP_MAX_PLAYERS;i++) W8(&w,m->visualPose[i]);
    return w.overflow ? 0 : w.pos;
}

int NetDecodeWorldSnapshot(const uint8_t *in, size_t len, NetWorldSnapshot *m) {
    NetReader r; RInit(&r, in, len);
    m->matchId = R32(&r); m->tickCount = R32(&r);
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) m->lastInputSeq[i] = R32(&r);
    m->floor = (int32_t)R32(&r);
    m->mode = R8(&r); m->tier = R8(&r);
    m->pressureFixed1000 = (int32_t)R32(&r);
    m->teamLoadFixed1000 = (int32_t)R32(&r);
    m->doorOpen = RF32(&r); m->doorTempLockT = RF32(&r); m->doorSealHoldT = RF32(&r);
    m->doorSealed = R8(&r);
    m->sharedFusesHeld = R8(&r); m->sharedFusesNeeded = R8(&r); m->sharedBreakerOpen = R8(&r);
    m->sharedGoldPoolTotal = (int32_t)R32(&r);
    m->floorPhase = R8(&r); m->emergencyAlarm = R8(&r); m->recallTargetPid = (int8_t)R8(&r);
    m->duoGraceTimer = RF32(&r); m->stagingTimer = RF32(&r);
    m->recallTotalCost = (int32_t)R32(&r); m->recallFunded = (int32_t)R32(&r);
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        NetSnapPlayer *p = &m->players[i];
        p->active = R8(&r); p->seat = R8(&r); p->life = R8(&r); p->region = R8(&r);
        p->role = R8(&r); p->flashlightOn = R8(&r);
        p->hiddenIn = (int8_t)R8(&r); p->cabinBoothSlot = (int8_t)R8(&r);
        p->posX = RF32(&r); p->posY = RF32(&r);
        p->airX = RF32(&r); p->airY = RF32(&r);
        p->dirX = RF32(&r); p->dirY = RF32(&r); p->pitch = RF32(&r);
        p->sanity = RF32(&r); p->battery = RF32(&r); p->stamina = RF32(&r);
        p->carryGold = (int32_t)R32(&r); p->bankGold = (int32_t)R32(&r);
        p->selectedItem = (int32_t)R32(&r);
        p->disconnectTimer = RF32(&r);
        p->downCount = R8(&r); p->floorVote = R8(&r); p->dragTargetId = (int8_t)R8(&r);
        p->bleedoutTimer = RF32(&r); p->reviveProgress = RF32(&r);
    }
    for (int i = 0; i < MON_HUNTER_MAX; i++) {
        NetSnapHunter *h = &m->hunters[i];
        h->active = R8(&r); h->chasing = R8(&r);
        h->targetPid = (int8_t)R8(&r); h->lastRegion = R8(&r);
        h->x = RF32(&r); h->y = RF32(&r);
    }
    m->voiceAttractsMonsters=0;
    memset(m->visualPose,0,sizeof(m->visualPose));
    if (!r.underflow && r.pos < r.len) {
        if (r.len-r.pos != 1+COOP_MAX_PLAYERS) return 0;
        uint8_t marker=R8(&r);
        if (marker!=0xA5 && marker!=0xA6) return 0;
        m->voiceAttractsMonsters=(marker==0xA6);
        for (int i=0;i<COOP_MAX_PLAYERS;i++) {
            uint8_t cue=R8(&r);
            if (cue > COOP_ANIM_THROW+1) return 0;
            m->visualPose[i]=cue;
        }
    }
    return !r.underflow;
}

size_t NetEncodeCoopPing(uint8_t *out, size_t cap, const NetCoopPingPacket *m) {
    NetWriter w; WInit(&w, out, cap);
    W8(&w, (uint8_t)m->senderPid); W8(&w, m->kind); W8(&w, m->region);
    WF32(&w, m->x); WF32(&w, m->y);
    return w.overflow ? 0 : w.pos;
}
int NetDecodeCoopPing(const uint8_t *in, size_t len, NetCoopPingPacket *m) {
    NetReader r; RInit(&r, in, len);
    m->senderPid = (int8_t)R8(&r); m->kind = R8(&r); m->region = R8(&r);
    m->x = RF32(&r); m->y = RF32(&r);
    return !r.underflow && len==11 && m->kind<=3 && m->region<=2 &&
           m->x>=0 && m->x<MAP_WIDTH && m->y>=0 && m->y<MAP_HEIGHT;
}

size_t NetEncodeVoiceFrame(uint8_t *out, size_t cap, const NetVoiceFramePacket *m) {
    NetWriter w; WInit(&w, out, cap);
    uint16_t n = m->len > 160u ? 160u : m->len;
    W8(&w, (uint8_t)m->senderPid); W8(&w, m->rmsLevel); W16(&w, n);
    if (w.pos + n > w.cap) return 0;
    if (n > 0) { memcpy(w.buf + w.pos, m->data, n); w.pos += n; }
    return w.overflow ? 0 : w.pos;
}
int NetDecodeVoiceFrame(const uint8_t *in, size_t len, NetVoiceFramePacket *m) {
    NetReader r; RInit(&r, in, len);
    m->senderPid = (int8_t)R8(&r); m->rmsLevel = R8(&r); m->len = R16(&r);
    if (r.underflow || m->len > 160u || r.pos + m->len > r.len) return 0;
    if (m->len > 0) memcpy(m->data, r.buf + r.pos, m->len);
    return 1;
}

/* Optional recipient-specific snapshot. One full (not delta) view each
 * emission: a lost datagram or late join needs no previous field packet. */
typedef struct {
    unsigned match,tick,stockSeed,relay,unlocked,started[MAX_CONTAINERS];
    int floor,owner,sold,rank,items[ITEM_SLOT_COUNT];
    float batteryMax,abilityCd,throwCd,wrenchCd,charge,active,buff,web,slow;
    int charging;
    CoopCrateClaim claim[MAX_CONTAINERS];
    CoopDrawerState drawers[MAX_CONTAINERS];
    CoopCartSlotState carts[COOP_CART_SLOTS];
    CoopDroppedBag bags[COOP_BAG_SLOTS];
} FieldView;

size_t NetWriteFieldState(uint8_t *out,size_t cap,const CoopWorldState *w,
                          uint32_t match,int pid){
    if(!out||!w||(unsigned)pid>=COOP_MAX_PLAYERS||!w->players[pid].active)return 0;
    NetWriter e; WInit(&e,out,cap);const CoopPlayerState*p=&w->players[pid];
    W8(&e,1);W32(&e,match);W16(&e,(uint16_t)w->floor);W32(&e,w->tickCount);W8(&e,(uint8_t)pid);
    W32(&e,p->shopStockSeed);W16(&e,w->stockSold[pid]);W8(&e,(uint8_t)w->gearRank[pid]);
    WF32(&e,p->batteryMax);WF32(&e,p->abilityCd);WF32(&e,p->throwCd);WF32(&e,p->wrenchCd);
    for(int i=0;i<ITEM_SLOT_COUNT;i++)W32(&e,(uint32_t)p->items[i]);
    W8(&e,(uint8_t)w->relayMask);W16(&e,(uint16_t)w->unlockedMask);
    unsigned changed=0;
    for(int i=0;i<MAX_CONTAINERS;i++)
        if(w->crateClaims[i].claimedByPid>=0||w->crateClaims[i].contentsTaken||
           w->drawers[i].upperTaken||w->drawers[i].lowerTaken||w->lockBeginTick[i])changed|=1u<<i;
    W16(&e,(uint16_t)changed);
    for(int i=0;i<MAX_CONTAINERS;i++)if(changed&(1u<<i)){
        const CoopCrateClaim*c=&w->crateClaims[i];
        W8(&e,(uint8_t)(c->claimedByPid+1));
        W8(&e,(uint8_t)((!!c->contentsTaken)|((!!w->drawers[i].upperTaken)<<1)|((!!w->drawers[i].lowerTaken)<<2)));
        WF32(&e,fmaxf(0,c->priorityTimer));W32(&e,w->lockBeginTick[i]);
    }
    for(int i=0;i<COOP_CART_SLOTS;i++){const CoopCartSlotState*c=&w->cartSlots[i];
        W8(&e,(uint8_t)((!!c->onRail)|((!!c->dockedAtStation)<<1)|((!!c->cargoLoaded)<<2)|((!!c->cargoClaimed)<<3)));}
    unsigned bags=0;for(int i=0;i<COOP_BAG_SLOTS;i++)
        if(w->bags[i].active&&w->bags[i].region==(int)p->region)bags|=1u<<i;
    W8(&e,(uint8_t)bags);
    for(int i=0;i<COOP_BAG_SLOTS;i++)if(bags&(1u<<i)){
        W8(&e,(uint8_t)w->bags[i].region);WF32(&e,w->bags[i].x);WF32(&e,w->bags[i].y);
    }
    W8(&e,1);W8(&e,(uint8_t)!!p->isCharging);WF32(&e,p->chargeT);WF32(&e,p->abilityActiveT);WF32(&e,p->abilityBuffSprintDrainT);
    /* Only the affected peer receives these private status timers. An absent T2 means clear. */
    if(w->special.webRemain[pid]>0.f||w->special.slow[pid]>0.f){
        W8(&e,2);WF32(&e,w->special.webRemain[pid]);WF32(&e,w->special.slow[pid]);
    }
    return e.overflow?0:e.pos;
}
int NetReceiveFieldState(const uint8_t *in,size_t len,int pid,NetFieldCursor *cursor){
    if(!in||!cursor||(unsigned)pid>=COOP_MAX_PLAYERS)return 0;
    NetReader r;RInit(&r,in,len);FieldView v={0};CoopWorldState*w=CoopWorld();
    if(R8(&r)!=1)return 0;
    v.match=R32(&r);v.floor=R16(&r);v.tick=R32(&r);v.owner=R8(&r);
    if(!w->active||!w->players[pid].active||v.owner!=pid||pid!=w->localView.localPlayerId||
       v.match!=w->matchId||v.floor!=w->floor||
       (cursor->valid&&cursor->match==v.match&&cursor->floor==v.floor&&
        (int32_t)(v.tick-cursor->tick)<=0))return 0;
    v.stockSeed=R32(&r);v.sold=R16(&r);v.rank=R8(&r);
    v.batteryMax=RF32(&r);v.abilityCd=RF32(&r);v.throwCd=RF32(&r);v.wrenchCd=RF32(&r);
    if(v.rank>6||!isfinite(v.batteryMax)||v.batteryMax<0||v.batteryMax>10000||
       !isfinite(v.abilityCd)||!isfinite(v.throwCd)||!isfinite(v.wrenchCd))return 0;
    for(int i=0;i<ITEM_SLOT_COUNT;i++){uint32_t n=R32(&r);if(n>INT_MAX)return 0;v.items[i]=(int)n;}
    v.relay=R8(&r);v.unlocked=R16(&r);unsigned changed=R16(&r);
    if(v.relay>15||(v.unlocked|changed)>=(1u<<MAX_CONTAINERS))return 0;
    for(int i=0;i<MAX_CONTAINERS;i++){v.claim[i].claimedByPid=-1;if(changed&(1u<<i)){
        int who=R8(&r),bits=R8(&r);if(who>COOP_MAX_PLAYERS||bits>7)return 0;
        v.claim[i].claimedByPid=who-1;v.claim[i].contentsTaken=bits&1;
        v.drawers[i].upperTaken=(bits>>1)&1;v.drawers[i].lowerTaken=(bits>>2)&1;
        v.claim[i].priorityTimer=RF32(&r);v.started[i]=R32(&r);
        if(!isfinite(v.claim[i].priorityTimer)||v.claim[i].priorityTimer<0||v.claim[i].priorityTimer>9)return 0;
    }}
    for(int i=0;i<COOP_CART_SLOTS;i++){int b=R8(&r);if(b>15)return 0;
        v.carts[i]=(CoopCartSlotState){b&1,(b>>1)&1,(b>>2)&1,(b>>3)&1};}
    unsigned bags=R8(&r);
    for(int i=0;i<COOP_BAG_SLOTS;i++)if(bags&(1u<<i)){
        v.bags[i].active=1;v.bags[i].region=R8(&r);v.bags[i].x=RF32(&r);v.bags[i].y=RF32(&r);
        if(v.bags[i].region>COOP_REGION_AIRLOCK_EAST||!isfinite(v.bags[i].x)||!isfinite(v.bags[i].y))return 0;
    }
    if(!r.underflow&&r.pos<len){
        if(R8(&r)!=1)return 0;
        v.charging=R8(&r);v.charge=RF32(&r);v.active=RF32(&r);v.buff=RF32(&r);
        if(v.charging>1||!isfinite(v.charge)||!isfinite(v.active)||!isfinite(v.buff))return 0;
    }
    if(!r.underflow&&r.pos<len){
        if(R8(&r)!=2)return 0;
        v.web=RF32(&r);v.slow=RF32(&r);
        if(!isfinite(v.web)||!isfinite(v.slow)||v.web<0||v.web>5.f||v.slow<0||v.slow>2.5f)return 0;
    }
    if(r.underflow||r.pos!=len)return 0;
    CoopPlayerState *p=&w->players[pid];p->shopStockSeed=v.stockSeed;w->stockSold[pid]=(unsigned short)v.sold;
    w->gearRank[pid]=v.rank;p->batteryMax=v.batteryMax;p->abilityCd=v.abilityCd;p->throwCd=v.throwCd;p->wrenchCd=v.wrenchCd;
    p->isCharging=v.charging;p->chargeT=v.charge;p->abilityActiveT=v.active;p->abilityBuffSprintDrainT=v.buff;
    w->special.webRemain[pid]=v.web;w->special.slow[pid]=v.slow;
    memcpy(p->items,v.items,sizeof v.items);w->relayMask=v.relay;w->unlockedMask=v.unlocked;
    memcpy(w->bags,v.bags,sizeof v.bags);
    memcpy(w->crateClaims,v.claim,sizeof v.claim);memcpy(w->lockBeginTick,v.started,sizeof v.started);
    memcpy(w->drawers,v.drawers,sizeof v.drawers);memcpy(w->cartSlots,v.carts,sizeof v.carts);
    for(int i=0;i<containerCount&&i<MAX_CONTAINERS;i++){
        if(v.claim[i].contentsTaken)containers[i].searched=1;
        else if(v.drawers[i].upperTaken&&SpatialCabinetTiers(&containers[i])&&containers[i].lockCode!=CABINET_UPPER_ONLY)
            containers[i].lockCode=CABINET_TOP_SEARCHED;
    }
    if(grid257.count&&CircuitIndependent()){
        grid257.panel[3].recess=(grid257.panel[3].recess&~15)|(int)v.relay;
        int n=0;for(int i=0;i<grid257.count&&i<4;i++)n+=(v.relay>>i)&1u;grid257.done=n;
    }
    *cursor=(NetFieldCursor){v.match,v.tick,v.floor,1};CoopSyncLocalViewToEngine();return 1;
}
