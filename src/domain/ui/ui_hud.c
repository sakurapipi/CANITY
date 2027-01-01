#if defined(CANITY_PEER3)
#include "network/net_lan.h"
#include "network/peer_bridge.h"
#endif
#include "field_p4.h"
#include "cart260.h"
#include "env_shelf260.h"
#include "environment_facility_p1.h"
#include "vertical258.h"
#include "throwing.h"
#include "airlock.h"
#include "training_drills_256.h"
#include "campaign_ops.h"
#include "system_256.h"
#include "event_runtime.h"
#include "protocol.h"
#include "interaction.h"
#include "tactical_tools.h"
#include "threat_tier.h"
/* 2026-11-16：从 ui.c 拆出的**局内 HUD**（域内解耦，行为不变）。
   ui.c 已到 3948 行，超出解耦闸门；HUD 这一簇（15 个函数、约 1400 行）
   只依赖公共绘制 API 与三个模块名表，整体搬走不改变状态归属。 */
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
#include "control_effect.h"
#include "hatch.h"
#include "map_rooms.h"
#include "art_direction.h"
#include "achievements.h"
#include "events.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_pages.h"
#include "ui_menu.h"
#include "lang.h"
#include "weapons.h"
#include "shop.h"
#include "bench.h"
#include "run_economy.h"
#include "lockbox.h"   /* v3.0 锁盘 */   /* v2.7 改造树 */
#include "ui_theme.h"
#include "config_256.h"
#include "tactical_256.h"
#include "environment_256.h"
#include "spatial_anchor.h"
#include "difficulty.h"
#include "ui_archive.h"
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

#include "ui_field_style.h"
#include "tutorial.h"
#include "coop/coop_closure.h"
#include "coop/coop_session.h"
#include "coop/coop_immersion.h"

/* Compact terminal type when the actual render receipt is volumetric. CPU
   retains the original atlas, ink, and integer pixel scale. No global font
   override: menus and their interactive hit targets stay independent. */
static int fieldDisplay;
static int HudScale(void) {
    const int normal=TextScale();
    return fieldDisplay && normal>2 ? 2 : normal;
}
static int HudWidth(const char *s) {
    return fieldDisplay?(TextSmallLiteralWidth(Transl(s))-2)*HudScale():TextWidthWin(s);
}
static int HudHeight(void) {return FONT_H*HudScale();}
static unsigned HudInk(unsigned c) {
    if(c==0x00FF00 || c==0x00FFFF || c==0x30FF60 || c==0x60FF90) return UI_FIELD_ACCENT;
    if(c==0xFF3030 || c==0xFF3C3C || c==0xFF6050)return 0xED8B80;
    if(c==0xFFFFFF || c==0xE8E8E8)return UI_FIELD_INK;
    return c;
}
static void HudText(int x,int y,const char *s,unsigned c) {
    if(!fieldDisplay){DrawTextWin(x,y,s,c);return;}
    UiDrawLiteralAtScale(x,y,Transl(s),HudInk(c),HudScale());
}
static void HudCenter(int cx,int y,const char *s,unsigned c) {
    if(!fieldDisplay){DrawTextCenterWin(cx,y,s,c);return;}
    HudText(cx-(int)((int64_t)HudWidth(s)*winW/(2*(renderW>0?renderW:1))),y,s,c);
}

static const char* modNames[MOD_COUNT] = {"DARK", "HUNTED", "CRAMPED", "LEAKY", "RICH", "CALM"};

static const char* modDesc[MOD_COUNT] = {
    "FLASHLIGHT STARTS LOW",
    "THE THING MOVES FASTER",
    "FEWER CONTAINERS",
    "SANITY DRAINS FASTER",
    "MORE CONTAINERS",
    "SANITY DRAINS SLOWER"
};

static const char* themeNames[THEME_COUNT] = {
    "BRICK", "PRISON", "HELL", "WARD", "ICE VAULT", "RUST WORKS", "FLESH CAVE"
};

typedef struct { int scale,width,height; } HudCaption;

/* Secondary HUD labels use the bitmap atlas at an integer backing scale.
   Fit in window coordinates (which can be larger than the framebuffer). */
static int HudCaptionScale(void) {
    return !fieldDisplay && renderH>=1080?3:renderH>=540?2:1;
}

static int HudCaptionWidth(const char *text,int scale) {
    return ((TextSmallLiteralWidth(text)-2)*scale*winW+renderW-1)/renderW;
}

static int HudCaptionHeight(int scale) {
    return (FONT_H*scale*winH+renderH-1)/renderH;
}

static HudCaption HudFitCaption(char *text,int width,int scale) {
    if(width<=0){text[0]=0;return (HudCaption){0};}
    while(scale>1 && HudCaptionWidth(text,scale)>width)--scale;
    if(HudCaptionWidth(text,scale)>width)UiTrimSmallText(text,width*renderW/winW+2);
    return (HudCaption){scale,HudCaptionWidth(text,scale),HudCaptionHeight(scale)};
}

/* A corner map owns the right third, including the frame and its inset. */
static int HudCaptionRight(void) {
    return isMapOpen && !mapFullScreen?winW*2/3-UIS(14)-UIS(6):winW-UIS(12);
}

static int HudCaptionCenteredX(int width,int right) {
    int x=(winW-width)/2;
    if(x+width>right)x=right-width;
    return x;
}

static void HudPaintCaption(int x,int y,const char *text,HudCaption t,unsigned color) {
    if(t.width>0)UiDrawLiteralAtScale(x,y,text,fieldDisplay?HudInk(color):color,t.scale);
}

typedef struct HudBarLayout {
    int barW, barH, labelX, barX, rowGap, y1, y2;
} HudBarLayout;

static HudBarLayout HudBuildBarLayout(void) {
    /* 手电电量 / 体力：左下两条细条，标签按实际文字宽度排版 */
    int barW=UIS(140),barH=UIS(5);
    if(barH<2)barH=2;
    int labelX = UIS(20);
    /* v3.0：能量条已删，只剩 LIGHT / RUN 两条，按最宽标签算起点 */
    int label=HudWidth(Tr("LIGHT","手电")),run=HudWidth(Tr("RUN","冲刺"));
    int barX=labelX+((label>run?label:run)*winW+renderW-1)/renderW+UIS(10);
    /* v1.9：两行标签原来固定差 UIS(22)，而一行文字就有 30 逻辑像素高，
       于是 LIGHT 和 RUN 叠在一起（截图里能看到两个词压成一团）。
       现在行距 = 实际文字高度 + 一点间隙，任何窗口尺寸都不会重叠。 */
    /* Glyphs are painted in render pixels, while these rows use window coordinates. */
    const int fbH=renderH>0?renderH:winH>0?winH:1;
    const int lineH=(HudHeight()*winH+fbH-1)/fbH;
    const int rowGap=lineH+UIS(8);
    const int bottomBand=rowGap+lineH;
    const int y2=winH-(bottomBand>UIS(60)?bottomBand:UIS(60));
    const int y1=y2-rowGap;


    HudBarLayout layout = { barW, barH, labelX, barX, rowGap, y1, y2 };
    return layout;
}

typedef struct {int left,right,x,y,row;} HudHeaderLayout;

static int HudHeaderWidth(const char *text) {
    const int width=renderW>0?renderW:1;
    return (HudWidth(Transl(text))*winW+width-1)/width;
}
static int HudHeaderField(HudHeaderLayout *g,const char *text,unsigned color) {
    const int width=HudHeaderWidth(text);
    if(g->x>g->left && g->x+width>g->right) {
        g->x=g->left;
        g->y+=g->row;
    }
    if(width>g->right-g->left) {
        const int space=g->right-g->left;
        const int height=UiDossierMeasure(text,space);
        UiDossierText(text,g->left,g->y,space,g->y+height,color);
        g->y+=height;
        g->x=g->left;
        return 0;
    }
    UiDrawFloatingText(g->x,g->y,Transl(text),color,HudScale());
    g->x+=width+UIS(14);
    return 1;
}

static int DrawHudRunHeader(int effDetail) {
    char buf[96];
    const int fbH=renderH>0?renderH:1;
    const int fontH=(HudHeight()*winH+fbH-1)/fbH;
    const int guide=trainingMode || (protocolRun.story && ProtocolShowGuide());
    const int walletLeft=UiWalletAt(winW-UIS(16),UIS(12),HudScale(),WalletRun(),0);
    const int left=UIS(20),right=guide ? winW*47/100-UIS(10) : walletLeft-UIS(12),top=UIS(18);
    HudHeaderLayout g={left,right,left,top,fontH+UIS(4)};
    if(VerticalActive() && !air.phase){
        StoryCell258 loc=VerticalCell(posX,posY);
        if(loc.stair){
            int start=loc.stair>2?2:1;
            float ascent=loc.height/STORY_H-start+1;
            if(ascent>=.95f || ascent<=.05f)
                snprintf(buf,sizeof buf,Tr("SECTOR %02d   %dF / %dF","%02d 区   %dF / %dF"),
                         currentLevel,start+(ascent>=.95f),VHDeckCount());
            else snprintf(buf,sizeof buf,Tr("%02d  %dF / %dF  %d%%","%02d 区  %dF / %dF  %d%%"),
                          currentLevel,start,start+1,(int)(ascent*100+.5f));
        }else snprintf(buf,sizeof buf,Tr("SECTOR %02d   %dF / %dF","%02d 区   %dF / %dF"),currentLevel,loc.story+1,VHDeckCount());
    }else snprintf(buf,sizeof buf,Tr("LEVEL %d","第 %d 层"),currentLevel);
    HudHeaderField(&g,buf,UI_FIELD_INK);
    if(campaignMode) {
        snprintf(buf,sizeof buf,Tr("CAMPAIGN %d/5 %s","战役 %d/5 %s"),
                 campaignStage+1,campaignName(campaignStage));
        if(HudHeaderWidth(buf)>right-left) {
            snprintf(buf,sizeof buf,Tr("CAMPAIGN %d/5","战役 %d/5"),campaignStage+1);
            HudHeaderField(&g,buf,UI_FIELD_INK);
            HudHeaderField(&g,campaignName(campaignStage),UI_FIELD_INK);
        } else HudHeaderField(&g,buf,UI_FIELD_INK);
        const char *op=CampaignOpNext();
        if(op)HudHeaderField(&g,op,UI_FIELD_INK);
        if(CampaignTaskPressureGold()>0){
            snprintf(buf,sizeof buf,Tr("SEALED ASSETS %d/3 / PRESSURE %d","封存资产 %d/3 / 任务压力 %d"),
                     CampaignTaskAssets(),CampaignTaskPressureGold());
            HudHeaderField(&g,buf,UI_WARN);
        }
    }
    if(dailyMode) {
        snprintf(buf,sizeof buf,Tr("DAILY %d","每日 %d"),dailySeed%10000);
        HudHeaderField(&g,buf,UI_FIELD_INK);
        if(DailyPowerLostAt(posX,posY))
            HudHeaderField(&g,flashlightOn?Tr("POWER OUTAGE: LIGHT +15%","断电区：照明消耗+15%"):
                Tr("POWER OUTAGE: DARK SAN +25%","断电区：黑暗理智消耗+25%"),UI_WARN);
    }
    static const char* roman[]={"I","II","III","IV"};
    const int tier=CurrentRunThreatTier();
    snprintf(buf,sizeof buf,Tr("PRESSURE %s %.0f%%","综合压力 %s %.0f%%"),roman[tier],100.*EconomyPressureRatio());
    /* The printed threat is still the true rules tier. Training borrows the
       selected visual tone without suggesting it gained rewards or enemies. */
    if(!trainingMode || guideMode || !CanityRules256Active())HudHeaderField(&g,buf,UI_FIELD_ACCENT);

    if(effDetail>=1 && levelMod>=0 && levelMod<MOD_COUNT &&
       g.x+HudHeaderWidth(Transl(modNames[levelMod]))<=g.right)
        HudHeaderField(&g,Transl(modNames[levelMod]),0x00C08040u);
    {
        const int hy = g.y + 5*g.row;
        if (dailyMode) {

            if (!DailyCanProgress()) {
                HudText(UIS(12), hy, Tr("ARCHIVED DAILY RULES", "往日挑战规则"), UI_INK_DIM);
            } else if (DailyDone()) {
                sprintf(buf, "%s", Tr("DAILY COMPLETE", "每日任务完成"));
                HudText(UIS(12), hy, buf, UI_ACCENT);
            } else {
                int cur = DailyCurrent(), goal = DailyGoalParam();
                int avail = winW - UIS(24);
                /* v7 第 61 轮：**DailyGoalTextZh 全工程 0 调用点**
                   中文界面下每日任务全程英文，玩家读不懂自己该干什么。 */
                snprintf(buf,sizeof buf,Tr("DAILY %d/%d  %s","每日 %d/%d  %s"), cur, goal,
                        (g_lang == LANG_ZH) ? DailyGoalTextZh() : DailyGoalTextEn());
                if (HudWidth(buf) > avail) snprintf(buf,sizeof buf,Tr("DAILY %d/%d","每日 %d/%d"), cur, goal);
                HudText(UIS(12), hy, buf, PAL_CYAN);
            }
        }        /* v3.0：**删掉 HUD 上的 PENDING N** ——
       玩家实测「一整个小时都是 PENDING 12」，既看不懂又永远不变。
       待上缴金币只在安全屋/结算页显示就够了。 */

    }

    {
        int dg = 0;
        for (int i = 0; i < LEECH_MAX; i++) if (leeches[i].active && leeches[i].draining) dg = 1;
        if(dg)HudText(left,g.y+g.row,Tr("DRAIN","电量流失"),0x00FF3030u);
        if(dg)g.y+=g.row;
    }
    return g.x==g.left?g.y:g.y+g.row;
}

