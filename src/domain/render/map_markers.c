#include "vertical258.h"
#include "field_p4.h"
#include "airlock.h"
#include "event_runtime.h"
#include "interaction.h"
#include "skills.h"
/* One semantic marker per entity, cell-bounded glyphs and no blinking resources. */
#include "map_markers.h"
#include "lang.h"
#include "common.h"
#include "render.h"
#include "map_rooms.h"
#include "room_theme.h"
#include "config_256.h"
#include "hatch.h"
#include "echo_marks.h"
#include "entity.h"
#include "world_api.h"
#include "player_api.h"
#include "protocol.h"
#include "present_api.h"
#include "upgrade_run.h"
/* Translate story identity to a presentation icon in one place. Unknown
   chapters use the generic device glyph instead of indexing past the table. */
static int StoryObjectiveIcon(int story) {
    switch(story) {
        case 1: return MAP_ICON_COIL;
        case 2: return MAP_ICON_RECEIVER;
        case 3: return MAP_ICON_SHUTTER;
        default: return MAP_ICON_DEVICE;
    }
}
unsigned MapLegendIconMask(void) {
    unsigned mask=((1u<<MAP_ICON_COUNT)-1u) &
        ~((1u<<MAP_ICON_COIL)|(1u<<MAP_ICON_RECEIVER)|(1u<<MAP_ICON_SHUTTER)|
          (1u<<MAP_ICON_TERMINAL)|(1u<<MAP_ICON_RECORD));
    if(!VerticalActive())mask&=~((1u<<MAP_ICON_UP)|(1u<<MAP_ICON_DOWN));
    if(!CircuitIsolated())mask&=~(1u<<MAP_ICON_WIRE);
    float ax,ay;if(!FieldP4Marker(&ax,&ay))mask&=~(1u<<MAP_ICON_PATROL);
    if(air.enabled){mask&=~(1u<<MAP_ICON_SAFE);mask|=1u<<MAP_ICON_TERMINAL;}
    if(protocolRun.story) mask|=1u<<MAP_ICON_TERMINAL;
    if(protocolRun.flags&PROTOCOL_MISSIONS) mask|=1u<<StoryObjectiveIcon(protocolRun.story);
    if(ProtocolStoryActive()) mask|=1u<<MAP_ICON_RECORD;
    return mask;
}
void MapStatusTextMode(char* out,unsigned capacity,int fullScreen,int compact) {
    if(!out || !capacity)return;
    const char* key=VkName(g_bindings[ACT_MAP]);
    if(fullScreen) {
        snprintf(out,capacity,Tr("MAP FREE  %s: CLOSE","地图不耗电  %s：关闭"),key);
        if(compact)
            snprintf(out,capacity,Tr("FREE %s: CLOSE","不耗电  %s：关闭"),key);
        else if(AirInside())
            snprintf(out,capacity,Tr("WEST OPEN / NE BOOTH / %s CLOSE","西门开放 / 东北检修柜 / %s 关闭"),key);
        else if(CircuitMasterReady())
            snprintf(out,capacity,Tr("MAIN UNLOCKED  /  %s CLOSE","总闸解锁 / %s 关闭"),key);
        else if(CircuitIsolated() && !breakerOpen)
            snprintf(out,capacity,Tr("RELAYS %d/3  /  %s CLOSE","分闸预压 %d/3 / %s 关闭"),grid257.done,key);
    } else {
        char large[48];snprintf(large,sizeof large,"%s",key);
        float grace=RoomThemeFreeMapRemaining();
        int cost=g_c256.mapDrainElapsed<1.f?2:g_c256.mapDrainElapsed<3.f?5:8;
        if(grace>0 && compact)snprintf(out,capacity,Tr("FREE %.0fs %s +","免费%.0f秒 %s +"),ceilf(grace),large);
        else if(grace>0)snprintf(out,capacity,Tr("FREE %.0fs / %s FULL","免费 %.0f秒 / %s 大图"),ceilf(grace),large);
        else if(compact)snprintf(out,capacity,Tr("-%d/s  %s FULL","-%d/秒  %s 大图"),cost,large);
        else snprintf(out,capacity,Tr("%s MAP / -%d/s / %s FULL","%s 小地图 / -%d电每秒 / %s 大图"),VkName(g_bindings[ACT_MINIMAP]),cost,large);
    }
}
void MapStatusText(char* out,unsigned capacity,int fullScreen) {
    MapStatusTextMode(out,capacity,fullScreen,0);
}
unsigned MapIconColor(int kind) {
    static const unsigned colors[MAP_ICON_COUNT]={
        0xFFD164,0xFF943B,0xFFED51,0x69C5FF,0x66FFCC,0xFF7864,
        0xE2BDFF,0x9985B0,0xACFF56,0xFF5252,0xFF9B8C,0xFFDA77,0x80F0FF,0xFFEFE0,0xABD1FF,0xFFE8A1,0xF4B265,0xffb754,0x65d9d4,0xe5b765,0xe7a94f
    };
    return kind>=0 && kind<MAP_ICON_COUNT?colors[kind]:0xFFFFFF;
}
int MapGlyphEdge(int pitch){int z=(pitch*82+50)/100;return z<9?9:z>27?27:z;}
int MapIconPixel9(int kind,int x,int y){
    static const unsigned short shapes[MAP_ICON_COUNT][9]={
        {0x0,0xfe,0x183,0x101,0x1ff,0x129,0x139,0x101,0x1ff},
        {0x7c,0x7c,0x44,0x54,0x7c,0x54,0x44,0x7c,0x7c},
        {0xc,0x1c,0x38,0x70,0xfe,0x1c,0x38,0x70,0x60},
        {0x10,0x38,0x7c,0xee,0x1c7,0x92,0xba,0xba,0xfe},
        {0xfe,0x82,0xaa,0xaa,0x82,0xba,0x92,0x92,0xfe},
        {0x101,0x183,0xc6,0x6c,0x38,0x6c,0xc6,0x183,0x101},
        {0x38,0xba,0x1ff,0x1c7,0x145,0x1c7,0x1ff,0xba,0x38},
        {0x0,0x7c,0xc6,0x103,0x139,0x181,0xc6,0x7c,0x0},
        {0x1e0,0x120,0x128,0x12c,0x17f,0x12c,0x128,0x120,0x1e0},
        {0x10,0x38,0x38,0x6c,0x6c,0xee,0xfe,0x1ef,0x1ff},
        {0xfe,0x183,0x129,0x101,0x1ff,0x155,0xaa,0x44,0x0},
        {0x38,0x6c,0x44,0x44,0xfe,0xfe,0x38,0x38,0x10},
        {0x101,0x92,0x54,0x10,0x38,0x10,0x10,0x10,0x7c},
        {0x1ff,0x101,0x1ff,0x101,0x1ff,0x101,0x1ff,0x101,0x101},
        {0x1ff,0x101,0x179,0x101,0x1ff,0x10,0x10,0x7c,0xfe},
        {0xfc,0x86,0x83,0xbb,0x83,0xbb,0x83,0x83,0xff},
        {0x7c,0xc6,0x1ff,0x111,0x17d,0x111,0x1ff,0x101,0x1ff},
        {0x10,0x38,0x7c,0xfe,0x38,0x38,0x38,0x0,0xfe},
        {0xfe,0x0,0x38,0x38,0x38,0xfe,0x7c,0x38,0x10},
        {0x1c0,0x140,0x1c0,0x40,0x7c,0x4,0x7,0x5,0x7},
        {0x1c7,0x101,0x10,0x38,0x7c,0x38,0x10,0x101,0x1c7},
    };
    return (unsigned)kind<MAP_ICON_COUNT && (unsigned)x<9 && (unsigned)y<9 && (shapes[kind][y]&(1u<<(8-x)))!=0;
}
int MapIconPixel(int k,int x,int y){return MapIconPixel9(k,x*2,y*2);}
static int Cell(float x,float y,int* cx,int* cy) {
    if(!isfinite(x) || !isfinite(y) || x<0 || y<0 || x>=MAP_WIDTH || y>=MAP_HEIGHT)return 0;
    *cx=(int)x;*cy=(int)y;return 1;
}
#include "vertical258.h"
#include "present_api.h"
#include "visual_p6_wire.h"
static VisualP6Wire routeMemory;
static int routeCapacity(void){return 6*RunUpgMapDrainLevel();}

