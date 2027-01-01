/* Registration matrices from Preview 6 plan, section 10.2.
 * Production new-run initialization and GenerateLevel. These are layout snapshots,
 * not evidence of a real traversal through pressure gates or cash transactions. */
#include "rc4_room_walk_helpers.h"
#include "airlock.h"
#include "vertical258.h"
#include "environment_p1_wire.h"
#include <stdint.h>
#include <string.h>
static int walkCell(int x,int y){
    return x>=0&&x<MAP_WIDTH&&y>=0&&y<MAP_HEIGHT&&!Blocked(x+.5f,y+.5f);
}
static int flood(float x,float y,unsigned char *seen){
    int xx=(int)x,yy=(int)y;
    if(!walkCell(xx,yy))return 0;
    int queue[MAP_WIDTH*MAP_HEIGHT],r=0,w=0;
    int at=yy*MAP_WIDTH+xx;seen[at]=1;queue[w++]=at;
    static const int dx[]={1,-1,0,0},dy[]={0,0,1,-1};
    while(r<w){
        int k=queue[r++];
        for(int j=0;j<4;j++){
            int nx=k%MAP_WIDTH+dx[j],ny=k/MAP_WIDTH+dy[j];
            if(!walkCell(nx,ny))continue;
            int nk=ny*MAP_WIDTH+nx;
            if(!seen[nk]){seen[nk]=1;queue[w++]=nk;}
        }
    }
    return w;
}
static void begin(int seed){
    Config256SetSeedOverride(1,seed);
    rng_world_seed((unsigned)seed);RunRngSeed((unsigned)seed);
    LoopQueueStart(START_NORMAL,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1); /* synthetic profile only */
}
int main(int argc,char**argv){
    (void)aim;(void)capture;
    if(argc!=3||!getenv("CANITY_DATA_DIR"))return 2;
    int g=atoi(argv[1]),limit=atoi(argv[2]);if(g<0||g>3||limit<1||limit>100)return 2;
    CanitySetRuleVersion(CANITY_RULES_256_RC1);
    puts("group,sample,floor,request_start_seed,request_floor_seed,actual_room_seed,map_version,spawn_x,spawn_y,dir_x,dir_y,front_0_9_clear_straight,front_2_clear_straight,exit_x,exit_y,door_x,door_y,door_nx,door_ny,has_annex,annex_reserved,spawn_in_chamber,open_centers,connected_centers,containers,fuse_boxes,emergency_stock,props,environment_fixtures,map_fnv1a,carry_gold_at_generation");
    for(int s=0;s<limit;s++){
        int initial=g==0?290000+43*s:g==1?291000+59*s:g==3?s+1:0;
        if(g!=2)begin(initial);
        for(int f=1;f<=8;f++){
            int requested=g<2?initial+(g?11:19)*f:g==2?310000+1000*f+17*s:6000+31*s+f-1;
            if(g==2){initial=requested;begin(initial);}
            if(currentState!=STATE_PLAYING||LoopRunReplacementPending())return 3;
            currentLevel=f;Config256SetSeedOverride(1,requested);GenerateLevel();
            unsigned char visited[MAP_WIDTH*MAP_HEIGHT]={0};int connected=flood(posX,posY,visited);
            int open=0,reserved=0,fuses=0,stock=0,c09=1,c2=1;
            for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++){reserved+=!!AirReserved(x,y);open+=!!walkCell(x,y);}
            for(int i=0;i<containerCount;i++)fuses+=containers[i].active && containers[i].content==1;
            for(int i=0;i<Env256WorldObjectCount();i++)stock+=!!(Env256WorldObjectAt(i)->p1.flags&P5_STOCK);
            for(int j=1;j<=20;j++)if(Blocked(posX+dirX*j*.1f,posY+dirY*j*.1f)){if(j<=9)c09=0;c2=0;}
            AirDoor d={0};AirGetDoor(0,&d);
            uint32_t h=2166136261u;for(size_t i=0;i<sizeof(worldMap);i++)h=(h^((unsigned char*)worldMap)[i])*16777619u;
            printf("%d,%d,%d,%d,%d,%d,%d,%.3f,%.3f,%.3f,%.3f,%d,%d,%.3f,%.3f,%.3f,%.3f,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%u,%d\n",g,s,f,initial,requested,roomSeedUsed,g_c256.mapGenVersion,posX,posY,dirX,dirY,c09,c2,exitX,exitY,d.x,d.y,d.nx,d.ny,AirHasAnnex(),reserved,AirChamberCell((int)posX,(int)posY),open,connected,containerCount,fuses,stock,roomPropCount,Env256WorldObjectCount(),(unsigned)h,carryGold);
        }
    }return 0;
}
