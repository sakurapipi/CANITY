/*
 * Canity — 钱袋系统（v8，从 game.c 切出来的第一个独立区块）
 *
 * 只依赖三样：include/state.h 的全局状态、ActionIsDown() 按键查询、
 * SuspicionAdd() 可疑点表。这就是区块化的样本：
 * 一个功能 = 一个文件 + 只走公开接口。
 */
#include "common.h"
#include "entity.h"
#include "wallet.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "state.h"
#include "suspicion.h"
#include "audio.h"
#include "lang.h"

/* ===== v7 **钱袋系统** =====
   按住 K 弹滑条 → 松开丢出。
   金额越大，写进可疑点表的强度越高 → 怪物越容易被引过去。
   走过去按 E 可以捡回来（45 秒内）。
   关键：**可逆**。没被吃掉就能捡回，玩家才愿意赌。 */
typedef struct {
    float x, y;
    int   amount;
    float life;
    int   active;
    int   bountyGold; /* All Collector bags on a floor come from one encounter. */
} MoneyBag;
static MoneyBag moneyBags[MAX_MONEYBAG];
/* v7：清道夫的触发条件用的两个计数器 */
float floorTime  = 0.0f;   /* 本层已停留秒数 */
int   hideStreak = 0;      /* 连续躲了几次藏身点（搜箱会清零） */
static int moneyDropOpen = 0;     /* 滑条是否展开 */
static int moneyDropPct  = 25;    /* 10 ~ 100，每档 10 */
static int moneyDropPrev = 0;
static float moneyDropHeld;
void MoneyCancelDrop(void){moneyDropOpen=0;moneyDropHeld=0;moneyDropPrev=1;}

static int MoneySelectedDropAmount(void) {
    return (int)((long long)carryGold * moneyDropPct / 100);
}
MoneyDropPreview MoneyGetDropPreview(void) {
    if (!moneyDropOpen) return (MoneyDropPreview){0, 0};
    return (MoneyDropPreview){moneyDropPct, MoneySelectedDropAmount()};
}

/* 给渲染层用的只读接口 */
float MoneyBagX(int i)      { return (i >= 0 && i < MAX_MONEYBAG) ? moneyBags[i].x : 0.0f; }
float MoneyBagY(int i)      { return (i >= 0 && i < MAX_MONEYBAG) ? moneyBags[i].y : 0.0f; }
float MoneyBagLife(int i)   { return (i >= 0 && i < MAX_MONEYBAG) ? moneyBags[i].life : 0.0f; }
int   MoneyBagAmount(int i) { return (i >= 0 && i < MAX_MONEYBAG && moneyBags[i].active) ? moneyBags[i].amount : 0; }

/* 给拾荒者用：吃掉某个钱袋 / 在指定位置放一个 */
void MoneyBagTake(int idx) {
    if (idx < 0 || idx >= MAX_MONEYBAG) return;
    SuspicionClearSourceAt(moneyBags[idx].x,moneyBags[idx].y,SUSP_GOLD);
    moneyBags[idx].active = 0;
    moneyBags[idx].bountyGold = 0;
}
static void DropBag(float x,float y,int amount,int bountyGold) {
    if (amount <= 0) return;
    int slot = -1;
    for (int i = 0; i < MAX_MONEYBAG; i++) if (!moneyBags[i].active) { slot = i; break; }
    if (slot<0) {
        slot=0;
        long long joined=(long long)amount+moneyBags[slot].amount;
        long long marked=(long long)bountyGold+moneyBags[slot].bountyGold;
        amount=joined>INT_MAX?INT_MAX:(int)joined;
        bountyGold=marked>amount?amount:(int)marked;
        MoneyBagTake(slot);
    }
    moneyBags[slot].x = x; moneyBags[slot].y = y;
    moneyBags[slot].amount = amount;
    moneyBags[slot].bountyGold=bountyGold;
    moneyBags[slot].life = 45.0f;
    moneyBags[slot].active = 1;
    {   float st = (float)amount / 1000.0f * 5.0f;
        if (st > 100.0f) st = 100.0f;
        if (st < 5.0f) st = 5.0f;
        SuspicionAdd(x, y, st, 0.6f, 45.0f, SUSP_GOLD); }
}

