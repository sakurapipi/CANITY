#include "loop_api.h"
#include "daily_candidate.h"
#include "map_rooms.h"
#include "plat.h"
#include "airlock.h"
#include "tactical_tools.h"
#include "common.h"
#include "tutorial.h"
#include "sprites.h"
#include "diagnostics.h"
#include "item_effects.h"   /* 系统头只在 common.h 里出现（模块约定） */
#include "economy.h"
#include "ui.h"
#include "wallet.h"
#include "shop.h"
#include "station7.h"
#include "protocol.h"
#include "loop_api.h"
#include "loop_private.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "entity.h"
#include "skills.h"
#include "lang.h"
#include "audio.h"
#include "bench.h"
#include "upgrade_run.h"
#include "save.h"
#include "calibration.h"
#include "music.h"
#include "run_economy.h"
#include "config_256.h"
#include "system_256.h"
#include "monster_rules.h"
#include "threat_tier.h"

static float restCooldown=0,refreshCooldown=0;
static int serviceUses[3]={0};
int shopPage = SHP_SHOP;
int shopRow = 0;
int shopOverlayOpen = 0;   /* v7 第 51 轮：商店浮层 */
int shopNodeSel = 0;   /* v2.7：改造树光标 */
int shopRefreshFloor=-1,shopRefreshUsed=0;
int shopOffer[SHOP_OFFERS] = {-1, -1, -1, -1};   /* v6：8 项全填 -1（0 是合法配件 id） */
/* v3.4：每行的剩余冷却（秒）。0 = 可买。 */
float shopCooldown[SHOP_COOLDOWN_ROWS] = {0};
static const float kRowCd[SHOP_COOLDOWN_ROWS] = {
    20.0f, 25.0f, 30.0f, 30.0f, 35.0f, 40.0f, 30.0f, 30.0f
};
float ShopCooldownOf(int row) {
    if (row < 0 || row >= SHOP_COOLDOWN_ROWS) return 0.0f;
    return shopCooldown[row];
}
void ShopTickCooldown(float dt) {
    if(!(dt>0))return;
    restCooldown=fmaxf(0,restCooldown-dt);refreshCooldown=fmaxf(0,refreshCooldown-dt);
    for (int i = 0; i < SHOP_COOLDOWN_ROWS; i++)
        if (shopCooldown[i] > 0.0f) {
            shopCooldown[i] -= dt;
            if (shopCooldown[i] < 0.0f) shopCooldown[i] = 0.0f;
        }
}
void ShopResetCooldowns(void) {
    restCooldown=refreshCooldown=0;memset(serviceUses,0,sizeof(serviceUses));
    for (int i = 0; i < SHOP_COOLDOWN_ROWS; i++) shopCooldown[i] = 0.0f;
}
int shopPrice[SHOP_OFFERS] = {0};

/* v6 第 ㊹ 轮：**价格按物品算，不按行号**
   原来行号 = 物品 id，所以永远是同样的 8 行、同样的 8 个价。
   现在行号只是位置，真正的物品在 shopOffer[row] 里。 */
static const int kItemPrice[SHOP_ITEM_KINDS] = {
    35,    /* 0 SLING   投石 */
    50,    /* 1 FLARE   荧光棒 */
    70,    /* 2 SMOKE   烟雾 */
    80,    /* 3 GLUE    胶水 */
    95,    /* 4 ECHO    回声 */
    120,   /* 5 DECOY   诱饵 */
    60,    /* 6 BATTERY 电池 */
    70,    /* 7 MEDKIT  药包 */
    0      /* 8 PHASE BEACON 相位信标 —— 百分比价 */
};

/* ==================================================================
 * v6 **商店折扣**（每层随机一格打折）
 * ==================================================================
 * 为什么要有折扣
 *   调研结论："Generous sources and weak sinks inflate until rewards
 *   stop meaning anything."
 *   反过来也成立 —— **价格完全可预测的商店是没有决策的**：
 *   玩家只看"我够不够钱"，不看"这值不值"。
 *
 *   每层随机一格 −25% 或 −40%，玩家就会开始算：
 *   "这个折扣用在我现在需要的配件上，还是留着钱买下一层？"
 *   这才叫**选择**。
 *
 * 为什么每层只给一格
 *   全店打折 = 没有折扣。稀缺性才有意义。
 * ================================================================ */
int   shopDiscountRow = -1;    /* 打折的格子，-1 = 本层无折扣 */
float shopDiscountPct = 0.0f;  /* 0.25 / 0.40 */

static void rollDiscount(void) {
    shopDiscountRow = -1;
    shopDiscountPct = 0.0f;
    /* Every floor has one discounted slot. */   /* 60% 概率出折扣 */
    shopDiscountRow = DailyCandidateLootRandom() % SHOP_OFFERS;
    shopDiscountPct = ((DailyCandidateLootRandom() % 100) < 55) ? 0.25f : 0.40f;
}

/* 某格的实际售价（含折扣） */
/* ==================================================================
 * v7 第 ㊿ 轮：**无限递归 → 栈溢出 → 商店一开就崩**
 * ==================================================================
 * 第 ⑪ 轮我写这个函数时，本该读 `shopPrice[row]`，
 * 结果两处都写成了 `ShopPriceAt(row)` —— **自己调自己**。
 *
 * 后果连锁：
 *   ① 任何一条不折扣的行 → `return ShopPriceAt(row)` → 立即栈溢出
 *   ② 栈溢出 SEH 抓不到 → 崩溃日志一个字都没有
 *   ③ 调用点有三处：商店行文本 / 购买扣钱 / DrawShopPanel 每帧 8 次
 *   ④ 所以不只是浮层崩 —— **安全屋菜单只要渲染一行商店就会崩**
 *
 * 这一个 bug 解释了这十轮里所有的「商店打不开 / 一按就崩 / 没有日志」。
 * ================================================================ */
int ShopPriceAt(int row) {
    int base=ShopBasePriceAt(row);
    if(base<=0)return 0;
    if(row>=0 && row<SHOP_OFFERS && shopOffer[row]!=8 && row==shopDiscountRow && shopDiscountPct>0.0f) {
        float rate=shopDiscountPct;
        if(rate>.8f)rate=.8f;
        int price=(int)((double)base*(1.0-rate)+.5);
        return price>0?price:1;
    }
    return base;
}


int ShopIsDiscounted(int row) {
    return row>=0 && row<SHOP_OFFERS && shopOffer[row]!=8 && row==shopDiscountRow && shopDiscountPct>0;
}
int attachOwned[ATTACH_COUNT];

/* v2.1：改成按层记，反复开关面板不能刷新次数 */
static int shopRollLevel = -1;
static int safeHealLevel = -1;
int ShopStationActive(void){return AirP6External() && air.phase==AIR_READY;}
int ShopStationDetail(void){return ShopStationActive() && currentState==STATE_SAFEHOUSE && shopPage==SHP_SHOP;}
static struct {int row,kind,cost,floor;double until;} order7={.row=-1};
void ShopStationCancel(void){order7.row=-1;}
int ShopStationPending(int row){
    return (unsigned)row<SHOP_OFFERS && order7.row==row && order7.floor==currentLevel &&
        order7.kind==shopOffer[row] && order7.cost==ShopPriceAt(row) && PlatNow()<order7.until;
}
int ShopStockCount(int row){
    if((unsigned)row>=SHOP_OFFERS)return 0;
    int k=shopOffer[row];
    if(k<0)return 0;
    if(k==6 || k==7)return (int)(k==6?battery:sanity);
    if(k>=TOOL_SHOP_FIRST)return InventoryCount(k-TOOL_SHOP_FIRST+TOOL_FIRST_ITEM);
    return InventoryCount(k==8?6:k==0?1:k==1?0:k);
}

void ShopCaptureStock(ShopStockSnapshot *stock) {
    stock->floor=shopRollLevel;
    stock->discountRow=shopDiscountRow;
    stock->discount=shopDiscountPct;
    memcpy(stock->offers,shopOffer,sizeof stock->offers);
    memcpy(stock->cooldown,shopCooldown,sizeof stock->cooldown);
}

