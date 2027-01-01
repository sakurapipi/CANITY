#include "airlock.h"
#include "vertical258.h"
#include "common.h"
#include "spatial_anchor.h"
#include "world_api.h"
#include "player_api.h"
#include "entity.h"
#include "map_rooms.h"
#include "room_theme.h"
#include "cell_meta.h"
#include "config_256.h"
#include "environment_256.h"
#include "map_topology.h"
#include "event_runtime.h"
#include "protocol.h"
#include "state.h"
#include "loop_api.h"
#include "system_256.h"

static SpatialAnchor s_anchors[SPATIAL_ANCHOR_MAX];
static int s_anchorCount = 0;
/* Only genuine blind alcoves are marked. A side-mounted fixture in a
   narrow corridor must never convert that corridor into a wall. */
static unsigned char solidRecess[MAP_HEIGHT][MAP_WIDTH],vaultFace[MAP_HEIGHT][MAP_WIDTH];
int SpatialVaultFaceBlocks(float x,float y){
    int cx=(int)x,cy=(int)y;
    if(g_c256.mapGenVersion!=CANITY_MAPGEN_256_DENSE ||
       (unsigned)cx>=MAP_WIDTH||(unsigned)cy>=MAP_HEIGHT)return 0;
    unsigned walls=vaultFace[cy][cx];
    if(!walls)return 0;
    float fx=x-cx-.5f,fy=y-cy-.5f;
    /* Front lip projects 0.15 into the room. Width includes body radius. */
    float edge=.35f-PLAYER_RADIUS,span=.32f+PLAYER_RADIUS;
    return (fabsf(fy)<span&&(((walls&1)&&fx>edge)||((walls&4)&&fx< -edge))) ||
           (fabsf(fx)<span&&(((walls&2)&&fy>edge)||((walls&8)&&fy< -edge)));
}
int SpatialSolidRecessCell(int x,int y){
    return g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE &&
           (unsigned)x<MAP_WIDTH && (unsigned)y<MAP_HEIGHT && solidRecess[y][x];
}

/* A cutout can only be a blind side pocket. Never remove the back or
 * either flank of a cell, or an authored room boundary. */
static const int alcoveDx[4]={1,0,-1,0}, alcoveDy[4]={0,1,0,-1};
#define ALCOVE_BACK_OFFSET .06f

static int AlcoveMouth(int cx,int cy,int k) {
    if(cx<2 || cy<2 || cx>=MAP_WIDTH-2 || cy>=MAP_HEIGHT-2) return 0;
    for(int q=0;q<4;q++){
        int x=cx+alcoveDx[q],y=cy+alcoveDy[q];
        if(q==k){
            if(worldMap[y][x] || PropBlocksAt(x,y))return 0;
        }else if(!worldMap[y][x])return 0;
    }
    /* Three whole solid cells form the side/back walls. Adjacent diagonal
       passages are separated by two solid orthogonals: no new edge. */
    return 1;
}

int SpatialAlcoveGeometryAt(float x,float y,float* faceX,float* faceY,
                            float* approachX,float* approachY){
    if(!isfinite(x)||!isfinite(y)||x<1||y<1||x>=MAP_WIDTH-1||y>=MAP_HEIGHT-1)return 0;
    int cx=(int)x,cy=(int)y;
    if(worldMap[cy][cx])return 0;
    for(int k=0;k<4;k++){
        float fx=(float)alcoveDx[k],fy=(float)alcoveDy[k];
        if(fabsf(x-(cx+.5f-ALCOVE_BACK_OFFSET*fx))>.012f ||
           fabsf(y-(cy+.5f-ALCOVE_BACK_OFFSET*fy))>.012f || !AlcoveMouth(cx,cy,k))continue;
        if(faceX)*faceX=fx;
        if(faceY)*faceY=fy;
        if(approachX)*approachX=cx+.5f+fx;
        if(approachY)*approachY=cy+.5f+fy;
        return 1;
    }
    return 0;
}

static int AlcoveCandidate(int cx,int cy,int k,float ox,float oy){
    if(!AlcoveMouth(cx,cy,k))return 0;
    int ax=cx+alcoveDx[k],ay=cy+alcoveDy[k];
    const CellMeta* a=CellMetaAt(ax,ay);
    const CellMeta* c=CellMetaAt(cx,cy);
    if(a->roomId || c->roomId || (c->flags&CELLFLAG_ROOMWALL))return 0;
    float px=ax+.5f,py=ay+.5f;
    /* Preserve corridor, hatch, exit and spawn clearance. Stay near the
       object's original region so no wholesale resource redistribution. */
    if(Dist2(px,py,ox,oy)>81.f || Dist2(px,py,posX,posY)<4.f ||
       Dist2(px,py,exitX,exitY)<4.f || RoomThemeContains(px,py) ||
       !SpotClear(px,py,.95f,0,-1))return 0;
    return SpotClear(cx+.5f,cy+.5f,1.15f,0,-1);
}

