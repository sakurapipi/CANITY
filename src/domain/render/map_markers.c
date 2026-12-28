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
    } else if(ProtocolPeacefulStory()) {
        snprintf(out,capacity,Tr("MAP FREE   HOLD TAB   %s: FULL","地图不耗电  按住 TAB  %s：全屏"),key);
        if(compact)
            snprintf(out,capacity,Tr("FREE %s: FULL","不耗电  %s：全屏"),key);
    } else {
        const float freeSeconds=RoomThemeFreeMapRemaining();
        if(freeSeconds>0) {
            snprintf(out,capacity,Tr("MAP FREE %.1fs / GRID LINK","电网连接：地图免耗电 %.1f 秒"),(double)freeSeconds);
            if(compact)
                snprintf(out,capacity,Tr("MAP FREE %.1fs","地图免耗电 %.1f 秒"),(double)freeSeconds);
        } else {
            const int drain=(int)(RunUpgMapDrainPct()+0.5f);
            snprintf(out,capacity,Tr("MAP  -%d/S   HOLD TAB   %s: FULL","地图每秒耗电 %d  按住 TAB  %s：全屏"),drain,key);
            if(compact)
                snprintf(out,capacity,Tr("-%d/S  %s: FULL","每秒耗电 %d  %s：全屏"),drain,key);
        }
    }
}
void MapStatusText(char* out,unsigned capacity,int fullScreen) {
    MapStatusTextMode(out,capacity,fullScreen,0);
}
unsigned MapIconColor(int kind) {
    static const unsigned colors[MAP_ICON_COUNT]={
        0xFFE3A1,0xFFB65F,0xE1F0FF,0x8CBDFF,0xADFFF0,0xFF7864,
        0xE2BDFF,0x9985B0,0xFFFAD2,0xFF7465,0xFF9B8C,0xFFDA77,0x80F0FF,0xFFEFE0,0xABD1FF,0xFFE8A1,0xF4B265
    };
    return kind>=0 && kind<MAP_ICON_COUNT?colors[kind]:0xFFFFFF;
}
int MapIconPixel(int kind,int x,int y) {
    static const unsigned char glyphs[MAP_ICON_COUNT][5]={
        {31,17,31,17,31}, {14,4,31,4,14}, {4,8,31,2,4},
        {4,14,31,17,21}, {17,17,31,17,17}, {17,10,4,10,17},
        {4,14,27,14,4}, {4,10,17,10,4}, {4,6,31,6,4},
        {0,14,21,14,0}, {31,21,17,10,4},
        {5,6,31,12,20}, {17,10,21,10,17}, {31,21,17,21,31}, {31,17,31,4,14}, {30,17,29,21,31}, {31,17,21,17,31}
    };
    return kind>=0 && kind<MAP_ICON_COUNT && x>=0 && x<5 && y>=0 && y<5 &&
           (glyphs[kind][y]&(1u<<(4-x)));
}
static int Cell(float x,float y,int* cx,int* cy) {
    if(!isfinite(x) || !isfinite(y) || x<0 || y<0 || x>=MAP_WIDTH || y>=MAP_HEIGHT)return 0;
    *cx=(int)x;*cy=(int)y;return 1;
}
#include "vertical258.h"
#include "present_api.h"
static void Mark(unsigned int grid[MAP_HEIGHT][MAP_WIDTH],float x,float y,int kind,int reveal) {
    if(VerticalActive() && (!VHMapCell((int)x,(int)y)))return;
    int gridReveal=RoomThemeMapRevealed();
    int cx,cy;if(!Cell(x,y,&cx,&cy) || (!reveal && !gridReveal && !explored[cy][cx]))return;
    if(VerticalActive() && mapFullScreen && VHMapDeck()!=(int)floorf(VerticalHeight(posX,posY)/STORY_H+.5f)
       && (!explored[cy][cx] || kind==MAP_ICON_THREAT))return;
    grid[cy][cx]|=1u<<kind;
}
static void Glyph(int x,int y,int size,int kind) {
    for(int dy=0;dy<size;dy++)for(int dx=0;dx<size;dx++) {
        /* Pixel-centre sampling keeps small masks symmetric. */
        int gx=(dx*5+2)/size,gy=(dy*5+2)/size;
        PutPixel(x+dx,y+dy,MapIconPixel(kind,gx,gy)?MapIconColor(kind):0x070D14);
    }
}
void DrawMapMarkers(int ox,int oy,int cellSize) {
    unsigned int grid[MAP_HEIGHT][MAP_WIDTH]={{0}};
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
    if(CircuitIndependent()){
        for(int i=0;i<grid257.count;i++)if(CircuitPanelReady(i))
            Mark(grid,grid257.panel[i].x,grid257.panel[i].y,MAP_ICON_BREAKER,0);
    }else if(CircuitGuide(&relayX,&relayY))Mark(grid,relayX,relayY,MAP_ICON_BREAKER,0);
    else if(breaker.active)Mark(grid,breaker.x,breaker.y,MAP_ICON_BREAKER,0);
    if(safeRoom.active)Mark(grid,safeRoom.x,safeRoom.y,MAP_ICON_SAFE,0);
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
    Mark(grid,exitX,exitY,MAP_ICON_EXIT,mission && ProtocolExitReady());
    for(int j=0;j<ECHO_MARK_MAX;j++)if(echoMarkActive[j] && echoMarkT[j]>0) {
        if(echoMarkKind[j]==0)Mark(grid,echoMarkX[j],echoMarkY[j],MAP_ICON_THREAT,1);
        else for(int i=0;i<containerCount;i++)if(containers[i].active && !containers[i].searched &&
            Dist2(containers[i].x,containers[i].y,echoMarkX[j],echoMarkY[j])<.1f) {
            int kind=echoMarkKind[j]==3?MAP_ICON_MIMIC:echoMarkKind[j]==2?MAP_ICON_FUSE:MAP_ICON_CRATE;
            Mark(grid,echoMarkX[j],echoMarkY[j],kind,1);break;
        }
    }
    static const int priority[]={MAP_ICON_RECORD,MAP_ICON_COIL,MAP_ICON_RECEIVER,MAP_ICON_SHUTTER,MAP_ICON_TERMINAL,MAP_ICON_DEVICE,MAP_ICON_EXIT,MAP_ICON_BROKEN,MAP_ICON_THREAT,
        MAP_ICON_CACHE,MAP_ICON_MIMIC,MAP_ICON_HIDE,MAP_ICON_FUSE,MAP_ICON_BREAKER,MAP_ICON_SAFE,MAP_ICON_CRATE,MAP_ICON_SPENT};
    int size=cellSize>=7?cellSize-2:cellSize;if(size>7)size=7;if(size<1)size=1;
    const int finalFuse=InteractionKnownFinalFuse();
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++) {
        unsigned mask=grid[y][x];if(!mask)continue;
        int first=-1,second=-1,count=0;
        for(int i=0;i<MAP_ICON_COUNT;i++)if(mask&(1u<<priority[i])) {
            count++;
            if(first<0)first=priority[i];else if(second<0)second=priority[i];
        }
        int px=ox+x*cellSize,py=oy+y*cellSize;
        const int last=finalFuse>=0 && (int)containers[finalFuse].x==x && (int)containers[finalFuse].y==y;
        if(last && first!=MAP_ICON_FUSE){second=first;first=MAP_ICON_FUSE;}
        if(second>=0 && cellSize>=9) {
            int sub=(cellSize-2)/2;if(sub>5)sub=5;
            Glyph(px,py+(cellSize-sub)/2,sub,first);
            Glyph(px+cellSize-sub-1,py+(cellSize-sub)/2,sub,second);
            if(count>2)PutPixel(px+cellSize-1,py,0xFFFFFF);
        }else {
            Glyph(px+(cellSize-size)/2,py+(cellSize-size)/2,size,first);
            if(second>=0)PutPixel(px+cellSize-1,py,0xFFFFFF); /* Shared-cell badge. */
        }
        /* Warm feet of the last known marker stay inside the cell, even at
           corner-map scales; no blinking or reveal of neighbouring cells. */
        if(last && cellSize>=5){
            PutPixel(px,py+cellSize-1,0xffd469);
            PutPixel(px+cellSize-1,py+cellSize-1,0xffd469);
        }
    }
}