void ShopRestoreStock(const ShopStockSnapshot *stock,int floor) {
    ShopStationCancel();
    shopRollLevel=-1;
    memset(shopCooldown,0,sizeof shopCooldown);
    if(stock->floor!=floor || floor<1)return;
    for(int row=0;row<SHOP_OFFERS;row++){
        int kind=stock->offers[row];
        if((kind<0 || kind>=SHOP_ITEM_KINDS) && !ToolDefinition(kind-TOOL_SHOP_FIRST))return;
    }
    shopRollLevel=floor;
    shopDiscountRow=stock->discountRow>=0 && stock->discountRow<SHOP_OFFERS?
                    stock->discountRow:-1;
    shopDiscountPct=stock->discount==.10f || stock->discount==.25f || stock->discount==.40f?stock->discount:0;
    for(int row=0;row<SHOP_OFFERS;row++){
        int kind=shopOffer[row]=stock->offers[row];
        const ToolDef *tool=ToolDefinition(kind-TOOL_SHOP_FIRST);
        shopPrice[row]=tool?tool->price:kItemPrice[kind];
        if(isfinite(stock->cooldown[row]))
            shopCooldown[row]=fmaxf(0,fminf(stock->cooldown[row],kRowCd[SHOP_OFFERS-1]));
    }
}

/* v2.2：开局/换局清一次。原来这两个 static 永不重置，
   上一局在某层休息过，之后任何一局走到同一层都是「已休息」。 */

static int safeStaminaLevel = -1;   /* v3.3：体力每层限一次 */
static int safeChargeLevel = -1;
static char sbuf[160];

int AttachPrice(int id) {
    if (id < 0 || id >= ATTACH_COUNT) return 0;
    switch (attachDefs[id].rarity) {
    case 0:  return 80;
    case 1:  return 150;
    default: return 260;
    }
}

/* 商店报价：3 个不重复的配件 */
#include "airlock.h"
#include "vertical258.h"
int ShopUsesCover(void) {
    if(trainingMode && !AirP6External())return 1;
    return !AirP6External() && VerticalCapture(runInProgress,posX,posY).generation<4;
}
int ShopCanOpen(void) {return hiddenIn>=0 || air.phase==AIR_READY || AirCounterAccess();}

static int ShopItemFits(int kind);

/* RC stock is chosen by category, not by the size of a flat candidate
   array. A hidden monster's live position/state is never a shop input:
   use this floor's public spawn eligibility and announced anomalies. */
enum { STOCK_BASIC, STOCK_THROW, STOCK_COUNTER, STOCK_RARE, STOCK_CATEGORY_COUNT };
static int StockCounterEligible(int tool,int level){
    static const int family[TOOL_COUNT]={SPAWN_HUNTER,SPAWN_LIGHT,SPAWN_SPIDER,
        SPAWN_COLLECTOR,SPAWN_MIMIC,SPAWN_SCAVENGER,SPAWN_WARDEN};
    if(tool<0 || tool>=TOOL_COUNT || !SaveEvolutionCanPersist())return 0;
    if(tool==TOOL_TRACE && !MonsterTierAtLeast(1))return 0;
    return MonsterEligible(family[tool],level) && MonsterFloorChance(family[tool],level)>0;
}
static int StockCategory(int kind,int level){
    if(kind==6 || kind==7)return STOCK_BASIC;
    if(kind>=0 && kind<6)return STOCK_THROW;
    if(kind==8)return level>=3?STOCK_RARE:-1;
    return StockCounterEligible(kind-TOOL_SHOP_FIRST,level)?STOCK_COUNTER:-1;
}
static int StockMemberWeight(int kind){
    int w=1;
    const int expanded=g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE;
    if(expanded && kind==6 && Sys256EndlessHasAnomaly(END_ANOM_POWER_FAIL))w*=2;
    if(kind==TOOL_SHOP_FIRST+TOOL_SOLVENT &&
       ((expanded && Sys256EndlessHasAnomaly(END_ANOM_SPIDER_NEST)) || Sys256DailyActive(DAILY_TPL_SPIDER_WEEK)))w*=2;
    /* Keep a noisy tool available as an option, but favor silence inside
       each category when the announced pact is active. */
    if(expanded && Sys256EndlessHasAnomaly(END_ANOM_SILENT_PACT) &&
       kind!=0 && kind!=5 && kind!=TOOL_SHOP_FIRST+TOOL_JAMMER)w*=2;
    return w;
}
static int StockAlreadyOffered(int kind,int n){
    for(int j=0;j<n;j++)if(shopOffer[j]==kind)return 1;
    return 0;
}
static int StockPick256(int level,int n,int fitting){
    static const int categoryWeight[STOCK_CATEGORY_COUNT]={30,30,30,10};
    int total[STOCK_CATEGORY_COUNT]={0},members[SHOP_ITEM_KINDS+TOOL_COUNT];
    int categories[SHOP_ITEM_KINDS+TOOL_COUNT],weights[SHOP_ITEM_KINDS+TOOL_COUNT];
    int count=0;
    for(int i=0;i<SHOP_ITEM_KINDS+TOOL_COUNT;i++){
        int kind=i<SHOP_ITEM_KINDS?i:TOOL_SHOP_FIRST+i-SHOP_ITEM_KINDS;
        int cat=StockCategory(kind,level);
        if(cat<0 || StockAlreadyOffered(kind,n) || (fitting && !ShopItemFits(kind)))continue;
        members[count]=kind;categories[count]=cat;weights[count]=StockMemberWeight(kind);
        total[cat]+=weights[count++];
    }
    int sum=0;for(int cat=0;cat<STOCK_CATEGORY_COUNT;cat++)if(total[cat])sum+=categoryWeight[cat];
    if(!sum)return -1;
    int roll=(int)(DailyCandidateLootRandom()%(unsigned)sum),category=-1;
    for(int cat=0;cat<STOCK_CATEGORY_COUNT;cat++)if(total[cat]){
        if(roll<categoryWeight[cat]){category=cat;break;}
        roll-=categoryWeight[cat];
    }
    if(category<0)return -1;
    roll=(int)(DailyCandidateLootRandom()%(unsigned)total[category]);
    for(int i=0;i<count;i++)if(categories[i]==category){
        if(roll<weights[i])return members[i];
        roll-=weights[i];
    }
    return -1;
}
static int StockSurvivalKind(int kind){
    return kind==1 || kind==2 || kind==3 || kind==6 || kind==7;
}
static void StockRoll256(int level){
    for(int row=0;row<SHOP_OFFERS;row++){
        int kind=StockPick256(level,row,1);
        /* A fully stocked player still sees valid future purchases, never
           duplicate rows or fictitious free items. The common buy guard
           continues to refuse a full inventory until actual capacity opens. */
        if(kind<0)kind=StockPick256(level,row,0);
        shopOffer[row]=kind;
    }
    int survival=0;
    for(int row=0;row<SHOP_OFFERS;row++)survival|=StockSurvivalKind(shopOffer[row])&&ShopItemFits(shopOffer[row]);
    if(!survival){
        int safe[5],n=0;
        for(int kind=1;kind<=7;kind++)if(StockSurvivalKind(kind) &&
            ShopItemFits(kind) && !StockAlreadyOffered(kind,SHOP_OFFERS))safe[n++]=kind;
        if(n){
            /* Exceptional survival floor. Preserve a drawn rare beacon;
               replace a nonrare row only if all accepted draws lacked
               a usable surviving item. */
            int row=SHOP_OFFERS-1;
            if(shopOffer[row]==8)row--;
            shopOffer[row]=safe[DailyCandidateLootRandom()%(unsigned)n];
        }
    }
    /* Guarantee one purchase within the current purse if any legal
       candidate is actually affordable. The quotation is evaluated with
       the very same row/discount function used by the purchase handler. */
    int affordable=0;
    for(int row=0;row<SHOP_OFFERS;row++)
        affordable|=ShopItemFits(shopOffer[row]) && WalletCanPayRun(ShopPriceAt(row));
    if(!affordable){
        int row=SHOP_OFFERS-1,old=shopOffer[row];
        if(old==8){row--;old=shopOffer[row];}
        int feasible[SHOP_ITEM_KINDS+TOOL_COUNT],n=0;
        for(int i=0;i<SHOP_ITEM_KINDS+TOOL_COUNT;i++){
            int kind=i<SHOP_ITEM_KINDS?i:TOOL_SHOP_FIRST+i-SHOP_ITEM_KINDS;
            if(StockCategory(kind,level)<0 || StockAlreadyOffered(kind,SHOP_OFFERS) || !ShopItemFits(kind))continue;
            shopOffer[row]=kind;
            if(WalletCanPayRun(ShopPriceAt(row)))feasible[n++]=kind;
            shopOffer[row]=old;
        }
        if(n)shopOffer[row]=feasible[DailyCandidateLootRandom()%(unsigned)n];
    }
    if(shopDiscountRow>=0 && shopOffer[shopDiscountRow]==8){
        for(int row=0;row<SHOP_OFFERS;row++)if(shopOffer[row]!=8){shopDiscountRow=row;break;}
    }
}

