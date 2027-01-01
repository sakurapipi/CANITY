#include "airlock.h"
#include "plan20_prototypes.h"
#include "vertical258.h"
#include "system_256.h"
#include "training_drills_256.h"
#include "system_256.h"
#include "campaign_ops.h"
#include "daily_candidate.h"
#include "event_runtime.h"
#include "protocol.h"
#include "monster_evolution.h"
#include "threat_tier.h"
#include "config_256.h"
#include "predatory_256.h"
#include "tactical_256.h"
#include "environment_256.h"
#include "domain/rooms/barrier_view.h"
#include "tactical_tools.h"
/*
 * Canity — 实体层实现：玩家状态 / 状态效果 / 三种怪物 + 跳脸虫 QTE
 *
 * 代码从原 main.c 原样搬出，函数体未做任何逻辑改动。
 */
#include "difficulty.h"
#include "monster_rules.h"
#include "hush.h"
#include "room_theme.h"
#include "common.h"
#include "ai_steering.h"
#include "wallet.h"
#include "economy.h"
#include "bestiary.h"
#include "campaign.h"
#include "daily.h"
#include "events.h"
#include "item_effects.h"
#include "lang.h"
#include "run_stats.h"
#include "state.h"
#include "threat.h"
#include "sound_propagation.h"
#include "sound_event.h"
#include "music.h"
#include "entity.h"
#include "environment_effects_p1.h"
#include "control_effect.h"
/* v6：威胁值接口 */
float ThreatChaseBonus(void);
float ThreatSpawnAdvance(void);
float ThreatSpeedCap(void);
#include "suspicion.h"
#include "upgrade_run.h"
#include "bench.h"
#include "relics.h"
#include "weapons.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "map_rooms.h"
#include "present_api.h"
#include "skills.h"
#include "warden.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "render.h"
#include "audio.h"


float posX = 1.5f, posY = 1.5f;
float dirX = 1.0f, dirY = 0.0f;
float planeX = 0.0f, planeY = 0.66f;
float sanity = 100.0f;
static StatusFx g_fx[FX_COUNT];
static StatusFx hunterSlow;
static float scavSlowSeconds;
void ScavengerSlowClear(void){scavSlowSeconds=0;}
void ScavengerSlowApply(float seconds){if(isfinite(seconds)&&seconds>0)scavSlowSeconds=fminf(40.f,seconds);}
float ScavengerSlowRemaining(void){return scavSlowSeconds;}
void ScavengerSlowMigrate(void){
    /* Legacy saves used this shared channel exclusively for scavenger contact.
       The distinct hunter source was already separately persisted. */
    if(g_fx[FX_SLOW].remain>0 && fabsf(g_fx[FX_SLOW].strength-(.30f/.45f))<.001f){
        ScavengerSlowApply(g_fx[FX_SLOW].remain);
        g_fx[FX_SLOW]=(StatusFx){0};
    }
}


/* 效果强度总览：给 HUD 用。返回 0 表示没有该效果。 */
float FxStrength(int kind) {
    if (kind < 0 || kind >= FX_COUNT) return 0.0f;
    return kind==FX_SLOW?fmaxf(fmaxf(g_fx[kind].strength,hunterSlow.strength),scavSlowSeconds>0?.30f/.45f:0):g_fx[kind].strength;
}

StatusFx FxSnapshot(int kind,int hunterSource) {
    if(hunterSource)return hunterSlow;
    return kind>=0 && kind<FX_COUNT?g_fx[kind]:(StatusFx){0};
}

void ApplyHunterSlow(float strength,float duration) {
    if(!isfinite(strength) || !isfinite(duration) || strength<=0 || duration<=0)return;
    hunterSlow.strength=fmaxf(hunterSlow.strength,fminf(strength,1));
    hunterSlow.remain=fmaxf(hunterSlow.remain,duration);
}

/* 施加 / 刷新一个状态效果。
   新强度取「当前强度」与「新强度」的较大值 —— 寄生怪反复附着时
   不会把已有的强效果削弱掉。剩余时间取较大值。 */
void ApplyFx(int kind, float strength, float duration) {
    if (kind < 0 || kind >= FX_COUNT) return;
    if (strength < 0.0f) strength = 0.0f;
    if (strength > 1.0f) strength = 1.0f;
    if (g_fx[kind].strength < strength) g_fx[kind].strength = strength;
    if (g_fx[kind].remain < duration) g_fx[kind].remain = duration;
    /* 视野收窄要立刻生效 */
    if (kind == FX_BLIND) ApplyFov();
}

/* 推进所有效果的计时。到期归零。
   返回 1 表示某个效果的强度发生了变化 —— 调用方需要重算 FOV。
   用一个很小的 epsilon 判到期：浮点累加 1.0 秒后往往剩下 1e-7 这样的正数，
   直接判 `remain <= 0` 会让效果多活一帧。 */
int UpdateFx(float dt) {
    int changed = 0;
    for (int i = 0; i < FX_COUNT; i++) {
        if (g_fx[i].remain <= 0.0f) continue;
        float before = g_fx[i].strength;
        g_fx[i].remain -= dt;
        if (g_fx[i].remain <= 0.0001f) {
            g_fx[i].remain = 0.0f;
            g_fx[i].strength = 0.0f;
        }
        if (g_fx[i].strength != before) changed = 1;
    }
    if(hunterSlow.remain>0){
        hunterSlow.remain-=dt;
        if(hunterSlow.remain<=.0001f){hunterSlow=(StatusFx){0};changed=1;}
    }
    if(scavSlowSeconds>0){scavSlowSeconds=fmaxf(0,scavSlowSeconds-dt);if(scavSlowSeconds<=.0001f){scavSlowSeconds=0;changed=1;}}
    return changed;
}

/* 清除全部状态效果（换关、读档、死亡时调用） */
void ClearFx(void) {
    hunterSlow=(StatusFx){0};ScavengerSlowClear();
    for (int i = 0; i < FX_COUNT; i++) {
        g_fx[i].strength = 0.0f;
        g_fx[i].remain = 0.0f;
    }
}
Monster monHunters[MON_HUNTER_MAX];   /* 听声鬼：0=第一只 1=第二只 2=第三只 */
Monster lightBeasts[LIGHTBEAST_MAX];   /* 只看光（2026-11-06：两只） */
Monster parasite;   /* 复用 Monster 结构体（只需要位置和几个状态字段） */

/* QTE 运行时状态 */
int jumperPhase = JMP_IDLE;
float jumperTimer = 0.0f;     /* 当前阶段的倒计时 */
int jumperQteKey = 0;         /* 阶段二要按的键编号 */
int jumperResolved = 0;       /* 本次事件是否已结算（防止重复结算） */
/* 2026-11-06（用户要求）：一局累计出过几只（上限 JUMPER_MAX_PER_RUN）
   与失败后的"控制玩家"计时。 */
int   jumperSpawnedRun = 0;
/* 2026-11-06：连戳空格 —— 还剩几下、还剩多久 */
int   jumperMashLeft = 0;
float jumperMashTimer = 0.0f;
float jumperControlT   = 0.0f;
float jumperTrigger = -1.0f;  /* 本关什么时候触发（秒）；<0 = 本关不出现 */
float battery = 100.0f;          /* 0..100 */
int flashlightOn = 1;
float stamina = 100.0f;          /* 0..100 */
int sprinting = 0;
float staminaIdle = 0.0f;        /* 停止冲刺后的恢复延迟 */
/* ------------------------------------------------------------------ */
/* 难度曲线：全是纯函数，只吃层数，方便离线自检                        */
/* ------------------------------------------------------------------ */

/* 怪物速度随层数线性上升，但**永远慢于玩家走速 MOVE_SPEED**。
   玩家基础走速 2.0，怪最快 2.40 —— 你永远跑得掉，但「跑掉」的代价越来越大：
   走路完全静音，而翻找箱子会发出半径 8 的噪声，怪跑得快意味着
   「搜箱子」在深层更危险。压迫感来自空间被压缩，不是来自时间被砍短。

   modMul 是 HUNTED 词条的倍率（1.25）。它叠在层数曲线之后，
   最后统一夹到 MONSTER_SPEED_FINAL_MAX —— 这条夹取保证了
   「即使在最深的一层 + HUNTED，怪也不会跑得比玩家快」。 */
static float MonsterSpeedFor(int level, float base, float modMul) {
    if (level < 1) level = 1;
    if (!isfinite(base) || base < 0.0f) base = 0.0f;
    if (!isfinite(modMul) || modMul < 0.0f) modMul = 1.0f;
    float speed = base + MONSTER_SPEED_STEP * (float)(level - 1);
    if (speed > MONSTER_SPEED_MAX) speed = MONSTER_SPEED_MAX;
    /* Threat affects the result and its cap, instead of raising a cap after clipping. */
    speed = speed * modMul + ThreatEffective() * 0.008f;
    float cap = fminf(ThreatSpeedCap(),MonsterMovementCap());
    if (speed > cap) speed = cap;
    return speed;
}



/* v3.3 胶水：这个位置有没有粘胶区域。返回 1 = 踩到了。
   怪物和追光鬼共用 —— 胶水对两种追击者都有效，这是它值钱的地方。 */
/* v6：金币招怪 —— 速度倍数（实现见 game.c） */
float GoldSpeedMul(void);
float GoldHearMul(void);


/* 被抓后的无敌时间：深层收紧，让连续被抓不再是无解连击。
   第 6 层开始，每深一层减 0.1 秒，第 15 层触到下限 3.0 秒。 */
static float HitCooldownFor(int level) {
    float t;
    if (level < HIT_COOLDOWN_START_LEVEL) {
        t = HIT_COOLDOWN_BASE;
    } else {
        t = HIT_COOLDOWN_BASE - 0.1f * (float)(level - HIT_COOLDOWN_START_LEVEL + 1);
    }
    /* v6 第 ㊱ 轮：**THREAT 的第 5 项效果终于接上了**
       第 ③ 轮我在报告里写「五项效果全部接线」——
       实际上 ThreatCooldownDelta 一直是死代码。
       这是唯一一项影响"你多久能被抓第二次"的效果。 */
    {  t += ThreatCooldownDelta(); }
    if (t < HIT_COOLDOWN_MIN) t = HIT_COOLDOWN_MIN;
    if (t < 0.25f) t = 0.25f;          /* 硬下限：再强也不许贴脸连抓 */
    return t;
}

static int g_prev[MAP_HEIGHT][MAP_WIDTH];

/* 网格 BFS，填进 monster.path（不含起点） */
static void AimAlongRoute(Monster *m){
    if(m->pathIdx+1>=m->pathLen)return;
    RoomBarrierShape bs[ENV_WORLD_OBJ_MAX+1];int n=RoomBarriersForNavigation(bs);
    int lookAhead=m->pathIdx+6;
    if(lookAhead>=m->pathLen)lookAhead=m->pathLen-1;
    for(int i=lookAhead;i>m->pathIdx;i--){
        if(AiLaneClear(m->x,m->y,m->path[i][0]+.5f,m->path[i][1]+.5f) &&
           !RoomBarriersCutLane(bs,n,m->x,m->y,m->path[i][0]+.5f,m->path[i][1]+.5f)){
            m->pathIdx=i;return;
        }
    }
}

