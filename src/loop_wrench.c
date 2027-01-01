#include "vertical258.h"
#include "bestiary.h"
#include "system_256.h"
#include "progression.h"
/* Wrench charge -> swing -> contact; private per-swing and key state. */
#include "common.h"
#include "loop_private.h"
#include "protocol.h"
#include "tutorial.h"
#include "lockbox.h"
#include "wrench.h"
#include "airlock.h"
#include "config_256.h"
#include "predatory_256.h"
#include "tactical_256.h"
#include "monster_evolution.h"
#include "threat_tier.h"
#include "player_tick.h"
#include "entity.h"
#include "state.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "loop_api.h"
#include "plat.h"
#include "daily.h"
#include "difficulty.h"
#include "upgrade_run.h"
#include "bench.h"
#include "skills.h"
#include "audio.h"
#include "spider.h"
#include "warden.h"
#include "mimic.h"
#include "hints.h"
#include "lang.h"

#define WRENCH_SWING_FRAMES 5
#define WRENCH_HIT_FRAME 2

float wrenchSwingT = 0.0f;      /* 剩余时间 */
static float wrenchSwingPower = 1.0f;  /* 这次挥击的力度 */
static int wrenchSwingHit = 0;       /* 已经判定过了吗 */
static WrenchActionKind wrenchSwingKind = WRENCH_ACT_LIGHT;
static float wrenchSwingScale = 1.0f;  /* 1.0 normal, <1.0 low-stamina weak push */
static int wrenchPerfectTarget = -1;   /* locked evoId for WRENCH_ACT_PERFECT */

static float WrenchSwingProgress(void) {
    if (wrenchSwingT <= 0.0f) return 1.0f;
    return 1.0f - wrenchSwingT / (WRENCH_SWING_TIME * DiffWrenchWindowMul());
}

/* 当前第几帧（0..4） */
static int WrenchSwingFrame(void) {
    float p = WrenchSwingProgress();
    int f = (int)(p * (float)WRENCH_SWING_FRAMES);
    if (f < 0) f = 0;
    if (f >= WRENCH_SWING_FRAMES) f = WRENCH_SWING_FRAMES - 1;
    return f;
}

static int WrenchReachable(float x,float y,float tx,float ty){
    return VerticalContact(x,y,tx,ty) && HasLOS(x,y,tx,ty);
}

static int WrenchActorPos(int evoId, float *x, float *y) {
    if (evoId >= 0 && evoId < MON_HUNTER_MAX) {
        if (!monHunters[evoId].active) return 0;
        *x = monHunters[evoId].x; *y = monHunters[evoId].y; return 1;
    }
    if (evoId >= EVO_LIGHT && evoId < EVO_LIGHT + LIGHTBEAST_MAX) {
        int idx = evoId - EVO_LIGHT;
        if (!lightBeasts[idx].active) return 0;
        *x = lightBeasts[idx].x; *y = lightBeasts[idx].y; return 1;
    }
    if (evoId == EVO_SPIDER) {
        if (!SpiderActive()) return 0;
        *x = SpiderX(); *y = SpiderY(); return 1;
    }
    if (evoId == EVO_COLLECTOR) {
        if (!CollectorActive()) return 0;
        *x = CollectorX(); *y = CollectorY(); return 1;
    }
    if (evoId == EVO_SCAV) {
        if (!ScavengerActive()) return 0;
        *x = ScavengerX(); *y = ScavengerY(); return 1;
    }
    if (evoId == EVO_WARDEN) {
        if (!WardenActive()) return 0;
        *x = WardenX(); *y = WardenY(); return 1;
    }
    if (evoId == EVO_MIMIC || evoId == EVO_MIMIC + 1) {
        int idx = evoId - EVO_MIMIC;
        if (mimics[idx].state != MIM_ANGRY) return 0;
        *x = mimics[idx].x; *y = mimics[idx].y; return 1;
    }
    return 0;
}

/* 13.3 Perfect Counter candidate selection:
 * Earliest imminent impact -> closest facing alignment -> shortest distance -> lowest stable evoId. */
