#include "coop/coop_special.h"
#include "cart260.h"
#include "vertical258.h"
#include "airlock.h"
#include "map_rooms.h"
#include "item_effects.h"
#include "system_256.h"
#include "daily_candidate.h"
#include "world_api.h"
#include "monster_evolution.h"
#include "threat_tier.h"
#include "tactical_tools.h"
/*
 * Canity — 缚丝蛛实现（v2.4.1 第 5~6 轮）
 * 头部注释见 include/spider.h。
 */
#include "difficulty.h"
#include "common.h"
#include "lang.h"
#include "present_api.h"
#include "skills.h"
#include "entity.h"
#include "ai_steering.h"
#include "bestiary.h"
#include "monster_rules.h"
#include "spider.h"
#include "control_effect.h"
#include "audio.h"
#include "config_256.h"
#include "predatory_256.h"
#include "tactical_256.h"

/* 2026-11-06（分区 S3）：PlaySfx 的原型本来就在 audio.h 里，
   这里不许再声明一遍 —— 跨分区只认头文件的公开符号。 */
#include "audio.h"

typedef struct {
    int   active;
    int   state;
    float x, y;
    float aimT;       /* 前摇剩余 */
    float aimStart;   /* Total wind-up for this attack; presentation only. */
    float releaseT, releaseLift;
    float cdT;        /* 冷却剩余 */
    float wanderT;
    float tx, ty;     /* 漫游目标 */
} Spider;

/* 2026-11-06：被扳手砸掉后的不刷新冷却 */
static float s_respawnCd = 0.0f;

static Spider s_spider;

/* 外部依赖（都在别处实现） */
extern int   worldMap[MAP_HEIGHT][MAP_WIDTH];
extern float posX, posY;
extern int   hiddenIn;

void SpiderBeginFloor(void) {
    memset(&s_spider, 0, sizeof(s_spider));
    s_spider.state = SPIDER_IDLE;
}

void SpiderReset(void) {
    SpiderBeginFloor();
    s_respawnCd = 0.0f;
}

/* ==================================================================
 * 2026-11-06（用户要求）：**扳手砸中 → 蜘蛛消失，30 秒不刷新**
 * ------------------------------------------------------------------
 * 用户原话：「也要出一个克制蜘蛛的方法，就是用那个扳手砸中蜘蛛的话，
 *           蜘蛛会消失，然后 30 秒之内都不会刷新在场上」。
 * ================================================================== */
void SpiderDispel(void) {
    for (int i = 0; i < 2; i++) {
        evolution.zones[i].ttl = 0;
    }
    EvolutionRelease(EVO_SPIDER);
    if (!s_spider.active) return;
    Sys256DossierEscapeActor(EVO_SPIDER);
    BestiaryMarkEscaped(BST_ID_SPIDER);
    s_spider.active = 0;
    s_respawnCd = SPIDER_RESPAWN_COOLDOWN;
    PlaySfx(SFX_GLASS, 0.8f);
    {



        (void)0; /* Enemy encounter narration removed. */
        (void)0; /* No encounter-toast timer. */
    }
}

/* Live spider state and respawn timer, not constant placeholder implementations. */
float SpiderRespawnCd(void) { return s_respawnCd; }

int SpiderCoopSeedPose(float*x,float*y){if(!s_spider.active)return 0;*x=s_spider.x;*y=s_spider.y;return 1;}
int SpiderActive(void) {const CoopSpecialActor*a=CoopSpecialView(1);if(a)return a->active; return s_spider.active; }
int SpiderState(void)  {const CoopSpecialActor*a=CoopSpecialView(1);if(a)return a->phase==1?SPIDER_AIM:a->phase==3?SPIDER_COOLDOWN:SPIDER_PATROL; return s_spider.state; }
float SpiderX(void)    {const CoopSpecialActor*a=CoopSpecialView(1);if(a)return a->x; return s_spider.x; }
float SpiderY(void)    {const CoopSpecialActor*a=CoopSpecialView(1);if(a)return a->y; return s_spider.y; }

