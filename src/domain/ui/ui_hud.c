#include "vertical258.h"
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
            snprintf(buf,sizeof buf,Tr("%02d  %dF / %dF  %d%%","%02d 区  %dF / %dF  %d%%"),
                currentLevel,start,start+1,(int)((loc.height/STORY_H-start+1)*100+.5f));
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
    snprintf(buf,sizeof buf,Tr("THREAT %s %.1f","威胁 %s %.1f"),roman[tier],(double)ThreatValue());
    /* The printed threat is still the true rules tier. Training borrows the
       selected visual tone without suggesting it gained rewards or enemies. */
    HudHeaderField(&g,buf,UI_FIELD_ACCENT);

    if(effDetail>=1 && levelMod>=0 && levelMod<MOD_COUNT &&
       g.x+HudHeaderWidth(modNames[levelMod])<=g.right)
        HudHeaderField(&g,modNames[levelMod],0x00C08040u);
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
                sprintf(buf, "DAILY %d/%d  %s", cur, goal,
                        (g_lang == LANG_ZH) ? DailyGoalTextZh() : DailyGoalTextEn());
                if (HudWidth(buf) > avail) sprintf(buf, "DAILY %d/%d", cur, goal);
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
            sprintf(buf, "%s %d%%", fxName[i], (int)(shown * 100.0f + 0.5f));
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
            int tier = GoldTier();
            sprintf(buf, Tr("CARRY %d / GOLD TIER %d", "携带 %d / 金币档 %d"), carryGold, tier);
            /* 档位越高颜色越烫：0~4 灰 / 5~9 黄 / 10~15 红 */
            unsigned int tc = (tier >= 10) ? 0x00FF6050u
                            : (tier >= 5  ? UI_ACCENT : 0x00A0A0A0u);
            HudText(UIS(20), hudY3, buf, tc);
        }

        if (effDetail >= 2) {
            float pressure=EconomyPressureRatio();
            int next=GoldNextThreshold();
            if(next>=0) snprintf(buf,sizeof(buf),Tr("PRESSURE %d%% / NEXT %dG","综合压力 %d%% / 下档 %d金"),(int)(pressure*100.0f+.5f),next);
            else snprintf(buf,sizeof(buf),Tr("PRESSURE %d%% / GOLD MAX","综合压力 %d%% / 金币满档"),(int)(pressure*100.0f+.5f));
            HudText(UIS(20),hudY3+hudTH+UIS(4),buf,pressure>=.8f?PAL_MAGENTA:PAL_CYAN);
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
                    const char *name=ProtocolAbilityName(protocolRun.role);
                    const char *key=VkName(g_bindings[ACT_DECOY]);
                    float remaining=ProtocolAbilityRemaining();
                    if (remaining>0) {
                        snprintf(skill,sizeof skill,Tr("%s  ACTIVE %.1fs","%s  生效 %.1f秒"),name,remaining);
                        ProtocolAbilityEffect(effect,sizeof effect);
                    } else if (protocolRun.cooldown>0) {
                        snprintf(skill,sizeof skill,Tr("%s  CD %.0fs","%s  冷却 %.0f秒"),name,ceilf(protocolRun.cooldown));
                        effect[0]=0;
                    } else {
                        snprintf(skill,sizeof skill,Tr("%s  %s","%s  %s"),key,name);
                        effect[0]=0;
                    }
                    x+=HudCaptionWidth(wb,HudScale())+UIS(13);
                    const int right=HudCaptionRight(),avail=winW*73/100;
                    const int width=(avail<right?avail:right)-x-UIS(6);
                    const unsigned color=remaining>0?UI_FIELD_ACCENT:protocolRun.cooldown>0?UI_FIELD_DIM:UI_FIELD_INK;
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
        } else if (calibCooldown > 0.0f) {
            sprintf(cool, "%s %.0fs", Tr("CALIB COOLING", "校准冷却"), calibCooldown);
            hint = cool;
            hcol = 0x00C08040u;
        } else {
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
    const HideSpot *h=&hideSpots[i];int material=Hud256MaterialAt((int)h->x,(int)h->y);
    const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_HIDESPOT,i);
    EnvHideArchetype arch=Env256HideArchetypeFor(material,i);
    if((a&&a->recess)||arch==HIDE_ARCH_MED_BED||material==3)return Env256HideArchetypeName(arch);
    static const char *const en[]={"STORAGE CABINET","METAL LOCKER","IRON LOCKER","ISOLATION CABINET","COLD ROOM LOCKER","MAINTENANCE DRUM","ORGANIC HIDE POD"};
    static const char *const zh[]={"储物柜","金属储物柜","铁皮藏身柜","医疗隔离柜","冰库储物柜","维修藏身桶","生物藏身囊"};
    return (unsigned)material<7?Tr(en[material],zh[material]):Tr("HIDE SPOT","藏身点");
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
        if (hideSpotNear >= 0 && hideSpotNear < HIDESPOT_MAX && currentState == STATE_PLAYING &&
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

static void DrawHudInteractionHints(const HudBarLayout* layout) {
    const int barW = layout->barW;
    const int barH = layout->barH;
    const int labelX = layout->labelX;
    const int barX = layout->barX;
    const int rowGap = layout->rowGap;
    const int y1 = layout->y1;
    const int y2 = layout->y2;
    (void)barW; (void)barH; (void)labelX; (void)barX;
    (void)rowGap; (void)y1; (void)y2;
    /* v3.0：**武器行已删除** */

    /* ==================================================================
     * 2026-11-06（用户实测）：**被蛛网缠住时的屏内倒计时**
     * ------------------------------------------------------------------
     * 用户原话：「你要保证那个倒计时跟那个每次减 0.5 秒是同步的，
     *           不然我好不容易戳到只剩 1 秒钟，我还要再等就很烦」。
     *
     * 做法：屏幕上直接显示**同一个时间源**（ControlTimeLeft），
     * 每次戳下去数字立刻掉 0.5 —— 看到的和判定的永远是同一个值。
     * 同时显示"还要按/还要等"，让玩家知道是被卡住了还是在推进。
     * ================================================================ */
    {
        /* 原型在 control_effect.h，这里不要再写（会撞类型） */
        if (currentState == STATE_PLAYING && ControlActive() &&
            ControlCurrent() == CTRL_SPIDER_WEB) {
            const ControlTimerView timer = ControlReadTimer();
            float t = timer.secondsLeft;
            static char wbuf[64];
            int atFloor = !timer.canShorten;
            if (atFloor)
                snprintf(wbuf, sizeof(wbuf), "%s  %.1fs",
                         (g_lang == LANG_ZH) ? "只能等" : "WAIT", (double)t);
            else
                snprintf(wbuf, sizeof(wbuf), "%s %s  %.1fs",
                         (g_lang == LANG_ZH) ? "连按" : "MASH",
                         VkName(g_bindings[ACT_DODGE]), (double)t);
            {
                const int right=HudCaptionRight(),width=right-UIS(20),y=winH/2-UIS(64);
                const unsigned col=atFloor?0x00A0A0A0u:0x00FFE060u;
                const HudCaption timerLine=HudFitCaption(wbuf,width,HudScale());
                HudPaintCaption(HudCaptionCenteredX(timerLine.width,right),y,wbuf,timerLine,col);
                if(qteHint){
                    char detail[96];snprintf(detail,sizeof detail,"%s",atFloor
                        ? Tr("THE WEB WILL WEAR OFF","蛛网将自行消散")
                        : Tr("QUICK PRESSES SHORTEN THE WEB","快速连按可缩短束缚"));
                    const HudCaption caption=HudFitCaption(detail,width,HudCaptionScale());
                    const int x=HudCaptionCenteredX(caption.width,right),pad=UIS(6);
                    const int top=y-caption.height-UIS(8);
                    BlendRectWin(x-pad,top-UIS(3),x+caption.width+pad,top+caption.height+UIS(3),UI_BG_PANEL,.90f);
                    HudPaintCaption(x,top,detail,caption,col);
                }
            }
        }
    }

    /* 交互提示 + 长按进度 */
    int roomDevice=(hoverKind==4 && RoomThemeIsCurrent(hoverIndex)) ||
        (hoverKind==3 && hoverIndex>=0 && hoverIndex<roomPropCount && RoomPropIsControl(roomProps[hoverIndex].kind));
    if (hoverKind != 0 && hoverKind!=INTERACT_STORY_DEVICE && !roomDevice) {
        char pbuf[192];   /* 2026-11-06：舱门门槛文案最长（含数字）要 96 字节，64 会溢出 */
        /* v2.7：提示要用当前绑定，改过键之后写死 E 就是骗人 */
        if(hoverKind==3 && campaignMode && CampaignOpLabel(hoverIndex))
            snprintf(pbuf,sizeof pbuf,Tr("HOLD %s  %s","长按 %s  %s"),VkName(g_bindings[ACT_INTERACT]),CampaignOpLabel(hoverIndex));
        else if (hoverKind == 1) {
            if(CanityRules256Active()&&hoverIndex>=0&&hoverIndex<containerCount){
                int locked=containers[hoverIndex].locked;
                if(SpatialCabinetTiers(&containers[hoverIndex]))
                    snprintf(pbuf,sizeof pbuf,containers[hoverIndex].lockCode==CABINET_TOP_UNSEARCHED?
                        Tr("HOLD %s  SEARCH UPPER DRAWER","按住 %s 搜索上层"):
                        Tr("HOLD %s  SEARCH LOWER DRAWER","按住 %s 搜索下层"),VkName(g_bindings[ACT_INTERACT]));
                else snprintf(pbuf,sizeof pbuf,locked?Tr("PRESS %s  UNLOCK %s","按 %s 开锁：%s"):Tr("HOLD %s  SEARCH %s","长按 %s 搜索：%s"),
                         VkName(g_bindings[ACT_INTERACT]),Hud256ContainerName(hoverIndex));
            }else snprintf(pbuf,sizeof pbuf,Tr("HOLD %s  SEARCH","长按 %s 搜索"),VkName(g_bindings[ACT_INTERACT]));
        }
        else if (hoverKind == 4) {
            /* AD-46：舱门提示**独占一行**，不和时间/搜索提示抢坐标 */
            char why[96];
            if (HatchGateCheck(hoverIndex, why, (int)sizeof(why)))
                snprintf(pbuf,sizeof pbuf,Tr("HOLD %s  %s","长按 %s  %s"),VkName(g_bindings[ACT_INTERACT]),HatchTitle(hoverIndex));
            else
                sprintf(pbuf, "%s  -  %s", HatchTitle(hoverIndex), why);
        }
        else if (hoverKind == 3 && hoverIndex>=0 && hoverIndex<roomPropCount &&
                 RoomPropIsControl(roomProps[hoverIndex].kind)) {
            snprintf(pbuf,sizeof(pbuf),"%s  %s",VkName(g_bindings[ACT_INTERACT]),RoomThemeFixtureLine(hoverIndex));
        }
        else if (hoverKind == 3) {
            /* 2026-11-06：家具可以搜（货架 3 次 / 木箱堆 2 次 / 控制台 2 次）。
               提示里带上还剩几次 —— 否则玩家不知道"还能不能翻"。 */

            int left = 0;
            if (hoverIndex >= 0 && hoverIndex < MAX_ROOM_PROPS)
                left = roomProps[hoverIndex].searchLeft;
            const char* action=(hoverIndex>=0 && hoverIndex<roomPropCount && roomProps[hoverIndex].kind>=ROOMPROP_THEME_FIRST)?Tr("INSPECT DEVICE","检修装置"):Tr("SEARCH","搜查");
            if(CanityRules256Active()&&hoverIndex>=0&&hoverIndex<roomPropCount)
                snprintf(pbuf,sizeof pbuf,Tr("HOLD %s  %s %s (%d LEFT)","长按 %s %s：%s（剩%d次）"),
                         VkName(g_bindings[ACT_INTERACT]),action,Hud256FurnitureName(roomProps[hoverIndex].kind),left);
            else snprintf(pbuf,sizeof(pbuf),Tr("HOLD %s  %s  (%d LEFT)","按住%s  %s（剩%d次）"),VkName(g_bindings[ACT_INTERACT]),action,left);
        }
        else if(grid257.count)
            snprintf(pbuf,sizeof pbuf,Tr("HOLD %s  GRID %d/%d  %s","按住 %s  回路 %d/%d  %s"),
                     VkName(g_bindings[ACT_INTERACT]),hoverIndex+1,grid257.count,
                     fusesHeld?Tr("FUSE -1 / LESS NOISE","保险丝 -1 降低噪声"):Tr("LOUD","高噪声"));
        else if (fusesHeld >= fusesNeeded)
            snprintf(pbuf,sizeof pbuf,Tr("HOLD %s  POWER ON","长按 %s 接通电源"),VkName(g_bindings[ACT_INTERACT]));
        else if(InteractionKnownFinalFuse()>=0 && containers[InteractionKnownFinalFuse()].locked)
            snprintf(pbuf,sizeof pbuf,Tr("LAST FUSE: LOCKED CHEST (%s MAP)","最后一根保险丝：上锁箱子（%s 地图）"),VkName(g_bindings[ACT_MAP]));
        else snprintf(pbuf,sizeof pbuf,Tr("NEED %d MORE FUSE","还差 %d 根保险丝"),fusesNeeded-fusesHeld);

        /* 2026-11-06（用户实测）：舱门的**后果说明**再画一行。
           第一次放在 +UIS(26)，正好压在长按进度条上（截图里叠成一条）。
           进度条占 py+30..py+38，所以这里放到 +UIS(46)，
           顺序读起来也顺：标题 -> 进度条 -> 后果。 */
        if (hoverKind == 4) {

            const char* eff = HatchEffectLine(hoverIndex);
            if (eff && eff[0]) {
                char line[320];snprintf(line,sizeof(line),"%s",eff);
                ClampRowText(line,winW-UIS(24));
                int tw2=HudWidth(line);
                HudText((winW-tw2)/2,winH-UIS(214)+UIS(46),line,0x00E0B050u);
            }
        }

        ClampRowText(pbuf,winW-UIS(24));
        int tw = HudWidth(pbuf);
        int px = (winW - tw) / 2;
        /* 2026-11-05：原来和「拾取 / 藏身」提示同在 winH-150，会叠字。
           往上挪一行，进度条跟着走。 */
        int py = winH - UIS(hoverKind == 4 ? 214 : 182);
        HudText(px, py, pbuf, (hoverKind == 2 && !grid257.count && fusesHeld < fusesNeeded) ? 0x00C05050u : 0x00E8E8E8u);

        int barW = UIS(240), barH = UIS(8);
        int bx = (winW - barW) / 2;
        int by = py + UIS(30);
        BlendRectWin(bx, by, bx + barW, by + barH, 0x00202020, 0.8f);
        if (holdingNow) {
            float f=holdTimer/HeldInteractionSeconds(hoverKind);
            if (f > 1.0f) f = 1.0f;
            BlendRectWin(bx, by, bx + (int)(barW * f), by + barH, 0x00C8E8C8, 0.95f);
        }
        FrameRectWin(bx, by, bx + barW, by + barH, 0x00808080, 0.7f, 1);
    }

    /* v2.6：SAFE ZONE 原来单独占一条带（winH/2+40），会和主题名/武器行抢位置。
       现在并进 FUSES 那一行（见上方的 FUSES 绘制），不再单独画。 */
}

static void DrawHudChargeHints(const HudBarLayout* layout) {
    const int barW = layout->barW;
    const int barH = layout->barH;
    const int labelX = layout->labelX;
    const int barX = layout->barX;
    const int rowGap = layout->rowGap;
    const int y1 = layout->y1;
    const int y2 = layout->y2;
    (void)barW; (void)barH; (void)labelX; (void)barX;
    (void)rowGap; (void)y1; (void)y2;
    /* v3.0：**武器行已删除** */

    /* 蓄力投掷进度条：按住鼠标左键时显示 */
    int mouseFree = (currentState != STATE_PLAYING) || (isMapOpen && mapFullScreen);
    /* 只有选中道具有库存时才显示蓄力条 */
    int hasItem = itemHasStock();   /* v1.18：按当前槽位判断，五种道具都能蓄力 */
    if (isCharging && mouseCharge > 0.0f && !mouseFree && hasItem) {
        int barW = UIS(280), barH = UIS(14);
        int bx = (winW - barW) / 2;
        /* v2.9：上移到 winH/2+48 —— 原来 +100 让百分比落在 420..451，
           正好压住 y=425..456 的武器行（报告 严重 #5）。 */
        int by = winH / 2 + UIS(48);
        /* 背景：深色半透明，带明显边框 */
        BlendRectWin(bx - 2, by - 2, bx + barW + 2, by + barH + 2, 0x00000000, 0.9f);
        BlendRectWin(bx, by, bx + barW, by + barH, 0x00101020, 0.95f);
        /* 填充：蓝→青→红渐变感 */
        unsigned int chargeCol;
        if (mouseCharge < 0.33f) chargeCol = 0x0040E0FFu;
        else if (mouseCharge < 0.66f) chargeCol = 0x0040FF80u;
        else if (mouseCharge < 1.0f) chargeCol = 0x00E0FF40u;
        else chargeCol = 0x00FF4040u;  /* 满蓄力红色警告 */
        BlendRectWin(bx, by, bx + (int)(barW * mouseCharge), by + barH, chargeCol, 1.0f);
        /* 发光边框 */
        FrameRectWin(bx, by, bx + barW, by + barH, chargeCol, 1.0f, 2);
        /* 标签带阴影 */
        /* v3.3 **标签要跟着真实行为走** ——
           试玩实测：「Help 写 THROW: RMB，屏幕上却显示 CHARGING KNOCK，
           松手后背包里的 FLARE 确实被消耗了」。玩家无法判断这一下是扔东西还是敲击。
           现在：手上选了投掷物 → CHARGING THROW；
                 没选（或该槽空）→ CHARGING KNOCK（真的只是敲击）。 */
        {


            int cnt[ITEM_SLOT_COUNT];InventoryCounts(cnt);
            int hasItem = (throwSelected >= 0 && throwSelected < ITEM_SLOT_COUNT && cnt[throwSelected] > 0);
            HudCenter(winW / 2, by - UIS(24),
                              hasItem ? Tr("CHARGING THROW", "投掷蓄力")
                                      : Tr("CHARGING KNOCK", "敲击蓄力"),
                              chargeCol);
        }
        /* 百分比数值 */
        char pct[16];
        sprintf(pct, "%d%%", (int)(mouseCharge * 100));
        HudCenter(winW / 2, by + barH + UIS(6), pct, 0x00FFFFFFu);
    }

    /* v3.0：**大招提示** —— 拿到之后在 HUD 上告诉玩家「按 Q」 */
    {


        if (runUltimate >= 0 && currentState == STATE_PLAYING) {
            const InRunDef *def=runUltimate<INRUN_COUNT?&inRunDefs[runUltimate]:NULL;
            const char *nm=def?Tr(def->name,def->nameZh):"?";
            char ub[80];
            if(!ultUsed)snprintf(ub,sizeof ub,"%s: %s",VkName(g_bindings[ACT_SWING]),nm);
            else snprintf(ub,sizeof ub,Tr("%s USED","%s 已用"),nm);
            /* Dock below the inventory when possible. Lower backing resolutions
               enlarge its window footprint; use the free middle-bottom lane then. */
            const int bottom=winH-UIS(14);
            const int above=winH-UIS(120)+2*HudCaptionHeight(HudScale())+UIS(8);
            const int scale=HudCaptionScale(),stacked=bottom-HudCaptionHeight(scale)>=above+UIS(3);
            const int right=stacked?winW-UIS(24):winW*2/3-UIS(20);
            const HudCaption caption=HudFitCaption(ub,winW/3-UIS(24),scale);
            HudPaintCaption(right-caption.width,bottom-caption.height,ub,caption,
                            ultUsed?UI_INK_DIM:UI_ACCENT);
        }
    }
}

static void DrawHudCalibrationHints(const HudBarLayout* layout) {
    const int barW = layout->barW;
    const int barH = layout->barH;
    const int labelX = layout->labelX;
    const int barX = layout->barX;
    const int rowGap = layout->rowGap;
    const int y1 = layout->y1;
    const int y2 = layout->y2;
    (void)barW; (void)barH; (void)labelX; (void)barX;
    (void)rowGap; (void)y1; (void)y2;
    /* v3.0：**武器行已删除** */

    /* v3.0：**校准倒计时常驻显示** ——
       用户两次反馈「倒计时没有加进去」。
       之前只在 hiddenIn >= 0（藏进藏身点）时才画，玩家在走廊里
       根本看不到还剩多久。
       现在只要在游戏中且冷却中，就显示在 RUN 条下方一行。
       2026-11-16（用户：藏身时提示被遮罩盖掉）：这一行在左下角，
       藏身时正好落在遮罩黑区里 —— 画了也看不见，直接不画；
       藏身期间真正要用的提示改画在"缝隙"里（见 RenderFrameCalibration）。 */
    if (currentState == STATE_PLAYING && hiddenIn < 0) {

        char cd[48];
        unsigned int cdc;
        if (calibActive) {
            snprintf(cd,sizeof(cd),"%s",Tr("CALIBRATING", "校准中"));
            cdc = UI_ACCENT;
        } else if (calibCooldown > 0.0f) {
            sprintf(cd, Tr("CALIB %ds", "校准冷却 %d 秒"),
                    (int)(calibCooldown + 0.5f));
            cdc = 0x00909090u;
        } else {
            /* v3.3 **只有真的能用时才写 READY** ——
               试玩实测：「HUD 底部常驻 CALIB READY，我按空格两次什么都没发生。
               这行字在提示一个当前不存在的操作。」
               校准只在安全屋或藏身点里能开（见 game.c 的 inSafe || hiddenIn >= 0）。 */

            if (playerInSafe || hiddenIn >= 0) {
                snprintf(cd,sizeof(cd),"%s",Tr("CALIB READY", "校准就绪"));
                cdc = 0x0060FF90u;
            } else {
                snprintf(cd,sizeof(cd),"%s",Tr("CALIB - HIDE TO USE", "校准 - 需躲进藏身点"));
                cdc = 0x00505050u;   /* 压暗，不抢视线 */
            }
        }
        HudText(labelX, y2 + rowGap - UIS(6), cd, cdc);
        /* ===== v3.3：两个操作提示并到这一行右侧 =====
           用户反馈「这两个都在屏幕中间太遮挡了」。
           现在跟在 CALIB 后面，同一条基线、**无边框、暗色小字**，
           不占额外空间也不抢视线：
             [B] 引导    训练营里引导没展开时才有
             [C] 激活诱饵  场上有未激活的玩偶时才有 */
        {
            int px2 = labelX + HudWidth(cd) + UIS(20);
            int py2 = y2 + rowGap - UIS(6);




            if (guideMode) {
                const char* gtxt = Tr("[B] TRAINING ARENA", "[B] 进入训练场");
                HudText(px2, py2, gtxt, 0x004A9480u);
                px2 += HudWidth(gtxt) + UIS(18);
            }
            {
                int unarmed = 0;
                for (int di = 0; di < MAX_DECOY; di++)
                    if (decoysArr[di].active && !decoysArr[di].armed) { unarmed = 1; break; }
                if (unarmed)
                    HudText(px2, py2, Tr("[C] ARM DECOY", "[C] 激活诱饵"), 0x00A8842Cu);
            }
        }

    }

    /* v3.0：**摇电只留一条黄线，不写任何文字** ——
       用户要求「改成之前底下有黄线的那一版，然后不带其他文字」。
       LIGHT 标签和 ON/OFF 状态照常显示，只在手电条下面压一条 4px 的
       黄色进度线。位置取 y1 与 y2（RUN 行）之间的空隙，不会碰到任何东西。 */
    if (cranking) {
        float cc = crankTimer/(2.4f*RunCrankTimeMul()*SkillCrankTimeMul()*BenchCrankTimeMul());
        if (cc > 1.0f) cc = 1.0f;
        int lineY = y1 + barH + UIS(2);
        int lineH = UIS(4);
        /* 空隙不够就往上贴，绝不压到 RUN 行 */
        if (lineY + lineH > y2 - UIS(2)) {
            lineY = y2 - UIS(2) - lineH;
            if (lineY < y1 + barH) lineY = y1 + barH;
        }
        unsigned int ccol = (cc >= 1.0f) ? 0x0060FF90u : UI_ACCENT;
        BlendRectWin(barX, lineY, barX + barW, lineY + lineH, 0x00202020u, 0.80f);
        BlendRectWin(barX, lineY, barX + (int)(barW * cc), lineY + lineH, ccol, 1.0f);
    }

    /* 金币（GOLD）是大厅货币，游戏过程中用不到 —— 不放进 HUD。
       「M CLOSE MAP」也删掉了：地图标题上已经写着
       「M: FULL  M: CLOSE」，再在底部挂一行是重复的。 */
}

static void DrawHudActionHints(const HudBarLayout* layout) {
    DrawHudDamageHints(layout);
    DrawHudInteractionHints(layout);
    DrawHudChargeHints(layout);
    DrawHudCalibrationHints(layout);
}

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
    const int cat=Tact256WheelCategory(),n=Tact256WheelItemCount(cat);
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
        int id=Tact256WheelItemAt(cat,k),qty=InventoryCount(id),selected=qty>0&&throwSelected==id;
        int top=y+rh+k*rh,size=rh*3/4;
        char key[16],amount[24];
        snprintf(key,sizeof key,"%d",k+1);snprintf(amount,sizeof amount,"x%d",qty);
        BlendRectWin(base,top,base+rw,top+rh-2,selected?0x382f20:0x171916,1);
        if(selected)BlendRectWin(base,top,base+3,top+rh-2,brass,1);
        FieldFittedLabel(base,top,rw/9,rh,key,qty?brass:dim,1);
        EquipStamp(id,base+rw/9,top+rh/8,size,qty>0);
        FieldFittedLabel(base+rw/4,top,rw*55/100,rh,InventoryName(id),qty?ivory:dim,0);
        FieldFittedLabel(base+rw*4/5,top,rw/5,rh,amount,qty?brass:dim,1);
    }
    FieldFittedLabel(base,y+h-rh,rw,rh,Tr("WHEEL / ARROWS   H EXIT","滚轮或方向键切换   H 关闭"),dim,0);
}

