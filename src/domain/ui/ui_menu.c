#include "ui_field_style.h"
#include "audio.h"
#include "events.h"
#include "protocol.h"
#include "threat_tier.h"
/* src/domain/ui/ui_menu.c —— 主菜单页（含改造树 / 银行页 / 校准条）
 *
 * 第 2 轮（2026-11-08）从 ui.c 原样搬过来，逻辑一行没改。
 * 契约：include/ui_menu.h
 */
#include "common.h"
#include "entity.h"
#include "run_stats.h"
#include "run_economy.h"
#include "loop_private.h"
#include "render.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "lang.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_pages.h"    /* ClampRowText */
#include "ui_menu.h"
#include "ui_theme.h"
#include "art_direction.h"
#include "achievements.h"
#include "skills.h"
#include "bench.h"
#include "ui_tree_path.h"
#include "shop.h"
#include "upgrade_run.h"
#include "bestiary.h"
#include "ui_archive.h"
#include "room_theme.h"
#include "sprites.h"
#include "economy.h"
#include "plan20_ledger.h"
#include "threat.h"
#include "save.h"
#include "daily.h"
#include "campaign.h"
#include "state.h"
#include "calibration.h"
#include "config_256.h"
#include "system_256.h"

extern int safehouseHoverRow;   /* 定义在 game.c */
#include "wallet.h"
#include "help_book.h"

/* 菜单内部互相引用，原文件里靠"先定义后使用"的巧合；这里显式前置声明 */
static int mainMenuMore=0;
static int MainMenuRowCount(void);
static const char* MenuLabel(int i);
const char* UiMenuAccessibleLabel(int row){return Transl(MenuLabel(row));}
static const char* MainMenuVisibleLabel(int index);
static void DrawMenuText(void);

static void DrawBenchTree(MenuGeo g);
static void DrawBankPage(void);
static void DrawSafehousePage(void);
static void DrawTextInRowLeft(const char* text, RECT row, unsigned int color);

/* 分支名表：原来在 ui.c 里是 static，菜单搬出来后自己留一份。
   只是显示名，重复定义比为了它开一个新接口更划算。 */
static const char* kBranchName[7] = { "SILENCE", "ECONOMY", "CONCEAL",
                                      "SHAPE", "RISK", "CROSS", "ORIGIN" };
static const char* kBranchNameZh[7] = { "沉寂", "节流", "藏匿",
                                        "塑形", "冒险", "跨支", "起点" };

static int InRoleDossier(void);
static int WelcomeOpen(void);
static void OpenMenu(int page,MainMenuAction focus);

void MainMenuCompute(MainMenuLayout* L) {
    memset(L,0,sizeof(*L));
    int margin=UIS(20);
    int th=TextMediumLiteralHeight();
    L->count=MainMenuRowCount();
    L->padX=UIS(12);
    L->titleY=winH*7/100;
    L->subY=L->titleY+th+UIS(9);
    L->firstY=winH*22/100;
    L->footRuleY=winH*89/100;
    L->footY=L->footRuleY+UIS(12);
    int bottom=L->footRuleY-UIS(10);
    int wide=winW*5>=winH*6;
    int split=wide?winW*55/100:winW-margin;
    int rowsBottom=wide?bottom:bottom-(bottom-L->firstY)/(InRoleDossier()?2:4);
    L->rowH=(rowsBottom-L->firstY)/L->count;
    L->panel=(RECT){margin,L->firstY,split,L->firstY+L->count*L->rowH};
    L->detail=wide?(RECT){split+margin,L->firstY,winW-margin,bottom}:
        (RECT){margin,L->panel.bottom+UIS(8),winW-margin,bottom};
}

static int MainMenuRowCount(void) {
    return MainMenuCount();
}

enum { PM_ROOT, PM_MORE, PM_ROLES, PM_ROLE_REWARD, PM_STORY };
static int InRoleDossier(void) { return mainMenuMore==PM_ROLES || mainMenuMore==PM_ROLE_REWARD; }
int UiMainMenuAmbientEnabled(void){
    return currentState==STATE_MAIN_MENU && !WelcomeOpen() && !InRoleDossier() && vignetteOn;
}
static const MainMenuAction rootActions[]={
    MENU_CONTINUE,MENU_STORY,MENU_CLASSIC,MENU_ROLES,MENU_TRAINING,
    MENU_UPGRADES,MENU_BANK,MENU_MORE,MENU_QUIT,MENU_NONE
};
static const MainMenuAction moreActions[]={
    MENU_DAILY,MENU_ENDLESS,MENU_CAMPAIGN,MENU_PRACTICE_ARENA,MENU_BESTIARY,
    MENU_ACHIEVEMENTS,MENU_HELP,MENU_SETTINGS,MENU_BACK,MENU_NONE
};
static const MainMenuAction storyActions[]={
    MENU_STORY_NARRATIVE,MENU_STORY_SURVIVAL,
    MENU_STORY_REPLAY_1,MENU_STORY_REPLAY_2,MENU_STORY_REPLAY_3,
    MENU_STORY_HARD_REPLAY_1,MENU_STORY_HARD_REPLAY_2,MENU_STORY_HARD_REPLAY_3,
    MENU_BACK,MENU_NONE
};
static const MainMenuAction roleActions[]={
    MENU_ROLE_0,MENU_ROLE_1,MENU_ROLE_2,MENU_ROLE_3,MENU_BACK,MENU_NONE
};
static const MainMenuAction roleRewardActions[]={
    MENU_ROLE_1,MENU_ROLE_2,MENU_ROLE_3,MENU_BACK,MENU_NONE
};
static const MainMenuAction welcomeActions[]={
    MENU_FIRST_STORY,MENU_WELCOME_PRACTICE,MENU_WELCOME_SKIP,MENU_NONE
};
static int WelcomeOpen(void) {
    if (Sys256SkipWelcomeOnFreshAccount()) return 0; /* 11.1: fresh 2.56 accounts go straight to main menu */
    return protocolProfile.briefSeen==0;
}
static const MainMenuAction *CurrentActions(void) {
    if (WelcomeOpen()) return welcomeActions;
    if (mainMenuMore==PM_ROLES) return roleActions;
    if (mainMenuMore==PM_ROLE_REWARD) return roleRewardActions;
    if (mainMenuMore==PM_MORE) return moreActions;
    if (mainMenuMore==PM_STORY) return storyActions;
    return rootActions;
}
static int MenuActionVisible(MainMenuAction action) {
    if(action>=MENU_STORY_REPLAY_1 && action<=MENU_STORY_HARD_REPLAY_3)
        return !!(protocolProfile.endings&PROTOCOL_STORY_COMPLETE);
    return (action!=MENU_CONTINUE || hasSave) && (action!=MENU_ENDLESS || EndlessUnlocked());
}
static MainMenuAction MenuActionAt(int row) {
    for (const MainMenuAction *p=CurrentActions();*p!=MENU_NONE;p++) {
        if (MenuActionVisible(*p) && row--==0) return *p;
    }
    return MENU_NONE;
}
int MainMenuContinueFocused(void) {return MenuActionAt(menuSelection)==MENU_CONTINUE;}
int MainMenuCount(void) {
    int count=0;
    for (const MainMenuAction *p=CurrentActions();*p!=MENU_NONE;p++)
        count+=MenuActionVisible(*p);
    return count;
}

static int MenuItemIndex(void) {
    if (currentState == STATE_SETTINGS) return settingsSelection;
    if (currentState == STATE_HUB) return hubSelection;
    if (currentState == STATE_SKILL_PICK) return skillPickSel;
    /* 2026-11-08：选武器流程已删（武器改扳手） */
    if (currentState == STATE_SAFEHOUSE) return shopRow;
    if (currentState == STATE_ACHIEVEMENTS) return achSelection;
    if (currentState == STATE_BESTIARY) return UiArchiveSelection();
    return menuSelection;
}

static void FormatRunSkillLabel(char* out,size_t capacity,int id) {
    const InRunDef* d=&inRunDefs[id];
    snprintf(out,capacity,"%s: %s",Tr(d->name,d->nameZh),Tr(d->desc,d->descZh));
}

int UiSkillPickPanelWidth(void) {
    const int width=UIS(780);
    if (pickMode==1 || renderW<=0) return width;
    for (int i=0;i<INRUN_CHOICES;i++) if (skillPickOptions[i]==IR_ARMOR) {
        char label[128];
        FormatRunSkillLabel(label,sizeof label,IR_ARMOR);
        /* The normal panel contracts with font scaling. Reserve enough space
         * for this precise caption at 1x, within MakeGeo's viewport cap. */
        const int textW=(TextSmallLiteralWidth(label)*winW+renderW-1)/renderW;
        const int reqW=textW+2*(UIS(18)+UIS(8))+2;
        return reqW>width?reqW:width;
    }
    return width;
}
static const char* MenuLabel(int i) {
    static char buf[128];
    switch (currentState) {
        case STATE_MAIN_MENU: return MainMenuVisibleLabel(i);
        case STATE_PAUSED: {
            static const char* s[] = {"Resume", "Settings", "Main Menu"};
            static const char* szh[] = {"继续游戏", "设置", "主菜单"};
            return (g_lang == LANG_ZH) ? szh[i] : s[i];
        }
        case STATE_BESTIARY: return UiArchiveEntryLabel(i);
        case STATE_HELP: return HelpBookEntryLabel(i);
        case STATE_SAFEHOUSE: {
            return ShopRowText(i);
        }
        case STATE_WEAPON_PICK: {
            static char wb[128];
            static const char* resName[WRES_COUNT] = { "STAMINA", "BATTERY", "SANITY", "ENERGY" };   /* v2.3：三把武器都烧能量 */
            if (i < 0 || i >= WPN_COUNT) return "";
            /* 2026-11-08（武器残留清理 A-1）：**不再打印 LV%d** ——
               武器早就改造成扳手，等级/经验的唯一增长入口 WeaponAddXp
               零调用，所以这里永远显示 LV0（假信息）。
               等级体系已废弃；状态机清理见下一轮。 */
            sprintf(wb, "%s   %s -%.0f", Tr(weaponDefs[i].dispName, weaponDefs[i].nameZh),
                    Transl(resName[weaponDefs[i].resource]), weaponDefs[i].cost);
            (void)weaponRank;
            return wb;
        }
        case STATE_SKILL_PICK: {
            static char pb[128];
            if (i < 0 || i >= INRUN_CHOICES || skillPickOptions[i] < 0) return "";
            int id = skillPickOptions[i];
            if (pickMode == 1) {
                const RelicDef* rd = &relicDefs[id];
                sprintf(pb, "%s: %s", Tr(rd->nameEn, rd->nameZh),
                        Tr(rd->descEn, rd->descZh));
            } else {
                /* v2.9：三选一用中文（原来 24 条技能整页英文） */
                FormatRunSkillLabel(pb,sizeof pb,id);
            }
            {
                MenuGeo g = GetMenuGeo();
                /* This card's scope must reach the painter before fitting. */
                if (pickMode == 1 || id != IR_ARMOR)
                    ClampRowText(pb, (g.panel.right - g.panel.left) - UIS(56));
            }
            return pb;
        }
        case STATE_BANK: return "BANK";   /* v6：银行页自己画，不行表 */
        case STATE_HUB: {
            static char hb[128];
            {
                /* v1.8 技能树页 */
                if (i >= SKILL_COUNT) return "Back";
                const SkillDef* d = &skillDefs[i];
                int r = skillRank[i];
                int cost = SkillCost(i);
                if (r >= d->maxRank) {
                    sprintf(hb, "%s   MAX", d->name);
                } else if (d->isKeystone) {
                    int pts = (d->branch < 3) ? SkillBranchPoints(d->branch) : 0;
                    if (r > 0) {
                        sprintf(hb, "*%s  OWNED", d->name);
                    } else if (activeKeystone >= 0) {
                        sprintf(hb, "*%s  LOCKED (OTHER ULT)", d->name);
                    } else if (d->branch < 3 && pts < SKILL_POINTS_FOR_KEYSTONE) {
                        sprintf(hb, "*%s  ULT %c %d/%d", d->name,
                                'A' + d->branch, pts, SKILL_POINTS_FOR_KEYSTONE);
                    } else {
                        sprintf(hb, "*%s  ULT %d G %dC", d->name, cost, d->coreCost);
                    }
                } else if (cost < 0) {
                    sprintf(hb, "[%s]  %s  MAX",
                            Tr(kBranchName[d->branch], kBranchNameZh[d->branch]), d->name);
                } else {
                        sprintf(hb, "[%s]  %s  %d/%d  %d G",
                                Tr(kBranchName[d->branch], kBranchNameZh[d->branch]),
                                d->name, r, d->maxRank, cost);   /* v7: 加分支标签 */
                }
                {
                    MenuGeo g = GetMenuGeo();
                    ClampRowText(hb, (g.panel.right - g.panel.left) - UIS(56));
                }
                return hb;
            }
            /* v3.4：**新增一行「携带档位」** —— 银行博弈的核心决策。
               用户要的「带进去越多，拿出来的越多」就靠这一行。
               行序：0..5 六项永久升级 / 6 携带档位 / 7 Back */
            if (i == UPGRADE_COUNT) {

                static const int pct[4] = { 25, 50, 75, 100 };
                int p = bankCarryPct;
                if (p < 0) p = 0;
                if (p > 3) p = 3;
                static char cb[96];
                snprintf(cb, sizeof(cb),
                         Tr("CARRY IN   %d%%  (%d / %d GOLD)",
                            "携带  %d%%  (%d / %d 金币)"),
                         pct[p],
                         (int)((float)bankGold * (float)pct[p] / 100.0f + 0.5f),
                         bankGold);
                return cb;
            }
            if (i >= UPGRADE_COUNT + 1) return "Back";
            int cost = UpgradeCost(i);
            if (cost < 0) sprintf(hb, "%s   LV%d/%d   MAX", UpgradeName(i), UpgradeLevel(i), UPG_MAX);
            else sprintf(hb, "%s   LV%d/%d   %d GOLD", UpgradeName(i), UpgradeLevel(i), UPG_MAX, cost);
            return hb;
        }
        case STATE_GAMEOVER:
            if(BankSettlementPending())return Tr("Retry save","重试保存");
            if(protocolRun.story && gameWon && ProtocolFreeRoleReward())
                return Tr("Choose your free character","选择免费角色");
            return protocolRun.story && !gameWon?Tr("Retry floor checkpoint","从楼层检查点重试"):Tr("Return to Menu","返回主菜单");
        case STATE_ACHIEVEMENTS: {
            /* v6：**按分类筛选 + 用表里的真实奖励**
               原来这里写着 "+1C/250S" —— 那是已删除的「核心 / 金币」，
               玩家看到的是两个不存在的货币。现在从 kAchDefs 读。 */

            if (i >= AchVisibleCount()) return "Back";
            int id = AchIdAtRow(i);
            if (id < 0) return "Back";
            static char ab[256];
            const AchDef* d = &kAchDefs[id];
            if (g_achievements[id].unlocked) {
                sprintf(ab, "[*] %s  +%d GOLD", g_achievements[id].name, d->reward);
            } else if (d->hidden) {
                sprintf(ab, "[ ] ???");
            } else {
                sprintf(ab, "[ ] %s  %d/%d  +%d",
                        g_achievements[id].name,
                        g_achievements[id].progress,
                        g_achievements[id].target,
                        d->reward);
            }
            return ab;
        }
        case STATE_SETTINGS: {
            if (settingsPage == SETPAGE_ROOT) {
                if (i < 3) return rootCategoryNames[i];
                return "Back";
            }
            if (settingsPage == SETPAGE_BINDDIR) {
                if (i < 3) return bindCategoryNames[i];
                return "Back";
            }
            int idx[SETTING_COUNT];
            int n = PageItems(idx);
            if (i >= n) return "Back";
            const SettingItem* it = &settings[idx[i]];
            const char* label=Transl(it->name);
#ifndef CANITY_WEB
            if(it->value==&presentModeSetting) {
                snprintf(buf,sizeof buf,"%s: %s",label,Transl(it->options[presentModeSetting]));
                return buf;
            }
            if (it->value == &resIndex) {
                if (resIndex==RES_AUTO)
                    snprintf(buf,sizeof buf,Tr("Render Resolution: Auto (%dx%d)","渲染分辨率：自动（%dx%d）"),renderW,renderH);
                else
                    snprintf(buf,sizeof buf,Tr("Render Resolution: %dx%d","渲染分辨率：%dx%d"),renderW,renderH);
                return buf;
            }
#else
            if (it->value == &renderScaleIndex && *it->value >= 0 && *it->value < it->count) {
                snprintf(buf,sizeof buf,Tr("Quality: %d%% | %dx%d","画质：%d%% | %dx%d"),
                         renderScales[*it->value],renderW,renderH);
                return buf;
            }
#endif
            if (IsKeyBindItem(it)) {
                return label;
            }
            if (it->value == &pitchLookEnabled) {
                snprintf(buf, sizeof(buf), "%s: %s (%s)", label,
                         Transl(it->options[*it->value ? 1 : 0]),
                         Tr("Mouse Y", "鼠标纵向"));
                return buf;
            }
            if (it->kind == SET_SLIDER) {
                if (it->fvalue == &gammaValue) sprintf(buf, "%s: %.2f", label, *it->fvalue);
                else if (it->fvalue == &volumeF || it->fvalue == &musicVolumeF)
                    sprintf(buf, "%s: %.0f%%", label, *it->fvalue * 100.0f);
                else sprintf(buf, "%s: %.1fx", label, *it->fvalue);
            } else {
                int dispVal = *it->value;
                if (dispVal >= 0 && dispVal < it->count) {
                    /* v2.9：选项值也走翻译（原来 LOW/MEDIUM/HIGH 全英文） */
                    sprintf(buf, "%s: %s", label,
                            Transl(it->options[dispVal]));
                } else {
                    sprintf(buf, "%s: %s", label,
                            Transl(it->options[0]));
                }
            }
            return buf;
        }
        default: return "";
    }
}



