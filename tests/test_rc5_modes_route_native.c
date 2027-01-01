#include "airlock.h"
#include "environment_256.h"
#include "vertical258.h"
#include "present_api.h"
#include "campaign_ops.h"
#include "training_drills_256.h"
#include "predatory_256.h"
#include "monster_evolution.h"
#include "mimic.h"
#include "tactical_tools.h"
#include "entity.h"
#include "map_rooms.h"
#include "ui_menu.h"
#define main rc5_base_not_run
#include "test_rc5_256_native.c"
#undef main
static void press(int vk){CanityKeyDown(vk,0);CanityKeyUp(vk);}
static int commits;
static int draft(void){
 for(int n=0;n<8 && currentState==STATE_SKILL_PICK;n++){
   int i=0;for(;i<INRUN_CHOICES;i++)if(skillPickOptions[skillPickSel]>=0)break;else press(VK_DOWN);
   if(i==INRUN_CHOICES)return 0;
   press(VK_RETURN);commits++;
 }
 return currentState!=STATE_SKILL_PICK;
}
static void fresh(int mode,int stage){
 currentState=STATE_MAIN_MENU;runInProgress=0;LoopQueueStart(mode,stage);StartGame();
 if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
}
static void exits(int mode){
 int last=mode==START_ENDLESS?36:8;
 fresh(mode,0);
 AirNewRun(0); /* Validate retained 2.56 lift and choice flows. */
 int lifts=0,boons=0;
 for(int floor=1;floor<=last;floor++){
   if(!draft()||currentState!=STATE_PLAYING || currentLevel!=floor){printf("BLOCKED floor=%d state=%d level=%d\n",floor,currentState,currentLevel);g_fails++;break;}
   if(Sys256ClassicElevatorActive()){
     float t=runTime,b=battery,s=sanity;Update(.1f);RC5_CHECK(t==runTime && b==battery && s==sanity,"lift drain");
     keyPressed[VK_SPACE]=1;Update(.02f);RC5_CHECK(!Sys256ClassicElevatorActive()&&!keyPressed[VK_SPACE],"skip consumed");lifts++;
   }
   ReachPoweredExit();
   if(exitChoiceOpen){
     /* Inspect settlement, undo, inspect an offered boon, change selection and undo before committing. */
     exitChoiceT=.8f;press('2');RC5_CHECK(exitChoiceConfirm,"extract preview");press(VK_ESCAPE);
     int ids[3]={0};int n=Sys256EndlessOffer(floor,ids,NULL);
     exitChoiceT=.8f;press('1');
     if(n){
       RC5_CHECK(n==3 && ids[0]!=ids[1] && ids[1]!=ids[2] && ids[0]!=ids[2],"3 distinct");
       exitChoiceT=.8f;press(VK_RIGHT);press(VK_ESCAPE);
       RC5_CHECK(exitChoiceOpen && currentLevel==floor,"Cancel offer does not cross floor");
       exitChoiceT=.8f;press('1');exitChoiceT=.8f;press(VK_RIGHT);
       int old=Sys256EndlessBoonRank(ids[1]);exitChoiceT=.8f;press('1');
       RC5_CHECK(Sys256EndlessBoonRank(ids[1])==old+1,"second selected boon actually granted");boons++;
     }
     Update(.01f);
   }
 }
 if(mode==START_NORMAL){RC5_CHECK(gameWon && currentState==STATE_GAMEOVER && lifts==3,"classic eight floors/3 lifts");}
 else {RC5_CHECK(currentLevel==37 && boons==0 && !lifts,"endless F1 -> F37 without retired offers");}
 printf("route %s level=%d final_state=%d lifts=%d boon_gates=%d draft_confirm=%d\n",mode==START_ENDLESS?"endless":"classic",currentLevel,currentState,lifts,boons,commits);
}
static int pressBreaker(void){
 int vk=g_bindings[ACT_INTERACT];
 posX=breaker.x;posY=breaker.y;fusesHeld=fusesNeeded;
 for (int k=0;k<110 && !breakerOpen && currentState==STATE_PLAYING;k++){keys[vk]=1;Update(.04f);}
 keys[vk]=0;
 return breakerOpen;
}
static int reachable(int x, int y){
 int q[MAP_WIDTH*MAP_HEIGHT],seen[MAP_HEIGHT][MAP_WIDTH]={0},lo=0,hi=0;
 int sx=3,sy=18;
 if(worldMap[y][x] || worldMap[sy][sx])return 0;
 q[hi++]=sy*MAP_WIDTH+sx;seen[sy][sx]=1;
 while(lo<hi){int t=q[lo++],ax=t%MAP_WIDTH,ay=t/MAP_WIDTH;if(ax==x && ay==y)return 1;
   const int dx[]={-1,1,0,0},dy[]={0,0,-1,1};for(int k=0;k<4;k++){int xx=ax+dx[k],yy=ay+dy[k];
    if(xx>=0 && xx<MAP_WIDTH && yy>=0 && yy<MAP_HEIGHT && !worldMap[yy][xx] && !seen[yy][xx]){
     seen[yy][xx]=1;q[hi++]=yy*MAP_WIDTH+xx;}}}return 0;
}
static int clearOp(int i){
 int vk=g_bindings[ACT_INTERACT];
 int op=CampaignOpAtProp(i);
 int beacon=campaignStage==0 && op==2,vent=campaignStage==2 && op==2;
 if(beacon){
   /* The new tactical star requires a real optical AI target. Choose a
      distant initial position for the existing actor, not its target/state. */
   RC5_CHECK(lightBeasts[0].active,"relay has actually spawned optical hunter");
   if(!lightBeasts[0].active)return 0;
   if(flashlightOn){CanityKeyDown(g_bindings[ACT_FLASHLIGHT],0);Update(.025f);CanityKeyUp(g_bindings[ACT_FLASHLIGHT]);Update(.025f);}
   RC5_CHECK(!flashlightOn,"player's portable beam is off before diverting hunter");
   lightBeasts[0].x=29.5f;lightBeasts[0].y=8.5f;
 }
 posX=roomProps[i].x;posY=roomProps[i].y;
 keys[vk]=0;Update(.03f);
 for(int j=0;j<130 && roomProps[i].searched==0 && currentState==STATE_PLAYING;j++){keys[vk]=1;Update(.04f);}
 keys[vk]=0;Update(.03f);
 if(beacon || vent){
   RC5_CHECK(roomProps[i].searched==2,"deploying tactical device creates pending, not completion");
   if(roomProps[i].searched!=2)return 0;
   if(beacon){
     /* Controlled LOS fixture for the actual actor; Update chooses the
        deployed light as a target and CampaignOpsTick observes it. */
     lightBeasts[0].x=8.5f;lightBeasts[0].y=27.5f;
     posX=9.5f;posY=18.5f;
   }
   for(int j=0;j<120 && roomProps[i].searched==2 && currentState==STATE_PLAYING;j++)Update(.05f);
   RC5_CHECK(roomProps[i].searched==1,beacon?"live optical AI diverted to beacon":"player enters expanding steam to obstruct sight");
 }
 return roomProps[i].searched==1;
}
static void probeCampaign(void){
 fresh(START_CAMPAIGN,0);
 int scripted=0,pairs=0,restored=0;
 while(currentState==STATE_PLAYING && campaignMode && scripted++<12){
  int from=currentLevel,stage=campaignStage;
  RC5_CHECK(CampaignOpsPresent(),"campaign devices actually spawned");
  int ok=pressBreaker(); RC5_CHECK(ok,"real held input powers the breaker");if(!ok)break;
  posX=exitX;posY=exitY;Update(.03f);
  RC5_CHECK(currentLevel==from && campaignStage==stage && !gameWon,"powered ordinary exit cannot bypass independent primary mission");
  RC5_CHECK(!CampaignOpsExitReady() && CampaignOpsStarCount()==0,"unfinished mission cannot award stars");
  int tasks=0;
  for(int i=0;i<roomPropCount;i++){if(CampaignOpAtProp(i)<0)continue;
    int connected=reachable((int)roomProps[i].x,(int)roomProps[i].y);
    if(!connected)printf("unreachable fixture stage=%d floor=%d prop=%d xy=%.1f,%.1f\n",stage,from,i,(double)roomProps[i].x,(double)roomProps[i].y);
    RC5_CHECK(connected,"objective reachable along walkable floor");
    int done=clearOp(i);if(!done)printf("hold failed stage=%d floor=%d prop=%d hover=%d state=%d\n",stage,from,i,hoverKind,currentState);
    RC5_CHECK(done,"hold-to-inspect completes the actual operation");
    if(!done)return;
    if(!restored && stage==0){
       SaveGame();RC5_CHECK(g_saveState==1,"save midway through campaign");
       RC5_CHECK(LoadSettings() && SaveHasPendingRun(),"reload saved partially complete mission");
       ContinueRun();RC5_CHECK(campaignMode && currentLevel==from && roomProps[i].searched==1 && !CampaignOpsExitReady(),"resume remembers completed but not uncompleted objectives");
       int earned=carryGold; CampaignOpUse(i);RC5_CHECK(carryGold==earned && roomProps[i].searched==1,"no duplicate reward on repeated device");restored=1;
    }
    tasks++;
  }
  int last=(from-CampaignStartFloor(stage)+1==CampaignLayersNow());
  RC5_CHECK(CampaignOpsExitReady() && CampaignOpsStarCount()==(last?3:1),"all three stars require the physical secondary and hidden objects");
  posX=exitX;posY=exitY;for(int j=0;j<7 && currentLevel==from && currentState==STATE_PLAYING;j++)Update(.03f);
  printf("mission stage=%d floor=%d fixtures=%d stars=%d next=%d won=%d\n",stage,from,tasks,last?3:1,currentLevel,gameWon);
  RC5_CHECK(currentLevel==from+1 || gameWon,"ordinary exit actually progresses after completing objectives");
  if(last)pairs++;
  if(currentLevel==from && currentState==STATE_PLAYING)break;
 }
 RC5_CHECK(pairs==5 && restored && gameWon && currentState==STATE_GAMEOVER,"five distinct commissioned missions completed");
}
static void drills(void){
 fresh(START_NORMAL,0);
 int savedLevel=currentLevel,savedCarry=carryGold,bank=bankGold,level=difficulty,known=bestiarySeen;
 unsigned role=protocolProfile.selected,unlocked=protocolProfile.unlocked;
 SaveGame();RC5_CHECK(g_saveState==1,"ordinary save committed");
 press(VK_ESCAPE);menuSelection=2;press(VK_RETURN);
 RC5_CHECK(currentState==STATE_MAIN_MENU && SaveHasPendingRun(),"ordinary save remains pending on menu");
 menuSelection=3+!!hasSave;press(VK_RETURN);menuSelection=1;press(VK_RETURN);
 RC5_CHECK(trainingMode && !guideMode && currentState==STATE_PLAYING,"actual Menu > Training > Practice Arena");
 if(!trainingMode)return;
 int oldKey=g_bindings[ACT_MAP];
 for(int vk=VK_F6;vk<=VK_F7;vk++){
   int tier=Sys256TrainingCfg()->tierOverride,pause=Sys256TrainingCfg()->aiPaused;
   g_bindings[ACT_MAP]=vk;press(vk);
   RC5_CHECK(tier==Sys256TrainingCfg()->tierOverride && pause==Sys256TrainingCfg()->aiPaused,"rebound F6/F7 must not trigger training action");
   if(isMapOpen)press(vk);
 }
 int oldRole=protocolRun.role;
 g_bindings[ACT_MAP]=VK_F10;press(VK_F10);
 RC5_CHECK(protocolRun.role==oldRole,"rebound F10 is not taken by the practice role selector");
 if(isMapOpen)press(VK_F10);
 g_bindings[ACT_MAP]=oldKey;
 int tier=Sys256TrainingCfg()->tierOverride;press(VK_F6);
 RC5_CHECK(Sys256TrainingCfg()->tierOverride==(tier+1)%4,"F6 controls practice tier when unbound");
 for(int d=0;d<TRAIN_DRILL_COUNT;d++){
  press(VK_F9);RC5_CHECK(PracticeDrillActive256() && Sys256TrainingCfg()->activeDrill==d && PracticeDrillPrompt256()[0],"F9 selects a live practice scenario");
  int live=0;
  switch(d){
   case 0:live=Hunter0()->active && Hunter0()->speed>0;break;
   case 1:live=lightBeasts[0].active && lightBeasts[0].speed>0;break;
   case 2:live=Pred256WebPatchCount()>0 && Pred256WebSlowMul(21.5f,18.5f)<1.f;break;
   case 3:live=Pred256CollectorStashState()->active && Pred256CollectorStashState()->amount==50;break;
   case 4:live=evolution.hides[0].ttl>0 && hideSpots[0].active;break;
   case 5:live=WardenActive() && evolution.actors[EVO_WARDEN].phase==1;break;
   case 6:live=mimicCount==1 && mimics[0].state==MIM_DISGUISED && containers[mimics[0].containerIdx].mimicHost;break;
   case 7:live=Hunter0()->active && lightBeasts[0].active;break;
   case TRAIN_DRILL_CART:case TRAIN_DRILL_SHELF:case TRAIN_DRILL_FAN:{
    int kind=d==TRAIN_DRILL_CART?ENV_OBJ_MINE_CART:d==TRAIN_DRILL_SHELF?ENV_OBJ_MOVABLE_SHELF:ENV_OBJ_VENT_FAN;
    for(int j=0;j<Env256WorldObjectCount();j++){
     const EnvWorldObject *o=Env256WorldObjectAt(j);
     if(!o||!o->active||(int)o->kind!=kind||Dist2(posX,posY,o->x,o->y)>1.8f*1.8f)continue;
     live=d==TRAIN_DRILL_CART?(o->cart.mode==CART260_PARKED&&gluePots>0&&throwSelected==3):
          d==TRAIN_DRILL_SHELF?((o->p1.flags&15)!=0):(smokeBombs>0&&throwSelected==2);
    }
    break;
   }
   case TRAIN_DRILL_SEAL:{AirDoor door;live=air.enabled && !air.phase && Hunter0()->active && breakerOpen && AirGetDoor(0,&door) && Dist2(posX,posY,door.x,door.y)<9;break;}
   case TRAIN_DRILL_ATRIUM:live=!air.phase && VerticalActive() && VerticalUpper((int)posX,(int)posY) &&
       Hunter0()->active && !VerticalUpper((int)Hunter0()->x,(int)Hunter0()->y);break;
   case TRAIN_DRILL_SOUND_FIELD:live=!air.phase && !VerticalActive() && Hunter0()->active && bottles>0 && throwSelected==1;break;
  }
  if(!live)fprintf(stderr,"missing drill state d=%d\n",d);
  RC5_CHECK(live,"real actor, web, cache, or cover trace exists in selected drill");
  int before=protocolRun.role;press(VK_F10);
  RC5_CHECK(protocolRun.role==(before+1)%4 && protocolProfile.selected==role && protocolProfile.unlocked==unlocked,"role switch is simulation only");
  for(int k=0;k<TOOL_COUNT;k++)RC5_CHECK(tactical.inventory[k]==ToolCapacity(k),"training tools loaned without purchases");
  press(VK_F7);RC5_CHECK(Sys256TrainingCfg()->aiPaused,"F7 freezes active drill AI");press(VK_F7);
 }
 press(VK_ESCAPE);menuSelection=2;press(VK_RETURN);
 RC5_CHECK(currentState==STATE_MAIN_MENU && !trainingMode && !PracticeDrillActive256() && SaveHasPendingRun(),"leave training to previous real pending save");
 RC5_CHECK(LoadSettings() && SaveHasPendingRun(),"cold settings/profile reload after training");
 ContinueRun();
 RC5_CHECK(!trainingMode && !guideMode && currentLevel==savedLevel && carryGold==savedCarry && bankGold==bank && difficulty==level && bestiarySeen==known && protocolProfile.selected==role && protocolProfile.unlocked==unlocked,"previous normal save, difficulty, bank, role and bestiary unchanged");
}
/* A parametric view matrix supplies the existing-save/unlock indicators. Real
   disk save/reload and replacement safety are exercised independently in drills. */
