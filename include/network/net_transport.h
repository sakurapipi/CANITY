#ifndef CANITY_NET_TRANSPORT_H
#define CANITY_NET_TRANSPORT_H

#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#include "network/net_protocol.h"

/* Non-blocking UDP transport + lightweight reliable ACK/retransmit queue.
 * No platform socket types leak through this header. */

#define NET_RELIABLE_SLOTS        64
#define NET_RELIABLE_RETRY_MS     60u
#define NET_RELIABLE_MAX_RETRIES  24

typedef struct {
    uint32_t ipv4HostOrder; /* IPv4 address in host byte order (e.g. 0x7F000001) */
    uint16_t port;          /* UDP port in host byte order */
} NetEndpoint;

typedef struct {
    uintptr_t handle;
    uint16_t  boundPort;
    int       valid;
} NetUdpSocket;

typedef struct {
    int         used;
    NetEndpoint to;
    uint32_t    seq;
    uint32_t    lastSendMs;
    int         retries;
    size_t      len;
    uint8_t     packet[NET_MAX_PACKET_SIZE];
} NetReliableEntry;

typedef struct {
    uint32_t         nextSeq;
    NetReliableEntry entries[NET_RELIABLE_SLOTS];
} NetReliableQueue;

typedef struct {
    uint32_t highestSeq;
    uint64_t mask; /* Bit 0 = highestSeq, bit k = highestSeq - k */
    int      initialized;
} NetRecvWindow;

int  NetTransportInit(void);
void NetTransportShutdown(void);
uint32_t NetNowMs(void);

int  NetEndpointParse(const char *text, uint16_t defaultPort, NetEndpoint *out);
void NetEndpointFormat(const NetEndpoint *ep, char *buf, size_t cap);
int  NetEndpointEqual(const NetEndpoint *a, const NetEndpoint *b);
NetEndpoint NetEndpointBroadcast(uint16_t port);
int NetLanAddresses(char out[][32],int cap);
void NetGetLocalIpv4String(char *buf, size_t cap);

int  NetSocketOpen(NetUdpSocket *sock, uint16_t bindPort, int enableBroadcast, int reuseAddr);
void NetSocketClose(NetUdpSocket *sock);
int  NetSocketSend(const NetUdpSocket *sock, const NetEndpoint *to, const void *data, size_t len);
int  NetSocketRecv(const NetUdpSocket *sock, void *buf, size_t cap, NetEndpoint *fromOut);

void NetReliableInit(NetReliableQueue *q);
uint32_t NetReliableSend(NetReliableQueue *q, const NetUdpSocket *sock, const NetEndpoint *to,
                         uint8_t msgType, const void *payload, size_t payloadLen, uint32_t nowMs);
void NetReliableAck(NetReliableQueue *q, const NetEndpoint *from, uint32_t ackSeq);
void NetReliableTick(NetReliableQueue *q, const NetUdpSocket *sock, uint32_t nowMs);
void NetReliableTickCounted(NetReliableQueue *q, const NetUdpSocket *sock, uint32_t nowMs, void (*stat)(size_t,int));
void NetReliableClearFor(NetReliableQueue *q, const NetEndpoint *ep);

void NetSendUnreliable(const NetUdpSocket *sock, const NetEndpoint *to, uint8_t msgType,
                       uint32_t seq, uint32_t ack, const void *payload, size_t payloadLen);
void NetSendAckPacket(const NetUdpSocket *sock, const NetEndpoint *to, uint32_t ackSeq);

void NetRecvWindowInit(NetRecvWindow *w);
/* Returns 1 if seq is new (and records it), 0 if duplicate or too old. */
int  NetRecvWindowAccept(NetRecvWindow *w, uint32_t seq);

#endif /* CANITY_NET_TRANSPORT_H */
