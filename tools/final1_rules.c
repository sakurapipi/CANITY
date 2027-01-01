#define main existing_economy_main
#include "connection_economy_focused.c"
#undef main
#include "../src/network/connection_policy.h"
#include "config_256.h"
#include "wallet.h"
int main(void){
    CoopPlayerState a={0};a.active=1;a.seat=COOP_SEAT_DISCONNECTED;
    a.disconnectTimer=1;CK(ResumeEligible(&a));
    a.disconnectTimer=0;CK(!ResumeEligible(&a));
    a.seat=COOP_SEAT_MIA;CK(!ResumeEligible(&a));
    a.seat=COOP_SEAT_CONNECTED;a.life=COOP_LIFE_DEAD;CK(ResumeEligible(&a));
    CK(CanJoinLobby(0)&&!CanJoinLobby(1)&&!CanJoinLobby(2));
    CK(OwnsActiveRoom(1,11,11)&&!OwnsActiveRoom(0,11,11)&&!OwnsActiveRoom(1,11,12));
    Config256SetSeedOverride(1,77);carryGold=56;carryAtRunStart=45;runInProgress=0;
    CK(CoopSimStartMatch(COOP_MODE_NORMAL,COOP_TIER_2,2,893));
    CoopWorldState*w=CoopWorld(); CoopPlayerState*p=&w->players[0];
    int id=-1;
    for(int i=0;i<containerCount;i++)if(containers[i].active&&containers[i].content==1){id=i;break;}
    CK(id>=0);
    if(id>=0){
        Container*c=&containers[id];const SpatialAnchor*a=SpatialAnchorFind(ANCHOR_CONTAINER,id);
        float x=c->x-.4f,y=c->y;
        if(a && a->recess){x=a->approachX;y=a->approachY;}
        float dx=c->x-x,dy=c->y-y,d=hypotf(dx,dy);if(d<.001f){x-=.1f;dx=.1f;d=.1f;}
        c->locked=0;c->lockCode=CABINET_UPPER_ONLY;c->content=6;
        int before=p->items[2];
        p->posX=x;p->posY=y;p->dirX=dx/d;p->dirY=dy/d;
        for(int i=0;i<110 && !c->searched;i++)interact(0);
        CK(c->searched && p->items[2]==before+1);
        interact(0); CK(p->items[2]==before+1);
    }
    p->life=COOP_LIFE_DOWNED;p->bleedoutTimer=.1f;p->flashlightOn=0;
    p->draggedByPid=1;w->players[1].dragTargetId=0;
    inputs[0].buttons=COOP_BTN_FLASH;
    CoopSimStep(inputs,COOP_TICK_DT);CK(!p->flashlightOn);
    for(int i=0;i<24;i++)CoopSimStep(inputs,COOP_TICK_DT);
    CK(p->life==COOP_LIFE_DEAD && p->draggedByPid==-1 && w->players[1].dragTargetId==-1);
    CoopSimShutdown();CoopSessionReset();
    unsigned seed=0;CK(Config256GetSeedOverride(&seed) && seed==77);
    CK(carryGold==56 && carryAtRunStart==45 && !runInProgress);
    printf("final1 %d/%d\n",run-fail,run);
    return !!fail;
}
