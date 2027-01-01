#ifndef CANITY_CONNECTION_POLICY_H
#define CANITY_CONNECTION_POLICY_H
#include "coop/coop_types.h"
static inline int ResumeEligible(const CoopPlayerState *p){
    return p->active && (p->seat==COOP_SEAT_CONNECTED ||
        (p->seat==COOP_SEAT_DISCONNECTED && p->disconnectTimer>0));
}
static inline int CanJoinLobby(int phase){return phase==0;}
static inline int OwnsActiveRoom(int active,unsigned owner,unsigned account){
    return active && account!=0 && owner==account;
}
#include "network/net_protocol.h"
#define HOST_COUNTDOWN_SECONDS 5.0f
static inline int HostRosterReady(const CoopWorldState *world,unsigned occupied){
    int count=0;
    for(int i=0;i<COOP_MAX_PLAYERS;i++){
        const CoopPlayerState *p=&world->players[i];
        if(!p->active || p->seat!=COOP_SEAT_CONNECTED)continue;
        if(!(occupied&(1u<<i)) || !p->ready)return 0;
        ++count;
    }
    return count>=2 && count<=world->roster.maxPlayers;
}
typedef enum {HOST_REJECT,HOST_SEND_LAYOUT,HOST_ACCEPT} HostMapReply;
static inline HostMapReply HostCheckMap(const NetMapVerify *mv,const NetFloorSync *fs,int haveLayout,int sent){
    if(mv->contentVer!=NetContentVersionHash())return HOST_REJECT;
    if(mv->ok && NetFloorDigestEqual(&mv->digest,&fs->digest))return HOST_ACCEPT;
    return haveLayout && !sent ? HOST_SEND_LAYOUT : HOST_REJECT;
}
#endif
