/* Targeted arrangement only: normal authority handles all input, sale, bag pickup,
 * clocks, inventory, networking and saves. There is no production test backdoor. */
#include "coop/coop_sim.h"
#include "coop/coop_session.h"
#include "coop/coop_closure.h"
#include "station_geometry_p6.h"
#include <stdio.h>
void __real_CoopSimStep(const CoopInputFrame f[COOP_MAX_PLAYERS],float dt);
void __wrap_CoopSimStep(const CoopInputFrame f[COOP_MAX_PLAYERS],float dt){
    static int started,bagged,timed;static unsigned boughtAt,transferAt;
    CoopWorldState*w=CoopWorld();
    if(w->active&&w->players[0].active&&w->players[1].active){
        if(!started){
            for(int i=0;i<2;i++){
                CoopPlayerState*p=&w->players[i];p->region=COOP_REGION_AIRLOCK_EAST;
                p->airX=StationTrayX(0);p->airY=2.75f;p->dirX=0;p->dirY=1;p->planeX=-.66f;p->planeY=0;
                p->shopStockSeed=0;p->items[0]=i?2:7;p->items[2]=0;
            }
            w->doorSealed=1;w->doorOpen=0;started=1;
        }
        if(w->players[1].items[2]==4&&!transferAt)transferAt=w->tickCount;
        if(transferAt&&w->tickCount-transferAt>110){w->players[0].region=COOP_REGION_MAZE;w->doorSealed=1;w->doorOpen=0;}
        /* After finishing authoritative transactions, introduce a short owner-only field
           effect to verify remote projection/countdown, not encounter spawning. */
        if(!timed&&transferAt&&w->tickCount-transferAt>110){timed=1;w->special.webRemain[1]=.8f;w->special.slow[1]=2.0f;}
        if(!boughtAt&&(w->stockSold[1]&1))boughtAt=w->tickCount;
        if(boughtAt&&!bagged&&w->tickCount-boughtAt>100){
            CoopPlayerState*dead=&w->players[2];CoopPlayerState old=*dead;
            *dead=(CoopPlayerState){.active=1,.life=COOP_LIFE_DEAD,.region=COOP_REGION_AIRLOCK_EAST,
                .airX=StationTrayX(0),.airY=3.1f};dead->items[2]=4;
            CoopDropDeadPlayersItems();*dead=old;bagged=1;
            printf("FIXTURE spawned physical 4-smoke satchel after purchase tick=%u\n",w->tickCount);fflush(stdout);
        }
    }
    __real_CoopSimStep(f,dt);
}
