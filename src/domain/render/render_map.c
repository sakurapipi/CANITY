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
    {MAP_ICON_HIDE,"HIDE SPOT","隐藏点"}, {MAP_ICON_BROKEN,"BROKEN HIDE","损坏隐藏点"},
    {MAP_ICON_DEVICE,"ROOM DEVICE","主题装置"}, {MAP_ICON_SPENT,"DEVICE USED","装置已使用"},
    {MAP_ICON_THREAT,"ECHO THREAT","回声威胁"}, {MAP_ICON_MIMIC,"MIMIC","宝箱怪"},{MAP_ICON_CACHE,"SUPPLY CACHE","异常补给"}
};

static int LegendWidth(void){
    int glyphs=TextSmallLiteralWidth(Tr("WHITE DOT: SHARED CELL","白点：同格多项"));
    for(unsigned i=0;i<sizeof(items)/sizeof(items[0]);++i){
        int w=TextSmallLiteralWidth(g_lang==LANG_ZH?items[i].zh:items[i].en);
        if(w>glyphs)glyphs=w;
    }
    int ideal=(glyphs*UiReadScale()*winW+renderW-1)/renderW+28;
    return ideal<winW/3?ideal:winW/3;
}
static void DrawMapLegend(void) {
    int indices[sizeof(items)/sizeof(items[0])],count=0;
    const unsigned visibleIcons=MapLegendIconMask();
    for (unsigned i=0;i<sizeof(items)/sizeof(items[0]);i++) {
        int kind=items[i].kind;
        if (kind>=0 && !(visibleIcons&(1u<<kind))) continue;
        indices[count++]=(int)i;
    }
    int width=LegendWidth(),visible=count,scale=UiReadScale();
    const char *note=Tr("WHITE DOT: SHARED CELL","白点：同格多项");
    int row,height;
    for(;;){
        row=(FONT_H*scale*winH+renderH-1)/renderH+4;
        height=row*count+UiReadingHeight(note,width-12,scale)+16;
        if(scale<=1 || height<=winH-UIS(16))break;
        --scale;
    }
    if(height>winH-12 && count){
        row-=(height-winH+11+count)/count;
        height=row*count+UiReadingHeight(note,width-12,scale)+16;
    }
    int x=winW-width-UIS(8),y=(winH-height)/2;
    if(y<UIS(6))y=UIS(6);
    if(UiFieldCombine())UiFieldPlate(x,y,x+width,y+height,1);
    else {
        BlendRectWin(x,y,x+width,y+height,0x0A1018,.95f);
        FrameRectWin(x,y,x+width,y+height,0x526A80,.8f,1);
    }
    for(int rowIndex=0;rowIndex<visible;rowIndex++) {
        int i=indices[rowIndex];
        int ix=x+6,iy=y+6+rowIndex*row;
        unsigned color=items[i].kind<0?(UiFieldCombine()?UI_FIELD_ACCENT:0x30FF60):MapIconColor(items[i].kind);
        for(int gy=0;gy<5;gy++)for(int gx=0;gx<5;gx++)
            if(items[i].kind<0?(gx==2 || gy==2):MapIconPixel(items[i].kind,gx,gy))
                BlendRectWin(ix+gx*2,iy+gy*2,ix+gx*2+2,iy+gy*2+2,color,1);
        char label[80];snprintf(label,sizeof(label),"%s",g_lang==LANG_ZH?items[i].zh:items[i].en);
        UiFitSettingLine((RECT){x+22,iy,x+width-3,iy+row-1},label,0xC5D7E8,-1);
    }
    UiReadingAt((RECT){x+6,y+8+visible*row,x+width-6,y+height-4},note,0xA9B6C5,scale);
}

/* Window-pixel gutters are shared with the event card. All terrain, glyphs
   and player positions then use a single backing-pixel atlas transform. */
