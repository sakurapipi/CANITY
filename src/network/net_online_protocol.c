/* CANITY 2.6.0 Connection (C3 Online)
 * SipHash-2-4 authentication, room codes, ticket signing & wire codecs. */

#include "network/net_online_protocol.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

/* ==================== SipHash-2-4 (Pure C99) ==================== */
static uint64_t RotL64(uint64_t x, int b) {
    return (x << b) | (x >> (64 - b));
}

#define SIPROUND() do { \
    v0 += v1; v1 = RotL64(v1, 13); v1 ^= v0; v0 = RotL64(v0, 32); \
    v2 += v3; v3 = RotL64(v3, 16); v3 ^= v2; \
    v0 += v3; v3 = RotL64(v3, 21); v3 ^= v0; \
    v2 += v1; v1 = RotL64(v1, 17); v1 ^= v2; v2 = RotL64(v2, 32); \
} while (0)

uint64_t NetSipHash24(uint64_t k0, uint64_t k1, const void *data, size_t len) {
    const uint8_t *in = (const uint8_t *)data;
    uint64_t v0 = 0x736f6d6570736575ull ^ k0;
    uint64_t v1 = 0x646f72616e646f6dull ^ k1;
    uint64_t v2 = 0x6c7967656e657261ull ^ k0;
    uint64_t v3 = 0x7465646279746573ull ^ k1;

    const uint8_t *end = in + len - (len % 8);
    for (; in != end; in += 8) {
        uint64_t m = ((uint64_t)in[0])
                   | ((uint64_t)in[1] << 8)
                   | ((uint64_t)in[2] << 16)
                   | ((uint64_t)in[3] << 24)
                   | ((uint64_t)in[4] << 32)
                   | ((uint64_t)in[5] << 40)
                   | ((uint64_t)in[6] << 48)
                   | ((uint64_t)in[7] << 56);
        v3 ^= m;
        SIPROUND(); SIPROUND();
        v0 ^= m;
    }

    uint64_t b = ((uint64_t)len) << 56;
    switch (len & 7u) {
    case 7: b |= ((uint64_t)in[6]) << 48; /* fallthrough */
    case 6: b |= ((uint64_t)in[5]) << 40; /* fallthrough */
    case 5: b |= ((uint64_t)in[4]) << 32; /* fallthrough */
    case 4: b |= ((uint64_t)in[3]) << 24; /* fallthrough */
    case 3: b |= ((uint64_t)in[2]) << 16; /* fallthrough */
    case 2: b |= ((uint64_t)in[1]) << 8;  /* fallthrough */
    case 1: b |= ((uint64_t)in[0]); break;
    case 0: break;
    }

    v3 ^= b;
    SIPROUND(); SIPROUND();
    v0 ^= b;
    v2 ^= 0xffu;
    SIPROUND(); SIPROUND(); SIPROUND(); SIPROUND();
    return v0 ^ v1 ^ v2 ^ v3;
}

/* ==================== Helpers ==================== */
typedef struct { uint8_t *buf; size_t cap, pos; int ovf; } OW;
typedef struct { const uint8_t *buf; size_t len, pos; int udf; } OR;

static void OWInit(OW *w, uint8_t *b, size_t c) { w->buf = b; w->cap = c; w->pos = 0; w->ovf = 0; }
static void ORInit(OR *r, const uint8_t *b, size_t l) { r->buf = b; r->len = l; r->pos = 0; r->udf = 0; }

static void OW8(OW *w, uint8_t v) { if (w->pos + 1 > w->cap) { w->ovf = 1; return; } w->buf[w->pos++] = v; }
static void OW16(OW *w, uint16_t v) { OW8(w, (uint8_t)v); OW8(w, (uint8_t)(v >> 8)); }
static void OW32(OW *w, uint32_t v) { OW16(w, (uint16_t)v); OW16(w, (uint16_t)(v >> 16)); }
static void OW64(OW *w, uint64_t v) { OW32(w, (uint32_t)v); OW32(w, (uint32_t)(v >> 32)); }
static void OWStr(OW *w, const char *s, size_t n) {
    if (w->pos + n > w->cap) { w->ovf = 1; return; }
    memset(w->buf + w->pos, 0, n);
    if (s && n > 1) {
        size_t l = strlen(s);
        if (l >= n) l = n - 1;
        memcpy(w->buf + w->pos, s, l);
    }
    w->pos += n;
}

