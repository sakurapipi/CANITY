/* Skill-tree geometry, viewport ownership and drawing. */
#include "ui_field_style.h"
#include "common.h"
#include "monster_rules.h"
#include "hush.h"
#include "room_theme.h"
#include "perception.h"
#include "item_effects.h"
#include "run_rewards.h"
#include "state.h"
#include "threat_telegraph.h"
#include "wrench.h"
#include "campaign.h"
#include "daily.h"
#include "economy.h"
#include "threat.h"
#include "upgrade_run.h"
#include "wallet.h"
#include "warden.h"
#include "build_tags.h"
#include "cell_meta.h"
#include "plat.h"
#include "spider.h"
#include "control_effect.h"
#include "hatch.h"
#include "map_rooms.h"
#include "art_direction.h"
#include "achievements.h"
#include "events.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_pages.h"
#include "ui_archive.h"
#include "ui_menu.h"
#include "lang.h"
#include "weapons.h"
#include "shop.h"
#include "bench.h"
#include "lockbox.h"   /* v3.0 锁盘 */   /* v2.7 改造树 */
#include "ui_theme.h"
#include "sprites.h"
#include "relics.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "skills.h"
#include "bestiary.h"
#include "score.h"
#include "entity.h"
#include "render.h"
#include "save.h"
#include "ui_theme.h"

#include "ui_tree_path.h"
#include "system_256.h"
#include "config_256.h"
#include "difficulty.h"
#include "protocol.h"
#define SST_TEXT10 84
#define SST_GAP10  30
#define SST_WANT10 80
#define SK_WX      210.0f    /* 世界网格：列间距 */
#define SK_WY      120.0f    /* 世界网格：行间距 */
#define SK_K_MIN   0.08f
#define SK_K_MAX   2.60f
#define SK_NODE_K 0.78f
static const int kSkillList[] = {
     0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13,
    14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26,27,28,29,
    /* 2026-11-08：三个流派共 10 个节点。这里原来是手写 0..29 的字面量，
       注释却说"加节点不用改这里" —— 所以新节点一直没被画出来（界面显示 1/30）。 */
    30, 31, 32, 33,      /* 幽灵：呼吸同步 / 影步 / 静默落地 / 无形 */
    34, 35, 36,          /* 掠夺者：典当 / 赌徒 / 金币即力量 */
    37, 38, 39           /* 反击者：挣脱 / 以牙还牙 / 反杀 */,41,42,43,44,45,46,47,48,49,50
};
#define SKILL_LIST_COUNT ((int)(sizeof(kSkillList) / sizeof(kSkillList[0])))

/* ==================================================================
 * 2026-11-08：**编译期断言 —— 绘制列表必须覆盖全部节点**
 * ------------------------------------------------------------------
 * 教训：我在 skills.c 加了 10 个节点、布局算好了、测试也过了，
 * 但 `kSkillList[]` 还是手写的 0..29，界面一个都没画出来，
 * 玩家看到的是 `1 / 30 NODES`。
 *
 * 测试查的是 SKILL_COUNT，界面用的是 SKILL_LIST_COUNT —— 两个常量
 * 各自为政。这一行让它们一旦不一致就**编译不过**。
 * ================================================================ */
typedef char skill_list_must_cover_all_nodes[
    (sizeof(kSkillList) / sizeof(kSkillList[0]) == SKILL_PLAYER_COUNT) ? 1 : -1];
/* v6：中心节点取代原来的"跨支行" */
#define SKILL_CROSS_ID 25

typedef struct {
    float x, y, zoom;
    int dragging;
    int centred, tested;
    float mouseX, mouseY, dragX, dragY;
} SkillTreeViewState;
static SkillTreeViewState skillView = {.zoom = 1.0f};
typedef struct {
    SkillTreeLayout layout;
    int TH, sel, innerL, innerR, gTop, gBot;
} SkillTreeDrawContext;

static int SkillListIndex(int id) {
    for (int k = 0; k < SKILL_LIST_COUNT; k++)
        if (kSkillList[k] == id && SkillIsPlayerFacing(id)) return k;
    return -1;
}

