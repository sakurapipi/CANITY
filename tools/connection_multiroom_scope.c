/* White-box room setup; movement, floor generation, matching floor hashes,
 * room scheduling and collision use production code. No socket is opened. */
#include "../src/network/net_online_server.c"
#include "game.h"
#include "entity.h"
#include "airlock.h"

extern void CollectorDebugPlace(float x,float y,int bounty,float flee);
extern float CollectorX(void);
#include "loop_api.h"
#include "suspicion.h"
#include "tactical_tools.h"
#include <stdio.h>
static int cases,failed;
#define CHECK(label,expr) do{int pass=!!(expr);printf("%s %s\n",pass?"PASS":"FAIL",label);cases++;failed+=!pass;}while(0)
static void enter(OnlineDedicatedRoom *r){
#ifdef MULTIROOM_CANDIDATE
    if(!PinRoom(r,0)){fprintf(stderr,"cannot pin room\n");exit(8);}
#else
    (void)r;
#endif
}
static void leave(OnlineDedicatedRoom *r){
#ifdef MULTIROOM_CANDIDATE
    UnpinRoom(r);
#else
    (void)r;
#endif
}
static void boot(OnlineDedicatedRoom *r,int tag,unsigned sd){
    r->active=1;r->roomId=(uint32_t)tag;r->matchId=(uint32_t)(90100+tag);
    CoopSessionCreate(COOP_MODE_NORMAL,COOP_TIER_1,2,sd);
    for(int i=0;i<2;i++){
        CoopSessionJoinSeat(i,i?"Guest":"Host",i,0);r->peers[i].occupied=1;
        r->peers[i].lastRecvMs=NetNowMs();r->peers[i].lastInputMs=NetNowMs();
    }
    CoopWorld()->active=1;r->world=*CoopWorld();
    RoomBeginFloorSync(r,1,sd,1,NetNowMs());leave(r);
    /* This isolated physics fixture explicitly stages both seats post-verification.
     * Independent normal UDP clients in --four-clients perform the real handshake. */
    for(int i=0;i<2;i++){r->peers[i].awaitingResumeMap=0;r->peers[i].mapVerified=r->peers[i].mapVerifyOk=1;}
}
static int same(OnlineDedicatedRoom *r){
    NetFloorDigest actual;enter(r);NetComputeCurrentFloorDigest(&actual);leave(r);
    return NetFloorDigestEqual(&actual,&r->pendingFloorSync.digest);
}
static unsigned char clearA[MAP_HEIGHT][MAP_WIDTH];
static void mark(OnlineDedicatedRoom *r,int x,int y,int wall,int tag){
    enter(r);
    worldMap[y][x+1]=wall;
    SuspicionReset();SuspicionAdd((float)tag,8,2,.1f,3,1);
    smokes[0].active=1;smokes[0].x=tag;smokes[0].life=2.1f;
    glues[0].active=1;glues[0].x=tag;glues[0].life=3.1f;
    thrown[0].active=1;thrown[0].x=tag;thrown[0].life=2.8f;
    monHunters[1].x=(float)tag;monHunters[1].active=0;
    CollectorDebugPlace((float)tag,8,0,4);grid257.start=tag;
    leave(r);
    CoopPlayerState *p=&r->world.players[0];p->posX=x+.5f;p->posY=y+.5f;
    p->dirX=1;p->dirY=0;p->region=COOP_REGION_MAZE;p->hiddenIn=-1;p->cabinBoothSlot=-1;
    r->peers[0].latestInput.moveForward=1;
}
int main(void){
    OnlineDedicatedRoom *a=&g_srv.rooms[0],*b=&g_srv.rooms[1];
    g_srv.running=1;worldMap[0][0]=79;
    boot(a,1001,17391u);boot(b,1002,40961u);
    CHECK("A and B have independently generated maps",a->pendingFloorSync.digest.mapDigest!=b->pendingFloorSync.digest.mapDigest);
    CHECK("A retains its actual map, props AND interactable floor hashes after B generation",same(a));
    CHECK("B retains its actual map, props AND interactable floor hashes",same(b));
    CHECK("outer process scene untouched after room generation",worldMap[0][0]==79);
    int x0=-1,y0=-1;
    enter(a);for(int y=3;y<MAP_HEIGHT-3;y++)for(int x=3;x<MAP_WIDTH-3;x++)clearA[y][x]=(unsigned char)(!Blocked(x+.5f,y+.5f)&&!Blocked(x+1.5f,y+.5f));leave(a);
    enter(b);for(int y=3;y<MAP_HEIGHT-3&&x0<0;y++)for(int x=3;x<MAP_WIDTH-3;x++)if(clearA[y][x]&&!Blocked(x+.5f,y+.5f)&&!Blocked(x+1.5f,y+.5f)){x0=x;y0=y;break;}leave(b);
    CHECK("both maps share a legal two-cell movement fixture",x0>=0);
    if(x0<0)return 7;
    mark(a,x0,y0,1,17);mark(b,x0,y0,0,26);
    enter(a);CHECK("A wall collision retained",Blocked(x0+1.5f,y0+.5f));
    CHECK("A retains its smoke, glue and thrown pools",smokes[0].x==17&&glues[0].x==17&&thrown[0].x==17);
    CHECK("A hearing emitter is not overwritten by B",susp[0].x==17);
    CHECK("A retains its own Collector, hearing monster and circuit state",CollectorX()==17&&monHunters[1].x==17&&grid257.start==17);leave(a);
    enter(b);CHECK("B passage remains open",!Blocked(x0+1.5f,y0+.5f));
    CHECK("B retains its smoke, glue and thrown pools",smokes[0].x==26&&glues[0].x==26&&thrown[0].x==26);
    CHECK("B hearing emitter is not overwritten by A",susp[0].x==26);
    CHECK("B retains its own Collector, hearing monster and circuit state",CollectorX()==26&&monHunters[1].x==26&&grid257.start==26);leave(b);
    unsigned ticks=a->world.tickCount;
    for(int i=0;i<75;i++){a->peers[0].lastInputMs=b->peers[0].lastInputMs=NetNowMs();OnlineServerTick(COOP_TICK_DT);}
    printf("2 room ticks=%u x_start=%.2f A=%.2f B=%.2f\n",a->world.tickCount-ticks,x0+.5f,a->world.players[0].posX,b->world.players[0].posX);
    CHECK("both rooms step the real 120Hz server simulation",a->world.tickCount>=ticks+70&&b->world.tickCount>=70);
    CHECK("same input hits A wall and moves into B next cell via production physics",a->world.players[0].posX<x0+1.f&&b->world.players[0].posX>x0+1.f);
    NetFloorDigest bBefore,bAfter;enter(b);NetComputeCurrentFloorDigest(&bBefore);leave(b);
    RoomBeginFloorSync(a,2,7333,1,NetNowMs());leave(a);
    CHECK("A can advance alone to F2 and retains new map",a->world.floor==2&&b->world.floor==1&&same(a));
    enter(b);NetComputeCurrentFloorDigest(&bAfter);leave(b);
    CHECK("B original geometry, props and interactables unchanged after A advances",NetFloorDigestEqual(&bBefore,&bAfter));
    CHECK("outer process scene untouched after interleaved ticks and transition",worldMap[0][0]==79);
    /* The normal empty-room grace/reaper must release only A's image. */
    for(int i=0;i<COOP_MAX_PLAYERS;i++)a->peers[i].occupied=0;
    a->emptyTimer=ONLINE_EMPTY_REAP_S-.001f;OnlineServerTick(COOP_TICK_DT);
    CHECK("reaping A leaves the B match active",!a->active&&b->active&&b->world.floor==1);
    enter(b);NetComputeCurrentFloorDigest(&bAfter);leave(b);
    CHECK("B map survives A reap",NetFloorDigestEqual(&bBefore,&bAfter));
    /* Reuse the same pool slot after its actual production reap. */
    boot(a,1003,47111u);
    enter(a);int reset=smokes[0].x!=17&&thrown[0].x!=17;leave(a);
    CHECK("new session reusing A slot cannot inherit A smoke or thrown items",reset);
    enter(b);NetComputeCurrentFloorDigest(&bAfter);leave(b);
    CHECK("B remains unchanged after an independent session starts in A slot",NetFloorDigestEqual(&bBefore,&bAfter));
#ifdef MULTIROOM_CANDIDATE
    printf("room_image_bytes=%llu\n",(unsigned long long)RoomImageSize());
#endif
    OnlineServerShutdown();printf("RESULT %d/%d\n",cases-failed,cases);return failed?1:0;
}
