/* Native production entries; only focus/position and setup inventory are fixtures.
   Disk operations must use the runner's empty, explicitly isolated profile. */
#define main p5_baseline_airlock_route
#include "test_airlock257_native.c"
#undef main
#include "plan20_prototypes.h"
#include "relics.h"
#include "skills.h"
#include "daily_candidate.h"
#include "player_tick.h"
#include "item_effects.h"
#include "interaction.h"
static int stepEvents;
void __real_MakeFootstepNoise(float,float,float);
void __wrap_MakeFootstepNoise(float x,float y,float r){stepEvents++;__real_MakeFootstepNoise(x,y,r);}
static void growthCheckpoint(void){SaveGame();CHECK(g_saveState==1);CHECK(LoadSettings());ContinueRun();}
static void profile(void){
 fresh(START_NORMAL);
 memset(skillRank,0,sizeof skillRank);SkillInitOnce();SkillRestoreLegacyCredit(1);
 CHECK(SkillRankPrice(SK_FUSE_LESS,0)==800 && SkillRankPrice(SK_GHOST_STEP,0)==2400);
 CHECK(SkillRankPrice(SK_RAIDER_PAWN,0)==1950 && SkillRankPrice(SK_SHORTCUT,0)==4050 && SkillRankPrice(SK_METAB,0)==4050);
 CHECK(!SkillIsPlayerFacing(SK_GHOST_FORM) && SkillClampRank(SK_GHOST_FORM,1)==1);
 CHECK(SkillsSelfTest()==0);
 skillRank[SK_GHOST_FORM]=skillRank[SK_FUSE_LESS]=skillRank[SK_PLAYDEAD]=1;
 /* A v50 blob without the reserved-field receipt is the historical P4 format. */
 SaveGame();CHECK(g_saveState==1);
 SaveBlob sample=*SaveTestBlob();sample.archetypeRanks[11]=0;
 unsigned char *bytes=NULL;int length=SaveTestSerialize(&sample,&bytes);CHECK(length>0 && bytes);
 FILE *fp=fopen(g_savePath,"wb");CHECK(fp);CHECK(fwrite(bytes,1,(size_t)length,fp)==(size_t)length);CHECK(!fclose(fp));free(bytes);
 CHECK(LoadSettings());ContinueRun();CHECK(skillRank[SK_GHOST_FORM]==1 && SkillCaptureLegacyCredit()>1);
 int gold=WalletBank();int old=SkillResetAll();CHECK(old==11300 && WalletBank()==gold+old); /* 4500 retired + 1300 fuse + 4500+1000 core */
 growthCheckpoint();CHECK(!skillRank[SK_GHOST_FORM] && SkillCaptureLegacyCredit()==1 && SkillResetAll()==0);
 /* Certified new purchases refund new cost only; baseline is not re-inferred on restart. */
 skillRank[13]=1;gold=WalletBank();CHECK(SkillBuy(SK_FUSE_LESS));CHECK(WalletBank()==gold-800);
 growthCheckpoint();int expected=SkillRankPrice(13,0)+800;CHECK(SkillResetAll()==expected);
 puts("PASS profile P4 stored rank, retired rank, bank delta, re-open and repeat/new-price refund");
}
static void activeSkills(void){
 fresh(START_NORMAL);quiet();skillRank[SK_RAIDER_PAWN]=1;sanity=10;bankGold=400;carryGold=74;
 int cost=0,gain=0;float progress=-1;CHECK(Plan20PawnHint(&cost,&gain,&progress)&&cost==75&&gain==20&&progress==0);
 Plan20PawnHold(0,.01f);Plan20PawnHold(1,.61f);CHECK(carryGold==74 && sanity==10 && bankGold==400);
 carryGold=150;Plan20PawnHold(0,.01f);Plan20PawnHold(1,.35f);Plan20PawnHold(0,.01f);CHECK(carryGold==150);
 Plan20PawnHold(1,.35f);Plan20PawnInterruptHit(1);Plan20PawnHold(1,.4f);CHECK(carryGold==150);
 Plan20PawnHold(0,.01f);Plan20PawnHold(1,.59f);CHECK(carryGold==150);Plan20PawnHold(1,.02f);
 CHECK(carryGold==75 && sanity==30 && bankGold==400);sanity=5;CHECK(!Plan20PawnHint(NULL,NULL,NULL));
 Plan20RescuePress(100,0);Plan20RescuePress(101,0);CHECK(carryGold==75 && sanity==5);
 growthCheckpoint();Plan20RescuePress(102,0);Plan20RescuePress(103,0);CHECK(carryGold==75 && sanity==5);
 currentLevel=2;GenerateLevel();Plan20RescuePress(130,0);CHECK(carryGold==75);Plan20RescuePress(180,0);
 CHECK(carryGold==0 && sanity==25 && bankGold==400);
 skillRank[SK_METAB]=1;SkillRestoreMetabolism(0);float cap=(float)BatteryMax();
 battery=cap*.30f;CHECK(!SkillMetabolismToggle());battery=cap*.31f;CHECK(SkillMetabolismToggle());
 float before=battery;CHECK(fabsf(SkillMetabolismLoss(2.f)-1.f)<.001f && fabsf(before-battery-3.f)<.001f);
 growthCheckpoint();CHECK(SkillMetabolismEnabled());battery=cap*.20f+1.5f;
 CHECK(fabsf(SkillMetabolismLoss(5.f)-4.5f)<.001f && !SkillMetabolismEnabled());
 CHECK(fabsf(battery-cap*.20f)<.01f&&SkillMetabolismLoss(3.f)==3.f);
 battery=cap*.31f;CHECK(SkillMetabolismToggle());battery=cap*.2f;PlayerTickBattery(.01f);battery=cap;CHECK(!SkillMetabolismEnabled());
 skillRank[SK_GHOSTSTEP]=0;float baseDrain=BatteryDrainRate();
 for(int r=0;r<=3;r++){skillRank[SK_GHOSTSTEP]=r;CHECK(baseDrain>0 && BatteryDrainRate()==baseDrain);
 float noise[]={1,.65f,.3f,0};CHECK(fabsf(SkillGhostStepNoiseMul()-noise[r])<.0001f);}
 RelicResetRun();RelicTake(0);CHECK(RelicSanityMul()==1 && RelicSpeedMul()==.95f);
 CHECK(!RelicContactLoss(0,2)&& !RelicSteelSpent(2));CHECK(RelicContactLoss(20,2)==12 && RelicContactLoss(20,2)==20);
 growthCheckpoint();CHECK(RelicContactLoss(20,2)==20 && RelicContactLoss(20,3)==12);
 RelicTake(8);CHECK(RelicSanityMul()==.70f);RelicTake(2);CHECK(RelicNoiseMul()==1 && RelicStepScale(0)==.70f);
 RelicTake(6);CHECK(RelicNoiseMul()==1 && RelicStepScale(1)==.35f);
 puts("PASS pawn shared hold/F8/use/save, battery enable/floor, ghoststep and hit/terrain relic ownership");
}
static void smokySteps(void){
 fresh(START_NORMAL);quiet();tick(0,1);
 /* Stage an empty corridor; run exactly the same movement/update/audio route as gameplay. */
 for(int y=10;y<=18;y++)for(int x=10;x<=20;x++)worldMap[y][x]=0;
 memset(smokes,0,sizeof(smokes));skillRank[SK_GHOST_STEP]=1;skillRank[SK_GHOSTSTEP]=0;
 hiddenIn=-1;stamina=StaminaMax();dirX=1;dirY=0;flashlightOn=1;resetInputState=0;
 keys[g_bindings[ACT_MOVE_FWD]]=1;keys[g_bindings[ACT_SPRINT]]=1;stepEvents=0;
 for(int k=0;k<36;k++){posX=14.5f;posY=14.5f;smokes[0]=(SmokeCloud){14.5f,14.5f,SMOKE256_LIFE-1,1};Update(.02f);}
 CHECK(sprinting && PlayerInSmoke() && stepEvents==0);
 smokes[0].active=0;for(int k=0;k<30;k++){posX=14.5f;posY=14.5f;Update(.02f);}
 CHECK(!PlayerInSmoke() && stepEvents>0);
 int prev=stepEvents;worldMap[14][13]=1;
 for(int k=0;k<32;k++){posX=14.5f;posY=14.5f;smokes[0]=(SmokeCloud){12.5f,14.5f,SMOKE256_LIFE-1,1};Update(.02f);}
 CHECK(!PlayerInSmoke() && stepEvents>prev);
 smokes[0].active=0;LoopClearInputEdges();keys[g_bindings[ACT_MOVE_FWD]]=keys[g_bindings[ACT_SPRINT]]=0;
 puts("PASS actual sprint Update: smoke suppresses footsteps, exit resumes, solid wall cannot grant cover");
}
static void station(void){
 fresh(START_NORMAL);skillRank[SK_SHORTCUT]=1;quiet();breakerOpen=1;posX=exitX;posY=exitY;tick(0,1);
 CHECK(air.phase==AIR_ENTRY);pose(1.55f,3.05f,-.45f,.893f);tick(1,1);tick(0,110);CHECK(air.phase==AIR_READY);
 pose(5.1f,2.5f,1,0);keys[g_bindings[ACT_SPRINT]]=1;int before=bankStreak;
 tick(1,1);CHECK(currentLevel==1&&!shortcutUsed);char text[256];AirLabel(text,sizeof text);CHECK(strstr(text,"3"));
 tick(0,1);tick(1,1);keys[g_bindings[ACT_SPRINT]]=0;
 CHECK(currentLevel==3 && shortcutUsed && bankStreak==before+1);
 growthCheckpoint();CHECK(shortcutUsed && currentLevel==3 && !GrowthCanSkipFloor(4));SkipOneLevel();CHECK(currentLevel==3);
 fresh(START_NORMAL);skillRank[SK_SHORTCUT]=1;int gold=WalletRun(),streak=bankStreak;SkipOneLevel();CHECK(currentLevel==2 && shortcutUsed && WalletRun()==gold && bankStreak==streak);
 fresh(START_NORMAL);skillRank[SK_SHORTCUT]=1;CHECK(!GrowthCanSkipFloor(8));dailyMode=1;CHECK(!GrowthCanSkipFloor(1));dailyMode=0;trainingMode=1;CHECK(!GrowthCanSkipFloor(1));trainingMode=0;
 isEndlessRun=1;CHECK(!GrowthCanSkipFloor(5) && GrowthCanSkipFloor(6));isEndlessRun=0;
 puts("PASS both shortcut entrances, fresh physical confirmation, reward exclusion, shared use, reload, mode exclusions");
}
static void draft(void){
 fresh(START_NORMAL);currentLevel=2;GenerateLevel();CHECK(CircuitIsolated());
 fusesHeld=0;breakerOpen=0;CHECK(RewardCandidateUsable(IR_LUCKYFUSE) && !RewardCandidateUsable(IR_LIGHTFUSE));
 RunSkillsReset();runSkillMask=~(1u<<IR_LUCKYFUSE);currentState=STATE_PLAYING;OpenSkillPick();
 CHECK(currentState==STATE_SKILL_PICK && skillPickOptions[0]==IR_LUCKYFUSE);
 growthCheckpoint();CHECK(currentState==STATE_PLAYING && !RunSkillOwned(IR_LUCKYFUSE) && !fusesHeld);
 /* Legacy effect test, independently of the retired presentation path. */
 OpenSkillPick();CHECK(currentState==STATE_SKILL_PICK && skillPickOptions[0]==IR_LUCKYFUSE);
 CloseSkillPick();CHECK(fusesHeld==1 && RunSkillOwned(IR_LUCKYFUSE) && !RewardCandidateUsable(IR_LUCKYFUSE));
 int sequence[]={2,0,1};for(int k=0;k<3;k++){int i=sequence[k];CHECK(CircuitPanelReady(i));for(int t=0;t<100&&CircuitPressure(i)<.8f;t++)CircuitDrive(i,1,0,.02f);
 CHECK(CircuitDrive(i,0,0,.02f)&&CircuitPull(i));}
 skillRank[SK_FUSE_LESS]=1;CHECK(CircuitMasterReady());CircuitDrive(3,1,1,.64f);
 CHECK(CircuitBuffered() && fusesHeld==0 && CircuitWarmup()>.95f && CircuitWarmup()<1.f);
 CircuitDrive(3,1,0,.02f);CHECK(CircuitWarmup()==1 && CircuitLow(3)==.73f && CircuitHigh(3)==.93f);
 CHECK(!RewardCandidateUsable(IR_LUCKYFUSE));CircuitCancelInput();
 currentLevel=7;GenerateLevel();fusesNeeded=4;breakerOpen=0;RunSkillsReset();currentState=STATE_PLAYING;
 OpenSkillPick();CHECK(currentState==STATE_SKILL_PICK&&skillPickOptions[0]>=0&&skillPickOptions[1]>=0&&skillPickOptions[2]>=0);
 CHECK(skillPickOptions[0]!=skillPickOptions[1]&&skillPickOptions[0]!=skillPickOptions[2]&&skillPickOptions[1]!=skillPickOptions[2]);
 currentState=STATE_PLAYING;runSkillMask=~(1u<<IR_LIGHTFUSE);OpenSkillPick();CHECK(skillPickOptions[0]==IR_LIGHTFUSE);
 runSkillMask&=~(1u<<IR_SHARDBAG);skillPickSel=0;fusesNeeded=2;int gold=WalletRun();
 CloseSkillPick();CHECK(!RunSkillOwned(IR_LIGHTFUSE)&&WalletRun()==gold);
 CHECK(currentState==STATE_SKILL_PICK && skillPickOptions[0]==IR_SHARDBAG && !RunSkillOwned(IR_SHARDBAG));
 growthCheckpoint();CHECK(currentState==STATE_PLAYING && !RunSkillOwned(IR_SHARDBAG));
 OpenSkillPick();CHECK(skillPickOptions[0]==IR_SHARDBAG && currentState==STATE_SKILL_PICK);
 CloseSkillPick();CHECK(RunSkillOwned(IR_SHARDBAG));
 RelicResetRun();for(int i=0;i<RELIC_COUNT;i++)if(i!=1 && i!=9 && i!=2)relicOwned[i]=3;
 currentState=STATE_PLAYING;CHECK(OpenRelicPick());skillPickSel=0;int choice=skillPickOptions[0];CloseSkillPick();
 FILE *boots=fopen("canity_p5_boot_choices.csv","rb");CHECK(boots);char row[180];CHECK(fgets(row,sizeof row,boots) && fgets(row,sizeof row,boots));
 int logged=-1;char *last=strrchr(row,',');CHECK(last && sscanf(last+1,"%d",&logged)==1 && logged==choice);fclose(boots);
 CHECK(GrowthFuseRequirement(3,1)==2 && (GrowthFuseBenefits()&1));CHECK(HeldInteractionSeconds(2)==SEARCH_TIME);
 CHECK(GrowthFuseRequirement(2,1)==2 && fabsf(HeldInteractionSeconds(2)-SEARCH_TIME*.85f)<.001f);
 CHECK(GrowthFuseRequirement(5,0)==5 && !(GrowthFuseBenefits()&1));
 puts("PASS native draft, re-open, circuit buffer, ordered master, invalid card state, floor floor-count/duration boundaries");
}
static void prices(void){
 FILE *fp=fopen("growth-prices.csv","wb");CHECK(fp);
 fputs("node_id,name,status,rank,old_gold,new_gold,pct_of_old_price,core_count,core_gold,first_rank_prereq_chain_gold,extra_gate\n",fp);
 int old=0,nw=0,cores=0,retired=0;for(int i=0;i<SKILL_COUNT;i++){
  const SkillDef *d=skillDefs+i;int eligible=SkillIsPlayerFacing(i)&&i!=SK_ORIGIN;
  int chain=0,p=d->prereq;for(int k=0;k<SKILL_COUNT && p>=0;k++){
   chain+=SkillRankPrice(p,0)+1000*skillDefs[p].coreCost;p=skillDefs[p].prereq;
  }
  for(int r=0;r<d->maxRank;r++){
   int cost=SkillRankPrice(i,r);if(eligible){old+=d->cost[r];nw+=cost;cores+=d->coreCost;}
   if(i==SK_GHOST_FORM)retired+=d->cost[r];
   fprintf(fp,"%d,%s,%s,%d,%d,%d,%d,%d,%d,%d,%s\n",i,d->name,eligible?"regular":i==SK_ORIGIN?"origin":i==SK_GHOST_FORM?"retired-trial-only":"diagnostic",r+1,d->cost[r],eligible?cost:0,eligible?SkillRankPercent(i,r):0,d->coreCost,1000*d->coreCost,chain,d->isKeystone?"branch-points":"none");
  }
 }
 CHECK(!fclose(fp));CHECK(nw==SKILL_TOTAL_COST&&cores==SKILL_TOTAL_CORES);
 printf("LEDGER: P4 regular-with-retired=%d, of which retired=%d. P5 regular before discount=%d, after=%d, unchanged cores=%d at 1000G\n",old+retired,retired,old,nw,cores);
}
int main(void){
 CHECK(getenv("CANITY_DATA_DIR")!=NULL);LoadSettings();CanitySetRuleVersion(CANITY_RULES_256_RC1);Config256SetSeedOverride(1,257071u);
 prices();profile();activeSkills();smokySteps();station();draft();printf("P5 growth native checks=%d\n",n);return 0;
}
