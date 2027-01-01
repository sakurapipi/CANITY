#include "airlock.h"
#include "system_256.h"
/* Run draft selection and chained reward lifecycle. */
#include "common.h"
#include "event_runtime.h"
#include "wallet.h"
#include "daily.h"
#include "mimic.h"
#include "achievements.h"
#include "daily_candidate.h"
#include "upgrade_run.h"
#include "save.h"
#include "run_stats.h"
#include "run_rewards.h"
#include "loop_api.h"
#include "loop_private.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "entity.h"
#include "warden.h"
#include "state.h"
#include "render.h"
#include "skills.h"
#include "relics.h"
#include "build_tags.h"
#include "telemetry.h"
#include "config_256.h"
#include "audio.h"
#include "lang.h"

int skillPickOptions[INRUN_CHOICES] = {-1, -1, -1};
int skillPickSel = 0;
int pickMode = 0;
static int pendingSkillDraft=0;      /* v2.0：0 = 局内技能，1 = 遗物 */
int skillPickRound = 1;
int skillPickTotal = 1;

static int RewardHasSkillChoice(int level) {
    for (int id=0;id<INRUN_COUNT;id++)
        if (RunSkillPickable(id,level) && RewardCandidateUsable(id)) return 1;
    return 0;
}

void RewardScheduleForLevel(int level) {
    /* Legacy constructor retained for archived wire fixtures. The live floor scheduler gates entry. */
    int relic = (level % 3 == 0);
    int skill = (level % 2 == 0) && RewardHasSkillChoice(level);
    pendingSkillDraft = (relic && skill) ? 1 : 0;
    skillPickTotal = (relic && skill) ? 2 : 1;
    skillPickRound = 1;
    if (relic) {
        if (!OpenRelicPick() && skill) {
            /* 遗物池空了：不能把这一层的技能奖励一起吞掉 */
            skillPickTotal = 1;
            skillPickRound = 1;
            pendingSkillDraft=0;
            OpenSkillPick();
        }
    } else if (skill) {
        OpenSkillPick();
    }
}

/* ==================================================================
 * 2026-11-06（v2.4.1 第 8 轮）：**抽卡专用 PRNG**
 * ------------------------------------------------------------------
 * 地图 / 怪物 / 箱子 / 抽卡现在共用 rand()。
 * 一旦抽卡里多插几次 rand()，整个地图生成序列会跟着漂 ——
 * 之前用 map_gen_dump 攒的死路/模板覆盖率证据会全部对不上种子。
 *
 * 所以抽卡用自己的 xorshift 状态，存在 SaveBlob 末尾（v34 追加）。
 * 读档时状态为 0 → 重新播种。
 * ================================================================== */


/* 这张卡现在拿了有没有用。目前只排除"效果尚未实现"的新卡，
   避免出了拿不到东西的卡（v2.4.1 只做了 3 张新卡的效果）。 */
/* A read-only preview and the actual effect enumerate identical targets.
 * Do not shorten an existing stun when a second, unstunned enemy is hit. */
static int RewardStunTargets(float seconds,int apply) {
    int useful=0;
    for(int k=0;k<MON_HUNTER_MAX+LIGHTBEAST_MAX;k++){
        Monster *m=k<MON_HUNTER_MAX?&monHunters[k]:&lightBeasts[k-MON_HUNTER_MAX];
        if(!m->active || m->stun>=seconds)continue;
        useful=1;
        if(apply){m->stun=seconds;m->state=0;m->pathLen=m->pathIdx=0;}
    }
    return useful;
}
/* Check actual useful effects only. Persistent advantages are future value,
 * even when the corresponding gear, hazard or target is absent this floor. */
int RewardCandidateUsable(int id) {
    if(id<0 || id>=INRUN_COUNT || !BuildCardImplemented(id))return 0;
    switch(id) {
    case IR_BATTERYPACK: case IR_FIELDREPAIR: return battery<(float)BatteryMax();
    case IR_MEDKIT: case IR_NERVESHOT: return sanity<SanityMax();
    case IR_BOTTLE: return bottles<RunItemCap(1);
    case IR_FLARE: return flares<RunItemCap(0);
    case IR_LUCKYFUSE:
        if(CircuitIsolated())return !breakerOpen && !CircuitBuffered() && fusesHeld==0;
        return !breakerOpen && fusesHeld<(grid257.count?grid257.count-grid257.done:fusesNeeded);
    case IR_SHARDBAG: return WalletRun()<INT_MAX;
    case IR_PACKRAT: return bottles<RunItemCap(1) || WalletRun()<INT_MAX;
    case IR_OILCAN: return battery<(float)BatteryMax() || stamina<StaminaMax();
    case IR_TOOLCOOLING: return RunUpgWrenchCooldown()>5.00001f;
    case IR_LIGHTFUSE: return !grid257.count && !breakerOpen && fusesNeeded>2;
    default: return 1;
    }
}