int SafehouseTabAt(int x,int y) {
    for(int tab=0;tab<SAFEHOUSE_PAGES;tab++){
        int x0,y0,x1,y1;
        PageTabRect(tab,&x0,&y0,&x1,&y1);
        if(x>=x0 && x<x1 && y>=y0 && y<y1)return tab;
    }
    return -1;
}

void DrawMenuPanels(void) {
    if(currentState==STATE_SAFEHOUSE) {
        BlendRectWin(0,0,winW,winH,UI_BG_PANEL,1.0f);
        if(shopPage!=SHP_TREE) { DrawSafehousePage(); return; }
    }
    MenuGeo g = GetMenuGeo();
    /* v2.7：改造树是**整屏**页面，不走下面的通用面板 ——
       否则旧面板和标题会画在树底下（截图里能看到 SAFE HOUSE - SHOP 残留）。 */
    if (currentState == STATE_SAFEHOUSE && shopPage == SHP_TREE) {
        DrawBenchTree(g);
        return;
    }
    /* The shared panel is drawn with primitives; it also works before sprites warm. */
    UiPanel9(g.panel.left,g.panel.top,g.panel.right,g.panel.bottom,0);

    /* ==================================================================
     * 2026-11-06（用户实测：**局内商店/改造树退不出去**）
     * ------------------------------------------------------------------
     * 手机上 esc 可能被浏览器吞、菜单键也可能按不到，
     * 所以给一块**画在界面上的返回按钮**（和技能树那个同一套）。
     * ================================================================ */
    if (currentState == STATE_SAFEHOUSE) {
        int bx0, by0, bx1, by1;
        ShopBackButtonRect(&bx0, &by0, &bx1, &by1);
        BlendRectWin(bx0, by0, bx1, by1, 0x00101418u, 0.90f);
        FrameRectWin(bx0, by0, bx1, by1, 0x00607080u, 0.95f, UIS(2));
        DrawTextCenterWin((bx0 + bx1) / 2, (by0 + by1) / 2 - TextHeightWin() / 2,
                          Tr("BACK", "返回"), UI_ACCENT);
    }

    /* v2.8：安全屋的**所有**页都要显示页签（不只改造树那一页） */
    if (currentState == STATE_SAFEHOUSE) {
        DrawPageTabs();
        /* v3.0：余额移到**页签下面**独立一行 ——
           5 个页签变宽后右端会压到余额（截图里 GOLD 被 UPGRADE 盖住）。 */
        {
            static char sb2[64];
            {  sprintf(sb2, "GOLD %d", carryGold); }   /* v6 第 40 轮：同 1567 行，双倍 */
            int bx0, by0, bx1, by1;
            PageTabRect(0, &bx0, &by0, &bx1, &by1);
            /* v6 **余额必须锚在面板右边缘，不是窗口右边缘** ——
               用 winW 算的话，窗口比面板宽时 GOLD 会跑到面板外面，
               看起来就是「字幕漂移到屏幕最右边」。 */
            DrawTextWin(g.panel.right - UIS(20) - TextWidthWin(sb2),
                        g.panel.top + UIS(12), sb2, UI_ACCENT);
        }
    }

    /* ==================================================================
     * 2026-11-06（用户要求，第二轮）：**F11 提示只出现一次**
     * ------------------------------------------------------------------
     * 用户原话：
     *   「每次我回主页那个切换键都会跳出来，你就只选择那个登录进去的
     *     第一次那个 F11 键切换提醒它会出来，而且那个全屏状态下
     *     那个切换键是不会跳出来的。然后把它的闪烁特效给关了，
     *     就在那里出现 3 秒钟」
     *
     * 三条规则：
     *   ① **整个进程只显示一次**（第一次进入主菜单开始计时）
     *   ② `isFullscreen` 为真时完全不显示
     *   ③ 不闪烁，静态显示 3 秒后消失
     * ================================================================ */
    {
        static int    s_hintDone  = 0;      /* 已经放过一次了 */
        static double s_hintStart = -1.0;   /* 第一次进主菜单的时刻 */



        if (!s_hintDone && !isFullscreen &&
            currentState == STATE_MAIN_MENU) {
            if (s_hintStart < 0.0) s_hintStart = g_timeSec;
            double age = g_timeSec - s_hintStart;
            if (age >= 0.0 && age < 3.0) {
                const char* hint = (g_lang == LANG_ZH)
                    ? "[F11]  全屏 / 窗口"
                    : "[F11]  FULLSCREEN / WINDOWED";
                int hw = TextWidthWin(hint);
                /* 面板上方、右对齐面板右边 —— 不遮标题、菜单行、BEST LEVEL */
                int hy = g.panel.top - UIS(26);
                if (hy < UIS(4)) hy = g.panel.top + UIS(4);
                DrawTextWin(g.panel.right - hw, hy, hint, UI_ACCENT);
            } else if (age >= 3.0) {
                s_hintDone = 1;             /* 放过一次，之后再也不放 */
            }
        }
    }

    /* ===== v2.2 统一装饰：所有界面共用，不再各写各的 ===== */
    {
        int L2 = g.panel.left, T2 = g.panel.top, R2 = g.panel.right, B2 = g.panel.bottom;
        int cx2 = (L2 + R2) / 2;
        int inner = UIS(30);

        /* 角标 */
        UiCornerMarks(L2, T2, R2, B2);

        /* 标题下横线：主菜单/技能树除外（它们自己有排版） */
        if (currentState != STATE_MAIN_MENU &&
            currentState != STATE_HUB &&
            currentState != STATE_BANK) {
            int ty = g.titleY + TextHeightWin() + TextHeightWin() / 2;
            if (currentState == STATE_SAFEHOUSE) {
                /* 安全屋：线只铺「内容列」，不越过左边那一列页签 */
                int tx0, ty0, tx1, ty1;
                PageTabRect(0, &tx0, &ty0, &tx1, &ty1);

                UiSectionRuleSpan(tx1 + UIS(24), R2 - inner, ty);
            } else {
                UiSectionRule(cx2, ty, (R2 - L2) - inner * 2);
            }
        }

        /* 页脚横线 + 操作提示：只在**有行列表**的界面画。
           v3.3：技能树也要排除 —— 它的 MenuGeo 是给命中测试用的：
             count = SKILL_COUNT(20)，rowH = nodeH
           但实际布局是 4 列 × 5 行，所以 firstY + (count-1)*rowH 算出来
           一路算到面板底之外，线要么被夹到 keytone 那一排上（用户截图），
           要么干脆不画。技能树自己有排版，不需要这条线。 */
        if (currentState != STATE_MAIN_MENU &&
            currentState != STATE_HUB &&
            currentState != STATE_BANK) {
            int fy = B2 - UIS(26);
            /* v2.9：**线要画在最后一行文字下面**。
               原来 
y - TH/2，主菜单第 10 行「Quit」正好被这条线横切
               （用户截图：Quit 上有条小横线）。
               现在先算出最后一行的底边，线放它下面 4px。 */
            int lastRowBottom = g.firstY + (g.count - 1) * g.rowH + TextHeightWin();
            /* v3.3：**间距从 4 加到 12** ——
               TextHeightWin() 只算了字高，实际字形（尤其是带下伸笔画的字母）
               会再往下多出几个像素，4 的间距不够，线会切到最后一行的字。
               12 在 800x600 下相当于半个字高，足够。 */
            int lineY = lastRowBottom + UIS(12);
            /* v3.3：**空间不够就干脆不画** ——
               原来写的是 if (lineY > fy) lineY = fy;
               也就是把线**往上夹**到 fy = 面板底 - 26。
               暂停菜单只有 3 行、行高又大，夹回来的位置正好横切
               「Main Menu」这行文字（用户截图）。
               现在改成：线必须落在最后一行下面且离面板底还有余量才画，
               放不下就不画 —— 少一条装饰线，不压字。 */
            if (lineY + UIS(2) <= fy) {
                int fx0 = L2 + inner;
                if (currentState == STATE_SAFEHOUSE) {
                    /* 同样只铺内容列 —— 否则页脚线会横穿页签列 */
                    int tx0, ty0, tx1, ty1;
                    PageTabRect(0, &tx0, &ty0, &tx1, &ty1);
                    fx0 = tx1 + UIS(24);
                }
                UiFooterRule(fx0, R2 - inner, lineY);
            }
        }
    }


    /* v6：**页码要在 Hub 所有页上都显示，而且是 /3 不是 /2** ——
       用户截图：「点 HUB 进去页码已损坏」。原因是这里写死 hubPage==0，
       技能树页（页 1）和银行页（页 2）都不画，只剩面板边缘的残影。
       另外 Hub 现在有 3 页（升级 / 技能树 / 银行），分母也得改成 3。 */
    /* v6：Hub 合并成一页后不再需要页码 */
    /* 弹窗开着时不再高亮背后的列表行 */
    int popupOpen = (currentState == STATE_SETTINGS && settingsPopupOpen);
    int sel = MenuItemIndex();
    /* v2 技能树不是行列表：选中框由 DrawSkillTree 自己画在节点上 */
    int rowHighlight = !(currentState == STATE_HUB ||
                         currentState == STATE_BANK);
    /* v2.2：主菜单/技能树自己画选中态，通用行高亮一律关掉 */
    if (currentState == STATE_MAIN_MENU) rowHighlight = 0;

    /* v2.2：主菜单自己画选中态；通用行高亮只在真正的行列表界面生效 */
    if (currentState == STATE_MAIN_MENU) rowHighlight = 0;

    if (rowHighlight && !popupOpen &&
        sel >= g.scrollOffset && sel < g.scrollOffset + g.maxVisibleRows) {
        RECT r = RowRect(g, sel);
        /* v2.2：底纹 + 左竖线 + 三角光标（不再是纯绿条） */
        UiRowSel(r.left, r.top, r.right, r.bottom, 0.85f);
    }

    /* v3.0：**鼠标悬停高亮** —— 鼠标移到哪一行，哪一行就亮起来。
       没有这个的话玩家得靠猜才知道能点哪（用户反馈不想按回车）。 */
    if (currentState == STATE_SAFEHOUSE && safehouseHoverRow >= 0 &&
        safehouseHoverRow != sel && safehouseHoverRow < g.count) {
        RECT hr = RowRect(g, safehouseHoverRow);
        BlendRectWin(hr.left, hr.top, hr.right, hr.bottom, 0x00405060u, 0.55f);
        FrameRectWin(hr.left, hr.top, hr.right, hr.bottom, 0x0080A0B0u, 0.7f, 1);
    }
}

