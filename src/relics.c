#include "relics.h"

/* ------------------------------------------------------------------ */
/* 20 个遗物。每个必带一条负面，正面/负面都乘算。                        */
/* 设计原则：单件收益 10~30%，负面 8~25%，叠 3 层后效果显著。            */
/* ------------------------------------------------------------------ */
const RelicDef relicDefs[] = {
    /*  name            中文       描述（英）                      描述（中）                    稀有  伤害  移速  理智  耗电  噪声  金币  回智  上限 */
    { "STEEL NERVE",  "铁胆", "First monster hit each floor: -40% sanity damage; -5% speed", "每层首次怪物撞击的理智伤害 -40%，移速 -5%", 0, 1.00f, 0.95f, 1.00f, 1.00f, 1.00f, 1.00f, 0.0f, 0 },
    { "LIGHT FOOT",   "轻足",      "+12% speed, +20% noise",          "移速 +12%，噪声 +20%",       0, 1.00f, 1.12f, 1.00f, 1.00f, 1.20f, 1.00f, 0.0f, 0 },
    { "MUFFLED BOOTS","静音靴", "Walking and sprint footsteps -30%, speed -8%", "步行与冲刺脚步噪声 -30%，移速 -8%", 0, 1.00f, 0.92f, 1.00f, 1.00f, 1.00f, 1.00f, 0.0f, 0 },
    { "SPARE CELL",   "备用电池",  "+30 max battery, -15% speed",     "电量上限 +30，移速 -15%",    0, 1.00f, 0.85f, 1.00f, 1.00f, 1.00f, 1.00f, 0.0f, 0 },
    { "GLASS HEART",  "玻璃心",    "+15% speed, +20% sanity drain",   "移速 +15%，理智流失 +20%",   0, 1.00f, 1.15f, 1.20f, 1.00f, 1.00f, 1.00f, 0.0f, 0 },
    { "QUIET MIND",   "静心",      "-30% sanity drain, -20% gold",  "理智流失 -30%，金币 -20%",   0, 1.00f, 1.00f, 0.70f, 1.00f, 1.00f, 0.80f, 0.0f, 0 },
    { "THICK SOLE",   "厚鞋底", "Glass and puddle footsteps -65%, speed -3%", "踩过碎玻璃和水洼的噪声 -65%，移速 -3%", 0, 1.00f, 0.97f, 1.00f, 1.00f, 1.00f, 1.00f, 0.0f, 0 },
    { "COPPER WIRE",  "铜线",      "-20% battery drain, -10% gold", "手电耗电 -20%，金币 -10%",   0, 1.00f, 1.00f, 1.00f, 0.80f, 1.00f, 0.90f, 0.0f, 0 },
    { "BRASS LUNG",   "黄铜肺",    "-30% sanity drain, -10% speed",   "理智流失 -30%，移速 -10%",   1, 1.00f, 0.90f, 0.70f, 1.00f, 1.00f, 1.00f, 0.0f, 0 },
    { "SCOUT BOOTS",  "斥候靴",    "+18% speed, +15% noise",          "移速 +18%，噪声 +15%",       1, 1.00f, 1.18f, 1.00f, 1.00f, 1.15f, 1.00f, 0.0f, 0 },
    { "GHOST SHELL",  "幽壳",      "-45% noise, -20% gold",         "噪声 -45%，金币 -20%",       2, 1.00f, 1.00f, 1.00f, 1.00f, 0.55f, 0.80f, 0.0f, 0 },
    { "LAST LIGHT",   "残火",      "-40% battery drain, +20% sanity drain", "手电耗电 -40%，理智流失 +20%", 2, 1.00f, 1.00f, 1.20f, 0.60f, 1.00f, 1.00f, 0.0f, 0 },
};

typedef char relicDefs_count_check[(sizeof(relicDefs)/sizeof(relicDefs[0]) == RELIC_COUNT) ? 1 : -1];

int relicOwned[RELIC_COUNT];
int relicTotal = 0;
static int steelFloor=-1;
int RelicSteelSpent(int floor){return floor>0 && steelFloor==floor;}
void RelicSteelRestore(int floor,int spent){steelFloor=spent?floor:-1;}
float RelicContactLoss(float loss,int floor){
    if(loss>0 && floor>0 && relicOwned[0] && !RelicSteelSpent(floor)){
        steelFloor=floor;return loss*.60f;
    }
    return loss;
}
float RelicStepScale(int terrain){
    return terrain?(relicOwned[6]?.35f:1.f):powf(.70f,(float)relicOwned[2]);
}

void RelicResetRun(void) {
    for (int i = 0; i < RELIC_COUNT; i++) relicOwned[i] = 0;
    relicTotal = 0;steelFloor=-1;
}

int RelicCanTake(int id){
    if ((unsigned)id>=RELIC_COUNT)return 0;
    return relicOwned[id] < ((id==0 || id==6)?1:3);
}
void RelicTake(int id) {
    if (!RelicCanTake(id)) return;
    relicOwned[id]++;
    relicTotal++;
}

/* 聚合：每件独立乘算（同类叠 3 件就是 3 次方） */
float RelicSpeedMul(void) {
    float m = 1.0f;
    for (int i = 0; i < RELIC_COUNT; i++)
        for (int k = 0; k < ((i==0 || i==6)?!!relicOwned[i]:relicOwned[i]); k++) m *= relicDefs[i].speedMul;
    if (m < 0.5f) m = 0.5f;
    return m;
}
float RelicSanityMul(void) {
    float m = 1.0f;
    for (int i = 0; i < RELIC_COUNT; i++)
        for (int k = 0; k < relicOwned[i]; k++) m *= relicDefs[i].sanityMul;
    if (m < 0.2f) m = 0.2f;
    return m;
}
float RelicBatteryMul(void) {
    float m = 1.0f;
    for (int i = 0; i < RELIC_COUNT; i++)
        for (int k = 0; k < relicOwned[i]; k++) m *= relicDefs[i].batteryMul;
    if (m < 0.2f) m = 0.2f;
    return m;
}
float RelicNoiseMul(void) {
    float m = 1.0f;
    for (int i = 0; i < RELIC_COUNT; i++)
        for (int k = 0; k < relicOwned[i]; k++) m *= relicDefs[i].noiseMul;
    if (m < 0.15f) m = 0.15f;
    return m;
}
float RelicShardMul(void) {
    float m = 1.0f;
    for (int i = 0; i < RELIC_COUNT; i++)
        for (int k = 0; k < relicOwned[i]; k++) m *= relicDefs[i].shardMul;
    if (m < 0.2f) m = 0.2f;
    return m;
}
float RelicHealAdd(void) {
    float a = 0.0f;
    for (int i = 0; i < RELIC_COUNT; i++)
        a += relicDefs[i].healAdd * (float)relicOwned[i];
    return a;
}
float RelicMaxSanAdd(void) {
    float a = 0.0f;
    for (int i = 0; i < RELIC_COUNT; i++)
        a += relicDefs[i].maxSanAdd * (float)relicOwned[i];
    return a;
}
