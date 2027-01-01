#include "system_256.h"
#include "common.h"
#include "economy.h"
#include "state.h"
#include "ui_menu.h"
#include "loop_private.h"
#include "shop.h"
#include "run_rewards.h"
#include "wallet.h"
#include "daily.h"
#include "threat_tier.h"
#include "ui_field_style.h"
/* src/domain/ui/ui_pages.c —— 成就页 + 文本工具
 *
 * 第 1 轮（2026-11-08）从 ui.c 原样搬过来，逻辑一行没改。
 * 契约：include/ui_pages.h
 */
#include "ui_theme.h"
#include "render.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "lang.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_pages.h"
#include "ui_archive.h"
#include "achievements.h"
#include "art_direction.h"   /* PAL_* 调色板 */

/* AchGeo 的类型定义在 include/ui_pages.h（避免两处各写一份）*/

void AchCompute(AchGeo* A) {
    int TH = TextHeightWin();
    if (TH < 8) TH = 8;
    memset(A, 0, sizeof(*A));
    A->count = AchVisibleCount() + 1;          /* + Back */
    A->padX = TH;

    int panelW = TH * 24;
    if (panelW > winW - TH) panelW = winW - TH;
    if (panelW < TH * 12) panelW = TH * 12;

    int maxH = winH - TH;
    int titleH   = TH;
    int gapTop   = (TH * 6) / 10;
    int gapRows  = (TH * 6) / 10;
    int gapStrip = (TH * 4) / 10;
    int stripH   = TH*3;     /* 两行说明 */
    int gapBot   = (TH * 5) / 10;
    int fixed = titleH + gapTop + gapRows + gapStrip + stripH + gapBot;

    int visible = A->count;
    if (visible > ACH_VISIBLE_ROWS) visible = ACH_VISIBLE_ROWS;
    int rowH = (TH * 13) / 10;
    /* 窗口不够高就少显示几行，不把文字压扁 */
    while (visible > 5 && fixed + visible * rowH > maxH) visible--;
    A->visible = visible;

    int avail = maxH - fixed;
    rowH = (visible > 0) ? avail / visible : rowH;
    if (rowH > (TH * 15) / 10) rowH = (TH * 15) / 10;
    if (rowH < (TH * 11) / 10) rowH = (TH * 11) / 10;
    A->rowH = rowH;

    int panelH = fixed + visible * rowH;
    if (panelH > maxH) panelH = maxH;

    int left = (winW - panelW) / 2;
    A->panel.left = left;
    A->panel.right = left + panelW;
    A->panel.top = (winH - panelH) / 2;
    A->panel.bottom = A->panel.top + panelH;

    A->titleY = A->panel.top + gapTop;
    A->firstY = A->titleY + titleH + gapRows;
    A->stripRuleY = A->firstY + visible * rowH + gapStrip;
    A->stripY1 = A->stripRuleY + (TH * 3) / 10;
    A->stripY2 = A->panel.bottom-TH-gapBot;
}

int WrapText(const char* text, int availPx, char lines[][96], int maxLines) {
    int n = 0;
    char cur[96] = "";
    const char* p = text;
    while (*p && n < maxLines) {
        const char* sp = strchr(p, ' ');
        int len = sp ? (int)(sp - p) : (int)strlen(p);
        char word[48];
        if (len > 47) len = 47;
        memcpy(word, p, (size_t)len);
        word[len] = 0;
        char cand[160];
        if (cur[0]) snprintf(cand, sizeof(cand), "%s %s", cur, word);
        else        snprintf(cand, sizeof(cand), "%s", word);
        if (cur[0] && TextWidthWin(cand) > availPx) {
            snprintf(lines[n++], 96, "%s", cur);
            snprintf(cur, sizeof(cur), "%s", word);
        } else {
            snprintf(cur, sizeof(cur), "%.95s", cand);
        }
        p += len;
        while (*p == ' ') p++;
    }
    if (cur[0] && n < maxLines) snprintf(lines[n++], 96, "%s", cur);
    return n;
}

void ClampRowText(char* buf, int availPx) {
    if (availPx<=0) { buf[0]=0; return; }
    if (TextWidthWin(buf)<=availPx) return;
    size_t n=strlen(buf);
    while(n>0) {
        size_t k=n-1;
        while(k>0 && ((unsigned char)buf[k]&0xC0)==0x80) --k;
        buf[k]=0; n=k;
        if(TextWidthWin(buf)+TextWidthWin("..")<=availPx) {
            strcat(buf,".."); return;
        }
    }
    if(TextWidthWin("..")<=availPx) strcpy(buf,"..");
}

