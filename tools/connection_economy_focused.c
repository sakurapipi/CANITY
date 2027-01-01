#include "coop/coop_session.h"
#include "coop/coop_sim.h"
#include "coop/coop_closure.h"
#include "coop/coop_pressure.h"
#include "network/net_online_ledger.h"
#include "network/net_tx_recovery.h"
#include "spatial_anchor.h"
#include "network/net_lan.h"
#include "entity.h"
#include "loop_api.h"
#include "environment_256.h"
#include "world_api.h"
#include "airlock.h"
#include "station_geometry_p6.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static int fail,run;
#define CK(x) do{++run;int ok=!!(x);printf("%s: %s\n",ok?"PASS":"FAIL",#x);if(!ok)++fail;}while(0)
static CoopInputFrame inputs[4];
static void interact(int pid){
    CoopWorldState*w=CoopWorld();inputs[pid].buttons=0;CoopSimStep(inputs,COOP_TICK_DT);
    inputs[pid].buttons=COOP_BTN_INTERACT|COOP_BTN_SEAL_LONG;CoopSimStep(inputs,COOP_TICK_DT);inputs[pid].buttons=0;
    (void)w;
}
static void ledger(const char*dir){
    OnlineServerLedger L; OnlineLedgerInit(&L,dir); NetRecoveryInit(dir);
    OnlineAccountRecord *a=NULL,*b=NULL;
    CK(OnlineLedgerAuthOrCreate(&L,0,0,"one",1,&a)&&OnlineLedgerAuthOrCreate(&L,0,0,"two",1,&b));
    if(!a||!b)return;
    CK(a->bankGold==1500&&b->bankGold==1500);
    uint32_t aid=a->accountId,bid=b->accountId, ids[4]={aid,bid,0,0};
    uint32_t m=OnlineLedgerNextMatchId(&L); CK(m>5000); int cost[4]={650,1501,0,0};
    CK(!OnlineLedgerStartParty(&L,m,ids,cost)&&a->bankGold==1500&&b->bankGold==1500);
    cost[1]=350; CK(NetRecoveryAppendDebit(m,1,aid,650)&&NetRecoveryAppendDebit(m,1,bid,350));
    CK(OnlineLedgerStartParty(&L,m,ids,cost)&&a->bankGold==850&&b->bankGold==1150);
    CK(OnlineLedgerStartParty(&L,m,ids,cost)&&a->bankGold==850&&b->bankGold==1150);
    int32_t after=0;
    CK(NetRecoveryAppendSettlement(m,2,aid,720));
    CK(OnlineLedgerCommitTx(&L,m,2,COOP_TX_SETTLEMENT,aid,55,720,&after)&&after==1570);
    CK(OnlineLedgerCommitTx(&L,m,3,COOP_TX_SETTLEMENT,aid,56,720,&after)&&after==1570);
    CK(!OnlineLedgerCommitTx(&L,m,3,COOP_TX_REFUND,aid,99,650,&after));
    NetRecoveryAppendCheckpoint(m,2,123,0,1);
    CK(NetRecoveryAppendDebit(m+1,1,bid,350)); /* batch never committed */
    OnlineLedgerInit(&L,dir); NetRecoveryInit(dir); NetRecoveryReport rep;
    NetRecoveryReplayOnBoot(&L,&rep);
    CK(rep.refundedAccounts==1 && rep.replayedCount==0 && OnlineLedgerFindById(&L,bid)->bankGold==1500);
    NetRecoveryReplayOnBoot(&L,&rep);
    CK(rep.refundedAccounts==0 && OnlineLedgerFindById(&L,aid)->bankGold==1570);
    uint32_t next=OnlineLedgerNextMatchId(&L); CK(next>m); OnlineLedgerInit(&L,dir);CK(OnlineLedgerNextMatchId(&L)>next);
    snprintf(L.dataDir,sizeof L.dataDir,"%s/no-such-dir",dir);int orig=OnlineLedgerFindById(&L,bid)->bankGold;
    CK(!OnlineLedgerCommitTx(&L,next+10,1,COOP_TX_MATCH_START,bid,1,-10,&after)&&OnlineLedgerFindById(&L,bid)->bankGold==orig);
}
static void namespace_checks(void){
    const char mark[]="offline-only slot sentinel";
    FILE*f=fopen("canity.sav","wb");CK(f!=NULL);if(!f)return;fwrite(mark,1,sizeof mark,f);fclose(f);
    CoopLanProfile lp;CoopLanSaveLoadProfile(&lp);CK(lp.bankGold==1500);lp.bankGold=4321;CK(CoopLanSaveWriteProfile(&lp));
    OnlineClientIdentity id;OnlineIdentityLoad(&id);id.preferredRole=3;CK(OnlineIdentitySave(&id));
    CoopLanSaveLoadProfile(&lp);CK(lp.bankGold==4321);
    char probe[sizeof mark]={0};f=fopen("canity.sav","rb");CK(f!=NULL);if(!f)return;
    CK(fread(probe,1,sizeof probe,f)==sizeof mark&&!memcmp(mark,probe,sizeof mark)&&fgetc(f)==EOF);fclose(f);
}
static void settlement_checks(void){
    static const int returns[4]={250,200,150,93};
    for(int t=0;t<4;t++)CK(CoopComputeSettlementPayout(COOP_MODE_NORMAL,t,1,1000,625,0)==returns[t]);
    CK(CoopComputeSettlementPayout(COOP_MODE_NORMAL,COOP_TIER_4,8,1000,625,1)==625);
    CK(CoopComputeSettlementPayout(COOP_MODE_NORMAL,COOP_TIER_1,1,1500,1600,1)==1620);
    CK(CoopComputeSettlementPayout(COOP_MODE_NORMAL,COOP_TIER_4,1,1500,1600,1)==1680);
    CK(CoopComputeSettlementPayout(COOP_MODE_ENDLESS,COOP_TIER_4,90,1500,1600,1)==1800);
    CK(CoopComputeSettlementPayout(COOP_MODE_NORMAL,COOP_TIER_1,2,0,100,1)==104);
}
static void life_money(void){
    CK(CoopSimStartMatch(COOP_MODE_NORMAL,COOP_TIER_2,4,893));
    CoopWorldState*w=CoopWorld();CoopPlayerState*a=&w->players[0],*b=&w->players[1],*c=&w->players[2];
    memset(inputs,0,sizeof inputs);a->carryGold=500;b->carryGold=150;c->carryGold=10;
    memset(a->items,0,sizeof a->items);a->items[0]=3;a->items[4]=2;int startB=b->items[0];
    CoopApplyPlayerDamage(0,1000,0);CoopSimStep(inputs,COOP_TICK_DT);
    CK(a->life==COOP_LIFE_DEAD&&w->bags[0].active&&a->carryGold==500&&a->items[0]==0&&w->bags[0].items[4]==2);
    b->posX=w->bags[0].x;b->posY=w->bags[0].y;
    interact(1);CK(!w->bags[0].active&&b->items[0]==startB+3&&b->carryGold==150&&a->carryGold==500);
    CoopEconomyGrantFloorClear(1,80,12);CK(a->pendingFloorGold==80&&a->carryGold==500);
    CK(!CoopRecallStartOrContribute(0,0,120));
    a->region=b->region=c->region=COOP_REGION_AIRLOCK_EAST;w->doorSealed=1;
    /* Set up an already confirmed first payer to exercise the final ledger boundary on either UI version. */
    memset(&w->recall,0,sizeof w->recall);w->recall.active=1;w->recall.targetPid=0;
    w->recall.totalCost=120;w->recall.timer=20;w->recall.pledge[1]=w->recall.frozen[1]=80;
    w->recall.pledge[2]=w->recall.frozen[2]=40;w->recall.confirmMask=1u<<1;
    int oldB=b->carryGold,oldC=c->carryGold;b->carryGold-=80;c->carryGold-=40;
    w->txCount=COOP_MAX_TX_LOG-2*COOP_MAX_PLAYERS-1;
    CK(!CoopRecallConfirm(2)&&!w->recall.active&&a->life==COOP_LIFE_DEAD&&a->recallCount==0);
    CK(b->carryGold==oldB&&c->carryGold==oldC&&w->txCount==COOP_MAX_TX_LOG-2*COOP_MAX_PLAYERS-1);
    w->txCount=0;memset(&w->recall,0,sizeof w->recall);w->recall.active=1;w->recall.targetPid=0;
    w->recall.totalCost=120;w->recall.timer=20;w->recall.pledge[1]=w->recall.frozen[1]=80;
    w->recall.pledge[2]=w->recall.frozen[2]=40;w->recall.confirmMask=1u<<1;b->carryGold-=80;c->carryGold-=40;
    CK(CoopRecallConfirm(2)&&a->life==COOP_LIFE_ALIVE&&a->recallCount==1&&w->txCount==2);
    CK(a->carryGold==580&&a->pendingFloorGold==0&&b->carryGold==oldB-80&&c->carryGold==oldC-40&&a->items[0]==0);
    CK(!CoopRecallConfirm(2)&&a->carryGold==580);
    b->seat=COOP_SEAT_DISCONNECTED;b->disconnectTimer=60;b->idleTimer=120;int keep=b->carryGold;
    CoopEconomyAddSharedGold(40);CK(b->carryGold>keep);keep=b->carryGold;
    b->disconnectTimer=0;CoopEconomyAddSharedGold(40);CK(b->carryGold==keep);
    c->idleTimer=120.01f;keep=c->carryGold;CoopEconomyAddSharedGold(40);CK(c->carryGold==keep);
}
static void faceBox(int pid,int i){
    CoopPlayerState*p=&CoopWorld()->players[pid];Container*c=&containers[i];const SpatialAnchor*a=SpatialAnchorFind(ANCHOR_CONTAINER,i);
    p->posX=c->x-.4f;p->posY=c->y;
    if(a&&a->recess){p->posX=a->approachX;p->posY=a->approachY;}
    float dx=c->x-p->posX,dy=c->y-p->posY,len=hypotf(dx,dy);
    p->dirX=len>.001f?dx/len:1;p->dirY=len>.001f?dy/len:0;
}
static void test_world_objects(void){
    CK(CoopSimStartMatch(COOP_MODE_NORMAL,COOP_TIER_2,4,893));
    CoopWorldState*w=CoopWorld();int cabinet=0,relays=0,deep=0,cart=0;
    static const int fs[]={1,2,3,4,5,6,7,8,40,1,2,3,4,5,6,7,40};
    for(unsigned j=0;j<sizeof fs/sizeof fs[0];j++){
        unsigned seed=715186+j*373u;
        w->roster.mode=fs[j]==40?COOP_MODE_ENDLESS:COOP_MODE_NORMAL;
        if(!CoopSimSetupFloor(fs[j],seed)){printf("seed rejected floor=%d seed=%u\n",fs[j],seed);continue;}
        if(fs[j]==40 && !grid257.count){int n=0;for(int i=0;i<containerCount;i++)if(containers[i].active&&containers[i].content==1)++n;
            ++deep;CK(n>=6&&w->sharedFusesNeeded==6);}
        if(!relays&&grid257.count>1){
            CoopPlayerState*p=&w->players[0];float x=grid257.panel[0].x,y=grid257.panel[0].y;
            p->posX=x-.05f;p->posY=y;p->dirX=1;p->dirY=0;interact(0);
            CK(w->relayMask&1);int prev=w->sharedFusesHeld;
            interact(0);CK(w->sharedFusesHeld==prev);
            for(int i=1;i<grid257.count;i++){p->posX=grid257.panel[i].x-.05f;p->posY=grid257.panel[i].y;interact(0);}
            CK(w->sharedFusesHeld==grid257.count);
            p->posX=breaker.x-.05f;p->posY=breaker.y;interact(0);CK(w->sharedBreakerOpen);
            relays=1;printf("generated relay floor=%d seed=%u\n",fs[j],seed);
        }
        if(!cabinet)for(int i=0;i<containerCount;i++)if(containers[i].active&&containers[i].lockCode==CABINET_TOP_UNSEARCHED&&!containers[i].locked){
            faceBox(0,i);interact(0);if(w->crateClaims[i].claimedByPid!=0)continue;
            int pool=w->sharedGoldPoolTotal;interact(0);CK(w->drawers[i].upperTaken&&!w->drawers[i].lowerTaken&&w->sharedGoldPoolTotal>pool);
            inputs[0].buttons=COOP_BTN_INTERACT;CoopSimStep(inputs,COOP_TICK_DT);inputs[0].buttons=0;CK(!w->drawers[i].lowerTaken);
            faceBox(1,i);interact(1);CK(!w->drawers[i].lowerTaken);
            CoopCrateTickClaims(8.01f);interact(1);CK(w->drawers[i].lowerTaken&&containers[i].searched);
            pool=w->sharedGoldPoolTotal;interact(1);CK(w->sharedGoldPoolTotal==pool);
            cabinet=1;printf("generated cabinet floor=%d seed=%u slot=%d\n",fs[j],seed,i);break;
        }
        if(!cart)for(int i=0;i<Env256WorldObjectCount();i++){
            const EnvWorldObject*o=Env256WorldObjectAt(i);if(!o||!o->active||o->kind!=ENV_OBJ_MINE_CART||!o->cart.mode||o->cart.variant!=1)continue;
            int slot=o->cart.cargoSlot;if(slot<0||slot>=containerCount)continue;
            printf("real freight candidate floor=%d seed=%u cargo=%d mode=%d wheel=%f\n",fs[j],seed,slot,o->cart.mode,o->cart.wheel);
            if(o->cart.mode!=CART260_PARKED||!(o->cart.wheel<.015f||o->cart.wheel>o->cart.length-.015f))continue;
            faceBox(0,slot);interact(0);if(w->crateClaims[slot].claimedByPid!=0)continue;
            for(int q=0;q<100 && !containers[slot].searched;q++)interact(0);
            CK(containers[slot].searched);int hits=0;for(int q=0;q<COOP_CART_SLOTS;q++)hits+=w->cartSlots[q].cargoClaimed;
            CK(hits==1);cart=1;break;
        }
    }
    CK(cabinet&&relays&&deep);printf("actual_generated_cart_verified=%d\n",cart);
}
static void controlled_cart(void){
    CK(CoopSimStartMatch(COOP_MODE_NORMAL,COOP_TIER_2,4,893));
    CoopWorldState*w=CoopWorld();CoopPlayerState*p=&w->players[0];int slot=-1;
    for(int i=0;i<containerCount;i++)if(containers[i].active&&!containers[i].locked&&!containers[i].mimicHost&&!containers[i].mimicShell){slot=i;break;}
    CK(slot>=0);if(slot<0)return;
    float x=p->posX,y=p->posY,dx=x+3<34.5f?1:-1;
    trainingMode=1;int i=EnvP1PracticeFixture(ENV_OBJ_MINE_CART,x,y,dx,0);trainingMode=0;CK(i>=0);if(i<0)return;
    EnvWorldObject*o=EnvP1WorldObjectMutable(i);o->cart.variant=1;o->cart.cargoSlot=slot;containers[slot].x=x;containers[slot].y=y;
    /* Same production resolver; fixture injects hardware/object placement, not eligibility. */
    o->cart.mode=CART260_ROLLING;o->cart.remaining=1;
    interact(0);CK(!w->cartSlots[0].cargoClaimed&&w->crateClaims[slot].claimedByPid<0);
    o->cart.mode=CART260_PARKED;o->cart.remaining=0;
    interact(0);CK(w->crateClaims[slot].claimedByPid==0);interact(0);
    CK(w->cartSlots[0].cargoClaimed&&containers[slot].searched);
    int gold=w->sharedGoldPoolTotal;interact(1);CK(w->sharedGoldPoolTotal==gold);
}
int main(int argc,char**argv){
    if(argc!=2 || !getenv("CANITY_DATA_DIR"))return 2;
    ledger(argv[1]);namespace_checks();settlement_checks();srand(123);
    CK(CoopSimStartMatch(COOP_MODE_NORMAL,COOP_TIER_2,4,893));
    CoopWorldState*w=CoopWorld(); CoopPlayerState*p=&w->players[0];
    CoopEconomyAddSharedGold(100);
    CK(w->sharedGoldPoolTotal==250);
    int left=w->players[3].carryGold;
    w->players[3].idleTimer=121;
    CoopEconomyAddSharedGold(10);
    int sum=0;for(int i=0;i<4;i++)sum+=w->players[i].sharedGoldReceived;
    CK(w->sharedGoldPoolTotal==271&&sum==271&&left==w->players[3].carryGold);
    CK(CoopEconomyGrantFloorClear(1,80,1)==3);
    w->players[3].idleTimer=0;
    CK(CoopEconomyGrantFloorClear(1,80,2)==0);
    int id=-1;for(int i=0;i<containerCount;i++)if(containers[i].active&&containers[i].content==1){id=i;break;}
    CK(id>=0);if(id>=0){
        Container*c=&containers[id];const SpatialAnchor*a=SpatialAnchorFind(ANCHOR_CONTAINER,id);
        float x=c->x-.4f,y=c->y;
        if(a && a->recess){x=a->approachX;y=a->approachY;}
        float dx=c->x-x,dy=c->y-y,d=hypotf(dx,dy);if(d<.001f){x-=.1f;dx=.1f;d=.1f;}
        p->posX=x;p->posY=y;p->dirX=dx/d;p->dirY=dy/d;
        w->players[1].posX=x;w->players[1].posY=y;w->players[1].dirX=dx/d;w->players[1].dirY=dy/d;
        interact(0); CK(w->crateClaims[id].claimedByPid==0);
        interact(1); CK(!w->crateClaims[id].contentsTaken);
        for(int i=0;i<110 && !w->crateClaims[id].contentsTaken;i++)interact(0);
        CK(w->crateClaims[id].contentsTaken && c->searched && w->sharedFusesHeld==1);
        interact(1);CK(w->sharedFusesHeld==1);
    }
    p->region=COOP_REGION_AIRLOCK_EAST;p->dirX=0;p->dirY=1;p->airX=StationTrayX(0);p->airY=3.0f;
    w->doorSealed=1;p->carryGold=200;int held=0;for(int i=0;i<ITEM_SLOT_COUNT;i++)held+=p->items[i];
    interact(0);int after=0;for(int i=0;i<ITEM_SLOT_COUNT;i++)after+=p->items[i];
    CK(after==held+1&&p->carryGold<200);int paid=p->carryGold;interact(0);CK(p->carryGold==paid);
    p->airX=StationFaceAt(ST_BENCH).x;p->airY=1.8f;p->dirY=-1;float max=p->batteryMax;
    interact(0);CK(p->batteryMax==max+5&&w->gearRank[0]==1&&p->carryGold==paid-90);
    CoopLoadInput li[4]={{0,0},{0,0},{0,0},{5,0}};CoopPressureResult pr=CoopComputePressure(COOP_TIER_2,li,4);CK(pr.teamLoadFixed1000==285&&pr.pressureFixed1000==5026);
    life_money();test_world_objects();controlled_cart();
    printf("economy-focused %d/%d\n",run-fail,run);return !!fail;
}
