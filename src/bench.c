#include "shop.h"
#include "station7.h"
/*
 * Canity — 当前 20 节点属性改造树；节点编号兼容既有存档。
 */
#include "protocol.h"
#include "common.h"
#include "run_economy.h"
#include "skills.h"
#include "bench.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "entity.h"   /* sanity 在这里声明 */
#include "lang.h"
#include "ui.h"
#include "ui_text.h"
#include "save.h"
#include "wallet.h"
#include "threat.h"

/* 节点 id = col * BENCH_ROWS + row */
const BenchNode benchNodes[] = {
    {"ENDURANCE","耐力","Stamina cap +15%","体力上限 +15%",90,0,0,0},
    {"LIGHT PACK","轻装","Move speed +6%","移速 +6%",180,0,1,0},
    {"ECONOMY","省力","Sprint cost -25%","冲刺消耗 -25%",320,0,2,0},
    {"BULL","蛮牛","Stamina +30%, sprint cost -15%","体力再 +30%，冲刺消耗再 -15%",550,0,3,1},
    {"BIG CELL","大电池","Battery cap +20%","电量上限 +20%",90,1,0,0},
    {"SAVER","省电","Battery drain -20%","手电耗电 -20%",180,1,1,0},
    {"BRIGHT","强光","Beam distance +25%","照射距离 +25%",320,1,2,0},
    {"EVERLIGHT","长明","Battery drain another -35%","耗电再 -35%",550,1,3,1},
    {"COMPOSURE","镇定","Sanity cap +20","理智上限 +20",90,2,0,0},
    {"THICK SKIN","厚皮","Grab sanity cost -20%","被抓扣理智 -20%",180,2,1,0},
    {"RECOVER","回神","Safe room healing +50%","安全屋回复 +50%",320,2,2,0},
    {"IRON MIND","铁石","Grab cost another -30%","被抓扣理智再 -30%",550,2,3,1},
    {"RETURN SPRING","复位弹簧","Wrench stagger +20%; cooldown -8%, minimum 5 seconds","扳手硬直 +20%；冷却 -8%，最终不少于5秒",90,3,0,0},
    {"LONG HANDLE","长柄","Knockback distance +1","击退距离 +1 格",180,3,1,0},
    {"HEAVY HEAD","重锤","Knockback +1.5, stun +50%","击退再 +1.5 格，硬直 +50%",320,3,2,0},
    {"SHOCK","震荡","Hits erase the hunters memory","击退命中清空怪物记忆与可疑点",550,3,3,1},
    {"SWIFT","疾风","Move +12%, stamina cap -15%","移速再 +12%，体力上限 -15%",550,0,3,1},
    {"SEARCHLIGHT","探照","Beam +40%, battery drain +20%","照射距离再 +40%，耗电 +20%",550,1,3,1},
    {"DESPERATE","绝境","Low sanity: move +10%, noise -20%","理智低于30时移速 +10%，噪音 -20%",550,2,3,1},
    {"TEMPERED","回震","Stun another +100%, no damage","硬直再 +100%，不造成伤害",550,3,3,1},
    {"SOFT SOLES","软底鞋","Walk noise -10%","行走噪音 -10%",120,1,0,0},
    {"TOOL COOLING","工具散热","Wrench cooldown -12%","扳手冷却时间 -12%",240,3,1,0},
    {"FIELD REST","野外休整","Safe-room recovery +20%","安全区域恢复效果 +20%",180,2,1,0},
    {"TRACE REACH","抹迹射程","Trace eraser reach +1 cell","抹迹粉作用距离 +1格",320,2,2,0},

    {"BALANCED LOAD","平衡负重","Move speed +3%","移速 +3%",140,0,1,0},
    {"DAMPING CHAMBER","扩容声腔","Dampener radius +1 cell","吸声胶囊半径 +1格",140,2,1,0},
    {"DAMPING RESERVE","吸声储备","Dampener duration +4 seconds","吸声胶囊持续时间 +4秒",180,0,2,0},
    {"MIRROR COATING","镜面镀层","Prism blindness +1 second","棱镜致盲时间 +1秒",180,1,2,0},
    {"ADHESIVE DUST","附着显尘","Reveal dust duration +4 seconds","显形附尘持续时间 +4秒",220,0,1,0},
    {"SCAVENGE","拾荒诀窍","Crate gold +15%","搜查箱子金币 +15%",210,1,1,0},
    {"RHYTHM FOCUS","节拍专注","Rhythm hits restore +0.2 sanity","每次校准命中额外恢复0.2理智",280,2,1,0},
    {"TRIAGE","急救统筹","Recovery service base prices -15%","恢复服务基础价格 -15%",250,0,1,0},
    {"PULSE CAPACITOR","脉冲电容","Jammer disruption +0.5 seconds","断路失调持续时间 +0.5秒",210,1,2,0},
    {"SOLVENT MIX","浓缩解丝剂","Emergency solvent removes +0.5 seconds; escape floor unchanged","紧急解丝额外减时0.5秒，保留原挣脱底线",250,2,2,0},
    {"MAGNET REEL","磁索长卷","Magnetic tether reach +1 cell","磁索钩弹射程 +1格",240,0,2,0},
    {"STEADY HANDS","稳手搜查","Search duration -12%","搜查时间 -12%",220,1,2,0},
    {"CRANK TORQUE","省时摇柄","Crank duration -15%","手摇充电时间 -15%",230,2,3,0},
    {"POCKET CHANGE","节拍佣金","Rhythm completion gold +20%","校准通关金币 +20%",260,0,3,0},
    {"OPENING BONUS","脱身报酬","Verified escape gold +15%","严格确认脱身后金币 +15%",300,1,3,0},
    {"DEEP DIVIDEND","深层分红","Base powered-exit gold +15%","通电出口基础金币 +15%",340,2,3,0},
};

