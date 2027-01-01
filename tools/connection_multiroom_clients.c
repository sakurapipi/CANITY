/* Four independent client processes. All state changes use production entrypoints.
 * Include client TU to observe accepted snapshot ticks after normal login/map verification.
 * No packet, role, room, seed, digest, roster or snapshot is injected by this test. */
#include "../src/network/net_online_client.c"
#include "network/net_online_server.h"
#include <windows.h>
#include <stdlib.h>
#include <stdio.h>
/* Replace only the physical keyboard/focus boundary when the staged
 * controller is enabled. The normal client sampler, reliable protocol,
 * server authority and snapshots are unchanged. */
static int stage,flow;
static const char *actor,*donePath;
extern void AuditServerFlow(const char *file);
static char msgpath[700];
static const char *path(const char *tag){snprintf(msgpath,sizeof(msgpath),"%s.%s",donePath,tag);return msgpath;}
static void readStage(void){
    if(!flow||!donePath)return;
    FILE *f=fopen(path("stage"),"rb");int x;if(f){if(fscanf(f,"%d",&x)==1)stage=x;fclose(f);}
}
int __wrap_PlatFocused(void){return 1;}
int __wrap_ActionIsDown(int act){
    if(!flow||!actor)return 0;
    if(act==ACT_MOVE_FWD)return (stage==1 && actor[1]=='0')||stage==6;
    if(act==ACT_INTERACT)return (stage==5 && !strcmp(actor,"A0"))||(stage==7 && actor[1]=='0');
    return 0;
}
int __wrap_PlatKeyDown(int vk){
    if(!flow||!actor)return 0;
    if(vk=='K')return (stage==2&&!strcmp(actor,"A0"))||(stage==3&&!strcmp(actor,"B0"));
    return stage==8&&((vk==VK_BACK&&!strcmp(actor,"B0"))||(vk==VK_RETURN&&!strcmp(actor,"B1")));
}
static void poll(void){readStage();NetOnlineTick(.010f);Sleep(10);}
static int mark(const char *p,const char *s){FILE *f=fopen(p,"wb");if(!f)return 0;fputs(s,f);return fclose(f)==0;}
#define WAIT(name,cond) do{int pass=0;for(int it=0;it<1500;it++){poll();if(cond){pass=1;break;}}if(!pass){fprintf(stderr,"%s: %s -> %d %s\n",who,name,NetOnlineGetState(),NetOnlineStatusText(0));return 1;}}while(0)
int main(int argc,char **argv){
    if(argc!=6 || !getenv("CANITY_DATA_DIR"))return 2;
    const char *who=argv[1];int port=atoi(argv[2]);const char *codefile=argv[3],*evidence=argv[4],*finish=argv[5];
    flow=getenv("CANITY_AUDIT_FLOW")!=NULL;actor=who;donePath=finish;
    if(!strcmp(who,"server")){
        OnlineServerConfig s={0};s.dirPort=port;s.gamePortBase=(uint16_t)(port+1);s.defaultRegion=NET_REGION_CN_EAST;
        snprintf(s.dataDir,sizeof(s.dataDir),"%s",getenv("CANITY_DATA_DIR"));
        if(!OnlineServerStart(&s)||!mark(evidence,"ready"))return 2;
        unsigned then=GetTickCount();
        while(GetFileAttributesA(finish)==INVALID_FILE_ATTRIBUTES && GetTickCount()-then<75000){
            OnlineServerTick(.010f);if(flow)AuditServerFlow(finish);Sleep(10);
        }
        printf("server ended with %d active rooms\n",OnlineServerActiveRoomCount());OnlineServerShutdown();return 0;
    }
    int teamSize=getenv("CANITY_AUDIT_TEAM")?atoi(getenv("CANITY_AUDIT_TEAM")):2;if(teamSize<2||teamSize>4)return 8;
    int manager=who[1]=='0';NetOnlineInit();
    char addr[40],code[20];snprintf(addr,sizeof(addr),"127.0.0.1:%d",port);
    if(!NetOnlineConnectDirectory(addr))return 3;
    WAIT("normal directory login",NetOnlineIsAuthenticated());
    if(manager){
        if(!NetOnlineCreateRoom(who,"local",NET_REGION_CN_EAST,(flow && who[0]=='B')?COOP_MODE_ENDLESS:COOP_MODE_NORMAL,who[0]=='A'?COOP_TIER_1:COOP_TIER_2,teamSize,0))return 4;
        WAIT("create/join",NetOnlineGetState()==ONLINE_STATE_LOBBY&&NetOnlineIsManager());
        if(!mark(codefile,NetOnlineGetRoster()->roomCode))return 2;
        WAIT("all seats occupied",NetOnlineGetRoster()->base.seats[teamSize-1].active);
    }else{
        char *read=NULL;for(int i=0;i<250&&!read;i++){poll();FILE *f=fopen(codefile,"r");if(f){read=fgets(code,sizeof(code),f);fclose(f);}}
        if(!read || !NetOnlineJoinByCode(code,"local"))return 5;
        WAIT("join by room code",NetOnlineGetState()==ONLINE_STATE_LOBBY&&!NetOnlineIsManager());
    }
    int pid=NetOnlineGetLocalPid();
    if(!NetOnlineToggleReady())return 6;
    WAIT("actual ready roster",NetOnlineGetRoster()->base.seats[pid].ready);
    if(manager){
        for(int i=0;i<teamSize;i++){WAIT("each seat ready",NetOnlineGetRoster()->base.seats[i].ready);}
        if(!NetOnlineStartCountdown(1))return 7;
    }
    WAIT("5s countdown + production per-client floor verification",NetOnlineGetState()==ONLINE_STATE_IN_MATCH);
    WAIT("receive real server snapshots",g_on.lastSnapTick>=50);
    NetFloorDigest d={0};NetComputeCurrentFloorDigest(&d);
    char result[240];snprintf(result,sizeof(result),"%u %u %u %u %u %u %d\n",(unsigned)NetOnlineAccountId(),(unsigned)CoopWorld()->matchId,
        d.mapDigest,d.propsDigest,d.interactDigest,(unsigned)g_on.lastSnapTick,CoopWorld()->floor);
    printf("%s: %s",who,result);fflush(stdout);if(!mark(evidence,result))return 2;
    int reReady=0;
    for(int i=0;i<(flow?6500:1100) && GetFileAttributesA(finish)==INVALID_FILE_ATTRIBUTES;i++){
        poll();if(!flow)continue;
        const CoopWorldState *w=CoopWorld();
        if(stage==2&&!strcmp(who,"A1")&&w->doorTempLockT>1.f)mark(path("A-lock"),"1");
        if(stage==2&&!strcmp(who,"B1")&&w->doorTempLockT<=0)mark(path("B-clear"),"1");
        if(stage==3&&!strcmp(who,"B1")&&w->doorTempLockT>1.f)mark(path("B-lock"),"1");
        if(stage==4&&w->floor==(who[0]=='A'?8:5)){char tag[24];snprintf(tag,sizeof(tag),"%s-depth",who);mark(path(tag),"1");}
        if(stage==7 && who[0]=='A' && NetOnlineGetState()==ONLINE_STATE_LOBBY &&
           auditReceipt && auditReceiptBalance==g_on.serverBankGold &&
           NetOnlineGetRoster()->base.seats[pid].seat==COOP_SEAT_CONNECTED && !NetOnlineGetRoster()->base.inMatch){
            if(!reReady){reReady=NetOnlineToggleReady();}
            else if(NetOnlineGetRoster()->base.seats[pid].ready){
                char tag[24];snprintf(tag,sizeof(tag),"%s-finish",who);mark(path(tag),"1");
            }
        }
        if(stage==7&&!strcmp(who,"B1")&&w->floorPhase==COOP_TRANS_ENDLESS_NODE)mark(path("B-node"),"1");
        if(stage==8&&!strcmp(who,"B0")&&w->floor==6 && w->players[pid].seat==COOP_SEAT_EXTRACTED && auditReceipt && auditReceiptBalance==g_on.serverBankGold && g_on.lastSnapTick>0 && w->localView.spectatePlayerId==1)mark(path("B-observing"),"1");
        if(stage==9&&!strcmp(who,"B0")&&NetOnlineGetState()==ONLINE_STATE_IN_MATCH){
            int bank=g_on.serverBankGold;NetOnlineLeaveRoom();
            if(NetOnlineCanReconnect() || g_on.serverBankGold!=bank)return 11;
            mark(path("B-left"),"1");
        }
        if(stage==8&&!strcmp(who,"B1")&&w->floor==6&&NetOnlineGetState()==ONLINE_STATE_IN_MATCH)mark(path("B-next"),"1");
    }
    NetOnlineShutdown();return 0;
}
