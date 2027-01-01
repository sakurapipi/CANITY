#include "protocol.h"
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
#include "airlock.h"
#include "vertical258.h"
#include "render.h"
#include "suspicion.h"
#include "echo_marks.h"
#include "phase.h"
#include "decoy_runtime.h"
#include "environment_256.h"
#include "spatial_anchor.h"
#include "wrench.h"

int EnvP1PracticeFixture(int kind,float x,float y,float ax,float ay);
int EnvP1ShelfPracticePrepare(int index);

int PracticeDrillActive256(void){return trainingMode && !guideMode && CanityRules256Active() && Sys256TrainingCfg()->activeDrill>=0;}
/* Progress belongs to this visit to the range, never the save file. */
static int drillStep;
static float sampleX,sampleY;
static int fieldArmed;
static unsigned char upperLaunch[MAX_SHOTS];
static int currentDrill(int d){
 return PracticeDrillActive256() && Sys256TrainingCfg()->activeDrill==d;
}
int PracticeAtrium259(void){return currentDrill(TRAIN_DRILL_ATRIUM);}
static const char *cue(int d){
 if(d==TRAIN_DRILL_CART)return Tr("Push from the handle, then try glue on the rail. Shift+F9 resets.","在把手处推车，再向车轨投黏胶。Shift+F9 重置。");
 if(d==TRAIN_DRILL_SHELF)return Tr("Face the shelf, hold interact to move it, then look behind. Shift+F9 resets.","面向货架，按住交互移开货架，查看架后。Shift+F9 重置。");
 if(d==TRAIN_DRILL_FAN)return Tr("Try smoke before and after starting the fan. Shift+F9 resets.","在启动风扇前后投烟对比。Shift+F9 重置。");
 if(d==TRAIN_DRILL_SEAL)
    return drillStep?Tr("Sealed. Pressure stabilized.","封门完成，舱内气压已恢复。"):
        Tr("Run east into the station. Turn back and hold the west lever.","向东跑进中转站，转身长按西门拉杆，撑到均压结束。");
 if(d==TRAIN_DRILL_ATRIUM){
    if(drillStep==2)return Tr("Stone landed on 1F. Try another angle.","投石落在一层，可换角度再试。");
    if(drillStep==1)return Tr("Blocked. Face the opening and tap throw.","落点未到一层。平视中庭，轻按投掷。");
    return Tr("2F ledge: tap to throw a stone down to 1F.","站在二层平台，平视中庭轻投石块，落到一层。");
 }
 if(d==TRAIN_DRILL_SOUND_FIELD){
    if(drillStep==3)return Tr("Quiet steps inside the field. Old sounds persist.","脚步已减弱，之前的声源仍然有效。");
    if(drillStep==2)return Tr("Walk inside the field to quiet your steps.","进入吸声区域后走几步，压低脚步声。");
    if(drillStep==1)return Tr("Throw a dampener nearby and enter it.","已切到吸声胶囊。投向近处，再进入范围。");
    return Tr("Throw a stone three tiles away outside the field.","先把石头投到三格外，避开吸声区域。");
 }
 static const char *const hint[][2]={
  {"Throw a stone away from you. A dampener suppresses sound.","向远处投石引开听声鬼。吸声胶囊会压低声音。"},{"Distract the hunter with a light.","用光源引走追光怪。"},
  {"Clear the web across the east aisle.","清理东侧过道的蛛网。"},{"Recover the stolen cache in the east aisle.","取回东侧过道的失窃物资。"},
  {"Erase the hide trace in the recovery bay.","清除休整区藏身处的痕迹。"},{"Stop as the gatekeeper scans.","守门人扫描时保持静止。"},
  {"Probe the suspicious crate to identify the mimic.","探查可疑箱子，识破拟态。"},{"Evade both hunters and find cover.","避开两种追击者，抵达藏身点。"}};
 return (unsigned)d<sizeof hint/sizeof hint[0]?Tr(hint[d][0],hint[d][1]):"";
}
const char *PracticeDrillPrompt256(void){int d=Sys256TrainingCfg()->activeDrill;return PracticeDrillActive256()?cue(d):"";}
static void light(void){
 Monster* m=&lightBeasts[0];
 *m=(Monster){.active=1,.x=24.5f,.y=18.5f,.tx=24.5f,.ty=18.5f,.prevX=24.5f,.prevY=18.5f,.memX=24.5f,.memY=18.5f,.facing=3.14f,.speed=1.2f,.armor=1};
}
static void hunter(void){SpawnMonster();Monster *m=Hunter0();m->active=1;
 m->x=m->tx=m->memX=m->prevX=25.5f;m->y=m->ty=m->memY=m->prevY=18.5f;m->state=0;}
