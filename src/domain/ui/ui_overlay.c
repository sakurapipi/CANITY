#include "hints.h"
#include "calibration.h"
#include "loop_private.h"
#include "training_drills_256.h"
#include "airlock.h"
#include "system_256.h"
#include "config_256.h"
/* Foreground notifications; composition order remains in ui.c. */
#include "ui_overlay.h"
#include "ui_field_style.h"
#include "training_stations.h"
#include "common.h"
#include "monster_rules.h"
#include "hush.h"
#include "room_theme.h"
#include "environment_256.h"
#include "tactical_256.h"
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
#include "ui_menu.h"
#include "lang.h"
#include "weapons.h"
#include "shop.h"
#include "bench.h"
#include "lockbox.h"   /* v3.0 锁盘 */   /* v2.7 改造树 */
#include "ui_theme.h"
#include "ui_archive.h"
#include "sprites.h"
#include "relics.h"
#include "protocol.h"
#include "plan20_prototypes.h"
#include "tactical_tools.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "tutorial.h"
#include "skills.h"
#include "bestiary.h"
#include "score.h"
#include "entity.h"
#include "render.h"
#include "save.h"
#include "ui_theme.h"
#include "ui_archive.h"

typedef struct { char message[384]; double until; } UiToastState;
static UiToastState toast;
static int guidedLessonBottom;

static int DrawLessonMarker(float wx, float wy,int panelLeft,int panelBottom) {
    float dx = wx - posX, dy = wy - posY;
    float distance = sqrtf(dx*dx + dy*dy);
    if (distance < .25f) return panelBottom;
    float depth = dx*dirX + dy*dirY;
    float side = dy*dirX - dx*dirY;
    float cone = fmaxf(.20f, sqrtf(planeX*planeX + planeY*planeY));
    int cx = winW / 2;
    float ratio = depth > .05f ? side / (depth * cone) : (side < 0 ? -2 : 2);
    int x = cx + (int)(fmaxf(-.85f, fminf(.85f, ratio)) * cx);
    const int r=UIS(8);
    const int fbW=renderW>0?renderW:1,fbH=renderH>0?renderH:1;
    const int captionH=(FONT_H*winH+fbH-1)/fbH;
    char label[80];
    snprintf(label,sizeof(label),Tr("%s %.1f TILES","%s %.1f 格"),
             ratio<-.85f?"<":ratio>.85f?">":"",distance);
    const int width=(TextSmallLiteralWidth(label)*winW+fbW-1)/fbW;
    const int captionPad=UIS(5);
    int y=winH*(UiFieldCombine()?34:42)/100;
    if(x+width/2+captionPad>=panelLeft && y-r<panelBottom) {
        const int clear=panelBottom+r+captionPad;
        if(clear+r+captionH+2*captionPad<winH)y=clear;
        else return panelBottom; /* Do not paint over the actionable lesson text. */
    }
    for (int row=-r;row<=r;row++) {
        int half = r-abs(row), py=y+row;
        BlendRectWin(x-half-1,py,x+half+2,py+1,UI_BG_PANEL,.95f);
        BlendRectWin(x-half,py,x+half+1,py+1,UI_ACCENT,.85f);
    }
    const int by=y+r+captionPad;
    BlendRectWin(x-width/2-captionPad,by,x+width/2+captionPad,by+captionH+2*captionPad,UI_BG_PANEL,.88f);
    DrawTextSmallLiteralWin(x-width/2,by+captionPad,label,UI_INK);
    const int captionBottom=by+captionH+2*captionPad;
    UiTrack(x-width/2-captionPad,y-r,width+2*captionPad,captionBottom-y+r,"lesson marker");
    return captionBottom>panelBottom?captionBottom:panelBottom;
}

