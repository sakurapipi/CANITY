#include "airlock.h"
#include "cart260.h"
#include "vertical258.h"
#include "system_256.h"
#include "daily_candidate.h"
#include "event_runtime.h"
#include "progression.h"
#include "monster_evolution.h"
#include "threat_tier.h"
#include "tactical_tools.h"
/*
 * Canity — THE COLLECTOR 拾荒者（v2.4.64 重写）
 *
 * 修之前实测的四个问题
 * ────────────────────
 *  ① **走路会「闪一下」**
 *     每帧都重建 BFS 距离场（玩家换格就重建），而梯度移动只在
 *     格心之间跳 —— 于是它的位置在两个格心之间来回抖。
 *     现在：距离场每 0.35 秒才重建一次，移动用连续速度 + 沿墙滑。
 *
 *  ② **瓶子砸中没反应**
 *     命中判定 1.2 格太紧（瓶子有抛物线，落点常差半格）。
 *     现在放宽到 2.0 格，并且加了硬直 + 后退反馈。
 *
 *  ③ **背包颜色不表达状态**
 *     原来只靠一点点色调差。现在明确：
 *       身上没钱 → **白色**（干净的布袋）
 *       身上有钱 → **金色**（装满赃款）
 *
 *  ④ **可能卡死不消失**
 *     45 秒上限只在「没钱」时生效（有钱时它在跑）。
 */
#include "state.h"
#include "economy.h"
#include "common.h"
#include "station_combat_p6.h"
#include "ai_steering.h"
#include "ai_common.h"
#include "domain/rooms/barrier_view.h"
#include "monster_rules.h"
#include "bestiary.h"
#include "run_stats.h"
#include "wallet.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "entity.h"
#include "audio.h"
#include "lang.h"
#include "config_256.h"
#include "system_256.h"
#include "predatory_256.h"
#include "tactical_256.h"

#define COLLECTOR_SPEED        1.70f   /* v2.4.67 追你时的速度（慢于玩家走速 2.0，走得掉） */
#define COLLECTOR_FLEE_SPEED   2.30f   /* v2.4.67 **得手后逃跑速度** ——
                                          玩家走 2.0 / 跑 2.4，所以 2.3 是
                                          「比你走路快、比你冲刺慢一点点」：
                                          必须真的跑起来才追得上。 */
/* Three encounters per run: 20%, 30%, 40% of currently carried gold. */
#define COLLECTOR_STEAL_BASE 20
#define COLLECTOR_STEAL_MAX 40
#define COLLECTOR_FLEE_TIME    10.0f
#define COLLECTOR_HITS_TO_DROP 2
#define COLLECTOR_HIT_WINDOW   6.0f
#define COLLECTOR_TOUCH        0.75f
#define COLLECTOR_BOTTLE_R     2.00f
#define COLLECTOR_BFS_EVERY    0.35f
#define COLLECTOR_LIFE_MAX     45.0f

typedef struct {
    int   active;
    float x, y;
    int   bounty;
    int   hits;
    float hitTimer;
    float fleeTimer;
    float lifeT;
    float bfsT;
    float stunT;
} Collector;

Collector collector;
static float cadence;
static int runEncounters=0,stealsThisRun=0,attemptedFloor=0,lastRecoveredEncounter=0;
void CollectorResetRun(void) {
    runEncounters=stealsThisRun=attemptedFloor=lastRecoveredEncounter=bountyRecovered=0;
    CollectorReset();
}
int CollectorRecoveredEncounter(void) { return lastRecoveredEncounter; }
void CollectorRestoreRecoveredEncounter(int encounter) {
    lastRecoveredEncounter=encounter>=0 && encounter<=runEncounters?encounter:0;
}
void CollectorRecordBountyPickup(void) {
    if(runEncounters<=lastRecoveredEncounter)return;
    lastRecoveredEncounter=runEncounters;
    if(bountyRecovered<3)bountyRecovered++;
}
void CollectorSaveRun(int out[3]){out[0]=runEncounters;out[1]=stealsThisRun;out[2]=attemptedFloor;}
void CollectorLoadRun(const int data[3]){
    runEncounters=data[0]<0?0:data[0]>3?3:data[0];
    stealsThisRun=data[1]<0?0:data[1]>3?3:data[1];
    attemptedFloor=data[2]<0?0:data[2];
    lastRecoveredEncounter=0;
    /* In-flight entities are not serialized: consumed appearances stay consumed. */
    CollectorReset();
}


/* Live state queries; only SpeedNow below is an intentional tuning constant. */
void CollectorSetRemotePose(int visible, float x, float y) {
    collector.active = visible != 0;
    collector.x = x;
    collector.y = y;
}

