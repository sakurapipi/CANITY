#include "coop/coop_special.h"
#include "airlock.h"
#include "cart260.h"
#include "vertical258.h"
#include "system_256.h"
#include "training_drills_256.h"
#include "map_rooms.h"
#include "sound_propagation.h"
#include "plan20_prototypes.h"
#include "daily_candidate.h"
#include "event_runtime.h"
#include "monster_evolution.h"
#include "threat_tier.h"
#include "tactical_tools.h"
#include "control_effect.h"
#include "config_256.h"
#include "system_256.h"
#include "environment_256.h"
#include "system_256.h"
/*
 * Canity — THE WARDEN 守门人（v2.4.42 机制修缮）
 *
 * 修之前的四个实测问题
 * ────────────────────
 *  ① **发现玩家后原地站 25 秒**
 *     代码是一发现就 `blockT = 25`，而 blockT>0 的分支第一件事是
 *     `return;`（站着不动）。它根本还没走到出口就开始"堵门计时"，
 *     于是玩家看到：它发现我了，然后站在原地发呆半分钟，我直接出门。
 *
 *  ② **走到出口要三十多秒**
 *     速度 0.7 格/秒，配电箱到出口常常 20~40 格 → 30~57 秒。
 *     可堵门只持续 25 秒 —— 它还没走到，计时已经结束了。
 *
 *  ③ **巡逻跨房间会卡**
 *     只用 AIMoveToward（直线 + 沿墙滑），隔着墙就蹭住不动。
 *
 *  ④ **冲刺判定永远不成立**
 *     `sprinting = speed > 2.4f`，而玩家冲刺上限就是 2.4 —— 差一个等号，
 *     所以 6 格视野从来没生效过，只有走路时的 3 格。
 *
 * 新设计
 * ──────
 *   四个明确状态：
 *     PATROL   配电箱 ↔ 出口 来回走，速度 0.7（慢，看得见、躲得开）
 *     RUSH     发现玩家 → **用 1.7 的速度走向出口**（这才是威胁）
 *     BLOCK    真正走到出口（≤1.2 格）才开始 25 秒堵门
 *     RETREAT  堵门结束 → 走向离出口 20 格外的点，45 秒冷却
 *
 *   寻路：从出口做一次 BFS，得到「每格到出口多少步」的距离场，
 *         巡逻和赶路都沿梯度走 —— 跨房间也不会卡。
 */
#include "difficulty.h"
#include "common.h"
#include "ai_steering.h"
#include "domain/rooms/barrier_view.h"
#include "protocol.h"
#include "ui.h"
#include "monster_rules.h"
#include "bestiary.h"
#include "item_effects.h"
#include "campaign.h"
#include "entity.h"
#include "player_tick.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "state.h"
#include "ai_common.h"
#include "audio.h"
#include "lang.h"
#include "warden.h"
#include "config_256.h"
#include "predatory_256.h"
#include "tactical_256.h"

/* v2.4.51：状态效果（减速） */

#define WARDEN_SPEED          0.70f   /* 巡逻速度（全场最慢） */
#define WARDEN_RUSH_SPEED     1.70f   /* 发现玩家后赶去出口的速度 */
#define WARDEN_SIGHT_SPRINT   7.0f    /* 冲刺时多少格内发现 */
#define WARDEN_SIGHT_WALK     4.0f    /* 走路时多少格内发现 */
#define WARDEN_SPRINT_SPEED   2.30f   /* 超过这个算冲刺（原来写 2.4，永远不成立） */
/* 第 2 轮：堵门时长随难度加减（轻松 -6 秒 / 硬核 +6 秒） */
#define WARDEN_BLOCK_TIME    (18.0f + DiffWardenBlockAdd())    /* v2.4.48 平调：25 → 18 秒。
                                       25 秒是"被迫站着等"，18 秒还能忍。 */    /* 堵门持续 */
#define WARDEN_MAX_BLOCKS      2      /* v2.4.49 **一局最多堵两次**。
                                         用户实测：它堵在窄走廊里直接把关卡堵死，
                                         过不去 = 卡关。加次数上限是最直接的保险。 */
#define WARDEN_COOLDOWN      35.0f    /* v2.4.48 平调：45 → 35 秒。 */    /* 解除后多少秒内不再堵门 */
#define WARDEN_RETREAT       20.0f    /* 解除后至少离开出口多少格 */
#define WARDEN_EXIT_R         1.80f   /* v2.4.48 平调：2.2 → 1.8。
                                        出口格本身 + 半格余量，路过不该被吞。 */    /* v2.4.44 玩家进出口区域判定半径（3.0 太大，路过就被传） */
#define WARDEN_TOUCH_R        1.10f   /* 2026-11-03 用户：再减一点（1.30 → 1.10）。
                                          抓到就送回起点，范围大了读感像空气墙。 */
/* ===== v2.4.47 **视野锥 + 5 秒追击 / 5 秒失明** =====
   用户要求：
     · 给守门人一个视野（锥形，不是 360 度）
     · 进入追击后 **5 秒内无代价直接看到玩家**（追你，不靠视线）
     · 5 秒后**失去视野**，持续 5 秒（这段时间它变白 = 没电形态）
     · 5 秒失明结束后重新开始
   这条设计让它变成「周期性压迫」而不是「一直知道你在哪」。 */
#define WARDEN_CHASE_TIME      5.0f    /* 追击持续（2026-11-03 平衡：3 → 8 → 5 秒） */
#define WARDEN_LOST_TIME       3.0f    /* 眩晕/泄力（2026-11-03 平衡调整：4 → 3 秒）。
                                          这段时间他白模、不动、抓不到人。 */
#define WARDEN_CONE_DIST       8.0f    /* v2.4.48 平调：9 → 8 格 */    /* 视野锥长度 */
#define WARDEN_CONE_HALF       0.60f
/* ===== v2.4.52 **听觉** =====
   用户要求「给守门人增加一点听觉，这样更灵敏」。
   视觉是锥形（必须朝着你、必须看见），听觉是全向的（穿墙也能听见）。

     冲刺  听 7 格      ← 跑步声在走廊里传得很远
     走路  听 4 格
     静止  听 0 格      ← 站着不动它听不到

   听觉不需要累积时间（声音是瞬间的），听到就直接进入追击。 */
#define WARDEN_HEAR_SPRINT     7.0f
#define WARDEN_HEAR_WALK       4.0f   /* v2.4.48 平调：半角 41° → 34°（全角 69°）。
                                       82° 太宽，几乎"正前方 90 度全能看见"。 */   /* 视野锥半角 ≈ 41°（全角 82°） */
#define WARDEN_CHASE_SPEED     2.15f   /* v2.4.88：1.75 -> 2.15。
                                          玩家走 2.0 / 跑 2.4，2.15 是
                                          「你必须跑起来才甩得掉」的档位。 */   /* v2.4.48 平调：1.90 → 1.75。
                                       玩家走 2.0 / 跑 2.4，1.75 让"慢走也能拉开一点"，
                                       但停下来就会被追上。 */   /* 追击速度（比巡逻快，仍慢于玩家走速 2.0） */   /* v2.4.46 用户要求：不加移速，**加大攻击范围**（1.0→2.2） */   /* v2.4.44 **贴身判定**：走到它身上会被推开 */
#define WARDEN_ARRIVE_EXIT    1.2f    /* 它自己到出口多近算「站到位可以堵了」 */
#define WARDEN_ARRIVE_PT      0.9f    /* 巡逻端点到达判定 */
#define WARDEN_MOVE_EPS       0.02f
/* 2026-11-03 用户要求：**看见玩家后不是立刻追，而是先亮 1.5 秒倒计时**。
   这段时间是他的"锁定动作"，玩家能看见数字在掉，也有机会退出视野 / 关灯 / 丢烟。
   听觉仍然是即时的（那是另一条通道，听见就是听见）。 */
/* 2026-11-03 平衡：**锁定倒计时随层数缩短**，给玩家的反应时间越来越少。
   第 1 层 2.0 秒 → 每层 -0.12 秒 → 第 9 层起封底 1.0 秒（不能再低）。 */
#define WARDEN_SPOT_MAX       2.0f
#define WARDEN_SPOT_MIN       1.0f
#define WARDEN_SPOT_STEP      0.12f

static float wdSpotTimeNow(void) {

    int lv = currentLevel > 0 ? currentLevel : 1;
    float base=fmaxf(WARDEN_SPOT_MIN,WARDEN_SPOT_MAX-WARDEN_SPOT_STEP*(float)(lv-1));
    static const float scale[]={.88f,.78f,.68f,.60f};
    float t=base*scale[CurrentRunThreatTier()];
    if(t>WARDEN_SPOT_MAX)t=WARDEN_SPOT_MAX;
    if(t<.7f)t=.7f;
    return t;
}

typedef enum { WD_PATROL = 0, WD_RUSH, WD_BLOCK, WD_RETREAT, WD_CHASE, WD_LOST } WardenState;

