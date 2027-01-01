#include "system_256.h"
#include "event_runtime.h"
#include "protocol.h"
#include "monster_evolution.h"
/* Player stages; callers preserve pause/lock/transition ordering. */
#include "common.h"
#include "run_economy.h"
#include "calibration.h"
#include "player_tick.h"
#include "airlock.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "loop_api.h"
#include "entity.h"
#include "state.h"
#include "skills.h"
#include "bench.h"
#include "relics.h"
#include "daily.h"
#include "campaign_ops.h"
#include "campaign.h"
#include "difficulty.h"
#include "wallet.h"
#include "audio.h"
#include "plat.h"
#include "lockbox.h"
#include "control_effect.h"
#include "collapse.h"
#include "hatch.h"
#include "upgrade_run.h"
#include "lang.h"
#include "config_256.h"
#include "tactical_256.h"
#include "environment_256.h"

static int secondWindUsed = 0;
static int sprintExhausted;
static const float sprintRecoveryFraction = 0.20f;

void PlayerSpendStamina(float amount) {
    if (amount>0.0f) stamina=fmaxf(0.0f,stamina-amount);
    if (stamina<=0.0f) sprintExhausted=1;
}

int PlayerSprintExhausted(void) {
    return stamina <= 0.0f || (sprintExhausted && stamina < StaminaMax() * sprintRecoveryFraction);
}

void PlayerRestoreSprintExhaustion(int locked) {
    sprintExhausted = !!locked;
    sprintExhausted = PlayerSprintExhausted();
    staminaIdle = 0.0f;
}
static float quietStepTime;
float PlayerQuietStepTime(void) { return quietStepTime; }
float secondWindTimer = 0.0f;   /* v3.0 二次呼吸：体力归零后的宽限秒数 */
float ghostStillT = 0.0f;
float pawnCd = 0.0f;
float retaliateT = 0.0f;
int   counterKillUsed = 0;

/* A drain multiplier must never turn resource consumption into generation. */
static float PositiveDrainFactor(float value){return isfinite(value) && value>0?value:1;}

