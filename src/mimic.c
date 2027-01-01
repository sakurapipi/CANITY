#include "bench.h"
#include "relics.h"
#include "vertical258.h"
#include "system_256.h"
#include "plan20_prototypes.h"
#include "daily_candidate.h"
#include "event_runtime.h"
#include "protocol.h"
#include "monster_evolution.h"
#include "threat_tier.h"
#include "tactical_tools.h"
/*
 * Canity — 宝箱怪 MIMIC 实现
 *
 * 状态机：
 *   MIM_DISGUISED  伪装（呼吸 + 歪锁扣 + 没有浮尘）
 *     ├─ 玩家在旁边观察 1.5 秒不按 E  → MIM_SEEN（识破，0 收益，永不再激怒）
 *     ├─ 翻找进度 ≥ 60%              → MIM_ANGRY（挨咬 -25）
 *     ├─ 回声箭命中                   → 只打标记，状态不变
 *     └─ 扳手敲中                     → MIM_ANGRY（**不挨咬**）
 *   MIM_ANGRY      追击 8 秒，每 2 秒发一次 12 格噪音
 *     ├─ 抓中                         → 理智 -35 + 脱手全部投掷物
 *     ├─ 藏身 3 秒 / 拉开 3.5 格 / 硬直中被打断 → MIM_GONE
 *   MIM_GONE       原地生成空壳
 *
 * 它**不可杀**：没有 MIM_DEAD。扳手只能逼它现形和击退。
 */
#include "common.h"
#include "monster_rules.h"
#include "monster_rules.h"
#include "item_effects.h"
#include "mimic.h"
#include "ai_steering.h"
#include "config_256.h"
#include "predatory_256.h"
#include "tactical_256.h"
#include "bestiary.h"
#include "loop_api.h"
#include "player_api.h"
#include "run_stats.h"
#include "world_api.h"
#include "present_api.h"
#include "entity.h"
#include "ui.h"
#include "audio.h"
#include "lang.h"
#include "sprites.h"

Mimic mimics[MIM_MAX];
int   mimicCount = 0;
int   mimicsEscapedThisRun = 0;

/* 空壳要等它离场后才出现，这里记一下位置（容器由 game.c 那边生成） */
extern Container containers[MAX_CONTAINERS];
extern int containerCount;
extern int currentLevel;

/* ------------------------------------------------------------------ */
/* 生命周期                                                            */
/* ------------------------------------------------------------------ */

/* Both a reveal bite and a chase catch count for the same no-hit rewards. */
static void ApplyMimicSanityLoss(float loss) {
    if (loss <= 0.0f) return;
    if (sanity > 0.0f) tookDamage = floorTookDamage = 1;
    sanity = fmaxf(0.0f, sanity - loss);
}

void MimicReset(void) {
    for (int i = 0; i < MIM_MAX; i++) {
        mimics[i].state = MIM_NONE;
        mimics[i].containerIdx = -1;
        mimics[i].marked = 0;
        mimics[i].stun = 0.0f;
        mimics[i].noiseT = 0.0f;
        mimics[i].seenTimer = 0;
        mimics[i].caughtRecorded = 0;
    }
    mimicCount = 0;
}

/* 在 GenerateLevel 里、**ApplyLockboxes 之前**调用。
   只挑 content == 0 且 locked == 0 的箱子 ——
   保险丝箱（content == 1）绝不能被替换，否则整层无解。 */