static int DrawHudFloorEvent(int y,int effDetail) {
    const EventDef *event=EventDefinition(levelEvent);
    if(!event)return 0;
    const int x=UIS(20),pad=UIS(6),scale=HudCaptionScale(),width=winW*47/100-2*pad;
    const int row=HudCaptionHeight(scale)+UIS(4);
    char title[120];
    const char *name=Tr(event->nameEn,event->nameZh);
    snprintf(title,sizeof title,Tr("EVENT: %s","特殊事件：%s"),name);
    if(HudCaptionWidth(title,scale)>width)
        snprintf(title,sizeof title,Tr("EVENT: %s","特殊事件：%s"),Tr(event->shortEn,event->shortZh));
    const HudCaption header=HudFitCaption(title,width,scale);
    /* Event labels share the status column without adding another tile. */
    HudPaintCaption(x+pad,y+(row-header.height)/2,title,header,event->color);

    const char *line=EventPhaseLine();
    if(!line && FieldP4Resolved() && isMapOpen && effDetail>=1){
        if(levelEvent==EV_GRID_SURGE)line=Tr("Surge / charge +25%, noise +15%","增压时回电 +25%，噪声 +15%");
        if(levelEvent==EV_FLOOD)line=Tr("Wet sprint noise +25%","涉水冲刺噪声 +25%");
        if(levelEvent==EV_WHISPER)line=Tr("Drain +15%, near speaker +25%","理智流失 +15%，靠近广播时 +25%");
    }
    if(!line && (EventElapsed()<2.5f || (isMapOpen && effDetail>=1)))
        line=Tr(event->descEn,event->descZh);
    if(!line)return row;
    char detail[300];
    snprintf(detail,sizeof detail,"%s",line);
    const HudCaption body=HudFitCaption(detail,width,scale);

    HudPaintCaption(x+pad,y+row+(row-body.height)/2,detail,body,UI_INK);
    return 2*row;
}

static void DrawHudActiveWarnings(int hudTH,int eventHeight) {
    char buf[64];
    /* ==================================================================
     * 守门人**锁定倒计时**（2026-11-03）
     * ------------------------------------------------------------------
     * 他看见你之后不再立刻开追，而是先亮 1.5 秒。
     * 这个数字必须显眼 —— 它是玩家唯一能读到的"还有多久挨抓"。
     * 放在顶部正中，配一条消耗中的进度条。
     * ================================================================ */
    {
        if (WardenSpotting()) {
            char cb[32];
            sprintf(cb, "%.1f", (double)WardenSpotLeft());
            int cxp = winW / 2;
            int yb  = UIS(54);                 /* 顶部，别压 CANITY HUD 第一行 */

            /* 文字：SPOTTED 0.9 */
            char line[48];
            sprintf(line, "%s  %s", "SPOTTED", cb);
            HudCenter(cxp, yb, line, 0x00FF5030u);

            /* 进度条：从满到空 */
            {
                int barW = UIS(180), barH = UIS(6);
                int x0 = cxp - barW / 2, y0 = yb + UIS(26);
                float f = WardenSpotFrac();
                BlendRectWin(x0, y0, x0 + barW, y0 + barH, 0x00301810u, 0.75f);
                int fill = (int)((float)barW * f);
                if (fill > 0)
                    BlendRectWin(x0, y0, x0 + fill, y0 + barH, 0x00FF4020u, 0.95f);
                FrameRectWin(x0, y0, x0 + barW, y0 + barH, 0x00FF8060u, 0.85f, 2);
            }
        }
    }

    /* 状态效果：常驻显示在 FUSES 下面。
       玩家必须知道自己被怎么了 —— 否则「视野突然变窄」会被当成 bug。
       纵向排布（UIS 是设计分辨率，600 高）：
         86  FUSES
         116 状态效果 1   142 状态效果 2   168 状态效果 3
         196 FLARE / BOTTLE */
    {
        static const char* fxName[FX_COUNT] = { "BLINDED", "SLOWED", "DRAINING" };
        /* v2.4.36：**按真实行距算** ——
           HUD 用的是 hudTH + UIS(4) 当行距，不是 HudHeight()。
           我上一版按 HudHeight()*5 算，比真实高度小，
           所以 SLOWED 还是压在 BOOST 上（用户截图）。
           现在直接跟 BOOST 那一行对齐：
             BOOST 在 hudY3 + hudTH + UIS(4)，效果就从下一行开始。 */
        int fy = UIS(18) + (hudTH + UIS(4)) * 6 + UIS(6) + eventHeight;   /* 6 行 HUD 之后的下一行 */
        for (int i = 0; i < FX_COUNT; i++) {
            float s = FxStrength(i);
            if (s <= 0.0f) continue;
            /* ============================================================
             * 修：**HUD 显示的是 FX 原始强度，不是玩家真实受到的效果**
             * ------------------------------------------------------------
             * FX_SLOW 的 strength 是"归一化到 0.45 系数"的中间量：
             *     game.c: slowMul = 1 - strength * 0.45
             * 所以给 20% 减速要写 strength = 0.444，
             * 而 HUD 直接把 0.444 打成 "SLOWED 44%" —— 玩家以为被减速 44%。
             * 现在按各效果的真实换算显示。
             * ============================================================ */
            float shown = s;
            if (i == FX_SLOW)  shown = s * 0.45f;    /* 实际减速百分比 */
            if (i == FX_DRAIN) shown = s * 1.5f;     /* 实际额外消耗 */
            sprintf(buf, "%s %d%%", Transl(fxName[i]), (int)(shown * 100.0f + 0.5f));
            HudText(UIS(20), fy, buf, 0x00FF6060u);
            fy += hudTH + UIS(4);
        }
    }
}