/* ---- v1.8 局内技能三选一 ---- */
void OpenSkillPick(void) {
    int pool[INRUN_COUNT];
    int n = 0;
    for (int i = 0; i < INRUN_COUNT; i++)
        if (RunSkillPickable(i, currentLevel) && RewardCandidateUsable(i)) pool[n++] = i;
    if (n <= 0) return;

    /* ==================================================================
     * 2026-11-06（v2.4.1 第 8 轮）：**有方向的随机**
     * ------------------------------------------------------------------
     * 用户要求："局内加点要有明确的流派"，但也不能失去 Roguelike 的
     * 不可预测性。所以三张卡按结构给：
     *   ① 主流派 1 张
     *   ② 异流派 1 张（鼓励混搭）
     *   ③ 通用或稀有 1 张
     * 还没成型（BUILD_NONE）时退化成"三桶各抽一张"。
     *
     * 全部走 RunRngNext()，**不碰 rand()**。
     * ================================================================ */
    {


        BuildTag dom = BuildDominant();

        int bDom[INRUN_COUNT], nDom = 0;
        int bOth[INRUN_COUNT], nOth = 0;
        int bUni[INRUN_COUNT], nUni = 0;
        for (int i = 0; i < n; i++) {
            BuildTag t = BuildTagOfSkill(pool[i]);
            if (t == BUILD_NONE) bUni[nUni++] = pool[i];
            else if (dom != BUILD_NONE && t == dom) bDom[nDom++] = pool[i];
            else bOth[nOth++] = pool[i];
        }

        int out[INRUN_CHOICES];
        int on = 0;

        /* 从桶里取一张（取走就删掉，避免重复） */
        #define TAKE_FROM(arr, cnt) \
            do { if ((cnt) > 0) { \
                     int _k = (int)(DailyCandidateDraftNext() % (unsigned)(cnt)); \
                     out[on++] = (arr)[_k]; \
                     (arr)[_k] = (arr)[--(cnt)]; \
                 } } while (0)

        if (dom != BUILD_NONE) {
            TAKE_FROM(bDom, nDom);      /* ① 主流派 */
            TAKE_FROM(bOth, nOth);      /* ② 异流派 */
            TAKE_FROM(bUni, nUni);      /* ③ 通用/稀有 */
        } else {
            TAKE_FROM(bUni, nUni);
            TAKE_FROM(bOth, nOth);
            TAKE_FROM(bDom, nDom);
        }

        /* 不足就用剩下的补齐（池子被稀有度/等级筛过，可能不够三张） */
        while (on < INRUN_CHOICES) {
            if (nUni > 0) { TAKE_FROM(bUni, nUni); continue; }
            if (nOth > 0) { TAKE_FROM(bOth, nOth); continue; }
            if (nDom > 0) { TAKE_FROM(bDom, nDom); continue; }
            break;
        }
        #undef TAKE_FROM

        /* 规则：不能三张全是即时补给 —— 那样这一轮等于没得选。 */
        {
            int allInstant = (on == INRUN_CHOICES);
            for (int k = 0; k < on; k++)
                if (inRunDefs[out[k]].kind != IRK_INSTANT) { allInstant = 0; break; }
            if (allInstant) {
                /* 用一张非即时卡换掉最后一张（如果池里还有） */
                for (int i = 0; i < n; i++) {
                    int id = pool[i];
                    int used = 0;
                    for (int k = 0; k < on; k++) if (out[k] == id) used = 1;
                    if (used) continue;
                    if (inRunDefs[id].kind == IRK_INSTANT) continue;
                    out[on - 1] = id;
                    break;
                }
            }
        }

        for (int k = 0; k < INRUN_CHOICES; k++)
            skillPickOptions[k] = (k < on) ? out[k] : -1;
    }
    skillPickSel = 0;
    pickMode = 0;
    prevState = currentState;
    currentState = STATE_SKILL_PICK;
    ForceCursor(1);
    uiDirty = 1;
}