void UiDrawAchievementsPage(MenuGeo g) {
    AchGeo a;
    AchCompute(&a);
    int line = TextHeightWin();
    int left = a.panel.left + a.padX, right = a.panel.right - a.padX;
    int inner = right - left;
    UiPanel9(a.panel.left, a.panel.top, a.panel.right, a.panel.bottom, 0);
    DrawTextCenterWin((left + right) / 2, a.titleY, Tr("ACHIEVEMENTS", "成就"), UI_ACCENT);
    UiFitSettingLine((RECT){left,a.titleY,left+(right-left)/3,a.titleY+TextHeightWin()}, Tr(AchCatNameEn(achFilter), AchCatNameZh(achFilter)), UI_INK,-1);
    int done = AchUnlockedInFilter(), total = AchVisibleCount();
    char count[24];
    snprintf(count, sizeof(count), "%d/%d", done, total);
    DrawTextWin(right - TextWidthWin(count), a.titleY, count, UI_ACCENT);
    int trackY = a.firstY - UIS(5);
    BlendRectWin(left, trackY, right, trackY + UIS(2), UI_EDGE, 1);
    if (total)
        BlendRectWin(left, trackY, left + inner * done / total, trackY + UIS(2), UI_ACCENT, 1);
    for (int i = 0; i < a.visible && g.scrollOffset + i < a.count; i++) {
        int row = g.scrollOffset + i;
        int y0 = a.firstY + i * a.rowH;
        int y = y0 + (a.rowH - line) / 2;
        UiRow(left, y0, right, y0 + a.rowH - UIS(2),
              row == achSelection ? UI_ROW_SEL : UI_ROW_NORMAL, 1);
        int id = AchIdAtRow(row);
        if (id < 0) {
            DrawTextWin(left + line / 2, y, Tr("BACK", "返回"), UI_INK);
            continue;
        }
        const AchDef *def = &kAchDefs[id];
        const Achievement *entry = &g_achievements[id];
        int locked = !entry->unlocked;
        char name[100], progress[40], reward[24];
        snprintf(name, sizeof(name), "%s", locked && def->hidden ? "???" : Tr(def->nameEn, def->nameZh));
        if (!locked)
            snprintf(progress, sizeof(progress), "%s", Tr("DONE", "已完成"));
        else if (def->hidden)
            snprintf(progress, sizeof(progress), "?");
        else if (def->kind == AK_FLAG)
            snprintf(progress, sizeof(progress), "%s", Tr("TO DO", "未完成"));
        else
            snprintf(progress, sizeof(progress), "%d/%d",
                     entry->progress > entry->target ? entry->target : entry->progress, entry->target);
        reward[0] = 0;
        if (locked) snprintf(reward, sizeof(reward), "+%d", def->reward);
        int progressX = right - line / 2 - TextWidthWin(progress);
        int rewardX = progressX - line / 2 - TextWidthWin(reward);
        ClampRowText(name, rewardX - left - line * 2);
        DrawTextWin(left + line / 2, y, name, locked ? UI_INK : UI_INK_DIM);
        if (locked) DrawTextWin(rewardX, y, reward, UI_ACCENT);
        DrawTextWin(progressX, y, progress, locked ? UI_INK_DIM : UI_ACCENT);
    }

    int id = AchIdAtRow(achSelection);
    const char *detail = Tr("RETURN TO MAIN MENU", "返回主菜单");
    if (id >= 0) {
        const AchDef *def = &kAchDefs[id];
        detail = def->hidden && !g_achievements[id].unlocked
            ? Tr("HIDDEN CHALLENGE", "隐藏挑战")
            : Tr(def->descEn, def->descZh);
    }
    UiDossierText(detail,left,a.stripY1,inner,a.stripY2,UI_INK);
    UiFitSettingLine((RECT){left,a.stripY2,right,a.panel.bottom-TextHeightWin()/4},Tr("TAB / Q / E: CATEGORY","TAB / Q / E：切换分类"),UI_INK_DIM,-1);
}

/* ------------------------------------------------------------------
 * 2026-11-08（实机反馈）：躲柜子时的威胁分档
 * ------------------------------------------------------------------
 * 三段全覆盖，不再留空白区：
 *   < 8 格    → 0（它在外面找你）
 *   8~12 格   → 1（它在附近）
 *   > 12 格   → 2（外面安静了）
 * 没有怪时 TelegraphNearestDist 返回 1e9，自然落进 2。
 * ------------------------------------------------------------------ */