static void DrawHudVitalsAndStatus(int effDetail,int hudY1) {
    char buf[96];
    /* v2.9：左列改用文字高累加，不再写死 18/52/86 ——
       1080p 下原来 LEVEL 15..80 和 SANITY 44..109 压 36px（报告 严重 #3）。 */
    const int fbH=renderH>0?renderH:1;
    const int hudTH=(HudHeight()*winH+fbH-1)/fbH;
    /* v2.9：**左上角暗底已彻底删除**（用户要求）。
       那块半透明黑边界很硬，在左上角看起来像一块阴影/渲染错误。
       对比度已由文字颜色本身解决（都提到 4.8:1 以上），不再需要底衬。 */
    sprintf(buf, Tr("SANITY: %.0f%%", "理智值：%.0f%%"),100.0*sanity/fmaxf(1.0f,SanityMax()));
    const int hudRight=(trainingMode || (protocolRun.story && ProtocolShowGuide()) || (isMapOpen && !mapFullScreen))
                       ?winW*47/100-UIS(10):winW-UIS(12);
    const int left=UIS(20),fuseX=left+HudHeaderWidth(buf)+UIS(14);
    UiDrawFloatingText(left,hudY1,buf,sanity<30.f?UI_DANGER:UI_FIELD_DIM,HudScale());
    int hudY2 = hudY1 + hudTH + UIS(4);

    /* 2026-11-08：Minimal 档只留 4 项（LEVEL/GOLD/SANITY/THREAT）。
       保险丝进度从 Normal 起显示。 */
    if (effDetail >= 1 && !(protocolRun.flags&PROTOCOL_MISSIONS)) {
        const FloorObjective obj=CircuitObjective();
        if(obj.kind==FLOOR_OBJ_EXIT)snprintf(buf,sizeof buf,"%s",Tr("REACH EXIT","前往出口"));
        else if(obj.kind==FLOOR_OBJ_CIRCUIT)
            snprintf(buf,sizeof buf,Tr("CONNECT LINES %d/%d","接通回路 %d/%d"),obj.done,obj.total);
        else if(obj.done>=obj.total && obj.total>0)snprintf(buf,sizeof buf,"%s",Tr("ACTIVATE BREAKER","接通配电箱"));
        else snprintf(buf,sizeof buf,Tr("FIND FUSES %d/%d","搜集保险丝 %d/%d"),obj.done,obj.total);
        if(VerticalActive() && !air.phase){
            if(obj.kind==FLOOR_OBJ_EXIT)snprintf(buf,sizeof buf,Tr("EXIT  /  %dF","出口  /  %dF"),1+VHDeck((int)exitX,(int)exitY));
            else if(obj.kind==FLOOR_OBJ_CIRCUIT)
                snprintf(buf,sizeof buf,Tr("FEEDERS %d/3  /  1F-3F","接通回路 %d/3  /  1F-3F"),obj.done);
            else if(obj.done>=obj.total && obj.total>0)
                snprintf(buf,sizeof buf,Tr("BREAKER  /  %dF","配电箱  /  %dF"),1+VHDeck((int)breaker.x,(int)breaker.y));
            else snprintf(buf,sizeof buf,Tr("FUSES %d/%d  /  1F + 2F","保险丝 %d/%d  /  1F + 2F"),obj.done,obj.total);
        }
        if(CircuitIsolated() && !breakerOpen){
            if(CircuitMasterReady() && VerticalActive())
                snprintf(buf,sizeof buf,Tr("MAIN  /  %dF","总闸 / %dF"),VHDeck((int)breaker.x,(int)breaker.y)+1);
            else if(CircuitMasterReady())
                snprintf(buf,sizeof buf,"%s",Tr("CLOSE MAIN","前往总闸"));
            else snprintf(buf,sizeof buf,Tr("PRELOAD %d/3","分闸预压 %d/3"),obj.done);
        }
        /* Same colours/IDs as physical cables. Distinguish complete by fill as
           well as hue; never turn this into a waypoint or reveal map positions. */
        const int lines=obj.kind==FLOOR_OBJ_CIRCUIT && obj.independent ? 3 : 0;
        const int gap=UIS(5),unit=HudCaptionWidth("3",1)+2*gap;
        const int badges=lines?(unit+gap)*lines:0;
        int sx=fuseX,sy=hudY1;
        if(sx+HudHeaderWidth(buf)+badges>hudRight){sx=left;sy=hudY2;hudY2+=hudTH+UIS(4);}
        HudCaption caption=HudFitCaption(buf,hudRight-sx-badges,HudScale());
        HudPaintCaption(sx,sy+(hudTH-caption.height)/2,buf,caption,breakerOpen?UI_FIELD_ACCENT:UI_FIELD_INK);
        int bx=sx+caption.width+gap,bh=HudCaptionHeight(1)+gap;
        for(int i=0;i<lines;i++,bx+=unit+gap){
            const int by=sy+(hudTH-bh)/2,done=CircuitPanelDone(i);char mark[2]={(char)('1'+i),0};
            const unsigned ink=CircuitWireColor(i);
            if(done)BlendRectWin(bx,by,bx+unit,by+bh,ink,1);
            FrameRectWin(bx,by,bx+unit,by+bh,ink,1,1);
            UiDrawLiteralAtScale(bx+gap,by+(bh-HudCaptionHeight(1))/2,mark,done?0x121919u:ink,1);
        }
    }

    int eventHeight=DrawHudFloorEvent(hudY2,effDetail);
    if(effDetail>=1 && !mapFullScreen && !lockActive && !calibActive && hiddenIn<0){
        char order[160];
        if(FieldP4Caption(order,sizeof order,isMapOpen)){
            int scale=HudCaptionScale(),pad=UIS(6);
            HudCaption c=HudFitCaption(order,hudRight-left-2*pad,scale);
            HudPaintCaption(left+pad,hudY2+eventHeight,order,c,FieldP4Resolved()?0x8de6c7:0xf0c58b);
            eventHeight+=c.height+UIS(4);
        }
    }

    /* ===== v3.4 左上角新增两行（用户要求）=====
       ① 带入金币 —— 这局手上还有多少可花
       ② 强度加成 —— 携带额占历史最高的百分比，
                      直接对应银行结算的倍数（倍数 = 1 + 这个值）
       放在 FUSES 下面，和上面三行同一列。 */
    {

        int hudY3 = hudY2 + eventHeight;
        /* ===== v2.4.30 **新怪状态行（只保留能改变玩家决定的）** =====
           用户问「这行字有没有实用价值，没有就删掉」，判断标准定成一条：

             **这条状态出现时，玩家会因此做一件不同的事吗？**

               会  → 留
               不会 → 删

           按这条标准砍掉三条：

             SCAVENGER APPROACHING   删 —— 生成时已经有「有东西在靠近…」，
                                          而且它会自动找过来，知道了也做不了什么
             THE COLLECTOR IS NEAR   删 —— 同上，纯粹是「有个东西存在」的信息
             WARDEN PATROLLING       删 —— 巡逻状态不影响任何操作，纯噪音

           保留两条，因为它们分别对应一个**具体动作**：

             WARDEN BLOCKS EXIT      留 —— 出口被堵，要么等 25 秒，要么绕开
             清道夫不再拆箱，不显示拆箱提示。
        */
        {

            const char* st = NULL;
            unsigned int stc = 0x00D0D0D0u;

            if (WardenActive() && WardenBlocking()) {
                st = Tr("WARDEN BLOCKS EXIT", "守门人堵住了出口"); stc = 0x00FF6050u;
            }
            if (st) {
                int sw = HudWidth(st);
                HudText(winW - UIS(20) - sw, hudY3 + hudTH * 3 + UIS(10), st, stc);
            }
        }

        /* v7：丢钱滑条（按住 K 时展开） */
        {

            MoneyDropPreview drop = MoneyGetDropPreview();
            if (drop.percent) {
                char sb2[128];
                sprintf(sb2, Tr("DROP %d%%  =  %d GOLD   LEFT/RIGHT   RELEASE K",
                                "丢钱 %d%%  =  %d 金币   ←/→ 调整   松开 K 丢出"),
                        drop.percent, drop.amount);
                HudText(UIS(20), hudY3 + hudTH * 2 + UIS(10), sb2, UI_ACCENT);
            }
        }
        /* ==================================================================
         * 2026-11-08：**CARRY / TIER / BOOST 只在 Full 档显示**
         * ------------------------------------------------------------------
         * 这三项对新手没有任何决策价值：「CARRY 0  TIER 0  BOOST +0%」
         * 是纯噪音，而它们正好占了左上角两行。
         * 老玩家想要就开 Full —— 信息没删，只是默认不糊在脸上。
         * ================================================================ */
        if (effDetail >= 2) {
            snprintf(buf,sizeof buf,Tr("CARRY %d G","携带 %d 金"),carryGold);
            HudText(UIS(20),hudY3,buf,UI_ACCENT);
        }   /* end hudDetail >= 2 */
    }

    /* ===== v2.4.56 **扳手状态**（用户要求补 UI）=====
       扳手是「打断拾荒者 → 抢回赃款」的唯一手段，
       但界面上从来没告诉玩家「还剩几次 / 冷却多久」。
       放在 BOOST 下面一行，和左侧 HUD 同一列。 */
    {



        /* ===== v2.4.65 **等级 0 也要显示** =====
           扳手在等级 0 就已经能用（2 次/层），
           我原来写了 `if (lv > 0)` —— 于是默认状态下这一行**永远不显示**，
           用户看到的就是「没有次数、没有功能」。 */
        {
            char wb[64];
            unsigned int wc = 0x00A0A0A0u;

            if (CanityRules256Active() && Tact256LastWrenchFeedback() > 0.0f &&
                       Tact256LastWrenchAction() == WRENCH_ACT_PERFECT) {
                snprintf(wb, sizeof(wb), "%s", Tr("PERFECT COUNTER!", "精准反制！"));
                wc = 0x00F5C854u;
            } else if (wrenchCd > 0.0f) {
                snprintf(wb, sizeof(wb), Tr("WRENCH  %.1fs", "扳手  %.1f秒"), wrenchCd);
                wc = CanityRules256Active() ? 0x00889098u : 0x00806060u; /* 13.3: cool grey on cooldown */
            } else {
                snprintf(wb, sizeof(wb), "%s", Tr("WRENCH  READY", "扳手  就绪"));
                wc = CanityRules256Active() ? 0x00F2E8D5u : UI_FIELD_DIM; /* 13.3: warm white when ready */
            }
            /* ============================================================
             * v6 第 ㊼ 轮：**这一行压在别的东西上**
             * ============================================================
             * 用户实机截图：左上角出现一坨叠字
             *   「WE0NHCA2F2」= "WRENCH 2/2" 和另一行文字糊在一起
             *
             * 原因：这里用**绝对行号 7** 算 y
             *   UIS(18) + (TH+4)*7 + 4
             * 而 HUD 其余部分用的是 hudTH 的累加。
             * 窗口稍微一变，第 7 行就落到状态效果 / 提示文字上面。
             *
             * 现在改成**贴着底部的 LIGHT 条往上放** —— 那块区域永远是空的。
             * ============================================================ */
            {
                int x=UIS(20), y=winH-UIS(140);
                HudText(x,y,wb,wc);
                if (currentState==STATE_PLAYING && !calibActive) {
                    char skill[128],effect[112];
                    const CoopPlayerState *self=NULL;
#ifndef CANITY_WEB
                    if(CoopIsActive()){
                        int id=CoopWorld()->localView.localPlayerId;
                        if((unsigned)id<COOP_MAX_PLAYERS)self=&CoopWorld()->players[id];
                    }
#endif
                    float cd=self?self->abilityCd:protocolRun.cooldown;
                    const char *name=ProtocolAbilityName(self?self->role&3:protocolRun.role);
                    const char *key=VkName(g_bindings[ACT_DECOY]);
                    float remaining=self?self->abilityActiveT:ProtocolAbilityRemaining();
                    if (remaining>0) {
                        snprintf(skill,sizeof skill,Tr("%s  ACTIVE %.1fs","%s  生效 %.1f秒"),name,remaining);
                        if(!self)ProtocolAbilityEffect(effect,sizeof effect);else effect[0]=0;
                    } else if (cd>0) {
                        snprintf(skill,sizeof skill,Tr("%s  CD %.0fs","%s  冷却 %.0f秒"),name,ceilf(cd));
                        effect[0]=0;
                    } else {
                        snprintf(skill,sizeof skill,Tr("%s  %s","%s  %s"),key,name);
                        effect[0]=0;
                    }
                    x+=HudCaptionWidth(wb,HudScale())+UIS(13);
                    const int right=HudCaptionRight(),avail=winW*73/100;
                    const int width=(avail<right?avail:right)-x-UIS(6);
                    const unsigned color=remaining>0?UI_FIELD_ACCENT:cd>0?UI_FIELD_DIM:UI_FIELD_INK;
                    if(width>UIS(12)){
                        const HudCaption label=HudFitCaption(skill,width,HudScale());
                        HudPaintCaption(x,y+(HudCaptionHeight(HudScale())-label.height)/2,skill,label,color);
                        if(effect[0]){
                            const HudCaption caption=HudFitCaption(effect,width,HudCaptionScale());
                            HudPaintCaption(x,y-caption.height-UIS(4),effect,caption,color);
                        }
                    }
                }
            }
        }
    }

    DrawHudActiveWarnings(hudTH,eventHeight);
}

#include "ui_equip_carousel.inc"

static void DrawHudWorldHints(void) {
    /* ------------------------------------------------------------------ */
    /* 跳脸虫 QTE                                                        */
    /* ------------------------------------------------------------------ */
    /* ===== v2.4.91 **地上有钱袋 → 提示按 E 拾取** =====
       用户要求：「偷钱罐被打跑之后，地上掉金的时候要多添一行提示词，
       点 E 键拾取。」

       放在和"搜索"提示**同一个位置**（屏幕下方居中），
       所以玩家不需要学第二个位置；有搜索提示时让位给搜索。
       文字会呼吸（alpha 脉动），因为这是"现在就能做"的动作。 */
    {

        int bagAmt = MoneyBagNearestToPlayer();
        /* 2026-11-05：**拾取提示和藏身提示会画在同一行** ——
           实测截图里 "PRESS E - HIDE" 和 "PRESS E PICK UP 272 GOLD"
           叠成 "BRESE 272 HIDE"。
           藏身提示更紧急（关系到会不会被抓），所以它优先占这一行，
           钱袋提示让位。 */
        if (bagAmt > 0 && hoverKind == 0 && !(hideSpotNear >= 0 && hiddenIn < 0)) {
            char mb[80];
            sprintf(mb, Tr("PRESS %s  PICK UP  %d GOLD", "按 %s 拾取  %d 金币"),
                    VkName(g_bindings[ACT_INTERACT]), bagAmt);

            int tw2 = HudWidth(mb);
            int px3 = (winW - tw2) / 2;
            int py3 = winH - UIS(150);

            /* 呼吸：0.55 ~ 1.0 */
            float pulse = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)g_timeSec * 4.0f));

            /* 背板：让金色字在任何背景上都读得出来 */
            BlendRectWin(px3 - UIS(14), py3 - UIS(8),
                         px3 + tw2 + UIS(14), py3 + UIS(30),
                         0x00181008u, 0.72f);
            FrameRectWin(px3 - UIS(14), py3 - UIS(8),
                         px3 + tw2 + UIS(14), py3 + UIS(30),
                         0x00B08030u, 0.85f, 1);

            HudText(px3, py3, mb,
                        ((unsigned int)(0xC0 + (int)(0x3F * pulse)) << 16) |
                        ((unsigned int)(0x90 + (int)(0x40 * pulse)) << 8) |
                        0x20u);
        }
    }

    /* 词条横幅：只在进关后 5 秒出现。
       词条**名**已经常驻在 LEVEL 那一行右边了，所以这里只重复「说明」——
       玩家刚进关时需要知道这一层的规则具体是什么。 */
    if (levelBanner > 0.0f) {
        int y = UIS(204);   /* v2.6：左列固定带（状态效果之下） */
        if (levelMod >= 0) {
            HudText(UIS(20), y, modDesc[levelMod], 0x00C08050u);
        }
        HudText(UIS(20), y + HudHeight() + UIS(6), themeNames[(themeId >= 0 && themeId < THEME_COUNT) ? themeId : 0], 0x00B08040u);
    }

    /* v2.4.20：拾取提示**从这里移走** —— 见 DrawPickupToast()。
       原因：藏身遮罩是在 RenderFrame 末尾才画的，
       而 DrawHUD 早于它，所以躲进柜子时这条黄字会被 94% 黑遮罩盖掉
       （用户截图：「中间那条黄色的重要提示会丢失」）。
       现在它作为**最后一层**单独绘制，永远在最上面。 */

}

