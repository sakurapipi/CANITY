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

static int LegendIsUpscaled(void) {
#ifdef CANITY_WEB
    if (renderScaleIndex == 0) return 0;
#endif
    return renderW > 0 && renderW < winW;
}

static int LegendWidth(void) {
    int width=winW*30/100;
    if(width>UIS(170))width=UIS(170);
    if(width<96)width=96;
    if(LegendIsUpscaled()) {
        int glyphWidth=TextSmallLiteralWidth(Tr("WHITE DOT: SHARED CELL","白点：同格多项"));
        for (unsigned i=0;i<sizeof(items)/sizeof(items[0]);i++) {
            const int text=TextSmallLiteralWidth(g_lang==LANG_ZH?items[i].zh:items[i].en);
            if(text>glyphWidth)glyphWidth=text;
        }
        const int fittingWidth=(glyphWidth*winW+renderW-1)/renderW+25;
        const int cap=winW*45/100;
        if(width<fittingWidth && width<cap)width=fittingWidth<cap?fittingWidth:cap;
    }
    return width;
}
static int LegendGlyphBudget(int width) {
    /* Small literal text paints in framebuffer pixels, not window pixels. */
    return LegendIsUpscaled() ? width*renderW/winW : width;
}
static void DrawMapLegend(void) {
    int indices[sizeof(items)/sizeof(items[0])],count=0;
    const unsigned visibleIcons=MapLegendIconMask();
    for (unsigned i=0;i<sizeof(items)/sizeof(items[0]);i++) {
        int kind=items[i].kind;
        if (kind>=0 && !(visibleIcons&(1u<<kind))) continue;
        indices[count++]=(int)i;
    }
    int row=UIS(18);if(row<FONT_H+5)row=FONT_H+5;
    int width=LegendWidth(),height=row*(count+1)+UIS(12);
    int visible=count;
    while(height>winH-12 && row>FONT_H+1){row--;height=row*(count+1)+UIS(12);}
    while(height>winH-12 && visible>1){visible--;height=row*(visible+1)+UIS(12);}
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
        UiTrimSmallText(label,LegendGlyphBudget(width-25));
        DrawTextSmallLiteralWin(x+22,iy,label,0xC5D7E8);
    }
    char note[96];snprintf(note,sizeof(note),"%s",Tr("WHITE DOT: SHARED CELL","白点：同格多项"));
    UiTrimSmallText(note,LegendGlyphBudget(width-12));
    DrawTextSmallLiteralWin(x+6,y+6+visible*row,note,0xA9B6C5);
}