typedef struct {
    int   active;
    float x, y;
    float tx, ty;
    int   headingToExit;   /* 巡逻方向：1 = 正朝出口走 */
    WardenState state;
    float blockT;
    int passCuePlayed;    /* Passage trial: one cue per blockade, not per timer edge. */
    float coolT;
    float sightHold;
    float stuckT;
    float lastX, lastY;
    float facing;          /* 朝向弧度（视野锥指向） */
    float stateT;          /* 当前状态已持续多久 */
    int   blockCount;      /* v2.4.49：本局已经堵了几次门（上限 2） */
    float hearNow;         /* v2.4.53：当前听觉半径（0 = 听不到），调试用 */
    float spotT;           /* 2026-11-03：**锁定倒计时** —— 看见玩家后累积到 1.5 秒才开追 */
} Warden;

Warden warden;

/* ==================================================================
 * 移动工具（2026-11-03：**照搬清道夫那一套**）
 * ------------------------------------------------------------------
 * 用户反馈：守门人容易卡脚。
 * 根因：追击用的是 AIMoveToward（直线 + 沿墙滑），
 *       站在墙角时目标在斜对角，直线过去正好被墙角挡住 —— 一直贴着不动。
 *
 * 清道夫不卡，因为它有两件守门人没有的东西：
 *   ① stepToward()  **13 方向扇形**：正面撞墙就依次试 ±25°/±50°/…/±160°，
 *      总能找到一个能走的偏角，绕开墙角而不是顶住。
 *   ② stepAlongBfs() 从**玩家**做一次 BFS 距离场，沿梯度一格一格降，
 *      隔房间也不会"看不见目标就直冲墙"。
 * 这里把它们搬过来，出口那套 wdB 距离场继续留给巡逻/撤退用。
 * ================================================================ */

/* 13 方向扇形推进：正面堵就试偏角，绕开墙角 */
static void wdStepToward(float* x, float* y, float tx, float ty, float sp, float dt) {
    float dx = tx - *x, dy = ty - *y;
    float d = sqrtf(dx * dx + dy * dy);
    if (d < 0.001f) return;

    float base = atan2f(dy, dx);
    static const float offs[13] = {
        0.00f,
        0.44f, -0.44f,      /* ±25°  */
        0.87f, -0.87f,      /* ±50°  */
        1.31f, -1.31f,      /* ±75°  */
        1.75f, -1.75f,      /* ±100° */
        2.27f, -2.27f,      /* ±130° */
        2.79f, -2.79f       /* ±160° */
    };

    float stepLen = fminf(d,sp*dt);
    for (int i = 0; i < 13; i++) {
        float a = base + offs[i];
        float nx = *x + cosf(a) * stepLen;
        float ny = *y + sinf(a) * stepLen;
        if (AiMoveAllowed(*x,*y,nx,ny)) { *x = nx; *y = ny; return; }
    }
    /* 13 个方向全堵 = 真被围死，这一帧不动 */
}

/* 从**玩家**出发的 BFS 距离场（追击用） */
static short wdPB[MAP_HEIGHT][MAP_WIDTH];
static int   wdPBOK = 0;
static float wdPBRebuildT = 0.0f;

static void wdPBfsBuild(void) {
    for (int y = 0; y < MAP_HEIGHT; y++)
        for (int x = 0; x < MAP_WIDTH; x++)
            wdPB[y][x] = -1;

    int sx = (int)warden.tx, sy = (int)warden.ty;
    if (sx < 0 || sx >= MAP_WIDTH || sy < 0 || sy >= MAP_HEIGHT ||
        worldMap[sy][sx] || PropBlocksAt(sx,sy)) { wdPBOK = 0; return; }
    if(!AiAnchorCell(warden.tx,warden.ty,&sx,&sy)){ wdPBOK=0; return; }

    static int qx[MAP_WIDTH * MAP_HEIGHT], qy[MAP_WIDTH * MAP_HEIGHT];
    int head = 0, tail = 0;
    RoomBarrierShape barriers[ENV_WORLD_OBJ_MAX+1];
    int barrierCount=RoomBarriersForNavigation(barriers);
    wdPB[sy][sx] = 0;
    qx[tail] = sx; qy[tail] = sy; tail++;

    static const int dxs[4] = { 1, -1, 0, 0 };
    static const int dys[4] = { 0, 0, 1, -1 };

    while (head < tail) {
        int cx = qx[head], cy = qy[head];
        head++;
        int nd = wdPB[cy][cx] + 1;
        if (nd > 200) continue;
        for (int i = 0; i < 4; i++) {
            int nx = cx + dxs[i], ny = cy + dys[i];
            if (nx < 0 || ny < 0 || nx >= MAP_WIDTH || ny >= MAP_HEIGHT) continue;
            if (worldMap[ny][nx] || PropBlocksAt(nx,ny)) continue;
            if(!RoomNewNavEdgeOpen(barriers,barrierCount,cx,cy,nx,ny))continue;
            if (wdPB[ny][nx] >= 0) continue;
            wdPB[ny][nx] = (short)nd;
            qx[tail] = nx; qy[tail] = ny; tail++;
        }
    }
    wdPBOK = 1;
}

/* 沿玩家距离场的梯度走一格（4 邻居里挑最小的） */
static void wdStepAlongPlayerBfs(float* x, float* y, float sp, float dt) {
    int cx = (int)(*x), cy = (int)(*y);
    if (cx < 0 || cy < 0 || cx >= MAP_WIDTH || cy >= MAP_HEIGHT) return;

    int ax=cx,ay=cy;
    if(AiAnchorCell(*x,*y,&ax,&ay)&&(ax!=cx||ay!=cy)){wdStepToward(x,y,ax+.5f,ay+.5f,sp,dt);return;}
    int here = wdPB[cy][cx];
    if (here < 0) return;
    if(here==0){
        if(!Blocked(warden.tx,warden.ty))wdStepToward(x,y,warden.tx,warden.ty,sp,dt);
        return;
    }

    static const int dxs[4] = { 1, -1, 0, 0 };
    static const int dys[4] = { 0, 0, 1, -1 };
    int bestI = -1, bestD = here;
    for (int i = 0; i < 4; i++) {
        int nx = cx + dxs[i], ny = cy + dys[i];
        if (nx < 0 || ny < 0 || nx >= MAP_WIDTH || ny >= MAP_HEIGHT) continue;
        int d = wdPB[ny][nx];
        if (d < 0) continue;
        if (d < bestD) { bestD = d; bestI = i; }
    }
    if (bestI < 0) return;

    float tx = (float)(cx + dxs[bestI]) + 0.5f;
    float ty = (float)(cy + dys[bestI]) + 0.5f;
    AiFieldAim(wdPB,*x,*y,&tx,&ty,0);
    wdStepToward(x, y, tx, ty, sp, dt);
}

/* ---- BFS 距离场（以出口为源点）---- */
static short wdB[MAP_HEIGHT][MAP_WIDTH];
/* ==================================================================
 * 2026-11-07（v2.4.2）：**巡逻半径按关卡自适应**
 * ------------------------------------------------------------------
 * 用户实测：「守门人不会巡逻了」。
 * 实测（tools/warden_probe.c）：它确实在动，但**3 秒只走 1.7 格** ——
 * 因为在出口附近来回蹭，看起来就是"站着没动"。
 *
 * 根因：巡逻的掉头距离写死成"离开口 7 步"（st >= 7 才往外走完）。
 * 出口如果在一个浅袋子里（距离场最大深度只有 2~3），
 * 它永远到不了 7 —— 于是永远在 st<=1 和 st=2 之间抖。
 *
 * 现在：建距离场时顺便记下 maxDepth 与最远格，掉头阈值按
 *      min(7, maxDepth-1) 取，并且保证至少 3 格，来回才有肉眼看得到的行程。
 * ================================================================== */
static float s_patrolStall = 0.0f;   /* 巡逻连续没挪动的时间 */
static int wdMaxDepth = 0;
static int wdFarX = 0, wdFarY = 0;

static void wdBfsBuild(void) {

    for (int y = 0; y < MAP_HEIGHT; y++)
        for (int x = 0; x < MAP_WIDTH; x++)
            wdB[y][x] = -1;
    wdMaxDepth = 0;
    wdFarX = (int)exitX;
    wdFarY = (int)exitY;

    int sx = (int)exitX, sy = (int)exitY;
    if (sx < 0 || sx >= MAP_WIDTH || sy < 0 || sy >= MAP_HEIGHT) return;
    if(!AiAnchorCell(exitX,exitY,&sx,&sy))return;

    static int qx[MAP_WIDTH * MAP_HEIGHT];
    static int qy[MAP_WIDTH * MAP_HEIGHT];
    int head = 0, tail = 0;
    RoomBarrierShape barriers[ENV_WORLD_OBJ_MAX+1];
    int barrierCount=RoomBarriersForNavigation(barriers);

    wdB[sy][sx] = 0;
    qx[tail] = sx; qy[tail] = sy; tail++;

    static const int dxs[4] = { 1, -1, 0, 0 };
    static const int dys[4] = { 0, 0, 1, -1 };

    while (head < tail) {
        int cx = qx[head], cy = qy[head];
        head++;
        int nd = wdB[cy][cx] + 1;
        if (nd > 220) continue;
        for (int i = 0; i < 4; i++) {
            int nx = cx + dxs[i], ny = cy + dys[i];
            if (nx < 0 || ny < 0 || nx >= MAP_WIDTH || ny >= MAP_HEIGHT) continue;
            if (worldMap[ny][nx] != 0) continue;
            if(!RoomNewNavEdgeOpen(barriers,barrierCount,cx,cy,nx,ny))continue;
            if (wdB[ny][nx] >= 0) continue;
            wdB[ny][nx] = (short)nd;
            if (nd > wdMaxDepth) { wdMaxDepth = nd; wdFarX = nx; wdFarY = ny; }
            qx[tail] = nx; qy[tail] = ny; tail++;
        }
    }
}