static int DossierRole(void) {
    if(currentState!=STATE_MAIN_MENU || WelcomeOpen() || !InRoleDossier())return -1;
    MainMenuAction action=MenuActionAt(menuSelection);
    return action>=MENU_ROLE_0 && action<=MENU_ROLE_3?(int)action-MENU_ROLE_0:-1;
}

static const unsigned roleColors[]={0x84c7b3,0x8dbbe2,0xb7a4d2,0xe3b770};

static RECT RoleTrialRect(RECT card) {
    int pad=UIS(10);
    return (RECT){card.left+pad,card.bottom-pad-TextMediumLiteralHeight()-UIS(10),
                  card.right-pad,card.bottom-pad};
}
int MainMenuTrialRole(int x,int y) {
    int role=DossierRole();
    if(role<0 || x<0)return role;
    MainMenuLayout layout;MainMenuCompute(&layout);
    RECT button=RoleTrialRect(layout.detail);
    return x>=button.left && x<button.right && y>=button.top && y<button.bottom?role:-1;
}
static RECT RoleUnlockRect(RECT card) {
    RECT trial=RoleTrialRect(card);
    int height=trial.bottom-trial.top;
    trial.bottom=trial.top-UIS(4);
    trial.top=trial.bottom-height;
    return trial;
}
int MainMenuUnlockRole(int x,int y) {
    int role=DossierRole();
    if(role<1 || ProtocolRoleUnlocked(role))return 0;
    if(x>=0){
        MainMenuLayout layout;MainMenuCompute(&layout);
        RECT button=RoleUnlockRect(layout.detail);
        if(x<button.left || x>=button.right || y<button.top || y>=button.bottom)return 0;
    }
    if(!ProtocolFreeRoleReward() && !WalletCanPayBank(PROTOCOL_ROLE_PRICE))
        UiShowActionError(Tr("You need 10,000 bank gold.","银行金币不足，需要 10,000。"));
    else if(!SaveUnlockRole(role))
        UiShowActionError(Tr("Character unlock could not be saved.","角色解锁保存失败。"));
    else {
        PlaySfx(SFX_PICKUP,.55f);
        if(mainMenuMore==PM_ROLE_REWARD)OpenMenu(PM_ROLES,MENU_ROLE_0+role);
    }
    uiDirty=1;
    return 1;
}
static void DrawRoleDetails(RECT card,int role) {
    int pad=UIS(10),th=TextMediumLiteralHeight();
    int x=card.left+pad,right=card.right-pad,y=card.top+pad;
    int width=right-x;
    RECT button=RoleTrialRect(card);
    int locked=!ProtocolRoleUnlocked(role),freeReward=ProtocolFreeRoleReward();
    RECT unlock=RoleUnlockRect(card);
    int bottom=(locked?unlock.top:button.top)-UIS(8);
    if(locked)bottom-=th+UIS(4);
    if (width<UIS(60)) return;
    unsigned color=roleColors[role];
    int portrait=width/4;
    if (portrait>bottom-y) portrait=bottom-y;
    if (portrait>=UIS(52) && card.bottom-card.top>UIS(160)) {
        int pixel=portrait/21;
        BlendRectWin(x,y,x+portrait,y+portrait,0x101a23,1);
        FrameRectWin(x,y,x+portrait,y+portrait,color,.5f,1);
        UiDrawCharacterPortrait(role,x+portrait/2,y+portrait/2,pixel);
        x+=portrait+pad;width=right-x;
    }
    y=UiDossierText(ProtocolRoleName(role),x,y,width,bottom,color)+UIS(6);
    char line[160];
    snprintf(line,sizeof line,Tr("SAN %d   CELL %d   STA %d","理智 %d   电量 %d   体力 %d"),
             ProtocolRoleBase(role,0),ProtocolRoleBase(role,1),ProtocolRoleBase(role,2));
    y=UiDossierText(line,x,y,width,bottom,UI_INK)+UIS(7);
    if (!locked) {
        const char *status=protocolProfile.selected==(unsigned)role?
            Tr("Selected by default. Daily uses Survivor.","已设为默认角色。每日挑战固定使用幸存者。"):Tr("Enter to select","回车选择此角色");
        y=UiDossierText(status,x,y,width,bottom,UI_INK_DIM)+UIS(12);
    }
    y=UiDossierText(ProtocolAbilityName(role),x,y,width,bottom,color)+UIS(5);
    y=UiDossierText(ProtocolRoleAbility(role),x,y,width,bottom,UI_INK)+UIS(10);
    UiDossierText(ProtocolRoleBio(role),x,y,width,bottom,UI_INK_DIM);
    if(locked){
        const char *hint=freeReward?Tr("Choose one character as your story reward.","剧情已通关，可免费选择一位角色。"):
            (protocolProfile.endings&PROTOCOL_STORY_ROLE_CLAIMED)?
            Tr("Your free story character has been claimed.","本档已领取剧情赠送角色。"):
            Tr("Finish the story to unlock one character free.","通关剧情可免费解锁一位角色。");
        UiDossierText(hint,unlock.left,bottom,unlock.right-unlock.left,unlock.top-2,UI_INK_DIM);
        int affordable=freeReward || WalletCanPayBank(PROTOCOL_ROLE_PRICE);
        unsigned edge=affordable?color:UI_INK_DIM;
        BlendRectWin(unlock.left,unlock.top,unlock.right,unlock.bottom,UI_BG_SEL,1);
        FrameRectWin(unlock.left,unlock.top,unlock.right,unlock.bottom,edge,.85f,1);
        const char *action=freeReward?Tr("U / CLAIM FREE","U / 免费解锁"):
            Tr("U / BUY FOR 10,000 GOLD","U / 购买：10,000 银行金币");
        UiDossierText(action,unlock.left+pad,unlock.top+UIS(5),unlock.right-unlock.left-2*pad,unlock.bottom,edge);
    }
    BlendRectWin(button.left,button.top,button.right,button.bottom,0x183039,1);
    FrameRectWin(button.left,button.top,button.right,button.bottom,color,.65f,1);
    DrawTextSmallLiteralWin(button.left+pad,button.top+(button.bottom-button.top-FONT_H)/2,
                            Tr("T / TRY IN PRACTICE","T / 进入训练场试用"),color);
}

static unsigned MenuTone(unsigned a,unsigned b,int strength) {
    unsigned result=0;
    for (int i=0;i<3;i++) {
        unsigned v=(((a>>(i*8))&255)*(100-strength)+((b>>(i*8))&255)*strength)/100;
        result|=v<<(i*8);
    }
    return result;
}
/* Preserve the old corridor on both routes. Only its light falloff changes. */
static void DrawFacilityArt(RECT art) {
    const int combined=UiFieldCombine();
    const unsigned accent=MenuTone(UiFieldDim(),UiFieldAccent(),combined?75:65);
    int w=art.right-art.left,h=art.bottom-art.top;
    if (w<20 || h<20) return;
    const unsigned backdrop=UiFieldBg(),rowFill=UI_BG_ROW;
    int cx=art.left+w*47/100,cy=art.top+h*49/100;
    int dw=w/10,dh=h/3;
    for (int y=art.top;y<art.bottom;y++) {
        float d=(float)abs(y-cy)/fmaxf(1,h/2);
        int left=cx-dw-(int)(d*w*.28f);
        int right=cx+dw+(int)(d*w*.28f);
        unsigned wall=MenuTone(backdrop,accent,(combined?13:9)+(int)(d*12));
        unsigned middle=y<cy?MenuTone(rowFill,accent,14):MenuTone(backdrop,accent,8);
        BlendRectWin(art.left,y,left,y+1,wall,1);
        BlendRectWin(left,y,right,y+1,middle,1);
        BlendRectWin(right,y,art.right,y+1,wall,1);
    }
    int edge=UIS(2);
    for (int n=1;n<=5;n++) {
        int offset=n*n*w/106;
        int y=n*n*h/108;
        int x0=cx-dw-offset,x1=cx+dw+offset;
        BlendRectWin(x0,cy-dh/2-y,x1,cy-dh/2-y+edge,accent,.35f);
        BlendRectWin(x0,cy+dh/2+y,x1,cy+dh/2+y+edge,accent,.24f);
        BlendRectWin(x0,cy-dh/2-y,x0+edge,cy+dh/2+y,accent,.24f);
        BlendRectWin(x1-edge,cy-dh/2-y,x1,cy+dh/2+y,accent,.24f);
    }
    BlendRectWin(cx-dw,cy-dh/2,cx+dw,cy+dh/2,MenuTone(0x080a0c,accent,4),1);
    FrameRectWin(cx-dw,cy-dh/2,cx+dw,cy+dh/2,accent,.9f,2);
    BlendRectWin(cx-1,cy-dh/2,cx+1,cy+dh/2,accent,.28f);
    for (int i=0;i<4;i++) {
        int y=cy+dh/2+h/20+i*h/21;
        int half=dw/6+i*w/45;
        BlendRectWin(cx-half,y,cx+half,y+edge,accent,.95f);
    }
    FrameRectWin(art.left,art.top,art.right,art.bottom,accent,.55f,1);
}
/* Render the events inside the old artwork card; no overlay on buttons,
 * no camera jolt or full-screen flashing. Geometry remains stable when disabled.
 * Existing palette + low-contrast glass/reflections give CPU and Web parity. */
static void DrawFacilityAtmosphere(RECT art, unsigned accent){
    int w=art.right-art.left,h=art.bottom-art.top;
    if(w<80 || h<80)return;
    int x=art.left,y=art.top;
    SysMenuAmbientBeat beat=UiMainMenuAmbientEnabled()?Sys256MenuAmbientCurrent():MENU_BEAT_NONE;
    float a=beat==MENU_BEAT_NONE?0.f:Sys256MenuAmbientStrength();
    unsigned wall=MenuTone(UiFieldBg(),accent,18), metal=MenuTone(UiFieldDim(),accent,42);
    int lx=x+w*46/100,ly=y+h*15/100,lw=w/15;
    BlendRectWin(lx-1,y+h/40,lx+1,ly,metal,.8f);
    FrameRectWin(lx-lw,ly,lx+lw,ly+h/20,metal,.8f,1);
    float lamp=beat==MENU_BEAT_FLICKER_LAMP?(.24f-.17f*a):.24f;
    BlendRectWin(lx-lw+1,ly+1,lx+lw-1,ly+h/20-1,0x837548,lamp);
    /* The right wall window is stable, with one faint external silhouette. */
    int wx=x+w*72/100,wy=y+h*22/100,ww=w*19/100,wh=h*31/100;
    BlendRectWin(wx,wy,wx+ww,wy+wh,0x080e12,.85f);
    FrameRectWin(wx,wy,wx+ww,wy+wh,metal,.8f,2);
    BlendRectWin(wx+ww/2,wy,wx+ww/2+2,wy+wh,metal,.48f);
    for(int k=0;k<3;k++){
        int sx=wx+ww*(2+k*2)/10;BlendRectWin(sx,wy+3,sx+1,wy+wh-3,0x596870,.21f);
    }
    if(beat==MENU_BEAT_WINDOW_SHADOW){
        int sx=wx+ww/2+(int)(a*ww/8),sy=wy+wh/5;
        BlendRectWin(sx-ww/12,sy,sx+ww/12,sy+wh/5,0x020305,.65f*a);
        BlendRectWin(sx-ww/7,sy+wh/5,sx+ww/7,wy+wh-2,0x020305,.55f*a);
    }
    /* A thin portrait and glass scratches, with a single shadow behind its frame. */
    int fx=x+w/9,fy=y+h/4,fw=w/9,fh=h/4;
    FrameRectWin(fx,fy,fx+fw,fy+fh,metal,.74f,2);
    BlendRectWin(fx+3,fy+3,fx+fw-3,fy+fh-3,wall,.82f);
    int eye=fx+fw/2+(beat==MENU_BEAT_PORTRAIT_SHIFT?(int)(a*fw/5):0);
    BlendRectWin(eye-fw/9,fy+fh/6,eye+fw/9,fy+fh/2,0x111419,.76f);
    BlendRectWin(eye-fw/5,fy+fh/2,eye+fw/5,fy+fh*4/5,0x16191c,.75f);
    if(beat==MENU_BEAT_HALL_HUNTER){
        int bx=x+w*47/100,by=y+h*43/100,bw=w/48,bh=h/17;
        BlendRectWin(bx-bw,by,bx+bw,by+bh,0x050607,.83f*a);
        BlendRectWin(bx-bw*2,by+bh,bx+bw*2,by+bh*3,0x030406,.79f*a);
        BlendRectWin(bx-bw*3,by+bh,bx-bw*2,by+bh*3,0x050607,.72f*a);
        BlendRectWin(bx+bw*2,by+bh,bx+bw*3,by+bh*3,0x050607,.72f*a);
        BlendRectWin(bx-bw*2,by+bh*3,bx-bw/2,by+bh*4,0x030406,.75f*a);
        BlendRectWin(bx+bw/2,by+bh*3,bx+bw*2,by+bh*4,0x030406,.75f*a);
    }
    if(beat==MENU_BEAT_METAL_CLANG){
        int sx=x+w*28/100,sy=y+h*76/100;
        for(int i=0;i<5;i++){
            int ex=sx+(i-2)*w/45,ey=sy+i*h/80;
            BlendRectWin(ex,ey,ex+2,ey+2,0xa98b57,.38f*a);
        }
    }
}