float SpiderForelegLift(void) {const CoopSpecialActor*a=CoopSpecialView(1);if(a)return a->active&&a->phase==1?fmaxf(0,1-a->timer/SPIDER_AIM_TIME):0;
    if (!s_spider.active) return 0;
    if (s_spider.state == SPIDER_COOLDOWN)
        return s_spider.releaseLift*fminf(1,s_spider.releaseT/.16f);
    if (s_spider.state != SPIDER_AIM && s_spider.state != SPIDER_FIRE) return 0;
    if (s_spider.state == SPIDER_FIRE) return 1;
    float t = 1 - s_spider.aimT / fmaxf(.01f,s_spider.aimStart);
    t=fminf(1,fmaxf(0,t/.42f));
    return t*t*(3-2*t); /* raise in first 42%, then hold a readable silhouette */
}
int SpiderAimHeading(float *outRadians) {
    const CoopSpecialActor*c=CoopSpecialView(1);if(c){if(!outRadians||!c->active||c->phase!=1)return 0;*outRadians=c->heading;return 1;}
    if (!outRadians || !s_spider.active ||
        (s_spider.state != SPIDER_AIM && s_spider.state != SPIDER_FIRE)) return 0;
    const EvoActor *a=&evolution.actors[EVO_SPIDER];
    float dx=a->aimX-s_spider.x,dy=a->aimY-s_spider.y;
    if(dx*dx+dy*dy<.0001f)return 0;
    *outRadians=atan2f(dy,dx);
    return 1;
}

/* 找一个离玩家不太近、可站立的格子 */
static int SpawnCell(float* ox, float* oy) {
    for (int tries = 0; tries < 200; tries++) {
        int x = 2 + DailyCandidateSimRandom() % (MAP_WIDTH - 4);
        int y = 2 + DailyCandidateSimRandom() % (MAP_HEIGHT - 4);
        if (AirP6SpawnReserved(x+.5f,y+.5f) || worldMap[y][x] || (CanityMapGenUsesAlcoves(g_c256.mapGenVersion)&&Blocked(x+.5f,y+.5f))) continue;
        float d2 = Dist2((float)x + 0.5f, (float)y + 0.5f, posX, posY);
        /* 距离 > 6 格才算"潜伏点"，避免一进门就贴脸 */
        if (d2 < 36.0f) continue;
        *ox = (float)x + 0.5f;
        *oy = (float)y + 0.5f;
        return 1;
    }
    return 0;
}

int SpiderTrySpawn(int level) {
    if (s_respawnCd > 0.0f) return 0;      /* 刚被砸掉，本层不再刷新 */
    if(!MonsterEligible(SPAWN_SPIDER,level))return 0;
    {
        int chance = MonsterFloorChance(SPAWN_SPIDER,level);
        if((Sys256DailyActive(DAILY_TPL_SPIDER_WEEK) || Sys256EndlessHasAnomaly(END_ANOM_SPIDER_NEST)))chance+=30;
        if (chance > SPIDER_APPEAR_CAP) chance = SPIDER_APPEAR_CAP;
        int roll=DailyCandidateSimRandom()%100;
        /* Keep the encounter roll independent of how much RNG an anomaly
           consumed to place supplies. Preserve the legacy draw above. */
        if(air.enabled && isEndlessRun){
            unsigned h=(unsigned)roomSeedUsed ^ (unsigned)level*2654435761u;
            h^=h>>16;h*=0x7feb352du;h^=h>>15;
            roll=(int)(h%100u);
        }
        if(roll>=chance)return 0;
    }
    float x, y;
    if (!SpawnCell(&x, &y)) return 0;
    memset(&s_spider, 0, sizeof(s_spider));
    s_spider.active = 1;
    s_spider.state  = SPIDER_PATROL;
    s_spider.x = x; s_spider.y = y;
    s_spider.tx = x; s_spider.ty = y;
    if(!CanityRules256Active()){BestiaryMarkSeen(BST_ID_SPIDER);BestiaryNoteFloor(BST_ID_SPIDER,level);}
    return 1;
}