int HideStatusBand(float nearestDist) {
    if (nearestDist < 8.0f)  return 0;
    if (nearestDist <= 12.0f) return 1;
    return 2;
}

void ExitChoiceButtonRect(int index,RECT* rect) {
    int width=UIS(540);if(width>winW-UIS(36))width=winW-UIS(36);
    int row=TextHeightWin()+UIS(24),x=(winW-width)/2,y=(winH-row*5)/2;
    *rect=(RECT){x+UIS(14),y+row*(index+1),x+width-UIS(14),y+row*(index+2)-UIS(6)};
}
void UiDrawExitChoice(void) {
    if(!exitChoiceOpen)return;
    RECT first,last;ExitChoiceButtonRect(0,&first);ExitChoiceButtonRect(1,&last);
    int row=TextHeightWin()+UIS(24),x=first.left-UIS(14),right=first.right+UIS(14),top=first.top-row;
    BlendRectWin(0,0,winW,winH,0,.72f);
    if(UiFieldCombine())UiFieldPlate(x,top,right,last.bottom+row*2+row/2,1);
    else {BlendRectWin(x,top,right,last.bottom+row*2+row/2,UI_BG_PANEL,.99f);
        FrameRectWin(x,top,right,last.bottom+row*2+row/2,UI_EDGE_HOT,1,2);}
    int pick=RunExitBoonChoice(),ids[3],preview=-1;
    int count=pick<0?0:Sys256EndlessOffer(currentLevel,ids,&preview);
    if(pick>=0 && pick<count){
        char line[192];
        snprintf(line,sizeof line,Tr("NEXT SECTOR / %s","下一区域 · %s"),
            preview<0?Tr("Stable","稳定"):Sys256EndlessAnomalyName(preview));
        RECT title={first.left,top,first.right,first.top};
        UiFitSettingLine(title,line,UI_WARN,-1);
        for(int i=0;i<2;i++){
            RECT r=i?last:first;
            UiRow(r.left,r.top,r.right,r.bottom,i==exitChoiceSelection?UI_ROW_SEL:UI_ROW_NORMAL,1);
            if(i)snprintf(line,sizeof line,Tr("2  Cycle upgrades  %d / %d","2  切换强化  %d / %d"),pick+1,count);
            else snprintf(line,sizeof line,Tr("1  Take %s  Lv.%d","1  取得%s  Lv.%d"),
                Sys256EndlessBoonName(ids[pick]),Sys256EndlessBoonRank(ids[pick])+1);
            r.left+=UIS(12);r.right-=UIS(12);
            UiFitSettingLine(r,line,i?UI_INK:UI_ACCENT,-1);
        }
        RECT foot={first.left,last.bottom,first.right,last.bottom+row};
        Sys256EndlessBoonDesc(ids[pick],line,sizeof line);
        UiFitSettingLine(foot,line,UI_ACCENT,-1);
        foot.top+=row;foot.bottom+=row;
        UiFitSettingLine(foot,Tr("Space to descend   /   Esc to go back","空格确认下潜   /   Esc 返回撤离选项"),UI_INK_DIM,-1);
        return;
    }
    DrawTextSmallLiteralWin(first.left,top+UIS(12),exitChoiceConfirm?Tr("CONFIRM EXTRACTION / THIS RUN WILL END","确认撤离：将结算并结束本局"):Tr("FLOOR COMPLETE / CHOOSE YOUR NEXT STEP","本层已完成，选择下一步"),UiFieldCombine()?UI_FIELD_ACCENT:UI_ACCENT);
    for(int i=0;i<2;i++) {
        RECT r;ExitChoiceButtonRect(i,&r);
        UiRow(r.left,r.top,r.right,r.bottom,i==exitChoiceSelection?UI_ROW_SEL:UI_ROW_NORMAL,1);
        const char* text=exitChoiceConfirm?(i?Tr("2  CONFIRM EXTRACTION","2  确认撤离"):Tr("1 / SPACE  BACK","1 / 空格  返回")):
            (i?Tr("2  EXTRACT AND SETTLE","2  撤离并结算"):Tr("1 / SPACE  CONTINUE","1 / 空格  继续下一层"));
        DrawTextCenterWin((r.left+r.right)/2,r.top+(r.bottom-r.top-TextHeightWin())/2,text,i?UI_WARN:(UiFieldCombine()?UI_FIELD_ACCENT:UI_ACCENT));
    }
    char hint[144];
    int estimate=BankPreviewGain(1);
    const int baseWidth=(first.right-first.left)*renderW/(winW?winW:1);
    int dailyExpired=exitChoiceConfirm && dailyMode && dailySeed>0 && !DailyCanProgress();
    RECT a={first.left,last.bottom+UIS(3),first.right,last.bottom+row};
    RECT b={first.left,a.bottom,first.right,last.bottom+row*2-UIS(3)};
    snprintf(hint,sizeof hint,Tr("EST. %d GOLD TO BANK","现在撤离：预计 %d 金币入库"),estimate);
    if(TextSmallLiteralWidth(hint)>baseWidth)snprintf(hint,sizeof hint,Tr("EST. %d GOLD","预计入库 %d"),estimate);
    const int subH=(FONT_H*winH+renderH-1)/(renderH?renderH:1);
    DrawTextSmallLiteralWin(a.left,a.top+(a.bottom-a.top-subH)/2,hint,UI_INK);
    if(dailyExpired)
        DrawTextSmallLiteralWin(b.left,b.top+(b.bottom-b.top-subH)/2,Tr("DAILY REWARD EXPIRED","每日奖励已过期"),UI_WARN);
    else {
        snprintf(hint,sizeof hint,Tr("Defeat at this tier: %d%% of remaining gold",
                                     "本档阵亡：仅返还剩余局内金币的 %d%%"),
                 ThreatTierRefundPercent(CurrentRunThreatTier()));
        if(TextSmallLiteralWidth(hint)>baseWidth)snprintf(hint,sizeof hint,Tr("Defeat refund: %d%%","阵亡返还 %d%%"),ThreatTierRefundPercent(CurrentRunThreatTier()));
        UiFitSettingLine(b,hint,UI_WARN,-1);
    }
    RECT keys={first.left,b.bottom,first.right,last.bottom+row*2+row/2};
    UiFitSettingLine(keys,Tr("Up / Down + Enter, or click","上下选择、回车确认，也可点击"),UI_INK_DIM,-1);
}

