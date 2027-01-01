#include "environment_facility_p1.h"
#include "vertical258.h"
#include "airlock.h"
#include "airlock.h"
#include "cart260.h"
#include "training_drills_256.h"
#include "system_256.h"
#include "plan20_prototypes.h"
#include "protocol.h"
#include "tactical_tools.h"
#include "tactical_256.h"
#include "config_256.h"
#include "threat_tier.h"
/* Orchestration ownership split; stage ordering remains in the entry point. */
#include "common.h"
#include "help_book.h"
#include "ui_menu.h"
#include "domain/ui/ui_multiplayer.h"
#include "echo_marks.h"
#include "run_stats.h"
#include "run_rewards.h"
#include "threat.h"
#include "threat_telegraph.h"
#include "training_stations.h"
#include "map_validator.h"
#include "hatch.h"
#include "room_theme.h"
#include "cell_meta.h"
#include "map_rooms.h"
#include "sound_event.h"
#include "state.h"
#include "economy.h"
#include "throwing.h"
#include "uptimers.h"
#include "warden.h"
#include "hints.h"
#include "loop_api.h"
#include "calibration.h"
#include "wrench.h"
#include "lockbox.h"
#include "item_effects.h"
#include "player_tick.h"
#include "interaction.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "phase.h"
#include "collapse.h"
#include "core_rng.h"
#include "difficulty.h"
#include "detect_alert.h"
#include "control_effect.h"
#include "spider.h"
#include "plat.h"
#include "build_tags.h"
#include "neutral.h"
#include "suspicion.h"
#include "weapons.h"
#include "shop.h"
#include "station7.h"
#include "bench.h"
#include "events.h"
#include "achievements.h"
#include "telemetry.h"
#include "daily.h"
#include "steam_zone.h"
#include "music.h"
#include "wallet.h"
#include "campaign.h"
#include "upgrade_run.h"
#include "relics.h"
#include "sprites.h"
#include "gamepad.h"
#include "lang.h"
#include "entity.h"
#include "render.h"
#include "ui.h"
#include "audio.h"
#include "save.h"
#include "tutorial.h"
#include "ui_pages.h"
#include "skills.h"
#include "content_db.h"
#include "bestiary.h"
#include "ui_archive.h"
#include "score.h"
#include "loop_private.h"

/* M is a modal overlay, independent of the user's latched corner atlas. */
static int mapBeforeFull;
void LoopResetMapHold(void) { mapBeforeFull=0; }
static void CancelPointerDrag(void) {
    if (SkillIsDragging()) SkillDragEnd();
    if (treeDragging) BenchDragEnd();
    sliderDragging = 0;
}

static int benchClickNode=-1,benchClickButton;
static DWORD hubRefundAt,shopRefundAt;
static int shopRefundNode=-1;

void LoopClearPurchaseConfirmations(void){
    benchClickNode=-1;
    hubRefundAt=shopRefundAt=0;
    shopRefundNode=-1;
}

void LoopCancelTransientInput(void) {
    StationClear7();
    if(AirP6External() && air.phase)CounterReset();
    MoneyCancelDrop();Plan20PawnFence();
    TacticalCancelInputP6();
    Tact256WheelSetOpen(0);
    CircuitCancelInput();
    EnvCart260Interrupt();
    LoopClearPurchaseConfirmations();
    Plan20CancelRescueQuote();
    CancelPointerDrag();
    crankTimer=0;
    isCharging = 0;
    mouseCharge = 0.0f;
    holdingNow = 0;
    holdTimer = 0.0f;
    cranking = 0;
    /* Throw-button edge history is private to loop_frame.c and resyncs on this flag. */
    resetInputState = 1;
    firstMouseMove = 1;
}


static int bankPointerSlider=-1;
static int bankSelectedSlider=0;
/* A saved preference is a reference, never a spending credential. */
static int savedBankCarry,savedBankRisk=1,bankEditing,bankMode,bankStage;
static int bankWarn,bankChoice,bankArmed,bankExpired,quoteBalance,quoteCarry,quoteRisk,quoteRefund,quoteAmount,quoteTier;
static unsigned endlessDraftSeed;
static int bankRole,bankDifficulty,quoteRole,quoteDifficulty;
static int priorBankRole,priorBankDifficulty,bankLaunchApplied;
int BankLaunchChoices(void){return bankMode==START_NORMAL;}
int BankDraftRole(void){return bankRole;}
int BankDraftDifficulty(void){return bankDifficulty;}
/* Remember the contract, never the authority to take gold into a new run. */
static void SaveBankRiskChoice(void){
    if(currentState!=STATE_BANK || !bankEditing || bankWarn || (unsigned)bankRiskPlan>=4 ||
       bankRiskPlan==savedBankRisk)return;
    int old=savedBankRisk;
    savedBankRisk=bankRiskPlan;
    if(!SaveRiskPreference()){
        savedBankRisk=old;
        UiShowActionError(Tr("Risk not saved","风险偏好未保存"));
    }
}
static void BankAdjustControl(int control,int delta){
    if(control<2){BankAdjustSlider(control,delta);if(control==1)SaveBankRiskChoice();return;}
    if(control==2){
        for(int i=1;i<=4;i++){
            int role=(bankRole+4+delta*i)%4;
            if(ProtocolRoleUnlocked(role)){bankRole=role;break;}
        }
    }else bankDifficulty=(bankDifficulty+DIFF_COUNT+delta)%DIFF_COUNT;
    uiDirty=1;
}
void LoopBankAbort(void){
    bankWarn=bankChoice=bankArmed=bankEditing=bankExpired=bankLaunchApplied=0;bankPointerSlider=-1;
    bankCarryPct=0;bankRiskPlan=savedBankRisk;
}
void LoopBankRestoreReference(int carry,int risk){
    savedBankCarry=carry<0?0:carry>=BANK_CARRY_STEPS?BANK_CARRY_STEPS-1:carry;
    savedBankRisk=risk>=0 && risk<4?risk:1;
    LoopBankAbort();
}
void LoopPrepareBankStart(int mode,int stage){
    LoopBankAbort();bankMode=mode;bankStage=stage;bankEditing=1;bankSelectedSlider=0;
    bankRole=ProtocolRoleUnlocked((int)protocolProfile.selected)?(int)protocolProfile.selected:0;
    bankDifficulty=(unsigned)difficulty<DIFF_COUNT?difficulty:DIFF_NORMAL;
    if(mode==START_ENDLESS && !endlessDraftSeed){
        static unsigned serial;
        endlessDraftSeed=(unsigned)time(NULL)^((unsigned)clock()*2654435761u)^(++serial*2246822519u);
        if(!endlessDraftSeed)endlessDraftSeed=1;
    }
    currentState=STATE_BANK;uiDirty=1;ForceCursor(1);
}
void LoopBeginBankEdit(void){LoopPrepareBankStart(START_NORMAL,0);}
void LoopBankSavedPreferences(int *carry,int *risk){*carry=savedBankCarry;*risk=savedBankRisk;}
int LoopBankEditDirty(void){return bankEditing && (bankCarryPct!=0 || bankRiskPlan!=savedBankRisk ||
    (BankLaunchChoices()&&(bankRole!=(int)protocolProfile.selected||bankDifficulty!=difficulty)));}
/* The first endless anomaly is deterministic from this local candidate seed. Going
 * back and reopening the bank neither rerolls it nor advances a live run's RNG. */
unsigned LoopBankRunSeed(unsigned fallback){return bankArmed&&bankMode==START_ENDLESS?endlessDraftSeed:fallback;}
int LoopBankOpeningBand(void){
    double gold=BankCarryAmount();
    if(bankMode==START_CAMPAIGN && (unsigned)bankStage<CAMPAIGN_STAGE_COUNT)gold*=kCampaign[bankStage].tierMul;
    return BankPreviewTierForGold(gold>=INT_MAX?INT_MAX:(int)(gold+.5));
}
int LoopBankOpeningTier(void){
    if(!SaveEvolutionCanPersist())return 0;
    int band=LoopBankOpeningBand();
    if(bankMode==START_ENDLESS){
        int a[3],n=Sys256EndlessRollAnomalies(endlessDraftSeed,Sys256EndlessStageFor(1),a);
        for(int i=0;i<n;i++)if(a[i]==END_ANOM_GOLD_CURSE)band+=2;
    }
    int actual=ThreatTierFromPressure(PressurePreview7(band,bankRiskPlan)),minimum=PreviewThreatTier();
    return actual>minimum?actual:minimum;
}
int LoopBankOpeningMatches(int tier){return !bankArmed || quoteTier==tier;}
int LoopBankQuoteRefund(void){return WalletDeathRefund(BankCarryAmount(),Config256RefundPercent(LoopBankOpeningTier()));}
static int BankQuoteMatches(void){
    return WalletBank()==quoteBalance && bankCarryPct==quoteCarry && bankRiskPlan==quoteRisk &&
           BankCarryAmount()==quoteAmount && LoopBankOpeningTier()==quoteTier && LoopBankQuoteRefund()==quoteRefund &&
           (!BankLaunchChoices()||(bankRole==quoteRole&&ProtocolRoleUnlocked(bankRole)&&bankDifficulty==quoteDifficulty));
}
int LoopBankWarn(void){
    if(bankWarn && !BankQuoteMatches()){bankWarn=bankChoice=0;bankExpired=1;}
    return bankWarn;
}
int LoopBankWarnChoice(void){return bankChoice;}
static void BankCaptureQuote(void){
    quoteBalance=WalletBank();quoteCarry=bankCarryPct;quoteRisk=bankRiskPlan;
    quoteAmount=BankCarryAmount();quoteTier=LoopBankOpeningTier();quoteRefund=LoopBankQuoteRefund();
    quoteRole=bankRole;quoteDifficulty=bankDifficulty;
}
int LoopBankAuthorized(void){return bankArmed;}
int LoopBankAcceptRun(int mode,int stage){
    if(!bankArmed){
        /* The training palette may preview any tier, but never debit a wallet. */
        int preview=bankRiskPlan;
        LoopBankAbort();
        if((mode==START_TRAINING || mode==START_GUIDE) && (unsigned)preview<4)bankRiskPlan=preview;
        return 1;
    } /* An unprepared (e.g. training) entry cannot spend. */
    if(mode!=bankMode || stage!=bankStage || !BankQuoteMatches()){
        LoopPrepareBankStart(mode,stage);return 0;
    }
    if(BankLaunchChoices()){
        priorBankRole=(int)protocolProfile.selected;priorBankDifficulty=difficulty;
        if(!ProtocolSelectRole(quoteRole)){LoopPrepareBankStart(mode,stage);return 0;}
        difficulty=quoteDifficulty;bankLaunchApplied=1;
    }
    return 1;
}
void LoopBankFinishRun(int success){
    if(!success&&bankLaunchApplied){ProtocolSelectRole(priorBankRole);difficulty=priorBankDifficulty;}
    bankLaunchApplied=0;
    if(success && bankArmed){savedBankCarry=quoteCarry;savedBankRisk=quoteRisk;if(bankMode==START_ENDLESS)endlessDraftSeed=0;}
    bankArmed=bankWarn=bankEditing=bankChoice=0;
}
static void BankDepart(void){
    bankWarn=bankChoice=0;bankArmed=1;bankEditing=0;bankPointerSlider=-1;
    LoopQueueStart(bankMode,bankStage);StartGame();
}
void LoopConfirmBankEdit(void){
    if(currentState!=STATE_BANK || !bankEditing)return;
    if(bankExpired || (bankWarn && !BankQuoteMatches())){bankExpired=bankWarn=bankChoice=0;uiDirty=1;return;}
    if(LoopBankWarn()){
        if(bankChoice)BankDepart();else bankWarn=bankChoice=0;
    }else{
        BankCaptureQuote();
        if(quoteCarry*BANK_STEP_PCT>=25 || quoteAmount-quoteRefund>=500){bankWarn=1;bankChoice=0;}
        else BankDepart();
    }
    uiDirty=1;
}
int BankSelectedControl(void) { return bankSelectedSlider; }
void CanityMouseRelease(void) {
    if(bankPointerSlider==1)SaveBankRiskChoice();
    bankPointerSlider=-1;
    UiArchivePreviewRelease();
}
static void ClickMenu(int mx, int my) {
#ifndef CANITY_WEB
    MouseToLogical(&mx, &my);
#endif /* Web events already carry canvas/logical coordinates. */
    if(ProtocolCinematicActive() || LoopRunReplacementPending() || currentState==STATE_SKILL_PICK){CanityMouseClick(mx,my);return;}
#ifndef CANITY_WEB
    if (currentState == STATE_MULTIPLAYER) { UiMultiplayerMouseClick(mx, my); return; }
#endif
    if (currentState == STATE_HELP) { HelpBookClick(mx,my); return; }

    /* v1.8：主菜单 / 暂停菜单鼠标点击直接执行。
       用"行带"算下标，矩形差几像素也点得中；没落在行上就选最近的一行，
       保证点击永远有反馈（之前玩家反馈"暂停页鼠标点了没反应"）。 */
    if(currentState==STATE_MAIN_MENU || currentState==STATE_PAUSED){CanityMouseClick(mx,my);return;}
    if (currentState == STATE_SAFEHOUSE) { CanityMouseClick(mx,my); return; }
    if (currentState == STATE_BANK) { CanityMouseClick(mx,my); return; }
    

if (currentState == STATE_HUB) {
        {
            int id = SkillNodeHitTest(mx, my);
            if (id >= 0) { hubSelection = id; ActivateHubRow(); }
            return;
        }
        MenuGeo hg = GetMenuGeo();
        for (int i = 0; i < hg.count; i++) {
            RECT r = RowRect(hg, i);
            if (mx >= r.left && mx <= r.right && my >= r.top && my <= r.bottom) {
                hubSelection = i;
                ActivateHubRow();
                return;
            }
        }
        return;
    }

    if (currentState == STATE_SETTINGS) {
        if (settingsPopupOpen) {
            MenuGeo p = GetPopupGeo();
            const SettingItem* it = &settings[popupItem];

            if (it->kind == SET_SLIDER) {
                RECT t = SliderTrackRect(p);
                if (mx>=t.left-UIS(16) && mx<=t.right+UIS(16) &&
                    my>=t.top-UIS(16) && my<=t.bottom+UIS(16)) {
                    *it->fvalue = SliderXToValue(p, mx, it->fmin, it->fmax, it->fstep);
                    sliderDragging = 1;
                    PlatSetCapture(1);           /* 拖出窗口也能继续拖 */
                    uiDirty = 1;
                    return;
                }
                if (mx < p.panel.left || mx > p.panel.right || my < p.panel.top || my > p.panel.bottom) {
                    SettingsCloseSlider(0);
                }
                return;
            }

            int choice=MenuPointerRowAt(p,mx,my);
            if(choice>=0) {
                ApplySetting(popupItem,choice);
                settingsPopupOpen=0;
                uiDirty=1;
                return;
            }
            /* 点击面板外关闭 */
            if (mx < p.panel.left || mx > p.panel.right || my < p.panel.top || my > p.panel.bottom) {
                settingsPopupOpen = 0;
                uiDirty = 1;
            }
            return;
        }
        int row=MenuPointerRowAt(GetMenuGeo(),mx,my);
        if(row>=0){
            settingsSelection=row;
            ActivateSettingRow();
        }
        return;
    }

    if (currentState == STATE_ACHIEVEMENTS) {
        CanityMouseClick(mx, my);
        return;
    }

    if (currentState == STATE_BESTIARY) {
        CanityMouseClick(mx,my);
        return;
    }

    if (currentState == STATE_GAMEOVER) { CanityMouseClick(mx,my); return; }

    MenuGeo g = GetMenuGeo();
    for (int i = g.scrollOffset; i < g.count && i < g.scrollOffset + g.maxVisibleRows; i++) {
        RECT r = RowRect(g, i);
        if (mx >= r.left && mx <= r.right && my >= r.top && my <= r.bottom) {
            menuSelection = i;
            ActivateMenuItem();
            return;
        }
    }
}
#ifndef CANITY_WEB
/* CanityKeyDown 会调它；实现在下面的窗口分区里，网页端没有这个函数 */
static void MapCursorRefresh(void);
#endif