static void PickWander(void) {
    int cx = (int)s_spider.x, cy = (int)s_spider.y;
    for (int t = 0; t < 24; t++) {
        int nx = cx + (DailyCandidateSimRandom() % 9) - 4;
        int ny = cy + (DailyCandidateSimRandom() % 9) - 4;
        if (nx < 1 || ny < 1 || nx >= MAP_WIDTH - 1 || ny >= MAP_HEIGHT - 1) continue;
        if (worldMap[ny][nx]) continue;
        if(CanityMapGenUsesAlcoves(g_c256.mapGenVersion)&&!AiLaneClear(s_spider.x,s_spider.y,nx+.5f,ny+.5f))continue;
        s_spider.tx = (float)nx + 0.5f;
        s_spider.ty = (float)ny + 0.5f;
        return;
    }
    s_spider.tx = s_spider.x;
    s_spider.ty = s_spider.y;
}

static void MoveToward(float dt, float tx, float ty, float speed) {
    float dx = tx - s_spider.x, dy = ty - s_spider.y;
    float d = sqrtf(dx * dx + dy * dy);
    if (d < 0.05f) return;
    float step = speed * dt;
    if (step > d) step = d;
    float nx = s_spider.x + dx / d * step;
    float ny = s_spider.y + dy / d * step;
    /* 简单避墙：目标格是墙就不走 */
    int cx = (int)nx, cy = (int)ny;
    if (cx >= 0 && cy >= 0 && cx < MAP_WIDTH && cy < MAP_HEIGHT && !worldMap[cy][cx] &&
        (!CanityMapGenUsesAlcoves(g_c256.mapGenVersion) || AiMoveAllowed(s_spider.x,s_spider.y,nx,ny))) {
        s_spider.x = nx;
        s_spider.y = ny;
    }
}

/* 2026-11-06 仅测试用：把蜘蛛放到指定位置并激活。
   生成是 30% 概率的，测试需要确定性。 */
void SpiderDebugPlace(float x, float y) {
    memset(&s_spider, 0, sizeof(s_spider));
    s_spider.active = 1;
    s_spider.state  = SPIDER_PATROL;
    s_spider.x = x; s_spider.y = y;
    s_spider.tx = x; s_spider.ty = y;
    s_spider.wanderT = 999.0f;   /* 不让它自己乱走 */
}

/* ==================================================================
 * 2026-11-06（用户要求）：**F3 召唤一只缚丝蛛**
 * ------------------------------------------------------------------
 * 用户原话：「把 F3 键改成召唤那个吐丝怪物」。
 * 跳脸怪已经删除，这个调试键改成召唤蜘蛛，放在玩家前方 3~5 格。
 * ================================================================ */
int SpiderSpawnNearPlayer(void) {
    for (int tries = 0; tries < 200; tries++) {
        float d = 3.0f + (float)(DailyCandidateSimRandom() % 3);
        float ang = (float)(DailyCandidateSimRandom() % 63) * 0.1f;
        float cx = posX + cosf(ang) * d;
        float cy = posY + sinf(ang) * d;
        int mx = (int)cx, my = (int)cy;
        if (mx < 1 || my < 1 || mx >= MAP_WIDTH - 1 || my >= MAP_HEIGHT - 1) continue;
        if (worldMap[my][mx]) continue;
        SpiderDebugPlace(cx, cy);
        return 1;
    }
    /* 找不到就放在玩家脚下（至少能召唤出来，方便调试） */
    SpiderDebugPlace(posX + 0.6f, posY);
    return 1;
}

