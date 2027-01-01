/* CANITY 2.6.0 Connection (C6 Balance & Stability)
 * Isolated Steam Lobby & Valve GameNetworkingSockets (GNS) dynamic C adapter. */

#include "network/net_steam_adapter.h"
#include "network/net_online_protocol.h"
#include "steam_zone.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

#ifdef _WIN32
#define CANITY_WINDOWS_HEADERS_ONLY
#include "common.h"
#undef CANITY_WINDOWS_HEADERS_ONLY
#endif

static NetSteamAdapterStatus g_st;
static int g_stInit = 0;
#ifdef _WIN32
static HMODULE g_gnsDll = NULL;
#endif
static char g_pendingInviteCode[8];

static NetSteamProvider sdk;
void NetSteamAttach(const NetSteamProvider *provider){
    NetSteamAdapterClearLobby();
    sdk=provider?*provider:(NetSteamProvider){0};
    g_st.sdkInitialized=provider!=NULL;
    g_st.identityReady=g_st.transportReady=g_st.sdrRelayReady=0;
}
static const NetTransportAdapter *RefreshProvider(void){
    uint64_t id=0;int relay=0;
    g_st.identityReady=sdk.identity&&sdk.identity(&id)&&id;
    const NetTransportAdapter *t=g_st.identityReady&&sdk.transport?sdk.transport(&relay):NULL;
    g_st.transportReady=t!=NULL;
    g_st.sdrRelayReady=t&&relay;
    if(!g_st.identityReady)g_st.activeLobbyOpen=0;
    return t;
}
void NetSteamAdapterInit(void) {
    if (g_stInit) return;
    memset(&g_st, 0, sizeof(g_st));
    g_pendingInviteCode[0] = '\0';

    g_st.steamRuntimeDetected = SteamZoneReady() ? 1 : 0;

#ifdef _WIN32
    /* Probe optional Valve GameNetworkingSockets runtime without hard link dependency. */
    g_gnsDll = LoadLibraryA("GameNetworkingSockets.dll");
    if (g_gnsDll) {
        g_st.gnsLibraryDetected = 1;
        g_st.sdrRelayReady = 0;
    }
#endif

#ifdef CANITY_STEAM_TEST_PROVIDER
    /* Support launch invite code via environment variable CANITY_STEAM_INVITE_CODE. */
    const char *inv = getenv("CANITY_STEAM_INVITE_CODE");
    if (inv && inv[0]) {
        NetOnlineNormalizeRoomCode(inv, g_pendingInviteCode);
    }

#endif
    if (g_st.gnsLibraryDetected && g_st.steamRuntimeDetected) {
        snprintf(g_st.backendLabel, sizeof(g_st.backendLabel), "Steam detected / SDK unbound");
    } else if (g_st.gnsLibraryDetected) {
        snprintf(g_st.backendLabel, sizeof(g_st.backendLabel), "GNS detected / UDP active");
    } else {
        snprintf(g_st.backendLabel, sizeof(g_st.backendLabel), "NativeWinSock2-UDP-SipHash");
    }
    g_stInit = 1;
}

void NetSteamAdapterShutdown(void) {
    if (!g_stInit) return;
    NetSteamAdapterClearLobby();
#ifdef _WIN32
    if (g_gnsDll) {
        FreeLibrary(g_gnsDll);
        g_gnsDll = NULL;
    }
#endif
    memset(&g_st, 0, sizeof(g_st));
    sdk=(NetSteamProvider){0};
    g_stInit = 0;
}

void NetSteamAdapterGetStatus(NetSteamAdapterStatus *out) {
    if (!out) return;
    if (!g_stInit) NetSteamAdapterInit();
    RefreshProvider();
    *out = g_st;
}

int NetSteamAdapterBindRoomCode(const char *roomCode, int isPublic, int maxPlayers) {
    (void)isPublic; (void)maxPlayers;
    if (!g_stInit) NetSteamAdapterInit();
    if (!roomCode || !roomCode[0]) return 0;
    NetOnlineNormalizeRoomCode(roomCode, g_st.boundRoomCode);
    RefreshProvider();
    g_st.activeLobbyOpen=g_st.identityReady&&sdk.bindLobby&&strlen(g_st.boundRoomCode)==6&&
        sdk.bindLobby(g_st.boundRoomCode,isPublic,maxPlayers);
    return g_st.activeLobbyOpen;
}

void NetSteamAdapterClearLobby(void) {
    if(g_st.activeLobbyOpen&&sdk.leaveLobby)sdk.leaveLobby();
    g_st.activeLobbyOpen = 0;
    g_st.boundRoomCode[0] = '\0';
}

int NetSteamAdapterPollInviteRoomCode(char outRoomCode[8]) {
    if (!outRoomCode) return 0;
    if(sdk.pollInvite&&sdk.pollInvite(outRoomCode))return 1;
    if (!g_pendingInviteCode[0]) return 0;
    snprintf(outRoomCode, 8, "%s", g_pendingInviteCode);
    g_pendingInviteCode[0] = '\0';
    return 1;
}

const NetTransportAdapter *NetSteamAdapterResolveTransport(void) {
    if (!g_stInit) NetSteamAdapterInit();
    const NetTransportAdapter *t=RefreshProvider();
    return t?t:NetTransportActiveAdapter();
}
