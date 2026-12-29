/* Entry points into the ordinary production actors/collision/tools. Only practice state
   is initialized; this module does not award gold, advance a real run or alter unlocks. */
#include "training_drills_256.h"
#include "campaign.h"
#include "config_256.h"
#include "system_256.h"
#include "loop_private.h"
#include "tutorial.h"
#include "monster_evolution.h"
#include "tactical_tools.h"
#include "predatory_256.h"
#include "mimic.h"
#include "spider.h"
#include "warden.h"
#include "state.h"
#include "present_api.h"
#include "loop_api.h"
#include "entity.h"
#include "protocol.h"
#include "player_api.h"
#include "world_api.h"
#include "lang.h"
#include "lockbox.h"

int PracticeDrillActive256(void){return trainingMode && !guideMode && CanityRules256Active() && Sys256TrainingCfg()->activeDrill>=0;}
static const char *cue(int d){
 static const char *const hint[][2]={
  {"Throw a stone away from you. A dampener suppresses sound.","向远处投石引开听声鬼。吸声胶囊会压低声音。"},{"Distract the hunter with a light.","用光源引走追光怪。"},
  {"Clear the web across the east aisle.","清理东侧过道的蛛网。"},{"Recover the stolen cache in the east aisle.","取回东侧过道的失窃物资。"},
  {"Erase the hide trace in the recovery bay.","清除休整区藏身处的痕迹。"},{"Stop as the gatekeeper scans.","守门人扫描时保持静止。"},
  {"Probe the suspicious crate to identify the mimic.","探查可疑箱子，识破拟态。"},{"Evade both hunters and find cover.","避开两种追击者，抵达藏身点。"}};
 return (unsigned)d<TRAIN_DRILL_COUNT?Tr(hint[d][0],hint[d][1]):"";
}
const char *PracticeDrillPrompt256(void){int d=Sys256TrainingCfg()->activeDrill;return PracticeDrillActive256()?cue(d):"";}
static void light(void){
 Monster* m=&lightBeasts[0];
 *m=(Monster){.active=1,.x=24.5f,.y=18.5f,.tx=24.5f,.ty=18.5f,.prevX=24.5f,.prevY=18.5f,.memX=24.5f,.memY=18.5f,.facing=3.14f,.speed=1.2f,.armor=1};
}
static void hunter(void){SpawnMonster();Monster *m=Hunter0();m->active=1;
 m->x=m->tx=m->memX=m->prevX=25.5f;m->y=m->ty=m->memY=m->prevY=18.5f;m->state=0;}
static void start(int d){
 SysTrainingConfig *cfg=Sys256TrainingCfg();
 TrainingBuildArena();
 Pred256ResetFloor();EvolutionResetFloor();MimicReset();SpiderReset();WardenReset();TacticalResetFloor();
 for(int k=0;k<MON_HUNTER_MAX;k++)monHunters[k].active=0;
 for(int k=0;k<LIGHTBEAST_MAX;k++)lightBeasts[k].active=0;
 for(int k=0;k<TOOL_COUNT;k++)tactical.inventory[k]=ToolCapacity(k);
 cfg->activeDrill=d;cfg->aiPaused=0;
 switch(d){
 case TRAIN_DRILL_LURE_SOUND:hunter();if(bottles<1)bottles=1;throwSelected=1;break;
 case TRAIN_DRILL_DIVERT_LIGHT:light();throwSelected=0;break;
 case TRAIN_DRILL_CLEAR_WEB:Pred256PlaceWebPatch(21.5f,18.5f,1.1f,35,0);throwSelected=TOOL_FIRST_ITEM+TOOL_SOLVENT;break;
 case TRAIN_DRILL_RECOVER_GOLD:Pred256CollectorPlaceStash(22.5f,18.5f,50);throwSelected=TOOL_FIRST_ITEM+TOOL_TETHER;break;
 case TRAIN_DRILL_CLEAR_TRACE:evolution.hides[0].spot=0;evolution.hides[0].ttl=80;
   posX=8.5f;posY=26.5f;throwSelected=TOOL_FIRST_ITEM+TOOL_TRACE;break;
 case TRAIN_DRILL_SCAN_FREEZE:{
   WardenSnapshot ws={.active=1,.state=0,.x=25.5f,.y=18.5f,.tx=23.5f,.ty=18.5f,.facing=3.14f};
   WardenRestore(&ws);evolution.actors[EVO_WARDEN].phase=1;evolution.actors[EVO_WARDEN].timer=.9f;evolution.actors[EVO_WARDEN].aimX=3.14f;break;}
 case TRAIN_DRILL_MIMIC_DETECT:{
   int idx=containerCount++;Container *box=containers+idx;*box=(Container){.active=1,.x=22.5f,.y=18.5f,.mimicHost=1};
   mimics[0]=(Mimic){.state=MIM_DISGUISED,.x=box->x,.y=box->y,.containerIdx=idx};mimicCount=1;throwSelected=TOOL_FIRST_ITEM+TOOL_REVEAL;break;}
 case TRAIN_DRILL_MULTI_ESCAPE:hunter();light();throwSelected=2;break;
 }
 cfg->toolSlot=throwSelected;pickupMsg=NULL;pickupMsgTimer=0;uiDirty=1;
}
int PracticeDrillInput256(int vk,int repeat){
 if(currentState!=STATE_PLAYING||!trainingMode||guideMode||!CanityRules256Active()||
    (vk!=VK_F9&&vk!=VK_F10)||LoopGameplayKeyBound(vk)||lockActive||calibActive||exitChoiceOpen)return 0;
 if(!repeat){
  SysTrainingConfig *cfg=Sys256TrainingCfg();
  if(vk==VK_F9)start((cfg->activeDrill+1)%TRAIN_DRILL_COUNT);
  else {protocolRun.role=(protocolRun.role+1)%4;cfg->roleId=protocolRun.role;protocolRun.cooldown=0;uiDirty=1;}
 }
 return 1;
}

void PracticeDrillStart256(int index){
 if(trainingMode&&!guideMode&&currentState==STATE_PLAYING&&CanityRules256Active()&&index>=0&&index<TRAIN_DRILL_COUNT)start(index);
}