static void DrawHudSafeHints(void) {
    /* The historical anchor can land inside RUN/LIGHT at 720p backing. */
    const int anchor=UIS(424),lane=winH*62/100;
    const int hintY=anchor<lane?anchor:lane;
    /* v2.5：站在安全区里 → 屏幕下方给一行提示（用户要求的那行字） */
    /* 2026-11-16（用户：躲进藏身点时提示字幕被覆盖、且多数没价值）：
       藏身状态下这两条提示（顶部"空格：开始校准"、左侧"T：商店 / 空格：校准"）
       会被藏身遮罩和小游戏面板盖住 —— 而且玩家人在垃圾桶里也点不了商店。
       所以藏身时直接不画；出柜子再照常显示。 */
    if (hiddenIn >= 0) return;
    if (playerInSafe && currentState==STATE_PLAYING && PlayerInsidePoweredExitSafety()) {
        if(!PlayerAtExit()){
            char hint[72];snprintf(hint,sizeof hint,"%s",Tr("STEP INTO THE LIGHT","走进光柱"));
            const int x=UIS(20),y=hintY,px=UIS(6),py=UIS(3);
            const HudCaption caption=HudFitCaption(hint,HudCaptionRight()-x-px,HudCaptionScale());
            BlendRectWin(x-px,y-py,x+caption.width+px,y+caption.height+py,UI_BG_PANEL,.90f);
            HudPaintCaption(x,y,hint,caption,UI_ACCENT);
        }
        return;
    }
    if (playerInSafe && currentState == STATE_PLAYING) {
        const char* hint = NULL;
        unsigned int hcol = 0x00E8E060u;
        static char cool[96];
        if (calibActive) {
            hint = Tr("QWER: HIT NOTES", "QWER：跟随节律");
            hcol = 0x00FFFFFFu;
        } else if (calibCooldown > 0.0f && (sanity<SanityMax()*.8f || hideSpotNear>=0)) {
            sprintf(cool, "%s %.0fs", Tr("CALIB COOLING", "校准冷却"), calibCooldown);
            hint = cool;
            hcol = 0x00C08040u;
        } else if(sanity<SanityMax()*.8f || hideSpotNear>=0) {
            hint = Tr("FIND COVER TO CALIBRATE","在藏身点里校准");
        }
        /* v2.6：安全区里的操作提醒放到**左下角**（RUN 条下面）——
           原来挂在屏幕中间，直接压在校准条上。 */
        {
            /* ============================================================
             * 2026-11-05：**「站在门口却没进门」要明确告诉玩家**
             * ------------------------------------------------------------
             * 安全区半径 1.4 格，进口半径 1.05 格 —— 中间那一圈里
             * 屏幕上只有「T: 商店 空格: 校准」，玩家会以为自己已经到出口了。
             * 现在这一圈里直接写「走进光柱」。
             * ============================================================ */


            const char* shopHint = (breakerOpen && !PlayerAtExit())
                ? Tr("STEP INTO THE LIGHT", "走进光柱")
                : Tr("FIND COVER FOR SUPPLIES","进入藏身点后打开补给");
            int sx = UIS(20);
            int sy = hintY;
            int sw = HudWidth(shopHint);
            BlendRectWin(sx - UIS(6), sy - UIS(3), sx + sw + UIS(6),
                         sy + HudHeight() + UIS(3), 0x000A0E14, 0.90f);
            HudText(sx, sy, shopHint, UI_ACCENT);
        }

        if (hint) {
            /* v2.5：挪到屏幕**最顶端居中** —— 原来在 3/4 高处会和武器行、
               道具栏、建议提示叠在一起。顶上先铺一条暗底防残影。 */
            int tw3 = HudWidth(hint);
            /* v2.6：限宽 —— 右侧还有道具栏，长句会横着压过去 */
            int maxW = winW - UIS(180) * 2;
            if (maxW < UIS(200)) maxW = winW - UIS(80);
            if (tw3 > maxW) { hint = Tr("CALIBRATE IN COVER", "在藏身点校准"); tw3 = HudWidth(hint); }
            int hx = (winW - tw3) / 2;
            /* v2.6：固定在**校准条正上方**那一条带里 */
            int hy = UIS(146) - HudHeight() - UIS(8);   /* v2.9：贴着条顶往上排 */
            BlendRectWin(hx - UIS(10), hy - UIS(4), hx + tw3 + UIS(10),
                         hy + HudHeight() + UIS(4), 0x000A0E14, 0.94f);
            HudText(hx, hy, hint, hcol);
        }
    }

    /* v2.5：站在安全屋里时把「回智封顶」写出来，否则玩家会以为安全屋坏了 */
    /* v2.6：这段原来画在 winH-60-2*rowGap-TH（≈310），正好压在武器行上。
       现在合并进 SAFE ZONE 那一行（262），不再单独占一条带。 */

    /* v3.0：**能量条已删除** —— 武器取消后这一整套都没意义了 */

    /* ===== v3.3：**旧的「开局四行说明」整块删除** =====
       用户要求：「旧的局内引导完全删掉，因为我们已经有引导模式了」。
       现在有 Tutorial 模式里的分步引导（TUTORIAL n/11，见 DrawTutorialPanel），
       覆盖了同样的内容而且更细；两套并存只会互相干扰
       （之前就出现过旧框的字从新面板后面透出来）。
       原来这块负责：
         · 第 1 层前 25 秒显示 4 行操作说明
         · 底部「PRESS SPACE TO DISMISS」可提前关闭
       全部移除。tutorialOff 变量还在 game.c 里（按键处理会置 1），
       但已经没有绘制点了，不影响编译。 */

}

/* Match the label to the actual generated cover/anchor (a freestanding
   barrel or locker is not an in-wall alcove). */
static int Hud256MaterialAt(int x,int y){
    if(!protocolRun.story && (unsigned)x<MAP_WIDTH && (unsigned)y<MAP_HEIGHT){
        const CellMeta *m=&cellMeta[y][x];
        if((m->roomId||(m->flags&CELLFLAG_ROOMWALL))&&m->themeId<THEME_COUNT)return m->themeId;
    }
    return themeId;
}
static const char *Hud256ContainerName(int i){
    const Container *c=&containers[i];
    /* The required item identity takes priority over the themed shell. */
    if(c->content==1 && !c->searched && !c->mimicHost && !c->mimicShell)
        return Tr("FUSE CHEST","保险丝箱");
    int material=Hud256MaterialAt((int)c->x,(int)c->y);
    EnvContainerArchetype arch=Env256ContainerArchetypeFor(material,c->content,i);
    const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_CONTAINER,i);
    if(arch==CONT_ARCH_WALL_SAFE&&(!a||!a->recess))return Tr("SAFE","保险柜");
    return Env256ContainerArchetypeName(arch);
}
static const char *Hud256HideName(int i){
    if(AirBooth(i))return Tr("SERVICE BOOTH","隔压检修柜");
    const HideSpot *h=&hideSpots[i];int material=Hud256MaterialAt((int)h->x,(int)h->y);
    const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_HIDESPOT,i);
    EnvHideArchetype arch=Env256HideArchetypeFor(material,i);
    if((a&&a->recess)||arch==HIDE_ARCH_MED_BED||material==3)return Env256HideArchetypeName(arch);
    static const char *const en[]={"STORAGE CABINET","METAL LOCKER","IRON LOCKER","ISOLATION CABINET","COLD ROOM LOCKER","MAINTENANCE DRUM","ORGANIC HIDE POD"};
    static const char *const zh[]={"储物柜","金属储物柜","铁皮藏身柜","医疗隔离柜","冰库储物柜","维修藏身桶","生物藏身囊"};
    return (unsigned)material<7?Tr(en[material],zh[material]):Tr("HIDING SPOT","藏身点");
}
static const char *Hud256FurnitureName(int kind){
    static const char *const en[]={"STORAGE SHELF","CONTROL CONSOLE","CRATE STACK","DRIVE ASSEMBLY","ARCHIVE TERMINAL","POWER UNIT","MEDICAL DEVICE","SIGNAL DEVICE","MACHINE PARTS","ORGANIC SUPPLY DEVICE"};
    static const char *const zh[]={"储物货架","控制台","物资箱堆","驱动装置","档案终端","配电装置","医疗设备","信标装置","机械装置","生物补给装置"};
    return (unsigned)kind<10?Tr(en[kind],zh[kind]):Tr("ROOM DEVICE","房间装置");
}

static void DrawHudCoverAndThreat(void) {
    /* ===== v3.0 逃生向 HUD：藏身提示 + 被发现状态 =====
       怪已经打不死了，「它现在有没有在追我」是唯一需要盯的信息。 */
    {


        /* ① 藏身提示 */
        /* 2026-11-16（用户截图反馈）：藏身时这两行
           「按空格开始小游戏 (冷却 Ns)」「T - 打开商店」画在 winH-134，
           正好落在藏身遮罩的黑色区域里 —— 玩家完全看不见，属于无意义提示，删除。
           （藏身状态下按空格仍可开小游戏；安全屋界面里也有入口。） */
        if (hiddenIn < 0 && hideSpotNear >= 0 && hideSpotNear < HIDESPOT_MAX && currentState == STATE_PLAYING &&
            (hoverKind == 0 || (!hideSpots[hideSpotNear].broken && (hoverKind == 3 || hoverKind == 4)))) {
            /* ===== v2.4.21 **坏掉的藏身点要报修复金额** =====
               用户反馈：柜子坏了之后只提示 "NOT ENOUGH GOLD"，
               根本不知道要多少钱 —— 等于让玩家盲赌。
               现在靠近就直接把金额和你的持有量一起报出来：
                 PRESS E - REPAIR 450   (YOU HAVE 60)      ← 钱够：正常色
                 PRESS E - REPAIR 450   (SHORT 390)        ← 钱不够：红色
            */



            if (hideSpots[hideSpotNear].broken) {
                int repairPrice = 0;
                int repairMaxed = 0;
                if (CanityRules256Active()) {
                    repairPrice = Config256HideRepairPrice(hideRepairCount);
                    repairMaxed = (repairPrice < 0);
                } else {
                    float cost = HIDESPOT_REPAIR_BASE;
                    for (int rc = 0; rc < hideRepairCount; rc++) cost *= HIDESPOT_REPAIR_STEP;
                    if (cost > 99999.0f) cost = 99999.0f;
                    repairPrice = (int)(cost + 0.5f);
                    repairMaxed = (hideRepairCount >= HIDESPOT_REPAIR_MAX);
                }

                char rb[96];
                if (repairMaxed) {
                    snprintf(rb,sizeof(rb),"%s",Tr("BROKEN  -  TOO DAMAGED TO REPAIR",
                                   "柜子坏了  -  破得太狠，修不了"));
                    HudText(UIS(20), winH - UIS(214), rb, 0x00806060u);
                } else if (carryGold >= repairPrice) {
                    if(CanityRules256Active()) {
                        const WrenchEnvSpec *repair=Tact256EnvSpec(ENV_WRENCH_REPAIR_COVER);
                        if(Tact256EnvActive() && Tact256EnvCurrentKind()==ENV_WRENCH_REPAIR_COVER)
                            snprintf(rb,sizeof rb,Tr("REPAIRING %d%%","修理中 %d%%"),(int)(100*Tact256EnvProgress()));
                        else snprintf(rb,sizeof rb,Tr("HOLD %s / REPAIR %d / %.1fs / NOISE %.0f","按住 %s 修理 / %d 金币 / %.1f秒 / 噪声 %.0f"),
                            VkName(g_bindings[ACT_INTERACT]),repairPrice,(double)(repair->duration*(Sys256EndlessHasAnomaly(END_ANOM_RUST_FACILITY)?1.25f:1.f)),(double)repair->noise);
                    } else snprintf(rb,sizeof rb,Tr("PRESS %s - REPAIR %d (YOU HAVE %d)","按 %s 修理 %d 金币（你有 %d）"),
                             VkName(g_bindings[ACT_INTERACT]), repairPrice, carryGold);
                    HudText(UIS(20), winH - UIS(214), rb, 0x0060FF90u);
                } else {
                    sprintf(rb, Tr("REPAIR COST  %d   (SHORT %d)",
                                   "修复需要  %d 金币   （还差 %d）"),
                            repairPrice, repairPrice - carryGold);
                    HudText(UIS(20), winH - UIS(214), rb, 0x00FF6050u);
                }
            } else {
                /* 2026-11-05：**单独占一行**。
                   原来和「拾取金币」提示同在 winH-150 —— 实测叠成
                   "BRESE 272 HIDE"。靠条件让位不可靠（钱袋判定和藏身
                   判定不是同一帧状态），所以直接给它们各自的行。
                   底→上：150 钱袋 / 182 长按搜索 / 214 藏身-修理。 */
                char label[128];
                if(CanityRules256Active())snprintf(label,sizeof label,Tr("PRESS %s - HIDE IN %s","按 %s 藏入：%s"),
                    VkName(g_bindings[ACT_INTERACT]),Hud256HideName(hideSpotNear));
                else snprintf(label,sizeof label,Tr("PRESS %s - HIDE","按 %s 躲进去"),VkName(g_bindings[ACT_INTERACT]));
                HudText(UIS(20), winH - UIS(214),
                            g_bindings[ACT_INTERACT] ? label : Tr("HIDE KEY UNBOUND","躲藏键未绑定"), 0x0090D0F0u);
            }
        }

        /* ② 敌人状态（三态雷达）—— 怪不可杀后这是唯一的威胁指标 */
        
            /* Encounter narration removed: threat is communicated by sound and the world. */


    /* ==================================================================
     * 2026-11-08（第 1 轮）：**扳手命中标记**
     * ------------------------------------------------------------------
     * 玩家原话：「扳手没啥效果，打不到」。命中确实有击退，但屏幕上
     * 没有任何确认 —— 分不清"打空了"和"打中了但怪没退"。
     * 这里在准星四周画四道短线，命中后 0.22 秒内淡出。
     * ================================================================== */
    /* 第 3 轮：**挥空**也要有反馈 —— 命中用亮色，挥空用暗色。
       原来打空时屏幕不动，玩家分不清"挥了没打中"和"没挥出去"。 */
    if (wrenchHitFlashT > 0.0f || wrenchSwingFxT > 0.0f) {

        int isHit = (wrenchHitFlashT > 0.0f);
        int cx3 = winW / 2, cy3 = winH / 2;
        int len = UIS(14), gap = UIS(6);
        float a = isHit ? fminf(1.f,wrenchHitFlashT / 0.22f)
                        : (wrenchSwingFxT / (0.14f * 1.6f));
        if (a > 1.0f) a = 1.0f;
        if (a < 0.0f) a = 0.0f;
        /* 命中 = 亮橙黄；挥空 = 灰蓝（明显不同，不糊弄得过去） */
        unsigned int mc = isHit ? UI_ACCENT : 0x00708090u;
        /* This small HUD marker writes directly to the current UI pixel buffer. */
        {
            int pts[8][2];
            int k;
            pts[0][0] = cx3 - gap;              pts[0][1] = cy3;
            pts[1][0] = cx3 - gap - (int)(len * a); pts[1][1] = cy3;
            pts[2][0] = cx3 + gap;              pts[2][1] = cy3;
            pts[3][0] = cx3 + gap + (int)(len * a); pts[3][1] = cy3;
            pts[4][0] = cx3;                    pts[4][1] = cy3 - gap;
            pts[5][0] = cx3;                    pts[5][1] = cy3 - gap - (int)(len * a);
            pts[6][0] = cx3;                    pts[6][1] = cy3 + gap;
            pts[7][0] = cx3;                    pts[7][1] = cy3 + gap + (int)(len * a);
            for (k = 0; k < 8; k++) {
                int px = pts[k][0], py = pts[k][1];
                if (px < 0 || py < 0 || px >= renderW || py >= renderH) continue;
                pixels[(size_t)py * renderW + px] = mc;
            }
        }
    }

    /* ==================================================================
     * 2026-11-08（第 4 轮）：**躲在柜子里时的反馈**
     * ------------------------------------------------------------------
     * 玩家原话：「要怎么躲」。躲进去之后如果什么都没有，玩家无法判断
     * 是躲对了还是游戏卡了 —— 所以给两句话：
     *   附近有东西（<8 格）→ 「它在外面找你」
     *   确实安静（>12 格） → 「外面安静了」
     * 中间模糊区不显示，免得误导。
     * ================================================================ */
    /* 2026-11-16（用户截图反馈）：藏身时的「它在外面找你 / 它在附近 / 外面安静了」
       这一行画在 winH-112，正好落在藏身遮罩的黑区里 —— 玩家根本看不见，
       属于"被覆盖的无意义提示"，按要求直接删掉。 */
    if (hiddenIn >= 0) {
        /* 藏身时不再绘制任何会被遮罩吃掉的提示文字 */
    }

    /* 主题房间字幕同样会被藏身遮罩吃掉，藏身时不画 */
    /* Room identity and effects are composed by UiDrawRoomHint after the HUD. */
        
    }

}