typedef char benchNodes_count_check[(sizeof(benchNodes)/sizeof(benchNodes[0])==BENCH_COUNT) ? 1 : -1];


uint64_t benchOwned = 0;


void BenchResetRun(void) {
    benchOwned = 0u;
}

int BenchGraphCount(void) { return dailyMode || ProtocolPeacefulStory()?BENCH_COUNT:BENCH_GRAPH_COUNT; }
int BenchNodeCost(int id) { return id>=BENCH_COUNT?ProtocolNodeCost(id-BENCH_COUNT):benchNodes[id].cost; }
const char* BenchNodeName(int id) {
    return id>=BENCH_COUNT?ProtocolNodeName(id-BENCH_COUNT):LangTr(benchNodes[id].name,benchNodes[id].nameZh);
}
const char* BenchNodeDescription(int id) {
    return id>=BENCH_COUNT?ProtocolNodeDetail(id-BENCH_COUNT):LangTr(benchNodes[id].desc,benchNodes[id].descZh);
}
int BenchHas(int id) {
    if (id>=BENCH_COUNT && id<BENCH_GRAPH_COUNT) return ProtocolNodeOwned(id-BENCH_COUNT);
    if (id < 0 || id >= BENCH_COUNT) return 0;
    return (benchOwned & (UINT64_C(1) << id)) ? 1 : 0;
}

int BenchPrereqOk(int id) {
    if(id<0 || id>=BENCH_COUNT)return 0;
    int pre=BenchPrereqId(id);
    return pre<0 || BenchHas(pre);
}


/* v6：顶点二选一 —— A(id 3/7/11/15) 与 B(id 16/17/18/19) 互斥 */
static int capstonePartner(int id) {
    if (id == 3 || id == 7 || id == 11 || id == 15) return 16+(id-3)/4;
    if (id >= 16 && id <= 19) return (id-16)*4+3;
    return -1;
}

int BenchConflictingOwned(int id){
    int other=capstonePartner(id);
    return other>=0 && BenchHas(other)?other:-1;
}
/* v7：给 UI 用 —— 这个节点买下去会涨多少 THREAT。
   算法必须和 BenchTryBuy 里的一致（ThreatAddForTier(row+1, star)）。 */
float BenchThreatCostOf(int id) {
    return ThreatBenchDelta(id);
}


int BenchCanBuy(int id) {
    if(ShopStationActive() && StationLegacyNode7(id))return 0;
    if (id>=BENCH_COUNT && id<BENCH_GRAPH_COUNT) return ProtocolNodeAvailable(id-BENCH_COUNT);
    if (id < 0 || id >= BENCH_COUNT) return 0;
    if (BenchHas(id)) return 0;
    if (!BenchPrereqOk(id)) return 0;
    {
        int partner = capstonePartner(id);
        if (partner >= 0 && BenchHas(partner)) return 0;   /* 对面已选，锁死 */
    }
    {  return WalletCanPayRun(benchNodes[id].cost); }
}