void MimicTrySpawn(int level, int containerTotal) {
    if (level < MonsterMinimumFloor(SPAWN_MIMIC)) return;
    if (mimicCount >= MIM_MAX) return;

    int pct = MonsterFloorChance(SPAWN_MIMIC,level);
    if ((DailyCandidateSimRandom() % 100) >= pct) return;

    /* 挑一个普通箱（2.56：在保险丝与直补保底之后选槽，严禁抢占保险丝、密库或唯一保底补给） */
    int directSupplies = 0;
    if (CanityRules256Active()) {
        for (int i = 0; i < containerTotal && i < MAX_CONTAINERS; i++) {
            if (!containers[i].active || containers[i].searched || containers[i].mimicHost) continue;
            if (containers[i].content == 2 || containers[i].content == 3) directSupplies++;
        }
    }
    int cand[MAX_CONTAINERS];
    int n = 0;
    for (int i = 0; i < containerTotal && i < MAX_CONTAINERS; i++) {
        if (!containers[i].active) continue;
        if (containers[i].locked) continue;
        if (containers[i].searched || containers[i].mimicHost) continue;
        if (CanityRules256Active()) {
            if (containers[i].content == 1 || containers[i].content == 11) continue;
            if (directSupplies <= 1 && (containers[i].content == 2 || containers[i].content == 3)) continue;
        } else {
            if (containers[i].content != 0) continue;   /* 保险丝箱永不替换 */
        }
        cand[n++] = i;
    }
    if (n <= 0) return;

    int pick = cand[DailyCandidateSimRandom() % n];
    if (CanityRules256Active()) containers[pick].content = 0;
    int slot = mimicCount++;
    Mimic* m = &mimics[slot];
    m->state        = MIM_DISGUISED;
    m->x            = containers[pick].x;
    m->y            = containers[pick].y;
    m->timer        = 0.0f;
    m->noiseT       = 0.0f;
    m->hideTime     = 0.0f;
    m->breathPh     = (float)(DailyCandidateSimRandom() % 100) * 0.0628f;
    m->stun         = 0.0f;
    m->containerIdx = pick;
    m->marked       = 0;
    m->seenTimer    = 0;
    m->caughtRecorded = 0;

    /* 它占住这个箱子槽，但**槽要保持 active** ——
       交互检测（hoverKind）扫的是 containers[]，停用了就按不到 E。 */
    containers[pick].mimicHost = 1;
    uiDirty = 1;
}

/* ------------------------------------------------------------------ */
/* 现形                                                                */
/* ------------------------------------------------------------------ */

static void MimicRecordCaught(Mimic* m) {
    if (!m->caughtRecorded) {
        m->caughtRecorded = 1;
        Sys256DossierCaughtActor(EVO_MIMIC+(int)(m-mimics));
        BestiaryMarkCaught(BST_ID_MIMIC);
    }
}

static int MimicSlotIndex(const Mimic* m) {
    int idx = (int)(m - mimics);
    return (idx >= 0 && idx < MIM_MAX) ? idx : 0;
}

static void MimicReveal(Mimic* m, int bitten) {
    if (!m || m->state != MIM_DISGUISED) return;
    int idx = MimicSlotIndex(m);
    BestiaryMarkSeen(BST_ID_MIMIC);
    BestiaryNoteFloor(BST_ID_MIMIC, currentLevel);
    m->state = MIM_ANGRY;
    Sys256DossierEncounterActor(EVO_MIMIC+idx);
    if(m->containerIdx>=0 && m->containerIdx<containerCount)
        containers[m->containerIdx].active=0;
    m->timer = 0.0f;
    m->noiseT = MIM_NOISE_T;      /* 现形后 2 秒发第一声 */
    if (CanityRules256Active()) {
        PredMimicState* pm = Pred256MimicState(idx);
        if (pm) { pm->moving = 0; pm->unseenTime = 0.0f; pm->lungeUsed = 0; }
        Pred256SetAction(EVO_MIMIC + idx, PRED_ACT_ALERT, 0.5f);
    }
    PlaySfx(SFX_GLASS, 0.85f);
    SpawnParticles(m->x, m->y, 2);
    if (bitten) {
        MimicRecordCaught(m);
        float scareLoss = CanityRules256Active() ? 22.0f : MIM_SCARE_SANITY;
        if(CanityRules256Active())
            scareLoss=Plan20PawnInterruptHit(RelicContactLoss(ProtocolContactLoss(scareLoss*BenchFearDamageMul(),scareLoss),currentLevel));
        ApplyMimicSanityLoss(scareLoss);
        if (CanityRules256Active()) Pred256SetAction(EVO_MIMIC + idx, PRED_ACT_ATTACK, 0.5f);
        (void)0; /* Enemy encounter narration removed. */
        (void)0; /* No encounter-toast timer. */
    } else {
        (void)0; /* Enemy encounter narration removed. */
        (void)0; /* No encounter-toast timer. */
    }
    uiDirty = 1;
}

/* ------------------------------------------------------------------ */
/* 离场：钻回墙里，原地留一个空壳                                       */
/* ------------------------------------------------------------------ */