void SkillTreeCompute(SkillTreeLayout* L) {
    int TH = TextHeightWin();
    if (TH < 8) TH = 8;
    memset(L, 0, sizeof(*L));

    int m = TH / 2;
    L->panel.left   = m;
    L->panel.top    = m;
    L->panel.right  = winW - m;
    L->panel.bottom = winH - m;
    int panelH = L->panel.bottom - L->panel.top;
    if (panelH < TH * 8) panelH = TH * 8;      /* 极小窗口兜底 */

    L->padX = (TH * 4) / 5;
    int innerL = L->panel.left + L->padX;
    int innerR = L->panel.right - L->padX;
    int innerW = innerR - innerL;

    /* 间距压缩系数：窗口越矮压得越多，下限 0.5 */
    int k10;
    {
        int avail10 = (panelH * 10) / TH;      /* 面板高度换成 TH/10 单位 */
        k10 = ((avail10 - SST_TEXT10 - SST_WANT10) * 10) / SST_GAP10;
        if (k10 < 5)  k10 = 5;
        if (k10 > 10) k10 = 10;
    }
#define SST_T(u) ((TH * (u)) / 10)                  /* 不压缩的固定高度 */
#define SST_G(u) ((TH * (u) * k10) / 100)           /* 可压缩的间距 */

    L->titleY = L->panel.top + SST_G(5);
    L->curY   = L->titleY + SST_T(10) + SST_G(2);
    L->hdrY   = L->curY   + SST_T(10) + SST_G(2);
    L->barY   = L->hdrY   + SST_T(10) + SST_G(1);
    L->gridTop = L->barY  + SST_T(2)  + SST_G(3);

    int bottom   = L->panel.bottom - SST_G(5);
    L->hintY     = bottom - SST_T(10);
    L->detail2Y  = L->hintY    - SST_G(2) - SST_T(10);
    L->detail1Y  = L->detail2Y - SST_G(2) - SST_T(10);
    L->crossBot  = L->detail1Y - SST_G(4);
    L->crossH    = SST_T(12);
    L->crossTop  = L->crossBot - L->crossH;
    L->gridBottom = L->crossTop - SST_G(4);

    /* 网格：4 行 + 3 个间隔，多出来的高度居中，不够就夹到上下限 */
    int gridH = L->gridBottom - L->gridTop;
    if (gridH < TH * 2) gridH = TH * 2;
    /* v3.4：**3 行**（12 个节点 = 4 列 × 3 行），原来 4 行 */
    int gap = TH / 3;
    if (gap < 4) gap = 4;
    int nodeH = (gridH - 2 * gap) / 3;
    if (nodeH > (TH * 26) / 10) nodeH = (TH * 26) / 10;
    if (nodeH < (TH * 14) / 10) nodeH = (TH * 14) / 10;
    L->nodeH = nodeH;

    int usedH = 3 * nodeH + 2 * gap;
    int y0 = L->gridTop + (gridH > usedH ? (gridH - usedH) / 2 : 0);
    for (int r = 0; r < 3; r++) L->rowCY[r] = y0 + r * (nodeH + gap) + nodeH / 2;
    L->rowCY[3] = L->crossTop + L->crossH / 2;
    L->rowCY[4] = L->rowCY[3];

    /* 列：4 列平分 */
    int gapX = (TH * 35) / 100;
    if (gapX < 6) gapX = 6;
    int nodeW = (innerW - (SKILL_GRID_COLS - 1) * gapX) / SKILL_GRID_COLS;
    if (nodeW < TH * 3) nodeW = TH * 3;
    L->nodeW = nodeW;
    for (int c = 0; c < SKILL_GRID_COLS; c++)
        L->colCX[c] = innerL + gapX + nodeW / 2 + c * (nodeW + gapX);

    /* v3.4：**只给 12 个活着的节点分配矩形**，退役的不占位。
       没分配的 RECT 留 0，绘制和命中测试都会跳过。 */
    /* v6：**恢复树状图的节点矩形**（4 列 × 3 行 + 底部跨支行）。
       只有活着的节点才分配矩形，退役的留 0 —— 绘制和命中都会跳过。 */
    for (int id = 0; id < SKILL_COUNT; id++)
        memset(&L->node[id], 0, sizeof(RECT));

    for (int k = 0; k < SKILL_LIST_COUNT; k++) {
        int id = kSkillList[k];
        if (!SkillIsPlayerFacing(id)) continue;
        if (id == SKILL_CROSS_ID) continue;          /* 跨支行单独处理 */
        int c = SkillNodeCol(id);
        int r = SkillNodeRow(id);
        if (c < 0 || c >= SKILL_GRID_COLS || r < 0 || r > 2) continue;
        RECT rc;
        rc.left   = L->colCX[c] - nodeW / 2;
        rc.right  = rc.left + nodeW;
        rc.top    = L->rowCY[r] - nodeH / 2;
        rc.bottom = rc.top + nodeH;
        L->node[id] = rc;
    }
    {
        RECT rc;
        rc.left   = L->colCX[0] - nodeW / 2;
        rc.right  = L->colCX[SKILL_GRID_COLS - 1] + nodeW / 2;
        rc.top    = L->crossTop;
        rc.bottom = rc.top + L->crossH;
        L->node[SKILL_CROSS_ID] = rc;
    }

#undef SST_T
#undef SST_G
}

static int SkillNodeBuyable(int id) {
    if (SkillCanBuy(id)) return 1;
    return SkillSwitchable(id) && WalletCanPayBank(SKILL_SWITCH_COST);
}