static int SpiderVisualLOS(float x,float y,float a,float b) {
    return VerticalContact(x,y,a,b) && AiVisualLOS(x,y,a,b) && (!CanityRules256Active() || !SegmentInSmoke(x,y,a,b));
}
void SpiderTick(float dt) {
    if(EnvCart260Frozen(5)){
        /* Cooldown overlaps the impact stun, not another 3.5s after it. */
        s_spider.cdT=fmaxf(0,s_spider.cdT-dt);s_spider.releaseT=fmaxf(0,s_spider.releaseT-dt);return;
    }
    if (s_respawnCd > 0.0f) {
        s_respawnCd -= dt;
        if (s_respawnCd < 0.0f) s_respawnCd = 0.0f;
    }
    if (!s_spider.active) return;
    /* 藏起来的时候蜘蛛也"看不见"玩家 —— 和听声鬼一致 */
    int playerHidden = (hiddenIn >= 0);

    /* 7.4 III-tier Ceiling Ambush & IV-tier Brood Nest (2.56 RC2). */
    if (CanityRules256Active()) {
        /* IV-tier Brood Nest: 1 nest (3.5-cell radius, up to 4 webs, 35s, 45s rebuild cd). */
        if (MonsterTierAtLeast(3)) {
            PredSpiderNest* nest = Pred256SpiderNestState();
            if (!nest->active && nest->cooldown <= 0.0f && s_spider.state == SPIDER_PATROL &&
                Pred256CellSafeForHazard(s_spider.x, s_spider.y) &&
                EvolutionPermit(EVO_SPIDER, s_spider.x, s_spider.y, 1.5f)) {
                nest->active = 1;
                nest->x = s_spider.x;
                nest->y = s_spider.y;
                nest->ttl = 35.0f;
                static const float ox[4] = { 1.2f, -1.2f, 0.0f, 0.0f };
                static const float oy[4] = { 0.0f, 0.0f, 1.2f, -1.2f };
                for (int k = 0; k < 4; k++)
                    Pred256PlaceWebPatch(nest->x + ox[k], nest->y + oy[k], 0.85f, 35.0f, 1);
                evolution.actors[EVO_SPIDER].cooldown = 12.0f;
                Pred256SetAction(EVO_SPIDER, PRED_ACT_TIER4_SPECIAL, 1.2f);
                EvolutionRelease(EVO_SPIDER);
            }
            float alertX = 0.f, alertY = 0.f;
            if (s_spider.state == SPIDER_PATROL && Pred256SpiderTakeNestAlert(&alertX, &alertY)) {
                s_spider.tx = alertX;
                s_spider.ty = alertY;
                s_spider.wanderT = 4.0f;
                Pred256SetAction(EVO_SPIDER, PRED_ACT_ALERT, 1.0f);
            }
        }
        /* III-tier Ceiling Ambush: 2-cell trigger, 1.2s windup, 1.1-cell landing, 25s cd; dodge exposes spider. */
        if (MonsterTierAtLeast(2)) {
            PredSpiderCeiling* ceil = Pred256SpiderCeilingState();
            if (ceil->phase == 1) {
                ceil->timer -= dt;
                evolution.actors[EVO_SPIDER].signal = fmaxf(0.2f, ceil->timer);
                if (ceil->timer <= 0.0f) {
                    int hit = !playerHidden && !PlayerInsidePoweredExitSafety() &&
                              Pred256CanForceMove() &&
                              Dist2(posX, posY, ceil->targetX, ceil->targetY) <= 1.21f &&
                              VerticalContact(ceil->targetX,ceil->targetY,posX,posY) &&
                              SpiderVisualLOS(ceil->x,ceil->y,posX,posY);
                    if(!hit && !playerHidden && Dist2(posX,posY,ceil->targetX,ceil->targetY)<=1.21f &&
                       VerticalContact(posX,posY,ceil->x,ceil->y) && VerticalContact(posX,posY,ceil->targetX,ceil->targetY) &&
                       AiVisualLOS(ceil->x,ceil->y,posX,posY) &&
                       SegmentInSmoke(ceil->x,ceil->y,posX,posY))
                        Sys256DossierCounterActor(EVO_SPIDER,BST_COUNTER_SMOKE);
                    /* A shutter may close during the windup. Resolve on the
                       current side instead of teleporting the lunging actor. */
                    if(!CanityMapGenUsesAlcoves(g_c256.mapGenVersion)||AiMoveAllowed(s_spider.x,s_spider.y,ceil->targetX,ceil->targetY)){
                        s_spider.x=ceil->targetX;s_spider.y=ceil->targetY;
                    }else hit=0;
                    ceil->phase = 2;
                    ceil->timer = 1.8f; /* Landed & exposed window for wrench / escape */
                    ceil->cooldown = 25.0f;
                    Pred256ReleaseSpecial(EVO_SPIDER);
                    if (hit) {
                        float webWin = SPIDER_WEB_WINDOW * DiffWebHoldMul();
                        float perPress = SPIDER_WEB_REDUCE * (SkillCounterFreeOwned() ? 1.5f : 1.0f);
                        if (ControlBeginTimed(CTRL_SPIDER_WEB, webWin, perPress, SPIDER_WEB_MIN)) {
                            CatchCountBumpRun();
                            Sys256DossierCaughtActor(EVO_SPIDER); BestiaryMarkCaught(BST_ID_SPIDER);
                            PlaySfx(SFX_GLUE, 0.9f);
                        }
                        Pred256SetAction(EVO_SPIDER, PRED_ACT_ATTACK, 0.8f);
                    } else {
                        Pred256SetAction(EVO_SPIDER, PRED_ACT_WHIFF, 1.8f);
                        PlaySfx(SFX_STEP, 0.7f);
                    }
                }
                return;
            }
            if (ceil->phase == 2) {
                ceil->timer -= dt;
                if (ceil->timer <= 0.0f) { ceil->phase = 0; ceil->active = 0; }
                return;
            }
            if (!playerHidden && s_spider.state == SPIDER_PATROL && ceil->cooldown <= 0.0f &&
                Dist2(s_spider.x, s_spider.y, posX, posY) <= 4.0f &&
                SpiderVisualLOS(s_spider.x, s_spider.y, posX, posY) &&
                Pred256CanForceMove() &&
                Pred256AcquireSpecial(EVO_SPIDER, PRED_SPEC_LUNGE | PRED_SPEC_FORCE_MOVE, 1.4f)) {
                ceil->active = 1;
                ceil->phase = 1;
                ceil->x = s_spider.x;
                ceil->y = s_spider.y;
                ceil->targetX = posX;
                ceil->targetY = posY;
                ceil->timer = 1.2f;
                evolution.actors[EVO_SPIDER].signal = 1.2f;
                Pred256SetAction(EVO_SPIDER, PRED_ACT_WINDUP, 1.2f);
                AudioPlayWorld(SFX_SCAV_STEP, s_spider.x, s_spider.y, 0.55f, 10.0f, 2);
                return;
            }
        }
        /* II-tier Weaver: periodic ground webs (max 2, 20s, 12s cd, -35% slow 2.5s). */
        if (MonsterTierAtLeast(1) && s_spider.state == SPIDER_PATROL &&
            evolution.actors[EVO_SPIDER].cooldown <= 0.0f &&
            Pred256PlaceWebPatch(s_spider.x, s_spider.y, 0.75f, (Sys256DailyActive(DAILY_TPL_SPIDER_WEEK) || Sys256EndlessHasAnomaly(END_ANOM_SPIDER_NEST))?30.f:20.0f, 0)) {
            evolution.actors[EVO_SPIDER].cooldown = 12.0f;
        }
    }

    switch (s_spider.state) {
    case SPIDER_PATROL:
        s_spider.wanderT -= dt;
        if (s_spider.wanderT <= 0.0f) {
            s_spider.wanderT = 2.5f;
            PickWander();
        }
        MoveToward(dt, s_spider.tx, s_spider.ty,
                   SPIDER_MOVE_SPEED * Pred256TierSpeedMul(CurrentRunThreatTier()) *
                   Tact256GlueSpeedMulFor(2, s_spider.x, s_spider.y));
        if (CanityRules256Active()) Pred256SetAction(EVO_SPIDER, PRED_ACT_PATROL, 1.0f);

        /* 发现玩家：距离够近 + 有视线 + 不在藏身（2.56：守门人扫描强制静止期间禁止发网冲突） */
        if (!playerHidden && (!CanityRules256Active() || Pred256CanForceMove())) {
            float d2 = Dist2(s_spider.x, s_spider.y, posX, posY);
            if (d2 <= SPIDER_RANGE * SPIDER_RANGE * MonsterThreatScale(SPAWN_SPIDER)*MonsterThreatScale(SPAWN_SPIDER) &&
                SpiderVisualLOS(s_spider.x, s_spider.y, posX, posY)) {
                s_spider.state = SPIDER_AIM;
                s_spider.aimT  = SPIDER_AIM_TIME;
                EvoActor* a=&evolution.actors[EVO_SPIDER];a->count++;a->phase=0;a->aimX=posX;a->aimY=posY;
                if(!CanityRules256Active() && MonsterTierAtLeast(3) && a->count%3==0 && !Blocked(posX-1,posY) && !Blocked(posX+1,posY) && !Blocked(posX,posY-1) && !Blocked(posX,posY+1) && EvolutionPermit(EVO_SPIDER,s_spider.x,s_spider.y,3.8f)){a->phase=1;s_spider.aimT=1;a->signal=1;}

                s_spider.aimT *= DiffQteWindowMul(); /* pre-shot reaction window only */
                s_spider.aimStart=s_spider.aimT;
                if (CanityRules256Active()) Pred256SetAction(EVO_SPIDER, PRED_ACT_WINDUP, s_spider.aimT);
                PlaySfx(SFX_SCREAM, 0.45f);   /* 前摇听得见 */
            }
        }
        break;

    case SPIDER_AIM:
        /* 前摇期间站定抬起前肢；玩家跑出射程或断视线就放弃 */
        s_spider.aimT -= dt;
        {
            float d2 = Dist2(s_spider.x, s_spider.y, posX, posY);
            if (playerHidden || d2 > SPIDER_RANGE * SPIDER_RANGE * MonsterThreatScale(SPAWN_SPIDER)*MonsterThreatScale(SPAWN_SPIDER) ||
                !SpiderVisualLOS(s_spider.x, s_spider.y, posX, posY)) {
                if(CanityRules256Active() && !playerHidden &&
                   d2<=SPIDER_RANGE*SPIDER_RANGE*MonsterThreatScale(SPAWN_SPIDER)*MonsterThreatScale(SPAWN_SPIDER) &&
                   AiVisualLOS(s_spider.x,s_spider.y,posX,posY) &&
                   SegmentInSmoke(s_spider.x,s_spider.y,posX,posY))
                    Sys256DossierCounterActor(EVO_SPIDER,BST_COUNTER_SMOKE);
                EvoActor* a=&evolution.actors[EVO_SPIDER];
                EvolutionRelease(EVO_SPIDER);a->phase=0;
                s_spider.releaseLift=SpiderForelegLift();s_spider.releaseT=.16f;
                s_spider.state = SPIDER_COOLDOWN;
                s_spider.cdT   = SPIDER_COOLDOWN_TIME * 0.5f;
                if(CanityRules256Active())Pred256SetAction(EVO_SPIDER,PRED_ACT_WHIFF,.5f);
                break;
            }
        }
        if (s_spider.aimT <= 0.0f) s_spider.state = SPIDER_FIRE;
        break;

    case SPIDER_FIRE: {
        /* 命中判定：仍在射程与视线内才算命中 */
        float d2 = Dist2(s_spider.x, s_spider.y, posX, posY);
        int hit = (!playerHidden) &&
                  (d2 <= SPIDER_RANGE * SPIDER_RANGE * MonsterThreatScale(SPAWN_SPIDER)*MonsterThreatScale(SPAWN_SPIDER)) &&
                  SpiderVisualLOS(s_spider.x, s_spider.y, posX, posY);
        EvoActor* a=&evolution.actors[EVO_SPIDER];
        int dualAnchor = a->phase == 1;
        if (dualAnchor) {
            a->phase = 0;
            EvolutionRelease(EVO_SPIDER);
        }
        if (hit) {
            /* 交给控制层。被拒（抱脸虫正在生效 / 免疫中）就直接进冷却，
               **绝不**再排队等下一次。 */
            /* Post-hit hold is shorter on Easy. BREAK FREE only improves each tap. */
            float webWin = SPIDER_WEB_WINDOW * DiffWebHoldMul();
            float perPress = SPIDER_WEB_REDUCE * (SkillCounterFreeOwned() ? 1.5f : 1.0f);
            /* The powered exit gives the player a chance to reach its prompt
               without a new immobilizing catch from an ordinary monster. */
            if (!PlayerInsidePoweredExitSafety() &&
                ControlBeginTimed(CTRL_SPIDER_WEB, webWin, perPress, SPIDER_WEB_MIN)) {
                CatchCountBumpRun();
                Sys256DossierCaughtActor(EVO_SPIDER); BestiaryMarkCaught(BST_ID_SPIDER);
                PlaySfx(SFX_GLUE, 0.9f);
                /* 2026-11-06（用户要求）：命中时屏幕上给明确提示 */



                (void)0; /* Enemy encounter narration removed. */
                (void)0; /* No encounter-toast timer. */
            }
        }
        else if (HasLOS(s_spider.x,s_spider.y,a->aimX,a->aimY) && !CanityRules256Active())
            EvolutionWebMiss(a->aimX,a->aimY,dualAnchor);
        /* Modern ground webs are owned by the single Pred256 2+4 patch
           budget above, not a second hidden legacy patch pool. */
        if(!hit && CanityRules256Active() && !playerHidden &&
           AiVisualLOS(s_spider.x,s_spider.y,posX,posY) && SegmentInSmoke(s_spider.x,s_spider.y,posX,posY))
            Sys256DossierCounterActor(EVO_SPIDER,BST_COUNTER_SMOKE);
        if(CanityRules256Active())Pred256SetAction(EVO_SPIDER,hit?PRED_ACT_ATTACK:PRED_ACT_WHIFF,.5f);
        s_spider.releaseLift=1;s_spider.releaseT=.16f;
        s_spider.state = SPIDER_COOLDOWN;
        s_spider.cdT   = MonsterTierAtLeast(2)?7.5f:SPIDER_COOLDOWN_TIME;
        break;
    }

    case SPIDER_COOLDOWN:
        s_spider.releaseT=fmaxf(0,s_spider.releaseT-dt);
        s_spider.cdT -= dt;
        if (s_spider.cdT <= 0.0f) s_spider.state = SPIDER_PATROL;
        break;

    default:
        s_spider.state = SPIDER_PATROL;
        break;
    }

    /* ==================================================================
     * 零伤害硬约束
     * ------------------------------------------------------------------
     * 这里**刻意**没有任何 sanity / tookDamage / hp 写入。
     * 测试用"束缚全程 sanity 差值 = 0"钉住它 —— 以后谁给蜘蛛加伤害，
     * 那条断言会立刻红。
     * ================================================================== */
}