static int MonPathFor(Monster* m, int sx, int sy, int tx, int ty) {
    m->pathLen = 0;
    m->pathIdx = 0;
    if (sx < 1 || sy < 1 || sx >= MAP_WIDTH - 1 || sy >= MAP_HEIGHT - 1) return 0;
    if (tx < 1 || ty < 1 || tx >= MAP_WIDTH - 1 || ty >= MAP_HEIGHT - 1) return 0;
    if (worldMap[sy][sx] || worldMap[ty][tx] || PropBlocksAt(tx,ty)) return 0;
    int oldSX=sx,oldSY=sy;
    float goalX=(int)m->tx==tx&&(int)m->ty==ty?m->tx:tx+.5f;
    float goalY=(int)m->tx==tx&&(int)m->ty==ty?m->ty:ty+.5f;
    if(!AiAnchorCell(m->x,m->y,&sx,&sy)||!AiAnchorCell(goalX,goalY,&tx,&ty))return 0;
    int prefix=oldSX!=sx||oldSY!=sy;
    if(sx==tx&&sy==ty){
        if(prefix){m->path[0][0]=sx;m->path[0][1]=sy;m->pathLen=1;}
        return m->pathLen;
    }

    static int queue[MAP_WIDTH * MAP_HEIGHT];
    for (int y = 0; y < MAP_HEIGHT; y++)
        for (int x = 0; x < MAP_WIDTH; x++) g_prev[y][x] = -1;

    int head = 0, tail = 0;
    /* Bake only the few active discs into the field, not a fixture scan per tile. */
    RoomBarrierShape bs[ENV_WORLD_OBJ_MAX+1];int count=RoomBarriersForNavigation(bs);
    for(int k=0;k<count;k++)for(int y=(int)bs[k].y-1;y<=(int)bs[k].y+1;y++)
        for(int x=(int)bs[k].x-1;x<=(int)bs[k].x+1;x++)
            if(x>0&&y>0&&x<MAP_WIDTH-1&&y<MAP_HEIGHT-1&&
               RoomBarrierContains(&bs[k],x+.5f,y+.5f))g_prev[y][x]=-2;
    if(g_prev[ty][tx]==-2)return 0;
    queue[tail++] = sy * MAP_WIDTH + sx;
    g_prev[sy][sx] = sy * MAP_WIDTH + sx;

    const int dx[8] = {1,-1,0,0,1,-1,1,-1};
    const int dy[8] = {0,0,1,-1,1,1,-1,-1};
    while (head < tail) {
        int cur = queue[head++];
        int cx = cur % MAP_WIDTH, cy = cur / MAP_WIDTH;
        if (cx == tx && cy == ty) break;
        for (int k = 0; k < 8; k++) {
            int nx = cx + dx[k], ny = cy + dy[k];
            if (nx < 1 || ny < 1 || nx >= MAP_WIDTH - 1 || ny >= MAP_HEIGHT - 1) continue;
            if (worldMap[ny][nx] || PropBlocksAt(nx,ny)) continue;
            if (g_prev[ny][nx] != -1) continue;
            if(RoomBarrierNewLayout()&&RoomBarriersCutLane(bs,count,cx+.5f,cy+.5f,nx+.5f,ny+.5f))continue;
            if(k>=4 && (worldMap[ny][cx] || worldMap[cy][nx] ||
                       g_prev[ny][cx]==-2 || g_prev[cy][nx]==-2 ||
                       PropBlocksAt(cx,ny) || PropBlocksAt(nx,cy)))continue;
            g_prev[ny][nx] = cur;
            queue[tail++] = ny * MAP_WIDTH + nx;
        }
    }
    VHRoute((unsigned)head);
    if (g_prev[ty][tx] == -1) return 0;

    int origin=sy*MAP_WIDTH+sx,goal=ty*MAP_WIDTH+tx;
    int length=0;
    for (int cell=goal;cell!=origin;cell=g_prev[cell/MAP_WIDTH][cell%MAP_WIDTH]) ++length;
    int cell=goal;
    int limit=MON_MAXPATH-prefix;
    for (int excess=length-limit;excess>0;--excess)
        cell=g_prev[cell/MAP_WIDTH][cell%MAP_WIDTH];
    m->pathLen=(length<limit?length:limit)+prefix;
    for (int i=m->pathLen-1;i>=prefix;i--) {
        m->path[i][0]=cell%MAP_WIDTH;
        m->path[i][1]=cell/MAP_WIDTH;
        cell=g_prev[cell/MAP_WIDTH][cell%MAP_WIDTH];
    }
    if(prefix){m->path[0][0]=sx;m->path[0][1]=sy;}
    return m->pathLen;
}

/* 老的无参封装 MonPath() 已删除：它写死 &monster，
   曾让第 2/3 只听声鬼的路径全写进第一只，导致它们站着不动。
   现在统一走 MonPathFor(Monster*, ...)。 */

/* 把怪放到离玩家足够远的空格 */
/* ==================================================================
 * v2.4.93 **被抓的理智惩罚：递增档位**
 * ------------------------------------------------------------------
 * 用户要求：「每次被撞到，理智递减 —— 第一次 10%，第二次 15%，
 *            越减越多，封顶 40%。计数换层重置。」
 *
 * 为什么递增：固定扣 18 意味着"被抓一次和被抓五次一样疼"，
 * 玩家不会因为连续失误而真正感到压力。
 * 递增之后，"今天这层已经被抓三次了"本身就是压迫感。
 *
 * 为什么换层重置：整局累积会让前期小失误在深层变成必死。
 * 每层重新计数，深度惩罚靠层数本身（怪更快）来实现。
 * ================================================================ */
static int s_catchCountFloor = 0;

/* 看一眼本次会扣多少（不消耗档位） */
float CatchSanityPeek(void) {
    static const float tier[6] = { 10.0f, 15.0f, 21.0f, 28.0f, 36.0f, 40.0f };
    int i = s_catchCountFloor;
    if (i < 0) i = 0;
    if (i > 5) i = 5;
    return tier[i];
}

/* 真的被抓到一次 —— 档位 +1 */
void CatchCountBump(void) {
    MusicNotify(MUSIC_EVENT_CAUGHT);
    s_catchCountFloor++;
    if (s_catchCountFloor > 6) s_catchCountFloor = 6;
}

/* 换层重置 */
void CatchCountResetFloor(void) { s_catchCountFloor = 0; }

int CatchCountThisFloor(void) { return s_catchCountFloor; }

/* v6：**本局累计**被抓次数（上面那个每层清零，两个用途不同） */
static int s_catchCountRun = 0;
void CatchCountBumpRun(void)  { s_catchCountRun++; }
int  CatchCountThisRun(void)  { return s_catchCountRun; }
void CatchCountResetRun(void) { s_catchCountRun = 0; }
void CatchCountRestore(int run,int floor) {
    s_catchCountRun=run<0?0:run;
    s_catchCountFloor=floor<0?0:floor>6?6:floor;
}

static int SpawnOccupied(const Monster *self,float x,float y) {
    if(VerticalReserved((int)x,(int)y) || AirP6SpawnReserved(x,y))return 1;
    for(int i=0;i<MON_HUNTER_MAX;i++){
        const Monster *actor=&monHunters[i];
        if(actor!=self && actor->active && Dist2(x,y,actor->x,actor->y)<1)return 1;
    }
    for(int i=0;i<LIGHTBEAST_MAX;i++){
        const Monster *actor=&lightBeasts[i];
        if(actor!=self && actor->active && Dist2(x,y,actor->x,actor->y)<1)return 1;
    }
    return 0;
}

void SpawnMonster(void) {
    if (ProtocolPeacefulStory()) return;
    Hunter0()->active = 1;
    Hunter0()->state = 0;
    Hunter0()->speed = HunterMoveSpeed(0,currentLevel,modSpeedMul,ThreatEffective());
    Hunter0()->pathLen = 0;
    Hunter0()->pathIdx = 0;
    Hunter0()->repath = 0.0f;
    Hunter0()->suspCool = 0.0f;   /* v2.3.1 */
    Hunter0()->stateTimer = 0.0f;
    Hunter0()->wanderTimer = 1.5f;
    Hunter0()->hitCooldown = HitCooldownFor(currentLevel);
    Hunter0()->growlTimer = 3.0f;
    /* v2.1：Boss 层把寻声鬼强化成 Boss（8 倍血、更大只、更慢） */
    /* 2026-11-06：hp 与 boss 血量倍率整体删除（NO_COMBAT 下全是死数据）。
       BOSS 早已删除，bossLevel 恒为 0，那段 if 从来不跑。 */
    /* 2026-11-06：战役的 +28%/关**只加血量**，而血量已经删除 ——
       所以这一段整体去掉。战役的强度递进改由速度/刷怪节奏承担
       （见 MonsterSpeedFor 与 HUNTER_SPAWN_*_T）。 */
    /* v1.15：护甲 0；抗玻璃（它是被瓶子砸醒的），弱钝击 */
    Hunter0()->armor = 0;
    Hunter0()->resist[DT_SLASH] = 0;
    Hunter0()->resist[DT_BLUNT] = -25;
    Hunter0()->resist[DT_SHARD] = 20;
    Hunter0()->stun = 0.0f;
    for (int t = 0; t < 512; t++) {
        int x = 1 + DailyCandidateSimRandom() % (MAP_WIDTH - 2);
        int y = 1 + DailyCandidateSimRandom() % (MAP_HEIGHT - 2);
        if (worldMap[y][x] || (RoomBarrierNewLayout()&&Blocked(x+.5f,y+.5f))) continue;
        if(SpawnOccupied(Hunter0(),x+.5f,y+.5f))continue;
        float spawnDistance=Dist2(x+.5f,y+.5f,posX,posY);
        if(spawnDistance<64.0f || (currentLevel==1 && t<384 && spawnDistance>196.0f))continue;
        if (!SpotClear(x + 0.5f, y + 0.5f, 1.4f, 4, -1)) continue;
        Hunter0()->x = x + 0.5f;
        Hunter0()->y = y + 0.5f;
        Hunter0()->tx=Hunter0()->memX=Hunter0()->prevX=Hunter0()->x;
        Hunter0()->ty=Hunter0()->memY=Hunter0()->prevY=Hunter0()->y;
        Hunter0()->suspTarget=-1;
        evolution.actors[0].phase=0;evolution.actors[0].flags|=1u;
        evolution.actors[0].signal=evolution.actors[0].aux=0;
        Hunter0()->huntTimer=Hunter0()->sightHold=Hunter0()->stillTimer=Hunter0()->memAge=0;
        return;
    }
    if(ProtocolStorySurvival()){
        float best=16.f;
        for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++){
            float cx=x+.5f,cy=y+.5f,d=Dist2(cx,cy,posX,posY);
            if(d<=best || Blocked(cx,cy) || SpawnOccupied(Hunter0(),cx,cy) ||
               !SpotClear(cx,cy,1.4f,4,-1))continue;
            best=d;Hunter0()->x=cx;Hunter0()->y=cy;
        }
        if(best>16.f){
            Hunter0()->tx=Hunter0()->memX=Hunter0()->prevX=Hunter0()->x;
            Hunter0()->ty=Hunter0()->memY=Hunter0()->prevY=Hunter0()->y;
            Hunter0()->suspTarget=-1;evolution.actors[0].phase=0;evolution.actors[0].flags|=1u;
            return;
        }
    }
    Hunter0()->active=0;
}

int HasLOS(float x0, float y0, float x1, float y1) {
    if (!(x0>=0 && x0<MAP_WIDTH && x1>=0 && x1<MAP_WIDTH &&
          y0>=0 && y0<MAP_HEIGHT && y1>=0 && y1<MAP_HEIGHT))return 0;
    if(Env256HardSightBlocked(x0,y0,x1,y1))return 0;
    int x=(int)x0,y=(int)y0,endX=(int)x1,endY=(int)y1;
    double dx=(double)x1-x0,dy=(double)y1-y0;
    int sx=dx<0?-1:1,sy=dy<0?-1:1;
    while (!worldMap[y][x]) {
        if(x==endX && y==endY)return 1;
        double tx=x==endX?INFINITY:(x+(sx>0)-x0)/dx;
        double ty=y==endY?INFINITY:(y+(sy>0)-y0)/dy;
        if(tx<ty)x+=sx;
        else if(ty<tx)y+=sy;
        else {
            if(worldMap[y][x+sx] || worldMap[y+sy][x])return 0;
            x+=sx;y+=sy;
        }
    }
    return 0;
}

/* 玩家制造声音：只有跑步、翻找、手摇会调用 */
/* v3.0：藏身判定 —— 很多 AI 分支都要问「玩家是不是藏着」 */
extern int hiddenIn;

/* v3.0：**噪音可视化** —— 逃生类的第三块反馈。
   玩家扔瓶子/敲墙之后必须看得见「声音传了多远、持续多久」，
   否则这个核心手法是纯盲操作。
   noiseDisplay 是 0..1 的衰减值，HUD 拿它画噪音环。 */
float noiseDisplay = 0.0f;
float noiseDisplayTimer = 0.0f;
float noiseSrcX = 0.0f, noiseSrcY = 0.0f;   /* v3.0：听觉用 */

