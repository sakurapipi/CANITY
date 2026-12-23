/* Link against the real candidate game objects. Run each arm in a fresh
 * CANITY_DATA_DIR ending in plan20-trial-<mode> (see tools/run_plan20_trials.py).
 * No settings, save files or bank balances from a player are used. */
#include "game.h"
#include "achievements.h"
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
#include "bestiary.h"
#include "warden.h"
#include "lang.h"
#include "monster_rules.h"
#include "plat.h"
#include "present_api.h"
#include "render.h"
#include "ui.h"
#include "ui_theme.h"
#include <limits.h>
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
extern void DrawPickupToast(void);

/* Render real HUD + the last overlay without a window or the player's saves.
 * Identify the red SLOWED glyph pixels by toggling only FX_SLOW. Both the
 * confirmation and the receipt must render, without covering even one of
 * those glyph pixels at the supported window sizes in each language. */
static int rescue_frame(int width,int height,int lang){
    const unsigned warningColor=0x00ff6060u;
    size_t n,bytes;unsigned *plain,*hud;int mask=0;
    init();g_lang=lang;winW=width;winH=height;hudDetail=2;InitPixels();
    CK(pixels && renderW>0 && renderH>0);
    n=(size_t)renderW*renderH;bytes=n*sizeof(*pixels);
    plain=malloc(bytes);hud=malloc(bytes);CK(plain && hud);
    ClearFx();UiLayoutBegin();memset(pixels,0,bytes);DrawHUD();memcpy(plain,pixels,bytes);
    ApplyFx(FX_SLOW,.30f/.45f,120);
    UiLayoutBegin();memset(pixels,0,bytes);DrawHUD();memcpy(hud,pixels,bytes);
    for(size_t i=0;i<n;i++)if(plain[i]!=warningColor && hud[i]==warningColor)++mask;
    CK(mask>10);
    for(int step=0;step<2;step++){
        int changed=0,covered=0;Plan20RescueCard card;unsigned now;
        UiLayoutBegin();memset(pixels,0,bytes);DrawHUD();memcpy(hud,pixels,bytes);
        now=PlatTicksMs();CK(Plan20RescuePress(now,0));
        CK(Plan20GetRescueCard(now,&card) && card.kind==(step?P20_RESCUE_USED:P20_RESCUE_CONFIRM));
        DrawPickupToast();
        for(size_t i=0;i<n;i++)if(pixels[i]!=hud[i]){
            ++changed;
            if(plain[i]!=warningColor && hud[i]==warningColor)++covered;
        }
        if(covered || changed<=100)fprintf(stderr,"Rescue %dx%d lang=%d step=%d: warning=%d covered=%d changed=%d\n",
                                         width,height,lang,step,mask,covered,changed);
        CK(changed>100 && !covered);
    }
    CK(bankGold==3000 && carryGold==1900 && sanity==25);
    free(plain);free(hud);ClearFx();return 0;
}

/* Compare real foreground glyph masks, not changed-pixel counts or the
 * rectangles logged by the layout tracker. A clipped or missing character
 * must fail even though its card, background and neighboring glyphs remain. */
