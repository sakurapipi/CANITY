#include "airlock.h"
#include "common.h"
#include "environment_256.h"
#include "spatial_anchor.h"
#include "config_256.h"
#include "save.h"
#include "map_rooms.h"
#include "room_theme.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"

static int LoadedFloorCell(int x,int y){
    return x>0 && y>0 && x<MAP_WIDTH-1 && y<MAP_HEIGHT-1 && !worldMap[y][x] && !PropBlocksAt(x,y);
}
static int LoadedHidePosition(float x,float y){
    if(!isfinite(x) || !isfinite(y) || x<1 || y<1 || x>=MAP_WIDTH-1 || y>=MAP_HEIGHT-1)return 0;
    if(RoomThemeContains(x,y) || !LoadedFloorCell((int)x,(int)y) || Blocked(x,y))return 0;
    /* A closet silhouette needs more room than the player's center point. */
    const float edge=.43f;
    return !worldMap[(int)(y-edge)][(int)(x-edge)] && !worldMap[(int)(y-edge)][(int)(x+edge)] &&
           !worldMap[(int)(y+edge)][(int)(x-edge)] && !worldMap[(int)(y+edge)][(int)(x+edge)];
}
void RestoreUsableHideSpots(void){
    hideSpotNear=-1;
    if(!isfinite(posX) || !isfinite(posY) || posX<1 || posY<1 || posX>=MAP_WIDTH-1 || posY>=MAP_HEIGHT-1 ||
       !AirP6PlayerPositionClear(posX,posY) || !LoadedFloorCell((int)posX,(int)posY)){
        float best=1e30f,bx=posX,by=posY;
        float ox=isfinite(posX)?posX:1.5f,oy=isfinite(posY)?posY:1.5f;
        for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++)if(LoadedFloorCell(x,y)){
            float d=Dist2(x+.5f,y+.5f,ox,oy);if(d<best){best=d;bx=x+.5f;by=y+.5f;}
        }
        if(best<1e29f){posX=bx;posY=by;}
    }
    unsigned char seen[MAP_HEIGHT][MAP_WIDTH]={{0}};int queue[MAP_WIDTH*MAP_HEIGHT],head=0,tail=0;
    int px=(int)posX,py=(int)posY;
    if(LoadedFloorCell(px,py)){seen[py][px]=1;queue[tail++]=py*MAP_WIDTH+px;}
    const int dx[4]={1,-1,0,0},dy[4]={0,0,1,-1};
    while(head<tail){int cell=queue[head++],x=cell%MAP_WIDTH,y=cell/MAP_WIDTH;
        for(int d=0;d<4;d++){int nx=x+dx[d],ny=y+dy[d];if(LoadedFloorCell(nx,ny) && !seen[ny][nx]){seen[ny][nx]=1;queue[tail++]=ny*MAP_WIDTH+nx;}}
    }
    for(int i=0;i<hideSpotCount;i++){
        HideSpot* h=&hideSpots[i];if(!h->active)continue;
        /* A sealed cabin and the pre-power booth belong to disconnected
           components on purpose. Never move their shelters into the lift. */
        if(AirBooth(i) || (AirNative() && air.phase))continue;
        if(h->kind<0 || h->kind>2)h->kind=0;
        h->broken=h->broken?1:0;
        float mx=0,my=0;
        int mounted=CanityRules256Active() && CanityMapGenUsesAlcoves(g_c256.mapGenVersion) &&
            isfinite(h->x) && isfinite(h->y) && h->x>0 && h->y>0 &&
            h->x<MAP_WIDTH-1 && h->y<MAP_HEIGHT-1 &&
            SpatialAlcoveGeometryAt(h->x,h->y,NULL,NULL,&mx,&my) &&
            seen[(int)my][(int)mx];
        if(mounted)continue;
        int valid=LoadedHidePosition(h->x,h->y);
        if(valid)valid=seen[(int)h->y][(int)h->x];
        if(valid)continue;
        float best=1e30f,bx=0,by=0,ox=isfinite(h->x)?h->x:posX,oy=isfinite(h->y)?h->y:posY;
        for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++)if(seen[y][x]){
            float tx=x+.5f,ty=y+.5f;
            if(!LoadedHidePosition(tx,ty) || Dist2(tx,ty,exitX,exitY)<4 || (breaker.active && Dist2(tx,ty,breaker.x,breaker.y)<2))continue;
            int clash=0;
            for(int j=0;j<containerCount;j++)if(containers[j].active && Dist2(tx,ty,containers[j].x,containers[j].y)<1)clash=1;
            for(int j=0;j<hideSpotCount;j++)if(i!=j && hideSpots[j].active && isfinite(hideSpots[j].x) && isfinite(hideSpots[j].y) && Dist2(tx,ty,hideSpots[j].x,hideSpots[j].y)<4)clash=1;
            if(clash)continue;
            float distance=Dist2(tx,ty,ox,oy);if(distance<best){best=distance;bx=tx;by=ty;}
        }
        if(best<1e29f){h->x=bx;h->y=by;}else h->active=0;
    }
    if(hiddenIn<0 || hiddenIn>=hideSpotCount || !hideSpots[hiddenIn].active || hideSpots[hiddenIn].broken)hiddenIn=-1;
    else {
        float mx,my;
        if(Env256HideMouth(hiddenIn,&mx,&my,NULL,NULL) && !Blocked(mx,my)){posX=mx;posY=my;}
        else if(!Blocked(hideSpots[hiddenIn].x,hideSpots[hiddenIn].y)){
            posX=hideSpots[hiddenIn].x;posY=hideSpots[hiddenIn].y;
        }else hiddenIn=-1;
    }
    playerInSafe=hiddenIn>=0;holdTimer=0;hoverKind=0;hoverIndex=-1;
}
