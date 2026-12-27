/* ==================================================================
 * CANITY — 地图校验器（v2.4-rc C07）
 * ------------------------------------------------------------------
 * 只查**几何与房间**，不依赖玩法状态（容器/保险丝/怪物）。
 * 原因：玩法状态的合法性由生成流程自己保证，而地图几何一旦坏了
 * 就是"整层打不过去"，必须有一个独立的、只读的判据。
 *
 * 用法：
 *   游戏里不调用（每帧都跑没意义）；
 *   tools/map_gen_dump --validate N 跑 N 个种子，统计失败率。
 * ================================================================== */
#ifndef CANITY_MAP_VALIDATOR_H
#define CANITY_MAP_VALIDATOR_H

#include "common.h"

typedef struct {
    int ok;                    /* 1 = 全部通过 */
    int rooms;                 /* 本层房间数 */
    int roomFloorCells;        /* 房间地板格数 */
    int roomCellsUnreachable;  /* 走不到的房间地板格 */
    int propCount;             /* 家具数 */
    int propsOnWall;           /* 落在墙上的家具（不该发生） */
    int propsOutsideRoom;      /* 落在房间外的家具（不该发生） */
    int spawnOpen;             /* 出生点可通行 */
    int exitReachable;         /* 出口可达 */
    int floors;                /* 全图可通行格数 */
    int isolatedFloors;        /* 从出生点走不到的可通行格 */
    int ordinaryFuseCount;     /* 非宿主常规保险丝数量 */
    int unlockedFuseCount;     /* 非宿主免锁保险丝数量 */
    int directSupplyCount;     /* 常规箱中的电池/药数量 */
    int breakerReachable;      /* 电闸可达 */
    int allFusesReachable;     /* 全部常规保险丝箱可达 */
    int exitOpenNeighbors;     /* 出口相邻可通行格数 */
    int minRouteSteps;         /* 起点->保险丝->电闸->出口四方向最短步数，-1表示不可达 */
    char firstError[64];
} MapCheck;

/* 只读：不改 worldMap / cellMeta / roomProps 里的任何东西。 */
void MapValidate(MapCheck* out);
/* 2.56 RC1：校验必需资源、电闸、出口与四方向网格最短路线。返回 1 表示全部成立。 */
int  MapValidateRequiredRoute256(MapCheck* out);

#endif /* CANITY_MAP_VALIDATOR_H */