static void MimicVanish(Mimic* m, int escaped) {
    if (!m || m->state == MIM_GONE) return;
    int idx = MimicSlotIndex(m);
    if (escaped) { Sys256DossierEscapeActor(EVO_MIMIC+idx); BestiaryMarkEscaped(BST_ID_MIMIC); }
    else MimicRecordCaught(m);
    m->state = MIM_GONE;
    if (CanityRules256Active()) {
        Pred256ReleaseOwner(EVO_MIMIC + idx);
        Pred256SetAction(EVO_MIMIC + idx, PRED_ACT_DISENGAGE, 0.6f);
    }
    /* 2026-11-05：**在原地留下空壳** —— 这是全部奖励的载体。
       它生成时占着一个 container 槽并把它 active=0 掉，
       这里把那个槽原样激活即可，不需要新位置。 */
    if (m->containerIdx >= 0) {
        containers[m->containerIdx].mimicHost = 0;   /* 解除占用 */

        MimicSpawnShell(m->containerIdx, m->x, m->y);
    }
    m->containerIdx = -1;

    /* 记录奖励规格，game.c 生成空壳时读 */
    if (escaped) {
        mimicsEscapedThisRun++;
        if (mimicsEscapedThisRun > MIM_MAX) mimicsEscapedThisRun = MIM_MAX;
    }

    PlaySfx(SFX_POWER, 0.7f);
    SpawnParticles(m->x, m->y, 2);
    (void)0; /* Enemy encounter narration removed. */
    (void)0; /* No encounter-toast timer. */
    uiDirty = 1;
}

/* ------------------------------------------------------------------ */
/* 交互钩子                                                            */
/* ------------------------------------------------------------------ */

/* 翻找过程中每帧调一次。progress = holdTimer / SEARCH_TIME。
   返回 1 = 被咬（调用方要把 holdTimer 归零）。 */
int MimicOnSearchStep(int containerIdx, float progress) {
    for (int i = 0; i < mimicCount; i++) {
        Mimic* m = &mimics[i];
        /* 只有"已经离场"的才不参与；DISGUISED / SEEN 都还能咬 */
        if (m->state == MIM_NONE || m->state == MIM_ANGRY || m->state == MIM_GONE) continue;
        if (m->containerIdx != containerIdx) continue;
        float revealPct = CanityRules256Active() ? 0.65f : MIM_REVEAL_PCT;
        if (EventEntranceProtected() || progress < revealPct - (EventBloodMoon() ? .08f : 0)) return 0;
        MimicReveal(m, 1);
        return 1;
    }
    return 0;
}

/* 回声箭：**只打标记，不惊动**。
   让玩家知道"这个箱子有问题"，从而提前找好藏身点再开。 */
void MimicOnEchoHit(int containerIdx) {
    for (int i = 0; i < mimicCount; i++) {
        Mimic* m = &mimics[i];
        if (m->state != MIM_DISGUISED && m->state != MIM_SEEN) continue;
        if (m->containerIdx != containerIdx) continue;
        m->marked = 1;
        Sys256DossierCounterActor(EVO_MIMIC+i,BST_COUNTER_ECHO);
        BestiaryMarkSeen(BST_ID_MIMIC);
        BestiaryNoteFloor(BST_ID_MIMIC, currentLevel);
        PlaySfx(SFX_PICKUP, 0.5f);
        (void)0; /* Enemy encounter narration removed. */
        (void)0; /* No encounter-toast timer. */
        uiDirty = 1;
    }
}

/* 扳手挥击：伪装态 → 逼现形且**不挨咬**；现形态 → 击退 + 硬直。
   ⚠ 它不在 monHunters[] 里，MonsterCollect 永远扫不到 ——
     所以扳手那边必须单独调用这个函数（铁律二十二 登记点 ⑫）。 */
int MimicWrenchSweep(float px, float py, float facing, float range) {
    return MimicWrenchArc(px,py,facing,range,-2.f,-1,MIM_WRENCH_KNOCK,MIM_WRENCH_STUN);
}
int MimicWrenchArc(float px,float py,float facing,float range,float minDot,int target,float impulse,float stagger){
    int hitAny = 0;
    for (int i = 0; i < mimicCount; i++) {
        if(target>=0 && i!=target)continue;
        Mimic* m = &mimics[i];
        if (m->state != MIM_DISGUISED && m->state != MIM_SEEN && m->state != MIM_ANGRY) continue;

        float dx = m->x - px, dy = m->y - py;
        float d2 = dx * dx + dy * dy;
        if (d2 > range * range || !VerticalContact(px,py,m->x,m->y) || !HasLOS(px,py,m->x,m->y)) continue;

        /* 朝向检查：只打身前半圆 */
        if (range > 0.01f) {
            float dot = dx * cosf(facing) + dy * sinf(facing);
            if (dot < (minDot < -1.f ? -0.15f*range : minDot*sqrtf(d2))) continue;
        }

        Sys256DossierCounterActor(EVO_MIMIC+i,BST_COUNTER_WRENCH);
        if (m->state == MIM_DISGUISED) {
            MimicReveal(m, 0);             /* 不挨咬 */
        } else {
            m->stun=fmaxf(m->stun,stagger+ProtocolWrenchStunBonus());
            if (CanityRules256Active()) Pred256SetAction(EVO_MIMIC + i, PRED_ACT_STAGGER, m->stun);
            float len=fmaxf(.01f,sqrtf(d2));
            for(int step=4;step>=1;step--) {
                float push=impulse*step/(4*len);
                float nx=m->x+dx*push,ny=m->y+dy*push;
                if(VerticalContact(m->x,m->y,nx,ny) && AiMoveAllowed(m->x,m->y,nx,ny) && HasLOS(m->x,m->y,nx,ny)) {m->x=nx;m->y=ny;break;}
            }
        }
        hitAny = 1;
    }
    return hitAny;
}