void DrawTutorialPanel(void) {
    guidedLessonBottom=0;
    if (!trainingMode && currentState==STATE_PLAYING && !calibActive && !lockActive &&
        !isMapOpen && !ProtocolCinematicActive() && ProtocolShowGuide()) {
        if (ProtocolStoryActive()) {
            int boxW=winW*48/100, top=UiWalletBottom(),pad=UIS(7);
            const char *objective=ProtocolObjective();
            const char *title=Tr("CURRENT OBJECTIVE","当前目标");
            int width=boxW-2*pad;
            if(TextMediumLiteralWidth(title)>width ||
               UiDossierMeasure(objective,width)>winH/5) {
                boxW=winW*72/100;
                width=boxW-2*pad;
            }
            const int x=winW-boxW-UIS(12);
            const int bodyY=top+2*pad+UiDossierMeasure(title,width);
            const int height=bodyY-top+UiDossierMeasure(objective,width)+pad;
            if(UiFieldCombine())UiFieldPlate(x,top,x+boxW,top+height,1);
            else {
                BlendRectWin(x,top,x+boxW,top+height,UI_BG_PANEL,.94f);
                FrameRectWin(x,top,x+boxW,top+height,UI_EDGE,.85f,1);
            }
            UiTrack(x,top,boxW,height,"story objective card");
            UiDossierText(title,x+pad,top+pad,width,bodyY,UI_ACCENT);
            UiDossierText(objective,x+pad,bodyY,width,top+height-pad,UI_INK);
        }
    }
    if(!trainingMode || currentState!=STATE_PLAYING || calibActive || lockActive || (isMapOpen && mapFullScreen))return;
    if (tutorialDone) {
        int x=winW/2,y=winH/3;
        BlendRectWin(winW/5,y-UIS(16),winW*4/5,y+UIS(100),UI_BG_PANEL,.97f);
        DrawTextCenterWin(x,y,Tr("BASIC COURSE COMPLETE","基础课程完成"),UI_ACCENT);
        if(TutorialRewardReady()) {
            char controls[120];
            snprintf(controls,sizeof controls,Tr("%s: practice arena / %s: main menu","%s 进入自由训练场 / %s 返回主菜单"),
                VkName(g_bindings[ACT_MENU_CONFIRM]),VkName(g_bindings[ACT_MENU_CANCEL]));
            DrawTextCenterWin(x,y+UIS(40),controls,UI_INK);
        } else {
            char status[240];
            snprintf(status,sizeof status,"%s",TutorialHint());
            UiTrimSmallText(status,winW*3/5-UIS(20));
            DrawTextSmallLiteralWin(x-TextSmallLiteralWidth(status)/2,y+UIS(47),status,UI_INK);
        }
        return;
    }
    if (!guideMode) {
        if(isMapOpen || TacticalPanelOpen() || Tact256WheelOpen() || exitChoiceOpen)return;
        int station=(air.phase || PracticeAtrium259())?-1:TrainingStationAt(posX,posY),drill=PracticeDrillActive256();
        int x=winW/2,top=UiWalletBottom()+4,right=winW-UIS(12),pad=6;
        if(air.phase && top<winH/6)top=winH/6;
        int width=right-x-2*pad;
        const char *rows[4];int n=0;
        char tier[96],tools[128];
        if(CanityRules256Active()){
            static const char *const numerals[]={"I","II","III","IV"};
            int tierIndex=Sys256TrainingTierOverride();
            snprintf(tier,sizeof tier,Tr("%sSIMULATED THREAT %s   /   %s%s","%s模拟威胁 %s   /   %s%s"),
                LoopGameplayKeyBound(0x75)?"":"F6  ",numerals[(unsigned)tierIndex<4?tierIndex:0],
                LoopGameplayKeyBound(0x76)?"":"F7  ",Sys256TrainingCfg()->aiPaused?Tr("Resume AI","恢复行动"):Tr("Pause AI","暂停行动"));
            rows[n++]=tier;
            snprintf(tools,sizeof tools,"%s%s%s%s",LoopGameplayKeyBound(VK_F9)?"":"F9  ",
                drill?Sys256TrainingDrillName(Sys256TrainingCfg()->activeDrill):Tr("Drill","情境"),
                LoopGameplayKeyBound(VK_F10)?"":"   /   F10  ",LoopGameplayKeyBound(VK_F10)?"":Tr("Change role","切换角色"));
            rows[n++]=tools;
            if(drill)rows[n++]=PracticeDrillPrompt256();
        }
        if(station>=0)rows[n++]=TrainingStationText(station);
        if(!n)return;
        int scale=UiReadScale(),height;
        for(;;){
            height=pad;
            for(int i=0;i<n;i++)height+=UiReadingHeight(rows[i],width,scale)+pad;
            if(scale==1 || height<winH/4)break;
            --scale;
        }
        BlendRectWin(x,top,right,top+height,UI_BG_PANEL,.94f);
        UiTrack(x,top,right-x,height,"practice controls");
        int y=top+pad;
        for(int i=0;i<n;i++){
            int h=UiReadingHeight(rows[i],width,scale);
            UiReadingAt((RECT){x+pad,y,right-pad,y+h},rows[i],i?UI_INK:UI_ACCENT,scale);
            y+=h+pad;
        }
        return;
    }
    const int top=UiWalletBottom(),pad=UIS(9),gap=UIS(4);
    const char *objective=TutorialObjective(),*hint=TutorialHint();
    const char *assist=LoopGameplayKeyBound('B')?"":TutorialNeedsHelp()
        ? Tr("STUCK? B: PRACTICE ARENA", "卡住了？按 B 进入自由训练场")
        : Tr("B: PRACTICE ARENA","B：自由训练场");
    char heading[64];
    snprintf(heading,sizeof heading,Tr("COURSE %d/%d","课程 %d/%d"),TutorialStepNumber(),TutorialStepTotal());
    int w=winW*48/100;
    if(w>UIS(500))w=UIS(500);
    int width=w-2*pad;
    if(UiDossierMeasure(hint,width)>winH/5 || TextMediumLiteralWidth(objective)>width) {
        w=winW*70/100;
        width=w-2*pad;
    }
    if(UiDossierMeasure(hint,width)>winH*28/100) {
        w=winW*85/100;
        width=w-2*pad;
    }
    const int x=winW-w-UIS(12);
    const int y=top+pad;
    const int headingEnd=y+UiDossierMeasure(heading,width);
    const int objectiveEnd=headingEnd+gap+UiDossierMeasure(objective,width);
    const int hintEnd=objectiveEnd+gap+UiDossierMeasure(hint,width);
    const int assistEnd=hintEnd+gap+UiDossierMeasure(assist,width);
    const int bottom=assistEnd+pad;
    if(UiFieldCombine())UiFieldPlate(x,top,x+w,bottom,1);
    else {BlendRectWin(x,top,x+w,bottom,UI_BG_PANEL,.96f);FrameRectWin(x,top,x+w,bottom,UI_EDGE_HOT,1,1);}
    UiTrack(x,top,w,bottom-top,"training objective card");
    UiDossierText(heading,x+pad,y,width,headingEnd,UI_ACCENT);
    UiDossierText(objective,x+pad,headingEnd+gap,width,objectiveEnd,UI_INK_TITLE);
    UiDossierText(hint,x+pad,objectiveEnd+gap,width,hintEnd,UI_INK);
    UiDossierText(assist,x+pad,hintEnd+gap,width,assistEnd,UI_INFO);
    float tx,ty;TutorialTarget(&tx,&ty);
    guidedLessonBottom=DrawLessonMarker(tx,ty,x,bottom);
}

