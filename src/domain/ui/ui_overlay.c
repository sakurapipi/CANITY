#include "vertical258.h"
#include "field_p4.h"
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

/* An existing gameplay Tab hold is the minimap: do not steal it. F4 is
   offered only when unbound. Touch/pointer users can use the same header. */
static int trainOpen,trainRow,trainList7,trainPick7;
static RECT drillHit7[TRAIN_DRILL_COUNT+2];
static RECT trainHeader,trainHit[6];
static int trainEligible(void){
    return currentState==STATE_PLAYING && trainingMode && !guideMode &&
        !lockActive && !calibActive && !exitChoiceOpen && !isMapOpen &&
        !TacticalPanelOpen() && !Tact256WheelOpen() && !ProtocolCinematicActive();
}
int UiTrainingControlsActive(void){
    if(!trainEligible())trainOpen=0;
    return trainOpen;
}
static void trainToggle(void){
    trainOpen=!trainOpen;trainRow=0;trainList7=0;ForceCursor(trainOpen);firstMouseMove=1;uiDirty=1;
}
static void chooseDrill7(int i){
    if(i==TRAIN_DRILL_COUNT+1){trainList7=0;uiDirty=1;return;}
    trainToggle();PracticeDrillStart256(i==TRAIN_DRILL_COUNT?-1:i);
}
static void trainChoose(int row){
    SysTrainingConfig *cfg=Sys256TrainingCfg();
    if(row==0)cfg->tierOverride=(cfg->tierOverride+1)%4;
    if(row==1)cfg->aiPaused=!cfg->aiPaused;
    if(row==2){trainList7=1;trainPick7=cfg->activeDrill<0?0:cfg->activeDrill;}
    if(row==3){int d=cfg->activeDrill;trainToggle();PracticeDrillStart256(d);}
    if(row==4){protocolRun.role=(protocolRun.role+1)%4;cfg->roleId=protocolRun.role;ProtocolFloorReset();protocolRun.cooldown=0;}
    if(row==5)trainToggle();
    uiDirty=1;
}
int UiTrainingControlsKey(int vk,int repeat){
    if(!trainEligible())return 0;
    if(vk==0x73 && !LoopGameplayKeyBound(vk)){if(!repeat)trainToggle();return 1;}
    if(!UiTrainingControlsActive())return 0;
    if(trainList7){
        int n=TRAIN_DRILL_COUNT+2;
        if(!repeat){
            if(vk==VK_ESCAPE)trainList7=0;
            else if(vk==VK_RETURN || vk==VK_SPACE)chooseDrill7(trainPick7);
            else trainPick7=(trainPick7+n+(vk==VK_DOWN?2:vk==VK_UP?-2:vk==VK_LEFT?-1:vk==VK_RIGHT?1:0))%n;
            uiDirty=1;
        }
        return 1;
    }
    if(vk==VK_ESCAPE){if(!repeat)trainToggle();return 1;}
    if(vk==VK_UP || vk==VK_DOWN){if(!repeat)trainRow=(trainRow+(vk==VK_DOWN?1:5))%6;return 1;}
    if(vk==VK_RETURN || vk==VK_SPACE){if(!repeat)trainChoose(trainRow);return 1;}
    return 0;
}
int UiTrainingControlsClick(int x,int y){
    if(!trainEligible())return 0;
    if(x>=trainHeader.left && x<trainHeader.right && y>=trainHeader.top && y<trainHeader.bottom){trainToggle();return 1;}
    if(!trainOpen)return 0;
    if(trainList7){
        for(int i=0;i<TRAIN_DRILL_COUNT+2;i++){
            RECT b=drillHit7[i];
            if(x>=b.left && x<b.right && y>=b.top && y<b.bottom){chooseDrill7(i);break;}
        }
        return 1;
    }
    for(int i=0;i<6;i++)if(x>=trainHit[i].left && x<trainHit[i].right &&
        y>=trainHit[i].top && y<trainHit[i].bottom){trainRow=i;trainChoose(i);break;}
    return 1;
}
static void DrawTrainingControls(int x,int y,int right){
    const int h=UiReadHeight()+UIS(10),pad=UIS(5);
    trainHeader=(RECT){x,y,right,y+h};
    const char *title=LoopGameplayKeyBound(0x73)?Tr("Training Controls","训练控制"):
        Tr("F4 / Training Controls","F4 / 训练控制");
    BlendRectWin(x,y,right,y+h,UI_BG_PANEL,.95f);UiFitSettingLine(trainHeader,title,UI_ACCENT,0);
    if(!UiTrainingControlsActive())return;
    if(trainList7){
        int n=TRAIN_DRILL_COUNT+2,cols=2,w=(right-x)/cols;
        int dy=(winH-y-h-pad)/((n+1)/2);if(dy>h+2)dy=h+2;
        for(int i=0;i<n;i++){
            int l=x+(i%cols)*w,t=y+h+1+dy*(i/cols);
            RECT box={l,t,l+w-2,t+dy-2};drillHit7[i]=box;
            const char *label=i==TRAIN_DRILL_COUNT?Tr("Free range / reset","重置自由训练场"):
                i>TRAIN_DRILL_COUNT?Tr("Back","返回"):Sys256TrainingDrillName(i);
            BlendRectWin(l,t,box.right,box.bottom,i==trainPick7?0x37434a:UI_BG_PANEL,.98f);
            box.left+=pad;box.right-=pad;
            UiFitSettingLine(box,label,i==trainPick7?UI_ACCENT:UI_INK,0);
        }
        return;
    }
    static const char*const labels[6][2]={{"Equipment: threat tier","设备：模拟威胁"},{"Freeze / resume AI","暂停或恢复行动"},
        {"Choose drill / free range","选择专项 / 自由训练场"},{"Reset this exercise","重置当前练习"},{"Change role","更换角色"},{"Return to practice","返回训练"}};
    for(int i=0;i<6;i++){
        y+=h+1;trainHit[i]=(RECT){x,y,right,y+h};
        BlendRectWin(x,y,right,y+h,i==trainRow?0x37434a:UI_BG_PANEL,.97f);
        UiFitSettingLine((RECT){x+pad,y,right-pad,y+h},Tr(labels[i][0],labels[i][1]),i==trainRow?UI_ACCENT:UI_INK,-1);
    }
    const char *goal=PracticeDrillActive256()?PracticeDrillPrompt256():NULL;
    if(!goal || !*goal){int station=TrainingStationAt(posX,posY);
        goal=station>=0?TrainingStationText(station):Tr("Select a drill or visit a practice station.","选择一个演示，或前往练习设备。");}
    int width=right-x-2*pad,sc=UiReadScale(),lineH=UiReadingHeight(goal,width,sc);
    y+=h+pad;
    while(sc>1 && y+lineH+2*pad>winH-UIS(14))lineH=UiReadingHeight(goal,width,--sc);
    if(y+lineH+2*pad<=winH-UIS(14)){
        BlendRectWin(x,y,right,y+lineH+2*pad,UI_BG_PANEL,.96f);
        UiReadingAt((RECT){x+pad,y+pad,right-pad,y+pad+lineH},goal,UI_INK,sc);
    }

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
        int compact=winH<=720&&(air.phase||PracticeAtrium259());
        if(compact){
            /* Keep the map's north row clear, including the camera-free flat cabin. */
            int unit=winH/8;if(unit>winW/12)unit=winW/12;
            x=winW/2+unit*5/2;
            top=UiWalletBottom()+4;
        }else if(air.phase && top<winH/6)top=winH/6;
        DrawTrainingControls(x,top,right);
        if(UiTrainingControlsActive())return;
        top=trainHeader.bottom+2;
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
        if(compact&&n>=2&&!PlatKeyDown(VK_SHIFT)){
            n=0;
            if(drill)rows[n++]=PracticeDrillPrompt256();
            else if(station>=0)rows[n++]=TrainingStationText(station);
            rows[n++]=Tr("Hold Shift: controls","按住 Shift：查看操作");
        }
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
    Plan20RescueCard card={0}; int live=0,cost=0,gain=0; float progress=0.f;
    if(settingsPopupOpen || winW<=0 || winH<=0)return 0;
    RescueCardLine lines[4]={0};
    int count=0,pad=UIS(10),gap=UIS(4),wordGap=UIS(8);
    if(Plan20GetRescueCard(PlatTicksMs(),&card))count=RescueCardLines(&card,lines);
    else if(Plan20PawnHint(&cost,&gain,&progress)){
        live=1;
        snprintf(lines[0].text,72,Tr("HOLD %s: PAWN / 0.6s","按住 %s 典当 / 0.6秒"),VkName(g_bindings[ACT_PAWN]));
        snprintf(lines[1].text,72,Tr("%d GOLD / +%d SANITY","%d金币 / +%d理智"),cost,gain);
        if(!WalletCanPayRun(cost)){
            snprintf(lines[2].text,72,"%s",Tr("NOT ENOUGH CARRIED GOLD","携带金币不足"));count=3;
        }else count=2;
    }else return 0;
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
    unsigned accent=live||card.kind==P20_RESCUE_CONFIRM?UI_GOLD:
                    /* A kind of transaction. Do not turn a success blood-red at tier IV. */
                    card.kind==P20_RESCUE_USED?0x0092dcb3u:UI_INK;
    BlendRectWin(x,y,x+width,y+height,UI_FIELD_BG,1.0f);
    FrameRectWin(x,y,x+width,y+height,accent,.95f,2);
    if(live && progress>0.f)BlendRectWin(x+2,y+height-UIS(4),x+2+(int)((width-4)*progress),y+height-1,accent,1.f);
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
    if(live)UiTrack(x,y,width,height,"pawn opportunity");
    return !live;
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

    if (hiddenIn >= 0) { return; /* Rendered once, above status, after the slit mask. */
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

/* Fit by measuring the same glyph renderer used to paint. Only the
   explanatory rows may fold when the HUD has already claimed the space. */
static int FacilityTextScale(void){
    /* Allow larger type on the measured panels, even with a 720p framebuffer. */
    int scale=UiReadScale(), preferred=(renderH+240)/480;
    if(preferred>4)preferred=4;
    return scale>preferred?scale:preferred;
}
static void RoomGuideKey(char *dst,size_t size,int expanded){
    int vk=g_bindings[ACT_ROOM_DETAILS];
    if(!vk)snprintf(dst,size,"%s",Tr("Bind Room Details","请绑定房间详情按键"));
    else snprintf(dst,size,expanded?Tr("%s: collapse","%s 收起"):Tr("%s: details","%s 详情"),VkName(vk));
}
static void RoomP5Hint(void){
    int left=UIS(14),pad=UIS(8),w=winW*42/100,scale=FacilityTextScale(),y=0;
    if(w>UIS(500))w=UIS(500);
    char rows[5][264]={{0}};int n=0;unsigned mask=roomTheme.prepared;
    const int f8=Env256IsFinalContainmentFloor(currentLevel);
    const char *name=f8?Tr("Final containment","最终收容区"):RoomThemeName(roomTheme.theme,g_lang==LANG_ZH);
    char details[80];RoomGuideKey(details,sizeof details,roomTheme.guideExpanded);
    snprintf(rows[n++],sizeof rows[0],"%s  /  %s",name,details);
    char reason[210]="";int ok=RoomThemeCanActivate(0,reason,sizeof reason);
    if(hoverKind==4 && hoverIndex==0 && hatches[0].state==HATCH_OPENING)
        snprintf(rows[n++],sizeof rows[0],"%s",Tr("Operating: hold interact","正在操作：按住交互"));
    else if(roomTheme.spent && !f8)snprintf(rows[n++],sizeof rows[0],"%s",Tr("Used this floor","本层已使用"));
    else snprintf(rows[n++],sizeof rows[0],"%s",!ok&&*reason?reason:RoomThemeEffectLine(0));
    if(!ok && !roomTheme.spent && !f8){
        /* Point only to a real outstanding prerequisite; alternate routes are
           not forced through side stations. Read position from generated props. */
        int side=-1;
        for(int q=0;q<2;q++){
            const char* label;float done;int optional;RoomThemeGuideStep(q,&label,&done,&optional);
            if(!optional && done<.999f && !(mask&(1u<<q))){side=q;break;}
        }
        if(side>=0)for(int i=0;i<roomPropCount;i++)if(roomProps[i].active &&
           roomProps[i].kind==ROOMPROP_CONTROL_FIRST+roomTheme.theme*2+side){
            float dx=roomProps[i].x-posX,dy=roomProps[i].y-posY;
            const char *direction=fabsf(dx)>fabsf(dy)?(dx>0?Tr("East","东"):Tr("West","西")):(dy>0?Tr("South","南"):Tr("North","北"));
            int deck=1+VHDeck((int)roomProps[i].x,(int)roomProps[i].y);
            snprintf(rows[n++],sizeof rows[0],Tr("%s  /  %dF%s  /  %d of 2 ready","%s / %d楼%s / 已准备%d项，共2项"),direction,deck,deck!=1+VHDeck((int)posX,(int)posY)?Tr(" via stairs","，走楼梯"):"",!!(mask&1)+!!(mask&2));break;
        }
    }
    if(roomTheme.guideExpanded){
        const char *extra=RoomThemeNotification();if(!extra || !*extra)extra=RoomThemeInstruction();
        if(extra && *extra && strcmp(rows[1],extra))snprintf(rows[n++],sizeof rows[0],"%s",extra);
    }
    int hh[5],height=0,found=0,top=UiWalletBottom()+UIS(10),bottom=winH-UIS(62);
    for(;;){
        height=pad;
        for(int i=0;i<n;i++){hh[i]=UiReadingHeight(rows[i],w-2*pad,scale);height+=hh[i]+pad;}
        if(UiFindFreeBand(left,top,w,height,bottom,&y)){found=1;break;}
        if(scale>1){--scale;continue;}if(n>2){--n;continue;}break;
    }
    if(!found){left=winW-w-UIS(12);
        if(!UiFindFreeBand(left,top,w,height,bottom,&y))return;}
    BlendRectWin(left,y,left+w,y+height,UI_BG_PANEL,.94f);
    UiTrack(left,y,w,height,"room controls");int yp=y+pad;
    for(int i=0;i<n;i++){UiReadingAt((RECT){left+pad,yp,left+w-pad,yp+hh[i]},rows[i],i==0?UI_ACCENT:i==1&&!ok?UI_GOLD:UI_INK,scale);yp+=hh[i]+pad;}
}
void UiDrawRoomHint(void) {
    if (currentState!=STATE_PLAYING || !RoomThemeGuideVisible() || Tact256WheelOpen() || calibActive ||
        lockActive || exitChoiceOpen || (isMapOpen && mapFullScreen) || TacticalPanelOpen()) return;
    if(EnvP5Generation()){RoomP5Hint();return;}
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
    char details[80];RoomGuideKey(details,sizeof details,roomTheme.guideExpanded);
    if (compact) {
        const char *hint=atCenter?RoomThemeNextStep():details;
        UiDossierText(hint,x+pad,y+pad,width-2*pad,y+height,UI_ACCENT);
        snprintf(line,sizeof line,"%s / %s",name,atCenter?RoomThemeInstruction():notice[0]?notice:RoomThemeNextStep());
        UiTrimSmallText(line,width-2*pad);
        DrawTextSmallLiteralWin(x+pad,y+2*pad+FONT_H,line,UI_INK);
        return;
    }
    int yy=y+pad;
    snprintf(line,sizeof line,"%s   [%s]",name,details);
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
        sprintf(l1, "%s", Tr("SPACE RHYTHM", "空格 节律校准"));
        c1 = 0x0060FF90u;
    }
    if(ShopUsesCover() && g_bindings[ACT_UPGRADE])
        snprintf(l2,sizeof l2,Tr("%s SHOP","%s 商店"),VkName(g_bindings[ACT_UPGRADE]));
    else if(ShopUsesCover())snprintf(l2,sizeof l2,"%s",Tr("SHOP UNBOUND","商店未绑定"));
    else if(AirP6External() && !AirP6HasOutgoing())l2[0]=0;
    else snprintf(l2,sizeof l2,"%s",Tr("SHOP AT STATION","中转站补给"));
    snprintf(l3,sizeof l3,Tr("%s OUT","%s 出去"),VkName(g_bindings[ACT_INTERACT]));

    const int pad=UIS(8),sp=UIS(12),w=winW/2-pad*3;
    int scale=FacilityTextScale();
    char objective[230],inv[120],stats[180],keysLine[130];
    FloorObjective obj=CircuitObjective();
    if(!FieldP4Caption(objective,sizeof objective,0)){
        if(obj.kind==FLOOR_OBJ_EXIT)snprintf(objective,sizeof objective,"%s",Tr("Reach exit","前往出口"));
        else snprintf(objective,sizeof objective,"%s  %d/%d",obj.kind==FLOOR_OBJ_CIRCUIT?Tr("Circuit","分闸"):Tr("Fuses","保险丝"),obj.done,obj.total);
    }
    snprintf(inv,sizeof inv,"%s  x%d",InventoryName(throwSelected),InventoryCount(throwSelected));
    snprintf(stats,sizeof stats,"%s  /  %s  /  %s",sSan,sBat,sSta);
    snprintf(keysLine,sizeof keysLine,"%s   %s   %s",l1,l2,l3);
    const char *rows[]={objective,stats,inv,keysLine}; const unsigned colors[]={UI_GOLD,cSan==0x00FF5050u?cSan:UI_INK,cBat,c1};
    (void)cSta;
    int hh[4],height;
    for(;;){
        height=2*pad;
        for(int i=0;i<4;i++){hh[i]=UiReadingHeight(rows[i],w,scale);height+=hh[i]+2;}
        if(scale<=1 || height<=winH/3)break;
        --scale;
    }
    int top=winH-height-pad,left=pad;
    (void)oy1;
    BlendRectWin(left,top,left+w+2*pad,winH-pad,0x10151a,.96f);
    UiTrack(left,top,w+2*pad,height,"hide status");
    int y=top+pad;for(int i=0;i<4;i++){
        UiReadingAt((RECT){left+pad,y,left+w+pad,y+hh[i]},rows[i],colors[i],scale);y+=hh[i]+2;
    }
    if(pickupMsg && pickupMsgTimer>0){
        int mh=UiReadingHeight(pickupMsg,w,scale)+2*pad,mt=top-sp-mh;
        if(mt>=pad){
            BlendRectWin(left,mt,left+w+2*pad,mt+mh,0x141a1e,.94f);
            UiReadingAt((RECT){left+pad,mt+pad,left+w+pad,mt+mh-pad},pickupMsg,UI_GOLD,scale);
            UiTrack(left,mt,w+2*pad,mh,"hide receipt");
        }
    }
}

void UiDrawCover(void){
    if(hiddenIn<0 || currentState!=STATE_PLAYING)return;
    if(AirBooth(hiddenIn)){
        /* The physical slats are in front of the camera. Mask only the
           sides so the player still sees actors moving between the bars. */
        int inset=winW/15,lip=winH/11;
        BlendRectWin(0,0,winW,lip,0x090f10,.95f);
        BlendRectWin(0,winH-lip,winW,winH,0x090f10,.95f);
        BlendRectWin(0,lip,inset,winH-lip,0x13191a,.90f);
        BlendRectWin(winW-inset,lip,winW,winH-lip,0x13191a,.90f);
        if(!calibActive)DrawCoverStatus(winH-lip);
        return;
    }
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
