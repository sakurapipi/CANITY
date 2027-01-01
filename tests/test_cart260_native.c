/* T01–03 / 07.05. Exercise actual selected fixture interaction, live sweeps,
   nav edges, registered mobs and SoundEvent receipts, with isolated saves. */
#include "game.h"
#include "state.h"
#include "loop_private.h"
#include "present_api.h"
#include "environment_p1_wire.h"
#include <time.h>
#include "cart260.h"
#include "config_256.h"
#include "protocol.h"
#include "room_theme.h"
#include "map_rooms.h"
#include "room_archetype.h"
#include "environment_256.h"
#include "entity.h"
#include "hatch.h"
#include "loop_api.h"
#include "sound_event.h"
#include "spider.h"
#include "warden.h"
#include "world_api.h"
#include "vertical258.h"
#include "airlock.h"
#include <stdio.h>
extern void SpiderDebugPlace(float,float);
extern void CollectorDebugPlace(float,float,int,float);
extern void ScavengerForcePlace(float,float);
static int focusOverride=1;
int __wrap_PlatFocused(void){return focusOverride;}
int __wrap_PlatMinimized(void){return 0;}
void __wrap_PlatShowCursor(int yes){(void)yes;}
void __wrap_PlatSetCapture(int yes){(void)yes;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
static int failed,checks,naturalTheme,variants[3],stocked;
#define CHECK(c) do{checks++;if(!(c)){failed++;fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);}}while(0)
static void ticks(int n){while(n--)Env256Tick(.02f);}
static int cartIndex(void){
 for(int i=0;i<Env256WorldObjectCount();i++)if(Env256WorldObjectAt(i)->kind==ENV_OBJ_MINE_CART && Env256WorldObjectAt(i)->cart.mode)return i;
 return -1;
}
static void noMobs(void){memset(monHunters,0,sizeof monHunters);memset(lightBeasts,0,sizeof lightBeasts);WardenReset();ScavengerReset();SpiderReset();CollectorReset();}
static int walkTo(float tx,float ty){
 int w=MAP_WIDTH,n=w*MAP_HEIGHT,q[MAP_WIDTH*MAP_HEIGHT],prev[MAP_WIDTH*MAP_HEIGHT],path[MAP_WIDTH*MAP_HEIGHT],k=0;
 for(int i=0;i<n;i++)prev[i]=-1;
 int start=(int)posX+w*(int)posY,goal=(int)tx+w*(int)ty,head=0,tail=0;const int d[4]={-1,1,-MAP_WIDTH,MAP_WIDTH};
 q[tail++]=start;prev[start]=start;
 while(head<tail&&prev[goal]<0){int v=q[head++];for(int j=0;j<4;j++){
   int u=v+d[j];if(u<0||u>=n||prev[u]>=0||Blocked(u%w+.5f,u/w+.5f)||
     Env256MovementSegmentBlocked(v%w+.5f,v/w+.5f,u%w+.5f,u/w+.5f))continue;
   prev[u]=v;q[tail++]=u;
 }}
 if(prev[goal]<0)return 0;
 for(int u=goal;u!=start;u=prev[u])path[k++]=u;
 while(k){int u=path[--k];float x=posX,y=posY;
   for(int j=1;j<=8;j++){float a=x+(u%w+.5f-x)*j/8,b=y+(u/w+.5f-y)*j/8;if(Blocked(a,b))return 0;posX=a;posY=b;}
 }return 1;
}
static int natural(int seed){
 Config256SetSeedOverride(1,seed);currentLevel=1;GenerateLevel();
 /* The 100 inputs are fixed before generation. Run the real mine facility
    builder on that natural maze; never discard a rejected seed. */
 if(roomTheme.theme!=HATCH_BOILER)Env256BuildGeneratedFloor(currentLevel,HATCH_BOILER);else naturalTheme++;
 currentState=STATE_PLAYING;hiddenIn=-1;noMobs();memset(glues,0,sizeof glues);
 int i=cartIndex();if(i<0)return 1;
 const EnvWorldObject *o=Env256WorldObjectAt(i);float ax=o->x,ay=o->y;variants[o->cart.variant]++;if(o->cart.cargoSlot>=0)stocked++;
 if(!walkTo(ax-o->dirX,ay-o->dirY))return 2;
 dirX=o->dirX;dirY=o->dirY;stamina=85;char text[128];
 if(Env256FindNearestObject(posX,posY,1.8f)!=i||!Env256InteractObject(i,posX,posY,text,sizeof text))return 3;
 SoundEventResetStats();ticks(15);
 if(seed%10==0){
   unsigned char bytes[P1_ENV_MAX],after[P1_ENV_MAX];
   int n=EnvP1CaptureInstances(bytes,sizeof bytes);CHECK(n>0);
   CHECK(o->cart.mode==CART260_ROLLING);float x=o->x,y=o->y;
   ticks(2);CHECK(EnvP1RestoreInstances(bytes,(size_t)n));CHECK(o->x==x&&o->y==y&&o->cart.trip==1);
   CHECK(EnvP1CaptureInstances(after,sizeof after)==n&&!memcmp(bytes,after,n));
 }
 ticks(75);
 if(o->cart.mode!=CART260_PARKED||stamina!=77||hypotf(o->x-ax,o->y-ay)<2.999f||SoundEventTotalEmitted()!=1||SoundEventLastKind()!=SK_PIPE)return 4;
 if(!walkTo(o->x+o->dirX,o->y+o->dirY))return 5;
 dirX=-o->dirX;dirY=-o->dirY;ticks(80);
 if(Env256FindNearestObject(posX,posY,1.8f)!=i||!Env256InteractObject(i,posX,posY,text,sizeof text))return 6;
 ticks(90);
 if(hypotf(o->x-ax,o->y-ay)>.004f||o->cart.trip!=2||stamina!=69)return 7;
 return 0;
}
static void pose(int i,int sign){
 const EnvWorldObject *o=Env256WorldObjectAt(i);
 posX=o->x-sign*o->dirX;posY=o->y-sign*o->dirY;dirX=sign*o->dirX;dirY=sign*o->dirY;
}
static int activate(int i){char msg[128];return Env256InteractObject(i,posX,posY,msg,sizeof msg);}
static int setup(void){
 currentLevel=1;posX=8.5f;posY=8.5f;VerticalNewRun(0);memset(worldMap,1,sizeof worldMap);
 for(int y=3;y<28;y++)for(int x=3;x<28;x++)worldMap[y][x]=0;
 noMobs();memset(glues,0,sizeof glues);containerCount=0;roomPropCount=0;hideSpotCount=0;hatchCount=0;breaker.active=safeRoom.active=0;
 Env256ResetFloor();Env256BuildGeneratedFloor(1,HATCH_BOILER);int i=cartIndex();if(i<0)return -1;
 EnvWorldObject *o=(EnvWorldObject *)Env256WorldObjectAt(i);
 /* Controlled collision fixture: clear other furniture, assign 4-cell rail in
    open test hall. Natural generation and both handle routes tested above. */
 for(int j=0;j<Env256WorldObjectCount();j++)if(j!=i)((EnvWorldObject*)Env256WorldObjectAt(j))->active=0;
 o->x=10.5f;o->y=10.5f;o->dirX=1;o->dirY=0;o->cart=(EnvCart260State){.ax=o->x,.ay=o->y,.length=4,.sign=1,.mode=CART260_PARKED,.cargoSlot=-1};
 currentState=STATE_PLAYING;hiddenIn=-1;stamina=80;pose(i,1);return i;
}
static void edgeCases(void){
 int i=setup();CHECK(i>=0);if(i<0)return;const EnvWorldObject *o=Env256WorldObjectAt(i);
 dirX=0;dirY=1;CHECK(!activate(i)&&stamina==80);pose(i,1);stamina=7;CHECK(!activate(i)&&stamina==7);
 stamina=80;CHECK(activate(i));ticks(4);posY+=1;ticks(15);CHECK(o->cart.mode==CART260_PARKED&&stamina==80);
 pose(i,1);worldMap[10][11]=1;CHECK(!activate(i)&&stamina==80);worldMap[10][11]=0;
 CHECK(activate(i));CHECK(!activate(i));ticks(12);CHECK(stamina==72&&o->cart.trip==1);
 posX=12.0f;posY=10.5f;ticks(65);CHECK(o->x<11.4f&&o->cart.mode==CART260_PARKED);
 CHECK(o->cart.remaining==0&&Env256CellBlockedByShutterOrShelf(o->x,o->y));CHECK(!Blocked(posX,posY));
 i=setup();CHECK(i>=0);if(i<0)return;o=Env256WorldObjectAt(i);
 glues[0]=(GlueZone){.x=12.5f,.y=10.5f,.life=30,.active=1};
 CHECK(activate(i));ticks(75);CHECK(o->cart.glued&&fabsf(o->x-12.5f)<.025f);CHECK(o->cart.trip==1);
 printf("T07.05 glue one-shot: endpoint=%.3f (start 10.5, normal endpoint 14.5)\n",o->x);
 i=setup();if(i<0)return;o=Env256WorldObjectAt(i);
 glues[0]=(GlueZone){.x=11.5f,.y=12.5f,.life=30,.active=1};
 for(int x=9;x<=16;x++)worldMap[11][x]=1;
 CHECK(activate(i));ticks(75);CHECK(!o->cart.glued&&fabsf(o->x-14.5f)<.01f);
}
static void dynamicObstacles(void){
 int i=setup();if(i<0){CHECK(0);return;}EnvWorldObject *o=(EnvWorldObject*)Env256WorldObjectAt(i);
 monHunters[0]=(Monster){.active=1,.x=12.5f,.y=10.5f};worldMap[10][13]=1;
 SoundEventResetStats();CHECK(activate(i));ticks(80);
 CHECK(o->cart.hitMask==1&&monHunters[0].stun==3.f&&monHunters[0].x<12.79f&&monHunters[0].x>=12.5f);
 CHECK(!Blocked(monHunters[0].x,monHunters[0].y)&&o->x<12.5f&&SoundEventTotalEmitted()==1);
 i=setup();if(i<0){CHECK(0);return;}o=(EnvWorldObject*)Env256WorldObjectAt(i);
 int other=(i==0?1:0);EnvWorldObject *gate=(EnvWorldObject*)Env256WorldObjectAt(other);
 CHECK(gate!=NULL);if(!gate)return;
 gate->kind=ENV_OBJ_ROLL_SHUTTER;gate->active=1;gate->state=0;gate->x=12.5f;gate->y=10.5f;gate->dirX=0;gate->dirY=1;
 monHunters[0]=(Monster){.active=1,.x=12.95f,.y=10.5f};
 CHECK(activate(i));ticks(12);CHECK(o->cart.mode==CART260_ROLLING);
 gate->state=1;gate->timer=8;SoundEventResetStats();ticks(90);
 CHECK(o->x<12.4f&&o->cart.mode==CART260_PARKED&&o->cart.hitMask==0&&monHunters[0].stun==0&&SoundEventTotalEmitted()==1);
 i=setup();if(i<0){CHECK(0);return;}o=(EnvWorldObject*)Env256WorldObjectAt(i);
 posX=7.5f;posY=9.5f;monHunters[0]=(Monster){.active=1,.x=9.73f,.y=10.5f};
 ticks(135);CHECK(o->cart.mode==CART260_PARKED&&o->cart.trip==0);ticks(70);
 CHECK(o->cart.trip==1&&o->x>13.4f&&o->cart.hitMask==0);
 }
static void mobCases(void){
 for(int id=0;id<9;id++){int i=setup();if(i<0){CHECK(0);continue;}const EnvWorldObject *o=Env256WorldObjectAt(i);
 float targetX=12.5f;const float expected[]={2.5f,2.5f,2.5f,2,2,2,2,1.2f,.5f};
 if(id<5){Monster *m=id<3?&monHunters[id]:&lightBeasts[id-3];m->active=1;m->x=targetX;m->y=10.5f;}
 else if(id==5)SpiderDebugPlace(targetX,10.5f);
 else if(id==6)ScavengerForcePlace(targetX,10.5f);
 else if(id==7)CollectorDebugPlace(targetX,10.5f,7,0);
 else{WardenSnapshot snap={.active=1,.x=targetX,.y=10.5f,.tx=targetX,.ty=10.5f};CHECK(WardenRestore(&snap));}
 SoundEventResetStats();CHECK(activate(i));ticks(80);CHECK(o->cart.hitMask==(1u<<id));CHECK(SoundEventTotalEmitted()==1);
 float x=(id<3?monHunters[id].x:id<5?lightBeasts[id-3].x:id==5?SpiderX():id==6?ScavengerX():id==7?CollectorX():WardenX());
 CHECK(fabsf(x-targetX-expected[id])<.03f);if(id<5)CHECK((id<3?monHunters[id].stun:lightBeasts[id-3].stun)==(id<3?3.f:2.5f));
 }
}
static void keysAndCargo(void){
 ResetRunModeFlags();LoopQueueStart(START_NORMAL,0);StartGame();
 if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
 int i=setup();CHECK(i>=0);if(i<0)return;
 EnvWorldObject *o=(EnvWorldObject*)Env256WorldObjectAt(i);
 /* Staged natural binding and a side-searchable normal chest on the chassis. */
 containerCount=1;containers[0]=(Container){.active=1,.x=o->x,.y=o->y,.content=2};
 o->cart.cargoSlot=0;o->cart.variant=1;
 LoopClearInputEdges();LoopCancelTransientInput();memset(keys,0,sizeof keys);
 sanity=90;flashTime=0;playerInSafe=0;safeRoom.active=breakerOpen=isMapOpen=mapFullScreen=0;
 int saved=g_bindings[ACT_INTERACT];g_bindings[ACT_INTERACT]='K';
 keyPressed['K']=keys['K']=1;Update(.016f);CHECK(o->cart.mode==CART260_PREPARING);
 keyPressed['K']=0;for(int j=0;j<18;j++)Update(.016f);
 CHECK(o->cart.mode==CART260_ROLLING&&o->cart.trip==1);
 CHECK(containers[0].x==o->x&&containers[0].y==o->y&&!containers[0].searched);
 for(int j=0;j<200;j++)Update(.016f);
 CHECK(o->cart.mode==CART260_PARKED&&o->cart.trip==1&&fabsf(o->x-14.5f)<.02f);
 keys['K']=0;g_bindings[ACT_INTERACT]=saved;
}
static void sampleCost(void){
 int i=setup();if(i<0)return;EnvWorldObject *o=(EnvWorldObject*)Env256WorldObjectAt(i);
 for(int k=0;k<Env256WorldObjectCount();k++)if(k!=i)((EnvWorldObject*)Env256WorldObjectAt(k))->active=1;
 volatile int hits=0;double ms[2][5];
 for(int trial=0;trial<5;trial++)for(int pass=0;pass<2;pass++){
  int enabled=pass^(trial%2);o->active=enabled;
  clock_t begin=clock();
  for(int k=0;k<120000;k++){float x=8.30f+(k%121)*.053f,y=7.65f+((k*37)%83)*.071f;
    hits+=Blocked(x,y);}
  ms[enabled][trial]=1000.*(clock()-begin)/CLOCKS_PER_SEC;
 }
 o->active=1;for(int k=0;k<2;k++){for(int a=0;a<5;a++)for(int b=a+1;b<5;b++)if(ms[k][a]>ms[k][b]){double v=ms[k][a];ms[k][a]=ms[k][b];ms[k][b]=v;}}
 printf("Native Blocked() 120000 queries, five alternated samples, otherwise identical fixtures: no-cart median %.1fms [%.1f..%.1f], cart median %.1fms [%.1f..%.1f], hits=%d (microbenchmark, not frame rate)\n",ms[0][2],ms[0][0],ms[0][4],ms[1][2],ms[1][0],ms[1][4],hits);
}
/* Native input edges and real pause/focus/transit lifecycle. No renderer focus
   is stolen: only the platform visibility/focus probes are virtualized. */
static int prepareLive(void){
 ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;trainingMode=0;dailyMode=0;
 LoopQueueStart(START_NORMAL,0);StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
 int i=setup();if(i<0)return -1;
 sanity=90;flashTime=0;playerInSafe=0;safeRoom.active=breakerOpen=isMapOpen=mapFullScreen=0;air.phase=AIR_OUT;
 LoopClearInputEdges();LoopCancelTransientInput();return i;
}
static void lifecycle(void){
 int i=prepareLive();CHECK(i>=0);if(i<0)return;
 EnvWorldObject *o=(EnvWorldObject*)Env256WorldObjectAt(i);
 CHECK(activate(i));PauseGame();CHECK(currentState==STATE_PAUSED);for(int j=0;j<30;j++)Update(.016f);
 CHECK(o->cart.mode==CART260_PARKED && o->cart.trip==0 && stamina==80);
 CanityPauseToggle();CHECK(currentState==STATE_PLAYING);
 pose(i,1);CHECK(activate(i));ticks(15);float x=o->x;unsigned t=o->cart.trip;CHECK(o->cart.mode==CART260_ROLLING);
 focusOverride=0;PollInput();CHECK(currentState==STATE_PAUSED);
 for(int j=0;j<30;j++)Update(.016f);
 CHECK(o->x==x && o->cart.trip==t && o->cart.mode==CART260_ROLLING);
 focusOverride=1;CanityPauseToggle();CHECK(currentState==STATE_PLAYING);
 for(int j=0;j<90;j++)Update(.016f);
 CHECK(o->cart.mode==CART260_PARKED&&fabsf(o->x-14.5f)<.01f&&o->cart.trip==t);
 i=prepareLive();CHECK(i>=0);if(i<0)return;o=(EnvWorldObject*)Env256WorldObjectAt(i);
 CHECK(activate(i));AirNewRun(1);AirEnter();CHECK(air.phase==AIR_ENTRY);
 for(int j=0;j<18;j++)Update(.016f);
 CHECK(o->cart.mode==CART260_PARKED&&o->cart.trip==0); /* no phantom operator in the station */
 i=prepareLive();CHECK(i>=0);if(i<0)return;o=(EnvWorldObject*)Env256WorldObjectAt(i);
 CHECK(activate(i));ticks(15);x=o->x;t=o->cart.trip;
 AirNewRun(1);AirEnter();CHECK(air.phase==AIR_ENTRY);
 for(int j=0;j<100;j++)Update(.016f);
 CHECK(o->cart.mode==CART260_PARKED&&o->x>x&&o->cart.trip==t); /* old world remains live behind door */
 unsigned char prev[P1_ENV_MAX];int n=EnvP1CaptureInstances(prev,sizeof prev);CHECK(n>0);
 currentLevel++;Config256SetSeedOverride(1,10601);GenerateLevel();
 CHECK(!EnvP1RestoreInstances(prev,(size_t)n));for(int j=0;j<Env256WorldObjectCount();j++){
   const EnvWorldObject *fresh=Env256WorldObjectAt(j);
   if(fresh->cart.mode)CHECK(fresh->cart.trip==0&&fresh->cart.mode==CART260_PARKED);
 }
 printf("P1 cart lifecycle: pause in preparation; focus loss while rolling; station entry bracing/rolling; next-floor stale resume; failures=%d\n",failed);
}
int main(int argc,char **argv){
 ResetRunModeFlags();trainingMode=dailyMode=campaignMode=isEndlessRun=0;protocolRun.story=0;
 CanitySetRuleVersion(CANITY_RULES_256_RC1);g_c256.mapGenVersion=CANITY_MAPGEN_256_DENSE;Env256ResetRun();
 if(argc==2&&!strcmp(argv[1],"--lifecycle")){lifecycle();printf("lifecycle assertions=%d failures=%d\n",checks,failed);return failed!=0;}
 int success=0;int reason[8]={0};
 for(int s=1;s<=100;s++){int err=natural(s);if(err){reason[err]++;fprintf(stderr,"T01 seed %d reason %d\n",s,err);}else success++;}
 printf("T01/T02 fixed maps: %d/100 fully approached, pushed, stopped, returned; fail buckets:",success);
 for(int r=1;r<8;r++)printf(" %d=%d",r,reason[r]);
 printf("\nNatural mine theme=%d/100; mine fixture overlay on real maze=%d; cart variants empty/cargo/derelict=%d/%d/%d\n",naturalTheme,100-naturalTheme,variants[0],variants[1],variants[2]);printf("Shipping crates with optional loot slot=%d; remainder bolted supply freight\n",stocked);CHECK(variants[0]>0&&variants[1]>0&&variants[2]>0);CHECK(success==100);edgeCases();dynamicObstacles();mobCases();keysAndCargo();sampleCost();
 printf("T01/T02/T03/T07.05 %d checks, failures=%d\n",checks,failed);return failed!=0;
}