void RenderMap(void) {
    int cellSize, mapW, mapH, mapStartX, mapStartY;
    if(!pixels || renderW<=0 || renderH<=0 || winW<=0 || winH<=0)return;
    if (mapFullScreen) {
        int legendWidth=LegendWidth()*renderW/(winW>0?winW:1);
        int available=renderW-legendWidth-16;
        cellSize = (available < renderH ? available : renderH) / (MAP_WIDTH + 2);
        if (cellSize < 3) cellSize = 3;
        mapW = MAP_WIDTH * cellSize;
        mapH = MAP_HEIGHT * cellSize;
        mapStartX = (renderW - legendWidth - mapW) / 2;
        mapStartY = (renderH - mapH) / 2;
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

    if (mapFullScreen) {
        /* 全屏：整个画面压暗，突出地图 */
        int pad = cellSize;
        for (int y = mapStartY - pad; y < mapStartY + mapH + pad; y++)
            for (int x = mapStartX - pad; x < mapStartX + mapW + pad; x++)
                PutPixelBlend(x, y, 0x00000000, 0.72f);
    } else {
        /* 小窗：只给地图区域加个边框底板，不压暗整个画面 */
        int pad = 2;
        for (int y = mapStartY - pad; y < mapStartY + mapH + pad; y++) {
            if (y < 0 || y >= renderH) continue;
            for (int x = mapStartX - pad; x < mapStartX + mapW + pad; x++) {
                if (x < 0 || x >= renderW) continue;
                PutPixelBlend(x, y, 0x00000000, 0.82f);
            }
        }
    }

    const int field=UiFieldCombine();
    int gridReveal=RoomThemeMapRevealed() && (!VerticalActive() ||
        VHMapDeck()==(int)floorf(VerticalHeight(posX,posY)/STORY_H+.5f));
    for (int y = 0; y < MAP_HEIGHT; y++) {
        for (int x = 0; x < MAP_WIDTH; x++) {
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
            else if(stair && (explored[y][x] || gridReveal)){
                color=stair%2?0xffb754:0x65d9d4;alpha=.97f;
            }
            int bx = mapStartX + x * cellSize, by = mapStartY + y * cellSize;
            for (int dy = 0; dy < cellSize - 1; dy++)
                for (int dx = 0; dx < cellSize - 1; dx++)
                    PutPixelBlend(bx + dx, by + dy, color, alpha);
        }
    }

    DrawMapMarkers(mapStartX,mapStartY,cellSize);
    int here=(int)floorf(VerticalHeight(posX,posY)/STORY_H+.5f);
    if(VerticalActive() && mapFullScreen){
        unsigned marked=0;
        for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++){
            int id=VerticalStair(x,y);
            if(!id || !explored[y][x] || !VHMapCell(x,y) || (marked&(1u<<id)))continue;
            marked|=1u<<id;
            int bx=mapStartX+x*cellSize,by=mapStartY+y*cellSize;
            int up=VHMapDeck()==(id>2);
            char label[12];
            snprintf(label,sizeof label,"%c%d %dF",up?'^':'v',id,up?VHMapDeck()+2:VHMapDeck());
            int w=TextWidthRaw(label);
            if(bx+w>mapStartX+mapW)bx=mapStartX+mapW-w;
            for(int j=-1;j<=FONT_H;j++)for(int i=-1;i<=w;i++)PutPixelBlend(bx+i,by+j,0x10171e,.93f);
            PutTextRaw(bx,by,label,id%2?0xffb754:0x65d9d4);
        }
    }
    if(!VerticalActive() || VHMapDeck()==here){
    /* Player is last, but remains inside its own cell instead of masking neighbours. */
    int pmX=mapStartX+(int)(posX*cellSize);
    int pmY=mapStartY+(int)(posY*cellSize);
    int radius=(cellSize-1)/2;if(radius>2)radius=2;if(radius<1)radius=1;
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
        MapStatusText(label,sizeof(label),mapFullScreen);
        if(TextWidthRaw(label)>renderW-4)
            MapStatusTextMode(label,sizeof(label),mapFullScreen,1);
        if(VerticalActive()){
            snprintf(label,sizeof label,Tr("YOU %dF   < VIEW %dF >   /   LEFT  RIGHT","当前 %dF   < 地图 %dF >   /   左  右"),here+1,VHMapDeck()+1);
            if(TextWidthRaw(label)>renderW-6)snprintf(label,sizeof label,"%dF   < %dF >",here+1,VHMapDeck()+1);
        }
        int tw = TextWidthRaw(label);
        int tx = mapFullScreen ? mapStartX+(mapW-tw)/2 : mapStartX;
        /* 小地图在右下角，标题从左往右排会顶出窗口 —— 夹回来 */
        if (tx + tw > renderW - 2) tx = renderW - 2 - tw;
        if (tx < 2) tx = 2;
        int ty = mapFullScreen ? (mapStartY - cellSize * 2 - FONT_H) : (mapStartY - FONT_H - 2);
        if (ty < 0) ty = 2;
        /* 底下垫一条深色条，浅色文字才看得清 */
        for (int y = ty - 2; y < ty + FONT_H + 2; y++) {
            if (y < 0 || y >= renderH) continue;
            for (int x = tx - 3; x < tx + tw + 3; x++) {
                if (x < 0 || x >= renderW) continue;
                PutPixelBlend(x, y, 0x00000000, 0.7f);
            }
        }
        PutTextRaw(tx, ty, label, 0x00B0C0D0u);
    }
    if (mapFullScreen) DrawMapLegend();   /* v3.0：全屏才画图例 */

}