static void SkillNodeSize(int* width, int* height) {
    /* Past the overview, expand the card more gently than node spacing. */
    float scale = skillView.zoom <= SK_NODE_K ? skillView.zoom :
                  SK_NODE_K + (skillView.zoom-SK_NODE_K)*.36f;
    int w = (int)(SK_WX * .55f * scale), h = (int)(SK_WY * .62f * scale);
    /* At overview zoom the marker must still fit its actual cell. */
    if (w < 9) w = 9;
    if (h < 5) h = 5;
    *width=w; *height=h;
}

static void SkillWorldPos(int id, float* wx, float* wy) {

    /* 把 0..1 映射到世界坐标的宽高 */
    /* 世界尺度 ×6：
       归一化间距 0.10 → 世界 0.60·SK_WX，而节点宽 0.55·SK_WX，
       间距 > 宽度，节点才不会叠在一起。
       （×4 时间距只有 0.40·SK_WX < 0.78·SK_WX —— 实测截图里
         节点全糊成一片大矩形，这次修掉。） */
    *wx = SkillNodeX(id) * SK_WX * 6.0f;
    *wy = SkillNodeY(id) * SK_WY * 6.0f;
}

int  SkillViewZoom(void)  { return (int)(skillView.zoom * 100.0f); }

static RECT SkillGraphArea(SkillTreeLayout layout,int th);
static RECT SkillCameraBounds(void) {
    SkillTreeLayout layout; SkillTreeCompute(&layout);
    return SkillGraphArea(layout,TextHeightWin());
}
void SkillCenterOn(int id) {
    RECT a=SkillCameraBounds();
    float wx, wy;
    SkillWorldPos(id, &wx, &wy);
    int nodeW, nodeH; SkillNodeSize(&nodeW,&nodeH);
    skillView.x = (a.left+a.right)*.5f - (wx * skillView.zoom + (float)nodeW * 0.5f);
    skillView.y = (a.top+a.bottom)*.5f - (wy * skillView.zoom + (float)nodeH * 0.5f);
    uiDirty = 1;
}

void SkillResetView(void) {
    float minX=1e9f,minY=1e9f,maxX=-1e9f,maxY=-1e9f;
    for (int id=0; id<SKILL_COUNT; id++) {
        if(!SkillIsPlayerFacing(id))continue;
        float x,y; SkillWorldPos(id,&x,&y);
        if(x<minX)minX=x;
        if(x>maxX)maxX=x;
        if(y<minY)minY=y;
        if(y>maxY)maxY=y;
    }
    RECT a=SkillCameraBounds();
    /* The world anchor is the top-left corner, not the centre.  Measure the
       same non-linear card dimensions as painting and hit testing use. */
    int w,h,pad=UIS(7)+3;
    float lo=SK_K_MIN,hi=SK_NODE_K;
    for(int i=0;i<20;++i){
        float z=(lo+hi)*.5f; skillView.zoom=z;SkillNodeSize(&w,&h);
        if((maxX-minX)*z+w+2*pad<=a.right-a.left &&
           (maxY-minY)*z+h+2*pad<=a.bottom-a.top)lo=z;
        else hi=z;
    }
    skillView.zoom=lo;SkillNodeSize(&w,&h);
    skillView.x=(a.left+a.right-w-(minX+maxX)*lo)*.5f;
    skillView.y=(a.top+a.bottom-h-(minY+maxY)*lo)*.5f;
    uiDirty=1;
}

void SkillZoomAt(float factor, int mx, int my) {
    float k0 = skillView.zoom, k2 = k0 * factor;
    if (k2 < SK_K_MIN) k2 = SK_K_MIN;
    if (k2 > SK_K_MAX) k2 = SK_K_MAX;
    if (k2 == k0) { uiDirty = 1; return; }
    skillView.x = (float)mx - ((float)mx - skillView.x) * (k2 / k0);
    skillView.y = (float)my - ((float)my - skillView.y) * (k2 / k0);
    skillView.zoom = k2;
    uiDirty = 1;
}

void SkillDragStart(int mx, int my) {
    skillView.dragging = 1;
    skillView.mouseX = (float)mx; skillView.mouseY = (float)my;
    skillView.dragX = skillView.x; skillView.dragY = skillView.y;
}

void SkillDragMove(int mx, int my) {
    if (!skillView.dragging) return;
    skillView.x = skillView.dragX + ((float)mx - skillView.mouseX);
    skillView.y = skillView.dragY + ((float)my - skillView.mouseY);
    uiDirty = 1;
}

void SkillDragEnd(void) { skillView.dragging = 0; }

int SkillDragWasClick(void) {
    float dx = skillView.x - skillView.dragX;
    float dy = skillView.y - skillView.dragY;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    return skillView.dragging && dx<4.0f && dy<4.0f;
}

int  SkillIsDragging(void) { return skillView.dragging; }

static int SkSX(float wx) { return (int)(wx * skillView.zoom + skillView.x); }

static int SkSY(float wy) { return (int)(wy * skillView.zoom + skillView.y); }

static int SkillFooterTop(SkillTreeLayout layout,int th);