/* v3.3 光球护佑：藏身点 4 格内有没有还亮着的光球。
   有的话，躲在里面更难被搜到 —— 柜门缝隙被外面的光晃着，怪不容易注意到。 */


/* Every emitted world sound uses the same feedback and hearing modifiers.
   A resonant fixture keeps its own acoustic source type, not a second
   ordinary search event: otherwise the dampener is skipped or double-counted. */
static void RecordNoiseMeter(float x,float y,float radius) {
    float k=fminf(1.f,radius/15.f);
    if(k>noiseDisplay)noiseDisplay=k;
    noiseDisplayTimer=2.2f;noiseSrcX=x;noiseSrcY=y;
}
static float WorldNoiseHearingScale(void) {
    const EventDef *event=EventDefinition(levelEvent);
    return (event?event->hearing:1.f)*EconomyHearMul()*CampaignNoiseAlertMul()
        *RelicNoiseMul()*modNoiseMul*Env256CovenantMonsterSearchMul();
}
void SoundFixturePulse(SoundKind kind,float x,float y) {
    if(kind<SK_PIPE || kind>SK_REMOTE)return;
    static const float ranges[]={18.f,26.f,28.f,30.f};
    float mul=TacticalNoiseMul(x,y)*EventNoiseScale(NOISE_WORLD,x,y);
    if(!(mul>0.f))return;
    RecordNoiseMeter(x,y,ranges[kind-SK_PIPE]*mul);
    float strength=SoundKindDefaultStrength(kind)*mul*WorldNoiseHearingScale();
    if(!(strength>0.f))return;
    SoundEvent ev={0};ev.kind=kind;ev.x=x;ev.y=y;ev.sourceEntityId=-1;ev.strength=strength;
    (void)SoundEmit(&ev);
}

/* Fixture AI evidence is independent of PCM/audio output; scaled at emission. */
float EnvP1FixtureSound(int kind,float x,float y,float radius,int emittingHunter){
    float mul=TacticalNoiseMul(x,y)*EventNoiseScale(NOISE_WORLD,x,y);
    if(!(mul>0)||!(radius>0))return 0;
    float actual=radius*mul,st=SoundKindDefaultStrength(kind)*mul*WorldNoiseHearingScale();
    if(st<=0)return 0;
    RecordNoiseMeter(x,y,actual);
    SoundEvent ev={.kind=kind,.x=x,.y=y,.strength=st,.maxRadius=actual,
        .sourceEntityId=emittingHunter,.boundedFixture=1};
    SoundEmit(&ev);return actual;
}
void MakeActionNoise(float x,float y,float radius,NoiseKind kind) {
    int footsteps=kind==NOISE_WALK || kind==NOISE_SPRINT;
    float sourceRadius = radius;
    int lock=kind==NOISE_LOCK; if(lock)kind=NOISE_SEARCH;

    if (footsteps)
        radius *= RelicStepScale(0) * EnvP1FanNoise(x,y,TacticalFootstepMul(x, y, 1)) * RoomThemeNoiseMul()
                  * Sys256EndlessFootstepMul(kind==NOISE_WALK);
    else {
        if ((kind==NOISE_SEARCH || kind==NOISE_CRANK || sourceRadius<=14) && Dist2(x,y,posX,posY)<.16f)
            radius *= RoomThemeNoiseMul();
        radius *= lock?EnvP1FanNoise(x,y,TacticalNoiseMul(x,y)):TacticalNoiseMul(x, y);
    }
    radius *= EventNoiseScale(kind,x,y);
    if (footsteps && radius > 0 && BalanceGhostSuppressFootstep()) return;
    if (sourceRadius <= 14)
        RoomThemeRedirectNoise(&x, &y);
    /* 听觉差异**不再在这里做** ——
       2026-11-03 用户改成分只在个体上（100/75/50%）。
       每只怪在挑可疑点时按自己的倍率抬阈值，见 UpdateOneHunter。 */

    /* v3.0：**先记录再判距离** ——
       原来这段在主循环之后，而前面有 `if (Dist2 > radius) return;`，
       于是「没有怪听见就零反馈」：玩家在空地扔石头，HUD 一点反应都没有。 */
    RecordNoiseMeter(x,y,radius);
    radius *= WorldNoiseHearingScale();
    if(radius<=0)return;
    if(footsteps)WardenHearFootstep(x,y,radius,kind==NOISE_SPRINT);
#if CANITY_SOUND_EVENT
    {
        SoundEvent ev;
        memset(&ev, 0, sizeof(ev));
        ev.kind  = footsteps ? SK_WALK : (kind==NOISE_LURE ? SK_LURE : SK_SEARCH);
        ev.x = x; ev.y = y;
        ev.strength = radius * 2.6f;          /* 半径 14 → 36；半径 20 → 52 */
        ev.maxRadius = radius;
        ev.boundedFixture=(footsteps||lock) && EnvP1FanNoise(x,y,1.f)<1.f;
        ev.eventId = 0u;                      /* MakeNoise 不做同帧去重 */
        ev.sourceEntityId = -1;
        SoundEmit(&ev);
    }
#else
    {
        float st = radius * 2.6f;              /* 半径 14 → 36；半径 20 → 52 */
        if (st > 100.0f) st = 100.0f;
        int srcS = footsteps ? SUSP_WALK : (kind==NOISE_LURE ? SUSP_THROW : SUSP_SEARCH);
        /* 走路噪音衰减快、寿命短；翻箱/敲击衰减慢、寿命长 */
        float decS = (srcS == SUSP_WALK) ? 14.0f : 8.0f;
        float ttlS = (srcS == SUSP_WALK) ? 3.0f : 6.0f;
        SuspicionAdd(x, y, st, decS, ttlS, srcS);
    }
#endif

}
void MakeNoise(float x,float y,float radius){MakeActionNoise(x,y,radius,NOISE_WORLD);}
void MakeFootstepNoise(float x,float y,float radius){MakeActionNoise(x,y,radius,sprinting?NOISE_SPRINT:NOISE_WALK);}



/* 2026-11-06：参数化成"生成到指定那只"，供 SpawnLightBeast / SpawnLightBeast2 复用 */
static void SpawnOneLightBeast(Monster* L) {
    int evolutionIndex=(int)(L-lightBeasts);if(evolutionIndex>=0 && evolutionIndex<LIGHTBEAST_MAX){memset(&evolution.actors[EVO_LIGHT+evolutionIndex],0,sizeof(EvoActor));EvolutionRelease(EVO_LIGHT+evolutionIndex);}
    /* 注意：不要整体拷贝 monster —— 那会把寻声怪的旧路径、旧命中冷却
       一并带过来，光敏怪会开局就沿着别人的路走、还带着别人的无敌时间。
       这里只借用它的类型，清干净状态再重置。 */
    memset(L, 0, sizeof(lightBeast));
    int index=(int)(L-lightBeasts);
    if((currentLevel<MonsterMinimumFloor(SPAWN_LIGHT) && !ProtocolStorySurvival() && !CampaignBlackboxRelayPowered()) ||
       (index==1 && currentLevel<2 && GoldTier()<3))return;
    L->active = 1;
    L->state = 0;
    L->speed = LightBeastSpeedNow();
    L->pathLen = 0;
    L->pathIdx = 0;
    L->repath = 0.0f;
    L->stateTimer = 0.0f;
    L->wanderTimer = 1.5f;
    L->hitCooldown = HitCooldownFor(currentLevel);
    L->growlTimer = 3.0f;
    /* v1.15：有甲、抗刀、怕钝击 */
    L->armor = 1;
    L->resist[DT_SLASH] = 20;
    L->resist[DT_BLUNT] = -20;
    L->resist[DT_SHARD] = 0;
    L->stun = 0.0f;
    for (int t = 0; t < 512; t++) {
        int x = 1 + DailyCandidateSimRandom() % (MAP_WIDTH - 2);
        int y = 1 + DailyCandidateSimRandom() % (MAP_HEIGHT - 2);
        if (worldMap[y][x] || (RoomBarrierNewLayout()&&Blocked(x+.5f,y+.5f))) continue;
        /* Spawn and respawn both share this rule; skip the other beast's cell. */
        if(SpawnOccupied(L,x+.5f,y+.5f))continue;
        if (Dist2(x + 0.5f, y + 0.5f, posX, posY) < 144.0f) continue;
        if (Hunter0()->active && Dist2(x + 0.5f, y + 0.5f, Hunter0()->x, Hunter0()->y) < 4.0f) continue;
        if (!SpotClear(x + 0.5f, y + 0.5f, 1.4f, 4, -1)) continue;
        L->x = x + 0.5f;
        L->y = y + 0.5f;
        return;
    }
    if(ProtocolStorySurvival() || CampaignBlackboxRelayPowered()){
        float best=16.f;
        for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++){
            float cx=x+.5f,cy=y+.5f,d=Dist2(cx,cy,posX,posY);
            if(d<=best || Blocked(cx,cy) || SpawnOccupied(L,cx,cy) || !SpotClear(cx,cy,1.4f,4,-1))continue;
            best=d;L->x=cx;L->y=cy;
        }
        if(best>16.f){L->tx=L->memX=L->prevX=L->x;L->ty=L->memY=L->prevY=L->y;return;}
    }
    L->active = 0; /* No valid spawn cell: never stack bodies on the exit. */
}

float LightBeastSpeedNow(void) {
    return MonsterSpeedFor(currentLevel,LIGHTBEAST_SPEED_BASE,modSpeedMul*(EventBloodMoon()?1.06f:1));
}

void SpawnLightBeast(void) {memset(lightBeasts,0,sizeof(lightBeasts));if(!ProtocolPeacefulStory() && (ProtocolStorySurvival() || CampaignBlackboxRelayPowered() || DailyCandidateSimRandom()%100<MonsterFloorChance(SPAWN_LIGHT,currentLevel)))SpawnOneLightBeast(&lightBeasts[0]);}
void SpawnLightBeast2(void) {
    if (ProtocolPeacefulStory()) return;
    if(currentLevel>=3 || GoldTier()>=3 || ThreatEffective()>=4)SpawnOneLightBeast(&lightBeasts[1]);
}

/* 2026-11-06：参数化成"更新指定那只"。
   照抄听声鬼 UpdateOneHunter(Monster* M, float dt) 的做法。 */
