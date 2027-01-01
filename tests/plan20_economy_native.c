/* Standalone native verifier for candidate-only accounting. Gameplay inputs are
 * fixtures; actual economy.c, wallet.c, ledger and CSV writer are linked unmodified.
 * Usage: gcc -std=c99 -O2 -Iinclude tests/plan20_economy_native.c src/{economy,wallet,plan20_ledger,telemetry}.c -o check.exe */
#include "common.h"
#include "economy.h"
#include "campaign_ops.h"
#include "wallet.h"
#include "telemetry.h"
#include "plan20_ledger.h"
#include "skills.h"
#include "threat.h"
static float passive7(void){return 0.f;}
#include "../src/pressure_math.inc"
int carryGold,bankGold,bankHistMax,bankCarryPct,carryAtRunStart,bankStreak,trainingMode;
int tookDamage,runSpotted,runLightUse,currentLevel,skillRank[SKILL_COUNT];
static int tier;
static float skillFactor=1;
float SkillExtractMul(void){return skillFactor;}
float ExtractDepthMul(int floor){return fminf(1.6f,1+.035f*fmaxf(0,floor-1));}
int CurrentRunThreatTier(void){return tier;}
int ThreatTierRefundPercent(int t){static const int p[]={35,28,21,15};return p[t];}
/* Synthetic mode input, like difficulty/skill below. The production
   CampaignTaskPressureGold formula is linked from economy.c, not mocked. */
static CampaignPressureContext campaignContext;
static float campaignTier=1;
CampaignPressureContext CampaignTaskPressureContext(void){return campaignContext;}
float CampaignTierMul(void){return campaignTier;} int DailyGoldTierBonus(void){return 0;}
int HasKeystone(int x){(void)x;return 0;} float ThreatHearMul(void){return 1;}
float ThreatRatio(void){return 0;} int SkillClampRank(int x,int n){(void)x;return n;}
const char *LangTr(const char *en,const char *zh){(void)zh;return en;}
int PlatExeDir(char*out,int n){if(n)out[0]=0;return 0;}
static int checks,failed;
#define ASSERT(x) do{++checks;if(!(x)){fprintf(stderr,"FAIL %d %s\n",__LINE__,#x);++failed;}}while(0)
/* Exact coin/hundredth oracle, independent of binary floating rounding.
 * Split large cash into whole hundreds first to keep intermediate values small. */