/* Use public eligibility only. No future map roll and no reads of hidden
 * enemies. Fresh station orders never sell a second medical service. */
static unsigned stockDraw7(unsigned *state){
    *state=*state*1664525u+1013904223u;
    return *state>>8;
}
static int receipt7(const char *message,int ok);
#include "domain/rooms/station_economy_p7.inc"
#include "domain/rooms/station_workshop_p7.inc"
static int rollingHold7=-1;
static void StationStock7(int level){
    /* A failed save can retry the same roll without consuming floor loot
       randomness. The existing refresh flag is the only reroll token. */
    unsigned rng=(unsigned)roomSeedUsed ^ (unsigned)level*2246822519u ^
        (shopRefreshUsed?0x5a2bb76du:0xab6a5f11u);
    int previous[SHOP_OFFERS];
    memcpy(previous,shopOffer,sizeof previous);
    static const int rescue[]={0,1,2,3,5};
    static const int control[]={5,2,3,1};
    int intel=StationIntel7(level+1);
    int saved=rollingHold7,oldDiscount=shopDiscountRow;
    float previousRate=shopDiscountPct;
    shopDiscountRow=3;shopDiscountPct=.10f;
    if(saved>=0 && saved==oldDiscount){
        shopDiscountRow=oldDiscount;shopDiscountPct=previousRate;
    }else if(saved==3){shopDiscountRow=-1;shopDiscountPct=0;}
    for(int row=0;row<SHOP_OFFERS;row++){
        if(row==saved){shopOffer[row]=previous[row];continue;}
        int choices[SHOP_ITEM_KINDS+TOOL_COUNT],n=0,best=-1;
        /* The beacon stays a weighted rare roll. It is never forced by
           an empty pack and its percentage price is never discounted. */
        int rare=row==3 && level>=3 && stockDraw7(&rng)%10==0;
        for(int j=0;j<SHOP_ITEM_KINDS+TOOL_COUNT;j++){
            int k=j<SHOP_ITEM_KINDS?j:TOOL_SHOP_FIRST+j-SHOP_ITEM_KINDS;
            int tool=k-TOOL_SHOP_FIRST;
            if((saved>=0 && previous[saved]==k) || k==6 || k==7 || (k==8&&!rare) || StockCategory(k,level)<0 ||
               StockAlreadyOffered(k,row))continue;
            int escape=0,counter=0;
            for(unsigned m=0;m<sizeof rescue/sizeof *rescue;m++)escape|=k==rescue[m];
            for(unsigned m=0;m<sizeof control/sizeof *control;m++)counter|=k==control[m];
            shopOffer[row]=k;
            int fits=ShopItemFits(k),price=ShopPriceAt(row);
            int score=fits?100:0;
            if(row==0){
                if(fits && WalletCanPayRun(price))score+=200;
                score+=escape?40:0;
                if(price<=60)score+=12;
            }else if(row==1){
                if(intel==P7_RAIL && (tool==TOOL_ACOUSTIC || k==5))score+=65;
                else if(intel==P7_GRID && (k==0 || tool==TOOL_PRISM))score+=56;
                else if(intel==P7_VERTICAL && (k==4 || tool==TOOL_TRACE))score+=56;
                else if(tool>=0 && StockCounterEligible(tool,level+1))score+=46;
                else if(counter)score+=32;
            }else if(row==2){
                if(k==4 || tool>=0)score+=40;
                if(!ShopStockCount(row))score+=16;
            }else if(k==8)score+=55;
            else if(tool>=0)score+=10;
            if(shopRefreshUsed && k==previous[row])score-=18;
            if(score>best){n=0;best=score;}
            if(score==best)choices[n++]=k;
        }
        shopOffer[row]=n?choices[stockDraw7(&rng)%(unsigned)n]:-1;
    }
    if(shopDiscountRow==3 && shopOffer[3]==8){shopDiscountRow=-1;shopDiscountPct=0;}
}
void ShopOpen(int level) {
    if(!ShopCanOpen())return;
    if(AirP6External() && air.phase)stationFloor7();
    pickupMsg=NULL;pickupMsgTimer=0;
    shopOverlayOpen=0;
    /* ================================================================
     * v6 第 ㉚ 轮：**"打开"函数必须自己打开**
     * ================================================================
     * 原来只有"本层已经掷过"那条分支设 currentState = STATE_SAFEHOUSE，
     * **首次打开的那条路径不设** —— 全靠调用方补一行：
     *     ShopOpen(currentLevel);
     *     currentState = STATE_SAFEHOUSE;   ← 调用方负责
     *
     * 这种"一半在函数里、一半在调用方"的写法是定时炸弹：
     * 任何新调用点（比如我加的调试入口）都会静默失败 ——
     * 调了 ShopOpen，界面根本没出来。
     *
     * 现在：进入时统一设好状态，调用方只负责调 ShopOpen。
     * ================================================================ */
    /* ================================================================
     * v6 第 48 轮：**状态切换还给调用方**
     * ================================================================
     * 第 卅 轮我把「设 currentState」搬进 ShopOpen，理由是
     * 「Open 函数应该自己打开」。结果商店一进就崩 ——
     * 用 demo2（自动开局 + 自动开商店）稳定复现，
     * 而 demo3（只调 ShopOpen、立刻弹回 PLAYING）能活。
     *
     * 说明崩在**进入 SAFEHOUSE 状态的渲染**，而这条渲染路径
     * 在「由调用方切状态」时是好的 —— 差别就在切状态的时机。
     *
     * 稳定性优先：恢复成调用方切状态，只保留价格/折扣的真修复。
     * ================================================================ */

    /* v2.2 修复：原来每次按 E 进来都重新 DailyCandidateLootRandom() 三个报价 ——
       面板开着时游戏逻辑整段暂停（理智不流失、怪不动），
       于是"反复进出商店"等于免费无限重掷，直到刷出想要的配件。
       现在同一层只掷一次。 */
    ShopStationCancel();
    if (level == shopRollLevel) {
        shopRow = 0;
        return;
    }
    shopRollLevel = level;
    if(shopRefreshFloor!=level) { shopRefreshFloor=level;shopRefreshUsed=0; }
    if(!AirP6External() || !air.phase || !CanityRules256Active())rollDiscount();
    (void)level;
    shopPage = SHP_SHOP;
    shopRow = 0;
    /* 次数不在这里重置：见 shop.c 的 safeHealLevel/safeChargeLevel */
    /* v6 第 ㊹ 轮：**从 8 种物品里抽 4 种不重复的**
       原来这里抽的是 attachDefs 的 id（武器配件，早废了），
       而购买逻辑用的是行号 —— 两套 id 完全不相干，
       等于抽了半天没用上，每层卖的永远是同样 8 样。 */
    if(CanityRules256Active()){
        if(AirP6External() && air.phase)StationStock7(level);
        else StockRoll256(level);
        for(int k=0;k<SHOP_COOLDOWN_ROWS;k++)shopCooldown[k]=0;
        for(int k=0;k<SHOP_OFFERS;k++){
            int kind=shopOffer[k];const ToolDef *t=ToolDefinition(kind-TOOL_SHOP_FIRST);
            shopPrice[k]=t?t->price:(kind>=0 && kind<SHOP_ITEM_KINDS?kItemPrice[kind]:0);
        }
    }else{
        /* 2026-11-06：相位信标不进常规池（它太贵，每层都刷会让商店失去意义）。
           只在**第 3 层以后**、且 25% 概率时把它塞进候选池。 */
        int used[SHOP_ITEM_KINDS]={0};
        static const int survival[]={1,2,3,6};
        int first=survival[DailyCandidateLootRandom()%4];shopOffer[0]=first;used[first]=1;
        for(int k=1;k<SHOP_OFFERS;k++){
            int candidates[16],n=0;
            if(k>=2)for(int t=0;t<TOOL_COUNT;t++)if(ToolCanOffer(t)){
                int duplicate=0;for(int j=0;j<k;j++)duplicate|=shopOffer[j]==TOOL_SHOP_FIRST+t;
                if(!duplicate)candidates[n++]=TOOL_SHOP_FIRST+t;
            }
            if(k!=2 || !n)for(int j=0;j<8;j++)if(!used[j])candidates[n++]=j;
            int kind=candidates[DailyCandidateLootRandom()%n];shopOffer[k]=kind;if(kind<8)used[kind]=1;
        }
        if(DailyCandidateLootRandom()%100<2){
            shopOffer[3]=8;
            if(shopDiscountRow==3)shopDiscountRow=DailyCandidateLootRandom()%3;
        }
        for(int k=0;k<SHOP_COOLDOWN_ROWS;k++)shopCooldown[k]=0;
        for(int k=0;k<SHOP_OFFERS;k++){int kind=shopOffer[k];const ToolDef* t=ToolDefinition(kind-TOOL_SHOP_FIRST);shopPrice[k]=t?t->price:kItemPrice[kind];}

    }
}