static void UpdateOneLightBeast(Monster* L, float dt) {
    if (L->active) L->speed = LightBeastSpeedNow();
    /* v3.0：**光敏怪也要更新朝向和步频** ——
       原来它从不更新 facing/walkPhase，画出来永远是朝 +X、双腿不动。 */
    {
        float ldx = L->x - L->prevX;
        float ldy = L->y - L->prevY;
        float ld2 = ldx * ldx + ldy * ldy;
        if (ld2 > 1e-8f) {
            L->facing = atan2f(ldy, ldx);
            L->walkPhase += sqrtf(ld2) * 3.5f;
            if (L->walkPhase > 1000.0f) L->walkPhase -= 1000.0f;
        }
        L->prevX = L->x;
        L->prevY = L->y;
    }

    if (!L->active || EventEntranceProtected()) return;

    /* 硬直：被玻璃瓶砸中后短暂不能动 */
    if (L->stun > 0.0f) {
        EvoActor* a=&evolution.actors[EVO_LIGHT+(int)(L-lightBeasts)];if(a->phase){a->phase=0;a->aux=0;a->cooldown=fmaxf(a->cooldown,14);EvolutionRelease(EVO_LIGHT+(int)(L-lightBeasts));}
        L->stun -= dt;
        if (L->stun < 0.0f) L->stun = 0.0f;
        return;
    }

    /* 目标：看得见的玩家（手电开着）优先，其次是地上的荧光棒。
       2.56 RC2 7.3 II+: 人工诱光（光球）偏好 120% 与 1.5 倍权重取高值（光球更易吸走追光鬼）。 */
    float tx = 0.0f, ty = 0.0f;
    int has = 0,lightSource=0;
    float bestLightScore = 1e9f;
    float across=0;
    if(hiddenIn<0 && flashlightOn && battery>0 && VHVisible(L->x,L->y,posX,posY,&across)
       && across<EvolutionLightRange()){
        tx=posX;ty=posY;has=1;lightSource=1;bestLightScore=across*across;
    }
    if (hiddenIn<0 && flashlightOn && battery>0.0f && !SegmentInSmoke(L->x,L->y,posX,posY) &&
        !(CanityRules256Active() && Env256SightBlockedBySteamOrCurtain(L->x,L->y,posX,posY)) &&
        Dist2(posX, posY, L->x, L->y) < EvolutionLightRange()*EvolutionLightRange() &&
        HasLOS(L->x, L->y, posX, posY)) {
        tx = posX; ty = posY; has = 1; lightSource = 1;
        bestLightScore = Dist2(posX, posY, L->x, L->y);
    }
    {
        int preferOrb = CanityRules256Active() && MonsterTierAtLeast(1);
        float best=256.f;
        for(int i=0;i<MAX_THROWN;i++){
            if(!thrown[i].active || (thrown[i].type!=0 && thrown[i].type!=9))continue;
            float d=Dist2(thrown[i].x,thrown[i].y,L->x,L->y);
            int sight=VHVisible(L->x,L->y,thrown[i].x,thrown[i].y,&across);
            if(sight)d=across*across;
            if(d<best && (sight || (HasLOS(L->x,L->y,thrown[i].x,thrown[i].y) &&
               !SegmentInSmoke(L->x,L->y,thrown[i].x,thrown[i].y) &&
               !(CanityRules256Active() && Env256SightBlockedBySteamOrCurtain(L->x,L->y,thrown[i].x,thrown[i].y))))){
                float score = preferOrb ? (d / 2.25f) : d; /* 1.5x orb draw weight */
                if (!has || (lightSource >= 2 && d < best) || (preferOrb && score < bestLightScore)) {
                    best = d; bestLightScore = score;
                    tx = thrown[i].x; ty = thrown[i].y; has = 1; lightSource = i + 2;
                }
            }
        }
    }

    if (!has && CanityRules256Active()) {
        /* 8.1 Decoy weak lamp attracts Light Beast when within 8 cells and clear LOS. */
        float bestD2 = 64.0f;
        for (int i = 0; i < MAX_DECOY; i++) {
            if (!decoysArr[i].active || !decoysArr[i].armed) continue;
            float d2 = Dist2(decoysArr[i].x, decoysArr[i].y, L->x, L->y);
            int sight=VHVisible(L->x,L->y,decoysArr[i].x,decoysArr[i].y,&across);
            if(sight)d2=across*across;
            if (d2 < bestD2 && (sight || (HasLOS(L->x, L->y, decoysArr[i].x, decoysArr[i].y) &&
                !SegmentInSmoke(L->x, L->y, decoysArr[i].x, decoysArr[i].y) &&
                !Env256SightBlockedBySteamOrCurtain(L->x, L->y, decoysArr[i].x, decoysArr[i].y)))) {
                bestD2 = d2;
                tx = decoysArr[i].x; ty = decoysArr[i].y; has = 1; lightSource = 100 + i;
            }
        }
    }
    if (!has && ProtocolOpticalTarget(&tx,&ty) && Dist2(tx,ty,L->x,L->y)<144 &&
        VerticalContact(L->x,L->y,tx,ty) && HasLOS(L->x,L->y,tx,ty) && !SegmentInSmoke(L->x,L->y,tx,ty) &&
        !(CanityRules256Active() && Env256SightBlockedBySteamOrCurtain(L->x,L->y,tx,ty))) has=1;
    if(CanityRules256Active() && has && L->state==1 &&
       Dist2(L->tx,L->ty,posX,posY)<4.0f) {
        if(lightSource>=100)Sys256DossierCounterActor(EVO_LIGHT+(int)(L-lightBeasts),BST_COUNTER_DECOY);
        else if(lightSource>=2)Sys256DossierCounterActor(EVO_LIGHT+(int)(L-lightBeasts),BST_COUNTER_FLARE);
    }
    int observedLight=has;
    int evolutionAction=EvolutionLightUpdate(L,&has,lightSource,&tx,&ty,dt);
    if(evolutionAction==1)return;
    if(evolutionAction==2)goto LightContact;
    if (has) {
        int lightEvo = EVO_LIGHT + (int)(L - lightBeasts);
        if (CanityRules256Active()) {
            if (!observedLight) {
                /* Stored light memory is not a live player target and must
                   never consume a direct-chase slot. */
                Pred256SetChasing(lightEvo, 0);
                if (Pred256GetAction(lightEvo)!=PRED_ACT_SEARCH)
                    Pred256SetAction(lightEvo,PRED_ACT_SEARCH,1.8f+2.5f);
            } else if (!Pred256CanChase(lightEvo) && lightSource == 1) {
                has = 0;
            } else {
                Pred256SetChasing(lightEvo, 1);
                Pred256SetAction(lightEvo, PRED_ACT_CHASE, 0.5f);
            }
        }
    } else if (CanityRules256Active()) {
        int lightEvo = EVO_LIGHT + (int)(L - lightBeasts);
        Pred256SetChasing(lightEvo, 0);
        Pred256SetAction(lightEvo, PRED_ACT_PATROL, 1.0f);
    }
    if (has) {
        if(lightSource==1)floorSpotted=runSpotted=1;
        float side=L==&lightBeasts[0]?-.28f:.28f;
        float ax=tx+side,ay=ty-side;
        if(ax>1 && ay>1 && ax<MAP_WIDTH-1 && ay<MAP_HEIGHT-1 && !Blocked(ax,ay) && HasLOS(tx,ty,ax,ay)){tx=ax;ty=ay;}
        if(L->state!=1 || (int)L->tx!=(int)tx || (int)L->ty!=(int)ty)L->repath=0;
        L->state = 1;
        L->stateTimer = 0;
        L->tx = tx; L->ty = ty;
        L->repath -= dt;
        if (L->repath <= 0.0f) {
            L->repath = 0.35f;
            MonPathFor(L, (int)L->x, (int)L->y, (int)tx, (int)ty);
        }
    } else if (L->state == 1) {
        if(EventBloodMoon() && L->stateTimer < .5f) {
            L->stateTimer += dt;
        } else {
            L->state = 0;
            L->wanderTimer = 0;
            L->pathLen = 0;
        }
    } else {
        L->wanderTimer -= dt;
        if (L->wanderTimer <= 0.0f && L->pathLen == 0) {
            L->wanderTimer = 2.0f;
            int cx = (int)L->x, cy = (int)L->y;
            int nx = cx + (DailyCandidateSimRandom() % 9) - 4, ny = cy + (DailyCandidateSimRandom() % 9) - 4;
            if (nx > 0 && ny > 0 && nx < MAP_WIDTH - 1 && ny < MAP_HEIGHT - 1 && !worldMap[ny][nx])
                MonPathFor(L, cx, cy, nx, ny);
        }
    }

    while (L->pathIdx<L->pathLen &&
           Dist2(L->x,L->y,L->path[L->pathIdx][0]+.5f,L->path[L->pathIdx][1]+.5f)<.12f*.12f)
        ++L->pathIdx;
    if (L->pathIdx>=L->pathLen) L->pathLen=L->pathIdx=0;

    RoomBarrierShape bs[ENV_WORLD_OBJ_MAX+1];int count=RoomBarriersForNavigation(bs);
    int direct=has && VerticalContact(L->x,L->y,tx,ty) && !RoomBarriersCutLane(bs,count,L->x,L->y,tx,ty) && !Blocked(tx,ty) && HasLOS(L->x,L->y,tx,ty) &&
                   AiLaneClear(L->x,L->y,tx,ty);
        if(direct)L->pathLen=L->pathIdx=0;
        else AimAlongRoute(L);
    if (L->pathLen>0 || direct) {
        float px=L->pathLen?L->path[L->pathIdx][0]+.5f:tx;
        float py=L->pathLen?L->path[L->pathIdx][1]+.5f:ty;
        float dx=px-L->x,dy=py-L->y,d=hypotf(dx,dy);
        if (d>.001f) {
            float speed=L->speed*Pred256TierSpeedMul(CurrentRunThreatTier())*
                        fminf(ProtocolHunterMul(L,1), Tact256GlueSpeedMulFor(1, L->x, L->y));
            if (CanityRules256Active() && speed > MonsterMovementCap()) speed = MonsterMovementCap();
            float fraction=fminf(1,speed*dt/d);
            float x=L->x+dx*fraction,y=L->y+dy*fraction;
            if (AiLaneClear(L->x,L->y,x,y) && !RoomBarriersCutLane(bs,count,L->x,L->y,x,y)) { L->x=x;L->y=y; }
            else if (fabsf(dx)>.001f && AiMoveAllowed(L->x,L->y,x,L->y)) L->x=x;
            else if (fabsf(dy)>.001f && AiMoveAllowed(L->x,L->y,L->x,y)) L->y=y;
            else { L->pathLen=L->pathIdx=0;L->repath=0;L->wanderTimer=0; }
            if (CanityRules256Active()) Env256OnActorMoveThrough(L->x, L->y, 0);
        }
    }

LightContact: ;
    float pd2 = Dist2(L->x, L->y, posX, posY);
    if(!VerticalContact(L->x,L->y,posX,posY))pd2=1e9f;
    /* v3.3：诱饵同样能替玩家挡追光鬼这一下 */
    if (DecoyHitNear(L->x,L->y)) {
        L->hitCooldown = HIT_COOLDOWN_BASE;
    } else if (hiddenIn < 0 && !PlayerInsidePoweredExitSafety() &&
               L->hitCooldown <= 0.0f && pd2 < MONSTER_CATCH_R * MONSTER_CATCH_R &&
               HasLOS(L->x, L->y, posX, posY)) {
        float lightDmg = 14.0f * Pred256TierDamageMul(CurrentRunThreatTier());
        sanity -= Plan20PawnInterruptHit(RelicContactLoss(ProtocolContactLoss(lightDmg*BenchFearDamageMul(), lightDmg),currentLevel));
        if (CanityRules256Active()) Pred256NotePlayerCaught();
        Sys256DossierCaughtActor(EVO_LIGHT+(int)(L-lightBeasts));
        BestiaryMarkCaught(BST_ID_LIGHT);
        BestiaryNoteFloor(BST_ID_LIGHT,currentLevel);
        CatchCountBumpRun();
        if(SkillCounterBackOwned())retaliateT=3;
        if (sanity < 0.0f) sanity = 0.0f;

        {  floorTookDamage = 1; }
        tookDamage = 1;
        healFlash = 0.16f;
        MonsterContactCue();
        int id=EVO_LIGHT+(int)(L-lightBeasts);
        EvoActor *ability=&evolution.actors[id];
        if(ability->phase==2 || ability->phase==3){
            ability->phase=3;
            ability->aux=.8f;
            ability->cooldown=14;
            L->hitCooldown=HitCooldownFor(currentLevel);
        }else SpawnOneLightBeast(L);
    }
    if (L->hitCooldown > 0.0f) L->hitCooldown -= dt;
}


/* 2026-11-06：删除跳脸怪时把这两个包装一起删掉了，补回。
   UpdateOneLightBeast 是参数化实现，这两行是两只追光怪对外的入口。 */
static void ResetHunterPursuitAfterCatch(void) {
    for(int i=0;i<MON_HUNTER_MAX;i++)if(monHunters[i].active)monHunters[i].huntTimer=0;
}

void UpdateLightBeast(float dt)  { UpdateOneLightBeast(&lightBeasts[0], dt); }
void UpdateLightBeast2(float dt) { UpdateOneLightBeast(&lightBeasts[1], dt); }


/* ==================================================================
 * 修：**MonsterWander() 原来不带参数，只给第一只挑漫游点**
 * ------------------------------------------------------------------
 * 里面全程写死 `monster.x` / `monster.tx` / `MonPath(...)`，
 * 所以第二、第三只走到"该换漫游点"的分支时，
 * 新目标被写进了**第一只**身上，自己 pathLen 永远是 0 → 站着不动。
 * 这跟 MonPath 那个是同一类问题：老的单例时代留下的无参封装。
 * ================================================================ */