/* ==================================================================
 * 滚轮 —— **平台无关**（2026-11-06）
 * ------------------------------------------------------------------
 * 用户实测：「电脑版滚轮失效，导致切换不了投掷物」。
 * 桌面端滚轮走 WM_MOUSEWHEEL（浏览器里没有这个消息）。
 * 这里把三种用途抽出来共用：
 *   · 局内：切换投掷槽位（带阻尼：累加 60 才切一格，切完 90ms 冷却）
 *   · 技能树：缩放
 *   · 改造树：缩放
 * ================================================================== */
void SkillZoomAt(float factor, int mx, int my);
void BenchZoomAt(float factor, int mx, int my);
int  itemHasStock(void);

/* ==================================================================
 * 直接动作入口（2026-11-06 触屏用）
 * ------------------------------------------------------------------
 * 用户实测：「手电开关没什么用」「暂停键没有用」。
 * 原因不是游戏逻辑坏，而是浏览器里这两个键最容易被吞：
 *   · Esc 在全屏时被浏览器拿去退出全屏，页面根本收不到
 *   · F 之类的短按可能落在两次轮询之间
 * 所以触屏不合成按键了，直接调游戏函数。
 * ================================================================== */
/* ==================================================================
 * 2026-11-06（用户实测：「暂停键跟返回键功能差不多，没什么用」）
 * ------------------------------------------------------------------
 * 手机上把三个键（暂停 / 返回 / 退出当前页）合并成一个「菜单」：
 *   · 局内        -> 暂停
 *   · 暂停中      -> 继续
 *   · 技能树/商店/成就/图鉴/银行/设置 -> 存盘并回主菜单
 *   · 主菜单      -> 不动（避免误退）
 * 这样少一个键，也不会出现"点暂停没反应、点返回又不知道会去哪"。
 * ================================================================== */
void CanityMenuAction(void) {
    if(LoopRunReplacementPending()){LoopResolveRunReplacement(0);return;}
    /* Closing an interface preserves the live hiding state. */
    switch (currentState) {
    case STATE_PLAYING:
        {  PauseGame(); }
        uiDirty = 1;
        break;
    case STATE_PAUSED:
        LoopCancelTransientInput();currentState=STATE_PLAYING;ForceCursor(0);firstMouseMove=1;
        uiDirty = 1;
        break;
    case STATE_SAFEHOUSE:
        /* ==================================================================
         * 2026-11-06（用户实测：**局内商店点进技能树就退不出来**）
         * ------------------------------------------------------------------
         * SAFEHOUSE 是**局内商店**，它的正确出口是 ShopLeave() ——
         * 回到 PLAYING 继续这一局。
         * 我上一版把 SAFEHOUSE 和 HUB 并在一起、一律回主菜单：
         * 那等于一进商店就等于放弃本局，是错的。
         * ================================================================ */
        {  ShopLeave(); }
        uiDirty = 1;
        break;
    case STATE_BANK:
        if(LoopBankWarn()){bankWarn=bankChoice=0;uiDirty=1;break;}
        SaveBankRiskChoice();LoopBankAbort();
        currentState=STATE_MAIN_MENU;
        MainMenuRefocus(MENU_BANK);
        ForceCursor(1);
        uiDirty=1;
        break;
#ifndef CANITY_WEB
    case STATE_MULTIPLAYER:
        UiMultiplayerKeyDown(VK_ESCAPE, 0);
        break;
#endif
    case STATE_HUB:
        LoopClearPurchaseConfirmations();
        SaveGame();
        currentState=STATE_MAIN_MENU;
        MainMenuRefocus(MENU_UPGRADES);
        ForceCursor(1);
        break;
    case STATE_ACHIEVEMENTS:
    case STATE_BESTIARY:
    case STATE_SETTINGS:
    case STATE_HELP:
        SaveGame();
        currentState = STATE_MAIN_MENU;
        menuSelection = 0;
        ForceCursor(1);
        uiDirty = 1;
        break;
    default:
        break;
    }
}

void CanityPauseToggle(void) {
    Plan20CancelRescueQuote();
    if (currentState == STATE_PLAYING) {

        PauseGame();
        uiDirty = 1;
    } else if (currentState == STATE_PAUSED) {
        LoopCancelTransientInput();currentState=STATE_PLAYING;ForceCursor(0);firstMouseMove=1;
        uiDirty = 1;
    }
}

void CanityToggleFlashlight(void) {
    /* 复用键盘那条完整规则（每日限制 / 战役锁定 / 电量） */
    CanityKeyDown((int)g_bindings[ACT_FLASHLIGHT], 0);
    uiDirty = 1;
}

void CanityMouseWheel(int delta, int mx, int my) {
    Plan20CancelRescueQuote();
    if (delta == 0) return;
    if(lockActive && currentState==STATE_PLAYING){LockTuneInput(0,delta);return;}
#ifndef CANITY_WEB
    if (currentState == STATE_MULTIPLAYER) { UiMultiplayerMouseWheel(delta); return; }
#endif
    if (currentState == STATE_HELP) { HelpBookWheel(delta>0?-1:1,mx,my); return; }
    if(currentState==STATE_SETTINGS){
        int n=SettingsRowCount();
        if(settingsPopupOpen){
            const SettingItem *item=&settings[popupItem];
            if(item->kind==SET_LIST)popupSelection=(popupSelection+item->count+(delta>0?-1:1))%item->count;
        } else {
            int step=delta/120;
            if(!step)step=delta>0?1:-1;
            MenuGeo g=GetMenuGeo();
            settingsSelection-=step;
            if(settingsSelection<0)settingsSelection=0;
            if(settingsSelection>=n)settingsSelection=n-1;
            if(settingsSelection<g.scrollOffset)menuScrollOffsets[STATE_SETTINGS]=settingsSelection;
            else if(settingsSelection>=g.scrollOffset+g.maxVisibleRows)
                menuScrollOffsets[STATE_SETTINGS]=settingsSelection-g.maxVisibleRows+1;
        }
        uiDirty=1;return;
    }

    if(currentState==STATE_BESTIARY){
        if(UiArchivePreviewWheel(mx,my,delta))return;
        if(UiArchiveInDetail(mx))
            UiArchiveScrollDetail(delta>0?-2:2);
        else {
            int count=UiArchiveEntryCount()+1;
            UiArchiveSelect((UiArchiveSelection()+(delta>0?count-1:1))%count);
        }
        return;
    }
    if (currentState == STATE_HUB) {
        float f = (delta > 0) ? 1.12f : (1.0f / 1.12f);
        SkillZoomAt(f, mx, my);
        uiDirty = 1;
        return;
    }
    if(ShopStationDetail() || StationWorkshop7()){
        if(delta)ShopMoveSel(delta>0?-1:1);
        return;
    }
    if (currentState == STATE_SAFEHOUSE && shopPage == SHP_TREE) {
        float f = (delta > 0) ? 1.12f : (1.0f / 1.12f);
        BenchZoomAt(f, mx, my);
        uiDirty = 1;
        return;
    }
    if(currentState==STATE_PLAYING && !lockActive && !calibActive){
        if(isMapOpen && mapFullScreen){
            /* This atlas has no zoom binding; wheel browses explored decks. */
            if(VerticalActive())VHMapSelect(delta>0?-1:1);
            uiDirty=1;return;
        }
        if(!exitChoiceOpen && CounterStepCharge(delta>0?-1:1))return;
        if(EnvP1FloorActive() && !air.phase && hiddenIn<0 && !hoverKind && hideSpotNear<0 &&
           !exitChoiceOpen && !TacticalPanelOpen() && !Tact256WheelOpen() &&
           EnvP1FacilityChoice(Env256FindNearestObject(posX,posY,1.8f),delta>0?-1:1)){uiDirty=1;return;}
    }
    if (currentState==STATE_PLAYING) {
        static int remainder;
        if (calibActive || lockActive || exitChoiceOpen || (isMapOpen && mapFullScreen)) {
            remainder=0;
            return;
        }
        if ((delta>0 && remainder<0) || (delta<0 && remainder>0)) remainder=0;
        int turns=(remainder+delta)/120;
        remainder=(remainder+delta)%120;
        if (turns && TacticalPanelOpen()) TacticalInputWheel(-turns);
        else if(turns && CanityRules256Active() && Tact256WheelOpen()){
            Tact256WheelCycle(turns);
            uiDirty=1;
        }
        else if (turns && !isCharging) {
            throwSelected=InventoryCycle(throwSelected,turns);
            uiDirty=1;
        }
    }

}

/* ==================================================================
 * 鼠标入口 —— **平台无关**（2026-11-06）
 * ------------------------------------------------------------------
 * 网页端没有窗口消息，菜单的悬停/点击原来全在 WndProc 里，
 * 于是"鼠标完全没反应"。
 *
 * 这里只覆盖**菜单类界面**（主菜单 / 暂停 / 设置等）的悬停与点击，
 * 那是玩家在浏览器里最先用到鼠标的地方。游戏内的视角仍走
 * CanityMouseLook（指针锁定后的相对位移），那条路是独立的。
 * ================================================================== */
/* Shared release path: browser keyup must not depend on Win32 messages. */
void CanityKeyUp(int vk) {
    if(vk==g_bindings[ACT_MINIMAP]){
        mapBeforeFull=0;
        if(!mapFullScreen && isMapOpen){isMapOpen=0;uiDirty=1;}
    }
    WrenchCancelEdgeP6(vk,0);
    TacticalWheelRelease(vk);
    LoopReleaseStoryInput(vk);
    if(vk==lockIgnoreVK)lockIgnoreVK=0;
    if(vk>=0 && vk<256)keys[vk]=0;
}
static int pointerActive=0,pointerDragged=0,pointerX=0,pointerY=0;
static GameState pointerState;
static int pointerPage=0,pointerBank=-1,pointerLockHold,pointerSetting=-1;
static void PointerSettingValue(int x) {
    const SettingItem *item=&settings[pointerSetting];
    *item->fvalue=SliderXToValue(GetPopupGeo(),x,item->fmin,item->fmax,item->fstep);
    uiDirty=1;
}
void CanityPointerCancel(void) {
    pointerActive=0;pointerDragged=0;pointerBank=-1;pointerSetting=-1;UiArchivePreviewRelease();
    if(pointerLockHold){LockHoldCancel();pointerLockHold=0;}
    if(SkillIsDragging())SkillDragEnd();
    if(treeDragging)BenchDragEnd();
}
void CanityPointerDown(int x,int y) {
    Plan20CancelRescueQuote();
    CanityPointerCancel();pointerActive=1;pointerX=x;pointerY=y;
    pointerState=currentState;pointerPage=shopPage;
    if(currentState==STATE_BESTIARY&&UiArchivePreviewDragBegin(x,y)){pointerDragged=1;return;}
    if(currentState==STATE_SETTINGS && settingsPopupOpen && popupItem>=0 && popupItem<SETTING_COUNT && settings[popupItem].kind==SET_SLIDER) {
        const RECT track=SliderTrackRect(GetPopupGeo());
        const int hitPad=UIS(16);
        if(x>=track.left-hitPad && x<=track.right+hitPad && y>=track.top-hitPad && y<=track.bottom+hitPad) {
            /* Browser pointer capture owns live preview, not mouse key state.
               Enter/Esc still commit/cancel the settings dialog as before. */
            pointerSetting=popupItem;
            PointerSettingValue(x);
            return;
        }
    }
    if(currentState==STATE_BANK && !LoopBankWarn()) {
        pointerBank=BankSliderAt(x,y);
        if(pointerBank>=0){bankSelectedSlider=pointerBank;BankSetSliderFromPointer(pointerBank,x);}
    }
    if(LockUsesHold()){
        LockClick(x,y);
        pointerLockHold=1;
    }
}
void CanityPointerMove(int x,int y) {
    if(!pointerActive){CanityMouseMove(x,y);return;}
    if(currentState!=pointerState || (currentState==STATE_SAFEHOUSE && shopPage!=pointerPage)){CanityPointerCancel();return;}
    if(currentState==STATE_BESTIARY&&UiArchivePreviewMove(x))return;
    if(pointerSetting>=0) {
        if(!settingsPopupOpen || popupItem!=pointerSetting){CanityPointerCancel();return;}
        PointerSettingValue(x);
        return;
    }
    if(pointerBank>=0){BankSetSliderFromPointer(pointerBank,x);return;}
    if(pointerLockHold){g_mousePos.x=x;g_mousePos.y=y;return;}
    if(currentState==STATE_BESTIARY && UiArchiveTab()==ARCHIVE_EVENTS){
        int threshold=UIS(20),dy=y-pointerY;
        if(dy>=threshold || dy<=-threshold){
            CanityMouseWheel(dy>0?120:-120,pointerX,pointerY);
            pointerY=y;
            pointerDragged=1;
        }
        return;
    }
    int tree=currentState==STATE_HUB || (currentState==STATE_SAFEHOUSE && shopPage==SHP_TREE);
    if(tree && (pointerDragged || abs(x-pointerX)+abs(y-pointerY)>UIS(6))) {
        if(!pointerDragged){
            if(currentState==STATE_HUB)SkillDragStart(pointerX,pointerY);else BenchDragStart(pointerX,pointerY);
            pointerDragged=1;
        }
        if(currentState==STATE_HUB)SkillDragMove(x,y);else BenchDragMove(x,y);
    }else {
        if(!tree && abs(x-pointerX)+abs(y-pointerY)>UIS(6))pointerDragged=1;
        CanityMouseMove(x,y);
    }
}
void CanityPointerUp(int x,int y) {
    if(!pointerActive)return;
    CanityPointerMove(x,y);
    if(pointerBank==1)SaveBankRiskChoice();
    int click=pointerActive && !pointerDragged && pointerBank<0 && pointerSetting<0 && !pointerLockHold;
    if(pointerLockHold){pointerLockHold=0;LockHoldEnd();}
    CanityPointerCancel();if(click)CanityMouseClick(x,y);
}
void CanityTreeZoom(int direction) {
    if(!direction)return;
    float factor=direction>0?1.25f:.8f;
    if(currentState==STATE_HUB)SkillZoomAt(factor,winW/2,winH/2);
    else if(currentState==STATE_SAFEHOUSE && shopPage==SHP_TREE)BenchZoomAt(factor,winW*2/3,winH*2/5);
}

