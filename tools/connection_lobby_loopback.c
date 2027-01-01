/* Native normal-flow UDP: actual directory, dedicated room and two accounts.
 * Parent's test runner binds transport exclusively to 127.0.0.1; not a WAN test. */
#include "network/net_online.h"
#include "network/net_online_server.h"
#include "network/net_lan.h"
#include "state.h"
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
static int host,passed;
static void tick(void){if(host)OnlineServerTick(.01f);NetOnlineTick(.01f);Sleep(10);}
static int chk(const char *s,int yes){
    printf("%s %s: %s\n",host?"host":"guest",yes?"PASS":"FAIL",s);fflush(stdout);
    if(!yes)fprintf(stderr,"state=%d status=%s\n",NetOnlineGetState(),NetOnlineStatusText(0));else passed++;return yes;
}
#define WAIT(label,c) do{int ok=0;for(int i=0;i<650;i++){tick();if(i && i%220==0)fprintf(stderr,"waiting %s: state %d; %s\n",label,NetOnlineGetState(),NetOnlineStatusText(0));if(c){ok=1;break;}}if(!chk(label,ok))return 1;}while(0)
#define TEST(label,c) do{if(!chk(label,(c)))return 1;}while(0)
int main(int argc,char **argv){
    if(argc!=5||!getenv("CANITY_DATA_DIR"))return 2;
    host=!strcmp(argv[1],"host");int port=atoi(argv[2]);const char *file=argv[3],*finish=argv[4];
    if(host){
        OnlineServerConfig s={0};s.dirPort=port;s.gamePortBase=(uint16_t)(port+1);
        s.defaultRegion=NET_REGION_CN_EAST;snprintf(s.dataDir,sizeof(s.dataDir),"%s",getenv("CANITY_DATA_DIR"));
        TEST("dedicated process started",OnlineServerStart(&s));
    }
    NetOnlineInit();char addr[32];snprintf(addr,sizeof(addr),"127.0.0.1:%d",port);
    OnlineClientIdentity *id=NetOnlineGetIdentityMut();snprintf(id->directoryAddr,sizeof(id->directoryAddr),"%s",addr);
    TEST("connect through stored address (UI call)",NetOnlineConnectDirectory(id->directoryAddr));
    TEST("configured address survives connect",!strcmp(id->directoryAddr,addr));
    WAIT("authenticated",NetOnlineIsAuthenticated());
    if(host){
        TEST("create private Normal II four with optional password",NetOnlineCreateRoom("AuditRoom","local-pass",NET_REGION_CN_EAST,COOP_MODE_NORMAL,COOP_TIER_2,4,0));
        WAIT("creator seated in private coded room",NetOnlineGetState()==ONLINE_STATE_LOBBY&&strlen(NetOnlineGetRoster()->roomCode)==6&&NetOnlineIsManager()&&!NetOnlineGetRoster()->isPublic);
        id->resume.savedUnixSec=(uint32_t)time(NULL)-7200u;
        WAIT("live heartbeat refreshes a long-session rejoin ticket",id->resume.savedUnixSec>(uint32_t)time(NULL)-30u);
        TEST("manager changes tier only",NetOnlineUpdateRules(COOP_MODE_NORMAL,COOP_TIER_3,4,"AuditRoom",""));
        WAIT("server returned updated tier and preserved password",NetOnlineGetRoster()->base.tier==COOP_TIER_3&&NetOnlineGetRoster()->base.hasPassword);
        FILE *fp=fopen(file,"w");if(!fp)return 2;fprintf(fp,"%s",NetOnlineGetRoster()->roomCode);fclose(fp);
        WAIT("second account joined private room",NetOnlineGetRoster()->base.seats[1].active);
        TEST("toggle public",NetOnlineTogglePublic());WAIT("public roster authoritative",NetOnlineGetRoster()->isPublic);
        WAIT("second account ready",NetOnlineGetRoster()->base.seats[1].ready);
        TEST("manager ready",NetOnlineToggleReady());WAIT("manager ready acknowledged",NetOnlineGetRoster()->base.seats[0].ready);
        TEST("start countdown",NetOnlineStartCountdown(1));WAIT("five-second countdown advertised",NetOnlineGetRoster()->base.countdownActive&&NetOnlineGetRoster()->base.countdownSec>3.5f&&NetOnlineGetRoster()->base.countdownSec<=5.01f);
        TEST("cancel countdown",NetOnlineStartCountdown(0));WAIT("cancel did not debit or enter match",!NetOnlineGetRoster()->base.countdownActive&&NetOnlineGetState()==ONLINE_STATE_LOBBY);
        NetOnlineLeaveRoom();
        WAIT("migration witnessed by remaining player",GetFileAttributesA(finish)!=INVALID_FILE_ATTRIBUTES);
        OnlineServerShutdown();
    }else{
        char code[16]={0};FILE *fp=fopen(file,"r");if(!fp)return 2;if(!fgets(code,sizeof(code),fp)){fclose(fp);return 2;}fclose(fp);
        TEST("first browse private room is not public",NetOnlineRefreshPublicList(NET_REGION_ALL,0,0,0,0));for(int i=0;i<22;i++)tick();
        TEST("private list empty",NetOnlineListCount()==0);
        TEST("join using its six-character code + correct password",NetOnlineJoinByCode(code,"local-pass"));
        WAIT("guest sees manager + correct tier",NetOnlineGetState()==ONLINE_STATE_LOBBY&&!NetOnlineIsManager()&&NetOnlineGetRoster()->base.tier==COOP_TIER_3);
        WAIT("observe public room",NetOnlineGetRoster()->isPublic);
        TEST("five matching public-list filters",NetOnlineRefreshPublicList(NET_REGION_CN_EAST,1,3,250,1));
        WAIT("correct private-to-public room listed",NetOnlineListCount()==1&&!strcmp(NetOnlineListAt(0)->info.roomCode,code));
        TEST("positive member role",NetOnlineSetLocalRole(3));WAIT("role reflected in roster",NetOnlineGetRoster()->base.seats[1].role==3);
        TEST("member ready",NetOnlineToggleReady());
        WAIT("creator leave migrates manager without closing",NetOnlineIsManager()&&NetOnlineGetState()==ONLINE_STATE_LOBBY&&!strcmp(NetOnlineGetRoster()->roomCode,code));
        FILE *o=fopen(finish,"w");if(!o)return 2;fputs("ok",o);fclose(o);
    }
    printf("RESULT %s %d\n",host?"host":"guest",passed);return 0;
}