static int WrenchPickPerfectTarget(void) {
    if(air.phase)return -1; /* Sector telegraphs belong to the far side of the hatch. */
    WrenchActionSpec spec;
    Tact256WrenchSpec(WRENCH_ACT_PERFECT, RunUpgWrenchLevel(), &spec);
    float maxWin = Tact256PerfectCounterWindow(difficulty);
    int bestId = -1;
    float bestTime = 1e9f, bestDot = -2.0f, bestDist2 = 1e9f;
    for (int id = 0; id < EVO_ACTORS; id++) {
        float timeLeft = 0.0f;
        if (!Tact256ActorTelegraphTimeLeft(id, &timeLeft)) continue;
        if (timeLeft > maxWin) continue;
        float ax = 0.0f, ay = 0.0f;
        if (!WrenchActorPos(id, &ax, &ay)) continue;
        float dx = ax - posX, dy = ay - posY;
        float d2 = dx * dx + dy * dy;
        if (d2 > spec.range * spec.range) continue;
        float d = sqrtf(fmaxf(0.0001f, d2));
        float dot = (dx * dirX + dy * dirY) / d;
        if (dot < spec.halfArcCos) continue;
        if (!WrenchReachable(posX, posY, ax, ay)) continue;

        int better = 0;
        if (bestId < 0) better = 1;
        else if (timeLeft < bestTime - 0.005f) better = 1;
        else if (fabsf(timeLeft - bestTime) <= 0.005f && dot > bestDot + 0.005f) better = 1;
        else if (fabsf(timeLeft - bestTime) <= 0.005f && fabsf(dot - bestDot) <= 0.005f && d2 < bestDist2 - 0.01f) better = 1;
        if (better) {
            bestId = id;
            bestTime = timeLeft;
            bestDot = dot;
            bestDist2 = d2;
        }
    }
    return bestId;
}

static void PushMonsterSafely(Monster *target, float ux, float uy, float push) {
    if (!target || push <= 0.0f) return;
    int steps=(int)ceilf(push/.12f);
    float ox=target->x,oy=target->y;
    for(int step=1;step<=steps;step++){
        float travel=push*step/steps,nx=ox+ux*travel,ny=oy+uy*travel;
        if(Blocked(nx,ny)||!WrenchReachable(target->x,target->y,nx,ny))break;
        target->x=nx;target->y=ny;
    }
}