static void drillReset(void){
 LoopCancelTransientInput();AirNewRun(0);WrenchFenceSpace();
 SuspicionReset();DecoyResetFloor();PhaseResetPlacement();EchoMarksReset();
 SpatialAnchorReset();Env256ResetFloor();
 memset(shot,0,sizeof shot);memset(thrown,0,sizeof thrown);
 memset(shards_debris,0,sizeof shards_debris);
 memset(glues,0,sizeof glues);memset(smokes,0,sizeof smokes);
 isMapOpen=mapFullScreen=0;pitchRatio=0;UpdatePitch();
 drillStep=fieldArmed=0;
 memset(upperLaunch,0,sizeof upperLaunch);
}
static void placeHunter(float x,float y){
 hunter();
 Monster *m=Hunter0();
 m->x=m->prevX=m->tx=m->memX=x;
 m->y=m->prevY=m->ty=m->memY=y;
 m->stun=0;
}
static void sealArena(void){
 AirTrainingDock7();posX=30.5f;posY=18.5f;dirX=1;dirY=0;ApplyFov();
 placeHunter(26.5f,18.5f);Hunter0()->state=1;
}
void PracticeSealComplete259(void){
 if(!currentDrill(TRAIN_DRILL_SEAL))return;
 AirNewRun(0);LoopCancelTransientInput();
 TrainingBuildArena();AirTrainingDock7();flashlightOn=1;Hunter0()->active=0;
 drillStep=1;uiDirty=1;
}
static void atriumArena(void){
 /* Isolated two-storey range. Use real rails, floor and slab collisions. */
 VerticalNewRun(1);VerticalSector(3,1);
 memset(explored,0,sizeof explored);
 containerCount=hideSpotCount=0;breaker.active=0;
 int ox,oy;VHOffset(1,&ox,&oy);
 for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++){
    int u=x-ox,v=y-oy;
    int landing=x>=7 && x<=19 && y>=8 && y<=14;
    int ledge=u>=7 && u<=9 && v>=10 && v<=13;
    worldMap[y][x]=!(landing || ledge);
    explored[y][x]=landing || ledge;
 }
 posX=ox+8.5f;posY=oy+11.5f;
 dirX=1;dirY=0;ApplyFov();
 placeHunter(16.5f,13.5f);
 bottles=99;throwSelected=1;
}
void PracticeStoneLaunch259(int index,float x,float y){
 if((unsigned)index<MAX_SHOTS)
    upperLaunch[index]=PracticeAtrium259() && VHDeck((int)x,(int)y)==1;
}
void PracticeStoneImpact259(int index,float x,float y,int landed){
 if(PracticeAtrium259()){
    if(drillStep!=2)
        drillStep=(unsigned)index<MAX_SHOTS && upperLaunch[index] && landed && VHDeck((int)x,(int)y)==0 && !VerticalStair((int)x,(int)y)?2:1;
    uiDirty=1;
 }else if(currentDrill(TRAIN_DRILL_SOUND_FIELD) && !drillStep &&
          Dist2(x,y,posX,posY)>=9.f && TacticalNoiseMul(x,y)>=1.f){
    /* Require the real lure entry, including a recently merged point.
       Never credit a silent impact or clear old sounds for the player. */
    int emitted=0;
    for(int i=0;i<SUSP_MAX;i++)
        if(susp[i].source==SUSP_THROW && susp[i].ttl>0 &&
           Dist2(x,y,susp[i].x,susp[i].y)<2.25f){emitted=1;break;}
    if(!emitted)return;
    drillStep=1;
    throwSelected=TOOL_FIRST_ITEM+TOOL_ACOUSTIC;
    Sys256TrainingCfg()->toolSlot=throwSelected;
    tactical.inventory[TOOL_ACOUSTIC]=ToolCapacity(TOOL_ACOUSTIC);
    uiDirty=1;
 }
}
void PracticeFieldTick259(void){
 if(!currentDrill(TRAIN_DRILL_SOUND_FIELD) || !drillStep || drillStep==3)return;
 int active=tactical.acoustic[0].ttl>0 || tactical.acoustic[1].ttl>0;
 if(active && TacticalFootstepMul(posX,posY,1.f)<1.f && TacticalNoiseMul(posX,posY)<1.f){
    if(!fieldArmed){fieldArmed=1;sampleX=posX;sampleY=posY;}
    if(Dist2(posX,posY,sampleX,sampleY)>.16f && hiddenIn<0){
        drillStep=3;uiDirty=1;return;
    }
 }else fieldArmed=0;
 drillStep=active?2:1;
 if(!active && !tactical.inventory[TOOL_ACOUSTIC])
     tactical.inventory[TOOL_ACOUSTIC]=ToolCapacity(TOOL_ACOUSTIC);
}
static void fixturesArena(int d){
 const int k=d==TRAIN_DRILL_CART?ENV_OBJ_MINE_CART:(d==TRAIN_DRILL_SHELF?ENV_OBJ_MOVABLE_SHELF:ENV_OBJ_VENT_FAN);
 const float x=22.5f,y=18.5f;
 int index=EnvP1PracticeFixture(k,x,y,1,0);
 EnvWorldObject *o=EnvP1WorldObjectMutable(index);
 if(!o)return;
 if(k==ENV_OBJ_MINE_CART){
   o->cart=(EnvCart260State){.ax=x,.ay=y,.length=3,.mode=CART260_PARKED,.sign=1,.cargoSlot=-1};
   gluePots=3;throwSelected=3;
 }else if(k==ENV_OBJ_MOVABLE_SHELF){
   if(!EnvP1ShelfPracticePrepare(index))return;
 }else{
   smokeBombs=3;throwSelected=2;SpawnSmoke(x+2,y);
 }
 posX=x-1;posY=y;dirX=1;dirY=0;ApplyFov();
}
static void start(int d){
 SysTrainingConfig *cfg=Sys256TrainingCfg();
 drillReset();
 ProtocolFloorReset();protocolRun.cooldown=0;
 TrainingBuildArena();flashlightOn=1;
 bottles=flares=smokeBombs=gluePots=echoBolts=decoys=phaseBeacons=1;
 Pred256ResetFloor();EvolutionResetFloor();MimicReset();SpiderReset();WardenReset();TacticalResetFloor();
 for(int k=0;k<MON_HUNTER_MAX;k++)monHunters[k].active=0;
 for(int k=0;k<LIGHTBEAST_MAX;k++)lightBeasts[k].active=0;
 for(int k=0;k<TOOL_COUNT;k++)tactical.inventory[k]=d<0?0:ToolCapacity(k);
 cfg->activeDrill=d;cfg->aiPaused=0;
 switch(d){
 case -1:AirTrainingDock7();Hunter0()->active=1;break;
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
 case TRAIN_DRILL_CART:case TRAIN_DRILL_SHELF:case TRAIN_DRILL_FAN:fixturesArena(d);break;
 case TRAIN_DRILL_SEAL:sealArena();break;
 case TRAIN_DRILL_ATRIUM:atriumArena();break;
 case TRAIN_DRILL_SOUND_FIELD:hunter();bottles=99;throwSelected=1;break;
 }
 cfg->toolSlot=throwSelected;pickupMsg=NULL;pickupMsgTimer=0;uiDirty=1;
}
int PracticeDrillInput256(int vk,int repeat){
 if(currentState!=STATE_PLAYING||!trainingMode||guideMode||!CanityRules256Active()||
    (vk!=VK_F9&&vk!=VK_F10)||LoopGameplayKeyBound(vk)||lockActive||calibActive||exitChoiceOpen)return 0;
 if(!repeat){
  SysTrainingConfig *cfg=Sys256TrainingCfg();
  if(vk==VK_F9)start(cfg->activeDrill>=0 && keys[VK_SHIFT]?cfg->activeDrill:(cfg->activeDrill+1)%TRAIN_DRILL_COUNT);
  else {protocolRun.role=(protocolRun.role+1)%4;cfg->roleId=protocolRun.role;ProtocolFloorReset();protocolRun.cooldown=0;uiDirty=1;}
 }
 return 1;
}

void PracticeDrillStart256(int index){
 if(trainingMode&&!guideMode&&currentState==STATE_PLAYING&&CanityRules256Active()&&index>=-1&&index<TRAIN_DRILL_COUNT)start(index);
}
