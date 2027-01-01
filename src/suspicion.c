#include "vertical258.h"
#include "config_256.h"
#include "predatory_256.h"
#include "monster_evolution.h"
#include "threat_tier.h"
#include "tactical_tools.h"
/*
 * Canity — 可疑点系统（v7 新模块）
 *
 * 为什么需要它
 * ─────────────
 * 旧做法是 MakeNoise() 直接改 monster.state / tx / ty。
 * 问题：**所有噪音源抢同一个字段，谁后写谁赢**。
 *      · 玩家边走边搜，噪音不断刷新目标 → 玩偶的叫声刚设好就被顶掉
 *      · 这就是「发出声音的玩偶不能吸引听声怪」的根源
 *      · 而且每加一只新怪就要改一次 MakeNoise，越加越乱
 *
 * 新做法：噪音 → 写进这张表；怪 → 自己从表里挑。
 * 多个噪音源可以**共存**，怪按 strength 自己选最强的那个。
 *
 * 加新怪时只需要写「它读哪种 source」，不用碰 MakeNoise。
 */
#include "state.h"   /* v8: 走统一的全局状态入口 */
#include "sound_propagation.h"
#include "common.h"
#include "entity.h"
#include "world_api.h"
#include "suspicion.h"
#include "airlock.h"

SuspicionPoint susp[SUSP_MAX];
int suspWriteCursor = 0;
/* Live acoustic modifiers never change frozen SuspicionPoint/save layout. */
static float capRadius[SUSP_MAX];
static int emitterId[SUSP_MAX];

void SuspicionReset(void) {
    for (int i = 0; i < SUSP_MAX; i++) {
        capRadius[i]=0; emitterId[i]=-1;
        susp[i].x = 0.0f;
        susp[i].y = 0.0f;
        susp[i].strength = 0.0f;
        susp[i].decay = 0.0f;
        susp[i].ttl = 0.0f;
        susp[i].source = -1;
    }
    suspWriteCursor = 0;
}

/*
 * 写一个可疑点。
 * 同源且距离很近的点会**合并**（取更高强度、更长寿），
 * 避免玩家连续走路时把 12 个槽位瞬间塞满。
 */
static int ClueOnFloor(float x, float y) {
    return x >= 0.0f && y >= 0.0f && x < MAP_WIDTH && y < MAP_HEIGHT &&
           !worldMap[(int)y][(int)x];
}
void SuspicionAddBounded(float x, float y, float strength, float decay, float ttl, int source,float radius,int emitter) {
    if (strength <= 0.0f || ttl <= 0.0f) return;

    /* ① 先找同源且 2 格内的旧点，合并 */
    for (int i = 0; i < SUSP_MAX; i++) {
        if (capRadius[i]!=radius || (radius>0 && (emitterId[i]!=emitter || Dist2(x,y,susp[i].x,susp[i].y)>.04f))) continue;
        if (susp[i].source != source || susp[i].strength <= 0.0f) continue;
        float dx = susp[i].x - x, dy = susp[i].y - y;
        if (dx * dx + dy * dy > 4.0f) continue;
        const float midX = (susp[i].x + x) * 0.5f, midY = (susp[i].y + y) * 0.5f;
        /* Sound clues on different sides of a wall have distinct destinations. */
        if (!ClueOnFloor(x, y) || !ClueOnFloor(susp[i].x, susp[i].y) ||
            !ClueOnFloor(midX, midY) || !HasLOS(susp[i].x, susp[i].y, x, y)) continue;
        susp[i].x = source==SUSP_WALK?x:midX;
        susp[i].y = source==SUSP_WALK?y:midY;
        if (strength > susp[i].strength) susp[i].strength = strength;
        if (ttl > susp[i].ttl) susp[i].ttl = ttl;
        if (decay < susp[i].decay) susp[i].decay = decay;
        EvolutionSoundIssued(i);
        return;
    }

    /* ② 找空槽 */
    int slot = -1;
    for (int i = 0; i < SUSP_MAX; i++) {
        if (susp[i].strength <= 0.0f) { slot = i; break; }
    }
    /* ③ 没空槽 → 顶掉最弱的那条（环形游标保证不会总顶同一个） */
    if (slot < 0) {
        int weakest = 0;
        for (int i = 1; i < SUSP_MAX; i++)
            if (susp[i].strength < susp[weakest].strength) weakest = i;
        if (susp[weakest].strength > strength) return;   /* 新的比最弱的还弱，丢掉 */
        slot = weakest;
    }

    capRadius[slot]=radius; emitterId[slot]=emitter;
    susp[slot].x = x;
    susp[slot].y = y;
    susp[slot].strength = strength;
    susp[slot].decay = decay;
    susp[slot].ttl = ttl;
    susp[slot].source = source;
    EvolutionSoundIssued(slot);
}
void SuspicionAdd(float x,float y,float strength,float decay,float ttl,int source){
    SuspicionAddBounded(x,y,strength,decay,ttl,source,0,-1);
}