static void DrawMainMenuDetails(const MainMenuLayout *M) {
    RECT card=M->detail;
    if (card.right<=card.left || card.bottom<=card.top) return;
    if (!WelcomeOpen() && InRoleDossier()) {
        int role=DossierRole();
        if (role>=0) {
            UiPanel9(card.left,card.top,card.right,card.bottom,0);
            DrawRoleDetails(card,role);
        }
        return;
    }
    if(MenuActionAt(menuSelection)==MENU_CAMPAIGN){
        int w=card.right-card.left-UIS(18),top=card.top+UIS(10),bottom=card.bottom-UIS(6);
        const char *brief[5]={
            Tr("BLACKBOX: divided power / redirect light / backup line","黑匣：分区供电 / 诱光 / 备用线路"),
            Tr("ARCHIVE: three reels / isolate PA / side alcove","档案：三盘磁带 / 隔离广播 / 隐藏侧室"),
            Tr("CONDENSER: close valves / steam cover / bypass","冷凝：关闭阀门 / 蒸汽断视 / 检修旁路"),
            Tr("VAULT: sealed task assets / false gold / stash","金库：封存任务资产 / 识破假金 / 藏财点"),
            Tr("TRAIN: six doors / emergency lane / recorder","列车：六节机关 / 应急侧门 / 列车记录")};
        for(int i=0;i<5 && top<bottom;i++){
            UiDossierText(brief[i],card.left+UIS(9),top,w,bottom,UI_INK);
            top+=UiDossierMeasure(brief[i],w)+UIS(8);
        }
        return;
    }
    if(mainMenuMore==PM_STORY){
        int w=card.right-card.left-UIS(20),top=card.top+UIS(14);
        MainMenuAction a=MenuActionAt(menuSelection);
        const int survival=a==MENU_STORY_SURVIVAL || (a>=MENU_STORY_HARD_REPLAY_1 && a<=MENU_STORY_HARD_REPLAY_3);
        if(a>=MENU_STORY_REPLAY_1 && a<=MENU_STORY_HARD_REPLAY_3){
            char replay[120];snprintf(replay,sizeof replay,Tr("CHAPTER %d / %s / NO REPEAT REWARD","章节%d / %s / 不重复结算"),
                1+(a-MENU_STORY_REPLAY_1)%3,survival?Tr("Survival","生存"):Tr("Narrative","叙事"));
            UiDossierText(replay,card.left+UIS(10),top,w,card.bottom,UI_ACCENT);
            return;
        }
        UiDossierText(survival?Tr("B-17 / SURVIVAL","B-17 / 生存体验"):Tr("B-17 / NARRATIVE","B-17 / 叙事体验"),
            card.left+UIS(10),top,w,card.bottom,UI_ACCENT);
        top+=UiDossierMeasure("B-17 / SURVIVAL",w)+UIS(12);
        UiDossierText(survival?Tr("Live hunters, limited resources and chapter retries. The same story, checkpoints and ending.",
                                 "真实敌人、有限资源与章节重试。保留原剧情、检查点和结尾。"):
                               Tr("No live hunters or resource drain. Solve the original story devices at your own pace.",
                                  "无真实追击或资源消耗，自由体验原剧情机关。"),
             card.left+UIS(10),top,w,card.bottom-UIS(10),UI_INK);
        return;
    }
    DrawFacilityArt(card);
    DrawFacilityAtmosphere(card,UiFieldAccent());
}

static void DrawMainMenu(const MainMenuLayout* M) {
    if (menuSelection<0 || menuSelection>=M->count) menuSelection=0;
    int left=M->panel.left+M->padX;
    int th=TextMediumLiteralHeight();
    unsigned tint=UiFieldAccent();
    BlendRectWin(0,0,winW,winH,MenuTone(UiFieldBg(),tint,UiFieldCombine()?7:5),1);
    /* Top rail always previews the next expedition, including immediately
       after a bank change. The selected Continue scene belongs to its save. */
    const int next=PreviewThreatTier();
    const char *roman[4]={"I","II","III","IV"};
    BlendRectWin(0,0,winW,UIS(2),ThreatTierColor(next),1);
    BlendRectWin(M->panel.left,M->titleY,M->panel.left+UIS(2),M->subY+FONT_H,tint,.85f);
    DrawTextMediumLiteralWin(left,M->titleY,"C A N I T Y",UiFieldInk());
    char subtitle[112];
    if(MainMenuContinueFocused() && SaveHasPendingRun())
        snprintf(subtitle,sizeof subtitle,Tr("DISORDER PROTOCOL / SAVED %s / NEXT %s","失序协议 / 存档 %s / 新局 %s"),roman[UiThemeTier()],roman[next]);
    else snprintf(subtitle,sizeof subtitle,Tr("DISORDER PROTOCOL / NEXT %s","失序协议 / 新局 %s"),roman[next]);
    UiTrimSmallText(subtitle,(M->panel.right-left)*renderW/(winW?winW:1));
    DrawTextSmallLiteralWin(left,M->subY,subtitle,UI_INK_DIM);
    for(int i=0;i<M->count;i++) {
        int y=M->firstY+i*M->rowH,sel=i==menuSelection;
        MainMenuAction action=MenuActionAt(i);
        int primary=action==MENU_CONTINUE || action==MENU_STORY || action==MENU_FIRST_STORY || action==MENU_CLASSIC;
        int bottom=y+M->rowH-UIS(3);
        unsigned base=sel?UI_BG_SEL:primary?UI_BG_ROW:UiFieldBg();
        BlendRectWin(M->panel.left,y,M->panel.right,bottom,base,1);
        if(sel)FrameRectWin(M->panel.left,y,M->panel.right,bottom,tint,.70f,1);
        if (sel) UiRowSel(M->panel.left,y,M->panel.right,bottom,1);
        const char *label=MenuLabel(i);
        char line[128];
        if (action==MENU_CONTINUE && hasSave)
            snprintf(line,sizeof line,Tr("%s  /  %s F%02d","%s  /  %s 第%d层"),label,
                     SavePendingStorySurvival()?Tr("Survival","生存"):SavePendingStory()?Tr("Story","剧情"):Tr("Saved","存档"),SavePendingFloor());
        else snprintf(line,sizeof line,"%s",label);
        int width=M->panel.right-left-UIS(8);
        unsigned color=sel?UiFieldInk():UiFieldDim();
        if (th<=M->rowH-UIS(2) && TextMediumLiteralWidth(line)<=width)
            DrawTextMediumLiteralWin(left,y+(M->rowH-th)/2,line,color);
        else {
            UiTrimSmallText(line,width);
            DrawTextSmallLiteralWin(left,y+(M->rowH-FONT_H)/2,line,color);
        }
    }
    DrawMainMenuDetails(M);
    BlendRectWin(M->panel.left,M->footRuleY,winW-UIS(20),M->footRuleY+1,UI_EDGE,.85f);
    /* Literal 1x glyphs occupy render pixels before the final screen stretch. */
    int brandWidth = TextSmallLiteralWidth(CANITY_DISPLAY_VERSION)*winW/(renderW>0?renderW:1);
    DrawTextSmallLiteralWin(winW-brandWidth-UIS(20),M->footY,CANITY_DISPLAY_VERSION,UI_INK_DIM);
}

static void DrawGenericMenuTitle(MenuGeo g) {
    unsigned int titleColor = (currentState == STATE_MAIN_MENU) ? UI_ACCENT : UI_ACCENT;
    /* 通关结局的标题用绿色 —— 和「理智耗尽」的暗红区分开 */
    if (currentState == STATE_GAMEOVER && gameWon) titleColor = 0x0060E070u;
    if (currentState == STATE_MAIN_MENU) {
        char sb[48];
        /* 页脚位置按"文字实际高度"算，不写死偏移 ——
           否则大字库下会被窗口下沿切掉半行（BEST LEVEL 就中过）。
           y 是文字左上角，所以最后一行要留出一个文字高度。 */
        int th = TextHeightWin();
        int y2 = winH - th - UIS(10);
        int y1 = y2 - th - UIS(6);
        /* v1.8：货币不再是裸文字 —— 前面加一颗菱形水晶图标 */
        sprintf(sb, "GOLD  %d", carryGold);
        {
            int tw = TextWidthWin(sb);
            int tx = (winW - tw) / 2;
            int cy2 = y1 + TextHeightWin() / 2;
            int s2 = UIS(5);
            for (int dy = -s2; dy <= s2; dy++) {
                int span = s2 - (dy < 0 ? -dy : dy);
                for (int dx = -span; dx <= span; dx++) {
                    unsigned int c = (dx == 0 || dy == 0) ? 0x00E8FBFFu : 0x0040B8F0u;
                    /* 屏幕坐标直接写像素池（菜单态整屏都在同一个缓冲里） */
                    int px = (tx + dx - UIS(14)) * renderW / winW;
                    int py = (cy2 + dy) * renderH / winH;
                    PutPixel(px, py, c);
                }
            }
            DrawTextWin(tx, y1, sb, 0x0060D0FFu);
        }
        char bb[48];
        sprintf(bb, "BEST LEVEL %d", bestLevel);
        DrawTextCenterWin(winW / 2, y2, bb, 0x00808080u);
        /* 版本号：右下角低调显示，方便对着存档确认是哪个版本 */
        int brandWidth=TextSmallLiteralWidth(CANITY_DISPLAY_VERSION)*winW/(renderW>0?renderW:1);
        DrawTextSmallLiteralWin(winW-brandWidth-UIS(14),y1-TextHeightWin(),CANITY_DISPLAY_VERSION,UI_INK_DIM);
    }
    /* v2.9：标题为空就不画 —— 安全屋靠顶部页签表明位置，
       那行大红「SAFE HOUSE - SHOP」会把改造树整个盖住（用户要求去掉）。 */
    if (g.title && g.title[0]) DrawTitleWin(Transl(g.title), g.titleY, titleColor);
}


/* Wrap UTF-8 at complete codepoints. Every section has an explicit lower bound. */


/* Use exactly the existing baked world sprite, cropped without stretching.
 * No game camera, light, sprite-accent or monster state is modified. */





/* Fit this longer card label at the actual render resolution. Other cards
 * retain their existing row renderer. */
static void DrawThickHideRow(const char* label,RECT row,unsigned color) {
    const int roomW=(row.right-row.left-2*UIS(8))*renderW/winW;
    const int roomH=(row.bottom-row.top)*renderH/winH;
    const int fullW=TextWidthWin(label),fullH=TextHeightWin();
    if (fullW<=roomW && fullH<=roomH) {
        DrawTextWin((row.left+row.right-fullW*winW/renderW)/2,
                    (row.top+row.bottom-fullH*winH/renderH)/2,label,color);
    } else {
        char compact[128];
        snprintf(compact,sizeof compact,"%s",label);
        UiTrimSmallText(compact,roomW);
        const int smallW=TextSmallLiteralWidth(compact)*winW/renderW;
        const int smallH=FONT_H*winH/renderH;
        DrawTextSmallLiteralWin((row.left+row.right-smallW)/2,
                               (row.top+row.bottom-smallH)/2,compact,color);
    }
}