static void WrenchApplyHit256(void) {
    WrenchActionSpec spec;
    Tact256WrenchSpec(wrenchSwingKind, RunUpgWrenchLevel(), &spec);
    float push = (spec.knockback + BenchKnockExtra()) * wrenchSwingScale * (sanity<30 ? Sys256BoonScale(END_BOON_DESP_COUNTER,.15f) : 1.f);
    float stun = spec.stun * BenchKnockStunMul() * wrenchSwingScale;
    int isHeavy = (wrenchSwingKind == WRENCH_ACT_HEAVY);
    int isPerfect = (wrenchSwingKind == WRENCH_ACT_PERFECT);
    int hitAny = 0;

    /* 1. Hunters (0..2) & Light Beasts (3..4) */
    Monster *targets[5] = { Hunter0(), Hunter1(), Hunter2(), &lightBeast, &lightBeast2 };
    int evoIds[5] = { EVO_HUNTER, EVO_HUNTER + 1, EVO_HUNTER + 2, EVO_LIGHT, EVO_LIGHT + 1 };
    for (int i = 0; i < 5; i++) {
        Monster *m = targets[i];
        int evoId = evoIds[i];
        if (!m->active) continue;
        if (isPerfect && evoId != wrenchPerfectTarget) continue;
        float dx = m->x - posX, dy = m->y - posY;
        float d2 = dx * dx + dy * dy;
        if (d2 > spec.range * spec.range) continue;
        float d = sqrtf(fmaxf(0.0001f, d2));
        float ux = dx / d, uy = dy / d;
        if (ux * dirX + uy * dirY < spec.halfArcCos) continue;
        if (!WrenchReachable(posX, posY, m->x, m->y)) continue;

        PushMonsterSafely(m, ux, uy, push);
        float finalStun = (stun + ProtocolWrenchStunBonus()) * Tact256GenericCcTierMul(CurrentRunThreatTier());
        m->stun = fmaxf(m->stun, finalStun);
        ProgressionWrenchContact(m);
        if (evoId >= EVO_LIGHT) {
            /* Light Beast: Heavy causes brief light loss; Perfect cancels charge/dim/eclipse. */
            if (isHeavy || isPerfect) {
                evolution.actors[evoId].phase = 0;
                evolution.actors[evoId].timer = 0.0f;
                evolution.actors[evoId].aux=0;
                EvolutionRelease(evoId);
                Pred256CancelLightDim();
                Pred256ReleaseSpecial(evoId);
            }
        } else if (isHeavy) {
            /* Hunter Heavy: keeps realistic impact sound. */
            MakeNoise(m->x, m->y, 10.0f);
        }
        Sys256DossierCounterActor(evoId,BST_COUNTER_WRENCH);
        Pred256SetAction(evoId, PRED_ACT_STAGGER, m->stun);
        if(BenchShock() && finalStun > 0.0f){
            /* Acknowledge only this listener's old events. The shared sound
               field and the other listeners' memories remain unchanged. */
            m->memX=m->tx=m->x;m->memY=m->ty=m->y;m->memAge=0;
            m->sightHold=m->huntTimer=m->stateTimer=0;m->suspTarget=-1;
            evolution.actors[evoId].event=evolution.sequence;
            if(i<MON_HUNTER_MAX)Pred256HunterForgetSound(i);
        }
        m->state = 0; m->pathLen = 0; m->pathIdx = 0; m->repath = 0.0f;
        if (i == 0) TutorialRecordAction(TUTOR_WRENCH);
        SpawnParticles(m->x, m->y, 1);
        knockCountRun++;
        hitAny = 1;
    }

    /* 2. Spider: Light clears nearby webs; Heavy/Perfect dispels & interrupts web/ceiling attack. */
    if (!isPerfect || wrenchPerfectTarget == EVO_SPIDER) {
        if(EvolutionClearWeb(posX + dirX * 0.9f, posY + dirY * 0.9f, spec.range)>0)
            Sys256DossierCounterType(BST_ID_SPIDER,BST_COUNTER_WRENCH);
        if (SpiderActive()) {
            float dx = SpiderX() - posX, dy = SpiderY() - posY;
            float d2 = dx * dx + dy * dy;
            float d = sqrtf(fmaxf(0.0001f, d2));
            if (d2 <= spec.range * spec.range && (dx * dirX + dy * dirY) / d >= spec.halfArcCos &&
                WrenchReachable(posX, posY, SpiderX(), SpiderY())) {
                SpawnParticles(SpiderX(), SpiderY(), 1);
                Sys256DossierCounterActor(EVO_SPIDER,BST_COUNTER_WRENCH);
                if (isHeavy || isPerfect) SpiderDispel();
                else EvolutionClearWeb(SpiderX(), SpiderY(), 2.0f);
                knockCountRun++;
                hitAny = 1;
            }
        }
    }

    /* 3. Collector: Light interrupts theft; Heavy/Perfect recovers remaining loot & pushes back. */
    if (CollectorActive() && (!isPerfect || wrenchPerfectTarget == EVO_COLLECTOR)) {
        float dx = CollectorX() - posX, dy = CollectorY() - posY;
        float d2 = dx * dx + dy * dy;
        float d = sqrtf(fmaxf(0.0001f, d2));
        if (d2 <= spec.range * spec.range && (dx * dirX + dy * dirY) / d >= spec.halfArcCos &&
            WrenchReachable(posX, posY, CollectorX(), CollectorY())) {
            Sys256DossierCounterActor(EVO_COLLECTOR,BST_COUNTER_WRENCH);
            if (isHeavy || isPerfect) CollectorBurstBounty();
            else CollectorHitByWrench(posX, posY);
            knockCountRun++;
            hitAny = 1;
        }
    }

    /* 4. Scavenger: Light short-check; Heavy delays breach; Perfect cancels un-resolved grab. */
    if (ScavengerActive() && (!isPerfect || wrenchPerfectTarget == EVO_SCAV)) {
        float dx = ScavengerX() - posX, dy = ScavengerY() - posY;
        float d2 = dx * dx + dy * dy;
        float d = sqrtf(fmaxf(0.0001f, d2));
        if (d2 <= spec.range * spec.range && (dx * dirX + dy * dirY) / d >= spec.halfArcCos &&
            WrenchReachable(posX, posY, ScavengerX(), ScavengerY())) {
            Sys256DossierCounterActor(EVO_SCAV,BST_COUNTER_WRENCH);
            ScavengerWrenchImpact(posX, posY, push, stun, isPerfect);
            SpawnParticles(ScavengerX(), ScavengerY(), 1);
            knockCountRun++;
            hitAny = 1;
        }
    }

    /* 5. Warden: Light slight push; Heavy disrupts patrol/chase; Perfect neutralises contact without removing blockade. */
    if (WardenActive() && (!isPerfect || wrenchPerfectTarget == EVO_WARDEN)) {
        float dx = WardenX() - posX, dy = WardenY() - posY;
        float d2 = dx * dx + dy * dy;
        float d = sqrtf(fmaxf(0.0001f, d2));
        if (d2 <= spec.range * spec.range && (dx * dirX + dy * dirY) / d >= spec.halfArcCos &&
            WrenchReachable(posX, posY, WardenX(), WardenY())) {
            Sys256DossierCounterActor(EVO_WARDEN,BST_COUNTER_WRENCH);
            WardenWrenchImpact(posX, posY, push, stun, isPerfect);
            SpawnParticles(WardenX(), WardenY(), 1);
            knockCountRun++;
            hitAny = 1;
        }
    }

    /* 6. Mimic: Light safely exposes disguise; Heavy knocks back; Perfect interrupts lunge. */
    if (!isPerfect || wrenchPerfectTarget == EVO_MIMIC || wrenchPerfectTarget == EVO_MIMIC + 1) {
        int target=isPerfect?wrenchPerfectTarget-EVO_MIMIC:-1;
        if(MimicWrenchArc(posX,posY,atan2f(dirY,dirX),spec.range,spec.halfArcCos,target,push,stun)){
            if(isPerfect){
                evolution.actors[wrenchPerfectTarget].phase=0;
                evolution.actors[wrenchPerfectTarget].timer=0;
                EvolutionRelease(wrenchPerfectTarget);
                Pred256ReleaseSpecial(wrenchPerfectTarget);
            }
            hitAny=1;
        }
    }

    if (hitAny) {
        if(isPerfect)Tact256SetLastWrenchAction(WRENCH_ACT_PERFECT,.55f);
        wrenchHitFlashT = isPerfect ? 0.35f : 0.22f;
        if (SkillOwned(SK_COUNTER_REPOSITION) && retaliateT < 1.0f) retaliateT = 1.0f;
        PlaySfx(isPerfect ? SFX_METAL_SCRAPE : SFX_POWER, isPerfect ? 0.90f : 0.65f);
        AddShake(isPerfect ? 0.22f : 0.16f, isPerfect ? 0.16f : 0.12f);
    }
}