static RECT SkillGraphArea(SkillTreeLayout layout,int th) {
    /* The dossier begins one line above its title. Draws and hit tests use
     * exactly the same half-open graph rectangle. */
    int top=layout.curY+th+th/2, end=SkillFooterTop(layout,th)-th*winH/renderH-5;
    return (RECT){layout.panel.left+layout.padX,top,layout.panel.right-layout.padX,end};
}
static int SkillRouteParent(int id) {
    return SkillIsPlayerFacing(id) && id!=SK_ORIGIN?SkillEdgeNeighbor(id,0):-1;
}
static const unsigned rankInk[4]={0x83909E,0xF2C36B,0x76CAF0,0xE1D4FB};
static const unsigned rankFill[4]={0x202A33,0x382F23,0x203746,0x342F43};
static void SkillCardRank(RECT r,int rank,int canBuy,int selected,const char* name) {
    int w=r.right-r.left,h=r.bottom-r.top;
    unsigned ink=rank?rankInk[rank]:(canBuy?UI_INK:UI_INK_DIM);
    if(w<16 || h<11){
        BlendRectWin(r.left,r.top,r.right,r.bottom,selected?UI_ACCENT:ink,1);
        if(selected)FrameRectWin(r.left-1,r.top-1,r.right+1,r.bottom+1,UI_INK,1,1);
        return;
    }
    if(UiFieldCombine())UiFieldPlate(r.left,r.top,r.right,r.bottom,selected);
    else BlendRectWin(r.left,r.top,r.right,r.bottom,rank?rankFill[rank]:UI_BG_ROW,1);
    FrameRectWin(r.left,r.top,r.right,r.bottom,ink,rank?.85f:canBuy?.8f:.55f,1);
    if(rank) {
        unsigned stops[4]={0xF2C36B,0x90D8C9,0x76CAF0,0xCCA8E5};
        int band=h/16+1;
        if(rank!=3)BlendRectWin(r.left,r.top,r.right,r.top+band,ink,1);
        else for(int i=0;i<4;++i)
            BlendRectWin(r.left+w*i/4,r.top,r.left+w*(i+1)/4,r.top+band,stops[i],1);
    }
    if(selected) {
        FrameRectWin(r.left-3,r.top-3,r.right+3,r.bottom+3,0x121A22,1,2);
        FrameRectWin(r.left-4,r.top-4,r.right+4,r.bottom+4,UI_ACCENT,1,1);
    }
    /* One engraved Roman numeral is independent of color, text atlas and
     * renderer scale. It follows the actual card, never floats outside. */
    int unit=h/26+1, stem=unit, glyphW=3*unit, glyphH=h*32/100;
    int minH=(5*winH+renderH-1)/renderH;
    if(glyphH<minH)glyphH=minH;
    if(glyphH>h-6)glyphH=h-6;
    if(rank && rank*(glyphW+unit)>w-4){unit=stem=1;glyphW=3;}
    int total=rank?rank*glyphW+(rank-1)*unit:0, pad=w/19+2;
    char label[40];snprintf(label,sizeof label,"%s",name);
    if(UiRoleWidth(label,UI_FONT_META)>w-pad*2)label[0]=0;
    int textH=UiRoleHeight(UI_FONT_META);
    int show=*label && h-4>=(rank?glyphH+textH+6:textH);
    if(rank) {
        int x=(r.left+r.right-total)/2;
        int y=show?r.top+3+(h-glyphH-textH-6)/5:(r.top+r.bottom-glyphH)/2;
        for(int i=0;i<rank;++i,x+=glyphW+unit) {
            BlendRectWin(x,y,x+glyphW,y+stem,ink,1);
            BlendRectWin(x+unit,y,x+unit+stem,y+glyphH,ink,1);
            BlendRectWin(x,y+glyphH-stem,x+glyphW,y+glyphH,ink,1);
        }
        if(show)UiRoleText((r.left+r.right-UiRoleWidth(label,UI_FONT_META))/2,y+glyphH+2,label,UI_INK,UI_FONT_META);
    }else if(show){
        UiRoleText((r.left+r.right-UiRoleWidth(label,UI_FONT_META))/2,(r.top+r.bottom-textH)/2,label,canBuy?UI_INK:UI_INK_DIM,UI_FONT_META);
    }
}
static void DrawSkillTreeCanvas(const SkillTreeDrawContext* context) {
    int sel=context->sel;
    RECT area=SkillGraphArea(context->layout,context->TH);
    RECT boxes[SKILL_COUNT];
    for(int id=0;id<SKILL_COUNT;++id)boxes[id]=SkillNodeRect(id);
    for(int id=0;id<SKILL_COUNT;++id) {
        if(!SkillIsPlayerFacing(id))continue;
        RECT target=boxes[id];
        for(int e=0;e<SkillEdgeCount(id);++e){
            int pre=SkillEdgeNeighbor(id,e);if(!SkillIsPlayerFacing(pre))continue; RECT source=boxes[pre];
            int x0=(source.left+source.right)/2,y0=(source.top+source.bottom)/2;
            int dx=(target.left+target.right)/2-x0,dy=(target.top+target.bottom)/2-y0;
            int steps=abs(dx)>abs(dy)?abs(dx):abs(dy);
            if(steps<1 || steps>12000)continue;
            int lit=SkillOwned(pre),route=id==sel || pre==sel;
            for(int step=0;step<=steps;step+=3) {
                if(!lit && (step/9)%2)continue;
                int x=x0+(int)((float)dx*step/steps),y=y0+(int)((float)dy*step/steps);
                if(x>=area.left && x+2<area.right && y>=area.top && y+2<area.bottom)
                    BlendRectWin(x,y,x+2,y+2,route?UI_INFO:(lit?UI_ACCENT:0x5C748B),.95f);
            }
        }
    }
    int hovered=-1;
    /* Selected card on top in an extremely tight overview; input mirrors it. */
    for(int k=0;k<=SKILL_LIST_COUNT;++k) {
        int id=k==SKILL_LIST_COUNT?sel:kSkillList[k];
        if(!SkillIsPlayerFacing(id) || (k<SKILL_LIST_COUNT && id==sel))continue;
        RECT r=boxes[id];
        if(!TreeContains(area,r))continue;
        if(g_mousePos.x>=r.left && g_mousePos.x<r.right && g_mousePos.y>=r.top && g_mousePos.y<r.bottom)hovered=id;
        SkillCardRank(r,SkillClampRank(id,skillRank[id]),SkillNodeBuyable(id),id==sel,SkillShortName(id));
    }
    if(sel!=SK_ORIGIN) {
        int tip=TreeRouteTip(sel,SKILL_COUNT,SkillRouteParent,SkillArchetype);
        TreeDrawTerminal(tip,SkillArchetypeName(SkillArchetype(sel),g_lang==LANG_ZH),
                         area,SKILL_COUNT,boxes,UI_INFO);
    }
    if(hovered>=0)TreeHoverName(area,boxes[hovered],hovered,SkillDisplayName(hovered));
}

