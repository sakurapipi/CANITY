/* CANITY — 地图校验器实现（v2.4-rc C07）
 *
 * 全部是只读遍历 + 一次 BFS，不分配、不写、不调 rand()。
 * 所以在游戏里、在测试里、在洪泛工具里都能安全调用。
 */
#include "common.h"
#include "map_topology.h"
#include "map_validator.h"
#include "cell_meta.h"
#include "map_rooms.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "entity.h"
#include "present_api.h"

static void SetErr(MapCheck* m, const char* msg) {
    if (!m || m->firstError[0]) return;
    int i = 0;
    while (msg[i] && i < (int)sizeof(m->firstError) - 1) {
        m->firstError[i] = msg[i];
        i++;
    }
    m->firstError[i] = 0;
}

void MapValidate(MapCheck* out) {
    if (!out) return;
    int i;
    for (i = 0; i < (int)sizeof(*out); i++) ((char*)out)[i] = 0;
    out->ok = 1;

    /* ---- ① 出生点 ---- */
    if (worldMap[1][1]) {
        out->spawnOpen = 0;
        out->ok = 0;
        SetErr(out, "spawn cell is a wall");
    } else {
        out->spawnOpen = 1;
    }

    /* ---- ② BFS：从出生点出发，墙与**挡路家具**都算障碍 ---- */
    static int seen[MAP_HEIGHT][MAP_WIDTH];
    static int qx[MAP_WIDTH * MAP_HEIGHT], qy[MAP_WIDTH * MAP_HEIGHT];
    for (int y = 0; y < MAP_HEIGHT; y++)
        for (int x = 0; x < MAP_WIDTH; x++) seen[y][x] = 0;

    int head = 0, tail = 0;
    if (!worldMap[1][1]) {
        seen[1][1] = 1; qx[tail] = 1; qy[tail] = 1; tail++;
    }
    while (head < tail) {
        int cx = qx[head], cy = qy[head]; head++;
        static const int dxs[4] = { 1, -1, 0, 0 };
        static const int dys[4] = { 0, 0, 1, -1 };
        for (int k = 0; k < 4; k++) {
            int nx = cx + dxs[k], ny = cy + dys[k];
            if (nx < 0 || ny < 0 || nx >= MAP_WIDTH || ny >= MAP_HEIGHT) continue;
            if (seen[ny][nx] || worldMap[ny][nx]) continue;
            if (PropBlocksAt(nx, ny)) continue;
            seen[ny][nx] = 1;
            qx[tail] = nx; qy[tail] = ny; tail++;
        }
    }

    /* ---- ③ 房间地板格必须全部可达 ---- */
    for (int y = 0; y < MAP_HEIGHT; y++)
        for (int x = 0; x < MAP_WIDTH; x++) {
            if (cellMeta[y][x].roomId == 0) continue;
            if (worldMap[y][x]) continue;
            if (PropBlocksAt(x, y)) continue;
            out->roomFloorCells++;
            if (!seen[y][x]) out->roomCellsUnreachable++;
        }
    out->rooms = RoomCount();
    if (out->roomCellsUnreachable > 0) {
        out->ok = 0;
        SetErr(out, "room floor cells unreachable");
    }

    /* ---- ④ 家具不许压墙、不许跑到房间外 ---- */
    {


        out->propCount = roomPropCount;
        for (int k = 0; k < roomPropCount && k < MAX_ROOM_PROPS; k++) {
            if (!roomProps[k].active) continue;
            int cx = (int)roomProps[k].x, cy = (int)roomProps[k].y;
            if (cx < 0 || cy < 0 || cx >= MAP_WIDTH || cy >= MAP_HEIGHT) { out->propsOnWall++; continue; }
            if (worldMap[cy][cx]) out->propsOnWall++;
            if (cellMeta[cy][cx].roomId == 0) out->propsOutsideRoom++;
        }
        if (out->propsOnWall > 0) { out->ok = 0; SetErr(out, "a room prop sits on a wall"); }
        if (out->propsOutsideRoom > 0) { out->ok = 0; SetErr(out, "a room prop sits outside its room"); }
    }

    /* ---- ⑤ 全图连通性：孤立空地太多说明生成器把地图切碎了 ---- */
    for (int y = 1; y < MAP_HEIGHT - 1; y++)
        for (int x = 1; x < MAP_WIDTH - 1; x++) {
            if (worldMap[y][x] || PropBlocksAt(x,y)) continue;
            out->floors++;
            if (!seen[y][x]) out->isolatedFloors++;
        }

    /* ---- ⑥ 出口可达 ---- */
    {
        int ex = (int)exitX, ey = (int)exitY;
        if (ex < 0 || ey < 0 || ex >= MAP_WIDTH || ey >= MAP_HEIGHT) {
            out->exitReachable = 0;
            out->ok = 0;
            SetErr(out, "exit out of map bounds");
        } else {
            out->exitReachable = seen[ey][ex] ? 1 : 0;
            if (!out->exitReachable) {
                out->ok = 0;
                SetErr(out, "exit unreachable from spawn");
            }
        }
    }

    /* ---- ⑦ 孤立空地：**只报告，不判死** ----
           孤立空间本身不是死局 —— 只要保险丝/配电箱/出口都不在里面。
           真正的保证由 game.c 的"容器候选按可达性过滤"给出。
           这里留一个比例字段，供洪泛统计观察生成器的切碎程度。 */
    if (out->floors > 0 && out->isolatedFloors > 0) {
        /* Blocking furniture is excluded above; every remaining floor must connect. */
        out->ok = 0;
        SetErr(out, "map contains unreachable walkable floor cells");
    }
    int geometry[MAP_HEIGHT][MAP_WIDTH];
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)geometry[y][x]=worldMap[y][x] || PropBlocksAt(x,y);
    MapTopology topology=MapTopologyMeasure(&geometry[0][0],MAP_WIDTH,MAP_HEIGHT);
    if(!MapTopologyAccepts(topology)){out->ok=0;SetErr(out,"topology exceeds reachability/dead-end bounds");}
    if(out->rooms>1){out->ok=0;SetErr(out,"more than one themed room");}

}