int PlayerTickVitals(float dt,int inSafe){
    if(!(dt>0) || !isfinite(dt) || calibActive)return 1;
    if(!isfinite(sanity))sanity=SanityMax();
    if(!isfinite(battery))battery=0;
    if (sanity<=0 || ProtocolPeacefulStory()) return 1;
    float drain=SanityDrainRate()*PositiveDrainFactor(SkillCalmMul())*
        PositiveDrainFactor(modSanityMul)*(1+fmaxf(0,FxStrength(FX_DRAIN))*1.5f)*
        PositiveDrainFactor(RelicSanityMul())*EventSanityScale()*
        Env256F4SanityDrainMul()*Env256CovenantSanityDrainMul();
    /* Facility lighting loss has a concrete local survival cost. The
       portable light remains usable; the player chooses battery or sanity. */
    if(DailyPowerLostAt(posX,posY) && !flashlightOn)drain*=1.25f;
    if(campaignMode)drain+=CampaignHazardSanityAt(posX,posY,flashlightOn);
    if(hiddenIn<0){
        float range=flashlightOn?MONSTER_SIGHT:MONSTER_SIGHT_DARK;
        if(CanityRules256Active()){
            int pursuers=0;
            for(int i=0;i<MON_HUNTER_MAX;i++){
                /* Listener vision is deliberately zero. Use the existing six-cell
                 * nearby-warning and two-cell pursuit-target bands, not sight.
                 * A hunter stunned or tracking a distant lure is not chasing us. */
                const Monster *h=&monHunters[i];
                if(h->active && h->state==1 && h->stun<=0 &&
                   Dist2(posX,posY,h->x,h->y)<36.f &&
                   Dist2(posX,posY,h->tx,h->ty)<4.f) pursuers++;
            }
            if(pursuers>0) drain+=Config256HunterPursuitExtra(pursuers)*ProtocolPursuitDrain();
        } else if(Hunter0()->active && Hunter0()->state==1){
            if(Dist2(posX,posY,Hunter0()->x,Hunter0()->y)<range*range)drain+=SEEN_SANITY_EXTRA*ProtocolPursuitDrain();
        }
    }
    int composed=SkillOwned(SK_COUNTER_COMPOSE) && isfinite(retaliateT) && retaliateT>0 && retaliateT<=10;
    if(!trainingMode && !inSafe && hiddenIn<0 && !composed){
        int breath=SkillGhostBreathRank();
        float ghostMul=breath>0 && ghostStillT>2 && ghostStillT<=6+8*breath?.5f:1;
        float siphonMul=SkillPwrSiphonActive() && !flashlightOn && battery<BatteryMax()*.25f?SkillPwrSiphonSanityMul():1;
        float loss=fmaxf(SanityDrainRate()*.05f,drain)*PositiveDrainFactor(siphonMul)*DiffSanityDrainMul()*ghostMul*dt;
        loss=SkillMetabolismLoss(loss);
        CalibAccumulateDrain(loss);sanity-=loss;
    }
    /* PAWN is now an explicit local-wallet purchase; the vitals tick never debits the bank. */
    if(CanityRules256Active()){
        float sanGain=0.f, batGain=0.f;
        Config256HideRegenStep(&g_c256.hideSegmentTime, &g_c256.hideOutsideTime,
                               hiddenIn>=0, flashlightOn, dt, &sanGain, &batGain);
        if(hiddenIn>=0){
            if(Sys256EndlessHasAnomaly(END_ANOM_HYPOTHERMIA)){batGain*=1.2f;sanGain*=1.2f;}
            battery = fminf((float)BatteryMax(), battery + batGain);
            sanity  = fminf(SanityMax(), sanity + sanGain);
        }
    } else if(hiddenIn>=0){
        /* 藏身回电与 HUD 的速率一致：手电开着时半速，关灯时全速。
           原来只在关灯时回电，HUD 却按半速显示 +2/秒，玩家看到电池
           一边显示 +2 一边继续下降。 */
        float regen = HIDE_BATTERY_REGEN * (flashlightOn ? 0.5f : 1.0f);
        battery = fminf((float)BatteryMax(), battery + regen * dt);
        sanity=fminf(SanityMax(),sanity+HIDE_SANITY_REGEN*dt);
    }
    lowSanitySeconds+=(sanity<=1)?dt:0;
    if(exitChoiceOpen && sanity<1)sanity=1;
    battery=fmaxf(0,fminf((float)BatteryMax(),battery));
    (void)SkillMetabolismEnabled(); /* Crossing reserve also disables it while natural drain is paused. */
    sanity=fminf(SanityMax(),sanity);
    return 1;
}

void PlayerTickBattery(float dt){
    (void)SkillMetabolismEnabled(); /* Disable before siphon/charging can raise the reserve. */
    if(!(dt>0) || !isfinite(dt) || calibActive || trainingMode || ProtocolPeacefulStory())return;
    if(!isfinite(battery))battery=0;
    if(!flashlightOn && hiddenIn<0 && SkillPwrSiphonActive()){
        float threshold=BatteryMax()*.25f;
        if(battery<threshold)battery=fminf(threshold,battery+SkillPwrSiphonAdd()*dt);
    }
    if(flashlightOn && !CampaignFlashlightLocked() && hiddenIn<0){
        float rate=BatteryDrainRate()*PositiveDrainFactor(RunBatteryDrainMul())*
                   Env256CovenantFlashDrainMul();
        if(DailyPowerLostAt(posX,posY))rate*=1.15f;
        if(campaignMode)rate*=CampaignBatteryMulAt(posX,posY);
        battery-=rate*dt;
    }
    battery=fmaxf(0,fminf((float)BatteryMax(),battery));
    if(battery<=0)flashlightOn=CampaignFlashlightLocked()?1:0;
}

void PlayerResetSprintGrace(void) {
    sprintExhausted = 0;
    secondWindUsed = 0;
    secondWindTimer = 0.0f;
    quietStepTime=0;
}