static int BuildPreviewHeight(void){
    return CanityRules256Active()?2*(TextMediumLiteralHeight()+UIS(2)):0;
}
static int SkillFooterTop(SkillTreeLayout layout,int th) {
    /* Dossier glyphs are measured in window pixels, including at 25%. */
    int titleHeight=th*winH/(renderH>0?renderH:1);
    return layout.panel.bottom-2*th-titleHeight-2*TextMediumLiteralHeight()-UIS(14)-BuildPreviewHeight();
}
static void DrawBuildPreview(RECT room){
    if(!CanityRules256Active())return;
    int role=(int)protocolProfile.selected;if(role<0||role>3)role=0;
    SysBuildPreview p;Sys256ComputeBuildPreview(role,difficulty,&p);
    int mid=(room.top+room.bottom)/2;char line[180];
    snprintf(line,sizeof line,Tr("F1 LIT / %s / %s | SAN %.0f / BAT %.0f / STA %.0f",
              "一层明区 / %s / %s | 理智 %.0f / 电量 %.0f / 体力 %.0f"),
             ProtocolRoleName(role),g_lang==LANG_ZH?DiffNameZh(difficulty):DiffNameEn(difficulty),
             (double)p.sanityCap,(double)p.batteryCap,(double)p.staminaCap);
    if(UiRoleWidth(line,UI_FONT_BODY)>room.right-room.left)
        snprintf(line,sizeof line,Tr("F1 / SAN%.0f BAT%.0f STA%.0f","一层 理%.0f 电%.0f 耐%.0f"),
                 (double)p.sanityCap,(double)p.batteryCap,(double)p.staminaCap);
    UiRoleText(room.left,room.top,line,UI_INFO,UI_FONT_BODY);
    snprintf(line,sizeof line,Tr("MOVE %.2f | NOISE x%.2f | LIGHT %.2f/s | SAN -%.3f/s | PARRY %.2fs",
              "移动 %.2f | 噪声 ×%.2f | 照明 %.2f/s | 理智 -%.3f/s | 反制 %.2fs"),
             (double)p.moveSpeed,(double)p.noiseMul,(double)p.flashDrainMul,
             (double)p.sanityDrainPerSec,(double)p.perfectWindowSec);
    if(UiRoleWidth(line,UI_FONT_BODY)>room.right-room.left)
        snprintf(line,sizeof line,Tr("M%.2f N%.2f L%.2f/s S%.3f/s P%.2fs","速%.2f 噪%.2f 灯%.2f/s 理%.3f/s 反%.2fs"),
                 (double)p.moveSpeed,(double)p.noiseMul,(double)p.flashDrainMul,(double)p.sanityDrainPerSec,(double)p.perfectWindowSec);
    UiRoleText(room.left,mid,line,UI_INFO,UI_FONT_BODY);
}