#ifdef CANITY_WEB
/* The browser raycaster has no volume pass. Draw the real cabin coordinates,
   service targets and heading instead of leaving a frozen maze behind. */
static void WebCabin(void){
    int unit=winH/8;
    if(unit>winW/12)unit=winW/12;
    int ox=winW/2-7*unit/2,oy=winH/2-5*unit/2;
    BlendRectWin(0,0,winW,winH,0x090f11,1);
    BlendRectWin(ox,oy,ox+7*unit,oy+5*unit,0x3b4647,1);
    BlendRectWin(ox+unit,oy+unit,ox+6*unit,oy+4*unit,0x1d292b,1);
    for(int j=0;j<2;j++){
        int v=oy+(j?3*unit+unit/2:unit+unit/2);
        BlendRectWin(ox+unit,v,ox+6*unit,v+2,0x394342,1);
    }
    for(int i=0;i<3;i++){
        char label[8];snprintf(label,sizeof label,"0%d",i+1);
        int x=ox+(2+i)*unit;
        BlendRectWin(x+2,oy+2,x+unit-2,oy+unit-2,AirTarget()==i?0x378371:0x162222,1);
        FieldFittedLabel(x,oy,unit,unit,label,AirOption(i,NULL,0,NULL,0)?0xffcf7e:0x65706d,1);
    }
    for(int k=0;k<6;k++){
        int i=k==0?4:k==5?5:k-1;
        const char *name=i==4?Tr("POWER","充电"):i==5?Tr("BANK","银行"):i==0?"I":i==1?"II":i==2?"III":"IV";
        int x=ox+(i==4?unit:i==5?5*unit:2*unit+i*3*unit/4),w=i>=4?unit:3*unit/4;
        BlendRectWin(x+2,oy+4*unit,x+w-2,oy+5*unit-2,CounterRow()==i?0x866039:0x182224,1);
        FieldFittedLabel(x,oy+4*unit,w,unit,name,0xffcf7e,1);
    }
    FieldFittedLabel(ox,oy+2*unit,unit,unit,"W",0xf6a75e,1);
    FieldFittedLabel(ox+6*unit,oy+2*unit,unit,unit,"E",0x66dfbc,1);
    for(int i=0;i<AIR_THREAT_SLOTS;i++){
        float fx,fy;if(AirFollowerAt(i,&fx,&fy)){
            int x=ox+(int)(fx*unit),y=oy+(int)(fy*unit);
            BlendRectWin(x-4,y-4,x+5,y+5,0xdc6248,1);
        }
    }
    int x=ox+(int)(air.x*unit),y=oy+(int)(air.y*unit);
    for(int i=0;i<unit;i+=3){
        int a=x+(int)(dirX*i),b=y+(int)(dirY*i);
        BlendRectWin(a-1,b-1,a+2,b+2,0x87e5c7,1);
    }
    BlendRectWin(x-5,y-5,x+6,y+6,0xffeed5,1);
}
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
void DrawHUD(void) {
    /* 锁盘是模态层：解锁时整层 HUD 让位，避免“藏好了 / 空格小游戏 /
       T 商店”这些提示从锁盘边缘透出来，和面板文字挤在一起。 */
    if (lockActive) return;
    fieldDisplay=UiFieldCombine();
    /* Keep this order: later units intentionally overlay earlier drawing. */
    if (currentState == STATE_PLAYING && !isMapOpen) DrawCrosshair();
#ifdef CANITY_WEB
    if(currentState==STATE_PLAYING){
        if(air.phase)WebCabin();
        else WebRelayGuide();
    }
#endif
    if(air.phase && currentState==STATE_PLAYING){
        char line[256],detail[256];
        UiWalletAt(winW-UIS(16),UIS(12),HudScale(),WalletRun(),0);
        int h=UIS(32),w=winW/4,x=winW-w-UIS(14),y=winH/3;
        if(air.phase>=AIR_READY && dirX>.62f && CounterRow()<0){
            AirForecast(line,sizeof line);
            if(air.phase>=AIR_DRAFT && levelMod>=0 && levelMod<MOD_COUNT)
                snprintf(line+strlen(line),sizeof line-strlen(line),"   /   %s",modNames[levelMod]);
            FieldFittedLabel(0,2*h,winW,h,line,0x87d8c3,1);
        }
        if(CounterRow()==4){
            snprintf(line,sizeof line,Tr("Battery %.0f / %d   LEFT / RIGHT   20%%   50%%   FULL","电量 %.0f / %d   左右选择   20%%   50%%   充满"),battery,BatteryMax());
            FieldFittedLabel(0,winH-3*h,winW,h,line,0x8de6c7,1);
        }
        if(CounterMenu()){
            BlendRectWin(x,y,x+w,y+5*h,0x101817,.87f);
            for(int i=0;i<5;i++){
                CounterText(i,line,sizeof line);
                if(i==CounterRow())BlendRectWin(x,y+i*h,x+w,y+(i+1)*h,0x785430,.64f);
                FieldFittedLabel(x+UIS(8),y+h*i,w-UIS(16),h,line,i==CounterRow()?0xffdfad:0xb7d4c9,0);
            }
        }
        if(CounterRow()==5)snprintf(line,sizeof line,Tr("Carry %dG   Bank %dG   Extraction estimate %+dG","携带 %dG   银行 %dG   撤离预计 %+dG"),WalletRun(),WalletBank(),BankPreviewGain(1));
        else snprintf(line,sizeof line,Tr("Sector %02d    %dG","区域 %02d    %dG"),currentLevel,WalletRun());
        FieldFittedLabel(0,h,winW,h,line,0xffdfad,1);
        if(AirOption(AirTarget(),line,sizeof line,detail,sizeof detail)){
            FieldFittedLabel(0,winH-4*h,winW,h,line,0xffdfad,1);
            FieldFittedLabel(0,winH-3*h,winW,h,detail,0xc7e0d6,1);
            snprintf(line,sizeof line,"[%c]",g_bindings[ACT_INTERACT]>=32 && g_bindings[ACT_INTERACT]<127?g_bindings[ACT_INTERACT]:'*');
        }else AirLabel(line,sizeof line);
        FieldFittedLabel(0,winH-2*h,winW,h,line,0xffdfad,1);
        if(air.phase==AIR_SEAL || air.phase==AIR_PRESSURE){
            snprintf(line,sizeof line,"P   %03d %%",(int)(100*AirPressure()));
            HudCenter(winW/2,winH-UIS(58),line,0x7fddcf);
        }
        return;
    }
    if(WristLift257()>.1f){
        char wrist[120];
        snprintf(wrist,sizeof wrist,"%s   /   L x2  %s",WristMode257(),Tr("AUTO","自动"));
        if(VHOpen() && VHWristGoal()>=0){
            if(VHLine()>=0)snprintf(wrist,sizeof wrist,Tr("LINE %d  %d/3   /   %dF   /   %d m","回路 %d  %d/3   /   %dF   /   %d m"),
                VHLine()+1,grid257.done,VHWristGoal()+1,VHWristSteps());
            else snprintf(wrist,sizeof wrist,"%s   /   %dF   /   %d m",WristMode257(),VHWristGoal()+1,VHWristSteps());
        }
        FieldFittedLabel(winW/4,winH*3/4,winW/2,UIS(32),wrist,0x8de6c7,1);
    }
    int effDetail = keys[VK_TAB] ? 2 : hudDetail;
    const int vitalsY=DrawHudRunHeader(effDetail);
    DrawHudVitalsAndStatus(effDetail,vitalsY);
    if(currentState==STATE_PLAYING && CanityRules256Active() && Tact256WheelOpen()){
        DrawFieldSelector();
        return;
    }
    DrawHudInventory();
    DrawHudWorldHints();
    HudBarLayout bars = HudBuildBarLayout();
    DrawHudSafeHints();
    DrawHudCoverAndThreat();
    DrawHudLightBar(&bars);
    DrawHudPerception();
    DrawHudActionHints(&bars);
    if(trainingMode && !guideMode && CanityRules256Active() && !isMapOpen){
        char hints[224];
        snprintf(hints,sizeof hints,Tr("F6 Tier %d   F7 %s   F9 Drill   F10 Role %d","F6 档位 %d   F7 %s   F9 情境   F10 角色 %d"),
                 Sys256TrainingTierOverride()+1,Sys256TrainingCfg()->aiPaused?Tr("Resume AI","恢复行动"):Tr("Pause AI","暂停行动"),protocolRun.role+1);
        HudText((winW-HudWidth(hints))/2,UIS(12),hints,UI_INK_DIM);
        if(PracticeDrillActive256()){const char *d=Sys256TrainingDrillName(Sys256TrainingCfg()->activeDrill);HudText((winW-HudWidth(d))/2,UIS(32),d,UI_INK_DIM);}
    }
    if (currentState == STATE_PLAYING && CanityRules256Active()) {
        if(!hoverKind && hiddenIn<0 && hideSpotNear<0 && !calibActive && !exitChoiceOpen &&
           !isCharging && !protocolRun.story && !Tact256PhaseCasting() && !(isMapOpen&&mapFullScreen)){
            int index=Env256FindNearestObject(posX,posY,1.8f);
            const EnvWorldObject *o=Env256WorldObjectAt(index);
            const EnvSpatialGate *gate=Env256SpatialGateState();
            char line[192]={0};
            if(gate->active && gate->unlocked &&
               (Dist2(posX,posY,gate->ax,gate->ay)<=6.25f || Dist2(posX,posY,gate->bx,gate->by)<=6.25f)){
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
                if(Tact256EnvActive() && spec)snprintf(line,sizeof line,"%s   %d%%",specAction,(int)(Tact256EnvProgress()*100));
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
            if(*line)FieldFittedLabel(winW/4,winH/2+UIS(52),winW/2,UIS(25),line,UI_FIELD_INK,1);
        }
        if(!lockActive && !isCharging && !DailyForbidWrench() && hiddenIn<0 && !calibActive && !exitChoiceOpen &&
           !protocolRun.story && !(isMapOpen&&mapFullScreen)){
            int probe=hoverKind==1 && hoverIndex>=0 && hoverIndex<containerCount &&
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
                else snprintf(msg,sizeof msg,Tr("HOLD %s%s%s / %s / %.1fs / NOISE %.0f","按住 %s%s%s / %s / %.1f秒 / 噪声 %.0f"),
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
}