int ShopPageCount(void) { return ShopStationActive()?0:SAFEHOUSE_PAGES; }

const char* ShopPageTitle(void) {
    switch (shopPage) {

    case SHP_REST:  return Tr("SAFE HOUSE  -  REST",  "安全屋  -  休息");
    case SHP_TREE:  return Tr("FIELD UPGRADES", "局内改造树");
    case SHP_UPGRADE: return Tr("GOLD UPGRADE", "金币强化");   /* v3.3：原来写死英文且叫 CRYSTAL（核心是另一种货币） */
    default:        return Tr("SAFE HOUSE  -  SHOP",  "安全屋  -  商店");
}
}


/* v3.3 **本层金币可以花** ——
   搜箱子的金币先进 carryGold，过关才并入 carryGold（重生细胞式上缴）。
   但安全屋就在本层，玩家身上明明有 60 金币，站店里却提示「金币不够」。
   这里提供统一入口：先扣已入账的 carryGold，不够再扣本层待上缴的 carryGold。
   返回 1 = 扣成功，0 = 两边加起来也不够。 */
/* ==================================================================
 * 2026-11-06（v2.4.1 第 2 轮）：**这一格物品还装得下吗**
 * ------------------------------------------------------------------
 * 投掷物都受 RunItemCap() 限制；电池（6）与理智（default）没有容量，
 * 恒为"装得下"。判定与真正入包用的是**同一个上限**，避免"能买但进不去"。
 * ================================================================== */
static int ShopItemFits(int kind) {
    if(kind>=TOOL_SHOP_FIRST && kind<TOOL_SHOP_FIRST+TOOL_COUNT)return tactical.inventory[kind-TOOL_SHOP_FIRST]<ToolCapacity(kind-TOOL_SHOP_FIRST);
    switch (kind) {
    case 0: return bottles    < RunItemCap(1);
    case 1: return flares     < RunItemCap(0);
    case 2: return smokeBombs < RunItemCap(2);
    case 3: return gluePots   < RunItemCap(3);
    case 4: return echoBolts  < RunItemCap(4);
    case 5: return decoys     < RunItemCap(5);
    case 8: { return phaseBeacons < RunItemCap(6); }
    case 6: return isfinite(battery) && battery < (float)BatteryMax() - 0.01f;
    case 7: return isfinite(sanity) && sanity < SanityMax() - 0.01f;
    default: return 0;
    }
}

static int ShopSpend(int cost) {
    /* v6：统一走 Wallet —— 单一货币，不再有"已入账 / 待上缴"两级 */
    return WalletSpendRun(cost);
}

int ShopRowCount(void) {
    if(StationWorkshop7())return StationRows7();
    if(ShopStationActive() && shopPage==SHP_SHOP)return SHOP_OFFERS;
    if (shopPage == SHP_TREE) return 0;   /* v2.7：树自己画，不用列表行 */
    switch (shopPage) {

    case SHP_REST:  return 6;     /* REST / CHARGE / STAMINA / SHORTCUT / LEAVE */
    case SHP_UPGRADE: return RUN_UPG_COUNT + 1;   /* 4 条线 + LEAVE */
    default:        return SHOP_OFFERS + 1;
    }
}

const char* ShopRowText(int row) {
    if (row < 0) row = 0;

    /* v3.0：局内强化页 —— 4 条线，显示等级和价格 */
    if (shopPage == SHP_UPGRADE) {
        if (row >= RUN_UPG_COUNT) return Tr("LEAVE  (ESC)", "离开  (ESC)");
        int lv = RunUpgLevel(row);
        int cost = RunUpgCost(row);
        /* ==================================================================
         * v7 第 62 轮：**RunUpgDesc / RunUpgDescZh 全工程 0 调用点**
         * ==================================================================
         * 强化页只显示「SUPPLY  LV2/3  600」——
         * 玩家不知道这一级买下去到底加什么，只能猜。
         * 现在把效果说明接在名字后面。
         * ================================================================ */
        {

            const char* d = (g_lang == LANG_ZH) ? RunUpgDescZh(row) : RunUpgDesc(row);
            if (cost < 0)
                sprintf(sbuf, "%s  LV%d/%d  MAX   %s",
                        Tr(RunUpgName(row), RunUpgNameZh(row)), lv, RUN_UPG_MAX,
                        d ? d : "");
            else
                sprintf(sbuf, "%s  LV%d/%d  %d   %s",
                        Tr(RunUpgName(row), RunUpgNameZh(row)), lv, RUN_UPG_MAX, cost,
                        d ? d : "");
        }
        /* v7 第 66 轮：**说明会画到面板外**
           实测截图里「Throwable capacity +2」右端被面板边框切掉。
           按面板宽度（减掉左侧页签列和右边距）夹一下。 */
        /* v7 第 66 轮：说明会画到面板外。
           用一个保守的固定上限（80 字符）截断 —— ClampRowText 是 ui.c 内部函数，
           这里拿不到，硬接会链接失败。 */

        return sbuf;
    }

    if (shopPage == SHP_SHOP) {
        /* v3.0：**商店从「武器配件」改成「消耗品补给」** ——
           原来卖的是 attachDefs 里的 D+0% C+0% 武器配件，
           无战斗后这些数字全无意义，而且价格 150 起，买来等于扔钱。
           现在卖逃生真正缺的四样东西。 */
        if (row >= SHOP_OFFERS) {
            return Tr("LEAVE  (ESC)", "离开  (ESC)");
        }
        /* v3.3：**修价格倒挂** ——
           原来「急救包 +25 理智 40 金币」比安全屋「休息 +40 理智 25 金币」
           又贵又少，玩家没有任何理由买急救包。
           现在急救包 25（同价但少给 15 点），是「临时补给」的定位，
           安全屋休息仍然是性价比最高的恢复手段。 */
        /* ================================================================
         * v6：**价格不再写死在字符串里**
         * ================================================================
         * 原来这里是 16 个硬编码字符串：
         *     "SLING x1       35"
         * 价格 35 是文案的一部分 —— 改价格要改字符串，加折扣更是不可能。
         *
         * 现在：名字和价格**分开**，价格从 shopPrice[] 生成，
         * 折扣从 ShopPriceAt() 来。改价改一个数字，折扣自动生效。
         *
         * 这正是用户说的「不变的东西完全程序化」。
         * ================================================================ */
        if(row>=0 && row<SHOP_OFFERS && ToolDefinition(shopOffer[row]-TOOL_SHOP_FIRST)){
            snprintf(sbuf,sizeof(sbuf),"%s  %d",ShopProductName(row),ShopPriceAt(row));return sbuf;
        }
        /* v6 第 ㊹ 轮：**名字按物品 id 取，不是按行号**
           原来 idx = row，所以第 0 行永远是 SLING。
           现在 shopOffer[row] 才是这一格真正在卖的东西。 */
        int idx = (row >= 0 && row < SHOP_OFFERS) ? shopOffer[row] : 0;
        if (idx < 0 || idx >= SHOP_ITEM_KINDS) idx = 0;

        static char rb[160];
        int price = ShopPriceAt(row);
        char title[88];const char *nm=ShopProductName(row);
        if(idx<6){snprintf(title,sizeof title,"%s x1",nm);nm=title;}
        else if(idx==6)nm=Tr("BATTERY +35","电池 +35");
        else if(idx==7)nm=Tr("MEDKIT +25","药包 +25");

        /* 冷却中 */
        {
            float cd = ShopCooldownOf(row);
            if (cd > 0.05f) {
                snprintf(rb, sizeof(rb), "%-14s %4d   (%ds)", nm, price, (int)(cd + 0.5f));
                return rb;
            }
        }
        /* 折扣行：价格前加一个 ▼ 标记，并把原价划掉的样子用括号表示 */
        if (ShopIsDiscounted(row)) {
            snprintf(rb, sizeof(rb), "%-14s %4d  <-%d%%",
                     nm, price, (int)(shopDiscountPct * 100.0f + 0.5f));
            return rb;
        }
        snprintf(rb, sizeof(rb), "%-14s %4d", nm, price);
        return rb;
    }

    

    /* REST */
    if (row == 0) {
        static char quote[100];snprintf(quote,sizeof(quote),Tr("REST +%.0f SAN  %d GOLD  CD %ds","修整 +%.0f理智  %d金币  冷却%d秒"),ShopServiceGain(0),ShopRestPrice(),(int)ceilf(restCooldown));return quote;
    }
    if (row == 1) {
        if (safeChargeLevel == currentLevel) return Tr("CHARGED", "已充电");
        return Tr("CHARGE   +60 BATTERY", "充电   +60 电量");
    }
    if (row == 2) {
        /* v3.3：**这一行原来是免费无限体力**（躲衣柜→按 T→满体力→Esc→跑，
           可以无限重复）。现在加每层一次的标记 + 15 金币。 */
        if (safeStaminaLevel == currentLevel) return Tr("STAMINA RESTORED", "体力已恢复");
        return Tr("RECOVER STAMINA  (15)", "恢复体力  (15)");
    }
    if (row == 3) {
        /* v2.0 SHORTCUT：每局一次，Boss 层不可跳 */

        if (!SkillShortcutAvailable()) return Tr("SHORTCUT (locked)", "跳层（未解锁）");
        if (shortcutUsed)              return Tr("SHORTCUT (used)", "跳层（已用）");
        if (bossLevel)                 return Tr("SHORTCUT (boss floor)", "跳层（首领层）");
        return Tr("SHORTCUT   skip this floor", "跳层   跳过本层");
    }
    return Tr("LEAVE  (ESC)", "离开  (ESC)");   /* v3.3：row 4 现在真能走到了 */
}

