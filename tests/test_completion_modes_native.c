/* Completion-candidate modes: actual menu/input/tick/save entry points.
 * The headless harness injects dates and legal world positions, not completion
 * bits, actor chase targets, mission state, payouts, or save receipts. */
#include "present_api.h"
#include "campaign_ops.h"
#include "entity.h"
#include "player_tick.h"
#include "daily_candidate.h"
#include "map_rooms.h"
#include "tactical_tools.h"
#include "spider.h"
#include "neutral.h"
#include "mimic.h"
#include "wrench.h"
#include "run_stats.h"
#include "plat.h"
#define main rc5_completion_base_not_run
#include "test_rc5_256_native.c"
#undef main

static unsigned testDay;
unsigned __real_DailySeedToday(void);
unsigned __wrap_DailySeedToday(void){return testDay?testDay:__real_DailySeedToday();}
int __wrap_PlatFocused(void){return 1;}
int __wrap_PlatMinimized(void){return 0;}
void __wrap_PlatShowCursor(int visible){(void)visible;}
int __wrap_PlatKeyDown(int vk){return (unsigned)vk<256 && keys[vk];}

static void tap(int vk){CanityKeyDown(vk,0);CanityKeyUp(vk);}
static void playTap(int vk){
    CanityKeyDown(vk,0);Update(.025f);CanityKeyUp(vk);Update(.025f);
}
static void menu(void){
    currentState=STATE_MAIN_MENU;runInProgress=0;hasSave=SaveHasPendingRun();
    while(MainMenuBack()){}
    menuSelection=0;LoopClearInputEdges();
}
static void skipFilm(void){
    if(ProtocolCinematicActive())tap(VK_SPACE);
    Update(.02f);
}
static int enterStory(int row){
    menu();menuSelection=!!hasSave;tap(VK_RETURN);
    int count=MainMenuCount();
    RC5_CHECK(count==((protocolProfile.endings&PROTOCOL_STORY_COMPLETE)?9:3),
              "Story menu offers two experiences; six chapter replays only after full completion");
    if(row>=count-1)return 0;
    menuSelection=row;tap(VK_RETURN);
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    RC5_CHECK(currentState==STATE_PLAYING && ProtocolStoryActive() && ProtocolCinematicActive(),
              "real story-menu selection starts an actual cinematic and chapter");
    skipFilm();
    RC5_CHECK(!ProtocolCinematicActive(),"intro can be skipped through normal input");
    return currentState==STATE_PLAYING && ProtocolStoryActive();
}
static int hcount(void){int n=0;for(int i=0;i<MON_HUNTER_MAX;i++)n+=!!monHunters[i].active;return n;}
static int lcount(void){int n=0;for(int i=0;i<LIGHTBEAST_MAX;i++)n+=!!lightBeasts[i].active;return n;}
static void pauseResume(int story,int survival,int replay){
    /* All pending runs already have a real checkpoint. Reopen file from main menu. */
    SaveGame();RC5_CHECK(g_saveState==1 && SaveHasPendingRun(),"run checkpoint persisted");
    RC5_CHECK(SavePendingStory()==story && SavePendingStorySurvival()==survival,
              "pending-save story identity and selected experience visible");
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;
    RC5_CHECK(LoadSettings() && SaveHasPendingRun(),"cold profile reload sees checkpoint");
    menu();tap(VK_RETURN);
    RC5_CHECK(currentState==STATE_PLAYING && protocolRun.story==story &&
              ProtocolStorySurvival()==survival && ProtocolStoryReplay()==replay,
              "actual Continue retains experience, chapter, replay flag");
    skipFilm();
}
static int stationInput(int id){
    float x,y;if(!ProtocolProp(id,&x,&y))return 0;
    /* Match the existing peaceful mission specification: stand one cell
       to the west, face the station, hit the ordinary interact binding. */
    posX=x-1.f;posY=y;dirX=1;dirY=0;planeX=0;planeY=.66f;Update(.025f);
    if(ProtocolNearestDevice()!=id){printf("story station %d hover=%d chapter=%d\n",id,ProtocolNearestDevice(),protocolRun.story);return 0;}
    playTap(g_bindings[ACT_INTERACT]);return 1;
}
static int storyChapter(int chapter,int survival,int replay,int resumeFirst){
    RC5_CHECK(protocolRun.story==chapter && currentLevel==chapter && protocolRun.role==chapter &&
              ProtocolStorySurvival()==survival && ProtocolStoryReplay()==replay &&
              ProtocolPeacefulStory()==!survival,"correct chapter, role and story experience");
    RC5_CHECK(!ProtocolExitReady(),"new chapter cannot immediately evacuate");
    RC5_CHECK(!CollectorActive()&&!ScavengerActive()&&!SpiderActive()&&!mimicCount,
              "story excludes procedural encounter pools");
    RC5_CHECK(hcount()==(survival && chapter>1) && lcount()==0 && !WardenActive(),
              "peaceful no enemies; survival chapter II/III actual listener exists");
    if(survival){
        RC5_CHECK(battery<BatteryMax() && sanity<SanityMax(),"survival starts with finite reduced reserves");
        float s=sanity,b=battery;Update(.08f);
        RC5_CHECK(sanity<s || battery<b,"live survival resource drain is enabled");
    }else{
        float s=sanity,b=battery;Update(.08f);
        RC5_CHECK(sanity==s && battery==b,"narrative still does not lose baseline reserves");
    }
    if(resumeFirst){pauseResume(chapter,survival,replay);
        RC5_CHECK(!ProtocolExitReady(),"cold entry did not skip chapter objective");}
    float x,y,sig;
    RC5_CHECK(stationInput(PROTOCOL_EVIDENCE) && !ProtocolTrialVisual(&x,&y,&sig),
              "normal interact cannot start an unread-record station");
    if(!stationInput(PROTOCOL_RELAY))return 0;
    if(survival && chapter==1)RC5_CHECK(lcount()==1,"first record awakens actual light hunter");
    if(!stationInput(PROTOCOL_EVIDENCE))return 0;
    RC5_CHECK(ProtocolTrialVisual(&x,&y,&sig),"record and station interact start live trial");
    if(chapter==3)for(int i=0;i<64 && currentState==STATE_PLAYING;i++)Update(.05f);
    playTap(g_bindings[ACT_DECOY]);
    for(int i=0;i<130 && currentState==STATE_PLAYING && !(protocolRun.flags&PROTOCOL_MISSION_SOLVED);i++)Update(.05f);
    RC5_CHECK((protocolRun.flags&PROTOCOL_MISSION_SOLVED) && !ProtocolExitReady(),
              "real role ability and timed station solve, terminal still required");
    if(!(protocolRun.flags&PROTOCOL_MISSION_SOLVED))return 0;
    if(survival && chapter==3)RC5_CHECK(WardenActive(),"third-chapter powered shutter wakes real gatekeeper");
    if(!stationInput(PROTOCOL_TERMINAL))return 0;
    RC5_CHECK(ProtocolExitReady(),"read real terminal unlocks evacuation");
    posX=exitX;posY=exitY;
    for(int i=0;i<100 && currentState==STATE_PLAYING && currentLevel==chapter;i++)Update(.05f);
    int final=replay||chapter==3;
    RC5_CHECK(final?(gameWon && currentState==STATE_GAMEOVER):(currentLevel==chapter+1 && currentState==STATE_PLAYING),
              "walking into powered gate advances whole story or settles single replay");
    skipFilm();
    return final?gameWon && currentState==STATE_GAMEOVER:currentLevel==chapter+1 && currentState==STATE_PLAYING;
}
static void story(void){
    if(!STORY_ENABLED_P6){
        menu();
        RC5_CHECK(MainMenuCount()==8+!!hasSave,"story row removed");
        for(int i=0;i<9;i++){
            LoopQueueStart(START_STORY,i);StartGame();
            RC5_CHECK(currentState==STATE_MAIN_MENU&&!ProtocolCinematicActive()&&!LoopRunReplacementPending(),"retired story and replay refused");
        }
        return;
    }
    int initial=WalletBank();
    for(int survival=0;survival<=1;survival++){
        int before=WalletBank();
        if(!enterStory(survival))return;
        for(int ch=1;ch<=3;ch++)if(!storyChapter(ch,survival,0,ch==1))return;
        RC5_CHECK(protocolProfile.endings&PROTOCOL_STORY_COMPLETE,"completed real campaign records shared B-17 ending");
        RC5_CHECK(survival?lastRunKept==0:lastRunKept>=610 && lastRunKept<=720,
                  "first completed experience pays capped permanent grant; second shares receipt");
        RC5_CHECK(survival?WalletBank()==before:WalletBank()>=initial+610,
                  "second experience cannot repeat story settlement");
        int prior=WalletBank();skipFilm();tap(VK_RETURN);
        if(ProtocolFreeRoleReward() && currentState==STATE_MAIN_MENU)tap(VK_RETURN);
        RC5_CHECK(WalletBank()==prior,"completion reward role selection cannot mint extra money");
    }
    for(int survival=0;survival<=1;survival++)for(int ch=1;ch<=3;ch++){
        int before=WalletBank();unsigned profile=protocolProfile.endings,roles=protocolProfile.unlocked;
        if(!enterStory(2+3*survival+ch-1))return;
        if(!storyChapter(ch,survival,1,1))return;
        RC5_CHECK(lastRunKept==0 && WalletBank()==before && protocolProfile.endings==profile &&
                  protocolProfile.unlocked==roles,"replay settles no permanent cash, unlock or ending reward");
    }
}
static unsigned dayFor(SysDailyTemplate tpl,unsigned start){
    for(unsigned d=start;d<=20261231u;d++)if(Sys256DailyTemplateForDate(d)==tpl)return d;
    for(unsigned d=20270101u;d<=20270131u;d++)if(Sys256DailyTemplateForDate(d)==tpl)return d;
    return 0;
}
static int dailyMenu(SysDailyTemplate tpl,unsigned day){
    testDay=day;menu();menuSelection=6+!!hasSave;tap(VK_RETURN);
    menuSelection=0;tap(VK_RETURN);
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    RC5_CHECK(currentState==STATE_PLAYING && dailyMode && (unsigned)dailySeed==day &&
              Sys256DailyActive(tpl),"real More > Daily confirms seeded template");
    return currentState==STATE_PLAYING && dailyMode && Sys256DailyActive(tpl);
}
static int zone(int dark,float *x,float *y){
    for(int yy=1;yy<MAP_HEIGHT-1;yy++)for(int xx=1;xx<MAP_WIDTH-1;xx++){
        float a=xx+.5f,b=yy+.5f;
        if(!Blocked(a,b) && DailyPowerLostAt(a,b)==dark && (!Hunter0()->active||Dist2(a,b,Hunter0()->x,Hunter0()->y)>36)){
            *x=a;*y=b;return 1;
        }
    }
    return 0;
}
static void daily(void){
    unsigned day=dayFor(DAILY_TPL_DEEP_DARK,20261201u);
    if(!day||!dailyMenu(DAILY_TPL_DEEP_DARK,day))return;
    if(DailyForbidLight()){
        day=dayFor(DAILY_TPL_DEEP_DARK,day+1);
        if(!day||!dailyMenu(DAILY_TPL_DEEP_DARK,day))return;
    }
    float lx,ly,dx,dy;
    RC5_CHECK(zone(0,&lx,&ly)&&zone(1,&dx,&dy),"deep darkness contains lit and power-lost walkable cells");
    if(!zone(0,&lx,&ly)||!zone(1,&dx,&dy))return;
    if(flashlightOn)playTap(g_bindings[ACT_FLASHLIGHT]);
    RC5_CHECK(!flashlightOn,"ordinary light key toggles flashlight off");
    posX=lx;posY=ly;float old=sanity;PlayerTickVitals(1,0);float normal=old-sanity;
    posX=dx;posY=dy;old=sanity;PlayerTickVitals(1,0);float dark=old-sanity;
    printf("deep darkness sanity actual tick lit=%f dark=%f\n",(double)normal,(double)dark);
    RC5_CHECK(normal>0 && fabsf(dark/normal-1.25f)<.025f,"actual sanity tick is 25% harsher in dark district");
    playTap(g_bindings[ACT_FLASHLIGHT]);RC5_CHECK(flashlightOn,"portable beam can be used in deep darkness");
    posX=lx;posY=ly;old=battery;PlayerTickBattery(1);normal=old-battery;
    posX=dx;posY=dy;old=battery;PlayerTickBattery(1);dark=old-battery;
    printf("deep darkness battery actual tick lit=%f dark=%f\n",(double)normal,(double)dark);
    RC5_CHECK(normal>0 && fabsf(dark/normal-1.15f)<.025f,"actual battery tick is 15% harsher in dark district");
    DailyCandidateWire a;DailyCandidateCapture(&a);SaveGame();
    RC5_CHECK(g_saveState==1 && SaveHasPendingRun(),"daily checkpoint saved");
    ++testDay;ResetRunModeFlags();currentState=STATE_MAIN_MENU;LoadSettings();menu();tap(VK_RETURN);
    DailyCandidateWire b;DailyCandidateCapture(&b);
    RC5_CHECK(dailyMode && (unsigned)dailySeed==day && Sys256DailyActive(DAILY_TPL_DEEP_DARK) &&
              a.day==b.day && a.map==b.map && a.sim==b.sim,"date changed but resumed challenge retains exact pinned RNG streams");
    day=dayFor(DAILY_TPL_LONE_CORRIDOR,20261201u);
    if(!day||!dailyMenu(DAILY_TPL_LONE_CORRIDOR,day))return;
    /* Depth fixture, not a completion: exercise actual generation at later floors
       where the ordinary light-beast, Warden and collector pools are eligible. */
    for(int floor=1;floor<=6;floor+=5){
        if(floor!=1){currentLevel=floor;GenerateLevel();}
        RC5_CHECK(hcount()==1 && lcount()==0 && !SpiderActive() && !ScavengerActive() &&
                  !CollectorActive() && !NeutralCount() && !WardenActive(),"solitary template actually generates just one hunter");
        RC5_CHECK(fabsf(DailyMonsterSpeedMul()-1.18f)<.001f && Hunter0()->speed>0,"solitary speed modifier and live actor");
    }
    day=dayFor(DAILY_TPL_MECH_FAULT,20261201u);
    if(!day||!dailyMenu(DAILY_TPL_MECH_FAULT,day))return;
    RC5_CHECK(DailyForbidWrench() && tactical.inventory[TOOL_SOLVENT]>0 && tactical.inventory[TOOL_JAMMER]>0 &&
              smokeBombs>0 && gluePots>0 && echoBolts>0,"mechanical fault loans counterplay tools at actual start");
    float swing=wrenchSwingT,st=stamina,cd=wrenchCd;
    playTap(g_bindings[ACT_CANCEL_CHARGE]);
    RC5_CHECK(wrenchSwingT<=swing && wrenchCd<=cd && stamina>=st-.01f,"actual wrench input does not start prohibited swing");
    day=dayFor(DAILY_TPL_SPIDER_WEEK,20261201u);
    if(day&&dailyMenu(DAILY_TPL_SPIDER_WEEK,day))
        RC5_CHECK(tactical.inventory[TOOL_SOLVENT]>0,"spider week grants solvent at actual entry");
    testDay=0;
}