/* ==================================================================
 * v7 第 ㊿ 轮：**返回值语义原来和调用方完全反了**
 * ==================================================================
 * 这里成功返回 1、失败返回 0；
 * 而 shop.c 把这个函数当"0 = 成功、2/3/4 = 各种失败"来解读。
 *
 * 后果：**买失败时屏幕弹「已安装」并播放成功音效**，
 *       买成功时一个字都没有。
 *       这不是缺提示，是"假成功回应"——玩家会以为买了，
 *       然后发现钱没扣、节点没亮，接着怀疑游戏坏了。
 *
 * 现在统一成原因码（和 RunUpgTryBuy 一致）：
 *   1 = 成功 / 2 = 已拥有 / 3 = 需要先买上一层
 *   4 = 金币不够 / 5 = 已被对面的顶点锁死
 * ================================================================ */
int BenchTryBuy(int id) {
    if(ShopStationActive() && StationLegacyNode7(id))return 3;
    if(id>=BENCH_COUNT && id<BENCH_GRAPH_COUNT){
        int bought=ProtocolBuyNode(id-BENCH_COUNT);
        if(bought!=0)return bought>0?1:6;
        return BenchHas(id)?2:3;
    }
    if (id < 0 || id >= BENCH_COUNT)   return 3;
    if (BenchHas(id))                  return 2;
    if (!BenchPrereqOk(id))            return 3;
    {
        int partner = capstonePartner(id);
        if (partner >= 0 && BenchHas(partner)) return 5;
    }
    WalletRunSnapshot wallet=WalletCaptureRun();
    if(!WalletSpendRun(benchNodes[id].cost))return 4;
    float previousThreat=ThreatRaw();
    float addedThreat = BenchThreatCostOf(id);
    benchOwned |= (UINT64_C(1) << id);
    /* v6：买得越多，怪越凶 —— 局内强度必须有代价 */
    { 
      ThreatAdd(addedThreat); }
    if(!trainingMode) {
        SaveGame();
        if(g_saveState!=1){
            benchOwned&=~(UINT64_C(1)<<id);
            ThreatSet(previousThreat);
            WalletRestoreRun(wallet);
            return 6;
        }
    }
    return 1;
}

/* Current attribute-tree effects. Retired mechanism nodes have no public hooks.
 * These three sensory queries intentionally read the separate persistent skill tree. */
float BenchWalkNoiseMul(void) { return (BenchHas(BENCH_DESPERATE)&&sanity<30.0f?.8f:1.0f)*(BenchHas(BENCH_SOFT_SOLES)?.9f:1.0f); }
float BenchFearDamageMul(void) { return (BenchHas(BENCH_THICK_SKIN) ? 0.80f : 1.0f) * (BenchHas(BENCH_IRON_MIND) ? 0.70f : 1.0f); }
float BenchFlashDrainMul(void) { return (StationPart7(P7_LAMP)==2?1.15f:1.f)*(BenchHas(BENCH_SAVER) ? 0.80f : 1.0f) * (BenchHas(BENCH_EVERLIGHT) ? 0.65f : 1.0f) * (BenchHas(BENCH_SEARCHLIGHT) ? 1.20f : 1.0f); }

/* ==================== 画布视口（v2.9，照搬思维导图模型） ====================
 *   screen = world * k + (vx, vy)
 *   drag:   vx += 屏幕位移（不除 k）
 *   wheel:  以鼠标为锚点缩放
 * ======================================================================== */

float treeVX = 0.0f, treeVY = 0.0f, treeVK = 1.0f;

int   treeDragging = 0;
float treeDragMouseX = 0.0f, treeDragMouseY = 0.0f;
float treeDragVX = 0.0f, treeDragVY = 0.0f;

#define TREE_K_MIN 0.18f
static float BenchReadableZoom(void);
#define TREE_K_MAX 2.60f