/* ---- 真正结算击退（在命中帧调用一次）---- */
static unsigned int wrenchHitMask=0;
static void WrenchApplyHit(float power) {
    if(air.phase && !AirSealingLive()){
        if(wrenchSwingHit)return;
        wrenchSwingHit=1;
        if(!AirCombatActive())return;
        WrenchActionSpec spec;
        Tact256WrenchSpec(wrenchSwingKind,RunUpgWrenchLevel(),&spec);
        float push=(spec.knockback+BenchKnockExtra())*wrenchSwingScale;
        if(sanity<30)push*=Sys256BoonScale(END_BOON_DESP_COUNTER,.15f);
        float stun=wrenchSwingKind==WRENCH_ACT_HEAVY?2.5f:spec.stun;
        int hits=AirWrenchContact(spec.range,spec.halfArcCos,push,stun*BenchKnockStunMul()*wrenchSwingScale);
        if(hits){
            knockCountRun+=hits;wrenchHitFlashT=.22f;
            if(SkillOwned(SK_COUNTER_REPOSITION))retaliateT=fmaxf(retaliateT,1);
            PlaySfx(SFX_METAL_SCRAPE,.64f);AddShake(.16f,.12f);
        }
        return;
    }
    if (CanityRules256Active()) {
        if (wrenchSwingHit) return;
        wrenchSwingHit = 1;
        WrenchApplyHit256();
        return;
    }

    /* 2026-11-06：追光怪 +1 只，击退目标从 4 个扩到 5 个 */
    Monster* targets[5] = { Hunter0(), &lightBeast, Hunter1(), Hunter2(), &lightBeast2 };
    static const unsigned int tbits[5] = { 1u, 2u, 8u, 16u, 64u };
    for(int ti=0;ti<5;++ti) { Monster* target=targets[ti];
    if (target->active && !(wrenchHitMask&tbits[ti])) {
        float rng=RunUpgWrenchRange()+BenchKnockExtra();
        float dx = target->x - posX, dy = target->y - posY;
        float d2 = dx * dx + dy * dy;
        float reach = rng + 1.2f;
        if (d2 < reach * reach && WrenchReachable(posX,posY,target->x,target->y)) {
            float d = sqrtf(d2);
            float ux = (d > 0.01f) ? dx / d : dirX;
            float uy = (d > 0.01f) ? dy / d : dirY;
            float push = rng * power;
            float nx = target->x + ux * push;
            float ny = target->y + uy * push;
            for(int step=4;step>=1;step--) {
                nx=target->x+ux*push*step/4;
                ny=target->y+uy*push*step/4;
                if(!Blocked(nx,ny) && WrenchReachable(target->x,target->y,nx,ny)) {target->x=nx;target->y=ny;break;}
            }
            wrenchHitMask|=tbits[ti];
            {  wrenchHitFlashT = 0.22f; }
            target->stun=fmaxf(target->stun,RunUpgWrenchStun()*BenchKnockStunMul()+ProtocolWrenchStunBonus());
            ProgressionWrenchContact(target);
            SpawnParticles(target->x, target->y, 1);
            knockCountRun++;
            if (ti == 0 && (d <= .01f || ux*dirX + uy*dirY > .65f))
                TutorialRecordAction(TUTOR_WRENCH);
            if(SkillOwned(SK_COUNTER_REPOSITION) && retaliateT<1.0f)retaliateT=1.0f;
            if(BenchShock()) { SuspicionReset();target->stateTimer=0.0f;target->tx=target->x;target->ty=target->y; }
            target->state = 0;
            target->pathLen = 0;
            target->pathIdx = 0;
            target->repath = 0.0f;
            PlaySfx(SFX_POWER, 0.60f);
            AddShake(0.16f, 0.12f);
        }
    }

    }

    {
        if (SpiderActive() && !(wrenchHitMask & 32u)) {
            float sdx = SpiderX() - posX, sdy = SpiderY() - posY;
            float reach = RunUpgWrenchRange() + BenchKnockExtra() + 1.2f;
            if (sdx * sdx + sdy * sdy < reach * reach && WrenchReachable(posX,posY,SpiderX(),SpiderY())) {
                SpawnParticles(posX + sdx, posY + sdy, 1);
                SpiderDispel();
                wrenchHitMask |= 32u;
                knockCountRun++;
                AddShake(0.18f, 0.16f);
            }
        }
    }

    {
        if (CollectorActive() && !(wrenchHitMask&4u)) {
            float cdx = CollectorX() - posX, cdy = CollectorY() - posY;
            if (cdx * cdx + cdy * cdy < 4.0f && WrenchReachable(posX,posY,CollectorX(),CollectorY())) { CollectorHitByWrench(posX, posY);wrenchHitMask|=4u;knockCountRun++; }
        }
    }
}