static int clickRow(int row){
 MenuGeo g=GetMenuGeo();RECT r=RowRect(g,row);
 int x=(r.left+r.right)/2,y=(r.top+r.bottom)/2;
 if(MenuPointerRowAt(g,x,y)!=row)return 0;
 CanityMouseClick(x,y);CanityMouseRelease();return 1;
}
static void campaignMenuMatrix(void){
 int oldDown=g_bindings[ACT_MENU_DOWN];
 g_bindings[ACT_MENU_DOWN]=VK_OEM_6;
 for(int z=0;z<2;z++)for(int sv=0;sv<2;sv++)for(int unlocked=0;unlocked<2;unlocked++)for(int mouse=0;mouse<2;mouse++){
  currentState=STATE_MAIN_MENU;runInProgress=0;hasSave=sv;bestLevel=unlocked?10:1;gameWon=gameCleared=0;
  while(MainMenuBack()){}
  g_lang=z?LANG_ZH:LANG_EN;winW=z?1920:1280;winH=z?1080:720;
  int more=6+sv,mission=2;menuSelection=0;
  if(mouse){RC5_CHECK(clickRow(more),"mouse hit on More");}
  else {for(int i=0;i<more;i++)press(VK_OEM_6);RC5_CHECK(menuSelection==more,"rebound menu down selects More");press(VK_RETURN);}
  press(VK_ESCAPE);RC5_CHECK(currentState==STATE_MAIN_MENU && menuSelection==more,"Escape from More restores root focus");
  if(mouse){RC5_CHECK(clickRow(more) && clickRow(mission),"mouse reaches campaign under More");}
  else {press(VK_RETURN);for(int i=0;i<mission;i++)press(VK_OEM_6);press(VK_RETURN);}
  RC5_CHECK(currentState==STATE_BANK && bankCarryPct==0,"campaign consent");press(VK_RETURN);
  if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
  RC5_CHECK(currentState==STATE_PLAYING && campaignMode && campaignStage==0,"campaign starts for EN/ZH x present/absent x unlocked/locked x pointer/keyboard");
 }
 g_bindings[ACT_MENU_DOWN]=oldDown;
}
int main(void){
 LoadSettings();CanitySetRuleVersion(CANITY_RULES_256_RC1); commits=0;
 exits(START_NORMAL);exits(START_ENDLESS);probeCampaign();drills();campaignMenuMatrix();
 printf("route checks=%d failures=%d\n",g_checks,g_fails);return !!g_fails;
}