static void DrawSkillTreeDetails(const SkillTreeDrawContext* context) {
    SkillTreeLayout L = context->layout;
    int TH = context->TH;
    int sel = context->sel;
    int innerL = context->innerL;
    int innerR = context->innerR;
    /* ---------- 底部固定：缩放值 + 详情 + 提示 ---------- */
    {
        const SkillDef* d = &skillDefs[sel];
        int dy = SkillFooterTop(L,TH);
        char b[128];

        int rank=SkillClampRank(sel,skillRank[sel]);
        const char *branch=SkillArchetypeName(SkillArchetype(sel),g_lang==LANG_ZH);
        snprintf(b,sizeof b,Tr("PATH: %s   |   RANK %d/%d","分支：%s   |   等级 %d/%d"),
                 branch,rank,d->maxRank);
        int lineH=TH*winH/renderH;
        /* Retuned owners keep the existing notice in the remaining space. */
        int zoomWidth=TextWidthWin("2.60x")*winW/renderW+UIS(6);
        RECT tag={innerL,dy-lineH,innerR-zoomWidth,dy};
        UiFitSettingLine(tag,b,UI_INFO,-1);
        if (SkillOwned(sel) && (sel==SK_DECOY || sel==SK_HUSH_ECHO || sel==SK_ECHO_MAPPING)) {
            int used=TextWidthWin(b)*winW/renderW;
            RECT note={innerL+used+UIS(12),tag.top,tag.right,tag.bottom};
            UiFitSettingLine(note,Tr("Retuned skill / Your rank was kept","技能已调整，已保留等级"),UI_GOLD,-1);
        }
        snprintf(b,sizeof b,"%.2fx",skillView.zoom);
        UiFitSettingLine((RECT){innerR-zoomWidth,dy-lineH,innerR,dy},b,UI_INK_DIM,1);
        int costNow = SkillCost(sel);
        if(costNow>=0)costNow+=d->coreCost*GOLD_PER_CORE;
        if(SkillSwitchable(sel))costNow=SKILL_SWITCH_COST;
        int titleWidth=innerR-innerL;
        if(costNow>=0){
            char price[32];
            snprintf(price,sizeof price,"%s %d",Tr("COST","价格"),costNow);
            int costWidth=TextWidthWin(price)*winW/renderW;
            titleWidth-=costWidth+UIS(16);
            DrawTextWin(innerR-costWidth,dy,price,UI_GOLD);
        }
        snprintf(b,sizeof b,"%s",SkillDisplayName(sel));
        ClampRowText(b,titleWidth);
        DrawTextWin(innerL,dy,b,UI_INK_TITLE);
        int previewEnd=L.panel.bottom-TH*2-UIS(3);
        int previewTop=previewEnd-BuildPreviewHeight();
        UiDossierText(SkillDisplayDescription(sel),innerL,dy+TH*winH/renderH+UIS(3),innerR-innerL,
                      previewTop,UI_INK);
        DrawBuildPreview((RECT){innerL,previewTop,innerR,previewEnd});

        {
            const char* st; unsigned int sc;
            if (!SkillCanEquipInProfile(sel)) {st=Tr("RETIRED / NO PURCHASE", "已停用，无需购买");sc=0x008A8A8Au;}
            else if (SkillSwitchable(sel)) { st=WalletCanPayBank(SKILL_SWITCH_COST)?Tr("ENTER TO EQUIP CROWN", "回车切换流派王冠"):Tr("BANK GOLD REQUIRED TO SWITCH", "切换王冠需要银行金币"); sc=0x00E0BD72u; }
            else if (skillRank[sel] >= d->maxRank) { st = Tr("ALREADY MAXED", "已满级"); sc = 0x0060FF90u; }
            else if (!(d->prereq < 0 || skillRank[d->prereq] > 0)) { static char required[160];snprintf(required,sizeof(required),Tr("FIRST UNLOCK: %s","先解锁：%s"),SkillDisplayName(d->prereq));st=required; sc = 0x00FF8080u; }
            else if (!SkillKeystoneUnlocked(sel)) { st = Tr("INVEST 5 POINTS IN THIS ARCHETYPE", "本流派需先投入五点"); sc = 0x00FF8080u; }
            else if (!WalletCanPayBank(costNow)) { st = Tr("NOT ENOUGH GOLD", "金币不够"); sc = 0x00FF8080u; }
            else if (!SkillCanBuy(sel)) { st = Tr("REQUIRES ALL CONNECTED NODES", "需要点亮全部连线前置"); sc = 0x00FF8080u; }
            else { st = Tr("ENTER / SPACE / CLICK TO BUY", "回车、空格或左键购买"); sc = 0x0060FF90u; }
            char status[160];snprintf(status,sizeof(status),"%s",st);
            ClampRowText(status,innerR-innerL-UIS(150));
            DrawTextWin(innerL,L.panel.bottom-TH*2,status,sc);
            RECT button;HubPurchaseRect(&button);
            int enabled=SkillCanBuy(sel) || (SkillSwitchable(sel)&&WalletCanPayBank(SKILL_SWITCH_COST));
            UiRow(button.left,button.top,button.right,button.bottom,enabled?UI_ROW_SEL:UI_ROW_DISABLED,1.0f);
            DrawTextCenterWin((button.left+button.right)/2,(button.top+button.bottom-TH)/2,
                              SkillSwitchable(sel)?Tr("EQUIP","装备"):Tr("BUY","购买"),enabled?UI_ACCENT:UI_INK_DIM);
        }
    }
    /* 2026-11-08：标题放到最上层 —— chrome 永远在内容之上 */
    DrawTitleWin(Tr("THREE PATHS", "三途技能网"), L.titleY, UI_ACCENT);

    /* Pin the instructions below the purchase target and above the frame.
     * Text metrics are in framebuffer pixels, so fit the actual ink rectangle. */
    {
        RECT buy;HubPurchaseRect(&buy);
        int gap=(winH+renderH-1)/renderH;
        RECT hint={innerL,buy.bottom+gap,innerR,L.panel.bottom-gap};
        const char *keys=Tr("TAB BRANCH / P PREREQUISITE / HOME RESET / WHEEL ZOOM / ENTER BUY",
                            "TAB换分支  P看前置  HOME复位  滚轮缩放  回车购买");
        if(TextSmallLiteralWidth(keys)*winW/renderW>hint.right-hint.left)
            keys=Tr("TAB PATH / P PREV / HOME RESET / ENTER BUY","TAB分支  P前置  HOME复位  回车购买");
        UiFitSettingLine(hint,keys,UI_INK_DIM,0);
    }

    /* 2026-11-06：左侧 + / - 缩放按钮 */
    DrawHubZoomButtons();

    /* 2026-11-06（用户实测：**点进技能树就退不出去**）
       底层有 ESC，但：① 全屏时浏览器会吃掉 ESC ② 界面上找不到它。
       所以在左上角画一个明确的「返回」按钮，鼠标/触屏都能点。 */
    {
        int bx0, by0, bx1, by1;
        HubBackButtonRect(&bx0, &by0, &bx1, &by1);
        BlendRectWin(bx0, by0, bx1, by1, 0x00101418u, 0.90f);
        FrameRectWin(bx0, by0, bx1, by1, 0x00607080u, 0.95f, UIS(2));
        DrawTextCenterWin((bx0 + bx1) / 2, (by0 + by1) / 2 - TextHeightWin() / 2,
                          Tr("BACK", "返回"), UI_ACCENT);
    }
}

