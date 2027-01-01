#include "vertical258.h"
#include "ui_frame_stats.h"
#include "common.h"
#include "ui.h"
#include "ui_text.h"
#include "render.h"
#include "present_api.h"
#ifndef CANITY_WEB
#include "wall_combine.h"
#include "volume.h"
#include "landmarks_259.h"
#include "ui_theme.h"
#include "lang.h"

UiWallDiagnostic UiWallPreviewStatus(int route,int disposition) {
    /* Require a completed, active receipt before claiming any GPU wall pixels. */
    if(route==PLAT_GPU_WALL_ACTIVE){
        if(disposition==PLAT_GPU_WALL_DISP_VOLUME)
            return (UiWallDiagnostic){Tr("3D scene: Direct3D 11","三维画面：Direct3D 11"),UI_ACCENT};
        if(disposition==PLAT_GPU_WALL_DISP_FAST)
            return (UiWallDiagnostic){Tr("GPU-only wall spans","部分墙面：仅用 GPU"),UI_ACCENT};
        if(disposition==PLAT_GPU_WALL_DISP_VERIFY)
            return (UiWallDiagnostic){Tr("Walls: CPU+GPU check","上帧墙面：CPU+GPU 核对"),UI_ACCENT};
        return (UiWallDiagnostic){Tr("Walls: result unknown","墙面：结果未确认"),UI_WARN};
    }
    if(route!=PLAT_GPU_WALL_OFF && disposition==PLAT_GPU_WALL_DISP_REPLAY)
        return (UiWallDiagnostic){Tr("Walls: CPU redraw used","墙面：已用 CPU 补绘"),UI_WARN};
    if(route==PLAT_GPU_WALL_FALLBACK)
        return (UiWallDiagnostic){Tr("3D scene: CPU fallback","三维画面：CPU 回退"),UI_WARN};
    if(route==PLAT_GPU_WALL_PENDING)
        return (UiWallDiagnostic){Tr("Scene: waiting","画面：等待游戏画面"),UI_INFO};
    return (UiWallDiagnostic){Tr("Scene: CPU only","画面：仅用 CPU"),UI_INFO};
}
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
    const UiWallDiagnostic wall=PlatGpuWallPreviewEnabled()?
        UiWallPreviewStatus(PlatGpuWallRoute(),PlatGpuWallDisposition()):(UiWallDiagnostic){0};
    const int wallH=renderH>=540?24:12;
    if(wall.text) {
        const int requested=(TextSmallLiteralWidth(wall.text)-2)*(wallH/FONT_H)+2*pad;
        const int cap=winW-UIS(9)*2;
        if(requested>width)width=requested<cap?requested:cap;
        height+=wallH+pad;
    }
#endif
    char detail[112]={0};
    if(VerticalActive() && winW>=800){
        snprintf(detail,sizeof detail,"TRI %u  AI %u  BFS %u/%u  SND %u",
            vhMetrics.lastTriangles,vhMetrics.peakActors,vhMetrics.routes,vhMetrics.nodes,vhMetrics.sound);
        int w=DrawTextSmallWidth(detail)+pad*2;
        if(w<winW/2){
            if(w>width)width=w;
            height+=FONT_H+pad;
        }else detail[0]=0;
    }
#ifndef CANITY_WEB
    static int breakdown=-1;
    if(breakdown<0){
        const char *env=getenv("CANITY_RENDER_TIMINGS");
        breakdown=env && env[0]=='1' && !env[1];
    }
    char costs[8][100];
    int costRows=0,top=height;
    if(breakdown && winW>=720 && height+4*(FONT_H+pad)<winH-UIS(36)){
        const VolumeFrameCost *c=&volumeCost;
        const char *copy=c->copyMode==1?"ROWS":c->copyMode==2?"SERIAL":c->copyMode==3?"PAR":"OFF";
        snprintf(costs[0],sizeof costs[0],"GEO %.2f ms  PORTAL %.2f",c->geometryMs,c->portalMs);
        snprintf(costs[1],sizeof costs[1],"POST %.2f  ECHO %.2f  HIT %.2f ms",c->postMs,c->echoMs,c->hitMs);
        snprintf(costs[2],sizeof costs[2],"WAIT %.2f  COPY %.2f ms  %s %u",c->mapWaitMs,c->readbackMs,copy,c->rowPitch);
        snprintf(costs[3],sizeof costs[3],"WALL HIT %u MISS %u  CUT %u",c->hits,c->misses,c->rejected);
        const TrailStats259 *record=TrailRead259();
        int count=4;
        if(c->rasterWidth && height+6*(FONT_H+pad)<winH-UIS(36)){
            snprintf(costs[count++],sizeof costs[0],"%s %dx%d  SCALE %.2f ms",
                     c->softwarePath?"CPU":"GPU",c->rasterWidth,c->rasterHeight,c->scaleMs);
            snprintf(costs[count++],sizeof costs[0],"CABIN %.2f ms  TRI %u  RETYPE %u",
                     c->stationMs,c->stationTriangles,c->signUpdates);
        }
        if(record && height+(count+2)*(FONT_H+pad)<winH-UIS(36)){
            snprintf(costs[count++],sizeof costs[0],"FUSE %.1f / %.1f s   BACK %d",
                record->firstFuse,record->secondFuse,record->returns);
            snprintf(costs[count++],sizeof costs[0],"EXIT SAN %.0f BAT %.0f   CUES %d",
                record->exitSanity,record->exitBattery,record->cues);
        }
        for(int i=0;i<count;i++){
            int w=DrawTextSmallWidth(costs[i])+2*pad;
            if(w>winW-UIS(18))break;
            if(w>width)width=w;
            height+=FONT_H+pad;
            ++costRows;
        }
    }
#else
    int top=height;
#endif
    int x=winW-UIS(9)-width,y;
    if(!UiFindFreeBand(x,UIS(18),width,height,winH-height,&y))y=winH-height;
    BlendRectWin(x,y,x+width,y+height,0x101922,.84f);
    DrawTextSmallLiteralWin(x+pad,y+pad,label,0xdde5eb);
#ifndef CANITY_WEB
    if(wall.text) {
        const int y0=y+FONT_H+2*pad;
        UiFitSettingLine((RECT){x+pad,y0,x+width-pad,y0+wallH},wall.text,wall.color,-1);
    }
#endif
    if(detail[0])DrawTextSmallLiteralWin(x+pad,y+top-pad-FONT_H,detail,0x92bdb7);
#ifndef CANITY_WEB
    for(int i=0;i<costRows;i++)
        DrawTextSmallLiteralWin(x+pad,y+top+i*(FONT_H+pad),costs[i],0x92bdb7);
#endif
    UiTrack(x,y,width,height,"frame stats");
}
