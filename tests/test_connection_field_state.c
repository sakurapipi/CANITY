/* WCG66 targeted integration: actual LAN snapshot producers and client dispatch over two
 * loopback sockets. Synthetic colocated station participants, no GUI input or profile. */
#include "../src/network/net_session_lan.c"
#include "game.h"
#include "coop/coop_closure.h"
#include "station_geometry_p6.h"
#include <assert.h>
#include <windows.h>
static NetUdpSocket tx,rx;
static NetEndpoint epHost,epClient;
static CoopWorldState server,client;
static unsigned wirePackets;
static void roundtrip(void){
    CoopWorldState*w=CoopWorld();*w=server;g_lan.gameSock=tx;g_lan.localPid=0;g_lan.peers[1].occupied=1;
    g_lan.peers[1].ep=epClient;g_lan.snapSeq|=1u;HostSendSnapshot();
    *w=client;g_lan.gameSock=rx;g_lan.localPid=1;g_lan.hostEp=epHost;
    g_lan.phase=NET_PHASE_IN_MATCH;int fields=0,bases=0;
    for(int i=0;i<1000&&(!fields||!bases);i++){
        uint8_t pkt[NET_MAX_PACKET_SIZE];NetEndpoint from;NetPacketHeader h;int n=NetSocketRecv(&rx,pkt,sizeof pkt,&from);
        if(n<=0){Sleep(1);continue;}assert(NetDecodeHeader(pkt,(size_t)n,&h));
        assert(NetEndpointEqual(&from,&epHost));++wirePackets;
        if(h.type!=NET_MSG_FIELD_STATE&&h.type!=NET_MSG_WORLD_SNAPSHOT)continue;
        if(h.type==NET_MSG_FIELD_STATE)fields++;else bases++;
        ClientHandlePacket(&from,&h,pkt+NET_HEADER_SIZE,h.payloadLen,NetNowMs());
    }
    assert(fields&&bases);client=*w;
}
void __wrap_PlatShowCursor(int v){(void)v;}
void __wrap_PlatSetCapture(int v){(void)v;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
int __wrap_PlatFocused(void){return 0;}
int main(void){
    assert(getenv("CANITY_DATA_DIR")&&NetTransportInit());
    assert(NetSocketOpen(&tx,0,0,0)&&NetSocketOpen(&rx,0,0,0));
    epHost=(NetEndpoint){0x7f000001u,tx.boundPort};epClient=(NetEndpoint){0x7f000001u,rx.boundPort};
    memset(&server,0,sizeof server);server.active=1;server.playerCount=2;server.tickCount=100;server.floor=2;server.matchId=132;
    server.doorSealed=1;server.localView.spectatePlayerId=-1;
    for(int i=0;i<MAX_CONTAINERS;i++)server.crateClaims[i].claimedByPid=-1;
    for(int i=0;i<2;i++){CoopPlayerState*p=&server.players[i];p->active=1;p->seat=COOP_SEAT_CONNECTED;p->life=COOP_LIFE_ALIVE;
        p->hiddenIn=p->cabinBoothSlot=p->dragTargetId=p->revivingTargetPid=-1;
        p->batteryMax=100;p->region=COOP_REGION_AIRLOCK_EAST;p->airX=StationTrayX(0);p->airY=2.75f;p->dirY=1.;p->planeX=-.66f;}
    server.players[0].items[0]=77;server.players[1].items[0]=2;server.players[1].carryGold=100;
    client=server;client.players[0].items[0]=1234;client.localView.localPlayerId=1;
    CoopWorldState*w=CoopWorld();*w=server;char hint[96]={0};
    assert(CoopInteractPrompt(1,1,hint,sizeof hint)&&strstr(hint,"Flare")&&strstr(hint,"18G"));
    assert(CoopTryWorldInteract(1,1)&&w->players[1].carryGold==82&&w->players[1].items[0]==3);
    w->crateClaims[3]=(CoopCrateClaim){0,6,0};w->drawers[3].upperTaken=1;w->unlockedMask=8;
    w->relayMask=5;w->cartSlots[0]=(CoopCartSlotState){1,1,1,0};
    w->gearRank[1]=2;w->players[1].batteryMax=110;
    w->special.webRemain[1]=3.5f;w->special.slow[1]=1.5f;
    client.special.webRemain[0]=.75f; /* sentinel: remote data cannot touch a separate seat */
    server=*w;roundtrip();
    assert(w->special.webRemain[1]==3.5f&&w->special.slow[1]==1.5f&&w->special.webRemain[0]==.75f);
    assert(CoopLocalMotionHint(1,hint,sizeof hint)&&strstr(hint,"tap E"));
    assert(CoopLocalMotionHint(0,hint,sizeof hint)&&!strstr(hint,"tap E"));
    CoopInputFrame step={.moveForward=1,.buttons=COOP_BTN_INTERACT|COOP_BTN_SPRINT,.selectedItem=-1};
    CoopPlayerState *self=&w->players[1];self->stamina=100;
    const float y=self->airY;CoopSimPredictLocal(1,&step,.01f);
    assert(self->airY==y&&!self->sprinting&&w->special.webRemain[1]==3.5f);
    step.buttons=0;w->special.webRemain[1]=0;assert(CoopLocalMotionHint(1,hint,sizeof hint)&&strstr(hint,"Slowed"));
    CoopSimPredictLocal(1,&step,.01f);float slowed=self->airY-y;self->airY=y;
    w->special.slow[1]=0;CoopSimPredictLocal(1,&step,.01f);
    float ratio=slowed/(self->airY-y);assert(self->airY>y&&fabsf(ratio-.70f)<.002f);
    *w=client;
    assert(w->players[1].items[0]==3&&flares==3&&carryGold==82&&w->players[0].items[0]==1234);
    assert(CoopInteractPrompt(1,1,hint,sizeof hint)&&!strcmp(hint,"Sold out"));
    assert(CoopInteractPrompt(1,0,hint,sizeof hint)&&strcmp(hint,"Sold out")!=0);
    assert(w->gearRank[1]==2&&w->players[1].batteryMax==110&&w->relayMask==5&&w->drawers[3].upperTaken);
    assert(w->crateClaims[3].claimedByPid==0&&w->unlockedMask==8&&w->cartSlots[0].cargoLoaded);
    uint8_t old[1400],fresh[1400];size_t on=NetWriteFieldState(old,sizeof old,&server,server.matchId,1);
    *w=server;w->tickCount++;w->players[0].life=COOP_LIFE_DEAD;
    w->players[0].items[0]=0;w->players[0].items[2]=4;
    CoopDropDeadPlayersItems();assert(w->bags[0].active&&w->bags[0].items[2]==4);
    w->bags[1]=(CoopDroppedBag){.active=1,.region=COOP_REGION_MAZE,.x=9,.y=9,.items={32}};
    w->players[0].life=COOP_LIFE_ALIVE;server=*w;
    roundtrip();assert(w->bags[0].active&&!w->bags[0].items[2]&&!w->bags[1].active);
    assert(CoopInteractPrompt(1,1,hint,sizeof hint)&&strstr(hint,"Recover dropped gear"));
    *w=server;w->tickCount++;assert(CoopTryWorldInteract(1,1));
    assert(!w->bags[0].active&&w->players[1].items[2]==4);server=*w;
    roundtrip();assert(!w->bags[0].active&&smokeBombs==4&&flares==3&&carryGold==82);
    assert(!NetReceiveFieldState(old,on,1,&g_lan.fieldCursor));
    server.tickCount++;server.players[1].items[2]=9;
    size_t fn=NetWriteFieldState(fresh,sizeof fresh,&server,server.matchId,1);
    assert(fn>0&&!NetReceiveFieldState(fresh,fn-1,1,&g_lan.fieldCursor));
    assert(!NetReceiveFieldState(fresh,fn,0,&g_lan.fieldCursor)&&smokeBombs==4);
    w->floor++;assert(!NetReceiveFieldState(fresh,fn,1,&g_lan.fieldCursor));w->floor--;
    w->matchId++;assert(!NetReceiveFieldState(fresh,fn,1,&g_lan.fieldCursor));w->matchId--;
    assert(NetReceiveFieldState(fresh,fn,1,&g_lan.fieldCursor)&&smokeBombs==9);
    server.tickCount++;server.special.webRemain[1]=5.25f;
    fn=NetWriteFieldState(fresh,sizeof fresh,&server,server.matchId,1);
    assert(!NetReceiveFieldState(fresh,fn,1,&g_lan.fieldCursor)&&w->special.webRemain[1]==3.5f);
    server.special.webRemain[1]=server.special.slow[1]=0;
    size_t noStatus=NetWriteFieldState(fresh,sizeof fresh,&server,server.matchId,1);
    assert(noStatus+9==fn&&NetReceiveFieldState(fresh,noStatus,1,&g_lan.fieldCursor));
    assert(!w->special.webRemain[1]&&!w->special.slow[1]&&w->special.webRemain[0]==.75f);
    printf("private status: tap E does not mutate prediction; web movement 0 and no sprint; slow/normal %.3f; Chinese/English; stale, malformed and absent tail; ",ratio);
    NetSocketClose(&tx);NetSocketClose(&rx);NetTransportShutdown();
    printf("PASS real loopback LAN host/client dispatch %u datagrams; actual tray buys 18G, owner HUD 100->82 / 2->3, SOLD bilingual; physical 4 smoke transferred and bag removed; other inventory + hidden contents private; claim/relay/cart/gear; floor, match, wrong owner, stale + truncated rejected\n",wirePackets);
    return 0;
}
