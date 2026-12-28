/* Sequential grid. Only the panel poses and completed prefix are persistent.
   Cable runs and guidance are derived from the active sector. */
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
Circuit257 grid257;

int CircuitPlan(int level){
    if(!air.enabled || level<1 || (!isEndlessRun && level>8))return 0;
    return level%8==2?3:level%8==6?4:0;
}
static int cell(float x,float y){
    if(!(x>=1 && y>=1 && x<MAP_WIDTH-1 && y<MAP_HEIGHT-1))return -1;
    return (int)y*MAP_WIDTH+(int)x;
}
static int mouth(Relay257 p){
    int i=cell(p.x,p.y);
    return i<0?-1:i+(p.recess?dx[p.face]+MAP_WIDTH*dy[p.face]:0);
}
static void flood(int start,int avoidBlocks){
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
            queue[last++]=j;parent[j]=i;steps[j]=steps[i]+1;
        }
    }
}
static int wireRoutes(void){
    memset(cable,0,sizeof cable);
    int from=grid257.start;
    for(int n=0;n<grid257.count;n++){
        int target=mouth(grid257.panel[n]);
        if((unsigned)target>=CELLS)return 0;
        flood(from,1);
        if(parent[target]<0)flood(from,0);
        if(parent[target]<0)return 0;
        for(int i=target;i!=from;i=parent[i]){
            int j=parent[i],delta=j-i;
            int k=delta==1?0:delta==-1?2:delta==MAP_WIDTH?1:3;
            cable[i][k]|=1u<<n;cable[j][k^2]|=1u<<n;
        }
        from=target;
    }
    return 1;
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
static int place(int n){
    int from=n?mouth(grid257.panel[n-1]):grid257.start;
    int planned=CircuitPlan(currentLevel);
    flood(from,1);
    Relay257 best={0};float score=-1e6f;
    for(int y=2;y<AirSpan()-2;y++)for(int x=2;x<AirSpan()-2;x++){
        for(int k=0;k<4;k++){
            int a=x+dx[k],b=y+dy[k],j=b*MAP_WIDTH+a;
            if(parent[j]<0 || steps[j]<4 || !clearOfDevices(a+.5f,b+.5f,n))continue;
            float px,py;
            int recess=SpatialLayoutDensePocket(x,y,k,0,&px,&py,NULL,NULL);
            if(!recess){
                if(!worldMap[y][x] || !SpotClear(a+.5f,b+.5f,1.f,0,-1))continue;
                px=a+.5f-.37f*dx[k];py=b+.5f-.37f*dy[k];
            }
            if(!clearOfDevices(px,py,n) || !Pred256CellSafeForHazard(a+.5f,b+.5f))continue;
            float rank=(recess?9.f:0.f)-fabsf(steps[j]-(n?15.f:10.f));
            if(n==planned-2)rank-=.25f*sqrtf(Dist2(px,py,breaker.x,breaker.y));
            if(rank>score){score=rank;best=(Relay257){px,py,k,recess};}
        }
    }
    if(score<-1e5f)return 0;
    grid257.panel[n]=best;return 1;
}
void CircuitBuild(void){
    int count=CircuitPlan(currentLevel);
    grid257=(Circuit257){0};
    if(!count || !breaker.active || breakerOpen)return;
    grid257=(Circuit257){.floor=currentLevel,.start=cell(posX,posY)};
    for(int i=0;i<count-1;i++){
        if(!place(i)){grid257=(Circuit257){0};return;}
    }
    const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_BREAKER,0);
    int face=a?(int)roundf(a->yawDeg/90.f):0;
    grid257.count=count;
    grid257.panel[count-1]=(Relay257){breaker.x,breaker.y,(face%4+4)%4,a && a->recess};
    if(!wireRoutes())grid257=(Circuit257){0};
}
void CircuitRestore(Circuit257 saved){
    grid257=(Circuit257){0};
    if(!saved.count || saved.count!=CircuitPlan(currentLevel) || saved.floor!=currentLevel ||
       (unsigned)saved.start>=CELLS || (unsigned)saved.done>(unsigned)saved.count ||
       (saved.done==saved.count)!=!!breakerOpen || !breaker.active)return;
    for(int i=0;i<saved.count;i++){
        Relay257 r=saved.panel[i];
        if(cell(r.x,r.y)<0 || worldMap[(int)r.y][(int)r.x] ||
           (unsigned)r.face>3 || (unsigned)r.recess>1)return;
        if(i==saved.count-1 && Dist2(r.x,r.y,breaker.x,breaker.y)>.001f)return;
    }
    grid257=saved;
    if(!wireRoutes())grid257=(Circuit257){0};
}
int CircuitCable(int x,int y,int side){
    unsigned mask=cable[y*MAP_WIDTH+x][side];
    if(mask&(1u<<grid257.done))return 2;
    return (mask&((1u<<grid257.done)-1))?1:0;
}
int CircuitLight(float x,float y){
    for(int i=0;i<grid257.count;i++){
        Relay257 r=grid257.panel[i];
        if(Dist2(x,y,r.x,r.y)<12.f)return i<grid257.done?1:-1;
    }
    return 0;
}
int CircuitGuide(float *x,float *y){
    if(grid257.done>=grid257.count)return 0;
    Relay257 r=grid257.panel[grid257.done];
    *x=r.x;*y=r.y;return 1;
}
float CircuitHold(void){return Tact256EnvSpec(ENV_WRENCH_TEMP_POWER)->duration;}
int CircuitPull(int i){
    if(i!=grid257.done || (unsigned)i>=(unsigned)grid257.count || breakerOpen)return 0;
    Relay257 r=grid257.panel[i];
    int buffered=fusesHeld>0;
    if(buffered)fusesHeld--;
    grid257.done++;
    SpawnParticles(r.x,r.y,0);
    AudioPlayWorld(SFX_CRANK,r.x,r.y,.48f,9,1);
    AudioPlayWorld(SFX_HUM,r.x,r.y,.68f,14,2);
    MakeActionNoise(posX,posY,Tact256EnvSpec(ENV_WRENCH_TEMP_POWER)->noise*(buffered?.65f:1.2f),NOISE_CRANK);
    pickupMsg=buffered?Tr("POWER ON  /  FUSE -1  /  LESS NOISE","已通电  /  保险丝 -1  /  噪声降低"):Tr("POWER ON  /  NOISE","已通电  /  小心噪声");
    pickupMsgTimer=1.85f;
    return 1;
}
