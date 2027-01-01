/* Input-owned coop interactions. Never trust an item, target, cost or quantity from a client. */
#include "coop/coop_closure.h"
#include "coop/coop_session.h"
#include "world_api.h"
#include "airlock.h"
#include "spatial_anchor.h"
#include "entity.h"
#include "environment_256.h"
#include "station_geometry_p6.h"
#include "loop_private.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
enum { NONE, BOX, RELAY, MASTER, GOODS, REFRESH, BENCH, BAG };
typedef struct {int kind,id; float d;} Target;
static void nearTarget(Target*t,const CoopPlayerState*p,int k,int id,float x,float y){
    float dx=x-p->posX,dy=y-p->posY,d=hypotf(dx,dy);
    if(d>=t->d||d>1.6f||(d>.18f&&dx*p->dirX+dy*p->dirY<d*.52f)||!HasLOS(p->posX,p->posY,x,y))return;
    *t=(Target){k,id,d};
}
/* Only physical inventory leaves the body. Merge into the closest bag in the same
 * region only when capacity is exhausted; never let a full pool destroy items. */
void CoopDropDeadPlayersItems(void){
    CoopWorldState*w=CoopWorld();
    for(int pid=0;pid<COOP_MAX_PLAYERS;pid++){
        CoopPlayerState*p=&w->players[pid];if(!p->active||p->life!=COOP_LIFE_DEAD)continue;
        int has=0;for(int k=0;k<ITEM_SLOT_COUNT;k++)if(p->items[k]>0)has=1;
        if(!has)continue;
        float x=p->region==COOP_REGION_MAZE?p->posX:p->airX,y=p->region==COOP_REGION_MAZE?p->posY:p->airY,best=1e30f;
        int slot=-1;for(int i=0;i<COOP_BAG_SLOTS;i++){CoopDroppedBag*b=&w->bags[i];if(!b->active){slot=i;break;}
            if(b->region!=(int)p->region)continue;
            float d=(x-b->x)*(x-b->x)+(y-b->y)*(y-b->y);if(d<best){best=d;slot=i;}
        }
        if(slot<0){ /* Full and no bag in this region: coalesce two in another region first. */
            for(int i=0;i<COOP_BAG_SLOTS && slot<0;i++)for(int j=i+1;j<COOP_BAG_SLOTS;j++){
                if(w->bags[i].region!=w->bags[j].region)continue;
                for(int k=0;k<ITEM_SLOT_COUNT;k++)w->bags[i].items[k]+=w->bags[j].items[k];
                w->bags[i].stolenGold+=w->bags[j].stolenGold; w->bags[j]=(CoopDroppedBag){0};slot=j;break;
            }
        }
        if(slot<0)continue;
        CoopDroppedBag*b=&w->bags[slot];
        if(!b->active){b->active=1;b->region=p->region;b->x=x;b->y=y;}
        for(int k=0;k<ITEM_SLOT_COUNT;k++){b->items[k]+=p->items[k];p->items[k]=0;}
    }
}
int CoopDropStolenAt(float x,float y,int amount){
    CoopWorldState*w=CoopWorld();if(amount<=0)return 0;
    for(int i=0;i<COOP_BAG_SLOTS;i++){
        CoopDroppedBag*b=&w->bags[i];if(b->active)continue;
        *b=(CoopDroppedBag){.active=1,.region=COOP_REGION_MAZE,.x=x,.y=y,.stolenGold=amount};return 1;
    }
    return 0; /* Do not consume the thief's bounty if no recoverable physical slot exists. */
}
static const EnvWorldObject *cartFor(int slot,int*out);
static Target findTarget(int pid){
    Target t={NONE,-1,100.f}; CoopWorldState*w=CoopWorld();
    if((unsigned)pid>=COOP_MAX_PLAYERS)return t;
    CoopPlayerState*p=&w->players[pid];
    if(!p->active||p->seat!=COOP_SEAT_CONNECTED||p->life!=COOP_LIFE_ALIVE||p->hiddenIn>=0||p->cabinBoothSlot>=0||p->menuOpen)return t;
    for(int i=0;i<COOP_BAG_SLOTS;i++){
        CoopDroppedBag*b=&w->bags[i];if(!b->active||b->region!=(int)p->region)continue;
        if(p->region==COOP_REGION_MAZE)nearTarget(&t,p,BAG,i,b->x,b->y);
        else {float dx=b->x-p->airX,dy=b->y-p->airY,d=hypotf(dx,dy);
            if(d<1.25f&&d<t.d&&(d<.20f||p->dirX*dx+p->dirY*dy>d*.5f))t=(Target){BAG,i,d};
        }
    }
    if(t.kind==BAG)return t;
    if(p->region==COOP_REGION_AIRLOCK_EAST){
        if(!w->doorSealed||fabsf(p->dirY)<.32f)return t;
        float d=((p->dirY>0?ST_S_FACE:ST_N_FACE)-p->airY)/p->dirY;
        if(d<=0||d>1.5f)return t;
        float x=p->airX+d*p->dirX;
        if(p->dirY>0){int i=StationTrayHit(x);if(i>=0)t=(Target){GOODS,i,d};}
        else{int i=StationFaceHit(x);if(i==ST_TUNE||i==ST_BENCH)t=(Target){i==ST_TUNE?REFRESH:BENCH,i,d};}
        return t;
    }
    if(p->region!=COOP_REGION_MAZE)return t;
    if(!w->sharedBreakerOpen){
        for(int i=0;i<grid257.count&&i<4;i++)if(!(w->relayMask&(1u<<i)))nearTarget(&t,p,RELAY,i,grid257.panel[i].x,grid257.panel[i].y);
        if(breaker.active)nearTarget(&t,p,MASTER,0,breaker.x,breaker.y);
    }
    for(int i=0;i<containerCount&&i<MAX_CONTAINERS;i++){
        Container*c=&containers[i];const SpatialAnchor*a=SpatialAnchorFind(ANCHOR_CONTAINER,i);
        if(!c->active||c->searched||c->mimicHost||c->mimicShell||c->content<0||c->content>10||w->crateClaims[i].contentsTaken)continue;
        int rail=-1;const EnvWorldObject*o=cartFor(i,&rail);
        if(o){nearTarget(&t,p,BOX,i,o->x,o->y);continue;} /* movable mount, not the cached original crate anchor */
        if(a&&!SpatialAnchorCanInteract(p->posX,p->posY,a))continue;
        nearTarget(&t,p,BOX,i,c->x,c->y);
    }
    return t;
}
static const EnvWorldObject *cartFor(int slot,int*out){
    int k=0;
    for(int i=0;i<Env256WorldObjectCount();i++){
        const EnvWorldObject*o=Env256WorldObjectAt(i);
        if(!o||!o->active||o->kind!=ENV_OBJ_MINE_CART)continue;
        if(o->cart.mode&&o->cart.cargoSlot==slot){*out=k;return o;}
        ++k;
    }
    return NULL;
}
static int offer(const CoopWorldState*w,int p,int i){return (int)((w->players[p].shopStockSeed%6u+i)%6u);}
static int price(int item){static const int gold[]={18,12,34,32,38,45}; return gold[item];}
static int aligned(const CoopWorldState*w,int i){
    unsigned ticks=w->tickCount-w->lockBeginTick[i];
    return ticks>=18 && ((ticks+(unsigned)containers[i].lockCode)%120u)<40u;
}
static void loot(CoopWorldState*w,CoopPlayerState*p,int i){
    int c=containers[i].content;
    if(c==1){if(!grid257.count&&w->sharedFusesHeld<w->sharedFusesNeeded)++w->sharedFusesHeld; fusesHeld=w->sharedFusesHeld;}
    else if(c==2)p->battery=fminf(p->batteryMax,p->battery+BATTERY_PICKUP);
    else if(c==3)p->sanity=fminf(p->sanityMax,p->sanity+25);
    else if(c>=4&&c<=9)++p->items[c<6?(int)((w->seed+i*73u+w->floor*41u)%6u):c-4];
}
int CoopTryWorldInteract(int pid,int pressed){
    Target t=findTarget(pid);if(!t.kind)return 0;if(!pressed)return 1;
    CoopWorldState*w=CoopWorld(); CoopPlayerState*p=&w->players[pid];int i=t.id;
    if(t.kind==BAG){
        CoopDroppedBag*b=&w->bags[i];
        for(int k=0;k<ITEM_SLOT_COUNT;k++){p->items[k]+=b->items[k];b->items[k]=0;}
        p->carryGold+=b->stolenGold;b->stolenGold=0;b->active=0;p->participatedFloor=1;
    }else if(t.kind==BENCH){
        int r=w->gearRank[pid];if(r<6&&p->carryGold>=90&&CoopTxCommit(w->floor,COOP_TX_SHOP_BUY,200,r,w->tickCount,pid,90)){
            ++w->gearRank[pid];p->batteryMax+=5;p->battery=fminf(p->batteryMax,p->battery+5);p->carryGold-=90;
        }
    }else if(t.kind==REFRESH)CoopStationShopRefresh(pid,15);
    else if(t.kind==GOODS){int id=offer(w,pid,i);if(!(w->stockSold[pid]&(1u<<i))&&CoopStationShopBuy(pid,id,price(id)))w->stockSold[pid]|=1u<<i;}
    else if(t.kind==RELAY){
        if((CircuitIndependent()||i==w->sharedFusesHeld)&&CoopTryBreakerRelay(pid,i)){
            grid257.done=w->sharedFusesHeld;if(CircuitIndependent())grid257.panel[3].recess|=1<<i;
        }
    }else if(t.kind==MASTER)CoopTryBreakerRelay(pid,-1);
    else{
        Container*c=&containers[i];CoopCrateClaim*claim=&w->crateClaims[i];
        int k=-1;const EnvWorldObject*o=cartFor(i,&k);
        if(o){
            if((unsigned)k>=COOP_CART_SLOTS||o->cart.variant!=1||!Cart260PoseValid(&o->cart,o->x,o->y,o->dirX,o->dirY))return 1;
            CoopCartSlotState*cs=&w->cartSlots[k];cs->onRail=1;
            cs->dockedAtStation=o->cart.mode==CART260_PARKED&&(o->cart.wheel<.015f||o->cart.wheel>o->cart.length-.015f);
            cs->cargoLoaded=!cs->cargoClaimed&&!c->searched;if(!cs->dockedAtStation||!cs->cargoLoaded)return 1;
        }
        if(claim->claimedByPid<0){claim->claimedByPid=pid;claim->priorityTimer=COOP_LOOT_PRIORITY_S;w->lockBeginTick[i]=w->tickCount;return 1;}
        if(claim->claimedByPid!=pid&&claim->priorityTimer>0)return 1;
        if(c->locked&&!(w->unlockedMask&(1u<<i))){if(aligned(w,i))w->unlockedMask|=1u<<i;return 1;}
        if(o){if(!CoopTryCartCargoSlot(pid,k,NULL))return 1;claim->contentsTaken=1;}
        else if(SpatialCabinetTiers(c)){
            int upperOnly=c->lockCode==CABINET_UPPER_ONLY,sub=w->drawers[i].upperTaken?1:0;
            if(!CoopTryLayeredDrawer(pid,i,sub,1))return 1;
            if(!sub&&!upperOnly){c->lockCode=CABINET_TOP_SEARCHED;return 1;}
            claim->contentsTaken=1;
        }else{
            if(!CoopCrateTryClaim(pid,i,NULL))return 1;
            CoopEconomyAddSharedGold(8+(w->floor>10?20:w->floor*2)+(int)(GoldSearchAt(w->floor)*(c->content==10?2:1)+.5f));
        }
        c->searched=1;loot(w,p,i);
    }
    return 1;
}
int CoopInteractPrompt(int pid,int english,char*out,int cap){
    if(!out||cap<=0)return 0;
    Target t=findTarget(pid); CoopWorldState*w=CoopWorld(); int i=t.id;
    if(!t.kind){out[0]=0;return 0;}
    const char *en="E: Search",*zh="E: 搜索";
    if(t.kind==BAG){en="E: Recover dropped gear";zh="E: 拾取遗落装备";}
    else if(t.kind==BENCH){en="E: Battery upgrade 90G";zh="E: 电池改造 90G";}
    else if(t.kind==REFRESH){en="E: Refresh own stock 15G";zh="E: 刷新个人库存 15G";}
    else if(t.kind==GOODS){int id=offer(w,pid,i);static const char*n[][2]={{"Flare","信号棒"},{"Stone","石块"},{"Smoke","烟雾弹"},{"Glue","黏胶"},{"Echo","回声弹"},{"Decoy","诱饵"}};
        if(w->stockSold[pid]&(1u<<i)){en="Sold out";zh="已售罄";}else{snprintf(out,(size_t)cap,"E: %s  %dG",n[id][english?0:1],price(id));return 1;}}
    else if(t.kind==RELAY){en="E: Connect relay";zh="E: 接通分路";}
    else if(t.kind==MASTER){en="E: Main breaker";zh="E: 总闸";}
    else if(t.kind==BOX){CoopCrateClaim*c=&w->crateClaims[i];
        if(c->claimedByPid>=0&&c->claimedByPid!=pid&&c->priorityTimer>0){en="Reserved for teammate";zh="队友优先领取";}
        else if(c->claimedByPid<0){en="E: Inspect";zh="E: 检查";}
        else if(containers[i].locked&&!(w->unlockedMask&(1u<<i))){if(aligned(w,i)){en="E: Release latch NOW";zh="E: 现在打开锁扣";}else{en="Aligning latch...";zh="锁扣正在对齐";}}
        else{en="E: Collect";zh="E: 领取";}}
    snprintf(out,(size_t)cap,"%s",english?en:zh);return 1;
}
