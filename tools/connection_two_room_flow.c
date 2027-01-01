/* Dedicated-side scenario conductor for four ordinary UDP clients.
 * Only positions at verified traversable points, powered-level prerequisite and
 * distant floor selection are staged. No door/device interaction, vote, receipt,
 * floor completion, accepted input or consumed packet is manufactured. */
#include "../src/network/net_online_server.c"
#include "environment_facility_p1.h"
#include "environment_256.h"
#include "airlock.h"
#include "loop_api.h"
#include "world_api.h"
#include <windows.h>
static int flowStage;
static DWORD since;
static char suffixFile[700];
static const char *suffix(const char *f,const char *tag){snprintf(suffixFile,sizeof(suffixFile),"%s.%s",f,tag);return suffixFile;}
static int exists(const char *f,const char *tag){return GetFileAttributesA(suffix(f,tag))!=INVALID_FILE_ATTRIBUTES;}
static void step(const char *f,int stage){
    FILE *o=fopen(suffix(f,"stage"),"wb");if(!o)exit(15);
    fprintf(o,"%d",stage);fclose(o);flowStage=stage;since=GetTickCount();
    fprintf(stderr,"fixture stage %d\n",stage);fflush(stderr);
}
static void nearCabin(OnlineDedicatedRoom *r) {
    for(int i=0;i<COOP_MAX_PLAYERS;i++){
        CoopPlayerState *p=&r->world.players[i];if(!p->active)continue;
        p->region=COOP_REGION_AIRLOCK_EAST;p->airX=2.8f;p->airY=2.5f+(float)i*.2f;
        p->dirX=1;p->dirY=0;p->prevButtons=0;
    }
}
static int placeAtMazeDoor(OnlineDedicatedRoom *r){
    if(!PinRoom(r,0))return 0;
    AirDoor d;int ok=AirGetDoor(0,&d);
    for(int i=0;ok&&i<COOP_MAX_PLAYERS;i++) {
        CoopPlayerState *p=&r->world.players[i];if(!p->active)continue;
        p->region=COOP_REGION_MAZE;p->posX=d.x-.26f*d.nx;p->posY=d.y-.26f*d.ny;
        p->dirX=(float)d.nx;p->dirY=(float)d.ny;p->prevButtons=0;
    }
    UnpinRoom(r);return ok;
}
static int placeAtConsole(OnlineDedicatedRoom *r){
    if(!PinRoom(r,0))return 0;
    float x,y;int found=0;
    if(EnvP5F8ControlPoint(F8_CTRL_POWER,&x,&y)){
        for(int distance=1;!found&&distance<=9;distance++){
            for(int angle=0;!found&&angle<32;angle++){
                float a=angle*6.28318530718f/32.f,dx=cosf(a),dy=sinf(a);
                float px=x-(.4f+.2f*distance)*dx,py=y-(.4f+.2f*distance)*dy;
                if(Blocked(px,py)||!HasLOS(px,py,x,y))continue;
                CoopPlayerState *p=&r->world.players[0];p->region=COOP_REGION_MAZE;
                p->posX=px;p->posY=py;p->dirX=dx;p->dirY=dy;p->prevButtons=0;found=1;
            }
        }
    }
    UnpinRoom(r);return found;
}
static int picked(OnlineDedicatedRoom *r){
    if(!PinRoom(r,0))return 0;
    int c=Env256F8UsedController();
    UnpinRoom(r);return c!=F8_CTRL_NONE;
}
void AuditServerFlow(const char *f){
    if(!exists(f,"start")||flowStage==99)return;
    OnlineDedicatedRoom *a=NULL,*b=NULL;
    for(int i=0;i<NET_ONLINE_MAX_INSTANCES;i++){
        if(!g_srv.rooms[i].active)continue;
        if(!strcmp(g_srv.rooms[i].roomName,"A0"))a=&g_srv.rooms[i];
        if(!strcmp(g_srv.rooms[i].roomName,"B0"))b=&g_srv.rooms[i];
    }
    if(!a||!b)exit(16);
    if(flowStage && GetTickCount()-since>15500u){
        fprintf(stderr,"FAIL stage %d A/B phase=%d/%d floor=%d/%d cabin=%d/%d locks=%.2f/%.2f floorPhase=%d/%d inputs=%u/%u\n",
         flowStage,a->phase,b->phase,a->world.floor,b->world.floor,a->world.players[0].region,b->world.players[0].region,
         a->world.doorTempLockT,b->world.doorTempLockT,a->world.floorPhase,b->world.floorPhase,a->peers[0].latestInput.buttons,b->peers[0].latestInput.buttons);
        exit(17);
    }
    switch(flowStage){
    case 0:
        nearCabin(a);nearCabin(b);step(f,1);break;
    case 1:
        if(a->world.players[0].airX>3.15f&&b->world.players[0].airX>3.15f){step(f,2);}break;
    case 2:
        if(a->world.doorTempLockT>1.f&&b->world.doorTempLockT==0.f&&exists(f,"A-lock")&&exists(f,"B-clear")){step(f,3);}break;
    case 3:
        if(b->world.doorTempLockT>1.f&&a->world.doorTempLockT>0&&exists(f,"B-lock")){
            /* Production floor-advance messages use a fresh generated floor, not a client-only edit. */
            RoomBeginFloorSync(a,8,1309,1,NetNowMs());UnpinRoom(a);
            RoomBeginFloorSync(b,5,4335,1,NetNowMs());UnpinRoom(b);
            a->world.sharedBreakerOpen=1;b->world.sharedBreakerOpen=1;step(f,4);
        }break;
    case 4:
        if(exists(f,"A0-depth")&&exists(f,"A1-depth")&&exists(f,"B0-depth")&&exists(f,"B1-depth")){
            if(!placeAtConsole(a)){exit(18);}step(f,5);
        }break;
    case 5:
        if(picked(a)){
            if(!placeAtMazeDoor(a)||!placeAtMazeDoor(b))exit(19);
            step(f,6);
        }break;
    case 6:
        if(a->world.players[0].region==COOP_REGION_AIRLOCK_EAST&&a->world.players[1].region==COOP_REGION_AIRLOCK_EAST&&
           b->world.players[0].region==COOP_REGION_AIRLOCK_EAST&&b->world.players[1].region==COOP_REGION_AIRLOCK_EAST&&
           a->world.players[0].airX>1.8f&&b->world.players[0].airX>1.8f){step(f,7);}
        break;
    case 7:
        if(!a->phase && b->world.floorPhase==COOP_TRANS_ENDLESS_NODE && exists(f,"A0-finish")&&exists(f,"A1-finish")&&exists(f,"B-node")){
            step(f,8);
        }break;
    case 8:
        if(b->world.floor==6 && b->world.players[0].seat==COOP_SEAT_EXTRACTED&&b->world.players[1].seat==COOP_SEAT_CONNECTED&&exists(f,"B-next")&&exists(f,"B-observing")){
            step(f,9);
        }break;
    case 9:
        if(exists(f,"B-left")&&b->world.floor==6&&b->phase==2 &&
           b->world.players[0].seat==COOP_SEAT_EXTRACTED && !RoomPeerListening(b,0,NetNowMs()) &&
           b->world.players[1].seat==COOP_SEAT_CONNECTED){
            FILE *o=fopen(suffix(f,"play"),"wb");if(!o)exit(21);
            fputs("ordinary UDP moves in two rooms; A lock isolated + B independent lock; F8 real console+portal+seal settles Normal; F5 two votes extract/continue -> F6",o);
            fclose(o);step(f,99);
        }break;
    }
}
