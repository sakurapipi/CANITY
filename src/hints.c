/*
 * Canity — 一次性教学提示（v7 方案 B4）
 *
 * 为什么不写进 TUT_* 状态机
 * ──────────────────────────
 * 那个状态机是「按顺序推进的引导流程」，改它风险高。
 * 这里要的是**「第一次发生某件事时提示一次就再也不出现」** ——
 * 完全独立的一层，不碰原流程。
 *
 * 用法：任何地方调 HintOnce(HINT_XXX)，只有当次生效。
 * 存档不记，每局重来（新手每一局都该看到）。
 */
#include "common.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "hints.h"
#include "shop.h"
#include "airlock.h"
#include "calibration.h"
#include "lockbox.h"
#include "state.h"
#include "loop_private.h"
#include "tactical_tools.h"
#include "tactical_256.h"
#include "audio.h"
#include "lang.h"

static int hintSeen[HINT_COUNT];
static char actionText[176];
static int actionId=-1;
void HintCancelAction(void){
    if(pickupMsg==actionText){pickupMsg=NULL;pickupMsgTimer=0;}
    actionId=-1;
}
static void actionHint(int id,const char *en,const char *zh,int action){
    actionId=id;
    snprintf(actionText,sizeof actionText,Tr(en,zh),VkName(g_bindings[action]));
    pickupMsg=actionText;pickupMsgTimer=2.f;
}
void HintCoverRequired(void){
    actionId=HINT_HIDE_SHOP;
    if(!g_bindings[ACT_UPGRADE])
        snprintf(actionText,sizeof actionText,"%s",Tr("Bind Workbench in Settings.","请在设置中绑定改造台按键。"));
    else if(ShopUsesCover())
        snprintf(actionText,sizeof actionText,Tr("Use %s to hide, then %s for supplies.","按 %s 藏身，再按 %s 打开补给。"),
                 VkName(g_bindings[ACT_INTERACT]),VkName(g_bindings[ACT_UPGRADE]));
    else if(AirP6External() && !AirP6HasOutgoing())
        snprintf(actionText,sizeof actionText,"%s",Tr("No workbench on this floor.","本层没有改造台。"));
    else
        snprintf(actionText,sizeof actionText,Tr("Seal the station, then press %s for the workbench.","进入中转站并封舱，再按 %s 使用改造台。"),VkName(g_bindings[ACT_UPGRADE]));
    pickupMsg=actionText;pickupMsgTimer=2.f;
}
void HintUpdateAction(void){
    if(actionId<0)return;
    if(pickupMsg!=actionText || currentState!=STATE_PLAYING || lockActive || calibActive ||
       (isMapOpen && mapFullScreen) || TacticalPanelOpen() || Tact256WheelOpen() ||
       hiddenIn>=0 || (actionId==HINT_THROW && !isCharging) ||
       (actionId==HINT_BATTERY && (cranking || battery>=BatteryMax()*.2f)))HintCancelAction();
}

void HintsReset(void) {
    HintCancelAction();
    for (int i = 0; i < HINT_COUNT; i++) hintSeen[i] = 0;
}

/* 带文字参数的一次性提示 */
void HintOnceText(int id, const char* zh, const char* en) {
    if (id < 0 || id >= HINT_COUNT) return;
    if (hintSeen[id]) return;
    hintSeen[id] = 1;
    pickupMsg = (g_lang == LANG_ZH) ? zh : en;
    pickupMsgTimer = 3.0f;
    PlaySfx(SFX_PICKUP, 0.5f);
}

/* 固定文案的一次性提示 */
void HintOnce(int id) {
    if (id < 0 || id >= HINT_COUNT) return;
    if (hintSeen[id]) return;
    hintSeen[id] = 1;

    const char* zh = "";
    const char* en = "";
    switch (id) {
    case HINT_THROW:
        actionHint(id,"Hold %s to charge, release to throw.","按住 %s 蓄力，松开投掷。",ACT_THROW);
        return;
    case HINT_HIDE_SHOP:
        return; /* The cover HUD owns the shop prompt. */
    case HINT_BATTERY:
        actionHint(id,"Low battery / Hold %s to crank.","电量不足 / 按住 %s 手摇充电。",ACT_CRANK);
        return;
    case HINT_GOLD:
        zh = "金币会在结算时进银行。";        en = "GOLD GOES TO THE BANK WHEN YOU SETTLE.";
        break;
    case HINT_EXIT:
        return; /* The exit modal owns its instructions. */
    case HINT_CARRY_TIER:
        zh = "带的钱越多，怪物听得越清。";    en = "THE MORE YOU CARRY, THE BETTER THEY HEAR.";
        break;
    case HINT_CAUGHT:
        zh = "按 K 丢钱，它会被引开。";       en = "PRESS K TO DROP GOLD AND LURE IT AWAY.";
        break;
    case HINT_WRENCH:
        zh = "扳手使用后需要冷却。"; en = "THE WRENCH COOLS DOWN AFTER EACH SWING.";
        break;
    default:
        return;
    }
    pickupMsg = (g_lang == LANG_ZH) ? zh : en;
    pickupMsgTimer = 3.0f;
    PlaySfx(SFX_PICKUP, 0.5f);
}