/* 沿「到出口的 BFS 梯度」走一步；climb=1 则反着走（远离出口） */
static int wdStepGradient(float* x, float* y, float sp, float dt, int climb) {
    int cx = (int)(*x), cy = (int)(*y);
    if (cx < 0 || cy < 0 || cx >= MAP_WIDTH || cy >= MAP_HEIGHT) return 0;

    int ax=cx,ay=cy;
    if(AiAnchorCell(*x,*y,&ax,&ay)&&(ax!=cx||ay!=cy)){wdStepToward(x,y,ax+.5f,ay+.5f,sp,dt);return 1;}
    int here = wdB[cy][cx];
    if (here < 0) { wdBfsBuild(); return 0; }

    static const int dxs[4] = { 1, -1, 0, 0 };
    static const int dys[4] = { 0, 0, 1, -1 };

    int bestI = -1, bestD = here;
    for (int i = 0; i < 4; i++) {
        int nx = cx + dxs[i], ny = cy + dys[i];
        if (nx < 0 || ny < 0 || nx >= MAP_WIDTH || ny >= MAP_HEIGHT) continue;
        int d = wdB[ny][nx];
        if (d < 0) continue;
        if (climb ? (d > bestD) : (d < bestD)) { bestD = d; bestI = i; }
    }
    if (bestI < 0) {
        /* 已经在端点（堵门位置 / 最远处）→ 原地不动 */
        return 0;
    }

    /* ===== v2.4.88 **修「卡脚」** =====
       用户反馈：守门人有时候会卡住，导致追击速度跟不上。

       根因：原来只朝"最陡的那一个邻格"走，而 AIMoveToward 撞墙就停。
       站在墙角时那个格心可能在斜对角，直线过去正好被墙角挡住 ——
       于是一直贴着墙不动。

       现在按优先级试四个方向：
         ① 最陡邻格
         ② 次陡邻格
         ③ 只走 X（沿墙滑）
         ④ 只走 Y
       还不行就累计 stuckT，超过 0.5 秒重建距离场并侧移一小步。 */
    float ox = *x, oy = *y;

    /* 收集候选：按陡度排序 */
    int cand[4], nc = 0;
    for (int i = 0; i < 4; i++) {
        int nx = cx + dxs[i], ny = cy + dys[i];
        if (nx < 0 || ny < 0 || nx >= MAP_WIDTH || ny >= MAP_HEIGHT) continue;
        int d = wdB[ny][nx];
        if (d < 0) continue;
        if (!(climb ? (d > here) : (d < here))) continue;
        cand[nc++] = i;
    }
    /* 最陡的排前面 */
    for (int a = 0; a < nc; a++) {
        for (int b = a + 1; b < nc; b++) {
            int da = wdB[cy + dys[cand[a]]][cx + dxs[cand[a]]];
            int db = wdB[cy + dys[cand[b]]][cx + dxs[cand[b]]];
            int better = climb ? (db > da) : (db < da);
            if (better) { int t = cand[a]; cand[a] = cand[b]; cand[b] = t; }
        }
    }

    /* ① 依次尝试每个候选格心 */
    for (int i = 0; i < nc; i++) {
        float tx = (float)(cx + dxs[cand[i]]) + 0.5f;
        float ty = (float)(cy + dys[cand[i]]) + 0.5f;
        AiFieldAim(wdB,*x,*y,&tx,&ty,climb);
        wdStepToward(x, y, tx, ty, sp, dt);
        if (*x != ox || *y != oy) {
            warden.stuckT = 0.0f;
            return 1;
        }
    }

    /* ② 沿墙滑：只走 X 或只走 Y */
    {
        float step = sp * dt;
        float dx = 0.0f, dy = 0.0f;
        if (nc > 0) {
            dx = dxs[cand[0]] * step;
            dy = dys[cand[0]] * step;
        } else {
            dx = step; dy = step;
        }
        if (AiMoveAllowed(*x,*y,*x+dx,*y)) { *x += dx; warden.stuckT = 0.0f; return 1; }
        if (AiMoveAllowed(*x,*y,*x,*y+dy)) { *y += dy; warden.stuckT = 0.0f; return 1; }
        /* 两个轴各自再试一次 */
        if (AiMoveAllowed(*x,*y,*x+step,*y)) { *x += step; warden.stuckT = 0.0f; return 1; }
        if (AiMoveAllowed(*x,*y,*x,*y+step)) { *y += step; warden.stuckT = 0.0f; return 1; }
        if (AiMoveAllowed(*x,*y,*x-step,*y)) { *x -= step; warden.stuckT = 0.0f; return 1; }
        if (AiMoveAllowed(*x,*y,*x,*y-step)) { *y -= step; warden.stuckT = 0.0f; return 1; }
    }

    /* ③ 真的卡住了：重建距离场，并把自己推到当前格中心 */
    warden.stuckT += dt;
    if (warden.stuckT > 0.5f) {
        warden.stuckT = 0.0f;
        wdBfsBuild();
        float ccx = (float)cx + 0.5f, ccy = (float)cy + 0.5f;
        if (AiMoveAllowed(*x,*y,ccx,ccy)) { *x = ccx; *y = ccy; }
    }
    return 0;
}

static int caughtOnFloor;
static float footstepX,footstepY,footstepRadius,footstepTime;

int WardenCaughtOnFloor(void){return caughtOnFloor;}
void WardenRestoreCatch(int caught){caughtOnFloor=!!caught;}
void WardenHearFootstep(float x,float y,float radius,int sprint){
    footstepX=x;
    footstepY=y;
    footstepRadius=fminf(radius,(sprint?WARDEN_HEAR_SPRINT:WARDEN_HEAR_WALK)+.4f*CurrentRunThreatTier());
    footstepTime=sprint?.35f:WALK_NOISE_INTERVAL+.05f;
}

void WardenCapture(WardenSnapshot *out) {
    *out=(WardenSnapshot){.active=warden.active,.state=warden.state,
        .headingToExit=warden.headingToExit,.blockCount=warden.blockCount,
        .passCuePlayed=warden.passCuePlayed,.x=warden.x,.y=warden.y,.tx=warden.tx,
        .ty=warden.ty,.facing=warden.facing,.blockT=warden.blockT,.coolT=warden.coolT,
        .stateT=warden.stateT,.spotT=warden.spotT};
}

static int s_wardenLastCue; /* 1 sight, 2 hearing; transient archive provenance */
int WardenRestore(const WardenSnapshot *saved) {
    s_wardenLastCue=0;
    if(saved->active!=1 || saved->state<WD_PATROL || saved->state>WD_LOST ||
       saved->blockCount<0 || saved->blockCount>WARDEN_MAX_BLOCKS ||
       !(saved->x>=0 && saved->x<MAP_WIDTH && saved->y>=0 && saved->y<MAP_HEIGHT &&
         saved->tx>=0 && saved->tx<=MAP_WIDTH && saved->ty>=0 && saved->ty<=MAP_HEIGHT) ||
       Blocked(saved->x,saved->y) ||
       !(fabsf(saved->facing)<=7 && isfinite(saved->blockT) && isfinite(saved->coolT) &&
         isfinite(saved->stateT) && saved->spotT>=0 && saved->spotT<=WARDEN_SPOT_MAX))
        return 0;
    WardenReset();
    warden=(Warden){.active=1,.state=(WardenState)saved->state,
        .headingToExit=!!saved->headingToExit,.passCuePlayed=!!saved->passCuePlayed,
        .blockCount=saved->blockCount,.x=saved->x,.y=saved->y,.tx=saved->tx,.ty=saved->ty,
        .facing=saved->facing,.blockT=saved->blockT,.coolT=saved->coolT,
        .stateT=saved->stateT,.spotT=saved->spotT,.lastX=saved->x,.lastY=saved->y};
    wdBfsBuild();
    return 1;
}

int WardenWatching(void) {
#ifndef CANITY_WEB
    const CoopSpecialActor*a=CoopSpecialView(0);
    if(a){const CoopWorldState*w=CoopWorld();int pid=w->localView.localPlayerId;
        if((unsigned)pid>=4)return 0;
        const CoopPlayerState*p=&w->players[pid];
        return a->active&&(a->phase==2||a->phase==4)&&p->region==COOP_REGION_MAZE&&p->hiddenIn<0
               &&HasLOS(a->x,a->y,p->posX,p->posY)&&!SegmentInSmoke(a->x,a->y,p->posX,p->posY);}
#endif
    return warden.active && (warden.state==WD_CHASE || warden.state==WD_BLOCK) &&
        HasLOS(warden.x,warden.y,posX,posY);
}
int   WardenActive(void)  {const CoopSpecialActor*a=CoopSpecialView(0);if(a)return a->active; return warden.active; }
float WardenX(void)       {const CoopSpecialActor*a=CoopSpecialView(0);if(a)return a->x; return warden.x; }

float WardenSpeedNow(void)      { return WARDEN_SPEED; }
float WardenChaseSpeedNow(void) { return WARDEN_CHASE_SPEED; }