typedef struct {int x,y,k;float d;} AlcoveChoice;
static void SelectAlcove(float ox,float oy,AlcoveChoice* wall,AlcoveChoice* open){
    *wall=(AlcoveChoice){-1,0,0,1e9f};
    *open=*wall;
    for(int cy=2;cy<MAP_HEIGHT-2;cy++)for(int cx=2;cx<MAP_WIDTH-2;cx++)
        for(int k=0;k<4;k++){
            if(!AlcoveCandidate(cx,cy,k,ox,oy))continue;
            float d=Dist2(ox,oy,cx+.5f,cy+.5f);
            AlcoveChoice* c=worldMap[cy][cx]?wall:open;
            if(d<c->d)*c=(AlcoveChoice){cx,cy,k,d};
        }
}
static int PlaceAlcove(float* x,float* y) {
    AlcoveChoice wall,open,c;
    SelectAlcove(*x,*y,&wall,&open);
    /* Prefer making a genuine new cutout when it is near the original
       region. A pre-existing safe blind bay is an equally real recess,
       and lets us honour the maze's existing dead-end budget. */
    c=wall.x>=0 && wall.d<=open.d+9.f?wall:open;
    if(c.x<0)return 0;
    if(worldMap[c.y][c.x]){
        int old=worldMap[c.y][c.x];
        worldMap[c.y][c.x]=0;
        if(!MapTopologyAccepts(MapTopologyMeasure(&worldMap[0][0],MAP_WIDTH,MAP_HEIGHT))){
            worldMap[c.y][c.x]=old;c=open;if(c.x<0)return 0;
        }
    }
    /* Only terrain outside authored rooms is cut. Cell metadata is kept
       neutral exactly as it will be on save/continue. */
    *x=c.x+.5f-ALCOVE_BACK_OFFSET*alcoveDx[c.k];
    *y=c.y+.5f-ALCOVE_BACK_OFFSET*alcoveDy[c.k];
    return 1;
}

static void SpatialLayoutPlaceAlcoves257(void){
    if(!CanityRules256Active() || g_c256.mapGenVersion!=CANITY_MAPGEN_256_ALCOVE ||
       dailyMode || campaignMode || trainingMode || protocolRun.story)return;
    int need=(hideSpotCount*55+50)/100;
    for(int i=0;i<hideSpotCount && need>0;i++){
        HideSpot* h=&hideSpots[i];
        if(!h->active ||
           Env256HideArchetypeFor(ProtocolFloorMaterial(),i)==HIDE_ARCH_MED_BED)continue;
        h->active=0; /* SpotClear must ignore the object being relocated. */
        if(PlaceAlcove(&h->x,&h->y))need--;
        h->active=1;
    }
    int eligible=0;
    for(int i=0;i<containerCount;i++){
        const Container* c=&containers[i];
        if(c->active && !c->mimicShell && !c->mimicHost &&
           c->content!=EVENT_CACHE_CONTENT && !RoomThemeVaultChest(i))eligible++;
    }
    int crates=(eligible*15+50)/100;
    /* Rotate through the original slot order; no loot random draw and no
       systematic relocation of every required key into a side alcove. */
    for(int j=0;j<containerCount&&crates>0;j++){
        int i=(j+(int)((unsigned)roomSeedUsed%(unsigned)containerCount))%containerCount;
        Container* c=&containers[i];
        if(!c->active || c->mimicShell || c->mimicHost ||
           c->content==EVENT_CACHE_CONTENT || RoomThemeVaultChest(i))continue;
        c->active=0;
        if(PlaceAlcove(&c->x,&c->y))crates--;
        c->active=1;
    }
}


/* 258: choose all legal recesses, not a percentage cap. A failed
 * placement is non-destructive and the original object still exists. */
static int NeutralTerrain(int cx,int cy){
    if(VerticalReserved(cx,cy))return 0;
    if(cx<2||cy<2||cx>=MAP_WIDTH-2||cy>=MAP_HEIGHT-2)return 0;
    const CellMeta* c=CellMetaAt(cx,cy);
    return !c->roomId && !(c->flags&CELLFLAG_ROOMWALL);
}

static int DenseActorClear(float x,float y){
    for(int i=0;i<MON_HUNTER_MAX;i++)
        if(monHunters[i].active&&Dist2(x,y,monHunters[i].x,monHunters[i].y)<.81f)return 0;
    for(int i=0;i<LIGHTBEAST_MAX;i++)
        if(lightBeasts[i].active&&Dist2(x,y,lightBeasts[i].x,lightBeasts[i].y)<.81f)return 0;
    return 1;
}