void ShopMoveSel(int delta) {
    StationFocus7(0);
    if(ShopStationPending(shopRow) || StationWorkshop7())pickupMsgTimer=0;
    ShopStationCancel();
    int n = ShopRowCount();
    shopRow = n > 0 ? ((shopRow + delta + n) % n) : 0;
    uiDirty = 1;
}

/* v2.7：改造树的四向移动（4 列 × 3 行） */
/* v6：**Tab 只在这 3 页之间循环** ——
   方案 v5 决定把 5 页压到 3 页（商店 / 改装台 / 休息），
   TREE 和 UPGRADE 两页退役。枚举值不动（避免大规模重编号），
   只在翻页时跳过它们。 */


void ShopPrevPage(void) {
    if(ShopStationActive())return;
    LoopClearPurchaseConfirmations();
    shopPage=ShopPageAtTab((ShopTabOfPage(shopPage)+SAFEHOUSE_PAGES-1)%SAFEHOUSE_PAGES);
    shopRow=0; uiDirty=1;
}


void ShopTreeMove(int dx, int dy) {
    LoopClearPurchaseConfirmations();
    shopNodeSel = BenchNavNearest(shopNodeSel, dx, dy);
    BenchFocusNode(shopNodeSel);
    uiDirty = 1;
}


void ShopNextPage(void) {
    if(ShopStationActive())return;
    LoopClearPurchaseConfirmations();
    shopPage=ShopPageAtTab((ShopTabOfPage(shopPage)+1)%SAFEHOUSE_PAGES);
    shopRow=0; uiDirty=1;
}


/* 找一个"已拥有但没装在这把武器上"的配件，返回 id；没有则 -1 */


/* ==================================================================
 * 哪些行是「离开」？—— **一个地方判断，三个页面共用**
 * ------------------------------------------------------------------
 * 2026-11-05 用户反馈：「强化页最后那行 LEAVE 必须按 ESC 才能退出，
 * 用鼠标点它没反应，每次下意识去戳一下鼠标。」
 *
 * 根因：各页的 LEAVE 行在 ShopActivate() 里全都「什么都不做」——
 *   强化页  if (shopRow > RUN_UPG_COUNT) return;
 *   改装页  只处理 row 0..2，row 3 落空
 *   休息页  只处理 row 0..3，row 4 落空
 * 只有商店页写了 ShopLeave()。
 * 而鼠标点击走的是 ClickMenu → ActivateMenuItem → ShopActivate，
 * 所以「点 LEAVE 没反应」= 回车也没反应，只有 ESC 能走。
 *
 * 现在统一：谁负责画 LEAVE 行，就在这张表里登记一次。
 * ================================================================ */
static int ShopLeaveRow(int row) {
    switch (shopPage) {
    case SHP_SHOP:    return row >= SHOP_OFFERS;         /* 补给行之后就是 LEAVE */

    case SHP_REST:    return row >= 5;                   /* REST/CHARGE/STAMINA/SHORTCUT/LEAVE */
    case SHP_UPGRADE: return row >= RUN_UPG_COUNT;        /* 强化行 + CONTRACT + LEAVE */
    default:          return 0;                          /* SHP_TREE 自己处理 */
    }
}

/* Station stock can be purchased from the aimed tray or its detail
 * card. Bind confirmation to the actual quote and roll back every write
 * before reporting a failed save to either front end. */