/* ---- 开始一次挥击（只扣资源，不判定）---- */
void WrenchStartSwing(float charge) {
    if(AirP6External()&&air.phase&&!AirP6CombatInputAllowed())return;
    if(air.phase && !AirCombatActive() && !AirSealingLive())return;
    { 
      if (DailyForbidWrench()) {
          pickupMsg = g_lang == LANG_ZH ? "今天不能用扳手" : "TODAY: NO WRENCH";
          pickupMsgTimer = 1.6f;
          return;
      } }

    if (wrenchCd > 0.0f) {
        pickupMsg = Tr("WRENCH ON COOLDOWN", "扳手冷却中");
        pickupMsgTimer = 1.0f;
        return;
    }

    if (air.phase || CanityRules256Active()) {
        int lv = RunUpgWrenchLevel();
        WrenchActionSpec spec;
        wrenchPerfectTarget = WrenchPickPerfectTarget();
        if (wrenchPerfectTarget >= 0) {
            wrenchSwingKind = WRENCH_ACT_PERFECT;
            wrenchSwingScale = 1.0f;
            Tact256WrenchSpec(WRENCH_ACT_PERFECT, lv, &spec);
            wrenchCd = spec.cooldown; /* 5.0s shared cooldown, 0 stamina */

        } else {
            wrenchSwingKind = (charge >= 1.f) ? WRENCH_ACT_HEAVY : WRENCH_ACT_LIGHT;
            Tact256WrenchSpec(wrenchSwingKind, lv, &spec);
            if (stamina >= spec.staminaCost) {
                PlayerSpendStamina(spec.staminaCost);
                wrenchSwingScale = 1.0f;
            } else {
                /* 13.3: low stamina still grants weak defensive push & enters cooldown. */
                if (stamina > 0.0f) PlayerSpendStamina(stamina);
                wrenchSwingScale = 0.55f;
            }
            wrenchCd = fmaxf(5.0f, spec.cooldown * BenchWrenchCooldownMul() * RunWrenchCooldownMul());
            Tact256SetLastWrenchAction(wrenchSwingKind, 0.35f);
        }
        wrenchSwingT     = WRENCH_SWING_TIME * DiffWrenchWindowMul();
        wrenchSwingPower = (wrenchSwingKind == WRENCH_ACT_HEAVY) ? 1.0f : 0.75f;
        wrenchSwingHit   = 0;
        wrenchHitMask    = 0;
        PlaySfx(SFX_THROW, wrenchSwingKind == WRENCH_ACT_HEAVY ? 0.72f : 0.52f);
        AddShake(0.12f, wrenchSwingKind == WRENCH_ACT_HEAVY ? 0.10f : 0.06f);
        wrenchSwingFxT = WRENCH_SWING_TIME * 1.6f;
        /* Resolve a legal parry on release. The normal impact frame is guarded. */
        if(wrenchSwingKind==WRENCH_ACT_PERFECT)WrenchApplyHit(wrenchSwingPower);
        return;
    }

    float cdMax = RunUpgWrenchCooldown();
    wrenchCd = cdMax;

    wrenchSwingT     = WRENCH_SWING_TIME * DiffWrenchWindowMul();
    wrenchSwingPower = 0.70f + 0.30f * charge;
    wrenchSwingHit   = 0;
    wrenchHitMask = 0;
    PlaySfx(SFX_THROW, 0.55f);
    AddShake(0.12f, 0.07f);
    {  wrenchSwingFxT = WRENCH_SWING_TIME * 1.6f; }
}