static int refund_expected(int cash, int percent){
    int hundredths=(cash%100)*percent;
    return (cash/100)*percent+hundredths/100+(hundredths%100>=50);
}
static void exercise(int p,int cash,int h,int level,int flags,int contract,int crown,int t,int alive){
    bankGold=2024; bankHistMax=h; carryAtRunStart=p;carryGold=cash;bankStreak=0;
    currentLevel=level;contractKind=contract;skillFactor=crown?1.5f:1.0f;tier=t;
    tookDamage=runSpotted=runLightUse=!flags;float pm=0;
    int reward=EconomyRewardedProfit(alive,&pm);
    int a=WalletPreviewSettle(alive,reward);
    P20ShadowInput i={p,cash,h,a,pm,ExtractDepthMul(level),ContractExitMul(),skillFactor,alive};
    P20ShadowResult o=EconomyPriceShadows(i);
    float r=h?fminf(1,(float)p/h):1;
    int principal=cash<p?cash:p, profit=cash>p?cash-p:0;
    if(alive) {
        float f=flags?2.34f:1;
        profit=(int)(profit*(double)(f*ExtractDepthMul(level)*ContractExitMul()*skillFactor)+.5);
        int expected=principal+(int)(profit*(double)(1+r)+.5);
        ASSERT(a==expected);
        if(!crown || r==0)ASSERT(o.b==a);
        ASSERT(o.b<=a+2);
        ASSERT(o.c>=principal);
    }
    else {ASSERT(a==refund_expected(cash,ThreatTierRefundPercent(t)));ASSERT(o.b==a && o.c==a);}
    ASSERT(o.carriedRatio==r && o.rawProfit==(cash>p?cash-p:0));
    ASSERT(WalletBank()==2024 && WalletRun()==cash && carryAtRunStart==p);
    WalletSettle(alive,reward); ASSERT(WalletBank()==2024+a && WalletRun()==0);
}
static void exerciseCampaignPressure(void){
    const struct {int assets,fake,gold,tier,next;} cases[]={
        {0,0,1200,5,175},{1,0,1650,6,288},{2,0,2100,7,588},
        {3,0,2550,7,138},{3,1,2250,7,438}
    };
    contractKind=1;
    bankGold=2024;carryGold=0;carryAtRunStart=23;
    campaignContext=(CampaignPressureContext){0,3,1};campaignTier=1;
    ASSERT(CampaignTaskPressureGold()==0 && GoldTier()==0 && GoldNextThreshold()==150);
    campaignTier=1.6f;
    for(unsigned i=0;i<sizeof cases/sizeof cases[0];i++){
        campaignContext=(CampaignPressureContext){1,cases[i].assets,cases[i].fake};
        ASSERT(CampaignTaskPressureGold()==cases[i].gold);
        ASSERT(GoldTier()==cases[i].tier && GoldNextThreshold()==cases[i].next);
        ASSERT(WalletBank()==2024 && WalletRun()==0 && carryAtRunStart==23);
    }
    campaignContext=(CampaignPressureContext){0};campaignTier=1;
}
int main(void){
    exerciseCampaignPressure();
    int ps[]={0,100,500},ws[]={0,90,500,900,4500},hs[]={0,500,1000};
    for(int a=0;a<3;a++)for(int b=0;b<5;b++)for(int c=0;c<3;c++)for(int q=0;q<4;q++)
    for(int t=0;t<4;t++)for(int f=0;f<2;f++)for(int k=0;k<2;k++)for(int live=0;live<2;live++)
        exercise(ps[a],ws[b],hs[c],f?8:1,f,q,k,t,live);
    /* Fixed vectors cover exact-half cases which binary float used to misprice. */
    tier=0;carryGold=90;ASSERT(WalletPreviewSettle(0,0)==32);
    carryGold=110;ASSERT(WalletPreviewSettle(0,0)==39);
    carryGold=170;ASSERT(WalletPreviewSettle(0,0)==60);
    P20ShadowInput sample={100,1100,100,3100,1,1,1,1.5f,1};
    P20ShadowResult rr=EconomyPriceShadows(sample);ASSERT(rr.b==2600 && rr.c==1600);
    sample=(P20ShadowInput){0,1000,1000,800,1,1,.8f,1,1};
    rr=EconomyPriceShadows(sample);ASSERT(rr.b==800 && rr.c==800);
    sample=(P20ShadowInput){100,1100,0,3100,1,1,1,1.5f,1};
    rr=EconomyPriceShadows(sample);ASSERT(rr.carriedRatio==1 && rr.b==2600);
    EconomyLedgerBegin(1000);bankGold=1000;carryGold=0;
    ASSERT(WalletWithdraw(100)==100 && WalletBank()==900 && WalletRun()==100);
    WalletAddRun(75);ASSERT(WalletSpendRun(15));ASSERT(WalletStealRun(10)==10);ASSERT(WalletSpendBank(20));
    P20LedgerState x,y;EconomyStateExport(&x);
    ASSERT(x.bankStart==1000 && x.cashFromPlay==75 && x.cashSpent==15 && x.cashStolen==10 && x.bankSpent==20);
    ASSERT(EconomySealOffer(1,3,50));ASSERT(!EconomySealOffer(1,4,99));ASSERT(!EconomySealOffer(0,3,10));
    ASSERT(!EconomySealOffer(2,MAX_CONTAINERS,98));ASSERT(!EconomySealOffer(2,3,0));ASSERT(EconomySealOffer(2,4,300));
    EconomyStateExport(&x); ASSERT(EconomyStateValid(&x) && x.sealedBase==350 && x.sealedBonus==45);
    EconomyStateImport(NULL);EconomyStateExport(&y);ASSERT(!y.known);
    EconomyStateImport(&x);EconomyStateExport(&y); ASSERT(!memcmp(&x,&y,sizeof x));
    ASSERT(EconomySealClose(1)==395 && EconomySealClose(1)==0);
    EconomyStateImport(&x);ASSERT(EconomySealClose(0)==0 && EconomySealClose(1)==0);
    ASSERT(bankGold==880 && carryGold==150);
    y=x;y.sealedBonus=INT_MAX;ASSERT(!EconomyStateValid(&y));
    y=x;y.sealedFloor=0;ASSERT(!EconomyStateValid(&y));
    y=(P20LedgerState){0};ASSERT(EconomyStateValid(&y));EconomyStateImport(&y);ASSERT(!EconomySealOffer(1,1,9));
    if(getenv("CANITY_DATA_DIR")){
       for(int t=0;t<510;++t)TelemetryRunEnd(t,2,3,1,5,6);
       TelemetryPlan20Settle(&x,sample,rr,900,4000,0,0,1,0,3,0,99,30);
       TelemetryPlan20Settle(&y,sample,rr,900,4000,0,0,1,0,3,0,99,30);
    }
    printf("plan20 economy: %d assertions, %d failures\n",checks,failed);
    return failed!=0;
}