typedef struct {unsigned color;int maxX,maxY,count,offset[6000];} RescueMask;
static int rescue_mask(RescueMask *m,unsigned *surface,size_t bytes,const char *text,unsigned color){
    unsigned *saved=pixels;
    memset(m,0,sizeof(*m));memset(surface,0,bytes);
    pixels=surface;DrawTextMediumLiteralWin(0,0,text,color);pixels=saved;
    m->color=color;
    for(int y=0;y<renderH;y++)for(int x=0;x<renderW;x++)if(surface[y*renderW+x]==color){
        if(m->count>=(int)(sizeof(m->offset)/sizeof(m->offset[0])))return 1;
        m->offset[m->count++]=y*renderW+x;
        if(x>m->maxX)m->maxX=x;
        if(y>m->maxY)m->maxY=y;
    }
    CK(m->count>10 && m->maxX+1<renderW && m->maxY+1<renderH);
    return 0;
}
static int rescue_mask_visible(const RescueMask *m){
    for(int y=renderH/3;y<renderH-m->maxY;y++)for(int x=renderW/2;x<renderW-m->maxX;x++){
        const unsigned *from=pixels+y*renderW+x;
        int k=0;
        for(;k<m->count && from[m->offset[k]]==m->color;k++);
        if(k==m->count){
            int fg=0;
            for(int row=0;row<=m->maxY;row++)for(int col=0;col<=m->maxX;col++)
                fg+=from[row*renderW+col]==m->color;
            if(fg==m->count)return 1;
        }
    }
    return 0;
}
static int rescue_stress_glyphs(int width,int height,int lang){
    const int zh=lang==LANG_ZH;
    const char *const text[7]={zh?"确认救急":"CONFIRM RESCUE","100",zh?"携带金币":"CARRIED GOLD",
                              zh?"救急成功":"RESCUE USED","-100",zh?"已扣携带金币":"CARRIED GOLD SPENT",
                              zh?"银行余额未变":"BANK UNCHANGED"};
    RescueMask mask[7];Plan20RescueCard card;
    init();g_lang=lang;winW=width;winH=height;hudDetail=2;vignetteOn=1;InitPixels();
    CK(pixels && renderW>0 && renderH>0);
    const size_t bytes=(size_t)renderW*renderH*sizeof(*pixels);
    unsigned *scratch=malloc(bytes);CK(scratch);

    sanity=2;ThreatTierRestore(currentLevel,3,0);
    ScavengerReset();ClearFx();ApplyFx(FX_SLOW,.30f/.45f,120);
    monHunters[0].active=1;monHunters[0].state=1;
    CK(MonsterChaseActive() && FxStrength(FX_SLOW)>0);
    /* Title ink belongs to the established threat tier, not the preceding fixture. */
    const unsigned color[7]={UI_GOLD,UI_INK_TITLE,UI_INK_TITLE,
                             0x0092dcb3u,UI_INK_TITLE,UI_INK_TITLE,UI_INK_TITLE};
    for(int i=0;i<7;i++)CK(!rescue_mask(mask+i,scratch,bytes,text[i],color[i]));
    free(scratch);
    for(int phase=0;phase<2;phase++){
        unsigned now=PlatTicksMs();
        CK(Plan20RescuePress(now,0));
        CK(Plan20GetRescueCard(now,&card) && card.kind==(phase?P20_RESCUE_USED:P20_RESCUE_CONFIRM));
        for(int frame=0;frame<8;frame++){
            int dreamPixels=0;
            g_timeSec=frame*.23+phase*2.0;
            UiLayoutBegin();memset(pixels,0,bytes);
            UiDreamFrame();
            for(size_t p=0;p<bytes/sizeof(*pixels);p++)dreamPixels+=pixels[p]!=0;
            CK(dreamPixels>100);
            DrawHUD();UiDecayFrame();DrawPickupToast();
            for(int i=(phase?3:0);i<(phase?7:3);i++){
                int complete=rescue_mask_visible(mask+i);
                if(!complete)fprintf(stderr,"Rescue mask missing: %dx%d lang=%d phase=%d frame=%d text=%s\n",
                                     width,height,lang,phase,frame,text[i]);
                CK(complete);
            }
        }
    }
    CK(carryGold==1900 && bankGold==3000 && sanity==17);
    monHunters[0].active=0;g_timeSec=0;ClearFx();return 0;
}

