/* Included by shop.c. One stock, one journal of actually paid units.
 * Spend newest purchases first. Free replacements never create receipts. */
static StationWire7 station7;
static int focus7,refundCursor7;
static double returnUntil7;
static int returnAt7=-1;
static int partView7=-1;
void StationClear7(void){
    focus7=0;returnUntil7=0;returnAt7=-1;refundCursor7=0;
    ShopStationCancel();
}
void StationNewRun7(void){
    station7=(StationWire7){.version=7,.hold=-1};
    partView7=-1;StationClear7();StationTrack7();
}
int StationOld7(int g){return (unsigned)g<P7_GROUPS && (station7.legacy&(1u<<g))!=0;}
int StationModern7(void){return station7.version==7;}
void StationWrite7(StationWire7 *wire){*wire=station7;}
void StationRead7(const StationWire7 *p){
    StationNewRun7();
    if(!p || p->version!=7){
        /* Preserve the effective legacy formulas, even for rank 1 or 2. */
        static const unsigned nodes[5]={0,(1u<<9)|(1u<<10)|(1u<<11)|(1u<<22),
            (1u<<2)|(1u<<3),(1u<<5)|(1u<<6)|(1u<<7)|(1u<<17),
            (15u<<12)|(1u<<19)|(1u<<21)};
        for(int i=0;i<5;i++)if(RunUpgLevel(i) || (benchOwned&nodes[i]))station7.legacy|=1u<<i;
        if(RunUpgLevel(RUN_UPG_ROLE) || protocolRun.nodes)station7.legacy|=1u<<P7_BADGE;
        return;
    }
    station7.legacy=p->legacy&127u;
    station7.owned=p->owned&2047u;
    for(int i=0;i<5;i++){
        unsigned bits=3u<<(2*i),active=p->installed&bits&station7.owned;
        if(!StationOld7(i) && active!=bits)station7.installed|=active;
    }
    if(p->floor==currentLevel){
        station7.floor=currentLevel;station7.returned=!!p->returned;
        if((unsigned)p->hold<SHOP_OFFERS)station7.hold=p->hold;
    }
    if((unsigned)p->count>P7_RECEIPTS)return;
    for(int i=0;i<p->count;i++){
        int item=p->receipts[i].item,paid=p->receipts[i].paid;
        if((unsigned)item>=ITEM_SLOT_COUNT || item==6 || paid<1 || paid>1000000)continue;
        station7.receipts[station7.count++]=p->receipts[i];
    }
}
static void stationFloor7(void){
    if(station7.floor!=currentLevel){
        station7.floor=currentLevel;station7.hold=-1;station7.returned=0;
        StationClear7();
    }
}
int StationKeep7(void){
    return station7.floor==currentLevel && !shopRefreshUsed?station7.hold:-1;
}
static int stationWrite7(void){
    if(trainingMode)return 1;
    if(BankSettlementStaging() || !PlatFocused())return 0;
    SaveGame();return g_saveState==1;
}
void StationToggle7(int row){
    if(!ShopStationDetail() || !ShopRefreshAvailable() || (unsigned)row>=SHOP_OFFERS)return;
    stationFloor7();ShopStationCancel();returnAt7=-1;
    int old=station7.hold;
    station7.hold=old==row?-1:row;
    if(!stationWrite7()){
        station7.hold=old;receipt7(Tr("Save failed","存档失败"),0);return;
    }
    receipt7(station7.hold<0?Tr("Tray released","已取消保留"):Tr("One tray held","已保留一个货盘"),1);
}
static void recordItem7(int item,int paid){
    if((unsigned)item>=ITEM_SLOT_COUNT || item==6 || paid<=0 || paid>1000000)return;
    if(station7.count==P7_RECEIPTS){
        memmove(station7.receipts,station7.receipts+1,(P7_RECEIPTS-1)*sizeof station7.receipts[0]);
        station7.count--;
    }
    int i=station7.count++;
    station7.receipts[i].item=item;station7.receipts[i].paid=paid;
}
void StationSpent7(int item){
    for(int i=station7.count-1;i>=0;i--)if(station7.receipts[i].item==item){
        memmove(station7.receipts+i,station7.receipts+i+1,(station7.count-i-1)*sizeof station7.receipts[0]);
        station7.receipts[--station7.count].paid=0;
        returnAt7=-1;return;
    }
}
static int returnIndex7(int offset){
    if(station7.floor==currentLevel && station7.returned)return -1;
    unsigned seen=0;int list[ITEM_SLOT_COUNT],n=0;
    for(int i=station7.count-1;i>=0;i--){
        int id=station7.receipts[i].item;
        if((seen&(1u<<id)) || InventoryCount(id)<=0)continue;
        seen|=1u<<id;list[n++]=i;
    }
    return n?list[((offset%n)+n)%n]:-1;
}
int StationRefund7(int *item,int *paid){
    int i=returnIndex7(refundCursor7);
    if(i<0)return 0;
    if(item)*item=station7.receipts[i].item;
    if(paid)*paid=station7.receipts[i].paid;
    return station7.receipts[i].paid*3/10;
}
int StationRefundStep7(int delta){
    if(!ShopStationDetail() || returnIndex7(0)<0)return 0;
    returnAt7=-1;refundCursor7+=delta;
    if(refundCursor7>10000 || refundCursor7< -10000)refundCursor7=0;
    uiDirty=1;return 1;
}
int StationReturn7(void){
    if(!ShopStationDetail() || !PlatFocused() || BankSettlementStaging())return 0;
    stationFloor7();ShopStationCancel();
    int item=-1,amount=StationRefund7(&item,NULL),i=returnIndex7(refundCursor7);
    if(i<0 || amount<=0 || WalletRun()>INT_MAX-amount)return receipt7(Tr("Nothing eligible","暂无可回收商品"),0);
    if(returnAt7!=i || PlatNow()>=returnUntil7){
        returnAt7=i;returnUntil7=PlatNow()+5.;
        return receipt7(Tr("Repeat to recycle / Esc cancels","再次确认回收 / Esc 取消"),0);
    }
    StationWire7 old=station7;WalletRunSnapshot wallet=WalletCaptureRun();
    if(!InventoryConsume(item))return 0;
    station7.returned=1;WalletAddRun(amount);
    int ok=WalletRun()==wallet.balance+amount && stationWrite7();
    if(!ok){
        InventoryUndoSpend7(item);station7=old;WalletRestoreRun(wallet);
        return receipt7(Tr("Return cancelled / save failed","写盘失败，回收已撤销"),0);
    }
    StationClear7();PlaySfx(SFX_PICKUP,.48f);
    return receipt7(Tr("Recycled","已回收"),1);
}
int StationNotice7(int row){
    return row==2 && returnAt7>=0 && PlatNow()<returnUntil7;
}
int StationOption7(void){return focus7;}
void StationFocus7(int option){
    if(option!=focus7){ShopStationCancel();returnAt7=-1;pickupMsgTimer=0;}
    focus7=option;uiDirty=1;
}
int StationService7(int option){
    if(!ShopStationDetail() || !PlatFocused())return 0;
    StationFocus7(option);
    if(option==1)StationToggle7(shopRow);
    if(option==2)return StationReturn7();
    if(option==3)ShopRefresh();
    if(option==4)StationRefundStep7(1);
    return 1;
}