int SpatialLayoutDensePocket(int cx,int cy,int k,int allowCarve,
                             float* x,float* y,float* approachX,float* approachY){
    if(AirReserved(cx,cy))return 0;
    if(g_c256.mapGenVersion!=CANITY_MAPGEN_256_DENSE || k<0 || k>=4 ||
       !NeutralTerrain(cx,cy) || (worldMap[cy][cx]&&!allowCarve) || !AlcoveMouth(cx,cy,k))return 0;
    int ax=cx+alcoveDx[k],ay=cy+alcoveDy[k];
    if(!NeutralTerrain(ax,ay))return 0;
    float px=ax+.5f,py=ay+.5f;
    float tx=cx+.5f-ALCOVE_BACK_OFFSET*alcoveDx[k],ty=cy+.5f-ALCOVE_BACK_OFFSET*alcoveDy[k];
    if(Dist2(px,py,posX,posY)<4.f || Dist2(px,py,exitX,exitY)<4.f ||
       !SpotClear(px,py,.95f,0,-1) || !SpotClear(tx,ty,1.15f,0,-1) ||
       !DenseActorClear(px,py) || !DenseActorClear(tx,ty))return 0;
    if(x)*x=tx;
    if(y)*y=ty;
    if(approachX)*approachX=px;
    if(approachY)*approachY=py;
    return 1;
}

int SpatialLayoutCommitPocket(float x,float y){
    if(g_c256.mapGenVersion!=CANITY_MAPGEN_256_DENSE || !isfinite(x) || !isfinite(y) ||
       x<2||y<2||x>=MAP_WIDTH-2||y>=MAP_HEIGHT-2)return 0;
    int cx=(int)x,cy=(int)y;
    int found=0;
    for(int k=0;k<4;k++){
        float tx,ty;
        if(SpatialLayoutDensePocket(cx,cy,k,1,&tx,&ty,NULL,NULL) &&
           Dist2(x,y,tx,ty)<.0001f){found=1;break;}
    }
    if(!found)return 0;
    if(!worldMap[cy][cx])return 1;
    int before=worldMap[cy][cx];
    worldMap[cy][cx]=0;
    if(MapTopologyAccepts(MapTopologyMeasure(&worldMap[0][0],MAP_WIDTH,MAP_HEIGHT)))return 1;
    worldMap[cy][cx]=before;
    return 0;
}

static void DenseDistanceGrid(float originX,float originY,short dist[MAP_HEIGHT][MAP_WIDTH]){
    int queue[MAP_WIDTH*MAP_HEIGHT],head=0,tail=0;
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)dist[y][x]=-1;
    int sx=(int)originX,sy=(int)originY;
    if(sx<1||sy<1||sx>=MAP_WIDTH-1||sy>=MAP_HEIGHT-1||worldMap[sy][sx]||PropBlocksAt(sx,sy))return;
    dist[sy][sx]=0;queue[tail++]=sy*MAP_WIDTH+sx;
    while(head<tail){
        int n=queue[head++],x=n%MAP_WIDTH,y=n/MAP_WIDTH;
        for(int k=0;k<4;k++){
            int ax=x+alcoveDx[k],ay=y+alcoveDy[k];
            if(ax<1||ay<1||ax>=MAP_WIDTH-1||ay>=MAP_HEIGHT-1||
               dist[ay][ax]>=0||worldMap[ay][ax]||PropBlocksAt(ax,ay))continue;
            dist[ay][ax]=(short)(dist[y][x]+1);queue[tail++]=ay*MAP_WIDTH+ax;
        }
    }
}
static int PickDensePocket(float* x,float* y,float range){
    AlcoveChoice wall={-1,0,0,1e9f},open=wall;
    short distance[MAP_HEIGHT][MAP_WIDTH];
    DenseDistanceGrid(*x,*y,distance);
    for(int cy=2;cy<MAP_HEIGHT-2;cy++)for(int cx=2;cx<MAP_WIDTH-2;cx++){
        if(Dist2(cx+.5f,cy+.5f,*x,*y)>range*range)continue;
        for(int k=0;k<4;k++){
            float tx,ty;
            if(!SpatialLayoutDensePocket(cx,cy,k,1,&tx,&ty,NULL,NULL))continue;
            int road=distance[cy+alcoveDy[k]][cx+alcoveDx[k]];
            if(road<0 || road>(int)(3.f*range))continue;
            float d=Dist2(tx,ty,*x,*y);
            AlcoveChoice* a=worldMap[cy][cx]?&wall:&open;
            if(d<a->d)*a=(AlcoveChoice){cx,cy,k,d};
        }
    }
    /* An existing safe niche saves wall budget; otherwise cut one whole
       blind bay. Limit relocation range to retain regional loot pacing. */
    AlcoveChoice choice=(open.x>=0 && open.d<=wall.d+16.f)?open:wall;
    for(int attempt=0;attempt<2;attempt++){
        if(choice.x<0)return 0;
        float nx=choice.x+.5f-ALCOVE_BACK_OFFSET*alcoveDx[choice.k];
        float ny=choice.y+.5f-ALCOVE_BACK_OFFSET*alcoveDy[choice.k];
        if(SpatialLayoutCommitPocket(nx,ny)){*x=nx;*y=ny;return 1;}
        if(choice.x==open.x&&choice.y==open.y)return 0;
        choice=open;
    }
    return 0;
}

/* When no blind bay can be opened without compromising the maze, use
 * a wall edge in a wider existing side area. Beds need their original
 * full-body clearance, so only crates use a mild wall-side offset. */