int MapEventLaneWidth(void){
    return EventDefinition(levelEvent)?winW*24/100:0;
}
static void deckBounds(int *left,int *top,int *right,int *bottom){
    int x0=MAP_WIDTH,y0=MAP_HEIGHT,x1=-1,y1=-1;
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++){
        if(!VHMapCell(x,y) || (worldMap[y][x] && !VerticalStair(x,y)))continue;
        if(x<x0)x0=x;
        if(x>x1)x1=x;
        if(y<y0)y0=y;
        if(y>y1)y1=y;
    }
    if(x1<x0 || y1<y0)return;
    *left=x0>0?x0-1:0;*top=y0>0?y0-1:0;
    *right=x1+2<MAP_WIDTH?x1+2:MAP_WIDTH;
    *bottom=y1+2<MAP_HEIGHT?y1+2:MAP_HEIGHT;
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
    if (mapFullScreen) {
        if(VerticalActive())deckBounds(&x0,&y0,&x1,&y1);
        left=MapEventLaneWidth()+UIS(6);
        right=winW-LegendWidth()-UIS(16);
        bar=UIS(40);
        if(bar<winH/18)bar=winH/18;
        if(bar>winH/8)bar=winH/8;
        int begin=left*renderW/winW,end=right*renderW/winW;
        int header=(bar+UIS(8))*renderH/winH;
        int fitX=(end-begin)/(x1-x0+1),fitY=(renderH-header)/(y1-y0+1);
        cellSize=fitX<fitY?fitX:fitY;
        if(cellSize<1)return;
        mapW=(x1-x0)*cellSize;mapH=(y1-y0)*cellSize;
        mapStartX=begin+(end-begin-mapW)/2;
        mapStartY=header+(renderH-header-mapH)/2;
    } else {
        /* This is the corner map in a fullscreen window, not the separate
         * fullscreen map screen. Keep the same world cells/markers and anchor. */
        cellSize=UIS(190)/MAP_WIDTH;
        if(cellSize<3)cellSize=3;
        if(cellSize>MAP_CORNER_CELL)cellSize=MAP_CORNER_CELL;
        if(isFullscreen)cellSize=(cellSize*3+1)/2;

        const int captionScale=isFullscreen && renderH>=900?2:1;
        const int margin=(UIS(14)*renderW+winW-1)/winW;
        const int itemsBottom=(UIS(115)*renderH+winH-1)/winH;
        /* Reserve the full rack including the incoming stamp in mid-scroll.
           UI units are in window pixels, map coordinates in backing pixels. */
        const int hasRack=hudDetail>=1 && InventoryCount(throwSelected)>0;
        const int band=UIS(hasRack?240:152);
        const int uiBandTop=renderH-(band*renderH+winH-1)/winH;
        const int vertical=uiBandTop-itemsBottom-FONT_H*captionScale-8;
        const int horizontal=renderW/3;
        const int maxCellH=vertical/MAP_HEIGHT,maxCellW=horizontal/MAP_WIDTH;
        if(cellSize>maxCellH)cellSize=maxCellH;
        if(cellSize>maxCellW)cellSize=maxCellW;
        if(cellSize<2)return; /* Preserve HUD on an unusually tiny target. */

        mapW=MAP_WIDTH*cellSize;mapH=MAP_HEIGHT*cellSize;
        mapStartX=renderW-mapW-margin;
        mapStartY=uiBandTop-mapH;

    }

    int pad=mapFullScreen?cellSize/2:2;
    MapTintRect(mapStartX-pad,mapStartY-pad,mapW+2*pad,mapH+2*pad,0,mapFullScreen?.72f:.82f);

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
    for (int y = y0; y < y1; y++) {
        for (int x = x0; x < x1; x++) {
            unsigned int color = 0;
            float alpha = 0.8f;
            if (!gridReveal && explored[y][x] == 0) { color = 0x00050505; alpha = 0.95f; }
            else {
                if (worldMap[y][x] == 1) color = gridReveal?UI_FIELD_EDGE:0x00888888;
                else if (gridReveal) { color = 0x00214657; alpha = .8f; }
                else { color = 0x00000000; alpha = 0.3f; }
            }
            int stair=VerticalStair(x,y);
            if(!VHMapCell(x,y)){
                color=0x00050505;alpha=.95f;
            }
            else if(stair && (explored[y][x] || gridReveal || (knownStairs&(1u<<stair)))){
                color=stair%2?0xffb754:0x65d9d4;alpha=.97f;
            }
            int bx = originX + x * cellSize, by = originY + y * cellSize;
            int fill=(stair && (knownStairs&(1u<<stair)) && VHMapCell(x,y)) || cellSize<3?cellSize:cellSize-1;
            MapTintRect(bx,by,fill,fill,color,alpha);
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
            MapStatusText(label,sizeof label,0);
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
        MapStatusText(label,sizeof label,1);
        int fit=(right-left-UIS(12))*renderW/winW;
        if(TextWidthRaw(label)>fit)MapStatusTextMode(label,sizeof label,1,1);
        if(VerticalActive()){
            snprintf(label,sizeof label,Tr("YOU %dF    < VIEW %dF >    LEFT / RIGHT","当前 %dF    < 地图 %dF >    左右键切层"),here+1,VHMapDeck()+1);
            if(TextWidthRaw(label)>fit)snprintf(label,sizeof label,"%dF   < %dF >",here+1,VHMapDeck()+1);
        }
        RECT cap={left,UIS(4),right,bar+UIS(4)};
        BlendRectWin(cap.left,cap.top,cap.right,cap.bottom,0x101b22,.92f);
        FrameRectWin(cap.left,cap.top,cap.right,cap.bottom,UI_FIELD_EDGE,.9f,1);
        UiFitSettingLine(cap,label,0x9ae1d1,0);
    }
    if (mapFullScreen) DrawMapLegend();   /* v3.0：全屏才画图例 */

}