static void DrawGenericMenuRows(MenuGeo g, int sel, int popupOpen, const int* idx, int pageItemCount) {
    /* THE HUB 升级页：价格列宽度按**本页最宽的价格**算一次，
       等级点列锚在它左边。这样每行都对齐，也不会出现
       "120 GOLD" 压到等级点上的情况。 */
    int hubPriceZone = 0;
    if (0) {
        for (int k = 0; k < UPGRADE_COUNT; k++) {
            char t[40];
            int c2 = UpgradeCost(k);
            if (c2 < 0) sprintf(t, "MAX"); else sprintf(t, "%d GOLD", c2);
            int w2 = TextWidthWin(t);
            if (w2 > hubPriceZone) hubPriceZone = w2;
        }
    }
    /* v6 **几何固定 ≠ 行数固定** ——
       安全屋面板固定成 9 行后，TREE 页本该 0 行（它自己画改造树），
       却把 9 行文本全叠上去，和树节点糊成一片（用户截图）。
       这里把「画几行」和「面板多高」分开：几何用 9，行数仍按 ShopRowCount()。 */
    int startRow = g.scrollOffset;
    int endRow = g.scrollOffset + g.maxVisibleRows;
    if (currentState == STATE_SAFEHOUSE) {
        int realRows = ShopRowCount();
        if (endRow > realRows) endRow = realRows;
    }
    if (endRow > g.count) endRow = g.count;
    if (endRow < 0) endRow = 0;

    for (int i = startRow; i < endRow; i++) {
        const SettingItem* it = NULL;
        if (currentState == STATE_SETTINGS && settingsPage != SETPAGE_ROOT && settingsPage != SETPAGE_BINDDIR) {
            if (i < pageItemCount) it = &settings[idx[i]];
            /* i >= pageItemCount 是 Back 行，it 保持 NULL */
        }

        unsigned int c;
        if (popupOpen) c = 0x00383E3Au;                       /* 弹窗后面的列表压暗 */
        else if (currentState == STATE_HUB && i < UPGRADE_COUNT) {
            int cost = UpgradeCost(i);
            if (cost < 0) c = 0x00707070u;
            else if (carryGold >= cost) c = (i == sel) ? 0x008CFF8Cu : 0x00A0FFA0u;
            else c = (i == sel) ? 0x00FF8080u : 0x00B06060u;
        }
        else c = (i == sel) ? UI_EDGE_HOT : UI_INK_DIM;

        if (currentState == STATE_GAMEOVER && i > 0) {
            if (protocolRun.story) {
                char settlement[112];
                const char *ending=Tr("EVIDENCE TRANSMITTED","证词已传出");
                snprintf(settlement,sizeof settlement,Tr("%s   BANK +%d","%s   银行入账 +%d"),ending,lastRunKept);
                const char *label=i==1?ProtocolFloorName():
                    !gameWon?Tr("Escape: return to main menu","按 Esc 返回主菜单"):settlement;
                DrawTextInRow(label,RowRect(g,i),UI_INK);
                continue;
            }
            /* 复盘：第 2、3 行放统计（通关与失败共用这一页，标题区分） */
            char line[112];
            int mins = (int)(runTime / 60.0f);
            int secs = (int)runTime - mins * 60;
            if (i == 1) {  snprintf(line,sizeof(line),Tr("F%d  %d:%02d  CAUGHT %d","第 %d 层  %d:%02d  被抓 %d"),currentLevel,mins,secs,lastRunCaught); }
            else if (gameWon)
                sprintf(line, "SCORE %d  D%d C%d K%d T%d",
                        lastScore.score, lastScore.s_depth, lastScore.s_coll,
                        lastScore.s_kill, lastScore.s_time);
            else {
                /* v7 第 ㊿ 轮：**死亡页必须能归因**
                   原来只有 LEVEL / TIME / SCORE —— 玩家死了不知道为什么，
                   也不知道身上 6,000 金只退回 2,100，
                   走出这一局学不到任何东西，只会觉得"我明明很小心"。

                   现在多给三行：被抓几次 / 金币损失 / 理智在哪层见底。 */


                int caught = lastRunCaught;
                if (i == 1) continue;   /* 第 1 行已被上面 LEVEL/TIME 占掉 */
                sprintf(line, "CAUGHT %d  SCORE %d", caught, lastScore.score);
                if (i == 2) {
                    /* 金币：本金 → 实退（35%） */
                    int kept = lastRunKept;
                    snprintf(line,sizeof(line),Tr("CASH %d / RECOVERED %d","钱包 %d / 实际回收 %d"),lastRunGold,kept);
                }
            }
            if(i==2){
                int start,base,seal,rate;
                if(EconomyReceiptGet(&start,&base,&seal,&rate)){
                    long long net=(long long)WalletBank()-start;
                    if(seal) snprintf(line,sizeof(line),Tr("BASE %d / SEALED +%d / NET %+lld","常规 %d / 封签 +%d / 净增 %+lld"),base,seal,net);
                    else if(gameWon) snprintf(line,sizeof(line),Tr("SCORE %d / BANK +%d / NET %+lld","分数 %d / 入账 +%d / 净增 %+lld"),lastScore.score,lastRunKept,net);
                    else snprintf(line,sizeof(line),Tr("SCORE %d / RECOVERED %d / NET %+lld","分数 %d / 回收 %d / 净增 %+lld"),lastScore.score,lastRunKept,net);
                }
            }
            RECT stats=RowRect(g,i);
            UiDossierText(line,stats.left+UIS(6),stats.top+UIS(2),stats.right-stats.left-UIS(12),
                          stats.bottom,(i==sel)?UI_ACCENT:UI_INK);
            continue;
        }

        /* CONTROLS 页的说明文字用左对齐 ——
           居中对齐遇到长句子会超出面板左右边缘。 */
        if (currentState == STATE_HELP) {
            DrawTextInRowLeft(MenuLabel(i), RowRect(g, i), c);
            continue;
        }

        /* 键位绑定行：单行「名称 ····· 键名」，值右对齐。
           之前是两行式（标签一行 + 值一行），但行高 UIS(44) 扣掉边距只剩
           36px，装不下两行 24px 的文字，标签会压到相邻行 —— 显示不全。 */
        if (it && IsKeyBindItem(it)) {
            RECT row = RowRect(g, i);
            const char *valStr = BindActionOfItem(it) == rebindingAct
                ? "..." : Transl(VkName(*it->value));
            row.left+=UIS(8); row.right-=UIS(8);
            RECT name=row,value=row;
            int reserved=(TextWidthWin(valStr)*winW+renderW-1)/renderW;
            if(reserved>(row.right-row.left)/2)reserved=(row.right-row.left)/2;
            value.left=row.right-reserved;
            name.right=value.left-UIS(6);
            UiFitSettingLine(name,Transl(it->name),c,-1);
            UiFitSettingLine(value,valStr,0x0070B0D0u,1);
            continue;
        }

        /* ---- v2.1：THE HUB 升级页改成三列 ----
           原来是「名字 + LV + 价格」拼成一整串再居中画，窗口一窄就顶出面板
           （实测 800x600 下 QUIETER / ECO / REST 三行都出界被切）。
           现在拆成三列，每一列各自对齐、各自截断，永远不会出界。 */
    if (0) {
            /* v3.4：携带档位行 —— 只画文字，没有等级点 */
            DrawTextInRow(MenuLabel(i), RowRect(g, i), c);
            continue;
        }
    if (0) {
            RECT row = RowRect(g, i);
            int th2 = TextHeightWin();
            int y = row.top + ((row.bottom - row.top) - th2) / 2;
            int x0 = row.left + UIS(12);
            int x1 = row.right - UIS(12);

            /* 右列：价格（右对齐，买不起变暗红） */
            char price[40];
            int cost = UpgradeCost(i);
            unsigned int priceCol;
            if (cost < 0) {
                sprintf(price, "MAX");
                priceCol = UI_ACCENT;
            } else {
                sprintf(price, "%d GOLD", cost);
                priceCol = (carryGold >= cost) ? 0x0060D0FFu : 0x00C86868u;
            }
            int pw = TextWidthWin(price);
            DrawTextWin(x1 - pw, y, price, priceCol);

            /* 中列：等级用 3 个小方块表示（实心 = 已买），比 "LV2/3" 省地方也更直观。
               列位置锚在价格列左边 —— 跟着每行自己的价格浮动会让方块左右乱跳。 */
            int lv = UpgradeLevel(i);
            int sq = th2 / 2; if (sq < 6) sq = 6;
            int sp = sq / 2; if (sp < 2) sp = 2;
            int lvW = UPG_MAX * sq + (UPG_MAX - 1) * sp;
            int lvX = x1 - hubPriceZone - UIS(20) - lvW;
            int sy = row.top + ((row.bottom - row.top) - sq) / 2;
            for (int k = 0; k < UPG_MAX; k++) {
                int sx = lvX + k * (sq + sp);
                if (k < lv) BlendRectWin(sx, sy, sx + sq, sy + sq, 0x00C8E8FFu, 0.95f);
                else        FrameRectWin(sx, sy, sx + sq, sy + sq, PAL_DIM, 0.9f, 2);
            }

            /* 左列：名字，右边界卡到等级点左边 —— 放不下就 ".." 截断 */
            char nm[64];
            sprintf(nm, "%s", UpgradeName(i));
            ClampRowText(nm, lvX - UIS(14) - x0);
            DrawTextWin(x0, y, nm, c);
            continue;
        }

        if(currentState==STATE_SAFEHOUSE) {
            RECT row=RowRect(g,i);
            char text[256]; snprintf(text,sizeof(text),"%s",MenuLabel(i));
            ClampRowText(text,row.right-row.left-UIS(8));
            DrawTextInRowLeft(text,row,c);
        } else if(currentState==STATE_SETTINGS) {
            RECT row=RowRect(g,i);
            row.left+=UIS(6); row.right-=UIS(6);
            if (it && it->value==&pitchLookEnabled) {
                /* The accessible label includes the input hint. The modal adds Home. */
                char line[104];
                snprintf(line,sizeof line,"%s: %s",Transl(it->name),Transl(it->options[*it->value?1:0]));
                UiFitSettingLine(row,line,c,0);
            } else UiFitSettingLine(row,Transl(MenuLabel(i)),c,0);
        } else if(currentState==STATE_SKILL_PICK && pickMode!=1 && skillPickOptions[i]==IR_ARMOR) {
            DrawThickHideRow(MenuLabel(i),RowRect(g,i),c);
        } else DrawTextInRow(MenuLabel(i), RowRect(g, i), c);
    }

    if(currentState==STATE_SAFEHOUSE && shopPage==SHP_SHOP) {

        char hint[80];snprintf(hint,sizeof(hint),"R  REFRESH %d/1",shopRefreshUsed?0:1);
        DrawTextInRowLeft(hint,RowRect(g,SHOP_OFFERS+1),PAL_CYAN);
    }
}

static void DrawMenuScrollIndicator(MenuGeo g) {
    /* 绘制滚动指示器 */
    if (g.count > g.maxVisibleRows) {
        int barH = g.panel.bottom - g.firstY;
        int thumbH = (int)((float)g.maxVisibleRows / g.count * barH);
        if (thumbH < 20) thumbH = 20;
        int thumbY = g.firstY + (int)((float)g.scrollOffset / (g.count - g.maxVisibleRows) * (barH - thumbH));
        int barX = g.panel.right - UIS(12);
        BlendRectWin(barX, g.firstY, barX + UIS(8), g.panel.bottom, 0x00202020, 0.5f);
        BlendRectWin(barX, thumbY, barX + UIS(8), thumbY + thumbH, UI_ACCENT, 0.8f);

        /* 顶部/底部箭头提示 */
        if (g.scrollOffset > 0) {
            DrawTextCenterWin(g.panel.left + (g.panel.right - g.panel.left) / 2, g.firstY - UIS(20), "^", UI_ACCENT);
        }
        if (g.scrollOffset + g.maxVisibleRows < g.count) {
            DrawTextCenterWin(g.panel.left + (g.panel.right - g.panel.left) / 2, g.panel.bottom + UIS(4), "v", UI_ACCENT);
        }
    }
}

static void DrawMenuText(void) {
    if(currentState==STATE_SAFEHOUSE)return;
    /* ==================================================================
     * v7 第 ㊿ 轮：**商店必须在 GetMenuGeo() 之前分派**
     * ==================================================================
     * 上一版我把分派放在 GetMenuGeo() 之��—— 结果永远是
     * GetMenuGeo() → MakeGeo(SAFEHOUSE) 先崩，我那个独立面板
     * 一次都没跑到。
     *
     * 现在把它提到最前面：安全屋这一页完全不碰通用几何。
     * ================================================================ */
    /* v7 第 ㊿ 轮：安全屋回到通用菜单渲染 —— 它会画页签、
       改造树、局内强化、休息页。之前那条路径的崩溃已随
       ShopPriceAt() 的递归修复而消失。 */
    MenuGeo g = GetMenuGeo();
    int popupOpen = (currentState == STATE_SETTINGS && settingsPopupOpen);

    /* 成就页面：使用专用现代化渲染 */
    if (currentState == STATE_ACHIEVEMENTS) {
        UiDrawAchievementsPage(g);
        return;
    }

    /* v6：**Hub 有 3 页** —— 0 升级列表 / 1 技能树 / 2 银行。
       原来这里写死 hubPage == 1，导致银行页根本进不来，
       掉到下面的通用列表渲染，看起来就是「点 Bank 显示 Hub」。
       现在改成 >= 1，再把 1 和 2 分开。 */
    /* v6：**BANK 是独立状态**，不再和 Hub 共用页号 */
    if (currentState == STATE_BANK) {
        DrawBankPage();
        return;
    }
    if (currentState == STATE_HUB) {
        /* v7 第 54 轮：**技能树临时降级**
           git checkout -- src/skills.c 把 264 行未提交改动冲掉之后，
           切到 Hub 会直接崩溃（无崩溃日志 = 栈耗尽或死循环）。
           我重写的 SkillNodeX/Y 几何和原版不一致，连线也画不出来。
           在重写整个技能树之前，先保证**界面能进、不崩**，
           并且把列表版购买入口留着（Hub 走通用列表渲染）。 */
        int kHubFallbackTree = 0;   /* v7 第 58 轮：6 个空节点补回后技能树正常，永久启用 */   /* v7 第 57 轮：几何修了两次仍然崩，尊重事实——回到列表 */   /* v7 第 57 轮：几何修好后重新启用技能树 */   /* v7 第 54 轮：1=列表降级 0=技能树（树崩溃中） */
        if (!kHubFallbackTree) { DrawSkillTree(); return; }
        /* 降级：走通用列表渲染（下面会画 MenuLabel 行） */
    }


    /* v2.2 主菜单：自己的布局（标题 / 行 / 页脚） */
    if (currentState == STATE_MAIN_MENU) {
        MainMenuLayout M;
        MainMenuCompute(&M);
        DrawMainMenu(&M);
        return;
    }

    DrawGenericMenuTitle(g);
    int sel = MenuItemIndex();
    int idx[SETTING_COUNT];
    int pageItemCount = 0;
    if (currentState == STATE_SETTINGS && settingsPage != SETPAGE_ROOT && settingsPage != SETPAGE_BINDDIR) {
        pageItemCount = PageItems(idx);
    }

    /* 确保选中的项在可见范围内 */
    if (sel >= 0 && sel < g.count) {
        if (sel < g.scrollOffset) {
            g.scrollOffset = sel;
        } else if (sel >= g.scrollOffset + g.maxVisibleRows) {
            g.scrollOffset = sel - g.maxVisibleRows + 1;
        }
    }

    /* 将调整后的滚动偏移保存回全局数组，持久化到下次调用 */
    if (currentState >= 0 && currentState < 8) {
        menuScrollOffsets[currentState] = g.scrollOffset;
    }

    /* Bestiary uses its dedicated dossier layout above. */
    DrawGenericMenuRows(g, sel, popupOpen, idx, pageItemCount);
    DrawMenuScrollIndicator(g);
}

static void DrawTextInRowLeft(const char* text, RECT row, unsigned int color) {
    int th = TextHeightWin();
    int y = row.top + ((row.bottom - row.top) - th) / 2;
    DrawTextWin(row.left + UIS(8), y, text, color);
}