/* An explicit click pins the card so crossing neighbouring nodes on
   the way to the confirmation button cannot change the purchase. */
static int pinnedGroup7=-1,pinnedRow7=-1;
void CanityMouseMove(int mx, int my) {
    if(Tact256WheelOpen()){TacticalWheelPointer(mx,my,0);return;}
#ifndef CANITY_WEB
    if(currentState==STATE_MULTIPLAYER){g_mousePos.x=mx;g_mousePos.y=my;UiMultiplayerMouseMove(mx,my);return;}
#endif
    if(currentState==STATE_HELP){HelpBookMouseMove(mx,my);return;}
    if(LoopRunReplacementPending())return;
    /* 入参已是渲染(=逻辑)空间，见 HitTestMenu 的契约 */
    g_mousePos.x = mx;
    g_mousePos.y = my;
    if(currentState==STATE_BESTIARY){if(PlatKeyDown(VK_LBUTTON)){if(UiArchivePreviewMove(mx))return;}else UiArchivePreviewRelease();}
#ifdef CANITY_WEB
    if(currentState==STATE_SETTINGS && settingsPopupOpen && sliderDragging) {
        if(PlatKeyDown(VK_LBUTTON)){
            const SettingItem *item=&settings[popupItem];
            *item->fvalue=SliderXToValue(GetPopupGeo(),mx,item->fmin,item->fmax,item->fstep);
            uiDirty=1;
        }else sliderDragging=0;
        return;
    }
#endif
    if(currentState==STATE_BANK && bankPointerSlider>=0) {
        if(PlatKeyDown(VK_LBUTTON))BankSetSliderFromPointer(bankPointerSlider,mx);
        else CanityMouseRelease();
        return;
    }
    if(currentState==STATE_SAFEHOUSE) {
        if(StationWorkshop7()){
            int hit=SafehouseCardAt(mx,my);
            if(pinnedGroup7!=StationGroup7() || pinnedRow7!=shopRow)pinnedGroup7=-1;
            if(pinnedGroup7<0 && hit>=0 && hit!=shopRow){shopRow=hit;pickupMsgTimer=0;uiDirty=1;}
            safehouseHoverTab=-1;safehouseHoverRow=hit;
            return;
        }
        const int tab=SafehouseTabAt(mx,my);
        const int row=shopPage==SHP_TREE?-1:SafehouseCardAt(mx,my);
        if(tab!=safehouseHoverTab || row!=safehouseHoverRow){
            safehouseHoverTab=tab;safehouseHoverRow=row;uiDirty=1;
        }
        return;
    }
    if (currentState != STATE_PLAYING) {
        HitTestMenu(mx, my);
        uiDirty = 1;
    }
}

static double benchClickTime = -1;

static void BenchClick(int node, int button) {
    double now = PlatNow();
    int confirm = node == shopNodeSel && node == benchClickNode &&
                  button == benchClickButton && now - benchClickTime <= .45;
    shopNodeSel = node;
    benchClickNode = confirm ? -1 : node;
    benchClickButton = button;
    benchClickTime = now;
    BenchDragEnd();
    if (confirm) ShopActivate();
    uiDirty = 1;
}

void CanityMouseClick(int mx, int my) {
    if(UiTrainingControlsClick(mx,my))return;
#ifndef CANITY_WEB
    if(currentState==STATE_MULTIPLAYER){UiMultiplayerMouseClick(mx,my);return;}
#endif
    if(currentState==STATE_HELP){HelpBookClick(mx,my);return;}
    if(calibActive)return;
    if(currentState==STATE_SAFEHOUSE && shopPage!=SHP_TREE)LoopClearPurchaseConfirmations();
    if(lockActive){LockClick(mx,my);return;}
#ifdef CANITY_WEB
    if(currentState==STATE_SETTINGS){ClickMenu(mx,my);return;}
#endif
    if(ProtocolCinematicSkip()) return;
    if (currentState != STATE_SAFEHOUSE || shopPage != SHP_TREE) benchClickNode = -1;
    if(TacticalInputClick(mx,my))return;
    if(currentState==STATE_BESTIARY){
        if(UiArchiveTierClick(mx,my)||UiArchivePreviewClick(mx,my))return;
        int tab=UiArchiveTabAt(mx,my);
        if(tab>=0){UiArchiveSetTab(tab);return;}
        int scroll=UiArchiveDetailButtonAt(mx,my);
        if(scroll){UiArchiveScrollDetail(scroll*2);return;}
        int row=UiArchiveRowAt(mx,my);
        if(row>=0){
            UiArchiveSelect(row);
            if(row==UiArchiveEntryCount()){UiArchiveClose();currentState=STATE_MAIN_MENU;MainMenuRefocus(UiArchiveOriginAction());}
        }
        return;
    }
    if(exitChoiceOpen && currentState==STATE_PLAYING){
        for(int i=0;i<2;i++){RECT r;ExitChoiceButtonRect(i,&r);if(mx>=r.left && mx<r.right && my>=r.top && my<r.bottom){RunExitChoiceKey(i?'2':'1');break;}}return;
    }
    if(LoopRunReplacementPending()){
        for(int i=0;i<2;i++){RECT r;RunReplacementButtonRect(i,&r);if(mx>=r.left && mx<r.right && my>=r.top && my<r.bottom){LoopResolveRunReplacement(i);return;}}return;
    }
    if(currentState==STATE_GAMEOVER){
        RECT r=RowRect(GetMenuGeo(),0);
        if(mx>=r.left && mx<r.right && my>=r.top && my<r.bottom)ActivateMenuItem();
        return;
    }
    if(currentState==STATE_SKILL_PICK){int i=SkillPickAt(mx,my);if(i>=0){skillPickSel=i;CloseSkillPick();}return;}
    if(ShopStationDetail()){
        int option=CounterActionAt7(mx,my);
        if(option){StationService7(option);return;}
    }
    if(currentState==STATE_SAFEHOUSE && shopPage==SHP_SHOP){RECT r;ShopRefreshButtonRect(&r);
        if(mx>=r.left && mx<r.right && my>=r.top && my<r.bottom){ShopRefresh();return;}}

    g_mousePos.x = mx;
    g_mousePos.y = my;

    if (currentState == STATE_ACHIEVEMENTS) {
        MenuGeo geo=GetMenuGeo();
        AchGeo layout;
        AchCompute(&layout);
        for(int row=geo.scrollOffset;row<geo.count && row<geo.scrollOffset+geo.maxVisibleRows;row++){
            int top=layout.firstY+(row-geo.scrollOffset)*layout.rowH;
            RECT rect={layout.panel.left+layout.padX,top,layout.panel.right-layout.padX,
                top+layout.rowH-UIS(2)};
            if (mx < rect.left || mx >= rect.right || my < rect.top || my >= rect.bottom) continue;
            achSelection = row;
            if (row == AchVisibleCount()) {
                currentState = STATE_MAIN_MENU;
                menuSelection = 0;
            }
            uiDirty = 1;
            break;
        }
        return;
    }

    if(MainMenuUnlockRole(mx,my))return;
    if (currentState == STATE_MAIN_MENU || currentState == STATE_PAUSED) {
        int row=MenuPointerRowAt(GetMenuGeo(),mx,my);
        if(row>=0){menuSelection=row;ActivateMenuItem();}
        uiDirty=1;
        return;
    }
    if(currentState==STATE_BANK) {
        RECT back,save,reuse;BankBackRect(&back);BankSaveRect(&save);BankReuseRect(&reuse);
        int backHit=mx>=back.left&&mx<back.right&&my>=back.top&&my<back.bottom;
        int saveHit=mx>=save.left&&mx<save.right&&my>=save.top&&my<save.bottom;
        if(LoopBankWarn()){
            if(backHit){bankWarn=bankChoice=0;uiDirty=1;}
            else if(saveHit){bankChoice=1;LoopConfirmBankEdit();}
            return;
        }
        if(backHit){CanityMouseRelease();CanityMenuAction();return;}
        if(saveHit){LoopConfirmBankEdit();return;}
        if(mx>=reuse.left&&mx<reuse.right&&my>=reuse.top&&my<reuse.bottom){
            bankCarryPct=savedBankCarry;bankRiskPlan=savedBankRisk;uiDirty=1;return;
        }
        int tier=BankTierAt(mx,my);
        if(tier>=0) {
            CanityMouseRelease();
            bankSelectedSlider=1;
            bankRiskPlan=tier;SaveBankRiskChoice();
            uiDirty=1;
            return;
        }
        int choice=BankLaunchChoiceAt(mx,my);
        if(choice>=0){
            RECT r;BankLaunchChoiceRect(choice,&r);
            bankSelectedSlider=choice;BankAdjustControl(choice,mx>=(r.left+r.right)/2?1:-1);return;
        }
        int slider=BankSliderAt(mx,my);
        if(slider>=0) { bankSelectedSlider=slider;bankPointerSlider=slider;BankSetSliderFromPointer(slider,mx); }
        return;
    }
    if(currentState==STATE_SAFEHOUSE && shopPage!=SHP_TREE) {
        if(ShopBackButtonAt(mx,my)){
            if(StationWorkshop7() && StationGroup7()>=0)StationInspect7(-1);
            else ShopLeave();
            return;
        }
        if(StationWorkshop7()){
            int pick=SafehouseCardAt(mx,my);
            if(pick>=0){
                int open=StationGroup7()<0;
                shopRow=pick;pickupMsgTimer=0;
                if(open){pinnedGroup7=-1;StationWorkshopBuy7(pick);}
                else{
                    int release=pinnedGroup7==StationGroup7() && pinnedRow7==pick;
                    pinnedGroup7=release?-1:StationGroup7();pinnedRow7=pick;
                    pickupMsg=release?Tr("Preview","自由预览"):Tr("Pinned   /   Click again to release","已选定   /   再次点击取消固定");
                    pickupMsgTimer=1.45f;
                }
                uiDirty=1;
            }else if(mx>=winW*56/100 && mx<winW*92/100 && my>=winH*73/100 && my<winH*84/100){
                pinnedGroup7=-1;StationWorkshopBuy7(shopRow);uiDirty=1;
            }
            return;
        }
        int tab=SafehouseTabAt(mx,my);
        if(tab>=0) {shopPage=ShopPageAtTab(tab);shopRow=0;CanityMouseMove(mx,my);uiDirty=1;return;}
        int row=SafehouseCardAt(mx,my);
        if(row>=0){
            int inspect=row!=shopRow || StationOption7();
            if(inspect){StationClear7();pickupMsgTimer=0;}
            shopRow=row;
            if(!inspect || (!ShopStationDetail() && (!StationWorkshop7() || StationGroup7()<0)))ShopActivate();
            uiDirty=1;
        }
        return;
    }
    /* 技能树「返回」按钮：点它就回主菜单（用户报告退不出去） */
    if (currentState == STATE_HUB) {

        if (HubBackButtonAt(mx, my)) {
            LoopClearPurchaseConfirmations();
            SaveGame();
            currentState = STATE_MAIN_MENU;
            MainMenuRefocus(MENU_UPGRADES);
            ForceCursor(1);
            uiDirty = 1;
            return;
        }
    }

    /* 商店/改造树左上角的返回按钮：点了就 ShopLeave（用户报退不出去） */
    if (currentState == STATE_SAFEHOUSE) {

        if (ShopBackButtonAt(mx, my)) {

            ShopLeave();
            return;
        }
    }

    if (currentState == STATE_SAFEHOUSE && shopPage == SHP_TREE) {
        if (BenchBuyButtonAt(mx,my)) { benchClickNode=-1; BenchDragEnd(); ShopActivate(); uiDirty=1; return; }
        int tab=SafehouseTabAt(mx,my);
        if(tab>=0){
            LoopClearPurchaseConfirmations();shopPage=ShopPageAtTab(tab);shopRow=0;
            CanityMouseMove(mx,my);uiDirty=1;return;
        }
        int id = BenchNodeAt(mx,my);
        if (id >= 0) BenchClick(id, 0);
        else benchClickNode = -1;
        return;
    }
    /* 技能树的 + / - 缩放按钮优先命中（点它们不该去选节点） */
    if (currentState == STATE_HUB) {

        int hit = HubZoomButtonAt(mx, my);
        if (hit != 0) {
            SkillZoomAt(hit > 0 ? 1.25f : (1.0f / 1.25f), winW / 2, winH / 2);
            uiDirty = 1;
            return;
        }
    }

    if(currentState==STATE_HUB) {
        if(HubPurchaseAt(mx,my)) {ActivateHubRow();uiDirty=1;return;}
        int id=SkillNodeHitTest(mx,my);
        if(id>=0) {hubSelection=id;ActivateHubRow();uiDirty=1;}
        return;
    }
    if (currentState == STATE_SETTINGS || currentState == STATE_HUB ||
        currentState == STATE_SAFEHOUSE || currentState == STATE_ACHIEVEMENTS ||
        currentState == STATE_BANK) {
        HitTestMenu(mx, my);
        uiDirty = 1;
    }
}

