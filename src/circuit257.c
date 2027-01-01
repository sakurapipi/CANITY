#include "skills.h"
/* P2 saves persist three independent cable paths. Older radial and serial
   runs keep their own original interaction and geometry rules. */
#include "field_p4.h"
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
/* One plus the heading of the next half edge leading back to the relay. */
static unsigned char relayDir[CELLS];
int CircuitArrow(int x,int y){
    if(!CircuitIsolated() || (unsigned)x>=MAP_WIDTH || (unsigned)y>=MAP_HEIGHT)return -1;
    return (int)relayDir[y*MAP_WIDTH+x]-1;
}
Circuit257 grid257;

int CircuitPlan(int level){
    if(!air.enabled || level<1 || (!isEndlessRun && level>8))return 0;
    return level%8==2 || level%8==6 ? 3 : 0;
}
/* Slot 3 is unused by a three-feeder grid. Preserve the exact SaveBlob size
   and every older panel coordinate; old 3/4-panel grids have no such tag. */
enum { RADIAL=258, ISOLATED=260, SAVED_PATHS=261, FUSE_LINK=8, PLAN_SHIFT=4 };
static int posts[3];
static void resetDrive(void);
int CircuitIsolated(void){return grid257.count==3 && grid257.panel[3].face==ISOLATED;}
int CircuitMasterReady(void){return CircuitIsolated() && grid257.done==3 && !breakerOpen;}
int CircuitPost(int i){return CircuitIsolated() && (unsigned)i<3?posts[i]:-1;}
int CircuitIndependent(void){return CircuitIsolated() || (grid257.count==3 && grid257.panel[3].face==RADIAL);}
int CircuitPanelDone(int i){
    if((unsigned)i>=(unsigned)grid257.count)return 0;
    return CircuitIndependent()?!!(grid257.panel[3].recess&(1<<i)):i<grid257.done;
}
int CircuitPanelReady(int i){
    if(i==CIRCUIT_MASTER && CircuitIsolated())return CircuitMasterReady();
    return (unsigned)i<(unsigned)grid257.count && !CircuitPanelDone(i) &&
           (CircuitIndependent() || i==grid257.done);
}
int CircuitPanelIsBreaker(int i){return CircuitIsolated()?i==CIRCUIT_MASTER:(!CircuitIndependent() && i==grid257.count-1);}
int CircuitDiscovered(int i){
    if(!CircuitIsolated())return 1;
    if(i==CIRCUIT_MASTER)return CircuitMasterReady();
    if((unsigned)i>=3)return 0;
    Relay257 r=grid257.panel[i];
    return explored[(int)r.y][(int)r.x]!=0;
}
int CircuitNextPanel(void){
    if(CircuitMasterReady())return CIRCUIT_MASTER;
    int id=-1;float best=1e20f;
    for(int i=0;i<grid257.count;i++)if(CircuitPanelReady(i) && CircuitDiscovered(i)){
        float d=(VHTriple() || CircuitIsolated())?VHWalkDistance(grid257.panel[i].x,grid257.panel[i].y):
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
    if(CircuitIsolated() && mask){
        for(int w=0;w<3;w++)if(posts[w]==iy*MAP_WIDTH+ix){
            float r=fmaxf(fabsf(x-ix-.5f),fabsf(y-iy-.5f));
            if(r<.18f)return r<.102f?CircuitWireColor(w):0x34302c;
        }
    }
    if(!mask)return 0;
    for(int i=0;i<3;i++,mask>>=4){
        int arms=mask&15;if(!arms)continue;
        float c=CircuitIsolated()?.5f:.5f+(i-1)*.065f,ox=x-ix-c,oy=y-iy-c;
        int heading=(int)relayDir[iy*MAP_WIDTH+ix]-1;
        if(heading>=0 && CircuitIsolated() && !CircuitPanelDone(i)){
            float along=ox*dx[heading]+oy*dy[heading];
            float side=fabsf(ox*dy[heading]-oy*dx[heading]);
            if(along>.085f && along<.336f && side<.144f &&
               fabsf(along+1.45f*side-.31f)<.026f)return 0xffe6ae;
        }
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
#include "domain/rooms/circuit_layout_p2.inc"

void CircuitBuild(void){
    resetDrive();
    grid257=(Circuit257){0};
    if(!CircuitPlan(currentLevel) || !breaker.active || breakerOpen)return;
    int origin=cell(posX,posY);
    if(origin<0)return;
    grid257=(Circuit257){.floor=currentLevel,.start=origin,.count=3};
    grid257.panel[3]=(Relay257){breaker.x,breaker.y,ISOLATED,0};
    if(!buildIslands())grid257=(Circuit257){0};
}
#include "domain/rooms/circuit_drive_p2.inc"
#include "domain/rooms/circuit_save_p2.inc"

int CircuitSavedPaths(const Circuit257 *saved){return saved->panel[3].face==SAVED_PATHS;}
int CircuitRestore(Circuit257 saved){
    grid257=(Circuit257){0};
    resetDrive();clearWires();
    FeederPath stored[3]={{0}};
    float pressure[4]={0},lift=1.f;
    int encoded=CircuitSavedPaths(&saved);
    if(encoded && !decodeFeeders(&saved,stored,pressure,&lift))return 0;
    int isolated=saved.count==3 && saved.panel[3].face==ISOLATED;
    int radial=isolated || (saved.count==3 && saved.panel[3].face==RADIAL);
    int oldCount=currentLevel%8==6?4:3;
    if(!CircuitPlan(currentLevel) || saved.count!=(radial?3:oldCount) || saved.floor!=currentLevel ||
       (unsigned)saved.start>=CELLS || (unsigned)saved.done>(unsigned)saved.count ||
       (isolated?(breakerOpen && saved.done!=3):((saved.done==saved.count)!=!!breakerOpen)) || !breaker.active)return 0;
    if(isolated && (worldMap[saved.start/MAP_WIDTH][saved.start%MAP_WIDTH] ||
       cell(breaker.x,breaker.y)<0 || cell(saved.panel[3].x,saved.panel[3].y)!=cell(breaker.x,breaker.y)))return 0;
    if(radial){
        unsigned m=(unsigned)saved.panel[3].recess;
        if(isolated){
            if((m>>PLAN_SHIFT)>=P2_PLANS || ((m&FUSE_LINK) && saved.done<3))return 0;
            saved.panel[3].x=breaker.x;saved.panel[3].y=breaker.y;
            m&=7;
        }
        if(m>7 || (int)((m&1)+((m>>1)&1)+((m>>2)&1))!=saved.done)return 0;
    }
    for(int i=0;i<saved.count;i++){
        Relay257 r=saved.panel[i];
        if(cell(r.x,r.y)<0 || worldMap[(int)r.y][(int)r.x] ||
           (unsigned)r.face>3 || (unsigned)r.recess>1)return 0;
        if(isolated && r.recess)return 0;
        if(!radial && i==saved.count-1 && Dist2(r.x,r.y,breaker.x,breaker.y)>.001f)return 0;
    }
    grid257=saved;
    if(!(isolated?restoreIslands(encoded?stored:NULL):wireRoutes())){
        grid257=(Circuit257){0};return 0;
    }
    if(isolated){
        /* A physical key release in a menu can never latch a restored panel.
           Restore resting pressure but require a new warmup on the main. */
        for(int i=0;i<4;i++)
            drive.pressure[i]=breakerOpen || CircuitPanelDone(i)?0:fminf(pressure[i],CircuitHigh(i));
        drive.gate=lift;drive.guard=saved.done==3?1.f:0.f;
        if(CircuitMasterReady())WristSelectMaster();
    }
    return 1;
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
    if(CircuitIsolated() && Dist2(x,y,breaker.x,breaker.y)<4.f)
        return breakerOpen || CircuitMasterReady()?1:-1;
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
    if(CircuitIsolated())return commitLatch(i);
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

#ifdef _WIN32
#include "network/net_room_image.h"
/* Mutable room-owned simulation state; do not include OS handles or profiles. */
void RoomFields_circuit257(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(cable); FIELD(deck); FIELD(drive); FIELD(grid257);
    FIELD(paths); FIELD(posts); FIELD(relayDir);
#undef FIELD
}
#endif