static int missionProp(int op){
    for(int i=0;i<roomPropCount;i++)if(CampaignOpAtProp(i)==op)return i;
    return -1;
}
static int power(void){
    int vk=g_bindings[ACT_INTERACT];posX=breaker.x;posY=breaker.y;
    fusesHeld=fusesNeeded; /* isolate the real held breaker from collection route */
    CanityKeyDown(vk,0);
    for(int i=0;i<130 && !breakerOpen && currentState==STATE_PLAYING;i++)Update(.04f);
    CanityKeyUp(vk);Update(.025f);
    return breakerOpen;
}
static int holdOp(int prop){
    if(prop<0)return 0;
    int vk=g_bindings[ACT_INTERACT];posX=roomProps[prop].x;posY=roomProps[prop].y;
    Update(.025f);CanityKeyDown(vk,0);
    for(int i=0;i<145 && roomProps[prop].searched==0 && currentState==STATE_PLAYING;i++)Update(.04f);
    CanityKeyUp(vk);Update(.025f);
    return roomProps[prop].searched;
}
static void campaignPending(void){
    menu();menuSelection=6+!!hasSave;tap(VK_RETURN);
    menuSelection=2;tap(VK_RETURN);
    RC5_CHECK(currentState==STATE_BANK && bankCarryPct==0,"campaign consent");tap(VK_RETURN);
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    RC5_CHECK(campaignMode && campaignStage==0 && CampaignOpsPresent(),
              "actual campaign menu enters blackbox relay");
    if(!campaignMode || campaignStage!=0)return;
    RC5_CHECK(power(),"campaign breaker powered by actual held input");
    int main0=missionProp(0),main1=missionProp(1),optional=missionProp(2),hidden=missionProp(3);
    if(main0<0||main1<0||optional<0||hidden<0){RC5_CHECK(0,"four circuit devices exist");return;}
    posX=exitX;posY=exitY;Update(.04f);
    RC5_CHECK(campaignStage==0 && !CampaignOpsExitReady() && CampaignOpsStarCount()==0,
              "powered normal exit does not bypass campaign gate");
    RC5_CHECK(holdOp(main0)==1 && CampaignBlackboxRelayPowered() && lcount()>0,
              "auxiliary relay completion spawns a real light hunter");
    RC5_CHECK(holdOp(main1)==1 && CampaignOpsExitReady() && CampaignOpsStarCount()==1,
              "blackbox actual primary objective opens gate independently of optional star");
    if(flashlightOn)playTap(g_bindings[ACT_FLASHLIGHT]);
    /* Position only the already-spawned optical actor for a controlled negative
       (far away) and positive (clear LOS) gameplay trial. No target/state is forced. */
    Monster *m=&lightBeasts[0];m->x=29.5f;m->y=8.5f;
    RC5_CHECK(holdOp(optional)==2 && CampaignOpsStarCount()==1,
              "beacon alone creates pending state, cannot claim tactical star");
    if(roomProps[optional].searched!=2)return;
    /* Keep the player clear and place the pursuing entity west-loop adjacent.
       Real UpdateLightBeast chooses the deployed flare on its own. */
    m->x=8.5f;m->y=27.5f;
    posX=9.5f;posY=18.5f;
    for(int i=0;i<120 && roomProps[optional].searched==2 && currentState==STATE_PLAYING;i++)Update(.05f);
    RC5_CHECK(roomProps[optional].searched==1 && CampaignOpsStarCount()==2,
              "actual live optical AI beacon target awards tactical star");
    RC5_CHECK(holdOp(hidden)==1 && CampaignOpsStarCount()==3,"hidden backup restores third star");
    SaveGame();RC5_CHECK(g_saveState==1,"circuit objective checkpoint saved");
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;LoadSettings();menu();tap(VK_RETURN);
    RC5_CHECK(campaignMode && CampaignOpsExitReady() && CampaignOpsStarCount()==3,
             "cold continue preserves independent primaries and optional condition completion");

    /* Isolated third-stage entry fixture: actual special ops constructor with
       real breaker, valves and vent interactions. */
    menu();StartCampaign(2);RC5_CHECK(currentState==STATE_BANK,"stage consent");tap(VK_RETURN);if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    RC5_CHECK(campaignMode && campaignStage==2 && CampaignOpsPresent(),"cold quarantine operation map generated");
    if(!campaignMode || campaignStage!=2)return;
    RC5_CHECK(power(),"quarantine breaker powered");
    main0=missionProp(0);main1=missionProp(1);optional=missionProp(2);hidden=missionProp(3);
    if(main0<0||main1<0||optional<0||hidden<0){RC5_CHECK(0,"four quarantine devices exist");return;}
    RC5_CHECK(holdOp(main0)==1 && holdOp(main1)==1 && CampaignOpsStarCount()==1,"actual two valve holds yield only primary star");
    RC5_CHECK(holdOp(optional)==2,"vent first creates timed smoke, not instant star");
    if(roomProps[optional].searched!=2)return;
    for(int i=0;i<60 && roomProps[optional].searched==2 && currentState==STATE_PLAYING;i++)Update(.05f);
    RC5_CHECK(PlayerInSmoke() && roomProps[optional].searched==1 && CampaignOpsStarCount()==2,
              "player actually enters active expanding steam, earns tactical star");
    RC5_CHECK(holdOp(hidden)==1 && CampaignOpsStarCount()==3,"reachable bypass supplies third star");
}
int main(void){
    LoadSettings();CanitySetRuleVersion(CANITY_RULES_256_RC1);
    story();campaignPending();daily();
    printf("completion story/campaign/daily checks=%d failures=%d\n",g_checks,g_fails);
    return !!g_fails;
}