int   CollectorActive(void)   { return collector.active; }
float CollectorX(void)        { return collector.x; }
float CollectorY(void)        { return collector.y; }
int   CollectorBounty(void)   { return collector.bounty; }

/* v6：图鉴读这里，保证"改速度 → 图鉴自动变" */
float CollectorSpeedNow(void) {
    float base = COLLECTOR_SPEED * MonsterThreatScale(SPAWN_COLLECTOR) *
                 Pred256TierSpeedMul(CurrentRunThreatTier()) *
                 Tact256GlueSpeedMulFor(3, collector.x, collector.y);
    return fminf(MonsterMovementCap(), base);
}

static float CollectorFleeSpeed(void) {
    float base=MonsterTierAtLeast(2)?2.34f:COLLECTOR_FLEE_SPEED;
    return base*(EventBloodMoon()?1.08f:1)*Tact256GlueSpeedMulFor(3, collector.x, collector.y);
}
int   CollectorHasMoney(void) { return collector.bounty > 0; }

static short colB[MAP_HEIGHT][MAP_WIDTH];

static void colBfsBuild(void) {
    for (int y = 0; y < MAP_HEIGHT; y++)
        for (int x = 0; x < MAP_WIDTH; x++)
            colB[y][x] = -1;

    int sx = (int)posX, sy = (int)posY;
    if (sx < 0 || sx >= MAP_WIDTH || sy < 0 || sy >= MAP_HEIGHT) return;
    if(!AiAnchorCell(posX,posY,&sx,&sy))return;

    static int qx[MAP_WIDTH * MAP_HEIGHT];
    static int qy[MAP_WIDTH * MAP_HEIGHT];
    int head = 0, tail = 0;
    RoomBarrierShape barriers[ENV_WORLD_OBJ_MAX+1];
    int barrierCount=RoomBarriersForNavigation(barriers);

    colB[sy][sx] = 0;
    qx[tail] = sx; qy[tail] = sy; tail++;

    static const int dxs[4] = { 1, -1, 0, 0 };
    static const int dys[4] = { 0, 0, 1, -1 };

    while (head < tail) {
        int cx = qx[head], cy = qy[head];
        head++;
        int nd = colB[cy][cx] + 1;
        if (nd > 200) continue;
        for (int i = 0; i < 4; i++) {
            int nx = cx + dxs[i], ny = cy + dys[i];
            if (nx < 0 || ny < 0 || nx >= MAP_WIDTH || ny >= MAP_HEIGHT) continue;
            if (worldMap[ny][nx] != 0) continue;
            if(!RoomNewNavEdgeOpen(barriers,barrierCount,cx,cy,nx,ny))continue;
            if (colB[ny][nx] >= 0) continue;
            colB[ny][nx] = (short)nd;
            qx[tail] = nx; qy[tail] = ny; tail++;
        }
    }
}

static void colStepToPlayer(float* x, float* y, float sp, float dt) {
    int cx = (int)(*x), cy = (int)(*y);
    if (cx < 0 || cy < 0 || cx >= MAP_WIDTH || cy >= MAP_HEIGHT) return;

    int ax=cx,ay=cy;
    if(AiAnchorCell(*x,*y,&ax,&ay)&&(ax!=cx||ay!=cy)){AIMoveToward(x,y,ax+.5f,ay+.5f,sp,dt);return;}
    int here = colB[cy][cx];
    if (here < 0) return;

    static const int dxs[4] = { 1, -1, 0, 0 };
    static const int dys[4] = { 0, 0, 1, -1 };
    int bestI = -1, bestD = here;
    for (int i = 0; i < 4; i++) {
        int nx = cx + dxs[i], ny = cy + dys[i];
        if (nx < 0 || ny < 0 || nx >= MAP_WIDTH || ny >= MAP_HEIGHT) continue;
        int d = colB[ny][nx];
        if (d < 0) continue;
        if (d < bestD) { bestD = d; bestI = i; }
    }
    if (bestI < 0) {
        float dx = posX - *x, dy = posY - *y;
        float d = sqrtf(dx * dx + dy * dy);
        if (d > 0.05f) {
            float nx = *x + (dx / d) * sp * dt;
            float ny = *y + (dy / d) * sp * dt;
            if (AiMoveAllowed(*x,*y,nx,ny)) { *x = nx; *y = ny; }
        }
        return;
    }

    float tx = (float)(cx + dxs[bestI]) + 0.5f;
    float ty = (float)(cy + dys[bestI]) + 0.5f;
    AiFieldAim(colB,*x,*y,&tx,&ty,0);
    float dx = tx - *x, dy = ty - *y;
    float d = sqrtf(dx * dx + dy * dy);
    if (d < 0.001f) return;

    float nx = *x + (dx / d) * sp * dt;
    float ny = *y + (dy / d) * sp * dt;
    if (AiMoveAllowed(*x,*y,nx,ny)) { *x = nx; *y = ny; return; }
    if (AiMoveAllowed(*x,*y,nx,*y)) { *x = nx; return; }
    if (AiMoveAllowed(*x,*y,*x,ny)) { *y = ny; return; }
    float sx2 = *x + (dy / d) * sp * dt;
    float sy2 = *y - (dx / d) * sp * dt;
    if (AiMoveAllowed(*x,*y,sx2,sy2)) { *x = sx2; *y = sy2; }
}

