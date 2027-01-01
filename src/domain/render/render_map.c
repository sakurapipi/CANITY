#include "ui_text.h"
#include "ui_theme.h"
#include "field_p4.h"
#include "visual_p6_wire.h"
#include "airlock.h"
#include "vertical258.h"
#include "ui_field_style.h"
#include "room_theme.h"
/* 2026-11-16：从 render.c 拆出的**地图渲染**（域内解耦，行为不变）。
   为什么单独成文件：render.c 已到 4200 行，超出模块预算（2500）；
   地图/图例这一簇只依赖公共绘制 API 与 MAP_* 常量，边界干净，
   是风险最低的第一块。
   S3/S4：本文件不拥有任何全局状态，只读 explored/mapFullScreen 等既有符号。 */
#include "common.h"
#include "render.h"
#include "events.h"
#include "ui.h"
#include "ui_text.h"
#include "map_rooms.h"
#include "hatch.h"
#include "player_api.h"
#include "tactical_tools.h"
#include "world_api.h"
#include "lang.h"
#include "state.h"
#include "plat.h"
#include "present_api.h"
#include "echo_marks.h"
#include "map_markers.h"

/* 原来定义在 render.c 里的小地图格子尺寸；随本簇一起搬过来。 */
#define MAP_CORNER_CELL 8

static const struct {int kind;const char* en;const char* zh;} items[]={
    {-1,"YOU","你"}, {MAP_ICON_EXIT,"EXIT","出口"},
    {MAP_ICON_COIL,"DISPATCH COIL","调度线圈"}, {MAP_ICON_RECEIVER,"WITNESS RECEIVER","证词接收器"},
    {MAP_ICON_SHUTTER,"PRESSURE SHUTTER","泄压闸"}, {MAP_ICON_TERMINAL,"TERMINAL","剧情终端"}, {MAP_ICON_RECORD,"EVIDENCE","关键证据"},
    {MAP_ICON_CRATE,"CHEST","宝箱"}, {MAP_ICON_FUSE,"FUSE CHEST","保险丝箱"},
    {MAP_ICON_BREAKER,"BREAKER","配电箱"}, {MAP_ICON_SAFE,"SAFE ROOM","安全屋"},
    {MAP_ICON_HIDE,"HIDING SPOT","藏身点"}, {MAP_ICON_BROKEN,"BROKEN HIDING SPOT","损坏藏身点"},
    {MAP_ICON_DEVICE,"ROOM DEVICE","主题装置"}, {MAP_ICON_SPENT,"DEVICE USED","装置已使用"},
    {MAP_ICON_THREAT,"ECHO THREAT","回声威胁"}, {MAP_ICON_MIMIC,"MIMIC","宝箱怪"},{MAP_ICON_CACHE,"SUPPLY CACHE","异常补给"},{MAP_ICON_UP,"STAIRS UP","上行楼梯"},{MAP_ICON_DOWN,"STAIRS DOWN","下行楼梯"},{MAP_ICON_WIRE,"FEEDER CABLE","分闸线路"},{MAP_ICON_PATROL,"PATROL ORDER","巡检目标"}
};

static int LegendWidth(void){
    int widest=0;
    const unsigned visible=MapLegendIconMask();
    for(unsigned i=0;i<sizeof(items)/sizeof(items[0]);i++){
        if(items[i].kind>=0 && !(visible&(1u<<items[i].kind)))continue;
        int w=UiRoleWidth(Tr(items[i].en,items[i].zh),UI_FONT_META);
        if(w>widest)widest=w;
    }
    int ideal=widest+UIS(30);
    return ideal<winW/3?ideal:winW/3;
}
static void DrawMapLegend(void) {
    int indices[sizeof(items)/sizeof(items[0])],count=0;
    const unsigned visible=MapLegendIconMask();
    for(unsigned i=0;i<sizeof(items)/sizeof(items[0]);i++){
        if(items[i].kind>=0 && !(visible&(1u<<items[i].kind)))continue;
        indices[count++]=(int)i;
    }
    int width=LegendWidth(),row=UiRoleHeight(UI_FONT_META)+UIS(4);
    int height=row*(count+1)+UIS(14);
    int x=winW-width-UIS(8),y=(winH-height)/2;
    if(y<UIS(6))y=UIS(6);
    UiFieldPlate(x,y,x+width,y+height,0);
    for(int ri=0;ri<count;ri++){
        int i=indices[ri],ix=x+UIS(5),iy=y+UIS(6)+ri*row;
        unsigned color=items[i].kind<0?0x78d6c5:MapIconColor(items[i].kind);
        int edge=UiRoleHeight(UI_FONT_META)*3/4;if(edge<9)edge=9;
        for(int gy=0;gy<edge;gy++)for(int gx=0;gx<edge;gx++){
            int mx=gx*9/edge,my=gy*9/edge;
            if(items[i].kind<0?(mx==4 || my==4):MapIconPixel9(items[i].kind,mx,my))
                BlendRectWin(ix+gx,iy+gy,ix+gx+1,iy+gy+1,color,1);
        }
        UiRoleText(x+UIS(6)+edge,iy,Tr(items[i].en,items[i].zh),UI_INK,UI_FONT_META);
    }
    UiRoleText(x+UIS(6),y+UIS(6)+count*row,Tr("WHITE: SHARED","白点：同格"),UI_INK_DIM,UI_FONT_META);
}

