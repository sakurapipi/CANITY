/* Link against the real candidate game objects. Run each arm in a fresh
 * CANITY_DATA_DIR ending in plan20-trial-<mode> (see tools/run_plan20_trials.py).
 * No settings, save files or bank balances from a player are used. */
#include "game.h"
#include "state.h"
#include "player_api.h"
#include "skills.h"
#include "protocol.h"
#include "plan20_prototypes.h"
#include "balance_prototype_save.h"
#include "threat_tier.h"
#include "wallet.h"
#include "plan20_ledger.h"
#include "economy.h"
#include "loop_private.h"
#include "loop_api.h"
#include "entity.h"
#include "mimic.h"
#include "warden.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static int count;
#define CK(x) do { if(!(x)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);return 1;}count++;}while(0)
extern void ScavengerForcePlace(float,float),ScavengerGrabTest(int);
extern int ScavengerWarnExpireTest(void),PlayerTickVitals(float,int);
static void init(void){
    currentState=STATE_PLAYING;runInProgress=1;currentLevel=2;sanity=10;
    dailyMode=trainingMode=campaignMode=0;memset(&protocolRun,0,sizeof(protocolRun));
    Plan20PrototypeNewRun();skillRank[SK_RAIDER_PAWN]=1;carryGold=2000;bankGold=3000;
    hiddenIn=-1;posX=posY=12.5f;dirX=1;dirY=0;breakerOpen=0;
}
static int cases(const char *mode){
    PrototypeWire w; const int exp=!strcmp(mode,"rescue"),off=!strcmp(mode,"off") || !strcmp(mode,"mismatch");
    init();
    if(!strcmp(mode,"ghost")){
        float saved[4];CK(Plan20TrialProfile(P20_GHOST_STEP) && Plan20PrototypeEnabled(P20_GHOST_STEP));
        CK(!Plan20PrototypeEnabled(P20_SEALED) && !SkillGhostFormOwned());
        BalanceGhostReset();flashlightOn=0;BalanceGhostTick(3,0);BalanceGhostCapture(saved);
        CK(saved[3]==0);
        skillRank[SK_GHOST_FORM]=1;activeKeystone=SK_GHOST_FORM;CK(SkillGhostFormOwned());
        BalanceGhostTick(3,0);BalanceGhostCapture(saved);CK(saved[3]==1 && saved[0]==3);
        BalanceGhostTick(.016f,1);BalanceGhostCapture(saved);CK(saved[1]==2 && !saved[3]);
        BalanceGhostReset();CK(BalanceGhostRestore(saved));
        CK(BalanceGhostSuppressFootstep());CK(!BalanceGhostSuppressFootstep());
        BalanceGhostCapture(saved);CK(saved[2]==12 && !saved[1]);
        dailyMode=1;BalanceGhostTick(.016f,0);BalanceGhostCapture(saved);CK(!saved[2] && !saved[3]);return 0;
    }
    if(!strcmp(mode,"sealed") || !strcmp(mode,"economy")){
        const int sealed=!strcmp(mode,"sealed");
        int start,paid,bill,rate; P20LedgerState saved; P20ShadowResult shadow;
        CK(Plan20PrototypeEnabled(P20_SEALED)==sealed && Plan20TrialProfile(P20_SEALED)==sealed);
        CK(!Plan20PrototypeEnabled(P20_GHOST_STEP));
        currentLevel=1;isEndlessRun=0;contractKind=1;tookDamage=runSpotted=runLightUse=1;
        skillRank[SK_GOLDENESC]=1;carryAtRunStart=bankHistMax=100;bankGold=2000;carryGold=1100;
        EconomyLedgerBegin(2100);CK(SkillExtractMul()==1.5f && ContractExitMul()==1.0f);
        if(sealed){
            CK(EconomySealOffer(1,3,50));CK(!EconomySealOffer(1,3,50));CK(!EconomySealOffer(1,4,50));
            EconomyStateExport(&saved);CK(EconomyStateValid(&saved));
            EconomyStateImport(&saved);CK(!EconomySealOffer(1,3,50));
            CK(EconomySealOffer(2,4,300));CK(!EconomySealOffer(1,5,300));
            CK(carryGold==1100 && carryAtRunStart==100);
        }
        CK(BankPreviewGain(1)==3100);
        shadow=EconomyPriceShadows((P20ShadowInput){100,1100,100,3100,1,1,1,1.5f,1});
        CK(shadow.b==2600 && shadow.c==1600);
        BankSettleWithBonus(1,17);
        CK(EconomyReceiptGet(&start,&paid,&bill,&rate));
        CK(start==2100 && paid==3100 && bill==(sealed?395:0));
        CK(bankGold==2000+3100+17+bill && carryGold==0 && carryAtRunStart==0);
        CK(EconomySealClose(1)==0);
        printf("actual A base=%d; shadow B=%d C=%d; fixed ending=%d; sealed=%d; final bank=%d\n",
            paid,shadow.b,shadow.c,17,bill,bankGold);
        int bank=bankGold;BankSettleWithBonus(1,0);CK(bankGold==bank);
        if(sealed){
            EconomyLedgerBegin(bank);CK(EconomySealOffer(1,3,50));carryGold=200;
            int expected=BankPreviewGain(0);BankSettleWithBonus(0,0);
            CK(EconomyReceiptGet(&start,&paid,&bill,&rate));CK(paid==expected && bill==0);
            CK(bankGold==bank+expected && EconomySealClose(1)==0);
        }
        return 0;
    }
    if(off || exp){
        const int cost=exp?100:400;
        CK(Plan20PrototypeEnabled(P20_RESCUE)==exp);
        CK(Plan20TrialProfile(P20_RESCUE)==exp);
        PlayerTickVitals(.001f,1);CK(bankGold==3000 && carryGold==2000 && sanity<11);
        CK(Plan20RescuePress(100,0));CK(carryGold==2000 && bankGold==3000);
        CK(Plan20RescuePress(101,1));CK(carryGold==2000);
        CK(Plan20RescuePress(2200,0));CK(carryGold==2000);
        Plan20CancelRescueQuote();CK(Plan20RescuePress(2250,0));CK(carryGold==2000);
        CK(Plan20RescuePress(2300,0));CK(carryGold==2000-cost && bankGold==3000);
        CK(fabsf(sanity-(exp?25.f:30.f))<.01f);
        sanity=10;PrototypeCapture(&w);CK(PrototypeValidate(&w));
        CK(exp?w.rescueUsedFloor==2:w.rescueCooldown==30);
        PrototypeRestore(&w);CK(Plan20RescuePress(2400,0));CK(Plan20RescuePress(2500,0));
        CK(carryGold==2000-cost && bankGold==3000);
        pawnCd=0;currentLevel=3;dailyMode=1;CK(!Plan20RescuePress(2550,0));dailyMode=0;
        trainingMode=1;CK(!Plan20RescuePress(2551,0));trainingMode=0;
        CK(Plan20RescuePress(2600,0));currentState=STATE_PAUSED;CK(!Plan20RescuePress(2601,0));
        currentState=STATE_PLAYING;CK(Plan20RescuePress(2700,0));CK(carryGold==2000-cost);
        carryGold=0;CK(Plan20RescuePress(2750,0));CK(bankGold==3000);carryGold=2000-cost;
        CK(Plan20RescuePress(2800,0));CK(carryGold==2000-cost);Plan20CancelRescueQuote();
        w.rescueCooldown=NAN;CK(!PrototypeValidate(&w));PrototypeRestore(NULL);
        CK(!Plan20PrototypeEnabled(P20_RESCUE) && pawnCd==0);
        skillRank[SK_COUNTER_KILL]=1;activeKeystone=SK_COUNTER_KILL;ClearFx();sanity=67.5f;
        counterKillUsed=0;retaliateT=0;ScavengerReset();ScavengerForcePlace(posX,posY);
        UpdateScavenger(.016f);
        CK(counterKillUsed && !ScavengerActive() && sanity==67.5f && FxStrength(FX_SLOW)==0 && retaliateT==0);
        ScavengerForcePlace(posX,posY);UpdateScavenger(.016f);
        CK(sanity<67.5f && FxStrength(FX_SLOW)>0);
        ClearFx();ApplyFx(FX_SLOW,.2f,6);counterKillUsed=0;sanity=55;
        ScavengerForcePlace(posX,posY);ScavengerGrabTest(2);hiddenIn=2;hideSpots[2].active=1;hideSpots[2].broken=0;
        ScavengerWarnExpireTest();CK(counterKillUsed && !ScavengerActive() && hiddenIn==2 && !hideSpots[2].broken && sanity==55);
        CK(fabsf(FxStrength(FX_SLOW)-.2f)<.0001f);return 0;
    }
    if(!strncmp(mode,"slow",4)){
        int dur=atoi(mode+4);CK(Plan20ScavSlowTime(120)==(float)dur);ClearFx();
        ScavengerReset();ScavengerForcePlace(posX,posY);UpdateScavenger(.016f);
        CK(fabsf(FxStrength(FX_SLOW)*.45f-.30f)<.0001f);
        UpdateFx((float)dur-.1f);CK(FxStrength(FX_SLOW)>0);
        UpdateFx(.11f);CK(FxStrength(FX_SLOW)==0);
        dailyMode=1;CK(Plan20ScavSlowTime(120)==120);return 0;
    }
    if(!strncmp(mode,"warden",6)){
        int treatment=!strcmp(mode,"warden"),seen=0,pass=0,closed=0;
        CK(Plan20WardenGap(7)==treatment && Plan20WardenGap(4.01f)==treatment && !Plan20WardenGap(7.01f) && !Plan20WardenGap(4));
        currentLevel=10;ThreatTierRestore(currentLevel,2,0);breakerOpen=breaker.active=1;exitX=exitY=12.5f;
        memset(worldMap,0,sizeof(worldMap));
        WardenReset();WardenSpawnIfPowered();CK(WardenActive());
        for(int t=0;t<240 && !WardenChasing();t++){
            posX=WardenX()+3.f;posY=WardenY();playerMoveSpeedNow=1.f;UpdateWarden(.025f);
        }
        CK(WardenChasing());
        for(int t=0;t<2400 && !WardenBlocking();t++){
            posX=25.5f;posY=15.5f;playerMoveSpeedNow=0;UpdateWarden(.025f);
        }
        CK(WardenBlocking()); /* both arms: real spawn, lock-on, missed chase and return to exit */
        for(int t=0;t<1100 && WardenWatching();t++){
            posX=exitX+4;posY=exitY;UpdateWarden(.025f);
            if(WardenWatching() && !WardenBlocking()){
                seen=1;posX=exitX;posY=exitY;UpdateWarden(.025f);
                if(posX==exitX && posY==exitY)pass=1;
            }else if(seen && WardenBlocking())closed=1;
        }
        CK(seen==treatment && pass==treatment && closed==treatment);
        dailyMode=1;CK(!Plan20WardenGap(5));return 0;
    }
    if(!strcmp(mode,"mimic")){
        ThreatTierRestore(2,0,0);mimicCount=1;mimics[0]=(Mimic){0};
        mimics[0].state=MIM_DISGUISED;mimics[0].x=posX+1;mimics[0].y=posY;
        mimics[0].breathPh=6.27f;pickupMsgTimer=0;MimicTick(.02f);
        CK(pickupMsgTimer>0 && mimics[0].state==MIM_DISGUISED && !mimics[0].marked);
        float san=sanity;int funds=carryGold;dirX=-1;mimics[0].breathPh=6.27f;pickupMsgTimer=0;MimicTick(.02f);
        CK(pickupMsgTimer==0 && sanity==san && carryGold==funds);
        dailyMode=1;dirX=1;mimics[0].breathPh=6.27f;MimicTick(.02f);CK(pickupMsgTimer==0);return 0;
    }
    return 1;
}
int main(int argc,char **argv){if(argc!=2 || !getenv("CANITY_DATA_DIR"))return 2;
    if(cases(argv[1]))return 1;
    printf("%s: %d checks passed\n",argv[1],count);return 0;}
