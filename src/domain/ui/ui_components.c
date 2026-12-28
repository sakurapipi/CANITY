/* Shared menu and HUD primitives. No frame state or input dispatch. */
#include "common.h"
#include "state.h"
#include "loop_api.h"
#include "perception.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_theme.h"
#include "ui_field_style.h"
#include "field_hardware.h"
#include "present_api.h"
#include "render.h"
#include "lang.h"

/* A shared restrained chassis: a short left rule and a one-to-four notch
   right badge. Both fit inside the frame and never participate in hit testing. */
static void UiPanelSignature(int x0,int y0,int x1,int y1,int hot) {
    const int width=x1-x0,height=y1-y0;
    if(width<UIS(74) || height<UIS(32))return;
    const int inset=UIS(4),th=1+UIS(24)/15,span=UIS(26),step=UIS(6);
    const unsigned accent=UI_ACCENT;
    BlendRectWin(x0+inset,y0+inset,x0+inset+span,y0+inset+th,accent,hot?.86f:.60f);
    BlendRectWin(x0+inset,y0+inset+th,x0+inset+th,y0+inset+UIS(9),accent,hot?.72f:.44f);
    if(width>=UIS(150) && height>=UIS(56)){
        /* Wear the existing edge, not the quiet field behind words. */
        const int x=x1-width/5;
        BlendRectWin(x0+UIS(8),y1-2,x,y1-1,0xc6b59d,hot?.46f:.24f);
        BlendRectWin(x,y1-2,x+UIS(3),y1-1,0x160f0b,.74f);
        BlendRectWin(x+UIS(5),y1-2,x+UIS(12),y1-1,0xcac6b8,.50f);
    }
    const int marks=UiThemeTier()+1;
    for(int i=0;i<marks;i++) {
        const int x=x1-inset-step*i-UIS(3);
        BlendRectWin(x,y0+inset,x+UIS(3),y0+inset+th,accent,hot?.90f:.67f);
    }
}
static void UiSelectedRail(int x0,int y0,int x1,int y1,unsigned accent,float alpha) {
    const int inset=UIS(2);
    if(x1<=x0 || y1<=y0)return;
    const int w=UIS(3)<x1-x0?UIS(3):x1-x0;
    const int top=y0+inset,bottom=y1-inset;
    if(top>=bottom)return;
    BlendRectWin(x0,top,x0+w,bottom,accent,alpha);
    const int x=x1-inset-UIS(8);
    if(x>x0+w)BlendRectWin(x,bottom-UIS(1),x1-inset,bottom,accent,alpha*.60f);
}

void UiPanel9(int x0,int y0,int x1,int y1,int hot) {
    if(UiFieldCombine()){UiFieldPlate(x0,y0,x1,y1,hot);UiCorrodeRect(x0,y0,x1,y1);UiPanelSignature(x0,y0,x1,y1,hot);return;}
    if(x1<=x0 || y1<=y0)return;
    BlendRectWin(x0,y0,x1,y1,UI_BG_PANEL,1.0f);
    FrameRectWin(x0,y0,x1,y1,hot?UI_EDGE_HOT:UI_EDGE,.98f,UIS(1));
    BlendRectWin(x0+1,y0+1,x1-1,y0+UIS(3),UI_BG_SEL,.95f);
    UiCorrodeRect(x0,y0,x1,y1);
    UiPanelSignature(x0,y0,x1,y1,hot);
}


void UiCursor(int x,int y,int size,float alpha) {
    if(size<6)size=6;
    if(size>48)size=48;
    for(int line=0;line<size;line++) {
        int distance=abs(line-size/2);
        int span=size/2-distance;
        BlendRectWin(x,y+line,x+span+1,y+line+1,UI_ACCENT,alpha);
    }
}


void UiRowSel(int x0,int y0,int x1,int y1,float alpha) {
    if(UiFieldCombine()){BlendRectWin(x0,y0,x1,y1,UI_BG_SEL,alpha);UiSelectedRail(x0,y0,x1,y1,UI_FIELD_ACCENT,alpha);return;}
    BlendRectWin(x0,y0,x1,y1,UI_BG_SEL,alpha);
    UiSelectedRail(x0,y0,x1,y1,UI_ACCENT,alpha);
}


/* v2.2：分组细线 —— 中间亮两头渐隐，用于把列表分成逻辑段 */