void SpiderCart260(float x,float y,float duration){
    if(!s_spider.active)return;
    s_spider.x=x;s_spider.y=y;
    if(duration>0){s_spider.state=SPIDER_COOLDOWN;s_spider.aimT=0;
        s_spider.cdT=fmaxf(s_spider.cdT,duration);Pred256SetAction(EVO_SPIDER,PRED_ACT_STAGGER,duration); }
}

/* A collapsed floor is a proposal until its map and actor anchors pass. */
void CollapseSpiderState(int restore){
    static struct {Spider s_spider;float s_respawnCd;} snap;
    if(!restore){snap.s_spider=s_spider;snap.s_respawnCd=s_respawnCd;return;}
    s_spider=snap.s_spider;s_respawnCd=snap.s_respawnCd;
}

extern int CollapseCandidatePosition(float *x,float *y);
int CollapseSpiderRelocate(void){
    if(!s_spider.active)return 1;
    if(!CollapseCandidatePosition(&s_spider.x,&s_spider.y))return 0;
    if(Blocked(s_spider.tx,s_spider.ty)){s_spider.tx=s_spider.x;s_spider.ty=s_spider.y;s_spider.wanderT=0;}
    return 1;
}

#ifdef _WIN32
#include "network/net_room_image.h"
/* Mutable room-owned simulation state; do not include OS handles or profiles. */
void RoomFields_spider(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(s_respawnCd); FIELD(s_spider);
#undef FIELD
}
#endif
