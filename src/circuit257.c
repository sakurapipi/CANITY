/* Three independent radial feeders on fresh circuit floors. A v2.57 saved
   chain keeps its original topology/order. Cable geometry is derived, not saved. */
#include "vertical258.h"
#include "airlock.h"
#include "common.h"
#include "world_api.h"
#include "player_api.h"
#include "present_api.h"
#include "entity.h"
#include "environment_256.h"
#include "spatial_anchor.h"
#include "predatory_256.h"
#include "tactical_256.h"
#include "lang.h"
#include "audio.h"

enum { CELLS=MAP_WIDTH*MAP_HEIGHT };
static const int dx[]={1,0,-1,0},dy[]={0,1,0,-1};
static int parent[CELLS],steps[CELLS];
static unsigned char cable[CELLS][4];
static unsigned short deck[CELLS];
Circuit257 grid257;

int CircuitPlan(int level){
    if(!air.enabled || level<1 || (!isEndlessRun && level>8))return 0;
    return level%8==2 || level%8==6 ? 3 : 0;
}
/* Slot 3 is unused by a three-feeder grid. Preserve the exact SaveBlob size
   and every older panel coordinate; old 3/4-panel grids have no such tag. */
enum { RADIAL=258 };
int CircuitIndependent(void){return grid257.count==3 && grid257.panel[3].face==RADIAL;}
int CircuitPanelDone(int i){
    if((unsigned)i>=(unsigned)grid257.count)return 0;
    return CircuitIndependent()?!!(grid257.panel[3].recess&(1<<i)):i<grid257.done;
}
int CircuitPanelReady(int i){
    return (unsigned)i<(unsigned)grid257.count && !CircuitPanelDone(i) &&
           (CircuitIndependent() || i==grid257.done);
}
int CircuitPanelIsBreaker(int i){return !CircuitIndependent() && i==grid257.count-1;}
int CircuitNextPanel(void){
    int id=-1;float best=1e20f;
    for(int i=0;i<grid257.count;i++)if(CircuitPanelReady(i)){
        float d=VHTriple()?VHWalkDistance(grid257.panel[i].x,grid257.panel[i].y):
            Dist2(posX,posY,grid257.panel[i].x,grid257.panel[i].y);
        if(d<0)continue;
        if(d<best){best=d;id=i;}
    }
    return id;
}
FloorObjective CircuitObjective(void){
    if(breakerOpen)return (FloorObjective){FLOOR_OBJ_EXIT,1,1,CircuitIndependent()};
    if(grid257.count)return (FloorObjective){FLOOR_OBJ_CIRCUIT,grid257.done,grid257.count,CircuitIndependent()};
    return (FloorObjective){FLOOR_OBJ_FUSES,fusesHeld,fusesNeeded,0};
}
unsigned CircuitWireColor(int i){
    static const unsigned colors[]={0xffb44a,0x60c7f9,0xda91f0};
    return (unsigned)i<3?colors[i]:0xffb44a;
}
static int cell(float x,float y){
    if(!(x>=1 && y>=1 && x<MAP_WIDTH-1 && y<MAP_HEIGHT-1))return -1;
    return (int)y*MAP_WIDTH+(int)x;
}
static int mouth(Relay257 p){
    int i=cell(p.x,p.y);
    return i<0?-1:i+(p.recess?dx[p.face]+MAP_WIDTH*dy[p.face]:0);
}
static void routeFlood(int start,int avoidBlocks,int feeder){
    int queue[CELLS],first=0,last=0;
    memset(parent,-1,sizeof parent);
    if((unsigned)start>=CELLS)return;
    queue[last++]=start;parent[start]=start;steps[start]=0;
    while(first<last){
        int i=queue[first++],x=i%MAP_WIDTH,y=i/MAP_WIDTH;
        for(int k=0;k<4;k++){
            int a=x+dx[k],b=y+dy[k],j=b*MAP_WIDTH+a;
            if((unsigned)a>=MAP_WIDTH || (unsigned)b>=MAP_HEIGHT ||
               parent[j]>=0 || worldMap[b][a] || (avoidBlocks && Blocked(a+.5f,b+.5f)))continue;
            /* Leave the last two edges of each tower spur to its own colour.
               A shortest path to the upper decks can otherwise run directly
               through the first panel. This affects cable routing only. */
            if(feeder>=0){
                int reserved=0;
                for(int r=0;r<3;r++)if(r!=feeder){
                    int tip=mouth(grid257.panel[r]);
                    if(abs(a-tip%MAP_WIDTH)+abs(b-tip/MAP_WIDTH)<=1)reserved=1;
                }
                if(reserved)continue;
            }
            queue[last++]=j;parent[j]=i;steps[j]=steps[i]+1;
        }
    }
}
static void flood(int start,int avoidBlocks){routeFlood(start,avoidBlocks,-1);}
static int wireRoutes(void){
    memset(cable,0,sizeof cable);
    int from=grid257.start;
    for(int n=0;n<grid257.count;n++){
        int target=mouth(grid257.panel[n]);
        if((unsigned)target>=CELLS)return 0;
        if(VHTriple() && CircuitIndependent()){
            routeFlood(from,1,n);
            if(parent[target]<0)routeFlood(from,0,n);
            if(parent[target]<0)flood(from,1);
        }else flood(from,1);
        if(parent[target]<0)flood(from,0);
        if(parent[target]<0)return 0;
        for(int i=target;i!=from;i=parent[i]){
            int j=parent[i],delta=j-i;
            int k=delta==1?0:delta==-1?2:delta==MAP_WIDTH?1:3;
            cable[i][k]|=1u<<n;cable[j][k^2]|=1u<<n;
        }
        if(!CircuitIndependent())from=target;
    }
    if(CircuitIndependent()){
        for(int i=0;i<CELLS;i++){
            unsigned lanes=0;
            for(int k=0;k<4;k++)for(int n=0;n<3;n++)
                if(cable[i][k]&(1<<n))lanes|=1u<<(4*n+k);
            deck[i]=(unsigned short)lanes;
        }
    }
    return 1;
}
/* Classic/Web raycaster samples the same half-edges as the mesh renderer.
   Cells off the route exit immediately; no per-frame geometry generation. */