/* ==================== v3.0 统一组件 ====================
 * 勘查报告指出：6 套手写面板、3 套选中态、7 条手写进度条。
 * 这三个函数把它们收编，新界面只允许调用这三个。
 * ==================================================== */

void UiPanel(int x0, int y0, int x1, int y1, int kind) {
    if (kind == UI_PANEL_BARE) return;
    if(UiFieldCombine() && kind!=UI_PANEL_DANGER){UiFieldPlate(x0,y0,x1,y1,kind==UI_PANEL_HOT);UiCorrodeRect(x0,y0,x1,y1);UiPanelSignature(x0,y0,x1,y1,kind==UI_PANEL_HOT);return;}
    unsigned int edge, fill;
    switch (kind) {
    case UI_PANEL_HOT:    edge = UI_EDGE_HOT;  fill = UI_BG_PANEL; break;
    case UI_PANEL_DANGER: edge = UI_DANGER;    fill = 0x00240000u;  break;
    default:              edge = UI_EDGE;      fill = UI_BG_PANEL;  break;
    }
    BlendRectWin(x0, y0, x1, y1, fill, 0.97f);
    FrameRectWin(x0, y0, x1, y1, edge, 0.95f, 1);
    if(kind!=UI_PANEL_DANGER){UiCorrodeRect(x0,y0,x1,y1);UiPanelSignature(x0,y0,x1,y1,kind==UI_PANEL_HOT);}
}

void UiRow(int x0, int y0, int x1, int y1, int state, float alpha) {
    if(UiFieldCombine()){
        if(state==UI_ROW_SEL){UiRowSel(x0,y0,x1,y1,alpha);return;}
        int hover=state==UI_ROW_HOVER,disabled=state==UI_ROW_LOCKED||state==UI_ROW_DISABLED;
        BlendRectWin(x0,y0,x1,y1,hover?UI_BG_HOVER:disabled?UI_BG_PANEL:UI_BG_ROW,.88f*alpha);
        if(hover)FrameRectWin(x0,y0,x1,y1,UI_FIELD_ACCENT,.72f*alpha,1);
        return;
    }
    switch (state) {
    case UI_ROW_SEL:
        BlendRectWin(x0, y0, x1, y1, UI_BG_SEL, 0.85f * alpha);
        UiSelectedRail(x0,y0,x1,y1,UI_ACCENT,0.95f*alpha);
        break;
    case UI_ROW_HOVER:
        BlendRectWin(x0, y0, x1, y1, UI_BG_HOVER, 0.55f * alpha);
        FrameRectWin(x0, y0, x1, y1, UI_INFO, 0.7f, 1);
        break;
    case UI_ROW_DISABLED:
        BlendRectWin(x0, y0, x1, y1, UI_BG_LOCKED, 0.60f * alpha);
        break;
    case UI_ROW_LOCKED:
        BlendRectWin(x0, y0, x1, y1, UI_BG_LOCKED, 0.85f * alpha);
        break;
    default:
        BlendRectWin(x0, y0, x1, y1, UI_BG_ROW, 0.45f * alpha);
        break;
    }
    UiCorrodeRect(x0,y0,x1,y1);
}

void UiBar(int x, int y, int w, int h, float frac, int kind, unsigned int col) {
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    unsigned int c = col;
    if (kind == UI_BAR_DANGER) c = UI_DANGER;
    else if (kind == UI_BAR_WARN) c = UI_WARN;
    BlendRectWin(x, y, x + w, y + h, 0x00202020u, 0.80f);
    if (frac > 0.0f) BlendRectWin(x, y, x + (int)((float)w * frac), y + h, c, 0.95f);
    FrameRectWin(x, y, x + w, y + h, UI_EDGE_DIM, 0.7f, 1);
}

void UiSectionRule(int cx, int y, int w) {
    int th = TextHeightWin() / 10;
    if (th < 2) th = 2;
    int half = w / 2;
    BlendRectWin(cx - half, y, cx + half, y + th, UI_ACCENT, 0.18f);
    BlendRectWin(cx - half / 4, y, cx + half / 4, y + th, UI_ACCENT, 0.55f);
}

/* 2026-11-05：**按左右边界画的分组线**。
   安全屋那几页左边有一列页签（sidebar），原来这条线是按整个面板居中的，
   会横穿到页签列里 —— 用户截图「中间那两个白线过界了」。
   现在给一个显式 x0..x1 的版本，安全屋用「内容列」的范围。 */