static const float kBenchPosition[BENCH_COUNT][2]={
    {4.07032f,2.35000f},
    {6.40817f,2.55838f},
    {8.84755f,2.12859f},
    {11.25185f,1.04206f},
    {0.00000f,-4.70000f},
    {-1.95653f,-6.61679f},
    {-3.40353f,-8.43955f},
    {-5.20975f,-10.02739f},
    {-4.07032f,2.35000f},
    {-5.41971f,4.27045f},
    {-6.26719f,6.59790f},
    {-6.52837f,9.22336f},
    {2.58036f,-8.72650f},
    {3.20418f,-10.83620f},
    {2.57169f,-13.25279f},
    {1.50228f,-15.62796f},
    {10.49454f,4.18981f},
    {-3.20418f,-10.83620f},
    {-8.87576f,6.99363f},
    {4.45182f,-15.05561f},
    {1.95653f,-6.61679f},
    {6.22404f,-11.97962f},
    {-8.45136f,3.37410f},
    {-1.29177f,-13.43806f},
    {3.98635f,5.63196f},
    {-6.87060f,0.63630f},
    {5.25736f,7.42766f},
    {-1.50228f,-15.62796f},
    {-9.06122f,0.83918f},
    {7.14773f,5.63204f},
    {-11.25185f,1.04206f},
    {-10.49454f,4.18981f},
    {-0.87075f,-9.05824f},
    {-1.08126f,-11.24815f},
    {6.52837f,9.22336f},
    {-3.82800f,-12.94590f},
    {-4.45182f,-15.05561f},
    {8.87576f,6.99363f},
    {-12.53773f,5.00553f},
    {10.60378f,8.35523f},
};
static const float rolePositions[10][2] = {
    {0,3},{-2,5},{2,5},{0,7},{-3,9},{0,9},{3,9},{-3,11},{0,11},{3,11}
};
float BenchNodeWorldX(int id) {
    if (id>=BENCH_COUNT && id<BENCH_GRAPH_COUNT) return rolePositions[id-BENCH_COUNT][0]*BENCH_NODE_WX;
    return id >= 0 && id < BENCH_COUNT ? kBenchPosition[id][0] * BENCH_NODE_WX : 0.0f;
}


float BenchNodeWorldY(int id) {
    if (id>=BENCH_COUNT && id<BENCH_GRAPH_COUNT) return rolePositions[id-BENCH_COUNT][1]*BENCH_NODE_WY;
    return id >= 0 && id < BENCH_COUNT ? kBenchPosition[id][1] * BENCH_NODE_WY : 0.0f;
}


/* The visible graph, pointer targets and detail inspector share one boundary. */
int BenchGraphBottom(void) { return winH*60/100; }
void BenchFocusNode(int id) {
    float cx = (float)winW * 0.64f;
    float cy = (UIS(70)+BenchGraphBottom())*.5f;
    float x = BenchNodeWorldX(id) * treeVK + treeVX;
    float y = BenchNodeWorldY(id) * treeVK + treeVY;
    if (x < winW * .33f || x > winW * .93f || y < winH * .20f || y > BenchGraphBottom()-UIS(20)) {
        treeVX = cx - BenchNodeWorldX(id) * treeVK;
        treeVY = cy - BenchNodeWorldY(id) * treeVK;
    }
    uiDirty = 1;
}


void BenchDragStart(int mx, int my) {
    treeDragging = 1;
    treeDragMouseX = (float)mx; treeDragMouseY = (float)my;
    treeDragVX = treeVX; treeDragVY = treeVY;
}
void BenchDragMove(int mx, int my) {
    if (!treeDragging) return;
    treeVX = treeDragVX + ((float)mx - treeDragMouseX);
    treeVY = treeDragVY + ((float)my - treeDragMouseY);
    uiDirty = 1;
}
void BenchDragEnd(void) { treeDragging = 0; }

void BenchZoomAt(float factor, int mx, int my) {
    float k0 = treeVK, k2 = k0 * factor;
    if (k2 < BenchReadableZoom()) k2 = BenchReadableZoom();
    if (k2 > TREE_K_MAX) k2 = TREE_K_MAX;
    if (k2 == k0) { uiDirty = 1; return; }
    treeVX = (float)mx - ((float)mx - treeVX) * (k2 / k0);
    treeVY = (float)my - ((float)my - treeVY) * (k2 / k0);
    treeVK = k2;
    uiDirty = 1;
}