static void PickDenseSideArea(float* x,float* y,int isHide){
    static const int dx[4]={1,-1,0,0},dy[4]={0,0,1,-1};
    float best=1e9f,bx=*x,by=*y;
    short distance[MAP_HEIGHT][MAP_WIDTH];
    DenseDistanceGrid(*x,*y,distance);
    for(int cy=2;cy<MAP_HEIGHT-2;cy++)for(int cx=2;cx<MAP_WIDTH-2;cx++){
        if(!NeutralTerrain(cx,cy)||worldMap[cy][cx]||PropBlocksAt(cx,cy))continue;
        if(Dist2(cx+.5f,cy+.5f,*x,*y)>81.f||distance[cy][cx]<0||distance[cy][cx]>27)continue;
        int wall=-1,n=0;
        for(int k=0;k<4;k++){
            if(worldMap[cy+dy[k]][cx+dx[k]]){if(wall<0)wall=k;}
            else if(!PropBlocksAt(cx+dx[k],cy+dy[k]))n++;
        }
        /* Exactly three usable neighbours means a side wall along a wider
           junction/hall; never shift an object onto a one-cell chokepoint. */
        if(wall<0||n<3)continue;
        float offset=isHide?0.f:.14f;
        float tx=cx+.5f+offset*dx[wall],ty=cy+.5f+offset*dy[wall];
        if(Dist2(tx,ty,posX,posY)<4.f||Dist2(tx,ty,exitX,exitY)<4.f ||
           AirReserved((int)tx,(int)ty)||!SpotClear(tx,ty,1.15f,0,-1)||!DenseActorClear(tx,ty))continue;
        float d=Dist2(tx,ty,*x,*y);
        if(d<best){best=d;bx=tx;by=ty;}
    }
    *x=bx;*y=by;
}

static void DensePlaceHideSpots(void){
    for(int i=0;i<hideSpotCount;i++){
        HideSpot* h=&hideSpots[i];
        if(!h->active)continue;
        int bed=Env256HideArchetypeFor(ProtocolFloorMaterial(),i)==HIDE_ARCH_MED_BED;
        h->active=0;
        if(bed || !PickDensePocket(&h->x,&h->y,14.f))PickDenseSideArea(&h->x,&h->y,1);
        h->active=1;
    }
}

static void DensePlaceContainers(void){
    /* Preserve content, lock, vault and mimic identities. Mandatory fuses
       stay relatively close to their assigned regions; ordinary crates can
       use a slightly larger radius to free more of the passage. */
    for(int required=1;required>=0;required--)for(int j=0;j<containerCount;j++){
        int i=(j+(int)((unsigned)roomSeedUsed%(unsigned)containerCount))%containerCount;
        Container* c=&containers[i];
        if(VerticalActive() && c->content==1)continue;
        if(!c->active||c->mimicShell||c->mimicHost||c->content==EVENT_CACHE_CONTENT||
           RoomThemeVaultChest(i)||((c->content==1)!=required))continue;
        c->active=0;
        if(!PickDensePocket(&c->x,&c->y,required?9.f:14.f))PickDenseSideArea(&c->x,&c->y,0);
        c->active=1;
    }
}

void SpatialLayoutPlaceAlcoves(void){
    if(!CanityRules256Active() || dailyMode || campaignMode || trainingMode || protocolRun.story)return;
    if(g_c256.mapGenVersion==CANITY_MAPGEN_256_ALCOVE){SpatialLayoutPlaceAlcoves257();return;}
    if(g_c256.mapGenVersion!=CANITY_MAPGEN_256_DENSE)return;
    /* Hide spots need a full cell, so reserve them before smaller fixtures.
       A breaker is guaranteed before this pass; don't move vaults/hatches or
       the theme's authored control/landmark geometry. */
    DensePlaceHideSpots();
    if(breaker.active && !VerticalActive() && !CircuitPlan(currentLevel)){
        breaker.active=0;
        (void)PickDensePocket(&breaker.x,&breaker.y,9.f);
        breaker.active=1;
    }
    DensePlaceContainers();
    /* Generation only, never while reconstructing anchors on Continue.
       Keep all keys, vault payouts, mimic identities and locked puzzles intact. */
    int cabinets=0;
    for(int j=0;j<containerCount && cabinets<2;j++){
        int i=(j+(unsigned)roomSeedUsed%(unsigned)containerCount)%containerCount;
        Container *c=&containers[i];
        if(c->active && !c->locked && !c->searched && !c->mimicHost && !c->mimicShell &&
           c->content!=1 && c->content>=0 && c->content<=5 && !RoomThemeVaultChest(i)){
            c->lockCode=CABINET_TOP_UNSEARCHED;cabinets++;
        }
    }
}

/* Endless topology modifiers open safe new geometry before object placement.
 * They never erase the original path or touch an authored room boundary. */
static int AnomalyCell(int x,int y){
    return NeutralTerrain(x,y) && (x>4 || y>4);
}