/* v2.0：遗物三选一（复用同一块界面） */
/* 2026-11-06 审计补：**返回值**。
   原来 n <= 0 时直接 return，而 RewardScheduleForLevel 里
   "遗物 + 技能"是链式的 —— 遗物池空了，技能奖励也被一起吞掉。
   现在返回 1 = 真的开了界面，0 = 没得选。 */
int OpenRelicPick(void) {
    int pool[RELIC_COUNT];
    int n = 0;
    for (int i = 0; i < RELIC_COUNT; i++) {
        if (!RelicCanTake(i)) continue;      /* 同类最多 3 层 */
        pool[n++] = i;
    }
    if (n <= 0) return 0;
    for (int k = 0; k < RELIC_CHOICES; k++) {
        if (n <= 0) { skillPickOptions[k] = -1; continue; }
        int pick = (int)(DailyCandidateDraftNext() % (unsigned)n);   /* 审计·中 9：不碰全局 rand */
        skillPickOptions[k] = pool[pick];
        pool[pick] = pool[--n];
    }
    skillPickSel = 0;
    pickMode = 1;
    prevState = currentState;
    currentState = STATE_SKILL_PICK;
    ForceCursor(1);
    uiDirty = 1;
    return 1;
}

static void ApplyInstantSkill(int id) {
    switch (id) {
    case IR_BATTERYPACK:
        battery += 45.0f;
        if (battery > (float)BatteryMax()) battery = (float)BatteryMax();
        break;
    case IR_BOTTLE:
        if (bottles < RunItemCap(1)) bottles++;
        break;
    case IR_FLARE: if(flares<RunItemCap(0))flares++; break;
    case IR_MEDKIT:
        sanity += 25.0f*RunSanityGainMul();
        if (sanity > SanityMax()) sanity = SanityMax();
        break;
    case IR_SHARDBAG: {
        int before=WalletRun();WalletAddRun(40);
        int gained=WalletRun()-before;
        totalGoldEarned+=gained<=INT_MAX-totalGoldEarned?gained:INT_MAX-totalGoldEarned;
        break;
    }
    /* v2.0 新增 */
    case IR_FIELDREPAIR:
        battery += 35.0f;
        if (battery > (float)BatteryMax()) battery = (float)BatteryMax();
        sanity -= 5.0f; if (sanity < 0.0f) sanity = 0.0f;
        break;
    case IR_NERVESHOT:
        sanity += 15.0f*RunSanityGainMul(); if (sanity > SanityMax()) sanity = SanityMax();
        battery -= 10.0f; if (battery < 0.0f) battery = 0.0f;
        break;
    case IR_PACKRAT: {
        if (bottles < RunItemCap(1)) bottles++;
        if (bottles < RunItemCap(1)) bottles++;
        int before=WalletRun();WalletAddRun(30);
        int gained=WalletRun()-before;
        totalGoldEarned+=gained<=INT_MAX-totalGoldEarned?gained:INT_MAX-totalGoldEarned;
        break;
    }
    case IR_LIGHTFUSE:
        GrowthClaimLightFuse();
        break;
    case IR_OILCAN:
        battery += 25.0f;
        if (battery > (float)BatteryMax()) battery = (float)BatteryMax();
        stamina += 20.0f;
        if (stamina > StaminaMax()) stamina = StaminaMax();
        break;
    case IR_LUCKYFUSE:
        if(fusesHeld<INT_MAX)fusesHeld++;
        break;
    case IR_TIMESTOP: {
        /* v2.0：TIME STOP 原来是空卡（24 张里唯一一张没 case 的） */
        RewardStunTargets(8.0f,1);
        break;
    }
    case IR_STATICFIELD: {
        /* 大招：瘫痪本层所有怪 6 秒 */
        RewardStunTargets(6.0f,1);
        for (int i = 0; i < LEECH_MAX; i++) if (leeches[i].active && leeches[i].repelTimer<6.0f) leeches[i].repelTimer = 6.0f;
        sanity -= 8.0f;
        if (sanity < 0.0f) sanity = 0.0f;
        break;
    }
    case IR_MISDIRECT: {
        /* 大招：把最近的怪瞬移走 */
        if (Hunter0()->active) {
            for(int attempt=0;attempt<MAP_WIDTH*MAP_HEIGHT;attempt++) {
                int x=1+DailyCandidateSimRandom()%(MAP_WIDTH-2),y=1+DailyCandidateSimRandom()%(MAP_HEIGHT-2);
                if(Blocked(x+.5f,y+.5f) || Dist2(posX,posY,x+.5f,y+.5f)<64)continue;
                int occupied=0;
                for(int actor=1;actor<MON_HUNTER_MAX;actor++)
                    occupied|=monHunters[actor].active && Dist2(monHunters[actor].x,monHunters[actor].y,x+.5f,y+.5f)<1;
                if(occupied)continue;
                Hunter0()->x=x+.5f;Hunter0()->y=y+.5f;
                Hunter0()->state=0;Hunter0()->pathLen=Hunter0()->pathIdx=0;
                break;
            }
        }
        decoySelfTimer = 3.0f;
        break;
    }
    default: break;
    }
}