float WardenY(void)       {const CoopSpecialActor*a=CoopSpecialView(0);if(a)return a->y; return warden.y; }
static int TrialPassage(void){
    if (CanityRules256Active() && MonsterTierAtLeast(2) && warden.state == WD_BLOCK)
        return Pred256WardenInPassWindow(warden.blockT, 12.0f);
    return CurrentRunThreatTier()==2 && Plan20WardenGap(warden.blockT);
}
int   WardenBlocking(void){const CoopSpecialActor*a=CoopSpecialView(0);if(a)return a->active&&a->phase==4&&a->timer>0; return warden.state == WD_BLOCK && warden.blockT > 0.0f && !TrialPassage(); }

void WardenReset(void) {
    s_wardenLastCue=0;
    wdPBOK = 0;
    wdPBRebuildT = 0.0f;
    caughtOnFloor=0;
    footstepTime=0;
    /* Every spawn owns a fresh detection timer, cues and movement state. */
    memset(&warden, 0, sizeof(warden));
    warden.state = WD_PATROL;
}

void WardenWrenchImpact(float fromX, float fromY, float push, float stun, int isPerfect) {
    if (!warden.active) return;
    /* 13.3: Warden knockback is restrained (never cancels blockade or exit power conditions). */
    float cappedPush = fminf(push, isPerfect ? 1.8f : 1.0f);
    float dx = warden.x - fromX, dy = warden.y - fromY;
    float len = hypotf(dx, dy);
    if (len > 0.01f && cappedPush > 0.0f && warden.state != WD_BLOCK) {
        float ux = dx / len, uy = dy / len;
        for (int step = 4; step >= 1; step--) {
            float nx = warden.x + ux * cappedPush * (float)step / 4.0f;
            float ny = warden.y + uy * cappedPush * (float)step / 4.0f;
            if (!Blocked(nx, ny) && HasLOS(warden.x, warden.y, nx, ny)) {
                warden.x = nx;
                warden.y = ny;
                break;
            }
        }
    }
    if (isPerfect) {
        /* Neutralise imminent contact or scan windup without ending exit blockade. */
        warden.spotT = 0.0f;
        if (warden.state == WD_CHASE) warden.state = WD_LOST;
        if (evolution.actors[EVO_WARDEN].phase == 2 || evolution.actors[EVO_WARDEN].phase == 3) {
            evolution.actors[EVO_WARDEN].phase = 0;
            evolution.actors[EVO_WARDEN].timer = 0.0f;
            Pred256SetWardenScanning(0);
            Pred256ReleaseSpecial(EVO_WARDEN);
            EvolutionRelease(EVO_WARDEN);
        }
    } else if (stun >= 1.5f && warden.state == WD_CHASE) {
        warden.spotT = fmaxf(0.0f, warden.spotT - 0.8f);
    }
    if (CanityRules256Active())
        Pred256SetAction(EVO_WARDEN, PRED_ACT_STAGGER, fmaxf(0.6f, stun));
}

/* 通电之后才出现：站在配电箱旁边 */
void WardenSpawnIfPowered(void) {
    if(Sys256DailyActive(DAILY_TPL_LONE_CORRIDOR))return;
    int storyWarden=ProtocolStorySurvival() && protocolRun.story==3;
    if(protocolRun.story!=8 && !storyWarden && !CampaignWardenImmediate() && !MonsterEligible(SPAWN_WARDEN,currentLevel))return;




    if (!breakerOpen) return;
    if (!breaker.active) {
        /* v6 战役第 3 关：只要通电，不等 breaker.active 的防守计时 */
        if (protocolRun.story!=8 && !storyWarden && !CampaignWardenImmediate()) return;
    }
    if (warden.active) return;          /* v2.4.42：已经在了就别重置 */

    WardenReset();

    /* ===== v2.4.46 **改成出生在出口，不再出生在配电箱旁边** =====
       用户实测：「刚打开配电箱的时候应该刷新在出口，
       不然刷新在配电箱直接给我送走了」——
       配电箱旁边就是玩家，一出生 1 格内就被推开，属于设计事故。
       现在它一开始就站在出口（也就是它要守的地方）。 */

    /* ===== v2.4.43 **出生点确定性扫描（保留作为兜底）** =====
       原来用 60 次随机采样在配电箱周围 1.6 格找空地。
       可配电箱通常是**贴墙**放的，1.6 格半径内大部分方向都是墙，
       随机撞几次就全落空 → `if (!found) return;` → **守门人根本不出现**。
       （用户实测：「完全失效，一点作用没有」。）

       现在：
         ① 绕配电箱 16 个方向 × 3 个半径（1.2 / 1.8 / 2.6）逐个试
         ② 还不行就找配电箱**所在格的四邻空地**
         ③ 再不行就直接站在配电箱格上（贴脸也能用） */
    float ox = exitX, oy = exitY;
    int found = 0;

    for (int ring = 0; ring < 3 && !found; ring++) {
        float rad = 1.2f + (float)ring * 0.7f;
        for (int i = 0; i < 16 && !found; i++) {
            float a = (float)i * (6.28318f / 16.0f);
            float x = exitX + cosf(a) * rad;
            float y = exitY + sinf(a) * rad;
            if (x < 1.2f || y < 1.2f) continue;
            if (x > MAP_WIDTH - 1.2f || y > MAP_HEIGHT - 1.2f) continue;
            if (Blocked(x, y)||AirP6SpawnReserved(x,y)) continue;
            ox = x; oy = y; found = 1;
        }
    }
    if (!found) {
        int bx = (int)exitX, by = (int)exitY;
        static const int ddx[4] = { 1, -1, 0, 0 };
        static const int ddy[4] = { 0, 0, 1, -1 };
        for (int i = 0; i < 4 && !found; i++) {
            int nx = bx + ddx[i], ny = by + ddy[i];
            if (nx < 1 || ny < 1 || nx >= MAP_WIDTH - 1 || ny >= MAP_HEIGHT - 1) continue;
            if (worldMap[ny][nx] != 0 || AirP6SpawnReserved(nx+.5f,ny+.5f)) continue;
            ox = (float)nx + 0.5f;
            oy = (float)ny + 0.5f;
            found = 1;
        }
    }
    if (!found && AirP6External())return;
    if (!found) {
        ox = exitX;          /* 最后兜底：直接站在出口格 */
        oy = exitY;
        found = 1;
    }

    warden.x = ox;
    warden.y = oy;
    warden.tx = exitX;
    warden.ty = exitY;
    warden.headingToExit = 1;
    warden.state = WD_PATROL;
    warden.active = 1;
    warden.lastX = ox;
    warden.lastY = oy;
    wdBfsBuild();

    if(!CanityRules256Active()) {  BestiaryMarkSeen(BST_ID_WARDEN); BestiaryNoteFloor(BST_ID_WARDEN, currentLevel); }
    if (CanityRules256Active()) AudioPlayWorld(SFX_METAL_SCRAPE, warden.x, warden.y, .55f, 18, 2);
    AudioPlayWorld(SFX_STEP,warden.x,warden.y,.5f,10,2);
}

/* ===== v2.4.46 **把玩家送回「离出口最远的位置」** =====
   用户要求：传送回出生点的机制改为传送离出口最远的位置。
   原来硬编码 (2.5, 2.5) —— 那是地图左上角，跟出口在哪毫无关系，
   有时候把你传到离出口只有两步的地方，等于没惩罚。

   新做法：
     ① 遍历全图，找**空地格中心**里「离出口最远」的那个
     ② 用 BFS（wdB）的距离场 —— 用**走的步数**而不是直线距离，
        这样不会被「隔着一堵墙很近」骗到
     ③ 找不到就退回扫描直线距离最远的格

   不是死亡、不掉理智，只是把你搬到最远的地方。 */
static void SendPlayerToStart(void) {
    Sys256DossierCaughtActor(EVO_WARDEN);
    caughtOnFloor=1;




    float bestX = 2.5f, bestY = 2.5f;
    int bestD = -1;

    if (!wdB[0][0] && wdB[0][0] < 0) {
        /* 距离场可能是空表 —— 建一次 */
    }
    wdBfsBuild();

    for (int gy = 1; gy < MAP_HEIGHT - 1; gy++) {
        for (int gx = 1; gx < MAP_WIDTH - 1; gx++) {
            if (worldMap[gy][gx] != 0) continue;
            int d = wdB[gy][gx];
            if (d < 0) continue;                    /* 不可达，别传送过去 */
            if (d > bestD) {
                bestD = d;
                bestX = (float)gx + 0.5f;
                bestY = (float)gy + 0.5f;
            }
        }
    }

    /* 兜底：BFS 全是 -1 时，用直线距离找最远 */
    if (bestD < 0) {
        float farD2 = -1.0f;   /* 注意：不能用 far，那是 Windows 的老宏 */
        for (int gy = 1; gy < MAP_HEIGHT - 1; gy++) {
            for (int gx = 1; gx < MAP_WIDTH - 1; gx++) {
                if (worldMap[gy][gx] != 0) continue;
                float dx = (float)gx + 0.5f - exitX;
                float dy = (float)gy + 0.5f - exitY;
                float d2 = dx * dx + dy * dy;
                if (d2 > farD2) {
                    farD2 = d2;
                    bestX = (float)gx + 0.5f;
                    bestY = (float)gy + 0.5f;
                }
            }
        }
    }

    /* ============================================================
     * 修：**被传送走了，但游戏还以为你在藏身点里**
     * ------------------------------------------------------------
     * SendPlayerToStart 只改 posX/posY，没清 hiddenIn。
     * 于是人已经被扔到地图另一头，界面仍然是「躲在垃圾桶里」：
     *   · 视野是藏身点的视野（窄、暗）
     *   · 再交互的判定还挂在原来那个点上
     *   · 守卫/清道夫的「在藏身点里抓不到」保护还生效
     * 传送 = 强制离开藏身点，状态必须一起清。
     * ============================================================ */
    {


        if (hiddenIn >= 0) {
            hiddenIn = -1;
            uiDirty = 1;
        }
    }

    posX = bestX;
    posY = bestY;
    resetInputState = 1;
    AddHitFlash(0.6f);
    AddShake(0.22f, 0.18f);
    MonsterContactCue();
    (void)0; /* Enemy encounter narration removed. */
    (void)0; /* No encounter-toast timer. */
}