void WrenchSwingStartForTest(float charge) {
    if (charge < 0.0f) charge = 0.0f;
    if (charge > 1.0f) charge = 1.0f;
    if (air.phase || CanityRules256Active()) {
        int lv = RunUpgWrenchLevel();
        WrenchActionSpec spec;
        wrenchPerfectTarget = WrenchPickPerfectTarget();
        if (wrenchPerfectTarget >= 0) {
            wrenchSwingKind = WRENCH_ACT_PERFECT;
            wrenchSwingScale = 1.0f;
            Tact256WrenchSpec(WRENCH_ACT_PERFECT, lv, &spec);
            Tact256SetLastWrenchAction(WRENCH_ACT_PERFECT, 0.55f);
        } else {
            wrenchSwingKind = (charge >= 1.f) ? WRENCH_ACT_HEAVY : WRENCH_ACT_LIGHT;
            Tact256WrenchSpec(wrenchSwingKind, lv, &spec);
            wrenchSwingScale = (stamina >= spec.staminaCost) ? 1.0f : 0.55f;
            Tact256SetLastWrenchAction(wrenchSwingKind, 0.35f);
        }
    }
    wrenchSwingT     = WRENCH_SWING_TIME * DiffWrenchWindowMul();
    wrenchSwingPower = 0.70f + 0.30f * charge;
    wrenchSwingHit   = 0;
    wrenchHitMask = 0;
    wrenchSwingFxT = WRENCH_SWING_TIME * 1.6f;
}

/* ---- 每帧推进挥击动画，在命中帧结算 ---- */
void WrenchTick(float dt) {
    if (wrenchSwingT <= 0.0f) return;

    wrenchSwingT -= dt;
    if (wrenchSwingT < 0.0f) wrenchSwingT = 0.0f;

    if (WrenchSwingFrame() >= WRENCH_HIT_FRAME) {
        WrenchApplyHit(wrenchSwingPower);
        if(wrenchSwingHit)return;
        wrenchSwingHit=1;
        { 
          MimicWrenchSweep(posX, posY, atan2f(dirY,dirX),
                           RunUpgWrenchRange()); }
    }
}