static void MonsterWanderFor(Monster* m) {
    int cx = (int)m->x, cy = (int)m->y;
    for (int t = 0; t < 24; t++) {
        /* 2026-11-06（用户要求）：**巡逻半径增加**
           原来只在自己周围 ±4 格挑点，36x36 的地图上等于原地打转，
           玩家在另一头时它永远碰不到。
           现在 ±7：覆盖面积从 81 格涨到 225 格（约 2.8 倍）。 */
        int nx = cx + (DailyCandidateSimRandom() % 15) - 7;
        int ny = cy + (DailyCandidateSimRandom() % 15) - 7;
        if (nx < 1 || ny < 1 || nx >= MAP_WIDTH - 1 || ny >= MAP_HEIGHT - 1) continue;
        if (worldMap[ny][nx]) continue;
        if (MonPathFor(m, cx, cy, nx, ny) > 0) {
            m->tx = nx + 0.5f;
            m->ty = ny + 0.5f;
            return;
        }
    }
}

/* 老的无参封装 MonsterWander() 已删除，原因同上：会写到第一只身上。 */




/* ===== v2.4.12 第二只听声怪 =====
   训练营要同时放两只听声怪做行为测试。
   这段是从 UpdateMonster 机械复制出来的，唯一的差别是操作 monster2。
   两只怪逻辑完全一致 —— 所以测出来的行为可以直接代表正式关卡。 */
/* ==================================================================
 * 听声鬼数量调度（2026-11-03 用户重做）
 * ------------------------------------------------------------------
 * 用户原话：
 *   「开局只一只，一分钟之后是两只，两分钟之后是 3 只。
 *     数量每多一只，听声鬼的听觉就会降低。
 *     拿听觉范围来换数量。」
 *
 * 设计意图：压力是**数量**给的，不是单只更强。
 *   · 1 只：听觉 100%，它是你唯一的听众，扔个瓶子就能骗走。
 *   · 2 只：听觉 75%，骗走一只还有另一只，包夹开始成形。
 *   · 3 只：听觉 55%，单个听得不远，但三个方向都有人在走 ——
 *           你不再能靠"一直跑"逃掉，只能靠路线规划。
 * 撞上任何一只仍然是 CatchSanityPeek 的递增档位（10/15/21/28/36/40），
 * 所以"越多越痛"是自动成立的。
 * ================================================================ */
#define HUNTER_SPAWN_2_T   60.0f   /* 第二只：60 秒 */
#define HUNTER_SPAWN_3_T  120.0f   /* 第三只：120 秒 */

static float s_hunterSpawnT = 0.0f;
/* 第 5 轮：理智回满后的喘息计时（这段时间不刷新怪） */
static float s_breathT = 0.0f;
static int   s_hunterSpawned = 1;   /* 第一只开局就在，所以从 1 算起 */

void ResetSecondSpawn(void) {
    s_hunterSpawnT = 0.0f;
    s_hunterSpawned = 1;
    /* The first hunter remains resident, as in the original population model. */
}

/* 当前活着几只听声鬼 */
int HunterActiveCount(void) {
    int n = 0;
    for (int i = 0; i < MON_HUNTER_MAX; i++)
        if (monHunters[i].active) n++;
    return n;
}

/* ==================================================================
 * 每只的听觉倍率（2026-11-03 用户新设计）
 * ------------------------------------------------------------------
 * 原来是「按数量统一降听觉」，用户改成分只在个体上：
 *   第 1 只  100% —— 它就是基准，耳朵最好，没有额外能力
 *   第 2 只   75% —— 矮个子，耳朵钝一点，但撞到你挂 20% 减速
 *   第 3 只   50% —— 长颈，耳朵最差，可是跑得最快、追得最久
 *
 * 这样三只是三种威胁，不是「同一只怪的三份拷贝」。
 * ================================================================ */
static const float kHunterHear[3] = { 1.00f, 0.75f, 0.62f };

int HunterIndex(const Monster* m) {
    int i = (int)(m - monHunters);
    if (i < 0 || i >= MON_HUNTER_MAX) i = 0;
    return i;
}

float HunterHearMulAt(int idx) {
    if (idx < 0 || idx >= MON_HUNTER_MAX) return 1.0f;
    static const float tierThree[]={.62f,.69f,.76f,.83f};
    return idx==2?tierThree[CurrentRunThreatTier()]:kHunterHear[idx];
}

/* 兼容旧调用：返回"场上最好的耳朵"，只用于 HUD/调试显示 */
/* 第 3 只的移动速度倍率（长得最瘦、跑得最快） */
/* 2026-11-06（A-5）：1.45 -> 1.30。
   基础速度上限提到 2.10 之后，1.45 倍会顶到 3.05 ——
   比玩家冲刺还快，那是"瞬移"投诉的来源。1.30 × 2.10 = 2.73，
   仍然追得上冲刺前的走位，但追不上冲刺。 */
#define HUNTER3_SPEED_MUL   1.30f
/* 第 3 只的追击时长倍率（是另外两只的两倍） */
#define HUNTER3_CHASE_MUL   2.0f
/* 第 2 只撞到玩家挂的减速 */
#define HUNTER2_SLOW_PCT    0.20f
#define HUNTER2_SLOW_T      10.0f

/* 在玩家 10~16 格外找一个能站的格子，把第 idx 只放下去 */
static int PlaceHunter(int idx) {
    for (int t = 0; t < 160; t++) {
        float ang = (float)(DailyCandidateSimRandom() % 6283) / 1000.0f;
        float d = 10.0f + (float)(DailyCandidateSimRandom() % 600) / 100.0f;
        float x = posX + cosf(ang) * d;
        float y = posY + sinf(ang) * d;
        if (x < 1.5f || y < 1.5f || x > MAP_WIDTH - 1.5f || y > MAP_HEIGHT - 1.5f) continue;
        if (Blocked(x, y)) continue;

        Monster* M = &monHunters[idx];
        if(SpawnOccupied(M,x,y))continue;
        M->active = 1;
        /* ============================================================
         * **这里必须给速度** —— 之前漏了。
         * 只有 SpawnMonster() 会设 monster.speed，而它只管第一只；
         * PlaceHunter 不给 speed，第 2/3 只就带着 speed=0 出场：
         * 路径算出来了、pathIdx 也在推进，但 step = speed*dt = 0，
         * 于是一动不动。调试输出里 hunter2/hunter3 的 speed 就是 0.00。
         * ============================================================ */
        M->speed = HunterMoveSpeed(idx,currentLevel,modSpeedMul,ThreatEffective());
        M->suspCool=0;
        M->suspTarget=-1;
        M->x = x;
        M->y = y;
        M->tx=M->memX=x; M->ty=M->memY=y; M->memAge=0;
        M->state = 0;
        M->huntTimer = 0.0f;
        M->stun = 0.0f;
        M->hitCooldown = HitCooldownFor(currentLevel);
        M->pathLen = 0;
        M->pathIdx = 0;
        M->repath = 0.0f;
        M->sightHold = 0.0f;
        M->stillTimer = 0.0f;
        M->wanderTimer = 1.5f;
        M->prevX = x;
        M->prevY = y;

        /* v2.4-beta B02：这一步来自**它所在的方向**，不是正前方 */
        { 
          AudioPlayWorld(SFX_WARDEN, x, y, 0.55f, 20.0f, 2); }
        (void)0; /* Enemy encounter narration removed. */
        (void)0; /* No encounter-toast timer. */
        return 1;
    }
    return 0;
}

/* ==================================================================
 * **只给测试用**：一次性召出三只听声鬼
 * ------------------------------------------------------------------
 * 2026-11-03：这个函数原来挂在 F3 热键上方便手动验证，
 * 发行前热键已经删掉（调试热键不进正式版），函数保留给
 * tests/test_runtime.c 的 test_three_hunters / test_hunter_models 用。
 * 三只都会重新摆位（哪怕已经活着）。
 * ================================================================ */
void TestSummonAllHunters(void) {
    for (int i = 0; i < MON_HUNTER_MAX; i++) {
        monHunters[i].active = 0;
        monHunters[i].stun = 0.0f;
        monHunters[i].hitCooldown = 0.0f;
        monHunters[i].pathLen = 0;
        monHunters[i].pathIdx = 0;
        monHunters[i].state = 0;
        monHunters[i].huntTimer = 0.0f;
        monHunters[i].stillTimer = 0.0f;
        monHunters[i].sightHold = 0.0f;
    }
    for (int i = 0; i < MON_HUNTER_MAX; i++)
        PlaceHunter(i);

    /* 调度器别再补了 —— 三只已经全在场 */
    s_hunterSpawned = MON_HUNTER_MAX;

    (void)0; /* Enemy encounter narration removed. */
    (void)0; /* No encounter-toast timer. */
    uiDirty = 1;
    PlaySfx(SFX_WARDEN, 0.9f);
}

void TickSecondSpawn(float dt) {
    if (!LoopRunClockLive()) return;
    if (trainingMode) return;

    /* 玩家在出口附近时不刷 —— 别在过门的瞬间糊一只到脸上 */
    {

        if (exitChoiceOpen) return;
        if (breakerOpen) {


            if (Dist2(posX, posY, exitX, exitY) < 9.0f) return;
        }
    }

    s_hunterSpawnT += dt;
    if(!monHunters[0].active && s_hunterSpawnT>=8.0f)PlaceHunter(0);
    if(Sys256DailyActive(DAILY_TPL_LONE_CORRIDOR))return;

    /* ==================================================================
     * 第 5 轮：**喘息窗口**（DiffBreathWindow）
     * ------------------------------------------------------------------
     * 玩家原话：「频率差不多是刚回满 san 就要来了」。
     * 现在：理智刚回满的那段时间里不刷新怪 —— 让"补给完"有一小段
     * 真正安全的空档，而不是立刻被惩罚。
     * 轻松 30 秒 / 标准 18 秒 / 硬核 8 秒。
     * ================================================================ */
    if (sanity >= SanityMax() - 0.01f) {
        s_breathT += dt;
        if (s_breathT < DiffBreathWindow()) return;
    } else {
        s_breathT = 0.0f;
    }
    if (s_hunterSpawned >= MON_HUNTER_MAX || currentLevel==1) return;
    if (CanityRules256Active() && !Pred256HunterSpawnAllowed(s_hunterSpawned, currentLevel, CurrentRunThreatTier())) return;
    int pressure=(int)floorf(ThreatEffective());
    if(s_hunterSpawned==1 && currentLevel<2 && pressure<2)return;
    if(s_hunterSpawned==2 && currentLevel<4 && pressure<6)return;

    /* 威胁越高来得越早（保留原来的两个修正，但上限不超过 25%） */
    float adv = 0.0f;
    {  adv = ThreatSpawnAdvance(); }
    if(s_hunterSpawned==1)adv-=DailySecondSpawnOffset();

    /* 第 2 轮：难度把间隔拉长/缩短（轻松 ×1.55 / 硬核 ×0.72） */
    float delay = HunterSpawnDelay(currentLevel);
    if (delay <= 0.0f) return;
    float base = (delay * s_hunterSpawned)
                 * DiffThreatIntervalMul();
    if (adv > base * 0.25f) adv = base * 0.25f;
    if (adv < 0.0f) adv = 0.0f;
    if (s_hunterSpawnT < base - adv) return;

    int idx = s_hunterSpawned;
    if (!PlaceHunter(idx)) return;      /* 没找到位置 → 下帧再试 */
    s_hunterSpawned = idx + 1;
    if (CanityRules256Active()) Pred256NoteHunterSpawn();
}


int CoopPlaceFloorHunter(int index) {
    return index>=0 && index<MON_HUNTER_MAX && !monHunters[index].active && PlaceHunter(index);
}

/* Contacts by the two later hunters use an actual far-away replacement,
 * not knockback. Flood the player's traversable component only after a hit;
 * never place the new body in a closed wing, solid recess or adjacent room. */