/* Bounded segment rasterization: diagonal graph edges never touch the chrome. */
static void BenchGraphLink(int x0, int y0, int x1, int y1, unsigned int color, int solid) {
    int dx = x1-x0, dy = y1-y0;
    int steps = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
    if (steps < 1 || steps > 12000) return;
    for (int i = 0; i <= steps; i += 3) {
        if (!solid && (i/9)%2) continue;
        int x = x0+(int)((float)dx*i/steps), y = y0+(int)((float)dy*i/steps);
        if (x >= winW*.30f && x+2 < winW-UIS(20) && y >= UIS(70) && y+2 < winH-UIS(178))
            BlendRectWin(x,y,x+2,y+2,color,.9f);
    }
}
static int BenchRouteParent(int id) {
    /* Either starter connects to the union even before either is bought. */
    if(id==BENCH_COUNT+3 && shopNodeSel==BENCH_COUNT+2)return BENCH_COUNT+2;
    return BenchPrereqId(id);
}
static void DrawBenchTree(MenuGeo g) {
    (void)g;
    int th = TextHeightWin(), m = UIS(16);
    static int lastWidth = 0, lastHeight = 0;
    if (lastWidth != winW || lastHeight != winH) {
        BenchResetView(); lastWidth = winW; lastHeight = winH;
    }
    UiPanel9(m,m,winW-m,winH-m,0);
    DrawPageTabs();
    int bx0,by0,bx1,by1; ShopBackButtonRect(&bx0,&by0,&bx1,&by1);
    BlendRectWin(bx0,by0,bx1,by1,0x00243646u,.98f);
    DrawTextCenterWin((bx0+bx1)/2,(by0+by1-th)/2,Tr("BACK","返回"),UI_ACCENT);
    char line[160];
    snprintf(line,sizeof(line),Tr("RUN GOLD %d","局内金币 %d"),WalletRun());
    DrawTextWin(winW-m-UIS(12)-TextWidthWin(line),m,line,UI_ACCENT);
    unsigned branchColor=roleColors[protocolRun.role];
    int w,h; BenchNodeBoxSize(&w,&h);
    for (int id = 0; id < BenchGraphCount(); id++) {
        int pre = BenchPrereqId(id);
        int px = pre >= 0 ? (int)(BenchNodeWorldX(pre)*treeVK+treeVX) : (int)treeVX;
        int py = pre >= 0 ? (int)(BenchNodeWorldY(pre)*treeVK+treeVY) : (int)treeVY;
        int x = (int)(BenchNodeWorldX(id)*treeVK+treeVX), y = (int)(BenchNodeWorldY(id)*treeVK+treeVY);
        int lit = pre < 0 || BenchHas(pre);
        if (id==BENCH_COUNT+3) {
            int other=pre==BENCH_COUNT+1?BENCH_COUNT+2:BENCH_COUNT+1;
            BenchGraphLink((int)(BenchNodeWorldX(other)*treeVK+treeVX),
                           (int)(BenchNodeWorldY(other)*treeVK+treeVY),
                           x,y,BenchHas(other)?UI_ACCENT:UI_EDGE_DIM,BenchHas(other));
        }
        unsigned path=id>=BENCH_COUNT?branchColor:UI_ACCENT;
        BenchGraphLink(px,py,x,y,id==shopNodeSel || pre==shopNodeSel?UI_INFO:(lit?path:UI_EDGE_DIM),lit);
    }
    const unsigned int colors[4] = {0x79CDD5u,UI_ACCENT,UI_DANGER,branchColor};
    int count=BenchGraphCount();
    int id=shopNodeSel>=0 && shopNodeSel<count?shopNodeSel:0;
    int family=BenchArchetype(id);
    const char* path=family<0?ProtocolRoleName(protocolRun.role):SkillArchetypeName(family,g_lang==LANG_ZH);
    RECT area={(LONG)ceilf(winW*.30f),UIS(70),winW-UIS(20),winH-UIS(178)};
    RECT boxes[BENCH_GRAPH_COUNT];
    for (int i=0;i<count;++i) {
        int cx=(int)(BenchNodeWorldX(i)*treeVK+treeVX),cy=(int)(BenchNodeWorldY(i)*treeVK+treeVY);
        int x=cx-w/2,y=cy-h/2;
        boxes[i]=(RECT){x,y,x+w,y+h};
        if(!TreeContains(area,boxes[i]))continue;
        int group=BenchArchetype(i);if(group<0)group=3;
        int owned=BenchHas(i),available=BenchCanBuy(i);
        BlendRectWin(x,y,x+w,y+h,owned?0x0031474Au:0x00182432u,.97f);
        FrameRectWin(x,y,x+w,y+h,i==id?UI_ACCENT:colors[group],available||owned?1.0f:.45f,i==id?2:1);
        char name[40];snprintf(name,sizeof name,"%s",BenchShortName(i));
        UiTrimSmallText(name,(w-6)*renderW/winW);
        int costRow=treeVK>.5f && h>=th+18 ? (FONT_H*winH+renderH-1)/renderH+2 : 0;
        if(name[0] && h-costRow>=FONT_H*winH/renderH+2){
            UiFitSettingLine((RECT){x+2,y+1,x+w-2,y+h-costRow},name,owned?0xBCF0C9u:0xBCC8D5u,0);
        }else BlendRectWin(cx-2,cy-2,cx+2,cy+2,owned?UI_OK:colors[group],1);
        if(costRow) {
            snprintf(line,sizeof line,"%d",BenchNodeCost(i));
            UiFitSettingLine((RECT){x+4,y+h-costRow,x+w-4,y+h-1},line,0xD1B373u,-1);
        }
    }
    TreeDrawTerminal(TreeRouteTip(id,count,BenchRouteParent,BenchArchetype),path,
                     area,count,boxes,UI_INFO);
    if (BenchGraphCount()>BENCH_COUNT) {
        int x=winW*.30f+UIS(14),y=UIS(55);
        char role[120];snprintf(role,sizeof role,Tr("SOUTH / %s","正南 / %s"),ProtocolAbilityName(protocolRun.role));
        UiTrimSmallText(role,winW*2/3-UIS(22));
        DrawTextSmallLiteralWin(x,y,role,branchColor);
    }
    int x=(int)(winW*.30f)+UIS(12),y=winH-UIS(166),right=winW-m-UIS(12),bottom=winH-m;
    int width=right-x-UIS(140);BlendRectWin(x,y,right,bottom,UI_BG_PANEL,1);
    char text[192];
    int tagH=TextMediumLiteralHeight()+UIS(3);
    snprintf(text,sizeof text,Tr("PATH: %s","分支：%s"),path);
    UiFitSettingLine((RECT){x,y,right,y+tagH},text,UI_INFO,-1);
    y+=tagH;
    snprintf(text,sizeof(text),"%s",BenchNodeName(id));
    while(text[0] && TextMediumLiteralWidth(text)>width){size_t n=strlen(text)-1;while(n && ((unsigned char)text[n]&0xC0)==0x80)n--;text[n]=0;}
    DrawTextMediumLiteralWin(x,y+UIS(5),text,UI_ACCENT);y+=TextMediumLiteralHeight()+UIS(10);
    snprintf(text,sizeof(text),Tr("COST %d / THREAT +%.1f","价格 %d金币 / 威胁 +%.1f"),BenchNodeCost(id),(double)BenchThreatCostOf(id));UiTrimSmallText(text,width);DrawTextSmallLiteralWin(x,y,text,UI_GOLD);y+=UIS(23);
    y=UiDossierText(BenchNodeDescription(id),x,y,width,bottom-UIS(27),UI_INK);
    int parent=BenchPrereqId(id);
    const char *status=id>=BENCH_COUNT?ProtocolNodeStatus(id-BENCH_COUNT):
                       BenchHas(id)?Tr("OWNED","已拥有"):BenchCanBuy(id)?Tr("CAN BUY","可购买"):Tr("CHECK FUNDS / PREREQUISITE","检查金币或前置");
    snprintf(text,sizeof(text),Tr("FIRST: %s / %s","前置：%s / %s"),parent>=0?BenchNodeName(parent):Tr("START","起点"),status);
    UiTrimSmallText(text,width);DrawTextSmallLiteralWin(x,bottom-UIS(21),text,UI_INFO);
    int x0,y0,x1,y1;BenchBuyButtonRect(&x0,&y0,&x1,&y1);
    UiRow(x0,y0,x1,y1,BenchCanBuy(id)?UI_ROW_SEL:UI_ROW_DISABLED,1);
    DrawTextSmallLiteralWin(x0+UIS(15),y0+UIS(12),Tr("BUY","购买"),UI_ACCENT);
}


void SafehouseCardRect(int row,RECT* rect) {
    *rect=(RECT){0,0,0,0};if(row<0 || shopPage==SHP_TREE || row>=ShopRowCount())return;
    MenuGeo g=GetMenuGeo();int tx0,ty0,tx1,ty1;PageTabRect(0,&tx0,&ty0,&tx1,&ty1);
    int left=tx1+UIS(20),right=g.panel.right-UIS(18),gap=UIS(10);
    int top=g.panel.top+TextHeightWin()*2+UIS(22),bottom=g.panel.bottom-UIS(64);
    int count=shopPage==SHP_UPGRADE?RUN_UPG_COUNT:shopPage==SHP_REST?5:SHOP_OFFERS;
    if(row==count){
        if(shopPage==SHP_SHOP)right-=UIS(240);
        *rect=(RECT){left,g.panel.bottom-UIS(43),right,g.panel.bottom-UIS(7)};return;
    }
    if(shopPage==SHP_REST){
        int width=(right-left)*52/100,height=(bottom-top-gap*4)/5;
        *rect=(RECT){left,top+row*(height+gap),left+width,top+row*(height+gap)+height};return;
    }
    if (shopPage==SHP_UPGRADE) {
        int columns=(right-left)>=UIS(410)?3:2;
        int rows=1+(RUN_UPG_ROLE+columns-1)/columns;
        int height=(bottom-top-gap*(rows-1))/rows;
        if (row==RUN_UPG_ROLE) {
            *rect=(RECT){left,top,right,top+height};
            return;
        }
        int width=(right-left-gap*(columns-1))/columns;
        int x=left+(row%columns)*(width+gap),y=top+(row/columns+1)*(height+gap);
        *rect=(RECT){x,y,x+width,y+height};
        return;
    }
    int columns=winW>=1000?4:2;
    int rows=(count+columns-1)/columns,width=(right-left-gap*(columns-1))/columns,height=(bottom-top-gap*(rows-1))/rows;
    int col=row%columns,line=row/columns;
    *rect=(RECT){left+col*(width+gap),top+line*(height+gap),left+col*(width+gap)+width,top+line*(height+gap)+height};
}
int SafehouseCardAt(int x,int y) {
    for(int row=0;row<ShopRowCount();row++) {
        RECT r;
        SafehouseCardRect(row,&r);
        if(x>=r.left && x<r.right && y>=r.top && y<r.bottom)return row;
    }
    return -1;
}
static void DrawSupplyIcon(int row,RECT rect) {
    int sprite=ShopProductSprite(row);
    if(sprite>=0) { UiDossierPortrait(sprite,rect,1);
         return;
         }
    int x=(rect.left+rect.right)/2,y=(rect.top+rect.bottom)/2;
    int size=(rect.bottom-rect.top)/3;
    if(size<4)return;
    if(shopOffer[row]==6) {
        FrameRectWin(x-size,y-size/2,x+size,y+size/2,UI_ACCENT,1.0f,UIS(2));
        BlendRectWin(x+size,y-size/5,x+size+UIS(3),y+size/5,UI_ACCENT,1.0f);
        BlendRectWin(x-size+UIS(3),y-size/2+UIS(3),x+size/2,y+size/2-UIS(3),UI_BG_SEL,1.0f);
    } else {
        BlendRectWin(x-size/3,y-size,x+size/3,y+size,UI_ACCENT,1.0f);
        BlendRectWin(x-size,y-size/3,x+size,y+size/3,UI_ACCENT,1.0f);
    }
}
/* Use the same bitmap alphabet as the rest of the game; choose integer backing
   sizes by available width AND height. Layout and input still share the card
   rectangles above, rather than adding a second set of clickable controls. */
static int ShopReadScale(void){return renderH>=1080?3:2;}
static int ShopGlyphWidth(const char* s,int scale){
    return ((TextSmallLiteralWidth(s)-2)*scale*winW+renderW-1)/renderW;
}
static int ShopGlyphHeight(int scale){return (FONT_H*scale*winH+renderH-1)/renderH;}
static int ShopMeasureLine(const char* s,RECT r,int scale){
    while(scale>1 && (ShopGlyphWidth(s,scale)>r.right-r.left ||
                      ShopGlyphHeight(scale)>r.bottom-r.top))--scale;
    return ShopGlyphWidth(s,scale)<=r.right-r.left &&
           ShopGlyphHeight(scale)<=r.bottom-r.top ? scale:0;
}
static void ShopLine(RECT r,const char* s,unsigned ink,int scale,int align){
    scale=ShopMeasureLine(s,r,scale);
    if(!scale || !s[0])return;
    const int w=ShopGlyphWidth(s,scale),h=ShopGlyphHeight(scale);
    int x=align<0?r.left:align>0?r.right-w:(r.left+r.right-w)/2;
    UiDrawLiteralAtScale(x,(r.top+r.bottom-h)/2,s,ink,scale);
}
/* Split a complete two-line label at a UTF-8 boundary, preferring whitespace
   for English. No slicing off a final digit or the percent sign of a price. */
