static void HostRememberFloorEntry(void) {
    CoopWorldState *w=CoopWorld();
    g_lan.hasEntry=0;
    if(g_lan.headlessDedicated||g_lan.localPid!=0||!w->active||w->players[0].seat!=COOP_SEAT_CONNECTED)return;
    CoopLanFloorSave *cp=&g_lan.entry;
    memset(cp,0,sizeof *cp);cp->descriptor=g_lan.pendingFloorSync;cp->world=*w;
    cp->port=g_lan.gameSock.boundPort;cp->localPid=0;
    snprintf(cp->roomName,sizeof cp->roomName,"%s",g_lan.roomName);
    for(int i=0;i<COOP_MAX_PLAYERS;i++){cp->tokenLo[i]=g_lan.peers[i].tokenLo;cp->tokenHi[i]=g_lan.peers[i].tokenHi;}
    g_lan.hasEntry=1;
    if(CoopLanFloorWrite(cp))g_lan.hasSavedEntry=1;
    else SetStatus(1,"Floor write failed. Previous checkpoint retained.","本层保存失败，保留上一有效安全点。");
}

static void HostSaveCheckpoint(void) {
    CoopWorldState *w = CoopWorld();
    if (g_lan.role != NET_ROLE_HOST || g_lan.phase != NET_PHASE_IN_MATCH) return;
    if(g_lan.hasEntry && !g_lan.headlessDedicated) {
        int reversible=1;
        for(int i=0;i<COOP_MAX_PLAYERS;i++) {
            const CoopPlayerState *old=&g_lan.entry.world.players[i], *now=&w->players[i];
            if(old->personalSettled!=now->personalSettled || old->bankGold!=now->bankGold) reversible=0;
        }
        if(reversible && (g_lan.hasSavedEntry || CoopLanFloorWrite(&g_lan.entry))) g_lan.hasSavedEntry=1;
        else SetStatus(1,"This floor cannot be safely resumed; no new host restore point was saved.",
                       "本层无法安全恢复；未生成新的房主续开点。");
    }
    CoopLanCheckpoint cp;
    memset(&cp, 0, sizeof(cp));
    cp.valid = 1;
    cp.matchId = w->matchId;
    cp.seed = w->seed;
    cp.mode = (int32_t)w->roster.mode;
    cp.tier = (int32_t)w->roster.tier;
    cp.floor = w->floor;
    cp.playerCount = w->playerCount;
    snprintf(cp.roomName, sizeof(cp.roomName), "%s", g_lan.roomName);
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        cp.seatRole[i] = w->players[i].role;
        cp.seatPrincipal[i] = w->players[i].principalIndex;
        cp.seatCarryGold[i] = w->players[i].carryGold;
    }
    CoopLanSaveWriteCheckpoint(&cp);
}


static int storageBlocked;
static int PendingBalance(void){
    SetStatus(1,"Settlement pending. Check storage. Do not start another room.","结算待恢复，请检查磁盘空间，暂勿另开房间。");
    return 0;
}
static void LoadHostRecovery(void){
    g_lan.hasSavedEntry=CoopLanFloorRead(&g_lan.entry);
    int balance=0;
    int result=CoopRecoverIntent(g_lan.hasSavedEntry,g_lan.profile.bankGold,&balance);
    storageBlocked=result<0;
    if(result>0){
        CoopLanProfile next=g_lan.profile;
        next.bankGold=balance;
        if(!CoopLanSaveWriteProfile(&next)||!CoopLanFloorConsume()||!CoopClearIntent())storageBlocked=1;
        else{
            g_lan.profile=next;g_lan.hasSavedEntry=0;
            SetStatus(0,result==1?"Stake refunded.":"Settlement recovered.",result==1?"无有效安全点，已返还本金。":"已恢复结算。");
        }
    }
    if(storageBlocked)PendingBalance();
    else if(g_lan.hasSavedEntry==2)SetStatus(1,"Using the previous valid floor.","最新安全点损坏，已回退至上一有效楼层。");
}
static int CloseHostWallet(CoopWorldState*w){
    if(g_lan.localPid<0||g_lan.headlessDedicated)return 1;
    CoopLanProfile next=g_lan.profile;
    next.bankGold=w->players[g_lan.localPid].bankGold;
    if(!CoopSaveBalanceIntent(w->matchId,g_lan.profile.bankGold,next.bankGold,0)||
       !CoopLanSaveWriteProfile(&next)||!CoopLanFloorConsume()||!CoopClearIntent())return PendingBalance();
    g_lan.profile=next;g_lan.hasEntry=g_lan.hasSavedEntry=0;
    return 1;
}
static int ProtectExtraction(CoopWorldState *w,int i){
    if(g_lan.headlessDedicated||!g_lan.hasEntry)return 1;
    if(i==g_lan.localPid)return CloseHostWallet(w);
    /* Never replay a floor whose loot has already left with a settled guest. */
    if(!CoopLanFloorConsume()||!CoopClearIntent())return PendingBalance();
    g_lan.hasEntry=g_lan.hasSavedEntry=0;
    return 1;
}