void DrawSkillTree(void) {
    /* v6 **自检接线** —— SkillsSelfTest 原来全工程 0 调用点，
       护栏写好了却没人用。这里在首次进入技能树时跑一次，
       失败就把原因写进 pickupMsg（玩家和开发都能看到）。 */
    {
        if (!skillView.tested) {
            skillView.tested = 1;
            /* v6 **自检失败不再弹窗给玩家** ——
               这是给开发看的护栏，玩家看到 "SKILL DATA ERROR: 35"
               只会以为游戏坏了。改成静默（需要排查时加 DSH_SKILL_DEBUG）。 */
            /* v7 第 ㊿ 轮：**结果不再丢掉**
               原来 `(void)r;` 把返回值扔了 —— 护栏装了没插电。
               现在失败时写进 output debug 字符串，开发能看到，
               玩家不受打扰。 */
            {
                int r = SkillsSelfTest();
                if (r) {
                    char m[96];
                    snprintf(m, sizeof(m),
                             "[CANITY] SKILL DATA SELF-TEST FAILED: code=%d "
                             "(SKILL_TOTAL_COST vs real table)", r);
                    PlatLog(m);
                }
            }
        }
    }
    SkillTreeLayout L;
    SkillTreeCompute(&L);
    int TH = TextHeightWin();
    int sel = hubSelection;
    if (SkillListIndex(sel) < 0) sel = kSkillList[0];
    hubSelection = sel;

    /* 首次进入把视图居中到第 0 行 */
    /* ===== v6 **相机自愈守卫** =====
       用户截图：进 HUB 一个节点都看不到（整页空白），说明 skillView.x/skillView.y 跑飞了
       （NaN / 巨大值），所有节点被 gTop..gBot 裁掉。
       这里每帧检查一次，只要状态非法就强制回到选中节点。 */
    {
        int bad = 0;
        if (!(skillView.zoom >= SK_K_MIN && skillView.zoom <= SK_K_MAX)) bad = 1;
        if (!(skillView.x > -20000.0f && skillView.x < 20000.0f)) bad = 1;
        if (!(skillView.y > -20000.0f && skillView.y < 20000.0f)) bad = 1;
        if (bad) { skillView.zoom = 0.78f; SkillCenterOn(hubSelection); }
    }
    /* 首次进入：居中到第一行 */
    {
        if (!skillView.centred) {
            skillView.centred = 1;
            SkillResetView();
        }
    }


    int innerL = L.panel.left + L.padX;
    int innerR = L.panel.right - L.padX;
    int gTop = L.curY + TH + TH / 2;          /* 图区上界 */
    int gBot = SkillFooterTop(L,TH);        /* 图区下界 = 详情条顶边 */
    /* v6 **图区下界要留够详情条的空间** ——
       详情条三行从 panel.bottom - TH*4 开始，而节点高 0.62*SK_WY*skillView.zoom，
       原来 gBot 正好等于详情首行 y，第 3 行的节点会压上去。
       再让出「一个节点高 + 半行」，保证压不到。 */
    /* ---------- 顶部固定栏 ---------- */
    /* 2026-11-08（实机反馈）：标题原来画在节点**之前**，
       节点压上去把 "SKILL TREE" 盖成 "SK*LL T**EE"。
       这里只留一个占位的绘制标记，真正的标题挪到节点循环之后。 */
    {
        int owned=0,visible=0;
        for(int id=0;id<SKILL_COUNT;id++)if(SkillIsPlayerFacing(id)){++visible;if(skillRank[id]>0)++owned;}
        char b[80];
        int l,t,r,end;HubBackButtonRect(&l,&t,&r,&end);
        int rowH=TH*winH/renderH;
        snprintf(b,sizeof b,Tr("%d / %d NODES","%d / %d 节点"),owned,visible);
        int left=L.curY<end?r+UIS(8):innerL;
        UiFitSettingLine((RECT){left,L.curY,(innerL+innerR)/2,L.curY+rowH},b,UI_INFO,-1);
        snprintf(b,sizeof b,Tr("GOLD %d","金币 %d"),bankGold);
        UiFitSettingLine((RECT){(innerL+innerR)/2,L.curY,innerR,L.curY+rowH},b,UI_GOLD,1);
    }

    const SkillTreeDrawContext context = { L, TH, sel, innerL, innerR, gTop, gBot };
    DrawSkillTreeCanvas(&context);
    DrawSkillTreeDetails(&context);
}