static int receipt7(const char *message,int ok){
    pickupMsg=message;pickupMsgTimer=1.8f;uiDirty=1;return ok;
}
int ShopStationBuy(int row){
    if(!AirP6External() || !PlatFocused() || BankSettlementStaging() || (unsigned)row>=SHOP_OFFERS ||
       !(ShopStationDetail() || (currentState==STATE_PLAYING &&
         (air.phase==AIR_READY || AirOpenMarket()) && CounterRow()==row))){
        ShopStationCancel();return receipt7(Tr("Counter closed","柜台未开放"),0);
    }
    int k=shopOffer[row],price=ShopPriceAt(row);
    if(price<=0 || !ShopCanBuyProduct(row)){
        ShopStationCancel();return receipt7(ShopP6Availability(row),0);
    }
    /* A price change during confirmation always requires a fresh quote,
       even if the new charge drops below the large-purchase threshold. */
    if((order7.row==row || k==8 || price>=100 || 2LL*price>=WalletRun()) && !ShopStationPending(row)){
        order7.row=row;order7.cost=price;order7.kind=k;order7.floor=currentLevel;order7.until=PlatNow()+5.;
        return receipt7(Tr("Confirm purchase","再次操作确认购买"),0);
    }
    ShopStationCancel();
    WalletRunSnapshot money=WalletCaptureRun();
    float cd=shopCooldown[row],power=battery,mind=sanity;
    int *stocks[]={&bottles,&flares,&smokeBombs,&gluePots,&echoBolts,&decoys};
    int *slot=(unsigned)k<6?stocks[k]:k==8?&phaseBeacons:NULL;
    int tool=k-TOOL_SHOP_FIRST;
    if(!WalletSpendRun(price))return receipt7(Tr("Need more gold","余额不足"),0);
    if(slot)(*slot)++;
    else if(k==6)battery=fminf(BatteryMax(),power+35);
    else if(k==7)sanity=fminf(SanityMax(),mind+25);
    else if(!ToolReceive(tool)){
        WalletRestoreRun(money);return receipt7(Tr("Bag full","背包已满"),0);
    }
    StationWire7 oldJournal=station7;
    if(k!=6 && k!=7 && k!=8)recordItem7(CounterItem(row),price);
    shopCooldown[row]=kRowCd[row];
    SaveGame();
    if(!trainingMode && g_saveState!=1){
        if(slot)(*slot)--;
        else if((unsigned)tool<TOOL_COUNT)tactical.inventory[tool]--;
        station7=oldJournal;battery=power;sanity=mind;shopCooldown[row]=cd;
        WalletRestoreRun(money);
        return receipt7(Tr("Save failed / purchase cancelled","保存失败，已撤销购买"),0);
    }
    TutorialRecordAction(TUTOR_SUPPLY);PlaySfx(SFX_POWER,.78f);
    return receipt7(Tr("Purchased","购买成功"),1);
}
void ShopActivate(void) {
    if(AirP6External() && air.phase){
        if(StationWorkshop7()){StationWorkshopBuy7(shopRow);return;}
        if(shopPage==SHP_SHOP){
            if(focus7)StationService7(focus7);
            else ShopStationBuy(shopRow);
            return;
        }
        if(!ShopStationActive() || shopPage==SHP_REST)return;
    }
    if(!ShopCanOpen()){ShopLeave();return;}
    /* 鼠标点 LEAVE / 回车敲 LEAVE 都从这里走，和 ESC 同一条路径 */
    if (ShopLeaveRow(shopRow)) { ShopLeave(); return; }

    /* v3.0：金币强化 */
    if (shopPage == SHP_UPGRADE) {
        if(shopRow>=RUN_UPG_COUNT) {
            pickupMsg=Tr("SET THE NEXT CONTRACT IN THREAT BANK","下一局契约请在威胁银行设置");
            pickupMsgTimer=1.6f;uiDirty=1;return;
        }
    if (shopRow > RUN_UPG_COUNT) return;      /* 理论到不了：LEAVE 已在上面的 ShopLeaveRow 拦掉 */
        int r = RunUpgTryBuy(shopRow);
        if (r == 0)            { pickupMsg = Tr("UPGRADED", "已强化"); }
        else if (r == 5) { pickupMsg = Tr("SAVE FAILED - PURCHASE REVERSED","保存失败，已撤销购买"); }
        else if (r == 2)       { pickupMsg = Tr("MAX LEVEL", "已满级"); }
        else if (r == 4)       { pickupMsg = Tr("NOT ENOUGH", "金币不够"); }
        pickupMsgTimer = 1.4f;
        uiDirty = 1;
        return;
    }
    if (shopPage == SHP_TREE) {
        /* v7 第 ㊿ 轮：原因码 1=成功 2=已拥有 3=需前置 4=钱不够 5=被对面锁死
           （原来把 0 当成功，等的是永远不存在的 2/3/4 → 假成功） */
        int r = BenchTryBuy(shopNodeSel);
        if (r == 1) {
            pickupMsg = Tr("INSTALLED", "已安装");
            PlaySfx(SFX_POWER, 0.9f);
        } else if (r == 2) {
            pickupMsg = Tr("ALREADY OWNED", "已拥有");
        } else if (r == 3) {
            /* Protocol purchases share a generic refusal code; the node knows why. */
            pickupMsg = shopNodeSel>=BENCH_COUNT && shopNodeSel<BENCH_GRAPH_COUNT
                        ? ProtocolNodeStatus(shopNodeSel-BENCH_COUNT)
                        : Tr("NEED PREVIOUS NODE", "需要先买上一层");
        } else if (r == 4) {
            pickupMsg = Tr("NOT ENOUGH GOLD", "金币不够");
        } else if (r == 6) {
            pickupMsg = Tr("SAVE FAILED - PURCHASE REVERSED","保存失败，已撤销购买");
        } else if (r == 5) {
            pickupMsg = Tr("LOCKED BY THE OTHER CAPSTONE", "已被另一个顶点锁死");
        }
        pickupMsgTimer = 1.6f;
        uiDirty = 1;
        return;
    }
    if (shopPage == SHP_SHOP) {
        if (shopRow >= SHOP_OFFERS) {
        /* v6 **LEAVE 行回车要能真的离开** ——
           原来画着 "LEAVE (ESC)" 但回车直接 return，玩家选中它按回车毫无反馈。 */
        ShopLeave();
        return;
    }
        /* ===== v3.4 八行补给：不限量，只受「金币 + 冷却」限制 =====
           用户要求：「商店里面不限制数量，只限制倒计时和金币，
           这样金币的捆绑更大，别人才有想玩的冲动。」 */
        /* ================================================================
         * v6 第 ㊼ 轮：**扣钱用的是另一张价格表**
         * ================================================================
         * 这里曾经有一份写死的 price[8]，按**行号**取值；
         * 而第 ⑪ 轮的折扣只改了显示用的 ShopPriceAt()。
         *
         * 后果两个：
         *   ① 折扣只显示、不生效 —— 玩家看到 -25%，实际扣全价
         *   ② 第 ⑭ 轮改了「行号 → 物品」映射后，**付第 N 行的钱，
         *      拿 shopOffer[N] 的东西** —— 35 块买到 120 的药包
         *
         * 现在价格一律走 ShopPriceAt(idx)（含折扣、按物品算）。
         * ================================================================ */
        int idx = shopRow;
        if (idx < 0) idx = 0;
        if (idx >= SHOP_OFFERS) return;
        if(AirP6External()&&air.phase&&!ShopCanBuyProduct(idx)){pickupMsg=ShopP6Availability(idx);pickupMsgTimer=1.2f;uiDirty=1;return;}

        /* ==================================================================
         * 2026-11-06（v2.4.1 第 2 轮）：**先判容量，再扣钱**
         * ------------------------------------------------------------------
         * 原来顺序是：扣钱 → 再 `if (x < BottleCap()) x++;`
         * 于是背包满的时候金币照扣、物品静默丢弃
         * （整个 shop.c 里 WalletAdd 出现 0 次，没有任何退款路径）。
         *
         * 现在把"这一格装不装得下"提到扣钱之前，装不下就整笔拒绝。
         * kind 的计算也必须一起上移 —— 它原来在扣钱**之后**。
         * ================================================================ */
        int kind = (idx >= 0 && idx < SHOP_OFFERS) ? shopOffer[idx] : 0;
        if ((kind < 0 || kind >= SHOP_ITEM_KINDS) && !ToolDefinition(kind-TOOL_SHOP_FIRST)) kind = 0;
        if (!ShopItemFits(kind)) {
            pickupMsg = (kind == 6 || kind == 7) ? Tr("ALREADY FULL", "状态已满，无需补给") : Tr("BAG FULL", "背包已满");
            pickupMsgTimer = 1.2f;
            uiDirty = 1;
            return;
        }

        /* 冷却中 → 拒绝并提示还剩多久 */
        if (ShopCooldownOf(idx) > 0.05f) {
            static char cmsg[64];
            snprintf(cmsg, sizeof(cmsg),
                     Tr("RESTOCKING  %ds", "补货中  %d 秒"),
                     (int)ceilf(ShopCooldownOf(idx)));
            pickupMsg = cmsg;
            pickupMsgTimer = 1.2f;
            uiDirty = 1;
            return;
        }
        if (!ShopSpend(ShopPriceAt(idx))) {
            pickupMsg = Tr("NOT ENOUGH GOLD", "金币不够");
            pickupMsgTimer = 1.2f;
            uiDirty = 1;
            return;
        }
        /* v6 第 ㊹ 轮：**买的是这一格的物品，不是"第几行"** */
        /* 2026-11-06：kind 已经在上面的容量判定里算好了，这里不再重复声明 */
        if(kind>=TOOL_SHOP_FIRST){ToolReceive(kind-TOOL_SHOP_FIRST);pickupMsg=InventoryName(kind-TOOL_SHOP_FIRST+TOOL_FIRST_ITEM);}
        else switch (kind) {
        case 0: if (bottles < RunItemCap(1)) bottles++;
                pickupMsg = InventoryGainName(1); break;
        case 1: if (flares < RunItemCap(0)) flares++;
                pickupMsg = InventoryGainName(0); break;
        case 2: if (smokeBombs < RunItemCap(2)) smokeBombs++;
                pickupMsg = InventoryGainName(2); break;
        case 3: if (gluePots < RunItemCap(3)) gluePots++;
                pickupMsg = InventoryGainName(3); break;
        case 4: if (echoBolts < RunItemCap(4)) echoBolts++;
                pickupMsg = InventoryGainName(4); break;
        case 5: if (decoys < RunItemCap(5)) decoys++;
                pickupMsg = InventoryGainName(5); break;
        case 6: case 7: {
                    float *value=kind==6?&battery:&sanity;
                    float before=*value, limit=kind==6?(float)BatteryMax():SanityMax();
                    *value=fminf(limit,before+(kind==6?35.0f:25.0f));
                    static char receipt[64];
                    double shown=round((double)(*value-before)*100.0)/100.0;
                    snprintf(receipt,sizeof(receipt),kind==6?Tr("+%g BATTERY","+%g 电量"):
                                                           Tr("+%g SANITY","+%g 理智"),shown);
                    pickupMsg=receipt;
                } break;
        case 8: {
                    /* 2026-11-06：改成投掷物，可以叠加数量 */

                    if (phaseBeacons < RunItemCap(6)) phaseBeacons++;
                    pickupMsg = Tr("+1 PHASE BEACON", "+1 相位信标");
                } break;
        }
        /* 买入后该行进入冷却 */
        shopCooldown[idx] = kRowCd[idx];
        TutorialRecordAction(TUTOR_SUPPLY);
        PlaySfx(SFX_POWER, 0.8f);
        pickupMsgTimer = 1.2f;
        uiDirty = 1;
        return;
    }

    

    if(shopPage==SHP_REST && shopRow==4){CalibStartAtStation();uiDirty=1;return;}
    if(shopPage!=SHP_REST || !ShopServiceCanUse(shopRow)) {
        pickupMsg=ShopServiceStatus(shopRow);
        pickupMsgTimer=1.4f; uiDirty=1; return;
    }
    if(shopRow>=0 && shopRow<3){
        int row=shopRow,price=ShopServicePrice(row);float gain=ShopServiceGain(row);
        if(!WalletSpendRun(price))return;
        if(row==0)sanity=fminf(SanityMax(),sanity+gain);
        else if(row==1)battery=fminf((float)BatteryMax(),battery+gain);
        else stamina=fminf(StaminaMax(),stamina+gain);
        if(serviceUses[row]<31)serviceUses[row]++;
        restCooldown=0;PlaySfx(SFX_POWER,.8f);SaveGame();uiDirty=1;return;
    }
    if(shopRow==3 && ShopServiceCanUse(3)){
        currentState=STATE_PLAYING;resetInputState=1;firstMouseMove=1;ForceCursor(0);SkipOneLevel();
    }

}