void BenchResetView(void) {
    float minX=0,maxX=0,minY=0,maxY=0;
    for(int i=0;i<BenchGraphCount();i++){float x=BenchNodeWorldX(i),y=BenchNodeWorldY(i);minX=fminf(minX,x);maxX=fmaxf(maxX,x);minY=fminf(minY,y);maxY=fmaxf(maxY,y);}
    treeVK=fminf(winW*.60f/(maxX-minX+200),(BenchGraphBottom()-UIS(70))/(maxY-minY+130));
    float readable=BenchReadableZoom();
    if(treeVK<readable){
        int anchor=shopNodeSel>=0 && shopNodeSel<BenchGraphCount()?shopNodeSel:0;
        float change=treeVK-readable;
        treeVX+=BenchNodeWorldX(anchor)*change;
        treeVY+=BenchNodeWorldY(anchor)*change;
        treeVK=readable;
    }
    treeVX=winW*.64f-(minX+maxX)*.5f*treeVK;treeVY=(UIS(70)+BenchGraphBottom())*.5f-(minY+maxY)*.5f*treeVK;BenchFocusNode(shopNodeSel>=0?shopNodeSel:0);uiDirty=1;
}


void BenchPanBy(float dxScreen, float dyScreen) {
    treeVX += dxScreen; treeVY += dyScreen;
    uiDirty = 1;
}

float BenchMoveMul(void) { return (BenchHas(BENCH_BALANCED_LOAD)?1.03f:1.0f)*(BenchHas(BENCH_LIGHT_PACK)?1.06f:1.0f)*(BenchHas(BENCH_SWIFT)?1.12f:1.0f)*(BenchHas(BENCH_DESPERATE)&&sanity<30.0f?1.1f:1.0f); }
float BenchStaminaMul(void) { return (BenchHas(BENCH_ENDURANCE)?1.15f:1.0f)*(BenchHas(BENCH_BULL)?1.30f:1.0f)*(BenchHas(BENCH_SWIFT)?0.85f:1.0f); }
float BenchSprintCostMul(void) { return (BenchHas(BENCH_ECONOMY)?0.75f:1.0f)*(BenchHas(BENCH_BULL)?0.85f:1.0f); }
float BenchBatteryCapMul(void) { return (BenchHas(BENCH_BIG_CELL)?1.20f:1.0f); }
float BenchLightRangeMul(void) { return (StationPart7(P7_LAMP)==1?1.30f:StationPart7(P7_LAMP)==2?.85f:1.f)*(BenchHas(BENCH_BRIGHT)?1.25f:1.0f)*(BenchHas(BENCH_SEARCHLIGHT)?1.40f:1.0f); }
float BenchSanityAdd(void) { return (BenchHas(BENCH_COMPOSURE)?20.0f:0.0f); }
float BenchHealMul(void) { return (StationPart7(P7_MASK)==2?1.25f:1.f)*(BenchHas(BENCH_RECOVER)?1.50f:1.0f)*(BenchHas(BENCH_FIELD_REST)?1.20f:1.0f); }
float BenchKnockExtra(void) { return (BenchHas(BENCH_LONG_HANDLE)?1.0f:0.0f)+(BenchHas(BENCH_HEAVY_HEAD)?1.5f:0.0f); }
float BenchKnockStunMul(void) { return (BenchHas(BENCH_HEAVY_HEAD)?1.5f:1.0f)*(BenchHas(BENCH_TEMPERED)?2.0f:1.0f)*(BenchHas(BENCH_RETURN_SPRING)?1.2f:1.0f); }
int BenchShock(void) { return BenchHas(BENCH_SHOCK); }
int BenchRefundRun(void) {
    int refund=0; for(int i=0;i<BENCH_COUNT;++i) if(BenchHas(i)) refund+=benchNodes[i].cost;
    if (hiddenIn<0 || !refund) return 0;
    float pressure=0;
    for (int i=0;i<BENCH_COUNT;i++) if (BenchHas(i))
        pressure+=ThreatCostForTier(benchNodes[i].row+1,benchNodes[i].star);
    uint64_t previous=benchOwned;
    WalletRunSnapshot wallet=WalletCaptureRun();
    float previousThreat=ThreatRaw(),oldSanity=sanity,oldBattery=battery,oldStamina=stamina;
    BenchResetRun(); ThreatSet(previousThreat-pressure); WalletAddRun(refund);
    sanity=fminf(sanity,SanityMax());
    battery=fminf(battery,(float)BatteryMax());
    stamina=fminf(stamina,StaminaMax());
    if(!trainingMode) {
        SaveGame();
        if(g_saveState!=1){
            benchOwned=previous;
            ThreatSet(previousThreat);
            WalletRestoreRun(wallet);
            sanity=oldSanity;
            battery=oldBattery;
            stamina=oldStamina;
            return -1;
        }
    }
    return 1;
}

