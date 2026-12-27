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

static SpatialAnchor s_anchors[SPATIAL_ANCHOR_MAX];
static int s_anchorCount = 0;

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

void SpatialLayoutPlaceAlcoves(void){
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
    if(g_c256.mapGenVersion==CANITY_MAPGEN_256_ALCOVE &&
       (kind==ANCHOR_CONTAINER || kind==ANCHOR_HIDESPOT)){
        float fx,fy;
        if(SpatialAlcoveGeometryAt(x,y,&fx,&fy,&a->approachX,&a->approachY)){
            a->recess=1;
            a->supportKind=SUPPORT_WALL_INSET;
            a->mountLayer=MOUNT_WALL_INSET;
            a->heightM=kind==ANCHOR_HIDESPOT?0.f:1.f;
            a->yawDeg=fx>0?0.f:fy>0?90.f:fx<0?180.f:270.f;
        }
    }
}

void SpatialAnchorReset(void) {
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

    for (int i = 0; i < hideSpotCount && i < HIDESPOT_MAX; i++) {
        if (!hideSpots[i].active) continue;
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
