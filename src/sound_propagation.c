#include "vertical258.h"
/* CANITY — 声学传播实现（v2.4-beta B03）
 *
 * 4 向 BFS，代价 = 步数。576 个格子，一次 BFS 是微秒级。
 * 缓存按"源格"命中：同一发声音被 8 只怪查询只建一次场。
 */
#include "common.h"
#include "sound_propagation.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"

static int s_cost[PROP_CELLS];
static int s_topology[MAP_HEIGHT][MAP_WIDTH];
static int s_storyCount;
static int s_srcCell = -1;       /* The cached source cell; -1 means no field. */
static int s_buildCount = 0;     /* 真正跑过几次 BFS */

static int CellIndex(int cx, int cy) {
    return cy * MAP_WIDTH + cx;
}
static int CellAt(float x, float y) {
    /* The positive bounds check also rejects NaN and infinities before conversion. */
    if (!(x >= 0.0f && x < MAP_WIDTH && y >= 0.0f && y < MAP_HEIGHT)) return -1;
    return CellIndex((int)x, (int)y);
}
static int IsOpen(int cx, int cy) {
    if (cx < 0 || cy < 0 || cx >= MAP_WIDTH || cy >= MAP_HEIGHT) return 0;
    return worldMap[cy][cx] ? 0 : 1;
}

void SoundPropReset(void) {
    s_srcCell = -1;
    s_buildCount = 0;
    for (int i = 0; i < PROP_CELLS; i++) s_cost[i] = PROP_UNREACHABLE;
}

/* 4 向 BFS。用普通队列（格数固定 576，不需要环形缓冲的花哨写法）。 */
static void BuildFrom(int scx, int scy) {
    for (int i = 0; i < PROP_CELLS; i++) s_cost[i] = PROP_UNREACHABLE;

    if (!IsOpen(scx, scy)) {
        /* 声源落在墙里：仍然允许"贴墙发声" —— 退而求其次，
           把源格当作可达，并放宽成 8 邻域的第一步。
           现实中这只会发生在投掷物卡进墙角的极端情况。 */
        s_srcCell = CellIndex(scx, scy);
        return;
    }

    static int queue[PROP_CELLS];
    int head = 0, tail = 0;
    int si = CellIndex(scx, scy);
    s_cost[si] = 0;
    queue[tail++] = si;

    while (head < tail) {
        VHSoundVisit();
        int idx = queue[head++];
        int cx = idx % MAP_WIDTH;
        int cy = idx / MAP_WIDTH;
        int nd = s_cost[idx] + 1;

        /* 4 向 */
        static const int kDx[4] = { 1, -1, 0, 0 };
        static const int kDy[4] = { 0, 0, 1, -1 };
        for (int d = 0; d < 4; d++) {
            int nx = cx + kDx[d], ny = cy + kDy[d];
            if (!IsOpen(nx, ny)) continue;
            /* A flattened-map neighbour across a slab is not a sound edge.
               Adjacent legal stair treads differ by less than the physical
               contact height, so authentic staircase routes stay connected. */
            if(VerticalActive()&&!VerticalContact(cx+.5f,cy+.5f,nx+.5f,ny+.5f))continue;
            int ni = CellIndex(nx, ny);
            if (s_cost[ni] != PROP_UNREACHABLE) continue;
            s_cost[ni] = nd;
            if (tail < PROP_CELLS) queue[tail++] = ni;
        }
    }

    s_srcCell = si;
    s_buildCount++;
}

void SoundPropBuild(float sx, float sy) {
    int source = CellAt(sx, sy);
    if (source < 0) {
        s_srcCell = -1;
        return;
    }
    if (s_srcCell == source && s_storyCount==VHDeckCount() && !memcmp(s_topology, worldMap, sizeof s_topology)) return;
    s_storyCount=VHDeckCount();
    /* The grid is shared by map generation, collapse rollback and save loading. */
    memcpy(s_topology, worldMap, sizeof s_topology);
    BuildFrom(source % MAP_WIDTH, source / MAP_WIDTH);
}

