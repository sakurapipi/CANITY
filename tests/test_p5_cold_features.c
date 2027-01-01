/* A fresh process for each P5 save/continue. The arranged fixture uses production
   transitions and costs; it is NOT evidence of spontaneous player adoption. */
#define main p4_cold_archive_reference
#include "test_p5_cold_archive.c"
#undef main
#include "environment_p1_state.h"
#include "environment_facility_p1.h"
#include "tactical_256.h"
#include "skills.h"
#include "plan20_prototypes.h"
#include "wallet.h"
#include "threat_tier.h"
#include "protocol.h"
#include "present_api.h"
static void press5(int vk){CanityKeyDown(vk,0);CanityKeyUp(vk);}
static void tick5(float sec){while(sec>.0001f){float dt=fminf(sec,.02f);Env256Tick(dt);sec-=dt;}}
static int object5(EnvObjectKind kind,unsigned flag){for(int i=0;i<Env256WorldObjectCount();i++){const EnvWorldObject *o=Env256WorldObjectAt(i);if(o->active&&o->kind==kind&&(!flag||(o->p1.flags&flag)))return i;}return -1;}
static int setup5(int id){
 int n;const EnvWorldObject*o;char txt[240];currentState=STATE_PLAYING;
 if(id==0)return WalletBank()==25000&&WalletRun()==25000&&carryAtRunStart==25000;
 if(id==1){skillRank[SK_RAIDER_PAWN]=1;sanity=10;bankGold=400;carryGold=150;Plan20PawnHold(0,.01f);Plan20PawnHold(1,.61f);return carryGold==75&&sanity==30;}
 if(id==2){memset(skillRank,0,sizeof skillRank);SkillInitOnce();SkillRestoreLegacyCredit(1);skillRank[13]=1;
   int old=WalletBank();int gain=SkillResetAll();return gain>0&&WalletBank()==old+gain;}
 if(id==3){skillRank[SK_METAB]=1;SkillRestoreMetabolism(0);battery=BatteryMax()*.70f;return SkillMetabolismToggle();}
 if(id==6){skillRank[SK_SHORTCUT]=1;SkipOneLevel();return currentLevel==2&&shortcutUsed;}
 if(id==7){wheelToggleMode=1;wheelFlatLayout=1;Tact256WheelSetOpen(1);Tact256WheelTickReal(.25f);Tact256WheelSetOpen(0);return Tact256WheelSlowLeft()<2;}
 for(int s=1;s<=200;s++){currentLevel=3+s%5;Config256SetSeedOverride(1,65000+s);GenerateLevel();
    if(id==4){n=object5(ENV_OBJ_IRON_CHAIN,0);if(n<0||!EnvP5MagneticTrigger(n,1))continue;tick5(1.f);o=Env256WorldObjectAt(n);return o->state==1&&o->timer>2.4f&&o->timer<2.6f;}
    if(id==5){n=object5(ENV_OBJ_EMERGENCY_LOCKER,P5_BATTERY);if(n<0)continue;o=Env256WorldObjectAt(n);
       battery=BatteryMax()-3.f;if(!Env256InteractObject(n,o->x,o->y,txt,sizeof txt))continue;
       if(!Env256InteractObject(n,o->x,o->y,txt,sizeof txt))continue;
       return o->state==1&&fabsf(o->p1.auxTime-5.f)<.001f;}
 }
 return 0;
}
static int ready5(int id,int legacy){
 int n;const EnvWorldObject *o;
 switch(id){
 case 0:return WalletBank()==25000&&WalletRun()==25000&&carryAtRunStart==25000&&!LoopBankAuthorized();
 case 1:{float s=sanity;int g=carryGold;Plan20PawnHold(0,.01f);Plan20PawnHold(1,.7f);return g==75&&carryGold==g&&sanity==s&&bankGold==400;}
 case 2:return !skillRank[13]&&SkillCaptureLegacyCredit()==1&&!SkillResetAll();
 case 3:return SkillMetabolismEnabled();
 case 4:n=object5(ENV_OBJ_IRON_CHAIN,0);if(n<0)return 0;o=Env256WorldObjectAt(n);
    /* A P5 writer scheduled 2s and advanced EXACTLY 1s before SaveGame.
       P6 schedules 3.5s, advances 1s. No timer conversion is legal. */
    printf("chain restored %.4fs expected %.1fs (%s writer)\n",o->timer,legacy?1.0:2.5,legacy?"P5":"P6");
    return o->state==1&&fabsf(o->timer-(legacy?1.f:2.5f))<.01f;
 case 5:n=object5(ENV_OBJ_EMERGENCY_LOCKER,P5_BATTERY);if(n<0)return 0;o=Env256WorldObjectAt(n);return o->state==1&&fabsf(o->p1.auxTime-5.f)<.001f;
 case 6:return currentLevel==2&&shortcutUsed&&!GrowthCanSkipFloor(4);
 case 7:return wheelToggleMode&&wheelFlatLayout&&!Tact256WheelOpen()&&Tact256WheelSlowLeft()>1.70f&&Tact256WheelSlowLeft()<1.8f;
 default:return 0;
 }
}
int main(int argc,char**argv){
 if(argc!=3||!getenv("CANITY_DATA_DIR")||!strstr(getenv("CANITY_DATA_DIR"),"p5-save-proof"))return 2;
 int id=atoi(argv[2]);if(id<0||id>7)return 2;
 if(!strcmp(argv[1],"write")){
    InitPixels();CanitySetRuleVersion(CANITY_RULES_256_RC1);ResetRunModeFlags();currentState=STATE_MAIN_MENU;
    if(id==0){bankGold=bankHistMax=50000;LoopBankRestoreReference(10,3);protocolProfile.briefSeen=1;
      LoopBeginBankEdit();press5('R');press5(VK_RETURN);press5(VK_RIGHT);press5(VK_RETURN);}
    else{Config256SetSeedOverride(1,183);LoopQueueStart(START_NORMAL,0);StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);}
    CK(runInProgress);CK(setup5(id));
 }else{CK(LoadSettings());ContinueRun();CK(runInProgress);CK(ready5(id,!strcmp(argv[1],"read-legacy")));}
 SaveGame();CK(g_saveState==1);printf("PASS p5=%d floor=%d wallet=%d bank=%d seed=%d\n",id,currentLevel,WalletRun(),WalletBank(),roomSeedUsed);return 0;
}