static int RespawnSpecialist(Monster *m){
    int id=HunterIndex(m);
    unsigned char seen[MAP_HEIGHT][MAP_WIDTH]={{0}};
    int q[MAP_HEIGHT*MAP_WIDTH],head=0,tail=0;
    int cx=(int)posX,cy=(int)posY;
    if(!AiAnchorCell(posX,posY,&cx,&cy)||Blocked(cx+.5f,cy+.5f))return 0;
    q[tail++]=cy*MAP_WIDTH+cx;seen[cy][cx]=1;
    static const int dx[]={1,-1,0,0},dy[]={0,0,1,-1};
    float bestX=0,bestY=0;int best=-1,choices=0;
    while(head<tail){
        int c=q[head++],x=c%MAP_WIDTH,y=c/MAP_WIDTH;
        float px=x+.5f,py=y+.5f,d=Dist2(px,py,posX,posY);
        if(d>=64.f && !SpawnOccupied(m,px,py) && SpotClear(px,py,1.4f,4,-1) &&
           (!breakerOpen || Dist2(px,py,exitX,exitY)>=4.f)){
            int score=(d<=256.f?2:0)+(!HasLOS(px,py,posX,posY)?4:0);
            if(score>best){best=score;choices=0;}
            if(score==best && DailyCandidateSimRandom()%(++choices)==0){bestX=px;bestY=py;}
        }
        for(int k=0;k<4;k++){
            int nx=x+dx[k],ny=y+dy[k];
            if(nx<1||ny<1||nx>=MAP_WIDTH-1||ny>=MAP_HEIGHT-1||seen[ny][nx] ||
               Blocked(nx+.5f,ny+.5f) || !AiLaneClear(px,py,nx+.5f,ny+.5f))continue;
            seen[ny][nx]=1;q[tail++]=ny*MAP_WIDTH+nx;
        }
    }
    if(best<0)return 0;
    m->active=1;m->state=0;m->x=m->tx=m->memX=m->prevX=bestX;
    m->y=m->ty=m->memY=m->prevY=bestY;m->suspTarget=-1;
    m->speed=HunterMoveSpeed(id,currentLevel,modSpeedMul,ThreatEffective());
    m->stun=m->huntTimer=m->repath=m->stateTimer=m->stillTimer=m->memAge=m->sightHold=0.f;
    m->pathLen=m->pathIdx=0;m->suspCool=.2f;m->wanderTimer=1.5f;
    m->hitCooldown=HitCooldownFor(currentLevel);m->growlTimer=3.f;
    m->walkPhase=0.f;
    evolution.actors[id]=(EvoActor){.event=evolution.sequence,.flags=1u};
    Pred256SetAction(id,PRED_ACT_PATROL,1.f);
    return 1;
}
static void SpecialistDepart(Monster *m){
    int id=HunterIndex(m);
    Pred256ReleaseOwner(id);Pred256SetAction(id,PRED_ACT_DISENGAGE,0.f);
    evolution.actors[id]=(EvoActor){.event=evolution.sequence,.flags=1u};
    m->active=0;m->state=0;m->pathLen=m->pathIdx=0;m->suspTarget=-1;m->stun=0.f;
    m->hitCooldown=1.f; /* inactive replacement due; resets on a new floor */
    (void)RespawnSpecialist(m); /* first legal distant location is the new body */
}

/* 前向声明：UpdateMonster2 里命中玩家后要把怪推开（定义在本文件后面） */
static void KnockbackMonster(Monster* m);

/* ==================================================================
 * 2026-11-06（v2.4-beta B04）：**以记忆点为锚的定向搜查**
 * ------------------------------------------------------------------
 * 和 MonsterWanderFor 的区别：
 *   MonsterWanderFor 在**当前位置**周围 ±4 格随机挑
 *   → 每次新挑都可能越飘越远，读起来像"随便逛逛"
 *
 *   MonsterSearchAround 在**记忆点**周围 1.5~4.4 格的环上挑
 *   → 目标始终围绕"它最后察觉你的地方"，读起来像"在找你"
 *
 * 角度由 memAge 驱动，所以连续几次搜查会绕环分散开，
 * 而不是反复扑同一条边。
 * ================================================================ */
void MonsterSearchAround(Monster* m, float cx, float cy) {
    if (!m) return;

    int tick = (int)(m->memAge * 4.0f);
    unsigned int base = (unsigned int)(tick * 7 + 3);

    for (int k = 0; k < 12; k++) {
        float ang = (float)((base + (unsigned int)k * 29u) % 360u) * 0.01745329f;
        float rad = 1.5f + (float)((base + (unsigned int)k * 11u) % 30u) * 0.1f;
        if(CanityRules256Active() && MonsterTierAtLeast(1))
            rad=1.0f+(float)((base+(unsigned)k*11u)%11u)*.1f; /* 2-cell search at last cue */
        float nx = cx + cosf(ang) * rad;
        float ny = cy + sinf(ang) * rad;

        if (nx < 1.5f || ny < 1.5f) continue;
        if (nx > MAP_WIDTH - 1.5f || ny > MAP_HEIGHT - 1.5f) continue;
        if (worldMap[(int)ny][(int)nx]) continue;
        if (MonPathFor(m, (int)m->x, (int)m->y, (int)nx, (int)ny) > 0) {
            m->tx = nx;
            m->ty = ny;
            return;
        }
    }
    /* No accessible search spoke: do not wander off to an unrelated room. */
    m->pathIdx=m->pathLen=0;
}

static void HunterClearPath(Monster *m){m->pathLen=m->pathIdx=0; m->repath=0;}
static void HunterStartSearch(Monster *m,float seconds){
    m->state=2; m->stateTimer=seconds*Pred256TierSearchMul(CurrentRunThreatTier()); m->memAge=0;
    m->memX=m->tx; m->memY=m->ty;
    m->suspTarget=-1; m->huntTimer=0; m->stillTimer=0;
    HunterClearPath(m);
}
static void HunterStartPatrol(Monster *m){
    m->state=0; m->suspTarget=-1; m->huntTimer=m->stillTimer=0;
    m->wanderTimer=.5f; HunterClearPath(m);
}
static void HunterSetCue(Monster *m,int idx,float x,float y){
    if(m->state!=1 || (int)x!=(int)m->tx || (int)y!=(int)m->ty)HunterClearPath(m);
    m->state=1; m->tx=x; m->ty=y; m->suspTarget=idx;
    m->memX=x; m->memY=y; m->huntTimer=m->memAge=m->stillTimer=m->stateTimer=0;
}
static void HunterPerceive(Monster *m,float dt){
    m->prevX=m->x;m->prevY=m->y;
    m->sightHold=0; /* Blind by design, also when resuming older saves. */
    if(!m->active)return;
    if(DecoyHitNear(m->x,m->y)){
        Sys256DossierCounterActor(HunterIndex(m),BST_COUNTER_DECOY);
        HunterStartPatrol(m);m->stun=m->suspCool=SkillDecoyHoldSeconds(); return;
    }
    int h=HunterIndex(m);EvoActor *a=&evolution.actors[h];
    if(h==0 && noiseDisplayTimer>0){
        noiseDisplayTimer-=dt;if(noiseDisplayTimer<=0)noiseDisplay=0;
    }
    m->suspCool=fmaxf(0,m->suspCool-dt);
    if(playerInSafe || m->stun>0)return;
    if(m->suspCool<=0){
        m->suspCool=.20f;
        if(evolution.sequence && evolution.sequence!=a->event){
            int idx=SuspicionFreshAudibleForHunter(h,m->x,m->y,EvolutionHunterRange(),
                              (CanityRules256Active()?12.f:15.f)/HunterHearMulAt(h),a->event,m->suspTarget,m->state==1,a->phase==1);
            if(idx>=0){
                float tx=susp[idx].x,ty=susp[idx].y,dx,dy;
                /* A thump through the slab leads to the general landing,
                   never an exact position behind a wall. */
                if(susp[idx].source<SUSP_PIPE && VHAudible(m->x,m->y,tx,ty,&dx,&dy)==2){
                    int d=VHDeck((int)tx,(int)ty),best=1000;
                    for(int j=-4;j<=4;j++)for(int k=-4;k<=4;k++){
                        int x=(int)susp[idx].x+k,y=(int)susp[idx].y+j;
                        if(x<1||x>=35||y<1||y>=35||VHDeck(x,y)!=d||
                           VerticalStair(x,y)||Blocked(x+.5f,y+.5f))continue;
                        int score=abs(k*k+j*j-9);
                        if(score<best){tx=x+.5f;ty=y+.5f;best=score;}
                    }
                }
                HunterSetCue(m,idx,tx,ty);
                EvolutionHunterHeard(h,idx);
            }
        }
    }
    float x,y;
    if(ProtocolHearingTarget(h,dt,m->state==1,0,m->x,m->y,&x,&y)){
        HunterSetCue(m,-1,x,y); m->suspCool=1.5f;
        a->flags|=1u;a->phase=0; /* the active character redirect owns this target */
    }
}

static int HunterUpdateState(Monster *m,float dt){
    if(!m->active)return 0;
    if(playerInSafe && m->state!=0)HunterStartPatrol(m);
    if(!isfinite(m->hitCooldown)||m->hitCooldown<0)m->hitCooldown=0;
    if(!isfinite(m->stun)||m->stun<0)m->stun=0;
    m->hitCooldown=fmaxf(0,m->hitCooldown-dt);m->growlTimer-=dt;
    int hId = HunterIndex(m);
    if (CanityRules256Active()) {
        if (m->stun > 0) {
            Pred256SetChasing(hId, 0);
            Pred256SetAction(hId, PRED_ACT_STAGGER, m->stun);
        } else if (m->state == 1) {
            if (!Pred256CanChase(hId)) {
                HunterStartSearch(m, 3.0f);
                Pred256SetAction(hId, PRED_ACT_SEARCH, 3.0f);
            } else {
                Pred256SetChasing(hId, 1);
                Pred256SetAction(hId, PRED_ACT_CHASE, 0.5f);
            }
        } else {
            Pred256SetChasing(hId, 0);
            Pred256SetAction(hId, m->state == 2 ? PRED_ACT_SEARCH : PRED_ACT_PATROL, 1.0f);
        }
    }
    if(m->stun>0){ m->stun=fmaxf(0,m->stun-dt);return 0; }
    m->repath-=dt;
    if(m->state==1){
        float limit=(HUNT_CHASE_MAX+ThreatChaseBonus())*
                   (HunterIndex(m)==2?HUNTER3_CHASE_MUL:1)+(EventBloodMoon()?1:0);
        m->huntTimer+=dt;
        if(Dist2(m->x,m->y,m->tx,m->ty)<.45f &&
           (int)m->x==(int)m->tx && (int)m->y==(int)m->ty){
            HunterStartSearch(m,3.5f);
        }else if(!CampaignNoGiveUp() && m->huntTimer>limit){
            HunterStartSearch(m,6.f);
        }else if(m->pathIdx>=m->pathLen && m->repath<=0){
            MonPathFor(m,(int)m->x,(int)m->y,(int)m->tx,(int)m->ty); m->repath=.30f;
        }
    }else if(m->state==2){
        m->stateTimer-=dt;m->memAge+=dt;
        if(m->stateTimer<=0)HunterStartPatrol(m);
        else if(m->pathIdx>=m->pathLen && m->repath<=0){
            MonsterSearchAround(m,m->memX,m->memY); m->repath=.35f;
        }
    }else{
        m->wanderTimer-=dt;
        if(m->wanderTimer<=0 && m->pathIdx>=m->pathLen){
            m->wanderTimer=2.5f+(float)(DailyCandidateSimRandom()%25)/10.f;
            MonsterWanderFor(m);
        }
    }
    return 1;
}
/* This is a swept, radius-aware move, not merely a test of the destination
   tile. A door closing between two polls cannot drag a body through it. */
static int MonLeg(Monster *m,float x,float y,float *budget){
    float dx=x-m->x,dy=y-m->y,d=hypotf(dx,dy);
    if(d<.005f)return 1;
    float travel=fminf(d,*budget),done=0,ox=m->x,oy=m->y;
    while(done+.00001f<travel){
        float next=fminf(travel,done+.10f),nx=ox+dx*(next/d),ny=oy+dy*(next/d);
        if(Blocked(nx,ny)||!AiLaneClear(m->x,m->y,nx,ny)||Env256MovementSegmentBlocked(m->x,m->y,nx,ny)){*budget-=done;return -1;}
        m->x=nx;m->y=ny;done=next;
    }
    *budget-=done;return travel>=d-.005f;
}
static void HunterFollowBudget(Monster *m,float budget){
    for(int hops=0;hops<=MON_MAXPATH && budget>.0001f && m->pathIdx<m->pathLen;hops++){
        AimAlongRoute(m);
        int x=m->path[m->pathIdx][0],y=m->path[m->pathIdx][1];
        if(Blocked(x+.5f,y+.5f)){ HunterClearPath(m);break; }
        int moved=MonLeg(m,x+.5f,y+.5f,&budget);
        if(moved<0){
            /* A changed destination at an elbow can cut a corner mid-cell.
               Recover the current tile centre, then replan to the last cue. */
            MonLeg(m,(int)m->x+.5f,(int)m->y+.5f,&budget);
            HunterClearPath(m);break;
        }
        if(!moved)break;
        m->pathIdx++;
    }
    if(budget>.0001f && m->state==1 && m->pathIdx>=m->pathLen &&
       (((int)m->x==(int)m->tx && (int)m->y==(int)m->ty) ||
        (RoomBarrierNewLayout()&&Dist2(m->x,m->y,m->tx,m->ty)<2.25f&&AiLaneClear(m->x,m->y,m->tx,m->ty))))
        MonLeg(m,m->tx,m->ty,&budget);
}