void DrawSaveStatusBanner(void) {
    const int recovery = g_saveState != 2 && SaveRecoveredFromBackup() &&
        (currentState == STATE_MAIN_MENU || currentState == STATE_PAUSED);
    if (g_saveState != 2 && !recovery) return;
    /* v3.0：**不在菜单/安全屋里显示** ——
       用户截图：这条红色横幅横穿 SHOP/BENCH/TREE/REST 四页底部，
       还写着 "TRIED: <本机绝对路径>"，
       第一眼让人以为存档废了。
       现在只在游戏中（PLAYING/PAUSED）提示，且**不显示路径和错误码**。 */
    if (currentState != STATE_PLAYING && currentState != STATE_PAUSED &&
        currentState != STATE_MAIN_MENU && currentState != STATE_SETTINGS &&
        currentState != STATE_GAMEOVER) return;
    int th = TextHeightWin();
    int h = th + th / 2;
    /* v3.0 **BUG 修复**：原来 msg 指向字符串字面量，直接传给 ClampRowText，
       而 ClampRowText 内部会 `buf[k] = 0;` / `buf[n] = '.';` ——
       往 .rdata 段里写，触发访问违例（程序直接消失）。
       只要文字超宽需要截断就会命中，窗口一窄必崩。
       现在用可写缓冲区。 */
    static char msg[160];
    const char *notice=recovery?
        Tr("LOADED AN EARLIER BACKUP SAVE", "已恢复较早的备份存档"):
        currentState==STATE_GAMEOVER && BankSettlementPending()?
        Tr("SETTLEMENT NOT SAVED / PRESS ENTER TO RETRY","结算尚未保存，按 Enter 重试"):
        g_saveError==SAVE_ERR_SLOT_CHOICE?
        Tr("SLOT SELECTION SAVED FOR THIS SESSION ONLY","存档槽切换仅在本次运行有效"):
        g_saveError==SAVE_ERR_FUTURE_BLOB?
        Tr("NEWER SAVE VERSION / USE A NEWER GAME","存档来自更新版本，请升级游戏"):
        g_saveError==SAVE_ERR_SCHEMA?
        Tr("SAVE NEEDS A NEWER VERSION / READ-ONLY","存档需要更新版本，已设为只读"):
        g_saveError==SAVE_ERR_EVENT?
        Tr("EVENT DATA DAMAGED / SAVE READ-ONLY","存档的事件数据损坏，已设为只读"):
        g_saveError==SAVE_ERR_RETIRED_STORY?
        Tr("LEGACY STORY ARCHIVE COULD NOT BE SAVED","旧剧情归档无法保存，原档已保护"):
        Tr("SAVE FAILED / PROGRESS ONLY LASTS THIS SESSION","存档写入失败，进度只在本次运行有效");
    snprintf(msg,sizeof msg,"%s",notice);
    ClampRowText(msg, winW - UIS(20));

    /* v2.9：挪到屏幕**底部** —— 原来钉在最顶上，把安全屋的页签整行盖住了
       （用户截图：SAVE FAILED 压在 SHOP/BENCH/TREE/REST 上）。 */
    int by0 = winH - h - th - UIS(4);
    BlendRectWin(0, by0, winW, by0 + h, recovery ? 0x00221900u : 0x00240000u, 1.0f);
    BlendRectWin(0, by0, winW, by0 + UIS(2), recovery ? 0x00AA8020u : 0x00C03030u, 0.95f);
    DrawTextCenterWin(winW / 2, by0 + (h - th) / 2, msg, recovery ? 0x00FFE2A0u : 0x00FF9090u);

    /* v3.0：**删掉路径行** —— 玩家不需要看到本机路径这种调试信息。
       要定位问题看 g_saveErrAll 就够了。 */
}

void UiShowActionError(const char* message){
    snprintf(toast.message, sizeof(toast.message), "%s", message ? message : "");
    toast.until=PlatNow()+4;
}

/* Keep the transaction in a short, dedicated right-hand HUD card. A purchase
 * must stay legible in a chase and must never overwrite the left status list. */
typedef struct { char text[72]; const char *tail; } RescueCardLine;
static int RescueCardLines(const Plan20RescueCard *card,RescueCardLine lines[4]){
    const char *detail=NULL;
    if(card->kind==P20_RESCUE_CONFIRM){
        int chord=0;
        for(int i=0;i<ACT_COUNT;++i)if(g_bindings[i]==P20_RESCUE_KEY){chord=1;break;}
        const char *key=chord?"SHIFT+F8":"F8";
        unsigned tenths=(card->remainingMs+99)/100;
        snprintf(lines[0].text,72,"%s",Tr("CONFIRM RESCUE","确认救急"));
        snprintf(lines[1].text,72,"%d",card->cost);
        lines[1].tail=Tr("CARRIED GOLD","携带金币");
        snprintf(lines[2].text,72,Tr("UP TO +%d SANITY","最多恢复 %d 理智"),card->gain);
        snprintf(lines[3].text,72,Tr("%s AGAIN  %u.%us","再按 %s  %u.%u 秒"),key,tenths/10,tenths%10);
        return 4;
    }
    if(card->kind==P20_RESCUE_USED){
        snprintf(lines[0].text,72,"%s",Tr("RESCUE USED","救急成功"));
        snprintf(lines[1].text,72,"-%d",card->cost);
        snprintf(lines[2].text,72,"%s",Tr("CARRIED GOLD SPENT","已扣携带金币"));
        snprintf(lines[3].text,72,"%s",Tr("BANK UNCHANGED","银行余额未变"));
        return 4;
    }
    if(card->kind==P20_RESCUE_FLOOR_USED)detail=Tr("USED THIS FLOOR","本层已用过");
    else if(card->kind==P20_RESCUE_COOLDOWN)detail=Tr("COOLING DOWN","正在冷却");
    else if(card->kind==P20_RESCUE_LOW_SANITY)detail=Tr("NEED SANITY < 30","需要理智低于 30");
    snprintf(lines[0].text,72,"%s",Tr("ACTIVE RESCUE","主动救急"));
    if(detail)snprintf(lines[1].text,72,"%s",detail);
    else {
        snprintf(lines[1].text,72,Tr("NEED %d","需要 %d"),card->cost);
        lines[1].tail=Tr("CARRIED GOLD","携带金币");
    }
    return 2;
}