/* ==================================================================
 * 键盘按下处理 —— **平台无关**
 * ------------------------------------------------------------------
 * 2026-11-06（网页版修复）：这段逻辑原来整段长在 WindowProc 的
 * WM_KEYDOWN 里。网页端没有窗口消息，于是出现
 * "按键确实进了 keys[]，但菜单完全不动"。
 *
 * 现在抽成函数：
 *   Win32 -> WndProc 的 WM_KEYDOWN 调它（vk = wParam, repeat = lParam bit30）
 *   网页  -> 主循环里对每个 0->1 边沿调它（repeat 恒 0）
 *
 * 先处理全局快捷键/模态输入，再按状态分派；每次按键只选择一个处理器。
 * MenuKeyInput 保存本次归一化后的按键与导航语义，保留自动重复规则。
 * ================================================================== */
typedef struct MenuKeyInput {
    int vk, repeat;
    int up, down, left, right, confirm, cancel;
} MenuKeyInput;

static MenuKeyInput MenuKeyRead(int vk, int repeat) {
        int menuUp    = (vk == (int)g_bindings[ACT_MENU_UP])   || vk == 'W';
        int menuDown  = (vk == (int)g_bindings[ACT_MENU_DOWN]) || vk == 'S';
        int menuLeft  = (vk == (int)g_bindings[ACT_MENU_LEFT])  || vk == 'A';   /* v2.8 */
        int menuRight = (vk == (int)g_bindings[ACT_MENU_RIGHT]) || vk == 'D';   /* v2.8 */
        /* v1.8：空格也能确认（很多人不习惯按回车）。
           游戏里空格仍是跳脸虫的躲避键，两者不冲突。 */
        /* ==================================================================
         * 修：**确认键没有挡「键盘自动重复」**
         * ==================================================================
         * 按住 Space / Enter 时 Windows 每秒重发几十次 WM_KEYDOWN。
         * menuUp/menuDown 需要重复（连按可以滚列表），
         * 但 menuConfirm 一旦重复就是灾难：
         *
         *   设置页按 Space → 第 1 次打开弹窗
         *                  → 第 2 次立刻确认并关掉弹窗
         *   玩家看到的就是「空格没反应」。
         *
         * 同文件里 R 键（6282）和投掷槽键（6389）都判断了 bit30，
         * 只有这个聚合量漏了。给 confirm / cancel 加上。
         * ================================================================ */
        int keyRepeat   = (repeat) ? 1 : 0;
        int menuConfirm = !keyRepeat &&
                          ((vk == (int)g_bindings[ACT_MENU_CONFIRM]) || vk == VK_SPACE);
        int menuCancel  = !keyRepeat && (vk == (int)g_bindings[ACT_MENU_CANCEL]);

    if(vk==(int)g_bindings[ACT_MENU_CONFIRM] || vk==(int)g_bindings[ACT_MENU_CANCEL] ||
       (vk==VK_SPACE && menuConfirm))
        menuUp=menuDown=menuLeft=menuRight=0;
    MenuKeyInput input = { vk, repeat, menuUp, menuDown, menuLeft, menuRight, menuConfirm, menuCancel };
    return input;
}

static void KeyHandleMainMenu(const MenuKeyInput* key) {
    const int vk = key->vk;
    const int menuUp = key->up;
    const int menuDown = key->down;
    const int menuConfirm = key->confirm;
    if (!key->repeat && key->cancel && MainMenuBack()) return;
    if (!key->repeat && vk=='H' && MainMenuGuideShortcut()){HelpBookOpen();return;}
    if (!key->repeat && vk=='U' && MainMenuUnlockRole(-1,-1))return;
            {
                int nk = -1;
                if (vk >= '1' && vk <= '9')      nk = (int)vk - '1';
                else if (vk == '0')                  nk = 9;
                if (nk >= 0 && nk < MainMenuCount()) {
                    menuSelection = nk;
                    ActivateMenuItem();
                    return;
                }
            }
            if (menuUp) { menuSelection = (menuSelection + MainMenuCount() - 1) % MainMenuCount(); uiDirty = 1; }
            if (menuDown) { menuSelection = (menuSelection + 1) % MainMenuCount(); uiDirty = 1; }
            MenuGeo g = GetMenuGeo();
            if (menuSelection < g.scrollOffset) menuScrollOffsets[STATE_MAIN_MENU] = menuSelection;
            else if (menuSelection >= g.scrollOffset + g.maxVisibleRows) menuScrollOffsets[STATE_MAIN_MENU] = menuSelection - g.maxVisibleRows + 1;
            if (menuConfirm) ActivateMenuItem();

}

static void KeyHandlePaused(const MenuKeyInput* key) {
    const int menuUp = key->up;
    const int menuDown = key->down;
    const int menuConfirm = key->confirm;
    const int menuCancel = key->cancel;

            if (menuUp) { menuSelection = (menuSelection + 2) % 3; uiDirty = 1; }
            if (menuDown) { menuSelection = (menuSelection + 1) % 3; uiDirty = 1; }
            if (menuConfirm) ActivateMenuItem();
            if (menuCancel) {
                currentState = STATE_PLAYING;
                resetInputState = 1;   /* Esc 回游戏：吞掉回焦路上可能的残留按下 */
                ForceCursor(0);
                firstMouseMove = 1;
                uiDirty = 1;
            }

}

static void KeyHandleSettings(const MenuKeyInput* key) {
    const int menuUp = key->up;
    const int menuDown = key->down;
    const int menuLeft = key->left;
    const int menuRight = key->right;
    const int menuConfirm = key->confirm;
    const int menuCancel = key->cancel;

            if (settingsPopupOpen) {
                const SettingItem* it = &settings[popupItem];
                if (it->kind == SET_SLIDER) {
                    float v = *it->fvalue;
                    if (menuLeft) v -= it->fstep;
                    if (menuRight) v += it->fstep;
                    if (v < it->fmin) v = it->fmin;
                    if (v > it->fmax) v = it->fmax;
                    if (v != *it->fvalue) { *it->fvalue = v; uiDirty = 1; }
                    if(menuCancel || menuConfirm)SettingsCloseSlider(!menuCancel);
                } else {
                    int n = it->count;
                    if (menuUp) { popupSelection = (popupSelection + n - 1) % n; uiDirty = 1; }
                    if (menuDown) { popupSelection = (popupSelection + 1) % n; uiDirty = 1; }
                    if (menuConfirm) { ApplySetting(popupItem, popupSelection); settingsPopupOpen = 0; }
                    if (menuCancel) { settingsPopupOpen = 0; uiDirty = 1; }
                }
            } else {
                int n = SettingsRowCount();
                MenuGeo g = GetMenuGeo();
                if (menuUp) {
                    settingsSelection = (settingsSelection + n - 1) % n;
                    if (settingsSelection < g.scrollOffset) menuScrollOffsets[STATE_SETTINGS] = settingsSelection;
                    uiDirty = 1;
                }
                if (menuDown) {
                    settingsSelection = (settingsSelection + 1) % n;
                    if (settingsSelection >= g.scrollOffset + g.maxVisibleRows) menuScrollOffsets[STATE_SETTINGS] = settingsSelection - g.maxVisibleRows + 1;
                    uiDirty = 1;
                }
                if (menuConfirm) ActivateSettingRow();
                if (menuCancel) {
                    /* Esc 逐级上退：键位页 -> 子目录 -> 根目录 -> 退出 */
                    if (settingsPage == SETPAGE_MOVE || settingsPage == SETPAGE_ACT || settingsPage == SETPAGE_MENUKEYS) {
                        settingsPage = SETPAGE_BINDDIR;
                    } else if (settingsPage == SETPAGE_BINDDIR) {
                        settingsPage = SETPAGE_ROOT;
                    } else if (settingsPage == SETPAGE_DISPLAY || settingsPage == SETPAGE_GAME) {
                        settingsPage = SETPAGE_ROOT;
                    } else {
                        currentState = prevState;
                        SaveGame();
                    }
                    settingsSelection = 0;
                    uiDirty = 1;
                }
            }

}

static void KeyHandleGameOver(const MenuKeyInput* key) {
    if (protocolRun.story && !gameWon && key->cancel) {
        menuSelection=1;
        ActivateMenuItem();
        return;
    }
    if (key->confirm || key->cancel) ActivateMenuItem();
}

static void KeyHandleHelp(const MenuKeyInput* key) {if(!key->repeat)HelpBookKey(key->vk);}


static void KeyHandleSkillPick(const MenuKeyInput* key) {
    const int vk = key->vk;
    const int menuUp = key->up;
    const int menuDown = key->down;
    const int menuConfirm = key->confirm;

            /* v1.8：除了方向键，也接受 W/S（很多玩家习惯 WASD） */
            int up = menuUp || vk == 'W';
            int dn = menuDown || vk == 'S';
            if (up) { skillPickSel = (skillPickSel + INRUN_CHOICES - 1) % INRUN_CHOICES; uiDirty = 1; }
            if (dn) { skillPickSel = (skillPickSel + 1) % INRUN_CHOICES; uiDirty = 1; }
            if (menuConfirm && !key->repeat) CloseSkillPick();

}

static void KeyHandleSafehouse(const MenuKeyInput* key) {
    const int vk = key->vk;
    const int repeat = key->repeat;
    const int menuUp = key->up;
    const int menuDown = key->down;
    const int menuLeft = key->left;
    const int menuRight = key->right;
    const int menuConfirm = key->confirm;
    const int menuCancel = key->cancel;
    if(StationWorkshop7()){
        pinnedGroup7=-1;
        if(menuCancel && !repeat){
            if(StationGroup7()>=0)StationInspect7(-1);else ShopLeave();
        }else if(menuUp||menuLeft)ShopMoveSel(-1);
        else if(menuDown||menuRight)ShopMoveSel(1);
        else if(menuConfirm&&!repeat)ShopActivate();
        return;
    }
    if(ShopStationDetail()){
        if(menuCancel && !repeat){
            if(ShopStationPending(shopRow)||StationOption7()){StationClear7();pickupMsgTimer=0;uiDirty=1;}
            else ShopLeave();
        }else if(menuUp||menuDown)ShopMoveSel(menuUp?-1:1);
        else if(menuLeft||menuRight){
            static const int order[]={0,1,4,2,3};
            int n=0;while(n<4 && order[n]!=StationOption7())n++;
            StationFocus7(order[(n+(menuLeft?4:1))%5]);
        }else if(menuConfirm && !repeat)ShopActivate();
        return;
    }

            /* ==================================================================
             * 2026-11-05 修三个「局内改造树」操作 bug
             * ------------------------------------------------------------------
             * ① **空格买不了东西**
             *    这段「空格 = 校准」在按键处理的最前面，而且无条件 return ——
             *    空格本来也算 menuConfirm（下面 ShopActivate 会处理），
             *    却被这里整个吃掉了。改造树页按空格永远没反应。
             *    修：树页不吃空格（让给 menuConfirm）；其它页保持原行为。
             *
             * ② **买完东西画面位置会变 / 左右移动像没动**
             *    原来这里有一行**无条件**的 BenchFocusNode(shopNodeSel) ——
             *    它是「把画布硬居中到选中节点」，每次按键都跑一遍：
             *      · 按回车买东西 → 先居中再买 → 视图跳一下
             *      · 按左右移动     → 改选中后立刻居中 → 节点永远在屏幕正中，
             *                        看起来"没有左右跳跃"，只有背景在滑
             *      · 鼠标拖过画布之后按任意键 → 画布被拽回原位
             *    修：只在**真的从别的页切到树页**时居中一次。
             * ================================================================== */
            if (vk == VK_F5 && !repeat){ShopRefresh();return;}
            if (vk == VK_TAB) ShopNextPage();
            /* 只在「切到树页」这一下居中，之后不再干扰玩家的视角 */
            {
                static int s_lastShopPage = -1;
                if (shopPage != s_lastShopPage) {
                    s_lastShopPage = shopPage;
                    if (shopPage == SHP_TREE) BenchFocusNode(shopNodeSel);
                }
            }
            if (vk == VK_HOME && currentState == STATE_HUB) SkillResetView();   /* v6：技能树复位 */
            if (vk == VK_HOME && shopPage == SHP_TREE) BenchResetView();   /* v2.8 */
            if (shopPage == SHP_TREE) {
                /* 2026-11-05：**移动不再强制居中**。
                   原来每次移动都 BenchFocusNode 把画布拉回使选中节点居中，
                   结果"节点永远在屏幕正中、只有背景在滑"，玩家感觉
                   「左右跳跃没反应」。现在只改选中，画布跟着玩家的
                   拖动/滚轮走；看不见时按 HOME 复位。 */
                if (menuUp)    ShopTreeMove(0, -1);
                if (menuDown)  ShopTreeMove(0, 1);
                if (menuLeft)  ShopTreeMove(-1, 0);
                if (menuRight) ShopTreeMove(1, 0);
            } else {
                if (menuUp)      ShopMoveSel(-1);
                if (menuDown)    ShopMoveSel(1);
                /* v2.8：非树页时左右键切页（和顶部按钮一致，不用记 TAB） */
                if (menuLeft)    ShopPrevPage();
                if (menuRight)   ShopNextPage();
            }
            if (menuConfirm) ShopActivate();
            if (menuCancel) {
                /* 2026-11-05：**ESC 和 LEAVE 行走同一条出口**。
                   原来这里各写一遍，ShopLeave 补了 firstMouseMove
                   而这里漏了 —— 于是 ESC 退出仍会视角翻转。
                   一份实现，两处调用，才不会再有这种半修。 */
                ShopLeave();
            }

}