static int rescue_native_chord(void){
    const int prior=g_bindings[ACT_MOVE_LEFT];
    Plan20RescueCard p;
    init();LoopClearInputEdges();
    /* An unbound F8 works alone; Shift is unrelated in that profile. */
    CanityKeyDown(P20_RESCUE_KEY,0);CanityKeyUp(P20_RESCUE_KEY);
    CK(Plan20GetRescueCard(PlatTicksMs(),&p) && p.kind==P20_RESCUE_CONFIRM);
    CanityKeyDown(VK_SHIFT,0);CanityKeyUp(VK_SHIFT);
    CK(!Plan20GetRescueCard(PlatTicksMs(),&p) && WalletRun()==2000);
    g_bindings[ACT_MOVE_LEFT]=P20_RESCUE_KEY;
    CanityKeyDown(P20_RESCUE_KEY,0);CanityKeyUp(P20_RESCUE_KEY);
    CK(!Plan20GetRescueCard(PlatTicksMs(),&p));
    /* Drop focus during a quote, then reopen it. Neither focus loss nor an
     * unrelated movement key can confirm or preserve a pending purchase. */
    CanityKeyDown(VK_SHIFT,0);CanityKeyDown(P20_RESCUE_KEY,0);
    CK(Plan20GetRescueCard(PlatTicksMs(),&p) && p.kind==P20_RESCUE_CONFIRM);
    WindowProc(NULL,WM_KILLFOCUS,0,0);
    CK(!Plan20GetRescueCard(PlatTicksMs(),&p) && WalletRun()==2000);
    CanityKeyDown(VK_SHIFT,0);CanityKeyDown(P20_RESCUE_KEY,0);
    CanityKeyDown('W',0);CanityKeyUp('W');CanityKeyUp(P20_RESCUE_KEY);CanityKeyUp(VK_SHIFT);
    CK(!Plan20GetRescueCard(PlatTicksMs(),&p) && WalletRun()==2000);
    CanityKeyDown(VK_SHIFT,0);CanityKeyDown(P20_RESCUE_KEY,0);
    CanityKeyDown(P20_RESCUE_KEY,1);
    CK(WalletRun()==2000 && Plan20GetRescueCard(PlatTicksMs(),&p) && p.kind==P20_RESCUE_CONFIRM);
    CanityKeyUp(P20_RESCUE_KEY);CanityKeyUp(VK_SHIFT);
    /* Release both keys and press the entire advertised chord again. */
    CanityKeyDown(VK_SHIFT,0);
    CK(Plan20GetRescueCard(PlatTicksMs(),&p) && p.kind==P20_RESCUE_CONFIRM);
    CanityKeyDown(P20_RESCUE_KEY,0);
    CK(WalletRun()==1900 && WalletBank()==3000 && sanity==25);
    CK(Plan20GetRescueCard(PlatTicksMs(),&p) && p.kind==P20_RESCUE_USED);
    CanityKeyUp(P20_RESCUE_KEY);CanityKeyUp(VK_SHIFT);
    g_bindings[ACT_MOVE_LEFT]=prior;return 0;
}

static int rescue_presentations(void){
    Plan20RescueCard card;
    unsigned first=UINT_MAX-500u;
    init();CK(!Plan20GetRescueCard(first,&card) && card.kind==P20_RESCUE_NONE);
    CK(Plan20RescuePress(first,0));
    CK(Plan20GetRescueCard(first+100,&card) && card.kind==P20_RESCUE_CONFIRM &&
       card.cost==100 && card.gain==15 && card.remainingMs==1900);
    CK(Plan20GetRescueCard(first+2000,&card) && card.kind==P20_RESCUE_CONFIRM && !card.remainingMs);
    CK(!Plan20GetRescueCard(first+2001,&card) && card.kind==P20_RESCUE_NONE);
    CK(carryGold==2000 && bankGold==3000 && sanity==10);
    CK(Plan20RescuePress(first+2001,0));CK(carryGold==2000 && sanity==10);
    Plan20CancelRescueQuote();CK(!Plan20GetRescueCard(first+2002,&card));
    CK(Plan20RescuePress(first+2002,0));CK(Plan20RescuePress(first+4002,0));
    CK(Plan20GetRescueCard(first+4002,&card) && card.kind==P20_RESCUE_USED);
    CK(carryGold==1900 && bankGold==3000 && sanity==25);
    CK(!Plan20GetRescueCard(first+6100,&card));
    CK(Plan20RescuePress(first+6200,0));CK(Plan20GetRescueCard(first+6200,&card) && card.kind==P20_RESCUE_FLOOR_USED);
    CK(carryGold==1900 && bankGold==3000);
    PrototypeRestore(NULL);CK(!Plan20GetRescueCard(first+6201,&card));
    init();sanity=30;CK(Plan20RescuePress(9000,0));
    CK(Plan20GetRescueCard(9000,&card) && card.kind==P20_RESCUE_LOW_SANITY);
    sanity=29;carryGold=99;CK(Plan20RescuePress(9100,0));
    CK(Plan20GetRescueCard(9100,&card) && card.kind==P20_RESCUE_NEED_GOLD);
    CK(carryGold==99 && bankGold==3000 && sanity==29);
    for(int lng=0;lng<2;lng++){
        CK(!rescue_frame(800,600,lng?LANG_ZH:LANG_EN));
        CK(!rescue_frame(1500,800,lng?LANG_ZH:LANG_EN));
        CK(!rescue_stress_glyphs(800,600,lng?LANG_ZH:LANG_EN));
        CK(!rescue_stress_glyphs(1503,804,lng?LANG_ZH:LANG_EN));
    }
    CK(!rescue_native_chord());
    return 0;
}
/* Both isolated Warden arms drive the same spawn, failed chase and return.
 * The timing probe stays out of the cue radius; the separate close pass tests
 * actually exercise pushback and a delayed approach inside the opening. */