void VisualP6Restore(const VisualP6Wire *in){
    if(in && VisualP6Validate(in))routeMemory=*in;
    else memset(&routeMemory,0,sizeof routeMemory);
}
static int legalTrailCell(int d,int x,int y){
    if(d<0 || d>=VHDeckCount() || !explored[y][x] || worldMap[y][x])return 0;
    int stair=VerticalStair(x,y),lower=stair>2;
    return stair?(d==lower || d==lower+1):d==VHDeck(x,y);
}
static void pruneTrail(void){
    if(routeMemory.level!=currentLevel || routeMemory.seed!=roomSeedUsed){
        VisualP6Restore(0);routeMemory.level=currentLevel;routeMemory.seed=roomSeedUsed;return;
    }
    for(int d=0;d<3;d++){
        int n=0;
        for(int i=0;i<routeMemory.count[d] && n<routeCapacity();i++){
            uint8_t *p=routeMemory.xy[d][i];
            if(legalTrailCell(d,p[0],p[1])){
                if(n!=i)memcpy(routeMemory.xy[d][n],p,2);
                n++;
            }
        }
        memset(routeMemory.xy[d]+n,0,(18-n)*2);
        routeMemory.count[d]=(uint8_t)n;
    }
}
void VisualP6Capture(VisualP6Wire *out){if(out){pruneTrail();*out=routeMemory;}}
void VisualP6TrackPosition(void){
    int x,y,d,cap=routeCapacity();
    if(!cap || AirInside() || !Cell(posX,posY,&x,&y))return;
    d=(int)floorf(VerticalHeight(posX,posY)/STORY_H+.5f);
    if(!legalTrailCell(d,x,y))return;
    if(routeMemory.level!=currentLevel || routeMemory.seed!=roomSeedUsed)pruneTrail();
    int n=routeMemory.count[d];
    uint8_t (*r)[2]=routeMemory.xy[d];
    if(n && r[0][0]==x && r[0][1]==y)return;
    int i=0;
    while(i<n && (r[i][0]!=x || r[i][1]!=y))++i;
    if(i==n && n<cap)++n;
    if(i>=cap)i=cap-1;
    memmove(r+1,r,i*2);r[0][0]=(uint8_t)x;r[0][1]=(uint8_t)y;
    routeMemory.count[d]=(uint8_t)n;
}
int VisualP6TrailCell(int deck,int x,int y){
    if(deck<0 || deck>=3 || x<0 || y<0 || x>=MAP_WIDTH || y>=MAP_HEIGHT ||
       routeMemory.seed!=roomSeedUsed || routeMemory.level!=currentLevel || !legalTrailCell(deck,x,y))return 0;
    for(int i=0;i<routeMemory.count[deck] && i<routeCapacity();i++)
        if(routeMemory.xy[deck][i][0]==x && routeMemory.xy[deck][i][1]==y)return 1+i;
    return 0;
}
/* Route planning is a transient optical overlay. Re-evaluate each drawing
   instead of mutating explored, caching stale gates or charging a second fee. */