static void KeyHandleHub(const MenuKeyInput* key) {
    const int vk = key->vk;
    const int menuUp = key->up;
    const int menuDown = key->down;
    const int menuLeft = key->left;
    const int menuRight = key->right;
    const int menuConfirm = key->confirm;
    const int menuCancel = key->cancel;

            /* v6 **ESC 必须在所有页都生效** ——
               原来 ESC 处理写在分支最末尾，而银行页用了 break 提前跳出，
               结果在银行页按 ESC 完全没反应，退不出去。
               现在把 ESC 提到最前面，任何页都先判它。 */
            if (menuCancel) {
                LoopClearPurchaseConfirmations();
                SaveGame();
                currentState = STATE_MAIN_MENU;
                MainMenuRefocus(MENU_UPGRADES);
                ForceCursor(1);
                uiDirty = 1;
                return;
            }

            /* v6：**Tab 在 Hub 的 3 页之间循环** ——
               升级列表(0) → 技能树(1) → 银行(2) → 0
               原来完全没有 Tab 处理，但屏幕右上角写着 TAB PAGE x/3，
               玩家按 Tab 毫无反应。 */
            /* v6：Hub **只有一页**，Tab 不再翻页（原来会切到空的属性页） */
            /* v6：**HOME 复位** —— 原来这句写在 SAFEHOUSE 分支里，
               条件恒假，技能树的复位键永远不生效。 */
            if (vk == VK_HOME) { SkillResetView(); return; }
            if(vk==VK_TAB && !key->repeat){
                static int branch=-1;const int roots[3]={0,4,8};branch=(branch+1)%3;
                hubSelection=roots[branch];SkillCenterOn(hubSelection);uiDirty=1;return;
            }
            if(vk=='P' && !key->repeat){
                int parent=skillDefs[hubSelection].prereq;
                if(parent>=0){hubSelection=parent;SkillCenterOn(parent);uiDirty=1;}
                return;
            }
            /* v2.2 修复：原来这里只处理 ESC —— 方向键和回车一个都不响应，
               而屏幕底部明写 ENTER BUY / ARROWS MOVE。纯键盘玩家
               一分金币都花不出去，整条局外成长线等于锁死。 */
            {
                int cur = hubSelection;
                /* v6：**按边导航** —— 辐射布局里节点不在直线上，
                   col/row 加减会跳到视觉上很远的地方。
                   现在按方向 + 距离找最近的邻居。 */
                int nid = -1;
                if (menuUp)    nid = SkillNavNearest(cur, 0);
                if (menuDown)  nid = SkillNavNearest(cur, 1);
                if (menuLeft)  nid = SkillNavNearest(cur, 2);
                if (menuRight) nid = SkillNavNearest(cur, 3);
                if (1) {
                    /* v6：**退役节点（maxRank 0）跳过** ——
                       原来会停在退役节点上，详情显示 [RETIRED]、
                       买不了，玩家以为卡死。 */
                    if (nid >= 0 && skillDefs[nid].maxRank > 0) {
                        hubSelection = nid;
                        {  SkillFocusNode(nid); }
                        uiDirty = 1;
                    }
                }
                if (menuConfirm) ActivateHubRow();
            }

}

static void KeyHandleBank(const MenuKeyInput* key) {
    if(key->cancel) {CanityMouseRelease();
        CanityMenuAction();
        return;
        }
    if(LoopBankWarn()){
        if(!key->repeat && (key->left||key->right||key->vk==VK_TAB))bankChoice=!bankChoice;
        if(!key->repeat && key->confirm)LoopConfirmBankEdit();
        uiDirty=1;return;
    }
    if(!key->repeat && key->vk=='R'){bankCarryPct=savedBankCarry;bankRiskPlan=savedBankRisk;}
    int controls=BankLaunchChoices()?4:2;
    if(key->up)bankSelectedSlider=(bankSelectedSlider+controls-1)%controls;
    if(key->down||(!key->repeat&&key->vk==VK_TAB))bankSelectedSlider=(bankSelectedSlider+1)%controls;
    if(key->left)BankAdjustControl(bankSelectedSlider,-1);
    if(key->right)BankAdjustControl(bankSelectedSlider,1);
    if(!key->repeat && key->confirm)LoopConfirmBankEdit();
    uiDirty=1;
}


static void KeyHandleBestiary(const MenuKeyInput* key) {
    if(key->cancel){UiArchiveClose();currentState=STATE_MAIN_MENU;MainMenuRefocus(UiArchiveOriginAction());uiDirty=1;return;}
    if(!key->repeat && key->vk==VK_TAB){UiArchiveSetTab((UiArchiveTab()+1)%ARCHIVE_TAB_COUNT);return;}
    if(key->left){UiArchiveSetTab((UiArchiveTab()+ARCHIVE_TAB_COUNT-1)%ARCHIVE_TAB_COUNT);return;}
    if(key->right){UiArchiveSetTab((UiArchiveTab()+1)%ARCHIVE_TAB_COUNT);return;}
    if(key->vk==VK_PRIOR){UiArchiveScrollDetail(-2);return;}
    if(key->vk==VK_NEXT){UiArchiveScrollDetail(2);return;}
    int count=UiArchiveEntryCount()+1,selected=UiArchiveSelection();
    if(key->up)UiArchiveSelect((selected+count-1)%count);
    if(key->down)UiArchiveSelect((selected+1)%count);
    if(key->confirm && UiArchiveSelection()==UiArchiveEntryCount()){
        UiArchiveClose();currentState=STATE_MAIN_MENU;MainMenuRefocus(UiArchiveOriginAction());uiDirty=1;
    }
}

static void KeyHandleAchievements(const MenuKeyInput* key) {
    const int vk = key->vk;
    const int menuUp = key->up;
    const int menuDown = key->down;
    const int menuConfirm = key->confirm;
    const int menuCancel = key->cancel;

            /* v6：**分类筛选** —— 32 个平铺看不完，TAB / Q / E 切分类 */
            if (vk == VK_TAB || vk == (int)'E') { AchCycleFilter(1); menuScrollOffsets[STATE_ACHIEVEMENTS] = 0; uiDirty = 1; return; }
            if (vk == (int)'Q') { AchCycleFilter(-1); menuScrollOffsets[STATE_ACHIEVEMENTS] = 0; uiDirty = 1; return; }
            int n = AchVisibleCount() + 1;   /* +1 = Back 行 */
            if (menuUp) { achSelection = (achSelection + n - 1) % n; uiDirty = 1; }
            if (menuDown) { achSelection = (achSelection + 1) % n; uiDirty = 1; }
            MenuGeo ag = GetMenuGeo();
            if (achSelection < ag.scrollOffset) menuScrollOffsets[STATE_ACHIEVEMENTS] = achSelection;
            else if (achSelection >= ag.scrollOffset + ag.maxVisibleRows) menuScrollOffsets[STATE_ACHIEVEMENTS] = achSelection - ag.maxVisibleRows + 1;
            if (menuCancel || (menuConfirm && achSelection >= AchVisibleCount())) {
                currentState = STATE_MAIN_MENU;
                menuSelection = 0;
                uiDirty = 1;
            }

}

#include "airlock.h"

static void KeyHandlePlaying(const MenuKeyInput* key) {
    if(isMapOpen && mapFullScreen){
        if(!key->repeat){
            if(key->vk==g_bindings[ACT_MAP] || key->vk==g_bindings[ACT_PAUSE] || key->vk==VK_ESCAPE){
                mapFullScreen=0;isMapOpen=mapBeforeFull;mapBeforeFull=0;
                LoopClearInputEdges();resetInputState=1;
#ifndef CANITY_WEB
                MapCursorRefresh();
#endif
            }else if(VerticalActive()){
                if(key->vk==VK_LEFT || key->vk=='A')VHMapSelect(-1);
                if(key->vk==VK_RIGHT || key->vk=='D')VHMapSelect(1);
            }
        }
        uiDirty=1;return;
    }
    if(air.phase){
        if(AirP6External() && !AirLocker7() && (air.phase==AIR_ENTRY || air.phase==AIR_SEAL)
           && !key->repeat && key->vk==g_bindings[ACT_FLASHLIGHT]){
            if(battery>0 && !DailyPowerLostAt(posX,posY))flashlightOn=!flashlightOn;
            uiDirty=1;return;
        }
        if(AirP6External() && ShopStationPending(CounterRow()) &&
           (key->vk==g_bindings[ACT_MENU_CANCEL] || key->vk==g_bindings[ACT_PAUSE])){
            ShopStationCancel();pickupMsgTimer=0;return;
        }
        if(AirP6External() && air.phase==AIR_READY){
            if(AirP6ChargeFocused() && !key->repeat &&
               (key->vk==g_bindings[ACT_MENU_CANCEL]||key->vk==g_bindings[ACT_PAUSE])){
                CounterReset();return;
            }
            int pack=g_bindings[ACT_BACKPACK];
            if(TacticalPanelOpen()||Tact256WheelOpen()||key->vk==pack||key->vk==g_bindings[ACT_WHEEL]){
                (void)TacticalInputKey(key->vk,key->repeat);return;
            }
        }
        if(key->vk==g_bindings[ACT_PAUSE] && !key->repeat){autoPaused=0;PauseGame();}
        return;
    }
#ifndef CANITY_WEB
    if(key->vk==VK_HOME&&!shopOverlayOpen&&!isMapOpen&&!lockActive&&!calibActive&&!TacticalPanelOpen()){
        pitchRatio=0;UpdatePitch();return;
    }
#endif
    const int vk = key->vk;

        /* ================================================================
         * v7 第 51 轮：**商店浮层接管按键**
         * ================================================================ */
        {

            if (shopOverlayOpen) {
                int n = ShopRowCount();
                if (n < 1) n = 1;
                if (vk == VK_ESCAPE) {
                    shopOverlayOpen = 0;
                    ForceCursor(0);
                    resetInputState = 1;
                    uiDirty = 1;
                    return;
                } else if (vk == VK_UP) {
                    shopRow = (shopRow + n - 1) % n;
                    uiDirty = 1;
                    return;
                } else if (vk == VK_DOWN) {
                    shopRow = (shopRow + 1) % n;
                    uiDirty = 1;
                    return;
                } else if (vk == VK_RETURN || vk == VK_SPACE) {
                    if (shopRow >= n - 1) {
                        shopOverlayOpen = 0;
                        ForceCursor(0);
                        resetInputState = 1;
                    } else {
                        ShopActivate();
                    }
                    uiDirty = 1;
                    return;
                }
                return;
            }
        }

            if (vk == (int)g_bindings[ACT_PAUSE]) { autoPaused = 0; PauseGame(); }
            if(vk==g_bindings[ACT_MAP] || vk==g_bindings[ACT_MINIMAP]){
                if(!key->repeat){
                    if(vk==g_bindings[ACT_MAP]){
                        mapBeforeFull=isMapOpen;isMapOpen=1;mapFullScreen=1;VHMapSelect(0);
                    }else{
                        if(!isMapOpen && battery<=0.f && RoomThemeFreeMapRemaining()<=0.f){
                            pickupMsg=Tr("Map offline / No power","电量不足，小地图不可用");pickupMsgTimer=1.4f;uiDirty=1;return;
                        }
                        isMapOpen=1;
                    }
                    if(isMapOpen)TutorialRecordMapOpened();
                    LoopClearInputEdges();uiDirty=1;
#ifndef CANITY_WEB
                    MapCursorRefresh();
#endif
                }
                return;
            }
            if (!key->repeat && vk == (int)g_bindings[ACT_FLASHLIGHT]) {
                /* ==========================================================
                 * 2026-11-05 修：**两个规则抢手电，而且优先级判反了**
                 * ----------------------------------------------------------
                 * 旧顺序：先判战役「手电关不掉」→ 直接 return，
                 *         每日的「今天不能开手电」永远轮不到。
                 *
                 * 后果（用户报告）：「战役模式左脑打右脑又能重新开那个手电筒」
                 *   —— 战役关按 F 会无条件把手电打开，
                 *      连每日 NOLIGHT 限制和 SALVAGE keystone 都被绕过。
                 *
                 * 正确优先级：**禁止 > 强制 > 自由**
                 *   ① 禁止（每日 NOLIGHT / SALVAGE）最高 ——
                 *      它关系到每日任务的公平性，任何模式都不能覆盖它。
                 *   ② 强制（战役「关不掉」）次之。
                 *   ③ 都允许时才自由切换。
                 * ========================================================== */
                if (!FlashlightUseAllowed()) {
                    flashlightOn = 0; uiDirty = 1;
                    /* 2026-11-05：**提示必须说清是哪一个原因**。
                       原来两种情况都显示「今天不能开手电」，
                       于是买了 SALVAGE 的玩家会以为
                       「普通关卡被每日任务篡改了标志位」——
                       其实是他自己买的天赋永久禁灯。 */
                    { 
                      /* P1-1：SALVAGE 不再走到这里（它已经不拦开灯了），
                         所以只剩"每日限制"这一种原因。 */
                      if (DailyForbidLight())
                          pickupMsg = g_lang == LANG_ZH ? "今天不能开手电（每日限制）"
                                                        : "NO FLASHLIGHT TODAY (DAILY RULE)";
                      else
                          pickupMsg = g_lang == LANG_ZH ? "现在不能开手电" : "CANNOT USE FLASHLIGHT"; }
                    pickupMsgTimer = 1.6f;
                    return;
                }
                { 
                  if (CampaignFlashlightLocked()) {
                      flashlightOn = 1; uiDirty = 1;
                      pickupMsg = g_lang == LANG_ZH ? "这一关手电关不掉" : "FLASHLIGHT IS LOCKED ON";
                      pickupMsgTimer = 1.2f;
                      return;
                  } }
                if (battery > 0.0f) flashlightOn = !flashlightOn;
                uiDirty = 1;
            }

}