void DrawPageTabs(void) {
    if(ShopStationActive())return;
    static const char* names[SAFEHOUSE_PAGES] = { "SUPPLIES", "RUN TREE", "RECOVERY", "UPGRADES" };
    static const char* namesZh[SAFEHOUSE_PAGES] = { "补给商店", "局内技能", "休整服务", "属性强化" };

    int th = TextHeightWin();
    int field=UiFieldCombine();
    unsigned edge=field?UI_FIELD_ACCENT:UI_ACCENT;
    int x0, y0, x1, y1;
    PageTabRect(0, &x0, &y0, &x1, &y1);

    /* 左侧竖分隔线：把 sidebar 和内容区切开 */
    int sepX = x1 + UIS(10);
    BlendRectWin(sepX, y0 - UIS(8), sepX + 1, winH - UIS(40), edge, 0.45f);

    for (int i = 0; i < SAFEHOUSE_PAGES; i++) {
        PageTabRect(i, &x0, &y0, &x1, &y1);
        int active = (shopPage == ShopPageAtTab(i));
        int hover  = (safehouseHoverTab == i);

        BlendRectWin(x0, y0, x1, y1,
                     active ? (field ? UI_BG_SEL : edge) : (hover ? UI_BG_HOVER : (field?UI_FIELD_BG:UI_BG_PANEL)),
                     active ? 0.95f : 0.85f);
        FrameRectWin(x0, y0, x1, y1,
                     active ? edge : (hover ? UI_ACCENT : (field?UI_FIELD_EDGE:PAL_DIM)),
                     0.9f, active ? 2 : 1);

        /* 选中时左侧加一根粗竖条，扫一眼就知道在哪一页 */
        if (active) {
            BlendRectWin(x0 - UIS(6), y0, x0 - UIS(1), y1, edge, 0.95f);
        }

        const char* t = Tr(names[i], namesZh[i]);
        DrawTextWin(x0 + UIS(12), y0 + (y1 - y0 - th) / 2, t,
                    field ? (active ? UI_FIELD_INK : UI_FIELD_DIM) : (active ? 0x00100C08u : 0x0090A0A0u));
    }
}