static int AnomalyGridDistance(int sx,int sy,int tx,int ty){
    short distance[MAP_HEIGHT][MAP_WIDTH];
    DenseDistanceGrid(sx+.5f,sy+.5f,distance);
    return distance[ty][tx];
}

static int OpenFractureShortcut(int x,int y){
    if(!AnomalyCell(x,y)||!worldMap[y][x])return 0;
    for(int k=0;k<2;k++){
        int ax=x+alcoveDx[k],ay=y+alcoveDy[k],bx=x-alcoveDx[k],by=y-alcoveDy[k];
        int fx=alcoveDx[k+1],fy=alcoveDy[k+1];
        if(!AnomalyCell(ax,ay)||!AnomalyCell(bx,by)||
           worldMap[ay][ax]||worldMap[by][bx]||PropBlocksAt(ax,ay)||PropBlocksAt(bx,by)||
           !worldMap[y+fy][x+fx]||!worldMap[y-fy][x-fx])continue;
        /* A real alternate path (not merely a widened room) must already
           connect both ends before opening the cut. */
        if(AnomalyGridDistance(ax,ay,bx,by)<8)continue;
        int old=worldMap[y][x];worldMap[y][x]=0;
        if(MapTopologyAccepts(MapTopologyMeasure(&worldMap[0][0],MAP_WIDTH,MAP_HEIGHT)))return 1;
        worldMap[y][x]=old;
    }
    return 0;
}

static int OpenLivingBend(int x,int y){
    if(!AnomalyCell(x,y)||!worldMap[y][x])return 0;
    for(int k=0;k<4;k++){
        if(!AlcoveMouth(x,y,k) || !AnomalyCell(x+alcoveDx[k],y+alcoveDy[k]))continue;
        for(int side=1;side<=3;side+=2){
            int d=(k+side)&3,tx=x+alcoveDx[d],ty=y+alcoveDy[d];
            if(!AnomalyCell(tx,ty)||!worldMap[ty][tx])continue;
            int valid=1;
            for(int q=0;q<4;q++){
                int nx=tx+alcoveDx[q],ny=ty+alcoveDy[q];
                if(nx==x&&ny==y)continue;
                if(!worldMap[ny][nx])valid=0;
            }
            if(!valid)continue;
            int a=worldMap[y][x],b=worldMap[ty][tx];
            worldMap[y][x]=worldMap[ty][tx]=0;
            if(MapTopologyAccepts(MapTopologyMeasure(&worldMap[0][0],MAP_WIDTH,MAP_HEIGHT)))return 1;
            worldMap[y][x]=a;worldMap[ty][tx]=b;
        }
    }
    return 0;
}

/* The DFS lattice often has no pair of safely excavatable cells. A
 * single deep recess still changes the actual living passage without
 * sacrificing the only mandatory route or connecting rooms. */
static int OpenLivingPocket(int x,int y){
    if(!AnomalyCell(x,y)||!worldMap[y][x])return 0;
    for(int k=0;k<4;k++){
        if(!AlcoveMouth(x,y,k) || !AnomalyCell(x+alcoveDx[k],y+alcoveDy[k]))continue;
        int old=worldMap[y][x];worldMap[y][x]=0;
        if(MapTopologyAccepts(MapTopologyMeasure(&worldMap[0][0],MAP_WIDTH,MAP_HEIGHT)))return 1;
        worldMap[y][x]=old;
    }
    return 0;
}

void SpatialLayoutApplyEndlessAnomalies(void){
    if(!CanityRules256Active() || !isEndlessRun || g_c256.mapGenVersion!=CANITY_MAPGEN_256_DENSE)return;
    int fracture=Sys256EndlessHasAnomaly(END_ANOM_FRACTURE_SPACE)?3:0;
    int living=Sys256EndlessHasAnomaly(END_ANOM_LIVING_WALLS)?2:0;
    if(!fracture&&!living)return;
    /* Local deterministic scan, never consumes the loot/actor RNG. */
    unsigned start=((unsigned)roomSeedUsed^(unsigned)currentLevel*2654435761u)%(MAP_WIDTH*MAP_HEIGHT);
    for(unsigned i=0;i<MAP_WIDTH*MAP_HEIGHT&&fracture;i++){
        unsigned id=(start+i)%(MAP_WIDTH*MAP_HEIGHT);
        if(OpenFractureShortcut((int)(id%MAP_WIDTH),(int)(id/MAP_WIDTH)))fracture--;
    }
    for(unsigned i=0;i<MAP_WIDTH*MAP_HEIGHT&&living;i++){
        unsigned id=(start+i)%(MAP_WIDTH*MAP_HEIGHT);
        if(OpenLivingBend((int)(id%MAP_WIDTH),(int)(id/MAP_WIDTH)))living--;
    }
    for(unsigned i=0;i<MAP_WIDTH*MAP_HEIGHT&&living;i++){
        unsigned id=(start+i)%(MAP_WIDTH*MAP_HEIGHT);
        if(OpenLivingPocket((int)(id%MAP_WIDTH),(int)(id/MAP_WIDTH)))living--;
    }
}