static int KeyHandleGlobalShortcut(int vk, int repeat) {

        /* v1.8：F11 或 Alt+Enter 切换最大化 / 还原（菜单里也能用） */
        /* v1.9：F9 导出当前帧的 UI 布局，给 tools/ui_layout_check.py 做重叠检查 */
        if (vk == VK_F9) {
            DumpUILayout("ui_layout.txt");
            return 1;
        }
        /* ==================================================================
         * v7 第 63 轮：**技能树重置入口**
         * ==================================================================
         * SkillResetAll() 之前连实现都没有（skills.h 有原型、
         * skills.c 里被 git 冲掉了），META RESET 成就因此永远拿不到。
         *
         * 入口：Hub 里按 R，**两秒内再按一次**才真的重置。
         * 破坏性操作要二次确认，但不用弹窗（弹窗会打断键盘流）。
         * ================================================================ */
        if(currentState==STATE_SAFEHOUSE && shopPage==SHP_TREE && vk=='R') {
            DWORD now=PlatTicksMs();
            if(repeat) return 1;
            if(shopRefundAt && now-shopRefundAt<2000 && shopRefundNode==shopNodeSel) { if (shopNodeSel>=BENCH_COUNT) {
                int refunded=ProtocolRefund();
                LoopClearPurchaseConfirmations();pickupMsgTimer=2;uiDirty=1;
                pickupMsg=refunded>0?Tr("ROLE NODES REFUNDED","角色节点已退款"):
                    refunded==-1?Tr("SAVE FAILED - ROLE NODES KEPT","保存失败，角色节点保持原状"):
                    refunded==-2?Tr("NO ROLE NODES TO REFUND","没有可退回的角色节点"):
                    Tr("REFUND AVAILABLE NEXT FLOOR AFTER USING AN ABILITY","本层已使用能力，下层才能退回角色节点");
                return 1;
            }
            int refunded=BenchRefundRun();
            LoopClearPurchaseConfirmations();
            pickupMsg=refunded>0?Tr("MODS RESET - GOLD REFUNDED","改造已重置，金币已退还"):
                refunded<0?Tr("SAVE FAILED - MODS KEPT","保存失败，改造保持原状"):
                Tr("NO MODS TO REFUND","没有可退回的改造");
            }
            else {shopRefundAt=now;shopRefundNode=shopNodeSel;pickupMsg=Tr("PRESS R AGAIN TO RESET MODS","再按 R 重置本局改造");}
            pickupMsgTimer=2.0f;uiDirty=1;return 1;
        }
        if(currentState==STATE_SAFEHOUSE && shopPage==SHP_SHOP && !ShopStationActive() && vk=='R') { if(!(repeat)) ShopRefresh(); return 1; }
        if (currentState == STATE_HUB && vk == 'R') {
            if (repeat) return 1;
            DWORD now = PlatTicksMs();
            if (hubRefundAt != 0 && (now - hubRefundAt) < 2000) {

                int refund=SkillResetAll();
                pickupMsg=refund>0?Tr("SKILLS RESET - GOLD REFUNDED","技能已重置，金币已退还"):
                    refund<0?Tr("SAVE FAILED - SKILLS KEPT","保存失败，技能保持原状"):
                    Tr("NO SKILLS TO REFUND","没有可退回的技能");
                pickupMsgTimer = 2.5f;
                hubRefundAt = 0;
                uiDirty = 1;
            } else {

                pickupMsg = Tr("PRESS R AGAIN TO RESET ALL SKILLS",
                               "再按一次 R 重置全部技能");
                pickupMsgTimer = 2.0f;
                hubRefundAt = now;
                uiDirty = 1;
            }
            return 1;
        }

        if (vk == VK_F11 ||
            (vk == VK_RETURN && PlatKeyDown(VK_MENU))) {
            /* v1.24：F11 改成**真全屏切换**（无边框铺满整块屏），
               原来只是最大化窗口 —— 还留着标题栏和边框，看起来像窗口化。 */
            if(repeat)return 1;
            if (PlatMinimized()) PlatRestoreWindow();
            isFullscreen = isFullscreen ? 0 : 1;
#ifdef CANITY_WEB
            WebSetFullscreen(isFullscreen);
#endif
            ApplyDisplayMode();
            uiDirty = 1;
            return 1;
        }

    return 0;
}

static int KeyHandleLock(int vk) {
        if (lockActive && currentState==STATE_PLAYING) {
            /* v3.3 **真的只认 Esc / M** ——
               注释一直这么写，代码却是「除打开键外任何键都关」，两回事。
               试玩实测：「解开锁盘时按一次 W，面板立刻消失，
               拼到一半的进度被丢掉」。玩家解谜时习惯性按 WASD，
               这个键位必然误触。
               现在白名单关闭：Esc / M / 打开锁盘的那个键（防止自动重复）。 */
            if ((int)vk == lockIgnoreVK) return 1;      /* 打开它的那一下 */
            if(vk!=g_bindings[ACT_INTERACT] && LockTuneInput(vk,0))return 1;
            if ((int)vk != VK_ESCAPE && (int)vk != 'M' && vk!=g_bindings[ACT_INTERACT]) {
                /* 其它键全部吞掉，不关面板、也不透传到游戏里 */
                return 1;
            }
            CloseLockOverlay();
            LoopFenceStoryInput();return 1;
        }

    return 0;
}

static int KeyPrepareInput(int* code, int repeat) {
    int vk = *code;
        /* 小键盘数字（NumLock 开启时是 VK_NUMPAD0..9）统一折算成主键盘数字，
           这样 1/2/3 选投掷槽位、以及改绑数字键都不会因为按小键盘而失效。 */
        if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9)
            vk = (int)('0' + (vk - VK_NUMPAD0));
        /* 改绑模式：吞掉所有按键（Esc 取消），不进菜单导航 */
        if (currentState == STATE_SETTINGS && rebindingAct >= 0) {
            RebindConsumeKey((int)vk);
            return 1;
        }
        /* v2.9：**只在游戏中才写 keys[]**。
           这是「面板里按 A/D 会漂移」的真正根因：
           按住 A/D 时 Windows 会以每秒几十次重发 WM_KEYDOWN（键盘自动重复），
           这里每次都把 keys['A'] 设回 1，而 PollInput 每帧清零一次 ——
           两条路径打架，结果就是玩家被推着走。
           菜单导航靠的是下面那些 vk 比较，不需要 keys[]。 */
        if (vk < 256 && !repeat) {
            if (currentState == STATE_PLAYING) {
                keys[vk] = 1;
                keyPressed[vk] = 1;   /* 边沿，供 QTE 消费 */
            }
        }

        /* ================================================================
         * v7 第 ㊿ 轮：**T 键在这里直接处理**
         * ================================================================
         * 原来 T 是在 Update 里读 keyPressed['T'] 的 —— 但
         * Update 里前面有若干 return / 提前分支，键很容易被跳过，
         * 而且玩家看到的症状就是「按 T 完全没反应」。
         *
         * 这里和「切投掷槽位」一样，在消息里立即处理，
         * 不依赖 Update 走到哪一行。
         * ================================================================ */
        if (!air.phase && currentState == STATE_PLAYING && vk == g_bindings[ACT_UPGRADE] && !repeat) {
            /* A copied pre-P6 floor retains its original cover service until
               legal floor regeneration. External P6 chambers never grant a
               maze-side remote purchase, even inside a hide alcove. */
            const int legacyCover=hiddenIn>=0 && ShopUsesCover();
            if(!AirCounterAccess()&&!legacyCover){HintCoverRequired();return 1;}
            /* v7 第 ㊿ 轮：**改回切状态**
               崩溃的真正原因是 ShopPriceAt() 无限递归（已修），
               不是这条状态路径。而这条路径是进改造树 / 局内强化 /
               休息 / 校准小游戏的**唯一入口**，不能没有。 */

            ShopOpen(currentLevel);
            currentState = STATE_SAFEHOUSE;
            shopPage = 0;
            shopRow = 0;
            keyPressed[g_bindings[ACT_UPGRADE]] = 0;   /* 否则 Update 里那条还会再开一次 */
            ForceCursor(1);
            uiDirty = 1;
            return 1;
        }

        /* 切投掷槽位：在消息里即时处理，后按的键立即生效。
           bit30 = 系统自动重复；按住不放时不重复覆盖，否则会压住另一个键。
           （绑到鼠标键的情况在 Update 里轮询兜底。） */
        if (currentState == STATE_PLAYING && !(repeat)) {
            if (!LoopIsMouseButton(g_bindings[ACT_SELECT_1]) &&
                vk == (int)g_bindings[ACT_SELECT_1]) LoopSelectVisibleSlot(0);
            else if (!LoopIsMouseButton(g_bindings[ACT_SELECT_2]) &&
                vk == (int)g_bindings[ACT_SELECT_2]) LoopSelectVisibleSlot(1);
            else if (!LoopIsMouseButton(g_bindings[ACT_SELECT_3]) &&
                vk == (int)g_bindings[ACT_SELECT_3]) LoopSelectVisibleSlot(2);
        }

        /* 统一菜单导航按键判断 */
        /* v1.8：W/S 也能上下选菜单（很多玩家习惯 WASD，不想切手去按方向键） */
        /* v2.2：删掉 C 键开战役 —— 它会 DeleteSave()，按错就删档。
           战役/每日已进主菜单（第 7/8 行），那里先 SaveGame。 */
        /* v2.2：同上，删掉 D 键开每日。 */
        /* v2.0：安全屋是模态的，原来只能按 ESC / 选 LEAVE 出去，
           玩家一进去就像卡住。现在按任意移动键直接关门。 */
        /* v2.2 修复：上一版加了「W/A/S/D 直接关门」，但它放在菜单导航**之前**，
           把后面本该消费 W/S 的代码整段变成死代码 —— 想用 S 往下选，面板直接关，
           再按 E 进来光标又回到第 1 行，永远够不到第 2/3 行。
           现在只在玩家**同时按住方向无关的移动键组合**（A/D 横移）时才关门，
           W/S 留给导航；想退出请按 ESC 或选 LEAVE。 */
        /* v2.9：**真的删掉了**「A/D 关门」。
           上一版我以为删了，其实补丁打到了同文案的另一处，块还在 4345 行 ——
           结果按住 A/D 面板直接被关掉，state 从 11 跳回 1，玩家立刻被推着走。
           这就是「A/D 漂移」纠缠了这么多轮的真相。 */

    *code = vk;
    return 0;
}

static int RescueShortcutNeedsShift(void) {
    for(int i=0;i<ACT_COUNT;++i)if(g_bindings[i]==P20_RESCUE_KEY)return 1;
    return 0;
}

