/* Two native players, ordinary LAN direct join and buffered inputs. The fixture seeds
 * loaded/powered terminal floors; its scope is last-mile extraction and result delivery. */
#include "../src/network/net_session_lan.c"
#include "environment_256.h"
#include <windows.h>
static int stage,endless,host;
static char root[512];
static int file(const char* key,int set) {
    char filename[700];snprintf(filename,sizeof filename,"%s/%s",root,key);
    if(!set)return GetFileAttributesA(filename)!=INVALID_FILE_ATTRIBUTES;
    FILE*f=fopen(filename,"wb");if(!f)return 0;fputc('1',f);return fclose(f)==0;
}
int __wrap_PlatFocused(void){return 1;}
int __wrap_ActionIsDown(int a){return stage==2 && host && a==ACT_INTERACT;}
int __wrap_PlatKeyDown(int k){return stage==3 && endless && k==(host?VK_RETURN:VK_BACK);}
static void tick(void){
    if(file("s3",0))stage=3;else if(file("s2",0))stage=2;
    NetLanTick(.01f);Sleep(10);
}
#define WAIT(label,expr) do { unsigned limit=GetTickCount()+13000; for(;;){tick();if(expr)break; \
if((int)(GetTickCount()-limit)>=0){fprintf(stderr,"%s %s %s FAIL: %s; phase=%d F=%d stage=%d own=%d bank=%d %s\n",host?"host":"guest",endless?"endless":"normal",label,#expr,g_lan.phase,CoopWorld()->floor,stage,CoopWorld()->players[g_lan.localPid>=0?g_lan.localPid:0].seat,g_lan.profile.bankGold,NetLanStatusText(0));return 1;}}}while(0)
int main(int argc,char**argv){
    if(argc!=5||!getenv("CANITY_DATA_DIR"))return 2;
    host=!strcmp(argv[1],"host");endless=!strcmp(argv[2],"endless");int port=atoi(argv[3]);
    snprintf(root,sizeof root,"%s",argv[4]);NetLanInit();
    if(host){if(!NetLanHostStart("Lane A","test",endless?COOP_MODE_ENDLESS:COOP_MODE_NORMAL,COOP_TIER_2,2,(uint16_t)port,0))return 3;file("up",1);}
    else{char addr[48];snprintf(addr,sizeof addr,"127.0.0.1:%d",port);
      WAIT("host listening",file("up",0));if(!NetLanJoin(addr,"test"))return 4;}
    CoopWorldState*w=CoopWorld();
    WAIT("roster",g_lan.phase==NET_PHASE_LOBBY && w->players[1].active);
    int me=g_lan.localPid; if(!NetLanSetLocalPrincipal(1))return 5;
    WAIT("principal",w->players[me].principalIndex==1);if(!NetLanToggleReady())return 6;
    if(host){WAIT("all ready",w->players[0].ready&&w->players[1].ready);if(!NetLanHostStartCountdown(1))return 7;}
    WAIT("normal login, verify and snapshots",g_lan.phase==NET_PHASE_IN_MATCH&&w->tickCount>25);
    if(!host)file("initial-client",1);
    if(host){
      WAIT("first client accepted",file("initial-client",0));
      HostBeginFloorSync(endless?5:8,endless?4335:1309,1);
      w->sharedBreakerOpen=1;
      if(!endless&&!Env256F8TriggerController(F8_CTRL_POWER,NULL,0))return 8;
      for(int i=0;i<2;i++){w->players[i].region=COOP_REGION_AIRLOCK_EAST;w->players[i].airX=2.7f;w->players[i].airY=2.5f;}
    }
    WAIT("terminal depth",w->floor==(endless?5:8)&&g_lan.phase==NET_PHASE_IN_MATCH);
    if(!host)file("deep",1);
    if(host){WAIT("remote at terminal",file("deep",0));file("s2",1);}
    if(endless){
        WAIT("staging vote reached",w->floorPhase==COOP_TRANS_ENDLESS_NODE);
        if(!host)file("node",1);
        if(host){WAIT("guest at node",file("node",0));file("s3",1);}
        WAIT("post-cashout F6",w->floor==6 && g_lan.phase==NET_PHASE_IN_MATCH &&
            w->players[1].seat==COOP_SEAT_EXTRACTED&&w->players[0].seat==COOP_SEAT_CONNECTED&&
            (host||g_lan.lastSnapTick>0));
        if(!host){
            if(g_lan.profile.bankGold!=w->players[me].bankGold || w->localView.spectatePlayerId!=0)return 9;
            int bank=g_lan.profile.bankGold;NetLanLeaveRoom(0);
            if(NetLanCanReconnect() || g_lan.profile.bankGold!=bank)return 11;
            file("confirmed",1);
        }
    }else{
        WAIT("connected post-victory seat",g_lan.phase==NET_PHASE_LOBBY&&w->players[me].seat==COOP_SEAT_CONNECTED&&
             !w->players[me].ready&&g_lan.profile.bankGold==w->players[me].bankGold);
        if(!NetLanToggleReady())return 10;
        WAIT("ready again",w->players[me].ready);
        if(!host)file("confirmed",1);
    }
    if(host){WAIT("other independent client verified",file("confirmed",0));
        if(endless){WAIT("voluntary spectator exit cannot restore an active seat",w->players[1].seat==COOP_SEAT_EXTRACTED && !HostPeerListening(1,NetNowMs()));}
        file("end",1);}
    else{WAIT("host finished",file("end",0));}
    printf("PASS LAN %s %s, phase=%d floor=%d seat=%d bank=%d\n",host?"host":"guest",endless?"endless":"normal",g_lan.phase,w->floor,w->players[me].seat,g_lan.profile.bankGold);
    NetLanShutdown();return 0;
}
