/* Optional synthetic actor fixture entered only by the targeted test runner.
 * This wrapper injects presentation positions, not a natural AI encounter. */
#include "network/net_visible_actors.h"
#include "entity.h"
#include "state.h"
#include <stdlib.h>
size_t __real_NetWriteVisibleActors(uint8_t*,size_t,const CoopWorldState*,int);
size_t __wrap_NetWriteVisibleActors(uint8_t*b,size_t n,const CoopWorldState*w,int pid){
    if (!getenv("CANITY_QA_ACTOR_POSE") || pid!=1) return __real_NetWriteVisibleActors(b,n,w,pid);
    Monster old[LIGHTBEAST_MAX];
    int active=CollectorActive();float cx=CollectorX(),cy=CollectorY();
    for (int i=0;i<LIGHTBEAST_MAX;i++){
        old[i]=lightBeasts[i];lightBeasts[i].active=1;
        lightBeasts[i].x=w->players[pid].posX;lightBeasts[i].y=w->players[pid].posY;
    }
    CollectorSetRemotePose(1,w->players[pid].posX,w->players[pid].posY);
    CoopWorldState sample=*w; /* fixed observer-visible state only, never change authority */
    sample.threatMarkedT[1]=2.5f;sample.finalControl=2;
    sample.fields[4]=(CoopField){0,COOP_REGION_MAZE,w->players[pid].posX,w->players[pid].posY,7.25f};
    size_t out=__real_NetWriteVisibleActors(b,n,&sample,pid);
    for(int i=0;i<LIGHTBEAST_MAX;i++)lightBeasts[i]=old[i];
    CollectorSetRemotePose(active,cx,cy);return out;
}