static int warden_block_fixture(void) {
    currentLevel=10; ThreatTierRestore(currentLevel,2,0);
    breakerOpen=breaker.active=1; exitX=exitY=12.5f; hiddenIn=-1;
    memset(worldMap,0,sizeof(worldMap));
    WardenReset(); WardenSpawnIfPowered(); CK(WardenActive());
    /* Model a sustained, audible walk, not speed alone. The production
     * footstep path applies the normal hearing radius and no stepped sound
     * is emitted during the stationary escape below. */
    const float dt=.025f;
    float untilFootstep=0;
    for(int t=0;t<240 && !WardenChasing();t++){
        posX=WardenX()+3.f; posY=WardenY(); playerMoveSpeedNow=1.f;
        if(untilFootstep<=0){
            MakeActionNoise(posX,posY,WALK_NOISE_RADIUS,NOISE_WALK);
            untilFootstep+=WALK_NOISE_INTERVAL;
        }
        UpdateWarden(dt);
        untilFootstep-=dt;
    }
    CK(WardenChasing());
    for(int t=0;t<2400 && !WardenBlocking();t++){
        posX=25.5f; posY=15.5f; playerMoveSpeedNow=0; UpdateWarden(.025f);
    }
    CK(WardenBlocking());
    return 0;
}

static int warden_window_measure(int treatment) {
    const float dt=1.0f/32;
    int watched=0, open=0, intervals=0, priorOpen=0;
    CK(!warden_block_fixture());
    posX=exitX+14; posY=exitY; pickupMsg=NULL; pickupMsgTimer=0;
    while(WardenWatching() && watched<32*25) {
        int pass=!WardenBlocking();
        if(pass) { ++open; if(!priorOpen) ++intervals; }
        priorOpen=pass; ++watched; UpdateWarden(dt);
    }
    CK(!WardenWatching() && !pickupMsg);
    CK(watched==20*32 && open==(treatment?3*32:0) && intervals==treatment);
    printf("Warden III: watches %.2fs; contiguous passage %.2fs; blocked %.2fs\n",
           watched/32.0,open/32.0,(watched-open)/32.0);
    return 0;
}

/* The off and mimic arms run all conditions in separate processes/profiles.
 * Check cue text, not whether audio hardware played a sound. */
