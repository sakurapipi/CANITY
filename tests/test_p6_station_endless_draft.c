/* F5 no longer offers a draft. The reader also accepts a pre-change
 * F6 fixture with a claimed boon/relic and an unfinished second round. */
#include "rc4_room_walk_helpers.h"
#include "airlock.h"
#include "station_geometry_p6.h"
#include "system_256.h"
#include "run_rewards.h"
#include "relics.h"
#include "wallet.h"
#include "warden.h"
#include "skills.h"
static int checks;
#define REQ(expr) do{if(!(expr)){fprintf(stderr,"endless draft line %d %s F=%d phase=%d state=%d round=%d/%d mode=%d\n",__LINE__,#expr,currentLevel,air.phase,currentState,skillPickRound,skillPickTotal,pickMode);return 1;}checks++;}while(0)
static void tick(int count,int use){keys[g_bindings[ACT_INTERACT]]=use;while(count-->0)Update(.02f);}
static void north(int slot){air.x=StationFaceAt(slot).x;air.y=2.55f;dirX=0;dirY=-1;ApplyFov();tick(2,0);}
static void east(void){air.x=5.25f;air.y=2.48f;dirX=.65f;dirY=.76f;ApplyFov();tick(2,0);}
typedef struct {int boon,boonRank,relic,relicRank,relicCount,wallet,phase,round,total;} Receipt;
int main(int argc,char **argv){
    if(argc!=2||!getenv("CANITY_DATA_DIR"))return 2;
    (void)capture;(void)aim;
    if(!strcmp(argv[1],"write")){
        Config256SetSeedOverride(1,294000);LoopQueueStart(START_ENDLESS,0);StartGame();
        if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
        REQ(runInProgress&&isEndlessRun&&AirP6External());
        currentLevel=5;air.span=28;Config256SetSeedOverride(1,294005);GenerateLevel();
        REQ(AirP6External());
        for(int i=0;i<MON_HUNTER_MAX;i++)monHunters[i].active=0;
        for(int i=0;i<LIGHTBEAST_MAX;i++)lightBeasts[i].active=0;
        WardenReset();ScavengerReset();breakerOpen=1;for(int n=0;n<70;n++)AirSyncGate(.02f);
        AirDoor d;REQ(AirGetDoor(0,&d)&&AirEntryOpening()>=1.f);
        posX=d.x-.62f;posY=d.y;dirX=1;dirY=0;ApplyFov();keys[g_bindings[ACT_MOVE_FWD]]=1;
        for(int n=0;n<80&&air.phase==AIR_OUT;n++){tick(1,0);}
        keys[g_bindings[ACT_MOVE_FWD]]=0;tick(2,0);REQ(air.phase==AIR_ENTRY);
        air.x=1.35f;air.y=2.5f;dirX=0;dirY=1;ApplyFov();tick(2,0);tick(1,1);tick(130,0);
        REQ(air.phase==AIR_READY);
        int ids[3];REQ(!Sys256EndlessOffer(currentLevel,ids,NULL));
        north(1);REQ(AirP6Terminal()==1 && !AirOption(1,NULL,0,NULL,0));
        int boon=0,relic=0;Receipt r={boon,Sys256EndlessBoonRank(boon),relic,relicOwned[relic],relicTotal,WalletRun(),0,0,0};
        east();tick(1,1);REQ(air.phase==AIR_TRANSFER);tick(20,0);
        REQ(currentLevel==6 && air.phase==AIR_OPEN && !AirDraft());
        REQ(Sys256EndlessBoonRank(boon)==r.boonRank && relicTotal==r.relicCount);
        r.wallet=WalletRun();r.phase=air.phase;r.round=skillPickRound;r.total=skillPickTotal;
        SaveGame();REQ(g_saveState==1);
        FILE *f=fopen("draft-receipt.bin","wb");REQ(f);REQ(fwrite(&r,sizeof r,1,f)==1);fclose(f);
        printf("write Endless draft %d checks, boon=%d rank=%d relic=%d rank=%d phase=%d round=%d/%d\n",checks,r.boon,r.boonRank,r.relic,r.relicRank,r.phase,r.round,r.total);return 0;
    }
    if(strcmp(argv[1],"read"))return 2;
    FILE *f=fopen("draft-receipt.bin","rb");REQ(f);Receipt r;REQ(fread(&r,sizeof r,1,f)==1);fclose(f);
    REQ(LoadSettings());ContinueRun();
    REQ(runInProgress&&isEndlessRun&&currentLevel==6&&currentState==STATE_PLAYING&&AirP6External()&&(r.phase==AIR_DRAFT||r.phase==AIR_OPEN)&&air.phase==AIR_OPEN && skillPickRound==1 && skillPickTotal==1);
    REQ(Sys256EndlessBoonRank(r.boon)==r.boonRank&&relicOwned[r.relic]==r.relicRank&&relicTotal==r.relicCount&&WalletRun()==r.wallet);
    REQ(!AirDraft());tick(55,0);REQ(air.phase==AIR_LEAVE);
    air.x=5.7f;air.y=2.5f;dirX=1;dirY=0;ApplyFov();keys[g_bindings[ACT_MOVE_FWD]]=1;
    for(int t=0;t<100&&air.phase==AIR_LEAVE;t++)AirTick(.02f);
    keys[g_bindings[ACT_MOVE_FWD]]=0;
    REQ(air.phase==AIR_OUT&&relicOwned[r.relic]==r.relicRank&&relicTotal==r.relicCount&&Sys256EndlessBoonRank(r.boon)==r.boonRank);
    printf("cold read and legal leave %d checks, no duplicate boon/relic, F6 complete\n",checks);return 0;
}