/* v2.4.54：调试用的 WardenStateName / WardenBlockT 已删除 */
/* v2.4.47：渲染层用 —— 追击中变红、失明中变白（没电形态） */
float WardenRenderHeading(void) {const CoopSpecialActor*a=CoopSpecialView(0);if(a)return a->heading; return warden.facing; }
int WardenChasing(void) {const CoopSpecialActor*a=CoopSpecialView(0);if(a)return a->active&&a->phase==2; return warden.state == WD_CHASE; }

/* 2026-11-03：HUD 倒计时用 —— 正在锁定中 / 还剩几秒 */
int WardenSpotting(void) {const CoopSpecialActor*a=CoopSpecialView(0);if(a)return a->active&&a->phase==1;
    if (!warden.active || warden.spotT <= 0.0f) return 0;
    return warden.spotT < wdSpotTimeNow();
}
float WardenSpotLeft(void) {const CoopSpecialActor*a=CoopSpecialView(0);if(a)return a->active&&a->phase==1?a->timer:0;
    if (!warden.active) return 0.0f;
    float left = wdSpotTimeNow() - warden.spotT;
    return left > 0.0f ? left : 0.0f;
}
float WardenSpotFrac(void) {
#ifndef CANITY_WEB
    const CoopSpecialActor*a=CoopSpecialView(0);if(a)return a->active&&a->phase==1?1-a->timer/CoopWardenWarnWindow():0;
#endif
    if (!warden.active) return 0.0f;
    float total = wdSpotTimeNow();
    if (total <= 0.0f) return 0.0f;
    float f = warden.spotT / total;
    return f < 0.0f ? 0.0f : (f > 1.0f ? 1.0f : f);
}
/* The same physical sensors admit initial lock and refresh a confirmed chase;
   only the contact test reads the live player without an optical/acoustic cue. */
static int WardenVisualCue(float *x,float *y){
    float dx=posX-warden.x,dy=posY-warden.y;
    float sight=(playerMoveSpeedNow>=WARDEN_SPRINT_SPEED?WARDEN_SIGHT_SPRINT:WARDEN_SIGHT_WALK)
                 +.35f*CurrentRunThreatTier();
    float dist=hypotf(dx,dy);
    if(hiddenIn<0 && playerMoveSpeedNow>WARDEN_MOVE_EPS && dist<sight &&
       dx*cosf(warden.facing)+dy*sinf(warden.facing)>=cosf(WARDEN_CONE_HALF)*dist &&
       HasLOS(warden.x,warden.y,posX,posY) && !SegmentInSmoke(warden.x,warden.y,posX,posY) &&
       !(CanityRules256Active() && Env256SightBlockedBySteamOrCurtain(warden.x,warden.y,posX,posY))){
        *x=posX;*y=posY;return 1;
    }
    return 0;
}
static int WardenAudibleCue(float *x,float *y){
    warden.hearNow=footstepTime>0?footstepRadius:0;
    if(warden.hearNow>0 && (CanityRules256Active() || !SegmentInSmoke(warden.x,warden.y,footstepX,footstepY)) &&
       Dist2(warden.x,warden.y,footstepX,footstepY)<warden.hearNow*warden.hearNow){
        SoundPropBuild(warden.x,warden.y);
        int steps=SoundPropCostAt(footstepX,footstepY);
        if(steps!=PROP_UNREACHABLE && steps<=warden.hearNow){
            *x=footstepX;*y=footstepY;return 1;
        }
    }
    return 0;
}
static int WardenCue(float *x,float *y){
    if(WardenVisualCue(x,y)){s_wardenLastCue=1;return 1;}
    if(WardenAudibleCue(x,y)){s_wardenLastCue=2;return 2;}
    return 0;
}
static int WardenCanTouchPlayer(void) {
    return hiddenIn<0 && VerticalContact(warden.x,warden.y,posX,posY) &&
           Dist2(posX, posY, warden.x, warden.y) < WARDEN_TOUCH_R * WARDEN_TOUCH_R &&
           HasLOS(warden.x, warden.y, posX, posY);
}

/* Private warden phases; keep the original short-circuit order. */
static int WardenPreflight(float dt) {

    {  if (trainingMode && !PracticeDrillActive256()) return 0; }
    if (!warden.active) return 0;





    if (warden.coolT > 0.0f) {
        warden.coolT -= dt;
        if (warden.coolT < 0.0f) warden.coolT = 0.0f;
    }

    /* ===== v2.4.51 **只有堵门才推人** =====
       用户反复反馈「存在堵门」—— 之前 CHASE 状态（追你）也会推人，
       而它追你的时候往往就在走廊里，一次推送 = 把你扔到地图另一头，
       在窄走廊里读起来就是"被它堵住过不去"。

       现在把两件事拆开：
         BLOCK  守在出口 → 你进出口范围 → 推回最远处（这是机制本体）
         CHASE  追上你   → **不传送**，只让你减速 40% 持续 4 秒
       这样它永远不会「堵住一条路」，只会「守住一个点」。 */
    if (warden.state == WD_BLOCK && !TrialPassage()) {
        if (WardenCanTouchPlayer()) {
            SendPlayerToStart();
            (void)0; /* No contact narration. */
            (void)0; /* No encounter-toast timer. */
            return 0;
        }
    }

    /* ============ 状态机 ============ */
    /* ---------- 站在烟里：立刻丢失目标 ----------
       和听声鬼「进烟就丢目标」保持一致。
       这是烟雾弹对守门人唯一能主动打断追捕的手段，
       没有它的话「被锁定 = 必被抓」，烟就是废的。 */
    {

        float heardX,heardY;
        int obscured=PointInSmoke(warden.x,warden.y);
        if(CanityRules256Active() && hiddenIn<0 && HasLOS(warden.x,warden.y,posX,posY))
            obscured|=SegmentInSmoke(warden.x,warden.y,posX,posY);
        if(obscured && (warden.state==WD_CHASE || warden.state==WD_RUSH) &&
           (!CanityRules256Active() || !WardenAudibleCue(&heardX,&heardY))) {
            if(CanityRules256Active() && s_wardenLastCue==1)
                Sys256DossierCounterActor(EVO_WARDEN,BST_COUNTER_SMOKE);
            s_wardenLastCue=0;
            warden.state = WD_PATROL;
            warden.stateT = 0.0f;
            warden.sightHold = 0.0f;
            (void)0; /* Enemy encounter narration removed. */
            (void)0; /* No encounter-toast timer. */
        }
    }


    return 1;
}

