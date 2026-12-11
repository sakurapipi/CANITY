#include "ui_frame_stats.h"
#include "common.h"
#include "ui.h"
#include "ui_text.h"
#include "render.h"
#include "present_api.h"
#ifndef CANITY_WEB
#include "wall_combine.h"
#include "ui_theme.h"
#endif

void UiDrawFrameStats(void) {
    char label[80];
    snprintf(label,sizeof label,"FPS %d  %.1f/%.1fms  %dx%d",
             currentFps,lastRenderMs,frameMsMax,renderW,renderH);
    int pad=UIS(5),width=DrawTextSmallWidth(label)+pad*2,height=FONT_H+pad*2;
    if(width>winW-UIS(12)){
        snprintf(label,sizeof label,"FPS %d",currentFps);
        width=DrawTextSmallWidth(label)+2*pad;
    }
#ifndef CANITY_WEB
    const int preview=PlatGpuWallPreviewEnabled();
    const int route=preview?PlatGpuWallRoute():PLAT_GPU_WALL_OFF;
    const char *wall=preview?UiWallPreviewStatus(route):NULL;
    const int wallH=renderH>=540?24:12;
    if(wall) {
        const int requested=(TextSmallLiteralWidth(wall)-2)*(wallH/FONT_H)+2*pad;
        const int cap=winW-UIS(9)*2;
        if(requested>width)width=requested<cap?requested:cap;
        height+=wallH+pad;
    }
#endif
    int x=winW-UIS(9)-width,y;
    if(!UiFindFreeBand(x,UIS(18),width,height,winH-height,&y))y=winH-height;
    BlendRectWin(x,y,x+width,y+height,0x101922,.84f);
    DrawTextSmallLiteralWin(x+pad,y+pad,label,0xdde5eb);
#ifndef CANITY_WEB
    if(wall) {
        const int y0=y+FONT_H+2*pad;
        const unsigned ink=route==PLAT_GPU_WALL_FALLBACK?UI_WARN:
            route==PLAT_GPU_WALL_ACTIVE?UI_ACCENT:0xdde5eb;
        UiFitSettingLine((RECT){x+pad,y0,x+width-pad,y0+wallH},wall,ink,-1);
    }
#endif
    UiTrack(x,y,width,height,"frame stats");
}