static int RescueGlyphWidth(const char *text,int small){
    if(!small)return TextMediumLiteralWidth(text);
    int rw=renderW>0?renderW:1;
    return (TextSmallLiteralWidth(text)*winW+rw-1)/rw;
}

static int RescueLinesWidth(const RescueCardLine *lines,int count,int small,int gap){
    int width=0;
    for(int i=0;i<count;++i){
        int w=RescueGlyphWidth(lines[i].text,small);
        if(lines[i].tail)w+=gap+RescueGlyphWidth(lines[i].tail,small);
        if(w>width)width=w;
    }
    return width;
}

static void DrawRescueGlyphs(int x,int y,const char *text,unsigned color,int small,int h){
    if(small){DrawTextSmallLiteralWin(x,y,text,color);return;}
    DrawTextMediumLiteralWin(x,y,text,color);
    UiTrack(x,y,TextMediumLiteralWidth(text),h,text);
}

static int DrawRescueCard(void){
    Plan20RescueCard card;
    if(!Plan20GetRescueCard(PlatTicksMs(),&card) || settingsPopupOpen || winW<=0 || winH<=0)return 0;
    RescueCardLine lines[4]={0};
    int count=RescueCardLines(&card,lines),pad=UIS(10),gap=UIS(4),wordGap=UIS(8);
    int width=RescueLinesWidth(lines,count,0,wordGap);
    int h=TextMediumLiteralHeight(),small=0;
    if(width+3*pad>winW || 3*pad+count*h+(count-1)*gap>winH){
        /* Fallback only when medium text cannot fit the actual framebuffer. */
        int rh=renderH>0?renderH:1;
        small=1;width=RescueLinesWidth(lines,count,small,wordGap);
        h=(FONT_H*winH+rh-1)/rh;
    }
    width+=2*pad;
    int height=2*pad+count*h+(count-1)*gap;
    int x=winW-pad-width,y=winH*36/100;
    if(x<pad)x=pad;
    /* The natural anchor already avoids SLOWED. Where possible also avoid
     * right-hand inventory, route hints, and other tracked HUD elements. */
    int placed;
    if(UiFindFreeBand(x,y,width,height,winH-pad,&placed))y=placed;
    if(y+height>winH-pad)y=winH-pad-height;
    unsigned accent=card.kind==P20_RESCUE_CONFIRM?UI_GOLD:
                    /* A kind of transaction. Do not turn a success blood-red at tier IV. */
                    card.kind==P20_RESCUE_USED?0x0092dcb3u:UI_INK;
    BlendRectWin(x,y,x+width,y+height,UI_FIELD_BG,1.0f);
    FrameRectWin(x,y,x+width,y+height,accent,.95f,2);
    for(int i=0;i<count;++i){
        int rowY=y+pad+i*(h+gap);
        unsigned color=(i==0 || (i==3 && card.kind==P20_RESCUE_CONFIRM))?accent:UI_INK_TITLE;
        /* Literal text and an opaque background keep this transactional UI
         * independent of translation re-entry and always high-contrast. The
         * amount and currency label are separate so the generic renderer's
         * contextual GOLD recolor cannot override the intended foreground. */
        DrawRescueGlyphs(x+pad,rowY,lines[i].text,color,small,h);
        if(lines[i].tail)DrawRescueGlyphs(x+pad+RescueGlyphWidth(lines[i].text,small)+wordGap,
                                       rowY,lines[i].tail,color,small,h);
    }
    return 1;
}

