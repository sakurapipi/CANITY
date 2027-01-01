#ifndef CANITY_NET_STEAM_ADAPTER_H
#define CANITY_NET_STEAM_ADAPTER_H

#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#include "network/net_transport_adapter.h"

/* CANITY 2.6.0 Connection (C6 Balance & Stability)
 * Isolated Steam Lobby + Valve GameNetworkingSockets (GNS / SDR) C adapter boundary.
 *
 * Design rules (section 09.1):
 *   - First release NEVER requires Steam login; single-player, LAN & self-hosted Online
 *     continue working offline without Steam installed.
 *   - Dynamically probes Steam runtime & GameNetworkingSockets DLL when present.
 *   - Maps Steam friend lobby invites directly to CANITY 6-char Online room codes. */

typedef struct {
    int  sdkInitialized,identityReady,transportReady;
    int  steamRuntimeDetected;
    int  gnsLibraryDetected;
    int  sdrRelayReady;
    int  activeLobbyOpen;
    char boundRoomCode[8];
    char backendLabel[48];
} NetSteamAdapterStatus;

/* Caller retains the SDK, provider callbacks run on the game thread. */
typedef struct {
    int (*identity)(uint64_t *id);
    int (*bindLobby)(const char *code,int listed,int seats);
    void (*leaveLobby)(void);
    int (*pollInvite)(char code[8]);
    const NetTransportAdapter *(*transport)(int *relayActive);
} NetSteamProvider;
void NetSteamAttach(const NetSteamProvider *provider);
void NetSteamAdapterInit(void);
void NetSteamAdapterShutdown(void);
void NetSteamAdapterGetStatus(NetSteamAdapterStatus *out);

/* Binds/clears Steam lobby metadata to an active Online room code (no-op if Steam absent). */
int  NetSteamAdapterBindRoomCode(const char *roomCode, int isPublic, int maxPlayers);
void NetSteamAdapterClearLobby(void);
int  NetSteamAdapterPollInviteRoomCode(char outRoomCode[8]);

/* Selects preferred transport adapter ("native" or "gns"; safely falls back to native UDP). */
const NetTransportAdapter *NetSteamAdapterResolveTransport(void);

#endif /* CANITY_NET_STEAM_ADAPTER_H */