static void DrawFloatMeter(int x,int y,int w,int h,float fraction,unsigned ink) {
    int n=(int)(w*fminf(1.f,fmaxf(0.f,fraction)));
    BlendRectWin(x,y,x+w,y+h,0x100d10u,.46f);
    if(n>0)BlendRectWin(x,y,x+n,y+h,ink,.78f);
}

static void DrawHudLightBar(const HudBarLayout* layout) {
    const int barW = layout->barW;
    const int barH = layout->barH;
    const int labelX = layout->labelX;
    const int barX = layout->barX;
    const int y1 = layout->y1;
    const char *light=Tr("LIGHT","手电");
    UiDrawFloatingText(labelX,y1-UIS(3),light,UI_FIELD_DIM,HudScale());
    const unsigned lightInk=battery<=0.f?UI_DANGER:flashlightOn?UI_GOLD:UI_WARN;
    DrawFloatMeter(barX,y1+(HudHeight()-barH)/2,barW,barH,battery/(float)BatteryMax(),lightInk);
    /* v3.0：**区分「没电」和「自己关了」** ——
       玩家实测：「LIGHT OFF 时电池条还有四五成，我分不清是没电还是我自己关了」。
       三态：DEAD（没电，暗红）/ OFF（关闭，暗黄）/ ON（开启，亮黄绿）。 */
    {
        const char* ls;
        unsigned int lc;
        if (battery <= 0.0f)      { ls = Tr("DEAD", "没电"); lc = 0x00FF4030u; }
        else if (!flashlightOn)   { ls = Tr("OFF",  "关闭"); lc = 0x00C09040u; }
        else                      { ls = Tr("ON",   "开启"); lc = 0x00E8E060u; }
        UiDrawFloatingText(barX+barW+UIS(8),y1-UIS(3),ls,lc,HudScale());
    }

    /* v2.4：看图要花电 —— 开着图就在手电旁边挂一个持续的耗电提示，
       否则玩家只会觉得"电量掉得莫名其妙"。 */
    /* v3.0：**删掉这条重复提示** ——
       小地图自己的标题栏已经写着「MAP -10/S  HOLD TAB  M: FULL」，
       这里再挂一条既重复，又正好压在小地图上（用户截图确认）。 */

}

static void DrawHudPerception(void) {
    /* ===== v3.0 改造树感知系：预知 + 心眼 ===== */
    {



        if (currentState == STATE_PLAYING) {
            /* ① 预知：怪物进 8 格 → 屏幕边缘泛红（不需要看见它） */
            /* v6 每日限制：怪物不上小地图 —— 预知/心眼一起失效 */
            { 
              if (DailyForbidMonsterMap()) goto skip_monster_hints; }
            if (SkillPremonition() && Hunter0()->active) {
                float dx = Hunter0()->x - posX, dy = Hunter0()->y - posY;
                float d2 = dx * dx + dy * dy;
                if (d2 < 64.0f) {
                    /* 越近越红：边缘一圈渐变 */
                    float k = 1.0f - d2 / 64.0f;
                    if (k > 1.0f) k = 1.0f;
                    int band = UIS(10);   /* v3.0：40 → 10，原来每帧 160 次半透明叠加，画面抽搐 */
                    for (int i = 0; i < band; i++) {
                        float a = 0.55f * k * (1.0f - (float)i / (float)band);
                        BlendRectWin(0, i, winW, i + 1, 0x00FF0000u, a);
                        BlendRectWin(0, winH - 1 - i, winW, winH - i, 0x00FF0000u, a);
                        BlendRectWin(i, 0, i + 1, winH, 0x00FF0000u, a);
                        BlendRectWin(winW - 1 - i, 0, winW - i, winH, 0x00FF0000u, a);
                    }
                }
            }
            skip_monster_hints:
            /* ② 心眼：藏身时显示怪物距离 */
            if (SkillInnerEye() && hiddenIn >= 0 && Hunter0()->active) {
                float dx = Hunter0()->x - posX, dy = Hunter0()->y - posY;
                float dm = sqrtf(dx * dx + dy * dy);
                char ibuf[64];
                /* v3.0：挪到**顶部固定带**并加底色 ——
                   原来画在 winH/2+100，被场景/其他覆盖层吃掉，
                   验证报告实测像素差 0/2048（完全没画出来）。 */
                float front=dx*dirX+dy*dirY,lateral=dx*(-dirY)+dy*dirX;
                const char *bearing=fabsf(front)>=fabsf(lateral)?
                    (front>=0?Tr("AHEAD","前方"):Tr("BEHIND","后方")):
                    (lateral>=0?Tr("RIGHT","右侧"):Tr("LEFT","左侧"));
                snprintf(ibuf,sizeof ibuf,Tr("%s / %.1f CELLS","%s / %.1f 格"),bearing,(double)dm);
                {
                    int tw4 = HudWidth(ibuf);
                    int tx4 = (winW - tw4) / 2;
                    int ty4 = UIS(112);
                    BlendRectWin(tx4 - UIS(10), ty4 - UIS(6),
                                 tx4 + tw4 + UIS(10), ty4 + HudHeight() + UIS(6),
                                 0x00081018u, 0.88f);
                    HudText(tx4, ty4, ibuf, 0x0090D0F0u);
                }
            }
        }
    }

    /* v3.0：**噪音环** —— 扔瓶子/敲墙后显示声音强度，2.2 秒衰减 */
    {

        if (noiseDisplay > 0.01f && currentState == STATE_PLAYING) {
            int nr = UIS(26);   /* v3.0：固定半径，只让亮度随强度变 —— 原来半径也变，四角乱跳 */
            int ncx = winW / 2, ncy = winH / 2;
            unsigned int nc = (noiseDisplay > 0.7f) ? UI_DANGER
                            : (noiseDisplay > 0.4f) ? UI_WARN : UI_INFO;
            /* 四个弧段（简单画法：四角的小方框，避免画圆的开销） */
            for (int a = 0; a < 4; a++) {
                int ax = ncx + ((a & 1) ? nr : -nr) - UIS(3);
                int ay = ncy + ((a & 2) ? nr : -nr) - UIS(3);
                BlendRectWin(ax, ay, ax + UIS(6), ay + UIS(6), nc, 0.85f * noiseDisplay);
            }
        }
    }

}