void DrawPickupToast(void) {
    /* 锁盘打开时不画任何拾取/藏身 toast；它原来画在锁盘之后，
       会和锁盘底部说明文字直接叠在一起。 */
    /* The rhythm panel owns the same center area while a chart is active. */
    if(currentState==STATE_PLAYING && (lockActive || calibActive || TacticalPanelOpen() ||
        Tact256WheelOpen() || (isMapOpen && mapFullScreen) || (guideMode && tutorialDone))){
        HintCancelAction();
        return;
    }
    if (lockActive || calibActive) return;
    if (DrawRescueCard()) return;
    const char *radio=ProtocolRadioLine();
    if (radio && currentState==STATE_PLAYING && !calibActive && !isMapOpen && !TacticalPanelOpen()) {
        const int pad=UIS(8);
        int w=winW*58/100;
        if(UiDossierMeasure(radio,w-2*pad)>winH/6)w=winW*76/100;
        const int height=UiDossierMeasure(radio,w-2*pad)+2*pad;
        int x=(winW-w)/2,y=winH*62/100,freeY;
        /* Both rendering paths reserve the lower subtitle band first. */
        if(UiFindFreeBand(x,y,w,height,winH-UIS(8),&freeY) ||
           UiFindFreeBand(x,winH/4,w,height,winH/2,&freeY))y=freeY;
        if(y+height>winH-UIS(6))y=winH-UIS(6)-height;
        if(y<0)y=0;
        if(UiFieldCombine()) {
            UiFieldPlate(x,y,x+w,y+height,1);
        }else{
            BlendRectWin(x,y,x+w,y+height,UI_BG_PANEL,.97f);
            FrameRectWin(x,y,x+w,y+height,UI_EDGE,.85f,1);
        }
        UiTrack(x,y,w,height,"radio caption");
        UiDossierText(radio,x+pad,y+pad,w-2*pad,y+height-pad,UI_GOLD);
        return;
    }
    if(toast.message[0] && PlatNow()<toast.until &&
       (currentState==STATE_PLAYING || currentState==STATE_SAFEHOUSE || currentState==STATE_SETTINGS ||
        currentState==STATE_PAUSED || currentState==STATE_BANK)){
        int width=DrawTextSmallWidth(toast.message),x=(winW-width)/2,y=UIS(90);
        BlendRectWin(x-UIS(8),y-UIS(4),x+width+UIS(8),y+FONT_H+UIS(7),UI_BG_PANEL,.95f);
        DrawTextSmallWin(x,y,toast.message,0x00FF7060u);return;
    }




    if (!pickupMsg || pickupMsgTimer <= 0.0f) return;
    if(currentState==STATE_PLAYING && !PracticeDrillActive256() && MonsterChaseActive())return;
    if(AchievementReceiptVisible()){
        if(currentState!=STATE_PLAYING || hiddenIn>=0 || isMapOpen)return;
        int y=winH*26/100,h=UiReadHeight()+8,x=winW/4,freeY;
        if(!UiFindFreeBand(x,y,winW-2*x,h,winH*43/100,&freeY))return;
        BlendRectWin(x,freeY,winW-x,freeY+h,UI_BG_PANEL,.93f);
        UiFitSettingLine((RECT){x+4,freeY+3,winW-x-4,freeY+h-3},pickupMsg,UI_GOLD,0);
        return;
    }

    /* ===== v2.4.52 **只在游玩中显示** =====
       用户截图：暂停菜单上浮着一行 "AT THE EXIT: LEAVE, OR GO DEEPER."
       —— 那是上一帧的事件提示，因为 toast 画在帧末（所有图层之上），
       暂停菜单先画、toast 后画，于是压在菜单上。
       现在非游玩状态直接不画。 */
    if (currentState != STATE_PLAYING && currentState != STATE_SAFEHOUSE) return;
    if(currentState==STATE_SAFEHOUSE){
        int width=DrawTextSmallWidth(pickupMsg);
        int x=(winW-width)/2,y=UIS(82);
        BlendRectWin(x-UIS(8),y-UIS(4),x+width+UIS(8),y+FONT_H+UIS(7),UI_BG_PANEL,.94f);
        DrawTextSmallWin(x,y,pickupMsg,UI_ACCENT);return;
    }

    /* ===== v2.4.53 **模态面板打开时不画 toast** =====
       用户截图：出口二选一面板上，toast 的 "AT THE EXIT: LEAVE, OR GO DEEPER."
       和面板标题 "THE EXIT IS OPEN" 叠在一起。
       按 art_direction.h 铁律十三：**事件提示不该和功能 UI 抢同一块区域**。
       模态面板打开时它是最重要的东西，其他提示一律让路。 */
    {

        if (exitChoiceOpen) return;
        if (settingsPopupOpen) return;
    }

    int tw = TextWidthWin(pickupMsg);
    int tx = (winW - tw) / 2;
    int ty;

    if (hiddenIn >= 0) {
        /* v2.4.26：**躲藏时用小号字，贴在最左下角** ——
           用户两次反馈：先压到方框下沿，字号又太大。
           现在：scale=1 的小字 + 左对齐 x=20 + y 贴状态面板上方，
           画的宽度按小号字重新算，绝不会伸到中间的方框里。 */
        int sw2 = DrawTextSmallWidth(pickupMsg);
        int shH = FONT_H + 2;
        tx = UIS(16);
        /* v2.4.27：**再往上挪 70** ——
           原来 y = winH-150 正好压在左下状态面板的上边框上
           （用户截图：黄框和 SANITY 面板贴在一起）。
           面板顶大约在 winH-160，留出 30 的空隙。 */
        ty = winH - UIS(220);
        if (ty < UIS(120)) ty = UIS(120);
        BlendRectWin(tx - UIS(4), ty - UIS(3), tx + sw2 + UIS(4), ty + shH + UIS(3),
                     0x00101010u, 0.80f);
        FrameRectWin(tx - UIS(4), ty - UIS(3), tx + sw2 + UIS(4), ty + shH + UIS(3),
                     0x00E8E060u, 0.55f, 1);
        DrawTextSmallWin(tx, ty, pickupMsg, 0x00F0E870u);
        return;
    } else {
        /* ================================================================
         * 2026-11-08（实机反馈）：**播报行压住 BOOST**
         * ----------------------------------------------------------------
         * 原来写死 ty = UIS(150)，而左上角第 5 行（BOOST）在 130..154 ——
         * 实测截图里 `THREAT: SOUND HUNTER…` 正好盖在 `BOOST +50%` 上。
         *
         * 现在按"最满 6 行"算出 HUD 区块下沿，再往下让 10px。
         * 同时：太长就降级成小号字（原来是直接画出去被窗口裁掉）。
         * ================================================================ */
        int hudBottom = UIS(18) + 6 * (TextHeightWin() + UIS(4));
        ty = hudBottom + UIS(10);
        if (ty < TextHeightWin() * 6) ty = TextHeightWin() * 6;
    }

    /* 2026-11-08：判据必须对**渲染缓冲**（renderW），不是窗口宽 ——
       文字是按窗口尺度排的，画进缓冲就溢出。实测 1280 窗口 / 800 缓冲下，
       `tw=992` 对 winW 判"不长"，但画出来右边被切掉一截。 */
    if(trainingMode && guideMode && !tutorialDone && guidedLessonBottom>0) {
        const int clear=guidedLessonBottom+UIS(8);
        const int inkH=(TextHeightWin()*winH+renderH-1)/(renderH>0?renderH:1);
        if(clear+inkH+UIS(8)>winH)return;
        if(ty<clear)ty=clear;
    }
    if (tw > renderW - 40) {
        /* 太长：小号字重算宽度并居中，绝不画到窗口外 */
        int sw3 = DrawTextSmallWidth(pickupMsg);
        int tx3 = (winW - sw3) / 2;
        if (tx3 < UIS(8)) tx3 = UIS(8);
        DrawTextSmallWin(tx3, ty, pickupMsg, 0x00F0E870u);
    } else {
        DrawTextWin(tx, ty, pickupMsg, 0x00E8E060u);
    }
}