int BenchPrereqId(int id) {
    if(ShopStationActive() && (unsigned)id<BENCH_COUNT){
        /* Prerequisites stay inside the selected module. Retired parents
           cannot make a still-usable component impossible to install. */
        switch(id){
        case 1:return 0; case 16:return 1; case 18:return 8;
        case 26:return 24;case 32:return 4;case 36:return 4;
        case 37:return 29;case 39:return 37;default:return -1;
        }
    }
    if (id>=BENCH_COUNT && id<BENCH_GRAPH_COUNT) {
        static const signed char parents[10]={-1,0,0,1,3,3,3,4,5,6};
        int parent=parents[id-BENCH_COUNT];
        if (id==BENCH_COUNT+3 && ProtocolNodeOwned(2)) parent=2;
        return parent<0?-1:BENCH_COUNT+parent;
    }
    static const signed char parents[BENCH_COUNT]={-1,0,1,2,-1,4,5,6,-1,8,9,10,20,12,13,14,2,6,10,14,4,13,9,33,0,8,24,23,25,1,28,22,5,32,26,17,35,29,31,37};
    return id>=0 && id<BENCH_COUNT?parents[id]:-1;
}
int BenchArchetype(int id) {
    static const unsigned char groups[BENCH_COUNT]={1,1,1,1,0,0,0,0,2,2,2,2,0,0,0,0,1,0,2,0,0,0,2,0,1,2,1,0,2,1,2,2,0,0,1,0,0,1,2,1};
    return id>=0 && id<BENCH_COUNT?groups[id]:-1;
}
/* Keep glyph size stable while zooming the graph. If all fifty can't be
   shown legibly at once, pan/branch focus is the correct fallback. */
static void BenchReadableBox(int *w,int *h){
    int width=0;
    for(int i=0;i<BenchGraphCount();i++){
        int n=UiRoleWidth(BenchShortName(i),UI_FONT_META);
        char receipt[64];snprintf(receipt,sizeof receipt,"%d G %s",BenchNodeCost(i),Tr("OWNED","已购"));
        int rw=UiRoleWidth(receipt,UI_FONT_META);if(rw>n)n=rw;
        if(n>width)width=n;
    }
    *w=width+UIS(12);
    *h=UiRoleHeight(UI_FONT_META)*2+UIS(10);
}
static float BenchReadableZoom(void){
    int w,h;BenchReadableBox(&w,&h);float zoom=TREE_K_MIN;
    for(int i=0;i<BenchGraphCount();i++)for(int j=i+1;j<BenchGraphCount();j++){
        float dx=fabsf(BenchNodeWorldX(i)-BenchNodeWorldX(j));
        float dy=fabsf(BenchNodeWorldY(i)-BenchNodeWorldY(j));
        float need=fminf(dx>.1f?(w+UIS(6))/dx:1e9f,dy>.1f?(h+UIS(6))/dy:1e9f);
        if(need<1e8f && need>zoom)zoom=need;
    }
    return zoom;
}
void BenchNodeBoxSize(int* width, int* height) {
    int w,h;BenchReadableBox(&w,&h);
    /* At overview scale the logical layout may still be loaded before its
       first menu frame, so keep a coherent minimum and recenter on entry. */
    float readable=BenchReadableZoom();
    if(treeVK<readable){
        int anchor=shopNodeSel>=0 && shopNodeSel<BenchGraphCount()?shopNodeSel:0;
        float change=treeVK-readable;
        treeVX+=BenchNodeWorldX(anchor)*change;
        treeVY+=BenchNodeWorldY(anchor)*change;
        treeVK=readable;
    }
    if (width) *width = w;
    if (height) *height = h;
}
int BenchNodeAt(int x, int y) {
    if (x < winW * .30f || x > winW - UIS(20) || y < UIS(70) || y > BenchGraphBottom()) return -1;
    int w, h; BenchNodeBoxSize(&w, &h);
    for (int id = 0; id < BenchGraphCount(); id++) {
        int cx = (int)(BenchNodeWorldX(id) * treeVK + treeVX);
        int cy = (int)(BenchNodeWorldY(id) * treeVK + treeVY);
        int left=cx-w/2,top=cy-h/2;
        if(left<winW*.30f || left+w>winW-UIS(20) || top<UIS(70) || top+h>BenchGraphBottom())continue;
        if(x>=left && x<left+w && y>=top && y<top+h)return id;
    }
    return -1;
}
int BenchNavNearest(int from, int dx, int dy) {
    if (from < 0 || from >= BenchGraphCount()) return 0;
    if (!dx && !dy) return from;
    float bestScore = 1e30f; int best = from;
    for(int pass=0;pass<2;pass++){
    for (int id = 0; id < BenchGraphCount(); id++) {
        if(!pass && BenchPrereqId(id)!=from && BenchPrereqId(from)!=id)continue;
        if (id == from) continue;
        float x = BenchNodeWorldX(id) - BenchNodeWorldX(from);
        float y = BenchNodeWorldY(id) - BenchNodeWorldY(from);
        float forward = x*dx + y*dy;
        if (forward <= 1.0f) continue;
        float side = x*dy - y*dx;
        float score = forward + fabsf(side)*2.5f;
        if (score < bestScore) { bestScore = score; best = id; }
    }
    if(best!=from)return best;
    }
    return from;
}

