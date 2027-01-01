#include "../src/network/net_online_server.c"
#include <assert.h>
static uint32_t failAid;
int __real_OnlineLedgerCommitTx(OnlineServerLedger*,uint32_t,int32_t,uint32_t,uint32_t,uint32_t,int32_t,int32_t*);
int __wrap_OnlineLedgerCommitTx(OnlineServerLedger*l,uint32_t m,int32_t f,uint32_t k,uint32_t a,uint32_t seq,int32_t d,int32_t *out){
    if(k==COOP_TX_SETTLEMENT && a==failAid)return 0;
    return __real_OnlineLedgerCommitTx(l,m,f,k,a,seq,d,out);
}
int main(int argc,char **argv){
    assert(argc==2);
    OnlineServerLedger *l=&g_srv.ledger;
    OnlineLedgerInit(l,argv[1]);NetRecoveryInit(argv[1]);
    uint32_t ids[4]={0};int costs[4]={100,100,100,100};
    for(int i=0;i<4;i++){
        OnlineAccountRecord *rec=NULL;
        char name[16];snprintf(name,sizeof name,"test%d",i);
        assert(OnlineLedgerAuthOrCreate(l,0,0,name,1,&rec)); ids[i]=rec->accountId;
    }
    for(int trial=0;trial<4;trial++){
        OnlineDedicatedRoom *rm=&g_srv.rooms[0];memset(rm,0,sizeof *rm);
        rm->matchId=OnlineLedgerNextMatchId(l);rm->phase=2;rm->world.floor=1;
        assert(OnlineLedgerStartParty(l,rm->matchId,ids,costs));
        for(int i=0;i<4;i++){
            rm->peers[i].occupied=1;rm->peers[i].accountId=ids[i];
            CoopPlayerState*p=&rm->world.players[i];p->personalSettled=1;p->personalExtractedPayout=110;
        }
        failAid=ids[trial];RoomSettleMatch(rm,1,50);
        assert(rm->pendingSettlement && rm->phase==2);
        for(int i=0;i<4;i++)assert(OnlineLedgerFindById(l,ids[i])->bankGold==1500+trial*10+(i==trial?-100:10));
        failAid=0;RoomSettleMatch(rm,1,1050);assert(!rm->pendingSettlement && rm->phase==0);
        OnlineLedgerInit(l,argv[1]);
        for(int i=0;i<4;i++)assert(OnlineLedgerFindById(l,ids[i])->bankGold==1500+(trial+1)*10);
        printf("slot %d failed, peers settled, retry and reload OK\n",trial);
    }
    return 0;
}