static void BfsDistanceGrid(int sx, int sy, int dist[MAP_HEIGHT][MAP_WIDTH]) {
    for (int y = 0; y < MAP_HEIGHT; y++)
        for (int x = 0; x < MAP_WIDTH; x++) dist[y][x] = -1;
    if (sx < 0 || sy < 0 || sx >= MAP_WIDTH || sy >= MAP_HEIGHT || worldMap[sy][sx] || PropBlocksAt(sx, sy))
        return;
    static int qx[MAP_WIDTH * MAP_HEIGHT], qy[MAP_WIDTH * MAP_HEIGHT];
    int head = 0, tail = 0;
    dist[sy][sx] = 0;
    qx[tail] = sx; qy[tail] = sy; tail++;
    static const int dxs[4] = { 1, -1, 0, 0 };
    static const int dys[4] = { 0, 0, 1, -1 };
    while (head < tail) {
        int cx = qx[head], cy = qy[head]; head++;
        for (int k = 0; k < 4; k++) {
            int nx = cx + dxs[k], ny = cy + dys[k];
            if (nx < 0 || ny < 0 || nx >= MAP_WIDTH || ny >= MAP_HEIGHT) continue;
            if (dist[ny][nx] >= 0 || worldMap[ny][nx] || PropBlocksAt(nx, ny)) continue;
            dist[ny][nx] = dist[cy][cx] + 1;
            qx[tail] = nx; qy[tail] = ny; tail++;
        }
    }
}

static int ShortestBetween(int ax, int ay, int bx, int by) {
    static int dist[MAP_HEIGHT][MAP_WIDTH];
    BfsDistanceGrid(ax, ay, dist);
    if (bx < 0 || by < 0 || bx >= MAP_WIDTH || by >= MAP_HEIGHT) return -1;
    if (dist[by][bx] >= 0) return dist[by][bx];
    int best = -1;
    static const int dxs[4] = { 1, -1, 0, 0 };
    static const int dys[4] = { 0, 0, 1, -1 };
    for (int k = 0; k < 4; k++) {
        int nx = bx + dxs[k], ny = by + dys[k];
        if (nx >= 0 && ny >= 0 && nx < MAP_WIDTH && ny < MAP_HEIGHT && dist[ny][nx] >= 0) {
            if (best < 0 || dist[ny][nx] < best) best = dist[ny][nx];
        }
    }
    return best;
}