static int ShopPair(const char* s,int width,int scale,char first[192],char second[192]){
    size_t n=strlen(s);
    if(!n || n>=192)return 0;
    strcpy(first,s);second[0]=0;
    if(ShopGlyphWidth(first,scale)<=width)return 1;
    for(int spaces=1;spaces>=0;spaces--)for(size_t i=n-1;i>0;i--){
        unsigned char c=(unsigned char)s[i];
        if((c&0xc0)==0x80 || (spaces && c!=' '))continue;
        const char* tail=s+i;
        while(*tail==' ')tail++;
        if(!*tail)continue;
        memcpy(first,s,i);first[i]=0;
        if(ShopGlyphWidth(first,scale)<=width && ShopGlyphWidth(tail,scale)<=width){
            strcpy(second,tail);return 2;
        }
    }
    return 0;
}
static void ShopBlock(RECT r,const char* s,unsigned ink,int scale){
    char first[192],second[192];
    const int width=r.right-r.left;
    if(!s || !s[0] || width<=0 || r.bottom<=r.top)return;
    for(;scale>0;scale--){
        int rows=ShopPair(s,width,scale,first,second);
        int h=ShopGlyphHeight(scale);
        if(!rows || rows*h>r.bottom-r.top)continue;
        int y=r.top+(r.bottom-r.top-rows*h)/2;
        ShopLine((RECT){r.left,y,r.right,y+h},first,ink,scale,-1);
        if(rows==2)ShopLine((RECT){r.left,y+h,r.right,y+h+h},second,ink,scale,-1);
        return;
    }
}
static void DrawSupplyCard(int row,RECT r) {
    const int pad=UIS(9),gap=UIS(4),x=r.left+pad,right=r.right-pad;
    const int width=right-x,height=r.bottom-r.top-2*pad;
    if(width<=0 || height<3*ShopGlyphHeight(1))return;
    const int scale=ShopReadScale(), compact=height<ShopGlyphHeight(scale)*6;
    int y=r.top+pad;
    int actionH=ShopGlyphHeight(scale);
    if(height<actionH*3+gap*2)actionH=ShopGlyphHeight(1);
    const int actionY=r.bottom-pad-actionH;
    const int discounted=ShopIsDiscounted(row),percent=ShopBeaconPercentAt(row);
    const int affordable=ShopCanBuyProduct(row);
    char badge[64],price[64],state[64],base[64];

    int titleH=ShopGlyphHeight(renderH>=1080?4:2);
    if(!ShopMeasureLine(ShopProductName(row),(RECT){x,0,right,titleH},scale))
        titleH+=ShopGlyphHeight(1);
    ShopBlock((RECT){x,y,right,y+titleH},ShopProductName(row),UI_INK_TITLE,scale);
    y+=titleH+gap;

    snprintf(price,sizeof price,Tr("%d GOLD","%d 金币"),ShopPriceAt(row));
    int priceScale=scale+1;
    if(priceScale>4)priceScale=4;
    int priceH=ShopGlyphHeight(priceScale);
    if(compact && priceH+actionH>height/2)priceH=ShopGlyphHeight(scale);
    if(actionY-y<priceH)priceH=ShopGlyphHeight(1);
    int metaH=ShopGlyphHeight(scale);
    if(actionY-y-priceH<metaH)metaH=ShopGlyphHeight(1);
    const int meta=(discounted||percent) && actionY-y>=priceH+metaH+gap;
    int priceY=actionY-priceH-gap-(meta?metaH:0);
    /* Short cards keep money and action visible before reserving icon space. */
    if(priceY<y){priceY=y;if(priceY+priceH>actionY)priceY=actionY-priceH;}
    int freeH=priceY-y-gap;
    const int side=width<freeH?width:freeH;
    RECT icon={(r.left+r.right-side)/2,y+(freeH-side)/2,(r.left+r.right+side)/2,y+(freeH+side)/2};
    if(side>=UIS(16))DrawSupplyIcon(row,icon);

    if(discounted){
        snprintf(badge,sizeof badge,g_lang==LANG_ZH?"限时省 %d%%":"SAVE %d%%",(int)(shopDiscountPct*100.0f+.5f));
        snprintf(base,sizeof base,Tr("WAS %d","原价 %d"),ShopBasePriceAt(row));
        const int split=x+width*54/100;
        if(meta){
            RECT left={x,priceY+priceH,split-2,priceY+priceH+metaH};
            if(!ShopMeasureLine(base,left,1))snprintf(base,sizeof base,"%d",ShopBasePriceAt(row));
            ShopLine(left,base,UI_INK_DIM,scale,-1);
            ShopLine((RECT){split,priceY+priceH,right,priceY+priceH+metaH},badge,UI_ACCENT,scale,1);
        }else snprintf(price,sizeof price,Tr("%d G   -%d%%","%d 金币  省 %d%%"),
                       ShopPriceAt(row),(int)(shopDiscountPct*100.0f+.5f));
    }
    if(percent && meta){
        snprintf(badge,sizeof badge,Tr("%d%% OF BALANCE","余额的 %d%%"),percent);
        ShopLine((RECT){x,priceY+priceH,right,priceY+priceH+metaH},badge,UI_INFO,scale,-1);
    }
    if(percent && !meta)snprintf(price,sizeof price,Tr("%d G  /  %d%%","%d 金币 / %d%%"),ShopPriceAt(row),percent);
    ShopLine((RECT){x,priceY,right,priceY+priceH},price,UI_GOLD,priceScale,-1);
    const float cooldown=ShopCooldownOf(row);
    if(cooldown>.05f)snprintf(state,sizeof state,Tr("RESTOCK %ds","补货中 %d 秒"),(int)ceilf(cooldown));
    else snprintf(state,sizeof state,"%s",affordable?Tr("BUY","购买"):Tr("FULL / LOW GOLD","满载或金币不足"));
    BlendRectWin(r.left,actionY-2,r.right,r.bottom,UI_BG_PANEL,.62f);
    ShopLine((RECT){x,actionY,right,r.bottom-pad},state,affordable?UI_OK:UI_INK_DIM,scale,-1);
}
static void DrawRecoveryCard(int row,RECT r) {
    int x=r.left+UIS(8),right=r.right-UIS(8),top=r.top+UIS(4),bottom=r.bottom-UIS(4);
    int scale=ShopReadScale(),height=bottom-top;
    const char* name=ShopServiceName(row);
    char text[160];
    if(row<3)snprintf(text,sizeof text,Tr("%d GOLD | USES %d","%d 金币 | 已用 %d 次"),ShopServicePrice(row),ShopServiceUses(row));
    else if(row==4)snprintf(text,sizeof text,Tr("FREE | CD %ds","免费 | 冷却 %d 秒"),(int)ceilf(calibCooldown));
    else snprintf(text,sizeof text,"%s",Tr("FREE | SKILL LIMIT","免费 | 技能限制"));
    int rows=height>=ShopGlyphHeight(scale)*3+UIS(3)?3:2;
    int cell=height/rows;
    ShopLine((RECT){x,top,right,top+cell},name,UI_INK_TITLE,scale,-1);
    ShopLine((RECT){x,top+cell,right,top+2*cell},text,UI_GOLD,scale,-1);
    if(rows==3)ShopLine((RECT){x,top+2*cell,right,bottom},ShopServiceStatus(row),
                       ShopServiceCanUse(row)?UI_OK:UI_INK_DIM,scale,-1);
}
static void DrawRecoveryDetail(void) {
    RECT first;SafehouseCardRect(0,&first);MenuGeo g=GetMenuGeo();
    int x=first.right+UIS(20),right=g.panel.right-UIS(28),bottom=g.panel.bottom-UIS(65),y=first.top;
    int row=shopRow<5?shopRow:0,w=right-x;char text[160];
    UiPanel(x-UIS(8),y,right+UIS(8),bottom,UI_PANEL_NORMAL);y+=UIS(12);
    y=UiDossierText(ShopServiceName(row),x,y,w,bottom,UI_INK_TITLE)+UIS(18);
    if(row<3){float values[3]={sanity,battery,stamina};float maximum=row==0?SanityMax():row==1?(float)BatteryMax():StaminaMax();
        snprintf(text,sizeof(text),Tr("CURRENT %.0f / %.0f","当前 %.0f / %.0f"),(double)values[row],(double)maximum);
        y=UiDossierText(text,x,y,w,bottom,UI_INK)+UIS(10);
        UiBar(x,y,w,UIS(8),values[row]/fmaxf(1,maximum),UI_BAR_NORMAL,UI_ACCENT);y+=UIS(20);
        snprintf(text,sizeof(text),Tr("RESTORE +%.2f / PRICE %d GOLD","本次恢复 +%.2f / 当前价格 %d金币"),(double)ShopServiceGain(row),ShopServicePrice(row));
        y=UiDossierText(text,x,y,w,bottom,UI_GOLD)+UIS(12);
        y=UiDossierText(row==0?Tr("Unlimited recovery. Every use doubles this service price for the rest of the run.","无次数限制。每次使用后，本项服务本局价格翻倍。"):Tr("No cooldown or use limit; prices double per use and persist between floors.","无冷却、无次数限制；每次价格翻倍，跨层保留涨价。"),x,y,w,bottom,UI_INK_DIM)+UIS(14);
    }else y=UiDossierText(row==3?Tr("Skip this non-boss floor. Requires the permanent SHORTCUT skill; once per run.","需要永久捷径技能，跳过当前非首领层，每局限一次。"):Tr("Each QWER hit restores sanity and battery; combos improve recovery. Six misses end the game. Finish for gold. Passive resource drain pauses during play.","每次QWER命中恢复理智和电量，连击提高恢复量；累计6次失误结束。完成可获金币，游玩期间暂停自然理智与电量消耗。"),x,y,w,bottom,UI_INK)+UIS(15);
    if(row==4){
        snprintf(text,sizeof text,Tr("GOLD STILL AVAILABLE ON THIS FLOOR: %d","本层节律校准剩余金币：%d"),RunEconomyRhythmRemaining());
        y=UiDossierText(text,x,y,w,bottom,UI_GOLD)+UIS(6);
    }
    UiDossierText(ShopServiceStatus(row),x,y,w,bottom-UIS(10),ShopServiceCanUse(row)?UI_OK:UI_INFO);
}
static void DrawUpgradeCard(int row,RECT r) {
    int pad=UIS(8),x=r.left+pad,right=r.right-pad,y=r.top+pad,scale=ShopReadScale();
    int h=ShopGlyphHeight(scale),bottom=r.bottom-pad;
    if(bottom-y<4*h)h=ShopGlyphHeight(1);
    ShopBlock((RECT){x,y,right,y+h},Tr(RunUpgName(row),RunUpgNameZh(row)),UI_INK_TITLE,scale);
    y+=h+UIS(3);
    int level=RunUpgLevel(row),pip=UIS(10);
    for(int i=0;i<RUN_UPG_MAX;i++) {
        int x=r.left+pad+i*(pip+UIS(5));
        if(i<level)BlendRectWin(x,y,x+pip,y+pip,UI_ACCENT,1.0f);
        else FrameRectWin(x,y,x+pip,y+pip,UI_EDGE,.95f,1);
    }
    y+=pip+UIS(8);
    ShopBlock((RECT){x,y,right,bottom-h},Tr(RunUpgDesc(row),RunUpgDescZh(row)),UI_INK_DIM,scale);
    char price[64];
    int cost=RunUpgCost(row);
    if(cost<0)snprintf(price,sizeof(price),"%s",Tr("MAX LEVEL","已满级"));
    else snprintf(price,sizeof(price),Tr("LV %d/%d / %d GOLD","等级 %d/%d / %d 金币"),level,RUN_UPG_MAX,cost);
    ShopLine((RECT){x,bottom-h,right,bottom},price,cost>=0&&WalletCanPayRun(cost)?UI_GOLD:UI_INK_DIM,scale,-1);
}
static void DrawSafehousePage(void) {
    MenuGeo g=GetMenuGeo();
    UiPanel9(g.panel.left,g.panel.top,g.panel.right,g.panel.bottom,0);
    DrawPageTabs();
    int x0,y0,x1,y1;
    ShopBackButtonRect(&x0,&y0,&x1,&y1);
    UiRow(x0,y0,x1,y1,UI_ROW_NORMAL,1.0f);
    ShopLine((RECT){x0+2,y0,x1-2,y1},Tr("BACK","返回"),UI_ACCENT,ShopReadScale(),0);
    char balance[96];
    snprintf(balance,sizeof(balance),Tr("RUN GOLD %d","局内金币 %d"),WalletRun());
    ShopLine((RECT){x1+UIS(6),g.panel.top+UIS(4),g.panel.right-UIS(18),y1},
             balance,UI_ACCENT,ShopReadScale(),1);
    if(shopPage==SHP_SHOP){RECT r;char refresh[96];ShopRefreshButtonRect(&r);
        UiRow(r.left,r.top,r.right,r.bottom,UI_ROW_NORMAL,1);
        if(ShopRefreshCooldown()>0)snprintf(refresh,sizeof(refresh),Tr("RESTOCK IN %ds  [F5]","刷新剩余 %d秒 [F5]"),(int)ceilf(ShopRefreshCooldown()));
        else snprintf(refresh,sizeof(refresh),"%s",Tr("REFRESH STOCK [F5]","刷新补给 [F5]"));
        r.left+=UIS(6);r.right-=UIS(6);
        ShopBlock(r,refresh,ShopRefreshCooldown()>0?UI_INK_DIM:UI_ACCENT,ShopReadScale());
    }
    int count=shopPage==SHP_UPGRADE?RUN_UPG_COUNT:(shopPage==SHP_REST?5:4);
    for(int row=0;row<ShopRowCount();row++) {
        RECT r;
        SafehouseCardRect(row,&r);
        if(r.right<=r.left || r.bottom<=r.top)continue;
        const int focused=shopRow==row;
        const int hovered=safehouseHoverRow==row &&
            g_mousePos.x>=r.left && g_mousePos.x<r.right &&
            g_mousePos.y>=r.top && g_mousePos.y<r.bottom;
        /* Hover must follow the displayed card, not reassign the Enter target. */
        UiRow(r.left,r.top,r.right,r.bottom,focused?UI_ROW_SEL:UI_ROW_NORMAL,1.0f);
        FrameRectWin(r.left,r.top,r.right,r.bottom,focused?UI_EDGE_HOT:hovered?UI_INFO:UI_EDGE,
                     .95f,focused||hovered?2:1);
        if(row>=count) {
            const char* label=Tr("LEAVE SAFE HOUSE","离开安全屋");
            char footer[160];
            snprintf(footer,sizeof(footer),"%s",label);
            r.left+=UIS(6);r.right-=UIS(6);
            ShopLine(r,footer,UI_ACCENT,ShopReadScale(),0);
        } else if(shopPage==SHP_SHOP)DrawSupplyCard(row,r);
        else if(shopPage==SHP_REST)DrawRecoveryCard(row,r);
        else DrawUpgradeCard(row,r);
    }
    if(shopPage==SHP_REST)DrawRecoveryDetail();
}
/* Each fact owns a row: a wrapped upper line must not push the refund off the panel.
 * Prefer the large literal font; use two native-pixel lines when a locale is wider. */