int RewardTriggerUltimate(void) {
    if(ultUsed || runUltimate<0 || runUltimate>=INRUN_COUNT)return 0;
    int id=runUltimate;
    if(id==IR_STATICFIELD && sanity<=8.0f){
        pickupMsg=Tr("NEED MORE THAN 8 SANITY","需要超过 8 点理智");
        pickupMsgTimer=2.0f;return 0;
    }
    if(((id==IR_STATICFIELD || id==IR_TIMESTOP) && !RewardStunTargets(id==IR_TIMESTOP?8.0f:6.0f,0)) ||
       (id==IR_MISDIRECT && !Hunter0()->active)){
        pickupMsg=Tr("NO ACTIVE TARGET","暂无可用目标");
        pickupMsgTimer=2.0f;return 0;
    }
    ApplyInstantSkill(id);
    ultUsed=1;ultKind=id;uiDirty=1;
    PlaySfx(SFX_POWER,.8f);
    return 1;
}

void CloseSkillPick(void) {
    if(currentState!=STATE_SKILL_PICK || skillPickSel<0 || skillPickSel>=INRUN_CHOICES || skillPickOptions[skillPickSel]<0)return;
    int id = skillPickOptions[skillPickSel];
    if((pickMode==0 && (!RunSkillPickable(id,currentLevel) || !RewardCandidateUsable(id)))
       || (pickMode==1 && !RelicCanTake(id))) {
        /* Replace a stale offer with an equivalent valid unoffered card. The replacement
           needs a fresh confirm, and neither wallet nor ownership changes here. */
        if(!pickMode && id>=0 && id<INRUN_COUNT){
            int candidates[INRUN_COUNT],n=0;
            for(int tier=0;tier<2 && !n;tier++)for(int alt=0;alt<INRUN_COUNT;alt++){
                if(!tier && (inRunDefs[alt].rarity!=inRunDefs[id].rarity || inRunDefs[alt].kind!=inRunDefs[id].kind))continue;
                if(!RunSkillPickable(alt,currentLevel)||!RewardCandidateUsable(alt))continue;
                int shown=0;for(int k=0;k<INRUN_CHOICES;k++)shown|=skillPickOptions[k]==alt;
                if(!shown)candidates[n++]=alt;
            }
            if(n){
                skillPickOptions[skillPickSel]=candidates[DailyCandidateDraftNext()%(unsigned)n];
                uiDirty=1;if(runInProgress&&!trainingMode)SaveGame();return;
            }
        }
        skillPickOptions[skillPickSel]=-1;
        for(int k=0;k<INRUN_CHOICES;k++) {
            int alt=skillPickOptions[k];
            if(alt<0)continue;
            if(pickMode ? RelicCanTake(alt) :
               (RunSkillPickable(alt,currentLevel) && RewardCandidateUsable(alt))) {
                skillPickSel=k; uiDirty=1; return;
            }
            skillPickOptions[k]=-1;
        }
        id=-1;
    }
    if (id >= 0) {
        if (pickMode == 1) {
            TelemetryBootChoice(g_c256.runUidLo,g_c256.runUidHi,currentLevel,skillPickOptions,RELIC_CHOICES,id);
            RelicTake(id);
            PlaySfx(SFX_POWER, 0.9f);
        } else {
            RunSkillTake(id);
            if(inRunDefs[id].kind!=IRK_ULTIMATE)ApplyInstantSkill(id);
        }
    }
    int wasRelic=pickMode;
    pickMode = 0;
    for (int k = 0; k < INRUN_CHOICES; k++) skillPickOptions[k] = -1;
    currentState = prevState==STATE_SKILL_PICK?STATE_PLAYING:prevState;
    isMapOpen=0;mapFullScreen=0;LoopClearInputEdges();LoopCancelTransientInput();
    if(pixels)memset(pixels,0,(size_t)renderW*renderH*sizeof(*pixels));
    if (wasRelic && pendingSkillDraft) {
        /* 链式第二次：轮次标记成 2，界面显示"（2/2）" */
        pendingSkillDraft = 0;
        skillPickRound = 2;
        if (skillPickTotal < 2) skillPickTotal = 2;
        OpenSkillPick();
        if (currentState==STATE_SKILL_PICK) {
            if(runInProgress && !trainingMode)SaveGame();
            return;
        }
        RewardResetPending();
    }
    ForceCursor(currentState!=STATE_PLAYING);
    firstMouseMove=1;
    /* 鼠标点的卡：回到局内时左键还按着，不清就会立刻开始蓄力、
       松手朝面前的墙扔一个道具（还带 14 半径噪声把怪引来）。 */
    resetInputState = 1;
    uiDirty = 1;
    if(runInProgress && !trainingMode && !AirDraft())SaveGame();
}

