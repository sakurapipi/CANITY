/* Rhythm terminal: bounded lanes and local hit feedback, no camera shake. */
#include "ui_field_style.h"
#include "field_hardware.h"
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
static int CalibWidth(const char* s) { return TextSmallLiteralWidth(s)-2; }

/* Measure CJK and ASCII in the actual framebuffer. Prefer a meaningful
   shorter line to squashing subtitles back to the original one-pixel scale. */
static void CalibLine(int x,int y,int w,int font,int centered,const char* text,
                      const char* compact,unsigned color) {
    const int budget=(w-2)*renderW/winW;
    if(budget<=0)return;
    char line[128];
    int scale=font;
    const char *label=text;
    if(CalibWidth(text)*scale>budget && compact)label=compact;
    snprintf(line,sizeof line,"%s",label);
    while(scale>1 && CalibWidth(line)*scale>budget)scale--;
    UiTrimSmallText(line,budget/scale+2);
    if(!line[0])return;
    if(centered)x+=(w-GlyphWindowW(CalibWidth(line)*scale))/2;
    y+=(GlyphWindowH(FONT_H*font)-GlyphWindowH(FONT_H*scale))/2;
    UiDrawLiteralAtScale(x,y,line,color,scale);
}

void UiDrawCalibration(void) {
    if(!pixels || winW<=0 || winH<=0 || renderW<=0 || renderH<=0)return;
    const int scaled=renderH*4<winH*3;
    const int inset=UIS(12),gap=GlyphWindowH(4),noteHalf=UIS(4);
    int font=renderH>=1000?3:2;
    int w=UIS(560),minWidth=GlyphWindowW(194)+inset*2;
    if(w<minWidth)w=minWidth;
    if(w>winW-inset*2)w=winW-inset*2;
    const int x=(winW-w)/2,y=winH*(scaled?4:6)/100,h=winH*(scaled?92:88)/100;
    const int inner=x+inset,body=w-2*inset,laneW=body/4;
    int inkH,step,laneTop,footer,keyY,gainY,judgeY,target,gainFont,gainH;
    for(;;) {
        inkH=GlyphWindowH(FONT_H*font);step=inkH+gap;
        laneTop=y+inset+3*step;
        footer=y+h-inset-2*step;
        keyY=footer-gap-step;
        /* Compact panels keep the smaller per-hit numerals, but give
           the judgement and the moving notes their own space. */
        gainFont=renderH<540?1:font;
        gainH=GlyphWindowH(FONT_H*gainFont);
        gainY=keyY-gainH-gap;judgeY=gainY-step;
        target=judgeY-UIS(8)-gap;
        if(target>=laneTop+UIS(35) || font<=1)break;
        font--;
    }
    if(laneW<12 || target<=laneTop+2*noteHalf)return;

    const int field=UiFieldCombine();
    if(field)UiFieldPlate(x,y,x+w,y+h,1);
    else {BlendRectWin(x,y,x+w,y+h,UI_BG_PANEL,.98f);
        FrameRectWin(x,y,x+w,y+h,UI_ACCENT,.9f,2);}
    BlendRectWin(x,y,x+w,y+noteHalf,UI_BG_SEL,1);
    BlendRectWin(x,y,x+(int)(w*CalibProgress()),y+noteHalf,UI_OK,1);
    FieldChassis(x,y,x+w,y+h,6);
    char text[128],compact[96];
    CalibLine(inner,y+inset,body,font,0,Tr("RESONATOR","共振台"),
              Tr("CALIBRATION","节律校准台"),UI_ACCENT);
    snprintf(text,sizeof text,Tr("COMBO %d   MISSES %d/6   SPEED %.2fx","连击 %d   失误 %d/6   速度 %.2f倍"),
             CalibCombo(),CalibErrors(),(double)CalibSpeedScale());
    snprintf(compact,sizeof compact,Tr("C%d  MISS%d/6  %.2fx","连%d 失误%d/6 %.2fx"),
             CalibCombo(),CalibErrors(),(double)CalibSpeedScale());
    CalibLine(inner,y+inset+step,body,font,0,text,compact,UI_INK);
    snprintf(text,sizeof text,Tr("RECOVERED +%d SAN / +%.1f CELL","已恢复 理智+%d / 电量+%.1f"),
             CalibPendingReward(),(double)CalibBatteryRestored());
    snprintf(compact,sizeof compact,Tr("SAN +%d / CELL +%.1f","理智+%d / 电量+%.1f"),
             CalibPendingReward(),(double)CalibBatteryRestored());
    CalibLine(inner,y+inset+2*step,body,font,0,text,compact,UI_OK);

    static const unsigned colors[4]={0x6AD9E8,0x9BAFF4,0xE6B17A,0x86DCAD};
    const float horizon=2.2f/CalibSpeedScale();
    for(int lane=0;lane<4;lane++) {
        int lx=inner+lane*laneW,rx=lx+laneW-3;
        const float flash=CalibLaneFlash(lane)/.45f;
        const int hit=CalibLaneJudgement(lane);
        const unsigned accent=hit<0?0xE56760:colors[lane];
        BlendRectWin(lx,laneTop,rx,target+UIS(8),field?0x203035:UI_BG_ROW,1);
        FieldLip(lx,laneTop,rx,target+UIS(8),UIS(2),1);
        if(field && rx-lx>10) {
            for(int j=1;j<=4;j++){int yy=laneTop+(target-laneTop)*j/5;
                BlendRectWin(lx,yy,lx+(rx-lx)/6,yy+1,UI_FIELD_DIM,.55f);}
        }
        if(flash>0)BlendRectWin(lx,laneTop,rx,target+UIS(8),accent,flash*.23f);
        FrameRectWin(lx,target-UIS(7),rx,target+UIS(7),accent,.7f,flash>0?2:1);
        if(flash>0) {
            /* These two rows are outside the note lanes: an arriving note
               cannot paint over a hit, miss or recovery subtitle. */
            BlendRectWin(lx,judgeY-1,rx,gainY+gainH,UI_BG_ROW,1);
            FrameRectWin(lx,judgeY-1,rx,gainY+gainH,accent,flash*.6f,1);
            const char* mark=g_lang==LANG_ZH ? (hit<0?"失误":hit==2?"精准":"良好")
                                              : (hit<0?"MISS":hit==2?"PERFECT":"GOOD");
            const char* shortMark=g_lang!=LANG_ZH && hit==2?"PERF":mark;
            CalibLine(lx,judgeY,rx-lx,font,1,mark,shortMark,accent);
            if(hit>0) {
                char gain[64],shortGain[48];
                const double sanityGain=(double)CalibLastGain(lane,0),cellGain=(double)CalibLastGain(lane,1);
                snprintf(gain,sizeof gain,"+%.1f / +%.1f",sanityGain,cellGain);
                snprintf(shortGain,sizeof shortGain,"%.1f/%.1f",sanityGain,cellGain);
                CalibLine(lx,gainY,rx-lx,gainFont,1,gain,shortGain,UI_OK);
            }
        }
        char key[2]={"QWER"[lane],0};
        CalibLine(lx,keyY,rx-lx,font,1,key,NULL,colors[lane]);
    }

    for(int i=0;i<CalibNoteCount();i++) {
        const float offset=CalibNoteOffset(i);
        if(offset<-.12f || offset>horizon)continue;
        const int lane=CalibNoteLane(i);
        const int ny=target-(int)(offset*(target-laneTop)/horizon);
        if(ny<laneTop || ny>target+UIS(6))continue;
        const int markInset=laneW/8,nx=inner+lane*laneW+markInset;
        const int rx=inner+(lane+1)*laneW-markInset-3;
        const int noteTop=ny-noteHalf>laneTop?ny-noteHalf:laneTop;
        const int noteEnd=ny+noteHalf<judgeY-gap?ny+noteHalf:judgeY-gap;
        if(noteEnd<=noteTop)continue;
        BlendRectWin(nx,noteTop,rx,noteEnd,colors[lane],1);
        if(ny>laneTop+UIS(2))BlendRectWin(nx+3,ny-UIS(2),rx-3,ny,0xF4F6E9,.9f);
    }

    if(CalibReadyState()) {
        char ready[128];
        if(CalibReadyState()==1)snprintf(ready,sizeof ready,"%s",Tr("Q/W/E/R: START  |  ESC NOW: NO COOLDOWN","Q/W/E/R 开始 ｜ 现在退出无冷却"));
        else snprintf(ready,sizeof ready,Tr("READY  %.1f","准备  %.1f"),(double)CalibLeadIn());
        const char *shortReady=CalibReadyState()==1?Tr("Q/W/E/R: START; ESC: FREE","Q/W/E/R 开始；退出免费"):NULL;
        const int cy=laneTop+(target-laneTop-inkH)/2;
        BlendRectWin(inner,cy-gap,inner+body,cy+inkH+gap,0x06101C,.93f);
        CalibLine(inner,cy,body,font,1,ready,shortReady,UI_ACCENT);
    }

    snprintf(text,sizeof text,Tr("%.0f%% / 40s  |  PERFECT HITS RECOVER MORE","%.0f%% / 40秒  |  精准命中恢复更多"),
             (double)(CalibProgress()*100));
    snprintf(compact,sizeof compact,Tr("%.0f%% / 40s","%.0f%% / 40秒"),(double)(CalibProgress()*100));
    CalibLine(inner,footer,body,font,0,text,compact,UI_INK);
    CalibLine(inner,footer+step,body,font,0,Tr("Q W E R  |  ESC / DOUBLE SPACE: EXIT","Q W E R  |  ESC或双击空格退出"),
              Tr("ESC / SPACE TWICE: EXIT","ESC或双击空格退出"),UI_ACCENT);
}