static int findSpotFar(float* ox, float* oy) {
    for (int t = 0; t < 100; t++) {
        float ang = (float)(DailyCandidateSimRandom() % 6283) / 1000.0f;
        float d = 8.0f + (float)(DailyCandidateSimRandom() % 600) / 100.0f;
        float x = posX + cosf(ang) * d;
        float y = posY + sinf(ang) * d;
        if (x < 1.5f || y < 1.5f || x > MAP_WIDTH - 1.5f || y > MAP_HEIGHT - 1.5f) continue;
        if (Blocked(x, y)||AirP6SpawnReserved(x,y)) continue;
        *ox = x; *oy = y;
        return 1;
    }
    return 0;
}

void CollectorReset(void) {
    collector.active = 0;
    collector.x = collector.y = 0.0f;
    collector.bounty = 0;
    collector.hits = 0;
    collector.hitTimer = 0.0f;
    collector.fleeTimer = 0.0f;
    collector.lifeT = 0.0f;
    collector.bfsT = 0.0f;
    collector.stunT = 0.0f;
}

void CollectorDebugPlace(float x, float y, int bounty, float flee) {
    CollectorReset();
    collector.active = 1;
    collector.x = x;
    collector.y = y;
    collector.bounty = bounty > 0 ? bounty : 0;
    collector.fleeTimer = flee > 0.0f ? flee : 0.0f;
    colBfsBuild();
}

void CollectorSpawnIfEligible(void) {
    if(Sys256DailyActive(DAILY_TPL_LONE_CORRIDOR))return;
    /* v2.4.98 EXIT_SPAWN_GUARD：玩家站在出口附近时不刷新 ——
       否则怪会贴着脸生成，直接把正在选"继续/撤离"的玩家撞死。 */
    {

        if (exitChoiceOpen) return;
        if (breakerOpen) {

            if (Dist2(posX, posY, exitX, exitY) < 9.0f) return;   /* 3 格内 */
        }
    }


    if(trainingMode || runEncounters>=3 || attemptedFloor==currentLevel || collector.active)return;
    attemptedFloor=currentLevel;
    CollectorReset();
    int chance=MonsterFloorChance(SPAWN_COLLECTOR,currentLevel);
    if((int)((dailyMode ? (unsigned)DailyCandidateSimRandom() : RunRngNext())%100u)>=chance)return;
    float x, y;
    if (!findSpotFar(&x, &y)) return;
    collector.x = x;
    collector.y = y;
    collector.active = 1;
    runEncounters++;
    colBfsBuild();
    if(!CanityRules256Active()) {  BestiaryMarkSeen(BST_ID_COLLECTOR); BestiaryNoteFloor(BST_ID_COLLECTOR, currentLevel); }
    (void)0; /* Enemy encounter narration removed. */
    (void)0; /* No encounter-toast timer. */
}

void CollectorBurstBounty(void) {
    if (!collector.active) return;

    collector.stunT = 0.8f;

    if (collector.bounty <= 0 || !MoneyBagCanDrop(collector.bounty)) {
        collector.fleeTimer = 3.0f;
        PlaySfx(SFX_GLASS, 0.75f);
        AddShake(0.12f, 0.09f);
        (void)0; /* Enemy encounter narration removed. */
        (void)0; /* No encounter-toast timer. */
        return;
    }

    MoneyBagDropBountyAt(collector.x,collector.y,collector.bounty);
    collector.bounty = 0;
    collector.hits = 0;
    collector.fleeTimer = COLLECTOR_FLEE_TIME;
    PlaySfx(SFX_GLASS, 1.0f);
    AddShake(0.18f, 0.14f);
    (void)0; /* Enemy encounter narration removed. */
    (void)0; /* No encounter-toast timer. */
}