float wrenchCharge = 0.0f;    /* 0..1 */
float wrenchHitFlashT = 0.0f;
float wrenchSwingFxT  = 0.0f;
static int wrenchPrev = 0;
static int wrenchInit = 0;
static int wrenchArmed = 1;
static unsigned cancelThrowAt;
static int cancelThrowGate,cancelBlockedDown;
void WrenchCancelThrowP6(void){
    cancelThrowAt=PlatTicksMs();cancelThrowGate=1;cancelBlockedDown=1;WrenchConsumeCancelPress();
}

/* Called from actual physical down/up edges, not merely a later simulation
 * frame. This matters when a 240-ms press is not sampled until 260 ms. */
void WrenchCancelEdgeP6(int vk,int pressed){
    if(vk!=g_bindings[ACT_CANCEL_CHARGE] || !vk)return;
    if(!pressed){
        if(cancelBlockedDown || cancelThrowGate){wrenchPrev=0;wrenchArmed=1;wrenchCharge=0;}
        cancelBlockedDown=0;return;
    }
    if(currentState!=STATE_PLAYING || !PlatFocused())return;
    if(isCharging){WrenchCancelThrowP6();isCharging=0;mouseCharge=0;HintCancelAction();return;}
    if(cancelThrowGate && (unsigned)(PlatTicksMs()-cancelThrowAt)<250u){
        cancelBlockedDown=1;WrenchConsumeCancelPress();
    }
}
void WrenchConsumeCancelPress(void) {
    wrenchPrev=1;
    wrenchArmed=0;
    wrenchCharge=0;
}

void WrenchFenceSpace(void){
    /* Preserve paid cooldown, never transfer an unfinished impact. */
    WrenchConsumeCancelPress();
    wrenchSwingT=wrenchHitFlashT=wrenchSwingFxT=0;
    wrenchSwingHit=1;wrenchPerfectTarget=-1;
    wrenchInit=0;
}

void WrenchKnockUpdate(float dt) {
    int down = ActionIsDown(ACT_CANCEL_CHARGE);
    if(cancelBlockedDown && !down)cancelBlockedDown=0;
    if(cancelBlockedDown && down){wrenchCharge=0;wrenchPrev=1;wrenchArmed=0;return;}
    if(cancelThrowGate){
        if((unsigned)(PlatTicksMs()-cancelThrowAt)<250u){wrenchPrev=down;wrenchArmed=!down;wrenchCharge=0;return;}
        cancelThrowGate=0;
        /* A press which began inside the fence remains spent until release. */
        if(wrenchPrev && down){wrenchArmed=0;wrenchCharge=0;}
    }

    if (!air.phase && (lockActive || isCharging || Tact256EnvActive())) {
        WrenchConsumeCancelPress();
        wrenchPrev=down;
        wrenchInit=1;
        return;
    }
    if (resetInputState || !wrenchInit) {
        int fresh=LoopStoryFreshPress(ACT_CANCEL_CHARGE);
        wrenchPrev=down && !fresh;
        wrenchCharge=0.0f;
        wrenchArmed=fresh || !down;
        wrenchInit=1;
        if(!fresh)return;
    }

    if (!down) wrenchArmed = 1;

    if (down && !wrenchPrev) {
        wrenchCharge = wrenchArmed ? (dt / (0.45f*Sys256BoonScale(END_BOON_MECH_WRIST,-.15f))) : 0.0f;
        if (wrenchCharge > 1.0f) wrenchCharge = 1.0f;
    } else if (down) {
        if (wrenchArmed) {
            float previousCharge=wrenchCharge;
            wrenchCharge += dt / (0.45f*Sys256BoonScale(END_BOON_MECH_WRIST,-.15f));
            if(previousCharge<1.f && wrenchCharge>=1.f)PlaySfx(SFX_METAL_SCRAPE,.12f);
            if (wrenchCharge > 1.0f) wrenchCharge = 1.0f;
        }
    } else if (!down && wrenchPrev) {
        if (wrenchArmed && wrenchCharge > 0.0f) {
            WrenchStartSwing(fmaxf(WRENCH_CHARGE_DEADZONE,wrenchCharge));
        }
        wrenchCharge = 0.0f;
    }

    wrenchPrev = down;
}