void MoneyBagDropAt(float x,float y,int amount) { DropBag(x,y,amount,0); }
void MoneyBagDropBountyAt(float x,float y,int amount) { DropBag(x,y,amount,amount); }

void MoneyBagsCaptureBounty(int out[MAX_MONEYBAG]) {
    for(int i=0;i<MAX_MONEYBAG;i++)out[i]=moneyBags[i].active?moneyBags[i].bountyGold:0;
}
void MoneyBagsRestoreBounty(const int in[MAX_MONEYBAG]) {
    for(int i=0;i<MAX_MONEYBAG;i++) {
        int value=in[i];
        moneyBags[i].bountyGold=moneyBags[i].active && value>=0 && value<=moneyBags[i].amount?value:0;
    }
}

void MoneyBagsResetForNewFloor(void) {

    memset(moneyBags,0,sizeof moneyBags);
    moneyDropOpen = 0;moneyDropHeld=0;moneyDropPrev=0;
}

/* ===== v2.4.91 **脚下有没有钱袋** =====
   给 HUD 用：返回玩家附近（1.6 格内）最近那个钱袋的金额，
   没有就返回 0。UI 靠这个决定要不要显示「按 E 拾取」。 */
static int NearestReachableBag(void) {
    int best=-1;
    float bestD=1.5f*1.5f;
    for (int i = 0; i < MAX_MONEYBAG; i++) {
        if (!moneyBags[i].active) continue;
        float dx = posX - moneyBags[i].x;
        float dy = posY - moneyBags[i].y;
        float d2 = dx * dx + dy * dy;
        if (d2<bestD && HasLOS(posX,posY,moneyBags[i].x,moneyBags[i].y)) {bestD=d2;best=i;}
    }
    return best;
}
int MoneyBagNearestToPlayer(void) {
    int index=NearestReachableBag();
    return index<0?0:moneyBags[index].amount;
}

void MoneyTick(float dt) {
    {
        int kNow = (currentState == STATE_PLAYING) ? ActionIsDown(ACT_DROP_GOLD) : 0;
        if (currentState == STATE_PLAYING) {
            if (kNow && !moneyDropPrev && carryGold >= 100) {
                moneyDropOpen = 1;moneyDropHeld=0;
            }
            if (moneyDropOpen) {
                if(kNow)moneyDropHeld=fminf(.4f,moneyDropHeld+fmaxf(0,dt));
                /* ← → 调整比例（不用 A/D，那两个是走路） */
                if (keyPressed[VK_LEFT]) {
                    keyPressed[VK_LEFT] = 0;
                    moneyDropPct -= 10; if (moneyDropPct < 10) moneyDropPct = 100;
                }
                if (keyPressed[VK_RIGHT]) {
                    keyPressed[VK_RIGHT] = 0;
                    moneyDropPct += 10; if (moneyDropPct > 100) moneyDropPct = 10;
                }
                if (!kNow) {
                    /* 松手 → 真的丢 */
                    int amt = moneyDropHeld>=.349f ? MoneySelectedDropAmount():0;
                    if (amt < 1) amt = 0;
                    if (amt > 0) {
                        int slot = -1;
                        for (int mi = 0; mi < MAX_MONEYBAG; mi++)
                            if (!moneyBags[mi].active) { slot = mi; break; }
                        if(slot<0){pickupMsg=Tr("RECOVER A BAG FIRST","请先回收钱袋");pickupMsgTimer=1.5f;}
                        if (slot >= 0) {
                            float bx = posX + dirX * 1.5f;
                            float by = posY + dirY * 1.5f;
                            if (Blocked(bx,by) || !HasLOS(posX,posY,bx,by)) {bx=posX;by=posY;}
                            moneyBags[slot].x = bx;
                            moneyBags[slot].y = by;
                            moneyBags[slot].amount = amt;
                            moneyBags[slot].bountyGold=0;
                            moneyBags[slot].life = 45.0f;
                            moneyBags[slot].active = 1;
                            {  WalletSpendRun(amt); }
                            if (carryGold < 0) carryGold = 0;
                            /* 吸引强度 = 金额 / 1000 × 5，封顶 100
                               丢 2000 → 10；丢 20000 → 100（比玩偶的 75 还高） */
                            {
                                float st = (float)amt / 1000.0f * 5.0f;
                                if (st > 100.0f) st = 100.0f;
                                if (st < 5.0f)   st = 5.0f;
                                SuspicionAdd(bx, by, st, 0.6f, 45.0f, SUSP_GOLD);
                            }
                            PlaySfx(SFX_PICKUP, 0.55f);
                        }
                    }
                    moneyDropOpen = 0;
                }
            }
        } else {
            moneyDropOpen = 0;
        }
        moneyDropPrev = kNow;
    }

    for (int mi = 0; mi < MAX_MONEYBAG; mi++) {
        if (!moneyBags[mi].active) continue;
        moneyBags[mi].life -= dt;
        if (moneyBags[mi].life<=0)MoneyBagTake(mi);
    }
    int vk=g_bindings[ACT_INTERACT];
    if(vk>0 && vk<256 && keyPressed[vk]) {
        int index=NearestReachableBag();
        if(index>=0) {
            keyPressed[vk]=0;
            int amount=moneyBags[index].amount;
            int before=WalletRun();
            WalletAddRun(amount);
            int credited=WalletRun()-before;
            int recovered=credited<moneyBags[index].bountyGold?credited:moneyBags[index].bountyGold;
            if(recovered>0)CollectorRecordBountyPickup();
            if(credited>=amount)MoneyBagTake(index);
            else {
                moneyBags[index].amount-=credited;
                moneyBags[index].bountyGold-=recovered;
            }
            if(credited>0) {
                PlaySfx(SFX_POWER,.7f);
                pickupMsg=Tr("BAG RECOVERED","钱袋已收回");
                pickupMsgTimer=1.2f;
            }
        }
    }

}