/* Window-pixel gutters are shared with the event card. All terrain, glyphs
   and player positions then use a single backing-pixel atlas transform. */
int MapEventLaneWidth(void){
    return EventDefinition(levelEvent)?winW*24/100:0;
}
/* The atlas is a drawing of the actual sector, not of its allocation.
   Never include an external chamber's local coordinates in this rectangle. */
void MapActiveBounds(int deck,MapFootprint *f){
    memset(f,0,sizeof *f);
    int span=AirSpan();if(span<1 || span>MAP_WIDTH || span>MAP_HEIGHT)span=MAP_WIDTH<MAP_HEIGHT?MAP_WIDTH:MAP_HEIGHT;
    if(!VerticalActive()){
        f->right=f->bottom=span;
        for(int y=0;y<span;y++)for(int x=0;x<span;x++)
            f->cell[y][x]=(x==0 || y==0 || x==span-1 || y==span-1)?2:1;
        return;
    }
    f->left=MAP_WIDTH;f->top=MAP_HEIGHT;
    for(int y=0;y<span;y++)for(int x=0;x<span;x++){
        int st=VerticalStair(x,y),lower=st>2;
        if(worldMap[y][x] || (st?(deck!=lower && deck!=lower+1):VHDeck(x,y)!=deck))continue;
        f->cell[y][x]=1;
        for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){
            int xx=x+i,yy=y+j;
            if(xx<0 || yy<0 || xx>=span || yy>=span)continue;
            if(worldMap[yy][xx])f->cell[yy][xx]=2;
        }
    }
    for(int y=0;y<span;y++)for(int x=0;x<span;x++)if(f->cell[y][x]){
        if(x<f->left)f->left=x;
        if(y<f->top)f->top=y;
        if(x>=f->right)f->right=x+1;
        if(y>=f->bottom)f->bottom=y+1;
    }
    if(f->right<=f->left || f->bottom<=f->top){f->left=f->top=f->right=f->bottom=0;}
}
int MapGridPitch(int full,int w,int h){
    if(full){int usable=h*78/100;return (w<usable?w:usable)/36;}
    return winW>0?(UIS(6)*renderW+winW/2)/winW:0;
}
/* Map cells use a small fixed palette. Clip once per rectangle and look
   up the original floating point blend for each possible destination byte.
   The background and cell passes stay separate to retain both truncations. */
