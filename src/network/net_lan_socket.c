#include "network/peer_bridge.h"
/* CANITY 2.6.0 Connection (C2 LAN)
 * WinSock2 non-blocking UDP transport, broadcast discovery & reliable ACK queue.
 * Winsock2 headers are strictly isolated to this translation unit. */

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#define CANITY_WINDOWS_HEADERS_ONLY
#include "common.h"
#undef CANITY_WINDOWS_HEADERS_ONLY
#endif

#include "network/net_transport.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

static int s_wsaRefs = 0;

int NetTransportInit(void) {
#ifdef _WIN32
    if (s_wsaRefs == 0) {
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return 0;
    }
    s_wsaRefs++;
    return 1;
#else
    return 0;
#endif
}

void NetTransportShutdown(void) {
#ifdef _WIN32
    if (s_wsaRefs > 0) {
        s_wsaRefs--;
        if (s_wsaRefs == 0) WSACleanup();
    }
#endif
}

uint32_t NetNowMs(void) {
#ifdef _WIN32
    return (uint32_t)GetTickCount();
#else
    return 0u;
#endif
}

int NetEndpointParse(const char *text, uint16_t defaultPort, NetEndpoint *out) {
    if (!text || !text[0] || !out) return 0;
    char host[128];
    uint16_t port = defaultPort;

    while (*text == ' ' || *text == '\t') text++;
    const char *colon = strchr(text, ':');
    if (colon) {
        size_t n = (size_t)(colon - text);
        if (n == 0 || n >= sizeof(host)) return 0;
        memcpy(host, text, n);
        host[n] = '\0';
        long p = strtol(colon + 1, NULL, 10);
        if (p < 1 || p > 65535) return 0;
        port = (uint16_t)p;
    } else {
        size_t n = strlen(text);
        while (n > 0 && (text[n - 1] == ' ' || text[n - 1] == '\t')) n--;
        if (n == 0 || n >= sizeof(host)) return 0;
        memcpy(host, text, n);
        host[n] = '\0';
    }

    if (!strcmp(host, "localhost") || !strcmp(host, "LOCALHOST")) {
        out->ipv4HostOrder = 0x7F000001u;
        out->port = port;
        return 1;
    }

#ifdef _WIN32
    struct in_addr addr;
    if (inet_pton(AF_INET, host, &addr) == 1) {
        out->ipv4HostOrder = ntohl(addr.s_addr);
        out->port = port;
        return 1;
    }
    struct addrinfo hints;
    struct addrinfo *res = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(host, NULL, &hints, &res) == 0 && res) {
        struct sockaddr_in *sin = (struct sockaddr_in *)res->ai_addr;
        out->ipv4HostOrder = ntohl(sin->sin_addr.s_addr);
        out->port = port;
        freeaddrinfo(res);
        return 1;
    }
    if (res) freeaddrinfo(res);
#endif
    return 0;
}

void NetEndpointFormat(const NetEndpoint *ep, char *buf, size_t cap) {
    if (!ep || !buf || cap == 0) return;
    unsigned int ip = ep->ipv4HostOrder;
    snprintf(buf, cap, "%u.%u.%u.%u:%u",
             (ip >> 24) & 0xFFu, (ip >> 16) & 0xFFu,
             (ip >> 8) & 0xFFu, ip & 0xFFu, (unsigned int)ep->port);
}

int NetEndpointEqual(const NetEndpoint *a, const NetEndpoint *b) {
    if (!a || !b) return 0;
    return a->ipv4HostOrder == b->ipv4HostOrder && a->port == b->port;
}

NetEndpoint NetEndpointBroadcast(uint16_t port) {
    NetEndpoint ep;
    ep.ipv4HostOrder = 0xFFFFFFFFu;
    ep.port = port;
    return ep;
}

int NetLanAddresses(char out[][32],int cap){
    int count=0;
    if(!out||cap<1)return 0;
#ifdef _WIN32
    char host[128];
    struct addrinfo hints={0},*res=NULL;
    hints.ai_family=AF_INET;hints.ai_socktype=SOCK_DGRAM;
    const char *test=getenv("CANITY_NET_LOOPBACK_ONLY");
    if(!(test && test[0]=='1') && !gethostname(host,sizeof host) && !getaddrinfo(host,NULL,&hints,&res)){
        for(int pass=0;pass<2;pass++)for(struct addrinfo *it=res;it && count<cap;it=it->ai_next){
            uint32_t ip=ntohl(((struct sockaddr_in*)it->ai_addr)->sin_addr.s_addr);
            if(!ip || ip>>24==127 || ip>>16==0xa9fe)continue;
            int local=(ip>>24==10 || ip>>16==0xc0a8 || ip>>20==0xac1);
            if(local==pass)continue;
            snprintf(out[count],32,"%u.%u.%u.%u",ip>>24,ip>>16&255,ip>>8&255,ip&255);
            int duplicate=0;
            for(int i=0;i<count;i++)if(!strcmp(out[count],out[i]))duplicate=1;
            if(!duplicate)count++;
        }
        freeaddrinfo(res);
    }
#endif
    return count;
}
void NetGetLocalIpv4String(char *buf,size_t cap){
    char local[1][32];
    if(buf && cap)snprintf(buf,cap,"%s",NetLanAddresses(local,1)?local[0]:"127.0.0.1");
}