void UiDrawRoomHint(void) {
    if (currentState!=STATE_PLAYING || !RoomThemeGuideVisible() || Tact256WheelOpen() || calibActive ||
        lockActive || exitChoiceOpen || (isMapOpen && mapFullScreen) || TacticalPanelOpen()) return;
    int pad=UIS(8),x=UIS(20),y=0;
    int width=winW*48/100;
    if (width>UIS(420)) width=UIS(420);
    int font=TextMediumLiteralHeight(),rowH=font+UIS(8);
    int top=UIS(18)+3*(TextHeightWin()+UIS(4)),bottom=winH-UIS(80);
    int compact=!roomTheme.guideExpanded;
    int atCenter=hoverKind==4 && hoverIndex==0;
    if(atCenter)compact=0;
    int height=font+3*rowH+4*(FONT_H+pad)+pad;
    if (!compact && !UiFindFreeBand(x,top,width,height,bottom,&y)) compact=1;
    if (compact) {
        height=2*FONT_H+3*pad;
        if (!UiFindFreeBand(x,top,width,height,winH-UIS(28),&y)) y=top;
    }
    BlendRectWin(x,y,x+width,y+height,UI_BG_PANEL,.65f);
    FrameRectWin(x,y,x+width,y+height,UI_EDGE,.8f,1);
    char line[384];
    const char *name=Env256IsFinalContainmentFloor(currentLevel)?Tr("FINAL CONTAINMENT","最终收容区"):RoomThemeName(roomTheme.theme,g_lang==LANG_ZH);
    const char *key=VkName(g_bindings[ACT_INTERACT]);
    const char *notice=RoomThemeNotification();
    if (compact) {
        const char *hint=atCenter?RoomThemeNextStep():roomTheme.guideExpanded?Tr("X  COLLAPSE GUIDE","按 X 收起引导"):
            Tr("X  EXPAND GUIDE","按 X 展开引导");
        UiDossierText(hint,x+pad,y+pad,width-2*pad,y+height,UI_ACCENT);
        snprintf(line,sizeof line,"%s / %s",name,atCenter?RoomThemeInstruction():notice[0]?notice:RoomThemeNextStep());
        UiTrimSmallText(line,width-2*pad);
        DrawTextSmallLiteralWin(x+pad,y+2*pad+FONT_H,line,UI_INK);
        return;
    }
    int yy=y+pad;
    snprintf(line,sizeof line,"%s   [%s]",name,Tr("X: COLLAPSE","按 X 收起"));
    UiTrimSmallText(line,width-2*pad);
    DrawTextSmallLiteralWin(x+pad,yy,line,UI_ACCENT);
    yy+=FONT_H+pad;
    for (int step=0;step<3;step++,yy+=rowH) {
        const char *label;float done;int alternate;
        RoomThemeGuideStep(step,&label,&done,&alternate);
        snprintf(line,sizeof line,"%d. %s%s",step+1,label,alternate?Tr(" (optional)","（备选）"):"");
        UiTrimSmallText(line,width-2*pad);
        DrawTextSmallLiteralWin(x+pad,yy,line,alternate?UI_INK_DIM:UI_INK);
        UiBar(x+pad,yy+rowH-UIS(6),width-2*pad,UIS(4),done,UI_BG_ROW,done>=1?UI_OK:UI_ACCENT);
    }
    if (roomTheme.spent) snprintf(line,sizeof line,"%s",Tr("ACTIVATED / ONCE PER FLOOR","装置已启动，本层不可重复使用"));
    else snprintf(line,sizeof line,Tr("NEXT: %s / HOLD %s","下一步：%s / 长按 %s"),RoomThemeNextStep(),key);
    yy=UiDossierText(line,x+pad,yy,width-2*pad,y+height-pad,UI_ACCENT)+pad;
    UiDossierText(atCenter?RoomThemeInstruction():notice[0]?notice:RoomThemeInstruction(),x+pad,yy,width-2*pad,y+height-pad,UI_INK);
}
/* Important short HUD alerts should use the native readable glyph atlas, not
 * a scaled-up 12px render or the window-size-independent Small default. */
typedef struct {
    char lines[4][96];
    int count,width;
} ThreatAlertLines;

static int AlertGlyphScale(void) {
    /* Choose a perceived size in window coordinates, quantize to the nearest
     * pre-rasterized glyph size, and measure using the actual framebuffer. */
    const int target=winH/40<24?24:winH/40;
    int scale=(target*renderH+FONT_H*winH/2)/(FONT_H*winH);
    return scale<1?1:scale>4?4:scale;
}

static int AlertLineWidth(const char *text,int scale) {
    return ((TextSmallLiteralWidth(text)-2)*scale*winW+renderW-1)/renderW;
}

static int BreakThreatAlert(const char *text,int scale,int maxWidth,ThreatAlertLines *out) {
    out->count=out->width=0;
    while(*text && out->count<(int)(sizeof out->lines/sizeof out->lines[0])) {
        char *line=out->lines[out->count];
        const char *end=text,*fit=text,*space=NULL;
        while(*end && *end!='\n') {
            const char *next=end;
            CjkDecodeOne(&next);
            if(next-text>=(int)sizeof out->lines[0])break;
            memcpy(line+(end-text),end,(size_t)(next-end));
            line[next-text]=0;
            if(AlertLineWidth(line,scale)>maxWidth)break;
            if(*end==' ')space=end;
            fit=next;end=next;
        }
        if(fit==text)return 0;
        /* Prefer word boundaries; Chinese can wrap at a codepoint boundary. */
        if(*fit && *fit!=' ' && *fit!='\n' && space && space>text)fit=space;
        line[fit-text]=0;
        const int width=AlertLineWidth(line,scale);
        if(width>out->width)out->width=width;
        out->count++;
        text=fit;
        while(*text==' ')text++;
        if(*text=='\n')text++;
    }
    return !*text && out->count>0;
}