void PageTabRect(int idx, int* x0, int* y0, int* x1, int* y1) {
    /* v3.0：页签改成**左侧竖排**。
       调研结论：横向 5 个页签在窄面板里必然挤（要么截字、要么压余额），
       商店类 UI 的通用解法是竖排 sidebar —— 宽度压力归零，
       页签再多也只是往下排，不需要改布局。

       布局：
          面板左边 26% 宽的一列放 5 个页签
          右边 74% 是内容区 */
    MenuGeo pg=GetMenuGeo();
    int th=TextHeightWin();
    int sideW=(pg.panel.right-pg.panel.left)*26/100;
    if(sideW<UIS(140)) sideW=UIS(140);
    if(sideW>UIS(220)) sideW=UIS(220);
    int tabH=th+UIS(14), gap=UIS(8);
    *x0=pg.panel.left+UIS(14); *x1=*x0+sideW;
    *y0=pg.panel.top+th+UIS(28)+idx*(tabH+gap); *y1=*y0+tabH;
}

void BankBackRect(RECT* rect) { *rect=(RECT){UIS(24),UIS(20),UIS(130),UIS(58)};
     }
void BankReuseRect(RECT* rect){
    RECT back;BankBackRect(&back);
    *rect=(RECT){winW/2-UIS(85),back.top,winW/2+UIS(85),back.bottom};
}
void BankSaveRect(RECT* rect) {
    RECT back;BankBackRect(&back);
    *rect=(RECT){winW-UIS(202),back.top,winW-back.left,back.bottom};
}
void BankSliderRect(int slider,RECT* rect) {
    int top=winH*34/100+slider*(winH*24/100);
    *rect=(RECT){UIS(35),top,winW*55/100,top+UIS(18)};
}
void BankLaunchChoiceRect(int control,RECT* rect) {
    RECT risk;BankSliderRect(1,&risk);
    int mid=(risk.left+risk.right)/2, gap=UIS(5);
    int bottom=risk.top-UIS(35),top=bottom-UIS(32);
    *rect=(RECT){control==2?risk.left:mid+gap,top,
                 control==2?mid-gap:risk.right,bottom};
}
int BankLaunchChoiceAt(int x,int y) {
    if(!BankLaunchChoices())return -1;
    for(int i=2;i<=3;i++){RECT r;BankLaunchChoiceRect(i,&r);
        if(x>=r.left&&x<r.right&&y>=r.top&&y<r.bottom)return i;
    }
    return -1;
}
/* The four colored plans are controls. The painter and both input backends
 * must agree about their logical bounds, including the gaps between cards. */
void BankTierRect(int tier,RECT* rect) {
    int pad=UIS(35),w=(winW-2*pad)/4,y=winH*81/100,h=UIS(23);
    int textH=UiReadHeight();
    if(h<textH+UIS(4))h=textH+UIS(4);
    *rect=(RECT){pad+tier*w,y,pad+(tier+1)*w-UIS(5),y+h};
}
int BankTierAt(int x,int y) {
    for(int tier=0;tier<4;tier++) {
        RECT r;BankTierRect(tier,&r);
        if(x>=r.left && x<r.right && y>=r.top && y<r.bottom)return tier;
    }
    return -1;
}
int BankSliderAt(int x,int y) {
    for(int slider=0;slider<2;slider++) { RECT r;
        BankSliderRect(slider,&r);
    if(x>=r.left-UIS(10)&&x<=r.right+UIS(10)&&y>=r.top-UIS(16)&&y<=r.bottom+UIS(16))return slider;
         }
    return -1;
}
void BankAdjustSlider(int slider,int delta) {
    int* value=slider==0?&bankCarryPct:&bankRiskPlan;
    int limit=slider==0?BANK_CARRY_STEPS-1:3;
    *value+=delta;
    if(*value<0)*value=0;
    if(*value>limit)*value=limit;
    uiDirty=1;
}
void BankSetSliderFromPointer(int slider,int x) {
    RECT r;
    BankSliderRect(slider,&r);
    if(r.right<=r.left)return;
    float ratio=(float)(x-r.left)/(r.right-r.left);
    if(ratio<0.0f)ratio=0.0f;
    if(ratio>1.0f)ratio=1.0f;
    int limit=slider==0?BANK_CARRY_STEPS-1:3;
    if(slider==0)bankCarryPct=(int)(ratio*limit+.5f);
    else bankRiskPlan=(int)(ratio*limit+.5f);
    uiDirty=1;
}