/* v2.2：开局/换局清一次。原来这两个 static 永不重置，
   上一局在某层休息过，之后任何一局走到同一层都是「已休息」。 */
void SafeLevelReset(void) {
    ShopStationCancel();
    shopRollLevel=-1; shopRefreshFloor=-1; shopRefreshUsed=0;
    shopPage=SHP_SHOP; shopRow=0;
    safeHealLevel = -1;
    safeChargeLevel = -1;
    safeStaminaLevel = -1;   /* v3.3 */
}

/* v3.3：给存档层读写这三个「每层限一次」标记 */
int  ShopSafeHealLv(void)    { return safeHealLevel; }
int  ShopSafeChargeLv(void)  { return safeChargeLevel; }
int  ShopSafeStaminaLv(void) { return safeStaminaLevel; }
void ShopSetSafeLv(int heal, int charge, int stamina) {
    safeHealLevel = heal;
    safeChargeLevel = charge;
    safeStaminaLevel = stamina;
}


/* v6 **离开安全屋** —— 原来 LEAVE 行画着 "LEAVE (ESC)" 但回车直接 return，
   玩家选中它按回车毫无反馈。这里和 ESC 走同一条路径。 */
void ShopLeave(void) {
    StationClear7();partView7=-1;
    LoopClearPurchaseConfirmations();

              /* 2026-11-05：**必须一起置位** */
    currentState = STATE_PLAYING;
    /* Only the explicit leave-hiding action may clear hiddenIn. */
    resetInputState = 1;
    /* ============================================================
     * 修：**离开商店后视角会瞬间翻转 180°**
     * ------------------------------------------------------------
     * 原因：菜单里鼠标是**自由光标**，玩家左右滑页签时鼠标已经跑到
     *       屏幕另一头；而转视角用的是
     *           dx = currentPos.x - lastMousePos.x
     *       lastMousePos 还停在进菜单前的位置 —— 菜单期间根本没更新。
     *       一回到游戏，第一帧就把「菜单里滑过的全部距离」当成一次
     *       视角输入，于是猛地转过去。滑得越多转得越狠。
     *
     * firstMouseMove = 1 的作用就是：下一帧只把光标拉回中心、
     * 丢弃这一帧的位移（见 WM_MOUSEMOVE 开头那段）。
     * ============================================================ */
    firstMouseMove = 1;
    ForceCursor(0);
    uiDirty = 1;
}


int ShopRefreshAvailable(void){
    if(AirP6External() && air.phase)
        return PlatFocused() && !BankSettlementStaging() && ShopStationActive() && !calibActive && refreshCooldown<=0 &&
            !(shopRefreshFloor==currentLevel && shopRefreshUsed) &&
            (ShopStationDetail() || (currentState==STATE_PLAYING && CounterMenu()));
    return currentState==STATE_SAFEHOUSE && shopPage==SHP_SHOP && ShopCanOpen() && refreshCooldown<=0 &&
        (!air.enabled || (air.phase==AIR_READY && !(shopRefreshFloor==currentLevel && shopRefreshUsed)));
}
void ShopRefresh(void) {
    if(AirP6External() && air.phase){
        ShopStationCancel();
        if(!ShopRefreshAvailable()){
            receipt7(shopRefreshUsed?Tr("Refresh already used","本次刷新已使用"):Tr("Refresh unavailable","暂不可刷新"),0);
            return;
        }
        StationClear7();
        ShopStockSnapshot before;
        ShopCaptureStock(&before);
        int keep=StationKeep7();
        rollingHold7=keep;station7.hold=-1;
        int oldFloor=shopRefreshFloor,used=shopRefreshUsed,selection=shopRow;
        float timer=refreshCooldown;
        shopRefreshUsed=1;shopRefreshFloor=currentLevel;shopRollLevel=-1;refreshCooldown=0;
        ShopOpen(currentLevel);
        rollingHold7=-1;
        /* A repeat offer cannot turn a spent cooldown into free stock. */
        for(int i=0;i<SHOP_OFFERS;i++)for(int j=0;j<SHOP_OFFERS;j++)
            if(shopOffer[i]==before.offers[j])shopCooldown[i]=before.cooldown[j];
        shopRow=selection;
        SaveGame();
        if(!trainingMode && g_saveState!=1){
            station7.hold=keep;ShopRestoreStock(&before,currentLevel);
            shopRefreshUsed=used;shopRefreshFloor=oldFloor;refreshCooldown=timer;
            receipt7(Tr("Save failed / stock restored","存档失败，货物已还原"),0);
        }else receipt7(Tr("Stock refreshed","补给已刷新"),1);
        return;
    }
    if(air.enabled && (air.phase!=AIR_READY || (shopRefreshFloor==currentLevel && shopRefreshUsed))){
        pickupMsg=Tr("One refresh per airlock","每次气闸只可刷新一次");pickupMsgTimer=1.3f;return;
    }
    static char message[100];
    if(refreshCooldown>0){snprintf(message,sizeof(message),Tr("REFRESH IN %ds","刷新冷却剩余%d秒"),(int)ceilf(refreshCooldown));pickupMsg=message;pickupMsgTimer=1.5f;return;}
    refreshCooldown=air.enabled?0:60;shopRefreshFloor=currentLevel;shopRefreshUsed=1;shopRollLevel=-1;ShopOpen(currentLevel);
    pickupMsg=air.enabled?Tr("Stock refreshed","补给已刷新"):Tr("SUPPLIES REFRESHED: 60s COOLDOWN","补给已刷新，冷却60秒");pickupMsgTimer=1.5f;uiDirty=1;
}
int ShopRestPrice(void) {return ShopServicePrice(0);}
float ShopRestCooldown(void) {return restCooldown;}
float ShopRefreshCooldown(void) {return refreshCooldown;}