static int threatNoticeKind=0;
static double threatNoticeUntil=0;
void UiThreatNotice(int kind){threatNoticeKind=kind;threatNoticeUntil=g_timeSec+3.5;}
void UiDrawThreatNotice(void) {
    if(currentState==STATE_MAIN_MENU){threatNoticeKind=0;return;}
    if(currentState!=STATE_PLAYING || !threatNoticeKind || g_timeSec>threatNoticeUntil || calibActive || lockActive || exitChoiceOpen)return;
    if(winW<=0 || winH<=0 || renderW<=0 || renderH<=0)return;
    const char* message=threatNoticeKind==1?Tr("Something is coming.","有某种不明生物正在靠近。"):
        Tr("You have been targeted.","你已被守门人锁定。");

    const int margin=UIS(20),top=UIS(18)+TextHeightWin();
    const int maxWidth=winW*53/100;
    for(int scale=AlertGlyphScale();scale>0;scale--) {
        const int glyphH=(FONT_H*scale*winH+renderH-1)/renderH;
        const int padX=glyphH/2+3,padY=glyphH/4+3,gap=glyphH/5+1;
        ThreatAlertLines lines;
        if(!BreakThreatAlert(message,scale,maxWidth-2*padX,&lines))continue;
        const int width=lines.width+2*padX,height=2*padY+glyphH*lines.count+gap*(lines.count-1);
        const int anchors[]={winW-width-margin,margin,(winW-width)/2};
        int x=0,y=0,placed=0;
        /* In a short window the lesson may occupy most of the upper-right
           and the vitals the upper-left. Try the lower third as a second
           safe band, rather than silently dropping a time-critical warning. */
        for(int pass=0;pass<2 && !placed;pass++)for(int i=0;i<3;i++) {
            x=anchors[i];
            if(x<margin || x+width>winW-margin)continue;
            int start=pass?winH*65/100:top;
            const int end=pass?winH-UIS(5):winH/2;
            /* The card and marker reserve their actual rectangles. A tall
               lesson on the right must not block a free warning on the left. */
            if(UiFindFreeBand(x,start,width,height,end,&y)){placed=1;break;}
        }
        if(!placed)continue;
        if(UiFieldCombine()){
            UiFieldPlate(x,y,x+width,y+height,1);
            BlendRectWin(x,y,x+UIS(3),y+height,UI_FIELD_WARN,1);
        } else {
            BlendRectWin(x,y,x+width,y+height,UI_BG_PANEL,.97f);
            FrameRectWin(x,y,x+width,y+height,UI_DANGER,.92f,1);
        }
        UiTrack(x,y,width,height,"threat alert panel");
        for(int i=0;i<lines.count;i++)
            UiDrawLiteralAtScale(x+padX,y+padY+i*(glyphH+gap),lines.lines[i],UI_WARN,scale);
        return;
    }
}

/* Occlusion is applied over the scene, never over a shop or pause page.
   Keep the aperture visible during calibration, with only one set of hints. */
static void DrawCoverStatus(int oy1){
    char sSan[48], sBat[48], sSta[48];
    char l1[48], l2[32], l3[32];
    unsigned int c1, cSan, cBat, cSta;

    /* ---- 三条关键状态 ---- */
    {
        int sp = (int)(sanity*100.f/fmaxf(1.f,SanityMax())+.5f);
        if (sp < 0) sp = 0;
        if (sp > 100) sp = 100;
        sprintf(sSan, Tr("SANITY  %d%%", "理智  %d%%"), sp);
        cSan = (sp <= 25) ? 0x00FF5050u
             : (sp <= 50) ? 0x00FFA040u : 0x00E0E0E0u;
    }
    {
        float bmax = (float)BatteryMax();
        int bp = (bmax > 0.5f) ? (int)(battery / bmax * 100.0f + 0.5f) : 0;
        if (bp < 0) bp = 0;
        if (bp > 100) bp = 100;
        /* v3.3：**充电时给一行明确提示** ——
           藏身回电是新机制，光看数字缓慢上涨不够明确，
           直接在电量后面缀上实时速率。 */
        {

            float rr = HIDE_BATTERY_REGEN * (flashlightOn ? 0.5f : 1.0f);
            if (bp >= 100)
                sprintf(sBat, Tr("BATTERY  100%%  FULL",
                                 "电量  100%%  满"), 0);
            else
                sprintf(sBat, Tr("BATTERY  %d%%  +%.0f/s",
                                 "电量  %d%%  +%.0f/秒"), bp, rr);
        }
        cBat = (bp <= 15) ? 0x00FF5050u
             : (bp <= 35) ? 0x00FFA040u : 0x00E8D060u;
    }
    {
        float smax = StaminaMax();
        int tp = (smax > 0.5f) ? (int)(stamina / smax * 100.0f + 0.5f) : 0;
        if (tp < 0) tp = 0;
        if (tp > 100) tp = 100;
        sprintf(sSta, Tr("RUN  %d%%", "体力  %d%%"), tp);
        cSta = (tp <= 20) ? 0x00FF5050u : 0x0060E080u;
    }

    /* ---- 操作（一段话横排，省高度）---- */
    if (calibCooldown > 0.0f) {
        sprintf(l1, Tr("SPACE %ds", "空格 %d秒"),
                (int)(calibCooldown + 0.5f));
        c1 = 0x00808080u;
    } else {
        sprintf(l1, "%s", Tr("SPACE GAME", "空格 小游戏"));
        c1 = 0x0060FF90u;
    }
    sprintf(l2, "%s", Tr("T SHOP", "T 商店"));
    snprintf(l3,sizeof l3,Tr("%s OUT","%s 出去"),VkName(g_bindings[ACT_INTERACT]));

    int lh = TextHeightWin();
    int gap = UIS(3);
    int padX = UIS(12), padY = UIS(8);

    /* 宽度 = 状态列 与 操作行 里更宽的那个 */
    int bw = TextWidthWin(sSan);
    if (TextWidthWin(sBat) > bw) bw = TextWidthWin(sBat);
    if (TextWidthWin(sSta) > bw) bw = TextWidthWin(sSta);
    {
        int aw = TextWidthWin(l1) + UIS(12)
               + TextWidthWin(l2) + UIS(12)
               + TextWidthWin(l3);
        if (aw > bw) bw = aw;
    }
    bw += padX * 2;
    int bh = lh * 4 + gap * 3 + padY * 2;

    /* 位置：观察缝下沿之下；真放不下就贴底 */
    int bx = UIS(20);
    int by = oy1 + UIS(8);
    if (by + bh > winH - UIS(10)) by = winH - bh - UIS(10);
    if (by < UIS(8)) by = UIS(8);

    BlendRectWin(bx - UIS(2), by - UIS(2),
                 bx + bw + UIS(2), by + bh + UIS(2),
                 0x00000000u, 0.80f);
    BlendRectWin(bx, by, bx + bw, by + bh, 0x0014181Cu, 0.97f);
    FrameRectWin(bx, by, bx + bw, by + bh, 0x00706858u, 0.90f, 1);

    int ty2 = by + padY;
    DrawTextWin(bx + padX, ty2, sSan, cSan);
    DrawTextWin(bx + padX, ty2 + lh + gap, sBat, cBat);
    DrawTextWin(bx + padX, ty2 + (lh + gap) * 2, sSta, cSta);

    {
        int ty3 = ty2 + (lh + gap) * 3;
        int x3 = bx + padX;
        DrawTextWin(x3, ty3, l1, c1);
        x3 += TextWidthWin(l1) + UIS(12);
        DrawTextWin(x3, ty3, l2, 0x00D8C880u);
        x3 += TextWidthWin(l2) + UIS(12);
        DrawTextWin(x3, ty3, l3, 0x0090A0A8u);
    }
}