/*
 * 选一个最值得去的点。
 *   计分 = strength - 距离 * distPenalty
 * 这样「很近的弱线索」和「很远的强线索」都能被选中，
 * 而不是无脑选最强的那个（那样怪会一直跑来跑去）。
 */
int SuspicionBest(float fromX, float fromY, float distPenalty) {
    int best = -1;
    float bestScore = 0.0f;
    for (int i = 0; i < SUSP_MAX; i++) {
        if (susp[i].strength <= 0.0f) continue;
        float dx = susp[i].x - fromX, dy = susp[i].y - fromY;
        float d = sqrtf(dx * dx + dy * dy);
        float score = susp[i].strength - d * distPenalty;
        if (score > bestScore) {
            bestScore = score;
            best = i;
        }
    }
    return best;
}

/* 某个位置的探索点被「消费」了（怪到了，或玩家把它打散） */
/* ==================================================================
 * 2026-11-06（v2.4-beta B03）：带声学传播的挑点
 * ------------------------------------------------------------------
 * 和 SuspicionBest 的差别：
 *   · 距离 = 沿可通行路径的步数（BFS），不是直线
 *   · 强度 = strength × SoundReach(...)（隔墙会掉下来）
 *
 * 为什么要乘而不只是换距离：
 *   只换距离的话，绕墙的点"看起来更远"，但仍可能因为强度高被选中；
 *   乘上可达度之后，隔墙的脚步声**真的低于阈值** —— 玩家会明显感到
 *   "它没听见"。这正是 B03 想要的效果。
 *
 * 成本：每次调用一次 BFS（576 格）。调用点有 suspCool 节流，
 *   不会出现 120Hz 每帧跑 8 次的情况。
 * ================================================================ */
/* One acoustic flood per listener sample. A straight-line neighbour in a sealed
   room is not a destination, even when the ambience mixer plays a muffled cue. */
static float AcousticScore(int i,float x,float y,float radius,float penalty,float *eff,float *outReach){
    if(susp[i].strength<=0)return -1;
    int steps=SoundPropCostAt(susp[i].x,susp[i].y);
    if(steps==PROP_UNREACHABLE)return -1;
    float reach,dist=(float)steps;
    float dx=0,dy=0;
    int path=susp[i].source>=SUSP_PIPE?0:VHAudible(x,y,susp[i].x,susp[i].y,&dx,&dy);
    if(capRadius[i]>0){
        dist=fmaxf(dist,sqrtf(Dist2(x,y,susp[i].x,susp[i].y)));
        if(dist>capRadius[i])return -1;
        reach=1.f-.30f*dist/capRadius[i];
    }else if(path==1){
        float dz=VerticalHeight(x,y)-VerticalHeight(susp[i].x,susp[i].y);
        dist=sqrtf(dx*dx+dy*dy+dz*dz);
        float limit=susp[i].source==SUSP_DECOY?DECOY_SHOUT_R:radius;
        if(dist>=limit)return -1;
        reach=1.f-dist/limit;
    }else if(path==2 && dist>8){
        /* Only a strong impact may be heard through a single solid deck. */
        if(susp[i].strength<45)return -1;
        dist=2.f+hypotf(dx,dy);
        reach=.28f*fmaxf(0,1.f-dist/14.f);
    }else if(susp[i].source>=SUSP_PIPE && susp[i].source<=SUSP_REMOTE){
        /* The 18/26/28/30-cell device ranges refer to reachable acoustic paths.
           Unlike a footstep, an active siren remains intelligible at its edge. */
        const float ranges[]={18,26,28,30};
        const float limit=ranges[susp[i].source-SUSP_PIPE];
        dist=fmaxf(dist,sqrtf(Dist2(x,y,susp[i].x,susp[i].y)));
        if(dist>limit)return -1;
        reach=1.f-.32f*dist/limit;
    }else if(susp[i].source==SUSP_DECOY){
        float direct=sqrtf(Dist2(x,y,susp[i].x,susp[i].y));
        if(direct>=DECOY_SHOUT_R)return -1;
        /* Decoys are louder around bends, but cannot shortcut a winding hall. */
        float travel=fmaxf(direct,.65f*dist);
        if(travel>=DECOY_SHOUT_R)return -1;
        reach=1.f-.55f*travel/DECOY_SHOUT_R;
        dist=fminf(dist,DECOY_SHOUT_R);
    }else reach=SoundReachBuilt(x,y,susp[i].x,susp[i].y,radius);
    *eff=susp[i].strength*reach;
    *outReach=reach;
    return *eff-penalty*dist;
}
int SuspicionBestReach(float x,float y,float penalty,float radius,float *outReach){
    if(outReach)*outReach=0;
    if(radius<=.01f)return -1;
    SoundPropBuild(x,y);
    int best=-1;float bestScore=0;
    for(int i=0;i<SUSP_MAX;i++){
        float eff=0,reach=0,score=AcousticScore(i,x,y,radius,penalty,&eff,&reach);
        if(score>bestScore){best=i;bestScore=score;if(outReach)*outReach=reach;}
    }
    return best;
}
int SuspicionFreshAudibleForHunter(int hunterId,float x,float y,float radius,float threshold,
                                  unsigned afterEvent,int incumbent,int pursuing,int listening){
    int best=-1;float bestScore=0,current=0,dummy=0;
    SoundPropBuild(x,y);
    if(pursuing && (unsigned)incumbent<SUSP_MAX && evolution.soundIds[incumbent]==afterEvent)
        AcousticScore(incumbent,x,y,radius,.9f,&current,&dummy);
    for(int i=0;i<SUSP_MAX;i++){
        unsigned event=evolution.soundIds[i];
        if(hunterId>=0 && capRadius[i]>0 && emitterId[i]==hunterId)continue;
        if(!event || (afterEvent && (int32_t)(event-afterEvent)<=0))continue;
        if(susp[i].source==SUSP_SEEN || susp[i].source==SUSP_HIDE)continue;
        float eff=0,reach=0,score=AcousticScore(i,x,y,radius,.9f,&eff,&reach);
        /* Use the learned bait bias in actual acoustic selection, before
           committing the new cue. The incumbent remains a previously heard
           event, so it isn't retrospectively discounted. */
        if(hunterId>=0 && CanityRules256Active() && MonsterTierAtLeast(2) &&
           (susp[i].source==SUSP_THROW || susp[i].source==SUSP_DECOY)) {
            float before=eff;
            eff*=Pred256HunterBaitWeight(hunterId,susp[i].x,susp[i].y);
            score+=eff-before;
        }
        if(score<=0 || eff<=threshold || (listening && eff<=40.f))continue;
        /* A running trail can advance without being louder at each step.
           An unrelated weak footfall cannot instantly cancel a clear decoy. */
        if(pursuing && i!=incumbent && (unsigned)incumbent<SUSP_MAX &&
           (susp[incumbent].source==SUSP_DECOY || susp[incumbent].source!=susp[i].source) &&
           eff<current*1.12f)continue;
        if(score>bestScore || (score==bestScore && best>=0 &&
           (int32_t)(event-evolution.soundIds[best])>0)){bestScore=score;best=i;}
    }
    return best;
}
int SuspicionFreshAudible(float x,float y,float radius,float threshold,unsigned afterEvent,
                          int incumbent,int pursuing,int listening) {
    return SuspicionFreshAudibleForHunter(-1,x,y,radius,threshold,afterEvent,incumbent,pursuing,listening);
}
void SuspicionConsume(int idx) {
    if (idx < 0 || idx >= SUSP_MAX) return;
    susp[idx].strength = 0.0f;
    susp[idx].ttl = 0.0f;
    susp[idx].source = -1;
}