/* 胶水：定身 2 秒（复用 stun）。
   ⚠ 调用点在 throwing.c / game.c 的胶水落地处（铁律二十二 登记点）。 */
void MimicOnGlue(float x, float y) {
    for (int i = 0; i < mimicCount; i++) {
        Mimic* m = &mimics[i];
        if (m->state != MIM_ANGRY) continue;
        float dx = m->x - x, dy = m->y - y;
        if (dx*dx+dy*dy>2.2f*2.2f || !HasLOS(x,y,m->x,m->y))continue;
        m->stun=fmaxf(m->stun,2.0f);
        Sys256DossierCounterActor(EVO_MIMIC+i,BST_COUNTER_GLUE);
        uiDirty = 1;
    }
}

/* ------------------------------------------------------------------ */
/* 每帧                                                                */
/* ------------------------------------------------------------------ */

void MimicTick(float dt) {
    if (dt <= 0.0f) return;

    for (int i = 0; i < mimicCount; i++) {
        Mimic* m = &mimics[i];
        m->timer += dt;
        m->breathPh += dt * 2.6f;       /* 破绽①：呼吸 */

        if (m->stun > 0.0f) {
            /* Interrupt the armed tongue before the movement guard skips AI.
               A stopped tell must not resume after the stun without warning. */
            if (m->state == MIM_ANGRY && evolution.actors[EVO_MIMIC+i].phase)
                (void)EvolutionMimicUpdate(i,dt);
            m->stun -= dt;
            if (m->stun < 0.0f) m->stun = 0.0f;
        }

        if (m->state == MIM_DISGUISED) {
            (void)EvolutionMimicUpdate(i,dt);
            /* ============================================================
             * 2026-11-05 修：**这里原来会把宝箱怪变成死箱子**
             * ------------------------------------------------------------
             * 旧逻辑：玩家在 2.2 格内待满 1.5 秒 → 自动进入 MIM_SEEN。
             * 而 MimicOnSearchStep 只处理 MIM_DISGUISED ——
             * 于是"走过去、站一下、再开"这条最自然的路径，
             * 触发不到咬人 / 现形 / 追击，怪物彻底哑火。
             *
             * 而且「绕开 = 0 收益」定下来之后，MIM_SEEN 本来就没有奖励，
             * 它唯一的作用就是把这条怪废掉。
             *
             * 现在：靠近只给**一次提示**（教玩家看破绽），**不改状态**。
             * 想避开它就把 E 松开走人 —— 不给钱，也不需要"识破"这个状态。
             * ============================================================ */
            float dx = posX - m->x, dy = posY - m->y;
            if (dx * dx + dy * dy < 2.6f * 2.6f) {
                /* A fair, close-range tell on a natural breath, never an auto-reveal. */
                float d2=dx*dx+dy*dy;
                if(Plan20PrototypeEnabled(P20_MIMIC_CUE) && CurrentRunThreatTier()==0 &&
                   hiddenIn<0 && pickupMsgTimer<=0 && d2>.01f &&
                   -(dx*dirX+dy*dirY)>.6f*sqrtf(d2) && HasLOS(posX,posY,m->x,m->y) &&
                   floorf(m->breathPh/6.2831853f)>floorf((m->breathPh-2.6f*dt)/6.2831853f)){
                    AudioPlayWorld(SFX_GLASS,m->x,m->y,.26f,4,1);
                    pickupMsg=Tr("The latch rises and falls with a breath.","锁扣随呼吸轻轻起落。");pickupMsgTimer=1.2f;uiDirty=1;
                }
                m->seenTimer++;
                if (m->seenTimer == 90) {     /* 只提示一次 */
                    (void)0; /* Enemy encounter narration removed. */
                    (void)0; /* No encounter-toast timer. */
                    uiDirty = 1;
                }
            } else {
                m->seenTimer = 0;
            }
            continue;
        }

        if (m->state == MIM_SEEN) continue;

        if (m->state == MIM_ANGRY) {
            float chaseLimit = CanityRules256Active()
                ? (MonsterTierAtLeast(2) ? 9.0f : MIM_CHASE_TIME)
                : (MonsterTierAtLeast(2) ? 8.4f : MIM_CHASE_TIME);
            if(m->timer>=chaseLimit){MimicVanish(m,1);continue;}
            m->hideTime=hiddenIn>=0?m->hideTime+dt:0;
            if(m->hideTime>=3.0f){MimicVanish(m,1);continue;}
            if (CanityRules256Active()) {
                if (m->stun > 0.0f) {
                    Pred256SetChasing(EVO_MIMIC + i, 0);
                    Pred256SetAction(EVO_MIMIC + i, PRED_ACT_STAGGER, m->stun);
                } else {
                    Pred256SetChasing(EVO_MIMIC + i, 1);
                }
            }
            if(m->stun>0 || EvolutionMimicUpdate(i,dt))continue;
            /* 抓中判定 */
            float dx = posX - m->x, dy = posY - m->y;
            float d2 = dx * dx + dy * dy;
            if (d2 < MIM_CATCH_R * MIM_CATCH_R && hiddenIn < 0 && !PlayerInsidePoweredExitSafety() &&
                VerticalContact(m->x,m->y,posX,posY) && HasLOS(m->x, m->y, posX, posY)) {
                float catchDmg = Plan20PawnInterruptHit(RelicContactLoss(ProtocolContactLoss(MIM_CATCH_SANITY*BenchFearDamageMul(), MIM_CATCH_SANITY),currentLevel)) *
                                 Pred256TierDamageMul(CurrentRunThreatTier());
                ApplyMimicSanityLoss(catchDmg);
                if (CanityRules256Active()) {
                    Pred256NotePlayerCaught();
                    Pred256SetAction(EVO_MIMIC + i, PRED_ACT_ATTACK, 0.5f);
                }
                MonsterContactCue();
                /* 强制脱手全部投掷物 */
                { 
                  bottles = 0; flares = 0; smokeBombs = 0; gluePots = 0;
                  echoBolts = 0; decoys = 0; phaseBeacons=0; }
                PlaySfx(SFX_GLASS, 1.0f);
                MimicVanish(m,0);
                continue;
            }

            /* 甩掉：藏身点里 3 秒 */
            if (hiddenIn>=0)continue;

            /* 甩掉：拉开 3.5 格 */
            if (d2 > MIM_LOSE_DIST * MIM_LOSE_DIST) { MimicVanish(m,1); continue; }

            /* 超时 */
            if (m->timer >= chaseLimit) { MimicVanish(m,1); continue; }

            /* 追击移动（硬直时不走） */
            if (m->stun <= 0.0f && d2 > 0.01f) {
                float sp = playerMoveSpeedNow;
                if (sp < 1.6f) sp = 1.6f;              /* 走路基准 */
                sp=fminf(MonsterMovementCap(),sp*MIM_SPEED_MUL*MonsterThreatScale(SPAWN_MIMIC)*
                         Pred256TierSpeedMul(CurrentRunThreatTier())*modSpeedMul*
                         Tact256GlueSpeedMulFor(6, m->x, m->y));
                if (CanityRules256Active()) Pred256SetAction(EVO_MIMIC + i, PRED_ACT_CHASE, 0.5f);
                float len = sqrtf(d2);
                const float nx = m->x + dx / len * sp * dt;
                const float ny = m->y + dy / len * sp * dt;
                /* Stay on the walkable side of walls; slide along a clear axis. */
                if (AiMoveAllowed(m->x,m->y,nx,ny)) { m->x = nx; m->y = ny; }
                else if (nx != m->x && AiMoveAllowed(m->x,m->y,nx,m->y)) m->x = nx;
                else if (ny != m->y && AiMoveAllowed(m->x,m->y,m->x,ny)) m->y = ny;
            }

            /* 噪音：它真正的危险性 */
            m->noiseT -= dt;
            if (m->noiseT <= 0.0f) {
                m->noiseT = MIM_NOISE_T;
                MakeNoise(m->x, m->y, MIM_NOISE_R);
                PlaySfx(SFX_GLASS, 0.28f);
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* 渲染                                                                */
/* ------------------------------------------------------------------ */

/* 2026-11-08（第 13 轮）：MimicDraw 是常量桩（全工程零调用），已删 */