static int DispatchKey(int vk, int repeat, int menuAction) {
    /* These Win32 values carry composition/text events, not usable bindings.
       Filter before entering a modal or cancelling its pending confirmation. */
#ifdef _WIN32
    if (vk==VK_PROCESSKEY || vk==VK_PACKET) return 0;
#endif
    /* A held key is not a new binding or a second conflict confirmation. */
    if (repeat && currentState==STATE_SETTINGS && rebindingAct>=0) return 0;

    /* If F8 was rebound, pressing Shift again is part of the advertised
     * second chord, not an unrelated key that dismisses the quote. */
    if((vk!=P20_RESCUE_KEY && (vk!=VK_SHIFT || !RescueShortcutNeedsShift())) ||
       currentState!=STATE_PLAYING || ProtocolCinematicActive())Plan20CancelRescueQuote();
#ifndef CANITY_WEB
    if(currentState==STATE_MULTIPLAYER) {
        UiMultiplayerKeyDown(vk, repeat);
        return 0;
    }
#endif
    if(currentState==STATE_HELP) {
        if(!repeat) {
            if(menuAction>=0 || HelpBookSearching()) { HelpBookKey(vk); return 0; }
            if(vk==(int)g_bindings[ACT_MENU_UP] || vk=='W')vk=VK_UP;
            else if(vk==(int)g_bindings[ACT_MENU_DOWN] || vk=='S')vk=VK_DOWN;
            else if(vk==(int)g_bindings[ACT_MENU_LEFT] || vk=='A')vk=VK_LEFT;
            else if(vk==(int)g_bindings[ACT_MENU_RIGHT] || vk=='D')vk=VK_RIGHT;
            HelpBookKey(vk);
        }
        return 0;
    }
    if (ProtocolCinematicActive()) {
        if (!repeat && (vk==VK_ESCAPE || vk==VK_RETURN || vk==VK_SPACE))ProtocolCinematicSkip();
        return 0;
    }
    if(menuAction<0 && LoopStoryInputBlocked(vk))return 0;
    if(LoopRunReplacementPending()){
        if(!repeat){if(vk==VK_ESCAPE || vk=='N')LoopResolveRunReplacement(0);else if(vk=='Y')LoopResolveRunReplacement(1);else if(vk==VK_LEFT || vk==VK_RIGHT || vk==VK_TAB){LoopToggleRunReplacement();}else if(vk==VK_RETURN || vk==VK_SPACE)LoopResolveRunReplacement(LoopRunReplacementChoice());}return 0;
    }
    /* Reject invalid public/platform input before locks, rebinding or indexing. */
    if (vk <= 0 || vk >= 256) return 0;
    if(currentState==STATE_PLAYING && isMapOpen && mapFullScreen){
        MenuKeyInput key=MenuKeyRead(vk,repeat);
        KeyHandlePlaying(&key);return 0;
    }
    if(exitChoiceOpen && currentState==STATE_PLAYING){
        if(repeat)return 0;
        if(vk>=VK_NUMPAD0 && vk<=VK_NUMPAD9)vk='0'+vk-VK_NUMPAD0;
        if(menuAction==ACT_MENU_CANCEL)vk=VK_ESCAPE;
        else if(menuAction==ACT_MENU_CONFIRM)vk=VK_RETURN;
        else if(menuAction==ACT_MENU_UP || menuAction==ACT_MENU_DOWN ||
                menuAction==ACT_MENU_LEFT || menuAction==ACT_MENU_RIGHT)vk=VK_TAB;
        else if(vk!='1' && vk!='2') {
            MenuKeyInput key=MenuKeyRead(vk,0);
            if(key.cancel)vk=VK_ESCAPE;
            else if(key.confirm)vk=VK_RETURN;
            else if(key.up || key.down || key.left || key.right)vk=VK_TAB;
        }
        RunExitChoiceKey(vk);
        return 0;
    }
    if(currentState==STATE_PLAYING && guideMode && tutorialDone) {
        MenuKeyInput key=MenuKeyRead(vk,repeat);
        if(menuAction==ACT_MENU_CANCEL || key.cancel)keyPressed[g_bindings[ACT_MENU_CANCEL]]=1;
        else if(menuAction==ACT_MENU_CONFIRM || key.confirm)keyPressed[g_bindings[ACT_MENU_CONFIRM]]=1;
        return 0;
    }
    /* Keyboard repeats belong to the screen that received the physical
       press. A chart ending while W is held must not navigate Recovery. */
    static unsigned rhythmOwnedKeys;
    const char *rhythmLanes="QWER";
    const char *rhythmLane=menuAction<0 ? strchr(rhythmLanes,vk) : NULL;
    unsigned rhythmKey=rhythmLane && *rhythmLane ? 1u<<(rhythmLane-rhythmLanes) : 0;
    if(!repeat)rhythmOwnedKeys&=~rhythmKey;
    if(calibActive && (currentState==STATE_PLAYING || currentState==STATE_SAFEHOUSE)) {
        rhythmOwnedKeys|=rhythmKey;
        if(!repeat)CalibInputKey(vk);
        return 0;
    }
    if(repeat && (rhythmOwnedKeys&rhythmKey)!=0)return 0;
    /* 2026-11-16（用户要求）：移除 K 键直接开小游戏的入口。
       原来按一下 K 就在任意位置启动音游，容易误触；现在只有
       藏身点内（空格/交互）与安全屋"休整服务"能进小游戏。 */
    if (currentState == STATE_PLAYING && hiddenIn >= 0 && CalibOutroActive() &&
        (strchr("QWER", vk) || vk == g_bindings[ACT_INTERACT])) return 0;
    if (KeyHandleLock(vk)) return 0;
    /* Station hotkeys own this edge before quick slots, old settings and room UI.
       An open modal retains priority. Never grant remote access from the maze. */
    if(currentState==STATE_PLAYING && air.phase && !lockActive && !calibActive &&
       !TacticalPanelOpen() && !Tact256WheelOpen() && vk==g_bindings[ACT_UPGRADE]){
        if(!repeat)AirRequestShop();
        return 0;
    }
    if (vk==g_bindings[ACT_ROOM_DETAILS] && currentState==STATE_PLAYING && RoomThemeGuideVisible() &&
        !lockActive && !TacticalPanelOpen() &&
        !(isMapOpen && mapFullScreen)) {
        if (!repeat) { roomTheme.guideExpanded=!roomTheme.guideExpanded;uiDirty=1; }
        return 0;
    }
    if(UiTrainingControlsKey(vk,repeat))return 0;
    if(TacticalInputKey(vk,repeat) || UiArchiveTierKey(vk) || PracticeDrillInput256(vk,repeat))return 0;
    if(currentState==STATE_PLAYING && trainingMode && !guideMode && CanityRules256Active() &&
       (vk==0x75 || vk==0x76) && !repeat && !LoopGameplayKeyBound(vk) && !lockActive && !calibActive && !exitChoiceOpen){
        SysTrainingConfig *cfg=Sys256TrainingCfg();
        if(vk==0x75)cfg->tierOverride=(cfg->tierOverride+1)%4;
        else cfg->aiPaused=!cfg->aiPaused;
        uiDirty=1;
        return 0;
    }
    /* Guide-to-practice is a training-only shortcut, never a live-run path. */
    if(currentState==STATE_PLAYING && trainingMode && guideMode && vk=='B' && !LoopGameplayKeyBound(vk) && !repeat && !calibActive){
        LoopFenceStoryInput();LoopQueueStart(START_TRAINING,0);StartGame();return 0;
    }
    if(currentState==STATE_SAFEHOUSE && air.phase==AIR_READY && !calibActive && vk==g_bindings[ACT_UPGRADE]){
        if(!repeat)ShopLeave();
        return 0;
    }
    if(ShopStationActive() && currentState==STATE_SAFEHOUSE && !ShopStationDetail() && vk==VK_F5)return 0;
    if(currentState==STATE_SAFEHOUSE && shopPage==SHP_SHOP && vk==VK_F5) {if(!repeat)ShopRefresh();return 0;}
    if (menuAction<0 && rebindingAct<0 && KeyHandleGlobalShortcut(vk, repeat)) return 0;
    if (vk==P20_RESCUE_KEY && currentState==STATE_PLAYING) {
        if((!RescueShortcutNeedsShift() || keys[VK_SHIFT]) && Plan20RescuePress(PlatTicksMs(),repeat))return 0;
    }
    if (KeyPrepareInput(&vk, repeat)) return 0;
    MenuKeyInput key = menuAction<0 ? MenuKeyRead(vk, repeat) :
        (MenuKeyInput){vk,0,menuAction==ACT_MENU_UP,menuAction==ACT_MENU_DOWN,
            menuAction==ACT_MENU_LEFT,menuAction==ACT_MENU_RIGHT,
            menuAction==ACT_MENU_CONFIRM,menuAction==ACT_MENU_CANCEL};
    /* Select exactly one handler; state changes do not redispatch this key. */
    switch (currentState) {
    case STATE_MAIN_MENU: KeyHandleMainMenu(&key); break;
    case STATE_PAUSED: KeyHandlePaused(&key); break;
    case STATE_SETTINGS: KeyHandleSettings(&key); break;
    case STATE_GAMEOVER: KeyHandleGameOver(&key); break;
    case STATE_HELP: KeyHandleHelp(&key); break;
    case STATE_SKILL_PICK: KeyHandleSkillPick(&key); break;
    case STATE_SAFEHOUSE: KeyHandleSafehouse(&key); break;
    case STATE_HUB: KeyHandleHub(&key); break;
    case STATE_BANK: KeyHandleBank(&key); break;
    case STATE_BESTIARY: KeyHandleBestiary(&key); break;
    case STATE_ACHIEVEMENTS: KeyHandleAchievements(&key); break;
    case STATE_PLAYING: KeyHandlePlaying(&key); break;
    default: break;
    }
    return 0;
}

int CanityKeyDown(int vk, int repeat) { if(!repeat)WrenchCancelEdgeP6(vk,1);return DispatchKey(vk,repeat,-1); }

void CanityGamepadMenuAction(ActionId action) {
    /* Use canonical modal keys; never run a rebound number/letter's shortcut. */
    static const int canonical[]={VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,VK_RETURN,VK_ESCAPE};
    if((currentState==STATE_PLAYING && !exitChoiceOpen && !ProtocolCinematicActive() && !tutorialDone) ||
       action<ACT_MENU_UP || action>ACT_MENU_CANCEL)return;
    DispatchKey(canonical[action-ACT_MENU_UP],0,action);
}

#ifndef CANITY_WEB
/* 地图形态变了之后刷新鼠标状态：**只有全屏图**才释放光标。
   小地图是角落叠层，鼠标继续锁在中心，边走边看。 */

/* ==================== 世界 · 关卡 ==================== */
static void MapCursorRefresh(void) {
    int wantCursor = (isMapOpen && mapFullScreen) ? 1 : 0;
    ForceCursor(wantCursor);
    if (wantCursor) /* 2026-11-06（R4）：光标样式归平台层；ForceCursor(1) 已处理可见性 */
    firstMouseMove = 1;
    uiDirty = 1;
}

static int WindowCampaignPointer(void) {
    return ProtocolCinematicActive() || LoopRunReplacementPending() || (guideMode && tutorialDone);
}
static LRESULT WindowMouseMove(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    (void)uMsg; (void)wParam;
    if(currentState==STATE_HELP){
        int x=(short)LOWORD(lParam),y=(short)HIWORD(lParam);
        MouseToLogical(&x,&y);CanityMouseMove(x,y);
        if(hwnd){
            TRACKMOUSEEVENT tracking={sizeof(tracking),TME_LEAVE,hwnd,0};
            TrackMouseEvent(&tracking);
        }
        return 0;
    }
    if (currentState==STATE_PLAYING && exitChoiceOpen) {
        RunExitChoicePointer();
        return 0;
    }
    if(calibActive || ProtocolCinematicActive() || LoopRunReplacementPending() ||
       (currentState==STATE_PLAYING && guideMode && tutorialDone)){
        firstMouseMove=1;
        return 0;
    }
    if(currentState!=STATE_PLAYING || lockActive || TacticalPanelOpen() || UiTrainingControlsActive() ||
       (isMapOpen && mapFullScreen)){
        int x=(short)LOWORD(lParam),y=(short)HIWORD(lParam);
        MouseToLogical(&x,&y); /* lParam is client pixels; convert once. */
        if(currentState==STATE_SAFEHOUSE && hwnd){
            TRACKMOUSEEVENT tracking={sizeof(tracking),TME_LEAVE,hwnd,0};
            TrackMouseEvent(&tracking);
        }
        if(lockActive || TacticalPanelOpen() || UiTrainingControlsActive()){
            g_mousePos.x=x;g_mousePos.y=y;uiDirty=1;return 0;
        }
        if(currentState==STATE_HUB && SkillIsDragging()){
            SkillDragMove(x,y);return 0;
        }
        if(currentState==STATE_SAFEHOUSE && shopPage==SHP_TREE)BenchDragMove(x,y);
        if(currentState==STATE_SETTINGS){
            if(rebindingAct>=0)return 0;
            if(settingsPopupOpen && sliderDragging && popupItem>=0 &&
               popupItem<SETTING_COUNT && settings[popupItem].kind==SET_SLIDER){
                const SettingItem *it=&settings[popupItem];
                float v=SliderXToValue(GetPopupGeo(),x,it->fmin,it->fmax,it->fstep);
                if(v!=*it->fvalue){*it->fvalue=v;uiDirty=1;}
                return 0;
            }
        }
        CanityMouseMove(x,y);
        return 0;
    }

    /* Only focused gameplay owns relative camera movement and recentering. */
    RECT client;
    POINT current;
    if(!hwnd || GetForegroundWindow()!=hwnd || !GetClientRect(hwnd,&client) ||
       !GetCursorPos(&current)){
        firstMouseMove=1;
        return 0;
    }
    POINT center={(client.right-client.left)/2,(client.bottom-client.top)/2};
    ClientToScreen(hwnd,&center);
    if(firstMouseMove){
        firstMouseMove=0;
    }else if(current.x==center.x && current.y==center.y){
        return 0;
    }else{
        CanityMouseLook(current.x-lastMousePos.x,current.y-lastMousePos.y);
    }
    SetCursorPos(center.x,center.y);
    lastMousePos=center;
    return 0;
}

static LRESULT WindowMouseWheel(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    (void)hwnd; (void)uMsg; (void)wParam; (void)lParam;

    if(currentState==STATE_SETTINGS || currentState==STATE_BESTIARY || currentState==STATE_HELP || currentState==STATE_HUB ||
       currentState==STATE_PLAYING || (currentState==STATE_SAFEHOUSE && shopPage==SHP_TREE)){
        POINT point={(short)LOWORD(lParam),(short)HIWORD(lParam)};
        if(hwnd && !ScreenToClient(hwnd,&point))return 0;
        int x=point.x,y=point.y;MouseToLogical(&x,&y);
        CanityMouseWheel(GET_WHEEL_DELTA_WPARAM(wParam),x,y);return 0;
    }
            /* 鼠标滚轮滚动菜单 */
            if (currentState != STATE_PLAYING && !settingsPopupOpen) {
                int delta = GET_WHEEL_DELTA_WPARAM(wParam);
                MenuGeo g = GetMenuGeo();
                if (g.count > g.maxVisibleRows) {
                    int maxOffset = g.count - g.maxVisibleRows;
                    if (maxOffset < 0) maxOffset = 0;
                    if (delta > 0) {
                        /* 向上滚动 */
                        menuScrollOffsets[currentState] = (menuScrollOffsets[currentState] > 0) ? menuScrollOffsets[currentState] - 1 : 0;
                    } else if (delta < 0) {
                        /* 向下滚动 */
                        menuScrollOffsets[currentState] = (menuScrollOffsets[currentState] < maxOffset) ? menuScrollOffsets[currentState] + 1 : maxOffset;
                    }
                    uiDirty = 1;
                    InvalidateRect(g_hwnd, NULL, FALSE);  /* 强制重绘 */
                }
            }
            return 0;
}