int SoundPropCostAt(float x, float y) {
    if (s_srcCell < 0) return PROP_UNREACHABLE;
    int target = CellAt(x, y);
    return target < 0 ? PROP_UNREACHABLE : s_cost[target];
}

int SoundPropSourceCell(void) { return s_srcCell; }
int SoundPropBuildCount(void) { return s_buildCount; }

/* ==================================================================
 * 对外唯一入口
 * ------------------------------------------------------------------
 * 衰减模型刻意做成"**两条路取更弱的那条**"：
 *   ① 直线距离 —— 贴着声源时更符合直觉（声音是往四周散开的）
 *   ② 路径步数 —— 绕墙时迅速变弱（这是 B03 的全部意义）
 *
 * 为什么不只用路径：走廊拐角处步数会比直线大很多，
 * 只用路径会让"拐一个弯"听起来像"隔了一整层"。
 * 取两者的较大值当有效距离，正好是"要么近、要么直"。
 * ================================================================== */
float SoundReach(float sx, float sy, float tx, float ty, float maxRadius) {
    SoundPropBuild(sx, sy);
    return SoundReachBuilt(sx, sy, tx, ty, maxRadius);
}

float SoundReachBuilt(float sx, float sy, float tx, float ty, float maxRadius) {
    if (!(maxRadius > 0.01f) || !isfinite(maxRadius) ||
        !isfinite(sx) || !isfinite(sy) || !isfinite(tx) || !isfinite(ty)) return 0.0f;
    /* Never score a different listener with the previous source's path lengths. */
    if (CellAt(sx, sy) != s_srcCell) SoundPropBuild(sx, sy);
    float dx = tx - sx, dy = ty - sy;
    float straight = sqrtf(dx * dx + dy * dy);

    int steps = SoundPropCostAt(tx, ty);
    float effDist;
    if (steps == PROP_UNREACHABLE) {
        if(VerticalActive()&&!VerticalContact(sx,sy,tx,ty))return 0;
        /* 走不过去（封闭房间 / 层外）：
           只有贴得非常近才给一点点（等同于"隔墙也听得见一点动静"）。 */
        effDist = straight * 3.0f + maxRadius * 0.5f;
    } else {
        float path = (float)steps;
        effDist = (path > straight) ? path : straight;
    }

    if (effDist >= maxRadius) return 0.0f;
    float k = 1.0f - effDist / maxRadius;
    return k * k;                                /* 平方：近处更突出 */
}

int SoundPropRouteWorld(float sx,float sy,float *tx,float *ty,float maxRadius){
    if(!tx||!ty)return 0;
    if(!VerticalActive()||VerticalContact(sx,sy,*tx,*ty))return 1;
    if(CellAt(sx,sy)<0||CellAt(*tx,*ty)<0||!isfinite(maxRadius)||maxRadius<=0)return 0;
    SoundPropBuild(*tx,*ty);
    int steps=SoundPropCostAt(sx,sy);
    if(steps==PROP_UNREACHABLE||steps<1||steps>=maxRadius)return 0;
    int cx=(int)sx,cy=(int)sy;
    static const int dx[4]={1,-1,0,0},dy[4]={0,0,1,-1};
    for(int j=0;j<4;j++){
        float x=cx+dx[j]+.5f,y=cy+dy[j]+.5f;
        if(!VerticalContact(cx+.5f,cy+.5f,x,y)||SoundPropCostAt(x,y)!=steps-1)continue;
        float vx=x-sx,vy=y-sy,d=hypotf(vx,vy);
        if(d<.001f)continue;
        *tx=sx+vx/d*steps;*ty=sy+vy/d*steps;
        return 1;
    }
    return 0;
}

#ifdef _WIN32
#include "network/net_room_image.h"
/* Mutable room-owned simulation state; do not include OS handles or profiles. */
void RoomFields_sound_propagation(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(s_cost); FIELD(s_srcCell); FIELD(s_storyCount); FIELD(s_topology);
#undef FIELD
}
#endif