/* ===== v2.4.87 **砸几下才吐钱，跟强度档挂勾** =====
   用户要求：「砸一次就把钱吐出来，然后随着等级增长以后要砸两次，
   跟那个强度有关联。」

     强度档 0~5   → 1 下
     强度档 6~8   → 2 下
     强度档 9+    → 3 下

   前期一次就能抢回来，玩家敢上去打；
   后期要多砸几下，逼你在"追它"和"它跑掉"之间做取舍。 */
static int CollectorHitsToDrop(void) {
    int t = GoldTier();
    if (t >= 9) return 3;
    if (t >= 6) return 2;
    return 1;
}

void CollectorHitByWrench(float hx, float hy) {
    if (!collector.active) return;
    float dx = collector.x - hx, dy = collector.y - hy;
    if (dx * dx + dy * dy > 4.0f) return;

    if (collector.hitTimer > COLLECTOR_HIT_WINDOW) collector.hits = 0;
    collector.hitTimer = 0.0f;
    collector.hits++;

    /* ===== v2.4.87 **修乱码** =====
       原来这里是 `char hb[64];` —— 一个**局部数组**。
       pickupMsg 指向它，函数一返回那块栈就被复用了，
       UI 去读的时候已经是别的数据 → 屏幕上就是一串乱码。
       必须用 static。 */
    if (collector.hits < CollectorHitsToDrop()) {
        static char hb[64];
        snprintf(hb, sizeof(hb), (g_lang == LANG_ZH) ? "命中！再打 %d 下掉赃款"
                                                     : "HIT! %d MORE TO DROP",
                 CollectorHitsToDrop() - collector.hits);
        (void)0; /* Enemy encounter narration removed. */
        (void)0; /* No encounter-toast timer. */
        AddShake(0.10f, 0.08f);
    }

    if (collector.hits >= CollectorHitsToDrop() && collector.bounty > 0 &&
        MoneyBagCanDrop(collector.bounty)) {
        MoneyBagDropBountyAt(collector.x,collector.y,collector.bounty);
        collector.bounty = 0;
        collector.hits = 0;
        PlaySfx(SFX_GLASS, 0.85f);
        (void)0; /* Enemy encounter narration removed. */
        (void)0; /* No encounter-toast timer. */
    }
}

#ifndef CANITY_WEB
#include "coop/coop_session.h"
#include "coop/coop_sim.h"
#include "coop/coop_closure.h"
void CoopCollectorWrench(float hx,float hy,float push,float stun,int heavy){
    if(!collector.active)return;
    float dx=collector.x-hx,dy=collector.y-hy,d=hypotf(dx,dy);
    if(d>.001f)for(float left=push;left>.001f;left-=.1f){
        float step=fminf(.1f,left),x=collector.x+dx*step/d,y=collector.y+dy*step/d;
        if(!AiMoveAllowed(collector.x,collector.y,x,y))break;
        collector.x=x;collector.y=y;
    }
    collector.stunT=fmaxf(collector.stunT,stun);
    if(collector.hitTimer>COLLECTOR_HIT_WINDOW)collector.hits=0;
    collector.hitTimer=0;collector.hits++;
    if(collector.bounty>0 && (heavy||collector.hits>=CollectorHitsToDrop()) &&
       CoopDropStolenAt(collector.x,collector.y,collector.bounty)){
        collector.bounty=collector.hits=0;collector.fleeTimer=COLLECTOR_FLEE_TIME;
    }
}
/* The Collector, not the cabinet-clearing Scavenger, is the gold thief. */
void CoopCollectorTick(int target,float dt) {
    if(!collector.active || dt<=0)return;
    collector.hitTimer+=dt;
    collector.stunT=fmaxf(0,collector.stunT-dt);
    if(collector.stunT>0)return;
    const int flee=collector.fleeTimer>0;
    if(flee){
        collector.fleeTimer-=dt;
        if(collector.fleeTimer<=0){collector.active=0;return;}
    }
    if(target<0 || target>=COOP_MAX_PLAYERS)return;
    CoopPlayerState *p=&CoopWorld()->players[target];
    float dx=p->posX-collector.x,dy=p->posY-collector.y,d=hypotf(dx,dy);
    if(d>.001f){
        float speed=(flee?-CollectorFleeSpeed():CollectorSpeedNow())*CoopFieldPace(COOP_REGION_MAZE,3,collector.x,collector.y);
        float x=collector.x+dx*speed*dt/d,y=collector.y+dy*speed*dt/d;
        if(AiMoveAllowed(collector.x,collector.y,x,collector.y))collector.x=x;
        if(AiMoveAllowed(collector.x,collector.y,collector.x,y))collector.y=y;
    }
    if(!flee && d<COLLECTOR_TOUCH && p->carryGold>0 && p->hiddenIn<0 &&
       HasLOS(collector.x,collector.y,p->posX,p->posY)){
        int idx=runEncounters>0?runEncounters-1:0;if(idx>2)idx=2;
        int stolen=(int)((int64_t)p->carryGold*(15+idx*5)/100);
        if(stolen<1)stolen=1;
        if(stolen>2000)stolen=2000;
        collector.bounty+=stolen;p->carryGold-=stolen;collector.fleeTimer=COLLECTOR_FLEE_TIME;
    }
}