unsigned CircuitDeckInk(float x,float y){
    if(x<0 || y<0 || x>=MAP_WIDTH || y>=MAP_HEIGHT)return 0;
    int ix=(int)x,iy=(int)y,mask=deck[iy*MAP_WIDTH+ix];
    if(!mask)return 0;
    for(int i=0;i<3;i++,mask>>=4){
        int arms=mask&15;if(!arms)continue;
        float c=.5f+(i-1)*.065f,ox=x-ix-c,oy=y-iy-c;
        if(((arms&(ox>=0?1:4)) && fabsf(oy)<.018f) ||
           ((arms&(oy>=0?2:8)) && fabsf(ox)<.018f))
            return CircuitPanelDone(i)?0x549b82:CircuitWireColor(i);
    }
    return 0;
}
static int clearOfDevices(float x,float y,int placed){
    if(Dist2(x,y,breaker.x,breaker.y)<9 || Dist2(x,y,exitX,exitY)<4)return 0;
    for(int i=0;i<Env256WorldObjectCount();i++){
        const EnvWorldObject *o=Env256WorldObjectAt(i);
        if(o && o->active && Dist2(x,y,o->x,o->y)<1.7f)return 0;
    }
    for(int i=0;i<placed;i++)if(Dist2(x,y,grid257.panel[i].x,grid257.panel[i].y)<12)return 0;
    return 1;
}
/* Max-min sampling against *all* prior terminals and the entry trunk.
   The shortest walking distance prevents choosing adjacent bends in one
   corridor. Euclidean distance also separates rooms across thin walls. */