void MoneyBagsSave(float* positions,int* amounts){
    for(int i=0;i<MAX_MONEYBAG;i++){
        positions[i*3]=moneyBags[i].x;positions[i*3+1]=moneyBags[i].y;positions[i*3+2]=moneyBags[i].life;
        amounts[i]=moneyBags[i].active?moneyBags[i].amount:0;
    }
}
void MoneyBagsLoad(const float* positions,const int* amounts){
    MoneyBagsResetForNewFloor();moneyDropPrev=0;
    for(int i=0;i<MAX_MONEYBAG;i++){
        float x=positions[i*3],y=positions[i*3+1],life=positions[i*3+2];
        if(amounts[i]<=0 || !isfinite(life) || life<=0)continue;
        if(!isfinite(x) || !isfinite(y) || x<1 || y<1 || x>=MAP_WIDTH-1 || y>=MAP_HEIGHT-1 || Blocked(x,y)){x=posX;y=posY;}
        moneyBags[i]=(MoneyBag){x,y,amounts[i],fminf(life,45),1,0};
        SuspicionAdd(x,y,fmaxf(5,fminf(100,amounts[i]/200.0f)),.6f,moneyBags[i].life,SUSP_GOLD);
    }
}

int MoneyBagCanDrop(int amount){if(amount<=0)return 0;for(int i=0;i<MAX_MONEYBAG;i++)if(!moneyBags[i].active)return 1;return amount<=INT_MAX-moneyBags[0].amount;}
int MoneyBagTryDropAt(float x,float y,int amount){if(!MoneyBagCanDrop(amount) || !isfinite(x) || !isfinite(y) || x<1 || y<1 || x>=MAP_WIDTH-1 || y>=MAP_HEIGHT-1 || Blocked(x,y))return 0;MoneyBagDropAt(x,y,amount);return 1;}

#ifdef _WIN32
#include "network/net_room_image.h"
/* Mutable room-owned simulation state; do not include OS handles or profiles. */
void RoomFields_money(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(floorTime); FIELD(hideStreak); FIELD(moneyBags); FIELD(moneyDropHeld);
    FIELD(moneyDropOpen); FIELD(moneyDropPct); FIELD(moneyDropPrev);
#undef FIELD
}
#endif