static void DrawHudDamageHints(const HudBarLayout* layout) {
    const int barW = layout->barW;
    const int barH = layout->barH;
    const int labelX = layout->labelX;
    const int barX = layout->barX;
    const int rowGap = layout->rowGap;
    const int y1 = layout->y1;
    const int y2 = layout->y2;
    (void)barW; (void)barH; (void)labelX; (void)barX;
    (void)rowGap; (void)y1; (void)y2;
    UiDrawFloatingText(labelX,y2-UIS(3),Tr("RUN","冲刺"),UI_FIELD_DIM,HudScale());
    DrawFloatMeter(barX,y2+(HudHeight()-barH)/2,barW,barH,stamina/StaminaMax(),
                   stamina<25.f?UI_WARN:UI_FIELD_ACCENT);
    /* v3.0：**武器行已删除** */

    /* v1.15：命中伤害数字（屏幕中央偏下，向上浮 + 淡出） */
    if (0 && lastHitTimer > 0.0f && lastHitDamage > 0) {
        char dbuf[32];
        sprintf(dbuf, "-%d", lastHitDamage);
        float a = lastHitTimer / 0.7f;
        if (a > 1.0f) a = 1.0f;
        int rise = (int)((1.0f - a) * UIS(26));
        int tw2 = HudWidth(dbuf);
        int dx2 = winW / 2 - tw2 / 2 + UIS(60);
        int dy2 = winH / 2 + UIS(40) - rise;
        unsigned int dc = lastHitBackstab ? 0x00FFE060u : 0x00F0F0F0u;
        int rr = (int)(((dc >> 16) & 0xFF) * a);
        int gg = (int)(((dc >> 8) & 0xFF) * a);
        int bb = (int)((dc & 0xFF) * a);
        HudText(dx2, dy2, dbuf, (unsigned int)((rr << 16) | (gg << 8) | bb));
        if (lastHitBackstab) {
            /* v3.0：SNEAK! 已删 —— 怪不可杀，偷袭没有意义 */
        }
    }

    /* v2.6：训练场右侧的「SPECIMEN DMG」绿色面板**已停用**（用户要求）——
       现在命中时屏幕上会直接跳伤害数字，这块面板重复且挡视线。
       代码保留，需要时把 #if 0 改成 #if 1 就能恢复。 */
#if 0
    /* v1.20：训练场右侧伤害面板（布局按文字高度算，杜绝重叠） */
    if (trainingMode) {
        int th = HudHeight();
        int pad = UIS(10);
        int pw = UIS(210);
        int ph = pad + th * 5 + UIS(28) + pad;     /* 标题 + 4 行 + 柱状图 + 上下留白 */
        int px2 = winW - pw - UIS(20);
        int py2 = winH / 2 - ph / 2;

        BlendRectWin(px2, py2, px2 + pw, py2 + ph, 0x00000810u, 0.92f);
        FrameRectWin(px2, py2, px2 + pw, py2 + ph, 0x0040C080u, 0.9f, UIS(2));

        char tb[48];
        int ty = py2 + pad;
        HudText(px2 + pad, ty, Tr("SPECIMEN DMG", "训练场伤害"), 0x0060FFB0u);
        ty += th;

        sprintf(tb, "TOTAL %d", trainingTotal);
        HudText(px2 + pad, ty, tb, 0x00FFFFFFu);
        ty += th;

        sprintf(tb, "LAST  %d", trainingLast);
        HudText(px2 + pad, ty, tb, 0x00FFE060u);
        ty += th;

        sprintf(tb, "HITS  %d", trainingCount);
        HudText(px2 + pad, ty, tb, 0x0090A0A0u);
        ty += th;

        sprintf(tb, "DPS   %d", trainingDps);
        HudText(px2 + pad, ty, tb, 0x0080D0FFu);
        ty += th + UIS(8);

        /* 柱状图：在 DPS 下方留出完整一块 */
        int barsH = UIS(20);
        int by = ty + barsH;
        for (int i = 0; i < 6; i++) {
            int h2 = trainingHist[i] * UIS(3);
            if (h2 > barsH) h2 = barsH;
            if (h2 <= 0) continue;
            BlendRectWin(px2 + pad + i * UIS(13), by - h2,
                         px2 + pad + i * UIS(13) + UIS(9), by, 0x0060FFB0u, 0.85f);
        }
    }
#endif
}

#include "action_hints.inc"

/* Five positions on a selector dial, with a separate numbered pickup rail.
   All hit choices come from the same category table as keyboard input. */
static void FieldFittedLabel(int x,int y,int width,int height,const char *label,unsigned ink,int centered){
    char buf[256];
    snprintf(buf,sizeof buf,"%s",label);
    int scale=HudCaptionScale();
    while(scale>1 && HudCaptionHeight(scale)>height)scale--;
    HudCaption c=HudFitCaption(buf,width,scale);
    if(c.height<=height)HudPaintCaption(x+(centered?(width-c.width)/2:0),y+(height-c.height)/2,buf,c,ink);
}
static void DrawFieldSelector(void){
    static const char *en[]={"LURE","RECON","CONTROL","COUNTER","ESCAPE"};
    static const char *zh[]={"诱导","侦察","控场","反制","逃生"};
    const int cat=Tact256WheelCategory(),n=Tact256WheelRowCount(cat);
    int h=UIS(286);
    if(h>winH*3/4)h=winH*3/4;
    if(h>winW*5/11)h=winW*5/11;
    if(h<60)return;
    int w=h*2,x=(winW-w)/2,y=(winH-h)/2,p=h/22,cx=x+h/2,cy=y+h/2;
    const unsigned brass=0xe2b775,ivory=0xeee5d0,dim=0x99978b;
    BlendRectWin(x-2,y-2,x+w+2,y+h+2,0x050605,.96f);
    FrameRectWin(x,y,x+w,y+h,0x82725b,.9f,1);
    BlendRectWin(x+h,y+p,x+h+1,y+h-p,0x796c56,.8f);
    for(int j=0;j<60;j++){
        float a=.104719755f*j;
        int u=cx+(int)(sinf(a)*h*.348f),v=cy-(int)(cosf(a)*h*.348f);
        int d=j%3?1:1+h/150;
        BlendRectWin(u,v,u+d,v+d,j%3?0x544e43:brass,.85f);
    }
    for(int j=0;j<WHEEL_CAT_COUNT;j++){
        float a=1.25663706f*j;
        int u=cx+(int)(sinf(a)*h*.348f),v=cy-(int)(cosf(a)*h*.348f);
        int active=j==cat,id=Tact256WheelItemAt(j,0),size=active?h/6:h/8;
        int live=0;
        for(int k=0;k<Tact256WheelItemCount(j);k++){
            int t=Tact256WheelItemAt(j,k);
            if(InventoryCount(t)>0){id=t;live=1;if(t==throwSelected)break;}
        }
        int r=size/2+p/3;
        BlendRectWin(u-r,v-r,u+r,v+r,active?0x463824:0x191a18,1);
        FrameRectWin(u-r,v-r,u+r,v+r,active?brass:0x615c4e,1,active?2:1);
        EquipStamp(id,u-size/2,v-size/2,size,active&&live);
        if(!live)BlendRectWin(u-r+2,v-r+2,u+r-2,v+r-2,0x090a09,.57f);
    }
    FieldFittedLabel(cx-h/5,cy-p*2,h*2/5,p*2,Tr(en[cat],zh[cat]),brass,1);
    char time[48];
    int slow=Tact256WheelTimeScale(difficulty)<1;
    if(slow)snprintf(time,sizeof time,"%.1f s",(double)Tact256WheelSlowLeft());
    else snprintf(time,sizeof time,"%s",Tr("LIVE","实时"));
    FieldFittedLabel(cx-h/5,cy,h*2/5,p*2,time,slow?ivory:0xd28567,1);
    int base=x+h+p,rw=h-2*p,rh=h/7;
    FieldFittedLabel(base,y+p/2,rw,rh*3/4,Tr("1-5  /  EQUIP","1-5  /  选用工具"),brass,0);
    for(int k=0;k<n;k++){
        int pair=Tact256WheelCell(cat,k,1)>=0, width=pair?rw/2:rw;
        int top=y+rh+k*rh;
        for(int side=0;side<=pair;side++){
            int id=Tact256WheelCell(cat,k,side),qty=InventoryCount(id),sx=base+side*width;
            int selected=qty>0 && id==Tact256WheelPending(),size=rh*2/3;
            BlendRectWin(sx,top,sx+width-1,top+rh-2,selected?0x493a21:0x171916,1);
            if(selected)FrameRectWin(sx,top,sx+width-1,top+rh-2,brass,1,1);
            EquipStamp(id,sx+2,top+rh/8,size,qty>0);
            char name[96],amount[64];snprintf(name,sizeof name,"%s",InventoryName(id));
            if(id==6 && PhaseBeaconRegionBlocked())snprintf(amount,sizeof amount,"%s  x%d",Tr("HEART: BLOCKED","心室禁用"),qty);
            else snprintf(amount,sizeof amount,"%d   x%d",k+1,qty);
            FieldFittedLabel(sx+size+3,top,width-size-4,rh/2,name,qty?ivory:dim,0);
            FieldFittedLabel(sx+size+3,top+rh/2,width-size-4,rh/2,amount,qty?brass:dim,0);
        }
    }
    char action[100];snprintf(action,sizeof action,"%s %s",VkName(g_bindings[ACT_WHEEL]),
        wheelToggleMode?Tr("CONFIRM","确认"):Tr("RELEASE TO EQUIP","松开选用"));
    FieldFittedLabel(base,y+h-rh,rw,rh,action,dim,0);
    int mx,my;TacticalWheelCursor(&mx,&my);int d=UIS(3);
    FrameRectWin(mx-d,my-d,mx+d+1,my+d+1,ivory,1,1);
}

#include "flat_cabin.inc"
#ifdef CANITY_WEB
static void WebRelayGuide(void){
    float x,y;
    if(CircuitObjective().independent || !CircuitGuide(&x,&y) || hiddenIn>=0 || isMapOpen)return;
    float dx=x-posX,dy=y-posY;
    float a=atan2f(dy*dirX-dx*dirY,dx*dirX+dy*dirY);
    char line[80];
    snprintf(line,sizeof line,"%s  %02d   %s   %.1fm",Tr("GRID","回路"),grid257.done+1,
        fabsf(a)<.12f?"|":a<0?"<<<":">>>",hypotf(dx,dy));
    FieldFittedLabel(winW/4,winH/6,winW/2,UIS(32),line,0xffc174,1);
}
#endif
/* Keep meter guidance above the reticle. Skill text retains its own
   bottom-left lane, even on a small browser framebuffer. */
static void DrawWristGuidance(void){
    if(currentState!=STATE_PLAYING || WristLift257()<=.1f || air.phase || lockActive ||
       calibActive || exitChoiceOpen || (isMapOpen && mapFullScreen) || Tact256WheelOpen())return;
    int h=UIS(27);
    int glyph=(FONT_H*winH+renderH-1)/renderH;
    if(h<glyph+4)h=glyph+4;
    int width=winW*48/100,left=(winW-width)/2,top=winH*39/100-2*h;
    if(top<0)top=0;
    char title[128],detail[128];
    snprintf(title,sizeof title,"%s",WristMode257());
    snprintf(detail,sizeof detail,"%s x2   /   %s",VkName(g_bindings[ACT_WRIST]),Tr("AUTO","自动"));
    if(WristTracingCircuit() && VHWristGoal()<0){
        if(CircuitMasterReady())snprintf(detail,sizeof detail,"%s",Tr("CHECK ROUTE","查看路线"));
        else snprintf(detail,sizeof detail,Tr("FOLLOW CABLE ARROWS  %d/3","沿电缆箭头找分闸  %d/3"),grid257.done);
    }
    if(VerticalActive() && VHWristGoal()>=0){
        int delta=VHWristDelta();
        if(VHLine()>=0 && !CircuitMasterReady())
            snprintf(title,sizeof title,Tr("LINE %d   /   %d of %d","回路 %d   /   已接通 %d/%d"),VHLine()+1,grid257.done,grid257.count);
        size_t used=strlen(title);
        const char *floorDir=delta>0?Tr("UP","上层"):delta<0?Tr("DOWN","下层"):Tr("SAME","同层");
        snprintf(title+used,sizeof title-used,"  /  %s %dF",floorDir,VHWristGoal()+1);
        snprintf(detail,sizeof detail,Tr("%d m   /   %s x2  AUTO","%d 米   /   %s 双击自动"),VHWristSteps(),VkName(g_bindings[ACT_WRIST]));
    }
    BlendRectWin(left,top,left+width,top+2*h,0x0b1719,.88f);
    FieldFittedLabel(left,top,width,h,title,0xe0ce9a,1);
    FieldFittedLabel(left,top+h,width,h,detail,0x8de6c7,1);
}
/* Cabin is the special case where backlit metal and emissive surfaces lie
   immediately behind labels. Center a compact dark plate around measured
   glyph bounds, leaving the scene and neighbouring rows unobstructed. */