static int sharedDepth(int a,int b,const int *up,const int *depth){
    while(depth[a]>depth[b])a=up[a];
    while(depth[b]>depth[a])b=up[b];
    while(a!=b){a=up[a];b=up[b];}
    return depth[a];
}
static int place(int n){
    int sep[CELLS],up[CELLS],depth[CELLS],tip[3],own[3],start=grid257.start;
    flood(start,1);
    memcpy(up,parent,sizeof up);memcpy(depth,steps,sizeof depth);
    for(int i=0;i<CELLS;i++)sep[i]=parent[i]<0?-1:steps[i];
    for(int r=0;r<n;r++){tip[r]=mouth(grid257.panel[r]);own[r]=depth[tip[r]];}
    for(int r=0;r<n;r++)for(int t=0;t<n;t++)if(t!=r){
        int v=depth[tip[r]]-sharedDepth(tip[r],tip[t],up,depth);
        if(v<own[r])own[r]=v;
    }
    for(int r=0;r<n;r++){
        flood(mouth(grid257.panel[r]),1);
        for(int i=0;i<CELLS;i++)
            if(parent[i]<0)sep[i]=-1;
            else if(sep[i]>steps[i])sep[i]=steps[i];
    }
    Relay257 best={0};float score=-1;
    for(int y=2;y<AirSpan()-2;y++)for(int x=2;x<AirSpan()-2;x++){
        for(int k=0;k<4;k++){
            int a=x+dx[k],b=y+dy[k],j=b*MAP_WIDTH+a;
            if(sep[j]<3 || !clearOfDevices(a+.5f,b+.5f,n))continue;
            float px,py;
            int recess=SpatialLayoutDensePocket(x,y,k,0,&px,&py,NULL,NULL);
            if(!recess){
                if(!worldMap[y][x] || !SpotClear(a+.5f,b+.5f,1.15f,0,-1))continue;
                px=a+.5f-.37f*dx[k];py=b+.5f-.37f*dy[k];
            }
            if(!clearOfDevices(px,py,n) || !SpotClear(px,py,1.15f,0,-1))continue;
            float spread=Dist2(px,py,start%MAP_WIDTH+.5f,start/MAP_WIDTH+.5f);
            for(int r=0;r<n;r++)spread=fminf(spread,Dist2(px,py,grid257.panel[r].x,grid257.panel[r].y));
            /* Capping the path term avoids favoring very long hairpins near
               another terminal; score derives only from the seeded layout. */
            float rank=2.f*sqrtf(spread)+.52f*fminf(sep[j],50.f)+(recess?.5f:0);
            /* A terminal on another wire's trunk is physically distant but
               still a serial scavenger hunt. Prefer a substantial exclusive
               spur on every chosen color, including already chosen terminals. */
            int exclusive=depth[j],newSpur=depth[j];
            for(int r=0;r<n;r++){
                int shared=sharedDepth(j,tip[r],up,depth);
                if(depth[j]-shared<newSpur)newSpur=depth[j]-shared;
                if(depth[tip[r]]-shared<exclusive)exclusive=depth[tip[r]]-shared;
                if(own[r]<exclusive)exclusive=own[r];
            }
            if(newSpur<exclusive)exclusive=newSpur;
            rank+=fminf(exclusive,6.f)*14.f;
            if(rank>score){score=rank;best=(Relay257){px,py,k,recess};}
        }
    }
    if(score<0)return 0;
    grid257.panel[n]=best;return 1;
}
void CircuitBuild(void){
    int count=CircuitPlan(currentLevel);
    grid257=(Circuit257){0};
    if(!count || !breaker.active || breakerOpen)return;
    grid257=(Circuit257){.floor=currentLevel,.start=cell(posX,posY),.count=3};
    if(grid257.start<0){grid257=(Circuit257){0};return;}
    grid257.panel[3].face=RADIAL;
    if(VHTriple()){
        /* Physical faces of the three reserved terminal niches. */
        grid257.panel[0]=(Relay257){3.5f,4.13f,1,0};
        grid257.panel[1]=(Relay257){32.5f,3.13f,1,0};
        grid257.panel[2]=(Relay257){32.5f,32.87f,3,0};
    }else for(int i=0;i<count;i++)if(!place(i)){grid257=(Circuit257){0};return;}
    if(!wireRoutes())grid257=(Circuit257){0};
}
void CircuitRestore(Circuit257 saved){
    grid257=(Circuit257){0};
    int radial=saved.count==3 && saved.panel[3].face==RADIAL;
    int oldCount=currentLevel%8==6?4:3;
    if(!CircuitPlan(currentLevel) || saved.count!=(radial?3:oldCount) || saved.floor!=currentLevel ||
       (unsigned)saved.start>=CELLS || (unsigned)saved.done>(unsigned)saved.count ||
       (saved.done==saved.count)!=!!breakerOpen || !breaker.active)return;
    if(radial){
        unsigned m=(unsigned)saved.panel[3].recess;
        if(m>7 || (int)((m&1)+((m>>1)&1)+((m>>2)&1))!=saved.done)return;
    }
    for(int i=0;i<saved.count;i++){
        Relay257 r=saved.panel[i];
        if(cell(r.x,r.y)<0 || worldMap[(int)r.y][(int)r.x] ||
           (unsigned)r.face>3 || (unsigned)r.recess>1)return;
        if(!radial && i==saved.count-1 && Dist2(r.x,r.y,breaker.x,breaker.y)>.001f)return;
    }
    grid257=saved;
    if(!wireRoutes())grid257=(Circuit257){0};
}
unsigned CircuitWireMask(int x,int y,int side){
    if(!grid257.count || (unsigned)x>=MAP_WIDTH || (unsigned)y>=MAP_HEIGHT || (unsigned)side>=4)return 0;
    return cable[y*MAP_WIDTH+x][side];
}
int CircuitCable(int x,int y,int side){
    unsigned mask=CircuitWireMask(x,y,side);
    if(CircuitIndependent())return (mask&~(unsigned)grid257.panel[3].recess)?2:!!mask;
    if(mask&(1u<<grid257.done))return 2;
    return (mask&((1u<<grid257.done)-1))?1:0;
}
int CircuitLight(float x,float y){
    for(int i=0;i<grid257.count;i++){
        Relay257 r=grid257.panel[i];
        if(Dist2(x,y,r.x,r.y)<12.f)return CircuitPanelDone(i)?1:-1;
    }
    return 0;
}
int CircuitGuide(float *x,float *y){
    int i=CircuitNextPanel();if(i<0)return 0;
    Relay257 r=grid257.panel[i];
    *x=r.x;*y=r.y;return 1;
}
float CircuitHold(void){return Tact256EnvSpec(ENV_WRENCH_TEMP_POWER)->duration;}
int CircuitPull(int i){
    if(!CircuitPanelReady(i) || breakerOpen)return 0;
    Relay257 r=grid257.panel[i];
    int buffered=fusesHeld>0;
    if(buffered)fusesHeld--;
    if(CircuitIndependent())grid257.panel[3].recess|=1<<i;
    grid257.done++;
    SpawnParticles(r.x,r.y,0);
    AudioPlayWorld(SFX_CRANK,r.x,r.y,.48f,9,1);
    AudioPlayWorld(SFX_HUM,r.x,r.y,.68f,14,2);
    MakeActionNoise(posX,posY,Tact256EnvSpec(ENV_WRENCH_TEMP_POWER)->noise*(buffered?.65f:1.2f),NOISE_CRANK);
    pickupMsg=buffered?Tr("POWER ON  /  FUSE -1  /  LESS NOISE","已通电  /  保险丝 -1  /  噪声降低"):Tr("POWER ON  /  NOISE","已通电  /  小心噪声");
    pickupMsgTimer=1.85f;
    return 1;
}