int MapValidateRequiredRoute256(MapCheck* out) {
    MapCheck local;
    MapCheck* m = out ? out : &local;
    MapValidate(m);
    m->ordinaryFuseCount = 0;
    m->unlockedFuseCount = 0;
    m->directSupplyCount = 0;
    m->breakerReachable = 0;
    m->allFusesReachable = 1;
    m->exitOpenNeighbors = 0;
    m->minRouteSteps = -1;

    static int distSpawn[MAP_HEIGHT][MAP_WIDTH];
    int sx = (int)posX, sy = (int)posY;
    if (sx < 1 || sy < 1 || sx >= MAP_WIDTH - 1 || sy >= MAP_HEIGHT - 1 || worldMap[sy][sx]) { sx = 1; sy = 1; }
    BfsDistanceGrid(sx, sy, distSpawn);

    int fuseX[MAX_CONTAINERS], fuseY[MAX_CONTAINERS], fuseN = 0;
    for (int i = 0; i < containerCount && i < MAX_CONTAINERS; i++) {
        const Container* c = &containers[i];
        if (!c->active || c->mimicHost || c->mimicShell) continue;
        if (c->content == 11) continue; /* Vault chest is optional */
        int cx = (int)c->x, cy = (int)c->y;
        int reach = (cx >= 0 && cy >= 0 && cx < MAP_WIDTH && cy < MAP_HEIGHT && distSpawn[cy][cx] >= 0);
        if (c->content == 1) {
            m->ordinaryFuseCount++;
            if (!c->locked) m->unlockedFuseCount++;
            if (!reach) m->allFusesReachable = 0;
            if (fuseN < MAX_CONTAINERS) { fuseX[fuseN] = cx; fuseY[fuseN] = cy; fuseN++; }
        } else if (c->content == 2 || c->content == 3) {
            if (reach) m->directSupplyCount++;
        }
    }

    int bx = (int)breaker.x, by = (int)breaker.y;
    if (breaker.active && bx >= 0 && by >= 0 && bx < MAP_WIDTH && by < MAP_HEIGHT && distSpawn[by][bx] >= 0)
        m->breakerReachable = 1;

    int ex = (int)exitX, ey = (int)exitY;
    if (ex >= 1 && ey >= 1 && ex < MAP_WIDTH - 1 && ey < MAP_HEIGHT - 1) {
        static const int dxs[4] = { 1, -1, 0, 0 };
        static const int dys[4] = { 0, 0, 1, -1 };
        for (int k = 0; k < 4; k++)
            if (!worldMap[ey + dys[k]][ex + dxs[k]] && !PropBlocksAt(ex + dxs[k], ey + dys[k]))
                m->exitOpenNeighbors++;
    }

    if (m->ordinaryFuseCount < fusesNeeded) { m->ok = 0; SetErr(m, "insufficient ordinary fuses"); }
    if (m->unlockedFuseCount < 1) { m->ok = 0; SetErr(m, "no unlocked ordinary fuse"); }
    if (!m->allFusesReachable) { m->ok = 0; SetErr(m, "required fuse unreachable"); }
    if (!m->breakerReachable) { m->ok = 0; SetErr(m, "breaker unreachable"); }
    if (!m->exitReachable) { m->ok = 0; SetErr(m, "exit unreachable"); }

    /* Compute 4-dir shortest grid path: spawn -> fuses (up to 6 via greedy/exact) -> breaker -> exit. */
    if (m->allFusesReachable && m->breakerReachable && m->exitReachable && fuseN >= fusesNeeded && fuseN > 0) {
        int need = fusesNeeded <= fuseN ? fusesNeeded : fuseN;
        if (fuseN <= 4) {
            /* Exact permutation over all fuse nodes (<= 24 orders). */
            int ptsX[6], ptsY[6];
            int totalPts = fuseN + 2;
            ptsX[0] = sx; ptsY[0] = sy;
            for (int i = 0; i < fuseN; i++) { ptsX[i + 1] = fuseX[i]; ptsY[i + 1] = fuseY[i]; }
            ptsX[fuseN + 1] = bx; ptsY[fuseN + 1] = by;
            int dmat[6][6];
            for (int a = 0; a < totalPts; a++)
                for (int b = 0; b < totalPts; b++)
                    dmat[a][b] = a == b ? 0 : ShortestBetween(ptsX[a], ptsY[a], ptsX[b], ptsY[b]);
            int toExit = ShortestBetween(bx, by, ex, ey);
            int perm[4] = { 0, 1, 2, 3 };
            int best = -1;
            /* Heap's or simple nested loops for fuseN <= 4 */
            int used[4] = { 0 };
            for (int a = 0; a < fuseN; a++) {
                used[a] = 1; perm[0] = a;
                if (need == 1) {
                    int s0 = dmat[0][a + 1], s1 = dmat[a + 1][fuseN + 1];
                    if (s0 >= 0 && s1 >= 0 && toExit >= 0) {
                        int tot = s0 + s1 + toExit;
                        if (best < 0 || tot < best) best = tot;
                    }
                } else for (int b = 0; b < fuseN; b++) if (!used[b]) {
                    used[b] = 1; perm[1] = b;
                    if (need == 2) {
                        int s0 = dmat[0][a + 1], s1 = dmat[a + 1][b + 1], s2 = dmat[b + 1][fuseN + 1];
                        if (s0 >= 0 && s1 >= 0 && s2 >= 0 && toExit >= 0) {
                            int tot = s0 + s1 + s2 + toExit;
                            if (best < 0 || tot < best) best = tot;
                        }
                    } else for (int c = 0; c < fuseN; c++) if (!used[c]) {
                        used[c] = 1; perm[2] = c;
                        if (need == 3) {
                            int s0 = dmat[0][a + 1], s1 = dmat[a + 1][b + 1], s2 = dmat[b + 1][c + 1], s3 = dmat[c + 1][fuseN + 1];
                            if (s0 >= 0 && s1 >= 0 && s2 >= 0 && s3 >= 0 && toExit >= 0) {
                                int tot = s0 + s1 + s2 + s3 + toExit;
                                if (best < 0 || tot < best) best = tot;
                            }
                        } else for (int d = 0; d < fuseN; d++) if (!used[d]) {
                            int s0 = dmat[0][a + 1], s1 = dmat[a + 1][b + 1], s2 = dmat[b + 1][c + 1],
                                s3 = dmat[c + 1][d + 1], s4 = dmat[d + 1][fuseN + 1];
                            if (s0 >= 0 && s1 >= 0 && s2 >= 0 && s3 >= 0 && s4 >= 0 && toExit >= 0) {
                                int tot = s0 + s1 + s2 + s3 + s4 + toExit;
                                if (best < 0 || tot < best) best = tot;
                            }
                        }
                        used[c] = 0;
                    }
                    used[b] = 0;
                }
                used[a] = 0;
            }
            (void)perm;
            m->minRouteSteps = best;
        } else {
            /* Greedy nearest neighbour for >4 fuses (e.g. deep endless). */
            int visited[MAX_CONTAINERS] = { 0 };
            int cx = sx, cy = sy, total = 0, ok = 1;
            for (int step = 0; step < need; step++) {
                int bestI = -1, bestD = -1;
                for (int i = 0; i < fuseN; i++) if (!visited[i]) {
                    int d = ShortestBetween(cx, cy, fuseX[i], fuseY[i]);
                    if (d >= 0 && (bestD < 0 || d < bestD)) { bestD = d; bestI = i; }
                }
                if (bestI < 0) { ok = 0; break; }
                visited[bestI] = 1; total += bestD; cx = fuseX[bestI]; cy = fuseY[bestI];
            }
            if (ok) {
                int db = ShortestBetween(cx, cy, bx, by);
                int de = ShortestBetween(bx, by, ex, ey);
                if (db >= 0 && de >= 0) m->minRouteSteps = total + db + de;
            }
        }
    }
    return m->ok;
}