int NetSocketOpen(NetUdpSocket *sock, uint16_t bindPort, int enableBroadcast, int reuseAddr) {
    if (!sock) return 0;
    memset(sock, 0, sizeof(*sock));
#ifdef _WIN32
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) return 0;

    if (reuseAddr) {
        BOOL opt = TRUE;
        setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));
    }
    if (enableBroadcast) {
        BOOL opt = TRUE;
        setsockopt(s, SOL_SOCKET, SO_BROADCAST, (const char *)&opt, sizeof(opt));
    }

    u_long nonblock = 1;
    if (ioctlsocket(s, FIONBIO, &nonblock) != 0) {
        closesocket(s);
        return 0;
    }

    /* Disable Windows UDP ICMP port-unreachable WSAECONNRESET spurious errors. */
    {
        DWORD bytesRet = 0;
        BOOL newBehavior = FALSE;
        WSAIoctl(s, (DWORD)0x9800000Cu /* SIO_UDP_CONNRESET */,
                 &newBehavior, sizeof(newBehavior), NULL, 0, &bytesRet, NULL, NULL);
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    /* Optional local-only runs: no interface exposure or LAN discovery broadcast. */
    const char *localOnly = getenv("CANITY_NET_LOOPBACK_ONLY");
    addr.sin_addr.s_addr = htonl(localOnly && localOnly[0] == '1' ? INADDR_LOOPBACK : INADDR_ANY);
    addr.sin_port = htons(bindPort);
    if (bind(s, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        closesocket(s);
        return 0;
    }

    int alen = (int)sizeof(addr);
    if (getsockname(s, (struct sockaddr *)&addr, &alen) == 0) {
        sock->boundPort = ntohs(addr.sin_port);
    } else {
        sock->boundPort = bindPort;
    }
    sock->handle = (uintptr_t)s;
    sock->valid = 1;
    return 1;
#else
    (void)bindPort; (void)enableBroadcast; (void)reuseAddr;
    return 0;
#endif
}

void NetSocketClose(NetUdpSocket *sock) {
    if (!sock || !sock->valid) return;
#ifdef _WIN32
    if(sock->handle!=PEER_SOCKET)closesocket((SOCKET)sock->handle);
#endif
    memset(sock, 0, sizeof(*sock));
}

int NetSocketSend(const NetUdpSocket *sock, const NetEndpoint *to, const void *data, size_t len) {
    if (!sock || !sock->valid || !to || !data || len == 0) return 0;
    if(sock->handle==PEER_SOCKET)return PeerSend(to->port,data,(int)len);
#ifdef _WIN32
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    const char *localOnly = getenv("CANITY_NET_LOOPBACK_ONLY");
    if (localOnly && localOnly[0] == '1' && (to->ipv4HostOrder >> 24) != 127u) return 0;
    addr.sin_addr.s_addr = htonl(to->ipv4HostOrder);
    addr.sin_port = htons(to->port);
    int sent = sendto((SOCKET)sock->handle, (const char *)data, (int)len, 0,
                      (struct sockaddr *)&addr, (int)sizeof(addr));
    return sent == (int)len;
#else
    return 0;
#endif
}

int NetSocketRecv(const NetUdpSocket *sock, void *buf, size_t cap, NetEndpoint *fromOut) {
    if (!sock || !sock->valid || !buf || cap == 0) return 0;
    if(sock->handle==PEER_SOCKET){
        int id=0,bytes=PeerRead(&id,buf,(int)cap);
        if(bytes>0 && fromOut){fromOut->ipv4HostOrder=0x7f000001u;fromOut->port=(uint16_t)id;}
        return bytes;
    }
#ifdef _WIN32
    struct sockaddr_in addr;
    int alen = (int)sizeof(addr);
    int n = recvfrom((SOCKET)sock->handle, (char *)buf, (int)cap, 0,
                     (struct sockaddr *)&addr, &alen);
    if (n <= 0) return 0;
    if (fromOut) {
        fromOut->ipv4HostOrder = ntohl(addr.sin_addr.s_addr);
        fromOut->port = ntohs(addr.sin_port);
    }
    return n;
#else
    (void)fromOut;
    return 0;
#endif
}

void NetReliableInit(NetReliableQueue *q) {
    if (!q) return;
    memset(q, 0, sizeof(*q));
    q->nextSeq = 1u;
}

uint32_t NetReliableSend(NetReliableQueue *q, const NetUdpSocket *sock, const NetEndpoint *to,
                         uint8_t msgType, const void *payload, size_t payloadLen, uint32_t nowMs) {
    if (!q || !sock || !sock->valid || !to) return 0u;
    uint32_t seq = q->nextSeq++;
    if (seq == 0u) seq = q->nextSeq++;

    NetPacketHeader hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.magic = CANITY_NET_MAGIC;
    hdr.protoVer = (uint16_t)CANITY_NET_PROTO_VER;
    hdr.type = msgType;
    hdr.flags = NET_FLAG_RELIABLE;
    hdr.seq = seq;

    int slot = -1;
    for (int i = 0; i < NET_RELIABLE_SLOTS; i++) {
        if (!q->entries[i].used) { slot = i; break; }
    }
    if (slot < 0) {
        /* Evict oldest pending entry so lobby/match traffic never deadlocks. */
        slot = 0;
        for (int i = 1; i < NET_RELIABLE_SLOTS; i++) {
            if ((int32_t)(q->entries[i].lastSendMs - q->entries[slot].lastSendMs) < 0) slot = i;
        }
    }

    NetReliableEntry *e = &q->entries[slot];
    size_t n = NetEncodePacket(e->packet, sizeof(e->packet), &hdr, payload, payloadLen);
    if (n == 0) return 0u;
    e->used = 1;
    e->to = *to;
    e->seq = seq;
    e->lastSendMs = nowMs;
    e->retries = 0;
    e->len = n;
    NetSocketSend(sock, to, e->packet, e->len);
    return seq;
}

void NetReliableAck(NetReliableQueue *q, const NetEndpoint *from, uint32_t ackSeq) {
    if (!q || !from || ackSeq == 0u) return;
    for (int i = 0; i < NET_RELIABLE_SLOTS; i++) {
        NetReliableEntry *e = &q->entries[i];
        if (e->used && e->seq == ackSeq && NetEndpointEqual(&e->to, from)) {
            e->used = 0;
        }
    }
}

void NetReliableTick(NetReliableQueue *q, const NetUdpSocket *sock, uint32_t nowMs) {
    NetReliableTickCounted(q,sock,nowMs,NULL);
}
void NetReliableTickCounted(NetReliableQueue *q, const NetUdpSocket *sock, uint32_t nowMs, void (*stat)(size_t,int)) {
    if (!q || !sock || !sock->valid) return;
    for (int i = 0; i < NET_RELIABLE_SLOTS; i++) {
        NetReliableEntry *e = &q->entries[i];
        if (!e->used) continue;
        if ((uint32_t)(nowMs - e->lastSendMs) >= NET_RELIABLE_RETRY_MS) {
            e->retries++;
            if (e->retries > NET_RELIABLE_MAX_RETRIES) {
                e->used = 0;
                continue;
            }
            e->lastSendMs = nowMs;
            if(NetSocketSend(sock, &e->to, e->packet, e->len)&&stat)stat(e->len,1);
        }
    }
}

void NetReliableClearFor(NetReliableQueue *q, const NetEndpoint *ep) {
    if (!q || !ep) return;
    for (int i = 0; i < NET_RELIABLE_SLOTS; i++) {
        if (q->entries[i].used && NetEndpointEqual(&q->entries[i].to, ep)) {
            q->entries[i].used = 0;
        }
    }
}

void NetSendUnreliable(const NetUdpSocket *sock, const NetEndpoint *to, uint8_t msgType,
                       uint32_t seq, uint32_t ack, const void *payload, size_t payloadLen) {
    if (!sock || !sock->valid || !to) return;
    uint8_t pkt[NET_MAX_PACKET_SIZE];
    NetPacketHeader hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.magic = CANITY_NET_MAGIC;
    hdr.protoVer = (uint16_t)CANITY_NET_PROTO_VER;
    hdr.type = msgType;
    hdr.flags = NET_FLAG_UNRELIABLE;
    hdr.seq = seq;
    hdr.ack = ack;
    size_t n = NetEncodePacket(pkt, sizeof(pkt), &hdr, payload, payloadLen);
    if (n > 0) NetSocketSend(sock, to, pkt, n);
}

void NetSendAckPacket(const NetUdpSocket *sock, const NetEndpoint *to, uint32_t ackSeq) {
    NetSendUnreliable(sock, to, NET_MSG_ACK, 0u, ackSeq, NULL, 0u);
}

void NetRecvWindowInit(NetRecvWindow *w) {
    if (!w) return;
    memset(w, 0, sizeof(*w));
}

int NetRecvWindowAccept(NetRecvWindow *w, uint32_t seq) {
    if (!w || seq == 0u) return 0;
    if (!w->initialized) {
        w->initialized = 1;
        w->highestSeq = seq;
        w->mask = 1ull;
        return 1;
    }
    int32_t diff = (int32_t)(seq - w->highestSeq);
    if (diff > 0) {
        if (diff >= 64) w->mask = 1ull;
        else w->mask = (w->mask << diff) | 1ull;
        w->highestSeq = seq;
        return 1;
    }
    int32_t age = -diff;
    if (age >= 64) return 0;
    uint64_t bit = 1ull << age;
    if (w->mask & bit) return 0;
    w->mask |= bit;
    return 1;
}