void UiDrawCover(void){
    if(hiddenIn<0 || currentState!=STATE_PLAYING)return;
    /* Match the cutout to the enclosure. Only the rim moves, never the camera. */
    int ow=winW*18/100,oh=winH*38/100;
    unsigned rim=0x506058;
    int arch=-1;
    float closure=1.f;
    if(CanityRules256Active() && hiddenIn<hideSpotCount){
        int tx=(int)hideSpots[hiddenIn].x,ty=(int)hideSpots[hiddenIn].y;
        int mat=themeId;
        if((unsigned)tx<MAP_WIDTH && (unsigned)ty<MAP_HEIGHT){
            const CellMeta *cell=&cellMeta[ty][tx];
            if((cell->roomId || (cell->flags&CELLFLAG_ROOMWALL)) && cell->themeId<THEME_COUNT)
                mat=cell->themeId;
        }
        arch=Env256HideArchetypeFor(mat,hiddenIn);
        static const unsigned rims[]={0x927257,0x657069,0x887754,0x83a39d,0x819589,0x746b61,0x986b45,0x713c39};
        static const int widths[]={21,16,27,24,49,18,17,23};
        static const int heights[]={32,43,24,29,15,39,36,30};
        rim=rims[arch];ow=winW*widths[arch]/100;oh=winH*heights[arch]/100;
        float u=Env256HideAnimProgress();
        closure=u*u*(3-2*u);
        ow+=(int)((winW-ow)*.42f*(1-closure));
        oh+=(int)((winH-oh)*.32f*(1-closure));
    }
    if(ow<90)ow=90;
    if(oh<60)oh=60;
    int ox0 = (winW - ow) / 2;
    int oy0 = (winH - oh) / 2;
    int ox1 = ox0 + ow;
    int oy1 = oy0 + oh;

    BlendRectWin(0, 0, ox0, winH, 0x00000000u, 0.94f);
    BlendRectWin(ox1, 0, winW, winH, 0x00000000u, 0.94f);
    BlendRectWin(ox0, 0, ox1, oy0, 0x00000000u, 0.94f);
    BlendRectWin(ox0, oy1, ox1, winH, 0x00000000u, 0.94f);

    /* 铁皮桶口：内圈阴影 + 外圈金属边 */
    FrameRectWin(ox0 - UIS(4), oy0 - UIS(4), ox1 + UIS(4), oy1 + UIS(4),
                 0x00182018u, 0.95f, UIS(5));
    FrameRectWin(ox0, oy0, ox1, oy1, rim, 0.9f, UIS(2));
    if(arch>=0){
        int lip=UIS(3)+(int)(UIS(5)*closure);
        for(int j=0;j<2;j++){
            int edge=j?ox1-lip:ox0;
            BlendRectWin(edge,oy0,edge+lip,oy1,rim,.42f);
            for(int i=1;i<5;i++){
                int yy=oy0+i*oh/5;
                BlendRectWin(edge,yy,edge+lip,yy+UIS(3),0x100f0e,.77f);
            }
        }
        if(arch==HIDE_ARCH_POWER_BAY || arch==HIDE_ARCH_STORAGE_LOCKER){
            for(int j=1;j<=2;j++){
                int yy=oy0+j*oh/3;
                BlendRectWin(ox0,yy,ox1,yy+UIS(3),0x101615,.85f);
                BlendRectWin(ox0,yy,ox1,yy+1,rim,.72f);
            }
        }else if(arch==HIDE_ARCH_FLESH_CAVITY){
            for(int j=0;j<18;j++){
                int left=ox0+ow*j/18,right=ox0+ow*(j+1)/18;
                int depth=UIS(5)+oh*((j*7)%11)/100;
                BlendRectWin(left,oy0,right,oy0+depth,0x481f24,.76f);
                BlendRectWin(left,oy1-depth/2,right,oy1,0x36191c,.8f);
            }
        }
    }
    BlendRectWin(ox0, oy0, ox1, oy0 + UIS(8), 0x00000000u, 0.55f);
    BlendRectWin(ox0, oy1 - UIS(10), ox1, oy1, 0x00000000u, 0.45f);
    if(!calibActive)DrawCoverStatus(oy1);
}