static void BankFact(int x,int y,int w,int h,const char *label,const char *value,unsigned color) {
    char line[160];
    snprintf(line,sizeof line,"%s  %s",label,value);
    int mh=TextMediumLiteralHeight();
    if(TextMediumLiteralWidth(line)<=w && mh<=h) {
        DrawTextMediumLiteralWin(x,y+(h-mh)/2,line,color);
        return;
    }
    int sw=TextSmallLiteralWidth(line)*winW/(renderW>0?renderW:1);
    int sh=FONT_H*winH/(renderH>0?renderH:1);
    if(sw<=w) {
        DrawTextSmallLiteralWin(x,y+(h-sh)/2,line,color);
        return;
    }
    int top=y+(h-2*sh)/2;
    DrawTextSmallLiteralWin(x,top,label,UI_INK_DIM);
    DrawTextSmallLiteralWin(x,top+sh,value,color);
}
static void BankSmallLine(int x,int y,int width,const char *line,unsigned color) {
    char text[160];
    snprintf(text,sizeof text,"%s",line);
    UiTrimSmallText(text,width);
    DrawTextSmallLiteralWin(x,y,text,color);
}
static void BankSliderHelp(int slider,RECT r,int endY) {
    const int smallH=FONT_H*winH/(renderH>0?renderH:1);
    const int y=r.bottom+UIS(12),width=r.right-r.left;
    if(y+smallH>endY)return;
    const char *first=slider
        ? Tr("Contract + starting gold set the minimum tier.","契约和初始携带金币决定最低档位。")
        : Tr("Gold is taken at departure.","出发时扣除携带金币。");
    const char *second=slider
        ? Tr("Spending later cannot lower that tier.","开局后花钱不会降低这个档位。")
        : Tr("The contract minimum still applies at 0 gold.","不携带金币也受契约最低档约束。");
    const int step=smallH+UIS(4);
    if(y+step+smallH<=endY) {
        BankSmallLine(r.left,y,width,first,UI_INK_DIM);
        BankSmallLine(r.left,y+step,width,second,UI_INK_DIM);
    } else {
        BankSmallLine(r.left,y,width,slider
            ? Tr("Spending cannot lower your starting tier.","开局后花钱不会降低初始档位。")
            : Tr("The contract minimum applies at 0 gold.","不携带金币也受契约最低档约束。"),UI_INK_DIM);
    }
}
static void DrawBankPage(void) {
    BlendRectWin(0,0,winW,winH,UI_BG_PANEL,1);
    const int changed=LoopBankEditDirty();
    RECT back;BankBackRect(&back);UiRow(back.left,back.top,back.right,back.bottom,UI_ROW_NORMAL,1);
    DrawTextInRow(changed?Tr("CANCEL","取消"):Tr("BACK","返回"),back,UI_ACCENT);
    RECT save;BankSaveRect(&save);
    UiRow(save.left,save.top,save.right,save.bottom,changed?UI_ROW_SEL:UI_ROW_NORMAL,1);
    DrawTextInRow(Tr("SAVE & BACK","保存并返回"),save,changed?UI_ACCENT:UI_INK_DIM);
    UiTitle(winW/2,winH*14/100,Tr("EXPEDITION CONTROL","行动风险中枢"));
    char text[200];int pad=UIS(35);
    snprintf(text,sizeof(text),Tr("BANK: %d GOLD","银行存款：%d 金币"),WalletBank());
    DrawTextSmallLiteralWin(pad,winH*23/100,text,UI_ACCENT);
    for(int slider=0;slider<2;slider++) {
        RECT r;BankSliderRect(slider,&r);
        if(slider==0)snprintf(text,sizeof(text),Tr("CARRY %d%% / %d GOLD","带入 %d%% / %d 金币"),bankCarryPct*BANK_STEP_PCT,BankCarryAmount());
        else snprintf(text,sizeof(text),Tr("CONTRACT: %s","风险契约：%s"),BankRiskName(bankRiskPlan));
        UiTrimSmallText(text,r.right-r.left);DrawTextSmallLiteralWin(r.left,r.top-UIS(30),text,UI_INK_TITLE);
        int limit=slider?3:BANK_CARRY_STEPS-1,value=slider?bankRiskPlan:bankCarryPct;
        int handle=r.left+(r.right-r.left)*value/limit;
        BlendRectWin(r.left,r.top,r.right,r.bottom,UI_BG_ROW,1);
        BlendRectWin(r.left,r.top,handle,r.bottom,UI_BG_SEL,1);
        FrameRectWin(r.left,r.top,r.right,r.bottom,slider==BankSelectedControl()?UI_EDGE_HOT:UI_EDGE,1,1);
        BlendRectWin(handle-UIS(4),r.top-UIS(4),handle+UIS(4),r.bottom+UIS(4),UI_ACCENT,1);
        RECT next;
        BankSliderRect(1,&next);
        const int helpEnd=slider?winH*81/100-UIS(4):next.top-UIS(34);
        BankSliderHelp(slider,r,helpEnd);
    }
    int x=winW*62/100,right=winW-pad,y=winH*26/100,bottom=winH*81/100;
    UiPanel(x-UIS(14),y-UIS(12),right+UIS(10),bottom,UI_PANEL_NORMAL);
    int rowH=(bottom-y)/6,w=right-x,tier=PreviewThreatTier();
    DrawTextMediumLiteralWin(x,y,Tr("NEW RUN BASELINE","新局基础预测"),UI_INK_TITLE);
    y+=rowH;
    BankFact(x,y,w,rowH,Tr("STARTING MIN.","出发档位下限"),ThreatTierLabel(tier),ThreatTierColor(tier)); y+=rowH;
    snprintf(text,sizeof text,"%d / 15",BankPreviewTier());
    BankFact(x,y,w,rowH,Tr("GOLD PRESSURE","金币压力"),text,UI_ACCENT); y+=rowH;
    snprintf(text,sizeof text,"x%.2f",(double)BankPreviewHearing());
    BankFact(x,y,w,rowH,Tr("AWARENESS","感知倍率"),text,UI_INK); y+=rowH;
    snprintf(text,sizeof text,"x%.2f",(double)BankRiskExitMul(bankRiskPlan));
    BankFact(x,y,w,rowH,Tr("EXIT REWARD","撤离收益"),text,UI_INK); y+=rowH;
    snprintf(text,sizeof text,Tr("%d%% of remaining run gold","剩余局内金币的 %d%%"),ThreatTierRefundPercent(tier));
    BankFact(x,y,w,rowH,Tr("ON DEATH AT THIS TIER","本档阵亡返还"),text,UI_INK);
    /* All four plans remain selectable without a minimum bank balance. */
    const char* tierNames[4] = {Tr("I / BLUE","I / 冷蓝"),Tr("II / VIOLET","II / 蓝紫"),
                                Tr("III / AMBER","III / 琥珀"),Tr("IV / BLOOD","IV / 血红")};
    int smallH=FONT_H*winH/(renderH>0?renderH:1);
    RECT chip;
    for(int stage=0;stage<4;stage++) {
        BankTierRect(stage,&chip);
        int selected=stage==bankRiskPlan;
        BlendRectWin(chip.left,chip.top,chip.right,chip.bottom,selected?UI_BG_SEL:UI_BG_ROW,1);
        FrameRectWin(chip.left,chip.top,chip.right,chip.bottom,ThreatTierColor(stage),1,selected?2:1);
        char label[32];
        snprintf(label,sizeof label,"%s%s",selected?"> ":"",tierNames[stage]);
        BankSmallLine(chip.left+UIS(6),(chip.top+chip.bottom-smallH)/2,chip.right-chip.left-UIS(12),label,ThreatTierColor(stage));
    }
    const int footer=chip.bottom+UIS(8);
    BankSmallLine(pad,footer,winW-pad*2,changed
        ? Tr("Save & Back applies. Cancel or Esc discards.","保存并返回以应用。取消或 Esc 放弃更改。")
        : Tr("Applies to a new run. Continue keeps its tier.","只影响新局。继续游戏保留原档位。"),changed?UI_WARN:UI_INK_DIM);
    if(footer+2*smallH+UIS(4)<=winH)
        BankSmallLine(pad,footer+smallH+UIS(4),winW-pad*2,
            Tr("Daily rules can change the estimate.","每日规则可改变预测。"),UI_INK_DIM);
}


/* 对外唯一入口：顺序与 RenderFrame 里原来那两行一致（面板 → 文字）。 */
void UiDrawMenuPages(void) {
    /* The survival guide owns all five tabs, exit and responsive layout. */
    if(currentState==STATE_HELP){HelpBookDraw();return;}
    if(currentState==STATE_BESTIARY){UiDrawArchivePage(GetMenuGeo());return;}
    DrawMenuPanels();
    DrawMenuText();
}

static const char* MainMenuVisibleLabel(int index) {
    static const char *const labels[][2]={
        [MENU_CONTINUE]={"Continue","继续游戏"},
        [MENU_STORY]={"Story Prologue (Recommended)","剧情模式：失序协议（推荐）"},
        [MENU_FIRST_STORY]={"Enter the Facility","进入设施（推荐）"},
        [MENU_STORY_NARRATIVE]={"Narrative / Peaceful","叙事体验 / 和平"},
        [MENU_STORY_SURVIVAL]={"Survival / Live Threats","生存体验 / 真实威胁"},
        [MENU_STORY_REPLAY_1]={"Replay I / Narrative","回放一 / 叙事"},
        [MENU_STORY_REPLAY_2]={"Replay II / Narrative","回放二 / 叙事"},
        [MENU_STORY_REPLAY_3]={"Replay III / Narrative","回放三 / 叙事"},
        [MENU_STORY_HARD_REPLAY_1]={"Replay I / Survival","回放一 / 生存"},
        [MENU_STORY_HARD_REPLAY_2]={"Replay II / Survival","回放二 / 生存"},
        [MENU_STORY_HARD_REPLAY_3]={"Replay III / Survival","回放三 / 生存"},
        [MENU_CLASSIC]={"Classic Exploration","经典探索"},
        [MENU_ROLES]={"Character Dossiers","角色档案"},
        [MENU_TRAINING]={"Training Course","基础训练"},
        [MENU_UPGRADES]={"Permanent Skills","局外技能"},
        [MENU_BANK]={"Threat Bank","威胁银行"},
        [MENU_MORE]={"Modes & Extras","更多模式与资料"},
        [MENU_QUIT]={"Quit","退出游戏"},
        [MENU_PRACTICE_ARENA]={"Practice Arena","自由训练场"},
        [MENU_CAMPAIGN]={"Campaign / Special Ops","战役 / 特别行动"},
        [MENU_DAILY]={"Daily Challenge","每日挑战"},
        [MENU_ENDLESS]={"Endless","无尽模式"},
        [MENU_BESTIARY]={"Containment Archive","收容档案"},
        [MENU_ACHIEVEMENTS]={"Achievements","成就档案"},
        [MENU_HELP]={"Survival Guide","生存指南"},
        [MENU_SETTINGS]={"Settings","设置"},
        [MENU_BACK]={"Back","返回"},
        [MENU_WELCOME_PRACTICE]={"Practice First","先练习"},
        [MENU_WELCOME_SKIP]={"Go to Main Menu","直接进入主菜单"}
    };
    MainMenuAction action=MenuActionAt(index);
    if (action>=MENU_ROLE_0 && action<=MENU_ROLE_3) return ProtocolRoleName(action-MENU_ROLE_0);
    return action==MENU_NONE?"":Tr(labels[action][0],labels[action][1]);
}
static void OpenMenu(int page,MainMenuAction focus) {
    mainMenuMore=page;menuSelection=0;uiDirty=1;
    for (int i=0;i<MainMenuCount();i++) if (MenuActionAt(i)==focus) {menuSelection=i;break;}
}
void MainMenuOpenRoleReward(void) {
    int role=1;
    while(role<3 && ProtocolRoleUnlocked(role))role++;
    OpenMenu(PM_ROLE_REWARD,MENU_ROLE_0+role);
}

int MainMenuBack(void) {
    if (WelcomeOpen() || mainMenuMore==PM_ROOT) return 0;
    OpenMenu(PM_ROOT,InRoleDossier()?MENU_ROLES:mainMenuMore==PM_STORY?MENU_STORY:MENU_MORE);
    return 1;
}
MainMenuAction MainMenuResolve(void) {
    MainMenuAction action=MenuActionAt(menuSelection);
    if (action==MENU_NONE) {menuSelection=0;return MENU_NONE;}
    if (WelcomeOpen()) {
        protocolProfile.briefSeen=1;
        SaveGame();
        OpenMenu(PM_ROOT,MENU_STORY);
        if (action==MENU_WELCOME_SKIP) return MENU_NONE;
        if (action==MENU_WELCOME_PRACTICE) return MENU_TRAINING;
        return action;
    }
    if (action==MENU_BACK) {MainMenuBack();return MENU_NONE;}
    if (action==MENU_STORY && CanityRules256Active()) {OpenMenu(PM_STORY,MENU_STORY_NARRATIVE);return MENU_NONE;}
    if (action==MENU_STORY_NARRATIVE || action==MENU_STORY_SURVIVAL ||
        (action>=MENU_STORY_REPLAY_1 && action<=MENU_STORY_HARD_REPLAY_3)) {OpenMenu(PM_ROOT,MENU_STORY);return action;}
    if (action==MENU_ROLES) {OpenMenu(PM_ROLES,MENU_ROLE_0+(int)protocolProfile.selected);return MENU_NONE;}
    if (action==MENU_MORE) {OpenMenu(PM_MORE,MENU_DAILY);return MENU_NONE;}
    if (action>=MENU_ROLE_0 && action<=MENU_ROLE_3) {
        int role=action-MENU_ROLE_0;
        if(ProtocolFreeRoleReward() && !ProtocolRoleUnlocked(role))MainMenuUnlockRole(-1,-1);
        else if (ProtocolSelectRole(role)) SaveGame();
        uiDirty=1;
        return MENU_NONE;
    }
    return action;
}

void ShopRefreshButtonRect(RECT* rect) {
    MenuGeo g=GetMenuGeo();
    *rect=(RECT){g.panel.right-UIS(245),g.panel.bottom-UIS(43),g.panel.right-UIS(20),g.panel.bottom-UIS(7)};
}