static int WardenTickState(float dt) {
    switch (warden.state) {

    /* ---------- 堵门：站在出口，计时 ---------- */
    case WD_BLOCK: {
        float before=warden.blockT;
        warden.blockT -= dt;
        if(CurrentRunThreatTier()==2 && Plan20PrototypeEnabled(P20_WARDEN_GAP) &&
           hiddenIn<0 && Dist2(posX,posY,warden.x,warden.y)<100 &&
           HasLOS(warden.x,warden.y,posX,posY)){
            int open=!warden.passCuePlayed && TrialPassage();
            int tell=before>8.5f && warden.blockT<=8.5f && warden.blockT>7;
            if(open || tell){
                if(open)warden.passCuePlayed=1;
                AudioPlayWorld(SFX_STEP,warden.x,warden.y,open?.65f:.35f,10,2);
                if(pickupMsgTimer<=0 || open){
                    pickupMsg=open?Tr("The warden steps aside: pass now.","守门人让开了，现在可通过。"):
                                   Tr("The warden shifts its weight.","守门人在调整重心。");
                    /* The notification must not outlast the trial's open interval. */
                    pickupMsgTimer=open?fminf(1.6f,warden.blockT-4.f):1.1f;uiDirty=1;
                }
            }
        }

        /* 玩家走进出口区域 → 送回起点 */
        float pdx = posX - exitX, pdy = posY - exitY;
        if (!protocolRun.story && !TrialPassage() &&
            pdx * pdx + pdy * pdy < WARDEN_EXIT_R * WARDEN_EXIT_R &&
            HasLOS(exitX, exitY, posX, posY)) {
            SendPlayerToStart();
            (void)0; /* Enemy encounter narration removed. */
            (void)0; /* No encounter-toast timer. */
        }

        if (warden.blockT <= 0.0f) {
            /* 解除 → 撤退（2.56 III+: 25s 再封冷却） */
            warden.blockT = 0.0f;
            warden.coolT = CanityRules256Active() ? 25.0f : WARDEN_COOLDOWN;
            warden.state = WD_RETREAT;
            if (CanityRules256Active()) {
                Pred256SetWardenScanning(0);
                Pred256ReleaseOwner(EVO_WARDEN);
                Pred256SetAction(EVO_WARDEN, PRED_ACT_DISENGAGE, 1.0f);
            }
            float dx = warden.x - exitX, dy = warden.y - exitY;
            float d = sqrtf(dx * dx + dy * dy);
            if (d < 0.01f) { dx = 1.0f; dy = 0.0f; d = 1.0f; }
            warden.tx = exitX + (dx / d) * WARDEN_RETREAT;
            warden.ty = exitY + (dy / d) * WARDEN_RETREAT;
        }
        return 0;
    }

    /* ---------- 撤退：走远，冷却 ---------- */
    case WD_RETREAT: {
        wdStepGradient(&warden.x, &warden.y, WARDEN_SPEED, dt, 1);

        /* 离出口够远了 → 回到巡逻 */
        float dx = warden.x - exitX, dy = warden.y - exitY;
        if (dx * dx + dy * dy >= WARDEN_RETREAT * WARDEN_RETREAT * 0.6f) {
            warden.state = WD_PATROL;
            warden.headingToExit = 1;
            warden.tx = exitX;
            warden.ty = exitY;
        }
        /* 巡逻端点也要更新一下，免得刚撤退完就往出口跑 */
        return 0;
    }

    /* ---------- 追击：5 秒内无代价直接看到你 ---------- */
    case WD_CHASE: {
        warden.stateT += dt;
        if (warden.stateT >= WARDEN_CHASE_TIME) {
            /* Stock 2.5.0 never assigns WD_RUSH. In the paired III test arms
             * an evaded chase can lead to the same existing bounded blockade.
             * Only the treatment opens its gap; all non-lab behavior is untouched. */
            int pair=CurrentRunThreatTier()==2 &&
                 (Plan20PrototypeEnabled(P20_WARDEN_GAP) || Plan20PrototypeEnabled(P20_WARDEN_CONTROL));
            warden.state = pair && warden.blockCount<WARDEN_MAX_BLOCKS ? WD_RUSH : WD_LOST;
            warden.stateT = 0.0f;
            (void)0; /* Enemy encounter narration removed. */
            (void)0; /* No encounter-toast timer. */
            AudioPlayWorld(SFX_STEP,warden.x,warden.y,.6f,10,2);
            return 0;
        }
        /* **追击**：走「从玩家出发的 BFS 梯度」，不是直线。
           原来用 AIMoveToward 直线 + 沿墙滑，墙角处会顶住不动。
           现在和清道夫同一套：隔房间也绕得过去。距离场 0.25 秒重建一次。 */
        float cx,cy;
        if(WardenCue(&cx,&cy)){
            if((int)cx!=(int)warden.tx || (int)cy!=(int)warden.ty)wdPBOK=0;
            warden.tx=cx;warden.ty=cy;
        }
        wdPBRebuildT -= dt;
        if (!wdPBOK || wdPBRebuildT <= 0.0f) {
            wdPBfsBuild();
            wdPBRebuildT = 0.25f;
        }
        float speed=fminf(MonsterMovementCap(),WARDEN_CHASE_SPEED*(EventBloodMoon()?1.10f:1));
        speed *= Tact256GlueSpeedMulFor(5, warden.x, warden.y);
        wdStepAlongPlayerBfs(&warden.x,&warden.y,speed,dt);
        {
            float fx = warden.tx - warden.x, fy = warden.ty - warden.y;
            if (fx * fx + fy * fy > 0.01f) warden.facing = atan2f(fy, fx);
        }
        /* v2.4.52 **抓到就传送回去**（恢复）
           上一版为了防"走廊堵路"把传送改成了减速，
           结果用户反馈「把我传送走的技能失效」——
           传送是守门人的核心威胁，不能拿掉。
           防堵路已经由「巡逻不推人 + 一局最多堵 2 次」解决了。 */
        {
            if (WardenCanTouchPlayer()) {
                SendPlayerToStart();
                (void)0; /* Enemy encounter narration removed. */
                (void)0; /* No encounter-toast timer. */
                warden.state = WD_LOST;      /* 抓住之后它也「泄力」5 秒 */
                warden.stateT = 0.0f;
            }
        }
        return 0;
    }

    /* ---------- 失明：5 秒，白模，重新开始 ---------- */
    case WD_LOST: {
        warden.stateT += dt;
        if (warden.stateT >= WARDEN_LOST_TIME) {
            warden.state = WD_PATROL;
            warden.stateT = 0.0f;
            warden.headingToExit = 1;
            warden.tx = exitX;
            warden.ty = exitY;
        }
        return 0;
    }

    /* ---------- 赶去出口：发现玩家之后 ---------- */
    case WD_RUSH: {
        float dx = exitX - warden.x, dy = exitY - warden.y;
        float d = sqrtf(dx * dx + dy * dy);

        if (d <= WARDEN_ARRIVE_EXIT) {
            /* v2.4.49：次数用完就不再堵，直接回去巡逻（避免卡关） */
            if (warden.blockCount >= WARDEN_MAX_BLOCKS) {
                warden.state = WD_PATROL;
                warden.stateT = 0.0f;
                warden.headingToExit = 0;
                warden.tx = exitX;
                warden.ty = exitY;
                return 0;
            }
            /* **真正站到位了才开计时** —— 这是修 bug① 的关键
               2.56 III+ 封锁者：单次 12 秒含 3 秒真实可通过窗口（[3.0..6.0]）。 */
            warden.state = WD_BLOCK;
            warden.blockCount++;
            warden.passCuePlayed=0;
            warden.blockT = CanityRules256Active()
                ? 12.0f
                : fminf(24,WARDEN_BLOCK_TIME+(MonsterTierAtLeast(2)?2:0));
            evolution.actors[EVO_WARDEN].flags&=~2u;evolution.actors[EVO_WARDEN].phase=0;
            if (CanityRules256Active()) Pred256SetAction(EVO_WARDEN, PRED_ACT_ALERT, 1.0f);
            PlaySfx(SFX_HEART, 0.8f);
            (void)0; /* Enemy encounter narration removed. */
            (void)0; /* No encounter-toast timer. */
            return 0;
        }
        wdStepGradient(&warden.x, &warden.y, WARDEN_RUSH_SPEED, dt, 0);
        return 0;
    }

    /* ---------- 巡逻 ---------- */
    case WD_PATROL:
    default: {
        break;
    }
    }

    /* ============ 感知：**视野锥** ============ */

    return 1;
}

static int WardenObservePlayer(float dt) {
    if((evolution.actors[EVO_WARDEN].flags&8u) && evolution.actors[EVO_WARDEN].signal>0)return 1;
    if (warden.coolT <= 0.0f) {
           /* 视野半径 / 听觉半径都按它分档 */
        float cueX=0,cueY=0;
        int noticed=WardenCue(&cueX,&cueY);
        if (noticed) {
            warden.sightHold = 0.0f;          /* 旧字段保留但不再当计时用 */
            warden.spotT += dt;
        } else {
            warden.sightHold = 0.0f;
            static const float fade[]={3.5f,3.f,2.5f,2.f};
            warden.spotT=fmaxf(0,warden.spotT-dt*fade[CurrentRunThreatTier()]);
        }
        { float spotMax = wdSpotTimeNow();
          if (warden.spotT > spotMax) warden.spotT = spotMax; }

        if (warden.spotT >= wdSpotTimeNow()) {
            warden.sightHold = 0.0f;
            warden.spotT = 0.0f;
            /* ============================================================
             * 发现玩家 → **WD_CHASE（追）+ WD_RUSH（堵门）两层状态**
             * ------------------------------------------------------------
             * 上一轮我把这里改成了纯 WD_RUSH，结果守门人只剩「走去出口」
             * 一种行为 —— 用户反馈「失去双心态」。
             *
             * 现在恢复两层：
             *   ① 立刻进 WD_CHASE：贴着你走，抓到就送回起点
             *   ② WD_CHASE 5 秒后自然转 WD_LOST，再回 PATROL
             *   ③ 追不到就按原设计去出口堵（WD_RUSH 仍在别处生效）
             *
             * 会"从老远扑过来"的根因是**视野 8 格**（文档写 3/6），
             * 那个已经改成按文档取值了，所以追是追，但不会隔着半张图锁人。
             * ============================================================ */
            warden.tx=cueX;warden.ty=cueY;wdPBOK=0;
            warden.state = WD_CHASE;
            UiThreatNotice(2);
            {   /* 锁定完成时把脸转过来，视觉上"他终于盯上你了" */
                float fdx = cueX - warden.x, fdy = cueY - warden.y;
                if (fdx * fdx + fdy * fdy > 0.01f) warden.facing = atan2f(fdy, fdx);
            }
            /* v2.4-beta B02：低频吼叫来自守门人所在方向 ——
               这是"它在哪边"最重要的听觉线索，比看见更早。 */
            { 
              AudioPlayWorld(SFX_WARDEN, warden.x, warden.y, 1.0f, 26.0f, 3); }          /* ← 直接进入 5 秒追击 */
            warden.stateT = 0.0f;
            PlaySfx(SFX_HEART, 0.85f);
            (void)0; /* Enemy encounter narration removed. */
            (void)0; /* No encounter-toast timer. */
            return 0;
        }
    }

    /* ==================================================================
     * 2026-11-07（v2.4.2）：**巡逻改成"路点制"**
     * ------------------------------------------------------------------
     * 实测（tools/warden_probe.c，60 秒）：沿 BFS 梯度走时，
     * 守门人只在离出口 1.2~2.5 格之间打转，始终离不开出口 ——
     * 这一层的距离场在它附近只爬到深度 3，梯度到顶就没方向了。
     *
     * 用户看到的就是「守在出口附近不动」。
     *
     * 现在：巡逻不再依赖距离场坡度，改成**自己挑路点**：
     *   · 在出口周围 4~8 格随机找一个可站、且和当前位置有视线的格子
     *   · 走过去；到达 / 卡住超过 3 秒 / 超过 8 秒 → 换一个
     * 路点用 wdStepToward（自带贴墙滑），所以不会再"站在死点不动"。
     * ================================================================== */
    
    return 1;
}