int MapBeaconRoute(unsigned char route[MAP_HEIGHT][MAP_WIDTH]){
    memset(route,0,MAP_WIDTH*MAP_HEIGHT);
    if(!RoomThemeMapRevealed() || RoomThemeEventRemaining()<=25.f || AirInside())return 0;
    const int d=(int)floorf(VerticalHeight(posX,posY)/STORY_H+.5f);
    if(VHMapDeck()!=d)return 0;
    int x,y;if(!Cell(posX,posY,&x,&y))return -1;
    int start=y*MAP_WIDTH+x;
    short prev[MAP_WIDTH*MAP_HEIGHT],queue[MAP_WIDTH*MAP_HEIGHT];
    for(int i=0;i<MAP_WIDTH*MAP_HEIGHT;i++)prev[i]=-1;
    int n=1,head=0;
    queue[0]=(short)start;prev[start]=(short)start;
    static const int dx[]={1,0,-1,0},dy[]={0,1,0,-1};
    while(head<n){
        int a=queue[head++],ax=a%MAP_WIDTH,ay=a/MAP_WIDTH;
        for(int c=0;c<4;c++){
            int bx=ax+dx[c],by=ay+dy[c];
            if(bx<0 || by<0 || bx>=MAP_WIDTH || by>=MAP_HEIGHT ||
               !VHMapCell(bx,by) || worldMap[by][bx])continue;
            int b=by*MAP_WIDTH+bx;
            if(prev[b]>=0 || Blocked(bx+.5f,by+.5f))continue;
            prev[b]=(short)a;queue[n++]=(short)b;
        }
    }
    unsigned char wants[MAP_WIDTH*MAP_HEIGHT]={0};int otherDecks=0;
    FloorObjective objective=CircuitObjective();
    if(objective.kind==FLOOR_OBJ_EXIT && Cell(exitX,exitY,&x,&y)){
        wants[y*MAP_WIDTH+x]=1;otherDecks|=1<<VHDeck(x,y);
    }else if(objective.kind==FLOOR_OBJ_CIRCUIT && !CircuitMasterReady() && CircuitIndependent()){
        for(int i=0;i<grid257.count;i++)if(!CircuitPanelDone(i) && CircuitDiscovered(i) &&
              Cell(grid257.panel[i].x,grid257.panel[i].y,&x,&y)){
            wants[y*MAP_WIDTH+x]=1;otherDecks|=1<<VHDeck(x,y);
        }
    }else if((fusesHeld>=fusesNeeded || CircuitMasterReady()) && breaker.active && Cell(breaker.x,breaker.y,&x,&y)){
        wants[y*MAP_WIDTH+x]=1;otherDecks|=1<<VHDeck(x,y);
    }else{
        for(int i=0;i<containerCount;i++)if(containers[i].active && !containers[i].searched &&
            containers[i].content==1 && Cell(containers[i].x,containers[i].y,&x,&y)){
            wants[y*MAP_WIDTH+x]=1;otherDecks|=1<<VHDeck(x,y);
        }
    }
    int goal=-1;
    /* Pick shortest legal path to a main target; if it is itself a fixture
       obstacle, stop at the adjacent cell. Do not advertise other-storey loot. */
    for(int i=0;i<n && goal<0;i++){
        int a=queue[i],ax=a%MAP_WIDTH,ay=a/MAP_WIDTH;
        if(wants[a] && VHDeck(ax,ay)==d){goal=a;break;}
        for(int c=0;c<4;c++){
            int bx=ax+dx[c],by=ay+dy[c];
            if(bx<0 || by<0 || bx>=MAP_WIDTH || by>=MAP_HEIGHT)continue;
            int b=by*MAP_WIDTH+bx;
            if(wants[b] && VHDeck(bx,by)==d && prev[b]<0){
                goal=a;break;
            }
        }
    }
    if(goal<0 && (otherDecks&~(1<<d))!=0){
        for(int i=0;i<n;i++){
            int a=queue[i],ax=a%MAP_WIDTH,ay=a/MAP_WIDTH,st=VerticalStair(ax,ay);
            if(!st)continue;
            int lower=st>2;
            if((d==lower && (otherDecks>>d)>1) || (d==lower+1 && (otherDecks&((1<<d)-1))!=0)){
                goal=a;break;
            }
        }
    }
    if(goal<0)return -1;
    while(goal!=start){route[goal/MAP_WIDTH][goal%MAP_WIDTH]=1;goal=prev[goal];}
    route[start/MAP_WIDTH][start%MAP_WIDTH]=1;
    return 1;
}
static void Mark(unsigned int grid[MAP_HEIGHT][MAP_WIDTH],float x,float y,int kind,int reveal) {
    if(VerticalActive() && (!VHMapCell((int)x,(int)y)))return;
    int gridReveal=RoomThemeMapRevealed();
    int cx,cy;if(!Cell(x,y,&cx,&cy) || (!reveal && !gridReveal && !explored[cy][cx]))return;
    if(VerticalActive() && mapFullScreen && VHMapDeck()!=(int)floorf(VerticalHeight(posX,posY)/STORY_H+.5f)
       && ((!explored[cy][cx] && !(kind==MAP_ICON_BREAKER && CircuitMasterReady())) ||
           kind==MAP_ICON_THREAT))return;
    grid[cy][cx]|=1u<<kind;
}
static void Glyph(int x,int y,int size,int kind) {
    if(size>=8)for(int i=0;i<size;i++){
        if(x>0)PutPixel(x-1,y+i,0x060910);
        if(y>0)PutPixel(x+i,y-1,0x060910);
        if(x+size<renderW)PutPixel(x+size,y+i,0x060910);
        if(y+size<renderH)PutPixel(x+i,y+size,0x060910);
    }
    for(int dy=0;dy<size;dy++)for(int dx=0;dx<size;dx++) {
        /* Pixel-centre sampling keeps small masks symmetric. */
        int gx=((2*dx+1)*9)/(2*size),gy=((2*dy+1)*9)/(2*size);
        PutPixel(x+dx,y+dy,MapIconPixel9(kind,gx,gy)?MapIconColor(kind):0x070D14);
    }
}
void DrawMapMarkers(int ox,int oy,int cellSize) {
    unsigned int grid[MAP_HEIGHT][MAP_WIDTH]={{0}};
    MapFootprint footprint;MapActiveBounds(VHMapDeck(),&footprint);
    for(int i=0;i<containerCount;i++) {
        Container* c=&containers[i];
        if(!c->active || c->searched)continue;
        if(levelEvent==EV_SUPPLY && c->content==EVENT_CACHE_CONTENT) {
            int x=(int)c->x,y=(int)c->y;
            if((unsigned)x<MAP_WIDTH && (unsigned)y<MAP_HEIGHT && explored[y][x])
                Mark(grid,c->x,c->y,MAP_ICON_CACHE,0);
            continue;
        }
        int kind=c->content==1?MAP_ICON_FUSE:MAP_ICON_CRATE;
        /* Echo is an alternate observation of this same crate, not another icon. */
        for(int j=0;j<ECHO_MARK_MAX;j++)if(echoMarkActive[j] && echoMarkT[j]>0 && echoMarkKind[j]!=0 &&
            Dist2(c->x,c->y,echoMarkX[j],echoMarkY[j])<.1f) {
            kind=echoMarkKind[j]==3?MAP_ICON_MIMIC:echoMarkKind[j]==2?MAP_ICON_FUSE:MAP_ICON_CRATE;break;
        }
        Mark(grid,c->x,c->y,kind,0);
    }
    float relayX,relayY;
    float jobX=0,jobY=0;
    int hasOrder=FieldP4Marker(&jobX,&jobY);
    if(hasOrder)Mark(grid,jobX,jobY,MAP_ICON_PATROL,0);
    if(CircuitMasterReady())Mark(grid,breaker.x,breaker.y,MAP_ICON_BREAKER,1);
    else if(CircuitIndependent()){
        for(int i=0;i<grid257.count;i++)if(CircuitPanelReady(i) && CircuitDiscovered(i))
            Mark(grid,grid257.panel[i].x,grid257.panel[i].y,MAP_ICON_BREAKER,0);
    }else if(CircuitGuide(&relayX,&relayY))Mark(grid,relayX,relayY,MAP_ICON_BREAKER,0);
    else if(breaker.active)Mark(grid,breaker.x,breaker.y,MAP_ICON_BREAKER,0);
    if(!air.enabled && safeRoom.active)Mark(grid,safeRoom.x,safeRoom.y,MAP_ICON_SAFE,0);
    int coverRank=SkillClampRank(SK_BREATH,skillRank[SK_BREATH]);
    float range=2+2*coverRank;
    for(int i=0;i<hideSpotCount;i++)if(hideSpots[i].active) {
        int reveal=coverRank>0 && Dist2(posX,posY,hideSpots[i].x,hideSpots[i].y)<=range*range;
        Mark(grid,hideSpots[i].x,hideSpots[i].y,hideSpots[i].broken?MAP_ICON_BROKEN:MAP_ICON_HIDE,reveal);
    }
    for(int i=0;i<hatchCount;i++)if(hatches[i].active) {
        int spent=hatches[i].state==HATCH_FIRED || hatches[i].state==HATCH_OPEN;
        Mark(grid,hatches[i].x,hatches[i].y,spent?MAP_ICON_SPENT:MAP_ICON_DEVICE,0);
    }
    int mission=(protocolRun.flags&PROTOCOL_MISSIONS)!=0;
    for (int id=0;id<PROTOCOL_DEVICE_COUNT;id++) {
        float x,y;
        if (id==PROTOCOL_TRACE || !ProtocolProp(id,&x,&y)) continue;
        int icon=id==PROTOCOL_TERMINAL?MAP_ICON_TERMINAL:MAP_ICON_DEVICE;
        if (mission && id==PROTOCOL_EVIDENCE)
            icon=StoryObjectiveIcon(protocolRun.story);
        float tx,ty;
        int show=mission && ProtocolTarget(&tx,&ty) && Dist2(tx,ty,x,y)<.01f;
        if (mission && id==PROTOCOL_RELAY) icon=MAP_ICON_RECORD;
        Mark(grid,x,y,icon,show);
    }
    Mark(grid,exitX,exitY,MAP_ICON_EXIT,(mission && ProtocolExitReady()) || (AirHasAnnex() && breakerOpen));
    if(air.enabled && !AirInside()){
        AirDoor portal;
        if(AirGetDoor(1,&portal))Mark(grid,portal.x,portal.y,MAP_ICON_TERMINAL,0);
    }
    if(AirInside() && AirNative()){
        int a,b;AirDockOrigin(&a,&b);
        Mark(grid,a+1.3f,b+3.54f,MAP_ICON_DEVICE,1);
        Mark(grid,a+3.5f,b+3.7f,MAP_ICON_TERMINAL,1);
        for(int i=0;i<hideSpotCount;i++)if(AirBooth(i))
            Mark(grid,hideSpots[i].x,hideSpots[i].y,hideSpots[i].broken?MAP_ICON_BROKEN:MAP_ICON_HIDE,1);
    }
    for(int j=0;j<ECHO_MARK_MAX;j++)if(echoMarkActive[j] && echoMarkT[j]>0) {
        if(echoMarkKind[j]==0)Mark(grid,echoMarkX[j],echoMarkY[j],MAP_ICON_THREAT,1);
        else for(int i=0;i<containerCount;i++)if(containers[i].active && !containers[i].searched &&
            Dist2(containers[i].x,containers[i].y,echoMarkX[j],echoMarkY[j])<.1f) {
            int kind=echoMarkKind[j]==3?MAP_ICON_MIMIC:echoMarkKind[j]==2?MAP_ICON_FUSE:MAP_ICON_CRATE;
            Mark(grid,echoMarkX[j],echoMarkY[j],kind,1);break;
        }
    }
    static const int priority[]={MAP_ICON_EXIT,MAP_ICON_COIL,MAP_ICON_RECEIVER,MAP_ICON_SHUTTER,MAP_ICON_RECORD,MAP_ICON_THREAT,MAP_ICON_MIMIC,MAP_ICON_UP,MAP_ICON_DOWN,MAP_ICON_TERMINAL,MAP_ICON_BREAKER,MAP_ICON_FUSE,MAP_ICON_DEVICE,MAP_ICON_PATROL,MAP_ICON_WIRE,MAP_ICON_CACHE,MAP_ICON_BROKEN,MAP_ICON_HIDE,MAP_ICON_SAFE,MAP_ICON_CRATE,MAP_ICON_SPENT};
    int screenPitch=(cellSize*winW+renderW/2)/renderW;
    int size=(MapGlyphEdge(screenPitch)*renderW+winW/2)/winW;if(size<1)size=1;
    const int finalFuse=InteractionKnownFinalFuse();
    for(int pass=MAP_ICON_COUNT-1;pass>=0;pass--)
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++) {
        unsigned mask=grid[y][x];if(!mask || !footprint.cell[y][x])continue;
        int first=-1,second=-1,count=0;
        for(int i=0;i<MAP_ICON_COUNT;i++)if(mask&(1u<<priority[i])) {
            count++;
            if(first<0)first=priority[i];else if(second<0)second=priority[i];
        }
        int px=ox+x*cellSize,py=oy+y*cellSize;
        const int last=finalFuse>=0 && (int)containers[finalFuse].x==x && (int)containers[finalFuse].y==y;
        if(last && first!=MAP_ICON_EXIT && first!=MAP_ICON_FUSE){second=first;first=MAP_ICON_FUSE;}
        if(first!=priority[pass])continue; /* Least important first: exit and task win overlaps. */
        if(mapFullScreen && second>=0 && cellSize>=16) {
            int sub=(cellSize-2)/2;if(sub>5)sub=5;
            Glyph(px,py+(cellSize-sub)/2,sub,first);
            Glyph(px+cellSize-sub-1,py+(cellSize-sub)/2,sub,second);
            if(count>2)PutPixel(px+cellSize-1,py,0xFFFFFF);
        }else {
            Glyph(px+(cellSize-size)/2,py+(cellSize-size)/2,size,first);
            if(second>=0)PutPixel(px+cellSize-1,py,0xFFFFFF); /* Shared-cell badge. */
        }
        if(hasOrder && (mask&(1u<<MAP_ICON_PATROL)) && (int)jobX==x && (int)jobY==y && cellSize>=4){
            /* Amber top corners distinguish the order without hiding a fuse. */
            for(int d=0;d<2;d++){
                PutPixel(px+d,py,0xffbd67);PutPixel(px+cellSize-1-d,py,0xffbd67);
                PutPixel(px,py+d,0xffbd67);PutPixel(px+cellSize-1,py+d,0xffbd67);
            }
        }
        /* Warm feet of the last known marker stay inside the cell, even at
           corner-map scales; no blinking or reveal of neighbouring cells. */
        if(last && cellSize>=5){
            PutPixel(px,py+cellSize-1,0xffd469);
            PutPixel(px+cellSize-1,py+cellSize-1,0xffd469);
        }
    }
}