static void TickSecondWind(float dt, int recovered) {
    if (!HasKeystone(SK_LASTRESORT)) {
        secondWindUsed=0;
        secondWindTimer=0;
        return;
    }
    /* Recovery must be checked outside the empty-stamina trigger branch. */
    if (stamina > StaminaMax() * 0.5f) secondWindUsed = 0;
    if (!secondWindUsed && recovered) {
        secondWindTimer = TUNE_SECOND_WIND_SECONDS;
        secondWindUsed = 1;
    }
    if (secondWindTimer > 0.0f && dt > 0.0f) {
        secondWindTimer -= dt;
        if (secondWindTimer < 0.0f) secondWindTimer = 0.0f;
    }
    /* This benefit waives drain, not the exhaustion lock. */
}

static PlayerFrameInput MovementIntent(float dt,int acceptInput,int cabin) {

    int wantSprint = acceptInput && ActionIsDown(ACT_SPRINT) && !DailyForbidSprint();
    int inF = acceptInput ? ActionIsDown(ACT_MOVE_FWD) - ActionIsDown(ACT_MOVE_BACK) : 0;
    int inS = acceptInput ? ActionIsDown(ACT_MOVE_RIGHT) - ActionIsDown(ACT_MOVE_LEFT) : 0;
    /* Sector holds and control traps have no coordinates in the cabin. */
    if(!cabin){
        /* ==================================================================
         * 2026-11-06（用户要求）：**被爆脸怪抓住后 10 秒动不了**
         * 在读完输入之后直接清零，比在每个调用点加判断安全 ——
         * 后面还有冲刺/贴墙滑动等多条路径，漏一处就能溜。
         * ================================================================ */
        {

            /* 2026-11-06 审计补：**任何控制生效时都不能动**。
               原来只判 jumperControlT（抱脸虫的 10 秒），
               于是蛛网虽然"抓住了玩家"，却完全不限制移动 —— 效果等于没有。 */
                /* 审计·中 6：崩塌黑屏期间也不能走。
               原来 CollapseTick 的"吞输入"放在移动**之后**，
               0.8 秒淡出里玩家照样能挪两步，重掷后还得靠 CollapseUnstickPlayer
               去补救"被埋进新地形"。 */
            if (jumperControlT > 0.0f || ControlActive() || CollapseBusy()) { inF = 0; inS = 0; }
        }
        /* v3.0：藏在柜子里不能动（但可以转头偷看） */
        if (hiddenIn>=0 || holdingNow || lockActive || (cranking && SkillCrankWalkPenalty()<=0)) {
            inF=0;inS=0;
        }
    }
    int moving=(inF!=0 || inS!=0);
    const int wasExhausted=sprintExhausted;
    sprintExhausted = PlayerSprintExhausted();
    const int recovered=wasExhausted && !sprintExhausted;
    TickSecondWind(dt,recovered);
    /* v2.1：走路相位，手持模型和准星都跟着动 */
    bobPhase += dt * (sprinting ? 11.0f : (moving ? 7.0f : 1.6f));
    if (bobPhase > 6283.0f) bobPhase -= 6283.0f;

    /* The perks waive drain only after the exhaustion lock has cleared. */
    int roleGrace=ProtocolSprintGrace(dt,recovered);
    sprinting = (wantSprint && moving && !sprintExhausted);
    if (sprinting && !cabin) {
        sprintedThisLevel = 1;  /* 标记本局冲刺过 */
        sprintedAnyFloor = 1;   /* v3.3：跨层不清零，SILENT SHADOW 用 */
    }
    if(sprinting){
        if (secondWindTimer<=0.0f && !roleGrace)
            PlayerSpendStamina(STAMINA_DRAIN * BenchSprintCostMul() * RunUpgStaminaMul() * ProtocolSprintDrain() * dt);   /* v3.0 体能强化 */
        staminaIdle = 0.5f;
    } else if (staminaIdle > 0.0f) {
        staminaIdle -= dt;
    } else if (stamina < StaminaMax()) {
        /* v3.0：藏在藏身点里体力回得更快（×3）—— 这是藏身点的主要收益 */
        stamina += STAMINA_REGEN * dt * (CanityRules256Active() && isEndlessRun ? Sys256EndlessStaminaRegenMul() : 1.f) * ((hiddenIn >= 0) ? HIDE_STAMINA_REGEN_MUL : 1.0f);
        if (stamina > StaminaMax()) stamina = StaminaMax();
    }


    PlayerFrameInput input = { inF, inS, moving };
    return input;
}