void RewardResetPending(void) { pendingSkillDraft = 0; skillPickRound=skillPickTotal=1; }

void RewardWireCapture(DailyCandidateWire *o) {
    o->open=(currentState==STATE_SKILL_PICK || AirDraft());
    o->kind=o->round=o->total=o->chained=o->selection=0;
    for(int i=0;i<INRUN_CHOICES;i++)o->options[i]=-1;
    if(!o->open)return;
    o->kind=pickMode; o->round=skillPickRound; o->total=skillPickTotal;
    o->chained=pendingSkillDraft; o->selection=skillPickSel;
    for(int i=0;i<INRUN_CHOICES;i++)o->options[i]=skillPickOptions[i];
    if(o->selection<0 || o->selection>=INRUN_CHOICES || o->options[o->selection]<0){
        for(int k=0;k<INRUN_CHOICES;k++)if(o->options[k]>=0){o->selection=k;break;}
    }
}
int RewardWireValidate(const DailyCandidateWire *o) {
    if(!o || (o->open!=0 && o->open!=1))return 0;
    if(!o->open)return 1;
    if((o->kind!=0 && o->kind!=1) || o->total<1 || o->total>2 ||
       o->round<1 || o->round>o->total || o->selection<0 ||
       o->selection>=INRUN_CHOICES || (o->chained!=0 && o->chained!=1))return 0;
    if(o->chained!=(o->kind==1 && o->round==1 && o->total==2) ||
       (o->total==2 && ((!o->kind && o->round!=2) || (o->kind && o->round!=1))))return 0;
    int count=0;
    for(int i=0;i<INRUN_CHOICES;i++){
        int id=o->options[i];
        if(id==-1)continue;
        if(id<0 || id>=(o->kind?RELIC_COUNT:INRUN_COUNT))return 0;
        for(int j=0;j<i;j++)if(o->options[j]==id)return 0;
        count++;
    }
    return count>0 && o->options[o->selection]>=0;
}
void RewardWireRestore(const DailyCandidateWire *o) {
    RewardResetPending(); pickMode=skillPickSel=0;
    for(int i=0;i<INRUN_CHOICES;i++)skillPickOptions[i]=-1;
    if(!o->open)return;
    pendingSkillDraft=o->chained; pickMode=o->kind; skillPickRound=o->round;
    skillPickTotal=o->total; skillPickSel=o->selection;
    for(int i=0;i<INRUN_CHOICES;i++)skillPickOptions[i]=o->options[i];
    prevState=STATE_PLAYING;currentState=STATE_SKILL_PICK;ForceCursor(1);resetInputState=1;uiDirty=1;
}