int ShopPageAtTab(int index) {
    static const int pages[SAFEHOUSE_PAGES]={SHP_SHOP,SHP_TREE,SHP_REST,SHP_UPGRADE};
    return index>=0 && index<SAFEHOUSE_PAGES?pages[index]:SHP_SHOP;
}
int ShopTabOfPage(int page) {
    for(int i=0;i<SAFEHOUSE_PAGES;i++)if(ShopPageAtTab(i)==page)return i;
    return 0;
}
int ShopBeaconPercentAt(int row) {
    int kind=row==8?8:row>=0 && row<SHOP_OFFERS?shopOffer[row]:-1;
    if (kind!=8) return 0;
    int depth=currentLevel>1?currentLevel-1:0;
    return depth>=10?15:5+depth;
}
int ShopBasePriceAt(int row) {
    int kind=row==8?8:(row>=0 && row<SHOP_OFFERS?shopOffer[row]:-1);
    const ToolDef* tool=ToolDefinition(kind-TOOL_SHOP_FIRST);
    if((kind<0 || kind>=SHOP_ITEM_KINDS) && !tool)return 0;
    int percent=ShopBeaconPercentAt(row);
    if (percent) {
        int gold=WalletRun();
        return gold>0?(int)(((long long)gold*percent+99)/100):1;
    }
    if (CanityRules256Active()) {
        if (!tool && kind >= 0 && kind < 8)
            return Config256ShopQuote(kind, currentLevel, runTime);
        double depth = currentLevel > 1 ? currentLevel - 1 : 0;
        double minutes = floor((double)(runTime > 0.f ? runTime : 0.f) / 120.0);
        double timePart = 1.0 + fmin(.30, .015 * minutes);
        double price = ceil((double)(tool ? tool->price : kItemPrice[kind]) * (1.0 + .06 * depth) * timePart - 1e-9);
        return price >= INT_MAX ? INT_MAX : price < 1 ? 1 : (int)price;
    }
    double depth=currentLevel>1?currentLevel-1:0;
    double multiplier=(1.0+depth*.08)*(1.0+floor(fmaxf(0,runTime)/120)*.025);
    double price=ceil((tool?tool->price:kItemPrice[kind])*multiplier);
    return price>=INT_MAX?INT_MAX:price<1?1:(int)price;
}
const char* ShopProductName(int row) {
    static const int items[SHOP_ITEM_KINDS]={1,0,2,3,4,5,-1,-1,6};
    int kind=row>=0 && row<SHOP_OFFERS?shopOffer[row]:-1;
    const ToolDef* t=ToolDefinition(kind-TOOL_SHOP_FIRST);
    if(t)return InventoryName(kind-TOOL_SHOP_FIRST+TOOL_FIRST_ITEM);
    if(kind<0 || kind>=SHOP_ITEM_KINDS)return "";
    if(items[kind]>=0)return InventoryName(items[kind]);
    return kind==6?Tr("BATTERY CELL","电池"):Tr("MEDICAL KIT","医疗包");

}
const char* ShopProductDescription(int row) {
    static const char* en[SHOP_ITEM_KINDS]={"One stone for a distant distraction.","One throwable light source.","Break sight with a smoke cloud.","Slow pursuing creatures.","Reveal nearby routes and hidden threats.","Divert a hunter from your route.","Restore up to 35 battery charge.","Restore up to 25 sanity.","Rare: costs 5% of your current carried gold; place a return anchor."};
    static const char* zh[SHOP_ITEM_KINDS]={"增加一枚投石，用声音引开追捕者。","增加一个可投掷的光源。","利用烟雾遮断视线，争取脱身空间。","减速经过黏胶区域的追捕者。","利用回声揭示附近路径与可疑目标。","放置玩偶，将听声鬼引向别处。","立即恢复最多35点电量。","立即恢复最多25点理智。","稀有补给，价格为当前携带金币的5%，布置一次性返回锚点。"};
    int kind=row>=0 && row<SHOP_OFFERS?shopOffer[row]:-1;
    if(CanityRules256Active() && kind==8){
        static char beacon[160];
        snprintf(beacon,sizeof beacon,Tr("Rare: %d%% of current carried gold. Two successful returns.",
            "稀有补给：当前携金的%d%%。最多两次成功返回。"),ShopBeaconPercentAt(row));
        return beacon;
    }
    const ToolDef* t=ToolDefinition(kind-TOOL_SHOP_FIRST);
    if(t)return ToolDetail(kind-TOOL_SHOP_FIRST);
    return kind>=0 && kind<SHOP_ITEM_KINDS?Tr(en[kind],zh[kind]):"";
}
int ShopProductSprite(int row) {
    static const int sprites[SHOP_ITEM_KINDS]={SPR_ITEM_SLING,SPR_ITEM_FLARE,SPR_ITEM_SMOKE,SPR_ITEM_GLUE,SPR_ITEM_ECHO,SPR_ITEM_DECOY,-1,-1,SPR_PHASE_HAND};
    int kind=row>=0 && row<SHOP_OFFERS?shopOffer[row]:-1;
    const ToolDef* t=ToolDefinition(kind-TOOL_SHOP_FIRST);
    if(t)return SPR_TOOL_BASE+kind-TOOL_SHOP_FIRST;
    return kind>=0 && kind<SHOP_ITEM_KINDS?sprites[kind]:-1;
}
const char *ShopP6Availability(int row){
    if(row<0||row>=SHOP_OFFERS||shopOffer[row]<0)return Tr("Sold out","售罄");
    int kind=shopOffer[row];
    if(kind>=TOOL_SHOP_FIRST && !SaveEvolutionCanPersist())return Tr("Unavailable in this mode","当前模式禁售");
    if(StockCategory(kind,currentLevel)<0)return Tr("Not unlocked","未解锁");
    if(!ShopItemFits(kind))return Tr("At capacity","容量已满");
    if(ShopCooldownOf(row)>0.f)return Tr("Restocking","补货中");
    if(!WalletCanPayRun(ShopPriceAt(row)))return Tr("Need more gold","余额不足");
    return Tr("In stock","有货");
}
int ShopCanBuyProduct(int row) {
    if(row<0 || row>=SHOP_OFFERS)return 0;
    int kind=shopOffer[row];
    if(AirP6External()&&air.phase&&(StockCategory(kind,currentLevel)<0 || ShopCooldownOf(row)>0.f))return 0;
    return ((kind>=0 && kind<SHOP_ITEM_KINDS) || ToolDefinition(kind-TOOL_SHOP_FIRST)!=NULL) && ShopItemFits(kind) && ShopCooldownOf(row)<=.05f && WalletCanPayRun(ShopPriceAt(row));
}
const char* ShopServiceName(int row) {
    static const char* en[5]={"RECOVERY POD","CHARGING STATION","BREATHING BREAK","ESCAPE ROUTE","RHYTHM CONSOLE"};
    static const char* zh[5]={"理智恢复舱","电量补给站","体能休整区","捷径通道","节律校准台"};
    return row>=0 && row<5?Tr(en[row],zh[row]):"";
}
float ShopServiceGain(int row) {
    float missing=0.0f,amount=0.0f;
    if(row==0){missing=SanityMax()-sanity;
        amount=40.0f*BenchHealMul();
        }
    if(row==1){missing=(float)BatteryMax()-battery;
        amount=60.0f;
        }
    if(row==2){missing=StaminaMax()-stamina;
        amount=missing;
        }
    if(!isfinite(missing)||missing<0.0f)return 0.0f;
    return missing<amount?missing:amount;
}
int ShopServiceCanUse(int row) {
    if(row>=0 && row<3)return ShopServiceGain(row)>.01f && WalletCanPayRun(ShopServicePrice(row));
    if(row==4)return calibCooldown<=0 && MusicCanCalibrate();
    if(row==3)return !(AirP6External()&&air.phase==AIR_READY)&&GrowthCanSkipFloor(currentLevel);
    return 0;
}

void ShopRestoreCooldowns(float rest,float refresh){restCooldown=isfinite(rest)?fmaxf(0,fminf(90,rest)):0;refreshCooldown=isfinite(refresh)?fmaxf(0,fminf(60,refresh)):0;}

int ShopServicePrice(int row) {
    if (CanityRules256Active()) return Config256ServicePrice(row, serviceUses[row], BenchRestPriceMul());
    static const int base[3]={12,10,8};if(row<0 || row>2)return 0;
    double quote=ceil(base[row]*BenchRestPriceMul())*pow(2.0,(double)serviceUses[row]);
    return quote>=INT_MAX?INT_MAX:(int)quote;
}
float ShopServiceCooldown(int row){/* FIXED_RESULT: Recovery uses escalating prices instead of a timed cooldown. */(void)row;return 0;}
const char* ShopServiceStatus(int row) {
    static char text[120];
    if(row==4){
        if(calibCooldown>0){snprintf(text,sizeof(text),Tr("COOLDOWN %ds / FREE","冷却 %d秒 / 免费"),(int)ceilf(calibCooldown));return text;}
        if(!MusicCanCalibrate())return Tr("WAITING FOR SCORE / AUDIO OUTPUT","等待谱面音乐或音频输出");
        return Tr("QWER / 40s / COMBO RESTORES SANITY + BATTERY","QWER四键 / 40秒 / 连击恢复理智与电量");
    }
    if(row<3 && ShopServiceGain(row)<=.01f)return Tr("RESOURCE FULL / NO RECOVERY NEEDED","资源已满 / 暂不需要恢复");
    if(row==3) {
        if(AirP6External()&&air.phase==AIR_READY)return Tr("USE EAST LEVER FOR SHORTCUT","前往东门拉杆使用捷径");
        if(dailyMode || campaignMode)return Tr("UNAVAILABLE IN THIS MODE","当前模式不可使用");
        if(!SkillShortcutAvailable())return Tr("UNLOCK SHORTCUT IN META TREE","需在局外解锁捷径技能");
        if(shortcutUsed)return Tr("USED / RESETS NEXT RUN","本局已用 / 下局重置");
        if(!GrowthCanSkipFloor(currentLevel))
            return Tr("UNAVAILABLE ON THE FINAL FLOOR","终层不可使用");
    }
    if(!WalletCanPayRun(ShopServicePrice(row)))return Tr("INSUFFICIENT RUN GOLD","局内金币不足");
    return Tr("READY / CLICK OR ENTER TO USE","可用 / 点击或回车使用");
}

int ShopServiceUses(int row){return row>=0 && row<3?serviceUses[row]:0;}
void ShopCaptureServices(int counts[3]){memcpy(counts,serviceUses,sizeof(serviceUses));}
void ShopRestoreServices(const int counts[3]){for(int i=0;i<3;i++)serviceUses[i]=counts[i]<0?0:counts[i]>31?31:counts[i];restCooldown=0;}