void BenchBuyButtonRect(int* x0,int* y0,int* x1,int* y1) {
    *x1=winW-UIS(28); *y1=winH-UIS(24);
    const int targetW=winW*16/100, targetH=winH*9/100;
    *x0=*x1-(targetW>142?targetW:142);
    *y0=*y1-(targetH>48?targetH:48);
}
int BenchBuyButtonAt(int x,int y) {
    int x0,y0,x1,y1; BenchBuyButtonRect(&x0,&y0,&x1,&y1);
    return x>=x0 && x<x1 && y>=y0 && y<y1;
}

float BenchWrenchCooldownMul(void) { return (BenchHas(BENCH_TOOL_COOLING)?.88f:1.0f)*(BenchHas(BENCH_RETURN_SPRING)?.92f:1.0f); }

const char* BenchShortName(int id) {
    if (id>=BENCH_COUNT && id<BenchGraphCount()) return ProtocolNodeShortName(id-BENCH_COUNT);
    return id>=0 && id<BENCH_COUNT?BenchNodeName(id):"?";
}

float BenchCrateGoldMul(void){return BenchHas(BENCH_SCAVENGE)?1.15f:1;}
float BenchExitGoldMul(void){return BenchHas(BENCH_DEEP_DIVIDEND)?1.15f:1;}
float BenchEscapeGoldMul(void){return BenchHas(BENCH_OPENING_BONUS)?1.15f:1;}
float BenchRestPriceMul(void){return BenchHas(BENCH_TRIAGE)?.85f:1;}
float BenchRhythmHealBonus(void){return BenchHas(BENCH_RHYTHM_FOCUS)?.2f:0;}
float BenchSearchTimeMul(void){return BenchHas(BENCH_STEADY_HANDS)?.88f:1;}
float BenchCrankTimeMul(void){return BenchHas(BENCH_CRANK_TORQUE)?.85f:1;}

float BenchTacticalBonus(int stat) {
    static const int node[BENCH_TACTICAL_STATS]={BENCH_ACOUSTIC_VOLUME,BENCH_ACOUSTIC_RESERVE,
        BENCH_PRISM_COATING,BENCH_REVEAL_COATING,BENCH_PULSE_CAPACITOR,
        BENCH_SOLVENT_CONCENTRATE,BENCH_MAGNET_REEL,BENCH_TRACE_REACH};
    static const float amount[BENCH_TACTICAL_STATS]={1,4,1,4,.5f,.5f,1,1};
    return stat>=0 && stat<BENCH_TACTICAL_STATS && BenchHas(node[stat])?amount[stat]:0;
}