static unsigned int HashAnchorUid(int floorSeed, int level, int kind, int slot) {
    unsigned int h = 2166136261u;
    unsigned int v[4] = { (unsigned int)floorSeed, (unsigned int)level,
                          (unsigned int)kind, (unsigned int)slot };
    for (int i = 0; i < 4; i++) {
        h ^= v[i];
        h *= 16777619u;
    }
    return h ? h : 1u;
}

static int HasAdjacentWall(int cx, int cy, float* outYaw) {
    static const int dx[4] = { 1, -1, 0, 0 };
    static const int dy[4] = { 0, 0, 1, -1 };
    static const float yaw[4] = { 180.f, 0.f, 270.f, 90.f };
    for (int k = 0; k < 4; k++) {
        int nx = cx + dx[k], ny = cy + dy[k];
        if (nx >= 0 && ny >= 0 && nx < MAP_WIDTH && ny < MAP_HEIGHT && worldMap[ny][nx]) {
            if (outYaw) *outYaw = yaw[k];
            return 1;
        }
    }
    if (outYaw) *outYaw = 0.f;
    return 0;
}

static int HasSafeWallInset(int cx, int cy, float* outYaw) {
    static const int dx[4] = { 1, -1, 0, 0 };
    static const int dy[4] = { 0, 0, 1, -1 };
    static const float yaw[4] = { 180.f, 0.f, 270.f, 90.f };
    for (int k = 0; k < 4; k++) {
        if (Env256WallInsetBackClear(cx, cy, dx[k], dy[k])) {
            if (outYaw) *outYaw = yaw[k];
            return 1;
        }
    }
    return 0;
}

static void ComputeReachGrid(int reach[MAP_HEIGHT][MAP_WIDTH]) {
    memset(reach, 0, sizeof(int) * MAP_HEIGHT * MAP_WIDTH);
    int sx = (int)posX, sy = (int)posY;
    if (sx < 1 || sy < 1 || sx >= MAP_WIDTH - 1 || sy >= MAP_HEIGHT - 1 || worldMap[sy][sx]) {
        sx = 1; sy = 1;
    }
    if (worldMap[sy][sx]) return;
    static int qx[MAP_WIDTH * MAP_HEIGHT], qy[MAP_WIDTH * MAP_HEIGHT];
    int head = 0, tail = 0;
    reach[sy][sx] = 1;
    qx[tail] = sx; qy[tail] = sy; tail++;
    static const int dx[4] = { 1, -1, 0, 0 };
    static const int dy[4] = { 0, 0, 1, -1 };
    while (head < tail) {
        int cx = qx[head], cy = qy[head]; head++;
        for (int k = 0; k < 4; k++) {
            int nx = cx + dx[k], ny = cy + dy[k];
            if (nx < 1 || ny < 1 || nx >= MAP_WIDTH - 1 || ny >= MAP_HEIGHT - 1) continue;
            if (reach[ny][nx] || worldMap[ny][nx] || PropBlocksAt(nx, ny)) continue;
            reach[ny][nx] = 1;
            qx[tail] = nx; qy[tail] = ny; tail++;
        }
    }
}

static int CellOrNeighbourReachable(const int reach[MAP_HEIGHT][MAP_WIDTH], int cx, int cy) {
    if (cx < 0 || cy < 0 || cx >= MAP_WIDTH || cy >= MAP_HEIGHT) return 0;
    if (reach[cy][cx]) return 1;
    static const int dx[4] = { 1, -1, 0, 0 };
    static const int dy[4] = { 0, 0, 1, -1 };
    for (int k = 0; k < 4; k++) {
        int nx = cx + dx[k], ny = cy + dy[k];
        if (nx >= 0 && ny >= 0 && nx < MAP_WIDTH && ny < MAP_HEIGHT && reach[ny][nx])
            return 1;
    }
    return 0;
}

static void PushAnchor(int floorSeed, int level, int kind, int slot,
                       float x, float y, int mountLayer, int supportKind,
                       float heightM, float yawDeg, int reachable) {
    if (s_anchorCount >= SPATIAL_ANCHOR_MAX) return;
    SpatialAnchor* a = &s_anchors[s_anchorCount++];
    a->uid = HashAnchorUid(floorSeed, level, kind, slot);
    a->kind = kind;
    a->slotIndex = slot;
    a->cellX = (int)x;
    a->cellY = (int)y;
    a->mountLayer = mountLayer;
    a->supportKind = supportKind;
    a->reachable = reachable ? 1 : 0;
    a->x = x;
    a->y = y;
    a->heightM = heightM;
    a->yawDeg = yawDeg;
    a->approachX=x;
    a->approachY=y;
    if(CanityMapGenUsesAlcoves(g_c256.mapGenVersion) &&
       (kind==ANCHOR_CONTAINER || kind==ANCHOR_HIDESPOT ||
       (g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE && kind==ANCHOR_BREAKER))){
        float fx,fy;
        if(SpatialAlcoveGeometryAt(x,y,&fx,&fy,&a->approachX,&a->approachY)){
            a->recess=1;
            solidRecess[a->cellY][a->cellX]=1;
            a->supportKind=SUPPORT_WALL_INSET;
            a->mountLayer=MOUNT_WALL_INSET;
            a->heightM=kind==ANCHOR_HIDESPOT?0.f:kind==ANCHOR_BREAKER?1.25f:1.f;
            a->yawDeg=fx>0?0.f:fy>0?90.f:fx<0?180.f:270.f;
        }
    }
}