PlayerFrameInput PlayerCabinMovement(float dt){return MovementIntent(dt,1,1);}
PlayerFrameInput PlayerPrepareMovement(float dt){return MovementIntent(dt,1,0);}
PlayerFrameInput PlayerModalIdle(float dt){return MovementIntent(dt,0,0);}

#include "station7.h"
float PlayerMoveDistance(float dt,int cabin) {
    /* 移速：基础值 + 永久升级 - 状态效果的减速（最多 -45%） */
    float slowMul = 1.0f - FxStrength(FX_SLOW) * 0.45f;
    float darkAdd = flashlightOn ? 0.0f : RunDarkSpeedAdd();
    /* CRANK WALK：有这个技能时摇电也允许移动，只是移速打折 */
    float crankPenalty = SkillCrankWalkPenalty();
    if(SkillOwned(SK_APPRENTICE))crankPenalty*=0.5f;
    float crankMul = !cabin && cranking ? (1.0f - crankPenalty) : 1.0f;
    if (!cabin && cranking) sprinting = 0;            /* 边摇边冲刺太离谱 */
    /* v3.3：**玩家自己也会被胶水粘住** —— 这是胶水的代价，
       扔之前要看清自己站哪，否则等于把自己钉住。 */
    /* v3.3：玩家侧也加体积半径，踩到边就减速（否则「有时候不生效」）。
       减速量 -45% → -20%，只做轻微提醒，不至于逃跑时被自己钉住。 */
    float glueSelf = 1.0f;
    if (!cabin && CanityRules256Active()) {
        glueSelf = Tact256GlueSpeedMulFor(-1, posX, posY); /* 8.1: player self-slow 15% */
    } else if(!cabin) {
        const float gr = GLUE_RADIUS + GLUE_BODY_PAD;
        for (int gi = 0; gi < MAX_GLUE; gi++) {
            if (!glues[gi].active) continue;
            if (Dist2(posX,posY,glues[gi].x,glues[gi].y)<gr*gr &&
                HasLOS(posX,posY,glues[gi].x,glues[gi].y)) {
                glueSelf = GLUE_PLAYER_MUL;
                break;
            }
        }
    }
    /* ==================================================================
     * v7 第 60 轮：**RunSpeedMul() 全工程 0 调用点**
     * ==================================================================
     * 局内技能的卡片明写「LIGHT FOOT: speed -3%」「IRON SKIN: speed -4%」，
     * 而 RunSpeedMul() 就是这两个代价的实现 —— 但从来没人调它。
     * 于是这两条"代价"一分钱都没收，玩家只拿到了好处。
     *
     * 接在这里：它只乘玩家的移动速度，不影响冲刺倍率本身。
     * ================================================================ */
    if(StationPart7(P7_BOOTS)==2)glueSelf=1.f-(1.f-glueSelf)*.5f;
    float sp = StationStride7(sprinting,dt)*(cabin?1.f:EvolutionWebSlow(posX,posY)) * MOVE_SPEED * (1.0f + SkillSpeedAdd() + darkAdd) * slowMul * RelicSpeedMul() * glueSelf * dt * BenchMoveMul()
             * RunSpeedMul()
             * (sprinting ? SPRINT_MULT : 1.0f) * crankMul * (hatchSpeedT > 0.0f ? 1.25f : 1.0f);

        /* 2026-11-08（第 5 轮）：**战役移速倍率**（之前 6 个倍率全部零调用） */
    {

        sp *= CampaignSpeedMulNow();
    }
    /* 第 9 轮「以牙还牙」：受伤后 3 秒 +30% 移速 */
    if (retaliateT > 0.0f) sp *= 1.30f;
    /* 第 8 轮「金币即力量」：每个强度档 +1.5% 移速，上限 +20% */
    {


        if (SkillRaiderPowerOwned()) {
            float add = (float)GoldTier() * 0.015f;
            if (add > 0.20f) add = 0.20f;
            sp *= (1.0f + add);
        }
    }
    if (sprinting && sp < 2.25f*dt) sp=2.25f*dt;
    if (sprinting) sp += fminf(sp*ProtocolSprintBonus(),ProtocolSprintCap()*dt);
    return sp;
}