typedef struct {
    unsigned color;
    float alpha;
    unsigned char r[256],g[256],b[256];
} MapTint;
static const MapTint *MapTintFor(unsigned color,float alpha){
    static MapTint palette[12];
    static unsigned used,next;
    for(unsigned i=0;i<used;i++)
        if(palette[i].color==color && palette[i].alpha==alpha)return &palette[i];
    MapTint *t=&palette[next];
    next=(next+1)%12;
    if(used<12)++used;
    t->color=color;t->alpha=alpha;
    for(int i=0;i<256;i++){
        float bg=i*(1.f-alpha);
        t->r[i]=(unsigned char)(((color>>16)&255)*alpha+bg);
        t->g[i]=(unsigned char)(((color>>8)&255)*alpha+bg);
        t->b[i]=(unsigned char)((color&255)*alpha+bg);
    }
    return t;
}
static void MapTintRect(int x,int y,int width,int height,unsigned color,float alpha){
    int right=x+width,bottom=y+height;
    if(right>renderW)right=renderW;
    if(bottom>renderH)bottom=renderH;
    if(x<0)x=0;
    if(y<0)y=0;
    if(right<=x || bottom<=y)return;
    const MapTint *t=MapTintFor(color,alpha);
    for(;y<bottom;y++){
        unsigned *p=pixels+(size_t)y*renderW;
        for(int i=x;i<right;i++){
            unsigned c=p[i];
            p[i]=(t->r[(c>>16)&255]<<16)|(t->g[(c>>8)&255]<<8)|t->b[c&255];
        }
    }
}
void RenderMap(void) {
    int cellSize, mapW, mapH, mapStartX, mapStartY;
    int x0=0,y0=0,x1=MAP_WIDTH,y1=MAP_HEIGHT;
    int left=0,right=winW,bar=0;
    if(!pixels || renderW<=0 || renderH<=0 || winW<=0 || winH<=0)return;
    MapFootprint footprint;MapActiveBounds(VHMapDeck(),&footprint);
    x0=footprint.left;y0=footprint.top;x1=footprint.right;y1=footprint.bottom;
    if(x1<=x0 || y1<=y0)return;
    if (mapFullScreen) {
        left=MapEventLaneWidth()+UIS(6);
        right=winW-LegendWidth()-UIS(16);
        bar=UIS(40);
        if(bar<winH/18)bar=winH/18;
        if(bar>winH/8)bar=winH/8;
        int begin=left*renderW/winW,end=right*renderW/winW;
        int header=(bar+UIS(8))*renderH/winH;
        cellSize=MapGridPitch(1,end-begin,renderH-header);
        if(cellSize<1)return;
        mapW=(x1-x0)*cellSize;mapH=(y1-y0)*cellSize;
        mapStartX=begin+(end-begin-mapW)/2;
        mapStartY=header+(renderH-header-mapH)/2;
    } else {
        /* This is the corner map in a fullscreen window, not the separate
         * fullscreen map screen. Keep the same world cells/markers and anchor. */
        cellSize=MapGridPitch(0,0,0);if(cellSize<1)cellSize=1;
        const int margin=(UIS(14)*renderW+winW-1)/winW;
        const int hasRack=hudDetail>=1 && InventoryCount(throwSelected)>0;
        const int band=UIS(hasRack?240:152);
        const int uiBandTop=renderH-(band*renderH+winH-1)/winH;
        mapW=(x1-x0)*cellSize;mapH=(y1-y0)*cellSize;
        mapStartX=renderW-mapW-margin;
        mapStartY=uiBandTop-mapH;if(mapStartY<0)mapStartY=0;

    }

    const int originX=mapStartX-x0*cellSize,originY=mapStartY-y0*cellSize;
    const int field=UiFieldCombine();
    int gridReveal=RoomThemeMapRevealed() && (!VerticalActive() ||
        VHMapDeck()==(int)floorf(VerticalHeight(posX,posY)/STORY_H+.5f));
    unsigned knownStairs=0,knownUp=0,knownDown=0;
    if(mapFullScreen && VerticalActive()){
        for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){
            int id=VerticalStair(x,y);
            if(!id || !VHMapCell(x,y))continue;
            if(explored[y][x] || gridReveal)knownStairs|=1u<<id;
            if(explored[y][x]){
                float height=VerticalHeight(x+.5f,y+.5f)/STORY_H-(id>2);
                if(height>.80f)knownUp|=1u<<id;
                if(height<.20f)knownDown|=1u<<id;
            }
        }
    }
    unsigned char beacon[MAP_HEIGHT][MAP_WIDTH];
    int beaconState=MapBeaconRoute(beacon);
    for (int y = y0; y < y1; y++) {
        for (int x = x0; x < x1; x++) {
            if(!footprint.cell[y][x])continue;
            unsigned int color = 0;
            float alpha = 0.8f;
            if (!gridReveal && explored[y][x] == 0) { color = 0x00050505; alpha = 0.95f; }
            else {
                if (worldMap[y][x] == 1) color = gridReveal?UI_FIELD_EDGE:0x00888888;
                else if (gridReveal) { color = 0x00214657; alpha = .8f; }
                else { color = 0x00000000; alpha = 0.3f; }
            }
            int stair=VerticalStair(x,y);
            if(stair && (explored[y][x] || gridReveal || (knownStairs&(1u<<stair)))){
                color=stair%2?0xffb754:0x65d9d4;alpha=.97f;
            }
            int bx = originX + x * cellSize, by = originY + y * cellSize;
            int fill=(stair && (knownStairs&(1u<<stair)) && VHMapCell(x,y)) || cellSize<3?cellSize:cellSize-1;
            MapTintRect(bx,by,fill,fill,color,alpha);
            if(x==x0 || !footprint.cell[y][x-1])MapTintRect(bx,by,1,cellSize,0x70583e,1);
            if(y==y0 || !footprint.cell[y-1][x])MapTintRect(bx,by,cellSize,1,0x70583e,1);
            if(x+1==x1 || !footprint.cell[y][x+1])MapTintRect(bx+cellSize-1,by,1,cellSize,0x70583e,1);
            if(y+1==y1 || !footprint.cell[y+1][x])MapTintRect(bx,by+cellSize-1,cellSize,1,0x70583e,1);
            if(beaconState>0 && beacon[y][x]){
                int mark=cellSize*2/3;if(mark<1)mark=1;
                MapTintRect(bx+(cellSize-mark)/2,by+(cellSize-mark)/2,mark,mark,0x78d6c5,.8f);
            }
            int age=VisualP6TrailCell(VHMapDeck(),x,y);
            if(age && cellSize>=3){
                int size=cellSize/4;if(size<1)size=1;
                MapTintRect(bx+(cellSize-size)/2,by+(cellSize-size)/2,size,size,0xceae7e,.83f-.018f*age);
            }
            /* Trace only cable segments the player has actually explored.
               Half-edges are clipped to the map cell, under icons and actors. */
            if(CircuitIsolated() && cellSize>=3 && explored[y][x] && VHMapCell(x,y)){
                static const int ux[4]={1,0,-1,0},uy[4]={0,1,0,-1};
                int mid=cellSize/2;
                for(int side=0;side<4;side++){
                    unsigned wires=CircuitWireMask(x,y,side);
                    int nx=x+ux[side],ny=y+uy[side];
                    if(!wires || nx<0 || ny<0 || nx>=MAP_WIDTH || ny>=MAP_HEIGHT ||
                       !VHMapCell(nx,ny) || !explored[ny][nx])continue;
                    int line=(wires&1)?0:(wires&2)?1:2;
                    unsigned ink=CircuitPanelDone(line)?0x538979:CircuitWireColor(line);
                    int left=ux[side]<0?0:mid,top=uy[side]<0?0:mid;
                    int width=ux[side]?((ux[side]<0)?mid+1:cellSize-mid):1;
                    int height=uy[side]?((uy[side]<0)?mid+1:cellSize-mid):1;
                    MapTintRect(bx+left,by+top,width,height,ink,.84f);
                }
            }
        }
    }

    DrawMapMarkers(originX,originY,cellSize);
    int here=(int)floorf(VerticalHeight(posX,posY)/STORY_H+.5f);
    if(VerticalActive() && mapFullScreen){
        unsigned marked=0;
        for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++){
            int id=VerticalStair(x,y);
            if(!id || !(knownStairs&(1u<<id)) || !VHMapCell(x,y) || (marked&(1u<<id)))continue;
            marked|=1u<<id;
            int bx=originX+x*cellSize,by=originY+y*cellSize;
            int up=VHMapDeck()==(id>2);
            char label[12];
            if((up?knownUp:knownDown)&(1u<<id))
                snprintf(label,sizeof label,"%c%d %dF",up?'^':'v',id,up?VHMapDeck()+2:VHMapDeck());
            else snprintf(label,sizeof label,"%c%d",up?'^':'v',id);
            int w=TextWidthRaw(label);
            if(w>mapW)continue;
            if(bx+w>mapStartX+mapW)bx=mapStartX+mapW-w;
            if(by+FONT_H*UiReadScale()>mapStartY+mapH)by=mapStartY+mapH-FONT_H*UiReadScale();
            int h=FONT_H*UiReadScale();
            for(int j=-1;j<=h;j++)for(int i=-1;i<=w;i++)PutPixelBlend(bx+i,by+j,0x10171e,.93f);
            PutTextRaw(bx,by,label,id%2?0xffb754:0x65d9d4);
        }
    }
    if(!VerticalActive() || VHMapDeck()==here){
    /* Player is last, but remains inside its own cell instead of masking neighbours. */
    int pmX=originX+(int)(posX*cellSize);
    int pmY=originY+(int)(posY*cellSize);
    int radius=(cellSize-1)/2;int cap=mapFullScreen?4:2;if(radius>cap)radius=cap;if(radius<1)radius=1;
    for(int dy=-radius;dy<=radius;dy++)for(int dx=-radius;dx<=radius;dx++)
        if(dx*dx+dy*dy<=radius*radius)PutPixel(pmX+dx,pmY+dy,field?UI_FIELD_ACCENT:0x30FF60);
    for(float t=0;t<.5f;t+=.1f)PutPixel(pmX+(int)(dirX*t*cellSize),pmY+(int)(dirY*t*cellSize),0xFFFFFF);
    }
    UiTrack(mapStartX*winW/renderW,mapStartY*winH/renderH,
            mapW*winW/renderW,mapH*winH/renderH,"map panel");

    /* 标题：当前是哪种形态 + 还能按什么 + **代价**
       v2.4 起看图要花电，这个数字必须一直在眼前，否则玩家不会知道自己
       正在为什么买单。 */
    {
        /* 2026-11-05：**数字必须跟着强化走**。
           原来写死 "-10/S"，玩家升了「小地图省电」还是显示 -10，等于骗人。
           另外全屏地图现在**不耗电**（游戏也暂停），所以标 FREE 而不是数字。 */

        char label[80];
        if(!mapFullScreen) {
            int scale=isFullscreen && renderH>=900?2:1;
            if(beaconState)snprintf(label,sizeof label,"%s",beaconState>0?Tr("BEACON ROUTE","灯塔路线"):Tr("ROUTE BLOCKED","路线受阻"));
            else MapStatusText(label,sizeof label,0);
            if((TextSmallLiteralWidth(label)-2)*scale>mapW)
                MapStatusTextMode(label,sizeof label,0,1);
            if((TextSmallLiteralWidth(label)-2)*scale>mapW)scale=1;
            UiTrimSmallText(label,mapW+2);
            const int tx=mapStartX,ty=mapStartY-FONT_H*scale-4;
            const int tw=(TextSmallLiteralWidth(label)-2)*scale;
            for(int y=ty-2;y<ty+FONT_H*scale+2;y++)
                for(int x=tx-2;x<tx+tw+2;x++)PutPixelBlend(x,y,0,0.76f);
            UiDrawLiteralAtScale((tx*winW+renderW-1)/renderW,
                                 (ty*winH+renderH-1)/renderH,label,0xCFDAE5u,scale);
            return;
        }
        snprintf(label,sizeof label,Tr("%dx%d  %dF / %dF   A/D   %s: CLOSE","%d×%d  %d楼 / %d楼   A/D   %s：关闭"),
            x1-x0,y1-y0,here+1,VHMapDeck()+1,VkName(g_bindings[ACT_MAP]));
        if(beaconState){
            size_t used=strlen(label);
            snprintf(label+used,sizeof label-used," / %s",beaconState>0?Tr("ROUTE","引导路线"):Tr("BLOCKED","路线受阻"));
        }
        char order[160];
        if(!AirInside() && FieldP4Caption(order,sizeof order,1)){
            int mid=left+(right-left)*47/100;
            RECT status={left,UIS(4),mid-UIS(2),bar+UIS(4)},task={mid,UIS(4),right,bar+UIS(4)};
            BlendRectWin(left,status.top,right,status.bottom,0x101b22,.94f);
            FrameRectWin(left,status.top,right,status.bottom,UI_FIELD_EDGE,.9f,1);
            UiFitSettingLine(status,label,0x9ae1d1,0);
            UiFitSettingLine(task,order,FieldP4Resolved()?0x8de6c7:0xf0c58b,0);
        }else{
        RECT cap={left,UIS(4),right,bar+UIS(4)};
        BlendRectWin(cap.left,cap.top,cap.right,cap.bottom,0x101b22,.92f);
        FrameRectWin(cap.left,cap.top,cap.right,cap.bottom,UI_FIELD_EDGE,.9f,1);
        UiFitSettingLine(cap,label,0x9ae1d1,0);
        }
    }
    if (mapFullScreen) DrawMapLegend();   /* v3.0：全屏才画图例 */

}
