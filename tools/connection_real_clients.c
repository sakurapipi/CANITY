/* Normal player-facing controllers, actual UDP, isolated external test identities.
 * Only rendering/input hardware side effects are wrapped, never packets or game rules. */
#include "coop/coop_session.h"
#include "coop/coop_pressure.h"
#include "network/net_lan.h"
#include "network/net_public_layout.h"
#include "network/net_visible_actors.h"
#include "network/net_action_stream.h"
#include "network/net_interp_opt.h"
#include "world_api.h"
#include "entity.h"
#include "coop/coop_sim.h"
#include "loop_api.h"
#include "config_256.h"
#include "system_256.h"
#include "state.h"
#include <math.h>
#include "network/net_online.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <windows.h>
int __wrap_PlatFocused(void){ return 1; }
void __wrap_PlatShowCursor(int v){(void)v;}
void __wrap_PlatSetCapture(int v){(void)v;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
void __wrap_PlaySfx(int id,float v){(void)id;(void)v;}
void __wrap_AudioPlayWorld(int id,float x,float y,float v,float r,int p){(void)id;(void)x;(void)y;(void)v;(void)r;(void)p;}
static int actorId, droppedAction,drifted,repaired;
void __real_NetComputeCurrentFloorDigest(NetFloorDigest*out);
int __real_NetApplyPublicLayout(const uint8_t*b,size_t len,const NetFloorSync*d,NetMapVerify*v);
void __wrap_NetComputeCurrentFloorDigest(NetFloorDigest*out){
    if((actorId==1||actorId==2)&&getenv("CANITY_QA_CLIENT_TILE_DRIFT")&&!drifted){
        drifted=1;worldMap[1][1]^=1;puts("LAYOUT local-only one-tile drift injected");fflush(stdout);
    }
    __real_NetComputeCurrentFloorDigest(out);
}
int __wrap_NetApplyPublicLayout(const uint8_t*b,size_t n,const NetFloorSync*d,NetMapVerify*v){
    uint8_t damaged[NET_LAYOUT_BYTES];
    if(actorId==1 && getenv("CANITY_QA_EXPECT_LAYOUT_REJECT") && n==sizeof damaged){
        memcpy(damaged,b,n);damaged[16+MAP_WIDTH+1]^=1;b=damaged;
    }
    int r=__real_NetApplyPublicLayout(b,n,d,v);
    if(r<0 && getenv("CANITY_QA_LOG_LAYOUT"))
        printf("LAYOUT diagnostic seed=%u floor=%d mode=%d target=%08x/%08x/%08x local=%08x/%08x/%08x\n",
               d->seed,d->floor,d->mode,d->digest.mapDigest,d->digest.propsDigest,d->digest.interactDigest,
               v->digest.mapDigest,v->digest.propsDigest,v->digest.interactDigest);
    if(r>0){repaired=1;puts("LAYOUT authoritative public grid installed; all three digests checked");fflush(stdout);}return r;
}
static int TestLayout(void){
    NetFloorSync f={0};f.matchId=71;f.floor=1;f.seed=122;f.contentVer=NetContentVersionHash();
    NetComputeCurrentFloorDigest(&f.digest);
    NetPublicLayout layout;NetCapturePublicLayout(&layout,&f);if(layout.len!=NET_LAYOUT_BYTES)return 61;
    int original=worldMap[4][4];worldMap[4][4]^=1;NetMapVerify v;
    NetFloorSync stale=f;stale.matchId++;
    if(NetApplyPublicLayout(layout.bytes,layout.len,&stale,&v)||worldMap[4][4]==original)return 62;
    layout.bytes[16+4*MAP_WIDTH+4]^=1;
    if(NetApplyPublicLayout(layout.bytes,layout.len,&f,&v)!=-1||v.ok||worldMap[4][4]==original)return 63;
    layout.bytes[16+4*MAP_WIDTH+4]^=1;
    if(NetApplyPublicLayout(layout.bytes,layout.len,&f,&v)!=1||!v.ok||worldMap[4][4]!=original)return 64;
    puts("PASS public-only geometry correction, stale floor ignored, damaged correction rolled back, triple digest confirmed");return 0;
}
size_t __real_NetActionSample(NetActionTx*,CoopInputFrame*,uint32_t,uint32_t,uint32_t,uint8_t*,size_t);
size_t __wrap_NetActionSample(NetActionTx*t,CoopInputFrame*f,uint32_t m,uint32_t floor,uint32_t now,uint8_t*out,size_t cap){
    int pressed=(f->buttons&COOP_BTN_FLASH)!=0;
    size_t n=__real_NetActionSample(t,f,m,floor,now,out,cap);
    /* Deterministic loss of one original transmission; normal transport, application
     * sequencing and later re-send are untouched. Only guest B performs this fault. */
    if(n && actorId==1 && pressed && !droppedAction){droppedAction=1;puts("ACTION first pressed transmission suppressed");fflush(stdout);return 0;}
    return n;
}
void __wrap_CoopInputSampleDesktop(CoopInputFrame*o,unsigned int seq,float dt){
    (void)dt; CoopInputClear(o);o->seq=seq; o->turnYawDelta=0.012f; if(actorId==1&&seq==55)o->buttons|=COOP_BTN_FLASH;
}
/* Deterministic functional transport contract: no external peers or account data. */
static int CheckActions(void) {
    NetActionRx r={0};NetActionTx t={0};uint8_t ack[16],packet[NET_ACTION_MAX_BYTES],retry[NET_ACTION_MAX_BYTES];
    CoopInputFrame f;CoopInputClear(&f);
    if(NetActionOffer(&r,101,2,100,ack,sizeof ack)!=16||!NetActionAck(&t,101,2,ack,16))return 21;
    uint32_t buttons[]={0,COOP_BTN_WRENCH|COOP_BTN_REVIVE|COOP_BTN_INTERACT,0,COOP_BTN_RECALL_ACTION,0,COOP_BTN_SEAL_LONG,0,COOP_BTN_EXTRACT,0,COOP_BTN_ECHO_OPT_IN};
    size_t len=0;
    for(unsigned i=0;i<sizeof buttons/sizeof buttons[0];i++){
        f.buttons=buttons[i]|COOP_BTN_SPRINT;
        len=NetActionSample(&t,&f,101,2,120+i*10,packet,sizeof packet);
        if(!len||f.buttons!=COOP_BTN_SPRINT)return 22;
        /* deliberately withhold all earlier datagrams */
    }
    f.buttons=COOP_BTN_ECHO_OPT_IN;size_t rn=NetActionSample(&t,&f,101,2,300,retry,sizeof retry);
    if(rn!=len||memcmp(retry,packet,len)!=0||!NetActionReceive(&r,retry,rn))return 23;
    for(unsigned i=0;i<sizeof buttons/sizeof buttons[0];i++){
        NetActionReceive(&r,packet,len); /* buffered duplicates, older consumed ids ignored */
        CoopInputClear(&f);f.buttons=COOP_BTN_SPRINT;NetActionStep(&r,&f);
        if(f.buttons!=(COOP_BTN_SPRINT|buttons[i])||r.consumed!=i+1)return 24;
    }
    if(NetActionOffer(&r,101,2,301,ack,sizeof ack)!=16||!NetActionAck(&t,101,2,ack,16)||t.acked!=sizeof buttons/sizeof buttons[0])return 25;
    uint32_t prev=r.epoch;f.focusLost=1;NetActionStep(&r,&f);
    if(r.held||r.epoch==prev||NetActionReceive(&r,packet,len))return 26;
    NetActionResetRx(&r,101,3);if(NetActionReceive(&r,packet,len))return 27;
    puts("PASS ordered ten gameplay transitions (interact/revive/seal/recall/extract/voluntary-footsteps), cumulative ACK, duplicate batch, initial loss, held/released state, focus and floor epoch");
    return 0;
}
/* Isolated known geometry: one open corridor, then a newly blocked tile. */
static int CheckVisibilityAndOrder(void) {
    CoopSessionCreate(COOP_MODE_NORMAL,COOP_TIER_2,4,123); CoopWorldState *w=CoopWorld();
    int pid=CoopSessionJoinSeat(0,"observer",2,0);
    if(pid!=0)return 1;
    CoopPlayerState *me=&w->players[pid];me->posX=2.5f;me->posY=2.5f;
    for(int x=2;x<=24;x++)worldMap[2][x]=0;
    w->floor=1;w->tickCount=82;w->matchId=731;
    lightBeasts[0].active=1;lightBeasts[0].x=18.5f;lightBeasts[0].y=2.5f;
    lightBeasts[1].active=1;lightBeasts[1].x=6.5f;lightBeasts[1].y=2.5f;
    CollectorSetRemotePose(1,5.5f,2.5f);
    uint8_t b[NET_AUX_MAX_BYTES];
    w->finalControl=2;w->threatMarkedT[1]=2.5f;
    memset(&w->special,0,sizeof w->special);
    w->fields[4]=(CoopField){0,COOP_REGION_MAZE,5.5f,2.5f,7.25f};
    size_t n=NetWriteVisibleActors(b,sizeof b,w,pid);
    if(n!=25+1+MON_HUNTER_MAX+3+7+2+3||b[12]!=7)return 2;
    lightBeasts[0].active=0;CollectorSetRemotePose(0,0,0);
    uint32_t last=0;
    if(!NetReadVisibleActors(b,n,w,&last)||last!=82||!lightBeasts[0].active||!CollectorActive())return 3;
    if(!w->fields[4].ttl || w->fields[4].x!=5.5f || NetReadVisibleActors(b,n,w,&last))return 4;
    w->floor=2;last=0;if(NetReadVisibleActors(b,n,w,&last))return 5;
    w->floor=1;worldMap[2][3]=1;w->tickCount++;
    n=NetWriteVisibleActors(b,sizeof b,w,pid);
    w->threatMarkedT[1]=0;w->finalControl=0;
    if(n!=13+1+MON_HUNTER_MAX+3+2+3||b[12]||!NetReadVisibleActors(b,n,w,&last)||CollectorActive()||lightBeasts[0].active)return 6;
    NetWorldSnapshot snap={0};NetSnapHunter hist[MON_HUNTER_MAX]={0};
    NetSnapHunter actor={1,0,0,0,20.5f,2.5f};snap.hunters[0]=actor;
    NetFilterVisibleHunters(&snap,hist,me,4);if(snap.hunters[0].active||snap.hunters[0].x!=0)return 7;
    worldMap[2][3]=0;snap.hunters[0]=actor;NetFilterVisibleHunters(&snap,hist,me,4);
    if(!snap.hunters[0].active)return 8;
    snap.hunters[0].x+=1;NetFilterVisibleHunters(&snap,hist,me,5);
    if(!snap.hunters[0].active||snap.hunters[0].x!=20.5f)return 9;
    me->region=COOP_REGION_AIRLOCK_EAST;NetFilterVisibleHunters(&snap,hist,me,8);
    if(snap.hunters[0].active||snap.hunters[0].y!=0||w->threatMarkedT[1]!=2.5f||w->fields[4].ttl>0||w->finalControl!=2)return 10;
    /* Same physical space and sight required even though the latest perceived target could be elsewhere. */
    me->region=COOP_REGION_MAZE;actor.lastRegion=0x80;snap.hunters[0]=actor;
    NetFilterVisibleHunters(&snap,hist,me,9);if(snap.hunters[0].active)return 13;
    NetInterpBuffer ib;NetInterpInit(&ib);snap.floor=1;snap.matchId=731;snap.tickCount=15;NetInterpPush(&ib,1,&snap,4);
    snap.tickCount=14;NetInterpPush(&ib,1.04,&snap,4);if(ib.count!=1)return 11;
    snap.floor=2;NetInterpPush(&ib,1.08,&snap,4);if(ib.count!=1||ib.samples[0].snap.floor!=2)return 12;
    puts("PASS sight mask/all actors, redacted coordinates, far visibility continuity, region movement, duplicate/old snapshot discard");return 0;
}
/* Two actual processes close and later two new ones re-enter the original seat/room.
   The only injected gold is a mid-floor pickup to ensure a partial wallet cannot replay. */
static int HostSaveRun(int who,const char*address,const char*expect,const char*signal){
    if(who==6||who==7||who==8){
        NetLanInit();
        int ok;
        if(who==6)ok=NetLanHostStart("unrelated-room","",COOP_MODE_NORMAL,COOP_TIER_1,3,(uint16_t)atoi(strrchr(address,':')+1),0);
        else {
            if(NetLanGetProfile()->bankGold!=1150)return 70;
            if(who==8){NetOnlineInit();ok=NetOnlineConnectDirectory(address);} else ok=NetLanJoin(address,"");
        }
        if(!ok)return 71;
        unsigned long long timeout=GetTickCount64()+8500;
        while(GetTickCount64()<timeout){
            if(who==8){
                NetOnlineTick(.01f);
                if(NetOnlineGetState()==ONLINE_STATE_READY){
                    printf("PUBLIC=%d LAN=%d\n",NetOnlineServerBankGold(),NetLanGetProfile()->bankGold);
                    return NetOnlineServerBankGold()==1500 && NetLanGetProfile()->bankGold==1150?0:72;
                }
            }else{
                NetLanTick(.01f);const NetRosterSync*r=NetLanGetRoster();int pid=NetLanGetLocalPid();
                if(pid>=0&&r&&r->seats[1].active&&r->seats[1].bankGold==1150&&NetLanGetPhase()==NET_PHASE_LOBBY){
                    if(who==7){FILE*f=fopen(signal,"w");if(!f)return 73;fputs("wallet-ok",f);fclose(f);printf("GUEST carried 1150 into unrelated room (%d)\n",pid);return 0;}
                    FILE*f=fopen(signal,"r");if(f){fclose(f);puts("UNRELATED HOST confirms 1150G opening balance without new 1500G grant");return 0;}
                }
            }
            Sleep(10);
        }
        return 74;
    }
    if(who==2||who==5){
        CoopLanProfile profile;CoopLanSaveLoadProfile(&profile);
        if(who==2 && profile.resume.hasResume!=2)return 50;
        if(who==2)profile.bankGold=777; /* stale local file must not overwrite the preserved host wallet */
        if(who==5){strcpy(profile.resume.hostAddr,"127.0.0.1:53001");profile.resume.hasResume=1;}
        profile.resume.savedUnixSec=1; /* persisted preceding-day ticket */
        if(!CoopLanSaveWriteProfile(&profile))return 51;
    }
    NetLanInit();
    if(who==5)return !NetLanCanReconnect()?0:52;
    if(who==4)return !NetLanCanRestoreHostFloor()&&!NetLanRestoreHostFloor()?0:41;
    int host=(who==0||who==3),reopen=(who>=2),role=host?3:2,pr=host?1:2;
    int ok=(who==0)?NetLanHostStart("floor-save-test","",COOP_MODE_NORMAL,COOP_TIER_2,4,(uint16_t)atoi(strrchr(address,':')+1),0):
        (who==3)?NetLanRestoreHostFloor():(who==1)?NetLanJoin(address,""):NetLanReconnect();
    if(!ok){printf("ENTER FAILED: %s\n",NetLanStatusText(0));return 42;}
    int conf=0,ready=0,count=0,seen=0,prev=-1;
    unsigned long long start=GetTickCount64();
    while(GetTickCount64()-start<27000){
        NetLanTick(.01f);int st=NetLanGetPhase(),pid=NetLanGetLocalPid();const NetRosterSync*r=NetLanGetRoster();
        if(prev!=st){printf("side=%d state=%d %s\n",who,st,NetLanStatusText(0));fflush(stdout);prev=st;}
        if(!reopen&&st==NET_PHASE_LOBBY&&r&&r->configVersion&&pid>=0){
            if(!conf){NetLanSetLocalRole(role);NetLanSetLocalPrincipal(pr);conf=1;}
            if(!ready&&r->seats[pid].role==role&&r->seats[pid].principalIndex==pr)ready=NetLanToggleReady();
            if(host&&!count&&r->seats[0].ready&&r->seats[1].ready)count=NetLanHostStartCountdown(1);
        }
        if(!host&&!reopen&&seen&&st==NET_PHASE_IDLE)return NetLanCanReconnect()?0:43;
        if(st==NET_PHASE_IN_MATCH&&pid>=0){
            CoopWorldState*w=CoopWorld();const CoopPlayerState*me=&w->players[pid];
            if(w->tickCount>4 && me->role==role&&me->carryGold==(host?150:350)&&me->bankGold==(host?1350:1150)){
                if(!seen){printf("ENTER pid=%d role=%d match=%u floor=%d seed=%u carry=%d bank=%d\n",pid,role,w->matchId,w->floor,w->seed,me->carryGold,me->bankGold);fflush(stdout);}
                seen++;
                if(who==0 && seen>=90){
                    FILE*f=fopen(expect,"w");if(!f)return 44;fprintf(f,"%u %d %u",w->matchId,w->floor,w->seed);fclose(f);
                    w->players[0].carryGold+=77;
                    NetLanLeaveRoom(1);if(!NetLanCanRestoreHostFloor())return 45;
                    puts("SAVED committed floor entry; provisional +77 is not a bank balance");return 0;
                }
                if(reopen){
                    FILE*f=fopen(expect,"r");unsigned m=0,seed=0;int fl=0;
                    int count2=f?fscanf(f,"%u %d %u",&m,&fl,&seed):0;if(f)fclose(f);
                    if(count2!=3||m!=w->matchId||fl!=w->floor||seed!=w->seed)return 46;
                    if(who==2&&seen>10){if(NetLanGetProfile()->bankGold!=1150)return 75;f=fopen(signal,"w");if(!f)return 47;fputs("OK",f);fclose(f);puts("REJOINED original seat and floor");return 0;}
                    if(who==3 && w->players[1].seat==COOP_SEAT_CONNECTED && (f=fopen(signal,"r"))!=NULL){
                        fclose(f);NetLanLeaveRoom(0);if(NetLanCanRestoreHostFloor())return 48;
                        puts("RESTORED exactly once without debiting again or minting saved provisional gold");return 0;
                    }
                }
            }
        }
        Sleep(10);
    }
    printf("TIMEOUT state=%d role=%d seen=%d status=%s\n",prev,who,seen,NetLanStatusText(0));return 49;
}
/* Stable expedition source plus distinct F5 floor seed, exercised in separate
 * fresh processes with different initial entropy. No routing or billing override. */
static int CheckColdExpedition(int guest) {
    const uint32_t root=3656056094u,deep=4335;
    srand(guest?97531:169);RunRngSeed(guest?4422u:6644u);
    if(!CoopSimStartMatch(COOP_MODE_ENDLESS,COOP_TIER_2,2,root) ||
       g_c256.runUidLo!=root || CoopWorld()->seed!=root) return 91;
    uint8_t raw[80];NetFloorSync s={0},rx;
    s.matchId=91;s.floor=5;s.seed=deep;s.expeditionSeed=root;s.mode=COOP_MODE_ENDLESS;
    size_t n=NetEncodeFloorSync(raw,sizeof(raw),&s);
    if(n!=39||!NetDecodeFloorSync(raw,n,&rx)||rx.seed!=deep||rx.expeditionSeed!=root||
       NetDecodeFloorSync(raw,n-1,&rx)||!NetDecodeFloorSync(raw,n-4,&rx)||rx.expeditionSeed!=deep)return 92;
    if(!CoopSimSetupFloor(5,deep))return 93;
    NetFloorDigest d;NetComputeCurrentFloorDigest(&d);unsigned flags=0;
    for(int i=0;i<END_ANOM_COUNT;i++)if(Sys256EndlessHasAnomaly((SysEndlessAnomaly)i))flags|=1u<<i;
    printf("EXPEDITION %u %u %08x/%08x/%08x anomalies=%x\n",g_c256.runUidLo,deep,d.mapDigest,d.propsDigest,d.interactDigest,flags);
    if(!CoopSimSetupFloor(6,deep+1))return 94;
    NetComputeCurrentFloorDigest(&d);flags=0;
    for(int i=0;i<END_ANOM_COUNT;i++)if(Sys256EndlessHasAnomaly((SysEndlessAnomaly)i))flags|=1u<<i;
    if(!flags)return 95;
    printf("EXPEDITION-F6 %u %u %08x/%08x/%08x anomalies=%x\n",g_c256.runUidLo,deep+1,d.mapDigest,d.propsDigest,d.interactDigest,flags);
    return 0;
}
int main(int argc,char**argv){
    if(argc==3&&!strcmp(argv[1],"--expedition"))return CheckColdExpedition(atoi(argv[2]));
    if(argc==2&&!strcmp(argv[1],"--visibility")){int e=CheckActions();if(!e)e=CheckVisibilityAndOrder();return e?e:TestLayout();}
    if(argc!=6)return 2;
    if(!strcmp(argv[1],"host-save"))return HostSaveRun(atoi(argv[2]),argv[3],argv[4],argv[5]);
    int online=!strcmp(argv[1],"online"),who=atoi(argv[2]),resume=(who==2),second=(who!=0);
    const char*address=argv[3],*exchange=argv[4],*signal=argv[5];
    actorId=who;
    int role=second?2:3,pr=second?2:1,called=0,conf=0,rdy=0,count=0,mad=0,prev=-1;
    int wasVerifying=0;
    int good=0, sawDropped=0, sawAux=0, peerLamp=-1, sawLamp=0; float peerDx=0,peerDy=0; unsigned long long start=GetTickCount64();
    if(online){ NetOnlineInit();if(!NetOnlineConnectDirectory(address))return 3;}
    else { NetLanInit();if(!(resume?NetLanReconnect():NetLanJoin(address,"")))return 3;}
    while(GetTickCount64()-start<32000){
        if(online)NetOnlineTick(.010f);else NetLanTick(.010f);
        int state=online?(int)NetOnlineGetState():(int)NetLanGetPhase();
        if(state!=prev){
            printf("actor=%d state=%d %s\n",who,state,online?NetOnlineStatusText(0):NetLanStatusText(0));fflush(stdout);prev=state;
        }
        if(online&&!called&&state==ONLINE_STATE_READY){
            if(resume)called=NetOnlineReconnect();
            else if(!who)called=NetOnlineCreateRoom("local-audit","",NET_REGION_CN_EAST,getenv("CANITY_QA_ENDLESS")?COOP_MODE_ENDLESS:COOP_MODE_NORMAL,COOP_TIER_2,4,0);
            else { char code[12];FILE*f=fopen(exchange,"r");if(f){if(fscanf(f,"%11s",code)==1&&strlen(code)==6)called=NetOnlineJoinByCode(code,"");fclose(f);}}
        }
        int pid=online?NetOnlineGetLocalPid():NetLanGetLocalPid();
        const NetRosterSync*r=online?&NetOnlineGetRoster()->base:NetLanGetRoster();
        if(state==(online?(int)ONLINE_STATE_VERIFYING:(int)NET_PHASE_VERIFYING))wasVerifying=1;
        if(getenv("CANITY_QA_EXPECT_LAYOUT_REJECT") && ((wasVerifying||drifted) && state==(online?(int)ONLINE_STATE_LOBBY:(int)NET_PHASE_LOBBY))){
            if(pid<0||!r||r->seats[pid].bankGold!=1500)return 67;
            printf("SAFE RETURN pid=%d original bank=%d no entry/no debit\n",pid,r->seats[pid].bankGold);return 0;
        }
        if(!resume&&state==(online?(int)ONLINE_STATE_LOBBY:(int)NET_PHASE_LOBBY)&&pid>=0&&r&&r->configVersion){
            if(online&&!who&&!mad&&NetOnlineGetRoster()->roomCode[0]){
                FILE*f=fopen(exchange,"w");if(f){fprintf(f,"%s\n",NetOnlineGetRoster()->roomCode);fclose(f);mad=1;}
            }
            if(!conf){ if(online){NetOnlineSetLocalRole(role);NetOnlineSetLocalPrincipal(pr);}else{NetLanSetLocalRole(role);NetLanSetLocalPrincipal(pr);}conf=1;}
            if(!rdy&&r->seats[pid].role==role&&r->seats[pid].principalIndex==pr){
                rdy=online?NetOnlineToggleReady():NetLanToggleReady();
            }
            if(online&&!who&&!count&&r->seats[0].ready&&r->seats[1].ready)count=NetOnlineStartCountdown(1);
        }
        if(state==(online?(int)ONLINE_STATE_IN_MATCH:(int)NET_PHASE_IN_MATCH)&&pid>=0){
            const CoopWorldState*w=CoopWorld(); const CoopPlayerState*me=&w->players[pid];
            if (!who && w->tickCount>4 && w->players[1].active && !sawDropped) {
                if(peerLamp<0)peerLamp=w->players[1].flashlightOn;
                else if(!sawLamp && peerLamp!=w->players[1].flashlightOn){sawLamp=1;puts("ACTION confirmed: guest light changed on host");fflush(stdout);}
            }
            if (!who && w->players[1].seat==COOP_SEAT_DISCONNECTED && !sawDropped) {
                sawDropped=1; printf("RESERVED remaining=%.2f life=%d\n",w->players[1].disconnectTimer,w->players[1].life);fflush(stdout);
            }
            if(w->tickCount>4&&w->floor==1&&me->role==role&&me->carryGold==CoopPrincipalForIndex(pr)&&me->bankGold==1500-me->carryGold){
                if(!good){
                    printf("MATCH pid=%d role=%d match=%u tick=%u bank=%d carry=%d\n",pid,me->role,w->matchId,w->tickCount,me->bankGold,me->carryGold);fflush(stdout);
                    peerDx=w->players[1].dirX;peerDy=w->players[1].dirY;
                    if(pid==1){FILE*f=fopen(signal,"w");if(f){fprintf(f,"%u",w->matchId);fclose(f);}}
                }
                good++;
                if(pid==1&&!sawAux&&lightBeasts[0].active&&lightBeasts[1].active&&CollectorActive()&&
                   fabsf(CollectorX()-me->posX)<.2f && w->threatMarkedT[1]==2.5f && w->finalControl==2 &&
                   w->fields[4].ttl==7.25f && smokes[0].active){sawAux=1;puts("AUX rendered actors=3, observed mark + smoke field + final controls verified");fflush(stdout);}
                if(who==1&&droppedAction&&sawAux&&good>=135)return (!getenv("CANITY_QA_CLIENT_TILE_DRIFT")||repaired)?0:65; /* simulate process loss, not Leave */
                if(who==2&&sawAux&&good>=30)return (!getenv("CANITY_QA_CLIENT_TILE_DRIFT")||repaired)?0:66;
                if(!who&&sawLamp&&sawDropped&&w->players[1].seat==COOP_SEAT_CONNECTED&&good>300&&(w->players[1].dirX!=peerDx||w->players[1].dirY!=peerDy))return 0;
            }
        }
        Sleep(10);
    }
    fprintf(stderr,"TIMEOUT state=%d good=%d status=%s\n",prev,good,online?NetOnlineStatusText(0):NetLanStatusText(0));return 1;
}
