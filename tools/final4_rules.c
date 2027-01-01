/* Final 5 harness. Uses only isolated memory, no production profile. */
#define main existing_economy_main
#include "connection_economy_focused.c"
#undef main
#include "../src/network/connection_policy.h"
#include "coop/coop_sim.h"
#include "network/net_interp_opt.h"
int main(void){
    for(int seats=2;seats<=4;seats++){
        CK(CoopSimStartMatch(COOP_MODE_NORMAL,COOP_TIER_2,seats,893));
        CoopWorldState *w=CoopWorld();
        for(int i=1;i<seats;i++){
            CoopPlayerState *p=&w->players[i];
            p->active=1;p->life=COOP_LIFE_ALIVE;p->seat=COOP_SEAT_DISCONNECTED;
            p->disconnectTimer=120;p->bankGold=713;p->carryGold=98;
            p->cabinBoothSlot=i%2;p->hiddenIn=-1;w->emergency.confirmMask|=1u<<i;
        }
        for(int i=0;i<119*COOP_TICK_HZ;i++)CoopTickReservations();
        for(int i=1;i<seats;i++){
            CK(ResumeEligible(&w->players[i])&&w->players[i].disconnectTimer==1.f);
        }
        for(int i=0;i<COOP_TICK_HZ-1;i++)CoopTickReservations();
        CK(ResumeEligible(&w->players[1]));
        CK(CoopTickReservations());
        for(int i=1;i<seats;i++){
            CoopPlayerState *p=&w->players[i];
            CK(!ResumeEligible(p)&&p->seat==COOP_SEAT_MIA&&p->cabinBoothSlot<0);
            CK(!(w->emergency.confirmMask&(1u<<i))&&p->bankGold==713&&p->carryGold==98);
        }
        for(int i=0;i<COOP_TICK_HZ;i++)CoopTickReservations();
        CK(!ResumeEligible(&w->players[1])&&!CoopTickReservations());
        CoopSimShutdown();CoopSessionReset();
    }
    CoopPlayerState player={0};player.active=1;player.region=COOP_REGION_MAZE;
    NetSnapPlayer snap={0};snap.active=1;snap.region=COOP_REGION_AIRLOCK_EAST;snap.airX=.31f;
    NetApplySeatPose(&player,&snap,1);CK(player.airX==snap.airX);
    printf("Final4 boundaries %d/%d\n",run-fail,run);
    return !!fail;
}