/* 把某个坐标附近的所有点清掉（扳手打散回声用） */
int SuspicionClearNear(float x, float y, float radius) {
    int n = 0;
    float r2 = radius * radius;
    for (int i = 0; i < SUSP_MAX; i++) {
        if (susp[i].strength <= 0.0f) continue;
        float dx = susp[i].x - x, dy = susp[i].y - y;
        if (dx * dx + dy * dy > r2) continue;
        SuspicionConsume(i);
        n++;
    }
    return n;
}

void SuspicionClearSourceAt(float x,float y,int source) {
    for(int i=0;i<SUSP_MAX;i++) {
        if(susp[i].source==source && Dist2(x,y,susp[i].x,susp[i].y)<.0001f)
            SuspicionConsume(i);
    }
}

void SuspicionTick(float dt) {
    for (int i = 0; i < SUSP_MAX; i++) {
        if (susp[i].strength <= 0.0f) continue;
        susp[i].ttl -= dt;
        susp[i].strength -= susp[i].decay * dt;
        if (susp[i].ttl <= 0.0f || susp[i].strength <= 0.0f) {
            susp[i].strength = 0.0f;
            susp[i].ttl = 0.0f;
            susp[i].source = -1;
        }
    }
}

/* 最强制高点（给 HUD / 调试用） */
int SuspicionStrongest(void) {
    int best = -1;
    float s = 0.0f;
    for (int i = 0; i < SUSP_MAX; i++) {
        if (susp[i].strength > s) { s = susp[i].strength; best = i; }
    }
    return best;
}

int SuspicionActiveCount(void) {
    int n = 0;
    for (int i = 0; i < SUSP_MAX; i++)
        if (susp[i].strength > 0.0f) n++;
    return n;
}

void CollapseSuspicionState(int restore){
    static SuspicionPoint points[SUSP_MAX];
    static float radii[SUSP_MAX];
    static int emitters[SUSP_MAX];
    if(!restore){memcpy(points,susp,sizeof points);memcpy(radii,capRadius,sizeof radii);memcpy(emitters,emitterId,sizeof emitters);}
    else {memcpy(susp,points,sizeof points);memcpy(capRadius,radii,sizeof radii);memcpy(emitterId,emitters,sizeof emitters);}
}

#ifdef _WIN32
#include "network/net_room_image.h"
void RoomFields_suspicion(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(susp); FIELD(suspWriteCursor); FIELD(capRadius); FIELD(emitterId);
#undef FIELD
}
#endif
