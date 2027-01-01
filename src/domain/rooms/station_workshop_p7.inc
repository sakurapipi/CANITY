/* Ordinary legacy bonuses keep their saved IDs. A replacement cannot
   be offered on top of the same retired stat. Roles use their real graph. */
static const signed char nodeSlot7[BENCH_COUNT]={
    2,2,-1,-1, 3,-1,-1,-1, 1,-1,-1,-1, -1,-1,-1,4,
    2,-1,1,-1, 2,-1,-1,0, 0,0,0,3, 0,5,1,-1, 3,1,0,5, 3,5,5,5
};
int StationLegacyNode7(int id){return (unsigned)id<BENCH_COUNT && nodeSlot7[id]<0;}
int StationWorkshop7(void){return ShopStationActive() && currentState==STATE_SAFEHOUSE && shopPage==SHP_UPGRADE;}
int StationGroup7(void){return partView7;}
int StationNode7(int group,int index){
    if(index<0)return -1;
    if(group==P7_BADGE)return index<BenchGraphCount()-BENCH_COUNT?BENCH_COUNT+index:-1;
    for(int i=0;i<BENCH_COUNT;i++)if(nodeSlot7[i]==group && index--==0)return i;
    return -1;
}
static int extras7(int group){return group==P7_BADGE?0:3;}
int StationRows7(void){
    if(partView7<0)return BenchGraphCount()>BENCH_COUNT?P7_GROUPS:P7_BADGE;
    int n=0;while(StationNode7(partView7,n)>=0)n++;
    return extras7(partView7)+n;
}
void StationInspect7(int group){
    if(group>=P7_GROUPS || group< -1 || (group==P7_BADGE && BenchGraphCount()==BENCH_COUNT))return;
    int old=partView7;partView7=group;
    shopRow=group<0 && old>=0?old:0;pickupMsgTimer=0;uiDirty=1;
}
int StationPart7(int g){
    return (unsigned)g<5?(int)(station7.installed>>(2*g))&3:0;
}
int StationPartOwned7(int g,int p){
    return (unsigned)g<5 && (p==1||p==2) && (station7.owned&(1u<<(2*g+p-1)))!=0;
}
int StationFit7(int g,int p){
    if(!StationWorkshop7() || !PlatFocused() || BankSettlementStaging() ||
       (unsigned)g>=5 || p<1 || p>2 || StationOld7(g))return 0;
    int cost=StationPartOwned7(g,p)?0:120;
    WalletRunSnapshot wallet=WalletCaptureRun();
    if(cost && !WalletSpendRun(cost))return receipt7(Tr("Need more gold","余额不足"),0);
    unsigned bits=(unsigned)p<<(2*g),old=station7.installed,owned=station7.owned;
    station7.owned|=bits;
    station7.installed=old&~(3u<<(2*g));
    if(!(old&bits))station7.installed|=bits;
    if(!stationWrite7()){
        station7.installed=old;station7.owned=owned;WalletRestoreRun(wallet);
        return receipt7(Tr("Save failed / no change","写盘失败，已还原"),0);
    }
    PlaySfx(SFX_POWER,.55f);
    return receipt7(StationPart7(g)?Tr("Fitted","已安装"):Tr("Detached","已卸下"),1);
}
#include "calibration.h"
int StationRhythm7(void){return !!(station7.owned&1024u);}
void StationWorkshopBuy7(int row){
    if(!StationWorkshop7() || (unsigned)row>=(unsigned)StationRows7() || !PlatFocused() || BankSettlementStaging())return;
    int g=partView7;
    if(g<0){StationInspect7(row);return;}
    if(g==P7_WATCH && row==1){
        if(StationRhythm7()){receipt7(Tr("Already upgraded","已升级"),0);return;}
        WalletRunSnapshot prev=WalletCaptureRun();
        if(!WalletSpendRun(120)){receipt7(Tr("Need more gold","余额不足"),0);return;}
        station7.owned|=1024u;
        if(!stationWrite7()){
            station7.owned&=~1024u;WalletRestoreRun(prev);
            receipt7(Tr("Save failed","存档失败"),0);return;
        }
        PlaySfx(SFX_POWER,.5f);receipt7(Tr("Calibration x2","节律校准恢复 x2"),1);return;
    }
    if(g==P7_WATCH && row==2){
        if(calibCooldown>0){receipt7(Tr("Cooling down","冷却中"),0);return;}
        CalibStartAtStation();return;
    }
    if(row<extras7(g)){
        if(StationOld7(g)){receipt7(Tr("Legacy equipment retained","旧档装备已保留"),0);return;}
        if(row>0){StationFit7(g,row);return;}
        int r=RunUpgTryBuy(g);
        receipt7(!r?Tr("Upgraded","已强化"):r==2?Tr("Maximum rank","已满级"):
            r==4?Tr("Need more gold","余额不足"):Tr("Unable to save","无法保存"),!r);
        return;
    }
    int id=StationNode7(g,row-extras7(g));
    if(id<0)return;
    int r=BenchTryBuy(id);
    receipt7(r==1?Tr("Installed","已安装"):r==2?Tr("Already owned","已拥有"):
        r==4?Tr("Need more gold","余额不足"):r==6?Tr("Save failed","存档失败"):
        id>=BENCH_COUNT?ProtocolNodeStatus(id-BENCH_COUNT):Tr("Requires previous part","需要前置部件"),r==1);
}
static float lastContact7=-100.f,sprintAge7;
static int lastFloor7=-1;
void StationTrack7(void){StationPouchReset7();lastContact7=-100.f;sprintAge7=0;lastFloor7=-1;}
float StationCatch7(float loss){
    if(loss<=0)return loss;
    int pair=StationPart7(P7_MASK)==1 && lastFloor7==currentLevel &&
        runTime>=lastContact7 && runTime-lastContact7<=2.f;
    lastContact7=pair?-100.f:runTime;lastFloor7=currentLevel;
    return pair?loss*.8f:loss;
}
float StationStride7(int sprint,float dt){
    sprintAge7=sprint?sprintAge7+dt:0;
    return sprint && StationPart7(P7_BOOTS)==1 && sprintAge7<=.8f?1.15f:1.f;
}
float StationBeam7(void){
    int p=StationPart7(P7_LAMP);
    return p==1?.15f:p==2?-.18f:0;
}
float StationSwitch7(float time){return StationPart7(P7_BELT)==1?time*.75f:time;}