static int WardenSteerToTarget(float dt) {
{
        int cx2 = (int)warden.x, cy2 = (int)warden.y;
        float wdx = warden.tx - warden.x, wdy = warden.ty - warden.y;
        int arrived = (wdx * wdx + wdy * wdy) < 0.30f;

        warden.stateT += dt;
        if (warden.tx == 0.0f && warden.ty == 0.0f) arrived = 1;

        if (arrived || warden.stateT > 8.0f) {
            int tries;
            int ok = 0;
            for (tries = 0; tries < 24 && !ok; tries++) {
                float ang = (float)((DailyCandidateSimRandom() % 360) * 3.14159265f / 180.0f);
                float rad = 4.0f + (float)(DailyCandidateSimRandom() % 40) * 0.1f;   /* 4.0 ~ 7.9 格 */
                int nx = (int)(exitX + cosf(ang) * rad);
                int ny = (int)(exitY + sinf(ang) * rad);
                float tx2, ty2;
                if (nx < 1 || ny < 1 || nx >= MAP_WIDTH - 1 || ny >= MAP_HEIGHT - 1) continue;
                if (worldMap[ny][nx] != 0) continue;
                tx2 = (float)nx + 0.5f;
                ty2 = (float)ny + 0.5f;
                if (!HasLOS(warden.x, warden.y, tx2, ty2)) continue;
                warden.tx = tx2;
                warden.ty = ty2;
                ok = 1;
            }
            if (!ok) {
                /* 找不到就沿着"远离出口"的方向硬走一格的位置 */
                warden.tx = exitX + (warden.x - exitX) * 1.5f;
                warden.ty = exitY + (warden.y - exitY) * 1.5f;
            }
            warden.stateT = 0.0f;
        }

        {
            float ox3 = warden.x, oy3 = warden.y;
            wdStepToward(&warden.x, &warden.y, warden.tx, warden.ty,
                         WARDEN_SPEED, dt);
            if (warden.x == ox3 && warden.y == oy3) {
                s_patrolStall += dt;
                if (s_patrolStall > 1.0f) {     /* 卡住就立刻换路点 */
                    warden.tx = 0.0f;
                    warden.ty = 0.0f;
                    s_patrolStall = 0.0f;
                }
            } else {
                s_patrolStall = 0.0f;
                {
                    float mvx3 = warden.x - ox3, mvy3 = warden.y - oy3;
                    if (mvx3 * mvx3 + mvy3 * mvy3 > 1e-6f)
                        warden.facing = atan2f(mvy3, mvx3);
                }
            }
            (void)cx2; (void)cy2;
        }
        return 0;
    }

    /* ============ 巡逻：**沿 BFS 梯度在出口 6~8 步之间来回** ============
       v2.4.51 重写。之前的问题：
         · 「往外走」用的是 AIMoveToward 直冲一个乘法算出来的点
           （exitX + (w.x-exitX)*3.0f），这个点可能算到墙里 ——
           目标进墙 → 它永远到不了 → 原地蹭墙，看着像"路径有问题"
         · 两个方向只有回家那一段走梯度

       现在两个方向都走梯度：
         出去  wdStepGradient(climb=1)   沿距离场往"离出口更远"爬
         回来  wdStepGradient(climb=0)   沿距离场往"离出口更近"降
       没有目标坐标，也就不存在"目标点进墙"这种问题。 */
    
    return 1;
}

static int WardenPatrol(float dt) {
{
        int wcx = (int)warden.x, wcy = (int)warden.y;
        int st = (wcx >= 0 && wcy >= 0 && wcx < MAP_WIDTH && wcy < MAP_HEIGHT)
                 ? wdB[wcy][wcx] : -1;

        if (st < 0) {
            /* 掉出距离场（极少见）→ 重建，并往出口挪一步 */
            wdBfsBuild();
            wdStepToward(&warden.x, &warden.y, exitX, exitY, WARDEN_SPEED, dt);
            return 0;
        }

        /* ============================================================
         * 掉头阈值按关卡深度自适应（见 wdMaxDepth 的注释）
         *   目标行程 = min(7, maxDepth-1)，但不低于 3 ——
         *   出口在浅袋子里时也能走出一段可见的距离。
         * ============================================================ */
        int turnAt = wdMaxDepth - 1;
        if (turnAt > 7) turnAt = 7;
        if (turnAt < 3) turnAt = 3;
        if (turnAt > wdMaxDepth) turnAt = wdMaxDepth;

        if (!warden.headingToExit && st >= turnAt) warden.headingToExit = 1;
        if (warden.headingToExit  && st <= 1)      warden.headingToExit = 0;

        /* 兜底：距离场太浅（<3 格）时梯度几乎没有坡度，
           直接朝"最远格"走，保证它一定在动。 */
        if (wdMaxDepth > 0 && wdMaxDepth <= 3) {
            float ox2 = warden.x, oy2 = warden.y;
            float ttx = (float)wdFarX + 0.5f, tty = (float)wdFarY + 0.5f;
            float ddx = ttx - warden.x, ddy = tty - warden.y;
            if (ddx * ddx + ddy * ddy < 0.36f) {
                warden.headingToExit = !warden.headingToExit;
                ttx = exitX; tty = exitY;
            }
            wdStepToward(&warden.x, &warden.y, ttx, tty, WARDEN_SPEED, dt);
            if (warden.x != ox2 || warden.y != oy2) {
                float mvx2 = warden.x - ox2, mvy2 = warden.y - oy2;
                if (mvx2 * mvx2 + mvy2 * mvy2 > 1e-6f) warden.facing = atan2f(mvy2, mvx2);
            }
            return 0;
        }

        /* ============================================================
         * 2026-11-07（v2.4.2）：**"站在出口不动"的真根因**
         * ------------------------------------------------------------
         * 实测（tools/warden_probe.c，60 秒）：它只在离出口 1.2~2.5 格
         * 之间活动，最后**固定停在 2.36 格不动**。
         *
         * 原因：梯度爬到"这个方向上的局部最高点"后 wdStepGradient 直接
         * return（没有更深的邻格），而掉头条件是 st >= turnAt ——
         * 局部最高点的深度可能**永远达不到** turnAt（比如那个方向只深到 3），
         * 于是它既不前进也不掉头，就那么站着。
         *
         * 现在用返回值兜住这个"死点"：
         *   · 没挪动 → 立刻掉头
         *   · 连续 1.2 秒还是没挪动 → 强制朝一个随机可走邻格迈一步
         *     （保证它一定在动，不靠坡度）
         * ============================================================ */
        float oldX = warden.x, oldY = warden.y;
        int moved = wdStepGradient(&warden.x, &warden.y, WARDEN_SPEED, dt,
                                   warden.headingToExit ? 0 : 1);
        if (!moved) {
            warden.headingToExit = !warden.headingToExit;
            s_patrolStall += dt;
            if (s_patrolStall > 1.2f) {
                /* 强制走一格：挑第一个可走的邻格，直接推过去一点 */
                static const int fx4[4] = { 1, -1, 0, 0 };
                static const int fy4[4] = { 0, 0, 1, -1 };
                int k, start = (int)(g_timeSec * 7.0f) & 3;
                for (k = 0; k < 4; k++) {
                    int d4 = (start + k) & 3;
                    int nx = (int)warden.x + fx4[d4];
                    int ny = (int)warden.y + fy4[d4];
                    if (nx < 1 || ny < 1 || nx >= MAP_WIDTH - 1 || ny >= MAP_HEIGHT - 1) continue;
                    if (worldMap[ny][nx]) continue;
                    wdStepToward(&warden.x, &warden.y,
                                 (float)nx + 0.5f, (float)ny + 0.5f,
                                 WARDEN_SPEED, dt * 3.0f);
                    break;
                }
                s_patrolStall = 0.0f;
            }
        } else {
            s_patrolStall = 0.0f;
        }

        /* 朝向跟着位移走 —— 视野锥靠它 */
        float mvx = warden.x - oldX, mvy = warden.y - oldY;
        if (mvx * mvx + mvy * mvy > 1e-6f) warden.facing = atan2f(mvy, mvx);
    }

    return 1;
}