/* One modal input path for desktop keys, mouse and mobile taps. */
int exitChoiceConfirm=0, exitChoiceSelection=0, exitPointerVisible=0;
void RunExitChoicePointer(void) {
    if (!exitPointerVisible) {
        exitPointerVisible = 1;
        ForceCursor(1);
    }
}
static int boonPicker=-1;
int RunExitBoonChoice(void) {return exitChoiceOpen ? boonPicker : -1;}
void RunExitChoiceOpen(void) {
    boonPicker=-1;
    exitChoiceOpen=1;exitChoiceConfirm=0;exitChoiceSelection=0;exitChoiceT=0;
    memset(keyPressed,0,sizeof(keyPressed));exitPointerVisible=1;ForceCursor(1);uiDirty=1;
}
void AirExtract(void) {
    EventClearFloor();
    exitChoiceOpen=0;exitChoiceConfirm=0;
    lastExtractDepthMul=ExtractDepthMul(currentLevel);runInProgress=0;
    gameWon=1;gameCleared=1;
    ScoreInput score={currentLevel,1,isEndlessRun,runSearched,bottlesKilled,runTime,modsSeenCount};
    ComputeScore(&score,&lastScore);
    lastScore.score+=eventBonus+mimicsEscapedThisRun*MIM_SCORE_BONUS;
    if(isEndlessRun && lastScore.score>bestEndlessScore)bestEndlessScore=lastScore.score;
    if(!isEndlessRun && lastScore.score>bestMainScore)bestMainScore=lastScore.score;
    if(currentLevel>bestLevel)bestLevel=currentLevel;
    /* A confirmed early extraction counts as a completed floor. BankSettle
       stages the daily award after pricing and before the durable save. */
    if(floorTookDamage)floorsNoSanityLoss=0;
    else floorsNoSanityLoss++;
    if(WardenActive() && !WardenCaughtOnFloor())wardenCleanFloors++;
    else wardenCleanFloors=0;
    BankSettle(1);
    hasSave=0;
    currentState=STATE_GAMEOVER;menuSelection=0;ForceCursor(1);uiDirty=1;
    memset(keyPressed,0,sizeof(keyPressed));resetInputState=1;
}
void RunExitChoiceKey(int key) {
    if(!exitChoiceOpen || currentState!=STATE_PLAYING ||
       (!exitChoiceConfirm && exitChoiceT<.18f))return;
    if(boonPicker>=0){
        int ids[3], n=Sys256EndlessOffer(currentLevel,ids,NULL);
        if(!n || key==VK_ESCAPE){boonPicker=-1;exitChoiceSelection=0;uiDirty=1;return;}
        if(key=='2'||key==VK_TAB||key==VK_DOWN||key==VK_RIGHT||key==VK_LEFT||key==VK_UP||
           (key==VK_RETURN && exitChoiceSelection==1)){
            boonPicker=(boonPicker+((key==VK_UP||key==VK_LEFT)?n-1:1))%n;
            exitChoiceSelection=0;uiDirty=1;return;
        }
        if(key!='1'&&key!=VK_SPACE&&key!=VK_RETURN)return;
        if(!Sys256EndlessPickBoon(currentLevel/5,boonPicker))return;
        boonPicker=-1;key='1';
    }
    if(key==VK_UP || key==VK_DOWN || key==VK_LEFT || key==VK_RIGHT || key==VK_TAB){exitChoiceSelection=1-exitChoiceSelection;uiDirty=1;return;}
    if(exitChoiceConfirm) {
        if(key=='2' || (key==VK_RETURN && exitChoiceSelection==1)){
            /* Block only repeated extraction input. Undo and navigation must
               remain available even during the double-click protection. */
            if(exitChoiceT>=.55f)AirExtract();
            return;
        }
        if(key=='1' || key==VK_ESCAPE || key==VK_SPACE || key==VK_RETURN){
            exitChoiceConfirm=0;exitChoiceSelection=0;exitChoiceT=0;exitPointerVisible=1;ForceCursor(1);uiDirty=1;
        }
        return;
    }
    if(key=='2' || (key==VK_RETURN && exitChoiceSelection==1)){
        exitChoiceConfirm=1;exitChoiceSelection=0;exitChoiceT=0;exitPointerVisible=0;ForceCursor(0);uiDirty=1;return;
    }
    if(key=='1' || key==VK_SPACE || key==VK_RETURN){
        int ids[3];
        if(Sys256EndlessOffer(currentLevel,ids,NULL)){
            boonPicker=0;exitChoiceSelection=0;exitChoiceT=0;uiDirty=1;return;
        }
        exitChoiceOpen=0;exitChoiceConfirm=0;exitGoDeeper=1;
        ForceCursor(0);firstMouseMove=1;resetInputState=1;uiDirty=1;
        memset(keyPressed,0,sizeof(keyPressed));
    }
}
void RunExitChoiceTick(float dt) {
    if(!exitChoiceOpen)return;
    exitChoiceT+=fmaxf(0,dt);
    static const int keysToHandle[]={'1','2',VK_SPACE,VK_RETURN,VK_ESCAPE,VK_UP,VK_DOWN,VK_TAB};
    for(unsigned i=0;i<sizeof(keysToHandle)/sizeof(keysToHandle[0]);i++)if(keyPressed[keysToHandle[i]]){
        keyPressed[keysToHandle[i]]=0;RunExitChoiceKey(keysToHandle[i]);break;
    }
}