static void HunterFollowPath(Monster *m,float dt){
    float budget=m->speed*dt*GoldSpeedMul()*
        fminf(ProtocolHunterMul(m,0), Tact256GlueSpeedMulFor(0, m->x, m->y));
    HunterFollowBudget(m,budget);
}
#ifndef CANITY_WEB
/* No single-player position, speed buffs or global aim in authoritative movement. */
void CoopMonsterFollowCue(Monster *m,float budget,float dt){
    if(!m || !(budget>0) || !(dt>0))return;
    const float ox=m->x,oy=m->y; int tx=(int)m->tx,ty=(int)m->ty;
    m->repath=fmaxf(0,m->repath-dt);
    if(tx==(int)m->x && ty==(int)m->y){
        MonLeg(m,m->tx,m->ty,&budget); m->pathLen=m->pathIdx=0;
    }else{
        int last=m->pathLen-1;
        if(m->repath<=0 && (m->pathIdx>=m->pathLen || last<0 ||
             m->path[last][0]!=tx || m->path[last][1]!=ty)){
            MonPathFor(m,(int)m->x,(int)m->y,tx,ty); m->repath=.35f;
        }
        HunterFollowBudget(m,budget);
    }
    float dx=m->x-ox,dy=m->y-oy;
    if(fabsf(dx)+fabsf(dy)>.00001f){m->facing=atan2f(dy,dx);m->walkPhase+=hypotf(dx,dy)*3.5f;}
}
#endif

static int HunterResolveContact(Monster* M, float dt) {
    (void)dt;
    /* 靠近时发出低吼（也是给玩家的听觉提示） */
    if(!M->active || hiddenIn>=0 || playerInSafe || M->stun>0)return 1;
    float pd2 = Dist2(M->x, M->y, posX, posY);
    if(!VerticalContact(M->x,M->y,posX,posY))pd2=1e9f;
    if(pd2<MONSTER_CATCH_R*MONSTER_CATCH_R && !HasLOS(M->x,M->y,posX,posY))return 1;


    /* 抓到玩家：掉理智 + 怪被弹开（以后可以换成真正的地图事件） */
    if (!playerInSafe && !PlayerInsidePoweredExitSafety() &&
        M->hitCooldown <= 0.0f && pd2 < MONSTER_CATCH_R * MONSTER_CATCH_R) {
        if(CanityRules256Active() && HunterIndex(M)==0){
            int id=HunterIndex(M);
            if(Pred256GetAction(id)!=PRED_ACT_WINDUP){
                Pred256SetAction(id,PRED_ACT_WINDUP,.36f);
                if(!monsterMuted)AudioPlayWorld(SFX_HUNTER_STEP_2,M->x,M->y,.75f,6,2);
                return 1;
            }
            if(Pred256ActionRemaining(id)>0)return 1;
            Pred256SetAction(id,PRED_ACT_ATTACK,.6f);
        }
        /* v1.8：被抓的惩罚随层数增长，且受局内"铁皮"减免 */
        float catchLoss = CatchSanityPeek();   /* v2.4.93 递增档位 */
        /* v3.0：**藏在柜子里 = 完全抓不到**。
           原来只包住了扣理智那一行，后面的红屏/尖叫/tookDamage/
           怪物重生全在 if 外照跑 —— 怪贴到 0.55 格内照样红屏，
           而且 tookDamage=1 会让 PERFECT ESCAPE 成就失效。 */
        /* Persistent PLAY DEAD: once per run. */
        {


            /* The persistent skill tree owns PLAY DEAD. */
            if (PlayDeadAvailable() && !playDeadUsed) {
                playDeadUsed = 1;
                M->stun = 2.5f;
                M->state = 0;
                M->pathLen = 0;
                M->hitCooldown = 2.5f;
                (void)0; /* No encounter-toast timer. */
                PlaySfx(SFX_HEART, 1.0f);
                uiDirty = 1;
                return 0;
            }
        }

        if (hiddenIn < 0) {
            /* v3.0：厚皮三层叠加 —— 改造树 -15%、局内 THICK HIDE -35% */
            float scaledCatch = catchLoss * Pred256TierDamageMul(CurrentRunThreatTier());
            sanity -= Plan20PawnInterruptHit(RelicContactLoss(ProtocolContactLoss(scaledCatch * RunDamageTakenMul() * BenchFearDamageMul(), scaledCatch),currentLevel));
            if (CanityRules256Active()) {
                Pred256NotePlayerCaught();
                Sys256DossierCaughtActor(HunterIndex(M));
                Pred256SetAction(HunterIndex(M), PRED_ACT_ATTACK, 0.6f);
            }
            CatchCountBump();   /* v2.4.93：这一次记账，下次更疼 */
            {  CatchCountBumpRun(); }
            {  BestiaryMarkCaught(BST_ID_HUNTER); BestiaryNoteFloor(BST_ID_HUNTER,currentLevel); }   /* 图鉴：任何一只听声鬼抓到都算 */
            ResetHunterPursuitAfterCatch();
            if(SkillCounterBackOwned())retaliateT=3;

            /* ============================================================
             * **第 2 只（矮个子）的特殊能力：撞到就挂 20% 减速**
             * ------------------------------------------------------------
             * 它耳朵只有 75%，但一旦贴上来就让你瘸一阵 ——
             * 三只里它是唯一会"留下持续后果"的。
             * 走现成的 FX_SLOW 通道（game.c: slowMul = 1 - strength*0.45），
             * 所以 0.20 / 0.45 ≈ 0.444 正好等于 20% 减速。
             * ============================================================ */
            if (HunterIndex(M) == 1) {

                ApplyHunterSlow(HUNTER2_SLOW_PCT/.45f,HUNTER2_SLOW_T);
            }

    AddHitFlash(0.85f);          /* v2.1：被抓的红闪 */
    AddShake(0.30f, 0.22f);
    MonsterContactCue();
        if (sanity < 0.0f) sanity = 0.0f;

        {  floorTookDamage = 1; }
        tookDamage = 1;
        healFlash = 0.18f;
        if (M == &monHunters[0]) {
            SpawnMonster();          /* 第一只：重生并换位置（老行为） */
        } else if(CanityRules256Active()) {
            SpecialistDepart(M);
            return 0; /* do not animate a sweep from old body to the new spawn */
        } else {
            /* Archived rules retain their earlier contact knockback. */
            M->hitCooldown = HitCooldownFor(currentLevel);
            KnockbackMonster(M);
        }
        }
    }
    /* v3.0：用实际位移更新朝向和走路相位（全局 M 单例） */
    
    return 1;
}

static void HunterUpdateFacing(Monster* M, float dt) {
    float dx=M->x-M->prevX,dy=M->y-M->prevY,d2=dx*dx+dy*dy;
    if(d2>1.e-7f){
        M->facing=atan2f(dy,dx);M->walkPhase+=sqrtf(d2)*3.5f;
        if(M->walkPhase>1000.f)M->walkPhase-=1000.f;
    }
    if(d2>(.04f*dt)*(.04f*dt))M->stillTimer=0;
    else if((M->stillTimer+=dt)>2.f){
        if(M->state==1)HunterStartSearch(M,3.5f);
        else if(M->state==2){HunterClearPath(M);M->stillTimer=0;}
        else {M->wanderTimer=0;HunterClearPath(M);M->stillTimer=0;}
    }
    M->prevX=M->x;M->prevY=M->y;
}

/* A board can straddle the spawn centre or be restored after its actor.
   Move only within the same walkable cell neighbourhood and preserve the
   side of the board. Never relocate through a maze wall. */
static int clearHunterBoard7(Monster *m){
    if(!CanityRules256Active() || !m->active)return 0;
    for(int j=0;j<Env256WorldObjectCount();j++){
        const EnvWorldObject *o=Env256WorldObjectAt(j);
        if(!o || o->kind!=ENV_OBJ_DECAYED_PLANK || !o->active || o->state ||
            Dist2(m->x,m->y,o->x,o->y)>1.1f)continue;
        RoomBarrierShape wall;
        if(!RoomBarrierFromObject(o,&wall)||!RoomBarrierContains(&wall,m->x,m->y))continue;
        float ax=wall.g.axisX,ay=wall.g.axisY;
        float side=(m->x-o->x)*ay-(m->y-o->y)*ax;
        float along=(m->x-o->x)*ax+(m->y-o->y)*ay;
        for(int s=0;s<2;s++){
            if(s && fabsf(side)>.01f)break;
            float sign=(side<0?-1.f:1.f)*(s?-1.f:1.f);
            for(int k=0;k<9;k++){
                float offset=along+((k+1)/2)*(k%2?.14f:-.14f);
                float x=o->x+ax*offset+ay*.37f*sign,y=o->y+ay*offset-ax*.37f*sign;
                if(Blocked(x,y)||!VerticalContact(m->x,m->y,x,y) || Dist2(x,y,posX,posY)<.30f)continue;
                int valid=1;
                for(int t=1;t<=6;t++){
                    float a=m->x+(x-m->x)*t/6.f,b=m->y+(y-m->y)*t/6.f;
                    if(worldMap[(int)b][(int)a] || PropBlocksAt((int)a,(int)b)){valid=0;break;}
                }
                if(!valid)continue;
                m->prevX=m->x=x;m->prevY=m->y=y;HunterClearPath(m);
                m->hitCooldown=fmaxf(.35f,m->hitCooldown);m->stillTimer=0;return 1;
            }
        }
    }
    return 0;
}
static void UpdateOneHunter(Monster* M, float dt) {
    if(clearHunterBoard7(M))return;
    if (trainingMode && !PracticeDrillActive256()) {
        M->speed = 0;
        M->stun = fmaxf(0, M->stun - dt);
        return;
    }
    if (EventEntranceProtected()) return;
    if(CanityRules256Active() && HunterIndex(M)>0 && !M->active && M->hitCooldown>0){
        M->hitCooldown-=dt;
        if(M->hitCooldown<=0 && !RespawnSpecialist(M))M->hitCooldown=1.f;
        return;
    }
    if (M->active) M->speed = HunterMoveSpeed((int)(M-monHunters),currentLevel,modSpeedMul*(EventBloodMoon()?1.06f:1),ThreatEffective());
    /* Plant the hunter through the tell. A dodge, cover or stun cancels this grab. */
    if(CanityRules256Active() && HunterIndex(M)==0 && M->active && Pred256GetAction(HunterIndex(M))==PRED_ACT_WINDUP){
        int id=HunterIndex(M);
        if(hiddenIn>=0 || playerInSafe || PlayerInsidePoweredExitSafety() || M->stun>0 ||
           M->hitCooldown>0 || !VerticalContact(posX,posY,M->x,M->y) || Dist2(posX,posY,M->x,M->y)>=MONSTER_CATCH_R*MONSTER_CATCH_R ||
           !HasLOS(M->x,M->y,posX,posY)){
            M->hitCooldown=fmaxf(M->hitCooldown,.45f);
            Pred256SetAction(id,PRED_ACT_SEARCH,.45f);
        }else{
            HunterResolveContact(M,dt);
            return;
        }
    }
    HunterPerceive(M, dt);
    float oldX7=M->x,oldY7=M->y;
    if(M->stun<=0 && EvolutionHunterOverride(M,dt)){
        if((oldX7!=M->x||oldY7!=M->y) && Env256MovementSegmentBlocked(oldX7,oldY7,M->x,M->y)){
            M->x=oldX7;M->y=oldY7;HunterClearPath(M);
        }
        return;
    }
    if (!HunterUpdateState(M, dt)) return;
    float previousX = M->x, previousY = M->y;
    HunterFollowPath(M, dt);
    if (CanityRules256Active() && Dist2(previousX, previousY, M->x, M->y) > 0.000001f)
        Env256OnActorMoveThrough(M->x, M->y, 0);
    int hunter = (int)(M - monHunters);
    if ((hunter > 0 || VHOpen()) && !monsterMuted && Dist2(previousX, previousY, M->x, M->y) > .000001f) {
        static float stepTime[MON_HUNTER_MAX];
        float interval = hunter == 1 ? .42f : .57f;
        stepTime[hunter] += dt;
        if (stepTime[hunter] >= interval) {
            stepTime[hunter] = 0;
            AudioPlayWorld(hunter == 1 ? SFX_HUNTER_STEP_2 : SFX_HUNTER_STEP_3,
                           M->x, M->y, hunter == 1 ? .82f : .77f, 15, 1);
        }
    }
    if (!HunterResolveContact(M, dt)) return;
    HunterUpdateFacing(M, dt);
}



