/* Real generation, not a mocked map. A safe alcove may add a dead-end
 * but must never join a pair of corridors or erase any required object. */
#include "game.h"
#include "loop_api.h"
#include "loop_private.h"
#include "player_api.h"
#include "world_api.h"
#include "protocol.h"
#include "config_256.h"
#include "system_256.h"
#include "core_rng.h"
#include "event_runtime.h"
#include "environment_256.h"
#include "barrier_geometry.h"
#include "spatial_anchor.h"
#include "map_validator.h"
#include "map_topology.h"
#include "map_rooms.h"
#include "room_theme.h"
#include "state.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static int errors=0,checked=0;
#define CHECK(x,msg) do { checked++; if(!(x)){errors++;fprintf(stderr,"FAIL %s floor=%d seed=%d line=%d\n",msg,currentLevel,g_c256.floorSeed256,__LINE__);} }while(0)
static int oldMap[MAP_HEIGHT][MAP_WIDTH];
static int visible[MAP_HEIGHT][MAP_WIDTH];

/* Use the live collision query including placed shelves, not only a
 * topology count calculated before environment objects are placed. */
static void LiveReach(void){
    memset(visible,0,sizeof visible);
    int queue[MAP_WIDTH*MAP_HEIGHT],head=0,tail=0;
    int x=(int)posX,y=(int)posY;
    if(Blocked(x+.5f,y+.5f))return;
    visible[y][x]=1;queue[tail++]=y*MAP_WIDTH+x;
    int dx[4]={1,0,-1,0},dy[4]={0,1,0,-1};
    while(head<tail){
        int q=queue[head++];x=q%MAP_WIDTH;y=q/MAP_WIDTH;
        for(int k=0;k<4;k++){
           int nx=x+dx[k],ny=y+dy[k];
           if(nx<1||ny<1||nx>=MAP_WIDTH-1||ny>=MAP_HEIGHT-1||
              visible[ny][nx]||Blocked(nx+.5f,ny+.5f))continue;
           visible[ny][nx]=1;queue[tail++]=ny*MAP_WIDTH+nx;
        }
    }
}
static int LiveAccess(float x,float y){
    int cx=(int)x,cy=(int)y;
    for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++){
        int nx=cx+dx,ny=cy+dy;
        if(nx<1||ny<1||nx>=MAP_WIDTH-1||ny>=MAP_HEIGHT-1||!visible[ny][nx])continue;
        float px=nx+.5f,py=ny+.5f;
        if(Dist2(px,py,x,y)<=1.2f*1.2f && HasLOS(px,py,x,y))return 1;
    }
    return 0;
}
static void Setup(unsigned seed,int floor,int version,int endless){
    ResetRunModeFlags();isEndlessRun=endless;campaignMode=dailyMode=trainingMode=protocolRun.story=0;
    CanitySetRuleVersion(CANITY_RULES_256_RC1);
    currentLevel=floor;Config256ResetRun(seed,1);
    g_c256.mapGenVersion=version;Sys256ResetRun(seed);EventResetRun();
    Env256ResetFloor();g_forceMod=-2;
    Config256SetSeedOverride(1,seed);
    srand(seed);rng_set_version(2);rng_world_seed(seed);
    GenerateLevel();
}
static int InspectAlcoves(int* hide,int* crates){
    int n=0;
    for(int i=0;i<SpatialAnchorCount();i++){
        const SpatialAnchor* a=SpatialAnchorAt(i);
        if(!a->recess)continue;
        float fx,fy,px,py;
        CHECK(SpatialAlcoveGeometryAt(a->x,a->y,&fx,&fy,&px,&py),"saved position independently identifies a blind pocket");
        CHECK(a->supportKind==SUPPORT_WALL_INSET && a->mountLayer==MOUNT_WALL_INSET,"recess mount is explicit");
        CHECK(Dist2(px,py,a->approachX,a->approachY)<.0001f &&
              Dist2(px,py,a->x,a->y)<1.2f*1.2f,"real front interaction point is within normal range");
        CHECK(!Blocked(px,py)&&!Blocked(a->x,a->y)&&HasLOS(px,py,a->x,a->y),
              "player radius and line of sight can physically enter and exit the recess");
        CHECK(visible[(int)py][(int)px]&&LiveAccess(a->x,a->y),"live path reaches the recess entrance");
        if(a->kind==ANCHOR_HIDESPOT)(*hide)++;
        if(a->kind==ANCHOR_CONTAINER)(*crates)++;
        n++;
    }
    return n;
}
static int InspectGeometry(void){
    int axes=0;
    for(int i=0;i<Env256WorldObjectCount();i++){
        const EnvWorldObject* o=Env256WorldObjectAt(i);
        EnvBarrierGeometry b;
        if(!Env256BarrierGeometry(o,&b))continue;
        CHECK(b.height>.90f && fabsf(fabsf(b.axisX)+fabsf(b.axisY)-1.f)<.001f,
            "door and curtain are vertical with a cardinal rail");
        int x=(int)o->x,y=(int)o->y;
        int ns=!worldMap[y+1][x]&&!worldMap[y-1][x];
        int ew=!worldMap[y][x+1]&&!worldMap[y][x-1];
        if(ns&&!ew && worldMap[y][x+1]&&worldMap[y][x-1])CHECK(b.axisX!=0,"north/south corridor uses east/west panel");
        if(ew&&!ns && worldMap[y+1][x]&&worldMap[y-1][x])CHECK(b.axisY!=0,"east/west corridor uses north/south panel");
        if(b.axisY!=0)axes++;
    }
    return axes;
}
static int CompareSingleGeneratedMap(int oldCrates,int oldHides,int oldFuse){
    int closed=0,opened=0,multiMouth=0,unowned=0;
    for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++){
        if(!oldMap[y][x]&&worldMap[y][x])closed++;
        if(oldMap[y][x]&&!worldMap[y][x]){
            opened++;
            if((!worldMap[y-1][x])+(!worldMap[y+1][x])+(!worldMap[y][x-1])+(!worldMap[y][x+1])!=1)multiMouth++;
            int owned=0;
            for(int i=0;i<SpatialAnchorCount();i++){
                const SpatialAnchor* a=SpatialAnchorAt(i);
                if(a->recess&&a->cellX==x&&a->cellY==y)owned++;
            }
            if(owned!=1)unowned++;
        }
    }
    CHECK(!closed,"no original walkable cell is closed");
    CHECK(!multiMouth,"new opening has exactly one passage, not a shortcut through parallel walls");
    CHECK(!unowned,"each newly excavated recess belongs to exactly one live object");
    CHECK(oldFuse==fusesNeeded && oldCrates==containerCount && oldHides==hideSpotCount,"no quotas or identities lost");
    return opened;
}
int main(void){
    int totalHide=0,totalBox=0,hides=0,crates=0,paired=0,vertical=0,openedTotal=0;
    int hideMaps=0,boxMaps=0,eligibleBoxes=0,boxTarget=0,hideTarget=0;
    puts("floor,seed,endless,old_seed,new_seed,opened,recesses,hide_recesses,box_recesses,all_hide,all_crates,y_axis,eligible_crates");
    for(int mode=0;mode<2;mode++)for(int f=1;f<=8;f+=(mode?2:1))for(unsigned s=1;s<=6;s++){
        int floor=mode?10+f*5:f;
        unsigned seed=s*7919u+(unsigned)floor*311u;
        Setup(seed,floor,CANITY_RULES_256_RC1,mode);
        int oldSeed=mode?roomSeedUsed:g_c256.floorSeed256,oldCrates=containerCount,oldHides=hideSpotCount;
        memcpy(oldMap,worldMap,sizeof oldMap);
        int oldFuse=fusesNeeded;
        /* Snapshot the exact same generated topology and apply the production
           layout pass once, before rebuilding fixtures, independently of
           wall-clock or earlier generator inputs. */
        Env256ResetFloor();g_c256.mapGenVersion=CANITY_MAPGEN_256_ALCOVE;
        SpatialLayoutPlaceAlcoves();SpatialAnchorRebuildForFloor(roomSeedUsed,currentLevel);
        int opened=CompareSingleGeneratedMap(oldCrates,oldHides,oldFuse);
        paired++;openedTotal+=opened;
        Setup(seed,floor,CANITY_MAPGEN_256_ALCOVE,mode);
        LiveReach();
        CHECK(MapTopologyAccepts(MapTopologyMeasure(&worldMap[0][0],MAP_WIDTH,MAP_HEIGHT)),"maze topology remains legal");
        MapCheck m;
        CHECK(MapValidateRequiredRoute256(&m)&&SpatialAnchorAllRequiredReachable(),"mandatory route and original anchor verification");
        CHECK(visible[(int)exitY][(int)exitX]&&LiveAccess(breaker.x,breaker.y),"live collision route returns to exit and breaker");
        for(int i=0;i<containerCount;i++)if(containers[i].active&&containers[i].content==1&&!containers[i].mimicHost)
            CHECK(LiveAccess(containers[i].x,containers[i].y),"real player can approach required fuse");
        int hh=0,cc=0,n=InspectAlcoves(&hh,&cc);
        int newSeed=mode?roomSeedUsed:g_c256.floorSeed256;
        int ys=InspectGeometry();vertical+=ys;
        totalHide+=hideSpotCount;totalBox+=containerCount;hides+=hh;crates+=cc;
        hideMaps+=hh>0;boxMaps+=cc>0;
        int e=0;
        for(int i=0;i<containerCount;i++)if(containers[i].active && !containers[i].mimicHost &&
            !containers[i].mimicShell && containers[i].content!=EVENT_CACHE_CONTENT && !RoomThemeVaultChest(i))e++;
        eligibleBoxes+=e;boxTarget+=(e*15+50)/100;hideTarget+=(hideSpotCount*55+50)/100;
        printf("%d,%u,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",floor,seed,mode,oldSeed,newSeed,opened,n,hh,cc,hideSpotCount,containerCount,ys,e);
    }
    CHECK(hides>0&&crates>0&&vertical>0&&paired>0,"representative real layout includes recesses of both classes and both panel axes");
    fprintf(stderr,"layout cases=72 paired=%d actual excavations=%d hide recesses=%d/%d (%d maps) crate recesses=%d/%d (%d maps) north/south rail=%d checks=%d failures=%d\n",
        paired,openedTotal,hides,totalHide,hideMaps,crates,totalBox,boxMaps,vertical,checked,errors);
    fprintf(stderr,"eligible crate count=%d recess=%d target=%d; hide target=%d actual=%d\n",
        eligibleBoxes,crates,boxTarget,hideTarget,hides);
    return errors?1:0;
}