void UiSectionRuleSpan(int x0, int x1, int y) {
    int th = TextHeightWin() / 10;
    if (th < 2) th = 2;
    if (x1 <= x0) return;
    int cx = (x0 + x1) / 2;
    int half = (x1 - x0) / 2;
    BlendRectWin(x0, y, x1, y + th, UI_ACCENT, 0.18f);
    BlendRectWin(cx - half / 4, y, cx + half / 4, y + th, UI_ACCENT, 0.55f);
}

/* 页脚分隔线 —— 比分组线更暗，贴着面板底部 */
void UiFooterRule(int x0, int x1, int y) {
    int th = TextHeightWin() / 12;
    if (th < 2) th = 2;
    BlendRectWin(x0,y,x1,y+th,UI_EDGE,.72f);
}

/* 面板四角的 L 形角标（9-slice 的螺丝之外再补一层"仪表面板"感） */
void UiCornerMarks(int x0, int y0, int x1, int y1) {
    int arm = TextHeightWin();
    int th = TextHeightWin() / 9;
    if (th < 2) th = 2;
    /* 只画内侧两个角，和 9-slice 的螺丝错开 */
    BlendRectWin(x0 + arm, y0 + arm / 2, x0 + arm * 2, y0 + arm / 2 + th, UI_ACCENT, 0.35f);
    BlendRectWin(x0 + arm, y0 + arm / 2, x0 + arm / 2 + th, y0 + arm, UI_ACCENT, 0.35f);
    BlendRectWin(x1 - arm * 2, y1 - arm / 2, x1 - arm, y1 - arm / 2 + th, UI_ACCENT, 0.35f);
    BlendRectWin(x1 - arm / 2 - th, y1 - arm, x1 - arm / 2, y1 - arm / 2, UI_ACCENT, 0.35f);
}

void UiTitle(int cx,int y,const char* text) {
    DrawTextCenterWin(cx,y,text,UI_INK_TITLE);
    if(currentState==STATE_MAIN_MENU || perception.contamination>.05f){
        int width=TextWidthWin(text),bottom=y+TextHeightWin();
        float amount=currentState==STATE_MAIN_MENU?.35f:perception.contamination*.45f;
        for(int i=0;i<width;i+=17){unsigned h=(unsigned)(i*251+19);int length=2+(h%9);BlendRectWin(cx-width/2+i,bottom-2,cx-width/2+i+2,bottom+length,0x00802B48u,amount);}
    }
}

void UiLabel(int x, int y, unsigned int col, const char* s) {
    DrawTextWin(x, y, s, col);
}

void UiHint(int cx, int y, const char* s) {
    DrawTextCenterWin(cx, y, s, UI_INK_DIM);
}

/* An original struck, oblique coin: stepped reeded edge, two concentric die
   rims and an embossed aperture. Transparent outside the silhouette. */
int UiWalletAt(int right,int top,int scale,int amount,int labelled){
    char text[64];
    if(!pixels || renderW<=0 || renderH<=0 || winW<=0 || winH<=0)return right;
    if(labelled)snprintf(text,sizeof text,Tr("RUN GOLD %d","局内金币 %d"),amount);
    else snprintf(text,sizeof text,"%d",amount);
    const int h=(FONT_H*scale*winH+renderH-1)/renderH;
    int w=((TextSmallLiteralWidth(text)-2)*scale*winW+renderW-1)/renderW;
    int unit=h/12;if(unit<1)unit=1;
    static const char* const die[]={
      "    222211   ","  234444321  "," 23433334311 ","2343433334311",
      "2433434334311","2434322334321","2434321234311","2334332234311",
      " 23433334321 ","  2334333211 ","   22333211  ","     1111    "};
    static const unsigned brass[]={0,0x604025,0xa16b37,0xdaab58,0xffdd8b};
    const int x=right-w-unit*16,y=top+(h-unit*12)/2;
    for(int row=0;row<12;row++)for(int col=0;die[row][col];col++){
        int tone=die[row][col]-'0';
        if(tone>0 && tone<5)
            BlendRectWin(x+unit*col,y+unit*row,x+unit*(col+1),y+unit*(row+1),brass[tone],1);
    }
    UiTrack(x,y,13*unit,12*unit,"run wallet coin");
    UiDrawFloatingText(right-w,top,text,UI_GOLD,scale);
    return x;
}
int UiWalletBottom(void) {
    if(renderH<=0)return UIS(44);
    return UIS(12)+(FONT_H*TextScale()*winH+renderH-1)/renderH+UIS(6);
}