static void CabinFittedLabel(int x,int y,int width,int height,const char *label,unsigned ink,int centered){
    char buf[256];snprintf(buf,sizeof buf,"%s",label);
    int scale=HudCaptionScale();while(scale>1 && HudCaptionHeight(scale)>height)scale--;
    HudCaption c=HudFitCaption(buf,width-UIS(8),scale);
    if(c.width<=0 || c.height>height)return;
    int tx=x+UIS(4)+(centered?(width-UIS(8)-c.width)/2:0),ty=y+(height-c.height)/2;
    BlendRectWin(tx-UIS(4),y,tx+c.width+UIS(4),y+height,0x0C1214,.96f);
    HudPaintCaption(tx,ty,buf,c,ink);
}
static void DrawCabinHud(void){
    char line[256];
    UiWalletAt(winW-UIS(16),UIS(12),HudScale(),WalletRun(),0);
    int h=UIS(32),w=winW/4,x=winW-w-UIS(14),y=winH/3;
    if(h>winH/24)h=winH/24;
    if(AirCombatActive()){
        int count=0,stunned=0;float wake=6.f;
        for(int i=0;i<AirP6ThreatSlots();i++){
            count+=AirFollowerAt(i,NULL,NULL);
            if(AirFollowerStunned(i)){stunned++;wake=fminf(wake,AirStunRemaining(i));}
        }
        if(count){
            unsigned tint=stunned==count?0x8acde5:0xff9771;
            snprintf(line,sizeof line,Tr("Pursuers %d  /  Stunned %d  /  Sanity %.0f","追兵 %d  /  硬直 %d  /  理智 %.0f"),count,stunned,sanity);
            if(stunned){
                if(wake<=1.5f || count>stunned)tint=UI_WARN;
                snprintf(line,sizeof line,Tr("Active %d/%d  Wake %.1fs  Sanity %.0f","活动 %d/%d  苏醒 %.1f秒  理智 %.0f"),count-stunned,count,ceilf(wake*10)*.1f,sanity);
            }
            CabinFittedLabel(UIS(12),0,winW/2,h,line,tint,0);
            int left=UIS(12),width=winW/4;
            DrawFloatMeter(left,h,width,h/6,stamina/StaminaMax(),stamina<25?UI_WARN:UI_FIELD_ACCENT);
            const char *key=VkName(g_bindings[ACT_CANCEL_CHARGE]);
            if(DailyForbidWrench())snprintf(line,sizeof line,"%s",Tr("Wrench disabled today","今日禁用扳手"));
            else if(wrenchHitFlashT>0)snprintf(line,sizeof line,"%s",Tr("Repelled","击退成功"));
            else if(wrenchCd>0)snprintf(line,sizeof line,Tr("Wrench  %.1fs","扳手  %.1f秒"),wrenchCd);
            else if(wrenchCharge>0)snprintf(line,sizeof line,Tr("[%s] Charge  %.0f%%","[%s] 蓄力  %.0f%%"),key,100*wrenchCharge);
            else snprintf(line,sizeof line,Tr("[%s] Tap to push / Hold for stun","[%s] 轻击推开 / 蓄力重击"),key);
            CabinFittedLabel(left,h+h/5,width,h,line,0xffdfad,0);
        }
    }
    if(air.phase>=AIR_READY && !(AirP6External() && air.phase==AIR_READY) && dirX>.62f && CounterRow()<0){
        AirForecast(line,sizeof line);
        if(AirArriving() && levelMod>=0 && levelMod<MOD_COUNT)
            snprintf(line+strlen(line),sizeof line-strlen(line),"   /   %s",Transl(modNames[levelMod]));
        CabinFittedLabel(0,2*h+h/4,winW,h,line,0x87d8c3,1);
    }
    /* Net deposit and hold meter live on the lock, not on a second HUD. */
    if(AirP6External() && air.phase==AIR_READY && (sanity<SanityMax() || battery<BatteryMax())){
        snprintf(line,sizeof line,Tr("Auto +10/s   Sanity %.0f/%d   Battery %.0f/%d","自动恢复 +10/秒   理智 %.0f/%d   电量 %.0f/%d"),
                 (double)sanity,(int)SanityMax(),(double)battery,(int)BatteryMax());
        CabinFittedLabel(0,winH-3*h,winW,h,line,0x8de6c7,1);
    }
    if(CounterMenu() && !AirP6External()){
        int left=winW*54/100,pad=UIS(9);
        w=winW-left- UIS(14);x=left;
        int row=UiRoleHeight(UI_FONT_BODY)+UIS(14);
        UiFieldPlate(x,y,x+w,y+row*6+pad,1);
        UiRoleText(x+pad,y+pad,Tr("STATION SERVICES","中转站服务"),UI_FIELD_INK,UI_FONT_HEADING);
        for(int i=0;i<5;i++){
            CounterText(i,line,sizeof line);
            int top=y+row*(i+1);
            if(i==CounterRow())BlendRectWin(x+4,top,x+w-4,top+row,0x785430,.56f);
            if(UiRoleWidth(line,UI_FONT_BODY)<=w-2*pad)
                UiRoleText(x+pad,top+(row-UiRoleHeight(UI_FONT_BODY))/2,line,i==CounterRow()?0xF2E8D2:0xB7D4C9,UI_FONT_BODY);
            else UiFitReadingBlock((RECT){x+pad,top,x+w-pad,top+row},line,UI_FIELD_INK);
        }
    }
    if(CounterRow()==5)snprintf(line,sizeof line,Tr("Bank %dG","银行 %dG"),WalletBank());
    else if(ShopStationActive() && CounterMenu())snprintf(line,sizeof line,Tr("[%s] Counter   %s","[%s] 柜台详情   %s"),
        VkName(g_bindings[ACT_UPGRADE]),shopRefreshUsed?Tr("Refresh used","已刷新"):Tr("F5 Refresh","F5 刷新"));
    else if(air.phase==AIR_READY && g_bindings[ACT_UPGRADE] && !FieldP4Receipt(line,sizeof line))
        snprintf(line,sizeof line,Tr("[%s] Supplies","[%s] 补给柜"),VkName(g_bindings[ACT_UPGRADE]));
    else if(air.phase!=AIR_READY||!FieldP4Receipt(line,sizeof line))
        snprintf(line,sizeof line,Tr("Sector %02d    %dG","区域 %02d    %dG"),currentLevel,WalletRun());
    CabinFittedLabel(0,h,winW,h,line,0xffdfad,1);
    AirLabel(line,sizeof line);
    if(AirLocker7()){
#ifdef CANITY_WEB
        for(int slat=0;slat<9;slat++)BlendRectWin(0,winH*slat/9,winW,winH*(slat*10+7)/90,0x080b10,.95f);
#endif
    }
    if(line[0])CabinFittedLabel(0,winH-2*h,winW,h,line,0xffdfad,1);
    if(AirSealingLive()){
        snprintf(line,sizeof line,Tr("WEST CLOSING   /   %d INSIDE","西门关闭中  /  舱内追兵 %d"),AirThreatCount());
        CabinFittedLabel(0,h*2,winW,h,line,0xffae67,1);
    }
    if(air.phase==AIR_SEAL || (air.phase==AIR_PRESSURE && air.time<1.2f)){
        snprintf(line,sizeof line,Tr("Pressure %d%%","均压 %d%%"),(int)(100*AirPressure()));
        CabinFittedLabel(0,winH-3*h,winW,h,line,0x7fddcf,1);
    }
}
static void DrawChargeArc(void){
    if(wrenchCharge<=0 || Tact256WheelOpen() || calibActive || exitChoiceOpen)return;
    int full=wrenchCharge>=1.f,r=UIS(18),d=UIS(full?4:3);
    if(d<2)d=2;
    for(int i=0;i<24;i++){
        float angle=2.36f+i*(4.704f/23.f);
        int x=winW/2+(int)(r*cosf(angle))-d/2,y=winH/2+(int)(r*sinf(angle))-d/2;
        int lit=i<wrenchCharge*24.f;
        BlendRectWin(x-1,y-1,x+d+1,y+d+1,0x0c1215,.6f);
        BlendRectWin(x,y,x+d,y+d,full?0xffec9a:lit?0x91e9d4:0x566664,lit?1.f:.55f);
    }
}
void DrawHUD(void) {
    /* 锁盘是模态层：解锁时整层 HUD 让位，避免“藏好了 / 空格小游戏 /
       T 商店”这些提示从锁盘边缘透出来，和面板文字挤在一起。 */
    if (lockActive) return;
    fieldDisplay=UiFieldCombine();
    /* Keep this order: later units intentionally overlay earlier drawing. */
    if (currentState == STATE_PLAYING && !isMapOpen) {DrawCrosshair();DrawChargeArc();}
#ifdef CANITY_WEB
    if(currentState==STATE_PLAYING){
        if(air.phase && !AirNative() && !AirP6External())DrawFlatCabin();
        else if(!air.phase)WebRelayGuide();
    }
#else
    if(air.phase && !AirNative() && currentState==STATE_PLAYING && !VolumeActive() && !AirP6External())DrawFlatCabin();
#endif
    if(air.phase && currentState==STATE_PLAYING){
        DrawCabinHud();
        return;
    }
    if(AirOpenMarket() && !(isMapOpen && mapFullScreen) && !Tact256WheelOpen() && !lockActive && !calibActive){
        if(CounterMenu() && !AirP6External()){
            DrawCabinHud();
            return;
        }
        if(hideSpotNear<0){
            char hint[160];
            AirLabel(hint,sizeof hint);
            int h=UIS(27);
            BlendRectWin(winW/4,winH-3*h,winW*3/4,winH-2*h,0x11191b,.78f);
            FieldFittedLabel(winW/4,winH-3*h,winW/2,h,hint,AirCanInteract()?0x88ffda:0xffb96c,1);
        }
    }
    if(currentState==STATE_PLAYING && CanityRules256Active() && Tact256WheelOpen()){
        DrawFieldSelector();
        return;
    }
    if(currentState==STATE_PLAYING && !TacticalPanelOpen() && !isMapOpen && hiddenIn<0 && !calibActive &&
       throwSelected==TOOL_FIRST_ITEM+TOOL_TETHER && InventoryCount(throwSelected)>0){
        int target=TacticalTetherTarget();const char *label=NULL;
        if(target==-3)label=Tr("STOLEN LOOT","赃物");else if(target==-2)label=Tr("FALSE GOLD","假金币");
        else if(target>=0){const EnvWorldObject *o=Env256WorldObjectAt(target);
            label=o&&o->kind==ENV_OBJ_IRON_CHAIN?Tr("CHAIN RING","铁链环"):Tr("CLOCK RING","机械钟环");}
        if(label)FieldFittedLabel(winW*2/5,winH/2+UIS(13),winW/5,UIS(24),label,0xe6cc89,1);
    }
    int effDetail = keys[VK_TAB] ? 2 : hudDetail;
    const int vitalsY=DrawHudRunHeader(effDetail);
    DrawHudVitalsAndStatus(effDetail,vitalsY);
    DrawHudInventory();
    DrawHudWorldHints();
    HudBarLayout bars = HudBuildBarLayout();
    DrawHudSafeHints();
    DrawHudCoverAndThreat();
    DrawHudLightBar(&bars);
    DrawHudPerception();
    DrawHudActionHints(&bars);
    if (currentState == STATE_PLAYING && CanityRules256Active()) {
        int cargoHandle=hoverKind==1?EnvCart260CargoHandle(hoverIndex,posX,posY):-1;
        if((!hoverKind||cargoHandle>=0)&&hiddenIn<0 && hideSpotNear<0 && !calibActive && !exitChoiceOpen &&
           !isCharging && !protocolRun.story && !Tact256PhaseCasting() && !(isMapOpen&&mapFullScreen)){
            int index=Tact256ActiveFixture();
            if(index<0)index=cargoHandle>=0?cargoHandle:Env256FindNearestObject(posX,posY,1.8f);
            const EnvWorldObject *o=Env256WorldObjectAt(index);
            const EnvSpatialGate *gate=Env256SpatialGateState();
            /* Light steel / teleport and lamp backdrops still need readable small type. */
            unsigned hintInk=0xf0ebdf;
            char line[256]={0};
            const int inGate=gate->active && gate->unlocked &&
               (Dist2(posX,posY,gate->ax,gate->ay)<=6.25f || Dist2(posX,posY,gate->bx,gate->by)<=6.25f);
            if(inGate){
                if(gate->castT>0)snprintf(line,sizeof line,Tr("TRANSIT  %.1fs","传送中  %.1f秒"),(double)gate->castT);
                else if(gate->usesLeft<=0)snprintf(line,sizeof line,"%s",Tr("GATE DEPLETED","空间门已耗尽"));
                else if(gate->cooldown>0)snprintf(line,sizeof line,Tr("GATE  %.1fs","空间门冷却  %.1f秒"),(double)gate->cooldown);
                else snprintf(line,sizeof line,Tr("[%s]  TRANSIT  /  %d","[%s]  传送  /  剩余%d次"),VkName(g_bindings[ACT_INTERACT]),gate->usesLeft);
            }else if(o){
                const char *name=Env256ObjectName(o->kind);
                const WrenchEnvSpec *spec=DailyForbidWrench()?NULL:Tact256FixtureSpec(index);
                const char *specAction=spec?Tr(spec->en,spec->zh):"";
                if(spec){
                    if(o->kind==ENV_OBJ_BREAKER_SUB)specAction=o->state?Tr("SWITCH BREAKER OFF","断开分路电源"):Tr("SWITCH BREAKER ON","接通分路电源");
                    if(o->kind==ENV_OBJ_MOVABLE_SHELF)specAction=Tr("SHIFT SHELF","移开货架");
                    if(o->kind==ENV_OBJ_ACCESS_DOOR)specAction=Tr("PRY ACCESS DOOR","撬开检修门");
                    if(o->kind==ENV_OBJ_SERVICE_CAB)specAction=Tr("PRY SERVICE PANEL","撬开维修电柜");
                    if(Env256FixtureNeedsRepair(index))specAction=Tr("REPAIR DEVICE","维修装置");
                }
                const char *p1Hint=o->p1.stableId?EnvP1FacilityHint(index):NULL;
                if(Tact256EnvActive()&&spec)hintInk=0xf1cf92;
                else if(o->cooldown>0||o->usesLeft==0)hintInk=0xc5cec7;
                if(!Tact256EnvActive()&&o->cart.mode){
                    char action[160]={0};
                    if(EnvCart260Prompt(index,posX,posY,action,sizeof action))
                        snprintf(line,sizeof line,"[%s]  %s",VkName(g_bindings[ACT_INTERACT]),action);
                    else{snprintf(line,sizeof line,"%s",action);hintInk=0xf1bda8;}
                }else if(!Tact256EnvActive()&&o->p1.stableId&&o->kind==ENV_OBJ_MOVABLE_SHELF){
                    float x,y;const char *why=NULL;
                    if(o->state)snprintf(line,sizeof line,"%s: %s",name,EnvP1ShelfRevealName(index));
                    else if(!EnvP1ShelfPreview(index,posX,posY,&x,&y,&why)){
                        snprintf(line,sizeof line,"%s / %s",name,why?why:Tr("BLOCKED","受阻"));hintInk=0xf1bda8;
                    }else snprintf(line,sizeof line,Tr("Hold [%s] to shift shelf / 1.8s","按住 [%s] 撬动货架 / 1.8秒"),VkName(g_bindings[ACT_INTERACT]));
                }else if(!Tact256EnvActive()&&o->cooldown<=0&&p1Hint&&*p1Hint)
                    snprintf(line,sizeof line,"[%s] %s: %s",VkName(g_bindings[ACT_INTERACT]),name,p1Hint);
                else if(Tact256EnvActive() && spec){
                    float duration=Tact256EnvSeconds();
                    snprintf(line,sizeof line,"%s   %.1f / %.1fs",specAction,(double)(duration*Tact256EnvProgress()),(double)duration);
                }
                else if(o->usesLeft<=0)snprintf(line,sizeof line,Tr("%s / USES DEPLETED","%s / 次数已耗尽"),name);
                else if(o->kind==ENV_OBJ_ROLL_SHUTTER && o->state&&o->timer>0)
                    snprintf(line,sizeof line,Tr("%s / CLOSED %.1fs","%s / 已落下 %.1f秒"),name,(double)o->timer);
                else if(o->cooldown>0)snprintf(line,sizeof line,Tr("%s / COOLDOWN %.1fs","%s / 冷却 %.1f秒"),name,(double)o->cooldown);
                else if(o->kind==ENV_OBJ_MOVABLE_SHELF && o->state)snprintf(line,sizeof line,"%s",Tr("PASSAGE OPEN","通道已打开"));
                else if((o->kind==ENV_OBJ_ACCESS_DOOR || o->kind==ENV_OBJ_SERVICE_CAB) && o->state)
                    snprintf(line,sizeof line,"%s",Tr("DEVICE ALREADY OPENED","装置已打开"));
                else if(o->kind==ENV_OBJ_MOVABLE_SHELF && stamina<15)snprintf(line,sizeof line,"%s",Tr("NEED 15 STAMINA","需要 15 体力"));
                else if(spec)snprintf(line,sizeof line,Tr("Hold [%s] %s  %.1fs / NOISE %.0f","按住 [%s] %s  %.1f秒 / 噪声 %.0f"),VkName(g_bindings[ACT_INTERACT]),specAction,(double)spec->duration*(Sys256EndlessHasAnomaly(END_ANOM_RUST_FACILITY)?1.25:1.),(double)spec->noise);
                else if(o->kind==ENV_OBJ_BROKEN_GLASS || o->kind==ENV_OBJ_IRON_CHAIN || o->kind==ENV_OBJ_PUDDLE)
                    snprintf(line,sizeof line,Tr("%s / NOISE ON CONTACT","%s / 踩碰会发声"),name);
                else if(o->kind==ENV_OBJ_BIO_MEMBRANE)
                    snprintf(line,sizeof line,Tr("%s / MOVE THROUGH OR DISTURB","%s / 可穿过，按键触碰会发声"),name);
                else {
                    const char *action=NULL;
                    switch(o->kind){
                    case ENV_OBJ_LIGHT_SWITCH:action=o->state?Tr("TURN OFF","关灯"):Tr("TURN ON","开灯");break;
                    case ENV_OBJ_METAL_PIPE:action=Tr("KNOCK TO LURE","敲击引诱");break;
                    case ENV_OBJ_MINE_CART:action=Tr("PUSH CART","推动矿车");break;
                    case ENV_OBJ_ISO_CURTAIN:action=o->state?Tr("DRAW OPEN","拉开"):Tr("DRAW CLOSED / BLOCK SIGHT","拉合遮挡视线");break;
                    case ENV_OBJ_ROLL_SHUTTER:action=Tr("LOWER FOR 8s","放下卷帘8秒");break;
                    case ENV_OBJ_FIRE_ALARM:action=Tr("TRIGGER ALARM","触发警报");break;
                    case ENV_OBJ_EMERG_GEN:action=Tr("RECHARGE UP TO 25","补充最多25电量");break;
                    case ENV_OBJ_VENT_FAN:action=o->state?Tr("STOP FAN","关闭风扇"):Tr("START FAN","开启风扇");break;
                    case ENV_OBJ_MECH_CLOCK:action=Tr("LURE AFTER 4s","4秒后发声引诱");break;
                    default:break;
                    }
                    if(action)snprintf(line,sizeof line,Tr("[%s] %s: %s","[%s] %s：%s"),VkName(g_bindings[ACT_INTERACT]),name,action);
                    else snprintf(line,sizeof line,"[%s]  %s",VkName(g_bindings[ACT_INTERACT]),name);
                }
            }
            if(*line && !inGate && o && FieldP4Target(index)){
                const char *tag=Tr("   / SERVICE","   / 巡检");
                if(strlen(line)+strlen(tag)<sizeof line)strcat(line,tag);
            }
            if(*line){
                int pad=UIS(6),maxw=winW*72/100,top=winH/2+UIS(48),scale=HudCaptionScale();
                HudCaption c=HudFitCaption(line,maxw,scale);

                int x=(winW-c.width)/2;
                BlendRectWin(x-pad,top-2,x+c.width+pad,top+c.height+2,0x0c1212,.74f);
                HudPaintCaption(x,top,line,c,hintInk);
            }
        }
        if(!lockActive && !isCharging && !DailyForbidWrench() && hiddenIn<0 && !calibActive && !exitChoiceOpen &&
           !protocolRun.story && !(isMapOpen&&mapFullScreen)){
            int probe=cargoHandle<0 && hoverKind==1 && hoverIndex>=0 && hoverIndex<containerCount &&
                containers[hoverIndex].active && !containers[hoverIndex].searched &&
                Dist2(posX,posY,containers[hoverIndex].x,containers[hoverIndex].y)<=1.45f*1.45f;
            const EnvSpatialGate *sg=Env256SpatialGateState();
            int gateNear=sg->active && sg->unlocked && (Dist2(posX,posY,sg->ax,sg->ay)<=6.25f || Dist2(posX,posY,sg->bx,sg->by)<=6.25f);
            int web=!hoverKind && !gateNear && hideSpotNear<0 && Env256FindNearestObject(posX,posY,1.8f)<0 && Tact256FindScrapeWeb()>=0;
            if(probe || web){
                const WrenchEnvSpec *sp=Tact256EnvSpec(probe?ENV_WRENCH_PROBE_CRATE:ENV_WRENCH_CLEAR_WEB);
                char msg[160],key[48]; snprintf(key,sizeof key,"%s",VkName(g_bindings[ACT_CANCEL_CHARGE]));
                if(Tact256EnvActive() && Tact256EnvCurrentKind()==sp->kind)
                    snprintf(msg,sizeof msg,"%s  %d%%",Tr(sp->en,sp->zh),(int)(100*Tact256EnvProgress()));
                else snprintf(msg,sizeof msg,Tr("%s%s%s: %s  %.1fs / noise %.0f","%s%s%s：%s  %.1f秒 / 噪声%.0f"),
                     probe?key:"",probe?" + ":"",VkName(g_bindings[ACT_INTERACT]),Tr(sp->en,sp->zh),
                     (double)sp->duration*(Sys256EndlessHasAnomaly(END_ANOM_RUST_FACILITY)?1.25:1.),(double)sp->noise);
                FieldFittedLabel(winW/4,winH/2+UIS(78),winW/2,UIS(22),msg,UI_FIELD_INK,1);
            }
        }
        /* 8.1 Phase beacon 0.8s charge bar */
        if (Tact256PhaseCasting()) {
            int pw = UIS(180), ph = UIS(6);
            int px = (winW - pw) / 2, py = winH / 2 + UIS(74);
            BlendRectWin(px - 2, py - 2, px + pw + 2, py + ph + 2, 0x00081018u, 0.88f);
            BlendRectWin(px, py, px + (int)(pw * Tact256PhaseCastProgress()), py + ph, 0x0074D2E8u, 0.96f);
            HudCenter(winW / 2, py - UIS(20), Tr("PHASE WARP...", "相位启动中..."), 0x0074D2E8u);
        }
    }
    if (currentState==STATE_PLAYING && !calibActive && hiddenIn<0 &&
        !isCharging && protocolRun.story) {
        char text[192];
        const char *hint=ProtocolExitHint();
        unsigned color=UI_INFO;
        if (hoverKind==INTERACT_STORY_DEVICE) {
            int ready;
            hint=ProtocolDeviceHint(hoverIndex,&ready);
            color=ready?UI_ACCENT:UI_GOLD;
            if (ready) {
                snprintf(text,sizeof text,"%s  %s",VkName(g_bindings[ACT_INTERACT]),hint);
                hint=text;
            }
        }
        if (hint) {
            char line[192];
            snprintf(line,sizeof line,"%s",hint);
            const int pad=UIS(8),right=HudCaptionRight()-pad,limit=right-UIS(12);
            const int width=winW*3/5,py=UIS(5);
            const HudCaption caption=HudFitCaption(line,width<limit?width:limit,HudCaptionScale());
            const int x=HudCaptionCenteredX(caption.width,right),y=fieldDisplay?winH*72/100:winH*56/100;
            if(fieldDisplay)UiFieldPlate(x-pad,y-py,x+caption.width+pad,y+caption.height+py,1);
            else BlendRectWin(x-pad,y-py,x+caption.width+pad,y+caption.height+py,UI_BG_PANEL,.96f);
            HudPaintCaption(x,y,line,caption,color);
        }
    }
    DrawWristGuidance();
#ifndef CANITY_WEB
    CoopDrawClosureHud();
    CoopWristDrawHud();
#ifdef CANITY_PEER3
    if(NetLanGetRole()==NET_ROLE_HOST || (NetLanGetRole()==NET_ROLE_CLIENT && NetLanStatusIsError())){
        char code[12]={0},line[192]={0};
        float remaining=0;
        for(int i=1;i<COOP_MAX_PLAYERS;i++){
            const CoopPlayerState *seat=&CoopWorld()->players[i];
            if(seat->active && seat->seat==COOP_SEAT_DISCONNECTED)remaining=fmaxf(remaining,seat->disconnectTimer);
        }
        if(FriendMode() && remaining>0)PeerInfo(2,code,sizeof code);
        if(NetLanStatusIsError()&&strstr(NetLanStatusText(0),"pending"))
            snprintf(line,sizeof line,"%s",NetLanStatusText(g_lang==LANG_ZH));
        else if(code[0])snprintf(line,sizeof line,Tr("Return code %s / %.0fs","原队友回房码 %s · %.0f秒"),code,(double)remaining);
        if(line[0])UiFitSettingLine((RECT){UIS(20),UIS(150),UIS(368),UIS(178)},line,UI_GOLD,-1);
    }
#endif
#endif
}