void SpatialAnchorReset(void) {
    memset(solidRecess,0,sizeof solidRecess);memset(vaultFace,0,sizeof vaultFace);
    memset(s_anchors, 0, sizeof s_anchors);
    s_anchorCount = 0;
}

void SpatialAnchorRebuildForFloor(int floorSeed, int level) {
    SpatialAnchorReset();
    static int reach[MAP_HEIGHT][MAP_WIDTH];
    ComputeReachGrid(reach);

    for (int i = 0; i < containerCount && i < MAX_CONTAINERS; i++) {
        if (!containers[i].active) continue;
        int cx = (int)containers[i].x, cy = (int)containers[i].y;
        float yaw = 0.f;
        int wall = HasAdjacentWall(cx, cy, &yaw);
        int layer = MOUNT_FLOOR;
        int support = SUPPORT_STANDALONE;
        float h = 0.10f;
        if (CanityRules256Active()) {
            int th = (cx >= 0 && cy >= 0 && cx < MAP_WIDTH && cy < MAP_HEIGHT && cellMeta[cy][cx].roomId)
                ? cellMeta[cy][cx].themeId
                : (roomTheme.active ? roomTheme.theme : 0);
            EnvContainerArchetype arch = Env256ContainerArchetypeFor(th, containers[i].content, i);
            int safeWall = HasSafeWallInset(cx, cy, &yaw);
            if (arch == CONT_ARCH_WALL_SAFE) {
                layer = safeWall ? MOUNT_WALL_INSET : MOUNT_MID_SHELF;
                support = safeWall ? SUPPORT_WALL_INSET : SUPPORT_FURNITURE;
            } else if (wall) {
                static const int wallLayers[4] = { MOUNT_LOW_SHELF, MOUNT_BENCH, MOUNT_MID_SHELF, MOUNT_HIGH_SHELF };
                layer = wallLayers[i & 3];
                support = (layer == MOUNT_WALL_INSET) ? SUPPORT_WALL_INSET : SUPPORT_FURNITURE;
            } else {
                layer = (i % 3 == 0) ? MOUNT_FLOOR : ((i % 3 == 1) ? MOUNT_LOW_SHELF : MOUNT_BENCH);
                support = (layer == MOUNT_FLOOR) ? SUPPORT_STANDALONE : SUPPORT_FURNITURE;
            }
            h = Env256ContainerHeightM(arch, layer);
        } else if (containers[i].content == 11) {
            layer = wall ? MOUNT_WALL_INSET : MOUNT_LOW_SHELF;
            support = wall ? SUPPORT_WALL_INSET : SUPPORT_FURNITURE;
            h = wall ? 1.15f : 0.45f;
        } else if (wall && (i & 1)) {
            layer = MOUNT_BENCH;
            support = SUPPORT_FURNITURE;
            h = 0.85f;
        }
        PushAnchor(floorSeed, level, ANCHOR_CONTAINER, i,
                   containers[i].x, containers[i].y, layer, support, h, yaw,
                   CellOrNeighbourReachable(reach, cx, cy));
    }

    /* New bank sockets are flush against an existing wall, not a new
       hole in the map; the approach stays inside the vault room. */
    for(int i=0;i<s_anchorCount;i++){
        SpatialAnchor *a=&s_anchors[i];Container *c=&containers[a->slotIndex];
        if(c->content!=11 || a->recess || g_c256.mapGenVersion!=CANITY_MAPGEN_256_DENSE)continue;
        for(int k=0;k<4;k++){
            int dx=alcoveDx[k],dy=alcoveDy[k],cx=a->cellX,cy=a->cellY;
            if(cx<1||cy<1||cx>=MAP_WIDTH-1||cy>=MAP_HEIGHT-1||!worldMap[cy+dy][cx+dx])continue;
            float fx=c->x-cx-.5f,fy=c->y-cy-.5f;
            if(fabsf(fx*dx+fy*dy-.475f)>.002f)continue;
            vaultFace[cy][cx]|=(unsigned char)(1u<<k);
            a->flushVault=1;a->supportKind=SUPPORT_WALL_INSET;
            a->mountLayer=MOUNT_WALL_INSET;a->heightM=1.f;a->yawDeg=(float)(((k+2)%4)*90);
            a->approachX=c->x-.59f*dx;a->approachY=c->y-.59f*dy;break;
        }
    }

    for (int i = 0; i < hideSpotCount && i < HIDESPOT_MAX; i++) {
        if (!hideSpots[i].active || AirBooth(i)) continue;
        int cx = (int)hideSpots[i].x, cy = (int)hideSpots[i].y;
        float yaw = 0.f;
        int wall = HasAdjacentWall(cx, cy, &yaw);
        int support = wall ? SUPPORT_WALL_INSET : (hideSpots[i].kind == 1 ? SUPPORT_FURNITURE : SUPPORT_STANDALONE);
        int layer = wall ? MOUNT_WALL_INSET : MOUNT_FLOOR;
        float h = hideSpots[i].kind == 1 ? 0.35f : 0.0f;
        if (CanityRules256Active()) {
            /* 10.1 target split: ~55% wall-inset (back-wall verified), ~30% furniture, ~15% standalone. */
            int bucket = (i * 20) % 100;
            if (bucket < 55 && HasSafeWallInset(cx, cy, &yaw)) {
                support = SUPPORT_WALL_INSET;
                layer = MOUNT_WALL_INSET;
                h = 0.0f;
            } else if (bucket < 85) {
                support = SUPPORT_FURNITURE;
                layer = MOUNT_FLOOR;
                h = hideSpots[i].kind == 1 ? 0.35f : 0.0f;
            } else {
                support = SUPPORT_STANDALONE;
                layer = MOUNT_FLOOR;
                h = 0.0f;
            }
        }
        PushAnchor(floorSeed, level, ANCHOR_HIDESPOT, i,
                   hideSpots[i].x, hideSpots[i].y, layer, support, h, yaw,
                   CellOrNeighbourReachable(reach, cx, cy));
    }

    if (breaker.active) {
        int cx = (int)breaker.x, cy = (int)breaker.y;
        float yaw = 0.f;
        HasAdjacentWall(cx, cy, &yaw);
        PushAnchor(floorSeed, level, ANCHOR_BREAKER, 0,
                   breaker.x, breaker.y, MOUNT_WALL_INSET, SUPPORT_WALL_INSET, 1.25f, yaw,
                   CellOrNeighbourReachable(reach, cx, cy));
    }

    {
        int ex = (int)exitX, ey = (int)exitY;
        float yaw = 0.f;
        HasAdjacentWall(ex, ey, &yaw);
        PushAnchor(floorSeed, level, ANCHOR_EXIT, 0,
                   exitX, exitY, MOUNT_FLOOR, SUPPORT_WALL_INSET, 0.0f, yaw,
                   ex >= 0 && ey >= 0 && ex < MAP_WIDTH && ey < MAP_HEIGHT ? reach[ey][ex] : 0);
    }

    if (roomTheme.active) {
        int lx = (int)roomTheme.landmarkX, ly = (int)roomTheme.landmarkY;
        float yaw = 0.f;
        HasAdjacentWall(lx, ly, &yaw);
        PushAnchor(floorSeed, level, ANCHOR_THEME_CORE, roomTheme.theme,
                   roomTheme.landmarkX, roomTheme.landmarkY, MOUNT_BENCH, SUPPORT_STANDALONE, 0.90f, yaw,
                   CellOrNeighbourReachable(reach, lx, ly));
    }
}