#endif
static int CollectorProtectedPlayer(void) {
    /* Collector advances in preflight, before this frame updates playerInSafe. */
    return exitChoiceOpen || PlayerInsidePoweredExitSafety() ||
           (safeRoom.active &&
            Dist2(posX,posY,safeRoom.x,safeRoom.y) < SAFE_ZONE_RADIUS*SAFE_ZONE_RADIUS);
}

static void UpdateCollectorMotion(float dt) {
    {  if (trainingMode) return; }
    if (!collector.active) return;

    collector.hitTimer += dt;
    collector.lifeT += dt;

    collector.bfsT += dt;
    if (collector.bfsT >= COLLECTOR_BFS_EVERY) {
        collector.bfsT = 0.0f;
        colBfsBuild();
    }

    if (collector.stunT > 0.0f) {
        collector.stunT -= dt;
        if (collector.stunT < 0.0f) collector.stunT = 0.0f;
        if (CanityRules256Active()) Pred256SetAction(EVO_COLLECTOR, PRED_ACT_STAGGER, collector.stunT);
        return;
    }

    if (collector.fleeTimer > 0.0f) {
        EvoActor* a=&evolution.actors[EVO_COLLECTOR];
        if (CanityRules256Active()) {
            Pred256CollectorRecordTrail(collector.x, collector.y);
            /* 7.5 III-tier Stasher: stashing remaining loot at 6-12 cells for 2.0s. */
            if (a->phase == 2) {
                a->timer -= dt;
                a->signal = fmaxf(0.2f, a->timer * 0.5f);
                Pred256SetAction(EVO_COLLECTOR, PRED_ACT_WINDUP, 2.0f);
                if (a->timer <= 0.0f) {
                    if (collector.bounty > 0 && Pred256CollectorPlaceStash(collector.x, collector.y, collector.bounty)) {
                        collector.bounty = 0;
                        AudioPlayWorld(SFX_METAL_SCRAPE, collector.x, collector.y, 0.5f, 12.0f, 2);
                    }
                    a->phase = 0;
                    collector.active = 0;
                    Pred256ReleaseOwner(EVO_COLLECTOR);
                }
                return;
            }
            if (MonsterTierAtLeast(2) && collector.bounty > 0 && !(a->flags & 8u)) {
                float d2p = Dist2(collector.x, collector.y, posX, posY);
                if (d2p >= 36.0f && d2p <= 144.0f && !Blocked(collector.x, collector.y)) {
                    a->flags |= 8u;
                    a->phase = 2;
                    a->timer = 2.0f;
                    a->signal = 1.0f;
                    AudioPlayWorld(SFX_GLASS, collector.x, collector.y, 0.3f, 10.0f, 1);
                    return;
                }
            }
        }
        if(a->phase==1){a->timer-=dt;if(a->timer>0)return;a->phase=0;}
        if (CanityRules256Active()) Pred256SetAction(EVO_COLLECTOR, PRED_ACT_DISENGAGE, 0.6f);

        collector.fleeTimer -= dt;
        if (collector.fleeTimer <= 0.0f) {
            collector.active = 0;
            return;
        }

        /* ===== v2.4.73 **逃跑不再直撞墙** =====
           原来它直线远离玩家，撞墙就贴着墙不动 —— 读起来像"卡住"。
           现在：优先沿 BFS 距离场**往高处爬**（离玩家更远），
           每个候选方向都做碰撞检查，撞墙就换下一个。 */
        int cx = (int)collector.x, cy = (int)collector.y;
        int moved = 0;

        if (cx >= 0 && cy >= 0 && cx < MAP_WIDTH && cy < MAP_HEIGHT && colB[cy][cx] >= 0) {
            static const int dxs[4] = { 1, -1, 0, 0 };
            static const int dys[4] = { 0, 0, 1, -1 };
            int here = colB[cy][cx];
            int bestI = -1, bestD = here;
            for (int i = 0; i < 4; i++) {
                int nx = cx + dxs[i], ny = cy + dys[i];
                if (nx < 0 || ny < 0 || nx >= MAP_WIDTH || ny >= MAP_HEIGHT) continue;
                int d = colB[ny][nx];
                if (d < 0) continue;
                if (d > bestD) { bestD = d; bestI = i; }
            }
            if(MonsterTierAtLeast(1) && !(a->flags&1u) && Dist2(collector.x,collector.y,posX,posY)<=5.76f && bestI>=0 &&
               VerticalContact(posX,posY,collector.x,collector.y)){
                int alternate=-1;for(int i=0;i<4;i++){int nx=cx+dxs[i],ny=cy+dys[i];if(nx>0 && ny>0 && nx<MAP_WIDTH-1 && ny<MAP_HEIGHT-1 && i!=bestI && colB[ny][nx]>=here && colB[ny][nx]>=bestD-1 && !Blocked(nx+.5f,ny+.5f))alternate=i;}
                if(alternate>=0){a->flags|=1;a->phase=1;a->timer=.18f;a->signal=.5f;a->event=(unsigned)alternate;
                    if(MonsterTierAtLeast(3)){evolution.zones[2]=(EvoZone){collector.x,collector.y,.6f,2.5f,EVO_ZONE_COINS};SuspicionAdd(collector.x,collector.y,18,12,2.5f,SUSP_THROW);AudioPlayWorld(SFX_GLASS,collector.x,collector.y,.22f,6,1);}return;}
            }
            if((a->flags&1u) && !(a->flags&4u) && a->event<4){int i=(int)a->event,nx=cx+dxs[i],ny=cy+dys[i];if(nx>0 && ny>0 && nx<MAP_WIDTH-1 && ny<MAP_HEIGHT-1 && colB[ny][nx]>=here && !Blocked(nx+.5f,ny+.5f))bestI=i;a->flags|=4;}
            if (bestI >= 0) {
                float tx = (float)(cx + dxs[bestI]) + 0.5f;
                float ty = (float)(cy + dys[bestI]) + 0.5f;
                float ddx = tx - collector.x, ddy = ty - collector.y;
                float dd = sqrtf(ddx * ddx + ddy * ddy);
                if (dd > 0.001f) {
                    float nx = collector.x + (ddx / dd) * CollectorFleeSpeed() * dt;
                    float ny = collector.y + (ddy / dd) * CollectorFleeSpeed() * dt;
                    if (AiMoveAllowed(collector.x,collector.y,nx,ny)) { collector.x = nx; collector.y = ny; moved = 1; }
                    else if (AiMoveAllowed(collector.x,collector.y,nx,collector.y)) { collector.x = nx; moved = 1; }
                    else if (AiMoveAllowed(collector.x,collector.y,collector.x,ny)) { collector.y = ny; moved = 1; }
                }
            }
        }

        /* 梯度走不了 → 退回"直线远离 + 沿墙滑" */
        if (!moved) {
            float dx = collector.x - posX, dy = collector.y - posY;
            float d = sqrtf(dx * dx + dy * dy);
            if (d > 0.001f) {
                float nx = collector.x + (dx / d) * CollectorFleeSpeed() * dt;
                float ny = collector.y + (dy / d) * CollectorFleeSpeed() * dt;
                if (AiMoveAllowed(collector.x,collector.y,nx,ny)) { collector.x = nx; collector.y = ny; }
                else if (AiMoveAllowed(collector.x,collector.y,nx,collector.y)) collector.x = nx;
                else if (AiMoveAllowed(collector.x,collector.y,collector.x,ny)) collector.y = ny;
                else {
                    /* 前后左右四个方向蒙一个能走的 */
                    static const float ax4[4] = { 1, -1, 0, 0 };
                    static const float ay4[4] = { 0, 0, 1, -1 };
                    for (int i = 0; i < 4; i++) {
                        float tx2 = collector.x + ax4[i] * CollectorFleeSpeed() * dt;
                        float ty2 = collector.y + ay4[i] * CollectorFleeSpeed() * dt;
                        if (AiMoveAllowed(collector.x,collector.y,tx2,ty2)) { collector.x = tx2; collector.y = ty2; break; }
                    }
                }
            }
        }
        return;
    }

    if (collector.lifeT >= COLLECTOR_LIFE_MAX && collector.bounty <= 0) {
        Sys256DossierEscapeActor(EVO_COLLECTOR);
        collector.active = 0;
        return;
    }

    /* ===== v2.4.67 **锁定玩家** =====
       用户反馈：它不会攻击、不会偷钱、只会钻墙。
       根因是原来「钱袋优先」的目标选择 —— 场上有钱袋时它会绕去找钱袋，
       而那套直线移动没有沿墙滑，撞墙就贴上去，读起来就是"钻墙"。
       现在**只锁玩家**，一路沿 BFS 梯度走过来。 */
    /* 7.5 II-tier Thief (2.56): direct flashlight stare within 4.5 cells repels it without spending items. */
    if (CanityRules256Active() && MonsterTierAtLeast(1) && hiddenIn < 0 && flashlightOn && battery > 0.0f) {
        float dxp = collector.x - posX, dyp = collector.y - posY;
        float dp = hypotf(dxp, dyp);
        if (dp > 0.05f && dp < 4.5f && (dxp * dirX + dyp * dirY) / dp > 0.85f &&
            AiVisualLOS(posX, posY, collector.x, collector.y)) {
            EvoActor* a = &evolution.actors[EVO_COLLECTOR];
            a->aux += dt;
            a->signal = fminf(1.0f, a->aux / 1.2f);
            Pred256SetAction(EVO_COLLECTOR, PRED_ACT_SENSE, 0.5f);
            if (a->aux >= 1.2f) {
                a->aux = 0.0f;
                collector.fleeTimer = 4.0f;
                Pred256SetAction(EVO_COLLECTOR, PRED_ACT_DISENGAGE, 1.0f);
                AudioPlayWorld(SFX_GLASS, collector.x, collector.y, 0.45f, 10.0f, 2);
                return;
            }
        } else {
            evolution.actors[EVO_COLLECTOR].aux = fmaxf(0.0f, evolution.actors[EVO_COLLECTOR].aux - dt);
        }
    }
    if (CanityRules256Active()) Pred256SetAction(EVO_COLLECTOR, PRED_ACT_CHASE, 0.5f);
    colStepToPlayer(&collector.x, &collector.y, CollectorSpeedNow(), dt);

    /* 摸到你 → 偷钱 + 逃跑 */
    {
        float dx = posX - collector.x, dy = posY - collector.y;
        float d = sqrtf(dx * dx + dy * dy);
        if (hiddenIn<0 && !CollectorProtectedPlayer() && d<COLLECTOR_TOUCH &&
            VerticalContact(posX,posY,collector.x,collector.y) && HasLOS(collector.x,collector.y,posX,posY)) {

            int pct;
            if (CanityRules256Active()) {
                /* 7.5 I-tier: 15% / 20% / 25% across the 3 encounters, capped at 2000 gold per steal. */
                static const int pct256[3] = { 15, 20, 25 };
                int idx = runEncounters > 0 ? runEncounters - 1 : 0;
                if (idx > 2) idx = 2;
                pct = pct256[idx];
            } else {
                pct = COLLECTOR_STEAL_BASE + (runEncounters>0?runEncounters-1:0)*10;
                if (pct > COLLECTOR_STEAL_MAX) pct = COLLECTOR_STEAL_MAX;
            }
            int steal = (int)((int64_t)carryGold*pct/100);
            if (CanityRules256Active() && steal > 2000) steal = 2000;
            if (steal < 1 && carryGold > 0) steal = 1;
            if (steal > 0) {
                Sys256DossierCaughtActor(EVO_COLLECTOR);
                {  WalletStealRun(steal); }
                collector.bounty += steal;
                AddHitFlash(0.55f);
                AddShake(0.18f, 0.14f);
                PlaySfx(SFX_HEART, 0.8f);
                {
                    static char sm[96];
                    snprintf(sm, sizeof(sm), (g_lang == LANG_ZH)
                             ? "它偷走了 %d 金币！" : "IT STOLE %d GOLD!",
                             steal);
                    (void)0; /* Enemy encounter narration removed. */
                    (void)0; /* No encounter-toast timer. */
                }
            } else {
                (void)0; /* Enemy encounter narration removed. */
                (void)0; /* No encounter-toast timer. */
            }
            /* 得手 → 转身逃（2.56 III+: 12s escape window） */
            if(stealsThisRun<3)stealsThisRun++;
            memset(&evolution.actors[EVO_COLLECTOR],0,sizeof(EvoActor));
            collector.fleeTimer = (CanityRules256Active() && MonsterTierAtLeast(2)) ? 12.0f : COLLECTOR_FLEE_TIME;
            if (CanityRules256Active()) Pred256SetAction(EVO_COLLECTOR, PRED_ACT_ATTACK, 0.5f);
            if (d > 0.001f) {
                float bx = collector.x - (dx / d) * 1.2f;
                float by = collector.y - (dy / d) * 1.2f;
                if (AiMoveAllowed(collector.x,collector.y,bx,by)) { collector.x = bx; collector.y = by; }
            }
        }
    }
}

