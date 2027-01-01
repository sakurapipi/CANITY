#ifndef CANITY_NET_TRANSPORT_ADAPTER_H
#define CANITY_NET_TRANSPORT_ADAPTER_H

#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#include "network/net_transport.h"

/* CANITY 2.6.0 Connection (C3 Online)
 * Isolated C transport backend adapter boundary (section 09.1).
 * Keeps C99 gameplay and protocol layers completely decoupled from the underlying
 * socket / relay implementation:
 *   - Default backend: Native WinSock2 UDP + SipHash-2-4 authenticated sessions
 *   - Future C6 backend: Valve GameNetworkingSockets / Steam SDR drop-in adapter */

typedef enum {
    NET_BACKEND_NATIVE_UDP = 0,
    NET_BACKEND_GNS_STUB   = 1 /* Reserved for C6 Valve GameNetworkingSockets / Steam SDR */
} NetTransportBackendKind;

typedef struct NetTransportAdapter {
    NetTransportBackendKind kind;
    const char             *name;
    int  (*init)(void);
    void (*shutdown)(void);
    int  (*openSocket)(NetUdpSocket *sock, uint16_t bindPort, int enableBroadcast, int reuseAddr);
    void (*closeSocket)(NetUdpSocket *sock);
    int  (*sendDatagram)(const NetUdpSocket *sock, const NetEndpoint *to, const void *data, size_t len);
    int  (*recvDatagram)(const NetUdpSocket *sock, void *buf, size_t cap, NetEndpoint *fromOut);
} NetTransportAdapter;

/* Returns active transport backend (always native WinSock2 UDP in C3). */
const NetTransportAdapter *NetTransportActiveAdapter(void);

#endif /* CANITY_NET_TRANSPORT_ADAPTER_H */
