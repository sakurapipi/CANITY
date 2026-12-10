/* Rhythm terminal: bounded lanes and local hit feedback, no camera shake. */
#include "ui_overlay.h"
#include "common.h"
#include "ui.h"
#include "render.h"
#include "ui_theme.h"
#include "lang.h"
#include "calibration.h"
#include "present_api.h"

static int GlyphWindowW(int pixels) { return (pixels*winW+renderW-1)/renderW; }
static int GlyphWindowH(int pixels) { return (pixels*winH+renderH-1)/renderH; }

/* Lay out in window coordinates, but measure what the framebuffer paints. */
static void CalibLine(int x,int y,int w,int centered,const char* text,const char* compact,unsigned color) {
    const int budget=w*renderW/winW;
    char line[128];
    snprintf(line,sizeof line,"%s",compact && TextSmallLiteralWidth(text)>budget?compact:text);
    UiTrimSmallText(line,budget);
    if(centered)x+=(w-GlyphWindowW(TextSmallLiteralWidth(line)-2))/2;
    DrawTextSmallLiteralWin(x,y,line,color);
}
void UiDrawCalibration(void) {
    if(!pixels || winW<=0 || winH<=0 || renderW<=0 || renderH<=0)return;
    const int low=renderH*4<winH*3;
    int margin=UIS(12),th=TextHeightWin(),w=UIS(560);
    const int textHeight=GlyphWindowH(FONT_H+1),minMargin=GlyphWindowW(3);
    if(th<textHeight)th=textHeight;
    if(margin<minMargin)margin=minMargin;
    const int minWidth=GlyphWindowW(176)+margin*2;
    if(w<minWidth)w=minWidth;
    if(w>winW-margin*2)w=winW-margin*2;
    int x=(winW-w)/2,y=winH*(low?5:9)/100,h=winH*(low?90:78)/100;
    int laneTop=y+th*3+UIS(low?12:18),target=y+h-th*3-UIS(low?12:16);
    if(target<laneTop+UIS(24))return;
    BlendRectWin(x,y,x+w,y+h,0x06101C,.98f);
    FrameRectWin(x,y,x+w,y+h,UI_ACCENT,.9f,2);
    BlendRectWin(x,y,x+w,y+UIS(4),0x223A50,1);
    BlendRectWin(x,y,x+(int)(w*CalibProgress()),y+UIS(4),UI_OK,1);
    const int body=w-margin*2;
    CalibLine(x+margin,y+UIS(10),body,0,Tr("RESONANCE / CALIBRATION","共振校准台"),Tr("CALIBRATION","共振校准台"),UI_ACCENT);
    char text[128],shortText[96];
    snprintf(text,sizeof(text),Tr("COMBO %d   MISSES %d/6   SPEED %.2fx","连击 %d   失误 %d/6   流速 %.2f倍"),
             CalibCombo(),CalibErrors(),(double)CalibSpeedScale());
    snprintf(shortText,sizeof shortText,Tr("C%d M%d/6 %.2fx","连%d 失%d/6 %.2fx"),
             CalibCombo(),CalibErrors(),(double)CalibSpeedScale());
    CalibLine(x+margin,y+th+UIS(10),body,0,text,shortText,UI_INK);
    snprintf(text,sizeof(text),Tr("RECOVERED +%d SAN / +%.1f CELL","已恢复 理智+%d / 电量+%.1f"),
             CalibPendingReward(),(double)CalibBatteryRestored());
    snprintf(shortText,sizeof shortText,Tr("+%d SAN +%.1f CELL","理智+%d 电量+%.1f"),
             CalibPendingReward(),(double)CalibBatteryRestored());
    CalibLine(x+margin,y+th*2+UIS(10),body,0,text,shortText,UI_OK);
    int inner=x+margin,laneW=(w-margin*2)/4;
    static const unsigned colors[4]={0x6AD9E8,0x9BAFF4,0xE6B17A,0x86DCAD};
    float horizon=2.2f/CalibSpeedScale();
    for(int lane=0;lane<4;lane++) {
        int lx=inner+lane*laneW,rx=lx+laneW-3;
        float flash=CalibLaneFlash(lane)/.45f;
        int hit=CalibLaneJudgement(lane);
        unsigned accent=hit<0?0xE56760:colors[lane];
        BlendRectWin(lx,laneTop,rx,target+th+UIS(12),0x142536,1);
        if(flash>0)BlendRectWin(lx,laneTop,rx,target+th+UIS(12),accent,flash*.23f);
        FrameRectWin(lx,target-UIS(7),rx,target+UIS(7),accent,.7f,1);
        if(flash>0) {
            int spread=(int)((1-flash)*laneW*.28f);
            FrameRectWin(lx-spread/4,target-UIS(7)-spread/3,
                         rx+spread/4,target+UIS(7)+spread/3,accent,flash,2);
            const char* mark=hit<0?Tr("MISS","失误"):hit==2?Tr("PERFECT","精准"):Tr("GOOD","命中");
            const char* compact=hit==2?Tr("PERF","精准"):mark;
            CalibLine(lx,target-th-UIS(12),rx-lx,1,mark,compact,accent);
            if(hit>0) {
                char gain[64];
                snprintf(gain,sizeof(gain),"+%.1f / +%.1f",(double)CalibLastGain(lane,0),(double)CalibLastGain(lane,1));
                if(TextSmallLiteralWidth(gain)<=(rx-lx)*renderW/winW && target-th*2-UIS(12)>=laneTop)
                    CalibLine(lx,target-th*2-UIS(12),rx-lx,1,gain,NULL,UI_OK);
            }
        }
        char key[2]={"QWER"[lane],0};
        CalibLine(lx,target+UIS(9),rx-lx,1,key,NULL,colors[lane]);
    }
    if(CalibReadyState()) {
        char ready[128];
        if(CalibReadyState()==1)snprintf(ready,sizeof(ready),"%s",Tr("PRESS Q / W / E / R TO START","按Q / W / E / R任意键开始"));
        else snprintf(ready,sizeof(ready),Tr("READY  %.1f","准备  %.1f"),(double)CalibLeadIn());
        const char* shortReady=CalibReadyState()==1?Tr("Q/W/E/R TO START","Q/W/E/R 开始"):NULL;
        CalibLine(x+margin,laneTop+(target-laneTop)/2,body,1,ready,shortReady,UI_ACCENT);
    }
    for(int i=0;i<CalibNoteCount();i++) {
        float offset=CalibNoteOffset(i);
        if(offset<-.12f || offset>horizon)continue;
        int lane=CalibNoteLane(i);
        int ny=target-(int)(offset*(target-laneTop)/horizon);
        if(ny<laneTop || ny>target+UIS(6))continue;
        int nx=inner+lane*laneW+UIS(5),rx=inner+(lane+1)*laneW-UIS(8);
        int noteTop=ny-UIS(4)>laneTop?ny-UIS(4):laneTop;
        BlendRectWin(nx,noteTop,rx,ny+UIS(4),colors[lane],1);
        if(ny>laneTop+UIS(2)) BlendRectWin(nx+UIS(3),ny-UIS(2),rx-UIS(3),ny,0xF4F6E9,.9f);
    }
    snprintf(text,sizeof(text),Tr("%.0f%% / 40s  |  PERFECT HITS RECOVER MORE","%.0f%% / 40秒  |  精准与连击提高恢复"),(double)(CalibProgress()*100));
    snprintf(shortText,sizeof shortText,Tr("%.0f%% / 40s","%.0f%% / 40秒"),(double)(CalibProgress()*100));
    CalibLine(x+margin,y+h-th*2-UIS(5),body,0,text,shortText,UI_INK_DIM);
    CalibLine(x+margin,y+h-th-UIS(5),body,0,Tr("Q W E R  |  ESC / DOUBLE SPACE: EXIT","Q W E R  |  ESC或双击空格退出"),
              Tr("ESC/2xSPACE: EXIT","ESC/双空格:退出"),UI_ACCENT);
}