static int mimic_cue_matrix(int treatment) {
    enum { CUE_READY, CUE_AWAY, CUE_WALL, CUE_FAR, CUE_NO_BREATH, CUE_HIDING, CUE_TIER_II, CUE_DAILY, CUE_OCCUPIED, CUE_CASES };
    static const char *const earlierNotice="Existing notice";
    int cues=0, caught=bestiaryCaught[BST_ID_MIMIC], escaped=bestiaryEscapes[BST_ID_MIMIC];
    int funds=carryGold, bank=bankGold, rewards=mimicsEscapedThisRun;
    float san=sanity;
    int prevLevel=currentLevel, prevLang=g_lang;
    currentLevel=MonsterMinimumFloor(SPAWN_MIMIC); g_lang=LANG_EN;
    CK(Plan20PrototypeEnabled(P20_MIMIC_CUE)==treatment);
    for(int row=0;row<CUE_CASES;row++){
        posX=posY=12.5f; dirX=row==CUE_AWAY?-1:1; dirY=0;
        hiddenIn=row==CUE_HIDING?0:-1; dailyMode=row==CUE_DAILY;
        ThreatTierRestore(currentLevel,row==CUE_TIER_II?1:0,0);
        memset(worldMap,0,sizeof(worldMap));
        if(row==CUE_WALL)worldMap[12][13]=1;
        MimicReset(); mimicCount=1;
        mimics[0]=(Mimic){.state=MIM_DISGUISED,.x=posX+(row==CUE_WALL?2:row==CUE_FAR?3:1),
                          .y=posY,.containerIdx=0,.breathPh=row==CUE_NO_BREATH?5.7f:6.27f};
        containers[0].active=containers[0].mimicHost=1; containers[0].mimicShell=0;
        pickupMsg=row==CUE_OCCUPIED?earlierNotice:NULL; pickupMsgTimer=row==CUE_OCCUPIED?1.f:0;
        CK(!Blocked(mimics[0].x,mimics[0].y));
        if(row==CUE_WALL)CK(!HasLOS(posX,posY,mimics[0].x,mimics[0].y));
        MimicTick(.02f);
        if(row==CUE_READY && treatment){
            CK(pickupMsg && strstr(pickupMsg,"latch") && fabsf(pickupMsgTimer-1.2f)<.001f);
            ++cues;
        }else if(row==CUE_OCCUPIED)CK(pickupMsg==earlierNotice && pickupMsgTimer==1.f);
        else CK(!pickupMsg && pickupMsgTimer==0);
        CK(mimics[0].state==MIM_DISGUISED && !mimics[0].marked && containers[0].mimicHost &&
           !containers[0].mimicShell && sanity==san && carryGold==funds && bankGold==bank &&
           bestiaryCaught[BST_ID_MIMIC]==caught && bestiaryEscapes[BST_ID_MIMIC]==escaped &&
           mimicsEscapedThisRun==rewards);
    }
    printf("Mimic cue: %d/%d textual tells; no reveal, gold, sanity or encounter credit changes\n",cues,CUE_CASES);
    MimicReset(); hiddenIn=-1; dailyMode=0; dirX=1;
    currentLevel=prevLevel; g_lang=prevLang;
    ThreatTierRestore(currentLevel,0,0);
    pickupMsg=NULL; pickupMsgTimer=0;
    return 0;
}