/* Evolution only extends patrol/block; base navigation and block count stay authoritative. */
static int WardenEvolution(float dt) {
    EvoActor *a = &evolution.actors[EVO_WARDEN];
    if (!MonsterTierAtLeast(1)) {
        a->phase = 0;
        return 0;
    }
    if (warden.state != WD_BLOCK && a->phase >= 2) {
        a->phase = 0;
        if (CanityRules256Active()) Pred256SetWardenScanning(0);
        EvolutionRelease(EVO_WARDEN);
    }
    if (warden.state != WD_PATROL && a->phase == 1)
        a->phase = 0;
    if ((a->flags & 8u) && a->signal > 0) {
        a->phase = 0;
        if (CanityRules256Active()) {
            Pred256SetWardenScanning(0);
            Pred256SetAction(EVO_WARDEN, PRED_ACT_STAGGER, a->signal);
        }
        EvolutionRelease(EVO_WARDEN);
        return warden.state == WD_PATROL;
    }
    a->flags &= ~8u;
    if (a->phase == 1) {
        a->timer -= dt;
        warden.facing = a->aimX + (.45f - a->timer) * 1.16355f;
        if (CanityRules256Active()) Pred256SetAction(EVO_WARDEN, PRED_ACT_SENSE, 0.9f);
        if (a->timer <= 0) {
            a->phase = 0;
            warden.facing = a->aimX;
        }
        return 1;
    }
    int moving = playerMoveSpeedNow > WARDEN_MOVE_EPS && hiddenIn < 0 && !playerInSafe;
    float dx = posX - warden.x, dy = posY - warden.y, d2 = dx * dx + dy * dy;
    /* 2.56 IV-tier Judge: 1.5s windup (phase 2) -> 2.5s active scan (phase 3) -> 3.0s recovery (phase 4), 25s cd. */
    if (CanityRules256Active()) {
        if (a->phase == 2) {
            a->timer -= dt;
            a->signal = fmaxf(0.15f, a->timer / 1.5f);
            Pred256SetAction(EVO_WARDEN, PRED_ACT_TIER4_SPECIAL, 1.5f);
            if (a->timer <= 0.0f) {
                a->phase = 3;
                a->timer = 2.5f;
                a->signal = 1.0f;
                Pred256SetWardenScanning(1);
                AudioPlayWorld(SFX_HUM, warden.x, warden.y, 0.7f, 14.0f, 3);
            }
            return 0;
        }
        if (a->phase == 3) {
            a->timer -= dt;
            a->signal = fmaxf(0.2f, a->timer / 2.5f);
            Pred256SetWardenScanning(1);
            Pred256SetAction(EVO_WARDEN, PRED_ACT_ATTACK, 2.5f);
            /* Only penalises body displacement; turning view, turning off light or hiding behind wall/smoke stays safe. */
            if (moving && d2 <= 49.0f && d2 > 0.01f &&
                VerticalContact(warden.x,warden.y,posX,posY) && HasLOS(warden.x, warden.y, posX, posY) &&
                !SegmentInSmoke(warden.x, warden.y, posX, posY)) {
                PlayerSpendStamina(12.0f * dt);
            }
            if (a->timer <= 0.0f) {
                Pred256SetWardenScanning(0);
                a->phase = 4;
                a->timer = 3.0f;
                a->cooldown = 25.0f;
                Pred256SetAction(EVO_WARDEN, PRED_ACT_WHIFF, 3.0f);
                EvolutionRelease(EVO_WARDEN);
            }
            return 0;
        }
        if (a->phase == 4) {
            a->timer -= dt;
            if (a->timer <= 0.0f) a->phase = 0;
            return 0;
        }
        if (warden.state == WD_BLOCK && MonsterTierAtLeast(3) && a->cooldown <= 0.0f &&
            !(a->flags & 2u) && d2 > 0.01f && d2 <= 49.0f &&
            VerticalContact(warden.x,warden.y,posX,posY) && HasLOS(warden.x, warden.y, posX, posY) &&
            !SegmentInSmoke(warden.x, warden.y, posX, posY) &&
            !ControlActive() &&
            EvolutionPermit(EVO_WARDEN, warden.x, warden.y, 4.2f)) {
            float len = sqrtf(d2);
            a->aimX = dx / len;
            a->aimY = dy / len;
            a->flags |= 2u;
            a->phase = 2;
            a->timer = 1.5f;
            a->signal = 1.0f;
            Pred256SetAction(EVO_WARDEN, PRED_ACT_TIER4_SPECIAL, 1.5f);
            AudioPlayWorld(SFX_WARDEN, warden.x, warden.y, .75f, 14, 3);
        }
        return 0;
    }
    if (a->phase == 2 && !EvolutionPermit(EVO_WARDEN, warden.x, warden.y, 1.8f)) {
        a->phase = 0;
        return 0;
    }
    if (a->phase == 2) {
        a->timer -= dt;
        a->signal = fmaxf(.1f, a->timer);
        if (a->timer <= 0) {
            float len = sqrtf(d2);
            if (moving && d2 <= 49 && len > .01f && (dx * a->aimX + dy * a->aimY) / len > .9f &&
                VerticalContact(warden.x,warden.y,posX,posY) && HasLOS(warden.x, warden.y, posX, posY) &&
                !SegmentInSmoke(warden.x, warden.y, posX, posY))
                PlayerSpendStamina(10);
            a->phase = 0;
            EvolutionRelease(EVO_WARDEN);
        }
        return 0;
    }
    if (warden.state == WD_BLOCK && MonsterTierAtLeast(3) && !(a->flags & 2u) && moving &&
        d2 > .01f && d2 <= 49 && VerticalContact(warden.x,warden.y,posX,posY) && HasLOS(warden.x, warden.y, posX, posY) &&
        !SegmentInSmoke(warden.x, warden.y, posX, posY) &&
        EvolutionPermit(EVO_WARDEN, warden.x, warden.y, 1.8f)) {
        float len = sqrtf(d2);
        a->aimX = dx / len;
        a->aimY = dy / len;
        a->flags |= 2;
        a->phase = 2;
        a->timer = 1.2f;
        a->signal = 1.2f;
        AudioPlayWorld(SFX_WARDEN, warden.x, warden.y, .7f, 12, 3);
    }
    return 0;
}

void UpdateWarden(float dt) {
    if(EnvCart260Frozen(8))return;
    footstepTime=fmaxf(0,footstepTime-dt);
    if (!WardenPreflight(dt)) return;
    int heading=warden.headingToExit;
    int hold=WardenEvolution(dt);
    if (!WardenTickState(dt)) return;
    if (!WardenObservePlayer(dt)) return;
    if(hold)return;
    if (!WardenSteerToTarget(dt)) return;
    (void)WardenPatrol(dt);
    EvoActor* a=&evolution.actors[EVO_WARDEN];
    if(warden.state==WD_PATROL && heading!=warden.headingToExit && MonsterTierAtLeast(1) && a->cooldown<=0){a->phase=1;a->timer=.9f;a->aimX=warden.facing;a->cooldown=20;a->signal=.9f;AudioPlayWorld(SFX_STEP,warden.x,warden.y,.55f,10,2);AudioPlayWorld(SFX_ECHO,warden.x,warden.y,.25f,10,1);}

}


/* 训练营用 —— 强制摆到指定位置当标本 */

void WardenCart260(float x,float y,float duration){
    if(!warden.active)return;
    warden.x=x;warden.y=y;if(duration>0)Pred256SetAction(EVO_WARDEN,PRED_ACT_STAGGER,duration);
}

/* A collapsed floor is a proposal until its map and actor anchors pass. */
void CollapseWardenState(int restore){
    static struct {Warden warden;float s_patrolStall;float footstepX;float footstepY;float footstepRadius;float footstepTime;int caughtOnFloor;int s_wardenLastCue;} snap;
    if(!restore){snap.warden=warden;snap.s_patrolStall=s_patrolStall;snap.footstepX=footstepX;snap.footstepY=footstepY;snap.footstepRadius=footstepRadius;snap.footstepTime=footstepTime;snap.caughtOnFloor=caughtOnFloor;snap.s_wardenLastCue=s_wardenLastCue;return;}
    warden=snap.warden;s_patrolStall=snap.s_patrolStall;footstepX=snap.footstepX;footstepY=snap.footstepY;footstepRadius=snap.footstepRadius;footstepTime=snap.footstepTime;caughtOnFloor=snap.caughtOnFloor;s_wardenLastCue=snap.s_wardenLastCue;wdPBOK=0;wdPBRebuildT=0;if(warden.active)wdBfsBuild();
}

extern int CollapseCandidatePosition(float *x,float *y);
int CollapseWardenRelocate(void){
    if(!warden.active)return 1;
    if(!CollapseCandidatePosition(&warden.x,&warden.y))return 0;
    warden.lastX=warden.x;warden.lastY=warden.y;wdPBOK=0;wdPBRebuildT=0;if(Blocked(warden.tx,warden.ty)){warden.tx=warden.x;warden.ty=warden.y;}wdBfsBuild();
    return 1;
}

#ifdef _WIN32
#include "network/net_room_image.h"
/* Mutable room-owned simulation state; do not include OS handles or profiles. */
void RoomFields_warden(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(caughtOnFloor); FIELD(footstepRadius); FIELD(footstepTime); FIELD(footstepX);
    FIELD(footstepY); FIELD(s_patrolStall); FIELD(s_wardenLastCue); FIELD(warden);
    FIELD(wdB); FIELD(wdMaxDepth); FIELD(wdPB); FIELD(wdPBOK);
    FIELD(wdPBRebuildT);
#undef FIELD
}
#endif