void SkillFocusNode(int id) {
    /* v6 **相机跟随选中项** ——
       用户：「WASD 移动会丢失目标，地图太大」。
       原来只在节点跑出 18%~82% 才整块平移一次，节点能停在很靠边的位置，
       缩到 0.45x 时整棵树才 356px 宽，目标很容易看不见。
       现在按轴分别修正：目标落在中央安全带（横 30%~70%、纵 24%~60%）
       之外就把它拉回中心，轴间独立，不会来回抖。 */
    float wx, wy;
    SkillWorldPos(id, &wx, &wy);
    int nodeW, nodeH; SkillNodeSize(&nodeW,&nodeH);
    float cx = wx * skillView.zoom + skillView.x + (float)nodeW * 0.5f;
    float cy = wy * skillView.zoom + skillView.y + (float)nodeH * 0.5f;
    RECT a=SkillCameraBounds();
    float tx=(a.left+a.right)*.5f,ty=(a.top+a.bottom)*.5f;
    int moved=0;
    if(cx-nodeW*.5f<a.left+4 || cx+nodeW*.5f>a.right-4){skillView.x+=tx-cx;moved=1;}
    if(cy-nodeH*.5f<a.top+4 || cy+nodeH*.5f>a.bottom-4){skillView.y+=ty-cy;moved=1;}
    if (moved) uiDirty = 1;
}

RECT SkillNodeRect(int id) {
    RECT r={0,0,0,0}; if(!SkillIsPlayerFacing(id)) return r;
    int w,h; SkillNodeSize(&w,&h);
    float x,y; SkillWorldPos(id,&x,&y);
    r.left=SkSX(x); r.top=SkSY(y); r.right=r.left+w; r.bottom=r.top+h;
    return r;
}

int SkillNodeHitTest(int mx, int my) {
    SkillTreeLayout layout; SkillTreeCompute(&layout);
    RECT area=SkillGraphArea(layout,TextHeightWin());
    if(mx<area.left || mx>=area.right || my<area.top || my>=area.bottom)return -1;
    /* Reverse actual paint order, including the elevated selected card. */
    for(int k=SKILL_LIST_COUNT;k>=0;--k) {
        int id=k==SKILL_LIST_COUNT?hubSelection:kSkillList[k];
        if(!SkillIsPlayerFacing(id))continue;
        RECT r=SkillNodeRect(id);
        if(TreeContains(area,r) && mx>=r.left && mx<r.right && my>=r.top && my<r.bottom)return id;
    }
    return -1;
}

int SkillPickAt(int x,int y){
    if(currentState!=STATE_SKILL_PICK)return -1;
    MenuGeo g=GetMenuGeo();
    for(int i=0;i<INRUN_CHOICES;i++){
        RECT r=RowRect(g,i);
        if(skillPickOptions[i]>=0 && x>=r.left && x<r.right && y>=r.top && y<r.bottom)return i;
    }return -1;
}