static uint8_t OR8(OR *r) { if (r->pos + 1 > r->len) { r->udf = 1; return 0; } return r->buf[r->pos++]; }
static uint16_t OR16(OR *r) { uint16_t lo = OR8(r); return (uint16_t)(lo | ((uint16_t)OR8(r) << 8)); }
static uint32_t OR32(OR *r) { uint32_t lo = OR16(r); return lo | ((uint32_t)OR16(r) << 16); }
static uint64_t OR64(OR *r) { uint64_t lo = OR32(r); return lo | ((uint64_t)OR32(r) << 32); }
static void ORStr(OR *r, char *out, size_t n) {
    if (r->pos + n > r->len) { r->udf = 1; if (n) out[0] = '\0'; return; }
    memcpy(out, r->buf + r->pos, n);
    if (n) out[n - 1] = '\0';
    r->pos += n;
}

static void OWTicket(OW *w, const NetJoinTicket *t) {
    OW32(w, t->roomId); OW32(w, t->accountId);
    OW32(w, t->issuedUnixSec); OW32(w, t->expireUnixSec);
    OW8(w, t->canManage); OW8(w, t->isReconnect); OW16(w, t->reserved);
    OW64(w, t->macTag);
}
static void ORTicket(OR *r, NetJoinTicket *t) {
    t->roomId = OR32(r); t->accountId = OR32(r);
    t->issuedUnixSec = OR32(r); t->expireUnixSec = OR32(r);
    t->canManage = OR8(r); t->isReconnect = OR8(r); t->reserved = OR16(r);
    t->macTag = OR64(r);
}

const char *NetOnlineRegionCode(NetOnlineRegion r) {
    switch (r) {
    case NET_REGION_CN_EAST: return "CN-EAST";
    case NET_REGION_AP_EAST: return "AP-EAST";
    case NET_REGION_US_WEST: return "US-WEST";
    case NET_REGION_EU_CENT: return "EU-CENT";
    default: return "ALL";
    }
}

const char *NetOnlineRegionLabel(NetOnlineRegion r, int zh) {
    if (zh) {
        switch (r) {
        case NET_REGION_CN_EAST: return "华东 CN-EAST";
        case NET_REGION_AP_EAST: return "亚太 AP-EAST";
        case NET_REGION_US_WEST: return "美西 US-WEST";
        case NET_REGION_EU_CENT: return "欧洲 EU-CENT";
        default: return "全部地区";
        }
    }
    switch (r) {
    case NET_REGION_CN_EAST: return "CN-EAST";
    case NET_REGION_AP_EAST: return "AP-EAST";
    case NET_REGION_US_WEST: return "US-WEST";
    case NET_REGION_EU_CENT: return "EU-CENT";
    default: return "ALL REGIONS";
    }
}