static LRESULT WindowLeftDown(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    (void)hwnd; (void)uMsg; (void)wParam; (void)lParam;
    if(currentState==STATE_MULTIPLAYER || currentState==STATE_HELP){ClickMenu((short)LOWORD(lParam),(short)HIWORD(lParam));return 0;}
    if (currentState == STATE_PLAYING && exitChoiceOpen) {
        int x = (short)LOWORD(lParam), y = (short)HIWORD(lParam);
        MouseToLogical(&x, &y);
        CanityMouseClick(x, y);
        return 0;
    }
    if(currentState==STATE_BESTIARY){int x=(short)LOWORD(lParam),y=(short)HIWORD(lParam);MouseToLogical(&x,&y);if(UiArchivePreviewDragBegin(x,y))PlatSetCapture(1);else CanityMouseClick(x,y);return 0;}
    if(currentState==STATE_BANK || (currentState==STATE_SAFEHOUSE && shopPage!=SHP_TREE)) {
        int x=(short)LOWORD(lParam),y=(short)HIWORD(lParam);MouseToLogical(&x,&y);CanityMouseClick(x,y);
        if(bankPointerSlider>=0)PlatSetCapture(1);
        return 0;
    }

            /* v6：**技能树拖拽平移** —— 按下即开始拖，和改造树一致 */
            if (currentState == STATE_HUB) {
                int wx = (short)LOWORD(lParam), wy = (short)HIWORD(lParam);
                POINT pt = { wx, wy };
                /* lParam is already in client coordinates. */
                int dx = pt.x, dy = pt.y;
                MouseToLogical(&dx, &dy);
                /* ==================================================
                 * 2026-11-08（用户实机反馈）：**返回键和 +/- 按钮点了没反应**
                 * --------------------------------------------------
                 * 原来这里无条件 SkillDragStart + return 0 ——
                 * 技能树里每一次左键按下都被"拖拽"吞掉，按钮永远轮不到。
                 * 现在先问按钮，都没命中才开始拖。
                 * ================================================== */
                {

                    if(HubPurchaseAt(dx,dy)) {CanityMouseClick(dx,dy);return 0;}
                    if (HubBackButtonAt(dx, dy)) {
                        SaveGame();
                        currentState = STATE_MAIN_MENU;
                        MainMenuRefocus(MENU_UPGRADES);
                        ForceCursor(1);
                        uiDirty = 1;
                        return 0;
                    }
                    {
                        int hit = HubZoomButtonAt(dx, dy);
                        if (hit != 0) {
                            SkillZoomAt(hit > 0 ? 1.25f : (1.0f / 1.25f),
                                        winW / 2, winH / 2);
                            uiDirty = 1;
                            return 0;
                        }
                    }
                }
                SkillDragStart(dx, dy);
                return 0;
            }
            if(currentState==STATE_PLAYING && trainingMode && !guideMode){
                int x=(short)LOWORD(lParam),y=(short)HIWORD(lParam);MouseToLogical(&x,&y);
                if(UiTrainingControlsClick(x,y))return 0;
            }
            if(TacticalPanelOpen()){int x=(short)LOWORD(lParam),y=(short)HIWORD(lParam);MouseToLogical(&x,&y);TacticalInputClick(x,y);return 0;}
            /* v3.0：锁盘打开时，鼠标全部归锁盘 */
            if (lockActive) {
                int lx = (short)LOWORD(lParam), ly = (short)HIWORD(lParam);
                MouseToLogical(&lx, &ly);
                LockClick(lx, ly);
                uiDirty = 1;
                return 0;
            }
            if(currentState==STATE_SAFEHOUSE && shopPage==SHP_TREE){
                int x=(short)LOWORD(lParam),y=(short)HIWORD(lParam);
                MouseToLogical(&x,&y);
                if(ShopBackButtonAt(x,y) || SafehouseTabAt(x,y)>=0 ||
                   BenchBuyButtonAt(x,y) || BenchNodeAt(x,y)>=0){
                    CanityMouseClick(x,y);
                }else{
                    benchClickNode=-1;
                    BenchDragStart(x,y);
                }
                return 0;
            }
            int mx = (short)LOWORD(lParam), my = (short)HIWORD(lParam);

            /* v2.2 修复：原来这里无条件 CloseSkillPick() ——
               点面板外、点边框、误点一下都算选定（一局 24 层要弹 23 次）。
               现在必须真的点在某张卡上。 */
            if (currentState == STATE_SKILL_PICK) {
                ClickMenu(mx, my);
                return 0;
            }
            if (currentState != STATE_PLAYING) {
                /* 改绑模式：点击也可以绑定为「鼠标左键」 */
                if (currentState == STATE_SETTINGS && rebindingAct >= 0) {
                    RebindConsumeKey(VK_LBUTTON);
                    return 0;
                }
                ClickMenu(mx, my);
            }
            return 0;
}

static LRESULT WindowSizeChanged(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    (void)hwnd; (void)uMsg; (void)wParam; (void)lParam;

            /* v2.2 重大修复（用户实测：窗口一大，UI 全是毛病）：
             *
             * 原来这里**只重建渲染缓冲，从不更新 winW/winH**。
             * 而 winW/winH 是"窗口客户区尺寸"，被用在四处关键地方：
             *   ① UIS() / TextHeightWin() / TextScale() —— 整个 UI 的布局与字号
             *   ② MouseToLogical()                        —— 鼠标坐标换算
             *   ③ GetMenuGeo() 的面板位置
             *   ④ 呈现路径的拉伸目标
             * 于是窗口拉到 1644x997 后，UI 仍按 800x600 排版：面板只占左半边，
             * 鼠标点击按错的坐标命中。用户看到的"一大就全是 bug"就是这个。
             *
             * 现在：客户区一变就同步 winW/winH，再重建缓冲、重算投影、重排 UI。 */
            RECT cr;
            if (GetClientRect(g_hwnd, &cr) && cr.right > 0 && cr.bottom > 0) {
                int nw = (int)cr.right, nh = (int)cr.bottom;
                if (nw != clientW || nh != clientH) {
                    clientW = nw;
                    clientH = nh;
                    /* Explicit presets are independent of the client. Resizing
                       a window must not throw away the 2K frame and its caches. */
                    if (resIndex==RES_AUTO) InitPixels();
                    SyncWindowSize();
                    ApplyFov();
                    if(currentState==STATE_HELP){
                        int x=-1,y=-1;
                        if(hwnd && GetForegroundWindow()==hwnd){PlatCursorPos(&x,&y);MouseToLogical(&x,&y);}
                        HelpBookMouseMove(x,y);
                    }
                    uiDirty = 1;
                }
            }
            return 0;
}

/* These actions require the same event edge as their keyboard bindings.
 * Movement, interaction, item slots and the throw/wrench pair still use
 * PollInput. Left click remains pointer control in menus and overlays. */
static int NativeMouseBindingDown(int vk) {
    if (currentState==STATE_SETTINGS && rebindingAct>=0) {
        CanityKeyDown(vk,0);
        return 1;
    }
    if (currentState==STATE_PLAYING) {
        if (lockActive || calibActive || TacticalPanelOpen() || ProtocolCinematicActive()) return 0;
        if (exitChoiceOpen && vk==VK_LBUTTON) return 0;
        if (!exitChoiceOpen && vk!=g_bindings[ACT_WHEEL] && vk!=g_bindings[ACT_PAUSE] &&
            vk!=g_bindings[ACT_MAP] && vk!=g_bindings[ACT_FLASHLIGHT]) return 0;
    } else if (vk==VK_LBUTTON) return 0;
    CanityKeyDown(vk,0);
    return 1;
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_CHAR:
            if(currentState==STATE_HELP){HelpBookText((unsigned)wParam);return 0;}
            if(currentState==STATE_MULTIPLAYER){UiMultiplayerChar((unsigned)wParam);return 0;}
            break;
        case WM_CLOSE:
            if(BankSettlementPending()) {
                if(BankRetrySettlement()){DestroyWindow(hwnd);return 0;}
            } else {
                SaveGame();
                if(g_saveState==1){DestroyWindow(hwnd);return 0;}
            }
            if(currentState==STATE_PLAYING)PauseGame();
            UiShowActionError(Tr("Save failed. Close again to retry.",
                                 "保存失败。再次关闭窗口可重试。"));
            uiDirty=1;
            return 0;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            BeginPaint(hwnd, &ps);
            EndPaint(hwnd, &ps);
            uiDirty = 1;
            return 0;
        }

        case WM_DISPLAYCHANGE:
            if(g_hwnd==hwnd && !IsIconic(hwnd))ApplyDisplayMode();
            return 0;
        case WM_DPICHANGED:
            if(g_hwnd==hwnd && !IsIconic(hwnd) && lParam){
                RECT r=*(RECT*)lParam;
                MONITORINFO mi={0};mi.cbSize=sizeof(mi);
                if(GetMonitorInfo(MonitorFromRect(&r,MONITOR_DEFAULTTONEAREST),&mi)){
                    if(isFullscreen)r=mi.rcMonitor;
                    else{
                        RECT a=mi.rcWork;
                        LONG w=(LONG)fmin(r.right-r.left,a.right-a.left),h=(LONG)fmin(r.bottom-r.top,a.bottom-a.top);
                        r.left=(LONG)fmax(a.left,fmin(r.left,a.right-w));
                        r.top=(LONG)fmax(a.top,fmin(r.top,a.bottom-h));
                        r.right=r.left+w;r.bottom=r.top+h;
                    }
                }
                SetWindowPos(hwnd,NULL,r.left,r.top,r.right-r.left,r.bottom-r.top,
                             SWP_NOZORDER|SWP_NOACTIVATE);
            }
            return 0;
        case WM_SIZE: return WindowSizeChanged(hwnd, uMsg, wParam, lParam);

        case WM_ACTIVATE:
            uiDirty = 1;
            if (LOWORD(wParam) == WA_INACTIVE) {
    Plan20CancelRescueQuote();
                LoopClearInputEdges();
                LoopCancelTransientInput();
                if (currentState == STATE_PLAYING) { autoPaused = 1; PauseGame(); }
            } else {
                /* 窗口重新获得焦点：若是因失焦自动暂停，则自动恢复 */
                if (currentState == STATE_PAUSED && autoPaused && prevState == STATE_PLAYING) {
                    currentState = STATE_PLAYING;
                    resetInputState = 1;   /* 鼠标在失焦期间的按下对游戏不可见，需重同步边沿 */
                    ForceCursor(0);
                    firstMouseMove = 1;
                    uiDirty = 1;
                }
            }
            return 0;

        case WM_KILLFOCUS:
            if(currentState==STATE_HELP)HelpBookMouseMove(-1,-1);
    Plan20CancelRescueQuote();
            mapBeforeFull=0;
            if(!mapFullScreen)isMapOpen=0;
            /* Losing focus may swallow the key release. */
            LoopClearInputEdges();
            LoopCancelTransientInput();
            PlatSetCapture(0);
            return 0;

        case WM_SETFOCUS:
            firstMouseMove = 1;
            return 0;

        case WM_SETCURSOR:
            if (LOWORD(lParam) == HTCLIENT) {
                /* 游戏中（含小窗地图）隐藏光标 —— 鼠标是锁定的。
                   只有全屏地图才显示箭头光标。 */
                int mouseFree = (currentState != STATE_PLAYING) ||
                                (isMapOpen && mapFullScreen) || lockActive || (exitChoiceOpen && exitPointerVisible) || calibActive || TacticalPanelOpen() || UiTrainingControlsActive() || WindowCampaignPointer();
                SetCursor(mouseFree ? LoadCursor(NULL, IDC_ARROW) : NULL);
                return TRUE;
            }
            break;

        case WM_MOUSEMOVE: return WindowMouseMove(hwnd, uMsg, wParam, lParam);

        case WM_MOUSELEAVE:
            if(currentState==STATE_HELP || currentState==STATE_SAFEHOUSE)CanityMouseMove(-1,-1);
            return 0;

        case WM_MOUSEWHEEL: return WindowMouseWheel(hwnd, uMsg, wParam, lParam);

        case WM_LBUTTONDOWN:
            WrenchCancelEdgeP6(VK_LBUTTON,1);
            if(currentState==STATE_HELP)return WindowLeftDown(hwnd,uMsg,wParam,lParam);
            if(ProtocolCinematicSkip() || NativeMouseBindingDown(VK_LBUTTON))return 0;
            return WindowLeftDown(hwnd, uMsg, wParam, lParam);

        case WM_RBUTTONDOWN:
            WrenchCancelEdgeP6(VK_RBUTTON,1);
            NativeMouseBindingDown(VK_RBUTTON);
            return 0;

        case WM_MBUTTONDOWN:
            WrenchCancelEdgeP6(VK_MBUTTON,1);
            NativeMouseBindingDown(VK_MBUTTON);
            return 0;

        case WM_RBUTTONUP: CanityKeyUp(VK_RBUTTON); return 0;
        case WM_MBUTTONUP: CanityKeyUp(VK_MBUTTON); return 0;
        case WM_LBUTTONUP:
            CanityKeyUp(VK_LBUTTON);
            if(currentState==STATE_BANK||currentState==STATE_BESTIARY) {CanityMouseRelease();PlatSetCapture(0);return 0;}
            /* 2026-11-05：松开要通知锁盘 —— 过载的判定就发生在这一刻 */
            if (lockActive) {
                LockHoldEnd();
                uiDirty = 1;
                return 0;
            }
            if (currentState == STATE_HUB) {
                /* 修：没拖动就当成单击 —— 选中鼠标下的节点（见 ui.c 的注释） */

                int wasClick = SkillDragWasClick();
                SkillDragEnd();
                if (wasClick) {
                    int mx = (short)LOWORD(lParam), my = (short)HIWORD(lParam);
                    POINT pt = { mx, my };
                    int dx = pt.x, dy = pt.y;
                    MouseToLogical(&dx, &dy);
                    CanityMouseClick(dx,dy);
                }
                return 0;
            }
            BenchDragEnd();   /* v2.9：结束画布拖拽 */
            if (sliderDragging) {
                PlatSetCapture(0);
            }
            sliderDragging = 0;
            return 0;

        case WM_CAPTURECHANGED:
            UiArchivePreviewRelease();bankPointerSlider=-1;
            CancelPointerDrag();
            return 0;

        case WM_KEYDOWN: {
            int vk=(int)wParam;
            if(currentState==STATE_SETTINGS && rebindingAct>=0){
                if(vk==VK_SHIFT) {
                    UINT scan=(UINT)(lParam>>16)&0xff;
                    UINT mapped=MapVirtualKeyW(scan,MAPVK_VSC_TO_VK_EX);
                    if(mapped==VK_LSHIFT || mapped==VK_RSHIFT)vk=(int)mapped;
                } else if(vk==VK_CONTROL || vk==VK_MENU) {
                    int extended=(lParam&(1L<<24))!=0;
                    vk=(vk==VK_CONTROL?VK_LCONTROL:VK_LMENU)+extended;
                }
            }
            return CanityKeyDown(vk,(lParam&(1L<<30))!=0);
        }

        case WM_KEYUP: {
            /* 锁盘打开键松开后，才允许它重新作为「任意键退出」 */
            if ((int)wParam == lockIgnoreVK) lockIgnoreVK = 0;
            /* 与 WM_KEYDOWN 保持同一套折算，否则小键盘数字的 keys[] 会卡在按下状态 */
            if (wParam >= VK_NUMPAD0 && wParam <= VK_NUMPAD9)
                wParam = (WPARAM)('0' + (wParam - VK_NUMPAD0));
            /* v2.5：松开 TAB 立刻关掉小地图（按住才看） */
            CanityKeyUp((int)wParam);
            return 0;
        }
    }
    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}
#endif

/* 编译期守卫：表项数必须与 common.h 里的常量一致。
   常见坑：往 settings[] 里加了一项却忘了改 SETTING_COUNT，
   那样跨文件的 extern 数组尺寸会对不上。 */
typedef char settingsSizeCheck[(sizeof(settings) / sizeof(settings[0]) == SETTING_COUNT) ? 1 : -1];
typedef char optKeysSizeCheck[(sizeof(optKeys) / sizeof(optKeys[0]) == OPT_KEY_COUNT) ? 1 : -1];
typedef char optKeyVKsSizeCheck[(sizeof(optKeyVKs) / sizeof(optKeyVKs[0]) == OPT_KEY_COUNT) ? 1 : -1];

/* Player skill timers (not owned by the wrench state machine). */