void UpdateCollector(float dt) {
    /* per-room legacy breathing clock */
    float x = collector.x, y = collector.y;
    int active = collector.active;
    UpdateCollectorMotion(dt);
    if (!active || !collector.active) {
        cadence = 0;
        return;
    }
    if (Dist2(x, y, collector.x, collector.y) <= .000001f) return;
    cadence += dt;
    if (cadence >= .37f) {
        cadence = 0;
        AudioPlayWorld(SFX_COLLECTOR_STEP, collector.x, collector.y, .42f, 9, 1);
    }
}

/* The amount/ownership and one-use stagger are shared; the local cabin
   validates local target and creates its region-bound bag separately. */
static int CollectorMagneticAmount(void){
    EvoActor *a=&evolution.actors[EVO_COLLECTOR];
    if(!collector.active||collector.fleeTimer<=0||collector.bounty<=0||(a->flags&2u))return 0;
    return CanityRules256Active()?collector.bounty/2+collector.bounty%2:collector.bounty/4;
}
static void CollectorMagneticCommit(int amount){
    EvoActor *a=&evolution.actors[EVO_COLLECTOR];collector.bounty-=amount;
    collector.stunT=fmaxf(collector.stunT,CanityRules256Active()?1.2f:.75f);
    if(CanityRules256Active())Pred256SetAction(EVO_COLLECTOR,PRED_ACT_STAGGER,collector.stunT);
    a->flags|=2;a->signal=CanityRules256Active()?1.2f:.75f;
}
int CollectorMagneticLocal(int apply){
    int amount=CollectorMagneticAmount();if(amount<1)return 0;
    if(apply)CollectorMagneticCommit(amount);
    return amount;
}
int CollectorMagneticPull(int apply){
    if(AirP6LocalActor(8,NULL,NULL))return 0;
    int amount=CollectorMagneticAmount();
    if(amount<1||Dist2(posX,posY,collector.x,collector.y)>ProgressionToolValue(PG_TETHER_RANGE)*ProgressionToolValue(PG_TETHER_RANGE)||
       !VerticalContact(posX,posY,collector.x,collector.y)||!HasLOS(posX,posY,collector.x,collector.y))return 0;
    if(!apply)return MoneyBagCanDrop(amount);
    float bagX=collector.x,bagY=collector.y;ProgressionTetherLanding(&bagX,&bagY);
    if(!MoneyBagCanDrop(amount)||!isfinite(bagX)||!isfinite(bagY)||bagX<1||bagY<1||bagX>=MAP_WIDTH-1||bagY>=MAP_HEIGHT-1||Blocked(bagX,bagY))return 0;
    MoneyBagDropBountyAt(bagX,bagY,amount);CollectorMagneticCommit(amount);return 1;
}