void PlayerApplyMovement(float dt, const PlayerFrameInput* input) {
    int inF=input->forward,inS=input->strafe;
    float sp=PlayerMoveDistance(dt,0);
    float perpX = -dirY, perpY = dirX;      /* 单位侧向，与 FOV 无关 */
    float dx = 0.0f, dy = 0.0f;
    /* v3.0：**锁盘打开时角色不能移动** ——
       用户实测「解锁的时候角色会乱动，导致这个功能失效」：
       移动条件里根本没检查 lockActive，锁盘开着 WASD 照样走，
       一走开箱子就失去目标，锁盘直接失效。 */
    if (lockActive) {
        dx = 0.0f; dy = 0.0f; sprinting = 0;
    }
    if (!lockActive && !holdingNow && (!cranking || SkillCrankWalkPenalty() > 0.0f)) {          /* 翻找/摇电时不接受移动输入 */
        if (inF > 0) { dx += dirX * sp;  dy += dirY * sp; }
        if (inF < 0) { dx -= dirX * sp;  dy -= dirY * sp; }
        if (inS > 0) { dx += perpX * sp; dy += perpY * sp; }
        if (inS < 0) { dx -= perpX * sp; dy -= perpY * sp; }
        if (inF != 0 && inS != 0) { dx *= 0.7071f; dy *= 0.7071f; }   /* 斜向不加速 */
    } else {
        sprinting = 0;
    }

    float fromX=posX,fromY=posY;
    const int stationHandled=AirP6MazePlayerMove(dx,dy);
    if(AirP6External()&&air.phase){playerMoveSpeedNow=dt>0?hypotf(dx,dy)/dt:0;return;}
    if (!stationHandled && dx != 0.0f && !Blocked(posX + dx, posY) &&
        !Env256MovementSegmentBlocked(posX,posY,posX+dx,posY)) posX += dx;
    if (!stationHandled && dy != 0.0f && !Blocked(posX, posY + dy) &&
        !Env256MovementSegmentBlocked(posX,posY,posX,posY+dy)) posY += dy;
    float displacement=Dist2(fromX,fromY,posX,posY);
    playerMoveSpeedNow=dt>0 ? sqrtf(displacement)/dt : 0;
    if (CanityRules256Active() && displacement > 0.0001f)
        Env256OnActorMoveThrough(posX, posY, 1);
    /* Collision can reject all movement even while a direction key is held.
       Arm the silent steps at the first actual displacement, before noise. */
    quietStepTime=fmaxf(0,quietStepTime-dt);
    if(displacement>1e-8f) {
        if(ghostStillT>=3 && SkillGhostLandOwned())quietStepTime=3;
        ghostStillT=0;
    } else if(ghostStillT<99)ghostStillT+=dt;

}

void PlayerTickBatteryWarning(float dt) {
    static int warned=0,lastFloor=-1;
    static float previous=100,rearm=0;
    if(!(dt>0) || !isfinite(dt))return;
    if(!LoopRunClockLive() || trainingMode)return;
    if(currentLevel!=lastFloor){warned=0;rearm=0;previous=100;lastFloor=currentLevel;}
    if(!isfinite(battery))return;
    if(battery>24){rearm+=dt;if(rearm>=3)warned=0;}
    else rearm=0;
    if(battery<=20 && previous>20 && !warned){PlaySfx(SFX_LOW_BATTERY,.6f);warned=1;}
    previous=battery;
}
