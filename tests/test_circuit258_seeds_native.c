/* Real native generation. Check passable mouths and physical branch colors
   edge-by-edge; metrics are tile distances, not estimates of human difficulty. */
#include "airlock.h"
#include "common.h"
#include "world_api.h"
#include "player_api.h"
#include "loop_api.h"
#include "loop_private.h"
#include "config_256.h"
#include "environment_256.h"
#include "state.h"
#include "save.h"
#include "system_256.h"
#include "spatial_anchor.h"
#include "vertical258.h"
#include <stdio.h>
#include <stdlib.h>

enum { NC=MAP_WIDTH*MAP_HEIGHT };
static const int dx[]={1,0,-1,0},dy[]={0,1,0,-1};
static unsigned seed;
static int leastGraph=NC,leastLeg=NC,leastUnique=NC,maps;
static float leastGap=100.f;
static void require(int ok,const char *what){
    if(!ok){fprintf(stderr,"FAIL %s seed=%u level=%d span=%d\n",what,seed,currentLevel,air.span);exit(1);}
}
int __wrap_PlatFocused(void){return 1;}
static int at(float x,float y){return (int)y*MAP_WIDTH+(int)x;}
static int front(Relay257 p){return at(p.x,p.y)+(p.recess?dy[p.face]*MAP_WIDTH+dx[p.face]:0);}
static int next(int i,int k){
    int x=i%MAP_WIDTH+dx[k],y=i/MAP_WIDTH+dy[k];
    return (unsigned)x<MAP_WIDTH && (unsigned)y<MAP_HEIGHT?y*MAP_WIDTH+x:-1;
}
static void dist(int start,int id,int d[NC]){
    int q[NC],r=0,w=0;
    for(int i=0;i<NC;i++)d[i]=-1;
    q[w++]=start; d[start]=0;
    while(r<w){
        int i=q[r++];
        for(int k=0;k<4;k++){
            int j=next(i,k); if(j<0 || d[j]>=0)continue;
            int x=j%MAP_WIDTH,y=j/MAP_WIDTH;
            if(id<0 && Blocked(x+.5f,y+.5f))continue;
            if(id>=0 && !(CircuitWireMask(i%MAP_WIDTH,i/MAP_WIDTH,k)&(1u<<id)))continue;
            d[j]=d[i]+1;q[w++]=j;
        }
    }
}
static void audit(void){
    int d[NC],route[NC],mouth[3];
    unsigned shape=0;FloorObjective o=CircuitObjective();
    require(o.independent && o.kind==FLOOR_OBJ_CIRCUIT && o.total==3 && o.done==0,"3 real feeders");
    for(int r=0;r<3;r++)mouth[r]=front(grid257.panel[r]);
    dist(grid257.start,-1,d);
    for(int r=0;r<3;r++){
        require(d[mouth[r]]>=3,"unblocked walk to terminal");if(d[mouth[r]]<leastLeg)leastLeg=d[mouth[r]];
        require(CircuitPost(r)>=0,"separate post");
        dist(CircuitPost(r),r,route);
        require(route[mouth[r]]>=10 && route[mouth[r]]<=17,"matching post-to-terminal route length");
        int unique=0,ends=0,edges=0;
        for(int i=0;i<NC;i++){
            int degree=0;
            for(int k=0;k<4;k++){
                unsigned m=CircuitWireMask(i%MAP_WIDTH,i/MAP_WIDTH,k);
                if(!(m&(1u<<r)))continue;
                int j=next(i,k);require(j>=0 && !worldMap[i/MAP_WIDTH][i%MAP_WIDTH] && !worldMap[j/MAP_WIDTH][j%MAP_WIDTH],"wire not in wall");
                require(CircuitWireMask(j%MAP_WIDTH,j/MAP_WIDTH,k^2)==m,"continuous reverse edge");
                require(route[i]>=0,"no loose wire");
                if(k<2){
                    require(m==(1u<<r),"disjoint paths");
                    /* Off the direction chevron and clear of post trim. */
                    require(CircuitDeckInk(i%MAP_WIDTH+.5f+.22f*dx[k],i/MAP_WIDTH+.5f+.22f*dy[k])
                            ==CircuitWireColor(r),"classic/Web ink matches the physical cable");
                    edges++;unique++;
                }
                degree++;
            }
            if(degree==1){ends++;require(i==CircuitPost(r) || i==mouth[r],"no false endpoints");}
            require(degree<=2,"no ambiguous same-color junction");
        }
        require(ends==2 && edges==route[mouth[r]],"one continuous route");
        require(unique>=2,"distinct branch, not the middle of another wire");
        if(unique<leastUnique)leastUnique=unique;
        for(int s=0;s<r;s++){
            float g=sqrtf(Dist2(grid257.panel[r].x,grid257.panel[r].y,grid257.panel[s].x,grid257.panel[s].y));
            if(g<leastGap)leastGap=g;
            require(g>=5.f,"terminals not co-located");
        }
        shape+=1u<<r;
    }
    require(shape==7,"three colors");
    for(int r=0;r<2;r++){
        dist(mouth[r],-1,d);
        for(int s=r+1;s<3;s++){
            if(d[mouth[s]]<leastGraph)leastGraph=d[mouth[s]];
            require(d[mouth[s]]>=5,"different map regions");
        }
    }
    maps++;
}
static unsigned fingerprint(void){
    unsigned h=2166136261u;for(int i=0;i<NC;i++)for(int k=0;k<4;k++)h=(h^CircuitWireMask(i%MAP_WIDTH,i/MAP_WIDTH,k))*16777619u;
    return h;
}
static void oldSave(void){
    Circuit257 old=grid257;
    int n=currentLevel==2?3:4;
    const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_BREAKER,0);
    int k=a?(int)roundf(a->yawDeg/90.f):0;
    old.count=n;old.done=1;old.panel[3]=(Relay257){0};old.panel[n-1]=(Relay257){breaker.x,breaker.y,(k%4+4)%4,a && a->recess};
    CircuitRestore(old);require(grid257.count==n && !CircuitIndependent(),"legacy save size and topology");
    require(!memcmp(old.panel,grid257.panel,sizeof(old.panel)) && CircuitPanelDone(0) && !CircuitPanelReady(0)
            && CircuitPanelReady(1) && !CircuitPanelReady(2),"legacy positions and sequential order");
    require(!CircuitPull(2),"legacy order enforced");
}
int main(void){
    LoadSettings();CanitySetRuleVersion(CANITY_RULES_256_RC1);
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
    Config256SetSeedOverride(1,183);LoopQueueStart(START_NORMAL,0);StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    require(CircuitObjective().kind==FLOOR_OBJ_FUSES,"fuse floor preserved");
    /* A preregistered failure replay can run in isolation before the full
       64-map gate. Default suite and its assertions remain unchanged. */
    int focused=getenv("CANITY_P6_CIRCUIT_FOCUS")!=NULL;
    for(int f=2;f<=(focused?2:6);f+=4){
        currentLevel=f;
        for(unsigned n=0;n<(focused?2u:32u);n++){
            seed=focused?(unsigned[]){0xffffffffu,774553834u}[n]:n<4?(unsigned[]){1,257071,0x7fffffffu,0xffffffffu}[n]:n*2654435761u;
            /* Complete input includes predecessor fixture history (density,
               rotation and inventory budget are deliberately history-aware).
               Capture the real prior runtime journal, not a fabricated seed
               or an already-generated current-floor state. */
            Env256TakeCollapseSnapshot();
            int priorStreak=g_c256.noDirectSupplyStreak;
            air.span=f==2?28:32;breakerOpen=0;Config256SetSeedOverride(1,seed);GenerateLevel();
            audit();Circuit257 layout=grid257;unsigned fp=fingerprint();
            int oldMap[MAP_HEIGHT][MAP_WIDTH];memcpy(oldMap,worldMap,sizeof oldMap);
            int adopted=g_c256.floorSeed256;
            /* Replaying a seeded birth preserves the pre-furniture planning order. */
            Env256RestoreCollapseSnapshot();g_c256.noDirectSupplyStreak=priorStreak;
            air.span=f==2?28:32;breakerOpen=0;Config256SetSeedOverride(1,seed);GenerateLevel();
            require(!memcmp(&layout,&grid257,sizeof(layout)) && fingerprint()==fp,"repeatable seeded layout and wiring");
            if(VHCompactLayout())require(adopted==g_c256.floorSeed256&&!memcmp(oldMap,worldMap,sizeof oldMap),"P6 adopted seed and complete map replay");
            if(focused)printf("Focused F%d requested=%u adopted=%u circuitHash=%u mapReplay=1\n",f,seed,(unsigned)adopted,fp);
            Circuit257 captured=CircuitCapture();require(CircuitSavedPaths(&captured),"packed paths");
            require(CircuitRestore(captured),"independent restore");require(!memcmp(&layout,&grid257,sizeof(layout)) && fingerprint()==fp,"saved geometry/lines");
            oldSave();
        }
    }
    printf("Circuit258 PASS %d native maps: minimum terminal pair %.2f tiles / %d walking, shortest entry leg %d, minimum exclusive colored edges %d\n",
           maps,leastGap,leastGraph,leastLeg,leastUnique);
    return 0;
}