void CollectorCart260(float x,float y,float duration){
    if(!collector.active)return;
    collector.x=x;collector.y=y;collector.stunT=fmaxf(collector.stunT,duration);
    if(duration>0)Pred256SetAction(EVO_COLLECTOR,PRED_ACT_STAGGER,collector.stunT);
}

/* A collapsed floor is a proposal until its map and actor anchors pass. */
void CollapseCollectorState(int restore){
    static struct {Collector collector;int runEncounters;int stealsThisRun;int attemptedFloor;int lastRecoveredEncounter;} snap;
    if(!restore){snap.collector=collector;snap.runEncounters=runEncounters;snap.stealsThisRun=stealsThisRun;snap.attemptedFloor=attemptedFloor;snap.lastRecoveredEncounter=lastRecoveredEncounter;return;}
    collector=snap.collector;runEncounters=snap.runEncounters;stealsThisRun=snap.stealsThisRun;attemptedFloor=snap.attemptedFloor;lastRecoveredEncounter=snap.lastRecoveredEncounter;
}

extern int CollapseCandidatePosition(float *x,float *y);
int CollapseCollectorRelocate(void){
    if(!collector.active)return 1;
    if(!CollapseCandidatePosition(&collector.x,&collector.y))return 0;
    collector.bfsT=0;
    return 1;
}

#ifdef _WIN32
#include "network/net_room_image.h"
/* Mutable room-owned simulation state; do not include OS handles or profiles. */
void RoomFields_collector(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(collector); FIELD(cadence); FIELD(colB); FIELD(runEncounters); FIELD(stealsThisRun); FIELD(attemptedFloor);
    FIELD(lastRecoveredEncounter);
#undef FIELD
}
#endif