/* 三个入口都是薄壳 —— 逻辑只有一份（UpdateOneHunter）。
   原来 UpdateMonster / UpdateMonster2 是 96% 相同的两份拷贝，
   第二只漏了冷却、漏了「永不放弃」，都是复制粘贴带出来的。 */
void UpdateMonster (float dt) { UpdateOneHunter(&monHunters[0], dt); }
void UpdateMonster2(float dt) { UpdateOneHunter(&monHunters[1], dt); }
void UpdateMonster3(float dt) { UpdateOneHunter(&monHunters[2], dt); }




/* ------------------------------------------------------------------ */
/* 玻璃瓶命中怪物                                                       */
/* ------------------------------------------------------------------ */

/* 让被砸中的怪后退（沿「远离玩家」的方向），并进入硬直。
   后退距离要够明显 —— 玩家需要从反馈里知道「我打中了」。 */
static void KnockbackMonster(Monster* m) {
    float dx = m->x - posX, dy = m->y - posY;
    float d = sqrtf(dx * dx + dy * dy);
    if (d < 0.001f) { dx = -dirX; dy = -dirY; d = 1.0f; }
    else { dx /= d; dy /= d; }

    /* 沿反方向找第一个能站住的位置 */
    for (int step = 3; step >= 1; step--) {
        float nx = m->x + dx * MONSTER_FLEE_DIST * (float)step / 3.0f;
        float ny = m->y + dy * MONSTER_FLEE_DIST * (float)step / 3.0f;
        if (AiMoveAllowed(m->x,m->y,nx,ny) && HasLOS(m->x,m->y,nx,ny)) { m->x = nx; m->y = ny; break; }
    }
    /* v2.7：接上 STAGGER（瓶子硬直 +0.2s/级）。原来这里写死 MONSTER_STUN，
       导致技能树里买了 STAGGER 完全没反应。 */
    m->stun = MONSTER_STUN;
    m->pathLen = 0;
    m->pathIdx = 0;
    m->state = 0;              /* 被打断，重新游荡 */
    m->wanderTimer = 0.6f;
}

/* 玻璃瓶命中一只怪。返回 1 表示命中。 */
/* v1.15 伤害结算。
   base  基础伤害
   type  伤害类型（决定吃哪条抗性）
   sx,sy 伤害来源位置（用于判定背刺：来源在怪的背后 → ×1.5） */
extern int g_dmgIgnoreArmor;   /* v1.16：1 = 本次伤害无视护甲（酸瓶） */

/* v2.1：怪物血量随层成长。第 1 层 60，第 10 层 240。
   武器满蓄力 59/39/72 → 开局 1~2 击，第 10 层 3~6 击，
   熟练度（+24%）和配件（×1.5）第一次有了可观察的效果。 */

#if NO_COMBAT
/* v3.0 逃生试炼：**攻击不再造成伤害**。
   打中怪物只制造噪音（把附近的追捕者引过来）+ 短暂硬直。
   玩家永远不会「打死」任何东西 —— 这是逃生类的核心前提。 */
int ApplyDamage(Monster* m, int base, int type, float sx, float sy) {
    (void)base; (void)type; (void)sx; (void)sy;
    if (!m || !m->active) return 0;
    MakeNoise(m->x, m->y, 14.0f);
    m->stun = 0.35f;
    {  throwHitCountRun++; }   /* v7：PITCHER 成就用 */
    PlaySfx(SFX_GLASS, 0.5f);
    SpawnParticles(m->x, m->y, 2);
    return 0;
}
/* v2.4.7 删除死代码：NO_COMBAT=1 时上面那段就够了，
   这里原来是完整的伤害/抗性/护甲/背刺结算管线（146 行），
   因为条件编译永远不参与编译。留着只会让人以为战斗系统还在 —— 
   谁哪天把 NO_COMBAT 翻成 0，那套逻辑会突然复活，而 UI 和平衡全按「打不死」写的。 */
#endif  /* NO_COMBAT */

/* ================================================================== */
/* v1.8 偷电怪：不造成直接伤害，只悄悄抽电；只有手电照到才可见          */
/* ================================================================== */
Leech leeches[LEECH_MAX];

void ResetLeeches(void) {
    for (int i = 0; i < LEECH_MAX; i++) {
        leeches[i].active = 0;
        leeches[i].x = leeches[i].y = 0.0f;
        leeches[i].age = leeches[i].repelTimer = leeches[i].litTimer = 0.0f;
    }
}

/* Battery leech spawning is retired. Legacy state can still be cleared/read. */

/* 最近偷电怪的距离平方（HUD / 声音提示用） */
int LeechNearestDist2(void) {
    float best = -1.0f;
    for (int i = 0; i < LEECH_MAX; i++) {
        if (!leeches[i].active) continue;
        float d = Dist2(posX, posY, leeches[i].x, leeches[i].y);
        if (best < 0.0f || d < best) best = d;
    }
    if (best < 0.0f) return -1;
    return (int)best;
}

void UpdateLeech(float dt) {
    for (int i = 0; i < LEECH_MAX; i++) {
        Leech* L = &leeches[i];
        if (!L->active) continue;
        L->age += dt;
        L->draining = 0;

        /* v1.8：手电照住 0.6 秒 → 直接逃走消失。
           必须放在最前面：下面"被照退避"那一支会 continue，
           放在后面的话计时永远累积不到（第一版就踩了这个坑）。 */
        {
            float ldx = L->x - posX, ldy = L->y - posY;
            float ld2 = ldx * ldx + ldy * ldy;
            int lit = 0;
            if (flashlightOn && battery > 0.0f && ld2 < 64.0f) {
                float ang = atan2f(ldy, ldx), face = atan2f(dirY, dirX);
                float diff = ang - face;
                while (diff > 3.14159f) diff -= 6.28318f;
                while (diff < -3.14159f) diff += 6.28318f;
                /* 不要求严格视线：它在墙后也能偷电，玩家举着手电对着它照
                   就应该算数（否则会出现"照了没反应"的怪异手感）。 */
                if (fabsf(diff) < 0.6f) lit = 1;
            }
            if (lit) {
                L->litTimer += dt;
                if (L->litTimer >= 0.6f) {
                    L->active = 0;
                    if (!monsterMuted) PlaySfx(SFX_SCREAM, 0.55f);
                    continue;
                }
            } else {
                L->litTimer -= dt * 0.5f;
                if (L->litTimer < 0.0f) L->litTimer = 0.0f;
            }
        }
        if (L->repelTimer > 0.0f) {
            L->repelTimer -= dt;
            /* 被手电照着就后退 */
            float dx = L->x - posX, dy = L->y - posY;
            float d = sqrtf(dx * dx + dy * dy);
            if (d > 0.01f) {
                L->x += dx / d * 1.2f * dt;
                L->y += dy / d * 1.2f * dt;
            }
            continue;
        }
        /* 速度随时间成长，上限 1.7（永远慢于玩家 2.0） */
        float sp = LEECH_SPEED_BASE + LEECH_SPEED_GROW * L->age;
        if (sp > LEECH_SPEED_CAP) sp = LEECH_SPEED_CAP;
        if (levelMod >= 0 && levelMod == 1) sp *= LEECH_HUNTED_MUL;   /* HUNTED 词条 */

        float dx = posX - L->x, dy = posY - L->y;
        float d = sqrtf(dx * dx + dy * dy);
        if (d > LEECH_RANGE) {
            /* 追玩家，但会被墙挡住（简单轴分离） */
            float nx = L->x + dx / d * sp * dt;
            float ny = L->y + dy / d * sp * dt;
            if (AiMoveAllowed(L->x,L->y,nx,L->y)) L->x = nx;
            if (AiMoveAllowed(L->x,L->y,L->x,ny)) L->y = ny;
        } else if (!playerInSafe) {
            /* 范围内：抽电（安全屋里不抽） */
            float rate = LEECH_DRAIN_BASE + LEECH_DRAIN_STEP * (float)currentLevel;
            if (rate > LEECH_DRAIN_CAP) rate = LEECH_DRAIN_CAP;
            battery -= rate * dt;
            if (battery < 0.0f) battery = 0.0f;
            L->draining = 1;
        }

    }
}

/* v47: restore spawn ownership with the restored population so future respawns
   cannot replace an actor to which a saved role effect is already bound. */
void RoleHunterClockCapture(int32_t *count,float *elapsed,float *breath) {
    *count=s_hunterSpawned; *elapsed=s_hunterSpawnT; *breath=s_breathT;
}
void RoleHunterClockApply(int32_t count,float elapsed,float breath) {
    s_hunterSpawned=count; s_hunterSpawnT=elapsed; s_breathT=breath;
}

/* A collapsed floor is a proposal until its map and actor anchors pass. */
void CollapseHunterState(int restore){
    static struct {StatusFx fx[FX_COUNT],slow;int s_catchCountFloor;int s_catchCountRun;float s_hunterSpawnT;float s_breathT;int s_hunterSpawned;} snap;
    if(!restore){memcpy(snap.fx,g_fx,sizeof g_fx);snap.slow=hunterSlow;snap.s_catchCountFloor=s_catchCountFloor;snap.s_catchCountRun=s_catchCountRun;snap.s_hunterSpawnT=s_hunterSpawnT;snap.s_breathT=s_breathT;snap.s_hunterSpawned=s_hunterSpawned;return;}
    memcpy(g_fx,snap.fx,sizeof g_fx);hunterSlow=snap.slow;s_catchCountFloor=snap.s_catchCountFloor;s_catchCountRun=snap.s_catchCountRun;s_hunterSpawnT=snap.s_hunterSpawnT;s_breathT=snap.s_breathT;s_hunterSpawned=snap.s_hunterSpawned;
}

#ifdef _WIN32
#include "network/net_room_image.h"
/* Mutable room-owned simulation state; do not include OS handles or profiles. */
void RoomFields_entity(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(g_fx); FIELD(g_prev); FIELD(battery); FIELD(dirX); FIELD(dirY); FIELD(flashlightOn);
    FIELD(hunterSlow); FIELD(jumperControlT); FIELD(jumperMashLeft); FIELD(jumperMashTimer);
    FIELD(jumperPhase); FIELD(jumperQteKey); FIELD(jumperResolved); FIELD(jumperSpawnedRun);
    FIELD(jumperTimer); FIELD(jumperTrigger); FIELD(leeches); FIELD(lightBeasts);
    FIELD(monHunters); FIELD(noiseDisplay); FIELD(noiseDisplayTimer); FIELD(noiseSrcX);
    FIELD(noiseSrcY); FIELD(parasite); FIELD(planeX); FIELD(planeY);
    FIELD(posX); FIELD(posY); FIELD(s_breathT); FIELD(s_catchCountFloor);
    FIELD(s_catchCountRun); FIELD(s_hunterSpawned); FIELD(s_hunterSpawnT); FIELD(sanity);
    FIELD(scavSlowSeconds); FIELD(sprinting); FIELD(stamina); FIELD(staminaIdle);
#undef FIELD
}
#endif