int SpatialAnchorCount(void) { return s_anchorCount; }

const SpatialAnchor* SpatialAnchorAt(int index) {
    return index >= 0 && index < s_anchorCount ? &s_anchors[index] : NULL;
}

const SpatialAnchor* SpatialAnchorFind(int kind, int slotIndex) {
    for (int i = 0; i < s_anchorCount; i++) {
        if (s_anchors[i].kind == kind && s_anchors[i].slotIndex == slotIndex)
            return &s_anchors[i];
    }
    return NULL;
}

int SpatialAnchorAllRequiredReachable(void) {
    int sawBreaker = 0, sawExit = 0;
    for (int i = 0; i < s_anchorCount; i++) {
        const SpatialAnchor* a = &s_anchors[i];
        if (a->kind == ANCHOR_BREAKER) {
            sawBreaker = 1;
            if (!a->reachable) return 0;
        } else if (a->kind == ANCHOR_EXIT) {
            sawExit = 1;
            if (!a->reachable) return 0;
        } else if (a->kind == ANCHOR_CONTAINER) {
            int s = a->slotIndex;
            if (s >= 0 && s < containerCount && containers[s].active &&
                !containers[s].mimicHost && containers[s].content == 1 && !a->reachable)
                return 0;
        } else if (a->kind == ANCHOR_HIDESPOT) {
            if (!a->reachable) return 0;
        }
    }
    return sawBreaker && sawExit;
}

int SpatialAnchorCanInteract(float px, float py, const SpatialAnchor* anchor) {
    if (!anchor || !anchor->reachable) return 0;
    float d2 = Dist2(px, py, anchor->x, anchor->y);
    float maxR = INTERACT_RANGE + 0.35f;
    if (d2 > maxR * maxR) return 0;
    return HasLOS(px, py, anchor->x, anchor->y);
}

#ifdef _WIN32
#include "network/net_room_image.h"
/* Mutable room-owned simulation state; do not include OS handles or profiles. */
void RoomFields_spatial_anchor(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(s_anchorCount); FIELD(s_anchors); FIELD(solidRecess); FIELD(vaultFace);
#undef FIELD
}
#endif