static int cases(const char *mode){
    PrototypeWire w; const int exp=!strcmp(mode,"rescue"),off=!strcmp(mode,"off") || !strcmp(mode,"mismatch");
    init();
    if(!strcmp(mode,"off"))CK(!mimic_cue_matrix(0));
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
        /* The exact bank identity below isolates the settlement and sealed
           bill. Prior milestone claims belong to this synthetic profile;
           regular gameplay continues to check and credit new milestones. */
        InitAchievements();
        for(int i=0;i<ACH_COUNT;i++){
            g_achievements[i].unlocked=1;
            g_achievements[i].progress=kAchDefs[i].target;
        }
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
        CK(!BankSettlementPending());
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
        CK(fabsf(FxStrength(FX_SLOW)-.2f)<.0001f);
        if(exp)CK(!rescue_presentations());
        return 0;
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
        CK(!warden_window_measure(treatment));
        CK(!warden_block_fixture());
        posX=exitX;posY=exitY;UpdateWarden(.025f);
        CK(posX!=exitX || posY!=exitY); /* Both arms really repel before the opening. */
        /* Spend the first open tick outside the cue radius, then approach
         * with line of sight. The same brief opening must remain readable. */
        pickupMsg=NULL;pickupMsgTimer=0;g_lang=LANG_EN;
        for(int t=0;t<1100 && WardenBlocking();t++){
            posX=exitX+14;posY=exitY;UpdateWarden(.025f);
        }
        if(treatment){
            CK(WardenWatching() && !WardenBlocking() && !pickupMsg);
            posX=exitX+3;posY=exitY;
            CK(HasLOS(posX,posY,WardenX(),WardenY()));
            UpdateWarden(.025f);
            CK(pickupMsg && strstr(pickupMsg,"pass now") && pickupMsgTimer>0);
            float hold=pickupMsgTimer;
            pickupMsg=NULL;pickupMsgTimer=0;UpdateWarden(.025f);
            CK(!pickupMsg && !pickupMsgTimer && hold<=1.6f);
        }else CK(!pickupMsg);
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
        CK(!mimic_cue_matrix(1));
        float san;

        /* A wrench reveal is free; the following real chase catch is not
         * an escape. Still keep the dropped shell and original penalties. */
        int caught=bestiaryCaught[BST_ID_MIMIC],escaped=bestiaryEscapes[BST_ID_MIMIC];
        sanity=90;bottles=flares=1;mimicsEscapedThisRun=0;
        containers[0].active=1;containers[0].mimicHost=1;containers[0].mimicShell=0;
        mimicCount=1;
        mimics[0]=(Mimic){.state=MIM_DISGUISED,.x=posX+.5f,.y=posY,.containerIdx=0};
        CK(MimicWrenchSweep(posX,posY,0.f,1.f) && mimics[0].state==MIM_ANGRY && sanity==90);
        MimicTick(.02f);
        CK(mimics[0].state==MIM_GONE && sanity<90 && !bottles && !flares);
        CK(bestiaryCaught[BST_ID_MIMIC]==caught+1 && bestiaryEscapes[BST_ID_MIMIC]==escaped &&
           !mimicsEscapedThisRun && containers[0].mimicShell && !containers[0].mimicHost);
        /* A chest bite already paid one catch credit. Another hit in that
         * same pursuit must not also increment it, or award an escape. */
        MimicReset();mimicCount=1;sanity=90;
        mimics[0]=(Mimic){.state=MIM_DISGUISED,.x=posX+.5f,.y=posY,.containerIdx=0};
        containers[0].mimicHost=1;containers[0].mimicShell=0;
        CK(MimicOnSearchStep(0,MIM_REVEAL_PCT) && mimics[0].state==MIM_ANGRY && sanity==65);
        CK(bestiaryCaught[BST_ID_MIMIC]==caught+2);
        MimicTick(.02f);
        CK(mimics[0].state==MIM_GONE && sanity<65);
        CK(bestiaryCaught[BST_ID_MIMIC]==caught+2 && bestiaryEscapes[BST_ID_MIMIC]==escaped &&
           !mimicsEscapedThisRun && containers[0].mimicShell);
        /* A genuine breakaway still unlocks progress, score bonus, and shell. */
        MimicReset();mimicCount=1;
        mimics[0]=(Mimic){.state=MIM_ANGRY,.x=posX+MIM_LOSE_DIST+.5f,.y=posY,.containerIdx=0};
        containers[0].mimicHost=1;containers[0].mimicShell=0;
        san=sanity;bottles=flares=1;MimicTick(.02f);
        CK(mimics[0].state==MIM_GONE && sanity==san && bottles==1 && flares==1);
        CK(bestiaryCaught[BST_ID_MIMIC]==caught+2 && bestiaryEscapes[BST_ID_MIMIC]==escaped+1 &&
           mimicsEscapedThisRun==1 && containers[0].mimicShell && !containers[0].mimicHost);
        return 0;
    }
    return 1;
}
int main(int argc,char **argv){if(argc!=2 || !getenv("CANITY_DATA_DIR"))return 2;
    if(cases(argv[1]))return 1;
    printf("%s: %d checks passed\n",argv[1],count);return 0;}
