/* src/domain/training/training_stations.c —— 七站式教学（第 11 轮） */
#include "common.h"
#include "training_stations.h"
#include "lang.h"

typedef struct {
    int x, y;              /* 地格坐标 */
    const char* en;
    const char* zh;
} TrainStation;

static const TrainStation kStations[TRAIN_STATION_COUNT] = {
    {18, 18, "Northwest: locks. Northeast: targets. East: station. F4 selects drills.",
             "西北锁具室，东北靶场，正东中转站。按 F4 选择专项训练。"},
    {27, 9, "RANGE | Aim at the dummy. Try a light or fully charged throw.",
            "靶场｜瞄准训练靶，对比轻投与满蓄力。"},
    {8, 8, "LOCK LAB | Six locks. Solve one by hand, then try a charged stone on another.",
           "锁具室｜六种锁具。先亲手解锁，再试试用蓄力投石砸开另一把。"},
    {8,26,"COVER | Hide and leave. Try breaking pursuit in the escape drill.",
            "掩体区｜练习进出藏身柜，在多怪脱险中尝试摆脱追击。"},
    {12,27,"QUARTERS | Compare cover. Use the east station for equipment.",
            "休整区｜对比不同藏身点，向东前往中转站改装。"},
    {25,26,"POWER | The training station is already powered. Use the course to practise repairs.",
            "配电区｜训练场已通电，基础教学提供保险丝接线练习。"},
    {30,18,"STATION | Hold the west lever to seal. Use the east door to return.",
            "中转站｜入舱后长按西门拉杆封舱。使用东门返回训练场。"},
};

static int s_current = -1;

void TrainingStationsReset(void) { s_current = -1; }

int TrainingStationX(int idx) {
    if (idx < 0 || idx >= TRAIN_STATION_COUNT) return -1;
    return kStations[idx].x;
}

int TrainingStationY(int idx) {
    if (idx < 0 || idx >= TRAIN_STATION_COUNT) return -1;
    return kStations[idx].y;
}

const char* TrainingStationText(int idx) {
    if (idx < 0 || idx >= TRAIN_STATION_COUNT) return "";
    return Tr(kStations[idx].en, kStations[idx].zh);
}

int TrainingStationAt(float x, float y) {
    for (int i = 0; i < TRAIN_STATION_COUNT; i++)
        if (Dist2(x, y, kStations[i].x + .5f, kStations[i].y + .5f) < 2.25f)
            return i;
    return -1;
}

int TrainingStationsTick(float px, float py) {
    int at = TrainingStationAt(px, py);
    if (at < 0 || at == s_current) return -1;
    s_current = at;
    return at;
}