void NetOnlineGenerateRoomCode(uint32_t seed, char out[NET_ONLINE_CODE_BUF]) {
    static const char kAlpha[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"; /* 32 chars, no 0/O/1/I */
    uint32_t x = seed ^ 0x9E3779B9u;
    for (int i = 0; i < NET_ONLINE_ROOM_CODE_LEN; i++) {
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        out[i] = kAlpha[x & 31u];
    }
    out[NET_ONLINE_ROOM_CODE_LEN] = '\0';
}

void NetOnlineNormalizeRoomCode(const char *in, char out[NET_ONLINE_CODE_BUF]) {
    memset(out, 0, NET_ONLINE_CODE_BUF);
    if (!in) return;
    int pos = 0;
    for (size_t i = 0; in[i] && pos < NET_ONLINE_ROOM_CODE_LEN; i++) {
        unsigned char c = (unsigned char)in[i];
        if (isalnum(c)) {
            char up = (char)toupper(c);
            if (up == 'O') up = '0';
            if (up == 'I') up = '1';
            out[pos++] = up;
        }
    }
    out[pos] = '\0';
}

uint64_t NetOnlineSignTicket(const NetJoinTicket *t, uint64_t clusterSecret) {
    uint8_t raw[20];
    OW w; OWInit(&w, raw, sizeof(raw));
    OW32(&w, t->roomId); OW32(&w, t->accountId);
    OW32(&w, t->issuedUnixSec); OW32(&w, t->expireUnixSec);
    OW8(&w, t->canManage); OW8(&w, t->isReconnect); OW16(&w, t->reserved);
    return NetSipHash24(clusterSecret, clusterSecret ^ 0x434E545932363033ull, raw, w.pos);
}

int NetOnlineVerifyTicket(const NetJoinTicket *t, uint64_t clusterSecret, uint32_t nowUnixSec) {
    if (!t || t->roomId == 0u || t->accountId == 0u) return 0;
    if (nowUnixSec > t->expireUnixSec) return 0;
    uint64_t expect = NetOnlineSignTicket(t, clusterSecret);
    return expect == t->macTag;
}

/* ==================== Codecs ==================== */
size_t NetEncodeOnlineAuthReq(uint8_t *out, size_t cap, const NetOnlineAuthReq *m) {
    OW w; OWInit(&w, out, cap);
    OW16(&w, m->protoVer); OW32(&w, m->contentVer);
    OW32(&w, m->accountId); OW64(&w, m->accountSecret);
    OWStr(&w, m->displayName, NET_NAME_MAX);
    return w.ovf ? 0 : w.pos;
}
int NetDecodeOnlineAuthReq(const uint8_t *in, size_t len, NetOnlineAuthReq *m) {
    OR r; ORInit(&r, in, len);
    m->protoVer = OR16(&r); m->contentVer = OR32(&r);
    m->accountId = OR32(&r); m->accountSecret = OR64(&r);
    ORStr(&r, m->displayName, NET_NAME_MAX);
    return !r.udf;
}

size_t NetEncodeOnlineAuthResp(uint8_t *out, size_t cap, const NetOnlineAuthResp *m) {
    OW w; OWInit(&w, out, cap);
    OW8(&w, m->ok); OW8(&w, m->errCode);
    OW32(&w, m->accountId); OW64(&w, m->accountSecret); OW64(&w, m->sessionToken);
    OW32(&w, (uint32_t)m->serverBankGold); OW32(&w, m->serverUnixSec);
    OWStr(&w, m->displayName, NET_NAME_MAX);
    return w.ovf ? 0 : w.pos;
}
int NetDecodeOnlineAuthResp(const uint8_t *in, size_t len, NetOnlineAuthResp *m) {
    OR r; ORInit(&r, in, len);
    m->ok = OR8(&r); m->errCode = OR8(&r);
    m->accountId = OR32(&r); m->accountSecret = OR64(&r); m->sessionToken = OR64(&r);
    m->serverBankGold = (int32_t)OR32(&r); m->serverUnixSec = OR32(&r);
    ORStr(&r, m->displayName, NET_NAME_MAX);
    return !r.udf;
}

size_t NetEncodeOnlineListReq(uint8_t *out, size_t cap, const NetOnlineListReq *m) {
    OW w; OWInit(&w, out, cap);
    OW8(&w, m->regionFilter); OW8(&w, m->modeFilter); OW8(&w, m->tierFilter); OW8(&w, m->onlyHasSlot);
    OW16(&w, m->maxPingMs); OW32(&w, m->clientTimeMs); OW32(&w, m->contentVer);
    return w.ovf ? 0 : w.pos;
}
int NetDecodeOnlineListReq(const uint8_t *in, size_t len, NetOnlineListReq *m) {
    OR r; ORInit(&r, in, len);
    m->regionFilter = OR8(&r); m->modeFilter = OR8(&r); m->tierFilter = OR8(&r); m->onlyHasSlot = OR8(&r);
    m->maxPingMs = OR16(&r); m->clientTimeMs = OR32(&r); m->contentVer = OR32(&r);
    return !r.udf;
}

size_t NetEncodeOnlineListResp(uint8_t *out, size_t cap, const NetOnlineListResp *m) {
    OW w; OWInit(&w, out, cap);
    uint8_t n = m->count > NET_ONLINE_MAX_LIST_ROOMS ? NET_ONLINE_MAX_LIST_ROOMS : m->count;
    OW32(&w, m->echoTimeMs);
    OW8(&w, n);
    for (uint8_t i = 0; i < n; i++) {
        const NetOnlineRoomEntry *e = &m->entries[i];
        OW32(&w, e->roomId); OW16(&w, e->gamePort); OW32(&w, e->contentVer);
        OW8(&w, e->region); OW8(&w, e->mode); OW8(&w, e->tier);
        OW8(&w, e->playerCount); OW8(&w, e->maxPlayers); OW8(&w, e->hasPassword); OW8(&w, e->inMatch);
        OWStr(&w, e->roomCode, NET_ONLINE_CODE_BUF);
        OWStr(&w, e->roomName, NET_NAME_MAX);
        OWStr(&w, e->managerName, NET_NAME_MAX);
    }
    return w.ovf ? 0 : w.pos;
}
int NetDecodeOnlineListResp(const uint8_t *in, size_t len, NetOnlineListResp *m) {
    OR r; ORInit(&r, in, len);
    m->echoTimeMs = OR32(&r);
    uint8_t n = OR8(&r);
    if (n > NET_ONLINE_MAX_LIST_ROOMS) return 0;
    m->count = n;
    for (uint8_t i = 0; i < n; i++) {
        NetOnlineRoomEntry *e = &m->entries[i];
        e->roomId = OR32(&r); e->gamePort = OR16(&r); e->contentVer = OR32(&r);
        e->region = OR8(&r); e->mode = OR8(&r); e->tier = OR8(&r);
        e->playerCount = OR8(&r); e->maxPlayers = OR8(&r); e->hasPassword = OR8(&r); e->inMatch = OR8(&r);
        ORStr(&r, e->roomCode, NET_ONLINE_CODE_BUF);
        ORStr(&r, e->roomName, NET_NAME_MAX);
        ORStr(&r, e->managerName, NET_NAME_MAX);
    }
    return !r.udf;
}

size_t NetEncodeOnlineCreateReq(uint8_t *out, size_t cap, const NetOnlineCreateReq *m) {
    OW w; OWInit(&w, out, cap);
    OW32(&w, m->accountId); OW64(&w, m->sessionToken); OW32(&w, m->contentVer);
    OW8(&w, m->region); OW8(&w, m->mode); OW8(&w, m->tier); OW8(&w, m->maxPlayers); OW8(&w, m->isPublic);
    OWStr(&w, m->roomName, NET_NAME_MAX);
    OWStr(&w, m->password, NET_PASS_MAX);
    return w.ovf ? 0 : w.pos;
}
int NetDecodeOnlineCreateReq(const uint8_t *in, size_t len, NetOnlineCreateReq *m) {
    OR r; ORInit(&r, in, len);
    m->accountId = OR32(&r); m->sessionToken = OR64(&r); m->contentVer = OR32(&r);
    m->region = OR8(&r); m->mode = OR8(&r); m->tier = OR8(&r); m->maxPlayers = OR8(&r); m->isPublic = OR8(&r);
    ORStr(&r, m->roomName, NET_NAME_MAX);
    ORStr(&r, m->password, NET_PASS_MAX);
    return !r.udf;
}

size_t NetEncodeOnlineCreateResp(uint8_t *out, size_t cap, const NetOnlineCreateResp *m) {
    OW w; OWInit(&w, out, cap);
    OW8(&w, m->ok); OW8(&w, m->errCode);
    OW32(&w, m->roomId); OW16(&w, m->gamePort);
    OW8(&w, m->region); OW8(&w, m->isPublic);
    OWStr(&w, m->roomCode, NET_ONLINE_CODE_BUF);
    OWTicket(&w, &m->ticket);
    return w.ovf ? 0 : w.pos;
}
int NetDecodeOnlineCreateResp(const uint8_t *in, size_t len, NetOnlineCreateResp *m) {
    OR r; ORInit(&r, in, len);
    m->ok = OR8(&r); m->errCode = OR8(&r);
    m->roomId = OR32(&r); m->gamePort = OR16(&r);
    m->region = OR8(&r); m->isPublic = OR8(&r);
    ORStr(&r, m->roomCode, NET_ONLINE_CODE_BUF);
    ORTicket(&r, &m->ticket);
    return !r.udf;
}

size_t NetEncodeOnlineLookupReq(uint8_t *out, size_t cap, const NetOnlineLookupReq *m) {
    OW w; OWInit(&w, out, cap);
    OW32(&w, m->accountId); OW64(&w, m->sessionToken); OW32(&w, m->contentVer); OW32(&w, m->roomId);
    OWStr(&w, m->roomCode, NET_ONLINE_CODE_BUF);
    OWStr(&w, m->password, NET_PASS_MAX);
    return w.ovf ? 0 : w.pos;
}
int NetDecodeOnlineLookupReq(const uint8_t *in, size_t len, NetOnlineLookupReq *m) {
    OR r; ORInit(&r, in, len);
    m->accountId = OR32(&r); m->sessionToken = OR64(&r); m->contentVer = OR32(&r); m->roomId = OR32(&r);
    ORStr(&r, m->roomCode, NET_ONLINE_CODE_BUF);
    ORStr(&r, m->password, NET_PASS_MAX);
    return !r.udf;
}

size_t NetEncodeOnlineLookupResp(uint8_t *out, size_t cap, const NetOnlineLookupResp *m) {
    OW w; OWInit(&w, out, cap);
    OW8(&w, m->ok); OW8(&w, m->errCode);
    OW32(&w, m->roomId); OW16(&w, m->gamePort);
    OW8(&w, m->region); OW8(&w, m->isPublic);
    OWStr(&w, m->roomCode, NET_ONLINE_CODE_BUF);
    OWStr(&w, m->roomName, NET_NAME_MAX);
    OWTicket(&w, &m->ticket);
    return w.ovf ? 0 : w.pos;
}
int NetDecodeOnlineLookupResp(const uint8_t *in, size_t len, NetOnlineLookupResp *m) {
    OR r; ORInit(&r, in, len);
    m->ok = OR8(&r); m->errCode = OR8(&r);
    m->roomId = OR32(&r); m->gamePort = OR16(&r);
    m->region = OR8(&r); m->isPublic = OR8(&r);
    ORStr(&r, m->roomCode, NET_ONLINE_CODE_BUF);
    ORStr(&r, m->roomName, NET_NAME_MAX);
    ORTicket(&r, &m->ticket);
    return !r.udf;
}

size_t NetEncodeOnlineHelloReq(uint8_t *out, size_t cap, const NetOnlineHelloReq *m) {
    OW w; OWInit(&w, out, cap);
    OW32(&w, m->clientNonce); OW32(&w, m->accountId); OW32(&w, m->roomId); OW32(&w, m->contentVer);
    return w.ovf ? 0 : w.pos;
}
int NetDecodeOnlineHelloReq(const uint8_t *in, size_t len, NetOnlineHelloReq *m) {
    OR r; ORInit(&r, in, len);
    m->clientNonce = OR32(&r); m->accountId = OR32(&r); m->roomId = OR32(&r); m->contentVer = OR32(&r);
    return !r.udf;
}

size_t NetEncodeOnlineHelloChallenge(uint8_t *out, size_t cap, const NetOnlineHelloChallenge *m) {
    OW w; OWInit(&w, out, cap);
    OW32(&w, m->clientNonce); OW32(&w, m->serverNonce); OW64(&w, m->challengeCookie);
    return w.ovf ? 0 : w.pos;
}
int NetDecodeOnlineHelloChallenge(const uint8_t *in, size_t len, NetOnlineHelloChallenge *m) {
    OR r; ORInit(&r, in, len);
    m->clientNonce = OR32(&r); m->serverNonce = OR32(&r); m->challengeCookie = OR64(&r);
    return !r.udf;
}

size_t NetEncodeOnlineHelloJoin(uint8_t *out, size_t cap, const NetOnlineHelloJoin *m) {
    OW w; OWInit(&w, out, cap);
    OW32(&w, m->clientNonce); OW32(&w, m->serverNonce); OW64(&w, m->challengeCookie);
    OW8(&w, m->role); OW8(&w, m->principalIndex);
    OWStr(&w, m->displayName, NET_NAME_MAX);
    OWTicket(&w, &m->ticket);
    return w.ovf ? 0 : w.pos;
}
int NetDecodeOnlineHelloJoin(const uint8_t *in, size_t len, NetOnlineHelloJoin *m) {
    OR r; ORInit(&r, in, len);
    m->clientNonce = OR32(&r); m->serverNonce = OR32(&r); m->challengeCookie = OR64(&r);
    m->role = OR8(&r); m->principalIndex = OR8(&r);
    ORStr(&r, m->displayName, NET_NAME_MAX);
    ORTicket(&r, &m->ticket);
    return !r.udf;
}

size_t NetEncodeOnlineJoinOk(uint8_t *out, size_t cap, const NetOnlineJoinOk *m) {
    OW w; OWInit(&w, out, cap);
    OW32(&w, (uint32_t)m->assignedPid); OW32(&w, m->roomId); OW32(&w, m->matchId);
    OW32(&w, m->configVersion); OW32(&w, m->reconnectTokenLo); OW32(&w, m->reconnectTokenHi);
    OW64(&w, m->sessionKey); OW32(&w, (uint32_t)m->serverBankGold);
    OW8(&w, m->resumedMatch); OW8(&w, m->region); OW8(&w, m->isPublic);
    OWStr(&w, m->roomCode, NET_ONLINE_CODE_BUF);
    return w.ovf ? 0 : w.pos;
}
int NetDecodeOnlineJoinOk(const uint8_t *in, size_t len, NetOnlineJoinOk *m) {
    OR r; ORInit(&r, in, len);
    m->assignedPid = (int32_t)OR32(&r); m->roomId = OR32(&r); m->matchId = OR32(&r);
    m->configVersion = OR32(&r); m->reconnectTokenLo = OR32(&r); m->reconnectTokenHi = OR32(&r);
    m->sessionKey = OR64(&r); m->serverBankGold = (int32_t)OR32(&r);
    m->resumedMatch = OR8(&r); m->region = OR8(&r); m->isPublic = OR8(&r);
    ORStr(&r, m->roomCode, NET_ONLINE_CODE_BUF);
    return !r.udf;
}

size_t NetEncodeOnlineReconnectReq(uint8_t *out, size_t cap, const NetOnlineReconnectReq *m) {
    OW w; OWInit(&w, out, cap);
    OW32(&w, m->roomId); OW32(&w, m->accountId); OW32(&w, (uint32_t)m->pid);
    OW32(&w, m->reconnectTokenLo); OW32(&w, m->reconnectTokenHi); OW32(&w, m->contentVer);
    return w.ovf ? 0 : w.pos;
}
int NetDecodeOnlineReconnectReq(const uint8_t *in, size_t len, NetOnlineReconnectReq *m) {
    OR r; ORInit(&r, in, len);
    m->roomId = OR32(&r); m->accountId = OR32(&r); m->pid = (int32_t)OR32(&r);
    m->reconnectTokenLo = OR32(&r); m->reconnectTokenHi = OR32(&r); m->contentVer = OR32(&r);
    return !r.udf;
}

size_t NetEncodeOnlineRoster(uint8_t *out, size_t cap, const NetOnlineRoster *m) {
    OW w; OWInit(&w, out, cap);
    OW32(&w, m->roomId); OW8(&w, m->region); OW8(&w, m->isPublic);
    OW32(&w, (uint32_t)m->managerPid);
    OWStr(&w, m->roomCode, NET_ONLINE_CODE_BUF);
    if (w.ovf || w.pos >= cap) return 0;
    size_t bn = NetEncodeRosterSync(out + w.pos, cap - w.pos, &m->base);
    return bn ? (w.pos + bn) : 0;
}
int NetDecodeOnlineRoster(const uint8_t *in, size_t len, NetOnlineRoster *m) {
    OR r; ORInit(&r, in, len);
    m->roomId = OR32(&r); m->region = OR8(&r); m->isPublic = OR8(&r);
    m->managerPid = (int32_t)OR32(&r);
    ORStr(&r, m->roomCode, NET_ONLINE_CODE_BUF);
    if (r.udf) return 0;
    return NetDecodeRosterSync(in + r.pos, len - r.pos, &m->base);
}

size_t NetEncodeOnlineReceipt(uint8_t *out, size_t cap, const NetOnlineReceipt *m) {
    OW w; OWInit(&w, out, cap);
    OW32(&w, m->accountId); OW32(&w, (uint32_t)m->serverBankGold);
    OW32(&w, m->lastTxSeq); OW32(&w, m->matchId);
    OW32(&w, (uint32_t)m->deltaGold);
    OW8(&w, m->settled); OW8(&w, m->survived);
    return w.ovf ? 0 : w.pos;
}
int NetDecodeOnlineReceipt(const uint8_t *in, size_t len, NetOnlineReceipt *m) {
    OR r; ORInit(&r, in, len);
    m->accountId = OR32(&r); m->serverBankGold = (int32_t)OR32(&r);
    m->lastTxSeq = OR32(&r); m->matchId = OR32(&r);
    m->deltaGold = (int32_t)OR32(&r);
    m->settled = OR8(&r); m->survived = OR8(&r);
    return !r.udf;
}

size_t NetOnlineSealPacket(uint8_t *out, size_t cap, uint64_t sessionKey,
                           const NetPacketHeader *hdr, const void *payload, size_t payloadLen) {
    if (!out || !hdr || payloadLen + 8 > NET_MAX_PACKET_SIZE - NET_HEADER_SIZE) return 0;
    uint8_t body[NET_MAX_PACKET_SIZE];
    if (payloadLen > 0 && payload) memcpy(body, payload, payloadLen);
    /* MAC covers header metadata + payload using sessionKey */
    uint8_t macInput[NET_MAX_PACKET_SIZE];
    macInput[0] = hdr->type;
    macInput[1] = hdr->flags;
    macInput[2] = (uint8_t)(hdr->seq & 0xFFu);
    macInput[3] = (uint8_t)((hdr->seq >> 8) & 0xFFu);
    macInput[4] = (uint8_t)((hdr->seq >> 16) & 0xFFu);
    macInput[5] = (uint8_t)((hdr->seq >> 24) & 0xFFu);
    if (payloadLen > 0 && payload) memcpy(macInput + 6, payload, payloadLen);
    uint64_t tag = NetSipHash24(sessionKey, sessionKey ^ 0x5A17C30026030001ull, macInput, 6 + payloadLen);
    for (int i = 0; i < 8; i++) body[payloadLen + (size_t)i] = (uint8_t)((tag >> (i * 8)) & 0xFFu);

    NetPacketHeader h2 = *hdr;
    h2.protoVer = (uint16_t)CANITY_ONLINE_PROTO_VER;
    h2.reserved = 1u; /* Marks MAC-authenticated packet */
    return NetEncodePacket(out, cap, &h2, body, payloadLen + 8);
}

int NetOnlineOpenPacket(const uint8_t *buf, size_t len, uint64_t sessionKey,
                        NetPacketHeader *hdrOut, const uint8_t **payloadOut, size_t *payloadLenOut) {
    if (!NetDecodeHeader(buf, len, hdrOut)) return 0;
    if (hdrOut->reserved == 0u || sessionKey == 0ull) {
        *payloadOut = buf + NET_HEADER_SIZE;
        *payloadLenOut = hdrOut->payloadLen;
        return 1;
    }
    if (hdrOut->payloadLen < 8) return 0;
    size_t bodyLen = (size_t)hdrOut->payloadLen - 8u;
    const uint8_t *body = buf + NET_HEADER_SIZE;
    uint64_t rxTag = 0ull;
    for (int i = 0; i < 8; i++) rxTag |= ((uint64_t)body[bodyLen + (size_t)i]) << (i * 8);

    uint8_t macInput[NET_MAX_PACKET_SIZE];
    macInput[0] = hdrOut->type;
    macInput[1] = hdrOut->flags;
    macInput[2] = (uint8_t)(hdrOut->seq & 0xFFu);
    macInput[3] = (uint8_t)((hdrOut->seq >> 8) & 0xFFu);
    macInput[4] = (uint8_t)((hdrOut->seq >> 16) & 0xFFu);
    macInput[5] = (uint8_t)((hdrOut->seq >> 24) & 0xFFu);
    if (bodyLen > 0) memcpy(macInput + 6, body, bodyLen);
    uint64_t expect = NetSipHash24(sessionKey, sessionKey ^ 0x5A17C30026030001ull, macInput, 6 + bodyLen);
    if (expect != rxTag) return 0;

    *payloadOut = body;
    *payloadLenOut = bodyLen;
    return 1;
}
